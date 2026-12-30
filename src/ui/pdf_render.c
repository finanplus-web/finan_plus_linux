/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Relatório financeiro em PDF (A4 retrato), desenhado com Cairo e Pango: o mesmo desenho do app Android.
 * Os números vêm de core/report.c (testado). Não depende da janela: os testes também geram PDFs.
 *
 * A primeira página abre com o saldo do período gigante sobre o fundo do Início; as outras têm fundo branco,
 * para gastar menos tinta. As peças do desenho estão em draw.c.
 */
#include "core/assist.h"
#include "categories.h"
#include "draw.h"
#include "pdf.h"
#include "core/report.h"
#include <math.h>
#include <string.h>

void chart_donut(cairo_t *cr, double cx, double cy, double d, double thick, const Cents *values, const guint32 *colors, int n, Cents total) {
    double r = d / 2 - thick / 2;
    double start = -G_PI / 2;
    cairo_set_line_width(cr, thick);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    if (total <= 0) {
        theme_cairo(cr, 0x33888888);
        cairo_new_path(cr);
        cairo_arc(cr, cx, cy, r, 0, 2 * G_PI);
        cairo_stroke(cr);
        return;
    }
    for (int i = 0; i < n; i++) {
        double sweep = 2 * G_PI * values[i] / total;
        if (sweep <= 0) continue;
        theme_cairo(cr, colors[i]);
        cairo_new_path(cr); /* não liga o arco ao ponto atual (ex.: fim de um texto) */
        double gap = n > 1 ? 0.014 : 0;
        cairo_arc(cr, cx, cy, r, start, start + MAX(sweep - gap, 0.009));
        cairo_stroke(cr);
        start += sweep;
    }
}

typedef struct { const Report *r; const AppState *s; Day today; gboolean txs; } Ctx;

/* "37,5%" */
static char *pct(double v) {
    char *s = g_strdup_printf("%.1f%%", floor(v * 10 + 0.5) / 10.0);
    for (char *q = s; *q; q++) if (*q == '.') *q = ',';
    return s;
}

static char *change_text(gboolean ok, double v) {
    if (!ok) return g_strdup("sem base no período anterior");
    if (floor(fabs(v) * 10 + 0.5) == 0) return g_strdup("igual ao período anterior");
    g_autofree char *p = pct(fabs(v));
    return g_strdup_printf("%s %s que no período anterior", p, v > 0 ? "a mais" : "a menos");
}

static char *result_text(const Report *r) {
    double rate;
    if (r->income <= 0 && r->expense <= 0) return g_strdup("Nada recebido nem pago no período.");
    if (r->income <= 0) return g_strdup("Nenhuma receita recebida no período.");
    if (report_balance(r) < 0) return g_strdup("As despesas passaram das receitas.");
    if (report_balance(r) == 0 || !report_savings_rate(r, &rate)) return g_strdup("Saiu o mesmo valor que entrou.");
    g_autofree char *p = pct(rate);
    return g_strdup_printf("Sobraram %s do que entrou.", p);
}

static char *month_title(Ym ym) {
    g_autofree char *m = br_month_year(ym);
    m[0] = g_ascii_toupper(m[0]);
    return g_steal_pointer(&m);
}

/* ---------------------------------------------------------------- primeira página */

