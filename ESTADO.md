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
4. Testes: `build\Release\BactoneTeste.exe` (177 a passar na v0.19).
5. Para publicar: `distribuir\montar-zip.ps1` faz os dois zips em `distribuir\saida\` (fora do git).
   A página está em `distribuir\site\`; copiar para `molibdenium/` no tarimbo-site.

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
