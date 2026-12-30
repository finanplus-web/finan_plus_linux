/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Telas e diálogos da interface.
 */
#pragma once
#include "app.h"

G_BEGIN_DECLS

/* "Depois das despesas, sobraram R$ X." e variantes (Lançamentos e Resumo), g_free */
#include "core/finance.h"
char *result_text(Flow f);

/* cada tela: cria a raiz (uma vez) e redesenha o conteúdo */
GtkWidget *page_home_new(void);
void page_home_refresh(void);
GtkWidget *page_moves_new(void);
void page_moves_refresh(void);
void page_moves_focus_search(void);
/* "Saldo acumulado" do período (opção de Ajustes › Cálculo do saldo); NULL com a opção desligada */
GtkWidget *accumulated_card(void);
/* calendário (dentro da aba Lançamentos) */
GtkWidget *page_calendar_new(void);
void page_calendar_refresh(void);
/* Meu dinheiro: contas, cartões, limites, metas, simulador e categorias */
GtkWidget *page_money_new(void);
void page_money_refresh(void);
GtkWidget *page_reports_new(void);
void page_reports_refresh(void);
GtkWidget *page_assist_new(void);
void page_assist_refresh(void);
void page_assist_focus_question(void);
GtkWidget *page_settings_new(void);
void page_settings_refresh(void);

/* bloqueio por PIN */
GtkWidget *lock_page_new(void);
void lock_page_reset(void);

/* editores (diálogos) — id NULL = novo */
void editor_tx(Kind kind, const char *id);
void editor_tx_category(Kind kind, const char *category);
/* despesas compartilhadas: formulário e detalhes (quem deve, pagamentos) */
void editor_shared(const char *id);
/* backup automático (Ajustes › Dados) */
void data_auto_backup_enable(void);
void data_auto_backup_change_folder(void);
void data_auto_backup_change_password(void);
void data_auto_backup_disable(void);
void shared_sheet(const char *id);
void shared_history(void);
/* lançamento novo já com a data [on] (calendário); numa data futura começa pendente */
void editor_tx_on(Kind kind, Day on, const char *id);
void editor_goal(const char *id);
/* transferência entre contas; NULL = nova */
void editor_transfer(const char *transfer_id);
/* meta nova já preenchida (vinda do simulador "E se…?"); valores 0/NULL ficam em branco */
void editor_goal_pre(const char *id, const char *name, Cents target, Cents monthly, Cents start);
/* metas mês a mês (METAS.md): a janela da meta, com os meses para marcar */
void goal_sheet(const char *id);
void goal_sheet_refresh(void);
/* "termina em agosto de 2027", "meta atingida"… (g_free) */
char *goal_end_text(const Goal *g);
/* o que falta guardar neste mês, com o botão de cada meta; NULL se nenhuma tem valor por mês */
GtkWidget *goals_month_block(void);
/* o lançamento de uma reserva para meta: abrir a meta ou excluir */
void goal_move_sheet(const char *tx_id);
/* linha de escolha com bolinha num AdwPreferencesGroup; [first] = a primeira do conjunto (ou NULL). Devolve o GtkCheckButton */
GtkWidget *row_choice(GtkWidget *group, GtkWidget *first, const char *title, const char *sub, gboolean active);
/* simulador "E se…?" (só as simulações salvas são gravadas) */
void simulator_open(void);
/* barra ‹ mês › com "Período e filtros" (o mesmo período de Lançamentos e Relatórios) */
GtkWidget *period_bar_new(void);
void editor_account(const char *id);
void editor_card(const char *id);
/* Ler fatura ou boleto (FATURAS.md); [card_id] = já aberto na fatura deste cartão (ou NULL) */
void bill_import_open(const char *card_id);
/* o mesmo, já lendo o PDF [file] (arrastado para a área "Ler fatura ou boleto" de Lançamentos) */
void bill_import_open_file(GFile *file);
gboolean bill_card_has_password(const char *card_id);
void bill_forget_password(const char *card_id);
void editor_recurring(const char *id);
void editor_limit(const char *category);
void editor_pay_invoice(const char *card_id);

/* dados: arquivos */
void data_export_csv(void);
void data_export_backup(void);
void data_restore_backup(void);
void data_wipe(void);
void report_pdf_dialog(Day from, Day to);
/* escreve o PDF; FALSE + error se falhar */
gboolean pdf_report_write(const char *path, Day from, Day to, gboolean include_txs, GError **error);

/* avisos de vencimento */
void notify_check(gboolean force);
/* modo "--avisos": verifica e sai (usado pelo início automático da sessão) */
int notify_headless(GApplication *app);
gboolean notify_autostart_set(gboolean on, GError **error);
gboolean notify_autostart_enabled(void);
/* regrava o início na sessão se o programa mudou de lugar (AppImage) */
void notify_autostart_refresh(void);
/* cancela o encerramento da verificação do login quando a janela é aberta no mesmo processo */
void notify_headless_keep_running(void);

/* sobre e atalhos */
void show_about(void);
void show_shortcuts(void);

/* linha de lançamento (usada na lista e no início) */
GtkWidget *tx_row_new(const Tx *t);
/* [with_date] FALSE quando a data já aparece no título (lista por dia e calendário) */
GtkWidget *tx_row_full(const Tx *t, gboolean with_date);
/* a mesma linha para colunas estreitas (painel do dia), com a situação embaixo do nome */
GtkWidget *tx_row_compact(const Tx *t);
/* abre o lançamento da linha ou, se for previsto, a recorrência */
void tx_row_activate(GtkWidget *row);
/* marca como pago ou recebido (ou volta para pendente), com confirmação e "Desfazer" */
void tx_toggle_paid(gpointer id);
const char *tx_status(const Tx *t, gboolean *late);


G_END_DECLS
