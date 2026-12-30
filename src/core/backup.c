/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "backup.h"
#include "shared.h"
#include <json-glib/json-glib.h>
#include <math.h>
#include <string.h>

G_DEFINE_QUARK(finan-backup-error-quark, backup_error)

/* ------------------------------------------------------------------ leitura de valores soltos */

static gboolean is_value(JsonNode *n, GType t) {
    return n && JSON_NODE_HOLDS_VALUE(n) && json_node_get_value_type(n) == t;
}

static char *num_to_string(double d) {
    if (d == floor(d) && fabs(d) < 1e15) return g_strdup_printf("%" G_GINT64_FORMAT, (gint64)d);
    /* menor representação que volta ao mesmo número (como Double.toString do Kotlin) */
    static const char *const FMT[] = {"%.1g", "%.2g", "%.3g", "%.4g", "%.5g", "%.6g", "%.7g", "%.8g", "%.9g",
                                      "%.10g", "%.11g", "%.12g", "%.13g", "%.14g", "%.15g", "%.16g", "%.17g"};
    char buf[G_ASCII_DTOSTR_BUF_SIZE];
    for (guint i = 0; i < G_N_ELEMENTS(FMT); i++) {
        g_ascii_formatd(buf, sizeof buf, FMT[i], d);
        if (g_ascii_strtod(buf, NULL) == d) break;
    }
    return g_strdup(buf);
}

/* texto do campo (string ou número), aparado e limitado a [max] caracteres */
static char *jstr(JsonNode *n, int max) {
    g_autofree char *raw = NULL;
    if (is_value(n, G_TYPE_STRING)) raw = g_strdup(json_node_get_string(n));
    else if (is_value(n, G_TYPE_INT64)) raw = g_strdup_printf("%" G_GINT64_FORMAT, json_node_get_int(n));
    else if (is_value(n, G_TYPE_DOUBLE)) raw = num_to_string(json_node_get_double(n));
    else raw = g_strdup("");
    return str_clean(raw, max);
}

static gboolean jnum(JsonNode *n, double *out) {
    if (is_value(n, G_TYPE_INT64)) { *out = (double)json_node_get_int(n); return TRUE; }
    if (is_value(n, G_TYPE_DOUBLE)) { *out = json_node_get_double(n); return isfinite(*out); }
    if (is_value(n, G_TYPE_BOOLEAN)) { *out = json_node_get_boolean(n) ? 1 : 0; return TRUE; }
    if (is_value(n, G_TYPE_STRING)) {
        g_autofree char *t = g_strstrip(g_strdup(json_node_get_string(n)));
        if (!*t) return FALSE;
        char *end = NULL;
        double d = g_ascii_strtod(t, &end);
        if (!end || *end || !isfinite(d)) return FALSE;
        *out = d;
        return TRUE;
    }
    return FALSE;
}

/* Maior valor aceito: 13 dígitos de reais, o mesmo limite da digitação (somas maiores estouravam e trocavam de sinal). */
#define MAX_ABS_REAIS 9999999999999.99

/* Dinheiro do backup: número ou texto numérico; booleano não vale (true virava R$ 1,00) e valor acima do limite vira 0. */
/* O texto do número vira centavos direto (money_from_decimal), sem multiplicar ponto flutuante:
 * 1.005 dá R$ 1,01, como no Android e no Finan+ web. */
static Cents jcents(JsonNode *n) {
    Cents c = 0;
    g_autofree char *txt = NULL;
    if (is_value(n, G_TYPE_INT64)) txt = g_strdup_printf("%" G_GINT64_FORMAT, json_node_get_int(n));
    else if (is_value(n, G_TYPE_DOUBLE)) { double d = json_node_get_double(n); if (!isfinite(d) || fabs(d) > MAX_ABS_REAIS) return 0; txt = num_to_string(d); }
    else if (is_value(n, G_TYPE_STRING)) {
        double d;
        if (!jnum(n, &d)) return 0;
        txt = g_strdup(json_node_get_string(n));
    } else return 0;
    return money_from_decimal(txt, &c) ? c : 0;
}

static int jint_in(JsonNode *n, int a, int b, int def) {
    double d;
    if (!jnum(n, &d)) return def;
    double r = floor(d + 0.5);
    if (r < a || r > b) return def;
    return (int)r;
}

static gboolean jis_false(JsonNode *n) { return is_value(n, G_TYPE_BOOLEAN) && !json_node_get_boolean(n); }
static gboolean jis_true(JsonNode *n) { return is_value(n, G_TYPE_BOOLEAN) && json_node_get_boolean(n); }

static gboolean id_ok(const char *s) {
    size_t n = strlen(s);
    if (n < 1 || n > 48) return FALSE;
    for (const char *p = s; *p; p++)
        if (!g_ascii_isalnum(*p) && *p != '_' && *p != '.' && *p != '-') return FALSE;
    return TRUE;
}

static char *jsafe_id(JsonNode *n) {
    g_autofree char *s = NULL;
    if (is_value(n, G_TYPE_STRING)) s = g_strdup(json_node_get_string(n));
    else if (is_value(n, G_TYPE_INT64)) s = g_strdup_printf("%" G_GINT64_FORMAT, json_node_get_int(n));
    else if (is_value(n, G_TYPE_DOUBLE)) s = num_to_string(json_node_get_double(n));
    else return g_strdup("");
    return id_ok(s) ? g_steal_pointer(&s) : g_strdup("");
}

