#!/usr/bin/env python3
"""Ensaios na WeAct através da ponte, com o firmware de bancada (ADC mock e injeção de falhas iniciada por '!').

A porta serial é da ponte: ela precisa estar rodando no mesmo computador, e nenhum outro cliente pode ocupar a porta de
bancada nem as duas conexões do TCP 5000 ao mesmo tempo que os ensaios.

    python3 firmware/modulo1/ferramentas/ponte.py --config firmware/modulo1/ferramentas/ponte_bancada.json   # num terminal
    python3 firmware/modulo1/ferramentas/ensaios_bancada.py [ensaio ...]   # em outro

Os ensaios falhas, reparo_nvs e nvs também olham a telemetria: o ponte.json usado precisa de um destino 127.0.0.1 na
porta de --porta-udp (5001, já no ponte_bancada.json), livre de outro receptor.

Sem nome de ensaio, roda todos. Os limites não são conferidos aqui: o relatório traz os números para comparar com o
TR-01. Os ensaios falhas, nvs e nvs_longo alteram a configuração gravada, e cada ensaio parte de um reinício.

Cada execução fica registrada em ferramentas/registros/ (MX-07): o relatório, todas as linhas recebidas da placa, o
commit do repositório no PC e as linhas "App version" e "ELF file SHA256" do boot, que dizem qual firmware rodou.
"""
import argparse
import contextlib
import datetime
import io
import json
import os
import re
import select
import socket
import subprocess
import sys
import threading
import time


def conectar(numero):
    try:
        return socket.create_connection(("127.0.0.1", numero), timeout=2)
    except OSError as erro:
        raise SystemExit(f"sem conexão com a ponte em 127.0.0.1:{numero} ({erro}): ela está rodando?")


LINHAS_RECEBIDAS = []  # todas as linhas de todas as chamadas de rodar, para o registro
PACOTE = "(proximo pacote por UDP)"  # passo que não vai para a MU: guarda o próximo pacote de telemetria


def rodar(porta, passos, duracao):
    """Envia cada (t_segundos, linha) no seu instante e devolve as linhas recebidas, com o instante de chegada.

    porta é (TCP, bancada, UDP): os comandos '!' vão pela bancada da ponte, que traz o log; o resto vai pelo TCP, que traz
    as respostas; o passo PACOTE guarda o próximo datagrama que a ponte mandar para a porta UDP.
    """
    tcp, bancada = conectar(porta[0]), conectar(porta[1])
    udp = None
    if any(linha == PACOTE for _, linha in passos):
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        udp.bind(("0.0.0.0", porta[2]))
    pacote_pedido = False
    inicio = time.time()
    saida = []
    resto = {tcp: b"", bancada: b""}
    passos = sorted(passos, key=lambda p: p[0])
    i = 0
    while time.time() - inicio < duracao:
        agora = time.time() - inicio
        if i < len(passos) and agora >= passos[i][0]:
            saida.append(f"[{agora:7.3f}] >>> {passos[i][1]}")
            if passos[i][1] == PACOTE:
                pacote_pedido = True
            else:
                (bancada if passos[i][1].startswith("!") else tcp).sendall((passos[i][1] + "\n").encode())
            i += 1
        for conexao in select.select([tcp, bancada] + ([udp] if udp else []), [], [], 0.002)[0]:
            dados = conexao.recv(65536)
            if conexao is udp:  # os pacotes não pedidos são lidos e jogados fora
                if pacote_pedido:
                    saida.append(f"[{time.time() - inicio:7.3f}] {dados.decode('utf8', 'replace')}")
                    pacote_pedido = False
                continue
            if not dados:
                raise SystemExit("a ponte fechou a conexão: há outro cliente na bancada, ou dois no TCP, ou ela parou")
            *linhas, resto[conexao] = (resto[conexao] + dados).split(b"\n")
            for linha in linhas:
                texto = re.sub(r"\x1b\[[0-9;]*m", "", linha.decode("utf8", "replace")).rstrip()
                saida.append(f"[{time.time() - inicio:7.3f}] {texto}")
    tcp.close()
    bancada.close()
    if udp:
        udp.close()
    if pacote_pedido:
        print(f"  !! nenhum pacote em UDP {porta[2]}: o ponte_bancada.json tem o destino 127.0.0.1:{porta[2]}?")
    time.sleep(0.2)  # a ponte libera as vagas antes da próxima chamada
    LINHAS_RECEBIDAS.append(f"--- rodar: {len(passos)} passos em {duracao} s")
    LINHAS_RECEBIDAS.extend(saida)
    return saida


def cmd(req, comando, parametros=""):
    return ('{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":%d,"comando":"%s","parametros":{%s}}'
            % (req, comando, parametros))


def cfg(versao, parametros):
    return ('{"versao":1,"tipo":"CFG_ESCRITA","idMU":"MU-01","idRequisicao":%d,"versaoConfig":%d,"parametros":{%s}}'
            % (1000 + versao, versao, parametros))


LIGAR = '"acao":"LIGAR"'
DESLIGAR = '"acao":"DESLIGAR"'


