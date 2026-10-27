# Controlador e conectores

WeAct ESP32-C6-Mini (barras fêmea 1×15), conector de tempos J7, UART opcional J8 e pontos de GND. Requisitos: RR-01, RR-05, RI-04, RF-16 (LED da própria WeAct).

## Diagrama de ligação

```text
U3 (WeAct) lado esquerdo                         U3 (WeAct) lado direito
 1 IO0      ── ADC_A                              16 IO23     ── DEGRAU
 2 IO1      ── ADC_B                              17 IO22     ── T_PERIODICO
 3 IO2      ── ADC_C                              18 IO21     ── T_EVENTO
 4 IO3      ── ADC_VMID                           19-21 IO20, IO19, IO18: X
 5-7 IO4..IO6: X                                  22 RX/IO17  ── UART_RX
 8 IO7      ── BOTAO                              23 TX/IO16  ── UART_TX
 9 IO8, 10 IO9, 11 CHIP_PU: X                     24-27 IO15, IO14, IO13, IO12: X
12, 13 3V3  ── +3V3                               28 5V       ── +5V
14, 15 GND  ── GND                                29, 30 GND  ── GND

J7: 1 T_EVENTO, 2 T_PERIODICO, 3 DEGRAU, 4 GND
J8: 1 GND, 2 UART_TX, 3 UART_RX            TP9, TP10: GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| U3 | `sctr:WeAct_ESP32-C6-Mini` | WeAct_ESP32-C6-Mini | `sctr:WeAct_ESP32-C6-Mini` | Montada sobre 2 barras fêmea 1x15. Pinos sem uso recebem marcador de não conexão (X). |
| J7 | `Connector_Generic:Conn_01x04` | TESTE TEMPO | `Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical` | RI-04: GPIO21, GPIO22, GPIO23, GND. |
| J8 | `Connector_Generic:Conn_01x03` | UART (opc.) | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` | Opcional (K6); o log padrão sai pela USB. TX = saída do ESP32. |
| TP9 | `Connector:TestPoint` | GND | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` | Perto dos pontos analógicos (BUS_TESTE/ADC). |
| TP10 | `Connector:TestPoint` | GND | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` | Perto de VMID/3V3A. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| U3 | 1 (IO0) | ADC_A | label |
| U3 | 2 (IO1) | ADC_B | label |
| U3 | 3 (IO2) | ADC_C | label |
| U3 | 4 (IO3) | ADC_VMID | label |
| U3 | 8 (IO7) | BOTAO | label |
| U3 | 12 (3V3) | +3V3 | símbolo de alimentação |
| U3 | 13 (3V3) | +3V3 | símbolo de alimentação |
| U3 | 14 (GND) | GND | símbolo de alimentação |
| U3 | 15 (GND) | GND | símbolo de alimentação |
| U3 | 16 (IO23) | DEGRAU | label |
| U3 | 17 (IO22) | T_PERIODICO | label |
| U3 | 18 (IO21) | T_EVENTO | label |
| U3 | 22 (RX/IO17) | UART_RX | label |
| U3 | 23 (TX/IO16) | UART_TX | label |
| U3 | 28 (5V) | +5V | símbolo de alimentação |
| U3 | 29 (GND) | GND | símbolo de alimentação |
| U3 | 30 (GND) | GND | símbolo de alimentação |
| J7 | 1 | T_EVENTO | label |
| J7 | 2 | T_PERIODICO | label |
| J7 | 3 | DEGRAU | label |
| J7 | 4 | GND | símbolo de alimentação |
| J8 | 1 | GND | símbolo de alimentação |
| J8 | 2 | UART_TX | label |
| J8 | 3 | UART_RX | label |
| TP9 | 1 | GND | símbolo de alimentação |
| TP10 | 1 | GND | símbolo de alimentação |

**Marcador de não conexão (X, tecla Q) nos pinos do U3:** 5 (IO4), 6 (IO5), 7 (IO6), 9 (IO8), 10 (IO9), 11 (CHIP_PU), 19 (IO20), 20 (IO19), 21 (IO18), 24 (IO15), 25 (IO14), 26 (IO13), 27 (IO12).

## Campo Datasheet

- `${KIPRJMOD}/../../docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf`
