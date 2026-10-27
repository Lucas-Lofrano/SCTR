#!/usr/bin/env python3
"""Gera as instruções de desenho (um .md por subcircuito + README.md) e a netlist de referência
(netlist_referencia.csv) a partir de circuito.py. Não editar os .md à mão: editar circuito.py ou
este arquivo e rodar de novo.
"""
import csv
import os

from circuito import (ALIMENTACAO, COMPONENTES, LABELS, NAO_CONECTADOS, PINOS_WEACT,
                      SUBCIRCUITOS, confere)

AQUI = os.path.dirname(os.path.abspath(__file__))

NOMES_PINO = {
    "Diode:BAT85": {"1": "K", "2": "A"},
    "Diode:1N5819": {"1": "K", "2": "A"},
    "Device:D_Zener": {"1": "K", "2": "A"},
    "Device:C_Polarized": {"1": "+", "2": "−"},
    "Amplifier_Operational:MCP6002-xSN": {"1": "OUT A", "2": "−IN A", "3": "+IN A", "4": "V−",
                                          "5": "+IN B", "6": "−IN B", "7": "OUT B", "8": "V+"},
    "74xGxx:74LVC1G66": {"1": "A", "2": "B", "3": "GND", "4": "C, controle", "5": "VCC"},
    "sctr:Mini560_5V": {"1": "IN+", "2": "IN−", "3": "OUT+", "4": "OUT−"},
    "sctr:WeAct_ESP32-C6-Mini": PINOS_WEACT,
}

DIAGRAMAS = {
    "01_alimentacao": r"""
J4.1 (+) ── VIN_EXT ── F1 MF-R050 ── VIN_F ──|>|── VIN_P ─┬──────────┬──────────┬──────────┐
                                           D9 1N5819      │          │          │          │
                                           (A → K)    D11 P6KE22A  C12 100u   #FLG01    M1 IN+
                                                      (K em VIN_P) (+ em VIN_P)
                                                          │          │
J4.2 ── GND                                              GND        GND        M1 IN− ── GND

M1 OUT+ ── 5V_EXT ──|>|── 5V_EXT_D ── JP4 (EXT) ── +5V          M1 OUT− ── GND
                  D10 1N5819                                    #FLG02 em GND
""",
    "02_vmid_3v3a": r"""
+3V3 ── FB1 ── +3.3VA ─┬── C10 10u ── GND          #FLG03 e TP5 em +3.3VA
                       ├── C11 100n ── GND
                       ├── C6 100n ── GND          (junto do pino 8 do U1)
                       └── R7 10k ── VMID_DIV ─┬── R8 10k ── GND
                                               ├── C5 100n ── GND
                                               └── U1A +IN (3)

U1A: OUT (1) ligado a −IN (2) → VMID_BUF ── R9 100 ── VMID ─┬── C4 10u ── GND
                                                            ├── TP4
                                                            └── R10 0 ── VMID_S ── R11 4k7 ── ADC_VMID ── C7 4n7 ── GND
U1C (alimentação): V+ (8) = +3.3VA ; V− (4) = GND
""",
    "03_canais": r"""
Canal A (repetir para B e C com as referências da tabela):

J1.T ── SCT_A ─┬── R1 150 1% ── VMID
               ├── JP1.1
               └── R18 0 (DNP) ── RING_A ── J1.R
J1.S ── VMID

JP1.2 ── SEL_A ── R4 4k7 ── ADC_A ─┬── C1 4n7 C0G ── GND
JP1.3 ── BUS_TESTE                 ├── D1 BAT85S: A em ADC_A, K em +3.3VA
                                   ├── D2 BAT85S: K em ADC_A, A em GND
                                   └── TP6
""",
    "04_gerador_degrau": r"""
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
""",
    "05_controlador_conectores": r"""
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
""",
}

