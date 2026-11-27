#!/usr/bin/env python3
"""Aplica à folha hardware/modulo1/sctr_mod1.kicad_sch a passagem para "só THT" (26/11/2026).

Registro da edição (o KiCad precisa estar fechado). Recusa rodar se o U2 já não estiver na folha.

O que faz:
  1. Valor, footprint e datasheet de todos os componentes passam a ser os de circuito.py
     (footprints *_CNC de hardware/lib/sctr.pretty; U1 MCP6002-I/P em PDIP-8).
  2. U1: lib_id MCP6002-xSN -> MCP6002-xP (mesma pinagem).
  3. Retira U2 (SN74LVC1G66) e C9 com os símbolos de alimentação e os fios que só serviam a eles.
  4. Acrescenta o degrau por relé reed: K1 (SH1NAC-5V), D14 (1N4148), Q1 (2N3904), R21 (1K2) e +5V.
  5. Liga o pino 28 (5V) da WeAct ao +5V (tira o marcador de não conexão).
Depois: kicad-cli sch erc e compara_netlist.py.
"""
import copy
import os
import sys
import uuid

from circuito import COMPONENTES
from sexpr import Q, dump, filho, filhos, parse

AQUI = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_sch")
LIBS = "/usr/share/kicad/symbols"
NS = uuid.UUID("6f1d2c3e-0000-4000-8000-5c7400000002")


def uid(s):
    return Q(str(uuid.uuid5(NS, s)))


