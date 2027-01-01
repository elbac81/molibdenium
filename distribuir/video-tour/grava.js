// node grava.js [parte de quantas]: cada parte grava parte-N.mp4; sem argumentos, tudo num só (mestre.mp4).
const { chromium } = require('playwright'); const { spawn } = require('child_process');
(async () => { const FPS = 25; const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1920, height: 1080 } });
  await p.goto('file://' + __dirname + '/video.html'); await p.waitForTimeout(800);
  const total = await p.evaluate(() => window.TOTAL); const n = Math.round(total * FPS); const [parte, quantas] = process.argv.length > 3 ? [+process.argv[2], +process.argv[3]] : [0, 1]; const de = Math.floor(n * parte / quantas), ate = Math.floor(n * (parte + 1) / quantas);
  const ff = spawn('ffmpeg', ['-y', '-loglevel', 'error', '-f', 'image2pipe', '-framerate', String(FPS), '-c:v', 'mjpeg', '-i', '-', '-c:v', 'libx264', '-preset', 'slow', '-crf', '16', '-pix_fmt', 'yuv420p', quantas > 1 ? `parte-${parte}.mp4` : 'mestre.mp4'], { stdio: ['pipe', 'inherit', 'inherit'] });
  for (let i = de; i < ate; ++i) { await p.evaluate(t => window.cena(t), i / FPS); const buf = await p.screenshot({ type: 'jpeg', quality: 95 });
    if (!ff.stdin.write(buf)) await new Promise(r => ff.stdin.once('drain', r)); if (i % 250 === 0) console.log(i, '/', n); }
  ff.stdin.end(); await new Promise(r => ff.on('close', r)); await b.close(); console.log('feito', n); })();
