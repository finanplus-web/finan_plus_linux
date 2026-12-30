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
#include "ground.h"
#include "theme.h"
#include "widgets.h"
#include "core/finance.h"
#include "core/goals.h"
#include <string.h>

/* ---------------------------------------------------------------- moldura comum */

typedef struct {
    AdwDialog *dialog;
    GtkWidget *content;
    GtkWidget *save, *cancel;
    GtkWidget *ground; /* o fundo muda de cor com o assunto (despesa ou receita) */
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
        else if (GTK_IS_CHECK_BUTTON(c)) g_string_append_printf(out, "k%d|", gtk_check_button_get_active(GTK_CHECK_BUTTON(c)));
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

static Frame *frame_new(const char *title, const char *subtitle, const char *save_label, Ground ground) {
    Frame *f = g_new0(Frame, 1);
    f->dialog = adw_dialog_new();
    adw_dialog_set_title(f->dialog, title);
    adw_dialog_set_content_width(f->dialog, 560);
    adw_dialog_set_follows_content_size(f->dialog, FALSE);
    GtkWidget *tv = adw_toolbar_view_new();
    GtkWidget *hb = adw_header_bar_new();
    adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(hb), FALSE);
    adw_header_bar_set_show_start_title_buttons(ADW_HEADER_BAR(hb), FALSE);
    GtkWidget *cancel = f->cancel = gtk_button_new_with_label("Cancelar");
    gtk_widget_add_css_class(cancel, "fin-white");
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
    if (subtitle && *subtitle) {
        GtkWidget *sub = w_label_wrap(subtitle, "fin-sub");
        gtk_label_set_xalign(GTK_LABEL(sub), 0.5f);
        gtk_label_set_justify(GTK_LABEL(sub), GTK_JUSTIFY_CENTER);
        w_add(f->content, sub);
    }
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), f->content);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), sw);
    f->ground = fin_ground_new(tv, GROUND_SHEET, ground);
    adw_dialog_set_child(f->dialog, f->ground);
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

/* revelador que não ocupa espaço nenhum enquanto está fechado */
static void rev_done(GObject *o, GParamSpec *p, gpointer u) {
    (void)p; (void)u;
    GtkRevealer *r = GTK_REVEALER(o);
    gtk_widget_set_visible(GTK_WIDGET(r), gtk_revealer_get_reveal_child(r) || gtk_revealer_get_child_revealed(r));
}
static GtkWidget *rev_new(void) {
    GtkWidget *r = gtk_revealer_new();
    gtk_widget_set_visible(r, FALSE);
    g_signal_connect(r, "notify::reveal-child", G_CALLBACK(rev_done), NULL);
    g_signal_connect(r, "notify::child-revealed", G_CALLBACK(rev_done), NULL);
    return r;
}

/* dois grupos lado a lado, da mesma largura (só um visível ocupa a linha toda) */
static GtkWidget *side_by_side(GtkWidget *content) {
    GtkWidget *b = w_box(APP->layout == LAYOUT_NARROW ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 10);
    if (APP->layout != LAYOUT_NARROW) gtk_box_set_homogeneous(GTK_BOX(b), TRUE);
    w_add(content, b);
    return b;
}

/* o campo de valor cresce com o texto, para "R$ 86,40" ficar centralizado */
static void money_width(GtkEditable *e, gpointer u) {
    (void)u;
    int n = (int)g_utf8_strlen(gtk_editable_get_text(e), -1);
    gtk_editable_set_width_chars(e, CLAMP(n, 4, 14));
    gtk_widget_remove_css_class(GTK_WIDGET(e), "error");
}

/* O valor gigante do formulário: rótulo em cima e "R$" ao lado do campo. Devolve o campo; o rótulo sai em [label]. */
static GtkWidget *money_field(GtkWidget *content, const char *label, const char *text, GtkWidget **label_out) {
    GtkWidget *b = w_vbox(0);
    gtk_widget_set_halign(b, GTK_ALIGN_CENTER);
    GtkWidget *l = w_label(label, "fin-sub");
    gtk_label_set_xalign(GTK_LABEL(l), 0.5f);
    w_add(b, l);
    GtkWidget *line = w_hbox(8);
    gtk_widget_add_css_class(line, "fin-value-line");
    gtk_widget_set_halign(line, GTK_ALIGN_CENTER);
    GtkWidget *p = w_label("R$", "fin-value-prefix");
    gtk_widget_set_valign(p, GTK_ALIGN_CENTER);
    w_add(line, p);
    GtkWidget *e = gtk_entry_new();
    gtk_widget_add_css_class(e, "fin-value-entry");
    gtk_entry_set_max_length(GTK_ENTRY(e), 20);
    gtk_entry_set_placeholder_text(GTK_ENTRY(e), "0,00");
    gtk_entry_set_input_purpose(GTK_ENTRY(e), GTK_INPUT_PURPOSE_NUMBER);
    gtk_entry_set_activates_default(GTK_ENTRY(e), TRUE);
    gtk_editable_set_text(GTK_EDITABLE(e), text ? text : "");
    money_width(GTK_EDITABLE(e), NULL);
    g_signal_connect(e, "changed", G_CALLBACK(money_width), NULL);
    gtk_accessible_update_relation(GTK_ACCESSIBLE(e), GTK_ACCESSIBLE_RELATION_LABELLED_BY, l, NULL, -1);
    w_add(line, e);
    w_add(b, line);
    w_add(content, b);
    if (label_out) *label_out = l;
    return e;
}

static void gadd(GtkWidget *g, GtkWidget *row) { adw_preferences_group_add(ADW_PREFERENCES_GROUP(g), row); }

static GtkWidget *delete_button(Frame *f, const char *label) {
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_widget_add_css_class(b, "destructive-action");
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
    GtkWidget *value_label;
    GtkWidget *quick[5], *quick_names[5], *quick_all, *cat_rev; /* categorias mais usadas, com o ícone; "Todas" abre a lista */
    GtkWidget *hint, *hint_title, *hint_src, *hint_why_box;
    GtkWidget *bill; /* atalho "Ler fatura ou boleto" (só despesa nova) */
    GtkWidget *more_btn, *more; /* "Mais opções": fatura, estorno, anotação e parcelas */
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

/* situação: ligado = já paga/recebida (os textos seguem o tipo do lançamento) */
static void on_paid_changed(GObject *o, GParamSpec *p, TxEd *e);
static void tx_set_paid(TxEd *e, gboolean paid) {
    g_signal_handlers_block_by_func(e->paid, on_paid_changed, e);
    adw_switch_row_set_active(ADW_SWITCH_ROW(e->paid), paid);
    g_signal_handlers_unblock_by_func(e->paid, on_paid_changed, e);
    gboolean inc = e->kind == KIND_INCOME;
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->paid), inc ? "Já recebida" : "Já paga");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->paid), paid ? "O valor será considerado no saldo realizado da conta."
                                                         : inc ? "A receber: fica pendente até ser recebida." : "A pagar: fica pendente até ser paga.");
}

/* título do campo de valor com o valor como o app entendeu ("1.500" = R$ 1.500,00; "1.50" = R$ 1,50) */
static void tx_value_title(TxEd *e) {
    const char *base = e->kind == KIND_INCOME ? "Valor da receita" : "Valor da despesa";
    const char *txt = gtk_editable_get_text(GTK_EDITABLE(e->value));
    Cents c = 0;
    char b[32];
    /* "1500" ou "59,9": mostra como ficou lido; já no formato certo, o próprio campo basta */
    if (txt && *txt && money_parse(txt, &c) && c > 0 && !g_str_has_suffix(money_format(c, b), txt)) {
        g_autofree char *t = g_strdup_printf("%s · %s", base, money_format(c, b));
        gtk_label_set_text(GTK_LABEL(e->value_label), t);
    } else gtk_label_set_text(GTK_LABEL(e->value_label), base);
}

static void on_value_changed(GtkEditable *ed, TxEd *e) {
    (void)ed;
    tx_value_title(e);
}

