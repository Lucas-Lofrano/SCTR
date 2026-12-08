#!/usr/bin/env python3
"""Ponte entre a MU (USB) e o switch dos outros módulos, conforme docs/interface_serial.md.

    python3 ponte.py [--config ponte.json] [--log arquivo]

Telemetria da MU vai por UDP a cada destino do arquivo; o TCP 5000 repassa CMD e CFG_ESCRITA e devolve cada resposta à
conexão que pediu; as linhas de log vão para a tela, para o arquivo e para a porta de bancada (só em 127.0.0.1).
Com o bloco "hotspot" no ponte.json, o notebook entra primeiro no hotspot Wi-Fi, pelo NetworkManager; a MU segue na USB.
Com "dizimar_evento", os destinos listados nele recebem só uma parte dos MED_EVENTO (ver Ponte.__init__).
"""
import argparse
import collections
import datetime
import errno
import ipaddress
import json
import os
import queue
import re
import socket
import subprocess
import sys
import termios
import threading
import time

import serial

LINHA_TCP_MAX = 1024      # RI-08, contando o \n
LINHA_MU_MAX = 4096       # sem \n: descartada (contrato §3)
PRAZO_RESPOSTA_S = 1.0    # contrato §4
RELATORIO_S = 10.0
ERROS_SERIAL = (serial.SerialException, OSError, termios.error)
SEQUENCIA = re.compile(rb'"sequencia":(\d+)')
DESCARTADOS = re.compile(rb'"pacotesDescartados":(\d+)')
TIMESTAMP = re.compile(rb'"timestampMonotonicUs":(\d+)')
RMS_PERIODICA = re.compile(rb'"rmsA":([^,]+),"rmsB":([^,]+),"rmsC":([^,]+),')
RMS_JANELA = re.compile(rb'"rmsJanela":\{"A":([^,]+),"B":([^,]+),"C":([^}]+)\}')


def id_requisicao(linha):
    """A mesma regra da MU: inteiro de 0 a 2**32-1; nos outros casos, None."""
    try:
        valor = json.loads(linha.decode("utf8", "replace"))["idRequisicao"]
    except (ValueError, KeyError, TypeError, RecursionError):
        return None
    if type(valor) not in (int, float) or not 0 <= valor <= 0xFFFFFFFF or valor != int(valor):
        return None
    return int(valor)


def linhas_do_cliente(conexao):
    """(linha sem \\n, truncada) de um socket. Acima de 1024 bytes: os primeiros 1024, e o resto até o \\n se perde."""
    buffer = b""
    cortando = False
    while True:
        try:
            dados = conexao.recv(4096)
        except OSError:
            return
        if not dados:
            return
        buffer += dados
        while b"\n" in buffer:
            linha, buffer = buffer.split(b"\n", 1)
            if cortando:
                cortando = False
                continue
            linha = linha.removesuffix(b"\r")
            yield linha[:LINHA_TCP_MAX], len(linha) >= LINHA_TCP_MAX
        if cortando:
            buffer = b""
        elif len(buffer.removesuffix(b"\r")) >= LINHA_TCP_MAX:
            yield buffer[:LINHA_TCP_MAX], True
            buffer = b""
            cortando = True


def abrir_porta(caminho):
    """Abre a USB da MU sem reiniciá-la (contrato §1).

    O kernel levanta DTR e RTS no open; depois é preciso baixar RTS e só então DTR, porque DTR=0 com RTS=1 é o pedido de
    reinício da USB Serial/JTAG. Pôr os dois em falso antes do open passa por esse estado e reinicia a MU.
    """
    porta = serial.Serial()
    porta.port = caminho
    porta.baudrate = 115200  # sem efeito na USB Serial/JTAG
    porta.timeout = 0.1
    porta.write_timeout = 1
    porta.exclusive = True
    porta.open()
    try:
        porta.rts = False
        porta.dtr = False
    except OSError as erro:
        if erro.errno not in (errno.EINVAL, errno.ENOTTY):  # o pty de test_ponte.py não tem essas linhas
            porta.close()
            raise
    return porta


