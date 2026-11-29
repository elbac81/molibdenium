# Tone Draw — Reverb e delay: investigação e desenho

29 nov 2026 · Filipe

## Resumo

O reverb do Tone Draw deve ter dois motores clássicos e publicados: um **plate tipo Dattorro (1997)** e uma **rede de atraso com realimentação (FDN, Jot)** para salas e halls. O shimmer é um transpositor de oitava **dentro do laço** do FDN; o hold é o laço posto sem perdas, com a entrada cortada e um cruzamento suave.

- Estas estruturas estão publicadas há 25 a 60 anos e são usadas em código aberto; não encontrei patente ativa sobre o núcleo.
- O shimmer vem de técnicas de estúdio do início dos anos 80 e está descrito publicamente (Eventide, Valhalla, Spin Semiconductor).
- O delay deve ter três vozes: digital, fita (wow, flutter e saturação no laço) e analógico BBD (modelo publicado de Holters e Parker, 2018).
- O cuidado com licenças é real aqui: vários dos melhores modelos abertos (CAPS Plate, ChowTape) são **GPL** e não se podem copiar para um produto fechado. Usa-se a matemática dos artigos, não o código.

Não sou advogado: as patentes de efeitos específicos de marcas como Strymon ou Eventide devem entrar na pesquisa profissional antes de vender.

## Algoritmos de reverb

| Algoritmo | Origem | Como funciona | Som | Uso no Tone Draw |
| --- | --- | --- | --- | --- |
| Schroeder (pentes + passa-tudo) | Schroeder e Logan, anos 60 | Filtros de pente em paralelo e passa-tudo em série | Metálico, "flutter" | Não |
| Plate de Dattorro | Dattorro, JAES 1997; estrutura de Griesinger (Lexicon) | Difusão de entrada com 4 passa-tudo + "tanque" em forma de oito com atrasos modulados e amortecimento | Denso, liso, clássico de guitarra; o tanque tem ganho unitário, por isso decay = 1 dá freeze | **Motor Plate** |
| FDN | Gerzon; Stautner e Puckette; Jot (anos 90) | N linhas de atraso cruzadas por uma matriz ortogonal (Hadamard ou Householder) | Muito natural; tempo de decaimento controlável por banda | **Motor Hall/Room e base do shimmer** |
| Convolução | Respostas impulsivas medidas | Convolução com um IR real | Realista, mas estática; sem hold nem shimmer naturais | Opcional, como o IR de colunas |
| Mola | Hammond, patente de 1939 | Modelo de dispersão da mola | O "boing" dos combos | Futuro motor Spring |

Na FDN, o ganho de cada linha é ajustado ao seu comprimento para que todas decaiam ao mesmo ritmo (método de Jot), e um filtro em cada linha dá decaimento mais curto nos agudos. Modular ligeiramente os comprimentos das linhas tira a cor metálica: Frenette mostrou que 8 linhas com 4 moduladas soam melhor do que 12 linhas sem modulação.

## Shimmer e hold

### Shimmer

O transpositor tem de estar **dentro do laço**: cada volta sobe mais uma oitava, e a cauda sobe enquanto se desvanece. Antes ou depois do reverb só daria uma cópia transposta.

Como o fazer bem:

1. **Onde entra.** Tirar um envio da saída do FDN, transpor, filtrar e somar de volta à entrada com um controlo "Shimmer" (0 = reverb normal). Num FDN entra uma vez para todas as linhas; num plate de Dattorro seriam precisos dois transpositores, um por metade do oito.
2. **Que transpositor.** Dentro do laço a latência quase não importa, por isso pode usar-se um de alta qualidade: o motor de sub-bandas do octaver do Tone Draw (+12 limpo) ou o Signalsmith Stretch (MIT). O clássico granular de dois grãos com cruzamento é mais barato e dá o "brilho de orquestra" que a Valhalla descreve.
3. **Filtros no laço.** Passa-alto a ~200 Hz e passa-baixo a ~8 kHz no ramo do shimmer, para não acumular graves nem aspereza a cada volta.
4. **Limitador suave no laço**, para nunca auto-oscilar.
5. **Intervalos.** +12 por omissão; +7 (quinta) e −12 como opções; modo duplo +12/+19.

### Hold (freeze)

O hold põe o reverb em sustentação infinita:

1. Ganho do laço para exatamente 1 e amortecimento desligado (filtros de linha com ganho unitário).
2. Entrada cortada (freeze) ou mantida (modo "camadas", para ir somando notas).
3. **Cruzamento de 50 a 100 ms** ao entrar e sair, para não haver estalido nem salto de volume.
4. Modulação mantida mas com interpolação passa-tudo, para o som não ficar estático nem perder agudos.
5. Com shimmer ligado, o transpositor congela também; se não, a cauda subiria para sempre.
6. Ao sair do hold, o decaimento volta ao valor do botão ao longo do cruzamento.

