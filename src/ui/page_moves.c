/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Lançamentos: chave Lista | Calendário no alto.
 * Lista: ‹ mês › com "Período e filtros", busca, filtros de um toque (Todos, Receitas, Despesas, Pendentes), os
 * lançamentos num painel, agrupados por dia, e o resultado do período como número gigante.
 * Janelas largas: filtros numa barra no alto e, à direita, o resultado, os pendentes (com "Pagar"/"Receber") e a
 * área para soltar uma fatura em PDF. Médias: filtros e resultado à esquerda. Estreitas: mês e resultado acima da
 * lista, com a busca recolhida.
 * Calendário: page_calendar.c.
 */
#include "pages.h"
#include "core/features.h"
#include "ground.h"
#include "widgets.h"
#include "core/goals.h"
#include "core/finance.h"
#include "core/period.h"
#include <string.h>

#define PAGE_SIZE 300

static struct {
    GtkWidget *root, *stack, *view_list, *view_cal, *view_sw;
    GtkWidget *body, *left, *panel, *panel_rev, *panel_toggle, *panel_sw, *list_sw;
    /* janelas largas: barra de filtros no alto e coluna à direita */
    GtkWidget *listpage, *filterbar, *side, *side_sw, *pend, *pbar, *chips, *csv, *lbox;
    int mode; /* 0 = ainda não montado; senão, Layout + 1 (as duas larguras maiores contam como uma) */
    GtkWidget *period_label, *tune, *search;
    GtkWidget *chip_all, *chip_inc, *chip_exp, *chip_pend;
    GtkWidget *totals; /* recalculado */
    GtkWidget *list, *more, *empty;
    gboolean syncing;
    guint shown;
    GPtrArray *items; /* Tx* filtrados (do estado e previstos) */
    GPtrArray *projected; /* recorrências previstas do período (donas dos Tx* previstos em items) */
    /* "Período e filtros" aberto (NULL se fechado) */
    AdwDialog *dlg;
    GtkWidget *dlg_from, *dlg_to, *dlg_paid;
} M;

/* "Depois das despesas, sobraram R$ X." e variantes (Lançamentos e Resumo), g_free */
char *result_text(Flow f) {
    if (f.income == f.expense) return g_strdup("Neste período, você gastou o mesmo valor que recebeu.");
    char b[32];
    if (f.expense > f.income) return g_strdup_printf("Você gastou %s a mais do que recebeu.", money_format(f.expense - f.income, b));
    return g_strdup_printf("Depois das despesas, sobraram %s.", money_format(f.income - f.expense, b));
}

/* ---------------------------------------------------------------- linha de lançamento */

const char *tx_status(const Tx *t, gboolean *late) {
    if (late) *late = FALSE;
    /* situação por escrito (1.6.0, como no Android) */
    if (tx_is_projected(t)) return "Prevista · recorrência";
    if (tx_is_payment(t)) return "Pag. fatura";
    if (tx_is_transfer(t)) return "Transferência";
    if (tx_is_goal(t)) return t->kind == KIND_EXPENSE ? "Guardado na meta" : "Retirado da meta";
    if (tx_is_refund(t)) return "Estorno no cartão";
    if (tx_is_card(t)) return "No cartão";
    if (t->paid) return t->kind == KIND_INCOME ? "Recebida" : "Paga";
    if (t->date < APP->today) { if (late) *late = TRUE; return t->kind == KIND_INCOME ? "Recebimento atrasado" : "Atrasada · a pagar"; }
    return t->kind == KIND_INCOME ? "A receber" : "A pagar";
}

/* Desfazer: a mesma operação de novo volta ao que era (a data prevista é restaurada) */
static void undo_toggle(AdwToast *toast, gpointer u) {
    (void)u;
    const char *id = g_object_get_data(G_OBJECT(toast), "id");
    if (!id || !app_tx(APP->state, id)) return;
    ops_toggle_paid(APP->state, id, APP->today);
    app_commit();
}

static void do_toggle(gpointer id) {
    Tx *t = app_tx(APP->state, id);
    if (!t) return;
    ops_toggle_paid(APP->state, id, APP->today);
    gboolean paid = t->paid, inc = t->kind == KIND_INCOME;
    app_commit();
    AdwToast *toast = adw_toast_new(paid ? (inc ? "Movimentação marcada como recebido." : "Movimentação marcada como pago.")
                                         : "Movimentação voltou para pendente.");
    adw_toast_set_timeout(toast, 6);
    adw_toast_set_button_label(toast, "Desfazer");
    g_object_set_data_full(G_OBJECT(toast), "id", g_strdup(id), g_free);
    g_signal_connect(toast, "button-clicked", G_CALLBACK(undo_toggle), NULL);
    adw_toast_overlay_add_toast(APP->toasts, toast);
}

/* confirmar pede confirmação e oferece Desfazer logo depois */
void tx_toggle_paid(gpointer id) {
    Tx *t = app_tx(APP->state, id);
    if (!t || !ops_can_toggle_paid(t)) return;
    const char *action = t->kind == KIND_INCOME ? "recebido" : "pago";
    g_autofree char *msg = t->paid ? g_strdup_printf("Marcar “%s” como pendente novamente?", t->desc)
                                   : g_strdup_printf("Marcar “%s” como %s?", t->desc, action);
    dlg_confirm(t->paid ? "Desfazer confirmação?" : t->kind == KIND_INCOME ? "Confirmar recebimento?" : "Confirmar pagamento?",
                msg, t->paid ? "Marcar pendente" : "Confirmar", t->paid, do_toggle, g_strdup(id), g_free);
}

