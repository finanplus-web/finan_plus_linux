/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "finance.h"
#include "goals.h"
#include <string.h>
#include <stdlib.h>

/* ------------------------------------------------------------------ cartões e faturas */

Ym invoice_ym(const Card *card, Day date) {
    Ym ym = day_ym(date);
    int close = MIN(card->close, ym_len(ym));
    return day_dom(date) > close ? ym + 1 : ym;
}

Ym tx_invoice_ym(const Card *card, const Tx *t) {
    return t->invoice != YM_NONE ? t->invoice : invoice_ym(card, t->date);
}

Day invoice_due(const Card *card, Ym ym) {
    return ym_day_clamped(card->due > card->close ? ym : ym + 1, card->due);
}

Day invoice_close(const Card *card, Ym ym) { return ym_day_clamped(ym, card->close); }

typedef struct { Ym ym; Cents total; } YmTotal;

static gint cmp_ym_total(gconstpointer a, gconstpointer b) {
    const YmTotal *x = a, *y = b;
    return (x->ym > y->ym) - (x->ym < y->ym);
}

void card_status(const AppState *s, const Card *card, Day today, CardStatus *out) {
    GArray *by = g_array_new(FALSE, FALSE, sizeof(YmTotal));
    Cents spent = 0, paid = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind == KIND_EXPENSE && strcmp(t->card_id, card->id) == 0) {
            spent += t->value;
            Ym k = tx_invoice_ym(card, t);
            guint j;
            for (j = 0; j < by->len; j++) if (g_array_index(by, YmTotal, j).ym == k) break;
            if (j == by->len) { YmTotal n = {k, 0}; g_array_append_val(by, n); }
            g_array_index(by, YmTotal, j).total += t->value;
        }
        if (t->paid && strcmp(t->card_payment, card->id) == 0) paid += t->value;
    }
    g_array_sort(by, cmp_ym_total);
    out->invoices = g_array_new(FALSE, FALSE, sizeof(Invoice));
    Cents left = paid;
    /* estorno maior que as compras da fatura: o crédito que sobra passa para a fatura seguinte, como no banco
     * (Android 1.14) */
    Cents carry = 0;
    for (guint j = 0; j < by->len; j++) {
        YmTotal *yt = &g_array_index(by, YmTotal, j);
        Cents total = MAX(0, yt->total + carry);
        carry = MIN(0, yt->total + carry);
        Cents pay = MIN(left, total);
        left -= pay;
        Invoice inv = {yt->ym, total, pay, invoice_close(card, yt->ym), invoice_due(card, yt->ym), FALSE};
        inv.closed = today > inv.close;
        g_array_append_val(out->invoices, inv);
    }
    g_array_unref(by);
    Cents used = MAX(0, spent - paid);
    out->used = used;
    out->available = MAX(0, card->limit - used);
    out->credit = MAX(0, paid - spent);
    out->current = -1;
    for (guint j = 0; j < out->invoices->len && out->current < 0; j++) {
        Invoice *v = &g_array_index(out->invoices, Invoice, j);
        if (invoice_open(v) > 0 && v->closed) out->current = (int)j;
    }
    for (guint j = 0; j < out->invoices->len && out->current < 0; j++) {
        Invoice *v = &g_array_index(out->invoices, Invoice, j);
        if (invoice_open(v) > 0 && !v->closed) out->current = (int)j;
    }
}

void card_status_clear(CardStatus *st) {
    if (st->invoices) g_array_unref(st->invoices);
    st->invoices = NULL;
}

const Invoice *card_status_current(const CardStatus *st) {
    return st->current < 0 ? NULL : &g_array_index(st->invoices, Invoice, st->current);
}

/* ------------------------------------------------------------------ saldos */

Cents account_balance(const AppState *s, const Account *a) {
    Cents n = a->initial;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (!t->paid || tx_is_card(t) || strcmp(t->account_id, a->id) != 0) continue;
        n += t->kind == KIND_INCOME ? t->value : -t->value;
    }
    return n;
}

Cents current_balance(const AppState *s) {
    Cents n = 0;
    for (guint i = 0; i < s->accounts->len; i++) n += account_balance(s, s->accounts->pdata[i]);
    return n;
}

