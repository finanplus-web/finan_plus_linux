/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "debts.h"
#include "assist.h"
#include "ops.h"
#include <string.h>

gboolean debt_is_category(const char *c) {
    static const char *const NAMES[] = {"dividas", "divida", "emprestimo", "emprestimos", "financiamento", "financiamentos"};
    g_autofree char *f = text_fold(c ? c : "");
    for (guint i = 0; i < G_N_ELEMENTS(NAMES); i++) if (strcmp(f, NAMES[i]) == 0) return TRUE;
    return FALSE;
}

void debt_free(Debt *d) {
    if (!d) return;
    g_free(d->name);
    g_ptr_array_unref(d->parcels);
    g_free(d);
}

static gint by_date(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    return x->date < y->date ? -1 : x->date > y->date;
}

static gint debt_order(gconstpointer a, gconstpointer b) {
    const Debt *x = *(Debt *const *)a, *y = *(Debt *const *)b;
    if (debt_done(x) != debt_done(y)) return debt_done(x) ? 1 : -1;
    Day dx = x->next ? x->next->date : G_MAXINT32, dy = y->next ? y->next->date : G_MAXINT32;
    if (dx != dy) return dx < dy ? -1 : 1;
    return g_utf8_collate(x->name, y->name);
}

GPtrArray *debts_list(const AppState *s) {
    g_autoptr(GHashTable) groups = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)g_ptr_array_unref);
    g_autoptr(GPtrArray) order = g_ptr_array_new_with_free_func(g_free);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind != KIND_EXPENSE || !tx_is_flow(t) || tx_is_card(t) || !debt_is_category(t->category)) continue;
        char *key;
        if (t->group_id && *t->group_id) key = g_strconcat("g:", t->group_id, NULL);
        else {
            g_autofree char *base = text_clean_parcel(t->desc);
            g_autofree char *f = text_fold(base);
            key = g_strconcat("d:", f, NULL);
        }
        GPtrArray *l = g_hash_table_lookup(groups, key);
        if (!l) {
            l = g_ptr_array_new();
            g_hash_table_insert(groups, g_strdup(key), l);
            g_ptr_array_add(order, g_strdup(key));
        }
        g_ptr_array_add(l, t);
        g_free(key);
    }
    GPtrArray *out = g_ptr_array_new_with_free_func((GDestroyNotify)debt_free);
    for (guint i = 0; i < order->len; i++) {
        GPtrArray *l = g_hash_table_lookup(groups, order->pdata[i]);
        Debt *d = g_new0(Debt, 1);
        d->parcels = g_ptr_array_ref(l);
        g_ptr_array_sort(d->parcels, by_date);
        int maxt = 0;
        for (guint k = 0; k < l->len; k++) {
            Tx *t = l->pdata[k];
            if (t->paid) d->paid_count++;
            else {
                if (!d->next) d->next = t;
                d->pending_count++;
                d->pending_total += t->value;
            }
            maxt = MAX(maxt, t->parcel_total);
        }
        d->total_count = MAX((int)l->len, maxt);
        Tx *last = l->pdata[l->len - 1];
        g_autofree char *base = text_clean_parcel(last->desc);
        g_strstrip(base);
        d->name = g_strdup(*base ? base : DEBT_CATEGORY);
        g_ptr_array_add(out, d);
    }
    g_ptr_array_sort(out, debt_order);
    return out;
}

char *debts_summary(const AppState *s, char *(*money)(Cents)) {
    g_autoptr(GPtrArray) all = debts_list(s);
    int open = 0;
    const Tx *next = NULL;
    for (guint i = 0; i < all->len; i++) {
        const Debt *d = all->pdata[i];
        if (debt_done(d)) continue;
        open++;
        if (d->next && (!next || d->next->date < next->date)) next = d->next;
    }
    if (!open) return NULL;
    g_autofree char *n = br_plural(open, "dívida", "dívidas");
    if (!next) return g_steal_pointer(&n);
    g_autofree char *v = money(next->value);
    int y, m, dd;
    day_to_ymd(next->date, &y, &m, &dd);
    return g_strdup_printf("%s · %s de %s em %02d/%02d", n, open == 1 ? "parcela" : "próxima parcela", v, dd, m);
}

gboolean category_is_payment_like(const char *c) {
    static const char *const L[] = {"cartao de credito", "cartao", "limite especial", "cheque especial"};
    g_autofree char *f = text_fold(c ? c : "");
    for (guint i = 0; i < G_N_ELEMENTS(L); i++) if (strcmp(f, L[i]) == 0) return TRUE;
    return FALSE;
}

static Limit *limit_of(AppState *s, const char *c) {
    for (guint i = 0; i < s->limits->len; i++) if (strcmp(((Limit *)s->limits->pdata[i])->category, c) == 0) return s->limits->pdata[i];
    return NULL;
}

gboolean categories_migrate(AppState *s) {
    gboolean changed = FALSE;
    GPtrArray *exp = s->cats[KIND_EXPENSE];
    guint keep = 0;
    for (guint i = 0; i < exp->len; i++) if (!category_is_payment_like(exp->pdata[i])) keep++;
    /* nunca deixa a lista vazia */
    if (keep != exp->len && keep > 0) {
        for (guint i = exp->len; i-- > 0;) if (category_is_payment_like(exp->pdata[i])) g_ptr_array_remove_index(exp, i);
        changed = TRUE;
    }
    g_autoptr(GPtrArray) loans = g_ptr_array_new_with_free_func(g_free);
    for (guint i = 0; i < exp->len; i++) {
        const char *c = exp->pdata[i];
        if (debt_is_category(c) && strcmp(c, DEBT_CATEGORY) != 0) g_ptr_array_add(loans, g_strdup(c));
    }
    for (guint i = 0; i < loans->len; i++) {
        const char *old = loans->pdata[i];
        if (!app_has_category(s, KIND_EXPENSE, DEBT_CATEGORY)) {
            if (!ops_rename_category(s, KIND_EXPENSE, old, DEBT_CATEGORY, NULL)) continue;
        } else {
            for (guint k = exp->len; k-- > 0;) if (strcmp(exp->pdata[k], old) == 0) g_ptr_array_remove_index(exp, k);
            for (guint k = 0; k < s->txs->len; k++) {
                Tx *t = s->txs->pdata[k];
                if (t->kind == KIND_EXPENSE && strcmp(t->category, old) == 0) tx_set_str(&t->category, DEBT_CATEGORY);
            }
            for (guint k = 0; k < s->recurring->len; k++) {
                Recurring *r = s->recurring->pdata[k];
                if (r->kind == KIND_EXPENSE && strcmp(r->category, old) == 0) tx_set_str(&r->category, DEBT_CATEGORY);
            }
            Limit *l = limit_of(s, old);
            if (l) {
                if (!limit_of(s, DEBT_CATEGORY)) {
                    Cents v = l->value;
                    g_ptr_array_remove(s->limits, l);
                    g_ptr_array_add(s->limits, limit_new(DEBT_CATEGORY, v));
                } else g_ptr_array_remove(s->limits, l);
            }
        }
        changed = TRUE;
    }
    return changed;
}
