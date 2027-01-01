// Carrega em todos os botões de cada alternativa, um a um, à procura de erros.
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1640, height: 1240 } });
  const erros = [];
  p.on('pageerror', e => erros.push(e.message));
  p.on('console', m => m.type() === 'error' && erros.push(m.text()));
  let total = 0;
  for (const v of ['a', 'b', 'c', 'd']) {
    await p.goto('file://' + __dirname + '/index.html#' + v); await p.waitForTimeout(300);
    await p.click('#repor');
    const acoes = await p.evaluate(() => [...new Set([...document.querySelectorAll('#p [data-a]')].map(e => e.dataset.a))]);
    for (const a of acoes) {
      // cada ação a partir do mesmo estado, e depois todas as que ela abre (listas e palco)
      await p.evaluate(() => { document.querySelector('#repor').click(); });
      const feito = await p.evaluate(a => { const e = [...document.querySelectorAll('#p [data-a]')].find(x => x.dataset.a === a); if (!e) return 0; e.click(); return 1; }, a);
      total += feito;
      const dentro = await p.evaluate(() => [...new Set([...document.querySelectorAll('#p .pop [data-a], #p .palco [data-a], #p .afin')].map(e => e.dataset.a))]);
      for (const d of dentro.slice(0, 40)) {
        await p.evaluate(a => { document.querySelector('#repor').click(); const e = [...document.querySelectorAll('#p [data-a]')].find(x => x.dataset.a === a); if (e) e.click(); }, a);
        total += await p.evaluate(d => { const e = [...document.querySelectorAll('#p [data-a]')].find(x => x.dataset.a === d); if (!e) return 0; e.click(); return 1; }, d);
      }
    }
    // abrir cada pedal do catálogo no editor de cada alternativa
    const peds = await p.evaluate(() => Object.keys(TD.PED));
    for (const id of peds) {
      await p.evaluate(id => { document.querySelector('#repor').click(); const S = TD.S; if (!TD.naCadeia().includes(id)) { TD.troca(TD.PED[id].onde === 'fim' ? 'DEL' : 'COMP', id) || TD.junta(id, 'pos'); } S.sel = id; S.on[id] = 1; TD.desenha(); }, id);
      const fora = await p.evaluate(() => [...document.querySelectorAll('#p .gav, #p .a-st')].filter(e => e.scrollWidth > e.clientWidth + 4 || e.scrollHeight > e.clientHeight + 4).map(e => e.className + ' ' + e.scrollWidth + 'x' + e.scrollHeight + '/' + e.clientWidth + 'x' + e.clientHeight));
      if (fora.length) console.log(v, id, 'não cabe:', fora.join('; '));
      total++;
    }
    console.log(v, acoes.length, 'ações diferentes');
  }
  console.log(total, 'cliques;', erros.length ? 'ERROS: ' + [...new Set(erros)].join(' | ') : 'sem erros');
  await b.close();
})();
