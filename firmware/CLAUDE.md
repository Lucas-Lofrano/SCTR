# Firmware – Módulo 1 (ESP-IDF + FreeRTOS)

Esboço: completar quando o trabalho de firmware começar. Caminhos relativos à raiz do repositório.

## Ambiente

- ESP-IDF **v6.1** (escolha do usuário em 03/11/2026) em `~/.espressif/v6.1/esp-idf`, instalado pelo EIM
  v0.20.1 (CLI em `~/.local/bin/eim`, registro em `~/.espressif/tools/eim_idf.json`).
- Ativar em cada terminal, antes do `idf.py`: `source ~/.espressif/tools/activate_idf_v6.1.sh`.
- Extensão do VS Code: 2.3.0 instalada; ainda não confirmado se ela reconhece a instalação do EIM.
- O projeto ESP-IDF fica em `firmware/modulo1/`.
- Ferramentas de bancada: FNIRSI 2C53P (osciloscópio/gerador) e analisador lógico WeActStudio.
  Notebook-ponte (Fedora 44, Python 3 + pyserial) e switch de 6 portas sem DHCP.
- WeAct lida pelo esptool em 03/11/2026: ESP32-C6FH4 rev. v0.2, cristal de 40 MHz, flash embutida de **4 MB**
  (o padrão do IDF é 2 MB: definir 4 MB no `sdkconfig.defaults`). Grava pela USB nativa, em `/dev/ttyACM0`.

## Testes sem a PCB (decisão do usuário: PC e WeAct)

- PC, alvo `linux` (`idf.py --preview set-target linux`; exige `libbsd-devel`): lógica pura e integração com
  quadros de ADC sintéticos. Não prova nada sobre tempo real.
- WeAct: mesmo código com ADC mock, FreeRTOS e USB reais, para medir tempos e cadência.
- `esp_adc` não consta da tabela de suporte do alvo `linux` (`docs/en/api-guides/host-apps.rst`): o ADC fica atrás de
  interface própria. A USB não precisa: `mu_nucleo` só vê a porta da fila (`mu_porta_fila_t`), e o driver fica em
  `mu_placa`, que não compila no alvo `linux`.
- QEMU do IDF v6.1 não serve: `tools/tools.json` lista `qemu-riscv32` só para esp32c3.
- Ao capturar a saída do alvo `linux` em pipe ou arquivo, usar `stdbuf -oL`; sem isso a saída se perde se o
  processo for encerrado por `timeout`.

## Regras

- Mapa de pinos: fonte única é o TR-01 / CONTEXTO_PROJETO.md e o esquemático em `hardware/modulo1/`.
  Não redefinir pinos no firmware sem apontar a divergência.
- Comunicação só pela USB, conforme `docs/interface_serial.md`; UDP, TCP e destinos são da ponte.
- Só T_TX escreve na USB, sempre com `usb_serial_jtag_write_bytes(..., 0)`: linha inteira ou nada, sem esperar.
  Resposta de T_CFG vai por `mu_tarefas_escrever_texto`, e log só por `ESP_LOG`, que `mu_tarefas_iniciar_usb` desvia para
  a fila de T_TX. Nada de `printf` depois do boot: o console escreveria na USB por fora do driver e cortaria as linhas.
- Item de texto entra na fila com `xRingbufferSend` (cópia de uma vez). `xRingbufferSendAcquire` só em T_PROC e T_PER:
  o anel entrega na ordem da reserva, e uma reserva aberta por uma tarefa abaixo de T_TX seguraria a telemetria.
- O Módulo 1 responde pela sua parcela do orçamento de 32 ms: 12 ms até a fila, por cálculo, e 6 ms da fila à saída do
  notebook, por medição (RD-09, DEC-53).

## Estado atual

- Etapa 1 (setup do ambiente) concluída em 03/11/2026: `hello_world` do IDF compila e roda no alvo `linux` e na
  WeAct (gravação com hash verificado; boot e reinício por software lidos na serial USB).
- Log pela USB (RI-05; J8 retirado). Até 03/12/2026 o log ia à UART dos GPIO16/17, com cópia na USB.
- Etapa 2 (estrutura do projeto) em `firmware/modulo1/`: `mu_nucleo` (lógica sem dependência do IDF) e `mu_mock`
  (ADC, calibração, relógio e rede de teste). Testes no PC: `firmware/modulo1/test/rodar_testes_host.sh`.
- Etapa 3 (cadeia de conversão, eq. c1 a c5): FIR com decimação, offset por média exponencial, buffer de 128
  amostras e RMS, tudo em ponto fixo (DEC-35), com correntes em mA. 31 testes; defeitos injetados foram detectados.
  Coeficientes do FIR gerados por `firmware/modulo1/ferramentas/projeta_fir.py` (PA-10; aprovados pelo usuário).
- Etapa 4 (detector e máquina de estados): RF-07 a RF-10, RF-14, RE-01 a RE-12 e T01 a T12, em ponto fixo e tempo
  virtual. `mu_maquina` não faz E/S: rede, NVS, GPIO e LED ficam para as tarefas.
