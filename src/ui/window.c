/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Janela principal, pensada para computador e notebook:
 * - barra lateral com as seis seções (Início, Lançamentos, Meu dinheiro, Resumo, Assistente, Ajustes)
 *   e o saldo sempre à vista;
 * - área de conteúdo com várias colunas, que se reorganiza conforme a largura da janela
 *   (em telas estreitas a barra lateral vira uma página e as colunas viram uma só);
 * - atalhos de teclado para as ações principais;
 * - bloqueio por PIN, avisos de vencimento e virada automática do dia.
 */
#include "app.h"
#include "pages.h"
#include "core/goals.h"
#include "core/features.h"
#include "core/autobackup.h"
#include "core/debts.h"
#include "ground.h"
#include "theme.h"
#include "widgets.h"
#include "core/backup.h"
#include <stdlib.h>
#include <string.h>

App *APP = NULL;

/* fundo de cada seção (docs/design/SALDO-GIGANTE.md) */
static const Ground GROUNDS[PAGE_COUNT] = {GROUND_BASE, GROUND_BLUE, GROUND_BLUE, GROUND_GREEN, GROUND_BASE, GROUND_BASE};

static const struct { const char *title; const char *icon; const char *icon_on; } PAGES[PAGE_COUNT] = {
    {"Início", "home", "home-fill"},
    {"Lançamentos", "swap-horiz", "swap-horiz-fill"},
    {"Meu dinheiro", "account-balance-wallet", "account-balance-wallet-fill"},
    {"Resumo", "pie-chart", "pie-chart-fill"},
    {"Assistente", "auto-awesome", "auto-awesome-fill"},
    {"Ajustes", "settings", "settings-fill"},
};

static struct {
    GtkWidget *root_stack;   /* "main" | "lock" | "problem" */
    AdwNavigationSplitView *split;
    GtkWidget *content_stack;
    GtkWidget *sidebar_list;
    GtkWidget *sidebar_total;
    GtkWidget *privacy_btn;
    GtkWidget *exp_btn, *inc_btn, *main_bar;
    GtkWidget *lock_btn;
    GtkWidget *nav_icons[PAGE_COUNT];
    GtkWidget *nav_labels[PAGE_COUNT];
    GtkWidget *brand_label, *sidebar_btn;
    GtkWidget *ground_side, *ground_main;
    guint timer;
} W;

/* ------------------------------------------------------------------ dados */

gboolean app_save(GError **error) {
    if (APP->problem) {
        g_set_error(error, STORE_ERROR, STORE_ERROR_UNREADABLE, "Os dados salvos não foram abertos; nada foi gravado.");
        return FALSE;
    }
    return store_save(APP->store, APP->state, error);
}

static void refresh_sidebar(void);
static void toggle_sidebar(void);

void app_refresh_page(PageId p) {
    APP->page_stale[p] = FALSE;
    if (APP->page_refresh[p]) APP->page_refresh[p]();
}

/* As páginas marcadas são refeitas uma a uma, com o app parado, para a troca de tela não esperar a montagem.
 * Com um diálogo aberto ou o app bloqueado, espera; quem abrir a página antes disso a refaz na hora. */
#define WARM_FIRST_MS 600
#define WARM_NEXT_MS 150
static guint warm_id;

static gboolean warm_next(gpointer u) {
    (void)u;
    warm_id = 0;
    if (!APP->window || !gtk_widget_get_mapped(GTK_WIDGET(APP->window))) return G_SOURCE_REMOVE;
    gboolean wait = APP->locked || adw_application_window_get_visible_dialog(ADW_APPLICATION_WINDOW(APP->window)) != NULL;
    int left = 0;
    for (int p = 0; p < PAGE_COUNT; p++) {
        if (!APP->page_stale[p]) continue;
        if (!wait && left == 0) app_refresh_page((PageId)p);
        left++;
    }
    if (wait ? left > 0 : left > 1) warm_id = g_timeout_add_full(G_PRIORITY_LOW, wait ? WARM_FIRST_MS : WARM_NEXT_MS, warm_next, NULL, NULL);
    return G_SOURCE_REMOVE;
}

static void warm_schedule(void) {
    if (warm_id) g_source_remove(warm_id);
    warm_id = g_timeout_add_full(G_PRIORITY_LOW, WARM_FIRST_MS, warm_next, NULL, NULL);
}

void app_refresh(void) {
    /* refaz só a página visível; as outras ficam marcadas e são refeitas logo depois (warm_next) ou ao abrir. Antes, cada salvamento
     * reconstruía as seis páginas (auditoria de 14/12/2026, desempenho). A medição de largura do CI precisa de todas. */
    gboolean all = g_getenv("FINAN_PLUS_WIDTH_REPORT") != NULL;
    for (int p = 0; p < PAGE_COUNT; p++) {
        if (all || (PageId)p == APP->page) app_refresh_page((PageId)p);
        else APP->page_stale[p] = TRUE;
    }
    refresh_sidebar();
    goal_sheet_refresh();
    if (!all) warm_schedule();
}

void app_commit(void) {
    g_autoptr(GError) e = NULL;
    if (!app_save(&e)) dlg_notice("Não foi possível salvar", e ? e->message : "Erro desconhecido ao gravar os dados.");
    app_refresh();
}

gboolean app_hidden(void) { return APP && APP->state && APP->state->privacy; }

MoneyFmt app_money_fmt(void) { return app_hidden() ? money_fmt_hidden : money_fmt; }

char *app_money(Cents c) { return app_money_fmt()(c); }

void app_toast(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    g_autofree char *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    AdwToast *t = adw_toast_new(msg);
    adw_toast_set_timeout(t, 3);
    adw_toast_overlay_add_toast(APP->toasts, t);
}

void filters_this_month(Filters *f) {
    Ym ym = day_ym(APP->today);
    f->from = ym_first(ym);
    f->to = ym_last(ym);
}

/* ------------------------------------------------------------------ navegação */

static void update_nav_icons(void) {
    for (int p = 0; p < PAGE_COUNT; p++) {
        g_autofree char *n = icon_name(p == (int)APP->page ? PAGES[p].icon_on : PAGES[p].icon);
        gtk_image_set_from_icon_name(GTK_IMAGE(W.nav_icons[p]), n);
    }
}

