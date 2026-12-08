# Tonedraw: instruções para o Claude

Modelador de guitarra em C++/JUCE 8.0.4 (aplicação para Windows e plugin VST3; o Mac está
preparado mas nunca foi compilado). Chamou-se Bactone, Guitar for Idiots e Molibdenium: os nomes
internos (alvos do CMake, `BactoneTeste.exe`, códigos do plugin) ficaram.

**No início de cada sessão, lê o `ESTADO.md`; no fim, atualiza-o** (curto, sem dados pessoais nem
passwords). O `LEIA-ME.md` tem a documentação e as novidades de cada versão.

## Regras do utilizador

- Português de Portugal: nas respostas, nos comentários do código, nos commits e na documentação.
- **Tudo automático** (pedido do utilizador, 28/11/2026: «tudo auto»): no fim de cada trabalho,
  com os testes a passar, fazer commit, push e pull request, juntá-lo ao `main` quando a execução
  "Windows" passar, e lançar a «Versão» quando houver novidades no programa. No PC dele, instalar
  no fim (com a cópia do que lá estava). Dizer sempre o que se fez.
- Commits separados por assunto, com mensagens no estilo das que já existem.
- Antes de dizer que acabaste: compila e corre os testes até a última linha ser
  `Todos os testes passaram.`
- Só código e algoritmos livres (licença AGPLv3 no projeto todo); confirmar a licença de cada
  biblioteca antes de a incluir.
- Os modelos NAM e as IR do utilizador são de outras pessoas: nunca vão para o git nem para zips
  públicos (o zip "com biblioteca" do `montar-zip.ps1 -ComBiblioteca` é só para os PCs dele).
- **Amp nativo: lembrar a pesquisa** (pedido do utilizador, 8/12/2026): antes de mexer no amp nativo, ler
  `docs/dsp/pesquisa-amps.md` (fontes, o plano em passos e a tabela «Quando serve o quê») e dizer-lhe
  quando algo de lá servir para o que ele pede; manter lá o plano em dia (que passos estão feitos). A
  régua para medir o amp é `BactoneTeste --amp-regua` (`docs/dsp/08-regua-amp.md`).
- Mexer no som: medir. Os volumes dos pedais acertam-se a meio caminho entre a guitarra sintética
  dos testes e a DI de referência (`..\audicao\00 DI crua.wav`, fora do git); o `--processa` e o
  `--volume` do `BactoneTeste` servem para isso.

## Compilar e testar (Windows)

- Visual Studio 2022 ou Build Tools, com C++ e CMake. No Git Bash o `cmake` pode não estar no
  PATH: o das Build Tools está em
  `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
- O ASIO SDK não vai para o git: pôr em `externo\asiosdk` (a pasta com `common\iasiodrv.h`); sem
  ele compila sem ASIO (o `montar-zip.ps1` recusa-se a montar o zip assim). Ao copiá-lo, correr
  `cmake -S . -B build` antes de compilar.
- `compilar.bat`, ou `cmake -S . -B build` e `cmake --build build --config Release` (a primeira vez
  descarrega o JUCE e o NAM; 10 a 20 min). Só os testes: `--target BactoneTeste`.
- Testes: `build\Release\BactoneTeste.exe`. Capturas do Palco sem abrir janelas:
  `BactoneTeste.exe --captura ficheiro.png 1400 820`.
- A `Tonedraw-NAM-AVX2.dll` (o motor NAM com AVX2) compila-se junto e é copiada para ao lado do
  programa, para dentro do VST3 e para ao lado do `BactoneTeste.exe`.

## Sem Windows à mão (telemóvel, sessão na nuvem)

- Não dá para compilar nem correr o programa: os testes correm no GitHub. O
  `.github/workflows/windows.yml` compila e corre o `BactoneTeste` num Windows do GitHub a cada
  push para o `main` e a cada pull request.
- Trabalhar num ramo próprio, enviá-lo e abrir um pull request para o `main` (automático, ver
  as regras do utilizador); só dar o trabalho por acabado quando a execução "Windows" do pull request
  passar. Se falhar, ler o registo dos testes ("Artifacts" da execução) e corrigir.
- O que não dá para testar assim (som com guitarra, o programa a correr, instalar) fica escrito
  no `ESTADO.md` para ser visto num PC.

## Testes em Linux (sessão na nuvem)

- No GitHub corre também o fluxo «Memória» (`.github/workflows/memoria.yml`): os mesmos testes com
  ASan e UBSan, em Linux, a cada pull request. Aqui: `build/asan`, configurado como nesse ficheiro,
  e correr com `TONEDRAW_SEM_TEMPOS=1` (os testes de rapidez não contam com os verificadores).
- O teste "áudio: o processBlock não reserva nem liberta memória" (só em Linux) conta os malloc da
  thread de áudio: código novo no caminho do áudio não pode reservar (prepara-se no `prepare`).

- Os testes também compilam e correm em Linux (26/11/2026): resposta em segundos, em vez dos ~14 min
  do GitHub. Não substitui o Windows (ASIO, a DLL com AVX2, o som, o programa a correr).
- Uma vez por ambiente: `apt-get install -y libasound2-dev libxrandr-dev libxinerama-dev
  libxcursor-dev libgl1-mesa-dev libfontconfig1-dev`.
- `cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release` e
  `cmake --build build/linux --target BactoneTeste -j4`; correr com `ulimit -s 16384` antes
  (`./build/linux/BactoneTeste`, cerca de 1 min). `--captura ficheiro.png 1400 820` também funciona.
- Capturas para o site: `TONEDRAW_LETRAS="Anton|JetBrains Mono" ./build/linux/BactoneTeste --captura
  f.png 1600 940 --estilo pedaleira --nam-exemplos --ligados` (letras parecidas com as do Windows;
  os modelos de exemplo têm nomes inventados: nada de marcas de amplificadores no site).
- Em Linux o Palco usa DejaVu Sans / DejaVu Sans Mono (não há Impact nem Consolas; sem letras que
  existam, o JUCE rebenta ao medir texto). O GCC não aceita `juce::jmin<tipo>` com o tipo escrito:
  usar `juce::jmin (a, b)` com os dois do mesmo tipo.

## Instalar e distribuir

- Instalar no PC (automático no fim de um trabalho no PC dele): fechar o Tonedraw e o programa de gravação; copiar o
  `Tonedraw.exe` e a `Tonedraw-NAM-AVX2.dll` para `%LOCALAPPDATA%\Programs\Tonedraw` e a pasta
  `Tonedraw.vst3` para `C:\Program Files\Common Files\VST3` (pede administrador); guardar antes uma
  cópia do que lá estava, numa pasta `..\copia-antes-*`.
- Zips: `distribuir\montar-zip.ps1` (ver o LEIA-ME, secção "Compilar").
- **Versão sem PC** (27/11/2026): Actions › «Versão» › Run workflow (`.github/workflows/versao.yml`)
  monta os zips num Windows do GitHub (descarrega o ASIO SDK da Steinberg, compila, corre os
  testes e o `montar-zip.ps1`) e envia-os para /download/ do tonedraw.com
  (`distribuir/publicar-zips.sh`, os mesmos secrets do site). Lança-se sozinho (ver as regras do utilizador). A
  caixa "Enviar…" desligada deixa só os zips na página da execução.
- Site (tonedraw.com): está em `distribuir/site` e publica-se sozinho pelo GitHub
  (`.github/workflows/site.yml`) quando um push para o `main` mexe nessa pasta; como o resto, é
  automático (ver as regras do utilizador). Os zips de /download/ não estão no git: vão à parte.
