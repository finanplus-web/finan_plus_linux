/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "prefs.h"
#include <glib/gstdio.h>
#include <sodium.h>
#include <string.h>

#define GROUP "aparelho"

const int DEVICE_AUTOLOCK_OPTIONS[6] = {AUTOLOCK_IMMEDIATE, 1, 5, 15, 30, AUTOLOCK_ON_OPEN};
const char *const DEVICE_AUTOLOCK_LABELS[6] = {"Imediatamente", "1 minuto sem usar", "5 minutos sem usar",
                                               "15 minutos sem usar", "30 minutos sem usar", "Só ao abrir o app"};

static gboolean valid_autolock(int v) {
    for (int i = 0; i < 6; i++) if (DEVICE_AUTOLOCK_OPTIONS[i] == v) return TRUE;
    return FALSE;
}
#define MAX_DISMISSED 200

static gboolean get_bool(GKeyFile *k, const char *key, gboolean def) {
    g_autoptr(GError) e = NULL;
    gboolean v = g_key_file_get_boolean(k, GROUP, key, &e);
    return e ? def : v;
}

static int get_int(GKeyFile *k, const char *key, int def) {
    g_autoptr(GError) e = NULL;
    int v = g_key_file_get_integer(k, GROUP, key, &e);
    return e ? def : v;
}

const int NOTIFY_DAYS_BEFORE_OPTIONS[6] = {0, 1, 2, 3, 5, 7};

void notify_options_default(NotifyOptions *o) {
    *o = (NotifyOptions){.bills = TRUE, .overdue = TRUE, .income = TRUE, .invoices = TRUE, .days_before = 2,
                         .weekdays = NOTIFY_ALL_DAYS, .today_any = TRUE};
}

