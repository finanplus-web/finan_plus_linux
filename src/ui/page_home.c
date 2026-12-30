/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Início: o saldo atual gigante com o previsto, o que entrou, saiu e falta no mês, a conta atrasada com
 * "Já paguei", os próximos vencimentos, os blocos de fatura, limite e metas, a evolução do saldo, o assistente,
 * receitas × despesas, onde foi o dinheiro e os últimos lançamentos. Em janelas bem largas são três colunas;
 * cada painel vazio explica o que aparece ali, em vez de sumir.
 */
#include "pages.h"
#include "core/features.h"
#include "charts.h"
#include "theme.h"
#include "widgets.h"
#include "core/finance.h"
#include "core/goals.h"
#include "core/period.h"
#include <math.h>
#include <string.h>

static GtkWidget *body;

/* "37,5" — número com vírgula */
static char *dec(double v, int places) {
    char *s = g_strdup_printf("%.*f", places, v);
    for (char *p = s; *p; p++) if (*p == '.') *p = ',';
    return s;
}

static void open_pending(gpointer u) { (void)u; app_open_moves_pending(); }
static void open_pay(gpointer id) { editor_pay_invoice(id); }
static void open_tx(gpointer id) { Tx *t = app_tx(APP->state, id); if (t) editor_tx(t->kind, id); }

/* "12 de janeiro" */
static char *day_long(Day d) {
    int y, m, dd;
    day_to_ymd(d, &y, &m, &dd);
    return g_strdup_printf("%d de %s", dd, br_month(day_ym(d)));
}

static GtkWidget *grid_new(void);
static void go_money_page(gpointer u) { (void)u; app_show_page(PAGE_MONEY); }