AppState *home_view(const AppState *s) {
    AppState *v = g_new0(AppState, 1);
    *v = *s;
    v->cards = g_ptr_array_ref(s->cards); v->limits = g_ptr_array_ref(s->limits);
    v->cats[0] = g_ptr_array_ref(s->cats[0]); v->cats[1] = g_ptr_array_ref(s->cats[1]);
    v->shared = g_ptr_array_ref(s->shared); v->hidden_features = g_ptr_array_ref(s->hidden_features); v->sims = g_ptr_array_ref(s->sims);
    int out = 0;
    isolated_balance(s, &out);
    if (!out) {
        v->accounts = g_ptr_array_ref(s->accounts); v->goals = g_ptr_array_ref(s->goals); v->txs = g_ptr_array_ref(s->txs); v->recurring = g_ptr_array_ref(s->recurring);
        return v;
    }
    /* listas novas, sem dono: os itens continuam de [s] */
    v->accounts = g_ptr_array_new();
    v->txs = g_ptr_array_new();
    v->recurring = g_ptr_array_new();
    v->goals = g_ptr_array_new();
#define ISOLATED(id) ({ const Account *_a = app_account(s, id); _a && !_a->in_total; })
    for (guint i = 0; i < s->accounts->len; i++) if (((Account *)s->accounts->pdata[i])->in_total) g_ptr_array_add(v->accounts, s->accounts->pdata[i]);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (tx_is_card(t) || !ISOLATED(t->account_id) || ((tx_is_payment(t) || tx_is_goal(t)) && t->paid)) g_ptr_array_add(v->txs, t);
    }
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (r->card_id[0] || !ISOLATED(r->account_id)) g_ptr_array_add(v->recurring, r);
    }
#undef ISOLATED
    /* o dinheiro dessas metas não está no Saldo atual: não há o que descontar do previsto */
    for (guint i = 0; i < s->goals->len; i++) {
        Goal *g = s->goals->pdata[i];
        if (g->outside || goal_account(s, g)->in_total) g_ptr_array_add(v->goals, g);
    }
    return v;
}

Cents isolated_balance(const AppState *s, int *count) {
    Cents n = 0;
    int k = 0;
    for (guint i = 0; i < s->accounts->len; i++) {
        const Account *a = s->accounts->pdata[i];
        if (a->in_total) continue;
        n += account_balance(s, a);
        k++;
    }
    if (count) *count = k;
    return n;
}

Cents goals_net(const AppState *s, Day from, Day to) {
    Cents n = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (!tx_is_goal(t) || !t->paid || (from != DAY_NONE && t->date < from) || (to != DAY_NONE && t->date > to)) continue;
        n += t->kind == KIND_EXPENSE ? t->value : -t->value;
    }
    return n;
}

Cents balance_on(const AppState *s, Day d) {
    Cents n;
    balance_series(s, d, d, &n);
    return n;
}

void balance_series(const AppState *s, Day from, Day to, Cents *out) {
    if (to < from) return;
    int days = (int)(to - from) + 1;
    Cents base = 0;
    for (guint i = 0; i < s->accounts->len; i++) base += ((Account *)s->accounts->pdata[i])->initial;
    /* movimento de cada dia do intervalo; o que veio antes dele entra no ponto de partida */
    Cents *delta = g_new0(Cents, days);
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (!t->paid || tx_is_card(t) || !app_account(s, t->account_id)) continue;
        Cents v = t->kind == KIND_INCOME ? t->value : -t->value;
        if (t->date < from) base += v;
        else if (t->date <= to) delta[t->date - from] += v;
    }
    for (int i = 0; i < days; i++) { base += delta[i]; out[i] = base; }
    g_free(delta);
}

static gint cmp_projected(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    if (x->date != y->date) return x->date < y->date ? -1 : 1;
    return strcmp(x->id, y->id);
}