static void top(Pen *p, const Ctx *c) {
    const Report *r = c->r;
    Ink *k = &p->ink;
    char a[11], b[11];
    ink_backdrop(k, PEN_W, 720, GROUND_BASE, INK_WHITE);
    g_autoptr(GDateTime) now = g_date_time_new_now_local();
    g_autofree char *gen = g_strdup_printf("Gerado em %s às %02d:%02d", day_br(c->today, a), g_date_time_get_hour(now), g_date_time_get_minute(now));
    pen_brand(p, gen);
    p->y += ink_text(k, "Relatório financeiro", PEN_M + 4, p->y, 31, 700, k->pal->text, AL_LEFT, 0) + 2;
    g_autofree char *nd = br_plural(r->days, "dia", "dias");
    g_autofree char *per = g_strdup_printf("%s a %s · %s", day_br(r->from, a), day_br(r->to, b), nd);
    p->y += ink_text(k, per, PEN_M + 4, p->y, 15, 400, INK_SOFT, AL_LEFT, 0) + 22;
    p->y += ink_text(k, "Saldo do período", PEN_M + 4, p->y, 16, 500, k->pal->text, AL_LEFT, 0);
    g_autofree char *bal = money_fmt(report_balance(r)), *res = result_text(r);
    p->y += ink_value(k, bal, PEN_M + 1, p->y, 76, PEN_CW - 8, k->pal->text, 700, AL_LEFT);
    p->y += ink_text(k, res, PEN_M + 4, p->y, 16, 400, INK_SOFT, AL_LEFT, 0) + 18;

    double w2 = (PEN_CW - 10) / 2, v1 = 0, v2 = 0;
    gboolean ok1 = report_change(r->income, r->prev_income, &v1), ok2 = report_change(r->expense, r->prev_expense, &v2);
    g_autofree char *inc = money_fmt(r->income), *exp = money_fmt(r->expense), *s1 = change_text(ok1, v1), *s2 = change_text(ok2, v2);
    pen_inset(p, PEN_M, w2, 95, "Receitas", inc, s1, 24, "arrow-upward", k->pal->green_strong);
    pen_inset(p, PEN_M + w2 + 10, w2, 95, "Despesas", exp, s2, 24, "arrow-downward", k->pal->red_strong);
    p->y += 109;
    double w4 = (PEN_CW - 30) / 4;
    g_autofree char *pi = money_fmt(r->pending_income), *pe = money_fmt(r->pending_expense), *av = money_fmt(report_daily_average(r));
    g_autofree char *n = g_strdup_printf("%u", r->txs->len);
    const char *const labels[4] = {"A receber", "A pagar", "Média por dia", "Lançamentos"}, *vals[4] = {pi, pe, av, n};
    for (int i = 0; i < 4; i++) pen_inset(p, PEN_M + i * (w4 + 10), w4, 68, labels[i], vals[i], NULL, 18, NULL, 0);
    p->y += 82;
}

/* ---------------------------------------------------------------- categorias */

typedef struct { GPtrArray *rows; guint32 *colors; Cents max; } Cats;

static void cat_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const Cats *c = data;
    const CategoryRow *row = c->rows->pdata[i];
    Ink *k = &p->ink;
    const char *tone = category_color(row->name), *ic = category_icon(row->name);
    guint32 wash = ink_wash(k->pal, tone), full = theme_tone(k->pal, tone);
    if (ic) { g_autofree char *fill = g_strdup_printf("%s-fill", ic); ink_dot(k, fill, x0, y + 13.5, 40, full, wash); }
    else ink_initial(k, row->name, x0 + 20, y + 33.5, 40, full, wash);
    double x = x0 + 54;
    g_autofree char *v = money_fmt(row->value), *pc = pct(row->percent), *avg = money_fmt(row->monthly_average);
    ink_text(k, v, x1, y + 9, 15, 700, k->pal->text, AL_RIGHT, 0);
    double px = x1 - MAX(114, ink_width(k, v, 15, 700) + 12);
    ink_text(k, pc, px, y + 10.5, 13, 400, k->pal->muted, AL_RIGHT, 0);
    ink_text(k, row->name, x, y + 9, 15, 500, k->pal->text, AL_LEFT, px - 56 - x);
    ink_bar(k, x, y + 33, x1 - x, 8, c->max > 0 ? (double)row->value / c->max : 0, c->colors[i], k->pal->track);
    g_autofree char *cnt = br_plural(row->count, "lançamento", "lançamentos");
    g_autofree char *sub = g_strdup_printf("%s · média de %s por mês", cnt, avg);
    ink_text(k, sub, x, y + 44, 12, 400, k->pal->muted, AL_LEFT, 0);
    if (row->has_limit) {
        gboolean over = category_over_limit(row);
        g_autofree char *lm = money_fmt(row->monthly_limit);
        g_autofree char *lt = g_strdup_printf(" · limite de %s%s", lm, over ? ", acima" : "");
        double sx = x + ink_width(k, sub, 12, 400);
        ink_text(k, lt, sx, y + 44, 12, 500, over ? k->pal->red_strong : k->pal->muted, AL_LEFT, x1 - sx);
    }
}