/* ---- relatório de largura mínima (CI): uma página larga demais corta a janela inteira */

static int min_width(GtkWidget *w) {
    int m = 0, n = 0;
    gtk_widget_measure(w, GTK_ORIENTATION_HORIZONTAL, -1, &m, &n, NULL, NULL);
    return m;
}

static void width_path(GtkWidget *w, int depth) {
    int m = min_width(w);
    g_autofree char *cls = NULL;
    g_auto(GStrv) cs = gtk_widget_get_css_classes(w);
    cls = cs ? g_strjoinv(".", cs) : g_strdup("");
    const char *text = GTK_IS_LABEL(w) ? gtk_label_get_text(GTK_LABEL(w)) : "";
    g_print("%*s%s.%s min=%d %s%s%s\n", depth * 2, "", G_OBJECT_TYPE_NAME(w), cls, m, *text ? "«" : "", text, *text ? "»" : "");
    if (depth > 40) return;
    /* desce pelos filhos que mais pedem largura (os dois maiores) */
    GtkWidget *best = NULL, *second = NULL;
    int bm = -1, sm = -1;
    for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) {
        if (!gtk_widget_get_visible(c)) continue;
        int cm = min_width(c);
        if (cm > bm) { second = best; sm = bm; best = c; bm = cm; }
        else if (cm > sm) { second = c; sm = cm; }
    }
    if (best && bm >= 200) width_path(best, depth + 1);
    if (second && sm >= 200 && depth < 14) width_path(second, depth + 1);
}

static gboolean width_report(gpointer u) {
    (void)u;
    for (int p = 0; p < PAGE_COUNT; p++) g_print("PAGINA %s min=%d\n", PAGES[p].title, min_width(APP->page_root[p]));
    int lim = atoi(g_getenv("FINAN_PLUS_WIDTH_REPORT")); /* um número maior que 1 troca o limite (janela estreita: 360) */
    for (int p = 0; p < PAGE_COUNT; p++) {
        if (min_width(APP->page_root[p]) < (lim > 1 ? lim : 700)) continue;
        g_print("== caminho da página %s\n", PAGES[p].title);
        width_path(APP->page_root[p], 0);
    }
    fflush(stdout);
    return G_SOURCE_REMOVE;
}

void app_show_page(PageId p) {
    /* Assistente oculto em Recursos do app: a página sai da lista e atalhos para ela levam ao Início */
    if (p == PAGE_ASSIST && APP->state && !feature_visible(APP->state, FEATURE_ASSISTANT)) p = PAGE_HOME;
    APP->page = p;
    if (APP->page_stale[p]) app_refresh_page(p);
    gtk_stack_set_visible_child(GTK_STACK(W.content_stack), APP->page_root[p]);
    /* o título aparece grande na própria página; aqui fica o nome da janela, para a lista de janelas e leitores de tela */
    g_autofree char *wt = g_strdup_printf("%s · Finan+", PAGES[p].title);
    gtk_window_set_title(APP->window, wt);
    fin_ground_set(W.ground_side, GROUNDS[p]);
    fin_ground_set(W.ground_main, GROUNDS[p]);
    GtkListBoxRow *row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(W.sidebar_list), (int)p);
    if (row && gtk_list_box_get_selected_row(GTK_LIST_BOX(W.sidebar_list)) != row)
        gtk_list_box_select_row(GTK_LIST_BOX(W.sidebar_list), row);
    adw_navigation_split_view_set_show_content(W.split, TRUE);
    update_nav_icons();
}

void app_open_moves(const char *query, Day from, Day to, int kind) {
    Filters *f = &APP->filters;
    g_free(f->query);
    f->query = g_strdup(query ? query : "");
    f->from = from;
    f->to = to;
    f->kind = kind;
    f->paid = -1;
    app_refresh_page(PAGE_MOVES);
    app_refresh_page(PAGE_REPORTS);
    app_show_page(PAGE_MOVES);
}

void app_open_moves_pending(void) {
    Filters *f = &APP->filters;
    g_free(f->query);
    f->query = g_strdup("");
    f->kind = -1;
    f->paid = 0;
    app_refresh_page(PAGE_MOVES);
    app_refresh_page(PAGE_REPORTS);
    app_show_page(PAGE_MOVES);
}

static void on_row_selected(GtkListBox *box, GtkListBoxRow *row, gpointer u) {
    (void)box; (void)u;
    if (!row) return;
    int i = gtk_list_box_row_get_index(row);
    if (i >= 0 && i < PAGE_COUNT && (PageId)i != APP->page) app_show_page((PageId)i);
    else adw_navigation_split_view_set_show_content(W.split, TRUE);
}

static void on_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer u) {
    (void)box; (void)u;
    int i = gtk_list_box_row_get_index(row);
    if (i >= 0 && i < PAGE_COUNT) app_show_page((PageId)i);
}

static void refresh_sidebar(void) {
    if (!W.sidebar_total) return;
    gboolean assist = feature_visible(APP->state, FEATURE_ASSISTANT);
    GtkListBoxRow *ar = gtk_list_box_get_row_at_index(GTK_LIST_BOX(W.sidebar_list), PAGE_ASSIST);
    if (ar) gtk_widget_set_visible(GTK_WIDGET(ar), assist);
    if (!assist && APP->page == PAGE_ASSIST) app_show_page(PAGE_HOME);
    w_clear(W.sidebar_total);
    /* contas fora do Saldo atual não entram; o previsto desconta o que falta guardar nas metas */
    g_autoptr(AppState) view = home_view(APP->state);
    Cents bal = current_balance(view);
    Cents fut = forecast_at(view, ym_last(day_ym(APP->today)), APP->today);
    w_add(W.sidebar_total, w_label("Saldo atual", "fin-muted caption"));
    w_add(W.sidebar_total, w_money(bal, bal < 0 ? "fin-money-mid fin-red" : "fin-money-mid"));
    char d[11];
    day_br(ym_last(day_ym(APP->today)), d);
    g_autofree char *fl = g_strdup_printf("Previsto em %.5s", d);
    GtkWidget *l = w_label(fl, "fin-muted caption");
    gtk_widget_set_margin_top(l, 8);
    w_add(W.sidebar_total, l);
    w_add(W.sidebar_total, w_money(fut, fut < 0 ? "fin-money-mid fin-red" : "fin-money-mid"));
    gtk_widget_set_tooltip_text(W.sidebar_total, app_hidden() ? "Valores ocultos (Ctrl+H para mostrar)" : NULL);
    g_autofree char *pi = icon_name(app_hidden() ? "visibility-off" : "visibility");
    gtk_button_set_icon_name(GTK_BUTTON(W.privacy_btn), pi);
    gtk_widget_set_tooltip_text(W.privacy_btn, app_hidden() ? "Mostrar valores (Ctrl+H)" : "Ocultar valores (Ctrl+H)");
    gtk_widget_set_visible(W.lock_btn, app_lock_enabled());
}

