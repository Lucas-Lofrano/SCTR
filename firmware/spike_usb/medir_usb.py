#!/usr/bin/env python3
"""Mede a vazão da USB Serial/JTAG com o app de firmware/spike_usb (Etapa 0). Precisa de pyserial.

  medir_usb.py --periodo 850                   # ESP -> PC por 60 s
  medir_usb.py --periodo 850 --log 1|2|3       # com ESP_LOG (1: console secundário; 2: pelo driver; 3: um só escritor)
  medir_usb.py --periodo 850 --sem-leitor 10   # porta fechada por 10 s antes de ler
  medir_usb.py --periodo 0 --rx 100            # PC -> ESP, 100 linhas/s de 1024 bytes (--rx 0: sem limite)
"""
import argparse
import threading
import time

import serial

LINHA_RX = 1024


def abrir(porta):
    return serial.Serial(porta, 115200, timeout=0.1, write_timeout=2)


def estado(linha):
    try:
        return {k.decode(): int(v) for k, v in (c.split(b"=") for c in linha[2:].split(b","))}
    except ValueError:
        return None


def escrever_carga(s, taxa, fim, res):
    linha = b"D" + b"y" * (LINHA_RX - 2) + b"\n"
    inicio = proximo = time.monotonic()
    n = 0
    while time.monotonic() < fim:
        if taxa:
            time.sleep(max(0, proximo - time.monotonic()))
            proximo += 1 / taxa
        s.write(linha)
        n += 1
    s.flush()
    res["tx"] = (n, time.monotonic() - inicio)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--porta", default="/dev/ttyACM0")
    p.add_argument("--periodo", type=int, default=1000, help="us; 0 = ESP não transmite")
    p.add_argument("--bytes", type=int, default=540, help="tamanho da linha ESP -> PC, com o \\n")
    p.add_argument("--log", type=int, default=0, choices=(0, 1, 2, 3))
    p.add_argument("--duracao", type=float, default=60)
    p.add_argument("--sem-leitor", type=float, default=0)
    p.add_argument("--rx", type=int, help="linhas/s de 1024 bytes PC -> ESP; 0 = sem limite")
    p.add_argument("--amostra", help="grava os primeiros 20 kB crus neste arquivo")
    a = p.parse_args()

    s = abrir(a.porta)
    s.write(b"\nP\n")
    time.sleep(0.3)
    s.reset_input_buffer()
    s.write(f"G {a.periodo} {a.log} {a.bytes}\n".encode())
    if a.sem_leitor:
        s.flush()
        s.close()
        time.sleep(a.sem_leitor)
        s = abrir(a.porta)

    fim = time.monotonic() + a.duracao
    res = {}
    escritor = None
    if a.rx is not None:
        escritor = threading.Thread(target=escrever_carga, args=(s, a.rx, fim, res))
        escritor.start()

    resto = cru = b""
    linhas = bytes_s = tortas = perdidas = logs = log_inteiros = 0
    anterior = t_ant = t_ini = None
    maior = 0.0
    intervalos = []
    estados = []
    primeira = True
    while time.monotonic() < fim:
        bloco = s.read(max(1, s.in_waiting))
        agora = time.monotonic()
        if len(cru) < 20000:
            cru += bloco
        if not bloco:
            continue
        *completas, resto = (resto + bloco).split(b"\n")
        if primeira and completas:
            completas, primeira = completas[1:], False  # pode começar no meio de uma linha
        for linha in completas:
            if linha.startswith(b"S,") and len(linha) == a.bytes - 1 and linha.endswith(b"x"):
                n = int(linha[2:12])
                if anterior is not None:
                    perdidas += n - anterior - 1
                    d = agora - t_ant
                    intervalos.append(d)
                    maior = max(maior, d)
                else:
                    t_ini = agora
                anterior, t_ant = n, agora
                linhas += 1
                bytes_s += a.bytes
            elif linha.startswith(b"E,") and estado(linha):
                estados.append((agora, estado(linha)))
            elif b"mensagem de log" in linha and b"S," not in linha:
                logs += 1
                log_inteiros += b"RI-05" in linha
            elif linha.strip():
                tortas += 1

    if a.amostra:
        with open(a.amostra, "wb") as f:
            f.write(cru)
    if escritor:
        escritor.join()
    s.write(b"P\n")
    # Estado final (com a carga PC -> ESP já toda entregue).
    resto = b""
    limite = time.monotonic() + 2.5
    final = None
    while time.monotonic() < limite:
        *completas, resto = (resto + s.read(max(1, s.in_waiting))).split(b"\n")
        for linha in completas:
            if linha.startswith(b"E,") and estado(linha):
                final = estado(linha)
    s.close()

    print(f"periodo={a.periodo} us bytes={a.bytes} log={a.log} duracao={a.duracao} s sem_leitor={a.sem_leitor} s rx={a.rx}")
    if linhas > 1:
        t = t_ant - t_ini
        intervalos.sort()
        print(f"PC: {linhas} linhas, {(linhas - 1) / t:.1f} linhas/s, {(bytes_s - a.bytes) / t / 1000:.1f} kB/s")
        print(f"PC: sequência perdida {perdidas}, linhas estragadas {tortas}")
        print(f"PC: intervalo entre linhas: p99.9 {intervalos[int(len(intervalos) * .999)] * 1000:.2f} ms, "
              f"máximo {maior * 1000:.2f} ms")
    elif a.periodo:
        print(f"PC: só {linhas} linhas inteiras (estragadas {tortas})")
    if a.log:
        print(f"PC: linhas de log {logs}, inteiras {log_inteiros}")
    if len(estados) > 1:
        (_, i), (_, f) = estados[0], estados[-1]
        dt = f["t"] - i["t"]
        ocioso = ((f["ocioso"] - i["ocioso"]) % 2**32) / dt
        print(f"ESP: CPU em uso {100 * (1 - ocioso):.1f} % (na janela de {dt / 1e6:.1f} s)")
        print(f"ESP no 1º estado lido: t={i['t'] / 1e6:.1f} s env={i['env']} rec={i['rec']}")
    if final:
        total = final["env"] + final["rec"]
        media = final["wsoma"] / total if total else 0
        print(f"ESP final: enviadas {final['env']}, recusadas {final['rec']}, ticks atrasados {final['atr']}, "
              f"escrita média {media:.1f} us, máx {final['wmax']} us")
    if a.rx is not None:
        n, dt = res["tx"]
        print(f"PC->ESP: PC escreveu {n} linhas em {dt:.1f} s ({n / dt:.1f} linhas/s, {n * LINHA_RX / dt / 1000:.1f} kB/s)")
        if final:
            print(f"PC->ESP: ESP recebeu {final['rxl']} inteiras, {final['rxe']} erradas, {final['rxb']} bytes")


if __name__ == "__main__":
    main()
