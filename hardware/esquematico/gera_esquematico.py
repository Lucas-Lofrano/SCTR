#!/usr/bin/env python3
"""Gera a folha A3 do esquemático (hardware/modulo1/sctr_mod1.kicad_sch) a partir de circuito.py.

Valores, footprints e ligações vêm de circuito.py; aqui fica só a disposição na folha (posição de cada
símbolo e traçado dos fios). O cabeçalho do arquivo existente (uuid da folha, bloco de título) é
preservado; o resto é reescrito.

Registro: gerou a primeira versão completa da folha (27/10/2026). Depois o usuário reposicionou peças e
retirou pontos de teste no KiCad, e a folha passou a ser mantida lá; este script não acompanha mais a
disposição nem os pontos de teste retirados e se recusa a rodar.

Depois: kicad-cli sch erc ... e python3 compara_netlist.py.

Coordenadas em mm, na grade de 1,27 mm. Convenção do KiCad: no símbolo o eixo y aponta para cima; na
folha, para baixo. Rotação no sentido anti-horário, em graus.
"""
import os
import sys
import uuid

from circuito import COMPONENTES, NAO_CONECTADOS
from sexpr import Q, dump, filho, filhos, parse

AQUI = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_sch")
LIB_SCTR = os.path.join(AQUI, "..", "lib", "sctr.kicad_sym")
LIB_KICAD = "/usr/share/kicad/symbols"
NS = uuid.UUID("6b1f4c7e-58a3-4d0e-9a51-5c7d2e0b9f13")  # uuids determinísticos entre execuções

COMP = {c["ref"]: c for c in COMPONENTES}


def uid(*chave):
    return Q(str(uuid.uuid5(NS, "/".join(map(str, chave)))))


def r2(v):
    return round(v + 0.0, 2)


def num(v):
    v = r2(v)
    return str(int(v)) if v == int(v) else f"{v:g}"


# ---------------------------------------------------------------- bibliotecas de símbolos
_LIBS = {}


def _lib(nome):
    if nome not in _LIBS:
        caminho = LIB_SCTR if nome == "sctr" else os.path.join(LIB_KICAD, nome + ".kicad_sym")
        _LIBS[nome] = parse(open(caminho, encoding="utf-8").read())
    return _LIBS[nome]


def _simbolo(lib_id):
    lib, nome = lib_id.split(":")
    for s in filhos(_lib(lib), "symbol"):
        if s[1] == nome:
            return s
    raise KeyError(lib_id)


def simbolo_achatado(lib_id):
    """Símbolo para o bloco lib_symbols: nome 'lib:símbolo', herança (extends) resolvida."""
    lib, nome = lib_id.split(":")
    filho_ = _simbolo(lib_id)
    base = filho_
    while filho(base, "extends"):
        base = _simbolo(lib + ":" + filho(base, "extends")[1])
    props_filho = {p[1]: p for p in filhos(filho_, "property")}
    novo = ["symbol", Q(lib_id)]
    for x in base[2:]:
        if not isinstance(x, list) or x[0] == "extends":
            continue
        if x[0] == "property":
            x = props_filho.pop(x[1], x)
        elif x[0] == "symbol":  # unidades: "<base>_u_e" -> "<nome>_u_e"
            sufixo = x[1][len(base[1]):]
            x = ["symbol", Q(nome + sufixo)] + x[2:]
        novo.append(x)
    # propriedades que só o filho tem (ex.: ki_keywords)
    i = max(i for i, x in enumerate(novo) if isinstance(x, list) and x[0] == "property")
    novo[i + 1:i + 1] = list(props_filho.values())
    return novo


def pinos_lib(lib_id):
    """{(unidade, número): (x, y)} no sistema do símbolo; unidade 0 = comum a todas."""
    s = simbolo_achatado(lib_id)
    nome = lib_id.split(":")[1]
    r = {}
    for u in filhos(s, "symbol"):
        unidade = int(u[1][len(nome) + 1:].split("_")[0])
        for p in filhos(u, "pin"):
            at = filho(p, "at")
            r[(unidade, filho(p, "number")[1])] = (float(at[1]), float(at[2]))
    return r


