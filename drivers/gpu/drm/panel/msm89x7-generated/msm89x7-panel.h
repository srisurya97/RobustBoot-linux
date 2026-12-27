/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * What the panels of the msm89x7 phones have in common around their commands:
 * the vendor's supply order and pauses, and asking the panel whether it runs.
 */
#ifndef __MSM89X7_PANEL_H__
#define __MSM89X7_PANEL_H__

#include <linux/types.h>
#include <linux/workqueue.h>

struct drm_connector;
struct drm_panel;
struct gpio_desc;
struct mipi_dsi_device;
struct regulator_bulk_data;

#define MSM89X7_PANEL_MAX_SUPPLIES	4

/* Read @len bytes of @reg, the first @num must be @want; none: any answer does */
struct msm89x7_panel_status {
	u8 reg, len, num;
	u8 want[3];
};

struct msm89x7_panel_desc {
	/* In the order they go on; they go off the other way round */
	const struct regulator_bulk_data *supplies;
	u8 num_supplies;
	/* Pause after supply i went on, and before it goes off */
	u8 on_ms[MSM89X7_PANEL_MAX_SUPPLIES];
	u8 off_ms[MSM89X7_PANEL_MAX_SUPPLIES];
	/* From the end of the reset to the first command */
	u16 init_us;

	struct msm89x7_panel_status status[2];
	u8 num_status;
	/* Asked in low power mode */
	bool status_lpm;
	/* Wrong answers in a row until the panel counts as dead */
	u8 max_errors;

	void (*reset)(struct drm_panel *panel);
	int (*on)(struct drm_panel *panel);
	int (*off)(struct drm_panel *panel);
};

struct msm89x7_panel {
	const struct msm89x7_panel_desc *desc;
	struct drm_panel *panel;
	struct mipi_dsi_device *dsi;
	struct regulator_bulk_data *supplies;
	struct gpio_desc *reset_gpio;
	struct drm_connector *connector;
	struct delayed_work check;
	struct work_struct restart;
	unsigned int errors, restarts;
	bool runs;
};

int msm89x7_panel_init(struct msm89x7_panel *p, const struct msm89x7_panel_desc *desc,
		       struct drm_panel *panel, struct mipi_dsi_device *dsi,
		       struct gpio_desc *reset_gpio);
int msm89x7_panel_prepare(struct msm89x7_panel *p);
int msm89x7_panel_enable(struct msm89x7_panel *p);
int msm89x7_panel_disable(struct msm89x7_panel *p);
int msm89x7_panel_unprepare(struct msm89x7_panel *p);

#endif
