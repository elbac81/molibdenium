# Tone Draw — Amp nativo (Clean, Crunch, Lead)

3 dez 2026

## Para que serve

Em cada canal escolhe-se um modelo NAM **ou** o amp nativo: um amplificador de válvulas modelado no
próprio programa, sem ficheiro nenhum. Serve para quem ainda não tem capturas, para portáteis fracos (gasta
8 vezes menos CPU do que um NAM WaveNet standard) e para ter três sons de origem que reagem aos botões do amp.
A cabine continua a ser a IR do canal, como com um NAM. O código está em `Source/AmpNativo.h/.cpp`; os testes
em `Testes/TesteAmpNativo.h` (`BactoneTeste --amp-nativo` mostra as medidas).

## O circuito

Cada canal é uma cadeia de andares, todos sobreamostrados (4x; 2x na poupança de CPU, com os filtros de meia
banda do JUCE, como o Overdrive):

```
entrada → [triodo 1] → Drive (+ condensador de brilho) → [triodo 2] … → tone stack → andar de potência → saída
```

### Triodos (12AX7)

- Corrente de placa pelo modelo de **N. Koren** («Improved VT models for SPICE simulations», 1996):
  μ = 100, ex = 1,4, kG1 = 1060, kP = 600, kVB = 300.
- Cada andar resolve-se contra a **reta de carga** (alimentação, resistência de placa, resistência de cátodo)
  por bisseção, **uma vez no arranque**, para uma tabela de 4097 pontos: a saída, a sua antiderivada exata
  (trapézios) e a corrente de grelha. No áudio só se lê a tabela.
- **Corrente de grelha** pela lei de Child-Langmuir (com o potencial de contacto de 0,2 V), contra a
  resistência que alimenta a grelha: prende os picos positivos (a assimetria que dá os harmónicos pares).
- **Bias shift / blocking**: a mesma corrente carrega o condensador de acoplamento (o estado do passa-altos),
  e o ponto de repouso desliza com a nota; ao tocar forte o som «encolhe» e recupera (Pakarinen e Yeh, «A review
  of digital techniques for modeling vacuum-tube guitar amplifiers», Computer Music Journal, 2009; J. Macak,
  «Real-time digital simulation of guitar amplifiers as audio effects», tese, Brno, 2012).
- Entre andares: o condensador de acoplamento (passa-altos), o **cátodo mal desacoplado** (perde-se ganho
  abaixo de uma frequência: aperta os graves no Lead) e a **capacidade de Miller** (passa-baixo).
- **Anti-aliasing por antiderivada** de 1.ª ordem (Parker, Zavalishin e Le Bivic, «Reducing the aliasing of
  nonlinear waveshaping using continuous-time convolution», DAFx 2016), com a antiderivada da tabela.

Três tipos de andar: «quente» (250 V, 100 kΩ, 1,5 kΩ desacoplado), «médio» (280 V, 100 kΩ, 2,7 kΩ) e «frio»
(250 V, 100 kΩ, 10 kΩ sem condensador: pouco ganho, corta cedo, como o andar frio dos amps de alto ganho).

### Tone stack

O tone stack passivo de graves, médios e agudos com a função de transferência de 3.ª ordem de **D. T. Yeh e
J. O. Smith** («Discretization of the '59 Fender Bassman tone stack», DAFx 2006), discretizada pela
transformação bilinear à taxa de dentro. Os potenciómetros alisam-se e os coeficientes refazem-se de 32 em 32
amostras. Graves com curva logarítmica, médios e agudos lineares. Cada canal tem os seus componentes:

| Canal | R1 | R2 | R3 | R4 | C1 | C2 | C3 | Carácter |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Clean | 250k | 250k | 10k | 100k | 250p | 100n | 47n | médios cavados (11 dB a meio), brilhante |
| Crunch | 220k | 1M | 22k | 33k | 470p | 22n | 22n | médios presentes |
| Lead | 220k | 1M | 50k | 22k | 330p | 22n | 22n | quase plano, médios à frente (2,5 dB) |

### Andar de potência

- Push-pull quase simétrico: `tanh(v + a) − tanh(a)` (pouca assimetria, a das válvulas desemparelhadas), com
  anti-aliasing por antiderivada (`log cosh`).
- **Sag**: um envelope (ataque 8 ms, queda 150 ms) baixa o teto quando se toca forte; comprime e «respira».
- **Realimentação negativa** (com uma amostra de atraso). A **Presença** tira realimentação nos agudos e a
  **Ressonância** à volta dos 90-100 Hz (um passa-banda): sobem esses sítios e soltam o andar.
- O transformador de saída: passa-baixo a 11 kHz e um bloqueio de DC.

## Os canais

| | Andares | Drive | Notas |
| --- | --- | --- | --- |
| Clean | 2 quentes | depois do 1.º | condensador de brilho (mais agudos com o Drive baixo), muita realimentação |
| Crunch | 2 médios, cátodo parcialmente desacoplado | depois do 1.º | tone stack no fim do pré, sag alto: muito dinâmico |
| Lead | quente, frio, quente, quente | depois do 1.º | graves apertados (cátodo e acoplamentos), Miller a 6-16 kHz, sag baixo |

## Botões

Drive, Graves, Médios, Agudos e Master do canal (os mesmos do NAM; o Master é o volume da saída, como com um
NAM). Presença, Ressonância e Potência (quanto o pré empurra o andar de potência) estão no «Ajustar ›» do
canal, são globais (os três canais partilham) e só contam no amp nativo. O Gate é o mesmo.

## Medidas (Linux, 48 kHz, bloco de 256; `BactoneTeste --amp-nativo`)

Ver o `LEIA-ME.md` (Novidades) para os números. Em resumo: o volume com o Drive a 4 fica a ±0,6 dB de um
NAM WaveNet standard, o CPU fica em 120-180 µs (4x) ou 60-80 µs (2x) contra ~1400 µs do NAM, o aliasing com
o Drive a 10 fica abaixo de -50 dB a 4x (o Lead, o pior, -49,6 dB a 4,5 kHz), e o tone stack digital segue o
analógico ao décimo de dB.

## O que não está feito / limites

- Nunca ouvido com uma guitarra a sério: os valores dos componentes vêm dos circuitos clássicos e foram
  acertados com a guitarra sintética dos testes (volume, THD e dinâmica).
- Sem modelação do transformador de saída além do passa-baixo, nem de interação entre o andar de potência e o
  altifalante (a impedância da coluna): a IR é estática.
- Os triodos são curvas estáticas com memória só nos condensadores (sem a capacidade de grelha a variar com a
  tensão). Um modelo em WDF com o Newton em cada amostra seria mais fiel e gastaria várias vezes mais.
- Nada de nomes de marcas: os canais chamam-se Clean, Crunch e Lead.
