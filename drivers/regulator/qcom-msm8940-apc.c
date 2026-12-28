// SPDX-License-Identifier: GPL-2.0-only
/*
 * MSM8940: the supply of the CPUs (APC), as cpufreq asks for it.
 *
 * Two things follow the CPUs' speed: the voltage, and the timing of the
 * memories inside the CPUs (mem-acc). Both have a setting for speeds up to
 * "nominal" and one for "turbo". cpufreq asks for the reference voltage of an
 * operating point (opp-microvolt), and gets this chip's own: the reference and
 * a correction that the factory burnt into fuses.
 *
 * The values are those of Qualcomm's cpr-regulator and mem-acc-regulator (the
 * Android kernel) for MSM8940, which start with these voltages too; their
 * measuring and trimming at run time (CPR) is not here.
 *
 * The voltage itself is the parent supply's. The regulator core moves it: up
 * before this driver's set_voltage_sel(), down after it, which is the order the
 * timing needs. This driver must not call regulator_set_voltage() itself: both
 * CPU clusters' cpufreq come here, and the core's locks would be taken in two
 * orders (a deadlock, seen on a phone).
 */

#include <linux/io.h>
#include <linux/kexec.h>
#include <linux/module.h>
#include <linux/nvmem-consumer.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>

enum { NOMINAL, TURBO, LEVELS };

#define FUSE_STEP_UV	10000
#define SUPPLY_STEP_UV	5000
/*
 * The core adds this to our voltage for the parent's, and moves the parent only
 * if there is one: the table has the chip's voltage without it.
 */
#define DROPOUT_UV	5000

/* the references; also the highest voltage a chip may get at that level */
static const unsigned int apc_reference_uv[LEVELS] = { 1225000, 1350000 };
/* never below, whatever the fuses say */
static const unsigned int apc_floor_uv[LEVELS] = { 1150000, 1250000 };
/*
 * Added for every chip: what Android's kernel adds for some fuse revisions.
 * Others get a little more than they need.
 */
static const unsigned int apc_margin_uv[LEVELS] = { 15000, 25000 };
static const unsigned int apc_fuse_shift[LEVELS] = { 18, 0 };

/* offsets from 0x01942000 */
#define ACC_SELECT	0x130
#define ACC_SELECT_ON	0x555555
#define ACC_INIT	0x138
#define ACC_INIT_VALUE	0xfff
#define ACC_REGS	3

static const unsigned int apc_acc_reg[ACC_REGS] = { 0x120, 0x124, 0x128 };
static const u32 apc_acc_nominal[ACC_REGS] = { 0x01041041, 0x01041041, 0x41 };
static const u32 apc_acc_turbo[ACC_REGS] = { 0, 0, 0 };
/* some chips' memories need this at turbo: by three fuses, any line below */
static const u32 apc_acc_turbo_special[ACC_REGS] = { 0x1, 0x1000, 0 };
static const struct { u8 rev[2], leak[2], volt[2]; } apc_special[] = {
	{ { 0, 0 }, {   0,   0 }, { 49, 63 } },
	{ { 1, 1 }, {   0,   0 }, { 50, 63 } },
	{ { 5, 5 }, {   0,   0 }, { 51, 63 } },
	{ { 0, 1 }, {  95, 255 }, {  0, 63 } },
	{ { 5, 5 }, { 100, 255 }, {  0, 63 } },
};

struct apc {
	struct regulator_desc desc;
	void __iomem *acc;
	const u32 *turbo;
	unsigned int uv[LEVELS];	/* the chip's, less DROPOUT_UV */
	unsigned int level;
	struct regulator_dev *rdev;
	int boot_uv;			/* the supply's, as the bootloader left it */
	u32 boot_select, boot_init;	/* and what the memory timing follows */
	u32 boot_acc[ACC_REGS];
};

static void apc_set_acc(struct apc *apc, unsigned int level)
{
	const u32 *value = level == TURBO ? apc->turbo : apc_acc_nominal;
	int i;

	/* one after the other, and before the speed or the voltage changes */
	writel_relaxed(ACC_SELECT_ON, apc->acc + ACC_SELECT);
	mb();
	for (i = 0; i < ACC_REGS; i++) {
		writel_relaxed(value[i], apc->acc + apc_acc_reg[i]);
		mb();
	}
}

