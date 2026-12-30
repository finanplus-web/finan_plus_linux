/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Peças de desenho das exportações, com Cairo e Pango. Não depende da janela: os testes também usam.
 */
#include "draw.h"
#include <cairo-pdf.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include <math.h>
#include <string.h>

/* ---------------------------------------------------------------- texto */

void ink_init(Ink *k, cairo_t *cr, gboolean draw) {
    k->cr = cr;
    k->draw = draw;
    k->pal = theme_palette_for(THEME_LIGHT, FALSE);
    k->lay = pango_cairo_create_layout(cr);
    /* sem ajuste ao pixel: a contagem de páginas e o desenho medem igual */
    cairo_font_options_t *o = cairo_font_options_create();
    cairo_font_options_set_hint_metrics(o, CAIRO_HINT_METRICS_OFF);
    cairo_font_options_set_hint_style(o, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_antialias(o, CAIRO_ANTIALIAS_GRAY);
    pango_cairo_context_set_font_options(pango_layout_get_context(k->lay), o);
    cairo_font_options_destroy(o);
    pango_layout_set_single_paragraph_mode(k->lay, TRUE);
}

void ink_clear(Ink *k) { g_clear_object(&k->lay); }

static void set_text(Ink *k, const char *t, double z, int weight, double max) {
    PangoFontDescription *fd = pango_font_description_from_string("Sans");
    pango_font_description_set_weight(fd, (PangoWeight)weight);
    pango_font_description_set_absolute_size(fd, z * PANGO_SCALE);
    pango_layout_set_font_description(k->lay, fd);
    pango_font_description_free(fd);
    PangoAttrList *al = pango_attr_list_new();
    if (z >= 50) pango_attr_list_insert(al, pango_attr_letter_spacing_new((int)(-0.03 * z * PANGO_SCALE)));
    pango_layout_set_attributes(k->lay, al);
    pango_attr_list_unref(al);
    pango_layout_set_text(k->lay, t, -1);
    pango_layout_set_width(k->lay, max > 0 ? (int)(max * PANGO_SCALE) : -1);
    pango_layout_set_ellipsize(k->lay, max > 0 ? PANGO_ELLIPSIZE_END : PANGO_ELLIPSIZE_NONE);
}

static double laid_width(Ink *k) {
    PangoRectangle r;
    pango_layout_get_extents(k->lay, NULL, &r);
    return r.width / (double)PANGO_SCALE;
}

double ink_width(Ink *k, const char *t, double z, int weight) {
    set_text(k, t, z, weight, 0);
    return laid_width(k);
}

static double ascent(double z) { return z * (z >= 29 ? 0.91 : 1.02); }
static double line_height(double z) { return z * (z >= 29 ? 1.14 : 1.35); }

double ink_text(Ink *k, const char *t, double x, double top, double z, int weight, guint32 color, Align al, double max) {
    if (k->draw && *t) {
        set_text(k, t, z, weight, max);
        double w = laid_width(k), base = pango_layout_get_baseline(k->lay) / (double)PANGO_SCALE;
        theme_cairo(k->cr, color);
        cairo_move_to(k->cr, al == AL_RIGHT ? x - w : al == AL_CENTER ? x - w / 2 : x, top + ascent(z) - base);
        pango_cairo_show_layout(k->cr, k->lay);
    }
    return line_height(z);
}

double ink_fit(Ink *k, const char *t, double max, double z, int weight) {
    double w = ink_width(k, t, z, weight);
    return w <= max ? z : z * max / w * 0.99;
}

double ink_value(Ink *k, const char *t, double x, double top, double z, double max, guint32 color, int weight, Align al) {
    double s = ink_fit(k, t, max, z, weight);
    ink_text(k, t, x, top + ascent(z) - ascent(s), s, weight, color, al, 0);
    return line_height(z);
}

GPtrArray *ink_wrap(Ink *k, const char *t, double max, double z, int weight, int max_lines) {
    GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
    g_auto(GStrv) paras = g_strsplit(t, "\n", -1);
    for (char **pa = paras; *pa; pa++) {
        g_auto(GStrv) words = g_strsplit(*pa, " ", -1);
        GString *cur = g_string_new(NULL);
        for (char **w = words; *w; w++) {
            g_autofree char *next = cur->len ? g_strdup_printf("%s %s", cur->str, *w) : g_strdup(*w);
            gboolean last = max_lines > 0 && (int)out->len == max_lines - 1; /* o resto fica na última, cortado com "…" */
            if (!cur->len || last || ink_width(k, next, z, weight) <= max) g_string_assign(cur, next);
            else {
                g_ptr_array_add(out, g_strdup(cur->str));
                g_string_assign(cur, *w);
            }
        }
        g_ptr_array_add(out, g_string_free(cur, FALSE));
        if (max_lines > 0 && (int)out->len >= max_lines) break;
    }
    return out;
}

/* ---------------------------------------------------------------- formas */

guint32 ink_wash(const FinPalette *p, const char *tone) {
    if (!strcmp(tone, "green") || !strcmp(tone, "teal")) return p->w_green;
    if (!strcmp(tone, "red")) return p->w_red;
    if (!strcmp(tone, "purple")) return p->w_card;
    if (!strcmp(tone, "orange") || !strcmp(tone, "yellow")) return p->w_goal;
    if (!strcmp(tone, "gray")) return p->w_gray;
    return p->w_blue;
}

void ink_rect(Ink *k, double x, double y, double w, double h, double r, guint32 color) {
    if (!k->draw || w <= 0 || h <= 0) return;
    cairo_t *cr = k->cr;
    theme_cairo(cr, color);
    r = MIN(r, MIN(w, h) / 2);
    cairo_new_path(cr);
    if (r > 0) {
        cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
        cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
        cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
        cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
        cairo_close_path(cr);
    } else cairo_rectangle(cr, x, y, w, h);
    cairo_fill(cr);
}

void ink_line(Ink *k, double x0, double x1, double y, double w) {
    if (!k->draw) return;
    theme_cairo(k->cr, 0x1A182238);
    cairo_set_line_width(k->cr, w);
    cairo_set_line_cap(k->cr, CAIRO_LINE_CAP_BUTT);
    cairo_new_path(k->cr);
    cairo_move_to(k->cr, x0, y);
    cairo_line_to(k->cr, x1, y);
    cairo_stroke(k->cr);
}

void ink_bar(Ink *k, double x, double top, double w, double h, double f, guint32 color, guint32 track) {
    ink_rect(k, x, top, w, h, h / 2, track);
    if (f > 0) ink_rect(k, x, top, MAX(h, w * MIN(f, 1)), h, h / 2, color);
}

void ink_ring(Ink *k, double cx, double cy, double size, double stroke, double f, guint32 color, guint32 track) {
    if (!k->draw) return;
    double r = (size - stroke) / 2;
    cairo_set_line_width(k->cr, stroke);
    theme_cairo(k->cr, track);
    cairo_new_path(k->cr);
    cairo_arc(k->cr, cx, cy, r, 0, 2 * G_PI);
    cairo_stroke(k->cr);
    if (f <= 0) return;
    theme_cairo(k->cr, color);
    cairo_set_line_cap(k->cr, CAIRO_LINE_CAP_ROUND);
    cairo_arc(k->cr, cx, cy, r, -G_PI / 2, -G_PI / 2 + 2 * G_PI * MIN(f, 1));
    cairo_stroke(k->cr);
    cairo_set_line_cap(k->cr, CAIRO_LINE_CAP_BUTT);
}

/* ---------------------------------------------------------------- ícones: o "d" do SVG vira traçado do Cairo */

static gboolean num(const char **s, double *out) {
    while (**s == ' ' || **s == ',' || **s == '\n') (*s)++;
    char *end;
    double v = g_ascii_strtod(*s, &end);
    if (end == *s) return FALSE;
    *s = end;
    *out = v;
    return TRUE;
}

/* as duas marcas do arco podem vir coladas no número seguinte ("0,0116") */
static gboolean flag(const char **s, gboolean *out) {
    while (**s == ' ' || **s == ',') (*s)++;
    if (**s != '0' && **s != '1') return FALSE;
    *out = **s == '1';
    (*s)++;
    return TRUE;
}

/* arco do SVG (pontas, raio e marcas) no arco do Cairo (centro e ângulos); os ícones só usam círculos */
static void svg_arc(cairo_t *cr, double x0, double y0, double r, gboolean large, gboolean sweep, double x, double y) {
    double dx = x - x0, dy = y - y0, d = hypot(dx, dy);
    if (d == 0) return;
    if (r < d / 2) r = d / 2;
    double h = sqrt(MAX(0, r * r - d * d / 4)), s = large == sweep ? -1 : 1;
    double cx = (x0 + x) / 2 - s * h * dy / d, cy = (y0 + y) / 2 + s * h * dx / d;
    double a0 = atan2(y0 - cy, x0 - cx), a1 = atan2(y - cy, x - cx);
    if (sweep) cairo_arc(cr, cx, cy, r, a0, a1);
    else cairo_arc_negative(cr, cx, cy, r, a0, a1);
}

static void svg_path(cairo_t *cr, const char *s) {
    double x = 0, y = 0, sx = 0, sy = 0, cx = 0, cy = 0;
    char cmd = 0, prev = 0;
    while (*s) {
        while (*s == ' ' || *s == ',' || *s == '\n') s++;
        if (!*s) break;
        if (g_ascii_isalpha(*s)) cmd = *s++;
        gboolean rel = g_ascii_islower(cmd);
        double ox = rel ? x : 0, oy = rel ? y : 0, a[6];
        switch (g_ascii_toupper(cmd)) {
        case 'Z':
            cairo_close_path(cr);
            x = sx; y = sy;
            cmd = 0;
            break;
        case 'M':
        case 'L':
            if (!num(&s, &a[0]) || !num(&s, &a[1])) return;
            x = ox + a[0]; y = oy + a[1];
            if (g_ascii_toupper(cmd) == 'M') { cairo_move_to(cr, x, y); sx = x; sy = y; cmd = rel ? 'l' : 'L'; }
            else cairo_line_to(cr, x, y);
            break;
        case 'H':
            if (!num(&s, &a[0])) return;
            x = ox + a[0];
            cairo_line_to(cr, x, y);
            break;
        case 'V':
            if (!num(&s, &a[0])) return;
            y = oy + a[0];
            cairo_line_to(cr, x, y);
            break;
        case 'C':
            for (int i = 0; i < 6; i++) if (!num(&s, &a[i])) return;
            cairo_curve_to(cr, ox + a[0], oy + a[1], ox + a[2], oy + a[3], ox + a[4], oy + a[5]);
            cx = ox + a[2]; cy = oy + a[3]; x = ox + a[4]; y = oy + a[5];
            break;
        case 'S': {
            for (int i = 0; i < 4; i++) if (!num(&s, &a[i])) return;
            gboolean smooth = prev == 'C' || prev == 'S';
            double bx = smooth ? 2 * x - cx : x, by = smooth ? 2 * y - cy : y;
            cairo_curve_to(cr, bx, by, ox + a[0], oy + a[1], ox + a[2], oy + a[3]);
            cx = ox + a[0]; cy = oy + a[1]; x = ox + a[2]; y = oy + a[3];
            break;
        }
        case 'Q': {
            for (int i = 0; i < 4; i++) if (!num(&s, &a[i])) return;
            double qx = ox + a[0], qy = oy + a[1], ex = ox + a[2], ey = oy + a[3];
            cairo_curve_to(cr, x + 2 * (qx - x) / 3, y + 2 * (qy - y) / 3, ex + 2 * (qx - ex) / 3, ey + 2 * (qy - ey) / 3, ex, ey);
            x = ex; y = ey;
            break;
        }
        case 'A': {
            gboolean large, sweep;
            if (!num(&s, &a[0]) || !num(&s, &a[1]) || !num(&s, &a[2]) || !flag(&s, &large) || !flag(&s, &sweep) || !num(&s, &a[3]) || !num(&s, &a[4])) return;
            svg_arc(cr, x, y, a[0], large, sweep, ox + a[3], oy + a[4]);
            x = ox + a[3]; y = oy + a[4];
            break;
        }
        default: return;
        }
        prev = cmd ? g_ascii_toupper(cmd) : 'Z';
    }
}

void ink_icon(Ink *k, const char *name, double cx, double cy, double size, guint32 color) {
    if (!k->draw) return;
    g_autofree char *res = g_strdup_printf("/com/finanplus/FinanPlus/icons/scalable/actions/fin-%s-symbolic.svg", name);
    g_autoptr(GBytes) b = g_resources_lookup_data(res, 0, NULL);
    if (!b) return;
    gsize n;
    const char *raw = g_bytes_get_data(b, &n);
    g_autofree char *svg = g_strndup(raw, n);
    cairo_save(k->cr);
    cairo_translate(k->cr, cx - size / 2, cy - size / 2);
    cairo_scale(k->cr, size / 256, size / 256);
    theme_cairo(k->cr, color);
    cairo_new_path(k->cr);
    for (char *p = svg; (p = strstr(p, " d=\"")); ) {
        p += 4;
        char *end = strchr(p, '"');
        if (!end) break;
        *end = 0;
        svg_path(k->cr, p);
        p = end + 1;
    }
    cairo_fill(k->cr);
    cairo_restore(k->cr);
}

void ink_dot(Ink *k, const char *name, double x, double top, double size, guint32 color, guint32 wash) {
    ink_rect(k, x, top, size, size, size / 2, wash);
    ink_icon(k, name, x + size / 2, top + size / 2, size * 0.52, color);
}

void ink_initial(Ink *k, const char *name, double cx, double cy, double size, guint32 color, guint32 wash) {
    ink_rect(k, cx - size / 2, cy - size / 2, size, size, size / 2, wash);
    double z = size * 0.46;
    while (*name == ' ') name++;
    g_autofree char *first = *name ? g_utf8_substring(name, 0, 1) : g_strdup("?");
    g_autofree char *up = g_utf8_strup(first, -1);
    ink_text(k, up, cx, cy + z * 0.36 - ascent(z), z, 700, color, AL_CENTER, 0);
}

void ink_logo(Ink *k, double x, double top, double size) {
    static cairo_surface_t *img; /* a mesma imagem em todas as folhas: o PDF guarda uma cópia só */
    if (!k->draw) return;
    if (!img) {
        g_autoptr(GBytes) png = g_resources_lookup_data("/com/finanplus/FinanPlus/icons/256x256/apps/com.finanplus.FinanPlus.png", 0, NULL);
        g_autoptr(GdkTexture) tex = png ? gdk_texture_new_from_bytes(png, NULL) : NULL;
        if (!tex) return;
        img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, gdk_texture_get_width(tex), gdk_texture_get_height(tex));
        cairo_surface_flush(img);
        gdk_texture_download(tex, cairo_image_surface_get_data(img), (gsize)cairo_image_surface_get_stride(img));
        cairo_surface_mark_dirty(img);
    }
    cairo_save(k->cr);
    cairo_translate(k->cr, x, top);
    cairo_scale(k->cr, size / cairo_image_surface_get_width(img), size / cairo_image_surface_get_height(img));
    cairo_set_source_surface(k->cr, img, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(k->cr), CAIRO_FILTER_BEST);
    cairo_paint(k->cr);
    cairo_restore(k->cr);
}