static void tx_update_titles(TxEd *e) {
    const char *title = e->payment ? "Pagamento de fatura"
                        : e->kind == KIND_INCOME ? (e->is_new ? "Nova receita" : "Editar receita") : (e->is_new ? "Nova despesa" : "Editar despesa");
    adw_dialog_set_title(e->f->dialog, title);
    gtk_button_set_label(GTK_BUTTON(e->f->save), e->payment ? "Registrar" : "Salvar");
    fin_ground_set(e->f->ground, e->payment ? GROUND_CARD : e->kind == KIND_INCOME ? GROUND_GREEN : GROUND_RED);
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
    gtk_widget_set_visible(gtk_widget_get_ancestor(e->method, ADW_TYPE_PREFERENCES_GROUP), can_card);
    gtk_widget_set_visible(e->card, card);
    gtk_widget_set_visible(e->account, !card);
    /* estorno: só despesa no cartão, sem parcelas */
    if (e->refund) gtk_widget_set_visible(e->refund, card && (!e->reps || adw_spin_row_get_value(ADW_SPIN_ROW(e->reps)) <= 1));
    if (e->paid) {
        /* compra no cartão não tem situação: quem é paga é a fatura */
        gtk_widget_set_visible(e->paid, !card);
        GtkWidget *grp = gtk_widget_get_ancestor(e->paid, ADW_TYPE_PREFERENCES_GROUP);
        gtk_widget_set_visible(grp, !card || (e->recurring && gtk_widget_get_visible(e->recurring)));
        tx_set_paid(e, row_switch_get(e->paid));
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

/* ---- categorias mais usadas, em bolinhas */

typedef struct { const char *name; int uses; int order; } CatUse;
static gint cmp_cat_use(gconstpointer a, gconstpointer b) {
    const CatUse *x = a, *y = b;
    return x->uses != y->uses ? y->uses - x->uses : x->order - y->order;
}

static void quick_mark(TxEd *e) {
    const char *cur = combo_name(e->cat);
    for (int i = 0; i < 5; i++) {
        const char *n = g_object_get_data(G_OBJECT(e->quick[i]), "name");
        gboolean on = n && strcmp(n, cur) == 0;
        if (on) gtk_widget_add_css_class(e->quick[i], "on");
        else gtk_widget_remove_css_class(e->quick[i], "on");
        gtk_accessible_update_state(GTK_ACCESSIBLE(e->quick[i]), GTK_ACCESSIBLE_STATE_CHECKED, on ? GTK_ACCESSIBLE_TRISTATE_TRUE : GTK_ACCESSIBLE_TRISTATE_FALSE, -1);
    }
}

static GtkWidget *quick_face(GtkWidget *glyph, const char *name) {
    GtkWidget *b = w_vbox(6);
    gtk_widget_set_halign(glyph, GTK_ALIGN_CENTER);
    w_add(b, glyph);
    GtkWidget *l = w_label(name, "caption");
    gtk_label_set_xalign(GTK_LABEL(l), 0.5f);
    w_add(b, l);
    return b;
}

/* as cinco do tipo mais usadas nos últimos 120 dias; a escolhida entra no lugar da última, se não estiver entre elas */
static void quick_fill(TxEd *e) {
    if (!e->quick[0]) return;
    const char *cur = combo_name(e->cat);
    for (int i = 0; i < 5; i++) if (g_strcmp0(g_object_get_data(G_OBJECT(e->quick[i]), "name"), cur) == 0) { quick_mark(e); return; }
    const GPtrArray *cats = APP->state->cats[e->kind];
    g_autoptr(GArray) use = g_array_new(FALSE, TRUE, sizeof(CatUse));
    for (guint i = 0; i < cats->len; i++) {
        CatUse u = {cats->pdata[i], 0, (int)i};
        for (guint j = 0; j < APP->state->txs->len; j++) {
            const Tx *t = APP->state->txs->pdata[j];
            if (t->kind == e->kind && t->date >= APP->today - 120 && t->date <= APP->today && strcmp(t->category, u.name) == 0) u.uses++;
        }
        g_array_append_val(use, u);
    }
    g_array_sort(use, cmp_cat_use);
    gboolean in = FALSE;
    for (guint i = 0; i < MIN(use->len, 5u); i++) if (strcmp(g_array_index(use, CatUse, i).name, cur) == 0) in = TRUE;
    for (guint i = 0; i < 5; i++) {
        const char *n = i < use->len ? g_array_index(use, CatUse, i).name : NULL;
        if (!in && *cur && i == MIN(use->len, 5u) - 1) n = cur;
        gtk_widget_set_visible(e->quick[i], n != NULL);
        g_object_set_data_full(G_OBJECT(e->quick[i]), "name", g_strdup(n), g_free);
        if (n) gtk_button_set_child(GTK_BUTTON(e->quick[i]), quick_face(w_category_glyph(n), n));
    }
    quick_mark(e);
}

static void quick_pick(GtkButton *b, TxEd *e) {
    g_autofree char *n = g_strdup(g_object_get_data(G_OBJECT(b), "name"));
    if (!n) return;
    g_autoptr(GPtrArray) names = cats_with(e->kind, n);
    combo_set_items(e->cat, names, n);
}

static void quick_all(GtkButton *b, TxEd *e) {
    gboolean open = !gtk_revealer_get_reveal_child(GTK_REVEALER(e->cat_rev));
    gtk_revealer_set_reveal_child(GTK_REVEALER(e->cat_rev), open);
    gtk_accessible_update_state(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_STATE_EXPANDED, open, -1);
    if (open) gtk_widget_grab_focus(e->cat);
}

static void on_cat_changed(GObject *o, GParamSpec *p, TxEd *e) { (void)o; (void)p; quick_fill(e); tx_hint_update(e); }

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
        .paid = e->paid ? row_switch_get(e->paid) : TRUE,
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
    g_autofree char *ic = icon_name("tune");
    adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(c), ic);
    gtk_button_set_child(GTK_BUTTON(e->more_btn), c);
    gtk_accessible_update_state(GTK_ACCESSIBLE(e->more_btn), GTK_ACCESSIBLE_STATE_EXPANDED, open, -1);
}

static void on_more(GtkButton *b, TxEd *e) { (void)b; tx_set_more(e, !gtk_revealer_get_reveal_child(GTK_REVEALER(e->more))); }

static void on_paid_changed(GObject *o, GParamSpec *p, TxEd *e) {
    (void)o; (void)p;
    e->paid_touched = TRUE;
    tx_set_paid(e, row_switch_get(e->paid));
}

/* lançamento novo: trocar a data acompanha a situação (hoje = realizado) até a pessoa escolher por conta própria */
static void on_date_changed(GtkEditable *ed, TxEd *e) {
    (void)ed;
    gtk_widget_remove_css_class(e->date, "error");
    tx_inv_refresh(e);
    Day d;
    if (!e->is_new || e->paid_touched || !e->paid || !row_date_get(e->date, &d) || d == DAY_NONE) return;
    tx_set_paid(e, ops_default_paid(d, APP->today));
}

