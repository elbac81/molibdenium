# A coluna nativa (v0.43)

Uma coluna de guitarra modelada no próprio programa, por canal, como alternativa à IR. A IR continua
lá: o cartão da coluna escolhe «IR» ou «Coluna nativa», e um estado ou preset antigo abre com a IR
como antes, igual amostra a amostra. Código em `Source/ColunaNativa.*` (DSP),
`Source/ColunaNativaProcessador.cpp` (ligação ao `BactoneProcessor`) e `Source/ColunaNativaPainel.*`
(interface). Testes em `Testes/TesteColunaNativa.h` (`BactoneTeste --coluna` mostra as curvas).

Nada é convolução nem IR de terceiros: só biquads (RBJ, «Audio EQ Cookbook»), passa-baixos de um polo
e linhas de atraso, com valores tirados da física das colunas e dos micros (ver «Modelo»). Sem nomes
de marcas: as colunas, os altifalantes e os micros têm nomes descritivos.

## O que se escolhe

- **Coluna** (6): 1x12 aberta, 2x12 aberta, 2x12 fechada, 4x12 fechada, 4x10 fechada, 1x10 pequena.
- **Altifalante** (3): clássico de médios, moderno com graves firmes, vintage suave.
- **Sala** (0 a 100 %): reflexões curtas de uma sala pequena (e a onda de trás, nas abertas).
- **Micros** (1 a 3; o 1.º está sempre ligado): tipo (dinâmico, condensador, de fita), posição
  (centro → borda do cone), distância (0 a 30 cm da grelha), ângulo (0 a 90°), nível (−30 a +6 dB) e
  fase invertida. «Alinhar os micros» tira os atrasos entre eles (sem pente). O caminho do amp é
  mono, por isso não há pan.

Na interface, o altifalante aparece desenhado de frente (arrasta-se cada micro: a distância ao
centro é a posição) e de lado (arrastar para os lados muda a distância, para cima e para baixo o
ângulo), com uma faixa de botões por micro. Ao ligar a coluna nativa pela primeira vez num canal, vem
a sugerida para ele: Clean 2x12 aberta, Crunch 2x12 fechada, Lead 4x12 fechada.

## Modelo

```
entrada → altifalante na caixa (10 biquads comuns) ─┬→ micro k: atraso fracionário + vizinhos → 6 biquads → nível, fase ─┐
                                                    └→ sala: 6 reflexões (+ onda de trás) → passa-baixo 3,5 kHz ───────┴→ soma → ganho
```

**Altifalante na caixa** (comum a todos os micros):

- Ressonância do altifalante na caixa: passa-altos de 2.ª ordem em `fres` com o Q da caixa (abertas
  85–90 Hz com Q baixo, fechadas 95–115 Hz com Q 1,3–1,5; a 1x10 pequena 135 Hz). As fechadas têm
  mais graves e um pico de ressonância; as abertas perdem graves.
- Cancelamento das abertas (a onda de trás contorna a caixa): prateleira de graves −5 a −6 dB abaixo
  de 130–220 Hz.
- Modo da caixa: um pico largo de 150–650 Hz.
- O altifalante: um pico/vale nos graves, a presença (1,8–2,6 kHz), dois picos de «breakup» do cone
  (1,2–4,2 kHz), um vale (2,5–3,3 kHz) e o passa-baixo do cone (4,3–5,8 kHz, 2.ª ordem, mais um
  passa-baixo final). Nos de 10" as frequências sobem ×1,18 (cone mais pequeno).

**Cada micro**:

- Atraso: o caminho do cone ao micro é `sqrt((p·R)² + (d + 1 + fundo)²)` cm (`R` raio do cone,
  13 cm nos 12" e 10,8 nos 10"; `fundo` a profundidade da bobina, 4 e 3,4 cm), a 343 m/s. Conta-se
  a partir do micro ligado mais perto (o mais perto não atrasa). Interpolação de Lagrange de 3.ª ordem
  (atraso fracionário: os vales do pente caem no sítio certo).
