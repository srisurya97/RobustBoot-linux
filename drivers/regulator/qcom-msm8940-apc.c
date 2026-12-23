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
 * measuring and trimming at run time (CPR) is not here. The voltage goes up
 * before the timing and down after it. MSM8937 has other registers and other
 * values: they stop an MSM8940 dead.
 */

#include <linux/io.h>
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
#define SUPPLY_MAX_UV	1350000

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
	struct regulator *supply;
	void __iomem *acc;
	const u32 *turbo;
	unsigned int uv[LEVELS];
	unsigned int level;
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
				     apc_floor_uv[i], apc_reference_uv[i]);
	}
	if (apc->uv[TURBO] < apc->uv[NOMINAL])
		apc->uv[TURBO] = apc->uv[NOMINAL];

	apc->turbo = apc_acc_turbo;
	for (i = 0; i < ARRAY_SIZE(apc_special); i++)
		if (rev >= apc_special[i].rev[0] && rev <= apc_special[i].rev[1] &&
		    leak >= apc_special[i].leak[0] && leak <= apc_special[i].leak[1] &&
		    volt >= apc_special[i].volt[0] && volt <= apc_special[i].volt[1])
			apc->turbo = apc_acc_turbo_special;
}

static int apc_set(struct apc *apc, unsigned int level)
{
	int ret;

	if (level < apc->level)
		apc_set_acc(apc, level);
	ret = regulator_set_voltage(apc->supply, apc->uv[level], SUPPLY_MAX_UV);
	if (ret) {
		/* the voltage is still the old, higher one: its timing with it */
		if (level < apc->level)
			apc_set_acc(apc, apc->level);
		return ret;
	}
	if (level > apc->level)
		apc_set_acc(apc, level);
	apc->level = level;
	return 0;
}

static int apc_set_voltage_sel(struct regulator_dev *rdev, unsigned int sel)
{
	struct apc *apc = rdev_get_drvdata(rdev);

	return sel == apc->level ? 0 : apc_set(apc, sel);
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

static const struct regulator_desc apc_desc = {
	.name = "apc",
	.type = REGULATOR_VOLTAGE,
	.owner = THIS_MODULE,
	.ops = &apc_ops,
	.volt_table = apc_reference_uv,
	.n_voltages = LEVELS,
};

static int apc_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct regulator_config config = { };
	struct regulator_dev *rdev;
	struct resource *res;
	struct apc *apc;
	u32 row36[2], row37_high, row67;
	int i, ret;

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

	apc->supply = devm_regulator_get(dev, "vdd");
	if (IS_ERR(apc->supply))
		return dev_err_probe(dev, PTR_ERR(apc->supply), "no supply\n");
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

	/*
	 * The bootloader leaves the nominal timing. Anything else here is not
	 * what this driver knows: hands off, the CPUs keep the speed they have.
	 */
	for (i = 0; i < ACC_REGS; i++) {
		u32 now = readl(apc->acc + apc_acc_reg[i]);

		if (now != apc_acc_nominal[i])
			return dev_err_probe(dev, -ENODEV, "unknown memory timing: %#x is %#x, not %#x\n",
					     0x01942000 + apc_acc_reg[i], now, apc_acc_nominal[i]);
	}

	/* turbo to begin with: good for any speed the CPUs may have now */
	writel(ACC_INIT_VALUE, apc->acc + ACC_INIT);
	apc->level = NOMINAL;
	ret = apc_set(apc, TURBO);
	if (ret)
		return dev_err_probe(dev, ret, "cannot set the voltage\n");

	config.dev = dev;
	config.of_node = dev->of_node;
	config.driver_data = apc;
	config.init_data = of_get_regulator_init_data(dev, dev->of_node, &apc_desc);
	rdev = devm_regulator_register(dev, &apc_desc, &config);
	if (IS_ERR(rdev))
		return dev_err_probe(dev, PTR_ERR(rdev), "cannot register\n");

	dev_info(dev, "nominal %u uV, turbo %u uV%s (supply now %d)\n",
		 apc->uv[NOMINAL], apc->uv[TURBO],
		 apc->turbo == apc_acc_turbo_special ? ", special timing" : "",
		 regulator_get_voltage(apc->supply));
	return 0;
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
};
builtin_platform_driver(apc_driver);

MODULE_DESCRIPTION("MSM8940 CPU supply: voltage and memory timing");
MODULE_LICENSE("GPL");