/* Linha de lançamento. [with_date]: FALSE quando o dia já aparece no título do grupo (lista por dia e calendário). */
static GtkWidget *tx_row_build(const Tx *t, gboolean with_date, gboolean wide) {
    const AppState *s = APP->state;
    gboolean late;
    const char *status = tx_status(t, &late);
    g_autofree char *where = NULL;
    if (tx_is_card(t)) { Card *c = app_card(s, t->card_id); where = g_strdup_printf("Cartão %s", c ? c->name : ""); }
    else { Account *a = app_account(s, t->account_id); where = g_strdup(a ? a->name : "Conta"); }

    GtkWidget *row = w_hbox(12);
    gtk_widget_add_css_class(row, "fin-row");
    w_add(row, w_category_glyph(t->category));
    GtkWidget *texts = w_vbox(0);
    gtk_widget_set_hexpand(texts, TRUE);
    gtk_widget_set_valign(texts, GTK_ALIGN_CENTER);
    w_add(texts, w_label(t->desc, "fin-item"));
    char sd[11];
    /* lançamento realizado em outro dia: mostra também a data prevista original */
    g_autofree char *l2 = t->paid && t->scheduled_date != DAY_NONE ? g_strdup_printf("%s · %s · previsto %s", t->category, where, day_br(t->scheduled_date, sd))
                                                                   : g_strdup_printf("%s · %s", t->category, where);
    w_add(texts, w_label(l2, "fin-muted caption"));
    char d[11];
    if (!wide) {
        /* data e situação numa linha própria: nunca são cortadas, mesmo com nomes longos */
        g_autofree char *l3 = with_date ? g_strdup_printf("%s · %s", day_br(t->date, d), status) : g_strdup(status);
        w_add(texts, w_label(l3, late ? "fin-late caption" : "fin-muted caption"));
    }
    w_add(row, texts);
    if (wide) {
        if (with_date) {
            GtkWidget *dl = w_label(day_br(t->date, d), "fin-muted");
            gtk_widget_set_size_request(dl, 96, -1);
            w_add(row, dl);
        }
        GtkWidget *sl = w_label(status, late ? "fin-late caption" : "fin-muted caption");
        gtk_widget_set_size_request(sl, 130, -1);
        w_add(row, sl);
    }
    /* estorno: valor negativo numa despesa do cartão, mostrado como crédito (+) */
    g_autofree char *v = app_money(tx_is_refund(t) ? -t->value : t->value);
    g_autofree char *vs = g_strdup_printf("%s %s", t->kind == KIND_EXPENSE && !tx_is_refund(t) ? "−" : "+", v);
    GtkWidget *vl = w_label(vs, !tx_is_flow(t) ? "fin-money fin-muted" : t->kind == KIND_EXPENSE && !tx_is_refund(t) ? "fin-money" : "fin-money fin-green");
    gtk_label_set_xalign(GTK_LABEL(vl), 1);
    gtk_widget_set_size_request(vl, wide ? 140 : -1, -1);
    gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_NONE);
    w_add(row, vl);
    if (tx_is_projected(t)) {
        /* recorrência prevista (mês que ainda não chegou): não existe nos dados; abrir leva à recorrência */
        GtkWidget *ic = w_icon("repeat", 20);
        gtk_widget_add_css_class(ic, "fin-muted");
        gtk_widget_set_size_request(ic, 30, -1);
        gtk_widget_set_tooltip_text(ic, "Previsto: o lançamento é criado quando o mês chegar");
        w_add(row, ic);
        g_object_set_data_full(G_OBJECT(row), "rec", g_strdup(t->recurring_id), g_free);
    } else if (!ops_can_toggle_paid(t)) {
        /* compra no cartão ou pagamento de fatura: não alterna pago/pendente */
        GtkWidget *ic = w_icon(tx_is_card(t) ? "credit-card" : "check", 20);
        gtk_widget_add_css_class(ic, tx_is_card(t) ? "fin-purple" : "fin-muted");
        gtk_widget_set_size_request(ic, 30, -1);
        gtk_widget_set_tooltip_text(ic, tx_is_card(t) ? "Compra no cartão: entra na fatura" : "Pagamento de fatura");
        w_add(row, ic);
    } else {
        /* caixa de seleção para leitores de tela: "Paga: Aluguel, desmarcada" (o círculo sozinho não dizia o estado) */
        GtkWidget *chk = w_button_role(GTK_ACCESSIBLE_ROLE_CHECKBOX, NULL, t->paid ? "check" : NULL, t->paid ? "fin-check on" : "fin-check",
                                       tx_toggle_paid, g_strdup(t->id), g_free);
        if (!t->paid) gtk_button_set_label(GTK_BUTTON(chk), "");
        gtk_widget_set_valign(chk, GTK_ALIGN_CENTER);
        g_autofree char *tip = g_strdup_printf("%s: %s", t->kind == KIND_INCOME ? "Recebida" : "Paga", t->desc);
        gtk_widget_set_tooltip_text(chk, t->paid ? (t->kind == KIND_INCOME ? "Desfazer confirmação: recebido" : "Desfazer confirmação: pago")
                                                 : (t->kind == KIND_INCOME ? "Marcar como recebido" : "Marcar como pago"));
        gtk_accessible_update_property(GTK_ACCESSIBLE(chk), GTK_ACCESSIBLE_PROPERTY_LABEL, tip, -1);
        gtk_accessible_update_state(GTK_ACCESSIBLE(chk), GTK_ACCESSIBLE_STATE_CHECKED,
                                    t->paid ? GTK_ACCESSIBLE_TRISTATE_TRUE : GTK_ACCESSIBLE_TRISTATE_FALSE, -1);
        w_add(row, chk);
    }
    g_object_set_data_full(G_OBJECT(row), "id", g_strdup(t->id), g_free);
    return row;
}

GtkWidget *tx_row_full(const Tx *t, gboolean with_date) { return tx_row_build(t, with_date, APP->layout >= LAYOUT_WIDE); }
GtkWidget *tx_row_compact(const Tx *t) { return tx_row_build(t, FALSE, FALSE); }
GtkWidget *tx_row_new(const Tx *t) { return tx_row_full(t, TRUE); }

/* abre o que a linha representa: o lançamento ou, se for previsto, a recorrência */
void tx_row_activate(GtkWidget *row) {
    const char *rec = g_object_get_data(G_OBJECT(row), "rec");
    if (rec) { editor_recurring(rec); return; }
    const char *id = g_object_get_data(G_OBJECT(row), "id");
    Tx *t = id ? app_tx(APP->state, id) : NULL;
    if (t) editor_tx(t->kind, t->id);
}

/* ---------------------------------------------------------------- filtros */

static gboolean match(const Tx *t, const char *q) {
    const Filters *f = &APP->filters;
    if (f->from != DAY_NONE && t->date < f->from) return FALSE;
    if (f->to != DAY_NONE && t->date > f->to) return FALSE;
    if (f->paid >= 0 && (t->paid ? 1 : 0) != f->paid) return FALSE;
    if (f->kind >= 0 && (int)t->kind != f->kind) return FALSE;
    if (*q) {
        /* busca sem diferenciar acento: "cafe" encontra "Café" */
        g_autofree char *dc = g_strdup_printf("%s %s", t->desc, t->category);
        g_autofree char *fd = text_fold(dc);
        if (!strstr(fd, q)) return FALSE;
    }
    return TRUE;
}

static gint cmp_desc_date(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    if (x->date != y->date) return (y->date > x->date) - (y->date < x->date);
    return strcmp(y->id, x->id);
}

static void rebuild_list(gboolean keep_scroll);

/* tudo que muda o período ou os filtros passa por aqui (Relatórios usam o mesmo período) */
static void filters_changed(void) {
    if (M.syncing) return;
    rebuild_list(FALSE);
    app_refresh_page(PAGE_REPORTS);
}

/* período livre ou "Realizados" ligado: o botão "Período e filtros" fica destacado */
static gboolean filters_custom(void) {
    const Filters *f = &APP->filters;
    return !period_full_month(f->from, f->to, NULL) || f->paid == 1;
}