/* o saldo gigante e o que entrou, saiu e falta no mês */
static GtkWidget *hero(double px) {
    /* contas isoladas (SALDO-ISOLADO.md) ficam fora do saldo, do previsto e das pendências */
    g_autoptr(AppState) view = home_view(APP->state);
    const AppState *s = view;
    Ym ym = day_ym(APP->today);
    Flow f = month_flow(APP->state, ym);
    Pending pend = period_month_pending(s, ym, APP->today);
    /* atrasos de meses anteriores entram no previsto; somados aqui, os quadros fecham com ele */
    Pending late = period_overdue_before(s, ym, APP->today);
    pend.to_receive += late.to_receive;
    pend.to_pay += late.to_pay;
    Cents bal = current_balance(s), fut = forecast_at(s, ym_last(ym), APP->today), goals = goals_planned(s, ym, APP->today);
    GtkWidget *c = w_vbox(0);
    gtk_widget_add_css_class(c, "fin-over");

    char until[11];
    day_br(ym_last(ym), until);
    g_autofree char *bt = app_money(bal), *ft = app_money(fut);
    GtkWidget *giant = w_giant("Saldo atual", bt, NULL, px, FALSE);
    if (bal < 0) gtk_widget_add_css_class(giant, "fin-red");
    g_autofree char *accs = s->accounts->len == 1 ? g_strdup("Soma da sua conta, só com o que já foi pago ou recebido.")
                                                  : g_strdup_printf("Soma de %u contas, só com o que já foi pago ou recebido.", s->accounts->len);
    gtk_widget_set_tooltip_text(giant, accs);
    w_add(c, giant);
    g_autofree char *fl = g_strdup_printf("Previsto em %.5s:", until);
    GtkWidget *fw = w_sub_value(fl, ft);
    /* como o previsto foi calculado (com a conta só quando ela fecha com os números da tela) */
    if (!app_hidden() && (pend.to_receive > 0 || pend.to_pay > 0 || goals > 0) && bal + pend.to_receive - pend.to_pay - goals == fut) {
        g_autofree char *b0 = money_fmt(bal), *b1 = money_fmt(pend.to_receive), *b2 = money_fmt(pend.to_pay);
        g_autofree char *b3 = goals > 0 ? money_fmt(goals) : NULL;
        g_autofree char *ex = g_strdup_printf("Hoje %s + %s a receber − %s a pagar%s%s%s", b0, b1, b2, b3 ? " − " : "", b3 ? b3 : "", b3 ? " para as metas" : "");
        gtk_widget_set_tooltip_text(fw, ex);
    } else gtk_widget_set_tooltip_text(fw, "Considera valores pendentes, faturas, recorrências e o que falta guardar nas metas até esta data.");
    w_add(c, fw);

    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(g), 10);
    gtk_grid_set_row_spacing(GTK_GRID(g), 10);
    gtk_widget_set_margin_top(g, 16);
    g_autofree char *v1 = app_money(f.income), *v2 = app_money(f.expense), *v3 = app_money(pend.to_receive), *v4 = app_money(pend.to_pay);
    /* "Ocultar valores" também oculta as porcentagens; sem receita no mês não há porcentagem */
    g_autofree char *used = f.income > 0 && !app_hidden() ? dec(f.expense * 100.0 / f.income, 0) : NULL;
    g_autofree char *gl = used ? g_strdup_printf("Gastos · %s%% do que entrou", used) : g_strdup("Gastos");
    GtkWidget *a = w_stat("arrow-upward", "green", "Recebidos", v1, NULL), *b = w_stat("arrow-downward", "red", gl, v2, NULL);
    gtk_widget_set_tooltip_text(a, "Receitas já recebidas neste mês");
    gtk_widget_set_tooltip_text(b, used ? gl : "Despesas já pagas neste mês");
    GtkWidget *d = w_stat("payments", "green", "Falta receber", v3, NULL), *e = w_stat("receipt-long", "red", "Falta pagar", v4, NULL);
    gtk_widget_set_tooltip_text(d, "Receitas pendentes até o fim do mês");
    gtk_widget_set_tooltip_text(e, "Contas e faturas em aberto até o fim do mês");
    gtk_grid_attach(GTK_GRID(g), a, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g), b, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g), d, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(g), e, 1, 1, 1, 1);
    w_add(c, g);
    /* o dinheiro das contas isoladas não some da vista */
    int iso_n = 0;
    Cents iso = isolated_balance(APP->state, &iso_n);
    if (iso_n > 0) {
        g_autofree char *iv = app_money(iso), *il = g_strdup_printf(iso_n == 1 ? "%s em %d conta fora do saldo" : "%s em %d contas fora do saldo", iv, iso_n);
        GtkWidget *row = w_hbox(10), *t = w_label_wrap(il, "fin-sub"), *b = w_button(NULL, NULL, "fin-inset", go_money_page, NULL, NULL);
        gtk_widget_set_hexpand(t, TRUE);
        w_add(row, w_icon_fill("savings", 20));
        w_add(row, t);
        w_add(row, w_icon("chevron-right", 18));
        gtk_button_set_child(GTK_BUTTON(b), row);
        gtk_widget_set_margin_top(b, 10);
        gtk_widget_set_tooltip_text(b, "Ver as contas em Meu dinheiro");
        w_add(c, b);
    }
    if (!app_hidden() && (late.to_pay > 0 || late.to_receive > 0)) {
        g_autofree char *lp = money_fmt(late.to_pay), *lr = money_fmt(late.to_receive);
        g_autofree char *lt = late.to_pay > 0 && late.to_receive > 0
            ? g_strdup_printf("Inclui atrasos de meses anteriores: %s a receber e %s a pagar.", lr, lp)
            : late.to_pay > 0 ? g_strdup_printf("Inclui %s em atraso de meses anteriores.", lp)
                              : g_strdup_printf("Inclui %s a receber de meses anteriores.", lr);
        GtkWidget *l = w_label_wrap(lt, "fin-sub caption");
        gtk_widget_set_margin_top(l, 8);
        w_add(c, l);
    }
    return c;
}

/* a conta vencida há mais tempo, com o botão que resolve; NULL se nada está atrasado */
static GtkWidget *overdue_card(void) {
    g_autoptr(GPtrArray) r = upcoming_dues(APP->state, APP->today, 100);
    guint late = 0;
    while (late < r->len && ((Reminder *)r->pdata[late])->date < APP->today) late++;
    if (!late) return NULL;
    const Reminder *m = r->pdata[0];
    gboolean inv = m->type == REMINDER_INVOICE_DUE;
    GtkWidget *c = w_card(NULL);
    GtkWidget *row = w_hbox(12);
    GtkWidget *t = w_vbox(0);
    gtk_widget_set_hexpand(t, TRUE);
    g_autofree char *d = day_long(m->date);
    g_autofree char *when = g_strdup_printf("Venceu em %s", d);
    w_add(t, w_label(when, "fin-late caption"));
    w_add(t, w_label(m->title, "fin-value"));
    w_add(t, w_label(NULL, NULL));
    g_autofree char *v = app_money(m->amount);
    gtk_label_set_text(GTK_LABEL(gtk_widget_get_last_child(t)), v);
    w_add(row, t);
    GtkWidget *b = w_button(inv ? "Pagar fatura" : "Já paguei", NULL, "fin-ink", inv ? open_pay : tx_toggle_paid, g_strdup(m->ref_id), g_free);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    g_autofree char *tip = inv ? g_strdup_printf("Pagar a %s", m->title) : g_strdup_printf("Marcar “%s” como pago", m->title);
    gtk_widget_set_tooltip_text(b, tip);
    w_add(row, b);
    w_add(c, row);
    if (late > 1) {
        g_autofree char *more = late == 2 ? g_strdup("Mais 1 conta atrasada") : g_strdup_printf("Mais %u contas atrasadas", late - 1);
        w_add(c, w_more_link(more, open_pending, NULL, NULL));
    }
    return c;
}

