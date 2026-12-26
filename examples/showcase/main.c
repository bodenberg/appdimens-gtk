/*
 * AppDimens for GTK: complete example (GTK 3 and GTK 4). One page per feature:
 *
 *   Strategies  the 12 strategies side by side, axis variants, the a / i suffixes and the inverters
 *   Custom      your own rule: a JSON document, a text formula and a C function, plus the presets
 *   Resize      the largest text and the largest grid cell that fit a box
 *   Units       millimetres, centimetres, inches, radius, and percentages of the window
 *   Text        text tokens and the font scale
 *   Window      size, orientation, density, device type and split screen
 *
 * Resize the window or drag it to another monitor: every size follows.
 * `appdimens-gtk-showcase --check [dir]` walks through every page in three window sizes, checks the
 * results, saves the screens to `dir` when given, and exits with 1 if something is wrong.
 */
#include "appdimens/appdimens-gtk.h"
#define ADC_IMPLEMENTATION
#include "appdimens/appdimens_custom.h"
#include "compat.h"

/* AppDimens tokens work straight in GTK CSS; the scope expands them again whenever the window changes. */
static const char *CSS =
    ".page { padding: 16asdp; }"
    ".h1 { font-size: 20assp; font-weight: bold; }"
    ".h2 { font-size: 15assp; font-weight: bold; margin-top: 12asdp; }"
    ".text { font-size: 13assp; }"
    ".mono { font-family: monospace; font-size: 11assp; }"
    ".bar { background-color: #1d4ed8; border-radius: 3asdp; min-height: 12asdp; }"
    ".bar.alt { background-color: #15803d; }"
    ".error { color: #b91c1c; }"
    "entry, checkbutton { font-size: 13assp; }"
    "button { min-height: 28asdp; padding: 2asdp 10asdp; font-size: 13assp; }";

/* ── Custom strategies ────────────────────────────────────────────────────────────── */
static const char *BRAND_JSON =
    "{ \"version\": 1, \"strategies\": [\n"
    "  { \"id\": \"brand\", \"extends\": \"power\",\n"
    "    \"reference\": { \"width\": 360, \"height\": 640 },\n"
    "    \"curve\": { \"type\": \"power\", \"exponent\": 0.8 },\n"
    "    \"clamp\": { \"min\": 0.85, \"max\": 1.6 },\n"
    "    \"fontScale\": { \"max\": 1.3 },\n"
    "    \"rules\": [ { \"name\": \"wide\",\n"
    "      \"when\": { \"width\": { \"min\": 840 } },\n"
    "      \"set\": { \"multiplier\": 0.9 } } ] }\n"
    "] }";
static const char *FORMULA = "base * clamp(pow(sw / 360, 0.6), 0.9, 1.5)";

/* A rule written in C: grows with the width, between 0.85 and 1.8. */
static double product_factor(const adc_screen *s, void *user) {
    (void)user;
    return CLAMP(s->width / 360.0, 0.85, 1.8);
}

/* ── The 12 strategies ────────────────────────────────────────────────────────────── */
static const struct { ad_strategy id; const char *token, *name, *use; } STRATEGIES[AD_STRATEGY_COUNT] = {
    {AD_SCALED, "sdp", "scaled", "in proportion to the smallest side"},
    {AD_AUTO, "asdp", "auto", "in proportion up to 480, then calmer"},
    {AD_PERCENT, "psdp", "percent", "a share of the screen"},
    {AD_POWER, "pwsdp", "power", "softened growth"},
    {AD_FLUID, "fsdp", "fluid", "between a smallest and a largest size"},
    {AD_INTERPOLATED, "isdp", "interpolated", "halfway between fixed and scaled"},
    {AD_LOGARITHMIC, "logsdp", "logarithmic", "slows down on large screens"},
    {AD_DIAGONAL, "dgsdp", "diagonal", "follows the diagonal"},
    {AD_PERIMETER, "prsdp", "perimeter", "follows width + height"},
    {AD_FIT, "ftsdp", "fit", "whole design visible (game HUD)"},
    {AD_FILL, "flsdp", "fill", "design covers the screen"},
    {AD_DENSITY, "dsdp", "density", "follows the pixel density"},
};
static const char *const VARIANTS[] = {"16sdp", "16hdp", "16wdp", "16sdpa", "16sdpi", "16sdpia", "16sdpPh", "16sdpLw", "16hdpLw", "16wdpLh"};
static const char *const PHYSICAL[] = {"10mm", "1cm", "1inch", "50spaceW", "50spaceH", "50spaceSw"};
static const char *const TEXTS[] = {"14ssp", "14sem", "14assp", "14logssp", "14fssp"};
static const char *const CUSTOM_IDS[] = {"brand", "product", "tabletFriendly", "compactFirst", "tvSafe", "wearable", "gameHud", "readableText"};

