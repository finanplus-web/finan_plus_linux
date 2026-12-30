/* Finan+ — Copyright (C) 2026 Juscelino Be
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Resumo: o mesmo período da aba Lançamentos (‹ mês › e "Filtros"), só valores realizados.
 * O resultado do período é o número gigante; ao lado, receitas, despesas (com comparação justa: mês atual contra
 * os mesmos dias do mês anterior) e gasto por dia. Depois, despesas por categoria (rosca e barras, com limites),
 * fluxo do dinheiro, últimos 6 meses, saldo acumulado e o atalho para o simulador "E se…?".
 * Sem nada realizado no período, mostra o que está pendente e leva ao calendário.
 */
#include "pages.h"
#include "core/features.h"
#include "charts.h"
#include "pdf.h"
#include "theme.h"
#include "widgets.h"
#include "core/goals.h"
#include "core/finance.h"
#include "core/report.h"
#include "core/period.h"
#include <math.h>
#include <string.h>

static GtkWidget *body;

/* ---------------------------------------------------------------- por categoria */

typedef struct { Cents values[8]; guint32 colors[8]; int n; Cents total; } DonutData;

static void draw_donut(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    (void)a;
    DonutData *d = p;
    double size = MIN(w, h);
    if (app_hidden()) {
        Cents one = 1;
        chart_donut(cr, w / 2.0, h / 2.0, size, 22, &one, &theme_palette()->track, 1, 1);
        return;
    }
    chart_donut(cr, w / 2.0, h / 2.0, size, 22, d->values, d->colors, d->n, d->total);
}

/* a cor de cada categoria de despesa do período: a mesma na rosca, nas barras e no fluxo do dinheiro */
#define MAX_COLORS 64
static void spend_colors(GPtrArray *cats, guint32 out[MAX_COLORS]) {
    const char *names[MAX_COLORS];
    int n = (int)MIN(cats->len, MAX_COLORS);
    for (int i = 0; i < n; i++) names[i] = ((CatTotal *)cats->pdata[i])->name;
    category_bar_colors(theme_palette(), names, n, out);
    for (int i = n; i < MAX_COLORS; i++) out[i] = theme_palette()->cat_others;
}

