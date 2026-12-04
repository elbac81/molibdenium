# Tone Draw — Amp nativo (Clean, Crunch, Lead)

3 dez 2026 (andar de potência, ADAA de 2.ª ordem, brilho e dinâmica do Lead: v0.42)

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
- **Anti-aliasing por antiderivada de 2.ª ordem** (Bilbao, Esqueda, Parker e Välimäki, «Antiderivative
  antialiasing for memoryless nonlinearities», IEEE Signal Processing Letters, 2017): a tabela é linear por
  troços, por isso a 1.ª antiderivada é quadrática e a 2.ª cúbica em cada troço, e as duas guardam-se exatas
  (uma só procura dá as duas e a da corrente de grelha). A corrente de grelha fica com a de 1.ª ordem
  (Parker, Zavalishin e Le Bivic, DAFx 2016). Perto de duas entradas iguais usa-se o valor no ponto médio.
  Atrasa meia amostra a mais à taxa de dentro (um oitavo de amostra a 4x): não se reporta.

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

```
x → (1+β)x − β·fb → sag → push-pull (tabela, ADAA 2.ª ordem) → transformador → carga da coluna → 11 kHz ─┬→ saída
                                                                                                        └→ fb (Presença, Ressonância)
```

- **Push-pull com distorção de cruzamento**: `P(v) = tanh(g(v) + a) − tanh(a)`, com
  `g(v) = v − k·w·tanh(v/w)` e w = 0,04: perto de zero o ganho cai (as duas válvulas em classe AB quase
  cortadas), o que dá harmónicos ímpares que **sobem quando se toca baixo** (o 3.º a 1 kHz fica 10-20 dB
  mais alto com 0,05 do que com 0,2 de amplitude). k: Clean 0,06, Crunch e Lead 0,1; a pequena assimetria
  (a = 0,05/0,12/0,08) é a das válvulas desemparelhadas. Tabela de 8193 pontos em ±8, com a antiderivada de
  2.ª ordem como os triodos.
- **Sag**: um envelope (ataque 8 ms, queda 150 ms) da tensão de placa baixa o teto quando se toca forte;
  comprime e «respira».
- **Transformador de saída que satura nos graves**: o fluxo é o integral da tensão no primário (normalizado
  a 100 Hz); a corrente de magnetização (`trW·(ψ + trB·ψ³)`) rouba tensão ao primário quando o fluxo cresce,
  e o fluxo cresce com o inverso da frequência. Resultado: o 3.º harmónico de uma nota a 50 Hz fica 13-20 dB
  acima do de 100 Hz com a mesma amplitude, e os graves comprimem antes dos agudos, como num transformador
  real. Um passa-altos natural (a indutância de magnetização) vem do mesmo termo.
- **Carga da coluna**: o altifalante não é uma resistência. `Z(s) = Re + (R‖L‖C da ressonância) + (Le‖Rl)`,
  com ressonância a 85-100 Hz (Q 2-2,5, pico 2,5-3,5× Re) e subida da bobina a partir de 1,2-1,5 kHz (até 2×).
  A saída do andar vê `H = Z/(Z + Zo)` (Zo, a impedância de saída sem realimentação; normalizado a 1 kHz),
  um filtro de 3.ª ordem pela transformação bilinear. Fica **dentro da realimentação**: com muita
  realimentação (Clean) a curva quase desaparece, com pouca (Crunch) fica mais à vista — o que se passa num
  amp a sério. Com os botões a meio, para sinal pequeno: Clean +2,7 dB a 100 Hz e +2,1 dB a 5 kHz, Crunch
  +3,6/+2,3, Lead +3,6/+2,6 (antes, tudo plano a ±1 dB).
- **Realimentação negativa** (com uma amostra de atraso, tirada à saída do filtro de 11 kHz). A **Presença**
  tira realimentação nos agudos e a **Ressonância** à volta dos 90-100 Hz (um passa-banda): sobem esses
  sítios em cima da curva da coluna. De 0 a 10: Ressonância +2,4/+2,1/+3,6 dB a 90 Hz, Presença
  +2,5/+1,9/+2,6 dB a 5 kHz (Clean/Crunch/Lead), sem mexer a 1 kHz (< 0,5 dB). No Crunch é menos porque tem
  pouca realimentação para tirar.
