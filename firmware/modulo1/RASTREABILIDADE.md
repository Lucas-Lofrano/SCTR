# Rastreabilidade do firmware do Módulo 1

Gerado por `ferramentas/rastreabilidade.py` a partir do TR-01 (`latex/secoes/04_requisitos.tex`). Não editar à mão.

Citar um requisito num teste não é verificá-lo: a coluna **Situação** é uma avaliação, e **Falta** diz o que ainda
precisa acontecer para o critério do TR-01 ser cumprido.

| Situação | Significado | Requisitos | Só *Must* |
|---|---|---:|---:|
| Verificado | O critério do TR-01 foi cumprido no firmware, no PC ou na placa | 12 | 11 |
| Lógica ok | A lógica passa, mas o critério pede sinal real, rede ou instrumento | 41 | 40 |
| Ressalva | Há um problema conhecido no critério, no texto ou na configuração | 2 | 1 |
| Inspeção | O método do TR-01 é inspeção, e cabe ao autor fazê-la | 7 | 7 |
| Só código | O código existe, mas nenhum teste nem ensaio o exercita | 4 | 2 |
| Hardware | Depende da PCB; não há o que testar no firmware | 11 | 7 |
| Retirado | Retirado do TR-01 pela lista aprovada; ID mantido | 2 | 0 |

Total: 79 requisitos.

