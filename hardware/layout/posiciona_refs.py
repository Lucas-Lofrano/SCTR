#!/usr/bin/env python3
"""Tira as referências da serigrafia de cima de pads e de outros desenhos (avisos silk_over_copper e
silk_overlap do DRC). O KiCad precisa estar fechado.

01/12/2026: depois do novo roteamento e do recorte da serigrafia dos footprints (gera_footprints_tht.py), os
avisos que sobraram eram de referências encostando em pads ou em desenhos. Para cada referência da lista REFS:
  1. tenta o centro do contorno da serigrafia do próprio footprint (até 1 mm dele), ao longo do lado maior,
     com 1,0 mm de altura e depois 0,8 mm (o mínimo das regras da placa): a referência fica dentro da peça e
     não deixa dúvida de qual é;
  2. se não couber, procura a posição livre mais perto da atual, em passos de 0,25 mm até RAIO mm.
Livre quer dizer: o retângulo do texto fica a FOLGA mm de qualquer pad, dos desenhos da F.SilkS (inclusive do
próprio footprint: o texto pode ficar dentro do contorno, mas não em cima dele), dos outros textos da
serigrafia e da borda da placa.

Uso: posiciona_refs.py [placa.kicad_pcb] [REF ...]
"""
import math
import os
import sys

import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
PCB = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_pcb")
FOLGA = 0.15
RAIO = 6.0
PASSO = 0.25
MM = pcbnew.FromMM


def caixa(item):
    bb = item.GetBoundingBox()
    return (bb.GetLeft(), bb.GetTop(), bb.GetRight(), bb.GetBottom())


def infla(c, d):
    return (c[0] - d, c[1] - d, c[2] + d, c[3] + d)


