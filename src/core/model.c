/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "model.h"
#include <string.h>

const int AUTOLOCK_OPTIONS[5] = {0, 1, 5, 15, 30};
const char *const DEFAULT_EXPENSE[8] = {"Alimentação", "Transporte", "Moradia", "Saúde", "Lazer", "Educação", "Dívidas", "Outros"};
const char *const DEFAULT_INCOME[4] = {"Salário", "Extra", "Investimentos", "Outros"};

const char *kind_json(Kind k) { return k == KIND_INCOME ? "income" : "expense"; }

gboolean kind_parse(const char *s, Kind *out) {
    if (!s) return FALSE;
    if (strcmp(s, "income") == 0) { *out = KIND_INCOME; return TRUE; }
    if (strcmp(s, "expense") == 0) { *out = KIND_EXPENSE; return TRUE; }
    return FALSE;
}

static const char *const THEME_JSON[THEME_COUNT] = {
    "auto", "light", "oledGray", "lavanda", "lavandaOled", "salvia", "salviaOled", "pessego", "pessegoOled", "ceu", "ceuOled",
};
static const char *const THEME_LABEL[THEME_COUNT] = {
    "Sistema", "Claro", "OLED Cinza", "Lavanda", "Lavanda OLED", "Sálvia", "Sálvia OLED",
    "Pêssego", "Pêssego OLED", "Céu e manteiga", "Céu e manteiga OLED",
};

const char *theme_json(ThemeId t) { return THEME_JSON[t]; }
const char *theme_label(ThemeId t) { return THEME_LABEL[t]; }

ThemeId theme_parse(const char *s) {
    if (!s) return THEME_AUTO;
    if (strcmp(s, "dark") == 0) return THEME_OLED; /* nome antigo do PWA */
    /* Gruvbox, Gruvbox OLED, Tokyo Night e Nord saíram (como no Android): eram escuros, viram OLED Cinza */
    static const char *const OLD_DARK[] = {"gruvbox", "gruvboxOled", "tokyo", "nord"};
    for (guint i = 0; i < G_N_ELEMENTS(OLD_DARK); i++) if (strcmp(s, OLD_DARK[i]) == 0) return THEME_OLED;
    /* o Material You saiu (como no Android 1.6): vira Claro, o tema mais parecido, e não Sistema,
     * que poderia deixar a janela escura de repente */
    if (strcmp(s, "materialBlue") == 0) return THEME_LIGHT;
    for (int i = 0; i < THEME_COUNT; i++) if (strcmp(s, THEME_JSON[i]) == 0) return (ThemeId)i;
    return THEME_AUTO;
}

static char *dup0(const char *s) { return g_strdup(s ? s : ""); }

void tx_set_str(char **field, const char *v) {
    char *n = dup0(v);
    g_free(*field);
    *field = n;
}

Tx *tx_new(const char *id, Kind kind, Cents value, Day date, const char *desc, const char *category,
           gboolean paid, const char *account_id, const char *card_id) {
    Tx *t = g_new0(Tx, 1);
    t->id = dup0(id);
    t->kind = kind;
    t->value = value;
    t->date = date;
    t->desc = dup0(desc);
    t->category = dup0(category);
    t->paid = paid;
    t->account_id = dup0(account_id);
    t->card_id = dup0(card_id);
    t->card_payment = dup0("");
    t->recurring_id = dup0("");
    t->group_id = dup0("");
    t->goal_id = dup0("");
    t->transfer_id = dup0("");
    t->note = dup0("");
    t->scheduled_date = DAY_NONE;
    t->invoice = YM_NONE;
    return t;
}

