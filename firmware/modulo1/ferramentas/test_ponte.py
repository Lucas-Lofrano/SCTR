#!/usr/bin/env python3
"""Testa a ponte.py sem a MU: uma MU falsa num pty do Linux, e a ponte rodando como processo, por UDP e TCP reais.

    python3 test_ponte.py             # os testes (cerca de 25 s)
    python3 test_ponte.py --mu-falsa  # só a MU falsa, para ensaiar o switch sem a placa: imprime o "serial" do ponte.json
"""
import json
import os
import pty
import queue
import select
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
import tty
import unittest
from unittest import mock

import receptor_telemetria

AQUI = os.path.dirname(os.path.abspath(__file__))


def pacote(sequencia, tipo="MED_PERIODICA", tamanho=0):
    """Pacote com os campos do Apêndice, na ordem da MU (versao e tipo primeiro); tamanho completa até N bytes."""
    p = {"versao": 1, "tipo": tipo}
    p.update(dict.fromkeys(sorted(receptor_telemetria.CAMPOS[tipo] - p.keys()), 0))
    p.update(sequencia=sequencia, timestampMonotonicUs=sequencia * 781, indicePrimeiraAmostra=sequencia * 3,
             pacotesDescartados=0)
    texto = json.dumps(p, separators=(",", ":")).encode()
    if tamanho:
        texto = texto[:-1] + b',"x":"' + b"x" * (tamanho - len(texto) - 7) + b'"}'
    return texto


def resposta(ident, marca=0, tipo="CFG_RESPOSTA"):
    return json.dumps({"versao": 1, "tipo": tipo, "idMU": "MU-01", "idRequisicao": ident, "resultado": "ACK",
                       "marca": marca}, separators=(",", ":")).encode()


def pedido(ident, resto=""):
    return b'{"versao":1,"tipo":"CMD","idRequisicao":%d%s}' % (ident, resto.encode())


class MuFalsa:
    """O lado da placa num pty; caminho é um link que a ponte abre como se fosse /dev/ttyACM0."""

    def __init__(self, caminho):
        self.caminho = caminho
        self.mestre, self.escravo = pty.openpty()
        tty.setraw(self.escravo)
        os.symlink(os.ttyname(self.escravo), caminho)
        self.recebidas = queue.Queue()
        self.ligada = True
        self.trava = threading.Lock()
        self.leitor = threading.Thread(target=self.ler, daemon=True)
        self.leitor.start()

    def ler(self):
        resto = b""
        while self.ligada:
            if select.select([self.mestre], [], [], 0.05)[0]:
                *linhas, resto = (resto + os.read(self.mestre, 65536)).split(b"\n")
                for linha in linhas:
                    self.recebidas.put(linha)

    def escrever(self, dados):
        with self.trava:
            while dados:
                dados = dados[os.write(self.mestre, dados):]

    def receber(self, prazo=2.0):
        return self.recebidas.get(timeout=prazo)

    def cair(self):
        """Como a USB num reinício: a porta some."""
        self.ligada = False
        self.leitor.join()
        os.remove(self.caminho)
        os.close(self.mestre)
        os.close(self.escravo)


def porta_livre(tipo=socket.SOCK_STREAM):
    with socket.socket(socket.AF_INET, tipo) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def ler_linha(conexao, prazo=2.0):
    """Uma linha do socket, byte a byte; b"" se a conexão fechou; None se nada chegou no prazo."""
    conexao.settimeout(prazo)
    linha = b""
    try:
        while not linha.endswith(b"\n"):
            byte = conexao.recv(1)
            if not byte:
                return linha
            linha += byte
    except TimeoutError:
        return None
    except ConnectionError:
        return b""
    return linha


