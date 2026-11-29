> Nota (29/11/2026): esta pesquisa foi escrita a pensar em vender. O utilizador decidiu que o Tonedraw é grátis (ver ESTADO.md): as regras de nomes, aspeto, licenças e patentes valem; a parte dos pareceres antes de vender fica de lado.

# Tone Draw — Pesquisa de efeitos (completa)

29 nov 2026 · Índice: README · 1. Noise gate · 2. Octaver · 3. Overdrive e boost · 4. Reverb e delay

---

## Tone Draw — Pesquisa de DSP (29 nov 2026)

Pasta para pôr no repositório `elbac81/molibdenium` em `docs/dsp/`.

### Contexto da conversa

- O Tone Draw é o modelador de guitarra do Filipe (NAM / capturas Tone3000, amp, pedais, IRs), em plugin e standalone, para vender.
- Problema de partida: ruído de fundo com a guitarra parada (Les Paul com humbuckers, desktop). Diagnóstico: não é massa nem interferência do PC; é o chiado natural dos pickups e da entrada, amplificado pelas capturas de alto ganho. O gate atual do Tone Draw **corta o sustain**.
- Pedido: os melhores efeitos possíveis, **sem violar patentes nem licenças**, para poder vender. Gate, octaver, overdrive, boost, reverb (com shimmer e hold) e delay.
- Preferências do Filipe: fazer perguntas antes de construir quando os requisitos não estão claros; não desistir cedo.

### Ficheiros

| Ficheiro | Conteúdo |
| --- | --- |
| `01-noise-gate.md` | Gate por expansor descendente com deteção no DI, release pela inclinação do envelope; mapa de patentes Waller/ISP/Rocktron; redução de ruído sem gate (notch de hum, filtro de chiado, subtração espectral) |
| `02-octaver.md` | Octaver polifónico por escala de fase em sub-bandas (ERB-PS2, ~4 ms) + modo vintage tipo OC-2; patente a evitar (US 12,689,866 / EP 4 567 785) |
| `03-overdrive-boost.md` | Overdrive em WDF + análise nodal + ADAA, três caracteres; boost com três vozes; cuidado com marcas e trade dress |
| `04-reverb-delay.md` | Reverb plate (Dattorro) + FDN (Jot) com shimmer no laço e hold; delay digital, fita e BBD; código GPL a não copiar |

Os documentos originais (editáveis) estão no claude.ai:

- Gate: https://claude.ai/artifact/B4ZtFf7T75VTu8uevPYeD4
- Octaver: https://claude.ai/artifact/W1GbvSnUwhHhuX1hmrMRPr
- Overdrive e boost: https://claude.ai/artifact/CT9wMmdcjhqVX5N2Uj6T4J
- Reverb e delay: https://claude.ai/artifact/7bH6NjByJvCcd1QTCERNhy

### Atenção: o Tone Draw é AGPLv3

A pesquisa foi escrita a pensar num produto de código fechado. Mas o projeto está em **AGPLv3** (ver `CLAUDE.md` e `LICENSE`), e isso muda a regra 1 abaixo:

- Com o projeto em AGPLv3, código **GPLv3** e **LGPLv3** pode entrar (a AGPLv3 combina-se com a GPLv3 pela secção 13). Código **GPLv2-only** não. Confirmar a versão exata da licença de cada ficheiro (CAPS, ChowTape, LSP).
- Vender continua permitido em AGPLv3, mas quem compra tem direito ao código-fonte. Se um dia o Tone Draw passar a código fechado, todo o código GPL que entrar terá de sair; por isso, enquanto essa decisão não estiver tomada, continua a ser preferível implementar a partir dos artigos.
- As patentes não mudam com a licença: as regras 3 a 6 valem na mesma.

### Regras de licenças e patentes (resumo para a sessão de código)

1. Não copiar código GPL/LGPL/AGPL (CAPS, ChowTape, LSP) enquanto não estiver decidido se o Tone Draw fica para sempre em AGPLv3 (ver a secção anterior). Implementar a partir dos artigos.
2. Código **MIT/BSD** pode entrar (NAM/AudioDSPTools, Airwindows, terrarium-poly-octave, Signalsmith Stretch, chowdsp_wdf, RTNeural) — guardar as licenças num ficheiro de créditos.
3. Gate: **um só ponto de ganho** controlado pelo DI, em mono; nada de par de envelopes rápido/lento com janela em dB nem release exponencial por conversão logarítmica.
4. Octaver: multiplicar a fase de cada banda diretamente; **não** estimar frequência instantânea para conduzir osciladores.
5. Nomes e aspeto próprios em todos os efeitos (nada de Tube Screamer, Klon, Decimator, Hush, BigSky, etc.).
6. Antes de vender: parecer de um agente oficial da propriedade industrial (patentes dos EUA e pedido europeu EP 4 567 785).

### Ordem sugerida para começar no código

1. Ver como estão feitos hoje o gate e o octaver do Tone Draw (onde deteta, histerese, release; método do octaver).
2. Gate novo (secção "Arquitetura recomendada" do `01`), com o plano de testes.
3. Octaver Poly a partir do terrarium-poly-octave (MIT), adaptado à taxa do plugin.
4. Overdrive/boost, depois reverb e delay.

---

## Tone Draw — Noise gate: investigação e desenho

29 nov 2026 · Filipe

### Resumo

O melhor gate possível para o Tone Draw é um **expansor descendente** que ouve a guitarra limpa (DI) e atua num único ponto, depois do amp e do IR e antes dos delays e reverbs. A libertação (release) adapta-se à velocidade a que a nota decai, medida diretamente no DI.

