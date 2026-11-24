cmake_minimum_required(VERSION 3.22)

# Mac: um só programa para os Macs com chip Apple (arm64) e com Intel (x86_64), a partir do
# macOS 11. Tem de vir antes do project(); no Windows estas variáveis são ignoradas.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquiteturas do Mac")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS mínimo")

project(Bactone VERSION 0.20.0)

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
    GIT_TAG        v0.6.0
    GIT_SHALLOW    ON
    GIT_SUBMODULES "Dependencies/eigen"
    SOURCE_SUBDIR  sem-cmake)
FetchContent_MakeAvailable(nam)

file(GLOB NAM_SOURCES "${nam_SOURCE_DIR}/NAM/*.cpp" "${nam_SOURCE_DIR}/NAM/*/*.cpp")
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

# Formatos: VST3 e aplicação autónoma em todo o lado; no Mac também Audio Unit (AU), o formato
# que o Logic e o GarageBand carregam.
set(BACTONE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BACTONE_FORMATS AU)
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
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(Bactone PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/NamModel.cpp
    Source/Reamostrador.cpp
    Source/Biblioteca.cpp
    Source/Disposicao.cpp
    Source/Arpejador.cpp
    Source/Pedais.cpp
    Source/Afinador.cpp
    Source/Aspeto.cpp
    Source/Looper.cpp
    Source/Gravador.cpp
    Source/Sintetizador.cpp
    Source/Oitava.cpp
    Source/Palco.cpp)

target_compile_definitions(Bactone PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(Bactone PRIVATE /utf-8)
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
        nam_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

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
    target_link_options(BactoneTeste PRIVATE /STACK:16777216)
elseif(APPLE)
    target_link_options(BactoneTeste PRIVATE -Wl,-stack_size,0x1000000)
endif()
