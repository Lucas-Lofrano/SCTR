#!/usr/bin/env python3
"""Faz o papel dos outros módulos num PC do switch (ou no próprio notebook); a MU é vista através da ponte (ponte.py).
Verificação do TR-01: RD-06, VT-04, VT-05, VT-08, VT-12.

Só usa a biblioteca padrão. Registra a telemetria, confere o formato e calcula as estatísticas usando apenas os campos
dos pacotes e a hora de chegada:

    python3 receptor_telemetria.py escutar [--porta 5001] [--segundos 60] [--log pacotes.jsonl]

E envia comandos e configuração pelo TCP 5000 do notebook da ponte, mostrando a resposta e o tempo até ela:

    python3 receptor_telemetria.py enviar IP_DO_NOTEBOOK '{"versao":1,"tipo":"CMD",...}'
    python3 receptor_telemetria.py exemplo IP_DO_NOTEBOOK [--versao 1]

O exemplo manda uma CFG_ESCRITA (tNormalMs = 50), liga o degrau, espera 1 s e desliga. Se a MU já tiver uma versão de
configuração maior, a CFG_ESCRITA volta com NACK VERSAO_ANTIGA: passe --versao.
"""
import argparse
import json
import socket
import statistics
import sys
import time

CAMPOS_COMUNS = {"versao", "tipo", "idMU", "sequencia", "timestampMonotonicUs"}
CAMPOS = {
    "MED_PERIODICA": CAMPOS_COMUNS | {"estado", "janelaRms", "rmsA", "rmsB", "rmsC", "iref", "saturado", "versaoConfig",
                                      "pacotesDescartados", "causaErro", "causaReinicio"},
    "MED_EVENTO": CAMPOS_COMUNS | {"estado", "fasesDisparadas", "fasesAtivas", "rmsRapido", "janelaRms", "rmsJanela",
                                   "iref", "limiar", "periodoNominalUs", "indicePrimeiraAmostra", "amostras", "saturado",
                                   "versaoConfig", "pacotesDescartados"},
}
LIMITE_INTERVALO_US = {"MED_PERIODICA": 100000, "MED_EVENTO": 1000}


class Estatistica:
    """Intervalos por tipo de pacote, e perdas pela sequência comum aos dois tipos (RD-06, RA-03)."""

    def __init__(self):
        self.pacotes = {}
        self.chegadas = {}
        self.timestamps = {}
        self.ultimo_tipo = None
        self.sequencia = None
        self.timestamp = None
        self.indice = None
        self.lacunas_sequencia = 0
        self.perdidos = 0
        self.retrocessos = 0
        self.reinicios = 0
        self.timestamps_repetidos = 0
        self.lacunas_amostra = 0
        self.invalidos = 0
        self.descartados = 0
        self.maior_tamanho = 0
        self.problemas = {}

    def registrar(self, dados, agora):
        self.maior_tamanho = max(self.maior_tamanho, len(dados))
        try:
            pacote = json.loads(dados)
            tipo = pacote["tipo"]
            faltando = CAMPOS[tipo] - pacote.keys()
        except (ValueError, KeyError, TypeError) as erro:
            self.invalidos += 1
            self.problemas[repr(erro)[:80]] = dados[:120]
            return
        if faltando:
            self.invalidos += 1
            self.problemas[f"{tipo} sem {sorted(faltando)}"] = dados[:120]
            return

        self.pacotes[tipo] = self.pacotes.get(tipo, 0) + 1
        self.descartados = pacote["pacotesDescartados"]

        # Relógio da MU mais de 100 ms para trás: ela reiniciou, e a sequência e o relógio recomeçam. Um pacote atrasado
        # na rede volta só alguns ms; o primeiro pacote depois do boot sai aos ~0,43 s.
        if self.timestamp is not None and pacote["timestampMonotonicUs"] < self.timestamp - 100000:
            self.reinicios += 1
            self.ultimo_tipo = self.sequencia = self.timestamp = self.indice = None

        # RD-04 e RD-05 valem dentro de uma sequência do mesmo tipo: trocar de tipo recomeça o intervalo.
        if self.ultimo_tipo == tipo:
            self.chegadas.setdefault(tipo, []).append(agora - self._ultima_chegada)
            self.timestamps.setdefault(tipo, []).append(pacote["timestampMonotonicUs"] - self.timestamp)
        self.ultimo_tipo = tipo
        self._ultima_chegada = agora

        sequencia = pacote["sequencia"]
        if self.sequencia is None or sequencia > self.sequencia:
            if self.sequencia is not None and sequencia != self.sequencia + 1:
                self.lacunas_sequencia += 1
                self.perdidos += sequencia - self.sequencia - 1
            self.sequencia = sequencia
        else:
            # Fora de ordem: o pacote tinha sido contado como perdido e só atrasou.
            self.retrocessos += 1
            self.perdidos -= 1

        if self.timestamp is not None and pacote["timestampMonotonicUs"] <= self.timestamp:
            self.timestamps_repetidos += 1
        self.timestamp = pacote["timestampMonotonicUs"]

        # RI-11: os índices de amostra são contínuos entre pacotes consecutivos do mesmo evento.
        if tipo == "MED_EVENTO":
            indice = pacote["indicePrimeiraAmostra"]
            if self.indice is not None and indice != self.indice + 3:
                self.lacunas_amostra += 1
            self.indice = indice
        else:
            self.indice = None

    def relatorio(self):
        print(f"pacotes: {self.pacotes}; maior {self.maior_tamanho} bytes (RI-11: 1472)")
        for tipo in sorted(self.chegadas):
            for nome, valores_us in (("chegada", [c * 1e6 for c in self.chegadas[tipo]]),
                                     ("timestamp", self.timestamps[tipo])):
                print(f"{tipo} por {nome}: n={len(valores_us)} min={min(valores_us):.0f} max={max(valores_us):.0f} "
                      f"desvio={statistics.pstdev(valores_us):.0f} us (limite do enfileiramento: "
                      f"{LIMITE_INTERVALO_US[tipo]} us)")
        print(f"sequência: {self.lacunas_sequencia} lacunas, {self.perdidos} pacotes faltando, {self.retrocessos} "
              f"retrocessos; pacotesDescartados na origem: {self.descartados}; reinícios da MU: {self.reinicios}")
        print(f"timestamps não crescentes: {self.timestamps_repetidos}; lacunas de amostra: {self.lacunas_amostra}; "
              f"pacotes inválidos: {self.invalidos}")
        for problema, exemplo in self.problemas.items():
            print(f"  {problema}: {exemplo}")


