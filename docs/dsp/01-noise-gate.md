# Tone Draw — Noise gate: investigação e desenho

29 nov 2026 · Filipe

## Resumo

O melhor gate possível para o Tone Draw é um **expansor descendente** que ouve a guitarra limpa (DI) e atua num único ponto, depois do amp e do IR e antes dos delays e reverbs. A libertação (release) adapta-se à velocidade a que a nota decai, medida diretamente no DI.

- O núcleo clássico do Decimator (patentes de 2000–2001 de James K. Waller) **já expirou** em 2022–2023 nos EUA, segundo o Google Patents.
- Continuam **ativas** três patentes da mesma família: a "janela de integração" do Decimator X (até 2039), o release exponencial (até 2032, possivelmente caducada por falta de taxa) e a deteção direta do instrumento a controlar **dois** caminhos de áudio (até 2030).
- Todas as patentes encontradas são **só dos EUA**; não há equivalente europeu ativo visível. Mas vender a clientes nos EUA conta.
- O desenho proposto evita as reivindicações ativas: um só ponto de ganho, sem par de detetores rápido/lento com janela em dB, e release guiado pela inclinação medida do envelope.

Não sou advogado. Antes de vender, um agente de propriedade industrial deve rever a secção de patentes com este documento na mão.

## Porque é que um gate clássico corta o sustain

Um gate simples fecha quando o nível cai abaixo de um limiar fixo e corta com um release fixo. Com guitarra isso falha de quatro formas:

1. **Deteção depois do amp.** Um amp de alto ganho comprime a guitarra para uns 5 a 10 dB de gama dinâmica, por isso o gate quase não distingue a nota do ruído (Waller descreve isto na patente US 7,957,546).
2. **Um só limiar.** A nota a morrer oscila à volta do limiar e o gate abre e fecha ("chattering"), ou fecha cedo demais.
3. **Release fixo.** Curto corta as notas longas; longo deixa ouvir o chiado depois de um palm mute.
4. **Ondulação do envelope.** Acordes dissonantes batem entre si, o envelope sobe e desce, e o ganho "tremula" no fim da nota.

O gate atual do Tone Draw deve sofrer de pelo menos duas destas. Falta confirmar como está feito: onde deteta, se tem histerese e que release usa.

## Patentes: o que está livre e o que evitar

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

## Código aberto e licenças

O gate deve ser código próprio, mas há boas referências que se podem estudar ou reaproveitar num produto pago.