OBJETIVOS = {
    "01_alimentacao": "Entrada externa de 9 a 18 V (borne → PTC → diodo de polaridade → TVS → "
                      "100 µF → Mini560 5 V → diodo → jumper EXT → pino 5V da WeAct). Requisitos: "
                      "RS-01, RS-03, RS-04.",
    "02_vmid_3v3a": "Alimentação analógica 3V3A (ferrite a partir do 3V3 da WeAct) e referência "
                    "Vmid = 3V3A/2 com buffer MCP6002-A; opção de medir Vmid no GPIO3. "
                    "Requisitos: RR-04, RF-02.",
    "03_canais": "Três canais iguais: jack P2 do SCT-013 → burden 150 Ω (sempre no jack) → "
                 "jumper SCT/barramento → RC 4,7 kΩ + 4,7 nF → pino do ADC, com grampeamento "
                 "BAT85S. Requisitos: RI-01, RI-02, RR-04, RS-02, RS-05, RA-05.",
    "04_gerador_degrau": "Entrada do gerador com acoplamento CA e proteção a ±10 V, degrau de +100 % "
                         "pela chave SN74LVC1G66 (GPIO23) e buffer MCP6002-B que gera o barramento de "
                         "teste. Requisitos: RI-03, RS-05, RF-15.",
    "05_controlador_conectores": "WeAct ESP32-C6-Mini (barras fêmea 1×15), conector de tempos J7, "
                                 "UART opcional J8 e pontos de GND. Requisitos: RR-01, RR-05, RI-04, "
                                 "RF-16 (LED da própria WeAct).",
}


def tipo_rede(n):
    if n in ALIMENTACAO:
        return "símbolo de alimentação"
    if n in LABELS:
        return "label"
    return "fio"


def md_sub(chave, titulo):
    comps = [c for c in COMPONENTES if c["sub"] == chave]
    linhas = [f"# {titulo}", "", OBJETIVOS[chave], "", "## Diagrama de ligação", "", "```text",
              DIAGRAMAS[chave].strip("\n"), "```", "", "## Componentes", "",
              "| Ref. | Símbolo | Valor | Footprint | Observação |", "|---|---|---|---|---|"]
    for c in comps:
        obs = c["nota"] + (" **DNP.**" if c["dnp"] else "")
        fp = f"`{c['footprint']}`" if c["footprint"] else "(vazio)"
        linhas.append(f"| {c['ref']} | `{c['simbolo']}` | {c['valor']} | {fp} | {obs} |")
    linhas += ["", "## Ligações (pino → rede)", "",
               "Tipo: **label** = label de rede com o nome exato; **símbolo de alimentação** = "
               "GND, +5V, +3V3 ou +3.3VA; **fio** = ligação local (nome só de referência).", "",
               "| Ref. | Pino | Rede | Tipo |", "|---|---|---|---|"]
    for c in comps:
        nomes = NOMES_PINO.get(c["simbolo"], {})
        for p, n in c["ligacoes"].items():
            if c["ref"] == "U1" and chave == "02_vmid_3v3a" and p in ("5", "6", "7"):
                continue
            pn = f"{p} ({nomes[p]})" if p in nomes else p
            linhas.append(f"| {c['ref']} | {pn} | {n} | {tipo_rede(n)} |")
    if chave == "04_gerador_degrau":
        linhas += ["| U1 | 5 (+IN B) | GEN_BUF_IN | fio |", "| U1 | 6 (−IN B) | BUS_TESTE | label |",
                   "| U1 | 7 (OUT B) | BUS_TESTE | label |", "",
                   "A unidade B do U1 (MCP6002) é colocada aqui; o U1 está na tabela do "
                   "subcircuito 02."]
    if chave == "05_controlador_conectores":
        nc = ", ".join(f"{p} ({PINOS_WEACT[p]})" for p in NAO_CONECTADOS["U3"])
        linhas += ["", f"**Marcador de não conexão (X, tecla Q) nos pinos do U3:** {nc}."]
    ds = sorted({c["datasheet"] for c in comps if c["datasheet"]})
    if ds:
        linhas += ["", "## Campo Datasheet", ""] + [f"- `{d}`" for d in ds]
    return "\n".join(linhas) + "\n"


