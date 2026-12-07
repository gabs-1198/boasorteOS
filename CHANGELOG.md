# Histórico de Alterações (Changelog)

## [NÃO LANÇADO / UNRELEASED]
### Adicionado
- Emuladores standalone **mGBA** (GB/GBC/GBA), **Mednafen** (NES/SNES) e **PicoDrive** (Mega Drive/SMS/GG/Sega CD) integrados ao launcher
- Nova UI leve 640x480 / Hub Handheld no Puppy com lista de boxart, otimizações de CPU em idle e seletor de cor do tema
- Cache do Buildroot (`dl` + `ccache`) no workflow de CI
- Rede USB: SSH, SCP e SFTP via cabo USB, ativado com `usb-mode.sh network`
- Tradução completa das documentações, Guia do Usuário no sistema, Créditos e seletor PT/EN na página web do `boasorteOS`
### Corrigido
- USB OTG no Allwinner A33 (pull-up de ID e alimentação VBUS)
- Desligamento e reinicialização não travam mais com o cabo USB conectado

## [0.1.0] - 2026-10-10
### Adicionado
- USB MTP
- Suporte a TF-2 (2º cartão microSD)
- Suporte ao SoC A23
- Suporte ao Painel 2 (Panel 2)
- Appd/Appctl para gerenciamento muito melhor de aplicativos
- Evsieve para interagir com aplicativos TUI/teclado usando o gamepad
- Diversos aplicativos de terminal acessíveis pelo Puppy
- Repetição de teclas/botões (repeat-keys) no Puppy
- Aplicativo de Créditos

### Alterado
- Comportamento de abertura de aplicativos do Puppy acoplado ao `appctl` em vez do sistema operacional diretamente
- Corrigido o comportamento de alguns botões no RetroArch

## [0.0.1] - 2026-09-26
- Lançamento inicial
