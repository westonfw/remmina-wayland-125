#define _GNU_SOURCE
#include "rdp_panel.h"
#include <gdk/gdkwayland.h>
#include <wayland-client.h>
#include "viewporter-client.h"
#include "fractional-scale-client.h"
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>

#define PANEL_KEY "remmina-rdp-panel"
typedef struct Panel Panel;
typedef struct {
	Panel *panel;
	struct wl_buffer *buffer;
	void *data;
	size_t bytes;
	int width, height;
	gboolean busy;
} Slot;

struct Panel {
	GtkWidget *widget;
	struct wl_shm *shm;
	struct wl_subcompositor *subcompositor;
	struct wp_viewporter *viewporter;
	struct wp_fractional_scale_manager_v1 *scale_manager;
	struct wp_fractional_scale_v1 *scale;
	struct wl_surface *surface, *parent;
	struct wl_subsurface *subsurface;
	struct wp_viewport *viewport;
	Slot slots[3];
	int scale120, last_width, last_height;
	gboolean waiting, visible;
};

static void global(void *data, struct wl_registry *registry, uint32_t id,
		   const char *interface, uint32_t version)
{
	Panel *p = data;
#define BIND(field, iface) if (!strcmp(interface, iface##_interface.name) && !p->field) { \
	p->field = wl_registry_bind(registry, id, &iface##_interface, 1); \
	wl_proxy_set_queue((struct wl_proxy *)p->field, NULL); }
	BIND(shm, wl_shm)
	BIND(subcompositor, wl_subcompositor)
	BIND(viewporter, wp_viewporter)
	BIND(scale_manager, wp_fractional_scale_manager_v1)
#undef BIND
}

static void removed(void *data, struct wl_registry *registry, uint32_t id) {}
static const struct wl_registry_listener globals = {global, removed};

static void preferred(void *data, struct wp_fractional_scale_v1 *scale, uint32_t value)
{
	Panel *p = data;
	if (value && value <= 600) {
		p->scale120 = value;
		p->last_width = 0;
		gtk_widget_queue_draw(p->widget);
	}
}
static const struct wp_fractional_scale_v1_listener scales = {preferred};

static void release(void *data, struct wl_buffer *buffer)
{
	Slot *s = data;
	s->busy = FALSE;
	if (s->panel->waiting) {
		s->panel->waiting = FALSE;
		gtk_widget_queue_draw(s->panel->widget);
	}
}
static const struct wl_buffer_listener released = {release};

static void clear_slot(Slot *s)
{
	if (s->buffer) wl_buffer_destroy(s->buffer);
	if (s->data) munmap(s->data, s->bytes);
	*s = (Slot){0};
}

static gboolean allocate(Panel *p, Slot *s, int w, int h)
{
	size_t bytes = (size_t)w * h * 4;
	int fd = memfd_create("remmina-rdp-display", MFD_CLOEXEC);
	if (fd < 0) return FALSE;
	if (ftruncate(fd, bytes) != 0) { close(fd); return FALSE; }
	void *addr = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (addr == MAP_FAILED) { close(fd); return FALSE; }
	struct wl_shm_pool *pool = wl_shm_create_pool(p->shm, fd, bytes);
	close(fd);
	struct wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_XRGB8888);
	wl_shm_pool_destroy(pool);
	*s = (Slot){p, buffer, addr, bytes, w, h, FALSE};
	wl_buffer_add_listener(buffer, &released, s);
	return TRUE;
}

static void dispose(gpointer data)
{
	Panel *p = data;
	if (p->scale) wp_fractional_scale_v1_destroy(p->scale);
	if (p->viewport) wp_viewport_destroy(p->viewport);
	if (p->subsurface) wl_subsurface_destroy(p->subsurface);
	if (p->surface) wl_surface_destroy(p->surface);
	for (size_t i = 0; i < G_N_ELEMENTS(p->slots); i++) clear_slot(&p->slots[i]);
	if (p->scale_manager) wp_fractional_scale_manager_v1_destroy(p->scale_manager);
	if (p->viewporter) wp_viewporter_destroy(p->viewporter);
	if (p->subcompositor) wl_subcompositor_destroy(p->subcompositor);
	if (p->shm) wl_shm_destroy(p->shm);
	g_free(p);
}

static Panel *create_panel(GtkWidget *widget, struct wl_surface *parent, int percent)
{
	GdkDisplay *gdk = gtk_widget_get_display(widget);
	struct wl_display *display = gdk_wayland_display_get_wl_display(gdk);
	struct wl_compositor *compositor = gdk_wayland_display_get_wl_compositor(gdk);
	Panel *p = g_new0(Panel, 1);
	p->widget = widget;
	p->parent = parent;
	p->scale120 = percent * 120 / 100;
	struct wl_event_queue *queue = wl_display_create_queue(display);
	struct wl_display *wrapper = wl_proxy_create_wrapper(display);
	wl_proxy_set_queue((struct wl_proxy *)wrapper, queue);
	struct wl_registry *registry = wl_display_get_registry(wrapper);
	wl_proxy_wrapper_destroy(wrapper);
	wl_registry_add_listener(registry, &globals, p);
	int result = wl_display_roundtrip_queue(display, queue);
	wl_registry_destroy(registry);
	wl_event_queue_destroy(queue);
	if (result < 0 || !p->subcompositor || !p->shm || !p->viewporter || !p->scale_manager) {
		dispose(p);
		return NULL;
	}
	p->surface = wl_compositor_create_surface(compositor);
	p->subsurface = wl_subcompositor_get_subsurface(p->subcompositor, p->surface, parent);
	wl_subsurface_set_desync(p->subsurface);
	/* GTK remains responsible for keyboard, mouse, scroll and focus events. */
	struct wl_region *empty = wl_compositor_create_region(compositor);
	wl_surface_set_input_region(p->surface, empty);
	wl_region_destroy(empty);
	p->viewport = wp_viewporter_get_viewport(p->viewporter, p->surface);
	p->scale = wp_fractional_scale_manager_v1_get_fractional_scale(p->scale_manager, p->surface);
	wp_fractional_scale_v1_add_listener(p->scale, &scales, p);
	g_object_set_data_full(G_OBJECT(widget), PANEL_KEY, p, dispose);
	return p;
}

