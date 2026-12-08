#!/usr/bin/env python3
"""Mede, no PC que recebe a telemetria, quanto tempo cada pacote da MU passou em fila no caminho.

    python3 sonda_atraso.py [--porta 8080] [--segundos 120] [--csv atraso.csv]

Os relógios da MU e deste PC não são sincronizados, então o atraso absoluto não sai. Para cada MED_ a sonda calcula
d = chegada (relógio deste PC) − timestampMonotonicUs (relógio da MU). A menor d da corrida é o caminho sem fila; o
"atraso extra" d − menor d é o tempo que o pacote esperou em alguma fila (USB, ponte, Wi-Fi, buffer do socket).

A deriva entre os dois relógios também entra no atraso extra: +47 ppm medidos na WeAct em 03/12/2026, ou
47e-6 × 120 s = 5,6 ms numa corrida de 2 min. Por isso: corridas curtas, e compare o atraso extra das linhas NORMAL
antes e depois do evento. Se ele subir só no evento e voltar depois, é fila.

Uma linha por segundo e um resumo no fim (Ctrl+C também encerra). Roda em Linux e Windows, só com a biblioteca padrão.
Não use com o simulador_mu.py para medir: ele manda em rajadas, com timestamps nominais.
"""
import argparse
import json
import socket
import statistics
import time


def percentil(valores, fracao):
    ordenados = sorted(valores)
    return ordenados[min(len(ordenados) - 1, int(fracao * len(ordenados)))]


def resumo(valores_s):
    """mediana, p95 e máximo, em ms."""
    if not valores_s:
        return "-"
    return (f"mediana {statistics.median(valores_s) * 1e3:7.1f} ms, p95 {percentil(valores_s, 0.95) * 1e3:7.1f} ms, "
            f"máx {max(valores_s) * 1e3:7.1f} ms")


def main():
    argumentos = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    argumentos.add_argument("--porta", type=int, default=8080, help="porta UDP de escuta (padrão 8080, a do Módulo 3)")
    argumentos.add_argument("--segundos", type=float, default=120, help="duração da corrida (padrão 120)")
    argumentos.add_argument("--csv", help="grava chegada_s;tipo;sequencia;d_s de cada pacote")
    opcoes = argumentos.parse_args()

    conexao = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    conexao.bind(("0.0.0.0", opcoes.porta))
    conexao.settimeout(0.2)
    csv = open(opcoes.csv, "w", encoding="utf8") if opcoes.csv else None
    if csv:
        csv.write("chegada_s;tipo;sequencia;d_s\n")
    print(f"escutando UDP {opcoes.porta} por {opcoes.segundos:g} s; Ctrl+C encerra")

    pacotes = []                    # (chegada, tipo, d)
    menor_d = None
    ultima_sequencia = None
    ultimo_ts = None
    fora_de_ordem = 0
    perdidos = 0
    reinicios = 0
    ignorados = 0
    inicio = time.perf_counter()    # no Windows, monotonic() anda de 15,6 em 15,6 ms
    fim_segundo = inicio + 1.0
    do_segundo = []                 # (tipo, d) do segundo corrente
    perdidos_segundo = 0
    try:
        while True:
            agora = time.perf_counter()
            if agora >= fim_segundo:
                if do_segundo:
                    eventos = sum(tipo == "MED_EVENTO" for tipo, _ in do_segundo)
                    estado = "EVENTO" if eventos else "NORMAL"
                    extras = [d - menor_d for _, d in do_segundo]
                    print(f"t={fim_segundo - inicio:5.0f} s  {estado:6}  {len(do_segundo):5d} pct/s  "
                          f"perdidos {perdidos_segundo:4d}  atraso extra: {resumo(extras)}")
                else:
                    print(f"t={fim_segundo - inicio:5.0f} s  nada recebido")
                do_segundo, perdidos_segundo = [], 0
                fim_segundo += 1.0
                if fim_segundo - inicio > opcoes.segundos + 1.0:
                    break
            try:
                dados = conexao.recv(2048)
            except socket.timeout:
                continue
            chegada = time.perf_counter()
            try:
                pacote = json.loads(dados)
                tipo = pacote["tipo"]
                sequencia = pacote["sequencia"]
                ts_mu = pacote["timestampMonotonicUs"] / 1e6
            except (ValueError, KeyError, TypeError):
                ignorados += 1      # não é da MU (M2, M5, M6...) ou não é JSON
                continue
            if tipo not in ("MED_PERIODICA", "MED_EVENTO"):
                ignorados += 1
                continue
            if ultimo_ts is not None and ts_mu < ultimo_ts - 0.1:
                reinicios += 1      # o relógio da MU voltou: ela reiniciou, e a referência recomeça
                menor_d, ultima_sequencia = None, None
            if ultima_sequencia is None or sequencia > ultima_sequencia:
                if ultima_sequencia is not None and sequencia > ultima_sequencia + 1:
                    perdidos += sequencia - ultima_sequencia - 1
                    perdidos_segundo += sequencia - ultima_sequencia - 1
                ultima_sequencia, ultimo_ts = sequencia, ts_mu
            else:
                fora_de_ordem += 1  # repetido ou atrasado: já contado como perdido quando faltou
            d = chegada - ts_mu
            menor_d = d if menor_d is None else min(menor_d, d)
            pacotes.append((chegada, tipo, d))
            do_segundo.append((tipo, d))
            if csv:
                csv.write(f"{chegada - inicio:.6f};{tipo};{sequencia};{d:.6f}\n")
    except KeyboardInterrupt:
        pass
    finally:
        conexao.close()
        if csv:
            csv.close()

    print(f"\nresumo: {len(pacotes)} pacotes da MU, {perdidos} perdidos pela sequência, {fora_de_ordem} fora de ordem, "
          f"{reinicios} reinício(s), {ignorados} ignorados (outros tipos)")
    if reinicios:
        print("  com reinício no meio, o atraso extra do resumo mistura duas referências: repita a corrida")
    if pacotes:
        menor_d = min(d for _, _, d in pacotes)
        for tipo in ("MED_PERIODICA", "MED_EVENTO"):
            extras = [d - menor_d for _, t, d in pacotes if t == tipo]
            print(f"  {tipo:13} n={len(extras):6d}  atraso extra: {resumo(extras)}")


if __name__ == "__main__":
    main()
