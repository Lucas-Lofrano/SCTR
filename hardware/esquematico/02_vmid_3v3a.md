# Vmid e 3V3A

Alimentação analógica 3V3A (ferrite a partir do 3V3 da WeAct) e referência Vmid = 3V3A/2 com buffer MCP6002-A. Requisitos: RR-04, RF-02.

## Diagrama de ligação

```text
+3V3 ── FB1 ── +3.3VA ─┬── C10 10uF ── GND         #FLG03 em +3.3VA ; #FLG02 em GND
                       ├── C11 100nF ── GND
                       ├── C6 100nF ── GND         (junto do pino 8 do U1)
                       └── R7 10K ── VMID_DIV ─┬── R8 10K ── GND
                                               ├── C5 100nF ── GND
                                               └── U1A +IN (3)

U1A: OUT (1) ligado a −IN (2) → VMID_BUF ── R9 100R ── VMID ── C4 10uF ── GND
U1C (alimentação): V+ (8) = +3.3VA ; V− (4) = GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| FB1 | `Device:FerriteBead_Small` | 2743009112 | `sctr:Ferrite_Axial_FairRite_2743009112_P20.32mm_CNC` | Fair-Rite 2743009112 (>= 176 ohm a 100 MHz), no lugar da BLM21PG221SN1D. |
| C10 | `Device:C` | 10uF | `sctr:C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC` | TDK FG16X7R1E106KRT06 (X7R, 25 V, 10 %). |
| C11 | `Device:C` | 100nF | `sctr:C_Rect_L4.0mm_W2.5mm_P2.50mm_CNC` | TDK FG18X7R1H104KNT06 (X7R, 50 V, 10 %). |
| #FLG02 | `power:PWR_FLAG` | PWR_FLAG | (vazio) | Indica ao ERC que GND tem fonte (a placa é alimentada só pela USB da WeAct). |
| #FLG03 | `power:PWR_FLAG` | PWR_FLAG | (vazio) | O 3V3A vem do 3V3 pela ferrite (passiva). |
| R7 | `Device:R` | 10K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-10K, 1 % (divisor do Vmid). |
| R8 | `Device:R` | 10K | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-10K, 1 % (divisor do Vmid). |
| C5 | `Device:C` | 100nF | `sctr:C_Rect_L4.0mm_W2.5mm_P2.50mm_CNC` | TDK FG18X7R1H104KNT06. |
| U1 | `Amplifier_Operational:MCP6002-xP` | MCP6002-I/P | `sctr:DIP-8_W7.62mm_CNC` | Unidade A (pinos 1-3) e unidade C (alimentação 4/8) nesta parte; unidade B (5-7) no subcircuito 04. |
| C6 | `Device:C` | 100nF | `sctr:C_Rect_L4.0mm_W2.5mm_P2.50mm_CNC` | TDK FG18X7R1H104KNT06. Desacoplamento do U1, junto do pino 8. |
| R9 | `Device:R` | 100R | `sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC` | MFR-25FBF52-100R. Isolação da carga capacitiva do buffer. |
| C4 | `Device:C` | 10uF | `sctr:C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC` | TDK FG16X7R1E106KRT06 (X7R, 25 V, 10 %). |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| FB1 | 1 | +3V3 | símbolo de alimentação |
| FB1 | 2 | +3.3VA | símbolo de alimentação |
| C10 | 1 | +3.3VA | símbolo de alimentação |
| C10 | 2 | GND | símbolo de alimentação |
| C11 | 1 | +3.3VA | símbolo de alimentação |
| C11 | 2 | GND | símbolo de alimentação |
| #FLG02 | 1 | GND | símbolo de alimentação |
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

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/Fair-Rite_2743009112.pdf`
- `${KIPRJMOD}/../../datasheets/MCP6001-2-4_Microchip_DS20001733L.pdf`
- `${KIPRJMOD}/../../datasheets/Yageo_MFR.pdf`
- `https://product.tdk.com/en/search/capacitor/ceramic/lead-mlcc/catalog`
