/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Despesa compartilhada para mandar aos outros: comprovante em PDF (A4) e imagem (PNG, 1080 px de largura).
 * Fundo verde no topo e quanto falta receber gigante, com as peças de draw.c. Mesmo desenho do Android.
 */
#include "shared_receipt.h"
#include "draw.h"
#include "core/shared.h"
#include <string.h>

#ifndef APP_VERSION
#define APP_VERSION ""
#endif

typedef struct { const SharedExpense *e; SharedSummary st; GPtrArray *debtors, *payments; const char *payer; } Ctx;

/* cor e fundo de cada situação, iguais no comprovante e na imagem */
static void state_tone(const FinPalette *p, PersonState s, guint32 *fg, guint32 *bg) {
    *fg = s == PERSON_PAID ? p->green_strong : s == PERSON_PENDING ? p->red_strong : p->accent;
    *bg = s == PERSON_PAID ? p->w_green : s == PERSON_PENDING ? p->w_red : p->w_blue;
}

/* cor do círculo de cada pessoa, pela ordem na despesa */
static const char *person_tone(int i) {
    static const char *const T[5] = {"blue", "purple", "green", "orange", "red"};
    return T[i % 5];
}

/* quem não pagou a conta e não tem parte nela não "pagou a despesa" */
static const char *label_of(const PersonStatus *p) {
    PersonState s = person_state(p);
    return s == PERSON_NONE && !p->is_payer ? "Não deve" : person_state_label(s);
}

/* frase embaixo da barra: quanto já voltou para quem pagou */
static char *progress(const SharedSummary *st, gboolean stop) {
    if (st->to_receive == 0) return g_strdup(stop ? "Ninguém deve nada." : "Ninguém deve nada");
    if (shared_state(st) == SHARED_SETTLED) return g_strdup(stop ? "Todo mundo já devolveu a sua parte." : "Todo mundo já devolveu a sua parte");
    g_autofree char *all = money_fmt(st->to_receive), *got = money_fmt(st->received);
    return st->received == 0 ? g_strdup_printf("Nada voltou ainda, de %s", all) : g_strdup_printf("Já voltaram %s de %s", got, all);
}

static double fraction(const SharedSummary *st) { return st->to_receive <= 0 ? 1 : CLAMP((double)st->received / st->to_receive, 0, 1); }

/* ================================================================ comprovante em PDF */

static void col_heads(Pen *p, const char *const *n, const double *ends, int count, double x0, double x1, double y) {
    for (int i = 0; i < count; i++)
        ink_text(&p->ink, n[i], i ? x0 + (x1 - x0) * ends[i] : x0, y + 6, 12, 500, p->ink.pal->muted, i ? AL_RIGHT : AL_LEFT, 0);
}

static const double ENDS[5] = {0.28, 0.45, 0.62, 0.79, 1};
static void people_head(Pen *p, int part, double x0, double x1, double y, gpointer data) {
    (void)part; (void)data;
    static const char *const N[5] = {"Nome", "Parte", "Devolveu", "Falta", "Situação"};
    col_heads(p, N, ENDS, 5, x0, x1, y);
}

static void people_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const PersonStatus *ps = &g_array_index(((const Ctx *)data)->st.people, PersonStatus, i);
    Ink *k = &p->ink;
    double w = x1 - x0, cell = w * 0.17 - 8;
    Cents left = person_remaining(ps);
    guint32 fg, bg;
    g_autofree char *share = money_fmt(ps->person->share), *paid = money_fmt(ps->paid), *rem = money_fmt(left);
    ink_text(k, ps->person->name, x0, y + 8, 15, 700, k->pal->text, AL_LEFT, w * ENDS[0] - 8);
    ink_value(k, share, x0 + w * ENDS[1], y + 8, 15, cell, k->pal->text, 400, AL_RIGHT);
    ink_value(k, ps->is_payer ? "—" : paid, x0 + w * ENDS[2], y + 8, 15, cell, ps->paid > 0 ? k->pal->green_strong : k->pal->text, 400, AL_RIGHT);
    ink_value(k, ps->is_payer ? "—" : rem, x0 + w * ENDS[3], y + 8, 15, cell, left > 0 ? k->pal->red_strong : k->pal->text, left > 0 ? 700 : 400, AL_RIGHT);
    state_tone(k->pal, person_state(ps), &fg, &bg);
    ink_chip(k, label_of(ps), x1, y + 18, 13, fg, bg);
}

