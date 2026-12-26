/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Editores em diálogos: lançamento, meta, conta, cartão, pagamento de fatura, recorrência e limite.
 * As validações e mensagens vêm de core/ops.c (as mesmas do app Android).
 */
#include "pages.h"
#include "core/features.h"
#include "core/shared.h"
#include "shared_receipt.h"
#include "core/assist.h"
#include "widgets.h"
#include "core/finance.h"
#include <string.h>

/* ---------------------------------------------------------------- moldura comum */

typedef struct {
    AdwDialog *dialog;
    GtkWidget *content;
    GtkWidget *save;
    gboolean closing; /* já salvou: ignora cliques/Enter repetidos durante a animação de fechar */
    char *initial;    /* retrato dos campos ao abrir, para perguntar antes de descartar alterações */
} Frame;

static void frame_free(Frame *f) {
    g_free(f->initial);
    g_free(f);
}

/* retrato de tudo que o usuário pode mudar no formulário (textos, seletores, chaves e números) */
static void snapshot_walk(GtkWidget *w, GString *out) {
    for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) {
        if (ADW_IS_COMBO_ROW(c)) g_string_append_printf(out, "c%u|", adw_combo_row_get_selected(ADW_COMBO_ROW(c)));
        else if (ADW_IS_SWITCH_ROW(c)) g_string_append_printf(out, "s%d|", adw_switch_row_get_active(ADW_SWITCH_ROW(c)));
        else if (ADW_IS_SPIN_ROW(c)) g_string_append_printf(out, "n%g|", adw_spin_row_get_value(ADW_SPIN_ROW(c)));
        else if (GTK_IS_TOGGLE_BUTTON(c)) g_string_append_printf(out, "t%d|", gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(c)));
        else if (GTK_IS_EDITABLE(c) && !GTK_IS_TEXT(c)) {
            g_string_append_printf(out, "e%s|", gtk_editable_get_text(GTK_EDITABLE(c)));
            continue; /* o GtkText de dentro repetiria o mesmo texto */
        }
        snapshot_walk(c, out);
    }
}

static char *frame_snapshot(Frame *f) {
    GString *s = g_string_new(NULL);
    snapshot_walk(f->content, s);
    return g_string_free(s, FALSE);
}

static void discard_ok(gpointer d) { adw_dialog_force_close(ADW_DIALOG(d)); }

/* Esc, "Cancelar" ou fechar: com alterações não salvas, pergunta antes de descartar (como no app Android) */
static void on_close_attempt(AdwDialog *d, Frame *f) {
    if (f->closing || !f->initial) { adw_dialog_force_close(d); return; }
    g_autofree char *now = frame_snapshot(f);
    if (!strcmp(now, f->initial)) { adw_dialog_force_close(d); return; }
    dlg_confirm("Descartar alterações?", "O que você digitou neste formulário não foi salvo.", "Descartar", TRUE, discard_ok, d, NULL);
}

static void frame_close(Frame *f) { f->closing = TRUE; adw_dialog_close(f->dialog); }

static Frame *frame_new(const char *title, const char *subtitle, const char *save_label) {
    Frame *f = g_new0(Frame, 1);
    f->dialog = adw_dialog_new();
    adw_dialog_set_title(f->dialog, title);
    adw_dialog_set_content_width(f->dialog, 560);
    adw_dialog_set_follows_content_size(f->dialog, FALSE);
    adw_dialog_set_content_height(f->dialog, 640);
    GtkWidget *tv = adw_toolbar_view_new();
    GtkWidget *hb = adw_header_bar_new();
    adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(hb), FALSE);
    adw_header_bar_set_show_start_title_buttons(ADW_HEADER_BAR(hb), FALSE);
    GtkWidget *cancel = gtk_button_new_with_label("Cancelar");
    g_signal_connect_swapped(cancel, "clicked", G_CALLBACK(adw_dialog_close), f->dialog);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), cancel);
    f->save = gtk_button_new_with_label(save_label);
    gtk_widget_add_css_class(f->save, "suggested-action");
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb), f->save);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), hb);
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sw), TRUE);
    f->content = w_vbox(14);
    gtk_widget_set_margin_start(f->content, 18);
    gtk_widget_set_margin_end(f->content, 18);
    gtk_widget_set_margin_top(f->content, 12);
    gtk_widget_set_margin_bottom(f->content, 18);
    if (subtitle && *subtitle) w_add(f->content, w_label_wrap(subtitle, "fin-muted"));
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), f->content);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), sw);
    adw_dialog_set_child(f->dialog, tv);
    adw_dialog_set_default_widget(f->dialog, f->save);
    g_object_set_data_full(G_OBJECT(f->dialog), "frame", f, (GDestroyNotify)frame_free);
    adw_dialog_set_can_close(f->dialog, FALSE);
    g_signal_connect(f->dialog, "close-attempt", G_CALLBACK(on_close_attempt), f);
    return f;
}

static void frame_present(Frame *f, GtkWidget *focus) {
    f->initial = frame_snapshot(f);
    adw_dialog_present(f->dialog, GTK_WIDGET(APP->window));
    if (focus) adw_dialog_set_focus(f->dialog, focus);
}

static GtkWidget *group(GtkWidget *content, const char *title) {
    GtkWidget *g = adw_preferences_group_new();
    if (title) adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g), title);
    w_add(content, g);
    return g;
}

static void gadd(GtkWidget *g, GtkWidget *row) { adw_preferences_group_add(ADW_PREFERENCES_GROUP(g), row); }

static GtkWidget *delete_button(Frame *f, const char *label) {
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_widget_add_css_class(b, "destructive-action");
    gtk_widget_add_css_class(b, "pill");
    gtk_widget_set_halign(b, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(b, 6);
    w_add(f->content, b);
    return b;
}

static gboolean apply(Frame *f, gboolean ok, const OpErr *e, const char *toast) {
    if (!ok) { dlg_notice(e->title, e->msg); return FALSE; }
    f->closing = TRUE;
    gtk_widget_set_sensitive(f->save, FALSE);
    app_commit();
    frame_close(f);
    if (toast) app_toast("%s", toast);
    return TRUE;
}

/* lista de nomes (char*) → combo */
static GtkWidget *combo_of(const char *title, GPtrArray *names, const char *selected) {
    int sel = 0;
    for (guint i = 0; i < names->len; i++) if (selected && strcmp(names->pdata[i], selected) == 0) sel = (int)i;
    return row_combo(title, (const char *const *)names->pdata, (int)names->len, sel);
}

static void combo_set_items(GtkWidget *row, GPtrArray *names, const char *selected) {
    GtkStringList *sl = gtk_string_list_new(NULL);
    int sel = 0;
    for (guint i = 0; i < names->len; i++) {
        gtk_string_list_append(sl, names->pdata[i]);
        if (selected && strcmp(names->pdata[i], selected) == 0) sel = (int)i;
    }
    adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(sl));
    adw_combo_row_set_selected(ADW_COMBO_ROW(row), (guint)sel);
    g_object_unref(sl);
}

static const char *combo_name(GtkWidget *row) {
    GObject *it = adw_combo_row_get_selected_item(ADW_COMBO_ROW(row));
    return it ? gtk_string_object_get_string(GTK_STRING_OBJECT(it)) : "";
}

static GPtrArray *account_names(void) {
    GPtrArray *a = g_ptr_array_new();
    for (guint i = 0; i < APP->state->accounts->len; i++) g_ptr_array_add(a, ((Account *)APP->state->accounts->pdata[i])->name);
    return a;
}

static GPtrArray *card_names(void) {
    GPtrArray *a = g_ptr_array_new();
    for (guint i = 0; i < APP->state->cards->len; i++) g_ptr_array_add(a, ((Card *)APP->state->cards->pdata[i])->name);
    return a;
}

static int index_of_account(const char *id) {
    for (guint i = 0; i < APP->state->accounts->len; i++) if (strcmp(((Account *)APP->state->accounts->pdata[i])->id, id) == 0) return (int)i;
    return 0;
}

static int index_of_card(const char *id) {
    for (guint i = 0; i < APP->state->cards->len; i++) if (strcmp(((Card *)APP->state->cards->pdata[i])->id, id) == 0) return (int)i;
    return 0;
}

static const char *account_at(int i) {
    GPtrArray *a = APP->state->accounts;
    return ((Account *)a->pdata[i >= 0 && (guint)i < a->len ? i : 0])->id;
}

static const char *card_at(int i) {
    GPtrArray *a = APP->state->cards;
    if (!a->len) return "";
    return ((Card *)a->pdata[i >= 0 && (guint)i < a->len ? i : 0])->id;
}

/* categorias do tipo + a atual, se não estiver na lista */
static GPtrArray *cats_with(Kind k, const char *current) {
    GPtrArray *a = g_ptr_array_new();
    for (guint i = 0; i < APP->state->cats[k]->len; i++) g_ptr_array_add(a, APP->state->cats[k]->pdata[i]);
    if (current && *current && !app_has_category(APP->state, k, current)) g_ptr_array_add(a, (gpointer)current);
    return a;
}

/* ================================================================ lançamento */

typedef struct {
    Frame *f;
    char *id;
    gboolean payment;
    Kind kind;
    char *category; /* escolha atual (para manter ao trocar de tipo) */
    GtkWidget *seg_exp, *seg_inc;
    GtkWidget *desc, *value, *cat, *method, *card, *account, *date, *paid, *reps, *mode, *recurring;
    GtkWidget *refund, *note; /* estorno no cartão e anotação (Android 1.14 e web 1.7) */
    GtkWidget *inv;           /* fatura da compra no cartão (FATURA-DA-COMPRA.md) */
    Ym inv_pick, inv_init;    /* escolhida agora e ao abrir; YM_NONE = automática */
    Ym inv_opts[4];
    int inv_n;
    GtkWidget *hint, *hint_title, *hint_src, *hint_why_box;
    GtkWidget *bill; /* atalho "Ler fatura ou boleto" (só despesa nova) */
    GtkWidget *subtitle, *more_btn, *more; /* "Mais opções" (1.6.0): conta, situação, parcelas e repetição */
    gboolean paid_touched;                  /* a pessoa escolheu a situação: trocar a data não muda mais */
    gboolean is_new;
    gboolean allow_card; /* cartões ocultos em Recursos do app: só ao editar uma compra que já é no cartão */
    GtkWidget *new_cat;  /* "Nova categoria" sem sair do lançamento (Android 1.18) */
    char *hint_cat;
    Categorizer *cz[2];
} TxEd;

static void tx_ed_free(TxEd *e) {
    g_free(e->id);
    g_free(e->category);
    g_free(e->hint_cat);
    categorizer_free(e->cz[0]);
    categorizer_free(e->cz[1]);
    g_free(e);
}

static gboolean tx_card_mode(TxEd *e) {
    return e->allow_card && e->kind == KIND_EXPENSE && APP->state->cards->len && !e->payment && row_combo_get(e->method) == 1;
}

/* situação: 0 = já paga/recebida, 1 = a pagar/receber (rótulos conforme o tipo).
 * Só troca a lista de opções quando os rótulos mudam (receita <-> despesa). Esta função também roda
 * dentro do "notify::selected" do próprio campo, enquanto a lista aberta ainda trata o clique: trocar
 * o modelo nessa hora destrói o item clicado e fechava o app ao escolher "Já recebida", "A receber" etc. */
