#!/usr/bin/env python3
"""Projeta o FIR de decimação do Módulo 1 (PA-10) e verifica RD-02(d). Só usa a biblioteca padrão.

Método: janela de Kaiser (Oppenheim & Schafer), M = 17 coeficientes, f_os = 15.360 Hz.
Saída: coeficientes em Q15, simétricos e com soma 32768 (ganho CC = 1).
"""
import math

M = 17
F_OS = 15360.0
F_PASSA = 600.0  # RD-02: atenuação máxima de 10 % relativa a 60 Hz
F_REJEITA = 3240.0  # RD-02: rejeição mínima de 40 dB até F_OS / 2
A_DB = 47.0  # estimativa de Kaiser da Seção 5 do TR-01


def i0(x):
    """Função de Bessel modificada de ordem zero, por série de potências."""
    soma = termo = 1.0
    k = 1
    while termo > 1e-12 * soma:
        termo *= (x / (2.0 * k)) ** 2
        soma += termo
        k += 1
    return soma


def beta_kaiser(a_db):
    if a_db > 50.0:
        return 0.1102 * (a_db - 8.7)
    if a_db >= 21.0:
        return 0.5842 * (a_db - 21.0) ** 0.4 + 0.07886 * (a_db - 21.0)
    return 0.0


def projeta(beta, f_corte):
    centro = (M - 1) / 2.0
    wc = 2.0 * math.pi * f_corte / F_OS
    h = []
    for n in range(M):
        x = n - centro
        ideal = wc / math.pi if x == 0 else math.sin(wc * x) / (math.pi * x)
        h.append(ideal * i0(beta * math.sqrt(1.0 - (x / centro) ** 2)) / i0(beta))
    return h


def quantiza_q15(h):
    """Arredonda metade dos coeficientes e espelha; o central absorve o resto para a soma dar 32768."""
    fator = 32768.0 / sum(h)
    meia = [round(c * fator) for c in h[: M // 2]]
    return meia + [32768 - 2 * sum(meia)] + meia[::-1]


def modulo(h, f):
    w = 2.0 * math.pi * f / F_OS
    re = sum(c * math.cos(w * n) for n, c in enumerate(h))
    im = sum(c * math.sin(w * n) for n, c in enumerate(h))
    return math.hypot(re, im)


def main():
    beta = beta_kaiser(A_DB)
    f_corte = (F_PASSA + F_REJEITA) / 2.0
    print(f"A = {A_DB} dB -> beta = {beta:.4f}; f_corte = ({F_PASSA:.0f} + {F_REJEITA:.0f}) / 2 = {f_corte:.0f} Hz")

    h = quantiza_q15(projeta(beta, f_corte))
    print(f"h (Q15, soma {sum(h)}, simetrico: {h == h[::-1]}):")
    print("  " + ", ".join(str(c) for c in h))

    ref = modulo(h, 60.0)
    print("\nf (Hz)   |H| relativo a 60 Hz")
    for f in (60.0, 120.0, 300.0, 600.0, 1200.0, 1920.0):
        print(f"{f:7.0f}  {modulo(h, f) / ref:.4f}  ({20 * math.log10(modulo(h, f) / ref):7.2f} dB)")

    pior_f = max((F_REJEITA + i for i in range(int(F_OS / 2 - F_REJEITA) + 1)), key=lambda f: modulo(h, f))
    pior_db = 20.0 * math.log10(modulo(h, pior_f) / 32768.0)
    print(f"\nRD-02 passagem: |H(600)| / |H(60)| = {modulo(h, 600.0) / ref:.4f} (>= 0,90)")
    print(f"RD-02(d) rejeicao 3240-7680 Hz: pior {pior_db:.2f} dB em {pior_f:.0f} Hz (<= -40 dB)")


if __name__ == "__main__":
    main()