- O passa-baixo a 11 kHz (as capacidades do transformador) e um bloqueio de DC.

## Os canais

| | Andares | Drive | Notas |
| --- | --- | --- | --- |
| Clean | 2 quentes | depois do 1.º | sem brilho (v0.46; antes 200 pF), muita realimentação |
| Crunch | 2 médios, o 1.º com o cátodo parcialmente desacoplado | depois do 1.º | sem brilho (v0.46; antes 120 pF), tone stack no fim do pré, sag alto: muito dinâmico |
| Lead | quente, frio, quente, quente | depois do 1.º | graves apertados (cátodo, acoplamentos e passa-altos em série de 100 e 50 Hz), tone stack de médios cavados (v0.46), Miller a 6-16 kHz, sag baixo |

### Duas variações por canal (A/B)

Cada canal tem duas variações, escolhidas no «Ajustar ›» do canal («AMP NATIVO A · …» troca), no menu do amp
(«Variação A/B») e mostradas no cartão do amp. Ficam no estado como o `nativoN` (propriedade `nativoVarN`, só se
escreve a B): os presets antigos e os de fábrica abrem com a A, um preset do utilizador guarda-a. Trocar a tocar
faz um cruzamento de 40 ms (há um amp para cada variação de cada canal; não se reserva memória).

| Canal | A | B |
| --- | --- | --- |
| Clean | REDONDO: médios cavados, muita folga | MÉDIO: 2.º andar médio (entrada 0,55, passa-altos 70 Hz), brilho 100 pF, menos realimentação; parte mais cedo |
| Crunch | CLÁSSICO | APERTADO: 3 andares (médio, médio com passa-altos de 120 Hz, quente), tone stack a meio, sem compensação do Drive |
| Lead | MODERNO: apertado, mais ganho | VINTAGE: 3 andares quentes, graves soltos, menos realimentação e mais sag |

Medido (Drive 4): volume B contra A Clean 0,0 / Crunch −0,3 / Lead 0,0 dB. Clean THD −28,8 → −16,1 dB e
400 Hz contra 1 kHz −10,1 → −1,3 dB; Crunch THD −16,0 → −10,6 dB e 60 Hz −4,1 → −14,6 dB; Lead (guitarra a
−12 dB) THD −18,3 → −21,8 dB e 100 Hz −8,5 → +7,4 dB. Aliasing a 4x ≤ −68 dB, a 2x ≤ −51 dB (o Crunch B é o pior).

### Ruído (chiado e zumbido)

Dois botões de 0 a 10 no «Ajustar ›» (`amp_hiss`, `amp_hum`, no fim; desligados por omissão). O chiado é ruído
branco (xorshift) na grelha do 1.º andar, que os andares seguintes amplificam (com a densidade igual a 4x e a 2x);
o zumbido é 50 Hz com harmónicos (oscilador por rotação e polinómios de Chebyshev: 100 Hz o mais forte, depois
50, 150, 200 e 300 Hz), à entrada do andar de potência. 3 dB por passo; com o botão a 10 e o Drive mais alto de
cada canal fica a −70 dBFS (chiado de −92 a −70, conforme o canal e o Drive). Passa pelo resto do som: o gate do
programa corta-o (−70,8 → −113,5 dBFS sem guitarra). **A 0 sai silêncio digital** e não se faz conta nenhuma.

### Boost e gate do Lead

- **Boost** (`amp_boost`, `amp_boost_level` 0–12 dB, desligado): um pedal de médios e agudos à frente do pré,
  linear, à taxa de fora (passa-altos a 720 Hz com os graves a −14 dB, passa-baixo a 6,5 kHz). Com +12 dB:
  +0,7 dB a 100 Hz, +5,4 a 300, +9,8 a 700, +11,7 a 1,5 e 3 kHz, +10,2 a 6 kHz; THD com o Drive a 4 Clean
  −28,8 → −19,0, Crunch −16,0 → −13,2 dB. Liga e desliga em 10 ms; desligado, os filtros continuam a ouvir a
  guitarra para não arrancarem do zero (isso dava um degrau na inclinação do sinal: estalava).