/* The fuses: row 36, the high word of row 37, the low word of row 67 (8 bytes a row) */
static void apc_read_chip(struct apc *apc, u64 row36, u32 row37_high, u32 row67)
{
	u32 leak = (row36 >> 30) & 0xff, rev = (row37_high >> 8) & 0x7, volt = row67 & 0x3f;
	int i;

	for (i = 0; i < LEVELS; i++) {
		u32 f = (row67 >> apc_fuse_shift[i]) & 0x3f;	/* sign and steps */
		int uv = (f & 0x1f) * FUSE_STEP_UV;

		uv = apc_reference_uv[i] + (f & 0x20 ? -uv : uv) + apc_margin_uv[i];
		apc->uv[i] = clamp_t(int, roundup(uv, SUPPLY_STEP_UV),
				     apc_floor_uv[i], apc_reference_uv[i]) - DROPOUT_UV;
	}

	apc->turbo = apc_acc_turbo;
	for (i = 0; i < ARRAY_SIZE(apc_special); i++)
		if (rev >= apc_special[i].rev[0] && rev <= apc_special[i].rev[1] &&
		    leak >= apc_special[i].leak[0] && leak <= apc_special[i].leak[1] &&
		    volt >= apc_special[i].volt[0] && volt <= apc_special[i].volt[1])
			apc->turbo = apc_acc_turbo_special;
}

/* The parent has the higher of the old and the new voltage while this runs */
static int apc_set_voltage_sel(struct regulator_dev *rdev, unsigned int sel)
{
	struct apc *apc = rdev_get_drvdata(rdev);

	if (sel != apc->level)
		apc_set_acc(apc, sel);
	apc->level = sel;
	return 0;
}

static int apc_get_voltage_sel(struct regulator_dev *rdev)
{
	return ((struct apc *)rdev_get_drvdata(rdev))->level;
}

static const struct regulator_ops apc_ops = {
	.list_voltage = regulator_list_voltage_table,
	.map_voltage = regulator_map_voltage_ascend,
	.set_voltage_sel = apc_set_voltage_sel,
	.get_voltage_sel = apc_get_voltage_sel,
};

static bool apc_acc_is(struct apc *apc, const u32 *value)
{
	int i;

	for (i = 0; i < ACC_REGS; i++)
		if (readl(apc->acc + apc_acc_reg[i]) != value[i])
			return false;
	return true;
}

