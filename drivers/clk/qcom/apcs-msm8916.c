// SPDX-License-Identifier: GPL-2.0
/*
 * Qualcomm APCS clock controller driver
 *
 * Copyright (c) 2017, Linaro Limited
 * Author: Georgi Djakov <georgi.djakov@linaro.org>
 */

#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/cpu.h>
#include <linux/cpufreq.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/kexec.h>
#include <linux/module.h>
#include <linux/of_address.h>
#include <linux/slab.h>
#include <linux/platform_device.h>
#include <linux/pm_qos.h>
#include <linux/regmap.h>
#include <linux/smp.h>

#include "clk-regmap.h"
#include "clk-regmap-mux-div.h"

static const u32 gpll0_a53cc_map[] = { 4, 5 };

static const struct clk_parent_data pdata[] = {
	{ .fw_name = "aux", .name = "gpll0_vote", },
	{ .fw_name = "pll", .name = "a53pll", },
};

/*
 * We use the notifier function for switching to a temporary safe configuration
 * (mux and divider), while the A53 PLL is reconfigured.
 */
static int a53cc_notifier_cb(struct notifier_block *nb, unsigned long event,
			     void *data)
{
	int ret = 0;
	struct clk_regmap_mux_div *md = container_of(nb,
						     struct clk_regmap_mux_div,
						     clk_nb);
	if (event == PRE_RATE_CHANGE)
		/* set the mux and divider to safe frequency (400mhz) */
		ret = mux_div_set_src_div(md, 4, 3);

	return notifier_from_errno(ret);
}

/*
 * A cluster in power collapse has no clock running: its RCG never takes a new
 * configuration ("RCG did not update"), and the cluster can come back without a
 * clock. cpufreq may change it from a CPU of the other cluster, so one of its
 * own CPUs is kept out of deep idle for as long as a change takes. Downstream
 * (clock-cpu-8939, clk-cpu-sdm) does the same around every set_rate.
 */
struct a53cc_awake {
	struct dev_pm_qos_request req;
	bool held;
};
static DEFINE_PER_CPU(struct a53cc_awake, a53cc_awake);

static void a53cc_wake(void *unused)
{
}

static int a53cc_cpufreq_cb(struct notifier_block *nb, unsigned long event,
			    void *data)
{
	struct cpufreq_freqs *freqs = data;
	struct cpufreq_policy *policy = freqs->policy;
	struct a53cc_awake *awake = per_cpu_ptr(&a53cc_awake, policy->cpu);
	unsigned int cpu;

	if (event == CPUFREQ_PRECHANGE && !awake->held) {
		cpu = cpumask_any_and(policy->cpus, cpu_online_mask);
		if (cpu >= nr_cpu_ids)
			return NOTIFY_OK;
		if (dev_pm_qos_add_request(get_cpu_device(cpu), &awake->req,
					   DEV_PM_QOS_RESUME_LATENCY, 0) < 0)
			return NOTIFY_OK;
		awake->held = true;
		/* it may be asleep already: up, and only WFI from here */
		smp_call_function_single(cpu, a53cc_wake, NULL, 1);
	} else if (event == CPUFREQ_POSTCHANGE && awake->held) {
		dev_pm_qos_remove_request(&awake->req);
		awake->held = false;
	}

	return NOTIFY_OK;
}

/*
 * What the bootloader left in each cluster's configuration register, for the
 * system started after this one (kexec): it gets the phone as it would from
 * the bootloader. Filled before anything here is changed.
 */
static struct a53cc_boot {
	struct device_node *np;
	u32 cfg;
} a53cc_boot[2];

static u32 a53cc_boot_cfg(struct device_node *np, u32 now)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(a53cc_boot); i++)
		if (np && a53cc_boot[i].np == np)
			return a53cc_boot[i].cfg;
	return now;
}

static atomic_t a53cc_users = ATOMIC_INIT(0);
static struct notifier_block a53cc_cpufreq_nb = {
	.notifier_call = a53cc_cpufreq_cb,
};

