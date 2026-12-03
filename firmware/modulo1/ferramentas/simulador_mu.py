#!/usr/bin/env python3
"""Simulador do Módulo 1 (MU + ponte) para integrar os outros módulos sem o ESP32-C6.

Roda num PC qualquer do switch, inclusive no dos Módulos 2 a 6 (Linux ou Windows, Python 3.8 ou mais novo, só a
biblioteca padrão: basta copiar este arquivo). Na rede, ele faz o papel do notebook-ponte com a MU ligada:

  * envia MED_PERIODICA e MED_EVENTO por UDP a cada --destino, um objeto JSON por datagrama, no formato do firmware
    (mu_pacote.c), com 1280 MED_EVENTO/s durante um evento;
  * aceita CMD e CFG_ESCRITA no TCP 5000 e responde com as regras da MU (mu_servico.c, mu_config.c, mu_maquina.c):
    validação e faixas, versaoConfig, persistida, NACKs, estados e transições T01 a T12.

    python3 simulador_mu.py
    python3 simulador_mu.py --destino 127.0.0.1:5001 --destino 192.168.10.6:6000 --corrente 2.3

Sem --destino, a telemetria vai para 127.0.0.1:5001 (o próprio PC). Os outros módulos usam o IP deste PC no lugar do
IP do notebook-ponte. Com o simulador rodando, digite "ajuda" no terminal para ver os comandos (degrau, erro,
reiniciar, ponte parada, perda de pacotes etc.).

Diferenças em relação à MU real:
  * Os sinais são senoides sintéticas (60 Hz, 3 fases a 120 graus, com ruído); RMS, I_ref e o detector seguem as
    fórmulas do firmware, em ponto flutuante onde o firmware usa ponto fixo (diferenças de 1 mA).
  * O tempo não é real: o PC manda os pacotes em pequenas rajadas para manter, na média, 1280 MED_EVENTO/s. Os
    timestamps dos pacotes são os nominais (781,25 us entre quadros). Não use o simulador para medir RD-04 nem RD-09.
  * A NVS fica na memória: uma configuração gravada vale nos reinícios simulados, mas não entre execuções.
  * A ponte parada (comando "ponte") só descarta e conta os pacotes; não reproduz os pacotes antigos que a USB entrega
    quando a ponte volta.
"""
import argparse
import copy
import datetime
import json
import math
import os
import random
import socket
import sys
import threading
import time

# Números do firmware e do TR-01.
FS_HZ = 3840                   # amostras por segundo por fase, depois da decimação
AMOSTRAS_POR_QUADRO = 3
PQ_US = 781.25                 # período do quadro: 3 / 3840 s
JANELA_RAPIDA = 32
JANELA_MAX = 128
GANHO_UNITARIO_Q14 = 16384
ID_MAX = 16                    # MU_CONFIG_ID_MAX
LINHA_MAX = 1024               # RI-08, contando o \n
PACOTE_MAX = 1472              # RI-11
T_PRIMEIRO_QUADRO_US = 334000  # com o autodiagnóstico de 100 ms, T04 sai a ~434 ms do boot, como na WeAct
AUTODIAGNOSTICO_US = 100000    # mu_maquina.c
ESPERA_REINICIO_S = 0.02       # mu_controle.c: do ACK de RECUPERAR ao reinício
CORRENTE_MAX_MA = 54612        # 65535 (Q4) * 5/6: maior corrente da cadeia com ganho 1 (mu_rms.c)
MAX_CONEXOES = 2               # RI-08
FASES = "ABC"

INICIALIZACAO, DESABILITADO, NORMAL, EVENTO, ERRO = "INICIALIZACAO", "DESABILITADO", "NORMAL", "EVENTO", "ERRO"
FORMATO, FORA = "FORMATO", "FORA"

# Parâmetros numéricos da Tabela de parâmetros, na ordem de mu_servico.c: nome no JSON, campo, escala, inteiro.
PARAMETROS = [
    ("tNormalMs", "t_normal_ms", 1.0, True),
    ("tEventoMs", "t_evento_ms", 1.0, True),
    ("nPeriodico", "n", 1.0, True),
    ("deltaIAbs", "delta_abs_ma", 1000.0, False),
    ("deltaIRel", "delta_rel_q12", 4096.0, False),
    ("iMin", "i_min_ma", 1000.0, False),
    ("hAbs", "h_abs_ma", 1000.0, False),
    ("hRel", "h_rel_q12", 4096.0, False),
    ("tClearMs", "t_clear_ms", 1.0, True),
    ("tauRefMs", "tau_ref_ms", 1.0, True),
]


# Configuração (mu_config.c)

def config_padrao():
    return {"versao": 0, "habilitado": True, "id_mu": "MU-01", "t_normal_ms": 50, "t_evento_ms": 1, "n": 64,
            "delta_abs_ma": 500, "delta_rel_q12": 2048, "i_min_ma": 1000, "h_abs_ma": 250, "h_rel_q12": 1024,
            "t_clear_ms": 100, "tau_ref_ms": 1000, "ganho_q14": [GANHO_UNITARIO_Q14] * 3, "offset_ma": [0] * 3}


def id_valido(texto):
    """Só ASCII visível, sem aspas nem barra: o firmware põe o texto nos pacotes sem escape."""
    dados = texto.encode("utf8", "surrogateescape")
    return 0 < len(dados) <= ID_MAX and all(0x20 <= b <= 0x7E and b not in b'"\\' for b in dados)


