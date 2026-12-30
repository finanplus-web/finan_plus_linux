/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Metas mês a mês, previsto com metas, simulações salvas, antecipar parcelas e conta fora do Saldo atual: os mesmos
 * casos do app Android (GoalMonthsTest, TotalsTest, AnticipateTest e IsolatedAccountTest).
 */
#include "../src/core/assist.h"
#include "../src/core/backup.h"
#include "../src/core/finance.h"
#include "../src/core/goals.h"
#include "../src/core/period.h"
#include "../src/core/simulator.h"
#include <string.h>

static Day D(const char *s) { Day d; g_assert_true(day_parse_iso(s, &d)); return d; }
#define TODAY D("2026-12-30")
#define DEZ ym_make(2026, 12)

static AppState *base_with(Cents balance, gboolean outside) {
    AppState *s = app_state_new();
    ((Account *)s->accounts->pdata[0])->initial = balance;
    g_ptr_array_add(s->accounts, account_new("poup", "Poupança", 50000));
    Goal *g = goal_new("g", "Viagem", 800000, 310000, DAY_NONE, 60000);
    tx_set_str(&g->account, "main");
    g->outside = outside;
    g_ptr_array_add(s->goals, g);
    return s;
}
#define base() base_with(1000000, FALSE)
#define G(s) app_goal(s, "g")
#define MAIN(s) account_balance(s, app_account(s, "main"))
/* dois estados são iguais quando o backup deles é igual */
static void assert_same(const AppState *a, const AppState *b) {
    g_autofree char *x = backup_to_json(a, NULL), *y = backup_to_json(b, NULL);
    g_assert_cmpstr(x, ==, y);
}

static void test_mark(void) {
    g_autoptr(AppState) s = base(), o = base();
    OpErr e;
    g_assert_cmpint(goal_want(s, G(s), TODAY), ==, 60000);
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    g_assert_cmpint(G(s)->saved, ==, 370000);
    g_assert_cmpint(MAIN(s), ==, 940000);
    g_assert_cmpint(goal_want(s, G(s), TODAY), ==, 0);
    g_assert_cmpuint(s->txs->len, ==, 1);
    g_assert_true(tx_is_goal((Tx *)s->txs->pdata[0]));
    g_assert_cmpint(flow_of(s->txs).expense, ==, 0);
    g_assert_true(goal_month_undo(s, "g", DEZ, &e));
    assert_same(s, o);
}

static void test_eta(void) {
    g_autoptr(AppState) s = base(), p = base(), o = base();
    OpErr e;
    g_assert_cmpint(goal_plan_in(s, G(s), TODAY).eta, ==, ym_make(2027, 8));
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    g_assert_cmpint(goal_plan_in(s, G(s), TODAY).eta, ==, ym_make(2027, 8));
    goal_month_skip(p, "g", DEZ);
    g_assert_cmpint(goal_plan_in(p, G(p), TODAY).eta, ==, ym_make(2027, 9));
    g_assert_cmpint(goal_want(p, G(p), TODAY), ==, 0);
    g_assert_cmpint(goals_planned(p, DEZ, TODAY), ==, 0);
    g_assert_true(goal_month_undo(p, "g", DEZ, &e));
    assert_same(p, o);
}

static void test_partial(void) {
    g_autoptr(AppState) a = base(), b = base(), o = base();
    OpErr e;
    g_assert_true(goal_month_save(a, "g", DEZ, 38000, TODAY, TRUE, &e));
    g_assert_cmpint(G(a)->saved, ==, 348000);
    g_assert_cmpint(goal_want(a, G(a), TODAY), ==, 0);
    GoalGrid gr;
    goal_grid(a, G(a), TODAY, &gr);
    g_assert_cmpint(gr.cells[0].ym, ==, DEZ);
    g_assert_cmpint(gr.cells[0].state, ==, GOAL_DONE);
    g_assert_true(goal_month_save(b, "g", DEZ, 38000, TODAY, FALSE, &e));
    g_assert_cmpint(goal_want(b, G(b), TODAY), ==, 22000);
    /* excluir o lançamento também reabre o mês */
    g_autofree char *id = g_strdup(((Tx *)a->txs->pdata[0])->id);
    ops_delete_tx(a, id, FALSE);
    assert_same(a, o);
}

