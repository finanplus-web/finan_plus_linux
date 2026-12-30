# Simulador "E se…?"

Fica em **Resumo › Simular meu dinheiro** e em **Meu dinheiro › Abrir simulação** (antes "Relatórios › E se…?", desde a versão 1.2.0 do Finan+ para Linux). Serve para testar uma decisão **antes** de tomá-la. **Seus dados não mudam**: as contas usam os seus lançamentos só para leitura, e os valores digitados somem ao fechar o diálogo, a não ser que você salve a simulação para rever depois. O selo "Só simulação: seus dados não mudam" fica sempre à vista.

O código das contas está em `src/core/simulator.c` (testado em `tests/test_period.c`, com os mesmos casos do app Android e do Finan+ web). O diálogo está em `src/ui/simulator.c`. As regras são as mesmas do app Android 1.4.0 (`core/Simulator.kt`) e do Finan+ web 1.3.0 (`js/simulator.js`).

## A base: um mês típico

Todas as perguntas partem de **quanto entra, sai e sobra num mês típico**:

- média dos **3 meses completos anteriores** ao mês atual (o mês atual fica de fora porque ainda não terminou);
- só **valores realizados** (pagos ou recebidos), a mesma regra de Relatórios;
- meses **sem nenhum valor** não entram na média. Com 1 ou 2 meses, aparece o aviso "Pouco histórico… Os resultados são aproximados". Sem nenhum mês, o diálogo pede para informar a base;
- **Ajustar a base**: dá para digitar outro "Entra por mês" e "Sai por mês". Campo vazio usa a média. O ajuste vale só para aquela simulação.

## As quatro perguntas

| Pergunta | Você informa | O resultado mostra |
|---|---|---|
| **E se eu economizar…** | com quanto começar (opcional), quanto guardar por mês e por quantos meses | total juntado e se o valor cabe no seu mês. **Usar o que está livre** começa com o saldo de hoje menos as contas que ainda vencem no mês |
| **Quanto tempo para comprar…** | o que é, preço, quanto já tem e quanto guardar por mês | meses até completar (arredondado para cima, começando no mês que vem), o mês em que você teria o valor, gráfico do valor juntado e duas alternativas (guardando o dobro e a metade por mês) |
| **E se minha renda mudar…** | a mudança em % (ex.: −15) | nova renda, diferença por mês e no ano, quanto passa a sobrar (ou faltar) e se as contribuições mensais das metas em andamento ainda cabem |
| **E se eu antecipar uma dívida…** | escolhe um parcelamento e o valor oferecido para quitar | o que falta pagar, a economia (diferença entre o que falta e o valor oferecido), a parcela que deixa de sair por mês e o saldo das contas depois de pagar |

Os resultados mudam enquanto você digita. **‹ E se…?** volta para as perguntas sem apagar o que foi digitado.

### Detalhes das contas

- **Comprar:** `meses = ⌈(preço − já tenho) ÷ guardar por mês⌉`. Se já tem o valor, o resultado é "Você já tem o valor".
- **Renda:** `nova renda = renda da base × (1 + %/100)`; a diferença no ano é a diferença por mês × 12.
- **Dívidas** são os parcelamentos com parcelas ainda por pagar: na conta, as parcelas pendentes; no cartão, as parcelas com data depois de hoje. O nome perde o "1/10" do fim. A lista vem do maior valor restante para o menor.
- **Juros:** o Finan+ não sabe a taxa da dívida, então a economia é só a diferença entre o que falta e o valor oferecido. Sem valor oferecido, considera o total que falta.
- **Rendimento:** economias e compras **não** consideram rendimento nem mudança de preço; o texto "Conta: …" embaixo de cada resultado diz isso.

Exemplo (o mesmo dos testes): um computador de R$ 4.500, guardando R$ 300 por mês a partir de novembro de 2026, fica completo em **15 meses, janeiro de 2028**.

## Criar meta com isso

Em **Economizar** e **Comprar**, o botão **Criar meta com isso** fecha o simulador e abre o formulário de meta já preenchido (nome, valor da meta, valor por mês e com quanto começar). A meta só é criada se você salvar.

## Simulações salvas

**Salvar para rever depois**, em Economizar e Comprar, guarda a simulação sem mexer em saldo, metas ou lançamentos. A lista fica em **E se…? › Simulações salvas** e diz se cada plano ainda cabe no que sobra num mês típico; se não couber, mostra quanto falta e um valor que caberia. **Rever** abre a simulação para mudar, **Criar meta** leva para o formulário de meta e a lixeira exclui, com confirmação. Cabem até 200.

No backup elas ficam em `sims`, com os mesmos campos do app Android. Um backup sem esse campo abre como antes.

## Privacidade e acessibilidade

- Com **Ocultar valores** (Ctrl+H), os valores da base e dos resultados aparecem como "R$ ••••", o gráfico de "Comprar" fica vazio e a porcentagem do que sobra por mês some; os campos que você digita continuam visíveis.
- O gráfico de "Comprar" tem descrição para leitores de tela, e o resultado é anunciado como "Resultado da simulação".

## Relatórios

A seção ganhou o mesmo **‹ mês ›** de Lançamentos (o período é compartilhado entre as duas, com o mesmo botão **Período e filtros**), um botão **PDF** pequeno no título e o cartão **E se…?**. Em janelas largas fica em duas colunas: resumo, E se…? e evolução à esquerda; categorias à direita. O resumo mostra Receitas e Despesas realizadas com uma comparação justa:

- **mês atual:** contra o mês anterior **até o mesmo dia** ("−11% vs. set (mesmos dias)");
- **outro mês inteiro:** contra o mês anterior inteiro ("vs. agosto");
- **período livre:** contra o período do mesmo tamanho logo antes ("vs. período anterior");
- sem valor no período de referência: "Sem base para comparar". Com "Ocultar valores": "Variação oculta".

Quando nada foi realizado no período, em vez de zeros aparece "Nada realizado em outubro ainda", com o que está **a receber** e **a pagar** e o link **Ver no calendário**. A evolução dos 6 meses mostra um texto em vez do gráfico vazio enquanto nenhum mês tem valores. O cartão "Este mês × mês anterior" saiu (a comparação agora está no resumo, e respeita o período escolhido).
