// As peças que as alternativas partilham: cabeçalho, rodapé, medidores, mini head, coluna, outboard,
// patches, o editor de um pedal (a mesma arrumação em todos) e as listas que abrem por cima.
(function (TD) {
'use strict';
const { esc, S } = TD;
const P = TD.P = {};

const svgIc = (d, cls) => `<svg class="${cls || 'ic'}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${d}"/></svg>`;
P.icone = (ped, cls) => svgIc(TD.PED[ped].ic, cls);
const IC = {
  mudo: 'M4 9.5h3l4-3.5v12l-4-3.5H4zM16 9.5l5 5M21 9.5l-5 5', som: 'M4 9.5h3l4-3.5v12l-4-3.5H4zM15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11',
  abrir: 'M9 4H4v5M15 4h5v5M9 20H4v-5M15 20h5v-5', metro: 'M8 20h8l-3-16h-2zM12 14l5-7', cadeado: 'M7 11V8a5 5 0 0 1 10 0v3M6 11h12v9H6z',
  aberto: 'M7 11V8a5 5 0 0 1 9.6-2M6 11h12v9H6z', troca: 'M7 7h11l-3-3M17 17H6l3 3', mais: 'M12 5v14M5 12h14', lista: 'M5 7h14M5 12h14M5 17h14',
  play: 'M8 5.5v13l11-6.5z', pausa: 'M8 5v14M16 5v14', rec: 'M12 7a5 5 0 1 0 0 10a5 5 0 1 0 0-10', desfaz: 'M8 5L4 9l4 4M4 9h10a5 5 0 0 1 0 10h-3', seta: 'M9 6l6 6-6 6', setaE: 'M15 6l-6 6 6 6', pega: 'M9 6h.01M15 6h.01M9 12h.01M15 12h.01M9 18h.01M15 18h.01'
};
P.ic = (n, cls) => svgIc(IC[n], cls);
const fam = ped => TD.FAM[TD.PED[ped].fam].c;
P.fam = fam;

// ---------------------------------------------------------------- cabeçalho, medidores, rodapé
// O cabeçalho inteiro (como escolheste), com as funções que hoje só aparecem a segurar postas à vista:
// calar ao afinar, afinador em grande e metrónomo.
P.cabecalho = abas => `<header class="topo">
  <div class="logo">${TD.LOGO}<small>1.27</small></div>
  <nav class="abas">${abas.map(([a, t, on]) => `<button class="${on ? 'on' : ''}" data-a="${a}" ${on ? 'aria-current="page"' : ''}>${t}</button>`).join('')}</nav>
  <div class="afi"><span class="eti">Tuner</span><div class="afi-b"><i></i></div><b class="nota">–</b>
    <button class="ib ${S.mudo ? 'on' : ''}" data-a="mudo" aria-pressed="${!!S.mudo}" title="Mute while tuning">${P.ic(S.mudo ? 'mudo' : 'som')}</button>
    <button class="ib" data-a="pop:afinador" title="Full-screen tuner">${P.ic('abrir')}</button></div>
  <div class="bpm"><span class="eti">BPM</span><b>${S.bpm}</b><button class="b" data-a="tap">Tap</button><button class="ib" data-a="pop:metro" title="Metronome">${P.ic('metro')}</button></div>
  <div class="out">${TD.K('saida', 46, 'nu')}<div><div class="lin"><span class="eti">Output</span><b data-vv="saida" data-u=" dB">${TD.txt('saida')} dB</b></div><div class="bar"><i class="mO"></i></div><div class="bar"><i class="mO"></i></div></div></div>
</header>`;

P.medidor = dir => `<aside class="med ${dir ? 'med-d' : ''}"><b class="${dir ? 'nO' : 'nI'}">–</b><div><u><em class="${dir ? 'mO' : 'mI'}"></em></u>${[0, -3, -6, -12, -18, -24, -36, -48, -60].map(x => `<span style="top:${-x / 60 * 100}%" class="${x === -6 || x === -12 ? 'alvo' : ''}">${x}</span>`).join('')}</div><small>${dir ? 'OUT' : 'IN'}</small></aside>`;

// O rodapé: sem o «Guitar» (é o Output de cima) e sem o botão azul da atualização (passa a um ponto nas Options).
P.rodape = o => {
  o = o || {};
  const f = TD.FAIXAS[S.fx];
  return `<footer class="rod">
  <div class="dsp">DSP 37%<div class="bar"><i style="width:37%"></i></div>48 kHz · 8.3 ms</div>
  <div class="leitor"><button class="redondo" data-a="play" aria-label="${S.toca ? 'Pause' : 'Play'}">${P.ic(S.toca ? 'pausa' : 'play')}</button><span class="nome">${esc(f[0])}</span>
    <button class="b mini ${S.ab ? 'on' : ''}" data-a="ab" aria-pressed="${!!S.ab}">A–B</button><button class="b mini" data-a="vel">${S.vel}%</button>
    <span class="eti">Track</span><div class="tr" data-h="track" style="--n:${TD.frac('track')}"><i></i></div><b class="num" data-vv="track" data-u="%">${TD.txt('track')}%</b></div>
  <button class="b lp ${S.loop ? 'on' + S.loop : ''}" data-a="loop"><span class="redondo">${P.ic(S.loop === 1 ? 'rec' : S.loop === 2 ? 'pausa' : 'play')}</span>Looper<i>${['empty', 'recording', 'playing'][S.loop]}</i></button>
  ${o.semLive ? '' : `<button class="b" data-a="palco">Live mode</button>`}
  <button class="b ${S.rec ? 'grava' : ''}" data-a="rec" aria-pressed="${!!S.rec}"><i class="pt-rec"></i>${S.rec ? 'Recording' : 'Record DI'}</button>
  <button class="b" data-a="pop:opcoes">Options<i class="pt-novo" title="Update available"></i></button>
</footer>`;
};

// ---------------------------------------------------------------- amp, coluna e outboard
const modelo = () => TD.NAMS[S.canal][S.nam[S.canal]];
P.modelo = modelo;
// A mini head: um acabamento por canal (creme, dourado, aço), com os botões rotativos de hoje.
P.head = o => {
  o = o || {};
  const d = o.d || [42, 54, 46, 46, 46, 54];
  const g = `<div class="grelha"><i class="valv" style="left:24px"></i><i class="valv" style="left:71px"></i></div>`;
  return `<section class="amph ac-${TD.ACAB[S.canal]} ${S.sel === 'AMP' && o.sel ? 'sel' : ''}" style="--q:${TD.frac(TD.ampId(1)).toFixed(3)}" ${o.sel ? 'data-a="abre:AMP"' : ''}>
  <div class="pega"></div><div class="corpo"><div class="cima">${g}
    <div class="tela"><div class="n"><span class="eti">NAM model</span><b>${esc(modelo())}</b></div>
      <div class="st"><button class="b s" data-a="nam:-1" aria-label="Previous amp">‹</button><button class="b s" data-a="nam:1" aria-label="Next amp">›</button><button class="b s" data-a="pop:amp" aria-label="All amps" title="All amps">${P.ic('lista')}</button></div></div>${g}</div>
    <div class="face"><i class="jack"></i><i class="lamp" style="--lz:${TD.LAMP[S.canal]}"></i><i class="alav" style="--g:${[0, 90, 180][S.canal]}deg"><i></i></i>
      <div class="can">${TD.CANAIS.map((c, i) => `<button class="${S.canal === i ? 'on' : ''}" data-a="canal:${i}" aria-pressed="${S.canal === i}">${c}</button>`).join('')}</div>
      <div class="ks">${d.map((x, i) => TD.K(TD.ampId(i), x, x > 50 ? 'g' : '')).join('')}</div></div></div>
  <div class="pes"><i></i><i></i></div></section>`;
};
// A coluna a condizer: tantos altifalantes como a IR diz.
P.movel = () => {
  const n = TD.CABS[S.cab], q = /1x12/.test(n) ? 1 : /2x12/.test(n) ? 2 : 4;
  return `<div class="movel"><div class="cx"><b class="canto"></b><b class="canto"></b><b class="canto"></b><b class="canto"></b><div class="pano n${q}">${'<i></i>'.repeat(q)}</div></div><div class="pes"><i></i><i></i></div></div>`;
};
P.coluna = o => {
  o = o || {};
  return `<section class="cab ac-${TD.ACAB[S.canal]} ${S.cabOn ? 'on' : ''} ${S.sel === 'CAB' && o.sel ? 'sel' : ''}" ${o.sel ? 'data-a="abre:CAB"' : ''}>${P.movel()}
  <div class="d"><div class="lin"><span class="eti">Cabinet</span><button class="lig ${S.cabOn ? 'on' : ''}" data-a="cabLiga" aria-pressed="${!!S.cabOn}">${S.cabOn ? 'On' : 'Off'}</button></div>
    <b class="t">${esc(TD.CABS[S.cab])}</b>
    <div class="st"><button class="b s" data-a="cab:-1" aria-label="Previous cabinet">‹</button><button class="b s" data-a="cab:1" aria-label="Next cabinet">›</button><button class="b s" data-a="pop:cab" aria-label="All cabinets">${P.ic('lista')}</button></div></div></section>`;
};
// Uma unidade de outboard: «cheia» (com o ponteiro) ou «baixa» (uma linha).
P.unidade = (i, baixa, sel) => {
  const u = S.out[i];
  return `<section class="rack ${baixa ? 'rack-b' : ''} ${u.on ? 'on' : ''} ${S.sel === 'OUT' + i && sel ? 'sel' : ''}">
  ${baixa ? '' : `<div class="vu"><i style="--n:${u.on ? 30 + 60 * TD.frac('o' + i + '.0') : 6}"></i></div>`}
  <div class="d"><div class="lin"><span class="eti">Outboard ${i + 1}</span><button class="lig ${u.on ? 'on' : ''}" data-a="outLiga:${i}" aria-pressed="${!!u.on}">${u.on ? 'On' : 'Off'}</button></div>
    <b class="t">${esc(TD.OUTS[u.m])}</b>
    <div class="st"><button class="b s" data-a="out:${i}:-1" aria-label="Previous capture">‹</button><button class="b s" data-a="out:${i}:1" aria-label="Next capture">›</button></div></div>
  ${TD.K('o' + i + '.0', baixa ? 34 : 46, baixa ? 'lado' : '')}${TD.K('o' + i + '.1', baixa ? 34 : 46, baixa ? 'lado' : '')}</section>`;
};

// ---------------------------------------------------------------- patches
// A fila dos oito patches: o ativo aceso; se o som mudou, um ponto e o «Save» logo ali (como hoje).
P.patches = o => {
  o = o || {};
  return `<section class="pat ${o.cls || ''}" aria-label="Patches">${S.pat.map((x, i) => {
    const on = x && S.pa === i;
    return `<button class="${x ? 'ch' : ''} ${on ? 'on' : ''}" data-a="pat:${i}" ${on ? 'aria-current="true"' : ''}><span class="nu">${i + 1}</span><span class="no">${x ? esc(x.n) : 'empty'}</span>${on && S.mod ? `<i class="pt-mod" title="Changed since it was saved"></i>` : ''}</button>`;
  }).join('')}${S.mod && S.pa >= 0 ? `<button class="sv gr" data-a="regrava">Save “${esc(S.pat[S.pa].n)}”</button>` : `<button class="sv" data-a="guarda">+ Save</button>`}</section>`;
};

// ---------------------------------------------------------------- o editor de um pedal
// A mesma arrumação em todos os pedais (hoje cada gaveta arruma-se à sua maneira):
// nome e On · Som pronto · Modo · Tempo · quatro botões principais · o resto em grupos.
const E = P.ed = {};
E.som = (ped, modo) => {
  const p = TD.PED[ped];
  if (!p.sons) return '';
  const i = S.som[ped], nome = i === undefined ? (p.som0 !== undefined ? p.sons[p.som0] : p.sonsN === 'Model' ? p.sons[0] : 'Default') : p.sons[i];
  if (modo === 'lista') return `<div class="sons-l" role="listbox" aria-label="${p.sonsN || 'Sound'}">${p.sons.map((s, k) => `<button role="option" class="${k === (i === undefined ? p.som0 : i) ? 'on' : ''} ${k === i && S.somEd[ped] ? 'ed' : ''}" data-a="som:${ped}:${k}">${esc(s)}</button>`).join('')}</div>`;
  return `<div class="visor ${S.somEd[ped] ? 'ed' : ''}" data-som="${ped}"><button class="vn" data-a="pop:sons:${ped}"><span class="eti">${p.sonsN || 'Sound'}</span><b>${esc(nome)}</b></button><button class="b s" data-a="somPasso:${ped}:-1" aria-label="Previous">‹</button><button class="b s" data-a="somPasso:${ped}:1" aria-label="Next">›</button></div>`;
};
E.modo = ped => {
  const p = TD.PED[ped];
  if (!p.modos) return '';
  const a = S.modo[ped] === undefined ? (p.modo0 || 0) : S.modo[ped];
  return `<div class="seg ${p.modos.length > 5 ? 'seg-2' : ''}" role="radiogroup" aria-label="${p.modoN}">${p.modos.map((m, i) => `<button role="radio" aria-checked="${i === a}" class="${i === a ? 'on' : ''}" data-a="modo:${ped}:${i}">${esc(m)}</button>`).join('')}</div>`;
};
E.pos = () => `<div class="seg" role="radiogroup" aria-label="Where">${['Front', 'Amp loop', 'Post'].map((m, i) => `<button role="radio" aria-checked="${i === S.eqPos}" class="${i === S.eqPos ? 'on' : ''}" data-a="eqPos:${i}">${m}</button>`).join('')}</div>`;
E.tempo = ped => TD.PED[ped].sync ? `<div class="e e-lado"><b>Tempo</b><div><button data-a="sync:${ped}:-1" aria-label="Previous division">‹</button><span>${TD.SYNC[S.sync[ped] || 0]}</span><button data-a="sync:${ped}:1" aria-label="Next division">›</button></div></div>` : '';
E.tgs = ped => {
  const p = TD.PED[ped];
  return (p.tg || []).map(n => `<button class="tg ${S.tg[ped + ':' + n] ? 'on' : ''}" data-a="tg:${ped}:${n}" aria-pressed="${!!S.tg[ped + ':' + n]}">${n}</button>`).join('') + (p.acoes || []).map(n => `<button class="b ac">${n}</button>`).join('');
};
E.liga = ped => `<button class="lig lig-g ${S.on[ped] ? 'on' : ''}" data-a="liga:${ped}" aria-pressed="${!!S.on[ped]}">${S.on[ped] ? 'On' : 'Off'}</button>`;
// Os quatro principais (no EQ, os faders).
E.main = (ped, d) => TD.PED[ped].vis === 'faders'
  ? `<div class="fads">${TD.PED[ped].main.map((x, i) => { const id = ped + '.' + i; return `<div class="k fd" data-k="${id}" tabindex="0" role="slider" aria-label="${x.n}" aria-valuenow="${TD.val(id)}" style="--n:${TD.frac(id)}"><span class="k-v">${TD.txt(id)}</span><div><i></i></div><b>${x.n}</b></div>`; }).join('')}</div>`
  : `<div class="mainks">${TD.PED[ped].main.map((x, i) => TD.K(ped + '.' + i, d, 'g')).join('')}</div>`;
// O resto, em grupos com nome; cada comando com o nome e o valor ao lado.
E.mais = (ped, d) => {
  const p = TD.PED[ped];
  let n = p.main.length;
  return p.mais.length ? `<div class="grupos">${p.mais.map(g => `<div class="gp"><h3>${g.t}</h3>${g.i.map(() => TD.C(ped, n++, d || 32, 'lado')).join('')}</div>`).join('')}</div>` : '';
};
// O mostrador próprio de alguns pedais (a fingir).
E.vis = ped => {
  const v = TD.PED[ped].vis;
  if (v === 'gr') return `<div class="vis"><span class="eti">Compressing</span><div class="bar"><i style="width:${S.on[ped] ? 22 : 0}%"></i></div></div>`;
  if (v === 'filtro') return `<div class="vis"><span class="eti">Filter</span><div class="bar bar-f"><i style="left:${(TD.frac(ped + '.1') * 60).toFixed(0)}%;width:34%"></i></div></div>`;
  if (v === 'passos') return `<div class="vis vis-p">${[1, 0, 1, 0, 1, 1, 0, 1].map(x => `<i class="${x ? 'on' : ''}"></i>`).join('')}</div>`;
  return '';
};
// Onde o pedal está no som, dito numa linha.
E.onde = ped => {
  const z = S.frente.includes(ped) ? 0 : TD.zona('meio').includes(ped) ? 1 : 2;
  if (ped === 'EQ') return ['In front of the amp', 'Between the amp and the cabinet', 'On everything, at the very end'][S.eqPos];
  if (TD.PED[ped].onde === 'fim') return 'Always at the end: Delay, then Reverb';
  return ['In front of the amp', 'Between the amp and the cabinet', 'After the cabinet and the outboard'][z];
};
// A gaveta: uma faixa baixa com tudo no mesmo sítio para qualquer pedal.
P.gaveta = ped => {
  const p = TD.PED[ped];
  if (!p) return `<section class="gav"><div class="g-id"><h2>No pedal open</h2><p class="onde">Tap a pedal to see its controls.</p></div></section>`;
  return `<section class="gav" style="--f:${fam(ped)}" aria-label="${p.n}">
  <div class="g-id"><div class="lin"><h2>${P.icone(ped)}${p.n}</h2>${E.liga(ped)}</div><p class="onde">${E.onde(ped)}</p>
    <div class="st"><button class="b mini" data-a="pop:troca:${ped}">${P.ic('troca')}Swap</button>${E.tgs(ped)}</div></div>
  <div class="g-som">${E.som(ped)}${ped === 'EQ' ? E.pos() : E.modo(ped)}${E.tempo(ped)}${E.vis(ped)}</div>
  ${E.main(ped, 58)}${E.mais(ped)}</section>`;
};

// ---------------------------------------------------------------- o que abre por cima
const linhaPed = (id, a, extra) => `<button data-a="${a}" style="--f:${fam(id)}">${P.icone(id)}<b>${TD.PED[id].n}</b><span>${extra || TD.FAM[TD.PED[id].fam].n}</span></button>`;
P.pop = () => {
  const u = TD.ui.pop;
  if (!u) return '';
  let h = '', cls = '';
  if (u.tipo === 'sons') {
    const p = TD.PED[u.arg], i = S.som[u.arg];
    h = `<h3>${p.n} · ${(p.sonsN || 'Sound').toLowerCase()}s</h3><div class="pl">${p.sons.map((s, k) => `<button class="${k === i ? 'on' : ''}" data-a="som:${u.arg}:${k}"><b>${esc(s)}</b></button>`).join('')}</div>`;
  } else if (u.tipo === 'troca') {
    const fora = Object.keys(TD.PED).filter(x => !TD.naCadeia().includes(x));
    h = `<h3>Swap ${TD.PED[u.arg].n} for…</h3><div class="pl pl-2">${fora.map(x => linhaPed(x, `troca:${u.arg}:${x}`)).join('')}</div><button class="b tirar" data-a="tira:${u.arg}">Remove ${TD.PED[u.arg].n} from the chain</button>`;
    cls = 'pop-g';
  } else if (u.tipo === 'junta') {
    const fora = Object.keys(TD.PED).filter(x => !TD.naCadeia().includes(x));
    h = `<h3>Add a pedal ${u.arg === 'frente' ? 'in front of the amp' : 'after the cabinet'}</h3><div class="pl pl-2">${fora.map(x => linhaPed(x, `junta:${x}:${u.arg}`)).join('')}</div>`;
    cls = 'pop-g';
  } else if (u.tipo === 'maisD') {
    const ped = u.arg, d = TD.PED[ped], it = TD.itens(ped), de = +u.de || 0;
    h = `<h3>${d.n}</h3>${d.sons && d.modos ? E.modo(ped) : ''}${ped === 'EQ' ? E.pos() : ''}${E.tempo(ped)}<div class="st">${E.tgs(ped)}</div>`
      + (it.length > de ? `<div class="mais-g">${it.slice(de).map((x, i) => TD.C(ped, de + i, 32, 'lado')).join('')}</div>` : '')
      + `<p>${E.onde(ped)}</p><button class="b" data-a="pop:troca:${ped}">${P.ic('troca')}Swap or remove</button>`;
    cls = 'pop-m';
  } else if (u.tipo === 'amp') {
    h = `<h3>${TD.CANAIS[S.canal]} amp</h3><div class="pl">${TD.NAMS[S.canal].map((n, k) => `<button class="${k === S.nam[S.canal] ? 'on' : ''}" data-a="namPoe:${k}"><b>${esc(n)}</b></button>`).join('')}</div><p>In the program this is the full list, with search, favourites and recent.</p>`;
  } else if (u.tipo === 'cab') {
    h = `<h3>Cabinet</h3><div class="pl">${TD.CABS.map((n, k) => `<button class="${k === S.cab ? 'on' : ''}" data-a="cabPoe:${k}"><b>${esc(n)}</b></button>`).join('')}</div>`;
  } else if (u.tipo === 'opcoes') {
    h = `<div class="pl">${['Update to 1.28 ready', 'Audio device', 'Connect the guitar', 'Performance and quality', 'MIDI controllers', 'Patch volume', 'Knob style', 'Hover tips'].map((x, k) => `<button data-a="fecha" class="${k ? '' : 'novo'}"><b>${x}</b></button>`).join('')}</div>`;
  } else if (u.tipo === 'metro') {
    h = `<h3>Metronome</h3><div class="pl"><button data-a="fecha"><b>Off</b></button><button data-a="fecha"><b>On, follows the BPM</b></button></div>`;
  } else if (u.tipo === 'afinador') {
    return `<div class="afin" data-a="fecha"><div><span class="eti">Tuner · tap anywhere to close</span><b class="nota-g">A</b><div class="afi-b"><i></i></div><p>${S.mudo ? 'Muted while tuning' : 'Sound on while tuning'}</p></div></div>`;
  }
  return `<div class="pop-f" data-a="fecha"></div><div class="pop ${cls}" role="dialog">${h}</div>`;
};
// Põe a lista ao pé do botão que a abriu, sem sair do ecrã.
P.arrumaPop = raiz => {
  const u = TD.ui.pop, el = TD.$('.pop', raiz);
  if (!u || !el) return;
  const pr = raiz.getBoundingClientRect(), k = TD.escala || 1, W = 1600, H = 940;
  const w = el.offsetWidth, h = el.offsetHeight;
  let x = W / 2 - w / 2, y = H / 2 - h / 2;
  if (u.r) {
    x = (u.r.left - pr.left) / k; y = (u.r.bottom - pr.top) / k + 6;
    if (y + h > H - 8) y = (u.r.top - pr.top) / k - h - 6;
  }
  el.style.left = Math.max(8, Math.min(W - w - 8, x)) + 'px';
  el.style.top = Math.max(8, Math.min(H - h - 8, y)) + 'px';
};

// ---------------------------------------------------------------- o ecrã de palco (Live)
// Hoje o Live mode é o mesmo ecrã pintado de preto, com a gaveta trancada. Aqui só fica o que se usa a tocar,
// em grande: o patch, os oito patches, o canal, os pedais, o afinador e o tempo.
P.palco = () => {
  const cad = TD.naCadeia(), p = S.pa >= 0 && S.pat[S.pa] ? S.pat[S.pa] : null;
  return `<section class="palco ${S.bloqueio ? 'tranc' : ''}" aria-label="Stage">
  <div class="pl-topo"><div class="pl-nome"><span class="eti">${p ? 'Patch ' + (S.pa + 1) : 'No patch'}${S.mod ? ' · changed' : ''}</span><b>${p ? esc(p.n) : esc(P.modelo())}</b></div>
    <div class="afi afi-g"><div class="afi-b"><i></i></div><b class="nota">–</b><button class="ib ${S.mudo ? 'on' : ''}" data-a="mudo" aria-pressed="${!!S.mudo}">${P.ic(S.mudo ? 'mudo' : 'som')}</button></div>
    <button class="pl-tap" data-a="tap"><b>${S.bpm}</b><span>Tap</span></button>
    <button class="pl-b ${S.bloqueio ? '' : 'on'}" data-a="bloqueio" aria-pressed="${!S.bloqueio}" title="${S.bloqueio ? 'Knobs locked' : 'Knobs unlocked'}">${P.ic(S.bloqueio ? 'cadeado' : 'aberto')}<span>${S.bloqueio ? 'Locked' : 'Unlocked'}</span></button>
    <button class="pl-b" data-a="palco">Exit</button></div>
  <div class="pl-pat">${S.pat.map((x, i) => `<button class="${x && S.pa === i ? 'on' : ''} ${x ? '' : 'vazio'}" data-a="${x ? 'pat:' + i : 'fecha'}"><b>${i + 1}</b><span>${x ? esc(x.n) : ''}</span></button>`).join('')}</div>
  <div class="pl-can">${TD.CANAIS.map((c, i) => `<button class="${S.canal === i ? 'on' : ''}" style="--lz:${TD.LAMP[i]}" data-a="canal:${i}"><b>${c}</b><span>${esc(TD.NAMS[i][S.nam[i]])}</span></button>`).join('')}
    <div class="pl-ks">${TD.K(TD.ampId(1), 78, 'g')}${TD.K(TD.ampId(5), 78, 'g')}</div></div>
  <div class="pl-ped">${cad.map(id => `<button class="${S.on[id] ? 'on' : ''}" style="--f:${fam(id)}" data-a="liga:${id}" aria-pressed="${!!S.on[id]}">${P.icone(id)}<b>${TD.PED[id].n}</b></button>`).join('')}</div>
  <div class="pl-fim"><button data-a="patPasso:-1">${P.ic('setaE')}Previous</button>
    <button class="lp ${S.loop ? 'on' + S.loop : ''}" data-a="loop">${P.ic(S.loop === 1 ? 'rec' : S.loop === 2 ? 'pausa' : 'play')}Looper · ${['empty', 'recording', 'playing'][S.loop]}</button>
    <button data-a="play">${P.ic(S.toca ? 'pausa' : 'play')}${esc(TD.FAIXAS[S.fx][0])}</button>
    <button data-a="patPasso:1">Next${P.ic('seta')}</button></div></section>`;
};
})(window.TD);
