/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Configurações que pertencem a ESTE computador e nunca vão para o backup:
 * PIN, avisos de vencimento, opções do assistente, dicas dispensadas e tamanho da janela.
 * Ficam em ~/.config/finan-plus/aparelho.ini (permissão 0600).
 *
 * O PIN é guardado só como hash Argon2id (libsodium, crypto_pwhash_str), com sal aleatório.
 */
#pragma once
#include <glib.h>

G_BEGIN_DECLS

/* Avisos sob medida (Android 1.17, NotifyRules.kt): o que entra no aviso diário e em que dias ele sai */
typedef struct {
    gboolean bills;      /* contas a pagar que vencem dentro da antecedência */
    gboolean overdue;    /* contas a pagar já vencidas */
    gboolean income;     /* valores a receber */
    gboolean invoices;   /* faturas de cartão */
    int days_before;     /* 0 = só no dia; NOTIFY_DAYS_BEFORE_OPTIONS */
    guint weekdays;      /* bit d (1 = segunda … 7 = domingo) ligado = o aviso sai nesse dia */
    gboolean today_any;  /* fora dos dias escolhidos, avisa mesmo assim o que vence no próprio dia */
} NotifyOptions;

#define NOTIFY_ALL_DAYS 0xFEu
extern const int NOTIFY_DAYS_BEFORE_OPTIONS[6];
void notify_options_default(NotifyOptions *o);
/* "Todos os dias", "Dias úteis", "Fins de semana", "Seg, Qua, Sex" ou "Nenhum dia". g_free */
char *notify_days_label(guint weekdays);
/* "Só no dia do vencimento", "1 dia antes", "N dias antes". g_free */
char *notify_days_before_label(int n);

typedef struct {
    char *pin_hash;           /* "" = sem PIN */
    gboolean notifications;   /* avisos de vencimento */
    gboolean notify_on_login; /* também ao entrar na sessão (arquivo de início automático) */
    NotifyOptions notify;
    gboolean accumulate_balance; /* saldo acumulado entre os meses em Lançamentos e no Resumo (Android 1.18) */
    gboolean assist_category;
    gboolean assist_tips;
    gboolean assist_ask;
    GPtrArray *dismissed_tips; /* char* */
    /* cartões em que a última antecipação foi paga na hora, com o saldo da conta (ANTECIPAR.md): char* */
    GPtrArray *anticipate_pay_now;
    int window_width;
    int window_height;
    gboolean window_maximized;
    gboolean sidebar_compact; /* barra lateral recolhida: só os ícones */
    /* Backup automático (BACKUP-AUTOMATICO.md): pasta ("" = desligado), cópias guardadas, última cópia e erro.
     * A senha fica cifrada com a chave dos dados (store.h), nunca aqui. */
    gboolean cats_migrated; /* migração das categorias da 1.11 do Android já feita neste computador */
    char *auto_backup_dir;
    int auto_backup_keep;
    gint64 auto_backup_last;   /* g_get_real_time() da última cópia; 0 = nunca */
    char *auto_backup_file;
    char *auto_backup_error;
    /* espaçamento da interface (só neste computador): DENSITY_DEFAULT, DENSITY_COMPACT ou DENSITY_COMFY */
    int density;
    char *last_notified;       /* "AAAA-MM-DD" do último aviso, para não repetir no mesmo dia */
    /* Bloqueio automático (só neste computador; restaurar um backup não muda a segurança):
     * AUTOLOCK_IMMEDIATE, minutos sem usar (1, 5, 15, 30) ou AUTOLOCK_ON_OPEN. */
    int auto_lock;
    /* FALSE até a migração da 1.2.0 (o valor antigo vinha dos dados, que vão para o backup) */
    gboolean auto_lock_set;
    /* tentativas de PIN erradas seguidas, gravadas para que fechar o app não zere a espera */
    int pin_fails;
    gint64 pin_fail_wall;  /* g_get_real_time() da última tentativa */
    gint64 pin_fail_mono;  /* g_get_monotonic_time() da última tentativa */
    char *pin_fail_boot;   /* boot_id do Linux na última tentativa ("" = desconhecido) */
    char *path;
} Prefs;

enum { DENSITY_DEFAULT = 0, DENSITY_COMPACT = 1, DENSITY_COMFY = 2 };

#define AUTOLOCK_ON_OPEN (-1)
#define AUTOLOCK_IMMEDIATE 0
/* opções na ordem do seletor de Ajustes */
extern const int DEVICE_AUTOLOCK_OPTIONS[6];
extern const char *const DEVICE_AUTOLOCK_LABELS[6];

Prefs *prefs_load(const char *dir);
gboolean prefs_save(Prefs *p, GError **error);
void prefs_free(Prefs *p);
#define prefs_has_pin(p) ((p)->pin_hash && (p)->pin_hash[0])
gboolean prefs_tip_dismissed(const Prefs *p, const char *id);
gboolean prefs_anticipate_pay_now(const Prefs *p, const char *card_id);
void prefs_set_anticipate_pay_now(Prefs *p, const char *card_id, gboolean on);
void prefs_dismiss_tip(Prefs *p, const char *id);
void prefs_restore_tip(Prefs *p, const char *id);

/* PIN: 4 a 8 números */
gboolean pin_valid_format(const char *pin);
/* hash Argon2id (lento de propósito: ~0,1–0,5 s). g_free; NULL se faltar memória. */
char *pin_hash(const char *pin);
gboolean pin_verify(const char *pin, const char *hash);

/* Limite de tentativas, como no app Android 1.1.1: depois de 5 PINs errados seguidos, cada nova
 * tentativa espera 30 s, 1 min, 2 min… (dobrando, até 1 hora). A contagem fica gravada em aparelho.ini:
 * fechar o app ou reiniciar o computador não zera a espera. A tentativa é contada ANTES da conferência
 * (fechar o app no meio da verificação não escapa da contagem); acertar zera. */
#define PIN_FREE_TRIES 5
#define PIN_MAX_WAIT_S 3600
/* espera depois de [fails] erros seguidos (segundos) */
int pin_delay_seconds(int fails);
/* segundos que ainda faltam para poder tentar. Mesmo boot: relógio monotônico (mudar a hora do
 * computador não adianta); outro boot: relógio de parede. Nunca mais que a espera prevista. */
int pin_wait_seconds(const Prefs *p);
int pin_wait_seconds_at(const Prefs *p, gint64 now_wall, gint64 now_mono, const char *boot);
/* conta uma tentativa (antes de conferir) e grava */
void pin_attempt(Prefs *p);
void pin_attempt_at(Prefs *p, gint64 now_wall, gint64 now_mono, const char *boot);
/* PIN certo, PIN removido ou "Apagar tudo": zera a contagem e grava */
void pin_reset_fails(Prefs *p);
/* boot_id do Linux (g_free; "" se não houver) */
char *linux_boot_id(void);

G_END_DECLS
