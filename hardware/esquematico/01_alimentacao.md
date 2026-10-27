# Alimentação

Entrada externa de 9 a 18 V (borne → PTC → diodo de polaridade → TVS → 100 µF → Mini560 5 V → diodo → jumper EXT → pino 5V da WeAct). Requisitos: RS-01, RS-03, RS-04.

## Diagrama de ligação

```text
J4.1 (+) ── VIN_EXT ── F1 MF-R050 ── VIN_F ──|>|── VIN_P ─┬──────────┬──────────┬──────────┐
                                           D9 1N5819      │          │          │          │
                                           (A → K)    D11 P6KE22A  C12 100u   #FLG01    M1 IN+
                                                      (K em VIN_P) (+ em VIN_P)
                                                          │          │
J4.2 ── GND                                              GND        GND        M1 IN− ── GND

M1 OUT+ ── 5V_EXT ──|>|── 5V_EXT_D ── JP4 (EXT) ── +5V          M1 OUT− ── GND
                  D10 1N5819                                    #FLG02 em GND
```

## Componentes

| Ref. | Símbolo | Valor | Footprint | Observação |
|---|---|---|---|---|
| J4 | `Connector:Screw_Terminal_01x02` | VIN 9-18V | `TerminalBlock_Phoenix:TerminalBlock_Phoenix_MPT-0,5-2-2.54_1x02_P2.54mm_Horizontal` | Borne 2 vias, passo 2,54 mm (Phoenix MPT 0,5 ou equivalente; escolha do usuário). Pino 1 = +. |
| F1 | `Device:Polyfuse` | MF-R050 | `sctr:Fuse_Bourns_MF-R050` | 0,5 A hold / 1,0 A trip / 60 V. |
| D9 | `Diode:1N5819` | 1N5819 | `Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal` | Proteção de polaridade (K = VIN_P). |
| D11 | `Device:D_Zener` | P6KE22A | `Diode_THT:D_DO-15_P12.70mm_Horizontal` | TVS unidirecional (símbolo de Zener; K = VIN_P, A = GND). |
| C12 | `Device:C_Polarized` | 100u/25V | `Capacitor_THT:CP_Radial_D6.3mm_P2.50mm` | Eletrolítico; conferir diâmetro/passo da peça comprada. |
| M1 | `sctr:Mini560_5V` | Mini560_5V | (vazio) | Footprint pendente (depende do módulo comprado); deixar o campo vazio. |
| D10 | `Diode:1N5819` | 1N5819 | `Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal` | "OU" com a USB (K = 5V_EXT_D). |
| JP4 | `Connector_Generic:Conn_01x02` | EXT | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` | Jumper EXT: aberto com a USB num PC até o teste reverso do U4 (PA-01). |
| #FLG01 | `power:PWR_FLAG` | PWR_FLAG | (vazio) | Indica ao ERC que VIN_P tem fonte (entrada externa). |
| #FLG02 | `power:PWR_FLAG` | PWR_FLAG | (vazio) | Indica ao ERC que GND tem fonte. |

## Ligações (pino → rede)

Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).

| Ref. | Pino | Rede | Tipo |
|---|---|---|---|
| J4 | 1 | VIN_EXT | fio |
| J4 | 2 | GND | símbolo de alimentação |
| F1 | 1 | VIN_EXT | fio |
| F1 | 2 | VIN_F | fio |
| D9 | 1 (K) | VIN_P | label |
| D9 | 2 (A) | VIN_F | fio |
| D11 | 1 (K) | VIN_P | label |
| D11 | 2 (A) | GND | símbolo de alimentação |
| C12 | 1 (+) | VIN_P | label |
| C12 | 2 (−) | GND | símbolo de alimentação |
| M1 | 1 (IN+) | VIN_P | label |
| M1 | 2 (IN−) | GND | símbolo de alimentação |
| M1 | 3 (OUT+) | 5V_EXT | label |
| M1 | 4 (OUT−) | GND | símbolo de alimentação |
| D10 | 1 (K) | 5V_EXT_D | fio |
| D10 | 2 (A) | 5V_EXT | label |
| JP4 | 1 | 5V_EXT_D | fio |
| JP4 | 2 | +5V | símbolo de alimentação |
| #FLG01 | 1 | VIN_P | label |
| #FLG02 | 1 | GND | símbolo de alimentação |

## Campo Datasheet

- `${KIPRJMOD}/../../datasheets/1N5817-1N5819_Vishay_88525.pdf`
- `${KIPRJMOD}/../../datasheets/MF-R_Bourns.pdf`
- `${KIPRJMOD}/../../datasheets/Mini560/Mini560_5V_GogoTronics_testes.pdf`
- `${KIPRJMOD}/../../datasheets/P6KE6.8A-P6KE540A_Vishay_88369.pdf`
