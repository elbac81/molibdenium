// Núcleo comum às quatro alternativas: o estado, a cadeia do som, os botões rotativos e os gestos.
// Nada aqui faz som: é só o ecrã a fingir.
(function (TD) {
'use strict';

const $ = (s, r) => (r || document).querySelector(s);
const $$ = (s, r) => [...(r || document).querySelectorAll(s)];
const esc = t => String(t).replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
TD.$ = $; TD.$$ = $$; TD.esc = esc;

// ---------------------------------------------------------------- estado
const CHAVE = TD.CHAVE || 'tonedraw-alt-1';
const foto0 = p => ({ canal: p.canal, on: Object.fromEntries(p.on.map(x => [x, 1])) });
TD.novo = () => ({
  versao: 1, vista: 'analise',
  canal: 1, nam: [0, 0, 0], cab: 0, cabOn: true,
  frente: ['COMP', 'WAH', 'OCT', 'NAM'], pos: ['CHO'], fim: ['DEL', 'REV'], eq: true, eqPos: 1,
  on: { EQ: 1, REV: 1 }, sel: 'DEL', som: {}, somEd: {}, modo: {}, tg: {}, sync: {}, v: {}, esc: {},
  out: [{ m: 0, on: 1 }, { m: 1, on: 1 }],
  pat: TD.PATCHES0.map(p => ({ n: p.n, s: foto0(p) })).concat([null, null, null, null]), pa: 1, mod: false,
  bpm: 120, fx: 0, toca: false, ab: false, vel: 100, tom: 0, loop: 0, rec: false, mudo: false,
  ecraC: 'som', palco: false, bloqueio: true
});
const S = TD.S = TD.novo();
try {
  const g = JSON.parse(localStorage.getItem(CHAVE) || 'null');
  if (g && g.versao === 1) Object.assign(S, g);
} catch (e) { /* sem memória no browser: começa de origem */ }
S.palco = false;
TD.grava = () => { try { localStorage.setItem(CHAVE, JSON.stringify(S)); } catch (e) { /* não faz mal */ } };
TD.repor = () => { const v = S.vista; for (const c of Object.keys(S)) delete S[c]; Object.assign(S, TD.novo(), { vista: v }); };

// O que não se guarda: o que está aberto por cima (listas, menus) e o aviso de baixo.
TD.ui = { pop: null, aviso: '', tocar: false };

// ---------------------------------------------------------------- a cadeia do som
// A ordem verdadeira do programa (processBlock): em frente → amp → [EQ em «Loop»] → coluna → outboard →
// pedais de depois → Delay → Reverb → [EQ em «Post»]. O Delay e o Reverb soam sempre no fim, por esta ordem.
TD.zona = z => z === 'frente' ? S.frente.concat(S.eq && S.eqPos === 0 ? ['EQ'] : [])
  : z === 'meio' ? (S.eq && S.eqPos === 1 ? ['EQ'] : [])
  : S.pos.concat(S.fim, S.eq && S.eqPos === 2 ? ['EQ'] : []);
TD.naCadeia = () => TD.zona('frente').concat(TD.zona('meio'), TD.zona('pos'));
TD.preso = id => TD.PED[id].onde === 'fim' || id === 'EQ';
TD.MAX = { frente: 5, pos: 3 };

const mudou = () => { S.mod = true; };
TD.tira = id => {
  S.frente = S.frente.filter(x => x !== id); S.pos = S.pos.filter(x => x !== id); S.fim = S.fim.filter(x => x !== id);
  if (id === 'EQ') S.eq = false;
  delete S.on[id];
  if (S.sel === id) S.sel = TD.naCadeia()[0] || 'AMP';
  mudou();
};
// Junta um pedal: no sítio pedido se puder lá estar, senão onde ele pode.
TD.junta = (id, zona, indice) => {
  const p = TD.PED[id];
  if (TD.naCadeia().includes(id)) return false;
  if (p.onde === 'fim') { S.fim = ['DEL', 'REV'].filter(x => x === id || S.fim.includes(x)); }
  else if (id === 'EQ') { S.eq = true; }
  else {
    const z = p.onde === 'frente' ? 'frente' : (zona === 'frente' ? 'frente' : 'pos');
    if (S[z].length >= TD.MAX[z]) return false;
    S[z].splice(indice === undefined ? S[z].length : indice, 0, id);
  }
  S.sel = id; mudou(); return true;
};
// Troca um pedal por outro no mesmo lugar (hoje são três passos: tirar, «+», escolher).
TD.troca = (velho, novo) => {
  const z = S.frente.includes(velho) ? 'frente' : S.pos.includes(velho) ? 'pos' : null;
  const i = z ? S[z].indexOf(velho) : undefined;
  const ligado = S.on[velho];
  TD.tira(velho);
  if (!TD.junta(novo, z || 'pos', i)) { TD.junta(velho, z || 'pos', i); return false; }
  if (ligado) S.on[novo] = 1;
  return true;
};
// Arrastar o pedal «a» para cima do «b»: fica no lugar dele (só os que se podem mexer).
TD.move = (a, b) => {
  if (a === b) return '';
  if (TD.preso(a)) return a === 'EQ' ? 'The EQ moves with its Front / Loop / Post switch.' : 'Delay and Reverb always sound last, in this order.';
  const zb = S.frente.includes(b) ? 'frente' : S.pos.includes(b) ? 'pos' : TD.PED[b] && TD.PED[b].onde === 'fim' ? 'pos' : null;
  if (!zb) return '';
  if (TD.PED[a].onde === 'frente' && zb !== 'frente') return TD.PED[a].n + ' only works in front of the amp.';
  const za = S.frente.includes(a) ? 'frente' : 'pos';
  if (za !== zb && S[zb].length >= TD.MAX[zb]) return 'That row is full.';
  S[za] = S[za].filter(x => x !== a);
  const i = S[zb].indexOf(b);
  S[zb].splice(i < 0 ? S[zb].length : i, 0, a);
  mudou(); return '';
};

// ---------------------------------------------------------------- os botões e as escolhas
// Todos os comandos de um pedal, pela ordem: os quatro principais e depois os dos grupos de «More».
TD.itens = ped => {
  const p = TD.PED[ped];
  return p.main.map(x => Object.assign({ g: '' }, x)).concat(...p.mais.map(g => g.i.map(x => Object.assign({ g: g.t }, x))));
};
const FIXOS = { saida: { n: 'Output', a: -40, b: 12, v: 0, c: 1, u: 'dB' }, track: { n: 'Track', a: 0, b: 100, v: 50, c: 0, u: '%' }, loopn: { n: 'Loop level', a: -40, b: 6, v: 0, c: 1, u: 'dB' } };
TD.def = id => {
  if (FIXOS[id]) return FIXOS[id];
  if (id === 'gate') return TD.AMP[0];
  const [a, i] = id.split('.');
  if (/^a\d$/.test(a)) return Object.assign({}, TD.AMP[+i], { v: TD.AMP0[+a[1]][+i - 1] });
  if (a === 'ax') return TD.AMPX[+i];
  if (a === 'gt') return TD.GATE[+i];
  if (a === 'cab') return TD.CABK[+i];
  if (/^o\d$/.test(a)) return Object.assign({}, TD.OUTK[+i], { v: [[6.5, 100], [5, 70]][+a[1]][+i] });
  return TD.itens(a)[+i];
};
TD.ampId = i => i === 0 ? 'gate' : 'a' + S.canal + '.' + i;
const eEscolha = d => !!d.o;
TD.val = id => { const d = TD.def(id); return eEscolha(d) ? (S.esc[id] === undefined ? d.v : S.esc[id]) : (S.v[id] === undefined ? d.v : S.v[id]); };
const logar = d => d.a >= 10 && d.b / d.a >= 15;   // as frequências e os tempos andam em escala logarítmica
TD.frac = id => { const d = TD.def(id), v = TD.val(id); return logar(d) ? Math.log(v / d.a) / Math.log(d.b / d.a) : (v - d.a) / (d.b - d.a); };
TD.deFrac = (id, f) => { const d = TD.def(id); f = Math.max(0, Math.min(1, f)); return logar(d) ? d.a * Math.pow(d.b / d.a, f) : d.a + f * (d.b - d.a); };
TD.txt = id => { const d = TD.def(id); return eEscolha(d) ? d.o[TD.val(id)] : TD.val(id).toFixed(d.c); };

const TRACOS = [...Array(11)].map((_, i) => { const a = (-135 + 27 * i) * Math.PI / 180, s = Math.sin(a), c = -Math.cos(a); return `M${(32 + 28.5 * s).toFixed(1)} ${(32 + 28.5 * c).toFixed(1)}L${(32 + 31 * s).toFixed(1)} ${(32 + 31 * c).toFixed(1)}`; }).join('');
// Um botão rotativo, com o aspeto dos de hoje (disco escuro, ponteiro branco, escala à volta).
// modo: '' = nome e valor por baixo; 'lado' = nome e valor ao lado (os secundários); 'nu' = só o botão.
TD.K = (id, d, modo) => {
  const def = TD.def(id), rot = -135 + 270 * TD.frac(id);
  const svg = `<svg viewBox="0 0 64 64" width="${d}" height="${d}" aria-hidden="true"><path d="${TRACOS}" class="k-tr"/><circle cx="32" cy="33.5" r="25" fill="#0007"/><circle cx="32" cy="32" r="25" class="k-aro"/><circle cx="32" cy="32" r="19.5" fill="url(#gk)"/><g class="ag" transform="rotate(${rot.toFixed(1)} 32 32)"><path d="M32 23V9" stroke="#fff" stroke-width="2.8" stroke-linecap="round"/></g></svg>`;
  const rot2 = modo === 'nu' ? '' : `<b>${esc(def.n)}</b><span class="k-v">${TD.txt(id)}</span>`;
  return `<div class="k ${modo ? 'k-' + modo : ''}" data-k="${id}" tabindex="0" role="slider" aria-label="${esc(def.n)}" aria-valuemin="${def.a}" aria-valuemax="${def.b}" aria-valuenow="${TD.val(id).toFixed(2)}" title="${esc(def.n)}${def.u ? ' (' + def.u + ')' : ''}">${svg}${modo === 'lado' ? `<div>${rot2}</div>` : rot2}</div>`;
};
// Uma escolha: as opções leem-se, e as setas passam à anterior e à seguinte (hoje seria um botão rotativo).
TD.E = (id, modo) => {
  const def = TD.def(id);
  return `<div class="e ${modo ? 'e-' + modo : ''}"><b>${esc(def.n)}</b><div><button data-a="esc:${id}:-1" aria-label="Previous ${esc(def.n)}">‹</button><span>${esc(TD.txt(id))}</span><button data-a="esc:${id}:1" aria-label="Next ${esc(def.n)}">›</button></div></div>`;
};
// Um comando qualquer de um pedal (botão ou escolha), pelo índice.
TD.C = (ped, i, d, modo) => { const id = ped + '.' + i; return eEscolha(TD.def(id)) ? TD.E(id, modo) : TD.K(id, d, modo); };

// Põe um valor e acerta no ecrã tudo o que o mostra, sem redesenhar (para o arrasto ser fluido).
TD.poe = (id, v) => {
  const d = TD.def(id);
  v = Math.max(d.a, Math.min(d.b, v));
  S.v[id] = v;
  const f = TD.frac(id), t = TD.txt(id);
  $$(`[data-k="${id}"]`).forEach(e => {
    const g = $('.ag', e); if (g) g.setAttribute('transform', `rotate(${(-135 + 270 * f).toFixed(1)} 32 32)`);
    const s = $('.k-v', e); if (s) s.textContent = t;
    if (e.classList.contains('fd')) e.style.setProperty('--n', f);
    e.setAttribute('aria-valuenow', v.toFixed(2));
  });
  $$(`[data-h="${id}"]`).forEach(e => e.style.setProperty('--n', f));
  $$(`[data-vv="${id}"]`).forEach(e => { e.textContent = t + (e.dataset.u || ''); });
  // Mexer num botão de um pedal com som pronto marca-o como alterado (o «•» ao lado do nome).
  const ped = id.split('.')[0];
  if (TD.PED[ped] && S.som[ped] !== undefined && !S.somEd[ped]) { S.somEd[ped] = 1; $$(`[data-som="${ped}"]`).forEach(e => e.classList.add('ed')); }
  if (!S.mod && id !== 'saida' && id !== 'track') { S.mod = true; $$('.pt-mod').forEach(e => { e.hidden = false; }); $$('[data-mod]').forEach(e => e.classList.add('mod')); }
  if (TD.aoPor) TD.aoPor(id, f);
  TD.grava();
};

// ---------------------------------------------------------------- as ações (cliques)
const roda = (n, d, t) => (n + d + t) % t;
const fotoSom = () => JSON.parse(JSON.stringify({ canal: S.canal, nam: S.nam, cab: S.cab, cabOn: S.cabOn, frente: S.frente, pos: S.pos, fim: S.fim, eq: S.eq, eqPos: S.eqPos, on: S.on, som: S.som, somEd: S.somEd, modo: S.modo, tg: S.tg, sync: S.sync, v: S.v, esc: S.esc, out: S.out }));
let toques = [];
TD.AC = {
  canal: i => { S.canal = +i; mudou(); },
  nam: d => { S.nam[S.canal] = roda(S.nam[S.canal], +d, TD.NAMS[S.canal].length); mudou(); },
  namPoe: i => { S.nam[S.canal] = +i; mudou(); },
  cabLiga: () => { S.cabOn = !S.cabOn; mudou(); },
  cab: d => { S.cab = roda(S.cab, +d, TD.CABS.length); mudou(); },
  cabPoe: i => { S.cab = +i; mudou(); },
  outLiga: i => { S.out[i].on = !S.out[i].on; mudou(); },
  outPoe: (i, m) => { S.out[i].m = +m; mudou(); },
  out: (i, d) => { S.out[i].m = roda(S.out[i].m, +d, TD.OUTS.length); mudou(); },
  liga: id => { S.on[id] = !S.on[id]; mudou(); },
  abre: id => { S.sel = id; },
  esc: (id, d) => { const def = TD.def(id); S.esc[id] = roda(TD.val(id), +d, def.o.length); mudou(); },
  som: (ped, i) => { S.som[ped] = +i; delete S.somEd[ped]; mudou(); TD.ui.pop = null; },
  somPasso: (ped, d) => { const n = TD.PED[ped].sons.length, a = S.som[ped] === undefined ? (TD.PED[ped].som0 || 0) - (+d > 0 ? 1 : 0) : S.som[ped]; S.som[ped] = roda(a, +d, n); delete S.somEd[ped]; mudou(); },
  modo: (ped, i) => { S.modo[ped] = +i; mudou(); },
  tg: (ped, n) => { const c = ped + ':' + n; S.tg[c] = !S.tg[c]; mudou(); },
  sync: (ped, d) => { S.sync[ped] = roda(S.sync[ped] || 0, +d, TD.SYNC.length); mudou(); },
  eqPos: i => { S.eqPos = +i; mudou(); },
  tira: id => { TD.tira(id); TD.ui.pop = null; },
  troca: (velho, novo) => { if (!TD.troca(velho, novo)) TD.ui.aviso = 'No room for that pedal there.'; TD.ui.pop = null; },
  junta: (id, zona) => { if (!TD.junta(id, zona)) TD.ui.aviso = 'That row is full: swap a pedal instead.'; TD.ui.pop = null; },
  pop: (tipo, arg, e) => {
    const igual = TD.ui.pop && TD.ui.pop.tipo === tipo && TD.ui.pop.arg === arg;
    TD.ui.pop = igual ? null : { tipo, arg, r: e ? e.getBoundingClientRect() : null, de: e && e.dataset ? e.dataset.de : 0 };
  },
  fecha: () => { TD.ui.pop = null; },
  tap: () => {
    const t = performance.now();
    if (!toques.length || t - toques[toques.length - 1] > 2000) toques = [];
    toques.push(t); toques = toques.slice(-5);
    if (toques.length > 1) S.bpm = Math.min(300, Math.max(30, Math.round(60000 * (toques.length - 1) / (t - toques[0]))));
  },
  mudo: () => { S.mudo = !S.mudo; },
  pat: i => {
    i = +i;
    if (!S.pat[i]) { TD.AC.guarda(i); return; }
    Object.assign(S, JSON.parse(JSON.stringify(S.pat[i].s))); S.pa = i; S.mod = false;
    if (!TD.naCadeia().includes(S.sel) && !['AMP', 'CAB', 'OUT0', 'OUT1'].includes(S.sel)) S.sel = TD.naCadeia()[0] || 'AMP';
  },
  guarda: i => {
    i = i === undefined ? S.pat.findIndex(x => !x) : +i;
    if (i < 0) i = Math.max(0, S.pa);
    const nome = S.pat[i] ? S.pat[i].n : TD.NAMS[S.canal][S.nam[S.canal]].split(',')[0] + ' ' + (i + 1);
    S.pat[i] = { n: nome, s: fotoSom() }; S.pa = i; S.mod = false;
  },
  regrava: () => { if (S.pa >= 0) TD.AC.guarda(S.pa); },
  patPasso: d => { const cheios = S.pat.map((x, i) => x ? i : -1).filter(i => i >= 0); if (!cheios.length) return; const k = cheios.indexOf(S.pa); TD.AC.pat(cheios[roda(k < 0 ? 0 : k, +d, cheios.length)]); },
  play: () => { S.toca = !S.toca; },
  fx: i => { S.toca = !(S.fx === +i && S.toca); S.fx = +i; },
  ab: () => { S.ab = !S.ab; },
  vel: () => { S.vel = { 100: 75, 75: 50, 50: 100 }[S.vel]; },
  tom: d => { S.tom = Math.max(-6, Math.min(6, S.tom + +d)); },
  loop: () => { S.loop = (S.loop + 1) % 3; },
  rec: () => { S.rec = !S.rec; },
  palco: () => { S.palco = !S.palco; TD.ui.pop = null; },
  ecraC: e => { S.ecraC = e; TD.ui.pop = null; },
  bloqueio: () => { S.bloqueio = !S.bloqueio; }
};

// ---------------------------------------------------------------- os gestos
// Um clique: lê «data-a="acao:arg:arg"» e redesenha. Os pedais e os botões rotativos têm gestos próprios, em baixo.
TD.liga = raiz => {
  let esc1 = () => TD.escala || 1;
  let arr = null;   // o que está a ser arrastado: um botão, um trilho ou um pedal

  raiz.addEventListener('click', e => {
    const b = e.target.closest('[data-a]');
    if (!b || !raiz.contains(b)) return;
    if (b.closest('[data-ped]') && e.detail !== 0 && b.dataset.z) return;   // (os pedais tratam-se no pointerup)
    const [a, ...r] = b.dataset.a.split(':');
    if (a !== 'pop' && a !== 'som' && a !== 'troca' && a !== 'junta' && a !== 'tira' && !b.closest('.pop')) TD.ui.pop = null;
    TD.ui.aviso = '';
    if (TD.AC[a]) TD.AC[a](...r, b);
    TD.desenha();
  });

  raiz.addEventListener('pointerdown', e => {
    if (e.button > 0) return;
    const k = e.target.closest('[data-k],[data-h]');
    const ped = e.target.closest('[data-ped]');
    if (k && raiz.contains(k)) {
      if (S.palco && S.bloqueio) return;
      const id = k.dataset.k || k.dataset.h, r = k.getBoundingClientRect();
      arr = { id, trilho: !!k.dataset.h, fader: k.classList.contains('fd'), x: e.clientX, y: e.clientY, f: TD.frac(id), r };
      k.setPointerCapture(e.pointerId);
      if (arr.trilho) { TD.poe(id, TD.deFrac(id, (e.clientX - r.left) / r.width)); arr.f = TD.frac(id); }
      e.preventDefault();
    } else if (ped && raiz.contains(ped) && !e.target.closest('[data-a]:not([data-z])')) {
      const z = e.target.closest('[data-z]');
      arr = { ped: ped.dataset.ped, el: ped, zona: z ? z.dataset.z : '', gesto: ped.dataset.gesto || 'abre', x: e.clientX, y: e.clientY };
      ped.setPointerCapture(e.pointerId);
      if (arr.gesto === 'toque' && !arr.zona) {
        // O gesto de hoje: um toque liga e desliga; segurar 0,35 s abre (uma barra enche-se em cima).
        ped.classList.add('prime');
        arr.t = setTimeout(() => { if (arr && arr.el === ped) { S.sel = arr.ped; arr = null; TD.desenha(); } }, 350);
      }
    }
  });

  raiz.addEventListener('pointermove', e => {
    if (!arr) return;
    const dx = (e.clientX - arr.x) / esc1(), dy = (e.clientY - arr.y) / esc1();
    if (arr.id) {
      const f = arr.trilho ? arr.f + (e.clientX - arr.x) / arr.r.width : arr.f - dy / (arr.fader ? 110 : e.shiftKey ? 640 : 160);
      TD.poe(arr.id, TD.deFrac(arr.id, f));
    } else if (!arr.vai && Math.hypot(dx, dy) > 12) {
      arr.vai = true; clearTimeout(arr.t);
      arr.el.classList.remove('prime'); arr.el.classList.add('vai');
    }
    if (arr.vai) {
      $$('.alvo', raiz).forEach(x => x.classList.remove('alvo'));
      const o = document.elementsFromPoint(e.clientX, e.clientY).map(x => x.closest && x.closest('[data-ped]')).find(x => x && x !== arr.el);
      if (o) o.classList.add('alvo');
    }
  });

  const larga = e => {
    if (!arr) return;
    const a = arr; arr = null;
    if (a.id) { TD.desenha(); return; }
    clearTimeout(a.t);
    if (a.vai) {
      const o = document.elementsFromPoint(e.clientX, e.clientY).map(x => x.closest && x.closest('[data-ped]')).find(x => x && x !== a.el);
      if (o) TD.ui.aviso = TD.move(a.ped, o.dataset.ped);
    } else if (e.type === 'pointerup') {
      TD.ui.pop = null; TD.ui.aviso = '';
      if (a.zona === 'liga' || (a.gesto === 'toque' && !a.zona)) { S.on[a.ped] = !S.on[a.ped]; S.mod = true; }
      else S.sel = a.ped;
    }
    TD.desenha();
  };
  raiz.addEventListener('pointerup', larga);
  raiz.addEventListener('pointercancel', larga);

  raiz.addEventListener('dblclick', e => { const k = e.target.closest('[data-k]'); if (k) { TD.poe(k.dataset.k, TD.def(k.dataset.k).v); TD.desenha(); } });
  raiz.addEventListener('wheel', e => {
    const k = e.target.closest('[data-k]');
    if (k) { e.preventDefault(); TD.poe(k.dataset.k, TD.deFrac(k.dataset.k, TD.frac(k.dataset.k) - Math.sign(e.deltaY) / 50)); }
  }, { passive: false });
  raiz.addEventListener('keydown', e => {
    const k = e.target.closest('[data-k]'), p = e.target.closest('[data-ped]');
    const s = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key];
    if (k && s) { e.preventDefault(); TD.poe(k.dataset.k, TD.deFrac(k.dataset.k, TD.frac(k.dataset.k) + s / 50)); }
    else if (p && !k && (e.key === 'Enter' || e.key === ' ')) {
      e.preventDefault();
      if (e.key === ' ' || p.dataset.gesto === 'toque') { S.on[p.dataset.ped] = !S.on[p.dataset.ped]; S.mod = true; } else S.sel = p.dataset.ped;
      TD.desenha();
    }
  });
};
})(window.TD);
