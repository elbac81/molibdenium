// A análise crítica: o que se encontrou no ecrã de hoje, o que os outros fazem, e as quatro alternativas lado a lado.
// Os factos vêm do código da versão 1.27, de capturas do próprio programa e de manuais e análises de outros modeladores.
(function (TD) {
'use strict';

// Cada achado: título (a afirmação), a prova, o que fazer, as alternativas onde se vê resolvido e, se tiver sítio, o pino na captura.
const ACHADOS = [
  { g: 'O som', sub: 'O ecrã não mostra a ordem verdadeira do som', i: [
    { t: 'A fila «In the loop» junta três sítios diferentes do som', pino: [88, 404],
      e: 'O EQ vem de origem entre o amp e a coluna. O Chorus e os outros soam depois da coluna, do outboard e do Master. O Delay e o Reverb soam sempre no fim, por esta ordem: arrastá-los na fila só serve para os tirar.',
      f: 'Desenhar cada pedal onde soa. O Delay e o Reverb presos no fim, com um cadeado.', alt: 'ABCD' },
    { t: 'O ecrã lê-se do amp para os pedais; o som vai dos pedais para o amp', pino: [1138, 98],
      e: 'O amp está por cima dos pedais que entram antes dele, e o outboard ao lado de pedais que soam depois dele. Em todos os modeladores que vi, ler o ecrã é seguir o som.',
      f: 'Já escolheste a ordem do som no simulador. As quatro mantêm-na.', alt: 'ABCD' },
    { t: 'Há quatro maneiras de dizer onde um pedal está',
      e: 'Arrastar na fila; as pílulas Front, Loop e Post do EQ; o botão «In front» do Arpeggiator; o botão rotativo «Position» do Synth. O Looper diz «at the end of the chain» de um lado e «after the amp» do outro.',
      f: 'Uma só: o sítio no ecrã. Onde não dá para arrastar, o mesmo comando em todos.', alt: 'ABCD' }
  ] },
  { g: 'O trabalho', sub: 'Há funções que só aparecem a quem já sabe onde estão', i: [
    { t: 'Seis funções só aparecem a carregar e esperar', pino: [1128, 22],
      e: 'Pedal: 0,35 s abre a gaveta. Patch: 0,6 s abre o menu. Gate, afinador e Tap: 1 s abre o ruído, o afinador em grande e o metrónomo. Nas listas, o toque longo muda o nome. Nada no ecrã o diz, e são três tempos diferentes. O MIDI learn está só no botão direito do rato.',
      f: 'Um botão pequeno à vista para cada uma: calar, afinador em grande, metrónomo, abrir.', alt: 'ABCD' },
    { t: 'Ligar e abrir disputam o mesmo toque', pino: [356, 268],
      e: 'Um toque no mosaico liga ou desliga; para abrir sem mexer no som é preciso segurar. Escolheste-o a pensar no palco, e aí está certo. A montar um som, quem clica para ver muda o que está a ouvir. Nos modeladores com ecrã tátil que vi, tocar abre e ligar faz-se no pé ou num interruptor; só um liga ao toque.',
      f: 'Duas zonas em cada pedal: o corpo abre, o interruptor liga. No palco, tocar continua a ligar.', alt: 'ABD', meio: 'C' },
    { t: 'Trocar um pedal são três passos e pede um lugar vago',
      e: 'Cada fila tem quatro lugares. Cheia, o «+» desaparece: tira-se um pedal (arrastando para fora ou com o botão direito), carrega-se no «+» e escolhe-se o novo.',
      f: '«Swap» no próprio pedal: o novo entra no mesmo lugar.', alt: 'ABCD' },
    { t: 'Há dois sistemas de memórias, e um está meio escondido', pino: [84, 760],
      e: 'Os oito patches estão à vista. Os presets ficaram por trás, mas as setas ← e →, o Ctrl+S, o Program Change do MIDI e o nome no topo do Live mode ainda falam com os presets, não com os patches.',
      f: 'Um só. As setas, o Ctrl+S e o MIDI passam a falar com os patches. É decisão tua: mexe com quem usa presets.', alt: '' },
    { t: 'Quatro ajustes ficaram sem porta', pino: [84, 246],
      e: 'O ganho de entrada, o Tight, «Loop antes da coluna» e «Botões por canal» estavam no AJUSTAR do amp, que saiu na v0.81. Pelo código, não encontrei outro caminho no ecrã para lá chegar.',
      f: 'Um sítio junto do amp para os quatro.', alt: 'AD' },
    { t: 'O Live mode é o mesmo ecrã pintado de preto', pino: [1238, 884],
      e: 'Mantém a gaveta, trancada, com 19 % do ecrã, o outboard e os botões pequenos. Os nomes dos patches têm letras de 13 px: 2 a 3 mm num portátil de 15,6 polegadas. Para ler de pé, a 1,7 m, a norma pede 8 a 11 mm.',
      img: ['img/live-hoje.webp', 1600, 940, 'O Live mode do Tonedraw 1.27: o mesmo ecrã do rig, em preto.', 'O Live mode de hoje.'],
      f: 'Um palco só com o que se usa a tocar: patch, canal, pedais, afinador e tempo, em grande.', alt: 'ABCD', nota: 'É o mesmo palco nas quatro: abre no botão «Live mode» (na C, no separador «Stage»).' },
    { t: 'Abrir uma música tapa o rig', pino: [518, 22],
      e: 'Os separadores YouTube e Backing tracks abrem por cima do amp e dos pedais. Para ver a onda e o A–B perde-se o rig; para mexer no rig perde-se a música, e fica só o mini-leitor do rodapé.',
      f: 'Um ecrã para tocar: a música em cima; patches, canal e pedais por baixo.', alt: 'C' }
  ] },
  { g: 'Os pedais', sub: 'Cada gaveta arruma-se à sua maneira',
    fig: ['img/gavetas.webp', 1460, 1102, 'Cinco gavetas do Tonedraw 1.27, com o sítio onde se escolhe o som pronto contornado a laranja em cada uma.', 'Cinco gavetas de hoje. A laranja, onde se escolhe o som pronto em cada uma: dois menus diferentes, uma grelha, um «Sounds» e um «Recipes».'], i: [
    { t: 'Dezassete gavetas, cinco maneiras de escolher um som pronto', pino: [440, 562],
      e: 'Há mais de 140 sons prontos em 13 pedais. Escolhem-se por um menu «Ready sounds ›» em cinco deles, pelo nome num botão no Octaver, por uma grelha de pílulas noutros cinco, por «Sounds ▾» no EQ e por «Recipes ▾» no Overdrive.',
      f: 'O mesmo visor em todos: o nome do som, as setas ‹ › e um ponto quando lhe mexeste.', alt: 'ABCD' },
    { t: 'A mesma grelha azul quer dizer três coisas',
      e: 'É o modo no Delay (Tape, Analog…), o som pronto no Auto-wah (Funk, Quack…) e a divisão do tempo no Chorus (From tap, 4 bars…). Em cinco pedais a grelha do tempo, com 10 a 12 opções, ocupa o melhor lugar da gaveta.',
      f: 'O modo numa barra, o som no visor e o tempo num comando pequeno.', alt: 'ABCD' },
    { t: 'Os botões começam num sítio diferente em cada pedal', pino: [990, 562],
      e: 'A linha que separa o bloco da esquerda dos botões cai em cinco sítios, dos 340 aos 700 px. O Auto-wah mostra 4 botões grandes; o Delay, 13 pequenos, com etiquetas de 7 px de altura.',
      f: 'Quatro principais sempre no mesmo sítio e do mesmo tamanho; o resto em grupos com nome.', alt: 'ABC', meio: 'D' },
    { t: 'Treze escolhas estão vestidas de botão rotativo',
      e: 'Ratio, 2nd mode, Mode, Circuit, Wave, Position, Division, Octaves, Pattern, Sound, Steps, Notes e 2nd head são listas de opções, mas desenham-se como botões: não se vê o que há para escolher sem rodar.',
      f: 'Uma escolha com o nome da opção à vista e duas setas.', alt: 'ABCD' },
    { t: 'Os mosaicos são grandes e dizem pouco; a gaveta é pequena e diz muito',
      e: 'Os oito mosaicos ocupam 17 % do ecrã para dizer um nome e ligado ou desligado. A gaveta tem 19 % e chega a levar 13 botões e 15 pílulas.',
      f: 'Mosaicos mais pequenos (já escolheste), e mais espaço ou mais botões à vista para quem tem muitos.', alt: 'AB', meio: 'CD' }
  ] },
  { g: 'O aspeto', sub: 'Pormenores que pesam mais do que parecem', i: [
    { t: 'O que mais chama a atenção no rodapé é um aviso do sistema',
      e: '«Update to 1.23.0» é o único botão azul cheio do rodapé, ao lado do Live mode.',
      f: 'Um ponto azul no botão Options.', alt: 'ABCD' },
    { t: 'Os alvos mais pequenos são os que se usam a tocar', pino: [1290, 22],
      e: 'Tap: 36 × 26 px. A–B: 38 × 25. Setas dos modelos: 34 × 34. A Microsoft dá 40 × 40 como mínimo para tocar e sugere 44 × 44 em ecrãs táteis. E a janela só encolhe: abaixo de 1600 px de largura tudo diminui; acima, nada cresce.',
      f: 'No palco, nada abaixo de 44 px. No resto, 34 px de mínimo.', alt: 'ABCD' },
    { t: 'Os atalhos do teclado existem e ninguém os vê',
      e: 'Q, W, R, T… ligam pedais, 1 a 3 trocam de canal, a barra de espaço marca o tempo. O programa guarda a letra de cada pedal, mas nunca a desenha.',
      f: 'A letra no canto do mosaico, para quem a quiser ver.', alt: '' }
  ] }
];

const BEM = [
  'O afinador sempre à vista, e calar é um toque. Noutros é preciso abrir um ecrã.',
  'Mais de 140 sons prontos, com «Steady volume» e «Match volume».',
  'Nivelar o volume dos patches. Os saltos de volume entre presets são das queixas mais repetidas nos outros.',
  'Ao trocar de patch, as repetições do delay e a cauda do reverb continuam.',
  'O ecrã de juntar um pedal, com a descrição e os botões principais.',
  'A lista de modelos com procura, favoritos e recentes.',
  'O «Save» no patch ativo, com «Undo» durante seis segundos.',
  'Os sete passos da primeira utilização.'
];

// O que os outros fazem: o padrão, quem o faz e onde o li.
const FORA = [
  ['A cadeia numa linha e um só editor para o bloco escolhido', 'Helix Native, AmpliTube 5, Genome, TONE3000, UA Paradise', 'A'],
  ['Tocar abre; ligar é outro gesto', 'Quad Cortex, Tone Master Pro, HeadRush, Helix Stadium, Anagram. A Neural e a Fender juntaram o duplo toque para ligar depois do lançamento.', 'ABD'],
  ['Lugares com tipo, como num rig a sério: antes do amp, amp e coluna, depois', 'UA Paradise (5 + 5 lugares), TONE3000 (Pedal, Outboard, Spaces), Kemper', 'ABCD'],
  ['Poucos botões na cara de cada pedal, o resto a pedido', 'Neural Archetype (2 a 4 por pedal), TONEX, Blue Cat Axiom', 'B'],
  ['Uma vista de palco à parte, sem editores e com tudo maior', 'MainStage, Gig Performer, Quad Cortex (Gig View), Helix Stadium, TH-U, AmpliTube', 'ABCD'],
  ['O leitor de músicas ligado ao som', 'Boss Katana:GO (marcadores que trocam o som a meio da música), Spark (acordes, abrandar, repetir)', 'C']
];
const QUEIXAS = ['saltos de volume entre presets', 'corte de som ao trocar de preset', 'gestos de segurar e de duplo toque que mudam de aparelho para aparelho', 'letras pequenas no palco', 'cadeias que não se podem reordenar', 'janelas que não crescem em ecrãs grandes'];

// As quatro lado a lado: 2 = resolve, 1 = em parte, 0 = não.
const GRELHA = [
  ['Cada pedal desenhado onde soa (EQ, Delay, Reverb)', [1, 2, 2, 2, 2]],
  ['Abrir e ligar em sítios separados', [0, 2, 2, 1, 2]],
  ['A mesma arrumação em todos os pedais', [1, 2, 2, 2, 1]],
  ['Espaço para os pedais com muitos botões', [0, 2, 1, 0, 1]],
  ['Mexer num pedal sem o abrir', [0, 0, 2, 0, 2]],
  ['Trocar um pedal no mesmo lugar', [0, 2, 2, 2, 2]],
  ['Os ajustes do amp que ficaram sem porta', [0, 2, 0, 0, 2]],
  ['Tocar por cima de uma música com o rig à vista', [0, 0, 0, 2, 0]],
  ['O amp e a coluna sempre à vista, como escolheste', [2, 0, 2, 2, 1]],
  ['Bom com o dedo num ecrã tátil', [1, 2, 1, 1, 0]],
  ['Pouco trabalho para passar ao programa', [2, 1, 0, 1, 1]]
];

const FONTES = {
  lidas: [
    ['Sound On Sound: Helix Native', 'https://www.soundonsound.com/reviews/line-6-helix-native'],
    ['Sound On Sound: AmpliTube 5', 'https://www.soundonsound.com/reviews/ik-multimedia-amplitube-5'],
    ['Sound On Sound: Genome', 'https://www.soundonsound.com/reviews/two-notes-genome'],
    ['Sound On Sound: UA Paradise Guitar Studio', 'https://www.soundonsound.com/reviews/universal-audio-paradise-guitar-studio'],
    ['TONE3000: guia do plugin', 'https://www.tone3000.com/guides/tone3000-plugin'],
    ['Neural DSP: manual do Quad Cortex', 'https://neuraldsp.com/manual/quad-cortex'],
    ['Neural DSP: manual de um Archetype X', 'https://neuraldsp.com/manual/archetype-tim-henson-x'],
    ['Sound On Sound: Tone Master Pro', 'https://www.soundonsound.com/reviews/fender-tone-master-pro'],
    ['Sound On Sound: HeadRush Gigboard', 'https://www.soundonsound.com/reviews/headrush-gigboard'],
    ['Sound On Sound: Helix Stadium XL', 'https://www.soundonsound.com/reviews/line-6-helix-stadium-xl'],
    ['Sound On Sound: Boss GT-1000', 'https://www.soundonsound.com/reviews/boss-gt-1000'],
    ['W3C: WCAG 2.2', 'https://www.w3.org/TR/WCAG22/']
  ],
  resumo: [
    ['Microsoft: tamanho dos alvos de toque', 'https://learn.microsoft.com/en-us/windows/apps/design/input/guidelines-for-targeting'],
    ['Altura das letras e distância (cita a ISO 9241-303)', 'https://accessibility.tools/docs/wayfinding/viewing-distance'],
    ['Boss Tone Studio para Katana:GO (manual)', 'https://static.roland.com/assets/media/pdf/KATANA_GO_BTS_eng02_W.pdf'],
    ['Apple MainStage (manual)', 'https://help.apple.com/pdf/mainstage/en_US/mainstage-user-guide.pdf'],
    ['Darkglass Anagram (manual)', 'https://api.darkglass.com/static/Anagram-Manual.pdf'],
    ['Gig Performer (manual)', 'https://gigperformer.com/docs_5_0/UserManualOnline/setlist-view.html']
  ]
};

const esc = TD.esc;
const chips = (a, meio) => ['A', 'B', 'C', 'D'].map(l => a.includes(l) ? `<a class="chp on" href="#${l.toLowerCase()}">${l}</a>` : (meio || '').includes(l) ? `<a class="chp meio" href="#${l.toLowerCase()}" title="Em parte">${l}</a>` : `<span class="chp">${l}</span>`).join('');

TD.analise = el => {
  let n = 0;
  const pinos = [];
  const fig = (f, cls) => `<figure class="${cls}"><div class="scroll"><img src="${f[0]}" width="${f[1]}" height="${f[2]}" alt="${esc(f[3])}"></div><figcaption>${f[4]}</figcaption></figure>`;
  const grupos = ACHADOS.map(g => `<section class="an-g"><h2><span>${g.g}</span>${g.sub}</h2>${g.fig ? fig(g.fig, 'an-prova') : ''}${g.i.map(x => {
    n++; if (x.pino) pinos.push([n, x.pino, x.t]);
    return `<article class="ach" id="p${n}"><div class="ach-n">${n}</div><div class="ach-t"><h3>${x.t}</h3><p>${x.e}</p>${x.img ? fig(x.img, 'ach-img') : ''}</div>
      <div class="ach-f"><span class="rot">O que fazer</span><p>${x.f}</p>${x.nota ? `<p class="obs">${x.nota}</p>` : ''}</div>
      <div class="ach-a"><span class="rot">${x.alt || x.meio ? 'Onde se vê' : 'Fora das maquetes'}</span><div>${x.alt || x.meio ? chips(x.alt, x.meio) : ''}</div></div></article>`;
  }).join('')}</section>`).join('');

  el.innerHTML = `<div class="an">
  <header class="an-topo"><div>
    <h2>O ecrã funciona. O que atrapalha é o que ele não mostra.</h2>
    <p class="lead">Li o código da versão 1.27, tirei capturas verdadeiras a todas as gavetas e comparei com mais de vinte modeladores. Há três problemas maiores: a ordem do som no ecrã não é a verdadeira, cada gaveta de pedal arruma-se à sua maneira, e há seis funções que só aparecem a carregar e esperar.</p></div>
    <div><p class="pede"><b>Base escolhida a 31/12: a B · Pedaleira.</b> O trabalho continua no <a href="https://claude.ai/artifact/3t8nBHk5BUG2Pu2QopchZi">simulador da base</a>; esta página fica como registo da comparação. O <a href="https://claude.ai/artifact/SUmQLNYinphtHPprQ3FwvV">teu simulador de antes</a> continua como estava.</p>
    <nav class="an-ir"><a href="#a"><b>A</b> Foco</a><a href="#b"><b>B</b> Pedaleira</a><a href="#c"><b>C</b> Três ecrãs</a><a href="#d"><b>D</b> Rack</a></nav></div>
  </header>

  <figure class="an-fig"><div class="scroll"><div class="an-img"><img src="img/hoje.webp" width="1600" height="940" alt="O ecrã do Tonedraw 1.27 com onze pontos numerados nos sítios dos achados.">
    ${pinos.map(([k, [x, y], t]) => `<a class="pino" href="#p${k}" style="left:${(x / 16).toFixed(2)}%;top:${(y / 9.4).toFixed(2)}%" title="${esc(t)}">${k}</a>`).join('')}</div></div>
    <figcaption>O programa de hoje (1.27, captura tirada do próprio código, com nomes de exemplo). Cada número leva ao achado.</figcaption></figure>

  ${grupos}

  <section class="an-g"><h2><span>Manter</span>O que já está bem, e que os outros não têm todos</h2><ul class="bem">${BEM.map(x => `<li>${x}</li>`).join('')}</ul></section>

  <section class="an-g"><h2><span>Lá fora</span>O que fazem os modeladores mais bem vistos</h2>
    <div class="scroll"><table class="stack fora"><thead><tr><th>O que fazem</th><th>Quem</th><th>Aqui</th></tr></thead><tbody>
    ${FORA.map(([p, q, a]) => `<tr><td class="name">${p}</td><td>${q}</td><td>${chips(a)}</td></tr>`).join('')}</tbody></table></div>
    <p class="queixas"><b>Queixas que se repetem nas análises e nos fóruns:</b> ${QUEIXAS.join('; ')}. As duas primeiras o Tonedraw já resolve.</p></section>

  <section class="an-g"><h2><span>Comparar</span>As quatro alternativas e o teu simulador, lado a lado</h2>
    <div class="scroll"><table class="grelha"><thead><tr><th></th><th>O teu<br>simulador</th><th><a href="#a">A<br>Foco</a></th><th><a href="#b">B<br>Pedaleira</a></th><th><a href="#c">C<br>Três ecrãs</a></th><th><a href="#d">D<br>Rack</a></th></tr></thead><tbody>
    ${GRELHA.map(([t, v]) => `<tr><td class="name">${t}</td>${v.map(x => `<td><i class="m m${x}" title="${['Não', 'Em parte', 'Sim'][x]}"></i><span class="so-leitor">${['Não', 'Em parte', 'Sim'][x]}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>
    <p class="leg"><i class="m m2"></i>sim <i class="m m1"></i>em parte <i class="m m0"></i>não. O trabalho de passar ao programa é uma estimativa minha, sem medir. O palco novo e os botões à vista para o que hoje é segurar estão nas quatro.</p>
    <p class="leg"><b>Correção de 31/12:</b> o programa já guarda nove dos 17 pedais desenhados e o código dos botões vivos (v0.49, fora do ecrã desde a v0.67). A B dá menos trabalho do que esta tabela diz.</p></section>

  <section class="an-g an-rec"><h2><span>A minha escolha</span>A C como estrutura; dentro dela, a A para montar o som</h2>
    <ol>
      <li><b>Primeiro, o que serve a qualquer desenho.</b> A mesma arrumação em todas as gavetas (achados 11 a 14), cada pedal onde soa (1), botões à vista para o que hoje é segurar (4) e o palco novo (9). É onde está a maior parte da confusão, e nada disto depende do resto.</li>
      <li><b>A estrutura da C.</b> Três ecrãs pelo que estás a fazer. Resolve o palco e o tocar por cima de uma música, que são os dois sítios onde o ecrã de hoje mais falha, sem te obrigar a largar o desenho que escolheste.</li>
      <li><b>Dentro do ecrã Sound, a A.</b> É o desenho mais usado lá fora e o único em que o Delay e o Arpeggiator cabem à vontade. O Drive e o Master ficam na linha, sempre à mão. O preço é deixares de ver o amp inteiro enquanto mexes num pedal. Se isso te custar, fica o Sound da C tal como está.</li>
      <li><b>A B fica para depois.</b> É a mais bonita e a que dá mais trabalho: um desenho por pedal (correção de 31/12: nove dos 17 já estão desenhados no programa). A ideia dos três botões na cara pode entrar mais tarde em qualquer das outras.</li>
      <li><b>A D não a punha no ecrã principal.</b> Serve bem a janela pequena do plugin dentro de um programa de gravação, onde se trabalha de rato.</li>
    </ol></section>

  <section class="an-g an-como"><h2><span>Limites</span>Como foi feito e o que não vi</h2>
    <ul><li>O que digo do programa vem do código da 1.27 e de capturas tiradas em Linux, com modelos de exemplo. Não o corri em Windows, nem com guitarra, nem num ecrã tátil.</li>
      <li>As medidas em píxeis são do ecrã a 1600 × 940. Os milímetros supõem um portátil de 15,6 polegadas em Full HD.</li>
      <li>Dos outros modeladores li manuais e análises; não os usei. Vários sites oficiais não abriram daqui (Line 6, Fractal, Kemper, Fender, Boss, IK, Positive Grid) e o Reddit ficou de fora: nesses casos servi-me da Sound On Sound e de resumos da pesquisa.</li>
      <li>Nas maquetes, os nomes dos pedais, dos modos e dos sons prontos são os do programa. Os amps, as colunas, as capturas e as músicas são inventados.</li></ul>
    <details><summary>Fontes</summary><p><b>Lidas na fonte</b></p><ul class="fontes">${FONTES.lidas.map(([t, u]) => `<li><a href="${u}">${t}</a></li>`).join('')}</ul>
      <p><b>Vistas só por resumo da pesquisa</b></p><ul class="fontes">${FONTES.resumo.map(([t, u]) => `<li><a href="${u}">${t}</a></li>`).join('')}</ul></details></section>
  </div>`;
};
})(window.TD);
