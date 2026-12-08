# A régua do amp nativo

O passo 0 do plano de [`pesquisa-amps.md`](pesquisa-amps.md): antes de mexer no amp, ter com que medir.
Feita a 8 dez 2026, sobre a v0.59. **Não muda o programa**: é só o `BactoneTeste` (`Testes/ReguaAmp.h`) e uma
função de teste no amp (`Amp::andarSozinho`, que corre um andar de triodo sozinho).

## Como se usa

```
BactoneTeste --amp-regua [--nam modelo.nam] [--rapido] [--saida relatorio.md]
BactoneTeste --regua                      (só os testes das contas da régua)
python3 Testes/referencia/confere-spice.py build/linux/BactoneTeste     (a referência contra o ngspice)
```

Demora cerca de um minuto (`--rapido`: metade, com menos níveis e só uma válvula medida). Correr **antes e
depois** de cada mudança no amp nativo e comparar as tabelas com a linha de base de baixo.

## O que mede

1. **A entrada em volts e em dBu.** O amp nativo já estava em volts (`Amp::voltsPorUnidade`: 0 dBFS = 2 V de
   pico na grelha do 1.º andar). Isso são **+5,2 dBu** para um seno com os picos a 0 dBFS. Um modelo NAM pode
   dizer nos metadados a quantos dBu correspondeu 0 dBFS na captura (`input_level_dbu`); com `--nam`, a régua
   lê-o e diz o ganho a dar ao modelo para os dois verem a mesma guitarra (`ganho = 5,2 - input_level_dbu`,
   o valor a pôr no `--ganho-nam` do `--compara-nam` e do `--escuta`). Sem esse campo, o modelo entra como está.
2. **Um andar de triodo contra uma referência de circuito.** O andar do amp (a tabela, o condensador de
   acoplamento com o desvio da polarização, o passa-baixo de Miller) contra o mesmo andar resolvido nó a nó.
3. **Rajadas no amp inteiro**: um seno fraco com 0,5 s de seno forte no meio. Quanto o amp comprime, quanto
   encolhe ao longo da nota forte e quanto demora a voltar depois dela.
4. **Fator de crista** (pico contra RMS) da frase da guitarra sintética, com o Drive de 0 a 10.
5. Com `--nam`: as rajadas e a crista do modelo, e o **ESR do nativo contra ele** (com o melhor atraso e ganho).

O **ESR** (*error-to-signal ratio*) é a energia do erro a dividir pela do alvo, a medida com que se treinam
as redes de amps (NAM e outras). Em dB: −20 dB é 0,01, o melhor dos degraus com que o treino do NAM se
classifica; −10 dB é 0,1. «Com pré-ênfase» é o mesmo depois de passar os dois sinais por `y[n] = x[n] − 0,95
x[n−1]`, que pesa os agudos (onde o ouvido dá pelo erro e a energia é pouca). O ESR também castiga diferenças
que não se ouvem (um desvio de fase): lê-se com isso em conta.

## A referência de circuito

```
entrada ──Cc──(a)──Rs──(g)        B+ ──Rp──(p) ── saída
               │         válvula: Ia (placa→cátodo), Ig (grelha→cátodo)
               Rg                  (k) ── Rk ║ Ck ── massa
               │                   Cgp entre a grelha e a placa, Cgk entre a grelha e o cátodo
             massa
```

`reguaAmp::resolve` resolve as quatro tensões (a, grelha, cátodo, placa) em cada amostra, a 768 kHz: a regra
dos trapézios nos condensadores e o método de Newton, a partir do ponto de repouso. As válvulas: a do amp
(Koren com a grelha de Child-Langmuir) ou o triodo de Dempwolf e Zölzer (DAFx 2011) com os três conjuntos de
parâmetros de 12AX7 medidas que estão no AudioTK (BSD). É código nosso; o que vem das fontes são as equações
e os números (ver `pesquisa-amps.md`).

Corre fora do programa, sem pressa: serve para dizer **o que o circuito faria**, não para ir para o áudio.

**Conferida com o ngspice** (`Testes/referencia/confere-spice.py`: o mesmo circuito com as mesmas leis da
válvula escritas como fontes de corrente). A diferença na tensão da placa:

| Caso | ESR | Maior diferença |
| --- | ---: | ---: |
| andar quente, Ck 22 µF, seno de 220 Hz a 10 V | −95,4 dB | 0,09 V em 103 V de pico |
| andar frio (sem Ck), seno de 220 Hz a 3 V | −129,2 dB | menos de 1 mV em 24 V |
| andar quente, Ck 22 µF, rajada (0,3 V com 0,15 s a 20 V) | −90,9 dB | 0,17 V em 129 V |

