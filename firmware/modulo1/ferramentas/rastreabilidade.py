#!/usr/bin/env python3
"""Gera RASTREABILIDADE.md: requisito do TR-01 -> testes e ensaios -> situação -> o que falta.

Os requisitos vêm de latex/secoes/04_requisitos.tex, e os testes são achados pelos IDs nos comentários e docstrings. A
situação é a tabela SITUACAO abaixo, escrita à mão, porque citar um requisito não é verificá-lo. O script falha se a tabela
não bater com o TR-01, ou se um requisito declarado verificado não tiver nenhum teste.

    python3 firmware/modulo1/ferramentas/rastreabilidade.py
"""
import glob
import os
import re
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
MODULO = os.path.dirname(AQUI)
RAIZ = os.path.dirname(os.path.dirname(MODULO))

VERIFICADO = "Verificado"  # o critério do TR-01 foi cumprido, no firmware
LOGICA = "Lógica ok"       # a lógica passa, mas o critério pede sinal, rede ou instrumento
RESSALVA = "Ressalva"      # há um problema conhecido no critério ou no texto
INSPECAO = "Inspeção"      # o método do TR-01 é inspeção, e cabe ao autor
IMPLEMENTADO = "Só código"  # o código existe, mas nenhum teste nem ensaio o exercita
HARDWARE = "Hardware"      # depende da PCB; não há o que testar no firmware
RETIRADO = "Retirado"      # saiu do TR-01; o ID continua