static void test_outside(void) {
    g_autoptr(AppState) s = base_with(1000000, TRUE), o = base_with(1000000, TRUE), in = base();
    OpErr e;
    g_assert_cmpint(goals_planned(s, DEZ, TODAY), ==, 0);
    g_assert_cmpint(goals_planned(in, DEZ, TODAY), ==, 60000);
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    g_assert_cmpint(G(s)->saved, ==, 370000);
    g_assert_cmpint(MAIN(s), ==, 1000000);
    g_assert_cmpuint(s->txs->len, ==, 0);
    g_assert_cmpint(goal_saved_in(s, G(s), DEZ), ==, 60000);
    g_assert_true(goal_month_undo(s, "g", DEZ, &e));
    assert_same(s, o);
}

static void test_past_month(void) {
    g_autoptr(AppState) s = base();
    OpErr e;
    g_assert_true(goal_month_save(s, "g", ym_make(2026, 11), 60000, TODAY, FALSE, &e));
    g_assert_cmpint(((Tx *)s->txs->pdata[0])->date, ==, D("2026-11-30"));
    GoalGrid g;
    goal_grid(s, G(s), TODAY, &g);
    g_assert_cmpint(g.cells[0].state, ==, GOAL_DONE);
    g_assert_cmpint(g.cells[1].state, ==, GOAL_CURRENT);
    g_assert_cmpint(g.done, ==, 1);
    g_assert_cmpint(g.left, ==, 8);
    g_assert_false(goal_month_save(s, "g", ym_make(2027, 1), 60000, TODAY, FALSE, &e));
}

static void test_edges(void) {
    g_autoptr(AppState) s = base();
    OpErr e;
    G(s)->saved = 790000;
    g_assert_cmpint(goal_want(s, G(s), TODAY), ==, 10000);
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    g_assert_cmpint(G(s)->saved, ==, 800000);
    g_assert_cmpint(((Tx *)s->txs->pdata[0])->value, ==, 10000);
    g_autoptr(AppState) b = app_state_copy(s);
    G(b)->saved = 5000;
    g_assert_false(goal_month_undo(b, "g", DEZ, &e));
    g_assert_true(ops_save_goal_ex(s, "g", "Viagem", "8000", "-50", DAY_NONE, "600", TRUE, "main", TODAY, &e));
    g_assert_false(goal_month_undo(s, "g", DEZ, &e));
}

static void bill(AppState *s, const char *id, const char *acc, Cents v, const char *d) {
    g_ptr_array_add(s->txs, tx_new(id, KIND_EXPENSE, v, D(d), id, "Outros", FALSE, acc, ""));
}

static void test_free(void) {
    g_autoptr(AppState) s = base_with(100000, FALSE);
    bill(s, "a", "main", 62000, "2026-12-31");
    bill(s, "atrasada", "main", 5000, "2026-11-10");
    bill(s, "p", "poup", 1000, "2026-12-31");
    bill(s, "janeiro", "main", 9000, "2027-01-05");
    g_assert_cmpint(goal_spare(s, "main", TODAY), ==, 33000);
    g_assert_cmpint(goal_spare(s, "poup", TODAY), ==, 49000);
    g_assert_cmpint(goal_spare_total(s, TODAY), ==, 150000 - 68000);
}

static void test_long_grid(void) {
    g_autoptr(AppState) s = base();
    G(s)->target = 10000000;
    G(s)->monthly = 10000;
    GoalGrid g;
    goal_grid(s, G(s), TODAY, &g);
    g_assert_cmpint(g.n, ==, GOAL_MAX_CELLS);
    g_assert_cmpint(g.left, ==, 969);
    g_assert_cmpint(g.more, ==, 969 - 24);
}

static void test_new_goal(void) {
    g_autoptr(AppState) a = base(), f = base();
    OpErr e;
    g_assert_true(ops_save_goal_full(a, NULL, "Carro", "5000", "300", DAY_NONE, "250", TRUE, "poup", TODAY, 0, &e));
    const Goal *g = a->goals->pdata[1];
    g_assert_cmpstr(g->account, ==, "poup");
    g_assert_cmpint(g->saved, ==, 30000);
    g_assert_cmpint(account_balance(a, app_account(a, "poup")), ==, 20000);
    g_assert_true(ops_save_goal_full(f, NULL, "Cofrinho", "5000", "300", DAY_NONE, "250", FALSE, NULL, TODAY, 1, &e));
    g = f->goals->pdata[1];
    g_assert_true(g->outside);
    g_assert_cmpint(g->saved, ==, 30000);
    g_assert_cmpuint(f->txs->len, ==, 0);
    g_assert_false(ops_save_goal_full(f, NULL, "X", "100", "300", DAY_NONE, "", TRUE, "main", TODAY, 0, &e));
    g_assert_cmpuint(f->goals->len, ==, 2);
}