static void categories(Pen *p, GPtrArray *rows) {
    g_autofree const char **names = g_new0(const char *, rows->len);
    g_autofree guint32 *colors = g_new0(guint32, rows->len);
    Cats c = {rows, colors, 0};
    for (guint i = 0; i < rows->len; i++) {
        const CategoryRow *r = rows->pdata[i];
        names[i] = r->name;
        c.max = MAX(c.max, r->value);
    }
    category_bar_colors(p->ink.pal, names, (int)rows->len, colors); /* as mesmas cores do Resumo */
    pen_panel(p, (int)rows->len, 67, 20, cat_row, 0, NULL, &c);
}

/* ---------------------------------------------------------------- mês a mês */

/* coluna com o topo arredondado, apoiada no eixo */
static void column(Ink *k, double x, double base, double w, double h, guint32 color) {
    double r = MIN(14, MIN(w / 2, h));
    ink_rect(k, x, base - h, w, h, r, color);
    if (h > r) ink_rect(k, x, base - h + r, w, h - r, MIN(4, (h - r) / 2), color);
}

static void month_chart(Pen *p, const Report *r) {
    Ink *k = &p->ink;
    guint all = r->months->len, first = all > REPORT_MAX_CHART_MONTHS ? all - REPORT_MAX_CHART_MONTHS : 0, n = all - first;
    Cents max = 0;
    for (guint i = first; i < all; i++) {
        const MonthRow *m = &g_array_index(r->months, MonthRow, i);
        max = MAX(max, MAX(m->income, m->expense));
    }
    Cents step = report_nice_step(max, 4), topv = MAX(step, ((max + step - 1) / step) * step);
    double ch = 200;
    pen_need(p, ch + 112);
    double y = p->y, x0 = PEN_M + 20, x1 = PEN_W - PEN_M - 20, y1 = y + 36 + ch;
    ink_rect(k, PEN_M, y, PEN_CW, ch + 96, 26, INK_PANEL);
    for (Cents v = 0; v <= topv; v += step) {
        double yy = y1 - ch * v / topv;
        ink_line(k, x0, x1, yy, 1);
        g_autofree char *t = report_compact(v);
        ink_text(k, t, x0, yy - 17, 12, 400, k->pal->muted, AL_LEFT, 0);
    }
    double left = x0 + 80, slot = (x1 - left) / n, bw = MIN(44, slot * 0.34), gap = bw >= 30 ? 14 : MIN(3, slot * 0.06);
    for (guint i = 0; i < n; i++) {
        const MonthRow *m = &g_array_index(r->months, MonthRow, first + i);
        double cx = left + slot * (i + 0.5);
        const struct { double x; Cents v; guint32 c; } col[2] = {{cx - gap / 2 - bw, m->income, k->pal->green}, {cx + gap / 2, m->expense, k->pal->red}};
        for (int j = 0; j < 2; j++) {
            if (col[j].v <= 0) continue;
            double h = MAX(2, ch * col[j].v / topv);
            column(k, col[j].x, y1, bw, h, col[j].c);
            /* o valor em cima da barra só quando cabe sem encostar no vizinho */
            g_autofree char *t = money_fmt(col[j].v);
            if (n <= 3) ink_value(k, t, col[j].x + bw / 2, y1 - h - 19, 12, bw + gap + 10, col[j].c, 500, AL_CENTER);
        }
        if (n > 12 && i % 2) continue;
        g_autofree char *full = g_strdup(BR_MONTHS[ym_month(m->ym) - 1]);
        full[0] = g_ascii_toupper(full[0]);
        g_autofree char *lab = n <= 4 ? g_steal_pointer(&full) : g_strdup_printf("%s/%02d", BR_MONTHS_SHORT[ym_month(m->ym) - 1], ym_year(m->ym) % 100);
        ink_text(k, lab, cx, y1 + 8, n <= 6 ? 14 : 12, 500, k->pal->text, AL_CENTER, 0);
    }
    double ly = y1 + 34;
    ink_rect(k, x0, ly + 4, 10, 10, 5, k->pal->green);
    ink_text(k, "Receitas", x0 + 16, ly, 13, 400, k->pal->muted, AL_LEFT, 0);
    ink_rect(k, x0 + 90, ly + 4, 10, 10, 5, k->pal->red);
    ink_text(k, "Despesas", x0 + 106, ly, 13, 400, k->pal->muted, AL_LEFT, 0);
    if (all > n) {
        g_autofree char *t = g_strdup_printf("Últimos %u meses. A tabela abaixo traz todos.", n);
        ink_text(k, t, x1, ly, 12, 400, k->pal->muted, AL_RIGHT, 0);
    }
    p->y += ch + 110;
}