/* ------------------------------------------------------------------ layout responsivo */

static void on_width(int width) {
    Layout l = width < 720 ? LAYOUT_NARROW : width < 1080 ? LAYOUT_MEDIUM : width < 1400 ? LAYOUT_WIDE : LAYOUT_XWIDE;
    if (l == APP->layout) return;
    APP->layout = l;
    /* em janelas estreitas os botões do topo ficam só com o ícone */
    gboolean compact = l == LAYOUT_NARROW;
    adw_button_content_set_label(ADW_BUTTON_CONTENT(gtk_button_get_child(GTK_BUTTON(W.exp_btn))), compact ? "" : "Despesa");
    adw_button_content_set_label(ADW_BUTTON_CONTENT(gtk_button_get_child(GTK_BUTTON(W.inc_btn))), compact ? "" : "Receita");
    if (compact) gtk_widget_add_css_class(W.main_bar, "compact");
    else gtk_widget_remove_css_class(W.main_bar, "compact");
    app_refresh();
}

void app_apply_density(void) {
    if (!APP->window) return;
    GtkWidget *w = GTK_WIDGET(APP->window);
    gtk_widget_remove_css_class(w, "fin-compact");
    gtk_widget_remove_css_class(w, "fin-comfy");
    if (APP->prefs->density == DENSITY_COMPACT) gtk_widget_add_css_class(w, "fin-compact");
    else if (APP->prefs->density == DENSITY_COMFY) gtk_widget_add_css_class(w, "fin-comfy");
}

/* ------------------------------------------------------------------ bloqueio */

gboolean app_lock_enabled(void) { return prefs_has_pin(APP->prefs); }

void app_lock(void) {
    if (!app_lock_enabled() || APP->problem) return;
    /* fecha seletores de arquivo abertos (backup, CSV, PDF, restaurar) */
    g_cancellable_cancel(APP->files);
    g_object_unref(APP->files);
    APP->files = g_cancellable_new();
    APP->locked = TRUE;
    lock_page_reset();
    gtk_stack_set_visible_child_name(GTK_STACK(W.root_stack), "lock");
    /* fecha diálogos abertos para não deixar dados à mostra */
    AdwDialog *d;
    while ((d = adw_application_window_get_visible_dialog(ADW_APPLICATION_WINDOW(APP->window)))) adw_dialog_force_close(d);
}

void app_unlocked(void) {
    APP->locked = FALSE;
    pin_reset_fails(APP->prefs);
    APP->inactive_since = 0;
    gtk_stack_set_visible_child_name(GTK_STACK(W.root_stack), "main");
    app_refresh();
}

/* ------------------------------------------------------------------ ações */

static void act(GSimpleAction *a, GVariant *p, gpointer u);

static void new_expense(void) { if (!APP->locked) editor_tx(KIND_EXPENSE, NULL); }
static void new_income(void) { if (!APP->locked) editor_tx(KIND_INCOME, NULL); }

static void toggle_privacy(void) {
    APP->state->privacy = !APP->state->privacy;
    app_commit();
    app_toast(APP->state->privacy ? "Valores ocultos" : "Valores visíveis");
}

static void act(GSimpleAction *a, GVariant *p, gpointer u) {
    (void)p; (void)u;
    const char *n = g_action_get_name(G_ACTION(a));
    if (APP->locked && strcmp(n, "quit") != 0 && strcmp(n, "about") != 0) return;
    if (APP->problem && strcmp(n, "quit") != 0 && strcmp(n, "about") != 0 && strcmp(n, "shortcuts") != 0) return;
    /* com um diálogo aberto, os atalhos globais esperam (evita abrir um editor por cima do outro) */
    if (adw_application_window_get_visible_dialog(ADW_APPLICATION_WINDOW(APP->window)) && strcmp(n, "quit") != 0) return;
    if (!strcmp(n, "new-expense")) new_expense();
    else if (!strcmp(n, "new-income")) new_income();
    else if (!strcmp(n, "new-goal")) { if (feature_visible(APP->state, FEATURE_GOALS)) editor_goal(NULL); }
    else if (!strcmp(n, "page-home")) app_show_page(PAGE_HOME);
    else if (!strcmp(n, "page-moves")) app_show_page(PAGE_MOVES);
    else if (!strcmp(n, "page-money")) app_show_page(PAGE_MONEY);
    else if (!strcmp(n, "page-reports")) app_show_page(PAGE_REPORTS);
    else if (!strcmp(n, "page-assist")) app_show_page(PAGE_ASSIST);
    else if (!strcmp(n, "page-settings")) app_show_page(PAGE_SETTINGS);
    else if (!strcmp(n, "search")) { app_show_page(PAGE_MOVES); page_moves_focus_search(); }
    else if (!strcmp(n, "ask")) { if (feature_visible(APP->state, FEATURE_ASSISTANT)) { app_show_page(PAGE_ASSIST); page_assist_focus_question(); } }
    else if (!strcmp(n, "privacy")) toggle_privacy();
    else if (!strcmp(n, "lock")) app_lock();
    else if (!strcmp(n, "pdf")) report_pdf_dialog(APP->filters.from, APP->filters.to);
    else if (!strcmp(n, "csv")) data_export_csv();
    else if (!strcmp(n, "backup")) data_export_backup();
    else if (!strcmp(n, "restore")) data_restore_backup();
    else if (!strcmp(n, "shortcuts")) show_shortcuts();
    else if (!strcmp(n, "about")) show_about();
    else if (!strcmp(n, "quit")) gtk_window_close(APP->window);
    else if (!strcmp(n, "sidebar")) toggle_sidebar();
}