double ink_chip(Ink *k, const char *t, double right, double cy, double z, guint32 color, guint32 wash) {
    double w = ink_width(k, t, z, 500) + z * 1.7, h = z * 1.75;
    ink_rect(k, right - w, cy - h / 2, w, h, h / 2, wash);
    ink_text(k, t, right - w / 2, cy - z * 0.675, z, 500, color, AL_CENTER, 0);
    return w;
}

static void stop(cairo_pattern_t *pt, double at, guint32 c, double alpha) {
    cairo_pattern_add_color_stop_rgba(pt, at, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, alpha);
}

void ink_backdrop(Ink *k, double w, double h, Ground g, guint32 end) {
    if (!k->draw) return;
    cairo_t *cr = k->cr;
    cairo_save(cr);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_clip(cr);
    cairo_pattern_t *pt = cairo_pattern_create_linear(0, 0, 0, h);
    stop(pt, 0, k->pal->ground[g].m, 1);
    stop(pt, 1, end, 1);
    cairo_set_source(cr, pt);
    cairo_paint(cr);
    cairo_pattern_destroy(pt);
    /* os dois brilhos, um em cada canto de cima */
    const struct { double cx, rx, ry; guint32 c; } glow[2] = {{w, w, h * 0.97, k->pal->ground[g].b}, {0, w * 1.15, h * 0.96, k->pal->ground[g].a}};
    for (int i = 0; i < 2; i++) {
        cairo_save(cr);
        cairo_translate(cr, glow[i].cx, 0);
        cairo_scale(cr, glow[i].rx, glow[i].ry);
        pt = cairo_pattern_create_radial(0, 0, 0, 0, 0, 1);
        stop(pt, 0, glow[i].c, 1);
        stop(pt, 1, glow[i].c, 0);
        cairo_set_source(cr, pt);
        cairo_paint(cr);
        cairo_pattern_destroy(pt);
        cairo_restore(cr);
    }
    cairo_restore(cr);
}