class TestePonte(unittest.TestCase):
    def setUp(self):
        self.pasta = tempfile.TemporaryDirectory()
        self.addCleanup(self.pasta.cleanup)
        serial = os.path.join(self.pasta.name, "ttyFALSA")
        self.mu = MuFalsa(serial)
        self.udp = []
        for _ in range(2):
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 * 1024 * 1024)
            s.bind(("127.0.0.1", 0))
            s.settimeout(2)
            self.udp.append(s)
            self.addCleanup(s.close)
        self.porta_tcp, self.porta_bancada = porta_livre(), porta_livre()
        config = os.path.join(self.pasta.name, "ponte.json")
        with open(config, "w") as arquivo:
            json.dump({"serial": serial, "destinos": ["127.0.0.1:%d" % s.getsockname()[1] for s in self.udp],
                       "porta_tcp": self.porta_tcp, "porta_bancada": self.porta_bancada}, arquivo)
        self.log = os.path.join(self.pasta.name, "ponte.log")
        self.processo = subprocess.Popen([sys.executable, os.path.join(AQUI, "ponte.py"), "--config", config,
                                          "--log", self.log], stdout=subprocess.PIPE, text=True, errors="replace")
        self.saida = []
        leitor = threading.Thread(target=lambda: self.saida.extend(iter(self.processo.stdout.readline, "")), daemon=True)
        leitor.start()
        self.addCleanup(self.encerrar, leitor)
        self.esperar("aberta")

    def encerrar(self, leitor):
        self.processo.send_signal(signal.SIGINT)
        try:
            self.processo.wait(3)
        except subprocess.TimeoutExpired:
            self.processo.kill()
            self.processo.wait()
        leitor.join(2)
        self.processo.stdout.close()
        if self.mu.ligada:
            self.mu.cair()
        self.assertFalse([l for l in self.saida if "Traceback" in l], "".join(self.saida))

    def esperar(self, texto, vezes=1, prazo=3.0):
        fim = time.monotonic() + prazo
        while sum(texto in l for l in self.saida) < vezes:
            if time.monotonic() > fim:
                self.fail(f"a ponte não disse {texto!r}:\n" + "".join(self.saida))
            time.sleep(0.01)

    def conectar(self, porta):
        conexao = socket.create_connection(("127.0.0.1", porta), timeout=2)
        self.addCleanup(conexao.close)
        return conexao

    def cliente(self, esperado=1):
        conexao = self.conectar(self.porta_tcp)
        self.esperar(f":{conexao.getsockname()[1]} conectado")
        return conexao

    def descartar_primeira(self):
        self.mu.escrever(b"resto de linha pela metade\n")

    def test_telemetria_e_log(self):
        bancada = self.conectar(self.porta_bancada)
        self.esperar("conectado")
        self.assertEqual(ler_linha(self.conectar(self.porta_bancada)), b"", "2ª conexão na bancada")
        self.mu.escrever(pacote(0) + b"\n")  # primeira linha depois de abrir: descartada
        self.mu.escrever(pacote(1) + b"\r\n")
        self.mu.escrever(b"I (123) mu: oi\r\n{lixo\n{\"tipo\":\"OUTRA\"}\n{" + b"[" * 3000 + b"\n")
        segundo = pacote(2, "MED_EVENTO", 642)
        self.mu.escrever(segundo[:100])
        time.sleep(0.05)
        self.mu.escrever(segundo[100:] + b"\n" + b"y" * 5000 + b"\n" + pacote(5) + b"\n")
        for s in self.udp:
            self.assertEqual([s.recv(2048) for _ in range(3)], [pacote(1), segundo, pacote(5)])
        self.assertEqual(ler_linha(bancada), b"I (123) mu: oi\n")
        self.assertIsNone(ler_linha(bancada, 0.2), "só log vai para a bancada")
        bancada.sendall(b"nao\n{\"idRequisicao\":1}\n!estat\r\n")
        self.assertEqual(self.mu.receber(), b"!estat")
        self.esperar("linha inválida", 3)
        self.esperar("mais de 4096")
        with open(self.log, encoding="utf8", errors="replace") as arquivo:
            self.assertRegex(arquivo.read(), r"\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3} I \(123\) mu: oi")
        self.processo.send_signal(signal.SIGINT)  # o relatório final sai também ao parar
        self.esperar("perdidos pela sequência 2 (total 2)")

    def test_tcp_e_respostas(self):
        self.descartar_primeira()
        c1, c2 = self.cliente(), self.cliente()
        self.assertEqual(ler_linha(self.conectar(self.porta_tcp)), b"", "3ª conexão tinha de ser recusada")

        c1.sendall(b"!apagar_nvs\n\nlixo\n")
        self.esperar("linha do TCP descartada", 3)
        inteira = pedido(1)
        c1.sendall(inteira[:10])
        c2.sendall(pedido(2) + b"\r\n")
        self.assertEqual(self.mu.receber(), pedido(2))  # nada das descartadas, e sem o \r
        c1.sendall(inteira[10:] + b"\n")
        self.assertEqual(self.mu.receber(), inteira)
        self.mu.escrever(resposta(1) + b"\r\n" + resposta(2, tipo="CMD_RESPOSTA") + b"\n")
        self.assertEqual(ler_linha(c1), resposta(1) + b"\n")
        self.assertEqual(ler_linha(c2), resposta(2, tipo="CMD_RESPOSTA") + b"\n")

        # O mesmo id nas duas conexões: cada uma recebe a sua, na ordem de envio.
        c2.sendall(pedido(7) + b"\n")
        self.mu.receber()
        c1.sendall(pedido(7) + b"\n")
        self.mu.receber()
        self.mu.escrever(resposta(7, 1) + b"\n" + resposta(7, 2) + b"\n")
        self.assertEqual(ler_linha(c2), resposta(7, 1) + b"\n")
        self.assertEqual(ler_linha(c1), resposta(7, 2) + b"\n")

        # 1024 bytes com o \n passam inteiros; acima disso vão os primeiros 1024 e um \n, e o resto se perde.
        limite = b"{" + b"a" * 1022
        c1.sendall(limite + b"\n")
        self.assertEqual(self.mu.receber(), limite)
        c1.sendall(b"{" + b"b" * 3000)
        self.assertEqual(self.mu.receber(), b"{" + b"b" * 1023)
        c1.sendall(b"b" * 3000 + b"\n" + pedido(3) + b"\n")
        self.assertEqual(self.mu.receber(), pedido(3))
        self.mu.escrever(resposta(None, 3) + b"\n" + resposta(None, 4) + b"\n" + resposta(3) + b"\n")
        self.assertEqual([ler_linha(c1) for _ in range(3)],
                         [resposta(None, 3) + b"\n", resposta(None, 4) + b"\n", resposta(3) + b"\n"])

        # id fora da faixa ou ausente casa com a resposta de id null.
        c2.sendall(b'{"idRequisicao":-1}\n')
        self.mu.receber()
        self.mu.escrever(resposta(None, 5) + b"\n")
        self.assertEqual(ler_linha(c2), resposta(None, 5) + b"\n")

        self.mu.escrever(resposta(999) + b"\n")
        self.esperar("órfã")
        c1.sendall(pedido(5) + b"\n")
        self.mu.receber()
        self.esperar("sem resposta em 1 s")
        self.mu.escrever(resposta(5) + b"\n")
        self.esperar("órfã", 2)
        self.assertIsNone(ler_linha(c1, 0.2))
        self.assertIsNone(ler_linha(c2, 0.05))

        # Quem pediu saiu: a resposta é descartada e a vaga volta.
        c2.sendall(pedido(8) + b"\n")
        self.mu.receber()
        c2.close()
        self.esperar("saiu")
        self.mu.escrever(resposta(8) + b"\n")
        self.esperar("descartada: a conexão fechou")
        c4 = self.cliente()
        c4.sendall(pedido(9) + b"\n")
        self.mu.receber()
        self.mu.escrever(resposta(9) + b"\n")
        self.assertEqual(ler_linha(c4), resposta(9) + b"\n")

    def test_serial_cai_e_volta(self):
        self.descartar_primeira()
        c1 = self.cliente()
        bancada = self.conectar(self.porta_bancada)
        self.esperar("conectado", 2)
        self.mu.cair()
        self.esperar("serial caiu")
        c1.sendall(pedido(1) + b"\n")
        self.esperar("sem a MU")
        self.esperar("serial indisponível")
        self.mu = MuFalsa(self.mu.caminho)
        self.esperar("aberta", 2)
        self.mu.escrever(b"pela metade\n" + pacote(1) + b"\nESP-ROM: boot\n")
        self.assertEqual(self.udp[0].recv(2048), pacote(1))
        self.assertEqual(ler_linha(bancada), b"ESP-ROM: boot\n")
        c1.sendall(pedido(2) + b"\n")
        self.assertEqual(self.mu.receber(), pedido(2))  # o pedido 1 não ficou guardado
        self.mu.escrever(resposta(2) + b"\n")
        self.assertEqual(ler_linha(c1), resposta(2) + b"\n")

    def test_reinicio_sem_queda_da_porta(self):
        """No !reiniciar a porta continua aberta: o boot chega no meio do fluxo e a sequência recomeça."""
        self.descartar_primeira()
        c1 = self.cliente()
        bancada = self.conectar(self.porta_bancada)
        self.esperar("conectado", 2)
        cortada = pacote(5001, "MED_EVENTO", 642)[:200]
        self.mu.escrever(pacote(5000) + b"\n" + cortada + b"ESP-ROM:esp32c6-20220919\r\nrst:0xc (SW_CPU)\r\n" +
                         pacote(1) + b"\n" + pacote(2) + b"\n")
        self.assertEqual([self.udp[0].recv(2048) for _ in range(3)], [pacote(5000), pacote(1), pacote(2)])
        self.assertEqual(ler_linha(bancada), b"rst:0xc (SW_CPU)\n")  # a linha do ESP-ROM se perde junto com a cortada
        self.esperar("linha inválida")
        c1.sendall(pedido(1) + b"\n")
        self.assertEqual(self.mu.receber(), pedido(1))
        self.mu.escrever(resposta(1) + b"\n")
        self.assertEqual(ler_linha(c1), resposta(1) + b"\n")
        self.assertEqual(sum("aberta" in l for l in self.saida), 1)
        self.processo.send_signal(signal.SIGINT)
        self.esperar("perdidos pela sequência 0 (total 0)")

    def test_taxa_de_evento_com_carga_de_cfg(self):
        """1280 MED_EVENTO/s de 664 B por 11 s (um relatório), com 100 CFG/s de 1024 B no sentido contrário."""
        self.descartar_primeira()
        c1 = self.cliente()
        duracao, total, escritas = 11.0, 14080, 1100
        estatistica = receptor_telemetria.Estatistica()
        respostas = []
        terminou = threading.Event()

        def receber_udp():
            for _ in range(total):
                try:
                    estatistica.registrar(self.udp[0].recv(2048), time.monotonic())
                except TimeoutError:
                    break

        def mandar_cfg():
            arquivo = c1.makefile("rb")
            inicio = time.monotonic()
            for i in range(escritas):
                time.sleep(max(0, inicio + i * 0.01 - time.monotonic()))
                linha = b'{"idRequisicao":%d,"x":"' % i
                c1.sendall(linha + b"x" * (1021 - len(linha)) + b'"}\n')
                respostas.append(arquivo.readline())

        def responder():
            while not terminou.is_set():
                try:
                    linha = self.mu.receber(0.1)
                except queue.Empty:
                    continue
                self.mu.escrever(resposta(json.loads(linha)["idRequisicao"]) + b"\n")

        threads = [threading.Thread(target=f) for f in (receber_udp, mandar_cfg, responder)]
        for t in threads:
            t.start()
        inicio = time.monotonic()
        enviados = 0
        while enviados < total:
            devidos = min(total, int((time.monotonic() - inicio) * 1280) + 1)
            while enviados < devidos:
                self.mu.escrever(pacote(enviados, "MED_EVENTO", 663) + b"\n")
                enviados += 1
            time.sleep(0.0003)
        gasto = time.monotonic() - inicio
        threads[0].join()
        threads[1].join()
        terminou.set()
        threads[2].join()
        self.esperar("telemetria/s", prazo=12)
        print("\n" + "".join(l for l in self.saida if "telemetria/s" in l).rstrip())
        self.assertLess(gasto, duracao + 0.5, "a ponte não esvaziou a serial na taxa pedida")
        self.assertEqual((estatistica.pacotes, estatistica.perdidos, estatistica.invalidos),
                         ({"MED_EVENTO": total}, 0, 0))
        self.assertEqual(sum(b'"CFG_RESPOSTA"' in r for r in respostas), escritas)

    def test_exemplo_do_cliente(self):
        self.descartar_primeira()

        def responder():
            for _ in range(3):
                p = json.loads(self.mu.receber(5))
                self.mu.escrever(resposta(p["idRequisicao"], tipo=p["tipo"].split("_")[0] + "_RESPOSTA") + b"\n")

        t = threading.Thread(target=responder)
        t.start()
        saida = subprocess.run([sys.executable, os.path.join(AQUI, "receptor_telemetria.py"), "exemplo", "127.0.0.1",
                                "--porta", str(self.porta_tcp)], capture_output=True, text=True, timeout=15).stdout
        t.join()
        self.assertEqual(saida.count('"resultado":"ACK"'), 3, saida)