/* Título das colunas; [ends] é o limite de cada uma (fração da largura), e de [right] em diante o texto fica à direita. */
static void heads(Pen *p, const char *const *names, const double *ends, int n, int right, double x0, double x1, double y) {
    double w = x1 - x0;
    for (int i = 0; i < n; i++) {
        double x = i >= right ? x0 + w * ends[i] : x0 + (i ? w * ends[i - 1] : 0);
        ink_text(&p->ink, names[i], x, y + 6, 12, 500, p->ink.pal->muted, i >= right ? AL_RIGHT : AL_LEFT, 0);
    }
}

static const double MONTH_ENDS[4] = {0.34, 0.56, 0.78, 1};
static void month_head(Pen *p, int part, double x0, double x1, double y, gpointer data) {
    (void)part; (void)data;
    static const char *const N[4] = {"Mês", "Receitas", "Despesas", "Saldo"};
    heads(p, N, MONTH_ENDS, 4, 1, x0, x1, y);
}

static void month_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const Report *r = data;
    Ink *k = &p->ink;
    gboolean total = (guint)i == r->months->len;
    const MonthRow *m = total ? NULL : &g_array_index(r->months, MonthRow, i);
    Cents in = total ? r->income : m->income, ex = total ? r->expense : m->expense;
    double w = x1 - x0, cell = w * 0.22 - 10;
    int weight = total ? 700 : 400;
    g_autofree char *name = total ? g_strdup("Total") : month_title(m->ym), *a = money_fmt(in), *b = money_fmt(ex), *c = money_fmt(in - ex);
    ink_text(k, name, x0, y + 11, 15, total ? 700 : 500, k->pal->text, AL_LEFT, w * 0.34 - 8);
    ink_value(k, a, x0 + w * MONTH_ENDS[1], y + 11, 15, cell, k->pal->green_strong, weight, AL_RIGHT);
    ink_value(k, b, x0 + w * MONTH_ENDS[2], y + 11, 15, cell, k->pal->red_strong, weight, AL_RIGHT);
    ink_value(k, c, x1, y + 11, 15, cell, in < ex ? k->pal->red_strong : k->pal->text, 700, AL_RIGHT);
}

/* ---------------------------------------------------------------- maiores despesas, contas e metas */

static void top_head(Pen *p, int part, double x0, double x1, double y, gpointer data) {
    (void)part; (void)data;
    static const char *const N[4] = {"Descrição", "Categoria", "Data", "Valor"};
    static const double E[4] = {0.42, 0.63, 0.80, 1};
    heads(p, N, E, 4, 3, x0, x1, y);
}

