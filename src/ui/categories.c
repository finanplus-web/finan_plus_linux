/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "categories.h"
#include "core/assist.h"
#include <string.h>

typedef struct { const char *icon; const char *names; } CatIcon;
/* Reconhece os nomes padrão e variações comuns, sem diferenciar acento e maiúscula (igual aos apps Android e web). */
static const CatIcon CAT_ICONS[] = {
    {"shopping-cart", "|mercado|supermercado|feira|"},
    {"restaurant", "|alimentacao|comida|restaurante|delivery|lanche|lanches|"},
    {"directions-car", "|transporte|carro|uber|mobilidade|"},
    {"local-gas-station", "|combustivel|gasolina|posto|"},
    {"home", "|moradia|casa|aluguel|contas|"},
    {"favorite", "|saude|farmacia|medico|"},
    {"fitness-center", "|academia|esporte|esportes|"},
    {"sports-esports", "|lazer|jogos|games|"},
    {"theaters", "|diversao|entretenimento|viagem|cinema|"},
    {"subscriptions", "|assinaturas|assinatura|streaming|"},
    {"school", "|educacao|estudos|escola|faculdade|cursos|"},
    {"more-horiz", "|outros|outro|diversos|"},
    {"payments", "|salario|pagamento|pro labore|"},
    {"attach-money", "|extra|extras|renda extra|freela|bonus|"},
    {"trending-up", "|investimentos|investimento|rendimentos|"},
    {"savings", "|poupanca|reserva|"},
    {"pets", "|pets|pet|animais|"},
    {"checkroom", "|vestuario|roupas|roupa|"},
    {"shopping-bag", "|compras|shopping|"},
    {"spa", "|beleza|cuidados pessoais|estetica|"},
    {"receipt-long", "|impostos|taxas|tarifas|impostos e taxas|"},
    {"redeem", "|presentes|doacoes|presente|doacao|13o salario|13 salario|decimo terceiro|"},
    {"account-balance", "|emprestimo|emprestimos|financiamento|financiamentos|banco|dividas|divida|"},
    {"work", "|trabalho|adiantamento quinzenal|adiantamento|comissao|"},
};

/* o mesmo número que o web calcula para um nome (h = h × 31 + letra, em 32 bits) */
static guint name_hash(const char *t) {
    guint32 h = 0;
    for (const char *p = t; *p; p = g_utf8_next_char(p)) h = h * 31 + g_utf8_get_char(p);
    gint32 s = (gint32)h;
    return s < 0 ? (guint)-(gint64)s : (guint)s;
}

/* cor da bolinha pelo ícone da categoria; sem ícone próprio, uma cor estável pelo nome */
const char *category_color(const char *category) {
    static const struct { const char *icon, *color; } C[] = {
        {"flag", "orange"}, {"directions-car", "orange"}, {"local-gas-station", "orange"}, {"restaurant", "orange"}, {"work", "orange"},
        {"checkroom", "orange"}, {"credit-card", "purple"}, {"school", "purple"}, {"spa", "purple"}, {"pets", "purple"},
        {"favorite", "red"}, {"redeem", "red"}, {"account-balance", "red"}, {"receipt-long", "red"},
        {"sports-esports", "green"}, {"theaters", "green"}, {"subscriptions", "green"}, {"payments", "green"}, {"trending-up", "green"},
        {"savings", "green"}, {"fitness-center", "green"}, {"home", "blue"}, {"shopping-cart", "blue"}, {"shopping-bag", "blue"},
        {"attach-money", "blue"}, {"more-horiz", "gray"},
    };
    const char *ic = category_icon(category);
    if (ic) {
        for (guint i = 0; i < G_N_ELEMENTS(C); i++) if (strcmp(C[i].icon, ic) == 0) return C[i].color;
        return "blue";
    }
    static const char *const ANY[] = {"blue", "green", "orange", "purple", "red"};
    g_autofree char *f = text_fold(category);
    return ANY[name_hash(f) % G_N_ELEMENTS(ANY)];
}

const char *category_icon(const char *category) {
    if (strcmp(category, CARD_PAYMENT_CAT) == 0) return "credit-card";
    g_autofree char *f = g_strstrip(text_fold(category));
    /* "13º salário" e "13o salário" são o mesmo nome */
    g_autofree char *key = g_str_has_prefix(f, "13") && strstr(f, "salario") ? g_strdup("|13o salario|") : g_strdup_printf("|%s|", f);
    for (guint i = 0; i < G_N_ELEMENTS(CAT_ICONS); i++)
        if (strstr(CAT_ICONS[i].names, key)) return CAT_ICONS[i].icon;
    /* nomes compostos: "Empréstimo do carro", "Fatura do banco", "Salário extra", "Meta da viagem" */
    if (strstr(f, "emprestimo") || strstr(f, "financiamento") || strstr(f, "divida")) return "account-balance";
    if (strstr(f, "cartao") || strstr(f, "fatura")) return "credit-card";
    if (strstr(f, "salario")) return "payments";
    if (g_str_has_prefix(f, "meta") || strstr(f, " meta")) return "flag";
    return NULL;
}

static int name_order(const void *a, const void *b, gpointer names) {
    return strcmp(((const char *const *)names)[*(const int *)a], ((const char *const *)names)[*(const int *)b]);
}

void category_bar_colors(const FinPalette *p, const char *const *names, int n, guint32 *out) {
    static const struct { const char *icon; int k; } BY_ICON[] = {
        {"home", 0}, {"shopping-cart", 1}, {"restaurant", 1}, {"school", 2}, {"sports-esports", 3}, {"theaters", 3},
        {"favorite", 4}, {"subscriptions", 5}, {"directions-car", 6},
    };
    gboolean used[10] = {FALSE};
    g_autofree int *order = g_new(int, MAX(n, 1));
    for (int i = 0; i < n; i++) order[i] = i;
    g_qsort_with_data(order, n, sizeof(int), name_order, (gpointer)names);
    for (int o = 0; o < n; o++) {
        const char *ic = category_icon(names[order[o]]);
        int want = -1;
        if (ic) for (guint i = 0; i < G_N_ELEMENTS(BY_ICON); i++) if (!strcmp(BY_ICON[i].icon, ic)) want = BY_ICON[i].k;
        if (want < 0) want = (int)(name_hash(names[order[o]]) % 10);
        int k = want;
        for (int i = 0; i < 10 && used[k]; i++) k = (want + i) % 10;
        used[k] = TRUE;
        out[order[o]] = p->cat[k];
    }
}