/* ---------------------------------------------------------------- folhas A4 */

#define BOTTOM (PEN_H - 66)

static void close_page(Pen *p) {
    if (!p->pages) return;
    ink_text(&p->ink, p->footer, PEN_M, PEN_H - 48, 12, 400, p->ink.pal->muted, AL_LEFT, 0);
    g_autofree char *n = g_strdup_printf("Página %d de %d", p->pages, p->total > 0 ? p->total : p->pages);
    ink_text(&p->ink, n, PEN_W - PEN_M, PEN_H - 48, 12, 500, p->ink.pal->muted, AL_RIGHT, 0);
    if (p->ink.draw) cairo_show_page(p->ink.cr);
}

void pen_new_page(Pen *p) {
    Ink *k = &p->ink;
    close_page(p);
    p->pages++;
    p->y = 40;
    if (p->pages > 1) {
        ink_logo(k, PEN_M, 40, 24);
        ink_text(k, "Finan+", PEN_M + 32, 42.5, 14, 700, k->pal->text, AL_LEFT, 0);
        ink_text(k, p->right, PEN_W - PEN_M, 42.5, 14, 400, k->pal->muted, AL_RIGHT, 0);
        double x = PEN_M + 40 + ink_width(k, "Finan+", 14, 700);
        ink_text(k, p->title, x, 42.5, 14, 400, k->pal->muted, AL_LEFT, PEN_W - PEN_M - x - 16 - ink_width(k, p->right, 14, 400));
        p->y = 86;
    }
    p->top = p->y;
}