/* ---------------------------------------------------------------- blocos: fatura, limite e metas */

static void go_money(gpointer u) { (void)u; app_show_page(PAGE_MONEY); }
static void new_goal(gpointer u) { (void)u; editor_goal(NULL); }
static void new_limit(gpointer u) { (void)u; editor_limit(NULL); }
static void open_goal(gpointer id) { goal_sheet(id); }
static void open_limit(gpointer cat) { editor_limit(cat); }

static char *due_in(Day d) {
    int n = (int)(d - APP->today);
    return n < 0 ? g_strdup("venceu") : n == 0 ? g_strdup("vence hoje") : n == 1 ? g_strdup("vence amanhã") : g_strdup_printf("vence em %d dias", n);
}

static GtkWidget *tiles(int cols) {
    const AppState *s = APP->state;
    GtkWidget *t[4];
    int n = 0;
    /* a fatura que vence primeiro */
    const Card *best = NULL;
    CardStatus bs = {0};
    Invoice bi = {0};
    for (guint i = 0; i < s->cards->len; i++) {
        const Card *k = s->cards->pdata[i];
        CardStatus st;
        card_status(s, k, APP->today, &st);
        const Invoice *cur = card_status_current(&st);
        if (cur && invoice_open(cur) > 0 && (!best || cur->due < bi.due)) { best = k; bi = *cur; bs.used = st.used; }
        card_status_clear(&st);
    }
    if (best) {
        g_autofree char *l = g_strdup_printf("Fatura %s", best->name), *v = app_money(invoice_open(&bi)), *sub = due_in(bi.due);
        g_autofree char *tip = app_hidden() || best->limit <= 0 ? g_strdup("Pagar fatura")
                                            : g_strdup_printf("Pagar fatura. %d%% do limite do cartão em uso", (int)floor(bs.used * 100.0 / best->limit + 0.5));
        t[n++] = w_tile("credit-card", "purple", best->limit > 0 ? (double)bs.used / best->limit : -1, l, v, sub, tip, open_pay, g_strdup(best->id), g_free);
    }
    /* o limite de gasto mais perto de acabar */
    if (feature_visible(s, FEATURE_LIMITS)) {
        const Limit *lm = NULL;
        double worst = -1;
        Cents lu = 0;
        for (guint i = 0; i < s->limits->len; i++) {
            const Limit *l = s->limits->pdata[i];
            Cents u = budget_usage(s, day_ym(APP->today), l->category);
            double k = l->value > 0 ? (double)u / l->value : 0;
            if (k > worst) { worst = k; lm = l; lu = u; }
        }
        if (lm) {
            gboolean over = lu > lm->value;
            g_autofree char *m = app_money(over ? lu - lm->value : lm->value - lu);
            g_autofree char *sub = over ? g_strdup_printf("passou %s", m) : g_strdup_printf("%s livres", m);
            t[n++] = w_tile("speed", over ? "red" : "blue", worst, "Limite", lm->category, sub, "Editar limite", open_limit, g_strdup(lm->category), g_free);
        } else t[n++] = w_tile("speed", "blue", -1, "Limites", "Definir um limite", "o app avisa quando estiver perto", "Quanto gastar por categoria em cada mês", new_limit, NULL, NULL);
    }
    if (feature_visible(s, FEATURE_GOALS)) {
        if (!s->goals->len) t[n++] = w_tile("flag", "orange", -1, "Metas", "Criar uma meta", "viagem, reserva ou compra", "Juntar dinheiro para um objetivo", new_goal, NULL, NULL);
        for (guint i = 0; i < s->goals->len && n < 4; i++) {
            const Goal *g = s->goals->pdata[i];
            Cents left = MAX(0, g->target - g->saved);
            g_autofree char *v = left > 0 ? app_money(left) : g_strdup("Completa");
            t[n++] = w_tile("flag", "orange", g->target > 0 ? MIN(1.0, (double)g->saved / g->target) : 0, g->name, v, left > 0 ? "para completar" : "meta alcançada",
                            "Abrir a meta: guardar o mês, editar ou retirar valor", open_goal, g_strdup(g->id), g_free);
        }
    }
    if (!n) return NULL;
    cols = MIN(cols, n);
    GtkWidget *box = w_vbox(6);
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(g), 14);
    gtk_grid_set_row_spacing(GTK_GRID(g), 14);
    for (int i = 0; i < n; i++) gtk_grid_attach(GTK_GRID(g), t[i], i % cols, i / cols, i == n - 1 ? cols - i % cols : 1, 1);
    w_add(box, g);
    int shown_goals = 0;
    for (guint i = 0; i < s->goals->len; i++) shown_goals++;
    if (s->limits->len > 1 || shown_goals > 2 || s->cards->len > 1) {
        GtkWidget *more = w_more_link("Ver tudo em Meu dinheiro", go_money, NULL, NULL);
        w_add(box, more);
    }
    return box;
}

