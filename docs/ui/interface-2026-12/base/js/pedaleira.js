// A base escolhida: a Pedaleira (a alternativa B). Atrás, o amp, a coluna e o rack; à frente, a tábua com os pedais.
// Por cima da B que foi escolhida: uma porta para os ajustes do amp, tocar com música sem tapar a tábua,
// a etiqueta do outboard como as outras, os três amps redesenhados e duas escolhas ainda por fazer (TD.O).
(function (TD) {
'use strict';
const { S, P, esc, $$ } = TD;

// ---------------------------------------------------------------- as escolhas por fazer
// Guardam-se à parte do som: «Repor» não lhes mexe.
const OPC = TD.OPC = { caras: ['lisas', 'desenhadas'], musica: ['tocar', 'hoje'] };
const O = TD.O = { caras: 'lisas', musica: 'tocar' };
const CH_O = 'tonedraw-base-escolhas-1';
try {
  const g = JSON.parse(localStorage.getItem(CH_O) || '{}');
  for (const c in OPC) if (OPC[c].includes(g[c])) O[c] = g[c];
} catch (e) { /* sem memória no browser: ficam as de origem */ }
TD.escolhe = (c, v) => {
  if (!OPC[c] || !OPC[c].includes(v)) return;
  O[c] = v;
  if (c === 'musica' && v === 'hoje') S.ecraC = 'som';
  try { localStorage.setItem(CH_O, JSON.stringify(O)); } catch (e) { /* não faz mal */ }
};

// ---------------------------------------------------------------- o som de origem
// Os pedais que o programa traz de origem (1.27): Compressor, Octaver, Overdrive e NAM Pedal em frente.
const novo0 = TD.novo;
TD.novo = () => Object.assign(novo0(), { vista: 'b', frente: ['COMP', 'OCT', 'OD', 'NAM'] });
let tinha = false;
try { tinha = !!localStorage.getItem(TD.CHAVE); } catch (e) { /* sem memória */ }
if (!tinha) { for (const c of Object.keys(S)) delete S[c]; Object.assign(S, TD.novo()); }
S.vista = 'b';
if (O.musica === 'hoje') S.ecraC = 'som';

// «Loop before the cabinet» (um dos ajustes que hoje não têm porta): os pedais de depois passam a soar entre
// o amp e a coluna, a seguir ao EQ. O Delay e o Reverb ficam sempre no fim (PluginProcessor, loopAntesSoa).
const zona0 = TD.zona;
const loopAntes = () => !!S.tg['AMP:Loop before the cabinet'];
TD.zona = z => {
  if (!loopAntes() || z === 'frente') return zona0(z);
  return z === 'meio' ? (S.eq && S.eqPos === 1 ? ['EQ'] : []).concat(S.pos) : S.fim.concat(S.eq && S.eqPos === 2 ? ['EQ'] : []);
};


// ---------------------------------------------------------------- os três amps e as colunas
// Três amps diferentes, um por canal (castanho e creme, preto e ouro, aço e vermelho), desenhados na maqueta
// de ../amps e passados a imagens. Tudo o que não mexe está na imagem; por cima vão os botões (os de hoje),
// os valores e o nome do modelo. A geometria é a mesma nos três (js/geo.js): ao mudar de canal nada muda de sítio.
// O botão dos ajustes abre o que hoje não tem porta: ganho de entrada, Tight, noise gate e as duas rotas.
const G = window.AMP_GEO, TIPO = ['clean', 'crunch', 'lead'];
const em = (x, y, w, h) => `left:${x}px;top:${y}px;${w ? `width:${w}px;` : ''}${h ? `height:${h}px;` : ''}`;
const amp = () => {
  const t = TIPO[S.canal];
  const botoes = G.botoes.map(([x, y, d], i) => {
    const id = TD.ampId(i), lado = Math.round(d * 1.28);   // o disco do botão ocupa 78 % do desenho
    return `<div class="a-k" style="${em(x - lado / 2, y - lado / 2)}">${TD.K(id, lado, 'nu')}</div><span class="a-v" data-vv="${id}" style="${em(x, G.valor - 7)}">${TD.txt(id)}</span>`;
  }).join('');
  return `<section class="ampn an-${t}" aria-label="${TD.CANAIS[S.canal]} amp">
    <img class="arte" src="img/amps/amp-${t}.webp" width="732" height="230" alt="" draggable="false">
    <button class="a-placa" data-a="pop:amp" style="${em(...G.placa)}" aria-label="All amps: ${esc(P.modelo())}" title="All amps"><b>${esc(P.modelo())}</b></button>
    <button class="a-bt" data-a="nam:-1" style="${em(...G.setaE)}" aria-label="Previous amp" title="Previous amp"></button>
    <button class="a-bt" data-a="nam:1" style="${em(...G.setaD)}" aria-label="Next amp" title="Next amp"></button>
    <button class="a-bt" data-a="pop:setup" style="${em(...G.ajustes)}" aria-label="Amp setup" title="Amp setup: input, noise gate and routing"></button>
    ${G.canais.map(([x, y], i) => `<button class="a-can" data-a="canal:${i}" aria-pressed="${S.canal === i}" aria-label="${TD.CANAIS[i]} channel" title="${TD.CANAIS[i]}" style="${em(x - 23, y - 16, 46, 50)}"></button>`).join('')}
    ${botoes}</section>`;
};
// Escolher um amp ou uma coluna na lista fecha a lista.
for (const a of ['namPoe', 'cabPoe']) { const f = TD.AC[a]; TD.AC[a] = (...x) => { f(...x); TD.ui.pop = null; }; }
// A coluna a condizer com o amp do canal, com tantos altifalantes como a IR diz (1, 2 ou 4).
const coluna = () => {
  const n = /1x12/.test(TD.CABS[S.cab]) ? 1 : /2x12/.test(TD.CABS[S.cab]) ? 2 : 4;
  return P.coluna().replace(P.movel(), `<div class="coln"><img class="arte" src="img/amps/col-${TIPO[S.canal]}-${n}.webp" width="222" height="228" alt="" draggable="false"></div>`);
};
const tgAmp = n => `<button class="tg ${S.tg['AMP:' + n] ? 'on' : ''}" data-a="tg:AMP:${n}" aria-pressed="${!!S.tg['AMP:' + n]}">${n}</button>`;
const pop0 = P.pop;
P.pop = () => {
  const u = TD.ui.pop;
  if (!u || u.tipo !== 'setup') return pop0();
  return `<div class="pop-f" data-a="fecha"></div><div class="pop pop-setup" role="dialog" aria-label="Amp setup"><h3>Amp setup</h3>
    <div class="su"><div class="gp"><h3>Input</h3>${TD.K('ax.0', 40, 'lado')}${TD.K('ax.1', 40, 'lado')}</div>
      <div class="gp"><h3>Noise gate</h3>${TD.K('gt.0', 40, 'lado')}${TD.K('gt.1', 40, 'lado')}${TD.K('gt.2', 40, 'lado')}</div></div>
    <div class="gp"><h3>Routing</h3><div class="st">${tgAmp('Loop before the cabinet')}${tgAmp('Knobs per channel')}</div></div>
    <p>${loopAntes() ? 'The loop pedals now sound between the amp and the cabinet.' : 'The loop pedals sound after the cabinet and the outboard.'} Delay and Reverb always come last.</p></div>`;
};

// ---------------------------------------------------------------- os pedais: caras lisas (as da B)
// A cor da caixa de cada pedal (as que o programa já tem em PedalPill::corDe) e o nome de modelo dos desenhados.
const COR = { COMP: '#4a90d9', OCT: '#a46ad8', OD: '#d9763a', NAM: '#b58cf0', BOOST: '#e0c13a', EQ: '#8a9099', CHO: '#3ac4c4', TREM: '#d95d8a', DEL: '#7c8794', REV: '#5b7fe0', SYNTH: '#6ad8a4', ARP: '#48c9a0', WAH: '#c9d84a', PEQ: '#9aa3ad', PHASER: '#e08a3a', UNIVIBE: '#b46ad8', SLICER: '#d96a9a' };
const MARCA = { COMP: 'Smart Torque', OCT: 'Chunky Brother', OD: 'Panic Attack', BOOST: 'Spark Plug', EQ: 'Seven Sisters', TREM: 'Syncope', DEL: 'Promnesia', REV: 'Narcissist' };
// Na cara do pedal os nomes compridos vão abreviados, como nos pedais a sério.
const AB = { Sensitivity: 'Sens', Frequency: 'Freq', Resonance: 'Res', 'Octave down': 'Down', 'Octave up': 'Up', Brightness: 'Bright', Intensity: 'Intens', Feedback: 'Repeat', Symmetry: 'Symm' };
const kCara = id => { const n = TD.def(id).n; return TD.K(id, 36, 'mini').replace(`<b>${esc(n)}</b>`, `<b>${AB[n] || esc(n)}</b>`); };
const legenda = id => {
  const p = TD.PED[id];
  if (p.sons && (S.som[id] !== undefined || p.sonsN === 'Model' || p.som0 !== undefined)) return p.sons[S.som[id] === undefined ? (p.som0 || 0) : S.som[id]] + (S.somEd[id] ? ' •' : '');
  if (p.modos) return p.modos[S.modo[id] === undefined ? (p.modo0 || 0) : S.modo[id]];
  return MARCA[id] || TD.FAM[p.fam].n;
};
const cadeado = id => TD.preso(id) && id !== 'EQ' ? P.ic('cadeado', 'cadeado') : '';
const cls = id => `${S.on[id] ? 'on' : ''} ${S.sel === id ? 'sel' : ''}`;
const lisa = id => {
  const p = TD.PED[id];
  const cara = p.vis === 'faders'
    ? `<div class="s-fd">${p.main.slice(0, 7).map((x, i) => `<i data-fa="${id}.${i}" style="--n:${TD.frac(id + '.' + i).toFixed(3)}"></i>`).join('')}</div>`
    : `<div class="s-ks">${[0, 1, 2].map(i => kCara(id + '.' + i)).join('')}</div>`;
  return `<div class="ped stomp ${cls(id)}" style="--c:${COR[id]};--f:${P.fam(id)}" data-ped="${id}" data-gesto="abre" tabindex="0" role="button" aria-label="Open ${p.n}">
    ${cara}<div class="s-nome"><b>${p.n}</b><span>${esc(legenda(id))}</span></div>
    <i class="led"></i><button class="pe" data-z="liga" aria-pressed="${!!S.on[id]}" aria-label="${p.n} on or off"></button>${cadeado(id)}</div>`;
};

// ---------------------------------------------------------------- os pedais: caras desenhadas (as 9 do programa)
// A arte e as posições vêm do programa (js/arte.js). Por cima vai o que mexe: botões, luzes e o pé.
const ARTE = { COMP: 'compressor', OCT: 'octaver', OD: 'overdrive', BOOST: 'boost', EQ: 'eq', CHO: 'chorus', TREM: 'tremolo', DEL: 'delay', REV: 'reverb' };
const px = v => (v / 284 * 100).toFixed(2) + '%', py = v => (v / 427 * 100).toFixed(2) + '%';
const lugar = (x, y, w) => `left:${px(x)};top:${py(y)};width:${px(w)}`;
// A que comando corresponde cada botão do desenho (os nomes mudaram um pouco desde a v0.49).
const OUTRO = { DOWN: 'octave down', UP: 'octave up', DECAY: 'size', VOICE: 'mode' };
const itemDe = (ped, nome) => {
  const n = ped === 'BOOST' && nome === 'TONE' ? 'treble' : (OUTRO[nome] || nome).toLowerCase();
  return TD.itens(ped).findIndex(x => x.n.toLowerCase() === n);
};
const disco = rot => `<svg viewBox="0 0 64 64" aria-hidden="true"><circle cx="32" cy="34.5" r="28" fill="#000a"/><circle cx="32" cy="32" r="28" class="k-aro"/><circle cx="32" cy="32" r="22" fill="url(#gk)"/><g class="ag" transform="rotate(${rot.toFixed(1)} 32 32)"><path d="M32 25V8" stroke="#fff" stroke-width="3.8" stroke-linecap="round"/></g></svg>`;
const kArte = (ped, [nome, x, y, w]) => {
  const i = itemDe(ped, nome), st = lugar(x, y, w);
  if (i < 0) return `<div class="k-arte fixo" style="${st}" title="${esc(nome)}">${disco(0)}</div>`;
  const id = ped + '.' + i, d = TD.def(id);
  // uma escolha (a voz e os díodos do Overdrive) roda por posições e muda-se na gaveta
  if (d.o) return `<div class="k-arte" style="${st}" title="${esc(d.n)}: ${esc(TD.txt(id))}">${disco(-135 + 270 * TD.val(id) / Math.max(1, d.o.length - 1))}</div>`;
  return `<div class="k k-arte" data-k="${id}" tabindex="0" role="slider" aria-label="${esc(d.n)}" aria-valuemin="${d.a}" aria-valuemax="${d.b}" aria-valuenow="${TD.val(id).toFixed(2)}" title="${esc(d.n)}" style="${st}">${disco(-135 + 270 * TD.frac(id))}</div>`;
};
const luzArte = (ped, [x, y, w, cor], i) => {
  const on = S.on[ped] && (ped === 'OCT' ? [TD.val('OCT.0') > 0, TD.val('OCT.2') <= 0, TD.val('OCT.1') > 0][i] : ped === 'REV' && i === 1 ? !!S.tg['REV:Hold'] : true);
  return `<i class="luz ${on ? 'on' : ''}" style="${lugar(x, y, w)};--c:${cor}"></i>`;
};
const peArte = (ped, [x, y, w], i) => {
  const st = lugar(x, y, w);
  if (ped === 'DEL' && i === 1) return `<button class="pe-a" data-a="tap" aria-label="Tap tempo" title="Tap tempo" style="${st}"></button>`;
  if (ped === 'REV' && i === 1) return `<button class="pe-a" data-a="tg:REV:Hold" aria-pressed="${!!S.tg['REV:Hold']}" aria-label="Freeze" title="Freeze (Hold)" style="${st}"></button>`;
  return `<button class="pe-a" data-z="liga" aria-pressed="${!!S.on[ped]}" aria-label="${TD.PED[ped].n} on or off" style="${st}"></button>`;
};
const extraArte = ped => {
  if (ped === 'EQ') { const q = TD.ARTE_EQ; return q.x.map((x, i) => `<i class="fd-arte" data-fa="EQ.${i}" style="left:${px(x)};top:${py(q.cima)};height:${py(q.baixo - q.cima)};--n:${TD.frac('EQ.' + i).toFixed(3)}"></i>`).join(''); }
  if (ped === 'DEL') return `<span class="vis-ms" data-vv="DEL.2" style="left:${px(72)};top:${py(34)};width:${px(80)};height:${py(26)}">${TD.txt('DEL.2')}</span>`;
  if (ped === 'COMP') return `<i class="vu-ag" style="left:${px(141)};top:${py(42)};height:${py(46)}"></i>`;
  if (ped === 'OCT' || ped === 'TREM') { const a = (ped === 'OCT' ? S.modo.OCT : 0) || 0; return TD.ARTE[ARTE[ped]].chips.map(([, x, y], i) => `<i class="chip-l ${i === a ? 'on' : ''}" style="left:${px(x)};top:${py(y + 3)};width:${px(5)}"></i>`).join(''); }
  return '';
};
const titulo = id => `<span class="s-leg"><b>${TD.PED[id].n}</b><i>${esc(legenda(id))}</i></span>`;
const desenhado = id => {
  const a = TD.ARTE[ARTE[id]], p = TD.PED[id];
  return `<div class="s-arte" data-ped="${id}" data-gesto="abre" tabindex="0" role="button" aria-label="Open ${p.n}"><div class="ped stomp arte ${cls(id)}" style="background-image:url(img/pedais/${ARTE[id]}.webp)">
    ${a.k.map(b => kArte(id, b)).join('')}${extraArte(id)}${a.luz.map((l, i) => luzArte(id, l, i)).join('')}${a.pe.map((q, i) => peArte(id, q, i)).join('')}${cadeado(id)}</div>${titulo(id)}</div>`;
};
// Os oito sem desenho: a mesma caixa, em alumínio escuro, com os três botões, a luz e o pé.
const simples = id => {
  const p = TD.PED[id];
  return `<div class="s-arte" data-ped="${id}" data-gesto="abre" tabindex="0" role="button" aria-label="Open ${p.n}"><div class="ped stomp arte simples ${cls(id)}" style="--c:${COR[id]}">
    <div class="s-ks">${[0, 1, 2].map(i => kCara(id + '.' + i)).join('')}</div><div class="s-des">${P.icone(id)}<b>${p.n}</b></div>
    <i class="luz ${S.on[id] ? 'on' : ''}" style="${lugar(88, 355, 9)};--c:#ff4a1f"></i><button class="pe-a" data-z="liga" aria-pressed="${!!S.on[id]}" aria-label="${p.n} on or off" style="${lugar(114, 324.9, 56.1)}"></button>${cadeado(id)}</div>${titulo(id)}</div>`;
};
const pedal = id => O.caras !== 'desenhadas' ? lisa(id) : ARTE[id] ? desenhado(id) : simples(id);
// Os faders pequenos da cara do EQ acompanham os da gaveta enquanto se arrasta.
TD.aoPor = (id, f) => { $$(`[data-fa="${id}"]`).forEach(e => e.style.setProperty('--n', f)); };

// ---------------------------------------------------------------- a tábua
const mais = z => (z === 'frente' ? S.frente.length < TD.MAX.frente : S.pos.length < TD.MAX.pos) ? `<button class="s-mais" data-a="pop:junta:${z}" aria-label="Add a pedal">${P.ic('mais')}</button>` : '';
const tabua = () => {
  const meio = TD.zona('meio'), antes = loopAntes();
  return `<div class="b-tabua ${O.caras === 'desenhadas' ? 'com-arte' : ''}"><small>In front</small>${TD.zona('frente').map(pedal).join('')}${mais('frente')}
    <div class="b-caixa"><span>to amp</span><i></i><span>from rack</span></div>${meio.length || antes ? `<small>Amp loop</small>${meio.map(pedal).join('')}${antes ? mais('pos') : ''}` : ''}
    <small>After</small>${TD.zona('pos').map(pedal).join('')}${antes ? '' : mais('pos')}</div>`;
};

// ---------------------------------------------------------------- atrás: o amp, a coluna e o rack
// «Outboard gear» escrito como «In front» e «After» (pedido do utilizador no primeiro simulador).
const tras = () => `<div class="b-tras">${amp()}${coluna()}<div class="b-rack"><small>Outboard gear</small><div class="b-rk">${P.unidade(0)}${P.unidade(1)}</div></div></div>
  <svg class="b-cabos" aria-hidden="true"><path class="cb1"/><path class="cb2"/></svg>`;

// ---------------------------------------------------------------- tocar com música (Play along)
// Hoje abrir uma música tapa o rig. Aqui a música fica no lugar do amp e da coluna; a tábua, os patches
// e a gaveta não saem do sítio, e do amp ficam à mão o canal, o Drive e o Master.
const ondas = [...Array(140)].map((_, i) => Math.round(18 + 62 * Math.abs(Math.sin(i * 0.37) * Math.cos(i * 0.11 + 1)) + 14 * Math.sin(i * 1.7) ** 2));
const musica = () => {
  const f = TD.FAIXAS[S.fx];
  return `<div class="b-tras b-musica">
    <section class="m-lista"><div class="lin"><h2>Play along</h2><div class="seg"><button class="on">Tracks</button><button data-a="fecha">YouTube</button></div></div>
      <div class="pl">${TD.FAIXAS.map((x, i) => `<button class="${i === S.fx ? 'on' : ''}" data-a="fx:${i}"><b>${esc(x[0])}</b><span>${x[1]}</span></button>`).join('')}</div></section>
    <section class="m-onda"><div class="lin"><h2>${esc(f[0])}</h2><span class="eti">1:01 / ${f[1]} · ${S.vel}% speed · key ${S.tom > 0 ? '+' : ''}${S.tom}</span></div>
      <div class="onda ${S.ab ? 'ab' : ''}">${ondas.map((h, i) => `<i style="height:${h}%" class="${i < 57 ? 'ja' : ''}"></i>`).join('')}<u></u><s></s></div>
      <div class="tc-bt"><button class="b gr ${S.toca ? 'on' : ''}" data-a="play">${P.ic(S.toca ? 'pausa' : 'play')}${S.toca ? 'Pause' : 'Play'}</button>
        <button class="b gr ${S.ab ? 'on' : ''}" data-a="ab" aria-pressed="${!!S.ab}">A–B loop</button><button class="b gr" data-a="vel" aria-label="Speed">${S.vel}%</button>
        <span class="st"><button class="b gr s" data-a="tom:-1" aria-label="Key down">–</button><b class="tom">Key ${S.tom > 0 ? '+' : ''}${S.tom}</b><button class="b gr s" data-a="tom:1" aria-label="Key up">+</button></span>
        <span class="eti" style="margin-left:auto">Track</span><div class="tr" data-h="track" style="--n:${TD.frac('track')};width:150px"><i></i></div><b class="num" data-vv="track" data-u="%">${TD.txt('track')}%</b></div></section>
    <section class="m-amp"><div class="m-can">${TD.CANAIS.map((c, i) => `<button class="${S.canal === i ? 'on' : ''}" style="--lz:${TD.LAMP[i]}" data-a="canal:${i}" aria-pressed="${S.canal === i}"><b>${c}</b><span>${esc(TD.NAMS[i][S.nam[i]])}</span></button>`).join('')}</div>
      <div class="m-k">${TD.K(TD.ampId(1), 58, 'g')}${TD.K(TD.ampId(5), 58, 'g')}</div></section></div>
  <div class="b-cabos"></div>`;
};

// ---------------------------------------------------------------- os patches como uma fila de pés
// O pé fica ao centro, por baixo do nome (pedido do utilizador); o número vai na etiqueta, à esquerda.
const pes = () => `<section class="b-pes" aria-label="Patches">${S.pat.map((x, i) => {
  const on = x && S.pa === i;
  return `<button class="${on ? 'on' : ''} ${x ? '' : 'vazio'}" data-a="pat:${i}" ${on ? 'aria-current="true"' : ''} aria-label="Patch ${i + 1}: ${x ? esc(x.n) : 'empty'}"><span class="tira"><b>${i + 1}</b><span>${x ? esc(x.n) : 'empty'}${on && S.mod ? ' •' : ''}</span></span><i class="pe-g"></i></button>`;
}).join('')}${S.mod && S.pa >= 0 && S.pat[S.pa] ? `<button class="sv gr" data-a="regrava">Save “${esc(S.pat[S.pa].n)}”</button>` : `<button class="sv" data-a="guarda">+ Save</button>`}</section>`;

// ---------------------------------------------------------------- o ecrã
const aTocar = () => O.musica === 'tocar' && S.ecraC === 'tocar';
TD.AC.comoHoje = () => { TD.ui.aviso = 'Same as today: this page opens over the rig.'; };
TD.BASE = {
  abas: () => O.musica === 'tocar'
    ? [['ecraC:som', 'Rig', !aTocar()], ['ecraC:tocar', 'Play along', aTocar()], ['palco', 'Stage', false]]
    : [['fecha', 'Rig', true], ['comoHoje', 'YouTube', false], ['comoHoje', 'Backing tracks', false]],
  corpo: () => `<div class="b-palco ${aTocar() ? 'a-tocar' : ''}">${aTocar() ? musica() : tras()}${tabua()}</div>
    ${P.gaveta(S.sel)}${pes()}${P.rodape({ semLive: O.musica === 'tocar' })}`,
  // Os dois cabos: da caixa de ligações para a entrada do amp, e do rack de volta à tábua.
  depois: raiz => {
    const pal = TD.$('.b-palco', raiz), cx = TD.$('.b-caixa', raiz), amp = TD.$('.b-tras .ampn', raiz), rack = TD.$('.b-rack', raiz), cab = TD.$('svg.b-cabos', raiz);
    if (!pal || !cx || !cab || !amp || !rack) return;
    const k = TD.escala || 1, o = pal.getBoundingClientRect(), x = e => { const r = e.getBoundingClientRect(); return [(r.left - o.left) / k, (r.right - o.left) / k]; };
    const c = (x(cx)[0] + x(cx)[1]) / 2, a = x(amp)[0] + G.jack[0], rk = (x(rack)[0] + x(rack)[1]) / 2, h = cab.clientHeight + 14;
    TD.$('.cb1', cab).setAttribute('d', `M${c - 9} ${h}C${c - 9} ${h * 0.25} ${a} ${h * 0.9} ${a} -6`);
    TD.$('.cb2', cab).setAttribute('d', `M${rk} -6C${rk} ${h * 0.9} ${c + 9} ${h * 0.25} ${c + 9} ${h}`);
  }
};
})(window.TD);