enum { N_PAGES = 6 };
static const char *const PAGES[N_PAGES] = {"Strategies", "Custom", "Resize", "Units", "Text", "Window"};

typedef struct {
    AppDimensScope *ad;
    GtkWidget *window, *notebook;
    double base;                                       /* the design value of the Strategies page */
    GtkWidget *bars[AD_STRATEGY_COUNT], *values[AD_STRATEGY_COUNT];
    GtkWidget *variants[G_N_ELEMENTS(VARIANTS)];
    GtkWidget *json, *json_state, *formula, *formula_state;
    GtkWidget *custom_bars[G_N_ELEMENTS(CUSTOM_IDS) + 1], *custom_values[G_N_ELEMENTS(CUSTOM_IDS) + 1], *explain;
    GtkWidget *fit_text, *fit_grid, *fit_state;
    double box;                                        /* width of the Resize box, in asdp */
    double fitted_text, fitted_cell;
    GtkWidget *ruler, *physical[G_N_ELEMENTS(PHYSICAL)];
    GtkWidget *texts[G_N_ELEMENTS(TEXTS)], *text_values;
    GtkWidget *info, *split_info;
    gboolean split;
    int failures, step, frames;
    gint64 step_start;
    const char *shots;
} App;

static const ad_metrics *metrics(App *a) { return appdimens_scope_get_metrics(a->ad); }

G_GNUC_PRINTF(2, 3) static void set_text(GtkWidget *label, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char *t = g_strdup_vprintf(fmt, args);
    va_end(args);
    if (strcmp(gtk_label_get_text(GTK_LABEL(label)), t) != 0) gtk_label_set_text(GTK_LABEL(label), t);
    g_free(t);
}

/* ── Resize: text and grid cells that fit a box ───────────────────────────────────── */
static const char *FIT_TEXT = "The largest text that fits";

static PangoLayout *text_layout(GtkWidget *w, const char *text, double px, double width) {
    PangoLayout *l = gtk_widget_create_pango_layout(w, text);
    PangoFontDescription *f = pango_font_description_from_string("Sans Bold");
    pango_font_description_set_absolute_size(f, px * PANGO_SCALE);
    pango_layout_set_font_description(l, f);
    pango_layout_set_width(l, (int)(width * PANGO_SCALE));
    pango_layout_set_wrap(l, PANGO_WRAP_WORD);
    pango_font_description_free(f);
    return l;
}

typedef struct { GtkWidget *w; double width, height; } FitBox;
static int text_fits(ad_real size, void *user) {
    const FitBox *b = user;
    PangoLayout *l = text_layout(b->w, FIT_TEXT, (double)size, b->width);
    PangoRectangle r;
    pango_layout_get_pixel_extents(l, NULL, &r);
    g_object_unref(l);
    return r.width <= b->width && r.height <= b->height;
}
/* 12 square cells, in as many columns as fit. */
static int grid_fits(ad_real cell, void *user) {
    const FitBox *b = user;
    const int cols = (int)(b->width / (double)cell);
    return cols > 0 && ((12 + cols - 1) / cols) * (double)cell <= b->height;
}

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static void draw_fit_text(GtkWidget *w, cairo_t *cr, int width, int height, gpointer user) {
    App *a = user;
    cairo_set_source_rgb(cr, 0.114, 0.306, 0.847);
    rounded(cr, 0, 0, width, height, (double)ad_asdp(metrics(a), 8));
    cairo_fill(cr);
    PangoLayout *l = text_layout(w, FIT_TEXT, a->fitted_text, width);
    cairo_set_source_rgb(cr, 1, 1, 1);
    pango_cairo_show_layout(cr, l);
    g_object_unref(l);
}