static void top_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const Tx *t = ((const Report *)data)->top_expenses->pdata[i];
    Ink *k = &p->ink;
    double w = x1 - x0;
    char d[11];
    g_autofree char *v = money_fmt(t->value);
    ink_text(k, t->desc, x0, y + 11, 15, 500, k->pal->text, AL_LEFT, w * 0.42 - 10);
    ink_text(k, t->category, x0 + w * 0.42, y + 11, 15, 400, k->pal->muted, AL_LEFT, w * 0.21 - 10);
    ink_text(k, day_br(t->date, d), x0 + w * 0.63, y + 11, 15, 400, k->pal->muted, AL_LEFT, 0);
    ink_value(k, v, x1, y + 11, 15, w * 0.20, k->pal->text, 700, AL_RIGHT);
}

static void account_block(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const AccountRow *a = &g_array_index(((const Report *)data)->accounts, AccountRow, i);
    Ink *k = &p->ink;
    double w = x1 - x0;
    g_autofree char *v = money_fmt(a->balance);
    ink_rect(k, x0, y, w, 76, 26, k->pal->w_blue);
    ink_dot(k, i == 0 ? "account-balance-fill" : "savings-fill", x0 + 18, y + 16, 44, k->pal->accent, INK_WHITE);
    ink_text(k, a->name, x0 + 76, y + 15, 14, 400, INK_SOFT, AL_LEFT, w - 94);
    ink_value(k, v, x0 + 76, y + 34, 20, w - 94, a->balance < 0 ? k->pal->red_strong : k->pal->text, 700, AL_LEFT);
}

static void goal_block(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const GoalRow *g = &g_array_index(((const Report *)data)->goals, GoalRow, i);
    Ink *k = &p->ink;
    double w = x1 - x0, f = goal_row_percent(g);
    char d[11];
    g_autofree char *v = money_fmt(g->saved), *t = money_fmt(g->target), *pc = g_strdup_printf("%d%%", (int)f);
    g_autofree char *dl = g->deadline != DAY_NONE ? g_strdup_printf(" · até %s", day_br(g->deadline, d)) : g_strdup("");
    g_autofree char *of = g_strdup_printf("de %s%s", t, dl);
    ink_rect(k, x0, y, w, 94, 26, k->pal->w_goal);
    ink_ring(k, x0 + 48, y + 47, 60, 7, f / 100, k->pal->goal, INK_TRACK_ON);
    ink_value(k, pc, x0 + 48, y + 38.5, 13, 42, k->pal->text, 700, AL_CENTER);
    ink_text(k, g->name, x0 + 92, y + 15, 14, 400, INK_SOFT, AL_LEFT, w - 110);
    ink_value(k, v, x0 + 92, y + 34, 20, w - 110, k->pal->text, 700, AL_LEFT);
    ink_value(k, of, x0 + 92, y + 61, 13, w - 108, INK_SOFT, 400, AL_LEFT);
}

/* ---------------------------------------------------------------- lançamentos, um painel por mês */

typedef struct { const Ctx *c; guint first; Ym ym; int n; } TxMonth;
static const double TX_ENDS[6] = {0.08, 0.36, 0.55, 0.71, 0.85, 1};

static void tx_head(Pen *p, int part, double x0, double x1, double y, gpointer data) {
    static const char *const N[6] = {"Data", "Descrição", "Categoria", "Conta ou cartão", "Situação", "Valor"};
    const TxMonth *m = data;
    Ink *k = &p->ink;
    Cents bal = 0;
    for (guint i = 0; i < m->c->r->months->len; i++) {
        const MonthRow *r = &g_array_index(m->c->r->months, MonthRow, i);
        if (r->ym == m->ym) bal = r->income - r->expense;
    }
    g_autofree char *mt = month_title(m->ym), *b = money_fmt(bal), *cnt = br_plural(m->n, "lançamento", "lançamentos");
    g_autofree char *title = g_strconcat(mt, part > 0 ? ", continuação" : "", NULL), *right = g_strdup_printf("%s · saldo de %s", cnt, b);
    ink_text(k, title, x0, y + 4, 15, 700, k->pal->text, AL_LEFT, 0);
    ink_text(k, right, x1, y + 6, 12, 400, k->pal->muted, AL_RIGHT, 0);
    heads(p, N, TX_ENDS, 6, 5, x0, x1, y + 29);
}

