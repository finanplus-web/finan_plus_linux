/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Calendário da aba Lançamentos (visão "Calendário"): o mês em grade com o saldo de cada dia e, ao lado, o
 * saldo previsto para o fim do mês, os totais e o dia escolhido. As regras ficam em core/period.c (testadas);
 * aqui só a interface. Mesmo comportamento do app Android 1.3.0 e do Finan+ web 1.2.0.
 *
 * - um clique escolhe o dia; clicar de novo no dia escolhido, dar dois cliques, clicar com o botão
 *   direito ou segurar abre um lançamento novo já com a data (numa data futura ele começa pendente);
 * - Page Up / Page Down e as setas ‹ › trocam de mês; "Voltar para hoje" fora do mês atual.
 */
#include "pages.h"
#include "widgets.h"
#include "core/features.h"
#include "core/finance.h"
#include "core/goals.h"
#include "core/period.h"
#include <string.h>

static struct {
    GtkWidget *root, *body, *left, *right, *totals, *day, *grid;
    GtkWidget *cells[31]; /* botões dos dias do mês mostrado */
    gboolean built;
} C;

static void fill_right(const CalMonth *m);

static Ym cur_ym(void) {
    if (APP->cal_ym == YM_NONE) { APP->cal_ym = day_ym(APP->today); APP->cal_day = APP->today; }
    return APP->cal_ym;
}

static void shift_month(gpointer delta) {
    APP->cal_ym = cur_ym() + GPOINTER_TO_INT(delta);
    /* o dia escolhido só vale dentro do mês mostrado */
    if (APP->cal_day != DAY_NONE && day_ym(APP->cal_day) != APP->cal_ym) APP->cal_day = DAY_NONE;
    page_calendar_refresh();
}

static void go_today(gpointer u) {
    (void)u;
    APP->cal_ym = day_ym(APP->today);
    APP->cal_day = APP->today;
    page_calendar_refresh();
}

static void new_on(Kind k, Day d) { editor_tx_on(k, d, NULL); }
static void new_income(gpointer d) { new_on(KIND_INCOME, GPOINTER_TO_INT(d)); }
static void new_expense(gpointer d) { new_on(KIND_EXPENSE, GPOINTER_TO_INT(d)); }

/* ---------------------------------------------------------------- dia (célula) */

static void cell_set_selected(Day d, gboolean sel);

static void select_day(Day d) {
    if (APP->cal_day == d) { new_on(KIND_EXPENSE, d); return; } /* clicar de novo: lançar nesta data */
    /* troca só a marcação e o painel do dia: a grade continua a mesma, então um clique duplo cai no mesmo botão */
    Day old = APP->cal_day;
    APP->cal_day = d;
    if (old != DAY_NONE && day_ym(old) == cur_ym()) cell_set_selected(old, FALSE);
    cell_set_selected(d, TRUE);
    g_autoptr(CalMonth) m = cal_build(APP->state, cur_ym(), APP->today);
    fill_right(m);
}

static void on_cell(GtkButton *b, gpointer u) {
    (void)u;
    select_day(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "day")));
}

/* botão direito ou segurar: lançamento novo com a data (dois cliques = escolher + clicar de novo) */
static void on_cell_secondary(GtkGesture *g, int n, double x, double y, gpointer u) {
    (void)n; (void)x; (void)y; (void)u;
    GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
    Day d = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "day"));
    gtk_gesture_set_state(g, GTK_EVENT_SEQUENCE_CLAIMED);
    APP->cal_day = d;
    new_on(KIND_EXPENSE, d);
    page_calendar_refresh();
}

static void on_cell_long(GtkGestureLongPress *g, double x, double y, gpointer u) {
    on_cell_secondary(GTK_GESTURE(g), 1, x, y, u);
}