def conectar_hotspot(hotspot):
    """Liga o notebook ao hotspot {"ssid": ..., "senha": ...} do ponte.json pelo nmcli; devolve a mensagem dele.

    Se já estiver ligado, o nmcli só reativa a conexão. O IP vem do DHCP do hotspot: a ponte o mostra ao subir.
    """
    comando = ["nmcli", "--wait", "30", "device", "wifi", "connect", hotspot["ssid"]]
    if hotspot.get("senha"):
        comando += ["password", hotspot["senha"]]
    try:
        feito = subprocess.run(comando, capture_output=True, text=True)
    except OSError as erro:
        raise SystemExit(f"ponte: sem o nmcli para entrar no hotspot {hotspot['ssid']!r}: {erro}")
    if feito.returncode != 0:
        raise SystemExit(f"ponte: não entrou no hotspot {hotspot['ssid']!r}: "
                         f"{(feito.stderr or feito.stdout).strip()}")
    return feito.stdout.strip()


def ip_local_para(destino):
    """O IP do notebook na interface que leva a (ip, porta); o connect de UDP não envia nada."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as conexao:
        conexao.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        try:
            conexao.connect(destino)
        except OSError as erro:
            return f"sem rota ({erro.strerror})"
        return conexao.getsockname()[0]


def com_campos_modulo2(linha, ident):
    """Acrescenta no fim do pacote os campos que o Módulo 2 lê, sem tirar os do contrato (só para teste).

    Pelo parser do Módulo 2 (felipeft2/sctr, branch feature, 9401092, com o tempo em µs): "id" (inteiro), "ts" em µs (o
    próprio timestampMonotonicUs) e "current", a maior das três fases (null em ERRO, e o Módulo 2 recusa). No
    MED_EVENTO entram também "rmsA".."rmsC", cópia do rmsJanela, que a MED_PERIODICA já tem.
    """
    extra = b',"id":%d,"ts":%s' % (ident, TIMESTAMP.search(linha)[1])
    rms = RMS_PERIODICA.search(linha)
    if rms is None:
        rms = RMS_JANELA.search(linha)
        if rms:
            extra += b',"rmsA":%s,"rmsB":%s,"rmsC":%s' % rms.groups()
    if rms and b"null" not in rms.groups():
        extra += b',"current":%.3f' % max(float(valor) for valor in rms.groups())
    else:
        extra += b',"current":null'
    return linha[:-1] + extra + b"}"


def enviar_sem_bloquear(conexao, dados):
    """Um cliente que não lê não pode atrasar a telemetria: em vez de esperar por ele, a conexão é derrubada."""
    try:
        if conexao.send(dados, socket.MSG_DONTWAIT) == len(dados):
            return True
    except OSError:
        pass
    try:
        conexao.shutdown(socket.SHUT_RDWR)
    except OSError:
        pass
    return False


class Ponte:
    def __init__(self, config, caminho_log):
        self.caminho_serial = config["serial"]
        self.id_modulo2 = (config.get("campos_modulo2") or {}).get("id")
        self.porta = None
        self.trava_serial = threading.Lock()  # escrita, abertura e fechamento: linhas de dois clientes não se misturam
        self.pendentes = collections.deque()  # (conexão, idRequisicao, hora), na ordem de envio à MU
        self.trava_pendentes = threading.Lock()
        self.bancada = None
        self.clientes = 0

        # Um socket por destino: um destino desligado enche só o próprio buffer e não segura os outros.
        self.udp = []
        for texto in config["destinos"]:
            ip, porta = texto.rsplit(":", 1)
            ipaddress.IPv4Address(ip)  # só IP literal: um nome faria consulta DNS a cada pacote
            conexao = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            conexao.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)  # destino pode ser o broadcast da sub-rede
            conexao.setblocking(False)
            self.udp.append((conexao, (ip, int(porta))))
        if not self.udp:
            raise ValueError("ponte.json sem destinos: o Módulo 2 é obrigatório")

        # "dizimar_evento": {"IP:porta": N}: a esse destino vão o 1º MED_EVENTO de cada evento e depois 1 a cada N.
        # É para um enlace que não aguenta 1280 pacotes/s (o hotspot do celular); a MED_PERIODICA vai inteira.
        # Vale também para o 1º destino (Módulo 2, decisão do usuário em 07/12/2026), com um aviso ao subir.
        dizimar = config.get("dizimar_evento") or {}
        for texto, n in dizimar.items():
            if texto not in config["destinos"]:
                raise ValueError(f"dizimar_evento: {texto!r} não está em destinos")
            if type(n) is not int or n < 1:
                raise ValueError(f"dizimar_evento: {texto!r} precisa de um inteiro >= 1, veio {n!r}")
        self.dizimar = [dizimar.get(texto, 1) for texto in config["destinos"]]
        self.eventos_seguidos = [0] * len(self.udp)  # MED_EVENTO desde a última MED_PERIODICA, por destino

        self.avisado = {}  # hora do último aviso de cada tipo que se repete numa rajada
        self.fila_log = queue.Queue()  # tela e arquivo ficam em outra thread, para não atrasar a telemetria
        self.arquivo = open(caminho_log, "ab")
        threading.Thread(target=self.escrever_log, daemon=True).start()
        if self.dizimar[0] > 1:
            self.avisar(f"atenção: o 1º destino (Módulo 2) recebe 1 MED_EVENTO a cada {self.dizimar[0]}; depois do 1º de "
                        f"cada evento, a proteção vê um ponto a cada {self.dizimar[0] * 0.78125:.2f} ms")

        self.sequencia = None
        self.descartados_mu = 0
        self.perdidos = 0
        self.maximo_total = 0.0
        self.zerar_janela()

    def zerar_janela(self):
        self.inicio_janela = time.monotonic()
        self.contagem = collections.Counter()
        self.latencia_soma = 0.0
        self.latencia_max = 0.0

    # Log

    def avisar(self, texto):
        self.fila_log.put((datetime.datetime.now(), ("ponte: " + texto).encode(), False))

    def avisar_repetido(self, tipo, texto):
        """Numa rajada, no máximo um aviso de cada tipo por segundo; o total sai no relatório."""
        agora = time.monotonic()
        if agora - self.avisado.get(tipo, 0.0) >= 1.0:
            self.avisado[tipo] = agora
            self.avisar(texto)

    def escrever_log(self):
        while True:
            hora, linha, da_mu = self.fila_log.get()
            carimbada = f"{hora:%Y-%m-%d %H:%M:%S}.{hora.microsecond // 1000:03d} ".encode() + linha + b"\n"
            self.arquivo.write(carimbada)
            self.arquivo.flush()
            try:
                sys.stdout.buffer.write(carimbada)
                sys.stdout.buffer.flush()
            except OSError:
                pass
            bancada = self.bancada
            if da_mu and bancada is not None:
                enviar_sem_bloquear(bancada, linha + b"\n")
            self.fila_log.task_done()

    # MU -> ponte

    def linha_da_mu(self, linha, lida_em):
        if not linha.startswith(b"{"):
            self.contagem["log"] += 1
            self.fila_log.put((datetime.datetime.now(), linha, True))
            return
        # Sem o '}' no fim, a linha foi cortada por um pânico ou reinício: não vai para o switch (contrato §2).
        if b'"tipo":"MED_' in linha[:40] and linha.endswith(b"}"):
            if self.id_modulo2 is not None:
                linha = com_campos_modulo2(linha, self.id_modulo2)
            evento = b'"tipo":"MED_EVENTO"' in linha[:40]
            for i, (conexao, destino) in enumerate(self.udp):
                if self.dizimar[i] > 1:
                    if not evento:
                        self.eventos_seguidos[i] = 0
                    else:
                        pular = self.eventos_seguidos[i] % self.dizimar[i] != 0
                        self.eventos_seguidos[i] += 1
                        if pular:
                            self.contagem["dizimados para %s:%d" % destino] += 1
                            continue
                try:
                    conexao.sendto(linha, destino)
                except OSError:
                    self.contagem["erro UDP " + destino[0]] += 1
            latencia = time.monotonic() - lida_em  # até depois do último sendto
            self.contagem["telemetria"] += 1
            self.latencia_soma += latencia
            self.latencia_max = max(self.latencia_max, latencia)
            self.contagem["acima de 1 ms"] += latencia > 0.001
            self.contar_sequencia(linha)
            return
        try:
            pacote = json.loads(linha)
            tipo = pacote["tipo"]
            ident = pacote.get("idRequisicao")
        except (ValueError, KeyError, TypeError, RecursionError):
            tipo = None
        if tipo not in ("CMD_RESPOSTA", "CFG_RESPOSTA"):
            self.contagem["inválidas"] += 1
            self.avisar("linha inválida da MU: " + linha[:200].decode("utf8", "replace"))
            return
        self.entregar_resposta(linha, ident)

    def contar_sequencia(self, linha):
        achado = SEQUENCIA.search(linha)
        if achado:
            sequencia = int(achado[1])
            # Sequência menor que a anterior é reinício da MU, não perda.
            if self.sequencia is not None and sequencia > self.sequencia + 1:
                self.perdidos += sequencia - self.sequencia - 1
                self.contagem["perdidos"] += sequencia - self.sequencia - 1
            self.sequencia = sequencia
        achado = DESCARTADOS.search(linha)
        if achado:
            self.descartados_mu = int(achado[1])

    def entregar_resposta(self, linha, ident):
        with self.trava_pendentes:
            for i, (conexao, esperado, _) in enumerate(self.pendentes):
                if esperado == ident:
                    del self.pendentes[i]
                    break
            else:
                conexao = None
        if conexao is None:
            self.contagem["órfãs"] += 1
            self.avisar_repetido("órfã", "resposta órfã: " + linha[:200].decode("utf8", "replace"))
        elif enviar_sem_bloquear(conexao, linha + b"\n"):
            self.contagem["respostas"] += 1
        else:
            self.contagem["sem destino"] += 1
            self.avisar_repetido("fechou", f"resposta ao id {ident} descartada: a conexão fechou")

    def expirar_pendentes(self):
        vencidos = []
        limite = time.monotonic() - PRAZO_RESPOSTA_S
        with self.trava_pendentes:
            while self.pendentes and self.pendentes[0][2] < limite:
                vencidos.append(self.pendentes.popleft()[1])
        if vencidos:
            self.contagem["sem resposta"] += len(vencidos)
            self.avisar_repetido("vencidas", f"{len(vencidos)} linha(s) sem resposta em {PRAZO_RESPOSTA_S:g} s; "
                                             f"ids: {vencidos[:10]}")

    def relatar(self):
        c = self.contagem
        duracao = time.monotonic() - self.inicio_janela
        n = c["telemetria"]
        self.maximo_total = max(self.maximo_total, self.latencia_max)
        extras = "".join(f", {nome} {valor}" for nome, valor in sorted(c.items())
                         if valor and nome not in ("telemetria", "log", "perdidos", "acima de 1 ms"))
        self.avisar(f"{duracao:.1f} s: {n / duracao:.1f} telemetria/s, {c['log'] / duracao:.1f} log/s; "
                    f"perdidos pela sequência {c['perdidos']} (total {self.perdidos}), pacotesDescartados na MU "
                    f"{self.descartados_mu}; serial->sendto média {self.latencia_soma / max(n, 1) * 1e6:.0f} us, "
                    f"máx {self.latencia_max * 1e6:.0f} us (desde o início {self.maximo_total * 1e6:.0f} us), "
                    f"acima de 1 ms {c['acima de 1 ms']}; clientes TCP {self.clientes}{extras}")
        self.zerar_janela()

    def linha_longa(self):
        self.contagem["longas"] += 1
        self.avisar(f"linha da MU com mais de {LINHA_MU_MAX} bytes descartada")

    # Serial

    def abrir_serial(self):
        porta = abrir_porta(self.caminho_serial)
        with self.trava_serial:
            self.porta = porta

    def fechar_serial(self):
        with self.trava_serial:
            porta, self.porta = self.porta, None
            try:
                porta.close()
            except ERROS_SERIAL:
                pass

    def rodar(self):
        """Laço principal: lê a serial, reabre quando ela cai e imprime o relatório a cada 10 s."""
        resto = b""
        descartar = True
        avisou = False
        while True:
            if self.porta is None:
                try:
                    self.abrir_serial()
                    self.avisar(f"serial {self.caminho_serial} aberta")
                    resto, descartar, avisou = b"", True, False  # a 1ª linha pode estar pela metade
                except ERROS_SERIAL as erro:
                    if not avisou:
                        self.avisar(f"serial indisponível, tentando de novo: {erro}")
                        avisou = True
                    time.sleep(0.1)
            else:
                try:
                    # in_waiting ou 1: devolve o que já chegou, sem esperar encher um bloco.
                    dados = self.porta.read(self.porta.in_waiting or 1)
                except ERROS_SERIAL as erro:
                    self.avisar(f"serial caiu: {erro}")
                    self.fechar_serial()
                else:
                    lida_em = time.monotonic()
                    resto += dados
                    if b"\n" in dados:
                        *linhas, resto = resto.split(b"\n")
                        for linha in linhas:
                            if descartar:
                                descartar = False
                            elif len(linha) > LINHA_MU_MAX:
                                self.linha_longa()
                            else:
                                self.linha_da_mu(linha.removesuffix(b"\r"), lida_em)
                    if len(resto) > LINHA_MU_MAX:
                        if not descartar:
                            self.linha_longa()
                        resto, descartar = b"", True  # o que falta dela, até o \n, também sai
            self.expirar_pendentes()
            if time.monotonic() - self.inicio_janela >= RELATORIO_S:
                self.relatar()

    # Ponte -> MU

    def enviar_a_mu(self, linha, conexao=None, ident=None):
        with self.trava_serial:
            if self.porta is None:
                self.avisar("linha descartada, sem a MU: " + linha[:100].decode("utf8", "replace"))
                return
            if conexao is not None:  # antes de escrever: a resposta pode chegar logo
                with self.trava_pendentes:
                    self.pendentes.append((conexao, ident, time.monotonic()))
            try:
                self.porta.write(linha + b"\n")
            except ERROS_SERIAL as erro:
                self.avisar(f"escrita na serial falhou: {erro}")

    def atender_cliente(self, conexao):
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        # RI-08 (DEC-45): keepalive de 60 s, 3 sondas a cada 10 s.
        conexao.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPIDLE, 60)
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPINTVL, 10)
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPCNT, 3)
        self.clientes += 1
        try:
            for linha, truncada in linhas_do_cliente(conexao):
                if linha.startswith(b"{"):
                    self.enviar_a_mu(linha, conexao, None if truncada else id_requisicao(linha))
                else:  # inclui '!', que não vem do switch (CS-01)
                    self.avisar("linha do TCP descartada: " + repr(linha[:100]))
        finally:
            self.clientes -= 1

    def atender_bancada(self, conexao):
        self.bancada = conexao
        try:
            for linha, _ in linhas_do_cliente(conexao):
                if linha.startswith(b"!"):
                    self.enviar_a_mu(linha)
                else:
                    self.avisar("linha da bancada descartada: " + repr(linha[:100]))
        finally:
            self.bancada = None

    def escutar(self, endereco, porta, maximo, atender):
        servidor = socket.create_server((endereco, porta))
        vagas = threading.Semaphore(maximo)

        def atender_e_liberar(conexao, origem):
            with conexao:
                atender(conexao)
            vagas.release()
            self.avisar(f"porta {porta}: {origem} saiu")

        def aceitar():
            while True:
                conexao, (ip, porta_origem) = servidor.accept()
                origem = f"{ip}:{porta_origem}"
                if not vagas.acquire(blocking=False):
                    conexao.close()
                    self.avisar(f"porta {porta}: {origem} recusado, já há {maximo} conexão(ões)")
                    continue
                self.avisar(f"porta {porta}: {origem} conectado")
                threading.Thread(target=atender_e_liberar, args=(conexao, origem), daemon=True).start()

        threading.Thread(target=aceitar, daemon=True).start()


def main():
    argumentos = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    argumentos.add_argument("--config", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "ponte.json"))
    argumentos.add_argument("--log", default=f"ponte_{datetime.datetime.now():%Y%m%d_%H%M%S}.log")
    opcoes = argumentos.parse_args()
    with open(opcoes.config, encoding="utf8") as arquivo:
        config = json.load(arquivo)
    hotspot = config.get("hotspot")
    mensagem_hotspot = conectar_hotspot(hotspot) if hotspot else None

    ponte = Ponte(config, opcoes.log)
    if hotspot:
        ips = ", ".join(f"{ip}:{porta} via {ip_local_para((ip, porta))}" for _, (ip, porta) in ponte.udp)
        ponte.avisar(f"hotspot {hotspot['ssid']!r}: {mensagem_hotspot}; IP do notebook para cada destino: {ips}")
    porta_tcp = config.get("porta_tcp", 5000)
    porta_bancada = config.get("porta_bancada", 5002)
    ponte.escutar("0.0.0.0", porta_tcp, 2, ponte.atender_cliente)
    ponte.escutar("127.0.0.1", porta_bancada, 1, ponte.atender_bancada)
    destinos = ", ".join(texto + (f" (1 MED_EVENTO a cada {n})" if n > 1 else "")
                         for texto, n in zip(config["destinos"], ponte.dizimar))
    ponte.avisar(f"UDP para {destinos}; TCP {porta_tcp}; bancada 127.0.0.1:{porta_bancada}; log em {opcoes.log}")
    try:
        ponte.rodar()
    except KeyboardInterrupt:
        ponte.relatar()
        ponte.fila_log.join()


if __name__ == "__main__":
    main()
