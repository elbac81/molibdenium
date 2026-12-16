// Converte uma maquete (HTML + CSS por classes) numa moldura .dc.html da tela de design:
// estilos todos em style="…", variáveis resolvidas, pseudo-elementos como elementos,
// letras pelo Google Fonts (as mesmas famílias dos pacotes @fontsource).
// Uso: node tela.js <maquete.html> <saida.dc.html> <prefixo dos ids> <título>
// Ao lado da pasta de saída fica ver/<nome>.html, para conferir no browser sem o motor da tela.
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const FAM = { Plex: 'IBM Plex Mono', JBM: 'JetBrains Mono', SG: 'Space Grotesk', DMM: 'DM Mono', AN: 'Archivo Narrow', BarlowC: 'Barlow Condensed' };

function naPagina(pfx) {
  const ESTADO = /:(hover|focus|active|visited|focus-visible|focus-within|disabled|checked)/;
  const partir = (s, sep) => {            // parte no separador, fora de parênteses e aspas
    const r = []; let n = 0, q = '', a = '';
    for (const c of s) {
      if (q) { a += c; if (c === q) q = ''; continue; }
      if (c === '"' || c === "'") { q = c; a += c; continue; }
      if (c === '(') n++; if (c === ')') n--;
      if (c === sep && n === 0) { r.push(a); a = ''; } else a += c;
    }
    if (a.trim()) r.push(a);
    return r.map(x => x.trim()).filter(Boolean);
  };
  const decls = (txt) => partir(txt, ';').map(d => {
    const i = d.indexOf(':'); return [d.slice(0, i).trim(), d.slice(i + 1).trim()];
  }).filter(d => d[0]);
  const peso = (sel) => {
    const s = sel.replace(/::?(before|after)/g, '');
    const a = (s.match(/#[\w-]+/g) || []).length;
    const b = (s.match(/\.[\w-]+|\[[^\]]*\]|:(?!not\b|where\b|is\b)[\w-]+(\([^)]*\))?/g) || []).length;
    const c = (s.replace(/#[\w-]+|\.[\w-]+|\[[^\]]*\]|:[\w-]+(\([^)]*\))?/g, ' ').match(/(^|[\s>+~])[a-zA-Z][\w-]*/g) || []).length;
    return a * 10000 + b * 100 + c;
  };
  const normais = new Map(), pseudos = new Map(), raiz = [], basicos = [], avisos = [];
  let ordem = 0;
  for (const folha of document.styleSheets) for (const r of folha.cssRules) {
    if (r.type !== CSSRule.STYLE_RULE) { if (r.type !== CSSRule.FONT_FACE_RULE) avisos.push('regra ignorada: ' + r.cssText.slice(0, 60)); continue; }
    const d = decls(r.style.cssText);
    for (const sel of partir(r.selectorText, ',')) {
      ordem++;
      if (sel === ':root') continue;
      if (sel === '*' || sel === 'svg') { basicos.push(sel + '{' + r.style.cssText + '}'); continue; }
      if (sel === 'html' || sel === 'body') { raiz.push(...d); continue; }
      if (ESTADO.test(sel)) continue;
      const m = sel.match(/::?(before|after)$/);
      const base = m ? sel.slice(0, m.index) : sel;
      let els;
      try { els = document.body.querySelectorAll(base); } catch (e) { avisos.push('seletor: ' + sel); continue; }
      for (const el of els) {
        const alvo = m ? pseudos : normais;
        const k = m ? el : el;
        if (!alvo.has(k)) alvo.set(k, m ? { before: [], after: [] } : []);
        const reg = { p: peso(sel), o: ordem, d };
        if (m) alvo.get(k)[m[1]].push(reg); else alvo.get(k).push(reg);
      }
    }
  }
  const juntar = (regs, proprio) => {       // cascata: peso, depois ordem; o style do elemento por último
    regs.sort((a, b) => a.p - b.p || a.o - b.o);
    const todas = []; for (const r of regs) todas.push(...r.d);
    todas.push(...proprio);
    const visto = new Set(), fim = [];
    for (let i = todas.length - 1; i >= 0; i--) { if (!visto.has(todas[i][0])) { visto.add(todas[i][0]); fim.unshift(todas[i]); } }
    return fim;
  };
  const resolver = (el, v) => {
    for (let i = 0; i < 6 && v.includes('var('); i++) {
      v = v.replace(/var\(\s*(--[\w-]+)\s*(?:,([^()]*(?:\([^()]*\)[^()]*)*))?\)/g, (_, n, alt) => {
        const x = getComputedStyle(el).getPropertyValue(n).trim();
        if (x) return x; if (alt !== undefined) return alt.trim(); avisos.push('variável sem valor: ' + n); return '';
      });
    }
    return v;
  };
  const texto = (el, lista) => {            // resolve as variáveis ANTES de se mexer em qualquer style
    const fim = [];
    for (let [p, v] of lista) {
      if (p.startsWith('--')) continue;
      v = resolver(el, v).replace(/url\("([^"]*)"\)/g, 'url($1)').replace(/"/g, "'");
      if (v.trim()) fim.push(p + ':' + v);
    }
    return fim.join(';');
  };
  const por = (el, t) => { if (t) el.setAttribute('style', t); else el.removeAttribute('style'); };
  // 1) valores finais dos elementos normais (lidos antes de mexer no documento)
  const planos = [];
  for (const el of document.body.querySelectorAll('*')) {
    const proprio = decls(el.getAttribute('style') || '');
    const regs = normais.get(el) || [];
    if (!regs.length && !proprio.length) continue;
    planos.push([el, texto(el, juntar(regs, proprio))]);
  }
  // 2) pseudo-elementos passam a elementos a sério
  const novos = [];
  for (const [el, pp] of pseudos) for (const qual of ['before', 'after']) {
    if (!pp[qual].length) continue;
    const lista = juntar(pp[qual], []);
    const cont = lista.find(d => d[0] === 'content');
    if (!cont || cont[1] === 'none' || cont[1] === 'normal') continue;
    if (lista.some(d => d[0] === 'display' && d[1] === 'none')) continue;
    let texto_ = '';
    for (const t of cont[1].match(/"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|attr\([^)]*\)/g) || []) {
      if (t.startsWith('attr(')) texto_ += el.getAttribute(t.slice(5, -1).trim()) || '';
      else texto_ += t.slice(1, -1).replace(/\\([0-9a-fA-F]{1,6}) ?/g, (_, h) => String.fromCodePoint(parseInt(h, 16))).replace(/\\(.)/g, '$1');
    }
    novos.push([el, qual, texto(el, lista.filter(d => d[0] !== 'content')), texto_]);
  }
  for (const [el, t] of planos) por(el, t);
  for (const [el, qual, t, txt] of novos) {
    const s = document.createElement('span');
    s.textContent = txt;
    if (qual === 'before') el.insertBefore(s, el.firstChild); else el.appendChild(s);
    por(s, t);
  }
  // 3) raiz: o que era do body
  const estiloRaiz = juntar([], raiz).filter(d => !d[0].startsWith('--')).map(([p, v]) => p + ':' + resolver(document.body, v).replace(/"/g, "'"));
  // 4) limpar: classes, atributos de apoio, ids com prefixo
  const ids = new Set([...document.body.querySelectorAll('[id]')].map(e => e.id));
  for (const el of document.body.querySelectorAll('*')) {
    el.removeAttribute('class'); el.removeAttribute('data-t');
    if (el.id) el.id = pfx + el.id;
    for (const a of [...el.attributes]) {
      let v = a.value;
      v = v.replace(/url\(#([\w-]+)\)/g, (m, i) => ids.has(i) ? 'url(#' + pfx + i + ')' : m);
      if ((a.name === 'href' || a.name === 'xlink:href') && v[0] === '#' && ids.has(v.slice(1))) v = '#' + pfx + v.slice(1);
      if (v !== a.value) el.setAttribute(a.name, v);
    }
  }
  for (const el of document.body.querySelectorAll('script,style,link')) el.remove();
  return { raiz: estiloRaiz.join(';'), dentro: document.body.innerHTML, basicos, avisos, n: document.body.querySelectorAll('*').length };
}

function letras(html) {                      // nomes das letras das maquetes → nomes do Google Fonts
  const usadas = new Set();
  html = html.replace(/(font(?:-family)?\s*:)([^;"]*)/g, (m, p, v) => {
    v = v.replace(/'?\b(Plex|JBM|SG|DMM|AN|BarlowC)\b'?/g, (_, n) => "'" + FAM[n] + "'");
    for (const f of ['IBM Plex Mono', 'JetBrains Mono', 'Space Grotesk', 'DM Mono', 'Archivo Narrow', 'Barlow Condensed', 'Inter', 'Rajdhani', 'Oswald', 'Archivo', 'Barlow']) {
      if (new RegExp("(^|[\\s,'])" + f + "($|[\\s,'])").test(v)) usadas.add(f);
    }
    return p + v;
  });
  return { html, usadas };
}

(async () => {
  const [, , origem, saida, pfx, titulo] = process.argv;
  const b = await chromium.launch();
  const pg = await b.newPage({ viewport: { width: 1600, height: 940 } });
  await pg.goto('file://' + path.resolve(origem));
  await pg.evaluate(() => document.fonts.ready);
  // pesos de cada letra, lidos dos @font-face da maquete
  const pesos = await pg.evaluate(() => {
    const r = {};
    for (const f of document.styleSheets) for (const x of f.cssRules) if (x.type === CSSRule.FONT_FACE_RULE) {
      const n = x.style.getPropertyValue('font-family').replace(/["']/g, '').trim();
      (r[n] = r[n] || new Set()).add(+x.style.getPropertyValue('font-weight') || 400);
    }
    return Object.fromEntries(Object.entries(r).map(([k, v]) => [k, [...v].sort((a, b) => a - b)]));
  });
  const r = await pg.evaluate(naPagina, pfx);
  await b.close();
  let { html, usadas } = letras('<div style="' + r.raiz + '">\n' + r.dentro + '\n</div>');
  const fams = [];
  for (const [n, ps] of Object.entries(pesos)) {
    const real = FAM[n] || n;
    if (!usadas.has(real)) { console.error('  letra carregada mas não usada: ' + real); continue; }
    fams.push('family=' + real.replace(/ /g, '+') + ':wght@' + ps.join(';'));
  }
  for (const u of usadas) if (!Object.keys(pesos).some(n => (FAM[n] || n) === u)) console.error('  ATENÇÃO: letra usada sem pesos: ' + u);
  const url = 'https://fonts.googleapis.com/css2?' + fams.join('&') + '&display=swap';
  const basicos = ['body{margin:0}', ...r.basicos].join('\n');
  const dc = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>${titulo}</title>
<script src="./support.js"></script>
</head>
<body>
<x-dc>
<helmet>
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="${url.replace(/&/g, '&amp;')}" rel="stylesheet">
<style>
${basicos}
</style>
</helmet>
${html}
</x-dc>
<script type="text/x-dc" data-dc-script data-props='{"$preview":{"width":1600,"height":940}}'>
class Component extends DCLogic {
renderVals() {
return {};
}
}
</script>
</body>
</html>
`;
  fs.writeFileSync(saida, dc);
  // versão para ver no browser, sem o motor da tela
  const ver = dc.replace('<script src="./support.js"></script>', '').replace('<x-dc>', '').replace('</x-dc>', '').replace('<helmet>', '').replace('</helmet>', '').replace(/<script type="text\/x-dc"[\s\S]*?<\/script>/, '');
  const pastaVer = path.join(path.dirname(path.resolve(saida)), '..', 'ver');
  fs.mkdirSync(pastaVer, { recursive: true });
  fs.writeFileSync(path.join(pastaVer, path.basename(saida).replace('.dc.html', '.html')), ver);
  const mau = [];
  if (dc.includes('{{')) mau.push('tem {{');
  if (/&quot;/.test(html)) mau.push('tem &quot; (' + (html.match(/&quot;/g) || []).length + ')');
  if (/var\(/.test(html)) mau.push('ficou var(');
  if (/class=/.test(html)) mau.push('ficou class=');
  console.log(path.basename(saida), Math.round(dc.length / 1024) + ' KB', r.n + ' elementos', url.length < 300 ? url : '', mau.join(' | '), [...new Set(r.avisos)].join(' | '));
})();
