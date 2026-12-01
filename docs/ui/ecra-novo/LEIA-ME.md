# Tonedraw — ecrã principal novo (especificação)

Decidido pelo Filipe numa sessão de desenho a 01/12/2026, sobre a v0.34.
A simulação viva (clicável) está em https://claude.ai/artifact/NqKboa6BPZEXsHjCbBUGSg
(quadro «Ecrã inicial – amp + coluna»; botão Play para experimentar).

Conteúdo deste zip:

- `LEIA-ME.md` — esta especificação (é o que manda).
- `capturas/` — as imagens da simulação (referência visual, a 1600 x 940).
- `simulacao/` — o código HTML da simulação (medidas, cores e comportamento exatos; só corre dentro
  da tela de desenho, mas lê-se bem como referência).

Os valores dos botões, nomes de IR e modelos que aparecem nas capturas são exemplos.

---

## 0. Regra geral

**O ecrã novo substitui tudo o que existe.** Saem os estilos Pedaleira e Cadeia, os outros layouts e
os 15 temas antigos. Fica só este ecrã, com os ambientes de cor da secção 9.

Respeitar o `CLAUDE.md` do repositório (português de Portugal, tudo automático, medir antes de dizer
que está feito, `ESTADO.md` atualizado no fim, só código e letras com licença livre).

---

## 1. Letra

- **Source Sans 3** em todo o ecrã (texto, etiquetas, valores, nomes dos pedais em negrito 800).
- Licença SIL OFL 1.1 (compatível com AGPLv3): embutir os .ttf no programa (BinaryData), não depender
  das letras do Windows. Confirmar a licença e juntá-la ao `distribuir/` como as outras.
- O logótipo «tonedraw» fica como está (é um desenho).

---

## 2. Disposição (referência 1600 x 940)

De cima para baixo (ver `capturas/01-ecra-principal-escuro-ambar.png`):

1. **Cabeçalho / barra de ferramentas** (topo, ~64 px de altura)
   - à esquerda: logótipo, versão e nome do preset;
   - à direita: **Afinador** (nota grande + agulha + cents; tocar silencia como hoje),
     **Tap** (BPM grande, contorno tracejado), **Output** e o botão **Estilo**.
   - **Output simplificado**: só um potenciómetro, o nome «OUTPUT», o valor em dB e as duas barras de
     nível (esquerda/direita), **sem caixa à volta**.
2. **Amp e coluna** (dois cartões lado a lado, ligados por um cabo)
   - **Cartão AMP** (~900 px): canais CLEAN · CRUNCH · LEAD em pílulas no topo; visor do modelo NAM
     (‹ nome ›); seis potenciómetros GATE, DRIVE, BASS, MID, TREBLE, MASTER. «AJUSTAR ›» no canto.
   - **Cabo** entre os dois: ficha jack de cada lado, cabo curvo cor de destaque, etiqueta «SPEAKER OUT».
   - **Cartão COLUNA** (~570 px) = o IR. Desenho de coluna (grelha + altifalantes) e, ao lado, IR A,
     IR B e a mistura A/B. Tocar na coluna abre o painel do IR em baixo (secção 6).
3. **Duas filas de pedais em pílulas, sem fundo nem caixa** (soltas sobre o fundo do ecrã)
   - fila «EM FRENTE» e fila «NO LOOP», com a etiqueta à esquerda (azul / âmbar);
   - na fila do loop, encostado à direita: etiqueta «FIM DA CADEIA» e a pílula **LOOPER**.
   - pílulas **altas** (~112 px), luz (LED) à esquerda do nome.
4. **Painel de propriedades** (em baixo, baixo: ~186 px de altura) — mostra o pedal aberto (secção 4).
5. **Barra de baixo**: Live mode, Setlist, Presets, Som A, Desfazer, Gravar DI.

Saem do ecrã: os mosaicos SYNTH, ARPEGGIATOR e LOOPER da coluna da direita, os mosaicos TAP/AFINADOR/
OUTPUT grandes, e as caixas grandes dos pedais.

---