static GtkWidget *categories_card(void) {
    const AppState *s = APP->state;
    const Filters *f = &APP->filters;
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Por categoria", w_label("Despesas", "fin-muted caption")));
    g_autoptr(GPtrArray) cats = category_totals(s, f->from, f->to);
    Cents total = 0, max = 0;
    for (guint i = 0; i < cats->len; i++) {
        Cents v = ((CatTotal *)cats->pdata[i])->value;
        total += v;
        max = MAX(max, v);
    }
    if (!cats->len) { w_add(c, w_label_wrap("Sem despesas realizadas no período.", "fin-muted")); return c; }
    guint32 colors[MAX_COLORS];
    spend_colors(cats, colors);

    /* rosca com as 7 maiores + "Outras" */
    DonutData *dd = g_new0(DonutData, 1);
    dd->total = total;
    for (guint i = 0; i < cats->len; i++) {
        Cents v = ((CatTotal *)cats->pdata[i])->value;
        if (i < 7) { dd->colors[dd->n] = colors[i]; dd->values[dd->n++] = v; }
        else { if (dd->n == 7) { dd->colors[7] = theme_palette()->cat_others; dd->values[dd->n++] = 0; } dd->values[7] += v; }
    }
    /* descrição do gráfico para leitores de tela */
    GString *desc = g_string_new("Gráfico de despesas por categoria. ");
    if (!app_hidden())
        for (guint i = 0; i < cats->len; i++) {
            CatTotal *ct = cats->pdata[i];
            g_string_append_printf(desc, "%s %.0f%%; ", ct->name, ct->value * 100.0 / total);
        }
    GtkWidget *overlay = gtk_overlay_new();
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, 180, 180);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), draw_donut, dd, g_free);
    gtk_accessible_update_property(GTK_ACCESSIBLE(da), GTK_ACCESSIBLE_PROPERTY_LABEL, desc->str, -1);
    g_string_free(desc, TRUE);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), da);
    GtkWidget *center = w_vbox(0);
    gtk_widget_set_halign(center, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(center, GTK_ALIGN_CENTER);
    GtkWidget *tl = w_label("Total", "fin-muted caption");
    gtk_label_set_xalign(GTK_LABEL(tl), 0.5);
    w_add(center, tl);
    g_autofree char *compact = app_hidden() ? g_strdup("R$ ••••") : report_compact(total);
    GtkWidget *cl = w_label(compact, "fin-money");
    gtk_label_set_xalign(GTK_LABEL(cl), 0.5);
    w_add(center, cl);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), center);
    gtk_widget_set_halign(overlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(overlay, GTK_ALIGN_CENTER);

    /* todas as categorias, com a cor da rosca, a porcentagem e o limite */
    GtkWidget *bars = w_vbox(10);
    gtk_widget_set_hexpand(bars, TRUE);
    gtk_widget_set_valign(bars, GTK_ALIGN_CENTER);
    for (guint i = 0; i < cats->len; i++) {
        CatTotal *ct = cats->pdata[i];
        Cents lim = 0;
        gboolean has_lim = app_limit(s, ct->name, &lim);
        GtkWidget *item = w_vbox(4);
        GtkWidget *top = w_hbox(8);
        GtkWidget *nl = w_label(ct->name, NULL);
        gtk_widget_set_hexpand(nl, TRUE);
        w_add(top, nl);
        w_add(top, w_money(ct->value, NULL));
        char pct[24];
        g_snprintf(pct, sizeof pct, "%.0f%%", ct->value * 100.0 / total);
        GtkWidget *pl = w_label(app_hidden() ? "••%" : pct, "fin-muted caption");
        gtk_label_set_xalign(GTK_LABEL(pl), 1);
        gtk_label_set_width_chars(GTK_LABEL(pl), 4);
        w_add(top, pl);
        w_add(item, top);
        w_add(item, w_bar(max > 0 ? (double)ct->value / max : 0, colors[MIN(i, MAX_COLORS - 1)]));
        if (has_lim) {
            g_autofree char *lm = app_money(lim);
            g_autofree char *t = g_strdup_printf("%s limite mensal de %s", ct->value > lim ? "Acima do" : "Dentro do", lm);
            w_add(item, w_label(t, ct->value > lim ? "fin-late caption" : "fin-muted caption"));
        }
        w_add(bars, item);
    }
    gboolean side = APP->layout >= LAYOUT_WIDE;
    GtkWidget *split = w_box(side ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL, side ? 26 : 16);
    gtk_widget_set_vexpand(split, TRUE);
    gtk_widget_set_margin_top(split, 6);
    w_add(split, overlay);
    w_add(split, bars);
    w_add(c, split);
    return c;
}

/* ---------------------------------------------------------------- últimos 6 meses */

static GtkWidget *months_card(void) {
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Últimos 6 meses", w_label("Realizado por mês", "fin-muted caption")));
    Ym yms[6];
    Flow fl[6];
    Ym cur = day_ym(APP->today);
    GString *desc = g_string_new("Gráfico de receitas e despesas. ");
    gboolean empty = TRUE;
    for (int i = 0; i < 6; i++) {
        yms[i] = cur - 5 + i;
        fl[i] = month_flow(APP->state, yms[i]);
        if (fl[i].income || fl[i].expense) empty = FALSE;
        g_autofree char *my = br_month_year(yms[i]);
        if (app_hidden()) g_string_append_printf(desc, "%s; ", my);
        else {
            g_autofree char *a = money_fmt(fl[i].income), *b = money_fmt(fl[i].expense);
            g_string_append_printf(desc, "%s: receitas %s, despesas %s; ", my, a, b);
        }
    }
    if (empty) {
        /* sem nenhum mês com valores: texto no lugar do gráfico vazio */
        g_string_free(desc, TRUE);
        w_add(c, w_label_wrap("Aparece quando houver pelo menos um mês com valores realizados.", "fin-muted"));
        return c;
    }
    w_add(c, chart_month_bars_new(yms, fl, 6, 190, desc->str));
    g_string_free(desc, TRUE);
    GtkWidget *leg = w_hbox(14);
    w_add(leg, w_icon_label("arrow-upward", "Receitas", "fin-green caption"));
    w_add(leg, w_icon_label("arrow-downward", "Despesas", "fin-red caption"));
    w_add(c, leg);
    return c;
}