def cruza(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def _dist_seg_caixa(p, q, c):
    """Distância entre o segmento pq e o retângulo c (0 se cruzam)."""
    def dentro(x, y):
        return c[0] <= x <= c[2] and c[1] <= y <= c[3]
    if dentro(*p) or dentro(*q):
        return 0
    cantos = [(c[0], c[1]), (c[2], c[1]), (c[2], c[3]), (c[0], c[3])]
    lados = list(zip(cantos, cantos[1:] + cantos[:1]))

    def d_ponto_seg(pt, a, b):
        ax, ay = a
        bx, by = b
        dx, dy = bx - ax, by - ay
        L = dx * dx + dy * dy
        t = 0 if L == 0 else max(0, min(1, ((pt[0] - ax) * dx + (pt[1] - ay) * dy) / L))
        return math.hypot(pt[0] - ax - t * dx, pt[1] - ay - t * dy)

    def cruzam(a, b, c_, d):
        def o(p1, p2, p3):
            return (p2[0] - p1[0]) * (p3[1] - p1[1]) - (p2[1] - p1[1]) * (p3[0] - p1[0])
        return o(a, b, c_) * o(a, b, d) < 0 and o(c_, d, a) * o(c_, d, b) < 0

    if any(cruzam(p, q, a, b) for a, b in lados):
        return 0
    return min([d_ponto_seg(k, p, q) for k in cantos] + [d_ponto_seg(p, a, b) for a, b in lados]
               + [d_ponto_seg(q, a, b) for a, b in lados])


def segmentos(shape):
    """Traços de um desenho como lista de segmentos ((x,y),(x,y)) em nm, e meia largura."""
    t = shape.GetShape()
    pts = []
    if t == pcbnew.SHAPE_T_SEGMENT:
        pts = [[shape.GetStart(), shape.GetEnd()]]
    elif t == pcbnew.SHAPE_T_RECTANGLE:
        c = shape.GetRectCorners()
        pts = [[c[i], c[(i + 1) % 4]] for i in range(4)]
    elif t in (pcbnew.SHAPE_T_CIRCLE, pcbnew.SHAPE_T_ARC):
        cx, cy = shape.GetCenter().x, shape.GetCenter().y
        r = shape.GetRadius()
        if t == pcbnew.SHAPE_T_CIRCLE:
            a0, da = 0.0, 2 * math.pi
        else:
            s = shape.GetStart()
            a0 = math.atan2(s.y - cy, s.x - cx)
            da = math.radians(shape.GetArcAngle().AsDegrees())
        n = 48
        ps = [pcbnew.VECTOR2I(int(cx + r * math.cos(a0 + da * i / n)), int(cy + r * math.sin(a0 + da * i / n)))
              for i in range(n + 1)]
        pts = [[ps[i], ps[i + 1]] for i in range(n)]
    elif t == pcbnew.SHAPE_T_POLY:
        o = shape.GetPolyShape().Outline(0)
        ps = [o.CPoint(i) for i in range(o.PointCount())]
        pts = [[ps[i], ps[(i + 1) % len(ps)]] for i in range(len(ps))]
    return [((a.x, a.y), (b.x, b.y)) for a, b in pts], shape.GetWidth() / 2


def main():
    args = sys.argv[1:]
    pcb = args.pop(0) if args and args[0].endswith(".kicad_pcb") else PCB
    b = pcbnew.LoadBoard(pcb)
    refs = set(args) or REFS
    borda = b.GetBoardEdgesBoundingBox()
    borda = (borda.GetLeft() + MM(0.5), borda.GetTop() + MM(0.5), borda.GetRight() - MM(0.5),
             borda.GetBottom() - MM(0.5))
    folga = MM(FOLGA)

    pads = [(f.GetReference(), infla(caixa(p), MM(0.05))) for f in b.GetFootprints() for p in f.Pads()]
    traços = []  # (dono, segmentos, meia largura)
    for f in b.GetFootprints():
        for g in f.GraphicalItems():
            if g.GetClass() == "PCB_SHAPE" and g.GetLayer() == pcbnew.F_SilkS:
                traços.append((f.GetReference(),) + segmentos(g))
    for d in b.GetDrawings():
        if d.GetClass() == "PCB_SHAPE" and d.GetLayer() == pcbnew.F_SilkS:
            traços.append((None,) + segmentos(d))
        if d.GetLayer() == pcbnew.Edge_Cuts:  # entalhes e recortes da borda
            traços.append(("__borda__",) + (segmentos(d)[0], MM(0.25)))

    textos = {}  # id -> (dono, caixa)
    for f in b.GetFootprints():
        for t in list(f.GetFields()) + [g for g in f.GraphicalItems() if g.GetClass() == "PCB_TEXT"]:
            if t.GetLayer() == pcbnew.F_SilkS and t.IsVisible():
                if f.GetReference() in refs and t.GetClass() == "PCB_FIELD" and t.IsReference():
                    continue  # vai ser reposicionada; entra como obstáculo depois de colocada
                textos[t.m_Uuid.AsString()] = (f.GetReference(), caixa(t))
    for d in b.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() == pcbnew.F_SilkS:
            textos[d.m_Uuid.AsString()] = (None, caixa(d))

    def livre(campo, dono):
        c = caixa(campo)
        if not (borda[0] <= c[0] and borda[1] <= c[1] and c[2] <= borda[2] and c[3] <= borda[3]):
            return False
        ci = infla(c, folga)
        if any(cruza(ci, pc) for _, pc in pads):
            return False
        if any(cruza(ci, tc) for k, (_, tc) in textos.items() if k != campo.m_Uuid.AsString()):
            return False
        for d, segs, w in traços:
            for p, q in segs:
                if (min(p[0], q[0]) - w - folga > ci[2] or max(p[0], q[0]) + w + folga < ci[0]
                        or min(p[1], q[1]) - w - folga > ci[3] or max(p[1], q[1]) + w + folga < ci[1]):
                    continue
                if _dist_seg_caixa(p, q, c) < w + folga:
                    return False
        return True

    def grade(raio):
        n = int(raio / PASSO)
        return sorted(((i * PASSO, j * PASSO) for i in range(-n, n + 1) for j in range(-n, n + 1)
                       if math.hypot(i, j) * PASSO <= raio), key=lambda v: math.hypot(*v))

    def corpo(f):
        """Centro e ângulo (ao longo do lado maior) do contorno da serigrafia do próprio footprint."""
        cs = [caixa(g) for g in f.GraphicalItems() if g.GetClass() == "PCB_SHAPE" and g.GetLayer() == pcbnew.F_SilkS]
        x0, y0 = min(c[0] for c in cs), min(c[1] for c in cs)
        x1, y1 = max(c[2] for c in cs), max(c[3] for c in cs)
        return (x0 + x1) // 2, (y0 + y1) // 2, (90 if y1 - y0 > x1 - x0 else 0)

    def patio(f):
        cs = [caixa(g) for g in f.GraphicalItems() if g.GetClass() == "PCB_SHAPE" and g.GetLayer() == pcbnew.F_CrtYd]
        return (min(c[0] for c in cs), min(c[1] for c in cs), max(c[2] for c in cs), max(c[3] for c in cs))

    patios = {f.GetReference(): patio(f) for f in b.GetFootprints()}

    def fora_dos_outros(campo, f):
        """O texto não entra no pátio de outra peça (a não ser numa que contém esta, como a WeAct sobre os
        diodos): assim a referência não fica com cara de ser da vizinha."""
        c, pos = caixa(campo), f.GetPosition()
        for ref, pc in patios.items():
            if ref == f.GetReference() or (pc[0] <= pos.x <= pc[2] and pc[1] <= pos.y <= pc[3]):
                continue
            if cruza(c, pc):
                return False
        return True

    def tenta(f, tentativas, extra=lambda campo, f: True):
        campo = f.Reference()
        orig = (campo.GetPosition(), campo.GetTextAngleDegrees(), campo.GetTextSize(), campo.GetTextThickness())
        for onde, x0, y0, ang, alt, desl in tentativas:
            campo.SetTextAngleDegrees(ang)
            campo.SetTextSize(pcbnew.VECTOR2I(MM(alt), MM(alt)))
            campo.SetTextThickness(MM(alt * 0.15))
            for dx, dy in desl:
                campo.SetPosition(pcbnew.VECTOR2I(x0 + MM(dx), y0 + MM(dy)))
                if livre(campo, f.GetReference()) and extra(campo, f):
                    textos[campo.m_Uuid.AsString()] = (f.GetReference(), caixa(campo))
                    p = campo.GetPosition()
                    print(f"{f.GetReference()}: {onde}, ({pcbnew.ToMM(p.x):.2f}, {pcbnew.ToMM(p.y):.2f}) mm, "
                          f"{ang:g}°, altura {alt:g} mm")
                    return True
        campo.SetPosition(orig[0])
        campo.SetTextAngleDegrees(orig[1])
        campo.SetTextSize(orig[2])
        campo.SetTextThickness(orig[3])
        return False

    alvos = sorted((f for f in b.GetFootprints() if f.GetReference() in refs), key=lambda f: f.GetReference())
    # 1ª passada: dentro do próprio corpo (até 1 mm do centro), 1,0 mm e depois 0,8 mm de altura
    sobra = []
    for f in alvos:
        cx, cy, ang = corpo(f)
        if not tenta(f, [("no corpo", cx, cy, a, alt, grade(1.0)) for alt in (1.0, 0.8)
                         for a in (ang, (ang + 90) % 180)]):
            sobra.append(f)
    # 2ª passada: em volta do corpo, até RAIO mm, fora do pátio das outras peças
    for f in sobra:
        cx, cy, _ = corpo(f)
        ang0 = f.Reference().GetTextAngleDegrees()
        if not tenta(f, [("em volta", cx, cy, a, alt, grade(RAIO)) for alt in (1.0, 0.8)
                         for a in (ang0, (ang0 + 90) % 180)], fora_dos_outros):
            print(f"{f.GetReference()}: sem lugar livre; ficou onde estava")
    pcbnew.SaveBoard(pcb, b)


# Referências com aviso no DRC de 01/12/2026 (silk_over_copper ou silk_overlap)
REFS = {"C1", "C2", "C3", "C6", "C11", "D1", "D2", "D3", "D4", "D5", "D6", "D13", "D14", "FB1", "JP1", "JP2",
        "JP3", "K1", "Q1", "R1", "R5", "R6", "R7", "R8", "R12", "R14", "R15", "R17", "R21", "SW1", "TP3", "U1"}

if __name__ == "__main__":
    main()