- **Gate do Lead** (`amp_gate`, `amp_gate_thresh` −90..−30 dB, desligado; só no Lead): ouve a guitarra à
  entrada (envelope de pico, 30 ms a descer) e fecha entre o pré e a potência, à taxa de dentro. Abre acima do
  limiar, só fecha 6 dB abaixo (histerese), com 50 ms de retenção; abre em 1 ms e fecha em 80 ms. Uma nota que
  decai passa igual (0,0 dB de diferença) até a guitarra chegar a −63 dB; depois o chiado do pré cai de −77 para
  −128 dBFS. O zumbido da fonte não passa por ele (vem depois).

### Poupança de CPU (2x)

Na poupança só os andares que distorcem a sério vão a 2x: o 1.º andar (quase linear), o Drive com o
condensador de brilho e, no Clean, o tone stack correm à taxa de fora, antes de sobreamostrar.

Esses andares à taxa de fora leem a curva do triodo diretamente, sem ADAA (v0.43). O ADAA de 2.ª ordem, com a
curva quase reta, dá a média de três amostras, (x0 + x1 + x2)/3 (e não (1, 2, 1)/4, como estava escrito), que
tem um zero a fs/3: aos 16 kHz, a 48 kHz, apagava a oitava. O FIR (−1/3, 5/3, −1/3) que tentava devolver os
agudos não chega lá (a oitava dos 16 kHz ficava 5 dB abaixo da 4x). Como esses andares quase não distorcem, o
aliasing que o ADAA evitava ali é desprezável, e o FIR saiu. Frase com o Drive a 6, 2x contra 4x: a pior oitava
dos 16 kHz 4,95 → 1,09 dB; as oitavas até aos 8 kHz 0,36 → 0,52 dB; volume 0,10 → 0,21 dB. Um seno pequeno de
16 kHz no Lead ainda fica ~7 dB abaixo: é a queda do ADAA dos andares que vão a 2x, à taxa de 96 kHz.

O aliasing a 2x ficou como estava (pior −51,0 dB, Crunch B, seno de 4567 Hz; Lead B −54, Crunch A −57,2). O
objetivo era −58 dB e não se chegou lá: vem da malha do deslocamento da polarização (a corrente de grelha que
carrega o condensador de acoplamento) no andar que mais distorce. Sem essa malha no 2.º andar do Crunch B fica
−65,3 dB, mas muda o som (é ela que faz o «sag» da grelha). Tentou-se ADAA na corrente de grelha, integrar a
carga pela regra de Simpson e um FIR por andar: nenhum passou dos −52 dB sem estragar o volume ou a resposta. A
linha que fica é a 93 Hz (96000 − 21 × 4567): uma harmónica alta que dobra. Com outros senos aparecem −50 a
−55 dB aos 7777 e 9000 Hz; com 2200 Hz a pior é uma dobra perto de Nyquist (23,8 kHz), da banda de transição
do filtro de descida. Os 4x ficam iguais amostra a amostra.

CPU por bloco de 256 (µs, Linux, o melhor de três, 2x antes → agora): Clean A 64 → 43, Crunch A 69 → 45, Lead A
104 → 82, Clean B 65 → 42, Crunch B 90 → 61, Lead B 82 → 60 (cerca de 30 % menos; a 4x ~100-200). Sem o FIR
(v0.43), a soma das seis variações a 2x passou de 361 para 354 µs (dentro do ruído da medida).

### v0.45: mais perto de um amp verdadeiro

Medidas de `BactoneTeste --amp-real` (Linux, 48 kHz, bloco de 256); os testes estão no fim de `testaAmpNativo`.