static void tx_set_paid_items(TxEd *e, gboolean paid) {
    const char *done = e->kind == KIND_INCOME ? "Já recebida" : "Já paga";
    const char *todo = e->kind == KIND_INCOME ? "A receber" : "A pagar";
    GListModel *m = adw_combo_row_get_model(ADW_COMBO_ROW(e->paid));
    gboolean same = m && GTK_IS_STRING_LIST(m) && g_list_model_get_n_items(m) == 2 &&
                    g_strcmp0(gtk_string_list_get_string(GTK_STRING_LIST(m), 0), done) == 0 &&
                    g_strcmp0(gtk_string_list_get_string(GTK_STRING_LIST(m), 1), todo) == 0;
    g_signal_handlers_block_matched(e->paid, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, e);
    if (!same) {
        g_autoptr(GPtrArray) n = g_ptr_array_new();
        g_ptr_array_add(n, (gpointer)done);
        g_ptr_array_add(n, (gpointer)todo);
        combo_set_items(e->paid, n, paid ? done : todo);
    } else if (adw_combo_row_get_selected(ADW_COMBO_ROW(e->paid)) != (paid ? 0u : 1u)) {
        adw_combo_row_set_selected(ADW_COMBO_ROW(e->paid), paid ? 0 : 1);
    }
    g_signal_handlers_unblock_matched(e->paid, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, e);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->paid), e->kind == KIND_INCOME ? "Situação da receita" : "Situação da despesa");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->paid), paid ? "O valor será considerado no saldo realizado da conta."
                                                             : "O valor ficará pendente até ser recebido ou pago.");
}

/* título do campo de valor com o valor como o app entendeu ("1.500" = R$ 1.500,00; "1.50" = R$ 1,50) */
static void tx_value_title(TxEd *e) {
    const char *base = e->kind == KIND_INCOME ? "Valor da receita (R$)" : "Valor da despesa (R$)";
    const char *txt = gtk_editable_get_text(GTK_EDITABLE(e->value));
    Cents c = 0;
    if (txt && *txt && money_parse(txt, &c) && c > 0) {
        char b[32];
        g_autofree char *t = g_strdup_printf("%s · %s", base, money_format(c, b));
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->value), t);
    } else adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->value), base);
}

static void on_value_changed(GtkEditable *ed, TxEd *e) {
    (void)ed;
    gtk_widget_remove_css_class(e->value, "error");
    tx_value_title(e);
}

static void tx_update_titles(TxEd *e) {
    const char *title = e->payment ? "Pagamento de fatura"
                        : e->kind == KIND_INCOME ? (e->is_new ? "Nova receita" : "Editar receita") : (e->is_new ? "Nova despesa" : "Editar despesa");
    adw_dialog_set_title(e->f->dialog, title);
    gtk_button_set_label(GTK_BUTTON(e->f->save), e->payment ? "Registrar pagamento" : e->kind == KIND_INCOME ? "Salvar receita" : "Salvar despesa");
    if (e->subtitle) gtk_label_set_text(GTK_LABEL(e->subtitle), e->kind == KIND_INCOME ? "Registre uma entrada de dinheiro" : "Registre uma saída de dinheiro");
    tx_value_title(e);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->account), e->payment ? "Pago com a conta" : e->kind == KIND_INCOME ? "Conta de destino" : "Conta");
}

/* ---- fatura da compra (FATURA-DA-COMPRA.md): automática, a anterior e a seguinte */
static char *inv_name(const Card *c, Ym ym, gboolean automatic) {
    Day due = invoice_due(c, ym);
    return g_strdup_printf("%s%s/%d · vence %02d/%02d", automatic ? "Automática: " : "", BR_MONTHS_SHORT[ym_month(ym) - 1], ym_year(ym),
                           day_dom(due), ym_month(day_ym(due)));
}

static void tx_inv_subtitle(TxEd *e, const Card *c, Ym automatic) {
    g_autofree char *sub = e->inv_pick == YM_NONE
        ? g_strdup_printf("Pela data da compra e o fechamento no dia %d. Se o banco colocou a compra em outra fatura, escolha aqui.", c->close)
        : g_strdup_printf("Pela data, entraria na fatura de %s/%d. O Finan+ vai manter a escolhida.", BR_MONTHS_SHORT[ym_month(automatic) - 1], ym_year(automatic));
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->inv), sub);
}

static Card *tx_inv_card(TxEd *e, Day *date) {
    if (!e->inv || !tx_card_mode(e)) return NULL;
    if (!row_date_get(e->date, date) || *date == DAY_NONE) return NULL;
    return app_card(APP->state, card_at(row_combo_get(e->card)));
}

static void on_inv_changed(GObject *o, GParamSpec *p, TxEd *e);

static void tx_inv_refresh(TxEd *e) {
    if (!e->inv) return;
    Day d;
    Card *c = tx_inv_card(e, &d);
    gtk_widget_set_visible(e->inv, c != NULL);
    if (!c) return;
    Ym a = invoice_ym(c, d);
    if (e->inv_pick == a) e->inv_pick = YM_NONE;
    e->inv_n = 0;
    e->inv_opts[e->inv_n++] = YM_NONE;
    e->inv_opts[e->inv_n++] = a - 1;
    e->inv_opts[e->inv_n++] = a + 1;
    if (e->inv_pick != YM_NONE && e->inv_pick != a - 1 && e->inv_pick != a + 1) e->inv_opts[e->inv_n++] = e->inv_pick;
    g_autoptr(GPtrArray) names = g_ptr_array_new_with_free_func(g_free);
    const char *sel = NULL;
    for (int i = 0; i < e->inv_n; i++) {
        char *n = i == 0 ? inv_name(c, a, TRUE) : inv_name(c, e->inv_opts[i], FALSE);
        g_ptr_array_add(names, n);
        if (e->inv_opts[i] == e->inv_pick) sel = n;
    }
    g_signal_handlers_block_by_func(e->inv, on_inv_changed, e);
    combo_set_items(e->inv, names, sel);
    g_signal_handlers_unblock_by_func(e->inv, on_inv_changed, e);
    tx_inv_subtitle(e, c, a);
}

static void on_inv_changed(GObject *o, GParamSpec *p, TxEd *e) {
    (void)o; (void)p;
    guint i = adw_combo_row_get_selected(ADW_COMBO_ROW(e->inv));
    if ((int)i >= e->inv_n) return;
    e->inv_pick = e->inv_opts[i];
    Day d;
    Card *c = tx_inv_card(e, &d);
    if (c) tx_inv_subtitle(e, c, invoice_ym(c, d));
}

static void tx_update_visibility(TxEd *e) {
    gboolean can_card = e->allow_card && e->kind == KIND_EXPENSE && APP->state->cards->len && !e->payment;
    gboolean card = tx_card_mode(e);
    gtk_widget_set_visible(e->method, can_card);
    gtk_widget_set_visible(e->card, card);
    gtk_widget_set_visible(e->account, !card);
    /* estorno: só despesa no cartão, sem parcelas */
    if (e->refund) gtk_widget_set_visible(e->refund, card && (!e->reps || adw_spin_row_get_value(ADW_SPIN_ROW(e->reps)) <= 1));
    if (e->paid) {
        GtkWidget *grp = gtk_widget_get_ancestor(e->paid, ADW_TYPE_PREFERENCES_GROUP);
        gtk_widget_set_visible(grp ? grp : e->paid, !card && !e->payment);
        tx_set_paid_items(e, row_combo_get(e->paid) == 0);
    }
    tx_update_titles(e);
    if (e->mode) gtk_widget_set_visible(e->mode, adw_spin_row_get_value(ADW_SPIN_ROW(e->reps)) > 1);
    if (e->bill) gtk_widget_set_visible(e->bill, e->kind == KIND_EXPENSE);
    tx_inv_refresh(e);
}

/* troca o formulário pela leitura da fatura (o que foi digitado aqui não é usado lá) */
static void tx_open_bill(gpointer p) {
    TxEd *e = p;
    e->f->closing = TRUE;
    adw_dialog_force_close(e->f->dialog);
    bill_import_open(NULL);
}

static void tx_hint_update(TxEd *e);

/* cria a categoria na hora, do tipo escolhido (despesa ou receita), e já deixa selecionada */
static void on_new_cat(AdwEntryRow *row, TxEd *e) {
    g_autofree char *name = g_strdup(gtk_editable_get_text(GTK_EDITABLE(row)));
    OpErr err = {0};
    if (!ops_add_category(APP->state, e->kind, name, &err)) { dlg_notice(err.title, err.msg); return; }
    GPtrArray *cs = APP->state->cats[e->kind];
    g_free(name);
    name = g_strdup(cs->pdata[cs->len - 1]); /* o nome como foi gravado (sem espaços sobrando) */
    g_autoptr(GPtrArray) names = cats_with(e->kind, NULL);
    combo_set_items(e->cat, names, name);
    gtk_editable_set_text(GTK_EDITABLE(row), "");
    app_commit();
    app_toast("Categoria criada › %s", name);
}

static void tx_set_kind(TxEd *e, Kind k) {
    if (k == e->kind) return;
    e->kind = k;
    const char *cur = combo_name(e->cat);
    g_autofree char *keep = g_strdup(app_has_category(APP->state, k, cur) ? cur : app_first_category(APP->state, k));
    g_autoptr(GPtrArray) names = cats_with(k, NULL);
    combo_set_items(e->cat, names, keep);
    tx_update_visibility(e);
    tx_hint_update(e);
}

static void on_seg(GtkToggleButton *b, TxEd *e) {
    if (!gtk_toggle_button_get_active(b)) return;
    tx_set_kind(e, GTK_WIDGET(b) == e->seg_inc ? KIND_INCOME : KIND_EXPENSE);
}

static void on_tx_changed(GObject *o, GParamSpec *p, TxEd *e) { (void)o; (void)p; tx_update_visibility(e); }

/* assistente: sugere a categoria pela descrição (lançamento novo, ou quando a descrição foi alterada) */
static void tx_hint_update(TxEd *e) {
    if (!e->hint) return;
    gboolean show = FALSE;
    const char *desc = row_text(e->desc);
    Tx *orig = e->id ? app_tx(APP->state, e->id) : NULL;
    if (APP->prefs->assist_category && !e->payment && (!orig || strcmp(orig->desc, desc) != 0)) {
        g_autofree char *t = g_strstrip(g_strdup(desc));
        if (g_utf8_strlen(t, -1) >= 2) {
            if (!e->cz[e->kind]) e->cz[e->kind] = categorizer_build(APP->state, e->kind, APP->dict);
            Suggestion *s = categorizer_suggest(e->cz[e->kind], t);
            if (s && strcmp(s->category, combo_name(e->cat)) != 0) {
                show = TRUE;
                g_free(e->hint_cat);
                e->hint_cat = g_strdup(s->category);
                g_autofree char *tt = g_strdup_printf("Sugestão: %s", s->category);
                gtk_label_set_text(GTK_LABEL(e->hint_title), tt);
                gtk_label_set_text(GTK_LABEL(e->hint_src), s->source == SOURCE_SAME_DESCRIPTION ? "pelo que você já lançou"
                                                           : s->source == SOURCE_LEARNED ? "aprendido com seus lançamentos" : "pelo dicionário");
                w_clear(e->hint_why_box);
                w_add(e->hint_why_box, w_why(s->why));
            }
            suggestion_free(s);
        }
    }
    gtk_revealer_set_reveal_child(GTK_REVEALER(e->hint), show);
}

static void on_desc(GtkEditable *ed, TxEd *e) { (void)ed; tx_hint_update(e); }

static void use_hint(GtkButton *b, TxEd *e) {
    (void)b;
    if (!e->hint_cat) return;
    g_autoptr(GPtrArray) names = cats_with(e->kind, NULL);
    combo_set_items(e->cat, names, e->hint_cat);
    tx_hint_update(e);
}

static void on_cat_changed(GObject *o, GParamSpec *p, TxEd *e) { (void)o; (void)p; tx_hint_update(e); }

