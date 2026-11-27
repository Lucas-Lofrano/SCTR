#!/usr/bin/env python3
"""Verificações refeitas para a placa só com THT (26/11/2026): itens 3, 4, 5 e 6 do hardware/CLAUDE.md,
mais o acionamento do relé reed K1 (degrau) e a parcela nova do orçamento de 5 V (item 7).

Cada limite cita o arquivo em datasheets/ e a página ("p." = página do PDF). Premissas sem datasheet
estão marcadas como PREMISSA.

Uso: python3 verifica_tht.py   (código de saída 1 se alguma verificação falhar)
"""
import itertools
import math

FALHAS = []


def confere(nome, ok, detalhe):
    print(f"  [{'OK' if ok else 'FALHA'}] {nome}: {detalhe}")
    if not ok:
        FALHAS.append(nome)


def par(a, b):
    return a * b / (a + b)


def cantos(nominal, tol):
    return (nominal * (1 - tol), nominal * (1 + tol))


# ------------------------------------------------------------------ dados
V3A = 3.3                 # 3V3A nominal
VF_BAT85_7M6 = 0.39       # Vf máx. do BAT85S a ~7,6 mA (<= 0,40 V a 10 mA; BAT85S_Vishay_85513.pdf p.1)
VX_MAX = V3A + VF_BAT85_7M6     # 3,69 V (levantamento, K3)
VX_MIN = -VF_BAT85_7M6          # -0,39 V
TOL_R = 0.01              # Yageo MFR-25 "F" = ±1 % (Yageo_MFR.pdf p.2)
R_G = 50.0                # PREMISSA: saída do gerador (levantamento K2/K3; a confirmar no 2C53P)


def item3():
    print("\nItem 3 – limites durante sobretensão em X e B (gerador a ±10 V)")
    print(f"  X e B grampeados entre {VX_MIN:.2f} V e {VX_MAX:.2f} V pelos BAT85S (K3).")
    # MCP6002: VSS - 1,0 V a VDD + 1,0 V (MCP6001-2-4_Microchip_DS20001733L.pdf p.3)
    confere("MCP6002 +IN (via R17 10 kΩ)", VX_MIN >= -1.0 and VX_MAX <= V3A + 1.0,
            f"{VX_MIN:.2f} a {VX_MAX:.2f} V dentro de -1,0 a {V3A + 1.0:.1f} V (DS20001733L p.3)")
    # corrente na entrada: pior caso supondo o pino preso em VDD (sem contar o diodo interno)
    i_in = (VX_MAX - V3A) / (10e3 * (1 - TOL_R))
    confere("corrente na entrada do MCP6002", i_in <= 2e-3,
            f"<= {i_in * 1e6:.0f} µA (limite ±2 mA, DS20001733L p.3)")
    # Relé reed: contato 200 VCC, 0,5 A, 10 W; isolação contato–bobina 1500 VCC
    # (Metaltex_SH_rele_reed.pdf, "Características gerais")
    confere("contato do K1", VX_MAX - VX_MIN <= 200,
            f"tensão no contato aberto <= {VX_MAX - VX_MIN:.2f} V (limite 200 VCC); sem relação com o 3V3A")
    i_x = (1.65 + 10 - V3A - VF_BAT85_7M6) / (1e3 * (1 - TOL_R) + R_G)
    confere("corrente no contato fechado", i_x <= 0.5,
            f"no máximo a corrente de grampeamento, {i_x * 1e3:.1f} mA (limite 0,5 A)")


def item4():
    print("\nItem 4 – RC do ADC (R4–R6 = 4,7 kΩ ±1 %; C1–C3 = 4,7 nF C0G ±5 %)")
    # KEMET C320C472J5G5TA: J = ±5 % (KEMET_GoldMax300_C0G_KEM_C1049.pdf p.1)
    r_n, c_n = 4.7e3, 4.7e-9
    fc_n = 1 / (2 * math.pi * r_n * c_n)
    fc_min = 1 / (2 * math.pi * r_n * (1 + TOL_R) * c_n * 1.05)
    fc_max = 1 / (2 * math.pi * r_n * (1 - TOL_R) * c_n * 0.95)
    print(f"  f_c nominal = 1/(2π·4,7 kΩ·4,7 nF) = {fc_n:.0f} Hz; faixa {fc_min:.0f} a {fc_max:.0f} Hz")
    for f in (600.0,):
        at = 1 - 1 / math.sqrt(1 + (f / fc_min) ** 2)
        fase = math.degrees(math.atan(f / fc_min))
        confere(f"atenuação em {f:.0f} Hz (pior caso f_c mín.)", at < 0.01,
                f"{at * 100:.3f} % e {fase:.2f}° de fase")
    print("  C0G: sem envelhecimento (0 %) e DF <= 0,1 % (KEMET C1049 p.4): o f_c não deriva com o tempo.")

    print("\nItem 4 – acoplamento CA da entrada do gerador (RI-03: f_c <= 1,6 Hz)")
    # PREMISSA: C8 22 µF bipolar genérico com -20 % (levantamento K2); relé fechado: R_on <= 0,15 Ω
    c8 = 22e-6 * 0.8
    r_min = R_G + 1e3 * (1 - TOL_R) + 10e3 * (1 - TOL_R) + 0.0
    fc = 1 / (2 * math.pi * r_min * c8)
    confere("f_c com o relé fechado (pior caso)", fc <= 1.6, f"1/(2π·{r_min:.0f} Ω·17,6 µF) = {fc:.3f} Hz")


