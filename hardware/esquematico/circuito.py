#!/usr/bin/env python3
"""Fonte única do esquemático do Módulo 1 (netlist de referência).

Daqui saem as instruções de desenho por subcircuito (gera_instrucoes.py) e a netlist usada para
conferir o desenho do usuário (compara_netlist.py). Valores e topologia: hardware/etapa1_levantamento.md
(rev. 2, Seção 4); cálculos completos na etapa 4.

Convenção das redes:
  - nomes com "+" ou "GND": símbolos de alimentação do KiCad (power:GND, power:+3V3, power:+3.3VA);
  - nomes em LABELS: label de rede (tecla L) com o nome exato; ligam subcircuitos na folha;
  - demais nomes: fio local (o nome serve só para estas instruções; label opcional).
"""

DS = "${KIPRJMOD}/../../datasheets/"

# Redes que devem receber label (ligam subcircuitos ou precisam de nome no layout)
LABELS = {
    "VMID", "BUS_TESTE", "ADC_A", "ADC_B", "ADC_C", "DEGRAU", "BOTAO",
}
ALIMENTACAO = {"GND", "+3V3", "+3.3VA", "+5V"}

# Placa só com THT (26/11/2026): footprints "_CNC" de hardware/lib/sctr.pretty, gerados por
# hardware/lib/gera_footprints_tht.py (anel de 0,6 mm; passo dos axiais 10,16 mm, ferrite 20,32 mm).
FP_R = "sctr:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal_CNC"   # Yageo MFR-25, 1 %, 1/4 W
FP_C_100N = "sctr:C_Rect_L4.0mm_W2.5mm_P2.50mm_CNC"                  # TDK FG18X7R1H104KNT06
FP_C_10U = "sctr:C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC"           # TDK FG16X7R1E106KRT06
FP_C_C0G = "sctr:C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC"       # KEMET C320C472J5G5TA
FP_BAT85 = "sctr:D_DO-35_SOD27_P7.62mm_Horizontal_CNC"
FP_PIN1 = "sctr:PinHeader_1x01_P2.54mm_Vertical_CNC"
FP_LOOP = "TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm"
DS_R = DS + "Yageo_MFR.pdf"
DS_C_TDK = "https://product.tdk.com/en/search/capacitor/ceramic/lead-mlcc/catalog"
DS_C0G = DS + "KEMET_GoldMax300_C0G_KEM_C1049.pdf"

SUBCIRCUITOS = [
    ("02_vmid_3v3a", "Vmid e 3V3A"),
    ("03_canais", "Canais de medição A, B e C"),
    ("04_gerador_degrau", "Entrada do gerador e degrau"),
    ("05_controlador_conectores", "Controlador"),
]


def c(ref, simbolo, valor, footprint, ligacoes, sub, datasheet="", nota="", dnp=False):
    return dict(ref=ref, simbolo=simbolo, valor=valor, footprint=footprint, ligacoes=ligacoes,
                sub=sub, datasheet=datasheet, nota=nota, dnp=dnp)


