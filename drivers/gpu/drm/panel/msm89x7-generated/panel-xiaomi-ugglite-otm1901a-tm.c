// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 FIXME
// Generated with linux-mdss-dsi-panel-driver-generator from vendor device tree:
//   Copyright (c) 2013, The Linux Foundation. All rights reserved. (FIXME)

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/device-id/of.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>

#include <video/mipi_display.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

#include "msm89x7-panel.h"

struct tm_otm1901a {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct msm89x7_panel common;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *backlight_gpio;
};

static const struct regulator_bulk_data tm_otm1901a_supplies[] = {
	{ .supply = "vddio" },
	{ .supply = "avdd" },
	{ .supply = "avee" },
};

static inline struct tm_otm1901a *to_tm_otm1901a(struct drm_panel *panel)
{
	return container_of_const(panel, struct tm_otm1901a, panel);
}

static void tm_otm1901a_reset(struct drm_panel *panel)
{
	struct tm_otm1901a *ctx = to_tm_otm1901a(panel);

	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(10000, 11000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	msleep(20);
}

static int tm_otm1901a_on(struct drm_panel *panel)
{
	struct tm_otm1901a *ctx = to_tm_otm1901a(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x19, 0x01, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x19, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x1c, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x1c, 0x05);
	mipi_dsi_dcs_set_column_address_multi(&dsi_ctx, 0x0000, 0x02cf);
	mipi_dsi_dcs_set_page_address_multi(&dsi_ctx, 0x0000, 0x04ff);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x90);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd7, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x91);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd7, 0xc8);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xba);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc0, 0xc2, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xca, 0x02);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xca, 0x80);
	mipi_dsi_dcs_set_tear_on_multi(&dsi_ctx, MIPI_DSI_DCS_TEAR_MODE_VBLANK);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc1);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x77);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x86);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf3, 0xe0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x11, 0x00);
	mipi_dsi_msleep(&dsi_ctx, 30);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x29, 0x00);
	mipi_dsi_usleep_range(&dsi_ctx, 10000, 11000);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_CONTROL_DISPLAY,
				     0x24);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_POWER_SAVE, 0x00);

	return dsi_ctx.accum_err;
}

static int tm_otm1901a_off(struct drm_panel *panel)
{
	struct tm_otm1901a *ctx = to_tm_otm1901a(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 53);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);

	return dsi_ctx.accum_err;
}

/* Order, pauses and status from the vendor's device tree */
static const struct msm89x7_panel_desc tm_otm1901a_desc = {
	.supplies = tm_otm1901a_supplies,
	.num_supplies = ARRAY_SIZE(tm_otm1901a_supplies),
	.on_ms = { 0, 2, 12 },
	.off_ms = { 0, 2, 15 },
	.status = {
		{ .reg = 0xac, .len = 1, .num = 1, .want = { 0x00 } },
	},
	.num_status = 1,
	.status_lpm = true,
	.max_errors = 3,
	.reset = tm_otm1901a_reset,
	.on = tm_otm1901a_on,
	.off = tm_otm1901a_off,
};

static int tm_otm1901a_prepare(struct drm_panel *panel)
{
	return msm89x7_panel_prepare(&to_tm_otm1901a(panel)->common);
}

static int tm_otm1901a_enable(struct drm_panel *panel)
{
	return msm89x7_panel_enable(&to_tm_otm1901a(panel)->common);
}

static int tm_otm1901a_disable(struct drm_panel *panel)
{
	return msm89x7_panel_disable(&to_tm_otm1901a(panel)->common);
}

static int tm_otm1901a_unprepare(struct drm_panel *panel)
{
	return msm89x7_panel_unprepare(&to_tm_otm1901a(panel)->common);
}

