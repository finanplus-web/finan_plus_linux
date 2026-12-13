/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mesmas regras e mensagens do Android (core/Shared.kt).
 */
#include "shared.h"
#include "finance.h"
#include "assist.h"
#include <string.h>

static gboolean fail(OpErr *e, const char *title, const char *fmt, ...) G_GNUC_PRINTF(3, 4);
static gboolean fail(OpErr *e, const char *title, const char *fmt, ...) {
    if (e) {
        g_strlcpy(e->title, title, sizeof e->title);
        va_list ap;
        va_start(ap, fmt);
        g_vsnprintf(e->msg, sizeof e->msg, fmt, ap);
        va_end(ap);
    }
    return FALSE;
}

PersonState person_state(const PersonStatus *p) {
    if (p->is_payer || p->owed == 0) return PERSON_NONE;
    if (person_remaining(p) == 0) return PERSON_PAID;
    return p->paid > 0 ? PERSON_PARTIAL : PERSON_PENDING;
}

const char *person_state_label(PersonState s) {
    static const char *const L[] = {"Pagou a despesa", "Quitado", "Pagou parte", "Pendente"};
    return L[s];
}

void shared_summary(const SharedExpense *e, SharedSummary *out) {
    out->people = g_array_new(FALSE, TRUE, sizeof(PersonStatus));
    out->to_receive = out->received = 0;
    for (guint i = 0; i < e->people->len; i++) {
        const SharedPerson *p = e->people->pdata[i];
        PersonStatus st = {.person = p, .is_payer = strcmp(p->id, e->payer_id) == 0};
        st.owed = st.is_payer ? 0 : p->share;
        for (guint k = 0; k < e->payments->len; k++) {
            const SharedPayment *pay = e->payments->pdata[k];
            if (strcmp(pay->person_id, p->id) == 0) st.paid += pay->value;
        }
        out->to_receive += st.owed;
        /* um pagamento acima da parte (não deveria acontecer: as regras barram) não conta como recebido a mais */
        out->received += MIN(st.paid, st.owed);
        g_array_append_val(out->people, st);
    }
}

void shared_summary_clear(SharedSummary *s) { g_clear_pointer(&s->people, g_array_unref); }

SharedState shared_state(const SharedSummary *s) {
    if (s->to_receive == 0 || shared_pending(s) == 0) return SHARED_SETTLED;
    return s->received > 0 ? SHARED_PARTIAL : SHARED_OPEN;
}

const char *shared_state_label(SharedState s) {
    static const char *const L[] = {"Pendente", "Parcialmente paga", "Quitada"};
    return L[s];
}

void shared_totals(const AppState *s, Cents *pending, Cents *received) {
    *pending = *received = 0;
    for (guint i = 0; i < s->shared->len; i++) {
        SharedSummary sm;
        shared_summary(s->shared->pdata[i], &sm);
        *pending += shared_pending(&sm);
        *received += sm.received;
        shared_summary_clear(&sm);
    }
}

static gint newest_first(gconstpointer a, gconstpointer b) {
    const SharedExpense *x = *(SharedExpense *const *)a, *y = *(SharedExpense *const *)b;
    if (x->date != y->date) return x->date > y->date ? -1 : 1;
    return -strcmp(x->id, y->id);
}

GPtrArray *shared_sorted(const AppState *s) {
    GPtrArray *a = g_ptr_array_new();
    for (guint i = 0; i < s->shared->len; i++) g_ptr_array_add(a, s->shared->pdata[i]);
    g_ptr_array_sort(a, newest_first);
    return a;
}

SharedExpense *app_shared(const AppState *s, const char *id) {
    for (guint i = 0; id && i < s->shared->len; i++) {
        SharedExpense *e = s->shared->pdata[i];
        if (strcmp(e->id, id) == 0) return e;
    }
    return NULL;
}

const SharedPerson *shared_person(const SharedExpense *e, const char *id) {
    for (guint i = 0; id && i < e->people->len; i++) {
        const SharedPerson *p = e->people->pdata[i];
        if (strcmp(p->id, id) == 0) return p;
    }
    return NULL;
}

static char *fmt(Cents c) { return money_fmt(c); }