O ngspice não está nos PCs nem no GitHub: confere-se à mão quando se mexe no `resolve` ou nas válvulas. Os
testes de todos os dias (`testaReguaAmp`) guardam o resto: as contas do ESR e dos dBu, a descida para
48 kHz, o repouso e o ganho da referência contra a tabela do amp, e o andar do amp contra a referência com
as mesmas hipóteses.

## O que a régua já disse (8 dez 2026)

1. **As contas dos andares estão certas.** Com o que o amp assume (cátodo parado, Miller à saída), os andares
   «quente» e «médio» seguem o circuito a **−42 a −53 dB** em todos os níveis, de 0,1 a 30 V. O anti-aliasing
   e a tabela não são o problema.
2. **O andar «frio» está errado com sinal forte.** É o 2.º andar do Lead A (cátodo de 10 kΩ sem
   condensador). A tabela faz a corrente de grelha contra o cátodo **em repouso**, mas nesse andar o cátodo
   sobe com a grelha (segue-a a cerca de 80 %): no circuito a grelha só conduz perto dos +14 V, no amp conduz aos +2 V.
   Resultado: **−22 dB aos 3 V, −5 dB aos 10 V, −3 dB aos 30 V**; e depois de uma nota forte o andar do amp
   fica calado 20 dB durante 10 ms (bloqueio) e o circuito não. A prova: com a referência a fazer a corrente
   de grelha como a tabela, volta a bater (−52 / −49 / −45 dB). No circuito este andar corta quase só de um
   lado (a placa sobe 23 V e pára, e desce 118 V antes de a grelha conduzir: é para isso que serve um andar
   frio); no amp corta dos dois. **Corrigir muda o som do Lead A**: fica
   para o passo seguinte, com medidas e escuta.
3. **O condensador do cátodo conta na nota a seguir, não na nota.** Com um seno parado a diferença é pequena
   (−28 a −40 dB) e parte dela é um desvio de fase que não se ouve. Mas depois de uma nota forte o circuito
   **volta mais depressa**: 30 ms depois, o andar do amp ainda está a **−11 dB** e o circuito a **−4 dB**
   (o cátodo desce de 1,2 V para 0,8 V durante a nota forte, e para 0,35 V enquanto a válvula fica cortada a
   seguir: com o cátodo mais baixo, a válvula volta a conduzir mais cedo). É o que o passo 2 do
   plano (andares com estado) resolve, e liga-se aos pedidos de «mais ataque na palhetada»: a nota a seguir a
   um acorde forte sai hoje mais apagada do que num amp.
4. **O Miller fixo muda a forma, não o brilho.** Com pouco sinal bate (−40 dB); com 30 V e pré-ênfase fica
   a −19 dB. Mas o nível dos agudos é o mesmo (0,0 dB de diferença em todos os níveis): o que muda é a forma
   dos cantos da onda (no circuito o filtro está antes da válvula e muda com o ganho; no amp está depois e é
   fixo). Efeito pequeno; não é por aqui.
5. **Outra 12AX7 dá −25 a −36 dB** (−17 a −25 com pré-ênfase) contra a de Koren, com o ganho acertado. É a
   medida de quanto duas válvulas diferem: **o que ficar abaixo disso está dentro da tolerância de uma
   válvula**. Por isso trocar a corrente de grelha pela de Dempwolf (passo 1) vale menos do que os pontos 2 e 3.
6. **O amp inteiro** (tabelas de baixo): com o Drive alto encolhe 4 a 5 dB entre os 50 e os 450 ms de uma
   nota forte parada, e 50 ms depois dela o seno fraco sai 1 a 3,5 dB **acima** do que estava. O fator de
   crista **sobe** com o Drive no Crunch e no Lead (12 → 16 dB no Lead A), quando num amp costuma descer:
   provavelmente são os picos da palhetada (o seguidor de ataque das v0.54 e v0.59), medidos antes do limitador. **Falta a comparação com uma
   captura a sério** para saber quanto disto está certo: correr com `--nam` num PC com os modelos.

## Limites

- Aqui (sessão na nuvem) não há modelos NAM nem a DI de referência: a parte 5 e a comparação da crista e das
  rajadas com um amp verdadeiro ficam por correr num PC (`--nam`).