static void tx_save(GtkButton *b, TxEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day date;
    if (!row_date_get(e->date, &date)) date = DAY_NONE;
    gboolean card = tx_card_mode(e);
    TxDraft d = {
        .kind = e->kind,
        .desc = row_text(e->desc),
        .value = row_text(e->value),
        .category = combo_name(e->cat),
        .date = date,
        .paid = e->paid ? row_combo_get(e->paid) == 0 : TRUE,
        .account_id = account_at(row_combo_get(e->account)),
        .card_id = card ? card_at(row_combo_get(e->card)) : "",
        .reps = e->reps ? (int)adw_spin_row_get_value(ADW_SPIN_ROW(e->reps)) : 1,
        .reps_mode = e->mode && row_combo_get(e->mode) == 1 ? REPS_EACH : REPS_TOTAL,
        .recurring = e->recurring ? row_switch_get(e->recurring) : FALSE,
        .refund = e->refund && card && row_switch_get(e->refund),
        .note = e->note ? row_text(e->note) : NULL,
        .invoice_set = card && e->inv && e->inv_pick != e->inv_init,
        .invoice = e->inv_pick,
    };
    OpErr err;
    gboolean ok = ops_save_tx(APP->state, e->id, &d, APP->today, &err);
    if (!ok) {
        /* marca o campo com problema e deixa o cursor nele, além do aviso (auditoria de 14/12/2026, A4) */
        GtkWidget *bad = g_str_has_prefix(err.title, "Valor") || g_str_has_prefix(err.title, "Limite") ? e->value
                         : g_str_has_prefix(err.title, "Data") ? e->date : NULL;
        if (bad) {
            gtk_widget_add_css_class(bad, "error");
            gtk_widget_grab_focus(bad);
        }
    }
    apply(e->f, ok, &err, e->id ? (e->kind == KIND_INCOME ? "Receita atualizada" : "Despesa atualizada")
                          : d.reps > 1 ? "Parcelas lançadas" : e->kind == KIND_INCOME ? "Receita salva" : "Despesa salva");
}

typedef struct { char *id; Frame *f; } DelCtx;
static void del_ctx_free(gpointer p) { DelCtx *d = p; g_free(d->id); g_free(d); }
static void tx_delete_only(gpointer p) { DelCtx *d = p; ops_delete_tx(APP->state, d->id, FALSE); app_commit(); frame_close(d->f); app_toast("Lançamento excluído"); }
static void tx_delete_all(gpointer p) { DelCtx *d = p; ops_delete_tx(APP->state, d->id, TRUE); app_commit(); frame_close(d->f); app_toast("Parcelas excluídas"); }

static void tx_delete_confirmed(gpointer p) {
    DelCtx *d = p;
    int later = ops_later_parcels(APP->state, d->id);
    if (!later) { tx_delete_only(d); return; }
    g_autofree char *msg = later == 1 ? g_strdup("Excluir também a parcela seguinte?") : g_strdup_printf("Excluir também as %d parcelas seguintes?", later);
    DelCtx *n = g_new0(DelCtx, 1);
    n->id = g_strdup(d->id);
    n->f = d->f;
    dlg_choice("Parcelas", msg, "Só esta", "Excluir também", TRUE, tx_delete_only, tx_delete_all, n, del_ctx_free);
}

static void tx_delete(GtkButton *b, TxEd *e) {
    (void)b;
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir lançamento", "Excluir este lançamento?", "Excluir", TRUE, tx_delete_confirmed, d, del_ctx_free);
}

static void tx_set_more(TxEd *e, gboolean open) {
    gtk_revealer_set_reveal_child(GTK_REVEALER(e->more), open);
    GtkWidget *c = adw_button_content_new();
    adw_button_content_set_label(ADW_BUTTON_CONTENT(c), open ? "Menos opções" : "Mais opções");
    g_autofree char *ic = icon_name("expand-more");
    adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(c), ic);
    gtk_button_set_child(GTK_BUTTON(e->more_btn), c);
    gtk_accessible_update_state(GTK_ACCESSIBLE(e->more_btn), GTK_ACCESSIBLE_STATE_EXPANDED, open, -1);
}

static void on_more(GtkButton *b, TxEd *e) { (void)b; tx_set_more(e, !gtk_revealer_get_reveal_child(GTK_REVEALER(e->more))); }

static void on_paid_changed(GObject *o, GParamSpec *p, TxEd *e) {
    (void)o; (void)p;
    e->paid_touched = TRUE;
    tx_set_paid_items(e, row_combo_get(e->paid) == 0);
}

/* lançamento novo: trocar a data acompanha a situação (hoje = realizado) até a pessoa escolher por conta própria */
static void on_date_changed(GtkEditable *ed, TxEd *e) {
    (void)ed;
    gtk_widget_remove_css_class(e->date, "error");
    tx_inv_refresh(e);
    Day d;
    if (!e->is_new || e->paid_touched || !e->paid || !row_date_get(e->date, &d) || d == DAY_NONE) return;
    tx_set_paid_items(e, ops_default_paid(d, APP->today));
}

void editor_tx(Kind kind, const char *id) { editor_tx_on(kind, id ? DAY_NONE : APP->today, id); }

/* categoria já escolhida num lançamento novo (ex.: "Nova dívida" abre em Dívidas) */
static char *preset_category;

void editor_tx_category(Kind kind, const char *category) {
    g_free(preset_category);
    preset_category = g_strdup(category);
    editor_tx_on(kind, APP->today, NULL);
    g_clear_pointer(&preset_category, g_free);
}

void editor_tx_on(Kind kind, Day on, const char *id) {
    const AppState *s = APP->state;
    if (on == DAY_NONE) on = APP->today;
    Tx *tx = id ? app_tx(s, id) : NULL;
    /* transferência e reserva para meta têm editor próprio: o par e a meta mudam juntos */
    if (tx && tx_is_transfer(tx)) { editor_transfer(tx->transfer_id); return; }
    if (tx && tx_is_goal(tx) && app_goal(s, tx->goal_id)) { editor_goal(tx->goal_id); return; }
    TxEd *e = g_new0(TxEd, 1);
    e->id = tx ? g_strdup(tx->id) : NULL;
    e->payment = tx && tx_is_payment(tx);
    e->kind = tx ? tx->kind : kind;
    e->is_new = tx == NULL;
    e->allow_card = feature_visible(s, FEATURE_CARDS) || (tx && tx_is_card(tx));
    Frame *f = frame_new(tx ? "Editar lançamento" : "Novo lançamento", "", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)tx_ed_free);

    if (e->payment) {
        w_add(f->content, w_label_wrap("Este pagamento abate o valor da fatura e da conta, sem registrar uma nova despesa.", "fin-muted"));
    } else {
        e->subtitle = w_label_wrap("", "fin-muted");
        w_add(f->content, e->subtitle);
        GtkWidget *seg = w_hbox(0);
        gtk_widget_add_css_class(seg, "linked");
        gtk_widget_set_halign(seg, GTK_ALIGN_FILL);
        e->seg_exp = gtk_toggle_button_new_with_label("Despesa");
        e->seg_inc = gtk_toggle_button_new_with_label("Receita");
        gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(e->seg_inc), GTK_TOGGLE_BUTTON(e->seg_exp));
        gtk_widget_set_hexpand(e->seg_exp, TRUE);
        gtk_widget_set_hexpand(e->seg_inc, TRUE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(e->kind == KIND_INCOME ? e->seg_inc : e->seg_exp), TRUE);
        g_signal_connect(e->seg_exp, "toggled", G_CALLBACK(on_seg), e);
        g_signal_connect(e->seg_inc, "toggled", G_CALLBACK(on_seg), e);
        w_add(seg, e->seg_exp);
        w_add(seg, e->seg_inc);
        w_add(f->content, seg);
    }

    if (!tx && !e->payment) {
        /* atalho: preencher a partir de uma fatura em PDF, linha digitável do boleto ou Pix copia e cola (FATURAS.md) */
        e->bill = w_button("Ler fatura ou boleto", "receipt-long", "pill", tx_open_bill, e, NULL);
        w_add(f->content, e->bill);
    }

    /* valor em destaque */
    GtkWidget *gv = group(f->content, NULL);
    char vb[32];
    /* estorno é gravado negativo, mas digitado positivo */
    e->value = row_entry("Valor (R$)", tx ? money_input(tx_is_refund(tx) ? -tx->value : tx->value, vb) : "", 20);
    gtk_widget_add_css_class(e->value, "fin-value-row");
    gtk_widget_set_tooltip_text(e->value, "Ex.: 59,90 ou 1.500,00");
    gadd(gv, e->value);

    /* sugestão de categoria do assistente */
    if (!e->payment) {
        e->hint = gtk_revealer_new();
        GtkWidget *hb = w_vbox(2);
        gtk_widget_add_css_class(hb, "fin-hint");
        GtkWidget *top = w_hbox(8);
        w_add(top, w_icon("auto-awesome", 16));
        GtkWidget *tt = w_vbox(0);
        gtk_widget_set_hexpand(tt, TRUE);
        e->hint_title = w_label("", "heading");
        e->hint_src = w_label("", "fin-muted caption");
        w_add(tt, e->hint_title);
        w_add(tt, e->hint_src);
        w_add(top, tt);
        GtkWidget *use = gtk_button_new_with_label("Usar");
        gtk_widget_add_css_class(use, "fin-pill");
        gtk_widget_add_css_class(use, "selected");
        gtk_widget_set_valign(use, GTK_ALIGN_CENTER);
        g_signal_connect(use, "clicked", G_CALLBACK(use_hint), e);
        w_add(top, use);
        w_add(hb, top);
        e->hint_why_box = w_vbox(0);
        w_add(hb, e->hint_why_box);
        gtk_revealer_set_child(GTK_REVEALER(e->hint), hb);
        w_add(f->content, e->hint);
    }

    /* categoria, data e descrição (opcional) */
    GtkWidget *gm = group(f->content, NULL);
    g_autoptr(GPtrArray) cats = cats_with(e->kind, tx ? tx->category : NULL);
    e->cat = combo_of("Categoria", cats, tx ? tx->category : preset_category ? preset_category : app_first_category(s, e->kind));
    adw_combo_row_set_expression(ADW_COMBO_ROW(e->cat), gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string"));
    adw_combo_row_set_enable_search(ADW_COMBO_ROW(e->cat), TRUE);
    gadd(gm, e->cat);
    if (!e->payment) {
        e->new_cat = adw_entry_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->new_cat), "Nova categoria");
        adw_entry_row_set_show_apply_button(ADW_ENTRY_ROW(e->new_cat), TRUE);
        gtk_widget_set_tooltip_text(e->new_cat, "Digite o nome e confirme: a categoria é criada no tipo escolhido acima e já fica selecionada");
        g_signal_connect(e->new_cat, "apply", G_CALLBACK(on_new_cat), e);
        gadd(gm, e->new_cat);
    }
    e->date = row_date("Data", tx ? tx->date : on, FALSE);
    gadd(gm, e->date);
    e->desc = row_entry("Descrição (opcional)", tx ? tx->desc : "", 200);
    gtk_widget_set_tooltip_text(e->desc, "Ex.: Mercado. Em branco, o lançamento usa o nome da categoria.");
    gadd(gm, e->desc);

    /* "Mais opções": conta ou cartão, situação, parcelas e repetição (aberto ao editar) */
    e->more_btn = gtk_button_new();
    gtk_widget_add_css_class(e->more_btn, "flat");
    gtk_widget_set_halign(e->more_btn, GTK_ALIGN_START);
    w_add(f->content, e->more_btn);
    e->more = gtk_revealer_new();
    GtkWidget *mb = w_vbox(14);
    gtk_revealer_set_child(GTK_REVEALER(e->more), mb);
    w_add(f->content, e->more);

    GtkWidget *gd = group(mb, "Detalhes adicionais");
    const char *methods[2] = {"Conta / dinheiro", "Cartão de crédito"};
    e->method = row_combo("Forma de pagamento", methods, 2, tx && tx_is_card(tx) ? 1 : 0);
    gadd(gd, e->method);
    g_autoptr(GPtrArray) cn = card_names();
    e->card = row_combo("Cartão", (const char *const *)cn->pdata, (int)cn->len, tx && tx_is_card(tx) ? index_of_card(tx->card_id) : 0);
    gadd(gd, e->card);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Conta", (const char *const *)an->pdata, (int)an->len, tx ? index_of_account(tx->account_id) : 0);
    gadd(gd, e->account);
    if (!e->payment && (!tx || tx_is_card(tx))) {
        e->refund = row_switch("Estorno (crédito na fatura)", "Valor devolvido pela loja: abate a fatura e o gasto da categoria",
                               tx && tx_is_refund(tx));
        gadd(gd, e->refund);
    }
    if (!e->payment) {
        e->inv = adw_combo_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->inv), "Fatura");
        e->inv_pick = e->inv_init = tx && tx_is_card(tx) ? tx->invoice : YM_NONE;
        gadd(gd, e->inv);
        g_signal_connect(e->inv, "notify::selected", G_CALLBACK(on_inv_changed), e);
    }
    if (!e->payment) {
        e->note = row_entry("Anotação (opcional)", tx ? tx->note : "", NOTE_MAX);
        gtk_widget_set_tooltip_text(e->note, "Um lembrete só seu: não entra em nenhum cálculo");
        gadd(gd, e->note);
    }
    if (tx && tx->scheduled_date != DAY_NONE) {
        char sd[11];
        g_autofree char *note = g_strdup_printf("Data prevista original: %s. Ela será restaurada se o lançamento voltar a ficar pendente.", day_br(tx->scheduled_date, sd));
        adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(gd), note);
    }
    if (!e->payment) {
        /* novo: só vem como realizado se a data for hoje (Android 1.6.0) */
        GtkWidget *gs = group(mb, NULL);
        const char *two[2] = {"Já paga", "A pagar"};
        gboolean paid0 = tx ? tx->paid : ops_default_paid(on, APP->today);
        e->paid = row_combo("Situação da despesa", two, 2, paid0 ? 0 : 1);
        gadd(gs, e->paid);
        g_signal_connect(e->paid, "notify::selected", G_CALLBACK(on_paid_changed), e);
    }
    if (!tx) {
        GtkWidget *g3 = group(mb, "Parcelamento e repetição");
        e->reps = adw_spin_row_new_with_range(1, 60, 1);
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->reps), "Número de parcelas");
        adw_action_row_set_subtitle(ADW_ACTION_ROW(e->reps), "1 = à vista");
        gadd(g3, e->reps);
        const char *modes[2] = {"O total da compra (divide entre as parcelas)", "O valor de cada parcela"};
        e->mode = row_combo("O valor informado é", modes, 2, 0);
        gadd(g3, e->mode);
        e->recurring = row_switch("Repetir mensalmente", "Cria uma recorrência a partir desta data", FALSE);
        gadd(g3, e->recurring);
        gtk_widget_set_visible(e->recurring, feature_visible(s, FEATURE_RECURRING));
        g_signal_connect(e->reps, "notify::value", G_CALLBACK(on_tx_changed), e);
    }
    tx_set_more(e, tx != NULL);
    g_signal_connect(e->more_btn, "clicked", G_CALLBACK(on_more), e);
    g_signal_connect(e->date, "changed", G_CALLBACK(on_date_changed), e);
    g_signal_connect(e->method, "notify::selected", G_CALLBACK(on_tx_changed), e);
    g_signal_connect(e->card, "notify::selected", G_CALLBACK(on_tx_changed), e);
    g_signal_connect(e->desc, "changed", G_CALLBACK(on_desc), e);
    g_signal_connect(e->cat, "notify::selected", G_CALLBACK(on_cat_changed), e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(tx_save), e);
    g_signal_connect(e->desc, "entry-activated", G_CALLBACK(tx_save), e);
    g_signal_connect(e->value, "entry-activated", G_CALLBACK(tx_save), e);
    g_signal_connect(e->value, "changed", G_CALLBACK(on_value_changed), e);
    if (tx) g_signal_connect(delete_button(f, "Excluir lançamento"), "clicked", G_CALLBACK(tx_delete), e);
    tx_update_visibility(e);
    tx_hint_update(e);
    frame_present(f, tx ? NULL : e->value);
}

