# Entrada do gerador e degrau

Entrada do gerador com acoplamento CA e proteção a ±10 V, degrau de +100 % pelo relé reed K1 (GPIO3, via Q1 e +5V) e buffer MCP6002-B que gera o barramento de teste. Requisitos: RI-03, RS-05, RF-15.

## Diagrama de ligação

```text
TP1 (GEN) ── GEN_IN ── R15 1K ── GEN_R ── C8 22u NP ── GEN_X ─┬── R12 10K ── GEN_M ── R16 1K ──┬── GEN_B
                                                             ├── K1 contato (1)  K1 contato (7)┤
                                                             ├── D12: A em GEN_X, K em +3.3VA ├── R13 10K ── VMID
                                                             └── D13: K em GEN_X, A em GND    ├── D7: A em GEN_B, K em +3.3VA
                                                                                              ├── D8: K em GEN_B, A em GND
                                                                                              └── R17 10K ── GEN_BUF_IN ── U1B +IN (5)

U1B: OUT (7) ligado a −IN (6) → BUS_TESTE (label) ── TP3
DEGRAU (label) ─┬── R14 4K7 ── GND
                └── R21 1K2 ── Q1_B ── Q1 base (2) ; Q1 emissor (1) = GND
+5V ─┬── K1 bobina (3)
     └── D14 1N4148 K (1)
BOBINA ─┬── K1 bobina (5)
        ├── D14 1N4148 A (2)
        └── Q1 coletor (3)
SW1: pino 1 = BOTAO (label) ; pino 2 = GND
Garra de terra do gerador: em um GND exposto da placa (sem ponto dedicado)
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| TP1 | `Connector:TestPoint` | GEN | `TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm` | Laço de fio para a garra do gerador. |
| R15 | `Device:R` | 1K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-1K. R_in: limita a corrente de grampeamento a ±10 V. |
| C8 | `Device:C` | 22u/50V NP | `sctr:C_Radial_D6.3mm_H11.0mm_P2.50mm_CNC` | Eletrolítico bipolar (não polarizado). |
| D12 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` |  |
| D13 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` |  |
| R12 | `Device:R` | 10K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-10K. R_s parte 1 (R_s = R12 + R16 = 11 kΩ). |
| R16 | `Device:R` | 1K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-1K. R_s parte 2. |
| K1 | `Relay:SILxx-1Axx-71x` | SH1NAC-5V | `sctr:Relay_SPST_Metaltex_SH_SIL_CNC` | Relé reed Metaltex SH1NAC-5V. Contato NA (1-7) em paralelo com R_s; bobina (3-5) de 500 ohm. |
| D14 | `Diode:1N4148` | 1N4148 | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Roda-livre da bobina do K1 (K = +5V). |
| Q1 | `Transistor_BJT:2N3904` | 2N3904 | `sctr:TO-92_Inline_Wide_CNC` | Aciona a bobina do K1 (1 = E, 2 = B, 3 = C). |
| R21 | `Device:R` | 1K2 | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-1K2. Base do Q1: I_B >= (2,64 - 0,85)/1,2k = 1,49 mA (I_C <= 11,7 mA). |
| R13 | `Device:R` | 10K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-10K. R_b. |
| D7 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` |  |
| D8 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` |  |
| R17 | `Device:R` | 10K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-10K. R_p: limita a corrente na entrada do MCP6002. |
| R14 | `Device:R` | 4K7 | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-4K7. Pull-down: relé aberto no reset (GPIO3 sem pull no reset). |
| SW1 | `Switch:SW_Push` | PB | `sctr:SW_PUSH_6mm_CNC` | Pull-up interno do GPIO7 no firmware. |
| TP3 | `Connector:TestPoint` | BUS_TESTE | `sctr:PinHeader_1x01_P2.54mm_Vertical_CNC` | Canal 1 do osciloscópio em VT-05. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| TP1 | 1 | GEN_IN | fio |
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
| K1 | 7 (contato) | GEN_X | fio |
| K1 | 1 (contato) | GEN_B | fio |
| K1 | 3 (bobina) | +5V | símbolo de alimentação |
| K1 | 5 (bobina) | BOBINA | fio |
| D14 | 1 (K) | +5V | símbolo de alimentação |
| D14 | 2 (A) | BOBINA | fio |
| Q1 | 1 (E) | GND | símbolo de alimentação |
| Q1 | 2 (B) | Q1_B | fio |
| Q1 | 3 (C) | BOBINA | fio |
| R21 | 1 | DEGRAU | label |
| R21 | 2 | Q1_B | fio |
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

- `${KIPRJMOD}/../../datasheets/1N4148_Vishay_81857.pdf`
- `${KIPRJMOD}/../../datasheets/2N3903_2N3904_onsemi.pdf`
- `${KIPRJMOD}/../../datasheets/B3F_Omron.pdf`
- `${KIPRJMOD}/../../datasheets/BAT85S_Vishay_85513.pdf`
- `${KIPRJMOD}/../../datasheets/Metaltex_SH_rele_reed.pdf`
- `${KIPRJMOD}/../../datasheets/Yageo_MFR.pdf`
