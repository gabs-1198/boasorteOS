# Puppy
O **Puppy** é o launcher de aplicativos padrão do **boasorteOS / goodluckOS**. Ele foi construído do zero para ser pequeno, simples, flexível e, o mais importante: rápido.

O Puppy trabalha em conjunto com o `appd` para garantir que nunca consuma recursos do sistema enquanto você joga. Quando você abre um jogo ou aplicativo, o Puppy fecha completamente, deixando toda a memória RAM e CPU dedicadas exclusivamente ao seu jogo.

---

## Recursos
- Escrito em C++ usando SDL2 para renderização leve e inicialização instantânea.
- Fecha completamente ao abrir jogos/aplicativos para liberar memória e processamento.
- Navegação direcional moderna e familiar entre categorias e blocos de aplicativos.
- Expande automaticamente diretórios de ROMs em itens selecionáveis com base nas extensões e cores Libretro configurados.
- Permite definir facilmente qualquer aplicativo ou jogo para iniciar automaticamente no boot (Autostart).
- Cache de texturas de texto (`TextCache`), salto rápido de 5 em 5 itens (`L`/`R`), contador de itens e indicador de bateria.

---

## Estrutura de Arquivos e Caminhos do Sistema
O Puppy procura arquivos de configuração, aplicativos padrão e estado do sistema nos seguintes locais:

| Caminho | Descrição |
| :--- | :--- |
| `/usr/share/puppy/apps.puppy` | Definições de aplicativos do sistema |
| `/home/player/apps.puppy` | Definições de aplicativos do usuário |
| `/home/player/.local/share/applications/*.puppy` | Arquivos modulares de configuração `.puppy` do usuário |
| `/home/player/autolaunch` | Arquivo de configuração para inicialização automática no boot |

---

## Sintaxe de Configuração (`apps.puppy`)
O Puppy usa arquivos `.puppy` no formato INI para montar seu catálogo de aplicativos.

### Entradas Diretas de Aplicativos (`[ENTRY]`)
Para adicionar um aplicativo ou jogo individual, use o bloco `[ENTRY]`:

```ini
[ENTRY]
CATEGORY=Games
NAME=SuperTux
DESCRIPTION=A classic 2D jump 'n run sidescroller game.
COMMAND=/home/player/ports/supertux/supertux.sh
ICON=/home/player/ports/supertux/icon.png
TERMINAL=0
```

### Entradas de Arquivos / ROMs (`[ARCHIVE]`)
Para escanear automaticamente um diretório em busca de ROMs ou softwares e associá-los a um core de emulador:

```ini
[ARCHIVE]
NAME=Game Boy Advance
DESCRIPTION=GBA Games via RetroArch
COMMAND=retroarch -L /usr/lib/libretro/mgba_libretro.so %s
DEFAULT_ICON=/usr/share/puppy/assets/gba_icon.png
ENTRY_DIRECTORIES=/home/player/roms/gba;
ENTRY_EXTENSIONS=gba;zip;7z;
ENTRY_ICONS_DIRECTORIES=/home/player/roms/gba/icons;
```

---

## Controles
| Ação | Controle do Portátil |
| :--- | :--- |
| **Navegar na Grade** | D-Pad / Analógico Esquerdo |
| **Pular 5 Itens** | **L** / **R** |
| **Trocar Categoria** | Botão **X** |
| **Abrir Aplicativo** | Botão **A** |
| **Alternar Autolaunch** | Botão **Y** |
| **Configurações do Sistema** | **SELECT** |

---

## Perguntas Frequentes
### Posso adicionar meus próprios cores / emuladores?
Sim! Para adicionar um novo emulador:
1. Obtenha o arquivo `.so` do core Libretro compilado para `armhf`.
2. Coloque-o em `/usr/lib/libretro/` ou em qualquer pasta da sua partição `HOME` (ex.: `/home/player/cores/`).
3. Abra `/home/player/apps.puppy` e adicione uma nova seção `[ARCHIVE]` apontando `COMMAND` para o binário do seu core, usando `%s` como marcador para o caminho da ROM.

---

## Em Breve
- Suporte ao esquema do EmulationStation (`es_systems.cfg`)
- Temas customizados e personalização de layout
