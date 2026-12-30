/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Meu dinheiro: o saldo das contas gigante, com o que fica livre depois das faturas em aberto; cada conta e
 * cada cartão (fatura, uso do limite, "Pagar fatura"); blocos de metas, limites, dívidas e compartilhadas, que levam
 * ao painel de cada um (ou criam o primeiro, quando não há nenhum); categorias e o atalho para o simulador.
 */
#include "core/assist.h"
#include "pages.h"
#include "core/features.h"
#include "core/debts.h"
#include "core/shared.h"
#include "widgets.h"
#include "core/finance.h"
#include <string.h>

static GtkWidget *body;
static gboolean cats_open = FALSE;

static char *dec0(double v) { return g_strdup_printf("%.0f", v); }

static void open_account(gpointer id) { editor_account(id); }
static void open_card(gpointer id) { editor_card(id); }
static void new_account(gpointer u) { (void)u; editor_account(NULL); }
static void new_transfer(gpointer u) { (void)u; editor_transfer(NULL); }
static void new_card(gpointer u) { (void)u; editor_card(NULL); }
static void open_pay(gpointer id) { editor_pay_invoice(id); }
static void open_limit(gpointer cat) { editor_limit(cat); }
static void new_limit(gpointer u) { (void)u; editor_limit(NULL); }
static void open_goal(gpointer id) { goal_sheet(id); }
static void new_goal(gpointer u) { (void)u; editor_goal(NULL); }
static void open_sim(gpointer u) { (void)u; simulator_open(); }

static GtkWidget *boxed(void) {
    GtkWidget *l = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(l), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(l, "boxed-list");
    return l;
}

static GtkWidget *manage_row(GtkWidget *list, const char *title, const char *subtitle, GtkWidget *btn) {
    GtkWidget *r = adw_action_row_new();
    g_autofree char *t = g_markup_escape_text(title, -1);
    g_autofree char *s = g_markup_escape_text(subtitle, -1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), t);
    adw_action_row_set_subtitle(ADW_ACTION_ROW(r), s);
    if (btn) { gtk_widget_set_valign(btn, GTK_ALIGN_CENTER); adw_action_row_add_suffix(ADW_ACTION_ROW(r), btn); }
    gtk_list_box_append(GTK_LIST_BOX(list), r);
    return r;
}

static GtkWidget *card_box(void) { return w_card(NULL); }

/* leva ao painel do assunto (o foco faz a página rolar até ele) */
static void go_panel(gpointer panel) { if (panel) gtk_widget_child_focus(panel, GTK_DIR_TAB_FORWARD); }

/* bloco de cor que abre [panel] ou, sem painel (nada cadastrado), chama [create] */
static GtkWidget *panel_tile(const char *icon, const char *tone, double fraction, const char *label, const char *value, const char *sub,
                             const char *tip, GtkWidget *panel, FinFn create) {
    return panel ? w_tile(icon, tone, fraction, label, value, sub, tip, go_panel, panel, NULL)
                 : w_tile(icon, tone, fraction, label, value, sub, tip, create, NULL, NULL);
}

/* ---------------------------------------------------------------- contas e cartões */

static void acc_clicked(GtkButton *b, gpointer u) { (void)u; open_account(g_object_get_data(G_OBJECT(b), "id")); }
/* quadro de uma conta: clicar edita */
static GtkWidget *account_stat(const Account *a) {
    Cents b = account_balance(APP->state, a);
    g_autofree char *v = app_money(b), *f = text_fold(a->name);
    gboolean savings = strstr(f, "poup") || strstr(f, "reserva") || strstr(f, "cofr");
    GtkWidget *in = w_stat(savings ? "savings" : "account-balance", b < 0 ? "red" : savings ? "green" : "accent", a->name, v, a->in_total ? NULL : "Fora do Saldo atual");
    gtk_widget_remove_css_class(in, "fin-inset");
    GtkWidget *btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "fin-inset");
    gtk_button_set_child(GTK_BUTTON(btn), in);
    g_autofree char *tip = g_strdup_printf("Editar a conta %s", a->name), *nm = g_strdup_printf("%s: %s%s", a->name, v, a->in_total ? "" : ", fora do Saldo atual");
    gtk_widget_set_tooltip_text(btn, tip);
    gtk_accessible_update_property(GTK_ACCESSIBLE(btn), GTK_ACCESSIBLE_PROPERTY_LABEL, nm, -1);
    g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(a->id), g_free);
    g_signal_connect(btn, "clicked", G_CALLBACK(acc_clicked), NULL);
    return btn;
}

