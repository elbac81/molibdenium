cmake_minimum_required(VERSION 3.22)

# Mac: um só programa para os Macs com chip Apple (arm64) e com Intel (x86_64), a partir do
# macOS 11. Tem de vir antes do project(); no Windows estas variáveis são ignoradas.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquiteturas do Mac")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS mínimo")

project(Bactone VERSION 1.29.0)

# Windows: o runtime do Visual C++ fica dentro do programa (/MT), para correr noutro PC sem
# instalar o "Visual C++ Redistributable".
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# O JUCE e o NAM são descarregados do GitHub na primeira configuração.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# Neural Amp Modeler (licença MIT): carrega capturas .nam de amplificadores e pedais.
# Só se usa o código da pasta NAM e as dependências Eigen e nlohmann/json.
# SOURCE_SUBDIR aponta para uma pasta inexistente para não compilar as ferramentas do NAM.
FetchContent_Declare(nam
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG        v0.6.2
    GIT_SHALLOW    ON
    GIT_SUBMODULES "Dependencies/eigen"
    SOURCE_SUBDIR  sem-cmake)
FetchContent_MakeAvailable(nam)

file(GLOB NAM_SOURCES "${nam_SOURCE_DIR}/NAM/*.cpp" "${nam_SOURCE_DIR}/NAM/*/*.cpp")
# Os WaveNet (A1 e A2) com as contas escritas à mão, nos dois motores (ver Source/NamWaveNetRapido.cpp, que inclui o
# a2_fast.cpp do NAM).
list(FILTER NAM_SOURCES EXCLUDE REGEX "/a2_fast\\.cpp$")
list(APPEND NAM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Source/NamWaveNetRapido.cpp")
add_library(nam_core STATIC ${NAM_SOURCES})
target_include_directories(nam_core SYSTEM PUBLIC
    "${nam_SOURCE_DIR}"
    "${nam_SOURCE_DIR}/NAM"
    "${nam_SOURCE_DIR}/Dependencies/eigen"
    "${nam_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
if(WIN32)
    target_compile_definitions(nam_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MSVC)
    # /fp:fast (medido a 23/11/2026): -30% de CPU nos modelos A1 e -4 a -7% nos A2, com uma
    # diferença de -108 a -135 dB para o /O2 sozinho (só arredondamentos). LTO aqui fica mais
    # lento e /arch:AVX2 impediria o programa de arrancar em PCs sem AVX2: não usar.
    target_compile_options(nam_core PRIVATE /bigobj /utf-8 /W0 "$<$<CONFIG:Release>:/O2;/fp:fast>")
else()
    target_compile_options(nam_core PRIVATE -w "$<$<CONFIG:Release>:-O2>")
endif()

# O mesmo motor NAM com AVX2, numa DLL à parte (ver Source/NamMotor.h): 30 a 40% menos CPU nos
# modelos A2 e cerca de 45% nos A1. O programa só a carrega se o processador tiver AVX2; senão usa
# o nam_core de cima. Numa DLL, e não no mesmo binário, para o linker não misturar as funções
# inline das duas compilações. Só no Windows de 64 bits.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(TONEDRAW_NAM_AVX2_DLL "Tonedraw-NAM-AVX2")
    add_library(nam_avx2 SHARED Source/NamAvx2Dll.cpp ${NAM_SOURCES})
    set_target_properties(nam_avx2 PROPERTIES OUTPUT_NAME ${TONEDRAW_NAM_AVX2_DLL})
    target_include_directories(nam_avx2 SYSTEM PRIVATE
        "${nam_SOURCE_DIR}"
        "${nam_SOURCE_DIR}/NAM"
        "${nam_SOURCE_DIR}/Dependencies/eigen"
        "${nam_SOURCE_DIR}/Dependencies/nlohmann")
    target_compile_definitions(nam_avx2 PRIVATE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_options(nam_avx2 PRIVATE /bigobj /utf-8 /W0 /arch:AVX2 "$<$<CONFIG:Release>:/O2;/fp:fast>")
endif()

# Formatos: VST3 e aplicação autónoma em todo o lado; no Mac também Audio Unit (AU), o formato
# que o Logic e o GarageBand carregam.
set(BACTONE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BACTONE_FORMATS AU)
endif()

# O separador YOUTUBE (v1.08): o WebView2 da Microsoft (o motor do Edge), só no Windows. O pacote (licença BSD de 3 cláusulas; a parte
# que se liga ao programa é o WebView2LoaderStatic.lib) descarrega-se do nuget.org, sempre a mesma versão. No Mac e no Linux o
# separador não aparece.
set(TONEDRAW_WEB 0)
if(WIN32)
    set(TONEDRAW_WEB 1)
    set(webview2_pasta "${CMAKE_BINARY_DIR}/webview2")
    set(webview2_versao 1.0.2792.45)
    if(NOT EXISTS "${webview2_pasta}/Microsoft.Web.WebView2/build/native/include/WebView2.h")
        file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/${webview2_versao}/microsoft.web.webview2.${webview2_versao}.nupkg"
             "${webview2_pasta}/webview2.zip"
             EXPECTED_HASH SHA256=02ffd77440c09b5ff60f5f06defdc3fb07fb5630077c7cf6115bf6be793f91e3)
        file(ARCHIVE_EXTRACT INPUT "${webview2_pasta}/webview2.zip" DESTINATION "${webview2_pasta}/Microsoft.Web.WebView2")
    endif()
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${webview2_pasta}")
endif()

juce_add_plugin(Bactone
    COMPANY_NAME             "Filipe Alves"
    BUNDLE_ID                com.tonedraw.tonedraw
    PLUGIN_MANUFACTURER_CODE Fial
    PLUGIN_CODE              Bact
    FORMATS                  ${BACTONE_FORMATS}
    # No Mac, a aplicação autónoma tem de pedir licença para usar a entrada de áudio.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O Tonedraw precisa da entrada de audio para ouvir a guitarra."
    PRODUCT_NAME             "Tonedraw"
    # O ícone da aplicação é o mesmo do site.
    ICON_BIG                 "${CMAKE_CURRENT_SOURCE_DIR}/distribuir/site/icone.svg"
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        TRUE
    IS_MIDI_EFFECT           FALSE
    NEEDS_WEBVIEW2           ${TONEDRAW_WEB}
    COPY_PLUGIN_AFTER_BUILD  FALSE)

# A letra do ecrã (v0.85: Rajdhani, da Indian Type Foundry, licença SIL OFL 1.1; ver
# distribuir/licenca-rajdhani.txt): vai dentro do programa, para não depender das letras de cada sistema.
juce_add_binary_data(TonedrawLetras
    NAMESPACE letras
    SOURCES
        Source/Letras/Rajdhani-SemiBold.ttf
        Source/Letras/Rajdhani-Bold.ttf)
set_target_properties(TonedrawLetras PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Os nomes sem marcas dos modelos que vêm com o programa (v1.05; distribuir/modelos-livres.py --nomes).
juce_add_binary_data(TonedrawNomes
    HEADER_NAME BinaryData_nomes.h
    NAMESPACE nomesdeorigem
    SOURCES
        Source/NomesDeOrigem.txt)
set_target_properties(TonedrawNomes PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Os pedais desenhados (v0.49): a cara de cada um, os botões 3D e o footswitch, tirados das maquetas
# aprovadas (desenhos originais; ver Source/PedaisDesenho.h, que diz onde fica cada parte viva). Os fundos
# do ecrã (v0.83: madeira e metal escovado) são fotografias do utilizador.
juce_add_binary_data(TonedrawPedais
    HEADER_NAME BinaryData_pedais.h
    NAMESPACE pedais
    SOURCES
        Source/Pedais/pedal_compressor.jpg
        Source/Pedais/pedal_octaver.jpg
        Source/Pedais/pedal_overdrive.jpg
        Source/Pedais/pedal_boost.jpg
        Source/Pedais/pedal_eq.jpg
        Source/Pedais/pedal_chorus.jpg
        Source/Pedais/pedal_tremolo.jpg
        Source/Pedais/pedal_delay.jpg
        Source/Pedais/pedal_reverb.jpg
        Source/Pedais/botao_3d.png
        Source/Pedais/footswitch.png
        Source/Pedais/fundo_madeira.jpg
        Source/Pedais/fundo_metal.jpg)
set_target_properties(TonedrawPedais PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Bactone PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/NamModel.cpp
    Source/NamMotor.cpp
    Source/Reamostrador.cpp
    Source/Biblioteca.cpp
    Source/Registo.cpp
    Source/GuardaPalco.cpp
    Source/PatchesProntos.cpp
    Source/VolumePatches.cpp
    Source/Atualizar.cpp
    Source/Beta.cpp
    Source/Disposicao.cpp
    Source/Icones.cpp
    Source/Coluna.cpp
    Source/Arpejador.cpp
    Source/SomArpejo.cpp
    Source/Pedais.cpp
    Source/Reverb.cpp
    Source/Delay.cpp
    Source/Afinador.cpp
    Source/Aspeto.cpp
    Source/Looper.cpp
    Source/Faixa.cpp
    Source/Gravador.cpp
    Source/Sintetizador.cpp
    Source/OuvidoCordas.cpp
    Source/SintePoli.cpp
    Source/Oitava.cpp
    Source/Lingua.cpp
    Source/Ajuda.cpp
    Source/Palco.cpp
    Source/PedalDesenhado.cpp
    Source/PainelColuna.cpp
    Source/PainelLado.cpp
    Source/PaginaFaixas.cpp
    Source/EcraPedais.cpp
    Source/PrimeiraVez.cpp
    Source/PaginaYoutube.cpp)

# O commit de onde se compilou (aparece no cabeçalho do Palco, ao lado da versão): para se saber
# qual versão está mesmo a correr. Sem git (zip do código-fonte), fica vazio.
execute_process(COMMAND git rev-parse --short HEAD
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE TONEDRAW_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET RESULT_VARIABLE TONEDRAW_COMMIT_ERRO)
if(NOT TONEDRAW_COMMIT_ERRO EQUAL 0)
    set(TONEDRAW_COMMIT "")
endif()

# O número da versão publicada (o fluxo «Versão» do GitHub passa -DTONEDRAW_NUMERO=<n.º da
# execução>; numa compilação à mão fica 0 e o programa não procura versões novas).
set(TONEDRAW_NUMERO 0 CACHE STRING "Número da versão publicada (0: compilação à mão)")

target_compile_definitions(Bactone PUBLIC
    TONEDRAW_NUMERO=${TONEDRAW_NUMERO}
    TONEDRAW_COMMIT="${TONEDRAW_COMMIT}"
    JUCE_WEB_BROWSER=${TONEDRAW_WEB}
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(Bactone PRIVATE /utf-8)
endif()
if(TONEDRAW_WEB)
    target_compile_definitions(Bactone PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
endif()

# ASIO (Windows): precisa do ASIO SDK da Steinberg em externo/asiosdk.
# O SDK não vai para o git (a licença da Steinberg não deixa redistribuí-lo).
set(BACTONE_ASIO_SDK "${CMAKE_CURRENT_SOURCE_DIR}/externo/asiosdk/common" CACHE PATH "Pasta 'common' do ASIO SDK")
if(WIN32 AND EXISTS "${BACTONE_ASIO_SDK}/iasiodrv.h")
    message(STATUS "Bactone: ASIO ativado (${BACTONE_ASIO_SDK})")
    target_compile_definitions(Bactone PUBLIC JUCE_ASIO=1)
    target_include_directories(Bactone PUBLIC "${BACTONE_ASIO_SDK}")
else()
    message(STATUS "Bactone: ASIO SDK não encontrado, compila sem ASIO")
endif()

target_link_libraries(Bactone
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_cryptography
        nam_core
        TonedrawLetras
        TonedrawNomes
        TonedrawPedais
        $<$<PLATFORM_ID:Windows>:crypt32>
        $<$<PLATFORM_ID:Windows>:bcrypt>
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# No Mac, o linker deixava de fora os ficheiros do NAM que só registam as arquiteturas (Linear,
# WaveNet...) num inicializador estático, porque nada lhes chama: os modelos não carregavam ("No
# config parser registered for architecture"). -force_load mete a biblioteca inteira.
if(APPLE)
    target_link_options(Bactone INTERFACE "LINKER:-force_load,$<TARGET_FILE:nam_core>")
endif()

# A DLL do motor AVX2 vai para ao lado do programa e para dentro do pacote do VST3 (ao lado do
# .vst3, em Contents\x86_64-win), onde o NamMotor.cpp a procura.
if(TARGET nam_avx2)
    target_compile_definitions(Bactone PUBLIC TONEDRAW_NAM_AVX2_DLL="${TONEDRAW_NAM_AVX2_DLL}.dll")
    add_dependencies(Bactone nam_avx2)
    foreach(alvo Bactone_Standalone Bactone_VST3)
        if(TARGET ${alvo})
            add_custom_command(TARGET ${alvo} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:nam_avx2> $<TARGET_FILE_DIR:${alvo}>
                VERBATIM)
        endif()
    endforeach()
endif()

# Teste automático: build\Release\BactoneTeste.exe (no Mac: build-mac/BactoneTeste)
add_executable(BactoneTeste Testes/Teste.cpp)
target_link_libraries(BactoneTeste PRIVATE Bactone)
# Reaproveita o código já compilado do plugin: só precisa dos mesmos includes e defines.
target_include_directories(BactoneTeste PRIVATE $<TARGET_PROPERTY:Bactone,INCLUDE_DIRECTORIES>)
target_compile_definitions(BactoneTeste PRIVATE $<TARGET_PROPERTY:Bactone,COMPILE_DEFINITIONS>
    BACTONE_NAM_EXEMPLOS="${nam_SOURCE_DIR}/example_models")
# O main() dos testes declara dezenas de processadores (cada um grande) e o compilador reserva
# lugar para todos de uma vez: com a pilha por omissão (1 MB no Windows) rebentava. 16 MB.
if(MSVC)
    target_compile_options(BactoneTeste PRIVATE /utf-8)
    # (v1.12: 64 MB; com 16 MB a função dos testes, com mais de 220 processadores em variáveis locais, rebentou a pilha no Windows)
    target_link_options(BactoneTeste PRIVATE /STACK:67108864)
elseif(APPLE)
    target_link_options(BactoneTeste PRIVATE -Wl,-stack_size,0x4000000)
endif()
if(TARGET nam_avx2)
    add_custom_command(TARGET BactoneTeste POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:nam_avx2> $<TARGET_FILE_DIR:BactoneTeste>
        VERBATIM)
endif()