void pen_need(Pen *p, double h) { if (p->y + h > BOTTOM && p->y > p->top) pen_new_page(p); }

void pen_section(Pen *p, const char *title, const char *sub, double keep) {
    Ink *k = &p->ink;
    pen_need(p, 60 + keep);
    if (p->y > p->top) p->y += 12;
    p->y += ink_text(k, title, PEN_M + 4, p->y, 21, 700, k->pal->text, AL_LEFT, 0);
    if (sub && *sub) {
        g_autoptr(GPtrArray) ls = ink_wrap(k, sub, PEN_CW - 8, 13, 400, 0);
        for (guint i = 0; i < ls->len; i++) p->y += ink_text(k, ls->pdata[i], PEN_M + 4, p->y + 2, 13, 400, k->pal->muted, AL_LEFT, 0);
        p->y += 14;
    } else p->y += 10;
}

static void note_row(Pen *p, int i, double x0, double x1, double y, gpointer t) {
    (void)i;
    ink_text(&p->ink, t, x0, y + 9, 14, 400, p->ink.pal->muted, AL_LEFT, x1 - x0);
}
void pen_note(Pen *p, const char *t) { pen_panel(p, 1, 38, 20, note_row, 0, NULL, (gpointer)t); }

void pen_brand(Pen *p, const char *right) {
    Ink *k = &p->ink;
    ink_logo(k, PEN_M, p->y, 44);
    ink_text(k, "Finan+", PEN_M + 56, p->y + 8.5, 20, 700, k->pal->text, AL_LEFT, 0);
    ink_text(k, right, PEN_W - PEN_M, p->y + 13, 14, 400, INK_SOFT, AL_RIGHT, 0);
    p->y += 68;
}

