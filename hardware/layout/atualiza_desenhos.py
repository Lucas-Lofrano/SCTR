#!/usr/bin/env python3
"""Copia para a placa os desenhos (linhas, arcos, retângulos, textos) dos footprints sctr:* da biblioteca.

Faz o papel de "Update Footprints from Library" só para os desenhos: pads, campos (referência e valor, com as
posições escolhidas na placa), posição e rotação de cada footprint ficam como estão. Usado depois de
regenerar hardware/lib/sctr.pretty com gera_footprints_tht.py (01/12/2026: serigrafia recortada em volta dos
pads, bico do jack em Dwgs.User e sem o "K" da serigrafia no DO-35). O KiCad precisa estar fechado.

No .kicad_pcb os desenhos de um footprint ficam em coordenadas do próprio footprint, as mesmas do
.kicad_mod; por isso a troca é feita no texto (a API Python do KiCad 10 derruba o processo ao mover desenhos
entre footprints). No fim a placa é aberta e gravada pelo pcbnew, que normaliza o arquivo.

Uso: atualiza_desenhos.py [placa.kicad_pcb]
"""
import os
import sys
import uuid

import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, "..", "esquematico"))
from placa import blocos_nivel1  # noqa: E402
from sexpr import Q, dump, filho, parse  # noqa: E402

PCB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_pcb")
LIB = os.path.join(AQUI, "..", "lib", "sctr.pretty")
DESENHOS = ("fp_line", "fp_arc", "fp_rect", "fp_circle", "fp_poly")
# Os textos (fp_text) ficam os da placa: o ângulo gravado na placa já soma a rotação do footprint. Só sai o
# texto que a biblioteca não tem mais (o "K" da serigrafia do DO-35).


def _texto(g):
    return isinstance(g, list) and g and g[0] == "fp_text"


def _chave(g):
    return (str(g[2]), str(filho(g, "layer")[1]))


def desenhos_lib(nome, cache={}):
    if nome not in cache:
        arv = parse(open(os.path.join(LIB, nome + ".kicad_mod"), encoding="utf-8").read())
        cache[nome] = ([g for g in arv if isinstance(g, list) and g and g[0] in DESENHOS],
                       {_chave(g) for g in arv if _texto(g)})
    return cache[nome]


def troca(bloco):
    arv = parse(bloco)
    nome_completo = str(arv[1])
    if not nome_completo.startswith("sctr:"):
        return bloco, None
    nome = nome_completo.split(":", 1)[1]
    base = str(filho(arv, "uuid")[1])
    graficos, textos = desenhos_lib(nome)
    novos = []
    for i, g in enumerate(graficos):
        c = parse(dump(g))  # cópia
        if filho(c, "uuid") is None:
            c.append(["uuid", Q(str(uuid.uuid5(uuid.UUID(base), f"desenho-{i}")))])
        novos.append(c)
    pos = next(i for i, g in enumerate(arv) if isinstance(g, list) and g and g[0] in DESENHOS)
    resto = [g for g in arv if not (isinstance(g, list) and g and g[0] in DESENHOS)
             and not (_texto(g) and _chave(g) not in textos)]
    resto[pos:pos] = novos
    return dump(resto, 1).lstrip("\t"), nome


def main():
    texto = open(PCB, encoding="utf-8").read()
    partes, ultimo, contagem = [], 0, {}
    for a, b in blocos_nivel1(texto):
        if not texto.startswith("(footprint", a):
            continue
        novo, nome = troca(texto[a:b])
        if nome:
            partes += [texto[ultimo:a], novo]
            ultimo = b
            contagem[nome] = contagem.get(nome, 0) + 1
    partes.append(texto[ultimo:])
    with open(PCB, "w", encoding="utf-8") as f:
        f.write("".join(partes))
    pcbnew.SaveBoard(PCB, pcbnew.LoadBoard(PCB))
    for nome, n in sorted(contagem.items()):
        print(f"{n:2d} x {nome}")


if __name__ == "__main__":
    main()
