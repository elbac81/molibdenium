# O vídeo do site («See how it works in 90 seconds»)

Um vídeo sem som, com anotações, feito de capturas verdadeiras do programa. Não vai para o site: daqui só saem os ficheiros
`../site/assets/tour.mp4`, `tour.webm` e `tour-capa.webp`.

1. As capturas (1600 × 900, em inglês), nesta pasta, com o `BactoneTeste` (ver o CLAUDE.md, «Capturas para o site»):
   `rig`, `menuamp` (`--menu-amp`), `ligados` (`--ligados`), `semum` (`--tira OCTAVER`), `juntar` (`--tira OCTAVER --juntar 0 PHASER`), `afinador` (`--afinador`),
   `youtube` (`--youtube-falso x`), `faixas` (`--faixas`), `looper` (`--looper`), `live` (`--live`), `synth`, `arp` e `phaser` (`--ligados --param … --abre SINTETIZADOR|ARPEJO|PHASER`); todas com
   `--estilo pedaleira --lingua en --maquete --nam-exemplos --outboard --niveis -9 -8 --ambiente grafite` e, menos a do YouTube,
   `--youtube-falso rig`.
2. `video.html` tem as cenas (`CENAS`: duração, captura, zona a aproximar, destaques com legenda, título e texto) e desenha o
   fotograma de qualquer instante com `window.cena(t)`. As posições estão em píxeis da captura; o `--mapa ficheiro.json` dá as dos
   pedais, da gaveta e dos separadores.
3. `node grava.js` (Playwright + ffmpeg) grava `mestre.mp4` a 25 fotogramas por segundo; em três ao mesmo tempo é mais rápido (`node grava.js 0 3`, `1 3`, `2 3`, e
   depois `ffmpeg -f concat`). Depois:
   `ffmpeg -i mestre.mp4 -c:v libx264 -preset slow -crf 25 -pix_fmt yuv420p -movflags +faststart -an tour.mp4` e
   `ffmpeg -i mestre.mp4 -vf scale=1280:720 -c:v libvpx-vp9 -crf 36 -b:v 0 -an tour.webm`.