Tx *tx_copy(const Tx *s) {
    Tx *t = tx_new(s->id, s->kind, s->value, s->date, s->desc, s->category, s->paid, s->account_id, s->card_id);
    tx_set_str(&t->card_payment, s->card_payment);
    tx_set_str(&t->recurring_id, s->recurring_id);
    tx_set_str(&t->group_id, s->group_id);
    t->parcel_n = s->parcel_n;
    t->parcel_total = s->parcel_total;
    t->scheduled_date = s->scheduled_date;
    tx_set_str(&t->goal_id, s->goal_id);
    tx_set_str(&t->transfer_id, s->transfer_id);
    tx_set_str(&t->note, s->note);
    t->invoice = s->invoice;
    return t;
}

void tx_free(Tx *t) {
    if (!t) return;
    g_free(t->id); g_free(t->desc); g_free(t->category); g_free(t->account_id);
    g_free(t->card_id); g_free(t->card_payment); g_free(t->recurring_id); g_free(t->group_id);
    g_free(t->goal_id); g_free(t->transfer_id); g_free(t->note);
    g_free(t);
}

Account *account_new(const char *id, const char *name, Cents initial) {
    Account *a = g_new0(Account, 1);
    a->id = dup0(id); a->name = dup0(name); a->initial = initial; a->in_total = TRUE;
    return a;
}
void account_free(Account *a) { if (!a) return; g_free(a->id); g_free(a->name); g_free(a); }

Card *card_new(const char *id, const char *name, Cents limit, int close, int due) {
    Card *c = g_new0(Card, 1);
    c->id = dup0(id); c->name = dup0(name); c->limit = limit; c->close = close; c->due = due;
    return c;
}
void card_free(Card *c) { if (!c) return; g_free(c->id); g_free(c->name); g_free(c); }

Goal *goal_new(const char *id, const char *name, Cents target, Cents saved, Day deadline, Cents monthly) {
    Goal *g = g_new0(Goal, 1);
    g->id = dup0(id); g->name = dup0(name); g->target = target; g->saved = saved; g->deadline = deadline; g->monthly = monthly;
    g->account = dup0(NULL);
    g->marks = g_array_new(FALSE, FALSE, sizeof(GoalMark));
    g->closed = g_array_new(FALSE, FALSE, sizeof(Ym));
    return g;
}

Goal *goal_copy(const Goal *o) {
    Goal *g = goal_new(o->id, o->name, o->target, o->saved, o->deadline, o->monthly);
    tx_set_str(&g->account, o->account);
    g->outside = o->outside;
    g_array_append_vals(g->marks, o->marks->data, o->marks->len);
    g_array_append_vals(g->closed, o->closed->data, o->closed->len);
    return g;
}

void goal_free(Goal *g) {
    if (!g) return;
    g_free(g->id); g_free(g->name); g_free(g->account);
    g_array_unref(g->marks);
    g_array_unref(g->closed);
    g_free(g);
}

Cents goal_mark(const Goal *g, Ym ym) {
    for (guint i = 0; i < g->marks->len; i++) if (g_array_index(g->marks, GoalMark, i).ym == ym) return g_array_index(g->marks, GoalMark, i).value;
    return 0;
}

void goal_set_mark(Goal *g, Ym ym, Cents value) {
    guint i = 0;
    while (i < g->marks->len && g_array_index(g->marks, GoalMark, i).ym < ym) i++;
    gboolean has = i < g->marks->len && g_array_index(g->marks, GoalMark, i).ym == ym;
    if (value <= 0) { if (has) g_array_remove_index(g->marks, i); return; }
    if (has) { g_array_index(g->marks, GoalMark, i).value = value; return; }
    GoalMark m = {ym, value};
    g_array_insert_val(g->marks, i, m);
}

gboolean goal_closed(const Goal *g, Ym ym) {
    for (guint i = 0; i < g->closed->len; i++) if (g_array_index(g->closed, Ym, i) == ym) return TRUE;
    return FALSE;
}

void goal_set_closed(Goal *g, Ym ym, gboolean closed) {
    guint i = 0;
    while (i < g->closed->len && g_array_index(g->closed, Ym, i) < ym) i++;
    gboolean has = i < g->closed->len && g_array_index(g->closed, Ym, i) == ym;
    if (has && !closed) g_array_remove_index(g->closed, i);
    else if (!has && closed) g_array_insert_val(g->closed, i, ym);
}