**Seguidor de cátodo antes do tone stack** (Crunch e Lead, `Amp::Seguidor`). Nos amps clássicos de ganho o
tone stack é alimentado por um seguidor de cátodo ligado diretamente à placa do andar anterior. Segue-a com
ganho ~1 até a placa subir para o corte: aí a válvula fica sem tensão placa-cátodo, a corrente de grelha
carrega a placa de antes e os picos positivos comprimem, macios (`x / (1 + r⁴)^¼`, com `r = x / 55 V` a subir e
`x / 220 V` a descer: assimétrico, dá 2.º harmónico). Tabela de 8193 pontos, ADAA de 1.ª ordem com uma
pré-ênfase de 3 pontos (1,25 x₁ − 0,125 (x₀ + x₂)) que desfaz a média de 2 amostras do ADAA (o de 2.ª ordem
tirava 2 dB à oitava dos 16 kHz na poupança e gastava ~25 µs; a curva direta subia o aliasing para −48 dB). O
`nivel` de cada variação subiu o que o seguidor come (0,23 a 0,81 dB). Seno de 220 Hz, picos −6 dBFS, Drive 4:

| | H2 sem → com | H3 sem → com | compressão 0/−12 dB sem → com | volume da frase |
| --- | --- | --- | --- | --- |
| Crunch A | −21,3 → −19,2 | −17,9 → −18,3 | 8,17 → 7,93 | −13,52 → −13,70 |
| Crunch B | −15,1 → −12,7 | −14,9 → −17,0 | 2,44 → 1,82 | −13,41 → −14,05 |
| Lead A | −11,8 → −10,1 | −17,4 → −21,6 | 1,14 → 0,77 | −13,37 → −14,17 |
| Lead B | −13,1 → −11,6 | −23,5 → −28,1 | 0,98 → 0,53 | −13,45 → −14,20 |

(«Sem» já leva o `nivel` novo; os volumes com ele ficam onde estavam na v0.44, −13,7 a −14,2.)

**Retificador** (`amp_rectifier`, global, no grupo Potência): «Díodos» é o de sempre (igual amostra a amostra);
«Válvula» tem o dobro do sag, ataque do envelope de 3 ms (em vez de 8: a tensão cai logo no ataque, que fica
mais macio) e queda de 350 ms (em vez de 150: recupera devagar). Duas notas fortes de 220 Hz (300 ms, pausa de
60 ms), Drive 8, díodos → válvula: nível dos primeiros 10 ms −4,25 → −6,03 dB no Clean B, −6,42 → −7,84 no Crunch
A, −7,93 → −8,31 no Lead B; fim da nota −5,91 → −7,35, −7,71 → −8,98, −9,34 → −9,79. A segunda nota contra a
primeira (a recuperação) fica parecida (−1,12 → −0,97 no Clean B, −0,66 → −0,75 no Crunch A): com 60 ms de
pausa a diferença da queda mais lenta quase não se mede. Volume da frase (Drive 4): −0,06 a −0,50 dB.

**Tipo de andar de potência** (`amp_power_type`, global, no grupo Potência; `tiposPotencia` no `.cpp`). «Do
canal» é o de sempre (igual amostra a amostra). Os outros mudam a curva do push-pull, a realimentação, o sag, a
saturação do transformador, a impedância de saída e uma voz (um pico/vale RBJ), com o nível acertado para o do
canal (`nivelTipo`, a menos de 0,02 dB com a frase a Drive 4):

- **Britânica**: entra 1,6× mais quente, 70 % da realimentação, sigmoide algébrica (parte cedo), +2,5 dB a 1 kHz.
- **Americana**: entra a 0,55×, 130 % da realimentação, curva `x / (1 + x⁴)^¼` (muita folga, joelho duro),
  transformador mais firme, −1,5 dB a 450 Hz.
- **Classe A pequena**: uma válvula só, `(tanh (v + 0,45) − tanh 0,45) / (1 − tanh² 0,45)` (assimétrica: 2.º
  harmónico), 25 % da realimentação, mais sag, transformador que satura antes, +1,5 dB a 2,2 kHz.