## 3. Pílulas dos pedais — comportamento

- **Toque simples** → liga/desliga o pedal. Ligado: pílula verde (cor «ligado» do ambiente) e LED
  vermelho aceso. Desligado: pílula escura, LED apagado.
- **Carregar 1 segundo** → abre as propriedades desse pedal no painel de baixo, **sem** o ligar nem
  desligar. Durante o segundo, **a pílula inteira escurece progressivamente** (de cima a baixo, qualquer
  que seja a cor dela); se largar antes, conta como toque simples. Tem de funcionar com rato e com
  toque (ecrã tátil do HS-1); sem menu de contexto no toque longo.
- A pílula do pedal aberto tem contorno cor de destaque.
- **Looper** é exceção: abre com toque simples (não tem ligado/desligado).

## 4. Painel de propriedades (em baixo)

- À esquerda (~360 px, separado por um traço): nome do pedal grande, botão **«Tirar da cadeia»**, botão
  **LIGADO / DESLIGADO**, onde está («em frente» / «no loop») e as **vozes/tipos** em pílulas
  (ex.: Delay Digital/Fita/Analógico, Boost Clean/Standout Mid/…, Reverb Sala/Hall/Plate/Mola,
  Overdrive Suave/Clássico/Corte duro, Fuzz Normal/Alta/Máxima).
- À direita: os potenciómetros do pedal, pequenos (~66 px), espaçados por igual.
- Os parâmetros são os que cada pedal já tem hoje no painel AJUSTAR (nada muda no som).

## 5. Pedais nas filas

- Até **9 pedais por fila**, sem contador.
- Por omissão **estão todos na cadeia, desligados**; quem quiser tira-os («Tirar da cadeia») e volta a
  pô-los com um «+» que só aparece na fila quando falta algum (volta ao seu lugar na ordem).
- Lista da simulação (a fechar com o que o programa tem):
  - **Em frente:** Compressor, Octaver, Fuzz, Overdrive, Boost, Auto-wah, Pitch, **Synth**, **Arpeggiator** («ARPEG.»).
  - **No loop:** EQ, Param EQ, Chorus, Flanger, Tremolo, Slicer, Delay, Reverb.
  - Ficaram de fora o Phaser e o Univibe (hoje em frente) por passarem de 9 — **perguntar ao Filipe**.
- **Synth e Arpeggiator passam a pedais normais** da linha da guitarra, em frente (antes dos drives,
  porque precisam do sinal limpo para ler a nota). Era o que já devia ter sido. Ver a ordem do som
  atual (4 bits por lugar) e os presets antigos (devem abrir a soar igual).
- Arrastar para trocar a ordem: manter o que já existe (a ordem das pílulas é a ordem do som).

## 6. Coluna (IR)

- O desenho tem **tantos altifalantes como o IR**: 4x12 → 4 (2 x 2), 2x12 → 2, 1x12 → 1 grande.
  Lê-se do nome do IR ou dos metadados (padrão `NxMM`); sem pistas → coluna genérica, e dar para
  escolher à mão (como o `.categorias` dos modelos). Etiqueta por baixo: «4x12 · 4 altifalantes».
- Painel do IR (ao tocar na coluna): vozes IR A · IR B · A + B · Sem IR; potenciómetros Mistura A/B,
  Corte graves, Corte agudos, Nível (`capturas/04-coluna-ir-aberta.png`).
- Se o modelo NAM já tem cabine, mostrar isso no cartão da coluna (como o aviso de hoje).

## 7. EQ com faders

- O painel do EQ tem **faders verticais** em vez de potenciómetros: valor em dB em cima, frequência em
  baixo, linha do 0 dB, preenchimento cor de destaque do 0 até ao valor.
- Escolha **5 ou 10 bandas** (como hoje) e FRENTE · LOOP · POST.
- Ver `capturas/03-eq-com-faders.png`.

## 8. Looper (para tocar ao vivo)

Ao estilo dos loopers de pedaleira (referência: looper do Helix, Line 6). `capturas/02-looper-aberto.png`.