def resumir(linhas):
    """Soma as janelas de estatística de RI-05 e as transições registradas no log."""
    janelas = []
    transicoes = {}
    respostas = [0, 0]
    for linha in linhas:
        m = re.search(r"MED_EVENTO: n=(\d+) min=(\d+) max=(\d+) us; MED_PERIODICA: n=(\d+) min=(\d+) max=(\d+) us; "
                      r"falhas de fila=(\d+), descartados=(\d+)", linha)
        if m:
            janelas.append(tuple(map(int, m.groups())))
        m = re.search(r"mu: T(\d\d) x(\d+)", linha)
        if m:
            transicoes[m[1]] = transicoes.get(m[1], 0) + int(m[2])
        if "_RESPOSTA" in linha and ">>>" not in linha:
            respostas[0 if '"resultado":"ACK"' in linha else 1] += 1
        if any(k in linha for k in ("panic", "Guru", "abort", "assert failed", "task_wdt")):
            print("  !!", linha[:160])

    evento = [j for j in janelas if j[0] > 0]
    periodica = [j for j in janelas if j[3] > 0]
    if evento:
        print(f"  MED_EVENTO: n={sum(j[0] for j in evento)} min={min(j[1] for j in evento)} "
              f"max={max(j[2] for j in evento)} us")
    if periodica:
        print(f"  MED_PERIODICA: n={sum(j[3] for j in periodica)} min={min(j[4] for j in periodica)} "
              f"max={max(j[5] for j in periodica)} us")
    if janelas:
        print(f"  falhas de fila={sum(j[6] for j in janelas)} descartados={janelas[-1][7]}")
    print(f"  transicoes: {dict(sorted(transicoes.items()))}; respostas ACK/NACK: {respostas}")

    tempos = [l for l in linhas if "T_PROC C/R" in l]
    for estado in ("NORMAL", "EVENTO", "DESABILITADO"):
        achados = [re.search(estado + r" (\d+)/(\d+)", l) for l in tempos]
        pares = [tuple(map(int, m.groups())) for m in achados if m]
        if pares and max(p[0] for p in pares) > 0:
            print(f"  T_PROC em {estado}: C max {max(p[0] for p in pares)} us, R max {max(p[1] for p in pares)} us")
    finais = [m[0] for m in (re.search(r"T_CFG \d+ us; NVS \d+ us", l) for l in tempos) if m]
    if finais:
        print("  " + finais[-1])
    uso = [m[1] for m in (re.search(r"CPU em uso: ([\d.]+)%", l) for l in linhas) if m]
    if uso:
        print("  CPU em uso por janela (%): " + " ".join(uso[-6:]))


CHAVES_LOG = ("mu: T", "mu: conf", "_RESPOSTA", '"tipo":"MED', "rst:", "panic", "Guru", "task_wdt", "assert failed")


def mostrar_log(linhas):
    for linha in linhas:
        if any(k in linha for k in CHAVES_LOG) and ">>>" not in linha:
            print("  " + linha[:230])


def falhas(porta):
    """VT-11, VT-12: RE-02, RE-10, RE-11, RE-12, RA-01, com T11, ERRO, RECUPERAR, NVS corrompida e watchdog."""
    print("-- sem quadro e RECUPERAR")
    mostrar_log(rodar(porta, [(0.3, "!reiniciar"), (3, "!sem_adc"), (3.5, PACOTE), (4, cmd(1, "RECUPERAR"))], 7))
    print("-- estouro e comandos fora de estado")
    mostrar_log(rodar(porta, [(0.3, "!reiniciar"), (3, cmd(2, "FIM_EVENTO")), (3.3, cmd(3, "RECUPERAR")),
                              (3.6, "!estouro"), (4, PACOTE), (4.3, cmd(4, "DEGRAU", LIGAR)),
                              (4.6, cmd(5, "RECUPERAR"))], 8))
    print("-- NVS corrompida e volta aos valores iniciais")
    mostrar_log(rodar(porta, [(0.3, "!corromper_nvs"), (0.6, "!reiniciar"), (4, PACOTE), (4.5, "!apagar_nvs"),
                              (4.8, "!reiniciar")], 8))
    print("-- laço infinito em T_CFG (watchdog)")
    mostrar_log(rodar(porta, [(1, "!travar")], 5))