static Day jdate(JsonNode *n) {
    Day d;
    if (is_value(n, G_TYPE_STRING) && day_parse_iso(json_node_get_string(n), &d)) return d;
    return DAY_NONE;
}

static Ym jym(JsonNode *n) {
    Ym y;
    if (is_value(n, G_TYPE_STRING) && ym_parse_iso(json_node_get_string(n), &y)) return y;
    return YM_NONE;
}

static JsonObject *jobj(JsonNode *n) { return n && JSON_NODE_HOLDS_OBJECT(n) ? json_node_get_object(n) : NULL; }
static JsonArray *jarr(JsonNode *n) { return n && JSON_NODE_HOLDS_ARRAY(n) ? json_node_get_array(n) : NULL; }
static JsonNode *mem(JsonObject *o, const char *k) { return o && json_object_has_member(o, k) ? json_object_get_member(o, k) : NULL; }

/* Rejeita aninhamento excessivo antes de entregar o texto ao leitor de JSON. */
static gboolean depth_ok(const char *text, gsize len, int max) {
    int depth = 0;
    gboolean in_str = FALSE, esc = FALSE;
    for (gsize i = 0; i < len; i++) {
        char c = text[i];
        if (in_str) {
            if (esc) esc = FALSE;
            else if (c == '\\') esc = TRUE;
            else if (c == '"') in_str = FALSE;
            continue;
        }
        if (c == '"') in_str = TRUE;
        else if (c == '{' || c == '[') { if (++depth > max) return FALSE; }
        else if (c == '}' || c == ']') depth--;
    }
    return TRUE;
}

typedef struct {
    GHashTable *used;
} Ctx;

static char *id_for(Ctx *c, JsonNode *n) {
    char *id = jsafe_id(n);
    if (!*id || g_hash_table_contains(c->used, id)) { g_free(id); id = ids_new(); }
    g_hash_table_add(c->used, g_strdup(id));
    return id;
}

/* ------------------------------------------------------------------ normalização */

static gboolean too_many(JsonArray *a, guint max) { return a && json_array_get_length(a) > max; }

/* Anotação limpa, como no Android (Tx.cleanNote) e no web: quebras do Windows viram \n, sem espaços nas pontas,
 * até NOTE_MAX caracteres. */
static char *jnote(JsonNode *n) {
    if (!is_value(n, G_TYPE_STRING)) return g_strdup("");
    const char *raw = json_node_get_string(n);
    GString *g = g_string_new(NULL);
    for (const char *p = raw; *p; p++) {
        if (*p == '\r') { g_string_append_c(g, '\n'); if (p[1] == '\n') p++; }
        else g_string_append_c(g, *p);
    }
    char *s = g_strstrip(g_string_free(g, FALSE));
    if (g_utf8_strlen(s, -1) > NOTE_MAX) {
        char *cut = g_utf8_substring(s, 0, NOTE_MAX);
        g_free(s);
        s = g_strchomp(cut);
    }
    return s;
}

/* recursos que podem ser ocultados (Android Features.kt); ids desconhecidos são ignorados */
static const char *const FEATURE_IDS[] = {
    "metas", "limites", "recorrencias", "dividas", "cartoes", "compartilhadas", "assistente", "calendario", "simulador", "rede",
};
static SharedExpense *read_shared(Ctx *c, JsonObject *o) {
    if (!o) return NULL;
    g_autofree char *name = jstr(mem(o, "name"), SHARED_NAME_MAX);
    Cents total = jcents(mem(o, "total"));
    Day date = jdate(mem(o, "date"));
    JsonArray *pa = jarr(mem(o, "people"));
    if (!*name || total <= 0 || date == DAY_NONE || !pa) return NULL;
    g_autoptr(GHashTable) idmap = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    SharedExpense *e = shared_expense_new("", name, total, date, "", SPLIT_EQUAL);
    Cents sum = 0;
    for (guint i = 0; i < MIN(json_array_get_length(pa), (guint)SHARED_PEOPLE_MAX); i++) {
        JsonObject *p = jobj(json_array_get_element(pa, i));
        if (!p) { shared_expense_free(e); return NULL; }
        g_autofree char *pn = jstr(mem(p, "name"), SHARED_PERSON_MAX);
        Cents share = jcents(mem(p, "share"));
        if (!*pn || share < 0) { shared_expense_free(e); return NULL; }
        g_autofree char *raw = jstr(mem(p, "id"), 48);
        g_autofree char *id = id_for(c, mem(p, "id"));
        if (!g_hash_table_contains(idmap, raw)) g_hash_table_insert(idmap, g_strdup(raw), g_strdup(id));
        g_ptr_array_add(e->people, shared_person_new(id, pn, share));
        sum += share;
    }
    g_autofree char *payer_raw = jstr(mem(o, "payer"), 48);
    const char *payer = g_hash_table_lookup(idmap, payer_raw);
    if (e->people->len < 2 || sum != total || !payer) { shared_expense_free(e); return NULL; }
    g_free(e->payer_id);
    e->payer_id = g_strdup(payer);
    g_free(e->id);
    e->id = id_for(c, mem(o, "id"));
    g_autofree char *split = jstr(mem(o, "split"), 10);
    e->split = strcmp(split, "custom") == 0 ? SPLIT_CUSTOM : SPLIT_EQUAL;
    g_free(e->note);
    e->note = jstr(mem(o, "note"), SHARED_NOTE_MAX);
    g_autofree char *rc = jsafe_id(mem(o, "receipt"));
    if (*rc) {
        g_free(e->receipt); e->receipt = g_strdup(rc);
        g_free(e->receipt_type); e->receipt_type = jstr(mem(o, "receiptType"), 60);
    }
    /* quanto cada um ainda pode devolver */
    g_autoptr(GHashTable) left = g_hash_table_new(g_str_hash, g_str_equal);
    for (guint i = 0; i < e->people->len; i++) {
        SharedPerson *p = e->people->pdata[i];
        Cents *v = g_new(Cents, 1);
        *v = strcmp(p->id, e->payer_id) == 0 ? 0 : p->share;
        g_hash_table_insert(left, p->id, v);
    }
    JsonArray *pays = jarr(mem(o, "payments"));
    for (guint i = 0; pays && i < MIN(json_array_get_length(pays), (guint)SHARED_PAYMENTS_MAX); i++) {
        JsonObject *p = jobj(json_array_get_element(pays, i));
        if (!p) continue;
        g_autofree char *praw = jstr(mem(p, "person"), 48);
        const char *pid = g_hash_table_lookup(idmap, praw);
        Cents v = jcents(mem(p, "value"));
        Day pd = jdate(mem(p, "date"));
        Cents *max = pid ? g_hash_table_lookup(left, pid) : NULL;
        if (!max || pd == DAY_NONE || v <= 0 || v > *max) continue;
        *max -= v;
        g_autofree char *id = id_for(c, mem(p, "id"));
        g_ptr_array_add(e->payments, shared_payment_new(id, pid, v, pd));
    }
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, left);
    while (g_hash_table_iter_next(&it, &k, &v)) g_free(v);
    return e;
}