/* ---------------------------------------------------------------- assistente no Início */

static void dismiss_tip(gpointer id) {
    prefs_dismiss_tip(APP->prefs, id);
    prefs_save(APP->prefs, NULL);
    app_refresh_page(PAGE_HOME);
    app_refresh_page(PAGE_ASSIST);
    app_toast("Dica dispensada. Você pode trazê-la de volta no Assistente.");
}

typedef struct { char *query; Day from, to; } OpenMoves;
static void open_moves_free(gpointer p) { OpenMoves *o = p; g_free(o->query); g_free(o); }
static void open_moves(gpointer p) { OpenMoves *o = p; app_open_moves(o->query, o->from, o->to, -1); }

GtkWidget *tip_item(const Insight *t, gboolean dismissible);
GtkWidget *tip_item(const Insight *t, gboolean dismissible) {
    GtkWidget *b = w_vbox(3);
    gtk_widget_add_css_class(b, "fin-tip");
    w_add(b, w_label_wrap(insight_type_label(t->type), "fin-sub caption"));
    w_add(b, w_label_wrap(t->title, "fin-strong"));
    w_add(b, w_label_wrap(t->text, "fin-sub"));
    GtkWidget *row = w_wrap(14), *why = NULL;
    w_add(row, w_why_link(t->why, &why));
    if (t->query || t->from != DAY_NONE) {
        OpenMoves *o = g_new0(OpenMoves, 1);
        o->query = g_strdup(t->query);
        o->from = t->from;
        o->to = t->to;
        w_add(row, w_button("Ver lançamentos", NULL, "flat fin-link", open_moves, o, open_moves_free));
    }
    if (dismissible) w_add(row, w_button("Dispensar", NULL, "flat fin-link", dismiss_tip, g_strdup(t->id), g_free));
    gtk_widget_set_margin_top(row, 2);
    w_add(b, row);
    w_add(b, why);
    return b;
}

static void go_assist(gpointer u) { (void)u; app_show_page(PAGE_ASSIST); }
static void go_ask(gpointer u) { (void)u; app_show_page(PAGE_ASSIST); page_assist_focus_question(); }

/* Cartão compacto: as 2 frases mais úteis do mês (MonthReport.highlights), a dica principal e um link só.
 * O resumo completo, o "Por quê?" e as perguntas ficam na tela Assistente. */
static GtkWidget *assistant_card(void) {
    Prefs *pr = APP->prefs;
    if (!pr->assist_tips && !pr->assist_ask) return NULL;
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Assistente", w_label("neste computador", "fin-muted caption")));
    int visible = 0;
    if (pr->assist_tips) {
        MonthReport *r = insights_report(APP->state, APP->today, app_money_fmt());
        GPtrArray *lines = r->highlights->len ? r->highlights : r->lines;
        guint n = r->highlights->len ? lines->len : MIN(1u, lines->len);
        for (guint i = 0; i < n; i++) {
            w_add(c, w_label_wrap(lines->pdata[i], NULL));
        }
        month_report_free(r);
        g_autoptr(GPtrArray) tips = insights_tips(APP->state, APP->today, app_money_fmt());
        for (guint i = 0; i < tips->len; i++) {
            Insight *t = tips->pdata[i];
            if (prefs_tip_dismissed(pr, t->id)) continue;
            if (visible == 0) w_add(c, tip_item(t, TRUE)); /* só a dica principal */
            visible++;
        }
    } else {
        w_add(c, w_label_wrap("Pergunte sobre seus gastos.", NULL));
    }
    g_autofree char *l = !pr->assist_tips ? g_strdup("Perguntar")
                         : visible > 1   ? g_strdup_printf("Ver as %d dicas", visible)
                                         : g_strdup("Abrir assistente");
    GtkWidget *link = w_more_link(l, pr->assist_tips ? go_assist : go_ask, NULL, NULL);
    gtk_widget_set_tooltip_text(link, pr->assist_tips ? "Resumo completo, dicas e perguntas" : "Perguntar ao assistente (Ctrl+K)");
    w_add(c, link);
    return c;
}