def recuperar(porta, vezes=20):
    """RI-05, RE-12 (PL-02): T12 e o ACK de RECUPERAR no log antes do reinício, fora de fase com T_LED."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    t = 3.5
    for i in range(vezes):
        # 13 ms a mais por ciclo: o RECUPERAR varre 2,6 períodos de T_LED (100 ms).
        passos += [(t, "!sem_adc"), (t + 0.5 + 0.013 * i, cmd(500 + i, "RECUPERAR"))]
        t += 3.5
    linhas = rodar(porta, passos, t + 1)
    respostas = sum('"tipo":"CMD_RESPOSTA"' in l and '"resultado":"ACK"' in l and ">>>" not in l for l in linhas)
    t12 = sum(int(m[1]) for m in (re.search(r"mu: T12 x(\d+)", l) for l in linhas) if m)
    acks = sum(bool(re.search(r"mu: CMD 5\d\d ACK", l)) for l in linhas)
    t11 = sum(int(m[1]) for m in (re.search(r"mu: T11 x(\d+)", l) for l in linhas) if m)
    print(f"  RECUPERAR: {vezes} enviados, {respostas} ACK recebidos; no log: T11 {t11}, T12 {t12}, ACK de RECUPERAR {acks}")
    resumir(linhas)


def reparo_nvs(porta):
    """RE-02, RE-12 (NP-01): configuração corrompida, CFG_ESCRITA em ERRO, RECUPERAR; a MU tem de voltar com ela."""
    linhas = rodar(porta, [(0.3, "!corromper_nvs"), (0.6, "!reiniciar"), (3, cfg(5, '"tNormalMs":40')),
                           (3.5, cfg(5, '"tNormalMs":40')), (4, cmd(1, "RECUPERAR")), (7, PACOTE)], 8)
    mostrar_log(linhas)
    carregada = [l for l in linhas if "configuracao carregada, versao 5" in l]
    print(f"  depois do RECUPERAR: {'carregou a versao 5' if carregada else 'NAO carregou a versao 5'}")


def rajada(porta):
    """PL-03, RA-01: linhas "{}" sem parar pelo TCP por 30 s; a medição não pode reiniciar."""
    def inundar():
        time.sleep(4)
        with conectar(porta[0]) as tcp:
            fim = time.time() + 30
            while time.time() < fim:
                tcp.sendall(b"{}\n" * 100)
                while select.select([tcp], [], [], 0)[0]:  # lê as respostas, senão a ponte derruba o cliente
                    if not tcp.recv(65536):
                        print("  !! a ponte derrubou o cliente da rajada")
                        return

    cliente = threading.Thread(target=inundar)
    cliente.start()
    linhas = rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (20, "!estat"), (36, "!estat")], 38)
    cliente.join()
    reinicios = sum("rst:" in l for l in linhas) - 1
    cao = sum("task_wdt: Task watchdog got triggered" in l for l in linhas)
    print(f"  reinicios depois do inicio da rajada: {max(reinicios, 0)}; disparos do watchdog: {cao}")
    resumir(linhas)


DESTINO = {"07": "EVENTO", "08": "NORMAL", "09": "NORMAL", "04": "NORMAL", "05": "NORMAL", "06": "DESABILITADO"}


def ordem(porta, vezes=20):
    """RI-05 (ordem do log): T08 seguida de T07 a menos de 100 ms, na mesma janela de T_LED."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    t = 4.0
    for i in range(vezes):
        # O retorno leva cerca de 8 ms do RMS rápido mais os 100 ms de T_clear; o novo degrau varre de 105 a 200 ms depois.
        passos += [(t, cmd(i, "DEGRAU", LIGAR)), (t + 0.3, cmd(100 + i, "DEGRAU", DESLIGAR)),
                   (t + 0.405 + 0.005 * i, cmd(200 + i, "DEGRAU", LIGAR)), (t + 0.9, cmd(300 + i, "DEGRAU", DESLIGAR))]
        t += 1.5
    linhas = rodar(porta, passos, t + 0.5)
    sequencia = [(m[1], m[3]) for m in (re.search(r"mu: T(\d\d) x(\d+): estado (\w+)", l) for l in linhas) if m]
    sequencia = [(t_, e) for t_, e in sequencia if t_ in ("07", "08")]
    estado_errado = sum(e != DESTINO[t_] for t_, e in sequencia)
    inversoes = sum(a[0] == b[0] for a, b in zip(sequencia, sequencia[1:]))
    print(f"  T07/T08 no log: {len(sequencia)}; com o estado errado: {estado_errado}; fora de ordem: {inversoes}")


def nvs_rajada(porta, escritas=300):
    """RP-04, PL-04: CFG_ESCRITA a cada 10 ms em DESABILITADO, cada uma gravada; tempo do envio à resposta, no PC."""
    def medir(passos, duracao):
        linhas = rodar(porta, passos, duracao)
        enviado = {}
        tempos = []
        for linha in linhas:
            m = re.match(r"\[\s*([\d.]+)\] (>>> )?.*\"idRequisicao\":(\d+)", linha)
            if not m or "CFG" not in linha:
                continue
            if m[2]:
                enviado[m[3]] = float(m[1])
            elif "CFG_RESPOSTA" in linha and m[3] in enviado:
                tempos.append((float(m[1]) - enviado[m[3]]) * 1000)
        tempos.sort()
        if tempos:
            print(f"  n={len(tempos)} mediana={tempos[len(tempos) // 2]:.1f} ms p99={tempos[int(len(tempos) * 0.99)]:.1f} ms "
                  f"max={tempos[-1]:.1f} ms; acima de 10 ms: {sum(t > 10 for t in tempos)}")
        return linhas

    print("-- NORMAL, sem gravação (referência da USB e da ponte)")
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    passos += [(3 + i * 0.01, cfg(1 + i, '"tNormalMs":%d' % (20 + i % 60))) for i in range(escritas)]
    medir(passos, 3 + escritas * 0.01 + 1)
    print("-- DESABILITADO, com gravação a cada escrita")
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cfg(1, '"habilitado":false'))]
    passos += [(4 + i * 0.01, cfg(2 + i, '"tNormalMs":%d' % (20 + i % 60))) for i in range(escritas)]
    resumir(medir(passos + [(4 + escritas * 0.01 + 0.5, "!estat")], 4 + escritas * 0.01 + 1))


def nvs(porta):
    """RP-06, RP-05, RP-07, RE-03, RE-06: grava ao desabilitar, confirma pela retransmissão, volta em DESABILITADO e habilita."""
    mostrar_log(rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cfg(1, '"habilitado":false')),
                              (3.5, cfg(2, '"nPeriodico":128')), (3.8, cfg(2, '"nPeriodico":128')), (4, "!reiniciar"),
                              (7, cfg(3, '"habilitado":true')), (7.5, PACOTE)], 9))


