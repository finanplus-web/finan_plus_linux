/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Peças de interface reutilizadas por todas as telas: cartões, rótulos, valores em reais,
 * barras, ícones, botões, diálogos e campos de formulário.
 */
#pragma once
#include <adwaita.h>
#include "core/model.h"
#include "categories.h"

G_BEGIN_DECLS

typedef void (*FinFn)(gpointer data);
typedef void (*FinTextFn)(const char *text, gpointer data);

/* ---- layout ---- */
GtkWidget *w_box(GtkOrientation o, int spacing);
/* duração das animações: troca de tela e abrir ou fechar um bloco (os padrões do GTK são 200 e 250) */
#define W_FADE_MS 80
#define W_SLIDE_MS 120

#define w_vbox(s) w_box(GTK_ORIENTATION_VERTICAL, (s))
#define w_hbox(s) w_box(GTK_ORIENTATION_HORIZONTAL, (s))
void w_clear(GtkWidget *box);
void w_add(GtkWidget *box, GtkWidget *child);
void w_classes(GtkWidget *w, const char *classes); /* "a b c" */
GtkWidget *w_card(const char *extra_classes);
GtkWidget *w_spacer(void); /* expande na horizontal */
GtkWidget *w_sep(void);    /* linha fina entre itens de uma lista */
/* cabeçalho de cartão: título à esquerda e uma ação (link, botão) ou nada à direita */
GtkWidget *w_card_head(const char *title, GtkWidget *action);

/* caixa que põe os filhos lado a lado, cada um na sua largura, e quebra a linha quando falta espaço */
GtkWidget *w_wrap(int spacing);

/* ---- texto ---- */
GtkWidget *w_label(const char *text, const char *classes);
GtkWidget *w_label_wrap(const char *text, const char *classes);
GtkWidget *w_eyebrow(const char *text);
GtkWidget *w_title(const char *text);
GtkWidget *w_section_head(const char *eyebrow, const char *title);
/* valor em reais (respeita "Ocultar valores") */
GtkWidget *w_money(Cents c, const char *classes);
GtkWidget *w_badge(const char *text, const char *variant);
/* O número gigante da tela (um só por tela): rótulo em cima, valor e, embaixo, um complemento (ou NULL).
 * [px] é o tamanho com a letra normal; ele acompanha a letra do sistema e encolhe quando falta largura. */
GtkWidget *w_giant(const char *label, const char *value, const char *sub, double px, gboolean center);
/* "Previsto em 31/12: R$ 10,00", com o valor em destaque */
GtkWidget *w_sub_value(const char *text, const char *value);
/* bloco translúcido sobre o fundo: ícone, rótulo, valor e um complemento (ou NULL) */
GtkWidget *w_stat(const char *icon, const char *tone, const char *label, const char *value, const char *sub);
/* um filho que diminui para caber na largura (valores grandes) */
GtkWidget *w_fit(GtkWidget *child, float xalign);
/* título da página (32 px), com um complemento embaixo (ou NULL) e uma ação à direita (ou NULL) */
GtkWidget *w_page_head(const char *title, const char *sub, GtkWidget *action);

/* ---- gráficos simples ---- */
GtkWidget *w_level(double fraction, const char *variant);
/* barra na cor da categoria [index] de uma lista (theme_palette()->cat) */
GtkWidget *w_bar(double fraction, guint32 argb);
/* anel de progresso com um ícone no meio; vazio com "Ocultar valores" */
GtkWidget *w_ring(double fraction, const char *icon, const char *tone, int px);
/* Bloco de cor que abre algo: anel (ou só o ícone, com [fraction] < 0), porcentagem, rótulo, valor e complemento. */
GtkWidget *w_tile(const char *icon, const char *tone, double fraction, const char *label, const char *value, const char *sub,
                  const char *tooltip, FinFn fn, gpointer data, GDestroyNotify destroy);

