/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Apoiar o Finan+ (DOACAO.md do Android): Pix copia e cola estático, sem valor, montado no próprio app.
 * A chave é aleatória de propósito (pública sem expor CPF ou telefone). Doar não libera nada.
 */
#pragma once
#include <glib.h>

#define DONATION_PIX_KEY "a8b51a52-a28e-4bba-91e7-c97255589217"
#define DONATION_NAME "Finan Plus"
#define DONATION_CITY "Brasil"

/* BR Code do Banco Central, sem o campo 54 (valor): quem doa escolhe no banco. g_free */
char *donation_pix_code_for(const char *key, const char *name, const char *city);
char *donation_pix_code(void);
