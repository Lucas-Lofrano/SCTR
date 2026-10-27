# Entrada do gerador e degrau

Entrada do gerador com acoplamento CA e proteção a ±10 V, degrau de +100 % pela chave SN74LVC1G66 (GPIO23) e buffer MCP6002-B que gera o barramento de teste. Requisitos: RI-03, RS-05, RF-15.

## Diagrama de ligação

```text
TP1 (GEN) ── GEN_IN ── R15 1k ── GEN_R ── C8 22u NP ── GEN_X ─┬── R12 10k ── GEN_M ── R16 1k ──┬── GEN_B
                                                             ├── U2 A (1)          U2 B (2) ───┤
                                                             ├── D12: A em GEN_X, K em +3.3VA ├── R13 10k ── VMID
                                                             └── D13: K em GEN_X, A em GND    ├── D7: A em GEN_B, K em +3.3VA
                                                                                              ├── D8: K em GEN_B, A em GND
                                                                                              └── R17 10k ── GEN_BUF_IN ── U1B +IN (5)

U1B: OUT (7) ligado a −IN (6) → BUS_TESTE (label) ── TP3
U2: GND (3) = GND ; VCC (5) = +3.3VA, com C9 100n até GND ; C (4) = DEGRAU (label) ── R14 4k7 ── GND
SW1: pino 1 = BOTAO (label) ; pino 2 = GND
TP2 (laço GND) = GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| TP1 | `Connector:TestPoint` | GEN | `TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm` | Laço de fio para a garra do gerador. |
| TP2 | `Connector:TestPoint` | GND | `TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm` | Laço de fio para a garra de terra (gerador e osciloscópio). |
| R15 | `Device:R` | 1k | `Resistor_SMD:R_0805_2012Metric` | R_in: limita a corrente de grampeamento a ±10 V. |
| C8 | `Device:C` | 22u/50V NP | `Capacitor_THT:C_Radial_D6.3mm_H11.0mm_P2.50mm` | Eletrolítico bipolar (não polarizado). |
| D12 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` |  |
| D13 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` |  |
| R12 | `Device:R` | 10k | `Resistor_SMD:R_0805_2012Metric` | R_s parte 1 (R_s = R12 + R16 = 11 kΩ). |
| R16 | `Device:R` | 1k | `Resistor_SMD:R_0805_2012Metric` | R_s parte 2. |
| U2 | `74xGxx:74LVC1G66` | SN74LVC1G66DBVR | `Package_TO_SOT_SMD:SOT-23-5` | Chave do degrau em paralelo com R_s (1 = A, 2 = B, 4 = C). |
| C9 | `Device:C` | 100n | `Capacitor_SMD:C_0805_2012Metric` | Desacoplamento do U2, junto do pino 5. |
| R13 | `Device:R` | 10k | `Resistor_SMD:R_0805_2012Metric` | R_b. |
| D7 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` |  |
| D8 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` |  |
| R17 | `Device:R` | 10k | `Resistor_SMD:R_0805_2012Metric` | R_p: limita a corrente na entrada do MCP6002. |
| R14 | `Device:R` | 4k7 | `Resistor_SMD:R_0805_2012Metric` | Pull-down: chave aberta no reset (K10). |
| SW1 | `Switch:SW_Push` | DEGRAU | `Button_Switch_THT:SW_PUSH_6mm` | Pull-up interno do GPIO7 no firmware. |
| TP3 | `Connector:TestPoint` | BUS_TESTE | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` | Canal 1 do osciloscópio em VT-05. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| TP1 | 1 | GEN_IN | fio |
| TP2 | 1 | GND | símbolo de alimentação |
| R15 | 1 | GEN_IN | fio |
| R15 | 2 | GEN_R | fio |
| C8 | 1 | GEN_R | fio |
| C8 | 2 | GEN_X | fio |
| D12 | 1 (K) | +3.3VA | símbolo de alimentação |
| D12 | 2 (A) | GEN_X | fio |
| D13 | 1 (K) | GEN_X | fio |
| D13 | 2 (A) | GND | símbolo de alimentação |
| R12 | 1 | GEN_X | fio |
| R12 | 2 | GEN_M | fio |
| R16 | 1 | GEN_M | fio |
| R16 | 2 | GEN_B | fio |
| U2 | 1 (A) | GEN_X | fio |
| U2 | 2 (B) | GEN_B | fio |
| U2 | 3 (GND) | GND | símbolo de alimentação |
| U2 | 4 (C, controle) | DEGRAU | label |
| U2 | 5 (VCC) | +3.3VA | símbolo de alimentação |
| C9 | 1 | +3.3VA | símbolo de alimentação |
| C9 | 2 | GND | símbolo de alimentação |
| R13 | 1 | GEN_B | fio |
| R13 | 2 | VMID | label |
| D7 | 1 (K) | +3.3VA | símbolo de alimentação |
| D7 | 2 (A) | GEN_B | fio |
| D8 | 1 (K) | GEN_B | fio |
| D8 | 2 (A) | GND | símbolo de alimentação |
| R17 | 1 | GEN_B | fio |
| R17 | 2 | GEN_BUF_IN | fio |
| R14 | 1 | DEGRAU | label |
| R14 | 2 | GND | símbolo de alimentação |
| SW1 | 1 | BOTAO | label |
| SW1 | 2 | GND | símbolo de alimentação |
| TP3 | 1 | BUS_TESTE | label |
| U1 | 5 (+IN B) | GEN_BUF_IN | fio |
| U1 | 6 (−IN B) | BUS_TESTE | label |
| U1 | 7 (OUT B) | BUS_TESTE | label |

A unidade B do U1 (MCP6002) é colocada aqui; o U1 está na tabela do subcircuito 02.

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/B3F_Omron.pdf`
- `${KIPRJMOD}/../../datasheets/BAT85S_Vishay_85513.pdf`
- `${KIPRJMOD}/../../datasheets/SN74LVC1G66_TI_SCES323R.pdf`