static void sync_controls(void) {
    const Filters *f = &APP->filters;
    M.syncing = TRUE;
    g_autofree char *label = period_label(f->from, f->to);
    gtk_label_set_text(GTK_LABEL(M.period_label), label);
    if (filters_custom()) gtk_widget_add_css_class(M.tune, "on");
    else gtk_widget_remove_css_class(M.tune, "on");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.chip_all), f->kind < 0 && f->paid < 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.chip_inc), f->kind == KIND_INCOME);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.chip_exp), f->kind == KIND_EXPENSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.chip_pend), f->paid == 0);
    if (strcmp(gtk_editable_get_text(GTK_EDITABLE(M.search)), f->query) != 0) gtk_editable_set_text(GTK_EDITABLE(M.search), f->query);
    if (M.dlg) {
        Day cur;
        if (!date_field_get(M.dlg_from, &cur) || cur != f->from) date_field_set(M.dlg_from, f->from);
        if (!date_field_get(M.dlg_to, &cur) || cur != f->to) date_field_set(M.dlg_to, f->to);
        adw_combo_row_set_selected(ADW_COMBO_ROW(M.dlg_paid), f->paid == 1 ? 1 : f->paid == 0 ? 2 : 0);
    }
    M.syncing = FALSE;
}

static void shift(gpointer delta) {
    Filters *f = &APP->filters;
    period_shift(f->from, f->to, GPOINTER_TO_INT(delta), APP->today, &f->from, &f->to);
    sync_controls();
    filters_changed();
}

/* Todos / Receitas / Despesas / Pendentes: Receitas e Despesas combinam com Pendentes */
static void on_chip(GtkToggleButton *b, gpointer which) {
    if (M.syncing) return;
    Filters *f = &APP->filters;
    int w = GPOINTER_TO_INT(which);
    if (w == 0) { f->kind = -1; f->paid = -1; }
    else if (w == 3) f->paid = f->paid == 0 ? -1 : 0;
    else {
        int k = w == 1 ? KIND_INCOME : KIND_EXPENSE;
        f->kind = f->kind == k ? -1 : k;
    }
    (void)b;
    sync_controls();
    filters_changed();
}

static void on_search(GtkSearchEntry *e, gpointer u) {
    (void)u;
    if (M.syncing) return;
    g_free(APP->filters.query);
    APP->filters.query = g_strdup(gtk_editable_get_text(GTK_EDITABLE(e)));
    filters_changed();
}

/* ---------------------------------------------------------------- folha "Período e filtros" */

static void preset(gpointer key) {
    Filters *f = &APP->filters;
    const char *k = key;
    if (!strcmp(k, "mes")) filters_this_month(f);
    else if (!strcmp(k, "30")) { f->to = APP->today; f->from = APP->today - 29; }
    else {
        Day a = DAY_NONE, b = DAY_NONE;
        for (guint i = 0; i < APP->state->txs->len; i++) {
            Day d = ((Tx *)APP->state->txs->pdata[i])->date;
            if (a == DAY_NONE || d < a) a = d;
            if (b == DAY_NONE || d > b) b = d;
        }
        f->from = a;
        f->to = b;
    }
    sync_controls();
    filters_changed();
}

static void dlg_dates_changed(gpointer u) {
    (void)u;
    if (M.syncing || !M.dlg) return;
    Day d;
    if (date_field_get(M.dlg_from, &d)) APP->filters.from = d;
    if (date_field_get(M.dlg_to, &d)) APP->filters.to = d;
    sync_controls();
    filters_changed();
}

static void dlg_paid_changed(GObject *o, GParamSpec *p, gpointer u) {
    (void)o; (void)p; (void)u;
    if (M.syncing || !M.dlg) return;
    guint sel = adw_combo_row_get_selected(ADW_COMBO_ROW(M.dlg_paid));
    APP->filters.paid = sel == 1 ? 1 : sel == 2 ? 0 : -1;
    sync_controls();
    filters_changed();
}

static void dlg_closed(AdwDialog *d, gpointer u) {
    (void)d; (void)u;
    M.dlg = NULL;
    M.dlg_from = M.dlg_to = M.dlg_paid = NULL;
}

static void open_filters(gpointer u) {
    (void)u;
    if (M.dlg) return;
    AdwDialog *d = M.dlg = adw_dialog_new();
    adw_dialog_set_title(d, "Período e filtros");
    adw_dialog_set_content_width(d, 460);
    GtkWidget *tv = adw_toolbar_view_new();
    GtkWidget *hb = adw_header_bar_new();
    adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(hb), FALSE);
    GtkWidget *done = gtk_button_new_with_label("Pronto");
    gtk_widget_add_css_class(done, "suggested-action");
    g_signal_connect_swapped(done, "clicked", G_CALLBACK(adw_dialog_close), d);
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb), done);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), hb);
    GtkWidget *c = w_vbox(14);
    gtk_widget_set_margin_start(c, 18);
    gtk_widget_set_margin_end(c, 18);
    gtk_widget_set_margin_top(c, 8);
    gtk_widget_set_margin_bottom(c, 18);
    w_add(c, w_label_wrap("O período também vale para o Resumo. As mudanças valem na hora.", "fin-muted"));
    GtkWidget *dates = w_hbox(10);
    gtk_box_set_homogeneous(GTK_BOX(dates), TRUE);
    M.dlg_from = date_field("De", APP->filters.from, dlg_dates_changed, NULL);
    M.dlg_to = date_field("Até", APP->filters.to, dlg_dates_changed, NULL);
    GtkWidget *a = w_vbox(4), *b = w_vbox(4);
    gtk_widget_add_css_class(c, "fin-over");
    w_add(a, w_label("De", "fin-muted caption"));
    w_add(a, M.dlg_from);
    w_add(b, w_label("Até", "fin-muted caption"));
    w_add(b, M.dlg_to);
    w_add(dates, a);
    w_add(dates, b);
    w_add(c, dates);
    GtkWidget *pills = w_hbox(6);
    gtk_box_set_homogeneous(GTK_BOX(pills), TRUE);
    w_add(pills, w_pill("Este mês", preset, "mes", NULL));
    w_add(pills, w_pill("30 dias", preset, "30", NULL));
    w_add(pills, w_pill("Tudo", preset, "tudo", NULL));
    w_add(c, pills);
    GtkWidget *g = adw_preferences_group_new();
    static const char *const st[] = {"Todos", "Realizados", "Pendentes"};
    M.dlg_paid = row_combo("Situação", st, 3, APP->filters.paid == 1 ? 1 : APP->filters.paid == 0 ? 2 : 0);
    g_signal_connect(M.dlg_paid, "notify::selected", G_CALLBACK(dlg_paid_changed), NULL);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g), M.dlg_paid);
    w_add(c, g);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), c);
    adw_dialog_set_child(d, fin_ground_new(tv, GROUND_SHEET, GROUND_BLUE));
    g_signal_connect(d, "closed", G_CALLBACK(dlg_closed), NULL);
    adw_dialog_present(d, GTK_WIDGET(APP->window));
}

/* ---------------------------------------------------------------- resumo do período */

