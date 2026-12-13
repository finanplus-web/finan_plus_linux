/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Recursos opcionais: a mesma lista e os mesmos ids do Android (Features.kt). Os que ainda não existem no Linux
 * (on_linux = FALSE) não aparecem em Ajustes, mas a escolha feita no Android é guardada e volta no backup.
 */
#include "features.h"
#include "finance.h"
#include <string.h>

#define PLANNING "Planejamento"
#define MONEY "Cartões e contas"
#define EXTRAS "Extras"

static const FeatureInfo INFO[FEATURE_COUNT] = {
    [FEATURE_GOALS] = {"metas", "Metas", "Guardar dinheiro para um objetivo", PLANNING, TRUE},
    [FEATURE_LIMITS] = {"limites", "Limites por categoria", "Avisos quando um gasto passa do limite", PLANNING, TRUE},
    [FEATURE_RECURRING] = {"recorrencias", "Recorrências", "Contas e receitas que se repetem todo mês", PLANNING, TRUE},
    [FEATURE_DEBTS] = {"dividas", "Dívidas", "Empréstimos e financiamentos em Meu dinheiro", PLANNING, FALSE},
    [FEATURE_CARDS] = {"cartoes", "Cartões de crédito", "Cartões, faturas, limite e estorno", MONEY, TRUE},
    [FEATURE_SHARED] = {"compartilhadas", "Despesas compartilhadas", "Dividir uma conta e ver quem já pagou", MONEY, FALSE},
    [FEATURE_ASSISTANT] = {"assistente", "Assistente", "Resumo do mês e dicas no Início", EXTRAS, TRUE},
    [FEATURE_CALENDAR] = {"calendario", "Calendário", "Ver os lançamentos por dia", EXTRAS, TRUE},
    [FEATURE_SIMULATOR] = {"simulador", "Simulador \"E se...?\"", "Testar uma compra antes de fazer", EXTRAS, TRUE},
    [FEATURE_LAN] = {"rede", "Acesso pela rede", "Usar o Finan+ no navegador de outro aparelho", EXTRAS, FALSE},
};

const FeatureInfo *feature_info(Feature f) { return &INFO[f]; }

static int find(const AppState *s, const char *id) {
    for (guint i = 0; i < s->hidden_features->len; i++) if (strcmp(s->hidden_features->pdata[i], id) == 0) return (int)i;
    return -1;
}

gboolean feature_visible(const AppState *s, Feature f) { return find(s, INFO[f].id) < 0; }

void feature_set(AppState *s, Feature f, gboolean visible) {
    int i = find(s, INFO[f].id);
    if (visible && i >= 0) g_ptr_array_remove_index(s->hidden_features, (guint)i);
    else if (!visible && i < 0) g_ptr_array_add(s->hidden_features, g_strdup(INFO[f].id));
}

char *feature_hide_warning(const AppState *s, Feature f, Day today) {
    switch (f) {
    case FEATURE_CARDS: {
        int open = 0;
        for (guint i = 0; i < s->cards->len; i++) {
            CardStatus cs;
            card_status(s, s->cards->pdata[i], today, &cs);
            for (guint k = 0; k < cs.invoices->len; k++) if (invoice_open(&g_array_index(cs.invoices, Invoice, k)) > 0) open++;
            card_status_clear(&cs);
        }
        if (open == 1) return g_strdup("Você tem 1 fatura em aberto. Ela continua no \"Falta pagar\", no saldo previsto e nos próximos vencimentos.");
        if (open > 1) return g_strdup_printf("Você tem %d faturas em aberto. Elas continuam no \"Falta pagar\", no saldo previsto e nos próximos vencimentos.", open);
        return s->cards->len ? g_strdup("Seus cartões e as compras feitas neles continuam guardados e entram nos relatórios.") : NULL;
    }
    case FEATURE_GOALS:
        return s->goals->len ? g_strdup("Suas metas continuam guardadas, e o dinheiro reservado nelas continua fora do saldo das contas.") : NULL;
    case FEATURE_RECURRING:
        return s->recurring->len ? g_strdup("As recorrências cadastradas continuam sendo lançadas todo mês. Para parar uma, exclua em Recorrências antes de ocultar.") : NULL;
    case FEATURE_LIMITS:
        return s->limits->len ? g_strdup("Os limites cadastrados ficam guardados, mas os avisos de limite deixam de aparecer.") : NULL;
    case FEATURE_SHARED:
        return s->shared_json[0] ? g_strdup("Suas despesas compartilhadas continuam guardadas; só saem da tela.") : NULL;
    default:
        return NULL;
    }
}
