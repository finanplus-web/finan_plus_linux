/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ops.h"
#include "debts.h"
#include "finance.h"
#include "goals.h"
#include "assist.h"
#include <string.h>
#include <stdlib.h>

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
#define REVISE "Revise os dados"

/* o que vai mudar nas quantidades cabe nos limites? (só conta quando a coleção cresce) */
static gboolean room(const AppState *s, AppCounts after, OpErr *err) {
    const char *e = app_growth_error(app_counts(s), after);
    return e ? fail(err, "Limite atingido", "%s Exclua itens antigos antes de criar novos.", e) : TRUE;
}
/* trocar valores que somam [minus] por outros que somam [plus] mantém o total no limite seguro? */
static gboolean money_room(const AppState *s, Cents minus, Cents plus, OpErr *err) {
    return app_money_fits(s, minus, plus) ? TRUE
        : fail(err, "Limite financeiro excedido", "O total dos valores excede o limite seguro. Reduza algum valor antes de salvar.");
}

/* Data efetiva se realizado; data prevista se pendente (igual ao Android). */
static void tx_dates(const Tx *old, Day requested, gboolean paid, gboolean card, Day today, Day *date, Day *sched) {
    *sched = DAY_NONE;
    if (card) { *date = requested; return; }
    if (!paid) { *date = old && old->paid && old->scheduled_date != DAY_NONE ? old->scheduled_date : requested; return; }
    if (old) {
        if (!old->paid) { *date = today; *sched = old->date != today ? old->date : DAY_NONE; return; }
        /* já pago e editado para uma data futura: entra hoje e guarda a data escolhida como prevista, como no
         * lançamento novo. Pago com data futura deixava o saldo atual diferente do saldo do dia (gráfico, relatórios). */
        if (requested > today) { *date = today; *sched = requested; return; }
        *date = requested; *sched = old->scheduled_date; return;
    }
    if (requested > today) { *date = today; *sched = requested; return; }
    *date = requested;
}

static gboolean blank(const char *s) {
    if (!s) return TRUE;
    for (; *s; s++) if (!g_ascii_isspace(*s)) return FALSE;
    return TRUE;
}

/* inteiro simples ("12", com espaços em volta); FALSE se não for número */
static gboolean parse_int(const char *s, int *out) {
    if (!s) return FALSE;
    g_autofree char *t = g_strstrip(g_strdup(s));
    if (!*t || strlen(t) > 9) return FALSE;
    const char *p = t;
    if (*p == '-' || *p == '+') p++;
    if (!*p) return FALSE;
    for (const char *q = p; *q; q++) if (!g_ascii_isdigit(*q)) return FALSE;
    *out = atoi(t);
    return TRUE;
}

/* Anotação limpa (Android Tx.cleanNote): quebras do Windows viram \n, sem espaços nas pontas, até NOTE_MAX caracteres. */
static char *clean_note(const char *raw) {
    GString *g = g_string_new(NULL);
    for (const char *p = raw; *p; p++) {
        if (*p == '\r') { g_string_append_c(g, '\n'); if (p[1] == '\n') p++; }
        else g_string_append_c(g, *p);
    }
    char *s = g_strstrip(g_string_free(g, FALSE));
    if (g_utf8_strlen(s, -1) > NOTE_MAX) { char *cut = g_utf8_substring(s, 0, NOTE_MAX); g_free(s); s = g_strchomp(cut); }
    return s;
}

/* ------------------------------------------------------------------ lançamentos */

/* ------------------------------------------------------------------ fatura da compra (FATURA-DA-COMPRA.md) */

/* parcela seguinte da mesma compra no mesmo cartão (pelo número da parcela; sem número, pela data) */
static gboolean later_in_group(const Tx *t, const Tx *o) {
    if (o == t || !t->group_id[0] || strcmp(o->group_id, t->group_id) != 0 || strcmp(o->card_id, t->card_id) != 0) return FALSE;
    return (t->parcel_n > 0 && o->parcel_n > 0) ? o->parcel_n > t->parcel_n : o->date > t->date;
}

/* a compra vai [months] faturas para frente (ou para trás); volta a automática quando coincide */
static void shift_invoice(const AppState *s, Tx *t, int months) {
    Card *c = app_card(s, t->card_id);
    if (!c) return;
    Ym target = tx_invoice_ym(c, t) + months;
    t->invoice = target == invoice_ym(c, t->date) ? YM_NONE : target;
}

gboolean ops_move_invoice(AppState *s, const char *id, int months, OpErr *err) {
    Tx *t = app_tx(s, id);
    if (!t) return fail(err, REVISE, "Lançamento não encontrado.");
    if (!t->card_id[0] || t->kind != KIND_EXPENSE) return fail(err, "Mover de fatura", "Só compras no cartão têm fatura.");
    if (!app_card(s, t->card_id)) return fail(err, "Mover de fatura", "O cartão desta compra não existe mais.");
    if (months == 0 || ABS(months) > 24) return fail(err, "Mover de fatura", "Escolha a fatura anterior ou a seguinte.");
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *o = s->txs->pdata[i];
        if (later_in_group(t, o)) shift_invoice(s, o, months);
    }
    shift_invoice(s, t, months);
    return TRUE;
}