static void debtor_block(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const Ctx *c = data;
    int idx = GPOINTER_TO_INT(c->debtors->pdata[i]);
    const PersonStatus *ps = &g_array_index(c->st.people, PersonStatus, idx);
    Ink *k = &p->ink;
    double w = x1 - x0;
    g_autofree char *t = g_strdup_printf("%s deve a %s", ps->person->name, c->payer), *v = money_fmt(person_remaining(ps));
    ink_rect(k, x0, y, w, 74, 26, k->pal->w_red);
    ink_initial(k, ps->person->name, x0 + 36, y + 37, 36, theme_tone(k->pal, person_tone(idx)), INK_WHITE);
    ink_text(k, t, x0 + 66, y + 14, 14, 400, INK_SOFT, AL_LEFT, w - 84);
    ink_value(k, v, x0 + 66, y + 33, 20, w - 84, k->pal->text, 700, AL_LEFT);
}

static void pay_head(Pen *p, int part, double x0, double x1, double y, gpointer data) {
    (void)part; (void)data;
    guint32 m = p->ink.pal->muted;
    ink_text(&p->ink, "Quem", x0, y + 6, 12, 500, m, AL_LEFT, 0);
    ink_text(&p->ink, "Data", x0 + (x1 - x0) * 0.4, y + 6, 12, 500, m, AL_LEFT, 0);
    ink_text(&p->ink, "Valor", x1, y + 6, 12, 500, m, AL_RIGHT, 0);
}

static void pay_row(Pen *p, int i, double x0, double x1, double y, gpointer data) {
    const Ctx *c = data;
    const SharedPayment *pay = c->payments->pdata[i];
    const SharedPerson *who = shared_person(c->e, pay->person_id);
    Ink *k = &p->ink;
    double w = x1 - x0;
    char d[11];
    g_autofree char *v = money_fmt(pay->value);
    ink_text(k, who ? who->name : "Participante", x0, y + 7, 15, 500, k->pal->text, AL_LEFT, w * 0.4 - 8);
    ink_text(k, day_br(pay->date, d), x0 + w * 0.4, y + 7, 15, 400, k->pal->muted, AL_LEFT, 0);
    ink_value(k, v, x1, y + 7, 15, w * 0.3, k->pal->green_strong, 700, AL_RIGHT);
}

