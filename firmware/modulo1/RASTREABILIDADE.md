# Rastreabilidade do firmware do Módulo 1

Gerado por `ferramentas/rastreabilidade.py` a partir do TR-01 (`latex/secoes/04_requisitos.tex`). Não editar à mão.

**Exceção, 03/12/2026 (sessão 2B, troca do Wi-Fi pela USB):** as linhas abaixo foram editadas à mão, segundo a lista
aprovada `docs/mudancas_tr01_serial.md`, porque o `.tex` está sendo reescrito em paralelo (RD-09 novo, RS-03 e RS-04
retirados) e porque o script lia `mu_teste_rede.c`, que saiu. Antes de gerar de novo, a tabela `SITUACAO` do script
precisa receber estas mudanças. O que foi medido com a pilha de rede está marcado como "perdeu validade".

Citar um requisito num teste não é verificá-lo: a coluna **Situação** é uma avaliação, e **Falta** diz o que ainda
precisa acontecer para o critério do TR-01 ser cumprido.

| Situação | Significado | Requisitos | Só *Must* |
|---|---|---:|---:|
| Verificado | O critério do TR-01 foi cumprido no firmware, no PC ou na placa | 10 | 9 |
| Lógica ok | A lógica passa, mas o critério pede sinal real, rede ou instrumento | 42 | 41 |
| Ressalva | Há um problema conhecido no critério, no texto ou na configuração | 1 | 0 |
| Inspeção | O método do TR-01 é inspeção, e cabe ao autor fazê-la | 7 | 7 |
| Só código | O código existe, mas nenhum teste nem ensaio o exercita | 6 | 4 |
| Hardware | Depende da PCB; não há o que testar no firmware | 11 | 7 |
| Retirado | Retirado do TR-01 pela lista aprovada; ID mantido | 2 | 2 |

