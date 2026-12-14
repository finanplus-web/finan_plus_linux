# Finan+ para Linux

Controle financeiro pessoal **simples, privado e offline**, agora nativo para Linux: C, GTK 4 e libadwaita, com janela pensada para computador e notebook. Tem tudo o que o app Android faz: receitas, despesas, contas, cartões e faturas, parcelas, recorrências, limites, metas, calendário de lançamentos, relatórios, simulador "E se…?", relatório em PDF, assistente no computador, PIN e backup compatível.

![Início](docs/inicio.png)

| Lançamentos | Calendário |
|---|---|
| ![Lançamentos](docs/lancamentos.png) | ![Calendário](docs/calendario.png) |
| **Resumo e simulador** | **Janela estreita** |
| ![Resumo (antes Relatórios)](docs/relatorios.png) | ![Estreita](docs/janela-estreita.png) |
| **Ajustes** | **Ajustes no tema Lavanda OLED** |
| ![Ajustes](docs/ajustes.png) | ![Ajustes no tema Lavanda OLED](docs/ajustes-escuro.png) |

As imagens são geradas pelo workflow de capturas a cada pull request, com dados de demonstração.

- Lista completa do que o app faz: [FUNCIONALIDADES.md](FUNCIONALIDADES.md)
- Como o assistente decide cada coisa: [ASSISTENTE.md](ASSISTENTE.md)
- Calendário de lançamentos: [CALENDARIO.md](CALENDARIO.md) · Simulador "E se…?": [SIMULADOR.md](SIMULADOR.md) · Recorrências previstas: [RECORRENCIAS.md](RECORRENCIAS.md) · Ler fatura ou boleto: [FATURAS.md](FATURAS.md)
- O que foi feito nesta versão: [CHANGELOG.md](CHANGELOG.md)

