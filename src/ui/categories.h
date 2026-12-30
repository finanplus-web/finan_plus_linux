/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Ícone e cor de cada categoria (as mesmas regras do Android e do web), sem depender da janela:
 * as telas e o relatório em PDF usam a mesma tabela.
 */
#pragma once
#include "theme.h"

G_BEGIN_DECLS

/* cor da bolinha de uma categoria (a mesma em todas as telas) */
const char *category_color(const char *category);
/* ícone de categoria (NULL se não houver: mostra a inicial) */
const char *category_icon(const char *category);
/* cor da barra de cada categoria de uma lista, sem repetir: [out] recebe [n] cores (ARGB) */
void category_bar_colors(const FinPalette *p, const char *const *names, int n, guint32 *out);

G_END_DECLS
