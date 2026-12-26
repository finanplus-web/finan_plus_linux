# Fatura da compra

O Finan+ coloca cada compra do cartão numa fatura pela data e pelo dia de fechamento: com fechamento no dia 18, o que foi comprado até o dia 18 entra na fatura que fecha nesse dia, e o resto vai para a seguinte.

Na prática o banco nem sempre faz assim. Ele pode fechar um dia antes num mês, fechar no meio da manhã (aí uma compra da tarde já cai na próxima) ou lançar a compra com um ou dois dias de atraso. Mudar o dia de fechamento do cartão não resolve, porque isso vale para todas as faturas, até as antigas.

## Escolher a fatura ao lançar

Numa despesa no cartão, em **Mais opções**, o campo **Fatura** vem em **Automática** (a da data, com o vencimento). Escolha a anterior ou a seguinte quando o banco tiver colocado a compra lá. Voltar para **Automática** desfaz a escolha.

A data da compra não muda: só a fatura em que ela entra. Numa compra parcelada, a escolha vale para a primeira parcela e as outras seguem uma por mês.

## Mover uma compra que já foi lançada

Em **Meu dinheiro**, abra o cartão. Em **Compras por fatura**, as setas passam de uma fatura para outra, e cada compra tem **Para** a fatura anterior e **Para** a seguinte. Numa compra parcelada, as parcelas seguintes vão junto. Errou? Mova de volta.

Compras com a fatura escolhida à mão mostram "fatura escolhida" na linha.

## O que muda com isso

Tudo que depende da fatura passa a usar a escolhida: o total e o vencimento de cada fatura, o Falta pagar, o Previsto, o limite usado e a comparação com a fatura em PDF.

## Backup

A escolha vai no backup como `"invoice": "2027-01"` (ano e mês da fatura), só em compras no cartão. Sem esse campo a fatura é a da data, então backups antigos continuam iguais. Android, web e Linux leem e gravam o mesmo campo.
