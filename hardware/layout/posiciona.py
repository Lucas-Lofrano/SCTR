#!/usr/bin/env python3
"""Posicionamento dos componentes na placa (etapa 1 do layout). O KiCad precisa estar fechado.

Altera só a posição e a rotação dos footprints da tabela POS. Os ângulos dos pads e dos textos são
corrigidos pela mesma diferença de rotação, como o KiCad faz ao girar um footprint (no arquivo eles
são absolutos). Pode rodar de novo: as posições são absolutas.

Também:
  - trava U3 e J1-J3 (posições fixas, decisão do usuário) e recusa rodar se estiverem fora do lugar;
  - troca o courtyard da cópia do U3 na placa pelo da biblioteca (só as faixas das barras fêmea).

Coordenadas em mm, na placa (contorno de (100; 50) a (180; 130)). Rotação em graus, anti-horária.
Footprints: pad 1 na origem; rot 270 = pad 2 abaixo do pad 1; rot 90 = pad 2 acima; rot 180 = à esquerda.
Depois: kicad-cli pcb drc --schematic-parity.
"""
import os
import re
import sys

from placa import PCB, blocos_nivel1, referencia

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "esquematico"))
from sexpr import dump, filho, filhos, parse  # noqa: E402

LIB_WEACT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib", "sctr.pretty",
                         "WeAct_ESP32-C6-Mini.kicad_mod")

FIXOS = {"U3": (125.2835, 70.865, 180), "J1": (120.35, 124.5, 0), "J2": (140.0, 124.5, 0),
         "J3": (159.65, 124.5, 0)}

# ref: (x, y, rot, grupo)
POS = {
    # Canais: burden à esquerda de cada jack (pad de cima = SCT, de baixo = VMID no barramento de baixo)
    "R1": (111.5, 115.59, 270, "canal"), "R2": (130.175, 115.59, 270, "canal"),
    "R3": (149.825, 115.59, 270, "canal"),
    # Jumpers em cima do pino T de cada jack (pino 1 embaixo)
    "JP1": (125.35, 114.5, 180, "canal"), "JP2": (145.0, 114.5, 180, "canal"),
    "JP3": (164.65, 114.5, 180, "canal"),
    # 4K7 do ADC alinhados logo abaixo dos pinos 1-3 (pad de cima = ADC)
    "R4": (123.2, 75.6, 270, "canal"), "R5": (127.82, 75.6, 270, "canal"),
    "R6": (131.0, 75.6, 270, "canal"),
    # Grampos e C do ADC embaixo da WeAct (pads de baixo = ADC)
    "D1": (124.6, 58.38, 270, "adc"), "D2": (127.3, 66.0, 90, "adc"), "C1": (130.5, 66.0, 90, "adc"),
    "D3": (134.0, 58.38, 270, "adc"), "D4": (136.7, 66.0, 90, "adc"), "C2": (139.9, 66.0, 90, "adc"),
    "D5": (143.4, 58.38, 270, "adc"), "D6": (146.1, 66.0, 90, "adc"), "C3": (149.3, 66.0, 90, "adc"),
    # 3V3A: ferrite logo abaixo dos pinos 12/13, 3V3A sai na direita
    "FB1": (153.22, 75.0, 0, "3v3a"), "C10": (171.2, 79.1, 180, "3v3a"), "C11": (160.6, 79.1, 0, "3v3a"),
    # Degrau: resistores do GPIO3 logo abaixo do pino 4 (pontes sobre a faixa de alimentação)
    "R21": (137.6, 75.4, 270, "rele"), "R14": (134.2, 75.4, 270, "rele"),
    "Q1": (133.8, 89.6, 0, "rele"), "D14": (155.0, 87.4, 180, "rele"), "K1": (158.6, 92.0, 180, "rele"),
    # Botão logo abaixo do pino 8
    "SW1": (141.0, 75.0, 0, "botao"),
    # Gerador: X à esquerda do K1, B à direita
    "R15": (133.0, 104.6, 0, "gerador"), "C8": (138.2, 98.6, 0, "gerador"),
    "TP1": (133.6, 99.8, 0, "gerador"),
    "D13": (145.3, 100.6, 0, "gerador"), "D12": (153.2, 104.0, 180, "gerador"),
    "R12": (144.2, 97.2, 0, "gerador"), "R16": (155.4, 100.8, 0, "gerador"),
    "R13": (168.4, 96.0, 270, "gerador"), "D7": (165.5, 80.4, 270, "gerador"),
    "D8": (165.38, 92.6, 0, "gerador"), "R17": (162.6, 93.16, 90, "gerador"),
    # Vmid e U1 na área livre da esquerda
    "U1": (108.0, 90.0, 0, "vmid"), "C6": (115.62, 86.6, 180, "vmid"),
    "R7": (104.7, 83.2, 270, "vmid"), "R8": (103.1, 101.3, 270, "vmid"),
    "C5": (103.1, 98.4, 0, "vmid"), "R9": (106.3, 101.5, 270, "vmid"), "C4": (105.0, 115.5, 180, "vmid"),
    "TP3": (111.8, 102.0, 0, "vmid"),
}