static void anticipate_open(gpointer p);
static Cents typed_money(GtkWidget *row);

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
    if (tx && tx_is_goal(tx)) { goal_move_sheet(tx->id); return; }
    TxEd *e = g_new0(TxEd, 1);
    e->id = tx ? g_strdup(tx->id) : NULL;
    e->payment = tx && tx_is_payment(tx);
    e->kind = tx ? tx->kind : kind;
    e->is_new = tx == NULL;
    e->allow_card = feature_visible(s, FEATURE_CARDS) || (tx && tx_is_card(tx));
    Frame *f = frame_new(tx ? "Editar lançamento" : "Novo lançamento", e->payment ? "Este pagamento abate o valor da fatura e da conta, sem registrar uma nova despesa." : NULL,
                         "Salvar", e->payment ? GROUND_CARD : e->kind == KIND_INCOME ? GROUND_GREEN : GROUND_RED);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)tx_ed_free);

    if (!e->payment) {
        GtkWidget *seg = w_hbox(2);
        gtk_widget_add_css_class(seg, "fin-segment");
        gtk_widget_set_halign(seg, GTK_ALIGN_CENTER);
        gtk_accessible_update_property(GTK_ACCESSIBLE(seg), GTK_ACCESSIBLE_PROPERTY_LABEL, "Tipo do lançamento", -1);
        e->seg_exp = gtk_toggle_button_new_with_label("Despesa");
        e->seg_inc = gtk_toggle_button_new_with_label("Receita");
        gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(e->seg_inc), GTK_TOGGLE_BUTTON(e->seg_exp));
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(e->kind == KIND_INCOME ? e->seg_inc : e->seg_exp), TRUE);
        g_signal_connect(e->seg_exp, "toggled", G_CALLBACK(on_seg), e);
        g_signal_connect(e->seg_inc, "toggled", G_CALLBACK(on_seg), e);
        w_add(seg, e->seg_exp);
        w_add(seg, e->seg_inc);
        w_add(f->content, seg);
    }

    /* valor gigante */
    char vb[32];
    /* estorno é gravado negativo, mas digitado positivo */
    e->value = money_field(f->content, "Valor", tx ? money_input(tx_is_refund(tx) ? -tx->value : tx->value, vb) : "", &e->value_label);
    gtk_widget_set_tooltip_text(e->value, "Ex.: 59,90 ou 1.500,00");

    /* categoria: as mais usadas em bolinhas; "Todas" abre a lista com busca e "Nova categoria" */
    GtkWidget *cc = w_card(NULL);
    w_add(cc, w_card_head("Categoria", NULL));
    if (!e->payment) {
        GtkWidget *q = w_hbox(4);
        gtk_box_set_homogeneous(GTK_BOX(q), TRUE);
        for (int i = 0; i < 5; i++) {
            e->quick[i] = g_object_new(GTK_TYPE_BUTTON, "accessible-role", GTK_ACCESSIBLE_ROLE_RADIO, NULL);
            gtk_widget_add_css_class(e->quick[i], "fin-cat-pick");
            g_signal_connect(e->quick[i], "clicked", G_CALLBACK(quick_pick), e);
            w_add(q, e->quick[i]);
        }
        e->quick_all = gtk_button_new();
        gtk_widget_add_css_class(e->quick_all, "fin-cat-pick");
        gtk_button_set_child(GTK_BUTTON(e->quick_all), quick_face(w_icon_tile("more-horiz", "gray", FALSE), "Todas"));
        gtk_widget_set_tooltip_text(e->quick_all, "Ver todas as categorias ou criar uma");
        g_signal_connect(e->quick_all, "clicked", G_CALLBACK(quick_all), e);
        w_add(q, e->quick_all);
        w_add(cc, q);
    }
    w_add(f->content, cc);

    /* sugestão de categoria do assistente */
    if (!e->payment) {
        e->hint = rev_new();
        GtkWidget *hb = w_vbox(2);
        gtk_widget_add_css_class(hb, "fin-hint");
        GtkWidget *top = w_hbox(8);
        w_add(top, w_icon("auto-awesome", 16));
        GtkWidget *tt = w_vbox(0);
        gtk_widget_set_hexpand(tt, TRUE);
        e->hint_title = w_label("", "fin-strong");
        e->hint_src = w_label("", "fin-muted caption");
        w_add(tt, e->hint_title);
        w_add(tt, e->hint_src);
        w_add(top, tt);
        GtkWidget *use = gtk_button_new_with_label("Usar");
        gtk_widget_add_css_class(use, "fin-ink");
        gtk_widget_set_valign(use, GTK_ALIGN_CENTER);
        g_signal_connect(use, "clicked", G_CALLBACK(use_hint), e);
        w_add(top, use);
        w_add(hb, top);
        e->hint_why_box = w_vbox(0);
        w_add(hb, e->hint_why_box);
        gtk_revealer_set_child(GTK_REVEALER(e->hint), hb);
        w_add(cc, e->hint);
    }

    /* categoria, data e descrição (opcional) */
    GtkWidget *gm = adw_preferences_group_new();
    if (e->payment) w_add(cc, gm);
    else {
        e->cat_rev = rev_new();
        gtk_revealer_set_child(GTK_REVEALER(e->cat_rev), gm);
        w_add(cc, e->cat_rev);
    }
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
        quick_fill(e);
    }
    GtkWidget *pair = side_by_side(f->content);
    e->date = row_date("Data", tx ? tx->date : on, FALSE);
    gadd(group(pair, NULL), e->date);
    e->desc = row_entry("Descrição (opcional)", tx ? tx->desc : "", 200);
    gtk_widget_set_tooltip_text(e->desc, "Ex.: Mercado. Em branco, o lançamento usa o nome da categoria.");
    gadd(group(pair, NULL), e->desc);

    /* de onde sai (ou para onde vai) o dinheiro */
    pair = side_by_side(f->content);
    const char *methods[2] = {"Conta / dinheiro", "Cartão de crédito"};
    e->method = row_combo("Forma de pagamento", methods, 2, tx && tx_is_card(tx) ? 1 : 0);
    gadd(group(pair, NULL), e->method);
    GtkWidget *ga = group(pair, NULL);
    g_autoptr(GPtrArray) cn = card_names();
    e->card = row_combo("Cartão", (const char *const *)cn->pdata, (int)cn->len, tx && tx_is_card(tx) ? index_of_card(tx->card_id) : 0);
    gadd(ga, e->card);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Conta", (const char *const *)an->pdata, (int)an->len, tx ? index_of_account(tx->account_id) : 0);
    gadd(ga, e->account);
    if (!e->payment) {
        /* novo: só vem como realizado se a data for hoje (Android 1.6.0) */
        GtkWidget *gs = group(f->content, NULL);
        gboolean paid0 = tx ? tx->paid : ops_default_paid(on, APP->today);
        e->paid = row_switch("Já paga", "", paid0);
        gadd(gs, e->paid);
        g_signal_connect(e->paid, "notify::active", G_CALLBACK(on_paid_changed), e);
        if (!tx) {
            e->recurring = row_switch("Repetir mensalmente", "Cria uma recorrência a partir desta data", FALSE);
            gadd(gs, e->recurring);
            gtk_widget_set_visible(e->recurring, feature_visible(s, FEATURE_RECURRING));
        }
    }

    /* "Mais opções": fatura, estorno, anotação e parcelas (aberto ao editar) */
    GtkWidget *pills = w_hbox(8);
    gtk_widget_set_halign(pills, GTK_ALIGN_CENTER);
    e->more_btn = gtk_button_new();
    gtk_widget_add_css_class(e->more_btn, "fin-white");
    w_add(pills, e->more_btn);
    if (tx && tx_is_card(tx)) {
        g_autoptr(GPtrArray) fut = ops_future_parcels(s, tx->id, APP->today);
        if (fut->len) w_add(pills, w_button("Antecipar parcelas", "credit-card", "fin-white", anticipate_open, e, NULL));
    }
    if (!tx && !e->payment) {
        /* atalho: preencher a partir de uma fatura em PDF, linha digitável do boleto ou Pix copia e cola (FATURAS.md) */
        e->bill = w_button("Ler fatura ou boleto", "receipt-long", "fin-white", tx_open_bill, e, NULL);
        w_add(pills, e->bill);
    }
    w_add(f->content, pills);
    e->more = rev_new();
    GtkWidget *mb = w_vbox(14);
    gtk_revealer_set_child(GTK_REVEALER(e->more), mb);
    w_add(f->content, e->more);

    GtkWidget *gd = group(mb, NULL);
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
    if (!tx) {
        GtkWidget *g3 = group(mb, "Parcelamento");
        e->reps = adw_spin_row_new_with_range(1, 60, 1);
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->reps), "Número de parcelas");
        adw_action_row_set_subtitle(ADW_ACTION_ROW(e->reps), "1 = à vista");
        gadd(g3, e->reps);
        const char *modes[2] = {"O total da compra (divide entre as parcelas)", "O valor de cada parcela"};
        e->mode = row_combo("O valor informado é", modes, 2, 0);
        gadd(g3, e->mode);
        g_signal_connect(e->reps, "notify::value", G_CALLBACK(on_tx_changed), e);
    }
    tx_set_more(e, tx != NULL && !e->payment);
    if (e->payment) gtk_widget_set_visible(pills, FALSE);
    g_signal_connect(e->more_btn, "clicked", G_CALLBACK(on_more), e);
    g_signal_connect(e->date, "changed", G_CALLBACK(on_date_changed), e);
    g_signal_connect(e->method, "notify::selected", G_CALLBACK(on_tx_changed), e);
    g_signal_connect(e->card, "notify::selected", G_CALLBACK(on_tx_changed), e);
    g_signal_connect(e->desc, "changed", G_CALLBACK(on_desc), e);
    g_signal_connect(e->cat, "notify::selected", G_CALLBACK(on_cat_changed), e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(tx_save), e);
    g_signal_connect(e->desc, "entry-activated", G_CALLBACK(tx_save), e);
    g_signal_connect(e->value, "activate", G_CALLBACK(tx_save), e);
    g_signal_connect(e->value, "changed", G_CALLBACK(on_value_changed), e);
    if (tx) g_signal_connect(delete_button(f, "Excluir lançamento"), "clicked", G_CALLBACK(tx_delete), e);
    tx_update_visibility(e);
    tx_hint_update(e);
    frame_present(f, tx ? NULL : e->value);
}

/* ================================================================ antecipar parcelas (ANTECIPAR.md) */

typedef struct {
    Frame *f, *from; /* from = o formulário da compra, que fecha junto */
    char *id, *card;
    GtkWidget *big, *count, *discount, *now, *account;
} AntEd;
static void ant_ed_free(AntEd *e) { g_free(e->id); g_free(e->card); g_free(e); }