static void layout(Pen *p, gpointer data) {
    const Ctx *c = data;
    const SharedExpense *e = c->e;
    const SharedSummary *st = &c->st;
    Ink *k = &p->ink;
    const double M = PEN_M, CW = PEN_CW;
    gboolean settled = shared_state(st) == SHARED_SETTLED;
    char d[11];

    ink_backdrop(k, PEN_W, 640, GROUND_GREEN, INK_WHITE);
    pen_brand(p, "Comprovante de despesa compartilhada");
    g_autoptr(GPtrArray) name = ink_wrap(k, e->name, CW - 8, 31, 700, 3);
    for (guint i = 0; i < name->len; i++) p->y += ink_text(k, name->pdata[i], M + 4, p->y, 31, 700, k->pal->text, AL_LEFT, CW - 8);
    g_autofree char *when = g_strdup_printf("Data da despesa: %s", day_br(e->date, d));
    p->y += ink_text(k, when, M + 4, p->y + 2, 15, 400, INK_SOFT, AL_LEFT, 0) + 20;
    p->y += ink_text(k, settled ? "Total da despesa" : "Falta receber", M + 4, p->y, 16, 500, k->pal->text, AL_LEFT, 0);
    g_autofree char *big = money_fmt(settled ? e->total : shared_pending(st)), *total = money_fmt(e->total);
    p->y += ink_value(k, big, M + 1, p->y, 76, CW - 8, k->pal->text, 700, AL_LEFT) + 8;
    ink_bar(k, M + 4, p->y, CW - 8, 10, fraction(st), k->pal->green, INK_TRACK_ON);
    p->y += 18;
    g_autofree char *pg = progress(st, FALSE), *line = g_strdup_printf("%s · %s", pg, shared_state_label(shared_state(st)));
    p->y += ink_text(k, line, M + 4, p->y, 15, 400, INK_SOFT, AL_LEFT, 0) + 14;
    double w3 = (CW - 20) / 3;
    g_autofree char *split = e->split == SPLIT_CUSTOM ? g_strdup("Valor de cada um") : g_strdup_printf("Igual, %u pessoas", e->people->len);
    pen_inset(p, M, w3, 68, "Valor total", total, NULL, 18, NULL, 0);
    pen_inset(p, M + w3 + 10, w3, 68, "Pago por", c->payer, NULL, 18, NULL, 0);
    pen_inset(p, M + 2 * (w3 + 10), w3, 68, "Divisão", split, NULL, 18, NULL, 0);
    p->y += 80;

    pen_section(p, "Participantes", NULL, 130);
    pen_panel(p, (int)st->people->len, 36, 20, people_row, 28, people_head, data);
    if (c->debtors->len) {
        pen_section(p, "Quem deve e quanto", NULL, 74);
        pen_pairs(p, (int)c->debtors->len, 74, debtor_block, data);
        p->y += 4;
    }
    if (c->payments->len) {
        pen_section(p, "Pagamentos registrados", NULL, 90);
        pen_panel(p, (int)c->payments->len, 34, 20, pay_row, 28, pay_head, data);
    }
    if (e->note[0]) {
        pen_need(p, 44);
        p->y += ink_text(k, "Observação", M + 4, p->y, 15, 700, k->pal->text, AL_LEFT, 0);
        g_autoptr(GPtrArray) ls = ink_wrap(k, e->note, CW - 8, 14, 400, 0);
        for (guint i = 0; i < ls->len; i++) { pen_need(p, 19); p->y += ink_text(k, ls->pdata[i], M + 4, p->y, 14, 400, INK_SOFT, AL_LEFT, CW - 8); }
        p->y += 10;
    }
    if (e->receipt && e->receipt[0]) {
        pen_need(p, 20);
        p->y += ink_text(k, "Há uma nota fiscal ou comprovante anexado a esta despesa no app Android.", M + 4, p->y, 13, 400, k->pal->muted, AL_LEFT, 0);
    }
}

/* ================================================================ imagem */

#define IW 1080.0
#define IM 56.0
#define ICW (IW - 2 * IM)
#define IPAD 40.0
#define IROW 156.0

