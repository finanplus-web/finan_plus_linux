/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Metas mês a mês (METAS.md): o que falta guardar neste mês (Meu dinheiro › Metas), a janela de cada meta, com os
 * meses para marcar, a escolha quando o valor não cabe na conta e o lançamento de uma reserva.
 * As contas ficam em core/goals.c. Mesmas telas e textos do app Android (GoalScreens.kt).
 */
#include "pages.h"
#include "ground.h"
#include "widgets.h"
#include "core/finance.h"
#include "core/goals.h"
#include <string.h>

static AdwDialog *sheet_new(const char *title, Ground ground, GtkWidget **body, GtkWidget **header) {
    AdwDialog *d = adw_dialog_new();
    adw_dialog_set_title(d, title);
    adw_dialog_set_content_width(d, 560);
    GtkWidget *tv = adw_toolbar_view_new(), *hb = adw_header_bar_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), hb);
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sw), TRUE);
    GtkWidget *b = w_vbox(14);
    gtk_widget_set_margin_start(b, 18);
    gtk_widget_set_margin_end(b, 18);
    gtk_widget_set_margin_top(b, 8);
    gtk_widget_set_margin_bottom(b, 20);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), b);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), sw);
    adw_dialog_set_child(d, fin_ground_new(tv, GROUND_SHEET, ground));
    *body = b;
    if (header) *header = hb;
    return d;
}

/* ---------------------------------------------------------------- guardar e desmarcar um mês */

typedef struct { char *id; Ym ym; Cents value; gboolean close; } MonthRef;
static void month_ref_free(gpointer p) { MonthRef *m = p; g_free(m->id); g_free(m); }
static MonthRef *month_ref(const char *id, Ym ym, Cents value) {
    MonthRef *m = g_new0(MonthRef, 1);
    m->id = g_strdup(id);
    m->ym = ym;
    m->value = value;
    return m;
}

static void month_commit(gpointer p) {
    MonthRef *m = p;
    OpErr e;
    if (!goal_month_save(APP->state, m->id, m->ym, m->value, APP->today, m->close, &e)) { dlg_notice(e.title, e.msg); return; }
    app_commit();
    app_toast("Guardado na meta");
}

static void goal_short(const char *id);

/* guardar o mês: quando o valor não cabe na conta, abre as saídas; senão, guarda na hora */
static void month_save(gpointer p) {
    MonthRef *m = p;
    const AppState *s = APP->state;
    const Goal *g = app_goal(s, m->id);
    if (!g) return;
    const Account *a = goal_account(s, g);
    if (m->ym != day_ym(APP->today)) {
        char d[11];
        g_autofree char *v = app_money(m->value), *t = g_strdup_printf("Guardar %s?", br_month(m->ym));
        g_autofree char *msg = g->outside
            ? g_strdup_printf("%s entram na meta como guardados em %s. O saldo não muda.", v, br_month(m->ym))
            : g_strdup_printf("%s saem de %s e vão para a meta, com a data de %s.", v, a->name, day_br(ym_last(m->ym), d));
        dlg_confirm(t, msg, "Guardar", FALSE, month_commit, month_ref(m->id, m->ym, m->value), month_ref_free);
        return;
    }
    if (!g->outside && goal_spare(s, a->id, APP->today) < m->value) goal_short(m->id);
    else month_commit(m);
}

static void month_undo_commit(gpointer p) {
    MonthRef *m = p;
    OpErr e;
    if (!goal_month_undo(APP->state, m->id, m->ym, &e)) { dlg_notice(e.title, e.msg); return; }
    app_commit();
}