gboolean ops_save_tx(AppState *s, const char *edit_id, const TxDraft *d, Day today, OpErr *err) {
    Cents value = 0;
    gboolean value_ok = money_parse(d->value, &value);
    gboolean card = d->kind == KIND_EXPENSE && d->card_id && d->card_id[0];
    if (!value_ok || value <= 0) return fail(err, "Valor inválido", "Informe um valor maior que zero. Ex.: 59,90");
    if (d->date == DAY_NONE) return fail(err, "Data inválida", "Informe uma data válida.");
    if (d->refund && !card)
        return fail(err, "Estorno no cartão", "O estorno é um valor devolvido na fatura: escolha o cartão em \"Pagar com\".");
    if (d->refund && (d->reps > 1 || d->recurring))
        return fail(err, "Estorno no cartão", "Estorno não tem parcelas nem repetição. Lance cada estorno no dia em que ele apareceu na fatura.");
    /* estorno: valor negativo na fatura (abate as compras do cartão e o gasto da categoria) */
    if (d->refund) value = -value;
    g_autofree char *note = d->note ? clean_note(d->note) : NULL;
    if (card && !app_card(s, d->card_id)) return fail(err, "Sem cartão", "Cadastre um cartão em Meu dinheiro antes de lançar no cartão.");
    const char *account_id = app_account(s, d->account_id) ? d->account_id : ((Account *)s->accounts->pdata[0])->id;
    const char *category = blank(d->category) ? app_first_category(s, d->kind) : d->category;
    /* descrição é opcional: em branco, a categoria serve de rótulo na lista */
    g_autofree char *desc0 = str_clean(d->desc, 200);
    g_autofree char *desc = *desc0 ? g_strdup(desc0) : str_clean(category, 200);
    const char *card_id = card ? d->card_id : "";
    gboolean paid = card || d->paid;

    if (edit_id) {
        Tx *t = app_tx(s, edit_id);
        if (!t) return fail(err, REVISE, "Lançamento não encontrado.");
        /* transferência e reserva para meta têm editor próprio (o par e a meta precisam mudar juntos) */
        if (tx_is_transfer(t) || tx_is_goal(t))
            return fail(err, REVISE, "Transferências e reservas para metas são editadas no próprio editor delas.");
        /* valida antes de mudar qualquer campo: salvamento recusado não pode deixar o lançamento alterado */
        if (!money_room(s, ABS(t->value), ABS(value), err)) return FALSE;
        if (note) tx_set_str(&t->note, note);
        /* fatura antes da edição, em meses depois da da data (para levar as parcelas seguintes junto) */
        g_autofree char *old_card = g_strdup(t->card_id);
        Card *oc = old_card[0] ? app_card(s, old_card) : NULL;
        int old_k = oc ? tx_invoice_ym(oc, t) - invoice_ym(oc, t->date) : 0;
        g_autofree char *acc = g_strdup(account_id), *cat = g_strdup(category), *cid = g_strdup(card_id);
        tx_set_str(&t->desc, desc);
        t->value = value;
        tx_set_str(&t->category, cat);
        tx_set_str(&t->account_id, acc);
        if (t->card_payment[0]) { t->paid = TRUE; t->date = d->date; }
        else {
            Day date, sched;
            tx_dates(t, d->date, paid, card, today, &date, &sched);
            t->kind = d->kind;
            t->paid = paid;
            t->date = date;
            t->scheduled_date = sched;
            tx_set_str(&t->card_id, cid);
            /* fatura (FATURA-DA-COMPRA.md): a escolhida agora; sem escolha, a que já tinha (no mesmo cartão) */
            Card *nc = card ? app_card(s, cid) : NULL;
            Ym want = !nc ? YM_NONE : d->invoice_set ? d->invoice : strcmp(old_card, cid) == 0 ? t->invoice : YM_NONE;
            t->invoice = (nc && want != YM_NONE && want != invoice_ym(nc, t->date)) ? want : YM_NONE;
            /* parcela movida de fatura pela tela do lançamento: as parcelas seguintes da compra vão junto */
            if (d->invoice_set && nc && oc && strcmp(old_card, cid) == 0 && t->group_id[0]) {
                int shift = (tx_invoice_ym(nc, t) - invoice_ym(nc, t->date)) - old_k;
                if (shift) for (guint i = 0; i < s->txs->len; i++) {
                    Tx *o = s->txs->pdata[i];
                    if (later_in_group(t, o)) shift_invoice(s, o, shift);
                }
            }
        }
        return TRUE;
    }

    int n = CLAMP(d->reps, 1, 60);
    if (n > 1 && d->recurring) return fail(err, "Revise o lançamento", "Escolha parcelas ou repetição mensal, não os dois.");
    Cents values[60];
    if (n > 1) {
        if (d->reps_mode == REPS_EACH) for (int i = 0; i < n; i++) values[i] = value;
        else split_installments(value, n, values);
        for (int i = 0; i < n; i++)
            if (values[i] <= 0) return fail(err, "Valor inválido", "O valor é pequeno demais para tantas parcelas.");
    }
    AppCounts after = app_counts(s);
    after.txs += n;
    if (d->recurring) after.recurring++;
    if (!room(s, after, err)) return FALSE;
    Cents added = 0;
    for (int i = 0; i < n; i++) added += n > 1 ? values[i] : ABS(value);
    if (!money_room(s, 0, added + (d->recurring ? value : 0), err)) return FALSE;
    Day entry_date, sched;
    tx_dates(NULL, d->date, paid, card, today, &entry_date, &sched);
    /* fatura escolhida (FATURA-DA-COMPRA.md): quantos meses depois (ou antes) da automática */
    Card *cc = card ? app_card(s, card_id) : NULL;
    int inv_shift = (cc && d->invoice_set && d->invoice != YM_NONE) ? d->invoice - invoice_ym(cc, entry_date) : 0;
    if (n > 1) {
        g_autofree char *group = ids_new();
        g_autofree char *acc = g_strdup(account_id), *cat = g_strdup(category);
        for (int i = 0; i < n; i++) {
            g_autofree char *id = ids_new();
            g_autofree char *suffix = g_strdup_printf(" (%d/%d)", i + 1, n);
            g_autofree char *base = str_clean(desc, 200 - (int)strlen(suffix));
            g_autofree char *pdesc = g_strconcat(g_strchomp(base), suffix, NULL);
            gboolean ipaid = card || (i == 0 && d->paid);
            Tx *t = tx_new(id, d->kind, values[i], i == 0 ? entry_date : day_plus_months_clamped(d->date, i), pdesc, cat,
                           ipaid, acc, card_id);
            if (i == 0 && ipaid) t->scheduled_date = sched;
            if (inv_shift) t->invoice = invoice_ym(cc, t->date) + inv_shift;
            /* a anotação vale para a compra toda: vai em cada parcela */
            if (note) tx_set_str(&t->note, note);
            tx_set_str(&t->group_id, group);
            t->parcel_n = i + 1;
            t->parcel_total = n;
            g_ptr_array_add(s->txs, t);
        }
    } else {
        g_autofree char *id = ids_new();
        Tx *t = tx_new(id, d->kind, value, entry_date, desc, category, paid, account_id, card_id);
        t->scheduled_date = sched;
        if (inv_shift) t->invoice = invoice_ym(cc, entry_date) + inv_shift;
        if (note) tx_set_str(&t->note, note);
        g_ptr_array_add(s->txs, t);
    }
    if (d->recurring) {
        g_autofree char *rid = ids_new();
        g_ptr_array_add(s->recurring, recurring_new(rid, d->kind, desc, value, category, account_id, card_id,
                                                    day_dom(d->date), TRUE, d->date, day_ym(d->date)));
    }
    return TRUE;
}