def habilitacao(porta, vezes=60):
    """RE-05: da resposta da habilitação ao primeiro MED_PERIODICA, com T_normal = 50 ms."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    t = 3.0
    versao = 1
    for _ in range(vezes):
        passos += [(t, cfg(versao, '"habilitado":false')), (t + 0.3, cfg(versao + 1, '"habilitado":true')),
                   (t + 0.6, "!estat")]
        versao += 2
        t += 0.9 + 0.007  # sai de fase com T_PER a cada rodada, para não esconder o pior caso
    linhas = rodar(porta, passos, t + 0.5)
    tempos = [int(m[1]) for m in (re.search(r"1o periodico: (\d+) us", l) for l in linhas) if m]
    print(f"  resposta ao 1o periodico: n={len(tempos)} min={min(tempos)} max={max(tempos)} us")
    tempos_cfg = [m[0] for m in (re.search(r"T_CFG \d+ us; NVS \d+ us", l) for l in linhas) if m]
    print("  " + tempos_cfg[-1])


def nvs_longo(porta, escritas=150):
    """RP-04: escritas em DESABILITADO, em número suficiente para a NVS virar de página."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cfg(1, '"habilitado":false'))]
    versao = 2
    for i in range(escritas):
        passos.append((4 + i * 0.1, cfg(versao, '"tNormalMs":%d' % (20 + i % 60))))
        versao += 1
    passos.append((4 + escritas * 0.1 + 0.5, "!estat"))
    resumir(rodar(porta, passos, 4 + escritas * 0.1 + 1))


def eventos(porta, quantidade=20):
    """RD-04, RF-09, RF-13, RE-07, RE-08, RI-05, RD-07: eventos de 1,2 s, com retorno por T_clear."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    t = 4.0
    for i in range(quantidade):
        passos += [(t, cmd(i, "DEGRAU", LIGAR)), (t + 1.2, cmd(100 + i, "DEGRAU", DESLIGAR))]
        t += 1.8
    passos.append((t, "!estat"))
    resumir(rodar(porta, passos, t + 0.5))


def periodica_lenta(porta, segundos=60):
    """RD-05, RF-12: T_normal = 90 ms. O critério do TR-01 pede 10 min; passe --longo para isso."""
    resumir(rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cfg(1, '"tNormalMs":90')),
                          (4, "!estat"), (4 + segundos, "!estat")], 5 + segundos))


def periodica_rapida(porta):
    """Pior caso de T_PER: T_normal = 1 ms."""
    resumir(rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cfg(1, '"tNormalMs":1')),
                          (4, "!estat"), (19, "!estat")], 20))


def carga_cfg(porta, escritas=1000):
    """PR-07, RP-04, RP-01, RI-12, RD-04: CFG_ESCRITA a cada 10 ms durante um evento, sem perder a cadência."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, cmd(1, "DEGRAU", LIGAR)), (4, "!estat")]
    for i in range(escritas):
        passos.append((4.5 + i * 0.01, cfg(i + 1, '"tNormalMs":%d' % (20 + i % 60))))
    fim = 4.5 + escritas * 0.01 + 1
    passos.append((fim, "!estat"))
    resumir(rodar(porta, passos, fim + 1))


def formato(porta):
    """RI-08, RI-12 e Causas de NACK. A ponte só repassa linhas que começam por '{'."""
    linhas = rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (3, "{" + "x" * 1500), (3.3, "{nao e json"),
                           (3.6, '{"versao":1,"tipo":"CMD","idMU":"X","idRequisicao":9,"comando":"DEGRAU"}'),
                           (3.9, "{" + "[" * 1022)], 4.5)
    mostrar_log([l for l in linhas if "_RESPOSTA" in l])


def inicializacao(porta, vezes=5):
    """RE-01: da ordem de reinício à saída de INICIALIZACAO (T04), sem contar a conexão Wi-Fi. O tempo no PC é um teto."""
    for _ in range(vezes):
        linhas = rodar(porta, [(0.3, "!reiniciar")], 4)
        ordem = next(float(l[1:8]) for l in linhas if ">>> !reiniciar" in l)
        saida = next((l for l in linhas if re.search(r"T04 x", l)), None)
        if saida is None:
            print("  T04 nao apareceu no log")
            continue
        relogio = re.search(r"\((\d+)\)", saida)
        print(f"  no PC, desde a ordem: {float(saida[1:8]) - ordem:.3f} s; no log da MU: {relogio.group(1) if relogio else '?'} ms")


def preempcao(porta):
    """mu_proc_instantaneo com T_PROC preemptando a leitura. Só com o mock."""
    linhas = rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (4, "!teste_instantaneo")], 10.5)
    for linha in linhas:
        if "teste: " in linha or "assert failed" in linha or "Guru" in linha:
            print("  " + linha[10:150])


