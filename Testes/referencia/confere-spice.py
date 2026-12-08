#!/usr/bin/env python3
# Confere a referência de circuito da régua do amp (Testes/ReguaAmp.h) com um simulador de circuitos a
# sério: o ngspice. Não entra nos testes normais (o ngspice não está nos PCs nem no GitHub): corre-se à
# mão quando se mexe em 'reguaAmp::resolve' ou nas válvulas.
#
#   python3 Testes/referencia/confere-spice.py build/linux/BactoneTeste
#
# O programa de testes despeja três casos (BactoneTeste --regua-despeja pasta); para cada um faz-se aqui
# o mesmo circuito no ngspice (as mesmas leis da válvula, escritas como fontes de corrente), corre-se e
# compara-se a tensão da placa. Sai com erro se algum caso ficar acima de -60 dB.
import pathlib
import subprocess
import sys
import tempfile

import numpy as np


def subida(t0, rampa):
    return f"((time <= {t0}) ? 0 : ((time >= {t0 + rampa}) ? 1 : (0.5 - 0.5*cos(pi*(time - {t0})/{rampa}))))"


def expressao(sinal):
    partes = sinal.split(":")
    if partes[0] == "seno":
        hz, pico = map(float, partes[1:])
        return f"{pico}*{subida(0.0, 0.005)}*sin(2*pi*{hz}*time)"
    hz, fraco, forte, t0, t1 = map(float, partes[1:])
    return (f"({fraco} + {forte - fraco}*({subida(t0, 0.001)} - {subida(t1, 0.001)}))"
            f"*{subida(0.0, 0.005)}*sin(2*pi*{hz}*time)")


def netlist(par, saida):
    # A corrente de placa de Koren (12AX7) e a de grelha de Child-Langmuir, como em Source/AmpNativo.cpp.
    arg = "(600*(1/100 + v(g,k)/sqrt(300 + v(p,k)*v(p,k))))"
    e1 = f"(v(p,k)/600*(ln(1 + exp(min({arg}, 30))) + max({arg} - 30, 0)))"
    passo = 1.0 / float(par["fs"])
    linhas = [
        "* Um andar de triodo da regua do amp",
        f"Bin in 0 V = {expressao(par['sinal'])}",
        f"Cc in a {par['cc']}",
        f"Rg a 0 {par['rg']}",
        f"Rs a g {par['rs']}",
        f"Vb bp 0 {par['bMais']}",
        f"Rp bp p {par['rp']}",
        f"Rk k 0 {par['rk']}",
    ]
    if float(par["ck"]) > 0.0:
        linhas.append(f"Ck k 0 {par['ck']}")
    linhas += [
        f"Bia p k I = (v(p,k) > 0) ? (2*pwr({e1}, 1.4)/1060) : 0",
        "Big g k I = (v(g,k) > -0.2) ? (2e-4*pwr(v(g,k) + 0.2, 1.5)) : 0",
        ".options method=trap reltol=1e-6 abstol=1e-13 vntol=1e-8 chgtol=1e-16",
        ".control",
        "set wr_singlescale",
        "set numdgt=12",
        f"tran {passo} {par['duracao']} 0 {passo}",
        f"wrdata {saida} v(in) v(p) v(k)",
        ".endc",
        ".end",
    ]
    return "\n".join(linhas) + "\n"


def main():
    if len(sys.argv) < 2:
        print(__doc__ or "uso: confere-spice.py caminho/para/BactoneTeste")
        return 2
    pior = -1000.0
    with tempfile.TemporaryDirectory() as tmp:
        pasta = pathlib.Path(tmp)
        subprocess.run([sys.argv[1], "--regua-despeja", str(pasta)], check=True)
        for csv in sorted(pasta.glob("*.csv")):
            with open(csv, encoding="utf-8") as f:
                par = dict(p.split("=", 1) for p in f.readline().lstrip("# ").split())
            t, vin, placa = np.loadtxt(csv, delimiter=",", skiprows=1, unpack=True)
            cir, dados = pasta / (csv.stem + ".cir"), pasta / (csv.stem + ".txt")
            cir.write_text(netlist(par, dados), encoding="utf-8")
            r = subprocess.run(["ngspice", "-b", str(cir)], capture_output=True, text=True)
            if not dados.exists():
                print(r.stdout[-2000:], r.stderr[-2000:])
                print(f"{csv.stem}: o ngspice não correu")
                return 1
            ts, vins, vps, vks = np.loadtxt(dados, unpack=True)
            vp0, vk0 = vps[0], vks[0]
            spice = np.interp(t, ts, vps) - vp0
            entrada = np.max(np.abs(np.interp(t, ts, vins) - vin))
            esr = 10.0 * np.log10(np.sum((placa - spice) ** 2) / np.sum(spice ** 2))
            pior = max(pior, esr)
            print(f"{csv.stem}: repouso placa {vp0:.3f} V (a régua {float(par['vp0']):.3f}), cátodo {vk0:.4f} V "
                  f"(a régua {float(par['vk0']):.4f}); entrada igual a menos de {entrada:.1e} V; "
                  f"placa: ESR {esr:.1f} dB, maior diferença {np.max(np.abs(placa - spice)):.3f} V "
                  f"em {np.max(np.abs(spice)):.1f} V de pico; {len(ts)} passos do ngspice")
    print("Confere." if pior < -60.0 else "NÃO confere (acima de -60 dB).")
    return 0 if pior < -60.0 else 1


if __name__ == "__main__":
    sys.exit(main())