def prop_lib(lib_id, nome):
    for p in filhos(simbolo_achatado(lib_id), "property"):
        if p[1] == nome:
            return p[2]
    return ""


# ---------------------------------------------------------------- folha
class Folha:
    def __init__(self):
        self.simbolos = []      # dicts
        self.fios = []          # ((x1, y1), (x2, y2))
        self.labels = []        # (nome, (x, y), ângulo)
        self.nc = []            # (x, y)
        self.textos = []        # (texto, (x, y), tamanho)
        self.pinpos = {}        # (ref, pino) -> (x, y)
        self.n_pwr = 0
        self.n_flg = 0
        self.lib_ids = set()

    # -- símbolos
    def _transforma(self, x, y, rot, espelho):
        if espelho == "y":
            x = -x
        if rot == 90:
            x, y = -y, x
        elif rot == 180:
            x, y = -x, -y
        elif rot == 270:
            x, y = y, -x
        return x, y

    def sym(self, ref, x, y, rot=0, unidade=1, espelho=None, lib_id=None, valor=None, txt=None):
        """Coloca um símbolo. txt = ((x, y, justif.), (x, y, justif.)) fixa referência e valor."""
        c = COMP.get(ref)
        x, y = r2(x), r2(y)
        lib_id = lib_id or c["simbolo"]
        self.lib_ids.add(lib_id)
        pinos = pinos_lib(lib_id)
        pos = {}
        for (u, n), (px, py) in pinos.items():
            if u in (0, unidade):
                dx, dy = self._transforma(px, py, rot, espelho)
                pos[n] = (r2(x + dx), r2(y - dy))
        for n, p in pos.items():
            self.pinpos[(ref, n)] = p
        self.simbolos.append(dict(ref=ref, lib_id=lib_id, x=x, y=y, rot=rot, unidade=unidade,
                                  espelho=espelho, valor=valor, pinos=pos, txt=txt))
        return pos

    def p(self, ref, pino):
        return self.pinpos[(ref, pino)]

    def pwr(self, nome, ponto):
        """Símbolo de alimentação com o pino no ponto dado (GND aponta para baixo; os demais, para cima)."""
        self.n_pwr += 1
        self.sym(f"#PWR{self.n_pwr:02d}", ponto[0], ponto[1], lib_id="power:" + nome, valor=nome)

    def flag(self, ref, ponto):
        self.sym(ref, ponto[0], ponto[1], lib_id="power:PWR_FLAG", valor="PWR_FLAG")

    # -- fios e anotações
    def fio(self, *pontos):
        for a, b in zip(pontos, pontos[1:]):
            a, b = (r2(a[0]), r2(a[1])), (r2(b[0]), r2(b[1]))
            assert a[0] == b[0] or a[1] == b[1], f"fio não ortogonal {a} -> {b}"
            assert a != b, f"fio de comprimento zero em {a}"
            self.fios.append((a, b))

    def label(self, nome, ponto, angulo=0):
        self.labels.append((nome, (r2(ponto[0]), r2(ponto[1])), angulo))

    def x(self, ponto):
        self.nc.append((r2(ponto[0]), r2(ponto[1])))

    def titulo(self, texto, ponto):
        self.textos.append((texto, ponto, 2.0))

    def nota(self, texto, ponto):
        self.textos.append((texto, ponto, 1.27))

    # -- conferências geométricas e junções
    def _pontos_de_ligacao(self):
        cont = {}
        for a, b in self.fios:
            for q in (a, b):
                cont[q] = cont.get(q, 0) + 1
        for s in self.simbolos:
            for q in s["pinos"].values():
                cont[q] = cont.get(q, 0) + 1
        return cont

    def confere_geometria(self):
        """Nenhuma ponta de fio ou de pino pode cair no meio de outro fio (ligação ambígua)."""
        pontas = set()
        for a, b in self.fios:
            pontas |= {a, b}
        for s in self.simbolos:
            pontas |= set(s["pinos"].values())
        erros = []
        for a, b in self.fios:
            for q in pontas:
                if q in (a, b):
                    continue
                if a[0] == b[0] == q[0] and min(a[1], b[1]) < q[1] < max(a[1], b[1]):
                    erros.append(f"ponto {q} no meio do fio {a}-{b}")
                if a[1] == b[1] == q[1] and min(a[0], b[0]) < q[0] < max(a[0], b[0]):
                    erros.append(f"ponto {q} no meio do fio {a}-{b}")
        # pinos de símbolos diferentes sobrepostos só onde é intencional (alimentação/TP)
        vistos = {}
        for s in self.simbolos:
            for n, q in s["pinos"].items():
                vistos.setdefault(q, []).append((s["ref"], n))
        for q, lst in vistos.items():
            reais = [r for r in lst if not r[0].startswith("#")]
            if len(reais) > 1 and not all(r[0].startswith("TP") or r[0] == lst[0][0] for r in reais[1:]):
                erros.append(f"pinos sobrepostos em {q}: {lst}")
        # label e não-conexão precisam estar numa ponta de fio ou de pino
        for nome, q, _ in self.labels:
            if q not in pontas:
                erros.append(f"label {nome} solto em {q}")
        for q in self.nc:
            if q not in pontas:
                erros.append(f"não-conexão solta em {q}")
        assert not erros, "\n".join(erros)

    def juncoes(self):
        return sorted(q for q, n in self._pontos_de_ligacao().items() if n >= 3)

    # -- escrita
    def _prop(self, nome, valor, x, y, oculta=False, justifica=None, angulo=0):
        efeitos = ["effects", ["font", ["size", "1.27", "1.27"]]]
        if justifica:
            efeitos.append(["justify", justifica])
        p = ["property", Q(nome), Q(valor), ["at", num(x), num(y), str(angulo)]]
        if oculta:
            p.append(["hide", "yes"])
        p += [["show_name", "no"], ["do_not_autoplace", "no"], efeitos]
        return p

    def _texto_pos(self, s):
        """Posição de referência e valor: ao lado de peças verticais, acima/abaixo das demais."""
        if s["txt"]:
            return s["txt"]
        xs = [q[0] for q in s["pinos"].values()] + [s["x"]]
        ys = [q[1] for q in s["pinos"].values()] + [s["y"]]
        n = len(s["pinos"])
        if n == 2 and min(xs) == max(xs):          # 2 pinos na vertical
            return (s["x"] + 2.54, s["y"] - 1.27, "left"), (s["x"] + 2.54, s["y"] + 1.27, "left")
        if n == 2 and min(ys) == max(ys):          # 2 pinos na horizontal
            return (s["x"], s["y"] - 3.81, None), (s["x"], s["y"] + 3.81, None)
        if n == 1:                                 # ponto de teste
            return (s["x"] + 1.27, s["y"] - 6.6, "left"), (s["x"] + 1.27, s["y"] - 4.6, "left")
        return (s["x"], min(ys) - 3.81, None), (s["x"], max(ys) + 3.81, None)

    def _instancia(self, s, raiz):
        ref = s["ref"]
        c = COMP.get(ref, {})
        alim = ref.startswith("#")
        valor = s["valor"] or c.get("valor") or prop_lib(s["lib_id"], "Value")
        fp = c.get("footprint", "") if c else ""
        ds = (c.get("datasheet") if c else "") or prop_lib(s["lib_id"], "Datasheet")
        (rx, ry, rj), (vx, vy, vj) = self._texto_pos(s)
        # o ângulo do campo é relativo ao símbolo; com 90 o texto fica na horizontal em peças giradas
        ang = 90 if s["rot"] in (90, 270) else 0
        if (s["rot"] + ang) % 360 == 180:  # o KiCad desvira o texto e espelha a justificação
            troca = {"left": "right", "right": "left", None: None}
            rj, vj = troca[rj], troca[vj]
        if alim:  # referência oculta; valor (nome da rede) junto do símbolo
            gnd = s["lib_id"] == "power:GND"
            rx, ry, rj = s["x"], s["y"] + (5.08 if gnd else -5.08), None
            vx, vy, vj = s["x"], s["y"] + (3.81 if gnd else -3.81), None
        no = ["symbol", ["lib_id", Q(s["lib_id"])],
              ["at", num(s["x"]), num(s["y"]), str(s["rot"])]]
        if s["espelho"]:
            no.append(["mirror", s["espelho"]])
        no += [["unit", str(s["unidade"])], ["body_style", "1"], ["exclude_from_sim", "no"],
               ["in_bom", "no" if alim else "yes"], ["on_board", "no" if alim else "yes"],
               ["in_pos_files", "no" if alim else "yes"], ["dnp", "yes" if c.get("dnp") else "no"],
               ["uuid", uid("sym", ref, s["unidade"])],
               self._prop("Reference", ref, rx, ry, oculta=alim, justifica=rj, angulo=ang),
               self._prop("Value", valor, vx, vy, oculta=s["lib_id"] == "power:PWR_FLAG", justifica=vj,
                          angulo=ang),
               self._prop("Footprint", fp, s["x"], s["y"], oculta=True),
               self._prop("Datasheet", ds, s["x"], s["y"], oculta=True),
               self._prop("Description", prop_lib(s["lib_id"], "Description"), s["x"], s["y"], oculta=True)]
        for n in sorted(s["pinos"], key=lambda k: (len(k), k)):
            no.append(["pin", Q(n), ["uuid", uid("pin", ref, s["unidade"], n)]])
        no.append(["instances", ["project", Q("sctr_mod1"),
                                 ["path", Q("/" + raiz), ["reference", Q(ref)], ["unit", str(s["unidade"])]]]])
        return no

    def escreve(self, caminho, cabecalho):
        self.confere_geometria()
        raiz = filho(cabecalho, "uuid")[1]
        doc = ["kicad_sch"]
        for chave in ("version", "generator", "generator_version", "uuid", "paper", "title_block"):
            x = filho(cabecalho, chave)
            if x:
                if chave == "uuid":
                    x = ["uuid", Q(x[1])]
                doc.append(x)
        doc.append(["lib_symbols"] + [simbolo_achatado(i) for i in sorted(self.lib_ids)])
        for q in self.juncoes():
            doc.append(["junction", ["at", num(q[0]), num(q[1])], ["diameter", "0"],
                        ["color", "0", "0", "0", "0"], ["uuid", uid("junction", *q)]])
        for q in self.nc:
            doc.append(["no_connect", ["at", num(q[0]), num(q[1])], ["uuid", uid("nc", *q)]])
        for a, b in self.fios:
            doc.append(["wire", ["pts", ["xy", num(a[0]), num(a[1])], ["xy", num(b[0]), num(b[1])]],
                        ["stroke", ["width", "0"], ["type", "default"]], ["uuid", uid("wire", *a, *b)]])
        for nome, q, ang in self.labels:
            just = {0: "left", 90: "left", 180: "right", 270: "right"}[ang]
            doc.append(["label", Q(nome), ["at", num(q[0]), num(q[1]), str(ang)],
                        ["effects", ["font", ["size", "1.27", "1.27"]], ["justify", just, "bottom"]],
                        ["uuid", uid("label", nome, *q)]])
        for texto, q, tam in self.textos:
            fonte = ["font", ["size", num(tam), num(tam)]]
            if tam > 1.5:
                fonte.append(["bold", "yes"])
            doc.append(["text", Q(texto), ["exclude_from_sim", "no"], ["at", num(q[0]), num(q[1]), "0"],
                        ["effects", fonte, ["justify", "left", "bottom"]], ["uuid", uid("text", texto)]])
        for s in self.simbolos:
            doc.append(self._instancia(s, raiz))
        doc.append(["sheet_instances", ["path", Q("/"), ["page", Q("1")]]])
        doc.append(["embedded_fonts", "no"])
        with open(caminho, "w", encoding="utf-8") as f:
            f.write(dump(doc) + "\n")