static GtkWidget *dot(const char *kind) {
    GtkWidget *d = gtk_drawing_area_new();
    gtk_widget_set_size_request(d, 7, 7);
    gtk_widget_add_css_class(d, "fin-dot");
    gtk_widget_add_css_class(d, kind);
    gtk_widget_set_valign(d, GTK_ALIGN_CENTER);
    return d;
}

static void cell_describe(GtkWidget *b, Day d, const CalDay *day, gboolean sel) {
    g_autofree char *desc = cal_describe(d, day, APP->today, app_hidden());
    g_autofree char *full = sel ? g_strdup_printf("%s. Clique de novo para lançar nesta data", desc) : g_strdup(desc);
    gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, full, -1);
    gtk_accessible_update_state(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_STATE_PRESSED, sel ? GTK_ACCESSIBLE_TRISTATE_TRUE : GTK_ACCESSIBLE_TRISTATE_FALSE, -1);
    gtk_widget_set_tooltip_text(b, full);
}

static void cell_set_selected(Day d, gboolean sel) {
    GtkWidget *b = C.cells[day_dom(d) - 1];
    if (!b) return;
    if (sel) gtk_widget_add_css_class(b, "sel");
    else gtk_widget_remove_css_class(b, "sel");
    g_autoptr(CalMonth) m = cal_build(APP->state, cur_ym(), APP->today);
    cell_describe(b, d, cal_get(m, d), sel);
}

static GtkWidget *day_cell(Day d, const CalDay *day) {
    Day today = APP->today;
    gboolean sel = d == APP->cal_day;
    GtkWidget *b = gtk_button_new();
    gtk_widget_add_css_class(b, "fin-cal-day");
    if (APP->layout == LAYOUT_NARROW) gtk_widget_add_css_class(b, "mini");
    if (sel) gtk_widget_add_css_class(b, "sel");
    if (d == today) gtk_widget_add_css_class(b, "today");
    if (d < today) gtk_widget_add_css_class(b, "past");
    gtk_widget_set_hexpand(b, TRUE);
    gtk_widget_set_size_request(b, -1, 74);
    if (day && day->overdue && d != today) gtk_widget_add_css_class(b, "late");
    GtkWidget *v = w_vbox(2);
    GtkWidget *top = w_hbox(2);
    char n[4];
    g_snprintf(n, sizeof n, "%d", day_dom(d));
    GtkWidget *nl = w_label(n, "fin-cal-n");
    gtk_widget_set_hexpand(nl, TRUE);
    w_add(top, nl);
    if (day && day->overdue) {
        GtkWidget *wi = w_icon("warning", 12);
        gtk_widget_add_css_class(wi, "fin-red");
        w_add(top, wi);
    }
    w_add(v, top);
    if (day && !app_hidden() && (day->income || day->expense)) {
        Cents shown = cal_day_shown(day);
        g_autofree char *val = cal_signed(shown);
        GtkWidget *vl = w_label(val, shown >= 0 ? "fin-cal-v fin-green" : day->flow ? "fin-cal-v fin-red" : "fin-cal-v fin-gold");
        /* o valor do dia nunca é cortado com "…": cal_signed já é curto */
        gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_NONE);
        w_add(v, vl);
    }
    if (day && day->marks) {
        GtkWidget *dots = w_hbox(3);
        if (day->marks & MARK_INCOME) w_add(dots, dot("income"));
        if (day->marks & MARK_EXPENSE) w_add(dots, dot("expense"));
        if (day->marks & MARK_CARD) w_add(dots, dot("card"));
        if (day->marks & MARK_GOAL) w_add(dots, dot("goal"));
        w_add(v, dots);
    }
    gtk_button_set_child(GTK_BUTTON(b), v);
    g_object_set_data(G_OBJECT(b), "day", GINT_TO_POINTER(d));
    g_signal_connect(b, "clicked", G_CALLBACK(on_cell), NULL);
    GtkGesture *rc = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(rc), GDK_BUTTON_SECONDARY);
    g_signal_connect(rc, "pressed", G_CALLBACK(on_cell_secondary), NULL);
    gtk_widget_add_controller(b, GTK_EVENT_CONTROLLER(rc));
    GtkGesture *lp = gtk_gesture_long_press_new();
    g_signal_connect(lp, "pressed", G_CALLBACK(on_cell_long), NULL);
    gtk_widget_add_controller(b, GTK_EVENT_CONTROLLER(lp));
    /* leitor de tela: o dia como frase completa ("6 de outubro, terça-feira, 1 lançamento, …") */
    cell_describe(b, d, day, sel);
    C.cells[day_dom(d) - 1] = b;
    return b;
}