def escutar(porta, segundos, caminho_log):
    conexao = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    conexao.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 * 1024 * 1024)
    conexao.bind(("0.0.0.0", porta))
    conexao.settimeout(0.5)

    estatistica = Estatistica()
    log = open(caminho_log, "wb") if caminho_log else None
    fim = time.monotonic() + segundos
    try:
        while time.monotonic() < fim:
            try:
                dados = conexao.recv(2048)
            except socket.timeout:
                continue
            agora = time.perf_counter()  # no Windows, monotonic() anda de 15,6 em 15,6 ms
            estatistica.registrar(dados, agora)
            if log:
                log.write(dados + b"\n")
    except KeyboardInterrupt:
        pass
    finally:
        if log:
            log.close()
    estatistica.relatorio()
    return estatistica


def enviar(ip, porta, linhas, pausa=0.0):
    with socket.create_connection((ip, porta), timeout=2) as conexao:
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        arquivo = conexao.makefile("rb")
        for linha in linhas:
            inicio = time.perf_counter()
            try:
                conexao.sendall(linha.encode() + b"\n")
                resposta = arquivo.readline().decode(errors="replace").rstrip()
            except TimeoutError:
                print("sem resposta em 2 s (a ponte está sem a MU?)")
                return
            except ConnectionError:
                resposta = ""
            if not resposta:
                print("a ponte fechou a conexão (já há 2 clientes no TCP?)")
                return
            print(f"{(time.perf_counter() - inicio) * 1000:7.2f} ms  {resposta}")
            time.sleep(pausa)


def exemplos(versao):
    """CFG_ESCRITA e CMD como os do Apêndice do TR-01."""
    comando = '{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":%d,"comando":"DEGRAU","parametros":{"acao":"%s"}}'
    return ['{"versao":1,"tipo":"CFG_ESCRITA","idMU":"MU-01","idRequisicao":1,"versaoConfig":%d,'
            '"parametros":{"tNormalMs":50}}' % versao,
            comando % (2, "LIGAR"), comando % (3, "DESLIGAR")]


def main():
    argumentos = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    comandos = argumentos.add_subparsers(dest="comando", required=True)
    e = comandos.add_parser("escutar")
    e.add_argument("--porta", type=int, default=5001)
    e.add_argument("--segundos", type=float, default=60)
    e.add_argument("--log")
    t = comandos.add_parser("enviar")
    t.add_argument("ip")
    t.add_argument("linhas", nargs="+")
    t.add_argument("--porta", type=int, default=5000)
    x = comandos.add_parser("exemplo")
    x.add_argument("ip")
    x.add_argument("--versao", type=int, default=1)
    x.add_argument("--porta", type=int, default=5000)
    opcoes = argumentos.parse_args()

    if opcoes.comando == "escutar":
        escutar(opcoes.porta, opcoes.segundos, opcoes.log)
    elif opcoes.comando == "enviar":
        enviar(opcoes.ip, opcoes.porta, opcoes.linhas)
    else:
        enviar(opcoes.ip, opcoes.porta, exemplos(opcoes.versao), pausa=1.0)


if __name__ == "__main__":
    sys.exit(main())