No plate de Dattorro isto é quase grátis: o tanque já tem ganho unitário, por isso decay = 1 dá freeze, como notam implementações publicadas na lista da CCRMA.

## Delay

| Voz | Modelo | O que a faz soar bem |
| --- | --- | --- |
| Digital | Linha de atraso com interpolação de Lagrange de 3.ª ordem; filtros passa-alto e passa-baixo no laço | Repetições limpas; mudar o tempo por cruzamento (sem efeito de fita) |
| Fita | Wow (LFO lento ~0,5 Hz) + flutter (~5–10 Hz) + componente aleatória; saturação suave no laço com ADAA; "head bump" nos graves; perda de agudos a cada repetição; várias cabeças | Repetições que escurecem e se desfazem; mudar o tempo faz subir ou descer a afinação, como a fita |
| Analógico (BBD) | Modelo de Holters e Parker (DAFx 2018): taxa de amostragem variável do relógio do BBD com os filtros de entrada e saída do circuito; aliasing próprio do BBD tratado à parte (Gabrielli, DAFx25) | Repetições escuras e quentes, modulação tipo coro |

Funções que todos os bons delays têm:

- Tempo em ms ou sincronizado (tap tempo e tempo do anfitrião), com divisões 1/4, 1/8 com ponto e tercinas.
- **Ducking**: as repetições baixam enquanto se toca e voltam quando se para (envelope do sinal seco).
- Ping-pong e estéreo com tempos diferentes à esquerda e à direita.
- Realimentação acima de 100 % com limitador suave, para auto-oscilação controlada.
- Reverse (grãos invertidos com cruzamento) como modo extra.
- Série ou paralelo com o reverb, como já está previsto no Tone Draw.

## Patentes e licenças

As estruturas base são antigas e publicadas: Schroeder (anos 60), Gerzon e Stautner/Puckette (anos 70–80), Dattorro (1997), Jot (anos 90). Pedidos de patente de reverb de Jot dos anos 90 e de 2002 já passaram os 20 anos. Não encontrei patente ativa sobre o shimmer no laço nem sobre o freeze; ambos são técnicas de estúdio dos anos 80. As patentes ativas que apareceram são de outros campos (áudio binaural e multicanal da Dolby).