- O núcleo clássico do Decimator (patentes de 2000–2001 de James K. Waller) **já expirou** em 2022–2023 nos EUA, segundo o Google Patents.
- Continuam **ativas** três patentes da mesma família: a "janela de integração" do Decimator X (até 2039), o release exponencial (até 2032, possivelmente caducada por falta de taxa) e a deteção direta do instrumento a controlar **dois** caminhos de áudio (até 2030).
- Todas as patentes encontradas são **só dos EUA**; não há equivalente europeu ativo visível. Mas vender a clientes nos EUA conta.
- O desenho proposto evita as reivindicações ativas: um só ponto de ganho, sem par de detetores rápido/lento com janela em dB, e release guiado pela inclinação medida do envelope.

Não sou advogado. Antes de vender, um agente de propriedade industrial deve rever a secção de patentes com este documento na mão.

### Porque é que um gate clássico corta o sustain

Um gate simples fecha quando o nível cai abaixo de um limiar fixo e corta com um release fixo. Com guitarra isso falha de quatro formas:

1. **Deteção depois do amp.** Um amp de alto ganho comprime a guitarra para uns 5 a 10 dB de gama dinâmica, por isso o gate quase não distingue a nota do ruído (Waller descreve isto na patente US 7,957,546).
2. **Um só limiar.** A nota a morrer oscila à volta do limiar e o gate abre e fecha ("chattering"), ou fecha cedo demais.
3. **Release fixo.** Curto corta as notas longas; longo deixa ouvir o chiado depois de um palm mute.
4. **Ondulação do envelope.** Acordes dissonantes batem entre si, o envelope sobe e desce, e o ganho "tremula" no fim da nota.

O gate atual do Tone Draw deve sofrer de pelo menos duas destas. Falta confirmar como está feito: onde deteta, se tem histerese e que release usa.

### Patentes: o que está livre e o que evitar

Quase toda a tecnologia de gates para guitarra vem de um só inventor, James K. Waller Jr. (Rocktron Hush, ISP Decimator). Os estados abaixo são os do Google Patents, que avisa não serem uma conclusão jurídica.