Simulation *simulation_new(const char *id, const char *name, Cents start, Cents per, int months, Cents target, Day created, gboolean buy) {
    Simulation *x = g_new0(Simulation, 1);
    x->id = dup0(id); x->name = dup0(name); x->start = start; x->per = per; x->months = months; x->target = target;
    x->created = created; x->buy = buy;
    return x;
}
void simulation_free(Simulation *x) { if (!x) return; g_free(x->id); g_free(x->name); g_free(x); }

Recurring *recurring_new(const char *id, Kind kind, const char *desc, Cents value, const char *category,
                         const char *account_id, const char *card_id, int day, gboolean active, Day start, Ym last) {
    Recurring *r = g_new0(Recurring, 1);
    r->id = dup0(id); r->kind = kind; r->desc = dup0(desc); r->value = value; r->category = dup0(category);
    r->account_id = dup0(account_id); r->card_id = dup0(card_id); r->day = day; r->active = active;
    r->start = start; r->last = last;
    return r;
}
void recurring_free(Recurring *r) {
    if (!r) return;
    g_free(r->id); g_free(r->desc); g_free(r->category); g_free(r->account_id); g_free(r->card_id); g_free(r);
}

Limit *limit_new(const char *category, Cents value) {
    Limit *l = g_new0(Limit, 1);
    l->category = dup0(category); l->value = value;
    return l;
}
void limit_free(Limit *l) { if (!l) return; g_free(l->category); g_free(l); }

AppState *app_state_new_empty(void) {
    AppState *s = g_new0(AppState, 1);
    s->txs = g_ptr_array_new_with_free_func((GDestroyNotify)tx_free);
    s->goals = g_ptr_array_new_with_free_func((GDestroyNotify)goal_free);
    s->accounts = g_ptr_array_new_with_free_func((GDestroyNotify)account_free);
    s->cards = g_ptr_array_new_with_free_func((GDestroyNotify)card_free);
    s->recurring = g_ptr_array_new_with_free_func((GDestroyNotify)recurring_free);
    s->cats[KIND_INCOME] = g_ptr_array_new_with_free_func(g_free);
    s->cats[KIND_EXPENSE] = g_ptr_array_new_with_free_func(g_free);
    s->limits = g_ptr_array_new_with_free_func((GDestroyNotify)limit_free);
    s->theme = THEME_AUTO;
    s->shared = g_ptr_array_new_with_free_func((GDestroyNotify)shared_expense_free);
    s->hidden_features = g_ptr_array_new_with_free_func(g_free);
    s->sims = g_ptr_array_new_with_free_func((GDestroyNotify)simulation_free);
    return s;
}

SharedPerson *shared_person_new(const char *id, const char *name, Cents share) {
    SharedPerson *p = g_new0(SharedPerson, 1);
    p->id = g_strdup(id);
    p->name = g_strdup(name);
    p->share = share;
    return p;
}

static void shared_person_free(SharedPerson *p) { if (p) { g_free(p->id); g_free(p->name); g_free(p); } }

SharedPayment *shared_payment_new(const char *id, const char *person_id, Cents value, Day date) {
    SharedPayment *p = g_new0(SharedPayment, 1);
    p->id = g_strdup(id);
    p->person_id = g_strdup(person_id);
    p->value = value;
    p->date = date;
    return p;
}

static void shared_payment_free(SharedPayment *p) { if (p) { g_free(p->id); g_free(p->person_id); g_free(p); } }

