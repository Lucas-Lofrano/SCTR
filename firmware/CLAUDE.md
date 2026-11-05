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
  virtual. `mu_maquina` não faz E/S: rede, NVS, GPIO e LED ficam para as tarefas.
- Etapa 5 (pacotes e configuração remota): `mu_pacote` e `mu_telemetria` em `mu_nucleo` (serializador próprio, sem
  malloc nem printf) e `mu_servico` em `mu_protocolo`, o único componente com cJSON. RI-08 a RI-13, RP-01 a RP-07,
  RA-03 e RA-06, 98 testes; mutações que sobreviveram viraram testes.
- O componente `json` saiu do IDF na v6: `mu_protocolo/idf_component.yml` usa `espressif/cjson` do registro, então a
  primeira compilação precisa de rede. `dependencies.lock` é versionado; `managed_components/` não.
- Etapa 6 (tarefas na placa): `mu_placa` com T_PROC, T_PER, T_TX, T_CFG e T_LED nas prioridades do TR-01, ADC mock
  cadenciado por temporizador de 16 MHz (12.500 ticks = 781,25 us), NVS real com CRC, pulsos em GPIO21 e GPIO22, LED
  no GPIO8, botão no GPIO7 pelo tick e watchdog. Ainda não há ADC real, calibração do IDF nem Wi-Fi: T_TX só conta.
- Etapa 7 (Wi-Fi e TCP), em `mu_rede`: estação com IP fixo, sem economia de energia, sem NVS do driver, reconexão sem
  fim; UDP por T_TX; servidor TCP na porta 5000 com 2 conexões, em T_CFG. **Falta o ensaio com roteador**, porque os
  valores de PA-06 ainda não vieram: vão em `components/mu_placa/wifi_local.h` (fora do git; modelo em
  `wifi_local.h.exemplo`). Sem o arquivo, compila em modo de bancada: o rádio procura uma rede que não existe, e a
  telemetria passa por T_TX e lwIP até o loopback.
- Validado sem roteador, pelo loopback (`!teste_rede`): 2 conexões, 3ª recusada, linha picada, linha acima de 1024 bytes,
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
- Com o ADC real, pinos flutuando e rádio procurando rede: T_PROC C/R 115/151 us em EVENTO, até 152/165 us com CFG_ESCRITA a
  cada 10 ms; 859 us entre MED_EVENTO; CPU de 47 % em EVENTO.
- RA-06 (decisão do usuário em 05/11/2026): mantém o limite do TR-01, código 0 ou 4095. Limitação conhecida: pela curva
  deste chip, 3300 mV (limite útil, datasheet v1.5, Tabela 5-6, ATTEN3) é o código 3319 e o código 4095 seria 4068 mV; com o
  grampeamento em 3V3A, o lado de cima pode não ser indicado. Falta confirmar com tensão real. Resolução real: 0,994
  mV/código, ou 11 mA/código (CONTEXTO §6.3.1 diz 9 mA).
- Etapa 10 (lacunas de teste, fuzz, ensaio longo e matriz): `test/rodar_qualidade.sh` (cobertura e UB, com `--linhas` para
  ver o que não executou), `test_fuzz.c` e `ferramentas/rastreabilidade.py`, que gera `RASTREABILIDADE.md` a partir do TR-01.
  A situação na matriz é uma tabela escrita à mão, porque citar um requisito não é verificá-lo: o script só falha quando a
  tabela não bate com o TR-01 ou quando um item "Verificado" ou "Lógica ok" não tem teste nenhum.
- Fuzz (determinístico, xorshift32): cerca de 80 mil mensagens hostis e mais de 2 milhões de quadros na máquina. Com
  `-fsanitize` em modo trap (libasan e libubsan não estão instaladas), achou UB em `(uint32_t)valuedouble` para `idRequisicao`
  e `versaoConfig` fora da faixa, corrigido em `mu_servico.c` (`inteiro_32_bits`; ID inválido dá FORMATO_INVALIDO, eco null).
- `mu_proc_instantaneo` sob preempção real (`preempcao`): 319.040 leituras, 1732 refeitas, 0 fora da faixa.
- `memoria`, 10,1 min na WeAct, com mock e telemetria no loopback: heap livre 243.964 -> 241.240 -> 241.256 bytes (início,
  meio, fim; a queda é só na 1ª metade, e do meio ao fim variou +16 bytes), mínimo 229.124; 0 reinício; 75 eventos, 255 ACK e
  15 ciclos de desabilitar e habilitar. MED_EVENTO máx 852 us em 153.847 pacotes. Dez minutos não provam ausência de vazamento
  lento.
- RD-05 (`--longo periodica_lenta`, 10 min): máx 90,861 ms com T_normal = 90 ms (limite 100 ms), só pela estatística do
  firmware. Faltam o analisador lógico em GPIO22 e o rádio transmitindo.
- RE-01 (`inicializacao`, 5 reinícios por firmware): T04 no log da MU em 1044 a 1052 ms com o mock e 1017 a 1018 ms com o ADC
  real; no PC, desde a ordem de reinício, até 1,714 s e 1,366 s (teto, limite 2 s).
- Para ler as medições: sem `wifi_local.h`, `rede sim` no log é valor forçado (modo de bancada) e a telemetria vai pelo
  loopback; nenhum pacote passou pelo rádio. Um `!estat` logo depois do relatório periódico fecha uma janela de só 100 ms, e a
  CPU dessa janela (43 a 44 %) não é o uso em regime (11,6 %).