COMPONENTES = [
    # ------------------------------------------------------------------ 02 Vmid e 3V3A
    c("FB1", "Device:FerriteBead_Small", "2743009112",
      "sctr:Ferrite_Axial_FairRite_2743009112_P20.32mm_CNC",
      {"1": "+3V3", "2": "+3.3VA"}, "02_vmid_3v3a", DS + "Fair-Rite_2743009112.pdf",
      "Fair-Rite 2743009112 (>= 176 ohm a 100 MHz), no lugar da BLM21PG221SN1D."),
    c("C10", "Device:C", "10uF", FP_C_10U, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a", DS_C_TDK,
      "TDK FG16X7R1E106KRT06 (X7R, 25 V, 10 %)."),
    c("C11", "Device:C", "100nF", FP_C_100N, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a", DS_C_TDK,
      "TDK FG18X7R1H104KNT06 (X7R, 50 V, 10 %)."),
    c("#FLG02", "power:PWR_FLAG", "PWR_FLAG", "", {"1": "GND"}, "02_vmid_3v3a",
      nota="Indica ao ERC que GND tem fonte (a placa é alimentada só pela USB da WeAct)."),
    c("#FLG03", "power:PWR_FLAG", "PWR_FLAG", "", {"1": "+3.3VA"}, "02_vmid_3v3a",
      nota="O 3V3A vem do 3V3 pela ferrite (passiva)."),
    c("R7", "Device:R", "10K", FP_R, {"1": "+3.3VA", "2": "VMID_DIV"}, "02_vmid_3v3a", DS_R,
      "MFR-25FBF52-10K, 1 % (divisor do Vmid)."),
    c("R8", "Device:R", "10K", FP_R, {"1": "VMID_DIV", "2": "GND"}, "02_vmid_3v3a", DS_R,
      "MFR-25FBF52-10K, 1 % (divisor do Vmid)."),
    c("C5", "Device:C", "100nF", FP_C_100N, {"1": "VMID_DIV", "2": "GND"}, "02_vmid_3v3a", DS_C_TDK,
      "TDK FG18X7R1H104KNT06."),
    c("U1", "Amplifier_Operational:MCP6002-xP", "MCP6002-I/P", "sctr:DIP-8_W7.62mm_CNC",
      {"1": "VMID_BUF", "2": "VMID_BUF", "3": "VMID_DIV", "4": "GND", "8": "+3.3VA",
       "5": "GEN_BUF_IN", "6": "BUS_TESTE", "7": "BUS_TESTE"}, "02_vmid_3v3a",
      DS + "MCP6001-2-4_Microchip_DS20001733L.pdf",
      "Unidade A (pinos 1-3) e unidade C (alimentação 4/8) nesta parte; unidade B (5-7) no subcircuito 04."),
    c("C6", "Device:C", "100nF", FP_C_100N, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a", DS_C_TDK,
      "TDK FG18X7R1H104KNT06. Desacoplamento do U1, junto do pino 8."),
    c("R9", "Device:R", "100R", FP_R, {"1": "VMID_BUF", "2": "VMID"}, "02_vmid_3v3a", DS_R,
      "MFR-25FBF52-100R. Isolação da carga capacitiva do buffer."),
    c("C4", "Device:C", "10uF", FP_C_10U, {"1": "VMID", "2": "GND"}, "02_vmid_3v3a", DS_C_TDK,
      "TDK FG16X7R1E106KRT06 (X7R, 25 V, 10 %)."),
    # R10/R11/C7 (Vmid no GPIO3) retirados em 01/11/2026: offset pela média de longo prazo (RF-02).
]

# ------------------------------------------------------------------ 03 Canais (A, B, C)
_CANAL = [  # (fase, jack, burden, jumper, série, cap, D sup., D inf.)
    ("A", "J1", "R1", "JP1", "R4", "C1", "D1", "D2"),
    ("B", "J2", "R2", "JP2", "R5", "C2", "D3", "D4"),
    ("C", "J3", "R3", "JP3", "R6", "C3", "D5", "D6"),
]
# Valores dos jacks e jumpers como estão na folha do usuário ("SCT A" e "SCT/GER A" nas três fases).
# R18–R20 (0 Ω DNP do anel) retirados em 01/11/2026: a folha da família SCT-013 indica o anel vazio.
for f, j, rb, jp, rs, cc, dh, dl in _CANAL:
    sct, sel, adc = f"SCT_{f}", f"SEL_{f}", f"ADC_{f}"
    COMPONENTES += [
        c(j, "Connector_Audio:AudioJack3", "SCT A", "sctr:Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC",
          {"T": sct, "S": "VMID"}, "03_canais", DS + "SJ1-352XN_SameSky.pdf",
          "Ponta = secundário; corpo = VMID (o SCT é isolado); anel sem ligação (X)."),
        c(rb, "Device:R", "150R", FP_R, {"1": sct, "2": "VMID"}, "03_canais", DS_R,
          "MFR-25FBF52-150R. Burden 1 %: sempre ligado ao jack (RS-02)."),
        c(jp, "Connector_Generic:Conn_01x03", "SCT/GER A",
          "sctr:PinHeader_1x03_P2.54mm_Vertical_CNC",
          {"1": sct, "2": sel, "3": "BUS_TESTE"}, "03_canais",
          nota="Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02)."),
        c(rs, "Device:R", "4K7", FP_R, {"1": adc, "2": sel}, "03_canais", DS_R,
          "MFR-25FBF52-4K7, 1 %."),
        c(cc, "Device:C", "4.7nF", FP_C_C0G, {"1": adc, "2": "GND"}, "03_canais", DS_C0G,
          "KEMET C320C472J5G5TA: C0G/NP0, 5 %, 50 V."),
        c(dh, "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": adc}, "03_canais",
          DS + "BAT85S_Vishay_85513.pdf", "Grampo para 3V3A (K = 3V3A)."),
        c(dl, "Diode:BAT85", "BAT85S", FP_BAT85, {"1": adc, "2": "GND"}, "03_canais",
          DS + "BAT85S_Vishay_85513.pdf", "Grampo para GND (A = GND)."),
    ]