/* saldo das contas no fim de cada um dos últimos 6 meses (o mês atual, até hoje) */
static GtkWidget *wealth_card(void) {
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Saldo acumulado", w_label("Fim de cada mês", "fin-muted caption")));
    Cents v[6];
    char lab[6][12];
    const char *labels[6];
    Ym cur = day_ym(APP->today);
    GString *desc = g_string_new("Saldo das contas no fim de cada mês. ");
    for (int i = 0; i < 6; i++) {
        Ym m = cur - 5 + i;
        v[i] = balance_on(APP->state, i == 5 ? APP->today : ym_last(m));
        g_snprintf(lab[i], sizeof lab[i], "%s/%02d", BR_MONTHS_SHORT[ym_month(m) - 1], ym_year(m) % 100);
        labels[i] = lab[i];
        if (!app_hidden()) {
            g_autofree char *mv = money_fmt(v[i]);
            g_string_append_printf(desc, "%s: %s; ", lab[i], mv);
        }
    }
    gboolean flat = TRUE;
    for (int i = 0; i < 6; i++) if (v[i] != 0) flat = FALSE;
    if (flat) {
        g_string_free(desc, TRUE);
        w_add(c, w_label_wrap("Aparece quando houver saldo nas contas ou lançamentos pagos.", "fin-muted"));
        return c;
    }
    w_add(c, chart_line_new(v, 6, 5, labels, 190, desc->str));
    g_string_free(desc, TRUE);
    w_add(c, w_label("Só o que já foi pago ou recebido. O último ponto é o saldo de hoje.", "fin-muted caption"));
    return c;
}

/* ---------------------------------------------------------------- resumo do período */

/* lançamentos do estado entre [from] e [to] (DAY_NONE = sem limite) */
static GPtrArray *in_range(Day from, Day to) {
    GPtrArray *a = g_ptr_array_new();
    for (guint i = 0; i < APP->state->txs->len; i++) {
        Tx *t = APP->state->txs->pdata[i];
        if ((from == DAY_NONE || t->date >= from) && (to == DAY_NONE || t->date <= to)) g_ptr_array_add(a, t);
    }
    return a;
}

static void open_calendar(gpointer u) {
    (void)u;
    const Filters *f = &APP->filters;
    app_open_calendar(day_ym(f->from != DAY_NONE ? f->from : APP->today));
}

/* nada realizado: em vez de zeros, o que está pendente e o caminho para o calendário */
static GtkWidget *nothing_done(GPtrArray *txs) {
    const Filters *f = &APP->filters;
    Pending p = period_pending(txs);
    Ym ym;
    g_autofree char *title = g_strdup_printf("Nada realizado em %s ainda", period_full_month(f->from, f->to, &ym) ? br_month(ym) : "este período");
    GtkWidget *c = w_card(NULL);
    w_add(c, w_title(title));
    if (p.to_receive > 0 || p.to_pay > 0) {
        w_add(c, w_label_wrap("O Resumo mostra o que já foi pago ou recebido. Por enquanto, está pendente:", "fin-muted"));
        GtkWidget *row = w_hbox(10);
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        const char *labels[2] = {"A receber", "A pagar"};
        Cents vals[2] = {p.to_receive, p.to_pay};
        for (int i = 0; i < 2; i++) {
            GtkWidget *b = w_vbox(0);
            gtk_widget_add_css_class(b, "fin-stat");
            w_add(b, w_label(labels[i], "fin-muted caption"));
            w_add(b, w_money(vals[i], i ? "fin-money-mid fin-red" : "fin-money-mid fin-green"));
            w_add(row, b);
        }
        w_add(c, row);
    } else {
        w_add(c, w_label_wrap("O Resumo mostra o que já foi pago ou recebido. Troque o período ou marque lançamentos como pagos.", "fin-muted"));
    }
    if (feature_visible(APP->state, FEATURE_CALENDAR)) {
        GtkWidget *link = w_button("Ver no calendário", "calendar-month", "flat fin-link", open_calendar, NULL, NULL);
        gtk_widget_set_halign(link, GTK_ALIGN_START);
        w_add(c, link);
    }
    return c;
}

static void open_sim(gpointer u) { (void)u; simulator_open(); }

/* ---------------------------------------------------------------- fluxo do dinheiro */

typedef struct { int n; Cents scale; Cents v[64]; guint32 color[64]; } FlowBar;