- Etapa 5 (pacotes e configuração remota): `mu_pacote` e `mu_telemetria` em `mu_nucleo` (serializador próprio, sem
  malloc nem printf) e `mu_servico` em `mu_protocolo`, o único componente com cJSON. RI-08 a RI-13, RP-01 a RP-07,
  RA-03 e RA-06, 98 testes; mutações que sobreviveram viraram testes.
- O componente `json` saiu do IDF na v6: `mu_protocolo/idf_component.yml` usa `espressif/cjson` do registro, então a
  primeira compilação precisa de rede. `dependencies.lock` é versionado; `managed_components/` não.
- Etapa 6 (tarefas na placa): `mu_placa` com T_PROC, T_PER, T_TX, T_CFG e T_LED nas prioridades do TR-01, ADC mock
  cadenciado por temporizador de 16 MHz (12.500 ticks = 781,25 us), NVS real com CRC, pulsos em GPIO21 e GPIO22, LED
  no GPIO8, botão no GPIO7 pelo tick e watchdog. Ainda não há ADC real, calibração do IDF nem Wi-Fi: T_TX só conta.
- **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** Etapa 7 (Wi-Fi e TCP), em `mu_rede`: estação com IP fixo, sem economia de energia, sem NVS do driver, reconexão sem
  fim; UDP por T_TX; servidor TCP na porta 5000 com 2 conexões, em T_CFG. **Falta o ensaio com roteador**, porque os
  valores de PA-06 ainda não vieram: vão em `components/mu_placa/wifi_local.h` (fora do git; modelo em
  `wifi_local.h.exemplo`). Sem o arquivo, compila em modo de bancada: o rádio procura uma rede que não existe, e a
  telemetria passa por T_TX e lwIP até o loopback.
- **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** Validado sem roteador, pelo loopback (`!teste_rede`): 2 conexões, 3ª recusada, linha picada, linha acima de 1024 bytes,
  vaga liberada e UDP com sequência contínua. PA-07 confirmado no alvo: wifi 23, tcpip 18; sys_evt (20) e esp_timer (22)
  não estão na Tabela de tarefas. O custo do rádio transmitindo a 1280 pacotes/s (PA-05) ainda não foi medido.
- Etapa 8 (qualidade, sem hardware novo): `mu_placa` separado por responsabilidade (`mu_tarefas`, `mu_controle`,
  `mu_fonte_adc`, `mu_saidas`, `mu_nvs`, `mu_rede`, `mu_bancada`); `mu_fonte_adc` é onde o ADC real vai entrar. Corrigidos:
  gravação em falha repetindo a cada ciclo e prendendo a MU em DESABILITADO; ponteiro de configuração usado depois de
  bloquear em T_PER e T_TX (só usar `mu_config_ativa` sem bloquear entre leitura e uso); log de RI-05, que T_LED escreve
  a partir de um registro de `mu_servico`; falha de Wi-Fi, NVS, LED ou temporizador sem abortar; leitura de 64 bits do
  instante do quadro.
- Etapa 9 (ADC real, `CONFIG_MU_FONTE_ADC_REAL`): `mu_fonte_adc_real.c` com ADC contínuo em DMA, quadros copiados na ISR para
  um anel próprio, `mu_quadro_decodificar` e `mu_calibracao` (17 pontos da curva do IDF, interpolados em T_PROC). O padrão
  segue sendo o mock, porque sem a PCB os pinos flutuam. Para compilar:
  `idf.py -B build_real -DSDKCONFIG=build_real/sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.adc_real" build`.
- PA-02 (medido na WeAct contra `esp_timer`, em 40 s): o driver dá 46.296 conversões/s (+0,47 %), fora dos 0,17 % de RD-01,
  porque usa divisor fixo de 16 e trunca o intervalo. Com o divisor fracionário 15 + 3/40, aplicado depois de
  `adc_continuous_start`: 46.080,0 conversões/s (0,0004 % ou menos). Zero quadro inválido. Medir o período com instrumento
  externo depende do pino de teste de RD-01, que o TR-01 não define.
- Eq. (c2) e PR-11, medidos no chip: curva do IDF 468 -> 466 mV, 2048 -> 2039 mV, 3627 -> 3605 mV, sem diferença entre os
  canais. Na faixa de RI-01, tabela erra até 1,8 mV e uma reta única 4,4 mV. Custo por conversão: curva 3 us, tabela 0,2 us.
  ISR_ADC 2 us. **Sem sinal real ainda**: nada disso diz a exatidão com entrada ligada.
- **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** Com o ADC real, pinos flutuando e rádio procurando rede: T_PROC C/R 115/151 us em EVENTO, até 152/165 us com CFG_ESCRITA a
  cada 10 ms; 859 us entre MED_EVENTO; CPU de 47 % em EVENTO.