/* Saldo acumulado entre os meses (Android 1.18): o que vem dos meses anteriores e o saldo no fim do período */
GtkWidget *accumulated_card(void) {
    if (!APP->prefs->accumulate_balance) return NULL;
    Accumulated a;
    accumulated_balance(APP->state, APP->filters.from, APP->filters.to, APP->today, &a);
    GtkWidget *card = w_card(NULL);
    gtk_accessible_update_property(GTK_ACCESSIBLE(card), GTK_ACCESSIBLE_PROPERTY_LABEL, "Saldo acumulado", -1);
    w_add(card, w_label(a.closing_forecast ? "Saldo acumulado previsto" : "Saldo acumulado", "fin-muted caption"));
    GtkWidget *m = w_money(a.closing, a.closing < 0 ? "fin-value fin-red" : "fin-value");
    gtk_label_set_xalign(GTK_LABEL(m), 0);
    w_add(card, m);
    GtkWidget *row = w_hbox(8);
    gtk_widget_set_margin_top(row, 4);
    GtkWidget *l = w_label(a.carried_forecast ? "Previsto vindo dos meses anteriores" : "Vindo dos meses anteriores", "fin-muted caption");
    gtk_widget_set_hexpand(l, TRUE);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    w_add(row, l);
    w_add(row, w_money(a.carried, a.carried < 0 ? "fin-red" : NULL));
    w_add(card, row);
    GtkWidget *n = w_label_wrap(a.closing_forecast ? "Saldo das contas previsto para o fim do período, com o saldo inicial, o que sobrou dos meses anteriores e o que ainda está pendente."
                                                   : "Saldo das contas no fim do período, com o saldo inicial e o que sobrou dos meses anteriores.",
                                "fin-muted caption");
    gtk_widget_set_margin_top(n, 4);
    w_add(card, n);
    return card;
}

/* o resultado do que está na lista: número gigante, o previsto com as pendências, receitas e despesas */
static void build_totals(void) {
    w_clear(M.totals);
    const Filters *fl = &APP->filters;
    Flow f = flow_of(M.items);
    Pending p = period_pending(M.items);
    Cents bal = flow_balance(f), forecast = bal + p.to_receive - p.to_pay;
    /* mês inteiro, sem filtros: o previsto também desconta o que já foi e o que falta ir para as metas */
    Ym ym = YM_NONE;
    Cents saved = 0, planned = 0;
    if (fl->kind < 0 && fl->paid < 0 && !*fl->query && period_full_month(fl->from, fl->to, &ym) && feature_visible(APP->state, FEATURE_GOALS)) {
        saved = goals_net(APP->state, fl->from, fl->to);
        planned = goals_planned(APP->state, ym, APP->today);
        forecast -= saved + planned;
    }
    GtkWidget *top = w_vbox(0);
    gtk_widget_add_css_class(top, "fin-over");
    gtk_accessible_update_property(GTK_ACCESSIBLE(top), GTK_ACCESSIBLE_PROPERTY_LABEL, "Resumo do período", -1);
    g_autofree char *v = app_money(bal);
    /* "Resultado", não "Saldo": é receitas menos despesas do período; "Saldo" na barra lateral é o dinheiro nas contas */
    const char *label = fl->kind >= 0 || fl->paid >= 0 || *fl->query ? "Resultado do que está na lista"
                        : period_full_month(fl->from, fl->to, NULL) ? "Resultado do mês" : "Resultado do período";
    GtkWidget *giant = w_giant(label, v, NULL, APP->layout == LAYOUT_XWIDE ? 58 : 48, FALSE);
    if (bal < 0) gtk_widget_add_css_class(giant, "fin-red");
    if ((f.income > 0 || f.expense > 0) && !app_hidden()) {
        g_autofree char *note = result_text(f);
        gtk_widget_set_tooltip_text(giant, note);
    }
    w_add(top, giant);
    if (p.to_receive > 0 || p.to_pay > 0 || planned > 0) {
        g_autofree char *fv = app_money(forecast);
        w_add(top, w_sub_value(planned > 0 || saved > 0 ? "Previsto com as pendências e as metas:" : "Previsto com as pendências:", fv));
    }
    GtkWidget *row = w_hbox(10);
    gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
    gtk_widget_set_margin_top(row, 12);
    g_autofree char *vi = app_money(f.income), *ve = app_money(f.expense), *pr = app_money(p.to_receive), *pp = app_money(p.to_pay);
    g_autofree char *si = p.to_receive > 0 ? g_strdup_printf("%s a receber", pr) : NULL;
    g_autofree char *se = p.to_pay > 0 ? g_strdup_printf("%s a pagar", pp) : NULL;
    w_add(row, w_stat("arrow-upward", "green", "Receitas", vi, si));
    w_add(row, w_stat("arrow-downward", "red", "Despesas", ve, se));
    w_add(top, row);
    if (saved > 0 || planned > 0) {
        g_autofree char *vs = app_money(planned > 0 ? planned : saved), *vg = app_money(saved);
        g_autofree char *sub = planned > 0 && saved > 0 ? g_strdup_printf("%s já guardados", vg) : NULL;
        GtkWidget *gs = w_stat("flag", "gold", planned > 0 ? "Falta guardar nas metas" : "Guardado em metas", vs, sub);
        gtk_widget_set_margin_top(gs, 10);
        gtk_widget_set_tooltip_text(gs, "Sai da conta, mas não conta como despesa");
        w_add(top, gs);
    }
    w_add(M.totals, top);
    w_add(M.totals, accumulated_card());
}

/* ---------------------------------------------------------------- pendentes do período (janelas largas) */

static void build_pending(void) {
    if (!M.pend) return;
    w_clear(M.pend);
    g_autoptr(GPtrArray) p = g_ptr_array_new();
    for (guint i = 0; i < M.items->len; i++) {
        Tx *t = M.items->pdata[i];
        if (!t->paid && !tx_is_projected(t) && ops_can_toggle_paid(t)) g_ptr_array_add(p, t);
    }
    GtkWidget *card = w_card(NULL);
    g_autofree char *title = p->len ? g_strdup_printf("Pendentes (%u)", p->len) : g_strdup("Pendentes");
    w_add(card, w_card_head(title, NULL));
    if (!p->len) {
        GtkWidget *row = w_hbox(12);
        w_add(row, w_icon_tile("check", "green", FALSE));
        w_add(row, w_label_wrap("Nada pendente neste período.", "fin-muted"));
        w_add(card, row);
        w_add(M.pend, card);
        return;
    }
    /* os mais antigos primeiro: os atrasados aparecem no alto */
    for (guint i = 0; i < MIN(p->len, 5u); i++) {
        Tx *t = p->pdata[p->len - 1 - i];
        if (i) w_add(card, w_sep());
        GtkWidget *row = w_hbox(10);
        gtk_widget_set_margin_top(row, 4);
        gtk_widget_set_margin_bottom(row, 4);
        GtkWidget *tx = w_vbox(1);
        gtk_widget_set_hexpand(tx, TRUE);
        w_add(tx, w_label(t->desc, "fin-item"));
        char d[11];
        gboolean late = t->date < APP->today;
        g_autofree char *when = t->date == APP->today ? g_strdup("Vence hoje") : g_strdup_printf("%s %s", late ? "Atrasada desde" : "Vence em", day_br(t->date, d));
        w_add(tx, w_label(when, late || t->date == APP->today ? "fin-late caption" : "fin-muted caption"));
        w_add(row, tx);
        GtkWidget *mv = w_money(t->value, t->kind == KIND_INCOME ? "fin-green" : NULL);
        gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
        w_add(row, mv);
        GtkWidget *b = w_button(t->kind == KIND_INCOME ? "Receber" : "Pagar", NULL, "fin-ink", tx_toggle_paid, g_strdup(t->id), g_free);
        gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
        g_autofree char *tip = g_strdup_printf("Marcar “%s” como %s", t->desc, t->kind == KIND_INCOME ? "recebido" : "pago");
        gtk_widget_set_tooltip_text(b, tip);
        w_add(row, b);
        w_add(card, row);
    }
    if (p->len > 5) {
        g_autofree char *more = g_strdup_printf("E mais %u na lista (filtro Pendentes).", p->len - 5);
        w_add(card, w_label(more, "fin-muted caption"));
    }
    w_add(M.pend, card);
}