gboolean shared_save(AppState *s, const char *edit_id, const SharedDraft *d, char **new_id, OpErr *err) {
    g_autofree char *name = str_clean(d->name ? d->name : "", SHARED_NAME_MAX);
    if (!*name) return fail(err, "Nome da despesa", "Dê um nome para a despesa. Ex.: Mercado do mês");
    Cents total = 0;
    if (!money_parse(d->total ? d->total : "", &total) || total <= 0)
        return fail(err, "Valor inválido", "Informe o valor total, maior que zero. Ex.: 450,00");
    if (d->date == DAY_NONE) return fail(err, "Data inválida", "Informe a data da despesa.");
    int n = d->n_people;
    g_autoptr(GPtrArray) names = g_ptr_array_new_with_free_func(g_free);
    for (int i = 0; i < n; i++) {
        char *pn = str_clean(d->people[i].name ? d->people[i].name : "", SHARED_PERSON_MAX);
        g_ptr_array_add(names, pn);
        if (!*pn) return fail(err, "Participantes", "Preencha o nome de todos os participantes (ou remova a linha vazia).");
    }
    if (n < 2) return fail(err, "Participantes", "Adicione pelo menos duas pessoas: quem pagou e quem vai dividir.");
    if (n > SHARED_PEOPLE_MAX) return fail(err, "Participantes", "Use no máximo %d participantes.", SHARED_PEOPLE_MAX);
    g_autoptr(GHashTable) seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (int i = 0; i < n; i++) {
        char *f = text_fold(names->pdata[i]);
        if (g_hash_table_contains(seen, f)) {
            g_free(f);
            return fail(err, "Participantes", "\"%s\" aparece duas vezes. Use nomes diferentes (ex.: João S. e João P.).", (char *)names->pdata[i]);
        }
        g_hash_table_add(seen, f);
    }
    if (d->payer_index < 0 || d->payer_index >= n) return fail(err, "Quem pagou", "Escolha quem pagou a despesa.");

    g_autofree Cents *shares = g_new0(Cents, n);
    if (d->split == SPLIT_EQUAL) split_installments(total, n, shares);
    else {
        Cents sum = 0;
        for (int i = 0; i < n; i++) {
            const char *t = d->people[i].share ? d->people[i].share : "";
            g_autofree char *tt = g_strstrip(g_strdup(t));
            if (!*tt) shares[i] = 0;
            else if (!money_parse(tt, &shares[i])) return fail(err, "Valor inválido", "Valor inválido para %s. Ex.: 150,00", (char *)names->pdata[i]);
            if (shares[i] < 0) return fail(err, "Valor inválido", "Os valores não podem ser negativos.");
            sum += shares[i];
        }
        if (sum != total) {
            g_autofree char *ms = fmt(sum), *mt = fmt(total), *md = fmt(total > sum ? total - sum : sum - total);
            return fail(err, "Divisão não fecha", "A soma das partes (%s) precisa ser igual ao total (%s). %s %s.", ms, mt,
                        total > sum ? "Faltam" : "Passou", md);
        }
    }

    SharedExpense *old = NULL;
    if (edit_id) {
        old = app_shared(s, edit_id);
        if (!old) return fail(err, "Revise os dados", "Despesa não encontrada.");
    } else if (s->shared->len >= LIMIT_SHARED) {
        return fail(err, "Limite atingido", "Você chegou ao limite de %d despesas compartilhadas. Exclua despesas antigas antes de criar novas.", LIMIT_SHARED);
    }
    g_autofree char *id = old ? g_strdup(old->id) : ids_new();
    SharedExpense *e = shared_expense_new(id, name, total, d->date, "", d->split);
    for (int i = 0; i < n; i++) {
        const char *pid = d->people[i].id;
        g_autofree char *nid = old && pid && *pid && shared_person(old, pid) ? g_strdup(pid) : ids_new();
        g_ptr_array_add(e->people, shared_person_new(nid, names->pdata[i], shares[i]));
    }
    g_free(e->payer_id);
    e->payer_id = g_strdup(((SharedPerson *)e->people->pdata[d->payer_index])->id);
    g_free(e->note);
    e->note = str_clean(d->note ? d->note : "", SHARED_NOTE_MAX);
    if (old) {
        g_free(e->receipt); e->receipt = g_strdup(old->receipt);
        g_free(e->receipt_type); e->receipt_type = g_strdup(old->receipt_type);
        for (guint i = 0; i < old->payments->len; i++) {
            SharedPayment *p = old->payments->pdata[i];
            g_ptr_array_add(e->payments, shared_payment_new(p->id, p->person_id, p->value, p->date));
        }
        /* editar não pode deixar pagamentos "soltos": de quem saiu, de quem virou o pagador ou acima da nova parte */
        SharedSummary sm;
        shared_summary(e, &sm);
        for (guint i = 0; i < e->payments->len; i++) {
            const char *pid = ((SharedPayment *)e->payments->pdata[i])->person_id;
            const PersonStatus *who = NULL;
            for (guint k = 0; k < sm.people->len; k++) {
                const PersonStatus *ps = &g_array_index(sm.people, PersonStatus, k);
                if (strcmp(ps->person->id, pid) == 0) who = ps;
            }
            const SharedPerson *op = shared_person(old, pid);
            gboolean bad = FALSE;
            if (!who) bad = fail(err, "Pagamentos registrados", "%s tem pagamentos registrados. Exclua os pagamentos antes de remover essa pessoa.",
                                 op ? op->name : "um participante") || TRUE;
            else if (who->is_payer) bad = fail(err, "Pagamentos registrados", "%s tem pagamentos registrados e não pode ser quem pagou. Exclua os pagamentos antes.",
                                               who->person->name) || TRUE;
            else if (who->paid > who->owed) {
                g_autofree char *mp = fmt(who->paid), *mo = fmt(who->owed);
                bad = fail(err, "Pagamentos registrados", "%s já devolveu %s, mais do que a nova parte (%s). Exclua algum pagamento antes.",
                           who->person->name, mp, mo) || TRUE;
            }
            if (bad) { shared_summary_clear(&sm); shared_expense_free(e); return FALSE; }
        }
        shared_summary_clear(&sm);
        for (guint i = 0; i < s->shared->len; i++)
            if (s->shared->pdata[i] == old) { shared_expense_free(old); s->shared->pdata[i] = e; break; }
    } else {
        g_ptr_array_add(s->shared, e);
    }
    if (new_id) *new_id = g_strdup(e->id);
    return TRUE;
}

