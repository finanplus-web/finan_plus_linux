/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Temas do Finan+ (as mesmas cores do app Android e da versão web, com contraste ≥ 4,5:1): Claro, OLED Cinza
 * e os temas pastel Lavanda, Sálvia, Pêssego e Céu e manteiga, cada um em versão clara e OLED.
 * Cada tema vira uma folha de estilo CSS gerada aqui: as cores nomeadas do libadwaita são
 * redefinidas e as classes .fin-* desenham os cartões no estilo do Finan+.
 */
#include "theme.h"
#include <adwaita.h>

/* bg, surface(ARGB), border(ARGB), text, muted, accent, accent2, on_accent, red, green, track, glowA, glowB
 * e, nos temas pastel, hero, hero_inner, hero_text, hero_muted, sel, on_sel, in_bg, out_bg */
static const FinPalette PALETTES[] = {
    /* Claro */
    {FALSE, 0xFFEEF4FF, 0xB8FFFFFF, 0xB8FFFFFF, 0xFF182238, 0xFF5B6579, 0xFF3A5FC8, 0xFFDFE8FF, 0xFFFFFFFF, 0xFFB03A4F, 0xFF1B7351, 0xFFDFE5EF, 0xFFD9E5FF, 0xFFFFE7ED},
    /* OLED Cinza */
    {TRUE, 0xFF181A1F, 0xFF23262D, 0xFF353941, 0xFFF1F3F6, 0xFFA8ADB7, 0xFF8AA8FF, 0xFF30343D, 0xFF10131A, 0xFFFF8A91, 0xFF63D6A5, 0xFF353941, 0xFF181A1F, 0xFF181A1F},
    /* Temas pastel (os mesmos do Android e do web), na ordem de ThemeId: cada um em versão clara e OLED */
    /* Lavanda: fundo leitoso, topo pastel com texto escuro do tema; ação no tom escuro */
    {FALSE, 0xFFF5F4FC, 0xF0FFFFFF, 0x1A2B2D5C, 0xFF2B2D5C, 0xFF4E5080, 0xFF2B2D5C, 0xFFE2E4FA, 0xFFFFFFFF, 0xFF8A3445, 0xFF2E6448, 0xFFE2E4FA, 0xFFCFD2F5, 0xFFF9E4E8,
     0xFFCFD2F5, 0xFFE2E4FA, 0xFF2B2D5C, 0xFF4E5080, 0xFFCFD2F5, 0xFF2B2D5C, 0xFFE2F2E8, 0xFFF9E4E8},
    /* Lavanda OLED: preto puro, cartões escuros tingidos; o pastel vira o destaque */
    {TRUE, 0xFF000000, 0xFF0F0F16, 0x14FFFFFF, 0xFFE8E9FB, 0xFFA6A8D4, 0xFFB9BDF0, 0xFF272948, 0xFF1B1C33, 0xFFF0A6B2, 0xFF8DD3AC, 0xFF272948, 0xFF000000, 0xFF000000,
     0xFF1B1C33, 0xFF272948, 0xFFE8E9FB, 0xFFA6A8D4, 0xFFB9BDF0, 0xFF1B1C33, 0xFF0E2018, 0xFF2A1419},
    /* Sálvia: fundo leitoso, topo pastel com texto escuro do tema; ação no tom escuro */
    {FALSE, 0xFFF3F7F3, 0xF0FFFFFF, 0x1A213A2C, 0xFF213A2C, 0xFF47624F, 0xFF213A2C, 0xFFE2F0E6, 0xFFFFFFFF, 0xFF8A3B2E, 0xFF2D5F35, 0xFFE2F0E6, 0xFFCFE5D6, 0xFFF8E3DE,
     0xFFCFE5D6, 0xFFE2F0E6, 0xFF213A2C, 0xFF47624F, 0xFFCFE5D6, 0xFF213A2C, 0xFFE6F0DC, 0xFFF8E3DE},
    /* Sálvia OLED: preto puro, cartões escuros tingidos; o pastel vira o destaque */
    {TRUE, 0xFF000000, 0xFF0D120F, 0x14FFFFFF, 0xFFE3F1E7, 0xFF9EBFA8, 0xFFA9D3B8, 0xFF1F3428, 0xFF15241B, 0xFFEFA99A, 0xFFA6D99A, 0xFF1F3428, 0xFF000000, 0xFF000000,
     0xFF15241B, 0xFF1F3428, 0xFFE3F1E7, 0xFF9EBFA8, 0xFFA9D3B8, 0xFF15241B, 0xFF142312, 0xFF2A1612},
    /* Pêssego: fundo leitoso, topo pastel com texto escuro do tema; ação no tom escuro */
    {FALSE, 0xFFFCF7F3, 0xF0FFFFFF, 0x1A4A2A1E, 0xFF4A2A1E, 0xFF6E4A3C, 0xFF4A2A1E, 0xFFFAE7DC, 0xFFFFFFFF, 0xFF8C3640, 0xFF2F5E3A, 0xFFFAE7DC, 0xFFF6D9C9, 0xFFF7E0E0,
     0xFFF6D9C9, 0xFFFAE7DC, 0xFF4A2A1E, 0xFF6E4A3C, 0xFFF6D9C9, 0xFF4A2A1E, 0xFFE3EFE2, 0xFFF7E0E0},
    /* Pêssego OLED: preto puro, cartões escuros tingidos; o pastel vira o destaque */
    {TRUE, 0xFF000000, 0xFF140E0B, 0x14FFFFFF, 0xFFFBE9DF, 0xFFD2AE9C, 0xFFF1C3AB, 0xFF3A261C, 0xFF2A1A13, 0xFFF2A9AF, 0xFF9DD3A6, 0xFF3A261C, 0xFF000000, 0xFF000000,
     0xFF2A1A13, 0xFF3A261C, 0xFFFBE9DF, 0xFFD2AE9C, 0xFFF1C3AB, 0xFF2A1A13, 0xFF0F2014, 0xFF2B1417},
    /* Céu e manteiga: fundo leitoso, topo pastel com texto escuro do tema; ação no tom escuro */
    {FALSE, 0xFFF3F7FB, 0xF0FFFFFF, 0x1A1E3A52, 0xFF1E3A52, 0xFF47647C, 0xFF1E3A52, 0xFFE0EDF7, 0xFFFFFFFF, 0xFF8F3B33, 0xFF2A6049, 0xFFE0EDF7, 0xFFCFE3F2, 0xFFFAE5E1,
     0xFFCFE3F2, 0xFFE0EDF7, 0xFF1E3A52, 0xFF47647C, 0xFFCFE3F2, 0xFF1E3A52, 0xFFE2F1EA, 0xFFFAE5E1},
    /* Céu e manteiga OLED: preto puro, cartões escuros tingidos; o pastel vira o destaque */
    {TRUE, 0xFF000000, 0xFF0C1116, 0x14FFFFFF, 0xFFE2EEF8, 0xFF9DB7CC, 0xFFF4E3A8, 0xFF1B3142, 0xFF2E2610, 0xFFF2AFA6, 0xFF92D2B5, 0xFF1B3142, 0xFF000000, 0xFF000000,
     0xFF12222F, 0xFF1B3142, 0xFFE2EEF8, 0xFF9DB7CC, 0xFFF4E3A8, 0xFF2E2610, 0xFF0E2119, 0xFF2B1513},
};
enum { P_LIGHT, P_OLED, P_FIRST_PASTEL };

