#!/usr/bin/env python3
"""Textos de serigrafia (F.SilkS) da placa: só documentação, a CNC não grava. O KiCad precisa estar fechado.

Pode rodar de novo: apaga antes os textos desta lista que já estiverem na placa.
  - fases A/B/C no corpo de J1/J2/J3 (J1 -> ADC_A/GPIO0, J2 -> ADC_B/GPIO1, J3 -> ADC_C/GPIO2);
  - posição dos jumpers JP1-JP3: pinos 1-2 = SCT (sensor), pinos 2-3 = GER (barramento de teste);
  - GEN junto do TP1; GND da garra na borda esquerda (o plano de GND chega à borda);
  - aviso "NÃO DESCONECTAR SCT COM CARGA" (procedimento do CONTEXTO §6.3.1; SCT-013_familia_YHDC.pdf);
  - autor e matrícula (pedido do usuário em 01/12/2026), na área sem cobre ao lado da antena, entre o H1 e o aviso.
Textos que já estão na placa com o mesmo conteúdo e a mesma posição ficam como estão.
"""
import os
import pcbnew

PCB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "modulo1", "sctr_mod1.kicad_pcb")
JACKS = {"A": 120.35, "B": 140.0, "C": 159.65}

# (texto, x, y, rotação, altura da letra em mm)
TEXTOS = []
for fase, xj in JACKS.items():
    TEXTOS.append((fase, xj - 2.6, 122.0, 0, 2.0))
    TEXTOS.append(("GER", xj + 2.0, 109.42, 0, 0.8))
    TEXTOS.append(("SCT", xj + 2.0, 114.5, 0, 0.8))
TEXTOS += [
    ("GEN", 133.6, 96.6, 0, 1.0),
    ("GND (garra)", 101.9, 90.0, 90, 1.0),
    ("NÃO DESCONECTAR", 108.6, 74.4, 0, 1.0),
    ("SCT COM CARGA", 108.6, 76.2, 0, 1.0),
    ("Lucas Lofrano", 108.6, 66.4, 0, 1.2),
    ("12221ECP007", 108.6, 68.6, 0, 1.2),
]


def main():
    b = pcbnew.LoadBoard(PCB)
    nossos = {t[0] for t in TEXTOS}

    def chave(texto, x, y):
        return (texto, round(x, 3), round(y, 3))

    pedidos = {chave(t[0], t[1], t[2]) for t in TEXTOS}
    ja = set()
    for d in list(b.GetDrawings()):
        if isinstance(d, pcbnew.PCB_TEXT) and d.GetLayer() == pcbnew.F_SilkS and d.GetText() in nossos:
            k = chave(d.GetText(), pcbnew.ToMM(d.GetPosition().x), pcbnew.ToMM(d.GetPosition().y))
            if k in pedidos and k not in ja:
                ja.add(k)
            else:
                b.Remove(d)
    for texto, x, y, rot, h in TEXTOS:
        if chave(texto, x, y) in ja:
            continue
        t = pcbnew.PCB_TEXT(b)
        t.SetText(texto)
        t.SetLayer(pcbnew.F_SilkS)
        t.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y)))
        t.SetTextAngleDegrees(rot)
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(h), pcbnew.FromMM(h)))
        t.SetTextThickness(pcbnew.FromMM(max(0.12, h * 0.15)))
        b.Add(t)
    pcbnew.SaveBoard(PCB, b)
    print(f"{len(TEXTOS)} textos de serigrafia ({len(TEXTOS) - len(ja)} novos ou refeitos)")


if __name__ == "__main__":
    main()
