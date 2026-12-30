# Changelog — Finan+ para Linux

## Não lançado

- **Visual "Saldo gigante"** em todas as telas, formulários, bloqueio e temas, como no Android e no web ([SALDO-GIGANTE.md](docs/design/SALDO-GIGANTE.md)): um número principal por tela, fundo com a cor do assunto, ícones novos e listas em um painel só. Os cálculos continuam os mesmos.
- **Exportações com o visual novo**: relatório em PDF, comprovante em PDF e imagem das despesas compartilhadas.
- **Janela estreita**: Ajustes, Lançamentos e o calendário cabem em janelas de cerca de 380 pixels sem cortar a direita.
- **Metas mês a mês**, como no Android ([METAS.md](docs/recursos/METAS.md)): Meu dinheiro mostra quanto falta guardar no mês, com um botão para cada meta. Ao abrir uma meta, dá para marcar os meses, pular um ou guardar só o que cabe. Uma meta também pode ficar por fora (cofrinho ou outro banco), sem mexer no saldo.
- **O previsto desconta as metas**: o que ainda falta guardar no mês sai do previsto no Início, na barra lateral, em Lançamentos e no calendário, como no Android. Quem tem metas com valor por mês vai ver um previsto menor do que antes.
- **Antecipar parcelas do cartão** ([ANTECIPAR.md](docs/recursos/ANTECIPAR.md)): as últimas parcelas vão para a fatura aberta, com o desconto do banco, ou saem da conta na hora.
- **Conta fora do Saldo atual** ([SALDO-ISOLADO.md](docs/recursos/SALDO-ISOLADO.md)): reserva, investimento ou vale-refeição podem ficar fora do Saldo atual e do previsto.
- **Simulações salvas** ([SIMULADOR.md](docs/recursos/SIMULADOR.md)): "Salvar para rever depois" guarda um plano, e a lista diz se ele ainda cabe no seu mês. Economizar ganhou "Começar com" e "Usar o que está livre".
- **Transferência não é receita:** o assistente e o calendário somavam a transferência entre contas ao que entrou e saiu no mês. Agora ela fica de fora, como no Android.
- **Reserva para meta:** o lançamento abre com "Abrir a meta" e "Excluir lançamento"; excluir devolve o valor para a conta. No calendário, ela tem um ponto próprio e não entra no total do dia.
- **Dívidas** passa a ser uma das categorias de quem começa do zero, e o CSV ganha a coluna `anotacoes`.
- **Backup:** os campos novos são os mesmos do Android (`account`, `outside`, `marks`, `closed`, `inTotal` e `sims`) e só aparecem quando usados. Backups e dados antigos abrem como antes.
- **App mais rápido:** o fundo colorido é calculado várias vezes mais depressa, sem mudar um ponto da imagem, e as outras telas são preparadas logo depois de abrir o app ou salvar, para a troca não esperar. A troca de tela, os blocos que abrem e fecham e a cor dos botões ao passar o mouse ficaram com animações mais curtas.
- **Escolher a fatura da compra no cartão** (como no Android e no web; [FATURA-DA-COMPRA.md](docs/recursos/FATURA-DA-COMPRA.md)): quando o banco fecha a fatura em outro dia, no meio da manhã ou lança a compra com atraso, dá para dizer em qual fatura a compra entra. No lançamento, **Mais opções › Fatura** tem a automática, a anterior e a seguinte. Ao abrir o cartão em Meu dinheiro, **Compras por fatura** passa de fatura em fatura e cada compra pode ir para a anterior ou a seguinte, com as parcelas seguintes junto. A data da compra não muda, e o backup ganha o campo `invoice`.

## 1.6.0 — Backup automático, comprovantes e correções da auditoria (14/12/2026)

### Backup automático

- **Backup automático** em Ajustes › Dados (como no Android 1.7): uma cópia por dia, criptografada com senha (AES-256-GCM, PBKDF2), numa pasta que você escolhe, do computador, de um pendrive ou sincronizada. Guarda as últimas 7, 14, 30 ou 60 cópias e só apaga arquivos com o nome `finan-plus-auto-…`; o resto da pasta não é tocado. A senha fica cifrada neste computador, junto com os dados. **Restaurar** reconhece essas cópias e pede a senha, inclusive as feitas pelo app Android, que usa o mesmo formato.

### Despesas compartilhadas: comprovante e histórico

- **Comprovante** (como no Android 1.9): nos detalhes da despesa, "Imagem" salva um PNG e "PDF" salva um PDF com o total, quem pagou, o que já foi recebido, o que falta e quem deve quanto, com o ícone e o nome do Finan+. Bom para mandar no grupo.
- **Histórico**: em Meu dinheiro, "Buscar no histórico" (ou "Ver todas") abre todas as despesas, com busca por nome, pessoa ou observação e filtro por situação (pendentes, parcialmente pagas, quitadas).

### Categorias e textos

- **Categorias como no Android 1.11**: "Cartão de Crédito", "Cartão", "Limite Especial" e "Cheque especial" saem da lista de despesas (cartão é forma de pagamento), e "Empréstimo" ou "Financiamento" vira **Dívidas**, com lançamentos, recorrências e limites. Acontece uma vez por computador e também ao restaurar um backup antigo; lançamentos antigos guardam o nome que tinham.
- **Sinal de menos tipográfico**: valores negativos aparecem como "− R$ 0,50", como no Android.
- **Plurais certos** no lugar de "conta(s)", "lançamento(s)", "recorrência(s)", "dia(s)" e parecidos.

### Correções da auditoria de 14/12/2026

- **Saldo igual em todas as telas:** editar um lançamento já pago para uma data futura deixava o Saldo atual diferente do gráfico e dos relatórios. Agora ele entra hoje e guarda a data escolhida como prevista, como já acontecia num lançamento novo.
- **Início fecha a conta:** "Falta receber" e "Falta pagar" passam a incluir os atrasos de meses anteriores (com uma linha dizendo quanto), e saldo atual + falta receber − falta pagar bate com o Saldo previsto.
- **Chaveiro do sistema fora do ar:** a tela de problema ganhou **Tentar de novo** e uma mensagem própria ("O chaveiro do sistema não respondeu"; os dados estão intactos). Começar do zero ficou como opção secundária e, se usada com o chaveiro fora do ar, os dados novos continuam abrindo quando ele voltar.
- **Restaurar backup com volta:** antes de substituir, o app guarda uma cópia cifrada dos dados atuais (`dados.fin.antes-de-restaurar-…`) e o aviso oferece **Desfazer** por 10 segundos.
- **CSV mais fiel:** coluna nova "movimento" (normal, transferência, meta, pagamento de fatura, estorno) para a planilha não somar em dobro; estornos saem como número negativo, não como texto.
- **Anotação:** vai para cada parcela de um lançamento parcelado, e não muda mais quando o salvamento é recusado.
- **Avisos ao entrar na sessão no AppImage:** o início automático usa o caminho do próprio AppImage (e é regravado se ele mudar de lugar). Abrir a janela enquanto a verificação do login roda não a fecha mais.
- **Textos:** "Resultado" no resumo de Lançamentos e no PDF (é receitas menos despesas; "Saldo" é o dinheiro nas contas); "Atrasada" em todas as telas; "Resumo de hoje" no Início (a data já está no título); valor interpretado no título do campo enquanto digita ("Valor da despesa (R$) · R$ 1.500,00").
- **Lançamentos acompanha a virada do mês** com o app aberto, quando estava no mês corrente.
- **Acessibilidade:** botões só com ícone têm nome para leitores de tela (vem da dica); o círculo de marcar como pago é anunciado como caixa de seleção, marcada ou não; o campo com erro fica marcado e recebe o foco.
- **Segurança explicada em Ajustes:** sem chaveiro, quem copiar a pasta abre os dados; o PIN protege a tela, não os arquivos; o aviso de backup salvo lembra que o JSON não é cifrado.
- **Mais leve:** cada salvamento refaz só a página visível; as outras são refeitas quando abertas.
- **Ficha nas lojas:** metainfo com página, capturas, cores e o comando, validado no CI (`appstreamcli`, `desktop-file-validate`); as imagens do README passam a ser atualizadas pelo workflow de capturas depois de cada merge.

