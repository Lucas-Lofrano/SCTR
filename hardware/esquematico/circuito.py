#!/usr/bin/env python3
"""Fonte única do esquemático do Módulo 1 (netlist de referência).

Daqui saem as instruções de desenho por subcircuito (gera_instrucoes.py) e a netlist usada para
conferir o desenho do usuário (compara_netlist.py). Valores e topologia: hardware/etapa1_levantamento.md
(rev. 2, Seção 4); cálculos completos na etapa 4.

Convenção das redes:
  - nomes com "+" ou "GND": símbolos de alimentação do KiCad (power:GND, power:+5V, power:+3V3,
    power:+3.3VA);
  - nomes em LABELS: label de rede (tecla L) com o nome exato; ligam subcircuitos na folha;
  - demais nomes: fio local (o nome serve só para estas instruções; label opcional).
"""

DS = "${KIPRJMOD}/../../datasheets/"

# Redes que devem receber label (ligam subcircuitos ou precisam de nome no layout)
LABELS = {
    "VMID", "BUS_TESTE", "ADC_A", "ADC_B", "ADC_C", "ADC_VMID", "DEGRAU", "BOTAO",
    "T_EVENTO", "T_PERIODICO", "UART_TX", "UART_RX", "VIN_P", "5V_EXT",
}
ALIMENTACAO = {"GND", "+5V", "+3V3", "+3.3VA"}

FP_R = "Resistor_SMD:R_0805_2012Metric"
FP_C = "Capacitor_SMD:C_0805_2012Metric"
FP_BAT85 = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
FP_1N5819 = "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal"
FP_PIN1 = "Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical"
FP_LOOP = "TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm"

SUBCIRCUITOS = [
    ("01_alimentacao", "Alimentação"),
    ("02_vmid_3v3a", "Vmid e 3V3A"),
    ("03_canais", "Canais de medição A, B e C"),
    ("04_gerador_degrau", "Entrada do gerador e degrau"),
    ("05_controlador_conectores", "Controlador e conectores"),
]


def c(ref, simbolo, valor, footprint, ligacoes, sub, datasheet="", nota="", dnp=False):
    return dict(ref=ref, simbolo=simbolo, valor=valor, footprint=footprint, ligacoes=ligacoes,
                sub=sub, datasheet=datasheet, nota=nota, dnp=dnp)