/* bloco lilás de um cartão: a fatura atual, o uso do limite, as compras e o pagamento */
static GtkWidget *card_block(const Card *k) {
    CardStatus st;
    card_status(APP->state, k, APP->today, &st);
    const Invoice *cur = card_status_current(&st);
    Cents open = cur ? invoice_open(cur) : 0;
    double used = k->limit > 0 ? (double)st.used / k->limit : 0;
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    GtkWidget *c = w_vbox(10);
    gtk_widget_add_css_class(c, "fin-tile");
    gtk_widget_add_css_class(c, "purple");
    GtkWidget *row = w_box(narrow ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *left = w_hbox(14);
    gtk_widget_set_hexpand(left, TRUE);
    w_add(left, w_ring(used, "credit-card", used > 0.9 ? "red" : "purple", 58));
    GtkWidget *t = w_vbox(0);
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    g_autofree char *title = cur ? g_strdup_printf("%s · fatura de %s", k->name, br_month(cur->ym)) : g_strdup_printf("%s · sem fatura aberta", k->name);
    w_add(t, w_label(title, "fin-sub caption"));
    g_autofree char *v = app_money(open);
    GtkWidget *vl = gtk_label_new(v);
    gtk_widget_add_css_class(vl, "fin-value");
    w_add(t, w_fit(vl, 0));
    w_add(left, t);
    w_add(row, left);
    GtkWidget *btns = w_hbox(8);
    gtk_widget_set_valign(btns, GTK_ALIGN_CENTER);
    GtkWidget *see = w_button("Ver compras", NULL, "fin-pill", open_card, g_strdup(k->id), g_free);
    g_autofree char *stip = g_strdup_printf("Ver as compras por fatura do %s ou editar o cartão", k->name);
    gtk_widget_set_tooltip_text(see, stip);
    w_add(btns, see);
    if (open > 0) {
        GtkWidget *pay = w_button("Pagar fatura", NULL, "fin-ink", open_pay, g_strdup(k->id), g_free);
        g_autofree char *tip = g_strdup_printf("Pagar a fatura do %s", k->name);
        gtk_widget_set_tooltip_text(pay, tip);
        w_add(btns, pay);
    }
    w_add(row, btns);
    w_add(c, row);
    g_autofree char *avail = app_money(st.available);
    GString *s = g_string_new(NULL);
    if (k->limit > 0 && !app_hidden()) g_string_append_printf(s, "%d%% do limite · ", (int)(used * 100 + 0.5));
    g_string_append_printf(s, "disponível %s", avail);
    if (cur) {
        int d = (int)(cur->due - APP->today);
        char due[11];
        day_br(cur->due, due);
        if (!cur->closed) g_string_append_printf(s, " · fecha dia %d", day_dom(cur->close));
        if (d < 0) g_string_append_printf(s, " · venceu em %s", due);
        else if (d == 0) g_string_append(s, " · vence hoje");
        else if (d == 1) g_string_append(s, " · vence amanhã");
        else g_string_append_printf(s, " · vence em %.5s, em %d dias", due, d);
    }
    w_add(c, w_label_wrap(s->str, cur && open > 0 && cur->due < APP->today ? "fin-late caption" : "fin-sub caption"));
    g_string_free(s, TRUE);
    card_status_clear(&st);
    return c;
}

/* o saldo das contas gigante, as contas, os botões e os cartões */
static GtkWidget *wallet(void) {
    const AppState *s = APP->state;
    /* cartões ocultos em Recursos do app: só as contas aparecem (as faturas em aberto continuam no "Falta pagar") */
    gboolean cards = feature_visible(s, FEATURE_CARDS);
    Cents bal = current_balance(s), inv = 0;
    for (guint i = 0; i < s->cards->len; i++) {
        CardStatus st;
        card_status(s, s->cards->pdata[i], APP->today, &st);
        for (guint j = 0; j < st.invoices->len; j++) {
            Invoice *v = &g_array_index(st.invoices, Invoice, j);
            if (invoice_open(v) > 0 && (v->closed || (int)j == st.current)) inv += invoice_open(v);
        }
        card_status_clear(&st);
    }
    GtkWidget *c = w_vbox(14);
    gtk_widget_add_css_class(c, "fin-over");
    GtkWidget *top = w_vbox(0);
    g_autofree char *bv = app_money(bal), *fv = app_money(bal - inv), *iv = app_money(inv);
    Layout l = APP->layout;
    GtkWidget *giant = w_giant("Saldo das contas", bv, NULL, l == LAYOUT_XWIDE ? 84 : l == LAYOUT_WIDE ? 68 : l == LAYOUT_MEDIUM ? 60 : 50, FALSE);
    if (bal < 0) gtk_widget_add_css_class(giant, "fin-red");
    w_add(top, giant);
    GtkWidget *fl = w_sub_value("Livre depois das faturas em aberto:", fv);
    g_autofree char *ft = g_strdup_printf("Faturas em aberto: %s (a atual e as fechadas que ainda não foram pagas).", iv);
    gtk_widget_set_tooltip_text(fl, ft);
    w_add(top, fl);
    w_add(c, top);

    int cols = l == LAYOUT_XWIDE && s->accounts->len > 2 ? 3 : 2;
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(g), 10);
    gtk_grid_set_row_spacing(GTK_GRID(g), 10);
    int n = (int)s->accounts->len;
    for (int i = 0; i < n; i++) gtk_grid_attach(GTK_GRID(g), account_stat(s->accounts->pdata[i]), i % cols, i / cols, i == n - 1 ? cols - i % cols : 1, 1);
    w_add(c, g);

    GtkWidget *row = w_wrap(8);
    w_add(row, w_button("Adicionar conta", "add", "fin-white", new_account, NULL, NULL));
    /* transferência entre contas (Android 1.13): só faz sentido com duas contas ou mais */
    if (s->accounts->len >= 2) {
        GtkWidget *tr = w_button("Transferir", "swap-horiz", "fin-white", new_transfer, NULL, NULL);
        gtk_widget_set_tooltip_text(tr, "Transferir entre contas, sem contar como receita nem despesa");
        w_add(row, tr);
    }
    if (cards) w_add(row, w_button("Adicionar cartão", "add", "fin-white", new_card, NULL, NULL));
    w_add(c, row);
    if (cards && !s->cards->len) w_add(c, w_label_wrap("Sem cartão cadastrado. Você pode adicionar um para acompanhar faturas e vencimentos.", "fin-sub caption"));
    for (guint i = 0; cards && i < s->cards->len; i++) w_add(c, card_block(s->cards->pdata[i]));
    return c;
}