void pen_inset(Pen *p, double x, double w, double h, const char *label, const char *value, const char *sub, double z, const char *icon, guint32 color) {
    Ink *k = &p->ink;
    ink_rect(k, x, p->y, w, h, 22, INK_INSET);
    double y = p->y + 12, lx = icon ? x + 41 : x + 16;
    if (icon) ink_icon(k, icon, x + 25, y + 9.5, 18, color);
    y += ink_text(k, label, lx, y, icon ? 14 : 13, 400, INK_SOFT, AL_LEFT, x + w - 14 - lx) + 2;
    y += ink_value(k, value, x + 16, y, z, w - 32, k->pal->text, 700, AL_LEFT) + 1;
    if (sub) ink_text(k, sub, x + 16, y, 13, 400, INK_SOFT, AL_LEFT, w - 30);
}

void pen_panel(Pen *p, int n, double row_h, double side, PenRow row, double head_h, PenRow head, gpointer data) {
    double x0 = PEN_M + side, x1 = PEN_W - PEN_M - side;
    for (int i = 0, part = 0; i < n; part++) {
        int fit = (int)floor((BOTTOM - p->y - 16 - head_h) / row_h + 1e-6);
        /* não deixa só o começo de uma lista no pé da página */
        if (p->y > p->top && fit < MIN(3, n - i)) { pen_new_page(p); part--; continue; }
        int c = CLAMP(fit, 1, n - i);
        if (n - i - c == 1 && c > 3) c--; /* nem deixa uma linha sozinha na página seguinte */
        double h = c * row_h + 16 + head_h, y = p->y + 8;
        ink_rect(&p->ink, PEN_M, p->y, PEN_CW, h, MIN(26, h / 2), INK_PANEL);
        if (head) { head(p, part, x0, x1, y, data); y += head_h; }
        for (int j = i; j < i + c; j++, y += row_h) {
            if (j > i || head) ink_line(&p->ink, x0, x1, y, 1);
            row(p, j, x0, x1, y, data);
        }
        p->y += h;
        i += c;
        if (i < n) pen_new_page(p);
    }
    p->y += 14;
}

