/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Despesas compartilhadas (Android core/Shared.kt, DESPESAS-COMPARTILHADAS.md): uma despesa paga por uma pessoa
 * e dividida com outras. Quem pagou recebe de cada participante a parte dele; os pagamentos podem ser parciais.
 * Não mexe no saldo das contas nem nos lançamentos.
 */
#pragma once
#include "model.h"
#include "ops.h"

#define SHARED_NAME_MAX 60
#define SHARED_PERSON_MAX 40
#define SHARED_NOTE_MAX 500
#define SHARED_PEOPLE_MAX 50
#define SHARED_PAYMENTS_MAX 500

typedef enum { PERSON_NONE, PERSON_PAID, PERSON_PARTIAL, PERSON_PENDING } PersonState;
typedef enum { SHARED_OPEN, SHARED_PARTIAL, SHARED_SETTLED } SharedState;

typedef struct {
    const SharedPerson *person;
    gboolean is_payer;
    Cents owed, paid;
} PersonStatus;
#define person_remaining(p) MAX(0, (p)->owed - (p)->paid)
PersonState person_state(const PersonStatus *p);
const char *person_state_label(PersonState s);

typedef struct {
    GArray *people; /* PersonStatus */
    Cents to_receive, received;
} SharedSummary;
#define shared_pending(sm) MAX(0, (sm)->to_receive - (sm)->received)
void shared_summary(const SharedExpense *e, SharedSummary *out);
void shared_summary_clear(SharedSummary *s);
SharedState shared_state(const SharedSummary *s);
const char *shared_state_label(SharedState s);
/* soma de todas as despesas: o que falta receber e o que já foi recebido */
void shared_totals(const AppState *s, Cents *pending, Cents *received);
/* histórico: mais recentes primeiro (sem posse) */
GPtrArray *shared_sorted(const AppState *s);
SharedExpense *app_shared(const AppState *s, const char *id);
const SharedPerson *shared_person(const SharedExpense *e, const char *id);

/* formulário: [id] "" = participante novo; [share] em texto (só na divisão personalizada) */
typedef struct { const char *id, *name, *share; } SharedPersonDraft;
typedef struct {
    const char *name, *total;
    Day date;
    SplitMode split;
    const SharedPersonDraft *people;
    int n_people;
    int payer_index;
    const char *note;
} SharedDraft;

/* cria ([edit_id] NULL) ou altera; em *new_id (opcional) o id salvo (g_free) */
gboolean shared_save(AppState *s, const char *edit_id, const SharedDraft *d, char **new_id, OpErr *err);
gboolean shared_add_payment(AppState *s, const char *expense_id, const char *person_id, const char *value, Day date, OpErr *err);
gboolean shared_settle(AppState *s, const char *expense_id, const char *person_id, Day date, OpErr *err);
void shared_delete_payment(AppState *s, const char *expense_id, const char *payment_id);
void shared_delete(AppState *s, const char *id);
