// A página à volta do ecrã simulado: desenhar, a escala, os medidores a fingir e as escolhas por fazer.
(function (TD) {
'use strict';
const { S, P, $, $$ } = TD, O = TD.O;

// ---------------------------------------------------------------- desenhar
const DEFS = `<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs><linearGradient id="gk" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#4c545d"/><stop offset="1" stop-color="#262b30"/></linearGradient></defs></svg>`;
TD.desenha = () => {
  const b = TD.BASE, p = $('#p');
  p.className = 'alt-b';
  p.innerHTML = DEFS + P.cabecalho(b.abas()) + P.medidor(0) + `<main class="meio">${b.corpo()}</main>` + P.medidor(1)
    + (S.palco ? P.palco() : '') + P.pop() + (TD.ui.aviso ? `<div class="aviso" role="status">${TD.esc(TD.ui.aviso)}</div>` : '');
  P.arrumaPop(p);
  b.depois(p);
  niveis();
  TD.grava();
};

// ---------------------------------------------------------------- medidores e afinador a fingir
const niveis = () => {
  const t = performance.now() / 1000, q = 1 - (t % 0.7) / 0.7, toca = TD.ui.tocar;
  const i = toca ? 48 + 34 * q + Math.random() * 4 : 0;
  const o = toca ? Math.max(0, Math.min(100, i + 4 + TD.val('saida') * 1.6)) : 0;
  const db = x => x ? (x * 0.6 - 60).toFixed(1) : '–';
  $$('.mI').forEach(e => e.style.setProperty('--n', i));
  $$('.mO').forEach(e => e.style.setProperty('--n', S.mudo && toca ? 0 : o));
  const a = $('.nI'), b = $('.nO');
  if (a) { a.textContent = db(i); b.textContent = db(o); }
  $$('.nota').forEach(e => { e.textContent = toca ? ['E', 'A', 'D', 'G'][Math.floor(t / 3) % 4] : '–'; });
  $$('.afi-b i').forEach(e => e.style.setProperty('--c', toca ? 14 * Math.exp(-(t % 3) * 1.6) : 0));
  $$('.vu-ag').forEach(e => e.style.setProperty('--a', toca && S.on.COMP ? -6 - 14 * q : -38));
};
let relogio = 0;

// ---------------------------------------------------------------- a escala do ecrã simulado
let real = false;
const mede = () => {
  const c = $('#caixa'), fs = document.fullscreenElement === c;
  let k = fs ? Math.min(innerWidth / 1600, innerHeight / 940) : real ? 1 : Math.max(0.6, Math.min(1.15, (c.clientWidth - 2) / 1600));
  k = Math.floor(k * 100) / 100;
  TD.escala = k;
  $('#p').style.zoom = k;
  $('#escala').style.width = 1600 * k + 'px';
  $('#escala').style.height = 940 * k + 'px';
  TD.BASE.depois($('#p'));
};

// ---------------------------------------------------------------- as escolhas por fazer
const NOMES = {
  caras: ['Caras dos pedais', { lisas: 'lisas, como na B', desenhadas: 'desenhadas (as 9 que o programa já tem)' }],
  musica: ['Tocar com música', { tocar: 'Play along, com a tábua à vista', hoje: 'como hoje (a música abre por cima do rig)' }],
  patches: ['Patches', { pes: 'fila de pés', mosaicos: 'mosaicos, como hoje' }]
};
const escolhas = () => {
  $$('[data-o]').forEach(b => {
    const [c, v] = b.dataset.o.split(':'), on = O[c] === v;
    b.classList.toggle('on', on); b.setAttribute('aria-pressed', on);
  });
};
const texto = () => 'Tonedraw, base Pedaleira. As minhas escolhas:\n' + Object.keys(NOMES).map(c => `- ${NOMES[c][0]}: ${NOMES[c][1][O[c]]}`).join('\n');
// Copiar: se o browser recusar, o texto fica à vista para se copiar à mão.
const copia = () => {
  const t = texto(), cx = $('#copiado'), ta = $('#texto');
  const aMao = () => { ta.hidden = false; ta.value = t; ta.focus(); ta.select(); cx.textContent = 'Seleciona o texto e copia-o.'; };
  ta.hidden = true;
  try {
    navigator.clipboard.writeText(t).then(() => { cx.textContent = 'Copiado. Cola na conversa.'; }, aMao);
  } catch (e) { aMao(); }
};

addEventListener('DOMContentLoaded', () => {
  TD.liga($('#p'));
  $$('[data-o]').forEach(b => { b.onclick = () => { const [c, v] = b.dataset.o.split(':'); TD.escolhe(c, v); TD.ui.pop = null; $('#copiado').textContent = ''; escolhas(); TD.desenha(); }; });
  $('#copiar').onclick = copia;
  $('#toca').onclick = e => {
    TD.ui.tocar = !TD.ui.tocar;
    e.currentTarget.classList.toggle('on', TD.ui.tocar); e.currentTarget.setAttribute('aria-pressed', TD.ui.tocar);
    clearInterval(relogio); if (TD.ui.tocar) relogio = setInterval(niveis, 90);
    niveis();
  };
  $('#real').onclick = e => { real = !real; e.currentTarget.classList.toggle('on', real); e.currentTarget.setAttribute('aria-pressed', real); mede(); };
  // o ecrã inteiro pode estar vedado onde a página é mostrada: nesse caso o botão não aparece
  if (!document.fullscreenEnabled || !$('#caixa').requestFullscreen) $('#ecra').hidden = true;
  $('#ecra').onclick = () => { try { const r = $('#caixa').requestFullscreen(); if (r && r.catch) r.catch(() => {}); } catch (e) { /* recusado */ } };
  $('#repor').onclick = () => { TD.repor(); TD.ui.pop = null; TD.ui.aviso = ''; TD.desenha(); };
  new ResizeObserver(mede).observe($('#caixa'));
  document.addEventListener('fullscreenchange', mede);
  document.addEventListener('keydown', e => { if (e.key === 'Escape' && (TD.ui.pop || S.palco)) { TD.ui.pop = null; S.palco = false; TD.desenha(); } });
  escolhas();
  TD.desenha(); mede();
});
})(window.TD);
