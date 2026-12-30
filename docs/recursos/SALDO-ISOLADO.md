# Conta fora do Saldo atual

Algumas contas guardam dinheiro que não é para gastar no dia a dia: a reserva de emergência, um investimento, o vale-refeição, uma conta conjunta ou o dinheiro de outra pessoa. Elas podem ficar isoladas do **Saldo atual** do Início.

## Como usar

Em Meu dinheiro, clique na conta e desligue **Contar no Saldo atual**. É só um isolamento: ligar de novo volta a somar na hora, e nada nos lançamentos muda.

## O que muda

- **Início:** o Saldo atual e o Previsto deixam de somar a conta, assim como os pendentes e as recorrências dela fora do cartão. Dentro do topo aparece uma faixa com o total isolado ("R$ 2.000,00 em 1 conta fora do saldo"), que leva a Meu dinheiro.
- **Barra lateral e gráfico do saldo:** seguem o mesmo total do Início.
- **Metas que saem da conta isolada:** não diminuem o previsto do Início. No Android, por enquanto, elas ainda diminuem.
- **Meu dinheiro:** a conta continua na lista com o próprio saldo e a marca "Fora do Saldo atual".
- **Transferência para a conta isolada:** o Saldo atual cai, porque o dinheiro foi guardado. A transferência de volta faz ele subir.
- **Pagamento de fatura feito pela conta isolada:** a fatura continua paga; ela não volta a aparecer em aberto no Início.

## O que não muda

Lançamentos, Resumo, categorias, metas e backup continuam com todas as contas. O backup guarda a opção (`"inTotal": false` na conta). Pelo menos uma conta precisa continuar contando no Saldo atual.

Código: `Account.in_total` (`src/core/model.h`), `home_view` e `isolated_balance` (`src/core/finance.c`), testes em `tests/test_goals.c`.