GPtrArray *projection_between(const AppState *s, Day from, Day to, Day today) {
    GPtrArray *out = g_ptr_array_new_with_free_func((GDestroyNotify)tx_free);
    if (from == DAY_NONE || to == DAY_NONE || to < from) return out;
    Ym cur = day_ym(today);
    for (guint i = 0; i < s->recurring->len; i++) {
        const Recurring *r = s->recurring->pdata[i];
        if (!r->active) continue;
        Ym m = MAX(cur + 1, day_ym(from));
        if (r->last != YM_NONE && r->last + 1 > m) m = r->last + 1;
        if (r->start != DAY_NONE && day_ym(r->start) > m) m = day_ym(r->start);
        for (; m <= day_ym(to); m++) {
            Day date = ym_day_clamped(m, r->day);
            if (date < from || date > to || (r->start != DAY_NONE && date < r->start)) continue;
            char ymb[8];
            g_autofree char *id = g_strdup_printf("%s%s:%s", PROJECTED_PREFIX, r->id, ym_iso(m, ymb));
            Tx *t = tx_new(id, r->kind, r->value, date, r->desc, r->category, r->card_id[0] != '\0', r->account_id, r->card_id);
            tx_set_str(&t->recurring_id, r->id);
            g_ptr_array_add(out, t);
        }
    }
    g_ptr_array_sort(out, cmp_projected);
    return out;
}

Cents future_balance(const AppState *s, Day until, Day today) {
    Cents c = current_balance(s);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (tx_is_card(t) || t->paid || t->date > until) continue;
        c += t->kind == KIND_INCOME ? t->value : -t->value;
    }
    for (guint i = 0; i < s->cards->len; i++) {
        CardStatus st;
        card_status(s, s->cards->pdata[i], today, &st);
        for (guint j = 0; j < st.invoices->len; j++) {
            Invoice *v = &g_array_index(st.invoices, Invoice, j);
            if (invoice_open(v) > 0 && v->due <= until) c -= invoice_open(v);
        }
        card_status_clear(&st);
    }
    /* recorrências previstas até [until] (só nos meses que ainda não chegaram; fora do cartão) */
    g_autoptr(GPtrArray) prev = projection_between(s, today, until, today);
    for (guint i = 0; i < prev->len; i++) {
        const Tx *t = prev->pdata[i];
        if (!tx_is_card(t)) c += t->kind == KIND_INCOME ? t->value : -t->value;
    }
    return c;
}

/* ------------------------------------------------------------------ recorrências */

int generate_recurring(AppState *s, Day today) {
    Ym cur = day_ym(today);
    /* primeiro monta tudo à parte: só grava se couber nos limites de quantidade e no teto de valores (como no Android) */
    g_autoptr(GPtrArray) add = g_ptr_array_new_with_free_func((GDestroyNotify)tx_free);
    g_autofree Ym *lasts = g_new(Ym, MAX(1u, s->recurring->len));
    Cents total = 0;
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        lasts[i] = r->last;
        if (!r->active) continue;
        Ym start_ym = r->start != DAY_NONE ? day_ym(r->start) : (r->last != YM_NONE ? r->last + 1 : cur);
        Ym m = (r->last != YM_NONE && r->last + 1 > start_ym) ? r->last + 1 : start_ym;
        int guard = 0;
        while (m <= cur && guard < 24) {
            Day date = ym_day_clamped(m, r->day);
            lasts[i] = m;
            if (r->start == DAY_NONE || date >= r->start) {
                g_autofree char *id = ids_new();
                Tx *t = tx_new(id, r->kind, r->value, date, r->desc, r->category, r->card_id[0] != '\0', r->account_id, r->card_id);
                tx_set_str(&t->recurring_id, r->id);
                g_ptr_array_add(add, t);
                total += r->value;
            }
            m++;
            guard++;
        }
    }
    AppCounts after = app_counts(s);
    after.txs += add->len;
    if (add->len && (app_growth_error(app_counts(s), after) || !app_money_fits(s, 0, total))) return 0;
    for (guint i = 0; i < s->recurring->len; i++) ((Recurring *)s->recurring->pdata[i])->last = lasts[i];
    int created = (int)add->len;
    for (guint i = 0; i < add->len; i++) g_ptr_array_add(s->txs, add->pdata[i]);
    g_ptr_array_set_free_func(add, NULL); /* os lançamentos agora são do estado */
    return created;
}

/* ------------------------------------------------------------------ parcelas */

void split_installments(Cents total, int n, Cents *out) {
    Cents base = total / n, rest = total - base * n;
    for (int i = 0; i < n; i++) out[i] = base + (i == 0 ? rest : 0);
}