/* desmarcar um mês devolve o dinheiro para a conta: sempre pergunta antes */
static void month_undo(gpointer p) {
    MonthRef *m = p;
    const AppState *s = APP->state;
    const Goal *g = app_goal(s, m->id);
    if (!g) return;
    Cents v = goal_saved_in(s, g, m->ym);
    if (v <= 0) { month_undo_commit(m); return; } /* mês pulado: só volta a contar */
    /* a conta que recebe, quando é uma só */
    const char *back = NULL;
    gboolean many = FALSE;
    for (guint i = 0; i < s->txs->len; i++) {
        const Tx *t = s->txs->pdata[i];
        if (strcmp(t->goal_id, m->id) || day_ym(t->date) != m->ym) continue;
        if (back && strcmp(back, t->account_id)) many = TRUE;
        back = t->account_id;
    }
    const Account *a = back && !many ? app_account(s, back) : NULL;
    g_autofree char *mv = app_money(v), *t = g_strdup_printf("Desmarcar %s?", br_month(m->ym));
    g_autofree char *msg = back ? g_strdup_printf("%s saem da meta e voltam para %s.", mv, a ? a->name : "a conta")
                                : g_strdup_printf("%s saem da meta. O saldo da conta não muda.", mv);
    dlg_confirm(t, msg, back ? "Devolver para a conta" : "Desmarcar", FALSE, month_undo_commit, month_ref(m->id, m->ym, 0), month_ref_free);
}

/* ---------------------------------------------------------------- o valor não cabe neste mês */

typedef struct { AdwDialog *dlg; char *id; GtkWidget *fits_btn, *all_btn, *later, *ok; Cents fits, want; } Short;
static void short_free(gpointer p) { Short *h = p; g_free(h->id); g_free(h); }

static Cents short_pick(Short *h) {
    if (h->fits_btn && gtk_check_button_get_active(GTK_CHECK_BUTTON(h->fits_btn))) return h->fits;
    return gtk_check_button_get_active(GTK_CHECK_BUTTON(h->all_btn)) ? h->want : 0;
}

static void short_changed(GtkCheckButton *b, Short *h) {
    if (b && !gtk_check_button_get_active(b)) return;
    const Goal *g = app_goal(APP->state, h->id);
    if (!g || g->monthly <= 0) return;
    Ym cur = day_ym(APP->today);
    Cents v = short_pick(h), left = MAX(0, g->target - g->saved - v);
    g_autofree char *end = br_month_year(cur + (Ym)((left + g->monthly - 1) / g->monthly));
    g_autofree char *t = g_strdup_printf("%sA meta termina em %s.", v == h->fits && h->fits_btn ? "O que faltou entra no fim da meta. " : "", end);
    gtk_label_set_text(GTK_LABEL(h->later), t);
    g_autofree char *mv = app_money(v), *ok = v > 0 ? g_strdup_printf("Guardar %s", mv) : g_strdup_printf("Pular %s", br_month(cur));
    gtk_button_set_label(GTK_BUTTON(h->ok), ok);
}

static void short_ok(gpointer p) {
    Short *h = p;
    Cents v = short_pick(h);
    Ym cur = day_ym(APP->today);
    if (v > 0) {
        OpErr e;
        if (!goal_month_save(APP->state, h->id, cur, v, APP->today, v == h->fits, &e)) { dlg_notice(e.title, e.msg); return; }
    } else goal_month_skip(APP->state, h->id, cur);
    app_commit();
    app_toast(v > 0 ? "Guardado na meta" : "Mês pulado");
    adw_dialog_close(h->dlg);
}

/* linha de escolha: a bolinha, o que acontece e a explicação */
GtkWidget *row_choice(GtkWidget *group, GtkWidget *first, const char *title, const char *sub, gboolean active) {
    GtkWidget *r = adw_action_row_new(), *c = gtk_check_button_new();
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(r), FALSE);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), title);
    adw_action_row_set_subtitle(ADW_ACTION_ROW(r), sub);
    if (first) gtk_check_button_set_group(GTK_CHECK_BUTTON(c), GTK_CHECK_BUTTON(first));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c), active);
    gtk_widget_set_valign(c, GTK_ALIGN_CENTER);
    adw_action_row_add_prefix(ADW_ACTION_ROW(r), c);
    adw_action_row_set_activatable_widget(ADW_ACTION_ROW(r), c);
    gtk_accessible_update_property(GTK_ACCESSIBLE(c), GTK_ACCESSIBLE_PROPERTY_LABEL, title, -1);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), r);
    return c;
}

