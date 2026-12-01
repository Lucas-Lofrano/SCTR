#!/usr/bin/env python3
"""Religa a ilha do plano GND_B que ficou isolada depois do re-roteamento de 01/12/2026 (commit 9597fb0).

O re-roteamento tirou as trilhas de GND, e o plano passou a fazer todas as ligações de terra. A região entre
U1, JP1–JP3 e K1 (com o emissor do Q1 e o R14.2) ficou cercada por trilhas de outras redes: o DRC acusa
"Missing connection" entre dois pedaços da zona GND_B.

O plano só passa num vão de pelo menos 1,5 mm (0,5 de isolação + 0,5 de largura mínima + 0,5 de isolação).
Dois vãos estavam quase lá; as trilhas que os fechavam foram afastadas:

1. SEL_C (R6.2 -> JP3.2): o trecho horizontal desce de y = 107,2 para y = 107,6 (mesma diagonal de 45°).
   Vão entre o R15.2 e a trilha: 105,6 -> 107,35 = 1,75 mm (era 1,35 mm).
2. Coletor do Q1 (Q1.3 -> D14.2 / K1.5): o trecho horizontal sobe de y = 89,6 para y = 88,6, saindo do Q1.3
   em 45°. Vão entre a trilha e o K1.7: 88,85 -> 91,0 = 2,15 mm (era 1,15 mm).

Depois refaz o preenchimento das zonas e grava a placa. Uso: liga_gnd.py [placa.kicad_pcb]
"""
import os
import sys

import pcbnew

PCB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "modulo1", "sctr_mod1.kicad_pcb")

# rede: {(início, fim) antigo: [pontos novos]} em mm; o trecho antigo vira a poligonal nova
TROCAS = {
    "Net-(JP3-Pin_2)": {
        ((130.4, 105.4), (132.2, 107.2)): [(130.4, 105.4), (132.6, 107.6)],
        ((132.2, 107.2), (145.2, 107.2)): [(132.6, 107.6), (145.6, 107.6)],
        ((145.2, 107.2), (149.96, 111.96)): [(145.6, 107.6), (149.96, 111.96)],
    },
    "Net-(D14-A)": {
        ((138.88, 89.6), (145.18, 89.6)): [(138.88, 89.6), (139.88, 88.6), (146.18, 88.6)],
        ((145.18, 89.6), (147.38, 87.4)): [(146.18, 88.6), (147.38, 87.4)],
    },
}


def ponto(t):
    return (round(pcbnew.ToMM(t[0]), 2), round(pcbnew.ToMM(t[1]), 2))


def main():
    b = pcbnew.LoadBoard(PCB)
    feitas = 0
    for t in list(b.GetTracks()):
        trocas = TROCAS.get(t.GetNetname())
        if not trocas or t.GetLayer() != pcbnew.B_Cu:
            continue
        ini, fim = ponto(t.GetStart()), ponto(t.GetEnd())
        novos = trocas.get((ini, fim)) or (trocas.get((fim, ini)) and trocas[(fim, ini)][::-1])
        if not novos:
            continue
        for a, c in zip(novos, novos[1:]):
            s = pcbnew.PCB_TRACK(b)
            s.SetStart(pcbnew.VECTOR2I(pcbnew.FromMM(a[0]), pcbnew.FromMM(a[1])))
            s.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(c[0]), pcbnew.FromMM(c[1])))
            s.SetWidth(t.GetWidth())
            s.SetLayer(pcbnew.B_Cu)
            s.SetNet(t.GetNet())
            b.Add(s)
        b.Remove(t)
        feitas += 1
    esperadas = sum(len(v) for v in TROCAS.values())
    if feitas != esperadas:
        sys.exit(f"achei {feitas} de {esperadas} trechos; a placa mudou? nada foi gravado")
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    pcbnew.SaveBoard(PCB, b)
    print(f"{feitas} trechos trocados; zonas preenchidas; placa gravada")


if __name__ == "__main__":
    main()