static void ant_update(AntEd *e) {
    const AppState *s = APP->state;
    g_autoptr(GPtrArray) fut = ops_future_parcels(s, e->id, APP->today);
    const Card *c = app_card(s, e->card);
    if (!fut->len || !c) return;
    int n = CLAMP((int)adw_spin_row_get_value(ADW_SPIN_ROW(e->count)), 1, (int)fut->len);
    Cents sum = 0, off = typed_money(e->discount);
    for (guint i = fut->len - n; i < fut->len; i++) sum += ((Tx *)fut->pdata[i])->value;
    if (off < 0 || off >= sum) off = 0;
    gboolean now = row_switch_get(e->now);
    g_autofree char *inv = br_month_year(invoice_ym(c, APP->today));
    g_autofree char *label = now ? g_strdup("Sai da conta hoje") : g_strdup_printf("Na fatura de %s", inv);
    g_autofree char *v = app_money(sum - off), *ms = app_money(sum), *mo = app_money(off);
    g_autofree char *sub = off > 0 ? g_strdup_printf("%s − %s de desconto", ms, mo) : NULL;
    w_clear(e->big);
    w_add(e->big, w_giant(label, v, sub, 56, TRUE));
    const Tx *a = fut->pdata[fut->len - n], *z = fut->pdata[fut->len - 1];
    g_autofree char *which = a->parcel_n <= 0 ? g_strdup_printf("%d de %u", n, fut->len)
        : n == 1 ? g_strdup_printf("Parcela %d de %d · %s", z->parcel_n, z->parcel_total, ms)
                 : g_strdup_printf("Parcelas %d a %d de %d · %s", a->parcel_n, z->parcel_n, z->parcel_total, ms);
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->count), which);
    g_autofree char *ns = now ? g_strdup("Sai da conta hoje e o limite do cartão volta.")
                              : g_strdup_printf("Fica na fatura de %s e sai da conta quando você pagar a fatura.", inv);
    adw_action_row_set_subtitle(ADW_ACTION_ROW(e->now), ns);
    gtk_widget_set_visible(e->account, now && s->accounts->len > 1);
}

static void ant_changed(GtkWidget *w, AntEd *e) { (void)w; ant_update(e); }
static void ant_notify(GObject *o, GParamSpec *p, AntEd *e) { (void)o; (void)p; ant_update(e); }

static void ant_save(GtkButton *b, AntEd *e) {
    (void)b;
    if (e->f->closing) return;
    gboolean now = row_switch_get(e->now);
    int n = (int)adw_spin_row_get_value(ADW_SPIN_ROW(e->count));
    OpErr err;
    gboolean ok = ops_anticipate_parcels(APP->state, e->id, n, row_text(e->discount), APP->today, now, account_at(row_combo_get(e->account)), &err);
    if (!ok) { dlg_notice(err.title, err.msg); return; }
    prefs_set_anticipate_pay_now(APP->prefs, e->card, now);
    prefs_save(APP->prefs, NULL);
    frame_close(e->from);
    apply(e->f, TRUE, NULL, n == 1 ? "Parcela antecipada" : "Parcelas antecipadas");
}

/* aberto pelo formulário de uma compra parcelada no cartão */
static void anticipate_open(gpointer p) {
    TxEd *t = p;
    g_autofree char *cur = frame_snapshot(t->f);
    if (strcmp(cur, t->f->initial)) {
        dlg_notice("Salve as mudanças antes", "Este lançamento tem mudanças que ainda não foram salvas. Salve ou descarte e abra de novo para antecipar as parcelas.");
        return;
    }
    const AppState *s = APP->state;
    const Tx *tx = app_tx(s, t->id);
    g_autoptr(GPtrArray) fut = ops_future_parcels(s, t->id, APP->today);
    const Card *c = tx ? app_card(s, tx->card_id) : NULL;
    if (!fut->len || !c) return;
    AntEd *e = g_new0(AntEd, 1);
    e->from = t->f;
    e->id = g_strdup(tx->id);
    e->card = g_strdup(c->id);
    g_autofree char *name = text_clean_parcel(tx->desc);
    g_autofree char *sub = g_strdup_printf("%s · %s. Como no app do banco: as últimas parcelas vão para a fatura aberta e o desconto entra junto.", name, c->name);
    Frame *f = e->f = frame_new("Antecipar parcelas", sub, "Antecipar", GROUND_CARD);
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)ant_ed_free);
    e->big = w_vbox(0);
    w_add(f->content, e->big);
    GtkWidget *g = group(f->content, NULL);
    e->count = adw_spin_row_new_with_range(1, fut->len, 1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->count), "Parcelas a antecipar");
    adw_spin_row_set_value(ADW_SPIN_ROW(e->count), fut->len);
    gadd(g, e->count);
    e->discount = row_entry("Desconto recebido (R$)", "", 20);
    gadd(g, e->discount);
    w_add(f->content, w_label_wrap("O app do banco mostra o desconto ao antecipar. Ele entra como estorno no cartão, na mesma categoria. Deixe em branco se não teve desconto.",
                                   "fin-sub caption"));
    g = group(f->content, NULL);
    /* lembra a última escolha neste cartão: em alguns bancos sai da conta na hora; na maioria vai para a fatura */
    e->now = row_switch("Pagar agora com o saldo da conta", "", prefs_anticipate_pay_now(APP->prefs, c->id));
    gadd(g, e->now);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Pago com a conta", (const char *const *)an->pdata, (int)an->len, index_of_account(tx->account_id));
    gadd(g, e->account);
    ant_update(e);
    g_signal_connect(e->count, "notify::value", G_CALLBACK(ant_notify), e);
    g_signal_connect(e->now, "notify::active", G_CALLBACK(ant_notify), e);
    g_signal_connect(e->discount, "changed", G_CALLBACK(ant_changed), e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(ant_save), e);
    frame_present(f, e->discount);
}

/* ================================================================ meta */

typedef struct {
    Frame *f;
    char *id;
    GtkWidget *name, *target, *move, *deadline, *monthly, *account;
    GtkWidget *inside, *outside; /* onde você guarda */
    GtkWidget *from;             /* só ao editar: o valor de "Guardar ou retirar agora" passa pela conta */
    GtkWidget *move_note, *end_box, *end_value, *end_note;
} GoalEd;
static void goal_ed_free(GoalEd *e) { g_free(e->id); g_free(e); }

static Cents typed_money(GtkWidget *row) {
    Cents v;
    return row && money_parse(row_text(row), &v) ? v : 0;
}

static gboolean goal_ed_outside(GoalEd *e) { return gtk_check_button_get_active(GTK_CHECK_BUTTON(e->outside)); }

static const Account *goal_ed_account(GoalEd *e) {
    const Account *a = app_account(APP->state, account_at(row_combo_get(e->account)));
    return a ? a : APP->state->accounts->pdata[0];
}

/* textos que dependem do que foi digitado: para onde vai o valor e quando a meta termina */
static void goal_ed_update(GoalEd *e) {
    const AppState *s = APP->state;
    const Goal *g = e->id ? app_goal(s, e->id) : NULL;
    gboolean out = goal_ed_outside(e);
    Cents mv = typed_money(e->move), target = typed_money(e->target), monthly = typed_money(e->monthly);
    gtk_widget_set_visible(e->account, s->accounts->len > 1 && (!out || (e->from && mv != 0 && row_switch_get(e->from))));
    if (e->from) {
        gboolean from = row_switch_get(e->from);
        gtk_widget_set_visible(e->from, mv != 0);
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(e->from), mv < 0 ? "Devolver para a conta" : "Tirar da conta");
        adw_action_row_set_subtitle(ADW_ACTION_ROW(e->from), !from ? "Só o valor guardado na meta muda; o saldo da conta continua igual."
                                    : mv < 0 ? "O valor volta para o saldo da conta." : "O valor sai do saldo da conta, mas não conta como despesa.");
    }
    if (e->move_note) {
        g_autofree char *t = out ? g_strdup("A meta já começa com esse valor.")
                                 : g_strdup_printf("Esse valor sai de %s ao criar a meta.", goal_ed_account(e)->name);
        gtk_label_set_text(GTK_LABEL(e->move_note), t);
        gtk_widget_set_visible(e->move_note, mv > 0);
    }
    Cents begin = g ? g->saved : MAX(0, mv);
    Day dl;
    if (!row_date_get(e->deadline, &dl)) dl = DAY_NONE;
    GoalPlan p = {.eta = YM_NONE};
    if (target > begin && monthly > 0) {
        Goal *draft = g ? goal_copy(g) : goal_new("", "", target, begin, dl, monthly);
        draft->target = target;
        draft->monthly = monthly;
        draft->deadline = dl;
        /* numa meta nova, o valor inicial já conta como guardado neste mês */
        p = g ? goal_plan_in(s, draft, APP->today) : goal_plan_now(draft, APP->today, MIN(MAX(0, monthly - begin), target - begin));
        goal_free(draft);
    }
    gtk_widget_set_visible(e->end_box, p.eta != YM_NONE);
    if (p.eta != YM_NONE) {
        g_autofree char *when = br_month_year(p.eta), *mm = money_fmt(monthly);
        g_autofree char *note = out ? g_strdup_printf("%sMarcar o mês não mexe no saldo.", p.late ? "Passa do prazo. " : "")
                                    : g_strdup_printf("%sCada mês marcado tira %s do saldo.", p.late ? "Passa do prazo. " : "", mm);
        gtk_label_set_text(GTK_LABEL(e->end_value), when);
        gtk_label_set_text(GTK_LABEL(e->end_note), note);
    }
}

