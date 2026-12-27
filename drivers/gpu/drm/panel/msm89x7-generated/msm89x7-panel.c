// SPDX-License-Identifier: GPL-2.0-only
/*
 * What the vendor's kernel does around a panel's commands, for the panels of
 * the msm89x7 phones: supplies one after the other with their pauses, the
 * pause after the reset, and asking the panel whether it runs, at its start
 * and every five seconds. A panel that does not is started again.
 */

#include <linux/delay.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>

#include <video/mipi_display.h>

#include <drm/drm_atomic_helper.h>
#include <drm/drm_connector.h>
#include <drm/drm_crtc.h>
#include <drm/drm_drv.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modeset_lock.h>
#include <drm/drm_panel.h>

#include "msm89x7-panel.h"

#define PANEL_STARTS		3
#define PANEL_RESTARTS		3
#define PANEL_CHECK_MS		5000

static int panel_power_on(struct msm89x7_panel *p)
{
	int i, ret;

	for (i = 0; i < p->desc->num_supplies; i++) {
		ret = regulator_enable(p->supplies[i].consumer);
		if (ret) {
			dev_err(&p->dsi->dev, "Failed to enable %s: %d\n",
				p->supplies[i].supply, ret);
			while (--i >= 0)
				regulator_disable(p->supplies[i].consumer);
			return ret;
		}
		if (p->desc->on_ms[i])
			fsleep(p->desc->on_ms[i] * USEC_PER_MSEC);
	}

	return 0;
}

static void panel_power_off(struct msm89x7_panel *p)
{
	int i;

	gpiod_set_value_cansleep(p->reset_gpio, 1);
	for (i = p->desc->num_supplies - 1; i >= 0; i--) {
		if (p->desc->off_ms[i])
			fsleep(p->desc->off_ms[i] * USEC_PER_MSEC);
		regulator_disable(p->supplies[i].consumer);
	}
}

/* Not mipi_dsi_dcs_read(): that takes the mode from dsi->mode_flags, which others change */
static bool panel_answers(struct msm89x7_panel *p)
{
	const struct mipi_dsi_host_ops *ops = p->dsi->host->ops;
	int i;

	for (i = 0; i < p->desc->num_status; i++) {
		const struct msm89x7_panel_status *s = &p->desc->status[i];
		u8 got[4] = {};
		struct mipi_dsi_msg msg = {
			.channel = p->dsi->channel,
			.type = MIPI_DSI_DCS_READ,
			.flags = p->desc->status_lpm ? MIPI_DSI_MSG_USE_LPM : 0,
			.tx_buf = &s->reg,
			.tx_len = 1,
			.rx_buf = got,
			.rx_len = s->len,
		};
		ssize_t ret = ops->transfer(p->dsi->host, &msg);

		if (ret <= 0 || ret < s->num || memcmp(got, s->want, s->num)) {
			dev_warn(&p->dsi->dev, "panel: %#04x is %*ph, not %*ph (%zd)\n",
				 s->reg, s->len, got, s->num, s->want, ret);
			return false;
		}
	}

	return true;
}

int msm89x7_panel_prepare(struct msm89x7_panel *p)
{
	struct device *dev = &p->dsi->dev;
	int ret, start;

	p->runs = false;

	for (start = 1; ; start++) {
		ret = panel_power_on(p);
		if (ret)
			return ret;

		p->desc->reset(p->panel);
		if (p->desc->init_us)
			fsleep(p->desc->init_us);

		ret = p->desc->on(p->panel);
		if (ret < 0) {
			dev_err(dev, "Failed to initialize panel: %d\n", ret);
		} else if (!p->desc->num_status) {
			return 0;
		} else if (panel_answers(p)) {
			p->runs = true;
			if (start > 1)
				dev_info(dev, "panel runs after start %d\n", start);
			return 0;
		}

		/* The last start stays: it may show a picture all the same */
		if (start == PANEL_STARTS)
			break;
		panel_power_off(p);
		msleep(200);
	}

	if (ret < 0)
		panel_power_off(p);
	return ret < 0 ? ret : 0;
}
EXPORT_SYMBOL_GPL(msm89x7_panel_prepare);

