# Overdrive: medições e proposta (modos, opções, distorção e ruído)

Pesquisa e medições de 16/12/2026. Pedidos do utilizador: «quero que desenvolvas o pedal de overdrive…
procura info em todo o lado e propõe», «procura mais funcionalidades que se possam adicionar», «um modo
de distorção», «vários modos de tudo, várias opções» e «foca-te também em ter pouco ruído».

**Estado (16/12/2026): a Fase 1 está feita, na v0.88** (ver «Decidido» e «Fase 1: o que ficou feito», no fim).
O resto deste documento é a proposta como foi escrita antes das escolhas. A pesquisa de 29/11 (`03-overdrive-boost.md`)
continua válida para os métodos, as licenças e as marcas; este documento junta-lhe medições do pedal de hoje
contra um circuito de referência, e a lista do que proponho. As medições refazem-se com a bancada de
`bancada-overdrive/` (ver o LEIA-ME de lá).

Página com os gráficos e a proposta resumida: https://claude.ai/artifact/SZMhvteWvuGsq9FKXbspjJ
(o ficheiro é o `bancada-overdrive/proposta.html`).

## Como está hoje

`fx::Overdrive` (Source/Pedais.*): cinco vozes (Suave, Médios, Transparente, Clássico, Corte duro), quatro
díodos nas duas últimas (Silício, Germânio, LED, Assimétrico), Drive / Tom / Nível, Graves, Médios com
frequência, Mistura, Aperto, Alimentação 9/18 V e Qualidade (4x de origem, com anti-aliasing por antiderivada).
As três primeiras vozes são uma curva (tanh) entre filtros; o Clássico e o Corte duro resolvem a equação dos
díodos (Shockley), mas como curva estática, e todas acabam no mesmo Tom: um passa-baixo de 1.ª ordem de
1,2 a 7 kHz.

## O que medi

Circuito de referência: o overdrive de médios de 1979 (andar de corte com os díodos no laço + andar de tom),
com os valores publicados, no ngspice (amp. op. com 3 MHz de banda, 1 V/µs e saída presa a ±3,5 V). Mesmos
sinais nos dois lados, 1,0 = 1 V como o código assume. Guitarra: a sintética dos testes (6 s).

**1. O núcleo de corte do Clássico está certo; o andar de tom não.**

| Medida (Drive 5) | Tonedraw hoje | Circuito |
| --- | --- | --- |
| THD à saída do andar de corte, seno de 220 Hz, 0,5 / 0,125 / 0,05 V | -14,6 / -15,6 / -24,6 dB | -13,8 / -15,2 / -24,8 dB |
| Resposta de sinal pequeno a 3 / 5 / 8 kHz (contra 1 kHz), Tom 5 | -1,5 / -4,9 / -9,4 dB | -6,2 / -10,4 / -14,6 dB |
| O mesmo a 100 / 200 Hz, Tom 5 | -14,6 / -9,0 dB | -11,2 / -5,8 dB |
| THD à saída do pedal, seno de 1 kHz, 0,5 V | -18,5 dB | -23,0 dB |
| Guitarra: energia por banda (Tonedraw menos circuito), 2,5–5 kHz / 5–10 kHz | +5,2 / +6,2 dB | — |
| Guitarra: 60–150 Hz / 150–400 Hz | -2,8 / -2,3 dB | — |

A meio do Tom o pedal de hoje é 5 a 6 dB mais brilhante acima de 2,5 kHz e 2 a 3 dB mais magro abaixo de
400 Hz do que o circuito. Com o Tom a 10 os dois ficam a menos de 2 dB; a 0 o circuito é muito mais cheio
(100 Hz: -6 contra -13 dB).

**2. Quanto vale cada conserto** (erro contra o circuito com a guitarra, depois de acertar o volume; quanto
mais negativo, mais igual):

| Drive | Hoje | Corte de hoje + tom do circuito | Tudo resolvido como circuito |
| --- | --- | --- | --- |
| 2,5 | -7,5 dB | -48,5 dB | -46,1 dB |
| 5 | -7,2 dB | -46,5 dB | -43,5 dB |
| 10 | -7,2 dB | -23,3 dB | -36,4 dB |