/* ---------------------------------------------------------------- mês */

static GtkWidget *round_btn(const char *icon, const char *tip, FinFn fn, gpointer data) {
    GtkWidget *b = w_button(NULL, icon, "fin-round", fn, data, NULL);
    gtk_widget_set_tooltip_text(b, tip);
    gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, tip, -1);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}

static GtkWidget *legend_item(GtkWidget *mark, const char *text) {
    GtkWidget *b = w_hbox(5);
    w_add(b, mark);
    w_add(b, w_label(text, "fin-muted caption"));
    return b;
}

static GtkWidget *month_card(const CalMonth *m) {
    Ym ym = m->ym;
    GtkWidget *c = w_card(NULL);
    gtk_widget_set_valign(c, GTK_ALIGN_START);
    g_autofree char *title = cal_month_title(ym);
    g_autofree char *aria = g_strdup_printf("Calendário de %s", title);
    gtk_accessible_update_property(GTK_ACCESSIBLE(c), GTK_ACCESSIBLE_PROPERTY_LABEL, aria, -1);

    GtkWidget *head = w_hbox(8);
    w_add(head, round_btn("chevron-left", "Mês anterior (Page Up)", shift_month, GINT_TO_POINTER(-1)));
    GtkWidget *mid = w_vbox(0);
    gtk_widget_set_hexpand(mid, TRUE);
    gtk_widget_set_valign(mid, GTK_ALIGN_CENTER);
    GtkWidget *tl = w_label(title, "fin-title");
    gtk_label_set_xalign(GTK_LABEL(tl), 0.5f);
    w_add(mid, tl);
    if (ym != day_ym(APP->today)) {
        GtkWidget *back = w_button("Voltar para hoje", NULL, "flat fin-link", go_today, NULL, NULL);
        gtk_widget_set_halign(back, GTK_ALIGN_CENTER);
        w_add(mid, back);
    }
    w_add(head, mid);
    w_add(head, round_btn("chevron-right", "Próximo mês (Page Down)", shift_month, GINT_TO_POINTER(1)));
    w_add(c, head);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(grid), APP->layout == LAYOUT_NARROW ? 2 : 6);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_widget_set_margin_top(grid, 6);
    for (int i = 0; i < 7; i++) {
        GtkWidget *h = w_label(CAL_WEEK_HEADER[i], "fin-muted caption heading");
        gtk_label_set_xalign(GTK_LABEL(h), 0.5f);
        gtk_accessible_update_state(GTK_ACCESSIBLE(h), GTK_ACCESSIBLE_STATE_HIDDEN, TRUE, -1);
        gtk_grid_attach(GTK_GRID(grid), h, i, 0, 1, 1);
    }
    Day cells[42];
    int n = cal_cells(ym, cells);
    memset(C.cells, 0, sizeof C.cells);
    for (int i = 0; i < n; i++) {
        if (cells[i] == DAY_NONE) continue;
        gtk_grid_attach(GTK_GRID(grid), day_cell(cells[i], cal_get(m, cells[i])), i % 7, 1 + i / 7, 1, 1);
    }
    w_add(c, grid);

    GtkWidget *legend = w_hbox(14);
    gtk_widget_set_margin_top(legend, 8);
    gtk_widget_set_halign(legend, GTK_ALIGN_CENTER);
    gtk_accessible_update_state(GTK_ACCESSIBLE(legend), GTK_ACCESSIBLE_STATE_HIDDEN, TRUE, -1);
    w_add(legend, legend_item(dot("income"), "Receita"));
    w_add(legend, legend_item(dot("expense"), "Despesa"));
    w_add(legend, legend_item(dot("card"), "Cartão"));
    if (feature_visible(APP->state, FEATURE_GOALS)) w_add(legend, legend_item(dot("goal"), "Meta"));
    GtkWidget *wi = w_icon("warning", 13);
    gtk_widget_add_css_class(wi, "fin-red");
    w_add(legend, legend_item(wi, "Em atraso"));
    w_add(c, legend);
    w_add(c, w_label_wrap("Clique num dia para ver os lançamentos. Clique de novo no dia escolhido, dê dois cliques ou use o botão direito para lançar nessa data.",
                          "fin-muted caption"));
    return c;
}