static void install_actions(GtkApplication *app) {
    static const struct { const char *name; const char *accels[3]; } A[] = {
        {"new-expense", {"<Control>n", NULL}}, {"new-income", {"<Control><Shift>n", NULL}}, {"new-goal", {"<Control>m", NULL}},
        {"page-home", {"<Control>1", NULL}}, {"page-moves", {"<Control>2", NULL}}, {"page-money", {"<Control>3", NULL}},
        {"page-reports", {"<Control>4", NULL}}, {"page-assist", {"<Control>5", NULL}}, {"page-settings", {"<Control>6", "<Control>comma", NULL}},
        {"search", {"<Control>f", NULL}}, {"ask", {"<Control>k", NULL}}, {"privacy", {"<Control>h", NULL}},
        {"lock", {"<Control>l", NULL}}, {"pdf", {"<Control>p", NULL}}, {"csv", {"<Control>e", NULL}},
        {"backup", {"<Control>s", NULL}}, {"restore", {"<Control>o", NULL}}, {"shortcuts", {"<Control>question", NULL}},
        {"about", {NULL}}, {"quit", {"<Control>q", NULL}}, {"sidebar", {"<Control>b", NULL}},
    };
    for (guint i = 0; i < G_N_ELEMENTS(A); i++) {
        GSimpleAction *sa = g_simple_action_new(A[i].name, NULL);
        g_signal_connect(sa, "activate", G_CALLBACK(act), NULL);
        g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(sa));
        g_object_unref(sa);
        g_autofree char *full = g_strdup_printf("app.%s", A[i].name);
        if (A[i].accels[0]) gtk_application_set_accels_for_action(app, full, A[i].accels);
    }
}

/* ------------------------------------------------------------------ relógio: dia, bloqueio e avisos */

#define EXTERNAL_GRACE (5 * 60 * G_USEC_PER_SEC)

void app_external_begin(void) { APP->external_until = g_get_monotonic_time() + EXTERNAL_GRACE; }
void app_external_end(void) { APP->external_until = 0; }

/* Bloqueio automático (Ajustes › Privacidade, guardado só neste computador), como no app Android 1.1.1:
 * "Imediatamente" bloqueia ao sair da janela; N minutos, depois de N minutos fora dela; "Só ao abrir o app"
 * nunca bloqueia sozinho. O seletor de arquivos aberto pelo próprio app tem 5 minutos de tolerância. */
static gboolean should_auto_lock(void) {
    int mode = APP->prefs->auto_lock;
    if (APP->locked || !app_lock_enabled() || mode == AUTOLOCK_ON_OPEN || APP->inactive_since <= 0) return FALSE;
    gint64 now = g_get_monotonic_time();
    gint64 limit = (gint64)MAX(mode, 0) * 60 * G_USEC_PER_SEC;
    if (now < APP->external_until) limit = MAX(limit, EXTERNAL_GRACE);
    return now - APP->inactive_since >= limit;
}

static gboolean tick(gpointer u) {
    (void)u;
    Day t = day_today();
    if (t != APP->today) {
        /* virou o dia: saldos previstos, faturas, "Em atraso", resumo e recorrências do mês novo */
        Ym old = day_ym(APP->today);
        /* Lançamentos estava no mês corrente: acompanha a virada do mês */
        if (day_ym(t) != old && APP->filters.from == ym_first(old) && APP->filters.to == ym_last(old)) {
            APP->filters.from = ym_first(day_ym(t));
            APP->filters.to = ym_last(day_ym(t));
        }
        APP->today = t;
        if (generate_recurring(APP->state, t) > 0) app_commit();
        else app_refresh();
    }
    /* bloqueio automático: janela sem foco (ou minimizada) pelo tempo escolhido */
    if (should_auto_lock()) app_lock();
    notify_check(FALSE);
    if (!APP->problem) app_auto_backup(FALSE);
    return G_SOURCE_CONTINUE;
}

/* ---------------------------------------------------------------- backup automático (BACKUP-AUTOMATICO.md) */

typedef struct { AppState *state; char *dir; char *password; int keep; Day today; gboolean force; } AutoJob;
static void auto_job_free(AutoJob *j) {
    app_state_free(j->state);
    g_free(j->dir);
    if (j->password) { memset(j->password, 0, strlen(j->password)); g_free(j->password); }
    g_free(j);
}

static void auto_backup_thread(GTask *task, gpointer src, gpointer data, GCancellable *c) {
    (void)src; (void)c;
    AutoJob *j = data;
    GError *e = NULL;
    char *name = autobackup_write(j->state, j->dir, j->password, j->keep, j->today, APP_VERSION, &e);
    if (name) g_task_return_pointer(task, name, g_free);
    else g_task_return_error(task, e);
}

static gboolean auto_running = FALSE;

static void auto_backup_done(GObject *src, GAsyncResult *res, gpointer u) {
    (void)src; (void)u;
    auto_running = FALSE;
    AutoJob *j = g_task_get_task_data(G_TASK(res));
    gboolean force = j->force;
    g_autoptr(GError) e = NULL;
    g_autofree char *name = g_task_propagate_pointer(G_TASK(res), &e);
    Prefs *p = APP->prefs;
    if (name) {
        p->auto_backup_last = g_get_real_time();
        g_free(p->auto_backup_file); p->auto_backup_file = g_strdup(name);
        g_free(p->auto_backup_error); p->auto_backup_error = g_strdup("");
        if (force) app_toast("Backup automático feito: %s", name);
    } else {
        g_free(p->auto_backup_error); p->auto_backup_error = g_strdup(e ? e->message : "Falha desconhecida.");
        /* tenta de novo daqui a uma hora (o erro fica em Ajustes › Dados) */
        p->auto_backup_last = g_get_real_time() - (gint64)23 * 3600 * G_USEC_PER_SEC;
        if (force) dlg_notice("Backup automático não foi feito", p->auto_backup_error);
    }
    prefs_save(p, NULL);
    app_refresh_page(PAGE_SETTINGS);
}

/* Uma cópia por dia enquanto o app está aberto (e logo ao abrir). [force]: "Fazer agora". Nunca copia quando os
 * dados não puderam ser lidos (a tela de problema), para não substituir as cópias boas. */