void remmina_rdp_panel_hide(GtkWidget *widget)
{
	Panel *p = g_object_get_data(G_OBJECT(widget), PANEL_KEY);
	if (p && p->visible) {
		wl_surface_attach(p->surface, NULL, 0, 0);
		wl_surface_commit(p->surface);
		p->visible = FALSE;
		gtk_widget_queue_draw(widget);
	}
}

gboolean remmina_rdp_panel_draw(GtkWidget *widget, cairo_surface_t *image, int percent)
{
	GtkWidget *top = gtk_widget_get_toplevel(widget);
	int x, y;
	if (!gtk_widget_get_mapped(widget) || !GTK_IS_WINDOW(top) ||
	    !GDK_IS_WAYLAND_DISPLAY(gtk_widget_get_display(widget)) ||
	    cairo_image_surface_get_format(image) != CAIRO_FORMAT_RGB24 ||
	    !gtk_widget_translate_coordinates(widget, top, 0, 0, &x, &y))
		return FALSE;
	GdkWindow *window = gtk_widget_get_window(top);
	if (!window) return FALSE;
	/* A nested RDP session needs the frame in the GTK window that Mutter captures. */
	GdkMonitor *monitor = gdk_display_get_monitor_at_window(gtk_widget_get_display(widget), window);
	if (monitor && g_strcmp0(gdk_monitor_get_manufacturer(monitor), "MetaVendor") == 0 &&
	    g_strcmp0(gdk_monitor_get_model(monitor), "Virtual remote monitor") == 0) {
		if (!g_object_get_data(G_OBJECT(widget), "remmina-rdp-virtual-monitor")) {
			g_message("RDP: using GTK rendering on the Mutter virtual remote monitor");
			g_object_set_data(G_OBJECT(widget), "remmina-rdp-virtual-monitor", GINT_TO_POINTER(1));
		}
		return FALSE;
	}
	struct wl_surface *parent = gdk_wayland_window_get_wl_surface(window);
	if (!parent) return FALSE;
	Panel *p = g_object_get_data(G_OBJECT(widget), PANEL_KEY);
	if (p && p->parent != parent) {
		g_object_set_data(G_OBJECT(widget), PANEL_KEY, NULL);
		p = NULL;
	}
	if (!p) p = create_panel(widget, parent, percent);
	if (!p) return FALSE;
	int dw = gtk_widget_get_allocated_width(widget), dh = gtk_widget_get_allocated_height(widget);
	int w = cairo_image_surface_get_width(image), h = cairo_image_surface_get_height(image);
	if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || dw <= 0 || dh <= 0) return FALSE;
	Slot *s = NULL;
	for (size_t i = 0; i < G_N_ELEMENTS(p->slots); i++)
		if (!p->slots[i].busy) { s = &p->slots[i]; break; }
	if (!s) { p->waiting = TRUE; return TRUE; }
	if (s->width != w || s->height != h) {
		clear_slot(s);
		if (!allocate(p, s, w, h)) return FALSE;
	}
	cairo_surface_flush(image);
	unsigned char *src = cairo_image_surface_get_data(image);
	int stride = cairo_image_surface_get_stride(image);
	if (stride == 4*w) memcpy(s->data, src, s->bytes);
	else for (int i = 0; i < h; i++)
		memcpy((char *)s->data + (size_t)i*w*4, src + (size_t)i*stride, w*4);
	double sw = dw * p->scale120 / 120.0, sh = dh * p->scale120 / 120.0;
	/* FreeRDP aligns dimensions to a multiple of four. Crop alignment padding
	 * only when it is the entire difference; otherwise fit the negotiated frame. */
	if (sw > w || sh > h || w-sw >= 4 || h-sh >= 4) { sw = w; sh = h; }
	wl_subsurface_set_position(p->subsurface, x, y);
	wp_viewport_set_source(p->viewport, 0, 0, wl_fixed_from_double(sw), wl_fixed_from_double(sh));
	wp_viewport_set_destination(p->viewport, dw, dh);
	wl_surface_attach(p->surface, s->buffer, 0, 0);
	wl_surface_damage(p->surface, 0, 0, dw, dh);
	s->busy = TRUE;
	wl_surface_commit(p->surface);
	p->visible = TRUE;
	if (dw != p->last_width || dh != p->last_height) {
		g_message("RDP panel: frame=%dx%d source=%.2fx%.2f destination=%dx%d preferred=%d/120",
			  w,h,sw,sh,dw,dh,p->scale120);
		p->last_width = dw; p->last_height = dh;
	}
	return TRUE;
}