static GtkCssProvider *provider = NULL;
static const FinPalette *current = &PALETTES[P_LIGHT];

const FinPalette *theme_palette(void) { return current; }

const FinPalette *theme_palette_for(ThemeId t, gboolean system_dark) {
    switch (t) {
    case THEME_LIGHT: return &PALETTES[P_LIGHT];
    case THEME_OLED: return &PALETTES[P_OLED];
    case THEME_AUTO: case THEME_COUNT: return system_dark ? &PALETTES[P_OLED] : &PALETTES[P_LIGHT];
    default: return &PALETTES[P_FIRST_PASTEL + (t - THEME_FIRST_PASTEL)];
    }
}

/* "rgba(r,g,b,a)" */
/* Sempre com ponto decimal: com o sistema em português, printf("%.3f") escreve "0,860", o GTK
 * recusa a cor ("Expected ')' at end of rgba()") e o tema inteiro deixava de ser aplicado. */
static char *css(guint32 argb) {
    char alpha[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(alpha, sizeof alpha, "%.3f", ((argb >> 24) & 255) / 255.0);
    return g_strdup_printf("rgba(%u,%u,%u,%s)", (argb >> 16) & 255, (argb >> 8) & 255, argb & 255, alpha);
}

/* cor opaca resultante de [fg] (com alfa) sobre [bg] */
static guint32 over(guint32 fg, guint32 bg) {
    double a = ((fg >> 24) & 255) / 255.0;
    guint32 out = 0xFF000000;
    for (int sh = 0; sh <= 16; sh += 8) {
        double f = (fg >> sh) & 255, b = (bg >> sh) & 255;
        out |= ((guint32)(f * a + b * (1 - a) + 0.5) & 255) << sh;
    }
    return out;
}

void theme_rgba(guint32 argb, GdkRGBA *out) {
    out->red = ((argb >> 16) & 255) / 255.0;
    out->green = ((argb >> 8) & 255) / 255.0;
    out->blue = (argb & 255) / 255.0;
    out->alpha = ((argb >> 24) & 255) / 255.0;
}

void theme_cairo(cairo_t *cr, guint32 argb) {
    cairo_set_source_rgba(cr, ((argb >> 16) & 255) / 255.0, ((argb >> 8) & 255) / 255.0, (argb & 255) / 255.0, ((argb >> 24) & 255) / 255.0);
}

static char *build_css(const FinPalette *p) {
    guint32 solid = over(p->surface, p->bg);
    guint32 popover = p->dark ? solid : 0xFFF7F9FF;
    g_autofree char *bg = css(p->bg), *surface = css(p->surface), *border = css(p->border), *text = css(p->text),
                    *muted = css(p->muted), *accent = css(p->accent), *accent2 = css(p->accent2), *on = css(p->on_accent),
                    *red = css(p->red), *green = css(p->green), *track = css(p->track), *ga = css(p->glow_a), *gb = css(p->glow_b),
                    *sol = css(solid), *pop = css(popover);
    guint32 accent_soft_argb = (p->accent & 0x00FFFFFF) | 0x24000000;
    guint32 green_soft_argb = (p->green & 0x00FFFFFF) | 0x24000000;
    guint32 red_soft_argb = (p->red & 0x00FFFFFF) | 0x1F000000;
    g_autofree char *accent_soft = css(accent_soft_argb), *green_soft = css(green_soft_argb), *red_soft = css(red_soft_argb);
    guint32 stat_argb = p->dark ? 0x0FFFFFFF : 0x8CFFFFFF;
    g_autofree char *stat = css(stat_argb);
    guint32 sidebar_argb = p->dark ? over(0x14FFFFFF, p->bg) : over(0x66FFFFFF, p->bg);
    g_autofree char *sidebar = css(sidebar_argb);

    return g_strdup_printf(
        /* cores nomeadas do libadwaita */
        "/* Finan+ %17$s */\n"
        "@define-color window_bg_color %1$s;\n"
        "@define-color window_fg_color %4$s;\n"
        "@define-color view_bg_color %14$s;\n"
        "@define-color view_fg_color %4$s;\n"
        "@define-color headerbar_bg_color %1$s;\n"
        "@define-color headerbar_fg_color %4$s;\n"
        "@define-color headerbar_backdrop_color %1$s;\n"
        "@define-color sidebar_bg_color %18$s;\n"
        "@define-color sidebar_fg_color %4$s;\n"
        "@define-color sidebar_backdrop_color %18$s;\n"
        "@define-color card_bg_color %14$s;\n"
        "@define-color card_fg_color %4$s;\n"
        "@define-color dialog_bg_color %15$s;\n"
        "@define-color dialog_fg_color %4$s;\n"
        "@define-color popover_bg_color %15$s;\n"
        "@define-color popover_fg_color %4$s;\n"
        "@define-color accent_bg_color %6$s;\n"
        "@define-color accent_fg_color %8$s;\n"
        "@define-color accent_color %6$s;\n"
        "@define-color destructive_bg_color %9$s;\n"
        "@define-color destructive_color %9$s;\n"
        "@define-color success_color %10$s;\n"
        "@define-color error_color %9$s;\n"
        /* Fundo liso. Os brilhos em degradê (radial-gradient) do app saíram do Linux: o GTK desenha o degradê em
           faixas visíveis, sem a suavidade do Android, e o brilho ficava manchado atrás dos cartões. As cores dos brilhos
           (glow_a, glow_b) seguem nas paletas: o Android e o web usam. */
        ".fin-content { background-color: %1$s; background-image: none; }\n"
        /* os argumentos posicionais precisam aparecer todos no formato (printf): brilhos guardados, sem uso */
        "/* %12$s %13$s */\n"
        ".fin-card { background-color: %2$s; border: 1px solid %3$s; border-radius: 24px; padding: 18px;"
        " box-shadow: 0 6px 22px rgba(0,0,0,%19$s); }\n"
        ".fin-card.fin-hero { border-radius: 30px; padding: 22px; }\n"
        ".fin-card.fin-flat { box-shadow: none; }\n"
        ".fin-card.fin-tight { padding: 14px; border-radius: 20px; }\n"
        ".fin-stat { background-color: %16$s; border-radius: 20px; padding: 14px; }\n"
        ".fin-soft { background-color: %7$s; border-radius: 16px; padding: 12px; }\n"
        ".fin-tip { background-color: alpha(%7$s, 0.55); border-radius: 18px; padding: 12px; }\n"
        ".fin-why { background-color: alpha(%7$s, 0.75); border-radius: 12px; padding: 10px; }\n"
        ".fin-hint { background-color: %20$s; border-radius: 16px; padding: 8px 12px; }\n"
        ".fin-eyebrow { font-size: 0.78em; font-weight: 700; letter-spacing: 0.06em; color: %5$s; }\n"
        ".fin-title { font-size: 1.25em; font-weight: 800; }\n"
        ".fin-page-title { font-size: 1.9em; font-weight: 800; }\n"
        ".fin-muted { color: %5$s; }\n"
        "button.fin-link { padding: 4px 6px; margin-left: -6px; min-height: 0; font-weight: 700; }\n"
        ".fin-green { color: %10$s; }\n"
        ".fin-red { color: %9$s; }\n"
        ".fin-accent { color: %6$s; }\n"
        ".fin-money { font-weight: 800; font-feature-settings: 'tnum'; }\n"
        ".fin-money-big { font-size: 1.75em; font-weight: 800; font-feature-settings: 'tnum'; }\n"
        ".fin-money-mid { font-size: 1.2em; font-weight: 800; font-feature-settings: 'tnum'; }\n"
        ".fin-badge { border-radius: 99px; padding: 4px 10px; font-size: 0.85em; font-weight: 700; }\n"
        ".fin-badge.green { background-color: %21$s; color: %10$s; }\n"
        ".fin-badge.accent { background-color: %20$s; color: %6$s; }\n"
        ".fin-badge.red { background-color: %22$s; color: %9$s; }\n"
        ".fin-quick { background-color: %7$s; color: %4$s; border-radius: 17px; padding: 12px 10px; font-weight: 700; border: none; box-shadow: none; }\n"
        ".fin-quick:hover { background-color: alpha(%6$s, 0.20); }\n"
        ".fin-pill { border-radius: 99px; padding: 6px 14px; background-color: %7$s; color: %4$s; font-weight: 600; border: none; box-shadow: none; min-height: 0; }\n"
        ".fin-pill:hover { background-color: alpha(%6$s, 0.22); }\n"
        ".fin-pill:checked, .fin-pill.selected { background-color: %6$s; color: %8$s; }\n"
        ".fin-pill.danger { color: %9$s; }\n"
        ".fin-round { border-radius: 99px; min-width: 38px; min-height: 38px; padding: 0; background-color: %7$s; color: %4$s; border: none; box-shadow: none; }\n"
        ".fin-round:hover { background-color: alpha(%6$s, 0.22); }\n"
        ".fin-glyph { background-color: %7$s; border-radius: 14px; min-width: 42px; min-height: 42px; color: %4$s; font-weight: 800; }\n"
        ".fin-bar { min-height: 10px; }\n"
        ".fin-row { background-color: %2$s; border: 1px solid %3$s; border-radius: 18px; padding: 10px 12px; }\n"
        ".fin-row:hover { background-color: alpha(%6$s, 0.08); }\n"
        "list.fin-list { background: transparent; }\n"
        "list.fin-list > row { padding: 3px 0; background: none; border-radius: 18px; }\n"
        "list.fin-list > row:hover { background: none; }\n"
        "list.fin-list > row:focus-visible > .fin-row { outline: 2px solid %6$s; outline-offset: -2px; }\n"
        ".fin-check { min-width: 30px; min-height: 30px; border-radius: 99px; border: 2px solid %5$s; padding: 0; background: none; box-shadow: none; }\n"
        ".fin-check.on { background-color: %10$s; border-color: %10$s; color: %8$s; }\n"
        ".fin-late { color: %9$s; font-weight: 700; }\n"
        ".fin-plain-flow > flowboxchild { padding: 0; background: none; }\n"
        ".fin-round.on { background-color: %6$s; color: %8$s; }\n"
        ".fin-row.fin-sim-on { border: 2px solid %6$s; background-color: alpha(%6$s, 0.10); }\n"
        ".fin-row.fin-whatif { padding: 14px 16px; }\n"
        ".fin-day-head { padding: 12px 6px 4px 6px; }\n"
        ".fin-segment { background-color: alpha(%7$s, 0.6); border-radius: 99px; padding: 3px; }\n"
        ".fin-cal-day { border-radius: 14px; padding: 6px 6px; background-color: %2$s; border: 1px solid %3$s; box-shadow: none; min-height: 0; }\n"
        ".fin-cal-day:hover { background-color: alpha(%6$s, 0.10); }\n"
        ".fin-cal-day.past .fin-cal-n { opacity: 0.6; }\n"
        ".fin-cal-day.today { border: 2px solid %6$s; }\n"
        ".fin-cal-day.sel { background-color: alpha(%6$s, 0.20); border: 2px solid %6$s; }\n"
        ".fin-cal-n { font-weight: 800; }\n"
        ".fin-cal-v { font-size: 0.82em; font-weight: 800; }\n"
        ".fin-dot { border-radius: 99px; min-width: 7px; min-height: 7px; }\n"
        ".fin-dot.income { background-color: %10$s; }\n"
        ".fin-dot.expense { background-color: %9$s; }\n"
        ".fin-dot.card { background-color: #8e5bd6; }\n"
        ".fin-swatch { min-width: 22px; min-height: 9px; border-radius: 99px; border: 1px solid alpha(%5$s, 0.5); }\n"
        ".fin-theme-btn { border-radius: 17px; padding: 12px; background-color: %7$s; color: %4$s; border: 2px solid transparent; box-shadow: none; }\n"
        ".fin-theme-btn.selected { border-color: %6$s; background-color: alpha(%6$s, 0.18); }\n"
        ".fin-sidebar-total { background-color: %2$s; border: 1px solid %3$s; border-radius: 18px; padding: 12px; margin: 10px; }\n"
        ".navigation-sidebar > row { border-radius: 12px; margin: 2px 8px; padding: 8px 10px; }\n"
        ".navigation-sidebar.fin-rail > row { margin: 2px 6px; padding: 10px 0; }\n"
        ".navigation-sidebar.fin-rail > row > box { margin-left: 0; margin-right: 0; }\n"
        ".fin-lock { background-color: %1$s; background-image: none; }\n"
        ".fin-pin-dot { min-width: 14px; min-height: 14px; border-radius: 99px; background-color: %11$s; }\n"
        ".fin-pin-dot.on { background-color: %6$s; }\n"
        ".fin-mono { font-family: monospace; font-size: 0.85em; }\n"
        "levelbar.fin-level trough { min-height: 9px; border-radius: 99px; background-color: %11$s; }\n"
        "levelbar.fin-level block.filled { border-radius: 99px; background-color: %6$s; }\n"
        "levelbar.fin-level.warn block.filled { background-color: #E6A23C; }\n"
        "levelbar.fin-level.over block.filled { background-color: %9$s; }\n"
        "levelbar.fin-level.green block.filled { background-color: %10$s; }\n"
        "levelbar.fin-level.red block.filled { background-color: %9$s; }\n"
        "levelbar.fin-level block.empty { background-color: transparent; }\n",
        bg, surface, border, text, muted, accent, accent2, on, red, green, track, ga, gb, sol, pop, stat, "",
        sidebar, p->dark ? "0.22" : "0.06", accent_soft, green_soft, red_soft);
}

/* libadwaita 1.6 em diante pinta os componentes com variáveis CSS (--window-bg-color…), e não mais
 * com as cores nomeadas (@window_bg_color). Para o tema funcionar nas duas gerações, as mesmas
 * cores também são definidas como variáveis quando a biblioteca é nova. */
static char *build_vars(const FinPalette *p) {
    guint32 solid = over(p->surface, p->bg);
    guint32 popover = p->dark ? solid : 0xFFF7F9FF;
    guint32 sidebar_argb = p->dark ? over(0x14FFFFFF, p->bg) : over(0x66FFFFFF, p->bg);
    g_autofree char *bg = css(p->bg), *text = css(p->text), *accent = css(p->accent), *on = css(p->on_accent),
                    *red = css(p->red), *green = css(p->green), *sol = css(solid), *pop = css(popover), *side = css(sidebar_argb);
    return g_strdup_printf(
        ":root {\n"
        "  --window-bg-color: %1$s; --window-fg-color: %2$s;\n"
        "  --view-bg-color: %3$s; --view-fg-color: %2$s;\n"
        "  --headerbar-bg-color: %1$s; --headerbar-fg-color: %2$s; --headerbar-backdrop-color: %1$s;\n"
        "  --sidebar-bg-color: %4$s; --sidebar-fg-color: %2$s; --sidebar-backdrop-color: %4$s;\n"
        "  --secondary-sidebar-bg-color: %4$s; --secondary-sidebar-fg-color: %2$s;\n"
        "  --card-bg-color: %3$s; --card-fg-color: %2$s;\n"
        "  --dialog-bg-color: %5$s; --dialog-fg-color: %2$s;\n"
        "  --popover-bg-color: %5$s; --popover-fg-color: %2$s;\n"
        "  --accent-bg-color: %6$s; --accent-fg-color: %7$s; --accent-color: %6$s;\n"
        "  --destructive-bg-color: %8$s; --destructive-color: %8$s; --error-color: %8$s; --success-color: %9$s;\n"
        "}\n",
        bg, text, sol, side, pop, accent, on, red, green);
}

/* Regras diretas para os componentes que levam a cor de destaque. Temas de terceiros instalados em
 * ~/.config/gtk-4.0/gtk.css (ex.: Blackline, cores do KDE) costumam pintar esses componentes com
 * valores fixos, que as cores nomeadas não alcançam; aqui o Finan+ define os próprios. */
static char *build_widgets(const FinPalette *p) {
    guint32 solid = over(p->surface, p->bg);
    g_autofree char *bg = css(p->bg), *text = css(p->text), *muted = css(p->muted), *accent = css(p->accent), *on = css(p->on_accent),
                    *accent2 = css(p->accent2), *sol = css(solid), *border = css(p->border), *track = css(p->track);
    return g_strdup_printf(
        "window.background { background-color: %1$s; color: %2$s; }\n"
        "button.suggested-action { background-color: %4$s; color: %5$s; background-image: none; border: none; }\n"
        "button.suggested-action:hover { background-color: shade(%4$s, 1.08); }\n"
        "button.suggested-action:active { background-color: shade(%4$s, 0.92); }\n"
        "button.destructive-action { color: %10$s; }\n"
        /* listas arredondadas (boxed-list: ex. "O que há de novo"/"Detalhes" em Sobre, editores): temas do sistema
           como o Blackline pintam o fundo da lista sem cantos arredondados, aparecendo um quadrado atrás do cartão */
        "list.boxed-list { background-color: %7$s; border-radius: 12px; box-shadow: 0 0 0 1px %8$s; border: none; }\n"
        "list.boxed-list > row { background-color: transparent; }\n"
        "list.boxed-list > row:first-child { border-top-left-radius: 12px; border-top-right-radius: 12px; }\n"
        "list.boxed-list > row:last-child { border-bottom-left-radius: 12px; border-bottom-right-radius: 12px; }\n"
        "list.boxed-list > row.activatable:hover { background-color: alpha(%2$s, 0.05); }\n"
        "list.boxed-list > row.activatable:active { background-color: alpha(%2$s, 0.09); }\n"
        ".navigation-sidebar { background-color: transparent; }\n"
        ".navigation-sidebar > row { background-color: transparent; }\n"
        ".navigation-sidebar > row:hover { background-color: alpha(%2$s, 0.06); }\n"
        ".navigation-sidebar > row:selected { background-color: alpha(%4$s, 0.16); color: %2$s; }\n"
        ".navigation-sidebar > row:selected:hover { background-color: alpha(%4$s, 0.22); }\n"
        ".navigation-sidebar > row:selected image { color: %4$s; }\n"
        "entry, spinbutton, textview, dropdown > button { background-color: %7$s; color: %2$s; border-color: %8$s; }\n"
        "entry:focus-within { outline-color: alpha(%4$s, 0.6); }\n"
        "dropdown > button, dropdown popover { color: %2$s; }\n"
        "popover > contents, popover > arrow { background-color: %7$s; color: %2$s; }\n"
        "switch { background-color: %9$s; }\n"
        "switch:checked { background-color: %4$s; }\n"
        "checkbutton check:checked, checkbutton radio:checked { background-color: %4$s; color: %5$s; }\n"
        "toast { background-color: alpha(%2$s, 0.92); color: %1$s; }\n"
        "label.dim-label, .dim-label { color: %3$s; }\n"
        /* 1.6.0: ícone em quadradinho (Meu dinheiro) e "Entrou R$ X" do fluxo do dinheiro */
        "image.fin-tile { background-color: %6$s; color: %4$s; border-radius: 14px; padding: 12px; }\n"
        "row.fin-value-row text { font-size: 1.35em; font-weight: 800; }\n"
        ".fin-flow-pill { background-color: %2$s; color: %1$s; border-radius: 24px; padding: 8px 20px; font-weight: 800; }\n"
        "selection { background-color: alpha(%4$s, 0.30); }\n"
        "link, button.link { color: %4$s; }\n"
        ".fin-pill:checked, .fin-pill.selected { background-color: %4$s; color: %5$s; }\n"
        ".linked > togglebutton:checked, .linked > button:checked { background-color: %4$s; color: %5$s; background-image: none; }\n"
        ".linked > togglebutton:checked:hover { background-color: shade(%4$s, 1.08); }\n"
        /* Blindagem contra o tema do sistema (só valem as cores do Finan+). Temas de distribuição (Zorin, KDE, Blackline…)
           pintam seleção e botões com degradê (background-image), sombra interna (box-shadow) ou cor direto no texto
           (row:selected label); como as regras acima só trocam background-color e color, o degradê e o texto do sistema
           continuavam por cima, como na linha selecionada da barra lateral. Aqui esses três ficam com o Finan+. */
        ".navigation-sidebar > row, .navigation-sidebar > row:hover, .navigation-sidebar > row:selected, .navigation-sidebar > row:focus,"
        " list > row, list > row:selected, listview > row, listview > row:selected, columnview > listview > row:selected,"
        " button, togglebutton, menubutton > button, headerbar, headerbar *, popover > contents, tooltip, entry, spinbutton,"
        " switch, switch > slider, scale > trough, scale > trough > highlight, progressbar > trough > progress, notebook > header > tabs > tab"
        " { background-image: none; text-shadow: none; -gtk-icon-shadow: none; }\n"
        ".navigation-sidebar > row, .navigation-sidebar > row:selected, list > row:selected, listview > row:selected { box-shadow: none; outline-color: alpha(%4$s, 0.5); }\n"
        ".navigation-sidebar > row label, .navigation-sidebar > row:selected label, .navigation-sidebar > row:hover label { color: %2$s; }\n"
        ".navigation-sidebar > row image { color: %3$s; }\n"
        "list > row:selected, listview > row:selected { background-color: alpha(%4$s, 0.16); color: %2$s; }\n"
        "list > row:selected label, listview > row:selected label { color: %2$s; }\n"
        "tooltip { background-color: %7$s; color: %2$s; border: 1px solid %8$s; border-radius: 10px; box-shadow: none; }\n"
        "tooltip > box, tooltip label { background: none; color: %2$s; }\n"
        "scrollbar slider { background-color: alpha(%2$s, 0.35); background-image: none; }\n"
        "scrollbar slider:hover { background-color: alpha(%2$s, 0.5); }\n"
        "/* %6$s */\n",
        bg, text, muted, accent, on, accent2, sol, border, track, css(p->red));
}

/* Cores dos ícones em quadradinho (Ajustes, Meu dinheiro, Início): fundo suave e ícone na cor cheia.
 * Nos temas claros, tons pastel; nos escuros, a mesma cor clara sobre ela mesma bem transparente. */
static const struct { const char *name; guint32 light_fg, light_bg, dark_fg; } TILES[] = {
    {"blue", 0xFF3552CF, 0xFFE3EAFC, 0xFF8AA8FF},   {"green", 0xFF17643F, 0xFFDDF2E7, 0xFF63D6A5},
    {"orange", 0xFF9A4F0C, 0xFFFDEEDC, 0xFFF2A65A}, {"red", 0xFFA8293F, 0xFFFBE3E7, 0xFFFF8A91},
    {"purple", 0xFF5B3FB0, 0xFFEDE6FA, 0xFFB9A3FF}, {"yellow", 0xFF7A5A00, 0xFFFDF3D6, 0xFFE8C766},
    {"teal", 0xFF0E6E77, 0xFFDCF3F4, 0xFF5ED3DB},   {"gray", 0xFF404A5E, 0xFFE4E9F4, 0xFFB7C0CF},
};

static char *build_extra(const FinPalette *p) {
    GString *g = g_string_new(NULL);
    for (guint i = 0; i < G_N_ELEMENTS(TILES); i++) {
        g_autofree char *fg = css(p->dark ? TILES[i].dark_fg : TILES[i].light_fg);
        g_autofree char *bg = css(p->dark ? ((TILES[i].dark_fg & 0x00FFFFFF) | 0x2E000000) : TILES[i].light_bg);
        g_string_append_printf(g, ".fin-ico.%s { background-color: %s; color: %s; }\n", TILES[i].name, bg, fg);
        g_string_append_printf(g, ".fin-glyph.%s { background-color: %s; color: %s; }\n", TILES[i].name, bg, fg);
    }
    guint32 solid = over(p->surface, p->bg);
    g_autofree char *accent = css(p->accent), *accent2 = css(p->accent2), *muted = css(p->muted), *text = css(p->text),
                    *stat = css(p->dark ? 0x0FFFFFFF : 0x8CFFFFFF), *sol = css(solid), *border = css(p->border), *track = css(p->track);
    g_string_append_printf(g,
        ".fin-ico { border-radius: 12px; min-width: 38px; min-height: 38px; }\n"
        ".fin-ico.big { border-radius: 14px; min-width: 44px; min-height: 44px; }\n"
        /* Ajustes: lista de seções à esquerda (como nas configurações do GNOME) */
        "button.fin-set-item { padding: 10px 12px; border-radius: 16px; background: none; border: none; box-shadow: none; color: %4$s; }\n"
        "button.fin-set-item:hover { background-color: alpha(%1$s, 0.07); }\n"
        "button.fin-set-item.selected { background-color: %2$s; }\n"
        "button.fin-set-item.selected .fin-chevron { color: %1$s; }\n"
        ".fin-set-group { padding: 12px 12px 4px 12px; }\n"
        /* linhas compactas dos cartões do Início (vencimentos, últimos lançamentos) */
        "button.fin-line { padding: 8px 6px; border-radius: 12px; background: none; border: none; box-shadow: none; min-height: 0; color: %4$s; }\n"
        "button.fin-line:hover { background-color: alpha(%1$s, 0.07); }\n"
        ".fin-sep { min-height: 1px; background-color: alpha(%3$s, 0.18); }\n"
        /* barra de filtros de Lançamentos e quadros de valor */
        ".fin-filterbar { padding: 10px 12px; border-radius: 20px; }\n"
        ".fin-stat-soft { background-color: %5$s; border-radius: 16px; padding: 12px 14px; }\n"
        ".fin-drop { border: 2px dashed alpha(%1$s, 0.45); border-radius: 16px; padding: 16px; }\n"
        ".fin-drop.over { background-color: alpha(%1$s, 0.10); border-color: %1$s; }\n"
        /* categorias em quadradinhos (Meu dinheiro) */
        "button.fin-cat-tile { background-color: %5$s; border-radius: 16px; padding: 12px 6px; border: none; box-shadow: none; color: %4$s; }\n"
        "button.fin-cat-tile:hover { background-color: alpha(%1$s, 0.10); }\n"
        /* prévia do tema em Ajustes › Aparência */
        "button.fin-theme-card { padding: 10px; border-radius: 18px; background-color: %6$s; border: 2px solid %7$s; box-shadow: none; color: %4$s; }\n"
        "button.fin-theme-card:hover { border-color: alpha(%1$s, 0.5); }\n"
        "button.fin-theme-card.selected { border-color: %1$s; }\n"
        ".fin-segbar { background-color: %8$s; border-radius: 12px; padding: 3px; }\n"
        ".fin-segbar > button { border-radius: 9px; padding: 6px 12px; background: none; border: none; box-shadow: none; min-height: 0; color: %4$s; font-weight: 600; }\n"
        ".fin-segbar > button:checked { background-color: %6$s; font-weight: 800; box-shadow: 0 1px 2px rgba(0,0,0,0.12); }\n"
        /* densidade (Ajustes › Aparência): espaçamento dos cartões e das linhas */
        ".fin-compact .fin-card { padding: 12px 14px; border-radius: 18px; }\n"
        ".fin-compact .fin-card.fin-hero { padding: 16px; border-radius: 22px; }\n"
        ".fin-compact .fin-stat { padding: 10px 12px; border-radius: 16px; }\n"
        ".fin-compact .fin-row { padding: 5px 10px; border-radius: 14px; }\n"
        ".fin-compact button.fin-line { padding: 4px 6px; }\n"
        ".fin-comfy .fin-card { padding: 24px; }\n"
        ".fin-comfy .fin-card.fin-hero { padding: 28px; }\n"
        ".fin-comfy .fin-row { padding: 14px 16px; }\n"
        ".fin-comfy button.fin-line { padding: 12px 8px; }\n",
        accent, accent2, muted, text, stat, sol, border, track);
    /* Lançamentos em pílula (como no Android): Lista | Calendário numa pílula, o mês numa pílula larga com as setas
     * dentro e a pílula "Filtros". A opção ativa usa a cor do tema; nos pastel claros, o pastel com texto escuro. */
    g_autofree char *sel = css(p->sel ? p->sel : p->accent), *on_sel = css(p->sel ? p->on_sel : p->on_accent);
    g_string_append_printf(g,
        ".fin-segment { background-color: %3$s; border-radius: 99px; padding: 4px; }\n"
        ".fin-segment > togglebutton.fin-seg { border-radius: 99px; padding: 6px 14px; min-height: 0; background: none; border: none;"
        " box-shadow: none; color: %5$s; font-weight: 650; }\n"
        ".fin-segment > togglebutton.fin-seg:hover { background-color: alpha(%4$s, 0.08); }\n"
        ".fin-segment > togglebutton.fin-seg:checked { background-color: %1$s; color: %2$s; }\n"
        ".fin-monthpill { background-color: %3$s; border-radius: 99px; padding: 3px; }\n"
        ".fin-monthpill > button.fin-round { background-color: %6$s; color: %4$s; min-width: 40px; min-height: 40px; }\n"
        ".fin-monthpill > button.fin-round:hover { background-color: alpha(%6$s, 0.75); }\n"
        "button.fin-filterpill { border-radius: 99px; padding: 8px 16px 8px 14px; min-height: 30px; background-color: %3$s; color: %4$s;"
        " border: none; box-shadow: none; font-weight: 650; }\n"
        "button.fin-filterpill:hover { background-color: alpha(%4$s, 0.12); }\n"
        "button.fin-filterpill.on { background-color: %1$s; color: %2$s; }\n"
        ".fin-round.on { background-color: %1$s; color: %2$s; }\n",
        sel, on_sel, accent2, text, muted, sol);
    if (p->hero) {
        /* temas pastel: topo do Início em cor sólida (sem brilho), com o texto escuro do tema (ou claro, no OLED) */
        g_autofree char *hero = css(p->hero), *inner = css(p->hero_inner), *ht = css(p->hero_text), *hm = css(p->hero_muted),
                        *in = css(p->in_bg), *out = css(p->out_bg);
        g_string_append_printf(g,
            /* sem halo colorido em volta: no OLED ele aparecia como um brilho azulado no preto */
            ".fin-card.fin-hero { background-color: %1$s; background-image: none; border-color: transparent; color: %3$s; }\n"
            ".fin-card.fin-hero .fin-muted, .fin-card.fin-hero .fin-eyebrow { color: %4$s; }\n"
            ".fin-card.fin-hero .fin-soft, .fin-card.fin-hero .fin-stat, .fin-card.fin-hero .fin-stat-soft { background-color: %2$s; }\n"
            ".fin-stat.fin-in, .fin-stat-soft.fin-in { background-color: %5$s; }\n"
            ".fin-stat.fin-out, .fin-stat-soft.fin-out { background-color: %6$s; }\n",
            hero, inner, ht, hm, in, out);
    }
    return g_string_free(g, FALSE);
}

void theme_apply(ThemeId t) {
    AdwStyleManager *sm = adw_style_manager_get_default();
    if (t == THEME_AUTO) adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_DEFAULT);
    gboolean dark = t == THEME_AUTO ? adw_style_manager_get_dark(sm) : FALSE;
    current = theme_palette_for(t, dark);
    if (t != THEME_AUTO) adw_style_manager_set_color_scheme(sm, current->dark ? ADW_COLOR_SCHEME_FORCE_DARK : ADW_COLOR_SCHEME_FORCE_LIGHT);
    if (!provider) {
        provider = gtk_css_provider_new();
        /* acima da prioridade "do usuário": algumas distribuições e ferramentas de temas gravam
         * ~/.config/gtk-4.0/gtk.css redefinindo as cores do libadwaita, o que impedia a troca de tema */
        gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
                                                   GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
    }
    g_autofree char *base = build_css(current);
    g_autofree char *vars = adw_get_major_version() > 1 || adw_get_minor_version() >= 6 ? build_vars(current) : g_strdup("");
    g_autofree char *widgets = build_widgets(current);
    g_autofree char *extra = build_extra(current);
    g_autofree char *sheet = g_strconcat(base, vars, widgets, extra, NULL);
    gtk_css_provider_load_from_string(provider, sheet);
    if (g_getenv("FINAN_PLUS_DEBUG")) g_printerr("[Finan+] tema %d aplicado (escuro=%d, libadwaita %u.%u)\n", t, current->dark, adw_get_major_version(), adw_get_minor_version());
}

void theme_swatch(ThemeId t, guint32 *a, guint32 *b) {
    /* na ordem de ThemeId: Sistema, Claro, OLED Cinza e os pastel (claro, OLED) */
    static const guint32 S[THEME_COUNT][2] = {
        {0xFFD9E5FF, 0xFF181A1F}, {0xFFEEF4FF, 0xFF3A5FC8}, {0xFF181A1F, 0xFF8AA8FF},
        {0xFFCFD2F5, 0xFFB9BDF0}, {0xFF000000, 0xFFB9BDF0}, {0xFFCFE5D6, 0xFFA9D3B8}, {0xFF000000, 0xFFA9D3B8},
        {0xFFF6D9C9, 0xFFF1C3AB}, {0xFF000000, 0xFFF1C3AB}, {0xFFCFE3F2, 0xFFF4E3A8}, {0xFF000000, 0xFFF4E3A8},
    };
    *a = S[t][0];
    *b = S[t][1];
}

const guint32 CHART_SERIES[8] = {0xFF3A5FC8, 0xFFE07A2F, 0xFF1B9E77, 0xFFB03A4F, 0xFF7B61C9, 0xFF2A9DB5, 0xFFC49A1A, 0xFF8A8F99};
