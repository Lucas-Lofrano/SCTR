# Canais de medição A, B e C

Três canais iguais: jack P2 do SCT-013 → burden 150 Ω (sempre no jack) → jumper SCT/barramento → RC 4,7 kΩ + 4,7 nF → pino do ADC, com grampeamento BAT85S. Requisitos: RI-01, RI-02, RR-04, RS-02, RS-05, RA-05.

## Diagrama de ligação

```text
Canal A (repetir para B e C com as referências da tabela):

J1.T ── SCT_A ─┬── R1 150R ── VMID
               └── JP1.1
J1.S ── VMID
J1.R: X (anel vazio no plugue do SCT-013)

JP1.2 ── SEL_A ── R4 4K7 ── ADC_A ─┬── C1 4.7nF ── GND
JP1.3 ── BUS_TESTE                 ├── D1 BAT85S: A em ADC_A, K em +3.3VA
                                   └── D2 BAT85S: K em ADC_A, A em GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| J1 | `Connector_Audio:AudioJack3` | SCT A | `sctr:Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC` | Ponta = secundário; corpo = VMID (o SCT é isolado); anel sem ligação (X). |
| R1 | `Device:R` | 150R | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-150R. Burden 1 %: sempre ligado ao jack (RS-02). |
| JP1 | `Connector_Generic:Conn_01x03` | SCT/GER A | `sctr:PinHeader_1x03_P2.54mm_Vertical_CNC` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R4 | `Device:R` | 4K7 | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-4K7, 1 %. |
| C1 | `Device:C` | 4.7nF | `sctr:C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC` | KEMET C320C472J5G5TA: C0G/NP0, 5 %, 50 V. |
| D1 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para 3V3A (K = 3V3A). |
| D2 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para GND (A = GND). |
| J2 | `Connector_Audio:AudioJack3` | SCT A | `sctr:Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC` | Ponta = secundário; corpo = VMID (o SCT é isolado); anel sem ligação (X). |
| R2 | `Device:R` | 150R | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-150R. Burden 1 %: sempre ligado ao jack (RS-02). |
| JP2 | `Connector_Generic:Conn_01x03` | SCT/GER A | `sctr:PinHeader_1x03_P2.54mm_Vertical_CNC` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R5 | `Device:R` | 4K7 | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-4K7, 1 %. |
| C2 | `Device:C` | 4.7nF | `sctr:C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC` | KEMET C320C472J5G5TA: C0G/NP0, 5 %, 50 V. |
| D3 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para 3V3A (K = 3V3A). |
| D4 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para GND (A = GND). |
| J3 | `Connector_Audio:AudioJack3` | SCT A | `sctr:Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC` | Ponta = secundário; corpo = VMID (o SCT é isolado); anel sem ligação (X). |
| R3 | `Device:R` | 150R | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-150R. Burden 1 %: sempre ligado ao jack (RS-02). |
| JP3 | `Connector_Generic:Conn_01x03` | SCT/GER A | `sctr:PinHeader_1x03_P2.54mm_Vertical_CNC` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R6 | `Device:R` | 4K7 | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-4K7, 1 %. |
| C3 | `Device:C` | 4.7nF | `sctr:C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC` | KEMET C320C472J5G5TA: C0G/NP0, 5 %, 50 V. |
| D5 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para 3V3A (K = 3V3A). |
| D6 | `Diode:BAT85` | BAT85S | `sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC` | Grampo para GND (A = GND). |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| J1 | T | SCT_A | fio |
| J1 | S | VMID | label |
| R1 | 1 | SCT_A | fio |
| R1 | 2 | VMID | label |
| JP1 | 1 | SCT_A | fio |
| JP1 | 2 | SEL_A | fio |
| JP1 | 3 | BUS_TESTE | label |
| R4 | 1 | ADC_A | label |
| R4 | 2 | SEL_A | fio |
| C1 | 1 | ADC_A | label |
| C1 | 2 | GND | símbolo de alimentação |
| D1 | 1 (K) | +3.3VA | símbolo de alimentação |
| D1 | 2 (A) | ADC_A | label |
| D2 | 1 (K) | ADC_A | label |
| D2 | 2 (A) | GND | símbolo de alimentação |
| J2 | T | SCT_B | fio |
| J2 | S | VMID | label |
| R2 | 1 | SCT_B | fio |
| R2 | 2 | VMID | label |
| JP2 | 1 | SCT_B | fio |
| JP2 | 2 | SEL_B | fio |
| JP2 | 3 | BUS_TESTE | label |
| R5 | 1 | ADC_B | label |
| R5 | 2 | SEL_B | fio |
| C2 | 1 | ADC_B | label |
| C2 | 2 | GND | símbolo de alimentação |
| D3 | 1 (K) | +3.3VA | símbolo de alimentação |
| D3 | 2 (A) | ADC_B | label |
| D4 | 1 (K) | ADC_B | label |
| D4 | 2 (A) | GND | símbolo de alimentação |
| J3 | T | SCT_C | fio |
| J3 | S | VMID | label |
| R3 | 1 | SCT_C | fio |
| R3 | 2 | VMID | label |
| JP3 | 1 | SCT_C | fio |
| JP3 | 2 | SEL_C | fio |
| JP3 | 3 | BUS_TESTE | label |
| R6 | 1 | ADC_C | label |
| R6 | 2 | SEL_C | fio |
| C3 | 1 | ADC_C | label |
| C3 | 2 | GND | símbolo de alimentação |
| D5 | 1 (K) | +3.3VA | símbolo de alimentação |
| D5 | 2 (A) | ADC_C | label |
| D6 | 1 (K) | ADC_C | label |
| D6 | 2 (A) | GND | símbolo de alimentação |

**Marcador de não conexão (X, tecla Q) no anel (R) de J1, J2 e J3.**

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/BAT85S_Vishay_85513.pdf`
- `${KIPRJMOD}/../../datasheets/KEMET_GoldMax300_C0G_KEM_C1049.pdf`
- `${KIPRJMOD}/../../datasheets/SJ1-352XN_SameSky.pdf`
- `${KIPRJMOD}/../../datasheets/Yageo_MFR.pdf`