def item5():
    print("\nItem 5 – buffer Vmid: MCP6002-A, R9 = 100 Ω, C4 = 10 µF X7R (TDK FG16, MLCC radial)")
    r_iso, c_l = 100.0, 10e-6
    fz = 1 / (2 * math.pi * r_iso * c_l)
    gbw = 1e6   # GBWP 1 MHz típ., PM 90° típ. em G = +1 (DS20001733L p.4)
    # Com R_ISO, a malha vê um polo f_p = 1/(2π(R_O+R_ISO)C_L) e um zero f_z = 1/(2π R_ISO C_L).
    # Na cruzamento (~GBW) a perda de fase é atan(GBW/f_p) - atan(GBW/f_z) < atan(GBW/f_p) e
    # tende a (f_z - f_p)/GBW rad, limitada por f_z/GBW independentemente de R_O (não especificado).
    perda = math.degrees(fz / gbw)
    print(f"  f_z = 1/(2π·100 Ω·10 µF) = {fz:.0f} Hz << GBW = 1 MHz")
    confere("perda de fase na cruzamento", perda < 1,
            f"< {perda:.3f}° (para qualquer R_O); margem ≈ 90° típ. (DS20001733L p.4)")
    print("  A ESR do C4 soma-se a R_ISO e só baixa f_z: a conclusão vale para qualquer ESR >= 0.")
    print("  O C4 continua MLCC (X7R), como o 0805: a ESR é da mesma ordem (mΩ) e não muda o resultado.")
    print("  A Fig. 4-4 (DS20001733L p.14) só vai até C_L = 10 nF; o datasheet pede conferir na bancada")
    print("  (degrau no Vmid) ou no modelo SPICE: fica como verificação de bancada.")


def item6():
    print("\nItem 6 – degrau de +100 % ± 10 % (RF-15) com o relé reed")
    # contato <= 0,15 Ω (Metaltex SH, "Resistência de contato inicial máx.")
    r_on = 0.15
    razoes = []
    for rin, rs, rb in itertools.product(cantos(1e3, TOL_R), cantos(11e3, TOL_R), cantos(10e3, TOL_R)):
        for ron in (0.0, r_on):
            ab = R_G + rin + rs + rb
            fe = R_G + rin + rb + (par(ron, rs) if ron else 0.0)
            razoes.append(ab / fe)
    lo, hi = min(razoes), max(razoes)
    confere("razão de ganhos (cantos de ±1 % e R_on)", 1.9 <= lo and hi <= 2.1,
            f"{lo:.4f} a {hi:.4f} (+{(lo - 1) * 100:.1f} % a +{(hi - 1) * 100:.1f} %)")
    print("  Sem salto CC: os dois lados do contato ficam em Vmid e a bobina é isolada (1500 VCC).")
    print("  Tempo: fecha em <= 1 ms e abre em <= 0,5 ms após a bobina (Metaltex SH); repique não especificado.")


def acionamento():
    print("\nAcionamento do K1 (Q1 2N3904, R21 1K2, D14 1N4148, bobina no +5V)")
    # PREMISSA: VBUS de 4,75 a 5,25 V (norma USB; PA-01 mediu ≈ 5,1 V)
    vb_min, vb_max = 4.75, 5.25
    vce_sat, vbe_sat = 0.2, 0.85   # IC = 10 mA, IB = 1 mA (2N3903_2N3904_onsemi.pdf p.2)
    r_bob = cantos(500.0, 0.10)    # 500 Ω ±10 % (Metaltex SH)
    confere("bobina opera", vb_min - vce_sat >= 3.8, f"V_bobina >= {vb_min - vce_sat:.2f} V (opera com <= 3,8 V)")
    confere("bobina abaixo do máximo contínuo", vb_max <= 6.0, f"<= {vb_max:.2f} V (máx. 6,0 V)")
    i_bob = vb_max / r_bob[0]
    confere("corrente de coletor", i_bob <= 0.2, f"<= {i_bob * 1e3:.1f} mA (I_C máx. 200 mA, 2N3904 p.1)")
    voh = 0.8 * V3A                # V_OH >= 0,8·VDD (esp32-c6_datasheet_en_v1.5.pdf Tab. 5-4, p.65)
    ib = (voh - vbe_sat) / 1.2e3
    confere("saturação do Q1", ib >= i_bob / 10,
            f"I_B >= ({voh:.2f} - {vbe_sat}) V / 1,2 kΩ = {ib * 1e3:.2f} mA >= I_C/10 = {i_bob / 10 * 1e3:.2f} mA")
    confere("corrente no GPIO", V3A / 1.2e3 <= 0.04,
            f"<= {V3A / 1.2e3 * 1e3:.1f} mA (I_OH típ. 40 mA a V_OH >= 2,64 V, Tab. 5-4)")
    # 1N4148: I_F(AV) 150 mA, V_R 75 V (1N4148_Vishay_81857.pdf p.1)
    confere("diodo de roda-livre", i_bob <= 0.150 and vb_max <= 75,
            f"recebe {i_bob * 1e3:.1f} mA na abertura (150 mA) e {vb_max} V reversos (75 V)")
    # DEGRAU no GPIO3 (pino 4 da WeAct; decisão do usuário em 26/11/2026)
    print("  Reset: o GPIO3 só tem IE, sem pull (esp32-c6_datasheet_en_v1.5.pdf Tab. 2-2, p.17): o R14")
    print("  de 4,7 kΩ segura a base em 0 V e o Q1 fica cortado (relé aberto).")
    print(f"\nItem 7 – parcela nova no 5 V: bobina <= {i_bob * 1e3:.1f} mA; no 3V3: base <= {V3A / 1.2e3 * 1e3:.1f} mA.")


if __name__ == "__main__":
    item3()
    item4()
    item5()
    item6()
    acionamento()
    print("\nRESULTADO:", "todas as verificações OK" if not FALHAS else f"FALHAS: {FALHAS}")
    raise SystemExit(1 if FALHAS else 0)
