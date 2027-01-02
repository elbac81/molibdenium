# ESTADO — Tonedraw (ex-Molibdenium, ex-Guitar for Idiots, ex-Bactone)

Ler no início de cada sessão; atualizar no fim. Curto, sem dados pessoais nem passwords.
Os pormenores de cada versão estão no `LEIA-ME.md` ("Novidades da v0.x").


## Onde está (1/1/2027)

- **1.30 por lançar** (só quando ele disser): todas as vozes do Overdrive mais limpas na Leve (a do PC de palco), e o Auto-wah antigo sugere «Estabilizar volume». **Por ouvir por ele** no HS1, e quanto marca o DSP.
- **1.29 lançada** a 2/1/2027 (Windows, Mac e site): dois microfones sem perder graves; parâmetros simples ou completos, um interruptor em cada gaveta e o universal nas Opções (confiou a divisão ao Claude: «aplica da melhor
  maneira após uma análise cuidada»). **Por ver por ele**: se falta ou sobra algum botão nos simples. A lista está em `simplesDoPedal` (Palco.cpp).
- **1.28 lançada** a 1/1/2027 (Windows, Mac e site; «Avança com tudo o que propuseste», 1/1/2027): o Synth responde mais depressa (rede nova), os sons dele mais perto em volume,
  Metal e Laranja mais limpos na Normal; e o **Corpo** (correção geral, ele achou o som «fino, um bocadinho anasalado» só com o NAM): de origem a 50 em todos os sons. **Por ouvir por ele**: se 50 é o ponto certo. **Por ouvir por ele**: se o Synth acerta nas notas dele e se o atraso já não se sente. Pormenor no LEIA-ME.
- **1.27 lançada** a 1/1/2027 (Windows, Mac e site; com as correções da volta a fundo, ver a secção a seguir): o Arpejador toca os 46 sons do Synth, com doze arpejos prontos; 38 sons prontos no Octaver, Phaser, Univibe, Chorus, Tremolo e Reverb; Toque e Crescer no Synth. Por ouvir por ele.
  Pedido dele a 31/12, por esta ordem: Phaser e Univibe, Octaver, Synth, Chorus/Reverb/Tremolo (feitos).
- **1.26 lançada** a 31/12/2026 (Windows, Mac e site): **Synth polifónico** (rede própria, `treino/ouvido`; adapta-se ao processador),
  Volume estável do Auto-wah, Synth nos graves abafados,
  Slicer (seis sons, Filtro, Balanço, Volume estável), Volume estável do Outboard e do Compressor, a Automática desce também com as falhas, aviso de CPU alto, o peso de cada parte no menu do DSP, escolha da Qualidade (Automática a Máxima, nas Opções e no medidor do DSP) e motor NAM sem AVX2 8 a 9 % mais leve.
- **HS1 (sem AVX2)**: com a 1.24 marcava 76 % de DSP, já em poupança (NAM no amp e no outboard, Octaver, EQ, Delay). À espera do número com a 1.26 (o menu do DSP mostra cada parte),
  do bloco da placa e de saber se há estalos. Dividir por núcleos ficou de fora (docs/dsp/12). O caminho leve para ele: Qualidade Média ou Baixa.
- Por ouvir por ele: os 46 sons do Synth polifónico (mandados a 30/12; os oito primeiros «não estão mal», pediu mais e melhores); se o Synth antigo se cala nas palhetadas abafadas (sem nota 12 % do tempo, antes 5,5 %).

## Volta a fundo de 31/12/2026 e correções de 1/1/2027 (dentro da 1.27, lançada)

Pedido dele: «dá uma volta a fundo e vê o que pode ser melhorado, tudo do bom e do melhor», e depois «Continua.» (escrito antes de ler a
lista: tomou-se como ordem para não parar, e corrigiu-se pela ordem proposta, sem lançar). Mediu-se com um teste de esforço (os 394
parâmetros ao acaso, blocos de 1 a 512, 22 a 192 kHz, com ASan e UBSan), estados guardados estragados, cada pedal a 44,1/48/96 kHz e as
gravações dele. O pormenor está no LEIA-ME («Novidades da v1.27»).

**Corrigido** (cada um com teste):
1. Synth: a corda dedilhada lia fora da memória nas notas abaixo de 30 Hz («Baixo de dedos» na oitava de baixo). **Estava na 1.26 lançada.**
2. Arpejador: arranca ao primeiro acorde («Ataques» › «Ao 1.º acorde», de origem e nos arpejos prontos; os sons guardados com «3 ataques» ficam).
3. Synth: botão Nível; um Synth novo entra 6 dB acima, os guardados ficam a -6 dB (iguais ao bit). **Por ouvir por ele**: se 0 dB é o sítio certo
   com os amps dele (medido com os dois modelos de exemplo: pads e leads a 2 a 4 dB da guitarra, dedilhados ao volume dela, o Baixo de dedos 2 dB acima).
4. O mesmo som a qualquer taxa: cordas dedilhadas do Synth e Mola do Reverb (a 48 kHz nada muda; a 44,1 kHz a Mola fica como estava).
5. Delay e Reverb limpam-se calados: ligar custa 28 e 26 µs (eram 211 e 101).
6. Arpejador sem reservas de memória no áudio.
7. Ecrã: «DAW» e «MIDI:» em maiúsculas; «4 comp.» no Phaser em português.
8. **Os testes já não mexem nos Documentos de quem os corre** (achado pelo caminho): a bateria deixava a Qualidade dos modelos em «Baixa» no
   PC onde corria. Se o programa dele estiver em «Baixa» sem ele ter escolhido, foi disto: pôr em Automática nas Opções.

**Não se mexeu**: os painéis de ecrã inteiro (ajustes do amp, opções do afinador, MIDI para fora) têm o aspeto antigo e o pedal de expressão está
dentro das opções do afinador. Ele decidiu a 1/1/2027 que o ecrã fica como está: não voltar a propor.

**Para ser do melhor** (não são defeitos): o Synth responde em 31 ms nos acordes e 46 a 57 ms nas notas soltas (90 %: até 82 ms; alvo ~25 ms:
janela mais curta na rede, ou arrancar a nota com o detetor de uma nota e a rede confirmar); aliasing do Overdrive (nota pura de 1245 Hz,
Drive no máximo): Leve -36 dB; Normal -60 (Metal), -68 (Laranja) e -79 ou melhor nas outras; Alta -71 (Metal), -92 ou melhor nas outras;
Máxima -93 ou melhor; Auto-wah ligado de origem sobe 7 dB (o Volume estável só vem nos sons prontos); os sons do Synth não estão todos ao
mesmo volume entre si (os dedilhados 3 dB acima dos pads, o Baixo de dedos 6).

**O que está de primeira (medido):** atraso de 0,15 ms sem amp e 0,5 ms com amp, nenhum pedal acrescenta; 0 sons inválidos e nada preso em 50
min de esforço; 6000 estados estragados carregados sem um erro; mexer em qualquer parâmetro a meio de tocar não pesa; nada perde mais de 3 dB em mono.

## Interface nova: ABANDONADA a 1/1/2027, o ecrã fica como está

**O utilizador desistiu** («esquece esta merda toda, vai ficar como está»). O ecrã do programa fica o da 1.27: não retomar nem voltar a propor.
Nada disto chegou ao programa. O que está em baixo e em `docs/ui/interface-2026-12/` é só registo; nada espera resposta dele.

- Pedido dele: decidir primeiro o ecrã num simulador sem som e só depois passar ao programa. Artifact privado (tem o código todo):
  https://claude.ai/artifact/SUmQLNYinphtHPprQ3FwvV
- **Escolhido**: ecrã pela ordem do som (em frente; amp e coluna; outboard em duas unidades baixas e o loop ao lado), nomes inteiros,
  rodapé sem o «Guitar» (é o mesmo parâmetro `saida` do Output), amp desenhado como mini head e coluna como móvel, mais pequenos e com espaço vazio à volta.
- O outboard leva «OUTBOARD GEAR» na vertical, como «IN FRONT» e «IN THE LOOP»; os pedais em frente e no loop mais pequenos (68 px de alto, ~226 de largo).
- **Cabeçalho inteiro**: a barra de cima de ponta a ponta, por cima dos medidores, mais escura, com linha por baixo e zonas separadas por traços em vez de caixas.
- **Painel de baixo (a gaveta)** mais baixo (168 px em vez de 210) e arrumado: botões juntos por função, com um título pequeno por grupo, encostados à esquerda; a altura que sobra é espaço entre as filas.
- **Fica como está**: o tamanho dos botões da gaveta (todos iguais), os medidores IN e OUT dos lados, a fila dos patches, e **os knobs atuais** (recusou os de bico).
- **Por fechar: os amps.** Clean, Crunch e Lead terão cada um o seu (ver a 3.ª versão, em baixo).
- Não passar nada ao programa antes de ele fechar os amps e dizer para avançar.
- **Análise crítica e quatro alternativas** (pedido dele, 31/12: «dá-me 4 alternativas… análise crítica do flow, do trabalho, dos pedais»; o simulador
  de antes fica como está): artifact https://claude.ai/artifact/YMLDCqr46EZijSRphEwSu3, com o código e o resumo em `docs/ui/interface-2026-12/`
  (cópias dos dois artifacts, para a outra conta). 18 achados com provas (código da 1.27 e capturas do `BactoneTeste`) e A Foco, B Pedaleira,
  C Três ecrãs, D Rack. Recomendei: primeiro o que é comum às quatro (a mesma arrumação em todas as gavetas, cada pedal onde soa, botões à vista
  para o que hoje é segurar, palco novo), a C como estrutura e a A dentro do ecrã Sound.
- **Base escolhida por ele a 31/12: a B · Pedaleira** («Gosto da b, vamos usar como base»): atrás o amp, a coluna e o rack; à frente uma
  tábua com os pedais, cada um com três botões na cara e o pé para ligar; os patches numa fila de pés. O simulador de trabalho passa a ser
  https://claude.ai/artifact/3t8nBHk5BUG2Pu2QopchZi (cópia em `docs/ui/interface-2026-12/base/`). Juntei à B: um botão no amp que abre os
  ajustes sem porta (Input, Tight, noise gate, «Loop before the cabinet», que mexe os pedais do loop na tábua, e «Knobs per channel») e
  «Outboard gear» escrito como as outras filas.
- **Decidido a 1/1/2027**: patches em fila de pés, com o pé ao centro por baixo do nome («quero manter a fila de pés, mas com o botão ao meio»).
- **Os três amps, 3.ª versão, minimalistas (1/1/2027).** Recusou a mini head («está uma merda, todos os 3») e os de tolex e metal («experimenta
  mais minimalista. Não quero vermelho no lead pode ser cinza/preto»). Agora: caixa lisa e mate por canal, Clean em osso, Crunch em tabaco,
  Lead em preto e cinza, com a coluna a condizer. Não voltar a texturas, ferragens nem vermelho. **À espera do parecer dele.**
- **Decidido a 1/1/2027**: pedais com as caras desenhadas (falta desenhar 8) e a música como hoje (YouTube e Backing tracks por cima do rig).
- **Amp por fechar** (ele: «ainda não convence mas está melhor»): o simulador compara quatro acabamentos minimalistas, escovado (o metal dos
  pedais; recomendado), painel, escuro e liso.
- **Os 9 pedais desenhados da v0.49 continuam no programa** (`Source/Pedais/*.jpg`, `PedaisDesenho.h`, `PedalDesenhado.*`, compilado e com
  testes; fora do ecrã desde a v0.67, `pedalDesenhado.setVisible (false)`). A opção «Desenhadas» do simulador usa essa arte e essas posições.
  A 10/12 ele tinha anotado passá-los a alumínio escuro sem cor: perguntar antes de os pôr no programa. Na análise eu tinha escrito que a B
  pedia «um desenho por pedal»: corrigido (faltam 8).
- **Achados no código que não dependem do desenho** (por decidir com ele; nada mexido): o painel que tinha o ganho de entrada, o Tight, «Loop antes
  da coluna» e «Botões por canal» ficou sem entrada no ecrã desde a v0.81; as setas ← →, o Ctrl+S e o Program Change ainda falam com os presets
  e não com os patches; o Looper diz «at the end of the chain» e «after the amp» na mesma gaveta; a letra do atalho de cada pedal (`keyHint`)
  guarda-se e nunca se desenha; o medidor OUT nunca fica vermelho.

## A seguir

**Sem guitarra tão cedo** (dito a 21/12/2026). Combinado com o utilizador, por ordem: 1. ensaio de concerto e 2. CPU no PC de
palco (os dois lançados na v1.03); 3. folha de audição (passar a DI dele por cada amp, pedal e modo, com o mesmo
volume, para ele ouvir com auscultadores; feita a 22/12, com a DI dele, que nunca vai para o git); 4. guião de gravação para uma só
sessão com guitarra (feito a 22/12). Vender ainda vem longe: não pedir já autorizações aos autores dos modelos.

**Rumo de 25/12/2026** (pedido dele: «procura a informação do material topo de gama e põe igual», em todos os pedais e no leitor de NAM):
o levantamento está em `docs/dsp/07-estado-da-arte-2026-12.md`, com a ordem proposta (Univibe com os valores medidos, Looper, Delay,
os modos que faltam ao Tremolo, Auto-wah e Slicer, Chorus BBD, Reverb, NAM). Feitos: Univibe, Tremolo, Delay, Chorus, Reverb, Auto-wah, Slicer e Looper (v1.12 a v1.23).

O plano de 17/12/2026 (ecrãs no Grafite, esquema claro, Live mode, overdrive com as fases 2 a 4 e a captura NAM) está todo
feito e lançado. Nada decidido por fazer, a não ser:
- **Ouvir e ver num PC**: a lista está espalhada pelas secções de baixo («Por ouvir num PC», «Por ver num PC»).
- Se for vender: o código-fonte a quem compra (AGPL). Os nomes dos modelos já não têm marcas (v1.02).

## 23/12/2026: os modelos do instalador e a venda (por decidir pelo utilizador: «depois vemos»)

- **As respostas de 21/12 («podes vender») estavam incompletas**: viram-se as licenças dos autores (CC BY e CC0, que deixam vender), mas não os
  termos do Tone3000 (tone3000.com/terms, de 12/03/2025), que proíbem empacotar, redistribuir e vender modelos de lá sem autorização escrita do
  autor e do Tone3000, e descarregar em quantidade com programas. Toca também no instalador grátis de agora.
- Saídas: pedir ao Tone3000 e aos autores (`danielnguyen` fez 500 dos 655 ficheiros; são 26), tirar os modelos do instalador, ou capturas próprias.
  O «RAT Emissary» parece feito com um simulador de amp. **Não mexer sem ele dizer; não vender antes de resolver.**
- A lista dos amps com uma linha por aparelho (mesma pasta + mesmo aparelho nos metadados: 634 → 74 linhas) ficou adiada por ele.

## v1.23: doze pedais e a coluna melhorados (29/12/2026; por lançar, à espera de ele dizer)

- O que entrou está no LEIA-ME. **Por ouvir com guitarra**: o Ensemble, o Analógico com os filtros novos (é o único som guardado que muda a
  sério), a Dinâmica do Tremolo (toda recolhida até 3 dB abaixo da palhetada mais forte, de volta 15 dB abaixo) e a força do corte do Univibe
  (`forcaAndar`, `desvioAndar`: números nossos).
- O Univibe já tinha o circuito medido e o Tremolo já tinha Harmónico, Válvulas e Fotocélula (v1.12): o levantamento de 25/12 está gasto nisso.
- Auto-wah, por ouvir: a Vogal (com que Q e Alcance fala melhor), a Cor e a Fotocélula. O volume do Passa-alto com o Sentido a descer fica 6 dB
  acima (em repouso deixa passar quase tudo).
- **A qualidade adapta-se ao processador** (29/12; `docs/dsp/12-peso-no-cpu.md`). **Por ver num PC**: a percentagem do DSP antes e depois no
  PC de secretária e no de palco (sem AVX2), em que degrau arranca (Opções › Qualidade dos modelos) e se a subida se ouve. Dividir por
  núcleos ficou de fora: com o PC ocupado dava estalos.
- **EQ paramétrico** (29/12): curva viva, sons prontos, médios dinâmicos e «Achar aspereza». **Por ver com guitarra**: se o corte posto
  sozinho cai mesmo no que incomoda, e se 50 % de dinâmica chega.
- **Compressor** (29/12, «melhora outro pedal, estuda o panorama»): cinco modos. **Por ouvir com guitarra**: a cor do FET e do Clássico (3.º
  harmónico a −38 dB) e os agudos macios do Clássico.
- **Synth** (30/12; v1.25): seguimento novo, Sustentação, Sub, Queda e seis sons. **Por ouvir com guitarra**: os sons e se as notas
  abafadas graves saltam de oitava (no riff dele ainda acontece em ~8 % do tempo claro). O Octaver a baixar 1 a 3 dB é de propósito (a energia que
  entra no modelo fica igual; a oitava grave ouve-se menos): não se mexeu.
- **Arpeggiator** (30/12, v1.25): leitura dos acordes corrigida e seis sons. **Por ouvir com guitarra**: os sons, e se entra certo a tocar a sério (aqui
  mediu-se com o andamento já conhecido).
- **EQ gráfico exato** (30/12, «melhora outro pedal»; v1.24): cada fader dá o que marca (`fx::GraphicEq::Acerto`; antes dez faders a
  +6 davam +9,7), a curva por trás dos faders e seis sons prontos (`sonsGeq`). `geq_exato` desligado nos sons já feitos. Por ouvir com guitarra.
- **Mac da 1.23** (30/12): o GitHub esteve sem máquinas; saiu do ramo do pull request 271 (com o Auto-wah já acertado, ao contrário do Windows).
- **Gravações dele de 30/12** (seis DI e um «Som», só no chat; nunca vão para o git): entrada muito limpa (−95 dB com a guitarra no máximo). O nível
  do Funk, Quá-quá, Fala e Ao contrário foi acertado a meio caminho entre riff, acordes, notas soltas e solo (**depois da 1.23**; o volume muda
  5 a 7 dB conforme se toca). O botão de nível do Auto-wah vale ~2 dB por ponto.
- **Auto-wah** (29/12, «é complicado de obter um bom som. dá para simplificar o layout?»): seis sons prontos, quatro botões, barra do filtro, o
  resto em «Mais». **Por ouvir com guitarra**: os seis sons (afinados por medidas, não de ouvido).
- **Coluna** (29/12, «o que podes melhorar mais? procura a fundo, vê o que há de melhor e traz para aqui»): 2.º microfone, cortes, Altifalante,
  Sala e Dobra, na página «Som» da gaveta. **Por ouvir com guitarra e auscultadores**: a Sala e a Dobra (quanto chega), e o Altifalante (a 100 %
  distorce bastante: 82 Hz com harmónicos a −6 dB). Por ver num PC: escolher a 2.ª IR pela lista.
- O fluxo «Memória» era sempre cancelado aos 90 min (a suite cresceu): passou a 300 min. Ver se acaba.
- Phaser, Sintetizador, Octaver, Slicer e Looper: fontes em `docs/dsp/08-artigos-v1.23.md`. O Phaser Clássico usa o artigo de 2014 (Phase 90
  medido); o de 2024 continua sem abrir a partir da nuvem (o dafx.de cai).
- Por ouvir destes cinco: o Clássico e o Sem fim do Phaser, a Supersaw e os 24 dB com guitarra a sério, a Desafinação do Octaver na oitava
  acima (~6 cents, a imitar 12 cordas), e no Looper a emenda da volta e guardar/abrir (a janela de ficheiros só se vê num PC).
- O site só passa a dizer «New in 1.23» depois de a versão estar em /download/.

## Linux: ele perguntou se dá para exportar (28/12/2026). Dá; por fazer, à espera de ele dizer

- Experimentado nesta sessão: `cmake --build build/linux --target Bactone_Standalone` **compila sem mexer em nada** (o programa e o
  VST3, ~9 min) e o programa abre num ecrã virtual (Xvfb) com o ecrã «Connect your guitar». Não deu para ouvir (o ambiente não tem som).
- Falta para ser uma versão: um fluxo «Linux» no GitHub (compilar, testes, zip), um pacote para instalar (AppImage ou .tar com script),
  as letras (em Linux usa DejaVu: fica diferente do Windows; dá para pôr as do programa dentro dele), o separador YouTube (não há: o
  botão do YouTube em baixo aparece na mesma e devia sumir), a atualização dentro do programa, e alguém com Linux e uma placa para
  experimentar (ALSA/JACK/PipeWire; latência). Em Linux o som é pelo ALSA ou JACK do JUCE.

## A backing track e o YouTube nunca passam pelos pedais (28/12/2026; v1.21)

- Ele disse que já ouviu o YouTube e a backing track «com efeitos, salvo erro sem estar a tocar». No programa não há caminho para isso:
  a faixa junta-se no fim do `processBlock`, depois de tudo (pedais, amp, coluna, outboard, ecos, Output, limitador, gravador), e o
  YouTube nem entra no programa (toca pelo navegador embutido, direto para o Windows). Teste novo `testaFaixaSemEfeitos`
  (`Testes/TesteOutboard.h`): com a guitarra calada a faixa sai igual amostra a amostra com tudo ligado ou desligado; com a guitarra a
  tocar, o que a faixa junta é só ela (resto 1,5e-8).
- **O que ele ouviu vem de fora do programa** (disse-lho; por confirmar no PC dele): a placa a devolver o som do PC pela entrada
  (canais «Loopback»/«Stereo Mix» escolhidos como entrada da guitarra) ou a guitarra a apanhar o som das colunas. Para ver: guitarra
  com o volume a zero e o YouTube a tocar; se o medidor IN mexer, é a placa.
- A 1.21 tira a entrada «Beta tester…» das Options (`beta::disponivel = false`). **Lançada a 28/12/2026** (ele disse «Lançar a 1.21») **só para Windows** (o fluxo «Mac» falhou por falta de
  máquina macOS e ele interrompeu-me a meio): o Mac saltou da 1.20 para a 1.22.

## Beta testers: a faixa saiu da página inicial (28/12/2026)

- Pedido dele, com captura da faixa «100 of 100 places left… keep Tonedraw free, forever»: «tira isto para já, não há nada disto, é a
  quem eu der o link ou quem quiser sacar». Saiu a faixa e o pedido dos lugares. **Não voltar a anunciar o programa de beta testers
  sem ele dizer.** Perguntei pelo resto e ele disse «Tirar também»: as páginas `/beta/` saíram do site (estão no histórico do Git, com o
  `testa-beta.sh`; `/beta/…` vai para a entrada; a pasta `beta/dados/` do servidor fica fechada onde está) e a opção «Beta tester…»
  sai das Options na versão a seguir à 1.20 (`beta::disponivel` no `Beta.h`; o código e os testes ficam).
- No mesmo dia: os logótipos do Windows e do Mac nos botões de download (pedido dele) e a linha por baixo deixou de ficar colada
  («pluginMac»: o script da versão escrevia o texto todo de uma vez e comia a quebra de linha e a ligação).

## v1.22, lançada a 29/12/2026 (ele disse «Sim» a «Lanço a 1.22?»): delay e booster «de luxo»

Windows no site (n.º 118, execução «Versão» 52423309288). O site diz «New in 1.22». **Mac**: montado à 2.ª tentativa (a 1.ª falhou por falta de
máquina macOS no GitHub; execução «Mac» 52426108323) e enviado pelo «Mac: enviar» (52430607987); o zip do site foi descarregado e
conferido: aplicação, Audio Unit e VST3 a 1.22.0.


Pedido dele: «quero um delay de luxo», «e booster de luxo»; escolheu os três de cada (Modulação, 2.ª cabeça e Hold; Voz, Tight e Cor) e
depois disse «Não só em features. Estuda a fundo o que o pessoal anda a fazer e traz para aqui». O que se estudou (circuitos e medidas
publicadas de ecos de chip, de fita e de boosts; código livre visto só para confirmar ideias, nada copiado) e o que entrou:
- **Delay Analógico refeito como um chip de baldes** (`Delay.h`, comentário grande): compander (2:1 a entrar, 1:2 a sair, 10 ms), relógio
  que desce com o Tempo (6,8 kHz aos 300 ms; 4,8 kHz aos 1,2 s), o som guardado aos degraus, ruído do chip, filtros de 24 dB/oitava antes
  e depois (3,2 kHz nos tempos curtos; um terço do relógio nos compridos). Medido: a repetição volta ao volume do que entrou (−0,2 dB a
  −30 dBFS, −0,9 dB a −12 dBFS), 3.º harmónico a −39 dB a meio do botão Fita, 3 kHz a −5 dB aos 150 ms e −33 dB aos 600 ms, sujidade do
  relógio a −30 dB no pior caso de 1 kHz, e o ruído some com as repetições. **Muda o som do Analógico** (os presets que o usam ficam mais
  escuros nos tempos compridos). Fita, Digital e Reverso ficam como estavam.
- **Modulação** (`delay_mod`, `delay_modrate`): vaivém da velocidade; 10 cents a 30 %, 33 a fundo, igual com qualquer Ritmo. **2.ª cabeça**
  (`delay_cabeca2`: 3/4, 2/3, 1/2, 0,62; `delay_cabeca2_nivel`): só se ouve (não alimenta as repetições) e sai do lado contrário com
  Largura. **Hold** (`delay_hold`): 90 voltas sem perder volume nos três tipos, o que se toca não entra, larga sem estalo.
- **Boost**: **Voz** (`boost_voz`: Limpo plano; Médios = o de sempre, de origem; Agudos −9 dB em baixo e +6 dB a 3 kHz; Gordo +4 dB abaixo
  de 200 Hz e −2 dB a 5 kHz), **Tight** (`boost_tight`: prateleira de 1.ª ordem antes do ganho, canto dos 40 aos 720 Hz, −21,6 dB em
  baixo) e **Cor** (`boost_cor`: o joelho da saturação é um nível, +2 a −20 dBFS, por isso quem toca baixo sai limpo; o Limpo satura
  igual dos dois lados, as outras vozes mais de um lado, harmónicos pares). Com tudo de origem o som é o de antes, amostra a amostra.
  Os parâmetros antigos `boost_type`, `boost_focus`, `boost_drive`, `boost_mix` e `boost_supply` continuam sem fazer nada.
- O volume da Cor acertou-se **só com a guitarra sintética** (a DI dele não está aqui): ±2 dB com o Level de 0 a 12 dB. **Por medir com a
  DI dele num PC**, e por ouvir: o Analógico novo, a Cor e as vozes Agudos e Gordo.
- Testes: `BactoneTeste --luxo` (`Testes/TesteLuxo.h`). Ficou de fora, por ele não ter pedido: realimentação por cabeça, tipo «digital
  antigo» (12 bits), modulação pela dinâmica, «kill dry».

## Mac: no site em beta desde 28/12/2026 (ele disse «lança versão Mac»)

- O site tem «Download for Mac (beta)» (no topo e na secção Install, `#mac`, com os três passos do Terminal) → `download/Tonedraw-Mac.zip`,
  montado da 1.20 pelo fluxo «Mac» e enviado pelo «Mac: enviar» (que manda também o `-teste`, com o mesmo conteúdo). **Continua por
  assinar** (instala-se pelo `instalar.sh`), **sem o separador YouTube e sem atualização dentro do programa**, e **nunca foi aberto num
  Mac verdadeiro**: disse-lho ao lançar. O Mac não entra no fluxo «Versão»: a cada versão é preciso correr o «Mac» e o «Mac: enviar» à mão.

## Mac: versão de teste (27/12/2026; ele disse «Sim, avança com o Mac»)

- O fluxo «Mac» (`mac.yml`, à mão; o repositório é público, os minutos não se pagam) compila a 1.15 num Mac do GitHub (macos-15, um só
  programa para chip Apple e Intel), **passa os testes todos**, valida o Audio Unit (`auval`: «AU VALIDATION SUCCEEDED») e deixa o
  `Tonedraw-Mac.zip` nos Artifacts da execução (~150 MB com os modelos livres; 90 dias): aplicação, AU, VST3, `Modelos`, `instalar.sh`,
  `LEIA-ME (Mac).txt` (PT e EN) e `LICENCAS.txt`. O ambiente da sessão não chega aos Artifacts (não deu para abrir o zip aqui).
- À primeira compilou sem erros; falharam 4 testes, todos do lado dos testes (dois comparavam o CPU de um motor rápido que não existe em
  ARM, dois dependiam de esperas apertadas). Nos Macs com chip Apple o NAM corre o código de origem: A1 Standard a 8 % de um núcleo, A2 Full a 4 %.
  `TONEDRAW_SEM_NAM_RAPIDO` compila assim noutra máquina, para experimentar.
- **Nunca aberto num Mac verdadeiro**: falta alguém com um Mac (abrir, som, placa, plugin num programa de gravação, o aspeto do ecrã).
- **Falta para ir para o site**: assinatura e notarização (conta Apple Developer dele, 99 USD/ano; sem ela instala-se pelo Terminal, com o
  `instalar.sh`, que tira a quarentena e assina localmente), um instalador a sério (.pkg ou .dmg), o separador YouTube (hoje é o WebView2,
  só Windows; no Mac seria o WKWebView), a atualização dentro do programa, e o Mac no fluxo «Versão» e na página de download.
- Ele disse «Sim» ao link (27/12): o fluxo «Mac: enviar» (`mac-enviar.yml`, à mão, com o número de uma execução do «Mac») põe o zip em
  `tonedraw.com/download/Tonedraw-Mac-teste.zip`. **O site não tem ligação para ele**: é para ele mandar a quem tenha Mac.

## Beta testers por convite e o fim do «Try the interface» (28/12/2026)

- **Convites** (pedido dele por voz: «passar a enviar convites; o pessoal mete o e-mail e eu recebo o pedido»): feito e testado aqui (ver o
  LEIA-ME). O Google saiu. **Falta ele**: abrir a configuração com a chave que tem do chat, escolher a password do dono e escrever o email
  que recebe os pedidos (disse qual é por voz; não fica no git). Até lá a página diz «Invites open soon».
- Se perder a password: apagar `beta/dados/config.php` no gestor de ficheiros do alojamento e repetir a configuração com a chave.
- Por ver no servidor: se o `mail()` entrega (avisos a ele e convites); se não, manda os convites do email dele («Abrir no meu email»).
- **«Try the interface»**: tirado do site a pedido dele (primeiro o som, depois a página). Não voltar a propor.

## v1.20, lançada a 28/12/2026: o Nível do EQ gráfico

- «melhora outro pedal» outra vez: fiz o **Nível do EQ gráfico** (ver o LEIA-ME) e mandei-lhe um áudio (sem EQ; médios +6 dB; o mesmo
  com o Nível a compensar). Ele mandou lançar («Lançar a 1.20»). Pedais ainda sem melhorias desde o levantamento
  de 25/12: Boost, Phaser, Auto-wah (tipo passa-alto).

## Site: a secção «Hear it» saiu (28/12/2026)

- Pedido dele, com captura da secção: «retira isto para já, tenho que gravar samples decentes». Saíram a secção, a ligação «Listen»
  do menu e os quatro mp3 (`assets/sons/`). O estilo (`.sons`, `.toca`) ficou no CSS para quando ele gravar outros. **Não voltar a
  pôr amostras sem serem as dele.**

## Outboard: v1.19, lançada a 28/12/2026 (ele disse «Lançar a 1.19»)

