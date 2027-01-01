// Alternativa A · Foco: uma linha com o rig todo pela ordem do som e, por baixo, um «palco» grande
// que mostra uma coisa de cada vez (o amp, a coluna, uma unidade de outboard ou um pedal).
// Tocar num bloco abre-o; ligar e desligar é no interruptor do próprio bloco.
(function (TD) {
'use strict';
const { S, P, esc } = TD;
const E = P.ed;

const bloco = id => {
  const p = TD.PED[id], on = S.on[id];
  return `<div class="ped blk ${on ? 'on' : ''} ${S.sel === id ? 'sel' : ''}" style="--f:${P.fam(id)}" data-ped="${id}" data-gesto="abre" tabindex="0" role="button" aria-label="Open ${p.n}">
    ${P.icone(id)}<b class="n">${p.n}</b>${TD.preso(id) && id !== 'EQ' ? P.ic('cadeado', 'cadeado') : ''}
    <button class="sw" data-z="liga" aria-pressed="${!!on}" aria-label="${p.n} on or off"><i></i>${on ? 'On' : 'Off'}</button></div>`;
};
const mais = z => (z === 'frente' ? S.frente.length < TD.MAX.frente : S.pos.length < TD.MAX.pos) ? `<button class="blk mais-a" data-a="pop:junta:${z}" aria-label="Add a pedal">${P.ic('mais')}</button>` : '';
const linha = () => `<nav class="a-linha" aria-label="Signal chain">
  <small>In front</small>${TD.zona('frente').map(bloco).join('')}${mais('frente')}
  <div class="blk b-amp ac-${TD.ACAB[S.canal]} ${S.sel === 'AMP' ? 'sel' : ''}" data-a="abre:AMP" tabindex="0" role="button" aria-label="Open the amp"><div class="lin"><div><span class="eti">Amp</span><b class="n">${esc(P.modelo())}</b></div><div class="b-dm">${TD.K(TD.ampId(1), 30, 'lado')}${TD.K(TD.ampId(5), 30, 'lado')}</div></div>
    <div class="seg">${TD.CANAIS.map((c, i) => `<button class="${S.canal === i ? 'on' : ''}" data-a="canal:${i}" aria-pressed="${S.canal === i}">${c}</button>`).join('')}</div></div>
  ${TD.zona('meio').map(bloco).join('')}
  <div class="blk b-cx ${S.cabOn ? 'on' : ''} ${S.sel === 'CAB' ? 'sel' : ''}" data-a="abre:CAB" tabindex="0" role="button" aria-label="Open the cabinet"><span class="eti">Cabinet</span><b class="n">${esc(TD.CABS[S.cab])}</b><button class="sw" data-a="cabLiga" aria-pressed="${!!S.cabOn}"><i></i>${S.cabOn ? 'On' : 'Off'}</button></div>
  <small>Outboard</small>${[0, 1].map(i => `<div class="blk b-cx ${S.out[i].on ? 'on' : ''} ${S.sel === 'OUT' + i ? 'sel' : ''}" data-a="abre:OUT${i}" tabindex="0" role="button" aria-label="Open outboard ${i + 1}"><span class="eti">Unit ${i + 1}</span><b class="n">${esc(TD.OUTS[S.out[i].m])}</b><button class="sw" data-a="outLiga:${i}" aria-pressed="${!!S.out[i].on}"><i></i>${S.out[i].on ? 'On' : 'Off'}</button></div>`).join('')}
  <small>After</small>${TD.zona('pos').map(bloco).join('')}${mais('pos')}</nav>`;

const lista = (titulo, nomes, atual, acao) => `<h3>${titulo}</h3><div class="sons-l" role="listbox">${nomes.map((n, k) => `<button role="option" class="${k === atual ? 'on' : ''}" data-a="${acao}:${k}">${esc(n)}</button>`).join('')}</div>`;
const tgAmp = n => `<button class="tg ${S.tg['AMP:' + n] ? 'on' : ''}" data-a="tg:AMP:${n}" aria-pressed="${!!S.tg['AMP:' + n]}">${n}</button>`;

const palcoPedal = id => {
  const p = TD.PED[id];
  const modoAtual = S.modo[id] === undefined ? (p.modo0 || 0) : S.modo[id];
  return `<section class="a-st" style="--f:${P.fam(id)}" aria-label="${p.n}">
  <div class="a-id"><div class="a-tit">${P.icone(id)}<div><h2>${p.n}</h2><p class="onde">${E.onde(id)}</p></div></div>
    <button class="chave ${S.on[id] ? 'on' : ''}" data-a="liga:${id}" aria-pressed="${!!S.on[id]}"><i></i><span>${S.on[id] ? 'On' : 'Off'}</span></button>
    <p class="desc">${p.desc}</p>
    <div class="st">${E.tgs(id)}</div>
    <button class="b" data-a="pop:troca:${id}">${P.ic('troca')}Swap or remove</button></div>
  <div class="a-som">${p.sons ? `<h3>${p.sonsN || 'Sound'}${S.somEd[id] ? ' · changed' : ''}</h3>${E.som(id, 'lista')}` : lista(p.modoN, p.modos, modoAtual, 'modo:' + id)}
    ${p.sons && p.modos ? `<h3>${p.modoN}</h3>${E.modo(id)}` : ''}${id === 'EQ' ? `<h3>Where it sits</h3>${E.pos()}` : ''}${E.tempo(id)}</div>
  <div class="a-main">${E.main(id, 104)}${E.vis(id)}</div>
  <div class="a-mais">${E.mais(id, 40) || '<p class="onde">These four are all it has.</p>'}</div></section>`;
};
const palcoAmp = () => `<section class="a-st a-largo" aria-label="Amp">
  <div class="a-som">${lista(TD.CANAIS[S.canal] + ' amp', TD.NAMS[S.canal], S.nam[S.canal], 'namPoe')}<button class="b" data-a="pop:amp">${P.ic('lista')}All amps, with search</button></div>
  <div class="a-centro"><div class="zoom">${P.head()}</div></div>
  <div class="a-mais"><div class="grupos gr-col"><div class="gp"><h3>Noise gate</h3>${TD.K('gt.0', 40, 'lado')}${TD.K('gt.1', 40, 'lado')}${TD.K('gt.2', 40, 'lado')}</div>
    <div class="gp"><h3>Input</h3>${TD.K('ax.0', 40, 'lado')}${TD.K('ax.1', 40, 'lado')}</div>
    <div class="gp"><h3>Routing</h3>${tgAmp('Loop before the cabinet')}${tgAmp('Knobs per channel')}</div></div></div></section>`;
const palcoCab = () => `<section class="a-st a-largo" aria-label="Cabinet">
  <div class="a-som">${lista('Cabinet', TD.CABS, S.cab, 'cabPoe')}<button class="b" data-a="fecha">${P.ic('mais')}Import an IR</button></div>
  <div class="a-centro"><div class="zoom zoom-c ac-${TD.ACAB[S.canal]} cab ${S.cabOn ? 'on' : ''}">${P.movel()}</div>
    <button class="chave ${S.cabOn ? 'on' : ''}" data-a="cabLiga" aria-pressed="${!!S.cabOn}"><i></i><span>${S.cabOn ? 'On' : 'Off'}</span></button></div>
  <div class="a-mais"><div class="grupos gr-col"><div class="gp"><h3>Cuts</h3>${TD.K('cab.0', 40, 'lado')}${TD.K('cab.1', 40, 'lado')}</div>
    <div class="gp"><h3>Sound</h3>${TD.K('cab.2', 40, 'lado')}${TD.K('cab.3', 40, 'lado')}${TD.K('cab.4', 40, 'lado')}</div>
    <div class="gp"><h3>Per channel</h3>${tgAmp('One cabinet per channel')}</div></div></div></section>`;
const palcoOut = i => `<section class="a-st a-largo" aria-label="Outboard ${i + 1}">
  <div class="a-som">${lista('Outboard ' + (i + 1), TD.OUTS, S.out[i].m, 'outPoe:' + i)}<button class="b" data-a="fecha">${P.ic('mais')}Import a capture</button></div>
  <div class="a-centro"><div class="vu vu-g"><i style="--n:${S.out[i].on ? 30 + 60 * TD.frac('o' + i + '.0') : 6}"></i></div><h2>${esc(TD.OUTS[S.out[i].m])}</h2>
    <button class="chave ${S.out[i].on ? 'on' : ''}" data-a="outLiga:${i}" aria-pressed="${!!S.out[i].on}"><i></i><span>${S.out[i].on ? 'On' : 'Off'}</span></button></div>
  <div class="a-main"><div class="mainks">${TD.K('o' + i + '.0', 104, 'g')}${TD.K('o' + i + '.1', 104, 'g')}</div></div></section>`;

TD.ALT = TD.ALT || {};
TD.ALT.a = {
  cls: 'alt-a',
  corpo: () => {
    const s = S.sel;
    const st = s === 'AMP' ? palcoAmp() : s === 'CAB' ? palcoCab() : s === 'OUT0' ? palcoOut(0) : s === 'OUT1' ? palcoOut(1) : TD.PED[s] && TD.naCadeia().includes(s) ? palcoPedal(s) : palcoAmp();
    return linha() + st + P.patches() + P.rodape();
  }
};
})(window.TD);