static void goal_short(const char *id) {
    const AppState *s = APP->state;
    const Goal *g = app_goal(s, id);
    Cents want = g ? goal_want(s, g, APP->today) : 0;
    if (want <= 0) return;
    const Account *a = goal_account(s, g);
    Cents balance = account_balance(s, a), spare = goal_spare(s, a->id, APP->today);
    Short *h = g_new0(Short, 1);
    h->id = g_strdup(id);
    h->want = want;
    h->fits = CLAMP(spare, 0, want);
    GtkWidget *b;
    h->dlg = sheet_new("Não cabe neste mês", GROUND_GOAL, &b, NULL);
    g_object_set_data_full(G_OBJECT(h->dlg), "short", h, short_free);
    g_autofree char *mw = app_money(want), *mb = app_money(balance), *ms = app_money(spare), *mf = app_money(h->fits);
    g_autofree char *head = g_strdup_printf("%s não cabem neste mês", mw);
    g_autofree char *why = spare > 0 ? g_strdup_printf("Depois das contas que ainda vencem, sobram %s em %s.", ms, a->name)
                                     : g_strdup_printf("%s tem %s, e as contas que ainda vencem usam tudo.", a->name, mb);
    w_add(b, w_label_wrap(head, "fin-value"));
    w_add(b, w_label_wrap(why, "fin-sub"));
    GtkWidget *gr = adw_preferences_group_new(), *skip;
    w_add(b, gr);
    if (h->fits > 0) {
        g_autofree char *t = g_strdup_printf("Guardar %s", mf);
        h->fits_btn = row_choice(gr, NULL, t, "O que cabe sem faltar para as contas.", TRUE);
    }
    g_autofree char *neg = app_money(balance < want ? want - balance : want - spare);
    g_autofree char *ta = g_strdup_printf("Guardar os %s", mw);
    g_autofree char *sa = g_strdup_printf(balance < want ? "A conta fica negativa em %s." : "Vão faltar %s para as contas.", neg);
    g_autofree char *tk = g_strdup_printf("Pular %s", br_month(day_ym(APP->today)));
    h->all_btn = row_choice(gr, h->fits_btn, ta, sa, FALSE);
    skip = row_choice(gr, h->all_btn, tk, "Nada sai da conta.", !h->fits_btn);
    h->later = w_label_wrap("", "fin-sub");
    w_add(b, h->later);
    h->ok = w_button("", NULL, "suggested-action", short_ok, h, NULL);
    gtk_widget_set_halign(h->ok, GTK_ALIGN_CENTER);
    w_add(b, h->ok);
    GtkWidget *all[] = {h->fits_btn, h->all_btn, skip};
    for (guint i = 0; i < G_N_ELEMENTS(all); i++) if (all[i]) g_signal_connect(all[i], "toggled", G_CALLBACK(short_changed), h);
    short_changed(NULL, h);
    adw_dialog_present(h->dlg, GTK_WIDGET(APP->window));
}

/* ---------------------------------------------------------------- Meu dinheiro › o que falta guardar neste mês */

char *goal_end_text(const Goal *g) {
    GoalPlan p = goal_plan_in(APP->state, g, APP->today);
    char d[11];
    if (p.done) return g_strdup("meta atingida");
    if (p.eta != YM_NONE) {
        g_autofree char *m = br_month_year(p.eta);
        return g_strdup_printf("termina em %s%s", m, p.late ? " (após o prazo)" : "");
    }
    return g->deadline != DAY_NONE ? g_strdup_printf("prazo %s", day_br(g->deadline, d)) : g_strdup("sem valor por mês");
}

