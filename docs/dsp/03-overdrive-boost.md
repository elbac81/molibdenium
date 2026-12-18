# Tone Draw — Overdrive e boost: investigação e desenho

29 nov 2026 · Filipe

## Resumo

O overdrive e o boost do Tone Draw devem ser **modelos de circuito próprios**, construídos com filtros de onda digitais (WDF) e análise nodal, com antialiasing por antiderivada (ADAA) e sobreamostragem moderada. É a mesma família de técnicas dos melhores plugins, e está toda publicada e livre.

- Os circuitos clássicos (Tube Screamer de 1979, Rangemaster dos anos 60, Klon de 1994) **não têm patentes ativas**; o Klon nunca foi patenteado.
- O risco real não são patentes: são **marcas e trade dress**. O processo do Klon contra a Behringer foi por copiar nome, logótipo e aspeto, não o circuito.
- Para código há ótimas bases em licença BSD-3: [chowdsp_wdf](https://arxiv.org/abs/2210.12554v1) (biblioteca WDF), [RTNeural](https://github.com/jatinchowdhury18/RTNeural) e o modelo do Klon da ChowDSP.
- Com o NAM a seguir, o boost é tão importante como o overdrive: é ele que "empurra" a captura do amp, por isso o nível de saída tem de ser calibrado ao nível de entrada que a captura espera.

Proposta: um overdrive com três caracteres de circuito próprio (bossa nos médios, transparente, assimétrico) e um boost com três vozes (limpo, agudos, médio-agudos).

## Os circuitos clássicos e o que os faz soar bem

| Circuito | Ano | Ideia do circuito | O que o faz soar bem |
| --- | --- | --- | --- |
| Tube Screamer (Maxon/Ibanez, Susumu Tamura) | 1979 | Amp-op com díodos no laço de realimentação (clipping suave), passa-alto a ~720 Hz antes do clipping, controlo de tom passivo/ativo | Bossa nos médios, graves apertados antes do amp; ótimo para empurrar um amp de alto ganho |
| Klon Centaur (Bill Finnegan) | 1994 | Mistura do sinal limpo com o distorcido, díodos de germânio para a massa (clipping duro), carga de alimentação a 18 V | "Transparente": mantém os graves e o ataque, ganho quase sem compressão |
| Treble booster tipo Rangemaster | anos 60 | Um transístor de germânio, condensador de entrada pequeno | Corta graves e empurra os agudos contra o amp; clássico com amps britânicos |
| Boost limpo de amp-op (tipo Micro Amp) | anos 70 | Ganho linear com amp-op, quase sem cor | Sobe o nível sem mudar o timbre |
| Pré-amp de eco de fita (EP-3) | anos 70 | Andar de JFET com pequena compressão e realce de agudos | "Brilho" e firmeza que muitos guitarristas deixam sempre ligado |

O que distingue os bons dos maus em digital não é só o circuito: é a **dinâmica** (resposta ao toque e ao botão de volume), a **interação entre filtros e clipping** (o clipping dentro do laço do amp-op, não uma curva fixa seguida de EQ) e a **ausência de aliasing** nos agudos.

## Métodos de modelação

| Método | Como funciona | Pontos fortes | Pontos fracos | Uso no Tone Draw |
| --- | --- | --- | --- | --- |
| Curva estática + EQ | tanh ou similar entre dois filtros | Muito barato | Soa "plástico"; não reage ao toque como o circuito | Só para o boost limpo |
| Análise nodal (filtros lineares) | Equações do circuito no domínio de Laplace, discretizadas pela transformada bilinear | Filtros exatos, controlos que se comportam como os potenciómetros reais | Só a parte linear | Andares de tom e de entrada/saída |
| Filtros de onda digitais (WDF) | Cada componente é um bloco; a árvore liga-os; díodos resolvidos com a função W de Lambert (Werner et al., 2015) | Exato, eficiente, componentes trocáveis em tempo real | Uma não-linearidade por árvore sem truques | **Andar de clipping** |
| State-space / Newton | Resolve o circuito todo numericamente | Muito exato, várias não-linearidades | Caro e mais frágil | Só se for preciso |
| Redes neuronais (LSTM/GRU, como o NAM) | Aprende o pedal a partir de gravações | Captura um pedal real sem esquemas | Controlos limitados ao que foi treinado; aliasing difícil de controlar | Para capturas de pedais (já previsto) |

O aliasing é o que mais denuncia um drive digital. Duas ferramentas resolvem-no:

- **ADAA** (antialiasing por antiderivada): troca f(x) por [F(xₙ) − F(xₙ₋₁)] / (xₙ − xₙ₋₁), com F a antiderivada de f. Publicado por Parker, Zavalishin e Le Bivic (Native Instruments) em 2016; há versões para díodos em WDF (Albertini, Bernardini e Sarti, 2020).
- **Sobreamostragem 2× a 4×** com filtros de fase mínima, para não acrescentar latência.

Juntas, ADAA de 1.ª ordem + 2× chegam para drives de ganho médio a um custo de CPU pequeno.

## Patentes, marcas e trade dress

Nos drives, o perigo não está nas patentes. Os circuitos clássicos são antigos e estão publicados em todo o lado, e o Klon nunca foi patenteado: Finnegan preferiu protegê-lo como segredo, cobrindo a placa com resina, até o esquema ser publicado em 2009.

O que está ativo e protegido são **marcas** e **trade dress** (o aspeto do produto):

| Caso | O que aconteceu | Lição |
| --- | --- | --- |
| [Klon contra Behringer](https://www.musicradar.com/guitars/klon-centaur-bill-finnegan-behringer-lawsuit-dismissed) | Processo por contrafação de marca e trade dress (nome Centaur, logótipo, caixa dourada, botões); a Behringer mudou o nome para Zentara e o processo foi arquivado | Copiar o circuito é tolerado; copiar nome e aspeto não |
| [Boss contra Behringer (2005/2006)](https://guitar.com/news/gear-news/behringer-takes-boss-to-court-over-alleged-patent-infringement/) | Trade dress dos pedais compactos; acordo confidencial | O aspeto de uma gama inteira pode estar protegido |
| [Behringer contra Boss (afinador polifónico)](https://guitar.com/?p=194896) | Patente considerada inelegível pelo juiz | Patentes de ideias genéricas aplicadas a hardware comum são frágeis nos EUA |

Regras práticas para o Tone Draw:

- **Nomes próprios** nos efeitos; nada de "Tube Screamer", "TS", "Klon", "Centaur", "Rangemaster" ou "Micro Amp" no produto nem na publicidade.
- **Aspeto próprio** na interface: nada de caixa verde com o padrão do TS, nem dourada com o centauro.
- Na documentação pode dizer-se "inspirado em pedais clássicos de bossa nos médios", sem nomear marcas como argumento de venda.
- Para antialiasing por antiderivada não encontrei patente; está publicado desde 2016 e aparece em muito código aberto. Confirmar na pesquisa profissional.

## Código aberto e licenças

| Fonte | O que é | Licença | Uso num produto vendido |
| --- | --- | --- | --- |
| [chowdsp_wdf](https://arxiv.org/abs/2210.12554v1) (Jatin Chowdhury) | Biblioteca C++ de WDF com díodos, amp-ops e SIMD | BSD-3 (a confirmar no repositório) | Pode usar-se, com o aviso de licença |
| [KlonCentaur / ChowCentaur](https://github.com/jatinchowdhury18/KlonCentaur) | Modelo completo do Klon por análise nodal, WDF e RNN, com dados de treino e modelo SPICE | BSD-3 | Pode usar-se; ótima referência de como dividir um pedal em andares |
| [RTNeural](https://github.com/jatinchowdhury18/RTNeural) | Inferência de redes neuronais em tempo real | BSD-3 | Pode usar-se para capturas de pedais |
| [Artigo ChowCentaur (arXiv 2009.02833)](https://arxiv.org/pdf/2009.02833) | Compara nodal, WDF e RNN no mesmo pedal | Artigo aberto | Leitura obrigatória antes de começar |
| [Notas de ADAA de Jatin Chowdhury](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html) | Exemplos práticos de ADAA de 1.ª e 2.ª ordem | Página pública | Para estudar |
| [Tese de David Yeh (CCRMA)](https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf) | Análise de circuitos de distorção de guitarra, díodos e amp-ops | Tese pública | Referência de fundo |

Cuidado: outros plugins da ChowDSP (por exemplo o BYOD) usam licenças diferentes; verificar a licença de cada repositório antes de copiar código.

## Arquitetura recomendada

Os dois efeitos partilham um núcleo: andares lineares por análise nodal, andar de clipping em WDF com ADAA, tudo a 2× de sobreamostragem. Isto dá dinâmica de circuito real com pouco CPU.

### Overdrive

1. **Entrada.** Passa-alto antes do clipping, com um controlo "Aperto": ~720 Hz no carácter de médios, ~30 Hz no transparente. Opcional: carga de um cabo de guitarra (capacidade) e impedância de entrada de 1 MΩ, para o botão de volume da guitarra limpar o som como num pedal real.
2. **Andar de ganho com clipping no laço.** Amp-op não inversor com díodos na realimentação, modelado em WDF com amp-op ideal. É o clipping dentro do laço que dá a resposta suave ao toque.
3. **Três caracteres**, todos com nome próprio:
   - **Médios**: díodos de silício simétricos no laço, passa-alto alto, bossa nos médios.
   - **Transparente**: soma de um caminho limpo com outro cortado a díodos de germânio para a massa; o botão de ganho reduz o limpo à medida que sobe o cortado.
   - **Assimétrico**: um díodo num sentido e dois no outro; acrescenta harmónicos pares.
4. **Díodos escolhíveis** (silício, germânio, LED) pelos parâmetros do modelo de Shockley, resolvidos com a função W de Lambert.
5. **Tom.** Andar de tom por análise nodal (corte de agudos + inclinação), com o potenciómetro a atuar na equação, não um EQ genérico.
6. **Tensão.** Botão 9 V / 18 V que muda os limites do amp-op: mais folga e menos compressão a 18 V.
7. **Saída.** Nível e passagem para a taxa base com filtro de fase mínima.

### Boost

| Voz | Modelo | Resultado |
| --- | --- | --- |
| Limpo | Ganho linear até +20 dB; saturação suave só perto dos limites de alimentação | Sobe o nível sem mudar o timbre |
| Agudos | Um transístor com condensador de entrada pequeno e escolhível (graves cortados), clipping assimétrico suave | Empurra os agudos contra o amp; bom com capturas britânicas |
| Brilho | Andar tipo JFET: realce suave acima de ~2 kHz, um pouco de 2.º harmónico e compressão leve | O "sempre ligado" que dá firmeza |

### Ligação ao NAM

O boost e o drive devem trabalhar em **níveis absolutos** (dBu), não em dBFS. Quando a captura traz nos metadados o nível de entrada com que foi gravada, o Tone Draw alinha a saída do pedal a esse nível. Assim "+6 dB de boost" empurra todas as capturas da mesma forma, como num amp real.

### Esqueleto do andar de clipping (C++)

```cpp
// a 2x da taxa base; v = tensao no no do diodo
float x = inputHp.process(in) * driveGain;
float a = wdf.reflectedWave(x);              // arvore WDF do laco de realimentacao
float b = diodePairADAA(a, aPrev, Is, nVt);  // Lambert W + ADAA de 1.a ordem
aPrev = a;
wdf.incident(b);
float y = wdf.outputVoltage();
if (character == Transparent) y = cleanMix * x + clipMix * y;
y = tone.process(y);                         // filtro nodal com o potenciometro
out = downsampler.process(y) * level;
```

## Parâmetros, interface e testes

Modo simples: Ganho, Tom, Nível e o seletor de carácter. O modo avançado abre o resto.

| Parâmetro | Gama | Por omissão |
| --- | --- | --- |
| Ganho (overdrive) | 0 a 40 dB | 12 dB |
| Carácter | Médios / Transparente / Assimétrico | Médios |
| Aperto (passa-alto) | 30 Hz a 1 kHz | Depende do carácter |
| Díodos | Silício / Germânio / LED | Depende do carácter |
| Tensão | 9 V / 18 V | 9 V |
| Tom | Escuro a brilhante | Meio |
| Nível | −20 a +20 dB | 0 dB |
| Boost: voz | Limpo / Agudos / Brilho | Limpo |
| Boost: ganho | 0 a +20 dB | +6 dB |
| Qualidade | 2× / 4× sobreamostragem | 2× |

| Teste | O que tem de acontecer |
| --- | --- |
| Varrimento de seno 1 kHz a 10 kHz, ganho máximo | Sem tons de aliasing a descer visíveis no espetrograma (alvo: abaixo de −90 dB) |
| Botão de volume da guitarra a 5 | O som limpa como num pedal real |
| Boost de +6 dB antes de uma captura de alto ganho | Mais aperto e sustain, sem aumentar o ruído em proporção |
| Comparar com o circuito em SPICE (LTspice) | Resposta em frequência e curvas de clipping dentro de ~1 dB |
| CPU por instância a 2× e 4× | Medir e escolher o padrão |
| Automatizar o ganho | Sem cliques nem saltos |

## v0.48: o Boost com mais opções (o que foi feito)

Pedido do utilizador: «um boost de alta qualidade com várias opções». Os 5 tipos de antes ficam iguais (os
presets soam como soavam); por cima deles, `fx::BoostMais` (Pedais.h/.cpp) e 4 tipos novos.

| Parte | Como é | Medido (guitarra sintética / senos dos testes) |
| --- | --- | --- |
| Germanium Hi | prateleira −14 dB a 900 Hz, bossa +3 dB a 3,2 kHz (o Foco desloca as duas), curva de germânio (polarização 0,85) sempre com Saturação ≥ 3 | 3 kHz +16 dB acima dos 100 Hz; harmónicos −38 dB com a guitarra fraca |
| Tight | prateleira −12 dB a 280 Hz, presença +2 dB a 1,6 kHz; limpo | 80 Hz 13 dB abaixo do 1 kHz |
| Transparent | quase plano (−1,5 dB nos graves, +1,5 dB largo a 1 kHz) | ±2,5 dB entre 100 Hz e 5 kHz |
| Tape Pre | graves −4,5 dB a 100 Hz, brilho +4 dB largo a 4,5 kHz, curva de FET sempre com Saturação ≥ 2 | 5 kHz +5,7 dB acima dos 100 Hz |
| Saturação (0–10) | depois dos filtros do tipo e antes do Nível: até +18 dB para dentro da curva do tipo (simétrica tanh; FET no Cozy e no Tape Pre; germânio no Germanium Hi), passa-baixo de entrada a 12 kHz, ADAA de 1.ª ordem **a 4x** (polifásico IIR), sem a parte contínua, volume acertado | harmónicos de 220 Hz (0,3): −34 / −26 / −19 / −14 dB a 2,5 / 5 / 7,5 / 10 no Clean; o volume mexe ≤ 0,9 dB; aliasing a fundo −84 a −98 dB (sem os 4x: −23 dB) |
| Alimentação | 9 V / 18 V: a 18 V a curva tem o dobro da folga | Saturação 5: harmónicos −26 dB (9 V), −37 dB (18 V) |
| Graves / Agudos | prateleiras de 2.ª ordem, ±10 dB a 120 Hz e 3,2 kHz, no fim do pedal, com os coeficientes a deslizar | ±8,6 dB a 60 Hz, ±9,3 dB a 8 kHz, 800 Hz +0,4 dB |
| Mistura | o pedal com o som de antes dele (em paralelo) | a 0 % igual a desligado |

- Os volumes dos tipos novos ficam a ±0,4 dB do Standout Mid com o mesmo Nível.
- Neutro (Saturação 0 num tipo sem mínima, Graves/Agudos 5, Mistura 100 %) é igual ao Boost de antes, amostra a amostra.
- Com a Saturação a entrar, o andar atrasa o som 6 amostras (os 4x; 0,125 ms a 48 kHz): a passagem de 30 ms entre o som direto e o
  atrasado só se ouve nessa passagem, e o som de antes (para a Mistura) vai atrasado o mesmo. Esse atraso (~0,1 ms) não
  é dito ao anfitrião (mudaria a latência a cada toque no pedal).
- Com o Nível acima de 12 dB entra ainda a saturação do topo de antes. v0.48: sem sobreamostragem, −30 a −38 dB de
  aliasing a 24 dB. v0.50 (1.ª ordem): −38 dB a 4,5 kHz. **A partir da v0.95**: ADAA de 2.ª ordem sem sobreamostragem
  (`adaa::SecondOrder`, 2.ª primitiva do resíduo com o dilogaritmo), com uma amostra de atraso fixa no Boost (a parte
  direita atrasa igual): a 24 dB, −61 / −79 / −50 dB a 1,2 / 3 / 4,5 kHz; até aos 12 dB, nenhum. (Escolhi esta via em vez
  de 4x: o 4x traz o atraso do filtro e mudava a latência a cada toque no pedal.)

## Fontes

- [Wikipedia — Ibanez Tube Screamer](https://en.wikipedia.org/wiki/Ibanez_Tube_Screamer)
- [Wikipedia — Klon Centaur](https://en.wikipedia.org/wiki/Klon_Centaur)
- [IPWatchdog — Klone ou contrafação? (2025)](https://ipwatchdog.com/2025/11/06/no-infringement-intended-my-guitar-pedal-klone-counterfeit-insights-intricacies-trademark-law/)
- [MusicRadar — processo Klon contra Behringer arquivado](https://www.musicradar.com/guitars/klon-centaur-bill-finnegan-behringer-lawsuit-dismissed)
- [Guitar.com — Behringer contra Boss (patente do afinador)](https://guitar.com/?p=194896)
- [Guitar.com — histórico Boss/Behringer](https://guitar.com/news/gear-news/behringer-takes-boss-to-court-over-alleged-patent-infringement/)
- [Chowdhury — comparação de técnicas no Klon (arXiv 2009.02833)](https://arxiv.org/pdf/2009.02833)
- [chowdsp_wdf (arXiv 2210.12554)](https://arxiv.org/abs/2210.12554v1)
- [KlonCentaur / ChowCentaur (BSD-3)](https://github.com/jatinchowdhury18/KlonCentaur)
- [RTNeural (BSD-3)](https://github.com/jatinchowdhury18/RTNeural)
- [Werner et al. — modelo de díodos para WDF (AES 2015)](https://www.aes.org/e-lib/browse.cfm?elib=17918)
- [Albertini, Bernardini, Sarti — ADAA em WDF (DAFx-20)](https://re.public.polimi.it/retrieve/e0c31c10-6d11-4599-e053-1705fe0aef77/DAFx2020_paper_35.pdf)
- [Bilbao, Esqueda, Parker, Välimäki — ADAA de ordem superior](https://core.ac.uk/download/322479137.pdf)
- [Chowdhury — notas práticas de ADAA](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html)
- [David Yeh — tese sobre distorção de guitarra (CCRMA)](https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf)
- [Esqueda e Murai — LRU para distorção sem aliasing (DAFx25)](https://dafx25.dii.univpm.it/wp-content/uploads/2025/09/DAFx25_paper_61.pdf)