/* ---------------------------------------------------------------- limites */

static void limit_clicked(GtkButton *b, gpointer u) { (void)u; open_limit(g_object_get_data(G_OBJECT(b), "id")); }

static GtkWidget *limits(void) {
    const AppState *s = APP->state;
    if (!s->limits->len) return NULL;
    Ym ym = day_ym(APP->today);
    GtkWidget *c = card_box();
    w_add(c, w_card_head("Limites mensais", w_button("Adicionar limite", "add", "fin-pill", new_limit, NULL, NULL)));
    for (guint i = 0; i < s->limits->len; i++) {
        Limit *l = s->limits->pdata[i];
        Cents u = budget_usage(s, ym, l->category);
        double pct = l->value > 0 ? u * 100.0 / l->value : 0;
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        gtk_widget_set_tooltip_text(btn, "Editar limite");
        GtkWidget *item = w_vbox(5);
        GtkWidget *top = w_hbox(5);
        GtkWidget *name = w_label(l->category, "fin-item");
        gtk_widget_set_hexpand(name, TRUE);
        w_add(top, name);
        w_add(top, w_money(u, NULL));
        g_autofree char *lv = app_money(l->value), *of = g_strdup_printf("de %s", lv);
        w_add(top, w_label(of, "fin-muted"));
        w_add(item, top);
        w_add(item, w_level(pct / 100, u > l->value ? "over" : pct >= 80 ? "warn" : NULL));
        g_autofree char *p0 = dec0(pct);
        /* com "Ocultar valores" a porcentagem também some (revelaria a proporção) */
        g_autofree char *status = u > l->value ? g_strdup("Limite ultrapassado")
                                 : pct >= 100 ? g_strdup("Limite atingido")
                                 : app_hidden() ? g_strdup(pct >= 80 ? "Atenção: perto do limite" : "Dentro do limite")
                                 : pct >= 80 ? g_strdup_printf("Atenção: %s%% usado", p0)
                                             : g_strdup_printf("%s%% usado", p0);
        w_add(item, w_label(status, u > l->value ? "fin-late caption" : "fin-muted caption"));
        gtk_button_set_child(GTK_BUTTON(btn), item);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(l->category), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(limit_clicked), NULL);
        w_add(c, btn);
    }
    w_add(c, w_label_wrap("Inclui lançamentos pendentes deste mês.", "fin-muted caption"));
    return c;
}

/* ---------------------------------------------------------------- metas */

static void goal_clicked(GtkButton *b, gpointer u) { (void)u; open_goal(g_object_get_data(G_OBJECT(b), "id")); }

