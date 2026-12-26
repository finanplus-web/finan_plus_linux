# Instalar o Finan+ no Linux

## Instalar (.deb)

Baixe o `.deb` da [página de versões](https://github.com/finanplus-web/finan_plus_linux/releases/latest) e instale:

```sh
sudo apt install ./finan-plus_*_amd64.deb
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

## Onde ficam os seus dados

| O quê | Onde |
|---|---|
| Dados (criptografados) | `~/.local/share/finan-plus/dados.fin`, com a versão anterior em `dados.fin.anterior` |
| Chave | Chaveiro do sistema (GNOME Keyring / KWallet), item "Finan+ — chave dos dados". Sem chaveiro: arquivo `chave` (0600) na mesma pasta |
| Configurações deste computador | `~/.config/finan-plus/aparelho.ini`: hash do PIN, avisos, assistente, janela. Não vão para o backup |
| Aviso ao entrar na sessão (opcional) | `~/.config/autostart/com.finanplus.FinanPlus-avisos.desktop` |

O backup JSON (Ajustes › Dados) é o mesmo formato do Finan+ web e do app Android: dá para levar os dados entre os três.
