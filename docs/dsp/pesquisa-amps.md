# Tone Draw — Pesquisa: o que há publicado sobre bons amps modelados, e o plano para o amp nativo

8 dez 2026

Pedido do utilizador: procurar o que há disponível sobre bons amps modelados, mostrar as fontes e traçar
um plano para melhorar o amp nativo (`docs/dsp/05-amp-nativo.md`). **Consultar este documento sempre que
se mexer no amp nativo** e dizer ao utilizador quando algo daqui servir para o que ele pede (a secção
«Quando serve o quê» faz a ponte).

## Como foi feita (e o que falta confirmar)

- Do ambiente da sessão só abria o GitHub. O **código aberto foi lido** (os ficheiros indicados); os
  **artigos, as páginas de construtores e as patentes só foram encontrados** pela pesquisa na web: deles
  conhece-se o resumo que a pesquisa devolveu, não o texto. Antes de implementar a partir de um artigo, lê-lo.
- O estado das patentes não foi confirmado (o Google Patents não abria).

## Fontes

### Código aberto (lido)

| Projeto | Licença | O que tem de útil | Ficheiros lidos |
| --- | --- | --- | --- |
| [AudioTK](https://github.com/AudioTK/AudioTK) | BSD | Modelos de tríodo (Koren, Koren melhorado, Leach, Munro-Piazza, Dempwolf) e um andar resolvido por Newton em cada amostra | `ATK/Preamplifier/DempwolfTriodeFunction.h`, `KorenTriodeFunction.h`, `TriodeFilter.h` |
| [Guitarix](https://github.com/brummer10/guitarix) | GPL 2 ou posterior (o conjunto, GPL 3 ou posterior) | Tabelas de válvula por resistência de grelha (68 kΩ e 250 kΩ, 2001 pontos), parâmetros de Koren de ~50 válvulas (EL34, 6L6GC, EL84, 6V6, KT88…), o cátodo realimentado por um passa-baixo | `trunk/tools/tube_transfer.py`, `trunk/src/faust/guitarix.lib`, `gxamp.dsp` |
| [SwankyAmp](https://github.com/resonantdsp/SwankyAmp/) | GPL 3 ou posterior | Modelo ajustado a uma simulação de circuito (LTspice: senos de 0,1 a 50 V de pico e impulsos, a 96 kHz); a calibração do nível de entrada em volts | `README.md`, `docs/level-calibration.md` |
| [Kapitonov Plugins Pack](https://github.com/olegkapitonov/Kapitonov-Plugins-Pack) | GPL 3 ou posterior | Um amp completo simples; o sag é um anel (a potência de saída filtrada encolhe o sinal à entrada do andar de potência, entre 1 e 2,5 vezes) | `LV2/kpp_tubeamp/kpp_tubeamp.dsp` |
| [neural-amp-modeler](https://github.com/sdatkinson/neural-amp-modeler) | MIT | Como se mede o erro (ESR, pré-ênfase, MRSTFT opcional) e os degraus de qualidade (ESR 0,01 / 0,035 / 0,1 / 0,3); o nível de entrada em dBu nos metadados | `nam/train/core.py`, `nam/train/lightning_module.py` |
| [chowdsp_wdf](https://github.com/Chowdhury-DSP/chowdsp_wdf) | BSD | Filtros de onda digitais (WDF) em C++, com adaptador R | página |
| [LiveSPICE](https://github.com/dsharlet/LiveSPICE) | MIT | Simulador de circuitos em tempo real (C#) | `README.md` |
| [ACME.jl](https://github.com/HSU-ANT/ACME.jl) | MIT | Simulador pelo método de Holters e Zölzer (Julia; para usar fora do programa) | `LICENSE.md` |
| [ToobAmp](https://github.com/rerdavies/ToobAmp) | MIT | Tone stacks de três amps clássicos | `LICENSE.md` |
| [RTNeural](https://github.com/jatinchowdhury18/RTNeural), [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | BSD, MIT | Motores de redes neuronais (o segundo já está no programa) | página |
| [Proteus](https://github.com/GuitarML/Proteus), [AIDA-X](https://github.com/AidaDSP/AIDA-X) | GPL 3 | Capturas por LSTM | página |
| [RT-WDF](https://github.com/RT-WDF/rt-wdf_lib), [OpenAmp](https://github.com/Alec-Wright/OpenAmp) | **não vista** | Só para ler | `README.md` |

Números tirados do código (para não os ir buscar outra vez):

- **Tríodo de Dempwolf e Zölzer** (AudioTK, BSD), 12AX7 medidas:
  `Ik = G·(ln(1 + exp(C·(Vak/μ + Vgk)))/C)^γ`, `Ig = Ig0 + Gg·(ln(1 + exp(Cg·Vgk))/Cg)^ξ`, `Ia = Ik − Ig`.

  | Conjunto | G | μ | γ | C | Gg | ξ | Cg | Ig0 |
  | --- | --- | --- | --- | --- | --- | --- | --- | --- |
  | de origem | 1,371e-3 | 83,9 | 1,349 | 4,56 | 3,263e-4 | 1,156 | 11,99 | 3,917e-8 |
  | alternativo 1 | 2,242e-3 | 103,2 | 1,26 | 3,40 | 6,177e-4 | 1,314 | 9,901 | 8,025e-8 |
  | alternativo 2 | 2,173e-3 | 100,2 | 1,28 | 3,19 | 5,911e-4 | 1,358 | 11,76 | 4,527e-8 |

- **Guitarix**: corrente de grelha `Ig = exp(7,75·Vgk − 10,3)`; parâmetros de Koren (μ, ex, kg1, kg2, kp, kvb):
  12AX7 100 / 1,4 / 1060 / — / 600 / 300 (os nossos); EL34 11,0 / 1,35 / 650 / 4200 / 60 / 24;
  6L6GC 8,7 / 1,35 / 1460 / 4500 / 48 / 12; EL84 21,3 / 1,24 / 401,7 / 4500 / 111 / 17,9;
  6V6 12,67 / 1,198 / 915 / 4500 / 38,07 / 30,2; KT88 8,8 / 1,35 / 730 / 4200 / 32 / 16.
- **SwankyAmp**: 1.º andar 12AT7 em cátodo comum (22 nF e 470 kΩ na grelha, 100 kΩ na placa, 820 Ω e 680 nF no
  cátodo), ganho de pequeno sinal 35,1; com os botões de origem, uma amostra a 0 dBFS são 6,16 V na grelha.
- **NAM**: perda = MSE (peso 1), com pré-ênfase e MRSTFT opcionais; `input_level_dbu` nos metadados do `.nam`
  (os dBu a que corresponde 0 dBFS na captura).

### Artigos (encontrados, não abertos)

| Tema | Fonte |
| --- | --- |
| Base | [tese de D. Yeh](https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf) · [Yeh, Abel e Smith, IEEE 2010](https://ccrma.stanford.edu/~dtyeh/papers/yeh10_taslp.pdf) · [revisão de Pakarinen e Yeh, CMJ 2009](https://www.effectrode.com/wp-content/uploads/2018/08/a_review_of_digital_techniques_for_modeling_guitar_amplifiers.pdf) · [tese de J. Macak](https://ccrma.stanford.edu/~jingjiez/portfolio/gtr-amp-sim/pdfs/Real-time%20Digital%20Simulation%20of%20Guitar%20Amplifiers%20as%20Audio%20Effects.pdf) |
| Válvulas | [Dempwolf e Zölzer, tríodo com corrente de grelha medida, DAFx 2011](https://dafx.de/paper-archive/details/MGMeIyM6_9oAzOgKCuzEqw) · [Koren, modelos de tríodo e pêntodo](https://www.normankoren.com/Audio/Tubemodspice_article.html) · [Cohen e Hélie, DAFx 2010](https://dafx.de/paper-archive/details/yZNxN3FPA2HJUN5vKmCG0A) |
| Prévio e potência | [Macak e Schimmel, prévio, inversor de fase e push-pull com realimentação, DAFx 2010](https://dafx.de/paper-archive/details/KotNLLBUHr-Wb7CEhWR_DA) · [Macak e Schimmel, potência com transformador e coluna em vários níveis de complexidade, DAFx 2011](https://dafx.de/paper-archive/details/IV9AdFRgtfFewuNXM7JAfA) · [Macak, Holters e Schimmel, prévio, 2012](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Mačák-Holters-Schimmel-2012-Simulation-of-Fender-Type-Guitar-Preamp-using-Approximation-and-State-Space-Model.pdf) · [Holters e Zölzer, método geral de espaço de estados, EUSIPCO 2015](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2015/papers/1570103545.pdf) · [Dempwolf, Holters e Zölzer, circuitos com potenciómetros, DAFx 2010](https://www.dafx.de/paper-archive/details/74c2I_PbWhkM6MUukii5IQ) |
| Transformador | [Paiva, Pakarinen, Välimäki e Tikander, EURASIP 2011](https://link.springer.com/content/pdf/10.1155%2F2011%2F347645.pdf): a distorção fica abaixo de ~100 Hz num transformador pequeno e de ~30 Hz num grande · [Macak, EURASIP 2011](https://asp-eurasipjournals.springeropen.com/track/pdf/10.1155/2011/629309.pdf) |
| Afinar contra medições | [Esqueda, Kuznetsov e Parker, caixa branca diferenciável, DAFx 2021](https://dafx.de/paper-archive/details/BuG_2piIUOi3oZvJGTn48g) · [Eichas e Zölzer, caixa cinzenta, JAES 2018](https://aes2.org/publications/elibrary-page/?id=19874) · [DDSP Guitar Amp](https://arxiv.org/abs/2408.11405) (menos de 10 % das operações de uma rede com resultado comparável) · [Miklanek et al., DAFx 2023](https://dafx.de/paper-archive/details/UYVDlRJ95vRRQbsqJVUvqw), com [gravações de um amp real](https://zenodo.org/record/7970723) (licença por ver) |
| Redes e escuta | [End-to-End Amp Modeling](https://arxiv.org/abs/2403.08559) · [Wright e Välimäki, perda percetual](https://arxiv.org/abs/1911.08922) · [Damskägg et al.](https://arxiv.org/abs/1811.00334) · [Open-Amp](https://arxiv.org/abs/2411.14972) · [levantamento de 2025](https://arxiv.org/abs/2502.14405) |

### Construtores e fabricantes (encontrados, não abertos)

- Aiken: [sag](https://www.aikenamps.com/index.php/what-is-sag) (três origens, a começar no retificador) ·
  [distorção de bloqueio](https://www.aikenamps.com/index.php/what-is-blocking-distortion) (as grelhas das
  válvulas de potência a conduzir) · [inversor de fase](https://aikenamps.com/index.php/the-long-tail-pair) ·
  [carga reativa de coluna](https://aikenamps.com/index.php/designing-a-reactive-speaker-load-emulator)
- Valve Wizard: [seguidor de cátodo ligado em contínua](https://valvewizard.co.uk/dccf.html) (compressão macia
  só na meia-onda positiva, sem bloqueio)
- Fractal: [bloco Amp](https://wiki.fractalaudio.com/wiki/index.php?title=Amp_block) ·
  [guia dos blocos](https://www.fractalaudio.com/downloads/manuals/fas-guides/Fractal-Audio-Blocks-Guide.pdf) ·
  [fonte de alimentação](https://forum.fractalaudio.com/goto/post?id=1320148) (o sag é a impedância da fonte; a
  constante de tempo é resistência × capacidade)
- Kuehnel: [fonte de alimentação em DSP](https://www.ampbooks.com/mobile/dsp/power-supply/)
- Rob Robinette: [como distorce um amp de válvulas](https://robrobinette.com/Tube_Guitar_Amp_Overdrive.htm)

### Patentes (estado por confirmar)

- [US8275477](https://patents.google.com/patent/US8275477): a pesquisa dá-a como caducada (taxas);
  [US8271109](https://patents.google.com/patent/US8271109), da mesma família: estado não visto.
- Anos 90 ([US5734725](https://patents.google.com/patent/US5734725),
  [US5636284](https://patents.google.com/patent/US5636284),
  [US5434536](https://patents.google.com/patent/US5434536)): já passaram os 20 anos.
- Mais novas, por ler: [US8610498](https://patents.google.com/patent/US8610498) (retificação variável num amp),
  as da Fractal, da Kemper e da Neural DSP (não encontradas).
- O plano usa métodos de artigos académicos e do Koren (1996). Vale a regra 6 do `README.md` desta pasta.

## O amp nativo hoje, contra o que as fontes modelam

| Parte | Hoje | O que as fontes fazem a mais |
| --- | --- | --- |
| Entrada | 0 dBFS = 2 V na grelha (`Amp::voltsPorUnidade`) | Ligar isso aos dBu da placa e ao `input_level_dbu` de um NAM |
| Tríodos | Koren contra a reta de carga, tabela estática; grelha por Child-Langmuir | Corrente de grelha medida (Dempwolf); o andar com estado (cátodo e acoplamento dentro da conta) |
| Seguidor de cátodo | Existe desde a v0.45, com uma curva empírica | A curva tirada do circuito |
| Inversor de fase | Não há (só uma «voz» por tipo de potência) | Par diferencial explícito |
| Válvulas de potência | `tanh` com cruzamento, estático | Pêntodos com grelha de blindagem; grelhas a conduzir e a polarização a fugir com a nota |
| Fonte | Envolvente (8 e 150 ms) | Circuito: a corrente das válvulas descarrega o condensador pela resistência do retificador |
| Transformador | Fluxo que satura nos graves | Chega (Paiva) |
| Coluna | Uma curva típica por variação | Curva por tipo de coluna |
| Afinação | Guitarra sintética; uma vez contra três NAM (v0.46) | Referência por simulação de circuito e otimizador |

## Plano, por ordem de ganho contra custo

0. **Régua.** Calibração em volts ligada aos dBu; referência por simulação de circuito, andar a andar, fora
   do programa; medidas novas no `BactoneTeste` (ESR com pré-ênfase, nível aos 5, 50 e 500 ms de uma rajada,
   fator de crista contra o Drive). **Feito a 8 dez 2026**: `BactoneTeste --amp-regua`, ver `08-regua-amp.md`
   (falta só correr com `--nam` num PC com os modelos).
1. **Corrente de grelha**: primeiro **corrigir o andar frio** (a tabela faz a corrente de grelha contra o
   cátodo em repouso; sem condensador no cátodo está errado: −22 dB aos 3 V, ver a régua); depois a de
   Dempwolf em vez da de Child-Langmuir (mesma tabela, sem custo de CPU; a régua diz que vale pouco: outra
   válvula já difere −25 a −36 dB).
2. **Andares com estado**: tabela a duas dimensões (entrada × tensão do condensador de cátodo) ou duas a três
   iterações de Newton. A régua mediu para que serve: 30 ms depois de uma nota forte o andar do amp está a
   −11 dB e o circuito a −4 dB (a nota seguinte sai apagada).
3. **Seguidor de cátodo pela curva do circuito** (já existe desde a v0.45; falta compará-lo com a referência).
4. **Andar de potência**: inversor de fase explícito, grelhas das válvulas de potência a conduzir (a
   polarização foge durante a nota e volta), pêntodos de Koren. É onde deve nascer o ataque natural (para
   reduzir o seguidor de ataque das v0.54 e v0.59) e baixar os picos (hoje +4 a +10 dBFS antes do limitador,
   contra +0,3 de um NAM com o mesmo volume).
5. **Sag como circuito**, com nós separados para placa, blindagem e prévio.
6. **Impedância da coluna por tipo de coluna.** No transformador não gastar.
7. **Afinação automática** dos valores dos componentes contra as referências, sem rede neuronal no programa.

Os passos 2 e 4 pesam no CPU e têm de respeitar o teste que proíbe reservar memória no áudio.

**Depois da régua (8 dez 2026), a ordem que os números pedem:** o andar frio (passo 1, primeira parte), os
andares com estado (passo 2) e só depois o resto. Antes e depois de cada passo: `BactoneTeste --amp-regua` e
comparar com a linha de base de `08-regua-amp.md`.

## Quando serve o quê

| Se o utilizador disser… | Ver | Fonte |
| --- | --- | --- |
| «falta ataque», «a palhetada não se sente» | passo 2 (a nota a seguir a uma forte sai apagada: medido na régua) e passo 4 (polarização das válvulas de potência) | Aiken (bloqueio), Macak e Schimmel 2010, Fractal |
| «o Lead A soa comprimido / sem carácter», «falta o corte de um lado» | passo 1 (o andar frio corta dos dois lados; no circuito corta de um) | a régua (`08-regua-amp.md`, ponto 2), Valve Wizard |
| «não respira», «não comprime como um amp» | passo 5 (sag como circuito) | Aiken (sag), Fractal, Kuehnel, Kapitonov |
| «áspero», «duro com o ganho alto» | passos 1 e 2 (grelha macia, andar com estado) | Dempwolf e Zölzer, AudioTK, Guitarix |
| «os graves ficam moles ou apertados com esta coluna» | passo 6 | Aiken (carga reativa), Macak e Schimmel 2011 |
| «o Crunch/Lead não canta», compressão macia | passo 3 | Valve Wizard |
| «compara com este amp ou com este NAM» | passo 0 e `06-comparar-e-escutar.md` | NAM (ESR, dBu), SwankyAmp (volts) |
| «quero outro tipo de válvulas de potência» | passo 4 | parâmetros de Koren (Guitarix, Koren) |
| «soa a digital nos agudos» | anti-aliasing (`05-amp-nativo.md`) e funções macias | Dempwolf (curvas sem cantos) |
| «afina sozinho contra uma gravação» | passo 7 | Esqueda et al., Eichas e Zölzer, DDSP Guitar Amp |