/* ================================================================ meta */

typedef struct { Frame *f; char *id; GtkWidget *name, *target, *move, *deadline, *monthly, *from, *account; } GoalEd;
static void goal_ed_free(GoalEd *e) { g_free(e->id); g_free(e); }

static void goal_save(GtkButton *b, GoalEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day dl;
    if (!row_date_get(e->deadline, &dl)) { dlg_notice("Revise os dados", "Prazo inválido. Use DD/MM/AAAA ou deixe em branco."); return; }
    OpErr err;
    /* "Tirar da conta" (Android 1.7): o que for guardado sai da conta escolhida (ou volta para ela, ao retirar) */
    gboolean from = e->from && row_switch_get(e->from);
    gboolean ok = ops_save_goal_ex(APP->state, e->id, row_text(e->name), row_text(e->target), e->move ? row_text(e->move) : "", dl,
                                   row_text(e->monthly), from, from ? account_at(row_combo_get(e->account)) : NULL, APP->today, &err);
    apply(e->f, ok, &err, e->id ? "Meta atualizada" : "Meta criada");
}

static void goal_del(gpointer p) { DelCtx *d = p; ops_delete_goal(APP->state, d->id, APP->today); app_commit(); frame_close(d->f); app_toast("Meta excluída"); }

static void goal_delete(GtkButton *b, GoalEd *e) {
    (void)b;
    Goal *g = app_goal(APP->state, e->id);
    if (!g) return;
    g_autofree char *msg = g_strdup_printf("Excluir a meta “%s”?", g->name);
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir meta", msg, "Excluir", TRUE, goal_del, d, del_ctx_free);
}

void editor_goal(const char *id) { editor_goal_pre(id, NULL, 0, 0); }

void editor_goal_pre(const char *id, const char *pre_name, Cents pre_target, Cents pre_monthly) {
    Goal *g = id ? app_goal(APP->state, id) : NULL;
    GoalEd *e = g_new0(GoalEd, 1);
    e->id = g ? g_strdup(g->id) : NULL;
    g_autofree char *saved = g ? money_fmt(g->saved) : NULL;
    g_autofree char *sub = g ? g_strdup_printf("Guardado até agora: %s", saved) : g_strdup("Dê um nome e um valor ao seu objetivo.");
    Frame *f = frame_new(g ? "Editar meta" : "Nova meta", sub, "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)goal_ed_free);
    GtkWidget *gr = group(f->content, NULL);
    char b1[32], b2[32];
    e->name = row_entry("Nome", g ? g->name : pre_name ? pre_name : "", 60);
    e->target = row_entry("Valor da meta (R$)", g ? money_input(g->target, b1) : pre_target > 0 ? money_input(pre_target, b1) : "", 20);
    gadd(gr, e->name);
    gadd(gr, e->target);
    if (g) {
        e->move = row_entry("Guardar ou retirar agora (R$)", "", 20);
        gtk_widget_set_tooltip_text(e->move, "Ex.: 100 ou -50");
        gadd(gr, e->move);
        e->from = row_switch("Tirar da conta", "O valor sai do saldo da conta (ou volta para ela, ao retirar), sem contar como despesa", TRUE);
        gadd(gr, e->from);
        g_autoptr(GPtrArray) an = account_names();
        e->account = row_combo("Conta", (const char *const *)an->pdata, (int)an->len, 0);
        gadd(gr, e->account);
        g_object_bind_property(e->from, "active", e->account, "visible", G_BINDING_SYNC_CREATE);
    }
    e->deadline = row_date("Prazo (opcional)", g ? g->deadline : DAY_NONE, TRUE);
    e->monthly = row_entry("Contribuição mensal planejada (opcional)",
                           g && g->monthly > 0 ? money_input(g->monthly, b2) : !g && pre_monthly > 0 ? money_input(pre_monthly, b2) : "", 20);
    gadd(gr, e->deadline);
    gadd(gr, e->monthly);
    g_signal_connect(f->save, "clicked", G_CALLBACK(goal_save), e);
    if (g) g_signal_connect(delete_button(f, "Excluir meta"), "clicked", G_CALLBACK(goal_delete), e);
    frame_present(f, g ? e->move : e->name);
}

/* ================================================================ transferência entre contas (Android 1.13) */

typedef struct { Frame *f; char *id; GtkWidget *value, *from, *to, *date, *desc; } TrEd;
static void tr_ed_free(TrEd *e) { g_free(e->id); g_free(e); }

static void tr_save(GtkButton *b, TrEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day date;
    if (!row_date_get(e->date, &date)) date = DAY_NONE;
    OpErr err;
    gboolean ok = ops_save_transfer(APP->state, e->id, account_at(row_combo_get(e->from)), account_at(row_combo_get(e->to)),
                                    row_text(e->value), date, row_text(e->desc), APP->today, &err);
    apply(e->f, ok, &err, e->id ? "Transferência atualizada" : "Transferência feita");
}

static void tr_del(gpointer p) {
    DelCtx *d = p;
    Tx *out, *into;
    if (ops_transfer_legs(APP->state, d->id, &out, &into)) ops_delete_tx(APP->state, out->id, FALSE);
    app_commit();
    frame_close(d->f);
    app_toast("Transferência excluída");
}

static void tr_delete(GtkButton *b, TrEd *e) {
    (void)b;
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir transferência", "Excluir a transferência? O valor volta para a conta de origem.", "Excluir", TRUE,
                tr_del, d, del_ctx_free);
}