int ops_later_parcels(const AppState *s, const char *id) {
    Tx *t = app_tx(s, id);
    if (!t || !t->group_id[0]) return 0;
    int n = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *o = s->txs->pdata[i];
        if (o != t && strcmp(o->group_id, t->group_id) == 0 && o->date >= t->date) n++;
    }
    return n;
}

void ops_delete_tx(AppState *s, const char *id, gboolean with_later) {
    Tx *t = app_tx(s, id);
    if (!t) return;
    g_autofree char *group = g_strdup(t->group_id);
    /* transferência: os dois lados saem juntos, senão o dinheiro some de uma conta sem chegar na outra */
    g_autofree char *transfer = g_strdup(t->transfer_id);
    Day date = t->date;
    for (guint i = s->txs->len; i-- > 0;) {
        Tx *o = s->txs->pdata[i];
        gboolean kill = o == t || (transfer[0] && strcmp(o->transfer_id, transfer) == 0)
            || (with_later && group[0] && strcmp(o->group_id, group) == 0 && o->date >= date);
        if (!kill) continue;
        /* excluir uma reserva desfaz o valor na meta (guardado diminui, retirada volta) e reabre o mês */
        Goal *g = o->goal_id[0] ? app_goal(s, o->goal_id) : NULL;
        if (g) {
            g->saved = MAX(0, o->kind == KIND_EXPENSE ? g->saved - o->value : g->saved + o->value);
            goal_set_closed(g, day_ym(o->date), FALSE);
        }
        g_ptr_array_remove_index(s->txs, i);
    }
}

/* Compra no cartão e pagamento de fatura não alternam pago/pendente: desmarcar um pagamento de fatura reabria
 * a fatura e deixava o pagamento pendente, descontando o mesmo valor duas vezes (igual ao Android 1.1.1). */
gboolean ops_can_toggle_paid(const Tx *t) { return t && !tx_is_card(t) && tx_is_flow(t) && !tx_is_projected(t); }

void ops_toggle_paid(AppState *s, const char *id, Day today) {
    Tx *t = app_tx(s, id);
    if (!ops_can_toggle_paid(t)) return;
    if (t->paid) {
        t->paid = FALSE;
        if (t->scheduled_date != DAY_NONE) t->date = t->scheduled_date;
        t->scheduled_date = DAY_NONE;
    } else {
        t->paid = TRUE;
        t->scheduled_date = t->date != today ? t->date : DAY_NONE;
        t->date = today;
    }
}

/* ------------------------------------------------------------------ metas */

gboolean ops_save_goal(AppState *s, const char *id, const char *name, const char *target, const char *move,
                       Day deadline, const char *monthly, OpErr *err) {
    return ops_save_goal_ex(s, id, name, target, move, deadline, monthly, FALSE, NULL, DAY_NONE, err);
}

gboolean ops_save_goal_ex(AppState *s, const char *id, const char *name, const char *target, const char *move,
                          Day deadline, const char *monthly, gboolean from_account, const char *account_id, Day today, OpErr *err) {
    return ops_save_goal_full(s, id, name, target, move, deadline, monthly, from_account, account_id, today, -1, err);
}

Tx *goal_tx_new(const char *goal_name, const char *goal_id, Cents moved, const char *account_id, Day date, const char *prefix) {
    g_autofree char *nid = ids_new();
    g_autofree char *full = g_strdup_printf("%s › %s", prefix ? prefix : moved > 0 ? "Meta" : "Retirada da meta", goal_name);
    g_autofree char *desc = str_clean(full, 200);
    Tx *t = tx_new(nid, moved > 0 ? KIND_EXPENSE : KIND_INCOME, ABS(moved), date, desc, GOAL_CAT, TRUE, account_id, "");
    tx_set_str(&t->goal_id, goal_id);
    return t;
}