Quase tudo vem do andar de tom. Resolver o laço como circuito (o condensador de 51 pF dentro do laço, com os
díodos) só pesa com o Drive alto, onde o polo dele desce para os 5,7 kHz. O protótipo (`proto.py`) segue o
circuito a menos de 0,5 dB dos 60 Hz aos 12 kHz e gasta o mesmo tipo de conta que o pedal já faz (um Newton
por amostra a 4x; a 4x e a 8x o erro é o mesmo).

**3. Ruído: quanto cada voz levanta.** Um pedal digital não tem ruído próprio: o que se ouve é o ruído que
entra (captadores, placa) vezes o ganho de sinal pequeno. Medi a perda de relação sinal/ruído (ponderação A):
a guitarra a tocar contra ruído branco a -93 dBFS (o piso medido com o humbucker do utilizador).

| Voz (Tom 5) | Drive 2,5 | Drive 5 | Drive 7,5 | Drive 10 |
| --- | --- | --- | --- | --- |
| Suave | 0,8 dB | 4,3 | 9,4 | 15,7 |
| Médios | -1,8 | 1,6 | 6,7 | 12,9 |
| Transparente | -1,0 | 0,0 | 2,4 | 6,1 |
| Clássico (silício) | 4,7 | 7,4 | 12,1 | 17,9 |
| Corte duro | 4,5 | 8,7 | 14,9 | 21,4 |
| Circuito de referência | 0,9 | 3,9 | 9,3 | 16,1 |

- O Clássico de hoje levanta 2 a 4 dB mais chiado do que o circuito nas mesmas posições (é o andar de tom
  mais brilhante).
- Os díodos contam: no Clássico, Drive 7,5, o silício perde 12,1 dB, o assimétrico 9,4, o LED 3,1 e o
  germânio 1,0 (o germânio «verte» corrente mesmo com pouco sinal e limita o ganho de sinal pequeno).
- Acima do Drive 7 o som forte já está todo cortado: o que o botão junta daí para cima é sobretudo sustain e
  ruído (5 a 6 dB de ruído por cada 2,5 de Drive).
- Com a guitarra parada quem trata do ruído é o gate (ouve a guitarra limpa, fecha depois do amp e já tem a
  redução de chiado); o que conta no pedal é o chiado por baixo das notas a morrer.

## O que se usa (fontes)

**Modelos de circuito.** Continua a valer o `03`: análise nodal para os filtros, o andar de corte resolvido
com a equação dos díodos (Newton ou filtros de onda digitais), anti-aliasing por antiderivada e
sobreamostragem. De novo desde 29/11:
- DAFx 2026, artigo 24: modelo explícito em filtros de onda digitais de um overdrive de corte duro com MOSFET,
  com funções lineares por troços, em MATLAB e em plugin JUCE (só li o resumo: dafx.de recusou a ligação).
- Rí, Massi, Giampiccolo, Bernardini e Conci (arXiv 2612.17671, dez. 2026): comparação de 405 redes neuronais
  para overdrives com botões (pOD-set). Confirma que um pedal com todos os botões a funcionar por rede neuronal
  ainda é investigação; para um pedal com muitas opções, o modelo de circuito continua a ser o caminho.
- Comunità, Steinmetz e Reiss (arXiv 2502.14405): modelos «caixa cinzenta» (filtros + não linearidade
  aprendidos) em muitos efeitos; Carson, Wright e Bilbao (arXiv 2505.11375) e arXiv 2505.04082: aliasing nas
  redes neuronais de distorção.
- Chowdhury (arXiv 2009.02833) e as notas dele de ADAA (CCRMA): já citados no `03`.

**O que os melhores oferecem (funcionalidades).**
- Bloco Drive da Fractal: cada tipo traz os seus valores, e por baixo há tipo de corte, díodos, resposta de
  graves, velocidade do amp. op. (slew), nível de limpo, mistura, EQ e sobreamostragem à escolha.
