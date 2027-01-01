// Alternativa D · Rack: tudo à vista em linhas, de cima para baixo pela ordem do som, e os patches numa coluna.
// Não há gaveta: cada pedal mostra os seus botões na própria linha; o que não cabe abre em «More».
(function (TD) {
'use strict';
const { S, P, esc } = TD;
const E = P.ed;
const CABE = 6;   // quantos comandos cabem numa linha

const linha = id => {
  const p = TD.PED[id], on = S.on[id], it = TD.itens(id);
  const n = Math.min(it.length, p.vis === 'faders' ? 8 : CABE), resto = it.length - n;
  const temMais = resto > 0 || (p.sons && p.modos) || p.tg || p.sync || id === 'EQ';
  return `<div class="ped lr ${on ? 'on' : ''} ${S.sel === id ? 'sel' : ''}" style="--f:${P.fam(id)}" data-ped="${id}" data-gesto="abre" role="group" aria-label="${p.n}">
    <span class="pg" title="Drag to move">${TD.preso(id) && id !== 'EQ' ? P.ic('cadeado') : P.ic('pega')}</span>
    <button class="sw" data-z="liga" aria-pressed="${!!on}" aria-label="${p.n} on or off"><i></i></button>
    ${P.icone(id)}<b class="n">${p.n}</b>
    <div class="l-som">${p.sons ? E.som(id) : p.modos ? E.modo(id) : ''}</div>
    <div class="l-ks">${it.slice(0, n).map((x, i) => TD.C(id, i, 30, 'lado')).join('')}</div>
    ${temMais ? `<button class="b mini" data-a="pop:maisD:${id}" data-de="${n}">More${resto > 0 ? ' · ' + resto : ''}</button>` : `<button class="b mini" data-a="pop:troca:${id}" aria-label="Swap or remove">${P.ic('troca')}</button>`}</div>`;
};
const mais = z => (z === 'frente' ? S.frente.length < TD.MAX.frente : S.pos.length < TD.MAX.pos) ? `<button class="lr-mais" data-a="pop:junta:${z}">${P.ic('mais')}Add a pedal</button>` : '';
const sec = (nome, dentro, cls) => `<div class="d-sec ${cls || ''}"><small>${nome}</small><div>${dentro}</div></div>`;
const tgAmp = n => `<button class="tg ${S.tg['AMP:' + n] ? 'on' : ''}" data-a="tg:AMP:${n}" aria-pressed="${!!S.tg['AMP:' + n]}">${n}</button>`;

const patches = () => `<aside class="d-pat" aria-label="Patches"><div class="lin"><span class="eti">Patches</span>${S.mod && S.pa >= 0 ? '<span class="eti" style="color:#ffb020">changed</span>' : ''}</div>
  ${S.pat.map((x, i) => { const on = x && S.pa === i; return `<button class="p ${x ? 'ch' : ''} ${on ? 'on' : ''}" data-a="pat:${i}" ${on ? 'aria-current="true"' : ''}><b>${i + 1}</b><span>${x ? esc(x.n) : 'empty'}</span>${on && S.mod ? '<i class="pt-mod"></i>' : ''}</button>`; }).join('')}
  ${S.mod && S.pa >= 0 ? `<button class="sv gr" data-a="regrava">Save “${esc(S.pat[S.pa].n)}”</button>` : `<button class="sv" data-a="guarda">+ Save</button>`}</aside>`;

TD.ALT = TD.ALT || {};
TD.ALT.d = {
  cls: 'alt-d',
  corpo: () => `<div class="d-corpo">${patches()}<div class="d-rack">
    ${sec('In front', TD.zona('frente').map(linha).join('') + mais('frente'))}
    ${sec('Amp', `<div class="d-amp"><div class="zoomd">${P.head()}</div><div class="grupos"><div class="gp"><h3>Noise gate</h3>${TD.K('gt.0', 30, 'lado')}${TD.K('gt.1', 30, 'lado')}${TD.K('gt.2', 30, 'lado')}</div>
      <div class="gp"><h3>Input</h3>${TD.K('ax.0', 30, 'lado')}${TD.K('ax.1', 30, 'lado')}</div><div class="gp"><h3>Routing</h3>${tgAmp('Loop before the cabinet')}${tgAmp('Knobs per channel')}</div></div></div>`)}
    ${TD.zona('meio').length ? sec('Amp loop', TD.zona('meio').map(linha).join('')) : ''}
    ${sec('Cab · outboard', `<div class="d-tres"><section class="rack rack-b ${S.cabOn ? 'on' : ''}"><div class="d"><div class="lin"><span class="eti">Cabinet</span><button class="lig ${S.cabOn ? 'on' : ''}" data-a="cabLiga" aria-pressed="${!!S.cabOn}">${S.cabOn ? 'On' : 'Off'}</button></div><b class="t">${esc(TD.CABS[S.cab])}</b>
      <div class="st"><button class="b s" data-a="cab:-1" aria-label="Previous cabinet">‹</button><button class="b s" data-a="cab:1" aria-label="Next cabinet">›</button></div></div></section>${P.unidade(0, true)}${P.unidade(1, true)}</div>`)}
    ${sec('After', TD.zona('pos').map(linha).join('') + mais('pos'))}</div></div>${P.rodape()}`
};
})(window.TD);
