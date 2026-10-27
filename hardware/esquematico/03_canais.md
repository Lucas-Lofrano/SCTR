# Canais de medição A, B e C

Três canais iguais: jack P2 do SCT-013 → burden 150 Ω (sempre no jack) → jumper SCT/barramento → RC 4,7 kΩ + 4,7 nF → pino do ADC, com grampeamento BAT85S. Requisitos: RI-01, RI-02, RR-04, RS-02, RS-05, RA-05.

## Diagrama de ligação

```text
Canal A (repetir para B e C com as referências da tabela):

J1.T ── SCT_A ─┬── R1 150 1% ── VMID
               ├── JP1.1
               └── R18 0 (DNP) ── RING_A ── J1.R
J1.S ── VMID

JP1.2 ── SEL_A ── R4 4k7 ── ADC_A ─┬── C1 4n7 C0G ── GND
JP1.3 ── BUS_TESTE                 ├── D1 BAT85S: A em ADC_A, K em +3.3VA
                                   ├── D2 BAT85S: K em ADC_A, A em GND
                                   └── TP6
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| J1 | `Connector_Audio:AudioJack3` | SCT A | `Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal` | Ponta = secundário; corpo = VMID (o SCT é isolado). |
| R18 | `Device:R` | 0 DNP | `Resistor_SMD:R_0805_2012Metric` | NÃO montar (DNP). Só se a medição do plugue do SCT mostrar o secundário no anel. **DNP.** |
| R1 | `Device:R` | 150 1% | `Resistor_SMD:R_0805_2012Metric` | Burden: sempre ligado ao jack (RS-02). |
| JP1 | `Connector_Generic:Conn_01x03` | SCT/GER A | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R4 | `Device:R` | 4k7 | `Resistor_SMD:R_0805_2012Metric` |  |
| C1 | `Device:C` | 4n7 C0G | `Capacitor_SMD:C_0805_2012Metric` |  |
| D1 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para 3V3A (K = 3V3A). |
| D2 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para GND (A = GND). |
| TP6 | `Connector:TestPoint` | ADC_A | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` |  |
| J2 | `Connector_Audio:AudioJack3` | SCT B | `Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal` | Ponta = secundário; corpo = VMID (o SCT é isolado). |
| R19 | `Device:R` | 0 DNP | `Resistor_SMD:R_0805_2012Metric` | NÃO montar (DNP). Só se a medição do plugue do SCT mostrar o secundário no anel. **DNP.** |
| R2 | `Device:R` | 150 1% | `Resistor_SMD:R_0805_2012Metric` | Burden: sempre ligado ao jack (RS-02). |
| JP2 | `Connector_Generic:Conn_01x03` | SCT/GER B | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R5 | `Device:R` | 4k7 | `Resistor_SMD:R_0805_2012Metric` |  |
| C2 | `Device:C` | 4n7 C0G | `Capacitor_SMD:C_0805_2012Metric` |  |
| D3 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para 3V3A (K = 3V3A). |
| D4 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para GND (A = GND). |
| TP7 | `Connector:TestPoint` | ADC_B | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` |  |
| J3 | `Connector_Audio:AudioJack3` | SCT C | `Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal` | Ponta = secundário; corpo = VMID (o SCT é isolado). |
| R20 | `Device:R` | 0 DNP | `Resistor_SMD:R_0805_2012Metric` | NÃO montar (DNP). Só se a medição do plugue do SCT mostrar o secundário no anel. **DNP.** |
| R3 | `Device:R` | 150 1% | `Resistor_SMD:R_0805_2012Metric` | Burden: sempre ligado ao jack (RS-02). |
| JP3 | `Connector_Generic:Conn_01x03` | SCT/GER C | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` | Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02). |
| R6 | `Device:R` | 4k7 | `Resistor_SMD:R_0805_2012Metric` |  |
| C3 | `Device:C` | 4n7 C0G | `Capacitor_SMD:C_0805_2012Metric` |  |
| D5 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para 3V3A (K = 3V3A). |
| D6 | `Diode:BAT85` | BAT85S | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Grampo para GND (A = GND). |
| TP8 | `Connector:TestPoint` | ADC_C | `Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical` |  |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| J1 | T | SCT_A | fio |
| J1 | R | RING_A | fio |
| J1 | S | VMID | label |
| R18 | 1 | RING_A | fio |
| R18 | 2 | SCT_A | fio |
| R1 | 1 | SCT_A | fio |
| R1 | 2 | VMID | label |
| JP1 | 1 | SCT_A | fio |
| JP1 | 2 | SEL_A | fio |
| JP1 | 3 | BUS_TESTE | label |
| R4 | 1 | SEL_A | fio |
| R4 | 2 | ADC_A | label |
| C1 | 1 | ADC_A | label |
| C1 | 2 | GND | símbolo de alimentação |
| D1 | 1 (K) | +3.3VA | símbolo de alimentação |
| D1 | 2 (A) | ADC_A | label |
| D2 | 1 (K) | ADC_A | label |
| D2 | 2 (A) | GND | símbolo de alimentação |
| TP6 | 1 | ADC_A | label |
| J2 | T | SCT_B | fio |
| J2 | R | RING_B | fio |
| J2 | S | VMID | label |
| R19 | 1 | RING_B | fio |
| R19 | 2 | SCT_B | fio |
| R2 | 1 | SCT_B | fio |
| R2 | 2 | VMID | label |
| JP2 | 1 | SCT_B | fio |
| JP2 | 2 | SEL_B | fio |
| JP2 | 3 | BUS_TESTE | label |
| R5 | 1 | SEL_B | fio |
| R5 | 2 | ADC_B | label |
| C2 | 1 | ADC_B | label |
| C2 | 2 | GND | símbolo de alimentação |
| D3 | 1 (K) | +3.3VA | símbolo de alimentação |
| D3 | 2 (A) | ADC_B | label |
| D4 | 1 (K) | ADC_B | label |
| D4 | 2 (A) | GND | símbolo de alimentação |
| TP7 | 1 | ADC_B | label |
| J3 | T | SCT_C | fio |
| J3 | R | RING_C | fio |
| J3 | S | VMID | label |
| R20 | 1 | RING_C | fio |
| R20 | 2 | SCT_C | fio |
| R3 | 1 | SCT_C | fio |
| R3 | 2 | VMID | label |
| JP3 | 1 | SCT_C | fio |
| JP3 | 2 | SEL_C | fio |
| JP3 | 3 | BUS_TESTE | label |
| R6 | 1 | SEL_C | fio |
| R6 | 2 | ADC_C | label |
| C3 | 1 | ADC_C | label |
| C3 | 2 | GND | símbolo de alimentação |
| D5 | 1 (K) | +3.3VA | símbolo de alimentação |
| D5 | 2 (A) | ADC_C | label |
| D6 | 1 (K) | ADC_C | label |
| D6 | 2 (A) | GND | símbolo de alimentação |
| TP8 | 1 | ADC_C | label |

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/BAT85S_Vishay_85513.pdf`
- `${KIPRJMOD}/../../datasheets/SJ1-352XN_SameSky.pdf`
