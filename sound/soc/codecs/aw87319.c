// SPDX-License-Identifier: GPL-2.0-only
/*
 * Awinic AW87319: a class K speaker amplifier with a boost converter of its own,
 * between an analog output of a codec and the speaker. It is set over I2C and
 * switched on for as long as DAPM wants it.
 *
 * The settings are Xiaomi's, from the kernel they published for the Redmi 4X
 * (santoni), as is the order of the start.
 */

#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <sound/soc.h>

#define AW87319_SYSCTRL		0x01
#define AW87319_SYSCTRL_OFF	0x00
#define AW87319_SYSCTRL_BOOST	0x03	/* chip and boost */
#define AW87319_SYSCTRL_ON	0x07	/* and the amplifier */
#define AW87319_MAX_REG		0x64

struct aw87319 {
	struct regmap *regmap;
	struct gpio_desc *reset_gpio;
};

static const struct reg_sequence aw87319_speaker[] = {
	{ 0x64, 0x2c },
	{ 0x02, 0x28 },
	{ 0x03, 0x05 },
	{ 0x04, 0x04 },
	{ 0x05, 0x0d },
	{ 0x06, 0x03 },
	{ 0x07, 0x52 },
	{ 0x08, 0x28 },
	{ 0x09, 0x02 },
	{ AW87319_SYSCTRL, AW87319_SYSCTRL_BOOST },
	{ AW87319_SYSCTRL, AW87319_SYSCTRL_ON },
};

static void aw87319_power(struct aw87319 *aw, bool on)
{
	gpiod_set_value_cansleep(aw->reset_gpio, 1);
	usleep_range(1000, 2000);
	if (on) {
		gpiod_set_value_cansleep(aw->reset_gpio, 0);
		usleep_range(10000, 11000);
	}
}

static int aw87319_pa_event(struct snd_soc_dapm_widget *w,
			    struct snd_kcontrol *kcontrol, int event)
{
	struct snd_soc_component *component = snd_soc_dapm_to_component(w->dapm);
	struct aw87319 *aw = snd_soc_component_get_drvdata(component);
	int ret;

	switch (event) {
	case SND_SOC_DAPM_POST_PMU:
		aw87319_power(aw, true);
		ret = regmap_multi_reg_write(aw->regmap, aw87319_speaker,
					     ARRAY_SIZE(aw87319_speaker));
		if (ret)
			dev_err(component->dev, "cannot switch on: %d\n", ret);
		return ret;
	case SND_SOC_DAPM_PRE_PMD:
		regmap_write(aw->regmap, AW87319_SYSCTRL, AW87319_SYSCTRL_OFF);
		aw87319_power(aw, false);
		break;
	}

	return 0;
}

static const struct snd_soc_dapm_widget aw87319_dapm_widgets[] = {
	SND_SOC_DAPM_INPUT("IN"),
	SND_SOC_DAPM_OUT_DRV_E("PA", SND_SOC_NOPM, 0, 0, NULL, 0, aw87319_pa_event,
			       SND_SOC_DAPM_POST_PMU | SND_SOC_DAPM_PRE_PMD),
	SND_SOC_DAPM_OUTPUT("OUT"),
};

static const struct snd_soc_dapm_route aw87319_dapm_routes[] = {
	{ "PA", NULL, "IN" },
	{ "OUT", NULL, "PA" },
};

static const struct snd_soc_component_driver aw87319_component = {
	.dapm_widgets = aw87319_dapm_widgets,
	.num_dapm_widgets = ARRAY_SIZE(aw87319_dapm_widgets),
	.dapm_routes = aw87319_dapm_routes,
	.num_dapm_routes = ARRAY_SIZE(aw87319_dapm_routes),
};

static const struct regmap_config aw87319_regmap = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = AW87319_MAX_REG,
};

static int aw87319_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct aw87319 *aw;
	unsigned int val;
	int ret;

	aw = devm_kzalloc(dev, sizeof(*aw), GFP_KERNEL);
	if (!aw)
		return -ENOMEM;
	i2c_set_clientdata(client, aw);

	aw->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(aw->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(aw->reset_gpio), "no reset GPIO\n");

	aw->regmap = devm_regmap_init_i2c(client, &aw87319_regmap);
	if (IS_ERR(aw->regmap))
		return PTR_ERR(aw->regmap);

	/* some phones of a model come with another amplifier, or none */
	aw87319_power(aw, true);
	ret = regmap_read(aw->regmap, AW87319_SYSCTRL, &val);
	aw87319_power(aw, false);
	if (ret)
		return dev_err_probe(dev, -ENODEV, "does not answer: %d\n", ret);

	return devm_snd_soc_register_component(dev, &aw87319_component, NULL, 0);
}

static const struct of_device_id aw87319_of_match[] = {
	{ .compatible = "awinic,aw87319" },
	{ }
};
MODULE_DEVICE_TABLE(of, aw87319_of_match);

static struct i2c_driver aw87319_driver = {
	.driver = {
		.name = "aw87319",
		.of_match_table = aw87319_of_match,
	},
	.probe = aw87319_probe,
};
module_i2c_driver(aw87319_driver);

MODULE_DESCRIPTION("Awinic AW87319 speaker amplifier driver");
MODULE_LICENSE("GPL");