- O driver do ADC guarda um mutex tomado em `adc_continuous_start`: só T_PROC pode chamar `adc_continuous_stop`.
- Entrada de bancada (`CONFIG_MU_BANCADA_SERIAL`, desligar no firmware final por RR-02): T_CFG lê a serial USB, com
  injeção de falhas iniciada por '!'. Ensaios: `firmware/modulo1/ferramentas/ensaios_bancada.py`. Receptor no PC, para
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
  ativa na UART em T_LED. Sem pacote saindo pelo rádio.
- Não usar `uxTaskGetSystemState` no ciclo normal: ela suspende o escalonador e levou o intervalo entre MED_EVENTO a
  1368 us. Fica só no comando `!tarefas`. Também não responder por stdout: a UART a 115200 baud faz espera ativa.
- Sem verificação ainda: largura dos pulsos, cor do LED e botão (precisam de instrumento ou de olhar a placa); RD-05
  por 10 min; `mu_proc_instantaneo` sob preempção, verificado só indiretamente; pino de teste de RD-01 e VT-03(e), que
  o TR-01 não define.
- RP-04 (decisão do usuário em 04/11/2026): a resposta sai antes da gravação, sempre com `persistida` = falso na
  primeira vez; a retransmissão da mesma versão confirma com verdadeiro. A gravação leva 2,6 ms, e até 19,7 ms quando a
  página da NVS vira (22,3 ms com a pilha de rede ativa); T_CFG até a resposta: 794 us. Em DESABILITADO, a habilitação só vale depois de gravada, porque
  depois de T05 RP-06 não permite mais gravar.
- T04 e T05 iniciam T_PER: o primeiro MED_PERIODICA sai na transição. RE-05 medido da resposta ao 1º pacote: 35,7 a
  38,1 ms em 60 tentativas fora de fase; pior caso calculado 19,7 + 33,6 + 0,1 = 53,4 ms. Atende T_normal + 34 ms sempre
  com T_normal >= 20 ms, mas não com T_normal < 4 ms, nem de 4 a 19 ms quando a página vira.
- Interpretações aceitas com a aprovação da etapa 4: RF-08 exige a mesma fase nas duas avaliações; o quadro de T08
  ainda publica (RF-09); comandos em INICIALIZACAO recebem NACK `ESTADO_INVALIDO`; habilitado = falso com ACK em NORMAL
  e evento começando antes do quadro de aplicação vale ao fim do evento.
- Interpretações da etapa 5, a confirmar: `destinos` é lista de textos "a.b.c.d:porta"; em ERRO, `iref` também sai com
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
  sem pacote pelo rádio; registros em `ferramentas/registros/`):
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
    aceita a opção; a vaga liberada precisa do roteador.
  - PL-03 (DEC-46): confirmado na placa (`rajada`: watchdog 0,92 s depois do início). Eram três causas: T_CFG sem pausa
    numa rajada (agora 10 ms a cada 10 linhas seguidas), T_LED preso no laço de registros (agora no máximo 32 por ciclo) e
    T_LED sem bloquear com o ciclo acima de 100 ms (agora ao menos 10 ms), deixando a tarefa ociosa sem alimentar o
    watchdog. Depois: 30 s de rajada sem reinício, MED_PERIODICA máx 50,7 ms.
  - Ordem do log: T_LED lê uma fila de transições da máquina (uma por escritor). `ordem`: antes, 16 de 80 linhas com o
    estado errado e 32 fora de ordem; depois, 0 e 0.
  - CS-01: `!` só pela serial (`rede_loopback`: antes FALHOU, depois ok). CS-02: `sdkconfig.final`, que exige `wifi_local.h`;
    imagem conferida com `nm` e `strings` numa cópia fora do repositório, sem gravar na placa.
  - MX-07: registros no git (exceção no `.gitignore` da raiz). Critérios automáticos por ensaio ainda pendentes.
  - Bateria completa em `08cf464`: T_PROC C/R até 158/166 us em EVENTO e 154/178 us com CFG_ESCRITA a cada 10 ms (prazo 200 us;
    antes 165/170); MED_EVENTO máx 857 us; T_CFG até 6,1 ms a 100 mensagens/s; RE-05 36,1 a 54,6 ms; RD-05 máx 90,760 ms; T11
    a 5,4 ms; watchdog 2,334 − 1,000 = 1,334 s; T04 em 1043 a 1045 ms; `recuperar` 20 de 20.
- Mudanças no TR-01 apontadas nas etapas: aplicadas em 05/11/2026 a pedido do usuário (commit `33f5335`): `[espidf]` v6.1,
  Vmid no GPIO3, PA-10, RE-01 (196 amostras por fase), RE-05 (60 ms), RD-03(b), RF-07(b), RR-08, DEC-35, PA-07/PR-06 e o
  formato de `destinos`. A Tabela de tarefas e a RTA foram refeitas depois (commit `66d86dd`, DEC-47 a DEC-49). Ainda não
  aplicada: nenhuma. O Vmid no GPIO3 saiu também de `docs/CONTEXTO_PROJETO.md` (commit `5b4eb72`), a pedido do usuário.
- RTA com os tempos medidos (ensaio `rta`, 05/11/2026; ADC simulado, telemetria no loopback, rádio sem transmitir).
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