gboolean ops_save_goal_full(AppState *s, const char *id, const char *name, const char *target, const char *move, Day deadline,
                            const char *monthly, gboolean from_account, const char *account_id, Day today, int outside, OpErr *err) {
    g_autofree char *n = str_clean(name, 60);
    Cents t = 0, m = 0, mv = 0;
    gboolean t_ok = money_parse(target, &t);
    gboolean m_ok = blank(monthly) ? TRUE : money_parse(monthly, &m);
    if (!*n) return fail(err, REVISE, "Informe o nome da meta.");
    if (!t_ok || t <= 0) return fail(err, REVISE, "Informe um valor de meta maior que zero. Ex.: 1500,50");
    if (!m_ok || m < 0) return fail(err, REVISE, "Contribuição mensal inválida.");
    if (!blank(move) && !money_parse(move, &mv)) return fail(err, REVISE, "Valor a guardar inválido.");
    /* conta escolhida na meta: só quando quem chama disse onde ela é guardada */
    const char *keep = outside == 0 && account_id && app_account(s, account_id) ? account_id : "";
    if (!id) {
        if (mv < 0) return fail(err, REVISE, "Valor a guardar inválido.");
        if (mv > t) return fail(err, REVISE, "O valor para começar é maior do que a meta.");
        AppCounts after = app_counts(s); after.goals++;
        if (!room(s, after, err) || !money_room(s, 0, t + m, err)) return FALSE;
        g_autofree char *nid = ids_new();
        Goal *g = goal_new(nid, n, t, 0, deadline, m);
        tx_set_str(&g->account, keep);
        g->outside = outside == 1;
        g_ptr_array_add(s->goals, g);
        if (mv > 0 && today != DAY_NONE && !goal_month_save(s, nid, day_ym(today), mv, today, FALSE, err)) {
            g_ptr_array_remove(s->goals, g);
            return FALSE;
        }
        return TRUE;
    }
    Goal *g = app_goal(s, id);
    if (!g) return TRUE;
    Cents saved = MAX(0, g->saved + mv);
    if (saved > MONEY_MAX_ABS) return fail(err, "Limite financeiro excedido", "O valor guardado excede o limite seguro.");
    /* o que mudou de fato (uma retirada maior que o guardado para no zero) */
    Cents moved = saved - g->saved;
    gboolean tx = from_account && moved != 0 && today != DAY_NONE;
    if (!money_room(s, g->target + g->saved + g->monthly, t + saved + m + (tx ? ABS(moved) : 0), err)) return FALSE;
    if (tx) {
        AppCounts after = app_counts(s); after.txs++;
        if (!room(s, after, err)) return FALSE;
    }
    tx_set_str(&g->name, n);
    g->target = t;
    g->deadline = deadline;
    g->monthly = m;
    g->saved = saved;
    if (outside >= 0) {
        g->outside = outside == 1;
        if (*keep) tx_set_str(&g->account, keep);
    }
    if (tx) {
        const char *acc = account_id && app_account(s, account_id) ? account_id : ((Account *)s->accounts->pdata[0])->id;
        g_ptr_array_add(s->txs, goal_tx_new(g->name, g->id, moved, acc, today, NULL));
    } else if (moved != 0 && today != DAY_NONE) {
        /* guardado sem sair da conta: fica anotado no mês, para a tela da meta saber que ele foi feito */
        goal_set_mark(g, day_ym(today), MAX(0, goal_mark(g, day_ym(today)) + moved));
    }
    return TRUE;
}

/* ------------------------------------------------------------------ transferências */

gboolean ops_transfer_legs(const AppState *s, const char *transfer_id, Tx **out, Tx **into) {
    *out = *into = NULL;
    if (!transfer_id || !*transfer_id) return FALSE;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (strcmp(t->transfer_id, transfer_id) != 0) continue;
        if (t->kind == KIND_EXPENSE) *out = t; else *into = t;
    }
    return *out && *into;
}

gboolean ops_save_transfer(AppState *s, const char *transfer_id, const char *from_id, const char *to_id, const char *value,
                           Day date, const char *desc, Day today, OpErr *err) {
    if (s->accounts->len < 2) return fail(err, "Uma conta só", "Cadastre outra conta em Meu dinheiro para transferir entre elas.");
    Cents v = 0;
    if (!money_parse(value, &v) || v <= 0) return fail(err, "Valor inválido", "Informe um valor maior que zero. Ex.: 250,00");
    if (date == DAY_NONE) return fail(err, "Data inválida", "Informe uma data válida.");
    if (date > today) return fail(err, "Data no futuro", "A transferência entra no saldo na hora. Lance no dia em que ela acontecer.");
    if (!app_account(s, from_id) || !app_account(s, to_id)) return fail(err, "Conta não encontrada", "Escolha a conta de origem e a de destino.");
    if (strcmp(from_id, to_id) == 0) return fail(err, "Mesma conta", "A conta de origem e a de destino precisam ser diferentes.");
    g_autofree char *d0 = str_clean(desc, 200);
    const char *text = *d0 ? d0 : TRANSFER_CAT;
    g_autofree char *from = g_strdup(from_id), *to = g_strdup(to_id);
    if (transfer_id) {
        Tx *out, *into;
        if (!ops_transfer_legs(s, transfer_id, &out, &into)) return fail(err, REVISE, "Transferência não encontrada.");
        if (!money_room(s, out->value + into->value, v + v, err)) return FALSE;
        Tx *legs[2] = {out, into};
        for (int i = 0; i < 2; i++) { legs[i]->value = v; legs[i]->date = date; tx_set_str(&legs[i]->desc, text); }
        tx_set_str(&out->account_id, from);
        tx_set_str(&into->account_id, to);
        return TRUE;
    }
    AppCounts after = app_counts(s);
    after.txs += 2;
    if (!room(s, after, err) || !money_room(s, 0, v + v, err)) return FALSE;
    g_autofree char *tid = ids_new();
    for (int i = 0; i < 2; i++) {
        g_autofree char *id = ids_new();
        Tx *t = tx_new(id, i == 0 ? KIND_EXPENSE : KIND_INCOME, v, date, text, TRANSFER_CAT, TRUE, i == 0 ? from : to, "");
        tx_set_str(&t->transfer_id, tid);
        g_ptr_array_add(s->txs, t);
    }
    return TRUE;
}

