// SPDX-License-Identifier: GPL-2.0-only
/*
 * Which panel a phone has, by the name its bootloader gives (mdss_mdp.panel= on
 * the command line). Factories fit panels of several makers into one model, and
 * only the bootloader knows which: Android's kernel takes it from there too.
 *
 * A panel node with "qcom,bootloader-panels" lists pairs of strings, the name the
 * bootloader uses and the compatible here. The right one becomes the node's
 * compatible before any driver is bound. For a panel that is not in the list
 * the display controller stays off, and with it the framebuffer the bootloader
 * set up (simple-framebuffer) in use.
 */

#include <linux/init.h>
#include <linux/of.h>
#include <linux/printk.h>
#include <linux/slab.h>
#include <linux/string.h>

static int __init set_string(struct device_node *np, const char *name, const char *value)
{
	struct property *prop = kzalloc(sizeof(*prop), GFP_KERNEL);

	if (!prop)
		return -ENOMEM;
	prop->name = kstrdup(name, GFP_KERNEL);
	prop->value = kstrdup(value, GFP_KERNEL);
	prop->length = strlen(value) + 1;
	if (!prop->name || !prop->value)
		return -ENOMEM;
	return of_update_property(np, prop);
}

/* mdss_mdp.panel=1:dsi:0:<name>:1:none:cfg:single_dsi */
static bool __init bootloader_panel(char *name, size_t size)
{
	const char *p = strstr(boot_command_line, "mdss_mdp.panel=");
	int i;

	for (i = 0; p && i < 3; i++) {
		p = strpbrk(p, ": ");
		if (!p || *p == ' ')
			return false;
		p++;
	}
	if (!p)
		return false;
	strscpy(name, p, min(size, strcspn(p, ": ") + 1));
	return *name;
}

static int __init qcom_bootloader_panel_init(void)
{
	struct device_node *np;
	char name[96];

	if (!bootloader_panel(name, sizeof(name)))
		return 0;

	for_each_node_with_property(np, "qcom,bootloader-panels") {
		int i, n = of_property_count_strings(np, "qcom,bootloader-panels");
		const char *from, *to;

		for (i = 0; i + 1 < n; i += 2) {
			if (of_property_read_string_index(np, "qcom,bootloader-panels", i, &from) ||
			    of_property_read_string_index(np, "qcom,bootloader-panels", i + 1, &to))
				continue;
			if (!strcmp(from, name))
				break;
		}
		if (i + 1 < n) {
			pr_info("bootloader panel: %s is %s\n", name, to);
			set_string(np, "compatible", to);
		} else {
			struct device_node *dsi = of_get_parent(np);
			struct device_node *mdss = of_get_parent(dsi);

			pr_warn("bootloader panel: no driver for %s, the bootloader's framebuffer stays\n", name);
			if (mdss)
				set_string(mdss, "status", "disabled");
			of_node_put(mdss);
			of_node_put(dsi);
		}
	}
	return 0;
}
core_initcall(qcom_bootloader_panel_init);