static void draw_flow(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    (void)a;
    FlowBar *fb = p;
    const FinPalette *pal = theme_palette();
    double r = h / 2.0, x = 0;
    if (w <= h) return;
    cairo_save(cr);
    cairo_new_path(cr);
    cairo_arc(cr, r, r, r, G_PI / 2, 3 * G_PI / 2);
    cairo_arc(cr, w - r, r, r, -G_PI / 2, G_PI / 2);
    cairo_close_path(cr);
    cairo_clip(cr);
    theme_cairo(cr, pal->track);
    cairo_paint(cr);
    if (app_hidden()) { cairo_restore(cr); return; } /* as proporções também ficam ocultas */
    for (int i = 0; i < fb->n; i++) {
        double ww = (double)w * fb->v[i] / (fb->scale > 0 ? fb->scale : 1);
        theme_cairo(cr, fb->color[i]);
        cairo_rectangle(cr, x, 0, MAX(1, i < fb->n - 1 ? ww - 2 : ww), h);
        cairo_fill(cr);
        x += ww;
    }
    cairo_restore(cr);
}

static GtkWidget *flow_bar(FlowBar *fb) {
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, -1, 10);
    gtk_widget_set_hexpand(da, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), draw_flow, fb, g_free);
    gtk_accessible_update_property(GTK_ACCESSIBLE(da), GTK_ACCESSIBLE_PROPERTY_LABEL, "Gráfico de barras proporcionais do fluxo de dinheiro", -1);
    return da;
}

static void dot_draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer p) {
    (void)a;
    theme_cairo(cr, GPOINTER_TO_UINT(p));
    cairo_arc(cr, w / 2.0, h / 2.0, MIN(w, h) / 2.0, 0, 2 * G_PI);
    cairo_fill(cr);
}

static void flow_legend(GtkWidget *c, FlowBar *fb, char **names, Cents total) {
    for (int i = 0; i < fb->n; i++) {
        GtkWidget *row = w_hbox(8);
        GtkWidget *dot = gtk_drawing_area_new();
        gtk_widget_set_size_request(dot, 9, 9);
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(dot), dot_draw, GUINT_TO_POINTER(fb->color[i]), NULL);
        w_add(row, dot);
        GtkWidget *n = w_label(names[i], NULL);
        gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END);
        gtk_widget_set_hexpand(n, TRUE);
        gtk_label_set_xalign(GTK_LABEL(n), 0);
        w_add(row, n);
        w_add(row, w_money(fb->v[i], NULL));
        g_autofree char *pct = app_hidden() || total <= 0 ? g_strdup("••%") : g_strdup_printf("%d%%", (int)MIN(100, fb->v[i] * 100 / total));
        GtkWidget *pl = w_label(pct, "fin-muted caption");
        gtk_widget_set_size_request(pl, 40, -1);
        gtk_label_set_xalign(GTK_LABEL(pl), 1);
        w_add(row, pl);
        w_add(c, row);
    }
}

/* De onde veio (receitas realizadas por categoria) e para onde foi (despesas por categoria e a sobra).
 * Não liga uma receita a uma despesa específica (igual ao Android 1.6.0). */