static int qcom_apcs_msm8916_clk_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device *parent = dev->parent;
	struct device_node *np = parent->of_node;
	struct clk_regmap_mux_div *a53cc;
	struct regmap *regmap;
	struct clk_init_data init = { };
	int ret = -ENODEV;
	unsigned int i;
	u32 cfg, src;

	regmap = dev_get_regmap(parent, NULL);
	if (!regmap) {
		dev_err(dev, "failed to get regmap: %d\n", ret);
		return ret;
	}

	a53cc = devm_kzalloc_obj(dev, *a53cc);
	if (!a53cc)
		return -ENOMEM;

	/* Use an unique name by appending parent's @unit-address */
	init.name = devm_kasprintf(dev, GFP_KERNEL, "a53mux%s",
				   strchrnul(np->full_name, '@'));
	if (!init.name)
		return -ENOMEM;

	init.parent_data = pdata;
	init.num_parents = ARRAY_SIZE(pdata);
	init.ops = &clk_regmap_mux_div_ops;
	init.flags = CLK_IS_CRITICAL | CLK_SET_RATE_PARENT;

	a53cc->clkr.hw.init = &init;
	a53cc->clkr.regmap = regmap;
	a53cc->reg_offset = 0x50;
	a53cc->hid_width = 5;
	a53cc->hid_shift = 0;
	a53cc->src_width = 3;
	a53cc->src_shift = 8;
	a53cc->parent_map = gpll0_a53cc_map;

	a53cc->pclk = devm_clk_get(parent, NULL);
	if (IS_ERR(a53cc->pclk)) {
		ret = PTR_ERR(a53cc->pclk);
		if (ret != -EPROBE_DEFER)
			dev_err(dev, "failed to get clk: %d\n", ret);
		return ret;
	}

	/*
	 * Some bootloaders leave the cluster they do not run on at the crystal
	 * (source 0). That is no parent here: the rate would read as 0 and
	 * cpufreq would give up, leaving its CPUs at 19.2 MHz. Start such a
	 * cluster from the safe configuration instead.
	 */
	ret = regmap_read(regmap, a53cc->reg_offset + 0x4, &cfg);
	if (ret)
		return ret;
	src = (cfg >> a53cc->src_shift) & (BIT(a53cc->src_width) - 1);
	for (i = 0; i < ARRAY_SIZE(gpll0_a53cc_map); i++)
		if (src == gpll0_a53cc_map[i])
			break;
	if (i == ARRAY_SIZE(gpll0_a53cc_map)) {
		dev_info(dev, "%s: source %u, moving to the safe rate\n",
			 init.name, src);
		/* not mux_div_set_src_div(): it needs the registered clock */
		cfg &= ~(((BIT(a53cc->src_width) - 1) << a53cc->src_shift) |
			 ((BIT(a53cc->hid_width) - 1) << a53cc->hid_shift));
		cfg |= (4 << a53cc->src_shift) | (3 << a53cc->hid_shift);
		ret = regmap_write(regmap, a53cc->reg_offset + 0x4, cfg);
		if (!ret)
			ret = regmap_update_bits(regmap, a53cc->reg_offset,
						 BIT(0), BIT(0));
		if (!ret)
			ret = regmap_read_poll_timeout_atomic(regmap,
						a53cc->reg_offset, cfg,
						!(cfg & BIT(0)), 1, 500);
		if (ret)
			return ret;
	}

	a53cc->clk_nb.notifier_call = a53cc_notifier_cb;
	ret = clk_notifier_register(a53cc->pclk, &a53cc->clk_nb);
	if (ret) {
		dev_err(dev, "failed to register clock notifier: %d\n", ret);
		return ret;
	}

	ret = devm_clk_register_regmap(dev, &a53cc->clkr);
	if (ret) {
		dev_err(dev, "failed to register regmap clock: %d\n", ret);
		goto err;
	}

	ret = devm_of_clk_add_hw_provider(dev, of_clk_hw_simple_get,
					  &a53cc->clkr.hw);
	if (ret) {
		dev_err(dev, "failed to add clock provider: %d\n", ret);
		goto err;
	}

	platform_set_drvdata(pdev, a53cc);

	/* one for both clusters: it is told about every policy */
	if (IS_ENABLED(CONFIG_CPU_FREQ) && !atomic_fetch_inc(&a53cc_users))
		cpufreq_register_notifier(&a53cc_cpufreq_nb,
					  CPUFREQ_TRANSITION_NOTIFIER);

	return 0;

err:
	clk_notifier_unregister(a53cc->pclk, &a53cc->clk_nb);
	return ret;
}

