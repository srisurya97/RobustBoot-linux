// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 FIXME
// Generated with linux-mdss-dsi-panel-driver-generator from vendor device tree:
//   Copyright (c) 2013, The Linux Foundation. All rights reserved. (FIXME)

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

struct ili9881c_ebbgdjn {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct msm89x7_panel common;
	struct gpio_desc *reset_gpio;
};

static const struct regulator_bulk_data ili9881c_ebbgdjn_supplies[] = {
	{ .supply = "vdd" },
	{ .supply = "vddio" },
	{ .supply = "vsp" },
	{ .supply = "vsn" },
};

static inline
struct ili9881c_ebbgdjn *to_ili9881c_ebbgdjn(struct drm_panel *panel)
{
	return container_of_const(panel, struct ili9881c_ebbgdjn, panel);
}

static void ili9881c_ebbgdjn_reset(struct drm_panel *panel)
{
	struct ili9881c_ebbgdjn *ctx = to_ili9881c_ebbgdjn(panel);

	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(5000, 6000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(10000, 11000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	msleep(80);
}

static int ili9881c_ebbgdjn_on(struct drm_panel *panel)
{
	struct ili9881c_ebbgdjn *ctx = to_ili9881c_ebbgdjn(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00, 0xff);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe5, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);
	mipi_dsi_usleep_range(&dsi_ctx, 10000, 11000);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);
	mipi_dsi_usleep_range(&dsi_ctx, 10000, 11000);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x11, 0x00);
	mipi_dsi_msleep(&dsi_ctx, 180);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x29, 0x00);
	mipi_dsi_dcs_set_tear_on_multi(&dsi_ctx, MIPI_DSI_DCS_TEAR_MODE_VBLANK);
	mipi_dsi_usleep_range(&dsi_ctx, 10000, 11000);
	mipi_dsi_dcs_set_display_brightness_multi(&dsi_ctx, 0xff0f);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_CONTROL_DISPLAY,
				     0x2c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_POWER_SAVE, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x68, 0x05);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_SET_CABC_MIN_BRIGHTNESS,
				     0x00, 0xff);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x03);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x03);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_MEMORY_START,
				     0x0c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x02);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x02);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x04, 0x16);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x05, 0x22);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x06, 0x40);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x07, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);

	return dsi_ctx.accum_err;
}

static int ili9881c_ebbgdjn_off(struct drm_panel *panel)
{
	struct ili9881c_ebbgdjn *ctx = to_ili9881c_ebbgdjn(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x98, 0x81, 0x00);
	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);
	mipi_dsi_usleep_range(&dsi_ctx, 10000, 11000);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 150);

	return dsi_ctx.accum_err;
}

/* Order, pauses and status from the vendor's device tree */
static const struct msm89x7_panel_desc ili9881c_ebbgdjn_desc = {
	.supplies = ili9881c_ebbgdjn_supplies,
	.num_supplies = ARRAY_SIZE(ili9881c_ebbgdjn_supplies),
	.on_ms = { 0, 0, 5, 5 },
	.off_ms = { 0, 0, 0, 1 },
	.init_us = 20000,
	.status = {
		{ .reg = 0x0a, .len = 1, .num = 1, .want = { 0x9c } },
		{ .reg = 0x0d, .len = 1, .num = 1, .want = { 0x00 } },
	},
	.num_status = 2,
	.max_errors = 1,
	.reset = ili9881c_ebbgdjn_reset,
	.on = ili9881c_ebbgdjn_on,
	.off = ili9881c_ebbgdjn_off,
};

static int ili9881c_ebbgdjn_prepare(struct drm_panel *panel)
{
	return msm89x7_panel_prepare(&to_ili9881c_ebbgdjn(panel)->common);
}

static int ili9881c_ebbgdjn_enable(struct drm_panel *panel)
{
	return msm89x7_panel_enable(&to_ili9881c_ebbgdjn(panel)->common);
}

static int ili9881c_ebbgdjn_disable(struct drm_panel *panel)
{
	return msm89x7_panel_disable(&to_ili9881c_ebbgdjn(panel)->common);
}

static int ili9881c_ebbgdjn_unprepare(struct drm_panel *panel)
{
	return msm89x7_panel_unprepare(&to_ili9881c_ebbgdjn(panel)->common);
}

static const struct drm_display_mode ili9881c_ebbgdjn_mode = {
	.clock = (720 + 114 + 8 + 180) * (1280 + 10 + 4 + 18) * 60 / 1000,
	.hdisplay = 720,
	.hsync_start = 720 + 114,
	.hsync_end = 720 + 114 + 8,
	.htotal = 720 + 114 + 8 + 180,
	.vdisplay = 1280,
	.vsync_start = 1280 + 10,
	.vsync_end = 1280 + 10 + 4,
	.vtotal = 1280 + 10 + 4 + 18,
	.width_mm = 62,
	.height_mm = 110,
	.type = DRM_MODE_TYPE_DRIVER,
};

static int ili9881c_ebbgdjn_get_modes(struct drm_panel *panel,
				      struct drm_connector *connector)
{
	to_ili9881c_ebbgdjn(panel)->common.connector = connector;

	return drm_connector_helper_get_modes_fixed(connector, &ili9881c_ebbgdjn_mode);
}

static const struct drm_panel_funcs ili9881c_ebbgdjn_panel_funcs = {
	.prepare = ili9881c_ebbgdjn_prepare,
	.enable = ili9881c_ebbgdjn_enable,
	.disable = ili9881c_ebbgdjn_disable,
	.unprepare = ili9881c_ebbgdjn_unprepare,
	.get_modes = ili9881c_ebbgdjn_get_modes,
};

static int ili9881c_ebbgdjn_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct ili9881c_ebbgdjn *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct ili9881c_ebbgdjn, panel,
				   &ili9881c_ebbgdjn_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);

	ret = msm89x7_panel_init(&ctx->common, &ili9881c_ebbgdjn_desc, &ctx->panel, dsi,
				 ctx->reset_gpio);
	if (ret)
		return ret;

	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_MODE_VIDEO_HSE | MIPI_DSI_MODE_NO_EOT_PACKET |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS;

	ctx->panel.prepare_prev_first = true;

	ret = drm_panel_of_backlight(&ctx->panel);
	if (ret)
		return dev_err_probe(dev, ret, "Failed to get backlight\n");

	ret = devm_drm_panel_add(dev, &ctx->panel);
	if (ret)
		return ret;

	return devm_mipi_dsi_attach(dev, dsi);
}

static const struct of_device_id ili9881c_ebbgdjn_of_match[] = {
	{ .compatible = "xiaomi,santoni-ili9881c-ebbgdjn" }, // FIXME
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, ili9881c_ebbgdjn_of_match);

static struct mipi_dsi_driver ili9881c_ebbgdjn_driver = {
	.probe = ili9881c_ebbgdjn_probe,
	.driver = {
		.name = "panel-xiaomi-santoni-ili9881c-ebbgdjn",
		.of_match_table = ili9881c_ebbgdjn_of_match,
	},
};
module_mipi_dsi_driver(ili9881c_ebbgdjn_driver);

MODULE_AUTHOR("linux-mdss-dsi-panel-driver-generator <fix@me>"); // FIXME
MODULE_DESCRIPTION("DRM driver for ili9881c_HD720p_video_EbbgDJN");
MODULE_LICENSE("GPL");