def mu_falsa():
    """MED_PERIODICA a cada 50 ms, um log por segundo e ACK para toda linha JSON recebida, até Ctrl-C."""
    caminho = os.path.join(tempfile.mkdtemp(), "ttyFALSA")
    mu = MuFalsa(caminho)
    print(f'MU falsa pronta. No ponte.json: "serial": "{caminho}"', flush=True)
    sequencia = 0
    try:
        while True:
            mu.escrever(pacote(sequencia) + b"\n")
            if sequencia % 20 == 0:
                mu.escrever(b"I (%d) mu: MU falsa\n" % (sequencia * 50))
            sequencia += 1
            while not mu.recebidas.empty():
                linha = mu.recebidas.get()
                print("recebido:", linha[:200].decode("utf8", "replace"), flush=True)
                if linha.startswith(b"{"):
                    try:
                        p = json.loads(linha)
                        ident, tipo = p.get("idRequisicao"), str(p.get("tipo")).split("_")[0]
                    except ValueError:
                        ident, tipo = None, "CMD"
                    mu.escrever(resposta(ident, tipo=tipo + "_RESPOSTA") + b"\n")
            time.sleep(0.05)
    except KeyboardInterrupt:
        mu.cair()


class TesteHotspot(unittest.TestCase):
    """O bloco "hotspot" do ponte.json, com um nmcli falso no PATH."""

    def setUp(self):
        pasta = tempfile.TemporaryDirectory()
        self.addCleanup(pasta.cleanup)
        nmcli = os.path.join(pasta.name, "nmcli")
        self.argumentos = nmcli + ".argumentos"
        with open(nmcli, "w") as arquivo:
            arquivo.write('#!/bin/sh\n'
                          'echo "$@" > "$0.argumentos"\n'
                          'if [ "$6" = sumiu ]; then echo "Erro: rede sumiu nao encontrada." >&2; exit 10; fi\n'
                          'echo "Dispositivo wlp0 ativado com sucesso."\n')
        os.chmod(nmcli, 0o755)
        caminho = mock.patch.dict(os.environ, {"PATH": pasta.name + os.pathsep + os.environ["PATH"]})
        caminho.start()
        self.addCleanup(caminho.stop)
        import ponte
        self.ponte = ponte

    def test_conecta_com_senha(self):
        self.assertEqual(self.ponte.conectar_hotspot({"ssid": "Celular", "senha": "s3nha"}),
                         "Dispositivo wlp0 ativado com sucesso.")
        with open(self.argumentos) as arquivo:
            self.assertEqual(arquivo.read().split(), "--wait 30 device wifi connect Celular password s3nha".split())

    def test_rede_aberta_e_falha(self):
        self.ponte.conectar_hotspot({"ssid": "Aberta"})
        with open(self.argumentos) as arquivo:
            self.assertNotIn("password", arquivo.read())
        with self.assertRaisesRegex(SystemExit, "não entrou no hotspot 'sumiu': Erro: rede sumiu"):
            self.ponte.conectar_hotspot({"ssid": "sumiu", "senha": "x"})

    def test_ip_local(self):
        self.assertEqual(self.ponte.ip_local_para(("127.0.0.1", 5001)), "127.0.0.1")