gboolean shared_add_payment(AppState *s, const char *expense_id, const char *person_id, const char *value, Day date, OpErr *err) {
    SharedExpense *e = app_shared(s, expense_id);
    if (!e) return fail(err, "Revise os dados", "Despesa não encontrada.");
    SharedSummary sm;
    shared_summary(e, &sm);
    PersonStatus who = {0};
    gboolean found = FALSE;
    for (guint k = 0; k < sm.people->len; k++) {
        PersonStatus *ps = &g_array_index(sm.people, PersonStatus, k);
        if (strcmp(ps->person->id, person_id) == 0) { who = *ps; found = TRUE; }
    }
    shared_summary_clear(&sm);
    if (!found) return fail(err, "Revise os dados", "Participante não encontrado.");
    if (who.is_payer) return fail(err, "Quem pagou", "%s pagou a despesa: não há o que devolver.", who.person->name);
    Cents v = 0;
    if (!money_parse(value ? value : "", &v) || v <= 0) return fail(err, "Valor inválido", "Informe um valor maior que zero. Ex.: 50,00");
    Cents rem = person_remaining(&who);
    if (rem == 0) return fail(err, "Já quitado", "%s já quitou a parte dele.", who.person->name);
    if (v > rem) { g_autofree char *m = fmt(rem); return fail(err, "Valor acima do devido", "%s deve %s. Informe até esse valor.", who.person->name, m); }
    if (date == DAY_NONE) return fail(err, "Data inválida", "Informe a data do pagamento.");
    if (e->payments->len >= SHARED_PAYMENTS_MAX) return fail(err, "Limite atingido", "Limite de %d pagamentos nesta despesa.", SHARED_PAYMENTS_MAX);
    g_autofree char *id = ids_new();
    g_ptr_array_add(e->payments, shared_payment_new(id, person_id, v, date));
    return TRUE;
}

gboolean shared_settle(AppState *s, const char *expense_id, const char *person_id, Day date, OpErr *err) {
    SharedExpense *e = app_shared(s, expense_id);
    if (!e) return fail(err, "Revise os dados", "Despesa não encontrada.");
    SharedSummary sm;
    shared_summary(e, &sm);
    Cents rem = -1;
    for (guint k = 0; k < sm.people->len; k++) {
        PersonStatus *ps = &g_array_index(sm.people, PersonStatus, k);
        if (strcmp(ps->person->id, person_id) == 0) rem = person_remaining(ps);
    }
    shared_summary_clear(&sm);
    if (rem < 0) return fail(err, "Revise os dados", "Participante não encontrado.");
    char b[48];
    return shared_add_payment(s, expense_id, person_id, money_input(rem, b), date, err);
}

void shared_delete_payment(AppState *s, const char *expense_id, const char *payment_id) {
    SharedExpense *e = app_shared(s, expense_id);
    for (guint i = 0; e && i < e->payments->len; i++)
        if (strcmp(((SharedPayment *)e->payments->pdata[i])->id, payment_id) == 0) { g_ptr_array_remove_index(e->payments, i); return; }
}

void shared_delete(AppState *s, const char *id) {
    for (guint i = 0; i < s->shared->len; i++)
        if (strcmp(((SharedExpense *)s->shared->pdata[i])->id, id) == 0) { g_ptr_array_remove_index(s->shared, i); return; }
}