static GtkWidget *goals(void) {
    const AppState *s = APP->state;
    if (!s->goals->len) return NULL;
    GtkWidget *c = card_box();
    w_add(c, w_card_head("Metas", w_button("Criar meta", "add", "fin-pill", new_goal, NULL, NULL)));
    w_add(c, goals_month_block());
    for (guint i = 0; i < s->goals->len; i++) {
        Goal *g = s->goals->pdata[i];
        GoalPlan p = goal_plan_in(s, g, APP->today);
        double f = g->target > 0 ? MIN(1.0, (double)g->saved / g->target) : 0;
        if (i) w_add(c, w_sep());
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        gtk_widget_set_tooltip_text(btn, "Abrir a meta: guardar o mês, editar ou retirar valor");
        GtkWidget *row = w_hbox(14);
        w_add(row, w_ring(f, "flag", "orange", 50));
        GtkWidget *t = w_vbox(0);
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
        w_add(t, w_label(g->name, "fin-item"));
        g_autofree char *sv = app_money(g->saved), *tv = app_money(g->target);
        g_autofree char *m = g_markup_printf_escaped("<b>%s</b> de %s", sv, tv);
        GtkWidget *ml = w_label_wrap("", NULL);
        gtk_label_set_markup(GTK_LABEL(ml), m);
        w_add(t, ml);
        char d[11];
        GString *plan = g_string_new(NULL);
        if (g->deadline != DAY_NONE) g_string_append_printf(plan, "Até %s%s", day_br(g->deadline, d), p.past_due ? " · prazo vencido" : "");
        else g_string_append(plan, "Sem prazo");
        if (p.done) g_string_append(plan, " · meta atingida");
        else {
            if (p.has_needed) { g_autofree char *nm = app_money(p.needed); g_string_append_printf(plan, " · precisa de %s/mês", nm); }
            if (p.eta != YM_NONE) {
                g_autofree char *el = br_month_label(p.eta);
                g_string_append_printf(plan, " · termina em %s%s", el, p.late ? " (após o prazo)" : "");
            }
        }
        w_add(t, w_label_wrap(plan->str, "fin-muted caption"));
        g_string_free(plan, TRUE);
        w_add(row, t);
        if (!app_hidden()) {
            g_autofree char *pc = g_strdup_printf("%d%%", (int)(f * 100 + 0.5));
            GtkWidget *pl = w_label(pc, "fin-gold fin-strong");
            gtk_widget_set_valign(pl, GTK_ALIGN_START);
            w_add(row, pl);
        }
        gtk_button_set_child(GTK_BUTTON(btn), row);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(g->id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(goal_clicked), NULL);
        w_add(c, btn);
    }
    return c;
}

/* ---------------------------------------------------------------- dívidas (Android 1.18) */

static void new_debt(gpointer u) {
    (void)u;
    /* "Dívidas" é a categoria das parcelas de empréstimo e financiamento: cria se ainda não existir */
    if (!app_has_category(APP->state, KIND_EXPENSE, DEBT_CATEGORY)) {
        OpErr err = {0};
        if (ops_add_category(APP->state, KIND_EXPENSE, DEBT_CATEGORY, &err)) app_commit();
    }
    editor_tx_category(KIND_EXPENSE, DEBT_CATEGORY);
}

static void debt_clicked(GtkButton *b, gpointer u) { (void)u; editor_tx(KIND_EXPENSE, g_object_get_data(G_OBJECT(b), "id")); }

static GtkWidget *debts(void) {
    const AppState *s = APP->state;
    g_autoptr(GPtrArray) all = debts_list(s);
    if (!all->len) return NULL;
    GtkWidget *c = card_box();
    g_autofree char *sum = debts_summary(s, app_money);
    w_add(c, w_card_head("Dívidas", w_button("Nova dívida", "add", "fin-pill", new_debt, NULL, NULL)));
    w_add(c, w_label_wrap(sum ? sum : "Nenhuma dívida em aberto", "fin-muted caption"));
    for (guint i = 0; i < all->len; i++) {
        const Debt *d = all->pdata[i];
        const Tx *open = d->next ? d->next : d->parcels->pdata[d->parcels->len - 1];
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        if (i) w_add(c, w_sep());
        gtk_widget_set_tooltip_text(btn, d->next ? "Abrir a próxima parcela" : "Abrir a última parcela");
        GtkWidget *b = w_vbox(5);
        GtkWidget *top = w_hbox(8);
        GtkWidget *n = w_label(d->name, "fin-item");
        gtk_widget_set_hexpand(n, TRUE);
        gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END);
        w_add(top, n);
        if (!debt_done(d)) w_add(top, w_money(d->pending_total, NULL));
        w_add(b, top);
        w_add(b, w_level(d->total_count > 0 ? (double)d->paid_count / d->total_count : 0, debt_done(d) ? "green" : "red"));
        char dt[11];
        g_autofree char *v = d->next ? app_money(d->next->value) : NULL;
        g_autofree char *line = d->next ? g_strdup_printf("Próxima parcela: %s em %s · %d de %d pagas", v, day_br(d->next->date, dt), d->paid_count, d->total_count)
                                        : g_strdup_printf("Quitada · %d de %d parcelas pagas", d->paid_count, d->total_count);
        w_add(b, w_label_wrap(line, d->next && d->next->date < APP->today ? "fin-late caption" : "fin-muted caption"));
        gtk_button_set_child(GTK_BUTTON(btn), b);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(open->id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(debt_clicked), NULL);
        w_add(c, btn);
    }
    return c;
}