void editor_transfer(const char *transfer_id) {
    const AppState *s = APP->state;
    if (s->accounts->len < 2) {
        dlg_notice("Uma conta só", "Cadastre outra conta em Meu dinheiro para transferir entre elas.");
        return;
    }
    Tx *out = NULL, *into = NULL;
    gboolean edit = transfer_id && ops_transfer_legs(s, transfer_id, &out, &into);
    TrEd *e = g_new0(TrEd, 1);
    e->id = edit ? g_strdup(transfer_id) : NULL;
    Frame *f = frame_new(edit ? "Editar transferência" : "Transferir entre contas",
                         "Muda o saldo das duas contas, sem contar como receita nem despesa.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)tr_ed_free);
    GtkWidget *gr = group(f->content, NULL);
    char vb[32];
    e->value = row_entry("Valor (R$)", edit ? money_input(out->value, vb) : "", 20);
    gtk_widget_add_css_class(e->value, "fin-value-row");
    gadd(gr, e->value);
    g_autoptr(GPtrArray) an = account_names();
    e->from = row_combo("Sai de", (const char *const *)an->pdata, (int)an->len, edit ? index_of_account(out->account_id) : 0);
    e->to = row_combo("Entra em", (const char *const *)an->pdata, (int)an->len, edit ? index_of_account(into->account_id) : 1);
    gadd(gr, e->from);
    gadd(gr, e->to);
    GtkWidget *g2 = group(f->content, NULL);
    e->date = row_date("Data", edit ? out->date : APP->today, FALSE);
    e->desc = row_entry("Descrição (opcional)", edit && strcmp(out->desc, TRANSFER_CAT) != 0 ? out->desc : "", 200);
    gtk_widget_set_tooltip_text(e->desc, "Ex.: Guardar na poupança. Em branco, fica \"Transferência\".");
    gadd(g2, e->date);
    gadd(g2, e->desc);
    g_signal_connect(f->save, "clicked", G_CALLBACK(tr_save), e);
    g_signal_connect(e->value, "entry-activated", G_CALLBACK(tr_save), e);
    if (edit) g_signal_connect(delete_button(f, "Excluir transferência"), "clicked", G_CALLBACK(tr_delete), e);
    frame_present(f, edit ? NULL : e->value);
}

/* ================================================================ conta */

typedef struct { Frame *f; char *id; GtkWidget *name, *initial; } AccEd;
static void acc_ed_free(AccEd *e) { g_free(e->id); g_free(e); }

static void acc_save(GtkButton *b, AccEd *e) {
    (void)b;
    if (e->f->closing) return;
    OpErr err;
    gboolean ok = ops_save_account(APP->state, e->id, row_text(e->name), row_text(e->initial), &err);
    apply(e->f, ok, &err, e->id ? "Conta atualizada" : "Conta criada");
}

static void acc_del(gpointer p) {
    DelCtx *d = p;
    OpErr err;
    if (!ops_delete_account(APP->state, d->id, FALSE, &err)) { dlg_notice(err.title, err.msg); return; }
    app_commit();
    frame_close(d->f);
    app_toast("Conta excluída");
}

static void acc_delete(GtkButton *b, AccEd *e) {
    (void)b;
    OpErr err;
    if (!ops_delete_account(APP->state, e->id, TRUE, &err)) { dlg_notice(err.title, err.msg); return; }
    Account *a = app_account(APP->state, e->id);
    g_autofree char *msg = g_strdup_printf("Excluir a conta “%s”?", a ? a->name : "");
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir conta", msg, "Excluir", TRUE, acc_del, d, del_ctx_free);
}

void editor_account(const char *id) {
    Account *a = id ? app_account(APP->state, id) : NULL;
    AccEd *e = g_new0(AccEd, 1);
    e->id = a ? g_strdup(a->id) : NULL;
    Frame *f = frame_new(a ? "Editar conta" : "Nova conta", "O saldo inicial entra no saldo atual.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)acc_ed_free);
    GtkWidget *g = group(f->content, NULL);
    char b1[32];
    e->name = row_entry("Nome", a ? a->name : "", 40);
    e->initial = row_entry("Saldo inicial (R$)", a ? money_input(a->initial, b1) : "0,00", 20);
    gadd(g, e->name);
    gadd(g, e->initial);
    g_signal_connect(f->save, "clicked", G_CALLBACK(acc_save), e);
    if (a && APP->state->accounts->len > 1) g_signal_connect(delete_button(f, "Excluir conta"), "clicked", G_CALLBACK(acc_delete), e);
    frame_present(f, e->name);
}

/* ================================================================ cartão */

typedef struct {
    Frame *f; char *id; GtkWidget *name, *limit, *close, *due;
    GtkWidget *inv_box; /* compras da fatura mostrada, com mover para a anterior ou a seguinte (FATURA-DA-COMPRA.md) */
    Ym inv_ym;
} CardEd;
static void card_ed_free(CardEd *e) { g_free(e->id); g_free(e); }

/* ---- compras por fatura (FATURA-DA-COMPRA.md) */
typedef struct { CardEd *e; char *tx_id; int by; } InvMove;
static void inv_move_free(gpointer p) { InvMove *m = p; g_free(m->tx_id); g_free(m); }
static void card_inv_fill(CardEd *e);

static void card_inv_shift(CardEd *e, int by) { e->inv_ym += by; card_inv_fill(e); }
static void card_inv_prev(gpointer p) { card_inv_shift(p, -1); }
static void card_inv_next(gpointer p) { card_inv_shift(p, 1); }

static void card_inv_move(gpointer p) {
    InvMove *m = p;
    CardEd *e = m->e;
    int by = m->by;
    OpErr err;
    if (!ops_move_invoice(APP->state, m->tx_id, by, &err)) { dlg_notice(err.title, err.msg); return; }
    app_commit();
    Ym to = e->inv_ym + by;
    app_toast("Compra movida para a fatura de %s/%d.", BR_MONTHS_SHORT[ym_month(to) - 1], ym_year(to));
    card_inv_fill(e); /* destrói o botão clicado (e [m]) depois do uso */
}

static void card_inv_fill(CardEd *e) {
    Card *c = app_card(APP->state, e->id);
    if (!c || !e->inv_box) return;
    w_clear(e->inv_box);
    Ym ym = e->inv_ym;
    char d1[11], d2[11];
    GtkWidget *nav = w_hbox(8);
    GtkWidget *prev = w_button(NULL, "chevron-left", "circular flat", card_inv_prev, e, NULL);
    gtk_widget_set_tooltip_text(prev, "Fatura anterior");
    gtk_accessible_update_property(GTK_ACCESSIBLE(prev), GTK_ACCESSIBLE_PROPERTY_LABEL, "Fatura anterior", -1);
    GtkWidget *next = w_button(NULL, "chevron-right", "circular flat", card_inv_next, e, NULL);
    gtk_widget_set_tooltip_text(next, "Próxima fatura");
    gtk_accessible_update_property(GTK_ACCESSIBLE(next), GTK_ACCESSIBLE_PROPERTY_LABEL, "Próxima fatura", -1);
    g_autofree char *head = g_strdup_printf("Fatura de %s/%d · fecha %s · vence %s", BR_MONTHS_SHORT[ym_month(ym) - 1], ym_year(ym),
                                            day_br(invoice_close(c, ym), d1), day_br(invoice_due(c, ym), d2));
    GtkWidget *hl = w_label(head, "heading");
    gtk_widget_set_hexpand(hl, TRUE);
    gtk_label_set_wrap(GTK_LABEL(hl), TRUE);
    w_add(nav, prev);
    w_add(nav, hl);
    w_add(nav, next);
    w_add(e->inv_box, nav);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
    int n = 0;
    for (guint i = 0; i < APP->state->txs->len; i++) {
        Tx *t = APP->state->txs->pdata[i];
        if (t->kind != KIND_EXPENSE || strcmp(t->card_id, c->id) != 0 || tx_invoice_ym(c, t) != ym) continue;
        n++;
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), t->desc);
        g_autofree char *val = app_money(t->value);
        g_autofree char *sub = g_strdup_printf("%s · %s · %s%s", day_br(t->date, d1), t->category, val,
                                               t->invoice != YM_NONE ? " · fatura escolhida" : "");
        adw_action_row_set_subtitle(ADW_ACTION_ROW(row), sub);
        for (int k = 0; k < 2; k++) {
            int by = k == 0 ? -1 : 1;
            Ym to = ym + by;
            InvMove *m = g_new0(InvMove, 1);
            m->e = e; m->tx_id = g_strdup(t->id); m->by = by;
            g_autofree char *lbl = g_strdup_printf("%s %s/%d", by < 0 ? "‹" : "Para", BR_MONTHS_SHORT[ym_month(to) - 1], ym_year(to));
            g_autofree char *full = by < 0 ? g_strdup_printf("Para %s/%d", BR_MONTHS_SHORT[ym_month(to) - 1], ym_year(to)) : g_strdup_printf("%s ›", lbl);
            GtkWidget *b = w_button(full, NULL, "flat", card_inv_move, m, inv_move_free);
            g_autofree char *tip = g_strdup_printf("Mover %s para a fatura de %s/%d", t->desc, BR_MONTHS_SHORT[ym_month(to) - 1], ym_year(to));
            gtk_widget_set_tooltip_text(b, tip);
            gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
            adw_action_row_add_suffix(ADW_ACTION_ROW(row), b);
        }
        gtk_list_box_append(GTK_LIST_BOX(list), row);
    }
    if (n) w_add(e->inv_box, list);
    else w_add(e->inv_box, w_label_wrap("Nenhuma compra nesta fatura.", "fin-muted"));
    w_add(e->inv_box, w_label_wrap("Se o banco colocou uma compra em outra fatura (fechou em outro dia, no meio do dia ou lançou com atraso), "
                                   "mova para a anterior ou a seguinte. A data da compra não muda; numa compra parcelada, as parcelas "
                                   "seguintes vão junto.", "fin-muted caption"));
}

static void card_save(GtkButton *b, CardEd *e) {
    (void)b;
    if (e->f->closing) return;
    char c[8], d[8];
    g_snprintf(c, sizeof c, "%d", (int)adw_spin_row_get_value(ADW_SPIN_ROW(e->close)));
    g_snprintf(d, sizeof d, "%d", (int)adw_spin_row_get_value(ADW_SPIN_ROW(e->due)));
    OpErr err;
    gboolean ok = ops_save_card(APP->state, e->id, row_text(e->name), row_text(e->limit), c, d, &err);
    apply(e->f, ok, &err, e->id ? "Cartão atualizado" : "Cartão criado");
}

static void card_del(gpointer p) {
    DelCtx *d = p;
    OpErr err;
    if (!ops_delete_card(APP->state, d->id, FALSE, &err)) { dlg_notice(err.title, err.msg); return; }
    bill_forget_password(d->id); /* a senha da fatura lembrada vai junto */
    app_commit();
    frame_close(d->f);
    app_toast("Cartão excluído");
}

static void card_delete(GtkButton *b, CardEd *e) {
    (void)b;
    OpErr err;
    if (!ops_delete_card(APP->state, e->id, TRUE, &err)) { dlg_notice(err.title, err.msg); return; }
    Card *c = app_card(APP->state, e->id);
    g_autofree char *msg = g_strdup_printf("Excluir o cartão “%s”?", c ? c->name : "");
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir cartão", msg, "Excluir", TRUE, card_del, d, del_ctx_free);
}

static void card_open_bill(gpointer p) {
    CardEd *e = p;
    g_autofree char *id = g_strdup(e->id);
    e->f->closing = TRUE;
    adw_dialog_force_close(e->f->dialog);
    bill_import_open(id);
}

static void card_forget_pw(gpointer p) {
    GtkWidget *row = p;
    bill_forget_password(g_object_get_data(G_OBJECT(row), "card-id"));
    gtk_widget_set_visible(row, FALSE);
    app_toast("Senha esquecida");
}

static GtkWidget *day_spin(const char *title, int v) {
    GtkWidget *r = adw_spin_row_new_with_range(1, 31, 1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), title);
    adw_spin_row_set_value(ADW_SPIN_ROW(r), v);
    return r;
}

void editor_card(const char *id) {
    Card *c = id ? app_card(APP->state, id) : NULL;
    CardEd *e = g_new0(CardEd, 1);
    e->id = c ? g_strdup(c->id) : NULL;
    Frame *f = frame_new(c ? "Editar cartão" : "Novo cartão", "Compras feitas após o dia de fechamento entram na fatura seguinte.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)card_ed_free);
    GtkWidget *g = group(f->content, NULL);
    char b1[32];
    e->name = row_entry("Nome", c ? c->name : "", 40);
    e->limit = row_entry("Limite (R$)", c ? money_input(c->limit, b1) : "", 20);
    e->close = day_spin("Fecha dia", c ? c->close : 5);
    e->due = day_spin("Vence dia", c ? c->due : 12);
    gadd(g, e->name);
    gadd(g, e->limit);
    gadd(g, e->close);
    gadd(g, e->due);
    g_signal_connect(f->save, "clicked", G_CALLBACK(card_save), e);
    if (c) {
        GtkWidget *bill = w_button("Ler a fatura deste cartão (PDF)", "receipt-long", "pill", card_open_bill, e, NULL);
        gtk_widget_set_halign(bill, GTK_ALIGN_START);
        w_add(f->content, bill);
        /* senha do PDF da fatura lembrada só neste computador (FATURAS.md): dá para esquecer a qualquer momento */
        if (bill_card_has_password(c->id)) {
            GtkWidget *row = w_hbox(10);
            GtkWidget *l = w_label_wrap("Senha do PDF da fatura lembrada neste computador.", "fin-muted");
            gtk_widget_set_hexpand(l, TRUE);
            w_add(row, l);
            w_add(row, w_button("Esquecer senha", NULL, "destructive-action pill", card_forget_pw, row, NULL));
            g_object_set_data_full(G_OBJECT(row), "card-id", g_strdup(c->id), g_free);
            w_add(f->content, row);
        }
        /* compras por fatura: começa na fatura em aberto (sem ela, na mais recente ou na de hoje) */
        CardStatus st;
        card_status(APP->state, c, APP->today, &st);
        const Invoice *cur = card_status_current(&st);
        e->inv_ym = cur ? cur->ym : st.invoices->len ? g_array_index(st.invoices, Invoice, st.invoices->len - 1).ym : invoice_ym(c, APP->today);
        card_status_clear(&st);
        GtkWidget *gi = group(f->content, "Compras por fatura");
        (void)gi;
        e->inv_box = w_vbox(8);
        w_add(f->content, e->inv_box);
        card_inv_fill(e);
        g_signal_connect(delete_button(f, "Excluir cartão"), "clicked", G_CALLBACK(card_delete), e);
    }
    frame_present(f, e->name);
}

/* ================================================================ pagar fatura */

typedef struct { Frame *f; char *card_id; GtkWidget *value, *account, *date; } PayEd;
static void pay_ed_free(PayEd *e) { g_free(e->card_id); g_free(e); }

static void pay_save(GtkButton *b, PayEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day d;
    if (!row_date_get(e->date, &d)) d = DAY_NONE;
    OpErr err;
    gboolean ok = ops_pay_invoice(APP->state, e->card_id, row_text(e->value), account_at(row_combo_get(e->account)), d, &err);
    apply(e->f, ok, &err, "Pagamento registrado");
}

void editor_pay_invoice(const char *card_id) {
    Card *c = app_card(APP->state, card_id);
    CardStatus st = {0};
    const Invoice *cur = NULL;
    if (c) { card_status(APP->state, c, APP->today, &st); cur = card_status_current(&st); }
    if (!c || !cur) {
        if (c) card_status_clear(&st);
        dlg_notice("Fatura", "Não há fatura em aberto neste cartão.");
        return;
    }
    PayEd *e = g_new0(PayEd, 1);
    e->card_id = g_strdup(c->id);
    g_autofree char *ml = br_month_label(cur->ym);
    g_autofree char *open = money_fmt(invoice_open(cur));
    char d[11], vb[32];
    g_autofree char *title = g_strdup_printf("Pagar fatura · %s", c->name);
    g_autofree char *sub = g_strdup_printf("Fatura de %s · vence %s · em aberto %s", ml, day_br(cur->due, d), open);
    Frame *f = frame_new(title, sub, "Registrar pagamento");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)pay_ed_free);
    GtkWidget *g = group(f->content, NULL);
    e->value = row_entry("Valor pago (R$)", money_input(invoice_open(cur), vb), 20);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Pago com a conta", (const char *const *)an->pdata, (int)an->len, 0);
    e->date = row_date("Data do pagamento", APP->today, FALSE);
    gadd(g, e->value);
    gadd(g, e->account);
    gadd(g, e->date);
    card_status_clear(&st);
    g_signal_connect(f->save, "clicked", G_CALLBACK(pay_save), e);
    frame_present(f, e->value);
}

