# Interface nova: simulador, análise crítica, quatro alternativas e a base escolhida (dezembro de 2026)

Pedido do utilizador (30 e 31/12/2026): decidir primeiro o ecrã num simulador sem som e só depois passar
ao programa. **Nada disto está no programa.** O que ele já escolheu e o que falta decidir está no
`ESTADO.md` («Interface nova»).

## O que há aqui

- `simulador/index.html`: o ecrã com as escolhas dele (ordem do som, mini head por canal, coluna a condizer,
  cabeçalho inteiro, gaveta mais baixa e arrumada). Artifact: https://claude.ai/artifact/SUmQLNYinphtHPprQ3FwvV
- `alternativas/`: a análise crítica do ecrã de hoje (1.27) e quatro alternativas que se experimentam.
  Artifact: https://claude.ai/artifact/YMLDCqr46EZijSRphEwSu3
- `base/`: **a base escolhida a 31/12/2026, a B · Pedaleira**, como simulador de trabalho. É daqui que se continua.
  Artifact: https://claude.ai/artifact/3t8nBHk5BUG2Pu2QopchZi

Os artifacts são privados da conta que os fez; estas cópias servem para continuar a partir de outra conta.
Abrem-se num browser, como ficheiro (as letras vêm do Google Fonts). Na cópia do simulador, os nomes de
modelos que vinham da captura do utilizador foram trocados por nomes neutros.

## A análise em resumo

Tirada do código da 1.27, de capturas do `BactoneTeste` e de manuais e análises de outros modeladores.
As provas e as fontes estão na página (`alternativas/js/analise.js`).

O som:
1. A fila «In the loop» junta três sítios diferentes do som: o EQ (de origem entre o amp e a coluna), os outros
   (depois da coluna, do outboard e do Master) e o Delay e o Reverb (sempre no fim, por esta ordem).
2. O ecrã lê-se do amp para os pedais; o som vai dos pedais para o amp.
3. Há quatro maneiras de dizer onde um pedal está (fila, pílulas do EQ, botão do Arpeggiator, «Position» do Synth).

O trabalho:
4. Seis funções só aparecem a carregar e esperar, com três tempos diferentes (0,35 s, 0,6 s e 1 s).
5. Ligar e abrir disputam o mesmo toque.
6. Trocar um pedal são três passos e pede um lugar vago.
7. Há dois sistemas de memórias: os patches à vista e os presets por trás (as setas, o Ctrl+S, o Program Change
   e o nome no Live mode ainda falam com os presets).
8. O ganho de entrada, o Tight, «Loop antes da coluna» e «Botões por canal» ficaram sem porta no ecrã (estavam
   no AJUSTAR do amp, que saiu na v0.81).
9. O Live mode é o mesmo ecrã pintado de preto (gaveta trancada, nomes dos patches com letras de 13 px).
10. Abrir uma música tapa o rig.

Os pedais:
11. Dezassete gavetas, cinco maneiras de escolher um som pronto.
12. A mesma grelha azul quer dizer modo, som pronto ou divisão do tempo, conforme o pedal.
13. Os botões começam num sítio diferente em cada pedal.
14. Treze escolhas estão desenhadas como botões rotativos.
15. Os mosaicos são grandes e dizem pouco; a gaveta é pequena e diz muito.

O aspeto:
16. O botão azul da atualização é o que mais chama a atenção no rodapé.
17. Os alvos mais pequenos são os que se usam a tocar (Tap 36 × 26 px, A–B 38 × 25); a janela só encolhe.
18. Os atalhos do teclado existem, mas a letra de cada pedal nunca é desenhada.

## As quatro alternativas

- **A · Foco**: uma linha com o rig todo pela ordem do som; por baixo, uma coisa de cada vez, em grande.
- **B · Pedaleira**: o rig desenhado; cada pedal com os três botões principais na cara e o pé para ligar.
- **C · Três ecrãs**: o desenho que ele escolheu, em Sound, Play along (música e rig juntos) e Stage.
- **D · Rack**: tudo à vista em linhas, de cima para baixo; os patches numa coluna.

