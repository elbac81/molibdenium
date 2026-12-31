# Tone Draw — Octaver: investigação e desenho

29 nov 2026 · Filipe

## Resumo

O melhor octaver possível para o Tone Draw é polifónico, por **escala de fase em sub-bandas** (método ERB-PS2 de Etienne Thuillier, Aalto, 2016): funciona com acordes, tem cerca de 4 ms de latência e é o mesmo princípio que o TC Sub 'N' Up parece usar.

- Há uma implementação de referência em **licença MIT** ([terrarium-poly-octave](https://github.com/schult/terrarium-poly-octave)) com −2, −1 e +1 oitava, que se pode estudar e até reaproveitar.
- Junta-se um **modo vintage monofónico** (divisor tipo OC-2, ideia de 1982, livre) para o som sujo e gordo de baixo.
- Não encontrei patente ativa sobre a escala de fase em sub-bandas. Há uma patente ativa próxima, "Filterbank pitchshifter" (US 12,689,866, com pedido europeu EP 4 567 785), que cobre estimar frequência instantânea e ressintetizar com osciladores; o desenho proposto não faz isso.
- Para transposições que não sejam oitavas (harmonizador), a biblioteca **Signalsmith Stretch** (MIT) é a melhor base aberta, mas tem latência alta para tocar ao vivo.

Não sou advogado: o pedido europeu pendente deve ser visto por um agente de propriedade industrial antes de vender.

## Porque é que os octavers soam fracos

Um octaver fraco falha quase sempre numa destas coisas:

1. **Acordes.** Um octaver monofónico só segue uma nota; com acordes "gagueja" e salta.
2. **Latência.** Pitch shifters por FFT ou granulares atrasam 15 a 40 ms. Thuillier mediu 15 a 20 ms no POG original; acima de ~10 ms o toque fica mole.
3. **Rugosidade.** Batimentos entre parciais transpostos que não se alinham; soa "metálico" ou a coro.
4. **Ataques borrados.** O transiente da palheta fica espalhado no tempo.
5. **Oitava abaixo sem corpo.** Gerar −1 oitava exige dividir a fase por dois, o que tem ambiguidade de sinal; mal feito, dá estalidos ou som oco.
6. **Agudos transpostos.** Transpor tudo até 20 kHz dá aspereza; o Sub 'N' Up ignora a entrada acima de ~2 kHz, segundo a análise publicada no fórum PedalPCB.

O octaver atual do Tone Draw deve ter pelo menos dois destes problemas. Falta saber qual é o método que usa hoje.

## As famílias de algoritmos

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

## Patentes

A escala de fase em sub-bandas está publicada desde 2016 numa tese académica, o que a torna estado da técnica: quem não a pediu antes disso já não a pode patentear tal como está descrita (melhorias continuam a ser patenteáveis). Não encontrei patente da TC Electronic, da EHX ou da Boss sobre ela, mas a minha pesquisa não substitui uma pesquisa profissional.

| Patente ou pedido | O que cobre | Estado | Risco para o Tone Draw |
| --- | --- | --- | --- |
| [US 12,689,866](https://patents.justia.com/patent/12689866) "Filterbank pitchshifter" | Hilbert + banco de filtros IIR não uniforme; estima frequência e magnitude instantâneas; modifica-as e conduz um banco de osciladores senoidais | Concedida (EUA) | **Médio**: não usar estimação de frequência instantânea + osciladores |
| [EP 4 567 785 A1](https://data.epo.org/publication-server/rest/v1.2/patents/EP4567785NWA1/document.html) "Filterbank pitchshifter" | Pedido europeu da mesma família, publicado em 2025-06-11, titular com morada em Little Ferry, NJ | Pendente (Europa) | **Médio**: pode vir a valer em Portugal; acompanhar |
| Divisor de oitava analógico (OC-2, 1982) | Flip-flop por passagens por zero | Ideia com mais de 40 anos | Livre |
| Patentes de bandwidth extension (Dolby, QMF) | Transposição em codecs áudio | Ativas | Baixo: outro campo, outras estruturas |

Regra prática: a fase de cada banda é multiplicada diretamente (2× ou ½×), sem medir a frequência instantânea e sem osciladores a ressintetizar. É assim que o ERB-PS2 funciona.

A tese de Thuillier diz que o **documento** não pode ser usado comercialmente. Isso protege o texto, não o método: pode-se implementar o algoritmo, não copiar o PDF para o produto.

## Código aberto e licenças

| Fonte | O que é | Licença | Uso num produto vendido |
| --- | --- | --- | --- |
| [terrarium-poly-octave](https://github.com/schult/terrarium-poly-octave) (schult) | ERB-PS2 com −2, −1 e +1 oitava, em C++ para Daisy Seed; ~4 ms medidos pelo autor | MIT | Pode reaproveitar-se, com o aviso de licença |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | Pitch/time-stretch polifónico por STFT, com correção de formantes | MIT | Pode usar-se; latência alta para tocar ao vivo |
| [Tese de Thuillier](https://aaltodoc.aalto.fi/items/6fd2cfc9-db61-4b0a-b11f-ea8c2925509f) | Descrição completa de ERB-PS2 e ERB-SSM2, com testes de rugosidade e latência | Uso pessoal do documento | Ler e implementar; não redistribuir o PDF |
| [Esqueda et al., SMC 2018](https://zenodo.org/records/1422641/files/smc_2018_063.pdf) | Modelo digital do divisor de oitava do EHX Micro Synth (1978) | Artigo publicado | Base para o modo Vintage |

A implementação MIT tem dois desvios úteis em relação à tese: espaçamento exponencial das bandas (menos bandas por semitom nos graves, para não ficarem lentas) e corte da entrada acima de ~2 kHz, imitando o Sub 'N' Up.

## Arquitetura recomendada

Dois motores no mesmo pedal: **Poly** (sub-bandas, para acordes) e **Vintage** (divisor, para linhas de baixo). O octaver fica antes dos drives, onde o sinal ainda é limpo.

### Motor Poly, bloco a bloco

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

### Motor Vintage

1. Passa-baixo de 2.ª ordem cuja frequência segue a nota (tira harmónicos que confundem o divisor).
2. Disparador Schmitt nas passagens por zero → flip-flop → onda quadrada a metade da frequência.
3. Multiplicar pelo envelope da guitarra e filtrar. Botão "Cor" entre quadrada suja e quase-seno.

### Esqueleto em C++ (Poly, por amostra reamostrada)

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

## Parâmetros, interface e testes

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

## Fontes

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

## v0.47: o seguimento de uma nota (medido com DI de um utilizador)

Queixa: «o tracking é fraco», nos dois modos, a tocar uma nota de cada vez. Medido com quatro DI de
guitarra com humbucker na ponte (ficam fora do git): janelas de 27 ms de 10,7 em 10,7 ms, o YIN na
DI e na oitava, a contar as janelas com a oitava a f/2 (±50 cents).

| DI | Clássico antes → depois | Moderno antes → depois |
|---|---|---|
| nota forte (corda grave) | 88,8 → 99,5 % | 99,5 → 99,5 % |
| notas agudas | 97,8 → 96,2 % | 97,8 → 98,0 % |
| solo | 93,4 → 93,1 % | 94,2 → 95,7 % |
| palhetada (cordas graves) | 33,6 → 97,7 % | 97,6 → 97,6 % |

O que estava mal e o que mudou:

- **Clássico: o relógio do flip-flop.** O sinal que o flip-flop ouvia passava por um passa-baixo de
  2.ª ordem a 450 Hz, afinado pelo período que o próprio flip-flop media. Numa corda grave tocada perto
  do cavalete o 2.º harmónico é mais forte do que a fundamental (até 8 dB): o passa-baixo deixava-o
  passar, o flip-flop trocava duas vezes por período e afinava o filtro no dobro da nota, e ficava
  preso aí (a oitava saía com a nota original, ou sem nota, durante segundos). Agora o relógio é a
  guitarra por um passa-baixo de 4.ª ordem (Butterworth) na nota e um passa-alto de 2.ª ordem a 0,65 x
  a nota (tira as cordas soltas que vibram por simpatia), afinados pelos detetores do Moderno, que não
  dependem do flip-flop. A oitava é o relógio multiplicado pelo flip-flop (troca na passagem por zero,
  sem degrau), com o volume da guitarra (até 4 x o do relógio, e uma porta abaixo de ~-70 dBFS), como no
  Moderno: o volume já não depende da força da fundamental.
- **O YIN longo (`LivePitch`): saltos de uma análise.** Numa nota aguda com uma corda solta a vibrar
  por simpatia (o Lá 440 com a corda Lá) o YIN alternava entre a nota e 1/4 dela, e o filtro do Moderno
  ia atrás. Um salto de 2, 3 ou 4 vezes (para cima ou para baixo) só conta se se repetir em 3 análises
  seguidas (~15 ms).
- **Três detetores em vez de dois** (`Octaver::notaGrave`): juntou-se um YIN com janela de 12 ms (só
  acima de ~160 Hz). Dois que concordam (3 %) ganham, salvo se os dois rápidos dão um harmónico da nota
  do YIN longo; senão, a mais baixa do YIN longo e do período rápido, como antes. Numa nota a morrer o
  YIN longo às vezes dá um valor sem relação com a nota (78 Hz num Dó#5): os outros dois tapam-no.

O que se experimentou e não ficou: usar o período rápido sempre que discorda do YIN (engana-se demais
nas cordas graves: só um terço das leituras certas na palhetada); usar o período rápido enquanto o YIN
não confirma a nota (pouco ganho nas DI e pior no legato sintético); o YIN curto sozinho para os ataques
(os ataques já estavam bem: mediana de 0 a 2 ms nas DI).

Nas medidas sintéticas (`--oitava-medidas`) o Clássico ganha no bend da oitava acima (1200 → 4 cents) e
nos estalos, e perde algum corpo (77 % em vez de 81–92 % abaixo de 1,2 f0) e no legato sintético (12 →
16 % de janelas más); o ataque da oitava acima do Clássico passou de 22 para 41 ms (o filtro de banda
espera pelos detetores). O CPU do Clássico sobe de 0,13 % para ~1,4 % de um núcleo (os detetores).

## 30/12/2026: a oitava acima por sub-bandas (ERB-PS2) contra a nossa

Protótipo em Python (60 a 100 bandas ERB, 2.ª e 3.ª ordem, três larguras) contra a voz de agora (saltos + `VozDoAcorde`), com quatro gravações de guitarra
direta. Energia fora das notas certas nos acordes sustentados: a nossa −17 dB, as sub-bandas −5 a −8. Semelhança com o ideal (a entrada lida ao dobro da
velocidade) nos primeiros 100 ms: acordes 0,78 contra 0,60 a 0,67; notas soltas empatadas. **Não trocar.**

## 31/12/2026: a oitava acima guiada pela rede do Synth

Experimentou-se no programa, em C++: o `OuvidoCordas` diz que notas soam, e em cada harmónico de cada nota um filtro complexo de 14 Hz tira-o e dobra-lhe a fase. A leitura de
agora ficava com o ataque, e a nova entrava 55 ms depois, com duas notas ou mais. Só a oitava, com quatro gravações de guitarra direta, energia fora das notas certas (mediana):

| gravação | a de agora | guiada pela rede |
|---|---|---|
| solo | -25,3 dB | -14,6 dB |
| riff | -11,7 dB | -7,8 dB |
| acordes | -28,4 dB | -17,3 dB |
| notas soltas | -15,0 dB | -12,8 dB |

Além disso perdia 4 a 7 dB acima dos 1,3 kHz nos acordes, e gastava mais 19 µs por bloco de 64. **Não trocar.** Um protótipo em Python parecia melhor porque a medida da de agora levava
também o som direto (o corte do direto já não existe no programa): os -17 dB da secção de cima, de 30/12, têm o mesmo engano, e a nossa é ainda melhor do que lá se diz.