static int apc_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct regulator_config config = { };
	struct regulator_dev *rdev;
	struct resource *res;
	struct apc *apc;
	u32 row36[2], row37_high, row67;
	int ret;

	apc = devm_kzalloc(dev, sizeof(*apc), GFP_KERNEL);
	if (!apc)
		return -ENOMEM;

	/* part of the TCSR's range, which has a driver of its own */
	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!res)
		return -EINVAL;
	apc->acc = devm_ioremap(dev, res->start, resource_size(res));
	if (!apc->acc)
		return -ENOMEM;

	ret = nvmem_cell_read_u32(dev, "row36-low", &row36[0]);
	if (!ret)
		ret = nvmem_cell_read_u32(dev, "row36-high", &row36[1]);
	if (!ret)
		ret = nvmem_cell_read_u32(dev, "row37-high", &row37_high);
	if (!ret)
		ret = nvmem_cell_read_u32(dev, "row67-low", &row67);
	if (ret)
		return dev_err_probe(dev, ret, "cannot read the fuses\n");
	apc_read_chip(apc, (u64)row36[1] << 32 | row36[0], row37_high, row67);

	apc->boot_select = readl(apc->acc + ACC_SELECT);
	apc->boot_init = readl(apc->acc + ACC_INIT);
	for (int i = 0; i < ACC_REGS; i++)
		apc->boot_acc[i] = readl(apc->acc + apc_acc_reg[i]);
	dev_info(dev, "found timing %#x %#x %#x, select %#x, init %#x\n",
		 readl(apc->acc + apc_acc_reg[0]), readl(apc->acc + apc_acc_reg[1]),
		 readl(apc->acc + apc_acc_reg[2]), apc->boot_select, apc->boot_init);

	/*
	 * The bootloader leaves the nominal timing, or after a restart the last
	 * kernel's, turbo perhaps. Anything else is not what this driver knows:
	 * hands off, the CPUs keep the speed they have.
	 */
	if (!apc_acc_is(apc, apc_acc_nominal) && !apc_acc_is(apc, apc_acc_turbo) &&
	    !apc_acc_is(apc, apc_acc_turbo_special))
		return dev_err_probe(dev, -ENODEV, "unknown memory timing: %#x %#x %#x\n",
				     readl(apc->acc + apc_acc_reg[0]),
				     readl(apc->acc + apc_acc_reg[1]),
				     readl(apc->acc + apc_acc_reg[2]));

	/*
	 * The bootloader's voltage and speed are nominal ones: the timing with
	 * them. The voltage stays until cpufreq asks.
	 */
	writel(ACC_INIT_VALUE, apc->acc + ACC_INIT);
	apc_set_acc(apc, NOMINAL);
	apc->level = NOMINAL;

	apc->desc = (struct regulator_desc) {
		.name = "apc",
		.supply_name = "vdd",
		.type = REGULATOR_VOLTAGE,
		.owner = THIS_MODULE,
		.ops = &apc_ops,
		.volt_table = apc->uv,
		.n_voltages = LEVELS,
		.min_dropout_uV = DROPOUT_UV,
	};
	config.dev = dev;
	config.of_node = dev->of_node;
	config.driver_data = apc;
	config.init_data = of_get_regulator_init_data(dev, dev->of_node, &apc->desc);
	rdev = devm_regulator_register(dev, &apc->desc, &config);
	if (IS_ERR(rdev))
		return dev_err_probe(dev, PTR_ERR(rdev), "cannot register\n");

	apc->rdev = rdev;
	apc->boot_uv = rdev->supply ? regulator_get_voltage(rdev->supply) : 0;
	platform_set_drvdata(pdev, apc);
	dev_info(dev, "the bootloader left %d uV\n", apc->boot_uv);

	dev_info(dev, "nominal %u uV, turbo %u uV%s\n",
		 apc->uv[NOMINAL] + DROPOUT_UV, apc->uv[TURBO] + DROPOUT_UV,
		 apc->turbo == apc_acc_turbo_special ? ", special timing" : "");
	return 0;
}

/*
 * kexec: the next system gets the voltage the bootloader left. It may know
 * nothing of voltages and run the CPUs faster than this kernel did. cpufreq is
 * suspended by now, so the supply may be set from here. At turbo the voltage is
 * higher already, and the speed may need it still.
 */
static void apc_shutdown(struct platform_device *pdev)
{
	struct apc *apc = platform_get_drvdata(pdev);
	int ret = 0;

	if (!kexec_in_progress || !apc)
		return;
	if (apc->boot_uv > 0 && apc->level == NOMINAL)
		ret = regulator_set_voltage(apc->rdev->supply, apc->boot_uv,
					    apc_reference_uv[TURBO]);
	for (int i = 0; i < ACC_REGS; i++) {
		writel_relaxed(apc->boot_acc[i], apc->acc + apc_acc_reg[i]);
		mb();
	}
	writel(apc->boot_init, apc->acc + ACC_INIT);
	writel(apc->boot_select, apc->acc + ACC_SELECT);
	mb();
	dev_info(&pdev->dev, "handed over at %d uV (%d)\n",
		 regulator_get_voltage(apc->rdev->supply), ret);
}

static const struct of_device_id apc_of_match[] = {
	{ .compatible = "robustboot,msm8940-apc" },
	{ }
};
MODULE_DEVICE_TABLE(of, apc_of_match);

static struct platform_driver apc_driver = {
	.driver = {
		.name = "qcom-msm8940-apc",
		.of_match_table = apc_of_match,
		.suppress_bind_attrs = true,	/* the CPUs run on it */
	},
	.probe = apc_probe,
	.shutdown = apc_shutdown,
};
builtin_platform_driver(apc_driver);

MODULE_DESCRIPTION("MSM8940 CPU supply: voltage and memory timing");
MODULE_LICENSE("GPL");
