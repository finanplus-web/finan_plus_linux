/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Modelo de dados do Finan+ (o mesmo do app Android e do backup JSON do Finan+ web).
 * Todo valor em dinheiro é int64 em centavos: nada de ponto flutuante.
 * Datas são dias desde 1970-01-01 (Day) e meses são ano*12 + (mês-1) (Ym).
 * Strings nunca são NULL: campo vazio = "".
 */
#pragma once
#include <glib.h>
#include <stdint.h>

G_BEGIN_DECLS

typedef int64_t Cents;
typedef int32_t Day;
typedef int32_t Ym;
#define DAY_NONE INT32_MIN
#define YM_NONE INT32_MIN

/* ---------------------------------------------------------------- datas (date.c) */
Day day_from_ymd(int y, int m, int d);
void day_to_ymd(Day day, int *y, int *m, int *d);
int day_year(Day d);
int day_month(Day d);
int day_dom(Day d);
/* 1 = segunda … 7 = domingo */
int day_weekday(Day d);
Ym day_ym(Day d);
Ym ym_make(int y, int m);
int ym_year(Ym ym);
int ym_month(Ym ym);
int ym_len(Ym ym);
Day ym_first(Ym ym);
Day ym_last(Ym ym);
/* dia [day] do mês, limitado ao último dia (31 → 28/29/30) */
Day ym_day_clamped(Ym ym, int day);
/* soma meses mantendo o dia quando possível (31/jan + 1 → 28/fev) */
Day day_plus_months_clamped(Day d, int n);
/* data de hoje no fuso local do sistema */
Day day_today(void);
gboolean day_is_valid_ymd(int y, int m, int d);
/* "AAAA-MM-DD" estrito */
gboolean day_parse_iso(const char *s, Day *out);
/* "DD/MM/AAAA" (também aceita D/M/AAAA) */
gboolean day_parse_br(const char *s, Day *out);
/* buffers de pelo menos 11 bytes */
char *day_iso(Day d, char *buf);
char *day_br(Day d, char *buf);
/* "DD/MM" (6 bytes) */
char *day_br_short(Day d, char *buf);
/* "AAAA-MM" (8 bytes) */
char *ym_iso(Ym ym, char *buf);
gboolean ym_parse_iso(const char *s, Ym *out);

/* nomes em português, sem depender do idioma do sistema */
extern const char *const BR_MONTHS[12];
extern const char *const BR_MONTHS_SHORT[12];
/* "março" */
const char *br_month(Ym ym);
/* "março de 2026" (g_free) */
char *br_month_year(Ym ym);
/* "03 de Outubro de 2026" (g_free) */
char *br_full_date(Day d);
/* "mar de 2026" (g_free) */
char *br_month_label(Ym ym);

/* ---------------------------------------------------------------- modelo */
typedef enum { KIND_INCOME = 0, KIND_EXPENSE = 1 } Kind;
const char *kind_json(Kind k);
gboolean kind_parse(const char *s, Kind *out);

typedef enum {
    /* mesma ordem e nomes do app Android: Sistema, Claro, OLED Cinza e os temas pastel, cada um em versão clara e
     * OLED (preto puro). Gruvbox, Gruvbox OLED, Tokyo Night e Nord saíram e viram OLED Cinza. */
    THEME_AUTO, THEME_LIGHT, THEME_OLED,
    THEME_LAVANDA, THEME_LAVANDA_OLED, THEME_SALVIA, THEME_SALVIA_OLED,
    THEME_PESSEGO, THEME_PESSEGO_OLED, THEME_CEU, THEME_CEU_OLED, THEME_COUNT
} ThemeId;
/* primeiro tema pastel: dali em diante vêm em pares (claro, OLED) */
#define THEME_FIRST_PASTEL THEME_LAVANDA
const char *theme_json(ThemeId t);
const char *theme_label(ThemeId t);
ThemeId theme_parse(const char *s);

