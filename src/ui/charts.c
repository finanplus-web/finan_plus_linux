/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "charts.h"
#include "app.h"
#include "ground.h"
#include "theme.h"
#include "core/report.h"
#include <math.h>
#include <string.h>

/* texto pequeno dos eixos, na fonte da interface */
static PangoLayout *axis_layout(GtkWidget *w) {
    PangoLayout *lay = gtk_widget_create_pango_layout(w, NULL);
    PangoFontDescription *fd = pango_font_description_copy(pango_context_get_font_description(gtk_widget_get_pango_context(w)));
    pango_font_description_set_size(fd, 9 * PANGO_SCALE);
    pango_layout_set_font_description(lay, fd);
    pango_font_description_free(fd);
    return lay;
}

static void text_at(cairo_t *cr, PangoLayout *lay, const char *t, double x, double y, double align) {
    pango_layout_set_text(lay, t, -1);
    int tw, th;
    pango_layout_get_pixel_size(lay, &tw, &th);
    cairo_move_to(cr, x - tw * align, y - th / 2.0);
    pango_cairo_show_layout(cr, lay);
}

/* largura do maior rótulo do eixo Y (de [bottom] a [top], de [step] em [step]) */
static double axis_width(PangoLayout *lay, Cents bottom, Cents top, Cents step) {
    int mx = 0;
    for (Cents v = bottom; v <= top; v += step) {
        g_autofree char *t = report_compact(v);
        pango_layout_set_text(lay, t, -1);
        int tw, th;
        pango_layout_get_pixel_size(lay, &tw, &th);
        mx = MAX(mx, tw);
    }
    return mx + 14;
}

static void grid_line(cairo_t *cr, const FinPalette *pal, double x0, double x1, double y) {
    theme_cairo(cr, pal->line);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, x0, floor(y) + 0.5);
    cairo_line_to(cr, x1, floor(y) + 0.5);
    cairo_stroke(cr);
}

/* ---------------------------------------------------------------- linha */

typedef struct {
    int n, solid;
    Cents *v;
    char **labels;
} LineData;

static void line_free(gpointer p) {
    LineData *d = p;
    g_free(d->v);
    if (d->labels) for (int i = 0; i < d->n; i++) g_free(d->labels[i]);
    g_free(d->labels);
    g_free(d);
}

static void draw_line(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    LineData *d = p;
    const FinPalette *pal = theme_palette();
    gboolean hidden = app_hidden();
    PangoLayout *lay = axis_layout(GTK_WIDGET(a));
    Cents lo = d->v[0], hi = d->v[0];
    for (int i = 1; i < d->n; i++) { lo = MIN(lo, d->v[i]); hi = MAX(hi, d->v[i]); }
    /* começa do zero quando o saldo é sempre positivo e a variação é grande; senão foca na variação */
    if (lo > 0 && lo < hi / 2) lo = 0;
    Cents step = report_nice_step(MAX(hi - lo, 100), 3);
    Cents bottom = (Cents)floor((double)lo / step) * step, top = (Cents)ceil((double)hi / step) * step;
    if (top <= bottom) top = bottom + step;
    double left = hidden ? 8 : axis_width(lay, bottom, top, step), right = w - 8, ytop = 22, ybot = h - 22;
    double ch = ybot - ytop;
#define Y(v) (ybot - ch * (double)((v) - bottom) / (double)(top - bottom))
#define X(i) (d->n > 1 ? left + (right - left) * (i) / (double)(d->n - 1) : (left + right) / 2)
    for (Cents v = bottom; v <= top; v += step) {
        grid_line(cr, pal, left, right, Y(v));
        if (!hidden) {
            g_autofree char *t = report_compact(v);
            theme_cairo(cr, pal->muted);
            text_at(cr, lay, t, left - 8, Y(v), 1);
        }
    }
    for (int i = 0; i < d->n; i++) {
        if (!d->labels || !d->labels[i]) continue;
        theme_cairo(cr, pal->muted);
        text_at(cr, lay, d->labels[i], X(i), ybot + 12, i == 0 ? 0 : i == d->n - 1 ? 1 : 0.5);
    }
    if (hidden) {
        /* "Ocultar valores": só a forma geral não aparece; fica uma linha neutra */
        theme_cairo(cr, (pal->muted & 0x00FFFFFF) | 0x66000000);
        cairo_set_line_width(cr, 2);
        cairo_move_to(cr, left, (ytop + ybot) / 2);
        cairo_line_to(cr, right, (ytop + ybot) / 2);
        cairo_stroke(cr);
        g_object_unref(lay);
        return;
    }
    int solid = CLAMP(d->solid, 0, d->n - 1);
    /* área sob a parte realizada, em cor lisa */
    cairo_move_to(cr, X(0), ybot);
    for (int i = 0; i <= solid; i++) cairo_line_to(cr, X(i), Y(d->v[i]));
    cairo_line_to(cr, X(solid), ybot);
    cairo_close_path(cr);
    theme_cairo(cr, theme_alpha(pal->w_blue, 0.7));
    cairo_fill(cr);
    /* linha realizada */
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    theme_cairo(cr, pal->accent);
    cairo_set_line_width(cr, 2.5);
    for (int i = 0; i <= solid; i++) (i ? cairo_line_to : cairo_move_to)(cr, X(i), Y(d->v[i]));
    cairo_stroke(cr);
    /* previsão (tracejada) */
    if (solid < d->n - 1) {
        double dash[] = {5, 5};
        cairo_set_dash(cr, dash, 2, 0);
        theme_cairo(cr, (pal->accent & 0x00FFFFFF) | 0x99000000);
        cairo_set_line_width(cr, 2);
        for (int i = solid; i < d->n; i++) (i > solid ? cairo_line_to : cairo_move_to)(cr, X(i), Y(d->v[i]));
        cairo_stroke(cr);
        cairo_set_dash(cr, NULL, 0, 0);
    }
    /* ponto de hoje com o valor */
    double px = X(solid), py = Y(d->v[solid]);
    theme_cairo(cr, pal->surface);
    cairo_arc(cr, px, py, 7, 0, 2 * G_PI);
    cairo_fill(cr);
    theme_cairo(cr, pal->accent);
    cairo_arc(cr, px, py, 5, 0, 2 * G_PI);
    cairo_fill(cr);
    g_autofree char *now = report_compact(d->v[solid]);
    pango_layout_set_text(lay, now, -1);
    int tw, th;
    pango_layout_get_pixel_size(lay, &tw, &th);
    /* rótulo à esquerda do ponto, para não cruzar a linha da previsão */
    double tx = CLAMP(px - tw - 8, left + 2, right - tw), ty = py - th - 8 < 0 ? py + 8 : py - th - 6;
    theme_cairo(cr, pal->text);
    cairo_move_to(cr, tx, ty);
    pango_cairo_show_layout(cr, lay);
#undef X
#undef Y
    g_object_unref(lay);
}

