// Os scripts do separador YOUTUBE (Source/PaginaYoutube.cpp) num browser a sério, com uma página que imita a do YouTube: o leitor com as
// funções dele (movie_player) e, noutra, só com o vídeo. Correr: node Testes/youtube.js build/linux/BactoneTeste
const { execFileSync } = require('child_process'), { chromium } = require('playwright');
const [ler, vol30, vol0, toca, pausa, repete, vel50, vel100] = execFileSync(process.argv[2], ['--youtube-scripts'], { encoding: 'utf8' }).trim().split('\n');
const video = `Object.defineProperty(v,'paused',{get:()=>P});v.play=()=>{P=false;return Promise.resolve()};v.pause=()=>{P=true};`;
const comApi = `<title>Blues in A - YouTube</title><div id="movie_player"><video></video></div><script>var P=true,V=100,M=true,v=document.querySelector('video');${video}
var p=document.getElementById('movie_player');p.getVolume=()=>V;p.setVolume=n=>{V=n};p.isMuted=()=>M;p.unMute=()=>{M=false};p.playVideo=()=>{P=false};p.pauseVideo=()=>{P=true};p.getVideoData=()=>({title:'Blues in A'});</script>`;
const semApi = `<title>Funk - YouTube</title><video></video><script>var P=true,v=document.querySelector('video');${video}</script>`;
let falhas = 0;
const ver = (certo, nome) => { console.log((certo ? 'OK     ' : 'FALHA  ') + nome); falhas += certo ? 0 : 1; };
(async () => {
  const b = await chromium.launch(), pag = await b.newPage();
  let html = '';
  await pag.route('**/*', r => r.fulfill({ contentType: 'text/html', body: html }));
  const abre = async (h, u) => { html = h; await pag.goto('https://www.youtube.com' + u); };
  await abre('<title>YouTube</title>', '/');
  let e = await pag.evaluate(ler);
  ver(e.ha === false && e.novo === true, 'sem vídeo: não há nada a tocar');
  await abre('<title>YouTube</title><video></video>', '/results?search_query=x');
  e = await pag.evaluate(ler);
  ver(e.ha === false, 'as pré-visualizações da pesquisa não contam');
  for (const [nome, h, u, titulo] of [['com o leitor do YouTube', comApi, '/watch?v=1', 'Blues in A'], ['só com o vídeo', semApi, '/shorts/1', 'Funk']]) {
    await abre(h, u);
    e = await pag.evaluate(ler);
    const e2 = await pag.evaluate(ler);
    ver(e.ha && e.novo && !e2.novo && !e.toca && e.titulo === titulo && e.url.endsWith(u), nome + ': o vídeo, o nome e o endereço');
    await pag.evaluate(vol30); e = await pag.evaluate(ler);
    ver(e.vol === 30, nome + ': o volume a 30 (e deixa de estar calado)');
    await pag.evaluate(vol0); e = await pag.evaluate(ler);
    ver(e.vol === 0, nome + ': o volume a 0');
    await pag.evaluate(toca); e = await pag.evaluate(ler);
    await pag.evaluate(pausa); const p2 = await pag.evaluate(ler);
    ver(e.toca && !p2.toca, nome + ': play e pausa');
    await pag.keyboard.press('F2'); e = await pag.evaluate(ler);
    const outra = await pag.evaluate(ler);
    ver(e.volta === 1 && outra.volta === 0, nome + ': a tecla F2 chega ao Tonedraw, uma vez');
  }
  // (v1.09) A repetição e a velocidade, com um som a sério (um WAV de 20 s) a tocar.
  await abre(`<title>Solo - YouTube</title><div id="movie_player"><video></video></div><script>var n=160000,x=new Uint8Array(44+n),d=new DataView(x.buffer),t=(o,s)=>{for(let i=0;i<s.length;i++)x[o+i]=s.charCodeAt(i)};
t(0,'RIFF');d.setUint32(4,36+n,true);t(8,'WAVEfmt ');d.setUint32(16,16,true);d.setUint16(20,1,true);d.setUint16(22,1,true);d.setUint32(24,8000,true);d.setUint32(28,8000,true);d.setUint16(32,1,true);d.setUint16(34,8,true);t(36,'data');d.setUint32(40,n,true);x.fill(128,44);
var v=document.querySelector('video');v.src=URL.createObjectURL(new Blob([x],{type:'audio/wav'}));</script>`, '/watch?v=solo');
  await pag.click('body').catch(() => {});
  await pag.evaluate(ler); await pag.evaluate('document.querySelector("video").muted=true');
  await pag.evaluate(toca); await pag.waitForTimeout(900);
  await pag.evaluate(repete); e = await pag.evaluate(ler);
  const a = e.a; ver(e.rep === 1 && a > 0.3, 'repetir: o 1.º toque marca o princípio');
  await pag.waitForTimeout(900); await pag.evaluate(repete); e = await pag.evaluate(ler);
  ver(e.rep === 2 && e.b > a + 0.6 && e.pos < a + 0.3, 'repetir: o 2.º marca o fim e volta ao princípio');
  // Sem perguntar nada à página: é ela que salta.
  const vai = await pag.evaluate(() => new Promise(r => { const v = document.querySelector('video'), l = []; const i = setInterval(() => { l.push(v.currentTime); if (l.length > 400) { clearInterval(i); r(l); } }, 10); }));
  const voltas = vai.filter((x, i) => i && x < vai[i - 1] - 0.3).length;
  console.log(`      de ${a.toFixed(2)} a ${e.b.toFixed(2)} s: ${voltas} voltas, o máximo ${(Math.max(...vai) - e.b).toFixed(3)} s depois do fim, o mínimo ${(Math.min(...vai) - a).toFixed(3)} s`);
  ver(voltas >= 3 && Math.max(...vai) < e.b + 0.06 && Math.min(...vai) > a - 0.05, 'repetir: fica no bocado, volta atrás de volta');
  await pag.evaluate(vel50); const p0 = await pag.evaluate(ler); await pag.waitForTimeout(400); const p1 = await pag.evaluate(ler);
  ver(p0.vel === 50 && (p1.pos >= p0.pos ? p1.pos - p0.pos < 0.32 : true), 'velocidade: a 50 %, e o tom fica (preservesPitch ' + await pag.evaluate('document.querySelector("video").preservesPitch') + ')');
  await pag.evaluate(vel100); await pag.evaluate(repete); await pag.waitForTimeout(1500); e = await pag.evaluate(ler);
  ver(e.rep === 0 && e.vel === 100 && e.pos > a + 1.1, 'repetir: o 3.º toque tira, e a track segue');
  await pag.evaluate(repete); await pag.evaluate(() => history.pushState({}, '', '/watch?v=outro')); e = await pag.evaluate(ler);
  ver(e.rep === 0, 'repetir: noutro vídeo não fica nada marcado');
  await pag.evaluate(() => document.getElementById('movie_player').classList.add('ad-showing')); await pag.evaluate(repete); await pag.evaluate(vel50); e = await pag.evaluate(ler);
  ver(e.anuncio && e.rep === 0 && e.vel === 100, 'num anúncio não se marca nem se abranda');
  await b.close();
  console.log(falhas ? falhas + ' falharam.' : 'Tudo certo.');
  process.exit(falhas ? 1 : 0);
})();
