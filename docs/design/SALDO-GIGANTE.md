# Visual "Saldo gigante" no Linux

É o mesmo visual do [app Android](https://github.com/finanplus-web/finan_plus_android/blob/main/docs/design/SALDO-GIGANTE.md) e do Finan+ web, adaptado para janela, mouse e teclado. Nenhum cálculo mudou com ele.

## Regras

1. Cada tela tem um número principal, grande e solto, sem bloco em volta.
2. O fundo do topo tem a cor do assunto e some até a cor do tema.
3. Os valores de apoio ficam em blocos que deixam a cor do fundo aparecer; as listas ficam em um painel só.
4. A cor nunca é a única pista: há sempre um rótulo, um sinal ou um ícone.
5. "Ocultar valores" esconde também anéis e porcentagens, que entregariam a proporção.
6. Textos têm contraste mínimo de 4,5:1 nos dez temas.
7. Ícones são regulares em listas e botões, e cheios na aba atual e nas bolinhas de categoria.

## Tamanhos de janela

| Largura | O que muda |
|---|---|
| Estreita | Uma coluna. Os botões do alto e a chave Lista/Calendário ficam só com o ícone. O calendário usa células menores. |
| Média | Barra lateral e uma ou duas colunas. |
| Larga | Resumo ao lado da lista em Lançamentos; blocos lado a lado no Início e em Meu dinheiro. |

Com letra grande do sistema, os grupos de botões quebram linha.

## No código

| Arquivo | O que tem |
|---|---|
| `src/ui/palettes.h` | Cores de cada tema. Nenhuma tela escreve uma cor direto. |
| `data/estilo.css` | Estilo das peças. Os `$nomes` são trocados pelas cores do tema em `theme.c`. |
| `src/ui/ground.c` | O fundo colorido de cada tela. |
| `src/ui/categories.c` | Ícone e cor de cada categoria. |
| `src/ui/widgets.c` | Peças comuns: número gigante, blocos, anel, linhas, título da página. |
| `src/ui/draw.c` | Página A4, textos e ícones das exportações, com Cairo e Pango. |

Para conferir se uma página cabe: `FINAN_PLUS_WIDTH_REPORT=1 finan-plus` escreve a largura mínima de cada uma, e um número maior que 1 mostra também qual peça passa dele.

## Exportações

Seguem o [desenho do Android](https://github.com/finanplus-web/finan_plus_android/blob/main/docs/design/EXPORTACOES.md). O relatório em PDF abre com o degradê azul, lilás e rosa do Início. O comprovante e a imagem de uma despesa compartilhada usam o verde. Todos saem no tema claro, para imprimir bem.
