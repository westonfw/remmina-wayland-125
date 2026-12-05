#pragma once
#include <gtk/gtk.h>

/* Present a decoded RDP frame at the compositor's preferred fractional scale.
 * Returns FALSE when normal GTK painting should be used. */
gboolean remmina_rdp_panel_draw(GtkWidget *widget, cairo_surface_t *image, int initial_percent);
void remmina_rdp_panel_hide(GtkWidget *widget);