/* ---------------------------------------------------------------- despesas compartilhadas (Android 1.8) */

static void new_shared(gpointer u) { (void)u; editor_shared(NULL); }
static void open_shared_history(gpointer u) { (void)u; shared_history(); }
static void shared_clicked(GtkButton *b, gpointer u) { (void)u; shared_sheet(g_object_get_data(G_OBJECT(b), "id")); }

#define SHARED_SHOWN 6

static GtkWidget *shared_card(void) {
    const AppState *s = APP->state;
    if (!s->shared->len) return NULL;
    GtkWidget *c = card_box();
    Cents pend, rec;
    shared_totals(s, &pend, &rec);
    g_autofree char *mp = app_money(pend), *mr = app_money(rec);
    g_autofree char *sum = g_strdup_printf("Falta receber %s · recebido %s", mp, mr);
    w_add(c, w_card_head("Despesas compartilhadas", w_button("Nova", "add", "fin-pill", new_shared, NULL, NULL)));
    w_add(c, w_label_wrap(sum, "fin-muted caption"));
    g_autoptr(GPtrArray) list = shared_sorted(s);
    for (guint i = 0; i < MIN(list->len, (guint)SHARED_SHOWN); i++) {
        const SharedExpense *x = list->pdata[i];
        SharedSummary sm;
        shared_summary(x, &sm);
        SharedState st = shared_state(&sm);
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        if (i) w_add(c, w_sep());
        gtk_widget_set_tooltip_text(btn, "Ver quem deve e registrar pagamentos");
        GtkWidget *row = w_hbox(12);
        w_add(row, w_icon_tile(st == SHARED_SETTLED ? "check" : "group", "green", FALSE));
        GtkWidget *t = w_vbox(0);
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
        GtkWidget *n = w_label(x->name, "fin-item");
        gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END);
        w_add(t, n);
        char dt[11];
        g_autofree char *sub = g_strdup_printf("%s · %u pessoas · %s", day_br(x->date, dt), x->people->len, shared_state_label(st));
        w_add(t, w_label(sub, "fin-muted caption"));
        w_add(row, t);
        GtkWidget *mv = w_money(st == SHARED_SETTLED ? x->total : shared_pending(&sm), st == SHARED_SETTLED ? "fin-muted" : NULL);
        gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
        w_add(row, mv);
        shared_summary_clear(&sm);
        gtk_button_set_child(GTK_BUTTON(btn), row);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(x->id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(shared_clicked), NULL);
        w_add(c, btn);
    }
    /* histórico completo, com busca e situação */
    g_autofree char *more = list->len > SHARED_SHOWN ? g_strdup_printf("Ver todas (%u)", list->len) : g_strdup("Buscar no histórico");
    GtkWidget *ml = w_more_link(more, open_shared_history, NULL, NULL);
    gtk_widget_set_halign(ml, GTK_ALIGN_START);
    w_add(c, ml);
    return c;
}

/* ---------------------------------------------------------------- simulador */

static GtkWidget *simulate(void) {
    GtkWidget *c = card_box();
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    GtkWidget *row = w_box(narrow ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 14);
    GtkWidget *left = w_hbox(14);
    gtk_widget_set_hexpand(left, TRUE);
    w_add(left, w_icon_tile("science", "gray", TRUE));
    GtkWidget *t = w_vbox(1);
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    w_add(t, w_label("E se…?", "fin-strong"));
    w_add(t, w_label_wrap("Teste uma compra, uma mudança na renda, uma economia ou a quitação de uma dívida sem alterar seus dados.", "fin-muted caption"));
    w_add(left, t);
    w_add(row, left);
    GtkWidget *b = w_button("Abrir simulação", NULL, "fin-ink", open_sim, NULL, NULL);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    if (narrow) gtk_widget_set_halign(b, GTK_ALIGN_START);
    w_add(row, b);
    w_add(c, row);
    return c;
}

