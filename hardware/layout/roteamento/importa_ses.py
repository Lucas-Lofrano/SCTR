#!/usr/bin/env python3
"""Importa o .ses do Freerouting na placa. Uso: importa_ses.py placa.kicad_pcb sessao.ses saida.kicad_pcb"""
import sys
from collections import Counter
import pcbnew

pcb, ses, saida = sys.argv[1:4]
b = pcbnew.LoadBoard(pcb)
assert pcbnew.ImportSpecctraSES(b, ses), 'falha ao importar o SES'
tr = list(b.GetTracks())
vias = [t for t in tr if t.Type() == pcbnew.PCB_VIA_T]
fcu = [t for t in tr if t.Type() != pcbnew.PCB_VIA_T and t.GetLayer() == pcbnew.F_Cu]
print(f'trilhas {len(tr) - len(vias)}  vias {len(vias)}  em F.Cu {len(fcu)}  larguras '
      f'{dict(Counter(round(pcbnew.ToMM(t.GetWidth()), 2) for t in tr if t.Type() != pcbnew.PCB_VIA_T))}')
pcbnew.SaveBoard(saida, b)