THD de 220 Hz (Drive 4), do canal / britânica / americana / classe A: Clean A −28,8 / −28,0 / −29,3 / −22,3;
Crunch A −15,4 / −12,0 / −20,0 / −9,3; Lead A −7,9 / −6,6 / −8,7 / −5,7. H2: Clean A −29,1 / −28,7 / −29,8 /
−22,5; Clean B −42,8 / −46,2 / −29,8 / −21,6; Crunch B −12,7 / −12,7 / −13,6 / −10,5. Trocar de retificador ou de
tipo a tocar faz um crossfade de 40 ms entre dois andares de potência (`pots`): o maior salto entre amostras
fica igual ao de não trocar (teste).

**O toque** (`toque()` nos testes): a mesma nota (Lá 110, Mi 165, Mi 330 da corda sintética) palhetada forte
(picos −6 dBFS) e fraca (−14 dB). A diferença de nível à saída e quanto a forte deixa de ser a fraca mais alta
(o resto depois de tirar a melhor cópia da fraca, contra a forte), Drive 4 (e 8):

| | forte − fraco | harmónicos a mais |
| --- | --- | --- |
| Clean A | 13,7 (10,6) | −21,7 (−10,0) |
| Clean B | 12,5 (3,2) | −16,9 (−6,2) |
| Crunch A | 11,6 (2,2) | −11,4 (−7,3) |
| Crunch B | 5,7 (0,9) | −7,2 (−3,5) |
| Lead A | 4,3 (1,4) | −6,2 (−5,6) |
| Lead B | 5,5 (1,7) | −6,2 (−3,7) |

Em média de A e B, o Clean responde 13,1 dB, o Crunch 8,7 e o Lead 4,9 (teste: cada um 2 dB acima do outro). O
Crunch B já está quase no Lead com o Drive a 4 (é o mais quente dos Crunch).

**Poupança (2x) no Crunch B**: o andar onde está a malha do deslocamento da polarização (o 2.º) corre a 4x
dentro da poupança (`Amp::andaA4x`: os filtros de meia banda polifásicos do JUCE copiados para uma estrutura
própria, amostra a amostra; `andarDuro` por desenho). Aliasing a 2x (Drive 10, 3001 / 4567 Hz): −76,7 / −50,4 →
−83,5 / −60,4 dB; com 7777 e 9000 Hz −49,6 / −45,4 → −56,2 / −53,3. Os 4x ficam iguais. Medido em todos os andares
de todas as variações (`--amp-real`): nos outros nenhum andar a 4x ajuda o suficiente (no Lead A o andar 2 até
piora os 9 kHz) e ficam como estavam; o pior a 2x com 3001/4567 é agora o Lead B, −53,6 dB (teste: −52, antes
−50). CPU por bloco de 256 (Linux, uma corrida, 4x/2x, v0.44 → v0.45): Clean A 101/34 → 80/32 (o Clean não mudou: é o ruído da medida, ±10-20 %), Crunch A 108/37 →
106/42, Crunch B 141/50 → 137/65, Lead A 166/66 → 167/73, Lead B 130/48 → 131/55 (o seguidor e o crossfade da
potência custam ~5 µs a 2x; o andar a 4x do Crunch B ~10 µs). Oitava dos 16 kHz a 2x contra 4x: −0,76 a −1,21 dB
(antes −0,58 a −1,09).

### Condensador de brilho

No Clean B e no Crunch B (até à v0.45 também nos A) o Drive é um potenciómetro de 1 MΩ com um condensador entre a entrada e o cursor
(200 pF e 120 pF). A função de transferência do divisor com o condensador é
`H(s) = (a + sT)/(1 + sT)`, com `T = R·C·a·(1−a)` (a, a posição do potenciómetro): com o Drive baixo os agudos
passam quase todos pelo condensador e ficam muito acima dos graves; com o Drive no máximo o condensador fica em
curto e o brilho desaparece. Discretizado pela bilinear a cada amostra (o `a` alisa-se). Para sinal pequeno,
agudos a 3 kHz contra 200 Hz no Clean: 21,3 / 15,0 / 9,9 dB com o Drive a 2 / 8 / 10 (6 kHz: 28,7 / 18,3 /
11,6); no Crunch 14,2 dB a 2 e 6,7 dB a 10. Antes era um passa-altos fixo que só mudava o nível. A v0.46 tirou-o
dos A (ver «v0.46: afinado contra NAM»).