def validar(cfg):
    """mu_config_validar: devolve o nome do primeiro parâmetro inválido, ou None."""
    if not id_valido(cfg["id_mu"]):
        return "idMU"
    if not 1 <= cfg["t_normal_ms"] <= 90:
        return "tNormalMs"
    if cfg["t_evento_ms"] != 1:
        return "tEventoMs"
    if cfg["n"] not in (32, 64, 128):
        return "nPeriodico"
    if cfg["delta_abs_ma"] == 0 or cfg["delta_abs_ma"] > 10000:
        return "deltaIAbs"
    if cfg["delta_rel_q12"] > 10 * 4096:
        return "deltaIRel"
    if cfg["i_min_ma"] == 0 or cfg["i_min_ma"] > 10000:
        return "iMin"
    if cfg["h_abs_ma"] >= cfg["delta_abs_ma"]:
        return "hAbs"
    if cfg["h_rel_q12"] != 0 and cfg["h_rel_q12"] >= cfg["delta_rel_q12"]:
        return "hRel"
    if not 1 <= cfg["t_clear_ms"] <= 10000:
        return "tClearMs"
    if not 10 <= cfg["tau_ref_ms"] <= 60000:
        return "tauRefMs"
    for f, nome in enumerate(FASES):
        if not GANHO_UNITARIO_Q14 // 2 <= cfg["ganho_q14"][f] <= 2 * GANHO_UNITARIO_Q14:
            return "ganho" + nome
        if cfg["offset_ma"][f] > 500:
            return "offsetRms" + nome
    return None


def alpha_q32(tau_ms):
    """mu_detector_alpha_q32: 1 - exp(-P_q / tau) pela série, em Q32."""
    x = (3125 << 32) // (4000 * tau_ms)
    x2 = (x * x) >> 32
    x3 = (x2 * x) >> 32
    return x - x2 // 2 + x3 // 6


# JSON como o cJSON lê

def e_numero(valor):
    return isinstance(valor, (int, float)) and not isinstance(valor, bool)


def como_double(valor):
    try:
        return float(valor)
    except OverflowError:
        return math.inf


def inteiro_32_bits(valor):
    if not e_numero(valor):
        return False
    v = como_double(valor)
    return 0.0 <= v <= 4294967295.0 and v == math.floor(v)


def converter(valor, escala, inteiro):
    if not e_numero(valor):
        return FORMATO
    v = como_double(valor)
    if math.isnan(v) or v < 0.0 or v * escala > 4294967295.0 or (inteiro and v != math.floor(v)):
        return FORA
    return int(math.floor(v * escala + 0.5))  # lround, para valor >= 0


def _primeira_chave(pares):
    """O cJSON devolve a primeira ocorrência de uma chave repetida; o json do Python, a última."""
    objeto = {}
    for chave, valor in pares:
        objeto.setdefault(chave, valor)
    return objeto


def _sem_constantes(nome):
    raise ValueError(nome)  # NaN e Infinity não são JSON: o cJSON recusa


_LEITOR = json.JSONDecoder(object_pairs_hook=_primeira_chave, parse_constant=_sem_constantes)


def _profundidade(valor):
    if isinstance(valor, dict):
        return 1 + max((_profundidade(v) for v in valor.values()), default=0)
    if isinstance(valor, list):
        return 1 + max((_profundidade(v) for v in valor), default=0)
    return 0


def ler_json(texto):
    """Como cJSON_ParseWithLength: aceita texto depois do objeto; limite de 8 níveis (CONFIG_CJSON_NESTING_LIMIT)."""
    try:
        raiz, _ = _LEITOR.raw_decode(texto)
        if _profundidade(raiz) > 8:
            return None
        return raiz
    except (ValueError, RecursionError):
        return None


# Pacotes (mu_pacote.c)

def corrente(ma):
    if ma is None:
        return "null"
    return ("-" if ma < 0 else "") + "%d.%03d" % divmod(abs(ma), 1000)


def lista_fases(mascara):
    return "[" + ",".join('"%s"' % FASES[f] for f in range(3) if mascara >> f & 1) + "]"


def objeto_correntes(valores):
    return '{"A":%s,"B":%s,"C":%s}' % tuple(corrente(v) for v in valores)


def cabecalho(tipo, id_mu, sequencia, t_us):
    return '{"versao":1,"tipo":"%s","idMU":"%s","sequencia":%d,"timestampMonotonicUs":%d' % (
        tipo, id_mu, sequencia, max(int(t_us), 0))


def rodape(saturado, versao, descartados):
    return ',"saturado":%s,"versaoConfig":%d,"pacotesDescartados":%d' % (lista_fases(saturado), versao, descartados)


def pacote_periodica(d):
    valido = d["estado"] != ERRO  # RE-11: em ERRO nada é apresentado como medição
    texto = cabecalho("MED_PERIODICA", d["id_mu"], d["sequencia"], d["t_us"])
    texto += ',"estado":"%s","janelaRms":%d' % (d["estado"], d["janela"])
    if valido:
        texto += ',"rmsA":%s,"rmsB":%s,"rmsC":%s,"iref":%s' % (
            corrente(d["rms"][0]), corrente(d["rms"][1]), corrente(d["rms"][2]), objeto_correntes(d["iref"]))
    else:
        texto += ',"rmsA":null,"rmsB":null,"rmsC":null,"iref":{"A":null,"B":null,"C":null}'
    texto += rodape(d["saturado"] if valido else 0, d["versao"], d["descartados"])
    texto += ',"causaErro":%s,"causaReinicio":%s}' % (
        '"%s"' % d["causa_erro"] if d["causa_erro"] else "null",
        '"%s"' % d["causa_reinicio"] if d["causa_reinicio"] else "null")
    return texto