- RA-06 (decisão do usuário em 05/11/2026): mantém o limite do TR-01, código 0 ou 4095. Limitação conhecida: pela curva
  deste chip, 3300 mV (limite útil, datasheet v1.5, Tabela 5-6, ATTEN3) é o código 3319 e o código 4095 seria 4068 mV; com o
  grampeamento em 3V3A, o lado de cima pode não ser indicado. Falta confirmar com tensão real. Resolução real: 0,994
  mV/código, ou 11 mA/código com 180 Ω; com o burden de 150 Ω, 0,994 / 150 * 2000 = 13,3 mA/código.
- Etapa 10 (lacunas de teste, fuzz, ensaio longo e matriz): `test/rodar_qualidade.sh` (cobertura e UB, com `--linhas` para
  ver o que não executou), `test_fuzz.c` e `ferramentas/rastreabilidade.py`, que gera `RASTREABILIDADE.md` a partir do TR-01.
  A situação na matriz é uma tabela escrita à mão, porque citar um requisito não é verificá-lo: o script só falha quando a
  tabela não bate com o TR-01 ou quando um item "Verificado" ou "Lógica ok" não tem teste nenhum.
- Fuzz (determinístico, xorshift32): cerca de 80 mil mensagens hostis e mais de 2 milhões de quadros na máquina. Com
  `-fsanitize` em modo trap (libasan e libubsan não estão instaladas), achou UB em `(uint32_t)valuedouble` para `idRequisicao`
  e `versaoConfig` fora da faixa, corrigido em `mu_servico.c` (`inteiro_32_bits`; ID inválido dá FORMATO_INVALIDO, eco null).
- `mu_proc_instantaneo` sob preempção real (`preempcao`): 319.040 leituras, 1732 refeitas, 0 fora da faixa.
- **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** `memoria`, 10,1 min na WeAct, com mock e telemetria no loopback: heap livre 243.964 -> 241.240 -> 241.256 bytes (início,
  meio, fim; a queda é só na 1ª metade, e do meio ao fim variou +16 bytes), mínimo 229.124; 0 reinício; 75 eventos, 255 ACK e
  15 ciclos de desabilitar e habilitar. MED_EVENTO máx 852 us em 153.847 pacotes. Dez minutos não provam ausência de vazamento
  lento.
- RD-05 (`--longo periodica_lenta`, 10 min): máx 90,861 ms com T_normal = 90 ms (limite 100 ms), só pela estatística do
  firmware. Faltam o analisador lógico em GPIO22 e o rádio transmitindo.
- RE-01 (`inicializacao`, 5 reinícios por firmware; com a pilha de rede subindo no boot, que saiu em 03/12/2026): T04 no log da MU em 1044 a 1052 ms com o mock e 1017 a 1018 ms com o ADC
  real; no PC, desde a ordem de reinício, até 1,714 s e 1,366 s (teto, limite 2 s).
- **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** Para ler as medições: sem `wifi_local.h`, `rede sim` no log é valor forçado (modo de bancada) e a telemetria vai pelo
  loopback; nenhum pacote passou pelo rádio. Um `!estat` logo depois do relatório periódico fecha uma janela de só 100 ms, e a
  CPU dessa janela (43 a 44 %) não é o uso em regime (11,6 %).
- O driver do ADC guarda um mutex tomado em `adc_continuous_start`: só T_PROC pode chamar `adc_continuous_stop`.
- Entrada de bancada (`CONFIG_MU_BANCADA_SERIAL`): comandos '!' de injeção de falhas, lidos por T_CFG na mesma linha da
  USB que o JSON; a ponte só os repassa da porta local (CS-01). Desligada, um '!' recebe NACK como linha malformada. Ensaios: `firmware/modulo1/ferramentas/ensaios_bancada.py`. Receptor no PC, para
  VT-04, VT-05, VT-08 e VT-12: `firmware/modulo1/ferramentas/receptor_telemetria.py`.
- T_PER não publica se não chegou quadro desde o último pacote (RI-09), o que acontece com T_normal = 1 ms.
- Compilação em `-O2` (`CONFIG_COMPILER_OPTIMIZATION_PERF`) e `mu_nucleo` na IRAM (`linker.lf`), por causa das medições:
  com `-Og` e na flash, EVENTO custava 171 us por quadro e 235 us no primeiro quadro com cache frio (prazo: 200 us).
