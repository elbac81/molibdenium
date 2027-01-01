// A página: os separadores (análise e as quatro alternativas), a escala do ecrã simulado e os medidores a fingir.
(function (TD) {
'use strict';
const { S, P, $, $$ } = TD;

// O que cada alternativa é, o que ganha e o que custa (as notas por cima do ecrã).
TD.VISTAS = {
  a: { n: 'Foco', ideia: 'Uma linha com o rig todo, pela ordem do som. Por baixo, uma coisa de cada vez, em grande.',
    ganha: ['A ordem do som lê-se de uma ponta à outra, com o EQ, o Delay e o Reverb onde soam de facto.', 'Tocar num bloco abre-o; ligar é no interruptor dele.', 'Botões grandes e espaço vazio. O amp ganha a lista de modelos ao lado e os ajustes que hoje não têm porta.'],
    custa: ['Com um pedal aberto, do amp só ficam à mão o Drive e o Master.', 'A linha aperta com mais de nove pedais.', 'É a que mais mexe nos teus hábitos.'] },
  b: { n: 'Pedaleira', ideia: 'O rig desenhado como num palco: cada pedal com os seus três botões principais na cara.',
    ganha: ['Mexes no essencial de qualquer pedal sem abrir nada.', 'Ligar é no pé do pedal; tocar no corpo abre o resto.', 'Amp, coluna, rack e pedais com o mesmo ar; os patches são uma fila de pés.'],
    custa: ['Oito dos 17 pedais ainda precisam de desenho; nove já o têm no programa, desde a v0.49.', 'Os botões da cara são pequenos (36 px).', 'Com tudo ligado há mais cor e mais ruído do que hoje.'] },
  c: { n: 'Três ecrãs', ideia: 'O desenho que escolheste, arrumado pelo que estás a fazer: Sound para montar o som, Play along para tocar por cima de uma música, Stage para o palco.',
    ganha: ['Tocas por cima de uma música sem perder os patches, o canal e os pedais de vista.', 'O palco só tem o que se usa a tocar, com o nome do patch a 74 px.', 'O ecrã de som fica como o teu, com o EQ no sítio certo e um canto para abrir cada pedal.'],
    custa: ['Três ecrãs para aprender em vez de um.', 'A gaveta continua baixa: os pedais com muitos botões ficam cheios.', 'O botão «Live mode» do rodapé passa a separador.'] },
  d: { n: 'Rack', ideia: 'Tudo à vista em linhas, de cima para baixo pela ordem do som. Os patches numa coluna ao lado.',
    ganha: ['Não há gaveta nem gestos escondidos: cada pedal mostra os seus botões na própria linha.', 'Comparam-se todos os pedais de uma vez.', 'Os nomes dos patches leem-se inteiros, e a coluna aguenta mais de oito.'],
    custa: ['É a menos «arrumadinha»: há muita coisa no ecrã.', 'Botões de 30 px: bons com rato, fracos com o dedo.', 'O amp e a coluna ficam mais pequenos.'] }
};

// ---------------------------------------------------------------- desenhar
const DEFS = `<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs><linearGradient id="gk" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#4c545d"/><stop offset="1" stop-color="#262b30"/></linearGradient></defs></svg>`;
const ABAS = () => [['fecha', 'Rig', true], ['comoHoje', 'YouTube', false], ['comoHoje', 'Backing tracks', false]];
TD.AC.comoHoje = () => { TD.ui.aviso = 'Same as today: this page opens over the rig. Alternative C tries something else.'; };

TD.desenha = () => {
  const v = S.vista, alt = TD.ALT[v], p = $('#p');
  $$('.pg-nav a').forEach(a => { const on = a.dataset.v === v; a.classList.toggle('on', on); if (on) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current'); });
  $('#pagina-analise').hidden = v !== 'analise';
  $('#sim').hidden = v === 'analise';
  if (!alt) { p.innerHTML = ''; TD.grava(); return; }
  const n = TD.VISTAS[v];
  $('#nota').innerHTML = `<div><h2>${v.toUpperCase()} · ${n.n}</h2><p>${n.ideia}</p></div><div><h3>O que ganha</h3><ul>${n.ganha.map(x => `<li>${x}</li>`).join('')}</ul></div><div class="custa"><h3>O que custa</h3><ul>${n.custa.map(x => `<li>${x}</li>`).join('')}</ul></div>`;
  p.className = alt.cls;
  p.innerHTML = DEFS + P.cabecalho(alt.abas ? alt.abas() : ABAS()) + P.medidor(0) + `<main class="meio">${alt.corpo()}</main>` + P.medidor(1)
    + (S.palco ? P.palco() : '') + P.pop() + (TD.ui.aviso ? `<div class="aviso" role="status">${TD.esc(TD.ui.aviso)}</div>` : '');
  P.arrumaPop(p);
  if (alt.depois) alt.depois(p);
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
};
let relogio = 0;

// ---------------------------------------------------------------- escala, navegação e botões da página
let real = false;
const mede = () => {
  const c = $('#caixa'), fs = document.fullscreenElement === c;
  let k = fs ? Math.min(innerWidth / 1600, innerHeight / 940) : real ? 1 : Math.max(0.6, Math.min(1.1, (c.clientWidth - 2) / 1600));
  k = Math.floor(k * 100) / 100;
  TD.escala = k;
  $('#p').style.zoom = k;
  $('#escala').style.width = 1600 * k + 'px';
  $('#escala').style.height = 940 * k + 'px';
  const alt = TD.ALT[S.vista];
  if (alt && alt.depois) alt.depois($('#p'));
};
// A âncora diz a vista (#a, #b…); #p11 é um achado da análise.
// A vista escondida não ocupa altura, por isso o browser não consegue repor o sítio sozinho: a análise
// lembra-se de onde ia, e entre duas alternativas o programa simulado fica no mesmo sítio do ecrã.
const VISTAS = ['analise', 'a', 'b', 'c', 'd'];
let atual = '', roloAnalise = null;
const topoCaixa = () => $('#caixa').getBoundingClientRect().top;
const rota = () => {
  const h = location.hash.slice(1), achado = /^p\d+$/.test(h) ? h : '';
  const v = VISTAS.includes(h) ? h : 'analise';
  const mudou = v !== atual, eraSim = !!atual && atual !== 'analise', eSim = v !== 'analise';
  if (atual === 'analise') roloAnalise = scrollY;
  const antes = eraSim && eSim ? topoCaixa() : null;
  atual = S.vista = v;
  TD.ui.pop = null; TD.ui.aviso = ''; S.palco = false;
  TD.desenha(); mede();
  const alvo = achado && document.getElementById(achado);
  if (!mudou) { if (alvo) alvo.scrollIntoView(); }
  else if (antes != null) scrollBy(0, topoCaixa() - antes);          // de uma alternativa para outra
  else if (eSim) scrollTo(0, 0);                                      // da análise para uma alternativa
  else if (roloAnalise != null) scrollTo(0, roloAnalise);             // de volta à análise: onde se ia
  else if (alvo) alvo.scrollIntoView();
  else scrollTo(0, 0);
};

addEventListener('DOMContentLoaded', () => {
  TD.liga($('#p'));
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
  try { history.scrollRestoration = 'manual'; } catch (e) { /* fica a do browser */ }
  $('#repor').onclick = () => { TD.repor(); TD.ui.pop = null; TD.ui.aviso = ''; TD.desenha(); };
  const obs = new ResizeObserver(mede); obs.observe($('#caixa'));
  document.addEventListener('fullscreenchange', mede);
  addEventListener('hashchange', rota);
  document.addEventListener('keydown', e => { if (e.key === 'Escape' && (TD.ui.pop || S.palco)) { TD.ui.pop = null; S.palco = false; TD.desenha(); } });
  if (TD.analise) TD.analise($('#pagina-analise'));
  rota();
});
})(window.TD);
