#!/usr/bin/env python3
"""Gera a placa base do Módulo 1: contorno, furos de fixação e proibição de cobre em F.Cu.

Registro da etapa de 26/11/2026. Depois de gerada, a placa passa a ser mantida no KiCad; este script
se recusa a sobrescrever um .kicad_pcb existente (use --forcar só com o KiCad fechado e sabendo que
tudo o que foi feito na placa depois se perde).

Decisões do usuário (26/11/2026):
  - contorno 80 × 80 mm, cantos retos;
  - 4 furos M2.5 (MountingHole:MountingHole_2.7mm_M2.5_Pad: furo 2,7 mm, pad Ø 5,4 mm), centro a
    4 mm de cada borda do canto -> folga cobre-borda = 4 - 5,4/2 = 1,3 mm;
  - furos no esquemático (H1–H4) com o pad em GND;
  - cobre só em B.Cu: o KiCad exige 2 camadas no setup, então F.Cu é proibida por uma área de regra
    (sem trilha, via ou preenchimento) e pelas regras do sctr_mod1.kicad_dru.

Uso: python3 hardware/layout/gera_placa_base.py [--forcar]
"""
import os
import re
import sys

import pcbnew as p

AQUI = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.normpath(os.path.join(AQUI, "..", "modulo1"))
PCB = os.path.join(PROJ, "sctr_mod1.kicad_pcb")
SCH = os.path.join(PROJ, "sctr_mod1.kicad_sch")
DRU = os.path.join(PROJ, "sctr_mod1.kicad_dru")
LIB_FP = "/usr/share/kicad/footprints/MountingHole.pretty"
FP_NOME = "MountingHole_2.7mm_M2.5_Pad"

X0, Y0 = 100.0, 50.0       # canto superior esquerdo do contorno na folha (mm)
LADO = 80.0                # contorno 80 × 80 mm
D_FURO = 4.0               # centro do furo até cada borda do canto (mm)
LARG_BORDA = 0.05          # espessura da linha de Edge.Cuts (padrão do KiCad)

DRU_TEXTO = """(version 1)
# Gerado por hardware/layout/gera_placa_base.py. Todo valor numérico precisa de unidade (ex.: 0.3mm):
# sem ela o KiCad ignora o arquivo inteiro, sem aviso.
# Placa de face única: cobre só em B.Cu (decisão do usuário). O KiCad exige 2 camadas de cobre no
# setup; F.Cu existe no arquivo, mas não recebe trilha, via nem preenchimento. Pads THT continuam
# com cobre em *.Cu no arquivo (é como a biblioteca os define); a CNC só grava B.Cu.
(rule "Face superior sem cobre"
	(layer "F.Cu")
	(constraint disallow track via zone))
(rule "Sem vias"
	(constraint disallow via))
"""


def mm(v):
    return p.FromMM(v)


def uuids_dos_furos():
    """{ref: uuid do símbolo} de H1–H4 no esquemático (o footprint aponta para o símbolo)."""
    t = open(SCH).read()
    achados = {}
    for bloco in t.split("\n\t(symbol\n")[1:]:
        if '(lib_id "Mechanical:MountingHole_Pad")' not in bloco:
            continue
        u = re.search(r'^\t\t\(uuid "([^"]+)"\)', bloco, re.M).group(1)
        ref = re.search(r'\(property "Reference" "([^"]+)"', bloco).group(1)
        achados[ref] = u
    assert sorted(achados) == ["H1", "H2", "H3", "H4"], achados
    return achados


def main(argv):
    if os.path.exists(PCB) and "--forcar" not in argv:
        sys.exit(f"{PCB} já existe; a placa é mantida no KiCad (use --forcar com o KiCad fechado).")

    placa = p.NewBoard(PCB)
    placa.SetCopperLayerCount(2)

    # bloco de título igual ao do esquemático
    tb = placa.GetTitleBlock()
    tb.SetTitle("SCTR Módulo 1 – MU trifásica de corrente")
    tb.SetDate("2026-11-26")
    tb.SetRevision("0.1")
    tb.SetCompany("UFU – FEELT – Sistemas Computacionais em Tempo Real")
    tb.SetComment(0, "Autor: Lucas Campos Lofrano")
    tb.SetComment(1, "Face única: cobre só em B.Cu (F.Cu proibida por área de regra e .kicad_dru)")

    # contorno
    borda = p.PCB_SHAPE(placa, p.SHAPE_T_RECT)
    borda.SetLayer(p.Edge_Cuts)
    borda.SetStart(p.VECTOR2I(mm(X0), mm(Y0)))
    borda.SetEnd(p.VECTOR2I(mm(X0 + LADO), mm(Y0 + LADO)))
    borda.SetWidth(mm(LARG_BORDA))
    placa.Add(borda)

    # rede GND (os pads dos furos ligam ao GND do esquemático)
    gnd = p.NETINFO_ITEM(placa, "GND")
    placa.Add(gnd)

    # furos: H1 sup. esq., H2 sup. dir., H3 inf. esq., H4 inf. dir.
    cantos = {
        "H1": (X0 + D_FURO, Y0 + D_FURO),
        "H2": (X0 + LADO - D_FURO, Y0 + D_FURO),
        "H3": (X0 + D_FURO, Y0 + LADO - D_FURO),
        "H4": (X0 + LADO - D_FURO, Y0 + LADO - D_FURO),
    }
    sch_uuid = uuids_dos_furos()
    for ref, (x, y) in cantos.items():
        fp = p.FootprintLoad(LIB_FP, FP_NOME)
        fp.SetFPIDAsString(f"MountingHole:{FP_NOME}")
        fp.SetReference(ref)
        fp.SetValue("M2.5")
        # mesmo texto do símbolo no esquemático (senão a paridade acusa campo diferente)
        fp.SetField("Description", "Mounting Hole with connection")
        fp.SetPosition(p.VECTOR2I(mm(x), mm(y)))
        if y < Y0 + LADO / 2:
            # nos furos de cima a referência (3,65 mm acima do centro) ficaria a
            # 4 - 3,65 = 0,35 mm da borda e seria cortada: vai para baixo do furo
            ref_txt = fp.Reference()
            ref_txt.SetPosition(p.VECTOR2I(mm(x), mm(y + 3.65)))
        fp.SetPath(p.KIID_PATH("/" + sch_uuid[ref]))
        fp.SetSheetname("/")
        fp.SetSheetfile("sctr_mod1.kicad_sch")
        for pad in fp.Pads():
            pad.SetNet(gnd)
        placa.Add(fp)

    # área de regra em F.Cu: sem trilha, via ou preenchimento; pads e footprints permitidos
    # (os pads THT da biblioteca ocupam *.Cu)
    area = p.ZONE(placa)
    area.SetIsRuleArea(True)
    area.SetLayer(p.F_Cu)
    area.SetZoneName("Face_unica_F.Cu")
    area.SetDoNotAllowTracks(True)
    area.SetDoNotAllowVias(True)
    area.SetDoNotAllowZoneFills(True)
    area.SetDoNotAllowPads(False)
    area.SetDoNotAllowFootprints(False)
    contorno = area.Outline()
    contorno.NewOutline()
    for x, y in ((X0, Y0), (X0 + LADO, Y0), (X0 + LADO, Y0 + LADO), (X0, Y0 + LADO)):
        contorno.Append(mm(x), mm(y))
    placa.Add(area)

    p.SaveBoard(PCB, placa)
    with open(DRU, "w") as f:
        f.write(DRU_TEXTO)
    print(f"ok: {PCB}")
    print(f"ok: {DRU}")


if __name__ == "__main__":
    main(sys.argv[1:])