- Boss OD-200: 12 modos (overdrive, blues, médios, centauro, distorção, metal, fuzz…), boost antes ou depois
  com 15 tipos, em série ou em paralelo, gate e EQ de três bandas.
- Strymon Sunset: dois canais com seis circuitos, A→B, B→A ou em paralelo.
- Kernom Ridge: um botão contínuo que vai do corte suave e com folga ao duro e comprimido, simétrico ou
  assimétrico, com tom antes e depois do corte (analógico, com patente sobre o «morphing» analógico).
- JHS Bonsai: nove variantes do mesmo overdrive de médios num seletor; o equivalente existe para a distorção
  de amp. op. lento.
- Antes de um amp de muito ganho usa-se o overdrive com o Drive perto do zero e o Nível alto, para apertar os
  graves (Neural DSP, «How to use an overdrive pedal»); há pedais feitos só para isso, com o corte de graves
  em posições e um gate.
- Capturas NAM de pedais: põem-se à frente da captura do amp; a calibração de nível só vale se os níveis de
  entrada e saída do que está antes forem conhecidos (documentação do NAM).

**Famílias de circuitos** (nomes só neste documento; no produto, nomes e aspeto próprios, ver o `03`): médios
com díodos no laço (1979) e a variante assimétrica; limpo somado com germânio à massa (1994); pouco ganho e
banda larga com díodos em série no laço (1991); dois andares discretos em cascata; corte suave e duro
combinados com controlo de «espectro»; MOSFET à massa a 9–18 V; amp. op. lento com díodos à massa e filtro
(1978); transístor + amp. op. + corte duro com tom em cava (1978); amp. op. com germânio ou silício à massa,
sem tom (anos 70); LED com três bandas (1988); dois andares com EQ de giradores (anos 80/90). Os valores dos
componentes de cada família confirmam-se nos esquemas publicados antes de modelar; só o primeiro foi medido aqui.

## O que proponho

Os nomes são provisórios. As cinco vozes de hoje ficam (os presets soam como soavam); o que é novo entra no
fim das listas.

### O motor (a base)

- **O1. Andar de tom de cada circuito**: a equação do circuito, com a curva do potenciómetro, em vez do
  passa-baixo genérico. Medido: o erro cai de -7 para -46 dB e o chiado desce 2 a 4 dB.
- **O2. Laço resolvido como circuito**: o condensador e os díodos juntos, por passo implícito. Medido: no
  Drive 10, de -23 para -36 dB. É também o que os modos de distorção precisam (amp. op. lento, andares em cascata).
- **O3. Bancada e testes**: cada modo tem uma tabela tirada do SPICE (resposta ±1 dB, THD ±2 dB) e um teto
  de ruído conferidos no `BactoneTeste`; a bancada de `bancada-overdrive/` gera as tabelas.
- **O4. Nível real**: o pedal passa a ver a guitarra em volts, pela calibração da entrada que já existe para
  os modelos NAM (hoje assume 1,0 = 1 V; com a placa a +12 dBu a guitarra chega aos díodos uns 13 dB mais
  fraca do que num pedal a sério). Só nos modos novos, para não mexer nos presets.

### Modos de overdrive

| | Modo | O que é | Para quê |
| --- | --- | --- | --- |
| M1 | Clássico (fiel) | médios, díodos no laço, com o tom do circuito | o overdrive de sempre, mais cheio e com menos chiado |
| M2 | Apertado | o mesmo com o corte de graves em 6 posições, Brilho e mais Nível | empurrar capturas de muito ganho sem embrulhar os graves |
| M3 | Transparente (fiel) | limpo somado ao cortado com germânio à massa, a 18 V | subir e engrossar sem mudar o timbre (hoje é uma aproximação) |
| M4 | Azul | pouco ganho, banda larga, díodos em série no laço | a beira do corte; limpa com o volume da guitarra |
| M5 | Aberto | MOSFET à massa, sem bossa nos médios, 9/18 V | crunch tipo amp |
| M6 | Discreto | dois andares em cascata, brilhante | blues e ritmos que respondem à palheta |
| M7 | Natural | corte suave e duro combinados, botão Espectro | o som de estúdio, sem bossa nem cava |