/* ---------------------------------------------------------------- soltar fatura em PDF */

static void bill_pick(gpointer u) { (void)u; bill_import_open(NULL); }

static gboolean on_drop(GtkDropTarget *t, const GValue *v, double x, double y, gpointer zone) {
    (void)t; (void)x; (void)y;
    gtk_widget_remove_css_class(zone, "over");
    if (!G_VALUE_HOLDS(v, G_TYPE_FILE)) return FALSE;
    GFile *f = g_value_get_object(v);
    g_autofree char *name = g_file_get_basename(f);
    g_autofree char *low = name ? g_ascii_strdown(name, -1) : NULL;
    if (!low || !g_str_has_suffix(low, ".pdf")) {
        dlg_notice("Não é um PDF", "Solte aqui a fatura ou o boleto em PDF.");
        return FALSE;
    }
    bill_import_open_file(f);
    return TRUE;
}

static GdkDragAction on_drop_enter(GtkDropTarget *t, double x, double y, gpointer zone) {
    (void)t; (void)x; (void)y;
    gtk_widget_add_css_class(zone, "over");
    return GDK_ACTION_COPY;
}

static void on_drop_leave(GtkDropTarget *t, gpointer zone) { (void)t; gtk_widget_remove_css_class(zone, "over"); }

static GtkWidget *bill_card(void) {
    GtkWidget *card = w_card(NULL);
    GtkWidget *head = w_hbox(12);
    w_add(head, w_icon_tile("receipt-long", "purple", FALSE));
    GtkWidget *t = w_vbox(1);
    w_add(t, w_label("Ler fatura ou boleto", "fin-strong"));
    w_add(t, w_label_wrap("Valor e vencimento saem do PDF ou do código. Você confere antes de salvar.", "fin-muted caption"));
    gtk_widget_set_hexpand(t, TRUE);
    w_add(head, t);
    w_add(card, head);
    GtkWidget *zone = w_vbox(6);
    gtk_widget_add_css_class(zone, "fin-drop");
    gtk_widget_set_margin_top(zone, 4);
    GtkWidget *ic = w_icon("upload", 24);
    gtk_widget_add_css_class(ic, "fin-accent");
    w_add(zone, ic);
    GtkWidget *zl = w_label("Solte o PDF aqui", "fin-item");
    gtk_label_set_xalign(GTK_LABEL(zl), 0.5);
    w_add(zone, zl);
    GtkWidget *b = w_pill("Escolher PDF ou colar o código", bill_pick, NULL, NULL);
    gtk_widget_set_halign(b, GTK_ALIGN_CENTER);
    w_add(zone, b);
    GtkDropTarget *dt = gtk_drop_target_new(G_TYPE_FILE, GDK_ACTION_COPY);
    g_signal_connect(dt, "drop", G_CALLBACK(on_drop), zone);
    g_signal_connect(dt, "enter", G_CALLBACK(on_drop_enter), zone);
    g_signal_connect(dt, "leave", G_CALLBACK(on_drop_leave), zone);
    gtk_widget_add_controller(zone, GTK_EVENT_CONTROLLER(dt));
    w_add(card, zone);
    return card;
}

/* ---------------------------------------------------------------- lista agrupada por dia */

static GtkWidget *day_head(Day d, GPtrArray *txs) {
    GtkWidget *h = w_hbox(8);
    gtk_widget_add_css_class(h, "fin-day-head");
    g_autofree char *t = cal_day_title(d, APP->today);
    g_autofree char *title = d == APP->today ? g_strdup_printf("Hoje · %s", t) : g_strdup(t);
    GtkWidget *tl = w_label(title, "fin-sub fin-strong");
    gtk_widget_set_hexpand(tl, TRUE);
    w_add(h, tl);
    /* saldo do dia pela mesma regra do calendário; só quando há dinheiro das contas no dia */
    gboolean cash = FALSE;
    for (guint i = 0; i < txs->len; i++) if (!tx_is_card((Tx *)txs->pdata[i])) cash = TRUE;
    if (cash && !app_hidden()) {
        Cents net = period_cash_net(txs);
        char buf[40];
        g_autofree char *s = g_strdup_printf("%s%s", net > 0 ? "+ " : net < 0 ? "− " : "", money_format(net < 0 ? -net : net, buf));
        w_add(h, w_label(s, "fin-muted"));
    }
    return h;
}

static void append_head(Day d, GPtrArray *group) {
    GtkWidget *r = gtk_list_box_row_new();
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), FALSE);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(r), FALSE);
    gtk_widget_set_focusable(r, FALSE);
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(r), day_head(d, group));
    gtk_list_box_append(GTK_LIST_BOX(M.list), r);
}

static void fill_list(guint upto) {
    /* acrescenta grupos de dias até [upto] lançamentos; um dia nunca fica partido entre páginas */
    while (M.shown < M.items->len && M.shown < upto) {
        Day d = ((Tx *)M.items->pdata[M.shown])->date;
        g_autoptr(GPtrArray) group = g_ptr_array_new();
        guint j = M.shown;
        while (j < M.items->len && ((Tx *)M.items->pdata[j])->date == d) g_ptr_array_add(group, M.items->pdata[j++]);
        append_head(d, group);
        for (guint i = 0; i < group->len; i++) {
            GtkWidget *r = gtk_list_box_row_new();
            if (i) gtk_widget_add_css_class(r, "fin-next");
            gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(r), tx_row_full(group->pdata[i], FALSE));
            gtk_list_box_append(GTK_LIST_BOX(M.list), r);
        }
        M.shown = j;
    }
    gboolean more = M.shown < M.items->len;
    gtk_widget_set_visible(M.more, more);
    if (more) {
        g_autofree char *l = g_strdup_printf("Mostrar mais (%u restantes)", M.items->len - M.shown);
        gtk_button_set_label(GTK_BUTTON(M.more), l);
    }
}