static GtkWidget *flow_card(Flow fl) {
    const Filters *f = &APP->filters;
    const FinPalette *pal = theme_palette();
    /* a maior receita em verde; as outras, nas cores de categoria */
    const guint32 in_colors[6] = {pal->green, pal->cat[0], pal->cat[2], pal->cat[3], pal->cat[4], pal->cat[5]};
    GtkWidget *c = w_card(NULL);
    w_add(c, w_card_head("Fluxo do dinheiro", NULL));
    Cents scale = MAX(MAX(fl.income, fl.expense), 1);

    /* receitas realizadas (sem pagamento de fatura) por categoria, maiores primeiro */
    g_autoptr(GPtrArray) txs = in_range(f->from, f->to);
    g_autoptr(GHashTable) by = g_hash_table_new(g_str_hash, g_str_equal);
    g_autoptr(GPtrArray) order = g_ptr_array_new();
    for (guint i = 0; i < txs->len; i++) {
        Tx *t = txs->pdata[i];
        if (t->kind != KIND_INCOME || !t->paid || !tx_is_flow(t)) continue;
        const char *k = t->category[0] ? t->category : "Sem categoria";
        gpointer cur = g_hash_table_lookup(by, k);
        if (!cur && !g_hash_table_contains(by, k)) g_ptr_array_add(order, (gpointer)k);
        Cents *slot = cur;
        if (!slot) { slot = g_new0(Cents, 1); g_hash_table_insert(by, (gpointer)k, slot); }
        *slot += t->value;
    }
    FlowBar *in = g_new0(FlowBar, 1);
    char *in_names[64];
    /* ordena por valor decrescente */
    for (guint i = 0; i < order->len && in->n < 64; i++) {
        const char *best = NULL; Cents bv = -1; guint bi = 0;
        for (guint j = 0; j < order->len; j++) {
            const char *k = order->pdata[j];
            if (!k) continue;
            Cents v = *(Cents *)g_hash_table_lookup(by, k);
            if (v > bv) { bv = v; best = k; bi = j; }
        }
        if (!best) break;
        order->pdata[bi] = NULL;
        in_names[in->n] = (char *)best;
        in->v[in->n] = bv;
        in->color[in->n] = in_colors[in->n % 6];
        in->n++;
    }
    in->scale = scale;
    w_add(c, w_label("De onde veio", "fin-item"));
    w_add(c, flow_bar(in));
    flow_legend(c, in, in_names, fl.income);
    GHashTableIter it; gpointer kk, vv;
    g_hash_table_iter_init(&it, by);
    while (g_hash_table_iter_next(&it, &kk, &vv)) g_free(vv);

    g_autofree char *inc_txt = money_fmt(fl.income);
    g_autofree char *mid = app_hidden() ? g_strdup("Entradas ocultas") : g_strdup_printf("Entrou %s", inc_txt);
    GtkWidget *pill = w_label(mid, "fin-flow-pill");
    gtk_widget_set_halign(pill, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(pill, 4);
    gtk_widget_set_margin_bottom(pill, 2);
    w_add(c, pill);

    w_add(c, w_label("Para onde foi", "fin-item"));
    g_autoptr(GPtrArray) cats = category_totals(APP->state, f->from, f->to);
    guint32 colors[MAX_COLORS];
    spend_colors(cats, colors);
    FlowBar *out = g_new0(FlowBar, 1);
    char *out_names[64];
    for (guint i = 0; i < cats->len && out->n < 63; i++) {
        CatTotal *ct = cats->pdata[i];
        out_names[out->n] = ct->name;
        out->v[out->n] = ct->value;
        out->color[out->n] = colors[i];
        out->n++;
    }
    Cents left = MAX(0, fl.income - fl.expense);
    if (left > 0) { out_names[out->n] = "Sobrou"; out->v[out->n] = left; out->color[out->n] = pal->green; out->n++; }
    out->scale = scale;
    if (!out->n) {
        g_free(out);
        w_add(c, w_label_wrap("Nenhuma despesa realizada; todo o valor recebido permaneceu disponível.", "fin-muted caption"));
    } else {
        int n = out->n;
        Cents vals[64]; guint32 cols[64];
        memcpy(vals, out->v, sizeof(Cents) * n); memcpy(cols, out->color, sizeof(guint32) * n);
        w_add(c, flow_bar(out)); /* out passa a ser da área de desenho */
        FlowBar tmp = {.n = n, .scale = scale};
        memcpy(tmp.v, vals, sizeof(Cents) * n); memcpy(tmp.color, cols, sizeof(guint32) * n);
        flow_legend(c, &tmp, out_names, MAX(fl.income, fl.expense));
    }
    if (fl.expense > fl.income) w_add(c, w_label_wrap("As despesas passaram o valor recebido neste período.", "fin-late caption"));
    Cents goals = goals_net(APP->state, f->from, f->to);
    if (goals != 0) {
        g_autofree char *gv = app_money(goals < 0 ? -goals : goals);
        GtkWidget *gs = w_stat("flag", "gold", goals > 0 ? "Guardado em metas" : "Retirado das metas", gv,
                               goals > 0 ? "Saiu da conta, mas não conta como despesa" : "Voltou para a conta, mas não conta como receita");
        gtk_widget_set_margin_top(gs, 6);
        w_add(c, gs);
    }
    w_add(c, w_label_wrap("Considera apenas lançamentos pagos ou recebidos; não associa uma entrada a uma despesa específica.", "fin-muted caption"));
    return c;
}

/* atalho para o simulador */
static GtkWidget *what_if(void) {
    GtkWidget *c = w_card(NULL);
    gboolean narrow = APP->layout == LAYOUT_NARROW;
    GtkWidget *row = w_box(narrow ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 14);
    GtkWidget *left = w_hbox(14);
    gtk_widget_set_hexpand(left, TRUE);
    w_add(left, w_icon_tile("science", "gray", TRUE));
    GtkWidget *t = w_vbox(1);
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    w_add(t, w_label("E se…?", "fin-strong"));
    w_add(t, w_label_wrap("Simule economizar, comprar algo, uma mudança na renda ou antecipar uma dívida, sem mexer nos seus dados.", "fin-muted caption"));
    w_add(left, t);
    w_add(row, left);
    GtkWidget *btn = w_button("Simular meu dinheiro", NULL, "fin-ink", open_sim, NULL, NULL);
    gtk_widget_set_tooltip_text(btn, "Abrir o simulador (nada é gravado)");
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    if (narrow) gtk_widget_set_halign(btn, GTK_ALIGN_START);
    w_add(row, btn);
    w_add(c, row);
    return c;
}

/* ---------------------------------------------------------------- montagem */

static void export_pdf(gpointer u) { (void)u; report_pdf_dialog(APP->filters.from, APP->filters.to); }

/* gasto médio por dia no período, até hoje (FALSE se o período ainda não começou) */
static gboolean daily_average(Flow fl, Cents *avg, int *days) {
    const Filters *f = &APP->filters;
    Day from = f->from, to = f->to == DAY_NONE || f->to > APP->today ? APP->today : f->to;
    if (from == DAY_NONE || from > to) return FALSE;
    *days = (int)(to - from) + 1;
    *avg = fl.expense / *days;
    return TRUE;
}

/* "dezembro, até o dia 30", "novembro" ou "período" */
static char *period_name(void) {
    const Filters *f = &APP->filters;
    Ym ym;
    if (!period_full_month(f->from, f->to, &ym)) return g_strdup("período");
    if (ym != day_ym(APP->today)) return g_strdup(br_month(ym));
    int y, m, d;
    day_to_ymd(APP->today, &y, &m, &d);
    return g_strdup_printf("%s, até o dia %d", br_month(ym), d);
}

/* o resultado gigante e, ao lado (ou embaixo), receitas e despesas com a comparação e o gasto médio por dia */
static GtkWidget *hero(Flow fl) {
    const Filters *f = &APP->filters;
    Layout l = APP->layout;
    Compare cmp;
    gboolean has_cmp = period_compare(f->from, f->to, APP->today, &cmp);
    Flow prev = {0, 0};
    if (has_cmp) {
        g_autoptr(GPtrArray) pt = in_range(cmp.from, cmp.to);
        prev = flow_of(pt);
    }
    /* com "Ocultar valores", a variação também fica oculta (revelaria a proporção entre os períodos) */
    g_autofree char *ci = app_hidden() ? g_strdup("Variação oculta") : has_cmp ? period_compare_text(fl.income, prev.income, &cmp) : NULL;
    g_autofree char *ce = app_hidden() ? g_strdup("Variação oculta") : has_cmp ? period_compare_text(fl.expense, prev.expense, &cmp) : NULL;

    gboolean side = l >= LAYOUT_WIDE;
    GtkWidget *box = w_box(side ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL, side ? 24 : 16);
    gtk_widget_add_css_class(box, "fin-over");
    Cents res = flow_balance(fl);
    g_autofree char *name = period_name();
    g_autofree char *label = g_strdup_printf(g_str_equal(name, "período") ? "Resultado do %s" : "Resultado de %s", name);
    g_autofree char *v = app_money(res);
    g_autofree char *sub = app_hidden() ? NULL
        : fl.income > 0 && fl.expense <= fl.income ? g_strdup_printf("Você gastou %d%% do que entrou.", (int)floor(fl.expense * 100.0 / fl.income + 0.5))
                                                   : result_text(fl);
    GtkWidget *giant = w_giant(label, v, sub, l == LAYOUT_XWIDE ? 84 : l == LAYOUT_WIDE ? 68 : l == LAYOUT_MEDIUM ? 60 : 50, FALSE);
    if (res < 0) gtk_widget_add_css_class(giant, "fin-red");
    gtk_widget_set_tooltip_text(giant, "Receitas menos despesas, só com o que já foi pago ou recebido");
    gtk_widget_set_hexpand(giant, TRUE);
    w_add(box, giant);

    GtkWidget *stats = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(stats), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(stats), 10);
    gtk_grid_set_row_spacing(GTK_GRID(stats), 10);
    gtk_accessible_update_property(GTK_ACCESSIBLE(stats), GTK_ACCESSIBLE_PROPERTY_LABEL, "Resumo do período", -1);
    Cents avg = 0;
    int days = 0;
    gboolean has_avg = daily_average(fl, &avg, &days);
    g_autofree char *dt = has_avg ? g_strdup_printf(days == 1 ? "em %d dia" : "em %d dias", days) : g_strdup("ainda não começou");
    g_autofree char *vi = app_money(fl.income), *ve = app_money(fl.expense), *va = app_money(avg);
    GtkWidget *it[3] = {w_stat("arrow-upward", "green", "Receitas", vi, ci), w_stat("arrow-downward", "red", "Despesas", ve, ce),
                        w_stat("calendar-month", "accent", "Gasto por dia", va, dt)};
    gtk_widget_set_tooltip_text(it[2], "Gasto médio por dia no período, até hoje");
    for (int i = 0; i < 3; i++) {
        if (l == LAYOUT_NARROW) gtk_grid_attach(GTK_GRID(stats), it[i], i % 2, i / 2, i == 2 ? 2 : 1, 1);
        else gtk_grid_attach(GTK_GRID(stats), it[i], i, 0, 1, 1);
        if (side) gtk_widget_set_size_request(it[i], l == LAYOUT_XWIDE ? 220 : 172, -1);
    }
    gtk_widget_set_valign(stats, side ? GTK_ALIGN_CENTER : GTK_ALIGN_FILL);
    w_add(box, stats);
    return box;
}