### v0.46: afinado contra NAM

Com a DI de um utilizador (guitarra com um humbucker na ponte) os A soavam finos e brilhantes. O
`BactoneTeste --compara-nam` (docs/dsp/06-comparar-e-escutar.md) contra três capturas de amp completo, sem
coluna, de que ele gosta (um combo limpo americano de 2 × 12, um cabeçote britânico de 4 entradas no máximo e um
cabeçote moderno de alto ganho), com os botões a meio (o Lead com o Drive a 9,8: a captura é de muito ganho):

| Canal | Resposta (forma), dB | Total, dB | O que era |
| --- | ---: | ---: | --- |
| Clean | 7,7 → 2,5 | 7,1 → 4,4 | +9 a +12 dB acima dos 3 kHz e −6 a −10 dB abaixo dos 100 Hz |
| Crunch | 6,4 → 1,8 | 13,7 → 11,3 (Drive 10: 3,5) | +7 a +10 dB acima dos 4 kHz e −5 a −9 dB abaixo dos 250 Hz |
| Lead (D 9,8) | 8,2 → 2,5 | 11,9 → 3,0 | +6 a +8 dB nos 250 Hz a 2 kHz, −13 a −18 dB nos 40-63 Hz |

O que mudou: sem condensador de brilho no Clean A e no Crunch A (era o que mais subia os agudos com o Drive a
4); o 2.º andar do Crunch A com o cátodo desacoplado (mais graves e corpo); no Lead A os passa-altos em série
de 150/80 Hz passaram a 100/50 Hz e o tone stack a 20 kΩ / 47 kΩ / 68 nF / 68 nF (médios cavados nos 250-500 Hz,
como a captura); o andar de potência do Lead é empurrado 5,5 vezes mais (`potGanho`), para os tipos de potência
e o retificador continuarem a ouvir-se depois do tone stack cavado. Os volumes (os `nivel`, o ruído e a tabela
dos tipos de potência) acertaram-se aos de antes. As B não mudaram.

O que falta: o Crunch e o Lead só chegam à compressão das capturas com o Drive perto do 10 (as capturas são de
amps no máximo); o Clean tem menos harmónicos do que a captura (é mais limpo de propósito). As medidas são com
senos e uma nota; ouvido com guitarra, ainda não.

### Dinâmica do Lead

O Lead limpava pouco com o volume da guitarra (THD quase igual com a guitarra no máximo e a -20 dB). Agora o
2.º andar (o frio) tem menos ganho à entrada e um passa-altos em série de 150 Hz (o condensador de
acoplamento pequeno destes amps) e o 3.º um de 80 Hz, e o 4.º tem resistência de grelha de 1 MΩ: o volume da
guitarra decide quantos andares chegam a cortar. Com o Drive a 6: THD -8,8 dB com a guitarra no máximo e
-17,9 dB a -20 dB (antes -7,7 e -7,0), sem perder sustain (a diferença de nível entre o ataque e o fim da
nota fica em 1,4 dB). O **blocking** mede-se: ao fim de um ataque forte o ponto de repouso do 2.º andar
desliza 0,84 V e volta (0,02 V passados 50 ms; recupera em ~15 ms, com o nível a baixar 1,3 dB aos 5 ms).

## Botões

Drive, Graves, Médios, Agudos e Master do canal (os mesmos do NAM; o Master é o volume da saída, como com um
NAM). Presença, Ressonância e Potência (quanto o pré empurra o andar de potência) estão no «Ajustar ›» do
canal, são globais (os três canais partilham) e só contam no amp nativo. O Gate é o mesmo. No mesmo sítio:
a variação A/B (por canal), Chiado, Zumbido, Boost (e o nível) e o gate do Lead (e o limiar), globais.