typedef struct {
    char *id;
    Kind kind;
    Cents value;
    Day date;
    char *desc;
    char *category;
    gboolean paid;
    char *account_id;
    /* compra feita no cartão (entra na fatura) */
    char *card_id;
    /* pagamento da fatura deste cartão (debita a conta, não é despesa nova) */
    char *card_payment;
    char *recurring_id;
    char *group_id;
    int parcel_n;
    int parcel_total;
    /* data prevista preservada quando um lançamento pendente é realizado em outro dia (DAY_NONE = não há) */
    Day scheduled_date;
    /* reserva para meta (Android 1.7): dinheiro que saiu da conta para a meta (despesa) ou voltou dela (receita).
     * Mexe no saldo da conta, mas não é gasto nem ganho. */
    char *goal_id;
    /* transferência entre contas (Android 1.13): os dois lados têm o mesmo id. Mexe no saldo de cada conta,
     * mas não é gasto nem ganho. */
    char *transfer_id;
    /* anotação livre (Finan+ web 1.7), fora de qualquer cálculo; até NOTE_MAX caracteres */
    char *note;
    /* fatura escolhida à mão numa compra no cartão (FATURA-DA-COMPRA.md), como mês; YM_NONE = pela data e o
     * fechamento. Para quando o banco fecha em outro dia, no meio do dia ou lança a compra com atraso. */
    Ym invoice;
} Tx;

/* pagamento de fatura (debita a conta, não é despesa nova) */
#define tx_is_payment(t) ((t)->card_payment[0] != '\0')
#define tx_is_goal(t) ((t)->goal_id[0] != '\0')
#define tx_is_transfer(t) ((t)->transfer_id[0] != '\0')
/* receita ou despesa de verdade: ficam de fora pagamento de fatura, reserva para meta e transferência */
#define tx_is_flow(t) (!tx_is_payment(t) && !tx_is_goal(t) && !tx_is_transfer(t))
#define tx_is_card(t) ((t)->card_id[0] != '\0')
/* estorno no cartão (Android 1.14): crédito na fatura, uma despesa do cartão com valor negativo */
#define tx_is_refund(t) (tx_is_card(t) && (t)->kind == KIND_EXPENSE && (t)->value < 0)
#define NOTE_MAX 1000

/* in_total: a conta entra no Saldo atual e no Previsto do Início (padrão). Desligado, ela fica isolada desses totais
 * (reserva, investimento, vale-refeição), mas continua em Meu dinheiro com o próprio saldo (SALDO-ISOLADO.md). */
typedef struct { char *id; char *name; Cents initial; gboolean in_total; } Account;
typedef struct { char *id; char *name; Cents limit; int close; int due; } Card;
typedef struct { Ym ym; Cents value; } GoalMark;
typedef struct {
    char *id; char *name; Cents target; Cents saved; Day deadline; Cents monthly;
    /* metas mês a mês (METAS.md): conta de onde sai o valor (vazio = a do último depósito ou a primeira) */
    char *account;
    /* guardada por fora (cofrinho, outro banco): marcar um mês não mexe no saldo */
    gboolean outside;
    /* o que foi guardado sem sair de uma conta, por mês (GoalMark, em ordem) */
    GArray *marks;
    /* meses resolvidos com menos do que o combinado: pulados ou guardados em parte (Ym, em ordem) */
    GArray *closed;
} Goal;
/* Simulação "E se eu economizar…" ou "Quanto tempo para comprar…" (buy) salva para rever. Não mexe em nada:
 * começar com start, guardar per por months meses e chegar em target. */
typedef struct { char *id; char *name; Cents start, per; int months; Cents target; Day created; gboolean buy; } Simulation;
typedef struct {
    char *id;
    Kind kind;
    char *desc;
    Cents value;
    char *category;
    char *account_id;
    char *card_id;
    /* 1..31, limitado ao último dia de cada mês */
    int day;
    gboolean active;
    Day start;
    Ym last;
} Recurring;
typedef struct { char *category; Cents value; } Limit;

/* Despesas compartilhadas (Android 1.8, DESPESAS-COMPARTILHADAS.md): quem pagou e a parte de cada um.
 * Não mexem no saldo nem nos lançamentos: é um controle de quem deve a quem. */
