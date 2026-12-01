#!/usr/bin/env python3
"""Lista os pedaços do plano de GND preenchido e os pads de GND que cada um toca. Uso: ilhas_gnd.py placa.kicad_pcb"""
import sys
import pcbnew

b = pcbnew.LoadBoard(sys.argv[1])
z = [z for z in b.Zones() if z.GetZoneName() == 'GND_B'][0]
poly = z.GetFilledPolysList(pcbnew.B_Cu)
pads = [(f.GetReference() + '.' + p.GetNumber(), p) for f in b.GetFootprints() for p in f.Pads()
        if p.GetNetname() == 'GND']
for i in range(poly.OutlineCount()):
    o = poly.Outline(i)
    dentro = [n for n, p in pads if o.PointInside(p.GetPosition()) or
              any(o.PointInside(p.GetPosition() + pcbnew.VECTOR2I(dx, dy))
                  for dx, dy in ((pcbnew.FromMM(1.2), 0), (-pcbnew.FromMM(1.2), 0), (0, pcbnew.FromMM(1.2)), (0, -pcbnew.FromMM(1.2))))]
    bb = o.BBox()
    print(f'pedaço {i}: área {o.Area() / 1e12:7.1f} mm2  x {pcbnew.ToMM(bb.GetLeft()):.0f}-{pcbnew.ToMM(bb.GetRight()):.0f} '
          f'y {pcbnew.ToMM(bb.GetTop()):.0f}-{pcbnew.ToMM(bb.GetBottom()):.0f}  pads: {", ".join(dentro)}')