# ---------------------------------------------------------------- disposição
def alimentacao(f):
    f.titulo("01 Alimentação: entrada externa de 9 a 18 V", (25.4, 38.1))
    y = 50.8
    f.sym("J4", 30.48, y, espelho="y")                 # pinos à direita
    f.sym("F1", 43.18, y, rot=90, txt=((43.18, y - 6.35, None), (43.18, y - 3.81, None)))
    f.sym("D9", 54.61, y, rot=180)                     # A à esquerda, K à direita
    f.sym("D11", 63.5, y + 3.81, rot=270,              # K em cima (VIN_P)
          txt=((60.96, y + 6.35, "right"), (60.96, y + 8.89, "right")))
    f.sym("C12", 71.12, y + 3.81)                      # + em cima
    f.sym("M1", 101.6, y + 2.54)
    f.sym("D10", 125.73, y, rot=180)
    f.sym("JP4", 133.35, y - 5.08, rot=90,             # pinos para baixo, com a ponta na linha
          txt=((138.43, y - 6.35, "left"), (138.43, y - 3.81, "left")))
    f.fio(f.p("J4", "1"), f.p("F1", "1"))
    f.fio(f.p("F1", "2"), f.p("D9", "2"))
    f.fio(f.p("D9", "1"), f.p("D11", "1"), f.p("C12", "1"), (74.93, y), (80.01, y), f.p("M1", "1"))
    f.flag("#FLG01", (74.93, y))
    f.label("VIN_P", (80.01, y))
    f.fio(f.p("J4", "2"), (40.64, y + 2.54), (40.64, y + 5.08))
    f.pwr("GND", (40.64, y + 5.08))
    f.fio((40.64, y + 5.08), (45.72, y + 5.08))
    f.flag("#FLG02", (45.72, y + 5.08))
    f.pwr("GND", f.p("D11", "2"))
    f.pwr("GND", f.p("C12", "2"))
    f.fio(f.p("M1", "2"), (86.36, y + 5.08), (86.36, y + 7.62))
    f.pwr("GND", (86.36, y + 7.62))
    f.fio(f.p("M1", "4"), (116.84, y + 5.08), (116.84, y + 7.62))
    f.pwr("GND", (116.84, y + 7.62))
    f.fio(f.p("M1", "3"), (116.84, y), f.p("D10", "2"))
    f.label("5V_EXT", (116.84, y))
    f.fio(f.p("D10", "1"), f.p("JP4", "1"))
    f.fio(f.p("JP4", "2"), (147.32, y))
    f.pwr("+5V", (147.32, y))


