#!/usr/bin/env python3
"""Gera a biblioteca própria do projeto (formato KiCad 10).

Saídas (relativas a este arquivo):
  sctr.kicad_sym                           símbolos WeAct_ESP32-C6-Mini e Mini560_5V
  sctr.pretty/WeAct_ESP32-C6-Mini.kicad_mod barras fêmea 2x15 + contorno + área da antena
  sctr.pretty/Fuse_Bourns_MF-R050.kicad_mod PTC radial

Fontes das cotas:
  WeAct: docs/referencias/WeActStudio_ESP32-C6-MINI/3D.step (furos: passo 2,54 mm, filas a
         17,73 mm, Ø 0,965 mm) e "ESP32C6-MINI Board Shape 外形.pdf" p.1-2 (contorno 45,087 x
         20,597 mm; 1º furo a ~1,70 mm da borda da USB; faixa sem cobre da antena ~3,94 mm).
         Pinagem: ESP32_C6_MINI_Sch.pdf (H1 e H2).
  MF-R050: datasheets/MF-R_Bourns.pdf p.3 (A máx. 7,9; E máx. 3,1; C = 5,1 ± 0,7; terminal Ø 0,51).
Regras de CNC assumidas (hardware/etapa1_levantamento.md, Seção 6): anel >= 0,6 mm.

Uso: python3 gera_pecas.py   (sobrescreve as saídas)
"""
import os
import uuid

AQUI = os.path.dirname(os.path.abspath(__file__))
NS = uuid.UUID("6f1d2c3e-0000-4000-8000-5c7400000001")  # UUIDs determinísticos


def uid(nome):
    return str(uuid.uuid5(NS, nome))


