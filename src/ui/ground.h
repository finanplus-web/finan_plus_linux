/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Fundo colorido do "Saldo gigante": duas manchas suaves nos cantos de cima e a cor do assunto descendo até o
 * fundo da tela. O GTK desenha degradês em faixas visíveis; aqui a imagem é calculada ponto a ponto, com um
 * ruído de menos de um nível de cor (dithering), e as faixas somem.
 */
#pragma once
#include <gtk/gtk.h>
#include "theme.h"

G_BEGIN_DECLS

/* FULL: a caixa inteira (diálogos, bloqueio). SIDE e MAIN: a barra lateral e o conteúdo da janela, que desenham
 * pedaços da mesma imagem, da largura da janela, para o fundo passar de um para o outro sem emenda. */
typedef enum { GROUND_FULL, GROUND_SHEET, GROUND_SIDE, GROUND_MAIN } GroundRole;

GtkWidget *fin_ground_new(GtkWidget *child, GroundRole role, Ground ground);
void fin_ground_set(GtkWidget *ground, Ground g);

/* o mesmo desenho num contexto Cairo (exportações e miniaturas dos temas): [w] de largura, [reach] de altura */
void ground_paint(cairo_t *cr, const FinPalette *p, Ground g, double x, double y, double w, double h, double reach, guint32 base);

G_END_DECLS