README = """# Esquemático do Módulo 1: instruções de desenho

Gerado por `gera_instrucoes.py` a partir de `circuito.py` (fonte única). As decisões de valor estão em
`hardware/etapa1_levantamento.md` (rev. 2, Seção 4). Os cálculos de verificação são da etapa 4.

## Folha

- Projeto: `hardware/modulo1/sctr_mod1.kicad_pro` (KiCad 10). Folha única **A3 paisagem**, já com o bloco de
  título preenchido.
- As tabelas de biblioteca do projeto já incluem `sctr` (símbolos `sctr:WeAct_ESP32-C6-Mini` e
  `sctr:Mini560_5V`; footprints `sctr:WeAct_ESP32-C6-Mini` e `sctr:Fuse_Bourns_MF-R050`).

Disposição sugerida (sinal da esquerda para a direita; alimentação em cima):

```text
┌────────────────────────────────────────────────────────────────────────────────────────┐
│  01 Alimentação              02 Vmid e 3V3A                  05 Controlador (U3)     │
│  (J4 … JP4)                  (FB1, U1A, R9/C4)               + J7, J8, TP9, TP10     │
│                                                                                        │
│  03 Canal A        03 Canal B        03 Canal C              04 Gerador e degrau     │
│  (J1 … TP6)        (J2 … TP7)        (J3 … TP8)              (TP1 … U1B, SW1)        │
│                                                                       [bloco título]  │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

## Arquivos (um por subcircuito)

{lista}

## Regras de desenho

1. **Referências:** usar exatamente as da tabela (ex.: `R13`, `D12`). Se usar a anotação automática, conferir
   e corrigir depois; a comparação da netlist é feita por referência.
2. **Campos:** preencher Valor, Footprint e Datasheet como nas tabelas. O M1 (Mini560) fica com o footprint
   vazio até o módulo ser comprado.
3. **Redes:**
   - **label** (tecla L, label local): nome exato. Labels nesta placa: {labels}.
   - **símbolos de alimentação** (tecla P): `power:GND`, `power:+5V`, `power:+3V3`, `power:+3.3VA`.
   - **fio**: ligação direta; label opcional (ajuda a ler, não muda a netlist).
4. **PWR_FLAG** (`power:PWR_FLAG`): um em VIN_P (#FLG01), um em GND (#FLG02) e um em +3.3VA (#FLG03).
   Sem eles o ERC acusa "entrada de alimentação sem fonte", porque essas redes são alimentadas por peças
   passivas (borne, ferrite).
5. **Não conexão:** marcador X nos pinos sem uso do U3 (lista no arquivo 05).
6. **DNP:** R18, R19 e R20 com a opção "Não montar (DNP)" marcada nas propriedades.
7. **MCP6002 (U1):** o símbolo tem 3 unidades. A (buffer de Vmid) e C (alimentação) no subcircuito 02;
   B (buffer do barramento) no subcircuito 04.

## Conferência depois do desenho

Salve o esquemático e me avise. Eu rodo:

```bash
kicad-cli sch erc hardware/modulo1/sctr_mod1.kicad_sch
python3 hardware/esquematico/compara_netlist.py
```

O comparador exporta a sua netlist e confere, para cada componente, valor e footprint, e, para cada rede,
o conjunto exato de pinos (`netlist_referencia.csv`). A leitura não altera o arquivo, mas qualquer correção
minha só é feita com o KiCad fechado.

## Folha gerada

A folha atual foi gerada por `gera_esquematico.py` (decisão do usuário em 27/10/2026), com a mesma netlist
de `circuito.py` e a disposição descrita acima. Para regenerar (com o KiCad fechado; reescreve a folha
inteira, preservando o bloco de título):

```bash
python3 hardware/esquematico/gera_esquematico.py
```

Ajustes feitos à mão no KiCad se perdem ao regenerar; depois de mexer na folha pelo KiCad, mudar o
circuito pelo KiCad e conferir com `compara_netlist.py`.

## Números do esquemático

- {n_comp} componentes (sem contar PWR_FLAG), {n_redes} redes.
"""


def main():
    r = confere()
    for chave, titulo in SUBCIRCUITOS:
        with open(os.path.join(AQUI, chave + ".md"), "w") as f:
            f.write(md_sub(chave, titulo))
    lista = "\n".join(f"- [`{k}.md`]({k}.md): {t}" for k, t in SUBCIRCUITOS)
    n_comp = len([c for c in COMPONENTES if not c["ref"].startswith("#")])
    with open(os.path.join(AQUI, "README.md"), "w") as f:
        f.write(README.format(lista=lista, labels=", ".join(f"`{x}`" for x in sorted(LABELS)),
                              n_comp=n_comp, n_redes=len(r)))
    with open(os.path.join(AQUI, "netlist_referencia.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["rede", "ref", "pino", "valor", "footprint"])
        comp = {c["ref"]: c for c in COMPONENTES}
        for n in sorted(r):
            for ref, p in sorted(r[n]):
                w.writerow([n, ref, p, comp[ref]["valor"], comp[ref]["footprint"]])
    print(f"ok: {len(SUBCIRCUITOS)} arquivos de subcircuito, {n_comp} componentes, {len(r)} redes")


if __name__ == "__main__":
    main()
