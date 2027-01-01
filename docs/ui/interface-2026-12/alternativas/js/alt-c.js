// Alternativa C · Três ecrãs: o mesmo desenho que o Filipe escolheu, arrumado pelo que se está a fazer.
// Som (montar o som), Tocar (a música e o rig no mesmo ecrã) e Palco (só o que se usa a tocar, em grande).
(function (TD) {
'use strict';
const { S, P, esc } = TD;

// O mosaico de um pedal: o gesto de hoje (um toque liga, segurar abre), com um canto visível que também abre.
P.mosaico = id => {
  const p = TD.PED[id], on = S.on[id];
  return `<div class="ped mos ${on ? 'on' : ''} ${S.sel === id ? 'sel' : ''}" style="--f:${P.fam(id)}" data-ped="${id}" data-gesto="toque" tabindex="0" role="button" aria-pressed="${!!on}" aria-label="${p.n}">
    <i class="lg"></i>${P.icone(id)}<b class="n">${p.n}</b><span class="e">${on ? 'On' : 'Off'}</span>
    <button class="abre" data-z="abre" aria-label="Open ${p.n}" title="Open">${P.ic('seta')}</button>${TD.preso(id) && id !== 'EQ' ? P.ic('cadeado', 'cadeado') : ''}</div>`;
};
const mais = z => (z === 'frente' ? S.frente.length < TD.MAX.frente : S.pos.length < TD.MAX.pos) ? `<button class="mais" data-a="pop:junta:${z}" aria-label="Add a pedal">${P.ic('mais')}</button>` : '';

const ondas = [...Array(150)].map((_, i) => Math.round(18 + 62 * Math.abs(Math.sin(i * 0.37) * Math.cos(i * 0.11 + 1)) + 14 * Math.sin(i * 1.7) ** 2));
const som = () => `<div class="c-som">
  <div class="fila"><small>In front</small>${TD.zona('frente').map(P.mosaico).join('')}${mais('frente')}</div>
  <div class="c-amp">${P.head()}${TD.zona('meio').length ? `<div class="c-meio"><small>Amp loop</small>${TD.zona('meio').map(P.mosaico).join('')}</div>` : ''}${P.coluna()}</div>
  <div class="fila fila-3"><small>Outboard gear</small><div class="c-out">${P.unidade(0, true)}${P.unidade(1, true)}</div><small>After the cab</small>${TD.zona('pos').map(P.mosaico).join('')}${mais('pos')}</div>
  ${P.gaveta(S.sel)}</div>${P.patches()}${P.rodape({ semLive: true })}`;

// Tocar: a música em cima, e por baixo o que se usa enquanto se toca (patches, canal, pedais, dois botões).
const tocar = () => {
  const f = TD.FAIXAS[S.fx], cad = TD.naCadeia();
  return `<div class="c-tocar">
  <section class="tc-lista"><div class="lin"><h2>Play along</h2><div class="seg"><button class="on">Tracks</button><button data-a="fecha">YouTube</button></div></div>
    <div class="pl">${TD.FAIXAS.map((x, i) => `<button class="${i === S.fx ? 'on' : ''}" data-a="fx:${i}"><b>${esc(x[0])}</b><span>${x[1]}</span></button>`).join('')}</div>
    <button class="b" data-a="fecha">${P.ic('mais')}Add tracks</button></section>
  <section class="tc-onda"><div class="lin"><h2>${esc(f[0])}</h2><span class="eti">1:01 / ${f[1]} · ${S.vel}% speed · key ${S.tom > 0 ? '+' : ''}${S.tom}</span></div>
    <div class="onda ${S.ab ? 'ab' : ''}">${ondas.map((h, i) => `<i style="height:${h}%" class="${i < 60 ? 'ja' : ''}"></i>`).join('')}<u></u><s></s></div>
    <div class="tc-bt"><button class="b gr ${S.toca ? 'on' : ''}" data-a="play">${P.ic(S.toca ? 'pausa' : 'play')}${S.toca ? 'Pause' : 'Play'}</button>
      <button class="b gr ${S.ab ? 'on' : ''}" data-a="ab" aria-pressed="${!!S.ab}">A–B loop</button><button class="b gr" data-a="vel">${S.vel}%</button>
      <span class="st"><button class="b gr s" data-a="tom:-1" aria-label="Key down">–</button><b class="tom">Key ${S.tom > 0 ? '+' : ''}${S.tom}</b><button class="b gr s" data-a="tom:1" aria-label="Key up">+</button></span>
      <span class="eti" style="margin-left:auto">Track</span><div class="tr" data-h="track" style="--n:${TD.frac('track')};width:190px"><i></i></div><b data-vv="track" data-u="%">${TD.txt('track')}%</b></div></section>
  <section class="tc-rig">
    <div class="tc-g"><span class="eti">Patches</span><div class="tc-pat">${S.pat.map((x, i) => `<button class="${x && S.pa === i ? 'on' : ''} ${x ? '' : 'vazio'}" data-a="pat:${i}"><b>${i + 1}</b><span>${x ? esc(x.n) : 'empty'}</span></button>`).join('')}</div></div>
    <div class="tc-g"><span class="eti">Channel</span><div class="tc-can">${TD.CANAIS.map((c, i) => `<button class="${S.canal === i ? 'on' : ''}" style="--lz:${TD.LAMP[i]}" data-a="canal:${i}"><b>${c}</b><span>${esc(TD.NAMS[i][S.nam[i]])}</span></button>`).join('')}</div></div>
    <div class="tc-g"><span class="eti">Pedals · tap to switch on and off</span><div class="tc-ped">${cad.map(id => `<button class="${S.on[id] ? 'on' : ''}" style="--f:${P.fam(id)}" data-a="liga:${id}" aria-pressed="${!!S.on[id]}">${P.icone(id)}<b>${TD.PED[id].n}</b></button>`).join('')}</div></div>
    <div class="tc-g tc-k"><span class="eti">Amp</span><div>${TD.K(TD.ampId(1), 64, 'g')}${TD.K(TD.ampId(5), 64, 'g')}</div></div>
  </section></div>
  <footer class="rod"><div class="dsp">DSP 37%<div class="bar"><i style="width:37%"></i></div>48 kHz · 8.3 ms</div><span style="flex:1"></span>
    <button class="b lp ${S.loop ? 'on' + S.loop : ''}" data-a="loop"><span class="redondo">${P.ic(S.loop === 1 ? 'rec' : S.loop === 2 ? 'pausa' : 'play')}</span>Looper<i>${['empty', 'recording', 'playing'][S.loop]}</i></button>
    <button class="b ${S.rec ? 'grava' : ''}" data-a="rec"><i class="pt-rec"></i>${S.rec ? 'Recording' : 'Record DI'}</button><button class="b" data-a="pop:opcoes">Options<i class="pt-novo"></i></button></footer>`;
};

TD.ALT = TD.ALT || {};
TD.ALT.c = {
  cls: 'alt-c',
  abas: () => [['ecraC:som', 'Sound', S.ecraC !== 'tocar'], ['ecraC:tocar', 'Play along', S.ecraC === 'tocar'], ['palco', 'Stage', false]],
  corpo: () => S.ecraC === 'tocar' ? tocar() : som()
};
})(window.TD);
