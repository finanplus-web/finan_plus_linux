/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Todas as alterações de dados passam por aqui, com as mesmas validações e mensagens do app
 * Android e do Finan+ web. Cada função valida tudo ANTES de alterar o estado: se devolver
 * FALSE, o estado não foi tocado e [err] traz título e mensagem para o usuário.
 */
#pragma once
#include "model.h"

G_BEGIN_DECLS

typedef struct { char title[96]; char msg[384]; } OpErr;

typedef enum { REPS_TOTAL, REPS_EACH } RepsMode;

typedef struct {
    Kind kind;
    const char *desc;
    const char *value;
    const char *category;
    Day date; /* DAY_NONE = inválida */
    gboolean paid;
    const char *account_id;
    /* vazio = conta/dinheiro */
    const char *card_id;
    int reps;
    RepsMode reps_mode;
    gboolean recurring;
    /* estorno no cartão (Android 1.14): só despesa no cartão, sem parcelas nem repetição; gravado com valor negativo */
    gboolean refund;
    /* anotação livre (NULL = sem mudança ao editar; "" = apagar) */
    const char *note;
    /* fatura escolhida à mão (FATURA-DA-COMPRA.md), valendo só com invoice_set; YM_NONE com invoice_set = automática.
     * Sem invoice_set, um lançamento editado mantém a escolha que tinha. Numa compra parcelada nova, vale para a
     * primeira parcela e as outras seguem uma por mês. */
    gboolean invoice_set;
    Ym invoice;
} TxDraft;

/* [today]: um lançamento novo realizado com data futura passa a contar hoje e guarda a data prevista;
 * confirmar um pendente faz o mesmo (ver scheduled_date). Descrição em branco usa a categoria. */
gboolean ops_save_tx(AppState *s, const char *edit_id, const TxDraft *d, Day today, OpErr *err);
/* lançamento novo só vem como realizado por padrão quando a data é hoje */
#define ops_default_paid(date, today) ((date) == (today))
/* parcelas seguintes do mesmo grupo (para perguntar se exclui junto) */
int ops_later_parcels(const AppState *s, const char *id);
/* Mover uma compra do cartão para a fatura anterior (months = -1) ou a seguinte (+1); as parcelas seguintes vão
 * junto. A data da compra não muda: só a fatura em que ela entra (FATURA-DA-COMPRA.md). */
gboolean ops_move_invoice(AppState *s, const char *id, int months, OpErr *err);
void ops_delete_tx(AppState *s, const char *id, gboolean with_later);
/* ao confirmar, a data vira [today] e a original fica como prevista; ao voltar a pendente, a prevista volta */
void ops_toggle_paid(AppState *s, const char *id, Day today);
gboolean ops_can_toggle_paid(const Tx *t);
Ym ops_resumed_last(Ym last, Day today);

gboolean ops_save_goal(AppState *s, const char *id, const char *name, const char *target, const char *move,
                       Day deadline, const char *monthly, OpErr *err);
/* Como ops_save_goal; com [from_account], o que for guardado sai da conta [account_id] (ou volta para ela, ao retirar)
 * num lançamento de reserva para meta, que não conta como despesa nem receita (Android 1.7). */
/* Completo (METAS.md): [outside] 1 = guardada por fora, 0 = sai da conta, -1 = fica como está. Numa meta nova, [move] é o
 * valor inicial; o que é guardado sem sair da conta fica anotado no mês. */
gboolean ops_save_goal_full(AppState *s, const char *id, const char *name, const char *target, const char *move, Day deadline,
                            const char *monthly, gboolean from_account, const char *account_id, Day today, int outside, OpErr *err);
gboolean ops_save_goal_ex(AppState *s, const char *id, const char *name, const char *target, const char *move,
                          Day deadline, const char *monthly, gboolean from_account, const char *account_id, Day today, OpErr *err);

/* Transferência entre contas (Android 1.13): sai de [from_id] e entra em [to_id], mesmo valor e data, sempre realizada.
 * [transfer_id] NULL = nova. Não conta como receita nem despesa. */
gboolean ops_save_transfer(AppState *s, const char *transfer_id, const char *from_id, const char *to_id, const char *value,
                           Day date, const char *desc, Day today, OpErr *err);
/* os dois lados de uma transferência (saída e entrada); FALSE se não achar o par */
gboolean ops_transfer_legs(const AppState *s, const char *transfer_id, Tx **out, Tx **into);
/* lançamento de reserva: [moved] > 0 sai da conta, < 0 volta para ela. [prefix] NULL = "Meta" ou "Retirada da meta" */
Tx *goal_tx_new(const char *goal_name, const char *goal_id, Cents moved, const char *account_id, Day date, const char *prefix);
void ops_delete_goal(AppState *s, const char *id, Day today);
Cents ops_goal_from_accounts(const AppState *s, const char *id);

gboolean ops_save_account(AppState *s, const char *id, const char *name, const char *initial, OpErr *err);
/* com a opção "Contar no Saldo atual" (SALDO-ISOLADO.md); pelo menos uma conta precisa contar */
gboolean ops_save_account_ex(AppState *s, const char *id, const char *name, const char *initial, gboolean in_total, OpErr *err);

/* Simulações salvas (SIMULADOR.md): [id] NULL = nova. Não mexe em saldo, metas nem lançamentos. */
gboolean ops_save_simulation(AppState *s, const char *id, const char *name, Cents start, Cents per, int months, Cents target,
                             gboolean buy, Day today, OpErr *err);
/* nome automático ("Guardar R$ … por mês" ou "Compra") (g_free) */
char *simulation_auto_name(Cents per, gboolean buy);
void ops_delete_simulation(AppState *s, const char *id);

/* Antecipar parcelas do cartão (ANTECIPAR.md). Parcelas da compra [id] em faturas depois da aberta, em ordem: Tx* do estado. */
GPtrArray *ops_future_parcels(const AppState *s, const char *id, Day today);
/* As [count] últimas vão para hoje (fatura aberta); o desconto vira estorno. Com [pay_now], o valor sai da conta na hora. */
gboolean ops_anticipate_parcels(AppState *s, const char *id, int count, const char *discount, Day today, gboolean pay_now,
                                const char *account_id, OpErr *err);
#define ANTICIPATED "Antecipada · "
/* com check_only, só verifica se pode excluir */
gboolean ops_delete_account(AppState *s, const char *id, gboolean check_only, OpErr *err);

gboolean ops_save_card(AppState *s, const char *id, const char *name, const char *limit, const char *close,
                       const char *due, OpErr *err);
gboolean ops_delete_card(AppState *s, const char *id, gboolean check_only, OpErr *err);
gboolean ops_pay_invoice(AppState *s, const char *card_id, const char *value, const char *account_id, Day date, OpErr *err);

gboolean ops_save_recurring(AppState *s, const char *id, Kind kind, const char *desc, const char *value, const char *day,
                            const char *category, const char *account_id, const char *card_id, gboolean active,
                            Day start, Day today, OpErr *err);
void ops_delete_recurring(AppState *s, const char *id);

gboolean ops_save_limit(AppState *s, const char *old, const char *category, const char *value, OpErr *err);
void ops_delete_limit(AppState *s, const char *category);

gboolean ops_add_category(AppState *s, Kind kind, const char *name, OpErr *err);
gboolean ops_rename_category(AppState *s, Kind kind, const char *old, const char *name, OpErr *err);
gboolean ops_check_delete_category(const AppState *s, Kind kind, const char *name, OpErr *err);
void ops_delete_category(AppState *s, Kind kind, const char *name);
int ops_category_use_count(const AppState *s, Kind kind, const char *name);

G_END_DECLS