static gboolean feature_known(const char *id) {
    for (guint i = 0; i < G_N_ELEMENTS(FEATURE_IDS); i++) if (strcmp(FEATURE_IDS[i], id) == 0) return TRUE;
    return FALSE;
}

/* Transferência só vale como par: dois lados realizados, de contas diferentes, mesmo valor e dia, uma entrada e uma
 * saída (Android Transfers.sanitize). Um lado sozinho ou um par que não combina vira receita ou despesa comum. */
static void sanitize_transfers(GPtrArray *txs) {
    GHashTable *groups = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, (GDestroyNotify)g_ptr_array_unref);
    for (guint i = 0; i < txs->len; i++) {
        Tx *t = txs->pdata[i];
        if (!tx_is_transfer(t)) continue;
        GPtrArray *g = g_hash_table_lookup(groups, t->transfer_id);
        if (!g) { g = g_ptr_array_new(); g_hash_table_insert(groups, t->transfer_id, g); }
        g_ptr_array_add(g, t);
    }
    GPtrArray *bad = g_ptr_array_new();
    GHashTableIter it;
    gpointer key, val;
    g_hash_table_iter_init(&it, groups);
    while (g_hash_table_iter_next(&it, &key, &val)) {
        GPtrArray *g = val;
        Tx *a = g->len == 2 ? g->pdata[0] : NULL, *b = g->len == 2 ? g->pdata[1] : NULL;
        gboolean ok = a && b && a->kind != b->kind && a->value == b->value && a->date == b->date
            && strcmp(a->account_id, b->account_id) != 0 && a->paid && b->paid
            && !tx_is_card(a) && !tx_is_card(b) && !tx_is_payment(a) && !tx_is_payment(b) && !tx_is_goal(a) && !tx_is_goal(b);
        if (!ok) for (guint i = 0; i < g->len; i++) g_ptr_array_add(bad, g->pdata[i]);
    }
    /* limpa depois de percorrer: as chaves da tabela apontam para os próprios ids */
    g_hash_table_unref(groups);
    for (guint i = 0; i < bad->len; i++) tx_set_str(&((Tx *)bad->pdata[i])->transfer_id, "");
    g_ptr_array_unref(bad);
}

