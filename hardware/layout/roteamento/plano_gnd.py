#!/usr/bin/env python3
"""Área de regra sem cobre ao lado da antena e zona de GND em B.Cu (isolação 0,5 mm), preenchida.
Uso: plano_gnd.py entrada.kicad_pcb saida.kicad_pcb"""
import sys
import pcbnew
from exporta_dsn import ANTENA_LADO

mm = pcbnew.FromMM


def contorno(pts):
    s = pcbnew.SHAPE_LINE_CHAIN()
    for x, y in pts:
        s.Append(mm(x), mm(y))
    s.SetClosed(True)
    return s


ent, sai = sys.argv[1:3]
b = pcbnew.LoadBoard(ent)
ra = pcbnew.ZONE(b)
ra.SetIsRuleArea(True); ra.SetLayer(pcbnew.B_Cu); ra.SetZoneName('Antena_lado')
ra.SetDoNotAllowTracks(True); ra.SetDoNotAllowZoneFills(True); ra.SetDoNotAllowVias(True)
ra.SetDoNotAllowPads(False); ra.SetDoNotAllowFootprints(False)
ra.Outline().AddOutline(contorno(ANTENA_LADO))
b.Add(ra)
z = pcbnew.ZONE(b)
z.SetLayer(pcbnew.B_Cu); z.SetNetCode(b.GetNetcodeFromNetname('GND')); z.SetZoneName('GND_B')
z.SetLocalClearance(mm(0.5)); z.SetMinThickness(mm(0.5))
import os
z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL if os.environ.get('GND_SOLIDO') else pcbnew.ZONE_CONNECTION_THERMAL)
z.SetThermalReliefGap(mm(0.5)); z.SetThermalReliefSpokeWidth(mm(0.5))
z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
z.Outline().AddOutline(contorno([(100, 50), (180, 50), (180, 130), (100, 130)]))
b.Add(z)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
pcbnew.SaveBoard(sai, b)
