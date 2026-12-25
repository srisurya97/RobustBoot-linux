// SPDX-License-Identifier: GPL-2.0-only
/*
 * A spare bit of a Qualcomm PMIC's power-on block that is wired as the enable
 * of something else in it. On PMI8950 it feeds the driver of the vibration
 * motor: without it the haptics block runs and nothing moves.
 */

#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>

static const struct regulator_ops pon_spare_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
};

static int pon_spare_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct regulator_config config = { .dev = dev, .of_node = dev->of_node };
	struct regulator_desc *desc;
	u32 reg;
	int ret;

	config.regmap = dev_get_regmap(dev->parent, NULL);
	if (!config.regmap)
		return -ENODEV;

	ret = device_property_read_u32(dev, "reg", &reg);
	if (ret)
		return ret;

	desc = devm_kzalloc(dev, sizeof(*desc), GFP_KERNEL);
	if (!desc)
		return -ENOMEM;

	desc->name = "pon-spare";
	desc->type = REGULATOR_VOLTAGE;
	desc->owner = THIS_MODULE;
	desc->ops = &pon_spare_ops;
	desc->enable_reg = reg;
	desc->enable_mask = BIT(1);

	config.init_data = of_get_regulator_init_data(dev, dev->of_node, desc);
	if (!config.init_data)
		return -ENOMEM;

	return PTR_ERR_OR_ZERO(devm_regulator_register(dev, desc, &config));
}

static const struct of_device_id pon_spare_of_match[] = {
	{ .compatible = "qcom,pmi8950-pon-spare" },
	{ }
};
MODULE_DEVICE_TABLE(of, pon_spare_of_match);

static struct platform_driver pon_spare_driver = {
	.driver = {
		.name = "qcom-pon-spare-regulator",
		.of_match_table = pon_spare_of_match,
	},
	.probe = pon_spare_probe,
};
module_platform_driver(pon_spare_driver);

MODULE_DESCRIPTION("Qualcomm PMIC spare enable in the power-on block");
MODULE_LICENSE("GPL");