static const char *status_of(const Tx *t) {
    gboolean in = t->kind == KIND_INCOME;
    if (tx_is_goal(t)) return in ? "Da meta" : "Meta";
    if (tx_is_transfer(t)) return in ? "Transf. recebida" : "Transf. enviada";
    if (tx_is_refund(t)) return "Estorno";
    if (tx_is_payment(t)) return "Pag. fatura";
    if (tx_is_card(t)) return "Cartão";
    if (t->paid) return in ? "Recebido" : "Pago";
    return in ? "A receber" : "A pagar";
}

static void tx_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const TxMonth *m = data;
    const Tx *t = m->c->r->txs->pdata[m->first + i];
    Ink *k = &p->ink;
    double w = x1 - x0;
    gboolean flow = tx_is_flow(t), plus = t->kind == KIND_INCOME || tx_is_refund(t);
    const char *where, *status = status_of(t);
    if (tx_is_card(t)) { const Card *c = app_card(m->c->s, t->card_id); where = c ? c->name : "Cartão"; }
    else { const Account *a = app_account(m->c->s, t->account_id); where = a ? a->name : ""; }
    char d[11];
    g_autofree char *dm = g_strndup(day_br(t->date, d), 5);
    const char *cells[4] = {dm, t->desc, t->category, where};
    for (int j = 0; j < 4; j++) {
        double a = j ? TX_ENDS[j - 1] : 0;
        gboolean main = j == 1 && flow;
        ink_text(k, cells[j], x0 + w * a, y + 3, 12, main ? 500 : 400, main ? k->pal->text : k->pal->muted, AL_LEFT, w * (TX_ENDS[j] - a) - 8);
    }
    double sx = x0 + w * TX_ENDS[3];
    if (!t->paid && flow && !tx_is_card(t)) ink_chip(k, status, sx + ink_width(k, status, 12, 500) + 12 * 1.7, y + 11, 12, k->pal->accent, k->pal->w_blue);
    else ink_value(k, status, sx, y + 3, 12, w * 0.14 - 6, k->pal->muted, 400, AL_LEFT);
    /* estorno no cartão: valor devolvido na fatura, com "+" (o dado é negativo) */
    g_autofree char *mv = money_fmt(t->value < 0 ? -t->value : t->value), *v = g_strdup_printf("%s %s", plus ? "+" : "−", mv);
    ink_value(k, v, x1, y + 3, 12, w * 0.15 - 4, !flow ? k->pal->muted : plus ? k->pal->green_strong : k->pal->text, flow ? 700 : 400, AL_RIGHT);
}

static void transactions(Pen *p, const Ctx *c) {
    GPtrArray *txs = c->r->txs;
    for (guint i = 0; i < txs->len;) {
        TxMonth m = {c, i, day_ym(((Tx *)txs->pdata[i])->date), 0};
        while (i < txs->len && day_ym(((Tx *)txs->pdata[i])->date) == m.ym) { i++; m.n++; }
        pen_panel(p, m.n, 22, 18, tx_row, 55, tx_head, &m);
    }
}

/* ---------------------------------------------------------------- como ler */