SharedExpense *shared_expense_new(const char *id, const char *name, Cents total, Day date, const char *payer_id, SplitMode split) {
    SharedExpense *e = g_new0(SharedExpense, 1);
    e->id = g_strdup(id);
    e->name = g_strdup(name);
    e->total = total;
    e->date = date;
    e->payer_id = g_strdup(payer_id);
    e->split = split;
    e->note = g_strdup("");
    e->receipt = g_strdup("");
    e->receipt_type = g_strdup("");
    e->people = g_ptr_array_new_with_free_func((GDestroyNotify)shared_person_free);
    e->payments = g_ptr_array_new_with_free_func((GDestroyNotify)shared_payment_free);
    return e;
}

SharedExpense *shared_expense_copy(const SharedExpense *o) {
    SharedExpense *e = shared_expense_new(o->id, o->name, o->total, o->date, o->payer_id, o->split);
    g_free(e->note); e->note = g_strdup(o->note);
    g_free(e->receipt); e->receipt = g_strdup(o->receipt);
    g_free(e->receipt_type); e->receipt_type = g_strdup(o->receipt_type);
    for (guint i = 0; i < o->people->len; i++) {
        SharedPerson *p = o->people->pdata[i];
        g_ptr_array_add(e->people, shared_person_new(p->id, p->name, p->share));
    }
    for (guint i = 0; i < o->payments->len; i++) {
        SharedPayment *p = o->payments->pdata[i];
        g_ptr_array_add(e->payments, shared_payment_new(p->id, p->person_id, p->value, p->date));
    }
    return e;
}

void shared_expense_free(SharedExpense *e) {
    if (!e) return;
    g_free(e->id); g_free(e->name); g_free(e->payer_id); g_free(e->note); g_free(e->receipt); g_free(e->receipt_type);
    g_ptr_array_unref(e->people);
    g_ptr_array_unref(e->payments);
    g_free(e);
}

AppState *app_state_new(void) {
    AppState *s = app_state_new_empty();
    g_ptr_array_add(s->accounts, account_new(MAIN_ACCOUNT, "Conta principal", 0));
    for (guint i = 0; i < G_N_ELEMENTS(DEFAULT_EXPENSE); i++) g_ptr_array_add(s->cats[KIND_EXPENSE], g_strdup(DEFAULT_EXPENSE[i]));
    for (guint i = 0; i < G_N_ELEMENTS(DEFAULT_INCOME); i++) g_ptr_array_add(s->cats[KIND_INCOME], g_strdup(DEFAULT_INCOME[i]));
    return s;
}

AppState *app_state_copy(const AppState *o) {
    AppState *s = app_state_new_empty();
    for (guint i = 0; i < o->txs->len; i++) g_ptr_array_add(s->txs, tx_copy(o->txs->pdata[i]));
    for (guint i = 0; i < o->goals->len; i++) {
        g_ptr_array_add(s->goals, goal_copy(o->goals->pdata[i]));
    }
    for (guint i = 0; i < o->accounts->len; i++) {
        Account *a = o->accounts->pdata[i];
        Account *n = account_new(a->id, a->name, a->initial);
        n->in_total = a->in_total;
        g_ptr_array_add(s->accounts, n);
    }
    for (guint i = 0; i < o->cards->len; i++) {
        Card *c = o->cards->pdata[i];
        g_ptr_array_add(s->cards, card_new(c->id, c->name, c->limit, c->close, c->due));
    }
    for (guint i = 0; i < o->recurring->len; i++) {
        Recurring *r = o->recurring->pdata[i];
        g_ptr_array_add(s->recurring, recurring_new(r->id, r->kind, r->desc, r->value, r->category, r->account_id,
                                                    r->card_id, r->day, r->active, r->start, r->last));
    }
    for (int k = 0; k < 2; k++)
        for (guint i = 0; i < o->cats[k]->len; i++) g_ptr_array_add(s->cats[k], g_strdup(o->cats[k]->pdata[i]));
    for (guint i = 0; i < o->limits->len; i++) {
        Limit *l = o->limits->pdata[i];
        g_ptr_array_add(s->limits, limit_new(l->category, l->value));
    }
    s->privacy = o->privacy;
    s->auto_lock = o->auto_lock;
    s->theme = o->theme;
    for (guint i = 0; i < o->shared->len; i++) g_ptr_array_add(s->shared, shared_expense_copy(o->shared->pdata[i]));
    for (guint i = 0; i < o->hidden_features->len; i++) g_ptr_array_add(s->hidden_features, g_strdup(o->hidden_features->pdata[i]));
    for (guint i = 0; i < o->sims->len; i++) {
        const Simulation *x = o->sims->pdata[i];
        g_ptr_array_add(s->sims, simulation_new(x->id, x->name, x->start, x->per, x->months, x->target, x->created, x->buy));
    }
    return s;
}