/* previsto = saldo + a receber − a pagar − metas do mês; nos meses seguintes, desconta os aportes de cada um */
static void test_forecast(void) {
    g_autoptr(AppState) s = base();
    OpErr e;
    bill(s, "luz", "main", 20000, "2026-12-31");
    g_assert_cmpint(forecast_at(s, D("2026-12-31"), TODAY), ==, 1050000 - 20000 - 60000);
    g_assert_cmpint(forecast_at(s, TODAY, TODAY), ==, 1050000);
    g_assert_cmpint(forecast_at(s, D("2027-01-31"), TODAY), ==, 1050000 - 20000 - 120000);
    /* depois de guardar, o previsto é o mesmo: o valor já saiu do saldo e não é descontado de novo */
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    g_assert_cmpint(forecast_at(s, D("2026-12-31"), TODAY), ==, 1050000 - 20000 - 60000);
    /* o desconto para quando a meta termina */
    G(s)->saved = 790000;
    g_assert_cmpint(goals_planned(s, ym_make(2027, 1), TODAY), ==, 10000);
    g_assert_cmpint(goals_planned(s, ym_make(2027, 2), TODAY), ==, 0);
    g_assert_cmpint(goals_planned(s, ym_make(2026, 11), TODAY), ==, 0);
    Accumulated ac;
    accumulated_balance(s, D("2027-01-01"), D("2027-01-31"), TODAY, &ac);
    g_assert_cmpint(ac.closing, ==, ac.carried - 10000);
}

static void test_backup(void) {
    g_autoptr(AppState) s = base_with(1000000, TRUE);
    OpErr e;
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    goal_month_skip(s, "g", ym_make(2026, 11));
    g_assert_true(ops_save_simulation(s, NULL, "Computador", 0, 25000, 18, 450000, FALSE, TODAY, &e));
    ((Account *)s->accounts->pdata[1])->in_total = FALSE;
    g_autofree char *json = backup_to_json(s, NULL);
    g_assert_nonnull(strstr(json, "\"marks\":{\"2026-12\":600"));
    g_assert_nonnull(strstr(json, "\"closed\":[\"2026-11\"]"));
    g_assert_nonnull(strstr(json, "\"inTotal\":false"));
    g_autoptr(AppState) back = backup_parse(json, -1, NULL, NULL);
    g_assert_nonnull(back);
    assert_same(s, back);
    g_autoptr(AppState) copy = app_state_copy(s);
    assert_same(s, copy);
    /* sem nada disso, os campos nem aparecem, e um backup antigo abre com o padrão */
    g_autoptr(AppState) old = app_state_new();
    g_ptr_array_add(old->goals, goal_new("g", "G", 100, 0, DAY_NONE, 0));
    g_autofree char *oj = backup_to_json(old, NULL);
    static const char *const NEW[] = {"outside", "marks", "closed", "sims", "\"account\"", "inTotal"};
    for (guint i = 0; i < G_N_ELEMENTS(NEW); i++) g_assert_null(strstr(oj, NEW[i]));
    g_autoptr(AppState) op = backup_parse(oj, -1, NULL, NULL);
    g_assert_true(((Account *)op->accounts->pdata[0])->in_total);
    /* campos estranhos não derrubam a leitura */
    g_autoptr(AppState) bad = backup_parse("{\"txs\":[],\"goals\":[{\"id\":\"g\",\"name\":\"G\",\"target\":10,\"account\":\"x\",\"marks\":[1],"
        "\"closed\":{\"a\":1}},{\"id\":\"h\",\"name\":\"H\",\"target\":10,\"marks\":{\"2026-13\":5,\"2026-10\":-3,\"2026-09\":\"4\"},\"closed\":[3,\"2026-08\"]}],"
        "\"sims\":[7,{\"name\":\"\"},{\"name\":\"A\",\"per\":10,\"months\":0,\"target\":5,\"created\":\"2026-01-01\"}]}", -1, NULL, NULL);
    g_assert_nonnull(bad);
    g_assert_cmpstr(((Goal *)bad->goals->pdata[0])->account, ==, "");
    const Goal *h = bad->goals->pdata[1];
    g_assert_cmpuint(h->marks->len, ==, 1);
    g_assert_cmpint(goal_mark(h, ym_make(2026, 9)), ==, 400);
    g_assert_true(goal_closed(h, ym_make(2026, 8)));
    g_assert_cmpuint(bad->sims->len, ==, 0);
}