def fmt(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


# ---------------------------------------------------------------------------------------------
# Símbolos
# ---------------------------------------------------------------------------------------------
def prop(nome, valor, x, y, hide=False):
    h = "\n\t\t\t(hide yes)" if hide else ""
    return f"""		(property "{nome}" "{valor}"
			(at {fmt(x)} {fmt(y)} 0)
			(show_name no)
			(do_not_autoplace no){h}
			(effects
				(font
					(size 1.27 1.27)
				)
			)
		)
"""


def pin(tipo, x, y, ang, nome, numero, length=3.81):
    return f"""			(pin {tipo} line
				(at {fmt(x)} {fmt(y)} {ang})
				(length {fmt(length)})
				(name "{nome}"
					(effects
						(font
							(size 1.27 1.27)
						)
					)
				)
				(number "{numero}"
					(effects
						(font
							(size 1.27 1.27)
						)
					)
				)
			)
"""


def simbolo(nome, ref, valor, fp, ds, desc, kw, x0, y0, x1, y1, pinos):
    s = f"""	(symbol "{nome}"
		(exclude_from_sim no)
		(in_bom yes)
		(on_board yes)
		(in_pos_files yes)
		(duplicate_pin_numbers_are_jumpers no)
"""
    s += prop("Reference", ref, x0, y0 + 1.27)
    s += prop("Value", valor, x0, y1 - 1.27)
    s += prop("Footprint", fp, 0, 0, hide=True)
    s += prop("Datasheet", ds, 0, 0, hide=True)
    s += prop("Description", desc, 0, 0, hide=True)
    s += prop("ki_keywords", kw, 0, 0, hide=True)
    s += f"""		(symbol "{nome}_1_1"
			(rectangle
				(start {fmt(x0)} {fmt(y0)})
				(end {fmt(x1)} {fmt(y1)})
				(stroke
					(width 0.254)
					(type default)
				)
				(fill
					(type background)
				)
			)
"""
    for p in pinos:
        s += pin(*p)
    s += "\t\t)\n\t\t(embedded_fonts no)\n\t)\n"
    return s


# Pinagem da WeAct (esquemático ESP32_C6_MINI_Sch.pdf: barras H1 e H2, pinos 1->15)
H1 = ["IO0", "IO1", "IO2", "IO3", "IO4", "IO5", "IO6", "IO7", "IO8", "IO9", "CHIP_PU",
      "3V3", "3V3", "GND", "GND"]
H2 = ["IO23", "IO22", "IO21", "IO20", "IO19", "IO18", "RX/IO17", "TX/IO16", "IO15", "IO14",
      "IO13", "IO12", "5V", "GND", "GND"]


def tipo_pino_weact(nome, numero):
    # Uma fonte por rede para o ERC: o 1º pino de 3V3 e o de 5V são saídas de alimentação;
    # GND é entrada de alimentação (a rede GND recebe PWR_FLAG); repetições são passivas.
    if nome == "3V3":
        return "power_out" if numero == 12 else "passive"
    if nome == "5V":
        return "power_out"
    if nome == "GND":
        return "power_in" if numero == 14 else "passive"
    if nome == "CHIP_PU":
        return "input"
    return "bidirectional"


def simbolo_weact():
    pinos = []
    x0, x1 = -12.7, 12.7
    for i, nome in enumerate(H1):
        n = i + 1
        pinos.append((tipo_pino_weact(nome, n), x0 - 3.81, 17.78 - 2.54 * i, 0, nome, str(n)))
    for i, nome in enumerate(H2):
        n = i + 16
        pinos.append((tipo_pino_weact(nome, n), x1 + 3.81, 17.78 - 2.54 * i, 180, nome, str(n)))
    return simbolo(
        "WeAct_ESP32-C6-Mini", "U", "WeAct_ESP32-C6-Mini",
        "sctr:WeAct_ESP32-C6-Mini",
        "docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf",
        "Placa WeAct Studio ESP32-C6-Mini (ESP32-C6FH4) em 2 barras fêmea 1x15; filas a 17,73 mm. "
        "Pinos 1-15 = barra H1 (IO0..GND), 16-30 = barra H2 (IO23..GND).",
        "ESP32-C6 WeAct module",
        x0, 20.32, x1, -20.32, pinos)


def simbolo_mini560():
    # Numeração provisória: o footprint depende do módulo comprado (sem cotas oficiais).
    pinos = [
        ("power_in", -12.7, 2.54, 0, "IN+", "1"),
        ("power_in", -12.7, -2.54, 0, "IN-", "2"),
        ("power_out", 12.7, 2.54, 180, "OUT+", "3"),
        ("power_in", 12.7, -2.54, 180, "OUT-", "4"),
    ]
    return simbolo(
        "Mini560_5V", "M", "Mini560_5V", "",
        "datasheets/Mini560/Mini560_5V_GogoTronics_testes.pdf",
        "Módulo conversor buck Mini560, saída fixa 5 V; entrada testada 7-20 V (sem datasheet "
        "oficial). IN- e OUT- são o mesmo GND no módulo. Footprint pendente.",
        "buck DC-DC 5V module",
        -8.89, 5.08, 8.89, -5.08, pinos)


def gera_simbolos():
    s = '(kicad_symbol_lib\n\t(version 20251024)\n\t(generator "sctr_gera_pecas")\n' \
        '\t(generator_version "10.0")\n'
    s += simbolo_mini560()
    s += simbolo_weact()
    s += ")\n"
    with open(os.path.join(AQUI, "sctr.kicad_sym"), "w") as f:
        f.write(s)


# ---------------------------------------------------------------------------------------------
# Footprints
# ---------------------------------------------------------------------------------------------
def texto(tipo_prop, valor, x, y, camada, hide=False, tam=1.0):
    h = "\n\t\t(hide yes)" if hide else ""
    return f"""	(property "{tipo_prop}" "{valor}"
		(at {fmt(x)} {fmt(y)} 0)
		(layer "{camada}"){h}
		(uuid "{uid(valor + tipo_prop + camada)}")
		(effects
			(font
				(size {fmt(tam)} {fmt(tam)})
				(thickness {fmt(tam * 0.15)})
			)
		)
	)
"""


def fp_text(txt, x, y, camada, tam=1.0, chave=""):
    return f"""	(fp_text user "{txt}"
		(at {fmt(x)} {fmt(y)} 0)
		(layer "{camada}")
		(uuid "{uid('t' + txt + camada + chave + fmt(x) + fmt(y))}")
		(effects
			(font
				(size {fmt(tam)} {fmt(tam)})
				(thickness {fmt(tam * 0.15)})
			)
		)
	)
"""


def linha(x0, y0, x1, y1, camada, w):
    return f"""	(fp_line
		(start {fmt(x0)} {fmt(y0)})
		(end {fmt(x1)} {fmt(y1)})
		(stroke
			(width {fmt(w)})
			(type solid)
		)
		(layer "{camada}")
		(uuid "{uid('l' + camada + fmt(x0) + fmt(y0) + fmt(x1) + fmt(y1))}")
	)
"""


def ret(x0, y0, x1, y1, camada, w):
    return f"""	(fp_rect
		(start {fmt(x0)} {fmt(y0)})
		(end {fmt(x1)} {fmt(y1)})
		(stroke
			(width {fmt(w)})
			(type solid)
		)
		(fill no)
		(layer "{camada}")
		(uuid "{uid('r' + camada + fmt(x0) + fmt(y0) + fmt(x1) + fmt(y1))}")
	)
"""


def pad_tht(num, x, y, diam, furo, forma="circle"):
    return f"""	(pad "{num}" thru_hole {forma}
		(at {fmt(x)} {fmt(y)})
		(size {fmt(diam)} {fmt(diam)})
		(drill {fmt(furo)})
		(layers "*.Cu" "*.Mask")
		(remove_unused_layers no)
		(uuid "{uid('p' + str(num) + fmt(x) + fmt(y))}")
	)
"""


def cabecalho_fp(nome, descr, tags, ref_xy, val_xy):
    return f"""(footprint "{nome}"
	(version 20260206)
	(generator "sctr_gera_pecas")
	(generator_version "10.0")
	(layer "F.Cu")
	(descr "{descr}")
	(tags "{tags}")
""" + texto("Reference", "REF**", *ref_xy, "F.SilkS") + texto("Value", nome, *val_xy, "F.Fab")


# Cotas da WeAct (origem no pad 1 = IO0; +x aponta para a antena; fila H2 em +y)
PASSO = 2.54
FILAS = 17.73
X_USB = -(14 * PASSO + 1.70)       # borda do lado da USB: 1,70 mm além do último furo
X_ANT = X_USB + 45.087             # borda do lado da antena
Y_TOP = -(20.597 - FILAS) / 2      # contorno centrado entre as filas
Y_BOT = Y_TOP + 20.597
X_ANT_LIVRE = X_ANT - 3.94         # início da faixa sem cobre da antena na própria WeAct
FURO_BARRA = 1.0                   # barra fêmea 2,54 mm (pino quadrado de 0,64 mm)
# Pad de 2,1 mm (anel de 0,55 mm): com 2,2 mm sobravam 0,34 mm entre pads a 2,54 mm, abaixo da isolação
# de 0,4 mm da CNC. Decisão do usuário em 27/11/2026: 2,54 - 2,1 = 0,44 mm.
PAD_BARRA = 2.1
BARRA_MEIA = 1.27                  # meia largura do corpo da barra fêmea (passo 2,54 mm)


def footprint_weact():
    s = cabecalho_fp(
        "WeAct_ESP32-C6-Mini",
        "WeAct Studio ESP32-C6-Mini sobre 2 barras fêmea 1x15 (passo 2,54 mm, filas a 17,73 mm "
        "pelo 3D.step). Pads de 2,1 mm (anel de 0,55 mm; 0,44 mm entre pads) para placa sem metalização. Área sem cobre sob a "
        "antena (3,94 mm + 0,5 mm de margem).",
        "WeAct ESP32-C6 module socket",
        (X_USB + 4, Y_TOP - 1.6), (X_USB + 22, Y_BOT + 1.6))
    s += "\t(attr through_hole)\n\t(duplicate_pad_numbers_are_jumpers no)\n"
    # contorno do módulo (F.Fab) e na serigrafia, afastado 0,2 mm
    s += ret(X_USB, Y_TOP, X_ANT, Y_BOT, "F.Fab", 0.1)
    s += ret(X_USB - 0.2, Y_TOP - 0.2, X_ANT + 0.2, Y_BOT + 0.2, "F.SilkS", 0.12)
    # Courtyard só nas faixas das barras fêmea: o módulo fica elevado sobre elas e a face de baixo da
    # WeAct não tem componentes; o usuário liberou peças baixas embaixo dela (26/11/2026). O contorno
    # do módulo continua em F.Fab e F.SilkS; a área da antena é protegida pela zona de exclusão.
    x_fim, x_ini = -14 * PASSO - BARRA_MEIA, BARRA_MEIA
    for y_fila in (0.0, FILAS):
        s += ret(x_fim - 0.25, y_fila - BARRA_MEIA - 0.25, x_ini + 0.25, y_fila + BARRA_MEIA + 0.25,
                 "F.CrtYd", 0.05)
    # limite da faixa da antena
    s += linha(X_ANT_LIVRE, Y_TOP, X_ANT_LIVRE, Y_BOT, "F.Fab", 0.1)
    s += linha(X_ANT_LIVRE, Y_TOP - 0.2, X_ANT_LIVRE, Y_BOT + 0.2, "F.SilkS", 0.12)
    s += fp_text("ANT", (X_ANT_LIVRE + X_ANT) / 2, FILAS / 2, "F.SilkS", 1.0)
    s += fp_text("USB", X_USB + 1.6, FILAS / 2, "F.SilkS", 1.0)
    s += fp_text("${REFERENCE}", -16, FILAS / 2, "F.Fab", 1.0)
    for i, nome in enumerate(H1):
        s += fp_text(nome, -i * PASSO, 2.2, "F.Fab", 0.5, "h1")
    for i, nome in enumerate(H2):
        s += fp_text(nome, -i * PASSO, FILAS - 2.2, "F.Fab", 0.5, "h2")
    for i in range(15):
        s += pad_tht(i + 1, -i * PASSO, 0, PAD_BARRA, FURO_BARRA, "rect" if i == 0 else "circle")
    for i in range(15):
        s += pad_tht(i + 16, -i * PASSO, FILAS, PAD_BARRA, FURO_BARRA)
    m = 0.5  # margem antes da faixa da antena
    s += f"""	(zone
		(layers "F.Cu" "B.Cu")
		(uuid "{uid('zona_antena')}")
		(name "Antena_WeAct")
		(hatch full 0.508)
		(connect_pads
			(clearance 0)
		)
		(min_thickness 0.254)
		(keepout
			(tracks not_allowed)
			(vias not_allowed)
			(pads not_allowed)
			(copperpour not_allowed)
			(footprints not_allowed)
		)
		(placement
			(enabled no)
			(sheetname "")
		)
		(fill
			(thermal_gap 0.508)
			(thermal_bridge_width 0.508)
			(island_removal_mode 0)
		)
		(polygon
			(pts
				(xy {fmt(X_ANT_LIVRE - m)} {fmt(Y_TOP - m)}) (xy {fmt(X_ANT + m)} {fmt(Y_TOP - m)}) (xy {fmt(X_ANT + m)} {fmt(Y_BOT + m)}) (xy {fmt(X_ANT_LIVRE - m)} {fmt(Y_BOT + m)})
			)
		)
	)
	(embedded_fonts no)
)
"""
    return s


def footprint_mfr050():
    c = 5.1          # passo nominal entre terminais (C)
    a, e = 7.9, 3.1  # largura máx. (A) e espessura máx. (E)
    furo = 0.8       # terminal de Ø 0,51 mm + folga para furação manual
    x0, x1 = c / 2 - a / 2, c / 2 + a / 2
    s = cabecalho_fp(
        "Fuse_Bourns_MF-R050",
        "PTC Bourns MF-R050, radial, estilo 1: passo 5,1 mm (± 0,7), corpo 7,9 x 3,1 mm máx. "
        "(MF-R_Bourns.pdf p.3). Anel de 0,6 mm (CNC).",
        "PTC polyfuse resettable radial MF-R050",
        (c / 2, -e / 2 - 1.4), (c / 2, e / 2 + 1.4))
    s += "\t(attr through_hole)\n\t(duplicate_pad_numbers_are_jumpers no)\n"
    s += ret(x0, -e / 2, x1, e / 2, "F.Fab", 0.1)
    s += ret(x0 - 0.12, -e / 2 - 0.12, x1 + 0.12, e / 2 + 0.12, "F.SilkS", 0.12)
    s += ret(x0 - 0.37, -e / 2 - 0.37, x1 + 0.37, e / 2 + 0.37, "F.CrtYd", 0.05)
    s += fp_text("${REFERENCE}", c / 2, 0, "F.Fab", 0.8)
    s += pad_tht(1, 0, 0, furo + 1.2, furo, "rect")
    s += pad_tht(2, c, 0, furo + 1.2, furo)
    s += "\t(embedded_fonts no)\n)\n"
    return s


def gera_footprints():
    d = os.path.join(AQUI, "sctr.pretty")
    os.makedirs(d, exist_ok=True)
    for nome, conteudo in (("WeAct_ESP32-C6-Mini", footprint_weact()),
                           ("Fuse_Bourns_MF-R050", footprint_mfr050())):
        with open(os.path.join(d, nome + ".kicad_mod"), "w") as f:
            f.write(conteudo)


if __name__ == "__main__":
    gera_simbolos()
    gera_footprints()
    print("WeAct: borda USB x=%.3f, borda antena x=%.3f, y=%.3f..%.3f, antena livre a partir de x=%.3f"
          % (X_USB, X_ANT, Y_TOP, Y_BOT, X_ANT_LIVRE))
