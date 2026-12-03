# Etapa 0 – vazão da USB Serial/JTAG (ESP32-C6)

Medido em 03/12/2026. WeAct (ESP32-C6FH4 rev. v0.2), ESP-IDF v6.1, 160 MHz, `-O2`, notebook com kernel
7.3.6-200.fc44, ModemManager ativo. Saída bruta da bateria de 60 s: [medicoes.txt](medicoes.txt).

## Conclusão

**Atende a taxa exigida, com folga pequena (cerca de 10 %).** A taxa é de um `MED_EVENTO` por quadro:
1 / 781,25 µs = **1280 linhas/s**. Com linhas de 643 B a 781 µs (1280,3/s, 823 kB/s), por 300 s com log
(modo 3) e recepção de 100 linhas/s de 1024 B: 384.098 linhas lidas, **4 recusadas** (1 em 96.000), nenhuma
estragada, todos os logs e linhas recebidas inteiros. O teto com 643 B é de 908 a 911 kB/s.

Com 540 B e 850 µs (pedido original): 1176 linhas/s por 60 s sem perda, mas essa taxa fica **abaixo** da exigida.
A primeira versão deste relatório usava 859 µs (o **maior** intervalo medido entre pacotes) como se fosse o
período, e concluía 1,45 vez de folga; isso estava errado.

Condição: o log **não** pode sair pelo console secundário (configuração atual do `modulo1`). Ver (b).

Não há necessidade comprovada de formato binário, retransmissão nem checksum. As recusas são linhas inteiras,
visíveis pela sequência. Se a folga ou as recusas não forem aceitáveis, opções simples, **nenhuma testada**:

1. Aceitar: descartar e contar é o que RA-03 já prevê.
2. Buffer de transmissão de 16 KiB (hoje 8 KiB, cerca de 10 ms de pausa do PC; maior pausa vista: 9 ms).
   Ajuda nas recusas isoladas, não no teto; custa 8 KiB de RAM.
3. Linha menor (menos campos ou casas decimais): aumenta a folga, mas muda o Apêndice do TR-01.

## Contas

- Exigido: 1280 × 643 B = 823.040 B/s = 823 kB/s = 6,58 Mbit/s (55 % dos 12 Mbit/s brutos do full-speed).
- Folga: 908 / 823 = 1,10. No teto, cabem linhas de até 908.000 / 1280 = 709 B a 1280 linhas/s.
- Log de 100 mensagens/s × 76 B = 7,6 kB/s (incluído nos ensaios com log).
- Tamanho real: o serializador (`mu_pacote.c`, compilado no PC) deu 600 B + `\n` com 10 A e contadores de
  5 dígitos, e 623 B + `\n` com campos no máximo e `idMU` de 4 caracteres. Com o `idMU` máximo (16), 636 B.
  Os 643 B testados cobrem isso.
- Buffer de transmissão: 8192 B / 823 kB/s = 10,0 ms (12 linhas de 643 B).

## Telemetria no pior caso: 643 B a 781 µs

| Caso | Duração | linhas/s | kB/s | Recusadas = perdidas | Maior intervalo no PC | CPU | Escrita máx |
|---|---|---|---|---|---|---|---|
| sem log | 60 s | 1280,3 | 823,3 | 1 | 7,92 ms | 12,0 % | 40 µs |
| log modo 3 | 60 s | 1280,3 | 823,3 | 1 | 5,73 ms | 12,8 % | 40 µs |
| log modo 3 + PC→ESP 100/s | 60 s | 1280,3 | 823,3 | 2 | 5,99 ms | 15,4 % | 52 µs |
| log modo 3 + PC→ESP 100/s | **300 s** | 1280,3 | 823,3 | **4** | 8,95 ms | 15,7 % | 53 µs |
| teto, 600 µs | 60 s | 1417,4 | 911,4 | 14.938 | 7,21 ms | 14,8 % | 28 µs |
| teto, 500 µs | 60 s | 1411,8 | 907,8 | 35.272 | 6,96 ms | 17,5 % | 28 µs |

## Método

`main/main.c`: uma tarefa (prioridade 15), acordada por `esp_timer`, escreve a linha
`S,seq,t_us,xxx…\n` com `usb_serial_jtag_write_bytes(…, 0)`; a linha entra inteira no buffer ou é recusada, e a
recusada consome a sequência. Buffers: TX 8192 B, RX 4096 B. `medir_usb.py` lê no PC.

```
python3 medir_usb.py --periodo 781 --bytes 643 [--log 1|2|3] [--sem-leitor 10] [--rx 100]
```

## ESP → PC com 540 B, sem log, 60 s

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
  cerca de 823 kB/s / 64 = 12,9 mil/s) pode afetar o tempo de resposta de T_PROC (prazo de 200 µs).
- Gravação na NVS durante a transmissão.
- Latência de uma linha até o PC (D3); o intervalo entre linhas não mede isso.
- Porta aberta por um programa travado, cabo desconectado e reconectado, reinício da MU com a porta aberta.
- Outro notebook, hub USB ou ensaio de mais de 5 min.

## Etapa 3: linhas de 664 B (03/12/2026)

O máximo do serializador passou a 663 B + `\n` com K = 2000/150 (Etapa 2B), depois da Etapa 0. Mesmo app e mesmo
script, com `--periodo 781 --bytes 664`:

| Caso | Duração | linhas/s | kB/s | Recusadas | Escrita máx |
|---|---|---|---|---|---|
| sem log | 60 s | 1280,3 | 850,1 | 0 | 41 µs |
| log modo 3 | 60 s | 1280,3 | 850,1 | 0 | 41 µs |
| PC→ESP 100 linhas/s de 1024 B | 60 s | 1278,3 | 848,8 | 112 (0,15 %) | 36 µs |
| log modo 3 + PC→ESP 100/s | 300 s | 1268,7 | 842,4 | 3489 (0,91 %) | 49 µs |

Sozinha, a linha de 664 B passa sem recusa (850 kB/s, abaixo do teto de 908 kB/s). Com o tráfego máximo no sentido
contrário (PR-07: 100 linhas/s de 1024 B = 102 kB/s), o barramento full-speed não dá conta dos dois sentidos, e a USB
recusa de 0,15 % a 0,91 % das linhas, descartadas e contadas (RA-03). Com 643 B, no mesmo caso de 300 s, foram 4.
Nenhuma linha estragada.
