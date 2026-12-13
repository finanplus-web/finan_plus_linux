/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Recursos opcionais (Android 1.16, RECURSOS.md): em Ajustes › Recursos do app, o usuário oculta o que não usa.
 * Ocultar só tira da tela os pontos de entrada; nada é apagado e nenhum cálculo muda. A escolha fica em
 * AppState.hidden_features, vai no backup e vale também no Android e no web.
 */
#pragma once
#include "model.h"

typedef enum {
    FEATURE_GOALS, FEATURE_LIMITS, FEATURE_RECURRING, FEATURE_DEBTS, FEATURE_CARDS, FEATURE_SHARED,
    FEATURE_ASSISTANT, FEATURE_CALENDAR, FEATURE_SIMULATOR, FEATURE_LAN, FEATURE_COUNT
} Feature;

typedef struct { const char *id, *title, *desc, *group; gboolean on_linux; } FeatureInfo;

const FeatureInfo *feature_info(Feature f);
gboolean feature_visible(const AppState *s, Feature f);
void feature_set(AppState *s, Feature f, gboolean visible);
/* aviso ao ocultar um recurso que tem dados (NULL = nada a avisar); g_free */
char *feature_hide_warning(const AppState *s, Feature f, Day today);