/* Quanto desta meta saiu das contas pelo Finan+ e ainda não voltou (Android Ops.goalFromAccounts). */
Cents ops_goal_from_accounts(const AppState *s, const char *id) {
    Goal *g = app_goal(s, id);
    if (!g) return 0;
    Cents net = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (strcmp(t->goal_id, id) == 0) net += t->kind == KIND_EXPENSE ? t->value : -t->value;
    }
    return CLAMP(net, 0, g->saved);
}

/* Exclui a meta. O que saiu das contas para ela volta para a conta do último depósito ("Meta excluída › nome"),
 * como no Android; os lançamentos antigos ficam no histórico. */
void ops_delete_goal(AppState *s, const char *id, Day today) {
    Goal *g = app_goal(s, id);
    if (!g) return;
    Cents back = ops_goal_from_accounts(s, id);
    if (back > 0) {
        const char *acc = NULL;
        Day last = DAY_NONE;
        for (guint i = 0; i < s->txs->len; i++) {
            Tx *t = s->txs->pdata[i];
            if (strcmp(t->goal_id, id) == 0 && t->kind == KIND_EXPENSE && (last == DAY_NONE || t->date > last)) { last = t->date; acc = t->account_id; }
        }
        if (!acc || !app_account(s, acc)) acc = ((Account *)s->accounts->pdata[0])->id;
        g_ptr_array_add(s->txs, goal_tx_new(g->name, id, -back, acc, today, "Meta excluída"));
    }
    g_ptr_array_remove(s->goals, g);
}

/* ------------------------------------------------------------------ contas */

gboolean ops_save_account(AppState *s, const char *id, const char *name, const char *initial, OpErr *err) {
    const Account *a = app_account(s, id);
    return ops_save_account_ex(s, id, name, initial, a ? a->in_total : TRUE, err);
}

gboolean ops_save_account_ex(AppState *s, const char *id, const char *name, const char *initial, gboolean in_total, OpErr *err) {
    g_autofree char *n = str_clean(name, 40);
    Cents ini = 0;
    gboolean ok = blank(initial) ? TRUE : money_parse(initial, &ini);
    if (!*n) return fail(err, REVISE, "Informe o nome da conta.");
    if (!ok) return fail(err, REVISE, "Saldo inicial inválido. Ex.: 1.250,00 ou -300");
    if (!in_total) {
        gboolean other = FALSE;
        for (guint i = 0; i < s->accounts->len; i++) {
            const Account *o = s->accounts->pdata[i];
            if (o->in_total && g_strcmp0(o->id, id) != 0) other = TRUE;
        }
        if (!other) return fail(err, "Saldo atual", "Deixe pelo menos uma conta contando no Saldo atual.");
    }
    if (!id) {
        AppCounts after = app_counts(s); after.accounts++;
        if (!room(s, after, err) || !money_room(s, 0, ABS(ini), err)) return FALSE;
        g_autofree char *nid = ids_new();
        Account *na = account_new(nid, n, ini);
        na->in_total = in_total;
        g_ptr_array_add(s->accounts, na);
        return TRUE;
    }
    Account *a = app_account(s, id);
    if (a && !money_room(s, ABS(a->initial), ABS(ini), err)) return FALSE;
    if (a) { tx_set_str(&a->name, n); a->initial = ini; a->in_total = in_total; }
    return TRUE;
}

gboolean ops_delete_account(AppState *s, const char *id, gboolean check_only, OpErr *err) {
    if (s->accounts->len <= 1) return fail(err, "Conta necessária", "Mantenha pelo menos uma conta.");
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (strcmp(t->account_id, id) == 0 && !tx_is_card(t))
            return fail(err, "Conta em uso", "Mova ou exclua os lançamentos desta conta antes.");
    }
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (strcmp(r->account_id, id) == 0 && !r->card_id[0])
            return fail(err, "Conta em uso", "Há recorrências usando esta conta. Edite ou exclua essas recorrências antes.");
    }
    Account *a = app_account(s, id);
    if (!a || check_only) return TRUE;
    g_ptr_array_remove(s->accounts, a);
    const char *first = ((Account *)s->accounts->pdata[0])->id;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (strcmp(t->account_id, id) == 0) tx_set_str(&t->account_id, first);
    }
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (strcmp(r->account_id, id) == 0) tx_set_str(&r->account_id, first);
    }
    for (guint i = 0; i < s->goals->len; i++) {
        Goal *g = s->goals->pdata[i];
        if (strcmp(g->account, id) == 0) tx_set_str(&g->account, "");
    }
    /* a conta que sobrou era a isolada: ela volta a contar, senão o Saldo atual ficaria sem nenhuma */
    gboolean any = FALSE;
    for (guint i = 0; i < s->accounts->len; i++) any |= ((Account *)s->accounts->pdata[i])->in_total;
    if (!any) ((Account *)s->accounts->pdata[0])->in_total = TRUE;
    return TRUE;
}

/* ------------------------------------------------------------------ simulações salvas */

char *simulation_auto_name(Cents per, gboolean buy) {
    if (buy) return g_strdup("Compra");
    char b[32];
    return g_strdup_printf("Guardar %s por mês", money_format(per, b));
}

