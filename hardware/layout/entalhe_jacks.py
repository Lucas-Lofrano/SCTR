#!/usr/bin/env python3
"""Entalhe na borda inferior em frente a cada jack (J1-J3). Decisão do usuário em 26/11/2026 (opção A).

Registro da edição (o KiCad precisa estar fechado). Recusa rodar se o contorno já não for o retângulo
80 x 80 mm original ou se J1-J3 não estiverem nas posições fixas.

Por quê (SJ1-352XN_SameSky.pdf p.2):
  - o pino do sleeve (pad S, origem do footprint) fica a 3,5 mm da frente do corpo;
  - o bico tem Ø 6,00 mm com eixo a 2,50 mm da placa: desce 2,50 - 3,00 = -0,50 mm, abaixo da face;
  - o bico avança 3,30 mm à frente do corpo.
  Com J em y = 124,5, a frente do corpo fica em 128,0 e a borda em 130,0: 2,0 mm de bico sobre a placa.

Entalhe (mesma forma do footprint padrão do KiCad, só com a borda em y = 130):
  - largura 2 x 2,2 = 4,4 mm. Corda do bico na face da placa: 2·√(3,00² - 2,50²) = 3,32 mm (nominal);
    no pior caso (Ø 6,25, eixo 2,25, tolerância X.XX ± 0,25 mm): 2·√(3,125² - 2,25²) = 4,34 mm;
  - fundo em 124,5 + 3,5 - 0,4 = 127,6 (0,4 mm atrás da frente do corpo): profundidade 2,4 mm;
  - cantos internos com raio de 0,4 mm.

O que faz:
  1. Troca o gr_rect de Edge.Cuts por segmentos e arcos com os três entalhes.
  2. Nas cópias de J1-J3 da placa, passa os desenhos de borda de Edge.Cuts para Dwgs.User e copia a
     descrição, como no footprint regenerado por hardware/lib/gera_footprints_tht.py.
Depois: kicad-cli pcb drc --schematic-parity.
"""
import math
import os
import re
import sys
import uuid

from placa import PCB, blocos_nivel1, inicio_da_linha, referencia

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "esquematico"))
from sexpr import Q, dump, filho, parse  # noqa: E402

LIB_JACK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib", "sctr.pretty",
                        "Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC.kicad_mod")
NS = uuid.UUID("6f1d2c3e-0000-4000-8000-5c7400000003")

X0, Y0, X1, Y1 = 100.0, 50.0, 180.0, 130.0          # contorno (decisão do usuário)
JACKS = {"J1": 120.35, "J2": 140.0, "J3": 159.65}   # x fixo; y = 124,5; rotação 0
Y_JACK = 124.5
FRENTE = 3.5        # pino S -> frente do corpo (datasheet p.2)
FOLGA = 0.4         # fundo do entalhe atrás da frente do corpo (como no footprint padrão)
MEIA = 2.2          # meia largura do entalhe
R = 0.4             # raio dos cantos internos
LARGURA_LINHA = "0.05"


def n(v):
    s = f"{v:.6f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def _traco(no, chave):
    no += [["stroke", ["width", LARGURA_LINHA], ["type", "default"]],
           ["layer", Q("Edge.Cuts")], ["uuid", Q(str(uuid.uuid5(NS, chave)))]]
    return dump(no, 1)


def linha(a, b):
    return _traco(["gr_line", ["start", n(a[0]), n(a[1])], ["end", n(b[0]), n(b[1])]],
                  f"linha {a} {b}")


def arco(a, centro, b):
    """Arco de 90° de a até b em volta de centro (meio na bissetriz)."""
    ux, uy = a[0] - centro[0] + b[0] - centro[0], a[1] - centro[1] + b[1] - centro[1]
    k = R / math.hypot(ux, uy)
    meio = (centro[0] + ux * k, centro[1] + uy * k)
    return _traco(["gr_arc", ["start", n(a[0]), n(a[1])], ["mid", n(meio[0]), n(meio[1])],
                   ["end", n(b[0]), n(b[1])]], f"arco {a} {b}")


def contorno():
    y_parede = Y_JACK + FRENTE           # 128,0: fim da parede reta, centro dos arcos
    y_fundo = y_parede - FOLGA           # 127,6
    itens = [linha((X0, Y0), (X1, Y0)), linha((X1, Y0), (X1, Y1))]
    x_atual = X1
    for xj in sorted(JACKS.values(), reverse=True):     # borda inferior, da direita para a esquerda
        d, e = xj + MEIA, xj - MEIA
        itens.append(linha((x_atual, Y1), (d, Y1)))
        itens.append(linha((d, Y1), (d, y_parede)))
        itens.append(arco((d, y_parede), (xj + MEIA - R, y_parede), (xj + MEIA - R, y_fundo)))
        itens.append(linha((xj + MEIA - R, y_fundo), (xj - MEIA + R, y_fundo)))
        itens.append(arco((xj - MEIA + R, y_fundo), (xj - MEIA + R, y_parede), (e, y_parede)))
        itens.append(linha((e, y_parede), (e, Y1)))
        x_atual = e
    itens.append(linha((x_atual, Y1), (X0, Y1)))
    itens.append(linha((X0, Y1), (X0, Y0)))
    return "\n".join(itens)


def main():
    texto = open(PCB, encoding="utf-8").read()
    descr_lib = filho(parse(open(LIB_JACK, encoding="utf-8").read()), "descr")[1]
    trocas = []
    jacks_ok = set()
    for ini, fim in blocos_nivel1(texto):
        bloco = texto[ini:fim]
        if bloco.startswith("(gr_rect") and '(layer "Edge.Cuts")' in bloco:
            no = parse(bloco)
            if filho(no, "start")[1:] != [n(X0), n(Y0)] or filho(no, "end")[1:] != [n(X1), n(Y1)]:
                sys.exit(f"Recuso: contorno diferente do esperado: {bloco[:80]!r}")
            trocas.append((inicio_da_linha(texto, ini), fim, "\n" + contorno()))
        elif bloco.startswith("(footprint"):
            no = parse(bloco)
            ref = referencia(no)
            if ref not in JACKS:
                continue
            at = filho(no, "at")[1:]
            if [float(v) for v in at[:2]] != [JACKS[ref], Y_JACK] or (len(at) > 2 and float(at[2]) != 0):
                sys.exit(f"Recuso: {ref} fora da posição fixa: {at}")
            if bloco.count('(layer "Edge.Cuts")') != 7:
                sys.exit(f"Recuso: {ref} não tem os 7 desenhos de borda do footprint padrão.")
            novo = bloco.replace('(layer "Edge.Cuts")', '(layer "Dwgs.User")')
            novo, k = re.subn(r'\(descr "(?:[^"\\]|\\.)*"\)', lambda m: dump(["descr", Q(descr_lib)]), novo,
                              count=1)
            if k != 1:
                sys.exit(f"Recuso: {ref} sem descr.")
            trocas.append((ini, fim, novo))
            jacks_ok.add(ref)
    if len(trocas) != 4 or jacks_ok != set(JACKS):
        sys.exit(f"Recuso: esperava o retângulo de Edge.Cuts e {sorted(JACKS)}; achei {sorted(jacks_ok)} "
                 f"e {len(trocas) - len(jacks_ok)} retângulo(s).")
    for ini, fim, novo in sorted(trocas, reverse=True):
        texto = texto[:ini] + novo + texto[fim:]
    open(PCB, "w", encoding="utf-8").write(texto)
    print("contorno com 3 entalhes; J1-J3 com a borda em Dwgs.User")


if __name__ == "__main__":
    main()