def vmid_3v3a(f):
    f.titulo("02 Vmid e 3V3A", (152.4, 38.1))
    y = 50.8
    f.sym("FB1", 157.48, y, rot=90)
    f.pwr("+3V3", (152.4, y))
    f.fio((152.4, y), f.p("FB1", "1"))
    f.fio(f.p("FB1", "2"), (170.18, y), (175.26, y), (180.34, y), (185.42, y))
    f.pwr("+3.3VA", (170.18, y))
    f.flag("#FLG03", (175.26, y))
    f.sym("TP5", 185.42, y)
    f.sym("C10", 170.18, y + 7.62)
    f.sym("C11", 180.34, y + 7.62)
    f.fio((170.18, y), f.p("C10", "1"))
    f.fio((180.34, y), f.p("C11", "1"))
    f.pwr("GND", f.p("C10", "2"))
    f.pwr("GND", f.p("C11", "2"))
    # MCP6002: desacoplamento e unidade de alimentação
    f.sym("C6", 193.04, y + 7.62)
    f.pwr("+3.3VA", f.p("C6", "1"))
    f.pwr("GND", f.p("C6", "2"))
    f.sym("U1", 208.28, y + 7.62, unidade=3,
          txt=((210.82, y + 6.35, "left"), (210.82, y + 8.89, "left")))
    f.pwr("+3.3VA", f.p("U1", "8"))
    f.pwr("GND", f.p("U1", "4"))
    # divisor e buffer (unidade A)
    y2 = 88.9
    f.sym("R7", 157.48, y2 - 8.89, txt=((154.94, y2 - 10.16, "right"), (154.94, y2 - 7.62, "right")))
    f.sym("R8", 157.48, y2 + 2.54, txt=((154.94, y2 + 1.27, "right"), (154.94, y2 + 3.81, "right")))
    f.pwr("+3.3VA", f.p("R7", "1"))
    f.pwr("GND", f.p("R8", "2"))
    f.sym("C5", 165.1, y2 + 2.54)
    f.pwr("GND", f.p("C5", "2"))
    f.sym("U1", 187.96, y2, unidade=1)
    no_div = (157.48, y2 - 2.54)
    f.fio(f.p("R7", "2"), no_div, f.p("R8", "1"))
    f.fio(no_div, (165.1, y2 - 2.54), f.p("U1", "3"))
    f.fio((165.1, y2 - 2.54), f.p("C5", "1"))
    f.fio(f.p("U1", "2"), (177.8, y2 + 2.54), (177.8, y2 + 8.89), (198.12, y2 + 8.89), (198.12, y2))
    f.fio(f.p("U1", "1"), (198.12, y2))
    f.sym("R9", 204.47, y2, rot=90)
    f.fio((198.12, y2), f.p("R9", "1"))
    no_vmid = (213.36, y2)
    f.fio(f.p("R9", "2"), no_vmid)
    f.sym("TP4", 213.36, y2, txt=((212.09, y2 - 6.6, "right"), (212.09, y2 - 4.6, "right")))
    f.sym("C4", 213.36, y2 + 10.16)
    f.fio(no_vmid, (213.36, y2 + 5.08), f.p("C4", "1"))
    f.label("VMID", (213.36, y2 + 5.08))
    f.pwr("GND", f.p("C4", "2"))
    f.sym("R10", 219.71, y2, rot=90)
    f.sym("R11", 231.14, y2, rot=90)
    f.fio(no_vmid, f.p("R10", "1"))
    f.fio(f.p("R10", "2"), f.p("R11", "1"))
    no_adc = (237.49, y2)
    f.fio(f.p("R11", "2"), no_adc)
    f.label("ADC_VMID", no_adc)
    f.sym("C7", 237.49, y2 + 7.62)
    f.fio(no_adc, f.p("C7", "1"))
    f.pwr("GND", f.p("C7", "2"))