- Vizinhos (nas colunas com mais de um altifalante): o som dos outros altifalantes chega mais tarde
  (afastados 32 cm nos 12", 27 nos 10"), com ganho `0,6·R/(caminho + R)`. Nas 4x: um ao lado (pesa 1,6)
  e um na diagonal (0,8). O micro está fora do eixo deles: um cone de raio `a` visto a um ângulo θ cai
  como um pistão, `2 J1(k a sin θ) / (k a sin θ)`, −3 dB onde `k a sin θ = 1,6` e depressa a seguir (os
  pontos do cone chegam com atrasos diferentes e anulam-se). Desde a v0.45: dois polos com −3 dB nessa
  frequência (`f3 = 1,6 c / (2π a sin θ)`: ~580 Hz de lado a 1 cm, ~920 Hz a 30 cm na 4x12), e o atraso
  dos dois polos nos graves (`2 (1 − k) / k` amostras) tirado ao do vizinho, porque a diretividade do
  pistão é real (não atrasa). Antes era um polo em `700 + 2800·cos θ` Hz: deixava os vizinhos quase
  inteiros até aos 3 kHz e a 4x12 a 30 cm cavava −6,5 dB no terço de 1 kHz. A 30 cm o caminho até ao
  vizinho é ~16 cm maior (pente a ~1,07 kHz); com ele já 3 dB abaixo aí, o vale fica em −2,6 dB.
- **Breakup do altifalante** (v0.45; `Breakup` no desenho, botão «Breakup» 0 a 10, de origem 5): antes
  dos filtros, o curso do cone (um passa-baixo de 1 polo em `fres`) passa por um limite macio (linear
  até ao limiar, depois um joelho em tanh até 1,5×), os picos também (o cone a partir-se), com o lado
  positivo um pouco antes (a assimetria do motor: 2.º harmónico; 0,15 / 0,08 / 0,25), e a potência
  média (~1,5 s) acima do limiar comprime tudo devagar (a bobina aquece). Limiares com o botão a meio:
  curso 1,5, picos 4,0, potência 0,45² (a saída do amp nativo, com o Drive a 4, chega a picos de +4 dBFS
  no Clean, a −5 dBFS nos graves e −12,5 dBFS de potência média); o moderno parte 5 dB mais tarde, o
  vintage 4 dB mais cedo; cada ponto do botão são 2,4 dB. Abaixo dos limiares as contas dão zero e o
  som passa igual amostra a amostra. Medido com a saída do amp (frase) contra a coluna linear: com o
  Drive a 4, 0,00 dB em todos os canais e altifalantes (resíduo −77 a −81 dB); com Drive e Potência a
  10, o vintage −1,07 / −0,69 / −2,22 dB (Clean B / Crunch B / Lead B, resíduo −17 / −20 / −12 dB), o
  clássico 0,00 / 0,00 / −0,14 dB, o moderno nada; no Lead B, clássico, botão 0 / 5 / 10: 0,00 / −0,14
  / −5,40 dB.
- Posição: prateleira de agudos a 2,2 kHz de `+3 − 10·p` dB (centro brilhante, borda escura); com a
  distância, a posição efetiva aproxima-se de 0,5 (de longe ouve-se o cone todo). Pico da tampa a
  4,5 kHz perto do centro.
- Proximidade: prateleira de graves a 160 Hz, até +8 / +5 / +11 dB (dinâmico / condensador / fita),
  que cai com `e^(−d/6)` e com a direcionalidade (a fita é bidirecional, o mais forte).
- Tipo: dinâmico +5 dB a 5,5 kHz e passa-baixo a 13 kHz; condensador +1,5 dB a 3 kHz e prateleira de
  +2 dB a 10 kHz; fita prateleira de −5 dB a 4 kHz e passa-baixo a 8,5 kHz.
- Fora do eixo: ganho cardioide `0,5 + 0,5·cos θ` (a fita `|cos θ|`) e prateleira de agudos a 3 kHz de
  `−(θ/90)^1,5 × 10 / 7 / 4` dB.
- Nível e fase: um ganho com sinal.

**Sala**: seis reflexões de 3,1 a 23,5 ms (taps inteiros) e, nas abertas, a onda de trás (−0,5 ×
sala), com um passa-baixo de um polo a 3,5 kHz.

**Volume**: como as IR, que se normalizam pela energia (`BactoneProcessor::irReferenceEnergy`), mas
medido onde a guitarra tem a energia: simula-se a resposta a impulso (0,15 s, fora da thread de áudio)
e mede-se a energia depois de um passa-altos de 80 Hz e um passa-baixo suave de 1 kHz. A 4x12 de
origem fica com a energia toda igual à de uma IR; as outras com a mesma energia nessa banda. Só com a
energia toda, uma coluna com mais graves (que a guitarra quase não tem) ficava até 4 dB mais baixa.

## Tempo real

- `desenha()` calcula todos os coeficientes na thread da interface; o desenho (só floats) passa por
  uma caixa sem trincos (`Caixa`, sequência par/ímpar à volta de `std::atomic<float>`).