void app_auto_backup(gboolean force) {
    Prefs *p = APP->prefs;
    if (APP->problem || auto_running || !p->auto_backup_dir || !*p->auto_backup_dir) return;
    if (!force && p->auto_backup_last > 0) {
        g_autoptr(GDateTime) last = g_date_time_new_from_unix_local(p->auto_backup_last / G_USEC_PER_SEC);
        Day ld = day_from_ymd(g_date_time_get_year(last), g_date_time_get_month(last), g_date_time_get_day_of_month(last));
        gint64 age = g_get_real_time() - p->auto_backup_last;
        /* uma por dia; depois de um erro, de novo só depois de uma hora */
        if (ld == APP->today || age < (gint64)3600 * G_USEC_PER_SEC) return;
    }
    char *pw = store_auto_backup_password(APP->store);
    if (!pw) {
        g_free(p->auto_backup_error);
        p->auto_backup_error = g_strdup("A senha do backup não pôde ser lida neste computador. Defina a senha de novo.");
        p->auto_backup_last = g_get_real_time() - (gint64)23 * 3600 * G_USEC_PER_SEC;
        prefs_save(p, NULL);
        if (force) dlg_notice("Backup automático não foi feito", p->auto_backup_error);
        return;
    }
    AutoJob *j = g_new0(AutoJob, 1);
    j->state = app_state_copy(APP->state);
    j->dir = g_strdup(p->auto_backup_dir);
    j->password = pw;
    j->keep = p->auto_backup_keep;
    j->today = APP->today;
    j->force = force;
    auto_running = TRUE;
    GTask *t = g_task_new(NULL, NULL, auto_backup_done, NULL);
    g_task_set_task_data(t, j, (GDestroyNotify)auto_job_free);
    g_task_run_in_thread(t, auto_backup_thread);
    g_object_unref(t);
}

static void on_active(GObject *win, GParamSpec *ps, gpointer u) {
    (void)ps; (void)u;
    if (gtk_window_is_active(GTK_WINDOW(win))) {
        /* voltou para a janela: confere o bloqueio automático antes de mostrar os dados */
        if (should_auto_lock()) app_lock();
        APP->inactive_since = 0;
        APP->external_until = 0;
        tick(NULL);
    } else if (!APP->inactive_since) APP->inactive_since = g_get_monotonic_time();
}

static gboolean on_close(GtkWindow *win, gpointer u) {
    (void)u;
    int w = 0, h = 0;
    gtk_window_get_default_size(win, &w, &h);
    APP->prefs->window_maximized = gtk_window_is_maximized(win);
    if (!APP->prefs->window_maximized && w > 0 && h > 0) {
        APP->prefs->window_width = w;
        APP->prefs->window_height = h;
    }
    prefs_save(APP->prefs, NULL);
    if (W.timer) g_source_remove(W.timer);
    if (warm_id) g_source_remove(warm_id);
    warm_id = 0;
    W.timer = 0;
    return FALSE;
}

/* ------------------------------------------------------------------ problema ao abrir os dados */

static void problem_quarantine(GtkButton *b, gpointer u) {
    (void)b; (void)u;
    g_autoptr(GError) e = NULL;
    g_autofree char *moved = store_quarantine(APP->store, &e);
    if (!moved) { dlg_notice("Não foi possível mover o arquivo", e->message); return; }
    app_state_free(APP->state);
    APP->state = app_state_new();
    APP->problem = FALSE;
    app_save(NULL);
    gtk_stack_set_visible_child_name(GTK_STACK(W.root_stack), "main");
    app_refresh();
    g_autofree char *msg = g_strdup_printf("O arquivo antigo foi guardado em:\n%s\n\nNada foi apagado. Se você tiver um backup JSON, "
                                           "restaure em Ajustes › Dados.", moved);
    dlg_notice("Começando do zero", msg);
}

static void problem_quit(GtkButton *b, gpointer u) { (void)b; (void)u; gtk_window_close(APP->window); }

/* "Tentar de novo": abre o armazenamento outra vez (ex.: depois de desbloquear o chaveiro) */
static void problem_retry(GtkButton *b, gpointer u) {
    (void)b; (void)u;
    g_autoptr(GError) e = NULL;
    Store *st = store_open(NULL, &e);
    if (!st) { dlg_notice("Ainda não foi possível abrir", e ? e->message : "Falha desconhecida."); return; }
    AppState *s = NULL;
    if (!e) {
        Dropped dr = {0};
        s = store_load(st, &dr, &e);
    }
    if (e) {
        store_free(st);
        dlg_notice("Ainda não foi possível abrir", e->message);
        return;
    }
    store_free(APP->store);
    APP->store = st;
    app_state_free(APP->state);
    APP->state = s ? s : app_state_new();
    APP->problem = FALSE;
    if (generate_recurring(APP->state, APP->today) > 0) app_save(NULL);
    theme_apply(APP->state->theme);
    gtk_stack_set_visible_child_name(GTK_STACK(W.root_stack), "main");
    if (app_lock_enabled()) app_lock();
    app_refresh();
    notify_check(FALSE);
    app_toast("Dados abertos");
}

static GtkWidget *problem_page(const char *message, gboolean keyring) {
    GtkWidget *sp = adw_status_page_new();
    adw_status_page_set_icon_name(ADW_STATUS_PAGE(sp), "fin-warning-symbolic");
    adw_status_page_set_title(ADW_STATUS_PAGE(sp), keyring ? "O chaveiro do sistema não respondeu" : "Não foi possível abrir seus dados");
    g_autofree char *desc = keyring
        ? g_strdup_printf("%s\n\nSeus dados estão intactos. Desbloqueie o chaveiro (ou saia e entre de novo na sessão) e "
                          "toque em Tentar de novo.", message)
        : g_strdup_printf("%s\n\nIsso acontece se o chaveiro do sistema foi apagado ou trocado, ou se o arquivo foi "
                          "danificado. Se o chaveiro estava bloqueado, desbloqueie e toque em Tentar de novo. Se não, você "
                          "pode guardar o arquivo à parte (nada é apagado) e começar do zero, restaurando depois um backup JSON.",
                          message);
    adw_status_page_set_description(ADW_STATUS_PAGE(sp), desc);
    GtkWidget *col = w_vbox(12);
    gtk_widget_set_halign(col, GTK_ALIGN_CENTER);
    GtkWidget *box = w_hbox(12);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    GtkWidget *q = gtk_button_new_with_label("Sair");
    gtk_widget_add_css_class(q, "pill");
    g_signal_connect(q, "clicked", G_CALLBACK(problem_quit), NULL);
    GtkWidget *retry = gtk_button_new_with_label("Tentar de novo");
    gtk_widget_add_css_class(retry, "pill");
    gtk_widget_add_css_class(retry, "suggested-action");
    g_signal_connect(retry, "clicked", G_CALLBACK(problem_retry), NULL);
    w_add(box, q);
    w_add(box, retry);
    w_add(col, box);
    /* começar do zero fica como opção secundária: com o chaveiro fora do ar, quase nunca é o que a pessoa quer */
    GtkWidget *ok = gtk_button_new_with_label("Guardar o arquivo à parte e começar do zero");
    gtk_widget_add_css_class(ok, "flat");
    gtk_widget_add_css_class(ok, "destructive-action");
    g_signal_connect(ok, "clicked", G_CALLBACK(problem_quarantine), NULL);
    w_add(col, ok);
    adw_status_page_set_child(ADW_STATUS_PAGE(sp), col);
    gtk_widget_grab_focus(retry);
    return sp;
}