def rta(porta, segundos=20):
    """RD-07 (RTA, VT-08): C máximos e utilização por tarefa em 4 cenários, pela estatística do firmware e do FreeRTOS."""
    def utilizacao(linhas, ordem):
        """Fração da janela entre os dois !tarefas: (p2 t2 - p1 t1) / (t2 - t1), com p em % desde o início e t em ms."""
        leituras = []
        atual = None
        for linha in linhas:
            if ">>> !tarefas" in linha:
                atual = {}
                leituras.append(atual)
            m = re.search(r"I \((\d+)\) mu: (\S+): prioridade (\d+), (\d+)\.(\d)% desde o inicio", linha)
            if m and atual is not None:
                atual[m[2]] = (int(m[1]), int(m[3]), int(m[4]) + int(m[5]) / 10)
        if len(leituras) < 2:
            return {}
        a, b = leituras[0], leituras[-1]
        return {n: (b[n][1], (b[n][2] * b[n][0] - a[n][2] * a[n][0]) / (b[n][0] - a[n][0]))
                for n in b if n in a and b[n][0] > a[n][0]}

    def maximo(linhas, padrao, inicio, fim):
        valores = []
        for linha in linhas:
            t = float(linha[1:8])
            m = re.search(padrao, linha)
            if m and inicio < t < fim:
                valores.append(tuple(int(g) for g in m.groups()))
        return [max(v[i] for v in valores) for i in range(len(valores[0]))] if valores else None

    fim = 4.5 + segundos
    cenarios = {
        "NORMAL, T_normal = 50 ms": [],
        "NORMAL, T_normal = 1 ms": [(3, cfg(1, '"tNormalMs":1'))],
        "EVENTO": [(3, cmd(1, "DEGRAU", LIGAR))],
        "EVENTO com CFG_ESCRITA a cada 10 ms": [(3, cmd(1, "DEGRAU", LIGAR))] +
            [(4.6 + i * 0.01, cfg(i + 1, '"tNormalMs":%d' % (20 + i % 60))) for i in range(int(segundos * 100) - 20)],
    }
    for nome, extra in cenarios.items():
        passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (4.0, "!tarefas"), (4.5, "!estat"), (fim, "!estat"),
                  (fim + 0.5, "!tarefas")] + extra
        linhas = rodar(porta, passos, fim + 2.5)
        print(f"-- {nome} ({segundos} s)")
        u = utilizacao(linhas, None)
        for tarefa, (prioridade, fracao) in sorted(u.items(), key=lambda x: -x[1][0]):
            print(f"  {tarefa:12s} prio {prioridade:2d}  U = {fracao:5.2f} %")
        janela = (4.8, fim + 0.3)
        proc = maximo(linhas, r"NORMAL (\d+)/(\d+) us, EVENTO (\d+)/(\d+) us, DESABILITADO (\d+)/(\d+) us; T_CFG (\d+) us", *janela)
        outras = maximo(linhas, r"C max \(despertar ao fim\): T_PER (\d+) us, T_TX (\d+) us, T_LED (\d+) us", *janela)
        uso = maximo(linhas, r"CPU em uso: (\d+)\.(\d)%", *janela)
        intervalos = maximo(linhas, r"MED_EVENTO: n=\d+ min=\d+ max=(\d+) us; MED_PERIODICA: n=\d+ min=\d+ max=(\d+) us", *janela)
        if proc:
            print(f"  T_PROC C/R max: NORMAL {proc[0]}/{proc[1]} us, EVENTO {proc[2]}/{proc[3]} us; T_CFG (resposta) {proc[6]} us")
        if outras:
            print(f"  C max: T_PER {outras[0]} us, T_TX {outras[1]} us, T_LED {outras[2]} us")
        if uso:
            print(f"  CPU em uso, maior janela: {uso[0]}.{uso[1]} %")
        if intervalos:
            print(f"  intervalo max: MED_EVENTO {intervalos[0]} us, MED_PERIODICA {intervalos[1]} us")


def memoria(porta, minutos=10):
    """Vazamento e estabilidade: eventos, CFG_ESCRITA e gravações na NVS repetidos, olhando o heap."""
    passos = [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")]
    t = 4.0
    versao = 1
    ciclo = 0
    while t < minutos * 60:
        passos += [(t, cmd(ciclo, "DEGRAU", LIGAR)), (t + 1.0, cfg(versao, '"tNormalMs":%d' % (20 + ciclo % 60))),
                   (t + 1.5, cmd(ciclo, "DEGRAU", DESLIGAR)), (t + 2.5, "!estat")]
        versao += 1
        if ciclo % 5 == 0:
            passos += [(t + 3.0, cfg(versao, '"habilitado":false')), (t + 4.0, cfg(versao + 1, '"habilitado":true'))]
            versao += 2
        t += 8.0
        ciclo += 1
    linhas = rodar(porta, passos, t + 2)
    heap = [tuple(map(int, m.groups())) for m in (re.search(r"heap livre (\d+), minimo (\d+)", l) for l in linhas) if m]
    reinicios = sum("rst:" in l for l in linhas)
    if heap:
        meio = len(heap) // 2
        print(f"  heap livre: inicio {heap[1][0]}, meio {heap[meio][0]}, fim {heap[-1][0]}; minimo {heap[-1][1]}; "
              f"{len(heap)} amostras em {t / 60:.1f} min")
    print(f"  reinicios inesperados: {max(reinicios - 1, 0)}")
    resumir(linhas)


def adc_taxa(porta, segundos=40):
    """PA-02, RD-01, RR-03: taxa real do ADC, com o divisor do driver e com o ajustado. Só faz sentido com CONFIG_MU_FONTE_ADC_REAL."""
    linhas = rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar"), (4, "!div_driver"), (4.5, "!estat"),
                           (4.5 + segundos, "!estat"), (5 + segundos, "!div_ajustado"), (5.5 + segundos, "!estat"),
                           (5.5 + 2 * segundos, "!estat")], 6.5 + 2 * segundos)
    fases = {"driver": [], "ajustado": []}
    atual = None
    for linha in linhas:
        if ">>> !div_driver" in linha:
            atual = "driver"
        elif ">>> !div_ajustado" in linha:
            atual = "ajustado"
        m = re.search(r"ADC: (\d+) quadros em (\d+) us, desvio (-?\d+) ppm; invalidos (\d+); ISR max (\d+) us", linha)
        if m and atual:
            fases[atual].append(tuple(map(int, m.groups())))
        if any(k in linha for k in ("mu_adc:", "Guru", "abort", "assert", "task_wdt")):
            print("  " + linha[:210])
    for nome, janelas in fases.items():
        # A primeira janela de cada fase mistura o divisor anterior.
        uteis = janelas[1:]
        if not uteis:
            continue
        quadros = sum(j[0] for j in uteis)
        tempo = sum(j[1] for j in uteis)
        taxa = quadros * 1e6 / tempo
        print(f"  {nome}: {quadros} quadros em {tempo / 1e6:.2f} s = {taxa:.3f} quadros/s = {taxa * 36:.1f} conversoes/s; "
              f"desvio {(taxa / 1280 - 1) * 100:+.4f} % (RD-01: 0,17 %); invalidos {uteis[-1][3]}; "
              f"ISR max {max(j[4] for j in uteis)} us")
    resumir(linhas)