### Modos de distorção

| | Modo | O que é | Para quê |
| --- | --- | --- | --- |
| D1 | Rato | amp. op. lento, díodos à massa, Filtro | do overdrive grosso ao quase fuzz |
| D2 | Laranja | transístor + amp. op. + corte duro, tom com cava | a distorção clássica de pedal |
| D3 | Setenta | amp. op. e díodos à massa (germânio ou silício), sem tom | crua e aberta |
| D4 | Britânica | LED e três bandas | «amp numa caixa» à frente de um modelo limpo |
| D5 | Metal | dois andares e médios paramétricos | muito ganho; a «serra» sueca nos extremos |

### Opções por bloco (vários modos de tudo)

Cada modo traz os seus valores; quem quiser muda cada bloco à parte, como no bloco Drive da Fractal.

- **B1. Díodos**: aos quatro de hoje juntam-se MOSFET, Schottky e Sem díodos (só o amp. op., um boost que
  satura nas linhas), e quantos em série de cada lado (1+1, 2+1, 2+2, 3+2).
- **B2. Onde corta**: no laço (suave), à massa (duro) ou os dois.
- **B3. Graves antes do corte**: Cheio / Normal / Apertado, além do Aperto contínuo que já existe.
- **B4. Tom**: do modo (circuito), Inclinação, Cava, Filtro (passa-baixo) ou Grave + Agudo.
- **B5. Agudos**: Corte de agudos (passa-baixo de 2.ª ordem, 3 a 12 kHz) e Brilho.
- **B6. Ganho**: Baixo / Normal / Alto.
- **B7. Alimentação**: 9 V e 18 V (existem) e Pilha fraca.
- **B8. Limpo**: a Mistura que existe e «só os graves limpos» (cruzamento de 80 a 400 Hz).
- **B9. Amp. op.**: Rápido / Lento.

### Funcionalidades novas

- **F1. Receitas**: 12 a 16 pontos de partida por estilo, num menu; mudam tudo de uma vez.
- **F2. Luz de corte e de ruído**: o LED do pedal acende com a quantidade de corte, e o painel mostra quantos
  dB de ruído o ajuste está a levantar (sai do ganho de sinal pequeno, que o modelo conhece).
- **F3. Dois andares**: dois modos no mesmo pedal, A→B, B→A ou em paralelo.
- **F4. Solo**: mais 0 a 12 dB depois do pedal, com MIDI learn.
- **F5. Captura**: um modelo NAM de pedal (do TONE3000 ou do utilizador) no lugar do circuito.
- **F6. Igualar o volume**: um toque mede e acerta o Nível ao som sem pedal.

### Ruído

- **R1.** Vem com o O1: nenhum modo fica mais brilhante do que o seu circuito (2 a 4 dB menos chiado no Clássico).
- **R2.** Teto de ruído por modo nos testes: a tabela da perda de sinal/ruído por modo e Drive; o teste falha
  se um modo passar o teto.
- **R3.** O Corte de agudos (B5) e a luz de ruído (F2).
- **R4.** Zumbido: nos modos de banda larga (os de distorção) o passa-altos de entrada nunca desce abaixo dos
  70 Hz, e o filtro de zumbido continua antes do pedal.
- **R5.** Aliasing dos modos de distorção abaixo de -80 dB (8x se for preciso): o «lixo» inarmónico também é ruído.
- **Não proponho** um gate ou expansor dentro do pedal: seria um segundo ponto de ganho comandado pela guitarra
  limpa, que a regra de patentes do gate proíbe até 2030 (US 7,957,546, ver o `01`). O gate do programa já faz esse trabalho.

## Ordem que recomendo

1. **Fase 1**: O1, O2, O3, R1, R2 e os modos M1, M2 e M3, com o Corte de agudos (B5).
2. **Fase 2**: a distorção (D1, D2, D3) com B1, B2, B9, R4 e R5.
3. **Fase 3**: M4 a M7, D4 e D5, e o resto dos blocos (B3, B4, B6, B7, B8).
4. **Fase 4**: F1 a F6, o O4 e o R3.