### Correção

- **Corrigido: o app fechava ao escolher a situação de uma receita ou despesa** ("Já recebida", "A receber", "Já paga" ou "A pagar") no formulário de lançamento. O campo recriava a própria lista de opções no meio do clique; agora ela só é recriada quando muda de receita para despesa (ou o contrário).

### Telas que cabem na janela e barra lateral recolhível

- **Corrigido: em telas de 1366 px a página passava da janela** e cortava os cartões da direita (no Início, em Ajustes e nas outras abas). O GTK dava a todas as páginas a largura da mais larga, e o Resumo pedia uns 1540 px (as categorias com rosca, legenda e barras lado a lado). Agora cada página mede só a si mesma, as categorias do Resumo só ficam lado a lado em janelas bem largas e os botões de Contas e cartões quebram de linha. As capturas automáticas do GitHub medem a largura de cada página numa tela de 1366 px e falham se alguma passar.
- **Menu hambúrguer na barra lateral** (ou Ctrl+B): recolhe a barra até ficar só com os ícones (o nome de cada seção aparece na dica) e dá esse espaço para a página. A escolha fica salva neste computador. O menu principal, no canto direito, passou a usar o ícone de três pontos.

### Recursos do app

- **Ajustes › Recursos do app** (como no Android 1.16): oculte o que você não usa, em três grupos. Em Planejamento, Metas, Limites por categoria e Recorrências. Em Cartões e contas, Cartões de crédito. Em Extras, Assistente, Calendário e o simulador "E se...?". Ocultar só tira da tela os pontos de entrada (cartões do Início e de Meu dinheiro, a página do Assistente, a chave Lista | Calendário, a forma de pagamento no cartão, "Repetir mensalmente"); nada é apagado e as contas do app continuam iguais. Ao ocultar um recurso com dados, um aviso diz o que continua valendo (por exemplo, faturas em aberto continuam no "Falta pagar"). A escolha vai no backup com os mesmos nomes do Android e do web.
- **Nova categoria sem sair do lançamento**: no editor, a linha "Nova categoria" cria a categoria no tipo escolhido (despesa ou receita) e já deixa selecionada.
- **Avisos sob medida** (como no Android 1.17), em Ajustes › Avisos de vencimento: escolha o que entra no aviso (contas a pagar, contas atrasadas, valores a receber, faturas de cartão), a antecedência (só no dia, 1, 2, 3, 5 ou 7 dias antes) e os dias da semana em que ele sai. Nos outros dias, o aviso pode trazer só o que vence no próprio dia. As escolhas ficam neste computador, como os outros ajustes de aviso; o padrão continua igual ao de antes (todos os tipos, 2 dias antes, todo dia).
- **Saldo acumulado entre os meses** (como no Android 1.18), em Ajustes › Cálculo do saldo: ligado, Lançamentos e o Resumo mostram também o saldo que vem dos meses anteriores (com o saldo inicial das contas) e o saldo no fim do período, previsto quando o período ainda não terminou. Desligado (o padrão), cada mês mostra só o que entrou e saiu nele.
- Com o Simulador oculto em Recursos do app, o atalho "Simular meu dinheiro" também sai do Resumo.
- **Dívidas** em Meu dinheiro (como no Android 1.18): empréstimos e financiamentos montados a partir dos lançamentos da categoria Dívidas (e dos antigos "Empréstimo" e "Financiamento"), agrupando as parcelas do mesmo parcelamento. Cada dívida mostra quanto falta, a próxima parcela (em vermelho se atrasada) e quantas parcelas já foram pagas; um clique abre a próxima parcela. "Nova dívida" abre um lançamento já na categoria Dívidas. Nada novo é gravado, então o backup continua o mesmo. Pode ser oculta em Recursos do app. Como no Android, não dá mais para criar outra categoria com nome de empréstimo ou financiamento: use Dívidas.
- **Despesas compartilhadas** em Meu dinheiro (como no Android 1.8): registre uma conta paga por uma pessoa e dividida com outras, em partes iguais ou com o valor de cada um, e marque quem já devolveu (pagamento parcial, "Quitar" ou excluir um pagamento). Mostra o que falta receber e o que já foi recebido, sem mexer no saldo das contas nem nos lançamentos. Mesmas regras e mensagens do Android; as despesas vão e voltam no backup, e o comprovante guardado no celular continua ligado a elas. Pode ser oculta em Recursos do app.
- **Apoiar o Finan+** em Ajustes › Sobre: doação opcional por Pix, com "Copiar Pix copia e cola" e "Copiar chave Pix". O código é montado no próprio app, sem valor e sem internet, igual ao do Android e do web. Não há lembrete nem aviso pedindo doação.

## 1.5.0 — Em dia com o Android 1.19 (13/12/2026)

O Finan+ para Linux alcança o app Android 1.19 e o Finan+ web: backup compatível com tudo o que o Android grava, transferência entre contas, reserva para metas, estorno no cartão e anotações, os temas pastel com os ícones Phosphor, e só as cores do Finan+, sem interferência do tema do sistema.

### Só as cores do Finan+