- **Quatro botões grandes** (ocupam a largura do painel), cada um com ícone, nome e o que faz agora:
  - **GRAVAR / SOBREPOR** — vazio: grava; a gravar: fecha o loop e toca; a tocar: sobrepõe uma camada;
    a sobrepor: acaba a camada e continua a tocar. Vermelho a gravar, laranja a sobrepor.
  - **TOCAR / PARAR** — verde.
  - **DESFAZER / REFAZER** — tira a última camada; depois passa a «Refazer».
  - **TOCAR 1×** — toca uma vez e para.
- **À direita, três mais pequenos:** ½ VELOCIDADE (baixa uma oitava), INVERTER, APAGAR.
- **Em cima à direita, pequenos:** Nível, Camadas, Resto.
- **À esquerda:** o estado em letras grandes (VAZIO / A GRAVAR / A TOCAR / A SOBREPOR / PARADO) e
  camadas · duração.
- Botões cumprem os 44 px mínimos com folga; cores fixas por ação em todos os ambientes.
- Opcional, a perguntar: modo de um só botão para pedal MIDI (toque: grava → toca → sobrepõe;
  1 s: desfaz; dois toques: para).

## 9. Estilos de potenciómetro e ambientes de cor

**Potenciómetros** — o utilizador escolhe um dos seis (`capturas/05-seis-estilos-de-potenciometro.png`),
**um para o amp e outro para os pedais, se quiser**:

1. Arco de valor (arco cor de destaque à volta, número dentro)
2. Anel de LED (13 pontos acesos até ao valor)
3. Plano minimalista (disco liso, um ponto de cor)
4. Arco e ponteiro (botão em relevo, arco fino, traço)
5. Neon (arco que brilha, número ao centro)
6. Metal escovado (alumínio, arco de cor por baixo)

Hoje (clássico): o botão escuro com traço branco. Fazer os seis.

**Ambientes** — o utilizador **não mexe em cores soltas**; escolhe um ambiente já feito. Para já três
(`01`, `06`, `07` nas capturas). Variáveis da simulação:

| variável | Escuro âmbar | Grafite azul | Creme e cobre |
|---|---|---|---|
| fundo (bg) | #0b0e13 | #0d1117 | #ddd3bf |
| cartões/pílulas (sup) | #141922 | #161b22 | #fffcf5 |
| contorno (borda) | #262c36 | #30363d | #b9ab90 |
| contorno 2 (borda2) | #2c323c | #363d47 | #a89a7e |
| visores (fundo2) | #0c1017 | #0a0d12 | #efe8da |
| texto (tx) | #c9c4b8 | #c9d1d9 | #332e25 |
| texto forte (tx2) | #ece8e0 | #f0f6fc | #1a1712 |
| texto fraco (mut) | #8f8a80 | #8b949e | #5f5748 |
| destaque (ac) | #e0a530 | #4f9dff | #b8501a |
| destaque 2 (ac2) | #f0a020 | #58a6ff | #a44412 |
| destaque claro (ac3) | #f0c870 | #a5d0ff | #7e340d |
| fundo do destaque (acf) | #2b2210 | #0f2340 | #f6dccb |
| ligado (on) | #34d07f | #2ea043 | #2a9154 |
| trilhos/barras (trk) | #1b2028 | #21262d | #d3c8b2 |
| sombra dos cartões | nenhuma | nenhuma | 0 2px 6px rgba(70,50,20,.18) |

O desenho da coluna (grelha, altifalantes) e os botões em si mantêm as cores físicas em todos.
Verificar contraste ≥ 4,5:1 em todos (já existe um teste para os temas: adaptá-lo).

---

## 10. Ordem sugerida (uma versão por fase)

1. Ecrã novo: cabeçalho com ferramentas e Output simplificado, amp + coluna com cabo, pílulas
   (toque / 1 s com escurecer), painel de propriedades em baixo, Source Sans 3. Sai o ecrã antigo.
2. Pedais: 9 por fila, todos presentes e desligados, «Tirar da cadeia» e «+», Synth e Arpeggiator como
   pedais em frente, EQ com faders 5/10.