/* ---------------------------------------------------------------- blocos: metas, limites, dívidas e compartilhadas */

static GtkWidget *tiles(GtkWidget *gl, GtkWidget *lim, GtkWidget *dbt, GtkWidget *shr, int cols) {
    const AppState *s = APP->state;
    GtkWidget *t[4];
    int n = 0;
    if (feature_visible(s, FEATURE_GOALS)) {
        Cents saved = 0, target = 0;
        for (guint i = 0; i < s->goals->len; i++) { const Goal *g = s->goals->pdata[i]; saved += g->saved; target += g->target; }
        g_autofree char *v = app_money(saved), *l = g_strdup_printf("Metas · %u", s->goals->len);
        t[n++] = gl ? panel_tile("flag", "orange", target > 0 ? MIN(1.0, (double)saved / target) : 0, l, v, "guardados", "Ver as metas", gl, NULL)
                    : panel_tile("flag", "orange", -1, "Metas", "Criar uma meta", "viagem, reserva ou compra",
                                 "Uma meta ajuda a acompanhar um objetivo, como uma viagem ou uma reserva.", NULL, new_goal);
    }
    if (feature_visible(s, FEATURE_LIMITS)) {
        Cents left = 0, used = 0, total = 0;
        gboolean over = FALSE;
        for (guint i = 0; i < s->limits->len; i++) {
            const Limit *k = s->limits->pdata[i];
            Cents u = budget_usage(s, day_ym(APP->today), k->category);
            used += MIN(u, k->value);
            total += k->value;
            left += MAX(0, k->value - u);
            if (u > k->value) over = TRUE;
        }
        g_autofree char *v = app_money(left), *l = g_strdup_printf("Limites · %u", s->limits->len);
        t[n++] = lim ? panel_tile("speed", "blue", total > 0 ? (double)used / total : 0, l, v, over ? "livres; um limite passou" : "livres neste mês", "Ver os limites mensais", lim, NULL)
                     : panel_tile("speed", "blue", -1, "Limites", "Definir um limite", "quanto gastar por categoria",
                                  "Defina quanto deseja gastar por categoria para acompanhar seus gastos do mês.", NULL, new_limit);
    }
    if (feature_visible(s, FEATURE_DEBTS)) {
        g_autoptr(GPtrArray) all = debts_list(s);
        Cents owed = 0;
        int open = 0;
        for (guint i = 0; i < all->len; i++) if (!debt_done((Debt *)all->pdata[i])) { open++; owed += ((Debt *)all->pdata[i])->pending_total; }
        g_autofree char *v = open ? app_money(owed) : g_strdup("Nenhuma"), *l = open ? g_strdup_printf("Dívidas · %d", open) : g_strdup("Dívidas");
        t[n++] = panel_tile("request-quote", "red", -1, l, v, open ? "a pagar" : "em aberto",
                            dbt ? "Ver as dívidas" : "Empréstimos e financiamentos em parcelas aparecem aqui. Ao lançar uma parcela, use a categoria Dívidas.",
                            dbt, new_debt);
    }
    if (feature_visible(s, FEATURE_SHARED)) {
        Cents pend, rec;
        shared_totals(s, &pend, &rec);
        g_autofree char *v = shr ? app_money(pend) : g_strdup("Dividir");
        t[n++] = panel_tile("group", "green", -1, "Compartilhadas", v, shr ? "falta receber" : "e ver quem já pagou",
                            shr ? "Ver as despesas compartilhadas" : "Pagou a conta para mais gente? Registre a parte de cada um e marque quem já devolveu. Não mexe no saldo das contas.",
                            shr, new_shared);
    }
    if (!n) return NULL;
    cols = MIN(cols, n);
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_row_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(g), 12);
    gtk_grid_set_row_spacing(GTK_GRID(g), 12);
    for (int i = 0; i < n; i++) gtk_grid_attach(GTK_GRID(g), t[i], i % cols, i / cols, i == n - 1 ? cols - i % cols : 1, 1);
    return g;
}

/* ---------------------------------------------------------------- categorias (minimizadas por padrão) */

static GtkWidget *new_cat_entry, *new_cat_kind;
static guint new_cat_kind_sel = 0; /* mantém Despesa/Receita depois de adicionar */

static void add_category(gpointer u) {
    (void)u;
    OpErr e;
    new_cat_kind_sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(new_cat_kind));
    Kind k = new_cat_kind_sel == 1 ? KIND_INCOME : KIND_EXPENSE;
    if (!ops_add_category(APP->state, k, gtk_editable_get_text(GTK_EDITABLE(new_cat_entry)), &e)) { dlg_notice(e.title, e.msg); return; }
    app_commit();
    app_toast("Categoria adicionada");
}

