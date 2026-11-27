#!/usr/bin/env python3
"""Pads de 2,1 mm nas barras a 2,54 mm (U3/WeAct, JP1-JP3, TP3) na placa. O KiCad precisa estar fechado.

Registro da edição de 27/11/2026 (decisão do usuário): com pad de 2,2 mm sobravam 0,34 mm entre pads, abaixo da
isolação de 0,4 mm da CNC; com 2,1 mm sobram 0,44 mm e o anel fica com 0,55 mm. A biblioteca já foi regenerada
(gera_pecas.py e gera_footprints_tht.py); aqui as cópias da placa recebem o mesmo pad e a mesma descrição, e o
plano de GND é preenchido de novo. Pode rodar de novo (o resultado é o mesmo).
"""
import os
import re
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
PCB = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_pcb")
LIB = os.path.join(AQUI, "..", "lib", "sctr.pretty")
REFS = {"U3", "JP1", "JP2", "JP3", "TP3"}
PAD = pcbnew.FromMM(2.1)


def descr_lib(nome):
    t = open(os.path.join(LIB, nome + ".kicad_mod"), encoding="utf-8").read()
    return re.search(r'\(descr "((?:[^"\\]|\\.)*)"\)', t).group(1)


def main():
    b = pcbnew.LoadBoard(PCB)
    for f in b.GetFootprints():
        if f.GetReference() not in REFS:
            continue
        for p in f.Pads():
            p.SetSize(pcbnew.B_Cu, pcbnew.VECTOR2I(PAD, PAD))
        f.SetLibDescription(descr_lib(str(f.GetFPID().GetLibItemName())))
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    pcbnew.SaveBoard(PCB, b)
    print("pads de 2,1 mm em", ", ".join(sorted(REFS)), "; GND repreenchido")


if __name__ == "__main__":
    main()