/* ------------------------------------------------------------------ construção da janela */

/* barra lateral recolhida: só os ícones (com a dica de cada um), sem o nome e sem o saldo; a página ganha o espaço */
static void apply_sidebar(void) {
    gboolean c = APP->prefs->sidebar_compact;
    for (int p = 0; p < PAGE_COUNT; p++) {
        gtk_widget_set_visible(W.nav_labels[p], !c);
        gtk_widget_set_halign(gtk_widget_get_parent(W.nav_labels[p]), c ? GTK_ALIGN_CENTER : GTK_ALIGN_FILL);
    }
    gtk_widget_set_visible(W.brand_label, !c);
    gtk_widget_set_visible(W.sidebar_total, !c);
    /* o logo também sai: na faixa estreita só cabe o botão */
    gtk_widget_set_visible(gtk_widget_get_parent(W.brand_label), !c);
    adw_navigation_split_view_set_min_sidebar_width(W.split, c ? 76 : 248);
    adw_navigation_split_view_set_max_sidebar_width(W.split, c ? 76 : 248);
    gtk_widget_set_tooltip_text(W.sidebar_btn, c ? "Mostrar a barra lateral (Ctrl+B)" : "Recolher a barra lateral (Ctrl+B)");
    gtk_accessible_update_property(GTK_ACCESSIBLE(W.sidebar_btn), GTK_ACCESSIBLE_PROPERTY_LABEL,
                                   c ? "Mostrar a barra lateral" : "Recolher a barra lateral", -1);
    if (c) gtk_widget_add_css_class(W.sidebar_list, "fin-rail");
    else gtk_widget_remove_css_class(W.sidebar_list, "fin-rail");
}

static void toggle_sidebar(void) {
    if (!W.sidebar_btn) return;
    APP->prefs->sidebar_compact = !APP->prefs->sidebar_compact;
    prefs_save(APP->prefs, NULL);
    apply_sidebar();
}

static GtkWidget *build_sidebar(void) {
    GtkWidget *tv = adw_toolbar_view_new();
    GtkWidget *hb = adw_header_bar_new();
    gtk_widget_add_css_class(hb, "fin-side-bar");
    GtkWidget *brand = w_hbox(10);
    GtkWidget *logo = gtk_image_new_from_icon_name(APP_ID);
    gtk_image_set_pixel_size(GTK_IMAGE(logo), 30);
    w_add(brand, logo);
    W.brand_label = w_label("Finan+", "fin-brand");
    w_add(brand, W.brand_label);
    adw_header_bar_set_show_title(ADW_HEADER_BAR(hb), FALSE);
    /* menu hambúrguer: recolhe a barra lateral até ficar só com os ícones (Ctrl+B) */
    W.sidebar_btn = gtk_button_new_from_icon_name("fin-menu-symbolic");
    gtk_widget_add_css_class(W.sidebar_btn, "flat");
    g_signal_connect(W.sidebar_btn, "clicked", G_CALLBACK(toggle_sidebar), NULL);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), W.sidebar_btn);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), brand);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), hb);

    GtkWidget *box = w_vbox(0);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "navigation-sidebar");
    gtk_accessible_update_property(GTK_ACCESSIBLE(list), GTK_ACCESSIBLE_PROPERTY_LABEL, "Seções", -1);
    static const char *const keys[PAGE_COUNT] = {"Ctrl+1", "Ctrl+2", "Ctrl+3", "Ctrl+4", "Ctrl+5", "Ctrl+6"};
    for (int p = 0; p < PAGE_COUNT; p++) {
        GtkWidget *row = w_hbox(14);
        W.nav_icons[p] = w_icon(PAGES[p].icon, 20);
        w_add(row, W.nav_icons[p]);
        W.nav_labels[p] = w_label(PAGES[p].title, NULL);
        w_add(row, W.nav_labels[p]);
        gtk_list_box_append(GTK_LIST_BOX(list), row);
        GtkWidget *r = gtk_widget_get_parent(row);
        g_autofree char *tip = g_strdup_printf("%s (%s)", PAGES[p].title, keys[p]);
        gtk_widget_set_tooltip_text(r, tip);
    }
    g_signal_connect(list, "row-selected", G_CALLBACK(on_row_selected), NULL);
    g_signal_connect(list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    W.sidebar_list = list;
    gtk_widget_set_vexpand(list, TRUE);
    w_add(box, list);
    W.sidebar_total = w_vbox(2);
    gtk_widget_add_css_class(W.sidebar_total, "fin-sidebar-total");
    w_add(box, W.sidebar_total);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), box);
    W.ground_side = fin_ground_new(tv, GROUND_SIDE, GROUND_BASE);
    return W.ground_side;
}