| ID | P | Método (TR-01) | Situação | Testes no PC | Ensaios na placa | Falta |
|---|---|---|---|---|---|---|
| RF-01 | M | T – VT-01 | Lógica ok | `decodificar_desalinhado`, `decodificar_em_ordem`, `fases_identificadas` | – | VT-01: 3 sinais de amplitudes distintas, com permutação |
| RF-02 | M | I; T – VT-02 | Lógica ok | `constante_de_tempo_do_offset`, `offset_sem_corrente`, `rms_com_vmid_desviado` | – | VT-02 sem corrente, com o ruído real |
| RF-03 | M | I, A; T – VT-03 | Lógica ok | `fir_coeficientes` | – | VT-03: resposta medida |
| RF-04 | M | I; T – VT-02 | Lógica ok | `trocar_janela_sem_reaquecer` | – | VT-02: troca de N em regime, com sinal |
| RF-05 | M | T – VT-02 | Lógica ok | `habilitar_depois_de_gravar`, `rms_periodico` | – | VT-02: 1, 5 e 10 A, com referência |
| RF-06 | M | T – VT-05, VT-08 | Lógica ok | `rms_rapido_a_cada_quadro`, `taxa_de_quadros_em_60_s` | – | VT-05 e VT-08, com sinal |
| RF-07 | M | T – VT-06; teste unitário | Lógica ok | `alpha`, `avaliacao_isolada`, `evento_publica_e_congela`, `latencia_no_pior_caso`, `referencia_constante_de_tempo` | – | VT-06 com sinal; o texto de (b) já conta do RMS rápido acomodado |
| RF-08 | M | T – VT-06; teste unitário | Lógica ok | `avaliacao_isolada`, `confirmacao_na_mesma_fase` | – | VT-06: degraus reais de 0,9 L e 1,1 L |
| RF-09 | M | T – VT-06 | Lógica ok | `periodica_depois_de_t08`, `retorno_por_t_clear`, `t_clear_reinicia` | `eventos` | VT-06 com sinal |
| RF-10 | M | T – VT-06 | Lógica ok | `comando_fim_evento`, `fim_evento`, `fim_evento_com_perturbacao_mantida` | – | VT-06 pela ponte |
| RF-11 | M | I | Inspeção | `evento_campos_e_continuidade` | – | Conferido por teste que os pacotes não têm classificação |
| RF-12 | M | T – VT-04, VT-11 | Lógica ok | `estados_que_nao_publicam_periodico` | `periodica_lenta` | VT-04 e VT-11 pelo receptor, através da ponte |
| RF-13 | M | T – VT-05 | Lógica ok | `evento_campos_e_continuidade`, `evento_completo`, `evento_publica_e_congela` | `eventos` | VT-05 com sinal, pela ponte |
| RF-14 | M | T – VT-06 | Lógica ok | `fases_acumuladas_e_ativas` | – | VT-06 com degrau em duas fases |
| RF-15 | C | D – VT-05 | Lógica ok | `botao`, `comando_degrau`, `degrau_em_uma_fase` | – | VT-05: observar GPIO3 e o botão com instrumento |
| RF-16 | S | D – VT-11 | Só código | – | – | VT-11: conferir as cores e os 100 ms olhando a placa |
| RE-01 | M | T – VT-11 | Verificado | `128_quadros_em_100_ms`, `buffers_completam_em_66_quadros`, `inicializacao_de_ponta_a_ponta`, `inicializacao_espera_buffers`, `t04_inicializacao_para_normal` | `inicializacao` | – |
| RE-02 | M | T – VT-11 | Lógica ok | `carregar_configuracao`, `reparo_da_configuracao_em_erro`, `t02_configuracao_invalida`, `t02_de_ponta_a_ponta`, `t02_falha_de_adc` | `falhas`, `reparo_nvs` | VT-11: as 5 repetições de cada caso |
| RE-03 | M | T – VT-11 | Verificado | `carregar_configuracao`, `t03_inicializacao_para_desabilitado` | `nvs` | – |
| RE-04 | M | T – VT-11, VT-12 | Lógica ok | `t04_inicializacao_para_normal` | – | VT-11 e VT-12 com a ponte parada. Na WeAct, boot sem leitor na USB: T04 aos 434 ms, como com leitor; ponte_parada: estado mantido nas 6 faltas |
| RE-05 | M | T – VT-07 | Lógica ok | `habilitar_depois_de_gravar`, `pausa_de_gravacao`, `t05_t06` | `habilitacao` | VT-07 pela ponte: 35,9 a 55,5 ms em 60 rodadas (limite 60 ms; bateria de 03/12/2026 pela ponte, mock). Falta o receptor confirmar o 1º MED_PERIODICA |
| RE-06 | M | T – VT-07 | Lógica ok | `desabilitar_antes_de_t05`, `t05_t06` | `nvs` | VT-07: conferir pacotes no receptor |
| RE-07 | M | T – VT-05 | Lógica ok | `disparo_e_primeiro_pacote`, `evento_completo` | `eventos` | VT-05 com sinal |
| RE-08 | M | T – VT-06 | Lógica ok | `desabilitar_corrida_com_evento`, `evento_so_acaba_por_t08_ou_t09`, `fim_evento` | `eventos` | VT-06 com sinal |
| RE-09 | M | T – VT-07 | Lógica ok | `config_desabilitar_em_evento`, `desabilitar_com_t07_no_atendimento`, `desabilitar_com_t08_no_atendimento`, `desabilitar_em_evento` | – | VT-07 pela ponte, com a cadência medida |
| RE-10 | M | T – VT-11 | Verificado | `decodificar_invalido`, `falha_estouro`, `falha_sem_quadro`, `t11`, `t11_de_ponta_a_ponta` | `falhas` | – |
| RE-11 | M | T – VT-11 | Verificado | `periodica_em_erro`, `t11` | `falhas` | – |
| RE-12 | M | T – VT-11 | Lógica ok | `comando_recuperar`, `reparo_da_configuracao_em_erro`, `t12` | `falhas`, `recuperar`, `reparo_nvs` | NP-01 resolvido (DEC-43, ensaio reparo_nvs); falta RECUPERAR pelo TCP da ponte, com o ACK no cliente (VT-11) |
| RE-13 | M | T – VT-12 | Ressalva | `descarte_consome_sequencia` | `ponte_parada`, `registro_weact_usb_20261203` | ponte_parada (VT-12): 5 faltas de 30 s em NORMAL, Δsequencia 602 = esperado, estado mantido. Mas o 1º pacote depois da reabertura é velho (21 a 25 do anel do driver), 1 a 7 linhas se perdem na reabertura, e em EVENTO a conta pela hora do PC erra 12 pacotes: o critério de ±1 pacote precisa contar do 1º pacote novo, com os timestamps da MU |
| RD-01 | M | T – VT-03 | Lógica ok | – | `adc_taxa` | VT-03(e): medir com instrumento. O TR-01 não define o pino de teste |
| RD-02 | M | A; T – VT-03 | Lógica ok | `fir_resposta_calculada` | – | VT-03: 600 Hz e 3500 Hz, medidos |
| RD-03 | M | A; T – VT-05 | Lógica ok | `degrau_no_rms_rapido`, `latencia_no_pior_caso` | – | VT-05 com sinal, degraus em cerca de 1,015 L, e (a) refeita com os tempos de VT-08 |
| RD-04 | M | A; T – VT-05 | Lógica ok | `evento_completo`, `intervalos` | `carga_cfg`, `eventos` | VT-05 com o analisador lógico. Pela estatística do firmware (bateria de 03/12/2026 pela ponte, mock): máx 851 us em eventos, 847 us em carga_cfg, 836 us em latencia, 0 falha de fila |
| RD-05 | M | A; T – VT-04 | Lógica ok | – | `periodica_lenta` | VT-04 com o analisador lógico. Pela estatística do firmware, 10 min com T_normal = 90 ms e a USB transmitindo: máx 90,057 ms (bateria de 03/12/2026 pela ponte, mock) |
| RD-06 | S | T – VT-08 | Só código | – | – | VT-08 pela ponte; o receptor calcula as 4 estatísticas, sem relatório ainda |
| RD-09 | M | T – VT-05, VT-08 | Verificado | – | `latencia` | latencia pelo switch (20 degraus; destinos no Windows e no notebook): do quadro que confirmou ao sendto ≤ 1,755 ms; do sendto à saída do switch ≤ RTT/2 do ping de 560 B = 2,517 / 2 = 1,259 ms; total ≤ 3,01 ms (limite 6 ms, contado da fila, mantido pelo usuário). Teto pessimista, com todo o RTT na ida: 1,755 + 2,517 = 4,27 ms. Em regime, até 3,386 ms antes do sendto. MU ≤ 0,371 ms, ponte ≤ 0,357 ms, o resto é USB e Linux |
| RD-07 | M | A; T – VT-08 | Lógica ok | – | `eventos`, `rta` | rta (bateria de 03/12/2026 pela ponte, mock): U 6,2 % em NORMAL (50 ms), 15,3 % com T_normal 1 ms, 20,2 % em EVENTO, 26,6 % em EVENTO com CFG a cada 10 ms; R_PROC 0,176 ms, T_TX 0,198 ms, T_CFG 0,78 ms, T_LED 2,19 ms. ISR_USB não sai separada (entra na tarefa interrompida). Falta refazer a Tabela de tarefas e a RTA do TR-01 |
| RD-08 | C | A | Verificado | `desvio_entre_fases` | – | Análise: padrão A, B, C em mu_fonte_adc_real.c; o teste do PC cobre o mock |
| RI-01 | M | I; T – VT-09 | Hardware | `fundo_de_escala_nao_satura` | – | Esquemático e VT-09 |
| RI-02 | M | I; D – VT-01 | Hardware | – | – | Jumpers da PCB |
| RI-03 | M | T – VT-03 | Hardware | – | – | Entrada de teste da PCB, VT-03 |
| RI-04 | M | I; D – VT-04, VT-05 | Só código | – | – | Medir a largura dos pulsos em GPIO21 e GPIO22, nos pinos da WeAct (J7 retirado), no osciloscópio |
| RI-05 | M | D – VT-11; T – VT-04, VT-05 | Lógica ok | `fila_de_transicoes`, `intervalos`, `registros_para_o_log` | `eventos`, `ordem`, `recuperar` | Log pela USB (J8 retirado; DEC-55): na WeAct, boot e log entre a telemetria, 0 linha estragada. Falta cruzar com o analisador lógico (VT-04, VT-05) |
| RI-06 | M | I; T – VT-04, VT-05 | Lógica ok | – | `registro_weact_usb_20261203` | Agora é a ligação pela USB (lista T20). VT-04 e VT-05 com a ponte. Na WeAct, cerca de 13 mil linhas classificadas pelo contrato sem erro |
| RI-07 | M | T – VT-04 | Só código | – | – | O UDP e os destinos são da ponte (DEC-52); a MU escreve cada pacote uma vez. VT-04 pela ponte. `!teste_rede` e `rede_loopback`: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RI-08 | M | T – VT-07 | Lógica ok | `formato_invalido`, `linhas` | `formato` | VT-07 pela ponte: a porta 5000, as 2 conexões e o keepalive (DEC-45) passam a ela. `!teste_rede` e `rede_loopback`: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RI-09 | M | I; T – VT-04, VT-05 | Lógica ok | `descarte_consome_sequencia`, `evento_campos_e_continuidade`, `formato_do_timestamp`, `periodica_campos`, `periodica_depois_de_t08`, `periodica_sem_quadro_novo` | – | VT-04 e VT-05 pelo receptor |
| RI-10 | M | I; T – VT-04 | Lógica ok | `periodica_campos` | – | VT-04 pelo receptor |
| RI-11 | M | I; T – VT-05 | Lógica ok | `evento_campos_e_continuidade`, `evento_reconstroi_a_onda`, `tamanho_maximo_dos_pacotes` | – | VT-05 pelo receptor. A maior linha na USB, 663 B + \n, cabe nos 709 B que a USB sustenta (teste) |
| RI-12 | M | T – VT-06, VT-07 | Lógica ok | `comandos_gerais`, `formato_invalido` | `carga_cfg`, `formato` | VT-06 e VT-07: tempo pela ponte. `!teste_rede`: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RI-13 | M | I; T – VT-07 | Lógica ok | `config_aplicacao`, `config_aplicada_em_erro` | – | VT-07 pelo receptor |
| RP-01 | M | T – VT-07 | Lógica ok | `config_aplicacao` | `carga_cfg` | VT-07: efeito de cada parâmetro nos pacotes, com sinal |
| RP-02 | M | T – VT-07 | Verificado | `config_fora_de_faixa`, `config_parcial_e_atomica` | – | – |
| RP-03 | M | I; T – VT-07 | Lógica ok | `config_alternando_janela`, `config_aplicacao`, `config_na_fronteira_do_quadro`, `ganho_por_fase`, `gerente_de_configuracoes`, `publicar_com_aquisicao_no_meio` | – | VT-07: as 1000 trocas de N na placa, com sinal |
| RP-04 | M | A; T – VT-07 | Lógica ok | `persistencia_so_em_desabilitado` | `carga_cfg`, `nvs_longo`, `nvs_rajada` | VT-07 pela ponte, com os timestamps da MU. Os 29 ms com gravação (limite 35 ms, DEC-44), medidos no PC pela serial, tinham a pilha de rede ativa: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RP-05 | M | T – VT-07 | Verificado | `config_versao`, `persistencia_so_em_desabilitado`, `registros_para_o_log` | `nvs` | – |
| RP-06 | M | T – VT-07, VT-11 | Verificado | `carregar_configuracao`, `desabilitar_antes_de_t05`, `gravacao_com_aquisicao_pausada`, `habilitar_depois_de_gravar`, `pausa_de_gravacao`, `persistencia_com_falha`, `persistencia_so_em_desabilitado`, `registros_para_o_log`, `reparo_da_configuracao_em_erro` | `nvs` | – |
| RP-07 | M | I; T – VT-11 | Verificado | `carregar_configuracao`, `config_padrao`, `limiares` | `nvs` | – |
| RP-08 | M | T – VT-09; teste unitário | Lógica ok | `ganho_por_fase`, `ruido_em_quadratura` | – | (a) VT-09 com sinal; (b) já passa |
| RR-01 | M | I | Inspeção | – | – | – |
| RR-02 | M | I | Inspeção | – | – | Passa a só USB (lista T25). sdkconfig.final saiu; inspecionar a imagem com o ADC real e CONFIG_MU_BANCADA_SERIAL desligado (compila, 03/12/2026) |
| RR-03 | M | I; T – VT-03 | Inspeção | `decodificar_em_ordem` | `adc_taxa` | Taxa conferida com o divisor fracionário, que o driver sozinho não atinge |
| RR-04 | M | I | Hardware | – | – | Esquemático |
| RR-05 | M | I | Inspeção | – | – | Pinos no firmware conferidos, com o GPIO8 (LED) entre os de strapping (lista T27); falta a inspeção do esquemático |
| RR-06 | S | I | Hardware | – | – | Layout |
| RR-07 | M | I | Inspeção | – | – | Drivers: ADC contínuo, USB Serial/JTAG, NVS e watchdog (lista T29) |
| RR-08 | M | I | Inspeção | – | – | Inspecionar sdkconfig e mapa de ligação; PL-07: ulTaskNotifyTake na flash (mu_rede_conectada saiu) |
| RS-01 | M | I | Hardware | – | – | Esquemático |
| RS-02 | M | I | Hardware | – | – | Esquemático e procedimento |
| RS-03 | – | – | Retirado | – | – | Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30) |
| RS-04 | – | – | Retirado | – | – | Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30) |
| RS-05 | M | A; T – VT-03 | Hardware | – | – | VT-03 |
| RS-06 | S | I | Hardware | – | – | Procedimento |
| RA-01 | M | T – VT-12 | Verificado | `causa_de_reinicio` | `falhas`, `rajada` | falhas: do !travar ao reinício 0,945 s, com a causa no log e em causaReinicio. T_LED alimenta a cada 100 ms, então o reinício vem 0,9 a 1,0 s depois do travamento: critério de 0,9 a 2 s decidido pelo usuário em 03/12/2026, ainda não aplicado no TR-01 (que diz 1 a 2 s) |
| RA-02 | M | T – VT-12 | Verificado | – | `ponte_parada` | ponte_parada: 5 reaberturas em NORMAL e 1 em EVENTO, 1º pacote 41 a 47 ms depois de a ponte subir (limite 1 s) |
| RA-03 | M | T – VT-12 | Lógica ok | `descarte_consome_sequencia` | `ponte_parada`, `registro_weact_usb_20261203` | ponte_parada: Δsequencia 27.915 = recebidos 12.181 + ΔpacotesDescartados 15.717 + 17 perdidos na fronteira das reaberturas (1 a 7 por reabertura, aceitas pelo usuário até 5), que o receptor não distingue de perda na rede |
| RA-04 | S | T – VT-02, VT-09 | Hardware | `rms_periodico` | – | VT-02 e VT-09: exatidão só com sinal e calibração |
| RA-05 | S | I | Hardware | – | – | Burden na PCB; os parâmetros remotos já atendem |
| RA-06 | C | T – VT-02 | Ressalva | `acima_do_fundo_de_escala_satura`, `saturacao_nao_estoura`, `saturado`, `saturado_respeita_a_janela` | – | Limite de código 0 ou 4095: pela curva, 3300 mV é o código 3319, e o lado de cima pode não indicar |
