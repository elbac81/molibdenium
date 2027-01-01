// Teste do simulador da base (a Pedaleira): as duas escolhas, os três amps novos e os seus ajustes, as caras
// desenhadas, o Play along, os patches e a página. Sem som, só o ecrã.
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const ctx = await b.newContext({ viewport: { width: 1640, height: 1300 } });
  const p = await ctx.newPage();
  const erros = [];
  p.on('pageerror', e => erros.push(e.message));
  p.on('console', m => m.type() === 'error' && erros.push(m.text()));
  let falhas = 0;
  const ok = (nome, cond, extra) => { if (!cond) falhas++; console.log((cond ? 'ok   ' : 'FALHA') + ' ' + nome + (extra !== undefined ? '  → ' + JSON.stringify(extra) : '')); };
  const S = f => p.evaluate(f);
  const URL = 'file://' + __dirname + '/index.html';
  const abre = async () => { await p.goto('about:blank'); await p.goto(URL); await p.waitForTimeout(400); };
  const escolhe = async o => { await p.click(`[data-o="${o}"]`); await p.waitForTimeout(80); };
  const centro = async sel => { const r = await p.locator(sel).first().boundingBox(); return [r.x + r.width / 2, r.y + r.height / 2, r]; };
  const roda = async (sel, dy) => { const [x, y] = await centro(sel); await p.mouse.move(x, y); await p.mouse.down(); await p.mouse.move(x, y + dy, { steps: 5 }); await p.mouse.up(); await p.waitForTimeout(60); };
  const arrasta = async (de, para) => { const [x, y] = await centro(de), [x2, y2] = await centro(para); await p.mouse.move(x, y); await p.mouse.down(); await p.mouse.move(x2, y2, { steps: 6 }); await p.mouse.up(); await p.waitForTimeout(80); };
  const topo = sel => p.evaluate(s => Math.round(document.querySelector(s).getBoundingClientRect().top), sel);
  const fora = () => p.evaluate(() => [...document.querySelectorAll('#p .b-tabua,#p .b-tras,#p .gav,#p .b-pes,#p .pat,#p .rod,#p .meio,#p .b-musica section,#p .rack,#p .pop')].filter(e => e.scrollWidth > e.clientWidth + 3 || e.scrollHeight > e.clientHeight + 3).map(e => e.className + ' ' + e.scrollWidth + 'x' + e.scrollHeight + '/' + e.clientWidth + 'x' + e.clientHeight));

  // ---------- como abre
  await abre();
  ok('abre com as escolhas de origem', await S(() => TD.O.caras === 'lisas' && TD.O.musica === 'tocar'));
  ok('os pedais de origem são os do programa', await S(() => TD.S.frente.join() === 'COMP,OCT,OD,NAM' && TD.zona('meio').join() === 'EQ' && TD.zona('pos').join() === 'CHO,DEL,REV'));
  ok('separadores Rig, Play along e Stage', (await p.locator('#p .abas button').allTextContents()).join() === 'Rig,Play along,Stage');
  ok('«Outboard gear» escrito como as outras filas', await p.evaluate(() => { const a = getComputedStyle(document.querySelector('.b-rack>small')), c = getComputedStyle(document.querySelector('.b-tabua>small')); return a.writingMode === c.writingMode && a.fontSize === c.fontSize; }));
  ok('nada transborda ao abrir', (await fora()).length === 0, await fora());

  // ---------- os três amps novos e as colunas
  const imagem = sel => p.evaluate(s => { const i = document.querySelector(s); return i && i.complete && i.naturalWidth > 100 ? i.getAttribute('src') : ''; }, sel);
  const sitios = () => p.evaluate(() => [...document.querySelectorAll('.ampn [data-k], .ampn .a-can, .ampn .a-placa, .ampn .a-bt')].map(e => { const r = e.getBoundingClientRect(), o = document.querySelector('.ampn').getBoundingClientRect(); return [Math.round(r.left - o.left), Math.round(r.top - o.top), Math.round(r.width)].join(); }).join(' '));
  const sitio1 = await sitios(); const amps = [];
  for (const c of [0, 2, 1]) {
    await p.click(`.ampn .a-can >> nth=${c}`); await p.waitForTimeout(250);
    amps.push([await S(() => TD.S.canal), await imagem('.ampn .arte'), await imagem('.coln .arte'), (await sitios()) === sitio1]);
  }
  ok('cada canal tem o seu amp e a sua coluna', amps.map(a => a[0] + a[1] + a[2]).join() === '0img/amps/amp-clean.webpimg/amps/col-clean-4.webp,2img/amps/amp-lead.webpimg/amps/col-lead-4.webp,1img/amps/amp-crunch.webpimg/amps/col-crunch-4.webp', amps.map(a => a[1]));
  ok('nos três amps, os botões, os canais e a placa estão no mesmo sítio', amps.every(a => a[3]));
  ok('os seis botões assentam nas marcas do painel', await p.evaluate(() => { const G = AMP_GEO, o = document.querySelector('.ampn').getBoundingClientRect(), k = TD.escala; return [...document.querySelectorAll('.ampn [data-k]')].every((e, i) => { const r = e.getBoundingClientRect(); return Math.abs((r.left + r.width / 2 - o.left) / k - G.botoes[i][0]) < 1.5 && Math.abs((r.top + r.height / 2 - o.top) / k - G.botoes[i][1]) < 1.5; }); }));
  const dr0 = await S(() => TD.val('a1.1'));
  await roda('.ampn [data-k="a1.1"]', -40);
  ok('o Drive do amp mexe e o valor acompanha', (await S(() => TD.val('a1.1'))) > dr0 && (await p.textContent('.ampn [data-vv="a1.1"]')) === await S(() => TD.txt('a1.1')), await p.textContent('.ampn [data-vv="a1.1"]'));
  const nome0 = await p.textContent('.a-placa b');
  await p.click('.ampn .a-bt >> nth=1');
  ok('a seta passa ao modelo seguinte e a placa diz o nome', (await p.textContent('.a-placa b')) !== nome0 && (await p.textContent('.a-placa b')) === await S(() => TD.NAMS[1][TD.S.nam[1]]), await p.textContent('.a-placa b'));
  await p.click('.a-placa');
  ok('tocar na placa abre a lista dos amps', await p.locator('.pop .pl button').count() === await S(() => TD.NAMS[1].length));
  await p.click('.pop .pl button >> nth=0');
  ok('escolher na lista muda o modelo', (await p.textContent('.a-placa b')) === nome0 && await p.locator('.pop').count() === 0);
  for (const [n, q] of [['2x12', 2], ['1x12', 1]]) {
    const i = await S(() => 0); await p.click('[data-a="pop:cab"]');
    await p.click(`.pop .pl button:has-text("${n}")`); await p.waitForTimeout(250);
    ok(`a coluna mostra os altifalantes da IR (${n})`, (await S(() => TD.CABS[TD.S.cab])).includes(n) && (await imagem('.coln .arte')) === `img/amps/col-crunch-${q}.webp` && await p.locator('.pop').count() === 0, await imagem('.coln .arte'));
  }
  await p.click('#repor'); await p.waitForTimeout(150);

  // ---------- caras lisas (a B)
  await p.click('[data-ped=COMP] .pe');
  ok('lisas: o pé liga sem abrir', await S(() => !!TD.S.on.COMP && TD.S.sel === 'DEL'));
  await p.click('[data-ped=COMP] .s-nome');
  ok('lisas: o corpo abre', await S(() => TD.S.sel === 'COMP'));
  await roda('[data-ped=OD] [data-k="OD.0"]', -40);
  ok('lisas: botão na cara mexe sem abrir', await S(() => TD.val('OD.0') > 6 && TD.S.sel === 'COMP'), await S(() => TD.val('OD.0')));

  // ---------- os ajustes do amp
  await p.click('[data-a="pop:setup"]');
  ok('o botão do amp abre os ajustes', await p.locator('.pop-setup').count() === 1);
  await roda('.pop-setup [data-k="ax.0"]', -40);
  ok('o ganho de entrada mexe e a janela fica aberta', await S(() => TD.val('ax.0') > 0) && await p.locator('.pop-setup').count() === 1, await S(() => TD.val('ax.0')));
  await p.click('.pop-setup [data-a="tg:AMP:Loop before the cabinet"]');
  ok('«Loop before the cabinet» passa o Chorus para o amp loop', await S(() => TD.zona('meio').join() === 'EQ,CHO' && TD.zona('pos').join() === 'DEL,REV') && await p.locator('.pop-setup').count() === 1);
  ok('na tábua o Chorus fica entre o EQ e o «After»', await p.evaluate(() => { const f = [...document.querySelectorAll('.b-tabua > *')].map(e => e.dataset.ped || e.textContent.trim().slice(0, 9)); return f.indexOf('CHO') === f.indexOf('EQ') + 1 && f.indexOf('After') > f.indexOf('CHO'); }));
  await p.click('.pop-setup [data-a="tg:AMP:Knobs per channel"]');
  ok('«Knobs per channel» liga', await S(() => TD.S.tg['AMP:Knobs per channel'] === true));
  await p.click('.pop-setup [data-a="tg:AMP:Loop before the cabinet"]');
  ok('desligar repõe o Chorus depois da coluna', await S(() => TD.zona('pos').join() === 'CHO,DEL,REV'));
  await p.click('.pop-f', { position: { x: 5, y: 5 } });
  ok('tocar fora fecha os ajustes', await p.locator('.pop').count() === 0);

  // ---------- caras desenhadas
  await escolhe('caras:desenhadas');
  ok('as 9 imagens dos pedais carregam', await p.evaluate(async () => (await Promise.all(['boost', 'chorus', 'compressor', 'delay', 'eq', 'octaver', 'overdrive', 'reverb', 'tremolo', 'pe'].map(n => new Promise(r => { const i = new Image(); i.onload = () => r(i.naturalWidth > 50); i.onerror = () => r(false); i.src = 'img/pedais/' + n + '.webp'; })))).every(Boolean)));
  ok('desenhadas: sete pedais com a arte e um simples', await S(() => document.querySelectorAll('.stomp.arte:not(.simples)').length === 7 && document.querySelectorAll('.stomp.arte.simples').length === 1));
  ok('desenhadas: nada transborda', (await fora()).length === 0, await fora());
  const antesK = await S(() => TD.val('COMP.0'));
  await roda('[data-ped=COMP] [data-k="COMP.0"]', -30);
  ok('desenhadas: o SUSTAIN do Smart Torque mexe', (await S(() => TD.val('COMP.0'))) > antesK, await S(() => TD.val('COMP.0')));
  await p.click('[data-ped=OCT] .pe-a >> nth=1');
  ok('desenhadas: o pé do Octaver liga sem abrir', await S(() => !!TD.S.on.OCT && TD.S.sel === 'COMP'));
  ok('desenhadas: a luz acende', await p.locator('[data-ped=OCT] .luz.on').count() >= 1);
  await p.click('[data-ped=REV] .stomp', { position: { x: 10, y: 130 } });
  ok('desenhadas: tocar no corpo abre', await S(() => TD.S.sel === 'REV'));
  await p.click('[data-ped=COMP] .s-leg');
  ok('desenhadas: tocar no nome por baixo também abre', await S(() => TD.S.sel === 'COMP'));
  const bpm0 = await S(() => TD.S.bpm);
  await p.click('[data-ped=DEL] .pe-a >> nth=1'); await p.waitForTimeout(400); await p.click('[data-ped=DEL] .pe-a >> nth=1'); await p.waitForTimeout(80);
  ok('desenhadas: o segundo pé do Promnesia marca o tempo', (await S(() => TD.S.bpm)) !== bpm0 && await S(() => !TD.S.on.DEL), await S(() => TD.S.bpm));
  await p.click('[data-ped=REV] .pe-a >> nth=1');
  ok('desenhadas: o segundo pé do Narcissist segura (Hold)', await S(() => TD.S.tg['REV:Hold'] === true && !!TD.S.on.REV));
  await p.click('[data-ped=EQ] .s-leg');
  const n0 = await p.evaluate(() => document.querySelector('[data-fa="EQ.0"]').style.getPropertyValue('--n'));
  await roda('.gav [data-k="EQ.0"]', -30);
  ok('desenhadas: os faders do Seven Sisters seguem os da gaveta', (await p.evaluate(() => +document.querySelector('[data-fa="EQ.0"]').style.getPropertyValue('--n'))) > +n0);
  await p.click('[data-ped=DEL] .s-leg');
  await roda('.gav [data-k="DEL.2"]', -30);
  ok('desenhadas: o visor do Promnesia mostra o tempo', (await p.textContent('.vis-ms')) === await S(() => TD.txt('DEL.2')), await p.textContent('.vis-ms'));
  await p.click('[data-ped=NAM] .pe-a');
  ok('desenhadas: o pedal sem desenho liga no pé', await S(() => !!TD.S.on.NAM));
  await p.click('[data-ped=OCT] .s-leg'); await p.click('[data-a="pop:troca:OCT"]'); await p.click('.pop [data-a="troca:OCT:TREM"]');
  ok('desenhadas: trocar o Octaver pelo Tremolo no mesmo lugar', await S(() => TD.S.frente.join() === 'COMP,TREM,OD,NAM') && await p.locator('[data-ped=TREM] .arte').count() === 1);
  await arrasta('[data-ped=CHO]', '[data-ped=COMP]');
  ok('desenhadas: arrastar o Chorus para a frente', await S(() => TD.S.frente[0] === 'CHO'), await S(() => TD.S.frente));
  await arrasta('[data-ped=DEL]', '[data-ped=COMP]');
  ok('desenhadas: o Delay não sai do fim e avisa', await S(() => TD.S.fim.join() === 'DEL,REV') && (await p.locator('.aviso').count()) === 1);
  await p.screenshot({ path: 't-desenhadas.png' });

  // ---------- Play along
  await p.click('#repor'); await p.waitForTimeout(100);
  ok('«Repor» repõe o som e deixa as escolhas', await S(() => TD.S.frente.join() === 'COMP,OCT,OD,NAM' && TD.O.caras === 'desenhadas'));
  const tabua0 = await topo('.b-tabua'), gav0 = await topo('.gav');
  await p.click('#p .abas button >> nth=1'); await p.waitForTimeout(100);
  ok('Play along: a música no lugar do amp', await p.locator('.b-musica').count() === 1 && await p.locator('.ampn').count() === 0);
  ok('Play along: a tábua e a gaveta não saem do sítio', (await topo('.b-tabua')) === tabua0 && (await topo('.gav')) === gav0, [tabua0, await topo('.b-tabua')]);
  ok('Play along: nada transborda', (await fora()).length === 0, await fora());
  await p.click('.m-lista .pl button >> nth=1');
  ok('Play along: escolher uma música põe-na a tocar', await S(() => TD.S.fx === 1 && TD.S.toca === true));
  await p.click('.tc-bt [data-a=play]'); await p.click('.tc-bt [data-a=ab]'); await p.click('.tc-bt [data-a=vel]'); await p.click('.tc-bt [data-a="tom:1"]');
  ok('Play along: pausa, A–B, velocidade e tom', await S(() => !TD.S.toca && TD.S.ab && TD.S.vel === 75 && TD.S.tom === 1), await S(() => [TD.S.toca, TD.S.ab, TD.S.vel, TD.S.tom]));
  await p.click('.m-can button >> nth=2');
  ok('Play along: mudar de canal', await S(() => TD.S.canal === 2));
  const d0 = await S(() => TD.val('a2.1'));
  await roda('.m-k .k >> nth=0', -30);
  ok('Play along: o Drive mexe', (await S(() => TD.val('a2.1'))) > d0);
  await p.click('[data-ped=COMP] .pe-a');
  ok('Play along: os pedais ligam na tábua', await S(() => !!TD.S.on.COMP));
  await p.click('.b-pes button >> nth=2');
  ok('Play along: os patches mudam', await S(() => TD.S.pa === 2));
  ok('Play along: o leitor pequeno do rodapé esconde-se', await p.evaluate(() => getComputedStyle(document.querySelector('.rod .leitor')).visibility === 'hidden'));
  await p.screenshot({ path: 't-tocar.png' });
  await p.click('#p .abas button >> nth=2'); await p.waitForTimeout(80);
  ok('Stage abre pelo separador', await p.locator('.palco').count() === 1);
  await p.keyboard.press('Escape');
  ok('Esc sai do palco', await p.locator('.palco').count() === 0);
  await p.click('#p .abas button >> nth=0');
  ok('de volta ao Rig', await p.locator('.ampn').count() === 1 && (await topo('.b-tabua')) === tabua0);

  // ---------- como hoje
  await escolhe('musica:hoje');
  ok('como hoje: Rig, YouTube e Backing tracks', (await p.locator('#p .abas button').allTextContents()).join() === 'Rig,YouTube,Backing tracks');
  await p.click('#p .abas button >> nth=1');
  ok('como hoje: o YouTube avisa que tapa o rig', (await p.textContent('.aviso')).includes('opens over the rig'));
  await p.click('.rod [data-a=palco]');
  ok('como hoje: o Live mode está no rodapé', await p.locator('.palco').count() === 1);
  await p.click('.palco [data-a=palco]');

  // ---------- patches: a fila de pés, com o pé ao centro
  ok('os patches são uma fila de oito pés', await p.locator('.b-pes button[data-a^="pat:"]').count() === 8 && await p.locator('.pat').count() === 0);
  ok('o pé de cada patch está ao centro, por baixo do nome', await p.evaluate(() => [...document.querySelectorAll('.b-pes button[data-a^="pat:"]')].every(b => { const r = b.getBoundingClientRect(), q = b.querySelector('.pe-g').getBoundingClientRect(), t = b.querySelector('.tira').getBoundingClientRect(); return Math.abs((q.left + q.width / 2) - (r.left + r.width / 2)) < 1 && q.top >= t.bottom; })));
  ok('o número de cada patch vê-se na etiqueta', (await p.locator('.b-pes .tira > b').allTextContents()).join('') === '12345678');
  await p.click('.b-pes button >> nth=0');
  ok('o pé 1 chama o patch 1', await S(() => TD.S.pa === 0 && TD.S.canal === 0));
  await p.click('.b-pes button >> nth=5');
  ok('um lugar vazio guarda lá', await S(() => !!TD.S.pat[5] && TD.S.pa === 5));
  ok('patches: nada transborda', (await fora()).length === 0, await fora());

  // ---------- copiar as escolhas
  await p.click('#copiar'); await p.waitForTimeout(200);
  const t1 = await p.evaluate(() => document.querySelector('#texto').hidden ? '' : document.querySelector('#texto').value);
  const st = await p.textContent('#copiado');
  ok('copiar: copia, ou mostra o texto para copiar à mão', st.includes('Copiado') || (t1.includes('Caras dos pedais: desenhadas') && t1.includes('Tocar com música: como hoje') && !t1.includes('Patches')), [st, t1.slice(0, 40)]);
  await ctx.grantPermissions(['clipboard-read', 'clipboard-write']);
  await p.click('#copiar'); await p.waitForTimeout(200);
  const colado = await p.evaluate(() => navigator.clipboard.readText().catch(() => ''));
  ok('copiar: com licença do browser vai para a área de transferência', colado.startsWith('Tonedraw, base Pedaleira') && colado.includes('desenhadas'), colado.slice(0, 60));

  // ---------- fica guardado ao voltar
  await abre();
  ok('ao voltar, as escolhas e o som estão guardados', await S(() => TD.O.caras === 'desenhadas' && TD.O.musica === 'hoje' && TD.S.pa === 5));

  // ---------- a tábua cheia, nas duas caras
  for (const c of ['desenhadas', 'lisas']) {
    await escolhe('caras:' + c);
    await p.evaluate(() => { const S = TD.S; S.frente = ['COMP', 'WAH', 'OCT', 'OD', 'BOOST']; S.pos = ['CHO', 'TREM', 'PHASER']; S.eq = true; S.eqPos = 1; S.fim = ['DEL', 'REV']; S.sel = 'TREM'; TD.desenha(); });
    ok(`tábua cheia (11 pedais, ${c}): nada transborda`, (await fora()).length === 0 && await p.locator('.b-tabua > [data-ped]').count() === 11, await fora());
    ok(`tábua cheia (${c}): sem «+» nas filas cheias`, await p.locator('.b-tabua .s-mais').count() === 0);
  }
  await p.screenshot({ path: 't-cheia.png' });

  // ---------- a página
  await p.click('#real');
  ok('tamanho real', await S(() => TD.escala === 1));
  await p.click('#real');
  await p.click('#toca'); await p.waitForTimeout(250);
  ok('simular a tocar mexe os medidores', await S(() => parseFloat(document.querySelector('.mI').style.getPropertyValue('--n')) > 0));
  await p.click('#toca');
  for (const w of [900, 400]) {
    await p.setViewportSize({ width: w, height: 900 }); await p.waitForTimeout(250);
    const larg = await S(() => document.documentElement.scrollWidth);
    ok(`sem deslizar para o lado a ${w}px`, larg <= w, larg);
  }
  console.log(erros.length ? 'ERROS: ' + [...new Set(erros)].join(' | ') : 'sem erros na consola');
  console.log(falhas ? falhas + ' FALHAS' : 'Todos os testes passaram.');
  await b.close();
})();
