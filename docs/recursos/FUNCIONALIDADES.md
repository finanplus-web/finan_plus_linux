# Finan+ para Linux — todas as funcionalidades

Lista completa do que o app faz e de onde fica cada coisa, comparada com o app Android. O código C do núcleo é uma tradução direta do Kotlin e passa nos mesmos casos de teste (núcleo, assistente, relatório, período, calendário e simulador). Desde a 1.5.0 lê e grava o mesmo backup do app Android 1.19 e do Finan+ web (despesas compartilhadas, saldo acumulado por mês e recursos ocultos também já têm tela aqui), menos as que só fazem sentido no celular (veja o fim desta página).

## Janela para computador e notebook

| O quê | Como funciona |
|---|---|
| Barra lateral | Início, Lançamentos, Meu dinheiro, Resumo (antes Relatórios), Assistente e Ajustes. No rodapé, o saldo atual e o previsto para o fim do mês ficam sempre à vista. |
| Colunas que se reorganizam | A largura do conteúdo define o layout: **1.400 px ou mais**, três colunas; **720 a 1.400 px**, duas; **abaixo de 720 px**, uma só. O conteúdo usa a largura toda (até 2.400 px). Cartões de uma mesma linha ficam da mesma altura. |
| Janela estreita | Abaixo de 720sp a barra lateral vira uma página, com botão de voltar, e os botões do topo ficam só com o ícone. A janela vai até 360 × 480. |
| Barra superior | Botões "Despesa" e "Receita", busca, ocultar valores, bloquear (quando há PIN) e o menu (PDF, CSV, backup, restaurar, atalhos, sobre). |
| Formulários | Editores em diálogos, no padrão GNOME: Cancelar à esquerda, Salvar à direita, Enter salva. Fechar (Esc, Cancelar ou ×) com alterações não salvas pergunta **"Descartar alterações?"**; sem alterações, fecha direto. |
| Tamanho da janela | O tamanho e o estado maximizado são lembrados entre as sessões. |
| Avisos rápidos | Confirmações curtas na parte de baixo da janela ("Lançamento salvo", "Backup salvo"…). |

### Atalhos de teclado (Ctrl+? mostra todos)

| Atalho | Ação |
|---|---|
| Ctrl+N / Ctrl+Shift+N | Nova despesa / nova receita |
| Ctrl+M | Nova meta |
| Ctrl+F | Buscar lançamentos |
| Page Up / Page Down | Mês anterior / próximo mês (no calendário) |
| Ctrl+K | Perguntar ao assistente |
| Ctrl+1 … Ctrl+6 (Ctrl+, para Ajustes) | Trocar de seção (Início, Lançamentos, Meu dinheiro, Resumo, Assistente, Ajustes) |
| Ctrl+H | Ocultar ou mostrar valores |
| Ctrl+L | Bloquear agora (com PIN) |
| Ctrl+P / Ctrl+E | Relatório em PDF / exportar CSV |
| Ctrl+S / Ctrl+O | Salvar backup JSON / restaurar backup |
| F10 | Menu principal |
| Ctrl+Q | Sair |

Com um diálogo aberto, os atalhos globais esperam, para não abrir um editor por cima do outro.

## Início

Em janelas com 1.400 px de conteúdo ou mais: saldo, próximos vencimentos e assistente na primeira linha; evolução do saldo, receitas × despesas e onde foi o dinheiro na segunda; últimos lançamentos, metas e limites na terceira. Cartão sem dados explica o que vai aparecer nele, em vez de sumir.

- **Evolução do saldo:** saldo das contas no fim de cada dia do mês, só com o que já foi pago ou recebido (linha cheia até hoje). Depois de hoje, linha tracejada com o saldo previsto de cada dia (pendências, faturas e recorrências até ele). O ponto de hoje mostra o valor.
- **Receitas × Despesas:** barras dos últimos 5 meses (realizado).
- **Onde foi o dinheiro:** as 5 categorias com mais despesas pagas no mês, com link para o Resumo.
- **Últimos lançamentos:** os 6 mais recentes até hoje (clique abre o editor).
- **Metas** (até 3, com %) e **Limites do mês** (até 4, com a barra que muda de cor); sem nenhum, um atalho para criar.