typedef struct { Kind kind; char *name; } CatRef;
static void cat_ref_free(gpointer p) { CatRef *c = p; g_free(c->name); g_free(c); }
static CatRef *cat_ref(Kind k, const char *n) { CatRef *c = g_new0(CatRef, 1); c->kind = k; c->name = g_strdup(n); return c; }

static void do_rename(const char *name, gpointer p) {
    CatRef *c = p;
    OpErr e;
    if (!ops_rename_category(APP->state, c->kind, c->name, name, &e)) { dlg_notice(e.title, e.msg); return; }
    app_commit();
}

static void rename_cat(gpointer p) {
    CatRef *c = p;
    g_autofree char *msg = g_strdup_printf("Lançamentos, recorrências e limites de “%s” passam a usar o novo nome.", c->name);
    dlg_input("Renomear categoria", msg, "Novo nome", c->name, FALSE, do_rename, cat_ref(c->kind, c->name), cat_ref_free);
}

static void do_delete_cat(gpointer p) {
    CatRef *c = p;
    ops_delete_category(APP->state, c->kind, c->name);
    app_commit();
}

static void delete_cat(gpointer p) {
    CatRef *c = p;
    OpErr e;
    if (!ops_check_delete_category(APP->state, c->kind, c->name, &e)) { dlg_notice(e.title, e.msg); return; }
    int used = ops_category_use_count(APP->state, c->kind, c->name);
    g_autofree char *msg = used > 0 ? (used == 1 ? g_strdup_printf("Excluir “%s” da lista? 1 lançamento antigo continuará com essa categoria no histórico.", c->name)
                                    : g_strdup_printf("Excluir “%s” da lista? %d lançamentos antigos continuarão com essa categoria no histórico.", c->name, used))
                                    : g_strdup_printf("Excluir a categoria “%s”?", c->name);
    dlg_confirm("Excluir categoria", msg, "Excluir", TRUE, do_delete_cat, cat_ref(c->kind, c->name), cat_ref_free);
}

static void toggle_cats(gpointer u) { (void)u; cats_open = !cats_open; page_money_refresh(); }

static GtkWidget *categories(void) {
    const AppState *s = APP->state;
    GtkWidget *c = card_box();
    GtkWidget *tg = w_button(cats_open ? "Concluir" : "Gerenciar", cats_open ? "check" : "edit", "fin-pill", toggle_cats, NULL, NULL);
    gtk_widget_set_tooltip_text(tg, cats_open ? "Voltar às categorias" : "Adicionar, renomear ou excluir categorias");
    gtk_accessible_update_state(GTK_ACCESSIBLE(tg), GTK_ACCESSIBLE_STATE_EXPANDED, cats_open, -1);
    g_autofree char *csub = g_strdup_printf("%u de despesa · %u de receita", s->cats[KIND_EXPENSE]->len, s->cats[KIND_INCOME]->len);
    w_add(c, w_card_head("Categorias", tg));
    w_add(c, w_label(csub, "fin-muted caption"));
    if (!cats_open) {
        /* pílulas com a cor e o ícone usados nas listas; clicar abre o gerenciamento */
        for (int k = 1; k >= 0; k--) {
            if (!s->cats[k]->len) continue;
            GtkWidget *fb = w_wrap(8);
            gtk_widget_set_margin_top(fb, 4);
            gtk_accessible_update_property(GTK_ACCESSIBLE(fb), GTK_ACCESSIBLE_PROPERTY_LABEL, k == KIND_EXPENSE ? "Categorias de despesa" : "Categorias de receita", -1);
            for (guint i = 0; i < s->cats[k]->len; i++) {
                const char *cat = s->cats[k]->pdata[i];
                GtkWidget *b = gtk_button_new();
                gtk_widget_add_css_class(b, "fin-cat-tile");
                GtkWidget *box = w_hbox(8);
                w_add(box, w_category_glyph(cat));
                w_add(box, w_label(cat, NULL));
                gtk_button_set_child(GTK_BUTTON(b), box);
                gtk_widget_set_tooltip_text(b, "Gerenciar categorias");
                g_signal_connect_swapped(b, "clicked", G_CALLBACK(toggle_cats), NULL);
                w_add(fb, b);
            }
            w_add(c, fb);
        }
        return c;
    }
    GtkWidget *row = w_hbox(8);
    new_cat_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(new_cat_entry), "Nova categoria");
    gtk_entry_set_max_length(GTK_ENTRY(new_cat_entry), 40);
    gtk_widget_set_hexpand(new_cat_entry, TRUE);
    static const char *const kinds[] = {"Despesa", "Receita", NULL};
    new_cat_kind = gtk_drop_down_new_from_strings(kinds);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(new_cat_kind), new_cat_kind_sel);
    GtkWidget *add = w_button("Adicionar categoria", "add", "suggested-action", add_category, NULL, NULL);
    g_signal_connect_swapped(new_cat_entry, "activate", G_CALLBACK(add_category), NULL);
    w_add(row, new_cat_entry);
    w_add(row, new_cat_kind);
    w_add(row, add);
    w_add(c, row);
    for (int k = 1; k >= 0; k--) {
        GtkWidget *eb = w_eyebrow(k == KIND_EXPENSE ? "Despesas" : "Receitas");
        gtk_widget_set_margin_top(eb, 8);
        w_add(c, eb);
        GtkWidget *list = boxed();
        for (guint i = 0; i < s->cats[k]->len; i++) {
            const char *cat = s->cats[k]->pdata[i];
            GtkWidget *r = manage_row(list, cat, k == KIND_EXPENSE ? "Despesa" : "Receita", w_pill("Renomear", rename_cat, cat_ref((Kind)k, cat), cat_ref_free));
            adw_action_row_add_prefix(ADW_ACTION_ROW(r), w_category_glyph(cat));
            GtkWidget *del = w_button("Excluir", NULL, "fin-pill danger", delete_cat, cat_ref((Kind)k, cat), cat_ref_free);
            gtk_widget_set_valign(del, GTK_ALIGN_CENTER);
            adw_action_row_add_suffix(ADW_ACTION_ROW(r), del);
        }
        w_add(c, list);
    }
    return c;
}