def canais(f):
    f.titulo("03 Canais de medição A, B e C", (25.4, 116.84))
    for i, (fase, j, r0, rb, jp, rs, cc, dh, dl, tp) in enumerate([
            ("A", "J1", "R18", "R1", "JP1", "R4", "C1", "D1", "D2", "TP6"),
            ("B", "J2", "R19", "R2", "JP2", "R5", "C2", "D3", "D4", "TP7"),
            ("C", "J3", "R20", "R3", "JP3", "R6", "C3", "D5", "D6", "TP8")]):
        x0, y0 = 22.86 + 91.44 * i, 132.08
        ys = y0 + 2.54                                  # linha do secundário (ponta do jack)
        f.sym(j, x0, y0)
        # corpo do jack em VMID
        f.fio(f.p(j, "S"), (x0 + 7.62, y0 - 2.54), (x0 + 7.62, y0 - 7.62))
        f.label("VMID", (x0 + 7.62, y0 - 7.62))
        # anel -> R0 (DNP) -> linha do secundário
        f.sym(r0, x0 + 12.7, y0, rot=90,
              txt=((x0 + 12.7, y0 - 5.08, None), (x0 + 12.7, y0 - 2.54, None)))
        f.fio(f.p(j, "R"), f.p(r0, "1"))
        no_a, no_b = (x0 + 20.32, ys), (x0 + 27.94, ys)
        f.fio(f.p(r0, "2"), (x0 + 20.32, y0), no_a)
        # ponta -> burden -> jumper
        f.sym(rb, x0 + 27.94, ys + 6.35)
        f.sym(jp, x0 + 38.1, ys - 5.08, rot=90,         # pinos para baixo: 1, 2, 3 da esquerda p/ direita
              txt=((x0 + 43.18, ys - 6.35, "left"), (x0 + 43.18, ys - 3.81, "left")))
        f.fio(f.p(j, "T"), no_a, no_b, f.p(jp, "1"))
        f.fio(no_b, f.p(rb, "1"))
        f.fio(f.p(rb, "2"), (x0 + 27.94, ys + 12.7))
        f.label("VMID", (x0 + 27.94, ys + 12.7))
        f.fio(f.p(jp, "3"), (x0 + 40.64, ys + 2.54), (x0 + 45.72, ys + 2.54))
        f.label("BUS_TESTE", (x0 + 45.72, ys + 2.54))
        # seleção -> RC -> ADC, com grampeamento
        ya = ys + 7.62
        f.sym(rs, x0 + 45.72, ya, rot=90)
        f.fio(f.p(jp, "2"), (x0 + 38.1, ya), f.p(rs, "1"))
        f.sym(cc, x0 + 53.34, ya + 7.62)
        f.sym(dh, x0 + 63.5, ya - 3.81, rot=270)        # K em cima (3V3A), A na linha do ADC
        f.sym(dl, x0 + 68.58, ya + 3.81, rot=270)       # K na linha do ADC, A em baixo (GND)
        fim = (x0 + 76.2, ya)
        f.fio(f.p(rs, "2"), (x0 + 53.34, ya), f.p(dh, "2"), f.p(dl, "1"), fim)
        f.fio((x0 + 53.34, ya), f.p(cc, "1"))
        f.pwr("GND", f.p(cc, "2"))
        f.pwr("+3.3VA", f.p(dh, "1"))
        f.pwr("GND", f.p(dl, "2"))
        f.sym(tp, fim[0], fim[1])
        f.label("ADC_" + fase, fim)