- Data do dia ("Sábado, 10 de outubro"), que muda sozinha à meia-noite e quando a janela volta a ficar ativa, e o selo "Privado".
- Saldo atual e saldo previsto para o fim do mês. O previsto inclui pendências, as faturas que vencem até lá e o que falta guardar nas metas. Contas fora do Saldo atual não entram e aparecem numa faixa logo abaixo ([SALDO-ISOLADO.md](SALDO-ISOLADO.md)).
- Receitas e despesas realizadas no mês e, embaixo delas, o que ainda falta: **"a receber"** e **"a pagar"** (contas pendentes fora do cartão e faturas em aberto que vencem no mês), para o R$ 0,00 não esconder o que vem.
- Barra de uso das receitas e selo "% economizado", só quando já entrou alguma receita.
- **Próximos vencimentos** (até 5; uma linha cada, com "Hoje", "Amanhã", "Atrasado" ou a data). Antes: **Vencimentos (30 dias)** (só na versão Linux; no Android esse papel é do widget): contas a pagar, valores a receber e faturas. Itens em atraso aparecem em vermelho, e um clique abre o lançamento ou o pagamento da fatura. "Ver pendentes" abre a Lista com o filtro Pendentes.
- **Assistente compacto:** as 2 frases mais úteis do mês (regra em [ASSISTENTE.md](ASSISTENTE.md)), a dica principal e um link só ("Abrir assistente" ou "Ver as N dicas"). O resumo completo, o "Por quê?" e as perguntas ficam na tela Assistente.
- **Contas e cartões:** contas com o saldo de cada uma; cartões com a fatura atual, o vencimento, o disponível e "Pagar fatura". Com uma conta só e nenhum cartão, ela ocupa a linha inteira.
- **Limites do mês** e **Metas** só aparecem quando existe algo, com "Novo"/"Nova" no título. Limites: barra que muda de cor a partir de 80% ("Atenção") e acima do limite. Metas: quanto foi guardado, quanto guardar por mês até o prazo, o mês em que ela termina e o aviso "após o prazo". Em cima, o que falta guardar neste mês, com um botão por meta; clicar numa meta abre os meses para marcar ([METAS.md](METAS.md)).
- **Comece por aqui:** enquanto não há limites ou metas, atalhos para "Definir um limite mensal" e "Criar uma meta"; cada linha some quando deixa de fazer sentido.
- Os botões Receita, Despesa e Meta saíram do cartão de saldo: os botões do topo da janela (e Ctrl+N, Ctrl+Shift+N, Ctrl+M) fazem o mesmo.

## Lançamentos

