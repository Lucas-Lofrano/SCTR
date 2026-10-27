#!/usr/bin/env python3
"""Confere o esquemático desenhado contra a netlist de referência (circuito.py).

Uso:
  python3 compara_netlist.py                  exporta a netlist de hardware/modulo1/sctr_mod1.kicad_sch
                                              com kicad-cli e compara
  python3 compara_netlist.py arquivo.net      compara uma netlist já exportada (formato kicadsexpr)
  python3 compara_netlist.py --autoteste      gera uma netlist falsa a partir da referência, injeta
                                              erros e confere que o comparador os acusa

Compara: componentes (presença, valor e footprint) e redes (conjunto exato de pinos). Redes com label
precisam ter o mesmo nome; redes de "fio" são casadas só pelos pinos.
"""
import os
import re
import subprocess
import sys
import tempfile

from circuito import ALIMENTACAO, COMPONENTES, LABELS, confere

AQUI = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(AQUI, "..", "modulo1", "sctr_mod1.kicad_sch")


def le_netlist(texto):
    comps = {}
    # componentes: bloco (comp (ref "X") ... ) até o próximo (comp ou (libparts; o KiCad 10
    # escreve um parêntese por linha, então os separadores aceitam qualquer espaço
    blocos = re.split(r'\(comp\s*\(ref ', texto.split("(libparts")[0])
    for b in blocos[1:]:
        ref = re.match(r'"([^"]+)"', b).group(1)
        val = re.search(r'\(value "([^"]*)"\)', b)
        fp = re.search(r'\(footprint "([^"]*)"\)', b)
        comps[ref] = (val.group(1) if val else "", fp.group(1) if fp else "")
    redes = {}
    for m in re.finditer(r'\(net\s*\(code "?\d+"?\)\s*\(name "([^"]*)"\)(.*?)(?=\(net\s*\(code|\Z)', texto, re.S):
        nome = m.group(1)
        nos = set(re.findall(r'\(node\s*\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', m.group(2)))
        if nome.startswith("unconnected-") or not nos:
            continue
        redes[nome.lstrip("/")] = nos
    return comps, redes


def compara(comps, redes):
    erros = []
    ref_comp = {c["ref"]: c for c in COMPONENTES if not c["ref"].startswith("#")}
    for ref, c in sorted(ref_comp.items()):
        if ref not in comps:
            erros.append(f"falta o componente {ref}")
            continue
        val, fp = comps[ref]
        if val != c["valor"]:
            erros.append(f"{ref}: valor '{val}' (esperado '{c['valor']}')")
        if fp != c["footprint"]:
            erros.append(f"{ref}: footprint '{fp}' (esperado '{c['footprint'] or 'vazio'}')")
    for ref in sorted(set(comps) - set(ref_comp)):
        erros.append(f"componente a mais: {ref}")

    ref_redes = confere()
    por_pinos = {frozenset(v): k for k, v in redes.items()}
    for nome, pinos in sorted(ref_redes.items()):
        alvo = por_pinos.get(frozenset(pinos))
        if alvo is None:
            # diagnóstico: em que redes desenhadas esses pinos foram parar
            onde = {}
            for p in pinos:
                for n, nos in redes.items():
                    if p in nos:
                        onde.setdefault(n, []).append(p)
            soltos = sorted(set(pinos) - {p for v in onde.values() for p in v})
            det = "; ".join(f"{n}: {sorted(v)}" for n, v in onde.items())
            erros.append(f"rede {nome}: pinos divididos/misturados -> {det}"
                         + (f"; sem ligação: {soltos}" if soltos else ""))
        elif (nome in LABELS or nome in ALIMENTACAO) and alvo != nome:
            erros.append(f"rede {nome}: pinos certos, mas o nome desenhado é '{alvo}'")
    usadas = {frozenset(v) for v in ref_redes.values()}
    for n, nos in sorted(redes.items()):
        if frozenset(nos) not in usadas and not any(nos <= v for v in map(set, usadas)):
            erros.append(f"rede desenhada sem correspondente: {n} {sorted(nos)}")
    return erros


def netlist_falsa(mutacao=None):
    """Netlist no formato kicadsexpr montada a partir da referência (para o autoteste)."""
    linhas = ["(export (version \"E\")", "  (components"]
    for c in COMPONENTES:
        if c["ref"].startswith("#"):
            continue
        val, fp = c["valor"], c["footprint"]
        if mutacao == "valor" and c["ref"] == "R1":
            val = "180 1%"
        linhas.append(f'    (comp (ref "{c["ref"]}")\n      (value "{val}")\n      (footprint "{fp}"))')
    linhas.append("  )\n  (libparts)\n  (nets")
    redes = {k: set(v) for k, v in confere().items()}
    if mutacao == "pino":  # D7 invertido: K em GND e A em 3V3A
        redes["+3.3VA"].discard(("D7", "1")); redes["GEN_B"].discard(("D7", "2"))
        redes["GEN_B"].discard(("D8", "1"))
        redes["+3.3VA"].add(("D7", "2")); redes["GEN_B"].add(("D7", "1")); redes["GEN_B"].add(("D8", "1"))
    if mutacao == "nome":
        redes["VMID_X"] = redes.pop("VMID")
    for i, (n, nos) in enumerate(sorted(redes.items()), 1):
        nome = n if n in ALIMENTACAO else "/" + n
        corpo = "".join(f'\n      (node (ref "{r}") (pin "{p}") (pintype "passive"))' for r, p in sorted(nos))
        linhas.append(f'    (net (code "{i}") (name "{nome}") (class "Default"){corpo})')
    linhas.append("  ))")
    return "\n".join(linhas)


def autoteste():
    ok = True
    e = compara(*le_netlist(netlist_falsa()))
    print(f"referência contra ela mesma: {len(e)} erro(s)"); ok &= not e
    for m in ("valor", "pino", "nome"):
        e = compara(*le_netlist(netlist_falsa(m)))
        print(f"mutação '{m}': {len(e)} erro(s) -> {e[:2]}"); ok &= bool(e)
    print("AUTOTESTE", "OK" if ok else "FALHOU")
    return 0 if ok else 1


def main(argv):
    if argv and argv[0] == "--autoteste":
        return autoteste()
    if argv:
        texto = open(argv[0]).read()
    else:
        with tempfile.TemporaryDirectory() as d:
            saida = os.path.join(d, "sctr_mod1.net")
            subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr",
                            "-o", saida, SCH], check=True, capture_output=True)
            texto = open(saida).read()
    erros = compara(*le_netlist(texto))
    for x in erros:
        print("ERRO:", x)
    print(f"{len(erros)} divergência(s) em relação a netlist_referencia.csv")
    return 1 if erros else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
