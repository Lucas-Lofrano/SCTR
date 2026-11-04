# Firmware – Módulo 1 (ESP-IDF + FreeRTOS)

Esboço: completar quando o trabalho de firmware começar. Caminhos relativos à raiz do repositório.

## Ambiente

- ESP-IDF **v6.1** (escolha do usuário em 03/11/2026) em `~/.espressif/v6.1/esp-idf`, instalado pelo EIM
  v0.20.1 (CLI em `~/.local/bin/eim`, registro em `~/.espressif/tools/eim_idf.json`).
- Ativar em cada terminal, antes do `idf.py`: `source ~/.espressif/tools/activate_idf_v6.1.sh`.
- Extensão do VS Code: 2.3.0 instalada; ainda não confirmado se ela reconhece a instalação do EIM.
- O projeto ESP-IDF fica em `firmware/modulo1/`.
- Ferramentas de bancada: FNIRSI 2C53P (osciloscópio/gerador) e analisador lógico WeActStudio.
  Roteador dedicado disponível, segundo o usuário; ainda não usado.
- WeAct lida pelo esptool em 03/11/2026: ESP32-C6FH4 rev. v0.2, cristal de 40 MHz, flash embutida de **4 MB**
  (o padrão do IDF é 2 MB: definir 4 MB no `sdkconfig.defaults`). Grava pela USB nativa, em `/dev/ttyACM0`.

## Testes sem a PCB (decisão do usuário: PC e WeAct)

- PC, alvo `linux` (`idf.py --preview set-target linux`; exige `libbsd-devel`): lógica pura e integração com
  quadros de ADC sintéticos. Não prova nada sobre tempo real.
- WeAct: mesmo código com ADC mock, FreeRTOS e Wi-Fi reais, para medir tempos e cadência.
- `esp_adc` e `esp_wifi` não constam da tabela de suporte do alvo `linux` (`docs/en/api-guides/host-apps.rst`):
  ADC e rede ficam atrás de interfaces próprias.
- QEMU do IDF v6.1 não serve: `tools/tools.json` lista `qemu-riscv32` só para esp32c3.
- Ao capturar a saída do alvo `linux` em pipe ou arquivo, usar `stdbuf -oL`; sem isso a saída se perde se o
  processo for encerrado por `timeout`.

## Regras

- Mapa de pinos: fonte única é o TR-01 / CONTEXTO_PROJETO.md e o esquemático em `hardware/modulo1/`.
  Não redefinir pinos no firmware sem apontar a divergência.
- Comunicação só por Wi-Fi, numa rede gerenciada por um roteador compartilhado com os demais módulos.
- O Módulo 1 responde apenas pela sua parcela do orçamento de 32 ms.

## Estado atual

- Etapa 1 (setup do ambiente) concluída em 03/11/2026: `hello_world` do IDF compila e roda no alvo `linux` e na
  WeAct (gravação com hash verificado; boot e reinício por software lidos na serial USB).
- Log na UART dos GPIO16/17 (RI-05) ainda não verificado: a leitura foi pela USB, não por esses pinos.
- Etapa 2 (estrutura do projeto) em `firmware/modulo1/`: `mu_nucleo` (lógica sem dependência do IDF) e `mu_mock`
  (ADC, calibração, relógio e rede de teste). Testes no PC: `firmware/modulo1/test/rodar_testes_host.sh`.
- Etapa 3 (cadeia de conversão, eq. c1 a c5): FIR com decimação, offset por média exponencial, buffer de 128
  amostras e RMS, tudo em ponto fixo (DEC-35), com correntes em mA. 31 testes; defeitos injetados foram detectados.
  Coeficientes do FIR gerados por `firmware/modulo1/ferramentas/projeta_fir.py` (PA-10; aprovados pelo usuário).
- Etapa 4 (detector e máquina de estados): RF-07 a RF-10, RF-14, RE-01 a RE-12 e T01 a T12, em ponto fixo e tempo
  virtual, 67 testes no total. `mu_maquina` não faz E/S: rede, NVS, GPIO e LED ficam para as tarefas.
  Ainda não há pacotes, tarefas, configuração remota, ADC real, calibração do IDF nem Wi-Fi.
- `main/main.c` é provisório: mede o custo do processamento na placa, sem tarefas da Tabela de tarefas e sem cadência
  em tempo real.
- Medido na WeAct a 160 MHz, sem Wi-Fi, com O_p > 0 nas 3 fases e calibração ideal, por quadro: mock 13,4 us; `T_PROC`
  sem pacote, GPIO e estatísticas 38,4 us em NORMAL (51,87 - 13,45) e 37,5 us em EVENTO (50,95 - 13,45). A Tabela de
  tarefas estima 40 us em NORMAL. Descontar o custo do mock ao ler tempos de T_PROC nos ensaios com mock.
- Interpretações adotadas, a confirmar: RF-08 exige a mesma fase nas duas avaliações; o quadro de T08 ainda publica
  (RF-09); comandos em INICIALIZACAO recebem NACK `ESTADO_INVALIDO`; habilitado = falso com ACK em NORMAL e evento
  começando antes do quadro de aplicação vale ao fim do evento.
- O script de ativação do EIM dá `exit 1` se carregado direto por outro script (testa `$0`): usar `bash -c`.
- Mudanças apontadas ao usuário, a aplicar por ele: referência `[espidf]` do TR-01 (cita v5.2.2; usar v6.1);
  PA-07/PR-06 (prioridade 23 da tarefa `wifi` não confirmada; `tiT` = 18 confirmada na v6.1); menções ao Vmid
  no GPIO3 no TR-01 e no CONTEXTO_PROJETO.md (opção retirada do hardware; offset só por média móvel); PA-10
  (coeficientes do FIR); RE-01 (os buffers completam com 196 amostras por fase, não 128: 4 de descarte do FIR e 64 da
  semente do offset vêm antes); C de T_PROC na Tabela de tarefas (40 us estimados; 38,4 us medidos sem pacote, GPIO,
  estatísticas nem calibração real); RD-03(b) (degrau "próximo ao limiar": o disparo só é garantido a partir de
  cerca de 1,015 L, porque I_ref acompanha a subida; especificar a margem); RF-07(b) (τ ± P_q só vale a partir do RMS
  rápido já acomodado: o degrau físico soma o atraso da janela de 8,3 ms).
