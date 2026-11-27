# Placa só com THT – Etapa 2: esquemático, footprints e cálculos

**26/11/2026.** Esta etapa parte das decisões do usuário:
- Degrau por **relé reed Metaltex SH1NAC-5V**.
- Passo dos axiais de 10,16 mm (resistores) e 20,32 mm (ferrite).
- Regra da Seção 6 do levantamento mantida: anel ≥ 0,6 mm, furo de 0,8 mm (terminais finos), 1,0 mm (barras),
  1,1 mm (botão).
- Jack com furo redondo de 1,3 mm.
- **DEGRAU no GPIO3** (pino 4 da WeAct), como já estava na folha desde o commit `e6323a8`.

A placa (`.kicad_pcb`) **não foi tocada**: ela é atualizada pelo usuário com "Update PCB from Schematic".

## Resultado

| Conferência | Resultado |
|---|---|
| `kicad-cli sch erc --severity-all` | **0 violações** |
| `compara_netlist.py` | **0 divergências** (54 componentes, 27 redes) |
| `compara_netlist.py --autoteste` | OK |
| `hardware/calc/verifica_tht.py` | todas as verificações OK |

## Arquivos

- `hardware/lib/gera_footprints_tht.py` → 14 footprints `sctr:*_CNC`.
  - 10 são derivados da biblioteca padrão, com pad = furo + 1,2 mm.
  - 4 são desenhados pelo datasheet: ferrite Fair-Rite, KEMET C320, TDK FG16 e relé Metaltex SH.
- `hardware/esquematico/circuito.py`: footprints `_CNC`, códigos de compra nas observações e U1 MCP6002-I/P.
  - Saem U2 e C9.
  - Entram K1, Q1, D14 e R21.
  - Redes novas +5V, BOBINA e Q1_B; DEGRAU no pino 4.
- `hardware/esquematico/aplica_tht.py`: registro da edição feita no `.kicad_sch` com o KiCad fechado. Recusa
  rodar de novo.
- Instruções (`*.md`) e `netlist_referencia.csv` regenerados por `gera_instrucoes.py`.

## Circuito do degrau

```text
GEN_X ── K1 contato 7 ─/ ─ K1 contato 1 ── GEN_B        (em paralelo com R_s = R12 + R16)

+5V (pino 28 da WeAct) ─┬── K1 bobina 3
                        └── D14 1N4148 K
BOBINA ─┬── K1 bobina 5
        ├── D14 A
        └── Q1 2N3904 C ; Q1 E = GND
DEGRAU (GPIO3) ─┬── R14 4K7 ── GND
                └── R21 1K2 ── Q1 B
```

- O R21 passou de 1K5 (proposto na etapa 1) para **1K2**. Com 1K5, a corrente de base mínima ficava em
  1,19 mA contra os 1,17 mA necessários para β forçado = 10. Com 1K2 sobe para 1,49 mA, e o GPIO fornece
  no máximo 2,75 mA.
- Os contatos 1 e 7 do relé são equivalentes. Na folha, o 7 vai ao GEN_X e o 1 ao GEN_B, para encurtar
  os fios.

## Cálculos (`hardware/calc/verifica_tht.py`)

| Item | Resultado | Fonte do limite |
|---|---|---|
| 3. MCP6002 com X/B entre −0,39 e 3,69 V | Dentro de VSS − 1,0 a VDD + 1,0 V; corrente ≤ 39 µA (limite ±2 mA) | `MCP6001-2-4…DS20001733L.pdf` p.3 |
| 3. Contato do K1 | ≤ 4,08 V e ≤ 7,7 mA (limites 200 VCC e 0,5 A); sem relação com o 3V3A | `Metaltex_SH_rele_reed.pdf` |
| 4. RC do ADC (4,7 kΩ ± 1 %, 4,7 nF C0G ± 5 %) | f_c de 6794 a 7661 Hz (nominal 7205 Hz); atenuação em 600 Hz ≤ 0,388 %; fase ≤ 5,05° | `KEMET…C1049.pdf` p.1 e p.4; `Yageo_MFR.pdf` p.2 |
| 4. Acoplamento CA (RI-03) | Relé fechado, C8 − 20 %: 0,827 Hz ≤ 1,6 Hz | Premissa: C8 genérico −20 % (K2) |
| 5. Buffer Vmid (100 Ω + 10 µF MLCC) | f_z = 159 Hz ≪ GBW = 1 MHz; perda de fase na cruzamento < 0,01° para qualquer R_O e qualquer ESR | DS20001733L p.4 (GBW, PM) e p.14 (Fig. 4-4 só até 10 nF) |
| 6. Degrau (RF-15) | Razão de 1,976 a 2,016 (+97,6 % a +101,6 %), com os cantos de ±1 % e R_on ≤ 0,15 Ω. Sem salto CC | Metaltex SH; Yageo MFR |
| Acionamento | Bobina ≥ 4,55 V (opera com 3,8 V), ≤ 11,7 mA; Q1 saturado; diodo ok; no reset o GPIO3 não tem pull e o R14 dá 0 V | 2N3904 p.1–2; 1N4148 p.1; ESP32-C6 Tab. 2-2 p.17 e Tab. 5-4 p.65 |
| 7. Orçamento | +11,7 mA no 5 V (bobina); +2,8 mA no 3V3 (base) | — |

## Pendências e riscos

1. **Bancada:**
   - Degrau no Vmid, para confirmar a estabilidade com 10 µF, fora da Fig. 4-4.
   - Repique do relé, que o datasheet não informa.
   - Tempo de desoperação com o diodo de roda-livre.
2. **Premissas sem datasheet:** VBUS de 4,75 a 5,25 V (norma USB); C8 com −20 %; R_g = 50 Ω.
3. **Catálogo TDK FG** não baixado (o servidor bloqueia download por script). As dimensões do FG16 e do FG18
   vêm da página do produto TDK. Para citar página e tabela, baixar o PDF pelo navegador e salvar em
   `datasheets/`.
4. **Footprints `_CNC`:** como os pads cresceram, a serigrafia herdada dos footprints padrão pode encostar
   nos pads. Isso aparece como aviso "silk over copper" no DRC; a serigrafia é só documentação (Seção 6).
5. **Placa:** "Update PCB from Schematic" no KiCad, pelo usuário. Depois, DRC.
6. **Mudanças no TR-01, no CONTEXTO e no `hardware/CLAUDE.md`:** ficam para a etapa 3.