static void draw_fit_grid(GtkWidget *w, cairo_t *cr, int width, int height, gpointer user) {
    App *a = user;
    (void)w; (void)height;
    const double c = a->fitted_cell, gap = c * 0.06;
    if (c <= 0) return;
    const int cols = MAX(1, (int)(width / c));
    cairo_set_source_rgb(cr, 0.082, 0.502, 0.239);
    for (int i = 0; i < 12; i++) rounded(cr, (i % cols) * c + gap, (i / cols) * c + gap, c - 2 * gap, c - 2 * gap, c * 0.12);
    cairo_fill(cr);
}

/* ── Units: a ruler and a coin in real millimetres ────────────────────────────────── */
static void draw_ruler(GtkWidget *w, cairo_t *cr, int width, int height, gpointer user) {
    App *a = user;
    (void)w; (void)width;
    const ad_metrics *m = metrics(a);
    const double coin = (double)ad_radius_from_diameter(ad_mm(m, 25));
    cairo_set_source_rgb(cr, 0.99, 0.95, 0.80);
    cairo_rectangle(cr, 0, 0, (double)ad_cm(m, 5), (double)ad_mm(m, 10));
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    cairo_set_line_width(cr, 1);
    for (int i = 0; i <= 50; i++) {
        const double x = (double)ad_mm(m, (ad_real)i), h = (double)ad_mm(m, i % 10 == 0 ? 7 : i % 5 == 0 ? 5 : 3);
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, h);
    }
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.71, 0.45, 0.10);
    cairo_arc(cr, coin, MIN((double)ad_mm(m, 13) + coin, height - coin), coin, 0, 2 * G_PI);
    cairo_fill(cr);
}

/* ── Everything that depends on the window ────────────────────────────────────────── */
static void update_strategies(App *a) {
    const ad_metrics *m = metrics(a);
    for (int i = 0; i < AD_STRATEGY_COUNT; i++) {
        const double v = (double)ad_dp(m, STRATEGIES[i].id, AD_SLOT(AD_VAR_S, 0), (ad_real)a->base);
        gtk_widget_set_size_request(a->bars[i], (int)(v + 0.5), -1);
        set_text(a->values[i], "%g%s = %.1f px   (× %.3f)", a->base, STRATEGIES[i].token, v, v / a->base);
    }
    for (guint i = 0; i < G_N_ELEMENTS(VARIANTS); i++)
        set_text(a->variants[i], "%s = %.2f px", VARIANTS[i], appdimens_scope_dimen(a->ad, VARIANTS[i], -1));
}

static void update_custom(App *a) {
    const ad_metrics *m = metrics(a);
    char err[160] = "", *text = entry_text(a->formula);
    const adc_strategy *formula = adc_formula(text, err, sizeof err);
    set_text(a->formula_state, "%s", formula ? "Formula accepted." : err);
    g_free(text);
    for (guint i = 0; i <= G_N_ELEMENTS(CUSTOM_IDS); i++) {
        const gboolean is_formula = i == G_N_ELEMENTS(CUSTOM_IDS);
        const adc_strategy *s = is_formula ? formula : adc_get(CUSTOM_IDS[i]);
        const char *name = is_formula ? "formula" : CUSTOM_IDS[i];
        const double dp = s ? (double)adc_dp(s, m, 64) : 0;
        gtk_widget_set_size_request(a->custom_bars[i], (int)(dp + 0.5), -1);
        if (s) set_text(a->custom_values[i], "%s: 64 → %.1f px, text 14 → %.1f px", name, dp, (double)adc_sp(s, m, 14));
        else set_text(a->custom_values[i], "%s: not loaded", name);
    }
    char line[512] = "";
    const adc_screen screen = adc_screen_from_metrics(m);
    if (adc_get("brand")) adc_explain(adc_get("brand"), &screen, line, sizeof line);
    set_text(a->explain, "%s", line);
}

