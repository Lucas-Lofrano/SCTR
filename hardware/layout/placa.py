"""Leitura do .kicad_pcb como texto, para editar blocos sem regravar o resto do arquivo."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "esquematico"))
from sexpr import filhos  # noqa: E402

PCB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "modulo1", "sctr_mod1.kicad_pcb")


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


def inicio_da_linha(texto, ini):
    """Recua sobre a indentação e a quebra de linha antes de um bloco (para cortá-lo inteiro)."""
    k = ini
    while k > 0 and texto[k - 1] in " \t":
        k -= 1
    if k > 0 and texto[k - 1] == "\n":
        k -= 1
    return k


def referencia(no):
    for p in filhos(no, "property"):
        if p[1] == "Reference":
            return str(p[2])
    return None