/* ---------------------------------------------------------------- próximos vencimentos */

static void due_pay_clicked(GtkButton *b, gpointer u) { (void)u; open_pay(g_object_get_data(G_OBJECT(b), "id")); }
static void due_tx_clicked(GtkButton *b, gpointer u) { (void)u; open_tx(g_object_get_data(G_OBJECT(b), "id")); }

/* "12 de janeiro · em 13 dias", "Hoje", "Amanhã" ou "Venceu em 6 de dezembro" */
static char *when_text(Day d) {
    g_autofree char *l = day_long(d);
    int n = (int)(d - APP->today);
    if (n < 0) return g_strdup_printf("Venceu em %s", l);
    if (n == 0) return g_strdup_printf("%s · hoje", l);
    if (n == 1) return g_strdup_printf("%s · amanhã", l);
    return n <= 31 ? g_strdup_printf("%s · em %d dias", l, n) : g_strdup(l);
}

/* valor com sinal ("+ R$ 10,00" / "− R$ 10,00") */
static GtkWidget *signed_money(Cents v, gboolean income) {
    g_autofree char *m = app_money(v);
    g_autofree char *t = g_strdup_printf("%s %s", income ? "+" : "−", m);
    GtkWidget *l = w_label(t, income ? "fin-money fin-green" : "fin-money");
    gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_NONE);
    gtk_label_set_xalign(GTK_LABEL(l), 1);
    return l;
}

/* "Guardar nas metas", com o que ainda falta neste mês */
static void due_goals(GtkWidget *list, Cents v, Day end) {
    if (gtk_widget_get_first_child(list)) w_add(list, w_sep());
    GtkWidget *btn = w_button(NULL, NULL, "fin-line", go_money_page, NULL, NULL), *row = w_hbox(12), *t = w_vbox(0);
    gtk_widget_set_tooltip_text(btn, "Ver as metas em Meu dinheiro");
    w_add(row, w_icon_tile("flag", "orange", FALSE));
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    g_autofree char *when = when_text(end);
    w_add(t, w_label("Guardar nas metas", "fin-item"));
    w_add(t, w_label(when, "fin-muted caption"));
    w_add(row, t);
    GtkWidget *mv = w_money(v, NULL);
    gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
    w_add(row, mv);
    gtk_button_set_child(GTK_BUTTON(btn), row);
    w_add(list, btn);
}

static GtkWidget *due_card(int limit) {
    const AppState *s = APP->state;
    GtkWidget *c = w_card(NULL);
    g_autoptr(GPtrArray) r = upcoming_dues(s, APP->today, limit + 1);
    /* a mais atrasada já tem o próprio painel, com "Já paguei" */
    if (r->len && ((Reminder *)r->pdata[0])->date < APP->today) g_ptr_array_remove_index(r, 0);
    else if ((int)r->len > limit) g_ptr_array_remove_index(r, r->len - 1);
    /* o que falta guardar nas metas entra na ordem do dia, no fim do mês */
    Day month_end = ym_last(day_ym(APP->today));
    Cents goals = 0;
    if (feature_visible(s, FEATURE_GOALS)) { g_autoptr(AppState) view = home_view(s); goals = goals_planned(view, day_ym(APP->today), APP->today); }
    w_add(c, w_card_head("Próximos vencimentos", r->len ? w_more_link("Ver todos", open_pending, NULL, NULL) : NULL));
    if (!r->len && goals <= 0) {
        GtkWidget *row = w_hbox(12);
        gtk_widget_set_margin_top(row, 4);
        w_add(row, w_icon_tile("check", "green", FALSE));
        GtkWidget *t = w_vbox(1);
        w_add(t, w_label("Nenhum pagamento pendente", "fin-item"));
        w_add(t, w_label_wrap("Quando houver uma conta ou fatura, ela aparecerá aqui.", "fin-muted caption"));
        w_add(row, t);
        w_add(c, row);
        return c;
    }
    GtkWidget *list = w_vbox(0);
    for (guint i = 0; i < r->len; i++) {
        Reminder *m = r->pdata[i];
        gboolean late = m->date < APP->today, inv = m->type == REMINDER_INVOICE_DUE, income = m->type == REMINDER_INCOME_DUE;
        if (goals > 0 && m->date > month_end) { due_goals(list, goals, month_end); goals = 0; }
        if (gtk_widget_get_first_child(list)) w_add(list, w_sep());
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        char d[11];
        g_autofree char *tip = g_strdup_printf("%s · %s %s", inv ? "Pagar fatura" : "Abrir lançamento", late ? "venceu em" : "vence em", day_br(m->date, d));
        gtk_widget_set_tooltip_text(btn, tip);
        const Tx *tx = inv ? NULL : app_tx(s, m->ref_id);
        const char *ic = inv ? "credit-card" : tx ? category_icon(tx->category) : NULL;
        GtkWidget *row = w_hbox(12);
        w_add(row, w_icon_tile(ic ? ic : "receipt-long", inv || !tx ? "purple" : category_color(tx->category), FALSE));
        GtkWidget *tl = w_vbox(0);
        gtk_widget_set_hexpand(tl, TRUE);
        gtk_widget_set_valign(tl, GTK_ALIGN_CENTER);
        w_add(tl, w_label(m->title, "fin-item"));
        g_autofree char *when = when_text(m->date);
        w_add(tl, w_label(when, late ? "fin-late caption" : "fin-muted caption"));
        w_add(row, tl);
        GtkWidget *mv = income ? signed_money(m->amount, TRUE) : w_money(m->amount, NULL);
        gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
        w_add(row, mv);
        gtk_button_set_child(GTK_BUTTON(btn), row);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(m->ref_id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(inv ? due_pay_clicked : due_tx_clicked), NULL);
        w_add(list, btn);
    }
    if (goals > 0) due_goals(list, goals, month_end);
    w_add(c, list);
    return c;
}

