/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "goals.h"
#include "finance.h"
#include <string.h>

static gboolean fail(OpErr *e, const char *title, const char *msg) {
    if (e) {
        g_strlcpy(e->title, title, sizeof e->title);
        g_strlcpy(e->msg, msg, sizeof e->msg);
    }
    return FALSE;
}

Cents goal_saved_in(const AppState *s, const Goal *g, Ym ym) {
    Cents n = goal_mark(g, ym);
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (t->paid && day_ym(t->date) == ym && strcmp(t->goal_id, g->id) == 0) n += t->kind == KIND_EXPENSE ? t->value : -t->value;
    }
    return n;
}

Cents goal_want(const AppState *s, const Goal *g, Day today) {
    Cents left = MAX(0, g->target - g->saved);
    if (g->monthly <= 0 || left == 0 || goal_closed(g, day_ym(today))) return 0;
    return MIN(MAX(0, g->monthly - goal_saved_in(s, g, day_ym(today))), left);
}

Account *goal_account(const AppState *s, const Goal *g) {
    Account *a = app_account(s, g->account);
    if (a) return a;
    const Tx *last = NULL;
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (t->kind == KIND_EXPENSE && strcmp(t->goal_id, g->id) == 0 && (!last || t->date > last->date)) last = t;
    }
    a = last ? app_account(s, last->account_id) : NULL;
    return a ? a : s->accounts->pdata[0];
}

/* contas a pagar até o fim do mês de [today], com as atrasadas; [account_id] NULL = todas as contas */
static Cents month_bills(const AppState *s, const char *account_id, Day today) {
    Day end = ym_last(day_ym(today));
    Cents n = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (t->paid || tx_is_card(t) || t->kind != KIND_EXPENSE || t->date > end) continue;
        if (!account_id || strcmp(t->account_id, account_id) == 0) n += t->value;
    }
    /* a fatura não tem conta até ser paga: conta na primeira, a que "Pagar fatura" sugere */
    if (account_id && strcmp(((Account *)s->accounts->pdata[0])->id, account_id) != 0) return n;
    for (guint i = 0; i < s->cards->len; i++) {
        CardStatus st;
        card_status(s, s->cards->pdata[i], today, &st);
        for (guint j = 0; j < st.invoices->len; j++) {
            const Invoice *v = &g_array_index(st.invoices, Invoice, j);
            if (invoice_open(v) > 0 && v->due <= end) n += invoice_open(v);
        }
        card_status_clear(&st);
    }
    return n;
}

Cents goal_spare(const AppState *s, const char *account_id, Day today) {
    const Account *a = app_account(s, account_id);
    return a ? account_balance(s, a) - month_bills(s, a->id, today) : 0;
}

Cents goal_spare_total(const AppState *s, Day today) {
    g_autoptr(AppState) v = home_view(s);
    return current_balance(v) - month_bills(s, NULL, today);
}

void goal_grid(const AppState *s, const Goal *g, Day today, GoalGrid *out) {
    memset(out, 0, sizeof *out);
    Ym cur = day_ym(today), first = cur, last = YM_NONE;
    gboolean complete = g->saved >= g->target;
    /* primeiro mês mexido (guardado ou pulado) nos últimos 12, e o último deles */
#define TOUCH(m) do { Ym _m = (m); if (_m <= cur) { first = MIN(first, _m); last = last == YM_NONE ? _m : MAX(last, _m); } } while (0)
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (t->paid && strcmp(t->goal_id, g->id) == 0 && goal_saved_in(s, g, day_ym(t->date)) > 0) TOUCH(day_ym(t->date));
    }
    for (guint i = 0; i < g->marks->len; i++) {
        Ym m = g_array_index(g->marks, GoalMark, i).ym;
        if (goal_saved_in(s, g, m) > 0) TOUCH(m);
    }
    for (guint i = 0; i < g->closed->len; i++) TOUCH(g_array_index(g->closed, Ym, i));