static GtkWidget *build_menu_button(void) {
    GMenu *m = g_menu_new();
    GMenu *s1 = g_menu_new();
    g_menu_append(s1, "Nova despesa", "app.new-expense");
    g_menu_append(s1, "Nova receita", "app.new-income");
    g_menu_append(s1, "Nova meta", "app.new-goal");
    GMenu *s2 = g_menu_new();
    g_menu_append(s2, "Relatório em PDF…", "app.pdf");
    g_menu_append(s2, "Exportar CSV…", "app.csv");
    g_menu_append(s2, "Salvar backup JSON…", "app.backup");
    g_menu_append(s2, "Restaurar backup…", "app.restore");
    GMenu *s3 = g_menu_new();
    g_menu_append(s3, "Atalhos de teclado", "app.shortcuts");
    g_menu_append(s3, "Sobre o Finan+", "app.about");
    g_menu_append_section(m, NULL, G_MENU_MODEL(s1));
    g_menu_append_section(m, NULL, G_MENU_MODEL(s2));
    g_menu_append_section(m, NULL, G_MENU_MODEL(s3));
    GtkWidget *mb = gtk_menu_button_new();
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(mb), "fin-more-horiz-symbolic");
    gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(mb), G_MENU_MODEL(m));
    gtk_menu_button_set_primary(GTK_MENU_BUTTON(mb), TRUE);
    gtk_widget_set_tooltip_text(mb, "Menu principal (F10)");
    g_object_unref(m); g_object_unref(s1); g_object_unref(s2); g_object_unref(s3);
    return mb;
}

static void do_action(gpointer name) { g_action_group_activate_action(G_ACTION_GROUP(APP->gapp), name, NULL); }

static GtkWidget *build_content(void) {
    GtkWidget *tv = adw_toolbar_view_new();
    GtkWidget *hb = adw_header_bar_new();
    gtk_widget_add_css_class(hb, "fin-main-bar");
    W.main_bar = hb;
    adw_header_bar_set_show_title(ADW_HEADER_BAR(hb), FALSE);

    GtkWidget *exp = w_button("Despesa", "arrow-downward", "suggested-action fin-top", do_action, "new-expense", NULL);
    gtk_widget_set_tooltip_text(exp, "Nova despesa (Ctrl+N)");
    GtkWidget *inc = w_button("Receita", "arrow-upward", "fin-white fin-top", do_action, "new-income", NULL);
    gtk_widget_set_tooltip_text(inc, "Nova receita (Ctrl+Shift+N)");
    GtkWidget *add = w_hbox(10);
    gtk_widget_set_valign(add, GTK_ALIGN_CENTER);
    w_add(add, exp);
    w_add(add, inc);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), add);
    W.exp_btn = exp;
    W.inc_btn = inc;

    GtkWidget *tools = w_hbox(0);
    gtk_widget_add_css_class(tools, "fin-toolpill");
    gtk_widget_set_valign(tools, GTK_ALIGN_CENTER);
    GtkWidget *search = w_button(NULL, "search", "flat", do_action, "search", NULL);
    gtk_widget_set_tooltip_text(search, "Buscar lançamentos (Ctrl+F)");
    w_add(tools, search);
    W.privacy_btn = w_button(NULL, "visibility", "flat", do_action, "privacy", NULL);
    w_add(tools, W.privacy_btn);
    W.lock_btn = w_button(NULL, "lock", "flat", do_action, "lock", NULL);
    gtk_widget_set_tooltip_text(W.lock_btn, "Bloquear agora (Ctrl+L)");
    w_add(tools, W.lock_btn);
    w_add(tools, build_menu_button());
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb), tools);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), hb);

    W.content_stack = gtk_stack_new();
    /* cada página mede só a si mesma: uma página larga não pode alargar (e cortar) as outras */
    gtk_stack_set_hhomogeneous(GTK_STACK(W.content_stack), FALSE);
    gtk_stack_set_transition_type(GTK_STACK(W.content_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(W.content_stack), W_FADE_MS);
    GtkWidget *(*makers[PAGE_COUNT])(void) = {page_home_new, page_moves_new, page_money_new, page_reports_new, page_assist_new, page_settings_new};
    void (*refreshers[PAGE_COUNT])(void) = {page_home_refresh, page_moves_refresh, page_money_refresh, page_reports_refresh, page_assist_refresh,
                                            page_settings_refresh};
    for (int p = 0; p < PAGE_COUNT; p++) {
        APP->page_root[p] = makers[p]();
        APP->page_refresh[p] = refreshers[p];
        gtk_stack_add_child(GTK_STACK(W.content_stack), APP->page_root[p]);
    }
    GtkWidget *bin = fin_width_bin_new(W.content_stack, on_width);
    gtk_widget_add_css_class(bin, "fin-content");
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), bin);
    W.ground_main = fin_ground_new(tv, GROUND_MAIN, GROUND_BASE);
    return W.ground_main;
}

static GtkWidget *build_window(GtkApplication *app) {
    GtkWidget *win = adw_application_window_new(app);
    APP->window = GTK_WINDOW(win);
    gtk_window_set_title(GTK_WINDOW(win), "Finan+");
    gtk_window_set_icon_name(GTK_WINDOW(win), APP_ID);
    gtk_window_set_default_size(GTK_WINDOW(win), MAX(APP->prefs->window_width, 360), MAX(APP->prefs->window_height, 480));
    gtk_widget_set_size_request(win, 360, 480);
    if (APP->prefs->window_maximized) gtk_window_maximize(GTK_WINDOW(win));

    GtkWidget *split = adw_navigation_split_view_new();
    W.split = ADW_NAVIGATION_SPLIT_VIEW(split);
    AdwNavigationPage *side = adw_navigation_page_new(build_sidebar(), "Finan+");
    AdwNavigationPage *content = adw_navigation_page_new(build_content(), "Finan+");
    adw_navigation_split_view_set_sidebar(W.split, side);
    adw_navigation_split_view_set_content(W.split, content);
    adw_navigation_split_view_set_min_sidebar_width(W.split, 248);
    adw_navigation_split_view_set_max_sidebar_width(W.split, 248);
    apply_sidebar();

    /* janela estreita: a barra lateral vira uma página */
    AdwBreakpoint *bp = adw_breakpoint_new(adw_breakpoint_condition_parse("max-width: 720sp"));
    GValue v = G_VALUE_INIT;
    g_value_init(&v, G_TYPE_BOOLEAN);
    g_value_set_boolean(&v, TRUE);
    adw_breakpoint_add_setter(bp, G_OBJECT(split), "collapsed", &v);
    g_value_unset(&v);
    adw_application_window_add_breakpoint(ADW_APPLICATION_WINDOW(win), bp);

    W.root_stack = gtk_stack_new();
    gtk_stack_add_named(GTK_STACK(W.root_stack), split, "main");
    gtk_stack_add_named(GTK_STACK(W.root_stack), fin_ground_new(lock_page_new(), GROUND_FULL, GROUND_BASE), "lock");
    GtkWidget *overlay = adw_toast_overlay_new();
    APP->toasts = ADW_TOAST_OVERLAY(overlay);
    adw_toast_overlay_set_child(APP->toasts, W.root_stack);
    adw_application_window_set_content(ADW_APPLICATION_WINDOW(win), overlay);

    g_signal_connect(win, "notify::is-active", G_CALLBACK(on_active), NULL);
    g_signal_connect(win, "close-request", G_CALLBACK(on_close), NULL);
    return win;
}

