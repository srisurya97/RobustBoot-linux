// SPDX-License-Identifier: GPL-2.0-only
/*
 * Which of several touch controllers a phone has
 *
 * Factories fit touch controllers of several makers into one model, on the same
 * pins and supplies. The device tree lists them all as "fail-needs-probe"; the
 * one that answers at its address is enabled here, before any driver is bound.
 * Were they all enabled, their drivers would wait for each other's pins for ever.
 */

#include <linux/delay.h>
#include <linux/dev_printk.h>
#include <linux/err.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c-of-prober.h>
#include <linux/init.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>

#define DRV_NAME	"qcom_of_hw_prober"

struct touch_ctx {
	struct regulator *supply[2];
	struct gpio_desc *reset, *irq;
};

static void touch_put_gpios(struct device *dev, void *data)
{
	struct touch_ctx *ctx = data;

	gpiod_put(ctx->irq);
	gpiod_put(ctx->reset);
	ctx->irq = NULL;
	ctx->reset = NULL;
}

static void touch_cleanup(struct device *dev, void *data)
{
	struct touch_ctx *ctx = data;
	int i;

	touch_put_gpios(dev, ctx);
	for (i = ARRAY_SIZE(ctx->supply) - 1; i >= 0; i--) {
		if (IS_ERR_OR_NULL(ctx->supply[i]))
			continue;
		regulator_disable(ctx->supply[i]);
		regulator_put(ctx->supply[i]);
		ctx->supply[i] = NULL;
	}
}

/*
 * Power and reset, by the Goodix node: a Goodix takes its address from the
 * interrupt line at the end of the reset (low: 0x5d). A FocalTech does not mind,
 * and needs 300 ms after it.
 */
static int touch_enable(struct device *dev, struct device_node *bus, void *data)
{
	static const char * const supplies[] = { "VDDIO", "AVDD28" };
	struct device_node *node __free(device_node) =
		of_get_compatible_child(bus, "goodix,gt911");
	struct touch_ctx *ctx = data;
	struct gpio_desc *gpiod;
	int i, ret;

	if (!node)
		return -ENODEV;

	for (i = 0; i < ARRAY_SIZE(supplies); i++) {
		struct regulator *supply = of_regulator_get_optional(dev, node, supplies[i]);

		if (IS_ERR(supply)) {
			ret = PTR_ERR(supply);
			goto err;
		}
		ret = regulator_enable(supply);
		if (ret) {
			regulator_put(supply);
			goto err;
		}
		ctx->supply[i] = supply;
	}

	gpiod = fwnode_gpiod_get_index(of_fwnode_handle(node), "reset", 0, GPIOD_ASIS, DRV_NAME);
	if (IS_ERR(gpiod)) {
		ret = PTR_ERR(gpiod);
		goto err;
	}
	ctx->reset = gpiod;

	gpiod = fwnode_gpiod_get_index(of_fwnode_handle(node), "irq", 0, GPIOD_ASIS, DRV_NAME);
	if (IS_ERR(gpiod)) {
		ret = PTR_ERR(gpiod);
		goto err;
	}
	ctx->irq = gpiod;

	gpiod_direction_output_raw(ctx->reset, 0);
	msleep(20);
	gpiod_direction_output_raw(ctx->irq, 0);
	usleep_range(200, 2000);
	gpiod_direction_output_raw(ctx->reset, 1);
	msleep(60);
	gpiod_direction_input(ctx->irq);
	msleep(240);
	return 0;

err:
	touch_cleanup(dev, ctx);
	return dev_err_probe(dev, ret, "cannot power the touch controller\n");
}

static const struct i2c_of_probe_ops touch_ops = {
	.enable = touch_enable,
	.cleanup_early = touch_put_gpios,
	.cleanup = touch_cleanup,
};

static const struct i2c_of_probe_cfg touch_cfg = {
	.type = "touchscreen",
	.ops = &touch_ops,
};

static int qcom_of_hw_prober_probe(struct platform_device *pdev)
{
	struct touch_ctx ctx = {};
	struct device_node *node;
	int ret;

	ret = i2c_of_probe_component(&pdev->dev, &touch_cfg, &ctx);
	if (ret == -EPROBE_DEFER)
		return ret;

	for_each_node_by_name(node, "touchscreen") {
		if (of_device_is_available(node)) {
			dev_info(&pdev->dev, "touch controller: %pOFfP\n", node);
			of_node_put(node);
			return 0;
		}
	}
	dev_warn(&pdev->dev, "no touch controller answers (%d)\n", ret);
	return 0;
}

static struct platform_driver qcom_of_hw_prober_driver = {
	.probe	= qcom_of_hw_prober_probe,
	.driver	= {
		.name = DRV_NAME,
		.probe_type = PROBE_PREFER_ASYNCHRONOUS,
	},
};

static const char * const machines[] __initconst = {
	"xiaomi,ugg",
	"xiaomi,ugglite",
	NULL
};

static int __init qcom_of_hw_prober_init(void)
{
	struct platform_device *pdev;
	int ret;

	if (!of_machine_compatible_match(machines))
		return 0;

	ret = platform_driver_register(&qcom_of_hw_prober_driver);
	if (ret)
		return ret;

	pdev = platform_device_register_simple(DRV_NAME, PLATFORM_DEVID_NONE, NULL, 0);
	if (IS_ERR(pdev)) {
		platform_driver_unregister(&qcom_of_hw_prober_driver);
		return PTR_ERR(pdev);
	}
	return 0;
}
device_initcall(qcom_of_hw_prober_init);

MODULE_IMPORT_NS("I2C_OF_PROBER");