static void test_simulation(void) {
    g_autoptr(AppState) s = base(), o = base();
    OpErr e;
    g_assert_true(ops_save_simulation(s, NULL, "", 0, 250000, 12, 3000000, FALSE, TODAY, &e));
    Simulation *x = s->sims->pdata[0];
    g_assert_cmpstr(x->name, ==, "Guardar R$ 2.500,00 por mês");
    SimBase b = {500000, 280260, 3};
    SimFit f = sim_fit(b, x);
    g_assert_false(f.ok);
    g_assert_cmpint(f.missing, ==, 30260);
    g_assert_cmpint(f.alt, ==, 215000);
    g_assert_cmpint(f.alt_months, ==, 14);
    g_assert_true(ops_save_simulation(s, x->id, "Carro", 0, 200000, 15, 3000000, FALSE, TODAY, &e));
    g_assert_cmpuint(s->sims->len, ==, 1);
    g_assert_cmpstr(x->name, ==, "Carro");
    g_assert_true(sim_fit(b, x).ok);
    g_assert_false(ops_save_simulation(s, NULL, "", 0, 0, 12, 100, FALSE, TODAY, &e));
    ops_delete_simulation(s, x->id);
    assert_same(s, o);
}

/* cartão que fecha dia 5 e vence dia 12; compra de R$ 1.000 em 10x feita em 10/10/2026 */
#define NOW D("2026-12-23")
static AppState *bought(void) {
    AppState *s = app_state_new();
    ((Account *)s->accounts->pdata[0])->initial = 100000;
    g_ptr_array_add(s->cards, card_new("nu", "Roxinho", 500000, 5, 12));
    TxDraft d = {.kind = KIND_EXPENSE, .desc = "Notebook", .value = "1000", .category = "Eletrônicos", .date = D("2026-10-10"), .paid = TRUE,
                 .account_id = "main", .card_id = "nu", .reps = 10};
    OpErr e;
    g_assert_true(ops_save_tx(s, NULL, &d, NOW, &e));
    return s;
}
static Tx *parcel(AppState *s, int n) {
    for (guint i = 0; i < s->txs->len; i++) if (((Tx *)s->txs->pdata[i])->parcel_n == n) return s->txs->pdata[i];
    g_assert_not_reached();
}
static guint future(AppState *s) { g_autoptr(GPtrArray) f = ops_future_parcels(s, parcel(s, 1)->id, NOW); return f->len; }

static void test_anticipate(void) {
    g_autoptr(AppState) s = bought();
    OpErr e;
    g_autoptr(GPtrArray) f = ops_future_parcels(s, parcel(s, 1)->id, NOW);
    g_assert_cmpuint(f->len, ==, 7);
    g_assert_cmpint(((Tx *)f->pdata[0])->parcel_n, ==, 4);
    const Card *c = s->cards->pdata[0];
    CardStatus before;
    card_status(s, c, NOW, &before);
    g_autoptr(AppState) p = app_state_copy(s);
    g_assert_true(ops_anticipate_parcels(s, parcel(s, 1)->id, 3, "8,50", NOW, FALSE, NULL, &e));
    for (int n = 8; n <= 10; n++) g_assert_cmpint(parcel(s, n)->date, ==, NOW);
    g_assert_cmpint(parcel(s, 7)->date, ==, D("2027-04-10"));
    const Tx *r = s->txs->pdata[s->txs->len - 1];
    g_assert_true(tx_is_refund(r));
    g_assert_cmpint(r->value, ==, -850);
    g_assert_cmpstr(r->category, ==, "Eletrônicos");
    g_assert_cmpstr(r->desc, ==, "Desconto da antecipação · Notebook");
    CardStatus st;
    card_status(s, c, NOW, &st);
    Cents jan = 0;
    for (guint i = 0; i < st.invoices->len; i++) if (g_array_index(st.invoices, Invoice, i).ym == ym_make(2027, 1)) jan = g_array_index(st.invoices, Invoice, i).total;
    g_assert_cmpint(jan, ==, 4 * 10000 - 850);
    card_status_clear(&st);
    g_assert_cmpuint(future(s), ==, 4);
    g_assert_cmpint(current_balance(s), ==, 100000);
    /* pagando agora, sai da conta e o limite volta */
    g_assert_true(ops_anticipate_parcels(p, parcel(p, 1)->id, 3, "8,50", NOW, TRUE, "main", &e));
    const Tx *pay = p->txs->pdata[p->txs->len - 1];
    g_assert_cmpstr(pay->card_payment, ==, "nu");
    g_assert_cmpint(pay->value, ==, 30000 - 850);
    g_assert_cmpstr(pay->desc, ==, "Antecipação · Notebook");
    g_assert_cmpint(current_balance(p), ==, 100000 - 30000 + 850);
    card_status(p, p->cards->pdata[0], NOW, &st);
    g_assert_cmpint(st.used, ==, before.used - 30000);
    card_status_clear(&st);
    card_status_clear(&before);
    g_assert_cmpstr(parcel(p, 10)->desc, ==, "Antecipada · Notebook (10/10)");
}

