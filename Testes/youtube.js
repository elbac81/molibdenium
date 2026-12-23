// Os scripts do separador YOUTUBE (Source/PaginaYoutube.cpp) num browser a sério, com uma página que imita a do YouTube: o leitor com as
// funções dele (movie_player) e, noutra, só com o vídeo. Correr: node Testes/youtube.js build/linux/BactoneTeste
const { execFileSync } = require('child_process'), { chromium } = require('playwright');
const [ler, vol30, vol0, toca, pausa] = execFileSync(process.argv[2], ['--youtube-scripts'], { encoding: 'utf8' }).trim().split('\n');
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
  await b.close();
  console.log(falhas ? falhas + ' falharam.' : 'Tudo certo.');
  process.exit(falhas ? 1 : 0);
})();
