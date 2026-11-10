cmake_minimum_required(VERSION 3.22)
project(Bactone VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# O JUCE é descarregado do GitHub na primeira configuração.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Bactone
    COMPANY_NAME             "Filipe Alves"
    PLUGIN_MANUFACTURER_CODE Fial
    PLUGIN_CODE              Bact
    FORMATS                  VST3 Standalone
    PRODUCT_NAME             "Bactone"
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(Bactone PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp)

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
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Teste automático: build\Release\BactoneTeste.exe
add_executable(BactoneTeste Testes/Teste.cpp)
target_link_libraries(BactoneTeste PRIVATE Bactone)
# Reaproveita o código já compilado do plugin: só precisa dos mesmos includes e defines.
target_include_directories(BactoneTeste PRIVATE $<TARGET_PROPERTY:Bactone,INCLUDE_DIRECTORIES>)
target_compile_definitions(BactoneTeste PRIVATE $<TARGET_PROPERTY:Bactone,COMPILE_DEFINITIONS>)
if(MSVC)
    target_compile_options(BactoneTeste PRIVATE /utf-8)
endif()