- Medido na WeAct a 160 MHz com as tarefas rodando, sem Wi-Fi, com mock e calibração ideal, em `ensaios_bancada.py`:
  T_PROC C/R máximos 46/61 us em NORMAL e 113/119 us em EVENTO, e até 153/159 us com comandos e CFG_ESCRITA chegando (o prazo
  é 200 us). Entre MED_EVENTO: 840 us no pior ensaio (RD-04: 1 ms). Entre MED_PERIODICA com T_normal = 90 ms: 90.058 us
  em 60 s (RD-05: 100 ms; o critério pede 10 min). T_CFG 859 us. T11 em 5,7 a 5,9 ms (RE-10: 5 a 7 ms). Watchdog em 1,35 s
  (RA-01: 1 a 2 s). CPU em uso: 6,2 % em NORMAL e 13,6 % em EVENTO. Com a pilha de rede ativa, em modo de bancada: T_PROC
  C/R até 165/170 us em EVENTO, 852 us entre MED_EVENTO, T_CFG até 6,3 ms a 100 mensagens/s, CPU de 37 % em EVENTO e 55 %
  com aquela carga de CFG_ESCRITA, com pico de 70,6 % numa janela, porque o log de RI-05 a 100 mensagens/s faz espera
  ativa na UART em T_LED. Sem pacote saindo pelo rádio. Os números "com a pilha de rede ativa": **Perdeu validade em 03/12/2026 (Wi-Fi retirado).**
- Não usar `uxTaskGetSystemState` no ciclo normal: ela suspende o escalonador e levou o intervalo entre MED_EVENTO a
  1368 us. Fica só no comando `!tarefas`. Também não responder por stdout (antes, a UART de 115200 baud fazia espera
  ativa; agora, o console escreveria na USB por fora de T_TX).
- Sem verificação ainda: largura dos pulsos, cor do LED e botão (precisam de instrumento ou de olhar a placa); RD-05
  por 10 min; `mu_proc_instantaneo` sob preempção, verificado só indiretamente; pino de teste de RD-01 e VT-03(e), que
  o TR-01 não define.
- RP-04 (decisão do usuário em 04/11/2026): a resposta sai antes da gravação, sempre com `persistida` = falso na
  primeira vez; a retransmissão da mesma versão confirma com verdadeiro. A gravação leva 2,6 ms, e até 19,7 ms quando a
  página da NVS vira (22,3 ms com a pilha de rede ativa, que saiu); T_CFG até a resposta: 794 us. Em DESABILITADO, a habilitação só vale depois de gravada, porque
  depois de T05 RP-06 não permite mais gravar.
- T04 e T05 iniciam T_PER: o primeiro MED_PERIODICA sai na transição. RE-05 medido da resposta ao 1º pacote: 35,7 a
  38,1 ms em 60 tentativas fora de fase; pior caso calculado 19,7 + 33,6 + 0,1 = 53,4 ms. Atende T_normal + 34 ms sempre
  com T_normal >= 20 ms, mas não com T_normal < 4 ms, nem de 4 a 19 ms quando a página vira.
- Interpretações aceitas com a aprovação da etapa 4: RF-08 exige a mesma fase nas duas avaliações; o quadro de T08
  ainda publica (RF-09); comandos em INICIALIZACAO recebem NACK `ESTADO_INVALIDO`; habilitado = falso com ACK em NORMAL
  e evento começando antes do quadro de aplicação vale ao fim do evento.
- Interpretações da etapa 5, a confirmar: `destinos` é lista de textos "a.b.c.d:porta" (saiu em 03/12/2026, DEC-52); em ERRO, `iref` também sai com
  null; `estado` nas respostas é o da hora do envio (ACK de FIM_EVENTO sai com EVENTO, e o exemplo do Apêndice mostra
  NORMAL); linha malformada responde CMD_RESPOSTA com `idRequisicao` null; EM_EVENTO é verificado antes da versão;
  os 1024 bytes de RI-08 contam o \n; `saturado` de MED_EVENTO usa a janela N; `causaReinicio` fica até um pacote entrar na fila.
  passar dos 10 ms de RP-04.
- O script de ativação do EIM dá `exit 1` se carregado direto por outro script (testa `$0`): usar `bash -c`.
- Correção da revisão de qualidade (`REVISAO.md`, 05/11/2026, branch `correcao/qualidade`): corrigidos NP-02 (CFG_ESCRITA
  em ERRO passa a valer), NP-03 (ACK de `habilitado = falso` com T07 ou T08 no atendimento), NP-04 (`habilitado = falso`
  em DESABILITADO vale já), NP-05 (`mu_config_publicar` lê `pendente` antes de `ativa`), NP-06 (MED_PERIODICA não repete o
  timestamp do MED_EVENTO de T08) e PL-02 (T_CFG espera T_LED escrever o log antes de reiniciar, até 500 ms); testes novos
  para MX-03 e MX-04. Os testes de corrida usam ganchos: `test_corridas.c` recompila `mu_config.c` com `atomic_load`
  redefinido, e `test_protocolo.c` usa `-Wl,--wrap` em `mu_detector_alpha_q32` e `cJSON_IsFalse`. Ensaio novo
  `recuperar` (PL-02); `ensaios_bancada.py` grava cada execução em `ferramentas/registros/` (MX-07). RE-12 passou a
  Ressalva (MX-02). Pendentes de decisão: NP-01, PL-01 (tempos do keepalive), PL-03, PL-04 e os critérios
  automáticos de MX-07 (todos decididos depois, ver abaixo, menos os critérios automáticos).