void app_state_free(AppState *s) {
    if (!s) return;
    g_ptr_array_unref(s->txs);
    g_ptr_array_unref(s->goals);
    g_ptr_array_unref(s->accounts);
    g_ptr_array_unref(s->cards);
    g_ptr_array_unref(s->recurring);
    g_ptr_array_unref(s->cats[0]);
    g_ptr_array_unref(s->cats[1]);
    g_ptr_array_unref(s->limits);
    g_ptr_array_unref(s->hidden_features);
    g_ptr_array_unref(s->shared);
    g_ptr_array_unref(s->sims);
    g_free(s);
}

#define FIND_BY_ID(arr, T)                                            \
    if (!id) return NULL;                                             \
    for (guint i = 0; i < (arr)->len; i++) {                          \
        T *x = (arr)->pdata[i];                                       \
        if (strcmp(x->id, id) == 0) return x;                         \
    }                                                                 \
    return NULL;

Account *app_account(const AppState *s, const char *id) { FIND_BY_ID(s->accounts, Account) }
Card *app_card(const AppState *s, const char *id) { FIND_BY_ID(s->cards, Card) }
Tx *app_tx(const AppState *s, const char *id) { FIND_BY_ID(s->txs, Tx) }
Goal *app_goal(const AppState *s, const char *id) { FIND_BY_ID(s->goals, Goal) }
Recurring *app_recurring(const AppState *s, const char *id) { FIND_BY_ID(s->recurring, Recurring) }

Simulation *app_simulation(const AppState *s, const char *id) { FIND_BY_ID(s->sims, Simulation) }

gboolean app_limit(const AppState *s, const char *cat, Cents *out) {
    for (guint i = 0; i < s->limits->len; i++) {
        Limit *l = s->limits->pdata[i];
        if (strcmp(l->category, cat) == 0) { if (out) *out = l->value; return TRUE; }
    }
    return FALSE;
}

gboolean app_has_category(const AppState *s, Kind k, const char *name) {
    for (guint i = 0; i < s->cats[k]->len; i++) if (strcmp(s->cats[k]->pdata[i], name) == 0) return TRUE;
    return FALSE;
}

const char *app_first_category(const AppState *s, Kind k) {
    return s->cats[k]->len ? s->cats[k]->pdata[0] : "Outros";
}

char *ids_new(void) {
    static guint64 seq = 0;
    G_LOCK_DEFINE_STATIC(ids);
    G_LOCK(ids);
    guint64 n = seq++;
    G_UNLOCK(ids);
    guint64 parts[3] = {(guint64)(g_get_real_time() / 1000), n, (guint64)g_random_int_range(0, 1 << 20)};
    GString *out = g_string_new(NULL);
    for (int p = 0; p < 3; p++) {
        char tmp[16];
        int i = 0;
        guint64 v = parts[p];
        do { tmp[i++] = "0123456789abcdefghijklmnopqrstuvwxyz"[v % 36]; v /= 36; } while (v && i < 15);
        while (i) g_string_append_c(out, tmp[--i]);
    }
    return g_string_free(out, FALSE);
}