/* dois painéis lado a lado, da mesma altura (só o primeiro ocupa a linha toda) */
static void pair(GtkWidget *a, GtkWidget *b) {
    if (!a) { a = b; b = NULL; }
    if (!a) return;
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(g), 18);
    gtk_grid_attach(GTK_GRID(g), a, 0, 0, b ? 1 : 2, 1);
    if (b) gtk_grid_attach(GTK_GRID(g), b, 1, 0, 1, 1);
    gtk_widget_set_vexpand(g, FALSE);
    w_add(body, g);
}

void page_reports_refresh(void) {
    if (!body || !APP->state) return;
    w_clear(body);
    Layout l = APP->layout;
    GtkWidget *bar = period_bar_new();
    GtkWidget *pdf = w_button("PDF", "picture-as-pdf", "fin-white", export_pdf, NULL, NULL);
    gtk_widget_set_tooltip_text(pdf, "Exportar relatório em PDF (Ctrl+P)");
    gtk_accessible_update_property(GTK_ACCESSIBLE(pdf), GTK_ACCESSIBLE_PROPERTY_LABEL, "Exportar relatório em PDF", -1);
    gtk_widget_set_valign(pdf, GTK_ALIGN_CENTER);
    GtkWidget *tools = w_hbox(8);
    if (l >= LAYOUT_WIDE) {
        gtk_widget_set_size_request(gtk_widget_get_first_child(bar), 230, -1);
        gtk_widget_set_hexpand(tools, FALSE);
        w_add(tools, bar);
        w_add(tools, pdf);
        w_add(body, w_page_head("Resumo", NULL, tools));
    } else {
        w_add(body, w_page_head("Resumo", NULL, pdf));
        w_add(body, bar);
    }

    g_autoptr(GPtrArray) rt = in_range(APP->filters.from, APP->filters.to);
    Flow fl = flow_of(rt);
    gboolean any = fl.income > 0 || fl.expense > 0;
    w_add(body, any ? hero(fl) : nothing_done(rt));
    w_add(body, accumulated_card());
    GtkWidget *cat = categories_card(), *flw = any ? flow_card(fl) : NULL, *mon = months_card(), *wl = wealth_card();
    if (l == LAYOUT_NARROW) {
        w_add(body, cat);
        w_add(body, flw);
        w_add(body, mon);
        w_add(body, wl);
    } else {
        pair(cat, flw);
        pair(mon, wl);
    }
    /* o atalho do simulador some com "Simulador" oculto em Recursos do app */
    if (feature_visible(APP->state, FEATURE_SIMULATOR)) w_add(body, what_if());
}

GtkWidget *page_reports_new(void) {
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 2400);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 2000);
    body = w_vbox(18);
    gtk_widget_set_margin_start(body, 24);
    gtk_widget_set_margin_end(body, 24);
    gtk_widget_set_margin_top(body, 6);
    gtk_widget_set_margin_bottom(body, 32);
    adw_clamp_set_child(ADW_CLAMP(clamp), body);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), clamp);
    return sw;
}