/* Uma pessoa: anel e inicial, nome, parte e quanto devolveu; à direita a situação e o que falta. */
static void image_person(Ink *k, const PersonStatus *ps, int i, double top, const SharedSummary *st, gboolean settled) {
    double x0 = IM + IPAD, x1 = IW - IM - IPAD, cy = top + IROW / 2;
    const FinPalette *p = k->pal;
    const char *tone = person_tone(i);
    Cents left = person_remaining(ps);
    if (ps->owed > 0) ink_ring(k, x0 + 52, cy, 104, 8, CLAMP((double)ps->paid / ps->owed, 0, 1), p->green, p->track);
    ink_initial(k, ps->person->name, x0 + 52, cy, 76, theme_tone(p, tone), ink_wash(p, tone));
    guint32 fg, bg;
    state_tone(p, person_state(ps), &fg, &bg);
    double chip = ink_chip(k, ps->is_payer ? "Pagou" : label_of(ps), x1, cy - 27, 27, fg, bg);
    g_autofree char *v = money_fmt(ps->is_payer ? st->to_receive : left > 0 ? left : ps->owed);
    g_autofree char *amount = g_strconcat(ps->is_payer ? (settled ? "recebeu " : "recebe ") : left > 0 ? "falta " : "", v, NULL);
    double nx = x0 + 130, az = ink_fit(k, amount, (x1 - nx) * 0.55, 34, 700);
    ink_text(k, amount, x1, cy + 41 - az * (az >= 29 ? 0.91 : 1.02), az, 700, !ps->is_payer && left > 0 ? p->red_strong : p->text, AL_RIGHT, 0);

    /* o que a pessoa devolveu vai para a linha de baixo quando os valores são grandes */
    double room = x1 - ink_width(k, amount, az, 700) - 20 - nx;
    gboolean plain = ps->is_payer || ps->owed == 0;
    g_autofree char *part = money_fmt(plain ? ps->person->share : ps->owed), *back = money_fmt(ps->paid);
    g_autofree char *l1 = g_strdup_printf("Parte %s", part), *l2 = g_strdup_printf("devolveu %s", back), *one = g_strdup_printf("%s · %s", l1, l2);
    gboolean two = !plain && ink_width(k, one, 29, 400) > room;
    double y = two ? cy - 64 : cy - 45;
    y += ink_text(k, ps->person->name, nx, y, 40, 700, p->text, AL_LEFT, x1 - chip - 24 - nx) + 6;
    y += ink_value(k, plain || two ? l1 : one, nx, y, 28, room, p->muted, 400, AL_LEFT);
    if (two) ink_value(k, l2, nx, y, 28, room, p->muted, 400, AL_LEFT);
}

/* desenha tudo e devolve a altura usada, que cresce com o número de participantes */
static double image_draw(Ink *k, const Ctx *c) {
    const SharedExpense *e = c->e;
    const SharedSummary *st = &c->st;
    const FinPalette *p = k->pal;
    gboolean settled = shared_state(st) == SHARED_SETTLED;
    char d[11];
    ink_backdrop(k, IW, 1200, GROUND_GREEN, p->bg);
    ink_logo(k, IM, 64, 100);
    ink_text(k, "Finan+", IM + 126, 69, 44, 700, p->text, AL_LEFT, 0);
    ink_text(k, "Despesa compartilhada", IM + 126, 121, 30, 400, INK_SOFT, AL_LEFT, 0);

    double x = IM + 8, inner = ICW - 16, y = 216;
    g_autoptr(GPtrArray) name = ink_wrap(k, e->name, inner, 62, 700, 2);
    for (guint i = 0; i < name->len; i++) y += ink_text(k, name->pdata[i], x, y, 62, 700, p->text, AL_LEFT, inner);
    y += 8;
    g_autofree char *sub = g_strdup_printf("%s · pago por %s · %s", day_br(e->date, d), c->payer, e->split == SPLIT_CUSTOM ? "valor de cada um" : "dividida igualmente");
    y += ink_text(k, sub, x, y, 31, 400, INK_SOFT, AL_LEFT, inner) + 40;

    g_autofree char *total = money_fmt(e->total), *pend = money_fmt(shared_pending(st)), *got = money_fmt(st->received), *pg = progress(st, TRUE);
    y += ink_text(k, settled ? "Total da despesa" : "Falta receber", x, y, 36, 500, p->text, AL_LEFT, 0);
    y += ink_value(k, settled ? total : pend, x - 6, y, 156, inner, p->text, 700, AL_LEFT) + 14;
    ink_bar(k, x, y, inner, 20, fraction(st), p->green, INK_TRACK_ON);
    y += 34;
    y += ink_text(k, pg, x, y, 31, 400, INK_SOFT, AL_LEFT, inner) + 26;

    double w3 = (ICW - 40) / 3;
    const char *labels[3] = {settled ? "Recebido" : "Total", settled ? "Pendente" : "Recebido", "Situação"};
    const char *vals[3] = {settled ? got : total, settled ? pend : got, shared_state_label(shared_state(st))};
    for (int i = 0; i < 3; i++) {
        double bx = IM + i * (w3 + 20);
        ink_rect(k, bx, y, w3, 142, 40, INK_INSET);
        ink_text(k, labels[i], bx + 30, y + 26, 28, 400, INK_SOFT, AL_LEFT, 0);
        ink_value(k, vals[i], bx + 30, y + 71, 42, w3 - 56, p->text, 700, AL_LEFT);
    }
    y += 168;

    ink_rect(k, IM, y, ICW, 90 + st->people->len * IROW + 10, 56, INK_WHITE);
    ink_text(k, settled ? "Quem participou" : "Quem deve e quanto", IM + IPAD, y + 32, 38, 700, p->text, AL_LEFT, 0);
    y += 90;
    for (guint i = 0; i < st->people->len; i++, y += IROW) {
        if (i) ink_line(k, IM + IPAD, IW - IM - IPAD, y, 2);
        image_person(k, &g_array_index(st->people, PersonStatus, i), (int)i, y, st, settled);
    }
    y += 70;
    ink_logo(k, x, y, 76);
    ink_text(k, "Feito com Finan+", x + 98, y, 32, 700, p->text, AL_LEFT, 0);
    ink_text(k, "Finanças pessoais livres e privadas", x + 98, y + 39, 27, 400, p->muted, AL_LEFT, 0);
    ink_text(k, "finanplus-web.github.io", IW - IM - 8, y + 21, 28, 500, p->accent, AL_RIGHT, 0);
    return y + 76 + 56;
}

