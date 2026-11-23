# ESTADO — Molibdenium (ex-Guitar for Idiots, ex-Bactone)

Ler no início de cada sessão; atualizar no fim. Curto, sem dados pessoais nem passwords.
Os pormenores de cada versão estão no `LEIA-ME.md` ("Novidades da v0.x").

## Onde está

- **Nome final: Molibdenium** (decidido a 18/11/2026; Mo, elemento 42). Desde a v0.19 o programa,
  o plugin, o instalador, os zips e a página usam o nome novo.
- Repositório privado: `elbac81/molibdenium` (GitHub). No outro PC: `git clone` e seguir "Montar noutro PC".
- Versão **0.19** (nov. 2026). Modelador de guitarra em C++/JUCE 8.0.4: aplicação para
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
4. Testes: `build\Release\BactoneTeste.exe` (189 a passar na v0.20; 228 no ramo `nam/biblioteca`, com a reamostragem do NAM).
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
- Neste PC: o programa (com ASIO) e o VST3 instalados são a v0.20 com as correções da revisão
  (21/11 11:43), e os oito presets de fábrica estão nesta versão, com marca. O que estava instalado antes ficou em `..\copia-antes-volumes-di`,
  `..\copia-antes-reinstalar`, `..\copia-antes-v020` e `..\copia-antes-revisao` (fora do git).
- A pasta `Molibdenium` no ambiente de trabalho (19/11) tem os volumes antigos: não usar.

## Em curso: ramo `nam/biblioteca` (a partir da v0.20; 21/11/2026)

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
  Latência fixa: 33 amostras a 44,1 kHz, 64 a 96 kHz; anuncia-se a maior entre ela e a da
  sobreamostragem do amp interno, e `alignAmpPath` atrasa o caminho mais rápido. Testes: impulso
  com blocos aleatórios, resto de -68 dB depois de anular, harmónicos a 0,002 dB dos de 48 kHz.
- Calibração da entrada do NAM (22/11/2026): ao Gain soma-se placa - `input_level_dbu` do modelo
  (limitado a ±30 dB), só se ligada e se o modelo diz o nível (785 dos 1.209 modelos da biblioteca
  deste PC dizem: +12,2, +13, +15, +19 e +22,9 dBu). Fora dos presets: `Documentos\Molibdenium\
  Calibração da entrada.xml` (`setCalibrationFile`; os testes e o `abreEditor` usam outro). Na lista
  do amp, submenu "Calibrar a entrada" (ids 30 e 40-66). Vem desligada.
- Ideias para o motor NAM, ainda por fazer: AVX2/FMA, `enable_fast_tanh` e LTO no `nam_core` (medir primeiro);
  trocar o trinco por um ponteiro atómico (hoje, se o `tryLock` falha, esse bloco passa pelo amp
  interno) com um crossfade ao trocar de modelo.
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
- Neste PC, o programa instalado (`%LOCALAPPDATA%\Programs\Molibdenium`, o do atalho) é o build de
  22/11 21:26: zonas, correções da revisão do PR #2, subpastas da biblioteca e a reamostragem do NAM
  (da sessão do motor). O VST3 instalado ainda é o de 21/11 23:41 (a cópia pede administrador e foi
  cancelada). Cópias do que estava instalado: `..\copia-antes-subpastas` (programa e VST3 de 21/11
  23:41), `..\copia-antes-nam` (a v0.20 com as correções da revisão) e `..\copia-antes-editar`.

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