char *str_clean(const char *s, int max) {
    g_autofree char *t = g_strstrip(g_strdup(s ? s : ""));
    if (!g_utf8_validate(t, -1, NULL)) {
        g_autofree char *v = g_utf8_make_valid(t, -1);
        g_free(t);
        t = g_strdup(v);
    }
    if (g_utf8_strlen(t, -1) <= max) return g_steal_pointer(&t);
    return g_utf8_substring(t, 0, max);
}

gboolean str_same_ci(const char *a, const char *b) {
    g_autofree char *x = g_utf8_strdown(a, -1);
    g_autofree char *y = g_utf8_strdown(b, -1);
    return strcmp(x, y) == 0;
}

/* ------------------------------------------------------------------ limites */

AppCounts app_counts(const AppState *s) {
    AppCounts c = {s->txs->len, s->accounts->len, s->cards->len, s->recurring->len, s->goals->len, {s->cats[0]->len, s->cats[1]->len}, s->sims->len};
    return c;
}

const char *app_growth_error(AppCounts a, AppCounts b) {
#define GREW(x, max) (b.x > (max) && b.x > a.x)
    if (GREW(txs, LIMIT_TXS)) return "Limite de 50.000 lançamentos atingido.";
    if (GREW(accounts, LIMIT_ACCOUNTS)) return "Limite de 100 contas atingido.";
    if (GREW(cards, LIMIT_CARDS)) return "Limite de 100 cartões atingido.";
    if (GREW(recurring, LIMIT_RECURRING)) return "Limite de 1.000 recorrências atingido.";
    if (GREW(goals, LIMIT_GOALS)) return "Limite de 1.000 metas atingido.";
    if (GREW(sims, LIMIT_SIMS)) return "Limite de 200 simulações salvas atingido.";
    if (GREW(cats[0], LIMIT_CATEGORIES) || GREW(cats[1], LIMIT_CATEGORIES)) return "Limite de 500 categorias atingido.";
#undef GREW
    return NULL;
}

/* soma com parada antecipada: nada passa de MONEY_SAFE_TOTAL, então não há estouro */
static gboolean add_abs(Cents *total, Cents v) {
    Cents a = v < 0 ? -v : v;
    if (v == G_MININT64 || a > MONEY_MAX_ABS) return FALSE;
    *total += a;
    return *total <= MONEY_SAFE_TOTAL;
}

gboolean app_money_fits(const AppState *s, Cents minus, Cents plus) {
    Cents t = 0;
    for (guint i = 0; i < s->txs->len; i++) if (!add_abs(&t, ((Tx *)s->txs->pdata[i])->value)) return FALSE;
    for (guint i = 0; i < s->accounts->len; i++) if (!add_abs(&t, ((Account *)s->accounts->pdata[i])->initial)) return FALSE;
    for (guint i = 0; i < s->cards->len; i++) if (!add_abs(&t, ((Card *)s->cards->pdata[i])->limit)) return FALSE;
    for (guint i = 0; i < s->goals->len; i++) {
        Goal *g = s->goals->pdata[i];
        if (!add_abs(&t, g->target) || !add_abs(&t, g->saved) || !add_abs(&t, g->monthly)) return FALSE;
    }
    for (guint i = 0; i < s->sims->len; i++) {
        const Simulation *x = s->sims->pdata[i];
        if (!add_abs(&t, x->target) || !add_abs(&t, x->per) || !add_abs(&t, x->start)) return FALSE;
    }
    for (guint i = 0; i < s->recurring->len; i++) if (!add_abs(&t, ((Recurring *)s->recurring->pdata[i])->value)) return FALSE;
    for (guint i = 0; i < s->limits->len; i++) if (!add_abs(&t, ((Limit *)s->limits->pdata[i])->value)) return FALSE;
    Cents m = minus < 0 ? -minus : minus, pl = plus < 0 ? -plus : plus;
    t = t > m ? t - m : 0;
    return pl <= MONEY_SAFE_TOTAL && t + pl <= MONEY_SAFE_TOTAL;
}
