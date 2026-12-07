# boasorteOS

Um firmware customizado rápido, leve, moderno e otimizado em português para consoles portáteis baseados nos SoCs **Allwinner A23/A33** (família **GA36-MB**), fork aprimorado do [goodluckOS](https://github.com/CodeZombie/goodluckOS).

> [!IMPORTANT]
> **O boasorteOS é um software experimental.**
>
> Acesse o site oficial: **[https://gabs-1198.github.io/boasorteOS/](https://gabs-1198.github.io/boasorteOS/)**  
> Use o **[Adaptador de Imagem / Firmware Builder](https://gabs-1198.github.io/boasorteOS/download.html)** (100% local no navegador) para adaptar uma imagem `goodluckOS-*.img` existente (preservando sua partição `HOME` com ROMs e saves) ou construir uma imagem nova a partir do dump original do cartão SD.

---

## Melhorias deste Fork (`boasorteOS`)

Além de toda a base do **goodluckOS** (Mainline Linux 7.2.9, Lima GPU, ZRAM, Puppy, MTP/SSH via USB), este fork inclui:

- **Launcher Puppy mais rápido e Hub Handheld 640x480 ([puppy.cpp](rootfs/package/puppy/puppy.cpp))**:
  - Interface leve em 2 níveis (grade de consoles + lista com boxart) e seletor de cor do tema.
  - `TextCache` (cache LRU de texturas de texto) evitando re-renderização de fontes a cada quadro.
  - Salto rápido de 5 em 5 itens com **L / R** (`LB`/`RB` ou `PageUp`/`PageDown`).
  - Contador de posição no cabeçalho (`Categoria (atual/total)`) e indicador de bateria com estado de carregamento (`85% +`).
  - Iteração segura de diretórios em `~/.local/share/applications`.
- **Emuladores Standalone Nintendo & Sega ([apps.puppy](rootfs/board/my-device/rootfs-overlay/usr/share/puppy/apps.puppy))**:
  - **mGBA** (GB/GBC/GBA), **Mednafen** (NES/SNES) e **PicoDrive** (Mega Drive, Master System, Game Gear e Sega CD) integrados diretamente no launcher para menor latência e melhor desempenho.
- **Menor latência no Gamepad ([ga36mb-gamepad.c](kernel/drivers/ga36mb-gamepad.c))**:
  - Intervalo de polling dos botões GPIO reduzido de `16 ms` (~62,5 Hz) para **`8 ms` (~125 Hz)**.
- **System Settings completo ([system-settings.cpp](rootfs/package/system-settings/system-settings.cpp))**:
  - Correção da leitura real de brilho (`/sys/class/backlight/backlight/brightness`).
  - Alternância direta entre **Alto-falante (Speaker)** e **Fones (Headphones)** na interface.
  - Seção **System Info** ao vivo (temperatura da CPU, uso de RAM e espaço livre em `HOME` e `TF-2`).
  - Tema escuro unificado com destaque dourado.
- **Correção no Resize Home ([resize-home.cpp](rootfs/package/resize-home/resize-home.cpp))**:
  - Fechamento correto do descritor de arquivo (`close(fd)`) em `write_request_flag()`.
- **Serial USB dinâmico ([S30usb-gadget](rootfs/board/my-device/rootfs-overlay/etc/init.d/S30usb-gadget))**:
  - Número de série USB derivado do CID do cartão SD (`/sys/block/mmcblk0/device/cid`).
- **Adaptador Web `goodluckOS` → `boasorteOS` ([Página Online](https://gabs-1198.github.io/boasorteOS/download.html) · [docs/download.html](docs/download.html))**:
  - Ferramenta 100% offline no navegador para migrar uma imagem `goodluckOS` existente para `boasorteOS`, com opção de preservar a partição `HOME` (jogos, capas e saves).
- **Atualização Fácil no Boot ([S01system-update](rootfs/board/my-device/rootfs-overlay/etc/init.d/S01system-update))**:
  - Não precisa formatar o SD para atualizar! Basta jogar uma nova imagem `boasorteOS*.img` (ou `android_boot.img` / `rootfs.tar`) na pasta `HOME/update/` e reiniciar o console — ele aplica o novo sistema preservando jogos, saves e configurações, e reinicia sozinho.
- **Documentação Visual ([ARCHITECTURE.md](ARCHITECTURE.md))**:
  - Diagramas Mermaid detalhando hardware, particionamento, supervisor `appctl` (cgroups v2) e modo sleep.

---

## Recursos Principais

| Recurso | Firmware Original | boasorteOS |
| :--- | :--- | :--- |
| Versão do Linux | Linux-Sunxi 3.4 | Mainline Linux 7.2.9 |
| Otimização | Fork lento do EmuELEC | Compilado do zero (`armhf neon-vfpv4`) |
| Tempo de Boot | ~50 segundos | ~10 segundos |
| Cartão microSD mínimo | 16 GB | 512 MB / 1 GB |
| Slot TF-2 (2º SD) | Não | Sim (FAT32 / exFAT em `/media/external`) |
| USB TTY & Rede (SSH) | Não | Sim (`ttyGS0` e `192.168.36.1` via CDC NCM) |
| USB MTP | Não | Sim (`GA36MB -> HOME` e `External card`) |
| Swap | No cartão SD (desgasta o SD) | ZRAM `zstd` na RAM (256 MB) |
| Driver de GPU | Sunxi antigo | Mesa **Lima** |
| Launcher | EmulationStation (lento) | **Puppy** (instantâneo, fecha ao abrir jogos) |
| Polling do Gamepad | — | **8 ms** (~125 Hz) |

---

## Atalhos Globais (Hotkeys)

| Botões | Ação |
| :--- | :--- |
| **FN + VOL+ / VOL-** | Ajustar brilho da tela |
| **FN + BAIXO** | Alternar saída de áudio (Alto-falante / Fones) |
| **FN + CIMA** | Exibir/ocultar HUD de CPU/FPS (Mesa Gallium) |
| **START + SELECT** | Fechar o aplicativo atual normalmente (`SIGTERM`) |
| **FN + START + SELECT** | Forçar encerramento (`SIGKILL`) do aplicativo atual |
| **POWER (toque curto)** | Modo Sleep (desliga tela, congela cgroup e trava gamepad) |

---

## Como Adicionar Jogos (Slot 1 ou Slot 2 TF-2)

- **Via USB (MTP):** conecte o console ao PC e acesse `GA36MB -> HOME` (ou `External card` para o slot 2).
- **Diretamente no cartão SD:**
  - **Slot 1:** coloque os jogos na partição `HOME`, dentro de `roms/<sistema>/`.
  - **Slot 2 (TF-2):** formate em **FAT32** ou **exFAT** e coloque os jogos em `roms/<sistema>/` na raiz do cartão (ex.: `roms/snes/`, `roms/psx/`, `roms/gba/`). Para capas, coloque imagens `.png` em `roms/<sistema>/icons/` com o mesmo nome do arquivo da ROM.
  - Antes de remover o cartão TF-2 com o console ligado, execute **System → Eject TF-2** no Puppy.

Para instruções detalhadas de uso, backup de saves e adição de cores, consulte o [Guia do Usuário](USER_GUIDE.md) e o [Guia de Build](BUILD.md).

---

## USB TTY e Rede USB (SSH)

- **Console Serial (TTY):** conecte a porta OTG no PC e abra a porta serial a `115200` baud (usuário `root`, senha `root`).
- **Rede USB (SSH / SCP):** ative **Network** em **System Settings** (ou rode `usb-mode.sh network`). O console assume o IP `192.168.36.1` (acesse com `ssh root@192.168.36.1`, senha `root`). Para voltar ao MTP, selecione **Files (MTP)** ou rode `usb-mode.sh mtp`.

---

## Licença e Créditos

Projeto licenciado sob **GNU General Public License v2.0** ([LICENSE](LICENSE)).  
Baseado no trabalho original de [CodeZombie/goodluckOS](https://github.com/CodeZombie/goodluckOS).

> **AVISO:** Este software tem potencial para danificar seu hardware. Você é o único responsável por qualquer dano decorrente do uso.