## Decidido (respostas do utilizador, 16/12/2026)

1. O Clássico fiel **substitui** o de hoje (não entra como modo à parte).
2. Primeiro a **Fase 1**.
3. A distorção virá **no mesmo pedal** (um menu com dois grupos).
4. **Nível real desde já**: os modos de circuito veem a guitarra em volts (a calibração da entrada).
5. O Transparente fiel também **substitui** o de hoje.
6. O Clássico usa o nível real.

## Fase 1: o que ficou feito (v0.88)

- **O1, O2**: `Source/Circuito.h`, um motor nodal (método DK) com uma peça não linear por sistema, sem reservar
  memória, com anti-aliasing por antiderivada dentro do passo. O Clássico e o Apertado são dois sistemas (corte e
  tom); o Transparente também (o andar de ganho com o amp. op. que satura; os díodos, as redes de limpo e o tom).
- **O3**: as tabelas do ngspice estão nos testes (resposta de sinal pequeno em 15 pontos x 6 frequências, ±1 dB:
  medido 0,6 dB; THD de um Lá em 3 níveis e 2 Drives, ±2 dB: medido 0,5 dB). Refazem-se com `bancada-overdrive/tabelas.py`.
- **M1, M2, M3**: Clássico (circuito inteiro), Apertado (variante nossa: acoplamento a 180 Hz, 10k + 250k, tom com
  0,1 µF) e Transparente (valores do artigo arXiv 2009.02833, figuras 10 e 11).
- **B5**: Corte de agudos (2.ª ordem, 3 a 12 kHz) e Brilho (±6 dB a 3,5 kHz), para todas as vozes.
- **R1**: o laço do Clássico leva também a capacidade dos díodos e a largura de banda do amp. op. (sem elas ficava
  1,5 dB mais brilhante do que a referência aos 6 kHz com o Drive no máximo). **R2**: teto de ruído por voz e Drive
  nos testes (perda de sinal/ruído com ponderação A; o que mede hoje e 1,5 dB de folga).
- Medido com a guitarra sintética contra o ngspice (erro, quanto mais baixo melhor): o Clássico do programa
  (pedal inteiro, Qualidade Normal, `compara.py`) -41 a -48 dB, com 1 V ou com o nível real; o Transparente
  (o protótipo `circuito.py`, que à mesma taxa dá o mesmo que o pedal) -30 a -42 dB, e -21 dB com o Ganho no máximo e
  a guitarra forte. Antes da v0.88 o Clássico media -7 dB.
- Diferenças para a proposta: o Graves do Transparente fica antes do circuito (dentro dele não fazia nada com pouco
  Drive); os 18 V ficaram só como a linha em que o amp. op. bate (com sinais normais não se ouve).
- **Por ouvir num PC**: tudo (nada foi ouvido); o volume contra a DI de referência.

## Fases 2, 3 e 4: o que ficou feito (v0.91)

- **Modos**: D1–D5 e M4–M7 em `Overdrive::redesNovas` (os seis da fase 3 com o mesmo esqueleto, tabela `Valores`),
  conferidos com `bancada-overdrive/ref_dist.py` + `compara_dist.py`: forma ±0,3 dB (fase 3) e ±0,7 dB (fase 2); a
  guitarra a ~1 V, erro -25 a -52 dB (o Discreto e o Laranja são os piores: o andar fixo satura de maneira diferente
  do SPICE). O Discreto corta nos dois sítios (no laço e à massa): só à massa tinha aliasing de -40 dB.
- **Blocos**: B1 (díodos e série), B2, B3, B4 (tom à parte depois do circuito), B6 (o ganho volta à saída só em parte,
  potência 0,4), B7 (pilha fraca: linhas a 2,2 V), B8 (cruzamento de 1.ª ordem), B9. Volumes com `nivel_dist.py`.