void pen_pairs(Pen *p, int n, double h, PenRow block, gpointer data) {
    double w = (PEN_CW - 10) / 2;
    for (int i = 0; i < n; i += 2) {
        pen_need(p, h);
        for (int j = i; j < MIN(i + 2, n); j++) {
            double x = PEN_M + (j - i) * (w + 10);
            block(p, j, x, x + w, p->y, data);
        }
        p->y += h + 10;
    }
}

gboolean pen_write(const char *path, const char *footer, const char *title, const char *right, void (*layout)(Pen *, gpointer), gpointer data, GError **error) {
    Pen pen = {.footer = footer, .title = title, .right = right};
    /* 1ª passada: conta as páginas */
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 4, 4);
    cairo_t *cr = cairo_create(sf);
    ink_init(&pen.ink, cr, FALSE);
    pen_new_page(&pen);
    layout(&pen, data);
    close_page(&pen);
    ink_clear(&pen.ink);
    cairo_destroy(cr);
    cairo_surface_destroy(sf);
    /* 2ª passada: desenha */
    int total = pen.pages;
    sf = cairo_pdf_surface_create(path, PEN_W * PEN_PT, PEN_H * PEN_PT);
    cairo_pdf_surface_restrict_to_version(sf, CAIRO_PDF_VERSION_1_4); /* compatível com qualquer leitor */
    g_autofree char *meta = g_strdup_printf("%s · Finan+", title);
    cairo_pdf_surface_set_metadata(sf, CAIRO_PDF_METADATA_TITLE, meta);
    cairo_pdf_surface_set_metadata(sf, CAIRO_PDF_METADATA_CREATOR, "Finan+ (Linux)");
    cr = cairo_create(sf);
    cairo_scale(cr, PEN_PT, PEN_PT);
    pen = (Pen){.footer = footer, .title = title, .right = right, .total = total};
    ink_init(&pen.ink, cr, TRUE);
    pen_new_page(&pen);
    layout(&pen, data);
    close_page(&pen);
    ink_clear(&pen.ink);
    cairo_destroy(cr);
    cairo_surface_finish(sf);
    cairo_status_t st = cairo_surface_status(sf);
    cairo_surface_destroy(sf);
    if (st == CAIRO_STATUS_SUCCESS) return TRUE;
    g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "Erro ao gravar o PDF: %s", cairo_status_to_string(st));
    return FALSE;
}
