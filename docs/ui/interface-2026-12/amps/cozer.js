// Passa a maqueta a imagens: cada amp e cada coluna (com 1, 2 e 4 altifalantes), com fundo transparente e a sombra.
// node cozer.js <pasta de saída> [escala]
const { chromium } = require('playwright');
const fs = require('fs');
const [, , saida = 'cozido', escala = '3'] = process.argv;
const M = { esq: 16, cima: 2, dir: 16, baixo: 22 };   // a margem à volta, para caber a sombra
(async () => {
  fs.mkdirSync(saida, { recursive: true });
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1500, height: 900 }, deviceScaleFactor: +escala });
  await p.goto('file://' + __dirname + '/maqueta.html?cozer=1&alt=1'); await p.waitForTimeout(900);
  await p.evaluate(() => document.fonts.ready);
  const ids = await p.evaluate(() => [...document.querySelectorAll('[id^="amp-"],[id^="col-"]')].map(e => e.id));
  for (const id of ids) {
    const r = await p.locator('#' + id).boundingBox();
    await p.screenshot({ path: `${saida}/${id}.png`, omitBackground: true, clip: { x: r.x - M.esq, y: r.y - M.cima, width: r.width + M.esq + M.dir, height: r.height + M.cima + M.baixo } });
  }
  console.log(ids.join(' '), '| margem', JSON.stringify(M));
  await b.close();
})();