class TesteCamposModulo2(unittest.TestCase):
    """"campos_modulo2" no ponte.json: id, ts em µs e current (maior fase) no fim do pacote, sem tirar nada."""

    def conferir(self, linha, esperado):
        import ponte
        original = json.loads(linha)
        novo = json.loads(ponte.com_campos_modulo2(linha, 3))
        self.assertEqual({k: novo[k] for k in esperado}, esperado)
        self.assertEqual({k: novo[k] for k in original}, original)

    def test_periodica(self):
        linha = (b'{"versao":1,"tipo":"MED_PERIODICA","idMU":"MU-01","sequencia":7,"timestampMonotonicUs":123456789,'
                 b'"estado":"NORMAL","janelaRms":64,"rmsA":2.310,"rmsB":2.280,"rmsC":2.350,"iref":{"A":2.305}}')
        self.conferir(linha, {"id": 3, "ts": 123456789, "current": 2.35})

    def test_periodica_em_erro(self):
        linha = (b'{"versao":1,"tipo":"MED_PERIODICA","idMU":"MU-01","sequencia":7,"timestampMonotonicUs":999,'
                 b'"estado":"ERRO","janelaRms":64,"rmsA":null,"rmsB":null,"rmsC":null,"iref":{"A":null}}')
        self.conferir(linha, {"id": 3, "ts": 999, "current": None})

    def test_evento(self):
        linha = (b'{"versao":1,"tipo":"MED_EVENTO","idMU":"MU-01","sequencia":8,"timestampMonotonicUs":123457570,'
                 b'"rmsRapido":{"A":5.870,"B":2.290,"C":2.340},"rmsJanela":{"A":4.120,"B":2.285,"C":-0.5},'
                 b'"pacotesDescartados":0}')
        self.conferir(linha, {"id": 3, "ts": 123457570, "current": 4.12, "rmsA": 4.12, "rmsB": 2.285, "rmsC": -0.5})