- A thread de áudio tem dois motores iguais (`Coluna`): um desenho novo entra no outro motor, com o
  estado e a linha de atraso copiados, e passa-se com um crossfade de 25 ms (cosseno). Trocar de
  coluna, de micro ou arrastar um micro a tocar não estala.
- IR ↔ coluna nativa: crossfade com o comprimento do dos modelos NAM; entre «nada» e a IR fica como
  antes (sem crossfade), para o som antigo não mudar.
- Nada reserva memória no áudio (as linhas de atraso de 30 ms preparam-se no `prepareToPlay`).

## Medidas (48 kHz, `BactoneTeste --coluna`)

Bandas de terço de oitava em dB contra os médios (630 Hz a 1,6 kHz), micro dinâmico a 1 cm, 30 % do
centro, altifalante clássico:

| Coluna | 63 | 100 | 160 | 250 | 400 | 1k | 2,5k | 4k | 6,3k | 10k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1x12 aberta | −7,8 | −2,5 | −1,7 | −2,5 | −4,1 | −1,1 | 2,7 | 5,3 | −1,7 | −24,4 |
| 2x12 aberta | −3,5 | 1,6 | 1,7 | −0,8 | −3,9 | −1,4 | 2,4 | 5,2 | −1,8 | −24,5 |
| 2x12 fechada | −0,2 | 7,4 | 5,7 | 0,7 | −3,5 | −1,4 | 2,4 | 5,2 | −1,8 | −24,5 |
| 4x12 fechada | 3,2 | 11,1 | 7,5 | 1,1 | −4,3 | −1,1 | 2,1 | 5,2 | −1,9 | −24,5 |
| 4x10 fechada | −0,6 | 7,9 | 8,1 | 3,6 | −1,8 | −1,5 | 4,9 | 6,6 | 3,1 | −16,7 |
| 1x10 pequena | −14,5 | −6,9 | −3,6 | −4,0 | −4,0 | −1,0 | 3,8 | 5,4 | 2,1 | −17,7 |

- (v0.45: as colunas de 2 e 4 altifalantes mudaram até ~1,5 dB a 1 cm, pelos vizinhos novos.) 4x12 a 30 cm,
  400 Hz / 630 Hz / 1 kHz / 1,6 kHz: antes 3,1 / 0,1 / −6,5 / 3,9, agora 2,6 / 0,2 / −2,6 / 2,5 dB; a 15 cm
  −1,9 / −7,5 / −2,9 / 4,3 → −0,1 / −3,7 / −2,2 / 3,5.
- Micros (4x12, 5 kHz contra os médios): dinâmico +3,5, condensador −0,4, fita −5,5 dB.
- Centro contra borda (4 kHz): +8,5 contra −1,4 dB.
- Proximidade (1x12, 100 Hz): dinâmico −1,5 dB a 0 cm, −8,1 a 30 cm; fita +1,2 e −7,8.
- Atraso de 0 para 30 cm: 40,41 amostras (0,842 ms), confirmado no som por correlação (40).
- Fora do eixo (5 kHz): +3,5 no eixo, −4,8 a 90°.
- Pente (1x12, micros a 0 e 30 cm, −8 e +6 dB): vale a 594 Hz 13 dB mais fundo do que com um micro;
  alinhados não há pente; com a fase invertida os vales passam para onde estavam os picos.
- Volume K da guitarra sintética: as 6 colunas, os 3 micros e os 3 micros juntos entre −26,2 e
  −25,6 dB (0,6 dB entre o mais baixo e o mais alto).
- A 44,1 e 96 kHz a curva fica a 0,1 dB da de 48 kHz (100 Hz a 4 kHz).
- CPU por bloco de 256 (Linux, Release): 1 micro ~8–14 µs, 3 micros com sala ~19–29 µs; uma IR de
  100 ms no `juce::dsp::Convolution` ~55–72 µs, de 500 ms ~70–92 µs (varia com a carga da máquina). No Windows do GitHub a convolução do JUCE é mais rápida: na v0.44, 3 micros com sala 18 µs e uma IR de 500 ms 31 µs; na v0.45, com o breakup do altifalante, 3 micros com sala ~26 µs, o mesmo que uma IR de 500 ms (~25 µs). O teste só exige menos de 60 µs.

## Por ouvir

Nada disto foi ouvido com uma guitarra: os valores vêm da física e de medidas publicadas sobre
colunas e micros em geral, não de uma coluna em particular. A ouvir num PC: cada coluna e
altifalante com o amp nativo, o pente dos micros a distâncias diferentes, a 4x12 de longe (o pente
com os vizinhos nos médios), a sala, e a comparação com as IR do utilizador ao mesmo volume.