Comum às quatro: a mesma arrumação em todas as gavetas (som pronto num visor, modo numa barra, tempo num
comando, quatro botões principais, o resto em grupos), cada pedal desenhado onde soa, «Swap» no próprio pedal,
botões à vista para calar, afinador em grande e metrónomo, e um palco novo no lugar do Live mode.

**Recomendação dada ao utilizador**: primeiro o que é comum às quatro; a C como estrutura; dentro do ecrã Sound,
a A (ou o Sound da C, se ele quiser o amp sempre inteiro); a B para depois; a D só para a janela pequena do plugin.
**Ele escolheu a B como base** (31/12/2026).

## A base: a Pedaleira (`base/`)

A B como ele a viu, mais o que lhe faltava face à análise:

- **Ajustes do amp**: o botão ao lado da lista de modelos abre Input, Tight, o noise gate, «Loop before the cabinet» e
  «Knobs per channel» (achado 8). Ligar o «Loop before the cabinet» passa os pedais do loop para «Amp loop» na tábua
  (a ordem é a do `PluginProcessor`: amp, EQ em Loop, cadeia do loop, coluna; o Delay e o Reverb ficam sempre no fim).
- **«Outboard gear»** escrito na vertical, como «In front» e «After» (pedido dele no primeiro simulador).
- Os pedais de origem são os do programa (Compressor, Octaver, Overdrive e NAM Pedal em frente).

Três escolhas por fazer, como interruptores na página (com «Copiar escolhas»):

1. **Caras dos pedais**: lisas (as da B) ou desenhadas. As desenhadas são os 9 pedais que o programa guarda desde a v0.49
   (`Source/Pedais/pedal_*.jpg`, posições de `Source/PedaisDesenho.h`; o `PedalDesenhado` está compilado e fora do ecrã
   desde a v0.67). Os outros 8 levam uma cara simples em alumínio escuro. `js/arte.js` foi tirado de `PedaisDesenho.h`
   por um script; as imagens são as do programa a 340 px de largura.
2. **Tocar com música**: separador «Play along», em que a música fica no lugar do amp e a tábua, a gaveta e os patches
   não saem do sítio (achado 10), ou como hoje.
3. **Patches**: fila de pés (a B) ou mosaicos (o que ele tinha preferido na primeira ronda).

Em aberto: os três amps; as caras dos 8 pedais sem desenho; se as desenhadas ficam com cor ou passam a alumínio escuro
(anotação dele de 10/12); as memórias (achado 7) e os atalhos à vista (achado 18).

## Refazer e testar

- Capturas do programa (Linux): ver o `CLAUDE.md`, secção «Testes em Linux»; as desta análise saíram com
  `BactoneTeste --captura f.png 1600 940 --maquete --nam-exemplos --lingua en --niveis -9 -8 --outboard --abre PEDAL`
  (e `--live`, `--juntar 1 PHASER`, `--lista-nam`, `--abre COLUNA`).
- Testes da base (precisam do Playwright com o Chromium): dentro de `base/`, `node teste.js` (64 verificações: as escolhas,
  os ajustes do amp, as caras desenhadas, o Play along, os patches e a página; a última linha é «Todos os testes passaram.») e
  `node macaco.js` (todos os botões nas 12 combinações das escolhas e os 17 pedais com as duas caras).
- Testes das alternativas: dentro de `alternativas/`,
  `node teste.js` (67 verificações, com a navegação entre a análise e as alternativas; a última linha é
  «Todos os testes passaram.») e `node macaco.js` (carrega em todos os botões e abre os 17 pedais em cada
  alternativa).
- A página é servida dentro de uma moldura do claude.ai: o que se guarda no browser pode falhar (está tudo em
  `try`), o ecrã inteiro pode estar vedado (o botão esconde-se) e só passam âncoras simples (`#a`, `#p11`).
- O código: `js/dados.js` (pedais, modos e sons prontos, com os nomes do programa), `js/nucleo.js` (estado,
  cadeia do som, gestos), `js/pecas.js` (peças comuns), `js/alt-*.js` (uma alternativa cada) e `js/analise.js`.
  A base usa as mesmas peças (cópias iguais, menos a chave do que se guarda no browser) e junta `js/pedaleira.js`
  (o ecrã), `js/arte.js` (as caras desenhadas) e `js/pagina.js` (a página e as escolhas).