SITUACAO = {
    "RF-01": (LOGICA, "VT-01: 3 sinais de amplitudes distintas, com permutação"),
    "RF-02": (LOGICA, "VT-02 sem corrente, com o ruído real"),
    "RF-03": (LOGICA, "VT-03: resposta medida"),
    "RF-04": (LOGICA, "VT-02: troca de N em regime, com sinal"),
    "RF-05": (LOGICA, "VT-02: 1, 5 e 10 A, com referência"),
    "RF-06": (LOGICA, "VT-05 e VT-08, com sinal"),
    "RF-07": (LOGICA, "VT-06 com sinal; o texto de (b) já conta do RMS rápido acomodado"),
    "RF-08": (LOGICA, "VT-06: degraus reais de 0,9 L e 1,1 L"),
    "RF-09": (LOGICA, "VT-06 com sinal"),
    "RF-10": (LOGICA, "VT-06 pela ponte"),
    "RF-11": (INSPECAO, "Conferido por teste que os pacotes não têm classificação"),
    "RF-12": (LOGICA, "VT-04 e VT-11 pelo receptor, através da ponte"),
    "RF-13": (LOGICA, "VT-05 com sinal, pela ponte"),
    "RF-14": (LOGICA, "VT-06 com degrau em duas fases"),
    "RF-15": (LOGICA, "VT-05: observar GPIO3 e o botão com instrumento"),
    "RF-16": (IMPLEMENTADO, "VT-11: conferir as cores e os 100 ms olhando a placa"),
    "RE-01": (VERIFICADO, ""),
    "RE-02": (LOGICA, "VT-11: as 5 repetições de cada caso"),
    "RE-03": (VERIFICADO, ""),
    "RE-04": (LOGICA, "VT-11 e VT-12 com a ponte parada. Na WeAct, boot sem leitor na USB: T04 aos 434 ms, como com leitor; ponte_parada: estado mantido nas 6 faltas"),
    "RE-05": (LOGICA, "VT-07 pela ponte: 35,9 a 55,5 ms em 60 rodadas (limite 60 ms; bateria de 03/12/2026 pela ponte, mock). Falta o receptor confirmar o 1º MED_PERIODICA"),
    "RE-06": (LOGICA, "VT-07: conferir pacotes no receptor"),
    "RE-07": (LOGICA, "VT-05 com sinal"),
    "RE-08": (LOGICA, "VT-06 com sinal"),
    "RE-09": (LOGICA, "VT-07 pela ponte, com a cadência medida"),
    "RE-10": (VERIFICADO, ""),
    "RE-11": (VERIFICADO, ""),
    "RE-12": (LOGICA, "NP-01 resolvido (DEC-43, ensaio reparo_nvs); falta RECUPERAR pelo TCP da ponte, com o ACK no cliente (VT-11)"),
    "RE-13": (RESSALVA, "ponte_parada (VT-12): 5 faltas de 30 s em NORMAL, Δsequencia 602 = esperado, estado mantido. Mas o 1º pacote depois da reabertura é velho (21 a 25 do anel do driver), 1 a 7 linhas se perdem na reabertura, e em EVENTO a conta pela hora do PC erra 12 pacotes: o critério de ±1 pacote precisa contar do 1º pacote novo, com os timestamps da MU"),
    "RD-01": (LOGICA, "VT-03(e): medir com instrumento. O TR-01 não define o pino de teste"),
    "RD-02": (LOGICA, "VT-03: 600 Hz e 3500 Hz, medidos"),
    "RD-03": (LOGICA, "VT-05 com sinal, degraus em cerca de 1,015 L, e (a) refeita com os tempos de VT-08"),
    "RD-04": (LOGICA, "VT-05 com o analisador lógico. Pela estatística do firmware (bateria de 03/12/2026 pela ponte, mock): máx 851 us em eventos, 847 us em carga_cfg, 836 us em latencia, 0 falha de fila"),
    "RD-05": (LOGICA, "VT-04 com o analisador lógico. Pela estatística do firmware, 10 min com T_normal = 90 ms e a USB transmitindo: máx 90,057 ms (bateria de 03/12/2026 pela ponte, mock)"),
    "RD-06": (IMPLEMENTADO, "VT-08 pela ponte; o receptor calcula as 4 estatísticas, sem relatório ainda"),
    "RD-07": (LOGICA, "rta (bateria de 03/12/2026 pela ponte, mock): U 6,2 % em NORMAL (50 ms), 15,3 % com T_normal 1 ms, 20,2 % em EVENTO, 26,6 % em EVENTO com CFG a cada 10 ms; R_PROC 0,176 ms, T_TX 0,198 ms, T_CFG 0,78 ms, T_LED 2,19 ms. ISR_USB não sai separada (entra na tarefa interrompida). Falta refazer a Tabela de tarefas e a RTA do TR-01"),
    "RD-08": (VERIFICADO, "Análise: padrão A, B, C em mu_fonte_adc_real.c; o teste do PC cobre o mock"),
    "RD-09": (VERIFICADO, "latencia pelo switch (20 degraus; destinos no Windows e no notebook): do quadro que confirmou ao sendto ≤ 1,755 ms; do sendto à saída do switch ≤ RTT/2 do ping de 560 B = 2,517 / 2 = 1,259 ms; total ≤ 3,01 ms (limite 6 ms, contado da fila, mantido pelo usuário). Teto pessimista, com todo o RTT na ida: 1,755 + 2,517 = 4,27 ms. Em regime, até 3,386 ms antes do sendto. MU ≤ 0,371 ms, ponte ≤ 0,357 ms, o resto é USB e Linux"),
    "RI-01": (HARDWARE, "Esquemático e VT-09"),
    "RI-02": (HARDWARE, "Jumpers da PCB"),
    "RI-03": (HARDWARE, "Entrada de teste da PCB, VT-03"),
    "RI-04": (IMPLEMENTADO, "Medir a largura dos pulsos em GPIO21 e GPIO22, nos pinos da WeAct (J7 retirado), no osciloscópio"),
    "RI-05": (LOGICA, "Log pela USB (J8 retirado; DEC-55): na WeAct, boot e log entre a telemetria, 0 linha estragada. Falta cruzar com o analisador lógico (VT-04, VT-05)"),
    "RI-06": (LOGICA, "Agora é a ligação pela USB (lista T20). VT-04 e VT-05 com a ponte. Na WeAct, cerca de 13 mil linhas classificadas pelo contrato sem erro"),
    "RI-07": (IMPLEMENTADO, "O UDP e os destinos são da ponte (DEC-52); a MU escreve cada pacote uma vez. VT-04 pela ponte. `!teste_rede` e `rede_loopback`: perdeu validade em 03/12/2026 (Wi-Fi retirado)"),
    "RI-08": (LOGICA, "VT-07 pela ponte: a porta 5000, as 2 conexões e o keepalive (DEC-45) passam a ela. `!teste_rede` e `rede_loopback`: perdeu validade em 03/12/2026 (Wi-Fi retirado)"),
    "RI-09": (LOGICA, "VT-04 e VT-05 pelo receptor"),
    "RI-10": (LOGICA, "VT-04 pelo receptor"),
    "RI-11": (LOGICA, "VT-05 pelo receptor. A maior linha na USB, 663 B + \\n, cabe nos 709 B que a USB sustenta (teste)"),
    "RI-12": (LOGICA, "VT-06 e VT-07: tempo pela ponte. `!teste_rede`: perdeu validade em 03/12/2026 (Wi-Fi retirado)"),
    "RI-13": (LOGICA, "VT-07 pelo receptor"),
    "RP-01": (LOGICA, "VT-07: efeito de cada parâmetro nos pacotes, com sinal"),
    "RP-02": (VERIFICADO, ""),
    "RP-03": (LOGICA, "VT-07: as 1000 trocas de N na placa, com sinal"),
    "RP-04": (LOGICA, "VT-07 pela ponte, com os timestamps da MU. Os 29 ms com gravação (limite 35 ms, DEC-44), medidos no PC pela serial, tinham a pilha de rede ativa: perdeu validade em 03/12/2026 (Wi-Fi retirado)"),
    "RP-05": (VERIFICADO, ""),
    "RP-06": (VERIFICADO, ""),
    "RP-07": (VERIFICADO, ""),
    "RP-08": (LOGICA, "(a) VT-09 com sinal; (b) já passa"),
    "RR-01": (INSPECAO, ""),
    "RR-02": (INSPECAO, "Passa a só USB (lista T25). sdkconfig.final saiu; inspecionar a imagem com o ADC real e CONFIG_MU_BANCADA_SERIAL desligado (compila, 03/12/2026)"),
    "RR-03": (INSPECAO, "Taxa conferida com o divisor fracionário, que o driver sozinho não atinge"),
    "RR-04": (HARDWARE, "Esquemático"),
    "RR-05": (INSPECAO, "Pinos no firmware conferidos, com o GPIO8 (LED) entre os de strapping (lista T27); falta a inspeção do esquemático"),
    "RR-06": (HARDWARE, "Layout"),
    "RR-07": (INSPECAO, "Drivers: ADC contínuo, USB Serial/JTAG, NVS e watchdog (lista T29)"),
    "RR-08": (INSPECAO, "Inspecionar sdkconfig e mapa de ligação; PL-07: ulTaskNotifyTake na flash (mu_rede_conectada saiu)"),
    "RS-01": (HARDWARE, "Esquemático"),
    "RS-02": (HARDWARE, "Esquemático e procedimento"),
    "RS-03": (RETIRADO, "Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30)"),
    "RS-04": (RETIRADO, "Retirado em 26/11/2026: sem entrada externa (DEC-54, lista T30)"),
    "RS-05": (HARDWARE, "VT-03"),
    "RS-06": (HARDWARE, "Procedimento"),
    "RA-01": (VERIFICADO, "falhas: do !travar ao reinício 0,945 s, com a causa no log e em causaReinicio. T_LED alimenta a cada 100 ms, então o reinício vem 0,9 a 1,0 s depois do travamento: critério de 0,9 a 2 s decidido pelo usuário em 03/12/2026, ainda não aplicado no TR-01 (que diz 1 a 2 s)"),
    "RA-02": (VERIFICADO, "ponte_parada: 5 reaberturas em NORMAL e 1 em EVENTO, 1º pacote 41 a 47 ms depois de a ponte subir (limite 1 s)"),
    "RA-03": (LOGICA, "ponte_parada: Δsequencia 27.915 = recebidos 12.181 + ΔpacotesDescartados 15.717 + 17 perdidos na fronteira das reaberturas (1 a 7 por reabertura, aceitas pelo usuário até 5), que o receptor não distingue de perda na rede"),
    "RA-04": (HARDWARE, "VT-02 e VT-09: exatidão só com sinal e calibração"),
    "RA-05": (HARDWARE, "Burden na PCB; os parâmetros remotos já atendem"),
    "RA-06": (RESSALVA, "Limite de código 0 ou 4095: pela curva, 3300 mV é o código 3319, e o lado de cima pode não indicar"),
}