static void update_resize(App *a) {
    const ad_metrics *m = metrics(a);
    FitBox box = {a->fit_text, (double)ad_asdp(m, (ad_real)a->box), (double)ad_asdp(m, 90)};
    /* candidates in responsive sizes: from 8assp to 72assp, one asdp at a time */
    a->fitted_text = (double)ad_resize_fit(ad_assp(m, 8), ad_assp(m, 72), ad_asdp(m, 1), text_fits, &box);
    a->fitted_cell = (double)ad_resize_fit(ad_asdp(m, 8), ad_asdp(m, 120), ad_asdp(m, 1), grid_fits, &box);
    gtk_widget_set_size_request(a->fit_text, (int)box.width, (int)box.height);
    gtk_widget_set_size_request(a->fit_grid, (int)box.width, (int)box.height);
    gtk_widget_queue_draw(a->fit_text);
    gtk_widget_queue_draw(a->fit_grid);
    set_text(a->fit_state, "Box %.0f × %.0f px: text %.1f px, 12 cells of %.1f px", box.width, box.height, a->fitted_text, a->fitted_cell);
}

static void update_units(App *a) {
    const ad_metrics *m = metrics(a);
    gtk_widget_set_size_request(a->ruler, (int)(double)ad_cm(m, 5) + 2, (int)(double)ad_mm(m, 40));
    gtk_widget_queue_draw(a->ruler);
    for (guint i = 0; i < G_N_ELEMENTS(PHYSICAL); i++)
        set_text(a->physical[i], "%s = %.1f px", PHYSICAL[i], appdimens_scope_dimen(a->ad, PHYSICAL[i], -1));
}

static void update_text(App *a) {
    GString *t = g_string_new(NULL);
    for (guint i = 0; i < G_N_ELEMENTS(TEXTS); i++) {
        const double px = appdimens_scope_dimen(a->ad, TEXTS[i], 14);
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_size_new_absolute((int)(px * PANGO_SCALE)));
        gtk_label_set_attributes(GTK_LABEL(a->texts[i]), attrs);
        pango_attr_list_unref(attrs);
        g_string_append_printf(t, "%s%s = %.1f px", i ? "   " : "", TEXTS[i], px);
    }
    set_text(a->text_values, "%s", t->str);
    g_string_free(t, TRUE);
}

static void update_window(App *a) {
    const ad_metrics *m = metrics(a);
    static const char *const modes[] = {"normal", "TV", "car", "watch", "desktop"};
    set_text(a->info, "%.0f × %.0f px, %s\nsmallest side %.0f · scale %.2f · %.0f dpi · font scale %.2f\ndevice: %s\n"
                      "margin for this orientation: %.1f px (16asdp portrait, 24asdp landscape)\ncolumns: %d",
             (double)m->in.width, (double)m->in.height, m->is_landscape ? "landscape" : "portrait", (double)m->sw, (double)m->in.density,
             (double)m->in.dpi, (double)m->in.font_scale, (int)m->in.ui_mode < 5 ? modes[m->in.ui_mode] : "other",
             (double)ad_pick_orientation(m, ad_asdp(m, 16), ad_asdp(m, 24)), (int)ad_pick_min_sw(m, 1, 600, 2));
    /* The window manager tells the scope when the window is tiled; here the same snapshot is rebuilt by hand. */
    ad_input in = m->in;
    in.multi_window = a->split;
    ad_metrics split;
    ad_metrics_init(&split, &in);
    set_text(a->split_info, "%s: 16sdp = %.1f px, 16sdpi = %.1f px", a->split ? "Split screen" : "Whole screen",
             (double)ad_sdp(&split, 16), (double)ad_sdp_i(&split, 16));
}

static void update(App *a) {
    update_strategies(a);
    update_custom(a);
    update_resize(a);
    update_units(a);
    update_text(a);
    update_window(a);
}