## Medidas (Linux, 48 kHz, bloco de 256; `BactoneTeste --amp-nativo`)

Aliasing com o Drive a 10, senos de 3001 e 4567 Hz (a pior componente que não é harmónico, em dB):

| Canal | 4x (v0.41) | 4x agora | 2x (v0.41) | 2x agora |
| --- | --- | --- | --- | --- |
| Clean | -70,6 / -74,7 | -95,5 / -90,3 | -69,9 / -53,0 | -90,3 / -66,0 |
| Crunch | -73,1 / -64,9 | -86,5 / -78,3 | -74,3 / -45,0 | -92,0 / -57,4 |
| Lead | -56,5 / -49,6 | -88,7 / -81,3 | -57,7 / -34,5 | -90,3 / -60,2 |

O Lead desceu para ~-70 dB só com a antiderivada de 2.ª ordem; o resto veio de cortar menos duro (a dinâmica,
acima). CPU por bloco de 256 a 48 kHz (µs, Linux): Clean 124 → ~129 (4x) e 63 → 63 (2x); Crunch 134 → ~135 e
87 → ~67; Lead ~170 → ~230-250 e 85 → ~112 (o Lead faz mais contas por andar e o andar de potência ficou mais
pesado; continua 6 vezes abaixo de um NAM standard). Sobreamostrar o Lead a 8x custava 346 µs e foi posto de
lado.

Volume da frase com o Drive a 0 / 4 / 10 (dB): Clean -22,2/-14,2/-10,9 → -31,6/-14,2/-11,2; Crunch
-24,8/-13,8/-10,4 → -36,0/-13,7/-10,1; Lead -20,1/-14,1/-12,3 → -31,3/-14,2/-12,4. Com o Drive a 4 e 10
ficam a ±0,3 dB; no processador, contra o NAM com o Drive a 4: Clean -0,8, Crunch +0,2, Lead +0,3 dB. Com o
Drive a 0 ficam ~10 dB mais baixos: o potenciómetro a zero quase corta (com o condensador de brilho só passam
os agudos) e o Lead já não satura aí, por isso deixou de comprimir até ao mesmo nível. É o que faz um amp a
sério. O tone stack digital segue o analógico ao décimo de dB.

**Curva do Drive abaixo de 4 (v0.43).** Com o Drive a 0 o som caía 17 dB em relação ao Drive a 4: rodar o
botão para baixo parecia desligar o amp. Até 4 a posição do potenciómetro segue agora uma curva de Hermite em
escala logarítmica (monótona, condição de Fritsch–Carlson) que parte de 0,028 em vez de 0,003 e cola na de
sempre aos 4 com a mesma inclinação; do 4 ao 10 fica igual. Volume D0 / D4 (dB), antes → agora: Clean A
−31,6 → −18,3 / −14,2, Clean B −34,6 → −19,1, Crunch A −36,0 → −18,6, Crunch B −34,2 → −17,2, Lead A
−31,3 → −16,4, Lead B −34,6 → −17,7; a diferença para o Drive 4 fica entre 2,2 e 4,9 dB (o máximo pedido era
5) e o volume sobe sempre com o botão. Os presets com o Drive abaixo de 4 soam um pouco mais altos (e menos
finos) do que antes; com o Drive a 4 ou mais não muda nada.

## Latência

O amp nativo atrasa 6 amostras (a sobreamostragem a 4x com os filtros IIR polifásicos do JUCE; 2x: 4; os
atrasos de grupo medidos são planos de 1 a 5 kHz e iguais aos reportados pelo JUCE). O NAM atrasa o que a
reamostragem dele atrasar (0 a 48 kHz). Por omissão o programa não reporta essas 6 amostras ao anfitrião:

- **Compensar dentro do amp não dá**: seria um atraso negativo. Encurtar só se consegue com filtros mais
  curtos (3 a 5 amostras), à custa de mais aliasing — e continua a não ser zero.