static void how_to_read(Pen *p, const Report *r) {
    Ink *k = &p->ink;
    char a[11], b[11];
    g_autofree char *cmp = g_strdup_printf("A comparação usa o período anterior com o mesmo número de dias (%s a %s).", day_br(r->prev_from, a), day_br(r->prev_to, b));
    const char *items[4] = {
        "Receitas e despesas consideram só o que foi pago ou recebido. O que está pendente aparece em “A receber” e “A pagar”.",
        "Compras no cartão contam na data da compra; o pagamento da fatura não é uma despesa nova.", cmp,
        "Média por mês é o valor da categoria dividido pelos meses do período. Meses incompletos contam pela fração de dias."};
    GPtrArray *ls[4];
    guint n = 0;
    for (int i = 0; i < 4; i++) { ls[i] = ink_wrap(k, items[i], PEN_CW - 58, 13, 400, 0); n += ls[i]->len; }
    double h = 56 + n * 19.0;
    pen_need(p, h);
    ink_rect(k, PEN_M, p->y, PEN_CW, h, 26, k->pal->w_blue);
    ink_text(k, "Como ler este relatório", PEN_M + 20, p->y + 15, 16, 700, k->pal->text, AL_LEFT, 0);
    double y = p->y + 41;
    for (int i = 0; i < 4; i++) {
        ink_text(k, "•", PEN_M + 22, y, 13, 400, INK_SOFT, AL_LEFT, 0);
        for (guint j = 0; j < ls[i]->len; j++, y += 19) ink_text(k, ls[i]->pdata[j], PEN_M + 38, y, 13, 400, INK_SOFT, AL_LEFT, 0);
        g_ptr_array_unref(ls[i]);
    }
    p->y += h + 14;
}

static void layout(Pen *p, gpointer data) {
    const Ctx *c = data;
    const Report *r = c->r;
    gpointer rp = (gpointer)r;
    top(p, c);

    pen_section(p, "Para onde foi", "Despesas pagas no período, por categoria.", 90);
    if (!r->expense_by_category->len) pen_note(p, "Sem despesas realizadas no período.");
    else categories(p, r->expense_by_category);

    gboolean several = r->months->len > 1;
    pen_section(p, "Mês a mês", "Receitas recebidas e despesas pagas em cada mês.", several ? 300 : 90);
    if (several) month_chart(p, r);
    pen_panel(p, (int)r->months->len + (several ? 1 : 0), 42, 20, month_row, 28, month_head, rp);

    pen_section(p, "De onde veio", "Receitas recebidas no período, por categoria.", 90);
    if (!r->income_by_category->len) pen_note(p, "Sem receitas recebidas no período.");
    else categories(p, r->income_by_category);

    g_autofree char *ts = g_strdup_printf("As %d maiores despesas pagas do período.", REPORT_TOP);
    pen_section(p, "Maiores despesas", ts, 140);
    if (!r->top_expenses->len) pen_note(p, "Sem despesas realizadas no período.");
    else pen_panel(p, (int)r->top_expenses->len, 42, 20, top_row, 28, top_head, rp);

    char d[11];
    g_autofree char *as = g_strdup_printf("Saldos de hoje, %s. Não dependem do período.", day_br(c->today, d));
    pen_section(p, "Contas e metas", as, 90);
    pen_pairs(p, (int)r->accounts->len, 76, account_block, rp);
    if (!r->goals->len) pen_note(p, "Nenhuma meta cadastrada.");
    else { pen_pairs(p, (int)r->goals->len, 94, goal_block, rp); p->y += 4; }

    if (c->txs) {
        g_autofree char *n = br_plural((int)r->txs->len, "lançamento", "lançamentos");
        g_autofree char *sub = g_strdup_printf("%s, incluindo os pendentes. Pagamentos de fatura aparecem, mas não contam como despesa.", n);
        pen_section(p, "Lançamentos", sub, 150);
        if (!r->txs->len) pen_note(p, "Nenhum lançamento no período.");
        else transactions(p, c);
    }
    how_to_read(p, r);
}

gboolean pdf_report_render(const AppState *s, const char *path, Day from, Day to, gboolean include_txs, Day today, GError **error) {
    Report *r = report_build(s, from, to, today);
    if (!r) { g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Período inválido."); return FALSE; }
    Ctx c = {r, s, today, include_txs};
    char a[11], b[11];
    g_autofree char *per = g_strdup_printf("%s a %s", day_br(from, a), day_br(to, b));
    gboolean ok = pen_write(path, "Gerado neste computador pelo Finan+ · os dados não saem do seu dispositivo", "Relatório financeiro", per, layout, &c, error);
    report_free(r);
    return ok;
}
