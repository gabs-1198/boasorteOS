# boasorteOS (baseado no goodluckOS)
Um sistema operacional moderno e otimizado em desempenho para consoles portáteis de emulação baseados em Allwinner A23/A33.

## Compilação (Build)
O processo de compilação é dividido em quatro etapas: o Kernel, o Rootfs, o Home Overlay e a Imagem Final.
As três primeiras etapas podem ser executadas em qualquer ordem, mas todas precisam ser concluídas antes de executar a etapa 4 (A Imagem).
Ao trabalhar em uma parte específica do sistema, uma compilação completa das quatro etapas pode não ser necessária. A saída de qualquer etapa pode ser gravada diretamente sobre um cartão SD existente ou arquivo `.img`, sem precisar reconstruir ou regravar tudo a cada alteração.

### 1. O Kernel
O kernel é configurado e compilado usando Docker buildx (ou Podman). Entre no diretório `kernel` e execute `build.sh`.

A imagem de boot do kernel (`android_boot_*.img`) pode ser gravada manualmente em um cartão SD ou arquivo de imagem executando:
```
sudo dd if=android_boot_a33_panel1.img bs=512 seek=172032 conv=notrunc status=progress of=/dev/sdX
```
*(Substitua `a33` por `a23` e `panel1` por `panel2` conforme o SoC e o painel do seu aparelho. O script gera as 4 variantes em `kernel/out/`).*

### 2. O Rootfs
O rootfs é configurado e compilado usando Buildroot em container. Entre no diretório `rootfs` e execute `start.sh` para construir e entrar no ambiente Buildroot.
Uma vez lá dentro, os seguintes comandos estão disponíveis:
- `./scripts/menuconfig.sh`: Abre o configurador do Buildroot para personalizar o rootfs.
- `./scripts/busybox-menuconfig.sh`: Abre o configurador do BusyBox para personalizar o BusyBox.
- `./scripts/configure.sh`: Aplica as configurações de `./configs/goodluck_defconfig` na sessão atual do Buildroot. Este script roda automaticamente ao entrar no container.
- `./scripts/clean.sh`: Remove todos os artefatos de compilação.
- `./scripts/build.sh`: Compila o rootfs. Se tiver sucesso, um arquivo `rootfs.tar` será gerado no diretório `rootfs/out/images/`.

Um rootfs compilado pode ser instalado em um cartão SD existente montando a partição `linux`, apagando todo o conteúdo dela e extraindo `rootfs/out/images/rootfs.tar` dentro da partição vazia.

#### Aplicativos Customizados
Aplicativos customizados ficam no diretório `rootfs/package/`.
Crie uma pasta aqui com o nome do seu pacote. No mínimo, ela deve conter dois arquivos:
- `seu-app.mk`
- `Config.in`

O arquivo `.mk` contém as instruções de compilação e o `Config.in` contém as opções de configuração necessárias para registrar o aplicativo no Buildroot.

Você pode incluir arquivos extras, como scripts de desenvolvimento local, etc. Veja `rootfs/package/puppy` como exemplo: ele inclui um `build-local.sh` para que você possa modificar, compilar e testar o Puppy diretamente na sua máquina local. Apenas certifique-se de adicionar quaisquer artefatos extras ao `.gitignore` ou salvá-los na pasta `out` do pacote, que já é ignorada pelo Git por padrão.

Não se esqueça de incluir uma entrada para o seu pacote em `rootfs/package/Config.in` para que o Buildroot encontre o arquivo `Config.in` dele.

### 3. O Home Overlay
Um overlay personalizado do diretório `home` pode ser criado dentro da pasta `home/overlay`. Ele será aplicado sobre `/home/player` na imagem final, dentro da partição #2 (`HOME`).
Jogos, estrutura inicial de pastas, arquivos de configuração que o usuário possa querer editar e outras mídias devem ficar aqui.
Execute `home/build.sh` para empacotar o conteúdo de `home/overlay` em `home/out/home.tar`, que será usado na etapa 4 ao criar a imagem final.

Assim como o rootfs, o home overlay também pode ser aplicado em um cartão SD existente montando a partição `HOME`, limpando os arquivos dentro do diretório e extraindo `home/out/home.tar`.

### 4. A Imagem Final
A imagem final base só pode ser gerada após a criação do kernel, do rootfs e do home overlay.
Pré-requisitos:
- O Kernel deve ter sido compilado e existir em `kernel/out/android_boot_*.img` (as 4 variantes)
- O rootfs deve ter sido compilado e existir em `rootfs/out/images/rootfs.tar`
- O home overlay deve ter sido empacotado e existir em `home/out/home.tar`

Entre no diretório `image` e execute `build.sh` para gerar as 4 imagens base (`image/out/goodluck_base_*.img`). Depois, use o [Adaptador de Imagem](docs/download.html) para combinar a imagem base com o dump de 128 MB do seu cartão original (`sdcard.img`), gerando a imagem final gravável no slot TF1.

## Fazendo dump do seu cartão microSD
Para montar uma imagem completa e gravável, você precisa fornecer os primeiros 128 MB de dados do cartão microSD original que veio com o GA36-MB.
Um dump completo de 64 GB pode ser encontrado online, ou você mesmo pode extrair apenas a parte necessária:
1. Conecte o cartão microSD original ao seu computador Linux.
2. Execute `lsblk` e identifique o caminho do dispositivo do cartão microSD.
3. Execute `sudo dd if=/dev/sdX of=sdcard.img bs=1M count=128 status=progress` onde `/dev/sdX` é o seu cartão microSD.
4. `sdcard.img` agora contém tudo o que você precisa. Copie-o para a pasta `image/`.
