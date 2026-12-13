#!/usr/bin/env python3
# Finan+ — Copyright (C) 2026 Juscelino Be
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Dados de demonstração (fictícios) com datas em volta do mês atual, para as capturas de tela automáticas
# (.github/workflows/capturas.yml). Inclui transferência, reserva para meta, estorno e anotação.
# Uso: demo_atual.py <tema>   (ids do backup: light, oledGray, lavanda, lavandaOled, salvia, ceu…)
import datetime as dt
import json
import sys

theme = sys.argv[1] if len(sys.argv) > 1 else "light"
today = dt.date.today()


def month(offset):
    y, m = today.year, today.month + offset
    while m < 1:
        y, m = y - 1, m + 12
    while m > 12:
        y, m = y + 1, m - 12
    return y, m


def day(offset, d):
    y, m = month(offset)
    return dt.date(y, m, min(d, 28)).isoformat()


txs = []


def add(kind, v, date, desc, cat, paid=True, acc="main", card="", **kw):
    t = {"id": f"d{len(txs) + 1}", "kind": kind, "value": v, "date": date, "desc": desc, "category": cat,
         "paid": paid, "accountId": acc, "cardId": card}
    t.update(kw)
    txs.append(t)


for off in (-3, -2, -1):
    add("income", 5200, day(off, 5), "Salário", "Salário", recurringId="r1")
    add("expense", 1500, day(off, 10), "Aluguel", "Moradia", recurringId="r2")
    add("expense", 44.90, day(off, 8), "Streaming", "Lazer", card="nu")
    add("expense", 640 + off * 12, day(off, 6), "Supermercado", "Alimentação")
    add("expense", 182 - off * 3, day(off, 15), "Conta de luz", "Moradia")
    add("expense", 95, day(off, 12), "Academia", "Saúde")
    add("expense", 120, day(off, 21), "Restaurante", "Alimentação")

# mês atual: o que já passou fica pago, o resto pendente
past = lambda d: d <= today.day
add("income", 5200, day(0, 5), "Salário", "Salário", paid=past(5), recurringId="r1")
add("expense", 1500, day(0, 10), "Aluguel", "Moradia", paid=past(10), recurringId="r2")
add("expense", 289.70, day(0, 2), "Supermercado", "Alimentação", note="Compra do mês, com produtos de limpeza")
add("expense", 23.40, day(0, 3), "Transporte por app", "Transporte")
add("expense", 186, day(0, 25), "Conta de luz", "Moradia", paid=False)
add("expense", 459.90, day(0, 4), "Notebook (2/10)", "Educação", card="nu", groupId="g1", parcel={"n": 2, "total": 10})
add("expense", 199, day(0, 1), "Tênis", "Lazer", card="nu")
add("expense", -80, day(0, 3), "Estorno tênis", "Lazer", card="nu")
# transferência entre contas e reserva para meta
add("expense", 300, day(0, 6), "Guardar na poupança", "Transferência", transferId="tr1")
add("income", 300, day(0, 6), "Guardar na poupança", "Transferência", acc="poup", transferId="tr1")
add("expense", 500, day(0, 6), "Meta › Viagem", "Metas", goalId="g-viagem")
# dívida em parcelas (Meu dinheiro › Dívidas)
for i, off in enumerate((-1, 0, 1), start=3):
    add("expense", 121.40, day(off, 13), f"Empréstimo banco ({i}/12)", "Dívidas", paid=off < 0 or (off == 0 and past(13)),
        groupId="emp1", parcel={"n": i, "total": 12})

state = {
    "txs": txs,
    "goals": [
        {"id": "g-viagem", "name": "Viagem", "target": 6000, "saved": 2350, "deadline": "", "monthly": 500},
        {"id": "g-reserva", "name": "Reserva de emergência", "target": 15000, "saved": 9800, "deadline": "", "monthly": 800},
    ],
    "accounts": [{"id": "main", "name": "Conta principal", "initial": 3200},
                 {"id": "poup", "name": "Poupança", "initial": 7500}],
    "cards": [{"id": "nu", "name": "Cartão roxo", "limit": 6000, "close": 28, "due": 5}],
    "recurring": [
        {"id": "r1", "kind": "income", "desc": "Salário", "value": 5200, "category": "Salário", "accountId": "main",
         "cardId": "", "day": 5, "active": True, "start": day(-3, 5), "last": "%04d-%02d" % month(0)},
        {"id": "r2", "kind": "expense", "desc": "Aluguel", "value": 1500, "category": "Moradia", "accountId": "main",
         "cardId": "", "day": 10, "active": True, "start": day(-3, 10), "last": "%04d-%02d" % month(0)},
    ],
    "cats": {"expense": ["Alimentação", "Transporte", "Moradia", "Saúde", "Lazer", "Educação", "Dívidas", "Outros"],
             "income": ["Salário", "Extra", "Investimentos", "Outros"]},
    "limits": {"Alimentação": 900, "Lazer": 200},
    "shared": [{"id": "sh1", "name": "Mercado da república", "total": 450, "date": day(0, 2), "payer": "p1", "split": "equal",
                "note": "", "people": [{"id": "p1", "name": "Eu", "share": 150}, {"id": "p2", "name": "Ana", "share": 150},
                                       {"id": "p3", "name": "Caio", "share": 150}],
                "payments": [{"id": "q1", "person": "p2", "value": 150, "date": day(0, 3)},
                             {"id": "q2", "person": "p3", "value": 50, "date": day(0, 4)}]}],
    "privacy": False, "autoLock": 0, "theme": theme, "backupVersion": 5,
}
print(json.dumps(state, ensure_ascii=False, indent=1))
