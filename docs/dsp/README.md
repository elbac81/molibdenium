# Tone Draw — Pesquisa de DSP (29 nov 2026)

Pasta para pôr no repositório `elbac81/molibdenium` em `docs/dsp/`.

## Contexto da conversa

- O Tone Draw é o modelador de guitarra do Filipe (NAM / capturas Tone3000, amp, pedais, IRs), em plugin e standalone, para vender.
- Problema de partida: ruído de fundo com a guitarra parada (Les Paul com humbuckers, desktop). Diagnóstico: não é massa nem interferência do PC; é o chiado natural dos pickups e da entrada, amplificado pelas capturas de alto ganho. O gate atual do Tone Draw **corta o sustain**.
- Pedido: os melhores efeitos possíveis, **sem violar patentes nem licenças**, para poder vender. Gate, octaver, overdrive, boost, reverb (com shimmer e hold) e delay.
- Preferências do Filipe: fazer perguntas antes de construir quando os requisitos não estão claros; não desistir cedo.

## Ficheiros

| Ficheiro | Conteúdo |
| --- | --- |
| `01-noise-gate.md` | Gate por expansor descendente com deteção no DI, release pela inclinação do envelope; mapa de patentes Waller/ISP/Rocktron; redução de ruído sem gate (notch de hum, filtro de chiado, subtração espectral) |
| `02-octaver.md` | Octaver polifónico por escala de fase em sub-bandas (ERB-PS2, ~4 ms) + modo vintage tipo OC-2; patente a evitar (US 12,689,866 / EP 4 567 785) |
| `03-overdrive-boost.md` | Overdrive em WDF + análise nodal + ADAA, três caracteres; boost com três vozes; cuidado com marcas e trade dress |
| `04-reverb-delay.md` | Reverb plate (Dattorro) + FDN (Jot) com shimmer no laço e hold; delay digital, fita e BBD; código GPL a não copiar |
| `05-amp-nativo.md` | O amp nativo (v0.41): triodos de Koren contra a reta de carga em tabela com ADAA, bias shift, tone stack de Yeh e Smith, andar de potência com sag e realimentação; três canais |
| `06-comparar-e-escutar.md` | Ferramentas do `BactoneTeste` para afinar o amp nativo: `--compara-nam` (resposta, harmónicos, compressão e ataque contra um modelo NAM, com procura dos botões) e `--escuta` (frases fixas por canal, ao mesmo volume) |
| `07-coluna-nativa.md` | A coluna nativa (v0.43): seis colunas, três altifalantes e até três micros (dinâmico, condensador, de fita) com posição, distância, ângulo, nível e fase, só com biquads e linhas de atraso; volume como o das IR; medidas e CPU |
| `pesquisa-amps.md` | Pesquisa de 8 dez 2026 sobre amps modelados: fontes (código aberto lido, artigos, construtores, patentes), o amp nativo contra o que as fontes modelam, o plano em 8 passos e «quando serve o quê». **Ler antes de mexer no amp nativo** |
| `08-regua-amp.md` | A régua do amp nativo (passo 0 do plano): volts e dBu, a referência de circuito de um andar, ESR com pré-ênfase, rajadas e fator de crista (`BactoneTeste --amp-regua`) |

Os documentos originais (editáveis) estão no claude.ai:

- Gate: https://claude.ai/artifact/B4ZtFf7T75VTu8uevPYeD4
- Octaver: https://claude.ai/artifact/W1GbvSnUwhHhuX1hmrMRPr
- Overdrive e boost: https://claude.ai/artifact/CT9wMmdcjhqVX5N2Uj6T4J
- Reverb e delay: https://claude.ai/artifact/7bH6NjByJvCcd1QTCERNhy

## Atenção: o Tone Draw é AGPLv3

A pesquisa foi escrita a pensar num produto de código fechado. Mas o projeto está em **AGPLv3** (ver `CLAUDE.md` e `LICENSE`), e isso muda a regra 1 abaixo:

- Com o projeto em AGPLv3, código **GPLv3** e **LGPLv3** pode entrar (a AGPLv3 combina-se com a GPLv3 pela secção 13). Código **GPLv2-only** não. Confirmar a versão exata da licença de cada ficheiro (CAPS, ChowTape, LSP).
- Vender continua permitido em AGPLv3, mas quem compra tem direito ao código-fonte. Se um dia o Tone Draw passar a código fechado, todo o código GPL que entrar terá de sair; por isso, enquanto essa decisão não estiver tomada, continua a ser preferível implementar a partir dos artigos.
- As patentes não mudam com a licença: as regras 3 a 6 valem na mesma.

## Regras de licenças e patentes (resumo para a sessão de código)

1. Não copiar código GPL/LGPL/AGPL (CAPS, ChowTape, LSP) enquanto não estiver decidido se o Tone Draw fica para sempre em AGPLv3 (ver a secção anterior). Implementar a partir dos artigos.
2. Código **MIT/BSD** pode entrar (NAM/AudioDSPTools, Airwindows, terrarium-poly-octave, Signalsmith Stretch, chowdsp_wdf, RTNeural) — guardar as licenças num ficheiro de créditos.
3. Gate: **um só ponto de ganho** controlado pelo DI, em mono; nada de par de envelopes rápido/lento com janela em dB nem release exponencial por conversão logarítmica.
4. Octaver: multiplicar a fase de cada banda diretamente; **não** estimar frequência instantânea para conduzir osciladores.
5. Nomes e aspeto próprios em todos os efeitos (nada de Tube Screamer, Klon, Decimator, Hush, BigSky, etc.).
6. Antes de vender: parecer de um agente oficial da propriedade industrial (patentes dos EUA e pedido europeu EP 4 567 785).

## Ordem sugerida para começar no código

1. Ver como estão feitos hoje o gate e o octaver do Tone Draw (onde deteta, histerese, release; método do octaver).
2. Gate novo (secção "Arquitetura recomendada" do `01`), com o plano de testes.
3. Octaver Poly a partir do terrarium-poly-octave (MIT), adaptado à taxa do plugin.
4. Overdrive/boost, depois reverb e delay.