- A guitarra é a sintética dos testes; as rajadas são senos. Servem para comparar versões, não para dizer
  como soa.
- A referência é de **um andar**. O seguidor de cátodo, o inversor de fase e as válvulas de potência ainda
  não têm referência (passos 3 e 4 do plano).
- As válvulas de Dempwolf foram tiradas do código do AudioTK; o artigo não foi aberto (a rede daqui não deixa).

## Linha de base: v0.59

Tirada com `BactoneTeste --amp-regua` em Linux (Tonedraw 0.59.0, 48 kHz).

### Entrada

- 0 dBFS são 2.00 V de pico na grelha do 1.º andar: um seno com os picos a 0 dBFS são +5.2 dBu.

### Um andar de triodo contra a referência de circuito

ESR em dB (10 log10 do erro a dividir pelo sinal; -20 dB = 0,01, o melhor degrau do treino do NAM; entre parênteses, com pré-ênfase). Seno de 220 Hz, medido depois de 0,2 s, sem a contínua (as duas saídas por um passa-altos de 20 Hz, como as vê o andar seguinte).

- «Igual»: a referência com o que o amp assume (o cátodo parado nos andares com condensador; o Miller à saída): mede só as contas.
- «Ck 22 µF»: o condensador do cátodo a carregar, e quanto o cátodo se mexe.
- «Miller»: as capacidades da válvula dentro do circuito, contra o passa-baixo fixo do amp posto no corte que elas dão com pouco sinal.
- «Dempwolf»: uma 12AX7 medida em vez da de Koren, com o ganho acertado (compara a forma, não o nível).

| Andar | Pico à entrada | Igual | Ck 22 µF | Cátodo mexe | Miller | Dempwolf 1 | Dempwolf 2 | Dempwolf 3 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| quente | 0.1 V | -52.6 (-52.1) | -35.0 (-35.0) | 0.00 V | -39.5 (-39.5) | -46.7 (-44.7) | -50.4 (-49.0) | -50.0 (-48.5) |
| quente | 0.3 V | -52.6 (-52.3) | -35.0 (-35.0) | 0.02 V | -39.5 (-39.5) | -38.3 (-36.0) | -44.3 (-42.2) | -43.5 (-41.4) |
| quente | 1.0 V | -52.4 (-49.6) | -34.3 (-34.1) | 0.07 V | -39.8 (-39.3) | -27.8 (-25.4) | -35.2 (-32.1) | -34.8 (-32.3) |
| quente | 3.0 V | -50.3 (-45.1) | -28.3 (-21.4) | 0.36 V | -42.9 (-32.4) | -25.3 (-18.8) | -31.4 (-23.1) | -35.7 (-24.6) |
| quente | 10.0 V | -45.9 (-36.2) | -30.5 (-19.5) | 0.53 V | -40.4 (-24.6) | -28.1 (-17.5) | -35.0 (-22.1) | -35.7 (-23.5) |
| quente | 30.0 V | -42.3 (-28.9) | -35.9 (-21.8) | 0.55 V | -37.9 (-18.8) | -28.0 (-18.2) | -28.8 (-18.5) | -28.2 (-19.3) |
| médio | 0.1 V | -52.6 (-51.7) | -36.0 (-36.0) | 0.00 V | -40.2 (-40.2) | -45.1 (-43.0) | -50.2 (-48.6) | -49.6 (-47.9) |
| médio | 0.3 V | -52.6 (-52.2) | -36.0 (-36.0) | 0.02 V | -40.2 (-40.1) | -36.3 (-34.0) | -44.1 (-42.0) | -42.9 (-40.7) |
| médio | 1.0 V | -52.6 (-52.5) | -32.7 (-32.6) | 0.08 V | -40.1 (-39.8) | -26.5 (-24.2) | -37.7 (-34.6) | -35.4 (-32.8) |
| médio | 3.0 V | -50.7 (-45.9) | -38.0 (-33.0) | 0.11 V | -41.6 (-32.8) | -25.7 (-19.4) | -29.2 (-22.5) | -33.6 (-24.6) |
| médio | 10.0 V | -46.3 (-37.1) | -34.5 (-23.8) | 0.40 V | -38.9 (-24.5) | -28.5 (-17.8) | -33.4 (-21.3) | -35.6 (-23.1) |
| médio | 30.0 V | -42.6 (-29.6) | -40.4 (-26.7) | 0.42 V | -36.4 (-18.3) | -28.5 (-18.2) | -29.2 (-18.3) | -28.9 (-19.2) |
| frio | 0.1 V | -52.6 (-52.6) | — | — | -50.2 (-50.2) | -52.5 (-52.3) | -52.6 (-52.6) | -52.6 (-52.6) |
| frio | 0.3 V | -52.6 (-52.6) | — | — | -50.2 (-50.2) | -51.2 (-50.4) | -52.5 (-52.3) | -52.4 (-52.2) |
| frio | 1.0 V | -52.6 (-52.6) | — | — | -50.2 (-50.2) | -45.2 (-43.2) | -51.1 (-50.2) | -50.4 (-49.3) |
| frio | 3.0 V | -22.1 (-19.2) | — | — | -22.2 (-19.2) | -26.5 (-20.4) | -27.1 (-20.8) | -27.0 (-20.8) |
| frio | 10.0 V | -4.8 (-4.3) | — | — | -4.8 (-4.3) | -12.1 (-5.7) | -12.5 (-6.0) | -12.4 (-5.9) |
| frio | 30.0 V | -2.8 (-2.5) | — | — | -2.8 (-2.5) | -12.1 (-2.0) | -12.1 (-1.9) | -11.9 (-1.8) |