def pacote_evento(d):
    texto = cabecalho("MED_EVENTO", d["id_mu"], d["sequencia"], d["t_us"])
    texto += ',"estado":"EVENTO","fasesDisparadas":%s,"fasesAtivas":%s' % (
        lista_fases(d["disparadas"]), lista_fases(d["ativas"]))
    texto += ',"rmsRapido":%s,"janelaRms":%d,"rmsJanela":%s,"iref":%s,"limiar":%s' % (
        objeto_correntes(d["rms_rapido"]), d["janela"], objeto_correntes(d["rms_janela"]),
        objeto_correntes(d["iref"]), objeto_correntes(d["limiar"]))
    texto += ',"periodoNominalUs":781,"indicePrimeiraAmostra":%d' % d["indice"]
    texto += ',"amostras":{%s}' % ",".join(
        '"%s":[%s]' % (FASES[f], ",".join(corrente(a) for a in d["amostras"][f])) for f in range(3))
    texto += rodape(d["saturado"], d["versao"], d["descartados"]) + "}"
    return texto


# Aquisição simulada

class Canal:
    """Buffer de 128 amostras por fase, com as somas dos quadrados das janelas de 32, 64 e 128 (mu_canal.c)."""

    def __init__(self):
        self.reiniciar()

    def reiniciar(self):
        self.buffer = [0] * JANELA_MAX
        self.posicao = 0
        self.total = 0
        self.somas = {32: 0, 64: 0, 128: 0}

    def adicionar(self, amostra_ma):
        for n in self.somas:
            saindo = self.buffer[(self.posicao - n) % JANELA_MAX]
            self.somas[n] += amostra_ma * amostra_ma - saindo * saindo
        self.buffer[self.posicao] = amostra_ma
        self.posicao = (self.posicao + 1) % JANELA_MAX
        self.total += 1

    def completo(self):
        return self.total >= JANELA_MAX

    def ultimas(self, k):
        """As k últimas amostras, da mais antiga para a mais recente."""
        return [self.buffer[(self.posicao - k + i) % JANELA_MAX] for i in range(k)]


# A MU