3. Looper com os botões grandes.
4. Coluna com altifalantes pelo IR; seis estilos de potenciómetro (amp/pedais); três ambientes.

Testar com as capturas do próprio programa (`BactoneTeste --captura`) a 1600 x 940 e a 1100 x 700
(janela pequena), e comparar com as `capturas/`. O som não muda: os testes de volume têm de passar
iguais. Presets e sessões antigas têm de abrir a soar igual.

## 11. Perguntas em aberto (para o Filipe)

- Phaser e Univibe: trocar algum pedal da lista, ou pôr um no loop (há 1 lugar livre)?
- Modo de um só botão no Looper (pedal MIDI): sim ou não?
- Janela pequena (1100 x 700): as pílulas encolhem em altura ou passam a duas linhas por fila?

## 12. Respostas do Filipe (01/12/2026)

- **Phaser e Univibe:** os dois passam para o loop. O loop fica com 10 lugares: EQ, Param EQ, Chorus,
  Flanger, Phaser, Univibe, Tremolo, Slicer, Delay, Reverb.
- **Looper:** sim ao modo de um só botão para pedal MIDI (toque: grava → toca → sobrepõe; 1 s: desfaz;
  dois toques: para), além dos botões grandes.
- **Janela pequena (1100 x 700):** as pílulas encolhem, numa só linha por fila (letra mais pequena),
  sempre com pelo menos 44 px de toque.

### Mudança do Filipe (01/12/2026, depois das respostas de cima): 5 pedais por fila

Substitui o «9 em frente / 10 no loop»: «5 pílulas no loop e 5 pílulas em frente ao amplificador
chegam perfeitamente.»

- **Cada fila tem no máximo 5 pedais** na cadeia ao mesmo tempo. Os pedais continuam todos a existir
  (Synth e Arpeggiator como pedais em frente, Phaser e Univibe no loop). O que não está na fila
  escolhe-se com o «+», que abre a lista dos pedais disponíveis dessa fila. Com 5 na fila o «+» não
  aparece; para trocar, tira-se um primeiro («Tirar da cadeia»). Mudar de fila a arrastar continua,
  com o limite de 5 («FILA CHEIA»).
- **Por omissão** (estado novo e sem preset), todos desligados: em frente Compressor, Octaver, Fuzz,
  Overdrive e Boost (pela ordem do som de sempre: o fuzz antes do overdrive); no loop EQ, Chorus,
  Tremolo, Delay e Reverb.
- **Os pedais que estão em cada fila vão no estado e nos presets** (com a ordem): um patch guarda os
  pedais e o sítio de cada um.
- **Presets e estados antigos** com mais de 5 pedais numa fila: os ligados têm prioridade (a fila
  fica com os ligados e enche-se até 5 com os de origem). Um pedal ligado nunca se esconde: se houver
  mais de 5 ligados numa fila, a fila mostra-os todos (exceção). Assim o som fica igual e tudo o que
  soa está à vista.
- Com 5 por fila as pílulas ficam maiores e mais largas; as filas continuam sem caixa e o
  «FIM DA CADEIA · LOOPER» encostado à direita.

### Pedido do Filipe (01/12/2026): gravar um patch à vista

- No cabeçalho, ao lado do nome: ‹ › (patch anterior e seguinte), o nome (um toque abre a lista),
  «•» quando o som mudou depois de carregar, e o botão **Gravar**.
- Gravar abre uma caixa pequena com um nome sugerido a partir do som (o modelo do canal escolhido e
  os pedais ligados, por exemplo «Brit 59 · Overdrive + Delay»), editável; «Gravar como novo» e, se o
  patch atual for do utilizador, «Substituir "<nome>"». Enter grava. Guarda o estado inteiro (modelos
  NAM e IR de cada canal, canal, pedais, ordem e filas, valores).
- Ctrl+S grava (no plugin, só com o foco na janela). No Live mode o Gravar fica escondido.
- A lista de patches: limpa, com procura, os de fábrica separados dos do utilizador; mudar o nome e
  apagar.