/* ---------------------------------------------------------------- evolução do saldo no mês */

static GtkWidget *balance_card(void) {
    g_autoptr(AppState) view = home_view(APP->state);
    const AppState *s = view;
    Ym ym = day_ym(APP->today);
    Day first = ym_first(ym), last = ym_last(ym);
    int n = (int)(last - first) + 1, solid = (int)(APP->today - first);
    Cents *v = g_new0(Cents, n);
    balance_series(s, first, APP->today, v);
    /* depois de hoje: o saldo previsto de cada dia (pendências, faturas e recorrências até ele) */
    for (int i = solid + 1; i < n; i++) v[i] = forecast_at(s, first + i, APP->today);
    const char *labels[31] = {0};
    char lb[4][4];
    int marks[4] = {0, 9, 19, n - 1};
    for (int k = 0; k < 4; k++) { g_snprintf(lb[k], sizeof lb[k], "%02d", marks[k] + 1); labels[marks[k]] = lb[k]; }
    const char *mname = br_month(ym);
    GtkWidget *c = w_card(NULL);
    g_autofree char *sub = g_strdup_printf("Dia a dia · %s", mname);
    GtkWidget *subl = w_label(sub, "fin-muted caption");
    w_add(c, w_card_head("Evolução do saldo", subl));
    g_autofree char *b0 = money_fmt(v[0]), *b1 = money_fmt(v[solid]), *b2 = money_fmt(v[n - 1]);
    g_autofree char *desc = app_hidden() ? g_strdup("Gráfico do saldo dia a dia (valores ocultos).")
                                         : g_strdup_printf("Saldo dia a dia em %s: começou em %s, hoje está em %s e a previsão para o fim do mês é %s.",
                                                           mname, b0, b1, b2);
    gboolean flat = TRUE;
    for (int i = 0; i < n; i++) if (v[i] != 0) flat = FALSE;
    if (flat) {
        /* sem saldo nem movimento: um texto no lugar de uma linha reta no zero */
        w_add(c, w_label_wrap("O gráfico aparece quando houver saldo nas contas ou lançamentos pagos neste mês.", "fin-muted"));
        g_free(v);
        return c;
    }
    w_add(c, chart_line_new(v, n, solid, labels, 210, desc));
    w_add(c, w_label(solid < n - 1 ? "Linha cheia: realizado. Tracejada: previsto até o fim do mês." : "Saldo realizado em cada dia do mês.",
                     "fin-muted caption"));
    g_free(v);
    return c;
}

/* ---------------------------------------------------------------- receitas × despesas */