class MuSimulada:
    def __init__(self, opcoes):
        self.opcoes = opcoes
        self.trava = threading.RLock()
        self.udp = []
        for texto in opcoes.destino or ["127.0.0.1:5001"]:
            ip, porta = texto.rsplit(":", 1)
            conexao = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            conexao.setblocking(False)
            self.udp.append((conexao, (ip, int(porta))))
        self.corrente_a = [opcoes.corrente] * 3
        self.fator_degrau = opcoes.degrau
        self.fases_degrau = [FASES.index(f) for f in opcoes.fases_degrau.upper()]
        self.saturar = 0
        self.perda = 0.0
        self.ponte_parada_ate = 0.0
        self.nvs = None             # configuração gravada (dict) ou None
        self.nvs_corrompida = False
        self.reinicio_em = None
        self.clientes = 0
        self.enviados = 0
        self.inicio_janela = time.monotonic()
        self.reiniciar("ENERGIA")

    # Estado de um boot (mu_placa_iniciar, mu_maquina_iniciar)

    def reiniciar(self, causa):
        with self.trava:
            valida = True
            if self.nvs_corrompida:
                self.cfg, self.tem_gravada, valida = config_padrao(), False, False
            elif self.nvs is not None:
                self.cfg, self.tem_gravada = copy.deepcopy(self.nvs), True
            else:
                self.cfg, self.tem_gravada = config_padrao(), False
            self.versao_gravada = self.cfg["versao"]
            self.gravar_em_erro = False
            self.t_boot = time.perf_counter()
            self.quadro = 0
            self.proximo_quadro_us = T_PRIMEIRO_QUADRO_US
            self.amostras_total = 0
            self.canais = [Canal() for _ in range(3)]
            self.reiniciar_canais = False
            self.degrau_ligado = False
            self.sequencia = 0
            self.descartados = 0
            self.causa_reinicio = causa
            self.proxima_periodica_us = 0
            self.t_ultima_periodica_us = None
            self.t_ultimo_quadro_us = None
            self.quadro_em_evento = False
            self.i_rap = [0, 0, 0]
            self.reinicio_em = None
            # Máquina
            self.estado = INICIALIZACAO
            self.causa_erro = None
            self.habilitado = self.cfg["habilitado"]
            self.autodiagnostico_t0 = None
            self.acima_anterior = 0
            self.disparadas = 0
            self.ativas = 0
            self.retorno_desde = None
            self.fim_evento_pedido = False
            self.iref_q32 = [0, 0, 0]
            self.iref_ma = [0, 0, 0]
            self.limiar_ma = [0, 0, 0]
            self.avisar("boot (causaReinicio %s): T01 -> INICIALIZACAO" % causa)
            if not valida:
                self.causa_erro = "CFG_INVALIDA"
                self.transitar(ERRO, "T02")

    def relogio_us(self):
        return (time.perf_counter() - self.t_boot) * 1e6

    def avisar(self, texto):
        agora = datetime.datetime.now()
        print("%s.%03d MU %s" % (agora.strftime("%H:%M:%S"), agora.microsecond // 1000, texto), flush=True)

    def transitar(self, destino, transicao):
        anterior, self.estado = self.estado, destino
        extra = " (%s)" % self.causa_erro if destino == ERRO else ""
        self.avisar("%s: %s -> %s%s" % (transicao, anterior, destino, extra))
        return transicao

    # Detector (mu_detector.c)

    def definir_referencia(self):
        for f in range(3):
            self.iref_q32[f] = self.i_rap[f] << 32
            self.iref_ma[f] = self.i_rap[f]

    def avaliar(self):
        cfg = self.cfg
        acima, todas_no_retorno = 0, True
        for f in range(3):
            iref = self.iref_ma[f]
            d = abs(self.i_rap[f] - iref)
            base = max(iref, cfg["i_min_ma"])
            self.limiar_ma[f] = max(cfg["delta_abs_ma"], (cfg["delta_rel_q12"] * base) >> 12)
            if d >= self.limiar_ma[f]:
                acima |= 1 << f
            if d > max(cfg["h_abs_ma"], (cfg["h_rel_q12"] * base) >> 12):
                todas_no_retorno = False
        return acima, todas_no_retorno

    def atualizar_referencia(self):
        alpha = alpha_q32(self.cfg["tau_ref_ms"])
        for f in range(3):
            self.iref_q32[f] += (self.i_rap[f] - self.iref_ma[f]) * alpha
            self.iref_ma[f] = (self.iref_q32[f] + (1 << 31)) >> 32

    # Máquina de estados, um quadro (mu_maquina_quadro)

    def entrar_em_normal(self, transicao):
        self.definir_referencia()
        self.acima_anterior = 0
        return self.transitar(NORMAL, transicao)

    def maquina_quadro(self, t_us, completos):
        """Devolve (publicar MED_EVENTO, transição)."""
        if self.estado != EVENTO:
            self.fim_evento_pedido = False
        if self.estado == INICIALIZACAO:
            if self.autodiagnostico_t0 is None:
                self.autodiagnostico_t0 = t_us
                return False, None
            if t_us - self.autodiagnostico_t0 < AUTODIAGNOSTICO_US or not completos:
                return False, None
            if self.habilitado:
                return False, self.entrar_em_normal("T04")
            return False, self.transitar(DESABILITADO, "T03")
        if self.estado == DESABILITADO:
            if self.habilitado and completos:
                return False, self.entrar_em_normal("T05")
            return False, None
        if self.estado == NORMAL:
            if not self.habilitado:
                return False, self.transitar(DESABILITADO, "T06")
            acima, _ = self.avaliar()
            confirmadas = acima & self.acima_anterior  # RF-08: a mesma fase em duas avaliações seguidas
            transicao = None
            if confirmadas:
                self.disparadas, self.ativas, self.retorno_desde = confirmadas, acima, None
                transicao = self.transitar(EVENTO, "T07")
                self.avisar("  fases disparadas %s, I_rap %s A, I_ref %s A" % (
                    lista_fases(confirmadas), [corrente(i) for i in self.i_rap],
                    [corrente(i) for i in self.iref_ma]))
            elif acima == 0:
                self.atualizar_referencia()
            self.acima_anterior = acima
            return confirmadas != 0, transicao
        if self.estado == EVENTO:
            if self.fim_evento_pedido:
                self.fim_evento_pedido = False
                return False, self.entrar_em_normal("T09")
            acima, todas_no_retorno = self.avaliar()
            self.ativas = acima
            self.disparadas |= acima & self.acima_anterior
            self.acima_anterior = acima
            if not todas_no_retorno:
                self.retorno_desde = None
            elif self.retorno_desde is None:
                self.retorno_desde = t_us
            elif t_us - self.retorno_desde >= self.cfg["t_clear_ms"] * 1000:
                self.acima_anterior = 0
                return True, self.transitar(NORMAL, "T08")  # RF-09: este quadro ainda publica
            return True, None
        return False, None

    def falha_adc(self, causa):
        if self.estado in (ERRO, INICIALIZACAO):
            return False
        self.causa_erro = causa
        self.transitar(ERRO, "T11")
        return True

    # Aquisição e telemetria (mu_proc_passo, mu_telemetria.c, T_PER)

    def amostra(self, f, indice):
        fator = self.fator_degrau if self.degrau_ligado and f in self.fases_degrau else 1.0
        angulo = 2 * math.pi * self.opcoes.freq * indice / FS_HZ - f * 2 * math.pi / 3
        valor = math.sqrt(2) * self.corrente_a[f] * fator * math.sin(angulo) + random.gauss(0.0, self.opcoes.ruido)
        return max(-CORRENTE_MAX_MA, min(CORRENTE_MAX_MA, int(round(valor * 1000))))

    def rms_calibrado(self, f, n):
        """Eq. (c4) e (c5): ganho e remoção do ruído de fundo em quadratura (mu_rms.c)."""
        rms = int(round(math.sqrt(self.canais[f].somas[n] / n) * self.cfg["ganho_q14"][f] / GANHO_UNITARIO_Q14))
        offset = self.cfg["offset_ma"][f]
        if offset == 0 or rms > 65535:
            return rms
        if rms <= offset:
            return 0
        return int(round(math.sqrt(rms * rms - offset * offset)))

    def com_ganho(self, f, amostra_ma):
        return int(round(amostra_ma * self.cfg["ganho_q14"][f] / GANHO_UNITARIO_Q14))

    def processar_quadro(self, t_us):
        if self.reiniciar_canais:  # depois de uma gravação na NVS (DEC-36)
            self.reiniciar_canais = False
            for canal in self.canais:
                canal.reiniciar()
        for k in range(AMOSTRAS_POR_QUADRO):
            for f in range(3):
                self.canais[f].adicionar(self.amostra(f, self.amostras_total + k))
        self.amostras_total += AMOSTRAS_POR_QUADRO
        self.i_rap = [self.rms_calibrado(f, JANELA_RAPIDA) for f in range(3)]
        publicar, transicao = self.maquina_quadro(t_us, all(c.completo() for c in self.canais))
        self.t_ultimo_quadro_us = t_us
        self.quadro_em_evento = publicar
        if publicar:
            self.publicar_evento(t_us)
        if transicao in ("T04", "T05"):
            self.proxima_periodica_us = t_us  # T04 e T05 iniciam T_PER: a 1ª MED_PERIODICA sai já
        self.verificar_periodica(t_us)

    def verificar_periodica(self, t_us):
        if t_us < self.proxima_periodica_us:
            return
        periodo = self.cfg["t_normal_ms"] * 1000
        self.proxima_periodica_us += periodo
        if self.proxima_periodica_us <= t_us:
            self.proxima_periodica_us = t_us + periodo
        self.publicar_periodica()

    def publicar_periodica(self):
        if self.estado not in (NORMAL, ERRO):
            return
        if self.estado == NORMAL and (self.t_ultimo_quadro_us == self.t_ultima_periodica_us or self.quadro_em_evento):
            return  # RI-09: sem quadro novo, ou o quadro já saiu em MED_EVENTO
        t_us = self.relogio_us() if self.estado == ERRO else self.t_ultimo_quadro_us
        self.t_ultima_periodica_us = self.t_ultimo_quadro_us
        n = self.cfg["n"]
        texto = pacote_periodica({
            "id_mu": self.cfg["id_mu"], "sequencia": self.proxima_sequencia(), "t_us": t_us, "estado": self.estado,
            "janela": n, "rms": [self.rms_calibrado(f, n) for f in range(3)], "iref": self.iref_ma,
            "saturado": self.saturar, "versao": self.cfg["versao"], "descartados": self.descartados,
            "causa_erro": self.causa_erro, "causa_reinicio": self.causa_reinicio})
        if self.enviar(texto):
            self.causa_reinicio = None  # a causa só sai do pacote depois de entrar na fila

    def publicar_evento(self, t_us):
        n = self.cfg["n"]
        self.enviar(pacote_evento({
            "id_mu": self.cfg["id_mu"], "sequencia": self.proxima_sequencia(), "t_us": t_us,
            "disparadas": self.disparadas, "ativas": self.ativas, "rms_rapido": self.i_rap, "janela": n,
            "rms_janela": [self.rms_calibrado(f, n) for f in range(3)], "iref": self.iref_ma,
            "limiar": self.limiar_ma, "indice": (self.amostras_total - AMOSTRAS_POR_QUADRO) & 0xFFFFFFFF,
            "amostras": [[self.com_ganho(f, a) for a in self.canais[f].ultimas(AMOSTRAS_POR_QUADRO)]
                         for f in range(3)],
            "saturado": self.saturar, "versao": self.cfg["versao"], "descartados": self.descartados}))

    def proxima_sequencia(self):
        sequencia = self.sequencia
        self.sequencia = (self.sequencia + 1) & 0xFFFFFFFF
        return sequencia

    def enviar(self, texto):
        """Como T_TX e a ponte: o que não sai pela USB é descartado e contado (RA-03); a rede pode perder."""
        dados = texto.encode("ascii", "replace")
        if len(dados) > PACOTE_MAX or time.monotonic() < self.ponte_parada_ate:
            self.descartados = (self.descartados + 1) & 0xFFFFFFFF
            return False
        if self.perda and random.random() < self.perda:
            return True  # perdido depois da MU: não conta em pacotesDescartados
        for conexao, destino in self.udp:
            try:
                conexao.sendto(dados, destino)
            except OSError:
                pass
        self.enviados += 1
        return True

    # Gravação na NVS (mu_servico_manutencao)

    def manutencao(self):
        if self.tem_gravada and self.versao_gravada == self.cfg["versao"]:
            return
        if self.estado == ERRO and not self.gravar_em_erro:
            return
        if self.estado not in (DESABILITADO, ERRO):
            return
        self.nvs = copy.deepcopy(self.cfg)
        self.nvs_corrompida = False
        self.reiniciar_canais = True
        self.habilitado = self.cfg["habilitado"]
        self.tem_gravada, self.versao_gravada = True, self.cfg["versao"]
        self.avisar("NVS v%d gravada" % self.cfg["versao"])

    # Laço principal

    def passo(self):
        agora_us = self.relogio_us()
        atraso = agora_us - self.proximo_quadro_us
        if atraso > 500000:  # o PC parou (suspensão, depurador): o relógio da MU anda junto, sem rajada enorme
            self.t_boot += atraso / 1e6
            agora_us = self.relogio_us()
            self.avisar("o PC atrasou %.1f s: relógio ajustado" % (atraso / 1e6))
        while self.proximo_quadro_us <= agora_us:
            t_us = int(self.proximo_quadro_us)
            if self.estado == ERRO:
                self.verificar_periodica(t_us)  # em ERRO não há quadro, mas T_PER continua
            else:
                self.processar_quadro(t_us)
            self.quadro += 1
            self.proximo_quadro_us = T_PRIMEIRO_QUADRO_US + self.quadro * PQ_US
        self.manutencao()
        if self.reinicio_em is not None and time.monotonic() >= self.reinicio_em:
            self.reiniciar("SOFTWARE")

    def rodar(self):
        while True:
            with self.trava:
                self.passo()
                espera = (self.proximo_quadro_us - self.relogio_us()) / 1e6
            if time.monotonic() - self.inicio_janela >= 10.0:
                self.relatar()
            time.sleep(min(max(espera, 0.0), 0.005))

    def relatar(self):
        with self.trava:
            duracao = time.monotonic() - self.inicio_janela
            self.avisar("%s, %.1f pacotes/s, sequencia %d, pacotesDescartados %d, versaoConfig %d, clientes TCP %d" % (
                self.estado, self.enviados / duracao, self.sequencia, self.descartados, self.cfg["versao"],
                self.clientes))
            self.enviados = 0
            self.inicio_janela = time.monotonic()

    # CMD e CFG_ESCRITA (mu_servico.c)

    def responder(self, configuracao, id_requisicao, causa, persistida):
        ident = "%d" % como_double(id_requisicao) if inteiro_32_bits(id_requisicao) else "null"
        extra = ""
        if configuracao:
            extra = ',"versaoConfigAplicada":%d,"persistida":%s' % (self.cfg["versao"],
                                                                     "true" if persistida else "false")
        return ('{"versao":1,"tipo":"%s","idMU":"%s","idRequisicao":%s,"resultado":"%s","causa":%s%s,'
                '"estado":"%s","timestampMonotonicUs":%d}\n' % (
                    "CFG_RESPOSTA" if configuracao else "CMD_RESPOSTA", self.cfg["id_mu"], ident,
                    "ACK" if causa is None else "NACK", "null" if causa is None else '"%s"' % causa, extra,
                    self.estado, int(self.relogio_us())))

    def atender_comando(self, raiz):
        comando = raiz.get("comando")
        if not isinstance(comando, str):
            return "FORMATO_INVALIDO"
        if comando == "FIM_EVENTO":
            if self.estado != EVENTO:
                return "ESTADO_INVALIDO"
            self.fim_evento_pedido = True
            return None
        if comando == "RECUPERAR":
            if self.estado != ERRO:
                return "ESTADO_INVALIDO"
            self.avisar("T12: RECUPERAR aceito, reiniciando")
            self.reinicio_em = time.monotonic() + ESPERA_REINICIO_S
            return None
        if comando == "DEGRAU":
            parametros = raiz.get("parametros")
            acao = parametros.get("acao") if isinstance(parametros, dict) else None
            if acao not in ("LIGAR", "DESLIGAR"):
                return "FORMATO_INVALIDO"
            if self.estado not in (DESABILITADO, NORMAL, EVENTO):
                return "ESTADO_INVALIDO"
            self.degrau_ligado = acao == "LIGAR"
            self.avisar("degrau %s" % ("ligado" if self.degrau_ligado else "desligado"))
            return None
        return "COMANDO_DESCONHECIDO"

    def aplicar_parametros(self, parametros, cfg):
        for nome, campo, escala, inteiro in PARAMETROS:
            if nome in parametros:
                valor = converter(parametros[nome], escala, inteiro)
                if valor in (FORMATO, FORA):
                    return valor, nome
                cfg[campo] = valor
        if "habilitado" in parametros:
            if not isinstance(parametros["habilitado"], bool):
                return FORMATO, "habilitado"
            cfg["habilitado"] = parametros["habilitado"]
        if "idMU" in parametros:
            if not isinstance(parametros["idMU"], str):
                return FORMATO, "idMU"
            if len(parametros["idMU"].encode("utf8", "surrogateescape")) > ID_MAX:
                return FORA, "idMU"
            cfg["id_mu"] = parametros["idMU"]
        # "destinos" saiu da MU (DEC-52): como qualquer campo desconhecido, é ignorado.
        if "calibracao" in parametros:
            calibracao = parametros["calibracao"]
            if not isinstance(calibracao, dict):
                return FORMATO, "calibracao"
            for f, nome in enumerate(FASES):
                if nome not in calibracao:
                    continue
                fase = calibracao[nome]
                if not isinstance(fase, dict):
                    return FORMATO, "calibracao"
                if "ganho" in fase:
                    valor = converter(fase["ganho"], GANHO_UNITARIO_Q14, False)
                    if valor in (FORMATO, FORA):
                        return valor, "ganho" + nome
                    cfg["ganho_q14"][f] = valor
                if "offsetRms" in fase:
                    valor = converter(fase["offsetRms"], 1000.0, False)
                    if valor in (FORMATO, FORA):
                        return valor, "offsetRms" + nome
                    cfg["offset_ma"][f] = valor
        return None, None

    def atender_configuracao(self, raiz):
        versao = raiz.get("versaoConfig")
        parametros = raiz.get("parametros")
        if not inteiro_32_bits(versao) or not isinstance(parametros, dict):
            return "FORMATO_INVALIDO"
        if self.estado == INICIALIZACAO:
            return "ESTADO_INVALIDO"
        habilitado = parametros.get("habilitado")
        if habilitado is False and self.estado == EVENTO:
            self.avisar("T10: habilitado = falso recusado em EVENTO")
            return "EM_EVENTO"  # RE-09: antes da versão
        nova = int(como_double(versao))
        if nova < self.cfg["versao"]:
            return "VERSAO_ANTIGA"
        if nova == self.cfg["versao"]:
            return None  # RP-05: retransmissão, ACK sem reaplicar
        trabalho = copy.deepcopy(self.cfg)
        resultado, nome = self.aplicar_parametros(parametros, trabalho)
        if resultado == FORMATO:
            return "FORMATO_INVALIDO"
        if resultado == FORA:
            return "FORA_DE_FAIXA: " + nome
        invalido = validar(trabalho)
        if invalido is not None:
            return "FORA_DE_FAIXA: " + invalido
        trabalho["versao"] = nova
        # Em DESABILITADO, a habilitação espera a gravação (manutencao); a desabilitação vale já (NP-04).
        if isinstance(habilitado, bool) and (self.estado != DESABILITADO or not trabalho["habilitado"]):
            self.habilitado = trabalho["habilitado"]
        self.cfg = trabalho
        self.gravar_em_erro = self.gravar_em_erro or self.estado == ERRO
        return None

    def processar_linha(self, texto):
        """Uma linha de um cliente, sem o \\n; devolve a resposta com \\n (mu_servico_processar_linha)."""
        with self.trava:
            causa = "FORMATO_INVALIDO"
            configuracao = False
            id_requisicao = None
            raiz = ler_json(texto)
            if isinstance(raiz, dict):
                versao, tipo, id_mu = raiz.get("versao"), raiz.get("tipo"), raiz.get("idMU")
                id_requisicao = raiz.get("idRequisicao")
                configuracao = tipo == "CFG_ESCRITA"
                comando = tipo == "CMD"
                if (e_numero(versao) and como_double(versao) == 1.0 and (configuracao or comando)
                        and isinstance(id_mu, str) and inteiro_32_bits(id_requisicao)):
                    if id_mu != self.cfg["id_mu"]:
                        causa = "IDMU_DIFERENTE"
                    elif configuracao:
                        causa = self.atender_configuracao(raiz)
                    else:
                        causa = self.atender_comando(raiz)
            persistida = (configuracao and causa is None and self.estado in (DESABILITADO, ERRO)
                          and self.tem_gravada and self.versao_gravada == self.cfg["versao"])
            return self.responder(configuracao, id_requisicao, causa, persistida)

    def linha_excedida(self):
        with self.trava:
            return self.responder(False, None, "FORMATO_INVALIDO", False)

    # Comandos digitados no terminal

    def console(self):
        ajuda = ("comandos: degrau | corrente <A> [<B> <C>] | erro [estouro] | reiniciar [energia|software|"
                 "watchdog|brownout|outro] | ponte <s> | perda <fração> | saturar [A][B][C] | nvs_corrompida | "
                 "estado | sair")
        print(ajuda, flush=True)
        for linha in sys.stdin:
            partes = linha.split()
            if not partes:
                continue
            comando, argumentos = partes[0].lower(), partes[1:]
            try:
                with self.trava:
                    if comando == "degrau":
                        self.degrau_ligado = not self.degrau_ligado
                        self.avisar("degrau %s (botão)" % ("ligado" if self.degrau_ligado else "desligado"))
                    elif comando == "corrente":
                        valores = [float(v) for v in argumentos]
                        self.corrente_a = valores * 3 if len(valores) == 1 else valores[:3]
                        self.avisar("corrente RMS: %s A" % self.corrente_a)
                    elif comando == "erro":
                        causa = "ADC_ESTOURO" if argumentos[:1] == ["estouro"] else "ADC_SEM_QUADRO"
                        if not self.falha_adc(causa):
                            self.avisar("ERRO por falha de ADC só a partir de DESABILITADO, NORMAL ou EVENTO")
                    elif comando == "reiniciar":
                        self.reiniciar((argumentos[0] if argumentos else "energia").upper())
                    elif comando == "ponte":
                        segundos = float(argumentos[0])
                        self.ponte_parada_ate = time.monotonic() + segundos
                        self.avisar("ponte parada por %g s: pacotes descartados e contados" % segundos)
                    elif comando == "perda":
                        self.perda = float(argumentos[0])
                        self.avisar("perda na rede: %g" % self.perda)
                    elif comando == "saturar":
                        letras = "".join(argumentos).upper()
                        self.saturar = sum(1 << FASES.index(c) for c in set(letras) if c in FASES)
                        self.avisar("saturado: %s" % lista_fases(self.saturar))
                    elif comando == "nvs_corrompida":
                        self.nvs_corrompida = True
                        self.avisar("NVS corrompida: no próximo reinício, ERRO com CFG_INVALIDA")
                    elif comando == "estado":
                        self.avisar("%s; cfg %s; degrau %s; I_rap %s; I_ref %s" % (
                            self.estado, json.dumps(self.cfg), self.degrau_ligado, self.i_rap, self.iref_ma))
                    elif comando == "sair":
                        break
                    else:
                        print(ajuda, flush=True)
            except (ValueError, IndexError):
                print(ajuda, flush=True)
        else:
            return  # sem terminal (stdin fechado): segue rodando
        self.parar()

    def parar(self):
        self.avisar("encerrando")
        sys.stdout.flush()
        os._exit(0)


# TCP 5000: o papel da ponte (ponte.py)

def linhas_do_cliente(conexao):
    """(linha sem \\n, truncada), como a ponte: acima de 1024 bytes, os primeiros 1024; o resto até o \\n se perde."""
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
            if linha.endswith(b"\r"):
                linha = linha[:-1]
            yield linha[:LINHA_MAX], len(linha) >= LINHA_MAX
        if cortando:
            buffer = b""
        elif len(buffer[:-1] if buffer.endswith(b"\r") else buffer) >= LINHA_MAX:
            yield buffer[:LINHA_MAX], True
            buffer = b""
            cortando = True


def configurar_keepalive(conexao):
    """DEC-45: 60 s sem tráfego, 3 sondas a cada 10 s."""
    conexao.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
    try:
        if hasattr(socket, "TCP_KEEPIDLE"):
            conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPIDLE, 60)
            conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPINTVL, 10)
            if hasattr(socket, "TCP_KEEPCNT"):
                conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_KEEPCNT, 3)
        elif hasattr(socket, "SIO_KEEPALIVE_VALS"):
            conexao.ioctl(socket.SIO_KEEPALIVE_VALS, (1, 60000, 10000))
    except OSError:
        pass