static AppState *normalize(JsonNode *root, Dropped *d, gboolean enforce_limits, GError **error) {
    JsonObject *r = jobj(root);
    if (!r) { g_set_error(error, BACKUP_ERROR, 1, "Formato inválido"); return NULL; }
    JsonArray *raw_txs = jarr(mem(r, "txs"));
    if (!raw_txs) { g_set_error(error, BACKUP_ERROR, 2, "Backup sem lista de lançamentos"); return NULL; }
    /* limites de quantidade só para arquivos de fora: os dados do próprio app sempre abrem */
    if (enforce_limits) {
        const char *what = too_many(raw_txs, LIMIT_TXS) ? "lançamentos" : too_many(jarr(mem(r, "accounts")), LIMIT_ACCOUNTS) ? "contas"
            : too_many(jarr(mem(r, "cards")), LIMIT_CARDS) ? "cartões" : too_many(jarr(mem(r, "recurring")), LIMIT_RECURRING) ? "recorrências"
            : too_many(jarr(mem(r, "goals")), LIMIT_GOALS) ? "metas"
            : too_many(jarr(mem(r, "shared")), LIMIT_SHARED) ? "despesas compartilhadas"
            : (too_many(jarr(mem(jobj(mem(r, "cats")), "expense")), LIMIT_CATEGORIES) || too_many(jarr(mem(jobj(mem(r, "cats")), "income")), LIMIT_CATEGORIES)) ? "categorias" : NULL;
        if (what) { g_set_error(error, BACKUP_ERROR, 8, "Muitas %s no backup", what); return NULL; }
    }

    Dropped dd = {0};
    Ctx c = {g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL)};
    AppState *s = app_state_new_empty();

    /* categorias */
    for (int k = 0; k < 2; k++) {
        JsonArray *list = jarr(mem(jobj(mem(r, "cats")), kind_json((Kind)k)));
        if (list) {
            GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
            for (guint i = 0; i < json_array_get_length(list); i++) {
                g_autofree char *n = jstr(json_array_get_element(list, i), 40);
                char *low = g_utf8_strdown(n, -1);
                if (*n && !g_hash_table_contains(seen, low)) {
                    g_hash_table_add(seen, low);
                    g_ptr_array_add(s->cats[k], g_steal_pointer(&n));
                } else g_free(low);
            }
            g_hash_table_unref(seen);
        }
        if (s->cats[k]->len == 0) {
            if (k == KIND_EXPENSE) for (guint i = 0; i < G_N_ELEMENTS(DEFAULT_EXPENSE); i++) g_ptr_array_add(s->cats[k], g_strdup(DEFAULT_EXPENSE[i]));
            else for (guint i = 0; i < G_N_ELEMENTS(DEFAULT_INCOME); i++) g_ptr_array_add(s->cats[k], g_strdup(DEFAULT_INCOME[i]));
        }
    }

    /* contas */
    JsonArray *accs = jarr(mem(r, "accounts"));
    for (guint i = 0; accs && i < json_array_get_length(accs); i++) {
        JsonObject *a = jobj(json_array_get_element(accs, i));
        g_autofree char *name = jstr(mem(a, "name"), 40);
        if (!a || !*name) { dd.accounts++; continue; }
        g_autofree char *id = id_for(&c, mem(a, "id"));
        Account *acc = account_new(id, name, jcents(mem(a, "initial")));
        acc->in_total = !jis_false(mem(a, "inTotal"));
        g_ptr_array_add(s->accounts, acc);
    }
    if (s->accounts->len == 0) {
        g_hash_table_add(c.used, g_strdup(MAIN_ACCOUNT));
        g_ptr_array_add(s->accounts, account_new(MAIN_ACCOUNT, "Conta principal", 0));
    }
    const char *first_acc = ((Account *)s->accounts->pdata[0])->id;