static void show_more(GtkButton *b, gpointer u) { (void)b; (void)u; fill_list(M.shown + PAGE_SIZE); }

static void rebuild_list(gboolean keep_scroll) {
    GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(M.list_sw));
    double pos = keep_scroll ? gtk_adjustment_get_value(adj) : 0;
    guint keep = keep_scroll ? MAX(M.shown, PAGE_SIZE) : PAGE_SIZE;
    if (M.items) g_ptr_array_unref(M.items);
    M.items = g_ptr_array_new();
    g_autofree char *q = text_fold(APP->filters.query);
    for (guint i = 0; i < APP->state->txs->len; i++) {
        Tx *t = APP->state->txs->pdata[i];
        if (match(t, q)) g_ptr_array_add(M.items, t);
    }
    /* recorrências previstas dos meses que ainda não chegaram (só com fim de período; não são gravadas) */
    if (M.projected) g_ptr_array_unref(M.projected);
    const Filters *pf = &APP->filters;
    M.projected = pf->to != DAY_NONE ? projection_between(APP->state, pf->from != DAY_NONE ? pf->from : APP->today, pf->to, APP->today)
                                     : g_ptr_array_new();
    for (guint i = 0; i < M.projected->len; i++) {
        Tx *t = M.projected->pdata[i];
        if (match(t, q)) g_ptr_array_add(M.items, t);
    }
    g_ptr_array_sort(M.items, cmp_desc_date);
    gtk_list_box_remove_all(GTK_LIST_BOX(M.list));
    M.shown = 0;
    fill_list(keep);
    /* aviso de lista vazia controlado aqui: gtk_list_box_remove_all() também descarta o placeholder da GtkListBox */
    gtk_widget_set_visible(M.list, M.items->len > 0);
    gtk_widget_set_visible(M.empty, M.items->len == 0);
    build_totals();
    build_pending();
    if (keep_scroll) gtk_adjustment_set_value(adj, pos);
}

static void on_activated(GtkListBox *box, GtkListBoxRow *row, gpointer u) {
    (void)box; (void)u;
    tx_row_activate(gtk_list_box_row_get_child(row));
}

static void toggle_panel(GtkToggleButton *b, gpointer u) {
    (void)u;
    gtk_revealer_set_reveal_child(GTK_REVEALER(M.panel_rev), gtk_toggle_button_get_active(b));
}

/* ---------------------------------------------------------------- Lista | Calendário */

static void sync_view(void) {
    gboolean cal = APP->moves_view == MOVES_CALENDAR;
    M.syncing = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.view_list), !cal);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.view_cal), cal);
    M.syncing = FALSE;
    gtk_stack_set_visible_child_name(GTK_STACK(M.stack), cal ? "calendar" : "list");
}

static void on_view(GtkToggleButton *b, gpointer which) {
    if (M.syncing || !gtk_toggle_button_get_active(b)) return;
    APP->moves_view = GPOINTER_TO_INT(which);
    sync_view();
    if (APP->moves_view == MOVES_CALENDAR) page_calendar_refresh();
}

void page_moves_focus_search(void) {
    if (APP->moves_view != MOVES_LIST) { APP->moves_view = MOVES_LIST; sync_view(); }
    if (APP->layout == LAYOUT_NARROW) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(M.panel_toggle), TRUE);
    gtk_widget_grab_focus(M.search);
}

/* tira [w] de onde estiver e põe no fim de [box] */
static void move_to(GtkWidget *w, GtkWidget *box) {
    GtkWidget *parent = gtk_widget_get_parent(w);
    g_object_ref(w);
    if (parent) gtk_box_remove(GTK_BOX(parent), w);
    gtk_box_append(GTK_BOX(box), w);
    g_object_unref(w);
}

/* onde fica cada peça: barra no alto e coluna à direita (largas), painel à esquerda (médias) ou acima da lista (estreitas) */
static void place_controls(void) {
    gboolean wide = APP->layout >= LAYOUT_WIDE, narrow = APP->layout == LAYOUT_NARROW;
    int mode = (wide ? LAYOUT_WIDE : APP->layout) + 1;
    if (mode == M.mode) return;
    M.mode = mode;
    /* em janela estreita a chave fica só com os ícones, para o título caber inteiro */
    adw_button_content_set_label(ADW_BUTTON_CONTENT(gtk_button_get_child(GTK_BUTTON(M.view_list))), narrow ? "" : "Lista");
    adw_button_content_set_label(ADW_BUTTON_CONTENT(gtk_button_get_child(GTK_BUTTON(M.view_cal))), narrow ? "" : "Calendário");
    /* na barra do alto, com letra grande os filtros quebram linha: as outras peças não esticam junto */
    gtk_widget_set_valign(M.pbar, wide ? GTK_ALIGN_START : GTK_ALIGN_FILL);
    gtk_widget_set_valign(M.search, wide ? GTK_ALIGN_START : GTK_ALIGN_FILL);
    GtkWidget *tools = wide ? M.filterbar : M.panel;
    if (narrow) {
        move_to(M.pbar, M.left);
        gtk_box_reorder_child_after(GTK_BOX(M.left), M.pbar, NULL);
    } else move_to(M.pbar, tools);
    move_to(M.search, tools);
    move_to(M.chips, tools);
    gtk_widget_set_size_request(M.pbar, wide ? 340 : -1, -1);
    gtk_widget_set_hexpand(M.pbar, !wide);
    gtk_widget_set_margin_start(M.pbar, narrow ? 24 : 0);
    gtk_widget_set_margin_end(M.pbar, narrow ? 24 : 0);
    gtk_widget_set_margin_top(M.pbar, narrow ? 12 : 0);
    gtk_widget_set_hexpand(M.search, wide);
    move_to(M.totals, wide ? M.side : narrow ? M.lbox : M.panel);
    if (wide || narrow) gtk_box_reorder_child_after(GTK_BOX(wide ? M.side : M.lbox), M.totals, NULL);
}

void page_moves_refresh(void) {
    if (!M.root || !APP->state) return;
    place_controls();
    gboolean wide = APP->layout >= LAYOUT_WIDE;
    gtk_widget_set_visible(M.filterbar, wide);
    gtk_widget_set_visible(M.side_sw, wide);
    gtk_widget_set_visible(M.left, !wide);
    gtk_widget_set_visible(M.csv, wide);
    /* Calendário oculto em Recursos do app: some a chave Lista | Calendário e a lista volta a ser a vista */
    gboolean cal_ok = feature_visible(APP->state, FEATURE_CALENDAR);
    gtk_widget_set_visible(M.view_sw, cal_ok);
    if (!cal_ok && APP->moves_view == MOVES_CALENDAR) { APP->moves_view = MOVES_LIST; sync_view(); }
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    gtk_orientable_set_orientation(GTK_ORIENTABLE(M.body), narrow ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_visible(M.panel_toggle, narrow);
    gtk_widget_set_size_request(M.left, narrow ? -1 : 330, -1);
    gtk_widget_set_margin_start(M.lbox, narrow ? 24 : wide ? 24 : 12);
    gtk_widget_set_margin_end(M.lbox, wide ? 12 : 24);
    gtk_widget_set_hexpand(M.left, FALSE);
    gtk_widget_set_vexpand(M.panel_rev, !narrow);
    gtk_widget_set_vexpand(M.panel_sw, !narrow);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(M.panel_sw), narrow);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(M.panel_sw), narrow ? 360 : -1);
    if (!narrow) gtk_revealer_set_reveal_child(GTK_REVEALER(M.panel_rev), TRUE);
    else gtk_revealer_set_reveal_child(GTK_REVEALER(M.panel_rev), gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(M.panel_toggle)));
    sync_view();
    sync_controls();
    rebuild_list(TRUE);
    page_calendar_refresh();
}