@contextlib.contextmanager
def escutar_udp(numero):
    """Guarda (hora no PC, datagrama) de cada pacote numa thread; a interpretação fica para depois, fora da recepção."""
    udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    udp.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 * 1024 * 1024)
    udp.bind(("0.0.0.0", numero))
    udp.settimeout(0.2)
    chegadas = []
    parar = threading.Event()

    def receber():
        while not parar.is_set():
            try:
                dados = udp.recv(2048)
            except socket.timeout:
                continue
            chegadas.append((time.monotonic(), dados))

    thread = threading.Thread(target=receber)
    thread.start()
    try:
        yield chegadas
    finally:  # um erro no ensaio não pode prender o processo
        parar.set()
        thread.join()
        udp.close()


def latencia(porta, degraus=20, sondas=10):
    """RD-09, VT-05 (D3): do degrau ao primeiro MED_EVENTO no receptor, com o relógio da MU situado pelo RTT dos comandos.

    t_pc = t_mu + θ. Um comando enviado em t0 e respondido em t3 com o timestamp tr da MU dá t0 - tr ≤ θ ≤ t3 - tr; as
    sondas (FIM_EVENTO em NORMAL: NACK, sem efeito) estreitam o intervalo. O primeiro MED_EVENTO traz o timestamp te do
    quadro que confirmou o disparo e chega ao receptor em t5: do quadro ao receptor vão de t5 - te - θmax a t5 - te - θmin.
    O mock aplica o degrau no início do primeiro quadro lido depois do comando, até 0,781 ms antes do quadro seguinte a tr.
    """
    rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")], 4)
    log = []  # o log da MU vem pela bancada; lido a cada pedido, para a ponte não derrubar a conexão com o buffer cheio
    medidas = []
    rtts = []
    with escutar_udp(porta[2]) as datagramas, conectar(porta[0]) as tcp, conectar(porta[1]) as bancada:
        tcp.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        respostas = tcp.makefile("rb")

        def ler_bancada():
            while select.select([bancada], [], [], 0)[0]:
                dados = bancada.recv(65536)
                if not dados:
                    raise SystemExit("a ponte fechou a conexão de bancada")
                log.append(dados)

        def pedir(req, comando, parametros=""):
            t0 = time.monotonic()
            tcp.sendall((cmd(req, comando, parametros) + "\n").encode())
            resposta = respostas.readline()
            t3 = time.monotonic()
            ler_bancada()
            return t0, t3, json.loads(resposta)["timestampMonotonicUs"] / 1e6

        req = 1000
        for _ in range(degraus):
            amostras = []
            for _ in range(sondas):
                amostras.append(pedir(req, "FIM_EVENTO"))
                req += 1
                time.sleep(0.02)
            amostras.append(pedir(req, "DEGRAU", LIGAR))
            time.sleep(1.2)
            pedir(req + 1, "DEGRAU", DESLIGAR)
            req += 2
            time.sleep(0.8)
            rtts += [a[1] - a[0] for a in amostras]
            medidas.append((amostras[-1][2], max(a[0] - a[2] for a in amostras), min(a[1] - a[2] for a in amostras)))
        bancada.sendall(b"!estat\n")
        time.sleep(0.5)
        ler_bancada()
    linhas = b"".join(log).decode("utf8", "replace").splitlines()
    LINHAS_RECEBIDAS.extend(linhas)
    # (hora no PC, timestamp da MU em s) de cada MED_EVENTO
    chegadas = [(t, p["timestampMonotonicUs"] / 1e6) for t, p in ((t, json.loads(d)) for t, d in datagramas)
                if p["tipo"] == "MED_EVENTO"]

    print("  ms:  te-tr = do comando ao quadro que confirmou; quadro->receptor entre o mínimo e o máximo de θ;")
    print("       total = degrau (mock) -> receptor, teto; regime = maior quadro->receptor (teto) no resto do evento")
    print("   n   te-tr   quadro->receptor   total<=   regime<=")
    tabela = []
    for i, (tr, teta_min, teta_max) in enumerate(medidas, 1):
        evento = [c for c in chegadas if tr < c[1] < tr + 1.3]
        if not evento:
            print(f"  {i:2d}  sem MED_EVENTO depois do degrau")
            continue
        t5, te = evento[0]
        fila = te - tr
        minimo, maximo = t5 - te - teta_max, t5 - te - teta_min
        total = 0.00078125 + fila + maximo
        regime = max(t - t_mu - teta_min for t, t_mu in evento)
        tabela.append((fila, maximo, total, regime))
        print(f"  {i:2d}  {fila * 1e3:6.3f}   {minimo * 1e3:6.3f} a {maximo * 1e3:6.3f}    {total * 1e3:6.3f}    {regime * 1e3:6.3f}")
    if tabela:
        print("  máximos (ms): te-tr {:.3f}; quadro->receptor {:.3f}; total {:.3f}; regime {:.3f}".format(
            *(max(coluna) * 1e3 for coluna in zip(*tabela))))
    rtts.sort()
    print(f"  RTT dos comandos (ms): min {rtts[0] * 1e3:.3f} mediana {rtts[len(rtts) // 2] * 1e3:.3f} "
          f"max {rtts[-1] * 1e3:.3f}")
    if len(medidas) > 1:
        deriva = (medidas[-1][1] - medidas[0][1]) / (medidas[-1][0] - medidas[0][0])
        print(f"  deriva entre os relógios {deriva * 1e6:+.1f} ppm ({abs(deriva) * 1.3e6:.0f} us em 1,3 s de evento)")
    resumir(linhas)
    tx = [int(m[1]) for m in (re.search(r"C max \(despertar ao fim\): T_PER \d+ us, T_TX (\d+) us", l) for l in linhas) if m]
    if tx:
        print(f"  T_TX C max {max(tx)} us (escrita de uma linha no anel do driver)")


