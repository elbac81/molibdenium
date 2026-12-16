# Bancada do Overdrive

Mede o `fx::Overdrive` do programa contra um circuito de referência simulado no ngspice, e um protótipo
do motor proposto em `../06-overdrive-proposta.md`. Só corre em Linux (sessão na nuvem); não entra nos
testes do GitHub.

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
| `proto.py` | protótipo do motor: o laço resolvido como circuito (trapézio + Newton) e o andar de tom pela equação |
| `compara.py` | o Clássico de hoje contra o circuito: resposta, THD, compressão e a guitarra |
| `partes.py` | quanto do erro vem do andar de tom e quanto vem do corte estático |
| `ruido.py` | a perda de relação sinal/ruído de cada voz (ponderação A) |
| `curvas.py`, `curvas.json` | as curvas de resposta (hoje, circuito, protótipo) usadas nos gráficos da proposta |
| `proposta.html` | a página com os gráficos e a proposta resumida (as curvas estão copiadas do `curvas.json` para dentro dela) |

## Convenções

- 1,0 = 1 V, como o código do pedal assume.
- Drive e Tom de 0 a 1 no `ref.py` e no `proto.py`, de 0 a 10 no `td.py` (os botões do programa); o Drive usa a
  curva A do código (10 % a meio).
- O erro (ESR) é a energia da diferença sobre a energia do circuito, depois de acertar o volume por mínimos
  quadrados; -40 dB quer dizer 1 % em amplitude.

## Resultados de 16/12/2026

Estão em `../06-overdrive-proposta.md`. Página com os gráficos: https://claude.ai/artifact/SZMhvteWvuGsq9FKXbspjJ
(é o `proposta.html`; depois de o mudar, publica-se de novo nesse artefacto).
