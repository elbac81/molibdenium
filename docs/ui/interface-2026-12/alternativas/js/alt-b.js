// Alternativa B · Pedaleira: o rig desenhado como num palco. Atrás, o amp, a coluna e o rack; à frente, a tábua
// com os pedais, cada um com os três botões principais na cara. Ligar é no pé; tocar no corpo abre o resto.
(function (TD) {
'use strict';
const { S, P, esc } = TD;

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
const stomp = id => {
  const p = TD.PED[id], on = S.on[id];
  const cara = p.vis === 'faders'
    ? `<div class="s-fd">${p.main.slice(0, 7).map((x, i) => `<i style="--n:${TD.frac(id + '.' + i).toFixed(3)}"></i>`).join('')}</div>`
    : `<div class="s-ks">${[0, 1, 2].map(i => kCara(id + '.' + i)).join('')}</div>`;
  return `<div class="ped stomp ${on ? 'on' : ''} ${S.sel === id ? 'sel' : ''}" style="--c:${COR[id]};--f:${P.fam(id)}" data-ped="${id}" data-gesto="abre" tabindex="0" role="button" aria-label="Open ${p.n}">
    ${cara}<div class="s-nome"><b>${p.n}</b><span>${esc(legenda(id))}</span></div>
    <i class="led"></i><button class="pe" data-z="liga" aria-pressed="${!!on}" aria-label="${p.n} on or off"></button>${TD.preso(id) && id !== 'EQ' ? P.ic('cadeado', 'cadeado') : ''}</div>`;
};
const mais = z => (z === 'frente' ? S.frente.length < TD.MAX.frente : S.pos.length < TD.MAX.pos) ? `<button class="s-mais" data-a="pop:junta:${z}" aria-label="Add a pedal">${P.ic('mais')}</button>` : '';

// Os patches como uma fila de pés, cada um com a sua etiqueta.
const pes = () => `<section class="b-pes" aria-label="Patches">${S.pat.map((x, i) => {
  const on = x && S.pa === i;
  return `<button class="${on ? 'on' : ''} ${x ? '' : 'vazio'}" data-a="pat:${i}" ${on ? 'aria-current="true"' : ''}><span class="tira">${x ? esc(x.n) : 'empty'}${on && S.mod ? ' •' : ''}</span><i class="pe-g"></i><b>${i + 1}</b></button>`;
}).join('')}${S.mod && S.pa >= 0 ? `<button class="sv gr" data-a="regrava">Save “${esc(S.pat[S.pa].n)}”</button>` : `<button class="sv" data-a="guarda">+ Save</button>`}</section>`;

TD.ALT = TD.ALT || {};
TD.ALT.b = {
  cls: 'alt-b',
  corpo: () => `<div class="b-palco">
    <div class="b-tras">${P.head()}${P.coluna()}<div class="b-rack"><span class="eti">Outboard gear</span>${P.unidade(0)}${P.unidade(1)}</div></div>
    <svg class="b-cabos" aria-hidden="true"><path class="cb1"/><path class="cb2"/></svg>
    <div class="b-tabua"><small>In front</small>${TD.zona('frente').map(stomp).join('')}${mais('frente')}
      <div class="b-caixa"><span>to amp</span><i></i><span>from rack</span></div>${TD.zona('meio').length ? `<small>Amp loop</small>${TD.zona('meio').map(stomp).join('')}` : ''}
      <small>After</small>${TD.zona('pos').map(stomp).join('')}${mais('pos')}</div></div>
  ${P.gaveta(S.sel)}${pes()}${P.rodape()}`,
  // Os dois cabos: da caixa de ligações para a entrada do amp, e do rack de volta à tábua.
  depois: raiz => {
    const pal = TD.$('.b-palco', raiz), cx = TD.$('.b-caixa', raiz), amp = TD.$('.b-tras .amph', raiz), rack = TD.$('.b-rack', raiz), svg = TD.$('.b-cabos', raiz);
    if (!pal || !cx || !svg) return;
    const k = TD.escala || 1, o = pal.getBoundingClientRect(), x = e => { const r = e.getBoundingClientRect(); return [(r.left - o.left) / k, (r.right - o.left) / k]; };
    const c = (x(cx)[0] + x(cx)[1]) / 2, a = x(amp)[0] + 70, rk = (x(rack)[0] + x(rack)[1]) / 2, h = svg.clientHeight + 14;
    TD.$('.cb1', svg).setAttribute('d', `M${c - 9} ${h}C${c - 9} ${h * 0.25} ${a} ${h * 0.9} ${a} -6`);
    TD.$('.cb2', svg).setAttribute('d', `M${rk} -6C${rk} ${h * 0.9} ${c + 9} ${h * 0.25} ${c + 9} ${h}`);
  }
};
})(window.TD);
