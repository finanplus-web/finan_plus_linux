/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Metas mês a mês (METAS.md): quanto já foi guardado em cada mês, o que falta neste, quando a meta termina e quanto
 * disso ainda sai do saldo previsto. Marcar um mês guarda de verdade: o valor sai da conta da meta e vai para ela.
 * Numa meta "por fora" (cofrinho, outro banco), só o valor guardado muda.
 * Tradução de GoalMonths.kt e Totals.kt do app Android, com os mesmos casos de teste.
 */
#pragma once
#include "model.h"
#include "ops.h"

G_BEGIN_DECLS

/* meses mostrados de uma vez na tela da meta */
#define GOAL_MAX_CELLS 24

typedef enum { GOAL_DONE, GOAL_CURRENT, GOAL_MISSED, GOAL_SKIPPED, GOAL_FUTURE } GoalState;
typedef struct { Ym ym; Cents amount; GoalState state; } GoalCell;
/* done = meses guardados; left = quantos ainda faltam; more = meses que não couberam em cells */
typedef struct { GoalCell cells[GOAL_MAX_CELLS]; int n, done, left, more; } GoalGrid;

/* guardado na meta no mês: o que saiu das contas (menos o que voltou) mais o que foi guardado por fora */
Cents goal_saved_in(const AppState *s, const Goal *g, Ym ym);
/* quanto falta guardar neste mês (0 = já guardou, pulou, não tem valor por mês ou a meta terminou) */
Cents goal_want(const AppState *s, const Goal *g, Day today);
/* conta de onde sai o dinheiro: a escolhida na meta; sem escolha, a do último depósito; senão, a primeira */
Account *goal_account(const AppState *s, const Goal *g);
/* o que sobra na conta depois das contas que ainda vencem neste mês e das atrasadas (faturas contam na primeira conta) */
Cents goal_spare(const AppState *s, const char *account_id, Day today);
/* o mesmo, somando as contas do Saldo atual */
Cents goal_spare_total(const AppState *s, Day today);
void goal_grid(const AppState *s, const Goal *g, Day today, GoalGrid *out);

/* Guarda [value] no mês [ym]. [close] = o mês fica resolvido mesmo com menos do que o combinado. Mês passado leva a data
 * do último dia dele; mês que ainda não chegou é recusado. */
gboolean goal_month_save(AppState *s, const char *id, Ym ym, Cents value, Day today, gboolean close, OpErr *err);
/* pular o mês: nada é guardado, e ele deixa de contar no previsto e no "falta guardar" */
void goal_month_skip(AppState *s, const char *id, Ym ym);
/* desmarca o mês: o que foi guardado nele sai da meta e volta para a conta */
gboolean goal_month_undo(AppState *s, const char *id, Ym ym, OpErr *err);

/* aportes combinados ainda não feitos no mês [ym]; 0 em meses passados; metas por fora não contam */
Cents goals_planned(const AppState *s, Ym ym, Day today);
/* Saldo previsto ao fim do dia [d]: future_balance menos os aportes dos meses que terminam até [d]. É o "Previsto" de
 * todas as telas. */
Cents forecast_at(const AppState *s, Day d, Day today);

G_END_DECLS
