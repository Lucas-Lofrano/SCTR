# Vmid e 3V3A

Alimentação analógica 3V3A (ferrite a partir do 3V3 da WeAct) e referência Vmid = 3V3A/2 com buffer MCP6002-A; opção de medir Vmid no GPIO3. Requisitos: RR-04, RF-02.

## Diagrama de ligação

```text
+3V3 ── FB1 ── +3.3VA ─┬── C10 10uF ── GND         #FLG03 em +3.3VA
                       ├── C11 100nF ── GND
                       ├── C6 100nF ── GND         (junto do pino 8 do U1)
                       └── R7 10K ── VMID_DIV ─┬── R8 10K ── GND
                                               ├── C5 100nF ── GND
                                               └── U1A +IN (3)

U1A: OUT (1) ligado a −IN (2) → VMID_BUF ── R9 100R ── VMID ─┬── C4 10uF ── GND
                                                             └── R10 0R ── VMID_S ── R11 4K7 ── ADC_VMID ── C7 4.7nF ── GND
U1C (alimentação): V+ (8) = +3.3VA ; V− (4) = GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| FB1 | `Device:FerriteBead_Small` | BLM21PG221SN1D | `Inductor_SMD:L_0805_2012Metric` |  |
| C10 | `Device:C` | 10uF | `Capacitor_SMD:C_0805_2012Metric` |  |
| C11 | `Device:C` | 100nF | `Capacitor_SMD:C_0805_2012Metric` |  |
| #FLG03 | `power:PWR_FLAG` | PWR_FLAG | (vazio) | O 3V3A vem do 3V3 pela ferrite (passiva). |
| R7 | `Device:R` | 10K | `Resistor_SMD:R_0805_2012Metric` | 1 % (divisor do Vmid). |
| R8 | `Device:R` | 10K | `Resistor_SMD:R_0805_2012Metric` | 1 % (divisor do Vmid). |
| C5 | `Device:C` | 100nF | `Capacitor_SMD:C_0805_2012Metric` |  |
| U1 | `Amplifier_Operational:MCP6002-xSN` | MCP6002-I/SN | `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm` | Unidade A (pinos 1-3) e unidade C (alimentação 4/8) nesta parte; unidade B (5-7) no subcircuito 04. |
| C6 | `Device:C` | 100nF | `Capacitor_SMD:C_0805_2012Metric` | Desacoplamento do U1, junto do pino 8. |
| R9 | `Device:R` | 100R | `Resistor_SMD:R_0805_2012Metric` | Isolação da carga capacitiva do buffer. |
| C4 | `Device:C` | 10uF | `Capacitor_SMD:C_0805_2012Metric` |  |
| R10 | `Device:R` | 0R | `Resistor_SMD:R_0805_2012Metric` | Opção de medir Vmid no GPIO3 (retirar para desligar). |
| R11 | `Device:R` | 4K7 | `Resistor_SMD:R_0805_2012Metric` |  |
| C7 | `Device:C` | 4.7nF | `Capacitor_SMD:C_0805_2012Metric` | C0G/NP0. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| FB1 | 1 | +3V3 | símbolo de alimentação |
| FB1 | 2 | +3.3VA | símbolo de alimentação |
| C10 | 1 | +3.3VA | símbolo de alimentação |
| C10 | 2 | GND | símbolo de alimentação |
| C11 | 1 | +3.3VA | símbolo de alimentação |
| C11 | 2 | GND | símbolo de alimentação |
| #FLG03 | 1 | +3.3VA | símbolo de alimentação |
| R7 | 1 | +3.3VA | símbolo de alimentação |
| R7 | 2 | VMID_DIV | fio |
| R8 | 1 | VMID_DIV | fio |
| R8 | 2 | GND | símbolo de alimentação |
| C5 | 1 | VMID_DIV | fio |
| C5 | 2 | GND | símbolo de alimentação |
| U1 | 1 (OUT A) | VMID_BUF | fio |
| U1 | 2 (−IN A) | VMID_BUF | fio |
| U1 | 3 (+IN A) | VMID_DIV | fio |
| U1 | 4 (V−) | GND | símbolo de alimentação |
| U1 | 8 (V+) | +3.3VA | símbolo de alimentação |
| C6 | 1 | +3.3VA | símbolo de alimentação |
| C6 | 2 | GND | símbolo de alimentação |
| R9 | 1 | VMID_BUF | fio |
| R9 | 2 | VMID | label |
| C4 | 1 | VMID | label |
| C4 | 2 | GND | símbolo de alimentação |
| R10 | 1 | VMID | label |
| R10 | 2 | VMID_S | fio |
| R11 | 1 | VMID_S | fio |
| R11 | 2 | ADC_VMID | label |
| C7 | 1 | ADC_VMID | label |
| C7 | 2 | GND | símbolo de alimentação |

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/BLM21P_Murata_copia2011.pdf`
- `${KIPRJMOD}/../../datasheets/MCP6001-2-4_Microchip_DS20001733L.pdf`
