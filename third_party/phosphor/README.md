# Phosphor Icons (ícones do app)

- **O que é:** 79 ícones do conjunto *Phosphor Icons* v2.1.1, peso Regular (e Fill nas abas selecionadas: Início, Lançamentos, Resumo e Ajustes), em `data/icons/symbolic/fin-*-symbolic.svg`. São os mesmos ícones do app Android e do Finan+ web. Eles vão embutidos no programa (GResource) e o GTK os pinta com a cor do tema.
- **Origem:** https://github.com/phosphor-icons/core (pasta `assets/regular/` e `assets/fill/`).
- **Licença:** MIT. O texto está em `LICENSE`, nesta pasta, e dentro do app em *Ajustes › Sobre*. A MIT é compatível com a GPL-3.0 do Finan+.
- **O que foi alterado:** só o nome dos arquivos (prefixo `fin-` e sufixo `-symbolic`, mantendo os nomes que o código já usava, como `fin-home-symbolic` para a casa) e a tag `<svg>` (tamanho de 16 px, sem o `fill` fixo, para o GTK aplicar a cor do tema). Os traçados são os originais. Cada arquivo traz um comentário com o nome do ícone Phosphor de origem.