- Ensaios repetidos na WeAct depois da correção (05/11/2026, firmware de `c5a4c03`, mock, modo de bancada com a pilha de rede,
  sem pacote pelo rádio; registros em `ferramentas/registros/`). Os tempos dependiam da pilha de rede: **Perdeu validade em 03/12/2026 (Wi-Fi retirado).**:
  - `recuperar` (PL-02): T12 e ACK de RECUPERAR no log em 1 de 20 ciclos com o firmware de `dca9d2b` e em 20 de 20 com o
    corrigido; os 20 ACK chegaram ao cliente nos dois. A conta de 20 % (20 ms / 100 ms) era um teto, porque T_LED ainda
    precisa terminar de escrever antes do reinício; com p = 0,2, P(≤ 1 em 20) = 0,8^20 + 20 × 0,2 × 0,8^19 = 6,9 %.
  - Comparados com os valores "com a pilha de rede ativa" acima: T_PROC C/R até 163/168 us em EVENTO (antes 165/170) e
    152/163 us com CFG_ESCRITA a cada 10 ms; MED_EVENTO máx 843 us em `eventos` e 853 us em `carga_cfg` (antes 852); T_CFG
    até 4,0 ms a 100 mensagens/s (antes 6,3); CPU de 37 % em EVENTO e pico de 71,1 % com a carga de CFG (antes 70,6 %).
  - RE-05 (`habilitacao`, 60 rodadas): 36,1 a 54,9 ms, com a gravação chegando a 20,2 ms; dentro dos 60 ms aprovados e do pior
    caso calculado de 22,3 + 33,6 = 55,9 ms. RD-05 (60 s): máx 90,864 ms. T11 a 6,0 ms do último quadro (RE-10: 5 a 7 ms).
    Watchdog: do `!travar` ao reinício, 2,333 − 1,001 = 1,332 s (antes 1,35 s), com `causaReinicio` = WATCHDOG. T04 em 1042 a
    1052 ms. `preempcao`: 319.296 leituras, 1728 refeitas, 0 fora da faixa. `nvs` e `formato` sem diferença.
- Decisões do usuário em 05/11/2026 (TR-01 alterado em `latex/secoes/`, DEC-43 a DEC-46; `main.pdf` recompilado no fim
  da correção, com todas as mudanças da branch):
  - NP-01, opção b (DEC-43): a CFG_ESCRITA aceita em ERRO é gravada; sem ela, nada é gravado em ERRO. `reparo_nvs`: antes,
    RECUPERAR voltava com a configuração INVALIDA; depois, carrega a versão escrita.
  - PL-04 (DEC-44): RP-04 e RI-12 aceitam 35 ms para a mensagem recebida durante uma gravação. `nvs_rajada`, medido no PC
    (inclui a USB e o select de 5 ms da bancada): sem gravação máx 13 ms; com gravação a cada escrita máx 29 ms, p99 23 ms.
  - PL-01, opção 1 (DEC-45): keepalive de 60 s, 3 sondas de 10 s (vaga liberada em até 90 s). Só conferido que a pilha
    aceita a opção; a vaga liberada precisa do roteador. Desde 03/12/2026, o keepalive é da ponte.
  - PL-03 (DEC-46): confirmado na placa (`rajada`: watchdog 0,92 s depois do início). Eram três causas: T_CFG sem pausa
    numa rajada (agora 10 ms a cada 10 linhas seguidas), T_LED preso no laço de registros (agora no máximo 32 por ciclo) e
    T_LED sem bloquear com o ciclo acima de 100 ms (agora ao menos 10 ms), deixando a tarefa ociosa sem alimentar o
    watchdog. Depois: 30 s de rajada sem reinício, MED_PERIODICA máx 50,7 ms.
  - Ordem do log: T_LED lê uma fila de transições da máquina (uma por escritor). `ordem`: antes, 16 de 80 linhas com o
    estado errado e 32 fora de ordem; depois, 0 e 0.
  - CS-01: `!` só pela serial (`rede_loopback`: antes FALHOU, depois ok). CS-02: `sdkconfig.final`, que exige `wifi_local.h`;
    imagem conferida com `nm` e `strings` numa cópia fora do repositório, sem gravar na placa. **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** Agora o
    CS-01 é da ponte (porta de bancada só em 127.0.0.1), e `sdkconfig.final` saiu.
  - MX-07: registros no git (exceção no `.gitignore` da raiz). Critérios automáticos por ensaio ainda pendentes.
  - Bateria completa em `08cf464` (com a pilha de rede; Perdeu validade em 03/12/2026 (Wi-Fi retirado).): T_PROC C/R até 158/166 us em EVENTO e 154/178 us com CFG_ESCRITA a cada 10 ms (prazo 200 us;
    antes 165/170); MED_EVENTO máx 857 us; T_CFG até 6,1 ms a 100 mensagens/s; RE-05 36,1 a 54,6 ms; RD-05 máx 90,760 ms; T11
    a 5,4 ms; watchdog 2,334 − 1,000 = 1,334 s; T04 em 1043 a 1045 ms; `recuperar` 20 de 20.