gboolean ops_save_simulation(AppState *s, const char *id, const char *name, Cents start, Cents per, int months, Cents target,
                             gboolean buy, Day today, OpErr *err) {
    if (per <= 0 || months < 1 || months > 600 || target <= 0 || start < 0) return fail(err, REVISE, "Complete a simulação antes de salvar.");
    g_autofree char *n = str_clean(name, 40);
    if (!*n) { g_free(n); n = simulation_auto_name(per, buy); }
    Simulation *old = app_simulation(s, id);
    if (!money_room(s, old ? old->start + old->per + old->target : 0, start + per + target, err)) return FALSE;
    if (old) {
        tx_set_str(&old->name, n);
        old->start = start; old->per = per; old->months = months; old->target = target; old->created = today; old->buy = buy;
        return TRUE;
    }
    AppCounts after = app_counts(s); after.sims++;
    if (!room(s, after, err)) return FALSE;
    g_autofree char *nid = ids_new();
    g_ptr_array_insert(s->sims, 0, simulation_new(nid, n, start, per, months, target, today, buy));
    return TRUE;
}

void ops_delete_simulation(AppState *s, const char *id) {
    Simulation *x = app_simulation(s, id);
    if (x) g_ptr_array_remove(s->sims, x);
}

/* ------------------------------------------------------------------ antecipar parcelas (ANTECIPAR.md) */

static gint cmp_parcel(gconstpointer a, gconstpointer b) {
    const Tx *x = *(Tx *const *)a, *y = *(Tx *const *)b;
    return x->date != y->date ? (x->date < y->date ? -1 : 1) : x->parcel_n - y->parcel_n;
}

GPtrArray *ops_future_parcels(const AppState *s, const char *id, Day today) {
    GPtrArray *out = g_ptr_array_new();
    const Tx *t = app_tx(s, id);
    if (!t || !t->group_id[0] || !tx_is_card(t) || t->value <= 0) return out;
    const Card *c = app_card(s, t->card_id);
    if (!c) return out;
    Ym open = invoice_ym(c, today);
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *o = s->txs->pdata[i];
        if (strcmp(o->group_id, t->group_id) == 0 && strcmp(o->card_id, t->card_id) == 0 && o->value > 0 && tx_invoice_ym(c, o) > open) g_ptr_array_add(out, o);
    }
    g_ptr_array_sort(out, cmp_parcel);
    return out;
}

gboolean ops_anticipate_parcels(AppState *s, const char *id, int count, const char *discount, Day today, gboolean pay_now,
                                const char *account_id, OpErr *err) {
    static const char *const T = "Antecipar parcelas", *const D = "Desconto inválido";
    g_autoptr(GPtrArray) f = ops_future_parcels(s, id, today);
    if (!f->len) return fail(err, T, "Esta compra não tem parcelas em faturas futuras para antecipar.");
    if (count < 1 || count > (int)f->len) return fail(err, T, "Escolha de 1 a %u parcelas.", f->len);
    Cents sum = 0, off = 0;
    for (guint i = f->len - (guint)count; i < f->len; i++) sum += ((Tx *)f->pdata[i])->value;
    char b[32];
    if (!blank(discount) && !money_parse(discount, &off)) return fail(err, D, "Informe o desconto em reais. Ex.: 12,34");
    if (off < 0) return fail(err, D, "O desconto não pode ser negativo.");
    if (off >= sum) return fail(err, D, "O desconto precisa ser menor que o valor das parcelas antecipadas (%s).", money_format(sum, b));
    AppCounts after = app_counts(s);
    after.txs += (off > 0) + (pay_now ? 1 : 0);
    if (!room(s, after, err) || !money_room(s, 0, off + (pay_now ? sum - off : 0), err)) return FALSE;
    const Tx *first = f->pdata[f->len - (guint)count];
    g_autofree char *raw = text_clean_parcel(first->desc);
    const char *name = g_strstrip(raw);
    /* antecipada antes: o nome da compra continua sendo o dela */
    if (g_str_has_prefix(name, ANTICIPATED)) name += strlen(ANTICIPATED);
    const char *own = app_account(s, first->account_id) ? first->account_id : ((Account *)s->accounts->pdata[0])->id;
    if (off > 0) {
        g_autofree char *nid = ids_new(), *full = g_strdup_printf("Desconto da antecipação · %s", name), *desc = str_clean(full, 200);
        g_ptr_array_add(s->txs, tx_new(nid, KIND_EXPENSE, -off, today, desc, first->category, TRUE, first->account_id, first->card_id));
    }
    if (pay_now) {
        g_autofree char *nid = ids_new(), *full = g_strdup_printf("Antecipação · %s", name), *desc = str_clean(full, 200);
        Tx *p = tx_new(nid, KIND_EXPENSE, sum - off, today, desc, CARD_PAYMENT_CAT, TRUE,
                       account_id && app_account(s, account_id) ? account_id : own, "");
        tx_set_str(&p->card_payment, first->card_id);
        g_ptr_array_add(s->txs, p);
    }
    for (guint i = f->len - (guint)count; i < f->len; i++) {
        Tx *t = f->pdata[i];
        t->date = today;
        t->scheduled_date = DAY_NONE;
        t->invoice = YM_NONE;
        if (g_str_has_prefix(t->desc, ANTICIPATED)) continue;
        /* o sufixo da parcela continua no fim: o agrupamento das parcelas depende dele */
        g_autofree char *full = g_strconcat(ANTICIPATED, t->desc, NULL), *desc = str_clean(full, 200);
        tx_set_str(&t->desc, desc);
    }
    return TRUE;
}

