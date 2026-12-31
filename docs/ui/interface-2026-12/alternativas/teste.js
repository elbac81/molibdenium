// Teste das quatro alternativas: cliques, arrastos, listas, patches e palco. Sem som, só o ecrã.
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1640, height: 1240 } });
  const erros = [];
  p.on('pageerror', e => erros.push(e.message));
  p.on('console', m => m.type() === 'error' && erros.push(m.text()));
  let falhas = 0;
  const ok = (nome, cond, extra) => { if (!cond) falhas++; console.log((cond ? 'ok   ' : 'FALHA') + ' ' + nome + (extra !== undefined ? '  → ' + JSON.stringify(extra) : '')); };
  const S = f => p.evaluate(f);
  const vai = async v => { await p.goto('file://' + __dirname + '/index.html#' + v); await p.waitForTimeout(350); await p.click('#repor'); await p.waitForTimeout(120); };
  const centro = async sel => { const r = await p.locator(sel).first().boundingBox(); return [r.x + r.width / 2, r.y + r.height / 2, r]; };
  const arrasta = async (de, para, passos = 6) => { const [x, y] = await centro(de), [x2, y2] = await centro(para); await p.mouse.move(x, y); await p.mouse.down(); await p.mouse.move(x2, y2, { steps: passos }); await p.mouse.up(); await p.waitForTimeout(80); };
  const roda = async (sel, dy) => { const [x, y] = await centro(sel); await p.mouse.move(x, y); await p.mouse.down(); await p.mouse.move(x, y + dy, { steps: 5 }); await p.mouse.up(); await p.waitForTimeout(60); };

  // ---------- A
  await vai('a');
  ok('A abre com o Delay no palco', (await p.textContent('.a-st h2')) === 'Delay');
  await p.click('[data-ped=COMP] .n');
  ok('A: tocar no corpo abre sem ligar', await S(() => TD.S.sel === 'COMP' && !TD.S.on.COMP));
  await p.click('[data-ped=COMP] .sw');
  ok('A: o interruptor liga sem mudar o aberto', await S(() => TD.S.sel === 'COMP' && !!TD.S.on.COMP));
  await p.click('[data-ped=WAH] .n'); await p.click('.sons-l button:nth-child(2)');
  ok('A: escolher um som pronto', await S(() => TD.S.som.WAH === 1));
  await roda('.a-main [data-k="WAH.0"]', -50);
  ok('A: rodar um botão muda o valor e marca o som como alterado', await S(() => TD.val('WAH.0') > 5 && TD.S.somEd.WAH === 1 && TD.S.mod), await S(() => TD.val('WAH.0')));
  ok('A: o patch ativo mostra «Save»', (await p.textContent('.pat .sv')).includes('Save “Crunch Riff”'));
  await p.click('.b-amp .n');
  ok('A: o amp abre no palco', await p.locator('.a-st .amph').count() === 1);
  await p.click('.b-amp .seg button:nth-child(3)');
  ok('A: canal Lead na linha', await S(() => TD.S.canal === 2));
  await roda('.b-amp [data-k="a2.1"]', -30);
  ok('A: o Drive na linha mexe', await S(() => TD.val('a2.1') > 7.8), await S(() => TD.val('a2.1')));
  await p.click('.a-som .sons-l button:nth-child(2)');
  ok('A: escolher outro amp na lista', await S(() => TD.S.nam[2] === 1));
  await p.click('[data-a="tg:AMP:Loop before the cabinet"]');
  ok('A: ajuste que hoje não tem porta', await S(() => TD.S.tg['AMP:Loop before the cabinet'] === true));
  await p.click('[data-ped=OCT] .n'); await p.click('[data-a="pop:troca:OCT"]');
  ok('A: lista de troca aberta', await p.locator('.pop').count() === 1);
  await p.click('.pop [data-a="troca:OCT:PHASER"]');
  ok('A: Octaver trocado por Phaser no mesmo lugar', await S(() => TD.S.frente.join() === 'COMP,WAH,PHASER,NAM' && TD.S.sel === 'PHASER'), await S(() => TD.S.frente));
  await arrasta('[data-ped=CHO] .n', '[data-ped=COMP] .n');
  ok('A: arrastar o Chorus para a frente', await S(() => TD.S.frente[0] === 'CHO' && TD.S.pos.length === 0), await S(() => TD.S.frente));
  ok('A: fila da frente cheia (5) deixa de ter «+»', await p.locator('.mais-a').count() === 1);
  await p.click('.mais-a'); await p.click('.pop [data-a^="junta:BOOST"]');
  ok('A: juntar Boost depois da coluna', await S(() => TD.S.pos.includes('BOOST')), await S(() => TD.S.pos));
  await arrasta('[data-ped=BOOST] .n', '[data-ped=COMP] .n');
  ok('A: fila cheia recusa e avisa', await S(() => TD.S.pos.includes('BOOST')) && (await p.textContent('.aviso')).includes('full'));
  await arrasta('[data-ped=DEL] .n', '[data-ped=COMP] .n');
  ok('A: o Delay não sai do fim e avisa', await S(() => TD.S.fim.join() === 'DEL,REV') && (await p.locator('.aviso').count()) === 1);
  await p.click('[data-ped=EQ] .n'); await p.click('[data-a="eqPos:2"]');
  ok('A: EQ em Post fica no fim da linha', await S(() => TD.zona('pos').slice(-1)[0] === 'EQ'));
  ok('A: sem EQ entre amp e coluna', await S(() => TD.zona('meio').length === 0));
  await p.click('[data-a="abre:CAB"] .n');
  ok('A: coluna no palco', await p.locator('.a-st .movel').count() === 1);
  await p.click('[data-a="abre:OUT1"] .n'); await p.click('.a-som .sons-l button:nth-child(3)');
  ok('A: escolher captura do outboard 2', await S(() => TD.S.out[1].m === 2));
  await p.screenshot({ path: 't-a.png' });

  // ---------- B
  await vai('b');
  await p.click('[data-ped=COMP] .pe');
  ok('B: o pé liga', await S(() => !!TD.S.on.COMP && TD.S.sel === 'DEL'));
  await p.click('[data-ped=COMP] .s-nome');
  ok('B: o corpo abre', await S(() => TD.S.sel === 'COMP'));
  await roda('[data-ped=OCT] [data-k="OCT.0"]', -40);
  ok('B: botão na cara mexe sem abrir', await S(() => TD.val('OCT.0') > 60 && TD.S.sel === 'COMP'), await S(() => TD.val('OCT.0')));
  await p.click('.b-pes button:nth-child(3)');
  ok('B: patch 3 pelo pé', await S(() => TD.S.pa === 2 && TD.S.canal === 2 && !!TD.S.on.DEL && !TD.S.mod));
  await p.click('.gav [data-a^="somPasso"]:last-of-type').catch(() => {});
  await p.click('[data-ped=REV] .s-nome'); await p.click('.gav .visor .vn'); await p.click('.pop .pl button:nth-child(5)');
  ok('B: som pronto do Reverb pela lista', await S(() => TD.S.som.REV === 4), await S(() => TD.S.som));
  ok('B: a cara do pedal diz o som', (await p.textContent('[data-ped=REV] .s-nome span')).startsWith('Sky'));
  await p.click('.gav [data-a="sync:CHO:1"]').catch(() => {});
  await p.click('[data-ped=CHO] .s-nome'); await p.click('.gav [data-a="sync:CHO:1"]');
  ok('B: tempo do Chorus num só comando', await S(() => TD.S.sync.CHO === 1));
  await p.click('.gav [data-a="esc:DEL.11:1"]').catch(() => {});
  await p.click('[data-ped=DEL] .s-nome'); await p.click('.gav [data-a="esc:DEL.11:1"]');
  ok('B: escolha com setas (2.ª cabeça do Delay)', await S(() => TD.txt('DEL.11') === 'Dotted eighth'), await S(() => TD.txt('DEL.11')));
  await p.screenshot({ path: 't-b.png' });

  // ---------- C
  await vai('c');
  await p.click('[data-ped=COMP] .n');
  ok('C: um toque liga (gesto de hoje)', await S(() => !!TD.S.on.COMP && TD.S.sel === 'DEL'));
  await p.click('[data-ped=WAH] .abre');
  ok('C: o canto abre sem ligar', await S(() => TD.S.sel === 'WAH' && !TD.S.on.WAH));
  { const [x, y] = await centro('[data-ped=OCT] .n'); await p.mouse.move(x, y); await p.mouse.down(); await p.waitForTimeout(450); await p.mouse.up(); await p.waitForTimeout(80); }
  ok('C: segurar abre sem ligar', await S(() => TD.S.sel === 'OCT' && !TD.S.on.OCT));
  await p.click('.abas button:nth-child(2)');
  ok('C: ecrã Play along', await p.locator('.c-tocar').count() === 1);
  await p.click('.tc-ped button:nth-child(2)'); await p.click('.tc-pat button:nth-child(1)'); await p.click('.tc-bt [data-a=ab]'); await p.click('.tc-lista .pl button:nth-child(2)');
  ok('C: no Play along troca-se patch, pedal, A–B e música', await S(() => TD.S.pa === 0 && TD.S.ab && TD.S.fx === 1 && TD.S.toca));
  await p.screenshot({ path: 't-c2.png' });
  await p.click('.abas button:nth-child(3)');
  ok('C: Stage abre', await p.locator('.palco').count() === 1);
  await p.click('.pl-pat button:nth-child(3)'); await p.click('.pl-ped button:nth-child(1)'); await p.click('.pl-can button:nth-child(2)'); await p.click('.pl-tap'); await p.click('.pl-tap');
  ok('C: no palco troca-se patch, pedal e canal', await S(() => TD.S.pa === 2 && TD.S.canal === 1));
  const dAntes = await S(() => TD.val(TD.ampId(1)));
  await roda('.pl-ks .k', -40);
  ok('C: botões trancados no palco', (await S(() => TD.val(TD.ampId(1)))) === dAntes);
  await p.click('[data-a=bloqueio]'); await roda('.pl-ks .k', -40);
  ok('C: destrancar deixa mexer', (await S(() => TD.val(TD.ampId(1)))) > dAntes);
  await p.screenshot({ path: 't-c3.png' });
  await p.keyboard.press('Escape');
  ok('C: Esc sai do palco', await p.locator('.palco').count() === 0);

  // ---------- D
  await vai('d');
  await p.click('[data-ped=NAM] .sw');
  ok('D: interruptor da linha', await S(() => !!TD.S.on.NAM));
  await roda('[data-ped=DEL] [data-k="DEL.2"]', -30);
  ok('D: botão na linha', await S(() => TD.val('DEL.2') > 380), await S(() => Math.round(TD.val('DEL.2'))));
  await p.click('[data-ped=DEL] [data-a^="pop:maisD"]');
  ok('D: «More» abre', await p.locator('.pop-m').count() === 1);
  await roda('.pop-m [data-k="DEL.8"]', -30);
  ok('D: botão dentro de «More» mexe e a lista fica aberta', await S(() => TD.val('DEL.8') > 0) && await p.locator('.pop-m').count() === 1);
  await p.click('.pop-m [data-a="tg:DEL:Hold"]');
  ok('D: Hold dentro de «More»', await S(() => TD.S.tg['DEL:Hold'] === true) && await p.locator('.pop-m').count() === 1);
  await p.click('.pop-f', { position: { x: 5, y: 5 } });
  ok('D: tocar fora fecha', await p.locator('.pop').count() === 0);
  await p.click('.d-pat .p:nth-of-type(4)').catch(() => {});
  await p.click('.d-pat button.p:nth-child(5)');
  ok('D: patch pela coluna', await S(() => TD.S.pa === 3), await S(() => TD.S.pa));
  await p.click('.d-pat button.p:nth-child(6)');
  ok('D: tocar num lugar vazio guarda lá', await S(() => !!TD.S.pat[4] && TD.S.pa === 4));
  await p.screenshot({ path: 't-d.png' });

  // ---------- comum
  await p.click('[data-a=mudo]');
  ok('calar à vista', await S(() => TD.S.mudo === true));
  await p.click('[data-a="pop:afinador"]');
  ok('afinador em grande', await p.locator('.afin').count() === 1);
  await p.click('.afin');
  await p.click('[data-a=palco]');
  ok('Live mode abre o palco em A/B/D', await p.locator('.palco').count() === 1);
  await p.click('.palco [data-a=palco]');
  await p.click('[data-a="pop:opcoes"]');
  ok('Options com a atualização lá dentro', (await p.textContent('.pop')).includes('Update to'));
  await p.click('.pop-f', { position: { x: 5, y: 5 } });
  await p.click('#toca'); await p.waitForTimeout(250);
  ok('simular a tocar mexe os medidores', await S(() => parseFloat(document.querySelector('.mI').style.getPropertyValue('--n')) > 0));
  await p.click('#toca');
  await p.click('#real');
  ok('tamanho real', await S(() => TD.escala === 1));

  // ---------- navegação entre a análise e as alternativas
  const topo = sel => p.evaluate(s => Math.round(document.querySelector(s).getBoundingClientRect().top), sel);
  const fundoCab = () => p.evaluate(() => Math.round(document.querySelector('.pg-cab').getBoundingClientRect().bottom));
  await p.setViewportSize({ width: 1300, height: 800 });
  await p.goto('about:blank'); await p.goto('file://' + __dirname + '/index.html'); await p.waitForTimeout(350);
  ok('sem âncora abre na análise', await S(() => TD.S.vista === 'analise' && !document.querySelector('#pagina-analise').hidden));
  await p.click('.pino[href="#p11"]'); await p.waitForTimeout(250);
  ok('um pino leva ao achado, por baixo da barra presa', (await topo('#p11')) >= (await fundoCab()) && (await topo('#p11')) < 200, [await topo('#p11'), await fundoCab()]);
  await p.evaluate(() => document.querySelector('#p14').scrollIntoView()); await p.waitForTimeout(80);
  const ondeIa = await S(() => scrollY);
  await p.click('#p14 .chp.on'); await p.waitForTimeout(300);
  ok('o chip de um achado abre a alternativa no topo', await S(() => TD.S.vista === 'a' && scrollY === 0));
  ok('a barra das vistas fica presa', (await topo('.pg-nav')) >= 0 && (await topo('.pg-nav')) < 40);
  await p.evaluate(() => scrollTo(0, 260)); await p.waitForTimeout(80);
  const caixa = await topo('#caixa');
  await p.click('.pg-nav a[data-v=b]'); await p.waitForTimeout(300);
  ok('de A para B o programa fica no mesmo sítio do ecrã', Math.abs((await topo('#caixa')) - caixa) <= 1 && await S(() => TD.S.vista === 'b'), [caixa, await topo('#caixa')]);
  await p.click('.pg-nav a[data-v=analise]'); await p.waitForTimeout(300);
  ok('de volta à análise, a página está onde ia', Math.abs((await S(() => scrollY)) - ondeIa) <= 1, [ondeIa, await S(() => scrollY)]);
  await p.click('#p14 .chp.on'); await p.waitForTimeout(250); await p.goBack(); await p.waitForTimeout(300);
  ok('«voltar atrás» regressa à análise', await S(() => TD.S.vista === 'analise') && Math.abs((await S(() => scrollY)) - ondeIa) <= 1);
  await p.goto('about:blank'); await p.goto('file://' + __dirname + '/index.html#p11'); await p.waitForTimeout(350);
  ok('abrir já com um achado na âncora mostra a análise nesse achado', await S(() => TD.S.vista === 'analise') && (await topo('#p11')) < 200, await topo('#p11'));
  await p.goto('about:blank'); await p.goto('file://' + __dirname + '/index.html#xpto'); await p.waitForTimeout(300);
  ok('âncora desconhecida abre na análise', await S(() => TD.S.vista === 'analise'));

  // ---------- larguras pequenas
  for (const w of [760, 400]) {
    await p.setViewportSize({ width: w, height: 900 });
    for (const v of ['analise', 'c']) {
      await p.goto('file://' + __dirname + '/index.html#' + v); await p.waitForTimeout(300);
      const larg = await S(() => document.documentElement.scrollWidth);
      ok(`sem deslizar para o lado a ${w}px (${v})`, larg <= w, larg);
    }
  }
  await p.screenshot({ path: 't-m.png' });
  console.log(erros.length ? 'ERROS: ' + erros.join(' | ') : 'sem erros na consola');
  console.log(falhas ? falhas + ' FALHAS' : 'Todos os testes passaram.');
  await b.close();
})();