/* ---- ícones (Phosphor Icons, nome sem "fin-"/"-symbolic") ---- */
GtkWidget *w_icon(const char *name, int px);
GtkWidget *w_icon_label(const char *icon, const char *text, const char *classes);
/* o mesmo ícone no peso Fill (bolinhas, anéis e aba ativa); sem desenho cheio, usa o normal */
GtkWidget *w_icon_fill(const char *name, int px);
/* ícone cheio dentro de uma bolinha, com fundo suave da cor [color]
 * ("blue", "green", "orange", "red", "purple", "yellow", "teal" ou "gray") */
GtkWidget *w_icon_tile(const char *icon, const char *color, gboolean big);
char *icon_name(const char *name); /* "home" → "fin-home-symbolic" */
GtkWidget *w_category_glyph(const char *category);

/* ---- botões ---- */
GtkWidget *w_button(const char *label, const char *icon, const char *classes, FinFn fn, gpointer data, GDestroyNotify destroy);
/* igual a w_button, com outro papel para leitores de tela (ex.: GTK_ACCESSIBLE_ROLE_CHECKBOX) */
GtkWidget *w_button_role(GtkAccessibleRole role, const char *label, const char *icon, const char *classes, FinFn fn, gpointer data,
                         GDestroyNotify destroy);
/* o nome acessível acompanha a dica (tooltip): para botões só com ícone */
void w_a11y_name_from_tooltip(GtkWidget *w);
GtkWidget *w_pill(const char *label, FinFn fn, gpointer data, GDestroyNotify destroy);
/* link "Texto ›" (sem fundo), para "Abrir assistente", "Ver no calendário"… */
GtkWidget *w_more_link(const char *label, FinFn fn, gpointer data, GDestroyNotify destroy);
/* botão "Por quê?" que mostra a explicação logo abaixo */
GtkWidget *w_why(const char *why);
/* só o link "Por quê?"; a explicação sai em [text], para ficar embaixo de uma linha de links */
GtkWidget *w_why_link(const char *why, GtkWidget **text);
/* Cartão que abre e fecha com o botão + / − (o estado fica guardado por [key] durante a sessão). */
GtkWidget *w_collapsible(const char *key, const char *title, const char *summary, GtkWidget **content);

/* ---- diálogos ---- */
void dlg_notice(const char *title, const char *msg);
void dlg_confirm(const char *title, const char *msg, const char *ok, gboolean danger, FinFn on_ok, gpointer data, GDestroyNotify destroy);
/* três saídas: Cancelar / [alt] / [ok] */
void dlg_choice(const char *title, const char *msg, const char *alt, const char *ok, gboolean danger,
                FinFn on_alt, FinFn on_ok, gpointer data, GDestroyNotify destroy);
void dlg_input(const char *title, const char *msg, const char *placeholder, const char *initial, gboolean password,
               FinTextFn on_text, gpointer data, GDestroyNotify destroy);

/* ---- formulários (linhas do libadwaita) ---- */
GtkWidget *row_entry(const char *title, const char *text, int max_chars);
const char *row_text(GtkWidget *row);
GtkWidget *row_combo(const char *title, const char *const *labels, int n, int selected);
int row_combo_get(GtkWidget *row);
GtkWidget *row_switch(const char *title, const char *subtitle, gboolean active);
gboolean row_switch_get(GtkWidget *row);
/* data no formato DD/MM/AAAA, com calendário */
GtkWidget *row_date(const char *title, Day d, gboolean allow_clear);
/* devolve FALSE se o texto não é uma data válida; vazio = DAY_NONE (válido) */
gboolean row_date_get(GtkWidget *row, Day *out);
void row_date_set(GtkWidget *row, Day d);

/* entrada de data solta (De/Até), com calendário */
GtkWidget *date_field(const char *placeholder, Day d, FinFn changed, gpointer data);
gboolean date_field_get(GtkWidget *field, Day *out);
void date_field_set(GtkWidget *field, Day d);

/* ---- largura disponível: chama [cb] quando muda a faixa (estreita/média/larga) ---- */
GtkWidget *fin_width_bin_new(GtkWidget *child, void (*cb)(int width));

G_END_DECLS