- Mudanças no TR-01 apontadas nas etapas: aplicadas em 05/11/2026 a pedido do usuário (commit `33f5335`): `[espidf]` v6.1,
  Vmid no GPIO3, PA-10, RE-01 (196 amostras por fase), RE-05 (60 ms), RD-03(b), RF-07(b), RR-08, DEC-35, PA-07/PR-06 e o
  formato de `destinos`. A Tabela de tarefas e a RTA foram refeitas depois (commit `66d86dd`, DEC-47 a DEC-49). Ainda não
  aplicada: nenhuma. O Vmid no GPIO3 saiu também de `docs/CONTEXTO_PROJETO.md` (commit `5b4eb72`), a pedido do usuário.
- RTA com os tempos medidos (ensaio `rta`, 05/11/2026; ADC simulado, telemetria no loopback, rádio sem transmitir). Os
  números com tcpip e T_TX pela rede: **Perdeu validade em 03/12/2026 (Wi-Fi retirado).** A lista de mudanças (§2.3) tira wifi, tcpip e T_TX da conta.
  Estatística nova em `!estat`: C máximo, do despertar ao fim com as preempções, de T_PER, T_TX e T_LED. Utilização por
  tarefa pela diferença de dois `!tarefas`: (p2 t2 - p1 t1) / (t2 - t1).
  - U total (100 % - IDLE): NORMAL com T_normal 50 ms 12,6 %; com 1 ms 37,1 %; EVENTO 46,9 %; EVENTO com CFG_ESCRITA a
    cada 10 ms 71,6 %, e 65,1 % depois de encurtar a linha de log de cada resposta (T_LED de 15,7 para 9,3 %; DEC-49). A
    tcpip pesa 19 a 21 % em EVENTO porque, no loopback, processa o envio e também a recepção de cada pacote.
  - R máximos: T_PROC 0,178 ms (prazo 0,200; a fórmula com o C medido dá 0,195 e conta as interrupções duas vezes;
    DEC-47); T_PER 1,027 ms com T_normal 1 ms, com o prazo D_PER = 100 - T_normal (DEC-48); T_TX 2,85 ms por pacote; T_CFG
    6,64 ms; T_LED 77,6 ms. `esp_timer` e `sys_evt`: 0,00 %.
  - Formato novo do log de respostas: `CFG <id> ACK|NACK [causa] v<versao> [apl]` e `NVS v<versao> gravada`.
  - Falta: rádio transmitindo (wifi, ISR_WIFI, T_TX), 2 destinos, B e as ISRs separadas (PA-05, PA-07, PA-08).
  - `main.pdf` recompilado com as fontes da branch (3 passadas de `pdflatex`, sem erro nem referência indefinida).