/* ── Controls ─────────────────────────────────────────────────────────────────────── */
static void on_changed(AppDimensScope *s, gpointer user) { (void)s; update(user); }
static void on_base(GtkRange *r, gpointer user) { App *a = user; a->base = gtk_range_get_value(r); update_strategies(a); }
static void on_box(GtkRange *r, gpointer user) { App *a = user; a->box = gtk_range_get_value(r); update_resize(a); }
static void on_font_scale(GtkRange *r, gpointer user) { App *a = user; appdimens_scope_set_font_scale_override(a->ad, gtk_range_get_value(r)); }
static void on_formula(GtkEditable *e, gpointer user) { (void)e; update_custom(user); }
static void on_portrait(GtkButton *b, gpointer user) { (void)b; window_resize(((App *)user)->window, 400, 760); }
static void on_landscape(GtkButton *b, gpointer user) { (void)b; window_resize(((App *)user)->window, 1000, 620); }
static void on_mode(GtkButton *b, gpointer user) {
    appdimens_scope_set_ui_mode(((App *)user)->ad, (ad_ui_mode)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "mode")));
}
static void on_split(GObject *o, GParamSpec *p, gpointer user) {
    (void)p;
    g_object_get(o, "active", &((App *)user)->split, NULL);
    update_window(user);
}
static void on_apply_json(GtkButton *b, gpointer user) {
    App *a = user;
    (void)b;
    GtkTextIter from, to;
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(a->json));
    gtk_text_buffer_get_bounds(buf, &from, &to);
    char *text = gtk_text_buffer_get_text(buf, &from, &to, FALSE), err[200] = "";
    const int ok = adc_load_json(text, err, sizeof err);      /* all or nothing: on an error the old rule stays */
    set_text(a->json_state, "%s", ok ? "JSON loaded." : err);
    g_free(text);
    update_custom(a);
}

/* ── Building the pages ───────────────────────────────────────────────────────────── */
static GtkWidget *label(GtkWidget *box, const char *cls, const char *text) {
    GtkWidget *l = gtk_label_new(text);
    add_class(l, cls);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    label_wrap(l);
    box_add(box, l);
    return l;
}
static GtkWidget *button(GtkWidget *box, const char *text, GCallback cb, App *a) {
    GtkWidget *b = gtk_button_new_with_label(text);
    gtk_widget_set_halign(b, GTK_ALIGN_START);
    g_signal_connect(b, "clicked", cb, a);
    box_add(box, b);
    return b;
}
static void slider(GtkWidget *box, double lo, double hi, double step, double value, GCallback cb, App *a) {
    GtkWidget *s = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, lo, hi, step);
    gtk_range_set_value(GTK_RANGE(s), value);
    g_signal_connect(s, "value-changed", cb, a);
    box_add(box, s);
}
static GtkWidget *bar(GtkWidget *box, gboolean alt) {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    add_class(b, "bar");
    if (alt) add_class(b, "alt");
    gtk_widget_set_halign(b, GTK_ALIGN_START);
    box_add(box, b);
    return b;
}
static GtkWidget *row(GtkWidget *box) {
    GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    box_add(box, r);
    return r;
}
static GtkWidget *page(App *a, int i, const char *title, const char *text) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    add_class(box, "page");
    label(box, "h1", title);
    label(box, "text", text);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->notebook), scroller(box), gtk_label_new(PAGES[i]));
    return box;
}