static GtkWidget *flows_card(int months) {
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Receitas × Despesas", w_label("Realizado por mês", "fin-muted caption")));
    Ym yms[12];
    Flow fl[12];
    Ym cur = day_ym(APP->today);
    gboolean any = FALSE;
    GString *desc = g_string_new("Receitas e despesas realizadas por mês. ");
    for (int i = 0; i < months; i++) {
        yms[i] = cur - (months - 1) + i;
        fl[i] = month_flow(APP->state, yms[i]);
        if (fl[i].income || fl[i].expense) any = TRUE;
        g_autofree char *my = br_month_year(yms[i]);
        if (!app_hidden()) {
            g_autofree char *a = money_fmt(fl[i].income), *b = money_fmt(fl[i].expense);
            g_string_append_printf(desc, "%s: receitas %s, despesas %s; ", my, a, b);
        }
    }
    if (!any) {
        w_add(c, w_label_wrap("Aparece quando houver receitas ou despesas pagas nos últimos meses.", "fin-muted"));
        g_string_free(desc, TRUE);
        return c;
    }
    w_add(c, chart_month_bars_new(yms, fl, months, 200, desc->str));
    g_string_free(desc, TRUE);
    GtkWidget *leg = w_hbox(14);
    GtkWidget *a = w_icon_label("arrow-upward", "Receitas", "fin-green caption"), *b = w_icon_label("arrow-downward", "Despesas", "fin-red caption");
    w_add(leg, a);
    w_add(leg, b);
    w_add(c, leg);
    return c;
}

/* ---------------------------------------------------------------- onde foi o dinheiro */

static void go_reports(gpointer u) { (void)u; app_show_page(PAGE_REPORTS); }

static GtkWidget *spend_card(void) {
    Ym ym = day_ym(APP->today);
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Onde foi o dinheiro", w_more_link("Resumo", go_reports, NULL, NULL)));
    g_autoptr(GPtrArray) cats = category_totals(APP->state, ym_first(ym), ym_last(ym));
    Cents max = 0;
    for (guint i = 0; i < cats->len; i++) max = MAX(max, ((CatTotal *)cats->pdata[i])->value);
    if (!cats->len) {
        w_add(c, w_label_wrap("Ainda não há despesas pagas neste mês. As categorias em que você mais gasta aparecem aqui.", "fin-muted"));
        return c;
    }
    int n = (int)MIN(cats->len, 5u);
    const char *names[5];
    guint32 colors[5];
    for (int i = 0; i < n; i++) names[i] = ((CatTotal *)cats->pdata[i])->name;
    category_bar_colors(theme_palette(), names, n, colors);
    for (int i = 0; i < n; i++) {
        CatTotal *ct = cats->pdata[i];
        GtkWidget *item = w_vbox(5);
        gtk_widget_set_margin_top(item, 6);
        gtk_widget_set_margin_bottom(item, 2);
        GtkWidget *top = w_hbox(8);
        GtkWidget *nl = w_label(ct->name, NULL);
        gtk_widget_set_hexpand(nl, TRUE);
        w_add(top, nl);
        w_add(top, w_money(ct->value, NULL));
        w_add(item, top);
        w_add(item, w_bar(max > 0 ? (double)ct->value / max : 0, colors[i]));
        w_add(c, item);
    }
    return c;
}

/* ---------------------------------------------------------------- últimos lançamentos */

static void go_moves(gpointer u) { (void)u; app_show_page(PAGE_MOVES); }
static void recent_clicked(GtkButton *b, gpointer u) { (void)u; open_tx(g_object_get_data(G_OBJECT(b), "id")); }

static gint cmp_recent(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    if (x->date != y->date) return x->date < y->date ? 1 : -1;
    return strcmp(y->id, x->id);
}

static GtkWidget *recent_card(int cols, int count) {
    const AppState *s = APP->state;
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Últimos lançamentos", s->txs->len ? w_more_link("Ver todos", go_moves, NULL, NULL) : NULL));
    g_autoptr(GPtrArray) all = g_ptr_array_new();
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->date <= APP->today && tx_is_flow(t)) g_ptr_array_add(all, t);
    }
    g_ptr_array_sort(all, cmp_recent);
    if (!all->len) {
        w_add(c, w_label_wrap("Nada lançado ainda. Use “Despesa” ou “Receita” no topo da janela (Ctrl+N).", "fin-muted"));
        return c;
    }
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(g), 28);
    gtk_grid_set_row_spacing(GTK_GRID(g), 0);
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    guint n = MIN(all->len, (guint)count);
    for (guint i = 0; i < n; i++) {
        Tx *t = all->pdata[i];
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-line");
        gtk_widget_set_tooltip_text(btn, "Abrir lançamento");
        GtkWidget *row = w_hbox(12);
        w_add(row, w_icon_tile(category_icon(t->category) ? category_icon(t->category) : "more-horiz", category_color(t->category), FALSE));
        GtkWidget *tx = w_vbox(1);
        gtk_widget_set_hexpand(tx, TRUE);
        w_add(tx, w_label(t->desc, "fin-item"));
        char d[11];
        g_autofree char *sub = g_strdup_printf("%s · %s%s", t->category, day_br(t->date, d), t->paid || tx_is_card(t) ? "" : " · pendente");
        w_add(tx, w_label(sub, "fin-muted caption"));
        w_add(row, tx);
        GtkWidget *mv = signed_money(t->value, t->kind == KIND_INCOME);
        gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
        w_add(row, mv);
        gtk_button_set_child(GTK_BUTTON(btn), row);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(t->id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(recent_clicked), NULL);
        GtkWidget *cell = w_vbox(0);
        if ((int)i >= cols) w_add(cell, w_sep());
        w_add(cell, btn);
        gtk_grid_attach(GTK_GRID(g), cell, (int)(i % cols), (int)(i / cols), 1, 1);
    }
    w_add(c, g);
    return c;
}