#undef TOUCH
    first = MAX(first, cur - 11);
    GoalPlan plan = goal_plan_in(s, g, today);
    /* com a meta completa, a lista para no último mês guardado */
    Ym end = complete ? (last == YM_NONE ? cur : last) : MAX(plan.eta == YM_NONE ? cur : plan.eta, cur);
    for (Ym m = first; m <= end; m++) {
        if (out->n >= GOAL_MAX_CELLS) { out->more++; continue; }
        Cents a = m > cur ? 0 : goal_saved_in(s, g, m);
        gboolean closed = goal_closed(g, m);
        GoalState st = m > cur ? GOAL_FUTURE
            : a > 0 && (m < cur || a >= g->monthly || closed || complete) ? GOAL_DONE
            : closed ? GOAL_SKIPPED : m == cur ? GOAL_CURRENT : GOAL_MISSED;
        out->cells[out->n++] = (GoalCell){m, MAX(0, a), st};
        if (st == GOAL_DONE) out->done++;
        else if (st == GOAL_CURRENT || st == GOAL_FUTURE) out->left++;
    }
    out->left = complete ? 0 : out->left + out->more;
}

gboolean goal_month_save(AppState *s, const char *id, Ym ym, Cents value, Day today, gboolean close, OpErr *err) {
    Goal *g = app_goal(s, id);
    if (!g) return fail(err, "Meta", "Meta não encontrada.");
    if (ym > day_ym(today)) return fail(err, "Mês que ainda não chegou", "Dá para guardar neste mês ou em um que já passou.");
    Cents v = MIN(value, g->target - g->saved);
    if (v <= 0) return fail(err, "Meta", "Não há valor para guardar neste mês.");
    if (!app_money_fits(s, 0, g->outside ? v : v + v))
        return fail(err, "Limite financeiro excedido", "O total dos valores excede o limite seguro. Reduza algum valor antes de salvar.");
    if (!g->outside) {
        AppCounts after = app_counts(s);
        after.txs++;
        const char *e = app_growth_error(app_counts(s), after);
        if (e) {
            g_autofree char *m = g_strdup_printf("%s Exclua itens antigos antes de criar novos.", e);
            return fail(err, "Limite atingido", m);
        }
        /* a conta é escolhida antes de o lançamento novo entrar na lista */
        g_ptr_array_add(s->txs, goal_tx_new(g->name, g->id, v, goal_account(s, g)->id, ym == day_ym(today) ? today : ym_last(ym), NULL));
    } else goal_set_mark(g, ym, goal_mark(g, ym) + v);
    g->saved += v;
    goal_set_closed(g, ym, close);
    return TRUE;
}

void goal_month_skip(AppState *s, const char *id, Ym ym) {
    Goal *g = app_goal(s, id);
    if (g) goal_set_closed(g, ym, TRUE);
}

gboolean goal_month_undo(AppState *s, const char *id, Ym ym, OpErr *err) {
    Goal *g = app_goal(s, id);
    if (!g) return fail(err, "Meta", "Meta não encontrada.");
    Cents v = goal_mark(g, ym);
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (strcmp(t->goal_id, id) != 0 || day_ym(t->date) != ym) continue;
        if (t->kind == KIND_INCOME)
            return fail(err, "Este mês tem retirada", "Você guardou e retirou dinheiro neste mês. Para acertar, abra Editar meta ou exclua o "
                                                      "lançamento em Lançamentos.");
        v += t->value;
    }
    if (v > g->saved) return fail(err, "Não dá para desmarcar", "Parte desse dinheiro já foi retirada da meta.");
    for (guint i = s->txs->len; i-- > 0;) {
        const Tx *t = s->txs->pdata[i];
        if (strcmp(t->goal_id, g->id) == 0 && day_ym(t->date) == ym) g_ptr_array_remove_index(s->txs, i);
    }
    g->saved -= v;
    goal_set_closed(g, ym, FALSE);
    goal_set_mark(g, ym, 0);
    return TRUE;
}

Cents goals_planned(const AppState *s, Ym ym, Day today) {
    Ym cur = day_ym(today);
    if (ym < cur) return 0;
    Cents total = 0;
    for (guint i = 0; i < s->goals->len; i++) {
        const Goal *g = s->goals->pdata[i];
        /* guardada por fora: o dinheiro não sai do saldo */
        if (g->monthly <= 0 || g->outside) continue;
        Cents left = MAX(0, g->target - g->saved), now = left ? goal_want(s, g, today) : 0;
        for (Ym m = cur; m <= ym && left > 0; m++) {
            Cents take = MIN(m == cur ? now : g->monthly, left);
            if (m == ym) total += take;
            left -= take;
        }
    }
    return total;
}

Cents forecast_at(const AppState *s, Day d, Day today) {
    Cents c = future_balance(s, d, today);
    for (Ym m = day_ym(today); ym_last(m) <= d; m++) c -= goals_planned(s, m, today);
    return c;
}