- Ele disse «já editei o artifact, programa o outboard», mas o artifact estava byte a byte como eu o deixei (as alterações dele não
  ficaram gravadas). Programei a proposta B que ele escolheu: o som (duas unidades NAM a seguir à coluna) e o ecrã (quatro pedais por
  fila, duas unidades de rack à direita). Ver o LEIA-ME. **Falta**: ele mostrar-me o que mudou no desenho (uma captura de ecrã chega);
  ouvir com uma captura verdadeira de outboard e ver num PC. O site e o vídeo já mostram as filas de quatro e o outboard.
- Decidi sem ele (disse-lho): num patch de antes com mais de quatro pedais numa fila saem os desligados a mais e os ligados ficam todos.

## Outboard gear a seguir à coluna (pedido de 28/12/2026): a análise

- Pedido: «quero meter feature outboard gear, a seguir à coluna… NAMs de outboard gear». Escolheu, de várias maquetes, **quatro pedais por
  fila (em frente e no loop) e, no espaço que sobra à direita, duas unidades de rack em série** (proposta B). Quis editar ele o ecrã:
  abri-lhe um artifact de desenho («Tonedraw: ecrã com outboard») com esse ecrã em elementos soltos. **Esperar pelo desenho dele.**
- Análise (pesquisa de 28/12): o Tone3000 tem a categoria «outboard» (prés tipo 1073, fitas e gravadores de cassete, canais de mesa,
  transformadores); os compressores captados vêm quase todos com a compressão desligada (o NAM não capta o que demora, só a cor). Cada
  captura é um ajuste fixo (sem botões): daí as setas e os pacotes de várias. O .nam traz `input_level_dbu`/`output_level_dbu`.
- Como fazer: outra instância do motor do pedal NAM (`fx::Overdrive` em modo captura) por unidade, logo a seguir a `processaCabine` e
  antes do Master (ali o som ainda é mono, salvo com o loop antes da coluna: aí só o meio). Drive (quanto se empurra a unidade), Mix e
  o volume igualado sozinho. Custo medido aqui (programa inteiro, % de um núcleo, bloco de 128): amp A2 Full 5,2; com mais uma captura
  A2 Full 10,0; A2 Lite 1,5 e 2,6. Duas unidades Full = +10 %.
- **Por decidir com ele**: baixar de seis para quatro pedais por fila mexe nos patches que já têm cinco ou seis (hoje a origem são cinco
  em frente e cinco no loop, e a regra é «nenhum som se esconde»); as capturas do Tone3000 não se podem distribuir (cada um importa as suas).

## v1.18 (28/12/2026): Tom do Compressor e o Nudge que não aparecia

- **Lançada a 28/12/2026** (ele disse «Lançar e pôr o vídeo»).
- **Vídeo para o site** (pedido dele: «um vídeo com anotações que explique como tudo funciona»): feito e enviado no chat (93 s, sem som,
  16 passos; a página `video.html` e as capturas estão no scratchpad, `video/`). No site desde a 1.18 (secção `#tour`). Para o refazer: `distribuir/video-tour/` (a página das cenas, o gravador e os passos).

- «melhora outro pedal»: fiz o **Tom do Compressor** (medido com a DI dele; ver o LEIA-ME). Mandei-lhe um áudio de antes, Tom 10 e Tom 0.
  **Por ouvir com guitarra.**
- **Erro meu na 1.16 e na 1.17**: o «200 Hz Nudge» do Octaver funcionava e não aparecia na gaveta. Corrigido e com teste. Lição: um
  botão novo num pedal das filas tem de entrar em `PedalDesenhado::paramsNaCara` e ver-se numa captura da gaveta antes de lançar.
- Já por ordem do levantamento de 25/12 está tudo feito menos o limpa-ruído do NAM. Pedais que não levaram nada desde então: Boost,
  Phaser, EQ gráfico, Auto-wah (tipo passa-alto por fazer).

## v1.16, lançada a 28/12/2026: som, tooltips, loop de seis, logótipo

- Ele pediu para eu ver o que podia melhorar no som; medi a cadeia toda (ver o LEIA-ME) e ele disse «Sim» ao limitador e à latência.
  Feito: o limitador de saída que baixa o volume em vez de cortar, o filtro curto dos modelos NAM (−0,46 ms) e, por queixa dele com
  captura, os tooltips redesenhados, com a opção de os desligar (Options › Tooltips), que ele pediu a seguir. **Por ouvir num PC**: o limitador com um patch alto de mais (aqui só medido).
- **Auto-wah no loop** (pedido dele): feito (segue a guitarra de antes do amp). **Por ouvir** com guitarra e um amp de muito ganho.
- **Lançada a 28/12/2026** (ele disse «Lançar a 1.16»; n.º 110, commit 035723e, confirmado no `versao.txt` do site). Tinha-me parado
  a meio do primeiro lançamento (00:26 UTC) para pedir os convites, o Auto-wah, tirar o «Try the interface» e queixar-se do logótipo.
- **Logótipo**: escolheu o «design c» (letra dos títulos do site, «draw» em âmbar); no site e no programa desde a 1.16.
- **Ícone novo (escolhido a 28/12, depois de sete levas de quatro)**: quis ficar com o botão de amp de sempre («vamos refinar o atual»),
  com «degradê e brilho», um fundo «tipo» o de um programa de gravação que mostrou (ondas em degradê), o botão 7% mais pequeno e, por
  fim, «cinza, azul e preto»: ficou o **grafite ao preto com o ponteiro âmbar**. Rejeitou: letras («t» lembra a Thomann; «td» também
  não), guitarras desenhadas, fundos de cores vivas. `distribuir/site/icone.svg` (sem filtros nem recortes: o JUCE faz dele o ícone do
  programa e desenha-o igual ao browser, conferido com o `juceaide winicon`), `favicon.ico`, `icone-180.png`, `distribuir/instalador.ico`
  e `logo.png`. No site desde logo; no programa e no instalador desde a **1.17**, que ele mandou lançar só para isso («Lançar com o ícone», 28/12).
- Pedidos dele que foram na 1.16: seis lugares no loop (queria o Auto-wah e o pedal NAM lá), Octaver «200 Hz Nudge», o acorde
  do Arpeggiator no pedal e no painel. Perguntou «como importo um pedal?»: expliquei o pedal NAM («Choose a .nam file…»).
- **Disse-lhe que a latência dos NAM dava para «quase eliminar» (0,8 ms); o que se tirou foi 0,46 ms** (filtro mais curto, mesma fase
  linear). Tirar o resto pedia filtros de fase mínima, que desalinham o som direto do pedal NAM com a Mistura: não se fez.
- As amostras de som do «Try the interface» saíram do site a pedido dele («Não quero lá isso»): não voltar a propor som no site.
- Sugestões que ficaram sem resposta: contar o uso dos beta testers no plugin; lembrar o A-B e a velocidade de cada faixa; a lista dos
  amps com uma linha por aparelho; o aviso do Windows ao instalar (certificado); os modelos do Tone3000 no instalador e no zip do Mac.

## v1.15, lançada a 27/12/2026: os 100 beta testers

- Ele disse «Sim e avança com o que puderes melhorar» (27/12). Fiz, antes de correr a «Versão»: **mudar o tom das backing tracks** (−6 a +6,
  guardado por faixa), a correção do botão «Rest» (era «Pause») e a **revisão de segurança** da página dos beta testers (ver o LEIA-ME).
  **Por ouvir num PC**: o tom com músicas a sério (aqui só se mediu com um seno: nota, volume, posição e estalos).
- Chave da configuração: depois de ele entrar como dono, a chave deixa de servir. Se perder o acesso à conta Google dona: apagar
  `beta/dados/config.php` no gestor de ficheiros do alojamento e repetir a configuração.
- Sugerido e por decidir: contar também o uso no plugin (hoje só o programa conta; quem só usa o VST3 aparece com zero).

- Feito e testado aqui: o site (`distribuir/site/beta/`) e a parte do programa (Options › Beta tester). Ver o LEIA-ME.
- (28/12: a inscrição passou a ser por convite e o Google saiu; ver a secção dos convites, em cima.)
- As inscrições nascem **fechadas** (`aberto` falso): abre-as ele na página dele (Definições › «Inscrições abertas»). **Só depois de a
  1.15 estar publicada**: a página manda colar o código em Options › Beta tester, que só existe a partir dela.
- Publicado e conferido no servidor a 27/12 (03:24 UTC): a página abre, o contador responde (100), os ficheiros internos e os dados
  dão 404, a configuração abre com a chave e mostra `https://tonedraw.com/beta/google.php`. O ambiente «molibdenium» passou a chegar
  ao tonedraw.com (ele autorizou).
- **Medido** (27/12, por o aviso do limitador acender nas capturas com o Tremolo ligado): com a DI e um amp limpo, o Tremolo fica a
  −0,4 a −0,5 dB do som sem pedal em média (a compensação de volume), com os picos até +1,9 dB acima dos do som sem pedal (+1,5 no
  Photocell). É a compensação a fazer o que deve; com um sinal já encostado ao limitador, toca-lhe. Igual na 1.13. Não se mexeu.
- Por ver: o Google verdadeiro, o PHP no servidor (pasta `dados/` com escrita, `mail()`), e o pedido HTTPS do programa em Windows.
- Ele perguntou se dá para ser de graça durante algum tempo e depois deixar de ser: respondi que sim para as versões novas (as já
  publicadas ficam livres, AGPLv3). A página da inscrição diz «free while it is in beta».

## v1.14, lançada a 27/12/2026

- Publicada às 02:20 UTC (n.º 107, commit 90d5936; conferido no `versao.txt` do site). Leva o BACKING TRACKS, as cores B, a bolinha
  verde do afinador e o esquema claro fora das Options.
- O fluxo «Memória» passou no d834618 (27/12, 05:19 UTC), sem fugas: a única queixa era de um teste das backing tracks, corrigido.
- A 1.15 lançou-se a pedido dele («Sim», 27/12): publicada às 16:48 UTC (n.º 108, commit 73a4ee7; conferido no `versao.txt` do site), com a opção Beta tester, o tom das backing tracks e as duas traduções corrigidas.

- Ele escolheu a alternativa **B** das cores («Quero a B») e perguntou «quanto até isto sair para download?»: li como pedido para lançar e
  lancei a 1.14 (BACKING TRACKS + cores B). O esquema claro saiu das Options a pedido dele (27/12/2026, «esquece isso»): não voltar a propor. O Live mode não levou as cores novas.

- **Separador BACKING TRACKS** feito a pedido dele (ver o LEIA-ME). Mandei-lhe a captura. Por ver num PC: ficheiros MP3 e FLAC a sério (os testes
  só leem WAV), arrastar ficheiros para a janela, a caixa de escolher ficheiros, e o som com músicas verdadeiras a 75 % e 50 %.
- **Cores**: ele acha o ecrã «mono», aborrecido e às vezes difícil de ler. Mandei-lhe quatro alternativas (A: o Grafite com letras mais claras e a
  cor da família de cada pedal na tira, no ícone e no contorno; B: os pedais ligados pintados com essa cor; C: azul-escuro com ciano; D: castanho
  com coral). Escolheu a B, que está no código (`Cores::familia`). As primeiras quatro que fiz usavam o modo `blocos` do Live mode e saíam todas iguais e fortes de mais: não lhas mostrei.

## v1.13, lançada a 26/12/2026

- Lançada a pedido dele («Lança.»): o fluxo «Versão» e o site com «New in 1.13».

- 26/12 (tarde): mais três a pedido dele: o teste das gavetas alargado a todas (passaram), o 2.º sino de médios no EQ paramétrico (com a gaveta
  «sem coluna» para os doze botões caberem) e ver o arranque do som ao carregar um modelo.
- Ele disse «sim» a: acertar os picos da Fotocélula, o volume do Slicer e conferir os patches antigos. Feito (ver o LEIA-ME). A comparação
  1.11/1.12 fez-se com uma árvore à parte (`git worktree` no 1319b84) e o `--processa`; deu igual em tudo menos no Slicer (de propósito).
- Disse-lhe «3 a 5 dB» para o ataque do Slicer; a medida certa era +2,7 a +5,4 dB (a primeira referência estava mal). Corrigir se vier a propósito.

## v1.12, lançada a 26/12/2026

- Lançada a pedido dele («podes fazer isso do site e da library sem o pitch»): fluxo «Versão» no `main` (8a056fd) e o site com «New in 1.12»,
  sem a Library e sem o Pitch, capturas novas (as mesmas opções de sempre: `--maquete --nam-exemplos --lingua en --niveis -9 -8 --ambiente grafite`).
- Por afinar com ele: a Fotocélula do Tremolo tem os picos ~3,5 dB acima do Normal com a Profundidade no máximo (o volume médio bate certo); numa
  captura com o sinal de exemplo acendeu o limitador de saída. O Slicer: ele ainda não disse se gosta com o recomeço a cada palhetada.

- 26/12: ele pediu «tudo» menos o Mac («versão mac ainda não»). Feito: o Slicer recomeça a cada palhetada (medido: 4 de 10 ataques da frase dele
  ficavam cortados; agora 10 em 10); as notas da 1.12 no `Novidades.h` e o número 1.12.0 no CMake (sem lançar). Ficaram de fora, ditos a ele: a
  quinta no Octaver (a oitava acima usa o motor do Pitch, que ele rejeitou) e o Phaser de circuito (sem valores medidos: o dafx.de falha no
  proxy e o electrosmash não está na lista de sítios permitidos). Ao lançar falta só: o título do LEIA-ME e do ESTADO, o site (tirar a Library e o
  Pitch, capturas, «New in 1.12») e o fluxo «Versão».

- Segunda leva («Avança com tudo o que sugeriste»): Compressor (razão), Slicer (duração), Octaver/Pitch (mais vozes), EQ gráfico (10 bandas),
  Reverb (dois modos ao mesmo tempo). Feitos: Compressor (razão), Slicer (duração), EQ (10 bandas) e Reverb (dois modos).
- Ele ouviu os áudios do Slicer e do Pitch e disse que «estão uma merda», mesmo refeitos a tempo. **Mandou eliminar o Pitch** (saiu, como o Flanger:
  `pitchDisponivel`) e continuar no resto. O Slicer ficou (não pediu para o tirar), mas não gosta do som dele: não lhe mexer às cegas.
  Ao lançar: tirar o Pitch do site e das capturas. O limpa-ruído do NAM espera por uma gravação dele com 10 s de silêncio.