**Baixar:** [última versão (.deb e AppImage)](https://github.com/finanplus-web/finan_plus_linux/releases/latest) · **Finan+ web (PWA):** [usar no navegador](https://finanplus-web.github.io/finan_plus/) ([código-fonte](https://github.com/finanplus-web/finan_plus))

## Instalar (.deb)

Baixe o `.deb` da [página de versões](https://github.com/finanplus-web/finan_plus_linux/releases/latest) e instale:

```sh
sudo apt install ./finan-plus_1.2.0_amd64.deb
```

Depois é só abrir **Finan+** no menu de aplicativos, ou rodar `finan-plus`.

Precisa de GTK 4.12+ e libadwaita 1.5+: Ubuntu 24.04 ou mais novo, Linux Mint 22, Debian 13 (trixie), Pop!_OS 24.04. O `apt` instala as dependências sozinho. Debian 12 e Ubuntu 22.04 têm libadwaita antiga demais.

Para remover: `sudo apt remove finan-plus`. Os seus dados continuam em `~/.local/share/finan-plus/` até você apagá-los (Ajustes › Dados › Apagar tudo).

## AppImage (portátil / outras distribuições)

Para rodar sem instalar ou em distribuições sem `.deb` (Fedora, Arch Linux, Manjaro, openSUSE Tumbleweed...). Contribuição de [@satodu](https://github.com/satodu).

**Requisitos:** o AppImage leva junto as bibliotecas do núcleo (libsodium, libsecret, json-glib), mas usa o **GTK 4.12+**, o **libadwaita 1.5+** e a biblioteca de PDF **poppler-glib** do sistema (pacote `libpoppler-glib8t64` ou `libpoppler-glib8`, que já vem nos desktops comuns), então precisa de uma distribuição atual (ex.: Fedora 40+, Arch, Tumbleweed). Algumas distribuições também pedem o pacote `libfuse2` (ou `fuse2`) para abrir AppImages; sem ele, dá para rodar com `--appimage-extract-and-run`.

1. Baixe o `.AppImage` da [página de versões](https://github.com/finanplus-web/finan_plus_linux/releases/latest).
2. Torne o arquivo executável e abra:

```sh
chmod +x finan-plus_<versão>_x86_64.AppImage
./finan-plus_<versão>_x86_64.AppImage
```

## Seus dados

| O quê | Onde |
|---|---|
| Dados (criptografados) | `~/.local/share/finan-plus/dados.fin`, com a versão anterior em `dados.fin.anterior` |
| Chave | Chaveiro do sistema (GNOME Keyring / KWallet), item "Finan+ — chave dos dados". Sem chaveiro: arquivo `chave` (0600) na mesma pasta |
| Configurações deste computador | `~/.config/finan-plus/aparelho.ini`: hash do PIN, avisos, assistente, janela. Não vão para o backup |
| Aviso ao entrar na sessão (opcional) | `~/.config/autostart/com.finanplus.FinanPlus-avisos.desktop` |

O backup JSON (Ajustes › Dados) é o mesmo formato do Finan+ web e do app Android: dá para levar os dados entre os três.

## Publicar uma versão no GitHub

O arquivo `.github/workflows/release.yml` compila, roda os testes e gera o `.deb` e o `.AppImage` a cada envio. Quando chega na `main` uma versão do `meson.build` que ainda não tem Release, ele cria sozinho a tag `vX.Y.Z` e a Release com os pacotes e as notas do `CHANGELOG.md`:

```sh
# depois de atualizar a versão no meson.build, src/ui/app.h, CHANGELOG.md e metainfo
git commit -am "Finan+ para Linux 1.2.0"
git push
```

Enviar a tag manualmente (`git tag v1.2.0 && git push --tags`) também funciona; nesse caso a tag precisa bater com a versão do `meson.build`.

## Compilar a partir do código

```sh
sudo apt install build-essential meson ninja-build pkg-config \
     libgtk-4-dev libadwaita-1-dev libjson-glib-dev libsodium-dev libsecret-1-dev libpoppler-glib-dev
meson setup build
ninja -C build
meson test -C build          # 88 testes (núcleo, período, calendário e simulador iguais aos do app Android, armazenamento/PIN e PDF)
./build/finan-plus
```

Gerar o `.deb`: `packaging/build-deb.sh`, que cria `finan-plus_1.2.0_amd64.deb`.

Gerar o `.AppImage`: `packaging/build-appimage.sh`, que cria `finan-plus_<versão>_x86_64.AppImage`.

Compilar com verificação de memória: `meson setup build-asan -Db_sanitize=address,undefined`.

Variáveis úteis para testar sem tocar nos seus dados: `FINAN_PLUS_DATA_DIR`, `FINAN_PLUS_CONFIG_DIR`, `FINAN_PLUS_NO_KEYRING=1` (ver `man finan-plus`).

## Organização do código

```
src/core/      núcleo sem interface (testado): modelo, dinheiro, finanças, operações,
               backup JSON, assistente, relatório, armazenamento criptografado, PIN
src/ui/        interface GTK 4 / libadwaita: janela, telas, editores, PDF, avisos
src/main.c     ponto de entrada (finan-plus, finan-plus --avisos)
data/          dicionário do assistente, ícones, .desktop, metainfo, manual
tests/         testes (GLib): núcleo, período/calendário/simulador, armazenamento/PIN, PDF
tools/         ferramentas de desenvolvimento (dados de demonstração, capturas de tela)
packaging/     scripts de empacotamento (.deb e .AppImage)
```

Bibliotecas usadas (todas livres e já presentes em qualquer desktop GNOME):

| Biblioteca | Uso |
|---|---|
| GTK 4 | Interface |
| libadwaita | Visual GNOME, layout adaptável |
| json-glib | Leitura de backups |
| libsodium | Criptografia e hash do PIN |
| libsecret | Chaveiro do sistema |
| Cairo e Pango | PDF e gráficos |
| Poppler (poppler-glib) | Ler o texto de faturas em PDF ([FATURAS.md](FATURAS.md)) |

## Licença

Finan+ — Copyright (C) 2026 Juscelino Be.

Software livre sob a **GNU GPL v3 ou posterior** (`GPL-3.0-or-later`). O texto completo está em `LICENSE` e dentro do app, em *Ajustes › Sobre*. Todos os arquivos de código trazem o aviso de copyright e `SPDX-License-Identifier: GPL-3.0-or-later`.

Ícone do app (F+): desenho próprio do Finan+, GPL-3.0-or-later, com as fontes em vetor em [`docs/icone/`](docs/icone/). Ícones da interface: Phosphor Icons, os mesmos do app Android e do web, Licença MIT (compatível com a GPL v3). Detalhes em `third_party/phosphor/`.

Finan+ é um projeto independente idealizado e desenvolvido por Juscelino Be, com auxílio de inteligência artificial na implementação, revisão e evolução do código.