/* ---------------------------------------------------------------- montagem */

void page_money_refresh(void) {
    if (!body || !APP->state) return;
    w_clear(body);
    const AppState *s = APP->state;
    Layout l = APP->layout;
    GtkWidget *head = w_page_head("Meu dinheiro", "Contas, cartões e seus planos em um só lugar.", NULL);
    gtk_widget_add_css_class(head, "fin-over");
    w_add(body, head);
    /* recursos ocultos e assuntos sem nada cadastrado não têm painel */
    GtkWidget *lim = feature_visible(s, FEATURE_LIMITS) ? limits() : NULL, *gl = feature_visible(s, FEATURE_GOALS) ? goals() : NULL;
    GtkWidget *dbt = feature_visible(s, FEATURE_DEBTS) ? debts() : NULL, *shr = feature_visible(s, FEATURE_SHARED) ? shared_card() : NULL;
    GtkWidget *wal = wallet(), *tl = tiles(gl, lim, dbt, shr, l == LAYOUT_MEDIUM ? 4 : 2);
    GtkWidget *panels[] = {lim, gl, dbt, shr};
    if (l >= LAYOUT_WIDE && tl) {
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(g), 18);
        gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
        gtk_widget_set_vexpand(g, FALSE);
        gtk_widget_set_valign(tl, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(g), wal, 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(g), tl, 1, 0, 1, 1);
        w_add(body, g);
    } else {
        w_add(body, wal);
        w_add(body, tl);
    }
    /* os painéis que existem, lado a lado, sem lacunas; o último de uma linha incompleta ocupa o que sobra */
    int n = 0, cols = l == LAYOUT_NARROW ? 1 : 2;
    for (guint i = 0; i < G_N_ELEMENTS(panels); i++) if (panels[i]) panels[n++] = panels[i];
    if (l == LAYOUT_XWIDE && n > 2) cols = MIN(n, 4);
    if (n) {
        GtkWidget *g = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(g), 18);
        gtk_grid_set_row_spacing(GTK_GRID(g), 18);
        gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
        gtk_widget_set_vexpand(g, FALSE);
        for (int i = 0; i < n; i++) {
            gtk_widget_set_valign(panels[i], GTK_ALIGN_FILL);
            gtk_grid_attach(GTK_GRID(g), panels[i], i % cols, i / cols, i == n - 1 ? cols - i % cols : 1, 1);
        }
        w_add(body, g);
    }
    w_add(body, categories());
    if (feature_visible(s, FEATURE_SIMULATOR)) w_add(body, simulate());
}

GtkWidget *page_money_new(void) {
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 2400);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 2000);
    body = w_vbox(18);
    gtk_widget_set_margin_start(body, 24);
    gtk_widget_set_margin_end(body, 24);
    gtk_widget_set_margin_top(body, 6);
    gtk_widget_set_margin_bottom(body, 32);
    adw_clamp_set_child(ADW_CLAMP(clamp), body);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), clamp);
    return sw;
}