/* ---------------------------------------------------------------- montagem */

static GtkWidget *grid_new(void) {
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(g), 18);
    gtk_grid_set_row_spacing(GTK_GRID(g), 18);
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_widget_set_vexpand(g, FALSE); /* a altura é a do conteúdo, mesmo com sobra na janela */
    return g;
}

/* põe [w] na grade; os cartões de uma linha ficam com a mesma altura */
static void put(GtkWidget *g, GtkWidget *w, int col, int row, int span) {
    if (!w) return;
    gtk_widget_set_valign(w, GTK_ALIGN_FILL);
    gtk_grid_attach(GTK_GRID(g), w, col, row, span, 1);
}

void page_home_refresh(void) {
    if (!body || !APP->state) return;
    w_clear(body);
    Layout l = APP->layout;
    g_autofree char *dl = day_long(APP->today);
    static const char *const WEEK[] = {"Segunda", "Terça", "Quarta", "Quinta", "Sexta", "Sábado", "Domingo"};
    w_add(body, w_page_head(WEEK[day_weekday(APP->today) - 1], dl, NULL));
    GtkWidget *assist = feature_visible(APP->state, FEATURE_ASSISTANT) ? assistant_card() : NULL;
    GtkWidget *top = w_vbox(16);
    w_add(top, hero(l == LAYOUT_XWIDE ? 84 : l == LAYOUT_NARROW ? 50 : l == LAYOUT_MEDIUM ? 56 : 68));
    GtkWidget *od = overdue_card();
    if (od) { gtk_widget_set_valign(od, GTK_ALIGN_END); gtk_widget_set_vexpand(od, TRUE); }
    w_add(top, od);
    if (l == LAYOUT_NARROW) {
        GtkWidget *all[] = {top, tiles(2), due_card(3), assist, balance_card(), spend_card(), flows_card(4), recent_card(1, 5)};
        for (guint i = 0; i < G_N_ELEMENTS(all); i++) if (all[i]) { gtk_widget_set_valign(all[i], GTK_ALIGN_START); w_add(body, all[i]); }
        return;
    }
    if (l == LAYOUT_XWIDE) {
        /* três colunas (4, 3 e 3 décimos da largura) */
        GtkWidget *g = grid_new();
        put(g, top, 0, 0, 4);
        put(g, due_card(5), 4, 0, assist ? 3 : 6);
        put(g, assist, 7, 0, 3);
        w_add(body, g);
        w_add(body, tiles(4));
        g = grid_new();
        put(g, balance_card(), 0, 0, 4);
        put(g, flows_card(5), 4, 0, 3);
        put(g, spend_card(), 7, 0, 3);
        w_add(body, g);
        w_add(body, recent_card(3, 6));
        return;
    }
    /* duas colunas iguais */
    GtkWidget *g = grid_new();
    put(g, top, 0, 0, 1);
    put(g, due_card(5), 1, 0, 1);
    w_add(body, g);
    w_add(body, tiles(4));
    g = grid_new();
    put(g, balance_card(), 0, 0, assist ? 1 : 2);
    put(g, assist, 1, 0, 1);
    put(g, flows_card(5), 0, 1, 1);
    put(g, spend_card(), 1, 1, 1);
    w_add(body, g);
    w_add(body, recent_card(2, 6));
}

GtkWidget *page_home_new(void) {
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    /* o conteúdo usa a largura toda da janela (até 2400 px, para monitores ultralargos) */
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 2400);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 2000);
    body = w_vbox(18);
    gtk_widget_set_margin_start(body, 24);
    gtk_widget_set_margin_end(body, 24);
    gtk_widget_set_margin_top(body, 6);
    gtk_widget_set_margin_bottom(body, 28);
    adw_clamp_set_child(ADW_CLAMP(clamp), body);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), clamp);
    return sw;
}