| Patente | O que cobre | Estado | Fim previsto | Para o Tone Draw |
| --- | --- | --- | --- | --- |
| [US 11,641,183](https://patents.google.com/patent/US11641183B2/en) (Decimator X) | Detetor rápido + filtro lento; o rápido só acelera o release do lento depois de cair mais do que uma janela em dB (tipicamente 6 dB) que acompanha o lento | Ativa | 2039-10-23 | **Evitar** qualquer par rápido/lento com janela em dB |
| [US 8,842,852](https://patents.google.com/patent/US8842852B1/en) (release exponencial) | Diferença rápido/lento convertida por logaritmo numa corrente de release exponencial, com zona morta | Ativa, mas a USPTO enviou aviso de taxa em falta em 2026-05 | 2032-10-10 | **Evitar** e confirmar se caducou |
| [US 7,957,546](https://patents.google.com/patent/US7957546B2/en) (deteção direta do instrumento) | Detetar o sinal do instrumento e variar **dois** caminhos de áudio (ex.: antes do amp e no loop) | Ativa | 2030-04-02 | Usar **um só** ponto de ganho controlado pelo DI |
| [US 9,040,806](https://patents.google.com/patent/US9040806B1/en) (pedais ligados) | Dois pedais ligados, o segundo controlado pelo detetor do primeiro | Expirada | 2026-07-08 | Livre |
| [US 6,944,305](https://patents.google.com/patent/US6944305B2/en) e [US 7,532,730](https://patents.google.com/patent/US7532730B2/en) ("Time Vector Processing") | Detetor fixado (clamp) no limiar + filtro lento cujo release acelera em proporção à diferença rápido/lento | Expiradas | 2023-05-26 e 2022-04-04 | **Livre**: é a base do Decimator original |
| US 4,881,047, 4,696,044, 5,263,091 (Hush) | Release variável, filtro passa-baixo dinâmico, limiar automático | Expiradas (anos 80–90) | — | Livre |

Três regras práticas saem desta tabela:

- **Um ponto de ganho** controlado pelo DI até abril de 2030. Um segundo gate só se detetar o seu próprio sinal (pós-amp), não o DI.
- **Nada de janela em dB** entre envelopes rápido e lento, nem conversão logarítmica da diferença em release exponencial.
- **Gate em mono**, antes da divisão estéreo: L e R seriam "dois caminhos de áudio".

As famílias destas patentes aparecem só nos EUA. O pedido internacional (PCT) da US 7,957,546 aparece como "ceased". A ISP diz ter outras patentes estrangeiras pendentes para o Decimator X, por isso convém pesquisar no Espacenet antes do lançamento.

As marcas **Decimator**, **Hush** e **Zuul** não se podem usar no nome nem na publicidade.

### Código aberto e licenças

O gate deve ser código próprio, mas há boas referências que se podem estudar ou reaproveitar num produto pago.

| Fonte | Licença | Uso num produto vendido |
| --- | --- | --- |
| [NeuralAmpModelerPlugin](https://github.com/sdatkinson/NeuralAmpModelerPlugin) e [AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) (Steven Atkinson) | MIT | Pode copiar-se, mantendo o aviso de copyright e licença |
| [Airwindows](https://www.github.com/baconpaul/airwin2rack) (Chris Johnson) | MIT | Pode copiar-se, com o aviso |
| [JUCE 8](https://github.com/juce-framework/JUCE/commit/94d98a2b102035346433c87410d341f0e2ebf5e3) (inclui `juce::dsp::NoiseGate`) | AGPLv3 ou licença comercial | Grátis até ~20 mil USD/ano de receita no escalão Starter; depois Indie ou Pro |
| LSP Plugins (gate com histerese) | LGPL | Só para estudar; não copiar código para um binário fechado (licença a confirmar no repositório) |
| Crates Rust `audio-gate` | Por confirmar | Bom exemplo de histerese (limiar de abrir e de fechar); ler a licença antes de copiar |

Regra: nunca colar código GPL ou LGPL no Tone Draw. Código MIT pode entrar, desde que a licença fique num ficheiro de créditos no instalador.

### Arquitetura recomendada

O gate ouve o DI e atua num só ponto: à saída do amp NAM, antes da linha de pedais pós-amp (delay, modulação, reverb) e do IR. Assim as caudas dos delays e reverbs nunca são cortadas e o caminho de ganho é mono.

#### Bloco a bloco

1. **Filtro da chave (só na deteção).** Passa-alto de 2.ª ordem a 80 Hz (tira 50 Hz e manuseamento) e passa-baixo a 5 kHz (tira o chiado, que não serve para decidir nada). O áudio não passa por aqui.
2. **Envelope sem ondulação.** Retificação de pico e máximo numa janela deslizante de 25 ms, convertido para dB. A janela cobre um período da nota mais grave (Si de 7 cordas ≈ 62 Hz, 16 ms), por isso não há ondulação por ciclo. Implementa-se em O(1) com uma fila monotónica.
3. **Piso de ruído aprendido.** Botão "Aprender": 2 s com a guitarra parada, mede a mediana do envelope. Limiar de abertura por omissão = piso + 6 dB. Opcional: seguidor lento do piso (sobe 1 dB/s, desce depressa) para o modo automático.
4. **Máquina de estados com histerese.** ABERTO quando o envelope passa o limiar de abertura. Só começa a fechar abaixo do limiar de fecho (abertura − 6 a 10 dB) e depois do tempo de retenção (hold).
5. **Expansor descendente.** Abaixo do limiar de fecho, ganho = −(limiar − envelope) × (razão − 1), limitado ao piso de atenuação (range). Com razão 1:4 a nota que morre devagar vai baixando devagar: é a própria guitarra que dita o release.
6. **Release pela inclinação.** Mede-se a inclinação do envelope (dB/s) por regressão linear nos últimos 40 ms. O ganho só pode descer à velocidade máx(mínimo do utilizador, 1,5 × inclinação medida). Paragem seca (palm mute) → inclinação enorme → fecha em ~20 ms. Nota longa → 10 a 30 dB/s → desce sem se ouvir. A ondulação tem inclinação média quase nula, por isso não passa para o ganho.
7. **Subida controlada.** Em fecho, o ganho só volta a subir depressa se o envelope voltar a passar o limiar de abertura (nota nova). Caso contrário sobe no máximo 20 dB/s. Isto mata a "tremura" dos acordes dissonantes sem par de envelopes rápido/lento.
8. **Ponto de ganho.** Multiplicação suave (rampa por amostra, sem degraus) à saída do amp. Latência zero por omissão; lookahead opcional de 0 a 3 ms, comunicado ao anfitrião.
9. **Filtro de chiado opcional (tipo Hush, patente expirada).** Passa-baixo SVF depois do ganho cuja frequência acompanha o envelope do DI: 20 kHz com a nota forte, desce até 3–6 kHz nos últimos 20 dB antes do fecho.

#### Esqueleto em C++

```cpp
// por amostra; x = DI, y = saída do amp
float k   = keyFilter.process(x);                 // HP 80 Hz + LP 5 kHz
float env = toDb(slidingMax.push(std::fabs(k)));  // janela 25 ms
float slope = slopeEst.push(env);                 // dB/s, regressão 40 ms

if (env > tOpen) { state = Open; holdLeft = holdSamples; }
else if (state == Open && env < tClose && --holdLeft <= 0) state = Closing;

float target = 0.f;                               // dB
if (state == Closing)
    target = std::max(rangeDb, -(tClose - env) * (ratio - 1.f));

float maxFall = std::max(minFallDbPerS, 1.5f * std::fabs(slope)) / fs;
float maxRise = (state == Open ? 1e9f : 20.f / fs);
gainDb += std::clamp(target - gainDb, -maxFall, maxRise);

float out = y * dbToLin(gainDb);
if (hissOn) out = hissLp.process(out, cutoffFromEnv(env));
```

#### Redução de ruído sem gate, sempre ligada

Alternativa que tira o ruído sem estar a fechar o som. Três ferramentas, todas sem patentes ativas conhecidas:

- **Zumbido (hum):** filtros notch estreitos (Q ≈ 30) a 50 Hz e harmónicos ímpares até ~650 Hz, com escolha 50/60 Hz. Ficam sempre ligados e quase não se ouvem. Evitar copiar o "Hum Extractor" da ISP, anunciado como patente pendente.
- **Chiado (hiss):** o filtro dinâmico do ponto 9 sozinho, sem expansor. Não fecha o som, só tira agudos quando a nota já está fraca.
- **Subtração espectral aprendida:** aprende o espectro do ruído em silêncio e subtrai-o por FFT. Muito bom para gravar, mas acrescenta 10 a 20 ms de latência e pode deixar "ruído musical" metálico. Melhor como opção de estúdio do que para tocar ao vivo.

### Parâmetros e interface

No modo simples há um botão "Redução de ruído", um botão "Aprender" e um LED. O botão único mexe ao mesmo tempo no limiar (acima do piso aprendido), na razão e no range.

| Parâmetro (modo avançado) | Gama | Por omissão |
| --- | --- | --- |
| Limiar de abertura | −90 a −20 dBFS, ou relativo ao piso | piso + 6 dB |
| Histerese | 3 a 15 dB | 8 dB |
| Range (atenuação máxima) | −10 dB a −∞ | −40 dB |
| Razão | 1:2 (expansor suave) a 1:∞ (gate) | 1:4 |
| Hold | 0 a 300 ms | 40 ms |
| Release mínimo | 20 a 400 dB/s | 60 dB/s |
| Modo de release | Natural (inclinação) / Fixo | Natural |
| Filtro de chiado | Desligado, 2 a 8 kHz | Desligado |
| Filtro da chave | HP 40–200 Hz, LP 2–10 kHz | 80 Hz / 5 kHz |
| Lookahead | 0 a 3 ms | 0 ms |
| Notch de hum | Desligado / 50 Hz / 60 Hz | Desligado |

O medidor mostra o nível do DI com as duas linhas de limiar e a redução de ganho, para se ver logo porque é que o gate abre ou fecha.

### Plano de testes

Gravar uma vez estes DIs com a Les Paul e passá-los sempre pelo gate antigo e pelo novo, com a mesma captura de alto ganho.

| Sinal de teste | O que tem de acontecer |
| --- | --- |
| Nota longa no Mi grave a morrer sozinha | Sem corte audível até a nota chegar ao ruído; sem tremura |
| Acorde dissonante (ex.: cluster) a morrer | Release liso, sem "grumble" nem bombeio |
| Palm mutes a 16 avos, 180 bpm | Silêncio entre golpes; fecho em ≤ 30 ms depois do abafar |
| Paragem seca depois de um acorde | Sem chiado audível depois da paragem |
| Passagem limpa com o volume da guitarra a 3 | Não corta notas suaves (o range e o expansor protegem) |
| Swell com o botão de volume | Entra suave, sem cliques |
| 20 s em silêncio | Ruído no fundo do range; LED parado, sem abrir sozinho |
| Afinação em drop A ou 7 cordas | Mesmo comportamento que em afinação normal |

Medir também o CPU por instância e confirmar que não há cliques ao automatizar os parâmetros.

### Riscos e próximos passos

O maior risco é o release pela inclinação (ponto 6) ser lido como equivalente às patentes ativas de Waller. É uma estrutura diferente (um só envelope, sem janela em dB, sem conversão logarítmica), mas é exatamente o tipo de juízo que deve ser feito por um profissional.

- [ ] Confirmar no USPTO Patent Center se a US 8,842,852 caducou por falta da taxa dos 12 anos (o prazo com sobretaxa terminava por volta de 2026-09-23)
- [ ] Pesquisar no Espacenet equivalentes europeus das patentes do Decimator X
- [ ] Pedir parecer a um agente oficial da propriedade industrial antes de vender nos EUA
- [ ] Ver como está feito o gate atual do Tone Draw (onde deteta, histerese, release)
- [ ] Gravar os DIs de teste da secção anterior
- [ ] Implementar os blocos 1 a 8, depois o filtro de chiado e os notches de hum
- [ ] Pôr o ficheiro de créditos MIT no instalador se algum código do NAM ou do Airwindows entrar

### Fontes

- [US 11,641,183 — integration release window](https://patents.google.com/patent/US11641183B2/en)
- [US 8,842,852 — exponential release response](https://patents.google.com/patent/US8842852B1/en)
- [US 7,957,546 — direct instrument tracking](https://patents.google.com/patent/US7957546B2/en)
- [US 9,040,806 — linked pedals](https://patents.google.com/patent/US9040806B1/en)
- [US 6,944,305 — audio dynamics processing control system](https://patents.google.com/patent/US6944305B2/en)
- [US 7,532,730 — audio dynamics processing control system](https://patents.google.com/patent/US7532730B2/en)
- [ISP Technologies — Decimator X](https://www.isptechnologies.com/the-all-new-decimator-x-g-string-adaptive-noise-reduction-pedal)
- [ISP Technologies — gama Pro Guitar](https://www.isptechnologies.com/pro-guitar)
- [Sound On Sound — Rocktron Hush IICX](https://www.soundonsound.com/node/4925051)
- [NeuralAmpModelerPlugin (MIT)](https://github.com/sdatkinson/NeuralAmpModelerPlugin)
- [AudioDSPTools (MIT)](https://github.com/sdatkinson/AudioDSPTools)
- [airwin2rack / Airwindows (MIT)](https://www.github.com/baconpaul/airwin2rack)
- [JUCE 8 — alteração de licença](https://github.com/juce-framework/JUCE/commit/94d98a2b102035346433c87410d341f0e2ebf5e3)
- [Fórum JUCE — licenças](https://forum.juce.com/t/help-understanding-licenses/69205)
- [Boss NS-2](https://www.boss.info/us/products/ns-2/)
- [TC Electronic Sentry — MusicRadar](https://www.musicradar.com/reviews/guitars/tc-electronic-sentry-noise-gate-630802)

---

## Tone Draw — Octaver: investigação e desenho

29 nov 2026 · Filipe

### Resumo

O melhor octaver possível para o Tone Draw é polifónico, por **escala de fase em sub-bandas** (método ERB-PS2 de Etienne Thuillier, Aalto, 2016): funciona com acordes, tem cerca de 4 ms de latência e é o mesmo princípio que o TC Sub 'N' Up parece usar.

- Há uma implementação de referência em **licença MIT** ([terrarium-poly-octave](https://github.com/schult/terrarium-poly-octave)) com −2, −1 e +1 oitava, que se pode estudar e até reaproveitar.
- Junta-se um **modo vintage monofónico** (divisor tipo OC-2, ideia de 1982, livre) para o som sujo e gordo de baixo.
- Não encontrei patente ativa sobre a escala de fase em sub-bandas. Há uma patente ativa próxima, "Filterbank pitchshifter" (US 12,689,866, com pedido europeu EP 4 567 785), que cobre estimar frequência instantânea e ressintetizar com osciladores; o desenho proposto não faz isso.
- Para transposições que não sejam oitavas (harmonizador), a biblioteca **Signalsmith Stretch** (MIT) é a melhor base aberta, mas tem latência alta para tocar ao vivo.

Não sou advogado: o pedido europeu pendente deve ser visto por um agente de propriedade industrial antes de vender.

### Porque é que os octavers soam fracos

Um octaver fraco falha quase sempre numa destas coisas:

1. **Acordes.** Um octaver monofónico só segue uma nota; com acordes "gagueja" e salta.
2. **Latência.** Pitch shifters por FFT ou granulares atrasam 15 a 40 ms. Thuillier mediu 15 a 20 ms no POG original; acima de ~10 ms o toque fica mole.
3. **Rugosidade.** Batimentos entre parciais transpostos que não se alinham; soa "metálico" ou a coro.
4. **Ataques borrados.** O transiente da palheta fica espalhado no tempo.
5. **Oitava abaixo sem corpo.** Gerar −1 oitava exige dividir a fase por dois, o que tem ambiguidade de sinal; mal feito, dá estalidos ou som oco.
6. **Agudos transpostos.** Transpor tudo até 20 kHz dá aspereza; o Sub 'N' Up ignora a entrada acima de ~2 kHz, segundo a análise publicada no fórum PedalPCB.

O octaver atual do Tone Draw deve ter pelo menos dois destes problemas. Falta saber qual é o método que usa hoje.

### As famílias de algoritmos

| Família | Como funciona | Acordes | Latência | Som | Para o Tone Draw |
| --- | --- | --- | --- | --- | --- |
| Divisor analógico (OC-2, EHX Micro Synth) | Filtra a fundamental, um flip-flop divide a frequência por 2, multiplica pelo envelope | Não | ~0 ms | Gordo, sujo, glitchy; muito amado no baixo | **Modo Vintage** |
| Monofónico com deteção de altura | Deteta o período (YIN, McLeod) e ressintetiza ou faz PSOLA | Não | 1 período (~12–20 ms nas notas graves) | Limpo, mas falha em acordes | Dispensável |
| Escala de fase em sub-bandas (ERB-PS2) | Banco de filtros IIR complexos estreitos; em cada banda dobra ou reduz a metade a fase instantânea | **Sim** | **~4 ms** | Limpo, rápido, um pouco de "pêyowng" no ataque de palm mutes | **Modo Poly, motor principal** |
| Deslocamento de frequência por banda (SSB, "Rollers") | O mesmo banco, mas translada cada banda pela frequência central | Sim | Baixa | Só exato no centro de cada banda; mais rugoso | Inferior ao anterior |
| Phase vocoder / FFT (POG original, Signalsmith Stretch) | Análise STFT, mexe nas fases, ressintetiza | Sim | 15–40 ms ou mais | Muito limpo em sustentados, borra ataques | Só para um futuro harmonizador |
| Frequência instantânea + osciladores | Banco de filtros, estima frequência e amplitude, conduz osciladores senoidais | Sim | Baixa | Bom | **Evitar**: é o que reivindica a US 12,689,866 |

O ponto-chave do ERB-PS2: cada banda é estreita o suficiente para conter um só parcial, por isso dobrar a fase dessa banda dobra a frequência desse parcial sem afetar os outros. É polifonia "de graça".

Para a oitava abaixo a conta é a mesma com fator ½, mas sai uma raiz quadrada com sinal ambíguo. Resolve-se seguindo as passagens da fase por 2π em cada banda (a implementação MIT deteta-as com o sinal em quadratura) e alternando o sinal a cada ciclo: é o flip-flop do OC-2, mas por banda.

### Patentes

A escala de fase em sub-bandas está publicada desde 2016 numa tese académica, o que a torna estado da técnica: quem não a pediu antes disso já não a pode patentear tal como está descrita (melhorias continuam a ser patenteáveis). Não encontrei patente da TC Electronic, da EHX ou da Boss sobre ela, mas a minha pesquisa não substitui uma pesquisa profissional.

| Patente ou pedido | O que cobre | Estado | Risco para o Tone Draw |
| --- | --- | --- | --- |
| [US 12,689,866](https://patents.justia.com/patent/12689866) "Filterbank pitchshifter" | Hilbert + banco de filtros IIR não uniforme; estima frequência e magnitude instantâneas; modifica-as e conduz um banco de osciladores senoidais | Concedida (EUA) | **Médio**: não usar estimação de frequência instantânea + osciladores |
| [EP 4 567 785 A1](https://data.epo.org/publication-server/rest/v1.2/patents/EP4567785NWA1/document.html) "Filterbank pitchshifter" | Pedido europeu da mesma família, publicado em 2025-06-11, titular com morada em Little Ferry, NJ | Pendente (Europa) | **Médio**: pode vir a valer em Portugal; acompanhar |
| Divisor de oitava analógico (OC-2, 1982) | Flip-flop por passagens por zero | Ideia com mais de 40 anos | Livre |
| Patentes de bandwidth extension (Dolby, QMF) | Transposição em codecs áudio | Ativas | Baixo: outro campo, outras estruturas |

Regra prática: a fase de cada banda é multiplicada diretamente (2× ou ½×), sem medir a frequência instantânea e sem osciladores a ressintetizar. É assim que o ERB-PS2 funciona.

A tese de Thuillier diz que o **documento** não pode ser usado comercialmente. Isso protege o texto, não o método: pode-se implementar o algoritmo, não copiar o PDF para o produto.

### Código aberto e licenças

| Fonte | O que é | Licença | Uso num produto vendido |
| --- | --- | --- | --- |
| [terrarium-poly-octave](https://github.com/schult/terrarium-poly-octave) (schult) | ERB-PS2 com −2, −1 e +1 oitava, em C++ para Daisy Seed; ~4 ms medidos pelo autor | MIT | Pode reaproveitar-se, com o aviso de licença |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | Pitch/time-stretch polifónico por STFT, com correção de formantes | MIT | Pode usar-se; latência alta para tocar ao vivo |
| [Tese de Thuillier](https://aaltodoc.aalto.fi/items/6fd2cfc9-db61-4b0a-b11f-ea8c2925509f) | Descrição completa de ERB-PS2 e ERB-SSM2, com testes de rugosidade e latência | Uso pessoal do documento | Ler e implementar; não redistribuir o PDF |
| [Esqueda et al., SMC 2018](https://zenodo.org/records/1422641/files/smc_2018_063.pdf) | Modelo digital do divisor de oitava do EHX Micro Synth (1978) | Artigo publicado | Base para o modo Vintage |

A implementação MIT tem dois desvios úteis em relação à tese: espaçamento exponencial das bandas (menos bandas por semitom nos graves, para não ficarem lentas) e corte da entrada acima de ~2 kHz, imitando o Sub 'N' Up.

### Arquitetura recomendada

Dois motores no mesmo pedal: **Poly** (sub-bandas, para acordes) e **Vintage** (divisor, para linhas de baixo). O octaver fica antes dos drives, onde o sinal ainda é limpo.

#### Motor Poly, bloco a bloco

1. **Limitar a banda de entrada.** Passa-baixo a ~2 kHz e reamostragem para baixo por 4 (48 kHz → 12 kHz). Corta a aspereza e divide o custo de CPU por ~4.
2. **Banco de filtros complexos.** 60 a 80 passa-bandas complexos de 2.ª a 4.ª ordem entre 40 Hz e 2 kHz, espaçados exponencialmente e mais largos nos graves (filtros estreitos nos graves seriam lentos). Cada um dá um sinal analítico z = a + jb.
3. **Escala de fase por banda.** Com r = |z|:
   - +1 oitava: Re(z²)/r = (a² − b²)/r
   - −1 oitava: ±√(r(r + a)/2), trocando o sinal quando a fase atravessa π (b muda de sinal com a < 0)
   - −2 oitavas: aplicar o −1 ao resultado complexo do −1
4. **Faixa (Range), como no OC-5.** Peso por banda: a oitava abaixo só se aplica às bandas abaixo de uma nota escolhida, para dobrar o baixo sem empapar os agudos.
5. **Soma e pós-filtro.** Somar as bandas, voltar a 48 kHz, passa-baixo ajustável e duas prateleiras (graves e agudos) por voz.
6. **Ataque.** Seguidor de envelope por voz para "swells" (como o slider Attack do POG2).

Latência esperada: ~4 ms nas notas médias, mais nos graves. Não atrasar o sinal seco; a diferença não se sente.

#### Motor Vintage

1. Passa-baixo de 2.ª ordem cuja frequência segue a nota (tira harmónicos que confundem o divisor).
2. Disparador Schmitt nas passagens por zero → flip-flop → onda quadrada a metade da frequência.
3. Multiplicar pelo envelope da guitarra e filtrar. Botão "Cor" entre quadrada suja e quase-seno.

#### Esqueleto em C++ (Poly, por amostra reamostrada)

```cpp
for (auto& band : bands) {
    std::complex<float> z = band.filter.process(x);   // analítico
    float a = z.real(), b = z.imag();
    float r = std::sqrt(a * a + b * b) + 1e-9f;

    float up1 = (a * a - b * b) / r;                  // fase x2

    if (band.prevB >= 0.f && b < 0.f && a < 0.f) band.sign = -band.sign;
    if (band.prevB <  0.f && b >= 0.f && a < 0.f) band.sign = -band.sign;
    band.prevB = b;
    float down1 = band.sign * std::sqrt(0.5f * r * (r + a)); // fase /2

    sumUp   += up1;
    sumDown += down1 * band.rangeWeight;
}
```

### Parâmetros, interface e testes

Modo simples: Seco, −1, +1 e um seletor Poly/Vintage. O modo avançado acrescenta o resto.

| Parâmetro | Gama | Por omissão |
| --- | --- | --- |
| Seco | −∞ a +6 dB | 0 dB |
| −2 / −1 / +1 / +2 oitava | −∞ a +6 dB cada | −1 a 0 dB, resto desligado |
| Motor | Poly / Vintage | Poly |
| Faixa da oitava abaixo | Todas as notas até uma nota escolhida (Mi2 a Mi4) | Todas |
| Passa-baixo das vozes | 300 Hz a 8 kHz | 4 kHz |
| Ataque (swell) | 0 a 2 s | 0 |
| Cor (só Vintage) | Quadrada a seno | Meio |
| Detune (+1 oitava) | 0 a 20 cents | 0, ou 6 para som de 12 cordas |

| Teste | O que tem de acontecer |
| --- | --- |
| Acorde aberto de Sol, −1 e +1 | Todas as notas transpostas, sem gaguejar |
| Riff rápido no Mi grave | Latência impercetível, sem notas falhadas |
| Palm mutes | Ataque aceitável; o "pêyowng" deve ser discreto |
| Varrimento de 40 Hz a 2 kHz | Saída limpa, sem buracos entre bandas |
| Vibrato e bends | A oitava segue sem saltos |
| CPU por instância | Comparar a 48 kHz com e sem reamostragem por 4 |

### Fontes

- [Thuillier — Real-time polyphonic octave doubling for the guitar (Aalto, 2016)](https://aaltodoc.aalto.fi/items/6fd2cfc9-db61-4b0a-b11f-ea8c2925509f)
- [terrarium-poly-octave (MIT)](https://github.com/schult/terrarium-poly-octave)
- [Fórum PedalPCB — explicação da implementação e medições do Sub 'N' Up](https://forum.pedalpcb.com/posts/296775)
- [Signalsmith Stretch (MIT)](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- [US 12,689,866 — Filterbank pitchshifter](https://patents.justia.com/patent/12689866)
- [EP 4 567 785 A1 — Filterbank pitchshifter](https://data.epo.org/publication-server/rest/v1.2/patents/EP4567785NWA1/document.html)
- [Esqueda, Lähdeoja, Välimäki — Algorithms for guitar-driven synthesis (SMC 2018)](https://zenodo.org/records/1422641/files/smc_2018_063.pdf)
- [Boss — OC-5 (comunicado de 2020)](https://www.roland.com/us/company/press_releases/2020/BOSS_Announces_OC-5_Octave_Pedal/)
- [Boss — OC-5, página do produto](https://www.boss.info/uk/products/oc-5)
- [EHX — POG2](https://shop.ehx.com/item/pog2/)
- [Mod Wiggler — POG/HOG como pitch shifters por FFT](https://muffwiggler.com/forum/viewtopic.php?t=118532)
- [Juillerat e Hirsbrunner — Low latency audio pitch shifting in the frequency domain](https://search.isc.ac/inventory/49/2021426.htm)

---

## Tone Draw — Overdrive e boost: investigação e desenho

29 nov 2026 · Filipe

### Resumo

O overdrive e o boost do Tone Draw devem ser **modelos de circuito próprios**, construídos com filtros de onda digitais (WDF) e análise nodal, com antialiasing por antiderivada (ADAA) e sobreamostragem moderada. É a mesma família de técnicas dos melhores plugins, e está toda publicada e livre.

- Os circuitos clássicos (Tube Screamer de 1979, Rangemaster dos anos 60, Klon de 1994) **não têm patentes ativas**; o Klon nunca foi patenteado.
- O risco real não são patentes: são **marcas e trade dress**. O processo do Klon contra a Behringer foi por copiar nome, logótipo e aspeto, não o circuito.
- Para código há ótimas bases em licença BSD-3: [chowdsp_wdf](https://arxiv.org/abs/2210.12554v1) (biblioteca WDF), [RTNeural](https://github.com/jatinchowdhury18/RTNeural) e o modelo do Klon da ChowDSP.
- Com o NAM a seguir, o boost é tão importante como o overdrive: é ele que "empurra" a captura do amp, por isso o nível de saída tem de ser calibrado ao nível de entrada que a captura espera.

Proposta: um overdrive com três caracteres de circuito próprio (bossa nos médios, transparente, assimétrico) e um boost com três vozes (limpo, agudos, médio-agudos).

### Os circuitos clássicos e o que os faz soar bem

| Circuito | Ano | Ideia do circuito | O que o faz soar bem |
| --- | --- | --- | --- |
| Tube Screamer (Maxon/Ibanez, Susumu Tamura) | 1979 | Amp-op com díodos no laço de realimentação (clipping suave), passa-alto a ~720 Hz antes do clipping, controlo de tom passivo/ativo | Bossa nos médios, graves apertados antes do amp; ótimo para empurrar um amp de alto ganho |
| Klon Centaur (Bill Finnegan) | 1994 | Mistura do sinal limpo com o distorcido, díodos de germânio para a massa (clipping duro), carga de alimentação a 18 V | "Transparente": mantém os graves e o ataque, ganho quase sem compressão |
| Treble booster tipo Rangemaster | anos 60 | Um transístor de germânio, condensador de entrada pequeno | Corta graves e empurra os agudos contra o amp; clássico com amps britânicos |
| Boost limpo de amp-op (tipo Micro Amp) | anos 70 | Ganho linear com amp-op, quase sem cor | Sobe o nível sem mudar o timbre |
| Pré-amp de eco de fita (EP-3) | anos 70 | Andar de JFET com pequena compressão e realce de agudos | "Brilho" e firmeza que muitos guitarristas deixam sempre ligado |

O que distingue os bons dos maus em digital não é só o circuito: é a **dinâmica** (resposta ao toque e ao botão de volume), a **interação entre filtros e clipping** (o clipping dentro do laço do amp-op, não uma curva fixa seguida de EQ) e a **ausência de aliasing** nos agudos.

### Métodos de modelação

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

### Patentes, marcas e trade dress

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

### Código aberto e licenças

| Fonte | O que é | Licença | Uso num produto vendido |
| --- | --- | --- | --- |
| [chowdsp_wdf](https://arxiv.org/abs/2210.12554v1) (Jatin Chowdhury) | Biblioteca C++ de WDF com díodos, amp-ops e SIMD | BSD-3 (a confirmar no repositório) | Pode usar-se, com o aviso de licença |
| [KlonCentaur / ChowCentaur](https://github.com/jatinchowdhury18/KlonCentaur) | Modelo completo do Klon por análise nodal, WDF e RNN, com dados de treino e modelo SPICE | BSD-3 | Pode usar-se; ótima referência de como dividir um pedal em andares |
| [RTNeural](https://github.com/jatinchowdhury18/RTNeural) | Inferência de redes neuronais em tempo real | BSD-3 | Pode usar-se para capturas de pedais |
| [Artigo ChowCentaur (arXiv 2009.02833)](https://arxiv.org/pdf/2009.02833) | Compara nodal, WDF e RNN no mesmo pedal | Artigo aberto | Leitura obrigatória antes de começar |
| [Notas de ADAA de Jatin Chowdhury](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html) | Exemplos práticos de ADAA de 1.ª e 2.ª ordem | Página pública | Para estudar |
| [Tese de David Yeh (CCRMA)](https://ccrma.stanford.edu/~dtyeh/papers/DavidYehThesisdoublesided.pdf) | Análise de circuitos de distorção de guitarra, díodos e amp-ops | Tese pública | Referência de fundo |

Cuidado: outros plugins da ChowDSP (por exemplo o BYOD) usam licenças diferentes; verificar a licença de cada repositório antes de copiar código.

### Arquitetura recomendada

Os dois efeitos partilham um núcleo: andares lineares por análise nodal, andar de clipping em WDF com ADAA, tudo a 2× de sobreamostragem. Isto dá dinâmica de circuito real com pouco CPU.

#### Overdrive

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

#### Boost

| Voz | Modelo | Resultado |
| --- | --- | --- |
| Limpo | Ganho linear até +20 dB; saturação suave só perto dos limites de alimentação | Sobe o nível sem mudar o timbre |
| Agudos | Um transístor com condensador de entrada pequeno e escolhível (graves cortados), clipping assimétrico suave | Empurra os agudos contra o amp; bom com capturas britânicas |
| Brilho | Andar tipo JFET: realce suave acima de ~2 kHz, um pouco de 2.º harmónico e compressão leve | O "sempre ligado" que dá firmeza |

#### Ligação ao NAM

O boost e o drive devem trabalhar em **níveis absolutos** (dBu), não em dBFS. Quando a captura traz nos metadados o nível de entrada com que foi gravada, o Tone Draw alinha a saída do pedal a esse nível. Assim "+6 dB de boost" empurra todas as capturas da mesma forma, como num amp real.

#### Esqueleto do andar de clipping (C++)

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

### Parâmetros, interface e testes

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

### Fontes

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

---

## Tone Draw — Reverb e delay: investigação e desenho

29 nov 2026 · Filipe

### Resumo

O reverb do Tone Draw deve ter dois motores clássicos e publicados: um **plate tipo Dattorro (1997)** e uma **rede de atraso com realimentação (FDN, Jot)** para salas e halls. O shimmer é um transpositor de oitava **dentro do laço** do FDN; o hold é o laço posto sem perdas, com a entrada cortada e um cruzamento suave.

- Estas estruturas estão publicadas há 25 a 60 anos e são usadas em código aberto; não encontrei patente ativa sobre o núcleo.
- O shimmer vem de técnicas de estúdio do início dos anos 80 e está descrito publicamente (Eventide, Valhalla, Spin Semiconductor).
- O delay deve ter três vozes: digital, fita (wow, flutter e saturação no laço) e analógico BBD (modelo publicado de Holters e Parker, 2018).
- O cuidado com licenças é real aqui: vários dos melhores modelos abertos (CAPS Plate, ChowTape) são **GPL** e não se podem copiar para um produto fechado. Usa-se a matemática dos artigos, não o código.

Não sou advogado: as patentes de efeitos específicos de marcas como Strymon ou Eventide devem entrar na pesquisa profissional antes de vender.

### Algoritmos de reverb

| Algoritmo | Origem | Como funciona | Som | Uso no Tone Draw |
| --- | --- | --- | --- | --- |
| Schroeder (pentes + passa-tudo) | Schroeder e Logan, anos 60 | Filtros de pente em paralelo e passa-tudo em série | Metálico, "flutter" | Não |
| Plate de Dattorro | Dattorro, JAES 1997; estrutura de Griesinger (Lexicon) | Difusão de entrada com 4 passa-tudo + "tanque" em forma de oito com atrasos modulados e amortecimento | Denso, liso, clássico de guitarra; o tanque tem ganho unitário, por isso decay = 1 dá freeze | **Motor Plate** |
| FDN | Gerzon; Stautner e Puckette; Jot (anos 90) | N linhas de atraso cruzadas por uma matriz ortogonal (Hadamard ou Householder) | Muito natural; tempo de decaimento controlável por banda | **Motor Hall/Room e base do shimmer** |
| Convolução | Respostas impulsivas medidas | Convolução com um IR real | Realista, mas estática; sem hold nem shimmer naturais | Opcional, como o IR de colunas |
| Mola | Hammond, patente de 1939 | Modelo de dispersão da mola | O "boing" dos combos | Futuro motor Spring |

Na FDN, o ganho de cada linha é ajustado ao seu comprimento para que todas decaiam ao mesmo ritmo (método de Jot), e um filtro em cada linha dá decaimento mais curto nos agudos. Modular ligeiramente os comprimentos das linhas tira a cor metálica: Frenette mostrou que 8 linhas com 4 moduladas soam melhor do que 12 linhas sem modulação.

### Shimmer e hold

#### Shimmer

O transpositor tem de estar **dentro do laço**: cada volta sobe mais uma oitava, e a cauda sobe enquanto se desvanece. Antes ou depois do reverb só daria uma cópia transposta.

Como o fazer bem:

1. **Onde entra.** Tirar um envio da saída do FDN, transpor, filtrar e somar de volta à entrada com um controlo "Shimmer" (0 = reverb normal). Num FDN entra uma vez para todas as linhas; num plate de Dattorro seriam precisos dois transpositores, um por metade do oito.
2. **Que transpositor.** Dentro do laço a latência quase não importa, por isso pode usar-se um de alta qualidade: o motor de sub-bandas do octaver do Tone Draw (+12 limpo) ou o Signalsmith Stretch (MIT). O clássico granular de dois grãos com cruzamento é mais barato e dá o "brilho de orquestra" que a Valhalla descreve.
3. **Filtros no laço.** Passa-alto a ~200 Hz e passa-baixo a ~8 kHz no ramo do shimmer, para não acumular graves nem aspereza a cada volta.
4. **Limitador suave no laço**, para nunca auto-oscilar.
5. **Intervalos.** +12 por omissão; +7 (quinta) e −12 como opções; modo duplo +12/+19.

#### Hold (freeze)

O hold põe o reverb em sustentação infinita:

1. Ganho do laço para exatamente 1 e amortecimento desligado (filtros de linha com ganho unitário).
2. Entrada cortada (freeze) ou mantida (modo "camadas", para ir somando notas).
3. **Cruzamento de 50 a 100 ms** ao entrar e sair, para não haver estalido nem salto de volume.
4. Modulação mantida mas com interpolação passa-tudo, para o som não ficar estático nem perder agudos.
5. Com shimmer ligado, o transpositor congela também; se não, a cauda subiria para sempre.
6. Ao sair do hold, o decaimento volta ao valor do botão ao longo do cruzamento.

No plate de Dattorro isto é quase grátis: o tanque já tem ganho unitário, por isso decay = 1 dá freeze, como notam implementações publicadas na lista da CCRMA.

### Delay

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

### Patentes e licenças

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

### Arquitetura recomendada e parâmetros

#### Reverb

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

#### Delay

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

### Testes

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

### Fontes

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