static GtkWidget *round_btn(const char *icon, const char *tip, FinFn fn, gpointer data) {
    GtkWidget *b = w_button(NULL, icon, "fin-round", fn, data, NULL);
    gtk_widget_set_tooltip_text(b, tip);
    gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, tip, -1);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}

/* pílula "Filtros" (período livre e situação): destacada quando há algo fora do mês inteiro */
static GtkWidget *filter_pill(void) {
    GtkWidget *b = w_button("Filtros", "tune", "fin-filterpill", open_filters, NULL, NULL);
    gtk_widget_set_tooltip_text(b, "Período e filtros");
    gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, "Período e filtros", -1);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}

/* ‹ Outubro de 2026 › numa pílula larga, com as setas dentro; devolve a pílula e põe o rótulo em [label] */
static GtkWidget *month_pill(GtkWidget **label) {
    GtkWidget *pill = w_hbox(4);
    gtk_widget_add_css_class(pill, "fin-monthpill");
    gtk_widget_set_hexpand(pill, TRUE);
    w_add(pill, round_btn("chevron-left", "Mês anterior", shift, GINT_TO_POINTER(-1)));
    GtkWidget *l = *label = w_label("", "heading");
    gtk_label_set_xalign(GTK_LABEL(l), 0.5f);
    gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(l, TRUE);
    gtk_accessible_update_property(GTK_ACCESSIBLE(l), GTK_ACCESSIBLE_PROPERTY_LABEL, "Período", -1);
    w_add(pill, l);
    w_add(pill, round_btn("chevron-right", "Próximo mês", shift, GINT_TO_POINTER(1)));
    return pill;
}

/* a mesma barra ‹ mês › usada em Relatórios: muda o período das duas telas */
GtkWidget *period_bar_new(void) {
    const Filters *f = &APP->filters;
    GtkWidget *bar = w_hbox(8);
    GtkWidget *l = NULL;
    w_add(bar, month_pill(&l));
    g_autofree char *label = period_label(f->from, f->to);
    gtk_label_set_text(GTK_LABEL(l), label);
    GtkWidget *tune = filter_pill();
    if (filters_custom()) gtk_widget_add_css_class(tune, "on");
    w_add(bar, tune);
    return bar;
}

static GtkWidget *chip(const char *label, int which) {
    GtkWidget *b = gtk_toggle_button_new_with_label(label);
    gtk_widget_add_css_class(b, "fin-white");
    g_signal_connect(b, "toggled", G_CALLBACK(on_chip), GINT_TO_POINTER(which));
    return b;
}

static GtkWidget *view_btn(const char *icon, const char *label, int which) {
    GtkWidget *b = gtk_toggle_button_new();
    GtkWidget *c = adw_button_content_new();
    g_autofree char *n = icon_name(icon);
    adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(c), n);
    adw_button_content_set_label(ADW_BUTTON_CONTENT(c), label);
    gtk_button_set_child(GTK_BUTTON(b), c);
    gtk_widget_add_css_class(b, "fin-seg");
    gtk_widget_set_tooltip_text(b, label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
    g_signal_connect(b, "toggled", G_CALLBACK(on_view), GINT_TO_POINTER(which));
    return b;
}

static void csv_export(gpointer u) { (void)u; data_export_csv(); }
static void empty_expense(gpointer u) { (void)u; editor_tx(KIND_EXPENSE, NULL); }
static void empty_income(gpointer u) { (void)u; editor_tx(KIND_INCOME, NULL); }

