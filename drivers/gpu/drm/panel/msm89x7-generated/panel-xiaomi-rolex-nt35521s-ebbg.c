// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 FIXME
// Generated with linux-mdss-dsi-panel-driver-generator from vendor device tree:
//   Copyright (c) 2013, The Linux Foundation. All rights reserved. (FIXME)

#include <linux/delay.h>
#include <linux/device-id/of.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

#include "msm89x7-panel.h"

struct nt35521s_ebbg {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct msm89x7_panel common;
	struct gpio_desc *reset_gpio;
};

static const struct regulator_bulk_data nt35521s_ebbg_supplies[] = {
	{ .supply = "vdd" },
	{ .supply = "vddio" },
	{ .supply = "vsp" },
	{ .supply = "vsn" },
};

static inline struct nt35521s_ebbg *to_nt35521s_ebbg(struct drm_panel *panel)
{
	return container_of_const(panel, struct nt35521s_ebbg, panel);
}

static void nt35521s_ebbg_reset(struct drm_panel *panel)
{
	struct nt35521s_ebbg *ctx = to_nt35521s_ebbg(panel);

	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(5000, 6000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(10000, 11000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	msleep(80);
}

static int nt35521s_ebbg_on(struct drm_panel *panel)
{
	struct nt35521s_ebbg *ctx = to_nt35521s_ebbg(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	ctx->dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xf0,
					 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xb1, 0x6c);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0x64, 0x07);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xcc, 0x40, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xd1,
					 0x00, 0x00, 0x00, 0x01, 0x01, 0x01,
					 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
					 0x02, 0x02, 0x02, 0x02);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xd7,
					 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xd8,
					 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xf0,
					 0x55, 0xaa, 0x52, 0x00, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xff,
					 0xaa, 0x55, 0x25, 0x01);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0x6f, 0x1a);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xf7, 0x05);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0x6f, 0x16);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xf7, 0x10);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0x6f, 0x10);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xf7, 0x1d);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0xff,
					 0xaa, 0x55, 0x25, 0x00);
	mipi_dsi_generic_write_seq_multi(&dsi_ctx, 0x35, 0x00);
	mipi_dsi_dcs_exit_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);
	mipi_dsi_dcs_set_display_on_multi(&dsi_ctx);
	// WARNING: Ignoring weird SET_MAXIMUM_RETURN_PACKET_SIZE

	return dsi_ctx.accum_err;
}

static int nt35521s_ebbg_off(struct drm_panel *panel)
{
	struct nt35521s_ebbg *ctx = to_nt35521s_ebbg(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	ctx->dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);

	return dsi_ctx.accum_err;
}

/* Order, pauses and status from the vendor's device tree */
static const struct msm89x7_panel_desc nt35521s_ebbg_desc = {
	.supplies = nt35521s_ebbg_supplies,
	.num_supplies = ARRAY_SIZE(nt35521s_ebbg_supplies),
	.on_ms = { 0, 0, 0, 10 },
	.off_ms = { 0, 0, 3, 1 },
	.init_us = 50000,
	.status = {
		{ .reg = 0x0a, .len = 1, .num = 1, .want = { 0x9c } },
	},
	.num_status = 1,
	.status_lpm = true,
	.max_errors = 1,
	.reset = nt35521s_ebbg_reset,
	.on = nt35521s_ebbg_on,
	.off = nt35521s_ebbg_off,
};

static int nt35521s_ebbg_prepare(struct drm_panel *panel)
{
	return msm89x7_panel_prepare(&to_nt35521s_ebbg(panel)->common);
}

static int nt35521s_ebbg_enable(struct drm_panel *panel)
{
	return msm89x7_panel_enable(&to_nt35521s_ebbg(panel)->common);
}

static int nt35521s_ebbg_disable(struct drm_panel *panel)
{
	return msm89x7_panel_disable(&to_nt35521s_ebbg(panel)->common);
}

static int nt35521s_ebbg_unprepare(struct drm_panel *panel)
{
	return msm89x7_panel_unprepare(&to_nt35521s_ebbg(panel)->common);
}

static const struct drm_display_mode nt35521s_ebbg_mode = {
	.clock = (720 + 240 + 20 + 241) * (1280 + 35 + 2 + 28) * 60 / 1000,
	.hdisplay = 720,
	.hsync_start = 720 + 240,
	.hsync_end = 720 + 240 + 20,
	.htotal = 720 + 240 + 20 + 241,
	.vdisplay = 1280,
	.vsync_start = 1280 + 35,
	.vsync_end = 1280 + 35 + 2,
	.vtotal = 1280 + 35 + 2 + 28,
	.width_mm = 62,
	.height_mm = 110,
	.type = DRM_MODE_TYPE_DRIVER,
};

static int nt35521s_ebbg_get_modes(struct drm_panel *panel,
				   struct drm_connector *connector)
{
	to_nt35521s_ebbg(panel)->common.connector = connector;

	return drm_connector_helper_get_modes_fixed(connector, &nt35521s_ebbg_mode);
}

static const struct drm_panel_funcs nt35521s_ebbg_panel_funcs = {
	.prepare = nt35521s_ebbg_prepare,
	.enable = nt35521s_ebbg_enable,
	.disable = nt35521s_ebbg_disable,
	.unprepare = nt35521s_ebbg_unprepare,
	.get_modes = nt35521s_ebbg_get_modes,
};

static int nt35521s_ebbg_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct nt35521s_ebbg *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct nt35521s_ebbg, panel,
				   &nt35521s_ebbg_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);

	ret = msm89x7_panel_init(&ctx->common, &nt35521s_ebbg_desc, &ctx->panel, dsi,
				 ctx->reset_gpio);
	if (ret)
		return ret;

	dsi->lanes = 3;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_HSE |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS |
			  MIPI_DSI_MODE_VIDEO_NO_HBP;

	ctx->panel.prepare_prev_first = true;

	ret = drm_panel_of_backlight(&ctx->panel);
	if (ret)
		return dev_err_probe(dev, ret, "Failed to get backlight\n");

	ret = devm_drm_panel_add(dev, &ctx->panel);
	if (ret)
		return ret;

	return devm_mipi_dsi_attach(dev, dsi);
}

static const struct of_device_id nt35521s_ebbg_of_match[] = {
	{ .compatible = "xiaomi,rolex-nt35521s-ebbg" }, // FIXME
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, nt35521s_ebbg_of_match);

static struct mipi_dsi_driver nt35521s_ebbg_driver = {
	.probe = nt35521s_ebbg_probe,
	.driver = {
		.name = "panel-xiaomi-rolex-nt35521s-ebbg",
		.of_match_table = nt35521s_ebbg_of_match,
	},
};
module_mipi_dsi_driver(nt35521s_ebbg_driver);

MODULE_AUTHOR("linux-mdss-dsi-panel-driver-generator <fix@me>"); // FIXME
MODULE_DESCRIPTION("DRM driver for nt35521s_HD720p_video_EBBG_c3a");
MODULE_LICENSE("GPL");