def atender_cliente(mu, conexao, origem):
    conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    configurar_keepalive(conexao)
    conexao.settimeout(None)
    for linha, truncada in linhas_do_cliente(conexao):
        if not linha.startswith(b"{"):
            mu.avisar("linha de %s descartada (não começa por '{'): %r" % (origem, linha[:80]))
            continue  # inclui '!', que não vem do switch (CS-01)
        if truncada:
            resposta = mu.linha_excedida()
        else:
            resposta = mu.processar_linha(linha.decode("utf8", "surrogateescape"))
        mu.avisar("%s -> %s" % (origem, linha[:200].decode("utf8", "replace")))
        mu.avisar("%s <- %s" % (origem, resposta.rstrip()))
        try:
            conexao.settimeout(1.0)  # cliente que não lê as respostas perde a conexão, como na ponte
            conexao.sendall(resposta.encode("ascii", "replace"))
            conexao.settimeout(None)
        except OSError:
            return


def servir_tcp(mu, endereco, porta):
    servidor = socket.create_server((endereco, porta))
    vagas = threading.Semaphore(MAX_CONEXOES)

    def atender_e_liberar(conexao, origem):
        with mu.trava:
            mu.clientes += 1
        try:
            with conexao:
                atender_cliente(mu, conexao, origem)
        finally:
            with mu.trava:
                mu.clientes -= 1
            vagas.release()
            mu.avisar("TCP %d: %s saiu" % (porta, origem))

    def aceitar():
        while True:
            conexao, (ip, porta_origem) = servidor.accept()
            origem = "%s:%d" % (ip, porta_origem)
            if not vagas.acquire(blocking=False):
                conexao.close()
                mu.avisar("TCP %d: %s recusado, já há %d conexões" % (porta, origem, MAX_CONEXOES))
                continue
            mu.avisar("TCP %d: %s conectado" % (porta, origem))
            threading.Thread(target=atender_e_liberar, args=(conexao, origem), daemon=True).start()

    threading.Thread(target=aceitar, daemon=True).start()