GtkWidget *chart_line_new(const Cents *values, int n, int solid, const char *const *labels, int height, const char *a11y) {
    LineData *d = g_new0(LineData, 1);
    d->n = MAX(n, 1);
    d->solid = solid;
    d->v = g_new0(Cents, d->n);
    if (n > 0) memcpy(d->v, values, sizeof(Cents) * n);
    if (labels) {
        d->labels = g_new0(char *, d->n);
        for (int i = 0; i < n; i++) d->labels[i] = g_strdup(labels[i]);
    }
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, -1, height);
    gtk_widget_set_hexpand(da, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), draw_line, d, line_free);
    gtk_accessible_update_property(GTK_ACCESSIBLE(da), GTK_ACCESSIBLE_PROPERTY_LABEL, a11y ? a11y : "Gráfico de linha", -1);
    return da;
}

/* ---------------------------------------------------------------- barras por mês */

typedef struct { int n; Ym ym[12]; Flow f[12]; } Bars;

static void draw_bars(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    Bars *m = p;
    const FinPalette *pal = theme_palette();
    gboolean hidden = app_hidden();
    Cents max = 0;
    for (int i = 0; i < m->n; i++) max = MAX(max, MAX(m->f[i].income, m->f[i].expense));
    if (max < 1) max = 1;
    PangoLayout *lay = axis_layout(GTK_WIDGET(a));
    /* sem eixo: o valor de cada mês está na dica e no texto para leitores de tela */
    double bottom = h - 24, ch = bottom - 4, slot = (double)w / m->n, bw = CLAMP(slot * 0.2, 6, 18);
    for (int i = 0; i < m->n; i++) {
        double x = i * slot + slot / 2, k = i == m->n - 1 ? 1 : 0.55; /* o mês corrente em cor cheia */
        for (int s = 0; s < 2; s++) {
            Cents v = s ? m->f[i].expense : m->f[i].income;
            /* mês sem valor não ganha barra; valor muito pequeno ganha um traço mínimo para aparecer */
            if (v <= 0 && !hidden) continue;
            double hh = hidden ? ch * (s ? 0.35 : 0.5) : MAX(ch * (double)v / (double)max, bw);
            theme_cairo(cr, hidden ? pal->track : theme_alpha(s ? pal->red : pal->green, k));
            double r = bw / 2, bx = s ? x + 2.5 : x - 2.5 - bw;
            cairo_new_sub_path(cr);
            cairo_arc(cr, bx + r, bottom - hh + r, r, G_PI, 2 * G_PI);
            cairo_arc(cr, bx + r, bottom - r, r, 0, G_PI);
            cairo_close_path(cr);
            cairo_fill(cr);
        }
        theme_cairo(cr, i == m->n - 1 ? pal->text : pal->muted);
        text_at(cr, lay, BR_MONTHS_SHORT[ym_month(m->ym[i]) - 1], x, bottom + 14, 0.5);
    }
    g_object_unref(lay);
}