# Registros de bancada que valem como ensaio e não são uma função de ensaios_bancada.py.
REGISTROS = {i: "registro_weact_usb_20261203" for i in ("RE-13", "RI-06", "RA-03")}


def ler_requisitos():
    fonte = open(os.path.join(RAIZ, "latex", "secoes", "04_requisitos.tex"), encoding="utf8").read()
    requisitos = []
    for m in re.finditer(r"\\req(?=\{)", fonte):
        i = m.end()
        campos = []
        for _ in range(7):
            while fonte[i] != "{":
                i += 1
            profundidade = 0
            j = i
            while True:
                if fonte[j] == "{" and fonte[j - 1] != "\\":
                    profundidade += 1
                elif fonte[j] == "}" and fonte[j - 1] != "\\":
                    profundidade -= 1
                    if profundidade == 0:
                        break
                j += 1
            campos.append(fonte[i + 1:j])
            i = j + 1
        achado = re.search(r"prio([MSC])", campos[4])
        prioridade = achado.group(1) if achado else "–"  # requisito retirado: o TR-01 traz "--"
        metodo = re.sub(r"\s+", " ", campos[6]).strip().rstrip(".").replace("--", "–")
        requisitos.append((campos[0], prioridade, metodo))
    return requisitos


def achar_testes():
    """Para cada ID: os testes que o citam no comentário colado acima da função ou dentro do corpo dela.

    O cabeçalho do arquivo e os comentários de funções auxiliares não contam, para não atribuir um requisito ao teste errado.
    """
    por_id = {}
    for caminho in sorted(glob.glob(os.path.join(MODULO, "test", "host", "main", "test_*.c"))):
        texto = open(caminho, encoding="utf8").read()
        for m in re.finditer(r"^static void (test_\w+)\(void\)\n\{\n.*?^\}$", texto, re.S | re.M):
            acima = re.search(r"/\*((?:(?!\*/).)*)\*/\n\Z", texto[:m.start()], re.S)
            trecho = (acima.group(1) if acima else "") + m.group(0)
            for requisito in set(re.findall(r"\bR[A-Z]-\d\d\b", trecho)):
                por_id.setdefault(requisito, []).append(m.group(1))
    return por_id