def main():
    argumentos = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    argumentos.add_argument("--destino", action="append", metavar="IP:PORTA",
                            help="receptor da telemetria UDP; repita para mais de um (padrão 127.0.0.1:5001)")
    argumentos.add_argument("--porta-tcp", type=int, default=5000, help="porta de CMD e CFG_ESCRITA (padrão 5000)")
    argumentos.add_argument("--ip-tcp", default="0.0.0.0", help="interface do TCP (padrão: todas)")
    argumentos.add_argument("--corrente", type=float, default=2.3, help="RMS inicial das 3 fases, em A (padrão 2,3)")
    argumentos.add_argument("--freq", type=float, default=60.0, help="frequência dos sinais, em Hz (padrão 60)")
    argumentos.add_argument("--ruido", type=float, default=0.01, help="desvio-padrão do ruído, em A (padrão 0,01)")
    argumentos.add_argument("--degrau", type=float, default=2.0, help="fator do degrau de teste (padrão 2: +100 %%)")
    argumentos.add_argument("--fases-degrau", default="ABC", help="fases que o degrau afeta (padrão ABC)")
    opcoes = argumentos.parse_args()
    for destino in opcoes.destino or []:
        ip, _, porta = destino.rpartition(":")
        socket.inet_aton(ip)  # só IP numérico, como na ponte
        int(porta)

    mu = MuSimulada(opcoes)
    servir_tcp(mu, opcoes.ip_tcp, opcoes.porta_tcp)
    mu.avisar("simulador do Módulo 1: UDP para %s; TCP %s:%d" % (
        ", ".join(opcoes.destino or ["127.0.0.1:5001"]), opcoes.ip_tcp, opcoes.porta_tcp))
    threading.Thread(target=mu.console, daemon=True).start()
    try:
        mu.rodar()
    except KeyboardInterrupt:
        mu.parar()


if __name__ == "__main__":
    main()
