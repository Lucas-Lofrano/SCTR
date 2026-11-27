"""Faixa de alimentação embaixo de R4-R6 (pré-roteamento). Uso: faixa.py placa.kicad_pcb sinais|gnd saida."""
import sys, pcbnew
FAIXA = {
    # 3V3A: faixa do FB1.pad2 (passa no D7.K); na esquerda, até o R7.1 e descida no C6.1/U1.8. 0,4 mm dos pads de GND do SW1
    "+3.3VA": [[(104.7, 83.2), (104.7, 81.3), (173.54, 81.3), (173.54, 75.0)], [(115.62, 81.3), (115.62, 90.0)],
               [(160.6, 79.1), (160.6, 81.3)], [(171.2, 79.1), (171.2, 81.3)]],   # C11.1 e C10.1
    # GEN_BUF_IN: do R17.2 (R17 rot 90) até o U1.5, descendo à direita do U1
    "Net-(U1B-+)": [[(162.6, 82.6), (118.6, 82.6), (118.6, 97.62), (115.62, 97.62)]],
    # GND: pino 14 -> faixa (passa nos pads de GND do SW1) -> borda esquerda, descendo até o C5/U1.4
    # VMID: por baixo dos furos sem cobre dos jacks (y 128,6), subindo em cada S e em cada burden; sobe à
    # direita do J3 (x 169,5; pad do H4 tem 5,4 mm) até o R13.2
    "/VMID": [[(106.3, 111.66), (107.5, 112.9), (107.5, 128.6), (111.5, 128.6), (111.5, 125.75)],
              [(111.5, 128.6), (117.35, 128.6), (117.35, 124.5), (123.35, 124.5),
               (123.35, 128.6), (137.0, 128.6), (137.0, 124.5), (143.0, 124.5), (143.0, 128.6), (156.65, 128.6),
               (156.65, 124.5), (162.65, 124.5), (162.65, 128.6), (169.5, 128.6), (169.5, 106.16), (168.4, 106.16)],
              [(130.175, 125.75), (130.175, 128.6)], [(149.825, 125.75), (149.825, 128.6)]],
    # BUS_TESTE: corredor entre a fileira T/R e o S de cada jack (y 122); sobe à direita de cada pino T
    "/BUS_TESTE": [[(111.8, 102.0), (109.3, 104.5), (109.3, 122.0), (127.65, 122.0)],
                   [(125.35, 109.42), (127.65, 109.42), (127.65, 122.0), (166.95, 122.0), (166.95, 109.42),
                    (164.65, 109.42)],
                   [(147.3, 122.0), (147.3, 109.42), (145.0, 109.42)]],
    # SEL_C: R6.2 -> desce em x 131 -> y 107,2 (acima do JP2) -> x 162 -> JP3.2 pela esquerda
    "Net-(JP3-Pin_2)": [[(131.0, 85.76), (131.0, 107.2), (162.0, 107.2), (162.0, 111.96), (164.65, 111.96)]],
    "GND": [[(158.3, 70.865), (158.0, 80.4), (101.3, 80.4), (101.3, 116.0)],
            [(105.6, 98.4), (108.0, 97.62)],                     # C5.2 -> U1.4
            [(176.0, 54.0), (178.6, 57.5), (178.6, 126.0)]],     # H2 -> borda direita -> H4 (liga as metades)
}
def poe(b, rede, pts):
    net = b.FindNet(rede); assert net, rede
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):  # pts: uma linha
        t = pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(pcbnew.FromMM(x0), pcbnew.FromMM(y0)))
        t.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(x1), pcbnew.FromMM(y1))); t.SetWidth(pcbnew.FromMM(0.5))
        t.SetLayer(pcbnew.B_Cu); t.SetNet(net); t.SetLocked(True); b.Add(t)
if __name__ == "__main__":
    ent, modo, sai = sys.argv[1:4]
    b = pcbnew.LoadBoard(ent)
    for rede, pts in FAIXA.items():
        if (modo == "gnd") == (rede == "GND"):
            for linha in pts:
                poe(b, rede, linha)
    pcbnew.SaveBoard(sai, b)