typedef struct { char *id; char *name; Cents share; } SharedPerson;
typedef struct { char *id; char *person_id; Cents value; Day date; } SharedPayment;
typedef enum { SPLIT_EQUAL, SPLIT_CUSTOM } SplitMode;
typedef struct {
    char *id;
    char *name;
    Cents total;
    Day date;
    char *payer_id;
    GPtrArray *people;   /* SharedPerson* */
    SplitMode split;
    char *note;
    /* comprovante: o arquivo fica só no aparelho Android; aqui só o nome vai e volta no backup */
    char *receipt, *receipt_type;
    GPtrArray *payments; /* SharedPayment* */
} SharedExpense;
SharedPerson *shared_person_new(const char *id, const char *name, Cents share);
SharedPayment *shared_payment_new(const char *id, const char *person_id, Cents value, Day date);
SharedExpense *shared_expense_new(const char *id, const char *name, Cents total, Day date, const char *payer_id, SplitMode split);
SharedExpense *shared_expense_copy(const SharedExpense *e);
void shared_expense_free(SharedExpense *e);

/* Estado completo do app. É o que vai para o backup JSON (compatível com o Finan+ web). */
typedef struct {
    GPtrArray *txs;       /* Tx* */
    GPtrArray *goals;     /* Goal* */
    GPtrArray *accounts;  /* Account* (sempre pelo menos 1) */
    GPtrArray *cards;     /* Card* */
    GPtrArray *recurring; /* Recurring* */
    GPtrArray *cats[2];   /* char*, indexado por Kind */
    GPtrArray *limits;    /* Limit*, na ordem em que foram criados */
    gboolean privacy;
    /* minutos sem usar até bloquear; 0 = desativado */
    int auto_lock;
    ThemeId theme;
    /* despesas compartilhadas (Android 1.8): SharedExpense* */
    GPtrArray *shared;
    /* recursos ocultos (Android 1.16, RECURSOS.md): só esconde da tela, não apaga nada (char*) */
    GPtrArray *hidden_features;
    /* simulações salvas (SIMULADOR.md): Simulation* */
    GPtrArray *sims;
} AppState;

#define MAIN_ACCOUNT "main"
#define CARD_PAYMENT_CAT "Pagamento de fatura"
#define GOAL_CAT "Metas"
#define TRANSFER_CAT "Transferência"
extern const int AUTOLOCK_OPTIONS[5];
extern const char *const DEFAULT_EXPENSE[8];
extern const char *const DEFAULT_INCOME[4];

Tx *tx_new(const char *id, Kind kind, Cents value, Day date, const char *desc, const char *category,
           gboolean paid, const char *account_id, const char *card_id);
Tx *tx_copy(const Tx *t);
void tx_free(Tx *t);
void tx_set_str(char **field, const char *v);

Account *account_new(const char *id, const char *name, Cents initial);
void account_free(Account *a);
Card *card_new(const char *id, const char *name, Cents limit, int close, int due);
void card_free(Card *c);
Goal *goal_new(const char *id, const char *name, Cents target, Cents saved, Day deadline, Cents monthly);
Goal *goal_copy(const Goal *g);
void goal_free(Goal *g);
/* guardado por fora no mês; 0 = nada. goal_set_mark com 0 apaga */
Cents goal_mark(const Goal *g, Ym ym);
void goal_set_mark(Goal *g, Ym ym, Cents value);
gboolean goal_closed(const Goal *g, Ym ym);
void goal_set_closed(Goal *g, Ym ym, gboolean closed);
Simulation *simulation_new(const char *id, const char *name, Cents start, Cents per, int months, Cents target, Day created, gboolean buy);
void simulation_free(Simulation *x);
Simulation *app_simulation(const AppState *s, const char *id);
Recurring *recurring_new(const char *id, Kind kind, const char *desc, Cents value, const char *category,
                         const char *account_id, const char *card_id, int day, gboolean active, Day start, Ym last);
void recurring_free(Recurring *r);
Limit *limit_new(const char *category, Cents value);
void limit_free(Limit *l);