static const struct drm_display_mode tm_otm1901a_mode = {
	.clock = (720 + 96 + 4 + 96) * (1280 + 14 + 1 + 9) * 60 / 1000,
	.hdisplay = 720,
	.hsync_start = 720 + 96,
	.hsync_end = 720 + 96 + 4,
	.htotal = 720 + 96 + 4 + 96,
	.vdisplay = 1280,
	.vsync_start = 1280 + 14,
	.vsync_end = 1280 + 14 + 1,
	.vtotal = 1280 + 14 + 1 + 9,
	.width_mm = 68,
	.height_mm = 121,
	.type = DRM_MODE_TYPE_DRIVER,
};

static int tm_otm1901a_get_modes(struct drm_panel *panel,
				 struct drm_connector *connector)
{
	to_tm_otm1901a(panel)->common.connector = connector;

	return drm_connector_helper_get_modes_fixed(connector, &tm_otm1901a_mode);
}

static const struct drm_panel_funcs tm_otm1901a_panel_funcs = {
	.prepare = tm_otm1901a_prepare,
	.enable = tm_otm1901a_enable,
	.disable = tm_otm1901a_disable,
	.unprepare = tm_otm1901a_unprepare,
	.get_modes = tm_otm1901a_get_modes,
};

static int tm_otm1901a_bl_update_status(struct backlight_device *bl)
{
	struct mipi_dsi_device *dsi = bl_get_data(bl);
	struct tm_otm1901a *ctx = mipi_dsi_get_drvdata(dsi);
	u16 brightness = backlight_get_brightness(bl);
	int ret;

	gpiod_set_value_cansleep(ctx->backlight_gpio, !!brightness);

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	ret = mipi_dsi_dcs_set_display_brightness(dsi, brightness);
	if (ret < 0)
		return ret;

	dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	return 0;
}

static const struct backlight_ops tm_otm1901a_bl_ops = {
	.update_status = tm_otm1901a_bl_update_status,
};

static struct backlight_device *
tm_otm1901a_create_backlight(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 255,
		.max_brightness = 255,
	};

	return devm_backlight_device_register(dev, dev_name(dev), dev, dsi,
					      &tm_otm1901a_bl_ops, &props);
}

static int tm_otm1901a_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct tm_otm1901a *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct tm_otm1901a, panel,
				   &tm_otm1901a_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->backlight_gpio = devm_gpiod_get(dev, "backlight", GPIOD_OUT_LOW);
	if (IS_ERR(ctx->backlight_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->backlight_gpio),
				     "Failed to get backlight-gpios\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);

	ret = msm89x7_panel_init(&ctx->common, &tm_otm1901a_desc, &ctx->panel, dsi,
				 ctx->reset_gpio);
	if (ret)
		return ret;

	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_MODE_VIDEO_HSE |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS | MIPI_DSI_MODE_LPM;

	ctx->panel.prepare_prev_first = true;

	ctx->panel.backlight = tm_otm1901a_create_backlight(dsi);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(dev, PTR_ERR(ctx->panel.backlight),
				     "Failed to create backlight\n");

	ret = devm_drm_panel_add(dev, &ctx->panel);
	if (ret)
		return ret;

	return devm_mipi_dsi_attach(dev, dsi);
}

static const struct of_device_id tm_otm1901a_of_match[] = {
	{ .compatible = "xiaomi,ugglite-otm1901a-tm" }, // FIXME
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, tm_otm1901a_of_match);

static struct mipi_dsi_driver tm_otm1901a_driver = {
	.probe = tm_otm1901a_probe,
	.driver = {
		.name = "panel-xiaomi-ugglite-otm1901a-tm",
		.of_match_table = tm_otm1901a_of_match,
	},
};
module_mipi_dsi_driver(tm_otm1901a_driver);

MODULE_AUTHOR("linux-mdss-dsi-panel-driver-generator <fix@me>"); // FIXME
MODULE_DESCRIPTION("DRM driver for tm otm1901a 720p video mode dsi panel");
MODULE_LICENSE("GPL");
