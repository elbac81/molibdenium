# Bancada do Overdrive

Mede o `fx::Overdrive` do programa contra circuitos de referência simulados no ngspice, e tem o protótipo
em Python do motor de circuito (`Source/Circuito.h`, v0.88). Só corre em Linux (sessão na nuvem); não entra
nos testes do GitHub, mas as tabelas de referência dos testes saem daqui (`tabelas.py`).

## Preparar

1. Compilar o `BactoneTeste` em `build/linux` (ver o `CLAUDE.md`, «Testes em Linux»).
2. `apt-get install -y ngspice` e `pip install numpy scipy numba`.
3. `./preparar.sh`: compila a `bancada_od` (o Overdrive do programa sozinho, de ficheiro para ficheiro) e
   gera a guitarra sintética dos testes.

## Ficheiros

| Ficheiro | O que faz |
| --- | --- |
| `bancada_od.cpp` | passa amostras só pelo `fx::Overdrive` (voz, Drive, Tom, Nível, Graves, Qualidade e os Extras na linha de comandos) |
| `td.py` | chama a `bancada_od` a partir do Python: `od(x, voz=…)`, resposta de sinal pequeno, THD |
| `ref.py` | o circuito de referência no ngspice: `ac(drive, tom)` e `tran(x, sr, drive, tom)` |
| `ref_t.py` | o circuito de referência do Transparente no ngspice: `ac(ganho, tom)` e `tran(x, sr, ganho, tom)` |
| `circuito.py` | o motor de circuito em Python, a mesma conta do `Source/Circuito.h` (redes, matrizes, passo, média por antiderivada): `classico(x, sr, drive, tom)`, `transparente(…)`; à mesma taxa dá o mesmo que o pedal (diferença de -120 dB) |
| `tabelas.py` | as tabelas de referência dos testes (`Testes/TesteOverdrive.h`), do ngspice, já em C++: resposta de sinal pequeno e THD |
| `nivel.py` | as tabelas do Nível dos modos de circuito (`Pedais.cpp`): o que falta em cada ponto para a guitarra sintética ficar a +0,9 dB |
| `proto.py` | o primeiro protótipo (da proposta): o laço resolvido como circuito (trapézio + Newton) e o andar de tom pela equação |
| `compara.py` | o Clássico do programa contra o circuito: resposta, THD, compressão e a guitarra (com o pedal a 1 V por unidade, `volts=1.0`) |
| `partes.py` | quanto do erro do Clássico de antes da v0.88 vinha do andar de tom e quanto vinha do corte estático |
| `ruido.py` | a perda de relação sinal/ruído de cada voz (ponderação A) |
| `curvas.py`, `curvas.json` | as curvas de resposta (hoje, circuito, protótipo) usadas nos gráficos da proposta |
| `proposta.html` | a página com os gráficos e a proposta resumida (as curvas estão copiadas do `curvas.json` para dentro dela) |

## Convenções

- Nos circuitos de referência, 1,0 = 1 V. Desde a v0.88 os modos de circuito do pedal multiplicam a entrada
  pelos volts da escala toda (`td.VOLTS`, 4,36 V: uma placa de 12 dBu) e dividem a saída; para comparar com a
  referência, ou se passa `volts=1.0` ao `td.od`, ou se dá à referência a entrada multiplicada por `td.VOLTS`.
- Drive e Tom de 0 a 1 no `ref.py` e no `proto.py`, de 0 a 10 no `td.py` (os botões do programa); o Drive usa a
  curva A do código (10 % a meio).
- O erro (ESR) é a energia da diferença sobre a energia do circuito, depois de acertar o volume por mínimos
  quadrados e o atraso que sobra, em frações de amostra (`td.esr`); -40 dB quer dizer 1 % em amplitude.

## Quando se mexe num modo de circuito

1. `./preparar.sh` (compila a `bancada_od` com o pedal novo).
2. `python3 compara.py` (o Clássico) e os números do `ref_t.py`: a parecença com a referência.
3. `python3 nivel.py`: o que falta nas tabelas do Nível (soma-se ao que lá está).
4. Se a referência mudou: `python3 tabelas.py` e copiar as tabelas para o `Testes/TesteOverdrive.h`.

## Resultados de 16/12/2026

Estão em `../06-overdrive-proposta.md`. Página com os gráficos: https://claude.ai/artifact/SZMhvteWvuGsq9FKXbspjJ
(é o `proposta.html`; depois de o mudar, publica-se de novo nesse artefacto).