static gboolean image_write(const Ctx *c, const char *path, GError **error) {
    Ink k;
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 4, 4);
    cairo_t *cr = cairo_create(sf);
    ink_init(&k, cr, FALSE);
    int h = (int)image_draw(&k, c);
    ink_clear(&k);
    cairo_destroy(cr);
    cairo_surface_destroy(sf);
    sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, (int)IW, h);
    cr = cairo_create(sf);
    ink_init(&k, cr, TRUE);
    theme_cairo(cr, k.pal->bg);
    cairo_paint(cr);
    image_draw(&k, c);
    ink_clear(&k);
    cairo_destroy(cr);
    cairo_status_t s = cairo_surface_write_to_png(sf, path);
    cairo_surface_destroy(sf);
    if (s == CAIRO_STATUS_SUCCESS) return TRUE;
    g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_IO, "%s", cairo_status_to_string(s));
    return FALSE;
}

/* ================================================================ */

static gint by_date(gconstpointer a, gconstpointer b) {
    const SharedPayment *x = *(SharedPayment *const *)a, *y = *(SharedPayment *const *)b;
    return x->date != y->date ? (x->date < y->date ? -1 : 1) : strcmp(x->id, y->id);
}

gboolean shared_receipt_write(const SharedExpense *e, const char *path, gboolean pdf, GError **error) {
    Ctx c = {.e = e, .debtors = g_ptr_array_new(), .payments = g_ptr_array_new()};
    shared_summary(e, &c.st);
    const SharedPerson *payer = shared_person(e, e->payer_id);
    c.payer = payer ? payer->name : "quem pagou";
    for (guint i = 0; i < c.st.people->len; i++)
        if (person_remaining(&g_array_index(c.st.people, PersonStatus, i)) > 0) g_ptr_array_add(c.debtors, GINT_TO_POINTER((int)i));
    for (guint i = 0; i < e->payments->len; i++) g_ptr_array_add(c.payments, e->payments->pdata[i]);
    g_ptr_array_sort(c.payments, by_date);
    gboolean ok;
    if (pdf) {
        char d[11], d2[11];
        g_autoptr(GDateTime) now = g_date_time_new_now_local();
        g_autofree char *foot = g_strdup_printf("Gerado pelo Finan+ %s em %s às %02d:%02d", APP_VERSION, day_br(day_today(), d), g_date_time_get_hour(now), g_date_time_get_minute(now));
        ok = pen_write(path, foot, e->name, day_br(e->date, d2), layout, &c, error);
    } else ok = image_write(&c, path, error);
    shared_summary_clear(&c.st);
    g_ptr_array_unref(c.debtors);
    g_ptr_array_unref(c.payments);
    return ok;
}
