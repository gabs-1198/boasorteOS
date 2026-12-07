# Arquitetura do boasorteOS (Fork do goodluckOS)

Este documento apresenta uma visão visual da arquitetura de hardware, boot, kernel, serviços e aplicativos do **boasorteOS** para consoles Allwinner A23/A33 (família GA36-MB).

---

## 1. Visão Geral do Sistema

```mermaid
flowchart TB
    subgraph HW["Hardware (GA36-MB A23/A33)"]
        SOC["Allwinner A23 / A33<br/>ARMv7 neon-vfpv4 + Mali-400 (Lima)"]
        DISP["Display MIPI-DSI 640x480<br/>(jd9366-ga36mbv1-2)"]
        GP["Gamepad Híbrido<br/>GPIOs (8ms poll) + UART 9600 (Analógicos)"]
        PMIC["PMIC AXP221 / AXP223<br/>Bateria + LED + Power"]
        OTG["USB OTG (MUSB)<br/>5 endpoints IN"]
    end

    subgraph KERNEL["Mainline Linux 7.2.9"]
        DRM["DRM/KMS + Mesa Lima"]
        INPUT["evdev: GA36-MB Gamepad"]
        CGROUP["cgroups v2 (/sys/fs/cgroup/appd)"]
        USBG["ConfigFS USB Gadget"]
        ZRAM["ZRAM Swap (256MB zstd)"]
    end

    subgraph USERSPACE["Userspace (Buildroot + BusyBox)"]
        APPD["appctl (Supervisor FIFO + cgroups)"]
        PUPPY["Puppy Launcher (SDL2)<br/>+ TextCache / IconCache"]
        SETTINGS["System Settings (SDL2 + ImGui)"]
        EMU["RetroArch / mGBA / Mednafen / PicoDrive / PPSSPP / Chocolate Doom"]
        TH["triggerhappy (Hotkeys FN)"]
        SLEEP["toggle-screen.sh (Freeze + evsieve)"]
        MTP["Serial ttyGS0 + MTP (umtprd) ou NCM (SSH)"]
    end

    DISP --> DRM
    GP --> INPUT
    OTG --> USBG
    SOC --> CGROUP
    SOC --> ZRAM

    APPD -->|"exclusividade mútua"| PUPPY
    APPD -->|"exclusividade mútua"| EMU
    APPD -->|"exclusividade mútua"| SETTINGS
    INPUT --> TH
    TH -->|"POWER"| SLEEP
    SLEEP -->|"cgroup.freeze = 1"| CGROUP
    USBG --> MTP
```

---

## 2. Layout do Cartão SD e Fluxo de Boot

```mermaid
flowchart LR
    SD0["Setor 0<br/>MBR"] --> BOOT["Setores 1 .. 172031<br/>BSP U-Boot + script.bin<br/>(extraído do SD original)"]
    BOOT --> KRN["Setor 172032+<br/>android_boot.img<br/>(zImage + DTB + ramdisk vazio)"]
    KRN --> P1["Partição 1 (128–512 MiB)<br/>ext4 · label: linux<br/>Rootfs Buildroot"]
    P1 --> P2["Partição 2 (512 MiB–100%)<br/>FAT32 · label: HOME<br/>/home/player (ROMs, configs)"]
    TF2["Slot TF-2 (mmcblk1)<br/>FAT32 / exFAT<br/>/media/external/roms"] -.->|"udev 90-external-card.rules"| P2
```

---

## 3. Ciclo de Vida de Aplicativos (`appctl`) e Modo Sleep

```mermaid
stateDiagram-v2
    [*] --> Launcher: S99appd inicia /home/player/.local/launcher.sh
    Launcher --> AppRunning: Puppy chama "doas appctl launch-application"
    note right of AppRunning
        appctl encerra cgroup /appd/launcher
        e inicia o jogo em /appd/app (100% RAM/CPU livres)
    end note
    AppRunning --> Launcher: Jogo termina ou START+SELECT (stop/kill)
    AppRunning --> FrozenSleep: POWER (toggle-screen.sh)
    Launcher --> FrozenSleep: POWER (toggle-screen.sh)
    note right of FrozenSleep
        1. Backlight = 0, LED azul = 1
        2. cgroup.freeze = 1 (pausa CPU/GPU)
        3. evsieve grab no gamepad
        4. Speaker amp desligado
    end note
    FrozenSleep --> AppRunning: POWER (restaura estado)
```
