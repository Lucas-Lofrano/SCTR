#!/usr/bin/env python3
"""Footprints THT para a CNC (placa de face única, sem metalização) – formato KiCad 10.

Regras (decisão do usuário em 26/11/2026; hardware/etapa1_levantamento.md, Seção 6):
  - anel >= 0,6 mm  ->  pad = furo + 1,2 mm (pads redondos; o pino 1 mantém a forma marcada);
  - furo de 0,8 mm para terminais finos, 1,0 mm para barras, 1,1 mm para o botão e 1,3 mm (redondo)
    para o jack;
  - passo dos axiais: 10,16 mm para os resistores e 20,32 mm para a ferrite.

Dois tipos de saída em sctr.pretty/ (sufixo _CNC):
  1. Derivados de /usr/share/kicad/footprints (somente leitura): mesma geometria, mesmo modelo 3D,
     só muda o furo e o tamanho dos pads.
  2. Desenhados aqui (corpo pelo datasheet), quando a biblioteca padrão não tem o corpo certo.

Uso: python3 gera_footprints_tht.py   (sobrescreve as saídas *_CNC)
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, "..", "esquematico"))
from sexpr import Q, dump, filho, filhos, parse  # noqa: E402

from gera_pecas import cabecalho_fp, fp_text, linha, pad_tht, ret  # noqa: E402

KICAD = "/usr/share/kicad/footprints"
SAIDA = os.path.join(AQUI, "sctr.pretty")
ANEL = 0.6

# (biblioteca, footprint padrão, furo novo, observação)
DERIVADOS = [
    ("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal", 0.8,
     "Resistores Yageo MFR-25 (L 6,3 x D 2,4 mm, terminal 0,55 mm; Yageo_MFR.pdf p.3)."),
    ("Package_DIP", "DIP-8_W7.62mm", 0.8, "U1 MCP6002-I/P (PDIP-8)."),
    ("Diode_THT", "D_DO-35_SOD27_P7.62mm_Horizontal", 0.8, "BAT85S e 1N4148 (DO-35)."),
    ("Capacitor_THT", "C_Radial_D6.3mm_H11.0mm_P2.50mm", 0.8, "C8 eletrolítico bipolar 22 uF/50 V."),
    ("Capacitor_THT", "C_Rect_L4.0mm_W2.5mm_P2.50mm", 0.8,
     "TDK FG18 (L 4,0 x T 2,5 mm máx., passo 2,5 mm, terminal 0,5 mm; página do produto TDK)."),
    ("Package_TO_SOT_THT", "TO-92_Inline_Wide", 0.8, "Q1 2N3904 (TO-92, terminais abertos a 2,54 mm)."),
    ("Connector_PinHeader_2.54mm", "PinHeader_1x03_P2.54mm_Vertical", 1.0, "Jumpers JP1-JP3."),
    ("Connector_PinHeader_2.54mm", "PinHeader_1x01_P2.54mm_Vertical", 1.0, "TP3 (BUS_TESTE)."),
    ("Button_Switch_THT", "SW_PUSH_6mm", 1.1, "SW1 (botão 6 x 6 mm)."),
    ("Connector_Audio", "Jack_3.5mm_CUI_SJ1-3523N_Horizontal", 1.3,
     "J1-J3: furo redondo de 1,3 mm no lugar das fendas 0,4 x 1,4 mm. Terminais de 1,0 x 0,2 mm "
     "(diagonal 1,02 mm; SJ1-352XN_SameSky.pdf p.2). Furos de fixação sem cobre (1,2 mm) mantidos. "
     "A borda com entalhe do footprint padrão (Edge.Cuts) passa para Dwgs.User: o contorno fica só na "
     "placa (entalhe desenhado por hardware/layout/entalhe_jacks.py)."),
]

# Barras a 2,54 mm: pad de 2,1 mm (anel 0,55 mm) para sobrar 0,44 mm entre pads; com 2,2 mm eram 0,34 mm,
# abaixo da isolação de 0,4 mm da CNC (decisão do usuário em 27/11/2026).
PAD_ESPECIAL = {"PinHeader_1x03_P2.54mm_Vertical": 2.1, "PinHeader_1x01_P2.54mm_Vertical": 2.1}

# Desenhos do footprint padrão que ficariam no contorno da placa. A posição da borda depende de onde o
# jack fica, então o contorno é desenhado na placa; no footprint eles viram documentação.
BORDA_PARA = "Dwgs.User"
GRAFICOS = ("fp_line", "fp_arc", "fp_rect", "fp_circle", "fp_poly")

# Serigrafia (01/12/2026): com os pads aumentados para a CNC, os traços do footprint padrão passavam por cima
# dos pads (aviso silk_over_copper do DRC). Cada fp_line da F.SilkS é recortado para ficar a SILK_PAD mm da
# borda de qualquer pad; sobras menores que SILK_MIN somem.
SILK_PAD = 0.1
SILK_MIN = 0.3
# Partes do desenho que ficam fora da placa ou repetem outra marca: saem da F.SilkS.
#   jack: o bico (y > 4,5 mm no footprint) entra no entalhe e passa da borda (aviso silk_edge_clearance);
#   DO-35: o "K" da serigrafia cai em cima do pad do diodo vizinho; o catodo continua marcado pela faixa.
BICO_JACK_Y = 4.5


def _dist_pad(px, py, pad):
    """Distância de (px, py) até a borda do cobre do pad (0 dentro dele)."""
    at = filho(pad, "at")
    cx, cy = float(at[1]), float(at[2])
    rot = float(at[3]) if len(at) > 3 else 0.0
    w, h = (float(v) for v in filho(pad, "size")[1:3])
    dx, dy = px - cx, py - cy
    if rot % 180:
        dx, dy = dy, dx
    if pad[3] == "circle":
        return max((dx * dx + dy * dy) ** 0.5 - w / 2, 0.0)
    ex, ey = max(abs(dx) - w / 2, 0.0), max(abs(dy) - h / 2, 0.0)
    return (ex * ex + ey * ey) ** 0.5


def _recorta(linha_s, pads):
    """Pedaços de uma fp_line que ficam a SILK_PAD mm (mais meia largura do traço) de todos os pads.
    None quando a linha inteira já está livre (fica como está)."""
    (x0, y0), (x1, y1) = ((float(v) for v in filho(linha_s, k)[1:3]) for k in ("start", "end"))
    largura = float(filho(filho(linha_s, "stroke"), "width")[1])
    folga = SILK_PAD + largura / 2
    comp = ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5
    n = max(int(comp / 0.002), 1)
    livre = [all(_dist_pad(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, p) >= folga - 1e-6 for p in pads)
             for i in range(n + 1)]
    if all(livre):
        return None
    pedacos, ini = [], None
    for i, ok in enumerate(livre + [False]):
        if ok and ini is None:
            ini = i
        elif not ok and ini is not None:
            if (i - 1 - ini) / n * comp >= SILK_MIN:
                pedacos.append((ini / n, (i - 1) / n))
            ini = None
    r = lambda v: round(v, 3) + 0.0  # noqa: E731  (+0.0 evita "-0")
    return [((r(x0 + (x1 - x0) * a), r(y0 + (y1 - y0) * a)), (r(x0 + (x1 - x0) * b), r(y0 + (y1 - y0) * b)))
            for a, b in pedacos]


def ajusta_silk(arv, nome):
    pads = [p for p in filhos(arv, "pad") if filho(p, "size") is not None]
    novo = [arv[0]]
    for g in arv[1:]:
        if not (isinstance(g, list) and g and filho(g, "layer") is not None
                and filho(g, "layer")[1] == Q("F.SilkS")):
            novo.append(g)
            continue
        if g[0] == "fp_text" and nome.startswith("D_DO-35") and g[2] == Q("K"):
            continue
        if g[0] != "fp_line":
            novo.append(g)
            continue
        if nome.startswith("Jack_3.5mm") and max(float(filho(g, k)[2]) for k in ("start", "end")) > BICO_JACK_Y:
            filho(g, "layer")[1] = Q(BORDA_PARA)
            novo.append(g)
            continue
        pedacos = _recorta(g, pads)
        if pedacos is None:
            novo.append(g)
            continue
        for (a, b) in pedacos:
            c = [list(x) if isinstance(x, list) else x for x in g]
            filho(c, "start")[1:3] = [f"{a[0]:g}", f"{a[1]:g}"]
            filho(c, "end")[1:3] = [f"{b[0]:g}", f"{b[1]:g}"]
            novo.append(c)
    arv[:] = novo


def deriva(lib, nome, furo, obs):
    arv = parse(open(os.path.join(KICAD, lib + ".pretty", nome + ".kicad_mod"), encoding="utf-8").read())
    novo = nome + "_CNC"
    pad_d = PAD_ESPECIAL.get(nome, round(furo + 2 * ANEL, 3))
    arv[1] = Q(novo)
    d = filho(arv, "descr")
    texto = (f"{obs} Derivado de {lib}:{nome}: furo {furo} mm, pad {pad_d} mm (anel {(pad_d - furo) / 2:g} mm, CNC "
             f"sem metalização).")
    if d is None:
        arv.insert(2, ["descr", Q(texto)])
    else:
        d[1] = Q(texto)
    for p in filhos(arv, "property"):
        if p[1] == "Value":
            p[2] = Q(novo)
    for pad in filhos(arv, "pad"):
        if pad[2] != "thru_hole":
            continue
        if pad[3] == "oval":
            pad[3] = "circle"
        filho(pad, "size")[1:] = [f"{pad_d:g}", f"{pad_d:g}"]
        dr = filho(pad, "drill")
        dr[1:] = [f"{furo:g}"]
    for g in arv:
        if isinstance(g, list) and g and g[0] in GRAFICOS:
            camada = filho(g, "layer")
            if camada is not None and camada[1] == "Edge.Cuts":
                camada[1] = Q(BORDA_PARA)
    ajusta_silk(arv, nome)
    return novo, dump(arv) + "\n"


# ---------------------------------------------------------------------------------------------
# Desenhados a partir do datasheet
# ---------------------------------------------------------------------------------------------
def _fim(s):
    return s + "\t(embedded_fonts no)\n)\n"


def axial(nome, descr, tags, passo, corpo_l, corpo_d, furo):
    p = furo + 2 * ANEL
    x0, x1 = passo / 2 - corpo_l / 2, passo / 2 + corpo_l / 2
    r = corpo_d / 2
    s = cabecalho_fp(nome, descr, tags, (passo / 2, -r - 1.5), (passo / 2, r + 1.5))
    s += "\t(attr through_hole)\n\t(duplicate_pad_numbers_are_jumpers no)\n"
    s += ret(x0, -r, x1, r, "F.Fab", 0.1)
    s += linha(0, 0, x0, 0, "F.Fab", 0.1) + linha(x1, 0, passo, 0, "F.Fab", 0.1)
    s += ret(x0 - 0.12, -r - 0.12, x1 + 0.12, r + 0.12, "F.SilkS", 0.12)
    s += linha(p / 2 + 0.2, 0, x0 - 0.12, 0, "F.SilkS", 0.12)
    s += linha(x1 + 0.12, 0, passo - p / 2 - 0.2, 0, "F.SilkS", 0.12)
    s += ret(-p / 2 - 0.25, -max(r, p / 2) - 0.25, passo + p / 2 + 0.25, max(r, p / 2) + 0.25,
             "F.CrtYd", 0.05)
    s += fp_text("${REFERENCE}", passo / 2, 0, "F.Fab", 0.8)
    s += pad_tht(1, 0, 0, p, furo, "rect") + pad_tht(2, passo, 0, p, furo)
    return _fim(s)


def radial_ret(nome, descr, tags, passo, corpo_l, corpo_t, furo):
    p = furo + 2 * ANEL
    x0, x1 = passo / 2 - corpo_l / 2, passo / 2 + corpo_l / 2
    t = corpo_t / 2
    s = cabecalho_fp(nome, descr, tags, (passo / 2, -t - 1.5), (passo / 2, t + 1.5))
    s += "\t(attr through_hole)\n\t(duplicate_pad_numbers_are_jumpers no)\n"
    s += ret(x0, -t, x1, t, "F.Fab", 0.1)
    s += ret(x0 - 0.12, -t - 0.12, x1 + 0.12, t + 0.12, "F.SilkS", 0.12)
    cx0, cx1 = min(x0, -p / 2) - 0.25, max(x1, passo + p / 2) + 0.25
    cy = max(t, p / 2) + 0.25
    s += ret(cx0, -cy, cx1, cy, "F.CrtYd", 0.05)
    s += fp_text("${REFERENCE}", passo / 2, 0, "F.Fab", 0.6)
    s += pad_tht(1, 0, 0, p, furo, "rect") + pad_tht(2, passo, 0, p, furo)
    return _fim(s)


def rele_sh():
    """Metaltex SH1NAC (Metaltex_SH_rele_reed.pdf): SIP, corpo 20 x 5 x 7,5 mm; pinos 1, 3, 5, 7 a
    5,08 mm; pino 1 a 2,0 mm da borda; pinos a 2,25 mm de uma face; terminal 0,5 x 0,25 mm.
    Contato NA entre 1 e 7; bobina entre 3 e 5 (vista de baixo)."""
    furo = 0.8
    p = furo + 2 * ANEL
    x0, x1 = -2.0, 18.0
    y0, y1 = -2.25, 2.75
    nome = "Relay_SPST_Metaltex_SH_SIL_CNC"
    s = cabecalho_fp(nome,
                     "Relé reed Metaltex SH1NAC-5V (SIP 20 x 5 mm, pinos 1/3/5/7 a 5,08 mm; "
                     "Metaltex_SH_rele_reed.pdf). Furo 0,8 mm, pad 2,0 mm (anel 0,6 mm, CNC).",
                     "relay reed SIL Metaltex SH", (8.0, y0 - 1.5), (8.0, y1 + 1.5))
    s += "\t(attr through_hole)\n\t(duplicate_pad_numbers_are_jumpers no)\n"
    s += ret(x0, y0, x1, y1, "F.Fab", 0.1)
    s += ret(x0 - 0.12, y0 - 0.12, x1 + 0.12, y1 + 0.12, "F.SilkS", 0.12)
    s += linha(x0 + 0.6, y0 - 0.12, x0 + 0.6, y1 + 0.12, "F.SilkS", 0.12)  # marca do lado do pino 1
    s += ret(x0 - 0.37, y0 - 0.37, x1 + 0.37, y1 + 0.37, "F.CrtYd", 0.05)
    s += fp_text("${REFERENCE}", 8.0, 0.25, "F.Fab", 1.0)
    for i, n in enumerate((1, 3, 5, 7)):
        s += pad_tht(n, i * 5.08, 0, p, furo, "rect" if n == 1 else "circle")
    return nome, _fim(s)


def desenhados():
    out = []
    out.append(("Ferrite_Axial_FairRite_2743009112_P20.32mm_CNC", axial(
        "Ferrite_Axial_FairRite_2743009112_P20.32mm_CNC",
        "Ferrite Fair-Rite 2743009112 (contas em fio #22): corpo Ø 3,5 x 13,8 mm "
        "(Fair-Rite_2743009112.pdf). Passo 20,32 mm; furo 0,8 mm, pad 2,0 mm (CNC).",
        "ferrite bead axial Fair-Rite", 20.32, 13.8, 3.5, 0.8)))
    out.append(("C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC", radial_ret(
        "C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC",
        "KEMET GoldMax C320 (L 5,08 x T 3,18 mm, passo 2,54 mm, terminal 0,51 mm; "
        "KEMET_GoldMax300_C0G_KEM_C1049.pdf p.3). Furo 0,8 mm, pad 2,0 mm (CNC).",
        "capacitor MLCC radial KEMET C320", 2.54, 5.08, 3.18, 0.8)))
    out.append(("C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC", radial_ret(
        "C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC",
        "TDK FG16 (L 5,5 x T 3,5 mm máx., passo 2,5 mm, terminal 0,5 mm; página do produto TDK "
        "FG16X7R1E106KRT06). Furo 0,8 mm, pad 2,0 mm (CNC).",
        "capacitor MLCC radial TDK FG16", 2.5, 5.5, 3.5, 0.8)))
    out.append(rele_sh())
    return out


def main():
    os.makedirs(SAIDA, exist_ok=True)
    feitos = [deriva(*d) for d in DERIVADOS] + desenhados()
    for nome, conteudo in feitos:
        with open(os.path.join(SAIDA, nome + ".kicad_mod"), "w", encoding="utf-8") as f:
            f.write(conteudo)
        print("sctr:" + nome)


if __name__ == "__main__":
    main()
