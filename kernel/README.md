# Kernel do boasorteOS / goodluckOS
Este é o kernel Linux utilizado pelo boasorteOS (baseado no goodluckOS).

## Drivers
Dois drivers foram escritos via engenharia reversa para dar suporte aos periféricos de Tela (Display) e Gamepad, que não possuíam documentação.

### A Tela (Display)
A tela foi um verdadeiro desafio para descobrir como funcionava.

Foram cerca de 100 horas dedicadas apenas a este driver até deixá-lo pronto para uso.

O arquivo `script.bin` (uma alternativa primitiva ao device-tree) continha referência a um `jd9366_8inch` como `lcd0`. Um driver genérico `jd9366` foi encontrado online — basicamente MIPI-DSI padrão. Após configurar, compilar e iniciar, a tela não inicializava. Descobriu-se que era necessária a sequência de inicialização específica para o painel responder. Não há praticamente nenhuma marcação na tela indicando o modelo exato (é improvável que seja realmente um `jd9366_8inch`, já que a tela física tem 3,5 polegadas).

A `init sequence` foi descoberta extraindo o módulo de kernel compilado original do Linux 3.4 (`lcd.ko`) do firmware de fábrica e analisando-o no Ghidra.
Felizmente, quem compilou o firmware original deixou os símbolos de debug ativados, então a engenharia reversa foi bem mais tranquila do que seria normalmente. Em poucas horas a sequência de inicialização foi obtida.

Com pequenas modificações para fazer o driver `jd9366` funcionar no Linux 6.12 (e posteriormente 7.2), a sequência de inicialização foi inserida e pronto: tivemos imagem na tela.

Isso fazia a tela ligar, mas apenas em cerca de 90% das vezes. Nos outros 10%, a tela falhava ao inicializar.

Foram adicionados logs de debug por toda parte, e o kernel dizia que o dispositivo estava offline ou que o MIPI d-phy estava indisponível.

Isso acontecia porque o bootloader inicializava a tela, exibia a imagem de boot e não fazia nenhuma limpeza antes de passar o controle para o kernel Linux. Em 90% das vezes a tela ficava em um estado aceitável para o driver executar `probe`/`prepare`, mas em outros momentos não.

Após cerca de quatro dias inteiros depurando e adicionando `dev_info` em todos os arquivos relacionados a `mipi`/`dsi`/`dcs`/`drm`, percebeu-se que o driver assumia que a tela estaria desligada ao ser inicializada, e não fazia um reset completo além de alternar o pino de reset padrão — o que não bastava para tirar a tela do estado estranho deixado pelo bootloader.

Ao adicionar um ciclo de desligar e ligar energia logo no início da sequência `prepare`, a tela passou a inicializar de forma confiável 100% das vezes.

### O Gamepad
Este foi bem peculiar. O fabricante colocou quase todos os botões do gamepad (exceto vol+/vol-) diretamente em GPIOs — super simples. Tecnicamente nem seria preciso escrever um driver para eles, bastaria mapeá-los como botões no `.dts`. Porém, os analógicos são ligados de um jeito surpreendente: o Allwinner A33 não tem pinos ADC de uso geral suficientes, então para ler valores analógicos era preciso ou fazer gambiarra no `mic-in` de áudio, ou no LRADC de 6 bits, ou (que foi o que fizeram) adicionar um segundo microcontrolador (MCU) de baixo consumo para ler os analógicos e enviá-los ao A33. Bizarramemente, em vez de SPI ou I2C, escolheram usar UART.

O detalhe chato é que esse MCU secundário exige uma sequência de inicialização enviada pelo host (o A33). Então, novamente, o módulo do driver original foi extraído e analisado no Ghidra para obter os bytes exatos.

Com os analógicos e GPIOs funcionando, para consolidar tudo como um único dispositivo no Linux, os GPIOs foram removidos do `.dts` e passaram a ser lidos por polling dentro do próprio driver (reduzido para **8 ms** no `boasorteOS`). O RetroArch (e provavelmente a maioria dos jogos) não lida bem com dois controles separados ao mesmo tempo, então essa foi a solução mais limpa em baixo nível.

## Como gravar o Kernel diretamente?
Se quiser testar alterações no kernel sem recompilar ou regravar a imagem inteira do sistema, siga estes passos:
1. Execute `./build.sh` dentro de `kernel/` para compilar a imagem do kernel.
2. Conecte o cartão microSD do sistema ao seu computador Linux.
3. Execute `lsblk` para identificar o dispositivo do cartão SD (não a partição).
4. Grave `out/android_boot_a33.img` com `sudo dd if=out/android_boot_a33.img bs=512 seek=172032 conv=notrunc status=progress of=/dev/sdX` (substitua `sdX` pelo dispositivo do cartão e `a33` por `a23` se esse for o SoC do seu aparelho).
5. Execute `sync` para garantir que todos os dados foram gravados no cartão microSD.
