# Sintetizador e arpejador: o que se usa e o que dá para fazer

Pesquisa de 14/12/2026 (pedido do utilizador: «estão muito fraquinhos»). Tudo o que está aqui pode
escrever-se de raiz, a partir de artigos publicados; nada de código de terceiros.

## Como estão hoje

**Sintetizador** (`Source/Sintetizador.*`):
- uma só voz e mono;
- quatro ondas:
  - Quadrada: comparador com histerese;
  - Oitava abaixo;
  - Dente de serra;
  - Pad: 2 dentes de serra ±7 cents e uma sub;
- filtro SVF de 2 polos que abre com a palheta;
- Ataque;
- não tem LFO, nem envelopes próprios, nem chorus;
- o Dente de serra e o Pad esperam pela nota (YIN, cerca de 20 ms de espera mais a janela de 32 ms).

**Som do arpejador** (`Source/Arpejador.cpp`):
- 4 vozes;
- uma onda simples por voz (sinusoides, quadrada, dente de serra, FM);
- um filtro de 1 polo como «Tom»;
- um decaimento fixo de 0,35 s;
- mono.

O arpejo em si (acordes, andamento, padrões, passos) já está bem servido. O que soa é que é pobre.

## O que se usa (fontes)

**Osciladores sem aliasing**
- PolyBLEP: Välimäki e Huovilainen (2007), já usado no programa.
- Revisão de Nam, Välimäki, Abel e Smith (IEEE TASLP, 2010).
- Pekonen, tese da Aalto (2014).

O que distingue os sintetizadores atuais é juntar várias vozes por nota, não a onda em si:
- **Supersaw:** 7 dentes de serra com desafinação não linear. A curva medida está na tese de A. Szabo (KTH, 2010); as razões andam por .893 .939 .980 1 1.020 1.064 1.110 da desafinação máxima.
- **PWM:** a largura da quadrada muda com um LFO.
- **Sub-oscilador.**

**Filtro**
- O de referência é o «ladder» de 4 polos (24 dB/oitava), com ressonância a auto-oscilar e saturação (tanh) dentro do laço.
- Faz-se com o método TPT/ZDF de V. Zavalishin («The Art of VA Filter Design», 2018). Para a saturação há a solução por troços (Zavalishin, 2008) ou o modelo de Huovilainen.
- Também há os modelos «generalizados» de D'Angelo e Välimäki, e o capítulo 12 do livro DAFX.

**Chorus de conjunto**
- O som «grande» dos pads clássicos vem de um chorus de linhas BBD (2 a 6 linhas, LFO lento mais vibrato rápido) no fim da cadeia.
- O modelo dos circuitos BBD é de Raffel e Smith (2010).
- Faz-se com uma ou duas linhas de atraso moduladas, com os modos I, II e I+II.

**Sintetizador de guitarra (seguir a nota)**
- O mínimo teórico de atraso é **um período** da nota mais grave: cerca de 12 ms no Mi grave. Derrien (DAFx 2014, estimador ESPRIT) chega perto disso e tem menos «notas fantasma» do que o YIN.
- Os sintetizadores de guitarra comerciais andam pelos ~50 ms (medido por Derrien).
- Há uma comparação de detetores para efeitos de guitarra em tempo real no arquivo do DAFx.
- Sem um captador hexafónico (um sinal por corda), seguir acordes nota a nota em tempo real é difícil. Há fatorização espectral (NIME 2018: os guitarristas não sentiam 256 amostras de passo, sentiam 512) e redes neuronais (Silva e Turchet, ~15 ms; tese da Aalto, 2025).
- O nosso NNLS do arpejador já faz a fatorização, mas com uma janela de 150 ms.

**Cordas dedilhadas (para o «pluck»)**
- Karplus-Strong (1983) e as extensões de Jaffe e Smith (1983): uma linha de atraso com um filtro no laço.
- Soa a corda verdadeira, é barato e é livre.

**Sequenciadores e arpejadores modernos**
- Probabilidade por passo: a nota pode tocar ou não em cada volta.
- «Ratchets»: repetições rápidas dentro de um passo.
- Ritmos euclidianos: N notas espalhadas o mais por igual possível em M passos, com rotação (Toussaint, 2004/2005).
- Saltos de oitava ao acaso, acentos ao acaso.
- Fontes: Sound on Sound, a revisão do T-1 na MusicRadar e teses de Porto (2018) e de York (2016). Neste ponto a investigação científica é pouca; é sobretudo prática.

## O que proponho

### Arpejador: o som (ponto 3 da lista, a fazer já)

**A1. Sintetizador polifónico estéreo:**
- 8 vozes;
- cada voz com 2 osciladores PolyBLEP (dente de serra, quadrada com PWM e sub), o filtro ladder de 4 polos com envelope e um ADSR de volume;
- as notas abrem-se pelo estéreo, alternadas;
- chorus de conjunto no fim.

