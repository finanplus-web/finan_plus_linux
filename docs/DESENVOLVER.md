# Desenvolver o Finan+ para Linux

O app é nativo: C, GTK 4 e libadwaita.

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
| Poppler (poppler-glib) | Ler o texto de faturas em PDF ([FATURAS.md](recursos/FATURAS.md)) |

## Publicar uma versão no GitHub

O arquivo `.github/workflows/release.yml` compila, roda os testes e gera o `.deb` e o `.AppImage` a cada envio. Quando chega na `main` uma versão do `meson.build` que ainda não tem Release, ele cria sozinho a tag `vX.Y.Z` e a Release com os pacotes e as notas do `CHANGELOG.md`:

```sh
# depois de atualizar a versão no meson.build, src/ui/app.h, CHANGELOG.md e metainfo
git commit -am "Finan+ para Linux 1.2.0"
git push
```

Enviar a tag manualmente (`git tag v1.2.0 && git push --tags`) também funciona; nesse caso a tag precisa bater com a versão do `meson.build`.

## Capturas de tela

As imagens soltas em `docs/` são geradas pelo workflow de capturas a cada pull request, com dados de demonstração. As de `docs/readme/` são feitas à parte, para o README.

## Licença e créditos

Finan+ — Copyright (C) 2026 Juscelino Be.

Software livre sob a **GNU GPL v3 ou posterior** (`GPL-3.0-or-later`). O texto completo está em `LICENSE` e dentro do app, em *Ajustes › Sobre*. Todos os arquivos de código trazem o aviso de copyright e `SPDX-License-Identifier: GPL-3.0-or-later`.

Ícone do app (F+): desenho próprio do Finan+, GPL-3.0-or-later, com as fontes em vetor em [`docs/icone/`](icone/). Ícones da interface: Phosphor Icons, os mesmos do app Android e do web, Licença MIT (compatível com a GPL v3). Detalhes em `third_party/phosphor/`.