static void test_anticipate_errors(void) {
    g_autoptr(AppState) s = bought();
    OpErr e;
    const char *id = parcel(s, 1)->id;
    g_assert_false(ops_anticipate_parcels(s, id, 0, "", NOW, FALSE, NULL, &e));
    g_assert_false(ops_anticipate_parcels(s, id, 8, "", NOW, FALSE, NULL, &e));
    g_assert_false(ops_anticipate_parcels(s, id, 2, "200", NOW, FALSE, NULL, &e));
    g_assert_false(ops_anticipate_parcels(s, id, 2, "abc", NOW, FALSE, NULL, &e));
    g_assert_cmpuint(s->txs->len, ==, 10);
    g_assert_true(ops_anticipate_parcels(s, id, 7, "", NOW, FALSE, NULL, &e));
    g_assert_cmpuint(s->txs->len, ==, 10);
    g_assert_cmpuint(future(s), ==, 0);
}

static void test_isolated(void) {
    g_autoptr(AppState) s = app_state_new();
    OpErr e;
    ((Account *)s->accounts->pdata[0])->initial = 98000;
    g_ptr_array_add(s->accounts, account_new("res", "Reserva", 200000));
    g_assert_true(ops_save_account_ex(s, "res", "Reserva", "2.000,00", FALSE, &e));
    g_ptr_array_add(s->cards, card_new("nu", "Roxinho", 500000, 5, 12));
    int n;
    g_assert_cmpint(isolated_balance(s, &n), ==, 200000);
    g_assert_cmpint(n, ==, 1);
    g_assert_cmpint(current_balance(s), ==, 298000);
    { g_autoptr(AppState) v = home_view(s); g_assert_cmpint(current_balance(v), ==, 98000); g_assert_cmpint(balance_on(v, NOW), ==, 98000); }
    /* pendente da conta isolada não mexe no previsto do Início */
    bill(s, "a", "res", 5000, "2026-12-25");
    bill(s, "b", "main", 3000, "2026-12-26");
    { g_autoptr(AppState) v = home_view(s); g_assert_cmpint(forecast_at(v, D("2026-12-31"), NOW), ==, 95000); }
    /* transferir para a isolada tira do Saldo atual */
    g_assert_true(ops_save_transfer(s, NULL, "main", "res", "100", NOW, "", NOW, &e));
    { g_autoptr(AppState) v = home_view(s); g_assert_cmpint(current_balance(v), ==, 88000); }
    g_assert_cmpint(isolated_balance(s, NULL), ==, 210000);
    /* fatura paga pela isolada continua paga */
    TxDraft d = {.kind = KIND_EXPENSE, .desc = "Fone", .value = "100", .category = "Outros", .date = D("2026-12-01"), .paid = TRUE,
                 .account_id = "main", .card_id = "nu", .reps = 1};
    g_assert_true(ops_save_tx(s, NULL, &d, NOW, &e));
    g_assert_true(ops_pay_invoice(s, "nu", "100", "res", NOW, &e));
    {
        g_autoptr(AppState) v = home_view(s);
        CardStatus st;
        card_status(v, v->cards->pdata[0], NOW, &st);
        g_assert_cmpint(st.used, ==, 0);
        card_status_clear(&st);
        g_assert_cmpint(current_balance(v), ==, 88000);
    }
    /* meta que sai da conta isolada não desconta do previsto; a que sai da conta comum desconta */
    {
        Goal *g = goal_new("g", "Viagem", 800000, 0, DAY_NONE, 60000);
        tx_set_str(&g->account, "res");
        g_ptr_array_add(s->goals, g);
        g_autoptr(AppState) v = home_view(s);
        g_assert_cmpint(goals_planned(v, DEZ, NOW), ==, 0);
        g_assert_cmpint(goals_planned(s, DEZ, NOW), ==, 60000);
        tx_set_str(&g->account, "main");
        g_autoptr(AppState) w = home_view(s);
        g_assert_cmpint(goals_planned(w, DEZ, NOW), ==, 60000);
        /* guardada antes pela conta isolada: o mês continua guardado */
        tx_set_str(&g->account, "res");
        g_assert_true(goal_month_save(s, "g", DEZ, 60000, NOW, FALSE, &e));
        tx_set_str(&g->account, "main");
        g_autoptr(AppState) x = home_view(s);
        g_assert_cmpint(goals_planned(x, DEZ, NOW), ==, 0);
        g_assert_true(goal_month_undo(s, "g", DEZ, &e));
    }
    g_assert_false(ops_save_account_ex(s, "main", "Conta principal", "980", FALSE, &e));
    /* editar sem falar da opção mantém a escolha; ligar de novo volta a somar */
    g_assert_true(ops_save_account(s, "res", "Reserva", "2.000,00", &e));
    g_assert_false(app_account(s, "res")->in_total);
    g_assert_true(ops_save_account_ex(s, "res", "Reserva", "2.000,00", TRUE, &e));
    { g_autoptr(AppState) v = home_view(s); g_assert_cmpint(current_balance(v), ==, current_balance(s)); }
}

