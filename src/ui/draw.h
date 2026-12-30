/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * O que as exportações têm em comum (relatório, comprovante e imagem): cores do tema Claro, fundo colorido
 * no topo, número gigante, blocos claros e painéis (docs/design/SALDO-GIGANTE.md).
 *
 * As cores são sempre as do Claro, de propósito: o arquivo sai igual em qualquer tema, pronto para tela e papel.
 * Medidas em px de 1/96 de polegada: a folha A4 tem 794 × 1123.
 */
#pragma once
#include "theme.h"
#include <cairo.h>
#include <pango/pangocairo.h>

G_BEGIN_DECLS

typedef enum { AL_LEFT, AL_RIGHT, AL_CENTER } Align;

/* [draw] FALSE = só mede (contar páginas, calcular a altura da imagem) */
typedef struct {
    cairo_t *cr;
    PangoLayout *lay;
    const FinPalette *pal;
    gboolean draw;
} Ink;

void ink_init(Ink *k, cairo_t *cr, gboolean draw);
void ink_clear(Ink *k);

double ink_width(Ink *k, const char *t, double z, int weight);
/* Uma linha com o topo em [top]; com [max] > 0, corta com "…". Devolve a altura da linha. */
double ink_text(Ink *k, const char *t, double x, double top, double z, int weight, guint32 color, Align al, double max);
/* Valor: nunca é cortado. Se não couber em [max], a letra diminui na mesma linha de base. */
double ink_value(Ink *k, const char *t, double x, double top, double z, double max, guint32 color, int weight, Align al);
/* tamanho em que [t] cabe em [max] */
double ink_fit(Ink *k, const char *t, double max, double z, int weight);
/* quebra em linhas; a última de [max_lines] (0 = sem limite) leva o que sobrar */
GPtrArray *ink_wrap(Ink *k, const char *t, double max, double z, int weight, int max_lines);
void ink_rect(Ink *k, double x, double top, double w, double h, double r, guint32 color);
void ink_line(Ink *k, double x0, double x1, double y, double w);
void ink_bar(Ink *k, double x, double top, double w, double h, double f, guint32 color, guint32 track);
void ink_ring(Ink *k, double cx, double cy, double size, double stroke, double f, guint32 color, guint32 track);
/* ícone em traçado (não borra no PDF); círculo com o ícone; círculo com a inicial */
void ink_icon(Ink *k, const char *name, double cx, double cy, double size, guint32 color);
void ink_dot(Ink *k, const char *name, double x, double top, double size, guint32 color, guint32 wash);
void ink_initial(Ink *k, const char *name, double cx, double cy, double size, guint32 color, guint32 wash);
void ink_logo(Ink *k, double x, double top, double size);
/* etiqueta em pílula com a borda direita em [right]; devolve a largura */
double ink_chip(Ink *k, const char *t, double right, double cy, double z, guint32 color, guint32 wash);
/* fundo do topo: as três cores do assunto, descendo até [end] */
void ink_backdrop(Ink *k, double w, double h, Ground g, guint32 end);

/* apoio escrito sobre o fundo colorido, trilho sobre ele, bloco claro e painel das folhas brancas */
#define INK_SOFT 0xFF434C66
#define INK_TRACK_ON 0x1F182238
#define INK_INSET 0xA8FFFFFF
#define INK_PANEL 0xFFF4F6FC
#define INK_WHITE 0xFFFFFFFF
guint32 ink_wash(const FinPalette *p, const char *tone);

/* ---- folhas A4 com cabeçalho curto, rodapé e quebra de painéis */
#define PEN_PT 0.75
#define PEN_W (595.0 / PEN_PT)
#define PEN_H (842.0 / PEN_PT)
#define PEN_M 48.0
#define PEN_CW (PEN_W - 2 * PEN_M)

typedef struct {
    Ink ink;
    int pages, total;
    double y, top;
    const char *footer, *title, *right;
} Pen;

/* desenha [layout] no PDF [path] (roda duas vezes: a primeira conta as páginas) */
gboolean pen_write(const char *path, const char *footer, const char *title, const char *right, void (*layout)(Pen *, gpointer), gpointer data, GError **error);
void pen_new_page(Pen *p);
void pen_need(Pen *p, double h);
void pen_section(Pen *p, const char *title, const char *sub, double keep);
void pen_note(Pen *p, const char *t);
void pen_brand(Pen *p, const char *right);
/* bloco claro sobre o fundo: rótulo, valor e apoio */
void pen_inset(Pen *p, double x, double w, double h, const char *label, const char *value, const char *sub, double z, const char *icon, guint32 color);

/* linha [i] de um painel, entre [x0] e [x1], com o topo em [y] */
typedef void (*PenRow)(Pen *p, int i, double x0, double x1, double y, gpointer data);
/* Painel com um fio entre as linhas. O que não couber continua na página seguinte, repetindo [head]
 * (que recebe o número da parte, a partir de 0). */
void pen_panel(Pen *p, int n, double row_h, double side, PenRow row, double head_h, PenRow head, gpointer data);
/* blocos em duas colunas, sem partir nenhum entre páginas ([x1] = direita do bloco) */
void pen_pairs(Pen *p, int n, double h, PenRow block, gpointer data);

G_END_DECLS