/* o saldo no fim do mês (previsto, se ele ainda não acabou) e o que entra e sai nele */
static GtkWidget *month_totals(const CalMonth *m) {
    Cents inc, exp;
    cal_totals(m, &inc, &exp);
    Day last = ym_last(m->ym);
    gboolean past = last < APP->today;
    Cents end = past ? balance_on(APP->state, last) : forecast_at(APP->state, last, APP->today);
    GtkWidget *v = w_vbox(12);
    gtk_widget_add_css_class(v, "fin-over");
    gtk_accessible_update_property(GTK_ACCESSIBLE(v), GTK_ACCESSIBLE_PROPERTY_LABEL, "Totais do mês", -1);
    g_autofree char *ev = app_money(end), *vi = app_money(inc), *ve = app_money(exp), *vr = app_money(inc - exp);
    GtkWidget *giant = w_giant(past ? "Saldo no fim do mês" : "Previsto no fim do mês", ev, NULL, APP->layout == LAYOUT_XWIDE ? 58 : 48, FALSE);
    if (end < 0) gtk_widget_add_css_class(giant, "fin-red");
    w_add(v, giant);
    GtkWidget *row = w_hbox(10);
    gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
    w_add(row, w_stat("arrow-upward", "green", "Entradas", vi, NULL));
    w_add(row, w_stat("arrow-downward", "red", "Saídas", ve, NULL));
    w_add(v, row);
    /* aportes ainda não feitos: já descontados do previsto, fora de Saídas porque não são lançamentos */
    Cents planned = goals_planned(APP->state, m->ym, APP->today);
    if (planned > 0 && feature_visible(APP->state, FEATURE_GOALS)) {
        g_autofree char *vp = app_money(planned);
        w_add(v, w_stat("flag", "gold", "Falta guardar nas metas", vp, NULL));
    }
    w_add(v, w_stat("swap-horiz", inc - exp < 0 ? "red" : "accent", "Resultado", vr, NULL));
    return v;
}

/* ---------------------------------------------------------------- dia escolhido */

static void on_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer u) {
    (void)box; (void)u;
    GtkWidget *child = gtk_list_box_row_get_child(row);
    const char *card = g_object_get_data(G_OBJECT(child), "card");
    if (card) { editor_pay_invoice(card); return; }
    tx_row_activate(child);
}

/* fatura em aberto que vence no dia: abre "Pagar fatura" */
static GtkWidget *invoice_row(const InvoiceDue *i) {
    GtkWidget *row = w_hbox(12);
    gtk_widget_add_css_class(row, "fin-row");
    w_add(row, w_icon_tile("credit-card", "purple", FALSE));
    GtkWidget *t = w_vbox(0);
    gtk_widget_set_hexpand(t, TRUE);
    g_autofree char *title = g_strdup_printf("Fatura %s", i->card_name);
    w_add(t, w_label(title, "fin-item"));
    w_add(t, w_label(i->overdue ? "Atrasada · em aberto" : "Vence neste dia · clique para pagar", i->overdue ? "fin-late caption" : "fin-muted caption"));
    w_add(row, t);
    g_autofree char *v = app_money(i->amount);
    g_autofree char *vs = g_strdup_printf("− %s", v);
    GtkWidget *vl = w_label(vs, "fin-money");
    gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_NONE);
    w_add(row, vl);
    g_object_set_data_full(G_OBJECT(row), "card", g_strdup(i->card_id), g_free);
    gtk_widget_set_tooltip_text(row, "Pagar fatura");
    return row;
}