static void build(App *a) {
    a->base = 64;
    a->box = 260;
    a->notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(a->notebook), TRUE);

    GtkWidget *p = page(a, 0, "12 strategies", "The same design value through each strategy. Resize the window to compare them.");
    slider(p, 8, 120, 1, a->base, G_CALLBACK(on_base), a);
    for (int i = 0; i < AD_STRATEGY_COUNT; i++) {
        char *t = g_strdup_printf("%s: %s", STRATEGIES[i].name, STRATEGIES[i].use);
        label(p, "text", t);
        g_free(t);
        a->bars[i] = bar(p, FALSE);
        a->values[i] = label(p, "mono", "");
    }
    label(p, "h2", "Variants");
    label(p, "text", "h / w: height or width instead of the smallest side. a: aspect-ratio correction. i: ignores split screen. "
                     "Ph, Lw, Lh…: another axis in portrait or landscape.");
    for (guint i = 0; i < G_N_ELEMENTS(VARIANTS); i++) a->variants[i] = label(p, "mono", "");

    p = page(a, 1, "Custom strategies", "The same JSON and formulas work on every AppDimens platform.");
    label(p, "h2", "JSON");
    a->json = gtk_text_view_new();
    add_class(a->json, "mono");
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(a->json)), BRAND_JSON, -1);
    GtkWidget *json_scroll = scroller(a->json);            /* sideways only: as tall as the text */
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(json_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    box_add(p, json_scroll);
    button(p, "Load JSON", G_CALLBACK(on_apply_json), a);
    a->json_state = label(p, "text", "");
    label(p, "h2", "Text formula");
    a->formula = gtk_entry_new();
    entry_set(a->formula, FORMULA);
    g_signal_connect(a->formula, "changed", G_CALLBACK(on_formula), a);
    box_add(p, a->formula);
    a->formula_state = label(p, "text", "");
    label(p, "h2", "Results");
    label(p, "text", "brand comes from the JSON, product from a C function; the others are the ready-made presets.");
    for (guint i = 0; i <= G_N_ELEMENTS(CUSTOM_IDS); i++) {
        a->custom_values[i] = label(p, "mono", "");
        a->custom_bars[i] = bar(p, TRUE);
    }
    label(p, "h2", "Why this value?");
    a->explain = label(p, "mono", "");

    p = page(a, 2, "Resize", "The largest size that fits, found by binary search. Change the width of the box.");
    slider(p, 60, 280, 1, a->box, G_CALLBACK(on_box), a);
    a->fit_text = drawing(draw_fit_text, a);
    a->fit_grid = drawing(draw_fit_grid, a);
    gtk_widget_set_halign(a->fit_text, GTK_ALIGN_START);
    gtk_widget_set_halign(a->fit_grid, GTK_ALIGN_START);
    box_add(p, a->fit_text);
    box_add(p, a->fit_grid);
    a->fit_state = label(p, "mono", "");

    p = page(a, 3, "Physical units", "A 5 cm ruler and a 25 mm coin. They match a real ruler when the monitor reports its true size.");
    a->ruler = drawing(draw_ruler, a);
    gtk_widget_set_halign(a->ruler, GTK_ALIGN_START);
    box_add(p, a->ruler);
    for (guint i = 0; i < G_N_ELEMENTS(PHYSICAL); i++) a->physical[i] = label(p, "mono", "");

    p = page(a, 4, "Text", "Text tokens follow the font scale of the system. em tokens do not.");
    slider(p, 0.8, 2, 0.05, 1, G_CALLBACK(on_font_scale), a);
    for (guint i = 0; i < G_N_ELEMENTS(TEXTS); i++) {
        char *t = g_strdup_printf("%s: the quick brown fox", TEXTS[i]);
        a->texts[i] = label(p, "sample", t);
        g_free(t);
    }
    a->text_values = label(p, "mono", "");

    p = page(a, 5, "Window", "Size, orientation, density and device type.");
    a->info = label(p, "mono", "");
    GtkWidget *r = row(p);
    button(r, "Portrait", G_CALLBACK(on_portrait), a);
    button(r, "Landscape", G_CALLBACK(on_landscape), a);
    label(p, "h2", "Device type");
    label(p, "text", "Custom strategies can have a rule per device, such as tvSafe and wearable.");
    r = row(p);
    static const struct { const char *name; ad_ui_mode mode; } modes[] = {
        {"Desktop", AD_UI_DESK}, {"TV", AD_UI_TELEVISION}, {"Watch", AD_UI_WATCH}, {"Car", AD_UI_CAR}};
    for (guint i = 0; i < G_N_ELEMENTS(modes); i++)
        g_object_set_data(G_OBJECT(button(r, modes[i].name, G_CALLBACK(on_mode), a)), "mode", GINT_TO_POINTER(modes[i].mode));
    label(p, "h2", "Split screen");
    GtkWidget *split = gtk_check_button_new_with_label("Show the values of a tiled window");
    g_signal_connect(split, "notify::active", G_CALLBACK(on_split), a);
    box_add(p, split);
    a->split_info = label(p, "mono", "");
}