GtkWidget *goals_month_block(void) {
    const AppState *s = APP->state;
    Ym cur = day_ym(APP->today);
    Cents left = 0, done = 0;
    gboolean inside = FALSE;
    GtkWidget *rows = w_vbox(8);
    int n = 0;
    for (guint i = 0; i < s->goals->len; i++) {
        const Goal *g = s->goals->pdata[i];
        if (g->monthly <= 0) continue;
        Cents want = goal_want(s, g, APP->today), got = goal_saved_in(s, g, cur);
        gboolean closed = goal_closed(g, cur);
        if (want <= 0 && got <= 0 && !closed) continue;
        gboolean skipped = closed && got <= 0;
        left += want;
        done += got;
        if (!g->outside) inside = TRUE;
        n++;
        GtkWidget *row = w_hbox(10), *t = w_vbox(0);
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
        w_add(t, w_label(g->name, "fin-item"));
        g_autofree char *mw = app_money(want), *mg = app_money(got);
        g_autofree char *sub = g_strdup_printf("%s%s%s", want > 0 && got > 0 ? "faltam " : "", want > 0 ? mw : skipped ? "nada neste mês" : mg,
                                               g->outside ? " · por fora" : "");
        w_add(t, w_label(sub, "fin-sub caption"));
        w_add(row, t);
        const char *label = want > 0 ? "Guardar" : skipped ? "Pulado" : "Guardado";
        GtkWidget *b = w_button(label, want > 0 ? NULL : skipped ? "remove" : "check", want > 0 ? "fin-ink" : skipped ? "fin-pill" : "fin-pill fin-done",
                                want > 0 ? month_save : month_undo, month_ref(g->id, cur, want), month_ref_free);
        gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
        g_autofree char *tip = want > 0 ? g_strdup_printf("Guardar %s em %s", mw, g->name)
                                        : g_strdup_printf("%s: %s. Clique para desfazer", g->name, skipped ? "mês pulado" : "guardado");
        gtk_widget_set_tooltip_text(b, tip);
        w_a11y_name_from_tooltip(b);
        w_add(row, b);
        w_add(rows, row);
    }
    if (!n) { g_object_ref_sink(rows); g_object_unref(rows); return NULL; }
    GtkWidget *c = w_vbox(8);
    w_classes(c, "fin-tile orange");
    g_autofree char *h = g_strdup_printf(left > 0 ? "Falta guardar em %s" : "Guardado em %s", br_month(cur)), *v = app_money(left > 0 ? left : done);
    w_add(c, w_label(h, "fin-sub"));
    w_add(c, w_label(v, "fin-value"));
    w_add(c, rows);
    w_add(c, w_label_wrap(left <= 0 ? "Tudo certo neste mês. Clique em Guardado para desfazer."
                          : inside ? "O valor sai da conta e vai para a meta. Não conta como despesa."
                                   : "Você guarda por fora: marcar não mexe no saldo.", "fin-sub caption"));
    return c;
}

/* ---------------------------------------------------------------- a janela de uma meta */

static struct { AdwDialog *dlg; GtkWidget *body; char *id; } G;

static void edit_goal(gpointer u) { (void)u; editor_goal(G.id); }
static void edit_acc(gpointer u) { (void)u; editor_goal(G.id); }