/* ------------------------------------------------------------------ metas */

GoalPlan goal_plan(const Goal *g, Day today) { return goal_plan_now(g, today, g->monthly); }

GoalPlan goal_plan_in(const AppState *s, const Goal *g, Day today) {
    return goal_plan_now(g, today, g->monthly > 0 ? goal_want(s, g, today) : 0);
}

GoalPlan goal_plan_now(const Goal *g, Day today, Cents now) {
    GoalPlan p = {0};
    p.eta = YM_NONE;
    p.remaining = MAX(0, g->target - g->saved);
    if (p.remaining == 0) { p.done = TRUE; return p; }
    if (g->deadline != DAY_NONE) {
        if (g->deadline < today) p.past_due = TRUE;
        else {
            gint64 months = MAX(1, (gint64)(day_ym(g->deadline) - day_ym(today)) + (g->monthly > 0 && now <= 0 ? 0 : 1));
            p.has_needed = TRUE;
            p.needed = (p.remaining + months - 1) / months;
        }
    }
    if (g->monthly > 0) {
        gint64 after = MAX(0, p.remaining - MAX(0, now));
        gint64 months = MIN(1200, (after + g->monthly - 1) / g->monthly);
        p.eta = day_ym(today) + (Ym)months;
        if (g->deadline != DAY_NONE && p.eta > day_ym(g->deadline)) p.late = TRUE;
    }
    return p;
}

/* ------------------------------------------------------------------ resumos */

Flow flow_of(GPtrArray *txs) {
    Flow f = {0, 0};
    for (guint i = 0; i < txs->len; i++) {
        Tx *t = txs->pdata[i];
        if (!tx_is_flow(t) || !t->paid) continue;
        if (t->kind == KIND_INCOME) f.income += t->value; else f.expense += t->value;
    }
    return f;
}

Flow month_flow(const AppState *s, Ym ym) {
    Flow f = {0, 0};
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (!tx_is_flow(t) || !t->paid || day_ym(t->date) != ym) continue;
        if (t->kind == KIND_INCOME) f.income += t->value; else f.expense += t->value;
    }
    return f;
}

Cents budget_usage(const AppState *s, Ym ym, const char *category) {
    Cents n = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind == KIND_EXPENSE && tx_is_flow(t) && day_ym(t->date) == ym && strcmp(t->category, category) == 0) n += t->value;
    }
    return n;
}

void cat_total_free(CatTotal *c) { if (!c) return; g_free(c->name); g_free(c); }

static gint cmp_cat_desc(gconstpointer a, gconstpointer b) {
    const CatTotal *x = *(CatTotal *const *)a, *y = *(CatTotal *const *)b;
    return (y->value > x->value) - (y->value < x->value);
}

GPtrArray *category_totals(const AppState *s, Day from, Day to) {
    GPtrArray *out = g_ptr_array_new_with_free_func((GDestroyNotify)cat_total_free);
    GHashTable *idx = g_hash_table_new(g_str_hash, g_str_equal);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind != KIND_EXPENSE || !t->paid || !tx_is_flow(t)) continue;
        if ((from != DAY_NONE && t->date < from) || (to != DAY_NONE && t->date > to)) continue;
        CatTotal *c = g_hash_table_lookup(idx, t->category);
        if (!c) {
            c = g_new0(CatTotal, 1);
            c->name = g_strdup(t->category);
            g_ptr_array_add(out, c);
            g_hash_table_insert(idx, c->name, c);
        }
        c->value += t->value;
    }
    g_hash_table_unref(idx);
    g_ptr_array_sort(out, cmp_cat_desc);
    return out;
}

/* ------------------------------------------------------------------ lembretes */

void reminder_free(Reminder *r) { if (!r) return; g_free(r->title); g_free(r->ref_id); g_free(r); }

static Reminder *reminder_new(ReminderType type, const char *title, Cents amount, Day date, const char *ref) {
    Reminder *r = g_new0(Reminder, 1);
    r->type = type; r->title = g_strdup(title); r->amount = amount; r->date = date; r->ref_id = g_strdup(ref);
    return r;
}

