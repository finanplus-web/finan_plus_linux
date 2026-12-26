<p>
  <img src="docs/readme/capa.png" width="100%" alt="Finan+: seu dinheiro, sem complicação. Finanças pessoais no Linux, de graça e sem internet.">
</p>

**Baixar:** [.deb e AppImage](../../releases/latest)<br>
**Também tem para:** [Android](https://github.com/finanplus-web/finan_plus_android) · [Web](https://finanplus-web.github.io/finan_plus/)

O Finan+ mostra quanto você tem, quanto falta pagar e quanto deve sobrar no fim do mês. Esta é a versão nativa para Linux, com janela pensada para computador e notebook.

Fiz para cuidar do meu próprio dinheiro e deixei aberto porque pode servir para o seu também. Não pede cadastro, não tem anúncio e funciona sem internet.

<p>
  <img src="docs/readme/saldo.png" width="50%" alt="Saiba quanto vai sobrar. O que você tem hoje e o previsto até o fim do mês."><img src="docs/readme/pendentes.png" width="50%" alt="O que falta pagar. As contas em aberto ficam à vista, com um botão para pagar.">
</p>

<p>
  <img src="docs/readme/temas.png" width="50%" alt="Com a sua cara. Temas claros, em tons pastel e pretos de verdade para tela OLED."><img src="docs/readme/instalar.png" width="50%" alt="Instale ou só abra. Tem .deb para instalar e AppImage que roda direto.">
</p>

## O que mais ele faz

- Cuida das contas, dos cartões, das faturas e das parcelas.
- Mostra o mês num calendário, com o saldo de cada dia.
- Lê boleto, fatura em PDF e Pix copia e cola, e já preenche o valor e o vencimento.
- Divide despesas com outras pessoas e mostra quem já pagou.
- Deixa testar um "e se?" antes de decidir.
- Tem um assistente que roda no próprio computador.
- Gera relatório em PDF e faz backup automático na pasta que você escolher.
- Funciona bem só com o teclado. `Ctrl+?` mostra os atalhos.

A [lista completa](docs/recursos/FUNCIONALIDADES.md) explica cada tela. O que mudou em cada versão está no [CHANGELOG](CHANGELOG.md).

## Instalar

Baixe o `.deb` na [página de versões](../../releases/latest) e rode na pasta onde ele ficou:

```sh
sudo apt install ./finan-plus_*_amd64.deb
```

Funciona no Ubuntu 24.04 ou mais novo, Linux Mint 22, Debian 13 e Pop!_OS 24.04.

Usa Fedora, Arch, Manjaro ou openSUSE Tumbleweed? Baixe o AppImage, marque como executável e abra. Ele foi uma contribuição do [@satodu](https://github.com/satodu). Os requisitos estão no [guia de instalação](docs/INSTALAR.md).

## Seus dados ficam com você

O que você anota é guardado criptografado no seu computador, e dá para trancar o app com PIN. O Finan+ não tem servidor nem conta.

O backup em *Ajustes › Dados* usa o mesmo formato no Linux, no Android e na web, então dá para levar tudo de um para o outro. [Veja onde cada coisa fica guardada](docs/INSTALAR.md#onde-ficam-os-seus-dados).

## Participe

Achou um defeito ou teve uma ideia? [Abra uma issue](../../issues). Não precisa saber programar.

Para compilar ou mexer no código, comece pelo [guia de desenvolvimento](docs/DESENVOLVER.md).

## Feito com IA

Uso IA para escrever o código do Finan+. Eu decido o que ele faz, testo e escolho o que entra. O código está aberto para quem quiser conferir.

## Licença

Copyright (C) 2026 Juscelino Be. O Finan+ é software livre, sob a [GPL-3.0 ou posterior](LICENSE), sem garantia. Os créditos dos ícones e das bibliotecas estão no [guia de desenvolvimento](docs/DESENVOLVER.md#licença-e-créditos).

<p>
  <a href="https://github.com/bezkyn"><img src="docs/readme/bezkyn.svg" width="22" align="top" alt=""></a> Feito por <a href="https://github.com/bezkyn"><b>bezkyn</b></a>
</p>