/* transferência entre contas não é dinheiro que entrou nem saiu do mês */
static void test_transfer_totals(void) {
    g_autoptr(AppState) s = base();
    OpErr e;
    g_assert_true(ops_save_transfer(s, NULL, "main", "poup", "300", TODAY, "", TODAY, &e));
    g_autoptr(CalMonth) m = cal_build(s, DEZ, TODAY);
    Cents in, out;
    cal_totals(m, &in, &out);
    g_assert_cmpint(in, ==, 0);
    g_assert_cmpint(out, ==, 0);
    g_assert_cmpuint(cal_get(m, TODAY)->txs->len, ==, 2);
    /* o total do dia deixa a reserva de fora; um dia só de reserva mostra o que foi guardado */
    g_assert_true(goal_month_save(s, "g", DEZ, 60000, TODAY, FALSE, &e));
    {
        g_autoptr(CalMonth) k = cal_build(s, DEZ, TODAY);
        const CalDay *d = cal_get(k, TODAY);
        g_assert_cmpint(d->marks, ==, MARK_GOAL);
        g_assert_cmpint(cal_day_shown(d), ==, -60000);
        g_assert_cmpint(period_cash_net(d->txs), ==, -60000);
        bill(s, "luz", "main", 5000, "2026-12-30");
        g_autoptr(CalMonth) j = cal_build(s, DEZ, TODAY);
        g_assert_cmpint(cal_day_shown(cal_get(j, TODAY)), ==, -5000);
        g_assert_cmpint(period_cash_net(cal_get(j, TODAY)->txs), ==, -5000);
    }
    MonthReport *r = insights_report(s, TODAY, money_fmt);
    for (guint i = 0; i < r->lines->len; i++) g_assert_null(strstr(r->lines->pdata[i], "Entraram"));
    month_report_free(r);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/goals/mark", test_mark);
    g_test_add_func("/goals/eta", test_eta);
    g_test_add_func("/goals/partial", test_partial);
    g_test_add_func("/goals/outside", test_outside);
    g_test_add_func("/goals/past-month", test_past_month);
    g_test_add_func("/goals/edges", test_edges);
    g_test_add_func("/goals/free", test_free);
    g_test_add_func("/goals/long-grid", test_long_grid);
    g_test_add_func("/goals/new", test_new_goal);
    g_test_add_func("/goals/forecast", test_forecast);
    g_test_add_func("/goals/backup", test_backup);
    g_test_add_func("/simulation/saved", test_simulation);
    g_test_add_func("/anticipate/last-parcels", test_anticipate);
    g_test_add_func("/anticipate/errors", test_anticipate_errors);
    g_test_add_func("/account/isolated", test_isolated);
    g_test_add_func("/transfer/totals", test_transfer_totals);
    return g_test_run();
}
