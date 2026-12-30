/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ground.h"
#include <math.h>

#define REACH_WINDOW 640
#define REACH_SHEET 360

typedef struct { float c[3]; } Rgb;
static Rgb rgb(guint32 v) { return (Rgb){{(float)((v >> 16) & 255), (float)((v >> 8) & 255), (float)(v & 255)}}; }

/* ruído fixo, entre 0 e 1, com distribuição bem espalhada (interleaved gradient noise). Os valores são sempre
 * positivos, então cortar as casas com (int) dá o mesmo que floorf e deixa o compilador calcular vários pontos
 * de uma vez. */
static inline float noise(int x, int y) {
    float v = 0.06711056f * (float)x + 0.00583715f * (float)y;
    v = 52.9829189f * (v - (float)(int)v);
    return v - (float)(int)v;
}

/* pinta [w]×[h] em BGRA (ou XRGB do Cairo, que é o mesmo na memória em máquinas little-endian) */
static void render(guint32 *px, int stride_px, int w, int h, const FinPalette *p, Ground g, guint32 base, gboolean sheet) {
    Rgb a = rgb(p->ground[g].a), b = rgb(p->ground[g].b), m = rgb(p->ground[g].m), k = rgb(base);
    float rxa = sheet ? w : w * 0.62f, rxb = sheet ? w : w * 0.50f;
    float rya = h * (sheet ? 330.0f / REACH_SHEET : 620.0f / REACH_WINDOW), ryb = h * (sheet ? 330.0f / REACH_SHEET : 600.0f / REACH_WINDOW);
    g_autofree float *dxa = g_new(float, w), *dxb = g_new(float, w);
    for (int x = 0; x < w; x++) {
        float ax = (float)x / MAX(rxa, 1), bx = (float)(w - x) / MAX(rxb, 1);
        dxa[x] = ax * ax;
        dxb[x] = bx * bx;
    }
    for (int y = 0; y < h; y++) {
        float v = (float)y / (float)h, ya = y / rya, yb = y / ryb;
        ya *= ya;
        yb *= yb;
        float row[3];
        for (int i = 0; i < 3; i++) row[i] = m.c[i] + (k.c[i] - m.c[i]) * v;
        guint32 *line = px + (gsize)y * (gsize)stride_px;
        for (int x = 0; x < w; x++) {
            float ta = 1 - sqrtf(dxa[x] + ya), tb = 1 - sqrtf(dxb[x] + yb), n = noise(x, y);
            ta = ta > 0 ? ta : 0;
            tb = tb > 0 ? tb : 0;
            float c0 = row[0] + (b.c[0] - row[0]) * tb, c1 = row[1] + (b.c[1] - row[1]) * tb, c2 = row[2] + (b.c[2] - row[2]) * tb;
            c0 += (a.c[0] - c0) * ta;
            c1 += (a.c[1] - c1) * ta;
            c2 += (a.c[2] - c2) * ta;
            line[x] = 0xFF000000u | (guint32)((int)(c0 + n) << 16 | (int)(c1 + n) << 8 | (int)(c2 + n));
        }
    }
}

/* ---------------------------------------------------------------- imagens guardadas */

typedef struct { const FinPalette *p; Ground g; int w; gboolean sheet; GdkTexture *t; } Entry;
#define CACHE 6
static Entry cache[CACHE];
static int next_slot;

static GdkTexture *ground_texture(const FinPalette *p, Ground g, int w, gboolean sheet) {
    for (int i = 0; i < CACHE; i++)
        if (cache[i].t && cache[i].p == p && cache[i].g == g && cache[i].w == w && cache[i].sheet == sheet) return cache[i].t;
    int h = sheet ? REACH_SHEET : REACH_WINDOW;
    gsize stride = (gsize)w * 4;
    guint32 *px = g_malloc(stride * (gsize)h);
    render(px, w, w, h, p, g, sheet ? p->sheet : p->bg, sheet);
    g_autoptr(GBytes) bytes = g_bytes_new_take(px, stride * (gsize)h);
    Entry *e = &cache[next_slot];
    next_slot = (next_slot + 1) % CACHE;
    g_clear_object(&e->t);
    /* 0xAARRGGBB na ordem da máquina */
    *e = (Entry){p, g, w, sheet, gdk_memory_texture_new(w, h, GDK_MEMORY_DEFAULT, bytes, stride)};
    return e->t;
}

void ground_paint(cairo_t *cr, const FinPalette *p, Ground g, double x, double y, double w, double h, double reach, guint32 base) {
    /* 2 pontos por unidade: nítido na tela e no papel */
    int iw = MAX(1, (int)ceil(w * 2)), ih = MAX(1, (int)ceil(reach * 2));
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_RGB24, iw, ih);
    cairo_surface_flush(img);
    render((guint32 *)(gpointer)cairo_image_surface_get_data(img), cairo_image_surface_get_stride(img) / 4, iw, ih, p, g, base, FALSE);
    cairo_surface_mark_dirty(img);
    cairo_save(cr);
    cairo_rectangle(cr, x, y, w, h);
    cairo_clip(cr);
    theme_cairo(cr, base);
    cairo_paint(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, w / iw, reach / ih);
    cairo_set_source_surface(cr, img, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_destroy(img);
}