/* ================================================================ recorrência */

typedef struct { Frame *f; char *id; GtkWidget *desc, *value, *kind, *day, *cat, *account, *card, *active, *start; Kind k; } RecEd;
static void rec_ed_free(RecEd *e) { g_free(e->id); g_free(e); }

static void rec_kind_changed(GObject *o, GParamSpec *p, RecEd *e) {
    (void)o; (void)p;
    Kind k = row_combo_get(e->kind) == 1 ? KIND_INCOME : KIND_EXPENSE;
    if (k != e->k) {
        e->k = k;
        const char *cur = combo_name(e->cat);
        g_autofree char *keep = g_strdup(app_has_category(APP->state, k, cur) ? cur : app_first_category(APP->state, k));
        g_autoptr(GPtrArray) names = cats_with(k, NULL);
        combo_set_items(e->cat, names, keep);
    }
    gtk_widget_set_visible(e->card, k == KIND_EXPENSE && APP->state->cards->len);
}

static void rec_save(GtkButton *b, RecEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day start = DAY_NONE;
    if (e->start && !row_date_get(e->start, &start)) start = DAY_NONE;
    char day[8];
    g_snprintf(day, sizeof day, "%d", (int)adw_spin_row_get_value(ADW_SPIN_ROW(e->day)));
    int ci = row_combo_get(e->card);
    const char *card = e->k == KIND_EXPENSE && ci > 0 ? card_at(ci - 1) : "";
    OpErr err;
    gboolean ok = ops_save_recurring(APP->state, e->id, e->k, row_text(e->desc), row_text(e->value), day, combo_name(e->cat),
                                     account_at(row_combo_get(e->account)), card, e->active ? row_switch_get(e->active) : TRUE, start,
                                     APP->today, &err);
    apply(e->f, ok, &err, e->id ? "Recorrência atualizada" : "Recorrência criada");
}

static void rec_del(gpointer p) { DelCtx *d = p; ops_delete_recurring(APP->state, d->id); app_commit(); frame_close(d->f); app_toast("Recorrência excluída"); }

static void rec_delete(GtkButton *b, RecEd *e) {
    (void)b;
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir recorrência", "Excluir esta recorrência? Os lançamentos já criados serão mantidos.", "Excluir", TRUE, rec_del, d, del_ctx_free);
}

void editor_recurring(const char *id) {
    const AppState *s = APP->state;
    Recurring *r = id ? app_recurring(s, id) : NULL;
    RecEd *e = g_new0(RecEd, 1);
    e->id = r ? g_strdup(r->id) : NULL;
    e->k = r ? r->kind : KIND_EXPENSE;
    Frame *f = frame_new(r ? "Editar recorrência" : "Nova recorrência", "Cria um lançamento pendente por mês, a partir da data de início.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)rec_ed_free);
    GtkWidget *g = group(f->content, NULL);
    char vb[32];
    e->desc = row_entry("Descrição", r ? r->desc : "", 120);
    e->value = row_entry("Valor (R$)", r ? money_input(r->value, vb) : "", 20);
    const char *kinds[2] = {"Despesa", "Receita"};
    e->kind = row_combo("Tipo", kinds, 2, e->k == KIND_INCOME ? 1 : 0);
    e->day = adw_spin_row_new_with_range(1, 31, 1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->day), "Dia do mês");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->day), "Em meses mais curtos, usa o último dia");
    adw_spin_row_set_value(ADW_SPIN_ROW(e->day), r ? r->day : 1);
    g_autoptr(GPtrArray) cats = cats_with(e->k, r ? r->category : NULL);
    e->cat = combo_of("Categoria", cats, r ? r->category : app_first_category(s, e->k));
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Conta", (const char *const *)an->pdata, (int)an->len, r ? index_of_account(r->account_id) : 0);
    GPtrArray *cn = g_ptr_array_new();
    g_ptr_array_add(cn, "Nenhum (debita da conta)");
    for (guint i = 0; i < s->cards->len; i++) g_ptr_array_add(cn, ((Card *)s->cards->pdata[i])->name);
    e->card = row_combo("Cartão (opcional)", (const char *const *)cn->pdata, (int)cn->len, r && r->card_id[0] ? index_of_card(r->card_id) + 1 : 0);
    g_ptr_array_unref(cn);
    gadd(g, e->desc);
    gadd(g, e->value);
    gadd(g, e->kind);
    gadd(g, e->day);
    gadd(g, e->cat);
    gadd(g, e->account);
    gadd(g, e->card);
    if (r) {
        e->active = row_switch("Ativa", "Pausada não gera novos lançamentos", r->active);
        gadd(g, e->active);
    } else {
        e->start = row_date("Começa em", APP->today, FALSE);
        gadd(g, e->start);
    }
    g_signal_connect(e->kind, "notify::selected", G_CALLBACK(rec_kind_changed), e);
    rec_kind_changed(NULL, NULL, e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(rec_save), e);
    if (r) g_signal_connect(delete_button(f, "Excluir recorrência"), "clicked", G_CALLBACK(rec_delete), e);
    frame_present(f, e->desc);
}

/* ================================================================ limite */

typedef struct { Frame *f; char *current; GtkWidget *cat, *value; } LimEd;
static void lim_ed_free(LimEd *e) { g_free(e->current); g_free(e); }

static void lim_save(GtkButton *b, LimEd *e) {
    (void)b;
    if (e->f->closing) return;
    OpErr err;
    gboolean ok = ops_save_limit(APP->state, e->current, combo_name(e->cat), row_text(e->value), &err);
    apply(e->f, ok, &err, "Limite salvo");
}

typedef struct { char *cat; Frame *f; } LimDel;
static void lim_del_free(gpointer p) { LimDel *d = p; g_free(d->cat); g_free(d); }
static void lim_del(gpointer p) { LimDel *d = p; ops_delete_limit(APP->state, d->cat); app_commit(); frame_close(d->f); app_toast("Limite excluído"); }

static void lim_delete(GtkButton *b, LimEd *e) {
    (void)b;
    g_autofree char *msg = g_strdup_printf("Excluir o limite de “%s”?", e->current);
    LimDel *d = g_new0(LimDel, 1);
    d->cat = g_strdup(e->current);
    d->f = e->f;
    dlg_confirm("Excluir limite", msg, "Excluir", TRUE, lim_del, d, lim_del_free);
}

void editor_limit(const char *category) {
    LimEd *e = g_new0(LimEd, 1);
    e->current = g_strdup(category);
    Frame *f = frame_new(category ? "Editar limite" : "Novo limite", "Valor máximo mensal da categoria. Despesas pendentes do mês também contam.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)lim_ed_free);
    GtkWidget *g = group(f->content, NULL);
    g_autoptr(GPtrArray) cats = cats_with(KIND_EXPENSE, category);
    e->cat = combo_of("Categoria", cats, category ? category : app_first_category(APP->state, KIND_EXPENSE));
    Cents v = 0;
    char vb[32];
    gboolean has = category && app_limit(APP->state, category, &v);
    e->value = row_entry("Valor mensal (R$)", has ? money_input(v, vb) : "", 20);
    gadd(g, e->cat);
    gadd(g, e->value);
    g_signal_connect(f->save, "clicked", G_CALLBACK(lim_save), e);
    if (category) g_signal_connect(delete_button(f, "Excluir limite"), "clicked", G_CALLBACK(lim_delete), e);
    frame_present(f, e->value);
}

/* ================================================================ despesas compartilhadas (Android 1.8) */

typedef struct {
    Frame *f;
    char *id;
    GtkWidget *name, *total, *date, *split, *payer, *note;
    GtkWidget *people_box; /* linhas: GtkBox com [nome][parte][remover] */
    gboolean syncing;
} ShEd;

static void sh_ed_free(ShEd *e) { g_free(e->id); g_free(e); }

static void sh_sync_payer(ShEd *e);

static void sh_row_remove(GtkButton *b, ShEd *e) {
    GtkWidget *row = gtk_widget_get_parent(GTK_WIDGET(b));
    gtk_box_remove(GTK_BOX(e->people_box), row);
    sh_sync_payer(e);
}

static void sh_name_changed(GtkEditable *ed, ShEd *e) { (void)ed; sh_sync_payer(e); }

static void sh_add_row(ShEd *e, const char *pid, const char *name, const char *share) {
    GtkWidget *row = w_hbox(6);
    g_object_set_data_full(G_OBJECT(row), "pid", g_strdup(pid ? pid : ""), g_free);
    GtkWidget *n = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(n), "Nome");
    gtk_entry_set_max_length(GTK_ENTRY(n), SHARED_PERSON_MAX);
    gtk_editable_set_text(GTK_EDITABLE(n), name ? name : "");
    gtk_widget_set_hexpand(n, TRUE);
    g_signal_connect(n, "changed", G_CALLBACK(sh_name_changed), e);
    GtkWidget *v = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(v), "Parte (R$)");
    gtk_editable_set_width_chars(GTK_EDITABLE(v), 10);
    gtk_editable_set_text(GTK_EDITABLE(v), share ? share : "");
    gtk_widget_set_visible(v, row_combo_get(e->split) == SPLIT_CUSTOM);
    g_autofree char *close_icon = icon_name("close");
    GtkWidget *rm = gtk_button_new_from_icon_name(close_icon);
    gtk_widget_add_css_class(rm, "flat");
    gtk_widget_set_tooltip_text(rm, "Remover participante");
    w_a11y_name_from_tooltip(rm);
    g_signal_connect(rm, "clicked", G_CALLBACK(sh_row_remove), e);
    g_object_set_data(G_OBJECT(row), "name", n);
    g_object_set_data(G_OBJECT(row), "share", v);
    w_add(row, n);
    w_add(row, v);
    w_add(row, rm);
    w_add(e->people_box, row);
}