- Etapa 2B da troca para a USB (03/12/2026; `docs/plano_agentes_serial.md`), em `ae0a50a`:
  - K = 2000/150 (burden da placa produzida, DEC-54): `K_Q16` = 5/6 * 65536 = 54613 (erro -6,1e-6). O mock gera
    2,12 Vpp no barramento a 10 A. Maior corrente da cadeia: 65535 * 5/6 * 2 = 109.225 mA (antes 91.021); maior MED_EVENTO
    do serializador: 663 B + \n (antes 636), dentro dos 709 B que a USB sustenta a 1280 linhas/s (teste novo).
  - Saíram `mu_rede`, o servidor TCP, `mu_teste_rede` (o `!teste_instantaneo` foi para `mu_bancada.c`), `wifi_local.h`,
    `sdkconfig.final`, a partição grande (o binário caiu de mais de 1 MB para 234 KB) e `destinos` (ignorado numa
    CFG_ESCRITA). Comandos '!' retirados: `!rede_cair`, `!rede_voltar`, `!teste_rede`, `!rajada_tcp` e `!pacote` (toda
    telemetria já sai na USB). O log de `!teste_instantaneo` passou de `teste_rede: ...` a `teste: ...`, e a linha de
    estatística troca "enviados, falhas de envio; rede" por "USB: escritos, recusados, linhas de texto perdidas".
  - Mudança no NVS: o registro perdeu `destinos` e mudou de tamanho. Um registro gravado antes de 03/12/2026 é lido
    como corrompido (RE-02, MU em ERRO); apagar com `!apagar_nvs`.
  - Console na USB Serial/JTAG (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG`), só para o boot. Prioridades das tarefas sem
    mudança; o `!tarefas` não lista wifi, tiT nem sys_evt.
  - Na WeAct, com o mock (`test/registro_weact_usb_20261203.txt`): o boot e o log saem na USB entre a telemetria, e
    cerca de 13 mil linhas foram classificadas pelo contrato sem nenhuma inválida. EVENTO a 1280 linhas/s com leitor:
    MED_EVENTO a cada 732 a 816 us, T_PROC C/R máx 154/165 us, T_TX 53 us, CPU 20,2 % (antes, com a pilha de rede no
    loopback, 37 a 47 %). 12 s sem leitor em EVENTO: sem reinício nem bloqueio, T_PROC C/R 159/164 us, 746 a 819 us
    entre MED_EVENTO, e o salto de sequência igual ao aumento de `pacotesDescartados` (28131 − 12751 − 1 = 15.379). Na
    volta, chegaram primeiro 13 linhas velhas do anel do driver (o contrato estimava 12). Boot sem leitor: T04 aos
    434 ms, como com leitor (antes 1044 ms, com a pilha de rede subindo).
  - **Achado:** abrir a porta com DTR e RTS em falso antes do `open` (como `ensaios_bancada.abrir()` e o §1 do
    contrato) reinicia a MU a cada abertura. O kernel levanta DTR e RTS no `open`, e o pyserial baixa DTR antes de RTS;
    DTR = 0 com RTS = 1 é o pedido de reinício da USB Serial/JTAG. Abrir com o padrão e baixar RTS antes de DTR não
    reinicia (4 aberturas, 0 boots). O reinício por software (`!reiniciar`) não derruba a porta. **Decisão do usuário
    (03/12/2026): opção (a)**, abrir com o padrão e baixar RTS antes de DTR; o §1 do contrato fica com a sessão 2A, e
    `ponte.py` e `ensaios_bancada.py` com a 2C. O firmware não muda.
  - Não medido (etapa 3): ISR da USB isolada, latência até o notebook (RD-09), RTA completa, ensaios longos, carga de CFG
    e rajada pela USB, e o caminho de reinício (PL-02) com a USB.
  - `ferramentas/rastreabilidade.py` lê `mu_teste_rede.c`, que saiu, e quebra; `RASTREABILIDADE.md` foi editado à mão
    (ver a nota no topo dele). As duas coisas ficam com quem cuida de `ferramentas/`. Resolvido na etapa 3: o script
    roda com o TR-01 mesclado, e a matriz voltou a ser gerada por ele.
- Etapa 3 (integração, 03/12/2026; master com 2A, 2B e 2C; firmware de `c897afe`, mock, gravado na WeAct; ponte e
  receptor em localhost, sem o switch). Testes do host 130/130, `test_ponte.py` 6/6, mock e ADC real compilam sem aviso.
  Registros: `ferramentas/registros/20261203_115443_*` (bateria e relatórios da ponte) e `20261203_121444_ponte_parada_*`.
  - RD-04: MED_EVENTO máx 851 us (`eventos`), 847 us (`carga_cfg`, 1001 ACK), 836 us (`latencia`); 0 falha de fila.
    RD-05 (10 min, T_normal 90 ms): máx 90,057 ms. RE-05: 35,9 a 55,5 ms em 60 rodadas (limite 60 ms). Tudo pela
    estatística do firmware; o analisador lógico ainda não foi usado.
  - RTA sem a pilha de rede (`rta`, U = 100 % - IDLE): NORMAL 50 ms 6,2 %; NORMAL 1 ms 15,3 %; EVENTO 20,2 %; EVENTO com
    CFG_ESCRITA a cada 10 ms 26,6 % (antes 65,1 % com a rede no loopback). R_PROC 0,176 ms (prazo 0,200), T_PER 0,164 ms,
    T_TX 0,198 ms (com preempções), T_CFG 0,78 ms, T_LED 2,19 ms. A ISR da USB não aparece separada: o FreeRTOS soma o
    tempo dela à tarefa interrompida, e ela já está no U total.
  - Watchdog (`falhas`, `!travar` em T_CFG): reinício 0,945 s depois do comando (antes 1,33 s, com o pânico escrito na
    UART). Como T_LED alimenta a cada 100 ms, o reinício vem 0,9 a 1,0 s depois do travamento: fora do "1 a 2 s" de
    RA-01. **Decisão do usuário (03/12/2026): critério de 0,9 a 2 s**, com o prazo do watchdog mantido em 1 s; o
    firmware não muda. A mudança no TR-01 (RA-01, critério de aceitação; nova DEC) foi apontada e ainda não aplicada.
  - RD-09 e D3 (`latencia`, 20 degraus). Relógio da MU situado pelo RTT dos comandos: t0 - tr ≤ θ ≤ t3 - tr, com 10
    sondas FIM_EVENTO (NACK) antes de cada degrau; incerteza 0,79 a 1,09 ms; RTT 0,82 a 1,80 ms; deriva +47 ppm.
    Do quadro que confirmou o disparo ao receptor: ≤ 2,206 ms (o RD-09 conta da fila, que vem depois, então o número
    está a favor da segurança). Partes: MU ≤ R_PROC 0,169 + T_TX 0,202 = 0,371 ms; ponte (serial → sendto) ≤ 0,393 ms,
    0 acima de 1 ms em 116 janelas de 10 s; USB e Linux, o resto: de 1,153 - 0,371 - 0,393 = 0,389 ms a 2,206 ms.
    Do comando ao quadro que confirmou (mock, degrau de 100 %): 2,4 a 6,9 ms, mais até 0,781 ms do quadro em que o mock
    aplica o degrau; degrau → receptor ≤ 6,904 + 0,781 + 2,206 ≈ 9,66 ms no pior degrau (medido 9,663; orçamento 18 ms).
    No resto do evento, quadro → receptor chegou a 5,4 ms (teto; a ponte não passou de 0,393 ms, então o atraso é na
    USB ou no escalonamento do Linux). Falta: o switch com o receptor noutro PC.
  - RE-13, RA-02, RA-03 (`ponte_parada`, que sobe e para a própria ponte): 5 faltas de 30 s em NORMAL, Δsequencia 602 =
    esperado pela duração, estado mantido; 1 falta de 10 s em EVENTO, Δsequencia 12.862 contra 12.874 pela hora do PC
    (os 12 pacotes velhos do anel do driver atrasam o 1º novo). 1º pacote 41 a 47 ms depois de a ponte subir. Pacotes
    velhos antes do 1º novo: 21 a 25 em NORMAL, 12 em EVENTO. Linhas perdidas na reabertura: 1 a 3 em NORMAL e 7 em
    EVENTO (o aceito eram 1 a 5). Do reinício ao fim: Δsequencia 27.915 = 12.181 recebidos + 15.717 descartados + 17
    perdidos na fronteira.
  - Decisões do usuário sobre as mudanças no TR-01 (03/12/2026): RD-09 fica em 6 ms; aplicados o critério de RE-13
    (primeiro pacote novo, timestamps da MU) e a Tabela de tarefas e a RTA com a USB (sem `esp_timer` e `sys_evt`,
    que não existem mais; PA-07 encerrada; DEC-47 com 0,176 ms). Ainda não aplicado: o critério de 0,9 a 2 s do RA-01.
  - PA-05, linha de 664 B (`firmware/spike_usb/RESULTADO.md`, etapa 3): sem recusa sozinha ou com log; com 100 linhas/s
    de 1024 B no sentido contrário (PR-07), 0,15 % a 0,91 % recusadas e contadas. Aceito pelo usuário e registrado no
    PR-13 (opção a, 03/12/2026): só acima de 100 A, coincidindo com esse tráfego.
  - Switch (registro `20261203_152717_switch_*`): notebook 192.168.10.1 pelo adaptador USB-C/Ethernet (100 Mbit/s,
    conexão `sctr-switch` do NetworkManager) e PC Windows 192.168.10.2 (`pc_pet_tv\pet-adm`, Python 3.11) no papel do
    Módulo 2, acessado por SSH com a chave `~/.ssh/sctr_windows` (OpenSSH Server do Windows, início manual; firewall do
    Windows só para 192.168.10.0/24: TCP 22, UDP 5001 e ping). Ping de 560 B: RTT 0,723 / 1,021 / 2,517 ms (mín., média,
    máx.). `latencia` com os dois destinos: quadro → sendto ≤ 1,755 ms; em regime ≤ 3,386 ms; ponte ≤ 0,357 ms.
    RD-09 (da fila à saída do switch) ≤ 1,755 + 2,517 = 4,27 ms, com o RTT inteiro na ida (o único teto que a medição
    garante); com RTT/2, estimativa de ≈ 1,755 + 1,259 = 3,01 ms, que supõe ida e volta iguais. Degrau → saída do
    switch ≤ 8,971 + 2,517 = 11,5 ms (≈ 10,2 ms com RTT/2; orçamento 18 ms). Receptor no
    Windows (`eventos`): 33.343 MED_EVENTO, 0 lacuna, 0 inválido, chegadas a 0,135 a 1,137 ms uma da outra.
  - RE-13 refeito pelo critério aplicado no TR-01 (`ponte_parada` conta pelos timestamps da MU; registro
    `20261203_153622_ponte_parada_*`): NORMAL 602 = 602,0 nas 5 faltas; EVENTO 12.870 contra 12.871,0 (±1). Verificado.
    Perdas na reabertura da porta: 1 a 3 em NORMAL e de novo 7 em EVENTO (o aceito era até 5).
  - Correções da `/code-review high`: os ensaios `latencia` e `ponte_parada` não prendem mais o processo nem deixam a
    ponte com a porta (thread do UDP como daemon, `finally`), `ponte_parada` avisa quando falta telemetria ou descarte,
    `latencia` lê a bancada a cada pedido e só calcula a deriva com mais de um degrau.
  - `receptor_telemetria.py`: tempo de chegada por `perf_counter` (no Windows, `monotonic` anda de 15,6 em 15,6 ms) e
    reinício da MU reconhecido pelo relógio dela voltando mais de 100 ms (antes, cada pacote depois de um `!reiniciar`
    contava como retrocesso).
  - Não medido: o analisador lógico (RD-04, RD-05,
    RI-04) e os ensaios `memoria`, `rajada`, `nvs_rajada` e `recuperar` pela ponte depois do merge.