static gint cmp_reminder(gconstpointer a, gconstpointer b) {
    const Reminder *x = *(Reminder *const *)a, *y = *(Reminder *const *)b;
    return (x->date > y->date) - (x->date < y->date);
}

GPtrArray *reminders(const AppState *s, Day today, int days) {
    Day limit = today + days;
    GPtrArray *out = g_ptr_array_new_with_free_func((GDestroyNotify)reminder_free);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->paid || tx_is_card(t) || t->date > limit) continue;
        ReminderType type;
        if (t->kind == KIND_INCOME) {
            if (t->date > today) continue;
            type = REMINDER_INCOME_DUE;
        } else type = t->date < today ? REMINDER_BILL_OVERDUE : REMINDER_BILL_DUE;
        g_ptr_array_add(out, reminder_new(type, t->desc, t->value, t->date, t->id));
    }
    for (guint i = 0; i < s->cards->len; i++) {
        Card *c = s->cards->pdata[i];
        CardStatus st;
        card_status(s, c, today, &st);
        for (guint j = 0; j < st.invoices->len; j++) {
            Invoice *v = &g_array_index(st.invoices, Invoice, j);
            if (invoice_open(v) > 0 && v->due <= limit && v->closed) {
                g_autofree char *title = g_strdup_printf("Fatura %s", c->name);
                g_ptr_array_add(out, reminder_new(REMINDER_INVOICE_DUE, title, invoice_open(v), v->due, c->id));
            }
        }
        card_status_clear(&st);
    }
    g_ptr_array_sort(out, cmp_reminder);
    return out;
}

/* ordem por data, mantendo contas antes de faturas no empate (como o sortedBy do Android) */
typedef struct { Reminder *r; guint i; } RemIdx;
static gint cmp_rem_idx(gconstpointer a, gconstpointer b) {
    const RemIdx *x = a, *y = b;
    if (x->r->date != y->r->date) return x->r->date < y->r->date ? -1 : 1;
    return x->i < y->i ? -1 : x->i > y->i ? 1 : 0;
}

GPtrArray *upcoming_dues(const AppState *s, Day today, int limit) {
    GPtrArray *all = g_ptr_array_new_with_free_func((GDestroyNotify)reminder_free);
    if (limit <= 0) return all;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->paid || tx_is_card(t) || t->kind != KIND_EXPENSE) continue;
        g_ptr_array_add(all, reminder_new(t->date < today ? REMINDER_BILL_OVERDUE : REMINDER_BILL_DUE, t->desc, t->value, t->date, t->id));
    }
    for (guint i = 0; i < s->cards->len; i++) {
        Card *c = s->cards->pdata[i];
        CardStatus st;
        card_status(s, c, today, &st);
        for (guint j = 0; j < st.invoices->len; j++) {
            Invoice *v = &g_array_index(st.invoices, Invoice, j);
            if (invoice_open(v) <= 0) continue;
            g_autofree char *title = g_strdup_printf("Fatura %s", c->name);
            g_ptr_array_add(all, reminder_new(REMINDER_INVOICE_DUE, title, invoice_open(v), v->due, c->id));
        }
        card_status_clear(&st);
    }
    g_autofree RemIdx *idx = g_new(RemIdx, MAX(1u, all->len));
    for (guint i = 0; i < all->len; i++) idx[i] = (RemIdx){all->pdata[i], i};
    qsort(idx, all->len, sizeof *idx, (int (*)(const void *, const void *))cmp_rem_idx);
    GPtrArray *out = g_ptr_array_new_with_free_func((GDestroyNotify)reminder_free);
    for (guint i = 0; i < all->len; i++) {
        if ((int)i < limit) { g_ptr_array_add(out, idx[i].r); all->pdata[idx[i].i] = NULL; }
    }
    g_ptr_array_unref(all); /* reminder_free(NULL) não faz nada */
    return out;
}

Reminder *next_due(const AppState *s, Day today) {
    g_autoptr(GPtrArray) u = upcoming_dues(s, today, 1);
    if (!u->len) return NULL;
    return g_ptr_array_steal_index(u, 0);
}

/* ------------------------------------------------------------------ CSV */