static void goal_ed_changed(GtkWidget *w, GoalEd *e) { (void)w; goal_ed_update(e); }
static void goal_ed_notify(GObject *o, GParamSpec *p, GoalEd *e) { (void)o; (void)p; goal_ed_update(e); }
static void goal_ed_place(GtkCheckButton *b, GoalEd *e) {
    (void)b;
    /* como no Android: guardar por fora desliga "Tirar da conta", e voltar para a conta liga */
    if (e->from) adw_switch_row_set_active(ADW_SWITCH_ROW(e->from), !goal_ed_outside(e));
    goal_ed_update(e);
}

static void goal_commit(gpointer p) {
    GoalEd *e = p;
    Day dl;
    if (!row_date_get(e->deadline, &dl)) return;
    gboolean out = goal_ed_outside(e), from = e->from ? row_switch_get(e->from) : !out;
    OpErr err;
    gboolean ok = ops_save_goal_full(APP->state, e->id, row_text(e->name), row_text(e->target), row_text(e->move), dl, row_text(e->monthly),
                                     from, goal_ed_account(e)->id, APP->today, out, &err);
    gboolean fresh = e->id == NULL;
    if (!apply(e->f, ok, &err, fresh ? "Meta criada" : "Meta atualizada")) return;
    /* meta nova: abre a janela dela, com os meses para marcar */
    if (fresh) goal_sheet(((Goal *)APP->state->goals->pdata[APP->state->goals->len - 1])->id);
}

static void goal_save(GtkButton *b, GoalEd *e) {
    (void)b;
    if (e->f->closing) return;
    Day dl;
    if (!row_date_get(e->deadline, &dl)) { dlg_notice("Revise os dados", "Prazo inválido. Use DD/MM/AAAA ou deixe em branco."); return; }
    Cents first = !e->id && !goal_ed_outside(e) ? typed_money(e->move) : 0;
    if (first <= 0) { goal_commit(e); return; }
    /* o valor inicial sai da conta na hora: confirma, e avisa quando ele não cabe */
    const Account *a = goal_ed_account(e);
    Cents balance = account_balance(APP->state, a), spare = goal_spare(APP->state, a->id, APP->today);
    g_autofree char *mv = app_money(first), *title = g_strdup_printf("Guardar %s agora?", mv);
    g_autofree char *miss = app_money(first > balance ? first - balance : first - spare);
    g_autofree char *warn = first > balance ? g_strdup_printf(" A conta ficaria negativa em %s.", miss)
                            : first > spare ? g_strdup_printf(" Vão faltar %s para as contas que ainda vencem neste mês.", miss) : g_strdup("");
    g_autofree char *msg = g_strdup_printf("O valor sai de %s e vai para a meta.%s", a->name, warn);
    dlg_confirm(title, msg, "Guardar e criar", first > balance, goal_commit, e, NULL);
}

static void goal_del(gpointer p) { DelCtx *d = p; ops_delete_goal(APP->state, d->id, APP->today); app_commit(); frame_close(d->f); app_toast("Meta excluída"); }

static void goal_delete(GtkButton *b, GoalEd *e) {
    (void)b;
    Goal *g = app_goal(APP->state, e->id);
    if (!g) return;
    Cents back = ops_goal_from_accounts(APP->state, e->id);
    g_autofree char *mb = app_money(back);
    g_autofree char *msg = back > 0 ? g_strdup_printf("Excluir a meta “%s”? %s que saíram das contas para ela voltam para a conta.", g->name, mb)
                                    : g_strdup_printf("Excluir a meta “%s”?", g->name);
    DelCtx *d = g_new0(DelCtx, 1);
    d->id = g_strdup(e->id);
    d->f = e->f;
    dlg_confirm("Excluir meta", msg, "Excluir", TRUE, goal_del, d, del_ctx_free);
}

void editor_goal(const char *id) { editor_goal_pre(id, NULL, 0, 0, 0); }

void editor_goal_pre(const char *id, const char *pre_name, Cents pre_target, Cents pre_monthly, Cents pre_start) {
    Goal *g = id ? app_goal(APP->state, id) : NULL;
    GoalEd *e = g_new0(GoalEd, 1);
    e->id = g ? g_strdup(g->id) : NULL;
    Frame *f = frame_new(g ? "Editar meta" : "Nova meta", g ? NULL : "Dê um nome e um valor ao seu objetivo.", "Salvar", GROUND_GOAL);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)goal_ed_free);
    if (g) {
        g_autofree char *saved = app_money(g->saved), *target = app_money(g->target);
        double fr = g->target > 0 ? MIN(1.0, (double)g->saved / g->target) : 0;
        g_autofree char *of = app_hidden() ? g_strdup_printf("de %s", target) : g_strdup_printf("de %s · %d%%", target, (int)(fr * 100 + 0.5));
        w_add(f->content, w_giant("Guardado até agora", saved, of, 56, TRUE));
        w_add(f->content, w_level(fr, "warn"));
    }
    GtkWidget *gr = group(f->content, NULL);
    char b1[32], b2[32];
    e->name = row_entry("Nome", g ? g->name : pre_name ? pre_name : "", 60);
    e->target = row_entry("Valor da meta (R$)", g ? money_input(g->target, b1) : pre_target > 0 ? money_input(pre_target, b1) : "", 20);
    gadd(gr, e->name);
    gadd(gr, e->target);
    e->monthly = row_entry("Guardar por mês (R$, opcional)",
                           g && g->monthly > 0 ? money_input(g->monthly, b2) : !g && pre_monthly > 0 ? money_input(pre_monthly, b2) : "", 20);
    e->deadline = row_date("Prazo (opcional)", g ? g->deadline : DAY_NONE, TRUE);
    gadd(gr, e->monthly);
    gadd(gr, e->deadline);

    GtkWidget *gw = group(f->content, "Onde você guarda");
    const AppState *s = APP->state;
    gboolean out = g && g->outside;
    const char *acc = g ? goal_account(s, g)->id : ((Account *)s->accounts->pdata[0])->id;
    g_autofree char *in_title = s->accounts->len > 1 ? g_strdup("Sai da conta") : g_strdup_printf("Sai de %s", ((Account *)s->accounts->pdata[0])->name);
    e->inside = row_choice(gw, NULL, in_title, "Ao marcar o mês, o valor sai do saldo.", !out);
    e->outside = row_choice(gw, e->inside, "Guardo por fora", "Cofrinho ou outro banco. O saldo não muda.", out);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Conta", (const char *const *)an->pdata, (int)an->len, index_of_account(acc));
    gadd(gw, e->account);

    char b3[32];
    GtkWidget *gm = group(f->content, NULL);
    e->move = row_entry(g ? "Guardar ou retirar agora (R$)" : "Começar com (R$, opcional)", !g && pre_start > 0 ? money_input(pre_start, b3) : "", 20);
    if (g) gtk_widget_set_tooltip_text(e->move, "Ex.: 100 ou -50");
    gadd(gm, e->move);
    if (g) {
        e->from = row_switch("Tirar da conta", "", !out);
        gadd(gm, e->from);
        g_signal_connect(e->from, "notify::active", G_CALLBACK(goal_ed_notify), e);
    } else {
        e->move_note = w_label_wrap("", "fin-sub caption");
        w_add(f->content, e->move_note);
    }

    e->end_box = w_vbox(0);
    w_classes(e->end_box, "fin-tile orange");
    e->end_value = w_label("", "fin-value");
    e->end_note = w_label_wrap("", "fin-sub caption");
    w_add(e->end_box, w_label("Termina em", "fin-sub"));
    w_add(e->end_box, e->end_value);
    w_add(e->end_box, e->end_note);
    w_add(f->content, e->end_box);

    GtkWidget *typed[] = {e->target, e->monthly, e->move};
    for (guint i = 0; i < G_N_ELEMENTS(typed); i++) g_signal_connect(typed[i], "changed", G_CALLBACK(goal_ed_changed), e);
    g_signal_connect(e->deadline, "changed", G_CALLBACK(goal_ed_changed), e);
    g_signal_connect(e->outside, "toggled", G_CALLBACK(goal_ed_place), e);
    g_signal_connect(e->account, "notify::selected", G_CALLBACK(goal_ed_notify), e);
    goal_ed_update(e);
    g_signal_connect(f->save, "clicked", G_CALLBACK(goal_save), e);
    if (g) g_signal_connect(delete_button(f, "Excluir meta"), "clicked", G_CALLBACK(goal_delete), e);
    frame_present(f, g ? NULL : e->name);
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
                         "Muda o saldo das duas contas, sem contar como receita nem despesa.", "Salvar", GROUND_BLUE);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)tr_ed_free);
    char vb[32];
    e->value = money_field(f->content, "Valor", edit ? money_input(out->value, vb) : "", NULL);
    GtkWidget *gr = group(f->content, NULL);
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
    g_signal_connect(e->value, "activate", G_CALLBACK(tr_save), e);
    if (edit) g_signal_connect(delete_button(f, "Excluir transferência"), "clicked", G_CALLBACK(tr_delete), e);
    frame_present(f, edit ? NULL : e->value);
}

