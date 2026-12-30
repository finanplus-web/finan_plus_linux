/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <gtk/gtk.h>
#include "core/model.h"

G_BEGIN_DECLS

/* fundo colorido de cada assunto (tela ou diálogo) */
typedef enum { GROUND_BASE, GROUND_BLUE, GROUND_GREEN, GROUND_RED, GROUND_CARD, GROUND_GOAL, GROUND_GRAY, GROUND_COUNT } Ground;

/* As cores de um tema, em ARGB (0xAARRGGBB). Os nomes são os do Finan+ web e do Android (docs/design/SALDO-GIGANTE.md):
 * w_*: fundos suaves dos blocos e das bolinhas; *_strong: o mesmo tom para texto sobre fundo colorido;
 * ink: botão que resolve ("Já paguei"); inset: bloco translúcido sobre o fundo; ground: as três cores do fundo. */
typedef struct {
    gboolean dark;
    guint32 bg, surface, surface2, solid, sheet, field, text, muted, soft;
    guint32 accent, accent_strong, on_accent, accent2, red, red_strong, green, green_strong, goal, goal_strong, card, card_strong, warn;
    guint32 ink, on_ink, inset, ring, track, line;
    guint32 w_blue, w_green, w_red, w_card, w_goal, w_gray, nav_on, nav_ink, side;
    struct { guint32 a, b, m; } ground[GROUND_COUNT];
    guint32 cat[10], cat_others; /* barras e roscas por categoria */
} FinPalette;

void theme_apply(ThemeId t);
const FinPalette *theme_palette(void);
const FinPalette *theme_palette_for(ThemeId t, gboolean system_dark);
void theme_rgba(guint32 argb, GdkRGBA *out);
void theme_cairo(cairo_t *cr, guint32 argb);
/* cor cheia e fundo suave de um tom ("blue", "green", "red", "purple", "orange", "yellow", "teal" ou "gray") */
guint32 theme_tone(const FinPalette *p, const char *tone);
/* [a] com [alpha] de 0 a 1 */
guint32 theme_alpha(guint32 argb, double alpha);

G_END_DECLS