- **O tema do sistema não interfere mais.** Temas de distribuição (como os do Zorin OS, do KDE ou o Blackline) gravam um `gtk.css` que pinta a seleção, os botões e as dicas com degradê, sombra interna ou cor direto no texto. As regras do Finan+ só trocavam a cor de fundo, então o degradê e o texto do sistema continuavam por cima. Era isso que deixava a linha selecionada da barra lateral azul-clara com texto quase invisível. Agora a seleção, os botões, as dicas, o cabeçalho, as barras de rolagem e os interruptores usam só as cores do tema escolhido no Finan+. O tema **Sistema** continua existindo, mas só escolhe entre o Claro e o OLED Cinza do Finan+, conforme o modo claro ou escuro do computador.
- **Sem degradês.** Os brilhos em degradê do fundo e da tela de bloqueio saíram, e o cartão do saldo nos temas pastel não tem mais halo colorido em volta. O GTK desenhava esses degradês em faixas visíveis e manchados atrás dos cartões; agora o fundo é liso, na cor do tema.
- **Ícones Phosphor**, os mesmos do app Android e do web, no lugar dos Material Symbols. São os 79 ícones da interface, no peso Regular, e no peso Fill para a aba selecionada da barra lateral. A licença dos ícones agora é a MIT (Ajustes › Sobre).
- As capturas automáticas (workflow **Capturas de tela**) agora fotografam o Início também com um tema do sistema "agressivo" instalado (`tools/gtk-hostil.css`), para pegar esse tipo de problema antes de publicar.

### Temas pastel e Lançamentos em pílula

#### Para quem usa

- **Temas pastel** (os mesmos do Android e do web): Gruvbox, Gruvbox OLED, Tokyo Night e Nord saíram. No lugar entraram **Lavanda**, **Sálvia**, **Pêssego** e **Céu e manteiga**, cada um em versão clara e OLED. No claro, o cartão do saldo no Início fica num tom pastel sólido com o texto escuro do tema. No OLED, o fundo é preto puro, os cartões ficam num escuro tingido com a cor do tema e o pastel vira o destaque. Sistema, Claro e OLED Cinza não mudam. Quem usava um tema que saiu passa para OLED Cinza, inclusive ao restaurar um backup. Em Ajustes › Aparência, cada tema pastel aparece ao lado da versão OLED.
- **Lançamentos em pílula, nas cores do tema** (como no Android): **Lista | Calendário** numa pílula, o mês numa pílula larga com as setas dentro e o botão de período virou a pílula **Filtros**. A opção ativa usa a cor do tema. Vale também para o período em Resumo.

#### Por dentro

| Arquivo | Mudança |
|---|---|
| `src/core/model.h`, `model.c` | `ThemeId` com os temas pastel (ids do Android); `gruvbox`, `gruvboxOled`, `tokyo` e `nord` viram `oledGray` |
| `src/ui/theme.h`, `theme.c` | Paletas pastel; `FinPalette` com `hero`, `sel`, `in_bg` e `out_bg`; CSS do topo pastel e das pílulas (`.fin-seg`, `.fin-monthpill`, `.fin-filterpill`) |
| `src/ui/page_moves.c` | `month_pill` e `filter_pill`, usados em Lançamentos e no Resumo |
| `src/ui/page_settings.c` | Seletor de tema com cada pastel ao lado da versão OLED |
| `tests/test_core.c`, `test_store.c` | `/model/theme-ids` com os temas novos e a migração dos antigos |

### Transferência, reserva para metas, estorno e anotações

#### Para quem usa

- **Transferir entre contas** (Meu dinheiro › Contas e cartões, com duas contas ou mais): sai de uma conta e entra na outra, mesmo valor e dia, sem contar como receita nem despesa. Clicar numa transferência na lista abre o editor dela, que muda os dois lados juntos ou exclui os dois.
- **Guardar numa meta tirando da conta**: no editor da meta, "Guardar ou retirar agora" com **Tirar da conta** ligado faz o valor sair do saldo da conta escolhida (ou voltar para ela, ao retirar), sem virar despesa. Clicar numa reserva na lista abre a meta.
- **Estorno no cartão**: numa despesa no cartão, a opção **Estorno (crédito na fatura)** grava o valor devolvido pela loja, que abate a fatura e o gasto da categoria. Sem parcelas nem repetição.
- **Anotação** em cada lançamento (em "Mais opções"): um lembrete só seu, fora de qualquer cálculo, o mesmo campo do Android e do web.

#### Por dentro

| Arquivo | Mudança |
|---|---|
| `src/core/ops.c`, `ops.h` | `ops_save_transfer`, `ops_transfer_legs`, `ops_save_goal_ex` (reserva para meta), `TxDraft.refund` e `TxDraft.note` |
| `src/ui/editors.c`, `pages.h` | `editor_transfer`; estorno e anotação no editor de lançamento; "Tirar da conta" no editor da meta |
| `src/ui/page_money.c` | Botão **Transferir** |
| `tests/test_core.c` | `/ops/transfer-refund-note-goal` |

### Backup em dia com o Android 1.19

O backup do Android (e do Finan+ web) passou a trazer dados que o Linux não conhecia. Restaurar um desses backups aqui deixava os totais errados, e o backup feito aqui depois perdia esses dados. Agora eles são lidos, entram certo nas contas e voltam iguais no próximo backup.

#### Para quem usa

- **Transferência entre contas** e **reserva para meta** mexem no saldo das contas, mas não contam como receita nem despesa (antes, uma transferência aparecia como receita e como despesa, e o que foi guardado numa meta aparecia como gasto). Na lista, aparecem como "Transferência", "Guardado na meta" ou "Retirado da meta".
- **Estorno no cartão** (crédito na fatura) não é mais descartado: ele abate a fatura e o gasto da categoria, e o crédito que sobra passa para a fatura seguinte, como no Android.
- **Anotações**, **despesas compartilhadas** e **recursos ocultos** feitos no Android ou no web são guardados e voltam no backup. As telas deles chegam nas próximas versões.
- Excluir um lado de uma transferência exclui os dois. Excluir uma meta devolve o que foi guardado para a conta do último depósito ("Meta excluída › nome"), como no Android.
- Transferências, reservas para metas e estornos ainda não são editados no Linux: o app avisa e sugere excluir e lançar de novo, ou editar no Android ou no web.

#### Por dentro

| Arquivo | Mudança |
|---|---|
| `src/core/model.h`, `model.c` | `Tx`: `goal_id`, `transfer_id`, `note`; `tx_is_payment`, `tx_is_goal`, `tx_is_transfer`, `tx_is_refund`; `tx_is_flow` sem fatura, meta e transferência. `AppState`: `shared_json` e `hidden_features` |
| `src/core/backup.c` | Lê e grava `goalId`, `transferId`, `note`, estorno (valor negativo só em despesa de cartão sem parcela), `hiddenFeatures` (só ids conhecidos) e `shared` (guardado como veio); transferência só vale como par, como no Android |
| `src/core/finance.c` | Fatura: crédito de estorno passa para a fatura seguinte |
| `src/core/ops.c`, `ops.h` | Excluir transferência leva os dois lados; `ops_delete_goal` devolve o guardado; `ops_goal_from_accounts`; editar transferência, meta ou estorno é recusado |
| `src/ui/page_moves.c`, `editors.c`, `pdf_render.c` | Rótulos de transferência, meta e estorno; o editor só trata como pagamento de fatura o que é pagamento de fatura |
| `tests/test_core.c` | `/backup/android-119-fields`, `/backup/transfer-refund-rules`, `/ops/transfer-goal-delete` |