/* lançamentos e faturas do dia */
static GtkWidget *day_list(const CalDay *day) {
    GtkWidget *list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(list, "fin-list");
    g_signal_connect(list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    guint n = day->txs->len + day->invoices->len;
    for (guint i = 0; i < n; i++) {
        GtkWidget *r = gtk_list_box_row_new();
        if (i) gtk_widget_add_css_class(r, "fin-next");
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(r), i < day->txs->len ? tx_row_compact(day->txs->pdata[i])
                                                                          : invoice_row(&g_array_index(day->invoices, InvoiceDue, i - day->txs->len)));
        gtk_list_box_append(GTK_LIST_BOX(list), r);
    }
    return list;
}

static GtkWidget *day_box(Day d, const CalDay *day) {
    Day today = APP->today;
    GtkWidget *c = w_card(NULL);
    gtk_accessible_update_property(GTK_ACCESSIBLE(c), GTK_ACCESSIBLE_PROPERTY_LABEL, "Lançamentos do dia", -1);
    int n = day ? cal_day_count(day) : 0;
    GtkWidget *t = w_vbox(0);
    w_add(t, w_label(d == today ? "Hoje" : d < today ? "Dia escolhido" : "Previsto", "fin-muted caption"));
    g_autofree char *title = cal_day_title(d, today);
    w_add(t, w_title(title));
    w_add(c, t);
    if (!n) w_add(c, w_label_wrap("Nada neste dia. Use Receita ou Despesa para lançar algo com esta data.", "fin-muted"));
    else {
        GString *sub = g_string_new(NULL);
        g_string_printf(sub, n == 1 ? "%d lançamento" : "%d lançamentos", n);
        if (!app_hidden() && (day->income || day->expense)) {
            Cents net = cal_day_shown(day);
            char buf[40];
            g_string_append_printf(sub, " · resultado das movimentações deste dia %s%s", net > 0 ? "+ " : net < 0 ? "− " : "", money_format(net < 0 ? -net : net, buf));
        }
        w_add(c, w_label_wrap(sub->str, "fin-muted caption"));
        g_string_free(sub, TRUE);
        w_add(c, day_list(day));
    }
    if (d >= today) {
        Cents f = forecast_at(APP->state, d, today);
        w_add(c, w_sep());
        GtkWidget *r = w_hbox(8);
        gtk_widget_set_margin_top(r, 6);
        GtkWidget *l = w_label("Saldo previsto ao fim do dia", NULL);
        gtk_widget_set_hexpand(l, TRUE);
        w_add(r, l);
        w_add(r, w_money(f, f < 0 ? "fin-red" : NULL));
        w_add(c, r);
    }
    GtkWidget *btns = w_hbox(8);
    gtk_box_set_homogeneous(GTK_BOX(btns), TRUE);
    gtk_widget_set_margin_top(btns, 6);
    w_add(btns, w_button("Receita", "arrow-upward", "fin-pill", new_income, GINT_TO_POINTER(d), NULL));
    w_add(btns, w_button("Despesa", "arrow-downward", "fin-ink", new_expense, GINT_TO_POINTER(d), NULL));
    w_add(c, btns);
    return c;
}

/* ---------------------------------------------------------------- montagem */