**A partir de 1.080 px de conteúdo:** período, busca e filtros numa barra no alto; a lista por dia no meio; à direita o resumo do período, os **Pendentes** do período (até 5, os mais antigos primeiro, com **Pagar**/**Receber**, que pede confirmação e oferece Desfazer) e **Ler fatura ou boleto**, onde dá para **soltar um PDF** (abre a leitura já com o arquivo) ou escolher/colar o código. Botão **Exportar CSV** no alto. Abaixo disso, o painel fica à esquerda, como antes.

- Chave **Lista | Calendário** no alto. O calendário está descrito em [CALENDARIO.md](CALENDARIO.md).
- **‹ Outubro de 2026 ›:** as setas andam um mês inteiro. O botão ao lado abre **Período e filtros**: datas livres (De/Até), Este mês, 30 dias, Tudo e a situação (Todos, Realizados, Pendentes). Ele fica destacado quando há período livre ou "Realizados". Um período livre aparece como "01/10/2026 a 15/10/2026". O período também vale para Relatórios.
- Busca por descrição ou categoria sem diferenciar acento ("cafe" encontra "Café").
- **Filtros de um toque:** Todos, Receitas, Despesas e Pendentes (Receitas/Despesas combinam com Pendentes).
- **Resumo do período** num cartão só: Receitas, Despesas e Saldo, com "a receber", "a pagar" e o saldo "previsto" (com as pendências), e a frase "As despesas são X% das receitas do período".
- **Lista por dia:** os lançamentos ficam agrupados por dia ("Hoje · Sábado, 10 de outubro"), com o saldo do dia à direita, pela mesma regra do calendário. Cada linha mostra ícone da categoria, descrição, categoria · conta ou cartão, situação ("Em atraso" em vermelho), valor e o botão de pago/recebido (compras no cartão mostram o ícone do cartão).
- Clique (ou Enter) numa linha abre o editor. A lista mostra cerca de 300 itens por vez, com "Mostrar mais" (um dia nunca fica partido).
- A comparação receitas × despesas saiu da Lista: a análise completa está em Relatórios.

## Editor de lançamento

- Despesa ou receita, descrição, valor ("59,90", "1.500,00", "R$ 2.000"…), categoria (com busca), forma de pagamento (conta ou cartão), conta/cartão, data e "já paga/recebida".
- **Parcelas** (até 60): o valor informado pode ser o total, dividido em centavos com a diferença na 1ª parcela, ou o valor de cada parcela. As parcelas ficam ligadas, e ao excluir uma o app pergunta se exclui as seguintes.
- **Antecipar parcelas:** ao abrir uma parcela de compra no cartão com parcelas em faturas futuras, as últimas podem ir para a fatura aberta, com o desconto do banco, ou ser pagas na hora com o saldo da conta ([ANTECIPAR.md](ANTECIPAR.md)).
- **Repetir mensalmente**: cria uma recorrência a partir da data.
- Sugestão de categoria do assistente logo abaixo da descrição, com "Usar" e "Por quê?".
- Pagamento de fatura editado mostra o aviso "não conta como despesa nova".
- Lançamento novo pelo calendário já vem com a data do dia; numa data futura, começa como pendente.

## Cartões e faturas

- Dia de fechamento e de vencimento: compras após o fechamento vão para a fatura seguinte.
- O limite usado inclui as parcelas futuras. Os pagamentos abatem primeiro a fatura mais antiga.
- "Pagar fatura" registra o pagamento debitando a conta escolhida, sem contar como despesa nova.

## Recorrências

- Geradas na abertura e na virada do dia. Meses em que o app ficou fechado são recuperados, até 24 de uma vez, e nunca antes da data de início.
- Dia 31 vira o último dia em meses mais curtos. Recorrências podem ser pausadas.

## Meu dinheiro

- **No alto:** saldo das contas, faturas em aberto (a atual e as fechadas não pagas de cada cartão) e o que fica livre depois delas.
- **Contas e cartões** com o valor à direita; o cartão mostra a fatura atual, o vencimento, o disponível e a barra do limite usado. Clique abre o editor; "Pagar fatura" logo abaixo.
- **Categorias em quadradinhos coloridos** (ícone e cor iguais aos das listas); **Gerenciar** abre adicionar, renomear e excluir.
- Em janelas bem largas: contas, metas e limites lado a lado; categorias e simulador embaixo.


Contas e cartões (com a fatura atual e "Pagar fatura"), limites mensais, metas com plano, atalho para o simulador e categorias (minimizadas; **Maximizar** mostra a lista e o campo de nova categoria). Saíram do Início e de Ajustes, que ficou em grupos: Personalização, Planejamento e automação, Segurança e dados e Aplicativo.

## Resumo (antes Relatórios)

- **Quatro indicadores** no alto: receitas e despesas (com a comparação), resultado do período e **gasto médio por dia** (despesas pagas ÷ dias do período até hoje).
- Em janelas largas: rosca e barras das categorias lado a lado; à direita, fluxo do dinheiro, simulador e **Saldo acumulado** (saldo das contas no fim de cada um dos últimos 6 meses; o último ponto é hoje).

Além do que está abaixo: **resultado do período** e **fluxo do dinheiro** (de onde veio, por categoria de receita, e para onde foi, por categoria de despesa e a sobra).

- O mesmo **‹ mês ›** e **Período e filtros** de Lançamentos (o período é compartilhado), botão **PDF** no título. Só valores realizados.
- **Resumo:** Receitas e Despesas com comparação justa (mês atual contra os mesmos dias do mês anterior; outro mês contra o anterior inteiro; período livre contra o mesmo tamanho logo antes).
- Sem nada realizado no período: "Nada realizado em outubro ainda", com o que falta receber e pagar e o link **Ver no calendário**.
- **E se…?:** simulador de decisões, sem mexer nos seus dados, com simulações salvas para rever ([SIMULADOR.md](SIMULADOR.md)).
- Despesas por categoria em **gráfico de rosca** (7 maiores + "Outras") e em barras, com o aviso de limite mensal ("Dentro do" / "Acima do").
- Evolução dos últimos 6 meses (receitas × despesas), com descrição completa para leitores de tela; texto no lugar do gráfico enquanto nenhum mês tem valores.

## Relatório em PDF

- Atalhos (este mês, mês passado, este ano, 12 meses, tudo) ou datas livres, com prévia dos totais.
- A4: resumo com variação contra o período anterior de mesmo tamanho, a receber, a pagar, média diária e nº de lançamentos.
- Rosca e tabela por categoria (%, nº, média mensal, limite e "acima"), gráfico e tabela mensal, receitas por categoria, 10 maiores despesas.
- Contas e metas, lista completa de lançamentos (opcional), "Como ler este relatório" e "Página n de N".
- Gerado com Cairo, no computador. O diálogo avisa que o PDF não é criptografado.

## Assistente (detalhes em ASSISTENTE.md)

- Sugestão de categoria em três etapas: mesma descrição, aprendizado Naive Bayes com os seus lançamentos e dicionário aberto.
- Resumo do mês, comparado com os mesmos dias do mês anterior. No Início, só as 2 frases mais úteis e a dica principal.
- 7 dicas: duplicado, aumento de preço, ritmo do limite, ritmo do mês, acima da média, pequenos gastos e gastos fixos. Cada dica pode ser dispensada e restaurada.
- Perguntas rápidas em português, com a linha "Como entendi".
- Tudo sem internet, com "Por quê?". Cada função pode ser desligada.

## Ajustes

A partir de 720 px: lista das seções à esquerda (grupo, ícone colorido, título e resumo) e a seção escolhida aberta à direita. Em janelas estreitas, cartões que abrem e fecham com + / −.

| Cartão | O que tem |
|---|---|
| Aparência | Temas Sistema, Claro, OLED Cinza e os pastel Lavanda, Sálvia, Pêssego e Céu e manteiga (cada um em versão clara e OLED), com miniatura de cada um (as mesmas cores do Android 1.6). "Sistema" acompanha o modo claro/escuro da área de trabalho. O Material You saiu: backup com ele abre no Claro. **Densidade** Confortável, Padrão ou Compacta (só neste computador). |
| Privacidade e segurança | PIN de 4 a 8 números, ocultar valores e bloqueio automático (Imediatamente, 1, 5, 15 ou 30 min sem usar, ou Só ao abrir o app), guardado só neste computador. Informa onde estão os dados e onde está a chave. |
| Avisos de vencimento | Avisos diários a partir das 9h, opção de avisar ao entrar na sessão e "Avisar agora". |
| Assistente | 3 interruptores, restaurar dicas dispensadas e "Ver o que o assistente aprendeu". |
| Contas e cartões | Lista com saldos e limites, editar, ＋ Conta, ＋ Cartão. |
| Recorrências | Lista com tipo, valor, dia, categoria, conta/cartão e "pausada". |
| Limites mensais | Por categoria de despesa (pendentes do mês também contam). |
| Categorias | Adicionar, renomear (leva junto lançamentos, recorrências e limites) e excluir, com as proteções de uso. |
| Dados | Exportar CSV, backup JSON, relatório em PDF, restaurar (com revisão antes de substituir) e apagar tudo. |
| Sobre | Texto do projeto, autoria, licença GPL v3 e licença dos ícones (textos completos dentro do app), e o diálogo "Sobre" com as bibliotecas. |

## Segurança e privacidade

| Recurso | Implementação |
|---|---|
| Criptografia dos dados | XChaCha20-Poly1305 (libsodium), chave aleatória de 256 bits. O cabeçalho do arquivo também é autenticado. |
| Onde fica a chave | No chaveiro do sistema (Secret Service: GNOME Keyring, KWallet), via libsecret, com uma chave por pasta de dados. Sem chaveiro, ela vai para um arquivo 0600, e Ajustes avisa. |
| Gravação segura | Arquivo temporário + fsync + rename, com a versão anterior guardada. |
| Nunca sobrescreve o que não abriu | Se a chave não abre os dados, o app mostra a tela "Não foi possível abrir seus dados" e não grava nada. O usuário pode guardar o arquivo à parte (nada é apagado) e começar do zero. |
| PIN | Hash Argon2id (crypto_pwhash_str), verificado em segundo plano. Depois de 5 erros seguidos, cada tentativa espera 30 s, 1 min, 2 min… (dobrando, até 1 hora). A contagem fica gravada neste computador e a tentativa é contada antes da conferência: fechar o app ou reiniciar não zera a espera. "Remover PIN" segue o mesmo limite. O PIN nunca vai para o backup. |
| Bloqueio | Ao abrir, com Ctrl+L e pelo bloqueio automático: "Imediatamente" (padrão) bloqueia ao sair da janela; N minutos, depois de N minutos fora dela; "Só ao abrir o app" nunca bloqueia sozinho. O seletor de arquivos aberto pelo próprio Finan+ tem 5 minutos de tolerância. A opção fica só neste computador: restaurar um backup não muda a segurança. Bloquear fecha diálogos e seletores de arquivo abertos. |
| Ocultar valores | "R$ ••••" na tela, nos gráficos e nos avisos. Também oculta as porcentagens (uso das receitas, limites e variação entre períodos) e o valor de cada dia do calendário. |
| Backup e CSV | Gravados com permissão só do usuário. O CSV tem proteção contra fórmulas (=, +, -, @). |
| Leitura de backups | Validação completa: tamanho máximo 30 MB, UTF-8, profundidade de JSON, tipos, datas, ids e referências. Itens inválidos são descartados e contados. |

## Diferenças em relação ao Android (e por quê)

| Android | Linux |
|---|---|
| Widget na tela inicial | Não existe widget no GNOME. O mesmo conteúdo fica no rodapé da barra lateral e no cartão "Vencimentos" do Início. |
| Desbloqueio por digital | Não incluído. O PIN funciona em qualquer computador. |
| Trocar de aba ou de mês deslizando o dedo | Barra lateral, atalhos Ctrl+1…5, setas ‹ › e Page Up/Page Down. |
| Acesso pela rede (o celular serve o Finan+ web para outro aparelho) | Não se aplica: no computador os dados já ficam no próprio computador. |
| Tocar e segurar um dia do calendário | Clicar de novo no dia, dois cliques, botão direito ou segurar o botão do mouse. |
| Bloquear capturas de tela | Impossível por aplicativo no Linux/Wayland. Ajustes recomenda "Ocultar valores" ao compartilhar a tela. |
| Notificações com WorkManager às 9h | Com o app aberto: uma vez por dia a partir das 9h. Fechado: opcional, ao entrar na sessão (`finan-plus --avisos`). |
| Chave no Android Keystore | Chave no chaveiro do sistema (libsecret). |

## Compatibilidade

- Backup JSON idêntico ao do Finan+ web e do app Android (versão 5, valores em reais). Dá para levar os dados de um para o outro nos dois sentidos.
- Requer GTK 4.12+ e libadwaita 1.5+: Ubuntu 24.04 ou mais novo, Debian 13, Fedora 40+, Linux Mint 22.