def ponte_parada(porta, vezes=5, segundos=30):
    """RE-13, RA-02, RA-03 (VT-12): a ponte parada por 30 s e reaberta, 5 vezes em NORMAL e 1 vez (10 s) em EVENTO.

    Este ensaio sobe e para a própria ponte (ponte.py com o ponte_bancada.json; parada = processo encerrado, porta fechada): rode-o
    sozinho, com a sua ponte parada. Os pacotes que estavam no anel do driver chegam primeiro, com o pacotesDescartados
    antigo; o primeiro pacote "novo" é o primeiro com o contador maior.
    """
    with contextlib.suppress(OSError):
        socket.create_connection(("127.0.0.1", porta[1]), timeout=1).close()
        raise SystemExit("há uma ponte rodando: pare-a, porque este ensaio sobe e para a sua")
    pasta = os.path.dirname(os.path.abspath(__file__))
    caminho = os.path.join(pasta, "ponte.py")
    config = os.path.join(pasta, "ponte_bancada.json")  # o ponte.json é o da integração (hotspot, broadcast)

    def subir():
        processo = subprocess.Popen([sys.executable, caminho, "--config", config, "--log", os.devnull], stdout=subprocess.DEVNULL,
                                    stderr=subprocess.STDOUT)
        time.sleep(1.5)
        return processo

    faltas = []  # (hora da parada, hora da subida, em evento)
    with escutar_udp(porta[2]) as datagramas:
        ponte = subir()
        try:
            rodar(porta, [(0.3, "!apagar_nvs"), (0.6, "!reiniciar")], 4)
            for i in range(vezes + 1):
                evento = i == vezes
                if evento:
                    rodar(porta, [(0.1, cmd(1, "DEGRAU", LIGAR))], 1)
                time.sleep(3)
                ponte.terminate()
                ponte.wait(5)
                parou = time.monotonic()
                time.sleep(10 if evento else segundos)
                subiu = time.monotonic()
                ponte = subir()
                time.sleep(3)
                faltas.append((parou, subiu, evento))
                if evento:
                    rodar(porta, [(0.1, cmd(2, "DEGRAU", DESLIGAR))], 1)
        finally:  # a porta serial não pode ficar presa numa ponte esquecida
            ponte.terminate()
            ponte.wait(5)
    # (hora no PC, sequencia, pacotesDescartados, estado, timestamp da MU em s)
    pacotes = [(t, p["sequencia"], p["pacotesDescartados"], p["estado"], p["timestampMonotonicUs"] / 1e6)
               for t, p in ((t, json.loads(d)) for t, d in datagramas)]

    print("  falta   duração  1o pacote  velhos  Δsequencia  ΔpacotesDescartados  na fronteira  esperado  estados")
    fronteira = 0
    for parou, subiu, evento in faltas:
        antes = [p for p in pacotes if p[0] < parou]
        depois = [p for p in pacotes if p[0] > subiu]
        if not antes or not depois:
            raise SystemExit(f"  sem telemetria antes ou depois da falta: o ponte_bancada.json manda para 127.0.0.1:{porta[2]}?")
        antes = antes[-1]
        novo = next((p for p in depois if p[2] > antes[2]), None)
        if novo is None:
            raise SystemExit("  nenhum pacote descartado na falta: ela foi curta demais para encher o anel do driver")
        velhos = depois.index(novo)
        dseq, ddesc = novo[1] - antes[1], novo[2] - antes[2]
        perdidas = dseq - 1 - velhos - ddesc
        fronteira += perdidas
        esperado = (novo[4] - antes[4]) / (0.00078125 if evento else 0.05)  # RE-13: pelos timestamps da MU
        estados = sorted({p[3] for p in pacotes if antes[0] <= p[0] <= novo[0]})
        print(f"  {'EVENTO' if evento else 'NORMAL'}  {subiu - parou:6.1f} s  {(depois[0][0] - subiu) * 1e3:6.0f} ms  {velhos:6d}"
              f"  {dseq:10d}  {ddesc:19d}  {perdidas:12d}  {esperado:8.1f}  {','.join(estados)}")
    # Do reinício do começo do ensaio em diante (a sequência recomeça nele).
    inicio = max([i for i in range(1, len(pacotes)) if pacotes[i][1] < pacotes[i - 1][1]], default=0)
    pacotes = pacotes[inicio:]
    dseq_total = pacotes[-1][1] - pacotes[0][1]
    ddesc_total = pacotes[-1][2] - pacotes[0][2]
    sem_explicacao = dseq_total + 1 - len(pacotes) - ddesc_total
    print(f"  1o pacote = da subida da ponte (início do processo) ao 1o datagrama; esperado = (timestamp do pacote novo - "
          f"timestamp do último antes) / período, ±1 pacote (RE-13)")
    print(f"  RA-03, do reinício ao fim: Δsequencia {dseq_total} = recebidos {len(pacotes) - 1} + ΔpacotesDescartados "
          f"{ddesc_total} + {sem_explicacao} perdidos sem contar (na fronteira das reaberturas: {fronteira})")


