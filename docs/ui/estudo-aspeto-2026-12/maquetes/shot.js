// node shot.js d1  -> d1.png (2x)
const { chromium } = require('playwright');
(async () => {
  const nomes = process.argv.slice(2);
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1600, height: 940 }, deviceScaleFactor: 2 });
  for (const n of nomes) { await p.goto('file://' + __dirname + '/' + n + '.html'); await p.waitForTimeout(350); await p.screenshot({ path: __dirname + '/' + n + '.png' }); console.log(n); }
  await b.close();
})();