/* ------------------------------------------------------------------ cartões */

gboolean ops_save_card(AppState *s, const char *id, const char *name, const char *limit, const char *close,
                       const char *due, OpErr *err) {
    g_autofree char *n = str_clean(name, 40);
    Cents lim = 0;
    gboolean lim_ok = blank(limit) ? TRUE : money_parse(limit, &lim);
    int c = 0, d = 0;
    gboolean c_ok = parse_int(close, &c), d_ok = parse_int(due, &d);
    if (!*n) return fail(err, REVISE, "Informe o nome do cartão.");
    if (!lim_ok || lim < 0) return fail(err, REVISE, "Limite inválido.");
    if (!c_ok || !d_ok || c < 1 || c > 31 || d < 1 || d > 31)
        return fail(err, REVISE, "Os dias de fechamento e vencimento devem estar entre 1 e 31.");
    if (!id) {
        AppCounts after = app_counts(s); after.cards++;
        if (!room(s, after, err) || !money_room(s, 0, lim, err)) return FALSE;
        g_autofree char *nid = ids_new();
        g_ptr_array_add(s->cards, card_new(nid, n, lim, c, d));
        return TRUE;
    }
    Card *k = app_card(s, id);
    if (k && !money_room(s, k->limit, lim, err)) return FALSE;
    if (k) { tx_set_str(&k->name, n); k->limit = lim; k->close = c; k->due = d; }
    return TRUE;
}

gboolean ops_delete_card(AppState *s, const char *id, gboolean check_only, OpErr *err) {
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (strcmp(t->card_id, id) == 0 || strcmp(t->card_payment, id) == 0)
            return fail(err, "Cartão em uso",
                        "Este cartão tem compras ou pagamentos registrados. Exclua esses lançamentos antes de excluir o cartão.");
    }
    for (guint i = 0; i < s->recurring->len; i++)
        if (strcmp(((Recurring *)s->recurring->pdata[i])->card_id, id) == 0)
            return fail(err, "Cartão em uso", "Há recorrências usando este cartão. Edite ou exclua essas recorrências antes.");
    Card *c = app_card(s, id);
    if (c && !check_only) g_ptr_array_remove(s->cards, c);
    return TRUE;
}

gboolean ops_pay_invoice(AppState *s, const char *card_id, const char *value, const char *account_id, Day date, OpErr *err) {
    Card *c = app_card(s, card_id);
    if (!c) return fail(err, REVISE, "Cartão não encontrado.");
    Cents v = 0;
    if (!money_parse(value, &v) || v <= 0) return fail(err, REVISE, "Informe um valor maior que zero.");
    if (date == DAY_NONE) return fail(err, REVISE, "Informe uma data válida.");
    const char *acc = app_account(s, account_id) ? account_id : ((Account *)s->accounts->pdata[0])->id;
    AppCounts after = app_counts(s); after.txs++;
    if (!room(s, after, err) || !money_room(s, 0, v, err)) return FALSE;
    g_autofree char *id = ids_new();
    g_autofree char *desc = g_strdup_printf("Pagamento fatura %s", c->name);
    Tx *t = tx_new(id, KIND_EXPENSE, v, date, desc, CARD_PAYMENT_CAT, TRUE, acc, "");
    tx_set_str(&t->card_payment, c->id);
    g_ptr_array_add(s->txs, t);
    return TRUE;
}

/* ------------------------------------------------------------------ recorrências */

/* Ao reativar uma recorrência pausada, os meses parados não geram lançamento: retoma a partir do mês atual.
 * (Antes, reativar em outubro uma recorrência pausada em março criava 7 lançamentos pendentes de uma vez.) */
Ym ops_resumed_last(Ym last, Day today) {
    Ym prev = day_ym(today) - 1;
    return last != YM_NONE && last > prev ? last : prev;
}

gboolean ops_save_recurring(AppState *s, const char *id, Kind kind, const char *desc, const char *value, const char *day,
                            const char *category, const char *account_id, const char *card_id, gboolean active,
                            Day start, Day today, OpErr *err) {
    g_autofree char *ds = str_clean(desc, 120);
    Cents v = 0;
    gboolean v_ok = money_parse(value, &v);
    int dd = 0;
    gboolean d_ok = parse_int(day, &dd);
    if (!*ds) return fail(err, REVISE, "Informe uma descrição.");
    if (!v_ok || v <= 0) return fail(err, REVISE, "Informe um valor maior que zero.");
    if (!d_ok || dd < 1 || dd > 31) return fail(err, REVISE, "O dia deve estar entre 1 e 31.");
    g_autofree char *acc = g_strdup(app_account(s, account_id) ? account_id : ((Account *)s->accounts->pdata[0])->id);
    g_autofree char *card = g_strdup(kind == KIND_EXPENSE && card_id && app_card(s, card_id) ? card_id : "");
    g_autofree char *cat = g_strdup(blank(category) ? app_first_category(s, kind) : category);
    if (!id) {
        if (start == DAY_NONE) return fail(err, REVISE, "Informe a data de início.");
        AppCounts after = app_counts(s); after.recurring++;
        if (!room(s, after, err) || !money_room(s, 0, v, err)) return FALSE;
        g_autofree char *nid = ids_new();
        g_ptr_array_add(s->recurring, recurring_new(nid, kind, ds, v, cat, acc, card, dd, TRUE, start, YM_NONE));
    } else {
        Recurring *r = app_recurring(s, id);
        if (r && !money_room(s, r->value, v, err)) return FALSE;
        if (r) {
            r->kind = kind;
            tx_set_str(&r->desc, ds);
            r->value = v;
            r->day = dd;
            tx_set_str(&r->category, cat);
            tx_set_str(&r->account_id, acc);
            tx_set_str(&r->card_id, card);
            if (!r->active && active) r->last = ops_resumed_last(r->last, today);
            r->active = active;
        }
    }
    generate_recurring(s, today);
    return TRUE;
}