/* ── --check: every page in three window sizes ────────────────────────────────────── */
static const int SIZES[][2] = {{400, 760}, {1000, 620}, {1280, 900}};

static void expect(App *a, gboolean ok, const char *what) {
    if (ok) return;
    a->failures++;
    g_printerr("FAILED at %.0f x %.0f: %s\n", (double)metrics(a)->in.width, (double)metrics(a)->in.height, what);
}

static void check(App *a, int size, int pg) {
    const ad_metrics *m = metrics(a);
    expect(a, (int)m->in.width == SIZES[size][0] && (int)m->in.height == SIZES[size][1], "the scope follows the window size");
    expect(a, m->is_landscape == (SIZES[size][0] > SIZES[size][1]), "the orientation follows the window");
    for (guint i = 0; i < G_N_ELEMENTS(VARIANTS); i++) expect(a, appdimens_scope_dimen(a->ad, VARIANTS[i], -1) > 0, VARIANTS[i]);
    for (guint i = 0; i < G_N_ELEMENTS(PHYSICAL); i++) expect(a, appdimens_scope_dimen(a->ad, PHYSICAL[i], -1) > 0, PHYSICAL[i]);
    for (guint i = 0; i < G_N_ELEMENTS(TEXTS); i++) expect(a, appdimens_scope_dimen(a->ad, TEXTS[i], -1) > 0, TEXTS[i]);
    for (guint i = 0; i < G_N_ELEMENTS(CUSTOM_IDS); i++) expect(a, adc_get(CUSTOM_IDS[i]) != NULL, CUSTOM_IDS[i]);
    expect(a, !strcmp(gtk_label_get_text(GTK_LABEL(a->formula_state)), "Formula accepted."), "the formula is valid");
    FitBox box = {a->fit_text, (double)ad_asdp(m, (ad_real)a->box), (double)ad_asdp(m, 90)};
    expect(a, text_fits((ad_real)a->fitted_text, &box) && !text_fits((ad_real)a->fitted_text + 2 * ad_asdp(m, 1), &box), "the text is the largest that fits");
    expect(a, grid_fits((ad_real)a->fitted_cell, &box), "the cells fit");
    if (a->shots) {
        char *path = g_strdup_printf("%s/%dx%d-%d-%s.png", a->shots, SIZES[size][0], SIZES[size][1], pg + 1, PAGES[pg]);
        expect(a, widget_to_png(a->notebook, path), path);
        g_free(path);
    }
}

/* The controls, once, at the end. */
static void check_controls(App *a) {
    char err[200] = "";
    const double ssp = appdimens_scope_dimen(a->ad, "14ssp", 0), sem = appdimens_scope_dimen(a->ad, "14sem", 0);
    appdimens_scope_set_font_scale_override(a->ad, 1.5);
    expect(a, fabs(appdimens_scope_dimen(a->ad, "14ssp", 0) - 1.5 * ssp) < 0.01, "ssp follows the font scale");
    expect(a, fabs(appdimens_scope_dimen(a->ad, "14sem", 0) - sem) < 0.01, "sem ignores the font scale");
    expect(a, !adc_load_json("{ \"strategies\": [ { \"id\": \"brand\", \"axis\": \"depth\" } ] }", err, sizeof err) && err[0], "a wrong JSON is refused");
    expect(a, adc_get("brand") != NULL, "the old rule stays after a wrong JSON");
    entry_set(a->formula, "base * (");
    expect(a, strcmp(gtk_label_get_text(GTK_LABEL(a->formula_state)), "Formula accepted.") != 0, "a wrong formula shows its error");
    entry_set(a->formula, FORMULA);
    const double tv = (double)adc_dp(adc_get("tvSafe"), metrics(a), 64);
    appdimens_scope_set_ui_mode(a->ad, AD_UI_TELEVISION);
    expect(a, (double)adc_dp(adc_get("tvSafe"), metrics(a), 64) != tv, "tvSafe reacts to the device type");
    ad_input in = metrics(a)->in;
    in.multi_window = 1;
    ad_metrics split;
    ad_metrics_init(&split, &in);
    expect(a, ad_sdp_i(&split, 16) == 16 && ad_sdp(&split, 16) > 16, "the i suffix keeps the design value in split screen");
}