- Ele mandou «Avança com tudo, pela ordem que propões» (a do `docs/dsp/07-estado-da-arte-2026-12.md`). **Feito: 1. Univibe com o circuito medido; 2. Looper (estéreo, 2 min, Snap to bar, refazer); 3. Delay (tipos Fita, Analógico, Digital e Reverso; 4 s; 1 compasso); 4. Tremolo (Válvulas e Fotocélula) e Slicer (12 padrões); o
  Auto-wah ficou como estava («não está nada mau»); 5. Chorus Analógico; 6. Reverb (Catedral e Cortada); 7a. NAM: «Só as melhores capturas» no menu dos modelos.** Falta: 7b, o limpa-ruído por perfil (estudo). (lista antiga: 4. Tremolo/Auto-wah/Slicer, 5. Chorus BBD, 6. Reverb, 7. NAM. No fim de cada passo: uma linha e um áudio de antes e
  depois (queixou-se de não saber o que se estava a fazer). Só lançar quando ele pedir.
- Pedidos dele pelo meio: **o separador LIBRARY saiu** («depois vemos como armazenar mais do que oito presets») e o afinador de cima ficou só com as setas.
  Ao lançar: o site ainda fala da Library (secção «Find the model, fast» e a imagem `palco-modelos`); trocar.
- Disse-lhe que os NAM também servem para outboard (prés, fita, transformadores), no pedal NAM, em frente ou no loop.

## 24/12/2026: o ecrã de juntar um pedal e a modulação (v1.11, lançada a 24/12/2026)

- **Ecrã de juntar um pedal** (o «+»): escolheu a 4.ª de quatro propostas («Quero esse design»).
- **Chorus largo, Phaser e Univibe em estéreo, e a Cor dos três**: a 1.ª volta (só largura) «não estava nadinha de especial»; a Cor veio depois. Mandou lançar e
  «depois vamos ouvir, medir e gravar o que for preciso»: **por ouvir e afinar com ele**, com guitarra.

## 24/12/2026: o TAP em todos os efeitos (v1.10, lançada a 24/12/2026)

- TAP em todos os efeitos com tempo, «Livre» → «Do TAP / From tap», e as mesmas divisões em todos (24/12, pedidos dele). **Por ouvir** com guitarra.
- Chorus mais largo: ele mandou parar a meio (24/12) para fazer o TAP. Não há código; retomar só se ele disser.

## 24/12/2026: YouTube com repetição, medidores e afinador (v1.09, lançada a 24/12/2026)

- YouTube: repetir um bocado (A–B) e velocidade no misturador (24/12). **Por ver no PC dele**, num vídeo verdadeiro. Mudar o tom só com ficheiros (falado, por decidir).
- Medidores IN e OUT com a zona certa (−12 a −6 dB) marcada (24/12).
- Falado e por fazer: Chorus (Sync e modo mais largo); Phaser e Univibe em estéreo; comparar os reverbs.
- Afinador com setas no lugar de «aperta»/«alivia» (24/12).

## 24/12/2026: YouTube e os pedais melhorados (v1.08, lançada a 24/12/2026)

- **YouTube (23/12, «avança assim»)**: separador e misturador feitos. **Confirmado por ele no PC a 24/12: «o YouTube funciona bem».** Por ver:
  a página num plugin. Combinado: primeiro uma versão de experiência só para ele, sem lançar.
  Passo seguinte falado: tocar ficheiros MP3/WAV pelo motor do Tonedraw (repetir um bocado, abrandar, mudar o tom).
- Auto-wah a aprender a força da guitarra (23/12, «melhora outro pedal»): por ouvir. O Synth (Dente de serra e Pad) também foi refeito: por ouvir. O Gate não corta nada da DI dele: está bem. O Slicer recomeça ao tocar e prende-se ao compasso da DAW e do metrónomo: por ver numa DAW.
- Pitch: acordes menores limpos (24/12, `VozDoAcorde` em `Oitava.*`): por ouvir com guitarra. A seguir, por esta ordem, falado com ele: Chorus (Sync e um modo mais
  largo), Phaser e Univibe em estéreo, comparar os reverbs.
- Phaser e Univibe com Sincronia (23/12, «melhora outro pedal»): por ouvir.
- **O Octaver não leva acordes na oitava abaixo**: o utilizador disse-o na v0.32 («não quero acordes no Octaver»). Voltou a tentar-se a 23/12 e desfez-se.
- Pitch e oitava acima do Octaver refeitos para acordes (23/12, «melhora outro pedal»): por ouvir com guitarra. Octaver (abaixo) e Delay medidos com a DI
  dele: estão bem.
- Também: Shimmer refeito, Tremolo sem baixar o som, botões do Arpejador à vista e o volume dos patches medido com uma DI dele. Ele pediu o
  lançamento a 24/12 («quando acabares o que estás a fazer, lança nova versão»), ainda sem ter ouvido os pedais com guitarra.
- Sons do site: aprovados por ele a 23/12 (4 mp3 feitos com a DI dele, com autorização); estão na secção «Hear it» do site desde a 1.08 (`distribuir/site/assets/sons`).
- Também: a marca de alterações por gravar no quadrado do patch (`FilaPatches::Marca`, `regravaPatch`/`desfazRegravacao`; `isPresetModified` passou a
  contar os modelos, as IR, a ordem e os botões dos outros canais) e o quadrado certo aceso ao chamar por MIDI.
- Envios (`versao.yml`, `site.yml`): se o FTP não responder, o trabalho seguinte tenta noutra máquina do GitHub, até três
  (`OUTRA_MAQUINA` no `ftp-comum.sh`; testado com o `testa-envio.py`).

- LEIA-ME, «Novidades da v1.08». **Por ouvir num PC** com guitarra: todos os pedais mexidos.
- Os botões escondidos do Reverb, do Tremolo e do Boost já estão na gaveta (pedido do utilizador).
- Do Overdrive continuam fora da gaveta os ajustes finos (Médios, Aperto, 2.º andar, Alimentação...), que as Receitas usam.

## 23/12/2026: volume dos patches, lista das IR e nome do patch (v1.07, lançada a 23/12/2026)

- Pedidos pelo utilizador e feitos (LEIA-ME, «Novidades da v1.07»).
- **Por ver num PC**: medir os patches dele com os modelos verdadeiros, enquanto toca.
- Ideias que ficaram: os modelos do mesmo amp numa linha só (ver em cima).

## 23/12/2026: pedal NAM e Overdrive arrumado (v1.06, lançada a 23/12/2026)

- Feito e testado em Linux (LEIA-ME, «Novidades da v1.06»). **Por ver num PC**: um patch dele com a captura
  a abrir no pedal novo, e os dois pedais juntos num PC de palco (gasta mais CPU).
- O envio da v1.05 falhou à primeira: o FTP não respondeu a essa máquina do GitHub durante 5 minutos, e as repetições (na mesma máquina)
  não chegaram. Repetir o trabalho (outra máquina) passou logo.

## 23/12/2026: v1.05 (lançada a 23/12/2026)

- Patches imediatos, Output separado do Master, coluna que se desliga sozinha, lista dos NAM limpa, captura do Overdrive na mesma
  lista, menus redesenhados, esquema claro com mais contraste, nomes sem marcas dentro do programa (LEIA-ME, «Novidades da v1.05»).
- **Cores**: pediu 4 esquemas novos (Azul-noite, Nogueira, Petróleo, Ameixa) e nenhum lhe agradou: **a cor atual fica**. O que queria
  era que os pedais se notassem mais, ligados e desligados (feito, com a tira vermelha de sempre). Não voltar a propor esquemas.
- **Por ver num PC**: os menus novos, a troca de patches a tocar, e as cores do esquema claro num ecrã a sério.

## 22/12/2026: segurança em palco (v1.05)

- Pedido do utilizador («Avança com tudo o que puderes»). Placa que se desliga e volta, MIDI que volta, estado guardado a tocar, loop
  que fica (LEIA-ME, v1.05). Tudo em `Source/GuardaPalco.*`; a janela (`BactoneEditor::preparaGuarda`) só no programa.
- Testado com placas falsas (`Testes/TesteGuarda.h`) e, em Linux, com o programa verdadeiro morto a meio (`kill -9`) e reaberto.
  **Por ver num PC**: tirar o cabo USB a tocar, em ASIO e em Windows Audio; alguns controladores ASIO podem mostrar uma janela deles
  quando se tenta abrir a placa sem cabo.
- O guião para uma sessão de gravação (20 trechos, 16 min) está numa página privada do claude.ai, com a lista do que ver no PC.

## 22/12/2026: envios por FTP que se repetem

- O servidor do tonedraw.com às vezes não responde e o lançamento ficava a meio. `distribuir/ftp-comum.sh` (usado pelo
  `publicar-zips.sh` e pelo `publicar-site.sh`) repete cada passo até 5 vezes, com pausas de 15 a 120 s, só quando a falha é da
  ligação (password errada para logo). `python3 distribuir/testa-envio.py` testa-o com um servidor local que falha de propósito.
  Com o servidor verdadeiro experimenta-se no próximo envio.

## 22/12/2026: coluna em cima, ao lado do amp (v1.04, lançada a 22/12/2026)

- Escolhida entre 4 simulações (a 4, com a coluna maior). `CartaoColuna` ao lado do amp; o `PainelColuna` (`caixa`) passou a abrir na
  gaveta (`abreColuna`, `mostraGaveta`; `abrePropriedades` fecha-o sempre). **Por ver num PC** com ecrã tátil.
- As imagens do site (`distribuir/site/assets/palco-*.webp`) fazem-se com `--maquete --nam-exemplos --lingua en`; trocadas na v1.04.

## 22/12/2026: modelos NAM mais leves (v1.04, lançada a 22/12/2026)

- `Source/NamWaveNetRapido.cpp` substitui o `a2_fast.cpp` do NAM nos dois motores (inclui-o e responde por ele em `is_a2_shape` e
  `create_a2_fast_config`, por isso não se mexe no código descarregado). Ao mudar a versão do NAM, confirmar que estas duas funções
  continuam iguais. `tonedraw::namDeOrigem` volta ao código de origem, só para os testes (`Testes/TesteNamRapido.h`).
- Os números (Linux e Windows) estão no LEIA-ME; os do Windows leem-se também no registo da execução. **Por ver num PC sem AVX2** (o de palco): quanto desce o CPU no rodapé e se o automático fica no Full.
- Se o motor voltar a ficar mais leve, subir `versaoDoMotorNam` (PluginProcessor.h).

## 22/12/2026: folha de audição

- Feita com a DI que o utilizador mandou a 18/12 (trecho de 6,9 a 17,6 s; está só na sessão da nuvem): 105 sons, numa página
  privada no claude.ai. **À espera das notas dele** (Bom / Acertar / Tirar).
- O Phaser baixava o volume ~4 dB: acertado a 22/12, a pedido dele (`fx::Phaser::ganho`, com teste). **Por ouvir num PC.**

## 22/12/2026: volume igual entre amps e trocas sem estalos (v1.03, no ar a 22/12/2026)

- Pedido do utilizador («Avança com 1 e 2»). O que mudou está no LEIA-ME. **Por ouvir num PC**: os volumes ao trocar de amp e de IR, e as
  trocas a tocar.
- O nível da guitarra de medida (-27,4 dB) escolheu-se com a DI dele e com a dos testes; a primeira tentativa, afinada só para um trecho,
  era pior nas partes suaves. Ao mudar a medida, subir `versaoDasMedidas` (NamModel.cpp).
- O amp mais fora do grupo continua a ser o German Modern Clean (-3 dB): é todo limpo e tem os médios cavados.
- `fx::SemSalto` (Pedais.h) tapa os saltos das trocas que não se podem cruzar. O Fuzz (fora desde a v0.49) ainda estala na Qualidade.
- Por fazer, depois das notas dele da folha: o volume dos pedais (Fuzz +3 dB, capturas +2 a +4, Tremolo -2).

## 21/12/2026: ensaio de concerto e automático que aprende (v1.03, no ar a 22/12/2026)

- `Testes/TesteConcerto.h`: 2 h seguidas sem falhas em Linux (3000 ações, 310 patches, memória 48 → 50 MB). Pior bloco ~30 % do tempo.
- `aprendidoSessoes`/`aprendidoNesta` em `BactoneProcessor` (`verificaCarga`, `setNamQualityFile`, `gravaQualidade`).
- O gate e o YIN não valem a pena otimizar: o programa sem modelos gasta 0,4 % de um núcleo; um A2 Full gasta 6 % a 1x (12 % a 2x).

## 21/12/2026: modelos por omissão, nomes sem marcas, painel do Overdrive (v1.02, lançada a 21/12/2026)

- Pedidos do utilizador («1 e 2», e «Faz mais tudo o que puderes» às cinco propostas sem guitarra).
- **Modelo por omissão em cada canal**: escolhidos sem os ouvir (Two Rock All 5s, Jubilee, Powerball II com coluna): **ouvir
  num PC** e trocar em `biblioteca::modeloPorOmissao` se não servirem.
- **Nomes sem marcas** nos 74 tones NAM e nos 7 de IR (`neutro` e `tirar` em `modelos-livres.json`); o `.nomes-de-origem` faz-se
  na «Versão». As IR também mudam de nome (`biblioteca::nomeParaMostrar`).
- **Overdrive, painel inteiro**: Modo, Modo 2 e Díodos em menus; esbatido o que não muda o som nesse modo
  (`BactoneProcessor::odSemEfeito`, conferido botão a botão pelo `BactoneTeste --od-painel`).
- **Captura do Overdrive em Lite**: num A2 segue a escolha Full / Lite dos canais e o automático conta-a. Medido em Linux
  (`--custo-dois`, % de um núcleo, bloco de 128): amp + captura em Full 12,4; em Lite 3,9; só o amp 6,4 e 2,1. **Por medir no
  PC de palco** (N5095, sem AVX2).
- **BIBLIOTECA em janela pequena**: nomes compridos em duas linhas.

## 21/12/2026: separadores RIG / BIBLIOTECA, medidores ao alto, mudar o nome dos NAM (v1.01, lançada a 21/12/2026)

- Pedidos do utilizador, depois de uma simulação aprovada: o painel do lado passou a página do separador BIBLIOTECA
  (`PainelLado::pagina`, filtros, colunas); medidores IN/OUT ao alto nas bordas (`MedidorVertical`); «Mudar o nome» dos
  NAM no `.nomes` da biblioteca (`biblioteca::escolheNome`). Saiu o botão Combo. Ele recusou um sistema de 4 separadores.
- O `ladoRecolhido` do Palco.json ficou sem uso. **Por ver num PC** (o aspeto e o toque longo no ecrã tátil).

## 21/12/2026: filtros por botão na lista dos NAM (v1.0, lançada a 21/12/2026)

- Pedido do utilizador: CLEAN, CRUNCH, LEAD e PEDAIS por cima da lista (`NamPanel::setFilter`, `biblioteca::ePedal`); abre no
  filtro do canal. Categorias com os nomes dos canais; etiquetas do Tone3000 no `tone_type` contam. **Por ver num PC.**

## 21/12/2026: sem a API do Tone3000 (v1.0, lançada a 21/12/2026)

- Pedido do utilizador: vender sem acordo comercial com o Tone3000 → saiu a integração (Source/Tone3000*, testes, a chave
  publicável no CMake); os menus abrem tone3000.com no browser. Os modelos do instalador passam a vir da cópia no site
  (`Tonedraw-Modelos-Livres.zip`, 111 MB, posta lá a 21/12/2026; o modo `--api` e o fluxo que a fez já saíram). O utilizador
  pode apagar o secret `TONE3000_KEY` e a chave no tone3000.com.

## 21/12/2026: modelos NAM livres no instalador (v0.99, lançada a 21/12/2026)

- Pedido do utilizador: «abrir o programa e já ter NAM». Ele escolheu todos os tones do Tone3000 com licença CC0/CC-BY
  (procurados no sitemap inteiro, 11 917 tones: 82, menos um com arquitetura «custom»), só NAM2. Lista em
  `distribuir/modelos-livres.json`; o fluxo «Versão» descarrega-os (`modelos-livres.py`, secret `TONE3000_KEY`) para o
  `Tonedraw-Setup.exe` (o zip da atualização fica sem eles); o programa copia-os uma vez para a biblioteca
  (`biblioteca::juntaModelosDeOrigem`). Os 655 ficheiros conferidos com `BactoneTeste --le-nam`.
- Nomes de marcas nos modelos: ficam no programa, nunca no site.

## 20/12/2026: medidor «CPU» passou a «DSP» (v0.99, lançada a 21/12/2026)

- Queixa do utilizador: o medidor dava ~38 % com o Gestor de Tarefas a 6 %. Não estava errado: é a carga do áudio (o tempo de cada
  bloco gasto a processar, o pior do último meio segundo, numa só thread), não a média dos núcleos. Mudou só o nome para «DSP», com a
  explicação ao passar o rato (`StageView::getTooltip`); ele escolheu não passar a mostrar a média.

## 20/12/2026: Flanger tirado (v0.99, lançada a 21/12/2026)

- Pedido do utilizador: «remove o flanger do software, não quero esse efeito». Escondido como o Fuzz (`flangerDisponivel = false`
  em `PluginProcessor.h`; `pedalDisponivel`, `pedaisDasFilas`). Os testes ligam-no no `main` e o `testeSemFlanger` vê-o fora.
  Ao lançar: tirar o «flanger» da lista dos pedais do site (`distribuir/site/index.html`, «Five in the loop»).
- Computador do utilizador para tocar ao vivo: Intel N5095 (Jasper Lake, 4 núcleos, sem AVX/AVX2), 16 GB, ecrã tátil.
  O motor NAM corre lá sem AVX2 (a DLL AVX2 não serve): usar modelos NAM «Lite»/«Feather». Medir lá quando houver como.

## 20/12/2026: Compressor com Filtro, Auto-wah com LFO e rapidez (v0.98, lançada a 20/12/2026)

- Feito: `comp_filtro` (passa-alto no detetor do `fx::Compressor`) e `awah_controlo` (Palhetada ou LFO a tempo, do
  `fx::AutoWah`, `autoWahHz`; sem velocidade livre: com mais um botão o painel não cabia a 1100 × 700). Testes novos em `TestePedaisNovos.h`. **Por ouvir num PC com guitarra.**
- Rapidez: `rawParam` (tabela pelo endereço do nome, sem trancas nem reservas) e o YIN com 8 somas parciais (SIMD). Sem pedais
  52 → 32 µs por bloco de 256, Octaver 146 → 91 µs. Ver com o `BactoneTeste --perfil id=valor …` (e o callgrind). O que sobra
  de pesado: o YIN, o `NoiseGate::detect` (~300 instruções por amostra, ligado de origem) e o `NaturalOctave::melhorSalto`.

## 20/12/2026: Tremolo com Modo (v0.97, lançada a 20/12/2026)

- Feito: `trem_modo` Normal / Panorâmico / Harmónico (`fx::Tremolo`, `Pedais.cpp`); o Panorâmico liga o estéreo do processador.
  Teste novo em `TestePedaisNovos.h`. **Por ouvir num PC com guitarra.**

## 19/12/2026: Pitch com 2.ª voz (v0.96, lançada a 20/12/2026; o Modo do Tremolo fica para a 0.97)

- Feito: `pitch_v2` e `pitch_semi2` (harmonizador; `PitchShifter::segundaVoz`, segundo `NaturalOctave` que só corre com a 2.ª voz ligada).
  Testes novos em `TestePedaisNovos.h`. Entrada «0.96» em `Novidades.h` e site só ao lançar. **Por ouvir num PC com guitarra** (o monofónico
  é pensado para notas soltas; acordes sempre foram o ponto fraco do Pitch).
- Correção ao gráfico dos pedais enviado ao utilizador: o Compressor **já tem** medidor de redução (no pedal desenhado) e o Pitch **já estava** medido
  (impureza −51 a −55 dB, notas certas ao cêntimo); as «faltas» que lá escrevi estavam erradas.
- Univibe: `Univibe::Lampada` (filamento que aquece 10 ms / arrefece 30 ms, luz = T², LDR 4 ms / 30 ms) no lugar da curva `lampShape`;
  sensibilidade própria em cada fase. ±1 oitava a 1 Hz, 0,64 a 10 Hz. Muda o som dos presets com Univibe: **por ouvir num PC**.

## 18/12/2026: Boost com anti-aliasing de 2.ª ordem (v0.95)

- **Regra nova do utilizador (18/12/2026)**: ao acabar um trabalho, fazer commit, push, PR e juntar ao `main` quando o Windows
  passar, mas **não lançar a «Versão» nem mexer no site**: só avisar. Juntar várias mudanças por versão; lançar quando ele pedir.
  A 0.95 (Boost, Plate, Shimmer, Largura, Graves) foi lançada a pedido do utilizador a 19/12/2026.
- Feito: a saturação do topo do Boost (acima de 12 dB) passou do ADAA de 1.ª para o de 2.ª ordem (`adaa::SecondOrder`,
  `boostResiduoAntiderivada2` com o dilogaritmo) e o Boost tem 1 amostra de atraso fixa (`boostAtraso`; não reportada à latência).
  Aliasing a 24 dB, 1,2 / 3 / 4,5 kHz: −61 / −79 / −50 dB (antes −56 / −69 / −38). Teste novo em `Teste.cpp`. Em vez do 4x
  proposto (o 4x traz atraso do filtro e mudava a latência com o nível do Boost).
- **Reverb Plate e Shimmer** (novos modos 4 e 5 em `Source/Reverb.*`, na lista `reverb_mode`): Plate = tanque de Dattorro
  (`tanque`, `coeficientesPlate`), Shimmer = Hall + transpositor de oitava na realimentação (`shimmerRealim` 0,40: a cauda fica com o
  880 Hz +8 dB acima do 440 Hz num 440 curto; baixar se for demais **de ouvido**). Testes novos em `Teste.cpp` (secção 1d). Por ver
  num PC com guitarra: o som de cada um e o Shimmer (a cauda a subir).
- **Reverb `reverb_width`** (Largura) e **Boost `boost_graves`** (Graves, `fx::Prateleira` com `grave`): feitos, com testes. Os parâmetros antigos
  do reverb (`reverb_damp`, `reverb_shimmer`, `reverb_type`) ficaram: os presets antigos usam-nos para converter (PresetManager).
- **Presets de fábrica tirados (19/12/2026, pedido do utilizador: «elimina os presets… só os dos botões»)**: `PresetManager::retiraFabrica()`
  (no editor) apaga os intactos e os ficheiros `.fabrica*`; `factoryNames()` vazio; `escreveFabricaAntiga()` só para testes/capturas
  (simula uma pasta antiga). Não voltar a propor presets de fábrica.
- **Slicer (19/12/2026, por lançar)**: `slicer_forma` (Corte/Decaimento/Crescendo) e `slicer_estereo`; o acerto de volume passou a ter
  chão 0,08 e teto 3,2 (o Corte não chega lá: igual). **Por ouvir num PC**: as formas a tempo e o Estéreo em auscultadores.
- **Phaser (19/12/2026, por lançar)**: `phaser_andares` (4/6/8/12) e `phaser_centro` (200–2000 Hz); os andares a mais só correm
  quando estão escolhidos (ou numa passagem de 30 ms). **Por ouvir num PC**: os 8 e 12 andares com Ressonância alta.
- **Loop antes da coluna feito (19/12/2026, por lançar)**: `loop_antes_cab` (painel do amp). A coluna corre em duas vias (Convolution
  preparada com 2 canais: o JUCE dá a mesma IR mono às duas); o lado só passa por ela enquanto há lado ou a cauda soa (`ladoResta`,
  2,1 s); trocar de sítio cala o loop (`ordemGanho[1]`) mais 40 ms (`loopTrocaEspera`: a memória do chorus/flanger). O Master passa a
  apanhar também o lado. **Por ouvir num PC**: o chorus e o tremolo antes da coluna, e o drive/compressor postos no loop.
- «Boost agudos 24» no `--aliasing` mede o limitador da saída (o shelf de agudos sobe o nível), não o Boost.
- **Por ver num PC**: o som do Boost a fundo com guitarra (devia soar igual).

## 18/12/2026: v0.94 (Tone3000 de pedais e díodos em Captura)

- Feito: «Procurar pedais no Tone3000» + «Usar no Overdrive» (`Fluxo::escolherPedal`, `onUsarPedal`), díodos escondidos no modo
  Captura (`seletor2Oculto`), entrada «0.94» em `Source/Novidades.h`. O Modo do painel inteiro ficou de fora (já não se abre).
- **Por ver num PC**: o fluxo do Tone3000 de pedais com uma conta verdadeira (o catálogo com `gears=pedal` nunca foi aberto no
  browser; só o endereço está testado).

## 18/12/2026: v0.93 lançada

- **Regra do utilizador**: cada versão mostra as suas novidades na primeira vez que o programa arranca depois de
  atualizar. A janela lê `Source/Novidades.h`: **cada versão nova junta aí a sua entrada** (pt e en), no topo.
- Live mode: desligados todos em cinzento, nomes maiores (escolha do utilizador entre 4 propostas). Pedal desenhado do
  Overdrive com seletores para os 16 modos e 8 díodos (menu por grupos ao tocar no nome).
- **Por ver num PC**: a janela das novidades a aparecer ao atualizar, o seletor do pedal desenhado com o rato e o dedo.
- **Não propor cabos nem setas a desenhar no Palco** (pedido do utilizador, 18/12/2026, depois de ver maquetes). O sinal real é
  frente → amp → coluna (IR) → pedais do loop → looper; o loop não volta ao amp (o NAM não se parte).
- Combinado: quando o trabalho for no som, perguntar ao utilizador se convém mudar para o Opus.

## 18/12/2026: v0.92 lançada, a captura NAM no Overdrive (F5)

- Modo «Captura NAM» (o 16.º, só no parâmetro: `numVoicesParam`; os circuitos e as tabelas ficam nos 15), botão
  CAPTURA ▾ na gaveta (pedais da biblioteca ou um .nam), `CapturaPedal` no processador (troca sem trincos, crossfade),
  preset `odCaptura`, testes em `Testes/TesteCaptura.h`. O utilizador pediu-a depois de hesitar (escolheu «Sim»).
- **Por ver num PC**: o som com uma captura de pedal verdadeira, o CPU com dois modelos NAM, o menu e o diálogo do
  ficheiro.
- PR 136 junto; «Versão» 0.92 lançada; site atualizado para a 0.92. O teste do CPU do Overdrive passou a
  ficar com a menor de três medidas (a máquina do GitHub dava saltos).

## 18/12/2026: v0.91 lançada, o overdrive (parte 4, fases 2, 3 e 4)

- 15 modos (D1–D5, M4–M7), os blocos B1–B9, receitas, luz de corte e ruído, dois andares, solo e igualar volume. Ver o
  LEIA-ME (v0.91) e a proposta («Fases 2, 3 e 4»). Bancada: `docs/dsp/bancada-overdrive/` (`ref_dist.py`,
  `compara_dist.py`, `alias.py`, `nivel_dist.py`, que precisa de uma DI: a do utilizador não está no git).
- **Por ver num PC**: o som dos modos novos com guitarra, o LED de corte a mexer, o menu dos modos, o CPU no Windows
  (na Normal os modos novos gastam até ~390 us por bloco de 256 em Linux e ~470 no Windows do GitHub: o teste
  mede-os em relação aos modos antigos, até 3,5x, com teto de 800 us).
- PR 134 junto; «Versão» 0.91 lançada; site atualizado para a 0.91.

## 18/12/2026: v0.89 e v0.90 lançadas (partes 1, 2 e 3); a seguir o overdrive (parte 4)

- **v0.89** (PR 128 e 130, aprovada pelo utilizador): os **ecrãs inteiros no Grafite** (peças comuns em
  `stage::grafite`: `titulo`, `botao`, `linhaEscolhida`, `escreve`) e o **esquema claro** (ambiente `claro`; Opções ›
  Esquema de cores; chave `esquema` no Palco.json). Capturas: https://claude.ai/artifact/Tj7P9LRYSUnfJR3ydMmk2L.
- **v0.90** (PR 131, aprovada): o **Live mode D5** = ambiente `palco` (preto, acento branco, pedais `blocos`: bloco cheio
  na cor da categoria quando ligado, contorno quando desligado, `PedalPill::corDaCategoria`; canal do amp grande; número
  do patch grande). Só muda o aspeto enquanto dura: nada se grava. `--live` no `BactoneTeste`. Capturas:
  https://claude.ai/artifact/AGsJe9xDL5S8kurFwtHx4r.
- As duas estão em tonedraw.com/download e no site.
- Por ver no Windows: as letras e o aspeto no ecrã verdadeiro, o claro e o Live mode (as capturas são de Linux).
- **A seguir: parte 4, o overdrive** (fases 2–4 da proposta; sai sem esperar pelo OK, medido nos testes).

## 16/12/2026: v0.88, aspeto novo «Grafite com cores» (com o overdrive na mesma versão)

- **Lançada a 17/12/2026**: a «Versão» (execução 50041931677) pôs os zips em /download/ e o site (PR 127) tem as
  novidades da 0.88 e capturas novas.
- Feito a partir da maquete `docs/ui/estudo-aspeto-2026-12/maquetes/final.html` (o que ficou onde: secção «Passado ao
  programa» do LEIA-ME do estudo). Grafite com o fundo liso (a madeira e o Carvão saíram do `Palco.json`), Rajdhani,
  nomes como numa frase (`misto()`), pedais com ícone (`Source/Icones.cpp`) e tira vermelha, botão de aparelho de
  origem, **Opções › Botões rotativos** (aparelho ou anel com número; `botao` no `Palco.json`), amp com a lista dos
  canais e a caixa do modelo, coluna em lista, patch ativo como um LED, painel do lado como na maquete (fechado: 52 px,
  separadores ao alto, nome do preset). O Corte de agudos e o Brilho do overdrive passaram para a gaveta.
- Captura no estado da maquete: `--maquete` (ver o LEIA-ME). Testes novos: «aspeto (v0.88)» (frases, tira, ícones, LED,
  painel fechado) e a escolha do botão nas Opções; os que contavam com o Carvão, a madeira e o ponteiro mudaram.
- **Por ver num PC (nada foi visto em Windows)**: as letras e os ícones a outra escala do ecrã (só capturas em Linux,
  com DejaVu em vez de Impact/Consolas nalguns sítios); o toque nos separadores ao alto do painel fechado; o anel com
  número nos botões pequenos.
- **Por fazer** (versões seguintes): o Live mode novo (D5) e o esquema claro (D4); os ecrãs inteiros (listas NAM/IR,
  afinador, Tone3000) ainda com o aspeto de antes (Fase 2 do plano do estudo).

## 16/12/2026: v0.88 (Overdrive, Fase 1: motor de circuito)

- **A versão ainda não foi lançada** (pedido do utilizador, 16/12): a 0.88 sai uma só vez, com o overdrive e o aspeto
  novo (Grafite com cores), depois de ele ver capturas do programa ao lado da maquete. O site só muda no lançamento.
- Respostas do utilizador à proposta (entrevista): o Clássico fiel **substitui** o de hoje; primeiro a **Fase 1** (motor,
  Clássico, Apertado, Transparente, Corte de agudos e Brilho, teto de ruído); a distorção virá **no mesmo pedal**; **nível
  real desde já**; o Transparente fiel também substitui; o Clássico usa o nível real.
- `Source/Circuito.h` (novo): motor nodal (método DK, escrito dos artigos), sem reservar memória; `Rede` (peças),
  `Sistema` (matrizes), `Andar<Curva>` (o passo, com a média por antiderivada). Uma peça não linear por sistema.
- `fx::Overdrive`: `redesClassico` / `redesTransparente` (as peças e os valores), `stageCircuito`, `montaCircuito`;
  `modoCircuito(voz)`; `Extras::voltsFS` (do `interfaceDbu` do processador, sempre: calibrado ou os 12 dBu de origem),
  `corteAgudosHz`, `brilho`. Voz nova `apertado` = 5 (no fim: os presets antigos ficam). Parâmetros novos no fim da lista:
  `od_hicut`, `od_bright`. Tabelas do Nível novas (`compClassicoDb`, `compApertadoDb`, `compTransparenteDb`).
- O laço do Clássico leva 51 pF + 8 pF (os dois díodos) + 11 pF (a largura de banda de 3 MHz do amp. op.): sem eles ficava
  1,5 dB mais brilhante do que a referência aos 6 kHz com o Drive no máximo.
- Testes novos (`testaOverdriveCircuitos`, no `--overdrive`): motor (RC, inversor, rede sem solução), resposta contra o
  ngspice (15 pontos x 6 frequências, ±1 dB), THD (±2 dB), Apertado contra Clássico, nível real, **teto de ruído por voz e
  Drive** (ponderação A; medido + 1,5 dB), Corte de agudos, Brilho, estalos e ruído de 8 V com tudo a mexer. As tabelas de
  referência vêm de `docs/dsp/bancada-overdrive/tabelas.py`; as do Nível de `nivel.py`.
- Testes de antes que mudaram de critério (o som mudou de propósito): harmónicos pares do Transparente, Corte duro contra
  Clássico (agora com uma nota forte), «limpar com o volume da guitarra» (os modos de circuito têm o seu), 6 vozes.
- **Por ouvir num PC (nada foi ouvido)**: os três modos com guitarra; o volume com o Nível a 5 contra a DI de referência
  (aqui só a guitarra sintética: +0,9 dB em todos os pontos); o Clássico com o nível real soa mais limpo a tocar forte do
  que o de antes (com 12 dBu a guitarra sintética chega a 1,9 V e o limpo passa por cima do corte): se for limpo de mais,
  calibrar a entrada ou decidir outra referência de volts; os 18 V quase não se ouvem nestes modos; os presets que usam o
  Clássico ou o Transparente soam diferente.
- Medido com a guitarra sintética contra o ngspice: Clássico (pedal inteiro, `compara.py`) -41 a -48 dB de erro (era -7 dB).
- Limites: a referência é uma simulação com os valores publicados (não um pedal medido); o Transparente só foi comparado
  pelo protótipo em Python (igual ao pedal à mesma taxa): -30 a -42 dB, e -21 dB com o Ganho no máximo e a guitarra
  forte; o Graves do Transparente é nosso (antes do circuito).
- **A seguir** (proposta, Fase 2): modos de distorção no mesmo pedal (D1–D5) e opções por bloco.

## 16/12/2026: Overdrive, pesquisa, medições e proposta (sem versão nova)

- Pedido: «desenvolve o pedal de overdrive… procura info em todo o lado e propõe», com mais funcionalidades, um modo de
  distorção, vários modos e opções de tudo, e pouco ruído. Nesta parte nada mudou no programa (a Fase 1 é a v0.88).
- Documento: `docs/dsp/06-overdrive-proposta.md`. Página com os gráficos: https://claude.ai/artifact/SZMhvteWvuGsq9FKXbspjJ
  (ficheiro `docs/dsp/bancada-overdrive/proposta.html`).
- Bancada nova em `docs/dsp/bancada-overdrive/` (só Linux; ler o LEIA-ME de lá): o `fx::Overdrive` sozinho contra um
  circuito de referência no ngspice, e um protótipo do motor proposto (`proto.py`).
- Medido (Clássico, Drive 5, Tom 5): o corte dos díodos está certo (THD a menos de 1 dB do circuito); o Tom genérico deixa
  o pedal 5 a 6 dB mais brilhante acima de 2,5 kHz e 2 a 3 dB mais magro abaixo de 400 Hz. Erro contra o circuito com a
  guitarra: -7 dB hoje, -46 dB só com o andar de tom do circuito, -36 dB no Drive 10 com o laço resolvido como circuito.
  Ruído: o Clássico levanta 2 a 4 dB mais chiado do que o circuito; o germânio levanta muito menos do que o silício.
- Proposta (códigos): motor O1–O4; overdrive M1–M7; distorção D1–D5; opções por bloco B1–B9; funcionalidades F1–F6;
  ruído R1–R5 (sem gate dentro do pedal: regra de patentes do gate). Fases 1 a 4 no documento.
- Perguntas ao utilizador: respondidas no mesmo dia (ver a v0.88, em cima).
- Limites: a referência é uma simulação com os valores publicados (não um pedal medido); nada ouvido; só a família dos
  médios foi simulada (os valores das outras confirmam-se nos esquemas antes de modelar); dafx.de não abriu.

## 16/12/2026: estudo do aspeto (sem versão nova)

- Relatório em PDF entregue ao utilizador (29 páginas: auditoria da v0.87 com medições, mercado, fóruns, seis direções de
  redesign com maquete, comparação e plano). O PDF não está no git; o resumo, as medições e as maquetes estão em
  `docs/ui/estudo-aspeto-2026-12/` (ler o LEIA-ME de lá antes de mexer no aspeto).
- Direções: D1 Grafite, D2 Vidro 2.0, D3 Bancada, D4 Instrumento, D5 Palco, D6 Desenho (+ D6b, D6i, D1c). Recomendação: D6
  com a disciplina do D1. A Fase 0 (cores, tamanhos e raios num só sítio, letra mínima de 11 px) serve a qualquer uma.
- **Para o utilizador ver as propostas: https://claude.ai/artifact/7rpuvp9M7h9MyB13d849SQ** (página simples, um botão por
  - 16/12: saíram o Desenho e as variações; principal = Grafite com cores com 4 tipos de botão rotativo (A–D) na página; Vidro 2.0 = alternativa; Live mode e esquema claro ficam. Depois: ficam só dois botões, selecionáveis (anel com número e botão de aparelho); patch ativo quase branco, com brilho de LED.
  - **Decidido para o programa (entrevista, 16/12)**: Grafite com cores, **fundo liso** (sai a madeira), **letra Rajdhani** (fica a de hoje), **tira vermelha grossa** nos pedais ligados (fica a de hoje), **botão de aparelho de origem** (anel com número à escolha nas Definições), patch ativo claro como LED, painel lateral abre como ficou. Maquete: `maquetes/final.html` (`var.py`). Live mode e esquema claro na versão a seguir. **Passar ao programa depois do overdrive** (outra conversa), numa só versão.
  proposta, «Comparar com hoje» no mesmo sítio). A tela de design (https://claude.ai/artifact/EtfNUVSctC4hQHoDWg7S6F, nove
  molduras feitas com o `maquetes/tela.js`) confundiu-o («não estou a perceber nada»): para lhe mostrar opções, usar
  páginas com botões, não telas.
- **À espera do utilizador**: a direção (ou mistura), só escuro ou também claro, e se a Fase 0 avança já.
- O amp em vidro ficou parado (oito cores, A–H, nenhuma escolhida): o estudo conclui que o amp precisa de forma e
  hierarquia, não de cor. O código de ensaio não foi para o git.
- Limites do estudo: a pesquisa só chegou aos excertos dos resultados (sem abrir páginas); nada visto em Windows nem em palco.

## 15/12/2026: v0.87 (pedais «Vidro escuro»)