char *csv_cell(const char *v) {
    GString *s = g_string_new("\"");
    if (v && v[0] && strchr("=+-@\t\r", v[0])) g_string_append_c(s, '\''); /* impede fórmula no Excel/Calc */
    for (const char *p = v ? v : ""; *p; p++) {
        if (*p == '"') g_string_append(s, "\"\"");
        else g_string_append_c(s, *p);
    }
    g_string_append_c(s, '"');
    return g_string_free(s, FALSE);
}

/* célula de valor: só número (com sinal), então não leva o apóstrofo contra fórmulas e o estorno continua numérico */
static char *csv_number(const char *v) { return g_strdup_printf("\"%s\"", v); }

/* o que o lançamento é, para quem soma a planilha: transferência, meta e pagamento de fatura não são gasto nem ganho */
static const char *csv_movement(const Tx *t) {
    if (tx_is_transfer(t)) return "transferencia";
    if (tx_is_goal(t)) return "meta";
    if (tx_is_payment(t)) return "pagamento de fatura";
    if (tx_is_refund(t)) return "estorno";
    return "normal";
}

static gint cmp_tx_date(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    return (x->date > y->date) - (x->date < y->date);
}

void txs_sort_by_date(GPtrArray *a) { g_ptr_array_sort(a, cmp_tx_date); }

char *csv_build(const AppState *s) {
    GString *out = g_string_new("\xEF\xBB\xBF" "data;tipo;categoria;descricao;valor;situacao;conta;cartao;movimento;anotacoes");
    g_autoptr(GPtrArray) sorted = g_ptr_array_new();
    for (guint i = 0; i < s->txs->len; i++) g_ptr_array_add(sorted, s->txs->pdata[i]);
    txs_sort_by_date(sorted);
    for (guint i = 0; i < sorted->len; i++) {
        Tx *t = sorted->pdata[i];
        char d[11], v[32];
        Account *a = tx_is_card(t) ? NULL : app_account(s, t->account_id);
        Card *c = app_card(s, tx_is_card(t) ? t->card_id : t->card_payment);
        const char *cols[10] = {
            day_iso(t->date, d), t->kind == KIND_INCOME ? "receita" : "despesa", t->category, t->desc,
            money_input(t->value, v), t->paid ? "realizado" : "pendente", a ? a->name : "", c ? c->name : "",
            csv_movement(t), t->note,
        };
        g_string_append(out, "\r\n");
        for (int k = 0; k < 10; k++) {
            g_autofree char *cell = k == 4 ? csv_number(cols[k]) : csv_cell(cols[k]);
            if (k) g_string_append_c(out, ';');
            g_string_append(out, cell);
        }
    }
    if (sorted->len == 0) g_string_append(out, "\r\n");
    return g_string_free(out, FALSE);
}

GPtrArray *notify_select(const AppState *s, Day today, const NotifyOptions *o) {
    GPtrArray *all = reminders(s, today, MAX(0, o->days_before));
    gboolean day_on = (o->weekdays & (1u << day_weekday(today))) != 0;
    for (guint i = all->len; i-- > 0;) {
        const Reminder *r = all->pdata[i];
        gboolean keep = r->type == REMINDER_BILL_DUE ? o->bills
                      : r->type == REMINDER_BILL_OVERDUE ? o->overdue
                      : r->type == REMINDER_INCOME_DUE ? o->income
                      : o->invoices;
        if (keep && !day_on) keep = o->today_any && r->date == today;
        if (!keep) g_ptr_array_remove_index(all, i);
    }
    return all;
}

void accumulated_balance(const AppState *s, Day from, Day to, Day today, Accumulated *out) {
    memset(out, 0, sizeof *out);
    if (from == DAY_NONE) {
        for (guint i = 0; i < s->accounts->len; i++) out->carried += ((Account *)s->accounts->pdata[i])->initial;
    } else if (from - 1 < today) {
        out->carried = balance_on(s, from - 1);
    } else {
        out->carried = forecast_at(s, from - 1, today);
        out->carried_forecast = TRUE;
    }
    Day until = to;
    if (until == DAY_NONE) {
        until = today;
        for (guint i = 0; i < s->txs->len; i++) until = MAX(until, ((Tx *)s->txs->pdata[i])->date);
    }
    if (until < today) out->closing = balance_on(s, until);
    else {
        out->closing = forecast_at(s, until, today);
        out->closing_forecast = until > today;
    }
}
