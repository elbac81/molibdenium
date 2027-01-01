// Carrega em todos os botões do ecrã, em todas as combinações das escolhas e nos três canais, à procura de erros,
// e abre os 17 pedais com as duas caras a ver se alguma coisa transborda.
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1640, height: 1300 } });
  const erros = [];
  p.on('pageerror', e => erros.push(e.message));
  p.on('console', m => m.type() === 'error' && erros.push(m.text()));
  await p.goto('file://' + __dirname + '/index.html'); await p.waitForTimeout(400);
  let total = 0;
  const clica = a => p.evaluate(a => { const e = [...document.querySelectorAll('#p [data-a]')].find(x => x.dataset.a === a); if (!e) return 0; e.click(); return 1; }, a);
  const prepara = (o, ecra, canal) => p.evaluate(([o, ecra, canal]) => { for (const c in o) TD.escolhe(c, o[c]); document.querySelector('#repor').click(); TD.S.canal = canal || 0; if (ecra === 'tocar' && TD.O.musica === 'tocar') TD.S.ecraC = 'tocar'; TD.desenha(); }, [o, ecra, canal]);
  const fora = () => p.evaluate(() => [...document.querySelectorAll('#p .b-tabua,#p .b-tras,#p .gav,#p .b-pes,#p .pat,#p .rod,#p .meio,#p .b-musica section,#p .rack,#p .pop')].filter(e => e.scrollWidth > e.clientWidth + 3 || e.scrollHeight > e.clientHeight + 3).map(e => e.className.trim() + ' ' + e.scrollWidth + 'x' + e.scrollHeight + '/' + e.clientWidth + 'x' + e.clientHeight));
  for (const caras of ['lisas', 'desenhadas']) for (const musica of ['tocar', 'hoje']) for (const canal of [0, 1, 2]) for (const ecra of musica === 'tocar' ? ['som', 'tocar'] : ['som']) {
    const o = { caras, musica };
    await prepara(o, ecra, canal);
    const acoes = await p.evaluate(() => [...new Set([...document.querySelectorAll('#p [data-a]')].map(e => e.dataset.a))]);
    for (const a of acoes) {
      await prepara(o, ecra, canal);
      total += await clica(a);
      const f = await fora(); if (f.length) console.log(caras, musica, canal, ecra, a, 'transborda:', f.join('; '));
      const dentro = await p.evaluate(() => [...new Set([...document.querySelectorAll('#p .pop [data-a], #p .palco [data-a]')].map(e => e.dataset.a))]);
      for (const d of dentro.slice(0, 30)) { await prepara(o, ecra, canal); await clica(a); total += await clica(d); }
    }
    console.log(caras, musica, 'canal', canal, ecra, '·', acoes.length, 'ações');
  }
  // os 17 pedais, um a um, nas duas caras e na tábua
  const peds = await p.evaluate(() => Object.keys(TD.PED));
  for (const caras of ['lisas', 'desenhadas']) for (const id of peds) {
    await p.evaluate(([caras, id]) => { TD.escolhe('caras', caras); document.querySelector('#repor').click(); const S = TD.S; if (!TD.naCadeia().includes(id)) { TD.troca(TD.PED[id].onde === 'fim' ? 'DEL' : 'COMP', id) || TD.junta(id, 'pos'); } S.sel = id; S.on[id] = 1; TD.desenha(); }, [caras, id]);
    const na = await p.evaluate(id => !!document.querySelector(`.b-tabua [data-ped="${id}"]`), id);
    const f = await fora();
    if (!na || f.length) console.log(caras, id, na ? '' : 'NÃO ESTÁ NA TÁBUA', f.join('; '));
    total++;
  }
  console.log(total, 'cliques;', erros.length ? 'ERROS: ' + [...new Set(erros)].join(' | ') : 'sem erros');
  await b.close();
})();