#define ACC_OF(node) ({ g_autofree char *_v = jstr((node), 48); app_account(s, _v) ? g_strdup(_v) : g_strdup(first_acc); })
#define CARD_OF(node) ({ g_autofree char *_v = jstr((node), 48); app_card(s, _v) ? g_strdup(_v) : g_strdup(""); })

    /* cartões */
    JsonArray *cards = jarr(mem(r, "cards"));
    for (guint i = 0; cards && i < json_array_get_length(cards); i++) {
        JsonObject *o = jobj(json_array_get_element(cards, i));
        g_autofree char *name = jstr(mem(o, "name"), 40);
        if (!o || !*name) { dd.cards++; continue; }
        g_autofree char *id = id_for(&c, mem(o, "id"));
        g_ptr_array_add(s->cards, card_new(id, name, MAX(0, jcents(mem(o, "limit"))),
                                           jint_in(mem(o, "close"), 1, 31, 5), jint_in(mem(o, "due"), 1, 31, 12)));
    }

    /* recorrências */
    JsonArray *recs = jarr(mem(r, "recurring"));
    for (guint i = 0; recs && i < json_array_get_length(recs); i++) {
        JsonObject *o = jobj(json_array_get_element(recs, i));
        Kind kind;
        JsonNode *kn = mem(o, "kind");
        gboolean kind_ok = is_value(kn, G_TYPE_STRING) && kind_parse(json_node_get_string(kn), &kind);
        Cents value = jcents(mem(o, "value"));
        g_autofree char *desc = jstr(mem(o, "desc"), 120);
        if (!o || !kind_ok || value <= 0 || !*desc) { dd.recurring++; continue; }
        g_autofree char *id = id_for(&c, mem(o, "id"));
        g_autofree char *cat = jstr(mem(o, "category"), 40);
        g_autofree char *acc = ACC_OF(mem(o, "accountId"));
        g_autofree char *card = kind == KIND_EXPENSE ? CARD_OF(mem(o, "cardId")) : g_strdup("");
        g_ptr_array_add(s->recurring, recurring_new(id, kind, desc, value, *cat ? cat : app_first_category(s, kind), acc, card,
                                                    jint_in(mem(o, "day"), 1, 31, 1), !jis_false(mem(o, "active")),
                                                    jdate(mem(o, "start")), jym(mem(o, "last"))));
    }

    /* lançamentos */
    for (guint i = 0; i < json_array_get_length(raw_txs); i++) {
        JsonObject *o = jobj(json_array_get_element(raw_txs, i));
        Kind kind;
        JsonNode *kn = mem(o, "kind");
        gboolean kind_ok = is_value(kn, G_TYPE_STRING) && kind_parse(json_node_get_string(kn), &kind);
        Cents value = jcents(mem(o, "value"));
        Day date = jdate(mem(o, "date"));
        if (!o || !kind_ok || value == 0 || date == DAY_NONE) { dd.txs++; continue; }
        g_autofree char *card_id = kind == KIND_EXPENSE ? CARD_OF(mem(o, "cardId")) : g_strdup("");
        JsonObject *parcel = jobj(mem(o, "parcel"));
        /* valor negativo só existe como estorno no cartão (Android 1.14): despesa num cartão que existe, sem parcela */
        if (value < 0 && (!*card_id || mem(o, "parcel"))) { dd.txs++; continue; }
        g_autofree char *card_pay = (kind == KIND_EXPENSE && !*card_id) ? CARD_OF(mem(o, "cardPayment")) : g_strdup("");
        /* reserva para meta: nunca no cartão nem junto com pagamento de fatura; transferência: nunca no cartão,
         * em fatura ou meta. As duas são sempre realizadas. */
        g_autofree char *goal_id = (!*card_id && !*card_pay) ? jsafe_id(mem(o, "goalId")) : g_strdup("");
        g_autofree char *transfer_id = (!*card_id && !*card_pay && !*goal_id) ? jsafe_id(mem(o, "transferId")) : g_strdup("");
        int ptotal = parcel ? jint_in(mem(parcel, "total"), 1, 120, 0) : 0;
        int pn = parcel ? jint_in(mem(parcel, "n"), 1, 120, 0) : 0;
        gboolean pok = ptotal > 0 && pn >= 1 && pn <= ptotal;
        g_autofree char *id = id_for(&c, mem(o, "id"));
        g_autofree char *desc = jstr(mem(o, "desc"), 200);
        g_autofree char *cat = jstr(mem(o, "category"), 40);
        g_autofree char *acc = ACC_OF(mem(o, "accountId"));
        gboolean paid = (*card_id || *goal_id || *transfer_id) ? TRUE : !jis_false(mem(o, "paid"));
        Tx *t = tx_new(id, kind, value, date, *desc ? desc : "Sem descrição",
                       *cat ? cat : (*card_pay ? CARD_PAYMENT_CAT : *goal_id ? GOAL_CAT : *transfer_id ? TRANSFER_CAT : "Outros"),
                       paid, acc, card_id);
        tx_set_str(&t->card_payment, card_pay);
        tx_set_str(&t->goal_id, goal_id);
        tx_set_str(&t->transfer_id, transfer_id);
        g_autofree char *note = jnote(mem(o, "note"));
        tx_set_str(&t->note, note);
        /* data prevista: só em lançamento realizado de conta (não cartão, fatura, meta nem transferência) */
        if (paid && !*card_id && !*card_pay && !*goal_id && !*transfer_id) t->scheduled_date = jdate(mem(o, "scheduledDate"));
        g_autofree char *rid = jsafe_id(mem(o, "recurringId"));
        g_autofree char *gid = jsafe_id(mem(o, "groupId"));
        tx_set_str(&t->recurring_id, rid);
        tx_set_str(&t->group_id, gid);
        t->parcel_n = pok ? pn : 0;
        t->parcel_total = pok ? ptotal : 0;
        /* fatura escolhida à mão (FATURA-DA-COMPRA.md): só em compra no cartão */
        if (*card_id) t->invoice = jym(mem(o, "invoice"));
        g_ptr_array_add(s->txs, t);
    }

    sanitize_transfers(s->txs);

    /* metas */
    JsonArray *goals = jarr(mem(r, "goals"));
    for (guint i = 0; goals && i < json_array_get_length(goals); i++) {
        JsonObject *g = jobj(json_array_get_element(goals, i));
        Cents target = jcents(mem(g, "target"));
        g_autofree char *name = jstr(mem(g, "name"), 60);
        if (!g || !*name || target <= 0) { dd.goals++; continue; }
        g_autofree char *id = id_for(&c, mem(g, "id"));
        Goal *goal = goal_new(id, name, target, MAX(0, jcents(mem(g, "saved"))), jdate(mem(g, "deadline")), MAX(0, jcents(mem(g, "monthly"))));
        g_ptr_array_add(s->goals, goal);
        /* metas mês a mês (METAS.md): só aparecem quando existem */
        g_autofree char *gacc = jsafe_id(mem(g, "account"));
        if (app_account(s, gacc)) tx_set_str(&goal->account, gacc);
        goal->outside = jis_true(mem(g, "outside"));
        JsonObject *marks = jobj(mem(g, "marks"));
        GList *mk = marks ? json_object_get_members(marks) : NULL;
        int left = 600;
        for (GList *l = mk; l && left-- > 0; l = l->next) {
            Ym m;
            if (ym_parse_iso(l->data, &m)) goal_set_mark(goal, m, MAX(0, jcents(json_object_get_member(marks, l->data))));
        }
        g_list_free(mk);
        JsonArray *closed = jarr(mem(g, "closed"));
        for (guint k = 0; closed && k < MIN(600u, json_array_get_length(closed)); k++) {
            Ym m = jym(json_array_get_element(closed, k));
            if (m != YM_NONE) goal_set_closed(goal, m, TRUE);
        }
    }

    /* limites (a mesma categoria repetida fica com o último valor, na posição original) */
    JsonObject *lim = jobj(mem(r, "limits"));
    if (lim) {
        GList *keys = json_object_get_members(lim);
        for (GList *l = keys; l; l = l->next) {
            g_autofree char *cat = str_clean(l->data, 40);
            Cents n = jcents(json_object_get_member(lim, l->data));
            if (!*cat || n <= 0) continue;
            gboolean found = FALSE;
            for (guint i = 0; i < s->limits->len; i++) {
                Limit *x = s->limits->pdata[i];
                if (strcmp(x->category, cat) == 0) { x->value = n; found = TRUE; break; }
            }
            if (!found) g_ptr_array_add(s->limits, limit_new(cat, n));
        }
        g_list_free(keys);
    }

    double al;
    int auto_lock = 0;
    if (jnum(mem(r, "autoLock"), &al)) {
        int v = (int)floor(al + 0.5);
        for (guint i = 0; i < G_N_ELEMENTS(AUTOLOCK_OPTIONS); i++) if (AUTOLOCK_OPTIONS[i] == v) auto_lock = v;
    }
    s->auto_lock = auto_lock;
    s->privacy = jis_true(mem(r, "privacy"));
    JsonNode *th = mem(r, "theme");
    s->theme = theme_parse(is_value(th, G_TYPE_STRING) ? json_node_get_string(th) : NULL);

    /* recursos ocultos: só os ids conhecidos, sem repetir */
    JsonArray *hid = jarr(mem(r, "hiddenFeatures"));
    for (guint i = 0; hid && i < json_array_get_length(hid); i++) {
        JsonNode *n = json_array_get_element(hid, i);
        const char *id = is_value(n, G_TYPE_STRING) ? json_node_get_string(n) : NULL;
        gboolean dup = FALSE;
        for (guint k = 0; id && k < s->hidden_features->len; k++) if (strcmp(s->hidden_features->pdata[k], id) == 0) dup = TRUE;
        if (id && !dup && feature_known(id)) g_ptr_array_add(s->hidden_features, g_strdup(id));
    }

    /* Despesas compartilhadas (Android Backup.normalizeShared): descarta as que não têm nome, total, data, duas
     * pessoas, quem pagou ou partes que somam o total; pagamentos só de quem deve e até a parte de cada um. */
    JsonArray *sh = jarr(mem(r, "shared"));
    for (guint i = 0; sh && i < json_array_get_length(sh); i++) {
        SharedExpense *e = read_shared(&c, jobj(json_array_get_element(sh, i)));
        if (e) g_ptr_array_add(s->shared, e);
        else dd.shared++;
    }

    /* simulações salvas (Android SIMULADOR.md): a que não fizer sentido é ignorada */
    JsonArray *sims = jarr(mem(r, "sims"));
    for (guint i = 0; sims && i < MIN((guint)LIMIT_SIMS, json_array_get_length(sims)); i++) {
        JsonObject *o = jobj(json_array_get_element(sims, i));
        if (!o) continue;
        g_autofree char *name = jstr(mem(o, "name"), 40);
        Cents per = jcents(mem(o, "per")), target = jcents(mem(o, "target"));
        int months = jint_in(mem(o, "months"), 1, 600, 0);
        Day created = jdate(mem(o, "created"));
        if (!*name || per <= 0 || !months || target <= 0 || created == DAY_NONE) continue;
        g_autofree char *id = id_for(&c, mem(o, "id"));
        g_ptr_array_add(s->sims, simulation_new(id, name, MAX(0, jcents(mem(o, "start"))), per, months, target, created, jis_true(mem(o, "buy"))));
    }