void page_calendar_refresh(void) {
    if (!C.built || !APP->state) return;
    Ym ym = cur_ym();
    g_autoptr(CalMonth) m = cal_build(APP->state, ym, APP->today);
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    gtk_orientable_set_orientation(GTK_ORIENTABLE(C.body), narrow ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
    /* janela estreita: o previsto e os totais vêm antes da grade; senão, no alto da coluna da direita */
    GtkWidget *home = narrow ? C.left : C.right;
    if (gtk_widget_get_parent(C.totals) != home) {
        g_object_ref(C.totals);
        if (gtk_widget_get_parent(C.totals)) gtk_box_remove(GTK_BOX(gtk_widget_get_parent(C.totals)), C.totals);
        gtk_box_prepend(GTK_BOX(home), C.totals);
        g_object_unref(C.totals);
    }
    gtk_widget_set_size_request(C.right, narrow ? -1 : APP->layout == LAYOUT_MEDIUM ? 320 : 380, -1);
    gtk_widget_set_hexpand(C.right, narrow);
    w_clear(C.totals);
    w_add(C.totals, month_totals(m));
    if (C.grid) gtk_box_remove(GTK_BOX(C.left), C.grid);
    C.grid = month_card(m);
    w_add(C.left, C.grid);
    fill_right(m);
}

static void fill_right(const CalMonth *m) {
    w_clear(C.day);
    Day sel = APP->cal_day != DAY_NONE && day_ym(APP->cal_day) == m->ym ? APP->cal_day : DAY_NONE;
    if (sel != DAY_NONE) w_add(C.day, day_box(sel, cal_get(m, sel)));
    else {
        GtkWidget *e = w_card(NULL);
        w_add(e, w_label_wrap("Clique num dia para ver os lançamentos dele.", "fin-muted"));
        w_add(C.day, e);
    }
}

/* Page Up / Page Down trocam de mês */
static gboolean on_key(GtkEventControllerKey *k, guint key, guint code, GdkModifierType st, gpointer u) {
    (void)k; (void)code; (void)st; (void)u;
    if (key == GDK_KEY_Page_Up) { shift_month(GINT_TO_POINTER(-1)); return TRUE; }
    if (key == GDK_KEY_Page_Down) { shift_month(GINT_TO_POINTER(1)); return TRUE; }
    return FALSE;
}

/* mostra o calendário no mês de [ym] (atalho "Ver no calendário" dos Relatórios) */
void app_open_calendar(Ym ym) {
    APP->cal_ym = ym;
    APP->cal_day = ym == day_ym(APP->today) ? APP->today : DAY_NONE;
    APP->moves_view = MOVES_CALENDAR;
    app_refresh_page(PAGE_MOVES);
    app_show_page(PAGE_MOVES);
}

GtkWidget *page_calendar_new(void) {
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 2400);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 2000);
    C.body = w_hbox(18);
    gtk_widget_set_margin_start(C.body, 24);
    gtk_widget_set_margin_end(C.body, 24);
    gtk_widget_set_margin_top(C.body, 12);
    gtk_widget_set_margin_bottom(C.body, 24);
    C.left = w_vbox(12);
    C.right = w_vbox(12);
    gtk_widget_set_hexpand(C.left, TRUE);
    g_object_ref_sink(C.totals = w_vbox(0));
    C.day = w_vbox(12);
    w_add(C.right, C.totals);
    w_add(C.right, C.day);
    GtkWidget *note = w_label_wrap("Inclui o que ainda está pendente, as faturas no dia do vencimento e, nos próximos meses, as recorrências previstas. Compras no cartão aparecem no dia, mas só contam na fatura.",
                                   "fin-sub caption");
    gtk_widget_set_margin_start(note, 6);
    gtk_widget_set_margin_end(note, 6);
    w_add(C.right, note);
    w_add(C.body, C.left);
    w_add(C.body, C.right);
    adw_clamp_set_child(ADW_CLAMP(clamp), C.body);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), clamp);
    GtkEventController *k = gtk_event_controller_key_new();
    g_signal_connect(k, "key-pressed", G_CALLBACK(on_key), NULL);
    gtk_widget_add_controller(sw, k);
    C.root = sw;
    C.built = TRUE;
    return sw;
}