O andar frio (sem condensador no cátodo) contra a referência com a corrente de grelha feita como na tabela do amp (contra o cátodo em repouso, em vez do cátodo que sobe com a grelha): 3 V: -52.4 dB; 10 V: -48.6 dB; 30 V: -44.6 dB.

O Miller no andar quente, os agudos do andar do amp contra os do circuito (o nível com pré-ênfase; negativo: o amp mais escuro): 1 V: +0.1 dB; 3 V: 0.0 dB; 10 V: 0.0 dB; 30 V: -0.0 dB.

Rajada (seno de 220 Hz a 0,3 V, com 0,15 s a 20 V no meio): o que o andar guarda de uma nota para a seguinte. «ESR»: durante a nota forte e depois dela (até 0,25 s depois). «Volta»: o seno fraco 10, 30, 60 e 150 ms depois da nota forte, contra antes dela, no andar do amp / na referência (-90: calado).

| Andar | Referência | ESR durante | ESR depois | Volta 10 ms | 30 ms | 60 ms | 150 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| quente | igual | -43.6 (-31.4) | -53.7 (-53.1) | -28.0 / -28.0 | -11.2 / -11.2 | -0.7 / -0.7 | -0.0 / -0.0 |
| quente | Ck 22 µF | -35.0 (-21.9) | -11.1 (-11.7) | -28.0 / -27.9 | -11.2 / -3.9 | -0.7 / +0.2 | -0.0 / 0.0 |
| quente | Miller | -38.8 (-20.7) | -40.9 (-40.5) | -28.0 / -27.9 | -11.2 / -11.1 | -0.7 / -0.7 | -0.0 / -0.0 |
| quente | Dempwolf 1 | -27.3 (-17.8) | -21.8 (-22.0) | -28.0 / -27.4 | -11.2 / -8.4 | -0.7 / -0.3 | -0.0 / -0.0 |
| médio | igual | -43.9 (-32.2) | -53.9 (-53.0) | -26.1 / -26.1 | -12.3 / -12.3 | -0.8 / -0.8 | -0.0 / -0.0 |
| médio | Ck 22 µF | -40.6 (-27.8) | -10.9 (-11.4) | -26.1 / -26.0 | -12.3 / -4.4 | -0.8 / +0.6 | -0.0 / 0.0 |
| médio | Miller | -37.2 (-20.4) | -41.8 (-41.4) | -26.1 / -26.0 | -12.3 / -12.2 | -0.8 / -0.8 | -0.0 / -0.0 |
| médio | Dempwolf 1 | -28.0 (-17.9) | -24.4 (-24.5) | -26.1 / -26.1 | -12.3 / -12.1 | -0.8 / -0.3 | -0.0 / -0.0 |
| frio | igual | -3.0 (-2.6) | -2.9 (-1.9) | -20.5 / +1.2 | -1.0 / -0.2 | -0.1 / -0.0 | -0.0 / -0.0 |
| frio | Miller | -3.0 (-2.6) | -2.9 (-1.9) | -20.6 / +1.2 | -1.0 / -0.2 | -0.1 / -0.0 | -0.0 / -0.0 |
| frio | Dempwolf 1 | -10.3 (-2.8) | -3.1 (-2.0) | -20.5 / +1.3 | -1.0 / -0.1 | -0.1 / -0.0 | -0.0 / -0.0 |