static void sh_add_clicked(GtkButton *b, ShEd *e) { (void)b; sh_add_row(e, NULL, "", ""); sh_sync_payer(e); }

/* "Quem pagou" acompanha os nomes digitados, mantendo a posição escolhida */
static void sh_sync_payer(ShEd *e) {
    if (e->syncing) return;
    e->syncing = TRUE;
    int keep = row_combo_get(e->payer);
    GtkStringList *sl = gtk_string_list_new(NULL);
    int i = 0;
    for (GtkWidget *r = gtk_widget_get_first_child(e->people_box); r; r = gtk_widget_get_next_sibling(r), i++) {
        const char *t = gtk_editable_get_text(GTK_EDITABLE(g_object_get_data(G_OBJECT(r), "name")));
        g_autofree char *lab = *t ? g_strdup(t) : g_strdup_printf("Pessoa %d", i + 1);
        gtk_string_list_append(sl, lab);
    }
    adw_combo_row_set_model(ADW_COMBO_ROW(e->payer), G_LIST_MODEL(sl));
    g_object_unref(sl);
    if (keep >= 0 && keep < i) adw_combo_row_set_selected(ADW_COMBO_ROW(e->payer), (guint)keep);
    e->syncing = FALSE;
}

static void sh_split_changed(GObject *o, GParamSpec *ps, ShEd *e) {
    (void)o; (void)ps;
    gboolean custom = row_combo_get(e->split) == SPLIT_CUSTOM;
    for (GtkWidget *r = gtk_widget_get_first_child(e->people_box); r; r = gtk_widget_get_next_sibling(r))
        gtk_widget_set_visible(g_object_get_data(G_OBJECT(r), "share"), custom);
}

void shared_sheet(const char *id);

static void sh_save(GtkButton *b, ShEd *e) {
    (void)b;
    if (e->f->closing) return;
    g_autoptr(GArray) ppl = g_array_new(FALSE, TRUE, sizeof(SharedPersonDraft));
    for (GtkWidget *r = gtk_widget_get_first_child(e->people_box); r; r = gtk_widget_get_next_sibling(r)) {
        SharedPersonDraft p = {g_object_get_data(G_OBJECT(r), "pid"),
                               gtk_editable_get_text(GTK_EDITABLE(g_object_get_data(G_OBJECT(r), "name"))),
                               gtk_editable_get_text(GTK_EDITABLE(g_object_get_data(G_OBJECT(r), "share")))};
        g_array_append_val(ppl, p);
    }
    Day date;
    if (!row_date_get(e->date, &date)) date = DAY_NONE;
    SharedDraft d = {.name = row_text(e->name), .total = row_text(e->total), .date = date,
                     .split = row_combo_get(e->split) == SPLIT_CUSTOM ? SPLIT_CUSTOM : SPLIT_EQUAL,
                     .people = (const SharedPersonDraft *)ppl->data, .n_people = (int)ppl->len,
                     .payer_index = row_combo_get(e->payer), .note = row_text(e->note)};
    OpErr err;
    g_autofree char *saved = NULL;
    gboolean ok = shared_save(APP->state, e->id, &d, &saved, &err);
    if (apply(e->f, ok, &err, e->id ? "Despesa atualizada" : "Despesa compartilhada criada")) shared_sheet(saved);
}

void editor_shared(const char *id) {
    SharedExpense *x = id ? app_shared(APP->state, id) : NULL;
    ShEd *e = g_new0(ShEd, 1);
    e->id = x ? g_strdup(x->id) : NULL;
    Frame *f = frame_new(x ? "Editar despesa compartilhada" : "Nova despesa compartilhada",
                         "Quem pagou recebe de cada participante a parte dele. Não mexe no saldo das contas nem nos lançamentos.", "Salvar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)sh_ed_free);
    GtkWidget *g1 = group(f->content, NULL);
    char b1[48];
    e->name = row_entry("Nome", x ? x->name : "", SHARED_NAME_MAX);
    gtk_widget_set_tooltip_text(e->name, "Ex.: Mercado do mês");
    e->total = row_entry("Valor total (R$)", x ? money_input(x->total, b1) : "", 20);
    e->date = row_date("Data", x ? x->date : APP->today, FALSE);
    const char *splits[2] = {"Partes iguais", "Valor de cada um"};
    e->split = row_combo("Divisão", splits, 2, x && x->split == SPLIT_CUSTOM ? 1 : 0);
    gadd(g1, e->name);
    gadd(g1, e->total);
    gadd(g1, e->date);
    gadd(g1, e->split);

    w_add(f->content, w_label("Participantes", "heading"));
    w_add(f->content, w_label_wrap("Inclua quem pagou. Na divisão \"Valor de cada um\", as partes precisam somar o total.", "fin-muted caption"));
    e->people_box = w_vbox(6);
    w_add(f->content, e->people_box);
    const char *empty[1] = {""};
    e->payer = row_combo("Quem pagou", empty, 1, 0);
    int payer_idx = 0;
    if (x) {
        for (guint i = 0; i < x->people->len; i++) {
            SharedPerson *p = x->people->pdata[i];
            char b2[48];
            sh_add_row(e, p->id, p->name, money_input(p->share, b2));
            if (!strcmp(p->id, x->payer_id)) payer_idx = (int)i;
        }
    } else {
        sh_add_row(e, NULL, "", "");
        sh_add_row(e, NULL, "", "");
    }
    GtkWidget *add = gtk_button_new_with_label("Adicionar pessoa");
    gtk_widget_add_css_class(add, "fin-pill");
    gtk_widget_set_halign(add, GTK_ALIGN_START);
    g_signal_connect(add, "clicked", G_CALLBACK(sh_add_clicked), e);
    w_add(f->content, add);
    GtkWidget *g2 = group(f->content, NULL);
    gadd(g2, e->payer);
    e->note = row_entry("Observação (opcional)", x ? x->note : "", SHARED_NOTE_MAX);
    gadd(g2, e->note);
    sh_sync_payer(e);
    adw_combo_row_set_selected(ADW_COMBO_ROW(e->payer), (guint)payer_idx);
    g_signal_connect(e->split, "notify::selected", G_CALLBACK(sh_split_changed), e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(sh_save), e);
    frame_present(f, e->name);
}

/* ---- registrar pagamento */

typedef struct { Frame *f; char *expense, *person; GtkWidget *value, *date; } ShPayEd;
static void sh_pay_ed_free(ShPayEd *e) { g_free(e->expense); g_free(e->person); g_free(e); }

static void sh_pay_save(GtkButton *b, ShPayEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day date;
    if (!row_date_get(e->date, &date)) date = DAY_NONE;
    OpErr err;
    gboolean ok = shared_add_payment(APP->state, e->expense, e->person, row_text(e->value), date, &err);
    g_autofree char *exp = g_strdup(e->expense);
    if (apply(e->f, ok, &err, "Pagamento registrado")) shared_sheet(exp);
}

static void shared_payment_editor(const char *expense_id, const char *person_id) {
    SharedExpense *x = app_shared(APP->state, expense_id);
    const SharedPerson *p = x ? shared_person(x, person_id) : NULL;
    if (!p) return;
    SharedSummary sm;
    shared_summary(x, &sm);
    Cents rem = 0;
    for (guint i = 0; i < sm.people->len; i++) {
        PersonStatus *ps = &g_array_index(sm.people, PersonStatus, i);
        if (ps->person == p) rem = person_remaining(ps);
    }
    shared_summary_clear(&sm);
    g_autofree char *mr = app_money(rem);
    g_autofree char *sub = g_strdup_printf("%s deve %s. O pagamento pode ser parcial.", p->name, mr);
    ShPayEd *e = g_new0(ShPayEd, 1);
    e->expense = g_strdup(expense_id);
    e->person = g_strdup(person_id);
    Frame *f = frame_new("Registrar pagamento", sub, "Registrar");
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)sh_pay_ed_free);
    GtkWidget *g = group(f->content, NULL);
    char b[48];
    e->value = row_entry("Valor (R$)", money_input(rem, b), 20);
    e->date = row_date("Data", APP->today, FALSE);
    gadd(g, e->value);
    gadd(g, e->date);
    g_signal_connect(f->save, "clicked", G_CALLBACK(sh_pay_save), e);
    frame_present(f, e->value);
}

/* ---- detalhes: quem deve, pagamentos, editar e excluir */

typedef struct { char *expense, *other; AdwDialog *dlg; } ShAct;
static void sh_act_free(gpointer p) { ShAct *a = p; g_free(a->expense); g_free(a->other); g_free(a); }

static void sh_reopen(ShAct *a) {
    g_autofree char *id = g_strdup(a->expense);
    adw_dialog_force_close(a->dlg);
    if (app_shared(APP->state, id)) shared_sheet(id);
}

static void act_pay(gpointer p) {
    ShAct *a = p;
    g_autofree char *x = g_strdup(a->expense), *o = g_strdup(a->other);
    adw_dialog_force_close(a->dlg);
    shared_payment_editor(x, o);
}

static void act_settle(gpointer p) {
    ShAct *a = p;
    OpErr err;
    if (!shared_settle(APP->state, a->expense, a->other, APP->today, &err)) { dlg_notice(err.title, err.msg); return; }
    app_commit();
    app_toast("Parte quitada");
    sh_reopen(a);
}

static void act_del_payment_ok(gpointer p) {
    ShAct *a = p;
    shared_delete_payment(APP->state, a->expense, a->other);
    app_commit();
    app_toast("Pagamento excluído");
    sh_reopen(a);
}

static ShAct *sh_act(AdwDialog *d, const char *x, const char *o) {
    ShAct *a = g_new0(ShAct, 1);
    a->dlg = d;
    a->expense = g_strdup(x);
    a->other = g_strdup(o);
    return a;
}

static void act_del_payment(gpointer p) {
    ShAct *a = p;
    dlg_confirm("Excluir pagamento", "Excluir este pagamento? O valor volta a ficar pendente.", "Excluir", TRUE, act_del_payment_ok,
                sh_act(a->dlg, a->expense, a->other), sh_act_free);
}

static void act_edit(gpointer p) {
    ShAct *a = p;
    g_autofree char *x = g_strdup(a->expense);
    adw_dialog_force_close(a->dlg);
    editor_shared(x);
}

static void act_delete_ok(gpointer p) {
    ShAct *a = p;
    shared_delete(APP->state, a->expense);
    app_commit();
    adw_dialog_force_close(a->dlg);
    app_toast("Despesa compartilhada excluída");
}

static void act_delete(gpointer p) {
    ShAct *a = p;
    dlg_confirm("Excluir despesa compartilhada", "Excluir a despesa e todos os pagamentos registrados nela?", "Excluir", TRUE,
                act_delete_ok, sh_act(a->dlg, a->expense, NULL), sh_act_free);
}

/* comprovante (Android 1.9): imagem PNG ou PDF, para mandar no grupo */
typedef struct { char *id; gboolean pdf; } RcptCtx;

static void receipt_saved(GObject *src, GAsyncResult *res, gpointer p) {
    RcptCtx *c = p;
    g_autoptr(GError) e = NULL;
    app_external_end();
    g_autoptr(GFile) f = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, &e);
    const SharedExpense *x = f && !APP->locked ? app_shared(APP->state, c->id) : NULL;
    if (x) {
        g_autofree char *path = g_file_get_path(f);
        if (!path) dlg_notice("Não foi possível salvar", "Escolha uma pasta deste computador.");
        else if (shared_receipt_write(x, path, c->pdf, &e)) {
            g_autofree char *name = g_file_get_basename(f);
            app_toast("Comprovante salvo: %s", name);
        } else dlg_notice("Não foi possível salvar o comprovante", e->message);
    }
    g_free(c->id);
    g_free(c);
}