static GtkWidget *month_cell(const Goal *g, const GoalCell *c, Cents want, Cents remaining) {
    static const char *const CLS[] = {"done", "current", "missed", "skipped", "future"};
    Ym cur = day_ym(APP->today);
    GtkWidget *v = w_vbox(4), *mark = NULL;
    GtkWidget *ring = gtk_center_box_new();
    gtk_widget_add_css_class(ring, "fin-month-ring");
    gtk_widget_set_halign(ring, GTK_ALIGN_CENTER);
    if (c->state == GOAL_DONE) mark = w_icon("check", 15);
    else if (c->state == GOAL_SKIPPED) mark = w_icon("remove", 13);
    if (mark) gtk_center_box_set_center_widget(GTK_CENTER_BOX(ring), mark);
    w_add(v, ring);
    /* janeiro de outro ano mostra o ano, para a lista não confundir */
    g_autofree char *nm = ym_month(c->ym) == 1 && ym_year(c->ym) != ym_year(cur) ? g_strdup_printf("%s %02d", BR_MONTHS_SHORT[0], ym_year(c->ym) % 100)
                                                                                : g_strdup(BR_MONTHS_SHORT[ym_month(c->ym) - 1]);
    GtkWidget *l = gtk_label_new(nm);
    gtk_widget_add_css_class(l, "caption");
    w_add(v, l);
    g_autofree char *a = app_money(c->amount), *my = br_month_year(c->ym);
    g_autofree char *say = c->state == GOAL_DONE ? g_strdup_printf("%s: guardado, %s", my, a)
        : g_strdup_printf("%s: %s", my, c->state == GOAL_CURRENT ? (c->amount > 0 ? "guardado em parte" : "falta guardar")
                                        : c->state == GOAL_MISSED ? "não guardado" : c->state == GOAL_SKIPPED ? "pulado" : "ainda não chegou");
    GtkWidget *b;
    if (c->state == GOAL_FUTURE) {
        b = w_vbox(0);
        w_add(b, v);
        gtk_accessible_update_property(GTK_ACCESSIBLE(b), GTK_ACCESSIBLE_PROPERTY_LABEL, say, -1);
    } else {
        gboolean undo = c->state == GOAL_DONE || c->state == GOAL_SKIPPED;
        b = w_button(NULL, NULL, NULL, undo ? month_undo : month_save,
                     month_ref(g->id, c->ym, c->state == GOAL_CURRENT ? want : MIN(g->monthly, remaining)), month_ref_free);
        gtk_button_set_child(GTK_BUTTON(b), v);
    }
    gtk_widget_set_tooltip_text(b, say);
    if (c->state != GOAL_FUTURE) w_a11y_name_from_tooltip(b);
    gtk_widget_add_css_class(b, "fin-month");
    gtk_widget_add_css_class(b, CLS[c->state]);
    return b;
}