COMPONENTES = [
    # ------------------------------------------------------------------ 01 Alimentação
    c("J4", "Connector:Screw_Terminal_01x02", "VIN 9-18V",
      "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MPT-0,5-2-2.54_1x02_P2.54mm_Horizontal",
      {"1": "VIN_EXT", "2": "GND"}, "01_alimentacao",
      nota="Borne 2 vias, passo 2,54 mm (Phoenix MPT 0,5 ou equivalente; escolha do usuário). Pino 1 = +."),
    c("F1", "Device:Polyfuse", "MF-R050", "sctr:Fuse_Bourns_MF-R050",
      {"1": "VIN_EXT", "2": "VIN_F"}, "01_alimentacao", DS + "MF-R_Bourns.pdf",
      "0,5 A hold / 1,0 A trip / 60 V."),
    c("D9", "Diode:1N5819", "1N5819", FP_1N5819, {"1": "VIN_P", "2": "VIN_F"},
      "01_alimentacao", DS + "1N5817-1N5819_Vishay_88525.pdf", "Proteção de polaridade (K = VIN_P)."),
    c("D11", "Device:D_Zener", "P6KE22A", "Diode_THT:D_DO-15_P12.70mm_Horizontal",
      {"1": "VIN_P", "2": "GND"}, "01_alimentacao", DS + "P6KE6.8A-P6KE540A_Vishay_88369.pdf",
      "TVS unidirecional (símbolo de Zener; K = VIN_P, A = GND)."),
    c("C12", "Device:C_Polarized", "100u/25V", "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm",
      {"1": "VIN_P", "2": "GND"}, "01_alimentacao",
      nota="Eletrolítico; conferir diâmetro/passo da peça comprada."),
    c("M1", "sctr:Mini560_5V", "Mini560_5V", "", {"1": "VIN_P", "2": "GND", "3": "5V_EXT", "4": "GND"},
      "01_alimentacao", DS + "Mini560/Mini560_5V_GogoTronics_testes.pdf",
      "Footprint pendente (depende do módulo comprado); deixar o campo vazio."),
    c("D10", "Diode:1N5819", "1N5819", FP_1N5819, {"1": "5V_EXT_D", "2": "5V_EXT"},
      "01_alimentacao", DS + "1N5817-1N5819_Vishay_88525.pdf", "\"OU\" com a USB (K = 5V_EXT_D)."),
    c("JP4", "Connector_Generic:Conn_01x02", "EXT", "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical",
      {"1": "5V_EXT_D", "2": "+5V"}, "01_alimentacao",
      nota="Jumper EXT: aberto com a USB num PC até o teste reverso do U4 (PA-01)."),
    c("#FLG01", "power:PWR_FLAG", "PWR_FLAG", "", {"1": "VIN_P"}, "01_alimentacao",
      nota="Indica ao ERC que VIN_P tem fonte (entrada externa)."),
    c("#FLG02", "power:PWR_FLAG", "PWR_FLAG", "", {"1": "GND"}, "01_alimentacao",
      nota="Indica ao ERC que GND tem fonte."),

    # ------------------------------------------------------------------ 02 Vmid e 3V3A
    c("FB1", "Device:FerriteBead_Small", "BLM21PG221SN1D", "Inductor_SMD:L_0805_2012Metric",
      {"1": "+3V3", "2": "+3.3VA"}, "02_vmid_3v3a", DS + "BLM21P_Murata_copia2011.pdf"),
    c("C10", "Device:C", "10u", FP_C, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a"),
    c("C11", "Device:C", "100n", FP_C, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a"),
    c("#FLG03", "power:PWR_FLAG", "PWR_FLAG", "", {"1": "+3.3VA"}, "02_vmid_3v3a",
      nota="O 3V3A vem do 3V3 pela ferrite (passiva)."),
    c("R7", "Device:R", "10k 1%", FP_R, {"1": "+3.3VA", "2": "VMID_DIV"}, "02_vmid_3v3a"),
    c("R8", "Device:R", "10k 1%", FP_R, {"1": "VMID_DIV", "2": "GND"}, "02_vmid_3v3a"),
    c("C5", "Device:C", "100n", FP_C, {"1": "VMID_DIV", "2": "GND"}, "02_vmid_3v3a"),
    c("U1", "Amplifier_Operational:MCP6002-xSN", "MCP6002-I/SN", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
      {"1": "VMID_BUF", "2": "VMID_BUF", "3": "VMID_DIV", "4": "GND", "8": "+3.3VA",
       "5": "GEN_BUF_IN", "6": "BUS_TESTE", "7": "BUS_TESTE"}, "02_vmid_3v3a",
      DS + "MCP6001-2-4_Microchip_DS20001733L.pdf",
      "Unidade A (pinos 1-3) e unidade C (alimentação 4/8) nesta parte; unidade B (5-7) no subcircuito 04."),
    c("C6", "Device:C", "100n", FP_C, {"1": "+3.3VA", "2": "GND"}, "02_vmid_3v3a",
      nota="Desacoplamento do U1, junto do pino 8."),
    c("R9", "Device:R", "100", FP_R, {"1": "VMID_BUF", "2": "VMID"}, "02_vmid_3v3a",
      nota="Isolação da carga capacitiva do buffer."),
    c("C4", "Device:C", "10u", FP_C, {"1": "VMID", "2": "GND"}, "02_vmid_3v3a"),
    c("R10", "Device:R", "0", FP_R, {"1": "VMID", "2": "VMID_S"}, "02_vmid_3v3a",
      nota="Opção de medir Vmid no GPIO3 (retirar para desligar)."),
    c("R11", "Device:R", "4k7", FP_R, {"1": "VMID_S", "2": "ADC_VMID"}, "02_vmid_3v3a"),
    c("C7", "Device:C", "4n7 C0G", FP_C, {"1": "ADC_VMID", "2": "GND"}, "02_vmid_3v3a"),
    c("TP4", "Connector:TestPoint", "VMID", FP_PIN1, {"1": "VMID"}, "02_vmid_3v3a"),
    c("TP5", "Connector:TestPoint", "3V3A", FP_PIN1, {"1": "+3.3VA"}, "02_vmid_3v3a"),
]

# ------------------------------------------------------------------ 03 Canais (A, B, C)
_CANAL = [  # (fase, jack, R0 anel, burden, jumper, série, cap, D sup., D inf., TP)
    ("A", "J1", "R18", "R1", "JP1", "R4", "C1", "D1", "D2", "TP6"),
    ("B", "J2", "R19", "R2", "JP2", "R5", "C2", "D3", "D4", "TP7"),
    ("C", "J3", "R20", "R3", "JP3", "R6", "C3", "D5", "D6", "TP8"),
]
for f, j, r0, rb, jp, rs, cc, dh, dl, tp in _CANAL:
    sct, sel, adc, ring = f"SCT_{f}", f"SEL_{f}", f"ADC_{f}", f"RING_{f}"
    COMPONENTES += [
        c(j, "Connector_Audio:AudioJack3", f"SCT {f}", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
          {"T": sct, "R": ring, "S": "VMID"}, "03_canais", DS + "SJ1-352XN_SameSky.pdf",
          "Ponta = secundário; corpo = VMID (o SCT é isolado)."),
        c(r0, "Device:R", "0 DNP", FP_R, {"1": ring, "2": sct}, "03_canais",
          nota="NÃO montar (DNP). Só se a medição do plugue do SCT mostrar o secundário no anel.",
          dnp=True),
        c(rb, "Device:R", "150 1%", FP_R, {"1": sct, "2": "VMID"}, "03_canais",
          nota="Burden: sempre ligado ao jack (RS-02)."),
        c(jp, "Connector_Generic:Conn_01x03", f"SCT/GER {f}",
          "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
          {"1": sct, "2": sel, "3": "BUS_TESTE"}, "03_canais",
          nota="Shunt em 1-2 = sensor; 2-3 = barramento de teste (RI-02)."),
        c(rs, "Device:R", "4k7", FP_R, {"1": sel, "2": adc}, "03_canais"),
        c(cc, "Device:C", "4n7 C0G", FP_C, {"1": adc, "2": "GND"}, "03_canais"),
        c(dh, "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": adc}, "03_canais",
          DS + "BAT85S_Vishay_85513.pdf", "Grampo para 3V3A (K = 3V3A)."),
        c(dl, "Diode:BAT85", "BAT85S", FP_BAT85, {"1": adc, "2": "GND"}, "03_canais",
          DS + "BAT85S_Vishay_85513.pdf", "Grampo para GND (A = GND)."),
        c(tp, "Connector:TestPoint", adc, FP_PIN1, {"1": adc}, "03_canais"),
    ]

COMPONENTES += [
    # ------------------------------------------------------------------ 04 Gerador e degrau
    c("TP1", "Connector:TestPoint", "GEN", FP_LOOP, {"1": "GEN_IN"}, "04_gerador_degrau",
      nota="Laço de fio para a garra do gerador."),
    c("TP2", "Connector:TestPoint", "GND", FP_LOOP, {"1": "GND"}, "04_gerador_degrau",
      nota="Laço de fio para a garra de terra (gerador e osciloscópio)."),
    c("R15", "Device:R", "1k", FP_R, {"1": "GEN_IN", "2": "GEN_R"}, "04_gerador_degrau",
      nota="R_in: limita a corrente de grampeamento a ±10 V."),
    c("C8", "Device:C", "22u/50V NP", "Capacitor_THT:C_Radial_D6.3mm_H11.0mm_P2.50mm",
      {"1": "GEN_R", "2": "GEN_X"}, "04_gerador_degrau",
      nota="Eletrolítico bipolar (não polarizado)."),
    c("D12", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": "GEN_X"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("D13", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "GEN_X", "2": "GND"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("R12", "Device:R", "10k", FP_R, {"1": "GEN_X", "2": "GEN_M"}, "04_gerador_degrau",
      nota="R_s parte 1 (R_s = R12 + R16 = 11 kΩ)."),
    c("R16", "Device:R", "1k", FP_R, {"1": "GEN_M", "2": "GEN_B"}, "04_gerador_degrau",
      nota="R_s parte 2."),
    c("U2", "74xGxx:74LVC1G66", "SN74LVC1G66DBVR", "Package_TO_SOT_SMD:SOT-23-5",
      {"1": "GEN_X", "2": "GEN_B", "3": "GND", "4": "DEGRAU", "5": "+3.3VA"}, "04_gerador_degrau",
      DS + "SN74LVC1G66_TI_SCES323R.pdf", "Chave do degrau em paralelo com R_s (1 = A, 2 = B, 4 = C)."),
    c("C9", "Device:C", "100n", FP_C, {"1": "+3.3VA", "2": "GND"}, "04_gerador_degrau",
      nota="Desacoplamento do U2, junto do pino 5."),
    c("R13", "Device:R", "10k", FP_R, {"1": "GEN_B", "2": "VMID"}, "04_gerador_degrau", nota="R_b."),
    c("D7", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "+3.3VA", "2": "GEN_B"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("D8", "Diode:BAT85", "BAT85S", FP_BAT85, {"1": "GEN_B", "2": "GND"}, "04_gerador_degrau",
      DS + "BAT85S_Vishay_85513.pdf"),
    c("R17", "Device:R", "10k", FP_R, {"1": "GEN_B", "2": "GEN_BUF_IN"}, "04_gerador_degrau",
      nota="R_p: limita a corrente na entrada do MCP6002."),
    c("R14", "Device:R", "4k7", FP_R, {"1": "DEGRAU", "2": "GND"}, "04_gerador_degrau",
      nota="Pull-down: chave aberta no reset (K10)."),
    c("SW1", "Switch:SW_Push", "DEGRAU", "Button_Switch_THT:SW_PUSH_6mm",
      {"1": "BOTAO", "2": "GND"}, "04_gerador_degrau", DS + "B3F_Omron.pdf",
      "Pull-up interno do GPIO7 no firmware."),
    c("TP3", "Connector:TestPoint", "BUS_TESTE", FP_PIN1, {"1": "BUS_TESTE"}, "04_gerador_degrau",
      nota="Canal 1 do osciloscópio em VT-05."),

    # ------------------------------------------------------------------ 05 Controlador e conectores
    c("U3", "sctr:WeAct_ESP32-C6-Mini", "WeAct_ESP32-C6-Mini", "sctr:WeAct_ESP32-C6-Mini",
      {"1": "ADC_A", "2": "ADC_B", "3": "ADC_C", "4": "ADC_VMID", "8": "BOTAO",
       "12": "+3V3", "13": "+3V3", "14": "GND", "15": "GND",
       "16": "DEGRAU", "17": "T_PERIODICO", "18": "T_EVENTO",
       "22": "UART_RX", "23": "UART_TX", "28": "+5V", "29": "GND", "30": "GND"},
      "05_controlador_conectores",
      "${KIPRJMOD}/../../docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf",
      "Montada sobre 2 barras fêmea 1x15. Pinos sem uso recebem marcador de não conexão (X)."),
    c("J7", "Connector_Generic:Conn_01x04", "TESTE TEMPO",
      "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical",
      {"1": "T_EVENTO", "2": "T_PERIODICO", "3": "DEGRAU", "4": "GND"}, "05_controlador_conectores",
      nota="RI-04: GPIO21, GPIO22, GPIO23, GND."),
    c("J8", "Connector_Generic:Conn_01x03", "UART (opc.)",
      "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
      {"1": "GND", "2": "UART_TX", "3": "UART_RX"}, "05_controlador_conectores",
      nota="Opcional (K6); o log padrão sai pela USB. TX = saída do ESP32."),
    c("TP9", "Connector:TestPoint", "GND", FP_PIN1, {"1": "GND"}, "05_controlador_conectores",
      nota="Perto dos pontos analógicos (BUS_TESTE/ADC)."),
    c("TP10", "Connector:TestPoint", "GND", FP_PIN1, {"1": "GND"}, "05_controlador_conectores",
      nota="Perto de VMID/3V3A."),
]

# Pinos da WeAct sem uso (marcador de não conexão)
NAO_CONECTADOS = {"U3": ["5", "6", "7", "9", "10", "11", "19", "20", "21", "24", "25", "26", "27"]}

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
