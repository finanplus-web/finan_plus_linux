/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Dívidas (Android 1.18, core/Debts.kt): empréstimos e financiamentos são lançamentos da categoria "Dívidas"
 * (ou do antigo "Empréstimo"/"Financiamento"), normalmente em parcelas. Nada novo é gravado: as dívidas são
 * montadas dos lançamentos que já existem, agrupando as parcelas do mesmo parcelamento (ou a mesma descrição).
 */
#pragma once
#include "model.h"

#define DEBT_CATEGORY "Dívidas"

typedef struct {
    char *name;
    GPtrArray *parcels; /* Tx* (do estado, sem posse), por data */
    Tx *next;           /* parcela pendente mais antiga; NULL = quitada */
    int pending_count, paid_count, total_count;
    Cents pending_total;
} Debt;

gboolean debt_is_category(const char *category);
/* Debt* com free func: as abertas primeiro (pela próxima parcela), depois as quitadas */
GPtrArray *debts_list(const AppState *s);
void debt_free(Debt *d);
#define debt_done(d) ((d)->pending_count == 0)
/* "Cartão de Crédito", "Cartão", "Limite Especial" e "Cheque especial" eram categorias; hoje cartão é forma de
 * pagamento e limite especial é da conta (Android 1.11) */
gboolean category_is_payment_like(const char *c);
/* Migração das categorias da 1.11 do Android (uma vez por computador, ao abrir, e ao restaurar um backup antigo):
 * as formas de pagamento antigas saem da lista de despesas (os lançamentos guardam o nome) e "Empréstimo" (e
 * parecidos) vira "Dívidas", com lançamentos, recorrências e limites. TRUE se mudou algo. */
gboolean categories_migrate(AppState *s);

/* "1 dívida · parcela de R$ 121,40 em 13/11"; NULL sem dívidas abertas. [money] formata (respeita "Ocultar valores"). g_free */
char *debts_summary(const AppState *s, char *(*money)(Cents));
