/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Temas do Finan+ (as mesmas cores do app Android e da versão web, com contraste ≥ 4,5:1): Claro, OLED e os
 * pastel Lavanda, Sálvia, Pêssego e Céu e manteiga, cada um em versão clara e OLED.
 * As cores ficam em palettes.h e o desenho em data/estilo.css; aqui cada $nome da folha vira a cor do tema.
 */
#include "theme.h"
#include <adwaita.h>
#include <string.h>
#include "palettes.h"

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

void theme_rgba(guint32 argb, GdkRGBA *out) {
    out->red = ((argb >> 16) & 255) / 255.0;
    out->green = ((argb >> 8) & 255) / 255.0;
    out->blue = (argb & 255) / 255.0;
    out->alpha = ((argb >> 24) & 255) / 255.0;
}

void theme_cairo(cairo_t *cr, guint32 argb) {
    cairo_set_source_rgba(cr, ((argb >> 16) & 255) / 255.0, ((argb >> 8) & 255) / 255.0, (argb & 255) / 255.0, ((argb >> 24) & 255) / 255.0);
}

guint32 theme_alpha(guint32 argb, double alpha) { return (argb & 0x00FFFFFF) | ((guint32)(CLAMP(alpha, 0, 1) * 255 + 0.5) << 24); }

guint32 theme_tone(const FinPalette *p, const char *tone) {
    if (!tone || !strcmp(tone, "blue")) return p->accent;
    if (!strcmp(tone, "green") || !strcmp(tone, "teal")) return p->green;
    if (!strcmp(tone, "red")) return p->red;
    if (!strcmp(tone, "purple")) return p->card;
    if (!strcmp(tone, "gray")) return p->muted;
    return p->goal; /* orange e yellow */
}

/* nomes que data/estilo.css pode usar */
#define TOKEN(n) {#n, G_STRUCT_OFFSET(FinPalette, n)}
static const struct { const char *name; gsize offset; } TOKENS[] = {
    TOKEN(bg), TOKEN(surface), TOKEN(surface2), TOKEN(solid), TOKEN(sheet), TOKEN(field), TOKEN(text), TOKEN(muted), TOKEN(soft),
    TOKEN(accent), TOKEN(accent_strong), TOKEN(on_accent), TOKEN(accent2), TOKEN(red), TOKEN(red_strong), TOKEN(green),
    TOKEN(green_strong), TOKEN(goal), TOKEN(goal_strong), TOKEN(card), TOKEN(card_strong), TOKEN(warn), TOKEN(ink), TOKEN(on_ink),
    TOKEN(inset), TOKEN(ring), TOKEN(track), TOKEN(line), TOKEN(w_blue), TOKEN(w_green), TOKEN(w_red), TOKEN(w_card),
    TOKEN(w_goal), TOKEN(w_gray), TOKEN(nav_on), TOKEN(nav_ink), TOKEN(side),
};
#undef TOKEN

/* troca cada $nome da folha pela cor do tema */
static char *expand(const char *sheet, const FinPalette *p) {
    GString *out = g_string_sized_new(strlen(sheet) * 2);
    for (const char *s = sheet; *s;) {
        if (*s != '$') { g_string_append_c(out, *s++); continue; }
        gsize n = 1;
        while (g_ascii_isalnum(s[n]) || s[n] == '_') n++;
        guint i = 0;
        while (i < G_N_ELEMENTS(TOKENS) && !(strlen(TOKENS[i].name) == n - 1 && !strncmp(TOKENS[i].name, s + 1, n - 1))) i++;
        if (i < G_N_ELEMENTS(TOKENS)) {
            g_autofree char *c = css(G_STRUCT_MEMBER(guint32, p, TOKENS[i].offset));
            g_string_append(out, c);
        } else {
            g_string_append_len(out, s, (gssize)n);
            if (n > 1 && g_ascii_isalpha(s[1]) && strncmp(s, "$nome", n)) g_warning("estilo.css: cor desconhecida %.*s", (int)n, s);
        }
        s += n;
    }
    return g_string_free(out, FALSE);
}

/* libadwaita 1.6 em diante pinta os componentes com variáveis CSS (--window-bg-color…), e não mais
 * com as cores nomeadas (@window_bg_color). Para o tema funcionar nas duas gerações, as mesmas
 * cores também são definidas como variáveis quando a biblioteca é nova. */
static const char VARS[] =
    ":root {\n"
    "  --window-bg-color: $bg; --window-fg-color: $text;\n"
    "  --view-bg-color: $solid; --view-fg-color: $text;\n"
    "  --headerbar-bg-color: $bg; --headerbar-fg-color: $text; --headerbar-backdrop-color: $bg;\n"
    "  --sidebar-bg-color: $surface; --sidebar-fg-color: $text; --sidebar-backdrop-color: $surface;\n"
    "  --secondary-sidebar-bg-color: $surface; --secondary-sidebar-fg-color: $text;\n"
    "  --card-bg-color: $surface; --card-fg-color: $text;\n"
    "  --dialog-bg-color: $sheet; --dialog-fg-color: $text;\n"
    "  --popover-bg-color: $solid; --popover-fg-color: $text;\n"
    "  --accent-bg-color: $accent; --accent-fg-color: $on_accent; --accent-color: $accent_strong;\n"
    "  --destructive-bg-color: $red; --destructive-fg-color: $on_accent; --destructive-color: $red;\n"
    "  --error-color: $red; --success-color: $green;\n"
    "}\n";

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
    g_autoptr(GBytes) file = g_resources_lookup_data("/com/finanplus/FinanPlus/estilo.css", 0, NULL);
    gsize n = 0;
    const char *data = file ? g_bytes_get_data(file, &n) : "";
    g_autofree char *text = g_strndup(data, n);
    gboolean vars = adw_get_major_version() > 1 || adw_get_minor_version() >= 6;
    g_autofree char *full = g_strconcat(text, vars ? VARS : "", NULL);
    g_autofree char *sheet = expand(full, current);
    gtk_css_provider_load_from_string(provider, sheet);
    if (g_getenv("FINAN_PLUS_DEBUG")) g_printerr("[Finan+] tema %d aplicado (escuro=%d, libadwaita %u.%u)\n", t, current->dark, adw_get_major_version(), adw_get_minor_version());
}