def achar_ensaios():
    por_id = {}
    texto = open(os.path.join(AQUI, "ensaios_bancada.py"), encoding="utf8").read()
    for m in re.finditer(r'def (\w+)\(porta[^)]*\):\n\s+"""(.*?)"""', texto, re.S):
        for requisito in set(re.findall(r"\bR[A-Z]-\d\d\b", m.group(2))):
            por_id.setdefault(requisito, []).append(m.group(1))
    return por_id


def main():
    requisitos = ler_requisitos()
    testes = achar_testes()
    ensaios = achar_ensaios()
    for i, registro in REGISTROS.items():
        ensaios.setdefault(i, []).append(registro)
    ids = [r[0] for r in requisitos]

    problemas = [f"{i}: sem situação" for i in ids if i not in SITUACAO]
    problemas += [f"{i}: não existe no TR-01" for i in SITUACAO if i not in ids]
    for i in ids:
        if SITUACAO.get(i, ("", ""))[0] in (VERIFICADO, LOGICA) and not testes.get(i) and not ensaios.get(i):
            problemas.append(f"{i}: declarado {SITUACAO[i][0]}, sem nenhum teste nem ensaio que o cite")
    if problemas:
        print("\n".join(problemas))
        return 1

    contagem = {}
    for i, prioridade, _ in requisitos:
        contagem.setdefault(SITUACAO[i][0], [0, 0])
        contagem[SITUACAO[i][0]][0] += 1
        contagem[SITUACAO[i][0]][1] += prioridade == "M"

    linhas = [
        "# Rastreabilidade do firmware do Módulo 1",
        "",
        "Gerado por `ferramentas/rastreabilidade.py` a partir do TR-01 (`latex/secoes/04_requisitos.tex`). Não editar à mão.",
        "",
        "Citar um requisito num teste não é verificá-lo: a coluna **Situação** é uma avaliação, e **Falta** diz o que ainda",
        "precisa acontecer para o critério do TR-01 ser cumprido.",
        "",
        "| Situação | Significado | Requisitos | Só *Must* |",
        "|---|---|---:|---:|",
    ]
    significados = [
        (VERIFICADO, "O critério do TR-01 foi cumprido no firmware, no PC ou na placa"),
        (LOGICA, "A lógica passa, mas o critério pede sinal real, rede ou instrumento"),
        (RESSALVA, "Há um problema conhecido no critério, no texto ou na configuração"),
        (INSPECAO, "O método do TR-01 é inspeção, e cabe ao autor fazê-la"),
        (IMPLEMENTADO, "O código existe, mas nenhum teste nem ensaio o exercita"),
        (HARDWARE, "Depende da PCB; não há o que testar no firmware"),
        (RETIRADO, "Retirado do TR-01 pela lista aprovada; ID mantido"),
    ]
    for situacao, significado in significados:
        total, must = contagem.get(situacao, (0, 0))
        linhas.append(f"| {situacao} | {significado} | {total} | {must} |")
    linhas += ["", f"Total: {len(ids)} requisitos.", "",
               "| ID | P | Método (TR-01) | Situação | Testes no PC | Ensaios na placa | Falta |", "|---|---|---|---|---|---|---|"]
    for i, prioridade, metodo in requisitos:
        situacao, falta = SITUACAO[i]
        nomes = ", ".join(f"`{t[5:]}`" for t in sorted(set(testes.get(i, [])))) or "–"
        placa = ", ".join(f"`{e}`" for e in sorted(set(ensaios.get(i, [])))) or "–"
        linhas.append(f"| {i} | {prioridade} | {metodo} | {situacao} | {nomes} | {placa} | {falta or '–'} |")

    with open(os.path.join(MODULO, "RASTREABILIDADE.md"), "w", encoding="utf8") as saida:
        saida.write("\n".join(linhas) + "\n")
    for situacao, _ in significados:
        print(f"{situacao:12s} {contagem.get(situacao, (0, 0))[0]:3d}   (Must: {contagem.get(situacao, (0, 0))[1]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