ENSAIOS = {
    "falhas": falhas,
    "recuperar": recuperar,
    "reparo_nvs": reparo_nvs,
    "rajada": rajada,
    "ordem": ordem,
    "nvs_rajada": nvs_rajada,
    "nvs": nvs,
    "habilitacao": habilitacao,
    "nvs_longo": nvs_longo,
    "eventos": eventos,
    "periodica_lenta": periodica_lenta,
    "periodica_rapida": periodica_rapida,
    "carga_cfg": carga_cfg,
    "formato": formato,
    "inicializacao": inicializacao,
    "preempcao": preempcao,
    "rta": rta,
    "memoria": memoria,
    "adc_taxa": adc_taxa,
    "latencia": latencia,
}
SOZINHOS = {"ponte_parada": ponte_parada}  # sobe e para a própria ponte: só pelo nome, fora do "todos"


class Duplicar(io.TextIOBase):
    """Escreve no terminal e guarda uma cópia, para o registro."""

    def __init__(self, terminal):
        self.terminal = terminal
        self.copia = io.StringIO()

    def write(self, texto):
        self.copia.write(texto)
        return self.terminal.write(texto)

    def flush(self):
        self.terminal.flush()


def versao_do_repositorio():
    resultado = subprocess.run(["git", "describe", "--always", "--dirty"], cwd=os.path.dirname(os.path.abspath(__file__)),
                               capture_output=True, text=True)
    return resultado.stdout.strip() or "desconhecido"


def gravar_registro(pasta, nomes, inicio, versao, relatorio):
    os.makedirs(pasta, exist_ok=True)
    caminho = os.path.join(pasta, f"{inicio:%Y%m%d_%H%M%S}_{'-'.join(nomes)}_{versao}.log")
    firmware = sorted({re.sub(r"^\[[ \d.]+\] ", "", l) for l in LINHAS_RECEBIDAS
                       if "App version" in l or "ELF file SHA256" in l})
    with open(caminho, "w", encoding="utf8") as arquivo:
        arquivo.write(f"# Ensaios {' '.join(nomes)}\n# início {inicio:%Y-%m-%d %H:%M:%S}; repositório no PC: {versao}\n")
        arquivo.write("# firmware, pelo log de boot: " + ("; ".join(firmware) if firmware else "não apareceu no log") + "\n\n")
        arquivo.write("## Relatório\n\n" + relatorio + "\n## Linhas recebidas\n\n" + "\n".join(LINHAS_RECEBIDAS) + "\n")
    return caminho


def main():
    argumentos = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    argumentos.add_argument("--porta-tcp", type=int, default=5000, help="porta_tcp do ponte_bancada.json")
    argumentos.add_argument("--porta-bancada", type=int, default=5002, help="porta_bancada do ponte_bancada.json")
    argumentos.add_argument("--porta-udp", type=int, default=5001, help="porta do destino 127.0.0.1 do ponte_bancada.json")
    argumentos.add_argument("--longo", action="store_true", help="periodica_lenta com os 10 min do critério de RD-05")
    argumentos.add_argument("--registro", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "registros"),
                            help="pasta do registro de cada execução; vazio para não gravar")
    argumentos.add_argument("ensaios", nargs="*", choices=[[], *ENSAIOS, *SOZINHOS], default=[])
    opcoes = argumentos.parse_args()
    nomes = opcoes.ensaios or list(ENSAIOS)
    todos = ENSAIOS | SOZINHOS
    porta = (opcoes.porta_tcp, opcoes.porta_bancada, opcoes.porta_udp)
    inicio = datetime.datetime.now()
    versao = versao_do_repositorio()

    saida = Duplicar(sys.stdout)
    try:
        with contextlib.redirect_stdout(saida):
            print(f"# repositório no PC: {versao}")
            for nome in nomes:
                print(f"=== {nome}: {todos[nome].__doc__.splitlines()[0]}")
                if nome == "periodica_lenta" and opcoes.longo:
                    periodica_lenta(porta, 600)
                else:
                    todos[nome](porta)
    finally:  # um ensaio que falha não leva junto o registro dos que já rodaram
        if opcoes.registro:
            print("registro: " + gravar_registro(opcoes.registro, nomes, inicio, versao, saida.copia.getvalue()))


if __name__ == "__main__":
    main()