def _num(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def _rot_de(at):
    return float(at[3]) if len(at) > 3 else 0.0


def _gira_angulo(at, delta, texto=False):
    a = (_rot_de(at) + delta) % 360
    if texto and 90 < a <= 270:      # texto de pé, como o KiCad mostra
        a = (a + 180) % 360
    if a > 180:
        a -= 360
    if len(at) > 3:
        at[3] = _num(a)
    elif abs(a) > 1e-9:
        at.append(_num(a))


def move(no, x, y, rot):
    at = filho(no, "at")
    delta = rot - _rot_de(at)
    at[1:] = [_num(x), _num(y)] + ([_num(rot % 360 if rot % 360 <= 180 else rot % 360 - 360)]
                                   if rot % 360 else [])
    for pad in filhos(no, "pad"):
        _gira_angulo(filho(pad, "at"), delta)
    for p in filhos(no, "property") + filhos(no, "fp_text"):
        a = filho(p, "at")
        if a is not None:
            _gira_angulo(a, delta, texto=True)


def trava(bloco):
    if "\t\t(locked yes)\n" in bloco[:200]:
        return bloco
    return bloco.replace("\n", "\n\t\t(locked yes)", 1)


def courtyard_weact(bloco):
    lib = open(LIB_WEACT, encoding="utf-8").read()
    novos = [m.group(0) for m in re.finditer(r'\t\(fp_rect\n(?:\t\t.*\n)*?\t\t\(layer "F\.CrtYd"\)\n'
                                             r'(?:\t\t.*\n)*?\t\)\n', lib)]
    assert len(novos) == 2, "courtyard da WeAct na biblioteca: esperava 2 retângulos"
    velho = re.compile(r'\t\t\(fp_rect\n(?:\t\t\t.*\n)*?\t\t\t\(layer "F\.CrtYd"\)\n(?:\t\t\t.*\n)*?\t\t\)\n')
    achados = velho.findall(bloco)
    if len(achados) == 1:
        bloco = bloco.replace(achados[0], "".join("\t" + linha + "\n" for n in novos
                                                  for linha in n.rstrip("\n").split("\n")))
    elif len(achados) != 2:
        sys.exit(f"Recuso: U3 com {len(achados)} retângulos de courtyard.")
    return bloco


def main():
    texto = open(PCB, encoding="utf-8").read()
    trocas, vistos = [], set()
    for ini, fim in blocos_nivel1(texto):
        bloco = texto[ini:fim]
        if not bloco.startswith("(footprint"):
            continue
        no = parse(bloco)
        ref = referencia(no)
        vistos.add(ref)
        if ref in FIXOS:
            at = [float(v) for v in filho(no, "at")[1:]] + [0.0]
            if [round(v, 4) for v in at[:3]] != [round(v, 4) for v in FIXOS[ref]]:
                sys.exit(f"Recuso: {ref} fora da posição fixa: {at[:3]}")
            novo = trava(bloco)
            if ref == "U3":
                novo = courtyard_weact(novo)
            trocas.append((ini, fim, novo))
        elif ref in POS:
            x, y, rot, _ = POS[ref]
            move(no, x, y, rot)
            trocas.append((ini, fim, dump(no, 1).lstrip("\t")))
    faltam = vistos - set(FIXOS) - set(POS) - {"H1", "H2", "H3", "H4"}
    sobram = set(POS) - vistos
    if faltam or sobram:
        sys.exit(f"Recuso: sem posição para {sorted(faltam)}; não estão na placa: {sorted(sobram)}")
    for ini, fim, novo in sorted(trocas, reverse=True):
        texto = texto[:ini] + novo + texto[fim:]
    open(PCB, "w", encoding="utf-8").write(texto)
    print(f"{len(POS)} footprints posicionados; U3 e J1-J3 travados")


if __name__ == "__main__":
    main()