#undef ACC_OF
#undef CARD_OF
    g_hash_table_unref(c.used);
    if (!app_money_fits(s, 0, 0)) {
        app_state_free(s);
        g_set_error(error, BACKUP_ERROR, 9, "O total dos valores excede o limite seguro");
        return NULL;
    }
    if (d) *d = dd;
    return s;
}

AppState *backup_parse(const char *text, gssize len, Dropped *dropped, GError **error) {
    return backup_parse_ext(text, len, dropped, TRUE, error);
}

AppState *backup_parse_ext(const char *text, gssize len, Dropped *dropped, gboolean enforce_limits, GError **error) {
    if (!text) { g_set_error(error, BACKUP_ERROR, 3, "Arquivo vazio"); return NULL; }
    gsize n = len < 0 ? strlen(text) : (gsize)len;
    if (n > BACKUP_MAX_BYTES) { g_set_error(error, BACKUP_ERROR, 4, "Arquivo grande demais"); return NULL; }
    /* pula o BOM UTF-8, se houver */
    if (n >= 3 && (guchar)text[0] == 0xEF && (guchar)text[1] == 0xBB && (guchar)text[2] == 0xBF) { text += 3; n -= 3; }
    if (!g_utf8_validate(text, (gssize)n, NULL)) { g_set_error(error, BACKUP_ERROR, 5, "JSON inválido: texto não é UTF-8"); return NULL; }
    if (!depth_ok(text, n, 64)) { g_set_error(error, BACKUP_ERROR, 6, "JSON inválido: aninhamento excessivo"); return NULL; }
    g_autoptr(JsonParser) p = json_parser_new_immutable();
    g_autoptr(GError) e = NULL;
    if (!json_parser_load_from_data(p, text, (gssize)n, &e)) {
        g_set_error(error, BACKUP_ERROR, 7, "JSON inválido: %s", e->message);
        return NULL;
    }
    return normalize(json_parser_get_root(p), dropped, enforce_limits, error);
}

/* ------------------------------------------------------------------ escrita */

