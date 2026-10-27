"""Leitura e escrita mínimas de S-expressions do KiCad (símbolos e esquemáticos).

Uma lista é uma `list` Python; átomos são `str`. Strings entre aspas viram `Q` (subclasse de str),
para serem reescritas com aspas.
"""
import re


class Q(str):
    """Átomo que estava entre aspas."""


_TOKEN = re.compile(r'\s*(?:(\()|(\))|"((?:[^"\\]|\\.)*)"|([^\s()"]+))', re.S)


def parse(texto):
    pilha = [[]]
    for m in _TOKEN.finditer(texto):
        abre, fecha, aspas, atomo = m.groups()
        if abre:
            pilha.append([])
        elif fecha:
            no = pilha.pop()
            pilha[-1].append(no)
        elif aspas is not None:
            pilha[-1].append(Q(aspas.replace('\\"', '"').replace("\\\\", "\\")))
        elif atomo is not None:
            pilha[-1].append(atomo)
    return pilha[0][0]


def _atomo(a):
    if isinstance(a, Q):
        return '"' + a.replace("\\", "\\\\").replace('"', '\\"') + '"'
    return str(a)


def dump(no, nivel=0):
    """Escreve no estilo do KiCad: listas com sublistas quebram linha e indentam com tab."""
    if not isinstance(no, list):
        return _atomo(no)
    tab = "\t" * nivel
    if not any(isinstance(x, list) for x in no):
        return tab + "(" + " ".join(_atomo(x) for x in no) + ")"
    cabeca = []
    for x in no:
        if isinstance(x, list):
            break
        cabeca.append(_atomo(x))
    resto = no[len(cabeca):]
    linhas = [tab + "(" + " ".join(cabeca)]
    for x in resto:
        if isinstance(x, list):
            linhas.append(dump(x, nivel + 1))
        else:
            linhas.append("\t" * (nivel + 1) + _atomo(x))
    linhas.append(tab + ")")
    return "\n".join(linhas)


def filhos(no, nome):
    return [x for x in no if isinstance(x, list) and x and x[0] == nome]


def filho(no, nome):
    f = filhos(no, nome)
    return f[0] if f else None