**A2. Sons escolhidos por nome em vez de «onda»:**
- Pluck (Karplus-Strong);
- Sino (FM com 2 operadores, como hoje mas melhor);
- Lead (2 dentes de serra desafinados);
- Pad (supersaw lento);
- Baixo (quadrada com sub, uma oitava abaixo);
- Órgão.

O «Tom» passa a ser o corte do filtro.

### Arpejador: o padrão (depois, se quiseres)

**A3.** Probabilidade por passo, ratchet (2 a 4 repetições no passo), gerar os passos por ritmo euclidiano (Notas / Passos / Rodar) e humanizar (tempo e força).

### Sintetizador da guitarra (se quiseres)

- **S1.** Nota mais depressa: começar a soar ao fim de 1 a 2 períodos (12 a 25 ms) e corrigir se a nota mudar. Hoje são ~50 ms.
- **S2.** Mais vozes por nota: supersaw de 7 vozes em estéreo, PWM, mistura de 2 osciladores e sub.
- **S3.** Filtro ladder de 4 polos com saturação, no lugar do SVF de 2 polos.
- **S4.** Envelopes próprios do filtro e do volume, disparados pela palhetada (como num teclado), além do «segue a guitarra» de hoje.
- **S5.** LFO (vibrato, PWM, filtro) e o mesmo chorus de conjunto.
- **S6.** Pad de acordes: usar o NNLS do arpejador para um pad polifónico. Entra com ~150 a 200 ms, por isso só para sons lentos.

O S1 e o S6 é que precisam de ser ouvidos com guitarra para afinar. Os outros medem-se aqui com a guitarra sintética dos testes.

## 30/12/2026: os silêncios do Synth nas palhetadas abafadas

Num riff abafado (74 e 147 Hz) o Synth cala-se ~70 ms em cada palhetada, à espera de uma altura certa. Experimentou-se pedir menos certeza quando a nota é a
de antes (pouco ou nada muda) e perguntar só se o som condiz com a nota de antes (calado de 32 para 23 a 27 % do tempo, mas as notas erradas sobem de 5,8
para 8,5 a 10,8 %). Ficou como estava: nos primeiros 50 ms a palhetada abafada ainda não tem altura.

## v1.26: o Synth polifónico (30/12/2026)

**Ouvir** (`Source/OuvidoCordas.*`). Duas janelas de Hann só do passado (125 e 43 ms) a 12 kHz, passadas a uma grelha de meios semitons, e uma rede de 17 442 pesos,
os mesmos em todas as notas. O treino, os dados (GuitarSet, CC BY 4.0) e os números estão em `treino/ouvido/LEIA-ME.md`. A altura fina (bends) vem da fase
de um filtro por meio-tom. Sem som na guitarra, a rede não corre.

**Tocar** (`Source/SintePoli.*`). Os sons são uma tabela (`receitas()`): acrescentar um som é acrescentar uma entrada, e o nome inglês no `Lingua.cpp`.
- Osciladores: serras, pulso e triângulo com PolyBLEP (Välimäki e Huovilainen, 2007), até sete por nota; sync; FM de dois e quatro operadores (Chowning, 1973); órgão
  por registos; corda dedilhada (Karplus e Strong, 1983; Jaffe e Smith, 1983), com o atraso do passa-baixo descontado para ficar afinada; voz por três formantes
  (Peterson e Barney, 1952); sopro.
- Filtros: escada de 24 dB em forma TPT (Zavalishin) com a entrada a dobrar; filtro de estado.
- Efeitos: saturação, conjunto, chorus, phaser, altifalante rotativo, eco cruzado e uma rede de oito atrasos modulados (Jot, 1991) depois de quatro passa-tudo.
- Tudo em fatias de 16 amostras, sempre as mesmas seja qual for o bloco: soa igual a 64 e a 512.

**Medido**: volume de cada som a menos de 3 dB da guitarra sintética, com o ganho a meio caminho entre ela e as gravações do utilizador; afinação em lá3 e mi5
dentro de poucos cents (os sons com várias serras oscilam à volta). Gasta entre 5 e 10 % de um núcleo na máquina da sessão, conforme o som. As vozes imitam famílias
de instrumentos, não um aparelho nem uma marca; não há amostras gravadas.

**Mais leve** (30/12). Pela ordem do que rendeu: calcular quatro linhas da rede ao mesmo tempo (-32 % no ouvido, os mesmos números ao bit); a rede trama sim, trama não
(degrau 2); menos osciladores por nota (3 e 2, degraus 1 e 2: 10 a 15 %). Saltar os zeros entre camadas não rendeu: só 48 % o são. As vozes nunca descem de seis, uma por corda.

**No arpejador** (v1.27). O mesmo motor, sem ouvir a guitarra: as notas entram pelo `nota (midi, força, duração)`, no princípio da fatia seguinte (até 0,3 ms). Os sons foram
feitos para acordes: num arpejo ficavam 5 a 13 dB abaixo do Pluck, e por isso cada um tem o seu ganho (`Arpeggiator::ganhoPoli`), medido em colcheias e semicolcheias a 100.