COMPONENTES += [
    # ------------------------------------------------------------------ 04 Gerador e degrau
    c("TP1", "Connector:TestPoint", "GEN", FP_LOOP, {"1": "GEN_IN"}, "04_gerador_degrau",
      nota="Laço de fio para a garra do gerador."),
    c("R15", "Device:R", "1K", FP_R, {"1": "GEN_IN", "2": "GEN_R"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-1K. R_in: limita a corrente de grampeamento a ±10 V."),
    c("C8", "Device:C", "22u/50V NP", "sctr:C_Radial_D6.3mm_H11.0mm_P2.50mm_CNC",
      {"1": "GEN_R", "2": "GEN_X"}, "04_gerador_degrau",
      nota="Eletrolítico bipolar (não polarizado)."),
    c("D12", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": "GEN_X"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("D13", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "GEN_X", "2": "GND"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("R12", "Device:R", "10K", FP_R, {"1": "GEN_X", "2": "GEN_M"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-10K. R_s parte 1 (R_s = R12 + R16 = 11 kΩ)."),
    c("R16", "Device:R", "1K", FP_R, {"1": "GEN_M", "2": "GEN_B"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-1K. R_s parte 2."),
    # U2 (SN74LVC1G66, SOT-23-5) e C9 retirados em 26/11/2026 (placa só com THT): chave do degrau
    # passa a ser o relé reed K1, acionado pelo Q1 a partir do +5 V da USB.
    c("K1", "Relay:SILxx-1Axx-71x", "SH1NAC-5V", "sctr:Relay_SPST_Metaltex_SH_SIL_CNC",
      {"7": "GEN_X", "1": "GEN_B", "3": "+5V", "5": "BOBINA"}, "04_gerador_degrau",
      DS + "Metaltex_SH_rele_reed.pdf",
      "Relé reed Metaltex SH1NAC-5V. Contato NA (1-7) em paralelo com R_s; bobina (3-5) de 500 ohm."),
    c("D14", "Diode:1N4148", "1N4148", FP_BAT85, {"1": "+5V", "2": "BOBINA"}, "04_gerador_degrau",
      DS + "1N4148_Vishay_81857.pdf", "Roda-livre da bobina do K1 (K = +5V)."),
    c("Q1", "Transistor_BJT:2N3904", "2N3904", "sctr:TO-92_Inline_Wide_CNC",
      {"1": "GND", "2": "Q1_B", "3": "BOBINA"}, "04_gerador_degrau", DS + "2N3903_2N3904_onsemi.pdf",
      "Aciona a bobina do K1 (1 = E, 2 = B, 3 = C)."),
    c("R21", "Device:R", "1K2", FP_R, {"1": "DEGRAU", "2": "Q1_B"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-1K2. Base do Q1: I_B >= (2,64 - 0,85)/1,2k = 1,49 mA (I_C <= 11,7 mA)."),
    c("R13", "Device:R", "10K", FP_R, {"1": "GEN_B", "2": "VMID"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-10K. R_b."),
    c("D7", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": "GEN_B"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("D8", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "GEN_B", "2": "GND"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("R17", "Device:R", "10K", FP_R, {"1": "GEN_B", "2": "GEN_BUF_IN"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-10K. R_p: limita a corrente na entrada do MCP6002."),
    c("R14", "Device:R", "4K7", FP_R, {"1": "DEGRAU", "2": "GND"}, "04_gerador_degrau", DS_R,
      "MFR-25FBF52-4K7. Pull-down: relé aberto no reset (GPIO3 sem pull no reset)."),
    c("SW1", "Switch:SW_Push", "PB", "sctr:SW_PUSH_6mm_CNC",
      {"1": "BOTAO", "2": "GND"}, "04_gerador_degrau", DS + "B3F_Omron.pdf",
      "Pull-up interno do GPIO7 no firmware."),
    c("TP3", "Connector:TestPoint", "BUS_TESTE", FP_PIN1, {"1": "BUS_TESTE"}, "04_gerador_degrau",
      nota="Canal 1 do osciloscópio em VT-05."),

    # ------------------------------------------------------------------ 05 Controlador e conectores
    c("U3", "sctr:WeAct_ESP32-C6-Mini", "WeAct_ESP32-C6-Mini", "sctr:WeAct_ESP32-C6-Mini",
      {"1": "ADC_A", "2": "ADC_B", "3": "ADC_C", "8": "BOTAO",
       "12": "+3V3", "13": "+3V3", "14": "GND", "15": "GND",
       "4": "DEGRAU", "28": "+5V", "29": "GND", "30": "GND"},
      "05_controlador_conectores",
      "${KIPRJMOD}/../../docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf",
      "Montada sobre 2 barras fêmea 1x15; alimentada e programada só pela USB-C. Pinos sem uso "
      "recebem marcador de não conexão (X)."),
]

# Furos de fixação M2.5 (26/11/2026, decisão do usuário): um por canto, centro a 4 mm das bordas,
# pad ligado ao GND. Fora da BOM (o símbolo MountingHole_Pad vem com in_bom = no).
for _n in range(1, 5):
    COMPONENTES.append(
        c(f"H{_n}", "Mechanical:MountingHole_Pad", "M2.5", "MountingHole:MountingHole_2.7mm_M2.5_Pad",
          {"1": "GND"}, "05_controlador_conectores",
          nota="Furo de 2,7 mm com pad Ø 5,4 mm em B.Cu; pad em GND."))

# Pinos da WeAct sem uso (marcador de não conexão)
NAO_CONECTADOS = {"U3": ["5", "6", "7", "9", "10", "11", "16", "17", "18", "19", "20", "21", "22", "23",
                         "24", "25", "26", "27"],
                  "J1": ["R"], "J2": ["R"], "J3": ["R"]}

# Nomes dos pinos da WeAct (sctr.kicad_sym), para as instruções
PINOS_WEACT = {
    "1": "IO0", "2": "IO1", "3": "IO2", "4": "IO3", "5": "IO4", "6": "IO5", "7": "IO6", "8": "IO7",
    "9": "IO8", "10": "IO9", "11": "CHIP_PU", "12": "3V3", "13": "3V3", "14": "GND", "15": "GND",
    "16": "IO23", "17": "IO22", "18": "IO21", "19": "IO20", "20": "IO19", "21": "IO18",
    "22": "RX/IO17", "23": "TX/IO16", "24": "IO15", "25": "IO14", "26": "IO13", "27": "IO12",
    "28": "5V", "29": "GND", "30": "GND",
}


def redes():
    """{rede: {(ref, pino), ...}} — sem os PWR_FLAG (o KiCad não os exporta na netlist)."""
    r = {}
    for comp in COMPONENTES:
        if comp["ref"].startswith("#"):
            continue
        for p, n in comp["ligacoes"].items():
            r.setdefault(n, set()).add((comp["ref"], p))
    return r


def confere():
    refs = [c_["ref"] for c_ in COMPONENTES]
    assert len(refs) == len(set(refs)), "referência repetida"
    r = redes()
    sozinhas = {n: m for n, m in r.items() if len(m) < 2}
    assert not sozinhas, f"rede com um só pino: {sozinhas}"
    return r


if __name__ == "__main__":
    r = confere()
    n_pecas = len([c_ for c_ in COMPONENTES if not c_["ref"].startswith("#")])
    print(f"{n_pecas} componentes, {len(r)} redes")
    for n in sorted(r):
        print(f"  {n:12s} {sorted(r[n])}")