static gboolean bars_tip(GtkWidget *w, int x, int y, gboolean kb, GtkTooltip *tip, gpointer p) {
    (void)y;
    Bars *m = p;
    if (kb || m->n < 1) return FALSE;
    int i = CLAMP(x * m->n / MAX(gtk_widget_get_width(w), 1), 0, m->n - 1);
    g_autofree char *a = app_money(m->f[i].income), *b = app_money(m->f[i].expense), *my = br_month_year(m->ym[i]);
    g_autofree char *t = g_strdup_printf("%s\nReceitas: %s\nDespesas: %s", my, a, b);
    gtk_tooltip_set_text(tip, t);
    return TRUE;
}

GtkWidget *chart_month_bars_new(const Ym *yms, const Flow *flows, int n, int height, const char *a11y) {
    Bars *m = g_new0(Bars, 1);
    m->n = CLAMP(n, 1, 12);
    for (int i = 0; i < m->n; i++) { m->ym[i] = yms[i]; m->f[i] = flows[i]; }
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, -1, height);
    gtk_widget_set_hexpand(da, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), draw_bars, m, g_free);
    gtk_widget_set_has_tooltip(da, TRUE);
    g_signal_connect(da, "query-tooltip", G_CALLBACK(bars_tip), m);
    gtk_accessible_update_property(GTK_ACCESSIBLE(da), GTK_ACCESSIBLE_PROPERTY_LABEL, a11y ? a11y : "Gráfico de barras", -1);
    return da;
}

/* ---------------------------------------------------------------- miniatura do tema */

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 1.5 * G_PI);
    cairo_close_path(cr);
}

static void paint_window(cairo_t *cr, const FinPalette *p, double w, double h) {
    cairo_save(cr);
    rounded(cr, 0, 0, w, h, 16);
    cairo_clip(cr);
    ground_paint(cr, p, GROUND_BASE, 0, 0, w, h, h, p->bg);
    /* barra lateral com o item escolhido */
    double side = w * 0.22;
    theme_cairo(cr, p->side);
    cairo_rectangle(cr, 0, 0, side, h);
    cairo_fill(cr);
    theme_cairo(cr, p->nav_on);
    rounded(cr, 5, 9, side - 10, 8, 4);
    cairo_fill(cr);
    for (int i = 0; i < 3; i++) {
        theme_cairo(cr, theme_alpha(p->soft, 0.45));
        rounded(cr, 9, 23 + i * 10, side - 20, 4, 2);
        cairo_fill(cr);
    }
    /* o valor gigante, um painel e os blocos de cor */
    double cx = side + 9, cw = w - cx - 9;
    theme_cairo(cr, p->text);
    rounded(cr, cx, 11, cw * 0.5, 9, 4.5);
    cairo_fill(cr);
    theme_cairo(cr, p->surface);
    rounded(cr, cx, 28, cw, h * 0.26, 7);
    cairo_fill(cr);
    theme_cairo(cr, p->accent);
    rounded(cr, cx + 7, 35, cw * 0.34, 5, 2.5);
    cairo_fill(cr);
    double ty = 28 + h * 0.26 + 6, th = h - ty - 9, tw = (cw - 10) / 3;
    const guint32 tones[3] = {p->w_card, p->w_blue, p->w_goal};
    for (int i = 0; i < 3 && th > 4; i++) {
        theme_cairo(cr, tones[i]);
        rounded(cr, cx + i * (tw + 5), ty, tw, th, MIN(7, th / 2));
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

static void draw_preview(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    (void)a;
    ThemeId t = GPOINTER_TO_INT(p);
    if (t == THEME_AUTO) {
        /* "Sistema": metade clara, metade escura */
        cairo_save(cr);
        cairo_rectangle(cr, 0, 0, w / 2.0, h);
        cairo_clip(cr);
        paint_window(cr, theme_palette_for(THEME_LIGHT, FALSE), w, h);
        cairo_restore(cr);
        cairo_save(cr);
        cairo_rectangle(cr, w / 2.0, 0, w / 2.0, h);
        cairo_clip(cr);
        paint_window(cr, theme_palette_for(THEME_OLED, TRUE), w, h);
        cairo_restore(cr);
        return;
    }
    paint_window(cr, theme_palette_for(t, FALSE), w, h);
}

GtkWidget *theme_preview_new(ThemeId t) {
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, 110, 88);
    gtk_widget_set_hexpand(da, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), draw_preview, GINT_TO_POINTER(t), NULL);
    gtk_accessible_update_state(GTK_ACCESSIBLE(da), GTK_ACCESSIBLE_STATE_HIDDEN, TRUE, -1);
    return da;
}