def gerador(f):
    f.titulo("04 Entrada do gerador e degrau", (25.4, 187.96))
    y = 203.2
    f.sym("TP1", 30.48, y)
    f.sym("R15", 38.1, y, rot=90)
    f.sym("C8", 48.26, y, rot=90)
    f.fio((30.48, y), f.p("R15", "1"))
    f.fio(f.p("R15", "2"), f.p("C8", "1"))
    # nó X: grampeamento e ponto A da chave
    f.sym("D12", 58.42, y - 3.81, rot=270)
    f.sym("D13", 63.5, y + 3.81, rot=270)
    f.sym("R12", 83.82, y, rot=90)
    f.sym("R16", 96.52, y, rot=90)
    no_x = (76.2, y)
    f.fio(f.p("C8", "2"), f.p("D12", "2"), f.p("D13", "1"), no_x, f.p("R12", "1"))
    f.pwr("+3.3VA", f.p("D12", "1"))
    f.pwr("GND", f.p("D13", "2"))
    f.fio(f.p("R12", "2"), f.p("R16", "1"))
    # chave em paralelo com R_s
    f.sym("U2", 91.44, y + 12.7, unidade=1, txt=((91.44, y + 5.08, None), (91.44, y + 24.13, None)))
    f.fio(no_x, (76.2, y + 12.7), f.p("U2", "1"))
    no_b = (104.14, y)
    f.fio(f.p("U2", "2"), (104.14, y + 12.7), no_b)
    f.fio(f.p("U2", "4"), (71.12, y + 20.32))
    f.label("DEGRAU", (71.12, y + 20.32), 180)
    f.sym("R14", 71.12, y + 26.67)
    f.fio((71.12, y + 20.32), f.p("R14", "1"))
    f.pwr("GND", f.p("R14", "2"))
    # alimentação da chave
    f.sym("U2", 45.72, y + 30.48, unidade=2,
          txt=((39.37, y + 29.21, "right"), (39.37, y + 31.75, "right")))
    f.pwr("+3.3VA", f.p("U2", "5"))
    f.pwr("GND", f.p("U2", "3"))
    f.sym("C9", 58.42, y + 30.48)
    f.pwr("+3.3VA", f.p("C9", "1"))
    f.pwr("GND", f.p("C9", "2"))
    # nó B: R_b para VMID, grampeamento, R_p e buffer
    f.sym("R13", 109.22, y + 7.62)
    f.sym("D7", 116.84, y - 3.81, rot=270)
    f.sym("D8", 121.92, y + 3.81, rot=270)
    f.sym("R17", 130.81, y, rot=90)
    f.fio(f.p("R16", "2"), no_b, (109.22, y), f.p("D7", "2"), f.p("D8", "1"), f.p("R17", "1"))
    f.fio((109.22, y), f.p("R13", "1"))
    f.fio(f.p("R13", "2"), (109.22, y + 13.97))
    f.label("VMID", (109.22, y + 13.97))
    f.pwr("+3.3VA", f.p("D7", "1"))
    f.pwr("GND", f.p("D8", "2"))
    f.sym("U1", 147.32, y + 2.54, unidade=2)
    f.fio(f.p("R17", "2"), f.p("U1", "5"))
    f.fio(f.p("U1", "6"), (137.16, y + 5.08), (137.16, y + 10.16), (157.48, y + 10.16), (157.48, y + 2.54))
    f.fio(f.p("U1", "7"), (157.48, y + 2.54), (162.56, y + 2.54), (170.18, y + 2.54))
    f.sym("TP3", 162.56, y + 2.54)
    f.label("BUS_TESTE", (170.18, y + 2.54))
    # terra da garra e botão
    f.sym("TP2", 30.48, y + 12.7)
    f.pwr("GND", (30.48, y + 12.7))
    f.sym("SW1", 205.74, y + 2.54)
    f.label("BOTAO", f.p("SW1", "1"), 180)
    f.fio(f.p("SW1", "2"), (213.36, y + 2.54), (213.36, y + 5.08))
    f.pwr("GND", (213.36, y + 5.08))


