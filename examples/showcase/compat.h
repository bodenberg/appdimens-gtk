/* The few places where GTK 3 and GTK 4 differ for this example. Nothing here is about AppDimens. */
#ifndef SHOWCASE_COMPAT_H
#define SHOWCASE_COMPAT_H
#include <gtk/gtk.h>

typedef void (*DrawFunc)(GtkWidget *w, cairo_t *cr, int width, int height, gpointer user);

#if GTK_MAJOR_VERSION >= 4
static inline void box_add(GtkWidget *box, GtkWidget *child) { gtk_box_append(GTK_BOX(box), child); }
static inline void add_class(GtkWidget *w, const char *c) { gtk_widget_add_css_class(w, c); }
static inline void window_set_child(GtkWidget *win, GtkWidget *child) { gtk_window_set_child(GTK_WINDOW(win), child); }
static inline void window_resize(GtkWidget *win, int w, int h) { gtk_window_set_default_size(GTK_WINDOW(win), w, h); }
static inline void window_show(GtkWidget *win) { gtk_window_present(GTK_WINDOW(win)); }
static inline void label_wrap(GtkWidget *l) { gtk_label_set_wrap(GTK_LABEL(l), TRUE); }
static inline char *entry_text(GtkWidget *e) { return g_strdup(gtk_editable_get_text(GTK_EDITABLE(e))); }
static inline void entry_set(GtkWidget *e, const char *t) { gtk_editable_set_text(GTK_EDITABLE(e), t); }
static inline GtkWidget *scroller(GtkWidget *child) {
    GtkWidget *s = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(s), child);
    return s;
}
static void compat__draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer user) {
    ((DrawFunc)g_object_get_data(G_OBJECT(a), "draw"))(GTK_WIDGET(a), cr, w, h, user);
}
static inline GtkWidget *drawing(DrawFunc fn, gpointer user) {
    GtkWidget *a = gtk_drawing_area_new();
    g_object_set_data(G_OBJECT(a), "draw", (gpointer)fn);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(a), compat__draw, user, NULL);
    return a;
}
/* Saves what the widget shows now. */
static inline gboolean widget_to_png(GtkWidget *w, const char *path) {
    GdkPaintable *p = gtk_widget_paintable_new(w);
    GtkSnapshot *snap = gtk_snapshot_new();
    gdk_paintable_snapshot(p, snap, gtk_widget_get_width(w), gtk_widget_get_height(w));
    GskRenderNode *node = gtk_snapshot_free_to_node(snap);
    gboolean ok = FALSE;
    if (node) {
        GdkTexture *t = gsk_renderer_render_texture(gtk_native_get_renderer(gtk_widget_get_native(w)), node, NULL);
        ok = gdk_texture_save_to_png(t, path);
        g_object_unref(t);
        gsk_render_node_unref(node);
    }
    g_object_unref(p);
    return ok;
}
#else
static inline void box_add(GtkWidget *box, GtkWidget *child) { gtk_box_pack_start(GTK_BOX(box), child, FALSE, FALSE, 0); }
static inline void add_class(GtkWidget *w, const char *c) { gtk_style_context_add_class(gtk_widget_get_style_context(w), c); }
static inline void window_set_child(GtkWidget *win, GtkWidget *child) { gtk_container_add(GTK_CONTAINER(win), child); }
static inline void window_resize(GtkWidget *win, int w, int h) { gtk_window_resize(GTK_WINDOW(win), w, h); }
static inline void window_show(GtkWidget *win) { gtk_widget_show_all(win); }
static inline void label_wrap(GtkWidget *l) { gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); }
static inline char *entry_text(GtkWidget *e) { return g_strdup(gtk_entry_get_text(GTK_ENTRY(e))); }
static inline void entry_set(GtkWidget *e, const char *t) { gtk_entry_set_text(GTK_ENTRY(e), t); }
static inline GtkWidget *scroller(GtkWidget *child) {
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(s), child);
    return s;
}
static gboolean compat__draw(GtkWidget *a, cairo_t *cr, gpointer user) {
    ((DrawFunc)g_object_get_data(G_OBJECT(a), "draw"))(a, cr, gtk_widget_get_allocated_width(a), gtk_widget_get_allocated_height(a), user);
    return TRUE;
}
static inline GtkWidget *drawing(DrawFunc fn, gpointer user) {
    GtkWidget *a = gtk_drawing_area_new();
    g_object_set_data(G_OBJECT(a), "draw", (gpointer)fn);
    g_signal_connect(a, "draw", G_CALLBACK(compat__draw), user);
    return a;
}
static inline gboolean widget_to_png(GtkWidget *w, const char *path) {
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
    cairo_t *cr = cairo_create(s);
    gtk_widget_draw(w, cr);
    cairo_destroy(cr);
    const gboolean ok = cairo_surface_write_to_png(s, path) == CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(s);
    return ok;
}
#endif
#endif
