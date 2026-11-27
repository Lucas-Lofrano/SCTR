# Controlador

WeAct ESP32-C6-Mini (barras fêmea 1×15), alimentada e ligada ao computador só pela USB-C. Requisitos: RR-01, RR-05, RF-16 (LED da própria WeAct).

## Diagrama de ligação

```text
U3 (WeAct) lado esquerdo                         U3 (WeAct) lado direito
 1 IO0      ── ADC_A                              16 IO23: X
 2 IO1      ── ADC_B                              17-21 IO22..IO18: X
 3 IO2      ── ADC_C                              22 RX/IO17, 23 TX/IO16: X
 4 IO3      ── DEGRAU                             24-27 IO15, IO14, IO13, IO12: X
 5-7 IO4..IO6: X
 8 IO7      ── BOTAO                              28 5V       ── +5V (bobina do K1)
 9 IO8, 10 IO9, 11 CHIP_PU: X                     29, 30 GND  ── GND
12, 13 3V3  ── +3V3
14, 15 GND  ── GND

Alimentação, programação e log: só pela USB-C da WeAct.
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| U3 | `sctr:WeAct_ESP32-C6-Mini` | WeAct_ESP32-C6-Mini | `sctr:WeAct_ESP32-C6-Mini` | Montada sobre 2 barras fêmea 1x15; alimentada e programada só pela USB-C. Pinos sem uso recebem marcador de não conexão (X). |
| H1 | `Mechanical:MountingHole_Pad` | M2.5 | `MountingHole:MountingHole_2.7mm_M2.5_Pad` | Furo de 2,7 mm com pad Ø 5,4 mm em B.Cu; pad em GND. |
| H2 | `Mechanical:MountingHole_Pad` | M2.5 | `MountingHole:MountingHole_2.7mm_M2.5_Pad` | Furo de 2,7 mm com pad Ø 5,4 mm em B.Cu; pad em GND. |
| H3 | `Mechanical:MountingHole_Pad` | M2.5 | `MountingHole:MountingHole_2.7mm_M2.5_Pad` | Furo de 2,7 mm com pad Ø 5,4 mm em B.Cu; pad em GND. |
| H4 | `Mechanical:MountingHole_Pad` | M2.5 | `MountingHole:MountingHole_2.7mm_M2.5_Pad` | Furo de 2,7 mm com pad Ø 5,4 mm em B.Cu; pad em GND. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| U3 | 1 (IO0) | ADC_A | label |
| U3 | 2 (IO1) | ADC_B | label |
| U3 | 3 (IO2) | ADC_C | label |
| U3 | 8 (IO7) | BOTAO | label |
| U3 | 12 (3V3) | +3V3 | símbolo de alimentação |
| U3 | 13 (3V3) | +3V3 | símbolo de alimentação |
| U3 | 14 (GND) | GND | símbolo de alimentação |
| U3 | 15 (GND) | GND | símbolo de alimentação |
| U3 | 4 (IO3) | DEGRAU | label |
| U3 | 28 (5V) | +5V | símbolo de alimentação |
| U3 | 29 (GND) | GND | símbolo de alimentação |
| U3 | 30 (GND) | GND | símbolo de alimentação |
| H1 | 1 | GND | símbolo de alimentação |
| H2 | 1 | GND | símbolo de alimentação |
| H3 | 1 | GND | símbolo de alimentação |
| H4 | 1 | GND | símbolo de alimentação |

**Marcador de não conexão (X, tecla Q) nos pinos do U3:** 5 (IO4), 6 (IO5), 7 (IO6), 9 (IO8), 10 (IO9), 11 (CHIP_PU), 16 (IO23), 17 (IO22), 18 (IO21), 19 (IO20), 20 (IO19), 21 (IO18), 22 (RX/IO17), 23 (TX/IO16), 24 (IO15), 25 (IO14), 26 (IO13), 27 (IO12).

## Campo Datasheet

- `${KIPRJMOD}/../../docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf`
