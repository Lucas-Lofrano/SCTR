#!/usr/bin/env python3
"""Exporta o DSN para o Freerouting a partir de uma CÓPIA do projeto.

Uso: exporta_dsn.py placa.kicad_pcb saida.dsn
  - regras da CNC no .kicad_pro ao lado da placa: trilha 0,5 mm e isolação 0,4 mm para todas as redes;
  - keepout de cobre ao lado da antena da WeAct (x 106,5-121,9; y 50-77,5);
  - corredor proibido para trilhas onde vai a trilha de GND da faixa (faixa.py);
  - a rede GND sai da lista de ligações: vira plano depois (plano_gnd.py).
"""
import json, math, os, re, sys
import pcbnew
from faixa import FAIXA

ANTENA_LADO = [(106.5, 50.0), (121.897, 50.0), (121.897, 77.5), (106.5, 77.5)]


def regras(pro):
    d = json.load(open(pro))
    base = [c for c in d['net_settings']['classes'] if c['name'] == 'Default'][0]
    base.update(track_width=0.5, clearance=0.4)
    d['net_settings']['classes'] = [base]
    d['net_settings']['netclass_patterns'] = []
    lim = d['board']['design_settings']['rules']      # limites da CNC também nas restrições da placa
    lim.update(min_track_width=0.5, min_clearance=0.4)
    with open(pro, 'w') as f:
        json.dump(d, f, indent=2)
        f.write('\n')


def _pts(q):
    return ' '.join('%d %d' % (round(x * 1000), round(-y * 1000)) for x, y in q + q[:1])


def corredor(pts, w=0.25):
    out = ''
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        dx, dy = x1 - x0, y1 - y0
        n = math.hypot(dx, dy)
        nx, ny, ex, ey = -dy / n * w, dx / n * w, dx / n * w, dy / n * w
        q = [(x0 - ex + nx, y0 - ey + ny), (x1 + ex + nx, y1 + ey + ny), (x1 + ex - nx, y1 + ey - ny),
             (x0 - ex - nx, y0 - ey - ny)]
        out += '    (wire_keepout "corredor_gnd" (polygon B.Cu 0 %s))\n' % _pts(q)
    return out


def main():
    pcb, dsn = sys.argv[1:3]
    regras(os.path.splitext(pcb)[0] + '.kicad_pro')
    assert pcbnew.ExportSpecctraDSN(pcbnew.LoadBoard(pcb), dsn)
    t = open(dsn).read()
    extra = '    (keepout "antena_lado" (polygon B.Cu 0 %s))\n' % _pts(ANTENA_LADO) + ''.join(corredor(l) for l in FAIXA['GND'])
    i = t.index('    (via "Via[0-1]')
    t = t[:i] + extra + t[i:]
    t, n = re.subn(r'\n    \(net GND\n      \(pins[^)]*\)\n    \)', '', t)
    assert n == 1, 'rede GND não encontrada no DSN'
    t = re.sub(r'(\(class kicad_default[^(]*?)\bGND\b ?', r'\1', t, count=1)
    open(dsn, 'w').write(t)


if __name__ == '__main__':
    main()