static void goal_render(void) {
    const AppState *s = APP->state;
    const Goal *g = app_goal(s, G.id);
    if (!g) { adw_dialog_force_close(G.dlg); return; }
    w_clear(G.body);
    Ym cur = day_ym(APP->today);
    GoalPlan p = goal_plan_in(s, g, APP->today);
    Cents want = goal_want(s, g, APP->today), got = goal_saved_in(s, g, cur);
    const Account *acc = goal_account(s, g);
    double fr = g->target > 0 ? MIN(1.0, (double)g->saved / g->target) : 0;
    adw_dialog_set_title(G.dlg, g->name);

    g_autofree char *saved = app_money(g->saved), *target = app_money(g->target), *rem = app_money(p.remaining);
    g_autofree char *pc = app_hidden() ? g_strdup("") : g_strdup_printf(" · %d%%", (int)(fr * 100 + 0.5));
    g_autofree char *sub = p.done ? g_strdup_printf("Meta atingida: %s.", target) : g_strdup_printf("Faltam %s de %s%s", rem, target, pc);
    w_add(G.body, w_giant("Guardado na meta", saved, sub, 56, TRUE));
    w_add(G.body, w_level(fr, "warn"));
    char d[11];
    GString *ln = g_string_new(NULL);
    if (!p.done && p.eta != YM_NONE) { g_autofree char *m = br_month_year(p.eta); g_string_append_printf(ln, "Termina em %s.", m); }
    if (!p.done && g->deadline != DAY_NONE) {
        if (ln->len) g_string_append_c(ln, ' ');
        day_br(g->deadline, d);
        g_autofree char *nd = p.has_needed ? app_money(p.needed) : NULL;
        if (p.past_due) g_string_append_printf(ln, "O prazo era %s.", d);
        else if (p.late && nd) g_string_append_printf(ln, "Para o prazo de %s, precisa de %s por mês.", d, nd);
        else g_string_append_printf(ln, "Prazo: %s.", d);
    }
    if (ln->len) w_add(G.body, w_label_wrap(ln->str, p.late || p.past_due ? "fin-late caption" : "fin-sub caption"));
    g_string_free(ln, TRUE);

    /* de onde sai o dinheiro */
    GtkWidget *row = w_hbox(12), *t = w_vbox(0);
    w_add(row, w_icon_tile(g->outside ? "savings" : "account-balance", "blue", FALSE));
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    w_add(t, w_label(g->outside ? "Guardo por fora" : acc->name, "fin-item"));
    w_add(t, w_label_wrap(g->outside ? "Marcar um mês não mexe no saldo" : "O valor sai desta conta", "fin-muted caption"));
    w_add(row, t);
    if (!g->outside) w_add(row, w_money(account_balance(s, acc), NULL));
    w_add(row, w_icon("chevron-right", 18));
    GtkWidget *where = w_button(NULL, NULL, "fin-row fin-block", edit_acc, NULL, NULL);
    gtk_button_set_child(GTK_BUTTON(where), row);
    gtk_widget_set_tooltip_text(where, "Mudar onde você guarda");
    w_add(G.body, where);

    GtkWidget *c = w_card(NULL);
    if (g->monthly > 0) {
        GoalGrid gr;
        goal_grid(s, g, APP->today, &gr);
        g_autofree char *mm = app_money(g->monthly), *h = g_strdup_printf("%s por mês", mm);
        g_autofree char *cnt = p.done ? g_strdup_printf("%d guardados", gr.done) : g_strdup_printf("%d de %d", gr.done, gr.done + gr.left);
        w_add(c, w_card_head(h, w_label(cnt, "fin-muted caption")));
        GtkWidget *grid = gtk_grid_new();
        gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
        gtk_grid_set_column_spacing(GTK_GRID(grid), 6);
        gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
        int cols = APP->layout == LAYOUT_NARROW ? 4 : 6;
        for (int i = 0; i < cols; i++) if (i >= gr.n) gtk_grid_attach(GTK_GRID(grid), w_vbox(0), i, 0, 1, 1);
        for (int i = 0; i < gr.n; i++) gtk_grid_attach(GTK_GRID(grid), month_cell(g, &gr.cells[i], want, p.remaining), i % cols, i / cols, 1, 1);
        w_add(c, grid);
        if (gr.more > 0) {
            g_autofree char *mr = g_strdup_printf(gr.more == 1 ? "e mais %d mês" : "e mais %d meses", gr.more);
            w_add(c, w_label(mr, "fin-muted caption"));
        }
        w_add(G.body, c);
    } else if (!p.done) {
        w_add(c, w_label_wrap("Diga quanto quer guardar por mês para marcar os meses aqui.", "fin-muted"));
        GtkWidget *b = w_button("Escolher o valor por mês", NULL, "fin-pill", edit_goal, NULL, NULL);
        gtk_widget_set_halign(b, GTK_ALIGN_START);
        w_add(c, b);
        w_add(G.body, c);
    } else { g_object_ref_sink(c); g_object_unref(c); }

    GtkWidget *main = NULL;
    g_autofree char *mw = app_money(want), *mg = app_money(got);
    if (want > 0) {
        w_add(G.body, w_label_wrap(g->outside ? "Marque quando guardar. O saldo da conta não muda."
                                              : "Ao marcar, o dinheiro sai da conta e vai para a meta. Não conta como despesa.", "fin-sub"));
        g_autofree char *l = g_strdup_printf("Guardar %s de %s", mw, br_month(cur));
        main = w_button(l, NULL, "suggested-action", month_save, month_ref(g->id, cur, want), month_ref_free);
    } else if (g->monthly > 0 && (got > 0 || goal_closed(g, cur))) {
        g_autofree char *tx = got <= 0 ? g_strdup("Você pulou este mês.")
            : g->outside ? g_strdup_printf("%s guardados neste mês.", mg)
                         : g_strdup_printf("%s foram para a meta neste mês. O lançamento está em Lançamentos.", mg);
        w_add(G.body, w_label_wrap(tx, "fin-sub"));
        main = w_button(got > 0 ? "Desfazer o que guardei neste mês" : "Voltar a guardar neste mês", NULL, "fin-white", month_undo,
                        month_ref(g->id, cur, 0), month_ref_free);
    }
    if (main) { gtk_widget_set_halign(main, GTK_ALIGN_CENTER); w_add(G.body, main); }
}

/* depois de gravar qualquer coisa, a janela aberta acompanha */
void goal_sheet_refresh(void) { if (G.dlg) goal_render(); }