char *notify_days_label(guint w) {
    w &= NOTIFY_ALL_DAYS;
    if (w == NOTIFY_ALL_DAYS) return g_strdup("Todos os dias");
    if (w == 0x3Eu) return g_strdup("Dias úteis");
    if (w == 0xC0u) return g_strdup("Fins de semana");
    if (!w) return g_strdup("Nenhum dia");
    static const char *const SHORT[8] = {"", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb", "Dom"};
    GString *s = g_string_new(NULL);
    for (int d = 1; d <= 7; d++) if (w & (1u << d)) g_string_append_printf(s, "%s%s", s->len ? ", " : "", SHORT[d]);
    return g_string_free(s, FALSE);
}

char *notify_days_before_label(int n) {
    if (n <= 0) return g_strdup("Só no dia do vencimento");
    if (n == 1) return g_strdup("1 dia antes");
    return g_strdup_printf("%d dias antes", n);
}

static gboolean valid_days_before(int n) {
    for (guint i = 0; i < G_N_ELEMENTS(NOTIFY_DAYS_BEFORE_OPTIONS); i++) if (NOTIFY_DAYS_BEFORE_OPTIONS[i] == n) return TRUE;
    return FALSE;
}

Prefs *prefs_load(const char *dir) {
    Prefs *p = g_new0(Prefs, 1);
    const char *env = g_getenv("FINAN_PLUS_CONFIG_DIR");
    g_autofree char *d = g_strdup(dir ? dir : env && *env ? env : NULL);
    if (!d) d = g_build_filename(g_get_user_config_dir(), "finan-plus", NULL);
    g_mkdir_with_parents(d, 0700);
    p->path = g_build_filename(d, "aparelho.ini", NULL);
    g_autoptr(GKeyFile) k = g_key_file_new();
    g_key_file_load_from_file(k, p->path, G_KEY_FILE_NONE, NULL);
    p->pin_hash = g_key_file_get_string(k, GROUP, "pin", NULL);
    if (!p->pin_hash) p->pin_hash = g_strdup("");
    p->notifications = get_bool(k, "avisos", TRUE);
    p->notify_on_login = get_bool(k, "avisos_ao_entrar", FALSE);
    notify_options_default(&p->notify);
    p->accumulate_balance = get_bool(k, "saldo_acumulado", FALSE);
    p->notify.bills = get_bool(k, "avisos_contas", TRUE);
    p->notify.overdue = get_bool(k, "avisos_atrasadas", TRUE);
    p->notify.income = get_bool(k, "avisos_receber", TRUE);
    p->notify.invoices = get_bool(k, "avisos_faturas", TRUE);
    p->notify.days_before = get_int(k, "avisos_antecedencia", 2);
    if (!valid_days_before(p->notify.days_before)) p->notify.days_before = 2;
    p->notify.weekdays = (guint)get_int(k, "avisos_dias", (int)NOTIFY_ALL_DAYS) & NOTIFY_ALL_DAYS;
    p->notify.today_any = get_bool(k, "avisos_no_dia_sempre", TRUE);
    p->assist_category = get_bool(k, "assistente_categoria", TRUE);
    p->assist_tips = get_bool(k, "assistente_dicas", TRUE);
    p->assist_ask = get_bool(k, "assistente_perguntas", TRUE);
    p->window_width = get_int(k, "janela_largura", 1280);
    p->window_height = get_int(k, "janela_altura", 820);
    p->window_maximized = get_bool(k, "janela_maximizada", FALSE);
    p->sidebar_compact = get_bool(k, "barra_lateral_recolhida", FALSE);
    p->cats_migrated = get_bool(k, "categorias_migradas", FALSE);
    p->auto_backup_dir = g_key_file_get_string(k, GROUP, "backup_auto_pasta", NULL);
    if (!p->auto_backup_dir) p->auto_backup_dir = g_strdup("");
    p->auto_backup_keep = get_int(k, "backup_auto_copias", 14);
    if (p->auto_backup_keep != 7 && p->auto_backup_keep != 14 && p->auto_backup_keep != 30 && p->auto_backup_keep != 60) p->auto_backup_keep = 14;
    p->auto_backup_last = g_key_file_get_int64(k, GROUP, "backup_auto_ultima", NULL);
    p->auto_backup_file = g_key_file_get_string(k, GROUP, "backup_auto_arquivo", NULL);
    if (!p->auto_backup_file) p->auto_backup_file = g_strdup("");
    p->auto_backup_error = g_key_file_get_string(k, GROUP, "backup_auto_erro", NULL);
    if (!p->auto_backup_error) p->auto_backup_error = g_strdup("");
    p->density = get_int(k, "densidade", DENSITY_DEFAULT);
    if (p->density < DENSITY_DEFAULT || p->density > DENSITY_COMFY) p->density = DENSITY_DEFAULT;
    p->last_notified = g_key_file_get_string(k, GROUP, "ultimo_aviso", NULL);
    if (!p->last_notified) p->last_notified = g_strdup("");
    p->auto_lock_set = g_key_file_has_key(k, GROUP, "bloqueio_automatico", NULL);
    p->auto_lock = get_int(k, "bloqueio_automatico", AUTOLOCK_IMMEDIATE);
    if (!valid_autolock(p->auto_lock)) p->auto_lock = AUTOLOCK_IMMEDIATE;
    p->pin_fails = MAX(0, get_int(k, "pin_erros", 0));
    p->pin_fail_wall = g_key_file_get_int64(k, GROUP, "pin_erro_relogio", NULL);
    p->pin_fail_mono = g_key_file_get_int64(k, GROUP, "pin_erro_monotonico", NULL);
    p->pin_fail_boot = g_key_file_get_string(k, GROUP, "pin_erro_boot", NULL);
    if (!p->pin_fail_boot) p->pin_fail_boot = g_strdup("");
    p->dismissed_tips = g_ptr_array_new_with_free_func(g_free);
    gsize n = 0;
    g_auto(GStrv) tips = g_key_file_get_string_list(k, GROUP, "dicas_dispensadas", &n, NULL);
    for (gsize i = 0; tips && i < n; i++) g_ptr_array_add(p->dismissed_tips, g_strdup(tips[i]));
    p->anticipate_pay_now = g_ptr_array_new_with_free_func(g_free);
    g_auto(GStrv) now = g_key_file_get_string_list(k, GROUP, "antecipar_com_a_conta", &n, NULL);
    for (gsize i = 0; now && i < n; i++) g_ptr_array_add(p->anticipate_pay_now, g_strdup(now[i]));
    return p;
}

gboolean prefs_save(Prefs *p, GError **error) {
    g_autoptr(GKeyFile) k = g_key_file_new();
    g_key_file_set_comment(k, NULL, NULL,
                           " Finan+ — configurações deste computador (não vão para o backup).\n"
                           " O PIN é guardado só como hash Argon2id.", NULL);
    g_key_file_set_string(k, GROUP, "pin", p->pin_hash);
    g_key_file_set_boolean(k, GROUP, "avisos", p->notifications);
    g_key_file_set_boolean(k, GROUP, "avisos_ao_entrar", p->notify_on_login);
    g_key_file_set_boolean(k, GROUP, "saldo_acumulado", p->accumulate_balance);
    g_key_file_set_boolean(k, GROUP, "avisos_contas", p->notify.bills);
    g_key_file_set_boolean(k, GROUP, "avisos_atrasadas", p->notify.overdue);
    g_key_file_set_boolean(k, GROUP, "avisos_receber", p->notify.income);
    g_key_file_set_boolean(k, GROUP, "avisos_faturas", p->notify.invoices);
    g_key_file_set_integer(k, GROUP, "avisos_antecedencia", p->notify.days_before);
    g_key_file_set_integer(k, GROUP, "avisos_dias", (int)p->notify.weekdays);
    g_key_file_set_boolean(k, GROUP, "avisos_no_dia_sempre", p->notify.today_any);
    g_key_file_set_boolean(k, GROUP, "assistente_categoria", p->assist_category);
    g_key_file_set_boolean(k, GROUP, "assistente_dicas", p->assist_tips);
    g_key_file_set_boolean(k, GROUP, "assistente_perguntas", p->assist_ask);
    g_key_file_set_integer(k, GROUP, "janela_largura", p->window_width);
    g_key_file_set_integer(k, GROUP, "janela_altura", p->window_height);
    g_key_file_set_boolean(k, GROUP, "janela_maximizada", p->window_maximized);
    g_key_file_set_boolean(k, GROUP, "barra_lateral_recolhida", p->sidebar_compact);
    g_key_file_set_boolean(k, GROUP, "categorias_migradas", p->cats_migrated);
    g_key_file_set_string(k, GROUP, "backup_auto_pasta", p->auto_backup_dir);
    g_key_file_set_integer(k, GROUP, "backup_auto_copias", p->auto_backup_keep);
    g_key_file_set_int64(k, GROUP, "backup_auto_ultima", p->auto_backup_last);
    g_key_file_set_string(k, GROUP, "backup_auto_arquivo", p->auto_backup_file);
    g_key_file_set_string(k, GROUP, "backup_auto_erro", p->auto_backup_error);
    g_key_file_set_integer(k, GROUP, "densidade", p->density);
    g_key_file_set_string(k, GROUP, "ultimo_aviso", p->last_notified);
    if (p->auto_lock_set) g_key_file_set_integer(k, GROUP, "bloqueio_automatico", p->auto_lock);
    g_key_file_set_integer(k, GROUP, "pin_erros", p->pin_fails);
    g_key_file_set_int64(k, GROUP, "pin_erro_relogio", p->pin_fail_wall);
    g_key_file_set_int64(k, GROUP, "pin_erro_monotonico", p->pin_fail_mono);
    g_key_file_set_string(k, GROUP, "pin_erro_boot", p->pin_fail_boot);
    /* guarda só as últimas 200 dicas dispensadas (os ids incluem o mês: as antigas deixam de importar) */
    guint start = p->dismissed_tips->len > MAX_DISMISSED ? p->dismissed_tips->len - MAX_DISMISSED : 0;
    g_key_file_set_string_list(k, GROUP, "dicas_dispensadas", (const char *const *)p->dismissed_tips->pdata + start,
                               p->dismissed_tips->len - start);
    if (p->anticipate_pay_now->len)
        g_key_file_set_string_list(k, GROUP, "antecipar_com_a_conta", (const char *const *)p->anticipate_pay_now->pdata, p->anticipate_pay_now->len);
    gsize len = 0;
    g_autofree char *data = g_key_file_to_data(k, &len, NULL);
    if (!g_file_set_contents_full(p->path, data, (gssize)len, G_FILE_SET_CONTENTS_CONSISTENT, 0600, error)) return FALSE;
    return TRUE;
}

void prefs_free(Prefs *p) {
    if (!p) return;
    g_free(p->pin_hash);
    g_free(p->last_notified);
    g_free(p->pin_fail_boot);
    g_free(p->auto_backup_dir);
    g_free(p->auto_backup_file);
    g_free(p->auto_backup_error);
    g_ptr_array_unref(p->dismissed_tips);
    g_ptr_array_unref(p->anticipate_pay_now);
    g_free(p->path);
    g_free(p);
}

gboolean prefs_tip_dismissed(const Prefs *p, const char *id) {
    for (guint i = 0; i < p->dismissed_tips->len; i++) if (strcmp(p->dismissed_tips->pdata[i], id) == 0) return TRUE;
    return FALSE;
}

void prefs_dismiss_tip(Prefs *p, const char *id) {
    if (!prefs_tip_dismissed(p, id)) g_ptr_array_add(p->dismissed_tips, g_strdup(id));
}

void prefs_restore_tip(Prefs *p, const char *id) {
    for (guint i = 0; i < p->dismissed_tips->len; i++)
        if (strcmp(p->dismissed_tips->pdata[i], id) == 0) { g_ptr_array_remove_index(p->dismissed_tips, i); return; }
}

gboolean prefs_anticipate_pay_now(const Prefs *p, const char *card_id) {
    return g_ptr_array_find_with_equal_func(p->anticipate_pay_now, card_id, g_str_equal, NULL);
}

void prefs_set_anticipate_pay_now(Prefs *p, const char *card_id, gboolean on) {
    guint i;
    gboolean has = g_ptr_array_find_with_equal_func(p->anticipate_pay_now, card_id, g_str_equal, &i);
    if (on && !has) g_ptr_array_add(p->anticipate_pay_now, g_strdup(card_id));
    else if (!on && has) g_ptr_array_remove_index(p->anticipate_pay_now, i);
}

gboolean pin_valid_format(const char *pin) {
    size_t n = pin ? strlen(pin) : 0;
    if (n < 4 || n > 8) return FALSE;
    for (size_t i = 0; i < n; i++) if (!g_ascii_isdigit(pin[i])) return FALSE;
    return TRUE;
}

char *pin_hash(const char *pin) {
    if (sodium_init() < 0) return NULL;
    char out[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(out, pin, strlen(pin), crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
        return NULL;
    return g_strdup(out);
}

gboolean pin_verify(const char *pin, const char *hash) {
    if (!hash || !*hash || sodium_init() < 0) return FALSE;
    return crypto_pwhash_str_verify(hash, pin, strlen(pin)) == 0;
}

int pin_delay_seconds(int fails) {
    if (fails < PIN_FREE_TRIES) return 0;
    int k = MIN(fails - PIN_FREE_TRIES, 10);
    return MIN(30 << k, PIN_MAX_WAIT_S);
}

char *linux_boot_id(void) {
    g_autofree char *s = NULL;
    if (!g_file_get_contents("/proc/sys/kernel/random/boot_id", &s, NULL, NULL)) return g_strdup("");
    return g_strdup(g_strstrip(s));
}

int pin_wait_seconds_at(const Prefs *p, gint64 now_wall, gint64 now_mono, const char *boot) {
    gint64 delay = (gint64)pin_delay_seconds(p->pin_fails) * G_USEC_PER_SEC;
    if (delay == 0) return 0;
    gboolean same_boot = boot && *boot && p->pin_fail_boot && !strcmp(boot, p->pin_fail_boot);
    gint64 rem = same_boot ? p->pin_fail_mono + delay - now_mono : p->pin_fail_wall + delay - now_wall;
    rem = CLAMP(rem, 0, delay); /* atrasar o relógio não aumenta a espera além do previsto */
    return (int)((rem + G_USEC_PER_SEC - 1) / G_USEC_PER_SEC);
}

int pin_wait_seconds(const Prefs *p) {
    g_autofree char *boot = linux_boot_id();
    return pin_wait_seconds_at(p, g_get_real_time(), g_get_monotonic_time(), boot);
}

void pin_attempt_at(Prefs *p, gint64 now_wall, gint64 now_mono, const char *boot) {
    p->pin_fails++;
    p->pin_fail_wall = now_wall;
    p->pin_fail_mono = now_mono;
    g_free(p->pin_fail_boot);
    p->pin_fail_boot = g_strdup(boot ? boot : "");
}

void pin_attempt(Prefs *p) {
    g_autofree char *boot = linux_boot_id();
    pin_attempt_at(p, g_get_real_time(), g_get_monotonic_time(), boot);
    prefs_save(p, NULL);
}

void pin_reset_fails(Prefs *p) {
    if (p->pin_fails == 0) return;
    p->pin_fails = 0;
    p->pin_fail_wall = p->pin_fail_mono = 0;
    g_free(p->pin_fail_boot);
    p->pin_fail_boot = g_strdup("");
    prefs_save(p, NULL);
}