static void js(GString *o, const char *s) {
    g_string_append_c(o, '"');
    for (const guchar *p = (const guchar *)s; *p; p++) {
        switch (*p) {
        case '"': g_string_append(o, "\\\""); break;
        case '\\': g_string_append(o, "\\\\"); break;
        case '\n': g_string_append(o, "\\n"); break;
        case '\r': g_string_append(o, "\\r"); break;
        case '\t': g_string_append(o, "\\t"); break;
        default:
            if (*p < 0x20) g_string_append_printf(o, "\\u%04x", *p);
            else g_string_append_c(o, (char)*p);
        }
    }
    g_string_append_c(o, '"');
}

static void jk(GString *o, const char *key, gboolean comma) {
    if (comma) g_string_append_c(o, ',');
    js(o, key);
    g_string_append_c(o, ':');
}

static void jkm(GString *o, const char *key, Cents c) {
    char b[32];
    jk(o, key, TRUE);
    g_string_append(o, money_reais_json(c, b));
}

static void jks(GString *o, const char *key, const char *v) { jk(o, key, TRUE); js(o, v); }

char *backup_to_json(const AppState *s, const char *app_version) { return backup_to_json_ext(s, app_version, FALSE); }

char *backup_to_json_ext(const AppState *s, const char *app_version, gboolean is_auto) {
    GString *o = g_string_sized_new(4096 + s->txs->len * 220);
    char b[32];
    g_string_append(o, "{\"txs\":[");
    for (guint i = 0; i < s->txs->len; i++) {
        Tx *t = s->txs->pdata[i];
        if (i) g_string_append_c(o, ',');
        g_string_append(o, "{\"id\":"); js(o, t->id);
        jks(o, "kind", kind_json(t->kind));
        jkm(o, "value", t->value);
        jks(o, "date", day_iso(t->date, b));
        jks(o, "desc", t->desc);
        jks(o, "category", t->category);
        jk(o, "paid", TRUE); g_string_append(o, t->paid ? "true" : "false");
        jks(o, "accountId", t->account_id);
        jks(o, "cardId", t->card_id);
        if (t->card_payment[0]) jks(o, "cardPayment", t->card_payment);
        if (t->recurring_id[0]) jks(o, "recurringId", t->recurring_id);
        if (t->group_id[0]) jks(o, "groupId", t->group_id);
        if (t->parcel_total > 0) g_string_append_printf(o, ",\"parcel\":{\"n\":%d,\"total\":%d}", t->parcel_n, t->parcel_total);
        if (t->scheduled_date != DAY_NONE) jks(o, "scheduledDate", day_iso(t->scheduled_date, b));
        if (t->goal_id[0]) jks(o, "goalId", t->goal_id);
        if (t->transfer_id[0]) jks(o, "transferId", t->transfer_id);
        if (t->note[0]) jks(o, "note", t->note);
        if (t->invoice != YM_NONE && t->card_id[0]) jks(o, "invoice", ym_iso(t->invoice, b));
        g_string_append_c(o, '}');
    }
    g_string_append(o, "],\"goals\":[");
    for (guint i = 0; i < s->goals->len; i++) {
        Goal *g = s->goals->pdata[i];
        if (i) g_string_append_c(o, ',');
        g_string_append(o, "{\"id\":"); js(o, g->id);
        jks(o, "name", g->name);
        jkm(o, "target", g->target);
        jkm(o, "saved", g->saved);
        jks(o, "deadline", g->deadline == DAY_NONE ? "" : day_iso(g->deadline, b));
        jkm(o, "monthly", g->monthly);
        if (g->account[0]) jks(o, "account", g->account);
        if (g->outside) { jk(o, "outside", TRUE); g_string_append(o, "true"); }
        if (g->marks->len) {
            jk(o, "marks", TRUE);
            for (guint k = 0; k < g->marks->len; k++) {
                const GoalMark *m = &g_array_index(g->marks, GoalMark, k);
                char v[32];
                g_string_append_printf(o, "%s\"%s\":%s", k ? "," : "{", ym_iso(m->ym, b), money_reais_json(m->value, v));
            }
            g_string_append_c(o, '}');
        }
        if (g->closed->len) {
            jk(o, "closed", TRUE);
            for (guint k = 0; k < g->closed->len; k++) g_string_append_printf(o, "%s\"%s\"", k ? "," : "[", ym_iso(g_array_index(g->closed, Ym, k), b));
            g_string_append_c(o, ']');
        }
        g_string_append_c(o, '}');
    }
    g_string_append(o, "],\"accounts\":[");
    for (guint i = 0; i < s->accounts->len; i++) {
        Account *a = s->accounts->pdata[i];
        if (i) g_string_append_c(o, ',');
        g_string_append(o, "{\"id\":"); js(o, a->id);
        jks(o, "name", a->name);
        jkm(o, "initial", a->initial);
        if (!a->in_total) { jk(o, "inTotal", TRUE); g_string_append(o, "false"); }
        g_string_append_c(o, '}');
    }
    g_string_append(o, "],\"cards\":[");
    for (guint i = 0; i < s->cards->len; i++) {
        Card *c = s->cards->pdata[i];
        if (i) g_string_append_c(o, ',');
        g_string_append(o, "{\"id\":"); js(o, c->id);
        jks(o, "name", c->name);
        jkm(o, "limit", c->limit);
        g_string_append_printf(o, ",\"close\":%d,\"due\":%d}", c->close, c->due);
    }
    g_string_append(o, "],\"recurring\":[");
    for (guint i = 0; i < s->recurring->len; i++) {
        Recurring *r = s->recurring->pdata[i];
        if (i) g_string_append_c(o, ',');
        g_string_append(o, "{\"id\":"); js(o, r->id);
        jks(o, "kind", kind_json(r->kind));
        jks(o, "desc", r->desc);
        jkm(o, "value", r->value);
        jks(o, "category", r->category);
        jks(o, "accountId", r->account_id);
        jks(o, "cardId", r->card_id);
        g_string_append_printf(o, ",\"day\":%d,\"active\":%s", r->day, r->active ? "true" : "false");
        jks(o, "start", r->start == DAY_NONE ? "" : day_iso(r->start, b));
        jks(o, "last", r->last == YM_NONE ? "" : ym_iso(r->last, b));
        g_string_append_c(o, '}');
    }
    g_string_append(o, "],\"cats\":{");
    for (int k = 1; k >= 0; k--) { /* "expense" primeiro, como o Finan+ web */
        jk(o, kind_json((Kind)k), k == 0);
        g_string_append_c(o, '[');
        for (guint i = 0; i < s->cats[k]->len; i++) {
            if (i) g_string_append_c(o, ',');
            js(o, s->cats[k]->pdata[i]);
        }
        g_string_append_c(o, ']');
    }
    g_string_append(o, "},\"limits\":{");
    for (guint i = 0; i < s->limits->len; i++) {
        Limit *l = s->limits->pdata[i];
        jk(o, l->category, i > 0);
        g_string_append(o, money_reais_json(l->value, b));
    }
    g_string_append_printf(o, "},\"privacy\":%s,\"autoLock\":%d", s->privacy ? "true" : "false", s->auto_lock);
    jks(o, "theme", theme_json(s->theme));
    if (s->hidden_features->len > 0) {
        jk(o, "hiddenFeatures", TRUE);
        g_string_append_c(o, '[');
        for (guint i = 0; i < s->hidden_features->len; i++) { if (i) g_string_append_c(o, ','); js(o, s->hidden_features->pdata[i]); }
        g_string_append_c(o, ']');
    }
    if (s->sims->len > 0) {
        jk(o, "sims", TRUE);
        for (guint i = 0; i < s->sims->len; i++) {
            const Simulation *x = s->sims->pdata[i];
            g_string_append(o, i ? ",{" : "[{");
            jk(o, "id", FALSE); js(o, x->id);
            jks(o, "name", x->name);
            jkm(o, "start", x->start);
            jkm(o, "per", x->per);
            g_string_append_printf(o, ",\"months\":%d", x->months);
            jkm(o, "target", x->target);
            jks(o, "created", day_iso(x->created, b));
            g_string_append_printf(o, ",\"buy\":%s}", x->buy ? "true" : "false");
        }
        g_string_append_c(o, ']');
    }
    /* só aparece quando há despesas compartilhadas (o Finan+ web ignora o campo), na mesma ordem de chaves do Android */
    if (s->shared->len > 0) {
        jk(o, "shared", TRUE);
        g_string_append_c(o, '[');
        for (guint i = 0; i < s->shared->len; i++) {
            const SharedExpense *e = s->shared->pdata[i];
            if (i) g_string_append_c(o, ',');
            g_string_append_c(o, '{');
            jk(o, "id", FALSE); js(o, e->id);
            jks(o, "name", e->name);
            jkm(o, "total", e->total);
            jks(o, "date", day_iso(e->date, b));
            jks(o, "payer", e->payer_id);
            jks(o, "split", e->split == SPLIT_CUSTOM ? "custom" : "equal");
            jks(o, "note", e->note);
            jk(o, "people", TRUE);
            g_string_append_c(o, '[');
            for (guint k = 0; k < e->people->len; k++) {
                const SharedPerson *p = e->people->pdata[k];
                if (k) g_string_append_c(o, ',');
                g_string_append_c(o, '{');
                jk(o, "id", FALSE); js(o, p->id);
                jks(o, "name", p->name);
                jkm(o, "share", p->share);
                g_string_append_c(o, '}');
            }
            g_string_append(o, "]");
            jk(o, "payments", TRUE);
            g_string_append_c(o, '[');
            for (guint k = 0; k < e->payments->len; k++) {
                const SharedPayment *p = e->payments->pdata[k];
                if (k) g_string_append_c(o, ',');
                g_string_append_c(o, '{');
                jk(o, "id", FALSE); js(o, p->id);
                jks(o, "person", p->person_id);
                jkm(o, "value", p->value);
                jks(o, "date", day_iso(p->date, b));
                g_string_append_c(o, '}');
            }
            g_string_append_c(o, ']');
            if (e->receipt[0]) { jks(o, "receipt", e->receipt); jks(o, "receiptType", e->receipt_type); }
            g_string_append_c(o, '}');
        }
        g_string_append_c(o, ']');
    }
    g_string_append_printf(o, ",\"backupVersion\":%d", BACKUP_VERSION);
    if (app_version) {
        g_autoptr(GDateTime) now = g_date_time_new_now_utc();
        g_autofree char *iso = g_date_time_format_iso8601(now);
        g_string_append(o, ",\"_backup\":{\"app\":\"Finan+\"");
        g_string_append_printf(o, ",\"version\":%d", BACKUP_VERSION);
        jks(o, "appVersion", app_version);
        jks(o, "platform", "linux");
        jks(o, "createdAt", iso);
        if (is_auto) g_string_append(o, ",\"auto\":true");
        g_string_append_c(o, '}');
    }
    g_string_append_c(o, '}');
    return g_string_free(o, FALSE);
}