/* Runs once per frame. A page counts as ready 10 frames after the window got the size asked for, or after 5 seconds. */
static gboolean on_check_step(GtkWidget *w, GdkFrameClock *clock, gpointer user) {
    App *a = user;
    (void)w; (void)clock;
    if (a->step > 0) {
        const int *size = SIZES[(a->step - 1) / N_PAGES];
        const gboolean sized = (int)metrics(a)->in.width == size[0] && (int)metrics(a)->in.height == size[1];
        a->frames = sized ? a->frames + 1 : 0;
        if (a->frames < 10 && g_get_monotonic_time() - a->step_start < 5 * G_USEC_PER_SEC) return G_SOURCE_CONTINUE;
    }
    a->frames = 0;
    a->step_start = g_get_monotonic_time();
    const int total = N_PAGES * (int)G_N_ELEMENTS(SIZES), done = a->step - 1, next = a->step++;
    if (done >= 0) check(a, done / N_PAGES, done % N_PAGES);
    if (next >= total) {
        check_controls(a);
        g_print("%d screens checked, %d failures\n", total, a->failures);
        g_main_loop_quit(g_object_get_data(G_OBJECT(a->window), "loop"));
        return G_SOURCE_REMOVE;
    }
    window_resize(a->window, SIZES[next / N_PAGES][0], SIZES[next / N_PAGES][1]);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->notebook), next % N_PAGES);
    return G_SOURCE_CONTINUE;
}

static void on_destroy(GtkWidget *w, gpointer loop) { (void)w; g_main_loop_quit(loop); }

int main(int argc, char **argv) {
#if GTK_MAJOR_VERSION >= 4
    gtk_init();
    GtkWidget *win = gtk_window_new();
#else
    gtk_init(&argc, &argv);
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
#endif
    const gboolean checking = argc > 1 && !strcmp(argv[1], "--check");
    App app = {0};
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    app.window = win;
    app.shots = checking && argc > 2 ? argv[2] : NULL;
    gtk_window_set_title(GTK_WINDOW(win), "AppDimens for GTK");
    gtk_window_set_default_size(GTK_WINDOW(win), 400, 760);

    app.ad = appdimens_scope_new_for_widget(win);      /* follows this window */
    appdimens_scope_add_css(app.ad, CSS);
    if (checking) appdimens_scope_set_font_scale_override(app.ad, 1);

    adc_register(adc_custom_factor("product", product_factor, NULL));
    build(&app);
    window_set_child(win, app.notebook);
    on_apply_json(NULL, &app);
    update(&app);
    g_signal_connect(app.ad, "changed", G_CALLBACK(on_changed), &app);

    const gulong destroy = g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), loop);
    window_show(win);
    if (checking) {
        g_object_set_data(G_OBJECT(win), "loop", loop);
        gtk_widget_add_tick_callback(win, on_check_step, &app, NULL);
    }
    g_main_loop_run(loop);

    g_signal_handlers_disconnect_by_data(app.ad, &app);
    if (checking) {
        g_signal_handler_disconnect(win, destroy);
#if GTK_MAJOR_VERSION >= 4
        gtk_window_destroy(GTK_WINDOW(win));
#else
        gtk_widget_destroy(win);
#endif
    }
    g_object_unref(app.ad);
    g_main_loop_unref(loop);
    adc_reset();
    return app.failures ? 1 : 0;
}
