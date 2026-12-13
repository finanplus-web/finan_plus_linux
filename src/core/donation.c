/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mesmo código do Android (core/Donation.kt) e do web (tests/donation.test.mjs conferem a mesma string).
 */
#include "donation.h"
#include "bill.h"
#include <string.h>

static void field(GString *s, const char *id, const char *v) { g_string_append_printf(s, "%s%02u%s", id, (unsigned)strlen(v), v); }

/* nome e cidade sem acento, em ASCII, com o limite do padrão (25 e 15 caracteres) */
static char *plain(const char *v, gsize max) {
    char *a = g_str_to_ascii(v, "C");
    if (strlen(a) > max) a[max] = '\0';
    return a;
}

char *donation_pix_code_for(const char *key, const char *name, const char *city) {
    g_autoptr(GString) mai = g_string_new(NULL);
    field(mai, "00", "br.gov.bcb.pix");
    field(mai, "01", key);
    g_autoptr(GString) add = g_string_new(NULL);
    field(add, "05", "***");
    g_autofree char *n = plain(name, 25), *c = plain(city, 15);
    GString *s = g_string_new(NULL);
    field(s, "00", "01");
    field(s, "26", mai->str);
    field(s, "52", "0000");
    field(s, "53", "986");
    field(s, "58", "BR");
    field(s, "59", n);
    field(s, "60", c);
    field(s, "62", add->str);
    g_string_append(s, "6304");
    char crc[5];
    pix_crc16(s->str, s->len, crc);
    g_string_append(s, crc);
    return g_string_free(s, FALSE);
}

char *donation_pix_code(void) { return donation_pix_code_for(DONATION_PIX_KEY, DONATION_NAME, DONATION_CITY); }