/* "comprovante-mercado-do-mes-2026-11-02" (como o Android) */
static char *receipt_base(const SharedExpense *x) {
    g_autofree char *f = text_fold(x->name);
    GString *slug = g_string_new(NULL);
    for (const char *p = f; *p && slug->len < 40; p++) {
        if (g_ascii_isalnum(*p)) g_string_append_c(slug, *p);
        else if (slug->len && slug->str[slug->len - 1] != '-') g_string_append_c(slug, '-');
    }
    while (slug->len && slug->str[slug->len - 1] == '-') g_string_truncate(slug, slug->len - 1);
    if (!slug->len) g_string_append(slug, "despesa");
    char d[11];
    g_autofree char *s = g_string_free(slug, FALSE);
    return g_strdup_printf("comprovante-%s-%s", s, day_iso(x->date, d));
}

static void save_receipt(const char *id, gboolean pdf) {
    const SharedExpense *x = app_shared(APP->state, id);
    if (!x) return;
    g_autofree char *base = receipt_base(x);
    g_autofree char *name = g_strdup_printf("%s.%s", base, pdf ? "pdf" : "png");
    GtkFileDialog *d = gtk_file_dialog_new();
    gtk_file_dialog_set_title(d, pdf ? "Salvar comprovante em PDF" : "Salvar comprovante como imagem");
    gtk_file_dialog_set_initial_name(d, name);
    RcptCtx *c = g_new0(RcptCtx, 1);
    c->id = g_strdup(id);
    c->pdf = pdf;
    app_external_begin();
    gtk_file_dialog_save(d, APP->window, APP->files, receipt_saved, c);
    g_object_unref(d);
}

static void act_png(gpointer p) { save_receipt(((ShAct *)p)->expense, FALSE); }
static void act_pdf(gpointer p) { save_receipt(((ShAct *)p)->expense, TRUE); }

void shared_sheet(const char *id) {
    SharedExpense *x = app_shared(APP->state, id);
    if (!x) return;
    AdwDialog *d = adw_dialog_new();
    adw_dialog_set_title(d, x->name);
    adw_dialog_set_content_width(d, 560);
    adw_dialog_set_content_height(d, 640);
    GtkWidget *tv = adw_toolbar_view_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), adw_header_bar_new());
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *c = w_vbox(12);
    gtk_widget_set_margin_start(c, 18);
    gtk_widget_set_margin_end(c, 18);
    gtk_widget_set_margin_top(c, 12);
    gtk_widget_set_margin_bottom(c, 18);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), c);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), sw);
    adw_dialog_set_child(d, tv);

    SharedSummary sm;
    shared_summary(x, &sm);
    const SharedPerson *payer = shared_person(x, x->payer_id);
    char dt[11];
    g_autofree char *mt = app_money(x->total);
    g_autofree char *head = g_strdup_printf("%s · %s · pagou: %s · %s", mt, day_br(x->date, dt), payer ? payer->name : "?",
                                            x->split == SPLIT_CUSTOM ? "valor de cada um" : "partes iguais");
    w_add(c, w_label_wrap(head, "fin-muted"));
    GtkWidget *tot = w_hbox(10);
    gtk_box_set_homogeneous(GTK_BOX(tot), TRUE);
    GtkWidget *a1 = w_vbox(2), *a2 = w_vbox(2);
    w_add(a1, w_label("Falta receber", "fin-muted caption"));
    w_add(a1, w_money(shared_pending(&sm), "fin-money-mid fin-red"));
    w_add(a2, w_label("Recebido", "fin-muted caption"));
    w_add(a2, w_money(sm.received, "fin-money-mid fin-green"));
    w_add(tot, a1);
    w_add(tot, a2);
    w_add(c, tot);
    w_add(c, w_label(shared_state_label(shared_state(&sm)), "heading"));
    if (x->note[0]) w_add(c, w_label_wrap(x->note, "fin-muted"));
    if (x->receipt[0]) w_add(c, w_label_wrap("Tem comprovante guardado no app Android.", "fin-muted caption"));

    w_add(c, w_label("Participantes", "heading"));
    for (guint i = 0; i < sm.people->len; i++) {
        PersonStatus *ps = &g_array_index(sm.people, PersonStatus, i);
        GtkWidget *row = w_vbox(4);
        gtk_widget_add_css_class(row, "fin-soft");
        GtkWidget *top = w_hbox(8);
        GtkWidget *n = w_label(ps->person->name, "heading");
        gtk_widget_set_hexpand(n, TRUE);
        gtk_label_set_xalign(GTK_LABEL(n), 0);
        w_add(top, n);
        if (!ps->is_payer) w_add(top, w_money(ps->owed, NULL));
        w_add(row, top);
        PersonState st = person_state(ps);
        g_autofree char *mp = app_money(ps->paid), *mr = app_money(person_remaining(ps));
        g_autofree char *line = st == PERSON_PARTIAL ? g_strdup_printf("%s · devolveu %s, faltam %s", person_state_label(st), mp, mr)
                                                     : g_strdup(person_state_label(st));
        w_add(row, w_label_wrap(line, st == PERSON_PENDING ? "caption fin-red" : "fin-muted caption"));
        if (st == PERSON_PENDING || st == PERSON_PARTIAL) {
            GtkWidget *btns = w_hbox(6);
            w_add(btns, w_pill("Registrar pagamento", act_pay, sh_act(d, x->id, ps->person->id), sh_act_free));
            w_add(btns, w_pill("Quitar", act_settle, sh_act(d, x->id, ps->person->id), sh_act_free));
            w_add(row, btns);
        }
        w_add(c, row);
    }
    if (x->payments->len) {
        w_add(c, w_label("Pagamentos", "heading"));
        for (guint i = 0; i < x->payments->len; i++) {
            SharedPayment *p = x->payments->pdata[i];
            const SharedPerson *who = shared_person(x, p->person_id);
            GtkWidget *row = w_hbox(8);
            g_autofree char *t = g_strdup_printf("%s · %s", who ? who->name : "?", day_br(p->date, dt));
            GtkWidget *l = w_label(t, NULL);
            gtk_widget_set_hexpand(l, TRUE);
            gtk_label_set_xalign(GTK_LABEL(l), 0);
            w_add(row, l);
            w_add(row, w_money(p->value, "fin-green"));
            GtkWidget *del = w_button(NULL, "delete", "flat", act_del_payment, sh_act(d, x->id, p->id), sh_act_free);
            gtk_widget_set_tooltip_text(del, "Excluir pagamento");
            w_add(row, del);
            w_add(c, row);
        }
    }
    shared_summary_clear(&sm);
    GtkWidget *acts = w_hbox(8);
    gtk_widget_set_halign(acts, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(acts, 8);
    w_add(acts, w_pill("Editar", act_edit, sh_act(d, x->id, NULL), sh_act_free));
    w_add(acts, w_button("Imagem", "download", "fin-pill", act_png, sh_act(d, x->id, NULL), sh_act_free));
    w_add(acts, w_button("PDF", "picture-as-pdf", "fin-pill", act_pdf, sh_act(d, x->id, NULL), sh_act_free));
    GtkWidget *del = w_button("Excluir", NULL, "destructive-action pill", act_delete, sh_act(d, x->id, NULL), sh_act_free);
    w_add(acts, del);
    w_add(c, acts);
    adw_dialog_present(d, GTK_WIDGET(APP->window));
}

/* ---- histórico: todas as despesas, com busca (nome, observação, participantes) e situação (Android 1.9) */

typedef struct { GtkWidget *search, *state, *list; AdwDialog *dlg; } ShHist;

static void hist_open(GtkButton *b, ShHist *h) {
    g_autofree char *id = g_strdup(g_object_get_data(G_OBJECT(b), "id"));
    adw_dialog_force_close(h->dlg);
    shared_sheet(id);
}

static gboolean hist_match(const SharedExpense *x, const char *q, int st) {
    if (st > 0) {
        SharedSummary sm;
        shared_summary(x, &sm);
        SharedState s = shared_state(&sm);
        shared_summary_clear(&sm);
        if ((int)s != st - 1) return FALSE;
    }
    if (!*q) return TRUE;
    GString *all = g_string_new(x->name);
    g_string_append_printf(all, " %s", x->note);
    for (guint i = 0; i < x->people->len; i++) g_string_append_printf(all, " %s", ((SharedPerson *)x->people->pdata[i])->name);
    g_autofree char *f = text_fold(all->str);
    g_string_free(all, TRUE);
    return strstr(f, q) != NULL;
}

static void hist_fill(ShHist *h) {
    w_clear(h->list);
    g_autofree char *q = text_fold(gtk_editable_get_text(GTK_EDITABLE(h->search)));
    int st = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(h->state));
    g_autoptr(GPtrArray) all = shared_sorted(APP->state);
    int shown = 0;
    for (guint i = 0; i < all->len; i++) {
        const SharedExpense *x = all->pdata[i];
        if (!hist_match(x, q, st)) continue;
        SharedSummary sm;
        shared_summary(x, &sm);
        SharedState s = shared_state(&sm);
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "fin-row");
        GtkWidget *row = w_hbox(10);
        GtkWidget *t = w_vbox(2);
        gtk_widget_set_hexpand(t, TRUE);
        GtkWidget *n = w_label(x->name, "heading");
        gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END);
        w_add(t, n);
        char dt[11];
        g_autofree char *sub = g_strdup_printf("%s · %u pessoas · %s", day_br(x->date, dt), x->people->len, shared_state_label(s));
        GtkWidget *sl = w_label(sub, "fin-muted caption");
        gtk_label_set_ellipsize(GTK_LABEL(sl), PANGO_ELLIPSIZE_END);
        w_add(t, sl);
        w_add(row, t);
        w_add(row, w_money(s == SHARED_SETTLED ? x->total : shared_pending(&sm), s == SHARED_SETTLED ? "fin-muted" : "fin-red heading"));
        shared_summary_clear(&sm);
        gtk_button_set_child(GTK_BUTTON(btn), row);
        g_object_set_data_full(G_OBJECT(btn), "id", g_strdup(x->id), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(hist_open), h);
        w_add(h->list, btn);
        shown++;
    }
    if (!shown) w_add(h->list, w_label_wrap("Nenhuma despesa com esses filtros.", "fin-muted"));
}

static void hist_changed(GObject *o, GParamSpec *ps, ShHist *h) { (void)o; (void)ps; hist_fill(h); }
static void hist_search(GtkSearchEntry *e, ShHist *h) { (void)e; hist_fill(h); }

void shared_history(void) {
    ShHist *h = g_new0(ShHist, 1);
    AdwDialog *d = adw_dialog_new();
    h->dlg = d;
    g_object_set_data_full(G_OBJECT(d), "hist", h, g_free);
    adw_dialog_set_title(d, "Despesas compartilhadas");
    adw_dialog_set_content_width(d, 560);
    adw_dialog_set_content_height(d, 640);
    GtkWidget *tv = adw_toolbar_view_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), adw_header_bar_new());
    GtkWidget *box = w_vbox(10);
    gtk_widget_set_margin_start(box, 18);
    gtk_widget_set_margin_end(box, 18);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 18);
    GtkWidget *bar = w_hbox(8);
    h->search = gtk_search_entry_new();
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(h->search), "Buscar por nome, pessoa ou observação");
    gtk_widget_set_hexpand(h->search, TRUE);
    static const char *const STATES[] = {"Todas", "Pendentes", "Parcialmente pagas", "Quitadas", NULL};
    h->state = gtk_drop_down_new_from_strings(STATES);
    w_add(bar, h->search);
    w_add(bar, h->state);
    w_add(box, bar);
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(sw, TRUE);
    h->list = w_vbox(4);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), h->list);
    w_add(box, sw);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), box);
    adw_dialog_set_child(d, tv);
    g_signal_connect(h->search, "search-changed", G_CALLBACK(hist_search), h);
    g_signal_connect(h->state, "notify::selected", G_CALLBACK(hist_changed), h);
    hist_fill(h);
    adw_dialog_present(d, GTK_WIDGET(APP->window));
    gtk_widget_grab_focus(h->search);
}