int msm89x7_panel_unprepare(struct msm89x7_panel *p)
{
	int ret = p->desc->off(p->panel);

	if (ret < 0)
		dev_err(&p->dsi->dev, "Failed to un-initialize panel: %d\n", ret);

	panel_power_off(p);

	return 0;
}
EXPORT_SYMBOL_GPL(msm89x7_panel_unprepare);

/* Only a panel that answered as expected at its start can be found dead later */
int msm89x7_panel_enable(struct msm89x7_panel *p)
{
	p->errors = 0;
	if (p->runs)
		schedule_delayed_work(&p->check, msecs_to_jiffies(PANEL_CHECK_MS));

	return 0;
}
EXPORT_SYMBOL_GPL(msm89x7_panel_enable);

int msm89x7_panel_disable(struct msm89x7_panel *p)
{
	cancel_delayed_work_sync(&p->check);

	return 0;
}
EXPORT_SYMBOL_GPL(msm89x7_panel_disable);

/* Takes no modeset lock: msm89x7_panel_disable() waits for it with those held */
static void panel_check(struct work_struct *work)
{
	struct msm89x7_panel *p = container_of(to_delayed_work(work), struct msm89x7_panel, check);

	if (panel_answers(p)) {
		p->errors = 0;
		p->restarts = 0;
	} else if (++p->errors >= p->desc->max_errors) {
		if (p->restarts++ < PANEL_RESTARTS) {
			dev_warn(&p->dsi->dev, "panel does not run any more, starting it again\n");
			schedule_work(&p->restart);
		} else {
			dev_err(&p->dsi->dev, "panel stays dead, not checked any more\n");
		}
		return;
	}

	schedule_delayed_work(&p->check, msecs_to_jiffies(PANEL_CHECK_MS));
}

static void panel_restart(struct work_struct *work)
{
	struct msm89x7_panel *p = container_of(work, struct msm89x7_panel, restart);
	struct drm_connector *connector = p->connector;
	struct drm_modeset_acquire_ctx ctx;
	struct drm_crtc *crtc;
	int ret;

	if (!connector)
		return;

	DRM_MODESET_LOCK_ALL_BEGIN(connector->dev, ctx, 0, ret);
	crtc = connector->state ? connector->state->crtc : NULL;
	if (crtc && crtc->state->active)
		ret = drm_atomic_helper_reset_crtc(crtc, &ctx);
	DRM_MODESET_LOCK_ALL_END(connector->dev, ctx, ret);

	if (ret)
		dev_err(&p->dsi->dev, "Failed to start the panel again: %d\n", ret);
}

static void panel_stop_works(void *data)
{
	struct msm89x7_panel *p = data;

	cancel_delayed_work_sync(&p->check);
	cancel_work_sync(&p->restart);
}

int msm89x7_panel_init(struct msm89x7_panel *p, const struct msm89x7_panel_desc *desc,
		       struct drm_panel *panel, struct mipi_dsi_device *dsi,
		       struct gpio_desc *reset_gpio)
{
	int ret;

	p->desc = desc;
	p->panel = panel;
	p->dsi = dsi;
	p->reset_gpio = reset_gpio;
	INIT_DELAYED_WORK(&p->check, panel_check);
	INIT_WORK(&p->restart, panel_restart);

	ret = devm_regulator_bulk_get_const(&dsi->dev, desc->num_supplies,
					    desc->supplies, &p->supplies);
	if (ret < 0)
		return ret;

	return devm_add_action_or_reset(&dsi->dev, panel_stop_works, p);
}
EXPORT_SYMBOL_GPL(msm89x7_panel_init);

MODULE_DESCRIPTION("Common part of the msm89x7 panel drivers");
MODULE_LICENSE("GPL");