| Fonte | Licença | Uso num produto vendido |
| --- | --- | --- |
| [NeuralAmpModelerPlugin](https://github.com/sdatkinson/NeuralAmpModelerPlugin) e [AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) (Steven Atkinson) | MIT | Pode copiar-se, mantendo o aviso de copyright e licença |
| [Airwindows](https://www.github.com/baconpaul/airwin2rack) (Chris Johnson) | MIT | Pode copiar-se, com o aviso |
| [JUCE 8](https://github.com/juce-framework/JUCE/commit/94d98a2b102035346433c87410d341f0e2ebf5e3) (inclui `juce::dsp::NoiseGate`) | AGPLv3 ou licença comercial | Grátis até ~20 mil USD/ano de receita no escalão Starter; depois Indie ou Pro |
| LSP Plugins (gate com histerese) | LGPL | Só para estudar; não copiar código para um binário fechado (licença a confirmar no repositório) |
| Crates Rust `audio-gate` | Por confirmar | Bom exemplo de histerese (limiar de abrir e de fechar); ler a licença antes de copiar |

Regra: nunca colar código GPL ou LGPL no Tone Draw. Código MIT pode entrar, desde que a licença fique num ficheiro de créditos no instalador.

## Arquitetura recomendada

O gate ouve o DI e atua num só ponto: à saída do amp NAM, antes da linha de pedais pós-amp (delay, modulação, reverb) e do IR. Assim as caudas dos delays e reverbs nunca são cortadas e o caminho de ganho é mono.

### Bloco a bloco

1. **Filtro da chave (só na deteção).** Passa-alto de 2.ª ordem a 80 Hz (tira 50 Hz e manuseamento) e passa-baixo a 5 kHz (tira o chiado, que não serve para decidir nada). O áudio não passa por aqui.
2. **Envelope sem ondulação.** Retificação de pico e máximo numa janela deslizante de 25 ms, convertido para dB. A janela cobre um período da nota mais grave (Si de 7 cordas ≈ 62 Hz, 16 ms), por isso não há ondulação por ciclo. Implementa-se em O(1) com uma fila monotónica.
3. **Piso de ruído aprendido.** Botão "Aprender": 2 s com a guitarra parada, mede a mediana do envelope. Limiar de abertura por omissão = piso + 6 dB. Opcional: seguidor lento do piso (sobe 1 dB/s, desce depressa) para o modo automático.
4. **Máquina de estados com histerese.** ABERTO quando o envelope passa o limiar de abertura. Só começa a fechar abaixo do limiar de fecho (abertura − 6 a 10 dB) e depois do tempo de retenção (hold).
5. **Expansor descendente.** Abaixo do limiar de fecho, ganho = −(limiar − envelope) × (razão − 1), limitado ao piso de atenuação (range). Com razão 1:4 a nota que morre devagar vai baixando devagar: é a própria guitarra que dita o release.
6. **Release pela inclinação.** Mede-se a inclinação do envelope (dB/s) por regressão linear nos últimos 40 ms. O ganho só pode descer à velocidade máx(mínimo do utilizador, 1,5 × inclinação medida). Paragem seca (palm mute) → inclinação enorme → fecha em ~20 ms. Nota longa → 10 a 30 dB/s → desce sem se ouvir. A ondulação tem inclinação média quase nula, por isso não passa para o ganho.
7. **Subida controlada.** Em fecho, o ganho só volta a subir depressa se o envelope voltar a passar o limiar de abertura (nota nova). Caso contrário sobe no máximo 20 dB/s. Isto mata a "tremura" dos acordes dissonantes sem par de envelopes rápido/lento.
8. **Ponto de ganho.** Multiplicação suave (rampa por amostra, sem degraus) à saída do amp. Latência zero por omissão; lookahead opcional de 0 a 3 ms, comunicado ao anfitrião.
9. **Filtro de chiado opcional (tipo Hush, patente expirada).** Passa-baixo SVF depois do ganho cuja frequência acompanha o envelope do DI: 20 kHz com a nota forte, desce até 3–6 kHz nos últimos 20 dB antes do fecho.

### Esqueleto em C++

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

### Redução de ruído sem gate, sempre ligada

Alternativa que tira o ruído sem estar a fechar o som. Três ferramentas, todas sem patentes ativas conhecidas:

- **Zumbido (hum):** filtros notch estreitos (Q ≈ 30) a 50 Hz e harmónicos ímpares até ~650 Hz, com escolha 50/60 Hz. Ficam sempre ligados e quase não se ouvem. Evitar copiar o "Hum Extractor" da ISP, anunciado como patente pendente.
- **Chiado (hiss):** o filtro dinâmico do ponto 9 sozinho, sem expansor. Não fecha o som, só tira agudos quando a nota já está fraca.
- **Subtração espectral aprendida:** aprende o espectro do ruído em silêncio e subtrai-o por FFT. Muito bom para gravar, mas acrescenta 10 a 20 ms de latência e pode deixar "ruído musical" metálico. Melhor como opção de estúdio do que para tocar ao vivo.

## Parâmetros e interface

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

## Plano de testes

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

## Riscos e próximos passos

O maior risco é o release pela inclinação (ponto 6) ser lido como equivalente às patentes ativas de Waller. É uma estrutura diferente (um só envelope, sem janela em dB, sem conversão logarítmica), mas é exatamente o tipo de juízo que deve ser feito por um profissional.

- [ ] Confirmar no USPTO Patent Center se a US 8,842,852 caducou por falta da taxa dos 12 anos (o prazo com sobretaxa terminava por volta de 2026-09-23)
- [ ] Pesquisar no Espacenet equivalentes europeus das patentes do Decimator X
- [ ] Pedir parecer a um agente oficial da propriedade industrial antes de vender nos EUA
- [ ] Ver como está feito o gate atual do Tone Draw (onde deteta, histerese, release)
- [ ] Gravar os DIs de teste da secção anterior
- [ ] Implementar os blocos 1 a 8, depois o filtro de chiado e os notches de hum
- [ ] Pôr o ficheiro de créditos MIT no instalador se algum código do NAM ou do Airwindows entrar

## Fontes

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