### Rajadas (o amp inteiro)

Seno de 240 Hz a -30 dBFS com 0,5 s a -6 dBFS no meio. «Ataque»: o nível 5 e 50 ms depois de a nota forte entrar, contra o fim dela (positivo: o princípio sai mais alto e depois o amp encolhe). «Volta»: o seno fraco 5, 50 e 500 ms depois da nota forte, contra antes dela (negativo: o amp ainda está encolhido). «Compressão»: o ganho da nota forte (no fim dela) contra o do seno fraco. Mede-se só a componente de 240 Hz.

| Canal | Drive | Compressão | Ataque 5 ms | 50 ms | Volta 5 ms | 50 ms | 500 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| clean A | 4 | -0.0 | 0.0 | 0.0 | +2.5 | 0.0 | -0.0 |
| clean A | 7 | +1.2 | +2.6 | +2.2 | +5.1 | +2.9 | +0.3 |
| clean A | 10 | -10.6 | +5.6 | +4.1 | -6.0 | +3.5 | 0.0 |
| clean B | 4 | -4.2 | +1.2 | +0.1 | -4.8 | 0.0 | 0.0 |
| clean B | 7 | -13.8 | +3.1 | +2.2 | -9.3 | +2.8 | +0.3 |
| clean B | 10 | -21.0 | +4.4 | +4.1 | -16.8 | +3.4 | 0.0 |
| crunch A | 4 | -7.1 | +4.3 | +2.6 | -1.9 | +0.1 | -0.1 |
| crunch A | 7 | -19.6 | +6.0 | +4.5 | -11.2 | +1.0 | 0.0 |
| crunch A | 10 | -20.7 | +5.3 | +4.6 | -12.2 | +1.9 | 0.0 |
| crunch B | 4 | -12.4 | +3.8 | +2.6 | -5.9 | +0.1 | -0.1 |
| crunch B | 7 | -22.2 | +5.9 | +4.5 | -9.7 | +1.1 | 0.0 |
| crunch B | 10 | -23.7 | +6.1 | +4.6 | -17.2 | +1.9 | 0.0 |
| lead A | 4 | -19.9 | +3.7 | +2.6 | -11.3 | -1.0 | -0.1 |
| lead A | 7 | -22.4 | +5.2 | +4.4 | -1.9 | +1.0 | 0.0 |
| lead A | 10 | -22.2 | +4.9 | +4.4 | -1.5 | +1.5 | 0.0 |
| lead B | 4 | -14.7 | +4.4 | +2.6 | -6.1 | 0.0 | -0.1 |
| lead B | 7 | -22.3 | +5.3 | +4.4 | -9.0 | +1.1 | 0.0 |
| lead B | 10 | -22.4 | +4.9 | +4.3 | -9.3 | +2.2 | 0.0 |

### Fator de crista (a frase da guitarra sintética, picos a -6 dBFS)

A guitarra sozinha: pico -6.0 dBFS, crista 16.3 dB. Em cada célula: crista (dB) / pico à saída do amp (dBFS, antes do Master e do limitador).

| Canal | D0 | D2 | D4 | D6 | D8 | D10 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| clean A | 19.3 / -0.4 | 19.2 / +1.5 | 18.9 / +4.1 | 17.1 / +4.4 | 15.6 / +4.3 | 16.9 / +5.2 |
| clean B | 17.9 / -1.4 | 17.1 / -0.0 | 14.9 / +0.3 | 13.8 / +1.5 | 15.9 / +4.2 | 17.6 / +5.4 |
| crunch A | 16.2 / -0.8 | 15.9 / +0.9 | 15.2 / +2.9 | 16.2 / +4.4 | 17.5 / +5.2 | 18.0 / +5.0 |
| crunch B | 12.6 / -5.3 | 12.3 / -4.2 | 13.5 / -1.7 | 13.9 / +0.1 | 15.7 / +2.3 | 16.6 / +3.1 |
| lead A | 11.8 / -1.6 | 12.5 / -0.6 | 14.2 / +1.0 | 14.5 / +0.8 | 15.3 / +1.6 | 16.1 / +2.0 |
| lead B | 13.8 / +0.8 | 14.5 / +2.4 | 15.7 / +4.8 | 16.3 / +6.1 | 16.7 / +6.8 | 16.5 / +6.5 |
