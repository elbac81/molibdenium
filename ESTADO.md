# ESTADO — Tonedraw (ex-Molibdenium, ex-Guitar for Idiots, ex-Bactone)

Ler no início de cada sessão; atualizar no fim. Curto, sem dados pessoais nem passwords.
Os pormenores de cada versão estão no `LEIA-ME.md` ("Novidades da v0.x").

## Onde está

- **Nome: Tonedraw** (decidido a 24/11/2026; domínio tonedraw.com, alojado na Hostinger). O
  programa (`Tonedraw.exe`), o plugin (`Tonedraw.vst3`), os scripts e o instalador já usam o nome
  novo (commit b614f89); instalado a 24/11 (o Molibdenium saiu; cópia em ../copia-antes-tonedraw). Antes chamou-se **Molibdenium** (v0.19, 18/11/2026).
  `Documentos\Molibdenium` e `%APPDATA%\Molibdenium` são copiados para `...\Tonedraw` na primeira
  vez; o `INSTALAR.bat` tira o programa, os atalhos e o VST3 com o nome antigo.
- Logótipo novo (o "o" é um botão de amp; letras Sora Bold e JetBrains Mono ExtraBold passadas a
  linhas): quadro em https://claude.ai/artifact/YBF35My9NQ2as6SwUyp2XA (proposta B). O
  `Source/Logotipo.h`, `distribuir/site/logo.svg` e `icone.svg` foram feitos noutra sessão e estão
  no commit 86e0cc5. O `distribuir/site/logo.png` tem uma alteração por gravar (24/11).
- Site publicado em https://tonedraw.com/ (24/11/2026, commit 2444506), na Hostinger (site estático, conta em
  `distribuir/site/.hostinger/site.json`): em inglês na raiz e em português em /pt/, estilo próprio
  (o do Palco), captura do Palco atual e os zips em /download/ (montados com `montar-zip.ps1`).
  Publica-se com o plugin da Hostinger: zip com o conteúdo de `distribuir/site` + `download/`,
  enviado por TUS e `hosting_websites_deploy-static-site-archive`. O contacto ainda é o do tarimbo.pt.
- Afinador (24/11/2026, commit 05b96e7; instalado (programa e VST3); cópia em ../copia-antes-afinador): sempre a ouvir no mosaico; o toque silencia ou
  não a saída (`tuner_on` passou a ser só o silêncio); o ecrã inteiro só abre pelo AJUSTAR, com
  ESTROBOSCÓPIO, OPÇÕES (o painel da afinação), SILENCIAR e FECHAR.
- Overdrive e Tremolo: começados e guardados no stash "Overdrive e Tremolo (por acabar)", feito
  sobre o 792d39b. A 24/11 ainda se aplica sem conflitos (cerca de 200 linhas: `Pedais.*`,
  `PluginProcessor.*`, `Palco.*` e 35 linhas de testes). O `Testes/Teste.cpp` do stash tem os fins
  de linha trocados (o diff mostra 8 429 linhas): aplicar e repor os fins de linha antes do commit.
- Repositório privado: `elbac81/molibdenium` (GitHub). No outro PC: `git clone` e seguir "Montar noutro PC".
- Versão **0.20** no `CMakeLists.txt` (no tarimbo.pt está a 0.19). Modelador de guitarra em C++/JUCE 8.0.4: aplicação para
  Windows e plugin VST3 (o Mac está preparado mas nunca foi compilado).
- Chamou-se **Bactone** e depois **Guitar for Idiots**: os nomes internos (pasta, alvos do CMake,
  `BactoneTeste.exe`, códigos do plugin `Fial`/`Bact`) ficaram. A pasta de Documentos e as
  definições da aplicação do nome antigo são copiadas na primeira vez (`Source/PastaUtilizador.h`
  e o início de `PluginProcessor.cpp`).