static void goal_closed_cb(AdwDialog *d, gpointer u) {
    (void)u;
    if (G.dlg != d) return;
    G.dlg = NULL;
    G.body = NULL;
    g_clear_pointer(&G.id, g_free);
}

void goal_sheet(const char *id) {
    if (!id || !app_goal(APP->state, id)) return;
    g_autofree char *own = g_strdup(id);
    if (G.dlg) adw_dialog_force_close(G.dlg);
    G.id = g_steal_pointer(&own);
    GtkWidget *hb;
    G.dlg = sheet_new("Meta", GROUND_GOAL, &G.body, &hb);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), w_button("Editar", "edit", "fin-white", edit_goal, NULL, NULL));
    g_signal_connect(G.dlg, "closed", G_CALLBACK(goal_closed_cb), NULL);
    goal_render();
    adw_dialog_present(G.dlg, GTK_WIDGET(APP->window));
}

/* ---------------------------------------------------------------- o lançamento de uma reserva */

typedef struct { AdwDialog *dlg; char *tx, *goal; } Move;
static void move_free(gpointer p) { Move *m = p; g_free(m->tx); g_free(m->goal); g_free(m); }

static void move_open_goal(gpointer p) {
    Move *m = p;
    g_autofree char *id = g_strdup(m->goal);
    adw_dialog_close(m->dlg);
    goal_sheet(id);
}

static void move_delete_ok(gpointer p) {
    Move *m = p;
    ops_delete_tx(APP->state, m->tx, FALSE);
    app_commit();
    app_toast("Lançamento excluído");
    adw_dialog_close(m->dlg);
}

static void move_delete(gpointer p) {
    Move *m = p;
    const Tx *t = app_tx(APP->state, m->tx);
    if (!t) return;
    g_autofree char *v = app_money(t->value);
    g_autofree char *msg = !app_goal(APP->state, m->goal) ? g_strdup("O saldo da conta volta ao que era antes deste lançamento.")
        : t->kind == KIND_EXPENSE ? g_strdup_printf("O valor guardado na meta diminui %s e volta para o saldo da conta.", v)
                                  : g_strdup_printf("O valor guardado na meta aumenta %s e sai de novo do saldo da conta.", v);
    dlg_confirm("Excluir lançamento", msg, "Excluir", TRUE, move_delete_ok, m, NULL);
}

void goal_move_sheet(const char *tx_id) {
    const Tx *t = app_tx(APP->state, tx_id);
    if (!t) return;
    const Goal *g = app_goal(APP->state, t->goal_id);
    const Account *a = app_account(APP->state, t->account_id);
    gboolean saved = t->kind == KIND_EXPENSE;
    Move *m = g_new0(Move, 1);
    m->tx = g_strdup(tx_id);
    m->goal = g_strdup(t->goal_id);
    GtkWidget *b;
    m->dlg = sheet_new(saved ? "Guardado na meta" : "Retirado da meta", GROUND_GOAL, &b, NULL);
    g_object_set_data_full(G_OBJECT(m->dlg), "move", m, move_free);
    char d[11];
    g_autofree char *v = app_money(t->value), *sub = g_strdup_printf("%s · %s · %s", g ? g->name : "Meta excluída", day_br(t->date, d), a ? a->name : "Conta");
    w_add(b, w_giant(saved ? "Saiu da conta" : "Voltou para a conta", v, sub, 56, TRUE));
    w_add(b, w_label_wrap(saved ? "Este valor saiu do saldo da conta para a meta. Não conta como despesa, nem nos limites ou no assistente."
                                : "Este valor voltou da meta para o saldo da conta. Não conta como receita.", "fin-sub"));
    if (g) {
        GtkWidget *o = w_button("Abrir a meta", "flag", "suggested-action", move_open_goal, m, NULL);
        gtk_widget_set_halign(o, GTK_ALIGN_CENTER);
        w_add(b, o);
    }
    GtkWidget *x = w_button("Excluir lançamento", NULL, "destructive-action", move_delete, m, NULL);
    gtk_widget_set_halign(x, GTK_ALIGN_CENTER);
    w_add(b, x);
    adw_dialog_present(m->dlg, GTK_WIDGET(APP->window));
}