class TesteBroadcast(unittest.TestCase):
    def test_destino_broadcast(self):
        """Destino no broadcast da sub-rede (127.255.255.255 no loopback): sem SO_BROADCAST o Linux recusa (EACCES)."""
        import ponte
        receptor = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.addCleanup(receptor.close)
        receptor.bind(("0.0.0.0", 0))
        receptor.settimeout(2)
        with tempfile.TemporaryDirectory() as pasta:
            destino = "127.255.255.255:%d" % receptor.getsockname()[1]
            p = ponte.Ponte({"serial": "/dev/naoexiste", "destinos": [destino]}, os.path.join(pasta, "ponte.log"))
            self.assertEqual(ponte.ip_local_para(("127.255.255.255", 5000)), "127.0.0.1")
            p.linha_da_mu(pacote(1), time.monotonic())
            self.assertEqual(json.loads(receptor.recv(2000))["sequencia"], 1)
            self.assertFalse([k for k in p.contagem if k.startswith("erro UDP")])
            p.arquivo.close()


class TesteDizimarEvento(unittest.TestCase):
    """"dizimar_evento": o destino listado recebe o 1º MED_EVENTO de cada evento e 1 a cada N; os outros, tudo."""

    def setUp(self):
        import ponte
        self.ponte = ponte
        self.receptores = []
        for _ in range(2):
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.bind(("127.0.0.1", 0))
            s.settimeout(0.2)
            self.addCleanup(s.close)
            self.receptores.append(s)
        self.destinos = ["127.0.0.1:%d" % s.getsockname()[1] for s in self.receptores]
        self.pasta = tempfile.TemporaryDirectory()
        self.addCleanup(self.pasta.cleanup)

    def criar(self, dizimar):
        p = self.ponte.Ponte({"serial": "/dev/naoexiste", "destinos": self.destinos, "dizimar_evento": dizimar},
                             os.path.join(self.pasta.name, "ponte.log"))
        self.addCleanup(p.arquivo.close)
        return p

    def recebidos(self, receptor):
        sequencias = []
        while True:
            try:
                sequencias.append(json.loads(receptor.recv(2048))["sequencia"])
            except TimeoutError:
                return sequencias

    def test_dizima_so_o_destino_listado(self):
        p = self.criar({self.destinos[1]: 4})
        # NORMAL, evento de 10 quadros, NORMAL, evento de 3 quadros.
        tipos = ["MED_PERIODICA"] * 2 + ["MED_EVENTO"] * 10 + ["MED_PERIODICA"] + ["MED_EVENTO"] * 3
        for sequencia, tipo in enumerate(tipos):
            p.linha_da_mu(pacote(sequencia, tipo), time.monotonic())
        self.assertEqual(self.recebidos(self.receptores[0]), list(range(len(tipos))))
        # 1º evento: sequências 2..11 → 2, 6, 10; a periódica 12 recomeça a contagem; 2º evento: 13..15 → 13.
        self.assertEqual(self.recebidos(self.receptores[1]), [0, 1, 2, 6, 10, 12, 13])
        self.assertEqual(p.contagem["dizimados para " + self.destinos[1]], 13 - 4)  # 13 MED_EVENTO, 4 enviados
        self.assertEqual(p.contagem["telemetria"], len(tipos))
        self.assertEqual(p.perdidos, 0, "a sequência da ponte conta a USB, não o que ela deixou de mandar")

    def test_sem_dizimar_e_n_1(self):
        p = self.criar({self.destinos[1]: 1})
        for sequencia in range(5):
            p.linha_da_mu(pacote(sequencia, "MED_EVENTO"), time.monotonic())
        for receptor in self.receptores:
            self.assertEqual(self.recebidos(receptor), list(range(5)))

    def test_primeiro_destino_dizimado_com_aviso(self):
        p = self.criar({self.destinos[0]: 4})
        p.fila_log.join()
        for sequencia in range(6):
            p.linha_da_mu(pacote(sequencia, "MED_EVENTO"), time.monotonic())
        self.assertEqual(self.recebidos(self.receptores[0]), [0, 4])
        self.assertEqual(self.recebidos(self.receptores[1]), list(range(6)))
        with open(os.path.join(self.pasta.name, "ponte.log"), encoding="utf8") as arquivo:
            self.assertIn("o 1º destino (Módulo 2) recebe 1 MED_EVENTO a cada 4", arquivo.read())

    def test_configuracao_invalida(self):
        with self.assertRaisesRegex(ValueError, "não está em destinos"):
            self.criar({"127.0.0.1:1": 4})
        for n in (0, -2, 3.0, "32", True):
            with self.assertRaisesRegex(ValueError, "inteiro >= 1"):
                self.criar({self.destinos[1]: n})


if __name__ == "__main__":
    if sys.argv[1:] == ["--mu-falsa"]:
        mu_falsa()
    else:
        unittest.main(verbosity=2)
