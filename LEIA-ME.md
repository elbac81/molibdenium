# Tonedraw

Modelador de guitarra em C++/JUCE: plugin VST3 e aplicação autónoma. Chamou-se Bactone, Guitar for Idiots e Molibdenium. Os nomes internos do código, a pasta do projeto e o tipo do estado guardado ainda dizem "Bactone", para os presets e os estados antigos continuarem a abrir. Os presets da pasta mais antiga (`Documentos\Bactone\Presets`) são copiados na primeira vez para `Documentos\Tonedraw\Presets`.

## «Try the interface»: tirado do site (28/12/2026)

Esteve em tonedraw.com/try/ um dia (o ecrã do programa em imagens, com zonas onde se tocava, e durante umas horas com som). O utilizador
mandou tirar primeiro o som («Não quero lá isso») e depois a página toda («remove do site o try the interface»). Saíram a pasta
`distribuir/site/try/`, o botão e a ligação da página inicial, a entrada do sitemap e o gerador `distribuir/try/gerar.py`. Está tudo no
histórico do git. Ficam no programa de testes as opções que ele usava (`--mapa`, `--faixas`, `--beta`). **Não voltar a propor.**

## Novidades da v1.30 (por lançar)

- **Overdrive na Leve** (a da poupança de processador, a do PC de palco): as nove vozes de circuito novas (Rato a Metal) corriam a 1x, com -36 dB de aliasing e, no Rato e no Metal, os
  agudos 3 dB acima do certo. Passam a ter também a duplicação de dentro (`osDentro`), como nas outras qualidades: 8 a 25 dB mais limpas na maioria e o timbre a menos de
  2,2 dB da Máxima. Custa ~0,85 % de um núcleo (Xeon da sessão). Os sons guardados com estas vozes na Leve mudam (para melhor); as outras qualidades não mudam. A Mistura e os Graves
  limpos atrasam o som direto 2 amostras, como a duplicação. Teste em `--melhorias`.
  As outras seis vozes também (Suave, Médios, Transparente, Clássico, Corte duro, Apertado): 20 a 30 dB mais limpas a 1245 Hz, e o Transparente, o Clássico e o Apertado recuperam 4 a 6 dB
  de brilho acima dos 11 kHz. O `stageNormal` (1x) saiu.
- **Auto-wah**: ligado sem o Volume estável, o botão passa a «Estabilizar volume» (os sons de antes da 1.26 sobem uns 7 dB); está também nos simples.
- Volume dos arpejos: visto e já estava certo (os doze prontos a menos de 3 dB uns dos outros).
- O motor NAM sem AVX2 já está afinado (docs/dsp/12): não há lá mais nada que valha a pena.

## Novidades da v1.29 (lançada a 2/1/2027)

- **Parâmetros simples ou completos** (pedido do utilizador: «que botões poderiam ficar escondidos… simple parameters, full parameters»; «switch em cada pedal, mas também universal»).
  Dos cerca de 210 controlos das gavetas ficam à vista uns 80: a lista está em `simplesDoPedal` (Palco.cpp). Cada gaveta tem «Completo» no canto (com a conta dos
  escondidos que estão mexidos, «Completo · 2»; com um som pronto escolhido não conta); o universal, em Opções › Botões à vista, põe todos iguais e apaga as exceções. Guarda-se no
  `Palco.json` (`parametros`, `parametrosAoContrario`), não nos patches. Esconder não mexe em nenhum parâmetro.
  - Na coluna, página «Som»: ficam o Corpo e os cortes. No menu do amp, a calibração, a qualidade e os A2 só nos completos; na barra de baixo, o «Gravar DI» também.
  - Ficam sempre à vista: o amp, as Opções, «Este modelo tem cabine?» (para não haver duas colunas), o outboard, o EQ gráfico, o pedal NAM e o Looper.
  - Uma instalação nova começa nos simples; quem já usava o programa continua a ver tudo.
  - Teste: `--simples` (`Testes/TesteSimples.h`); `--captura … --simples`.
- **Dois microfones sem afinar o som** (queixa do utilizador: «a coluna de 2 IR pode tornar o som mais fino»). Alinhados (v1.28), havia pares que ainda se tiravam os graves.
  `DoisMicrofones::repoe`: em cada terço de oitava a mistura fica com a média das energias dos dois, e o que falta (até 9 dB) repõe-se com um filtro de fase mínima. Em 210 pares
  de IR livres, a pior perda de graves contra a presença passa de 3,0 para 0,2 dB. Muda também os sons já feitos com dois microfones (só os que perdiam).
- **Synth, a mesma corda repetida depressa**: treinaram-se mais duas redes (com as janelas exatas do programa; e a dar mais peso às repetições). Nenhuma é melhor do que a da 1.28: a
  segunda inventava 25 disparos por 100 em vez de 9. Fica a da 1.28.

## Novidades da v1.28 (lançada a 1/1/2027)

- **Corpo** (`cab_corpo`, `fx::CorpoColuna`; pedido do utilizador: «o som geral parece-me um pouco fino, anasalado», mesmo só com o NAM). Uma correção geral depois da
  coluna, só com um amp a soar: três sinos largos (170 Hz, 1050 Hz e 2,6 kHz), com o volume que se ouve acertado numa gravação dele. De origem a 50 (+3 dB nos 125 a 250 Hz
  e -3 dB à volta de 1 kHz, antes do acerto de volume), **também nos sons já guardados**, de propósito; a 0 passa igual ao bit. Botão na página «Som» da coluna.
  Mediu-se antes que o programa sem amp é plano (50 Hz a 16 kHz): o tom fino vem dos modelos e das IR.
  Cada IR leva um acerto de volume próprio (`corpoDb`): uma muito brilhante perdia 3 dB com o corte; fica a 1,1 das outras. Os modelos que já
  trazem coluna também (medido ao carregar, `NamModel::getCorpoDb`; em dez, a menos de 0,7 dB do volume sem o Corpo; um ficava 2 dB abaixo). As medidas guardadas refazem-se
  uma vez (`tonedraw-medidas-2`).
- **Delay**: o corte de graves desliza em vez de saltar (estalava a -50 dB ao mexer).
- **Dois microfones**: o alinhamento conta também com os graves (abaixo de 350 Hz). Em 21 IR livres, nos 10 % de pares piores os graves perdiam 2,7 dB para a presença; agora 1,5.
- Tentou-se saber pelo som se um modelo sem essa informação já traz coluna (para não levar duas): não dá, os valores com e sem coluna sobrepõem-se.
- **Synth mais rápido** (`OuvidoCordas`, `treino/ouvido`). A rede foi treinada outra vez, com uma janela a mais (21 ms) e a trama de antes, e a nota pedida 6 ms depois
  do ataque (eram 18); as contas espalham-se por 3,8 ms em vez de 7. No guitarrista 05 (nunca ouvido no treino), nota a nota: 30 → 17 ms de mediana, 49 → 40 nas piores
  10 %, notas erradas 34 → 22 por 100; falha cerca de mais uma nota em 100, quase sempre a mesma corda repetida depressa. Nas gravações do utilizador: acordes 38 → ~20 ms,
  notas soltas 47 a 56 → 33 a 45. Limiares novos no `SintePoli::atribui` (0,8 / 0,7 / 0,6). O bloco mais pesado do ouvido anda nos 51 µs (blocos de 64 a 48 kHz; ~40 na 1.27):
  as duas janelas compridas fazem-se 1,3 e 2,7 ms antes, cada uma no seu bloco.
- **Sons do Synth mais perto em volume** (`synth_igual`, sem botão; `acertoDb` no `SintePoli.cpp`). Desligado de origem: os sons guardados ficam com o volume que tinham;
  escolher um som liga-o. Nas gravações, do som mais alto ao mais baixo passa de 5,7 para uns 3 dB. O acerto não passa dos 3 dB: um baixo toca uma nota só, e o que
  num solo sobra, num acorde falta. O Arpejador fica como estava.
- **Overdrive: Metal e Laranja mais limpos na Normal**, sem gastar mais: a média do anti-aliasing entra também nas histórias do andar de ganho. Nota de 1245 Hz, Drive no
  máximo: -60 → -68 dB e -68 → -81 (até aos 16 kHz). Experimentou-se antes dobrar a sobreamostragem do Metal (-71 dB, mas 11 → 19 % de um núcleo): não compensa.
- **Auto-wah**: um novo já entrava com o Volume estável, pelo som pronto «Funk»; ficou com teste.
- Testes: `--melhorias` (`Testes/TesteMelhorias.h`) e casos novos no `--synth-poli`.

## Novidades da v1.27 (lançada a 1/1/2027)

- **Volta a fundo** (pedido do utilizador, 31/12: «dá uma volta a fundo e vê o que pode ser melhorado, tudo do bom e do melhor»). O programa todo medido e
  revisto: um teste de esforço (os parâmetros todos ao acaso, blocos de 1 a 512, 22 a 192 kHz) com os verificadores de memória, estados guardados estragados, cada
  pedal a 44,1, 48 e 96 kHz e as gravações do utilizador. O que se achou e se corrigiu:
  - **Synth: erro de memória, já na 1.26.** A linha de cada corda dedilhada chegava só aos 30 Hz; o «Baixo de dedos» na oitava de baixo vai aos 18 Hz e a leitura
    saía dela (notas abaixo do Si2). A 44,1/48 kHz essas notas soavam erradas; a 192 kHz o programa foi abaixo no esforço. A linha chega agora aos 15 Hz; as notas que
    já cabiam soam iguais ao bit.
  - **Arpejador: arranca ao primeiro acorde.** Precisava de três palhetadas a tempo com menos de 2 s entre elas: com acordes soltos nunca tocava (0 notas em 21 s
    na gravação de acordes). Opção nova nos Ataques, «Ao 1.º acorde» (`arp_attacks`, a última, para os sons guardados não mudarem): arranca com o último andamento (ou
    120), encosta a grelha a cada palhetada e passa ao andamento de quem toca às três a tempo. É a de origem e a dos doze arpejos prontos.
  - **Synth: Nível** (`synth_nivel`). Sozinho ficava 8 a 11 dB abaixo da guitarra pelo amp. De origem -6 dB (o volume da 1.26: os sons guardados ficam iguais ao
    bit); um Synth novo entra a 0 dB (`synthNovoAoNivel`) e fica a 2 a 4 dB da guitarra nos pads e leads.
  - **O mesmo som a qualquer taxa.** As constantes «por amostra» do `SintePoli` (`corteDaTaxa`, `suaveDaTaxa`, `caiDaTaxa`) e os passa-tudo da Mola do Reverb
    (`molaK`) passam a contar com a taxa. A 96 kHz a Harpa tinha +4 a +10 dB nos agudos (agora ±0,6) e a Mola metade da dispersão. A 48 kHz nada muda.
  - **Delay e Reverb acordam de graça.** Limpavam tudo de uma vez ao ligar (211 e 101 µs num bloco de 64 a 48 kHz; ~1 ms a 192 kHz): limpam-se agora calados, aos
    poucos (`arruma`, `limpaAosPoucos`). Ligar custa 28 e 26 µs, com o som igual ao bit.
  - **Arpejador**: a tabela dos acordes faz-se no `prepare` (eram 55 reservas de memória na thread de áudio, uma vez por sessão).
  - **Ecrã**: «DAW» e «MIDI:» em maiúsculas («Tempo da daw», «Midi: um botão»); «4 compassos» cabe na grelha do Phaser com os nomes em português («4 comp.»).
  - **Os testes já não mexem nos Documentos de quem os corre** (`pastaUtilizadorDeTeste`): vários mudavam a Qualidade dos modelos sem desviar o ficheiro, e quem
    corria a bateria no seu PC ficava com o programa em «Baixa». As ferramentas (`--captura`, `--processa`...) continuam com a pasta verdadeira.
  - **Testes novos**: `--esforco` e `--estados` (`Testes/TesteEsforco.h`, também na bateria de todos os dias), `--acordar` (`Testes/TesteAcordar.h`), e mais casos
    no `--arp` e no `--synth-poli`.
  - Ficou por decidir pelo utilizador: os painéis de ecrã inteiro (ajustes do amp, opções do afinador, MIDI para fora) com o aspeto antigo, e o pedal de expressão
    dentro das opções do afinador. Para ser do melhor: o Synth a responder mais depressa (31 ms nos acordes, 46 a 57 nas notas soltas) e o aliasing da voz Metal.
- **O Arpejador toca os sons do Synth** (pedido do utilizador, 31/12). `arp_som`: um dos 46 do `SintePoli`, que passou a tocar-se também à mão (`nota`, `larga`, sem o ouvido),
  ou «Clássico» (de origem: os sons guardados não mudam). O ataque nunca passa de 30 % da nota, para um pad entrar a tempo; os acentos são mais fortes e mais abertos; a mesma
  nota outra vez usa a mesma voz. Volumes igualados ao Pluck (`ganhoPoli`, medido). Gasta 1 a 4 % de um núcleo na máquina da sessão, e segue a Qualidade como o Synth.
- **Doze arpejos prontos** em vez de seis (`sonsArp`), e o som num menu por famílias na linha do nome (`menuDoSomArp`), com os oito de antes em «Clássicos».
  Testes: `Testes/TesteArp.h` (`--arp`).
- **Synth: Toque e Crescer** (`synth_toque`, `synth_cresce`; 31/12). O Toque estica a diferença entre uma palhetada fraca e uma forte (a 5, o som como era; a 0, sempre igual);
  o Crescer abre o som em ~2 s, com um pouco de vibrato. De origem não mexem em nada.
- **Octaver**: experimentou-se a oitava acima guiada pela rede do Synth e ficou pior do que a que há; ver `docs/dsp/02-octaver.md`. Ganhou seis sons prontos.
- **Sons prontos no Octaver, Phaser, Univibe, Chorus, Tremolo e Reverb** (pedido do utilizador, 31/12): 38, num menu na linha do nome (`sonsDoPedal`, `menuDosProntos`), que assim
  não mexe no resto da gaveta. Um Phaser, Univibe, Chorus ou Tremolo novo entra já com o primeiro. Medidos com as gravações do utilizador: todos a menos de 2,5 dB da guitarra.
- **Phaser e Univibe com Volume estável** (`phaser_estavel`, `univibe_estavel`, no mesmo menu; os sons prontos ligam-no). O `VolumeIgual` passou a ouvir os dois lados: só com o
  meio, um pedal aberto parecia mais baixo e subia 1 a 3 dB. Com a Ressonância toda, o Phaser passa de +4,0 a +0,4 dB. Testes: `Testes/TesteProntos.h` (`--prontos`).

## Novidades da v1.26 (lançada a 31/12/2026)

- **Synth polifónico** (pedido do utilizador, 30/12: «quero um synth muito melhor do que este»). `OuvidoCordas`: uma rede de 17 442 pesos, treinada por nós
  com o GuitarSet (CC BY 4.0; ver `treino/ouvido`), diz que notas soam, em acordes também: 94 % certas e 10 % a mais num guitarrista que nunca ouviu, ~41 ms.
  `SintePoli`: até 8 vozes em estéreo e **46 sons em sete famílias** (pads, cordas, teclas, sinos, leads, metais e baixos; 2.º pedido, no mesmo dia: «muito mais sons e
  muito melhores»). Cada som tem até duas camadas, com oscilador (serras, pulso, sync, FM, órgão, corda dedilhada, voz, sopro), filtro, dois envelopes e ondulação
  próprios, e os efeitos dele (saturação, conjunto, chorus, phaser, altifalante rotativo, eco, espaço). A gaveta mostra as famílias à esquerda e os sons da escolhida à direita.
  A altura fina vem da fase de um filtro por meio-tom (bends e vibrato). Gasta ~5 a 10 % de um núcleo, conforme o som, na máquina da sessão. O de antes fica («Polifónico» desligado):
  os sons guardados não mudam, e um Synth novo entra já com o polifónico. Testes: `Testes/TesteSintePoli.h` (`--synth-poli`).
- **O Synth adapta-se ao processador** (30/12): segue a Qualidade (Baixa ou Poupança: o mais leve; Média: a meio; Alta e Máxima: inteiro). Na Automática desce
  primeiro ele, só nas notas que começam a seguir e sem recarregar nada; depois os modelos; e volta a subir com folga (`getSynthLeve`, `verificaCarga`). Num pad, de 5,9
  para 4,4 % de um núcleo, com o mesmo volume. Antes disso, a rede ficou 32 % mais leve para todos, com os mesmos números (`camada`: quatro linhas ao mesmo tempo). O menu do
  DSP mostra também o que o Synth gasta.
- **Slicer** (30/12): seis sons prontos (`sonsSlicer`), cada um com o seu padrão de acentos; **Filtro** (o passo fechado desce um passa-baixo dos 18 kHz aos
  220 Hz em vez de calar), **Balanço** (até à tercina) e **Volume estável** (`fx::VolumeIgual`, o mesmo do Auto-wah, mas pelas partes mais fortes: igualar a
  média punha os ataques altos de mais). Antes, os padrões espaçados subiam 2,6 dB e o Crescendo descia 6. Tudo desligado de origem: os sons guardados
  não mudam. Duas páginas no ecrã. Testes: `Testes/TesteSlicerSons.h` (`--slicer`).
- **Compressor com Volume estável** (`comp_estavel`, `Estabiliza`): com as gravações do utilizador ia de -3 a +4 dB conforme se tocava. Desligado de origem.
- **Outboard com Volume estável** (`outb1_estavel`, no menu da unidade; `VolumeIgual`, devagar para não desfazer a compressão, até 18 dB). Entra ligado numa
  unidade vazia; nos sons guardados fica desligado.
- **O peso de cada parte** (`getPartesDaCarga`): no menu do medidor do DSP, em média; o medidor continua a mostrar o pior bloco.
- **Automática pelas falhas** (`verificaCarga`): três segundos com blocos fora de tempo, em dez, descem um degrau; antes só contava a média.
- **CPU alto**: o aviso propõe baixar a qualidade um degrau (antes, só a poupança, que não mexe nos modelos).
- **Qualidade** (pedido do utilizador, 30/12: «como num jogo se definem os gráficos»): uma escolha só, nas Opções e a tocar no medidor do DSP.
  Automática (de origem), Baixa (1x, A2 Lite, poupança), Média (2x, Lite), Alta (2x, Full), Máxima (4x, Full), cada uma com o peso previsto dos modelos
  carregados neste PC (`setQualidade`, `cargaDaQualidade`). Mudar só uma das peças no menu do amp dá «A minha». É do PC, não do preset.
- **Motor NAM sem AVX2** (`NamWaveNetRapido.cpp`): os pesos ficam repetidos quatro vezes na memória, e sai uma instrução por peso: 8 a 9 % menos CPU nos A2 Full e A1 Standard, com o som igual amostra a amostra.
- **Auto-wah com Volume estável** (`awah_estavel`; 30/12): o volume dos sons mudava 5 a 7 dB conforme se tocava. O pedal compara a energia do que entra e
  do que sai, pesada como o ouvido (BS.1770, em 0,4 s), e iguala-as até 9 dB; o Volume conta a partir daí. Ligado nos seis sons prontos e desligado
  de origem: os sons guardados não mudam. Testes: `Testes/TesteWahEstavel.h` (`BactoneTeste --wah`).
- **Synth**: entre 118 e 175 Hz (onde a oitava de baixo também existe na guitarra) pede mais certeza logo a seguir à palhetada. No riff abafado do
  utilizador a altura errada desceu de 8,8 para 5,2 % do tempo; o resto são oitavas que ficam mesmo a soar.

## Novidades da v1.25 (lançada a 30/12/2026)

- **Synth refeito** (30/12, «avança com o Synth»; medido com o solo e o riff do utilizador): a altura procura-se pela semelhança normalizada de McLeod
  e Wyvill (2005) em vez do YIN, que logo a seguir à palhetada dava notas graves que não existiam; e com a nota apanhada uma leitura curta de 2 em 2 ms
  acompanha-a (`acompanhaNota`). No solo dele a altura errada passou de 11,3 para 5,3 % do tempo, e o desvio no vibrato de 30 para 9 cents (p90).
  Novos: **Sustentação** (`synth_sustain`), **Sub** (`synth_sub`), **Queda** do filtro (`synth_queda`) e seis **sons prontos** (`sonsSynth`); na gaveta,
  quatro botões e o resto em «Mais». Os sons guardados só mudam no seguimento das notas. Testes: `Testes/TesteSynth.h` (`BactoneTeste --synth`).
- **Arpeggiator** (30/12, «avança com o Arpejador»; medido com os acordes do utilizador): nos 0,8 s a seguir a um ataque analisa de 60 em 60 ms e uma
  leitura bem mais segura entra à primeira; o baixo mais grave que chega depois substitui o do ataque (um Sol ficava G/B); um acorde a apagar-se já
  não muda de nome (G5, Dsus2); e com poucas notas a soar duas vizinhas contam como uma (um bend dava «madd9»). A bancada dos acordes ficou igual
  (131 e 103 em 153). Seis **sons prontos** (`sonsArp`: padrão, som, passos e nível) e a gaveta com quatro botões, mais duas páginas em «Mais».
  Testes: `Testes/TesteArp.h` (`BactoneTeste --arp`).
- **Sem picos de CPU** (30/12): a média escondia contas feitas todas no mesmo bloco. O `BactoneTeste --picos id=valor…` mostra-as (blocos de 64). O
  Arpeggiator chegava a 59 % de um bloco: analisa agora a ~12 kHz e às fatias (`ChordDetector::comeca/avanca`). O Octaver, a 18 %: a voz da oitava
  acima só trabalha quando se ouve, a procura dos saltos guarda as energias, a `VozDoAcorde` vai em cinco partes, e os dois usam uma FFT própria
  (`Source/FftRapida.h`; a de reserva do JUCE é várias vezes mais lenta). O som é o mesmo (a −78 dB ou melhor).
- **Outboard**: o Nível de cada unidade, no menu dela. **Compressor**: o Nível de origem passou de 5 para 5,5 (com guitarras a sério baixava até 3 dB).

## Novidades da v1.24 (lançada a 30/12/2026)

- **EQ gráfico exato** (30/12): as bandas vizinhas somavam-se, e dez faders a +6 dB davam +9,7. Com o **Exato** (`geq_exato`) os ganhos dos filtros
  calculam-se para a curva passar pelos faders: a influência de cada banda nas outras é uma matriz, invertida uma vez, mais umas voltas de acerto
  (`fx::GraphicEq::Acerto`; a ideia vem de Välimäki e Liski, «The Quest for the Best Graphic Equalizer», DAFx 2017). Erro medido no som: 0,05 dB no
  pior caso. Os sons guardados ficam como estavam; quem tem os faders a zero já o apanha ligado. **Curva** por trás dos faders e **sons prontos**
  (Solo, Corpo, Sem lama, Presença, Cavado, Macio; `sonsGeq`). Testes: `Testes/TesteGeqExato.h` (`BactoneTeste --geq`).
- **Auto-wah**: o volume do Funk, Quá-quá, Fala e Ao contrário acertado com gravações de guitarra a sério.

## Novidades da v1.23 (lançada a 30/12/2026)

Pedido: «avança com o chorus e os outros todos» (Chorus, Univibe, Tremolo e Reverb). Os botões novos deixam de origem o som como estava.

- **A qualidade dos modelos adapta-se ao processador** («convém correr na maioria dos processadores… ir adaptando consoante a
  disponibilidade»; 29/12): ao carregar, cada modelo NAM é medido neste PC (`NamModel::getCusto`, ~10 ms num PC lento) e o automático começa
  no melhor degrau em que amp + pedal NAM + outboard cabem em metade de um núcleo (`ajustaAoPc`), em vez de esperar que o som falhe. Os
  degraus passaram a ser 4x › 2x › Lite › 1x (antes ia ao Lite primeiro: de 4x para 2x poupa metade e ouve-se menos). **Agora também sobe**:
  20 s com folga e a guitarra calada; se a subida não servir, a próxima espera 5 vezes mais. Anda por um relógio do processador, por isso
  funciona no VST3 com a janela fechada. As escolhas à mão mandam. Porquê e medidas em `docs/dsp/12-peso-no-cpu.md`; testes em
  `Testes/TesteAutomatico.h` (`BactoneTeste --automatico`).
- **EQ paramétrico refeito** («vamos fazer o melhor possível, com toda a informação, sem violar IPs»; 29/12): na gaveta, a **curva viva**
  (`CurvaViva`: seis pontos que se arrastam, a roda muda o Q, dois toques repõem; por trás, o som que entra e o que sai), **seis sons prontos**
  (`sonsEq`), **médios dinâmicos** (`peq_mid_din`, `peq_mid2_din`: o sino abre quando a zona dele passa a média dos últimos 6 s; sem limiar),
  **cortes de 24 dB** (`peq_24db`), **Inclinação** (`peq_inclina`, à volta dos 700 Hz), **Nível** (`peq_level`) e **Achar aspereza**
  (`Source/EqEspectro.h`). Três páginas: ganhos, frequências, o resto. Fontes e medidas em `docs/dsp/11-eq-parametrico-v1.23.md`; testes em
  `Testes/TesteEqLuxo.h` (`BactoneTeste --eq`).
- **Compressor: cinco modos** («melhora outro pedal, estuda o panorama e traz o topo da tecnologia»; 29/12; `comp_modo`,
  `Source/CompressorModos.h`): **Limpo** (o `fx::Compressor` de sempre, amostra a amostra), **Ótico**, **FET**, **Clássico** e **Bandas** (três
  faixas, cortes a 220 e 1800 Hz). O seletor fica por baixo do nome; os oito botões valem em todos, à volta do que é natural em cada um (com
  5 e 150 ms, o Ótico ataca em 10 ms, o FET em 0,3 ms e o Clássico em 8 ms). Fontes e medidas em `docs/dsp/10-compressor-v1.23.md`; testes em
  `Testes/TesteCompressorModos.h` (`BactoneTeste --compressor-modos`).
- **Auto-wah mais simples** («o autowah é complicado de obter um bom som. dá para simplificar o layout?»; 29/12): seis **sons prontos** no lugar
  do tipo de filtro (`sonsWah`: Funk, Quá-quá, Gordo, Ao contrário, Fala, Vaivém), quatro botões à vista (Sensibilidade, Frequência, Ressonância,
  Volume) e os outros oito em «Mais». A **barra** por cima mostra o filtro a mexer-se, com a marca da palhetada mais forte e a zona onde ela deve
  chegar (`BarraWah`). A Sensibilidade e o Volume não tiram o som escolhido. Juntar o pedal à fila com tudo na origem põe o Funk.
  - Porque soava mal: com os valores de origem (só o passa-banda, sem som direto) os 80 a 200 Hz desciam 17 a 19 dB. Os sons prontos descem 2 a
    10 dB, ao volume da guitarra (a Fala, com a DI, 2,4 dB abaixo). Os valores de origem dos parâmetros não mudaram: os patches antigos soam igual.
- **Coluna** («o que podes melhorar mais? procura a fundo»; 29/12): carregar na coluna › **Som**. Fontes em `docs/dsp/09-coluna-v1.23.md`.
  - **2.º microfone** por canal (`irB0..2` no estado e nos patches) e **Microfones** (`cab_mix`): as duas IR alinham-se (até 2 ms, e a polaridade)
    e juntam-se numa só na thread das mensagens. Não pesa mais no processador nem junta atraso, e o volume fica igual.
  - **Corte de graves** e **Corte de agudos** (12 dB por oitava), **Altifalante** (o cone cede nas notas graves), **Sala** (24 reflexões por
    ouvido e uma cauda de 0,3 s) e **Dobra** (uma segunda guitarra à direita, a andar 13 a 23 ms e uns cents). Valem também nos modelos que já
    trazem a coluna. A Dobra e a Sala entram depois do loop e antes do Looper, do Delay e do Reverb. Em mono não há Dobra.
  - Com tudo na origem a saída é igual à da 1.22, amostra a amostra. Testes: `Testes/TesteColunaLuxo.h` (`BactoneTeste --coluna`).
- **Chorus**: modo **Ensemble** (três vozes a um terço de volta, cada uma com uma volta devagar e outra depressa, 3 a 7 Hz) e **Corte de
  graves** (40 a 800 Hz; 120 de origem; não mexe no Clássico). O **Analógico** muda de som: filtros de 24 dB/oitava em vez de um polo
  (12 kHz fica 28 dB abaixo dos 2 kHz). O relógio do chip não se imita aqui: com 3 ms de atraso anda acima dos 100 kHz e não se ouve.
- **Univibe**: no circuito Original, com a Cor, cada andar corta mais de um lado do que do outro (DAFx 2019, secção 3.3). O artigo não dá
  a força nem o desvio do corte: os valores são nossos, por medida. Com a Cor a 0 é igual à 1.22.
- **Tremolo**: **Simetria** (20 a 80: desce depressa e volta devagar, ou o contrário; na quadrada, o tempo em cima, com o volume
  compensado) e **Dinâmica** (recolhe na palhetada forte e volta quando a nota se apaga; mede contra a palhetada mais forte dos últimos
  segundos, por isso não depende do volume do amp).
- **Reverb**: **Modulação** (0 parada, 50 a de sempre, 100 duas vezes e meia) e **Graves** (a duração do fundo da cauda: metade, a de
  sempre, o dobro; não mexe na Mola). Mediu-se a densidade de ecos dos oito modos: já estava boa (≈1 aos 100 ms), menos na Mola, que é
  assim por ser mola. No Shimmer, ou com 2.º modo, a 1100 px os botões passam a duas páginas («MAIS ›»).
- **Auto-wah** («melhora outro pedal», 29/12): tipos **Passa-alto** e **Vogal** (dois formantes de «u» a «i», médias de Peterson e Barney,
  1952; a Frequência base sobe ou desce a voz), **Mistura**, **Cor** (a ressonância satura, à medida da força com que se toca) e Controlo
  **Fotocélula** (fecha depressa ao princípio e devagar no fim). **Corrigido**: no loop, depois de um Chorus, só filtrava o meio e a parte
  estéreo passava sem filtro; agora leva o mesmo. Com os botões na origem e em mono é igual à 1.22, amostra a amostra.
- **Phaser, Sintetizador, Octaver, Slicer e Looper** («melhora tudo», com o que há nos artigos; 29/12). As fontes, o que se tirou de cada
  uma e o que é nosso: `docs/dsp/08-artigos-v1.23.md`. Nos quatro primeiros, com os botões na origem, a saída é igual à da 1.22, amostra a amostra.
  - **Phaser**, `phaser_modo`: Moderno (o de sempre), **Clássico** (o varrimento medido num Phase 90, em hertz; o vale de cima vai de ~0,55 a
    ~2,85 kHz), **Vibrato** (só o som filtrado), **Sobe** e **Desce sem fim** (vales igualmente espaçados em oitavas que entram e saem sem se
    ouvir; melhor abaixo de 0,3 Hz).
  - **Sintetizador**: **Supersaw**, **Desafinação** (até 25 cents) e **24 dB** (filtro em escada com saturação).
  - **Slicer**: **Meu padrão**, 16 passos com quatro volumes (0, −6, −14 dB, mudo). A faixa mostra também os padrões feitos; tocar num passo
    copia-os para o Meu padrão.
  - **Octaver**: **Ataque** (0 a 1 s, recomeça a cada nota) e **Desafinação** (até 20 cents).
  - **Looper**: desfaz e refaz até 64 camadas (as que couberem em 2 minutos de memória; sem lugar, esquece a mais antiga), **Ao contrário**, e em
    «MAIS ▾» o desgaste das camadas, desvanecer ao parar, guardar (WAV de 32 bits) e abrir um loop (até 2 minutos, passa para a taxa da placa).
    A volta grava mais 5 ms depois de fechar e emenda-os com o princípio: antes baixava a zero em cada volta. Parar, apagar e desfazer não estalam.
  - Testes: `Testes/TesteArtigos.h` (`BactoneTeste --artigos`, 1 s).
- **Boost**: o Nível anda em 35 ms (eram 20): de 6 para 24 dB com blocos de 64 e 128 estalava, já na 1.22.
- Testes: `Testes/TesteModulacao.h` (`BactoneTeste --modulacao`, 2 s).

## Novidades da v1.22 (28/12/2026)

- **Delay de luxo** (pedido do utilizador; estudou-se o que os ecos de chip e de fita fazem e trouxe-se para cá):
  - **Analógico refeito como um chip de baldes com compander**: relógio que desce com o Tempo, o som guardado aos degraus, filtros de
    24 dB/oitava antes e depois (3,2 kHz; um terço do relógio nos tempos compridos), ruído do chip que some com as repetições. Cada
    repetição sai mais escura do que a anterior; a repetição volta ao volume do que entrou. O som deste tipo muda.
  - **Modulação** e **Ritmo**: as repetições ondulam (10 cents a 30 %, um terço de meio-tom a fundo). A 0 não mexe.
  - **2.ª cabeça** e **Nível da 2.ª**: uma repetição a 3/4, 2/3, 1/2 ou 0,62 do Tempo; só se ouve, não alimenta as repetições.
  - **Hold**: segura o que está no delay sem perder volume nem escurecer; o que se toca passa por cima sem entrar.
- **Booster de luxo**: **Voz** (Limpo, Médios — o de sempre —, Agudos, Gordo), **Tight** (tira graves antes do ganho, canto dos 40 aos
  720 Hz) e **Cor** (saturação de pré-amplificador com o joelho num nível: quem toca baixo sai limpo). De origem, o som é o de antes.
- Testes novos: `BactoneTeste --luxo`.

## Novidades da v1.21 (28/12/2026)

- **A entrada «Beta tester…» saiu das Options** (pedido do utilizador: o programa de beta testers está parado; as páginas do site
  também saíram). `beta::disponivel` no `Beta.h`; o código e os testes ficam.
- **Teste novo: a backing track nunca passa pelos pedais** (`testaFaixaSemEfeitos`): sai igual, amostra a amostra, com os pedais, o
  amp, a coluna, o outboard e os ecos ligados ou desligados. O YouTube não entra no programa (toca pelo navegador embutido).
- **Mac em beta no site** (zip montado pelo fluxo «Mac» e enviado pelo «Mac: enviar»).

## Novidades da v1.20 (28/12/2026)

- **EQ gráfico: o Nível** (o utilizador pediu «melhora outro pedal»; escolhi o EQ gráfico, o único EQ de pedaleira sem o fader de
  volume que todos têm). Medido com a DI dele: subir 6 dB os 800 Hz e os 1,6 kHz sobe o volume 4,3 dB (não se compara o timbre, só
  parece «mais alto»); com o Nível a −4,3 dB o volume fica igual (+0,02 dB) e ouve-se só a mudança de timbre. `geq_level` (−15 a
  +15 dB, 0 = não mexe, amostra a amostra), dentro do `fx::GraphicEq::process` (à saída das bandas, em rampa de 50 ms), nos três
  sítios do EQ (frente, loop, post); só com o EQ ligado. Na gaveta é o último fader («Level»), com 7 e com 10 bandas.

## Novidades da v1.19 (28/12/2026)

- **Outboard** (pedido do utilizador: «quero meter feature outboard gear, a seguir à coluna… NAMs de outboard gear»; escolheu a
  proposta B de várias maquetes: «apenas 4 pedais disponíveis para o front of amp e loop, e com o espaço que ganharmos metemos o
  outboard», duas unidades em série). **O som**: `BactoneProcessor::Outboard` × 2 (`numOutboards`), cada uma com um `CapturaPedal` e
  um `fx::Overdrive` no modo captura (o motor do pedal NAM: o som direto espera pelo atraso do modelo; ligar, desligar e trocar não
  estalam), em `processaOutboards`, logo a seguir a `processaCabine` e antes do Master (ali o som é mono; com o loop antes da coluna
  o lado estéreo passa ao lado). Parâmetros `outbN_on`, `outbN_drive` (5 = como foi captado; ±12 dB a entrar no modelo, e o Nível
  desce o mesmo: muda a cor, não o volume), `outbN_mix`, `outbN_level` (sem botão no ecrã: para a automação). O estado guarda os
  caminhos (`outboard1`, `outboard2`); sem o ficheiro neste PC a unidade fica vazia. A latência do modelo soma-se à do programa.
  Num A2 toca o Full ou o Lite dos canais. Custo medido (programa inteiro, % de um núcleo, bloco de 128): cada captura A2 Full
  +4,8 %, A2 Lite +1,1 %.
- **O ecrã**: `stage::UnidadeOutboard` (no `PainelColuna.cpp`), duas, nos 30 % da direita das filas: nome da unidade e ON / OFF, o
  medidor desenhado (o ponteiro é o Drive), o nome da captura (um toque abre o menu: as capturas, «Sem captura», «Escolher um
  ficheiro .nam…»), ‹ › e os botões Drive e Mix. As capturas da lista são as da biblioteca marcadas como de estúdio
  (`biblioteca::eOutboard`: `gear_type` «studio» ou uma pasta «Outboard» / «Estúdio»); sem nenhuma, as da pasta da que lá está.
  Numa janela pequena a unidade arruma-se de outra maneira (os ‹ › ao lado do nome, sem medidor). No Live mode só o ON / OFF responde.
- **Quatro pedais por fila** (`lugaresDaFila` 4; de origem Compressor, Octaver, Overdrive, pedal NAM | EQ, Chorus, Delay, Reverb; o
  Boost e o Tremolo esperam no «+»). Um estado ou preset de antes com mais de quatro numa fila: saem os desligados a mais (primeiro os
  que já não são de origem); os ligados ficam todos, mais estreitos. `BactoneProcessor::filasDeAntes` (só nos testes) repõe as filas
  de seis e esconde o outboard: os testes de até à v1.18 correm assim e os de agora estão no `TesteOutboard.h`.
- **Capturas**: `BactoneTeste --captura … --outboard` carrega duas capturas de exemplo (nomes inventados).
- **Por fazer / por ver**: as alterações que o utilizador fez no artifact do desenho não ficaram gravadas (o artifact estava igual ao
  que lá pus): o ecrã segue a maquete B que ele escolheu. Nunca ouvido com uma captura verdadeira (os testes usam modelos lineares).
  Por ver num PC. O site (capturas, textos, «New in 1.19») e o vídeo foram refeitos com as filas de quatro e o outboard; o vídeo
  ganhou a cena do outboard (98 s). `BactoneTeste --captura … --tira PEDAL` tira um pedal da fila (as de quatro vêm cheias, sem «+»).

## Novidades da v1.18 (28/12/2026)

- **Compressor: o Tom** (o utilizador pediu «melhora outro pedal»; escolhi o Compressor, o único dos pedais sem o botão que os de topo
  têm — Keeley Compressor Plus, Diamond). Medido primeiro com a DI dele: o compressor não escurece o som; com o Sustain a 8 sobe os
  graves 2,5 dB e o chiado 4 dB dos 5 aos 10 kHz em relação aos médios (levanta o que está baixo). `comp_tom` (0 a 10, 5 = neutro, o
  som de sempre amostra a amostra): uma inclinação à saída do pedal, agudos ±8 dB (prateleira a 2,5 kHz) e graves ∓4 dB (a 250 Hz),
  duas `fx::Prateleira` no processador (`compTomAgudos`, `compTomGraves`), só com o pedal ligado. Com a DI dele, um amp limpo e coluna:
  a 10, +2,1 dB na presença e +3,2 dB no ar, −1,9 dB nos graves; a 0, −1,3, −1,5 e +1,8 dB (o amp aperta a diferença).
- **Site: um vídeo com anotações** (pedido do utilizador: «um vídeo para pôr no site, com anotações, que explique como tudo funciona»):
  secção «See how it works in 90 seconds» (`#tour`), 93 s, sem som, 16 passos com destaques e legendas sobre capturas verdadeiras
  (`assets/tour.webm`, `tour.mp4`, `tour-capa.webp`; só carrega ao tocar no play). Feito com uma página que desenha cada fotograma
  (aproximações, destaques, legendas) e o ffmpeg; o separador do YouTube aparece com o ecrã a fingir das capturas.
- **O ícone antigo depois de instalar a 1.17** (queixa do utilizador: «instalei de novo mas o ícone ainda é o velho»): o `Tonedraw.exe`
  da 1.17 tem o ícone novo (conferido: tirei os ícones de dentro do exe do zip do site); o Windows é que guarda os ícones em memória.
  O instalador passa a avisá-lo no fim (`ChangesAssociations=yes` no `tonedraw.iss`). **Por confirmar no PC dele.** Não cobre a
  atualização feita por dentro do programa nem um ícone afixado na barra de tarefas (esse só desafixando e voltando a afixar).
- **Corrigido: o «200 Hz Nudge» não aparecia** na gaveta do Octaver (1.16 e 1.17): entrou na lista dos ajustes do pedal e não na dos
  botões da gaveta (`PedalDesenhado::paramsNaCara`). Os testes só mediam o som. Agora há um teste que abre a gaveta e procura o botão
  (este e o Tom).

## Novidades da v1.17 (28/12/2026)

- **Ícone novo** (o utilizador escolheu-o depois de a 1.16 estar montada e pediu uma versão só para ele: «Lançar com o ícone»): o botão
  de amp de sempre, 7% mais pequeno, sobre um fundo grafite em degradê com duas ondas e o ponteiro âmbar. `distribuir/site/icone.svg`
  sem filtros nem recortes (o JUCE faz dele o ícone do programa; conferido com o `juceaide winicon`), `distribuir/instalador.ico`.

## Novidades da v1.16 (28/12/2026)

- **Auditoria de som** (pedido do utilizador, 27/12/2026: «quero que vejas o que pode ser melhorado no som»), com sinais de teste e a DI dele
  pelo `--processa`. Mediu bem: silêncio à entrada dá silêncio exato à saída em todos os pedais; o gate não mexe na DI (−0,8 dB acima de
  6 kHz só nos momentos mais fracos); os amps NAM na qualidade de origem (2x/4x) têm o aliasing entre −35 e −48 dB nas notas agudas; o
  Overdrive a −109 dB a 3 kHz e −45 dB a 5 kHz; as caudas do reverb ficam densas em 55 a 110 ms sem ressonâncias (a Mola tem cor de
  propósito); o compressor não distorce nos graves; mexer nos botões não faz degraus. Saíram daqui as duas mudanças de baixo.
  (O ficheiro `Qualidade dos modelos.xml` da máquina onde se mede tem de estar em automático: com `fator="1"` os modelos correm a 1x.)
- **Limitador de saída** (`Source/Limitador.h`, `fx::LimitadorSaida`): até à 1.15 a proteção era só um corte suave acima de 0,9; um seno
  1 dB alto de mais saía com distorção a −37 dB, 3 dB acima a −17 dB, e a 5 kHz com aliasing a −30 dB. Agora, antes do corte, o volume
  baixa quando o som se mantém acima do teto (0,89): o nível que conta sobe com 4 ms (um pico de 1 ou 2 ms não chega lá), segura-se 25 ms
  e desce com 250 ms. Medido: senos de 82 Hz a 5 kHz, 6 e 12 dB acima, saem a 0,890 com a distorção abaixo de −144 dB; a DI 6 dB alta de
  mais perde 0,1 dB de volume (os picos continuam no corte, como antes) e 12 dB alta perde 1,9 dB. Abaixo do teto o som sai igual, amostra
  a amostra. Sem atraso. O metrónomo e a backing track entram depois e só passam pelo corte, como antes (não baixam a guitarra).
- **Modelos NAM com menos atraso**: a ida e volta à taxa do modelo (`resample::RoundTrip`) usa um filtro mais curto, plano até 16 kHz e
  com 80 dB fora da banda (era plano até 20 kHz, 100 dB): 18 amostras em vez de 40 a 48 kHz (−0,46 ms) e 20 em vez de 70 a 44,1 kHz
  (−1,1 ms). Medido com três modelos: até 16 kHz o som e o aliasing ficam iguais; entre 18 e 20 kHz perde 0,1 dB. As IR continuam a
  reamostrar-se com o filtro de antes. Com um amp de muito ganho e coluna, o programa junta agora 1,6 ms (eram 2,1).
- **Auto-wah no loop** (pedido do utilizador, 28/12/2026: «o auto wah devia dar para pôr no loop»). Já se podia arrastar para lá, mas levava
  o aviso «MELHOR EM FRENTE» e funcionava mal: a envolvente ouvia o som que vinha do amp, que comprime (a força da palhetada perde-se).
  Agora, no loop, o filtro mexe-se pela guitarra ouvida à entrada da fila (`fx::AutoWah::Ajustes::pelaGuitarra`, a do `ouveGuitarra` do
  bloco) e filtra o som que chega do amp; em frente fica como era. Saiu o aviso (fica no Octaver), a ajuda do pedal diz que serve nos dois
  sítios, e o ecrã de juntar um pedal diz quando o sítio que se queria está cheio («The loop is full: …»; antes só ficava apagado).
  Medido com um «amp» que nivela tudo: no loop abre até 1667 Hz a tocar forte e 490 Hz a tocar fraco; a ouvir só o amp, fraco ainda
  abria até 778 Hz (o pedal acerta o ganho de antes dele, mas devagar).
- **Seis lugares no loop** (o utilizador pediu o Auto-wah e depois o pedal NAM «no loop»: podiam ir, mas a fila do loop vinha cheia de
  origem, com cinco, e nem mostrava o «+»): `BactoneProcessor::lugaresDaFila` dá seis nas duas filas.
- **Octaver: «200 Hz Nudge»** (pedido do utilizador: «um parâmetro que controle os 200 Hz como se fosse um EQ de 1 banda»; escreveu
  «2100hz nudge», tomei por 200): `oct_nudge`, ±12 dB, um sino a 200 Hz (Q 1) à saída do pedal (`fx::Prateleira::prepareSino`), só com
  o pedal ligado; a 0 dB o som sai igual, amostra a amostra. Medido: +6 dB dá +6,00 dB nos 200 Hz e +12 dB mexe 0,16 dB nos 2 kHz.
- **Arpeggiator: o acorde à vista** (pedido do utilizador: «deve dizer o acorde que está a ler, tanto no painel como no pedal em si»): o
  mosaico mostra o nome do acorde por baixo do nome do pedal (como o modelo no pedal NAM) e a linha do painel diz «chord Am7» ou
  «waiting for a chord», enquanto o pedal está ligado.
- **Logótipo novo** (queixa do utilizador, com captura: «no pc tem muito mau aspecto assim como em todo o lado»; escolheu o «design c» de
  quatro): o nome na Bricolage Grotesque (a letra dos títulos do site, peso 760), «tone» claro e «draw» em âmbar, sem o botão no «o»
  nem «GUITAR MODELER». `distribuir/site/logo.svg` e `Source/Logotipo.h` (as mesmas linhas). O ícone novo (o botão de amp de sempre sobre um fundo
  grafite em degradê com duas ondas, ponteiro âmbar) escolheu-o depois e entra no programa na versão a seguir à 1.16.
- **Dicas (tooltips)** (queixa do utilizador, com captura: «estes tooltips estão difíceis de ler»): eram as de origem do JUCE (negrito,
  centradas, fundo meio transparente, por cima dos botões). `look::GuitarLookAndFeel::drawTooltip`/`getTooltipBounds`: fundo opaco com
  contorno, letra normal de 15 px alinhada à esquerda, 340 px de largura, margens, e por baixo do rato (por cima se não couber).
  `BactoneTeste --dica ficheiro.png ["texto"]` desenha uma para se ver.
  **Ligar e desligar** (pedido a seguir: «adiciona uma opção para que estes ajudantes possam ser ligados/desligados»): Options › HELP ›
  **Tooltips** (em português «Dicas ao parar o rato»), ligadas de origem; fica no `Palco.json` (`dicas`). A janela das dicas do editor
  (`BactoneEditor::Dicas`) pergunta ao Palco antes de mostrar cada uma.

## Novidades da v1.15 (27/12/2026): os 100 beta testers

- **Backing tracks: mudar o tom** (27/12/2026, «avança com o que puderes melhorar»; era o que faltava do que se tinha falado para as faixas:
  repetir, abrandar e mudar o tom). Na página, depois da velocidade: **−**, **Tom / Key** (tocar nele volta a zero) e **+**, de −6 a +6 meios-tons,
  à mesma velocidade. `faixa::Leitor::setTom`: o WSOLA anda a velocidade ÷ fator do tom e o acerto de taxa lê a taxa × fator (2^(n/12)); com o
  tom a zero é o caminho de sempre, amostra a amostra. O tom de cada faixa fica em `faixas.json`, na pasta das faixas (só as que não estão a
  zero), e volta quando se escolhe a faixa; tirar a faixa esquece-o. Não é parâmetro do plugin (o YouTube não muda de tom).
- **Corrigido**: em inglês, o botão de pausa das backing tracks dizia «Rest» (a «Pausa» das notas do arpejador vinha primeiro na tabela das
  traduções; o botão passou a usar «Pausar»).

Pedido do utilizador (27/12/2026): «os primeiros 100 beta testers passam a ter para sempre de graça… inscrevem-se por Google… eu preciso
saber se efetivamente usam o programa e dão feedback»; «com o countdown, se registar um, baixa logo um».

- **Site, por convite** (`distribuir/site/beta/`, PHP simples com os dados em ficheiros; prefixo `bt_`; publica-se com o resto do site).
  Até 28/12/2026 a inscrição era com o Google; nesse dia o utilizador pediu «passar a enviar convites: o pessoal mete o e-mail e eu recebo
  o pedido para o convite». O Google saiu de todo (já não é preciso cliente OAuth).
  - `index.php`: os lugares que faltam, como funciona e o **pedido de convite** (email; nome e duas linhas, se quiser; condições aceites;
    armadilha, hora assinada de pelo menos 3 s e 5 pedidos por hora por rede). O pedido fica em `dados/pedidos.php` e o dono recebe um
    aviso por email. Pedir não gasta lugar. Para quem já é tester: o número, o **código** (`TD-XXXX-XXXX-XXXX`), o uso que o programa
    contou, o feedback e «Delete my sign-up». Entra-se pelo link do convite ou com o email e o código de beta.
  - `admin.php`, **a gestão** (entra-se com a password do dono): os pedidos (Convidar, Recusar), os convites por aceitar (Novo link,
    Retirar), convidar um email diretamente, e os testers como antes (uso, feedback, «fica de graça», notas, tirar, CSV, definições).
    «Convidar» faz um link pessoal (`convite.php?c=<32 hex>`; guarda-se só o sha256), tenta mandá-lo por email do servidor e mostra-o uma
    vez, com «Abrir no meu email» (mailto, com o texto) e «Copiar». **O contador desce quando o convite é enviado** (testers + convites
    por aceitar não passam de 100).
  - `convite.php`: quem abre o link aceita as condições e fica tester (número, código). Depois de aceite, o mesmo link é a entrada dela.
  - `setup.php?k=<chave>`: a primeira configuração: a **password do dono** (bcrypt em `dados/config.php`) e o **email que recebe os
    pedidos**. Depois de guardada, a chave deixa de servir; muda-se tudo na gestão. `api.php`: `?a=lugares` (o contador, também na página
    inicial) e o que o programa manda por POST (`liga`, `uso`, `feedback`), como antes.
  - Dados em `beta/dados/` **só no servidor** (`config.php`, `pedidos.php`, `testers.php`, `limites.php`, `sessoes/`, `copias/` de 14 dias),
    fora do git e do envio do site. **Nada de segredos nem de emails no git** (o repositório é público): a password e o email escrevem-se
    na página; a chave da configuração só o dono a tem (no código está o sha256, `BT_SETUP_HASH`).
  - Apagar a inscrição ou tirar um tester apaga também o pedido, o convite e as cópias. Os pedidos sem convite saem ao fim de seis meses.
  - Testes: `bash distribuir/testa-beta.sh` (dados numa pasta temporária, emails em ficheiros; 64 verificações). **Nunca testado no
    servidor**: o `mail()` do alojamento (os avisos e os convites podem ir para o spam; por isso há o «Abrir no meu email»).
  - A revisão de segurança de 27/12 (sessões, limites, dados fora do git, CSV, formulários de fora, ficheiros ilegíveis) continua a valer.
- **Programa** (`Source/Beta.h/.cpp`; só o programa, não o plugin): Options › **Beta tester…** abre a janela onde se cola o código.
  Com ele ligado (`Documentos\Tonedraw\beta.json`), o relógio do Palco conta os minutos aberto e os minutos com guitarra (entrada
  acima de −50 dB em metade do minuto) e manda-os de meia em meia hora, e ao arrancar o que ficou por enviar. O que sai é só o que está
  em `beta::corpoUso`: código, versão, Windows, minutos. Sem código não conta nem envia. A janela também manda feedback e desliga o
  código. Se o site deixar de conhecer o código, para. Dias contados em UTC pelo servidor.
- Por decidir com ele: quantos dias de uso e quanto feedback chegam para «ficar de graça» (a página do dono mostra os números e ele
  marca cada um à mão); contar também o uso no plugin (hoje só o programa conta).

## Novidades da v1.14 (27/12/2026)

- **Sem esquema claro** (pedido do utilizador, 27/12/2026: «elimina a possibilidade de escolha do light skin»): saiu das Options; fica
  sempre o escuro, e um `Palco.json` que dizia «claro» abre no escuro. A paleta `claro` continua no código (as capturas e os testes usam-na).
- **Afinador de cima**: afinado, mostra só uma bolinha verde (pedido do utilizador; antes escrevia «IN TUNE»).

- **Cores novas no Grafite** (queixa do utilizador, 26/12/2026: «muito mono… aborrecido e às vezes difícil de ler»; escolheu a alternativa B de
  quatro): o fundo um degrau abaixo e os painéis um acima, as letras mais claras (`tx` e4e8ed, `mut` bcc4cd), e os pedais ligados tingidos com a
  cor da família (`ambiente::Cores::familia`: 30 % da `corDaCategoria` no mosaico, escurecido até o texto branco ter contraste 4,5; o contorno e a
  tira nessa cor; o ícone e o ON a branco). O Grafite claro e o Live mode ficam como estavam.

- **Separador BACKING TRACKS** (F3; pedido do utilizador, 26/12/2026: «põe também backing tracks… meter para lá as músicas dele e treinar com elas
  e fazer a mistura da mesma maneira que faz com o YouTube»). Há sempre (não precisa do YouTube nem do Windows).
  - `Source/Faixa.h/.cpp`: `faixa::le()` lê um WAV, AIFF, FLAC, OGG ou MP3 inteiro para a memória (até 15 minutos; o MP3 com o leitor do JUCE,
    `JUCE_USE_MP3AUDIOFORMAT=1`) e `faixa::Leitor` toca-o no processador, somado à saída depois do limitador (como o metrónomo: não se grava nem
    passa pelo amp), com o volume da Track (`track_vol`, ganho = (v/100)²). Acerta a taxa do ficheiro à da placa (Hermite de 4 pontos).
  - Abrandar sem mudar o tom (75 % e 50 %): WSOLA escrito de raiz (janelas de 40 ms a metade, procura de ±12 ms pela maior parecença com a
    continuação da janela anterior). À velocidade normal sai o ficheiro tal e qual. O A–B e os saltos saem cruzados em 20 ms pela mesma via.
  - `Source/PaginaFaixas.cpp` (`stage::PaginaFaixas`): a lista da pasta `Backing tracks` (ao lado das do NAM e das IR), «+ Add tracks» (ou
    arrastar ficheiros), a onda com o bocado A–B e a posição (tocar salta), Play, A–B, velocidade e «Remove from list» (apaga da pasta).
  - O misturador de baixo manda na faixa ou no YouTube, o último em que se mexeu (`fonteFicheiro`); os parâmetros de sempre (`track_toca`,
    `track_repete`, `track_vel`, `track_vol`) servem aos dois, com o MIDI learn. Sem YouTube (Mac, Linux) o misturador passa a aparecer.
  - Medido: um tom de 440 Hz a 44,1 kHz sai a 440,0 Hz e −9,03 dB (o esperado) a 48 kHz; a 50 %, 440,0 Hz e a posição a metade.

## Novidades da v1.13 (26/12/2026)

- **Tremolo Fotocélula sem ganho a mais**: a lâmpada acende de 55 a 95 % da onda (era de 30 a 70 %) e a célula abre em 50 ms (eram 90). Ficava
  fechada tempo a mais e compensava-se com +3,5 dB, que punha os picos acima dos do Normal e acendia o limitador. Agora fica a menos de 1 dB do
  Normal de 3 a 5 Hz sem ganho nenhum (com a DI: −1,0 dB contra −0,7 do Normal; picos 0,79 contra 0,89).
- **Slicer: metade da compensação de volume** (o expoente passou de −0,45 para −0,225, teto 2): desde a v1.12 o ataque de cada nota cai sempre num
  passo que soa, e saía +2,7 dB (Alternado) a +5,4 dB (Pulsos) acima do som sem o pedal; agora +1,4 a +2,7 dB, e a média fica 0 a 3,3 dB abaixo.
- **EQ paramétrico: segundo sino de médios** (`peq_mid2_freq` 300 Hz a 8 kHz, de origem 2 kHz; `peq_mid2_gain` ±15 dB; `peq_mid2_q`): o 6.º
  filtro do `fx::ParametricEq`; a 0 dB é o som de sempre, amostra a amostra. A curva conta com ele.
- **Gavetas com muitos botões**: se os botões não chegam aos 44 px e a coluna da esquerda só tem o nome (o EQ paramétrico, com doze), a gaveta
  deixa de ter coluna: o nome por cima e os botões a toda a largura (`semColuna`). Nomes mais curtos em inglês («Low freq», «Mid Q»…).
- **O teste do tamanho dos botões cobre as 16 gavetas de pedais** (antes cinco), e o Reverb no pior caso (Mola com 2.º modo, nove botões).
- **Textos de ajuda revistos**: as descrições do Compressor, Chorus, Tremolo, Slicer, Delay, Reverb, Looper, EQ e Univibe (no «?» e no ecrã de
  juntar um pedal) falam dos modos e botões da 1.12; o EQ dizia «5 ou 10 bandas, ±12 dB» (são 7 a ±15 dB, ou 10 a ±12); o Slicer dizia que o
  volume médio ficava o mesmo e que só a primeira palhetada depois de uma pausa recomeçava; a Cor do Chorus dizia «só no Largo».
- **Peso no processador medido** (`--perfil`, bloco de 256 a 48 kHz = 5333 µs; sem modelo NAM): sem pedais 28 µs; o mais caro é o Octaver
  (+141 µs, 2,6 %), depois o Reverb com dois modos (+85 a +98 µs), a Mola (+72 µs) e o Univibe (+53 a +66 µs); todos os pedais ligados, 559 µs
  (10,5 % de um núcleo). Nada a cortar: o que pesa é o modelo NAM.
- **1.12 contra 1.11, som com som** (a DI, modelo limpo + IR, cada pedal ligado sozinho, depois dos primeiros 0,5 s): iguais amostra a amostra no
  Compressor, Overdrive, Octaver, Chorus Clássico, Tremolo, Reverb, Phaser, Auto-wah, Boost, Univibe (Suave), EQ gráfico e paramétrico sem
  pedais, Synth e Arpeggiator; o Chorus Largo difere a −136 dB (arredondamento); o Delay só no eco do arranque. O Slicer muda de propósito.

## Novidades da v1.12 (26/12/2026)

- **Univibe com o circuito medido** (`univibe_modelo`: Original, o de origem, ou Suave, o de antes; `fx::Univibe::medido`): os quatro andares com os
  condensadores, os ganhos e as fotorresistências medidos num pedal verdadeiro (Darabundit, Wedelich e Bischoff, DAFx 2019). Em repouso os andares ficam em
  26, 3,7, 1150 e 139 Hz (310 vezes entre eles; antes 29) e cada um varre 4,6 oitavas; cada andar é uma prateleira de agudos que varre. Com a DI o som
  mexe-se 4,2 dB (antes 3,7). Trocar de circuito a tocar cruza os dois em 30 ms. Um patch de antes com o Univibe ligado fica no Suave.
- **Looper** (`loop::Looper`): em **estéreo** (grava o meio e o lado: um loop com Chorus fica largo), até **2 minutos** (antes 60 s), **Snap to bar**
  (`loop_quant`: a primeira gravação fica com um número inteiro de compassos do andamento do TAP ou do metrónomo; fechada cedo continua a gravar até lá,
  fechada tarde corta; mais curta do que um compasso fica em tempos) e **refazer** (o botão de desfazer, carregado outra vez, repõe a camada).
- **Delay com tipos** (`delay_tipo`): **Fita** (a de sempre, de origem), **Analógico** (sem as oscilações da fita; as repetições escurecem com o Tempo,
  `fx::Delay::corteAnalogico`: 3,3 kHz aos 300 ms, 1,7 kHz aos 600 ms; o botão Fita fica a ser a saturação), **Digital** (limpo com qualquer Fita) e
  **Reverso** (`fx::DelayReverso`: duas cabeças a ler para trás com janelas que somam 1; a guitarra entra só na máquina do tipo escolhido e a outra acaba a
  cauda). A linha de atraso passou de 2 para **4 s** e a Sincronia ganhou **1 compasso**.
- **Chorus Analógico** (`chorus_modo` = 2; no `fx::ChorusLargo`): uma voz por lado, como nos pedais de linha de baldes — o atraso anda em triângulo à
  volta dos 2,9 ms (±0,5 a ±1,6 ms com a Profundidade; com a Cor, 1,3 vezes), um lado ao contrário do outro, mais escuras. Trocar entre o Largo e o Analógico cruza os dois.
- **Compressor: a Razão** (`comp_ratio`: Auto, 4:1, 8:1, 12:1, 20:1). Auto é o de sempre (a razão sobe com o Sustain, de 2:1 a 10:1); com a razão
  fixa o Sustain só desce o limiar e a compensação de volume acompanha. Trocar a tocar desliza em 50 ms. (O medidor da redução já existia.)
- **Reverb: dois modos ao mesmo tempo** (`reverb_mode2`, de origem Nenhum = o de sempre; `reverb_bal`, o Equilíbrio, que só aparece com um 2.º
  modo): um segundo `fx::ReverbAlgoritmico` com a mesma entrada e o mesmo Tamanho; os dois somam pela potência (a meio, 0,707 cada); entra e sai
  em rampa de 50 ms. O Tom, o Ducking e a Largura valem para a soma. Gasta o dobro no reverb.
- **EQ gráfico: as 10 bandas** (`geq_dez`, o botão «10 bandas» na gaveta): as 10 de 2/3 de oitava (100 Hz a 6,3 kHz, ±12 dB) já existiam no
  processador mas o programa estava preso às 7 (`eqModo()` devolvia sempre 2). Interruptor novo em vez do `geq_bands`, para os estados de antes
  ficarem nas 7. Cada modo guarda os seus faders; o pedal desenhado mostra sempre as 7 (esbatidas com as 10 ligadas; tocar nelas volta às 7).
- **Sem Pitch** (pedido do utilizador, 25/12/2026: «remove o pitch, elimina esse pedal»): saiu como o Fuzz e o Flanger (`pitchDisponivel`). Não
  aparece nas filas nem nos menus, não tem tecla, não processa; um preset antigo com ele ligado abre e soa sem ele. O código fica e os testes
  continuam a conferi-lo. (O Ataque que se lhe tinha juntado nesta leva foi tirado antes de sair.)
- **Slicer: cada palhetada recomeça o padrão** (com o «Recomeça ao tocar», que já vem ligado; antes só recomeçava depois de 0,3 s de pausa): o
  nível da guitarra a saltar para mais de 1,6 vezes o que vinha a soar (seguido com 60 ms de descida), com 80 ms de intervalo mínimo. Medido com a DI: antes, 4 de 10 notas da
  frase ficavam sem ataque (caíam num passo calado); agora ouvem-se as 10. Preso ao compasso da DAW ou do metrónomo não recomeça, como antes.
- **Slicer: a Duração** (`slicer_duty`, 10 a 100 %): quanto de cada passo soa; a 100 % é o de sempre. Não compensa o volume (a primeira versão compensava e os cortes curtos batiam no limitador).
- **Lista do amp: «Só as melhores capturas»** (opção 16 do menu dos modelos, só aparece se algum modelo tiver nota): ficam as ótimas e as boas (ESR
  abaixo de 0,035) e o modelo que está a tocar; diz quantos ficaram escondidos. Guarda-se num ficheiro vazio `.so-melhores` na pasta dos modelos.
  A procura continua a achar todos.
- **Reverb com mais dois modos** (`reverb_mode` 6 e 7; oito ao todo): **Catedral** (o Hall com as linhas 1,25 vezes mais compridas, T60 de 3 a 12 s, os
  agudos a 10 % do T60 (mais curtos do que os do Hall) e o dobro da modulação) e **Cortada** («gated»: as 16 tomadas com a mesma força durante 0,1 a 0,5 s — o Tamanho —, alisadas
  pelas linhas curtas da Sala com T60 de 0,18 s). Os dois ao volume do Hall (ruído, Tamanho a meio). A Mola já era por dispersão (64 passa-tudo).
- **Tremolo com mais dois modos** (`trem_modo`): **Válvulas** (o tremolo de polarização dos amps: distorção de cruzamento com o volume em baixo e os picos
  arredondados em cima) e **Fotocélula** (a lâmpada só acende de 30 a 70 % da onda; a fotorresistência fecha em 5 ms e abre em 90 ms: corta seco e volta
  devagar; com o acerto de volume medido).
- **Slicer com doze padrões** (antes seis): Pares, Tresillo, Contratempo, Pares fora, Corrida e Quebrado; a lista vê-se toda na gaveta.
- O Auto-wah ficou como estava (o utilizador gostou dele); o passa-alto obrigava a refazer o acerto de volume dos outros tipos.
- Testes: `BactoneTeste --tamanhos` diz quanto ocupa cada objeto grande; a pilha dos testes passou a 64 MB no Windows e no Mac.
- **O separador LIBRARY saiu** (pedido do utilizador; `StageView::bibliotecaDisponivel`, o código ficou): ficam o RIG e o YOUTUBE. Os modelos e as IR
  escolhem-se nas caixas do amp e da coluna; os patches são os oito de baixo.
- **Afinador de cima só com as setas** (pedido do utilizador): os cents saíram; afinado, continua a dizer «IN TUNE».

## Novidades da v1.11

- **O ecrã de juntar um pedal** (`EcraPedais`; pedido do utilizador, que escolheu este entre quatro desenhos): o «+» de uma fila já não abre uma lista. À esquerda
  os pedais por famílias (os que já estão na cadeia, apagados: tocar neles oferece «Abrir»), à direita o que o escolhido faz, os botões principais dele a
  funcionar e onde entra (em frente ou no loop, só onde pode e há lugar). Dois toques, ou Enter, juntam-no; Esc fecha. O pedal entra desligado, como antes.
- **Chorus largo** (`chorus_modo`: Largo, o de origem, ou Clássico, o de antes; `fx::ChorusLargo`): quatro vozes, duas de cada lado, a desafinar ao contrário uma da
  outra, com os graves ao meio e os lados reforçados. A Profundidade é em cents: com a volta depressa a nota não abana mais. Mudar de modo a tocar não estala
  (o que entra enche primeiro as linhas de atraso).
- **Phaser e Univibe em estéreo**, no loop: a Largura (`phaser_largura`, `univibe_largura`, de origem 50 %) desencontra as voltas da esquerda e da direita, até
  meia volta. A 0 são o que eram, e já não somam em mono o que vem de trás (antes, a seguir ao Chorus, tiravam-lhe o estéreo). Em frente do amp são mono.
- **A Cor** dos três (`chorus_cor`, só no Largo, `phaser_cor` e `univibe_cor`; de origem 50 %; a 0, limpos). Phaser: satura, varre mais longe em triângulo e o som
  direto sai depois da realimentação, como nos clássicos (a ressonância levanta os picos sem encher os vales): com a DI, o som mexe-se 6,2 dB em vez de 5,2 (7,4 no
  máximo). Univibe: a entrada satura para um lado (harmónicos pares), a lâmpada varre mais fundo e o volume pulsa com ela (4,1 dB em vez de 3,7; 4,8 no máximo).
  Chorus: as vozes desafinam mais, saturam, escurecem, voltam um pouco para trás e vagueiam (2,3 dB; o Clássico 1,4).
- Um patch de antes com o Phaser ou o Univibe ligado abre com a Largura e a Cor a 0, e com o Chorus ligado no Clássico; com o pedal desligado, com os de origem.
- O Chorus já não deita fora o estéreo que lhe chega (de um Phaser aberto, do Slicer em estéreo ou do Tremolo Harmónico).

## Novidades da v1.10

- **O TAP manda em todos os efeitos com tempo** (pedido do utilizador, 24/12/2026). «Livre» passou a **Do TAP** («From tap»): um ciclo, ou uma repetição do
  delay, por batida; o TAP escreve-a no botão Velocidade ou Tempo, que se pode afinar a seguir. As divisões (Delay, Tremolo, Chorus — novo, `chorus_sync`
  —, Phaser e Univibe) contam a partir do mesmo TAP, e veem-se todas em botões. Rodar a velocidade à mão ou por MIDI tira a divisão; com uma
  divisão, o botão fica esbatido. Antes, o TAP só mexia no Delay e em quem já tivesse divisão.
- **As mesmas divisões em todos**: 4, 2 e 1 compassos, 1/2, 1/4 e 1/8 (com pontuada e tercina) e 1/16; o Delay fica sem os compassos, que não cabem nos 2 s
  dele. Os números guardados são os de antes, com as novas no fim (`BactoneProcessor::getOrdemSync` dá a ordem de as mostrar, que o MIDI também segue).
- O último TAP mantém-se até outro, mude-se de patch ou ligue-se e desligue-se o arpejador (que antes o esquecia para todos); rodar o BPM do metrónomo vale como
  um TAP (`tapFixo`). Fica também escrito em `met_bpm`, por onde se começa enquanto não se bate nenhum. O mosaico TAP mostra sempre o andamento que os
  efeitos seguem, e aprende um pedal MIDI (`tap_btn`, botão direito).
- Chorus a tempo: a voz da direita anda a metade da velocidade (também cai no compasso) em vez de 1,13 vezes.

## Novidades da v1.09

- **A track do YouTube com repetição e velocidade** (pedido do utilizador, 24/12/2026). No misturador, o **A–B** repete um bocado com um botão só: um toque marca o
  princípio, outro o fim (e volta logo atrás), outro tira. A velocidade vai a 100, 75 e 50 %, sem mudar o tom. Os dois aprendem MIDI (`track_repete`,
  `track_vel`), funcionam do RIG e no Live mode, e os patches não lhes mexem. Uma linha por baixo do nome mostra onde vai a track e o bocado marcado.
  Quem salta é a própria página (`guardaNaPagina`, em `Source/PaginaYoutube.cpp`), para ser certo com o separador escondido; noutro vídeo o bocado
  esquece-se, e nos anúncios não se mexe. Testes: `--youtube-aba` e `node Testes/youtube.js` (com um som a tocar).
- **A zona certa nos medidores** (24/12/2026; o utilizador perguntou onde devem bater os máximos): de −12 a −6 dB, marcada a verde no IN e no OUT
  (`MedidorVertical::zonaDe`/`zonaAte`). O número em cima fica verde com o pico lá dentro, amarelo acima de −6 e vermelho acima de −3; a barra, que
  passava a amarelo aos −12, só passa aos −6. `--niveis IN OUT` nas capturas.
- **Afinador com setas** (pedido do utilizador, 24/12/2026: «tighten e loosen no afinador para umas setinhas elegantes»): em vez de «aperta» e «alivia», setas finas
  do lado em que se está, a apontar para a nota certa: uma até 10 cents, duas até 25, três daí para cima. No mosaico e no ecrã inteiro (onde
  substituem os triângulos cheios). `--captura … --afinador --cents N [--so-mosaico]` mostra-as.

## Novidades da v1.08

- **Compressor melhorado** (pedido do utilizador, 23/12/2026: «melhora um pedal»; escolhido pelas medidas, `BactoneTeste --compressor-medidas`):
  - **Não distorce as cordas graves.** O detetor segura o pico durante meia onda da corda mais grave (8,5 ms, até ao si das 7 cordas). Antes
    seguia cada amostra e o ganho tremia dentro da onda: −41 dB de distorção a 62 Hz e −32 dB com a libertação a 40 ms; agora −119 dB. A
    quantidade de compressão e o ataque da palheta ficam como eram (limiar +7 dB e ataque 1,6 vezes mais lento por dentro, medido com guitarra).
  - **O Sustain já não baixa o som.** A compensação era metade da redução máxima: com uma guitarra forte e o Sustain a 10, ligar o pedal
    baixava até 14 dB. Agora compensa tudo, para uma guitarra normal. O Nível dos patches de antes acerta-se sozinho, uma vez, para soarem com o
    mesmo volume (`PresetManager::compressorDaV108`).
  - **Igualar volume**, como no Overdrive e no pedal NAM: acerta o Nível à tua guitarra.
  - Na gaveta: uma barra com quanto está a comprimir e o botão **Filtro**, que existe desde a v0.98 e não se via.
- **O separador YOUTUBE, com um misturador** (pedido do utilizador, 23/12/2026; `Source/PaginaYoutube.h`): o próprio site do YouTube dentro do Tonedraw,
  para tocar por cima de uma backing track. Alterna-se com o RIG (o separador, ou a tecla **F2**) e a música continua; um ponto verde no separador
  diz que está a tocar. Na barra de baixo, o play, o nome e dois volumes: **Guitar** (é o próprio Output) e **Track** (o do leitor do YouTube; mexido
  na página, o misturador vai atrás). O play e os volumes aprendem MIDI (botão direito); os patches não lhes mexem. Só no Windows, com o WebView2 da
  Microsoft (já vem no Windows 11 e nos 10 atualizados); até se abrir o separador não gasta nada. O som da track sai pelo Windows, não pelo
  motor do Tonedraw: não fica nas gravações, e com ASIO é a placa que tem de juntar os dois. Testes: `--youtube-aba`, `node Testes/youtube.js` e, com a
  página verdadeira num Windows do GitHub, o fluxo «YouTube».
- **Pitch e oitava acima do Octaver com acordes menores** (24/12/2026). O motor dos acordes salta para onde o som se repete, e num acorde menor as notas só
  se repetem juntas ao fim de ~90 ms (ele procura até 35): Lá e Ré menores saíam com o lixo a −5 a −8 dB. Agora, 70 ms depois do ataque, um segundo
  motor (`VozDoAcorde`, vocoder de fase por picos) toca a parte sustentada: −17 a −28 dB nos menores, no Sol e no Lá com sétima. O ataque continua a ser
  do primeiro, com a mesma rapidez, e as notas soltas nunca passam para o segundo (soam iguais e não gastam mais). A análise faz-se em três partes
  para não pesar toda no mesmo bloco.
- **Phaser e Univibe a tempo** (`phaser_sync`, `univibe_sync`): um ciclo por figura, de 1/8 a 4 compassos, com o andamento do Tap, da DAW ou do
  metrónomo, como o Tremolo, o Delay e o Slicer. De origem em Livre: os patches soam como soavam.
- **Slicer que começa contigo**. O padrão andava sempre sozinho: depois de uma pausa, a primeira palhetada caía muitas vezes num passo calado e não se
  ouvia. Agora recomeça o padrão (depois de 0,3 s de guitarra calada), e com a DAW a tocar ou o metrónomo ligado fica preso ao compasso (antes só usava o
  andamento). Botão novo **Recomeça ao tocar** (`slicer_ao_tocar`, ligado de origem): desligado, o padrão anda seguido, como antes.
- **Sintetizador (Dente de serra e Pad) que segue a guitarra**. Numa nota nova tocava a anterior durante ~37 ms e só depois a certa (45 ms), e com a DI
  de referência calava-se até 0,4 s. Agora, a seguir a uma palhetada, analisa só o som que veio depois dela, com uma janela que cresce: a nota certa
  chega em ~25 ms (15 nas agudas), a errada quase não se ouve, e o maior silêncio é de 60 ms. Num acorde toca o baixo em vez de se calar.
- **Auto-wah igual com qualquer guitarra**. O filtro abria pelo nível em absoluto: com uma guitarra 12 dB mais forte (ou um boost antes) ficava preso
  no topo (0,6 oitavas de «uá» por nota em vez de 1,6), e com uma mais fraca abria pouco (1,2). Agora o programa aprende, à entrada da fila e em qualquer patch, a força com que se toca (depressa nos
  primeiros 4 s de som, devagar depois, para uma parte tocada baixinho continuar a abrir menos) e o «uá» é o mesmo de −12 a +12 dB. O ganho dos pedais que estejam antes (um boost de um patch para o outro) acerta-se à parte, em 0,2 s. A Sensibilidade vai de
  1/4 a 4 vezes (era de 1/10 a 10, e acima do meio o filtro ficava aberto): um patch com ela fora do 5 pode soar um pouco diferente.
- **Pitch e oitava acima do Octaver com acordes**. O motor seguia uma nota e saltava um período dela; num acorde aberto o que saía fora das notas
  certas era tanto como as próprias notas (−9 a +4 dB). O novo (`fx::LeituraAcordes`, WSOLA) salta onde o som mais se repete e escolhe o salto mais curto
  que sirva: os acordes ficam 26 a 44 dB acima do lixo, as notas soltas como estavam (45 dB). Atraso médio da voz: 6 a 14 ms numa nota, 9 a 24 ms num
  acorde (mais a descer). Os ataques chegam em 2 a 7 ms (a −12, 6 em vez de 12; a oitava acima, 7), e sem o buraco que havia logo a seguir a eles. Mudar de intervalo a tocar já não estala (a velocidade desliza). A oitava **abaixo** do Octaver continua a ser de uma nota de cada vez.
- **Shimmer que se ouve** (queixa do utilizador, 23/12/2026: «estava muito, muito fraquinho»). A oitava só nascia da cauda a voltar à entrada e ao
  fim de 1 s estava 20 dB abaixo da nota. Agora a guitarra entra no reverb também uma oitava acima, e só depois a cauda continua a subir: fica a uns 5 a
  13 dB da nota, conforme o tamanho, sem disparar nem encher de agudos. Botão novo **Shimmer** (`reverb_oitava`, de origem 65; só nesse modo): a 0 é um
  Hall, e o volume é o mesmo em qualquer posição (`BactoneTeste --mede-shimmer`).
- **Tremolo sem baixar o som**: ligá-lo tirava 2 dB a meio e 3,5 dB no máximo; agora compensa-se (`Tremolo::compensacao`). Um patch com o tremolo
  ligado fica essa diferença mais alto.
- **Arpejador: Som, Tom e Ataques** à vista na gaveta (o mesmo defeito do Reverb: só o «Todos os ajustes ›» os mostrava).
- **Volume dos patches com a tua guitarra**: a janela mede com a guitarra do Tonedraw, com a última DI do «Gravar DI» ou com um ficheiro à escolha
  (6 s representativos, ao nível a que foram gravados; fica guardado no Palco.json).
- **Medir os pedais todos** (`BactoneTeste --mede-pedais [PEDAL...] [parametro=valor...]`): o volume ao ligar com três forças de guitarra, a distorção, o
  ruído, e quanto muda o som cada botão. Foi o que mostrou o Shimmer e o Tremolo; os outros estão bem.
- **Alterações por gravar no patch**: quando o som deixa de ser o do patch que toca (um botão, um modelo, uma IR, a ordem dos pedais), o quadrado
  dele mostra «Gravar»: um toque grava por cima, e «Desfazer» fica 6 segundos. No Live mode é só um ponto laranja, para nada se gravar sem querer.
- **Um patch chamado por MIDI** acende agora o quadrado certo (antes ficava aceso o anterior).
- **Botões que não se viam** (pedido do utilizador, 23/12/2026: «põe à vista»): Tom, Ducking e Largura do Reverb (e a Tensão, quando o modo é a
  Mola), Modo do Tremolo (Normal, Panorâmico, Harmónico) e Graves do Boost. Existem desde as v0.95 a v0.97, mas só estavam no «Todos os ajustes ›»,
  que saiu.
- **O quadrado do pedal NAM** diz «NAM Pedal» em cima, ao lado do ícone, e em baixo o nome do modelo (pedido do utilizador, 23/12/2026); os
  nomes compridos passam a duas linhas.

## Novidades da v1.07

- **Volume dos patches** (Opções, ou o botão direito num patch): mede cada patch como se ouve, com os pedais, o amp, a coluna e os
  efeitos, e mostra quais estão altos e baixos. «Igualar» acerta o Master deles pelo do meio (nos três canais por igual); um toque numa
  linha deixa esse patch como está, por exemplo um solo mais alto; «Repor» desfaz, menos nos patches gravados entretanto. A medida
  (`Source/VolumePatches.*`) corre noutro processador, sem placa de som, com a guitarra do `VolumeNam.h`: cerca de meio segundo por patch.
- **Lista das IR igual à dos amps**: sem a barra da esquerda nem os botões IR | SEM IR; por cima da lista, um botão por formato (1x12, 2x12,
  4x12...), as favoritas e as últimas usadas. A procura também encontra pela pasta. Tirar a IR do canal está em MAIS OPÇÕES.
- **O nome certo**: ao chamar um patch, o Live mode mostra o nome dele (antes ficava o do preset de antes), com «•» quando se mexe no som
  (`getSomAtual`).

## Novidades da v1.06

- **Pedal NAM** (pedido do utilizador, 23/12/2026: «adiciona um pedal novo para correr NAM pedals e deixa o overdrive nativo»): a
  captura NAM deixou de ser um modo do Overdrive e passou a pedal próprio (`PEDAL NAM`, parâmetros `nam_*`), a seguir a ele. A gaveta tem
  a caixa do modelo como a do amp (tocar abre a lista só com os pedais, ‹ › passam ao anterior e ao seguinte), Igualar volume e quatro
  botões: Drive, Tom, Nível e Misturar. O motor é o mesmo (`fx::Overdrive` no modo captura): comparado com a v1.05, com o gate
  desligado, o som é igual amostra a amostra. Os dois pedais podem tocar ao mesmo tempo.
- **Os patches, presets e estados de antes** com a captura no Overdrive abrem com o pedal NAM ligado, no mesmo sítio e com os mesmos
  valores (`PresetManager::pedalNamDeAntes`). O Corte de agudos, o Brilho e os Médios só aparecem na gaveta se o patch os usava. O tom
  à parte só passa se era o Inclinação; dois andares em série ficam no Overdrive, em paralelo não passam.
- **Overdrive arrumado**: o Modo e os Díodos são dois menus com os nomes inteiros, as Receitas e o Igualar volume ficam por baixo, e o
  ruído é uma nota ao lado do ON.
- **Seis lugares na fila da frente** (`lugaresDaFila`): com o pedal NAM a fila de origem tem cinco, e o «+» continua à vista.
- **Medidores dos lados mais largos**, com margem por dentro (pedido do utilizador, 23/12/2026).
- **Modo escuro um degrau mais claro** (pedido do utilizador, 23/12/2026: «clareia um bocado tudo»).

## Novidades da v1.05

- **Patches imediatos** (pedido do utilizador, 22/12/2026): os modelos NAM e as IR dos 8 patches ficam lidos e preparados em memória
  por uma thread com pouca prioridade (`patches::Prontos`, em `Source/PatchesProntos.cpp`; só no programa, não no plugin). Chamar um
  patch leva-os e ela faz outros. E o que ainda não estiver pronto lê-se antes de mexer no som: os pedais, o amp e a coluna mudam
  juntos (até aqui os pedais mudavam logo e o amp só depois). Medido em Linux com seis modelos livres, três canais: de 107 a 185 ms
  para cerca de 2,5 ms por troca; os seis modelos prontos ocupam 16 MB.
- **O Output é o volume geral** (queixa do utilizador, 23/12/2026: «rodas um e roda o outro junto»): era o mesmo parâmetro que o
  Master do canal. Agora é o `saida`, à parte: vale para os três canais, para o loop, o arpejo e o metrónomo, entra antes do limitador,
  e nem os patches nem os presets lhe mexem. Sem mexer nele (0 dB) o som é o de sempre.
- **A coluna desliga-se sozinha num modelo que já a traz** (pedido do utilizador, 23/12/2026): o cartão aparece em OFF e o botão
  liga-a na mesma, só nesse canal (`irForcada0` a `2`, no estado e nos patches). Outro modelo no canal volta ao normal. Escolher uma
  IR também a liga, e já não marca o modelo como «precisa de cabine».
- **Lista dos modelos NAM mais limpa** (pedidos do utilizador, 23/12/2026): saíram a barra da esquerda e os botões MODELO NAM e SEM
  AMP; os Favoritos e os Últimos usados são botões ao lado dos filtros. MAIS OPÇÕES ficou curto e por grupos (o amp, juntar modelos,
  nos três canais), sem repetir a lista; é lá que se tira o amp («Sem modelo»).
- **A captura do Overdrive escolhe-se na mesma lista**, só com os pedais, com procura e favoritos (era um menu com centenas de linhas).
- **Menus redesenhados** (pedido do utilizador, 23/12/2026: «devem ser melhorados e muito»; `AspetoDosMenus`): texto maior e alinhado
  com os títulos, os títulos colados ao seu grupo, a linha escolhida pintada com um visto à direita e interruptores no que se liga e
  desliga (`interruptor`). Os do botão direito e mais seis, que saíam com o aspeto do JUCE, usam o mesmo (`aspetoDosMenus`).
- **Os pedais notam-se mais** (pedido do utilizador, 23/12/2026: «tanto desligados como ligados», com a cor de sempre): os desligados
  são uma caixa cheia com contorno (eram só um contorno sobre o fundo), os ligados bem mais claros, e o ícone, o nome e a tira maiores.
- **Esquema claro mais escuro e com mais contraste** (queixa do utilizador, 23/12/2026): três níveis separados, o fundo cinzento, os
  painéis mais claros e os botões e pedais ligados quase brancos. Nos dois esquemas, os botões ficam um tom acima do painel.
- **Os nomes sem marcas valem também para quem atualiza pelo programa**: vinham só com o instalador, e o atualizador não traz a pasta
  dos modelos. Agora vão dentro do programa (`Source/NomesDeOrigem.txt`, feito por `distribuir/modelos-livres.py --nomes`).
- **A placa de som que se desliga e volta** (pedido do utilizador, 22/12/2026; só no programa): quando a placa desaparece, o JUCE abria
  sozinho a placa do PC (o microfone para as colunas do portátil, que apita) e nunca mais voltava à outra. Agora cala-se, um aviso
  vermelho diz qual foi («Escolher outra» abre as definições) e, quando ela volta, reabre-a com a mesma configuração. Conta também como
  desligada a que está aberta mas deixou de pedir som há 2,5 s (ASIO sem cabo, ou o PC que adormeceu). Um ASIO não diz se está ligado:
  tenta-se quando o Windows mostra uma placa nova e de 10 em 10 s. O mesmo se a placa escolhida não estiver ligada ao abrir o programa.
  `guarda::Placa`, em `Source/GuardaPalco.cpp`.
- **Os controladores MIDI voltam**: um que se soltasse ficava mudo até reiniciar o programa (o JUCE julgava-o ainda aberto).
- **O estado guarda-se a tocar**: de 5 em 5 s, se alguma coisa mudou (antes só ao fechar). Se faltar a luz, o programa abre como
  estava, também em Live mode. `guarda::Estado`.
- **O loop não se perde** quando a placa volta com a mesma taxa: fica parado, e o botão toca-o.
- **Menos 0,4 ms de atraso com muitas IR** (medido com a 2x12 que vem no programa, 18 amostras a 48 kHz): o quase silêncio antes do
  som sai todo; até aqui saía só uma parte, que mudava com o volume da IR. Mesmo volume e mesmo som.
- `BactoneTeste --guarda` corre só os testes da placa, com placas falsas; `--captura ... --placa 1` mostra o aviso. `--patches`: os dos
  patches, da coluna, do Output e da lista. `--captura ... --lista-nam [--menu-amp | --menu-linha]` mostra a lista e os menus.

## Novidades da v1.04

- **Coluna em cima, ao lado do amp** (escolha do utilizador, 22/12/2026: «a 4 mas pode ser maior a coluna»): um cartão com a coluna
  desenhada à altura toda (1, 2 ou 4 altifalantes, pelo nome da IR), o ON / OFF, o nome da IR do canal que toca e ‹ ›
  (`CartaoColuna`, em `Source/PainelColuna.cpp`). Um toque no cartão abre as opções na gaveta, como num pedal: os três canais com a
  coluna de cada um, Escolher IR, Importar IR, Sem IR e Por canal; outro toque, ou abrir um pedal, volta ao que lá estava. No Live
  mode só o ON / OFF responde.
- **Pedais mais largos**: sem a coluna ao lado, as duas filas têm a largura toda da janela, com cinco lugares por fila (o «+» ocupa um).
- **Modelos NAM mais leves** (pedido do utilizador, 22/12/2026: «Avança com o CPU»): as contas dos WaveNet (A2 Full e Lite, e os A1)
  estão escritas à mão em `Source/NamWaveNetRapido.cpp`, com SSE2 no motor normal e AVX2 na DLL, em vez do Eigen. O som é o mesmo:
  comparado com o código de origem em 634 modelos livres (Full e Lite, em Linux), a diferença maior é de -108 dB. Em Linux, sem AVX2, blocos de 64,
  o programa inteiro: um amp A2 Full passa de cerca de 6,6 para 4,5 % de um núcleo, com um A2 na captura do Overdrive de 13 para 8,5 %,
  um A2 Lite de 2,3 para 1,4 a 1,8 %. Só o motor: um A1 Standard de 23 para 5 %.
  No Windows do GitHub, a 1x com blocos de 64, sem AVX2: A2 Full de 8,9 para 6,1 %, A2 Lite de 2,4 para 1,5 % e A1 Standard de 14,8
  para 7,4 % (medidos na mesma execução). Com AVX2: A2 Full 3,3 %, A2 Lite 0,9 %, A1 Standard 3,4 %, A1 Nano 0,7 % (na v0.77, noutra
  execução, 4,5, 2,1, 7,0 e 2,5 %).
  Os modelos com "gating", FiLM ou outras ativações, e os Mac com ARM, continuam com o código do NAM.
- **O automático volta a experimentar**: o que ele aprendeu com o motor de antes esquece-se (`versaoDoMotorNam`, no
  `Qualidade dos modelos.xml`), para um PC fraco poder subir de qualidade.

## Novidades da v1.03

- **Amps ao mesmo volume** (22/12/2026): cada modelo NAM mede-se com uma guitarra curta (`Source/VolumeNam.h`, ponderação K e portas
  como nos LUFS) em vez de se fiar na loudness escrita no ficheiro, e as IR acertam-se pelo que se ouve numa guitarra, e não pela
  energia. Com uma DI verdadeira, a distância entre o amp mais baixo e o mais alto dos 35 do instalador passou de 8,2 para 4,9 dB
  (a tocar muito de leve fica como estava: os limpos baixam mais do que os que comprimem). A medida demora uns 0,1 a 0,2 s na primeira
  vez que se carrega um modelo e fica em `Medidas dos modelos.txt`. Os patches antigos podem mudar uns dB. A captura do Overdrive
  não mudou. `BactoneTeste --volumes-nam lista.txt gravação.wav` mede uma lista de modelos.
- **Trocas sem estalos** (22/12/2026): `BactoneTeste --estalos` faz quase 500 trocas com um tom puro a passar (cada interruptor, cada botão
  de uma ponta à outra, canais, patches, modelos, capturas, IR e looper) e mede os agudos no instante da troca. Apanhou 30 estalos, agora nenhum:
  pôr, tirar, ligar e desligar a coluna; ligar, pôr e tirar a captura do Overdrive, e a Qualidade e os Dois andares dele; a Mistura
  do Chorus; o Modo do Octaver; os cortes do EQ paramétrico; o Sustain do compressor; a onda, a ressonância e a posição do synth;
  o Ducking do delay; o Q e a frequência do auto-wah.
- **PCs fracos: o automático dos modelos aprende** (21/12/2026): quando o CPU não chega, a Qualidade e o Full / Lite automáticos
  desciam um degrau de cada vez, em cada arranque, e o som falhava uns segundos sempre que se abria o programa. Agora, depois de
  duas sessões a descer, o programa arranca logo nesse nível (fica no `Qualidade dos modelos.xml`; uma só pode ter sido um acaso).
  Acima de 100 % desce em 2 s em vez de 3. Escolher o Automático outra vez recomeça do topo.
- **Phaser com o volume certo** (22/12/2026): ligá-lo baixava o som 2,3 a 4,4 dB (mais com os botões de origem). Tem agora um ganho
  de +3,8 dB (`fx::Phaser::ganho`): com os botões de origem muda menos de 0,6 dB, medido com uma DI verdadeira e com a guitarra
  sintética, num amp limpo e num de ganho alto. Um patch guardado com o Phaser ligado passa a soar esses 3,8 dB mais alto.
- **Folha de audição** (`python3 Testes/folha-audicao.py <BactoneTeste> <DI.wav> <modelos> <saída> [início] [fim]`, cerca de 1 min):
  passa uma DI por cada amp, modo do Overdrive, captura e pedal, acerta todos ao mesmo volume (LUFS) e faz uma página para ouvir,
  trocar de som sem parar, comparar com a referência e escrever notas. Mostra também quanto cada som sai mais alto ou mais baixo
  no programa. O `--processa` aceita `captura:pedal.nam`. A DI e a página são do utilizador: não vão para o git.
- **Ensaio de concerto** (`BactoneTeste --concerto [minutos] [semente]`, 2 h por omissão, uns 4 min a correr; 4 min de som na suite):
  guitarra seguida com patches, canais, pedais, botões, modelos e capturas a trocar, o looper e pausas. Confere que nada sai
  inválido, que cada patch volta ao volume do início, que as pausas se calam e que a memória não cresce. Não procura estalos.

## Novidades da v1.02

- **Um modelo em cada canal na primeira vez** (pedido do utilizador, 21/12/2026): ao instalar, depois de copiar os modelos que
  vêm com o programa, o Clean, o Crunch e o Lead já abrem com um amp com coluna (um limpo, um crunch e um de ganho alto;
  `biblioteca::modeloPorOmissao`, `BactoneProcessor::poeModelosPorOmissao`). Um projeto ou sessão guardados passam por cima.
- **Nomes sem marcas nos modelos que vêm com o programa** (pedido do utilizador): os 74 tones NAM aparecem com nomes
  neutros («British Silver Head», «Transparent Drive G3 T4 O4»…), nas pastas e sem o equipamento no detalhe. Os ficheiros
  não mudam: o `modelos-livres.py` escreve o `NAM\.nomes-de-origem` (a partir do `neutro` e do `tirar` de cada tone no
  `modelos-livres.json`) e o programa copia-o sempre, também para quem já tinha os modelos. «Voltar ao nome original» volta
  ao nome sem marcas. O CREDITOS.txt diz que os nomes foram alterados. As 7 IR também (`IR\.nomes-de-origem`).
- **Mudar o nome das IR**: como nos NAM (clique direito ou toque longo); o ficheiro não muda e a procura encontra o nome novo.
- **Overdrive, painel inteiro**: o Modo, o Modo 2 e os Díodos escolhem-se num menu com os grupos (Overdrive, Distorção,
  Captura), em vez de um botão de deslizar; o que não muda o som no modo escolhido fica esbatido (continua a dar para mexer).
- **Captura NAM do Overdrive mais leve**: num modelo A2 segue a escolha «Full / Lite» dos canais, e com o CPU a não chegar
  desce para o Lite, como o amp. Com um A2 no amp e outro no pedal: 12,4 % de um núcleo em Full, 3,9 % em Lite (Linux, bloco
  de 128; `BactoneTeste --custo-dois`).
- **Nomes compridos em duas linhas** na página BIBLIOTECA.

## Novidades da v1.01

- **Separadores RIG e BIBLIOTECA** (pedido do utilizador, 21/12/2026: «isto começa a ficar muito atulhado»): no cabeçalho, ao
  lado do logótipo. O RIG é o ecrã de sempre sem o painel da esquerda (o amp, os pedais, a coluna, a gaveta e os patches ficam
  com a largura toda). A BIBLIOTECA é esse painel em página inteira: Presets · NAM · IR e a procura numa fila, os filtros
  CLEAN · CRUNCH · LEAD · PEDAIS nos NAM, a lista em colunas (até 4) e o Gravar em baixo. Um toque num modelo põe-no no canal
  e fica-se na lista (para ouvir vários). No Live mode só há o RIG.
- **Medidores ao alto** (pedido do utilizador): a entrada (IN) encostada à esquerda da janela e a saída (OUT) à direita, de
  cima a baixo, com a escala de 0 a -60 dB, o pico em número por cima (fica 1,5 s) e a cor verde, amarela e vermelha. O IN
  fica vermelho quando a placa satura. A barra pequena da ENTRADA saiu do rodapé.
- **Mudar o nome dos NAM** (pedido do utilizador): clique direito (ou toque longo) num modelo, na BIBLIOTECA ou na lista
  grande dos NAM: «Mudar o nome» e «Voltar ao nome original». O nome novo fica no ficheiro `.nomes` da pasta NAM (o .nam não
  muda) e aparece na lista, no visor do amp e na procura.
- **Sem o botão Combo** (pedido do utilizador: os patches fazem o mesmo). O parâmetro e o MIDI continuam.

## Novidades da v1.0

- **Filtros por botão na lista dos NAM** (pedido do utilizador): CLEAN, CRUNCH, LEAD e PEDAIS por cima da lista (um aceso de
  cada vez; tocar no aceso tira o filtro), juntos com a escolha da esquerda e a procura. A lista abre no filtro do canal que se
  está a escolher (se houver modelos dessa categoria). PEDAIS = o «gear_type» diz «pedal» ou o modelo está numa pasta de pedais;
  CLEAN/CRUNCH/LEAD deixam os pedais de fora. As categorias passaram a chamar-se como os canais (Clean, Crunch, Lead), e as
  etiquetas do Tone3000 no «tone_type» (high-gain, metal, djent, fuzzy, breakup, blues…) já contam para a categoria.
- **Sem a ligação à API do Tone3000** (pedido do utilizador, 21/12/2026: para poder vender o programa sem acordo comercial com
  o Tone3000): saiu o painel do Tone3000 (login, procurar, descarregar). «Mais modelos gratuitos em tone3000.com…» (lista do
  amp), «Mais IR gratuitas…» (coluna) e o «Abrir o tone3000.com» da primeira vez abrem o site no browser; o que lá se
  descarrega entra pelo «Importar» ou arrastado para a janela. Os 81 tones do instalador ficam (licença CC0/CC BY).
- **Os modelos do instalador vêm do tonedraw.com**: o fluxo «Versão» vai buscá-los a `download/Tonedraw-Modelos-Livres.zip`
  e confere cada um pelo SHA-256 da lista. A cópia fez-se a 21/12/2026, a última vez que se usou a API; o modo da API e o
  fluxo que a fez saíram depois.

## Novidades da v0.99

- **Medidor «DSP»** (era «CPU»): mostra a carga do áudio (o tempo de cada bloco gasto a processar), não a média dos núcleos;
  a explicação aparece ao passar o rato.
- **Sem Flanger** (pedido do utilizador): o pedal saiu do programa como o Fuzz saiu na v0.49. Não aparece nas filas nem nos
  menus, não tem tecla, não processa; um preset antigo com ele ligado abre e soa sem ele. O código fica (os testes continuam a
  conferi-lo, com `flangerDisponivel`).
- **Modelos NAM no instalador** (pedido do utilizador: «abrir o programa e já ter NAM»): o `Tonedraw-Setup.exe` traz 81 tones do
  Tone3000 com licença CC0 ou CC BY (634 modelos NAM2, ou A1 onde não há NAM2, e 21 IR; ~205 MB, ~105 MB a mais no instalador).
  Na primeira vez que abre, o programa copia-os para `Documentos\Tonedraw\NAM\Tone3000 (livres)` (e `IR\…`), por tipo
  (Amplificadores, Amplificador e coluna, Pedais, Estúdio, Outros), sem pisar o que lá estiver; a marca `.modelos-de-origem`
  faz com que só aconteça uma vez. Os autores e as licenças estão no `CREDITOS.txt`. Os modelos não vão para o git: a lista
  (`distribuir/modelos-livres.json`) sim, e o fluxo «Versão» descarrega-os com `distribuir/modelos-livres.py` e o secret
  `TONE3000_KEY` (a Secret Key da API; até à versão seguinte, que os vai buscar ao site). O zip (o da atualização dentro do programa) fica sem eles. `BactoneTeste --le-nam
  <pasta>` confere que todos carregam.

## Novidades da v0.98

- **Compressor: Filtro (graves)**: passa-alto de 2.ª ordem só no detetor (o «sidechain HPF»), de 20 Hz (desligado, o som de
  sempre amostra a amostra) a 400 Hz. Os graves deixam de puxar a compressão das outras notas: com um mi grave forte, um lá agudo
  era baixado 16,4 dB; com o Filtro a 300 Hz, 4,7 dB. As notas agudas sozinhas continuam a ser comprimidas.
- **Auto-wah: Controlo LFO**: além da palhetada (o de sempre), o filtro pode balançar sozinho, como um wah a ir e vir, sempre a
  tempo (o da DAW ou o do metrónomo): um balanço por figura, de 2 compassos a 1/16 (no mesmo seletor do Controlo). Varre o Alcance todo (medido: 350 a 1980 Hz); trocar a tocar faz uma
  passagem de 50 ms, sem estalos.

- **Mais rápido**: os parâmetros passam a ler-se por uma tabela (antes, uma procura pelo nome em cada bloco, ~10 % do CPU) e
  o detetor de notas (YIN) do Octaver, do Sintetizador e do afinador faz as contas em SIMD. Medido em Linux, por bloco de 256:
  sem pedais 52 → 32 µs, Octaver 146 → 91 µs, Octaver com as duas oitavas 182 → 77 µs.

## Novidades da v0.97

- **Tremolo: Modo**: Normal (o de sempre, amostra a amostra), Panorâmico (a esquerda e a direita em contrafase: o som anda de
  um lado para o outro; em mono não treme, como num pedal a sério) e Harmónico (graves e agudos em contrafase, cortados a 700 Hz
  por um filtro complementar: sem profundidade dá o som direto). Medido: contrafase −1,00 (Panorâmico) e −0,99 (Harmónico),
  volume do Panorâmico +0,06 dB. Trocar de modo a tocar faz uma passagem de 30 ms, sem estalos.

## Novidades da v0.96

- **Pitch: 2.ª voz (harmonizador)**: botões «2.ª voz» e «Semitons (2.ª voz)» (de origem +7). Com a 2.ª voz ligada o pedal toca as duas notas ao mesmo
  tempo (cada uma a 0,707, a potência fica como a de uma voz: ±0,3 dB medidos); desligada, o som é o de uma voz só, amostra a amostra.
  A 2.ª voz usa a mesma Afinação fina e arranca limpa (30 ms) com uma rampa; ligar e desligar a tocar não estala.
- **Univibe: lâmpada e LDR modeladas**: o varrimento já não é uma curva desenhada à mão. O oscilador acende uma lâmpada (o filamento
  aquece depressa e arrefece devagar; a luz cresce com o quadrado da temperatura) e a LDR segue a luz (acende depressa, apaga devagar),
  e cada uma das 4 fases tem a sua sensibilidade. Medido: ±1 oitava a 1 Hz, sobe em 182 ms e desce em 204 ms a 1,5 Hz, e a 10 Hz
  varre só 0,64 oitavas (a lâmpada não acompanha), como nos pedais de lâmpada. Muda um pouco o som dos presets com Univibe: **por ouvir num PC**.
- **Loop antes da coluna**: botão no painel do amp (de origem desligado, o som de sempre). Ligado, os pedais do loop ficam entre o amp
  e a coluna, como o loop de efeitos de um amp a sério, e o lado estéreo do chorus e do flanger passa pela mesma coluna (2.º canal da
  convolução, a mesma IR). Com os pedais do loop desligados o som é igual, amostra a amostra; mudar a tocar cala o loop ~50 ms, sem estalos.
- **Phaser: Andares e Centro**: Andares 4, 6, 8 ou 12 (4 = o de sempre; cada 2 andares juntam um vale, medido: 2, 4 e 6 vales) e
  Centro, o meio do varrimento de 200 Hz a 2 kHz (600 = o de sempre). Mudar de andares a tocar faz uma passagem de 30 ms, sem estalos.
- **Slicer: Forma e Estéreo**: Forma de cada passo que soa: Corte (o de sempre), Decaimento (morre como uma nota dedilhada) e
  Crescendo (nasce em swell), com o volume acertado (medido: +0,2 e −1,4 dB contra o direto). Estéreo: os passos que soam alternam
  entre a direita e a esquerda (potência constante). De origem, o som de sempre.
- **Sem presets de fábrica**: sem modelo NAM não tinham interesse. Ao abrir, o programa apaga da pasta dos presets os de fábrica que
  ninguém alterou; um que tenhas mudado fica, como teu. Ficam só os teus patches (a fila de botões em baixo).

## Novidades da v0.95

- **Reverb: botão Largura** (0 a 100 %, 100 = o de sempre): fecha a cauda para o meio; a 0 fica em mono.
- **Boost: botão Graves** (prateleira de graves a 150 Hz, ±12 dB; a 5 não mexe): o painel do Boost tem agora Nível, Graves e Agudos.

- **Reverb: modos Plate e Shimmer** (a lista do Modo passa a Hall, Sala, Ambiente, Mola, Plate, Shimmer; os presets antigos ficam como estavam).
  O **Plate** é o tanque de Dattorro (JAES 1997, escrito a partir do artigo): passa-tudo de entrada, dois ramos em oito com
  passa-tudo modulado, amortecimento e as 7 tomadas de saída de cada lado; denso e liso, T60 de 1,1 a 4,4 s pelo Tamanho, o Hold
  congela-o. O **Shimmer** é o Hall com a cauda a voltar à entrada uma oitava acima (transpositor de dois grãos de 50 ms com janela de
  Hann, passa-alto 200 Hz, passa-baixo 8 kHz, limitador); o Hold pára a subida. Os dois soam ao volume do Hall (±1,5 dB).

- **Boost sem aliasing a fundo**: a saturação do topo (Nível acima de 12 dB) passou a ter anti-aliasing por antiderivada de
  2.ª ordem (era de 1.ª). A 24 dB, um seno de 4,5 kHz tinha aliasing a −38 dB e fica a −50 dB (a 1,2 kHz, −61 dB). Até aos
  12 dB o som é o mesmo. O Boost tem agora uma amostra de atraso fixa (~0,02 ms), ligado ou não.

## Novidades da v0.94

- **Tone3000, só pedais**: na lista do Tone3000 há um terceiro botão, «Procurar pedais no Tone3000» (o catálogo do browser com
  `gears=pedal`, modelos NAM). Na ficha de um pedal, depois de descarregar, o botão é «Usar no Overdrive»: carrega-o na captura
  do Overdrive e põe o pedal no modo Captura NAM. (Os tones que não são pedais continuam com «Usar no Clean / Crunch / Lead».)
- **Overdrive em Captura**: o seletor dos díodos esconde-se (aí não fazem nada) e o do modo ocupa a largura toda; volta nos outros modos.
- O painel inteiro do Overdrive (o do «Todos os ajustes ›») saiu do alcance a 13/12/2026, por isso o Modo como menu aí já não é preciso.

## Novidades da v0.93

- **Novidades no arranque**: depois de cada atualização, a primeira vez que o programa arranca mostra uma janela com o
  que há de novo (as versões desde a última vista). Instalação nova não mostra nada. O texto está em `Source/Novidades.h`
  (português e inglês, curto); a última versão vista fica em `Novidades.txt`, ao lado de `PrimeiraVez.txt`.
  **Cada versão nova junta aí a sua entrada.**
- **Live mode**: os pedais desligados ficam todos em cinzento (fundo, contorno, texto e ícone); a cor da família só
  aparece ligado. Os nomes dos pedais passam de 18 a 24 px (escala 1), o ON/OFF de 12 a 14 e o ícone de 26 a 28.
- **Pedal Overdrive desenhado**: os seletores Modo (16 posições) e Díodos (8) deixam de cair em botões simples: marcas
  espaçadas, o nome da escolha num quadro e, ao tocar nele, o menu por grupos (Overdrive, Distorção, Captura).

## Novidades da v0.92

Overdrive, **Captura NAM** (F5 da proposta): um modelo NAM de um pedal verdadeiro no lugar do circuito.
- É o último modo do menu, no grupo «Captura». Na gaveta, **CAPTURA ▾** escolhe o modelo: os de pedais da biblioteca
  (os que dizem «pedal» nos metadados, ou que foram marcados como pedal) ou qualquer ficheiro `.nam`; escolher um põe o
  pedal nesse modo. «Tirar a captura» deixa o pedal a passar o som.
- O **Drive** é o nível que entra no modelo (-12 a +12 dB, 5 = 0 dB), mais a calibração da entrada se estiver ligada e
  o modelo disser o nível com que foi captado; o **Nível** a 5 deixa o volume do modelo. A Mistura, o tom à parte, os
  graves limpos, o Corte de agudos, o Brilho, o Solo e «Igualar volume» continuam a valer.
- A troca de modelo não bloqueia o som (crossfade de 40 ms); o preset guarda o caminho do ficheiro (sem ele neste PC, o
  pedal fica sem captura). Um modelo reamostrado atrasa o som: o atraso anuncia-se e o som direto espera por ele.
- Só no 1.º andar (o 2.º andar tem os 15 circuitos); a gaveta não mostra o ruído de uma captura (depende do modelo).

## Novidades da v0.91

Overdrive (fases 2, 3 e 4 da proposta `docs/dsp/06-overdrive-proposta.md`); o pedal passa de 6 para 15 modos, num menu
com dois grupos:
- **Distorções**: Rato (amp. op. lento, díodos à massa, o Tom é o Filtro), Laranja (transístor + amp. op., tom com
  cava), Setenta (crua, germânio, sem tom), Britânica (LED, médios à frente) e Metal (um andar fixo de muito ganho à
  frente, graves apertados).
- **Overdrives novos**: Azul (pouco ganho, dois díodos em série no laço), Aberto (MOSFET, tipo amp), Discreto (dois
  andares de transístor, brilhante) e Natural (corte suave e duro juntos).
- Cada modo é um circuito resolvido peça a peça e conferido com o ngspice (forma da resposta ±0,7 dB); o volume a meio
  caminho entre a guitarra sintética e uma DI verdadeira; teto de ruído e aliasing medidos nos testes (Normal: -54 dB
  ou menos; Alta: -84 dB). Os modos novos calculam-se ao dobro da taxa da Qualidade.
- **Opções por bloco** (de origem «Do modo»): Díodos (mais MOSFET, Schottky e Sem díodos), Díodos em série (1+1 a 3+2),
  Onde corta (no laço, à massa, os dois), Amp. op. (rápido, lento), Graves antes do corte (Cheio, Normal, Apertado),
  Tipo de tom (Inclinação, Cava, Filtro, Grave + agudo, com os Graves do tom), Ganho (-8/0/+8 dB), Alimentação com
  Pilha fraca, e Graves limpos (abaixo de 40 a 400 Hz passa o som limpo).
- **Receitas**: 16 pontos de partida por estilo (botão «Receitas ▾» na gaveta do pedal).
- **Luz de corte e ruído**: o LED do pedal acende com a quantidade de corte; a gaveta mostra quantos dB de ruído o
  ajuste levanta.
- **Dois andares**: um 2.º modo com o seu Drive, 1 → 2, 2 → 1 ou em paralelo.
- **Solo**: mais 0 a 12 dB depois do pedal (com MIDI learn, como os outros botões).
- **Igualar volume**: na gaveta, toca-se uns segundos e o Nível fica a dar o volume do som sem o pedal.
- A captura NAM de um pedal (F5) veio na v0.92.

## Novidades da v0.90

- **Live mode novo, como a maquete D5 «Palco»** (escolha do utilizador, 17/12/2026; aprovado a 18/12/2026): ao entrar no
  Live mode o ecrã passa ao esquema Palco (preto, alto contraste), sem mexer no esquema escolhido nas Opções. Os pedais
  ligados ficam em blocos cheios na cor da família (dinâmica e EQ amarelo, altura roxo, drive laranja, modulação azul,
  delay verde, reverb turquesa) e os desligados só com o contorno; o canal que toca fica cheio na cor dele, em letras
  grandes; o pedal aberto tem o nome grande; os patches o número grande; os botões passam ao anel com o número. À
  saída volta tudo ao que estava.

## Novidades da v0.89

Aspeto (as duas primeiras partes do que ficou decidido a 17/12/2026):
- **Ecrãs inteiros no Grafite**: as listas dos modelos NAM e das IR, os patches, os controladores MIDI, o painel de cada
  efeito e do amp, o afinador e o Tone3000 passam ao aspeto da 0.88, com a mesma estrutura. Saem o verde, o amarelo e os
  títulos gigantes: o que está escolhido ou a tocar fica no azul do destaque, os títulos e os botões escrevem-se como numa
  frase («Amp do Crunch», «Voltar»). No afinador: verde quando está afinado, azul perto, vermelho longe.
- **Esquema claro**: o mesmo Grafite com o fundo claro, em Opções › Esquema de cores (Escuro, o de origem, ou Claro);
  fica gravado no `Palco.json` (chave `esquema`). No claro, o botão de aparelho também é claro e o patch que toca fica
  escuro, para se ver.

## Novidades da v0.88

Overdrive (primeira fase do desenvolvimento do pedal; a proposta inteira está em `docs/dsp/06-overdrive-proposta.md`):
- **Motor de circuito** (`Source/Circuito.h`): o Clássico, o Transparente e o Apertado deixam de ser filtros e curvas
  postos uns atrás dos outros. Cada um é o seu circuito (resistências, condensadores, amplificadores operacionais,
  díodos), resolvido amostra a amostra, e conferido contra uma simulação do mesmo circuito no ngspice: a resposta a
  menos de 1 dB e a distorção a menos de 2 dB (medido: 0,6 e 0,5 dB), com as tabelas dentro dos testes.
- **Clássico, agora o circuito inteiro** (substitui o de antes): junta o andar de tom do circuito. O **Tom** passa a
  ser o do pedal verdadeiro, que corta e realça os agudos à volta dos médios, em vez de um passa-baixo genérico que
  deixava o som 5 a 6 dB mais brilhante acima dos 2,5 kHz e mais magro nos graves.
- **Transparente, agora o circuito inteiro** (substitui o de antes): o andar de ganho que bate nas linhas de
  alimentação, o par de díodos de germânio, e as duas redes de som limpo que passam ao lado do corte (os graves e o
  corpo ficam, e vão saindo com o Drive). O Tom é uma prateleira de agudos. O seletor Díodos não mexe neste modo.
- **Apertado** (modo novo, o 6.º do seletor): variante nossa do Clássico para apertar um amplificador com muito
  ganho. Corta os graves também no som limpo (180 Hz, a um quarto do Aperto), tem menos ganho e o tom mais aberto.
- **Nível real**: estes três modos veem a guitarra em volts, pela calibração da entrada (Definições; sem calibrar
  contam com uma placa de 12 dBu). O volume não muda com a placa: muda quanto a guitarra empurra os díodos, como num
  pedal verdadeiro. Com a guitarra a tocar forte o som limpo passa por cima do corte (o pedal «respira»), e baixar o
  volume da guitarra limpa de outra maneira. **Se soar limpo de mais, calibrar a entrada.**
- **Corte de agudos** e **Brilho** (parâmetros novos, no fim da lista: `od_hicut`, `od_bright`; na gaveta do
  Overdrive, ao lado do Drive, do Tom e do Nível, para todas as vozes): um passa-baixo de 2.ª ordem de 3 a 12 kHz no som do pedal (no fim do curso
  está desligado) e uma prateleira de ±6 dB a 3,5 kHz (a 5 não faz nada).
- **Menos ruído, e com teto**: nenhum destes modos é mais brilhante do que o seu circuito (era o que levantava chiado
  a mais no Clássico), e os testes passam a medir quanto cada voz piora a relação sinal/ruído (ponderação A), com um
  teto por voz e por Drive: uma mudança que faça um modo chiar mais falha nos testes.
- Anti-aliasing por antiderivada dentro do motor (a 4x: Clássico -72 dB, Apertado -70 dB, Transparente -62 dB) e um
  Newton curto para os díodos: na Qualidade Normal gastam menos do que o Corte duro.
- **O que muda nos presets**: os que usam o Clássico ou o Transparente soam diferente (o circuito inteiro, o Tom do
  pedal e o nível real). Suave, Médios e Corte duro ficam como estavam, amostra a amostra. O volume com o Nível a 5
  continua o mesmo (acertado com a guitarra sintética dos testes; **por conferir com a DI de referência num PC**).
- Por fazer (fases seguintes da proposta): os modos de distorção no mesmo pedal e mais opções por bloco.

Interface, aspeto novo **«Grafite com cores»** (escolhido pelo utilizador a 16/12/2026, depois do estudo em
`docs/ui/estudo-aspeto-2026-12/`; a referência é a maquete `maquetes/final.html`):
- **Grafite** com o **fundo liso**: sai a madeira, o Carvão e as molduras de metal. Painéis planos com cantos de
  8 px, cinzentos escuros (#0f1113 a #262b30) e o azul #5ab4ff de destaque. Letra Rajdhani em todo o lado, com os
  nomes escritos como numa frase («Low cut», não «LOW CUT»; as siglas ficam: EQ, IR, NAM...).
- **Pedais**: cada um é um cartão com o seu ícone (desenhado de traço, `Source/Icones.cpp`), ON/OFF no canto e o
  nome em baixo; ligado, uma **tira vermelha grossa** no fundo; o pedal aberto na gaveta leva um contorno claro.
- **Botão rotativo de aparelho** (o de origem): corpo escuro com degradê, tampa e ponteiro brancos, 11 marcas à
  volta. Nas **Opções › Botões rotativos** escolhe-se em vez dele o **anel com o número** lá dentro; vale para o amp
  e para os pedais e fica guardado no `Palco.json` (`botao`).
- **Amp**: os três canais numa lista à esquerda (o que toca com o ponto azul), a caixa do modelo NAM ao meio (nome
  grande, a categoria por baixo, ‹ › para mudar) e os botões à direita, com o Drive e o Master maiores.
- **Coluna**: uma linha por canal (ícone, canal, nome da IR; ‹ › na do canal escolhido) e os botões Escolher IR,
  Importar IR e Por canal.
- **Gaveta**: título grande com o ON/OFF numa pílula, os modos numa grelha e os botões grandes.
- **Patches**: o que toca fica **claro como um LED**; os vazios tracejados.
- **Painel do lado**: separadores numa caixa, procura, lista com o escolhido a azul; fechado, uma tira de 52 px com
  «›», os separadores ao alto (tocar num abre o painel nesse separador) e o nome do preset que toca.
- Cabeçalho mais limpo: afinador numa linha, BPM/TAP e Output com os medidores finos; rodapé com botões planos.
- Para as capturas: `--maquete` (o estado da maquete: preset, pedais, IR, tempo e patches) e `--pot arco,arco`.
- Ficam para a versão a seguir: o Live mode novo e o esquema claro.

## Novidades da v0.87

Interface:
- **Pedais novos, «Vidro escuro»**: cada pedal é um cartão escuro translúcido por cima da madeira, com o nome ao
  meio; ligado, acende uma linha de luz na cor do pedal, com um brilho que sobe dela e o contorno na cor.

## Novidades da v0.86

Reverb:
- **Modo Mola**: uma mola de amplificador (duas, uma por lado), feita como no modelo de Välimäki, Parker e Abel
  (passa-tudos dentro da linha): o «boing» e o pingar dos agudos. Botão **Tensão (mola)**: mais dispersão, mais «boing».
- **Tom**: escurece ou abre a cauda (a meio, o corte de sempre, 1,2 kHz; de 300 Hz a 4,8 kHz).
- **Ducking**: o reverb baixa enquanto se toca e volta nas pausas.
- **Graves mais curtos**: a cauda abaixo dos 200 Hz morre mais depressa, para não embolar.
- **Entrada estéreo**: com algo estéreo antes (delay, chorus), cada lado entra no reverb pelo seu lado.

## Novidades da v0.85

Interface:
- **Letra nova em todo o ecrã: Rajdhani** (SIL Open Font License 1.1, incluída no programa). Saem a Source Sans 3
  e a Oswald.
- **Pedais novos**: ligado, o pedal fica todo na sua cor (sem brilho), com o nome ao meio e uma tira vermelha
  grossa por baixo; desligado, escuro com a tira apagada. Sem ON/OFF.
- **Sempre o Carvão com o fundo de madeira** (fotografia nova, de melhor qualidade). O esquema de cores e o fundo
  saíram das Opções.
- **Botão direito num pedal**: «Tirar da cadeia» e «No COMBO».
- **COMBO** (no rodapé): enquanto se carrega, liga os pedais escolhidos para o COMBO (para dar ênfase a um solo);
  ao largar, voltam ao que estavam. O botão direito no COMBO faz o MIDI learn (um pedal da pedaleira).
- **Patches por MIDI learn**: no menu de cada patch, «MIDI learn» liga-o a um botão ou pad do controlador.
- **EQ com faders gordos**, um por banda, com o MODO FINO para acertos pequenos.
- O amp fica todo azul; só o botão do canal escolhido muda de cor.
- A gaveta do arpejador, em ecrãs pequenos, mostra os botões em duas páginas (MAIS › / ‹ VOLTAR).

Arpejador:
- **Chance** (probabilidade de cada passo tocar), **Euclidiano** (passos espalhados por igual, com **Rodar**),
  **Humanizar** (tempo e força com pequenas variações), e passos com **ratchets** (2 ou 3 notas) e «talvez».

## Novidades da v0.84

Arpejador:
- **Sintetizador novo**, polifónico (8 vozes) e em **estéreo**: as notas alternam entre a esquerda e a direita e
  alguns sons têm chorus. Oito sons, todos ao mesmo volume: Pluck (corda dedilhada, Karplus-Strong), Quadrada,
  Dente de serra (dois osciladores desafinados), Sino (FM), Pad (supersaw lento), Baixo (uma oitava abaixo),
  Órgão e Lead. Osciladores sem aliasing (PolyBLEP), filtro de 4 polos com ressonância e envelope ADSR em cada
  voz; o Tom abre o filtro. Desligar o arpejador abafa as notas em 30 ms.
- A pesquisa (o que se usa hoje nos sintetizadores e arpejadores, com as fontes) está em
  `docs/dsp/05-sintetizador-arpejador.md`.

Som:
- **Trocar de preset já não corta a cauda** do delay nem do reverb: as repetições e a cauda do som anterior
  continuam a soar por cima do preset novo.

Interface:
- O amp e a fila dos patches seguem o esquema de cor (no Alumínio ficavam escuros).
- A gaveta do Looper dá mais largura à forma de onda.
- Os interruptores com muitas posições (os padrões do arpejador) partem-se em colunas quando as filas não cabem
  na altura, e a letra encolhe até caber.

## Novidades da v0.83

Interface (pedidos do utilizador, escolhidos no canvas):
- **Esquemas de cor** nas Opções: Carvão (o de origem), Alumínio e OLED (preto puro), todos com o destaque azul.
- **Fundo** nas Opções: liso, madeira ou metal escovado (fotografias do utilizador), sempre escurecido a 80 %;
  com fotografia, o logótipo fica numa placa.
- A **Coluna** deixou de ser um pedal: é uma caixa à direita das duas filas, com a faixa COLUNA e o LED (liga e
  desliga), ‹ › para a IR anterior e a seguinte, os três canais lado a lado (a coluna desenhada e a IR, o
  escolhido com contorno na cor do canal) e, por baixo, Escolher IR, Importar IR e Por canal. Sem IR está na
  lista das IR.
- O **Looper** saiu das filas: um botão largo no rodapé (▶, LOOPER, a forma de onda pequena e o tempo) abre a
  gaveta dele, agora com botões redondos (gravar, tocar/parar, desfazer, apagar), a forma de onda do loop e o
  tempo.

## Novidades da v0.82

Interface (pedidos do utilizador):
- O amp volta à cara **C1** escolhida no canvas (fita na cor do canal, separadores CLEAN · CRUNCH · LEAD,
  seletor de 3 posições, ecrã largo com o modelo e ‹ ›, anéis na cor do canal), também sem modelo; a v0.71
  tinha-a trocado sem querer. Enche a altura da faixa e os botões têm pelo menos 46 px.
- Os seletores dos pedais (modos do Reverb, forma do LFO, divisão do Delay, díodos…) passam a interruptor
  segmentado: as posições numa barra, a escolhida acesa na cor de destaque.

## Novidades da v0.81

- Saíram das Opções o guardar, carregar e repor o estado (pedido do utilizador: os patches fazem isso).
- O amp deixou de ter o botão AJUSTAR (pedido do utilizador).
- As listas que abrem dos botões (Opções, modelos, cabine) têm aspeto novo: linhas mais altas, realce com
  cantos redondos e uma barra na cor de destaque, ponto aceso no escolhido e títulos de secção com um traço.

## Novidades da v0.80

Interface (pedido do utilizador):
- A barra de baixo fica com **Opções**, **Gravar DI** e **Live mode**. Saíram os botões Presets, Som A/B e
  Desfazer (os patches escolhem-se no painel do lado).
- **Opções** junta o que estava no botão Layout do cabeçalho (poupança de CPU, placa de som, ligar a guitarra)
  e **Procurar atualização**. O botão Layout e o «Options» da barra do título saíram. O botão da
  atualização só aparece no rodapé com uma versão nova à espera (ou enquanto procura).
- No **Live mode** o painel do lado (presets, NAM, IR) sai e o resto ocupa o ecrã todo.
- **Controladores MIDI** (Opções › Controladores MIDI…): uma página com todos os comandos e o que está ligado
  a cada um. Toca num comando e mexe no botão, fader ou pad do controlador: fica ligado (CC ou nota, em qualquer
  canal). O ✕ desliga, «Esquecer tudo» desliga todos, a procura encontra pelo nome ou pelo CC, e em cima aparece
  quantos controladores estão ligados e a última mensagem que chegou (para ver que o controlador fala).
  «Entradas MIDI» abre a placa de som, onde se ligam e desligam os controladores. Os controladores USB ligam-se
  sozinhos; o Program Change continua a mudar de patch; o clique direito num botão continua a aprender.
- **Cada ligação tem modo e limites**: tocar num comando que já tem MIDI abre as ligações dele. Modo
  Automático (como antes), Alterna, Enquanto carrega (momentâneo), Só liga, Só desliga, Seguinte e Anterior (nas
  listas, como os canais do amp); e o mínimo e o máximo (por exemplo, o pedal de expressão só leva a mistura do
  delay de 10 a 60 %). «＋ Aprender outro» junta mais uma ligação ao mesmo comando.
- **Os CC e pads de origem** (MiniLab, pedaleira Chocolate, pedal de expressão no CC 11) passaram a ligações
  normais: aparecem na página e podem mudar-se ou tirar-se. «Repor de origem» volta a eles. Só o Tap do
  arpejador (nota 42) continua fixo.
- **Live mode**: o nome do patch aparece no cabeçalho; tocar-lhe abre a lista dos patches em letra grande e um
  toque escolhe e fecha.
- O **Desfazer** e o **Som A/B** saíram por completo (também o Ctrl+Z e o Ctrl+Y).

## Novidades da v0.79

Qualidade dos modelos NAM:
- **Qualidade automática** (a de origem): ao carregar, mede quanto o modelo distorce (uma sinusoide de 1 kHz
  a -20 dBFS) e usa 4x nos de muito ganho (onde o aliasing se ouve) e 2x nos outros. Se o CPU passar dos
  75 % durante 3 s, desce um degrau sozinho (com o crossfade de sempre, sem estalos).
- **Modelos A2 automáticos** (o de origem): o Full, e o Lite se o CPU não chegar (é o primeiro degrau a descer).
- **Aperto** (Amp Aperto, na gaveta do amp): um corte de graves antes do modelo, de 0 (desligado) a 250 Hz,
  como um boost à frente de um amp de muito ganho. O equalizador do amp continua depois do modelo.
- **Modelos sem nível de entrada**: com a calibração ligada, usam a mediana dos níveis da tua biblioteca
  (o menu do modelo diz qual).
- **IR**: passam à taxa do programa com o mesmo reamostrador dos modelos (plano até aos 18 kHz, medido); até
  2 s (era 1 s), com a cauda a descer se for cortada; e uma opção **Fase mínima** no menu das IR (tira o atraso
  do micro: o ataque fica mais seco).
- **Gate**: o botão vai de -80 a -62 dB (era até -20; o máximo novo é 30% do curso de antes), com o curso todo
  nessa zona, para afinar com mais precisão; vem a -68 dB. Valores antigos acima de -62 ficam em -62.
- A 44,1 kHz a barra do áudio lembra que **48 kHz é melhor** (os modelos são de 48 kHz: menos CPU e latência).

## Novidades da v0.78

- **Instalador `Tonedraw-Setup.exe`** (13/12/2026, pedido do utilizador: «não andar a descompactar zips»). Feito com
  o Inno Setup (`distribuir/tonedraw.iss`) no fluxo «Versão», que também o instala e desinstala sem janela para o
  testar. Sem perguntas: a autorização do Windows (o VST3 vai para a pasta comum), a barra, e no fim abre o
  Tonedraw. Instala onde instalava o zip (`%LOCALAPPDATA%\Programs\Tonedraw`); desinstala-se pelas Definições do
  Windows › Aplicações. O zip continua no site: é o que a atualização dentro do programa descarrega.
- **Sem setlist** (13/12/2026, pedido do utilizador: «só os patches, os oito»). Saíram o botão Setlist e os ‹ › da
  barra de baixo, o separador SETLIST do painel do lado, o painel dela, o SETLIST da lista dos patches e os comandos
  MIDI Setlist Seguinte/Anterior. As setas ← → do teclado passam a mudar de patch. Em Live mode escolhem-se os
  patches no painel do lado. O `Setlist.txt` antigo fica na pasta, sem uso.
- **Coluna: dois botões** em vez do interruptor: «Uma coluna para todos os canais» e «Colunas separadas»; o
  escolhido fica aceso.
- **Octaver sem Dry Cut** (o parâmetro fica, ignorado, para os estados antigos abrirem).
- **Overdrive: os Díodos num seletor**, como o do tipo de drive. Vale para a 2.ª lista curta de qualquer pedal
  (no Tremolo, a sincronia).
- **Sem «Todos os ajustes ›» na gaveta**, em todos os pedais.

## Novidades da v0.77

- **Instalador com janela, sem perguntas** (13/12/2026). O `INSTALAR.bat` abre uma janela escura (`instalar.ps1`)
  que instala logo: programa, biblioteca (se vier no zip), atalhos e o plugin VST3. A única pergunta é a do
  Windows para pôr o plugin na pasta comum dos VST3, e só quando o plugin mudou. No fim abre o Tonedraw sozinho.
  Testado no GitHub sem janela (`distribuir/testa-instalar.ps1`); a janela ainda não foi vista num PC.
- **O modelo NAM descansa nas pausas.** Com o gate fechado de todo há mais de meio segundo, o que o modelo daria
  sairia a -70 dB: deixa de correr e não gasta CPU. Ao palhetar acorda logo, com o mesmo volume e sem estalo (medido:
  dos 50 ms em diante, a diferença para o modelo sempre a correr fica 81 dB abaixo da nota). Só com o gate ligado e
  o range a -60 dB ou abaixo (com menos, o amp ainda se ouve com o gate fechado). Num teste com 6 s e as pausas
  entre duas notas, o programa gastou 28 % menos.
- **Motor NAM 0.6.2.**
- **Medir o custo dos modelos:** `BactoneTeste --custo-nam` dá o CPU de cada tipo de modelo (A2 Full e Lite, A1
  Standard, Lite, Feather e Nano), com blocos de 32 a 256, a 1x e a 2x, nos dois motores, e o aliasing de cada um a
  1x e a 2x. No Windows do GitHub, a 1x com blocos de 64 (% de um núcleo; motor AVX2, entre parênteses o normal):
  A2 Full 4,5 (8,2), A2 Lite 2,1 (2,3), A1 Standard 7,0 (14,0), A1 Nano 2,5 (3,5); o 2x dobra e o bloco mexe pouco. O aliasing depende do
  nível com que se toca (o amp limpo dos exemplos: -80 dB a 1x com o sinal fraco, -31 dB com o sinal forte, -71 dB
  a 2x): por isso a Qualidade Alta (2x) continua de origem e não se escolhe por modelo.

## Novidades da v0.76

- **Arpejador: sequenciador de 16 passos**, numa faixa por cima dos botões da gaveta. Cada passo é uma
  **nota**, um **acento** (mais forte), uma nota **ligada** à de antes (prolonga-a) ou uma **pausa**: tocar
  num passo passa ao tipo seguinte, o botão direito volta a «nota». **Passos** diz quantos contam antes de
  voltar ao 1.º (de origem 8, todos «nota»: o arpejo como antes); tocar num passo esbatido estica até lá. O
  passo que está a soar fica com contorno.
- **Padrões novos:** «Fora para dentro», «Dentro para fora» e «Baixo e notas» (o baixo a alternar com as
  outras notas, como um dedilhado).
- **Oitavas** (1 a 4): qualquer padrão corre as notas em várias oitavas.
- **Posição do arpejo:** EM FRENTE (passa pelo amp e pelos pedais da frente), NO LOOP (depois do amp, antes
  do looper, do delay e do reverb) ou EM POST (no fim de tudo, limpo; o looper não o grava). Escolhe-se no botão
  da gaveta, que passa pelas três, ou arrastando o pedal para a fila de cima ou de baixo.
- Na gaveta ficam os botões que se mexem a tocar; Ataques, Som e Tom estão em «Todos os ajustes ›».

## Novidades da v0.75

- **Arpejador: «Seguir»** (ligado de origem). Com o andamento tirado das palhetadas ou do Tap, o arpejo
  acompanha quem toca: cada palhetada perto da grelha puxa a grelha para ela e acerta o andamento (no máximo
  8 % de cada vez, entre 40 e 240 BPM). Palhetadas soltas, longe da grelha, não contam. Com o andamento do
  programa de gravação, não mexe. Num teste a acelerar de 100 para 125 BPM, as notas ficam a ~14 ms das
  palhetadas (sem «Seguir», ~70 ms).
- **Ataques no sítio certo:** o arpejador conta a palhetada a partir do início da subida do volume (antes
  contava quando o volume já tinha subido, até 40 ms depois).

## Novidades da v0.74

- **Arpejador: acordes muito mais certos.** O espetro passa a ser explicado como uma soma de notas da guitarra,
  cada uma com os seus harmónicos, todas ao mesmo tempo (mínimos quadrados sem negativos, como o «NNLS chroma»
  de Mauch e Dixon). Numa bancada de 51 formas rasgadas (abertas, com pestana, power chords, sétimas, sus, add9,
  6, 9, diminutos, aumentado e inversões), acerta 86 % com som limpo (antes 48 %) e 69 % com distorção forte
  (antes 40 %).
- **Mais acordes:** add9, m(add9), 6, m6, 9, aum, dim7, m7♭5 e 7sus4, além dos de antes. **Inversões** com o
  baixo no nome: «C/E», «D/F#».
- **«Notas: Como tocaste»** (de origem): o arpejo usa as notas que tocaste, na tua posição, a começar no baixo.
  «Acorde arrumado» é o de antes (as notas do acorde a partir do baixo).
- **Trocas de acorde mais rápidas:** a análise começa 60 ms depois do ataque (antes 100 ms) e, a tocar, o
  arpejador volta a ouvir o que soa de 120 em 120 ms: uma troca sem palhetada forte também entra (tem de se
  ouvir duas vezes seguidas, para não trocar por engano).
- **Mistura** (guitarra/arpejo): a meio, os dois inteiros (como antes); para a esquerda, menos arpejo; para a
  direita, a guitarra baixa até ficar só o arpejo.

## Novidades da v0.73

- **Fila «Os meus patches»** por baixo da gaveta: 8 lugares. Tocar num lugar vazio (ou em «＋ Gravar») grava o som
  de agora: o modelo NAM de cada canal, os efeitos ligados e os ajustes de todos. O nome dá-o quem grava (sugere
  «modelo NAM · n.º»). Tocar num patch chama-o: troca o modelo e liga esses efeitos (os outros desligam). Toque longo
  (ou botão direito): mudar o nome, gravar por cima, apagar. Ficam em Documentos\Tonedraw\Patches.
- **Separador NAM por canal**: os modelos arrumados em Limpo, Crunch e Distorcido, com o grupo do canal que toca
  primeiro e realçado. A categoria é a que já se escolhe para cada modelo (ou a adivinhada).
- O botão «Procurar atualização» fica onde estava.

## Novidades da v0.72

- **Tirar um pedal da cadeia: arrasta-o para fora das filas** (para cima do amp ou para baixo, para a gaveta) e
  larga-o quando aparece «LARGA PARA TIRAR DA CADEIA». O botão «Tirar da cadeia» saiu. Volta pelo «+» da fila.
- **Modos num seletor rotativo.** Overdrive, Tremolo, Delay, Reverb e os outros pedais com modos: os nomes à volta
  de um botão. Tocar num nome escolhe-o; tocar no botão passa ao seguinte. A linha «modo · no loop · ligado» saiu.
- **HOLD do Reverb é um botão a sério**, com LED aceso quando congela a cauda.
- **A cabine abre-se na gaveta**, como os pedais: CABINET e LIGADO, a IR do canal, Escolher/Importar/Sem IR, «A
  mesma coluna nos três canais», os três canais lado a lado e os pisadores ‹ ›. O «Copiar para» saiu (usa «A mesma
  coluna»).

## Novidades da v0.71

- **Amp redesenhado.** À esquerda, o seletor dos canais: uma ranhura com CLEAN, CRUNCH e LEAD, cada um com o seu
  LED, aceso no canal que toca. Ao meio, o nome do modelo NAM em letras grandes e, por baixo, «modelo NAM · canal».
  Os botões ficaram como os dos pedais (arco cinza claro). A faixa do amp é mais baixa. Tocar no nome já não abre a
  lista: os modelos escolhem-se no separador NAM.
- **Pedais pequenos mais limpos e mais baixos.** Só o nome do efeito, em letra Oswald cinza claro. Saíram os botões
  pequenos; o LED está à esquerda do pisador. O Delay ficou num cinzento mais escuro.
- **Molduras finas de metal** à volta do amp, dos pedais, do afinador, do TAP, do painel da esquerda e da gaveta.
- Letra Oswald (SIL Open Font License 1.1) incluída no programa.

## Novidades da v0.70

- **Octaver sem o botão OCTAVE UP.** A oitava acima entra no som pela percentagem: a 0 % não soa, acima de 0 % soa
  (de origem 0 %). Os presets de antes soam como soavam: com o botão desligado ficam a 0 %. A tecla 6 e o MIDI
  continuam a tocar a oitava acima enquanto se seguram.

## Novidades da v0.69

- **Menu Layout mais curto.** Saíram as escolhas que ninguém mexia: os temas (fica só o **Carvão**), os
  potenciómetros do amp e dos pedais (ficam sempre **Arco e ponteiro**) e «Amp e coluna» (fica «Ler ao longe»).
  Um Palco.json de antes abre assim.
- O **afinador em ecrã inteiro** já não está no menu: abre-se tocando no afinador. O **MIDI para fora** também saiu
  do menu e fica no painel dos presets.

## Novidades da v0.68

- **Redução de chiado que não abafa o ganho alto.** O passa-baixo da redução de chiado fechava pelo nível da
  guitarra. Com um amp de ganho alto a guitarra morre mas a nota continua forte à saída, e o filtro tirava-lhe os
  agudos no fim da nota (medido: até 1 dB a 60 %, até 5,6 dB a 100 %). Agora olha também para os agudos à saída
  do amp, contra os do chiado (aprendidos sozinhos sempre que o gate fecha): enquanto a nota os tapa, o filtro fica
  aberto. Com um amp limpo tira o mesmo chiado que antes. Não há botões novos.

## Novidades da v0.67

O ecrã R1 do redesenho (a pedaleira com o painel ao lado), com o amp C1 escolhido no canvas.

- **Painel à esquerda** com quatro separadores: **Presets**, **Setlist**, **NAM** e **IR**, com procura e
  «＋ Gravar» no fundo. Fecha-se com ‹ (a escolha fica guardada); em janelas com menos de 1300 px abre por
  cima do resto.
- **O afinador ocupa a largura do cabeçalho** (o nome do patch saiu: já aparece no painel e no visor).
- **Amp C1:** chassis escuro, fita na cor do canal com CLEAN · CRUNCH · LEAD em separadores presos a ela,
  o seletor de 3 posições à esquerda, ecrã largo com o nome do modelo NAM numa linha e botões com anel de
  LED. Enche a faixa do amp a toda a largura.
- **Duas filas de pedais:** «TO AMP INPUT» em cima e «IN THE LOOP» em baixo, com os nomes na vertical.
- **Mini pedais novos:** faixa de cor com o nome e o modelo, dois botões pequenos com arco, o LED, o
  interruptor e ON/OFF; apagados quando estão desligados.
- **Sem o pedal grande à esquerda:** o pedal escolhido abre-se na gaveta por baixo, com os botões da cara
  dele e os interruptores em pílulas.

## Novidades da v0.66

As cores novas, escolhidas no canvas do redesenho (primeira parte do ecrã R1).

- **Quatro ambientes de cor** no menu do Palco: **Carvão** (o de origem: preto neutro, cada pedal com a sua
  cor, apagada quando está desligado), **Azul-noite** (azul-marinho, turquesa e magenta), **Monocromo**
  (cinzento; só os pedais ligados acendem, num laranja só) e **Alumínio** (cinzentos médios, letras
  escuras). Os de antes passam ao mais parecido: Escuro âmbar → Carvão, Grafite azul → Azul-noite,
  Creme e cobre → Alumínio.
- **Mini pedais lisos:** a caixa deixa o metal escovado e passa a lisa, nas cores do ambiente.

## Novidades da v0.65

A calibração da entrada à vista e a lista dos modelos a ajudar a escolher: o resto do plano da qualidade
dos modelos NAM, com as escolhas do utilizador (perguntar uma vez; +12 dBu quando não se sabe).

- **A calibração pergunta-se uma vez.** Ao carregar o primeiro modelo que diz com que nível foi captado, o
  Tonedraw pergunta o nível da tua placa de som (os dBu que dão 0 dBFS na entrada da guitarra; vem no
  manual), com **+12 dBu** já escolhido, o de muitas placas. «Calibrar» liga-a e fica ligada; «Agora não»
  deixa-a desligada. Não volta a perguntar: muda-se na lista do amp, em «Calibrar a entrada». Quem já a tinha
  escolhido nessa lista não é perguntado.
- **A calibração à vista:** com ela ligada, o visor do modelo diz quanto muda a entrada desse modelo
  («entrada calibrada: −2,3 dB»), quando não há um aviso da cabine para mostrar.
- **A qualidade da captura na lista.** Os modelos feitos com o treinador oficial gravam o ESR do treino: a
  diferença entre o modelo e o amp verdadeiro no áudio de validação (quanto mais baixo, melhor). A lista em
  ecrã inteiro e a lista do amp mostram-na com os limites do próprio treinador: **ótima** abaixo de 0,01,
  **boa** até 0,035, **razoável** até 0,1, **fraca** até 0,3 e **má** acima («captura ótima (ESR 0,0063)»).
  Os ficheiros que não o dizem não mostram nada.
- **Modelos A2: Full ou Lite.** Os A2 trazem duas redes no mesmo ficheiro, o Full e o Lite (mais pequeno). A
  lista em ecrã inteiro marca-os (**A2 FULL** ou **A2 LITE**, o que toca), a lista do amp põe «[A2]» no nome
  e tem «Modelos A2 (todos os canais)»: **Full** (o de origem, o som mais fiel) ou **Lite**. Medido com o A2
  de exemplo do NAM: o Lite gasta 29 % do CPU do Full, e a diferença entre os dois fica 12,6 dB abaixo do som
  (com um seno). O volume segue o do Lite (sem isso, no exemplo, ficava 2,3 dB mais alto) e a calibração
  continua a valer. É do computador, não do som: fica com a Qualidade, em
  `Documentos\Tonedraw\Qualidade dos modelos.xml`.
- A DLL do motor AVX2 passou à versão 2 da ligação ao programa (leva o tamanho dos A2). Vão sempre juntas; uma
  DLL antiga ao lado de um programa novo fica de lado e usa-se o motor normal.

## Novidades da v0.64

O ruído e a qualidade dos modelos NAM, depois de ler o que está publicado sobre os dois (pedido do
utilizador), com as escolhas dele: o zumbido e o chiado nas pausas e por baixo das notas, e «as duas juntas».

- **Primeiro, medido: o ruído sem guitarra vem da entrada.** Com silêncio à entrada o Tonedraw dá silêncio
  exato à saída, com todos os pedais ligados. O que se ouve sem tocar é o ruído da placa, dos cabos e dos
  captadores, subido pelo modelo e pelos pedais: com um modelo de alto ganho, cerca de +68 dB (−110 dBFS à
  entrada dão −41,5 dBFS à saída). Por isso é à entrada que se tira.
- **Filtro de zumbido novo: um cancelador.** Os filtros de antes eram rasgos estreitos até aos 400 Hz. O
  novo (o cancelador de Widrow, 1975) faz uma cópia do zumbido da corrente, com **todos os harmónicos de 50
  ou 60 Hz até aos 5 kHz**, cada um com o seu tamanho e a sua fase, e subtrai-a. Aprende-a só com a guitarra
  parada (também nas pausas curtas) e, a tocar, fica com a que tinha: as notas passam intactas (o que muda
  nelas fica −86 dB abaixo delas), mesmo um Sol de 98 Hz em cima do 2.º harmónico. Segue a frequência da
  corrente, que nunca está certa nos 50 Hz, e não junta latência. Num silêncio comprido (mais de 2 s) a cópia vai
  sendo alisada e fica limpa: o piso de ruído que o gate ouve passa a ser o do ruído sem zumbido. Um som
  forte e parado (uma nota presa) não passa por zumbido. Na frase dos testes (zumbido de bobinas simples, 60
  harmónicos): nas pausas −49,6 → −77,4 dBFS, a tocar −49,6 → −63,3 dBFS. Continua em «Auto» de origem.
- **Corrigido: o «Auto» ficava preso nos 60 Hz.** Com a entrada em silêncio digital depois de uma nota (num
  DAW, com a pista parada), o resto dos filtros a apagar-se passava por zumbido de 60 Hz, e o filtro ligava-se
  nessa corrente até se mudar de placa (num país de 50 Hz, a errada). Agora o zumbido tem de estar acima dos
  −120 dBFS (nenhuma placa o tem tão baixo).
- **Qualidade dos modelos** (nova, na lista do amp de qualquer canal; vale para todos): **Normal** (1×),
  **Alta** (2×, a de origem) e **Máxima** (4×). Um modelo NAM distorce, e o que a distorção põe acima de
  metade da taxa de amostragem dobra para baixo (aliasing): nas notas agudas com muito ganho é uma aspereza
  que não afina com a nota. Com 2× e 4× o modelo trabalha como se a placa corresse ao dobro ou ao quádruplo
  da taxa (duas ou quatro cópias dele, uma em cada fase). Medido com um modelo de alto ganho e um seno de 3,1
  kHz: −22 dB de aliasing a 1×, −36 dB a 2×, −54 dB a 4×. O resto do som fica igual (a 300 Hz, 2× e 1×
  anulam-se a −51 dB). Custa o dobro ou o quádruplo do CPU do modelo e, a 48 kHz, 40 amostras (0,83 ms) de
  latência, anunciada ao DAW; a 96 kHz o 2× não junta latência. Se o CPU não chegar, Normal é o som da v0.63.
  É do computador, não do som: não vai nos presets e fica em `Documentos\Tonedraw\Qualidade dos modelos.xml`.
- **Reamostragem melhor** (a da Qualidade e a dos modelos a outras taxas): plana até aos 20 kHz (±0,0001 dB)
  e 100 dB de atenuação, com o que dobra todo acima dos 20 kHz (era plana até perto dos 18 kHz a 44,1 kHz,
  com ~70 dB). A ida e volta anula-se a −99 dB. A 44,1 kHz a latência dos modelos passa de 33 para 67
  amostras (1,5 ms).
- **Motor NAM 0.6.1** (era o 0.6.0).
- **Por ouvir num PC, com a guitarra**: o cancelador com o zumbido verdadeiro (a rodar a guitarra, a mexer
  nos botões dela); a diferença da Alta nas notas agudas com ganho; o CPU da Alta e da Máxima no teu PC (o
  cabeçalho mostra-o).

## Novidades da v0.63

O delay da v0.62 afinado depois de ler a fundo as fontes (os artigos de 2018 e 2019 sobre fita, o código
do segundo, a interpolação e os três sobre linhas «de baldes»), com quatro escolhas do utilizador.

- **Tempos compridos, repetições mais escuras** (escolha do utilizador: «como na fita»). Numa máquina, Tempo
  comprido quer dizer fita a andar devagar, e a perda de agudos nas cabeças é pelo comprimento de onda
  gravado. A perda de agudos da Fita passa a subir e a descer com a velocidade: ao Tempo de referência
  (380 ms) é a da v0.62; com o dobro do Tempo, metade da frequência; com metade, o dobro. Medido com a Fita a
  35 %, aos 6 kHz na 1.ª repetição: −1,6 dB a 190 ms, −3,8 dB a 380 ms, −9,5 dB a 760 ms e −19 dB a 1,5 s.
  Sem Fita o Tempo não muda o tom; abaixo dos 35 % a velocidade conta menos (um delay quase limpo não
  escurece nos Tempos compridos).
- **A oscilação da afinação é a de uma máquina** (escolha do utilizador). A parte rápida (flutter) tem agora a
  forma medida numa máquina de bobinas por Chowdhury (DAFx 2019): a rotação do motor e os dois harmónicos
  seguintes, com os tamanhos e as fases medidos. A parte lenta (wow) deixou de ser regular: é um vaivém cujo
  ritmo deriva ao acaso, mais ruído lento; nunca se repete igual. O tamanho total ficou perto do que era
  (0,12 % a 35 %, 0,34 % a 100 %).
- **Um pouco de corpo nos graves** (escolha do utilizador). A cabeça de leitura realça os graves: até 3,5 dB
  entre os 60 e os 120 Hz (conforme a velocidade da fita), só com Fita (+1,3 dB aos 100 Hz a 35 %, +2,6 dB a
  100 %). Entra no som que sai, não no que volta à fita: as repetições ficam mais cheias sem crescerem nos
  graves a cada volta.
- **A saturação fica a leve** (escolha do utilizador): o modelo físico do artigo faz 16 vezes mais contas, e
  o processador é para os modelos NAM.
- **Saltos enormes do Tempo, exatos.** A leitura da fita passou a ser a conta do artigo de 2018: com cada
  amostra guarda-se a fita que já passou (em vírgula fixa, sem acumular erro) e procura-se por bisseção o
  sítio que está uma distância atrás. Antes a leitura só andava 24 amostras gravadas por amostra e ficava
  para trás quando o Tempo encurtava mais de 24 vezes. Medido: de 2 s para 30 ms, o som chega a menos de uma
  amostra do instante em que a fita andou a distância entre as cabeças.
- **Encurtar muito o Tempo já não cria agudos falsos.** O que está na fita sobe de tom e, ao passar de metade
  da frequência de amostragem, dobrava-se para os graves. Agora, com a fita a passar mais depressa do que
  quando se gravou, lê-se com um núcleo esticado pela razão das velocidades (até 16 vezes). Medido com 10 kHz
  na fita e o Tempo de 800 para 100 ms: o silvo abaixo de 1,5 kHz desce de −2 dB para −31 dB.
- CPU: cerca de 60 µs por bloco de 256 amostras em estéreo (o mesmo de antes).
- Fontes: Zavalishin e Parker, «Efficient emulation of tape-like delay modulation behavior» (DAFx 2018);
  Chowdhury, «Real-time physical modelling for analog tape machines» (DAFx 2019) e o código dele (GPLv3), de
  onde vêm a forma do flutter e a ideia do realce dos graves; nada foi copiado, o código é próprio
  (`Source/Delay.h`). Os tamanhos da oscilação, a perda de agudos de referência e o realce dos graves são
  escolhas minhas, por ouvir com a guitarra.

## Novidades da v0.62

O delay foi refeito (pedido do utilizador: «um delay em condições»; achava-o fraco, sem carácter, com falta
de qualidade e de envolvência). Passa a ser **um só**, modelado como uma máquina de fita com duas cabeças, em
estéreo. Saíram os modos (Digital, Fita, Analógico, Modulado e Reverso).

- **Uma fita com duas cabeças.** A distância entre a cabeça que grava e a que lê é fixa; o botão **Tempo**
  muda a velocidade do motor (com inércia). Por isso, mexer no Tempo com som na fita faz as repetições subir
  ou descer de tom durante uma volta, como numa máquina a sério (medido: 440 Hz gravados saem perto de uma
  oitava acima com o Tempo para metade e uma abaixo com o dobro), sem estalos.
- **Fita** (0 a 100 %, de origem 35 %): o carácter. A 0 % é uma máquina limpa (a repetição volta igual ao que
  entrou, amostra a amostra no tempo, e menos de 0,5 dB a menos aos 8 kHz). A subir, a afinação das
  repetições oscila (0,11 % a 35 %, 0,32 % a 100 %), os agudos perdem-se a cada volta (aos 6 kHz, −3,8 dB na
  1.ª repetição a 35 % e −15 dB a 100 %) e a fita satura quando se lhe dá com força.
- **Largura** (o antigo Ping-pong; de origem 50 %): são duas pistas, e cada repetição passa de uma para a
  outra. A 0 % ficam ao meio (iguais às do mono); a 50 % cada repetição cai para o seu lado (7,7 dB de
  diferença); a 100 % é um ping-pong. O volume das repetições é o mesmo em qualquer posição.
- **A cauda continua ao desligar** (já era assim: desligar só corta o que entra). Agora acaba sempre, mesmo
  com as Repetições acima de 100 % (desligado, não passam de 80 %), e o delay adormece sozinho quando a
  cauda se cala, em vez de a cortar ao fim de um tempo fixo.
- **Tudo à vista no pedal**: nove botões na cara (MIX, FEEDBACK, TIME, TAPE; LOW CUT, HIGH CUT, WIDTH,
  DIFFUSION, DUCKING) e a Sincronia em pílulas. O corte de graves vem a 100 Hz de origem.
- A primeira repetição já passa pelos filtros (antes só a segunda vinha mais escura), e a leitura da fita é
  de 3.ª ordem (Lagrange) em vez de a direito: menos agudos perdidos a cada volta.
- **Estados e presets de antes** (`PresetManager::delayDaV062`, uma vez): no programa, o delay Digital passa
  ao de agora (Fita 35 %, Largura 50 %, graves cortados a 100 Hz, só no que ainda estava como vinha); a Fita, o
  Analógico e o Modulado ficam com a quantidade de Fita que tinham de «Idade». Num programa de gravação, o
  Digital de antes fica limpo e ao centro (Fita 0 %), o mais perto possível do que soava.
- CPU: cerca de 60 µs por bloco de 256 amostras em estéreo com tudo ligado (pouco mais de 1 % do bloco).
- O modelo: a equação da fita (a distância entre as cabeças é o integral da velocidade entre o momento em
  que se gravou e o momento em que se lê), como em Zavalishin e Parker, «Efficient emulation of tape-like
  delay modulation behavior» (DAFx 2018). O código é próprio (`Source/Delay.h`). Os valores do wow, do
  flutter e da perda de agudos são escolhas minhas, não medidas de uma máquina.

## Novidades da v0.61

O ruído com os modelos NAM (queixa do utilizador: «mesmo com os NAMs, o ruído está miserável»). Medido com um
modelo de ganho alto dos exemplos do NAM (cerca de +55 dB de ganho com sinal fraco) e uma guitarra sintética
com pausas; os números são o nível à saída (dBFS RMS) nas pausas, com tudo de origem:

| À entrada | Sem gate | v0.60 | v0.61 |
| --- | --- | --- | --- |
| Chiado a −70 dBFS | −8,8 | −18 na 1.ª pausa, −52 depois | −82 |
| Zumbido da corrente (pico a −50 dBFS) e chiado a −72 | −9,6 | −10 (o gate nunca fechava) | −82 |
| Silêncio (só o modelo) | −52 (tensão contínua) | −52 | nada |

- **O gate aprende o zumbido da corrente.** O limiar automático só reconhecia o chiado; com bobinas simples (o
  zumbido bem acima do chiado) nunca aprendia o piso e o gate ficava aberto. Agora o que se repete de 20 em
  20 ms (50 Hz) ou de 16,7 em 16,7 ms (60 Hz) também é piso: o gate subtrai a chave de um período antes e, se
  sobra pouco, é zumbido (funciona com a corrente a 49,9 Hz). Uma nota ao pé de um harmónico da corrente (Sol2,
  Si3) não passa por zumbido (teste novo).
- **Fecha mais cedo.** A 1.ª vez basta meio segundo sem tocar para aprender o piso (era mais de um segundo), e
  o piso aprendido vai com o estado: da próxima vez que o programa abre (ou o projeto, ou uma exportação), o
  gate já arranca fechado. Depois de parar de tocar fecha em 0,1 a 0,3 s, como antes.
- **Fecha mais fundo.** Fechado, o gate tira 70 dB (eram 40) com a razão 12 (era 8); o limiar automático fica
  onde estava (13 dB acima do piso). Com um modelo de ganho alto, os 40 dB deixavam o ruído a −51 dBFS, que se
  ouvia. A descida continua suave (60 dB/s no mínimo): os últimos 30 dB demoram mais meio segundo.
- **Filtro de zumbido em Auto** (o de origem): liga-se sozinho, a 50 ou a 60 Hz, quando o gate reconhece o
  zumbido com a guitarra parada (cerca de 2 s), e fica até se mudar de placa. O painel do gate mostra
  «ZUMBIDO DE 50 Hz TIRADO». Continua a dar para o pôr à mão (Desligado, 50 Hz, 60 Hz).
- **A tensão contínua do modelo sai.** Um modelo NAM pode deixar uma tensão contínua à saída (−52 dBFS no
  modelo medido); passa a haver um passa-alto de 5 Hz à saída do modelo, como no leitor de referência do NAM.
  Sem modelo não atua (a guitarra passa direta, como sempre).
- **Quem já tinha o programa**: no programa (não num anfitrião, onde os projetos têm de soar como soavam), o
  estado da última vez e os presets guardados antes passam, ao abrir, ao gate de agora no que ainda estava
  como o de origem de antes: −70 dB e razão 12, filtro de zumbido em Auto e, se o limiar não saiu dos −60 dB,
  o limiar automático ligado (um estado de antes da v0.31 tinha ficado sem ele). Quem acertou o gate à mão
  fica como estava.
- `BactoneTeste --processa` aceita `nam:modelo.nam` e `ir:coluna.wav` (o modelo e a IR do canal que toca), para
  medir com um modelo sem montar um preset.
- **Por medir com uma guitarra a sério**: tudo isto foi medido com sinais sintéticos (chiado, zumbido com
  harmónicos, cordas dedilhadas). O zumbido de uma guitarra verdadeira muda quando ela roda e quando se tiram
  as mãos das cordas: se sobe 8 dB de repente, ouve-se (até −51 dBFS) durante cerca de 1,5 s, até o piso
  acompanhar. O zumbido por baixo das notas só sai até aos 400 Hz (o filtro); o resto fica.

## Novidades da v0.60

- **O amp nativo e a coluna nativa acabaram** (pedido do utilizador). O programa passa a ser o leitor de
  modelos NAM e de IR, com os pedais: cada canal (Clean, Crunch, Lead) toca o seu modelo NAM e a sua IR. Um
  canal sem modelo deixa passar a guitarra direta. Saíram os botões do amp nativo (Presença, Profundidade,
  Potência, ruídos, boost e gate do amp), as variações A/B, o painel «Coluna nativa», os quatro presets de
  fábrica «Amp Nativo …» (os ficheiros saem da pasta dos presets se ninguém lhes mexeu) e as ferramentas de
  afinar o amp do `BactoneTeste` (`--amp-nativo`, `--amp-regua`, `--compara-nam`, `--escuta`, `--coluna`).
  Os presets e os projetos antigos abrem na mesma: o que traziam do amp e da coluna nativos é ignorado.
- **A cabeça do amp é do canal com modelo.** Com um modelo NAM, o canal mostra a sua cabeça (Clean, Crunch,
  Lead) com o nome do modelo no visor e ‹ › a passar de modelo; sem modelo fica o cartão simples com «SEM
  MODELO · som direto».
- **A lista das IR em ecrã inteiro**, como a dos modelos: as pastas da biblioteca à esquerda (Todas, ★ Favoritas,
  Últimas usadas e cada pasta), a procura por nome ou pasta, um toque numa linha põe essa IR no canal (ouve-se
  logo, a lista fica aberta), duplo toque ou Enter fica com ela, ☆ marca as favoritas, e **SEM IR** tira a IR
  do canal. Abre-se em «Escolher IR» no painel da coluna.
- **A coluna é o último pedal da fila.** O botão «Coluna» do rodapé deu lugar a um pedal **COLUNA** no fim da
  fila do loop, ao lado do Looper: um toque abre (ou fecha) o painel da coluna à esquerda; a luz acende com a
  cabine ligada e uma IR no canal que toca. O painel ficou só com a IR: Escolher IR, Importar IR, Sem IR, os
  pisadores ‹ › e «A mesma coluna nos três canais». Numa janela estreita o pedal fica só com a largura do
  nome e a etiqueta «FIM DA CADEIA» sai, para os nomes dos outros pedais continuarem a caber.
- **Reverb sem os dois cortes.** O corte de graves e o de agudos da cauda ficam fixos a 100 Hz e a 1,2 kHz
  (os valores que o utilizador usava) e os dois botões saíram do pedal e do painel. Os presets antigos ficam
  com estes valores. Medido: o som é igual, amostra a amostra, ao do pedal da v0.59 com os botões nesses
  valores; contra o reverb sem cortes, a cauda fica mais escura (com a Mistura a 50 %, numa guitarra
  sintética, o reverb passa de −7,3 para −11,4 dB contra o som sem ele; entre 250 e 700 Hz fica na mesma).
- **«Procurar atualização» no rodapé** (só no programa): um toque pergunta ao site se há versão nova e, havendo,
  começa logo a descarregar e a instalar (dá para cancelar); se não há, diz «Já tens a última versão». Com
  uma versão nova já encontrada ao arrancar, o botão diz «Atualizar para a …». Uma compilação feita à mão
  (sem número) também procura, comparando as versões. Numa janela com menos de 1200 px de largura o botão
  diz só «Atualizar» e, abaixo de 1080, fica só a seta ↓ (com a dica), para o medidor da entrada caber.

## Novidades da v0.59

- **O MIDI learn funciona no programa.** O programa não ligava nenhum controlador MIDI sozinho, por isso o
  MIDI learn ficava à espera de uma mensagem que nunca chegava. Agora cada controlador MIDI que aparece fica
  ligado. Ao fazer MIDI learn, uma faixa no Palco diz o que está à espera («mexe num botão, fader ou pad do
  controlador»), avisa se não há nenhum controlador ligado e diz o que ficou aprendido; um toque nela cancela.
- **Mais ataque na palhetada no amp nativo.** No Crunch e no Lead o pré comia o golpe da palheta já com o
  Drive baixo; agora a resposta à palhetada começa no Drive 1 (antes no 4) e está toda no 7 (antes no 9), o
  golpe vai até 8 dB (antes 6) e o estalo dos agudos até +4,6 dB (antes +3,5). Golpe contra a nota no power
  chord de Mi, Drive 5: Lead A 3,3 → 6,5 dB, Lead B 4,6 → 7,5, Crunch A 4,5 → 7,0, Crunch B 3,7 → 7,8. A nota
  desce um pouco para o golpe ter lugar: o volume quase não muda. O Clean fica como estava até ao Drive 4.
- **O pedal aberto em Edit** ficou um pouco mais pequeno, afastado da borda esquerda e do fundo.
- **A coluna é um pedal.** O painel da coluna tem caixa de metal com parafusos, um visor com a coluna do canal
  escolhido, o interruptor **IMPORTADA | NATIVA** e dois pisadores em baixo, **‹ ANTERIOR** e **SEGUINTE ›**:
  com uma IR passam à anterior e à seguinte da biblioteca; com a coluna nativa mudam o tipo de coluna.
- **Dica:** se o aviso de clip da saída acende, baixa o Master do canal: com o master a 0 dB o limitador da
  saída ainda come metade do golpe (Drive 10: 4 a 5 dB contra 8 a 9 com o master a -10 dB).

## Novidades da v0.58

- **Reverb com três modos** («Modo» no painel do Reverb): **Hall** (o de sempre), **Sala** (curta, de 0,25 a
  1,2 s, com as primeiras reflexões — 10 de cada lado, de 4 a 50 ms —: dá espaço sem lavar o som) e
  **Ambiente** (a cauda cresce devagar depois da nota, com o pico ~0,5 s depois, ondula mais e dura 1,6 x a
  do Hall: para pads e ambiente). Soam ao volume do Hall; trocar a tocar não estala.
- **Difusão no delay.** As repetições vão-se desfazendo numa cauda, entre o delay e o reverb: a cada volta
  passam outra vez por quatro passa-tudos. O ataque continua no tempo. A 0 (de origem) fica como antes.
- **O volume do delay e do reverb volta ao da v0.56.** O «fraco» era a qualidade, não o volume.

## Novidades da v0.57

- **Delay com cinco modos.** Voltaram a Fita (oscila e escurece) e o Analógico (escuro e quente), tirados na
  v0.50, e há dois novos: **Modulado** (as repetições ondulam como um chorus; a «Idade / profundidade» diz
  quanto) e **Reverso** (cada pedaço do tempo do delay toca ao contrário). Escolhem-se no painel do Delay, em
  «Modo». Os presets antigos com a Fita ou o Analógico voltam a ter a voz deles e soam como na v0.49.
- **Delay e reverb mais fortes.** As repetições estavam baixas: com a Mistura a 100 % a 1.ª repetição sai
  agora 3,5 dB acima do som direto (1,5 x). O reverb subiu 2,2 x (+7 dB): com a Mistura a 50 % já soa quase tão alto como o som direto.
- **Coluna nativa: o aviso resolve-se ali.** Quando a coluna não soa porque o modelo NAM está marcado «com
  cabine», o painel tem um botão para o marcar sem cabine (e para ligar a cabine ou tocar o canal certo).
  Escolher uma IR ou a coluna nativa no menu da cabine também o marca sozinho.
- **Pedais pequenos em metal escovado**, com uma faixa da cor do pedal em cima.

## Novidades da v0.56

- **Mais folga à saída no Clean e no Crunch nativos.** Do Drive 4 ao 10 o Clean A subia 14,8 dB (o B e o
  Crunch A ~5 dB) e com o Master a 0 batiam no limitador da saída, que comia o golpe da palheta. A subida
  fica em ~2,5 dB e o nível desceu 1,5 dB no Clean e 3 dB no Crunch. Golpe com o Master a 0 e o Drive a 10:
  Clean 2,0 → 4,2 dB, Crunch 1,7 → 3,4 dB (como o Lead, 4,3). Com o Drive a 4 ficam perto de um NAM.
- **Coluna nativa: o Nível mexe no volume.** Com um micro só, o Nível e a Fase não faziam nada (o volume da
  coluna acerta-se sozinho, e a fase de um micro sozinho não se ouve). Agora o Nível do micro mais alto é o
  volume da coluna (a 0 dB fica o de uma IR, como antes) e a «Fase invertida» só aparece com dois micros ou
  mais. O painel avisa quando a coluna desse canal não está a soar: cabine desligada, canal sem modelo,
  modelo marcado com cabine, ou outro canal a tocar.
- **Passar de IR com ‹ ›.** No painel da Coluna, o nome da IR do canal fica entre duas setas: ‹ volta à
  anterior e › passa à seguinte da biblioteca (dão a volta nas pontas), com «2 de 5» por baixo.
- **A cara do amp com interruptores e também com um modelo NAM.** Os dois canais que não tocam escolhem-se
  com interruptores de alavanca (eram botões). Um canal com um modelo NAM tem a cara desse canal, com o nome
  do modelo no visor e ‹ › a passar de modelo (antes só o amp nativo a tinha).
- **Panic Attack com seletores.** Saíram o BASS, o MID e o FREQ da cara (ficam em «Todos os ajustes»); a voz
  (SMOOTH, MID, TRANSP., CLASSIC, CUT) e os díodos (SILICON, GERMANIUM, LED, ASYM.) escolhem-se em dois
  seletores rotativos: um toque no bico passa à seguinte, ou toca-se no nome.

## Novidades da v0.55

- **Menos aliasing no amp nativo.** Com o Drive alto e notas agudas, os andares que mais distorcem
  dobravam harmónicos altos para baixo (um chiado áspero, sem afinação). Agora esses andares correm ao
  dobro: de origem a 8x (o V2 do Crunch A e do Lead A; o V2 e o V3 do Crunch B e do Lead B) e, na poupança
  de CPU, a 4x. Medido até aos 16 kHz, com o Drive a 10: notas agudas −69,7 → −84,3 dB a 4x e −59 → −69,5
  dB na poupança; um seno de 7,7 kHz −64,5 → −75,5 dB. A poupança gasta agora 43 % da 4x (era 48 %).
- **A coluna nativa com o corpo das verdadeiras.** Comparada com respostas de colunas 4x12 reais (micro
  dinâmico perto do cone), tinha um buraco de 4 a 7 dB entre 300 e 640 Hz (o corpo), outro de 5 dB nos
  2,5 kHz e graves de baixo a mais. Os três altifalantes ganharam médios-graves e presença; a 4x12 tem a
  ressonância a 110 Hz; as abertas cancelam menos os graves; a 4x10 tem menos graves. O desvio da 4x12
  passou de 3,6 para 0,9 dB (média, 100 Hz a 6,4 kHz). O volume fica igual (a coluna acerta-o sozinha).
- **O gate do Lead deixa a nota morrer.** Com o Drive alto a nota ainda se ouvia (−30 dB) quando o gate
  fechava, e cortava-a em 80 ms. Agora, na cauda de uma nota, o gate vai fechando com o nível (abaixo do
  limiar o ganho desce três vezes mais depressa do que a guitarra) e só fecha de todo 20 dB abaixo: no
  máximo 4,6 dB em 50 ms, em vez de 7. Entre notas cala como antes.
- `BactoneTeste --amp-aliasing`, `--amp-sustain` e `--coluna-ir pasta` medem o aliasing de cada canal, o
  fim de uma nota longa e despejam as respostas da coluna nativa.

## Novidades da v0.54

- **O amp nativo responde à palhetada.** Com o ganho alto o pré cortava o golpe da palheta à altura do
  resto da nota, e palhetar mais forte quase não se notava. Agora o amp ouve a guitarra à entrada e, a
  seguir à potência, cada golpe ganha uns dB durante umas dezenas de ms (mais quanto mais forte) e a nota
  sai mais alta quando se palheta com mais força. Cresce com o Drive: nada até ao 4 (o de origem, os
  presets soam igual), tudo do 9 para cima. Medido com o power chord de Mi (golpe contra a nota / forte
  contra fraco, Drive 10): Lead A 3,0 → 6,2 dB e −0,2 → 3,5 dB; Crunch B 3,3 → 6,5 dB e −1,8 → 2,2 dB;
  Crunch A 3,5 → 6,9 dB e 0,4 → 4,2 dB.
- **O estalo da palheta.** No golpe os agudos (acima de ~1,5 kHz) também sobem uns dB, como num bom amp
  com o ganho alto: Lead B 0,3 → 2,0 dB, Lead A 1,6 → 2,7 dB, Crunch A 2,2 → 3,7 dB (2 a 6 kHz no golpe
  contra a nota, Drive 10).
- **O Clean A já não dispara com o Drive.** Do 5 ao 10 subia 10 dB e ia parar ao limitador da saída, que
  lhe comia o ataque; agora sobe 3,5 dB (a saturação é a mesma). Os outros sobem até 3 dB.
- **Dica:** se o aviso de clip da saída acende, baixa o Master do canal: o limitador da saída achata o
  golpe da palheta. Com o Crunch e o Clean de Drive alto e o Master a 0 dB ainda lá chegam.
- `BactoneTeste --amp-ataque` mede o golpe, o brilho e o toque de cada canal, e o que sobra depois da
  cadeia toda.

## Novidades da v0.53

- **O amp nativo tem cara.** Com o amp nativo, o cartão do amp é uma cabeça de amplificador desenhada,
  uma para cada canal: **Clean** com tolex creme, placa prateada e visor azul; **Crunch** com tolex escuro
  gasto, cantos de cobre, placa champanhe e visor laranja; **Lead** toda preta, com letras douradas e
  visor vermelho. Na placa ficam os outros dois canais (um toque escolhe), a luz do canal, o visor (o nome
  do canal e a variação, com ‹ ›; um toque abre a lista dos modelos) e os seis botões. Com um modelo NAM
  volta o cartão de sempre.
- **A coluna tem um painel próprio.** O cartão da coluna ao lado do amp saiu (o amp fica com a largura
  toda); o botão **Coluna**, no rodapé, abre à esquerda os três canais lado a lado, cada um com o desenho
  da coluna, a IR ou a coluna nativa. Escolher um canal no painel não muda o que está a tocar. Por baixo:
  IR | NATIVA, Escolher IR, Importar IR, Sem IR, Ajustar a nativa ›, **«A mesma coluna nos três canais»**
  e, na faixa de baixo, **Copiar para o …** os outros dois canais.
- **Os pedais das filas são mini pedais vistos de frente**, cada um com a sua cor, um LED vermelho quando
  está ligado, o nome e o interruptor. Os pedais desenhados que abrem à esquerda ficam como estavam.
- **O Overdrive volta a ser o da v0.49**: na cara do Panic Attack voltam BASS, MID e FREQ, e em «Todos os
  ajustes» voltam Aperto, Mistura, Alimentação e Qualidade, com o som dessas versões.
- `BactoneTeste --captura … --canal N` escolhe o canal que toca (para as capturas das caras).

## Novidades da v0.52

- **Amp nativo com mais ganho, mais corpo e mais folga** (nos três canais). Do 5 ao 10 do Drive a
  guitarra entra mais forte no primeiro andar: até +3 dB no Clean e +4 dB no Crunch e no Lead, a 10; até
  ao 5 o Drive fica como estava. **Crunch A**: o cátodo do 1.º andar a 150 Hz (era 250: mais graves), menos
  sag (0,4, era 0,7: comprime menos, mais folga), Ressonância até 1,0 e +2 dB à saída; a 10 do Drive
  distorce mais com o volume da guitarra baixo (-7,8 dB contra -10,2 dB) e soa 3 dB mais alto. **Lead A**:
  o cátodo de V1 a 600 Hz (era 700), o Miller de V2-V4 mais baixo (6; 5,5 e 4,5 kHz; eram 10, 7 e 6 kHz)
  e os acoplamentos de V2 e V3 a 60 e 35 Hz (eram 100 e 50): a 10 do Drive +1,9 dB de graves e -1,1 dB
  de agudos (3,5 a 8 kHz) num acorde, menos fino. **Crunch B e Lead B**: Ressonância até 1,0 e +2 dB à
  saída. Com a poupança de CPU, o Crunch B e o Lead A passam a ter o 2.º andar a 4x (com mais ganho o 2x
  fazia aliasing). Contra os modelos NAM de referência: Clean -0,9 dB, Crunch +1,3 dB, Lead +1,9 dB.
- `BactoneTeste --amp-corpo`: volume, distorção, folga e as bandas de um acorde em cada canal e variação,
  ao 0, 3, 5, 7 e 10 do Drive (`TD_CORPO="canal,variação"` só para um).
- Os testes da coluna nativa medem com o master a -12 dB: a 0 dB o amp nativo com a coluna já encostava
  ao limitador da saída, que fazia agudos e dobrava os picos.

## Novidades da v0.51

- **Abrir um pedal é mais rápido.** Nas filas, segurar um pedal 0,35 s (era 1 s) abre-o à esquerda,
  sem o ligar nem desligar; durante esse tempo enche-se uma barra fina em cima da pílula (antes a
  pílula escurecia). Um toque continua a ligar e desligar.
- **As definições da coluna estão no cartão da coluna**, ao lado do amp (antes um toque abria-as no
  painel de baixo): o LIGADO/DESLIGADO da cabine, a IR do canal que toca e os botões **Escolher IR**,
  **Importar IR**, **Sem IR** e **Nativa ›** (a coluna nativa). No aspeto clássico vêem-se também as IR
  dos outros dois canais e, com a coluna nativa, a coluna, o altifalante e os micros. Um toque no resto
  do cartão abre a lista das IR. No Live mode só fica o LIGADO.
- **Código mais limpo, o mesmo som.** Saiu o processamento dos comandos que deixaram os pedais na v0.50
  (os tipos de reverb e de delay, a mola, o shimmer, o amortecimento, os tipos e a saturação do Boost, os
  Graves, Médios, Mistura, Aperto, Alimentação e Qualidades do Overdrive, e o Tom, a Cor, as duas abaixo
  e o Trinco do Octaver; estão no histórico do Git). Medido contra a v0.50: o som é o mesmo, amostra a
  amostra. A ligação dos pedais por cabos ficou para depois.
- **Escolher o amp ficou claro.** A lista do amp chama-se «AMP DO CLEAN» (etc.) e mostra por cima o que
  está a tocar e três escolhas lado a lado, uma acesa: **AMP NATIVO**, **MODELO NAM** e **SEM AMP**. Com o
  amp nativo, a lista dá lugar às duas variações dele; MODELO NAM volta ao modelo que o canal tinha.
- **Octaver Clássico refeito.** Passa a seguir as notas como o Moderno (que fica igual) e tem a oitava abaixo
  quase quadrada e arredondada, como os pedais analógicos. A oitava acima já não sai suja (54 dB acima do
  resto; eram 13 dB) e entra em 6 ms (eram 40 ms). Os três pés do Octaver no ecrã passam a **ficar ligados
  com um toque** (na v0.50 só soavam enquanto se segurava); o teclado (4, 5, 6) e o MIDI continuam a segurar.
- **Boost sem o Foco** (fica a meio) e com **Agudos que se ouvem**: ±12 dB acima de 1,2 kHz (eram ±10 dB a
  3,2 kHz, que o amp e a coluna quase não deixavam passar).
- **O Tom do Overdrive vai muito mais longe**: a 5 o som de sempre; a 0 tira 12 a 18 dB a 3 kHz e a 10 junta 10 a 11 dB
  (antes mexia uns poucos dB).

## Novidades da v0.50

- **Cada pedal só com os comandos do desenho.** Saíram os que já não estavam nos pedais desenhados:
  - **Overdrive**: DRIVE, TONE, LEVEL, VOICE e DIODE (sem graves, médios, aperto, mistura,
    alimentação nem qualidade). A cara do pedal foi redesenhada só com os três botões.
  - **Boost**: LEVEL, TONE e FOCUS (o tipo fica o Standout Mid; sem graves, saturação, mistura nem
    alimentação).
  - **Octaver**: sem a segunda oitava abaixo, o tom, a cor e as teclas Segurar/Trinco.
  - **Delay**: só o Digital (sem a Fita, o Analógico e a idade).
  - **Reverb**: só o Hall (sem a Sala, o Plate, a Mola, o amortecimento e o shimmer).
- **Os presets antigos continuam a abrir** e soam perto do que soavam: o reverb passa ao Hall com o
  Tamanho que dá a mesma cauda e o pré-atraso que dá o mesmo atraso (as salas mais curtas que o Hall
  mais curto ficam no mínimo; a Sala e o Plate ficam a menos de 1 dB, a Mola com menos Mistura); a Fita e o Analógico passam ao Digital com o Corte de agudos mais
  abaixo (a Fita fica perto; o Analógico fica mais brilhante, porque o corte do Digital só escurece
  da segunda repetição em diante); o resto fica no valor de origem.
- Presets de fábrica: «Pad Shimmer para o Hold» passou a **Pad Hall para o Hold**, «Delay de Fita
  com Ducking» a **Delay Escuro com Ducking** e «Boost Cozy e Delay Analógico» a **Boost e Delay
  Escuro**; os que tinham a Sala ou o Plate ficaram com o Hall da mesma cauda.

## Novidades da v0.49
- **Pedais desenhados.** Segurar um pedal abre-o à esquerda, por baixo do amp, desenhado como um pedal a sério
  (as filas passam para a direita, com as etiquetas ao alto). Nove têm desenho próprio: Smart Torque (compressor,
  com o VU da redução de ganho), Chunky Brother (octaver), Panic Attack (overdrive), Spark Plug (boost), Seven
  Sisters (EQ), Peer Pressure (chorus), Syncope (tremolo), Promnesia (delay, com o visor do tempo, SYNC e TAP) e
  Narcissist (reverb, com FREEZE). Os outros têm uma cara simples com os botões em grelha. Os botões são iguais aos
  do amp e mostram o valor por baixo («4.0 kHz», «25 %», «380 ms»); arrastar, roda do rato, duplo clique repõe,
  clique direito para o MIDI learn; o footswitch liga e desliga. O painel de baixo só tem o que não está no pedal.
- **EQ gráfico de 7 bandas** (uma oitava cada, 100 Hz a 6,4 kHz, ±15 dB). Saem o de 5 e o de 10 bandas: os presets
  antigos passam às 7 com a mesma curva.
- **Reverb com corte de graves e de agudos** na cauda, e o **Ping-pong do Delay** passa a botão (0 a 100 %).
- **Só em inglês**, o programa e o site (tonedraw.com/pt/ leva à página inicial).
- **O Fuzz saiu, por agora.** Já não aparece nas filas, no «＋», nos atalhos do teclado nem no pad MIDI, e não
  processa (nem acrescenta latência), mesmo que um preset antigo o traga ligado. Os presets «Fuzz com Oitava» e
  «Oitava Classica Suja» ficam, sem o fuzz. O código ficou: volta quando se quiser (`fuzzDisponivel`).
- **Afinador mais claro.** No ecrã inteiro, uma seta grande de cada lado da nota acende do lado em que se está
  (as duas a verde quando está afinado), «BAIXO: APERTA A CORDA» / «ALTO: ALIVIA A CORDA» por baixo dos cents, e a
  agulha tem escala com números (−50 a +50), a zona afinada (±3) a verde e a de ±15 a âmbar. No afinador pequeno da
  barra de cima, a mesma escala com o meio marcado, um marcador grosso e «−4 cents · APERTA».

## Novidades da v0.48
- **Boost de alta qualidade, com mais opções.** Os 5 tipos de sempre soam como antes (e os presets também); há 4
  tipos novos e 5 botões novos:
  - **Germanium Hi** (treble booster de germânio: corta os graves, empurra os agudos e satura sempre um pouco, com
    harmónicos pares), **Tight** (tira os graves antes de um amp de muito ganho, mais definição), **Transparent**
    (quase plano, para empurrar o amp sem mudar o timbre) e **Tape Pre** (o pré de um eco de fita: brilho largo e um
    pouco de saturação). Os quatro soam ao volume do Standout Mid com o mesmo Nível (±0,4 dB).
  - **Saturação** (0 a 10): um andar que satura de verdade, com a curva do tipo, calculado a 4x (sem aliasing: −84 a
    −98 dB com ela a fundo); rodá-la quase não mexe no volume (≤ 0,9 dB). Fica antes do Nível: o Nível é o volume.
  - **Alimentação** 9 V / 18 V (a 18 V há mais folga: satura mais tarde e mais limpo), **Graves** e **Agudos**
    (±10 dB a 120 Hz e a 3,2 kHz, a 5 não mexem) e **Mistura** (o boost com o som de antes do pedal, em paralelo).
  - Com tudo neutro (Saturação 0, Graves e Agudos a 5, Mistura 100 %) o Boost é o de antes, amostra a amostra. Com a
    Saturação a entrar, o som atrasa 0,125 ms (o andar a 4x). Ver docs/dsp/03-overdrive-boost.md.

## Novidades da v0.47
- **Octaver com um seguimento muito mais firme** (uma nota de cada vez, nos dois modos). O **Clássico** deixou de
  saltar e engasgar nas cordas graves: em vez de contar as passagens por zero da guitarra, segue um relógio tirado
  da própria nota por um filtro afinado a ela, e o volume acompanha a guitarra. Medido com DI de um utilizador:
  na palhetada nas cordas graves passou de 34 % para 98 % de tempo na oitava certa, na nota forte de 89 % para
  99,5 %. O **Moderno** ganhou um terceiro detetor, curto, e já não salta de oitava por um harmónico passageiro
  (solo de 94 % para 96 %). O Clássico gasta um pouco mais (~1,4 % de CPU). Ver docs/dsp/02-octaver.md.
- **Os botões dos pedais começam a meio** (50 % do curso; num botão com o centro noutro sítio, esse centro): por
  exemplo o Boost em +12 dB, o Delay e o Reverb com a mistura a 50 %, o Arpejo a −20 dB. Ficam como estavam o
  gate, o amp, o intervalo do Pitch e o que ligaria um efeito a mais ou cortaria som (duas oitavas abaixo,
  shimmer, ducking, pré-atraso, as misturas em paralelo, os filtros do delay, os EQ).
- **O que se mexe fica**: ao fechar o programa e voltar a abrir, os botões estão como ficaram. Da primeira vez que
  se abre a v0.47, os botões dos pedais que ainda estavam no valor de origem passam a meio; os que o utilizador
  tinha mexido ficam. Os presets (de fábrica e do utilizador) e as sessões gravadas num anfitrião soam como antes.

## Novidades da v0.46
- **Amp nativo menos brilhante e com mais corpo**, afinado contra três capturas NAM de amps verdadeiros, com DI
  gravadas por um utilizador: o Clean A e o Crunch A deixam de ter o condensador de brilho (com o Drive a 4 davam
  9 a 12 dB a mais acima dos 3 kHz) e o Crunch A ganha graves; o Lead A fica com os médios cavados e graves cheios.
  A resposta de frequência ficou a 1,8–2,5 dB das capturas (antes 6,4–8,2 dB). Para o ganho das capturas de amps
  no máximo, o Drive do Crunch e do Lead perto do 10. As variações B não mudaram. Ver docs/dsp/05-amp-nativo.md.
- **`BactoneTeste --processa`** aceita `nativo:0,1,2` e `coluna-nativa:N` (passar uma DI pelo amp e a coluna nativos).

## Novidades da v0.45
- **Coluna nativa no Windows**: com o breakup, 3 micros com sala gastam ~26 µs por bloco de 256, o mesmo que
  uma IR de 500 ms (no Windows a convolução é rápida); o teste só exige menos de 60 µs.
- **Amp nativo mais perto de um verdadeiro**: no Crunch e no Lead, um seguidor de cátodo antes do tone stack
  (comprime e satura macio, assimétrico, quando se puxa: +1,5 a +2,4 dB de 2.º harmónico com o Drive a 4; o
  volume fica onde estava). No painel do canal («Ajustar ›», grupo Potência), dois botões novos, globais:
  **Retificador** (Díodos, o de sempre; Válvula: mais sag, ataque mais macio, recupera devagar) e **Tipo** do
  andar de potência (Do canal, o de sempre; Britânica: médios à frente, parte cedo; Americana: muita folga,
  graves firmes; Classe A pequena: comprime cedo, 2.º harmónico), todos ao volume do canal (0,02 dB) e sem
  estalos a trocar. Os presets e estados antigos abrem com Díodos e Do canal; **o Crunch e o Lead soam um pouco
  diferentes** por causa do seguidor de cátodo.
- **Poupança de CPU**: no Crunch B, o andar da polarização vai a 4x também na poupança; o aliasing a 2x desceu
  de −50 para −60 dB (custa ~10 µs por bloco).
- **Coluna nativa**: o altifalante parte-se quando o amp vai muito alto (o curso do cone, os picos e a bobina a
  aquecer; o vintage antes, o moderno depois), com o botão **Breakup** (5 de origem: com o volume normal não
  muda nada). Os vizinhos das colunas de 2 e 4 altifalantes passaram a seguir a diretividade de um cone: a 4x12
  com o micro a 30 cm já não cava 6,5 dB perto de 1 kHz (−2,6 dB), e **essas colunas soam um pouco diferentes**
  (até ~1,5 dB) também de perto.
- Pormenores e medidas em `docs/dsp/05-amp-nativo.md` («v0.45») e `docs/dsp/07-coluna-nativa.md`;
  `BactoneTeste --amp-real` mostra as medidas (seguidor, retificador, tipos, toque, aliasing a 2x por andar).

## Novidades da v0.44
- **Coluna nativa, sem IR** (por canal; no cartão da coluna, «Coluna nativa ›», ou no menu da coluna «Coluna nativa
  (sem IR)…»): seis colunas (1x12 aberta, 2x12 aberta e fechada, 4x12 fechada, 4x10 fechada, 1x10 pequena), três
  altifalantes (clássico de médios, moderno, vintage suave), sala, e um a três micros (dinâmico, condensador, de
  fita). Cada micro arrasta-se no altifalante desenhado: de frente, do centro (brilhante) à borda (escuro); de
  lado, a distância (0 a 30 cm: menos graves de proximidade e chega mais tarde) e o ângulo (perde agudos). Com dois
  micros a distâncias diferentes faz-se o pente de um estúdio; «Alinhar os micros» tira-o, «Fase invertida» muda-o.
  A IR continua: escolhe-se uma ou outra; os estados e presets antigos abrem com a IR, iguais. Volume como o de uma
  IR (as colunas e os micros a 0,6 dB uns dos outros com a guitarra sintética); muda-se a tocar sem estalos; CPU
  ~20 µs por bloco de 256 com 3 micros e sala (uma IR de 500 ms ~31 µs no Windows, ~70-90 µs em Linux). Os 4 presets de fábrica do amp nativo
  passam a usá-la (Limpo 2x12 aberta, Blues 1x12 aberta, Rock e Alto Ganho 4x12 fechada). Pormenores em
  `docs/dsp/07-coluna-nativa.md`; `BactoneTeste --coluna` mostra as curvas.

## Novidades da v0.43
- **Painel de cada canal mais arrumado** («Ajustar ›» do Clean, Crunch e Lead): os botões do amp nativo só
  aparecem com o amp nativo ligado nesse canal (ligar ou desligar refaz o painel), em grupos com título — Tom
  (Presença, Ressonância), Potência, Ruído (Chiado, Zumbido) e Boost e gate (Boost, Nível; o Gate e o Limiar só no
  Lead). Os nomes do painel seguem a língua da interface (em português, «Graves», «Botões por canal», «Cabine
  ligada», «Chiado»…; em inglês, «Bass», «Knobs per channel», «Cabinet on», «Hiss»…). Num ecrã estreito (um
  telemóvel ao alto, 430 px) os painéis encolhem para três cartões por fila, as ações vão duas a duas, e a grelha
  rola quando não cabe.
- **Drive baixo no amp nativo**: com o Drive a 0 o som já não cai ~17 dB; fica 2 a 5 dB abaixo do Drive a 4 e sobe
  sempre com o botão. **Os presets com o Drive abaixo de 4 soam um pouco mais altos do que antes**; do 4 ao 10
  nada muda.
- **Poupança de CPU com mais agudos**: os andares do amp nativo que ficam à taxa de fora deixaram de cortar a
  oitava dos 16 kHz (2x contra 4x: de 5 dB para 1,1 dB de diferença), sem gastar mais. O aliasing a 2x fica como
  estava (pior −51 dB, Crunch B): o objetivo de −58 dB não se atingiu (ver `docs/dsp/05-amp-nativo.md`).
- **«Compensar a latência do amp nativo»** (Estilo › Desempenho, desligada por omissão): diz ao programa de
  gravação as amostras do amp nativo (6; 4 na poupança de CPU), para ficar alinhado com as outras pistas. Só muda
  a latência ao ligar ou desligar a opção, nunca ao trocar de canal; fica nas definições de áudio do programa.
  Desligada, nada muda.

## Novidades da v0.42
- **Amp nativo mais perto de um amp a sério** (medido com a guitarra sintética; `BactoneTeste --amp-nativo`;
  pormenores em `docs/dsp/05-amp-nativo.md`):
  - **Menos aliasing**: antiderivada de 2.ª ordem nos triodos e no andar de potência. Com o Drive a 10, a pior
    componente fora dos harmónicos desce de -49,6 para -81 dB no Lead a 4x (de -34,5 para -60 dB a 2x, na poupança
    de CPU); Clean e Crunch ficam abaixo de -78 dB a 4x e de -57 dB a 2x. CPU do Lead a 4x: ~170 → ~230-250 µs por bloco
    de 256 (Clean e Crunch quase iguais; continua ~6 vezes abaixo de um NAM standard).
  - **Andar de potência**: transformador de saída que satura nos graves (3.º harmónico 13-20 dB mais alto a 50 Hz
    do que a 100 Hz), distorção de cruzamento do push-pull (mais harmónicos ímpares a tocar baixo) e a impedância da
    coluna (ressonância a 85-100 Hz, subida nos agudos) dentro da realimentação: com os botões a meio, +2,7 a
    +3,6 dB a 100 Hz e +2,1 a +2,6 dB a 5 kHz. A **Presença** e a **Ressonância** passam a agir em cima dessa curva,
    como num amp (de 0 a 10: +1,9 a +3,6 dB, sem mexer a 1 kHz).
  - **O Lead limpa com o volume da guitarra**: THD com o Drive a 6 de -8,8 dB (guitarra no máximo) para -17,9 dB
    (a -20 dB); antes -7,7 e -7,0. Sustain igual. Blocking dos condensadores de acoplamento medido (o ponto de
    repouso desliza e volta em ~15 ms).
  - **Condensador de brilho no Drive** (Clean 200 pF, Crunch 120 pF): com o Drive baixo, muito mais agudos; com o
    Drive no máximo, desaparece (Clean, 3 kHz contra 200 Hz: 21 dB a 2, 10 dB a 10).
  - Volumes com o Drive a 4 e 10 iguais (±0,3 dB). **Com o Drive a 0 os três canais ficam ~10 dB mais baixos**:
    o potenciómetro quase a zero corta, como num amp.
  - A latência do amp nativo (6 amostras, 0,125 ms) continua sem ser dita ao anfitrião: compensar dentro do amp
    seria um atraso negativo e a única correção exata é reportá-la (ver a documentação).
- **Duas variações em cada canal do amp nativo** («AMP NATIVO A · …» no «Ajustar ›» do canal, «Variação A/B» no
  menu do amp, e no cartão): Clean A redondo / B médio (parte mais cedo), Crunch A clássico / B apertado (mais ganho,
  graves secos), Lead A moderno / B vintage (menos ganho, graves soltos). Volumes iguais (±0,3 dB com o Drive a 4);
  troca a tocar sem estalo. Os presets antigos e os de fábrica abrem com a A.
- **Chiado e zumbido das válvulas** (opcionais, a 0 por omissão; «Ajustar ›»): até −70 dBFS com o botão a 10,
  zumbido de 50 Hz com harmónicos; passam pelo gate. A 0, silêncio digital.
- **Boost à frente do pré** (médios e agudos, até +12 dB) e **gate próprio do Lead** (depois do pré, com histerese:
  não corta o fim das notas), desligados por omissão.
- **Poupança de CPU mais leve no amp nativo**: só os andares que distorcem vão a 2x; ~30 % menos CPU e soa ainda
  mais perto da 4x (±0,1 dB de volume).
- **4 presets de fábrica com o amp nativo**: «Amp Nativo Limpo», «Amp Nativo Blues», «Amp Nativo Rock» e «Amp Nativo
  Alto Ganho» (em inglês Native Amp Clean/Blues/Rock/High Gain). Ligam o amp nativo no canal do preset e, como os
  outros, deixam os modelos e as IR dos canais como estavam: a coluna é a IR do canal (sem ela, soa sem coluna).
  Os presets antigos soam como antes.
- **Ferramentas para afinar o amp nativo** (só no `BactoneTeste`, não mudam o programa; ver
  `docs/dsp/06-comparar-e-escutar.md`):
  - `BactoneTeste --compara-nam modelo.nam --canal crunch [--ir ir.wav] [--afinar]` mede um modelo NAM e um
    canal do amp nativo com os mesmos sinais (resposta de frequência em 26 terços de oitava, harmónicos 2.º-5.º
    de 110/220/440 Hz a -30/-18/-6 dBFS, curva de compressão, envolvente de uma nota) e escreve um relatório em
    markdown com as diferenças, uma distância em dB e quanto mexer no Master. Com `--afinar` procura (o Drive e
    depois Nelder-Mead, determinístico) os botões do canal que mais aproximam o nativo do NAM e diz os valores.
  - `BactoneTeste --escuta [--saida pasta] [--di di.wav] [--nam modelo.nam] [--ir ir.wav]` grava cinco frases
    fixas da guitarra sintética (acordes abertos, power chords abafados, notas agudas com vibrato, uma frase de
    lead, um ataque forte) por cada canal, em WAV 48 kHz/24 bits ao mesmo volume, com nomes que não mudam
    (`crunch-power-chords.wav`) e um `LEIA-ME.txt`: para comparar versões de ouvido.

## Novidades da v0.41
- **Amp nativo: um amp de válvulas sem modelo NAM, com três canais (Clean, Crunch, Lead).** Em cada canal
  escolhe-se um modelo NAM **ou** o amp nativo: botão «AMP NATIVO» na lista dos modelos (ao lado de «Sem
  modelo»), «Amp nativo (sem NAM)» no menu do amp e «AMP NATIVO» no «Ajustar ›» do canal. O cartão do amp diz
  «AMP NATIVO · sem NAM»; a IR de cabine do canal aplica-se como com um NAM que precisa dela. Escolher um modelo
  NAM (ou «Sem modelo») volta ao NAM; o modelo do canal fica carregado. Nunca liga sozinho: os presets e estados
  antigos abrem como estavam (um preset com modelos e sem amp nativo volta ao NAM; os de fábrica, sem modelos,
  deixam o canal como está). Guarda-se no preset e no estado do plugin (`nativo0..2`).
  - **O circuito** (ver `docs/dsp/05-amp-nativo.md`): triodos 12AX7 com o modelo de Koren resolvidos contra a reta
    de carga (curvas numa tabela feita no arranque), corrente de grelha a prender os picos e a deslocar o ponto de
    repouso (bias shift), condensadores de acoplamento, cátodo e Miller entre andares, o tone stack passivo de Yeh
    e Smith com componentes próprios em cada canal, e o andar de potência push-pull com «sag», realimentação
    negativa, Presença e Ressonância. Clean: 2 andares, com brilho e muita folga. Crunch: 2 andares, muito
    dinâmico. Lead: 4 andares, graves apertados e médios à frente. Sobreamostragem 4x com anti-aliasing por
    antiderivada; 2x com a Poupança de CPU.
  - **Botões:** Drive, Graves, Médios, Agudos e Master do canal (os mesmos do NAM); o Gate é o mesmo. Três novos,
    **Presença, Ressonância e Potência**, no «Ajustar ›» dos canais, partilhados pelos três canais e só para o amp
    nativo (parâmetros novos no fim da lista: `amp_presence`, `amp_depth`, `amp_power`, a 5).
  - **Volumes** (frase da guitarra sintética, sem cabine, Drive 4, contra um NAM WaveNet standard): Clean −0,4,
    Crunch +0,6, Lead +0,5 dB. Trocar NAM ↔ Nativo a tocar faz um crossfade de 40 ms.
  - **CPU** (bloco de 256 a 48 kHz, Linux): Clean 125-135, Crunch 124, Lead 175-183 µs a 4x; 58-82 µs a 2x. Um NAM
    WaveNet standard gasta 1360-1470 µs e um A2 365 µs.
  - **Aliasing** com o Drive a 10 (senos de 3 e 4,5 kHz, o que sai fora dos harmónicos): 4x Clean −70,6 / −74,7,
    Crunch −73,1 / −64,9, Lead −56,5 / −49,6 dB; 2x até −34,5 dB (Lead a 4,5 kHz).
  - **Dinâmica** (THD de um Lá de 220 Hz, picos a −6 dBFS, com o volume da guitarra todo / −12 / −20 dB): Clean
    Drive 4 −26,6 / −39,8 / −47,3 dB (Drive 10 −6,5 / −22,3 / −31,2); Crunch Drive 4 −13,4 / −26,4 / −35,2, Drive 6
    −10,2 / −17,6 / −26,9; Lead Drive 6 −7,7 / −8,4 / −7,0 (satura com qualquer volume).
  - **Tone stack** (0 → 10): Graves a 100 Hz +10,8 (Clean), +8,9 (Crunch), +3,6 dB (Lead); Agudos a 3 kHz +21,8,
    +9,9, +3,9 dB; Médios a 400 Hz +10,6, +2,7, +2,6 dB. A meio, os médios do Clean ficam 11 dB abaixo dos extremos
    e os do Lead 2,5 dB. O digital segue o analógico (Crunch, com pouco sinal: 8,9 / 9,9 dB nos dois).
  - **Latência:** a do amp nativo (6 amostras a 4x, 0,125 ms) não se diz ao anfitrião, para a latência não mudar
    ao trocar NAM ↔ Nativo (estalava); fica coberta quando há um modelo NAM com reamostragem.
  - Testes: `BactoneTeste --amp-nativo` (as medidas e os testes); capturas com `--nativo 0,1,2`.

## Novidades da v0.40
- **Overdrive: agudos mais limpos (menos aliasing) por omissão.** A Qualidade de origem (Normal) passou a
  calcular a distorção a 4x (sobreamostragem com os filtros IIR de meia banda do JUCE, mais o anti-aliasing por
  antiderivada que já havia). Com o Drive a 10, o «lixo» inarmónico das notas agudas (senos de 3 e 4,5 kHz)
  desce de -31 a -39 dB para -57 a -81 dB: Suave -30,8 → -56,9, Médios -30,9 → -57,3, Transparente -36,6 → -80,6,
  Clássico -38,9 → -65,9, Corte duro -34,8 → -60,3 dB. Alta passou a 8x (-74 a -80 dB) e Máxima a 16x (-82 a -88 dB).
  - **Leve (portáteis)**, uma Qualidade nova, é o cálculo de antes (sem sobreamostragem, sem latência): para
    portáteis fracos. A **Poupança de CPU (portáteis)** passa o Overdrive à Leve (antes à Normal, que era a mesma
    coisa); o Fuzz continua na Normal.
  - **Presets antigos:** o valor guardado não muda de sítio (a Leve entrou no fim da lista), por isso um preset
    na Normal abre na Normal nova, com o mesmo volume (±0,05 dB com a guitarra sintética) e o mesmo som, menos o
    aliasing; um na Alta ou na Máxima abre a 8x ou 16x. Quem automatizou a Qualidade num anfitrião (valores
    normalizados) vê os valores mudar de sítio: a lista passou de 3 para 4.
  - **Latência:** a Normal junta 6 amostras (0,125 ms a 48 kHz), que se dizem ao anfitrião e contam com o pedal
    ligado ou desligado (o som não muda de sítio ao carregar no pedal). Na Leve, 0.
  - **CPU** (só o pedal, bloco de 256 a 48 kHz, Drive 7): Leve / Normal / Alta / Máxima — Suave 6 / 33 / 64 / 120 µs,
    Clássico 36 / 116 / 218 / 446 µs, Corte duro 30 / 117 / 219 / 413 µs (de um orçamento de 5333 µs). Os díodos
    resolvem-se mais depressa: o Newton parte da raiz da amostra anterior e reaproveita as exponenciais na
    antiderivada (a Leve do Clássico gasta 36 µs, era 52).
- **Overdrive: baixar o volume da guitarra limpa o som.** Os modos Clássico e Corte duro estavam no patamar dos
  díodos com qualquer volume: com a guitarra 20 dB abaixo (o volume a meio) os harmónicos só desciam 2,5 a 4 dB.
  - O Drive passou a ter a curva dos potenciómetros a sério (logarítmica, «A»: 10 % a meio curso, em vez do
    quadrado, 25 %). No Clássico o 0 e o 10 ficam iguais; a meio há menos ganho, onde o pedal fica perto do ponto em
    que limpa. O Corte duro passou a ter o andar de ganho do circuito (amp. op. não inversor, +21 a +47 dB; eram +20
    a +60, que nenhum amp. op. a 9 V dá) e 1 MHz de largura de banda.
  - Medido com um Lá (220 Hz) com os picos da guitarra sintética, Drive 5, THD com o volume todo / -12 dB / -20 dB:
    Clássico -13,7 / -13,1 / -17,4 → -14,6 / -15,6 / -24,6 dB; Corte duro -8,6 / -9,3 / -11,1 → -9,1 / -11,8 / -20,1 dB.
    As vozes de curva já limpavam e ficam iguais (Suave -10,0 / -21,2 / -35,1). A -12 dB os modos de díodos ainda
    descem pouco (como os circuitos: até perto do joelho dos díodos o corte fica no patamar, e no Clássico o limpo
    somado pesa menos); a -20 dB descem 10 a 11 dB. Os volumes (Nível 5) foram medidos outra vez: perto do som sem
    pedal com qualquer Drive e díodo.
  - **Alimentação 9 V / 18 V** (parâmetro novo, no fim da lista, `od_supply`; no painel do Overdrive). 9 V é o de
    origem e o som de antes. Nas vozes Suave, Médios e Transparente a curva é o amp. op. a bater nas linhas de
    alimentação: a 18 V corta 2,4 vezes (+7,5 dB) mais acima, comprime menos e limpa muito mais ao baixar o volume
    (Suave, Drive 5: THD -10,0 → -15,4 dB com o volume todo, -21,2 → -34,1 dB a -12 dB), com o mesmo volume. Nos
    modos de díodos não muda nada: os díodos cortam a 0,3-1,8 V, muito abaixo das linhas mesmo a 9 V (como nos
    circuitos). Trocar a tocar não estala (o pedal sai 5 ms e volta, como ao trocar de voz).
  - A carga/impedância de entrada não se modelou: o potenciómetro de volume e o cabo estão na guitarra e a placa de
    som (1 MΩ, como a entrada destes pedais) já os grava na DI; modelá-la outra vez contava-os duas vezes.
  - Testes novos (`BactoneTeste --overdrive`; `--od-dinamica` mostra a tabela da THD por voz, díodo, Drive e
    nível; `--od-volumes` também a 18 V).

## Novidades da v0.39
- **Modelos e IR do Tone3000 dentro do programa** (o catálogo gratuito da comunidade, tone3000.com). Abre-se em
  MAIS OPÇÕES › «Descarregar modelos gratuitos (tone3000.com)…» na lista do amp, em «Descarregar IR gratuitas
  (tone3000.com)…» na lista da cabine e no «Abrir o tone3000.com» da «Ligar a guitarra».
  - **Entrar:** precisas de uma conta gratuita no tone3000.com. «Entrar com o browser» abre o teu browser; entras lá
    (a password fica no site deles: o Tonedraw nunca a vê) e o browser volta sozinho ao Tonedraw. Se não abrir,
    «Copiar a ligação» e cola-a no browser. O Tonedraw espera 5 minutos. A sessão fica guardada neste computador
    (`Documentos\Tonedraw\tone3000.dat`, cifrada pelo Windows: só o teu utilizador a lê); «Sair» apaga-a.
  - **Procurar:** «Procurar modelos no Tone3000» e «Procurar IR no Tone3000» abrem o catálogo deles no browser (já
    filtrado pelo que o Tonedraw carrega); o tone que escolheres lá volta para a ficha dele no Tonedraw. Dentro do
    programa há as tuas listas e as do site: **Favoritos · Descarregados · Os meus · Em alta · Novos**. Não há
    pesquisa dentro do programa (a API gratuita, para programas não comerciais, não a deixa usar).
  - **A ficha do tone:** o título, quem o fez, o tipo, a licença com uma frase simples, a descrição e «Ver no
    tone3000.com»; os ficheiros (A1, A2; os «custom» vêm por escolher, podem não abrir), a cabine (vem do tipo do
    tone: amp precisa de cabine, amp + coluna já a tem, pedal) e a categoria (automática, ou Limpo / Crunch /
    Distorcido). «Descarregar» mostra o progresso de cada ficheiro; no fim, «Usar no Clean / Crunch / Lead» (ou
    «Usar na cabine» numa IR).
  - **Para onde vão:** `Documentos\Tonedraw\NAM\Tone3000\<criador>\<título>\` (as IR em `...\IR\Tone3000\...`),
    com um `.tone3000.json` ao lado (o tone, quem o fez, a licença e a ligação). Cada ficheiro passa pela mesma
    verificação da importação (o motor tem de o abrir).
  - **Licenças:** cada tone tem a licença do seu criador. A de omissão do Tone3000 (T3K) deixa tocar e gravar com o
    modelo, mas não partilhar nem vender o ficheiro; as Creative Commons dizem-se na ficha (CC BY, BY-NC...). Os
    ficheiros são teus para usar, não para pôr em presets partilhados, zips ou sites.
  - Por dentro: `Source/Tone3000.*` (OAuth 2.0 com PKCE S256 e `state`, retorno a um servidor HTTP em `127.0.0.1`
    numa porta escolhida pelo sistema, só durante o login; renovação dos tokens, repetição num 401, espera do
    `Retry-After` num 429; os avisos `X-Tone3000-Deprecations` vão para o registo; a descarga leva o token, que não
    segue redirecionamentos para outros servidores) e `Source/Tone3000Painel.*`. A chave publicável (o `client_id`)
    está na opção do CMake `TONEDRAW_T3K_KEY` (quem compilar uma cópia pode pôr a sua). Adaptado do exemplo em JUCE
    da API do TONE3000 (github.com/tone-3000/api, licença MIT, Copyright (c) 2026 TONE3000; a licença vai no
    `LICENCAS.txt` do zip). Testes com um servidor falso (`BactoneTeste --tone3000`; a variável `TONEDRAW_T3K_API`
    aponta a API para outro endereço). Capturas: `--painel TONE3000`, `TONE3000-ENTRAR`, `-ESPERA`, `-FICHA`,
    `-PRONTO` (dados falsos).
  - «Powered by TONE3000» no fundo do painel, e o criador em todas as listas e fichas.

## Novidades da v0.38
- **Amp e coluna «Ler ao longe»** (o aspeto de origem): a zona de cima é uma faixa quase preta, de alto contraste,
  para ler com o portátil no chão. À esquerda, os dois canais que não estão a tocar em botões pequenos com contorno,
  o **nome do canal a tocar enorme** na cor de destaque (encolhe se não couber) e o modelo NAM entre ‹ e › (trocam
  de modelo; um toque no nome abre a lista). Ao meio os seis botões do amp grandes: o nome em cima, o botão com o arco
  do valor sobre um arco escuro e o ponteiro branco, e o valor grande por baixo. À direita a coluna numa etiqueta:
  «CABINET», os altifalantes da IR grandes e a verde («2×12»; «IR» se o nome e os metadados nada dizem; «—» sem
  IR), o nome da IR (um toque abre a lista das IR), o aviso (por exemplo «o modelo já tem cabine») e «Ajustar ›»,
  que abre as propriedades da coluna como o AJUSTAR de antes. O cabo SPEAKER OUT não aparece neste aspeto. O AJUSTAR
  do amp, o MIDI learn (clique direito), arrastar, a roda e o duplo clique nos botões continuam iguais.
- No menu **Estilo › Amp e coluna**: «Ler ao longe» ou «Clássico» (os dois cartões da v0.36, com o cabo). É uma
  preferência do ecrã, no `Palco.json` (`vistaAmp`), não vai nos presets; os `Palco.json` de antes abrem «ao longe».
- Os **potenciómetros do amp** neste aspeto: com «Clássico» no menu Estilo (o de origem) desenha-se o botão grande
  com arco da proposta; com outro estilo usa-se esse (o número sai de dentro do disco: o valor grande fica por baixo).
- Capturas: `--amp classico|longe`.

## Novidades da v0.37
- **Pedais e parâmetros em inglês por omissão**, também com a interface em português: os nomes dos pedais e dos
  painéis (CABINET, ARPEGGIATOR, TUNER, GRAPHIC EQ…), os nomes por baixo dos botões (MIX, FEEDBACK, TIME…), os
  cartões de «Todos os ajustes», as vozes e opções dos pedais (Tape, Analog, Room, Hall…), as afinações do afinador,
  o menu do MIDI learn e os nomes que o programa de gravação (VST3) vê. Os outros textos (menus, avisos, estados,
  LIGADO/DESLIGADO, os botões do Looper, a ajuda) seguem a língua escolhida. No menu **Estilo**, com a interface em
  português, «Pedais e parâmetros em português» volta aos nomes portugueses (desligado por omissão; guarda-se no
  ficheiro da língua, `Lingua.txt`, numa 2.ª linha `nomes: pt`; não vai nos presets nem no estado). Os ids dos
  parâmetros não mudam: presets e automações abrem igual. Os nomes no anfitrião VST3 fixam-se ao abrir o plugin:
  mudar a preferência só chega lá na próxima vez. `lingua::N()` / `lingua::dosNomes()`; nas capturas, `--nomes pt`.
- **Ecrã novo, fase 3** (`docs/ui/ecra-novo`, secções 6, 8 e 9):
  - **Looper com botões grandes** no painel de propriedades: GRAVAR / SOBREPOR (vermelho; laranja a sobrepor), TOCAR /
    PARAR (verde), DESFAZER (azul) e APAGAR LOOP, cada um com o ícone, o nome e o que faz agora («fechar o loop»,
    «acabar a camada»...), cheios no estado deles e apagados quando não há nada a fazer. Agem logo ao carregar (o tempo
    do loop não espera pelo largar) e funcionam no Live mode. À esquerda o estado em letras grandes (VAZIO, A GRAVAR,
    A TOCAR, A SOBREPOR, PARADO), as camadas, o tempo (posição / duração) e a barra da volta; à direita o nível e as
    pílulas «½ VELOCIDADE» e «MIDI: UM BOTÃO». A 1600 x 940 os botões têm 158 px de altura; a 1100 x 700, 125 px.
  - **Modo de um só botão para um pedal MIDI** (`loop_1btn`, nas propriedades do Looper; vai no estado e nos presets,
    desligado por omissão e nos presets antigos). Uma só mensagem: o pad 8 (nota 43) ou a que se aprender com o clique
    direito em GRAVAR (o parâmetro `loop_btn`, não automatizável). Toque: gravar → tocar → sobrepor → tocar → sobrepor…
    (parado: volta a tocar do início). **Dois toques** (o segundo até 0,4 s depois): para, e desfaz o que o primeiro
    começou (a camada aberta sai; uma gravação acabada de começar apaga-se). **Segurar 1 s**: desfaz a última camada;
    **2 s**: apaga o loop. Segurar só conta com controladores que dizem quando se larga (nota com note off, ou CC com 0 ao
    largar); um CC que manda sempre o mesmo valor conta cada mensagem como um toque. O toque age ao carregar (nada
    atrasa o loop). Desligado, o pad 8 faz o de sempre. `loop::BotaoUnico` no `Looper.*`; o looper conta as camadas.
  - **A coluna com os altifalantes da IR** (`Source/Coluna.*`): 1, 2 ou 4 (3 e mais de 4 desenham-se como 4), a caixa
    com a forma da coluna (a 2x12 larga, a 1x12 mais estreita) e os cones de 10" um pouco mais pequenos. Lê-se do nome
    (4x12, 2 x 12, 2×12, 1x10, 8x10, 412, 212, 112, 410, 810...), senão das duas pastas de cima, senão dos metadados do
    WAV (INFO, descrição BWF); sem pistas, 4x12 «coluna genérica». Etiqueta por baixo: «2x12 · 2 altifalantes». Sem IR,
    a coluna fica vazia (só o lugar dos cones, apagado) e diz «sem IR».
  - **Estilos de potenciómetro**: o clássico e os seis da especificação (arco de valor, anel de LED, plano minimalista,
    arco e ponteiro, neon, metal escovado), um para o **amp** (e o Output) e outro para os **pedais**, no menu Estilo.
    Ficam no `Palco.json` (preferências do ecrã), não no som. O arco de valor e o neon escrevem o valor dentro do disco.
- **Arpejador em frente: o gate já não cala o arpejo.** Em frente (o sítio de agora), o arpejo entra antes do amp e o
  gate atua à saída do amp; o gate só ouvia a guitarra e, ao parar de tocar, fechava-se e calava o arpejo, que continua
  sozinho (medido: -43 dBFS em vez de -22,5). Agora, com o arpejador em frente, o gate ouve a guitarra e o arpejo. No
  loop e no fim do loop (os presets e estados de antes) nada muda.
  - **Volume em frente**, medido com a guitarra sintética dos testes e um modelo neutro (a DI de referência não estava à
    mão): o arpejo fica 8 dB abaixo da guitarra à entrada do modelo, com qualquer Gain, e o som total sobe 0,8 dB em
    relação ao som sem ele (no fim do loop, 1,0 dB). Não foi preciso acertar o nível. Com um modelo NAM a sério o arpejo
    passa pela distorção como a guitarra: falta ouvir.
- **Textos em inglês na versão portuguesa**: os interruptores no painel de baixo (Meia velocidade, Metrónomo, Tempo da
  DAW…) diziam «On»/«Off»; a barra de baixo dizia «MODO CONCERTO» com o botão a dizer «Live mode» (agora «LIVE MODE»).
- **Menos repinturas**: o afinador do cabeçalho repintava-se 20 vezes por segundo mesmo sem nota; o Output e a entrada
  repintavam o cartão e a barra de baixo inteiros a cada 0,05 dB; o relógio da gravação da DI repintava o ecrã todo uma
  vez por segundo. Agora só se repinta o que mudou (a barra de um medidor ao meio píxel, o afinador quando muda o que se
  vê). Medido com a janela a sério (Xvfb, 1600 x 940): em silêncio, de 20 pinturas e ~7,5 ms por segundo para 2 e ~1 ms;
  a tocar, de ~19 para ~15 ms por segundo. O ecrã inteiro custa 17 ms a pintar (software renderer). O aspeto não muda.
- **BactoneTeste**: `--captura` com um `--param` que não existe diz «Parâmetro desconhecido» e sai com erro (rebentava);
  `--desenho [segundos [silencio] [sem-janela]]` mede o desenho do ecrã (300 pinturas inteiras e as zonas que mudam
  sozinhas; com segundos, a janela a sério com o áudio a correr, e o CPU do processo).

## Novidades da v0.36
- **Ecrã novo** (especificação em `docs/ui/ecra-novo`, fases 1 e 2). Um só ecrã, fixo, desenhado a 1600 x 940 e
  usável até 1100 x 700, com a letra **Source Sans 3** dentro do programa (SIL OFL 1.1; licença em `distribuir/`):
  - **Cabeçalho**: o logótipo e a versão; o **patch** (‹ nome › com «•» quando o som mudou, e **＋ Gravar**); o
    **Afinador** (nota, cents e agulha; um toque silencia, carregar 1 s abre o ecrã inteiro), o **Tap** (carregar 1 s:
    o metrónomo), o **Output** sem caixa (botão, valor e as barras esquerda/direita) e o botão **Estilo**.
  - **Amp e coluna** lado a lado, ligados pelo cabo «SPEAKER OUT». O amp: canais em pílulas, o visor do modelo
    (‹ nome ›; um toque abre a lista), GATE, DRIVE, BASS, MID, TREBLE, MASTER (carregar 1 s no GATE: o gate e os filtros
    de ruído). A coluna mostra a IR do canal que toca e as dos outros dois (o programa tem uma IR por canal, não há
    mistura A/B), o aviso da cabine, o LIGADO e os botões Escolher IR, Importar IR, Sem IR e Nativa › (v0.51: antes
    um toque abria as propriedades da coluna em baixo); um toque no resto do cartão abre a lista das IR.
  - **Duas filas de pílulas** (EM FRENTE, NO LOOP), sem caixa, com **FIM DA CADEIA · LOOPER** à direita. **Até 5
    pedais por fila** (pedido do Filipe): por omissão Compressor, Octaver, Fuzz, Overdrive e Boost; EQ, Chorus, Tremolo,
    Delay e Reverb, desligados. Um **toque** liga e desliga; **carregar 0,35 s** abre o pedal sem ligar nem desligar
    (uma barra fina enche-se em cima da pílula durante esse tempo; até à v0.50 era 1 s; com o dedo não há menu, o clique direito do rato continua a
    ser o MIDI learn). «Tirar da cadeia» desliga e tira; o «+» (só com lugar) lista os que esperam fora dessa fila e põe-nos
    no seu lugar da ordem. Arrastar muda o lugar e a fila («FILA CHEIA» com 5). Um pedal ligado nunca se esconde: um preset
    com mais de 5 ligados numa fila mostra-os todos. Os pedais de cada fila vão no estado e nos presets.
  - **Painel de propriedades** em baixo: o nome, «Tirar da cadeia», LIGADO/DESLIGADO, onde está, as vozes em pílulas e
    os botões do pedal (todos os do painel de antes); o **EQ com faders** verticais (5 ou 10 bandas, FRENTE · LOOP · POST);
    a coluna (escolher, importar ou tirar a IR, cabine); o Looper (os botões de agora; os grandes ficam para a fase 3).
    «Todos os ajustes ›» abre o painel de ecrã inteiro (com a ajuda «?» e as ações).
  - **Três ambientes** (Escuro âmbar, Grafite azul, Creme e cobre), no menu Estilo, com o contraste do texto >= 4,5.
  - **Patches**: Gravar abre uma caixa com um nome sugerido (o modelo e os pedais ligados, por exemplo «Brit 59 ·
    Overdrive + Delay»), «Gravar como novo» (nunca estraga outro com o mesmo nome) e «Substituir» nos do utilizador;
    Enter grava, **Ctrl+S** abre-a (no plugin, só com o foco na janela; escondido no Live mode). A lista dos patches tem
    procura, os de fábrica à parte, mudar o nome e apagar.
  - **Saíram**: os estilos Clássico, Cadeia e Pedaleira; o modo Editar (mover, alargar e esconder mosaicos); os 15 temas
    (e as setas e a tecla M); as cores por mosaico; os mosaicos grandes do Tap, afinador, Output e EQ; os cabos entre os
    pedais e as fichas INPUT/SEND/RETURN; o seletor rotativo do amp; a barra das pastas, dos favoritos e do A/B no visor
    (os favoritos e as pastas estão na lista dos modelos; ‹ › e ↑ ↓ andam de modelo; o MIDI continua); o detalhe de cada
    pedal no mosaico (a voz fica na linha do painel); as teclas do Octaver no mosaico (ficam as teclas 4, 5, 6 e o MIDI);
    o medidor de redução do compressor.
  - **Mudaram de sítio**: a placa de som, «Ligar a guitarra», o MIDI para fora, a versão nova, a língua e a poupança de CPU
    para o menu **Estilo** (a versão nova também como botão por baixo da versão); os medidores de ENTRADA e CPU e a linha do
    áudio para a barra de baixo, à esquerda; os presets para a lista dos patches (botão Presets ou o nome do patch).
- **Synth e Arpeggiator passam a pedais em frente** (na ordem do som, logo a seguir ao compressor, onde o synth «antes do
  amp» sempre entrou); o arpejador entra onde estiver. **Phaser e Univibe passam para o loop** (antes do chorus; no loop
  só somam o estéreo dele quando ligados). Estados e presets de antes (sem `ordemV`) abrem com a ordem de antes: o Synth
  logo a seguir ao compressor (ou à cabeça), o Arpeggiator no fim do loop (entra depois do pedal de volume, como sempre),
  o Phaser e o Univibe em frente; os desligados passam aos lugares de agora. Conferido amostra a amostra contra a v0.35
  com 10 estados antigos (synth antes e ao lado do amp, com outra ordem, arpejador com chorus/delay/reverb e com o pedal de
  volume, phaser e univibe em frente e no loop, wah). Única diferença: um estado da v0.35 com o Phaser ou o Univibe
  mudado para o loop depois do chorus e **desligado** deixa agora passar o estéreo do chorus.
- **A ordem do som** deixou de caber num `uint64` (14 pedais): passou a 24 bytes (3 x `uint64`) trocados por um seqlock;
  a thread de áudio nunca espera nem reserva (uma leitura a meio de uma escrita fica com a ordem que soa).

## Novidades da v0.35
- **Afinador mais preciso, com estroboscópio e mais afinações.**
  - **Precisão**: o detetor (YIN) faz agora a função diferença pela FFT e afina o período a k períodos de distância (k cresce de 4 em 4 vezes até onde chegam os últimos 100 ms), com uma janela de um número inteiro de períodos: o erro de uma fração de amostra divide-se por k. Medido nos testes, em notas paradas de 31 Hz (Si grave do baixo de 5 cordas) a 1047 Hz, a 44,1, 48 e 96 kHz: pior erro 0,11 cents com senos, 0,09 com 12 harmónicos e 0,16 com a fundamental fraca; na guitarra sintética, 0,03 cents da frequência verdadeira da corda (antes, até ~2 cents). Cada leitura gasta ~0,2 ms (20 por segundo, na thread da interface) e não reserva memória.
  - **Estroboscópio** no ecrã inteiro: escolhe-se no botão **AGULHA | STROBE**. Três faixas de riscas, a 1, 2 e 4 vezes a velocidade (como as oitavas de um afinador strobe): andam para a esquerda com a corda baixa, para a direita com a corda alta, e param quando está afinada. Só se repinta a área das riscas (60 imagens por segundo; 30 na poupança de CPU), e com a agulha não há temporizador. Perto da nota, os cents aparecem com uma casa decimal.
  - **Afinações**: Padrão, Drop D, Meio tom abaixo, Um tom abaixo, Drop C (as de antes, com o mesmo número), e as novas **Drop C#, DADGAD, Open G, Open D, Open E, 7 cordas, Baixo de 4 cordas e Baixo de 5 cordas**. O cromático chega ao Si grave do baixo (31 Hz).
  - No ecrã inteiro: a **afinação** e a **calibração** (o Lá, 430 a 450 Hz) com setas ‹ ›; com uma afinação, as cordas dela numa fila, com a mais próxima acesa, e a **nota alvo** com a frequência certa («ALVO E2 · 82,41 HZ»).
- **Ajuda dentro do programa**: cada painel AJUSTAR (o amp, cada pedal, o EQ, o gate, o Tap, o afinador, o MIDI…) tem um **«?»** discreto no cabeçalho. Tocar-lhe abre uma caixa com o que o efeito faz (2 a 5 frases) e o que faz cada botão do painel; um toque fecha-a. Ao passar o rato por cima de um botão aparece a descrição dele. Os textos estão todos em `Source/Ajuda.cpp`, em português e inglês; um teste confere que nenhum painel nem parâmetro à vista fica sem texto, nas duas línguas, e lista os que faltarem.
- **Poupança de CPU (portáteis)**, no menu **Estilo › DESEMPENHO**. Fica guardada com as preferências do Palco (`Palco.json`), não nos presets. Ligada:
  - a Qualidade do Overdrive e do Fuzz fica em Normal (sem a sobreamostragem de 2x/4x; a latência que ela junta desaparece e é dita ao anfitrião);
  - o reverb de Mola usa um tanque só, para os dois lados (metade do CPU; perde a largura estéreo da mola, o volume fica);
  - o Palco atualiza-se 10 vezes por segundo em vez de 20 (medidores, afinador) e o estroboscópio a 30 imagens.
  - Medido nos testes, num preset pesado (overdrive Clássico e fuzz na Qualidade Máxima, Mola, delay de fita e chorus): **54 a 57 % menos** (em duas medidas: 530 → 229 e 385 → 176 µs por bloco de 256), com o mesmo volume (-17,70 → -17,68 LUFS). Desligada, o som é igual ao de antes, amostra a amostra.
  - O medidor do cabeçalho diz «CPU 23% · POUPANÇA». Se o CPU passar 40 leituras seguidas (~20 s) acima de 80 % com a poupança desligada, o programa pergunta uma vez se a quer ligar.
  - Não mudam: os modelos NAM (o que mais gasta com um modelo carregado: são o som do amp) e os pedais novos da v0.34 (o Flanger gasta ~12 µs por bloco e a interpolação linear perderia agudos; no Pitch, ~53 µs, o passa-baixo de 4.ª ordem é uma parte pequena e é ele que tira o aliasing ao transpor para cima).
- **Pedais de uma fila para a outra** (pedido: «arrastar um pedal da fila PEDAIS EM FRENTE para a fila PEDAIS NO LOOP, e ao contrário, e o som segue o sítio»). Arrasta-se como antes: por cima da outra fila, a barra amarela aparece lá; ao largar, o pedal muda de fila, os cabos redesenham-se e o som muda sem estalos (as duas cadeias baixam 6 ms, trocam no mesmo bloco e voltam).
  - Mudam de fila o compressor, o octaver, o fuzz, o overdrive, o boost, o phaser, o univibe, o auto-wah e o pitch, e o EQ paramétrico, o chorus, o tremolo, o flanger e o slicer. O delay e o reverb ficam sempre no fim do loop. O wah continua a ser o do pedal de expressão (logo a seguir ao compressor, à cabeça da frente).
  - **No loop, um pedal da frente processa o que sai do amp**: o overdrive no loop distorce o som do modelo NAM (um teste confere-o amostra a amostra com um overdrive à parte); o boost no loop sobe os 12 dB, em frente o modelo come-os.
  - **Estéreo**: até ao chorus (ou ao flanger, que também faz o estéreo) o loop é mono. Um pedal da frente que fique **depois do chorus ou do flanger** é mono, como um pedal a sério ligado a um pedal estéreo: soma a esquerda e a direita (fica o meio) e o estéreo acaba ali. Antes deles, o estéreo fica. O tremolo e o slicer tratam a esquerda e a direita por igual: o estéreo passa por eles. O chorus e o flanger em frente são mono (o amp é mono). O EQ paramétrico depois do chorus faz como na v0.29.
  - Etiquetas discretas, sem proibir nada: «MELHOR EM FRENTE» no octaver, no pitch e no auto-wah no loop (ouvem as notas e a força da palhetada; depois do amp, com distorção e compressão, enganam-se), «SOMA EM MONO» num pedal da frente depois do chorus ou do flanger, «FICA MONO» no chorus ou no flanger em frente.
  - Cada fila continua com 4 lugares: por cima de uma fila cheia a etiqueta diz «FILA CHEIA: TIRA UM PEDAL (×)» e largar não muda nada. O «+ PEDAL» de cada fila também oferece os pedais da outra.
  - Fica no estado e nos presets (as mesmas propriedades `ordemFrente` e `ordemLoop`, agora com pedais das duas cadeias). Os presets antigos abrem com o sítio de sempre. Com tudo no sítio de sempre o som e o CPU são os de antes.

## Novidades da v0.34
- **A data ao lado do logótipo** saía mal nos dias 1 a 9 de cada mês («Dec  1 2026» em vez de 01/12/2026). Corrigido.
- **Oito presets de fábrica novos**, para mostrar o que apareceu nas últimas versões (aparecem sozinhos ao atualizar; em inglês na lista com o programa em inglês). Como os outros, não guardam modelos NAM: ficam os dos canais.
  - **Lead com Gate Auto** (Lead with Auto Gate): o Lead com o limiar automático do gate, range a -70 dB e retenção de 40 ms.
  - **Baixo uma Oitava Abaixo** (Bass One Octave Down): o Octaver Moderno com a oitava a 90 % e pouco direto, com compressor: a guitarra a fazer de baixo.
  - **Oitava Clássica Suja** (Dirty Classic Octave): o Octaver Clássico com o fuzz, no Crunch.
  - **Pad Hall para o Hold** (Hall Pad for Hold): Hall grande e pré-atraso (até à v0.49 tinha shimmer). O Hold vem desligado (ligado no arranque congelava uma cauda vazia): liga-se no painel do REVERB quando se quer segurar o acorde.
  - **Delay Escuro com Ducking** (Dark Delay with Ducking): o delay com o corte de agudos a 1,5 kHz e as repetições a baixar enquanto se toca (até à v0.49, a voz Fita).
  - **Clean com EQ no Fim** (Clean with Post EQ): o EQ gráfico em POST (graves e 750 Hz para baixo, agudos para cima) e um Hall curto (até à v0.49, o Plate).
  - **Boost e Delay Escuro** (Boost and Dark Delay): o Boost a 8 dB a empurrar o Crunch, com o delay escuro (corte a 1 kHz) e ducking (até à v0.49, o Boost Cozy e o delay Analógico).
  - **Compressor em Paralelo** (Parallel Compressor): Sustain 8, ataque de 15 ms e mistura a 50 %.
  - Volumes medidos com a guitarra sintética dos testes, sem modelos: todos os presets de fábrica ficam a ±2 dB da mediana. Nos que têm Boost conta-se o volume sem o ganho do Boost (sem modelo, os dB do Boost passam direitos à saída; num modelo NAM viram sobretudo drive). O «Lead com Delay» de sempre estava no limite (+2,0 dB): desceu 0,5 dB no Master (atualiza-se sozinho onde ninguém lhe mexeu). Teste novo: os presets de fábrica carregam, com os valores dentro dos limites, e sem saltos de volume.
- **Site**: as capturas todas refeitas com o amp redesenhado; a página portuguesa passa a ter as capturas em português (`*-pt.webp`); uma mostra de quatro temas (Escuro, Pedaleira a sério, Estúdio claro, Creme e madeira) na secção dos estilos; a imagem de partilha (`partilha.png`) com a captura nova em inglês (a antiga era a portuguesa de antes, com um nome de modelo de marca). Textos acertados: as categorias Limpo/Crunch/Distorcido na lista dos modelos, o limiar automático do gate, o Octaver Clássico/Moderno, as vozes do delay e o EQ em POST, «Live mode» em vez de «Concert mode» e a pergunta «Is the app in English?» (já está, desde a v0.25).
- **Quatro pedais novos**, todos desligados e fora da fila de origem (juntam-se com o **+ PEDAL**; os presets de antes soam igual):
  - **FLANGER** (no loop, tecla **J**): o som direto somado a ele próprio atrasado (0,1 a 10 ms), com o atraso a varrer ao ritmo de um LFO e leitura com interpolação cúbica (Hermite). Botões: Sincronia (Livre, ou um ciclo em 1/4, 1/2, 1, 2 ou 4 compassos do Tap/DAW/metrónomo: lento e com a realimentação alta dá o «jato»), Velocidade, Profundidade (até 4 oitavas acima do Atraso), Realimentação (-95 % a +95 %: positiva afia os picos nos múltiplos de 1/atraso, negativa nos ímpares), Atraso e Mistura. Em estéreo, a direita varre 90 graus à frente da esquerda. O volume fica o do som direto com qualquer Mistura e Realimentação (a parte molhada normalizada por √(1 − f²)).
  - **AUTO-WAH** (em frente, tecla **I**): filtro de estado variável (SVF TPT) cuja frequência segue a força da palhetada. Botões: Tipo (passa-banda ou passa-baixo), Sentido (sobe ou desce com a palhetada), Sensibilidade, Frequência base, Alcance (em oitavas), Q, Ataque, Libertação e Volume. Os coeficientes deslizam a direito de 8 em 8 amostras: sem degraus.
  - **PITCH** (em frente, tecla **O**): uma voz transposta de -24 a +24 semitons, com Afinação fina (±50 cents, para o «detune») e Mistura. Monofónico (notas soltas): usa o motor da oitava acima do Octaver Moderno (leitura mais rápida ou mais lenta numa linha de atraso, com saltos de períodos inteiros acertados pela correlação), agora para qualquer razão; acima, um passa-baixo de 4.ª ordem tira o que passaria de Nyquist. Não mede a frequência para fazer osciladores.
  - **SLICER** (no loop, tecla **K**): corta o volume a tempo (Tap, DAW ou metrónomo) em 6 padrões de 16 passos (Alternado, Galope, Clave, Sincopado, Três e pausa, Pulsos). Botões: Divisão (1/4, 1/8 pontuada, 1/8, 1/8 tercina, 1/16, 1/16 tercina), Padrão, Profundidade e Suavidade (a rampa de cada corte, 0,5 a 20 ms). Um ganho pela parte do padrão que soa mantém o volume (até +5,4 dB). O padrão recomeça no 1.º passo ao ligar.
- A ordem do som passou a 4 bits por lugar (9 pedais em frente, 5 que mudam no loop); os pedais novos entram no fim de cada cadeia e arrastam-se como os outros.
- **Medidas** (`BactoneTeste --pedais-novos`, guitarra sintética): volume ligado contra desligado dentro de ±1 dB em todos (flanger -1,0, auto-wah +0,1 / +0,7, pitch +0,6, slicer -0,3 a +0,9 conforme o padrão); pitch com impureza de -51 a -55 dB de -24 a +24, a nota certa ao centésimo de Hz (+7 e ±10 cents), ataque de 3 a 12 ms; CPU de um bloco de 256 a 48 kHz: flanger 0,4 %, auto-wah 0,08 %, pitch 1,2 %, slicer 0,03 %; desligados não gastam nada.
- **Por ouvir com guitarra**: o Pitch nas vozes acima recai até -17 dB nos primeiros ~15 ms de uma nota depois de silêncio (como a oitava acima do Octaver Moderno: falta um período de história) e as vozes abaixo têm um pouco mais de agudos nos saltos (até 12 dB acima da nota sozinha, na medida de estalos); o Auto-wah com a palhetada a sério (a Sensibilidade de origem foi acertada com a guitarra sintética, sem a DI de referência); os volumes (acertados só com a guitarra sintética).

## Novidades da v0.33
- **Amp redesenhado** (pedido: «os botões estão muito pequenos, está tudo muito esquisito»). O cartão do amp é agora um «painel limpo», sem a grelha vazia nem as etiquetas pequenas:
  - os canais **CLEAN, CRUNCH e LEAD** em pílulas, na faixa do AJUSTAR, com o seletor rotativo pequeno ao lado (um toque passa ao canal seguinte);
  - o **visor** a toda a largura: o modelo NAM (‹ › e a lista num toque), a IR do canal (o aviso da cabine aparece como etiqueta nessa linha) e os botões das pastas, dos favoritos e do A/B;
  - os **seis botões grandes** numa fila (GATE e DRIVE, um traço, BASS, MID, TREBLE e MASTER), com o nome e o valor legíveis. Têm entre ~60 e 70 px nos três estilos, também a 1100 x 700 (antes ~30 px).
  - Na Cadeia e na Pedaleira numa janela baixa, a linha do amp ficou um pouco mais alta.
- **15 temas para escolher enquanto se toca** (pedido: «quero escolher enquanto toco»): Escuro (o de origem), Claro, Alto contraste, Escuro quente, Bege, Azul-noite, **Pedaleira a sério** (fundo de velcro, cada pedal com a cor da sua caixa, o amp em tolex), Estúdio claro, Rack (zonas afundadas, cartões quase pretos com contorno luminoso), Creme e madeira, Neon, Verde militar, Azul surf, Ardósia nórdica e Laranja anos 70.
  - Em cada tema o fundo da janela, as zonas e os cartões têm tons diferentes, para os pedais se destacarem do fundo.
  - Escolhe-se no botão **Estilo** do cabeçalho (secção TEMA, com uma amostra das cores), nas **setas ‹ ›** dos dois lados dele, ou com a tecla **M** (Shift+M: o anterior). Muda logo, sem fechar o que está aberto e sem mexer no som; fica gravado como o tema de antes.
  - Os painéis AJUSTAR, as listas, os menus, a lista «Ligar a guitarra» e as janelas de pergunta seguem o tema.
  - Um teste confere que o texto tem contraste de pelo menos 4,5:1 (WCAG AA) no fundo, nas zonas, nos cartões e nos painéis de todos os temas.

## Novidades da v0.32
- **O Octaver tem agora dois modos, Clássico e Moderno, e deixou de fazer acordes** (pedido: «não quero acordes no Octaver»). Saíram o Natural, o Acordes (phase vocoder) e o Acordes rápido (sub-bandas). Os presets que os usavam abrem no **Moderno**; o de fábrica «Oitava em Acordes» também.
- **Clássico**, o divisor dos pedais analógicos, com o carácter gordo e sujo de sempre, mas:
  - o sinal troca na passagem por zero (antes trocava a 20 % do envelope e dava um degrau e um zumbido de agudos);
  - a oitava acima já quase não deixa passar a nota original (de 12 dB para 38 a 59 dB abaixo): um afinador já não a lê como a nota de partida;
  - as notas agudas já não perdem volume na oitava abaixo (o Mi da 12.ª casa da 1.ª corda perdia ~10 dB).
- **Moderno**, monofónico, limpo e rápido:
  - **abaixo**: um divisor «limpo». Um filtro que segue a nota dá a fundamental com a sua versão desfasada de 90 graus; a fase divide-se por dois diretamente, com a troca de sinal no ponto em que a oitava passa por zero. Chega em ~1 ms, com corpo: na DI de referência, 93 % da energia da oitava fica abaixo de 90 Hz (no melhor modo de antes, 21 %). A oitava só tem harmónicos ímpares da sua nota, por isso nunca come a fundamental do som direto: na mistura, a fundamental e o 2.º harmónico do direto ficam iguais em todas as notas (antes, até 12 dB a menos numa e 5 dB a mais noutra);
  - **acima**: a guitarra lida ao dobro da velocidade, com cada salto acertado ao ponto em que as ondas mais se parecem (WSOLA). Impureza de -54 dB (era -29), segue vibrato e bends ao cent, e cala-se em silêncio (o ruído da entrada passava tal e qual).
- **Botões novos no painel do OCTAVER:** **Duas abaixo** (o nível das duas oitavas abaixo, com a tecla da oitava abaixo; a 0, como antes; nos dois modos) e **Cor** (só no Moderno: a onda da oitava abaixo, de redonda a quadrada; a 3 por omissão).
- **Menos CPU**: o Octaver no Moderno com as duas oitavas gasta ~1,9 % de um núcleo (o Acordes gastava ~3,2 %).
- **Testes novos** (as medidas de um octaver, impressas por modo): ataque, pureza, mistura com o direto (20 notas de fases ao acaso), corpo, seguimento (vibrato, bend, legato), estalos, ruído, nota a morrer e CPU. `BactoneTeste --oitava-medidas [DI.wav]` imprime só isso; `--oitava-ouvir DI.wav pasta prefixo` passa uma DI por cada modo, ao mesmo volume.
- Sai do zip a licença do terrarium-poly-octave (o código dele já não vai no programa).

## Novidades da v0.31
- **Gate com limiar automático** (queixa: «ruído para caralho»; o programa não junta ruído, é o da entrada amplificado pelos modelos de ganho). Com o limiar de origem (-60 dB), uma placa com o ruído acima disso deixava o gate sempre aberto, e muita gente não carrega em «Medir o ruído». O botão novo **Auto** (painel do Gate, «Limiar automático (segue o ruído)»; parâmetro `gate_auto`, «Gate Auto») faz o gate aprender sozinho o ruído da placa:
  - De 250 em 250 ms olha para o último segundo do mesmo envelope que o gate já usa (a guitarra limpa, de 80 Hz a 5 kHz). O **piso** é o pico desse segundo. Só **sobe** se o segundo for de ruído: estável (variou menos de 10 dB e a 2.ª metade ficou a menos de 0,75 dB da 1.ª, isto é, menos de 1,5 dB/s: uma nota a morrer desce sempre mais depressa), sem palhetadas (o envelope não subiu mais de 400 dB/s) e com som de ruído (pelo menos -15 dB da energia acima de 3 kHz, e os picos 6,5 dB acima do RMS: um seno agudo, um acorde preso ou tremolo picking não passam). Sobe no máximo 8 dB/s; da primeira vez fica logo no valor. **Desce logo** que o pico do último segundo fica abaixo dele. Nunca passa de -35 dBFS.
  - O limiar efetivo é o **maior entre o botão Limiar e o sugerido para o piso** (o mesmo de «Medir o ruído», com o range e a razão de agora). Com uma placa boa fica o botão (-60: soa como antes); com uma placa ruidosa o limiar sobe sozinho. O botão continua a mandar como limiar mínimo, e no mínimo continua a desligar o gate.
  - O painel do Gate mostra o que aprendeu: «AUTO: RUÍDO -62 dB · ABRE A -49 dB» (antes de saber: «a ouvir o ruído, 1 s sem tocar»). **«Medir o ruído»** continua a funcionar e semeia o piso.
  - Medido nos testes (ruído branco + zumbido de 50 Hz, sem tocar, 10 s): a -70, -55 e -45 dBFS o ruído chega ao fundo do range (-40 dB) em 1,75 s; com o limiar fixo de -60, a -55 e a -45 o gate ficava aberto (0 dB). A placa a mudar de -70 para -50 dBFS: 3,5 s. Uma nota a morrer a 12 dB/s ouve-se tanto ou mais do que com o limiar medido à mão (4,00 contra 3,92 s a -70; 2,70 / 2,65 a -55; 1,88 / 1,84 a -45). 30 s de riff sem parar (e 30 s de tremolo picking a -30 dBFS) não mexem no piso.
  - Não mexe na libertação (continua a ser a inclinação do envelope): é um só ponto de ganho e um só envelope, como na v0.27; o seguidor do piso só decide o limiar.
  - **Vem ligado** nos estados e presets novos; os presets e sessões guardados antes ficam com ele desligado, para soarem igual.
  - Limites: com zumbido muito mais forte do que o chiado e o filtro de zumbido desligado, o piso não se aprende (não soa a ruído) e fica o botão; «Medir o ruído» liga o filtro e resolve. Uma nota presa sem decair (EBow, feedback) com muitos agudos poderia, em teoria, passar por ruído.

## Novidades da v0.30
- **Lista dos modelos sem as pastas**: à esquerda ficam só Todos, Favoritos, Últimos usados e as categorias Limpo, Crunch e Distorcido. A procura continua a encontrar pelo nome da pasta.
- **«Concerto» passou a «Live mode»** (o botão da barra de baixo; faz o mesmo).
- **O Palco abre sempre no estilo Pedaleira.** Muda-se no Estilo, mas da vez seguinte volta a abrir na Pedaleira.
- **Os tipos de Boost com nomes novos** (iguais em português e em inglês): **Clean**, **Standout Mid**, **Standout Hi**, **Chubby** e **Cozy** (eram Limpo, Médios, Agudos, Gordo e Quente). O som não muda e os presets abrem iguais.
- **«Ligar a guitarra» com um passo novo: «Silêncio: mede o ruído».** Abafa-se as cordas e carrega-se em «Medir o ruído» (2 s): o limiar do gate fica acertado ao ruído da tua placa e, se houver zumbido da corrente (50 ou 60 Hz), liga-se o filtro certo. É o primeiro passo contra o ruído: com o limiar de origem (-60 dB), uma placa mais ruidosa deixava o gate aberto.
- **O afinador está sempre a ler a nota**: o mosaico mostra a nota e a afinação a qualquer momento. Carregar nele só silencia a saída, como antes.

## Novidades da v0.29
- **Lista dos modelos NAM por categoria** (pedido: «não arrumes isto por pasta, tenta categorizar por clean, crunch, distorted»). À esquerda, por baixo de Todos / ★ Favoritos / Últimos usados, aparecem **Limpo · Crunch · Distorcido**, cada uma com o número de modelos. As pastas continuam lá, recolhidas por baixo («Pastas ▸»: um toque abre-as e fecha-as).
  - A categoria de cada modelo é adivinhada por esta ordem: a escolha do utilizador; o `tone_type` dos metadados (clean → Limpo; crunch → Crunch; overdrive, hi_gain e fuzz → Distorcido); palavras no nome, no equipamento e nas pastas (sem distinguir maiúsculas): o ganho escrito no nome manda («G1» limpo, «G2» a «G7» crunch, «G8» a «G10» distorcido; «G12» é um altifalante e não conta), depois lead, crush, metal, overdrive, high/hi gain, «sphere of pain» → Distorcido; crunch, edge, breakup, plexi, jtm, «low gain» → Crunch («crunch» vale mais do que «clean»: «CLEAN Rock-Crunch» é crunch); clean, cln, cl, klean, norm(al), twin, «bright off» → Limpo, mas com a entrada «Hi» («Ch1-Hi») é crunch; gain, rhythm e drive sozinhos → Distorcido; sem pistas, Crunch. Testado com 24 nomes de uma biblioteca a sério: 24 certos.
  - **Mudar a categoria de um modelo**: clique direito (ou toque longo) numa linha › Limpo, Crunch, Distorcido ou Automático. Fica no ficheiro `.categorias` da pasta da biblioteca (um modelo por linha: o caminho relativo, um tab e a categoria), como o `.cabines` e o `.favoritos`.
  - Cada linha tem uma etiqueta pequena com a categoria (azulada, âmbar, vermelha) e a procura também a encontra: «limpo», «clean», «crunch», «distorcido», «lead».
- **«Ligar a guitarra»** (só no programa): uma lista de seis passos para pôr a placa de som a funcionar, com um visto verde à medida que ficam feitos. Abre sozinha na primeira vez, quando não há placa escolhida, ou com a entrada calada 20 s depois de abrir; volta-se a abrir com o botão **Ligar a guitarra** do cabeçalho. «Feito» fecha; «Não mostrar outra vez» deixa de abrir sozinha (fica em `Documentos\Tonedraw\PrimeiraVez.txt`).
  1. **Liga a placa de som** (feito quando há uma placa aberta).
  2. **Escolhe a placa** (abre as definições de áudio; se o PC tem ASIO, pede o tipo ASIO).
  3. **Toca e vê o medidor de entrada**, ao vivo: sem som, «confirma o cabo»; baixo, «sobe o ganho na placa»; a cortar, «baixa o ganho na placa»; bom, feito.
  4. **Ouves-te?** «Tocar som de teste» (um acorde curto a -20 dBFS) e «Ouço bem».
  5. **Latência**: os ms da placa; abaixo de 12 ms, feito; acima, sugere um buffer mais pequeno («se ouvires estalos, sobe-o»).
  6. **Escolhe um som** (feito com um modelo carregado num canal). Com a biblioteca vazia (o zip do site não traz modelos: são de outras pessoas), explica que os modelos são gratuitos no tone3000.com e como se trazem (arrastar o .nam para cima do amp, ou MAIS OPÇÕES › Importar modelos NAM), com os botões «Abrir o tone3000.com» e «Lista dos modelos».
- **O amp e o EQ numa linha só** (pedido: «o EQ pode ser mais largo e ficar da mesma altura do amp; o amp não precisa de patas nem pega»; «não quero espaço vazio na linha do amp e EQ»). O amp perdeu a pega e os pés em todos os estilos e passou a encher o mosaico, como um cartão (os mesmos cantos e contorno do EQ e dos pedais); o EQ fica com 30 % da linha e a mesma altura. O «AJUSTAR» e o «5 | 10» estão na mesma linha em cima; as fichas INPUT, SEND e RETURN ficam dentro da caixa, na linha do interruptor do EQ. O visor do modelo cresce com o amp.
- **EQ: FRENTE | LOOP | POST** (pedido: «no EQ quero FRENTE, LOOP e POST»). POST põe o EQ gráfico no fim de tudo, depois do delay e do reverb (a cauda também passa por ele), em estéreo, e antes do limitador: é o EQ de tudo o que sai. (O Output, o volume do amp, fica antes dos pedais do loop, por isso o POST fica depois dele.) A ficha do amp onde o EQ entra tem a etiqueta «EQ › INPUT», «EQ › SEND» ou «RETURN › EQ», com a cor da posição (azul, laranja, verde). Mudar de posição cala o EQ uns milissegundos (a rampa do bypass) e volta a entrar no sítio novo: sem estalos. O parâmetro é o mesmo (`geq_pos`, com «Post» no fim da lista): os presets abrem iguais.
- **Arrastar os pedais na cadeia** (pedido: «drag n drop deve ser possível na organização dos pedais na chain»). Fora do modo Editar, arrastar um pedal (depois de mexer 12 px) muda-o de lugar: uma barra amarela mostra onde fica e os cabos redesenham-se ao largar. Um toque continua a ligar e desligar, e o toque longo abre o painel.
  - **A ordem dos mosaicos é a ordem do som.** Em frente, os sete pedais por qualquer ordem (Boost antes do Overdrive empurra-o; depois, só sobe o volume). No loop, o EQ paramétrico, o chorus e o tremolo trocam entre si; o **delay e o reverb ficam sempre no fim**, por esta ordem (são estéreo e fecham o loop): arrastá-los para o meio volta a pô-los no fim.
  - A ordem fica no estado e nos presets (`ordemFrente`, `ordemLoop`); os presets antigos abrem com a ordem de sempre e, ao carregar um preset, os mosaicos arrumam-se pela ordem dele. Mudar no modo Editar ou com o «+ PEDAL» também muda a ordem do som.
  - Trocar a ordem com som a passar: a cadeia baixa até ao silêncio em 6 ms, troca e volta a subir (sem estalos e sem pedir memória na thread de áudio).
  - **Passar um pedal da FRENTE para o LOOP não se faz**: os pedais em frente são mono e o loop tem a parte estéreo (chorus, delay, reverb); trocar exigia duplicar os pedais e mexer no motor todo.

## Novidades da v0.28
- **Atualizar sem sair do programa** (pedido: «atualizar direto do site»). No programa para Windows, o botão «Versão nova ↓» abre uma janela do próprio Tonedraw: «Atualizar para a versão X? O Tonedraw fecha e volta a abrir.» Com «Atualizar»:
  - descarrega o `Tonedraw-Windows.zip` de https://tonedraw.com/download/ (endereço fixo) numa thread à parte, com a barra do progresso e o botão **Cancelar**, para a pasta temporária;
  - confere o **SHA-256** do zip com o que vem no `versao.txt` (linha nova `sha256=`, escrita pelo fluxo «Versão»), que o zip tem o `Tonedraw.exe` e que não há caminhos com `..` nem absolutos; se algo não bater, não instala nada e oferece o site;
  - extrai o zip, escreve um script de PowerShell (feito pelo programa, não vem no zip) e fecha-se como ao sair (guarda o estado). O script espera que o Tonedraw feche, guarda uma cópia do que estava em `copia-antes-<versão antiga>` ao lado da pasta do programa (se já houver uma, fica como está), copia o `Tonedraw.exe` e a `Tonedraw-NAM-AVX2.dll` para a pasta onde o programa estava a correr e, se o plugin estiver em `C:\Program Files\Common Files\VST3\Tonedraw.vst3`, atualiza-o pedindo administrador ao Windows. Se a cópia do programa falhar, volta a pôr o que estava. No fim volta a abrir o Tonedraw.
  - Ao abrir, o programa lê o que o script deixou (`Documentos\Tonedraw\atualizacao.txt`): se a instalação falhou, ou se o plugin VST3 ficou por atualizar (administrador recusado, ou o plugin aberto num programa de gravação), avisa. Tudo fica escrito no registo (`Documentos\Tonedraw\registo.txt`).
  - Sem rede, sem espaço, com o zip estragado ou numa versão publicada sem o `sha256`: uma mensagem clara e o botão «Abrir o site», como até aqui.
  - **No plugin** (dentro de um programa de gravação a DLL está em uso) e no Mac, o botão continua a abrir o site.
  - **A primeira atualização automática só funciona a partir da 0.28 instalada**: quem tem a 0.27 ou anterior instala esta à mão, como sempre (descarregar o zip e correr o `INSTALAR.bat`). Daí em diante, as seguintes já se instalam pelo botão.

## Novidades da v0.27
- **Noise gate novo: deixa a nota morrer** (queixa: «o gate corta o sustain»). Continua a ouvir a guitarra limpa e a atuar num só ponto, à saída do amp, em mono, mas deixou de ser um gate de abrir e fechar:
  - **Expansor**: abaixo do fecho (8 dB abaixo do Limiar), cada dB que a guitarra desce tira mais **(razão − 1)** dB, até à **atenuação máxima** (o *range*). Uma nota longa vai baixando com a própria descida, em vez de ser cortada de uma vez: com o Limiar de origem e 4:1, uma nota que morre a 12 dB/s ouve-se até 4,3 s (com o gate de antes, 3,85 s; sem gate, 4,8 s) e no fim desce no máximo a ~75 dB/s, contra ~570 dB/s do gate de antes.
  - **O fecho segue a guitarra**: a descida do ganho pode ir até 1,5 vezes a velocidade a que o som da guitarra está a cair (medida nos últimos 24 ms). Depois de um **palm mute** fecha em ~27 ms (até -20 dB; ~34 ms até ao fundo), sem esperar a retenção; o gate de antes nem fechava entre golpes a 16 avos lentos.
  - **Sobe devagar** (20 dB/s) a não ser que venha uma nota nova acima do Limiar: os batimentos de um acorde a morrer não fazem o som tremer.
  - O envelope é o pico numa janela de 16 ms (sem ondular com a forma de onda das notas graves), num filtro de 80 Hz a 5 kHz: o zumbido e o chiado não o mantêm aberto. O ganho muda em rampa, amostra a amostra (sem estalos).
  - Botões novos no painel do Gate: **Atenuação (range)** (-80 a -10 dB, por omissão -40), **Razão** (1,5:1 a 20:1, por omissão 8:1: mais baixa, a nota desce mais suave; mais alta, mais perto de um gate) e **Retenção (hold)** (0 a 300 ms, por omissão 40). O **Fecho** passou a ser a velocidade mínima de descida (100 ms = 60 dB/s). Os presets antigos abrem com os valores novos de origem.
  - Em silêncio, o ruído fica no fundo do range (-40 dB por omissão; o gate de antes ia até -80: quem quiser mais silêncio baixa a Atenuação). **«Medir o ruído»** põe agora o Limiar onde o ruído chega ao range com a razão escolhida. Com a razão de origem, **8:1**, o limiar medido fica perto do de antes e a nota de teste ouve-se até ao fim (4,8 s, como sem gate), a descer suave (~28 dB/s), com o ruído no range. Com 4:1 o limiar fica ~20 dB acima do ruído e a nota acaba mais cedo (4,4 s).
  - Desenho tirado da pesquisa (`docs/dsp/pesquisa-dsp.md`) e a respeitar as patentes que ainda valem: um só ponto de ganho, um só envelope (nada de pares rápido/lento com janela em dB) e nada de libertação exponencial por conversão logarítmica.
- **Octaver: o modo «Acordes rápido» passou a ser polifónico por sub-bandas** (escala de fase em sub-bandas, o método ERB-PS2 de E. Thuillier, 2016, com a disposição das bandas do terrarium-poly-octave, licença MIT). A guitarra desce para ~12 kHz e passa por 80 filtros complexos estreitos (60 Hz a 1,7 kHz); em cada banda a fase é multiplicada diretamente (dobrada para a oitava acima, a metade para a de baixo, com o sinal a trocar a cada volta, como o flip-flop dos octavers analógicos, mas por banda). Sem estimar frequências nem osciladores.
  - **A oitava abaixo chega em ~5 ms** num Lá de 220 Hz (~4 ms a 440 Hz, ~8 ms a 110 Hz), contra ~21 ms do «Acordes rápido» de antes e ~39 ms do «Acordes».
  - **Acordes**: num Lá maior as três notas saem uma oitava abaixo (37,8 dB acima do "lixo" no Lá3, contra 10 dB do Acordes), e a nota fantasma mais forte fica ~27 dB abaixo das certas.
  - **A oitava acima** sai certa mas demora mais a encher (~15–20 ms a chegar, ~30–40 ms ao volume todo) e é um pouco mais áspera nos acordes (fantasmas a ~-15 dB): para a oitava acima em acordes o «Acordes» continua a ser o mais limpo.
  - CPU: ~36 µs por bloco de 256 a 48 kHz (o phase vocoder de antes ~62 µs). Funciona de 22,05 a 192 kHz. O motor também faz duas oitavas abaixo (testado, ainda sem botão).
  - O id e o lugar na lista do Modo não mudaram: os presets com «Acordes rápido» abrem com o motor novo. O Clássico, o Natural e o Acordes ficam iguais.
- **Reverb novo** (Sala, Plate e Hall; a Mola fica como estava), escrito de raiz a partir dos artigos publicados:
  - **Plate**: o "tanque" de Dattorro (1997): quatro passa-tudo de difusão à entrada e um laço em forma de oito, com dois passa-tudo modulados devagar, atrasos e amortecimento. Denso e brilhante.
  - **Sala** e **Hall**: uma rede de 8 linhas de atraso cruzadas por uma matriz de Hadamard (FDN). Cada linha perde o que deve pelo seu comprimento (todas decaem ao mesmo ritmo), um filtro em cada linha encurta os agudos e 4 das 8 linhas são moduladas, o que tira a cor metálica. A Sala tem linhas de 23 a 49 ms, o Hall de 41 a 87 ms.
  - **Os presets antigos soam perto do que soavam**: o Tamanho dá o mesmo tempo de decaimento do reverb antigo e o volume foi acertado contra ele, com a mesma Mistura. Medido na banda dos 500 Hz (antes → agora, com o Tamanho a 50 %): Sala 1,69 → 1,56 s, Plate 1,96 → 2,05 s, Hall 2,76 → 2,58 s; volume a ±1,1 dB nos três tipos, com o Tamanho de 0 a 100 %. A cauda ficou mais lisa (o eco mais forte de cada milissegundo sobre a média: Sala +7,8 → +6,4 dB).
  - **Pré-atraso extra** (0 a 250 ms; soma-se aos 12 ms do Plate e aos 35 do Hall) e **Amortecimento** (a 50 % é o de cada tipo; a 0 % os agudos duram tanto como os graves, a 100 % a cauda fica escura).
  - **Shimmer** (0 a 100 %) e **Intervalo do shimmer** (**Oitava (+12)** ou **Quinta (+7)**): um transpositor dentro do laço do reverb, por isso cada volta sobe mais um intervalo e a cauda sobe enquanto se desvanece. No ramo, um passa-alto de 200 Hz, um passa-baixo de 8 kHz e um limitador suave: a 100 % durante 30 s não acumula graves e não passa de 0 dBFS (com a Mistura a 100 %).
  - **Hold (congelar a cauda)**, logo a seguir ao Tipo no painel (e no MIDI learn, como qualquer botão): a cauda fica a soar para sempre, sem perder volume (30 s a ±0,35 dB) e sem estalido ao entrar e ao sair (cruzamento de 80 ms). O que se toca durante o Hold não entra no reverb. Com o shimmer, a cauda congela também (não continua a subir). O mosaico diz «· HOLD».
  - CPU por bloco de 256 a 48 kHz (num PC da nuvem): Sala e Hall ~27 µs, Plate ~21 µs, mais ~3 µs com o shimmer (o reverb antigo gastava ~10 µs, mas também com o reverb desligado: agora, desligado, não gasta nada).
- **Delay com vozes** (painel do DELAY, **Voz**):
  - **Digital**: a de sempre. Com os botões de origem soa exatamente como antes (comparado amostra a amostra), também no ping-pong.
  - **Fita**: wow e flutter com uma parte aleatória, saturação suave a gravar na fita, as repetições a perderem agudos uma a uma e, ao mudar o Tempo, a afinação desliza como uma fita a mudar de velocidade.
  - **Analógico**: um modelo simplificado de um delay de "balde" (BBD): as repetições escuras e quentes (os filtros seguem o relógio da linha: quanto mais tempo, mais escuras), saturação leve e uma modulação lenta.
  - **Idade da fita/BBD** (0 a 100 %, por omissão 30 %): mais wow e flutter, mais saturação e repetições mais escuras.
- **Corte de graves** e **Corte de agudos** no laço do delay (em todas as vozes). O Corte de agudos por omissão (4 kHz) é o que o delay sempre teve; no máximo (20 kHz) fica desligado, e o Corte de graves no mínimo (20 Hz) também.
- **Ducking** (0 a 100 %): as repetições baixam enquanto se toca e voltam quando se pára (a 50 %, cerca de -4 dB a tocar com a guitarra sintética).
- **Repetições até 110 %**: acima de 100 % o delay auto-oscila, preso por um limitador suave (20 s a 110 % ficam a ±3 dB, nas três vozes). O MIDI que manda nas Repetições continua a ir até 90 %. Atenção: as automações das Repetições num projeto antigo do programa de gravação mudam um pouco (a escala do botão passou de 0–90 a 0–110 %); os presets não mudam.
- Por ouvir com uma guitarra: o shimmer (sobretudo no Plate, que sobe menos), as vozes Fita e Analógico, o ducking e o Hold. Medidos só nos testes, com a guitarra sintética.

## Novidades da v0.26
- **Overdrive com dois modos novos, feitos a partir dos circuitos clássicos** (modelos de comportamento escritos de raiz; a curva dos díodos é a equação deles, a de Shockley, e não um tanh). No painel do OVERDRIVE, em **Voz**, no fim da lista:
  - **Clássico**: os díodos no laço de realimentação do amplificador operacional, como nos overdrives de médios dos anos 70/80. O som limpo passa sempre e soma-se ao que satura, e só o que passa um passa-altos de 720 Hz entra no ganho: a **bossa nos médios** e o **grave limpo** (com uma nota fraca, 1 kHz sai 14 dB acima dos 100 Hz). O ganho vai de +21 a +41 dB e, com o Drive, um condensador do laço corta os agudos cada vez mais cedo (de 61 a 5,7 kHz).
  - **Corte duro**: díodos à massa depois de um ganho muito maior (+20 a +60 dB), como nos distorções de amplificador operacional: corta mais duro, mais harmónicos ímpares. Antes do corte, o passa-baixo do amplificador desce com o Drive (com o Drive a 10, menos 8 dB aos 8 kHz do que a 5).
  - Nestes dois modos, um passa-baixo de saída a 8,5 kHz: o chiado de cima não sobe mais do que o ganho obriga.
- **Díodos** (só nos modos Clássico e Corte duro): **Silício** (o de origem, simétrico), **Germânio** (corta mais cedo — 0,33 V contra 0,65 V do silício — e mais suave, e os dois díodos um pouco diferentes: harmónicos pares), **LED** (corta tarde, a 1,75 V: mais alto, mais aberto, mais dinâmica) e **Assimétrico** (um silício de um lado e dois do outro: harmónicos pares, como uma válvula).
- **Mais botões no Overdrive, para todas as vozes**:
  - **Aperto** (100 a 1500 Hz, por omissão 720): a frequência do passa-altos que alimenta a saturação. Mais baixo deixa entrar mais graves no corte (mais gordo), mais alto aperta (mais "à frente").
  - **Médios** (0 a 10, a 5 não mexe) e **Médios: frequência** (400 Hz a 2 kHz): uma bossa ou um corte de até 9 dB depois da saturação (o volume compensa um terço).
  - **Mistura** (por omissão 100 %): junta o som limpo ao saturado, para engordar sem perder o ataque.
  - Com os valores de origem as vozes de antes soam exatamente como antes (comparado amostra a amostra): os presets não mudam. Cada modo e cada díodo, com o Nível a 5, ficam a ±0,2 dB uns dos outros com qualquer Drive (acertado com a guitarra sintética dos testes; falta confirmar com uma DI a sério). Trocar de modo ou de díodo com o som a passar não estala.
  - Aliasing com o Drive a 10 (seno agudo): Clássico -39 / -54 / -66 dB, Corte duro -35 / -49 / -60 dB (Normal / Alta / Máxima), contra -31 / -44 / -57 dB da Suave. CPU por bloco de 256 a 48 kHz (num PC da nuvem): ~45 µs na Normal, ~100 na Alta, ~180 na Máxima (a Suave ~5 / 17 / 31).
- **Boost: tipo novo «Quente»** (no fim da lista dos tipos): um andar a transístor de efeito de campo. Graves um pouco apertados, uma bossa larga e leve, a entrada com um passa-baixo suave (o "fizz" não satura), uma saturação assimétrica sempre presente (um pouco de harmónicos pares com o Nível baixo, mais com ele alto) e um **passa-baixo de saída** a 7,5 kHz que o **Foco** desloca (aqui é o brilho: de 3,7 a 15 kHz). Soa tão alto como o Médios com o mesmo Nível. A 24 dB tem muito menos aliasing (-56 dB contra -38 dB do Médios) e o chiado acima dos 8 kHz sobe 2 dB em vez de 18.
- **Boost a mais de 12 dB com menos aspereza**: a saturação do topo tem agora anti-aliasing; a 24 dB, com um seno de 3 kHz, o aliasing do Médios desce de -35 para -42 dB e o do Agudos de -19 para -30 dB. Até aos 12 dB nada muda (o Boost é linear e não tem aliasing; o Nível 6 por omissão soa igual).
- **Sem estalos ao rodar botões**: os Graves, Médios e Agudos do amp, o Foco, o Tipo e o ligar do Boost, o EQ gráfico e o EQ paramétrico mudavam os filtros aos saltos (de bloco em bloco) e estalavam baixinho ao rodar um botão (o Agudos do amp, a ir e vir, punha "zipper" a -48 dB de um seno de 220 Hz). Agora os filtros deslizam amostra a amostra: abaixo de -97 dB. Ligar o **chorus** também dava um estalinho (as linhas de atraso tinham som velho): agora recomeçam limpas. Parado, o som é o mesmo.
- **A lista dos modelos NAM e os painéis pintam-se 5x mais depressa** (a lista com 600 modelos: de 9,6 para 1,8 ms por pintura, sem placa gráfica): eram transparentes e cada repintura (o rato, rolar a lista, os medidores do Palco) voltava a pintar o Palco por trás. O áudio nunca espera pela interface (não há trancas no caminho do som), mas uma interface pesada tira CPU.
- **Ruído, medido peça a peça** (`BactoneTeste --ruido`): com silêncio à entrada, a saída é silêncio exato com todos os pedais ligados (nada gera ruído sozinho: sem dither, denormais nem filtros instáveis); com ruído de placa (-80 dBFS com zumbido), cada pedal sobe o ruído o mesmo que sobe uma nota fraca (o ganho dele), e o gate de origem tira-o (-156 dBFS). A reamostragem do NAM (modelos de 48 kHz a 44,1/88,2/96 kHz) fica abaixo de -96 dB. Fica a saber: **o limitador da saída** (acima de -1 dBFS) junta aliasing (-29 a -45 dB com um seno agudo) quando trabalha: se a luz de clip acender, baixar o Master.

## Novidades da v0.25
- **O inglês chega ao resto do programa** (Português / English, no Estilo):
  - **Nomes dos parâmetros no programa de gravação** (Reaper, Cubase…): «Delay Mix», «Gate Threshold», «Graphic EQ 1.6 kHz»… Ficam na língua escolhida quando o plugin abre (os anfitriões guardam-nos): ao trocar de língua, mudam quando se reabre o projeto. Os ids não mudam, por isso os presets, as automações e o MIDI aprendido continuam a funcionar em qualquer das línguas (um estado guardado em inglês abre igual em português). As opções das listas («Room», «Dotted 1/8»…) acompanham logo a língua, e o anfitrião aceita-as escritas nas duas.
  - **Menu do MIDI learn** (clique direito num mosaico): o nome do parâmetro e o «Note 60» na língua de agora.
  - **Mensagens de erro** ao importar ou carregar um modelo NAM ou uma IR, e ao gravar a DI («It doesn't look like a cabinet IR: it's 3.0 s long…»). A razão que a biblioteca NAM dá vem sempre em inglês.
  - **Presets de fábrica**: mostram-se em inglês («Bright Clean», «Ambient Pad»…) na lista, no cabeçalho e na setlist; o ficheiro continua com o nome português, e os presets do utilizador ficam como estão.
  - **Ao contrário, em português: a janela da Placa de som** (e as do programa standalone: guardar/abrir estado) estava sempre em inglês, por ser do JUCE; agora sai em português («Frequência de amostragem», «Tamanho do buffer», «Canais de entrada ligados»…). Ficam em inglês o «Feedback Loop» / «Mute audio input» e os «samples (… ms)» dos tamanhos do buffer, que o JUCE escreve sem passar pela tradução.
  - **O zip**: o `LEIA-ME.txt` tem também a versão inglesa, e o `INSTALAR.bat` e o `DESINSTALAR.bat` dizem tudo nas duas línguas, uma a seguir à outra.
- Site: a captura da lista dos modelos (`palco-modelos.webp`) também em inglês.
- Efeitos pedidos no questionário aos utilizadores. Os pedais novos nascem fora das filas (esperam no «+ PEDAL»): a disposição de origem não muda. Todos feitos de raiz, com técnicas de domínio público, e medidos só nos testes (guitarra sintética, senos e ruído): falta ouvi-los com uma guitarra.
- **Univibe** (novo, em frente ao amp, a seguir ao Phaser; tecla U): o "vibrato de lâmpada" do fim dos anos 60. Quatro filtros passa-tudo com frequências desencontradas (110, 330, 1000 e 3200 Hz com a lâmpada a meio), a mexer juntas ao ritmo de uma lâmpada que acende depressa e apaga devagar (sobe em 30 % do ciclo, desce nos outros 70 %). **Modo**: **Chorus** (o som direto com o dos filtros: o "pulsar" dos vales a andar) ou **Vibrato** (só os filtros: a altura da nota a variar, cerca de ±10 cents a fundo); **Velocidade** (0,3 a 10 Hz, por omissão 1,5), **Intensidade** (por omissão 70 %), **Volume** (5 = o volume sem pedal, ±12 dB). Trocar de modo a tocar não estala.
- **Reverb de mola**: o tipo novo **Mola** no painel do REVERB (Sala, Plate, Hall, Mola). Duas molas, cada uma com a dispersão (os agudos chegam depois dos graves: o "chirp" dos tanques de mola), o eco de cada ida e volta na mola (o "drip", sobretudo nos ataques) e a cauda que escurece. **Mistura** como nos outros; o **Tamanho** é o decaimento (de 1 a 4 s). Uma mola para cada lado (estéreo). Com a mesma Mistura soa perto do volume da Sala.
- **EQ paramétrico** (novo pedal **PARAM EQ**, o primeiro do loop, a seguir ao amp; tecla H): **passa-alto** (20 a 400 Hz; no mínimo fica desligado), **graves** em prateleira (frequência 40 a 500 Hz, ±15 dB), **médios** em sino (frequência 150 Hz a 6 kHz, ±15 dB, **Q** 0,3 a 8), **agudos** em prateleira (1 a 10 kHz, ±15 dB) e **passa-baixo** (2 a 20 kHz; no máximo fica desligado). O painel desenha a **curva**. O mosaico mostra os três ganhos (graves / médios / agudos), ou «plano». Com os ganhos a 0 não mexe no som.
- **Compressor com Ataque, Libertação e Mistura**, no painel do COMPRESSOR: **Ataque** (0,5 a 100 ms, por omissão 5: com mais, o ataque da palheta passa antes de comprimir), **Libertação** (20 a 1500 ms, por omissão 150) e **Mistura (em paralelo)** (por omissão 100 %: só o comprimido, como sempre; menos mistura o direto, a compressão "em paralelo" que mantém o ataque). O mosaico mostra a **redução de ganho** («redução 6,2 dB») enquanto comprime. Com os valores por omissão soa exatamente como antes (comparado amostra a amostra): os presets não mudam.
- **Qualidade do Overdrive e do Fuzz** (no painel de cada um, «Qualidade»: **Normal**, **Alta (2x)** ou **Máxima (4x)**). A curva de saturação corre a uma taxa mais alta (sobreamostragem), o que tira o aliasing: o "lixo" inarmónico das notas agudas com muito ganho. O Overdrive passa de nenhuma sobreamostragem a 2x ou 4x; o Fuzz, que já corria a 4x, passa a 8x ou 16x. Medido com um seno de 4567 Hz e o Drive no máximo: no Overdrive o aliasing desce de -31 dB para -44 dB (Alta) e -57 dB (Máxima); no Fuzz de -54 dB para -67 dB e -77 dB. Gasta mais CPU (por bloco de 256 a 48 kHz, a mais do que na Normal: Overdrive cerca de +10 e +20 µs, Fuzz +20 e +55 µs) e junta 4 a 6 amostras de latência (0,1 ms), que o programa diz ao programa de gravação; com o pedal desligado o atraso fica o mesmo, para o som não saltar ao carregar no pedal. Por omissão fica Normal: os presets soam igual. O resto do som (os filtros, o volume) não muda.
- **Octaver no modo Acordes com metade do CPU**, com o mesmo som: as duas vozes (abaixo e acima) faziam cada uma a sua análise do som; agora fazem uma só, e as duas sínteses fazem-se numa só FFT. De ~270 para ~130 µs por bloco de 256 a 48 kHz (Acordes rápido: de ~165 para ~90 µs); era a parte mais cara do programa. A saída fica igual à de antes (diferença máxima 1e-7, arredondamentos).
- **Trocar de IR com o som a correr podia rebentar o programa** (raro, mas real: «double free» apanhado pelos testes novos ao trocar de IR e de preset muitas vezes por segundo). A convolução do JUCE só aceita IR novas da thread de áudio; o programa mandava-as da interface. Agora a IR é preparada na interface e entregue à thread de áudio, sem pedidos de memória.
- **Mais robusto com ficheiros estragados.** Um modelo NAM com pesos a menos (que podia rebentar o programa), pesos NaN ou infinitos, uma arquitetura absurda (canais ou dilatações gigantes, que pediam gigabytes) ou um ficheiro de mais de 200 MB é recusado com a razão («Modelo estragado: tem 120 pesos e a arquitetura pede 131»), e o canal fica com o modelo que tinha. IR com NaN, sem amostras, com taxas absurdas ou só zeros são recusadas (as estranhas mas boas, de 8 kHz, 64 canais ou 60 s, carregam). Um modelo que dê infinitos a meio do som fica em silêncio em vez de deixar NaN no delay e no reverb para sempre; e, se mesmo assim chegasse um NaN à saída, sai silêncio e os efeitos com memória recomeçam limpos.
- **Testes novos** (para quem compila): ficheiros estragados de todos os tipos (modelos, IR, presets, `Palco.json`, listas), trocas de modelo, IR, preset, canal e modo de outra thread com o som a correr (sem NaN, sem estalidos, sem pedidos de memória na thread de áudio), taxas de 22,05 a 192 kHz com blocos de 1 a 4096 amostras e de tamanho variável, `prepareToPlay` repetido, sinais extremos (silêncio, contínua, ±1, ruído, denormais).

## Novidades da v0.24
- **O EQ passou para a linha do amp e deixou de ser um pedal.** Fica ao lado do amp nos três estilos, sempre à vista, e o lugar que ocupava no loop fica livre para outro pedal. Em baixo, no mosaico, o interruptor **FRENTE | LOOP** escolhe onde ele entra no som: em **frente** do amp (o último antes do modelo: molda o que entra na distorção, como um EQ no chão antes do amp) ou no **loop** (depois do modelo, o de sempre: molda o som já distorcido). Por omissão fica no loop, e os presets de antes soam igual. A tecla continua a ser o A. Quem tinha tirado o EQ da fila volta a vê-lo; para o esconder, o modo Editar.
- **Nomes dos pedais todos iguais**: nas duas filas de pedais, os nomes têm agora o mesmo tamanho de letra (o do nome que menos cabe) e ficam todos à mesma altura, com ou sem teclas por baixo (Octaver).
- **Boost com tipos, Foco e mais alcance.** No painel do BOOST:
  - **Tipo**: **Limpo** (só volume, igual em todas as frequências), **Médios** (o Boost de sempre: menos graves, bossa nos 800 Hz; é o que fica por omissão), **Agudos** (o "treble booster" clássico: os graves descem 10 dB e há uma bossa nos 2,5 kHz) e **Gordo** (+3 dB de graves e uma bossa nos 300 Hz). O Agudos e o Gordo soam tão alto como o Médios com o mesmo Nível; o Limpo é só o Nível.
  - **Foco** (0 a 10): desloca a bossa uma oitava para cada lado (no Médios, de 400 Hz a 1,6 kHz). A 5 fica onde estava.
  - **Nível até 24 dB** (era até 12). Até aos 12 dB é o de antes; daí para cima entra aos poucos uma saturação suave que arredonda os picos (a direito até 0,5, nunca passa de 1,5), em vez de mandar o sinal sem fim para o amp.
- **Overdrive com três vozes e botão Graves.** No painel do OVERDRIVE:
  - **Voz**: **Suave** (a de sempre, por omissão), **Médios** (aperta os graves antes de saturar e tem uma bossa de +6 dB nos 800 Hz) e **Transparente** (menos ganho, mais cheia, e o som limpo somado ao saturado: com pouco Drive manda o limpo). As duas novas cortam assimétrico (harmónicos pares, como uma válvula); a Suave continua simétrica. Trocar de voz com o som a passar não estala.
  - **Graves** (0 a 10): quanto do som inteiro, com os graves, entra na saturação. A 5 é o de sempre; a 0 fica fino e à frente; a 10, cheio e mais mole.
  - As três vozes ficam perto do volume sem pedal com o Nível a 5, com qualquer Drive (medido só com a guitarra sintética dos testes: falta acertar com uma DI a sério).
- **Octaver: Tom da oitava** (0 a 10, no painel do OCTAVER): um filtro só na oitava abaixo. A 5 não mexe; para baixo tira-lhe os agudos (fica só o peso), para cima dá-lhos (mais definição). O volume acompanha.
- Com os valores por omissão, os três pedais soam exatamente como antes (comparado amostra a amostra): os presets guardados não mudam.


## Novidades da v0.23
- **O programa em inglês** (Português / English): no botão **Estilo** do cabeçalho (e no do modo Editar), a lista ganhou a secção «LÍNGUA / LANGUAGE». Muda logo tudo o que o Palco mostra: mosaicos, painéis (nomes dos parâmetros e das opções), menus, avisos do amp, afinador, barra de baixo e janelas de perguntas. A escolha fica guardada em `Documentos\Tonedraw\Lingua.txt`; na primeira vez, o programa abre em português se o Windows estiver em português e em inglês nos outros casos. Os números passam a ter ponto em inglês («1.5 Hz») e vírgula em português. Não mudam com a língua: os nomes dos presets, dos modelos e dos ficheiros (são de quem os fez), os nomes dos parâmetros no programa de gravação (automação) e as mensagens de erro ao ler um ficheiro.
- **4 lugares em frente do amp e 4 no loop, à escolha.** Cada fila de pedais tem 4 lugares e escolhe-se o que lá fica: o **×** tira um pedal, o **+ PEDAL** põe outro no lugar livre (entra onde soa, pela ordem do som). Em frente: Compressor, Octaver, Fuzz, Overdrive, Boost e Phaser; no loop: EQ, Chorus, Tremolo, Delay e Reverb. De origem vêm o Compressor, o Fuzz, o Overdrive e o Boost em frente e o EQ, o Chorus, o Delay e o Reverb no loop (o Octaver, o Phaser e o Tremolo esperam no «+ PEDAL»). Com a fila cheia, tira-se um para pôr outro. Quem já tinha uma disposição guardada com 5 pedais numa fila fica com ela; «Repor» dá a de 4.
- **Phaser** (novo, em frente ao amp, depois do Boost; tecla Y): 4 andares, com Velocidade, Profundidade e Ressonância. Feito de raiz com filtros passa-tudo (o desenho clássico, de domínio público).
- **Registo do programa** (só no programa, não no plugin): `Documentos\Tonedraw\registo.txt` guarda o arranque (versão e Windows), os erros que apareceram no ecrã, as falhas de áudio (com o CPU, a taxa e o bloco) e, se o programa rebentar, onde foi. Fica no computador: ninguém o envia sozinho. Se houver um problema, é o ficheiro a mandar. Não passa de 300 KB.
- **Aviso de versão nova** (só no programa): ao arrancar, lê o número da última versão em tonedraw.com/download/versao.txt (o pedido não leva nada do utilizador); se houver uma mais nova, aparece o botão «Versão nova ↓» ao lado do logótipo; a partir da 0.28 instala-a sem sair do programa (ver «Novidades da v0.28»), no plugin abre o site. Uma compilação feita à mão não procura.
- **Zip com parte da biblioteca, sem compilar**: na pasta que sai do zip, duplo clique no `ZIP-COM-BIBLIOTECA.bat`, escrever as pastas de modelos que entram (por omissão `PRS,Marshall,Fender,Mesa`; basta um bocado do nome; `*` leva todas) e fica no Ambiente de trabalho um `Tonedraw-Windows-com-biblioteca.zip` com o programa, os modelos dessas pastas e as IR. No outro PC, o INSTALAR.bat copia-os para Documentos\Tonedraw. É só para os teus PCs: os modelos e as IR são de outras pessoas.
- **Mudar de modelo NAM mais leve com a biblioteca grande**: as setas, a barra do NAM e o MIDI percorriam a pasta dos modelos inteira três vezes a cada toque; agora a lista fica guardada uns segundos (lê-se de novo ao abrir a lista, ao importar ou ao fim de 10 s). Carregar o modelo em si demora cerca de 30 ms.
- **O áudio no ecrã**: no cabeçalho, ao lado do medidor de entrada, «CPU 12 % · 48 kHz · 128 · 7,2 ms»: quanto do tempo de cada bloco o programa gasta (o pior do último meio segundo), a taxa de amostragem, o tamanho do bloco e a latência total que a placa diz ter (entrada + saída, só no programa). Se algum bloco passar do tempo (um estalido), conta «N FALHAS» e a linha fica a vermelho uns segundos; também fica a vermelho com o CPU a 80 % ou mais. O programa em si não acrescenta latência a 48 kHz (a 44,1 kHz, 0,75 ms da reamostragem do NAM): a latência é a do bloco da placa (ASIO, 64 ou 128 amostras).
- **Mudar de modelo NAM com a pedaleira (MIDI learn)**: clique direito no **‹ ANT.** ou no **SEG. ›** da barra do NAM › MIDI learn, e carrega num botão do controlador. Cada toque passa ao modelo anterior ou seguinte do canal que está a tocar. (No plugin, só com a janela aberta.)
- **Sem pedidos de memória na thread de áudio**: mudar o EQ para 10 bandas e ligar o filtro de zumbido pediam memória a meio do som (um risco de estalido); já não. Um teste novo conta-os (zero em 1300 blocos, a mexer em tudo), e os testes passam a correr também com os verificadores de memória (ASan e UBSan) no GitHub.
- **Menos ruído com o gate aberto** (queixa: «tenho ruído mesmo quando o gate está aberto»). O painel do Gate passa a «RUÍDO: GATE E FILTROS», com duas coisas que atuam enquanto se toca:
  - **Filtro de zumbido da corrente** (Desligado, 50 Hz ou 60 Hz): tira o zumbido e os seus harmónicos até aos 400 Hz, logo à entrada, com filtros muito estreitos (as notas passam: o Sol de 98 Hz perde 1,4 dB, as outras menos).
  - **Redução de chiado** (0 a 100 %, por omissão 60 %): um passa-baixo que acompanha a nota, como nos pedais de redução de ruído. Com a guitarra forte não mexe em nada; à medida que a nota morre fecha os agudos, que é onde o chiado se ouve por baixo de uma nota a acabar. O ataque de cada nota abre-o logo. Desde a v0.68 também fica aberto enquanto os agudos à saída do amp estão bem acima dos do chiado (aprendidos com o gate fechado): com ganho alto a nota continua forte depois de a guitarra morrer e o chiado fica tapado.
  - **«Medir o ruído»** passa a ver também se há zumbido da corrente e liga o filtro certo sozinho (e mede o ruído já sem ele, para o limiar ficar mais baixo).
- **Barra de navegação dos modelos NAM**, na grelha do amp, a toda a largura: **« pasta anterior**, **‹ anterior**, **› seguinte**, **» pasta seguinte** (salta para o primeiro modelo de cada pasta), **☆ marcar favorito**, **★› favorito seguinte** (anda só entre os marcados) e **⇄ A/B** (volta ao modelo de antes, para comparar dois). Com tantos modelos: saltar de pasta em pasta, ouvir com ‹ ›, marcar os bons com ☆ e depois andar só nos favoritos. No modo concerto a barra some.
- **A versão no ecrã**: ao lado do logótipo aparece a versão, o dia em que foi compilada e o commit (por exemplo «0.23 · 28/11/2026 · 2d16300»), para se saber qual está mesmo a correr. Se depois de instalar continuar a ver a versão antiga: fechar o Tonedraw e o programa de gravação (o plugin aberto não se substitui) e correr o INSTALAR.bat outra vez.
- **EQ gráfico de 5 ou 10 bandas.** O botão «5 | 10» no mosaico do EQ (e «Bandas» no painel) troca. As 5 de sempre (80 Hz, 240 Hz, 750 Hz, 2,2 kHz, 6,6 kHz, largas) ou 10 mais estreitas na série ISO de 2/3 de oitava: **100, 160, 250, 400, 630 Hz, 1, 1,6, 2,5, 4 e 6,3 kHz** (Q 2). Abaixo de 100 Hz e acima de 6,3 kHz a cabine já corta quase tudo numa guitarra, por isso as 10 bandas ficam onde se ouvem: o peso (100), a lama (250), o som de caixa (400), o "honk" dos médios (630 a 1 kHz), o ataque (1,6 a 2,5 kHz), o "fizz" (4 kHz) e o ar (6,3 kHz). Cada modo guarda os seus faders: trocar não perde o outro. Por omissão, 5 bandas: os presets de antes soam igual.
- **Noise gate novo, ligado por omissão** (queixa: «muito ruído»). O programa não junta ruído (com silêncio à entrada sai silêncio): é o chiado e o zumbido da placa e da guitarra, que um modelo de alto ganho sobe 30 a 40 dB. O gate novo ouve a guitarra limpa à entrada e **corta à saída do amp**, onde está o chiado do modelo e dos pedais (como os gates com entrada e saída separadas). Abre no Limiar e só fecha 6 dB abaixo, depois de 60 ms sem som (o fim das notas não treme), até -80 dB no tempo de **Fecho** (novo, 100 ms). Limiar de origem -60 dB. No painel do Gate, **«Medir o ruído»**: 2 segundos sem tocar, com as cordas abafadas, e o limiar fica 10 dB acima do pico do ruído da tua placa. O detetor ignora os graves (passa-alto a 100 Hz), para o zumbido não o manter aberto. Os presets antigos guardam o gate como estava.
- **Lista dos modelos NAM em ecrã inteiro** (tocar no visor do modelo): a procura filtra enquanto escreves; à esquerda Todos, ★ Favoritos, Últimos usados e cada pasta. Um toque carrega logo e a lista fica aberta, para ouvir vários seguidos; duplo toque (ou Enter) fica com esse; ↑ ↓ andam e carregam; ☆ junta ou tira dos favoritos. «MAIS OPÇÕES» abre a lista antiga (importar, descarregar, cabine, calibrar).
- **Mudar de modelo NAM mais depressa.** Setas **‹ ›** nas pontas do visor do modelo: o anterior e o seguinte, pela ordem da lista (as pastas e, dentro de cada uma, pelo nome); no fim volta ao princípio. A **roda do rato** por cima do visor também anda, e as teclas **↑ ↓** fazem o mesmo no canal que está a tocar. O visor diz a posição («MODELO NAM DO CRUNCH · 12/340»). Um ficheiro que não carrega salta-se.

## Novidades da v0.22
- **Estilos do Palco** (Editar › «Estilo», vê-se ao carregar em Concluído): **Clássico** (o de sempre: o amp à esquerda, os pedais à direita), **Cadeia numa linha** (pedais em frente, amp e pedais no loop numa só faixa, pela ordem do som; o synth, o looper e as ferramentas por baixo; dá melhor num ecrã largo, a partir de ~1600 px) e **Pedaleira** (o amp em cima, os pedais em frente e no loop por baixo dele, como uma pedaleira, e o synth, o looper e as ferramentas numa coluna à direita). Cada um continua a ajustar-se no Editar (mover, alargar, esconder, cores). Num ecrã estreito e no modo Editar fica tudo empilhado.
- **Tremolo com Onda e Sincronia.** **Onda** (Suave, Triangular ou Quadrada; as três com o mesmo volume médio, e a quadrada com rampas de 4 ms para não estalar) e **Sincronia** (Livre, 1/4, 1/8 pontuada, 1/8, 1/8 tercina ou 1/16: um ciclo por figura, com o andamento do Tap, da DAW ou do metrónomo, como o Delay). Em Livre usa a Velocidade. Por omissão, Livre e Suave: os presets de antes soam igual.
- **Tap e Delay em Livre**: com a Sincronia do Delay em "Livre", tocar no Tap (duas batidas ou mais) põe o Tempo do Delay num tempo da música, como num pedal de delay. Com uma Sincronia escolhida (1/4, 1/8…) continua a ser a figura a mandar.
- **Testes em Linux** (para quem trabalha sem Windows): o `BactoneTeste` compila e corre também em Linux; ver o `CLAUDE.md`.

## Novidades da v0.21
- **Botão "Placa de som"** no cabeçalho do Palco, ao lado de "Editar" (só no programa; no plugin é o programa de gravação que trata da placa): abre as definições de áudio (placa, entrada, saídas, ASIO, tamanho do bloco). Antes só havia o "Options", pequeno, no canto da barra de título, e a barra "a entrada está silenciada" da primeira vez.
- **Num PC sem modelos:** a lista do amp tem "Descarregar modelos gratuitos (tone3000.com)...". Para os teus PCs, o zip com a tua biblioteca (ver "Compilar").
- **O Octaver ganhou três teclas, para tocar as oitavas ao ritmo.** No fundo do mosaico: **▼** (a oitava abaixo), **—** (corta o som direto) e **▲** (uma oitava acima, nova). Enquanto seguras uma tecla, essa voz soa; ao largar, volta ao que estava. O clique no mosaico continua a ligar e desligar o octaver de sempre (a oitava abaixo), tal como a tecla W, o pad 2 do MiniLab e os presets.
  - **A oitava acima tem o carácter de cada modo:** no Clássico, a fundamental da nota elevada ao quadrado (o duplicador dos pedais analógicos, com um filtro que segue a nota, sem atraso); no Natural, a guitarra lida ao dobro da velocidade; nos Acordes, o phase vocoder a subir em vez de descer (funciona com acordes).
  - **O corte** tira o som direto enquanto carregas: com uma oitava, fica só a oitava (ao mesmo volume); sozinho, silêncio, para cortes rítmicos.
  - **No painel (AJUSTAR):** Oitava abaixo, Oitava acima, Direto e, para cada tecla de oitava, **Segurar** (só soa enquanto carregada) ou **Trinco** (cada toque liga ou desliga). O corte segura sempre.
  - **MIDI:** clique direito numa tecla para a aprender. Uma nota ou um botão aprendido faz o mesmo que a tecla: segura enquanto o carregas (a nota a desligar, ou o botão a mandar 0, larga) ou alterna, em Trinco. Atenção: um MIDI que já tivesses aprendido no Octaver passa a segurar; para voltar a alternar, põe a "Tecla abaixo" em Trinco.
  - Cada voz entra e sai em 6 ms, sem estalos, e os motores continuam a ouvir 3 s depois de largares: uma tecla carregada logo a seguir dá a oitava de imediato, também no modo Acordes. Cada voz sozinha e as três juntas ficam perto do volume sem pedal.
  - As teclas funcionam no modo concerto e escondem-se em mosaicos muito pequenos.
  - Para ouvir com a DI de referência: `..\audicao\21` a `24` (só a oitava acima, em cada modo) e `25` (as três vozes, no Clássico).
- **Os modelos NAM gastam menos CPU, com o mesmo som:** cerca de 30% menos nos modelos A1 (os "standard" do treinador oficial) e 4 a 7% menos nos A2 (os do Tone3000). O motor passou a ser compilado com `/fp:fast` no Windows; a diferença para antes fica abaixo de -108 dB (inaudível).
- **Dois pedais novos: Overdrive e Tremolo.**
  - **Overdrive** (pedais em frente, entre o Fuzz e o Boost): **Drive**, **Tom** e **Nível**. Um overdrive de médios, mais leve do que o Fuzz: tira os graves antes do corte (como os overdrives clássicos), satura com uma curva suave (tanh com anti-aliasing por antiderivada, sem sobreamostragem nem latência) e tem um filtro de Tom de 1,2 a 7 kHz. Com o Nível a 5 fica perto do volume sem pedal, rode-se o Drive para onde se rodar: o Nível compensa o Drive.
  - **Tremolo** (pedais no loop, depois do Chorus): **Velocidade** (0,5 a 12 Hz) e **Profundidade**. O volume sobe e desce com uma onda suave; o estéreo do chorus treme junto. O mosaico mostra a velocidade.
  - Entram na sua zona sozinhos num Palco gravado antes deles. O × tira-os da fila e o "+ PEDAL" volta a pô-los no lugar onde soam (não no fim da fila).
  - Para ouvir com a DI de referência: `..\audicao\16` a `20` (Overdrive com o Drive a 0, 5 e 10; Tremolo a 5 Hz e 50%, e a 4 Hz e 100%).
- **As teclas de atalho seguem as zonas do Palco**, pela ordem do som (cada mosaico continua a mostrar a sua tecla no canto):

  | Tecla | Função |
  |---|---|
  | Q W E R T | Pedais em frente: Compressor, Octaver, Fuzz, Overdrive, Boost |
  | A S D F G | Pedais no loop: EQ, Chorus, Tremolo, Delay, Reverb |
  | C V B | Synth, Arpeggiator, Looper |
  | 1, 2, 3 · Z · X · Espaço | Canais · Gate · Afinador · Tap (como antes) |
  | 4, 5, 6 (a segurar) | As teclas do Octaver: oitava abaixo, corte do som direto, oitava acima (também no teclado numérico) |

  O Q, W, E e S ficam onde estavam. Mudam o Boost (R → T), o Delay (T → F), o Reverb (A → G), o Synth (D → C), o Arpeggiator (F → V) e o Looper (G → B); o EQ, o Overdrive e o Tremolo passam a ter tecla. Um pedal tirado da fila ou escondido continua a ligar-se pela sua tecla.
- **O código da janela antiga de controlos saiu** (já não se abria desde a v0.18; só as capturas dos testes, com `--controlos`, a usavam). O Palco é o único ecrã também no código; o MIDI aprendido de qualquer parâmetro leva o ponto azul no Palco (antes, só os que tinham controlo na janela antiga).
- `BactoneTeste --custo-nam` (13/12/2026): quanto CPU gasta cada tipo de modelo NAM (A2 Full/Lite, A1 Standard/Lite/Feather/Nano), com blocos de 32 a 256, a 1x e a 2x e nos dois motores; também corre no GitHub (`custo-nam.txt` nos «Artifacts» da execução Windows).
- `BactoneTeste --volume a.wav b.wav ...` diz o volume percebido de cada ficheiro, como nos testes de volume (para comparar o que o `--processa` grava).
- **Motor NAM mais rápido nos processadores com AVX2** (quase todos desde 2013-2015): o motor vem também numa DLL compilada com AVX2 (`Tonedraw-NAM-AVX2.dll`, ao lado do programa e dentro do VST3), que o Tonedraw usa sozinho quando o processador a aguenta. Neste PC: 47% menos CPU num modelo A1 e 34% menos num A2, com o mesmo som (diferença de -112 e -130 dB). Num PC sem AVX2, ou sem a DLL, usa o motor de sempre. Ver "Compilar".
- **A lista do amp para bibliotecas grandes:** no topo, os **favoritos** e os **últimos usados** (os 8 últimos modelos escolhidos pela lista, o mais recente primeiro), e **Procurar um modelo...**: escreves palavras do nome, da marca ou da pasta ("plexi", "5150 lead") e aparecem os modelos que as têm todas, sem distinguir maiúsculas nem acentos (até 60 de cada vez). "Juntar aos favoritos" / "Tirar dos favoritos" vale para o modelo do canal. Ficam nos ficheiros `.favoritos` e `.recentes` da pasta da biblioteca.
- **Trocar de canal a tocar também já não estala:** ao passar de Clean para Crunch ou Lead (no seletor do amp, com as teclas 1 a 3, por MIDI ou com a setlist), o canal que sai e o que entra cruzam-se em 40 ms, cada um com o seu modelo e a sua IR. A IR do canal que entra continua a começar limpa, sem restos de quando tocou antes.
- **Trocar de modelo NAM a tocar já não estala:** o modelo antigo e o novo cruzam-se em 40 ms (também ao escolher "Sem modelo" ou um preset com outros modelos). Antes, a troca era seca e, se calhasse a meio de um bloco de áudio, esse bloco passava com a guitarra direta, com um salto de volume.
- **Afinador sempre ligado:** o mosaico AFINADOR está sempre a ouvir e mostra a nota e a barra dos cents. Um toque (ou o X) silencia a saída, ou deixa-a soar; já não abre ecrã nenhum. O ecrã inteiro abre só pelo AJUSTAR, com ESTROBOSCÓPIO, OPÇÕES (afinação e Lá), SILENCIAR e FECHAR. O Esc fecha-o.
- **Site novo em https://tonedraw.com/**, em inglês, com a versão portuguesa em /pt/.
- **Palco a partir da maquete** (https://claude.ai/artifact/8Rbpqcab3c5WfnM6ac25k4): o amp passou a ter as cores e as linhas do resto do Palco (caixa e painel como os mosaicos; só os visores e as luzes dos canais têm cor); o loop fica por cima dos pedais em frente, mais afastado deles, com o SEND e o RETURN no topo do amp; a faixa de cima é 20% mais alta (a coluna do amp cresce, o amp não fica mais largo); cada cadeia tem 5 lugares (os livres ficam tracejados, com o "+ PEDAL" quando há algum para juntar); o Looper passou para a linha do Synth e do Arpeggiator ("SYNTH E LOOPER").
- **O Gate passou a botão do amp**, no grupo ENTRA NO MODELO, ao lado do DRIVE: é o limiar; no mínimo fica desligado ("DESL.") e, rodado, liga-se. O atalho Z continua a ligá-lo e desligá-lo.
- **Palco novo, lado a lado:** o amp (com a coluna mais alta) à esquerda e os pedais em frente e no loop à direita dele, cada zona com o seu fundo e o seu cabo (azul em frente, âmbar no loop) e um título que diz por onde passa o som. O logótipo do cabeçalho está 50% maior.
- **Novo nome: Tonedraw**, com logótipo novo (o "o" é um botão de amp) e ícone novo. A aplicação, o plugin VST3 (`Tonedraw.vst3`), o instalador, os zips e a página passam para o nome novo; a página muda-se para https://tonedraw.com/. Os códigos do plugin (`Fial`/`Bact`) não mudaram, por isso os projetos do programa de gravação continuam a encontrá-lo.
- Na primeira vez, `Documentos\Molibdenium` (presets, gravações, modelos, MIDI aprendido, disposição do Palco) é copiado para `Documentos\Tonedraw` (a pasta antiga fica), e as definições da aplicação (placa de som e último som) passam de `%APPDATA%\Molibdenium` para `%APPDATA%\Tonedraw`. O `distribuir\INSTALAR.bat` tira a versão com o nome antigo.

- **O amp desenhado.** A zona AMP E COLUNA passou a ser um só mosaico: uma cabeça de amp vermelha, com cantoneiras e pega, painel creme com parafusos e grelha de tecido.
  - **Seletor de canais rotativo:** ao lado, CLEAN, CRUNCH e LEAD uns por baixo dos outros, cada um com a sua luz (acesa na cor do canal escolhido). Clicar num canal escolhe-o; clicar no seletor passa ao seguinte. As teclas 1 a 3 continuam a funcionar.
  - **Visor do modelo,** em cima à direita: "MODELO NAM DO CLEAN", o nome a âmbar e, por baixo, o que o ficheiro diz da captura (o equipamento, o tipo de som e quem a fez). Abre a lista do amp.
  - **Botões em dois grupos,** estriados e com o valor por baixo (arrastar para cima e para baixo, roda do rato; duplo clique repõe; clique direito: MIDI learn):
    - **ENTRA NO MODELO:** o **DRIVE** (antes "Gain"), o nível que entra no modelo, como tocar mais forte ou pôr um boost à frente.
    - **DEPOIS DO MODELO: EQ E VOLUME:** o BASS, MID, TREBLE e MASTER, sobre o som que sai do modelo.
  - **Honesto sobre o que é um modelo NAM.** Um `.nam` é uma fotografia do amp com os botões numa posição: o gain, o EQ e a presença do amp captado ficaram fixos e não se mexem. Para outro ajuste do amp, usa outra captura (muitos packs trazem várias). O painel não diz nada que o programa não faça (nada de "zero latência" nem séries inventadas).
  - **Avisos só quando há um problema.** Com o modelo e a cabine bem escolhidos, não aparece aviso nenhum. Cada problema aparece num só sítio: "SOM DIRETO" e "SÓ PEDAL" no visor do modelo; "precisa de cabine: escolhe uma IR" ou "liga-a" na grelha, com uma luz. "TEM CABINE?" aparece quando o ficheiro não diz (escolhe-se na lista).
  - **Visor da IR,** na grelha: "IR DO CLEAN" e o nome da IR a âmbar. A cinzento quando não soa: sem modelo ("sem modelo: não se aplica"), um modelo que já tem cabine ("o modelo já tem cabine"), sem IR ou com a cabine desligada. Nesses casos a grelha também escurece.
  - **Fichas por baixo:** INPUT, SEND e RETURN, por esta ordem.
  - O AJUSTAR (ou um toque longo) abre o painel do canal escolhido. Largar ficheiros em cima do amp põe-nos no canal escolhido. No modo Editar, a cor do mosaico muda a cor da caixa.
  - Um Palco gravado com os antigos mosaicos CLEAN, CRUNCH, LEAD e CABINE passa a ter o amp; o resto da disposição fica.
  - Os mosaicos do sintetizador e do arpejo chamam-se agora **SYNTH** e **ARPEGGIATOR**.
- **Pedais ligados por cabos.** Da guitarra aos pedais em frente e ao INPUT do amp; do SEND aos pedais do loop e ao RETURN. Cada fila só tem os pedais escolhidos: o × tira um (e desliga-o), o "+ PEDAL" junta um dos que faltam. A zona dos pedais no loop passou para logo a seguir à dos pedais em frente (antes do SYNTH). Ver "Personalizar o Palco".
- **Só NAM: o amp interno saiu.** O amp, a coluna, a IR e os micros vêm todos de modelos NAM e de IR. Os efeitos ficam.
  - **Um canal sem modelo deixa passar a guitarra direta** (o som DI, sem Drive, equalizador nem IR) e mostra o aviso **SOM DIRETO: ESCOLHE UM MODELO**. Na lista do amp, "Amp interno" passou a "Sem modelo (som direto)".
  - **Uma IR por canal.** O mosaico e a lista da cabine são os do canal escolhido; importar ou arrastar uma IR põe-na nesse canal. As três cabines simuladas saíram. Os estados e presets antigos, que tinham uma só IR, dão-na aos três canais. O volume das IR é o mesmo de antes.
  - **Botões do amp:** ficam o Drive (antes "Gain": o nível que entra no modelo, mais a calibração; o id continua `gain`, e os presets, o MIDI e as automações não mudam) e os Graves/Médios/Agudos (um equalizador depois do modelo), por canal, e o Master. Saíram a Presença, a Profundidade e o Bright. O CC 17 (fader 4 do MiniLab), que mexia na Presença, ficou livre.
  - **Presets:** um preset sem modelos NAM nem IR guardados (como os de fábrica) fica com os modelos e as IR que estão nos canais; um preset com modelos troca-os, como antes. Os Master dos presets de fábrica tinham sido acertados com o amp interno: com modelos, o volume de cada um depende do modelo.
  - **O wah e o octaver foram reacertados à saída do pedal** (o nível que entra no modelo): o wah ficou 4 dB mais baixo e a oitava do modo Clássico 3 dB mais alta. Antes estavam acertados com o amp interno a seguir.
- **Biblioteca de modelos NAM e de IR no Palco**, com amp e cabine separados e uma etiqueta bem à vista a dizer se o modelo já tem cabine (ver "Modelos NAM", mais abaixo).
- **A biblioteca pode ter subpastas** (marca › amp › canal...): as listas do amp e da cabine mostram-nas em submenus, pela ordem natural ("Canal 2" antes de "Canal 10"). O modelo ou a IR escolhidos ficam com visto, e também as pastas por onde se chega a eles. Com 1.200 modelos, a lista abre em cerca de 0,1 s (a primeira vez, 0,2 s).
- **Atenção aos presets que tu criaste com um modelo NAM "full rig"** (um modelo que já tem a cabine gravada) e a cabine ligada: passam a soar sem a cabine do Tonedraw nesse canal, para não ficar com duas cabines (abafado). Se preferias o som antigo, escolhe na lista do canal "Este modelo tem cabine?" → "Precisa de cabine".
- **O Palco personaliza-se** no modo Editar, por zonas: posição, tamanho, mosaicos escondidos, cores e tema (ver "Personalizar o Palco").
- **Os modelos NAM soam certos a qualquer taxa de amostragem**: a 44,1 ou a 96 kHz, o modelo (treinado a 48 kHz) é reamostrado, em vez de correr à taxa errada com o som deslocado (ver "Modelos NAM").
- **Calibrar a entrada dos modelos NAM** pelo nível da placa de som: o modelo recebe o nível que o amplificador a sério recebia, e a mesma palhetada distorce o mesmo em modelos de autores diferentes (ver "Modelos NAM"). Vem desligada; liga-se na lista do amp.
- As listas (menus) seguem o tema: no tema claro ficam claras.
- Importar é mais cuidadoso: um `.wav` com mais de 2 s não entra como IR (uma demo ou uma música não é uma IR de coluna); uma pasta largada na janela importa no máximo 50 ficheiros, e as IR que vêm numa pasta não trocam a cabine; um `.nam` que o motor não consegue carregar não entra na biblioteca.

## Novidades da v0.20

- **Volumes calibrados com uma guitarra a sério.** A guitarra sintética dos testes passou a ter o espectro de uma DI gravada, e os três canais foram recalibrados com ela. Com a DI de referência, a diferença entre o Clean e o Lead desceu de 8,6 dB para 2,6 dB.
- **Ligar um pedal muda o som, não o volume.** Com os botões por omissão, o fuzz, o octaver (nos quatro modos) e o wah (em todo o curso do pedal) ficam perto do volume sem pedal. Na v0.19, o fuzz ficava uns 8 dB acima e o wah tirava até 10 dB. No octaver, os botões Direto e Oitava passam a mudar a mistura sem mudar o volume.
- **Atenção aos presets que tu criaste:** não são reacertados e podem soar a outro volume. Medido com uma guitarra a sério, em relação à v0.19: o Clean fica uns 7 dB mais baixo, o fuzz uns 11 dB e o octaver uns 8 dB (no Clean), o Crunch uns 3 dB; o Lead e o wah no Crunch ficam parecidos (-1 a +2 dB). Acerta o Master de cada um e guarda-o outra vez.
- **Os presets de fábrica atualizam-se.** Ao atualizar o programa, os presets de fábrica que não alteraste passam a ter os valores da versão nova (nesta, vários Master mudaram); os que alteraste ficam como estão, e os que apagaste não voltam.
- **Medidor de entrada** no cabeçalho do Palco: mostra a guitarra tal como chega da placa de som. Se ficar vermelho e disser "ENTRADA ALTA", baixa o ganho na placa de som (o botão Entrada não evita que a placa sature).
- **Logótipo novo** no Palco, no ícone da aplicação e na página.
- Testes novos: volume do octaver, do wah e do fuzz, volumes a 44,1, 88,2 e 96 kHz, medidor de entrada e atualização dos presets. `BactoneTeste --atualiza-presets pasta` e, no `--processa`, parâmetros que mudam ao longo da gravação (`expr=0:100:1.5` com `expr_mode=2` é o wah a ser mexido).

## Novidades da v0.19

- **Nome final: Molibdenium.** A aplicação, o plugin VST3 (`Molibdenium.vst3`), o instalador, os zips e a página (https://www.tarimbo.pt/molibdenium/) usam o nome novo. Os códigos do plugin (`Fial`/`Bact`) não mudaram, por isso os projetos do programa de gravação continuam a encontrá-lo.
- Na primeira vez, `Documentos\Guitar for Idiots` (presets, gravações, MIDI aprendido) é copiado para `Documentos\Molibdenium` (a pasta antiga fica), e as definições da aplicação (placa de som e último som) passam de `%APPDATA%\Guitar for Idiots` para `%APPDATA%\Molibdenium`.
- O `distribuir\INSTALAR.bat` tira a versão com o nome antigo: os atalhos, o programa e, no passo do VST3, o `Guitar for Idiots.vst3` (os dois juntos apareciam repetidos no programa de gravação).
- O endereço antigo (`/guitar-for-idiots/`) reencaminha para a página nova.

## Novidades da v0.18

- **Só o Palco**: a janela antiga de controlos desapareceu (o botão "Controlos" e o "CONTROLOS ›" do canto). O que só lá havia passou para os painéis do Palco:
  - no painel de um canal (AJUSTAR em CLEAN, CRUNCH ou LEAD): "Botões por canal", "Cabine ligada" e quatro botões em baixo: carregar um modelo NAM para esse canal, voltar ao amp interno, carregar uma IR de cabine e voltar à cabine simulada. O botão mostra o nome do ficheiro carregado;
  - no painel do LOOPER: GRAVAR / TOCAR, PARAR, DESFAZER CAMADA e APAGAR LOOP.
  - Ctrl+Z desfaz e Ctrl+Y refaz, como antes. O código da janela antiga ainda existe (só as capturas dos testes, `--controlos`, a usam).
- **Para instalar noutro PC**: `distribuir\montar-zip.ps1` (depois de compilar) faz em `distribuir\saida\` o `Guitar-for-Idiots-Windows.zip` (programa, plugin VST3, `INSTALAR.bat`, `DESINSTALAR.bat`, LEIA-ME e licenças) e o zip do código-fonte. O instalador do zip não precisa de compilar nem de administrador: copia o programa para `%LOCALAPPDATA%\Programs\Guitar for Idiots` e cria atalhos no ambiente de trabalho e no menu Iniciar; o plugin VST3 é opcional (esse pede administrador).
- **Runtime do Visual C++ dentro do programa** (`/MT`): corre num Windows sem o "Visual C++ Redistributable". O `montar-zip.ps1` recusa-se a montar o zip se o programa ainda precisar dele.
- **Licença**: o Guitar for Idiots é software livre, sob a GNU AGPLv3 (ficheiro `LICENSE`). É o que deixa publicá-lo com o JUCE (AGPLv3) e com o ASIO SDK e o VST3 SDK da Steinberg (GPLv3) sem acordos à parte. Quem o distribuir tem de distribuir também o código-fonte.
- **Página pública**: `distribuir\site\` (a página, o ícone e a imagem), publicada em https://www.tarimbo.pt/guitar-for-idiots/ (repositório do site, pasta `guitar-for-idiots/`). Usa o estilo e as letras da página do RigPilot, no mesmo site.
- Versão 0.18.0 no CMake (era 0.1.0).

## Novidades da v0.17

- **Medidor de saída** no mosaico OUTPUT do Palco: uma barra com o nível que sai (de -60 a 0 dBFS; verde, amarela a partir de -12, vermelha a partir de -3), que sobe logo e desce devagar. Quando o limitador de proteção tem de cortar picos, o LED do mosaico e o contorno acendem a vermelho durante cerca de 1 s: sinal para baixar o Master ou o Drive.
- **Modo concerto** (botão Concerto na barra de baixo do Palco):
  - **O que continua a funcionar:** os canais, os pedais, o Tap, o afinador e os atalhos de teclado.
  - **O que fica bloqueado:** o AJUSTAR, o toque longo, o clique direito (MIDI learn), arrastar o Output e o EQ, e os outros botões da barra.
  - **Na aplicação:** ocupa o ecrã inteiro.
  - **Para sair:** duplo clique em "Sair: duplo clique".
- **MIDI para fora** (menu Presets do Palco → "MIDI para fora…"):
  - **Relógio MIDI:** 24 mensagens por tempo, com Start e Stop, para delays, loopers ou caixas de ritmos externos seguirem o mesmo andamento (do Tap, do arpejador, da DAW ou do metrónomo).
  - **Program Change deste preset:** cada preset pode guardar um número (1 a 128; 0 = nenhum) e um canal. Ao carregar o preset (à mão, pela setlist ou por MIDI), esse Program Change sai para fora. Serve, por exemplo, para o Rabea mudar de preset ao mesmo tempo.
  - **Configuração:** na aplicação, o aparelho de saída escolhe-se em Options → Audio/MIDI Settings → MIDI Output.
  - **Cuidado:** se a saída MIDI voltar a entrar no programa, um Program Change pode fazer andar os presets em cadeia.

## Novidades da v0.16

- **Atalhos de teclado no Palco** (cada mosaico mostra a sua tecla no canto de baixo):

  | Tecla | Função |
  |---|---|
  | 1, 2, 3 | Clean, Crunch, Lead |
  | Q W E R T | Compressor, Octaver, Fuzz, Boost, Delay |
  | A S D F G | Reverb, Chorus, Sintetizador, Arpejo, Looper |
  | Z | Gate |
  | X | Afinador |
  | Espaço | Tap |
  | ← → | Setlist: anterior e seguinte |
  | Esc | Fecha o painel aberto ou o afinador |
  | Ctrl+Z / Ctrl+Y | Desfazer / Refazer |

  Com um painel aberto, as letras não mexem nos pedais por baixo dele.
- **Pedal de expressão para qualquer parâmetro**: na função do pedal há agora "Parâmetro". O pedal move o **Destino** (mistura ou filtro do sintetizador, mistura do reverb ou do delay, repetições do delay, Gain, drive do fuzz, oitava do octaver, nível do arpejo, velocidade do chorus) entre o **Mínimo** e o **Máximo**. O parâmetro só muda quando o pedal mexe; de resto, continua a poder ser mexido à mão. As opções estão no painel do AFINADOR, no Palco.
- **Guardar no Palco**: o menu Presets tem "Guardar «nome»" e "Guardar como…". Quando mexes no som depois de carregar ou guardar um preset, a barra mostra **\*MODIFICADO\***. O afinador e o pedal de expressão não contam.
- Janela Controlos: os interruptores ficaram mais largos (os nomes já não aparecem cortados) e a sincronia do delay "Livre (ms)" passou a "Livre".

## Novidades da v0.15

- **Afinador de palco**: no Palco, ligar o afinador (o mosaico AFINADOR, um pedal com MIDI learn, ou o botão da janela) abre um ecrã inteiro.
  - **O que mostra:** a nota enorme (verde quando está afinada, amarela perto, vermelha longe), a corda, os cents, os Hz e uma agulha larga.
  - **ESTROBOSCÓPIO:** riscas que andam para a esquerda com a corda baixa, para a direita com a corda alta, e param quando está afinada. É mais preciso para os últimos cents. O programa lembra-se da escolha.
  - **DESLIGAR** fecha-o e volta o som.
- **Delay a tempo** (lista Sincronia: Livre, 1/4, 1/8 pontuada, 1/8, 1/8 tercina, 1/16).
  - **De onde vem o andamento:** do Tap ou do arpejador; se não houver, da DAW; senão, do BPM do metrónomo.
  - **Livre:** o botão Tempo, em ms, como antes.
  - O mosaico DELAY mostra a figura e os ms.
- **Setlist** (botão Setlist na barra de baixo do Palco):
  - **Montar a lista:** à esquerda os presets (um clique junta-o ao fim), à direita a lista, com SUBIR, DESCER, TIRAR e TOCAR ESTE (ou duplo clique).
  - **Mudar de música:** **‹** e **›** na barra, ou dois "pedais": os parâmetros "Setlist Seguinte" e "Setlist Anterior", que se ligam a botões da pedaleira pelo MIDI learn (na janela Controlos não aparecem; no plugin, a DAW mostra-os).
  - **Na barra:** "SETLIST 2/8", o preset atual e o seguinte.
  - Fica em `Documentos\Guitar for Idiots\Setlist.txt`.
- **Amp**:
  - **Resposta à palheta:** ao tocar forte, a grelha da válvula conduz, carrega o condensador de acoplamento e o ponto de funcionamento desloca-se (o efeito conhecido como "blocking distortion"). O som comprime e muda de cor com a força da palheta e recupera em ~150 ms. É mais forte no Lead do que no Clean. Os volumes foram calibrados outra vez.
  - **Bright** (por canal): realça os agudos acima de ~1,5 kHz, até +9 dB com o Gain a 0 e cada vez menos à medida que o Gain sobe, como o condensador "bright" dos amplificadores clássicos. Está no painel de cada canal e na fila AMP.
- **Arpejador**:
  - **Divisão:** passa a ter também Tercinas e Semínimas.
  - **Swing** (0 a 100%): atrasa a 2.ª nota de cada par; a 100% é o shuffle de tercina.
  - **Duração** (10 a 100%): staccato a legato, no som e nas notas MIDI.
  - **Som:** Pluck (o de antes), Quadrada, Dente de serra e Sino (síntese FM; a patente da FM de John Chowning expirou nos anos 90).
  - **Tom:** o brilho do som.
  - Swing, Duração e Tom estão no painel ARPEJO do Palco; o Som também na janela Controlos.

## Novidades da v0.14

- **Painel de cada efeito no Palco**: mantém um mosaico pressionado (meio segundo) ou carrega no **AJUSTAR ›** do canto e abre um painel com os parâmetros desse efeito, em tamanho de palco. **VOLTAR** fecha-o.
  - **Números:** um fader grande. Arrasta para cima e para baixo; duplo clique repõe o valor por omissão. Nos que têm negativos e positivos (dB), o fader parte do zero.
  - **Listas:** um botão por opção (modo do delay, onda do sintetizador, tipo de reverb...).
  - **Interruptores:** um botão grande LIGADO / DESLIGADO. Em cima, à direita, o de ligar e desligar o próprio efeito.
  - **Canais:** CLEAN, CRUNCH e LEAD abrem os botões do amp desse canal (Gain, Graves, Médios, Agudos, Presença, Profundidade, Master, Entrada e Cabine) e escolhem esse canal.
  - **TAP:** o metrónomo e o tempo da DAW. **AFINADOR:** a afinação, o Lá e o pedal de expressão. **LOOPER:** o nível do loop, a meia velocidade e o metrónomo.
  - Clique direito num parâmetro do painel: o MIDI learn.
- **EQ gráfico de 5 bandas** (80 Hz, 240 Hz, 750 Hz, 2,2 kHz e 6,6 kHz, ±12 dB cada), entre o amp e a cabine.
  - **As frequências:** são as dos EQ gráficos clássicos para guitarra: graves, corpo, médios, ataque e brilho.
  - **O resto é feito aqui:** cada banda é um filtro de pico com as fórmulas públicas do "Audio EQ Cookbook" de Robert Bristow-Johnson, sem circuito, nome nem aspeto de nenhum produto.
  - Com tudo a 0 dB não mexe no som; cada banda dá +12 dB no centro e cerca de +2 dB na vizinha.
  - **No Palco:** o mosaico **EQ** passa a ter os 5 faders e o LED de ligado, e o AJUSTAR abre o painel. Os botões de tom do amp (Graves, Médios, Agudos, Presença) estão no painel de cada canal.
  - **Na janela Controlos:** está na fila "Sintetizador e EQ gráfico".

## Novidades da v0.13

- **Modo Palco**, com o aspeto do painel do RigPilot (as mesmas cores e a mesma grelha). É o ecrã inicial.
  - **Canais:** três mosaicos grandes, CLEAN, CRUNCH e LEAD. O ativo fica com a cor cheia e o contorno a brilhar; clicar num muda de canal.
  - **Pedais e efeitos:** Compressor, Octaver, Fuzz, Boost, Delay, Reverb, Chorus, Sintetizador, Arpejo e Gate. Um clique liga e desliga; ligados ficam verdes, com o LED vermelho aceso. Em letra pequena aparece o que importa: o modo do octaver, o tempo do delay, o tipo de reverb, a onda do sintetizador, o acorde e o andamento do arpejo.
  - **Looper:** um clique faz o mesmo que o botão do looper (gravar → tocar → sobrepor), com o estado e a duração.
  - **Tap:** bate o tempo; mostra o BPM e o LED pisca a tempo.
  - **Afinador:** um clique liga-o; mostra a nota (e a corda) e a agulha.
  - **Output:** arrasta para os lados para mudar o Master; duplo clique volta a 0 dB.
  - **EQ:** quatro faders (Graves, Médios, Agudos, Presença); arrasta para cima e para baixo, duplo clique volta ao meio.
  - **Barra de baixo:** o preset atual e os botões Presets (lista numerada, com os números do Program Change), Som A/B, Desfazer, Gravar DI e Controlos.
  - **Clique direito** em qualquer mosaico: o MIDI learn, como nos botões da janela completa.
- **CONTROLOS ›** (canto de cima) ou o botão Controlos abre a janela completa de antes; nela, o botão **Palco** volta. O programa lembra-se da vista em que ficou.
- Os títulos usam a letra Impact (vem com o Windows e o Mac). O RigPilot usa a Big Shoulders Display (licença livre OFL); para ficar igual, seria preciso juntá-la ao programa.

## Novidades da v0.12

- **Mudar de preset por MIDI (Program Change)**: uma pedaleira ou teclado que mande Program Change n carrega o preset n+1 da lista, pela ordem em que aparece na janela (alfabética): Program Change 0 = o 1.º, 1 = o 2.º, etc. Funciona na aplicação e no plugin.
- **Presets de fábrica novos**: "Sintetizador Quadrada", "Pad Ambiente", "Oitava em Acordes", "Fuzz com Oitava" e "Arpejo Sobe e Desce", além dos três de antes. Todos ao mesmo volume (±1 dB). Aparecem sozinhos na pasta dos presets, sem tocar nos teus: um preset de fábrica que tenhas mudado fica como o deixaste, e um que tenhas apagado não volta (a lista dos já criados fica no ficheiro `.fabrica` dessa pasta).
- **Estéreo**:
  - **Chorus estéreo:** duas vozes com velocidades um pouco diferentes, uma mais para cada lado.
  - **Delay ping-pong** (lista Mono / Ping-pong ao lado do Delay): as repetições alternam entre a esquerda e a direita.
  - **Tipos de reverb** (lista ao lado do Reverb):
    - **Sala:** o de antes.
    - **Plate:** brilhante e denso.
    - **Hall:** grande, com 35 ms de pré-atraso: o som direto chega antes das reflexões.
  - O botão "Sala" do reverb passou a chamar-se "Tamanho".
- **Octaver "Acordes rápido"**: o mesmo phase vocoder com uma janela de 30 ms em vez de 43.
  - A oitava chega aos ~27 ms em vez de ~39.
  - Os acordes no meio do braço continuam limpos; os graves embrulham-se mais.
- **Cabines simuladas**, para quando não há IR: **4x12 fechada** (a de antes), **2x12 aberta** e **1x12 aberta**. As abertas têm menos graves e mais presença. As três soam ao mesmo volume.
- **Menos processamento no Octaver Acordes**: a fase de cada frequência só se calcula onde há som. Ficou em cerca de 6 % de um bloco (o rápido, ~5 %).
- **Robustez**:
  - Se um anfitrião mandar áudio sem preparar o plugin primeiro, sai silêncio (antes podia rebentar).
  - Os testes passaram a mostrar até onde chegaram se algum rebentar.
  - Correram também em modo Debug, que verifica a memória.
- **Mais exemplos** em `Desktop\bactone\exemplos`: Acordes rápido, delay ping-pong, chorus estéreo, reverb Plate e Hall, e as três cabines.

## Novidades da v0.11

- **Octaver com três modos** (lista ao lado do interruptor Octaver):
  - **Clássico:** o de antes, o divisor dos octavers analógicos. Sem atraso, mas soa sintético e engasga no fim das notas e nas notas agudas.
  - **Natural:** para notas soltas. Soa a guitarra uma oitava abaixo, mais perto de um baixo, porque a guitarra é lida a meia velocidade, como uma fita. Para não ficar para trás, de vez em quando salta um período exato da nota para a frente, com uma transição suave (método de Keith Lent, 1989). A oitava chega com cerca de 11 ms de atraso.
  - **Acordes:** polifónico, com phase vocoder (Flanagan e Golden, 1966; deslocamento por regiões e continuidade de fase de Laroche e Dolson, 1999). Cada harmónico de cada nota desce para metade da frequência.
    - A oitava chega com cerca de 40 ms de atraso; o som direto não atrasa.
    - Com acordes no registo médio a separação é limpa. Nos acordes muito graves as notas da oitava ficam demasiado juntas e embrulham-se: é um limite deste método com este atraso.
    - Gasta cerca de 6 % do processador; os outros modos quase nada.
  - Os três dão a oitava ao mesmo volume.
  - Ficou de fora o método com menos atraso para acordes (banco de filtros, da tese de E. Thuillier na Aalto): está perto de uma patente da Eventide de 2023.
- **Arpejador: número de ataques** (lista "N ataques", de 2 a 8). É quantos ataques a tempo ele ouve antes de começar; com mais ataques, o andamento fica mais certo. Também deixou de contar como ataque o volume de um acorde a oscilar (dois "ataques" a menos de 0,25 s).
- **Exemplos para ouvir sem guitarra**: `Desktop\bactone\exemplos` tem a guitarra sintética (`guitarra.wav`) e o mesmo com o octaver em cada modo. Não vão para o git. Para os refazer:
  ```
  build\Release\BactoneTeste.exe --processa exemplos\guitarra.wav "exemplos\octaver Acordes.wav" oct_on=1 oct_mode=2 oct_level=70 oct_dry=60
  ```
- Nas filas de botões rotativos, os interruptores e as listas ficaram um pouco mais largos (o texto já não aparece cortado).

## Novidades da v0.10

- **Sintetizador** (fila SINTETIZADOR), para misturar com a guitarra. Escrito de raiz, com técnicas clássicas e publicadas (nada copiado de nenhum produto):
  - **Ondas:**
    - **Quadrada:** a guitarra transformada em onda quadrada. Responde logo e funciona com acordes, mas aí soa mais caótica.
    - **Oitava abaixo:** a quadrada dividida por dois.
    - **Dente de serra** e **Pad** (dois dentes de serra desafinados mais uma sub-oitava): osciladores que seguem a nota. Só para notas soltas; demoram cerca de 30 ms a apanhar cada nota e calam-se nos acordes.
  - **Posição:**
    - **Ao lado do amp:** o sintetizador limpo, junto ao som do amp, depois da cabine.
    - **Antes do amp:** passa pelos pedais e pelo amp, como um pedal.
  - **Mistura:** 0 % = só guitarra, 100 % = só sintetizador, 50 % = os dois, sem o volume subir. **Filtro** (corte de 80 Hz a 8 kHz), **Ressonância**, **Envelope** (quanto a palheta abre o filtro) e **Ataque** (de imediato até cerca de 1 s, para o som entrar devagar).
  - O volume segue a palheta. Com Mistura a 100 %, soa ao volume do Clean.
  - Sem pad fixo: usa o MIDI learn (clique direito no interruptor Sintetizador).
- **Menos aliasing** no amp interno e no fuzz: as curvas de saturação usam anti-aliasing por antiderivada (Parker, Zavalishin e Le Bivic, DAFx 2016). Com um seno de 4,5 kHz, o aliasing do fuzz desceu de -26 para -56 dB e o do Lead com boost de -37 para -58 dB. O som é o mesmo; só tem menos "areia" digital nos agudos. Para medir: `BactoneTeste.exe --aliasing`.
- **Afinador**: escolha do **Lá de referência** (430 a 450 Hz) e da **afinação**: Cromático, Standard, Drop D, Meio tom abaixo, Ré standard ou Drop C. Com uma afinação escolhida, mostra a corda mais próxima (por exemplo "6.ª corda") e quantos cents falta, mesmo que esteja muito longe.
- **Looper**:
  - **Desfazer camada** tira a última sobreposição.
  - **Meia velocidade** toca o loop uma oitava abaixo e com o dobro da duração. O que gravares por cima a meia velocidade fica uma oitava acima quando voltares à normal, como nos pedais de loop.
- **Som A / Som B** (cabeçalho): compara dois sons. Na primeira vez, o B começa igual ao A; depois cada um guarda o seu. Carregar um preset esquece o outro som.
- **Desfazer / Refazer** (cabeçalho, ou Ctrl+Z e Ctrl+Y): volta atrás mexida a mexida nos controlos. Carregar um preset ou trocar A/B começa um histórico novo.

## Novidades da v0.9

- **MIDI learn**: clique direito em qualquer botão rotativo, interruptor ou lista → "MIDI learn" → mexe no controlador. O primeiro CC (ou nota de pad) que chega fica ligado a esse controlo e sobrepõe-se ao mapa fixo da tabela MIDI. O controlo à espera pisca a âmbar; os que têm MIDI aprendido levam um ponto azul (e o número aparece ao parar o rato por cima).
  - CC num botão rotativo ou fader: varre o controlo todo. CC num interruptor: cada carregadela alterna (serve para botões momentâneos e para os que mandam sempre o mesmo valor). Nota de pad: alterna um interruptor ou passa à opção seguinte de uma lista (por exemplo, o Canal). Uma nota não liga a um botão rotativo.
  - Cada controlo fica com um só CC ou nota; reaprender um CC tira-o do controlo antigo. "Esquecer o MIDI deste controlo" e "Esquecer todo o MIDI aprendido" no mesmo menu.
  - Fica gravado em `Documentos\Guitar for Idiots\MIDI aprendido.xml` e vale para todos os presets.
- **Volumes iguais**: os três canais do amp interno, em qualquer posição do Gain, soam ao mesmo volume (o som distorcido é mais denso e soava até 10 dB mais alto). Medido com uma guitarra sintética e a ponderação K da norma BS.1770 (a dos LUFS). Os presets de fábrica ficam a menos de 1,5 dB uns dos outros. Com um modelo NAM o volume é o do modelo. Para recalibrar depois de mexer no amp: `BactoneTeste.exe --calibra` (escreve a tabela de `amp::levelTrimDb`).
- **Robustez**: blocos maiores do que o anfitrião anunciou são partidos em pedaços (antes, a sobreamostragem e o NAM podiam rebentar); NaN ou infinitos à entrada são apagados; presets e estados com valores absurdos (NaN, fora da gama) são corrigidos ao abrir; o metrónomo já não consegue passar o limitador de saída.
- **Guitarra sintética**: `BactoneTeste.exe --sintetica di.wav` grava a "guitarra" dos testes (cordas dedilhadas pelo algoritmo de Karplus-Strong, de uso livre), para experimentar o `--processa` sem gravar uma DI.
- **Testes novos**: MIDI learn, volumes, estados estragados, blocos de 1 a 4096 amostras, 44,1 a 192 kHz, automação ao acaso de todos os parâmetros, NaN à entrada, CPU por parte e números desnormalizados. Neste PC, tudo ligado gasta cerca de 5 % do tempo de um bloco.

## Novidades da v0.8

- **Gravar DI** (fila LOOPER, METRÓNOMO E GRAVAÇÃO): grava ao mesmo tempo a guitarra crua (`... DI.wav`, mono) e o som que sai (`... Som.wav`, estéreo, sem o metrónomo), em `Documentos\Guitar for Idiots\Gravacoes`. Carregar outra vez para parar.
- **Voltar a passar uma gravação pela cadeia**, sem tocar outra vez:
  ```
  build\Release\BactoneTeste.exe --processa "DI.wav" "resultado.wav" [preset.bactone] [id=valor ...]
  ```
  Por exemplo `amp=2 gain=7 fuzz_on=1`. Os nomes (`id`) são os dos parâmetros em [Source/PluginProcessor.cpp](Source/PluginProcessor.cpp). Junta 2 s no fim para as caudas do delay e do reverb.
- **Looper** (até 60 s): o botão faz Gravar loop → Fechar loop (começa a tocar) → Sobrepor → Acabar → ... **Parar** guarda o loop em silêncio e o botão volta a tocá-lo do início; **Apagar loop** esvazia-o. Grava o som do amp e do arpejo; o delay e o reverb ficam por cima. Nível no botão **Loop** (EFEITOS). Pad 8 do MiniLab (nota 43) = o botão do looper.
- **Metrónomo**: um clique por tempo, mais agudo no primeiro de quatro. Segue o andamento do arpejador quando é conhecido (três ataques, Tap ou DAW); senão, o botão **BPM**. Nível em **Metrón.** Não vai para a gravação.
- **Compressor** (fila PEDAIS, "Comp."): **Sustain** (quanto comprime: limiar de -10 a -45 dB, rácio de 2:1 a 10:1) e **Nível**. Fica logo depois do Gate. Pad 6 (nota 41), como no Rabea.
- **Instalador**: `instalar.bat`, depois de compilar. Cria um atalho "Guitar for Idiots" no ambiente de trabalho e, se quiseres, copia o plugin VST3 para `C:\Program Files\Common Files\VST3` (pede permissão de administrador).

## Novidades da v0.7

- **Afinador** (fila AFINADOR): mostra a nota, a frequência e uma agulha de -50 a +50 cents (verde quando está afinado, até ±3 cents). Enquanto está ligado, a saída fica em silêncio, como num pedal afinador. Usa o algoritmo YIN (de Cheveigné e Kawahara, 2002), publicado e livre. Lá = 440 Hz.
- **Octaver** (fila PEDAIS): uma oitava abaixo, com **Oitava** (nível da oitava) e **Direto** (nível do som original). É um divisor por flip-flop, o método dos octavers analógicos: funciona com notas soltas, não com acordes.
- **Fuzz** (fila PEDAIS): **Drive**, **Tom** e **Nível**. Corte assimétrico com muito ganho, sobreamostrado 4x. Fica antes do Boost e do amp.
- **Chorus** (fila EFEITOS): **Velocidade**, **Profundidade** e **Mistura**. Fica depois da cabine, antes do delay.
- **Pedal de expressão** (CC 11): escolhe-se **Volume** (no fim da cadeia, antes do delay, por isso as repetições continuam), **Wah** (antes dos pedais, de 350 Hz a 2,2 kHz) ou **Desligado**. **Inverter** troca o sentido, se o pedal estiver ao contrário. A barra da fila mexe-se com o pedal e também se pode arrastar com o rato.
- **Botões por canal** (interruptor "Por canal", ligado por omissão): cada canal guarda o seu Gain, Graves, Médios, Agudos, Presença, Profundidade e Master. Trocar de canal (no ecrã, por MIDI ou com o Chocolate) repõe os botões desse canal. Ficam guardados nos presets. Desligado, os botões são partilhados, como antes. Os presets antigos dão aos três canais os mesmos botões.
- **Arpejador:**
  - **Tap:** bate o botão Tap (ou o pad 7 do MiniLab) duas ou mais vezes a tempo; depois basta tocar o acorde **uma vez** e o arpejo começa no tempo seguinte. Com o arpejo a tocar, cada batida acerta o tempo. Desligar o arpejador esquece o andamento do Tap.
  - **Tempo da DAW:** no plugin, segue o andamento do anfitrião (por exemplo o Studio One). Basta tocar o acorde uma vez. Na aplicação autónoma não tem efeito.
  - **Padrões novos:** Aleatório (notas do acorde ao acaso, sem repetir a anterior) e Duas oitavas (o acorde e depois o mesmo uma oitava acima).
- **Pads e rotativos do MiniLab** com efeito (ver a tabela MIDI).
- **Aspeto novo:** botões rotativos de amplificador, interruptores com LED, os botões do AMP na cor do canal. A janela ajusta-se à altura do ecrã e pode ser redimensionada.

## Arpejador (v0.6)

1. Liga **Arpejador** (fila ARPEJADOR). O texto ao lado diz "À escuta".
2. Toca o acorde **três vezes, a tempo**. A média dos dois intervalos dá o andamento (40 a 240 BPM).
3. O acorde é identificado no 1.º ataque: espera 100 ms (para fugir ao ruído da palheta) e analisa 150 ms.
4. O arpejo começa no tempo a seguir ao 3.º ataque e repete em ciclo.
5. Para mudar de acorde, toca o novo acorde uma vez: as notas trocam e o andamento mantém-se.
6. Desligar o Arpejador para as notas. Voltar a ligar mede o andamento de novo.

- **Padrão:** Sobe, Desce, ou Sobe e desce. **Divisão:** colcheias ou semicolcheias.
- **Som:** um sintetizador interno (botão **Arpejo** na fila Efeitos, que também passa pelo delay e pelo reverb) e notas MIDI no canal 1. Na aplicação autónoma, a saída MIDI escolhe-se em Options → Audio/MIDI Settings (por exemplo a loopMIDI Port, para outro programa).
- O arpejador ouve a guitarra tal como entra, antes dos efeitos, por isso o canal e a distorção não o confundem.

**Como funciona (algoritmos clássicos, escritos de raiz, sem bibliotecas nem tecnologia de terceiros):**
- **Ataques:** dois envelopes do volume, um rápido e um lento. Há um ataque quando o rápido sobe de repente acima do lento e acima de -40 dBFS.
- **Acorde:** janela de Hann e FFT de 16384 pontos (a do JUCE). Para cada nota da guitarra soma-se a energia da fundamental e dos harmónicos. Escolhe-se a nota mais forte, retiram-se do espetro os harmónicos dela e repete-se. Assim um harmónico não passa por uma nota que não foi tocada. As notas encontradas dão um chromagram (12 valores), comparado com modelos de acordes: maior, menor, 7, maj7, m7, sus2, sus4, dim e power chord (5). Ganha o que encaixa melhor, e o arpejo usa as notas do acorde da mais grave para a mais aguda, começando no baixo.

**Limitações:** acordes com notas soltas a mais, ou muito distorcidos, podem ser mal identificados. Se o arpejo sair com o acorde errado, toca-o outra vez de forma mais limpa.

## Personalizar o Palco (modo Editar)

O Palco está dividido em **zonas**, de cima para baixo, cada uma com o seu título:

- **AMP E COLUNA:** o amp desenhado, com o seletor dos três canais, o modelo NAM e os botões do canal escolhido, e a IR desse canal na grelha.
- **PEDAIS EM FRENTE** (antes do amp): Compressor, Octaver, Fuzz, Overdrive e Boost.
- **PEDAIS NO LOOP** (depois do amp): EQ, Chorus, Tremolo, Delay e Reverb.
- **SYNTH E LOOPER:** Synth, Arpeggiator e Looper.
- **TOOLS:** Tap, Afinador e Output. (O Gate é um botão do amp.)

**Num ecrã largo (a partir de 900 píxeis de largura), o amp fica à esquerda e as duas zonas de pedais à direita dele**, uma por cima da outra; os cabos passam numa faixa por baixo, e o SYNTH e as TOOLS ficam por baixo, a toda a largura. Os pedais em frente têm um fundo e um cabo azuis; os do loop, âmbar. O amp não passa de 47% da largura e tem a grelha da coluna mais alta. No modo Editar (e numa janela estreita) fica tudo empilhado, de cima para baixo: é assim que se mudam as alturas das filas.

**Os pedais estão ligados por cabos, como numa pedaleira:** da GUITARRA, pelos pedais em frente, até ao INPUT do amp; e do SEND do amp, pelos pedais do loop, até ao RETURN. Cada fila só tem os pedais que escolheste: o **×** no canto de um pedal tira-o da fila (e desliga-o) e o **+ PEDAL**, no fim da fila, junta um dos que faltam no seu lugar. Uma fila sem pedais fica com o aviso e o "+ PEDAL". No modo concerto não há × nem "+ PEDAL". (Um pedal tirado da fila é o mesmo que um mosaico escondido no modo Editar: os atalhos de teclado e o MIDI continuam a ligá-lo.)

O botão **Editar**, no canto de cima à direita, põe o Palco em modo de edição. Os mosaicos deixam de tocar (nem os atalhos de teclado mexem nos pedais) e passam a mudar-se, cada um dentro da sua zona:

- **Mover:** arrasta um mosaico para outro sítio da zona dele; uma barra amarela mostra onde fica, e as outras zonas escurecem (não pode ir para lá). Largado na faixa de baixo ("Larga aqui para uma fila nova..."), começa uma fila nova na zona dele.
- **Tamanho:** arrasta o puxador amarelo da borda direita de um mosaico (largura) ou o da borda de baixo de uma fila (altura).
- **Esconder:** o × de cada mosaico. O botão **Escondidos** da barra de baixo volta a pô-los (no fim da zona deles). Os atalhos de teclado de um mosaico escondido continuam a funcionar.
- **Cor:** o ● de cada mosaico abre a paleta (ou "A de sempre").
- **Tema:** Escuro, Claro ou Alto contraste, no botão **Tema**.
- **Repor:** volta à disposição, às cores e ao tema de origem.
- **Concluído** (ou Esc) sai do modo Editar. No modo concerto não se entra no modo Editar.

Tudo fica gravado logo, numa só disposição para o programa e para o plugin, em `Documentos\Tonedraw\Palco.json`.

## Modelos NAM (v0.4)

Cada canal (Clean, Crunch, Lead) pode ter o seu modelo **NAM** (Neural Amp Modeler): uma captura por rede neural de um amplificador ou pedal real. Há milhares de modelos gratuitos em https://www.tone3000.com (antes ToneHunt).

- **No Palco, cada canal tem a sua lista do amp** (por baixo do nome): um dos modelos NAM importados, ou "Sem modelo (som direto)". Trocar de canal (no ecrã ou com CC 20/21) troca de modelo e de IR.
- **Importar:** "Importar modelos NAM..." na lista (podes escolher vários), ou arrastar ficheiros `.nam` (ou uma pasta) para a janela; largados em cima de um canal, o primeiro fica nesse canal. Os modelos são copiados para `Documentos\Tonedraw\NAM`; "Abrir a pasta dos modelos" mostra-a. Lá dentro podes arrumá-los em pastas (por marca, amp, canal...): a lista mostra-as em submenus. O mesmo para as IR, em `Documentos\Tonedraw\IR`.
- **Amp e cabine estão separados, e cada canal tem a sua IR.** A cabine tem o seu mosaico, ao lado dos canais, e mostra a IR do canal escolhido: uma IR importada (`.wav`, `.aif` ou `.flac`, copiadas para `Documentos\Tonedraw\IR`; também se podem arrastar para a janela), sem IR, ou desligada (nos três canais). O volume de cada IR é ajustado a uma energia fixa, por isso trocar de IR não dá saltos de volume.
- **Cada modelo diz se já tem cabine.** Na lista e no canal aparece uma etiqueta: **JÁ TEM CABINE** (verde: um "full rig", gravado com a coluna), **PRECISA DE CABINE** (amarela; vermelha se a cabine estiver desligada) ou **TEM CABINE? DIZ NA LISTA**, quando o ficheiro não diz (vem nos metadados dos modelos feitos com o treinador oficial). Para esses, "Este modelo tem cabine?" na lista guarda a tua escolha na biblioteca (um modelo de outra pasta, de um preset antigo por exemplo, é primeiro copiado para a biblioteca). Um modelo só de um pedal diz **SÓ PEDAL: PRECISA DE AMP E CABINE**.
- **Sem cabine dupla:** num canal cujo modelo já tem cabine, a IR do canal não se aplica, e o mosaico da cabine diz isso.
- O botão **Drive** é o nível que entra no modelo (5 = 0 dB, de -12 a +12 dB), e os **Graves/Médios/Agudos** são um equalizador depois dele. O som de saída é normalizado pela loudness do modelo, como no plugin oficial.
- **Calibrar a entrada** (na lista do amp de qualquer canal; vale para todos): escolhe o nível da tua placa de som a 0 dBFS, em dBu (vem na ficha técnica da placa, na entrada de instrumento ou "Hi-Z"). Os modelos feitos com o treinador oficial dizem com que nível foram captados; com os dois números, o modelo recebe da guitarra o mesmo nível que o amplificador a sério recebia, e o Drive fica como ajuste por cima (5 = tal e qual o amp). Assim, a mesma palhetada distorce o mesmo em modelos de autores diferentes, que foram captados com placas até 10 dB diferentes. A lista mostra o nível de cada modelo e quanto a entrada muda; um modelo que não diz o nível fica como sem calibração. Para ser fiel, deixa a Entrada a 0 dB. A calibração é da placa, não do som: não vai nos presets e fica em `Documentos\Tonedraw\Calibração da entrada.xml`. Desde a v0.65 pergunta-se uma vez, ao carregar o primeiro modelo que diz o nível (com +12 dBu já escolhido), e com ela ligada o visor do modelo diz quanto muda a entrada.
- Um canal sem modelo deixa passar a guitarra direta (sem Drive, equalizador nem IR) e diz **SOM DIRETO: ESCOLHE UM MODELO**. (Até à v0.20 usava o amp interno, que saiu.)
- Os modelos são treinados a uma taxa de amostragem (quase sempre 48 kHz) e só soam certos a essa taxa. Se a placa de som ou o DAW trabalham a outra (44,1, 88,2, 96 kHz...), o Tonedraw reamostra o som para a taxa do modelo e de volta, como o plugin oficial, e o canal diz "o modelo corre a 48 kHz, reamostrado". Custa pouco mais de 1 ms de latência (67 amostras a 44,1 kHz, 80 a 96 kHz; até à v0.63, 33 e 64), que é anunciada ao DAW; os outros canais esperam o mesmo, para o som não mudar de sítio ao trocar de canal. A 48 kHz não há reamostragem nem latência extra.
- **Qualidade dos modelos** (v0.64; na lista do amp, vale para todos os canais): Normal (1×), Alta (2×, a de origem) ou Máxima (4×). Com 2× e 4× o modelo trabalha como a uma taxa duas ou quatro vezes maior (uma cópia dele em cada fase): menos aliasing nas notas agudas com ganho (−22 / −36 / −54 dB com um seno de 3,1 kHz), o dobro ou o quádruplo do CPU do modelo e, a 48 kHz, 40 amostras de latência (a 96 kHz, nenhuma com 2×). Fica em `Documentos\Tonedraw\Qualidade dos modelos.xml`, não nos presets.
- **Qualidade da captura** (v0.65): as listas mostram o ESR do treino (o "validation_esr" dos metadados), com os limites do treinador oficial: ótima abaixo de 0,01, boa até 0,035, razoável até 0,1, fraca até 0,3, má acima.
- **Modelos A2** (v0.65): trazem o Full e o Lite no mesmo ficheiro. Na lista do amp, «Modelos A2 (todos os canais)»: Full (de origem) ou Lite (cerca de um terço do CPU, um pouco menos fiel). Fica no ficheiro da Qualidade.
- Os caminhos dos modelos e das IR de cada canal ficam guardados no estado e nos presets.
- No fim da cadeia há um limitador de proteção: abaixo de -1 dB não mexe, e a saída nunca passa de 0 dBFS.

O motor é o NeuralAmpModelerCore v0.6.1 (licença MIT), descarregado do GitHub na primeira configuração. No Windows, o Release compila-o com `/O2 /fp:fast` (`nam_core` no `CMakeLists.txt`). Não leva LTO (fica mais lento) nem `/arch:AVX2` (o programa deixaria de arrancar em PCs sem AVX2). As contas dos WaveNet são do projeto (`Source/NamWaveNetRapido.cpp`), que substitui o `a2_fast.cpp` do NAM nos dois motores.

## Som (v0.3)

O amp e a cabine descritos aqui saíram depois da v0.20 (ver "Modelos NAM"); os pedais e os efeitos ficam.

- **Pedais:** Noise Gate (Limiar) → Boost (Nível, com menos graves e mais médios, ao estilo de um overdrive verde; desde a v0.24 há mais tipos, ver as novidades).
- **Amp:** três canais, **Clean**, **Crunch** e **Lead**. Entrada → filtro de aperto → pré-amp com saturação assimétrica, sobreamostrado 4x → Graves / Médios / Agudos → Master. Os botões são partilhados pelos três canais. A troca de canal faz-se com rampa, sem estalos.
  - Clean: até 25 dB de ganho, quase simétrico.
  - Crunch: até 45 dB, o som das versões anteriores.
  - Lead: 10 a 60 dB, graves mais apertados e dois andares de saturação.
- **Cabine:** IR carregada de um ficheiro `.wav`, ou cabine simulada (uma 4x12 aproximada por filtros) quando não há IR. O volume da IR é ajustado à energia da cabine simulada, por isso trocar de cabine não dá saltos de volume. O caminho da IR fica guardado no estado e nos presets.
- **Efeitos:** Delay (Tempo, Repetições, Mistura; as repetições escurecem e continuam a desvanecer ao desligar) → Reverb estéreo (Sala, Mistura).

O nível do pré-amp é compensado: rodar o Gain muda o carácter, não tanto o volume.

A guitarra entra pelo canal 1 da placa de som. A saída é estéreo, com o mesmo sinal nos dois lados.

## Compilar

É preciso o Visual Studio 2022 (ou as Build Tools) com C++, e o CMake. Depois, duplo clique em `compilar.bat`. Na primeira vez, o JUCE é descarregado do GitHub.

**ASIO:** para a aplicação autónoma ter ASIO (menos latência, por exemplo com o Focusrite USB ASIO), o ASIO SDK da Steinberg tem de estar em `externo\asiosdk` (a pasta que contém `common\iasiodrv.h`). Descarrega-se em https://www.steinberg.net/asiosdk. Não vai para o git; o zip do código-fonte publicado leva a pasta `common` e a licença, nos termos da GPLv3 (opção b da licença do SDK). Sem ele, o programa compila na mesma, mas sem ASIO; ao configurar, o CMake diz se o encontrou ("Bactone: ASIO ativado").

- Aplicação: `build\Bactone_artefacts\Release\Standalone\Tonedraw.exe`, com a `Tonedraw-NAM-AVX2.dll` ao lado.
- Plugin: `build\Bactone_artefacts\Release\VST3\Tonedraw.vst3` (a DLL vai dentro, em `Contents\x86_64-win`). Para um anfitrião de plugins (por exemplo o Studio One) o encontrar, copiar a pasta toda para `C:\Program Files\Common Files\VST3`. O Rabea não carrega plugins.
- **Motor NAM com AVX2:** a `Tonedraw-NAM-AVX2.dll` é o mesmo motor NAM compilado com `/arch:AVX2 /fp:fast` ([Source/NamMotor.h](Source/NamMotor.h)). O programa e o plugin usam-na se o processador tiver AVX2 (e o resto do que o `/arch:AVX2` usa) e se ela estiver ao lado deles; senão usam o motor normal, que está dentro do programa. Ao copiar o programa ou o plugin à mão, levar a DLL junto. `TONEDRAW_NAM_MOTOR=normal` (variável de ambiente) obriga ao motor normal.

Na aplicação autónoma, a entrada de áudio começa silenciada para evitar microfonia. Para a ligar, carrega em **Placa de som** (no cabeçalho do Palco, ao lado de "Editar"; é o mesmo que Options → Audio/MIDI Settings), escolhe a placa de som e desmarca "Mute audio input".

**Zips para outro PC:** `distribuir\montar-zip.ps1` faz em `distribuir\saida\` o `Tonedraw-Windows.zip` (o que se publica) e o zip do código-fonte. Com `-ComBiblioteca` faz também, em `distribuir\saida-pessoal\`, o `Tonedraw-Windows-com-biblioteca.zip`: o mesmo, mais a tua biblioteca (`Documentos\Tonedraw\NAM` e `\IR`, com os favoritos e as escolhas de cabine) numa pasta `Biblioteca`, que o `INSTALAR.bat` copia para os Documentos do outro PC sem substituir nada do que lá estiver. **Esse é só para os teus PCs:** os modelos e as IR são de outras pessoas e não se publicam.

    powershell -ExecutionPolicy Bypass -File distribuir\montar-zip.ps1 -ComBiblioteca

**Testes automáticos no GitHub:** `.github/workflows/windows.yml` compila os testes num Windows do GitHub e corre o `BactoneTeste` a cada push para o `main` e a cada pull request; falha se a última linha não for "Todos os testes passaram.". Serve para trabalhar no projeto a partir do telemóvel ou de um PC sem as ferramentas: o resultado aparece no pull request e na página Actions do repositório (o registo dos testes fica em "Artifacts"). Não corre quando só muda a documentação (`*.md`) ou a pasta `distribuir`; à mão: Actions › Windows › "Run workflow". Não leva o ASIO SDK (os testes não precisam dele) nem faz o programa para instalar.

## Mac

O projeto está preparado para o Mac, mas **ainda nunca foi compilado nem experimentado num Mac**. O código passa o analisador do clang (o compilador que o Mac usa), mas só um Mac confirma que compila e funciona. No Mac há três formatos: a aplicação, o plugin **AU** (Logic, GarageBand, MainStage) e o **VST3** (Reaper, Ableton Live, Cubase). Tudo vem num só programa, para os Macs com chip Apple e com Intel, a partir do macOS 11. O ASIO não faz falta, porque o som do Mac (CoreAudio) já tem pouca latência.

**Compilar num Mac:**
1. Uma vez: `xcode-select --install` (as ferramentas da Apple) e o CMake (`brew install cmake`, com o Homebrew de https://brew.sh).
2. No Terminal, nesta pasta: `./compilar.sh`. Os ficheiros ficam em `build-mac/` (os do Windows estão em `build\`, não se misturam).
3. `./instalar.sh` põe a aplicação em `~/Applications` e os plugins nas pastas de plugins do teu utilizador. Não pede a palavra-passe.
4. Na primeira vez que abres a aplicação, o macOS pergunta se pode usar o microfone: diz que sim, porque é a entrada da placa de som onde está a guitarra.

**Sem Mac para compilar:** `.github/workflows/mac.yml` compila tudo num Mac do GitHub, corre os testes, valida o AU com o `auval` da Apple e deixa um zip para descarregar. Só funciona com o projeto no GitHub; um repositório privado tem minutos de Mac gratuitos limitados por mês. Para instalar o zip num Mac: descompactar e correr `./instalar.sh` lá dentro.

**Assinatura:** sem conta de programador da Apple (99 dólares por ano), o programa não é assinado nem notarizado. Para uso próprio chega: o `instalar.sh` assina-o localmente e tira a marca de "descarregado da Internet". Para o dar a outras pessoas sem avisos do macOS, faz falta a conta.

## Presets

A lista de presets e o botão Guardar estão no topo da janela. Os presets ficam em `Documentos\Tonedraw\Presets`, um ficheiro `.bactone` cada. Na primeira vez são criados os presets de fábrica. Quando o programa é atualizado, os presets de fábrica que não alteraste passam a ter os valores da versão nova; os que alteraste ficam como estão, e os que apagaste não voltam.

## MIDI

Usa os mesmos CC que o Rabea (ver [Source/MidiMap.h](Source/MidiMap.h)), em qualquer canal:

| CC | Função |
|---|---|
| 20 / 21 | Canal anterior / seguinte (Clean, Crunch, Lead; não dá a volta) |
| 22 / 23 | Boost ligado / desligado (no Rabea é o Overdrive) |
| 24 / 25 | Octaver ligado / desligado |
| 26 / 27 | Delay ligado / desligado |
| 82, 83, 85 | Graves, Médios, Agudos (faders 1 a 3 do MiniLab; o fader 4, CC 17, mexia na Presença e está livre) |
| 74 | Drive, o nível que entra no modelo (rotativo 1) |
| 71 | Drive do Fuzz (rotativo 2) |
| 76 / 77 | Oitava / Direto do Octaver (rotativos 3 e 4) |
| 93 / 18 | Mistura / Repetições do delay (rotativos 5 e 6) |
| 11 | Pedal de expressão (Volume ou Wah) |

| Nota (pads, qualquer canal) | Função |
|---|---|
| 36 (pad 1) | Alterna o Boost |
| 37 (pad 2) | Alterna o Octaver |
| 38 (pad 3) | Alterna o Fuzz |
| 39 (pad 4) | Alterna o Reverb |
| 40 (pad 5) | Alterna o Delay |
| 41 (pad 6) | Alterna o Compressor |
| 42 (pad 7) | Tap do arpejador |
| 43 (pad 8) | Botão do looper |

Estes números vêm das notas do painel do Rabea. O pad 5 e o pedal de expressão ainda não tinham sido confirmados com um monitor MIDI; se algum controlo enviar outro número, o mais simples é o MIDI learn (clique direito no controlo da janela). Na aplicação autónoma, os dispositivos MIDI escolhem-se em Options → Audio/MIDI Settings.

## Teste automático

Depois de compilar: `build\Release\BactoneTeste.exe`. Passa uma nota sintética pela cadeia toda e verifica que não há NaN, silêncio nem saturação da saída, que ligar um pedal não salta de volume, que as caudas do delay e do reverb se comportam bem, e testa o MIDI, os presets, os modelos NAM e as IR (com um modelo neutro, que deixa o som igual).

Com `BactoneTeste.exe --captura janela.png [largura altura] [--midi-learn]` desenha a janela para uma imagem, sem a abrir. `--sintetica` e `--processa`: ver as novidades da v0.9 e da v0.8. `--aliasing` mede o aliasing do fuzz. `--volume a.wav ...` diz o volume percebido de cada ficheiro. `--atualiza-presets pasta` faz a essa pasta o que o programa faz aos presets de fábrica quando abre e diz quais atualizou. `--compara-nam modelo.nam --canal clean|crunch|lead [--afinar]` compara um NAM com um canal do amp nativo e `--escuta` grava frases de escuta por canal (ver `docs/dsp/06-comparar-e-escutar.md`).

## Próximos passos

- Experimentar tudo com a guitarra e o MiniLab, e afinar os sons dos pedais novos
- Com uma DI gravada: afinar de ouvido o timbre do fuzz, do octaver e do wah
- Chorus estéreo