/* ================================================================ conta */

typedef struct { Frame *f; char *id; GtkWidget *name, *initial, *total; } AccEd;
static void acc_ed_free(AccEd *e) { g_free(e->id); g_free(e); }

static void acc_save(GtkButton *b, AccEd *e) {
    (void)b;
    if (e->f->closing) return;
    OpErr err;
    gboolean ok = ops_save_account_ex(APP->state, e->id, row_text(e->name), row_text(e->initial), row_switch_get(e->total), &err);
    apply(e->f, ok, &err, e->id ? "Conta atualizada" : "Conta criada");
}

static void acc_total_changed(GObject *o, GParamSpec *p, gpointer u) {
    (void)p; (void)u;
    adw_action_row_set_subtitle(ADW_ACTION_ROW(o), adw_switch_row_get_active(ADW_SWITCH_ROW(o))
        ? "O saldo desta conta entra no Saldo atual e no Previsto do Início."
        : "Isolada: o saldo desta conta fica fora do Saldo atual e do Previsto do Início. Ela continua em Meu dinheiro, e os lançamentos dela contam normalmente.");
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
    Frame *f = frame_new(a ? "Editar conta" : "Nova conta", a ? NULL : "O saldo inicial entra no saldo atual.", "Salvar", GROUND_BLUE);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)acc_ed_free);
    if (a) {
        g_autofree char *bal = app_money(account_balance(APP->state, a));
        w_add(f->content, w_giant("Saldo atual", bal, "O saldo inicial entra no saldo atual.", 56, TRUE));
    }
    GtkWidget *g = group(f->content, NULL);
    char b1[32];
    e->name = row_entry("Nome", a ? a->name : "", 40);
    e->initial = row_entry("Saldo inicial (R$)", a ? money_input(a->initial, b1) : "0,00", 20);
    gadd(g, e->name);
    gadd(g, e->initial);
    /* conta isolada (SALDO-ISOLADO.md): só muda a soma, nada nos lançamentos */
    GtkWidget *gt = group(f->content, NULL);
    e->total = row_switch("Contar no Saldo atual", "", !a || a->in_total);
    gadd(gt, e->total);
    g_signal_connect(e->total, "notify::active", G_CALLBACK(acc_total_changed), NULL);
    acc_total_changed(G_OBJECT(e->total), NULL, NULL);
    w_add(f->content, w_label_wrap("Bom para reserva, investimento, vale-refeição ou dinheiro de outra pessoa. Ligar de novo volta a somar, sem mudar nada. "
                                   "Para juntar com um objetivo, use as metas.", "fin-sub caption"));
    g_signal_connect(f->save, "clicked", G_CALLBACK(acc_save), e);
    if (a && APP->state->accounts->len > 1) g_signal_connect(delete_button(f, "Excluir conta"), "clicked", G_CALLBACK(acc_delete), e);
    frame_present(f, e->name);
}

/* ================================================================ cartão */

typedef struct {
    Frame *f; char *id; GtkWidget *name, *limit, *close, *due;
    GtkWidget *edit_rev, *edit_btn; /* "Editar cartão" abre os campos e mostra "Salvar" */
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
    GtkWidget *prev = w_button(NULL, "chevron-left", "fin-round", card_inv_prev, e, NULL);
    gtk_widget_set_tooltip_text(prev, "Fatura anterior");
    gtk_accessible_update_property(GTK_ACCESSIBLE(prev), GTK_ACCESSIBLE_PROPERTY_LABEL, "Fatura anterior", -1);
    GtkWidget *next = w_button(NULL, "chevron-right", "fin-round", card_inv_next, e, NULL);
    gtk_widget_set_tooltip_text(next, "Próxima fatura");
    gtk_accessible_update_property(GTK_ACCESSIBLE(next), GTK_ACCESSIBLE_PROPERTY_LABEL, "Próxima fatura", -1);
    g_autofree char *my = br_month_year(ym);
    g_autofree char *head = g_strdup_printf("Fatura de %s", my);
    g_autofree char *dates = g_strdup_printf("fecha %s · vence %s", day_br(invoice_close(c, ym), d1), day_br(invoice_due(c, ym), d2));
    GtkWidget *mid = w_vbox(0);
    gtk_widget_set_hexpand(mid, TRUE);
    gtk_widget_set_valign(mid, GTK_ALIGN_CENTER);
    GtkWidget *hl = w_label(head, "fin-title"), *dl = w_label(dates, "fin-muted caption");
    gtk_label_set_xalign(GTK_LABEL(hl), 0.5f);
    gtk_label_set_xalign(GTK_LABEL(dl), 0.5f);
    w_add(mid, hl);
    w_add(mid, dl);
    w_add(nav, prev);
    w_add(nav, mid);
    w_add(nav, next);
    w_add(e->inv_box, nav);
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    int n = 0;
    for (guint i = 0; i < APP->state->txs->len; i++) {
        Tx *t = APP->state->txs->pdata[i];
        if (t->kind != KIND_EXPENSE || strcmp(t->card_id, c->id) != 0 || tx_invoice_ym(c, t) != ym) continue;
        if (n++) w_add(e->inv_box, w_sep());
        GtkWidget *item = w_vbox(6), *row = w_hbox(10);
        w_add(row, w_category_glyph(t->category));
        GtkWidget *tx = w_vbox(0);
        gtk_widget_set_hexpand(tx, TRUE);
        gtk_widget_set_valign(tx, GTK_ALIGN_CENTER);
        w_add(tx, w_label(t->desc, "fin-item"));
        g_autofree char *sub = g_strdup_printf("%s · %s%s", t->category, day_br(t->date, d1), t->invoice != YM_NONE ? " · fatura escolhida" : "");
        w_add(tx, w_label(sub, "fin-muted caption"));
        w_add(row, tx);
        GtkWidget *mv = w_hbox(6);
        gtk_widget_set_valign(mv, GTK_ALIGN_CENTER);
        for (int k = 0; k < 2; k++) {
            int by = k == 0 ? -1 : 1;
            Ym to = ym + by;
            InvMove *m = g_new0(InvMove, 1);
            m->e = e; m->tx_id = g_strdup(t->id); m->by = by;
            g_autofree char *lbl = g_strdup_printf("Para %s", BR_MONTHS_SHORT[ym_month(to) - 1]);
            GtkWidget *b = w_button(lbl, by < 0 ? "chevron-left" : "chevron-right", "fin-pill fin-mini", card_inv_move, m, inv_move_free);
            g_autofree char *tip = g_strdup_printf("Mover %s para a fatura de %s/%d", t->desc, BR_MONTHS_SHORT[ym_month(to) - 1], ym_year(to));
            gtk_widget_set_tooltip_text(b, tip);
            gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, tip, -1);
            w_add(mv, b);
        }
        if (!narrow) w_add(row, mv);
        g_autofree char *val = app_money(t->value < 0 ? -t->value : t->value);
        g_autofree char *vs = g_strdup_printf("%s %s", t->value < 0 ? "+" : "−", val);
        GtkWidget *vl = w_label(vs, t->value < 0 ? "fin-money fin-green" : "fin-money");
        gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_NONE);
        gtk_label_set_xalign(GTK_LABEL(vl), 1);
        if (!narrow) gtk_widget_set_size_request(vl, 92, -1);
        w_add(row, vl);
        w_add(item, row);
        if (narrow) w_add(item, mv);
        w_add(e->inv_box, item);
    }
    if (!n) w_add(e->inv_box, w_label_wrap("Nenhuma compra nesta fatura.", "fin-muted"));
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

