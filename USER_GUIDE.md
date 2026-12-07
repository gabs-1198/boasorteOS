# Guia do Usuário — boasorteOS

## Índice

1. [Como o boasorteOS funciona no microSD](#como-o-boasorteos-funciona-no-microsd)
2. [Instalação ou migração do goodluckOS](#instalação-ou-migração-do-goodluckos)
3. [Expandir a partição HOME](#expandir-a-partição-home)
4. [Adicionar jogos e cores do RetroArch](#adicionar-jogos-e-cores-do-retroarch)
5. [Localizar e fazer backup dos saves](#localizar-e-fazer-backup-dos-saves)
6. [Controles e atualizações](#controles-e-atualizações)

---

## Como o boasorteOS funciona no microSD

Ao ligar o console, ele inicia pelo microSD no slot **TF1**. O [Adaptador de Imagem](docs/download.html) combina o bootloader/`script.bin` do seu cartão original (ou da sua imagem `goodluckOS` atual) com o kernel e as duas partições do **boasorteOS**:

| Partição | Conteúdo |
| :--- | :--- |
| `linux` (`ext4`) | Arquivos do sistema boasorteOS, Puppy, System Settings e RetroArch |
| `HOME` (`FAT32`) | Seus jogos (`roms/`), saves, configurações e cores extras |

---

## Instalação ou migração do goodluckOS

### 1. Prepare a imagem de origem
- **Se você já usa `goodluckOS`:** basta usar o arquivo `goodluckOS-*.img` que você já possui (ou fazer o dump do seu cartão atual).
- **Se você está no firmware original:** faça um dump dos primeiros 128 MiB do cartão microSD original:
  - **Linux:** `sudo dd if=/dev/sdX of=stock_sdcard.img bs=1M count=128 status=progress`
  - **Windows:** use o **HDD Raw Copy Tool** para salvar a imagem `.img` do cartão original.

### 2. Monte a imagem no navegador
1. Abra [docs/download.html](docs/download.html).
2. No **Passo 1**, carregue sua imagem `goodluckOS-*.img` (ou `stock_sdcard.img`). Se for uma imagem `goodluckOS` completa (`> 512 MiB`), deixe marcada a opção **Preservar partição HOME** caso queira manter seus jogos e saves.
3. No **Passo 2**, carregue a imagem base do **boasorteOS** para o seu SoC (`A23` ou `A33`) e painel (`panel1` ou `panel2`).
4. No **Passo 3**, clique para baixar o arquivo `boasorteOS-*.img` gerado.

### 3. Grave no cartão microSD
- **Linux:** `sudo dd if=boasorteOS-final.img of=/dev/sdX bs=4M conv=fsync status=progress`
- **Windows:** use **balenaEtcher**, **Rufus** ou **HDD Raw Copy Tool** selecionando o arquivo `boasorteOS-*.img` e o cartão microSD de destino.

---

## Expandir a partição HOME

Em instalações limpas, a partição `HOME` começa pequena. Para usar todo o espaço do cartão:
1. No menu **Puppy**, abra a aba **System** e execute **Resize Home**.
2. Siga as instruções na tela e mantenha o console ligado durante o reinício automático.

---

## Adicionar jogos e cores do RetroArch

### Jogos
- Copie as ROMs para `HOME/roms/<sistema>/` (no slot 1) ou para `roms/<sistema>/` na raiz de um cartão **FAT32/exFAT** no slot **TF-2** (`/media/external/roms/<sistema>/`).
- Pastas padrão configuradas em [apps.puppy](rootfs/board/my-device/rootfs-overlay/usr/share/puppy/apps.puppy): `psx`, `psp`, `snes`, `nes`, `gba`, `gbc`, `gb`, `genesis`, `sms`, `gg`, `segacd`, `dos`.
- Capas opcionais em `.png`/`.jpg` vão em `roms/<sistema>/icons/` com o mesmo nome da ROM.

### Cores do RetroArch
1. Baixe um core compatível **Linux ARM hard-float (`armhf`)** em [buildbot.libretro.com](https://buildbot.libretro.com/nightly/linux/armhf/latest/).
2. Crie a pasta `cores` na raiz da partição `HOME` e copie o arquivo `*_libretro.so`.
3. Edite `apps.puppy` na raiz da partição `HOME` adicionando um bloco `[ARCHIVE]` apontando `COMMAND` para `/home/player/cores/seu_core_libretro.so %s`.

---

## Localizar e fazer backup dos saves

Os saves do RetroArch ficam na partição `HOME` do cartão principal (mesmo para jogos iniciados pelo TF-2):

| Tipo | Pasta na partição HOME |
| :--- | :--- |
| Saves nativos (cartucho / memory card) | `.config/retroarch/saves/` |
| Save states | `.config/retroarch/states/` |

> **Nota (emuladores standalone):** Os consoles Nintendo/Sega que rodam via **mGBA**, **Mednafen** ou **PicoDrive** armazenam seus saves e save states separadamente em `/home/player` (junto às ROMs ou em pastas próprias como `.mednafen/`), e não em `.config/retroarch/`.

---

## Controles e atualizações

Consulte a tabela de [Atalhos Globais](README.md#atalhos-globais-hotkeys) no `README.md`.

### Atualização fácil sem formatar o SD
Quando já estiver usando o **boasorteOS**, você não precisa regravar o cartão inteiro para atualizar:
1. Conecte o console via USB (MTP) ou abra a partição `HOME` no PC.
2. Copie o arquivo de atualização para dentro da pasta **`HOME/update/`** (pode ser qualquer `boasorteOS*.img`, `android_boot.img` ou `rootfs.tar`/`.tar.gz`).
3. **Reinicie o console** (`System → Reboot` no Puppy).
4. Na inicialização, o script `S01system-update` valida o arquivo, atualiza o kernel e/ou o sistema mantendo seus jogos, saves e configurações intactos, apaga o arquivo de atualização e reinicia automaticamente. O log fica salvo em `HOME/update/last_update.log`.