def controlador(f):
    f.titulo("05 Controlador e conectores", (243.84, 38.1))
    f.sym("U3", 271.78, 74.93)
    labels = {"1": "ADC_A", "2": "ADC_B", "3": "ADC_C", "4": "ADC_VMID", "8": "BOTAO",
              "16": "DEGRAU", "17": "T_PERIODICO", "18": "T_EVENTO", "22": "UART_RX", "23": "UART_TX"}
    for pino, nome in labels.items():
        f.label(nome, f.p("U3", pino), 180 if int(pino) <= 15 else 0)
    for pino in NAO_CONECTADOS["U3"]:
        f.x(f.p("U3", pino))
    # 3V3 (12, 13) e GND (14, 15) do lado esquerdo
    f.fio(f.p("U3", "12"), (251.46, 85.09))
    f.fio(f.p("U3", "13"), (251.46, 87.63), (251.46, 85.09))
    f.pwr("+3V3", (251.46, 85.09))
    f.fio(f.p("U3", "14"), (252.73, 90.17), (252.73, 92.71))
    f.fio(f.p("U3", "15"), (252.73, 92.71), (252.73, 95.25))
    f.pwr("GND", (252.73, 95.25))
    # 5V (28) e GND (29, 30) do lado direito
    f.fio(f.p("U3", "28"), (292.1, 87.63))
    f.pwr("+5V", (292.1, 87.63))
    f.fio(f.p("U3", "29"), (290.83, 90.17), (290.83, 92.71))
    f.fio(f.p("U3", "30"), (290.83, 92.71), (290.83, 95.25))
    f.pwr("GND", (290.83, 95.25))
    # J7: pontos de tempo (RI-04)
    f.sym("J7", 326.39, 59.69, txt=((326.39, 53.34, None), (330.2, 60.96, "left")))
    for pino, nome in (("1", "T_EVENTO"), ("2", "T_PERIODICO"), ("3", "DEGRAU")):
        f.label(nome, f.p("J7", pino), 180)
    f.pwr("GND", f.p("J7", "4"))
    # J8: UART opcional (pino 1 = GND, embaixo)
    f.sym("J8", 313.69, 88.9, rot=180, txt=((309.88, 87.63, "right"), (309.88, 90.17, "right")))
    f.label("UART_TX", f.p("J8", "2"))
    f.label("UART_RX", f.p("J8", "3"))
    f.pwr("GND", f.p("J8", "1"))
    # pontos de GND para as pontas de prova
    f.sym("TP9", 264.16, 109.22)
    f.pwr("GND", (264.16, 109.22))
    f.sym("TP10", 279.4, 109.22)
    f.pwr("GND", (279.4, 109.22))


def main(argv):
    sys.exit("A folha agora é mantida no KiCad; gera_esquematico.py ficou só como registro "
             "(ver README.md, seção 'Folha mantida no KiCad').")
    saida = argv[0] if argv else SCH
    cabecalho = parse(open(SCH, encoding="utf-8").read())
    f = Folha()
    alimentacao(f)
    vmid_3v3a(f)
    canais(f)
    gerador(f)
    controlador(f)
    faltam = {c["ref"] for c in COMPONENTES} - {s["ref"] for s in f.simbolos}
    assert not faltam, f"componentes sem posição: {sorted(faltam)}"
    f.escreve(saida, cabecalho)
    print("escrito:", saida)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