/* abre ou fecha os campos do cartão; "Salvar" só aparece com eles abertos */
static void card_set_edit(CardEd *e, gboolean open) {
    gtk_revealer_set_reveal_child(GTK_REVEALER(e->edit_rev), open);
    gtk_widget_set_visible(e->f->save, open);
    gtk_button_set_label(GTK_BUTTON(e->f->cancel), open ? "Cancelar" : "Fechar");
    gtk_accessible_update_state(GTK_ACCESSIBLE(e->edit_btn), GTK_ACCESSIBLE_STATE_EXPANDED, open, -1);
}

static void card_toggle_edit(gpointer p) {
    CardEd *e = p;
    gboolean open = !gtk_revealer_get_reveal_child(GTK_REVEALER(e->edit_rev));
    card_set_edit(e, open);
    if (open) gtk_widget_grab_focus(e->name);
}

static void card_pay(gpointer p) {
    CardEd *e = p;
    g_autofree char *id = g_strdup(e->id);
    e->f->closing = TRUE;
    adw_dialog_force_close(e->f->dialog);
    editor_pay_invoice(id);
}

/* a fatura em aberto gigante, o uso do limite, as compras por fatura e os atalhos */
static void card_overview(CardEd *e, Card *c) {
    GtkWidget *content = e->f->content;
    adw_dialog_set_content_width(e->f->dialog, 660);
    CardStatus st;
    card_status(APP->state, c, APP->today, &st);
    const Invoice *cur = card_status_current(&st);
    Cents open = cur ? invoice_open(cur) : 0;
    char due[11];
    g_autofree char *label = NULL;
    if (!cur) label = g_strdup("Sem fatura aberta");
    else {
        int n = (int)(cur->due - APP->today);
        day_br(cur->due, due);
        label = n < 0 ? g_strdup_printf("Fatura venceu em %s", due) : n == 0 ? g_strdup("Fatura vence hoje") : n == 1 ? g_strdup("Fatura vence amanhã")
                      : g_strdup_printf("Fatura vence em %.5s, daqui a %d dias", due, n);
    }
    double used = c->limit > 0 ? (double)st.used / c->limit : 0;
    g_autofree char *v = app_money(open), *av = app_money(st.available);
    g_autofree char *sub = app_hidden() || c->limit <= 0 ? g_strdup_printf("disponível %s", av) : g_strdup_printf("%d%% do limite · disponível %s", (int)(used * 100 + 0.5), av);
    GtkWidget *top = w_hbox(12);
    gtk_widget_add_css_class(top, "fin-over");
    GtkWidget *giant = w_giant(label, v, sub, 54, FALSE);
    gtk_widget_set_hexpand(giant, TRUE);
    w_add(top, giant);
    if (open > 0) {
        GtkWidget *pay = w_button("Pagar fatura", NULL, "fin-ink", card_pay, e, NULL);
        gtk_widget_set_valign(pay, GTK_ALIGN_CENTER);
        w_add(top, pay);
    }
    w_add(content, top);
    if (c->limit > 0) w_add(content, w_level(used, used > 0.9 ? "over" : "purple"));
    /* compras por fatura: começa na fatura em aberto (sem ela, na mais recente ou na de hoje) */
    e->inv_ym = cur ? cur->ym : st.invoices->len ? g_array_index(st.invoices, Invoice, st.invoices->len - 1).ym : invoice_ym(c, APP->today);
    card_status_clear(&st);
    e->inv_box = w_card(NULL);
    w_add(content, e->inv_box);
    card_inv_fill(e);
    w_add(content, w_label_wrap("Se o banco colocou uma compra em outra fatura (fechou em outro dia, no meio do dia ou lançou com atraso), "
                                "mova para a anterior ou a seguinte. A data da compra não muda; numa compra parcelada, as parcelas "
                                "seguintes vão junto.", "fin-muted caption"));
    GtkWidget *pills = w_wrap(8);
    e->edit_btn = w_button("Editar cartão", "edit", "fin-white", card_toggle_edit, e, NULL);
    w_add(pills, e->edit_btn);
    w_add(pills, w_button("Ler a fatura deste cartão (PDF)", "receipt-long", "fin-white", card_open_bill, e, NULL));
    w_add(content, pills);
    /* senha do PDF da fatura lembrada só neste computador (FATURAS.md): dá para esquecer a qualquer momento */
    if (bill_card_has_password(c->id)) {
        GtkWidget *row = w_hbox(10);
        GtkWidget *l = w_label_wrap("Senha do PDF da fatura lembrada neste computador.", "fin-muted");
        gtk_widget_set_hexpand(l, TRUE);
        w_add(row, l);
        w_add(row, w_button("Esquecer senha", NULL, "destructive-action", card_forget_pw, row, NULL));
        g_object_set_data_full(G_OBJECT(row), "card-id", g_strdup(c->id), g_free);
        w_add(content, row);
    }
}