GtkWidget *page_moves_new(void) {
    M.root = w_vbox(0);

    /* ---- título e chave Lista | Calendário ---- */
    GtkWidget *acts = w_hbox(8);
    M.csv = w_button("Exportar CSV", "table-view", "fin-pill inset", csv_export, NULL, NULL);
    gtk_widget_set_tooltip_text(M.csv, "Exportar todos os lançamentos em CSV (Ctrl+E)");
    gtk_widget_set_valign(M.csv, GTK_ALIGN_CENTER);
    w_add(acts, M.csv);
    GtkWidget *sw = w_hbox(2);
    gtk_widget_add_css_class(sw, "fin-segment");
    gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
    gtk_accessible_update_property(GTK_ACCESSIBLE(sw), GTK_ACCESSIBLE_PROPERTY_LABEL, "Modo de exibição", -1);
    M.view_list = view_btn("view-list", "Lista", MOVES_LIST);
    M.view_cal = view_btn("calendar-month", "Calendário", MOVES_CALENDAR);
    gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(M.view_cal), GTK_TOGGLE_BUTTON(M.view_list));
    w_add(sw, M.view_list);
    w_add(sw, M.view_cal);
    w_add(acts, sw);
    M.view_sw = sw;
    GtkWidget *top = w_page_head("Lançamentos", NULL, acts);
    gtk_widget_add_css_class(top, "fin-over");
    gtk_widget_set_margin_start(top, 24);
    gtk_widget_set_margin_end(top, 24);
    gtk_widget_set_margin_top(top, 6);
    w_add(M.root, top);

    M.stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(M.stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(M.stack), W_FADE_MS);
    gtk_widget_set_vexpand(M.stack, TRUE);
    w_add(M.root, M.stack);
    M.listpage = w_vbox(0);
    M.filterbar = w_hbox(10);
    gtk_widget_add_css_class(M.filterbar, "fin-over");
    gtk_widget_set_margin_start(M.filterbar, 24);
    gtk_widget_set_margin_end(M.filterbar, 24);
    gtk_widget_set_margin_top(M.filterbar, 12);
    gtk_accessible_update_property(GTK_ACCESSIBLE(M.filterbar), GTK_ACCESSIBLE_PROPERTY_LABEL, "Período, busca e filtros", -1);
    w_add(M.listpage, M.filterbar);
    M.body = w_hbox(0);
    gtk_widget_set_vexpand(M.body, TRUE);
    w_add(M.listpage, M.body);
    gtk_stack_add_named(GTK_STACK(M.stack), M.listpage, "list");
    gtk_stack_add_named(GTK_STACK(M.stack), page_calendar_new(), "calendar");

    /* ---- painel ---- */
    GtkWidget *panel = M.panel = w_vbox(12);
    gtk_widget_add_css_class(panel, "fin-over");
    gtk_widget_set_margin_start(panel, 24);
    gtk_widget_set_margin_end(panel, 12);
    gtk_widget_set_margin_top(panel, 12);
    gtk_widget_set_margin_bottom(panel, 18);

    GtkWidget *pbar = M.pbar = w_hbox(8);
    w_add(pbar, month_pill(&M.period_label));
    M.tune = filter_pill();
    w_add(pbar, M.tune);
    w_add(panel, pbar);

    M.search = gtk_search_entry_new();
    gtk_widget_add_css_class(M.search, "fin-search");
    g_object_set(M.search, "placeholder-text", "Buscar descrição ou categoria", NULL);
    gtk_accessible_update_property(GTK_ACCESSIBLE(M.search), GTK_ACCESSIBLE_PROPERTY_LABEL, "Buscar lançamentos (descrição ou categoria)", -1);
    gtk_widget_set_tooltip_text(M.search, "Buscar lançamentos (Ctrl+F)");
    g_signal_connect(M.search, "search-changed", G_CALLBACK(on_search), NULL);
    w_add(panel, M.search);

    GtkWidget *chips = M.chips = w_wrap(6);
    gtk_accessible_update_property(GTK_ACCESSIBLE(chips), GTK_ACCESSIBLE_PROPERTY_LABEL, "Filtros", -1);
    w_add(chips, M.chip_all = chip("Todos", 0));
    w_add(chips, M.chip_inc = chip("Receitas", 1));
    w_add(chips, M.chip_exp = chip("Despesas", 2));
    w_add(chips, M.chip_pend = chip("Pendentes", 3));
    w_add(panel, chips);

    M.totals = w_vbox(10);
    w_add(panel, M.totals);

    M.panel_sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(M.panel_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(M.panel_sw), panel);
    M.panel_rev = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(M.panel_rev), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    gtk_revealer_set_transition_duration(GTK_REVEALER(M.panel_rev), W_SLIDE_MS);
    gtk_revealer_set_child(GTK_REVEALER(M.panel_rev), M.panel_sw);
    gtk_revealer_set_reveal_child(GTK_REVEALER(M.panel_rev), TRUE);

    GtkWidget *left = M.left = w_vbox(0);
    M.panel_toggle = gtk_toggle_button_new_with_label("Buscar e filtrar");
    gtk_widget_add_css_class(M.panel_toggle, "fin-white");
    gtk_widget_set_halign(M.panel_toggle, GTK_ALIGN_START);
    gtk_widget_set_margin_start(M.panel_toggle, 24);
    gtk_widget_set_margin_top(M.panel_toggle, 10);
    g_signal_connect(M.panel_toggle, "toggled", G_CALLBACK(toggle_panel), NULL);
    w_add(left, M.panel_toggle);
    w_add(left, M.panel_rev);
    w_add(M.body, left);

    /* ---- lista ---- */
    GtkWidget *right = w_vbox(8);
    gtk_widget_set_hexpand(right, TRUE);
    gtk_widget_set_vexpand(right, TRUE);
    GtkWidget *lbox = M.lbox = w_vbox(14);
    gtk_widget_set_margin_top(lbox, 12);
    gtk_widget_set_margin_bottom(lbox, 24);
    M.list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(M.list), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(M.list, "fin-list");
    gtk_widget_set_name(M.list, "fin-tx-list");
    gtk_accessible_update_property(GTK_ACCESSIBLE(M.list), GTK_ACCESSIBLE_PROPERTY_LABEL, "Lançamentos do período, por dia", -1);
    g_signal_connect(M.list, "row-activated", G_CALLBACK(on_activated), NULL);
    /* aviso de lista vazia, irmão da lista (não placeholder: remove_all() o descartaria;
       e um AdwStatusPage aqui ficava com altura zero, pois tem rolagem própria) */
    GtkWidget *empty = M.empty = w_vbox(8);
    gtk_widget_add_css_class(empty, "fin-empty");
    gtk_widget_set_margin_top(empty, 48);
    gtk_widget_set_margin_bottom(empty, 48);
    gtk_widget_set_halign(empty, GTK_ALIGN_CENTER);
    GtkWidget *eic = w_icon("swap-horiz", 48);
    gtk_widget_add_css_class(eic, "fin-muted");
    w_add(empty, eic);
    GtkWidget *et = w_label("Nenhum lançamento neste período", "fin-title");
    gtk_label_set_xalign(GTK_LABEL(et), 0.5f);
    w_add(empty, et);
    GtkWidget *ed = w_label_wrap("Troque o mês ou ajuste os filtros. Você também pode começar por aqui:", "fin-muted");
    gtk_label_set_xalign(GTK_LABEL(ed), 0.5f);
    gtk_label_set_justify(GTK_LABEL(ed), GTK_JUSTIFY_CENTER);
    w_add(empty, ed);
    GtkWidget *eb = w_hbox(8);
    gtk_widget_set_halign(eb, GTK_ALIGN_CENTER);
    w_add(eb, w_button("Despesa", "arrow-downward", "fin-pill", empty_expense, NULL, NULL));
    w_add(eb, w_button("Receita", "arrow-upward", "fin-pill", empty_income, NULL, NULL));
    w_add(empty, eb);
    GtkWidget *panel_list = w_card(NULL);
    w_add(panel_list, M.list);
    w_add(panel_list, empty);
    w_add(lbox, panel_list);
    M.more = gtk_button_new_with_label("Mostrar mais");
    gtk_widget_add_css_class(M.more, "fin-pill");
    gtk_widget_set_halign(M.more, GTK_ALIGN_CENTER);
    g_signal_connect(M.more, "clicked", G_CALLBACK(show_more), NULL);
    w_add(panel_list, M.more);
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 1800);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 1800);
    adw_clamp_set_child(ADW_CLAMP(clamp), lbox);
    M.list_sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(M.list_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(M.list_sw), clamp);
    gtk_widget_set_vexpand(M.list_sw, TRUE);
    w_add(right, M.list_sw);
    w_add(M.body, right);

    /* ---- coluna da direita (janelas largas) ---- */
    M.side = w_vbox(14);
    gtk_widget_set_margin_start(M.side, 6);
    gtk_widget_set_margin_end(M.side, 24);
    gtk_widget_set_margin_top(M.side, 12);
    gtk_widget_set_margin_bottom(M.side, 24);
    M.pend = w_vbox(0);
    w_add(M.side, M.pend);
    w_add(M.side, bill_card());
    M.side_sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(M.side_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(M.side_sw), M.side);
    gtk_widget_set_size_request(M.side_sw, 402, -1);
    gtk_widget_set_hexpand(M.side_sw, FALSE); /* largura fixa: o espaço que sobra fica com a lista */
    gtk_widget_set_vexpand(M.side_sw, TRUE);
    w_add(M.body, M.side_sw);
    gtk_widget_set_visible(M.filterbar, FALSE);
    gtk_widget_set_visible(M.side_sw, FALSE);
    gtk_widget_set_visible(M.csv, FALSE);
    return M.root;
}