- **R4** feito; **R5**: -54 a -86 dB na Normal (a meta dos -80 dB só na Alta).
- **F1** (16 receitas, `BactoneProcessor::receitasOd`), **F2** (luz pela razão pico/RMS de 20 em 20 ms; o ruído pela
  tabela medida no teste, `Overdrive::ruidoDb`), **F3** (`overdrive2`, o atraso soma em série), **F4**, **F6**
  (mede 2 s de som com o pedal ligado). O **O4** já vinha da 0.88. **F5** (captura NAM de pedal) veio na v0.92: o modo Captura NAM (o Drive é o nível que entra no
  modelo; os blocos à volta continuam a valer; crossfade de 40 ms na troca; só no 1.º andar).

## Por decidir (perguntas ao utilizador; respondidas em cima)

1. O Clássico fiel (M1) entra como modo novo e o de hoje fica, ou o de hoje passa a ser o fiel? Recomendo modo
   novo: os presets que usam o Clássico de hoje não mudam (se passar a ser o fiel, ficam mais cheios e com menos agudos).
2. Fase 1 primeiro e depois a distorção, ou a distorção primeiro? Recomendo a Fase 1: a distorção precisa do O2.
3. Um só seletor com todos os modos, ou dois grupos (Overdrive e Distorção)? Com tudo feito são 17 modos
   (os 5 de hoje e 12 novos); recomendo dois grupos no mesmo menu.

## Limites desta proposta

- O circuito de referência é uma simulação com os valores publicados e um amp. op. simplificado, não um
  pedal medido. Nada foi ouvido: as medidas usam a guitarra sintética e senos.
- Só a família dos médios foi simulada. As outras estão descritas de memória e pelos excertos da pesquisa.
- A pesquisa na web só devolveu excertos; do arXiv e do CCRMA li os resumos e as notas; o arquivo do DAFx não abriu.
- Patentes e marcas: vale o que o `03` e o `01` dizem. O botão contínuo de «morphing» de corte tem uma patente
  analógica de um fabricante; uma versão digital (interpolar os parâmetros dos díodos) precisa de parecer antes de se vender.

## Fontes

- Circuito e medições: `bancada-overdrive/` (ngspice 42, Python).
- [Rí et al., benchmark de redes para overdrives (arXiv 2612.17671)](https://arxiv.org/abs/2612.17671)
- [Comunità, Steinmetz, Reiss, caixa preta e cinzenta (arXiv 2502.14405)](https://arxiv.org/abs/2502.14405)
- [Carson, Wright, Bilbao, anti-aliasing por afinação (arXiv 2505.11375)](https://arxiv.org/abs/2505.11375)
- [Aliasing em modelos de amp por ativações suaves (arXiv 2505.04082)](https://arxiv.org/abs/2505.04082)
- [Chowdhury, comparação de técnicas num overdrive (arXiv 2009.02833)](https://arxiv.org/abs/2009.02833)
- [Chowdhury, notas de ADAA (CCRMA)](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html)
- [DAFx 2026, artigo 24: modelo WDF explícito de um overdrive com MOSFET](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_24.pdf)
- [Fractal Audio Wiki, bloco Drive](https://wiki.fractalaudio.com/wiki/index.php?title=Drive_block)
- [Boss OD-200](https://www.boss.info/products/od-200/)
- [Strymon Sunset](https://www.strymon.net/product/sunset/)
- [Kernom Ridge, análise da MusicRadar](https://www.musicradar.com/guitars/guitar-pedals/kernom-ridge-overdrive-review)
- [JHS Bonsai, análise da Premier Guitar](https://www.premierguitar.com/gear/jhs-bonsai-review)
- [Neural DSP, como usar um overdrive](https://neuraldsp.com/articles/how-to-use-an-overdrive-pedal)
- [NAM, calibração de níveis](https://neural-amp-modeler.readthedocs.io/en/stable/tutorials/calibration.html)
- [ElectroSmash, análise do overdrive de médios](https://electrosmash.com/tube-screamer-analysis) e [da distorção de amp. op. lento](https://electrosmash.com/proco-rat)