def n(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


# ---------------------------------------------------------------------------------------------
# Símbolos de biblioteca embutidos (achatados quando usam "extends")
# ---------------------------------------------------------------------------------------------
_cache = {}


def _lib(nome):
    if nome not in _cache:
        arv = parse(open(os.path.join(LIBS, nome + ".kicad_sym"), encoding="utf-8").read())
        _cache[nome] = {s[1]: s for s in filhos(arv, "symbol")}
    return _cache[nome]


def simbolo_embutido(lib_id):
    lib, nome = lib_id.split(":")
    syms = _lib(lib)
    filho_ = copy.deepcopy(syms[nome])
    ext = filho(filho_, "extends")
    if ext is None:
        base = filho_
    else:
        pai = copy.deepcopy(syms[ext[1]])
        assert filho(pai, "extends") is None, "herança em dois níveis não tratada"
        # propriedades do pai, sobrescritas pelas do filho com o mesmo nome (como o KiCad faz)
        props = filhos(pai, "property")
        for p in filhos(filho_, "property"):
            k = next((i for i, q in enumerate(props) if q[1] == p[1]), None)
            if k is None:
                props.append(p)
            else:
                props[k] = p
        base = [x for x in pai if not (isinstance(x, list) and x[0] == "property")]
        i = next(k for k, x in enumerate(base) if isinstance(x, list) and x[0] == "symbol")
        base[i:i] = props
        for sub in filhos(base, "symbol"):
            sub[1] = Q(nome + sub[1][len(ext[1]):])
    base[1] = Q(lib_id)
    return base


# ---------------------------------------------------------------------------------------------
# Nós da folha
# ---------------------------------------------------------------------------------------------
def fonte(just=None):
    e = ["effects", ["font", ["size", "1.27", "1.27"]]]
    if just:
        e.append(["justify"] + just)
    return e


def propriedade(nome, valor, x, y, ang=0, oculta=False, just=None):
    p = ["property", Q(nome), Q(valor), ["at", n(x), n(y), n(ang)]]
    if oculta:
        p.append(["hide", "yes"])
    p += [["show_name", "no"], ["do_not_autoplace", "no"], fonte(just)]
    return p


def instancia(raiz, lib_id, ref, valor, x, y, rot, pinos, fp="", ds="", desc="", ref_xy=None,
              val_xy=None, power=False, ref_oculta=False):
    no = ["symbol", ["lib_id", Q(lib_id)], ["at", n(x), n(y), n(rot)], ["unit", "1"],
          ["body_style", "1"], ["exclude_from_sim", "no"],
          ["in_bom", "no" if power else "yes"], ["on_board", "no" if power else "yes"],
          ["in_pos_files", "no" if power else "yes"], ["dnp", "no"], ["uuid", uid("sym" + ref)]]
    rx, ry = ref_xy or (x, y - 3.81)
    vx, vy = val_xy or (x, y + 3.81)
    # o KiCad soma o ângulo do campo à rotação do símbolo: compensa para o texto ficar horizontal
    ang = (360 - rot) % 360 if rot in (90, 270) else 0
    just = None if power else ["left"]
    no.append(propriedade("Reference", ref, rx, ry, ang, oculta=ref_oculta, just=just))
    no.append(propriedade("Value", valor, vx, vy, ang, just=just))
    no.append(propriedade("Footprint", fp, x, y, oculta=True))
    no.append(propriedade("Datasheet", ds, x, y, oculta=True))
    no.append(propriedade("Description", desc, x, y, oculta=True))
    for p in pinos:
        no.append(["pin", Q(p), ["uuid", uid("pin" + ref + p)]])
    no.append(["instances", ["project", Q("sctr_mod1"),
                             ["path", Q("/" + raiz), ["reference", Q(ref)], ["unit", "1"]]]])
    return no


def fio(x0, y0, x1, y1):
    return ["wire", ["pts", ["xy", n(x0), n(y0)], ["xy", n(x1), n(y1)]],
            ["stroke", ["width", "0"], ["type", "default"]],
            ["uuid", uid(f"w{x0},{y0},{x1},{y1}")]]


def juncao(x, y):
    return ["junction", ["at", n(x), n(y)], ["diameter", "0"], ["color", "0", "0", "0", "0"],
            ["uuid", uid(f"j{x},{y}")]]


def label(nome, x, y, ang=0, just=("left", "bottom")):
    return ["label", Q(nome), ["at", n(x), n(y), n(ang)], fonte(list(just)), ["uuid", uid(f"l{nome}{x},{y}")]]


def ref_de(sym):
    return next(p[2] for p in filhos(sym, "property") if p[1] == "Reference")


def ponto(no):
    at = filho(no, "at")
    return round(float(at[1]), 3), round(float(at[2]), 3)


def main():
    sch = parse(open(SCH, encoding="utf-8").read())
    syms = filhos(sch, "symbol")
    if not any(ref_de(s) == "U2" for s in syms):
        sys.exit("U2 não está na folha: a mudança THT já foi aplicada. Nada feito.")
    raiz = filho(sch, "uuid")[1]
    comp = {c["ref"]: c for c in COMPONENTES}

    # 1-2. valores, footprints, datasheets e lib_id do U1
    for s in syms:
        ref = ref_de(s)
        if ref not in comp or ref.startswith("#"):
            continue
        c = comp[ref]
        for p in filhos(s, "property"):
            if p[1] == "Value":
                p[2] = Q(c["valor"])
            elif p[1] == "Footprint":
                p[2] = Q(c["footprint"])
            elif p[1] == "Datasheet" and c["datasheet"]:
                p[2] = Q(c["datasheet"])
        if ref == "U1":
            filho(s, "lib_id")[1] = Q(c["simbolo"])

    # 3. retira U2, C9, seus símbolos de alimentação, fios e junção
    tirar_refs = {"U2", "C9", "#PWR32", "#PWR33", "#PWR34", "#PWR35"}
    fios_fora = {((166.37, 180.34), (168.91, 180.34)), ((191.77, 180.34), (194.31, 180.34)),
                 ((168.91, 187.96), (166.37, 187.96))}
    novo = []
    for x in sch:
        if isinstance(x, list) and x[0] == "symbol" and ref_de(x) in tirar_refs:
            continue
        if isinstance(x, list) and x[0] == "wire":
            pts = tuple((round(float(p[1]), 3), round(float(p[2]), 3)) for p in filhos(filho(x, "pts"), "xy"))
            if pts in fios_fora or tuple(reversed(pts)) in fios_fora:
                continue
        if isinstance(x, list) and x[0] == "junction" and ponto(x) == (166.37, 187.96):
            continue
        if isinstance(x, list) and x[0] == "no_connect" and ponto(x) == (289.56, 76.2):
            continue
        novo.append(x)
    sch[:] = novo
    assert sum(1 for x in sch if isinstance(x, list) and x[0] == "symbol") == len(syms) - 7

    # biblioteca embutida: tira o que não é mais usado e acrescenta o que falta
    libs = filho(sch, "lib_symbols")
    libs[:] = [x for x in libs if not (isinstance(x, list) and x[0] == "symbol" and
                                       x[1] in ("74xGxx:74LVC1G66", "Amplifier_Operational:MCP6002-xSN"))]
    presentes = {x[1] for x in filhos(libs, "symbol")}
    for lib_id in ("Amplifier_Operational:MCP6002-xP", "Relay:SILxx-1Axx-71x", "Transistor_BJT:2N3904",
                   "Diode:1N4148", "power:+5V"):
        if lib_id not in presentes:
            libs.append(simbolo_embutido(lib_id))

    # 4. degrau por relé reed (posições na grade de 1,27 mm, na área do antigo U2)
    pwr = max(int(ref_de(s)[4:]) for s in filhos(sch, "symbol") if ref_de(s).startswith("#PWR"))
    k1, d14, q1, r21 = comp["K1"], comp["D14"], comp["Q1"], comp["R21"]
    novos = [
        # K1 girado 90°: contatos 7 (172,72; 180,34) e 1 (187,96; 180,34); bobina 5 (172,72; 190,5)
        # e 3 (187,96; 190,5)
        instancia(raiz, k1["simbolo"], "K1", k1["valor"], 180.34, 185.42, 90, ["1", "3", "5", "7"],
                  k1["footprint"], k1["datasheet"], "Relé reed SPST-NA (Metaltex SH1NAC-5V)",
                  ref_xy=(173.99, 175.26), val_xy=(177.8, 175.26)),
        instancia(raiz, d14["simbolo"], "D14", d14["valor"], 180.34, 199.39, 180, ["1", "2"],
                  d14["footprint"], d14["datasheet"], "Diodo de sinal (roda-livre da bobina do K1)",
                  ref_xy=(176.53, 197.485), val_xy=(176.53, 203.2)),
        instancia(raiz, q1["simbolo"], "Q1", q1["valor"], 170.18, 208.28, 0, ["1", "2", "3"],
                  q1["footprint"], q1["datasheet"], "NPN que aciona a bobina do K1",
                  ref_xy=(175.26, 207.01), val_xy=(175.26, 209.55)),
        instancia(raiz, r21["simbolo"], "R21", r21["valor"], 161.29, 208.28, 90, ["1", "2"],
                  r21["footprint"], r21["datasheet"], "Resistor",
                  ref_xy=(159.385, 205.74), val_xy=(159.385, 211.455)),
        instancia(raiz, "power:+5V", f"#PWR{pwr + 1}", "+5V", 191.77, 190.5, 0, ["1"],
                  desc='Power symbol creates a global label with name "+5V"', power=True,
                  ref_oculta=True, val_xy=(191.77, 186.69)),
        instancia(raiz, "power:GND", f"#PWR{pwr + 2}", "GND", 172.72, 213.36, 0, ["1"],
                  desc='Power symbol creates a global label with name "GND" , ground', power=True,
                  ref_oculta=True, val_xy=(172.72, 217.17)),
        # 5. pino 28 (5V) da WeAct
        instancia(raiz, "power:+5V", f"#PWR{pwr + 3}", "+5V", 297.18, 76.2, 0, ["1"],
                  desc='Power symbol creates a global label with name "+5V"', power=True,
                  ref_oculta=True, val_xy=(297.18, 72.39)),
    ]
    ligacoes = [
        fio(166.37, 180.34, 172.72, 180.34),    # GEN_X -> K1.7
        fio(187.96, 180.34, 194.31, 180.34),    # K1.1 -> GEN_B
        fio(187.96, 190.5, 191.77, 190.5),      # K1.3 -> +5V
        fio(187.96, 190.5, 187.96, 199.39),     # K1.3 -> D14 K
        fio(187.96, 199.39, 184.15, 199.39),
        fio(172.72, 190.5, 172.72, 199.39),     # K1.5 (BOBINA) -> D14 A / Q1 C
        fio(172.72, 199.39, 176.53, 199.39),
        fio(172.72, 199.39, 172.72, 203.2),
        fio(153.67, 208.28, 157.48, 208.28),    # DEGRAU -> R21.1
        fio(289.56, 76.2, 297.18, 76.2),        # WeAct 5V -> +5V
        juncao(187.96, 190.5),
        juncao(172.72, 199.39),
        label("DEGRAU", 153.67, 208.28, 180, ("right", "bottom")),
    ]
    i = next(k for k, x in enumerate(sch) if isinstance(x, list) and x[0] == "sheet_instances")
    sch[i:i] = ligacoes + novos

    with open(SCH, "w", encoding="utf-8") as f:
        f.write(dump(sch) + "\n")
    print("folha atualizada:", SCH)


if __name__ == "__main__":
    main()