void editor_card(const char *id) {
    Card *c = id ? app_card(APP->state, id) : NULL;
    CardEd *e = g_new0(CardEd, 1);
    e->id = c ? g_strdup(c->id) : NULL;
    Frame *f = frame_new(c ? c->name : "Novo cartão", c ? NULL : "Compras feitas após o dia de fechamento entram na fatura seguinte.", "Salvar", GROUND_CARD);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)card_ed_free);
    if (c) card_overview(e, c);
    GtkWidget *fields = w_vbox(14);
    GtkWidget *g = group(fields, NULL);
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
    if (!c) { w_add(f->content, fields); frame_present(f, e->name); return; }
    GtkWidget *content = f->content;
    f->content = fields; /* "Excluir cartão" fica junto dos campos */
    w_add(fields, w_label_wrap("Compras feitas após o dia de fechamento entram na fatura seguinte.", "fin-muted caption"));
    g_signal_connect(delete_button(f, "Excluir cartão"), "clicked", G_CALLBACK(card_delete), e);
    f->content = content;
    e->edit_rev = rev_new();
    gtk_revealer_set_child(GTK_REVEALER(e->edit_rev), fields);
    w_add(content, e->edit_rev);
    card_set_edit(e, FALSE);
    frame_present(f, NULL);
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
    Frame *f = frame_new(title, sub, "Pagar", GROUND_CARD);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)pay_ed_free);
    e->value = money_field(f->content, "Valor pago", money_input(invoice_open(cur), vb), NULL);
    GtkWidget *g = group(f->content, NULL);
    g_autoptr(GPtrArray) an = account_names();
    e->account = row_combo("Pago com a conta", (const char *const *)an->pdata, (int)an->len, 0);
    e->date = row_date("Data do pagamento", APP->today, FALSE);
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
    Frame *f = frame_new(r ? "Editar recorrência" : "Nova recorrência", "Cria um lançamento pendente por mês, a partir da data de início.", "Salvar", GROUND_GRAY);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)rec_ed_free);
    char vb[32];
    e->value = money_field(f->content, "Valor por mês", r ? money_input(r->value, vb) : "", NULL);
    GtkWidget *g = group(f->content, NULL);
    e->desc = row_entry("Descrição", r ? r->desc : "", 120);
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
    Frame *f = frame_new(category ? "Editar limite" : "Novo limite", "Valor máximo mensal da categoria. Despesas pendentes do mês também contam.", "Salvar", GROUND_BLUE);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)lim_ed_free);
    g_autoptr(GPtrArray) cats = cats_with(KIND_EXPENSE, category);
    e->cat = combo_of("Categoria", cats, category ? category : app_first_category(APP->state, KIND_EXPENSE));
    Cents v = 0;
    char vb[32];
    gboolean has = category && app_limit(APP->state, category, &v);
    e->value = money_field(f->content, "Valor mensal", has ? money_input(v, vb) : "", NULL);
    GtkWidget *g = group(f->content, NULL);
    gadd(g, e->cat);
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
                         "Quem pagou recebe de cada participante a parte dele. Não mexe no saldo das contas nem nos lançamentos.", "Salvar", GROUND_GREEN);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)sh_ed_free);
    char b1[48];
    e->total = money_field(f->content, "Valor total", x ? money_input(x->total, b1) : "", NULL);
    GtkWidget *g1 = group(f->content, NULL);
    e->name = row_entry("Nome", x ? x->name : "", SHARED_NAME_MAX);
    gtk_widget_set_tooltip_text(e->name, "Ex.: Mercado do mês");
    e->date = row_date("Data", x ? x->date : APP->today, FALSE);
    const char *splits[2] = {"Partes iguais", "Valor de cada um"};
    e->split = row_combo("Divisão", splits, 2, x && x->split == SPLIT_CUSTOM ? 1 : 0);
    gadd(g1, e->name);
    gadd(g1, e->date);
    gadd(g1, e->split);

    GtkWidget *pc = w_card(NULL);
    w_add(f->content, pc);
    w_add(pc, w_title("Participantes"));
    w_add(pc, w_label_wrap("Inclua quem pagou. Na divisão \"Valor de cada um\", as partes precisam somar o total.", "fin-muted caption"));
    e->people_box = w_vbox(6);
    w_add(pc, e->people_box);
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
    w_add(pc, add);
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
    Frame *f = frame_new("Registrar pagamento", sub, "Registrar", GROUND_GREEN);
    e->f = f;
    g_object_set_data_full(G_OBJECT(f->dialog), "ed", e, (GDestroyNotify)sh_pay_ed_free);
    char b[48];
    e->value = money_field(f->content, "Valor recebido", money_input(rem, b), NULL);
    GtkWidget *g = group(f->content, NULL);
    e->date = row_date("Data", APP->today, FALSE);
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
    GtkWidget *tv = adw_toolbar_view_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), adw_header_bar_new());
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sw), TRUE);
    GtkWidget *c = w_vbox(12);
    gtk_widget_set_margin_start(c, 18);
    gtk_widget_set_margin_end(c, 18);
    gtk_widget_set_margin_top(c, 12);
    gtk_widget_set_margin_bottom(c, 18);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), c);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), sw);
    adw_dialog_set_child(d, fin_ground_new(tv, GROUND_SHEET, GROUND_GREEN));

    SharedSummary sm;
    shared_summary(x, &sm);
    const SharedPerson *payer = shared_person(x, x->payer_id);
    char dt[11];
    g_autofree char *mt = app_money(x->total), *mp0 = app_money(shared_pending(&sm)), *mr0 = app_money(sm.received);
    SharedState state = shared_state(&sm);
    g_autofree char *head = g_strdup_printf("de %s · %s · pagou: %s · %s", mt, day_br(x->date, dt), payer ? payer->name : "?",
                                            x->split == SPLIT_CUSTOM ? "valor de cada um" : "partes iguais");
    w_add(c, w_giant(state == SHARED_SETTLED ? "Quitada: não falta nada" : "Falta receber", mp0, head, 56, TRUE));
    GtkWidget *tot = w_hbox(10);
    gtk_box_set_homogeneous(GTK_BOX(tot), TRUE);
    gtk_widget_add_css_class(tot, "fin-over");
    w_add(tot, w_stat("check", "green", "Recebido", mr0, NULL));
    w_add(tot, w_stat("group", "accent", "Situação", shared_state_label(state), NULL));
    w_add(c, tot);
    if (x->note[0]) w_add(c, w_label_wrap(x->note, "fin-sub"));
    if (x->receipt[0]) w_add(c, w_label_wrap("Tem comprovante guardado no app Android.", "fin-muted caption"));

    GtkWidget *pc = w_card(NULL);
    w_add(pc, w_title("Participantes"));
    for (guint i = 0; i < sm.people->len; i++) {
        PersonStatus *ps = &g_array_index(sm.people, PersonStatus, i);
        if (i) w_add(pc, w_sep());
        GtkWidget *row = w_vbox(6);
        GtkWidget *top = w_hbox(12);
        PersonState st = person_state(ps);
        w_add(top, w_icon_tile(st == PERSON_PENDING || st == PERSON_PARTIAL ? "group" : "check", st == PERSON_PENDING ? "red" : st == PERSON_PARTIAL ? "orange" : "green", FALSE));
        GtkWidget *t = w_vbox(0);
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
        w_add(t, w_label(ps->person->name, "fin-item"));
        g_autofree char *mp = app_money(ps->paid), *mr = app_money(person_remaining(ps));
        g_autofree char *line = st == PERSON_PARTIAL ? g_strdup_printf("%s · devolveu %s, faltam %s", person_state_label(st), mp, mr)
                                                     : g_strdup(person_state_label(st));
        w_add(t, w_label_wrap(line, st == PERSON_PENDING ? "caption fin-red" : "fin-muted caption"));
        w_add(top, t);
        if (!ps->is_payer) {
            GtkWidget *ow = w_money(ps->owed, NULL);
            gtk_widget_set_valign(ow, GTK_ALIGN_CENTER);
            w_add(top, ow);
        }
        w_add(row, top);
        if (st == PERSON_PENDING || st == PERSON_PARTIAL) {
            GtkWidget *btns = w_wrap(8);
            gtk_widget_set_margin_start(btns, 50);
            w_add(btns, w_button("Quitar", NULL, "fin-ink fin-mini", act_settle, sh_act(d, x->id, ps->person->id), sh_act_free));
            w_add(btns, w_button("Registrar pagamento", NULL, "fin-pill fin-mini", act_pay, sh_act(d, x->id, ps->person->id), sh_act_free));
            w_add(row, btns);
        }
        w_add(pc, row);
    }
    w_add(c, pc);
    if (x->payments->len) {
        GtkWidget *yc = w_card(NULL);
        w_add(yc, w_title("Pagamentos"));
        for (guint i = 0; i < x->payments->len; i++) {
            SharedPayment *p = x->payments->pdata[i];
            const SharedPerson *who = shared_person(x, p->person_id);
            GtkWidget *row = w_hbox(8);
            g_autofree char *t = g_strdup_printf("%s · %s", who ? who->name : "?", day_br(p->date, dt));
            GtkWidget *l = w_label(t, NULL);
            gtk_widget_set_hexpand(l, TRUE);
            w_add(row, l);
            w_add(row, w_money(p->value, "fin-green"));
            GtkWidget *del = w_button(NULL, "delete", "flat circular", act_del_payment, sh_act(d, x->id, p->id), sh_act_free);
            gtk_widget_set_tooltip_text(del, "Excluir pagamento");
            w_a11y_name_from_tooltip(del);
            w_add(row, del);
            w_add(yc, row);
        }
        w_add(c, yc);
    }
    shared_summary_clear(&sm);
    GtkWidget *acts = w_wrap(8);
    w_add(acts, w_button("Editar", "edit", "fin-white", act_edit, sh_act(d, x->id, NULL), sh_act_free));
    w_add(acts, w_button("Imagem", "download", "fin-white", act_png, sh_act(d, x->id, NULL), sh_act_free));
    w_add(acts, w_button("PDF", "picture-as-pdf", "fin-white", act_pdf, sh_act(d, x->id, NULL), sh_act_free));
    GtkWidget *del = w_button("Excluir", NULL, "destructive-action", act_delete, sh_act(d, x->id, NULL), sh_act_free);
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
        gtk_widget_add_css_class(btn, "fin-line");
        if (shown) w_add(h->list, w_sep());
        GtkWidget *row = w_hbox(12);
        w_add(row, w_icon_tile(s == SHARED_SETTLED ? "check" : "group", "green", FALSE));
        GtkWidget *t = w_vbox(0);
        gtk_widget_set_hexpand(t, TRUE);
        GtkWidget *n = w_label(x->name, "fin-item");
        gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END);
        w_add(t, n);
        char dt[11];
        g_autofree char *sub = g_strdup_printf("%s · %u pessoas · %s", day_br(x->date, dt), x->people->len, shared_state_label(s));
        GtkWidget *sl = w_label(sub, "fin-muted caption");
        gtk_label_set_ellipsize(GTK_LABEL(sl), PANGO_ELLIPSIZE_END);
        w_add(t, sl);
        w_add(row, t);
        w_add(row, w_money(s == SHARED_SETTLED ? x->total : shared_pending(&sm), s == SHARED_SETTLED ? "fin-muted" : NULL));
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
    gtk_widget_add_css_class(h->search, "fin-search");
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
    h->list = w_card(NULL);
    gtk_widget_set_valign(h->list, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), h->list);
    w_add(box, sw);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), box);
    adw_dialog_set_child(d, fin_ground_new(tv, GROUND_SHEET, GROUND_GREEN));
    g_signal_connect(h->search, "search-changed", G_CALLBACK(hist_search), h);
    g_signal_connect(h->state, "notify::selected", G_CALLBACK(hist_changed), h);
    hist_fill(h);
    adw_dialog_present(d, GTK_WIDGET(APP->window));
    gtk_widget_grab_focus(h->search);
}
