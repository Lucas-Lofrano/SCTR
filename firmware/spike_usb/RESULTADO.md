# Etapa 0 – vazão da USB Serial/JTAG (ESP32-C6)

Medido em 03/12/2026. WeAct (ESP32-C6FH4 rev. v0.2), ESP-IDF v6.1, 160 MHz, `-O2`, notebook com kernel
7.3.6-200.fc44, ModemManager ativo. Saída bruta da bateria de 60 s: [medicoes.txt](medicoes.txt).

## Conclusão

**Atende**: 1176 linhas/s de 540 B (850 µs) por 60 s, 70.583 linhas, nenhuma perdida, estragada ou recusada.
O teto medido foi de 1684 linhas/s (909 kB/s), **1,45 vez** o pior caso. Não é preciso formato compacto,
protocolo binário, retransmissão nem checksum.

Condição: o log **não** pode sair pelo console secundário (configuração atual do `modulo1`). Ver (b).

## Contas

- Pior caso (RD-04, medido 859 µs): 1 / 0,000859 = 1164 linhas/s.
- 1164 × 540 B = 628,6 kB/s = 5,03 Mbit/s (barramento full-speed: 12 Mbit/s brutos).
- Folga: 909,4 / 628,6 = 1,45. No teto, caberiam linhas de até 909.400 / 1164 = 781 B a 1164 linhas/s.
- Buffer de transmissão de 8192 B: 8192 / 540 = 15 linhas; 8192 / 628,6 kB/s = 13,0 ms de pausa do PC sem recusa.
- 859 µs não foi um período testado; usou-se 850 µs (mais severo).

## Método

`main/main.c`: uma tarefa (prioridade 15), acordada por `esp_timer`, escreve a linha
`S,seq,t_us,xxx…\n` com `usb_serial_jtag_write_bytes(…, 0)`; a linha entra inteira no buffer ou é recusada, e a
recusada consome a sequência. Buffers: TX 8192 B, RX 4096 B. `medir_usb.py` lê no PC.

```
python3 medir_usb.py --periodo 850 [--log 1|2|3] [--sem-leitor 10] [--rx 100]
```

## ESP → PC, sem log, 60 s

| Período | linhas/s | kB/s | Sequência perdida | Recusadas | Maior intervalo no PC | CPU | Escrita média / máx |
|---|---|---|---|---|---|---|---|
| 1000 µs | 1000,0 | 540,0 | 0 | 0 | 6,79 ms | 8,7 % | 26 / 27 µs |
| **850 µs** | **1176,4** | **635,3** | **0** | **0** | **2,86 ms** | **10,5 %** | **27 / 35 µs** |
| 700 µs | 1428,5 | 771,4 | 2 | 2 | 7,05 ms | 12,7 % | 27 / 35 µs |
| 600 µs | 1666,5 | 899,9 | 1 | 1 | 6,16 ms | 14,9 % | 13 / 35 µs |
| 500 µs (saturado) | 1684,1 | 909,4 | 18.932 | 18.935 | 5,54 ms | 17,0 % | 11 / 28 µs |

Nenhuma linha estragada, nenhum tick do temporizador atrasado. Recusadas = perdidas (a diferença de 3 em 500 µs
é do começo, antes da primeira linha lida): o que o driver aceita chega.

## (a) Ninguém lendo a porta (porta fechada por 10 s, cabo ligado)

- A escrita **não bloqueia**: máximo de 39 µs, nenhum tick atrasado.
- Cheio o buffer, o driver **recusa a linha inteira**: 11.752 recusas, iguais às 11.752 sequências perdidas
  (10 s × 1176 = 11.765; a diferença são as linhas que couberam nos buffers).
- Ao reabrir, chegam primeiro as linhas **velhas** que estavam no buffer (cerca de 15); depois, as atuais.

## (b) ESP_LOG na mesma USB (850 µs, 100 mensagens/s de ~80 B)

| Caminho do log | linhas/s inteiras | Linhas estragadas | Sequência perdida | Logs inteiros | Recusadas | CPU |
|---|---|---|---|---|---|---|
| 1: console secundário (atual) | 990,9 | **16.884** | 11.133 | 0 de ~6000 | 5 | 28,6 % |
| 2: `esp_log_set_vprintf` → driver | 1176,4 | 0 | 2 | 5999 | 2 | 11,2 % |
| 3: idem, escrito pela tarefa de transmissão | 1176,4 | 0 | 0 | 6000 | 0 | 11,2 % |

- Modo 1: o console secundário escreve direto na FIFO, por fora do buffer do driver, e o log e a telemetria se
  cortam no meio. **Não serve.**
- Modo 2: numa rodada curta (5 s) houve 30 recusas, contra 2 em 60 s na bateria. Causa provável (pelo código do
  driver, não isolada por ensaio): duas tarefas escrevendo; a de maior prioridade, com timeout 0, é recusada se a
  outra estiver com o mutex de escrita.
- Modo 3 (um só escritor): sem recusa. É o recomendado. Recusas isoladas (1 ou 2 em 60 s) apareceram também
  sem log, então "zero" não é garantia.
- Os modos 2 e 3 só desviam o `ESP_LOG`. Boot, `printf` e pânico continuam no console configurado no
  `sdkconfig`; para não cortarem linhas, a opção a avaliar é `CONFIG_ESP_CONSOLE_SECONDARY_NONE` (não testada).

## (c) PC → ESP, linhas de 1024 B

| Caso | PC escreveu | ESP recebeu inteiras | Erradas |
|---|---|---|---|
| 100 linhas/s (102,4 kB/s) | 6001 | 6001 | 0 |
| 100 linhas/s + telemetria a 850 µs | 6001 | 6001 | 0 |
| idem, com log no modo 3 | 6001 | 6001 | 0 |
| sem limite (só recepção) | 29.817 (496,9/s, 508,9 kB/s) | 29.817 | 0 |

Com a recepção simultânea, a telemetria seguiu em 1176,4 linhas/s (1 recusa sem log, 0 com log).
Atenção: o driver **descarta sem avisar** o que chega com o buffer de recepção cheio (o retorno de
`xRingbufferSendFromISR` é ignorado em `usb_serial_jtag.c`). Aqui a tarefa leitora só contava linhas.

## O que esta medição não cobre

- Firmware real junto: ADC, T_PROC e interpretação do JSON. A interrupção da USB (um pacote de 64 B por vez,
  cerca de 628,6 kB/s / 64 = 9,8 mil/s) pode afetar o tempo de resposta de T_PROC (prazo de 200 µs).
- Gravação na NVS durante a transmissão.
- Latência de uma linha até o PC (D3); o intervalo entre linhas não mede isso.
- Porta aberta por um programa travado, cabo desconectado e reconectado, reinício da MU com a porta aberta.
- Outro notebook, hub USB ou ensaio longo (mais de 60 s por caso).