/* estado vazio: só "Conta principal" e as categorias padrão */
AppState *app_state_new(void);
/* estado sem nada (sem conta, sem categorias), usado pelo leitor de backup */
AppState *app_state_new_empty(void);
AppState *app_state_copy(const AppState *s);
void app_state_free(AppState *s);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(AppState, app_state_free)

Account *app_account(const AppState *s, const char *id);
Card *app_card(const AppState *s, const char *id);
Tx *app_tx(const AppState *s, const char *id);
Goal *app_goal(const AppState *s, const char *id);
Recurring *app_recurring(const AppState *s, const char *id);
/* limite da categoria; FALSE se não houver */
gboolean app_limit(const AppState *s, const char *cat, Cents *out);
gboolean app_has_category(const AppState *s, Kind k, const char *name);
const char *app_first_category(const AppState *s, Kind k);

/* Quantidades máximas aceitas num backup externo (iguais ao Android, AppState.Limits). O app também
 * não deixa criar além delas, para que todo backup gerado por ele possa ser restaurado. */
#define LIMIT_TXS 50000
#define LIMIT_ACCOUNTS 100
#define LIMIT_CARDS 100
#define LIMIT_RECURRING 1000
#define LIMIT_GOALS 1000
#define LIMIT_CATEGORIES 500
#define LIMIT_SHARED 1000
#define LIMIT_SIMS 200
/* quantidades de cada coleção (lançamentos, contas, cartões, recorrências, metas, categorias de despesa/receita) */
typedef struct { guint txs, accounts, cards, recurring, goals, cats[2], sims; } AppCounts;
AppCounts app_counts(const AppState *s);
/* Mensagem (estática) se passar de [before] para [after] cria itens além dos limites; NULL = dentro.
 * Só conta quando a coleção cresce: quem já tinha mais itens continua editando normalmente. */
const char *app_growth_error(AppCounts before, AppCounts after);
/* Valores e somas cabem no maior inteiro exato do Finan+ web (Number.MAX_SAFE_INTEGER, em centavos),
 * trocando os valores [minus] por [plus] (absolutos; 0 = nada). */
#define MONEY_SAFE_TOTAL G_GINT64_CONSTANT(9007199254740991)
#define MONEY_MAX_ABS G_GINT64_CONSTANT(999999999999999)
gboolean app_money_fits(const AppState *s, Cents minus, Cents plus);

/* ids únicos (tempo + sequência + aleatório, base 36), g_free */
char *ids_new(void);

/* ---------------------------------------------------------------- dinheiro (money.c) */
/* "R$ 1.234,56" / "− R$ 0,50" — formatação própria, não depende do idioma. buf ≥ 32 */
char *money_format(Cents c, char *buf);
char *money_fmt(Cents c); /* g_free */
/* valor para campo de edição: "1500,50". buf ≥ 32 */
char *money_input(Cents c, char *buf);
/* centavos → "12.50" (para o JSON). buf ≥ 32 */
char *money_reais_json(Cents c, char *buf);
/* reais (double do JSON) → centavos, arredondando como Math.round do Kotlin */
Cents money_from_reais(double d);
/* Decimal em texto ("12.345", "1e3", "-0.5") → centavos, metade para cima (HALF_UP, como o BigDecimal do Android),
 * sem multiplicar ponto flutuante (1.005 * 100 dava 100,4999…). FALSE se inválido ou acima de MONEY_MAX_ABS. */
gboolean money_from_decimal(const char *text, Cents *out);
/* Aceita "1.500,50", "1500,50", "1500.50", "1,500.25", "R$ 2.000", "-50". */
gboolean money_parse(const char *input, Cents *out);

/* Formatação que respeita "Ocultar valores": a interface escolhe uma das duas. */
typedef char *(*MoneyFmt)(Cents c);
char *money_fmt_hidden(Cents c);

/* ---------------------------------------------------------------- utilidades de texto */
/* aparar espaços e limitar a [max] caracteres (UTF-8), g_free */
char *str_clean(const char *s, int max);
/* comparação de nomes sem diferenciar maiúscula (Unicode) */
gboolean str_same_ci(const char *a, const char *b);

G_END_DECLS