Total: 79 requisitos (78 do TR-01 de 05/11/2026 e o RD-09 novo).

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
| RE-04 | M | T – VT-11, VT-12 | Lógica ok | `t04_inicializacao_para_normal` | – | VT-11 e VT-12 com a ponte parada. Na WeAct, boot sem leitor na USB: T04 aos 434 ms, como com leitor |
| RE-05 | M | T – VT-07 | Lógica ok | `habilitar_depois_de_gravar`, `pausa_de_gravacao`, `t05_t06` | `habilitacao` | VT-07 pela ponte. Os 36,1 a 54,6 ms (limite 60 ms) foram medidos com a pilha de rede ativa: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RE-06 | M | T – VT-07 | Lógica ok | `desabilitar_antes_de_t05`, `t05_t06` | `nvs` | VT-07: conferir pacotes no receptor |
| RE-07 | M | T – VT-05 | Lógica ok | `disparo_e_primeiro_pacote`, `evento_completo` | `eventos` | VT-05 com sinal |
| RE-08 | M | T – VT-06 | Lógica ok | `desabilitar_corrida_com_evento`, `evento_so_acaba_por_t08_ou_t09`, `fim_evento` | `eventos` | VT-06 com sinal |
| RE-09 | M | T – VT-07 | Lógica ok | `config_desabilitar_em_evento`, `desabilitar_com_t07_no_atendimento`, `desabilitar_com_t08_no_atendimento`, `desabilitar_em_evento` | – | VT-07 pela ponte, com a cadência medida |
| RE-10 | M | T – VT-11 | Verificado | `decodificar_invalido`, `falha_estouro`, `falha_sem_quadro`, `t11`, `t11_de_ponta_a_ponta` | `falhas` | – |
| RE-11 | M | T – VT-11 | Verificado | `periodica_em_erro`, `t11` | `falhas` | – |
| RE-12 | M | T – VT-11 | Lógica ok | `comando_recuperar`, `reparo_da_configuracao_em_erro`, `t12` | `falhas`, `recuperar`, `reparo_nvs` | NP-01 resolvido (DEC-43, ensaio reparo_nvs); falta RECUPERAR pelo TCP da ponte, com o ACK no cliente (VT-11) |
| RE-13 | M | T – VT-12 | Lógica ok | `descarte_consome_sequencia` | `registro_weact_usb_20261203` | VT-12: parar a ponte por 30 s, com o receptor. Na WeAct, 12 s sem leitor em EVENTO: sem reinício nem bloqueio, e o salto de sequência igual ao aumento de pacotesDescartados (15.379) |
| RD-01 | M | T – VT-03 | Lógica ok | – | `adc_taxa` | VT-03(e): medir com instrumento. O TR-01 não define o pino de teste |
| RD-02 | M | A; T – VT-03 | Lógica ok | `fir_resposta_calculada` | – | VT-03: 600 Hz e 3500 Hz, medidos |
| RD-03 | M | A; T – VT-05 | Lógica ok | `degrau_no_rms_rapido`, `latencia_no_pior_caso` | – | VT-05 com sinal, degraus em cerca de 1,015 L, e (a) refeita com os tempos de VT-08 |
| RD-04 | M | A; T – VT-05 | Lógica ok | `evento_completo`, `intervalos` | `carga_cfg`, `eventos` | VT-05 com o analisador lógico. Na WeAct, com a USB a 1280 linhas/s (mock): 732 a 819 us, com e sem leitor. Os 840 a 857 us anteriores tinham a pilha de rede: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
| RD-05 | M | A; T – VT-04 | Lógica ok | – | `periodica_lenta` | VT-04 com a USB transmitindo e o analisador lógico |
| RD-06 | S | T – VT-08 | Só código | – | – | VT-08 pela ponte; o receptor calcula as 4 estatísticas, sem relatório ainda |
| RD-07 | M | A; T – VT-08 | Lógica ok | – | `eventos`, `rta` | VT-08 com a USB (T_TX, ISR_USB, T_CFG). A RTA do ensaio rta (U máx 65,1 %, R_PROC 0,178 ms) tinha a pilha de rede no loopback: perdeu validade em 03/12/2026 (Wi-Fi retirado). Na WeAct, EVENTO com a USB a 1280 linhas/s: T_PROC C/R 154/165 us, CPU 20,2 % |
| RD-08 | C | A | Verificado | `desvio_entre_fases` | – | Análise: padrão A, B, C em mu_fonte_adc_real.c; o teste do PC cobre o mock |
| RD-09 | M | T – VT-05, VT-08 | Só código | – | – | Novo (lista T10; DEC-53): até 6 ms do enfileiramento à saída no notebook. Na MU, T_TX escreve sem esperar (C máx 59 us); a medição é da etapa 3 |
| RI-01 | M | I; T – VT-09 | Hardware | `fundo_de_escala_nao_satura` | – | Esquemático e VT-09 |
| RI-02 | M | I; D – VT-01 | Hardware | – | – | Jumpers da PCB |
| RI-03 | M | T – VT-03 | Hardware | – | – | Entrada de teste da PCB, VT-03 |
| RI-04 | M | I; D – VT-04, VT-05 | Só código | – | – | Medir a largura dos pulsos em GPIO21 e GPIO22, nos pinos da WeAct (J7 retirado), no osciloscópio |
| RI-05 | M | D – VT-11; T – VT-04, VT-05 | Lógica ok | `fila_de_transicoes`, `intervalos`, `registros_para_o_log` | `eventos`, `ordem`, `recuperar` | Log pela USB (J8 retirado; DEC-55): na WeAct, boot e log entre a telemetria, 0 linha estragada. Falta cruzar com o analisador lógico (VT-04, VT-05) |
| RI-06 | M | I; D – VT-12 | Lógica ok | – | `registro_weact_usb_20261203` | Agora é a ligação pela USB (lista T20). VT-04 e VT-05 com a ponte. Na WeAct, cerca de 13 mil linhas classificadas pelo contrato sem erro |
| RI-07 | M | T – VT-04, VT-07 | Só código | – | – | O UDP e os destinos são da ponte (DEC-52); a MU escreve cada pacote uma vez. VT-04 pela ponte. `!teste_rede` e `rede_loopback`: perdeu validade em 03/12/2026 (Wi-Fi retirado) |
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
| RS-03 | M | I; T – VT-10 | Retirado | – | – | Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30) |
| RS-04 | M | T – VT-10 | Retirado | – | – | Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30) |
| RS-05 | M | A; T – VT-03 | Hardware | – | – | VT-03 |
| RS-06 | S | I | Hardware | – | – | Procedimento |
| RA-01 | M | T – VT-12 | Verificado | `causa_de_reinicio` | `falhas`, `rajada` | – |
| RA-02 | M | T – VT-12 | Só código | – | – | VT-12: ponte reiniciada 5 vezes, 1º MED_* em até 1 s (lista T31). Na WeAct, a transmissão voltou sozinha ao reabrir a porta. Abrir com DTR e RTS em falso antes do open reinicia a MU |
| RA-03 | M | T – VT-12 | Lógica ok | `descarte_consome_sequencia` | `registro_weact_usb_20261203` | VT-12 pelo receptor. Na WeAct, a recusa da USB é descartada e contada em pacotesDescartados (15.379 em 12 s) |
| RA-04 | S | T – VT-02, VT-09 | Hardware | `rms_periodico` | – | VT-02 e VT-09: exatidão só com sinal e calibração |
| RA-05 | S | I | Hardware | – | – | Burden na PCB; os parâmetros remotos já atendem |
| RA-06 | C | T – VT-02 | Ressalva | `acima_do_fundo_de_escala_satura`, `saturacao_nao_estoura`, `saturado`, `saturado_respeita_a_janela` | – | Limite de código 0 ou 4095: pela curva, 3300 mV é o código 3319, e o lado de cima pode não indicar |