| Fonte | O que dá | Licença | Uso num produto vendido |
| --- | --- | --- | --- |
| [Dattorro, Effect Design Part 1 (1997)](https://ccrma.stanford.edu/%7Edattorro/EffectDesignPart1.pdf) | Plate completo com todos os tempos e coeficientes | Artigo publicado | Implementar a partir do artigo |
| [Julius O. Smith, história das FDN](https://ccrma.stanford.edu/~jos/book2000/History_FDNs_Artificial_Reverberation.html) | Teoria das FDN e escolha da matriz | Livro público | Implementar a partir do texto |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | Transpositor de alta qualidade para o shimmer | MIT | Pode usar-se |
| [chowdsp_utils — Dattorro e BBD](https://ccrma.stanford.edu/~jatin/chowdsp/chowdsp_utils/namespacechowdsp_1_1BBD.html) | Implementações de plate e do BBD de Holters/Parker | A confirmar módulo a módulo | Só depois de ver a licença |
| [CAPS Plate (Tim Goetze)](https://sources.debian.org/src/caps/0.9.26-1/Reverb.h) | Plate de Dattorro | GPL | **Não copiar** |
| [ChowTape](https://github.com/jatinchowdhury18/AnalogTapeModel) | Modelo físico de fita | GPLv3 | **Não copiar**; ler só o artigo do DAFx 2019 |
| [Holters e Parker, BBD (DAFx 2018)](https://dafx.de/paper-archive/details/KbFTgvcTMmHQ2bHZvOUekw) | Modelo de BBD | Artigo publicado | Implementar a partir do artigo |

Marcas: não usar nomes como BigSky, TimeLine, El Capistan, H9 ou Valhalla na interface ou na publicidade.

## Arquitetura recomendada e parâmetros

### Reverb

1. **Pré-atraso** (0 a 250 ms, sincronizável).
2. **Difusão de entrada**: 4 passa-tudo em série.
3. **Motor** à escolha: Plate (tanque de Dattorro) ou Hall/Room (FDN de 8 linhas, matriz de Householder, 4 linhas moduladas).
4. **Amortecimento** em cada linha: decaimento em graves, médios e agudos separados.
5. **Ramo de shimmer** (só no motor FDN): envio da saída → transpositor → passa-alto 200 Hz / passa-baixo 8 kHz → limitador → soma à entrada.
6. **Hold** com cruzamento de 50 a 100 ms, conforme a secção anterior.
7. **Saída estéreo** com largura e EQ de duas prateleiras.

| Parâmetro do reverb | Gama | Por omissão |
| --- | --- | --- |
| Motor | Plate / Room / Hall | Plate |
| Decaimento | 0,2 a 20 s, ou Hold | 2,5 s |
| Pré-atraso | 0 a 250 ms | 20 ms |
| Amortecimento de agudos / graves | 1 a 16 kHz / 50 a 500 Hz | 6 kHz / 100 Hz |
| Modulação | 0 a 100 % | 30 % |
| Shimmer | 0 a 100 % | 0 |
| Intervalo do shimmer | +12 / +7 / −12 / +12 e +19 | +12 |
| Hold | Desligado / Freeze / Camadas | Desligado |
| Mistura | 0 a 100 % | 25 % |

### Delay

1. Linha de atraso estéreo até 4 s com interpolação de Lagrange.
2. **Laço**: filtros, saturação (fita), modelo BBD (analógico), limitador.
3. **Modulação**: wow e flutter (fita) ou coro (BBD).
4. **Ducking** pelo envelope do sinal seco.

| Parâmetro do delay | Gama | Por omissão |
| --- | --- | --- |
| Voz | Digital / Fita / Analógico | Fita |
| Tempo | 20 ms a 4 s, ou divisões | 1/4 com ponto |
| Repetições | 0 a 110 % | 35 % |
| Filtro do laço | Passa-alto 20–800 Hz, passa-baixo 1–16 kHz | 80 Hz / 5 kHz |
| Idade da fita (wow, flutter, perdas) | 0 a 100 % | 30 % |
| Ducking | 0 a 100 % | 0 |
| Estéreo | Mono / Ping-pong / L-R separados | Mono |
| Mistura | 0 a 100 % | 25 % |

Modo simples: Tipo, Tempo, Repetições e Mistura no delay; Tipo, Decaimento, Mistura, Shimmer e um botão Hold no reverb.

## Testes

| Teste | O que tem de acontecer |
| --- | --- |
| Impulso no reverb (palmada ou clique) | Cauda lisa, sem ecos discretos nem tom metálico |
| Nota longa com Hold ligado durante 60 s | Volume estável (±0,5 dB), sem perda de agudos, sem estalido ao entrar ou sair |
| Shimmer a 100 % durante 30 s | Sobe de oitava sem acumular graves nem saturar |
| Shimmer + Hold | A cauda congela; não continua a subir |
| Delay de fita: mudar o tempo a tocar | A afinação desliza, sem cliques |
| Delay digital: mudar o tempo a tocar | Cruzamento limpo, sem efeito de fita |
| Repetições a 110 % | Auto-oscila mas fica sob controlo do limitador |
| Ducking a 50 % | As repetições baixam enquanto se toca e voltam depois |
| CPU com reverb e delay ligados | Medir por instância e com o shimmer |

## Fontes

- [Dattorro — Effect Design Part 1 (JAES, 1997)](https://ccrma.stanford.edu/%7Edattorro/EffectDesignPart1.pdf)
- [Julius O. Smith — história das FDN](https://ccrma.stanford.edu/~jos/book2000/History_FDNs_Artificial_Reverberation.html)
- [Dal Santo et al. — otimização de FDN (Aalto)](https://www.arxiv.org/pdf/2402.11216v1)
- [Patente US 8,204,240 — revisão de Jot e Frenette](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8204240)
- [Sound On Sound — Eventide ShimmerVerb](https://www.soundonsound.com/reviews/eventide-shimmerverb)
- [Valhalla Shimmer — notas do autor](https://www.valhalladsp.com/shimmer/ValhallaShimmerNotes.pdf)
- [Spin Semiconductor — shimmer no FV-1](http://www.spinsemi.com/forum/viewtopic.php?t=144)
- [Lista CCRMA — tanque com decay = 1 como freeze](https://cm-mail.stanford.edu/pipermail/cmdist/2016-September/007449.html)
- [Holters e Parker — modelo de BBD (DAFx 2018)](https://dafx.de/paper-archive/details/KbFTgvcTMmHQ2bHZvOUekw)
- [Gabrielli — antialiasing em BBD (DAFx25)](https://dafx25.dii.univpm.it/wp-content/uploads/2025/09/DAFx25_paper_29.pdf)
- [Raffel e Smith — modelação prática de BBD (DAFx 2010)](https://dafx.de/paper-archive/details/JhVfAOFXD1lAtctkMTUODg)
- [ChowTape (GPLv3)](https://github.com/jatinchowdhury18/AnalogTapeModel)
- [chowdsp_utils — BBD](https://ccrma.stanford.edu/~jatin/chowdsp/chowdsp_utils/namespacechowdsp_1_1BBD.html)
- [CAPS — Reverb.h (GPL)](https://sources.debian.org/src/caps/0.9.26-1/Reverb.h)
- [Signalsmith Stretch (MIT)](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- [Wikipedia — Reverb effect](https://en.wikipedia.org/wiki/Reverb_effect)
