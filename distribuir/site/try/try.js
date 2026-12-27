// tonedraw.com/try — «Try the interface». As imagens são capturas do programa verdadeiro (distribuir/try/gerar.py):
// a base, um recorte de cada pedal (ligado ou não, aberto ou não), a gaveta do pedal aberto, o amp de cada canal, e
// dois ecrãs inteiros (BACKING TRACKS e juntar um pedal). O dados.json diz onde está cada coisa em que se toca.
// Como no programa: um toque num pedal liga-o ou desliga-o; segurar abre os botões dele em baixo.
(function () {
  'use strict';
  var palco = document.getElementById('palco'), dica = document.getElementById('dica');
  var SEGURAR = 550;   // ms (no programa é 1 s; aqui mais curto, que ninguém leu as instruções)
  var d, estado = { ecra: 'rig', canal: 1, aberto: 'DELAY', on: {}, juntar: 'PHASER' };
  var camadas = { pedais: {}, zonas: {} };
  var som = null;   // o leitor (só depois de carregar no Play)

  function pct(r) { return 'left:' + (r[0] / d.w * 100) + '%;top:' + (r[1] / d.h * 100) + '%;width:' + (r[2] / d.w * 100) + '%;height:' + (r[3] / d.h * 100) + '%'; }
  function imagem(r, classe) { var i = document.createElement('img'); i.alt = ''; i.draggable = false; if (classe) i.className = classe; if (r) i.style.cssText = pct(r); palco.appendChild(i); return i; }
  function zona(r, nome, toque) {
    var b = document.createElement('button'); b.type = 'button'; b.className = 'try-zona'; b.style.cssText = pct(r); b.setAttribute('aria-label', nome); b.textContent = nome;
    if (toque) b.addEventListener('click', toque);
    palco.appendChild(b); return b;
  }
  function pedal(id) { for (var i = 0; i < d.pedais.length; i++) if (d.pedais[i].id === id) return d.pedais[i]; return null; }
  function diz(texto) { dica.textContent = texto; }

  function desenha() {
    var rig = estado.ecra === 'rig';
    camadas.inteira.hidden = rig;
    if (!rig) camadas.inteira.src = estado.ecra === 'faixas' ? 'img/faixas.webp' : 'img/juntar-' + d.juntar.imagens[estado.juntar] + '.webp';
    camadas.canal.src = 'img/canal-' + estado.canal + '.webp';
    d.pedais.forEach(function (p) {
      var ligado = estado.on[p.id] ? 1 : 0, aberto = estado.aberto === p.id;
      camadas.pedais[p.id].src = 'img/p-' + p.chave + '-' + ligado + (aberto ? '-aberto' : '') + '.webp';
      camadas.zonas[p.id].setAttribute('aria-label', p.nome + ', ' + (ligado ? 'on' : 'off') + '. Tap to turn it ' + (ligado ? 'off' : 'on') + ', hold to open its knobs.');
      camadas.zonas[p.id].setAttribute('aria-pressed', ligado ? 'true' : 'false');
    });
    var a = pedal(estado.aberto);
    camadas.gaveta.src = 'img/g-' + a.chave + '-' + (estado.on[a.id] ? 1 : 0) + '.webp';
    if (a.ligar.length) camadas.ligar.style.cssText = pct(a.ligar);
    // As zonas de cada ecrã.
    Array.prototype.forEach.call(palco.querySelectorAll('.try-zona'), function (z) { z.hidden = (z.dataset.ecra || 'rig') !== estado.ecra && z.dataset.ecra !== 'todos'; });
    if (som) som.acerta();
  }

  // --- O som: a mesma frase de guitarra gravada pelo programa em cada combinação de canal e de pedais (som/c<canal>-<pedais>.mp3).
  // Toca-se a do estado em que o ecrã está; ao mudar, a nova entra no mesmo ponto da frase, com uma passagem curta.
  function Som(info) {
    var Ctx = window.AudioContext || window.webkitAudioContext, ctx = null, guardados = {}, atual = null, t0 = 0, pedido = 0, ligado = false;
    var botao = document.getElementById('som'), dizSom = document.getElementById('som-diz');
    function chave() { return 'c' + estado.canal + '-' + info.pedais.map(function (id) { return estado.on[id] ? 1 : 0; }).join(''); }
    function busca(k) {
      if (!guardados[k]) guardados[k] = fetch('som/' + k + '.mp3').then(function (r) { if (!r.ok) throw new Error(r.status); return r.arrayBuffer(); })
        .then(function (b) { return new Promise(function (ok, mal) { ctx.decodeAudioData(b, ok, mal); }); });
      guardados[k].catch(function () { delete guardados[k]; });
      return guardados[k];
    }
    function cala(no, quando) { if (!no) return; no.g.gain.setValueAtTime(no.g.gain.value, quando); no.g.gain.linearRampToValueAtTime(0, quando + 0.05); no.s.stop(quando + 0.08); }
    this.acerta = function () {
      if (!ligado) return;
      var k = chave(), meu = ++pedido;
      if (atual && atual.k === k) return;
      busca(k).then(function (buf) {
        if (meu !== pedido || !ligado) return;
        var agora = ctx.currentTime + 0.03, volta = Math.min(info.volta, buf.duration);
        if (!atual) t0 = agora;
        var s = ctx.createBufferSource(), g = ctx.createGain();
        s.buffer = buf; s.loop = true; s.loopStart = 0; s.loopEnd = volta;
        s.connect(g); g.connect(ctx.destination);
        g.gain.setValueAtTime(0, agora); g.gain.linearRampToValueAtTime(1, agora + 0.05);
        s.start(agora, ((agora - t0) % volta + volta) % volta);
        cala(atual, agora);
        atual = { s: s, g: g, k: k };
      }).catch(function () { dizSom.textContent = 'The sound could not load. Check your connection and press Play again.'; });
    };
    this.eCalado = function (id) { return info.pedais.indexOf(id) < 0; };
    this.ligado = function () { return ligado; };
    this.muda = function () {
      if (!Ctx) { dizSom.textContent = 'This browser cannot play the sound.'; return; }
      ligado = !ligado;
      botao.setAttribute('aria-pressed', ligado ? 'true' : 'false');
      botao.textContent = ligado ? 'Stop' : 'Play the guitar';
      if (ligado) {
        ctx = ctx || new Ctx();
        if (ctx.state === 'suspended') ctx.resume();
        dizSom.textContent = 'Now turn pedals on and off, or change channel. Octaver, Overdrive, Chorus, Tremolo, Delay and Reverb change the sound.';
        this.acerta();
      } else {
        pedido++;
        cala(atual, ctx.currentTime); atual = null;
        dizSom.textContent = 'Recorded with Tonedraw itself: every sound here is the real thing.';
      }
    };
    var eu = this;
    botao.addEventListener('click', function () { eu.muda(); });
  }

  function liga(id) {
    estado.on[id] = !estado.on[id];
    var p = pedal(id);
    diz(p.nome + ' is ' + (estado.on[id] ? 'on' : 'off') + (som && som.ligado() && som.eCalado(id) ? '. This one is not in the sound demo: you hear it in the app.' : '. Hold it to open its knobs.'));
    desenha();
  }
  function abre(id) {
    estado.aberto = id;
    diz(pedal(id).nome + ': these are its knobs. In the app you drag them up and down.');
    desenha();
  }

  // Um toque liga ou desliga; segurar abre (o rato e o dedo pela mesma via; o teclado: Enter liga, a seta para baixo abre).
  function zonaDePedal(p) {
    var z = zona(p.zona, p.nome), relogio = null, abriu = false, x0 = 0, y0 = 0;
    function larga() { clearTimeout(relogio); relogio = null; z.classList.remove('a-carregar'); }
    z.addEventListener('pointerdown', function (e) {
      if (e.button) return;
      abriu = false; x0 = e.clientX; y0 = e.clientY;
      z.classList.add('a-carregar');
      relogio = setTimeout(function () { abriu = true; larga(); abre(p.id); }, SEGURAR);
    });
    z.addEventListener('pointermove', function (e) { if (relogio && (Math.abs(e.clientX - x0) > 10 || Math.abs(e.clientY - y0) > 10)) { larga(); abriu = true; } });
    z.addEventListener('pointerup', larga);
    z.addEventListener('pointercancel', function () { larga(); abriu = true; });
    z.addEventListener('pointerleave', larga);
    z.addEventListener('click', function (e) { if (abriu && e.detail) { abriu = false; return; } liga(p.id); });
    z.addEventListener('keydown', function (e) { if (e.key === 'ArrowDown') { e.preventDefault(); abre(p.id); } });
    z.addEventListener('contextmenu', function (e) { e.preventDefault(); });
    return z;
  }

  function monta() {
    camadas.canal = imagem(d.faixaCanal);
    d.pedais.forEach(function (p) { estado.on[p.id] = p.ligado; camadas.pedais[p.id] = imagem(p.zona); });
    camadas.gaveta = imagem(d.gaveta);
    camadas.inteira = imagem(null, 'inteira');
    // O Palco.
    d.pedais.forEach(function (p) { camadas.zonas[p.id] = zonaDePedal(p); });
    ['Clean', 'Crunch', 'Lead'].forEach(function (nome, c) {
      zona(d.canais[c], nome + ' channel', function () { estado.canal = c; diz(nome + ' channel: its own amp model, cabinet and knobs.'); desenha(); });
    });
    camadas.ligar = zona([0, 0, 1, 1], 'Turn the open pedal on or off', function () { liga(estado.aberto); });
    zona(d.mais, 'Add a pedal', function () { estado.ecra = 'juntar'; diz('Every pedal, with what it does. Tap one to read about it.'); desenha(); });
    zona(d.abaFaixas, 'Backing Tracks tab', function () { estado.ecra = 'faixas'; diz('Backing Tracks: your own songs under the guitar, with A-B loop and slower speeds.'); desenha(); }).dataset.ecra = 'todos';
    zona(d.abaRig, 'Rig tab', function () { estado.ecra = 'rig'; diz('Tap a pedal to turn it on or off. Hold it to open its knobs.'); desenha(); }).dataset.ecra = 'todos';
    if (d.abaYoutube.length) zona(d.abaYoutube, 'YouTube tab', function () { diz('In the app, this tab opens YouTube to play along with any video.'); }).dataset.ecra = 'todos';
    // O ecrã de juntar um pedal.
    Object.keys(d.juntar.itens).forEach(function (id) {
      zona(d.juntar.itens[id], id.charAt(0) + id.slice(1).toLowerCase(), function () { estado.juntar = id; desenha(); }).dataset.ecra = 'juntar';
    });
    if (d.juntar.fechar.length) zona(d.juntar.fechar, 'Close', function () { estado.ecra = 'rig'; desenha(); }).dataset.ecra = 'juntar';
    desenha();
    // O resto das imagens vai-se buscando com calma, para os toques serem imediatos.
    var fila = [];
    d.pedais.forEach(function (p) { [0, 1].forEach(function (v) { fila.push('p-' + p.chave + '-' + v, 'p-' + p.chave + '-' + v + '-aberto', 'g-' + p.chave + '-' + v); }); });
    fila.push('canal-0', 'canal-2', 'faixas', 'juntar-' + d.juntar.imagens.PHASER);
    (function seguinte() { if (!fila.length) return; var i = new Image(); i.onload = i.onerror = function () { setTimeout(seguinte, 30); }; i.src = 'img/' + fila.shift() + '.webp'; })();
  }

  fetch('dados.json?v=2').then(function (r) { return r.json(); }).then(function (dados) { d = dados; monta(); return fetch('som/som.json?v=2'); })
    .then(function (r) { if (!r.ok) throw new Error('sem som'); return r.json(); })
    .then(function (info) {
      // Só há botão de tocar se os sons estiverem no site.
      som = new Som(info);
      document.getElementById('zona-som').hidden = false;
      document.getElementById('com-som').hidden = false; document.getElementById('com-som-2').hidden = false; document.getElementById('sem-som').hidden = true;
    })
    .catch(function () { if (!d) diz('The demo could not load. Reload the page to try again.'); });
})();