- `PedalPill::paint`: proposta 5 das 6 (https://claude.ai/artifact/CK8kgh2izpun248tawP8ta; pré-visualização com
  capturas: https://claude.ai/artifact/LvZNcwFnxUg4QzPLm48dk6). Capturas: `--todos-ligados`.
- **A seguir**: o amp no mesmo estilo ficou parado; ver o estudo do aspeto de 16/12/2026, em cima.

## 15/12/2026: v0.86 (reverb R1–R4)

- `fx::ReverbAlgoritmico`: modo Mola (`modoMola`, struct `Mola`: 64 passa-tudos de 1.ª ordem numa linha, `coeficientesMola`;
  volume medido contra o Hall, `ganhoMola` e `molaVolTensao`), prateleira dos graves (200 Hz, `razaoGraves`), entrada estéreo
  (linhas pares pela esquerda, ímpares pela direita; com mono fica igual).
- Parâmetros novos no fim: `reverb_tom`, `reverb_duck`, `reverb_tensao`; `reverb_mode` ganhou «Mola».
- **Por ver num PC**: a Mola com guitarra (o «boing» e o volume); o Ducking a tocar.
- **Propostas à espera**: R5 Plate, R6 Shimmer.

## 15/12/2026: v0.85

- Letra: Rajdhani (Source/Letras, `tipo()` no Palco; `oswald()` ficou só como nome). `TONEDRAW_LETRA=<pasta com
  600/700/800.ttf>` troca a letra nas capturas, para comparar (comparação: https://claude.ai/artifact/NzcKSiDmcFa1hr64gN9yb4).
- Pedais na proposta C (`PedalPill::paint`): cor inteira ligado, tira vermelha #e5383b com 10 px × kk.
- Carvão + madeira fixos (`Disposicao::le`), secções CORES/FUNDO fora das Opções.
- COMBO (`combo`, `comboAtivo`, `setNoCombo`, lista na propriedade "combo" do estado) e `patch_1..8` para o MIDI learn
  dos patches (`aplicaPedidosDaInterface` no `handleAsyncUpdate`).
- Arpejador A3: chance, euclidiano/rodar, humanizar, ratchets e «talvez».
- **Por ver num PC**: a letra e os pedais no ecrã a sério; o COMBO com uma pedaleira; os patches por MIDI.
- **À espera**: convites (pedido no site, aprovação, país; contagem anónima de uso proposta, sem resposta).

## 14/12/2026: v0.84

- Arpejador: `arp::SomArpejo` (Source/SomArpejo.*), 8 vozes estéreo, 8 sons (receitas na tabela do .cpp, volumes
  iguais medidos na bancada); `Arpejador::process` com duas saídas, o processador mistura meio/lado.
- Cauda ao trocar de preset: `delayCauda` (o delay anterior continua sem entrada) e `revCauda` no reverb.
- `noTom()` no Palco: cores fixas do Carvão sobem com o fundo do esquema (amp, patches, caixa da Coluna).
- Pesquisa: `docs/dsp/05-sintetizador-arpejador.md`. **Propostas à espera do utilizador**: S1–S6 (sintetizador
  da guitarra: seguir mais depressa, supersaw/PWM, filtro ladder, ADSR, LFO+chorus, pad de acordes) e A3
  (probabilidade, ratchets, euclidianos, humanizar no arpejador).
- **Por ouvir num PC**: os sons novos do arpejador e a cauda ao trocar de preset. Fundos novos: à espera das fotos.

## 14/12/2026: v0.83

- Esquemas Carvão / Alumínio / OLED (destaque azul #4fb3ff) e fundos Liso / Madeira / Metal (`disposicao::fundos()`,
  fotografias do utilizador em `Source/Pedais/fundo_*.jpg`, escurecidas a 80 %, placa por trás do logótipo).
  **Sem carregar fundos**: o utilizador decide quais ficam e vai mandar mais.
- Coluna = `PainelColuna` com `caixa = true` (proposta A), à direita das filas; o pedal Coluna e o do Looper
  ficam escondidos. Looper: `RodapeLooper` no rodapé + gaveta com botões redondos e `Looper::picos` (L3.4).
- Canvas: https://claude.ai/artifact/PigRXk1ktmrzmNZaP9X89G (Cab, Looper, Cores).
- **Por ver num PC**: os fundos e os esquemas no ecrã a sério; o amp e a fila dos patches continuam escuros no
  Alumínio (cores fixas).

## 14/12/2026: v0.82

- Amp: voltou a cara C1 (canvas https://claude.ai/artifact/GzWGLgNsPZrqpgg4yMjXqQ), sempre, também sem modelo;
  a escala sai da altura da placa (`escalaC1`), botões ≥ 46 px. A v0.71 tinha-a trocado: não voltar a mexer
  na cara do amp sem o utilizador escolher.
- `SeletorRotativo` desenha um interruptor segmentado (proposta A do canvas
  https://claude.ai/artifact/PigRXk1ktmrzmNZaP9X89G); o nome da classe ficou.

## 14/12/2026: v0.81

- Saiu das Opções o guardar/carregar/repor o estado; saiu o AJUSTAR do amp; listas com aspeto novo
  (`AspetoDosMenus` no Palco.h; ver com `BactoneTeste --captura f.png 1400 820 --menu`). Pedido do utilizador: **apontar os reparos e só fazer
  quando ele disser**.

## 14/12/2026: v0.80, barra de baixo (pedido do utilizador)

- Rodapé: Opções, Gravar DI, Live mode. Sem Presets, Som A/B, Desfazer nem Layout; as Opções levam o Layout,
  o «Options» da barra do título (escondido pelo editor) e «Procurar atualização». Live mode sem o painel do lado.
- Página «Controladores MIDI» nas Opções (`MidiPanel`): aprender/esquecer por comando, última mensagem.
- MIDI: modos (`ModoMidi`) e mín/máx por ligação (`extraCC/extraNote`, gravados no «MIDI aprendido.xml»
  com `versao="2"`); os CC de MidiMap.h são semeados como ligações (`semeiaMidiDeOrigem`) quando o ficheiro não
  existe ou é de antes. Live mode: nome do patch no cabeçalho → lista grande. Sem Desfazer nem A/B.
- **Por ver num PC**: a página MIDI com um controlador USB a sério (última mensagem, aprender, modos).
- **Por ver num PC**: que o «Options» da barra do título do Windows desaparece e que guardar/carregar/voltar ao
  estado de origem funcionam a partir das Opções.

## 13/12/2026: v0.79, qualidade dos NAM (pedido «todos» às 6 melhorias)

- Qualidade e A2 automáticos (descem com o CPU), Aperto antes do modelo, nível típico para os modelos sem
  calibração, IR reamostradas com o filtro dos modelos e até 2 s, fase mínima opcional, aviso dos 48 kHz.
- Gate (pedido: «nunca passo de um quarto do curso»): limiar -80 a -62 dB (`gateLimiarMax`), de origem -68.
- O limiar dos 4x (distorção ≥ 0,5) foi escolhido sem modelos de muito ganho reais à mão: os exemplos do NAM dão
  0,00 / 0,23 / 0,48. **Por ver num PC**: que os modelos de high gain da biblioteca vão a 4x (o menu do modelo
  mostra «Automática (4x)») e se o CPU aguenta.

## 13/12/2026: instalador .exe

- `Tonedraw-Setup.exe` (Inno Setup, `distribuir/tonedraw.iss`), montado e testado (instalar/desinstalar) na
  «Versão»; vai para /download/ com os zips. O botão do site já é ele (o zip fica como alternativa e para o atualizador). Sem assinatura digital: o Windows
  (SmartScreen) avisa «O Windows protegeu o PC» › «Mais informações» › «Executar mesmo assim». Por ver num PC.

## 13/12/2026: v0.78, limpeza da interface (pedidos do utilizador com capturas)

- Feito: sem setlist; coluna com dois botões; Octaver sem Dry Cut; Díodos do Overdrive num seletor (2.ª lista
  curta de cada pedal num seletor); sem «Todos os ajustes ›».
- (Layout, Presets e Som A/B: resolvidos na v0.80.) O painel de ecrã inteiro de cada pedal (ajuda, ações) ficou
  sem entrada na gaveta.
- Os sons do arpejador passam para a v0.79.

## 13/12/2026: instalador com janela

- `distribuir/instalar.ps1` (WinForms, escuro, sem botões; o `INSTALAR.bat` só o abre). Instala logo, VST3 incluído
  (pede a autorização do Windows só se o plugin mudou) e abre o Tonedraw no fim. Por ver num PC: o aspeto da janela
  e a pergunta do Windows.

## 12/12/2026: a guitarra do utilizador (para as gravações e o som)

- Epiphone Les Paul com o Seymour Duncan Hot Rodded (JB na ponte, Jazz no braço), com coil split, só volume (sem
  tom). Humbuckers de muita saída: ganho da placa com os picos a ~-12 dBFS. Com o split ligado há zumbido da
  corrente (bom para testar o filtro de zumbido e o Auto do gate).
- Gravações recebidas a 12/12 (fora do git): humbucker com picos a ~-11 dBFS e piso a -93 dBFS em silêncio
  (zumbido ~-100 dB); com o split o sinal desce ~15 dB e o zumbido sobe 12 a 18 dB (50 e 150 Hz), o piso fica a
  -79 dBFS. Com o split e ganho alto o ruído pesa ~30 dB mais: é o caso para afinar o gate e o filtro de zumbido.
  Numa nota longa por um amp de ganho alto simulado, a v0.68 corta 2,5 dB no fim em vez de 6 (a v0.67).
- Site (13/12/2026): a página ficou na 0.65 desde a v0.66 (o zip em /download/ estava sempre certo, mas o texto e
  o `?v=0.65` dos links não, e a cache podia dar o zip antigo). Agora diz 0.77, tem capturas novas e já não tem os
  temas; e um script lê o `download/versao.txt` e acerta a versão e os `?v=` sozinho. Em cada versão nova, mudar à
  mão só o «New in» do `distribuir/site/index.html`.
- v0.77 (feito, 13/12/2026): leitor de NAM (pedido do utilizador: «o melhor leitor de NAM possível», em CPU e
  som). Motor 0.6.2 (o reset dos A2 sem reservar memória; no resto o mesmo CPU que o 0.6.1, medido). O modelo dorme
  com o gate fechado de todo há mais de `namDormirS` (0,5 s) e o range a -60 dB ou menos (`NoiseGate::fechadoNoBloco`,
  `silencia` em vez do `apply`, sem aprender o chiado da saída; o filtro da tensão contínua fica parado); não dorme
  a meio de trocas. `Testes/TesteCustoNam.h`: `BactoneTeste --custo-nam` (CPU por tipo de modelo, blocos, 1x/2x,
  motores, aliasing; também no GitHub, Windows › Artifacts › custo-nam.txt). Windows, 1x, blocos de 64, AVX2 (normal):
  A2 Full 4,5 % (8,2), A2 Lite 2,1 (2,3), A1 Standard 7,0 (14,0), A1 Nano 2,5 (3,5); os números de Linux (sem AVX2) não servem. Decidido pela medida: o 2x não se
  escolhe por modelo (o aliasing depende do nível e do Gain, que mudam a tocar). Por ver num PC: o modelo a acordar
  com uma guitarra a sério (ataques suaves, notas que nascem do silêncio) e os números com AVX2. Em aberto: baixar
  para 1x sozinho com o CPU apertado (feito na v1.03); kernels próprios para os WaveNet (feito na v1.04).
  O arpejador com sons passa a v0.78.
- v0.69 (feito): menu Layout sem temas (só Carvão), sem potenciómetros (sempre Arco e ponteiro), sem «Amp e
  coluna» (sempre ao longe), sem o afinador em ecrã inteiro (toca-se no afinador) e sem o MIDI para fora (só o
  item: fica no painel dos presets). Ficou no código o desenho dos outros estilos, da vista clássica e as cores dos
  outros temas (servem às capturas e aos testes); tirá-los é uma limpeza à parte.
- v0.76 (feito): arpejador 3/4 — sequenciador (`arp_passos` 1–16, `arp_p1..16` nota/acento/ligada/pausa;
  `Arpeggiator::Passo`, os ligados somam-se à duração na `startStep`, acento = velocidade 127 e +3,5 dB), padrões
  `converge`/`diverge`/`pedal`, `arp_oitavas`. Gaveta: `PassosArpejo` (Palco) na faixa de cima, seletor a 300° com
  7+ posições. Posição `arp_pos` (frente/loop/POST; `setArpPos`, arrastar entre filas muda-a; em POST soma-se
  depois do EQ POST, nos dois lados). Por ver num PC: o aspeto em Windows e com uma guitarra. Falta: os sons (v0.78).
- v0.75 (feito): arpejador 2/4 — «Seguir» (`arp_seguir`, `Arpeggiator::segue`: grelha de meio tempo com
  `ancora`, fase 0,5 do erro, andamento 0,5 do caminho com teto de 8 %, só palhetadas a menos de 35 % de meio tempo;
  a próxima nota volta à grelha) e recuo dos ataques (`OnsetDetector::getRecuo`, até ao início da subida). Por ver
  num PC: com uma guitarra a sério. Faltam: v0.76 padrões e sequenciador, v0.77 sons.
- v0.74 (feito): arpejador 1/4 «classe mundial» (pedido do utilizador, 12/12/2026; prioridades: acordes, andamento,
  padrões/sequenciador, sons, com mistura). Acordes por NNLS (`ChordDetector`: modelos com o lóbulo de Hann, Gram no
  prepare), 9 tipos novos, inversões, «Como tocaste» (`arp_voz`), revisões de 120 ms a tocar, Mistura (`arp_mix`,
  `misturaArpejo`). Bancada `Testes/TesteAcordes.h` (`BactoneTeste --bancada-acordes [nome]`): 86 % limpo, 69 %
  distorcido, com a guitarra sintética. Por ver num PC: com uma guitarra a sério. Faltam: v0.75 andamento que segue
  quem toca, v0.76 padrões e sequenciador, v0.77 sons.
- v0.73 (feito): redesenho 3/3 — fila «Os meus patches» (`FilaPatches`, 8 lugares, ficheiros «Patch N.bactone»
  em Documentos\Tonedraw\Patches; `savePatch`/`loadPatch`/`renamePatch`/`removePatch`) e separador NAM por
  categoria (Limpo/Crunch/Distorcido, o do canal à vista primeiro). Por ver num PC: o aspeto em Windows e chamar
  patches a tocar. Em aberto: chamar um patch não muda o nome do preset à vista.
- v0.72 (feito): redesenho 2/3 — arrastar um pedal para longe das filas tira-o (o «Tirar da cadeia» saiu), modos
  num seletor rotativo (`SeletorRotativo`; as pílulas das vozes ficam escondidas), HOLD como botão (`PilulaTexto::botao`),
  cabine na gaveta (`PainelColuna` deitado; a `FaixaColuna` fica escondida, o «Copiar para» saiu).
- v0.71 (feito): redesenho 1/3 — amp (ranhura dos canais com LED, nome NAM em Oswald, botões de arco cinza, moldura
  Metal 3; o nome não abre nada), mini pedais (só o nome em Oswald, sem botões pequenos, LED à esquerda, mais baixos),
  molduras finas. Falta: v0.72 gaveta (rotativos, HOLD, cabine na gaveta, sem «Tirar da cadeia», arrastar um pedal para
  fora da fila para o tirar) e v0.73 fila «My patches» (8 lugares; guarda o modelo NAM + efeitos ligados e ajustes; o
  nome dá-o o utilizador; toque longo: mudar nome/gravar por cima/apagar) e separador NAM por Clean/Crunch/Distorted.
  Por ver num PC: o aspeto em Windows (letras Segoe/Impact).
- v0.70 (feito): Octaver sem o botão OCTAVE UP (a oitava acima soa pela percentagem `oct_up_mix`; presets de antes
  convertidos no `sanitise`).
- Maqueta do redesenho (artefacto «Tonedraw — maqueta das anotações de 12/12», só para aprovar; nada disto está no
  programa): amp mais baixo (canais em caixas, Metal 3), pedais mais baixos sem os botões pequenos, LED à esquerda,
  só o nome do efeito em letra estreita cinza clara (sem os nomes inventados), sem «Remove from chain», seletores
  rotativos (OD, Tremolo, Delay, Reverb), HOLD em botão, Cabinet na gaveta, NAM por Clean/Crunch/Distorted, botão
  Update, gaveta mais baixa e uma fila «My patches» (8 lugares) por baixo. Sem «Remove from chain» falta outra
  maneira de tirar um pedal da fila (proposta: arrastar para fora); a confirmar com o utilizador.


## 11/12/2026: v0.68, ruído (recomendações do relatório sobre o ruído)

- Feito (rec. 2): a redução de chiado também olha para os agudos à saída do amp contra os do chiado (aprendidos com
  o gate fechado). Medido com uma nota de ganho alto (~90 dB): a v0.67 tirava até 1,1 dB dos agudos no fim da nota a
  60 % e até 5,6 dB a 100 %; agora 0. Com um amp limpo tira o mesmo chiado (igual ao décimo de dB).
- Por fazer (rec. 1): assistente do ganho de entrada e diagnóstico do ruído (placa, cabo, bobinas). Precisa de uma
  placa e de uma guitarra a sério para afinar: num PC.
- Rec. 3 (o filtro de zumbido a aprender enquanto se toca): já foi medido que estraga as notas. Só com outra
  maneira (aprender cada harmónico só quando a nota não lhe toca) e medindo; por agora não.
- Por ouvir num PC: um modelo de ganho alto com a redução a 100 %, notas longas a morrer.


## 10/12/2026: v0.67, ecrã R1 no programa

- Feito: painel do lado (Presets · Setlist · NAM · IR), afinador a toda a largura, amp C1 (vindo da maqueta,
  a cara confirmada pelo utilizador), duas filas com nomes na vertical, mini pedais com faixa de cor, gaveta
  em vez do pedal grande à esquerda. Testes em Linux a passar.
- Por ver num PC com Windows: o aspeto com as letras do Windows, o painel por cima em janelas estreitas.
- Fora desta ronda (ver anotações): Delay/Narcissist/Spark Plug/EQ da maqueta, menu Settings, NAM e IR por
  omissão.

## 10/12/2026: anotações para o redesenho (só avançar quando o utilizador disser)

- Regra do utilizador: estas anotações **não entram no programa sem ele dizer**. Protótipo clicável (capturas
  do programa a sério, em inglês, com as anotações já postas numa cópia local):
  https://claude.ai/artifact/8wzh6RJY1mY1cAyGQ5GAd5 (conta profissional).
- As anotações:
  1. Boost (Spark Plug): tirar o espaço do FOCUS; LEVEL e TONE centrados.
  2. Listas (modelos NAM, IR, presets, setlist) numa janela ao centro, não em ecrã inteiro.
  3. Pedal da coluna: Choose IR, Import IR, No IR e «a mesma coluna» como botões a sério.
  4. «IN FRONT» (EM FRENTE) passa a «TO AMP INPUT», também em português.
  5. Lista das IR sem MORE OPTIONS; o Tone3000 e o Abrir a pasta ficam no pedal da coluna (confirmado). A lista
     dos modelos NAM também perde o MORE OPTIONS (confirmado): proposta, a mostrar antes de fazer — Sem modelo,
     Importar, Tone3000 e Abrir a pasta como botões junto do amp (como na coluna); calibração, qualidade, A2 e
     «este modelo tem cabine?» para as definições/visor do modelo; favoritos, últimos e procurar já estão na lista.
  6. Pedais desenhados: ficam os nomes e os desenhos, o fundo passa a alumínio escovado sem cor nem brilho, no
     tom escuro do Arpeggiator (sem parafusos nem buracos dos botões; valores claros no Octaver e Tremolo).
  7. Pedais sem desenho: sim/não com interruptor de alavanca; escolhas com seletor rotativo (posições marcadas).
  8. Sem etiquetas em português: as etiquetas em maiúsculas do Palco (filas, pedais, botões dos pedais) ficam em
     inglês nas duas línguas; menus, janelas e ajudas continuam traduzidos (leitura minha, por confirmar).
  9. EQ (Seven Sisters): as 7 bandas a toda a largura do pedal e os cursores maiores.
  10. Spark Plug: botões bem maiores e um interruptor de corte (na maqueta, 3 posições: HI CUT · plano · LO CUT).
  11. Amp: o «ADJUST ›» deixa de existir; os interruptores dos canais passam a um seletor de 3 posições
      (CLEAN · CRUNCH · LEAD).
  12. Delay: sem DIFFUSION nem DUCKING (a zero por omissão); LOW CUT e HIGH CUT passam a um só TONE; 6 botões
      muito maiores (3 + 3); na maqueta o SYNC foi para o lado do visor.
  13. Cara do amp nova, escolhida no canvas https://claude.ai/artifact/GzWGLgNsPZrqpgg4yMjXqQ (proposta C1):
      chassis escuro e liso, fita em cima na cor do canal (Clean azul #5cc8ff, Crunch âmbar #ffb020, Lead
      vermelho #ff4d4d) com os 3 canais em separadores presos a ela (o atual aceso, os outros escuros), o
      seletor de 3 posições à esquerda, sem a joia, ecrã largo com «NAM» pequeno e o nome do modelo numa linha
      (setas em botões redondos), botões com anel de LED na cor do canal; letras calmas (nada de brilhos).
  14. Menu «Layout» passa a «Settings» (Definições) e perde tudo o que é aspeto (ambientes, potenciómetros,
      amp e coluna); ficam a poupança de CPU, o afinador em ecrã inteiro, a placa de som, ligar a guitarra e
      o MIDI para fora.
- A maqueta é código rápido, não para juntar: refazer bem quando for aprovado. As caras novas saem de um script
  (separa nomes e desenhos do fundo de cada JPG e põe-nos sobre o fundo novo); está em `docs/maqueta/caras.py`.

## 10/12/2026: mapa da interface para o redesenho

- Pedido do utilizador: um artefacto com a interface toda, com todos os menus, «para redesenhar de uma vez por
  todas». Quadro de Design «Tonedraw — mapa da interface»: https://claude.ai/artifact/YVGKZRRT1zt6P5sdbaBzXK
  (conta profissional). 5 páginas: Palco anotado (20 zonas), estados e janelas, listas e Tone3000, os 31
  painéis, menus e gestos; 53 capturas da v0.65 (`--captura`) e os menus lidos do código.
- Incoerências vistas: cara do amp BASS/MID/TREBLE contra Graves/Médios/Agudos no painel; nomes dos pedais em
  inglês por omissão; «Clássico» igual a «Ler ao longe»; estilo dos pots não chega à cara do amp; pedal de
  expressão escondido no painel do afinador; poupança só muda a etiqueta do CPU.
- À espera: os comentários do utilizador no quadro e as «4 propostas de layout» (não ficou registo da conversa
  em que se falou delas; vão para uma página nova do quadro).
- v0.65 publicada (zips no tonedraw.com/download/ pela «Versão», 10/12/2026).

## 09/12/2026: v0.65 — calibração perguntada uma vez, qualidade da captura (ESR) e A2 Full/Lite

- Pedido do utilizador («Avança»), com as escolhas da entrevista da v0.64: perguntar uma vez, +12 dBu.
- Calibração: o ficheiro existir = já se perguntou (`isCalibrationAsked`, `calibrationQuestionPending`); o
  Palco pergunta no `refresh` (só com a janela à vista e fora do concerto) com um `AlertWindow` (combo 0 a 26
  dBu, +12 escolhido). O visor do modelo diz «entrada calibrada: X dB».
- `biblioteca::Modelo`: `esr` (metadata.training.validation_esr) e `a2` (arquitetura "SlimmableContainer",
  lida no cabeçalho ou na cauda); `notaCaptura`/`qualidadeCaptura` com os limites do treinador oficial
  (0,01 / 0,035 / 0,1 / 0,3, conferidos no `core.py`).
- A2 Lite: `carregaDsp(…, tamanhoA2)` → `SetSlimmableSize` e a loudness do submodelo; API da DLL AVX2 na
  versão 2; `NamModel::load(…, lite)`; `setNamA2Lite` no ficheiro da Qualidade (`a2="lite"`). Medido no
  contentor: Lite 29 % do CPU do Full.
- **Por ver num PC**: a janela da pergunta (aspeto, combo) no programa e no plugin; a DLL AVX2 nova com um A2
  verdadeiro (o teste do Windows compara-a com o motor normal).

## 09/12/2026: v0.64 — cancelador de zumbido, Qualidade dos modelos (2× de origem), reamostragem nova, NAM 0.6.1

- Pedido do utilizador: procurar literatura para baixar o ruído e para a qualidade dos modelos, com plano e
  entrevista. Escolhas: chiado e zumbido nas pausas e por baixo das notas, «as duas juntas», **Alta (2×) de
  origem**, toca a 48 kHz; a calibração (+12 dBu, perguntada uma vez) fica para a v0.65.
- Medido antes de mexer: silêncio à entrada dá silêncio exato à saída; o ruído sem guitarra é o da entrada
  subido ~+68 dB por um modelo de alto ganho. Por isso tirar à entrada.
- `fx::HumFilter` passou a cancelador (Widrow 1975): seno e cosseno de todos os harmónicos até aos 5 kHz
  (até 100), LMS com 5 ms de atraso, aprende só com a guitarra parada (potência da entrada em 10 ms contra um
  piso; acima de −35 dBFS é sempre «a tocar»), FLL pela rotação das cópias (±0,5 Hz), a cópia que se subtrai
  alisada depois de 2 s de silêncio (até 0,5 s; sem isto o piso do gate ficava 2 dB acima e o teste do gate
  Auto falhava; abrandar a aprendizagem em vez disso atrasava o FLL), harmónicos altos esquecidos aos poucos
  enquanto se toca. Sem latência.
- Qualidade dos modelos (`setNamQuality`, `Qualidade dos modelos.xml`): 2× e 4× = uma cópia do modelo por fase
  (`nam_motor::carrega`) com o reamostrador de ida e volta. `Resampler`: Kaiser com o comprimento pela
  fórmula, 100 dB, plano até aos 20 kHz. NAM 0.6.1.
- Corrigido (vinha da v0.61): em silêncio digital depois de uma nota o gate via zumbido de 60 Hz e o «Auto»
  ficava preso nessa corrente (`pisoZumbidoMinDb`, −120 dBFS). Apanhado pelo teste dos desnormalizados na
  «Memória»: o cancelador ligado à toa tornava o silêncio 2 a 3× mais lento.
- O teste do tempo real mede a Normal (no contentor Linux, a Alta gasta ~68 % de um núcleo com o modelo de exemplo A1 do NAM).
- **Por ouvir num PC, com a guitarra**: o cancelador com zumbido verdadeiro (a rodar a guitarra); a Alta nas
  notas agudas com ganho; o CPU da Alta e da Máxima no PC dele (cabeçalho). Se o CPU não chegar, Normal.
- A seguir (v0.65): calibração à vista (pergunta uma vez, +12 dBu) e lista com o ESR e os A2 Full/Lite.

## 09/12/2026: v0.63 — delay: agudos pela velocidade da fita, oscilação medida, corpo nos graves, conta exata

- Depois de ler a fundo as fontes do delay (pedido do utilizador; menos a de 2008), entrevista com quatro
  escolhas, todas as sugeridas: **Tempos compridos mais escuros** («como na fita»), **oscilação com a forma
  medida numa máquina**, **saturação leve como está** (o modelo físico pesava 16×) e **um pouco de corpo nos
  graves**. Um segundo carácter «de baldes» ficou de fora (um só delay, como decidido na v0.62).
- `fx::Delay`: a perda de agudos vai com a velocidade (`cortePerda`: a 380 ms é a da v0.62, dobro do Tempo =
  metade da frequência, chão 900 Hz; abaixo da Fita de origem conta menos); flutter = rotação do motor + 2
  harmónicos com os tamanhos e fases medidos (Chowdhury, DAFx 2019), wow = cosseno com o ritmo a derivar +
  ruído lento; realce dos graves 60–120 Hz até 3,5 dB (`realceHz`, `realceDb`), **só no som que sai** (no laço
  punha as repetições a crescer nos graves).
- As duas correções do artigo de 2018: a leitura da fita é a conta exata (coordenada da fita em vírgula fixa
  `pos`, procura por bisseção; saiu o teto de 24 passos e a dívida) e, com a fita a passar mais depressa do
  que quando se gravou, lê-se com um núcleo triangular esticado (até 16×) contra os agudos falsos.
- Medido: 6 kHz na 1.ª repetição com Fita 35 %: −1,6 / −3,8 / −9,5 / −19 dB a 190 / 380 / 760 / 1500 ms;
  2 s → 30 ms chega a menos de 1 amostra do previsto; 10 kHz na fita, 800 → 100 ms: silvo abaixo de 1,5 kHz
  de −2 para −31 dB; ~60 µs por bloco.
- Bancada rápida para o delay sem compilar os testes todos (segundos): compilar `Source/Delay.cpp` sozinho
  com `-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -I build/linux/_deps/juce-src/modules` e um `main` próprio
  (falta só definir `juce::this_will_fail_to_link_if_some_of_your_compile_units_are_built_in_release_mode`).
- **Por ouvir num PC, com a guitarra** (os tamanhos são escolhas minhas): se os Tempos compridos ficam
  escuros de mais a 35 % de Fita; se a oscilação nova soa melhor do que a regular; se o corpo nos graves se
  nota; rodar o Tempo de uma ponta à outra a tocar. E o que já vinha da v0.62 (Largura, cauda ao desligar).
- Por fazer: a cauda ao mudar de preset (hoje corta); as capturas do site ainda mostram o pedal de antes.


## 09/12/2026: v0.62 — delay novo: uma máquina de fita com duas cabeças (estéreo)

- Pedido do utilizador: «um delay em condições» (soava fraco e faltava a cauda ao desligar). Decidido com
  ele: **um só delay**, estéreo, quente e escuro mas grande, tudo à vista no pedal; o Reverso, o Modulado e o
  seletor de modos saíram.
- `fx::Delay` é a «equação da fita» de Zavalishin e Parker (DAFx 2018): cabeças a distância fixa, o Tempo é
  a velocidade do motor (com inércia; mexer no Tempo muda a afinação das repetições e volta ao sítio). Duas
  pistas com realimentação cruzada: **Largura** (0 = mono, 50 % de origem, 100 % = ping-pong, potência
  constante). **Fita** (0 a 100 %, 35 % de origem): oscilação da afinação, saturação e perda de agudos.
  Leitura com Lagrange de 3.ª ordem. As repetições **continuam ao desligar** (entrada cortada, realimentação
  até 80 %; adormece ao fim de 2,5 s de silêncio). Nove botões na cara do pedal (4 grandes + 5 pequenos).
- `PresetManager::delayDaV062` (marca `delay062`, uma vez): tira o `delay_voice`; no programa os delays
  «Digital» de antes ficam com Fita 35 %, Largura 50 % e corte de graves 100 Hz (só o que estava de origem);
  no plugin dentro de um projeto o som fica como estava (Fita 0, Largura 0).
- Medido (testes): Tempo para metade 440 → 834 Hz na passagem; Fita 0/35/100 %: afinação ±0/0,11/0,32 %,
  6 kHz na 1.ª repetição −0/−3,8/−15,1 dB; ~60 µs por bloco de 256 amostras em estéreo.
- **Por ouvir num PC, com a guitarra**: o carácter da fita (a oscilação a 35 % nota-se de mais ou de menos?),
  a Largura em estéreo e em mono, a cauda ao desligar e ao mudar de canal, rodar o Tempo a tocar.
- As fontes lidas a fundo e o que saiu daí: ver a v0.63, em cima.


## 08/12/2026: v0.61 — o ruído com os modelos NAM (gate, zumbido, tensão contínua)

- Queixa do utilizador: «mesmo com os NAMs, o ruído está miserável» (está quase a abandonar o projeto: isto
  tem de ficar um bom leitor de NAM). Medido com `--processa … amp=2 nam:wavenet_a1_standard.nam` (o modelo de
  ganho alto dos exemplos) e ficheiros sintéticos: com zumbido da corrente o gate de origem **nunca fechava**
  (−10 dBFS nas pausas), com chiado só fechava ao fim de 1 a 2 s e até −52 dBFS, e o modelo deixava tensão
  contínua (−52 dBFS). Agora as pausas ficam a −82 dBFS. A tabela está no LEIA-ME.
- O que mudou: o seguidor do piso (`fx::NoiseGate::pisoAcabaBocado`) reconhece o zumbido de 50/60 Hz (subtrai
  a chave de um período antes); aprende em meio segundo a 1.ª vez; o piso vai com o estado (`pisoRuido`, não
  nos presets); range −70 e razão 12 de origem; filtro de zumbido com «Auto» (de origem; `humAuto` no
  processador, fica até ao próximo `prepareToPlay`); passa-alto de 5 Hz à saída do modelo (entra em rampa de
  20 ms, só com modelo). `PresetManager::gateDaV061` passa o gate dos estados e presets de antes ao de agora,
  só no programa e só uma vez (marca `gate061`).
- **Por ver num PC, com a guitarra** (é o que decide se ficou bom): o ruído nas pausas e ao arrancar; o
  zumbido das bobinas simples (o gate fecha? o filtro em Auto liga-se e diz a corrente no painel do gate?); o
  fim das notas com −70 dB (se cortar cedo de mais: subir o Fecho ou baixar o range); tirar as mãos das cordas
  (o zumbido sobe e pode ouvir-se cerca de 1 s). Se o ruído que incomoda for outro (por baixo das notas,
  estalos, a placa), dizer qual.
- Ideias que ficaram de fora: tirar o zumbido em todos os harmónicos (um cancelador que segue a frequência
  da corrente; o filtro de agora só vai até aos 400/480 Hz); o piso descer mais devagar quando se abafam as
  cordas.


## 08/12/2026: v0.60 — sem amp nativo nem coluna nativa (só NAM + IR), lista das IR, coluna como pedal

- **O amp nativo e a coluna nativa saíram por inteiro** (pedido do utilizador): `AmpNativo`, `ColunaNativa*`,
  os parâmetros `amp_*`, as variações, os 4 presets «Amp Nativo …», as ferramentas do `BactoneTeste`
  (`--amp-nativo`, `--amp-regua`, `--compara-nam`, `--escuta`, `--coluna`) e os docs 05 a 08 e a pesquisa dos
  amps (estão no histórico do git; o lembrete do `CLAUDE.md` também saiu). Cada canal toca o modelo NAM e a
  IR; sem modelo, a guitarra direta. Estados e presets antigos abrem na mesma (`nativoN`, `nativoVarN`,
  `colunaN` são tirados ao carregar; os presets de fábrica retirados só se apagam se ninguém lhes mexeu).
- A cabeça do amp aparece com um modelo NAM no canal (o nome no visor); sem modelo, o cartão simples.
- Lista das IR em ecrã inteiro (`stage::IrPanel`), a coluna como último pedal da fila (pedal COLUNA ao lado
  do Looper; saiu o botão do rodapé), reverb com os cortes fixos (100 Hz e 1,2 kHz, sem os dois botões) e
  botão «Procurar atualização» no rodapé (só no programa; `Verifica::procura`, `StageView::procuraVersao`).
- Reverb medido (`--processa`): igual, amostra a amostra, ao da v0.59 com os botões a 100 Hz e 1,2 kHz. Fila
  estreita (1100 px): a Coluna fica só com o nome e a etiqueta «FIM DA CADEIA» sai; o botão da versão passa a
  «Atualizar» abaixo de 1200 px e a «↓» abaixo de 1080. Capturas: `--atualizar botao|nova` mostra o botão.
- **Por ver num PC** (não dá para testar na nuvem): o som do reverb com os cortes fixos; o botão «Procurar
  atualização» com a rede a sério (procura, descarrega e instala num toque); a lista das IR com a biblioteca
  verdadeira; uma instalação nova, que agora não tem amp nenhum até se importarem modelos.
- **Por decidir com o utilizador**: o que mostrar a quem abre o programa pela primeira vez sem modelos (mandar
  ao Tone3000 ou trazer modelos de licença livre); as capturas NAM de pedais e de outboard na cadeia (ideia:
  pedais «captura» que carregam um `.nam` de pedal, pré ou estúdio, com a lista e o Tone3000 filtrados pelo
  tipo de aparelho; propor com imagens antes de fazer).
- Site: textos sem o «built-in amp», capturas refeitas com modelos de exemplo (nomes inventados) e o número da
  versão, que estava parado em 0.56 (botão de descarregar, `softwareVersion`, `?v=`), passou a 0.60.


## 08/12/2026: pesquisa dos amps modelados e régua do amp nativo (sem versão nova)

- `docs/dsp/pesquisa-amps.md`: as fontes públicas sobre amps modelados (código aberto lido, artigos,
  construtores, patentes), o plano em 8 passos e a tabela «quando serve o quê». O `CLAUDE.md` manda lê-la
  antes de mexer no amp nativo e lembrar o utilizador quando algo de lá servir.
- Passo 0 feito, a régua: `BactoneTeste --amp-regua` (`Testes/ReguaAmp.h`, `docs/dsp/08-regua-amp.md` com a
  linha de base da v0.59). Volts e dBu, um andar de triodo contra uma referência de circuito (Newton a
  768 kHz, conferida com o ngspice a menos de −90 dB: `Testes/referencia/confere-spice.py`), ESR com
  pré-ênfase, rajadas e fator de crista. Não muda o programa (só `Amp::andarSozinho`, para os testes).
- O que a régua disse: as contas dos andares estão certas (−42 a −53 dB); o andar «frio» do Lead A está
  errado com sinal forte (a corrente de grelha contra o cátodo em repouso: −22 dB aos 3 V); depois de uma
  nota forte o circuito volta mais depressa do que o amp (−4 contra −11 dB aos 30 ms: o condensador do cátodo).
- A seguir: passo 1 (corrigir o andar frio; muda o som do Lead A, medir e ouvir) e passo 2 (andares com estado).
- Falta num PC: `--amp-regua --nam <modelo>` (a crista e as rajadas contra uma captura a sério).

## 08/12/2026: v0.59 — MIDI learn, ataque do amp nativo, pedal em Edit, coluna como pedal

- MIDI learn: no programa nenhuma entrada MIDI vinha ligada; o `PluginEditor` liga cada uma que aparece (de
  2 em 2 s) e a `faixaMidi` do Palco diz o que aprende / que não há controlador / o que aprendeu.
- Amp nativo: `pesoGolpe` no Crunch e no Lead (Drive 1 a 7), `atqMaxDb` 8, `estaloMax` 0,7, compensação
  +1,5 dB nesses canais (o volume do Drive 0 ao 4 continua dentro dos 5 dB do teste).
- Pedal desenhado: margem de 16 px à esquerda e 20 em baixo, 90 % da altura.
- `PainelColuna` como pedal: metal escovado, visor, IMPORTADA | NATIVA, pisadores ‹ › (`soToque` nas pílulas);
  com a nativa os pisadores mudam o tipo (`passoIr`).
- Falta ver no PC: o MIDI learn com um controlador a sério (no Windows), o ataque com a guitarra, e o painel
  da coluna em janelas pequenas.

## 07/12/2026: v0.58 — reverb Sala e Ambiente, Difusão no delay, volumes da v0.56

- O utilizador explicou que «fraco» era «fraca qualidade, desinteressantes»; escolheu a Sala e o Ambiente
  (Bloom) para o reverb, a Difusão para o delay, e voltar o volume ao da v0.56 (`*GanhoMistura` tirados).
- Reverb: `reverb_mode` (Hall, Sala, Ambiente) na mesma FDN (`aplicaModo`, comprimentos x 1 / 0,33 / 1,25);
  Sala com primeiras reflexões, Ambiente com 16 tomadas a crescer. `BactoneTeste --reverb` mede volume e
  resposta a um impulso de cada modo.
- Delay: `delay_diffusion` (`DifusorDelay`, 4 passa-tudos no laço, mistura até 70 %).
- Falta ouvir no PC: a Sala, o Ambiente e a Difusão (e se as primeiras reflexões da Sala soam bem).

## 07/12/2026: v0.57 — modos do delay, delay e reverb mais fortes, coluna nativa, pedais em metal

- Delay: vozes repostas do 0a09c24^ (Fita, Analógico) + Modulado (3) e Reverso (4, `leReverso` no processador:
  duas cabeças com Hann, linha com o dobro do tempo máximo). Migração v0.50 (voz → corte) tirada; `delay_voice`
  e `delay_age` saíram dos `comandosTirados`. Painel: dois grupos de botões (Modo e o tempo).
- Força: `delayGanhoMistura` 1,5 e `reverbGanhoMistura` 2,2 (`BactoneTeste --reverb` mede). Se o reverb continuar «fraco», perguntar o quê
  (curto, fino, pouca presença): a estrutura não mudou.
- Coluna nativa: botão no aviso (`resolveFaz`) e o menu da cabine marca o modelo sem cabine.
- Falta ouvir no PC: o Reverso e o Modulado, o volume novo do delay e do reverb.

## 07/12/2026: v0.56 — folga à saída, coluna nativa, cara com NAM, Panic Attack com seletores

- Headroom: `subidaDb` do Drive 4 ao 10 (Clean A/B, Crunch A) e níveis −1,5/−3 dB; golpe no Master 0 ~4 dB.
- Queixa «os controlos da coluna não fazem nada»: no processador mexiam (teste novo); o Nível e a Fase de um
  micro só eram comidos pela normalização. O Nível do micro mais alto é agora o volume; aviso no painel
  (`avisoQueCala`) quando a coluna não soa. Se o utilizador continuar a queixar-se, ver o modelo NAM do canal
  (marcado «com cabine»?).
- Pedido do utilizador: ‹ › à volta do nome da IR no painel da Coluna (`passoIr`; a lista das IR lê-se
  no máximo de 2 em 2 s, `listaIrs`).
- Cara: interruptores de alavanca (`desenhaInterruptorCara`); a cara aparece também com um NAM.
- Panic Attack: imagem sem as filas de nomes (feita da de 06/12, à mão, não pelo preparar-juce.py),
  seletores `od_voice`/`od_diode` desenhados no `PedalDesenhado` (`seletorDe`, `rotuloDoSeletor`).
- Falta ver no PC: os seletores ao toque, a cara com um NAM de nome comprido, o volume do Clean/Crunch.

## 07/12/2026: v0.55 — aliasing, corpo da coluna nativa, cauda das notas no gate

- Pedido do utilizador: melhorar o amp sem guitarra (escolheu o aliasing, o corpo da coluna e o sustain;
  o headroom da saída ficou por decidir: baixar o Crunch/Clean afasta-os do volume de um NAM).
- Aliasing (`--amp-aliasing`, até 16 kHz): até dois andares por canal ao dobro (`duros2`/`duros4`,
  `dobros[2]`): 8x de origem e 4x na poupança. A 4x o Crunch B ficou o mais pesado (~325 us, perto do Lead A).
- Coluna: comparada com IR reais de 4x12 (as do Guitarix, GPL, só medidas fora do git; `--coluna-ir`):
  médios-graves +6,5 dB nos três altifalantes, vale mais fraco, presença a 2,2–3 kHz, 4x12 a 110 Hz Q 1.
- Gate do Lead: na cauda (`gateCauda`) o ganho segue (nível/limiar)² até −20 dB (`--amp-sustain`).
- Falta ouvir no PC: o Crunch e o Lead com notas agudas no Drive alto, a coluna nativa (mais corpo nos
  graves-médios: ver se não ficou embrulhada) e o fim das notas com o gate ligado.

## 07/12/2026: v0.54 — ataque da palhetada no amp nativo

- Queixa do utilizador: «falta ataque na palhetada, sobretudo com mais ganho» (não é latência).
- Medido (`--amp-ataque`): o sag não tinha culpa; a saturação do pré achata o golpe e o blocking dava toque
  negativo. Juntou-se a «resposta à palhetada» (`Amp::process`, `atq*`): envelopes rápido/lento à entrada,
  ganho por amostra depois da potência (até +6 dB no golpe, expansão 0,21 dB/dB, nota −2 dB), peso pelo
  Drive de 4 a 9, alvo de 16 em 16 amostras (o teste da poupança de CPU, 50 %, falhava no Windows); estalo
  (`estaloMax` 0,5: agudos acima de 1,5 kHz no golpe, à taxa de fora). Clean A com a subida do volume do 5 ao 10 limitada a um terço (`subidaDb`).
- **O limitador da saída (0,9) come o ataque** com o Master a 0: no processador o nativo fica 3 a 6 dB
  acima de um NAM (K) e com picos de +10 dBFS no Crunch/Clean. Não se mexeu no ganho geral; se o utilizador
  continuar a queixar-se, baixar o nível do Crunch e do Clean (ou o Master de origem dos presets nativos).
- Falta ouvir no PC: os três canais com Drive 7 a 10, palhetar fraco e forte, e o aviso de clip.

## 07/12/2026: v0.53 — cara do amp nativo, painel da coluna, mini pedais, Overdrive da v0.49

- Combinado com o utilizador: ele afina o aspeto da interface no canvas («Tonedraw — interface»); eu faço o resto.
- Cara do amp (`AmpCombo::setCara`, `arrumaCara`, `pintaCara`; cores em `temaCara`): só com o amp nativo; o fundo
  (tolex com grão, cantos, placa) desenha-se uma vez por tamanho e canal. `ChipButton::caraCor` (visor) e
  `AmpKnob::cara` (botões cromados/pretos). Captura: `--nativo 0,1,2 --canal N`.
- Coluna 6D: `PainelColuna` + `FaixaColuna` (Source/PainelColuna.cpp), botão «Coluna» no rodapé; o `CabCard` ficou
  invisível (o código continua). «A mesma coluna nos três canais» = propriedade `colunaMesma` no estado.
- Mini pedais B (`PedalPill::corDe`, `caixa`). Overdrive: o código da v0.49 de volta (Extras, Qualidade, Graves).
- Capturas do site refeitas (ambar/grafite/creme/eq, palco.png, partilha.png) e textos corrigidos (o site ainda dizia
  que o Tonedraw não trazia amps).
- Falta ver e ouvir no PC: o Overdrive (som e os comandos que voltaram), o painel da coluna com o rato e no ecrã tátil,
  os mini pedais e as caras do amp (com o DPI do Windows: o fundo da cara é uma imagem feita ao tamanho físico).
- **Cabos entre os pedais: descartados** (não voltar a propor).

## 06/12/2026: v0.52 — amp nativo com mais ganho, corpo e folga

- Pedido do utilizador: «pouco ganho, som fino com ganho no máximo; mais headroom e oomph», nos três canais.
  `topoDb` (ganho a mais do 5 ao 10 do Drive: Clean 3 dB, os outros 4), Crunch A com cátodo 150 Hz, sag 0,4,
  `ressMax` 1,0; Lead A com cátodo 600 Hz, Miller 6/5,5/4,5 kHz, aperto 60/35 Hz; +2 dB no Crunch e no Lead.
  Medido com `--amp-corpo` (antes/depois no LEIA-ME). O Lead limpa um pouco menos com o volume da guitarra
  (o teste passou de 6 para 5 dB).
- O amp nativo já encosta ao limitador da saída (0,9) com o master a 0 dB e a coluna nativa (já no main). Os testes
  da coluna passaram a medir a -12 dB. Se o utilizador se queixar de «achatado», baixar o nível dos canais.
- Falta ouvir no PC: os três canais com guitarra, sobretudo o Drive de 5 a 10 e o Lead com o volume da guitarra.
- Canvas de design da interface aberto (artefacto «Tonedraw: interface»): à espera das marcas do utilizador.

## 06/12/2026: v0.51 — pedais abrem mais depressa, coluna no cartão, código limpo

- Segurar uma pílula 0,35 s (era 1 s) abre o pedal, com uma barra fina a encher em cima.
- As definições da coluna saíram do painel de baixo para o `CabCard` (ao lado do amp): LIGADO, IR do canal,
  Escolher IR, Importar IR, Sem IR, Nativa ›; no clássico também as IR dos outros canais e a coluna nativa.
- Limpeza do código morto da v0.50 (pedido do utilizador): reverb só Hall (`ReverbAlgoritmico`), delay só Digital,
  sem a Mola; Octaver sem Tom/Cor/duas abaixo/Trinco (teclado e MIDI seguram); Boost só Médios + os Agudos;
  Overdrive sem Extras/Graves/Qualidades (`process (…, voz, díodo, leve)`; 4x, ou 1x na poupança). Os parâmetros
  ficam (presos ao de origem pelo `sanitise`). Comparado com a v0.50 com o `--processa` (WAV a 24 bits, vários
  varrimentos): 0 diferenças em tudo. Os testes que mediam o tipo antigo contra o novo guardam os números de antes.
- Anotações do utilizador (06/12), feitas: Boost sem Foco (fica a 5, `comandosTirados`) e Agudos ±12 dB a 1,2 kHz
  (`fx::Prateleira`, que também serve o Overdrive); Tom do Overdrive mais largo (a 5 igual; passa-baixo 500 Hz–12 kHz
  + prateleira -6/+9 dB a 1,8 kHz); Octaver Clássico com os motores do Moderno (`OitavaGrave` com Cor 0,85 + dois
  passa-baixos a 900 Hz; o flip-flop saiu), pés do ecrã em trinco (teclado e MIDI seguram); lista do amp com
  AMP NATIVO / MODELO NAM / SEM AMP à vista (`NamPanel::atualizaFonte`). O Moderno do octaver ficou igual.
- **Cabos entre os pedais: descartados** (o utilizador, 06/12/2026: «descarta os cabos, esquece isso»). Não voltar a propor.
- Falta ver no PC: o cartão da coluna com o rato e no ecrã tátil, e as capturas do site (ainda com o cartão antigo);
  ouvir o Octaver Clássico novo, os Agudos do Boost e o Tom do Overdrive nos extremos; a lista do amp nova.

## 05/12/2026: v0.50 — cada pedal só com os comandos do desenho

- Saíram do ecrã (painel e «Todos os ajustes») os comandos que não estão nos desenhos aprovados: Octaver (Two down,
  Octave tone, Color, teclas), Boost (Type, Bass, Saturation, Mix, 9/18 V; fica Standout Mid), Delay (voz e Age; só
  Digital), Reverb (tipos, Damping, Shimmer; só **Hall**, agora o de origem), Overdrive (Bass, Mid, Freq, Tight, Mix,
  Supply, Quality). Cara do Overdrive redesenhada só com DRIVE/TONE/LEVEL (maqueta `pedais-A.html` no scratchpad,
  `exportar-juce.js` + `preparar-juce.py`).
- Os parâmetros ficam no estado, presos ao valor de origem: `PresetManager::tiraComandosDaV050` (no `sanitise`,
  lista em `comandosTirados`). Reverb de outro tipo → Hall com o Tamanho da mesma cauda (`tamanhoDoHall`, T60) e o
  pré-atraso do mesmo atraso total (a Mola com a Mistura × 0,44: ficava 7 dB mais forte); Fita/Analógico → Digital com corte de agudos 1,5 kHz / 1 kHz (medido: o corte
  do Digital só age da 2.ª repetição em diante, por isso o Analógico fica mais brilhante). O DSP ainda sabe fazer
  tudo (os testes antigos de som continuam); o código morto saiu na v0.51.
- Presets de fábrica renomeados: Pad Hall para o Hold, Delay Escuro com Ducking, Boost e Delay Escuro; os de Sala
  e Plate com o Tamanho do Hall da mesma cauda. Teste novo «v0.50: …» (cauda, brilho, valores de origem).
- Falta ver no PC com o rato e no ecrã tátil, e ouvir os presets antigos convertidos.

## 05/12/2026: v0.49 publicada (pedais desenhados, EQ de 7, só inglês)

- Plano aprovado em 4 partes: 1) parâmetros + migração dos presets (feita); 2) pedais desenhados no programa (feita);
  3) tudo em inglês, programa e site; 4) CI Windows, juntar ao `main`, Versão 0.49 e LEIA-ME.
- `PedalDesenhado` (Source/PedalDesenhado.*): os 9 pedais desenhados (imagens em `Source/Pedais/`, posições em
  `Source/PedaisDesenho.h`, gerado das maquetas — não editar à mão) com as partes vivas desenhadas pelo programa:
  botões 3D (21 posições), valores curtos («4.0 kHz», «25 %», «380 ms»), LEDs, chips, footswitches (Tap do delay,
  teclas de segurar do octaver), VU do compressor, visor e SYNC do delay, formas do tremolo, faders do EQ de 7.
  Os outros pedais das filas têm uma cara simples com os botões em grelha. Arrastar, roda, duplo clique repõe,
  clique direito MIDI learn, toque ≥ 44 px.
- Palco em L: o pedal aberto à esquerda, por baixo do amp (até 21,5 % da largura), filas à direita com as
  etiquetas ao alto; o painel de propriedades só com o que não está no pedal.
- Parte 3 feita: só inglês (programa e site), EQ só de 7 bandas (presets antigos migram), botões dos pedais iguais
  aos do amp (pedido do utilizador). **Para a 0.50** (o utilizador, 05/12/2026): tirar os comandos que saíram dos
  desenhos (Octaver: Two down, Octave tone, Color, Up key; Boost: Type, Bass, Saturation, Mix, 9/18 V; Delay:
  Digital/Tape/Analog, Age; Reverb: tipos, Damping, Shimmer — fica só **Hall**; Overdrive: só DRIVE, TONE, LEVEL,
  VOICE e DIODE, redesenhar o pedal sem BASS/MID/FREQ e tirar Tight, Mix, Supply e qualidade), medindo o som.
- Com um pedal aberto, o painel de baixo é só uma faixa (Tirar da cadeia, vozes, Todos os ajustes) e as filas
  crescem (o utilizador: «é para sair»). PR #68 junto ao main; Versão 0.49 e site publicados pelo GitHub.
- Falta ver no PC com o rato e no ecrã tátil. Por fazer, se o utilizador quiser:
  filas com cabos como na maqueta. PR #68 ainda aberto neste ramo; `git stash` com mudanças do site por repor.

## 04/12/2026: v0.49 — o Fuzz sai, por agora; propostas do painel em forma de pedal

- O utilizador: «elimina para já o efeito fuzz». `BactoneProcessor::fuzzDisponivel` (false; os testes ligam-no para os
  testes de som dele e as capturas desligam-no): fora de `pedaisDasFilas`/`naFilaDeOrigem`/`getNaFila`, não processa,
  latência 0, pad MIDI ignorado. Teste `testeSemFuzz`. Parâmetros e presets ficam (o som sem o fuzz).
- Afinador (o utilizador: «não se percebe bem»): setas de cada lado da nota, aperta/alivia, escala com números e
  zonas (TunerOverlay::paint e TunerTile::paint). As capturas correm os temporizadores 3 vezes (o ecrã do afinador
  às vezes não abria).
- **Por decidir pelo utilizador**: o painel de baixo com os parâmetros desenhados como um pedal, cada efeito com o seu
  (cor, nome, tipo de botões). Mandadas 3 maquetas (A deitado, B clássico de pé, C pedal + «ajustes finos») e uma
  galeria de cores; ele afinou o pedido: o ecrã como está (as duas filas à vista), mas o painel do pedal escolhido
  à esquerda em vez de em baixo. Maquetas K (pedal da altura toda à esquerda) e L (amp em cima a toda a largura,
  pedal por baixo à esquerda das filas); nada implementado até ele escolher.
- **Maquetas em curso (05/12/2026, só desenho; o utilizador: «vamos só trabalhar no preview, depois instalas»)**,
  no canvas de Design do claude.ai: ecrã L (amp premium em cima, pedal escolhido à esquerda, filas com cabos,
  Looper fora da fila num botão ao lado do Live mode) e os 9 pedais, cada um com o seu aspeto, logótipo tonedraw
  pequeno, parafusos Phillips, cantos de 14 px, espessura por baixo e o ícone discreto no interruptor.
  Decidido até agora: **botão** «cromado clássico» com a saia lisa (cinza só, sem reflexos), a tampa preta estriada
  do tamanho da saia interior, sem brilho, ponteiro branco, escala 0–10 impressa (só marcas nos pequenos);
  **rótulos em Jost**; **Seven Sisters** («7 BAND EQUALIZER»; fundo preto, tudo em cinza claro, só as 7 bandas
  100–6.4k, sem Nível nem 5/10 bandas; logótipo: serra de 7 picos que acaba em onda de som; aviso: há uma linha de pedais
  Seven Sisters da Red Witch); **Chunky Brother Octaver** (verde-escuro, só o nome, sem desenho: o puto saiu a pedido do utilizador; só DOWN, UP e DRY: sem TONE nem COLOR); **Promnesia Delay** (o utilizador, 05/12/2026; «STEREO DIGITAL DELAY») na linha do
  EQ (cinza, nome em baixo com os ecos): um só tipo, **digital limpo em estéreo com ping-pong**, o mesmo do Rabea X (tirado
  dos parâmetros dos presets dele); MIX, FEEDBACK, TIME, LOW CUT, HIGH CUT, PING-PONG, DUCKING, SYNC, BYPASS e TAP
  (sem AGE nem modos fita/analógico); **Spark Plug Boost** (vermelho-vinho brilhante, letras creme; «Spark Plug» manuscrito de
  letreiro de garagem (Mr Dafoe, letra 1 das 8 mostradas) e «BOOST» entre filetes; vela em banda desenhada com explosão, num círculo, desenho
  nosso): só LEVEL, TONE e FOCUS (sem TYPE; um boost limpo com realce de médios, o FOCUS muda onde fica o realce, o
  TONE os agudos) — saem os tipos e os graves/agudos/saturação/mistura/alimentação da 0.48;
  **Syncope Tremolo** (cinza claro brilhante, nome manuscrito com o ECG; ao implementar, sincronizar com o TAP);
  Boost com os botões cromados como os outros. **Narcissist** («FOCUS POINT REVERB» pequeno por baixo; o utilizador, 05/12/2026; azul-escuro brilhante e liso, ondas com o reflexo como na água; procurados na net os dois nomes: não há pedal nem plugin com eles, o mais parecido é o Soft Focus da Catalinbread; um só reverb algorítmico em estéreo, entre plate e hall, cauda densa com leve modulação — o Rabea X também tem um só tipo: DECAY, MIX, PRE-DELAY, LOW CUT, HIGH CUT, e os interruptores BYPASS e FREEZE (segura a cauda); saem ROOM/PLATE/HALL/SPRING, ROOM e DAMPING). Compressor (**Smart Torque Compressor** (nome do utilizador, 05/12/2026, depois de Straitjacket; design da proposta 2 de 4: preto e cobre, VU com luz âmbar por trás, LED âmbar; botões o maior que cabe; procurados na net os dois nomes: não há compressor com eles; há plugins «smart» — Sonible smart:comp, Klevgrand Korvpressor),
  Octaver, Overdrive (**Panic Attack Overdrive**, o utilizador, 05/12/2026: «quero nesta onda, decididamente» — estilo realista com a ilustração que ele fez no Gemini (cara em pânico, mãos, título pintado) em cima, ilustração a toda a largura até às mãos, caixa escura gasta, e os botões, o footswitch e o LED iguais aos da imagem do Gemini (recortados dela na maqueta; os 6 botões rodam inteiros, maiores e escurecidos a pedido dele); versão atual da maqueta: a imagem do Gemini inteira é a caixa (nada cortado), os nossos 3 botões no sítio dos dela com escala 0–10 à volta, como nos outros pedais; **o overdrive fica com DRIVE, TONE, LEVEL, VOICE e DIODE** (o utilizador, 05/12/2026: BASS, MID e FREQ saem do programa quando se implementar); véu preto por cima da imagem para os botões se verem; nomes dos botões e linha de baixo da imagem apagados (texturas da própria caixa) e escritos por nós; logótipo tonedraw em baixo; os seletores VOICE (SMOOTH/MID/TRANSP./CLASSIC/CUT) e DIODE (SILICON/GERMANIUM/LED/ASYM.) passaram a botões rotativos ao lado do footswitch; a imagem que mandou só tem 356 px de largura, falta o original em alta resolução; antes esteve laranja queimado, depois de Midlife Crisis; procurados na net: não há pedal com nenhum dos dois; há uma marca Panic Pedals, sem produtos listados); Chorus: **Peer Pressure Chorus** (o utilizador, 05/12/2026; procurado na net, sem pedal com esse nome), «Peer / Pressure» à mão em duas linhas, «CHORUS» pequeno; letra por escolher entre Damion, Satisfy e Kaushan Script (laranja liso, sem furos) e Reverb redesenhados na mesma linha (botões em cima, nome em
  Jost em baixo com um desenho da forma de onda; parâmetros iguais). Todos os interruptores iguais e à mesma altura,
  LED à esquerda; parafusos Phillips novos. **Sem valores por baixo dos botões** (o utilizador: «já se vê para onde
  aponta o knob»); os números dos faders do EQ ficam. Ainda por aprovar no todo antes de passar ao programa.
  **Os parâmetros que ficarem nos pedais desenhados são os que o programa vai ter** (o utilizador, 05/12/2026): ao
  implementar, tirar do programa o que saiu do desenho (ex.: TONE e COLOR do octaver, Nível e 5/10 bandas do EQ).
  **Mais recente (05/12/2026, à noite; manda sobre o que está acima):** botões em **3D** (three.js, a partir de uma
  foto do utilizador: alumínio anodizado preto, topo torneado, saia serrilhada, risco cobre; 21 posições), **sem
  escala** e com o **valor atual por baixo** nas unidades do parâmetro (Hz, ms, %, dB; ideia do ecrã do amp do
  programa, que o utilizador acha «impecável»), nome por cima. Overdrive de volta à versão cobre com a onda (a imagem do
  Gemini saiu; comandos ainda os de antes: falta pôr DRIVE, TONE, LEVEL, VOICE e DIODE). Octaver **bege**, letra
  técnica larga (Michroma, 15 % mais grossa). Chorus **verde**, botões em cima (RATE, DEPTH, MIX),
  moldura dupla fina com «Because you have to have a» pequeno e **«CHORUS»** grande (Oswald 600, creme) e três linhas
  finas desencontradas por baixo. Footswitch do Panic Attack (imagem do Gemini, espelhado e sem cor) em todos.
  **Textura de metal escovado** em todos os pedais (aprovada, 05/12/2026): feita de raiz (riscos horizontais, cinzento
  médio), por cima do fundo em «soft-light» a meia força, só na caixa (não nas letras, botões nem footswitch); a cor
  média muda < 1 ΔE em cada pedal. **Designs aprovados** («podes avançar com estes designs»); a pré-visualização da
  interface toda, a funcionar, também foi vista. A seguir: passar tudo ao programa (parâmetros novos com migração dos
  presets, aspeto dos pedais, tudo em inglês) e a versão 0.49.
- **Tudo só em inglês** (o utilizador, 05/12/2026: «sempre e só em inglês… site, programa e tudo, quando avançares»):
  os pedais das maquetas já estão; ao implementar, a interface do programa e o site passam a só inglês (sem o PT).

## 04/12/2026: v0.48 — Boost de alta qualidade com mais opções

- O utilizador: «tenta melhorar o boost, quero um boost de alta qualidade com várias opções». `fx::BoostMais` (Pedais.h/.cpp):
  `processSaturacao` (depois dos filtros do tipo, antes do Nível; curvas simétrica/FET/germânio, ADAA a 4x com
  `juce::dsp::Oversampling`, 6 amostras de atraso só com ela a entrar, não ditas ao anfitrião) e `processTomEMistura`
  (Graves/Agudos, Mistura com o som guardado por `guardaSeco`). Tipos 5–8 no `updateBoost` (trims medidos);
  parâmetros novos no fim do layout: `boost_bass`, `boost_treble`, `boost_drive`, `boost_mix`, `boost_supply`.
- Testes em `Testes/TesteBoost.h` (`--boost`). **Por ouvir num PC**: os tipos novos e a Saturação com guitarra. Por fazer
  (mudaria o som dos presets): a saturação do topo do Nível (> 12 dB) também a 4x.

## 04/12/2026: v0.47 — octaver com bom seguimento monofónico; botões dos pedais a meio

- Octaver (o utilizador: «o tracking é fraco»; usa os dois modos, polifonia esquecida): Clássico com relógio por
  passa-baixo de 4.ª ordem à nota (`notaGrave` de três detetores, `curto` = LivePitch de 12 ms), volume a seguir a
  guitarra (`classicGain` 0,64); LivePitch com histerese de saltos (3 análises). Números em docs/dsp/02-octaver.md.
- Botões dos pedais a 50 % (`botoesAMeio()`, `valoresDeAntes()`; `sanitise` dá o valor de antes a estados/presets
  que não o têm; presets de fábrica com os de antes; no programa, uma vez, `botoesAMeioNoPrograma` com a marca
  `botoesAMeio`). Os testes de som correm com `botoesComoAntes`; `testeBotoesAMeio` testa o resto.
- **Por ouvir num PC**: o octaver com guitarra; os volumes dos pedais com os botões a meio (Boost +12 dB, Arpejo −20 dB).
  O estado grava-se ao fechar o programa (JUCE); se rebentar, perde-se o que mudou nessa vez.

## 04/12/2026: v0.46 — amp nativo afinado contra NAM (menos brilho, mais corpo)

- O utilizador achou o amp nativo brilhante. Mandou 7 DI (guitarra com humbucker na ponte), os NAM e as IR dele:
  ficam só na sessão (nunca no git). `--compara-nam` contra o Clean/Crunch/Lead de que gosta: Clean A e Crunch A sem
  condensador de brilho, Crunch A com o 2.º andar desacoplado, Lead A com médios cavados (tone stack 20k/47k/68n/68n,
  passa-altos 100/50 Hz, `potGanho` 5,5×). Volumes, ruído e `nivelTipo` acertados; o teste do brilho passou às B.
- Margens apertadas no Lead A (americano distorce menos por ~0,05 dB, limpa 6,2 dB com -20 dB): se o Windows falhar,
  é aí. **Por ouvir**: com a guitarra dele; o Crunch com Drive alto ficou mais escuro do que a captura (Treble sobe).

## 04/12/2026: v0.45 — amp nativo mais real (seguidor de cátodo, retificador, tipos de potência, breakup da coluna)

- `AmpNativo`: seguidor de cátodo (Crunch/Lead, `Seguidor`, ADAA 1.ª ordem + pré-ênfase), andar de potência em
  `Potencia` (dois, com crossfade de 40 ms), `amp_rectifier` e `amp_power_type` (no fim do layout; o 1.º de cada é o
  de sempre), `andarDuro` (Crunch B: 2.º andar a 4x na poupança, `Dobro`/`andaA4x`). `ColunaNativa`: `Ajustes::breakup`
  ("b=" no texto), `Breakup` no desenho, vizinhos com 2 polos e atraso compensado. `--amp-real` nos testes.
- ASan não corrido aqui (disco cheio no ambiente); correr o fluxo «Memória». **Por ouvir num PC**: o seguidor no
  Crunch/Lead, retificador e tipos com guitarra, o breakup com o botão alto, a 4x12 de longe.

## 03/12/2026: v0.44 — coluna nativa (6 colunas, 3 altifalantes, até 3 micros)

- `ColunaNativa.*` (DSP: biquads + atrasos, `Caixa` sem trincos, crossfade entre dois motores), `ColunaNativaProcessador.cpp`
  (`colunaN` no estado e nos presets; `cabineQuer` 0/1 IR/2 nativa; crossfade IR <-> nativa), `ColunaNativaPainel.*` (painel
  com o altifalante desenhado). Presets de fábrica do amp nativo com `Factory::coluna` (marca `colunaFabrica`), masters
  Blues −3,0 e Alto Ganho −0,5. Testes em `Testes/TesteColunaNativa.h` (`--coluna`). Doc `docs/dsp/07-coluna-nativa.md`.
- **Por ouvir num PC com guitarra**: cada coluna/altifalante/micro, o pente de 2-3 micros, a 4x12 a 30 cm (pente com os
  vizinhos nos médios), a sala, o volume contra as IR dele, e arrastar os micros no ecrã tátil.

## 03/12/2026: v0.43 — polimento do amp nativo (painel, traduções, poupança, Drive baixo, latência opcional)

- Painel dos canais: `Item::grupo` e `EffectPanel` com faixa de grupos e grelha que rola (`vista`/`grelha`, estreito
  < 700 px); `tiraDoCanal` tira os `amp_*` sem o nativo e o gate fora do Lead; nomes por `T` (`setNomesDaInterface`).
- `AmpNativo`: andares à taxa de fora sem ADAA (`Andar::direto`), FIR de correção tirado; Drive < 4 numa curva de
  Hermite em log (`posicaoDrive`). Processador: `setNativeLatencyCompensation` (definições de áudio, menu Desempenho).
- Aliasing 2x continua −51 dB (Crunch B); objetivo −58 não atingido. **Por ouvir/testar no Windows**: o Drive baixo,
  os agudos na poupança, a opção de latência num programa de gravação, o painel num ecrã tátil estreito.

## 03/12/2026: v0.42 — amp nativo melhor (potência, dinâmica, variações A/B, ruído, boost e gate, poupança)

- `AmpNativo`: ADAA de 2.ª ordem (triodos e push-pull, tabela com F e F2 exatas), andar de potência com transformador
  que satura nos graves, cruzamento push-pull e carga da coluna (3.ª ordem, bilinear) dentro da NFB; Lead com
  passa-altos em série (`apertoHz`) e blocking medido; condensador de brilho no Drive (Clean/Crunch). 4 presets de
  fábrica com o nativo (`Factory::nativo`, marca `nativoFabrica` no ficheiro, passa a `nativoN` no `load`).
  Latência (6 amostras) estudada e deixada sem reportar (ver `docs/dsp/05-amp-nativo.md`).
- 2.ª ronda: variações A/B por canal (`nativoVarN` no estado, amps por variação no processador, cruzamento),
  `amp_hiss`/`amp_hum`, `amp_boost`/`amp_boost_level`, `amp_gate`/`amp_gate_thresh` (no fim, desligados) e a
  poupança com o 1.º andar à taxa de fora (`foraAte`, FIR de correção; 4x igual amostra a amostra).
- **Por ouvir num PC com guitarra**: as variações B, o chiado/zumbido, o boost e o gate do Lead; o novo andar de potência (graves com o transformador, a coluna, Presença e
  Ressonância), o Lead a limpar com o volume, o brilho com o Drive baixo, os ~10 dB a menos com o Drive a 0, os 4
  presets novos com uma IR, e o CPU do Lead (~230-250 µs a 4x) no portátil fraco.
## 03/12/2026: v0.42 — ferramentas para afinar o amp nativo

- `Testes/ComparaAmp.h` (só a API pública do `ampnativo::Amp` e do `NamModel`): `BactoneTeste --compara-nam
  modelo.nam --canal clean|crunch|lead [--ir|--ir-nativo] [--afinar]` (resposta em terços de oitava, harmónicos,
  compressão, ataque; relatório markdown com distância em dB e o Master; procura determinística dos sete botões) e
  `--escuta [--di] [--nam] [--ir]` (cinco frases fixas por canal, WAV 48 kHz/24 bits a -23 dB K, `LEIA-ME.txt`).
  Testes das contas («comparar amps: …», «escuta: …»). Documentação `docs/dsp/06-comparar-e-escutar.md`.
- **Por fazer no PC**: correr o `--compara-nam --afinar` com os NAM dele (os de exemplo do NAM são de alto ganho e
  dizem pouco) e o `--escuta` com uma IR e com a DI de referência, e ouvir as frases (o vibrato e o bend da
  guitarra sintética nunca foram ouvidos); ver os caminhos com acentos/espaços no PowerShell.

## 03/12/2026: v0.41 — amp nativo com três canais (NAM ou nativo em cada canal)

- `Source/AmpNativo.*` (`ampnativo::Amp`, canais Clean/Crunch/Lead): triodos de Koren em tabela com ADAA, bias
  shift, tone stack de Yeh e Smith, andar de potência com sag e NFB; 4x (2x na poupança). No processador:
  `setNativeAmp`/`isNativeAmp`, propriedade `nativoN` no estado (não é parâmetro: os presets de fábrica deixam-no
  como está e os antigos com modelos desligam-no), crossfade de 40 ms (`processAmp`/`processNam`/`processNativo`),
  parâmetros `amp_presence`/`amp_depth`/`amp_power` no fim. A latência dele (6 amostras) não se diz ao anfitrião.
  Interface: «AMP NATIVO» na lista dos modelos, no menu do amp e no «Ajustar ›» do canal. Testes `--amp-nativo`;
  documentação `docs/dsp/05-amp-nativo.md`.
- **Por ouvir num PC com guitarra**: o som dos três canais (acertados só com a guitarra sintética), a dinâmica
  do Crunch com o volume da guitarra, a Presença/Ressonância/Potência, o crossfade NAM ↔ Nativo a tocar, e o CPU
  no portátil fraco (Octave HS1).

## 02/12/2026: v0.40 — Overdrive com menos aliasing e a limpar com o volume

- `od_quality`: Normal (0, a de origem) a 4x, Alta 8x, Máxima 16x, Leve (3, nova, no fim) = o 1x de antes; a poupança
  de CPU passa o Overdrive à Leve (`BactoneProcessor::qualidadeOd`, `fx::Overdrive::qualidadeDoParametro`). Aliasing
  com o Drive a 10: -31..-39 → -57..-81 dB; latência 6 amostras, sempre dita. Díodos com Newton a partir da amostra
  anterior. Curva A no Drive do Clássico e andar de ganho do circuito no Corte duro (limpam 10-11 dB a -20 dB).
  `od_supply` 9 V / 18 V (só as vozes de curva mudam). Testes: `--overdrive`, `--od-dinamica`.
- **Por ouvir num PC**: a Normal a 4x no portátil fraco (Octave HS1; se estalar, Leve ou a poupança), o Clássico e o
  Corte duro a meio do Drive (menos ganho do que antes) e a limpar com o volume de uma guitarra a sério, os 18 V, e
  as 6 amostras de latência num anfitrião (presets antigos passam a dizer latência mesmo com o Overdrive desligado).

## 02/12/2026: v0.39 (PR #48) — Tone3000 dentro do programa (fase 2, escalão gratuito)

- `Source/Tone3000.*` (PKCE com aleatório do sistema, loopback em 127.0.0.1 com porta efémera e 5 min, cliente com
  renovação/401/429, descarga com Bearer que não segue para outros servidores, tokens com DPAPI em
  `Documentos\Tonedraw\tone3000.dat`, pasta `Tone3000/<criador>/<título>/` + `.tone3000.json`) e
  `Source/Tone3000Painel.*` (entrar, Select flow para modelos e IR, listas Favoritos/Descarregados/Os meus/Em alta/
  Novos, ficha com licença, cabine e categoria, descarregar e usar no canal). Chave publicável na opção do CMake
  `TONEDRAW_T3K_KEY`. Testes com servidor falso (`--tone3000`); capturas `--painel TONE3000[-ENTRAR|-ESPERA|-FICHA|-PRONTO]`.
- **Por ver num Windows com rede** (aqui não se chega ao tone3000.com): o login real (o browser volta ao 127.0.0.1;
  a firewall do Windows ou um antivírus podem perguntar ou bloquear a porta), a troca do código e a renovação com
  a API real, o Select flow a devolver o `tone_id`, os campos reais das listas/ficheiros, a descarga real (o
  `model_url` é deste servidor? redireciona para outro?), a DPAPI (gravar, ler, outro utilizador não lê) e o
  WinINet com 4xx/redirecionamentos (os testes correm no JUCE de Linux, sem curl).
- **Por confirmar com a API real**: se o Select flow aceita os A1 e os A2 juntos (hoje pede `architecture=2`; os
  ficheiros pedem-se duas vezes, sem e com `architecture=2`); os valores de `gear` das IR (`cab`); o texto exato dos
  «Design Requirements» (avatar: hoje um disco com a inicial, sem descarregar imagens). Fase dos presets com `tone_id`: por fazer.

## 02/12/2026: v0.38 publicada
O amp e a coluna «Ler ao longe» (proposta 6 dos redesenhos) passam a ser o aspeto de origem; o de antes fica em Estilo › Amp e coluna › Clássico. Por ver no Windows: ler a faixa com o portátil no chão, tocar com o dedo nos canais pequenos, nas setas e no «Ajustar ›», e a letra Black estreitada.

## 02/12/2026 (sessão na nuvem, ramo `trabalho/amp-longe`): amp e coluna «Ler ao longe»

- Aspeto de origem da zona de cima (`AmpCombo::setLonge`, `CabCard::setLonge`, `ChipButton::longe`, `AmpKnob::longe`,
  `desenhaBotaoLonge`, cores em `stage::longe`); o de antes fica em Estilo › Amp e coluna › Clássico
  (`Disposicao::vistaAmp`, `StageView::setVistaAmp`). Testes: `cortados()` dos dois cartões de 1000 x 660 a 1600 x 940.
- **Por ver no Windows**: a letra do nome do canal (Source Sans Black estreitada, não Anton/Impact) e os valores (não
  há letra mono dentro do programa) com o portátil no chão; tocar nos canais pequenos e no «Ajustar ›» com o dedo.

## 01/12/2026: v0.37 publicada

- Junta a fase 3 do ecrã novo, os reparos depois da v0.36 e os nomes em inglês por omissão.

## 01/12/2026 (sessão na nuvem, ramo `trabalho/nomes-en`): pedais e parâmetros em inglês por omissão

- Nomes de pedais, parâmetros e vozes por `lingua::N()` (inglês salvo a preferência «Pedais e parâmetros em português» do
  menu Estilo, `Lingua.txt` 2.ª linha `nomes: pt`); anfitrião VST3 e MIDI learn por `lingua::dosNomes()`. **Por ver no
  Windows**: os nomes num anfitrião VST3 depois de mudar a preferência (só ao reabrir o plugin).

## 01/12/2026 (sessão na nuvem, ramo `trabalho/fase3`): ecrã novo, fase 3

- Looper com quatro botões grandes (`BotaoLooper` no `PainelPropriedades`), modo de um só botão MIDI (`loop_1btn`,
  `loop_btn` aprendível; `loop::BotaoUnico`: toque = ciclo, 2 toques param, segurar 1 s desfaz / 2 s apaga), camadas no looper.
- Coluna pelos altifalantes da IR (`Source/Coluna.*`: nome, pastas, metadados WAV; sem pistas 4x12; sem IR vazia).
- Sete estilos de potenciómetro (`desenhaBotao (…, estilo)`, `Disposicao::potAmp`/`potPedais`, menu Estilo).
  Capturas: `--pot amp,pedais`, `--ir-nome "Nome 2x12"`, `--looper`.
- **Por ver no Windows**: os botões do Looper com o dedo (agem ao carregar), o modo de um só botão com um pedal MIDI a sério
  (o duplo toque a 0,4 s e o segurar com pedais que mandam/não mandam o largar), os estilos de potenciómetro no ecrã a sério
  (o anel de LED nos botões pequenos dos pedais) e a coluna com IR reais (nomes e metadados).

## 01/12/2026 (sessão na nuvem, ramo `trabalho/reparos`): reparos depois da v0.36

- `--captura --param` desconhecido já não rebenta. Textos: «On/Off» dos interruptores, «MODO CONCERTO» → «LIVE MODE».
  Ficam em inglês em PT, de propósito ou por decidir: GATE/DRIVE/BASS/MID/TREBLE/MASTER no amp (da especificação),
  SPEAKER OUT, OUTPUT, TAP/BPM, STROBE, PATCHES, Presets, Setlist, Live mode. «TOOLS» já não aparece (só no `Lingua.cpp`).
- Arpejador em frente: o gate ouve também o arpejo (`gateChave`). Volumes medidos só com a guitarra sintética e um modelo
  linear: **por ouvir** com um modelo NAM a sério.
- Ruído (-90 e -80 dBFS à entrada, presets de fábrica): sem defeitos; números no relatório do ramo. Repinturas: só o que
  muda (afinador, medidores, estado). `--desenho` mede com `xvfb-run` (precisa dos átomos do gestor de janelas).

## 01/12/2026 (sessão na nuvem, ramo `trabalho/site-036`): site para a v0.36

- Capturas novas do ecrã novo (`--ambiente ambar|grafite|creme`, `--abre OVERDRIVE|EQ`): `palco-ambar|grafite|creme|eq`,
  `palco-modelos|ruido|tremolo` refeitas (EN e `-pt`), `palco.png` e `partilha.png` novas; saíram as dos estilos e temas.
  Secção «Um só ecrã» com os três ambientes, «Novo na 0.36», textos de 4 lugares/temas/estilos corrigidos. `estilo.css?v=5`.
- Nota: `--param` com um id que não existe rebenta o `BactoneTeste --captura` (o EQ é `geq_on`, não `eq_on`).

## 01/12/2026 (sessão na nuvem, ramo `trabalho/ecra-novo`): ecrã novo, fases 1 e 2 (v0.36)

- `Palco.*` reescrito para o ecrã de `docs/ui/ecra-novo` (cabeçalho com ferramentas e patch, amp + coluna com cabo, filas
  de pílulas até 5 por fila, painel de propriedades, barra). Saíram estilos, temas, modo Editar e mosaicos (lista no
  LEIA-ME). `Disposicao` só guarda o ambiente e a poupança. Letra Source Sans 3 em BinaryData (`Source/Letras`).
- Pedais nas filas: `naFila` no estado (`BactoneProcessor::getNaFila`/`setNaFila`/`filaDe`); ordem em 24 bytes com seqlock
  (`OrdemAtomica`); Synth/Arpeggiator na ordem, Phaser/Univibe no loop; estados sem `ordemV` = ordem de antes.
- Patches: `StageView::abreGravar`/`gravaPatch`/`nomeSugerido`, `PresetPanel`, `PresetManager::rename`, Ctrl+S no editor.
- **Por ver no Windows**: o toque longo e o arrastar com o dedo no ecrã tátil (sem menu de contexto), a letra Source Sans
  3 (BinaryData) a pintar, a janela a 1600 x 940 e redimensionada, as caixas do JUCE (mudar o nome, apagar) com as cores
  dos ambientes, Ctrl+S num anfitrião VST3, e ouvir o arpejador em frente (passa pelo amp; os volumes não foram acertados
  para aí).

## 01/12/2026 (sessão na nuvem, ramo `trabalho/afinador-ajuda`): afinador, ajuda e poupança de CPU (v0.35)

- **Afinador** (`tuner::PitchTracker`): YIN pela FFT + afinação a k períodos com janela de períodos inteiros (≤ 0,16 cents
  nos testes, 31 Hz a 1 kHz); 14 afinações (as 6 de antes com o mesmo número; `tuner_tuning` passou a fader no painel por ter
  mais de 6). Ecrã inteiro: AGULHA | STROBE (3 faixas), setas da afinação e do Lá, cordas, nota alvo. `--afinador-medidas`.
- **Ajuda**: `Source/Ajuda.cpp` (PT/EN por chave do painel e id do parâmetro); «?» no `EffectPanel` (`setAjuda`, `CaixaAjuda`)
  e tooltip em cada `ParamCard`. Pedais novos precisam de linhas lá (o teste «ajuda: todos os painéis…» lista os que faltam).
- **Poupança de CPU**: `BactoneProcessor::setPoupanca` (Qualidade efetiva Normal, Mola com um tanque), `Disposicao::poupanca`
  / `poupancaSugerida`, editor a 10 Hz. Só se aplica com a janela aberta (num anfitrião com o plugin fechado fica desligada).
- **Por ver no Windows**: o afinador com a guitarra a sério (estabilidade da leitura, o strobe a 60 fps), as letras da caixa da
  ajuda (Segoe UI) e os tooltips, a pergunta da poupança, e o CPU real num portátil com NAM.

## 01/12/2026 (sessão na nuvem, ramo `trabalho/pedais-mover`): pedais de uma fila para a outra

- A ordem das duas cadeias num só `uint64` (`ordemPedida`/`ordemSoa`, 4 bits por pedal, 0xF entre cadeias; índice = os da
  frente e depois os do loop, `numPedaisMoveis` ≤ 14: 9 + 5 hoje, 16 x 4 bits, cheio). `setPedalOrder(c, ids)` tira os ids da outra cadeia; `setPedalOrders`,
  `getPedalChain`. Um pedal da frente no loop depois do chorus ou do flanger limpa o `chorusSide` (soma em mono); o chorus e o
  flanger em frente idem (mono); o tremolo e o slicer deixam o estéreo passar. Juntado ao main da v0.34 (os 4 pedais novos
  também mudam de fila; «MELHOR EM FRENTE» no octaver, pitch e auto-wah no loop).
  Mais pedais: a codificação está cheia (14); outro pedal obriga a mudar o formato (por exemplo 2 x uint64).
- Palco: `disposicao::zonaPermitida`/`mudaDeFila`, `Disposicao::move(…, zona)`, `zonaAtual`; `trazOrdemDoSom` muda o mosaico
  de fila; `Tile::aviso` (etiqueta). Capturas: `BactoneTeste --captura … --ordem "FRENTE,…|LOOP,…"`.
- **Por ver no Windows**: arrastar com o rato e o dedo entre as filas nos três estilos, e ouvir o overdrive/fuzz no loop
  (depois do modelo; os volumes não foram acertados para lá) e a soma em mono depois do chorus.

## 30/11/2026 (sessão na nuvem, ramo `trabalho/site`): presets novos e site com o amp novo

- 8 presets de fábrica novos (`PresetManager::factoryList`, nomes EN no `Lingua.cpp`) para o gate Auto, os dois Octaver,
  shimmer, delay Fita/Analógico com ducking, EQ em POST, Boost Cozy e compressor em paralelo. Teste novo dos volumes (±2 dB
  da mediana, sem o ganho do Boost). O «Lead com Delay» estava no limite (+2,0 dB): Master -0,5.
- Site: capturas novas (EN na raiz, `*-pt.webp` no `/pt/`), mostra de 4 temas, `partilha.png` nova, textos acertados.
- **Por ouvir com guitarra**: os presets novos com modelos NAM a sério (sobretudo os volumes do Boost Cozy e do Baixo).
- Visto nas capturas: na Cadeia a 1600 px o «AJUSTAR ›» dos pedais estreitos fica por cima do LED; em PT ficam em inglês
  «TOOLS» e «Live mode».

## 30/11/2026 (sessão na nuvem, ramo `trabalho/pedais-novos`): Flanger, Auto-wah, Pitch e Slicer (por juntar)

- Quatro pedais em `Source/Pedais.*` (`fx::Flanger`, `fx::AutoWah`, `fx::PitchShifter`, `fx::Slicer`); o Pitch usa o
  `NaturalOctave` generalizado (`setRatio`, salto para a frente com correlação). Parâmetros `flanger_*`, `awah_*`,
  `pitch_*`, `slicer_*` no fim do layout; teclas I, O (frente) e J, K (loop); ordem do som a 4 bits por lugar (uint64).
  Testes em `Testes/TestePedaisNovos.h` (`--pedais-novos`).
- **Por ouvir**: o Pitch (recaída das vozes acima no início das notas, agudos nos saltos das abaixo), o Auto-wah com
  palhetada a sério, e os volumes contra a DI de referência (só medidos com a guitarra sintética).

## 30/11/2026 (sessão na nuvem, ramo `trabalho/amp`): v0.33 — amp redesenhado e 15 temas

- **Amp «painel limpo»** (`AmpCombo`, escolhido entre três propostas): canais em pílulas na faixa do AJUSTAR, visor a toda a
  largura (modelo, IR com o aviso da cabine como etiqueta, `NamNav` com `semSetas`), seis botões grandes (`AmpKnob::diametro`,
  ~60–70 px). A linha do amp sobe na Cadeia (≥ 262 px) e na Pedaleira baixa (0,86 dos pedais).
- **Temas** (`tema::todas()` no `Palco.cpp`, nomes em `disposicao::temas()`, pela mesma ordem): cada um tem as cores de dentro
  (bg, surface, fg…) e as do ambiente (`colours::fundo`, `zona`, `zonaLinha`, `texFundo`, `mutFundo`, `contorno`, sombra,
  brilho, tinta, `raioCartao`), e enfeites (textura velcro/madeira, tolex no amp, zonas afundadas, `corDoPedal`).
  Estilo › TEMA, setas ‹ › no cabeçalho, tecla M (Shift+M). Guardado em `Palco.json` (`tema`).
- **Por ver no Windows**: as letras Impact/Consolas no amp novo e nos temas, o toque nas pílulas e nas setas, as janelas de
  pergunta com as cores do tema (só se mudou o LookAndFeel), e o CPU da textura do fundo (um ladrilho guardado).

## 30/11/2026 (sessão na nuvem): v0.32 — Octaver Clássico e Moderno

- A pedido do utilizador, o Octaver ficou com **dois modos** (sem acordes): Clássico (o divisor, sem degrau, sem a
  fundamental na oitava acima, volume certo nas agudas) e Moderno (`fx::OitavaGrave`: SVF em quadratura a 0,75 x a nota,
  fase ÷ 2, volume da guitarra com a fundamental como confiança; acima, o Natural com saltos por WSOLA). Notas do YIN e
  de `fx::PeriodoRapido`. Parâmetros novos `oct_down2`, `oct_color`; `oct_mode` com 2 valores (1 a 3 antigos → Moderno).
  Saíram `ChordOctave` e `PolyOctave`.
- Medidas em `Testes/TesteOitava.h` (`--oitava-medidas`). Por cumprir: a oitava acima do Moderno recai até -17 dB nos
  primeiros ~15 ms das notas graves (a linha de atraso precisa de um período de história); a recaída da -1 no Sol3 é
  -10 dB (objetivo -9); o legato da +1 tem 13 % de janelas más (objetivo 8 %).
- **Por ouvir com guitarra**: o Moderno com a Les Paul (Cor, notas a morrer, legato rápido, bends), o Clássico ao lado
  do de antes, e os volumes (acertados a meio caminho entre a guitarra sintética e a DI de referência).

## 30/11/2026 (sessão na nuvem, ramo `trabalho/gate-auto`): v0.31 — gate com limiar automático

- `gate_auto` (por omissão ligado; estados de antes sem ele → desligado, em `PresetManager::sanitise`). `fx::NoiseGate`:
  seguidor do piso sobre o envelope do gate, de 250 em 250 ms com o último segundo (sobe só com ruído estável, sem
  palhetadas, com agudos e picos de ruído; 8 dB/s; desce logo; teto -35). Limiar = max (botão, sugerido para o piso).
  O painel do Gate mostra «AUTO: RUÍDO … · ABRE A …». Testes «gate Auto» (`BactoneTeste --gate-auto` corre só esses).
- **Por ouvir com a guitarra**: se o Auto acerta com a placa a sério (a Les Paul, com e sem o filtro de zumbido), se
  algum som parado (nota com EBow, feedback, um pad do synth à entrada?) o faz subir, e o painel com o piso.

## 30/11/2026: v0.30 — pedidos pequenos

- Lista dos modelos sem «Pastas» (`Pastas::getNumRows` = 6); «Concerto» → «Live mode»; o Palco abre sempre na Pedaleira (no construtor do `StageView`); o afinador lê sempre (`PluginEditor`), ligá-lo só silencia.

## 30/11/2026 (sessão na nuvem, ramo `trabalho/v029`): v0.29 — categorias, «Ligar a guitarra», amp e EQ, ordem dos pedais

- Lista dos modelos NAM por **Limpo / Crunch / Distorcido** (tone_type, depois palavras no nome; `.categorias` com a escolha
  do utilizador; clique direito ou toque longo). Pastas recolhidas por baixo.
- **«Ligar a guitarra»** (`Source/PrimeiraVez.*`, só no programa): 6 passos com visto; abre na 1.ª vez, sem placa ou com a
  entrada calada; botão no cabeçalho; som de teste (`tocaSomDeTeste`).
- **Amp sem pega nem pés**, a encher o mosaico; EQ com 30 % da linha e a mesma altura; fichas dentro da caixa.
- **EQ em FRENTE | LOOP | POST** (`geq_pos` 2 = POST, depois do reverb, estéreo com `graphicEqR`).
- **Arrastar pedais** fora do modo Editar; a ordem dos mosaicos é a ordem do som (`ordemFrente`/`ordemLoop` no estado; presets
  antigos = ordem de sempre). No loop só trocam EQ paramétrico, chorus e tremolo; delay e reverb ficam no fim. Frente ↔ loop não.
- **Por ver no Windows**: a lista «Ligar a guitarra» com uma placa a sério (ASIO, a latência que a placa diz, abrir as definições,
  o som de teste nos auscultadores), o toque longo no ecrã tátil (categoria e arrastar pedais), arrastar com o rato a sério,
  o aspeto com as letras do Windows (Impact/Consolas) e o EQ em POST ao ouvido.

## 30/11/2026 (sessão na nuvem, ramo `trabalho/atualizar`): v0.28 — atualizar sem sair do programa

- «Versão nova ↓» no programa (Windows): janela própria → descarrega o zip → confere o SHA-256 (linha
  `sha256=` nova no `versao.txt`, `versao.yml`) e o zip → extrai → `instalar.ps1` escrito pelo programa,
  lançado escondido (`CreateProcessW`, sem janela) → o programa fecha (`systemRequestedQuit`). Código em
  `Source/Atualizar.*`; testes em Linux com zips feitos no teste e descarga por `file://`.
- **Por testar no Windows**: a atualização de ponta a ponta (descarga https pelo WinINet, o script a esperar
  pelo processo, a cópia `copia-antes-*`, o exe trocado, o VST3 com administrador — aceitar e recusar —,
  voltar a abrir, o aviso ao abrir); caminhos com acentos (utilizador «João»); o PowerShell 5.1 a ler o
  script em UTF-8 com BOM; a deteção da recusa do administrador (erro 1223); o Start-Process de dentro de
  um processo lançado com CREATE_NO_WINDOW. Só dá para experimentar a sério quando houver uma versão
  publicada depois da 0.28 (a 0.28 instala-se à mão).

## 30/11/2026 (sessão na nuvem): v0.27 — gate novo, octaver por sub-bandas, reverb novo, delay com vozes

- **Gate** (`fx::NoiseGate`): expansor descendente (razão 1:8, range -40 dB) controlado pela guitarra
  limpa, um só ponto de ganho à saída do amp; envelope = máximo numa janela de 16 ms (fila
  monotónica), descida limitada a max(Fecho, 1,5 x inclinação medida por regressão de 24 ms),
  subida a 20 dB/s sem nota nova. Parâmetros novos no fim: `gate_range`, `gate_ratio`, `gate_hold`;
  o `gate_release` passou a velocidade mínima (100 ms = 60 dB/s). Palm mute fecha em ~27 ms.
- **Razão de origem 1:8** (decidido a 30/11/2026): com 1:4 o «Medir o ruído» punha o limiar ~20 dB acima do ruído e
  a nota ouvia-se menos do que no gate de antes; com 1:8 o sustain fica como antes e o ruído no range (teste
  «Noise gate, a mesma nota…»). Falta ouvir com a guitarra.
- **Octaver**: o «Acordes rápido» (mesmo id e índice) é agora `fx::PolyOctave` (ERB-PS2, bandas do
  terrarium-poly-octave, MIT: licença em `distribuir/licenca-terrarium-poly-octave.txt`). Oitava
  abaixo em ~5 ms, acordes limpos; a oitava acima demora ~30–40 ms a encher. O motor faz -2 oitavas
  (sem botão ainda).
- **Por ver no PC / ao ouvido**: o gate com a Les Paul (sustain, palm mutes, acordes a morrer); o
  octaver novo com acordes e palm mutes ("pêyowng"); o CPU no Windows.
- **Reverb**: Sala/Hall numa FDN de 8 linhas (Hadamard, Jot, 4 moduladas), Plate de Dattorro
  (`fx::ReverbAlgoritmico`, `Source/Reverb.*`); shimmer no laço, Hold, pré-atraso e amortecimento
  (`reverb_predelay`, `reverb_damp`, `reverb_shimmer`, `reverb_shimmer_int`, `reverb_hold`). T60 e volume
  acertados contra o reverb antigo (o teste reproduz o antigo com o `juce::dsp::Reverb`).
- **Delay**: `fx::DelayVoz` (`Source/Delay.*`): Digital (igual à de antes, amostra a amostra), Fita, Analógico;
  `delay_voice`, `delay_lowcut`, `delay_highcut`, `delay_duck`, `delay_age`; `delay_fb` até 110 %.
- **Por ouvir com guitarra**: shimmer (o do Plate sobe pouco: `shimmerRetornoPlate`), Fita e Analógico
  (quantidade de wow/flutter e o escuro do BBD), ducking (limiar fixo, -54 a -34 dBFS), o Hold.

## 29/11/2026 (sessão na nuvem, ramo `ccr-ee8c2bab-iyyhez`): v0.26 — Overdrive, Boost, ruído

- **Overdrive**: vozes Clássico (díodos no laço do amp. op.: limpo + corte do passa-altos de 720 Hz,
  condensador do laço) e Corte duro (díodos à massa, passa-baixo do amp. op. pelo Drive), curva de
  Shockley resolvida por Newton com ADAA (`fx::Diodos`). Parâmetros novos no fim: `od_diode`
  (Silício/Germânio/LED/Assimétrico), `od_mid`, `od_mid_freq`, `od_mix`, `od_tight`; nos valores
  de origem as vozes antigas dão o mesmo, amostra a amostra. Volumes acertados com a guitarra
  sintética (+0,9 dB como a Suave): falta a DI de referência.
- **Boost**: tipo Quente (FET: saturação assimétrica com ADAA, passa-baixo de entrada e de saída,
  Foco = brilho) e ADAA na saturação acima dos 12 dB. Até 12 dB o Boost é linear (o Nível 6 por
  omissão não tinha aspereza própria: o "fizz" vem de empurrar o amp com agudos até aos 20 kHz).
- **Ruído/estalos**: filtros do EQ do amp, Boost, EQ gráfico e paramétrico a deslizar
  (`fx::BiquadSuave`; zipper -48 dB -> < -97 dB); chorus a ligar sem som velho; painéis opacos
  (lista dos modelos 5x mais rápida a pintar). Silêncio dá silêncio; o ruído de placa sobe só o
  ganho de cada pedal. `BactoneTeste --ruido`, `--pintura`, `--od-volumes`, `--aliasing`.
- **Por ver no PC / ao ouvido**: os modos e díodos novos e o Boost Quente com guitarra; os volumes
  contra a DI; o CPU no Windows (Clássico/Corte duro ~45 µs por bloco de 256 na Normal, ~180 na
  Máxima, aqui); se o "ruído ao mexer o rato" desaparece (o áudio não espera pela interface; pode
  ser elétrico, USB/massa). O limitador da saída (> -1 dBFS) junta aliasing quando trabalha (não
  mexido: mudá-lo mudava o som de origem).

## Ponto da situação (29/11/2026, 14:10 UTC)

- PR #21 (v0.25: inglês completo, Univibe, Mola, PARAM EQ, compressor, robustez, Octaver mais leve,
  Qualidade, Mac) pronto: Linux e ASan/UBSan com «Todos os testes passaram.». **Não juntado**: o GitHub
  Actions está parado desde as 13:06 UTC («recent account payments have failed or your spending limit
  needs to be increased»; Settings › Billing and plans). Quando voltar: relançar o Windows do PR #21,
  juntar e lançar a «Versão».
- Mac (`mac.yml`, macos-15): compila; com o `-force_load` do NAM só falhava a margem do teste do
  zumbido (já acertada). Cada minuto de Mac conta 10× nos minutos do Actions: lançar só quando preciso.
- Ramo `mac/compilar` no GitHub a mais (o proxy da sessão não deixa apagá-lo): apagar à mão.
- Testes a correr ao mesmo tempo na mesma máquina estragam-se uns aos outros (pastas em /tmp):
  usar `TMPDIR` próprio.

## 29/11/2026 (conversa no claude.ai, ramo docs/pesquisa-dsp): pesquisa de efeitos

- `docs/dsp/`: pesquisa de patentes, licenças e algoritmos para o noise gate (o atual corta o
  sustain), o octaver (o atual é fraco), overdrive/boost e reverb (shimmer e hold) / delay. Só
  documentação, nada de código. Ler o `docs/dsp/README.md` antes de mexer nesses efeitos.
- A pesquisa foi escrita a pensar em código fechado; o README explica o que muda com a AGPLv3.
- Por fazer: ver como estão feitos o gate e o octaver atuais; depois implementar pela ordem do README.

## 29/11/2026 (sessão na nuvem, ramo trabalho/ingles): o resto do inglês

- Feito: nomes dos parâmetros no anfitrião (`lingua::parametro`, tabela à parte; fixam-se com a língua
  do arranque em `createLayout (lingua::atual())`, ids iguais) e no menu do MIDI learn
  (`BactoneProcessor::parameterName`, língua de agora); opções das listas no anfitrião pela língua de
  agora (`withStringFromValueFunction`, lê as duas); erros da biblioteca, do NAM e da gravação;
  presets de fábrica ao mostrar (`lingua::nomeDePreset`); janelas do JUCE em português
  (`lingua::aplicaAoJuce`, `LocalisedStrings`); «Nota 60»; `LEIA-ME.txt`, `INSTALAR.bat` e
  `DESINSTALAR.bat` nas duas línguas; captura `palco-modelos.webp` em inglês. Testes novos (língua:).
- Fica em inglês (o JUCE não traduz): «Feedback Loop» / «Mute audio input» e «samples (… ms)» na
  janela da Placa de som. O `registo.txt` continua em português (é para quem dá suporte).
- Por ver no PC: os .bat no Windows (não deram para correr aqui); os nomes no Reaper em EN e PT.
## 29/11/2026 (sessão na nuvem, ramo trabalho/efeitos): efeitos do questionário (v0.25)

- **Univibe** (`fx::Univibe`, `univibe_*`, mosaico UNIVIBE em frente a seguir ao Phaser, tecla U),
  **reverb de mola** (`fx::SpringReverb`, 4.º tipo «Mola» do `reverb_type`; o Tamanho é o T60 de 1 a
  4 s), **EQ paramétrico** (`fx::ParametricEq`, `peq_*`, mosaico PARAM EQ, o 1.º do loop, tecla H,
  com a curva no painel) e **compressor** com `comp_attack`/`comp_release`/`comp_mix` e a redução de
  ganho no mosaico. Parâmetros no fim do layout; os pedais novos nascem fora da fila.
- Com os valores por omissão o compressor é o de antes, amostra a amostra (os tempos arredondam a
  0,01 ms: o parâmetro de 5 ms chega como 4,9999995). Testes: 350, todos a passar em Linux.
- O `reverb_type` passou de 3 para 4 opções: presets e estado do anfitrião guardam o índice (não
  mudam), mas uma automação do tipo numa DAW (valor normalizado) muda de sítio.
- **Por ouvir no PC** (só medido com a guitarra sintética, senos e ruído): o Univibe (velocidade
  e intensidade de origem, o volume do Chorus, -0,6 dB na frase); a Mola (o "drip" e o chirp; volume
  -0,5 dB contra a Sala com a mesma Mistura; CPU +60 a 110 µs por bloco de 256, ~2 %); o EQ paramétrico; o
  Ataque/Libertação/Mistura do compressor; o medidor no mosaico. Volumes ainda não acertados contra
  a DI de referência (`..\audicao\00 DI crua.wav` não está na nuvem).
- O teste «volumes: a 44,1, 88,2 e 96 kHz…» falhou duas vezes em Linux (no main antes destas
  mudanças e no commit do compressor, que não lhe mexe: Fuzz com Oitava +1,2 dB a 88,2/96 kHz) e
  passou nas outras corridas: parece instável. Não corri o ASan desta vez (só no GitHub).
- Ramo `trabalho/efeitos` (5 commits, sem push nem PR).
## 29/11/2026 (sessão na nuvem, ramo `trabalho/robustez`): robustez, Octaver mais leve, Qualidade

- **Robustez**: `.nam` conferidos antes de ir ao NAM (`confereModelo` em `NamMotorImpl.h`: pesos
  finitos, contagem certa no LSTM e no WaveNet clássico — com pesos a menos o NAM lia para lá do
  fim —, limites aos canais/dilatações, ficheiros > 200 MB recusados); IR com taxa absurda, NaN ou
  só zeros recusadas; NaN à saída do modelo e no fim da cadeia passam a zero (e o delay, o reverb e
  o chorus recomeçam). Testes novos para ficheiros estragados, trocas de outra thread, taxas e
  blocos estranhos, sinais extremos.
- **Bug corrigido**: `convolutions[amp].loadImpulseResponse` era chamado da thread das mensagens com
  o áudio a correr; a fila da Convolution do JUCE é de uma thread só e dava «double free» (apanhado
  com gdb no teste das trocas depressa). Agora a IR vai numa `IrTroca` e é a thread de áudio que a
  passa à Convolution (`apanhaIrs`).
- **Octaver Acordes**: as duas vozes num só `ChordOctave` (análise uma vez, as duas inversas numa
  FFT complexa): ~270 → ~130 µs por bloco de 256; mesmo som (diferença < 1e-7; com uma voz, igual
  amostra a amostra).
- **Qualidade** (`od_quality`, `fuzz_quality`: Normal / Alta (2x) / Máxima (4x), por omissão Normal):
  sobreamostragem IIR do JUCE só na curva; latência dita ao anfitrião (`pedalLatency`), também com o
  pedal desligado. Normal = som de antes.
- Por ver num PC: a Qualidade ao ouvido (Fuzz a 16x com notas agudas) e o CPU no Windows; o
  Octaver Acordes ao ouvido (deve soar igual); a latência nova no Reaper/Cubase ao mudar a Qualidade
  (o anfitrião tem de a apanhar sem parar o som).
- Testes a correr ao mesmo tempo (várias sessões na mesma máquina) partilham as pastas
  `BactoneTeste*` do diretório temporário e estragam-se uns aos outros (falhas falsas em «volumes:
  … 96 kHz» e «biblioteca: importa…»). Em Linux, `TMPDIR=<pasta própria>` separa-os.
- Qualidade, medido: aliasing a 4567 Hz com o Drive a 10, Overdrive -31 / -44 / -57 dB, Fuzz
  -54 / -67 / -77 dB; latência 4 e 6 amostras; CPU a mais: Overdrive ~+10 / +20 µs, Fuzz ~+20 / +55 µs.
- Testes em Linux a passar (Release e ASan/UBSan) no ramo `trabalho/robustez` (sem push nem PR).

## 29/11/2026 (sessão na nuvem): inglês, EQ na linha do amp, nomes dos pedais

- **Inglês** (PR #17): `Source/Lingua.*`, escolha em Estilo › Português / English. (O que faltava
  traduzir ficou feito no ramo trabalho/ingles; ver acima.)
- **v0.24**: o EQ saiu da zona "loop" e está na zona "amp" (`{ "AMP", "EQ" }`), ao lado do amp com
  largura fixa (`eqLargura` no layout do Palco); interruptor FRENTE | LOOP no mosaico (`geq_pos`:
  0 loop, 1 em frente, antes do modelo). `Palco.json` passou à versão 3 (quem tinha o EQ escondido
  volta a vê-lo). Sem × no EQ. Tecla A.
- Nomes dos pedais das filas: mesmo tamanho e mesma altura (`PedalTile::setNameHeight`, centro a 40 %).
- Por ver no PC: o EQ em frente do amp ao ouvido (com um modelo de alto ganho); o aspeto do EQ ao
  lado do amp nos estilos Clássico e Cadeia (fica estreito); o site ainda diz 0.23.
- No main: inglês (PR #17), EQ na linha do amp e nomes (PR #18), Boost/Overdrive/Octaver (PR #19,
  main 08bc9a0). «Versão» n.º 10 (main a5a7a09, sem os pedais) e n.º 11 (main 08bc9a0, com tudo)
  lançadas a 29/11 às 03:03 e 03:27 UTC: confirmar que a n.º 11 acabou em sucesso.
- Site na 0.24: «New in 0.24», capturas dos três estilos, do ruído e do tremolo refeitas em inglês
  (`--lingua en`); a da lista dos modelos (`palco-modelos.webp`) refeita depois, no ramo trabalho/ingles.
- **Não fazer** sem pedido: o amp próprio de várias capturas (o utilizador cancelou).

## Modelos NAM e o Tone3000 (resumo de outra conversa do utilizador, 29/11/2026)

- Licença por omissão do Tone3000 (T3K): usar e publicar o som, sim; redistribuir ou alojar o
  ficheiro, não. O programa não pode trazer nem servir capturas de lá.
- Plano em 3 fases: (1) pasta local de .nam e IR, com presets de demonstração próprios — o Tonedraw
  já faz isto; (2) ligação à API do Tone3000 (OAuth 2.0 com PKCE; Select flow para escolher no
  catálogo; separadores Favorites/Created/Downloaded; regras de design e logótipos deles);
  (3) presets que guardam só o `tone_id` e descarregam pela conta de cada utilizador (Load Tone flow).
- (Vendas e acordos comerciais: fora de questão por agora, ver «Decisões».)
- O utilizador quer ficar com cerca de 30 capturas das mais de 1000: vai marcá-las como favoritas e
  depois faz-se a lista (nome, tipo, criador, licença, link).

## Feito a 28/11/2026 (sessão na nuvem; PR #8 juntado ao main, 2d16300; testes em Linux e no Windows a passar)

- EQ gráfico de 5 ou 10 bandas (`geq_bands`, `geq10_*`; ISO 2/3 de oitava 100 Hz–6,3 kHz, Q 2);
  botão «5 | 10» no mosaico e «Bandas» no painel.
- Setas ‹ › no visor do modelo NAM, roda do rato e ↑ ↓ (`stepNamModel`, `namPosition`); posição «12/340».
- Noise gate novo (`fx::NoiseGate`): ligado por omissão, ouve a entrada e corta à saída do amp;
  «Medir o ruído» no painel. O vídeo do utilizador (28/11) mostrou ruído de 100 Hz a 3 kHz e
  picos graves a 62/121/162/204 Hz (massa/USB?): é a entrada amplificada pelo modelo.
- Lista dos modelos NAM em ecrã inteiro (`NamPanel`, tocar no visor): procura ao escrever, pastas,
  favoritos, últimos; um toque ouve, duplo toque fica.
- Correção de um uso depois de libertar num teste (`cabMenu` temporário), apanhada pelo ASan.
- Por ver no PC: o EQ de 10 bandas ao ouvido; as setas com a biblioteca grande (tempo de carga).
- «Versão» n.º 3 (main 2d16300) acabou em sucesso às 14:36: zips novos em tonedraw.com/download. O site não mudou (o LEIA-ME tem as novidades, ainda como v0.22).
- **«Tudo auto»** (pedido do utilizador, 28/11): commit, push, PR, juntar ao main quando o Windows
  passar e lançar a Versão, sem pedir. Já está no `CLAUDE.md` (regras do utilizador).
- No PC, ao instalar: painel do Gate › «Medir o ruído» (cordas abafadas, 2 s).
- Por ver no PC: o gate com a guitarra (o fim das notas, o Limiar de -60 dB); o EQ de 10 bandas ao
  ouvido; as setas e a lista com a biblioteca grande (tempo de carga).
- Por fazer: MIDI learn para "modelo seguinte/anterior" (pedaleira); ver no PC se o zumbido de
  62 Hz vem da massa (USB, portátil à corrente) — o gate não o tira enquanto se toca; subir para
  0.23 no próximo lançamento.

## Barra de navegação dos NAM (28/11/2026, tarde)

- `NamNav` na grelha do amp, a toda a largura (pedido: «usa todo o espaço livre»): pasta
  anterior/seguinte, anterior/seguinte, marcar favorito, favorito seguinte, A/B
  (`stepNamFolder`, `stepNamFavourite`, `toggleNamFavourite`, `swapNamPrevious`;
  `getPreviousNamModelFile` no processador). Numa grelha baixa fica à esquerda da IR e some se
  houver aviso na grelha. A 0.23 (PR #9) foi publicada: site e Versão n.º 4. A barra (PR #10,
  main fea3a1b) saiu na Versão n.º 5, às 16:31: zips no site.
- O utilizador pediu para instalar no Octave: da nuvem não dá (nenhum computador ligado); instala
  ele com o INSTALAR.bat, ou liga o Octave por Remote Control.
- Por ver no PC: se o utilizador vê «0.23 · data» ao lado do logótipo depois de instalar (com a
  0.22 ficou a dúvida de estar a correr o programa antigo).

## Ruído com o gate aberto (28/11/2026, fim da tarde)

- Queixa do utilizador: «tenho ruído mesmo quando o gate está aberto». Feito: `fx::HumFilter`
  (parâmetro `hum`: desligado/50/60 Hz, 8 notches Q 40, à entrada) e redução de chiado no
  `fx::NoiseGate::apply` (passa-baixo que acompanha a nota, `gate_nr`, 60 % por omissão).
  «Medir o ruído» grava a entrada (`record`), analisa-a (`analisa`: Goertzel a 50/60 Hz) e liga o
  filtro de zumbido se o achar.
- Juntado ao main (PR #11, 478d5f6) e publicado na Versão n.º 6, às 17:27: zips no site.
- **Não foi ouvido com guitarra**: só medido em testes. Se o utilizador continuar com ruído, pedir
  uma gravação do «Gravar DI» (a entrada crua) para ver o que é: zumbido, chiado, ou ganho de
  entrada/calibração alto de mais. Ver também o modo da placa (ASIO, 48 kHz) e a massa.

## Robustez, CPU/latência no ecrã e MIDI do NAM (28/11/2026, noite)

- Fluxo «Memória» (ASan/UBSan em Linux) em cada PR; teste que conta reservas na thread de áudio
  (achou e corrigiu duas: EQ a passar a 10 bandas, filtro de zumbido a ligar).
- Cabeçalho: «CPU % · kHz · bloco · ms · N FALHAS» (`BactoneProcessor::getCarga`,
  `StageView::deviceLatency` só no programa). Medido aqui: tudo ligado sem NAM 6 % de um bloco de
  256; um WaveNet standard ~22 % do tempo real. O programa não acrescenta latência a 48 kHz.
- MIDI learn do modelo seguinte/anterior: parâmetros gatilho `nam_next`/`nam_prev` (clique direito
  no ‹ › da barra do NAM); a janela trata deles no `refresh`.
- Juntado ao main (PR #12, 7c8982f) e publicado na Versão n.º 7, às 19:09: zips no site.
- Por ver no PC: a linha do áudio com a placa a sério (a latência que o ASIO diz), e se há FALHAS
  a 64/128 amostras com os modelos grandes.

## Setas do NAM pesadas com a biblioteca grande (28/11/2026, noite)

- Queixa (mensagem ditada, baralhada): mudar de NAM ficou «muito pesado». Causa achada: cada
  toque percorria a biblioteca 3 vezes (`modelosNam`). Agora `StageView::modelosDaBiblioteca()`
  guarda a lista 10 s (`esqueceBiblioteca()` ao abrir a lista, importar ou mudar de pasta).
- Esclarecido: quer «uma versão com os NAM da PRS, Marshall, Fender e Mesa, o resto fora». Os
  modelos são dele e só estão no PC: feito o `distribuir/ZIP-COM-BIBLIOTECA.bat` +
  `zip-com-biblioteca.ps1` (vão dentro do zip público; correm no PC dele, sem compilar, e fazem o
  zip pessoal com as pastas escolhidas). Testado no Windows do GitHub
  (`testa-zip-com-biblioteca.ps1`), nunca no PC dele.
- Juntado ao main (PR #13, bb1308b) e publicado na Versão n.º 8, às 21:00: zips no site.

## Registo e aviso de versão nova (28/11/2026, noite)

- `Source/Registo.h/.cpp`: `registo` (Documentos\Tonedraw\registo.txt, só depois de `liga()`, que
  só o programa chama) e `atualizacao` (o fluxo «Versão» passa `-DTONEDRAW_NUMERO=<n.º da execução>`
  e publica `download/versao.txt`; o programa compara e mostra o botão «Versão nova ↓»).
- A primeira versão com número é a que sair deste PR: as anteriores (n.º 0) não avisam.
- Por ver no PC: o botão a aparecer quando sair a versão seguinte; o registo depois de um erro.
- A seguir (sem guitarra): phaser e os outros efeitos pedidos, o programa em inglês (sessão própria),
  capturas novas no site.

## 4 lugares por fila e Phaser (28/11/2026, noite)

- Pedido: «4 slots para a frente do amp e 4 no loop, o utilizador escolhe» (escolheu: cada pedal
  no seu lado, ordem do som a de sempre). `lugaresPorCadeia = 4`; `foraDaFilaPorOmissao` (Octaver,
  Phaser, Tremolo nascem fora); o «+ PEDAL» só aparece e só junta com menos de 4
  (`StageView::pedaisNaZona`). Disposições guardadas com 5 ficam como estão.
- Phaser (`fx::Phaser`, `phaser_*`, mosaico PHASER em frente, tecla Y). Nunca ouvido com guitarra:
  ver a Velocidade/Profundidade de origem e o volume em frente a um modelo de alto ganho.
- Possível fase seguinte (não pedida ainda): qualquer efeito em qualquer lugar, com ordem livre.
- Juntado ao main (PRs #14 e #15, b1d40c3) e publicado na **Versão n.º 9**, a 29/11 às 00:27: zips
  no site e, pela primeira vez, `download/versao.txt` (numero=9): a partir desta, o programa avisa
  quando sair outra. O ramo `phaser/por-acabar` já está todo no main (pode apagar-se).
- A seguir (sem guitarra): o programa em inglês (sessão própria), capturas novas no site (as de lá
  ainda mostram 5 pedais por fila), os outros efeitos pedidos (univibe, reverb de mola, shimmer,
  EQ paramétrico, compressor com mais escolhas, octaver melhor).

## Site com capturas novas (29/11/2026)

- Capturas dos três estilos com 4 lugares por fila, mais duas novas (`palco-modelos.webp`, a lista
  dos modelos; `palco-ruido.webp`, o painel do ruído) e duas secções novas nas páginas EN e PT.
  Tiradas em Linux com `TONEDRAW_LETRAS="Anton|JetBrains Mono"` (novo: escolhe as letras do Palco
  em Linux, para capturas parecidas com as do Windows) e `--nam-exemplos --ligados`.
- **Sem marcas nas capturas**: os modelos de exemplo do `--nam-exemplos` passaram a nomes inventados
  (Tweed Clean, Brit 59 4x12, Brit 800…, Modern…); a dica da procura no programa também («crunch,
  lead» em vez de nomes de amps). Manter assim em tudo o que for para o site.
- A seguir: o programa em inglês.

## Inglês no programa (29/11/2026, sessão na nuvem; commits locais, por enviar)

- Módulo `Source/Lingua.h/.cpp` (namespace `lingua`): `T ("texto em português")` devolve o inglês
  se a língua for inglês e houver tradução; a tabela PT→EN está no `Lingua.cpp` (uma linha por
  texto; os moldes usam `{canal}`, `{nome}`, `{n}`). `tenta()` é o mesmo sem contar como falta
  (valores de listas compridas, a tecla «ESPAÇO»). `faltas()` lista o que se pediu sem tradução.
- **Guarda-se em português, traduz-se ao pintar**: os mosaicos, cartões, botões e menus passam
  por `T()` no momento de mostrar; o código que compara textos em português não mudou. Texto novo
  no Palco = `T (...)` no sítio e uma linha na tabela (o teste da língua falha se faltar).
- Escolha no menu do «Estilo» (`StageView::styleMenu`, secção «LÍNGUA / LANGUAGE»;
  `setLanguage`); fica em `Documentos\Tonedraw\Lingua.txt`; sem ficheiro, a língua do sistema.
  Os testes e as capturas usam `lingua::fixa()` (não leem nem gravam no disco); capturas em
  inglês: `--captura ... --lingua en`.
- Testes novos: `T()`/faltas; o Palco todo em inglês (3 estilos, 23 painéis, afinador, Editar,
  concerto, menus) sem faltas e sem menus com acentos; a escolha no menu.
- **Falta**: os nomes dos parâmetros no anfitrião (automação) e no cabeçalho do menu do MIDI
  learn; as mensagens de erro do processador e da biblioteca (ler um .nam ou uma IR, gravar,
  presets) e o «limpo» do detalhe dos modelos; os presets de fábrica (nomes em português); o
  título e os botões das janelas do JUCE (Placa de som); o `LEIA-ME.txt` do zip e o
  `INSTALAR.bat`. O site já é bilingue.
- Por ver no PC: o programa em inglês com a letra do Windows (Impact/Consolas; aqui viu-se com
  Anton/JetBrains Mono), e se abre em inglês num Windows que não esteja em português.

## Boost, Overdrive e Octaver melhores (29/11/2026, sessão na nuvem; ramo `som/pedais`, por enviar)

- Parâmetros novos, no fim do layout (os valores por omissão dão o som de antes, conferido amostra
  a amostra com o `--processa` antes e depois): `boost_type` (Limpo, Médios, Agudos, Gordo; por
  omissão Médios), `boost_focus` (0–10, 5), `boost_level` agora até 24 dB (saturação suave acima
  de 12, `BactoneProcessor::boostSaturate`), `od_voice` (Suave, Médios, Transparente), `od_bass`
  (0–10, 5), `oct_tone` (0–10, 5). Todos nos painéis AJUSTAR e na tabela PT→EN.
- Os filtros do Boost fazem-se com `ArrayCoefficients` (sem reservar: o Foco mexe-se a tocar).
- Volumes medidos **só com a guitarra sintética** (a DI de `..\audicao` não existe na nuvem): as
  vozes novas do overdrive ficam a +1,0 a +1,4 dB do som sem pedal (a Suave fica a +0,6 a +1,4),
  com os Graves a 0 ou 10 até +2,1; o Agudos e o Gordo do boost a ±0,1 dB do Médios; o octaver com
  o Tom nos extremos até 1,6 dB. **No PC: acertar com a DI** (`compensacaoDb` e `gravesDb` em
  `Overdrive::process`, `trim` em `updateBoost`) como se fez com a Suave (meio caminho).
- **Nunca ouvido com guitarra**: os quatro tipos do boost em frente a um modelo limpo e a um de
  alto ganho (o Agudos pode ser estridente; o Gordo pode embrulhar); o Boost acima de 12 dB (se a
  saturação soa bem ou só a "limitador"); as vozes Médios e Transparente (a bossa dos 800 Hz, a
  quantidade de limpo, fixa em 2x); o Tom da oitava nos quatro modos.
- Não se mexeu (de propósito): o atraso do modo Acordes (já existe o «Acordes rápido», com metade
  da janela; encurtar mais a janela do Acordes tira-lhe a separação dos acordes graves, que é o
  que o distingue) e o ataque do modo Natural (depende do seguimento da nota no `LivePitch` e dos
  cortes síncronos; sem guitarra não se mede se fica melhor, e mexer muda o som dos presets).
- Interface: só se juntaram os parâmetros aos painéis; os mosaicos do Boost e do Overdrive não
  mostram o tipo nem a voz (o Octaver mostra o modo): fica para quem está a mexer nos mosaicos.

## Onde está

- **Nome: Tonedraw** (decidido a 24/11/2026; domínio tonedraw.com, alojado na Hostinger). O
  programa (`Tonedraw.exe`), o plugin (`Tonedraw.vst3`), os scripts e o instalador já usam o nome
  novo (commit b614f89); instalado a 24/11 (o Molibdenium saiu; cópia em ../copia-antes-tonedraw). Antes chamou-se **Molibdenium** (v0.19, 18/11/2026).
  `Documentos\Molibdenium` e `%APPDATA%\Molibdenium` são copiados para `...\Tonedraw` na primeira
  vez; o `INSTALAR.bat` tira o programa, os atalhos e o VST3 com o nome antigo.
- Logótipo novo (o "o" é um botão de amp; letras Sora Bold e JetBrains Mono ExtraBold passadas a
  linhas): quadro em https://claude.ai/artifact/YBF35My9NQ2as6SwUyp2XA (proposta B). O
  `Source/Logotipo.h`, `distribuir/site/logo.svg` e `icone.svg` foram feitos noutra sessão e estão
  no commit 86e0cc5. O `distribuir/site/logo.png` tem uma alteração por gravar (24/11).
- Site publicado em https://tonedraw.com/ (24/11/2026, commit 2444506), na Hostinger (site estático, conta em
  `distribuir/site/.hostinger/site.json`): em inglês na raiz e em português em /pt/, estilo próprio
  (o do Palco), captura do Palco atual e os zips em /download/ (montados com `montar-zip.ps1`).
  Publica-se com o plugin da Hostinger: zip com o conteúdo de `distribuir/site` + `download/`,
  enviado por TUS e `hosting_websites_deploy-static-site-archive`. O contacto ainda é o do tarimbo.pt.
- Afinador (24/11/2026, commit 05b96e7; instalado (programa e VST3); cópia em ../copia-antes-afinador): sempre a ouvir no mosaico; o toque silencia ou
  não a saída (`tuner_on` passou a ser só o silêncio); o ecrã inteiro só abre pelo AJUSTAR, com
  ESTROBOSCÓPIO, OPÇÕES (o painel da afinação), SILENCIAR e FECHAR.
- Overdrive e Tremolo: acabados no commit 8585905 (ver "Feito a 24/11 à noite"). O stash
  "Overdrive e Tremolo (por acabar)" ainda existe, mas está todo nesse commit (verificado linha a
  linha; só ficaram de fora as linhas que foram substituídas): pode apagar-se (`git stash drop`).
- Repositório privado: `elbac81/molibdenium` (GitHub). No outro PC: `git clone` e seguir "Montar noutro PC".
  As regras para o Claude (em qualquer PC ou na nuvem) estão no `CLAUDE.md`. O utilizador vai
  trabalhar também num Octave HS1 (Windows) e pelo telemóvel (26/11/2026).
- Testes automáticos no GitHub (26/11/2026, commit 0d1b688): `.github/workflows/windows.yml`
  compila o `BactoneTeste` num Windows do GitHub e corre os testes a cada push para o `main` e a
  cada pull request (não corre se só mudar `*.md` ou `distribuir/`). É o que permite trabalhar
  pelo telemóvel: a sessão na nuvem envia um ramo, abre um pull request e o GitHub diz se passou.
  Minutos de Windows contam a dobrar num repositório privado. Primeira execução verde a 26/11
  (commit c7a8178): cerca de 14 min (10 a compilar, 1 a testar). A imagem `windows-2025` compila
  com o Visual Studio 2026 (MSVC 19.52); aqui no PC é o 2022.
- O pull request #2 (`nam/biblioteca` → `corrige/volumes-di`, antigo) foi fechado sem juntar a
  26/11 (tudo já estava no `main`). Trabalhar e enviar só para o `main`.
- Versão **0.22** no `CMakeLists.txt` (27/11/2026: Tremolo com Onda e Sincronia, Tap no Delay em Livre, estilos do Palco; **publicada no tonedraw.com a 28/11/2026** pelo fluxo «Versão», 1.ª execução, toda verde: ASIO SDK da Steinberg, compilação com ASIO, testes, zips de 7,9 MB e 512 KB, conferidos no site). Para publicar uma versão nova sem PC: juntar ao `main` e Actions › «Versão» › Run workflow (ver o `CLAUDE.md`). **Por ver num PC**: descarregar o zip do site, instalar e abrir (ASIO, estilos do Palco, Tremolo, Tap no Delay); ninguém correu ainda esta versão num Windows a sério. Modelador de guitarra em C++/JUCE 8.0.4: aplicação para
  Windows e plugin VST3 (o Mac está preparado mas nunca foi compilado).
- Chamou-se **Bactone** e depois **Guitar for Idiots**: os nomes internos (pasta, alvos do CMake,
  `BactoneTeste.exe`, códigos do plugin `Fial`/`Bact`) ficaram. A pasta de Documentos e as
  definições da aplicação do nome antigo são copiadas na primeira vez (`Source/PastaUtilizador.h`
  e o início de `PluginProcessor.cpp`).
- Só existe o ecrã do **Palco**, também no código (o ecrã clássico saiu no commit c5c9c13). NAM,
  IR de cabine, "Cabine ligada" e "Botões por canal" estão no painel de cada canal; os botões do
  looper estão no painel do LOOPER.
- Publicado em https://www.tarimbo.pt/molibdenium/ (repositório `elbac81/tarimbo-site`,
  pasta `molibdenium/`), com o zip para Windows e o zip do código-fonte. A pasta
  `guitar-for-idiots/` do site só reencaminha para a nova.

- Testes em Linux (26/11/2026, sessão na nuvem): o `BactoneTeste` compila e corre em Linux (258 a
  passar), com duas mudanças pequenas (`juce::jmin` sem o tipo escrito; letras DejaVu no Palco só
  em Linux). Como fazer: `CLAUDE.md`, "Testes em Linux". Juntado ao `main` (#3).

- Tremolo com Onda e Sincronia (27/11/2026, sessão na nuvem): `trem_wave` (Suave, Triangular,
  Quadrada) e `trem_sync` (como a do Delay; `tempoBpm`/`tremoloHz` no `PluginProcessor`); 264 testes
  em Linux. **Por ouvir** no PC: as ondas e a sincronia com guitarra.
- **Tap e Delay** (queixa do utilizador, 27/11): com a Sincronia do Delay em "Livre" (a de origem), o
  Tap não mexia no Delay. Agora, como num pedal, o Tap em Livre põe o Tempo do Delay num tempo da
  música (`pendingTapDelayMs`, aplicado no `handleAsyncUpdate`; o Tap conta-se em `Status::taps`).
  Por experimentar no PC.

- **Estilos do Palco** (27/11/2026, sessão na nuvem; o Filipe escolheu os desenhos A e B dos seis em
  https://claude.ai/artifact/2wMi6Ns72w42XmfHqaXmRH, descartou o E; o D "modo palco" fica para
  depois como modo Concerto; o C e o F só se fizerem falta): `disposicao::estilos()` "classico",
  "cadeia", "pedaleira", gravado no Palco.json (`estilo`); botão "Estilo" no Editar; `emCadeia` e
  `emPedaleira` no `StageView::resized` e os cabos no `paintCables` (`areaCabos`). A Cadeia num ecrã
  de 1400 px tem pedais estreitos (10 pedais e o amp numa linha); a 1920 fica bem. Capturas:
  `BactoneTeste --captura f.png 1400 820 --estilo cadeia`. **Por ver no PC** (letra Impact).
- Os pull requests #3 (testes em Linux), #4 (Tremolo, Tap no Delay) e #5 (estilos do Palco) foram
  juntados ao `main` a 27/11. A v0.22 (com tudo isto) está no tonedraw.com (ver acima); por
  experimentar num PC: o Tremolo (Onda, Sincronia), o Tap com o Delay em Livre e Editar › Estilo.
- A seguir (por decidir): modo Concerto com o desenho D (botões grandes); C e F só se fizerem
  falta; tirar as ligações à Tarimbo (contacto do site, `COMPANY_NAME` do plugin).

- **Site redesenhado e programa em bege** (28/11/2026, pedido do Filipe: letra mais suave, texto no
  bege do símbolo #ECE8E0, nada com ar de "design típico"): site com Bricolage Grotesque + Figtree
  (OFL), capturas novas (`assets/palco-*.webp`, tiradas em Linux com a Anton e a JetBrains Mono
  instaladas à parte, parecidas com o Windows), estilos com três botões, secção do Tremolo; no
  programa, tema escuro com `fg`/`muted`/`meter` em bege e botão "Estilo" no cabeçalho ao lado da
  "Placa de som". Juntado ao `main` (#7) a 28/11 às 01:35: o fluxo «Site» publicou o site novo e
  foi lançada a «Versão» n.º 2 (zips com o bege e o botão "Estilo"; a versão continua a chamar-se
  0.22). Capturas: `--param id=valor`. **Por ver num PC**: o bege e o botão "Estilo" no topo.

## Site: melhorias de 26/11/2026, **publicadas a 27/11/2026** pelo GitHub (sessão na nuvem)

- **O site passa a publicar-se pelo GitHub** (27/11/2026, escolha do utilizador: FTP em vez de tokens):
  `.github/workflows/site.yml` corre `distribuir/publicar-site.sh` a cada push para o `main` que
  mexa em `distribuir/site` e em Actions › Site › "Run workflow". Envia a pasta toda por FTPS,
  apaga o que saiu do git, descobre sozinho a pasta do site na conta, não toca em /download/ (os
  zips continuam a ir à parte) e, se a página inicial deixar de abrir depois de um `.htaccess`
  novo, tira-o do servidor e falha. Testado com servidores de FTP e web locais (pasta toda,
  apagar, sem secrets, password errada, `.htaccess` que parte o site).
  O utilizador criou a conta de FTP e os secrets `TONEDRAW_FTP_HOST`, `TONEDRAW_FTP_USERNAME` e
  `TONEDRAW_FTP_PASSWORD` neste repositório. **Primeira execução a 27/11/2026 (à mão), verde**:
  FTPS sem validar o certificado, a conta abre já na pasta do site, 18 ficheiros em 1 minuto.
  Conferido de fora: / e /pt/ abrem, a página de erro aparece num endereço que não existe,
  www → sem www, `.hostinger` dá 404, os zips de /download/ ficaram como estavam (24/11), todos
  os ficheiros iguais aos do git (o CDN volta a comprimir os PNG, com os mesmos píxeis), letras do
  próprio site e nenhum pedido a outros servidores. Por conferir: http → https (a sessão na nuvem
  não abre http). Daqui em diante, um push para o `main` com mudanças no site publica-as: conta
  como publicação (só com pedido).
- A tentativa pela API da Hostinger (26/11) ficou de lado: o token guardado no ambiente "Sites da
  Tarimbo" era recusado (401) e pode apagar-se de lá.
- Títulos: **"Plug in → play"** e, na portuguesa, **"Liga → toca"** (pedido do utilizador). A seta
  é um SVG (a Anton não tem o sinal) e não se separa da palavra a seguir.
- O estilo saiu das duas páginas para `assets/estilo.css` (as páginas levam `?v=2`; subir ao mudar).
- **Sem pedidos a outros servidores**: as letras (Anton, Inter e JetBrains Mono variáveis, OFL)
  estão em `assets/fontes/` com o `OFL.txt`; saiu o Google Fonts. O rodapé diz "no cookies or
  trackers": deixa de ser verdade se entrarem estatísticas, vídeos ou mapas embutidos.
- Novo: secção de perguntas (`#faq` / `#perguntas`: não traz amps, o que é preciso, grátis, língua
  do programa, Mac, ficheiros e desinstalar), `404.html`, `robots.txt`, `sitemap.xml`, `favicon.ico`,
  `icone-180.png`, imagem de partilha `assets/partilha.png` (1200 × 630), dados para o Google
  (JSON-LD), título descritivo, `og:url`, `x-default`.
- `.htaccess`: HTTPS e sem www, página de erro, pastas começadas por ponto (`.hostinger`) não se
  servem, cache. A funcionar no servidor desde 27/11 (ver acima).
- `montar-zip.ps1`: o zip do código-fonte deixa de levar `ESTADO.md`, `CLAUDE.md` e `distribuir/site/`
  (iam para o download público, com a conta do alojamento). **Não foi corrido** (sem Windows).
- Visto no browser (1300, 390 e 320 px): sem erros e sem pedidos para fora. O ambiente "Sites da
  Tarimbo" das sessões na nuvem já deixa abrir o tonedraw.com, para conferir.
- **Por decidir pelo utilizador:** o contacto ("let us know" ainda liga a tarimbo.pt/contactos.html,
  e o Tonedraw não devia ter ligação à Tarimbo); o
  `tarimbo-site` tem uma pasta `tonedraw/` antiga com um passo de envio por FTP: não publicar por
  lá (passava por cima deste site). O `LEIA-ME.md` ainda fala do tarimbo.pt e do RigPilot, e o
  plugin mostra o nome do autor como fabricante (`COMPANY_NAME` no `CMakeLists.txt`).

## Montar noutro PC

1. Visual Studio 2022 (ou Build Tools) com C++ e o CMake.
2. O **ASIO SDK não vai para o git**: pôr em `externo\asiosdk` (a pasta com `common\iasiodrv.h`),
   de https://www.steinberg.net/asiosdk ou do zip do código-fonte publicado. Sem ele compila sem ASIO.
3. `compilar.bat` (na primeira vez descarrega o JUCE) ou
   `cmake --build build --config Release` (demora 10 a 20 min).
4. Testes: `build\Release\BactoneTeste.exe` (189 a passar na v0.20; 257 na v0.21, no ramo `nam/biblioteca`, a 25/11).
   O `Tonedraw-NAM-AVX2.dll` compila-se junto e é copiado para ao lado do programa, para dentro do
   VST3 e para ao lado do `BactoneTeste.exe`.
5. Para publicar: `distribuir\montar-zip.ps1` faz os dois zips em `distribuir\saida\` (fora do git).
   A página está em `distribuir\site\`; copiar para `molibdenium/` no tarimbo-site.

## v0.20: pronta no ramo `corrige/volumes-di` (21/11/2026)

- Commits feitos, sem push e sem merge no `main`; não publicada. Zips novos em
  `distribuir\saida` (fora do git; os de 19/11, com os volumes antigos, foram substituídos).
- Volumes: canais, fuzz, octaver e wah acertados a meio caminho entre a DI de referência
  (`..\audicao\00 DI crua.wav`, fora do git) e a guitarra sintética. Com a DI, Entrada a 0 dB:
  Clean -17,6, Crunch -18,8, Lead -20,2; os pedais ficam entre -1,3 e +0,6 dB do som sem pedal.
  A 44,1, 88,2 e 96 kHz tudo fica a 0,3 dB do volume a 48 kHz, menos os modos Acordes do octaver
  (até 1 dB: o phase vocoder varia com o alinhamento das janelas).
- Por decidir de ouvido: a pasta `..\audicao` (o 14 e o 15 têm o wah a mexer). A DI de
  referência chega a 0 dBFS, e com ela o Clean e o octaver fazem atuar o limitador da saída.
- Presets de fábrica: ao abrir a janela, os que ninguém alterou passam aos valores da versão nova.
  `.fabrica-marcas` guarda a marca de cada um; os das versões até à v0.19 são reconhecidos pelos
  valores antigos (`versoesAntigas` em `PresetManager.cpp`, não é preciso acrescentar mais).
  Os testes usam uma pasta temporária e já não tocam nos presets a sério.
- Os testes precisam de uma pilha de 16 MB (`CMakeLists.txt`): o `main()` tem dezenas de
  processadores. Confirmar sempre que acabam em "Todos os testes passaram."
- ASIO: de 18 a 21/11 este PC não tinha `externo\asiosdk` e as compilações saíram sem ASIO
  (o CMake só avisa ao configurar). Copiado do código-fonte publicado; o `montar-zip.ps1` agora
  recusa um programa sem ASIO. Ao copiar o SDK, correr `cmake -S . -B build` antes de compilar.
- A 21/11, neste PC: o programa (com ASIO) e o VST3 instalados eram a v0.20 com as correções da revisão
  (21/11 11:43), e os oito presets de fábrica estão nesta versão, com marca. O que estava instalado antes ficou em `..\copia-antes-volumes-di`,
  `..\copia-antes-reinstalar`, `..\copia-antes-v020` e `..\copia-antes-revisao` (fora do git).
- A pasta `Molibdenium` no ambiente de trabalho (19/11) tem os volumes antigos: não usar.

## Só NAM, sem o amp interno (23/11/2026, commits 5fd4d51 e a1de0de, no ramo `nam/biblioteca`)

- Decidido pelo utilizador: o amp, a coluna, a IR e os micros são NAM; os efeitos ficam.
- Saíram `AmpModel.*`, as colunas simuladas, `cab_type`, `presence`, `depth`, `bright`, o
  `--calibra` e os testes do tonestack, da Presença/Profundidade, do Bright e da resposta à palheta.
- Canal sem modelo: guitarra direta (sem Gain, Graves/Médios/Agudos nem IR; o EQ gráfico continua),
  com o aviso "som direto: escolhe um modelo". Latência 0; `alignAmpPath` alinha-o com os modelos.
- Uma IR por canal: `loadImpulseResponse (amp, file)` e companhia, uma `Convolution` por canal
  (só a do canal ativo trabalha; a que entra começa limpa), `irPath0..2` no estado. O `irPath`
  antigo passa aos três canais. Volume das IR: `irReferenceEnergy` = 10 400 / taxa, a energia da
  antiga 4x12 simulada (as IR soam como antes).
- Botões por canal: Gain, Graves, Médios, Agudos e Master (`knobsN` antigos, com 7 ou 8 valores,
  são lidos: posições 0-3 e 6). CC 17 livre.
- Presets: um preset sem `nam*` nem `irPath*` (os de fábrica) fica com os modelos e IR dos canais
  (`PresetManager::load`). Os Master de fábrica eram do amp interno; os testes de volume deles saíram.
- Wah (-4 dB) e oitava do Clássico (2,5 -> 3,5) reacertados à saída do pedal, sem modelo.
- Testes: `modeloNeutro()` (Linear, deixa o som igual, precisa de cabine) para testar IR, Gain e EQ.
  228 a passar. Instalados neste PC a 23/11 às 02:00 (programa e VST3); o que lá estava ficou em
  `..\copia-antes-so-nam`. Ainda por ouvir.
- Amp desenhado no Palco (23/11/2026, commit 993ff0b; aprovado pela maquete `..\maquete-palco.html`):
  a zona do amp tem um só mosaico, "AMP" (`stage::AmpCombo`), no lugar de CLEAN/CRUNCH/LEAD/CABINE
  (um `Palco.json` antigo é arrumado sozinho). Seletor de 3 posições estilo Les Paul (clicar num
  canal; anilha/alavanca: o seguinte), placa do modelo (`modelChip`), botões `AmpKnob` (Gain, Bass,
  Mid, Treble, Master) e a IR na grelha (`irChip`), com o aviso da cabine como carimbo. SYNTH e
  ARPEGGIATOR são só os nomes que se leem (os ids continuam SINTETIZADOR e ARPEJO). 230 testes a
  passar. Instalado neste PC a 23/11 às 02:20 (programa e VST3); o que lá estava (a versão só NAM)
  ficou em `..\copia-antes-amp-desenhado`.
- Cabos e filas de pedais (23/11/2026, no commit 993ff0b): zonas na ordem amp, frente,
  loop, synth, tools. `StageView::resized` reserva nas filas de pedais as margens dos cabos
  (`caboMargem`), a origem ("GUITARRA"/"DO SEND") e o "+ PEDAL"; uma zona de pedais sem nenhum
  mostra uma fila vazia (fora da `geometry`, que fica paralela a `layout.filas`). `paintCables`
  desenha os cabos por baixo dos mosaicos até às fichas `AmpCombo::jack`. O × (`removePedal`)
  esconde o mosaico e desliga o pedal; `addPedalMenu` junta-o no lugar da ordem de sempre. O modo
  Editar mede a largura pela soma dos mosaicos (antes, pela fila inteira). 233 testes a passar.
  Instalado neste PC a 23/11 às 02:40 (programa e VST3); o que lá estava ficou em `..\copia-antes-cabos`.
- Amp honesto (23/11/2026, commit 3cbd347; instalado neste PC, o que lá estava ficou em `..\copia-antes-amp-honesto`): o botão GAIN do amp chama-se DRIVE (o nome
  do parâmetro passou a "Drive"; o id continua `gain`), com a legenda ANTES por baixo dele e
  DEPOIS DO MODELO por baixo de BASS a MASTER. `AmpCombo::setCaptureInfo` mostra o `detalhe` dos
  metadados do .nam no lugar da marca do painel. Sem modelo: o aviso fica só na placa do modelo
  (sem carimbo na grelha), a grelha escurece e a placa da IR diz "sem modelo: a IR não se aplica".
- Palco da maquete (24/11/2026, commit 792d39b; instalado, cópia em ../copia-antes-palco-maquete): maquete interativa do Palco em
  https://claude.ai/artifact/8Rbpqcab3c5WfnM6ac25k4 (os Tweaks são os números do programa). Passou
  para o programa: amp no estilo do Palco (`AmpCombo::paint` com as cores do tema), loop por cima
  dos pedais em frente (30 px entre as zonas), SEND/RETURN no topo do amp (`setLoopEmCima`), faixa
  de cima 20% mais alta com a coluna à medida (`setGrelhaExtra`), 5 lugares por cadeia
  (`lugaresLivres`, só fora do modo Editar), Looper na zona "synth", Gate como botão do amp
  (`gateKnob`, o limiar; no mínimo desliga o `gate_on`; o mosaico GATE fica escondido). Por fazer:
  os pedais Overdrive (em frente) e Tremolo (no loop), já na maquete.
- Palco lado a lado (24/11/2026, commit 353e504; instalado, cópia em ../copia-antes-palco-lado): num ecrã com 900 px ou mais, o amp
  fica à esquerda (até 47% da largura; `AmpCombo::grelhaExtra` faz a coluna mais alta) e as zonas
  "frente" e "loop" à direita, com fundos e cabos azul/âmbar (`StageView::corDoCabo`) e os cabos
  numa faixa por baixo (`faixaCabos`). No modo Editar e em janelas estreitas fica tudo empilhado,
  porque o arrastar das alturas conta com as filas umas por baixo das outras. Logótipo do
  cabeçalho 50% maior (30 px).
- Amp novo, a direção D (24/11/2026, commit 8ccb78b; instalado a 24/11, cópia da versão anterior em ..\copia-antes-amp-d): o quadro do painel está no artefacto
  https://claude.ai/artifact/Vbkw2MAPmGTZMgA3NjqGHP (A, B, C e D; a escolhida foi a D, o layout que o
  utilizador trouxe, sem as legendas inventadas). `AmpCombo` desenha-se com as medidas da maquete
  (`unidade()` = um píxel da maquete, com o amp a 440 de altura): caixa, painel, `faixaDeCima`
  (marca e visor do modelo), `faixaDeBaixo` (seletor rotativo, lista dos canais, grupos ENTRA NO
  MODELO e DEPOIS DO MODELO), grelha com o aviso da cabine e o visor da IR. `ChipButton::oled` é o
  estilo dos visores (`setDetails`: linha de cima, informação, apagado). `AmpKnob` é estriado e mostra o
  valor. Fichas na ordem INPUT, SEND, RETURN (0,34 / 0,47 / 0,60 da largura). Avisos só com
  problemas (teste "com o modelo e a cabine bem escolhidos o amp não mostra avisos").
- CPU do motor NAM: medição feita a 23/11/2026 (tabela em `..\cpu-nam-resultados.md`).
  Conclusões: `/fp:fast` sim (não muda o som, nulo de -108 a -135 dB; poupa 30% nos A1 e 4-7% nos
  A2); LTO não (fica mais lento); AVX2 depois (poupa 30-40%, mas um PC sem AVX2 não arranca: só
  com duas versões); fast tanh não (no A2 não faz nada e no A1 muda o som).
- **`/fp:fast` aplicado** (24/11/2026, commit e9ada8a): o `nam_core` compila em Release com
  `/O2 /fp:fast`, só no MSVC (o resto do código e o Mac não mudam). Compilado, com os 234 testes a
  passar; o teste do WaveNet dá o mesmo pico e RMS e passou de 10% para 8% do tempo real.
  Instalado neste PC a 24/11 às 20:01 (programa e VST3); o que lá estava ficou em
  `..\copia-antes-fp-fast`. Ainda por ouvir.

## Placa de som e biblioteca noutro PC (26/11/2026, com commits, sem push, por instalar)

- O utilizador não encontrava as definições de áudio depois de as fechar: só havia o "Options"
  do JUCE no canto da barra de título (e a barra "entrada silenciada" da primeira vez). Agora há
  o botão **"Placa de som"** no cabeçalho do Palco (3adf632): `StageView::setAudioSettingsAction`,
  que o editor só chama no programa (`StandalonePluginHolder::showAudioSettingsDialog`). Visto no
  programa a sério por UI Automation: o botão existe e abre o "Audio/MIDI Settings".
- Lista do amp: "Descarregar modelos gratuitos (tone3000.com)...".
- **NAM noutro PC** (f8143c5): os 1.209 modelos e as 797 IR são de outras pessoas (Tone3000, packs
  de IR): **não vão no zip público**. `montar-zip.ps1 -ComBiblioteca` faz o zip pessoal em
  `distribuir\saida-pessoal` (fora do git): 184 MB. O `INSTALAR.bat` copia a `Biblioteca` para
  Documentos\Tonedraw sem substituir nada, e antes copia a pasta antiga (Molibdenium/Guitar for
  Idiots) se ainda não houver Tonedraw. Ensaiado numa pasta temporária.
- Instalado neste PC a 26/11 (programa às 00:00, com o botão e o "Descarregar modelos"; VST3 à
  segunda tentativa, depois de um UAC cancelado). Programa, DLL e VST3 iguais ao build. Cópia do
  que estava em `..\copia-antes-placa`.
- 258 testes.

## Feito a 25/11 de madrugada, sem o utilizador (com commits, sem push, instalado)

Pedido: "segue sem mim" com o que dava sem guitarra. Um commit por assunto; 257 testes no fim.
**Instalado neste PC a 25/11 às 01:26** (v0.21: programa, DLL ao lado e VST3); o que lá estava (o
build do Octaver, 00:09) ficou em `..\copia-antes-v021`. Nada foi publicado.
- **Troca de canal com crossfade** (ed1dd93): o canal que sai continua 40 ms (`canalSaindo`,
  `canalFade`) e cruza-se à saída dos modelos e à saída das IR (`irSaida`); `namDrives` e
  `alinhamentos` por canal; `apanhaModelos (ativo, saindo)`. Teste com modelos opostos e IR
  opostas (sem crossfade: saltos de 0,24 e 0,16). Por ver: um WaveNet que volta a tocar começa com
  a história de quando parou (o teste usa modelos Linear, sem memória).
- **Lista do amp** (c976507): FAVORITOS e ÚLTIMOS USADOS no topo (`.favoritos`, `.recentes` na
  pasta da biblioteca, `biblioteca::leLista`/`gravaLista`/`juntaRecente`), "Procurar um
  modelo..." (`showSearch`: AlertWindow e depois `searchMenu`, até 60; `biblioteca::procura`
  sem maiúsculas nem acentos), "Juntar/Tirar dos favoritos". Por ver na aplicação: a caixa de
  escrever (os testes usam o `searchMenu` diretamente).
- **Teclas 4, 5 e 6** (aabbc28): as do Octaver, a segurar (`StageView::checkHeldKeys`, chamado no
  `keyStateChanged` e no relógio da janela). Por ver: o teclado a sério (os testes simulam).
- **EQ** (1fe3b2c): as frequências cabem em mosaicos estreitos.
- **v0.21** (f1a1a7c): `CMakeLists` 0.21.0, "Novidades da v0.21" no LEIA-ME; zips em
  `distribuir\saida` (Tonedraw-Windows.zip 7,5 MB, com a DLL ao lado do programa e dentro do VST3;
  código-fonte 0,5 MB). **Não publicados** (tonedraw.com e tarimbo.pt continuam como estavam).
- O stash antigo continua lá (`git stash drop` foi recusado; está todo no 8585905).

## Octaver com três teclas (25/11/2026, commit a4e75cf, instalado)

Instalado neste PC a 25/11 às 00:09 (programa, a DLL do AVX2 ao lado, e VST3); o que lá estava (o
build de 24/11 22:46) ficou em `..\copia-antes-octaver`.

Pedido do utilizador: um pedal como o Triplegraph (Jack White / CopperSound), com o Octaver lá
dentro, "discreto, não uma cópia gritante". Por isso: continua a ser o mosaico OCTAVER, as teclas
são botões no estilo do Palco (nada de teclas de telégrafo), sem loop auxiliar, sem o nome.
- DSP (`Pedais.*`, `Oitava.*`): `Octaver::Vozes` (abaixo, acima, corte, níveis, direto, modo); o
  `process` antigo (só a oitava abaixo) ficou como atalho. Oitava acima por modo: Clássico = filtro
  de banda (SVF, Q 3) que segue o período medido pelo Schmitt trigger, ao quadrado, sobre o
  envelope (sem o filtro, o 2.º harmónico dava a nota original quase ao mesmo volume); Natural =
  `NaturalOctave` com razão 2 (lê ao dobro e salta para trás >= 15 ms); Acordes = `ChordOctave` com
  razão 2 (regiões até meio caminho; harmónicos acima de Nyquist saem). Portas de 6 ms por voz; o
  corte multiplica o direto por (1 - corte). Os motores correm até 3 s depois de tudo desligado.
  `classicUpGain` 5,2 (a meio entre a frase sintética e uma nota solta).
- Parâmetros novos: `oct_up_on`, `oct_up_level` (60%), `oct_cut_on`, `oct_down_key` e `oct_up_key`
  (escolha: 0 Segurar, 1 Trinco). `oct_on` continua a ser a oitava abaixo (presets, W, pad 2).
- MIDI aprendido: `isHeldKey` (o corte, e cada oitava em Segurar) liga na nota/CC>0 e volta ao
  valor de antes na nota a desligar/CC 0 (`heldNote`, `heldCC`). Um MIDI aprendido em `oct_on`
  passou a segurar (está no LEIA-ME).
- Palco: `OctaverTile` (teclas em baixo, `keyArea`; escondem-se abaixo de 66x110 px; clique direito
  = MIDI learn da tecla; funcionam no modo concerto), `StageView::octaverKey`. Painel: Modo, Oitava
  abaixo, Oitava acima, Direto, Tecla abaixo, Tecla acima.
- Testes: 252 a passar (oitava acima em cada modo no Mi grave e no Lá, corte, sem estalos ao
  alternar a cada 50 ms, motores quentes, volumes, teclas no Palco, MIDI). Volume da oitava acima
  sozinha: -0,1 a -0,8 dB na frase sintética, -0,2 a -1,5 dB na DI. Para ouvir: `..\audicao\21`-`25`.
- **Por ouvir:** o timbre da oitava acima em cada modo e o "ao ritmo" com a guitarra.

## Feito a 24/11 à noite (com commits, sem push, instalado)

Pedido do utilizador: "tudo" o que dava para fazer sem guitarra. Um commit por assunto; 243 testes
a passar no fim. **Instalado neste PC a 24/11 às 22:46** (programa, `Tonedraw-NAM-AVX2.dll` ao lado
dele e VST3 com a DLL dentro); o que lá estava (o de 20:01, só com o `/fp:fast`) ficou em
`..\copia-antes-tudo`. Ao instalar à mão, copiar sempre a DLL junto com o `Tonedraw.exe`.

- **Modelos NAM sem trinco** (60a9099): cada canal tem uma `NamTroca*` atómica de entrada; a thread
  de áudio leva-a no bloco seguinte e cruza o modelo antigo com o novo em 40 ms (cosseno levantado;
  o som direto conta como modelo); a troca antiga volta pela fila `namLixo` (AbstractFifo) e quem
  troca a seguir apaga-a. Dois atrasos de alinhamento (`alinhamentos`) para os dois caminhos do
  crossfade. Antes de tocar o primeiro bloco depois do `prepareToPlay`, o modelo entra logo (os
  testes que carregam e medem logo não mudaram). Testes: sem saltos (sem crossfade dava 0,82) e
  300 trocas noutra thread sem nunca passar o som direto.
- **Overdrive e Tremolo** (8585905): o que estava no stash, mais o × dos dois, o "+ PEDAL" que os põe
  no lugar onde soam e o Nível do Overdrive a compensar o Drive (tabela em `Pedais.cpp`, medida em 5
  pontos e interpolada; a meio caminho entre a guitarra sintética, +0,6 a +1,4 dB, e a DI de
  referência, -0,6 a -1,1 dB). Para ouvir: `..\audicao\16` a `20`. `BactoneTeste --volume` mede o
  volume percebido de ficheiros WAV. **Por ouvir: o timbre dos dois.**
- **Teclas pelas zonas** (be14630): `StageView::teclaDe` tira-as de `disposicao::zonas()`: Q-T em
  frente, A-G no loop, C V B synth/arpeggiator/looper (Z, X, espaço e 1-3 como antes). Mudaram o
  Boost, o Delay, o Reverb, o Synth, o Arpeggiator e o Looper; o EQ (liga/desliga `geq_on`), o
  Overdrive e o Tremolo passaram a ter tecla.
- **Ecrã clássico apagado** (c5c9c13): o `BactoneEditor` só tem o Palco, o menu do MIDI learn, o
  Gravar DI, o Guardar preset, Ctrl+Z/Y e o relógio. Saíram o `Learnable`, o `TunerDisplay` e o
  `--controlos` das capturas. O ponto azul do MIDI aprendido vale para qualquer parâmetro.
- **Motor NAM com AVX2** (bb01b9f): `Tonedraw-NAM-AVX2.dll` (NAM com `/arch:AVX2 /fp:fast`, fronteira
  em C em `NamMotorApi.h`), carregada por `NamMotor.cpp` se o processador tiver AVX2, FMA, F16C,
  MOVBE, BMI1/2 e LZCNT e o Windows guardar os YMM; senão o motor normal. `TONEDRAW_NAM_MOTOR=normal`
  obriga ao normal. Neste PC: -47% de CPU no A1, -34% no A2, nulo de -112/-130 dB. O zip
  (`montar-zip.ps1`) e o `INSTALAR.bat` levam a DLL. **Por ver num anfitrião a sério** (Reaper,
  Studio One): o plugin carrega a DLL de dentro do pacote (`currentExecutableFile` do JUCE é o
  `.vst3`); os testes só cobrem o programa.
- A versão no `CMakeLists.txt` continua 0.20; os comentários novos já dizem "v0.21".
- Pormenor visto e deixado: no mosaico do EQ, as etiquetas das frequências tocam-se umas nas
  outras quando o mosaico é estreito (já era assim).
- Por fazer: ouvir tudo (só NAM, `/fp:fast`, Overdrive, Tremolo, o crossfade das trocas); ver o
  plugin num anfitrião; apagar o stash; o resto de "A seguir".

## Em curso: ramo `nam/biblioteca` (a partir da v0.20; 21/11/2026)

- A 26/11, a pedido do utilizador: push do `nam/biblioteca` e o `main` avançou até ele (sem
  merge: já continha o `main`). No GitHub, `main` = `nam/biblioteca` = v0.21. O `corrige/volumes-di`
  (v0.20) ficou para trás, já incluído. Trabalhar a partir do `main`.

- Biblioteca de modelos NAM e de IR (`Source/Biblioteca.*`): importar (botão ou arrastar para a
  janela) copia para `Documentos\Molibdenium\NAM` e `\IR`; cada canal do Palco tem a lista do
  amp e a cabine tem um mosaico próprio na fila dos canais.
- A cabine de cada modelo vem do "gear_type" dos metadados (amp_cab e amp_pedal_cab: já tem;
  amp, pedal_amp, preamp: precisa; pedal: só pedal, precisa de amp e cabine; studio ou nada: não
  diz). O utilizador pode dizer (ficheiro `.cabines` na pasta da biblioteca; um modelo de fora é
  copiado para lá primeiro). Num canal cujo modelo já tem cabine, a cabine não se aplica.
- Revisão do PR #2 corrigida (os 11 pontos): IR de mais de 2 s recusada, pasta com mais de 50
  ficheiros recusada e IR de uma pasta não troca a cabine, `.nam` validado com o motor, ficheiro do
  NAM com trinco, clique direito no modo Editar ignorado, lista e ● escondidos em mosaicos
  pequenos, listas com as cores do tema (`menuLook`), cada janela volta a pôr o seu tema antes de
  pintar (`garanteTema`), e o aviso dos presets com NAM full rig nas novidades do LEIA-ME.
- A biblioteca lê as subpastas (marca › amp › canal...) e as listas do amp e da cabine mostram-nas
  em submenus (`Arvore` em `Palco.cpp`), com visto no caminho do escolhido. Um ficheiro numa
  subpasta é da biblioteca (`isAChildOf`): importá-lo não o copia, e o `.cabines` fica na pasta dele.
- `leNam` não faz o parse dos pesos: lê os primeiros 16 KB e, se os metadados não estiverem lá,
  os últimos 16 KB (743 dos 1.209 modelos de `Documentos\Molibdenium\NAM` têm-nos no fim); o
  ficheiro todo só em último caso. `BactoneTeste --biblioteca` mede: 0,2 s a primeira leitura dos
  1.209 modelos, 0,09 s as seguintes, 0,1 s a montar a lista do amp.
- Os testes usam uma biblioteca temporária (`abreEditor`); `--captura ... --nam-exemplos` mostra
  os três casos.
- Reamostragem do NAM (`Source/Reamostrador.*`, 22/11/2026): um modelo treinado a outra taxa (48 kHz
  se o ficheiro não diz) corre à taxa dele, com ida e volta por um sinc com janela de Kaiser (fases
  exatas, corte a 97% do Nyquist mais baixo, 16 zeros de cada lado). Os "Linear" adaptam-se sozinhos.
  Latência fixa: 33 amostras a 44,1 kHz, 64 a 96 kHz; anuncia-se a maior dos três canais, e
  `alignAmpPath` atrasa o caminho mais rápido. Testes: impulso
  com blocos aleatórios, resto de -68 dB depois de anular, harmónicos a 0,002 dB dos de 48 kHz.
- Calibração da entrada do NAM (22/11/2026): ao Gain soma-se placa - `input_level_dbu` do modelo
  (limitado a ±30 dB), só se ligada e se o modelo diz o nível (785 dos 1.209 modelos da biblioteca
  deste PC dizem: +12,2, +13, +15, +19 e +22,9 dBu). Fora dos presets: `Documentos\Molibdenium\
  Calibração da entrada.xml` (`setCalibrationFile`; os testes e o `abreEditor` usam outro). Na lista
  do amp, submenu "Calibrar a entrada" (ids 30 e 40-66). Vem desligada.
- Motor NAM: `/fp:fast`, sem trinco e com AVX2 numa DLL (ver "Feito a 24/11 à noite").
- Zonas do Palco (de cima para baixo): AMP E COLUNA, PEDAIS EM FRENTE, SYNTH, PEDAIS NO LOOP e TOOLS
  (`disposicao::zonas()`). Cada mosaico fica na sua zona; um `Palco.json` de antes das zonas
  ("versao": 1) é arrumado sozinho. As teclas de atalho seguem as zonas (`StageView::teclaDe`).
- Modo Editar do Palco (`Source/Disposicao.*` e `LayoutEditor` em `Palco.cpp`): filas de mosaicos
  com altura e larguras relativas, escondidos, cor por mosaico (paleta) e tema (escuro, claro,
  contraste: as cores neutras de `stage::colours` mudam). Uma disposição para o programa, em
  `Documentos\Molibdenium\Palco.json`; os testes usam outra (`abreEditor`). Capturas: `--editar`,
  `--cores`, `--tema claro`.
- Testes da interface sem ecrã: rato simulado (`arrasta`/`clica` em `Teste.cpp`) no modo Editar e
  nos mosaicos, e as listas separadas do que fazem (`ampMenu`, `cabMenu`... devolvem o menu e a
  ação). Por ver na aplicação a sério: o desenho dos menus, a janela de escolher ficheiros e o
  arrastar do Explorador (o Windows é que os trata).
- Neste PC (25/11): o programa em `%LOCALAPPDATA%\Programs\Tonedraw` (build de 25/11 01:26, com a
  `Tonedraw-NAM-AVX2.dll` ao lado) e o VST3 em `C:\Program Files\Common Files\VST3\Tonedraw.vst3`
  (01:25, com a DLL dentro) são a v0.21 (commit f1a1a7c). O
  Molibdenium já não está instalado. Cópias do que esteve instalado: as pastas `..\copia-antes-*`
  (a mais recente é `..\copia-antes-v021`, o build do Octaver de 25/11 00:09).

## Decisões

- **Repositório público no GitHub** (29/11/2026, decisão do utilizador: os minutos do Actions de um repositório privado esgotaram-se; público é grátis e sem limite). Continua no GitHub. Os testes correm primeiro em Linux na sessão; o Windows do GitHub é a última verificação e a «Versão» faz-se lá. Ao utilizador incomoda que façam fork: há uma tarefa agendada («Vigiar forks e favoritos do Tonedraw», de 2 em 2 h) que o avisa ao primeiro fork ou estrela. Nunca pôr no git dados da conta do alojamento (`distribuir/site/.hostinger/` está no `.gitignore`).
- **Zip pessoal só com os favoritos** (utilizador, 30/11/2026): o `montar-zip.ps1 -ComBiblioteca` leva só os modelos NAM do `.favoritos` (35 escolhidos a 30/11) e o próprio `.favoritos`. O zip público continua sem modelos. Apagar os outros modelos do PC dele fica por fazer, numa sessão no PC (pediu-o e depois deixou cair: «esquecer»).
- **Vendas: só mais tarde** (utilizador, 29/11/2026): o Tonedraw é para vender um dia, mas por agora não se fala de vendas, preços, licenças comerciais nem procedimentos de venda; não o mencionar a cada trabalho. Até lá, continuar a evitar código GPL de terceiros (implementar a partir dos artigos; MIT/BSD pode entrar, com créditos), para não fechar a porta.
- **Licença AGPLv3** para o programa todo; o código-fonte publica-se ao lado do programa.
  ASIO SDK e VST3 SDK nos termos da GPLv3. Copyright: "os autores do Molibdenium".
- Só algoritmos de domínio público ou com licença livre; confirmar a licença de cada biblioteca
  antes de a incluir. Nada de tecnologia proprietária nem de tracking.
- Runtime do MSVC estático (o programa não precisa do Visual C++ Redistributable). Ao mudar o
  CMakeLists a meio de uma compilação, recompilar com `--clean-first`.
- Nos `.bat`, os parênteses dentro de `echo` em blocos `if ( )` levam `^( ^)`.
- O `instalar.bat` da raiz é o de desenvolvimento; o dos utilizadores é `distribuir\INSTALAR.bat`.

## A seguir (por decidir)

- Link para a página no menu do tarimbo.pt: `assets/js/layout.js`, lista `PAGINAS`, e subir
  `layout.js?v=95` nas páginas. Ainda não feito (agora para `/molibdenium/`).
- Assinar o programa (sem assinatura, o Windows mostra "O Windows protegeu o computador").
- Versão Mac: `.github/workflows/mac.yml` só corre à mão (Actions › Mac › "Run workflow"),
  para poupar os minutos de Mac do repositório privado.
