#!/usr/bin/env python3
"""Apaga da placa os footprints que ficaram sem símbolo depois do "Update PCB from Schematic".

Registro da edição de 26/11/2026 (o KiCad precisa estar fechado). O "Update PCB" foi feito sem a opção
de excluir footprints sem símbolo; sobraram o C9 (0805) e o U2 (SOT-23-5), que saíram do esquemático
na passagem para "só THT" (hardware/esquematico/aplica_tht.py). A DRC com --schematic-parity acusava
"Extra footprint" nos dois. Decisão do usuário: apagar por script.

Só retira os blocos (footprint ...) de nível 1 cujo Reference está em ORFAOS; o resto do arquivo fica
igual, byte a byte (a posição de cada bloco é achada no texto e o bloco é cortado). Recusa rodar se
algum deles já não estiver na placa.
Depois: kicad-cli pcb drc --schematic-parity.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "esquematico"))
from sexpr import filho, filhos, parse  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
PCB = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_pcb")
ORFAOS = {"C9", "U2"}


def blocos_nivel1(texto):
    """(início, fim) de cada lista filha direta da raiz; fim exclusivo."""
    spans, prof, ini, i, n = [], 0, None, 0, len(texto)
    while i < n:
        c = texto[i]
        if c == '"':
            i += 1
            while texto[i] != '"':
                i += 2 if texto[i] == "\\" else 1
        elif c == "(":
            prof += 1
            if prof == 2:
                ini = i
        elif c == ")":
            if prof == 2:
                spans.append((ini, i + 1))
            prof -= 1
        i += 1
    return spans


def referencia(no):
    for p in filhos(no, "property"):
        if p[1] == "Reference":
            return str(p[2])
    return None


def main():
    texto = open(PCB, encoding="utf-8").read()
    cortes = []
    for ini, fim in blocos_nivel1(texto):
        if not texto.startswith("(footprint", ini):
            continue
        no = parse(texto[ini:fim])
        ref = referencia(no)
        if ref in ORFAOS:
            # leva junto a quebra de linha e a indentação antes do bloco
            k = ini
            while k > 0 and texto[k - 1] in " \t":
                k -= 1
            if k > 0 and texto[k - 1] == "\n":
                k -= 1
            cortes.append((k, fim, ref, str(no[1]), filho(no, "at")))
    achados = {c[2] for c in cortes}
    if achados != ORFAOS or len(cortes) != len(ORFAOS):
        sys.exit(f"Recuso: esperava um bloco de cada {sorted(ORFAOS)}, achei {sorted(c[2] for c in cortes)}.")
    for k, fim, ref, fp, at in sorted(cortes, reverse=True):
        texto = texto[:k] + texto[fim:]
        print(f"apagado {ref}: {fp} em {at[1:]}")
    open(PCB, "w", encoding="utf-8").write(texto)


if __name__ == "__main__":
    main()