- Só existe o ecrã do **Palco**. O ecrã clássico de controlos ficou no código, mas só os testes
  o usam (capturas com `--controlos`). NAM, IR de cabine, "Cabine ligada" e "Botões por canal"
  estão no painel de cada canal; os botões do looper estão no painel do LOOPER.
- Publicado em https://www.tarimbo.pt/molibdenium/ (repositório `elbac81/tarimbo-site`,
  pasta `molibdenium/`), com o zip para Windows e o zip do código-fonte. A pasta
  `guitar-for-idiots/` do site só reencaminha para a nova.

## Montar noutro PC

1. Visual Studio 2022 (ou Build Tools) com C++ e o CMake.
2. O **ASIO SDK não vai para o git**: pôr em `externo\asiosdk` (a pasta com `common\iasiodrv.h`),
   de https://www.steinberg.net/asiosdk ou do zip do código-fonte publicado. Sem ele compila sem ASIO.
3. `compilar.bat` (na primeira vez descarrega o JUCE) ou
   `cmake --build build --config Release` (demora 10 a 20 min).
4. Testes: `build\Release\BactoneTeste.exe` (189 a passar na v0.20; 234 no ramo `nam/biblioteca` a 24/11, já sem o amp interno).
5. Para publicar: `distribuir\montar-zip.ps1` faz os dois zips em `distribuir\saida\` (fora do git).
   A página está em `distribuir\site\`; copiar para `molibdenium/` no tarimbo-site.

## v0.20: pronta no ramo `corrige/volumes-di` (21/11/2026)

- Commits feitos, sem push e sem merge no `main`; não publicada. Zips novos em
  `distribuir\saida` (fora do git; os de 19/11, com os volumes antigos, foram substituídos).
- Volumes: canais, fuzz, octaver e wah acertados a meio caminho entre a DI de referência
  (`..\audicao\00 DI crua.wav`, fora do git) e a guitarra sintética. Com a DI, Entrada a 0 dB:
  Clean -17,6, Crunch -18,8, Lead -20,2; os pedais ficam entre -1,3 e +0,6 dB do som sem pedal.
  A 44,1, 88,2 e 96 kHz tudo fica a 0,3 dB do volume a 48 kHz, menos os modos Acordes do octaver
  (até 1 dB: o phase vocoder varia com o alinhamento das janelas).
- Por decidir de ouvido: a pasta `..\audicao` (o 14 e o 15 têm o wah a mexer). A DI de
  referência chega a 0 dBFS, e com ela o Clean e o octaver fazem atuar o limitador da saída.
- Presets de fábrica: ao abrir a janela, os que ninguém alterou passam aos valores da versão nova.
  `.fabrica-marcas` guarda a marca de cada um; os das versões até à v0.19 são reconhecidos pelos
  valores antigos (`versoesAntigas` em `PresetManager.cpp`, não é preciso acrescentar mais).
  Os testes usam uma pasta temporária e já não tocam nos presets a sério.
- Os testes precisam de uma pilha de 16 MB (`CMakeLists.txt`): o `main()` tem dezenas de
  processadores. Confirmar sempre que acabam em "Todos os testes passaram."
- ASIO: de 18 a 21/11 este PC não tinha `externo\asiosdk` e as compilações saíram sem ASIO
  (o CMake só avisa ao configurar). Copiado do código-fonte publicado; o `montar-zip.ps1` agora
  recusa um programa sem ASIO. Ao copiar o SDK, correr `cmake -S . -B build` antes de compilar.
- A 21/11, neste PC: o programa (com ASIO) e o VST3 instalados eram a v0.20 com as correções da revisão
  (21/11 11:43), e os oito presets de fábrica estão nesta versão, com marca. O que estava instalado antes ficou em `..\copia-antes-volumes-di`,
  `..\copia-antes-reinstalar`, `..\copia-antes-v020` e `..\copia-antes-revisao` (fora do git).
- A pasta `Molibdenium` no ambiente de trabalho (19/11) tem os volumes antigos: não usar.

## Só NAM, sem o amp interno (23/11/2026, commits 5fd4d51 e a1de0de, no ramo `nam/biblioteca`)

- Decidido pelo utilizador: o amp, a coluna, a IR e os micros são NAM; os efeitos ficam.
- Saíram `AmpModel.*`, as colunas simuladas, `cab_type`, `presence`, `depth`, `bright`, o
  `--calibra` e os testes do tonestack, da Presença/Profundidade, do Bright e da resposta à palheta.
- Canal sem modelo: guitarra direta (sem Gain, Graves/Médios/Agudos nem IR; o EQ gráfico continua),
  com o aviso "som direto: escolhe um modelo". Latência 0; `alignAmpPath` alinha-o com os modelos.
- Uma IR por canal: `loadImpulseResponse (amp, file)` e companhia, uma `Convolution` por canal
  (só a do canal ativo trabalha; a que entra começa limpa), `irPath0..2` no estado. O `irPath`
  antigo passa aos três canais. Volume das IR: `irReferenceEnergy` = 10 400 / taxa, a energia da
  antiga 4x12 simulada (as IR soam como antes).
- Botões por canal: Gain, Graves, Médios, Agudos e Master (`knobsN` antigos, com 7 ou 8 valores,
  são lidos: posições 0-3 e 6). CC 17 livre.
- Presets: um preset sem `nam*` nem `irPath*` (os de fábrica) fica com os modelos e IR dos canais
  (`PresetManager::load`). Os Master de fábrica eram do amp interno; os testes de volume deles saíram.
- Wah (-4 dB) e oitava do Clássico (2,5 -> 3,5) reacertados à saída do pedal, sem modelo.
- Testes: `modeloNeutro()` (Linear, deixa o som igual, precisa de cabine) para testar IR, Gain e EQ.
  228 a passar. Instalados neste PC a 23/11 às 02:00 (programa e VST3); o que lá estava ficou em
  `..\copia-antes-so-nam`. Ainda por ouvir.
- Amp desenhado no Palco (23/11/2026, commit 993ff0b; aprovado pela maquete `..\maquete-palco.html`):
  a zona do amp tem um só mosaico, "AMP" (`stage::AmpCombo`), no lugar de CLEAN/CRUNCH/LEAD/CABINE
  (um `Palco.json` antigo é arrumado sozinho). Seletor de 3 posições estilo Les Paul (clicar num
  canal; anilha/alavanca: o seguinte), placa do modelo (`modelChip`), botões `AmpKnob` (Gain, Bass,
  Mid, Treble, Master) e a IR na grelha (`irChip`), com o aviso da cabine como carimbo. SYNTH e
  ARPEGGIATOR são só os nomes que se leem (os ids continuam SINTETIZADOR e ARPEJO). 230 testes a
  passar. Instalado neste PC a 23/11 às 02:20 (programa e VST3); o que lá estava (a versão só NAM)
  ficou em `..\copia-antes-amp-desenhado`.
- Cabos e filas de pedais (23/11/2026, no commit 993ff0b): zonas na ordem amp, frente,
  loop, synth, tools. `StageView::resized` reserva nas filas de pedais as margens dos cabos
  (`caboMargem`), a origem ("GUITARRA"/"DO SEND") e o "+ PEDAL"; uma zona de pedais sem nenhum
  mostra uma fila vazia (fora da `geometry`, que fica paralela a `layout.filas`). `paintCables`
  desenha os cabos por baixo dos mosaicos até às fichas `AmpCombo::jack`. O × (`removePedal`)
  esconde o mosaico e desliga o pedal; `addPedalMenu` junta-o no lugar da ordem de sempre. O modo
  Editar mede a largura pela soma dos mosaicos (antes, pela fila inteira). 233 testes a passar.
  Instalado neste PC a 23/11 às 02:40 (programa e VST3); o que lá estava ficou em `..\copia-antes-cabos`.
- Amp honesto (23/11/2026, commit 3cbd347; instalado neste PC, o que lá estava ficou em `..\copia-antes-amp-honesto`): o botão GAIN do amp chama-se DRIVE (o nome
  do parâmetro passou a "Drive"; o id continua `gain`), com a legenda ANTES por baixo dele e
  DEPOIS DO MODELO por baixo de BASS a MASTER. `AmpCombo::setCaptureInfo` mostra o `detalhe` dos
  metadados do .nam no lugar da marca do painel. Sem modelo: o aviso fica só na placa do modelo
  (sem carimbo na grelha), a grelha escurece e a placa da IR diz "sem modelo: a IR não se aplica".
- Palco da maquete (24/11/2026, commit 792d39b; instalado, cópia em ../copia-antes-palco-maquete): maquete interativa do Palco em
  https://claude.ai/artifact/8Rbpqcab3c5WfnM6ac25k4 (os Tweaks são os números do programa). Passou
  para o programa: amp no estilo do Palco (`AmpCombo::paint` com as cores do tema), loop por cima
  dos pedais em frente (30 px entre as zonas), SEND/RETURN no topo do amp (`setLoopEmCima`), faixa
  de cima 20% mais alta com a coluna à medida (`setGrelhaExtra`), 5 lugares por cadeia
  (`lugaresLivres`, só fora do modo Editar), Looper na zona "synth", Gate como botão do amp
  (`gateKnob`, o limiar; no mínimo desliga o `gate_on`; o mosaico GATE fica escondido). Por fazer:
  os pedais Overdrive (em frente) e Tremolo (no loop), já na maquete.
- Palco lado a lado (24/11/2026, commit 353e504; instalado, cópia em ../copia-antes-palco-lado): num ecrã com 900 px ou mais, o amp
  fica à esquerda (até 47% da largura; `AmpCombo::grelhaExtra` faz a coluna mais alta) e as zonas
  "frente" e "loop" à direita, com fundos e cabos azul/âmbar (`StageView::corDoCabo`) e os cabos
  numa faixa por baixo (`faixaCabos`). No modo Editar e em janelas estreitas fica tudo empilhado,
  porque o arrastar das alturas conta com as filas umas por baixo das outras. Logótipo do
  cabeçalho 50% maior (30 px).
- Amp novo, a direção D (24/11/2026, commit 8ccb78b; instalado a 24/11, cópia da versão anterior em ..\copia-antes-amp-d): o quadro do painel está no artefacto
  https://claude.ai/artifact/Vbkw2MAPmGTZMgA3NjqGHP (A, B, C e D; a escolhida foi a D, o layout que o
  utilizador trouxe, sem as legendas inventadas). `AmpCombo` desenha-se com as medidas da maquete
  (`unidade()` = um píxel da maquete, com o amp a 440 de altura): caixa, painel, `faixaDeCima`
  (marca e visor do modelo), `faixaDeBaixo` (seletor rotativo, lista dos canais, grupos ENTRA NO
  MODELO e DEPOIS DO MODELO), grelha com o aviso da cabine e o visor da IR. `ChipButton::oled` é o
  estilo dos visores (`setDetails`: linha de cima, informação, apagado). `AmpKnob` é estriado e mostra o
  valor. Fichas na ordem INPUT, SEND, RETURN (0,34 / 0,47 / 0,60 da largura). Avisos só com
  problemas (teste "com o modelo e a cabine bem escolhidos o amp não mostra avisos").
- CPU do motor NAM: medição feita a 23/11/2026 (tabela em `..\cpu-nam-resultados.md`).
  Conclusões: `/fp:fast` sim (não muda o som, nulo de -108 a -135 dB; poupa 30% nos A1 e 4-7% nos
  A2); LTO não (fica mais lento); AVX2 depois (poupa 30-40%, mas um PC sem AVX2 não arranca: só
  com duas versões); fast tanh não (no A2 não faz nada e no A1 muda o som).
- **`/fp:fast` aplicado** (24/11/2026, sem commit): o `nam_core` compila em Release com
  `/O2 /fp:fast`, só no MSVC (o resto do código e o Mac não mudam). Compilado, com os 234 testes a
  passar; o teste do WaveNet dá o mesmo pico e RMS e passou de 10% para 8% do tempo real.
  Instalado neste PC a 24/11 às 20:01 (programa e VST3); o que lá estava ficou em
  `..\copia-antes-fp-fast`. Ainda por ouvir.
- Por fazer: trocar o trinco dos modelos por um ponteiro atómico,
  com um crossfade ao trocar de modelo (hoje, se o `tryLock` falha, esse bloco passa direto: um
  salto de som); apagar o ecrã clássico.

## Em curso: ramo `nam/biblioteca` (a partir da v0.20; 21/11/2026)

- A 24/11: 17 commits sem push (o `origin/nam/biblioteca` está no 8724ace, de 21/11). O `main`
  continua na v0.19 e o `corrige/volumes-di` (v0.20) não foi juntado ao `main`.

- Biblioteca de modelos NAM e de IR (`Source/Biblioteca.*`): importar (botão ou arrastar para a
  janela) copia para `Documentos\Molibdenium\NAM` e `\IR`; cada canal do Palco tem a lista do
  amp e a cabine tem um mosaico próprio na fila dos canais.
- A cabine de cada modelo vem do "gear_type" dos metadados (amp_cab e amp_pedal_cab: já tem;
  amp, pedal_amp, preamp: precisa; pedal: só pedal, precisa de amp e cabine; studio ou nada: não
  diz). O utilizador pode dizer (ficheiro `.cabines` na pasta da biblioteca; um modelo de fora é
  copiado para lá primeiro). Num canal cujo modelo já tem cabine, a cabine não se aplica.
- Revisão do PR #2 corrigida (os 11 pontos): IR de mais de 2 s recusada, pasta com mais de 50
  ficheiros recusada e IR de uma pasta não troca a cabine, `.nam` validado com o motor, ficheiro do
  NAM com trinco, clique direito no modo Editar ignorado, lista e ● escondidos em mosaicos
  pequenos, listas com as cores do tema (`menuLook`), cada janela volta a pôr o seu tema antes de
  pintar (`garanteTema`), e o aviso dos presets com NAM full rig nas novidades do LEIA-ME.
- A biblioteca lê as subpastas (marca › amp › canal...) e as listas do amp e da cabine mostram-nas
  em submenus (`Arvore` em `Palco.cpp`), com visto no caminho do escolhido. Um ficheiro numa
  subpasta é da biblioteca (`isAChildOf`): importá-lo não o copia, e o `.cabines` fica na pasta dele.
- `leNam` não faz o parse dos pesos: lê os primeiros 16 KB e, se os metadados não estiverem lá,
  os últimos 16 KB (743 dos 1.209 modelos de `Documentos\Molibdenium\NAM` têm-nos no fim); o
  ficheiro todo só em último caso. `BactoneTeste --biblioteca` mede: 0,2 s a primeira leitura dos
  1.209 modelos, 0,09 s as seguintes, 0,1 s a montar a lista do amp.
- Os testes usam uma biblioteca temporária (`abreEditor`); `--captura ... --nam-exemplos` mostra
  os três casos.
- Reamostragem do NAM (`Source/Reamostrador.*`, 22/11/2026): um modelo treinado a outra taxa (48 kHz
  se o ficheiro não diz) corre à taxa dele, com ida e volta por um sinc com janela de Kaiser (fases
  exatas, corte a 97% do Nyquist mais baixo, 16 zeros de cada lado). Os "Linear" adaptam-se sozinhos.
  Latência fixa: 33 amostras a 44,1 kHz, 64 a 96 kHz; anuncia-se a maior dos três canais, e
  `alignAmpPath` atrasa o caminho mais rápido. Testes: impulso
  com blocos aleatórios, resto de -68 dB depois de anular, harmónicos a 0,002 dB dos de 48 kHz.
- Calibração da entrada do NAM (22/11/2026): ao Gain soma-se placa - `input_level_dbu` do modelo
  (limitado a ±30 dB), só se ligada e se o modelo diz o nível (785 dos 1.209 modelos da biblioteca
  deste PC dizem: +12,2, +13, +15, +19 e +22,9 dBu). Fora dos presets: `Documentos\Molibdenium\
  Calibração da entrada.xml` (`setCalibrationFile`; os testes e o `abreEditor` usam outro). Na lista
  do amp, submenu "Calibrar a entrada" (ids 30 e 40-66). Vem desligada.
- Motor NAM: a CPU já foi medida e o `/fp:fast` aplicado; o que falta está no "Por fazer" da secção "Só NAM".
- Zonas do Palco (de cima para baixo): AMP E COLUNA, PEDAIS EM FRENTE, SYNTH, PEDAIS NO LOOP e TOOLS
  (`disposicao::zonas()`). Cada mosaico fica na sua zona; um `Palco.json` de antes das zonas
  ("versao": 1) é arrumado sozinho. As teclas de atalho ainda seguem as filas antigas (Q-T, A-G).
- Modo Editar do Palco (`Source/Disposicao.*` e `LayoutEditor` em `Palco.cpp`): filas de mosaicos
  com altura e larguras relativas, escondidos, cor por mosaico (paleta) e tema (escuro, claro,
  contraste: as cores neutras de `stage::colours` mudam). Uma disposição para o programa, em
  `Documentos\Molibdenium\Palco.json`; os testes usam outra (`abreEditor`). Capturas: `--editar`,
  `--cores`, `--tema claro`.
- Testes da interface sem ecrã: rato simulado (`arrasta`/`clica` em `Teste.cpp`) no modo Editar e
  nos mosaicos, e as listas separadas do que fazem (`ampMenu`, `cabMenu`... devolvem o menu e a
  ação). Por ver na aplicação a sério: o desenho dos menus, a janela de escolher ficheiros e o
  arrastar do Explorador (o Windows é que os trata).
- Neste PC (24/11): o programa em `%LOCALAPPDATA%\Programs\Tonedraw` (build de 24/11 20:01) e o
  VST3 em `C:\Program Files\Common Files\VST3\Tonedraw.vst3` (20:00) são o código do commit
  2444506 mais o `/fp:fast` no `nam_core` (sem commit). O Molibdenium já não está instalado.
  Cópias do que esteve instalado: as pastas `..\copia-antes-*` (a mais recente é
  `..\copia-antes-fp-fast`, o build de 02:10, sem o `/fp:fast`).

## Decisões

- **Licença AGPLv3** para o programa todo; o código-fonte publica-se ao lado do programa.
  ASIO SDK e VST3 SDK nos termos da GPLv3. Copyright: "os autores do Molibdenium".
- Só algoritmos de domínio público ou com licença livre; confirmar a licença de cada biblioteca
  antes de a incluir. Nada de tecnologia proprietária nem de tracking.
- Runtime do MSVC estático (o programa não precisa do Visual C++ Redistributable). Ao mudar o
  CMakeLists a meio de uma compilação, recompilar com `--clean-first`.
- Nos `.bat`, os parênteses dentro de `echo` em blocos `if ( )` levam `^( ^)`.
- O `instalar.bat` da raiz é o de desenvolvimento; o dos utilizadores é `distribuir\INSTALAR.bat`.

## A seguir (por decidir)

- Link para a página no menu do tarimbo.pt: `assets/js/layout.js`, lista `PAGINAS`, e subir
  `layout.js?v=95` nas páginas. Ainda não feito (agora para `/molibdenium/`).
- Assinar o programa (sem assinatura, o Windows mostra "O Windows protegeu o computador").
- Apagar o código do ecrã clássico, se deixar de fazer falta aos testes.
- Versão Mac: `.github/workflows/mac.yml` só corre à mão (Actions › Mac › "Run workflow"),
  para poupar os minutos de Mac do repositório privado.