## 1.4.0 — Visual novo para telas largas (26/11/2026)

A janela passa a usar a tela inteira, com o mesmo estilo do Finan+ (cabeçalho, barra lateral, fundo em degradê e cartões arredondados). Antes, cada tela ficava presa numa faixa de até 1.200–1.500 px no meio, e blocos sem dados sumiam, deixando a tela vazia.

### Para quem usa

- **Três colunas** em janelas com 1.400 px de conteúdo ou mais (novo modo de layout); duas colunas entre 720 e 1.400 px; uma abaixo de 720 px. O conteúdo vai até 2.400 px de largura.
- **Início:** saldo, próximos vencimentos (até 5, uma linha cada: "Hoje", "Amanhã", "Atrasado" ou a data) e assistente; **Evolução do saldo** dia a dia no mês (linha cheia até hoje, tracejada com a previsão até o fim do mês); **Receitas × Despesas** dos últimos 5 meses; **Onde foi o dinheiro** (5 maiores categorias do mês); **Últimos lançamentos**; **Metas** e **Limites do mês**. Os cartões de uma linha ficam da mesma altura, e cada cartão vazio explica o que aparece ali em vez de sumir.
- **Lançamentos (janelas largas):** período, busca e filtros numa barra no alto; a lista por dia no meio; à direita o resumo do período (com a barra de quanto das receitas as despesas levaram), os **Pendentes** com botão **Pagar**/**Receber** e a área **Ler fatura ou boleto**, onde dá para **soltar o PDF** direto. Botão **Exportar CSV** no alto. Em janelas menores, nada muda.
- **Resumo:** quatro indicadores no alto (receitas e despesas com a comparação, resultado do período e **gasto médio por dia**); categorias com a rosca e as barras lado a lado; ao lado, fluxo do dinheiro, simulador e o novo **Saldo acumulado** dos últimos 6 meses.
- **Meu dinheiro:** faixa no alto com **saldo das contas**, **faturas em aberto** e o que fica **livre depois das faturas**; contas e cartões com o valor à direita (clique abre o editor) e a barra do limite usado; contas, metas e limites lado a lado; **categorias em quadradinhos coloridos** ("Gerenciar" abre a lista de antes).
- **Ajustes:** lista das seções à esquerda, com **ícones coloridos** e o resumo de cada uma, e a seção escolhida aberta à direita (como nas configurações do GNOME). Em janelas estreitas continuam os cartões que abrem e fecham.
- **Aparência:** os temas aparecem como miniaturas da janela. **Gruvbox** e **Gruvbox OLED** entraram, com as mesmas cores do app Android 1.6; o **Material You saiu** (um backup com "materialBlue" abre no tema Claro, como no Android). Nova opção **Densidade** (Confortável, Padrão, Compacta), guardada só neste computador.
- **Ícones de categoria coloridos** em todas as listas, sempre na mesma cor por categoria.
- **AppImage volta a abrir no Debian 13:** ele passa a usar a biblioteca de PDF (Poppler) do próprio sistema, em vez de levar a do Ubuntu, que dependia de uma `libjpeg` que o Debian não tem.

### Por dentro

| Arquivo | Mudança |
|---|---|
| `src/ui/charts.c`, `charts.h` | Novo: gráfico de linha (com previsão tracejada), barras por mês e miniatura dos temas, em Cairo, nas cores do tema e respeitando "Ocultar valores" |
| `src/core/finance.c`, `finance.h` | `balance_on` e `balance_series`: saldo das contas no fim de cada dia, só com o que já foi pago ou recebido |
| `src/core/model.c`, `model.h` | Temas `gruvbox` e `gruvboxOled`; `materialBlue` vira Claro |
| `src/core/prefs.c`, `prefs.h` | `densidade` em `aparelho.ini` |
| `src/ui/theme.c` | Paletas Gruvbox; quadradinhos coloridos (`.fin-ico`), lista de Ajustes, linhas compactas, área de soltar PDF e densidade |
| `src/ui/app.h`, `window.c` | Modo `LAYOUT_XWIDE` (≥ 1.400 px) e `app_apply_density` |
| `src/ui/page_home.c`, `page_moves.c`, `page_reports.c`, `page_money.c`, `page_settings.c` | Telas novas descritas acima |
| `src/ui/billsheet.c`, `pages.h` | `bill_import_open_file`: abre "Ler fatura ou boleto" já lendo o PDF solto na janela |
| `src/ui/widgets.c`, `widgets.h` | `w_icon_tile`, `category_color`, `w_card_head`, `w_sep` |
| `tests/test_core.c` | `/finance/balance-series` e `/model/theme-ids` |

Para capturas de tela da documentação, `FINAN_PLUS_START_SECTION=dados` (por exemplo) abre Ajustes direto numa seção, como o `FINAN_PLUS_START_PAGE` que já existia.

## 1.3.0 — Mesmo visual e regras do Android 1.6.0 (17/10/2026)

Traz para o Linux tudo o que entrou no app Android 1.6.0 e no Finan+ web 1.4.0, com o layout de computador.

### Para quem usa

- **Seções:** Início, Lançamentos, **Meu dinheiro** (nova), **Resumo** (antes Relatórios), Assistente e Ajustes. Atalhos Ctrl+1 a Ctrl+6.
- **Meu dinheiro:** contas e cartões (com "Pagar fatura"), limites, metas, atalho para o simulador e categorias (minimizadas; "Maximizar" mostra a lista). Saíram do Início e de Ajustes. Cada parte vazia explica o que fazer e tem um atalho.
- **Início:** saldo previsto com a data e o que considera, "Falta receber" / "Falta pagar" e os **próximos 3 vencimentos**.
- **Ajustes** em grupos: Personalização, Planejamento e automação, Segurança e dados, Aplicativo.
- **Formulário:** valor em destaque; categoria, data e **descrição opcional** (em branco, vale o nome da categoria); conta, situação, parcelas e repetição em **Mais opções**.
- **Pendente ou realizado:** lançamento novo só vem como pago/recebido se a data for hoje. Ao confirmar um pendente, a data vira a do dia e a **data prevista** fica guardada ("previsto 10/10/2026"); voltar a pendente restaura a data. Confirmar pede confirmação e mostra **Desfazer**.
- **Lista:** situação por escrito (Paga, A pagar, Vencida · a pagar, No cartão, Prevista · recorrência); lista vazia com Despesa/Receita.
- **Resumo:** resultado do período ("sobraram R$ X") e **fluxo do dinheiro** (de onde veio e para onde foi).

### Dados

- **Data prevista no backup** (`scheduledDate`), igual ao Android 1.6.0 e ao Finan+ web 1.4.0.
- **Valores exatos:** o texto do número vira centavos direto (`money_from_decimal`, metade para cima), sem multiplicar ponto flutuante.
- **Teto de segurança** para a soma dos valores e **limites de tamanho** para backups de fora (50.000 lançamentos, 100 contas, 100 cartões, 1.000 recorrências, 1.000 metas, 500 categorias por tipo). O app não deixa criar além disso; os dados que já estão no computador sempre abrem.
- Testes novos em `tests/test_core.c` (`/v160/…`).

## Também nesta versão — Ler fatura ou boleto

- **Ler fatura ou boleto, ajustes na tela de conferência:** quando o valor e o vencimento vêm do mesmo código do boleto, o trecho aparece uma vez só ("Valor e vencimento do código do boleto"); a categoria começa em **Outros** (ou Moradia para conta de consumo, ou a sugerida pelo assistente) em vez de Alimentação; na fatura de cartão sem nenhuma compra lançada, o aviso diz "Nenhuma compra deste cartão lançada nesta fatura no Finan+" em vez de "Faltam R$ X em compras".

Novo: o Finan+ lê o **valor** e o **vencimento** de uma fatura em PDF, de uma **linha digitável de boleto** ou de um **Pix copia e cola**, e preenche o lançamento para você conferir. Tudo no computador, sem internet. Detalhes em [FATURAS.md](docs/recursos/FATURAS.md). O mesmo foi feito no app Android e no Finan+ web.

- **Onde:** Novo lançamento (despesa) › **Ler fatura ou boleto**, e no cartão › **Ler a fatura deste cartão (PDF)**.
- **Boleto e Pix:** a linha digitável (bancário, 47 números, e arrecadação, 48) e o Pix copia e cola têm os dígitos verificadores e o CRC conferidos; o valor e o vencimento saem do próprio código. O fator de vencimento considera a virada de 22/02/2025.
- **Texto da fatura:** rótulos como "Total desta fatura" e "Vencimento", ignorando pagamento mínimo, limite, fatura anterior e próximo vencimento. Abaixo dos campos aparece o trecho de onde cada valor saiu.
- **PDF com senha:** o app pede a senha e abre o arquivo só na memória (um arquivo anônimo, `memfd`, que nunca vai para o disco); nunca tenta adivinhar. PDF com proteção só contra cópia abre sem senha. A senha pode ser **lembrada por cartão** (desligado por padrão), cifrada com a chave dos dados em `faturas.fin`, fora do backup; dá para esquecer no cartão, e excluir o cartão ou "Apagar tudo" apagam junto.
- **Boleto ou conta** vira despesa pendente no vencimento (ou já paga). **Fatura de cartão** é comparada com a fatura calculada pelo Finan+ e a diferença pode ser lançada no cartão.
- A leitura do PDF roda numa thread à parte (a janela não trava). PDF só imagem (escaneado) mostra o aviso "PDF sem texto": a leitura de imagens (OCR) fica para uma próxima etapa.
- **Nova dependência: Poppler** (`poppler-glib` ≥ 22.02, GPL-2.0 ou posterior). O `.deb` passa a depender de `libpoppler-glib8t64` (ou `libpoppler-glib8`), o AppImage leva a biblioteca junto e o fluxo de publicação instala `libpoppler-glib-dev`.
- O PDF não é aberto com `poppler_document_new_from_bytes`/`_from_stream`/`_from_fd`: no Poppler 24.02 (Ubuntu 24.04) eles releem memória já liberada quando a senha está errada e podiam travar o app. O caminho usado (`/proc/self/fd` do `memfd`) foi conferido com o Valgrind.

| Arquivo | Mudança |
|---|---|
| `src/core/bill.c`, `bill.h` | Novo: boleto, Pix, leitura do texto e comparação com a fatura do cartão |
| `src/core/billpdf.c` | Novo: abre o PDF com o Poppler (com senha) e junta o texto em linhas pela posição |
| `src/core/store.c`, `store.h` | Senhas lembradas (`store_bill_password`, `store_set_bill_password`); "Apagar tudo" apaga |
| `src/ui/billsheet.c` | Novo: a tela "Ler fatura ou boleto" |
| `src/ui/editors.c`, `pages.h` | Atalho no novo lançamento; no cartão, "Ler a fatura" e "Esquecer senha"; excluir o cartão esquece a senha |
| `tests/test_bill.c`, `tests/fixtures/faturas/` | 11 testes, incluindo PDFs de exemplo com e sem senha (fatura fictícia) e as senhas lembradas |
| `meson.build`, `packaging/`, `.github/workflows/release.yml`, `README.md` | Dependência do Poppler e documentação |

## Próxima versão — AppImage

- **AppImage** para rodar sem instalar ou em distribuições sem `.deb`, publicado nas Releases junto com o `.deb` a partir da próxima versão. Contribuição de [@satodu](https://github.com/satodu) ([PR #1](https://github.com/finanplus-web/finan_plus_linux/pull/1)): `packaging/build-appimage.sh` e o passo no fluxo de publicação.
- Ajustes por cima da contribuição: o `AppRun` não deixa mais uma entrada vazia no `LD_LIBRARY_PATH` (o que faria o sistema procurar bibliotecas na pasta atual); o `appimagetool` agora é a versão 1.9.1 fixa, conferida pelo SHA-256, em vez da "mais recente" de um projeto descontinuado; o README diz o que o AppImage precisa no sistema (GTK 4.12+, libadwaita 1.5+ e, em algumas distros, `libfuse2`).

## 1.2.1 — Recorrências aparecem nos próximos meses (10/10/2026)

**Problema (relatado pelo autor no Android e na web, mesma regra aqui):** a receita fixa "Adiantamento Quinzenal" (todo dia 15) não aparecia em novembro e dezembro no calendário, enquanto uma despesa parcelada aparecia. Causa: toda recorrência só vira lançamento quando o mês chega; as parcelas são criadas de uma vez.

**Agora:** nos meses que ainda não chegaram, as recorrências ativas aparecem como **Previsto** no calendário, na Lista (quando o período chega lá), nas pendências do mês e no saldo previsto ao fim do dia. Clicar num previsto abre a recorrência; mudar ou pausar a recorrência muda os previstos na hora. **Nada é gravado**: o lançamento real continua sendo criado quando o mês chega. Mesma regra do Android 1.4.1 e do Finan+ web 1.3.1. Detalhes em [RECORRENCIAS.md](docs/recursos/RECORRENCIAS.md).

| Arquivo | Mudança |
|---|---|
| `src/core/finance.c` | `projection_between`, `tx_is_projected`; `future_balance` conta os previstos |
| `src/core/period.c` | Calendário (`CalMonth.projected`) e pendências do mês contam os previstos |
| `src/core/ops.c` | Previsto não alterna pago/pendente |
| `src/ui/page_moves.c`, `page_calendar.c` | Lista inclui os previstos; linha "Previsto · recorrência" abre a recorrência (`tx_row_activate`) |
| `tests/test_period.c` | 4 testes novos (os mesmos do Android e da web) |

## 1.2.0 — Calendário, simulador "E se…?", Relatórios, Início e Lista renovados (10/10/2026)

O Finan+ para Linux recebe tudo o que chegou ao app Android (1.1.1 a 1.4.0) e ao Finan+ web (1.2.0 e 1.3.0) desde a primeira versão, com as mesmas regras e os mesmos testes. Fica de fora só o que existe apenas no celular: acesso pela rede, gestos de deslizar e widget.

**Calendário de lançamentos** (Lançamentos › Calendário; detalhes em [CALENDARIO.md](docs/recursos/CALENDARIO.md)):
- O mês em grade (semana começando no domingo), com o saldo de cada dia abreviado ("+5,2 mil", "−120"), pontinhos de receita (verde), despesa (vermelho) e cartão (roxo) e alerta nos dias com conta atrasada ou fatura vencida. Hoje tem contorno; o dia escolhido fica preenchido.
- Faturas em aberto no dia do vencimento (clicar abre "Pagar fatura"). Compras no cartão aparecem no dia, mas só contam no saldo pela fatura.
- Totais do mês (Entradas, Saídas, Resultado) e, no dia escolhido: lançamentos, saldo do dia, **saldo previsto ao fim do dia** (de hoje em diante) e botões **Receita** e **Despesa** já com a data.
- **Clicar de novo** no dia escolhido (ou dois cliques), **botão direito** ou **segurar** abre o lançamento novo com a data; numa data futura, ele começa pendente.
- Setas, **Page Up/Page Down** e "Voltar para hoje" trocam de mês. Calendário à esquerda e o dia à direita; em janelas estreitas, um embaixo do outro.
- "Ocultar valores": ficam só os pontinhos. Leitor de tela: cada dia é lido como frase ("6 de outubro, terça-feira, 1 lançamento, saldo do dia menos R$ 119,90, em atraso").

**Simulador "E se…?"** (em Relatórios; detalhes e contas em [SIMULADOR.md](docs/recursos/SIMULADOR.md)): quatro perguntas — economizar por mês, quanto tempo para comprar algo, mudança na renda e antecipar uma dívida parcelada. Parte da média dos 3 meses completos anteriores (só realizados), que dá para ajustar. **Nada é gravado.** "Transformar em meta" abre o formulário de meta já preenchido.

**Relatórios renovados:** mesmo ‹ mês › da aba Lançamentos (período compartilhado), botão **PDF** no título, Receitas e Despesas realizadas com comparação justa (mês atual contra os mesmos dias do mês anterior; outro mês contra o anterior inteiro; período livre contra o mesmo tamanho logo antes), cartão "Nada realizado… ainda" com o que falta receber e pagar e o link **Ver no calendário**, e texto no lugar do gráfico de evolução vazio. Saiu o cartão "Este mês × mês anterior".

**Início mais enxuto:**
- Data no formato "Sábado, 10 de outubro". Embaixo de Receitas e Despesas do mês: "a receber" e "a pagar" (inclui faturas que vencem no mês). A barra de uso das receitas só aparece quando já entrou receita.
- Saíram os botões Receita, Despesa e Meta do cartão de saldo (os botões do topo e Ctrl+N, Ctrl+Shift+N e Ctrl+M fazem o mesmo).
- Assistente compacto: as 2 frases mais úteis (regra em [ASSISTENTE.md](docs/recursos/ASSISTENTE.md)), a dica principal e um link só.
- Seções com um título só; uma conta só ocupa a linha inteira; Limites e Metas só aparecem quando existem, e antes disso o cartão **"Comece por aqui"** tem os atalhos.
- O cartão "Vencimentos (30 dias)", que só existe no computador, continua, agora com "Ver pendentes".
- Duas colunas a partir de 720 px: saldo, vencimentos e contas na larga; assistente, limites, metas e "Comece por aqui" na estreita.

**Lançamentos › Lista mais enxuta:** ‹ mês › com o botão **Período e filtros** (datas livres, Este mês, 30 dias, Tudo e a situação, inclusive "Realizados"); busca compacta; filtros de um toque (Todos, Receitas, Despesas, Pendentes); resumo do período num cartão só, com o que está pendente e o saldo previsto; lançamentos agrupados por dia com o saldo do dia (a data não se repete em cada linha). Saiu a comparação receitas × despesas (está em Relatórios).

**Segurança e acabamento (auditoria do app Android 1.1.1):**
- **Limite de tentativas do PIN gravado no computador:** depois de 5 erros, a espera começa em 30 s e dobra até 1 hora. Fechar o app ou reiniciar o computador não zera mais a contagem (antes ficava só na memória). A tentativa é contada antes da conferência, e "Remover PIN" em Ajustes segue o mesmo limite.
- **Bloqueio automático** saiu dos dados (que vão para o backup) e ficou só neste computador: restaurar um backup não muda mais a segurança. Novas opções: *Imediatamente* (padrão, bloqueia ao sair da janela), 1, 5, 15 ou 30 minutos, ou *Só ao abrir o app*. Quem usava "Desativado" passa para *Imediatamente*, como no Android; quem prefere o comportamento antigo escolhe *Só ao abrir o app*. Voltar do seletor de arquivos do próprio Finan+ não pede o PIN de novo (até 5 minutos).
- **"Ocultar valores"** também oculta as porcentagens (uso das receitas, limites, variação entre períodos e a parte do que sobra no simulador).
- **Descartar alterações?** Fechar um editor (Esc, Cancelar ou ×) com alterações não salvas pergunta antes de descartar; sem alterações, fecha direto.

| Arquivo | Mudança |
|---|---|
| `src/core/period.c`, `period.h` (novos) | Período e setas de mês, pendências, saldo do dia, comparação dos Relatórios e regras do calendário (tradução de `Period.kt` e `MonthCalendar.kt`) |
| `src/core/simulator.c`, `simulator.h` (novos) | Base, economizar, comprar, renda, dívidas e quitação (tradução de `Simulator.kt`) |
| `src/core/assist_insights.c`, `assist.h` | `MonthReport.highlights`: as 2 frases do Início por prioridade |
| `src/core/prefs.c`, `prefs.h` | Limite de tentativas do PIN gravado (relógio monotônico no mesmo boot, de parede em outro) e bloqueio automático do computador |
| `src/ui/page_calendar.c` (novo) | Tela do calendário |
| `src/ui/simulator.c` (novo) | Diálogo "E se…?" |
| `src/ui/page_home.c` | Início enxuto |
| `src/ui/page_moves.c` | Chave Lista/Calendário, ‹ mês ›, Período e filtros, filtros de um toque, resumo e lista por dia |
| `src/ui/page_reports.c` | Relatórios renovados |
| `src/ui/editors.c` | `editor_tx_on` (lançamento com data), `editor_goal_pre` (meta preenchida), "Descartar alterações?" |
| `src/ui/window.c`, `lock.c`, `page_settings.c`, `data.c`, `pdf.c` | Bloqueio automático novo, limite de tentativas e tolerância do seletor de arquivos |
| `data/icons/symbolic/` | Ícones `chevron-left` e `view-list` (Material Symbols, Apache 2.0) |
| `tests/test_period.c` (novo), `tests/test_store.c` | 17 casos do Android 1.4.0 (período, calendário, simulador e frases do Início) e o limite de tentativas: 88 testes no total |

Os dados e o formato do backup **não mudaram** (o campo `autoLock` continua sendo lido e gravado, para compatibilidade, mas não manda mais no bloqueio deste computador).

Como foi verificado: os 88 testes passaram; o app foi aberto sob Xvfb (GTK 4.14, libadwaita 1.5, Ubuntu 24.04, o mesmo do GitHub Actions) com dados de demonstração, em 1440, 1100 e 700 px de largura: Início, Lista, filtros, Período e filtros, calendário (clique, dois cliques, botão direito, lançamento com data futura), Relatórios, as quatro perguntas do simulador, "Ocultar valores" e "Descartar alterações?", sem avisos do GTK.

## Ícone novo: F+ (10/10/2026)

- O ícone do Finan+ passou a ser o monograma **F+**: o F em azul (`#4269d8`) com o "+" num círculo, sobre o fundo claro do app (`#eef4ff`, com os brilhos azul e rosa). É o mesmo ícone do app Android e do Finan+ web.
- `data/icons/app/` traz os PNG novos de 16 a 512 px (instalados em `hicolor/<tamanho>/apps`) e dois arquivos novos que o `meson install` também instala: `com.finanplus.FinanPlus.svg` em `hicolor/scalable/apps` (nítido em qualquer tamanho e escala de tela) e `com.finanplus.FinanPlus-symbolic.svg` em `hicolor/symbolic/apps` (silhueta para painéis e temas que usam ícones simbólicos).
- O ícone aparece no menu de aplicativos, na janela, na tela de bloqueio e nas notificações. Nenhum código C mudou: tudo usa o nome `com.finanplus.FinanPlus`, como antes.
- Fontes em vetor (com e sem sombra, só o símbolo e uma cor) em [`docs/icone/`](docs/icone/).

## 1.1.8 — correção das dicas de ritmo do assistente (08/10/2026)

**Problema (relatado pelo autor no Finan+ web, mesma regra aqui):** no dia 8, com R$ 500 de receita e uma única despesa de R$ 200, o assistente avisava "Despesas podem passar das receitas" com R$ 775 previstos. A conta multiplicava aquela compra pelos dias do mês (R$ 200 ÷ 8 × 31), como se ela se repetisse todo dia. O mesmo valia para "Ritmo do limite".

**Regra nova** (`insights_project` em `src/core/assist_insights.c`; detalhes em [ASSISTENTE.md](docs/recursos/ASSISTENTE.md)), a mesma do app Android 1.3.0 e do Finan+ web 1.2.1:
- **Mínimo de dados:** a projeção só é feita com pelo menos **5 despesas variáveis pagas no mês** ("Ritmo do mês") ou **3 na categoria** ("Ritmo do limite"). Com menos, a dica não aparece.
- **Gasto pontual:** uma despesa que sozinha passa de **metade** do gasto variável conta uma vez, sem ser multiplicada pelos dias.
- O "Por quê?" mostra o gasto pontual separado e explica o mínimo de despesas.

Testes: os dois testes antigos de ritmo usavam uma ou duas despesas (o padrão do problema) e passaram a usar dados suficientes; um teste novo cobre o caso relatado e o gasto pontual. 70 no total.

## 1.1.7 — correções da auditoria do app Android (06/10/2026)

A auditoria do Finan+ Android encontrou três erros nas regras financeiras que as três versões compartilham. Esta versão aplica as mesmas correções do Android 1.1.1 e do Finan+ web 1.1.2.

- **Recorrência reativada:** ao reativar uma recorrência pausada (Ajustes › Recorrências), os meses em que ela ficou parada não geram mais lançamentos de uma vez. Ela retoma a partir do mês atual (`ops_resumed_last`). Uma recorrência que já estava ativa continua recuperando os meses atrasados.
- **Pagamento de fatura:** em Lançamentos, o pagamento de fatura mostrava o botão de pago/pendente, e desmarcá-lo descontava o mesmo valor duas vezes (fatura reaberta + pagamento pendente). Agora ele aparece com um ícone fixo, e o núcleo recusa a troca (`ops_can_toggle_paid`), como já acontecia com as compras no cartão.
- **Backup com valores gigantes ou booleanos:** valores acima de R$ 9.999.999.999.999,99 (o limite da digitação) e `true`/`false` em campos de dinheiro são recusados; antes, somas estouravam e o saldo podia trocar de sinal.
- 3 testes novos: 69 no total.

## 1.1.6 — cantos das listas arredondadas (05/10/2026)

- Com tema próprio do sistema (ex.: Blackline no KDE), as listas arredondadas — como "O que há de novo" e "Detalhes" na janela Sobre, e as dos editores — mostravam um quadrado claro atrás dos cantos: o tema pintava o fundo da lista sem arredondar. O tema do Finan+ agora define fundo, cantos e contorno dessas listas (`list.boxed-list` em `build_widgets()`, `src/ui/theme.c`).
- A barra lateral também deixa de receber o fundo de linha desses temas; só o item escolhido e o item sob o mouse ficam destacados.
- Conferido nos temas Claro e Tokyo Night com um `gtk.css` que imita o problema.

## 1.1.5 — acabamento visual (05/10/2026)

- **Lançamentos vazio:** sem lançamentos no período, a lista ficava em branco. Agora aparece um aviso com ícone ("Nenhum lançamento neste período" e como adicionar). O aviso é um componente próprio ao lado da lista, porque `gtk_list_box_remove_all()` descartava o aviso nativo da `GtkListBox` a cada atualização.
- **Tema próprio do sistema (KDE, ex.: Blackline):** o `~/.config/gtk-4.0/gtk.css` desses temas repinta botões principais, seleção da barra lateral, campos, chaves e caixas de marcar, deixando cinza sobre cinza dentro do Finan+. O tema do Finan+ agora também define essas partes diretamente (`build_widgets()` em `src/ui/theme.c`), só dentro do app.
- **Seletor Despesa/Receita** do novo lançamento: o lado escolhido usa a cor de destaque do tema (antes ficava cinza apagado).
- **Só ícones Material:** setas ↑/↓ de Receitas/Despesas, "●" de Privado, "✓"/"⚠" de metas e limites e as bolinhas de cor dos temas eram símbolos de texto; viraram ícones Material Symbols (função nova `w_icon_label()` em `widgets.c`) ou desenho. As bolinhas de cor dos temas ganharam contorno, para a cor clara não sumir no cartão claro.
- **Gráfico "Últimos 6 meses":** mês sem valor não desenha mais um tracinho no zero.
- Conferido em português, GTK 4.18 + libadwaita 1.7, com um `gtk.css` imitando tema escuro do KDE: Início, Lançamentos (vazio e com dados), Relatórios, Ajustes e novo lançamento, temas Sistema e Tokyo Night.

## 1.1.4 — Relatórios não fecham mais o app (05/10/2026)

- Abrir Relatórios sem lançamentos nos últimos 6 meses fechava o programa (divisão por zero no gráfico "Últimos 6 meses": a escala do eixo arredondava para zero). A escala agora tem passo mínimo de R$ 1,00, e sem valores o gráfico mostra o eixo de R$ 0 a R$ 100.
- Novo teste: o passo da escala nunca é zero, para qualquer valor de 0 a R$ 4,99.
- Conferido abrindo as 5 telas sem nenhum lançamento, em português, com GTK 4.14 e 4.18.

## 1.1.3 — botões da janela na tela de bloqueio (05/10/2026)

- Com o app bloqueado pelo PIN, a janela não tinha os botões de fechar, minimizar e maximizar (a barra superior fica escondida para não mostrar nada). Agora a tela de bloqueio e a tela "Não foi possível abrir seus dados" têm uma barra transparente só com esses botões; também dá para arrastar a janela por ela.

## 1.1.2 — temas com o sistema em português (05/10/2026)

**Causa real de "clico no tema e nada muda":** as cores do tema eram escritas com a vírgula decimal do idioma do sistema. Em português saía `rgba(17,24,39,0,86)` em vez de `rgba(17,24,39,0.860)`; o GTK recusava todas as cores ("Theme parser error: Expected ')' at end of rgba()") e nenhum tema era aplicado. Agora as cores são escritas sempre com ponto (`g_ascii_formatd`), independentemente do idioma.

Conferido com o sistema em português (pt_BR.UTF-8), GTK 4.18 e libadwaita 1.7: a versão anterior gerava 474 erros de tema ao abrir; esta, nenhum, e os 6 temas trocam normalmente.

## 1.1.1 — correção dos temas (05/10/2026)

Em alguns sistemas, clicar num tema em Ajustes › Aparência não mudava nada. Causas tratadas:

- **Tema forçado pelo sistema:** algumas distribuições e ferramentas de personalização gravam `~/.config/gtk-4.0/gtk.css` redefinindo as cores do libadwaita, e esse arquivo tinha prioridade sobre o Finan+. Agora o tema do Finan+ fica acima dele (só dentro do Finan+; os outros programas continuam como estão).
- **`GTK_THEME`:** se essa variável estiver definida, ela é ignorada pelo Finan+, porque força um tema GTK por cima do libadwaita.
- **libadwaita 1.6 ou mais nova** (distribuições recentes) pinta os componentes com variáveis CSS; o tema agora define também essas variáveis.
- Trocar o tema mostra a confirmação "Tema: …", e, se a gravação falhar, o app avisa (antes o erro ficava escondido).
- Novo `finan-plus --diagnostico`: mostra as versões do GTK e do libadwaita, `GTK_THEME` e se existe `gtk.css` do usuário. Com `FINAN_PLUS_DEBUG=1`, o app registra no terminal cada tema aplicado.

Testado sob Xvfb com um `gtk.css` do usuário que força outras cores e com `GTK_THEME=Adwaita:dark`: os 6 temas trocam normalmente. Os 66 testes continuam passando.

## 1.1.0 — primeira versão para Linux (03/10/2026)

Versão nativa em **C com GTK 4 e libadwaita**, com todas as funções do app Android 1.1.0 e janela pensada para computador e notebook. A lista completa está em [FUNCIONALIDADES.md](docs/recursos/FUNCIONALIDADES.md).

### O que foi feito

| Parte | Arquivos | O que é |
|---|---|---|
| Núcleo | `src/core/date.c`, `model.c`, `money.c`, `finance.c`, `ops.c`, `backup.c` | Tradução do núcleo Kotlin: datas, modelo, dinheiro em centavos, faturas, saldos, recorrências, parcelas, metas, lembretes, CSV, validações com as mesmas mensagens e backup JSON compatível |
| Assistente | `src/core/assist_*.c`, `assist.h` | Texto, dicionário, categorizador (Naive Bayes), resumo, 7 dicas e perguntas, com as mesmas regras e limites |
| Relatório | `src/core/report.c` | Números do relatório em PDF |
| Armazenamento | `src/core/store.c` | Arquivo criptografado (libsodium) com a chave no chaveiro do sistema (libsecret) e gravação atômica. Nunca sobrescreve dados que não conseguiu abrir |
| Este computador | `src/core/prefs.c` | PIN (Argon2id), avisos, assistente, dicas dispensadas e tamanho da janela |
| Janela | `src/ui/window.c`, `widgets.c`, `theme.c` | Barra lateral, layout em 1, 2 ou 3 colunas conforme a largura, atalhos, temas em CSS, relógio do dia, bloqueio automático |
| Telas | `src/ui/page_home.c`, `page_moves.c`, `page_reports.c`, `page_assist.c`, `page_settings.c` | Início, Lançamentos, Relatórios, Assistente e Ajustes |
| Diálogos | `src/ui/editors.c`, `lock.c`, `data.c`, `pdf.c`, `pdf_render.c`, `notify.c`, `misc.c` | Editores, PIN, arquivos, PDF (Cairo + Pango), avisos, Sobre e atalhos |
| Sistema | `data/*.desktop`, `*.metainfo.xml`, `finan-plus.1`, ícones | Integração com o menu de aplicativos, ícone, manual (`man finan-plus`) |
| Ícones | `data/icons/symbolic/` | 76 Material Symbols Rounded (peso 300): os 36 do app Android, convertidos de volta para SVG, e 40 novos para a interface de computador. Apache 2.0, ver `third_party/material-symbols/` |
| Testes | `tests/test_core.c`, `test_store.c`, `test_pdf.c` | Os 60 casos do app Android, mais 4 de armazenamento/PIN e 2 de PDF |

### Novidades em relação ao Android

- Cartão "Vencimentos" (30 dias) no Início e saldo na barra lateral, no lugar do widget.
- Rosca de despesas por categoria também na tela de Relatórios, não só no PDF.
- Atalhos de teclado para todas as ações principais.
- Opção de avisar vencimentos ao entrar na sessão, com o app fechado.
- Tela de recuperação quando a chave do chaveiro não abre os dados (nada é sobrescrito).

### Verificação

- `meson test`: 66 testes, todos passando. O núcleo também foi testado com AddressSanitizer e UndefinedBehaviorSanitizer.
- A interface foi exercitada sob Xvfb com ASan (criar lançamento, marcar como pago, exportar CSV/backup, PDF, assistente, Ajustes, PIN), sem erros de memória.
- Uma revisão de código encontrou 4 problemas, já corrigidos:
  - atalhos ativos na tela de problema poderiam gravar por cima dos dados;
  - seletores de arquivo continuavam abertos depois do bloqueio;
  - Enter repetido podia salvar duas vezes;
  - a busca de categoria no editor não filtrava.