/* ------------------------------------------------------------------ inicialização */

static void on_dark_changed(AdwStyleManager *sm, GParamSpec *p, gpointer u) {
    (void)sm; (void)p; (void)u;
    if (APP->state->theme == THEME_AUTO) { theme_apply(THEME_AUTO); app_refresh(); }
}

static Dictionary *load_dictionary(void) {
    g_autoptr(GBytes) b = g_resources_lookup_data("/com/finanplus/FinanPlus/dicionario.txt", 0, NULL);
    if (!b) return dictionary_parse("");
    gsize n;
    const char *data = g_bytes_get_data(b, &n);
    g_autofree char *text = g_strndup(data, n);
    return dictionary_parse(text);
}

void app_activate(GtkApplication *gapp) {
    if (APP && APP->window) { gtk_window_present(APP->window); return; }
    APP = g_new0(App, 1);
    APP->gapp = ADW_APPLICATION(gapp);
    APP->today = day_today();
    APP->prefs = prefs_load(NULL);
    APP->dict = load_dictionary();
    APP->filters.kind = -1;
    APP->filters.paid = -1;
    APP->filters.query = g_strdup("");
    filters_this_month(&APP->filters);
    APP->layout = LAYOUT_WIDE;
    APP->moves_view = MOVES_LIST;
    APP->cal_ym = YM_NONE;
    APP->cal_day = DAY_NONE;
    APP->files = g_cancellable_new();

    gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(gdk_display_get_default()), "/com/finanplus/FinanPlus/icons");

    g_autoptr(GError) e = NULL;
    APP->store = store_open(NULL, &e);
    char *problem = NULL;
    gboolean keyring_down = FALSE;
    if (!APP->store) {
        dlg_notice("Erro ao iniciar", e ? e->message : "Falha desconhecida.");
        return;
    }
    if (e) { problem = g_strdup(e->message); keyring_down = g_error_matches(e, STORE_ERROR, STORE_ERROR_KEYRING_UNAVAILABLE); }
    g_clear_error(&e);
    if (!problem) {
        Dropped dr = {0};
        APP->state = store_load(APP->store, &dr, &e);
        if (e) problem = g_strdup(e->message);
    }
    if (!APP->state) APP->state = app_state_new();
    /* 1.2.0: o bloqueio automático saiu dos dados (que vão para o backup) e ficou só neste computador.
     * Migração única, como no Android: o antigo "Desativado" vira "Imediatamente". */
    if (!problem && !APP->prefs->auto_lock_set) {
        APP->prefs->auto_lock = APP->state->auto_lock > 0 ? APP->state->auto_lock : AUTOLOCK_IMMEDIATE;
        APP->prefs->auto_lock_set = TRUE;
        prefs_save(APP->prefs, NULL);
    }
    if (!problem && generate_recurring(APP->state, APP->today) > 0) app_save(NULL);
    /* uma vez por computador: cartão e limite especial saem das categorias e Empréstimo vira Dívidas (Android 1.11) */
    if (!problem && !APP->prefs->cats_migrated) {
        if (categories_migrate(APP->state)) app_save(NULL);
        APP->prefs->cats_migrated = TRUE;
        prefs_save(APP->prefs, NULL);
    }

    install_actions(gapp);
    theme_apply(APP->state->theme);
    g_signal_connect(adw_style_manager_get_default(), "notify::dark", G_CALLBACK(on_dark_changed), NULL);

    GtkWidget *win = build_window(gapp);
    app_apply_density();
    if (problem) {
        APP->problem = TRUE;
        GtkWidget *pbox = w_vbox(0);
        GtkWidget *phb = adw_header_bar_new(); /* botões da janela também na tela de problema */
        adw_header_bar_set_show_title(ADW_HEADER_BAR(phb), FALSE);
        gtk_widget_add_css_class(phb, "flat");
        w_add(pbox, phb);
        GtkWidget *pp = problem_page(problem, keyring_down);
        gtk_widget_set_vexpand(pp, TRUE);
        w_add(pbox, pp);
        gtk_stack_add_named(GTK_STACK(W.root_stack), fin_ground_new(pbox, GROUND_FULL, GROUND_BASE), "problem");
        gtk_stack_set_visible_child_name(GTK_STACK(W.root_stack), "problem");
        g_free(problem);
    } else if (app_lock_enabled()) {
        app_lock();
    }
    app_show_page(PAGE_HOME);
    /* FINAN_PLUS_START_PAGE=0..5 abre direto numa seção (usado para capturas de tela da documentação) */
    const char *sp = g_getenv("FINAN_PLUS_START_PAGE");
    if (sp && *sp) app_show_page((PageId)CLAMP(atoi(sp), 0, PAGE_COUNT - 1));
    /* FINAN_PLUS_START_VIEW=calendario abre Lançamentos no calendário (também só para capturas) */
    const char *sv = g_getenv("FINAN_PLUS_START_VIEW");
    if (sv && !strcmp(sv, "calendario")) APP->moves_view = MOVES_CALENDAR;
    app_refresh();
    gtk_window_present(GTK_WINDOW(win));
    W.timer = g_timeout_add_seconds(20, tick, NULL);
    if (!problem) notify_check(FALSE);
    if (!problem) app_auto_backup(FALSE);
    notify_autostart_refresh();
    /* FINAN_PLUS_WIDTH_REPORT=1: mede a largura mínima de cada página e mostra o que a força (só para o CI) */
    if (g_getenv("FINAN_PLUS_WIDTH_REPORT")) g_timeout_add_seconds(3, width_report, NULL);
}