void ops_delete_recurring(AppState *s, const char *id) {
    Recurring *r = app_recurring(s, id);
    if (r) g_ptr_array_remove(s->recurring, r);
}

/* ------------------------------------------------------------------ limites */

static Limit *find_limit(const AppState *s, const char *cat) {
    for (guint i = 0; i < s->limits->len; i++) {
        Limit *l = s->limits->pdata[i];
        if (strcmp(l->category, cat) == 0) return l;
    }
    return NULL;
}

gboolean ops_save_limit(AppState *s, const char *old, const char *category, const char *value, OpErr *err) {
    Cents v = 0;
    gboolean ok = money_parse(value, &v);
    if (blank(category)) return fail(err, REVISE, "Escolha uma categoria.");
    if (!ok || v <= 0) return fail(err, REVISE, "Informe um valor maior que zero.");
    Limit *prev = find_limit(s, old ? old : category);
    if (!money_room(s, prev ? prev->value : 0, v, err)) return FALSE;
    if (old && strcmp(old, category) != 0) {
        Limit *o = find_limit(s, old);
        if (o) g_ptr_array_remove(s->limits, o);
    }
    Limit *l = find_limit(s, category);
    if (l) l->value = v;
    else g_ptr_array_add(s->limits, limit_new(category, v));
    return TRUE;
}

void ops_delete_limit(AppState *s, const char *category) {
    Limit *l = find_limit(s, category);
    if (l) g_ptr_array_remove(s->limits, l);
}

/* ------------------------------------------------------------------ categorias */

gboolean ops_add_category(AppState *s, Kind kind, const char *name, OpErr *err) {
    g_autofree char *n = str_clean(name, 40);
    if (!*n) return fail(err, "Nome vazio", "Digite o nome da categoria.");
    for (guint i = 0; i < s->cats[kind]->len; i++)
        if (str_same_ci(s->cats[kind]->pdata[i], n)) return fail(err, "Categoria duplicada", "Essa categoria já existe.");
    /* como no Android: empréstimos e financiamentos ficam todos em "Dívidas" (é de onde a tela Dívidas lê) */
    if (kind == KIND_EXPENSE && debt_is_category(n) && !str_same_ci(n, DEBT_CATEGORY))
        return fail(err, "Nome reservado", "Use a categoria " DEBT_CATEGORY " para empréstimos e financiamentos.");
    AppCounts after = app_counts(s); after.cats[kind]++;
    if (!room(s, after, err)) return FALSE;
    g_ptr_array_add(s->cats[kind], g_steal_pointer(&n));
    return TRUE;
}

gboolean ops_rename_category(AppState *s, Kind kind, const char *old, const char *name, OpErr *err) {
    g_autofree char *n = str_clean(name, 40);
    if (!*n) return fail(err, "Nome vazio", "Informe um nome.");
    if (strcmp(n, old) == 0) return TRUE;
    for (guint i = 0; i < s->cats[kind]->len; i++) {
        const char *c = s->cats[kind]->pdata[i];
        if (strcmp(c, old) != 0 && str_same_ci(c, n)) return fail(err, "Categoria duplicada", "Essa categoria já existe.");
    }
    g_autofree char *o = g_strdup(old); /* [old] pode apontar para dentro do estado */
    for (guint i = 0; i < s->cats[kind]->len; i++) {
        if (strcmp(s->cats[kind]->pdata[i], o) == 0) {
            g_free(s->cats[kind]->pdata[i]);
            s->cats[kind]->pdata[i] = g_strdup(n);
        }
    }
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind == kind && strcmp(t->category, o) == 0) tx_set_str(&t->category, n);
    }
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (r->kind == kind && strcmp(r->category, o) == 0) tx_set_str(&r->category, n);
    }
    if (kind == KIND_EXPENSE) {
        Limit *l = find_limit(s, o);
        if (l) {
            /* o limite renomeado vai para o fim, como no app Android (LinkedHashMap.put) */
            Cents v = l->value;
            g_ptr_array_remove(s->limits, l);
            Limit *dup = find_limit(s, n);
            if (dup) dup->value = v; else g_ptr_array_add(s->limits, limit_new(n, v));
        }
    }
    return TRUE;
}

gboolean ops_check_delete_category(const AppState *s, Kind kind, const char *name, OpErr *err) {
    if (s->cats[kind]->len <= 1)
        return fail(err, "Categoria necessária", "Mantenha pelo menos uma categoria de %s.", kind == KIND_EXPENSE ? "despesa" : "receita");
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (r->kind == kind && strcmp(r->category, name) == 0)
            return fail(err, "Categoria em uso", "Esta categoria está sendo usada por uma recorrência. Altere ou exclua a recorrência primeiro.");
    }
    return TRUE;
}

void ops_delete_category(AppState *s, Kind kind, const char *name) {
    g_autofree char *n = g_strdup(name);
    for (guint i = s->cats[kind]->len; i-- > 0;)
        if (strcmp(s->cats[kind]->pdata[i], n) == 0) g_ptr_array_remove_index(s->cats[kind], i);
    if (kind == KIND_EXPENSE) ops_delete_limit(s, n);
}

int ops_category_use_count(const AppState *s, Kind kind, const char *name) {
    int n = 0;
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (t->kind == kind && strcmp(t->category, name) == 0) n++;
    }
    return n;
}