/* ---------------------------------------------------------------- o widget */

struct _FinGround { GtkWidget parent; GroundRole role; Ground ground; };
#define FIN_TYPE_GROUND (fin_ground_get_type())
G_DECLARE_FINAL_TYPE(FinGround, fin_ground, FIN, GROUND, GtkWidget)
G_DEFINE_TYPE(FinGround, fin_ground, GTK_TYPE_WIDGET)

static GtkWidget *side_pane; /* a barra lateral acompanha a largura da janela */

static void fin_ground_snapshot(GtkWidget *w, GtkSnapshot *s) {
    FinGround *self = FIN_GROUND(w);
    const FinPalette *p = theme_palette();
    int width = gtk_widget_get_width(w), height = gtk_widget_get_height(w);
    if (width <= 0 || height <= 0) return;
    gboolean sheet = self->role == GROUND_SHEET;
    int full = width, offset = 0;
    GtkRoot *root = gtk_widget_get_root(w);
    if (root && (self->role == GROUND_SIDE || self->role == GROUND_MAIN)) {
        full = MAX(width, gtk_widget_get_width(GTK_WIDGET(root)));
        if (self->role == GROUND_MAIN) offset = full - width;
    }
    GdkRGBA c;
    theme_rgba(sheet ? p->sheet : p->bg, &c);
    graphene_rect_t all = GRAPHENE_RECT_INIT(0, 0, (float)width, (float)height);
    gtk_snapshot_push_clip(s, &all);
    gtk_snapshot_append_color(s, &c, &all);
    int reach = sheet ? REACH_SHEET : REACH_WINDOW;
    gtk_snapshot_append_texture(s, ground_texture(p, self->ground, full, sheet), &GRAPHENE_RECT_INIT((float)-offset, 0, (float)full, (float)reach));
    if (self->role == GROUND_SIDE) {
        theme_rgba(p->side, &c);
        gtk_snapshot_append_color(s, &c, &all);
    }
    gtk_snapshot_pop(s);
    GTK_WIDGET_CLASS(fin_ground_parent_class)->snapshot(w, s);
}

static void fin_ground_size_allocate(GtkWidget *w, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(w);
    if (child) gtk_widget_allocate(child, width, height, baseline, NULL);
    if (FIN_GROUND(w)->role == GROUND_MAIN && side_pane) gtk_widget_queue_draw(side_pane);
}

static void fin_ground_measure(GtkWidget *w, GtkOrientation o, int for_size, int *min, int *nat, int *mb, int *nb) {
    GtkWidget *child = gtk_widget_get_first_child(w);
    if (child) gtk_widget_measure(child, o, for_size, min, nat, mb, nb);
}

static GtkSizeRequestMode fin_ground_mode(GtkWidget *w) {
    GtkWidget *child = gtk_widget_get_first_child(w);
    return child ? gtk_widget_get_request_mode(child) : GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

/* trocou o tema: o fundo muda de cor */
static void fin_ground_css_changed(GtkWidget *w, GtkCssStyleChange *change) {
    GTK_WIDGET_CLASS(fin_ground_parent_class)->css_changed(w, change);
    gtk_widget_queue_draw(w);
}

static void fin_ground_dispose(GObject *o) {
    if (side_pane == GTK_WIDGET(o)) side_pane = NULL;
    GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(o));
    if (child) gtk_widget_unparent(child);
    G_OBJECT_CLASS(fin_ground_parent_class)->dispose(o);
}

static void fin_ground_class_init(FinGroundClass *k) {
    GtkWidgetClass *wc = GTK_WIDGET_CLASS(k);
    G_OBJECT_CLASS(k)->dispose = fin_ground_dispose;
    wc->snapshot = fin_ground_snapshot;
    wc->size_allocate = fin_ground_size_allocate;
    wc->measure = fin_ground_measure;
    wc->get_request_mode = fin_ground_mode;
    wc->css_changed = fin_ground_css_changed;
    gtk_widget_class_set_css_name(wc, "finground");
}

static void fin_ground_init(FinGround *self) { (void)self; }

GtkWidget *fin_ground_new(GtkWidget *child, GroundRole role, Ground ground) {
    FinGround *self = g_object_new(FIN_TYPE_GROUND, NULL);
    self->role = role;
    self->ground = ground;
    if (role == GROUND_SIDE) side_pane = GTK_WIDGET(self);
    gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(self), TRUE);
    if (child) gtk_widget_set_parent(child, GTK_WIDGET(self));
    return GTK_WIDGET(self);
}

void fin_ground_set(GtkWidget *w, Ground g) {
    FinGround *self = FIN_GROUND(w);
    if (self->ground == g) return;
    self->ground = g;
    gtk_widget_queue_draw(w);
}