- **Alinhar o outro lado** já se faz quando há com quê: o `alignAmpPath` atrasa o caminho que estiver à frente
  pelo que falta, por isso com um NAM que reamostra (6 amostras ou mais) o nativo já fica alinhado. Com o NAM a
  48 kHz (sem atraso), alinhar seria atrasar o NAM (e o som direto e os outros canais) 6 amostras — e isso,
  para ser exato no anfitrião, obriga a reportar latência.
- Aproveitar o atraso que o Overdrive já reporta (6 amostras na qualidade Normal, mesmo desligado) só dava com
  o Overdrive desligado e baralhava a troca de 40 ms quando se liga e desliga.
- **Reportar** as 6 amostras resolve tudo, mas muda a latência do plugin nos projetos de quem já o usa (o
  anfitrião volta a compensar, e um preset com o nativo passaria a mudar a latência ao carregar). Por isso é
  uma opção, desligada por omissão (v0.43): **Estilo › Desempenho › «Compensar a latência do amp nativo»**.
  Ligada, o programa diz ao anfitrião mais 6 amostras (4 na poupança de CPU, em que o amp nativo vai a 2x) e o
  `alignAmpPath` atrasa o som direto, os NAM sem reamostragem e os outros canais o mesmo. A latência conta-se
  em todos os canais, com ou sem o amp nativo ligado: só muda ao ligar ou desligar a opção (ou a poupança, que
  já muda a dos pedais), nunca ao trocar de canal nem de NAM para nativo. Fica guardada nas definições de
  áudio do programa (`Definições de áudio.xml` na pasta do utilizador, `compensarAmpNativo`), não no preset.
  Desligada, nada muda.

O que se perde sem a opção: 0,125 ms. Só se ouve somado com uma pista correlacionada (o mesmo sinal por outro
lado: um pente com o primeiro zero a 4 kHz) ou na troca NAM ↔ nativo, que já se faz com 40 ms de cruzamento e
não estala (há um teste).

## Presets de fábrica

«Amp Nativo Limpo» (Clean), «Amp Nativo Blues» e «Amp Nativo Rock» (Crunch) e «Amp Nativo Alto Ganho» (Lead,
com o Gate automático). Como os outros de fábrica, não trazem modelos nem IR: ligam o amp nativo no canal do
preset e deixam as IR e os modelos dos canais como estavam. A coluna é a IR do canal; **sem IR o amp soa sem
coluna** (como um NAM sem IR). O amp nativo fica nesse canal até se escolher um modelo ou o som direto:
carregar depois outro preset de fábrica não o desliga. No ficheiro vai uma marca (`nativoFabrica`) e não o
`nativoN` do utilizador, que faria o preset ficar sem os modelos e as IR dos canais. Os master acertam-nos ao
volume do amp nativo com o Drive a 4 (o de um NAM), a menos de 1 dB; os outros de fábrica, sem modelos, soam à
guitarra direta e ficam ~10 dB abaixo (com um NAM nos canais ficam todos perto).

## O que não está feito / limites

- Nunca ouvido com uma guitarra a sério: os valores dos componentes vêm dos circuitos clássicos e foram
  acertados com a guitarra sintética dos testes (volume, THD e dinâmica).
- A carga da coluna é uma curva típica, a mesma para qualquer IR: não se tira a impedância da IR que está no
  canal (a IR continua estática, e a curva do amp e a IR somam-se).
- Os triodos são curvas estáticas com memória só nos condensadores (sem a capacidade de grelha a variar com a
  tensão). Um modelo em WDF com o Newton em cada amostra seria mais fiel e gastaria várias vezes mais.
- Nada de nomes de marcas: os canais chamam-se Clean, Crunch e Lead; os tipos de potência são descrições
  genéricas (britânica, americana, classe A pequena).
- O retificador de válvula e os tipos de potência (v0.45) foram acertados com a guitarra sintética, não com
  amps medidos; a recuperação lenta da válvula quase não se mede com notas seguidas.