static void qcom_apcs_msm8916_clk_remove(struct platform_device *pdev)
{
	struct clk_regmap_mux_div *a53cc = platform_get_drvdata(pdev);

	clk_notifier_unregister(a53cc->pclk, &a53cc->clk_nb);
	if (IS_ENABLED(CONFIG_CPU_FREQ) && atomic_dec_and_test(&a53cc_users))
		cpufreq_unregister_notifier(&a53cc_cpufreq_nb,
					    CPUFREQ_TRANSITION_NOTIFIER);
}

/*
 * kexec: the cluster goes back to GPLL0, with the bootloader's divider if that
 * used GPLL0 too, else at 400 MHz. Not to a PLL: that is not at its old speed. The
 * downstream 3.18 kernels reprogram the A53 PLLs while they start, and the phone
 * stops dead when a cluster still runs on one. And not to the crystal, where the
 * first bootloader leaves one cluster: a mainline kernel does not know that source
 * ("Can't find parent with src 0"), gets no cpufreq for the cluster, and its four
 * CPUs stay at 19.2 MHz. cpufreq is suspended by now.
 */
static void qcom_apcs_msm8916_clk_shutdown(struct platform_device *pdev)
{
	struct clk_regmap_mux_div *a53cc = platform_get_drvdata(pdev);
	u32 cfg, src, div;

	if (!kexec_in_progress || !a53cc)
		return;
	if (regmap_read(a53cc->clkr.regmap, a53cc->reg_offset + 0x4, &cfg))
		return;
	cfg = a53cc_boot_cfg(pdev->dev.parent->of_node, cfg);
	src = (cfg >> a53cc->src_shift) & (BIT(a53cc->src_width) - 1);
	div = (cfg >> a53cc->hid_shift) & (BIT(a53cc->hid_width) - 1);
	if (src != 4) {
		src = 4;
		div = 3;
	}
	mux_div_set_src_div(a53cc, src, div);
	dev_info(&pdev->dev, "handed over at source %u, divider %u\n", src, div);
}

static struct platform_driver qcom_apcs_msm8916_clk_driver = {
	.probe = qcom_apcs_msm8916_clk_probe,
	.remove = qcom_apcs_msm8916_clk_remove,
	.shutdown = qcom_apcs_msm8916_clk_shutdown,
	.driver = {
		.name = "qcom-apcs-msm8916-clk",
	},
};
module_platform_driver(qcom_apcs_msm8916_clk_driver);

#ifndef MODULE
/*
 * The same for a cluster at the crystal as in probe, as soon as its CPUs are up:
 * probe comes a second later at best, and whatever the scheduler puts on that
 * cluster until then runs at 19.2 MHz. Santoni took 3 to 20 seconds to init,
 * by chance.
 */
static int __init a53cc_early_safe_rate(void)
{
	struct device_node *np;
	void __iomem *base;
	u32 cfg;
	int n = 0;

	for_each_compatible_node(np, NULL, "qcom,msm8939-apcs-kpss-global") {
		if (!of_property_present(np, "#clock-cells"))
			continue;
		base = of_iomap(np, 0);
		if (!base)
			continue;

		cfg = readl(base + 0x54);
		if (n < ARRAY_SIZE(a53cc_boot)) {
			a53cc_boot[n].np = of_node_get(np);
			a53cc_boot[n++].cfg = cfg;
			pr_info("%pOF: bootloader's setting %#x\n", np, cfg);
		}
		if (!(cfg & GENMASK(10, 8))) {
			cfg &= ~(GENMASK(10, 8) | GENMASK(4, 0));
			writel(cfg | (4 << 8) | 3, base + 0x54);
			writel(readl(base + 0x50) | BIT(0), base + 0x50);
			if (readl_poll_timeout_atomic(base + 0x50, cfg,
						      !(cfg & BIT(0)), 1, 500))
				pr_warn("%pOF: still at the crystal\n", np);
			else
				pr_info("%pOF: off the crystal\n", np);
		}
		iounmap(base);
	}

	return 0;
}
core_initcall(a53cc_early_safe_rate);
#endif

MODULE_AUTHOR("Georgi Djakov <georgi.djakov@linaro.org>");
MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("Qualcomm MSM8916 APCS clock driver");
