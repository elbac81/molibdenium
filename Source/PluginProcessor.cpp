#include "PluginProcessor.h"
#include <optional>
#include "PluginEditor.h"
#include "MidiMap.h"
#include "NamModel.h"
#include "VolumeNam.h"
#include "PastaUtilizador.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdlib>
#include <filesystem>
#include <thread>

namespace
{
    constexpr double maxDelaySeconds = fx::Delay::maxSegundos;   // (v1.12: 4 s; antes 2)

    // Os nomes dos parâmetros escrevem-se no código em UTF-8 (const char*) ou já como String.
    juce::String utf8 (const char* texto) { return juce::String::fromUTF8 (texto); }
    const juce::String& utf8 (const juce::String& texto) { return texto; }

    float knobToDb (float knob) { return (knob - 5.0f) * 2.4f; }   // 0..10 -> -12..+12 dB
    float dbGain (float db)     { return juce::Decibels::decibelsToGain (db); }

   #if JUCE_WINDOWS
    // A aplicação autónoma guarda a placa de som e o último som em
    // %APPDATA%\<nome>\<nome>.settings. Com o nome novo (Tonedraw), traz o ficheiro do
    // "Molibdenium" (ou do "Guitar for Idiots") antes de o JUCE o ler, para não ter de escolher a
    // placa outra vez.
    // Corre ao carregar o programa (antes do main), por isso usa só a biblioteca padrão.
    [[maybe_unused]] const bool definicoesTrazidas = []
    {
        namespace fs = std::filesystem;
        wchar_t* appData = nullptr;
        size_t tamanho = 0;
        if (_wdupenv_s (&appData, &tamanho, L"APPDATA") != 0 || appData == nullptr)
            return false;
        const fs::path base (appData);
        std::free (appData);

        std::error_code erro;
        const auto novo = base / L"Tonedraw" / L"Tonedraw.settings";
        if (fs::exists (novo, erro))
            return false;
        for (const auto* nome : { L"Molibdenium", L"Guitar for Idiots" })
        {
            const auto antigo = base / nome / (std::wstring (nome) + L".settings");
            if (fs::exists (antigo, erro))
            {
                fs::create_directories (novo.parent_path(), erro);
                return fs::copy_file (antigo, novo, erro);
            }
        }
        return false;
    }();
   #endif
}

const juce::StringArray BactoneProcessor::ampNames { "Clean", "Crunch", "Lead" };
const juce::StringArray BactoneProcessor::arpPatternNames { "Sobe", "Desce", "Sobe e desce",
                                                            juce::String::fromUTF8 ("Aleatório"), "Duas oitavas",
                                                            "Fora para dentro", "Dentro para fora", "Baixo e notas" };
const juce::StringArray BactoneProcessor::arpDivisionNames { "Colcheias", "Semicolcheias", "Tercinas", juce::String::fromUTF8 ("Semínimas") };
// (v1.27) «Ao 1.º acorde» vem no fim, para os sons guardados (que guardam o número da opção) ficarem como estavam.
const juce::StringArray BactoneProcessor::arpAttackNames { "2 ataques", "3 ataques", "4 ataques", "5 ataques", "6 ataques", "7 ataques", "8 ataques",
                                                          juce::String::fromUTF8 ("Ao 1.º acorde") };
const juce::StringArray BactoneProcessor::arpOitavaNames { "1 oitava", "2 oitavas", "3 oitavas", "4 oitavas" };
const juce::StringArray BactoneProcessor::arpNumPassosNames { "1 passo", "2 passos", "3 passos", "4 passos", "5 passos", "6 passos", "7 passos", "8 passos",
                                                              "9 passos", "10 passos", "11 passos", "12 passos", "13 passos", "14 passos", "15 passos", "16 passos" };
const juce::StringArray BactoneProcessor::arpPosNames { "Frente do amp", "Loop", "Post" };
const juce::StringArray BactoneProcessor::arpPassoNames { "Nota", "Acento", "Ligada", "Pausa", "Ratchet x2", "Ratchet x3", "Talvez" };
const juce::StringArray BactoneProcessor::arpEuHitsNames { "Desligado", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };
const juce::StringArray BactoneProcessor::arpEuRodarNames { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };
const juce::StringArray BactoneProcessor::arpVozNames { "Como tocaste", "Acorde arrumado" };
const juce::StringArray BactoneProcessor::exprModeNames { "Desligado", "Volume", "Wah", juce::String::fromUTF8 ("Parâmetro") };
const std::array<std::pair<const char*, const char*>, 10> BactoneProcessor::exprTargets { {
    { "synth_mix", "Mistura do sintetizador" }, { "synth_filter", "Filtro do sintetizador" },
    { "reverb_mix", "Mistura do reverb" }, { "delay_mix", "Mistura do delay" }, { "delay_fb", "Repetições do delay" },
    { "gain", "Drive" }, { "fuzz_drive", "Drive do fuzz" }, { "oct_level", "Oitava do octaver" },
    { "arp_level", "Nível do arpejo" }, { "chorus_rate", "Velocidade do chorus" } } };
const juce::StringArray BactoneProcessor::synthWaveNames { "Quadrada", "Oitava abaixo", "Dente de serra", "Pad", "Supersaw" };
const juce::StringArray BactoneProcessor::synthPosNames { "Antes do amp", "Ao lado do amp" };
const std::array<const char*, 5> BactoneProcessor::graphicEqIds { "geq_80", "geq_240", "geq_750", "geq_2200", "geq_6600" };
const std::array<const char*, 5> BactoneProcessor::graphicEqNames { "80 Hz", "240 Hz", "750 Hz", "2,2 kHz", "6,6 kHz" };
const std::array<const char*, 10> BactoneProcessor::graphicEq10Ids { "geq10_100", "geq10_160", "geq10_250", "geq10_400", "geq10_630",
                                                                     "geq10_1000", "geq10_1600", "geq10_2500", "geq10_4000", "geq10_6300" };
const std::array<const char*, 7> BactoneProcessor::graphicEq7Ids { "geq7_100", "geq7_200", "geq7_400", "geq7_800",
                                                                   "geq7_1600", "geq7_3200", "geq7_6400" };
const std::array<const char*, 7> BactoneProcessor::graphicEq7Names { "100 Hz", "200 Hz", "400 Hz", "800 Hz", "1,6 kHz", "3,2 kHz", "6,4 kHz" };
const std::array<const char*, 10> BactoneProcessor::graphicEq10Names { "100 Hz", "160 Hz", "250 Hz", "400 Hz", "630 Hz",
                                                                       "1 kHz", "1,6 kHz", "2,5 kHz", "4 kHz", "6,3 kHz" };
// Até à v0.30 havia mais dois (Acordes e Acordes rápido, 2 e 3): com dois valores, um preset antigo
// com 2 ou 3 fica preso ao 1 ao carregar (PresetManager::sanitise), o Moderno, como o Natural (que
// estava no 1).
const juce::StringArray BactoneProcessor::octModeNames { juce::String::fromUTF8 ("Clássico"), "Moderno" };
const juce::StringArray BactoneProcessor::octKeyNames { "Segurar", "Trinco" };
const juce::StringArray BactoneProcessor::odVoiceNames { "Suave", juce::String::fromUTF8 ("Médios"), "Transparente", juce::String::fromUTF8 ("Clássico"), "Corte duro", "Apertado",
                                                        "Rato", "Laranja", "Setenta", "Azul", "Aberto", "Discreto", "Natural", juce::String::fromUTF8 ("Britânica"), "Metal" };   // (v1.06: a Captura NAM saiu daqui para o pedal dela)
const juce::StringArray BactoneProcessor::odVoice2Names { "Suave", juce::String::fromUTF8 ("Médios"), "Transparente", juce::String::fromUTF8 ("Clássico"), "Corte duro", "Apertado",
                                                         "Rato", "Laranja", "Setenta", "Azul", "Aberto", "Discreto", "Natural", juce::String::fromUTF8 ("Britânica"), "Metal" };
const juce::StringArray BactoneProcessor::odDiodeNames { juce::String::fromUTF8 ("Silício"), juce::String::fromUTF8 ("Germânio"), "LED", juce::String::fromUTF8 ("Assimétrico"),
                                                        "MOSFET", "Schottky", juce::String::fromUTF8 ("Sem díodos"), "Do modo" };
// v0.91: os díodos em série, onde cortam as distorções e o amp. op. delas.
const juce::StringArray BactoneProcessor::odSeriesNames { "Do modo", "1 + 1", "2 + 1", "2 + 2", "3 + 2" };
const juce::StringArray BactoneProcessor::odLowsNames { "Cheio", "Normal", "Apertado" };
const juce::StringArray BactoneProcessor::odToneTypeNames { "Do modo", juce::String::fromUTF8 ("Inclinação"), "Cava", "Filtro", "Grave + agudo" };
const juce::StringArray BactoneProcessor::odGainNames { "-8 dB", "0 dB", "+8 dB" };
const juce::StringArray BactoneProcessor::odAlimNames { "9 V", "18 V", "Pilha fraca" };
const juce::StringArray BactoneProcessor::odStackNames { "Desligado", juce::String::fromUTF8 ("1 → 2"), juce::String::fromUTF8 ("2 → 1"), "Paralelo" };
const juce::StringArray BactoneProcessor::odClipNames { "Do modo", juce::String::fromUTF8 ("No laço"), juce::String::fromUTF8 ("À massa"), "Os dois" };
const juce::StringArray BactoneProcessor::odOpampNames { "Do modo", juce::String::fromUTF8 ("Rápido"), "Lento" };
const juce::StringArray BactoneProcessor::qualityNames { "Normal", "Alta (2x)", juce::String::fromUTF8 ("Máxima (4x)") };
// v0.40: a Qualidade do Overdrive tem a sua lista. Normal passou a 4x (menos aliasing por omissão),
// Alta a 8x, Máxima a 16x, e Leve (no fim, para os presets antigos continuarem a abrir no mesmo
// sítio) é o 1x de antes, para portáteis fracos (a poupança de CPU usa-a).
const juce::StringArray BactoneProcessor::odSupplyNames { "9 V", "18 V" };
const juce::StringArray BactoneProcessor::odQualityNames { "Normal (4x)", "Alta (8x)", juce::String::fromUTF8 ("Máxima (16x)"), juce::String::fromUTF8 ("Leve (portáteis)") };
// Ecrã novo (v0.36): o Synth e o Arpeggiator logo a seguir ao compressor (onde o synth "antes do
// amp" sempre entrou), o Phaser e o Univibe no loop, antes do chorus (assim não somam o estéreo dele).
// A ordem é a dos enum Pedal (PluginProcessor.h).
// v1.06: o pedal NAM (a captura que era um modo do Overdrive), a seguir a ele.
const std::array<const char*, 10> BactoneProcessor::pedaisFrente { "COMPRESSOR", "SINTETIZADOR", "ARPEJO", "OCTAVER", "FUZZ", "OVERDRIVE", "PEDAL NAM",
                                                                  "BOOST", "AUTO-WAH", "PITCH" };
const std::array<const char*, 7> BactoneProcessor::pedaisLoop { "PARAM EQ", "PHASER", "UNIVIBE", "CHORUS", "FLANGER", "TREMOLO", "SLICER" };
// v0.34: as figuras do Flanger (um ciclo do LFO), as Divisões e os Padrões do Slicer.
const juce::StringArray BactoneProcessor::flangerSyncNames { "Do TAP", "1/4", "1/2", "1 compasso", "2 compassos", "4 compassos" };
const juce::StringArray BactoneProcessor::movimentoSyncNames { "Do TAP", "1/8", "1/4", "1/2", "1 compasso", "2 compassos", "4 compassos",
                                                                "1/4 pont.", "1/4 terc.", "1/8 pont.", "1/8 terc.", "1/16" };
const juce::StringArray BactoneProcessor::sonsPoliNomes = []
{
    juce::StringArray nomes;
    for (int i = 0; i < synth::SintePoli::numSons(); ++i)
        nomes.add (juce::String::fromUTF8 (synth::SintePoli::nomeDoSom (i)));
    return nomes;
}();
const juce::StringArray BactoneProcessor::synthOitavaNames { "-1", "0", "+1" };
const juce::StringArray BactoneProcessor::slicerDivNames { "1/4", "1/8 pont.", "1/8", "1/8 terc.",
                                                           "1/16", "1/16 terc." };
const juce::StringArray BactoneProcessor::slicerPassoNames { "Cheio", "Meio", "Fraco", "Mudo" };
const juce::StringArray BactoneProcessor::phaserModoNames { "Moderno", juce::String::fromUTF8 ("Clássico"), "Vibrato", "Sobe sem fim", "Desce sem fim" };
const juce::StringArray BactoneProcessor::slicerPatternNames { "Alternado", "Galope", "Clave", "Sincopado", juce::String::fromUTF8 ("Três e pausa"), "Pulsos",
                                                                "Pares", "Tresillo", "Contratempo", "Pares fora", "Corrida", "Quebrado" };
// Os nomes dos tipos de boost em inglês nas duas línguas (pedido do utilizador, v0.30).
const juce::StringArray BactoneProcessor::boostTypeNames { "Clean", "Standout Mid", "Standout Hi", "Chubby", "Cozy",
                                                           "Germanium Hi", "Tight", "Transparent", "Tape Pre" };   // os 4 últimos: v0.48
const juce::StringArray BactoneProcessor::boostVozNames { "Limpo", juce::String::fromUTF8 ("Médios"), "Agudos", "Gordo" };
const std::array<const char*, 5> BactoneProcessor::channelKnobIds { "gain", "bass", "mid", "treble", "master" };

// As divisões, em tempos. A ordem é a que os parâmetros já tinham (os estados guardados trazem o número), com as da v1.10 no fim: assim todos
// os efeitos têm as mesmas. Quem as mostra põe-nas por outra ordem (ver getOrdemSync).
// O tremolo e o delay (que fica sem os compassos): do TAP, 1/4, 1/8 pont., 1/8, 1/8 terc., 1/16; 1/2, 1/4 pont., 1/4 terc., 1, 2 e 4 compassos.
static constexpr float syncBeats[] = { 0.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 2.0f, 1.5f, 2.0f / 3.0f, 4.0f, 8.0f, 16.0f };
// O Chorus, o Phaser e o Univibe: do TAP, 1/8, 1/4, 1/2, 1, 2 e 4 compassos; 1/4 pont., 1/4 terc., 1/8 pont., 1/8 terc., 1/16.
static constexpr float movimentoBeats[] = { 0.0f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 1.5f, 2.0f / 3.0f, 0.75f, 1.0f / 3.0f, 0.25f };

const std::vector<int>& BactoneProcessor::getOrdemSync (const juce::String& id)
{
    // Do TAP; 4, 2 e 1 compassos, 1/2; e cada figura com a pontuada antes e a tercina depois: 1/4 pont., 1/4, 1/4 terc., 1/8 pont., 1/8, 1/8 terc., 1/16.
    static const std::vector<int> delay { 0, 9, 6, 7, 1, 8, 2, 3, 4, 5 }, tremolo { 0, 11, 10, 9, 6, 7, 1, 8, 2, 3, 4, 5 }, movimento { 0, 6, 5, 4, 3, 7, 2, 8, 9, 1, 10, 11 };
    static const std::vector<int> nenhuma;
    return id == "delay_sync" ? delay : id == "trem_sync" ? tremolo : id == "chorus_sync" || id == "phaser_sync" || id == "univibe_sync" ? movimento : nenhuma;
}

// (v1.10) Os efeitos que podem ter a velocidade do TAP (ou do botão) ou uma divisão do andamento (o Slicer, o arpejador e o LFO do Auto-wah estão sempre a tempo).
struct EfeitoATempo { const char *sincronia, *velocidade; bool eDelay; };
static constexpr EfeitoATempo efeitosATempo[] {
    { "delay_sync", "delay_time", true },
    { "trem_sync", "trem_rate", false },
    { "chorus_sync", "chorus_rate", false },
    { "phaser_sync", "phaser_rate", false },
    { "univibe_sync", "univibe_rate", false },
};

BactoneProcessor::BactoneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Bactone", createLayout (lingua::dosNomes())),
      presets (params, [this] { restoreExtrasFromState(); passaAoPatch (-1, {}); takePresetSnapshot(); queuePresetProgramChange(); trocasDePreset.fetch_add (1); }, [this] { storeChannelKnobs (knobAmp); })
{
    // Os modelos que vêm com o programa entram na biblioteca na primeira vez (v0.99).
    const int modelosCopiados = biblioteca::juntaModelosDeOrigem (biblioteca::pastaModelosDeOrigem(), biblioteca::pastaNam(),
                                                                  biblioteca::pastaIr());
    heldNote.fill (-1);
    heldCC.fill (-1);
    params.state.setProperty (marcaDelay062, true, nullptr);
    params.state.setProperty (marcaComp108, true, nullptr);
    params.state.setProperty (marcaGate061, true, nullptr);   // o que se guardar daqui já tem o gate de agora
    ordemSoa = ordemCodigo (nullptr, nullptr);   // a ordem de sempre
    leOrdemDoEstado (true);
    leNaFilaDoEstado (true);
    pGateOn     = raw ("gate_on");
    pGateThresh = raw ("gate_thresh");
    pBoostOn    = raw ("boost_on");
    pBoostLevel = raw ("boost_level");
    pBoostTreble = raw ("boost_treble");
    pOdVoice    = raw ("od_voice");
    pOdQuality  = raw ("od_quality");
    pFuzzQuality = raw ("fuzz_quality");
    pOdBass     = raw ("od_bass");

    pAmp    = raw ("amp");
    pInput  = raw ("input");
    pGain   = raw ("gain");
    pBass   = raw ("bass");
    pMid    = raw ("mid");
    pTreble = raw ("treble");
    pMaster = raw ("master");
    pSaida  = raw ("saida");
    pAperto = raw ("nam_tight");
    pCab    = raw ("cab");
    pLoopAntes = raw ("loop_antes_cab");
    for (int u = 0; u < numOutboards; ++u)
    {
        auto& o = outboards[(size_t) u];
        o.on = params.getRawParameterValue (outboardParam (u, "on"));
        o.drive = params.getRawParameterValue (outboardParam (u, "drive"));
        o.mix = params.getRawParameterValue (outboardParam (u, "mix"));
        o.level = params.getRawParameterValue (outboardParam (u, "level"));
        o.estavel = params.getRawParameterValue (outboardParam (u, "estavel"));
    }

    pDelayOn   = raw ("delay_on");
    pDelayTime = raw ("delay_time");
    pDelayFb   = raw ("delay_fb");
    pDelayMix  = raw ("delay_mix");

    pReverbOn   = raw ("reverb_on");
    pReverbSize = raw ("reverb_size");
    pReverbMix  = raw ("reverb_mix");

    pArpOn       = raw ("arp_on");
    pArpPattern  = raw ("arp_pattern");
    pArpDivision = raw ("arp_division");
    pArpLevel    = raw ("arp_level");
    pArpSync     = raw ("arp_sync");
    pArpPos      = raw ("arp_pos");
    for (int i = 0; i < 16; ++i)
    {
        pArpPassos[(size_t) i] = raw (("arp_p" + juce::String (i + 1)).toRawUTF8());
        pSlicerPassos[(size_t) i] = raw (("slicer_p" + juce::String (i + 1)).toRawUTF8());
    }

    pOctOn      = raw ("oct_on");
    pOctLevel   = raw ("oct_level");
    pOctDry     = raw ("oct_dry");
    pFuzzOn     = raw ("fuzz_on");
    pFuzzDrive  = raw ("fuzz_drive");
    pFuzzTone   = raw ("fuzz_tone");
    pFuzzLevel  = raw ("fuzz_level");
    pChorusOn    = raw ("chorus_on");
    pChorusRate  = raw ("chorus_rate");
    pChorusDepth = raw ("chorus_depth");
    pChorusMix   = raw ("chorus_mix");
    pExpr       = raw ("expr");
    pExprMode   = raw ("expr_mode");
    pExprInvert = raw ("expr_invert");
    pTunerOn    = raw ("tuner_on");
    pPerChannel = raw ("per_channel");
    pCompOn      = raw ("comp_on");
    pCompSustain = raw ("comp_sustain");
    pCompLevel   = raw ("comp_level");
    pLoopLevel   = raw ("loop_level");
    pLoop1Btn    = raw ("loop_1btn");
    indiceBotaoLooper = paramIndex ("loop_btn");
    indiceTap = paramIndex ("tap_btn");
    startTimer (1000);   // o automático da Qualidade (v1.23)
    // Rodar o BPM à mão vale como um Tap: senão, depois de um Tap não fazia nada.
    rodaBpm.rodou = [this]
    {
        // (o valor do próprio parâmetro: o pMetBpm só se escreve depois de este aviso chegar)
        if (auto* p = params.getParameter ("met_bpm"))
        {
            tapFixo = p->convertFrom0to1 (p->getValue());
            arpeggiator.poeBpm (tapFixo.load());
        }
    };
    if (auto* p = params.getParameter ("met_bpm"))
        p->addListener (&rodaBpm);
    for (int i = 0; i < numEfeitosATempo; ++i)
        if (auto* p = params.getParameter (efeitosATempo[i].velocidade))
        {
            indiceVelocidade[(size_t) i] = p->getParameterIndex();
            indiceSincronia[(size_t) i] = paramIndex (efeitosATempo[i].sincronia);
            auto& roda = rodaVelocidade[(size_t) i];
            roda.rodou = [this, i] { poeLivre (i); };
            p->addListener (&roda);
        }
    indiceExpr = paramIndex ("expr");
    pMetOn       = raw ("met_on");
    pMetLevel    = raw ("met_level");
    pMetBpm      = raw ("met_bpm");
    pSynthOn     = raw ("synth_on");
    pSynthWave   = raw ("synth_wave");
    pSynthPos    = raw ("synth_pos");
    pSynthMix    = raw ("synth_mix");
    pSynthFilter = raw ("synth_filter");
    pSynthReso   = raw ("synth_reso");
    pSynthEnv    = raw ("synth_env");
    pSynthAttack = raw ("synth_attack");

    // Todos os canais começam com os mesmos botões.
    for (int a = 0; a < numAmps; ++a)
        storeChannelKnobs (a);
    knobAmp = (int) pAmp->load();
    params.addParameterListener ("amp", this);
    params.addParameterListener ("od_quality", this);
    params.addParameterListener ("fuzz_quality", this);
    params.addParameterListener ("combo", this);
    for (int i = 0; i < numPatches; ++i)
        params.addParameterListener (paramDoPatch (i), this);

    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            target = -1;
    midiLearnFile = defaultMidiLearnFile();
    loadMidiLearn();

    for (auto& level : namInputLevels)
        level = std::numeric_limits<double>::quiet_NaN();
    calibrationFile = defaultCalibrationFile();
    loadCalibration();
    setNamQualityFile (defaultNamQualityFile());
    NamModel::guardaMedidasEm (pastaUtilizador().getChildFile ("Medidas dos modelos.txt"));   // v1.03

    // v1.02: na primeira vez (acabados de copiar os modelos que vêm com o programa), um modelo em
    // cada canal, para o amp não abrir «SEM MODELO». Um estado guardado (projeto, sessão) que se
    // abra depois passa por cima, como sempre.
    if (modelosCopiados > 0)
        poeModelosPorOmissao (biblioteca::pastaNam());
}

bool BactoneProcessor::odSemEfeito (const juce::String& id) const
{
    using OD = fx::Overdrive;
    if (! id.startsWith ("od_"))
        return false;
    auto valor = [this] (const char* p) { return juce::roundToInt (params.getRawParameterValue (p)->load()); };
    const bool doisAndares = valor ("od_stack") != 0;
    if (id == "od_voice2" || id == "od_drive2")
        return ! doisAndares;
    if (id == "od_solo_db")
        return valor ("od_solo") == 0;
    const int tom = valor ("od_tonetype");
    auto semEfeitoNoModo = [&] (int v)
    {
        const bool novo = OD::modoNovo (v);
        if (id == "od_diode" || id == "od_series") return ! OD::modoDiodos (v);
        if (id == "od_clip" || id == "od_opamp")   return ! novo;
        if (id == "od_tonetype")                   return ! novo;
        if (id == "od_tonebass")                   return ! novo || tom != OD::tomGraveAgudo;
        if (id == "od_lows")                       return ! novo;
        if (id == "od_gain")                       return ! OD::modoCircuito (v);
        if (id == "od_supply")                     return v == OD::corteDuro;
        return false;
    };
    // (o 2.º andar fica com os seus díodos e com onde corta do modo dele; o resto é comum aos dois)
    const bool soDoPrimeiro = id == "od_diode" || id == "od_series" || id == "od_clip";
    return semEfeitoNoModo (valor ("od_voice")) && (! doisAndares || soDoPrimeiro || semEfeitoNoModo (valor ("od_voice2")));
}

void BactoneProcessor::poeModelosPorOmissao (const juce::File& pasta)
{
    const auto lista = biblioteca::modelosNam (pasta);
    const biblioteca::Categoria categorias[numAmps] { biblioteca::Categoria::limpo, biblioteca::Categoria::crunch,
                                                      biblioteca::Categoria::distorcido };
    for (int amp = 0; amp < numAmps; ++amp)
        if (getNamModelFile (amp) == juce::File())
            if (const auto f = biblioteca::modeloPorOmissao (lista, categorias[amp], pasta); f != juce::File())
            {
                juce::String erro;
                loadNamModel (amp, f, erro);
            }
}

BactoneProcessor::~BactoneProcessor()
{
    stopTimer();
    for (int i = 0; i < numEfeitosATempo; ++i)
        if (auto* p = params.getParameter (efeitosATempo[i].velocidade))
            p->removeListener (&rodaVelocidade[(size_t) i]);
    if (auto* p = params.getParameter ("met_bpm"))
        p->removeListener (&rodaBpm);
    params.removeParameterListener ("amp", this);
    params.removeParameterListener ("od_quality", this);
    params.removeParameterListener ("fuzz_quality", this);
    params.removeParameterListener ("combo", this);
    for (int i = 0; i < numPatches; ++i)
        params.removeParameterListener (paramDoPatch (i), this);
    cancelPendingUpdate();
    prontos.liga (false);

    for (auto& c : irCanais)
    {
        delete c.entrada.exchange (nullptr);
        delete c.devolvida.exchange (nullptr);
        delete std::exchange (c.porDevolver, nullptr);
    }

    const juce::ScopedLock lock (namTrocaLock);
    apagaLixo();
    for (auto& c : namCanais)
    {
        delete c.entrada.exchange (nullptr);
        delete c.atual;
        delete c.saindo;
        c.atual = c.saindo = nullptr;
    }
}

// v0.98 (rapidez): os parâmetros pelo endereço do nome (texto fixo no código), numa tabela sem
// reservas de memória e sem trancas; a procura pelo nome na árvore do JUCE gastava ~10 % do CPU.
// Só para nomes escritos no código (o endereço não muda); os outros vão pela procura normal.
std::atomic<float>* BactoneProcessor::rawParam (const char* id) const
{
    const auto h = (size_t) (((std::uint64_t) reinterpret_cast<std::uintptr_t> (id) * 0x9E3779B97F4A7C15ull) >> (64 - 10));
    for (size_t k = 0; k < 16; ++k)
    {
        auto& c = cacheParams[(h + k) & (numCacheParams - 1)];
        const char* chave = c.chave.load (std::memory_order_acquire);
        if (chave == id)
        {
            if (auto* v = c.valor.load (std::memory_order_acquire))
                return v;
            break;   // outra thread a meio de o pôr
        }
        if (chave == nullptr)
        {
            const char* esperado = nullptr;
            if (c.chave.compare_exchange_strong (esperado, id, std::memory_order_acq_rel))
            {
                auto* v = params.getRawParameterValue (id);
                c.valor.store (v, std::memory_order_release);
                return v;
            }
            if (esperado == id)
                break;
        }
    }
    return params.getRawParameterValue (id);
}

// v0.47 (pedido do utilizador, 04/12/2026): os botões de cada pedal começam a meio do curso (50 %,
// com a curva do botão: o meio de um botão com o centro noutro sítio é esse centro). Ficam como estavam
// os que ligariam um efeito a mais ou cortariam som a meio (duas oitavas abaixo, shimmer, ducking,
// pré-atraso, ataque do sintetizador, swing, as misturas em paralelo do compressor e do overdrive, os
// filtros do delay, o aperto do overdrive, os EQ), o intervalo do Pitch, o gate e o amp.
const std::set<juce::String>& BactoneProcessor::botoesAMeio()
{
    static const std::set<juce::String> ids {
        "boost_level", "boost_focus",
        "comp_sustain", "comp_level", "comp_attack", "comp_release",
        "oct_level", "oct_dry", "oct_up_level", "oct_tone", "oct_color",
        "od_drive", "od_tone", "od_level", "od_bass", "od_mid", "od_mid_freq",
        "phaser_rate", "phaser_depth", "phaser_fb",
        "trem_rate", "trem_depth",
        "fuzz_drive", "fuzz_tone", "fuzz_level",
        "delay_time", "delay_fb", "delay_mix", "delay_age",
        "reverb_size", "reverb_mix", "reverb_damp",
        "chorus_rate", "chorus_depth", "chorus_mix",
        "synth_mix", "synth_filter", "synth_reso", "synth_env",
        "arp_level", "arp_gate", "arp_tone",
        "univibe_rate", "univibe_depth", "univibe_level",
        "flanger_rate", "flanger_delay", "flanger_depth", "flanger_fb", "flanger_mix",
        "awah_sens", "awah_freq", "awah_range", "awah_q", "awah_attack", "awah_release", "awah_level",
        "pitch_mix", "slicer_depth", "slicer_smooth"
    };
    return ids;
}

std::map<juce::String, float>& BactoneProcessor::valoresDeAntesMutavel()
{
    static std::map<juce::String, float> antes;
    return antes;
}

const std::map<juce::String, float>& BactoneProcessor::valoresDeAntes()
{
    if (valoresDeAntesMutavel().empty())
        createLayout (lingua::Lingua::pt);   // enche-o (só os valores; o layout deita-se fora)
    return valoresDeAntesMutavel();
}

juce::AudioProcessorValueTreeState::ParameterLayout BactoneProcessor::createLayout (lingua::Lingua lingua, std::map<juce::String, juce::String>* nomesPt)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // O nome na língua pedida (e o português guardado, se for pedido).
    auto nome = [lingua, nomesPt] (const char* id, const auto& textoPt)
    {
        const String pt = utf8 (textoPt);
        if (nomesPt != nullptr)
            (*nomesPt)[id] = pt;
        return lingua::parametro (pt, lingua);
    };
    auto ranged = [nome] (const char* id, const auto& name, NormalisableRange<float> range, float def, const char* unit)
    {
        // v0.47: os botões dos pedais começam a meio do curso (pedido do utilizador); o valor de
        // antes fica guardado para os presets e estados antigos (ver valoresDeAntes).
        if (botoesAMeio().count (id) > 0)
        {
            valoresDeAntesMutavel()[id] = def;
            if (! botoesComoAntes)
                def = range.snapToLegalValue (range.convertFrom0to1 (0.5f));
        }
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, nome (id, name), range, def,
                                                      AudioParameterFloatAttributes().withLabel (unit));
    };
    auto knob = [&] (const char* id, const auto& name, float def)
    {
        return ranged (id, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def, "");
    };
    auto toggle = [nome] (const char* id, const auto& name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, nome (id, name), def);
    };
    // As listas guardam as opções em português (o Palco compara-as e tradu-las ao pintar); o
    // texto que o anfitrião mostra acompanha a língua dos nomes (inglês, salvo a preferência
    // «Pedais e parâmetros em português»), e lê-se nas duas línguas.
    auto choice = [nome] (const char* id, const auto& name, const StringArray& opcoes, int def)
    {
        auto texto = [opcoes] (int i, int)
        {
            return lingua::em (lingua::dosNomes(), opcoes[juce::jlimit (0, opcoes.size() - 1, i)]);
        };
        auto indice = [opcoes] (const String& t)
        {
            const auto limpo = t.trim();
            for (int i = 0; i < opcoes.size(); ++i)
                if (limpo.equalsIgnoreCase (opcoes[i]) || limpo.equalsIgnoreCase (lingua::em (lingua::Lingua::en, opcoes[i])))
                    return i;
            return juce::jlimit (0, opcoes.size() - 1, limpo.getIntValue());
        };
        return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, nome (id, name), opcoes, def,
                                                       AudioParameterChoiceAttributes().withStringFromValueFunction (texto)
                                                                                       .withValueFromStringFunction (indice));
    };

    NormalisableRange<float> delayRange (50.0f, 1500.0f, 1.0f);
    delayRange.setSkewForCentre (400.0f);

    // Pedais
    // O gate vem ligado (a 28/11/2026, queixa de muito ruído): ouve a entrada, corta à saída do amp.
    layout.add (toggle ("gate_on",      "Gate", true));
    // v0.79: o máximo passou de -20 para -62 dB (30% do curso de antes; pedido do utilizador: «nunca passo de
    // um quarto do curso»), com o curso todo nessa zona. Valores antigos acima ficam no máximo.
    layout.add (ranged ("gate_thresh",  "Gate Limiar", { -80.0f, BactoneProcessor::gateLimiarMax, 0.1f }, -68.0f, "dB"));
    layout.add (ranged ("gate_release", "Gate Fecho",  { 20.0f, 500.0f, 1.0f, 0.5f }, 100.0f, "ms"));
    // Mudar de modelo NAM com a pedaleira (MIDI learn): dois gatilhos. Um toque põe-nos a 1; a
    // janela vê, passa ao modelo seguinte ou anterior do canal que está a tocar e repõe-nos a 0
    // (a lista dos modelos é da janela: com a janela do plugin fechada, não fazem nada).
    layout.add (toggle ("nam_next", "Modelo NAM seguinte", false));
    layout.add (toggle ("nam_prev", "Modelo NAM anterior", false));

    // Redução de ruído com o gate aberto (28/11/2026, queixa de ruído por baixo das notas): o
    // passa-baixo que acompanha a nota (ver fx::NoiseGate) e o filtro de zumbido da corrente.
    layout.add (ranged ("gate_nr", String::fromUTF8 ("Gate Redução de chiado"), { 0.0f, 100.0f, 1.0f }, 60.0f, "%"));
    // v0.61: «Auto» (o de origem): liga-se sozinho, a 50 ou a 60 Hz, quando o gate reconhece o
    // zumbido da corrente com a guitarra parada.
    layout.add (choice ("hum", juce::String::fromUTF8 ("Filtro de zumbido"),
                                                        juce::StringArray { "Desligado", "50 Hz", "60 Hz", "Auto" }, 3));
    layout.add (toggle ("boost_on",    "Boost", false));
    // O Nível ia até 12 dB; daí para cima entra aos poucos uma saturação suave (ver boostSaturate).
    layout.add (ranged ("boost_level", "Boost Nível", { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (toggle ("comp_on",      "Compressor", false));
    layout.add (knob   ("comp_sustain", "Compressor Sustain", 5.0f));
    layout.add (knob   ("comp_level",   "Compressor Nível", 5.5f));   // (v1.25: era 5; com guitarras a sério baixava até 3 dB)
    layout.add (toggle ("oct_on",      "Octaver", false));
    layout.add (ranged ("oct_level",   "Octaver Oitava", { 0.0f, 100.0f, 0.1f }, 60.0f, "%"));
    layout.add (ranged ("oct_dry",     "Octaver Direto", { 0.0f, 100.0f, 0.1f }, 80.0f, "%"));
    layout.add (choice ("oct_mode", "Octaver Modo", octModeNames, 0));
    // O Octaver tem também a oitava acima e o corte do som direto, que se tocam com as três teclas
    // do mosaico (ou MIDI). Cada tecla de oitava: "Segurar" (só soa enquanto carregada) ou
    // "Trinco" (cada toque liga ou desliga). O "oct_on" continua a ser a oitava abaixo.
    layout.add (toggle ("oct_up_on",     "Octaver Oitava acima (tecla)", false));
    layout.add (ranged ("oct_up_level",  "Octaver Nível acima (tecla)", { 0.0f, 100.0f, 0.1f }, 60.0f, "%"));
    // v0.70: a oitava acima soa pela percentagem (a 0 % não soa), sem botão; o oct_up_on fica só
    // para a tecla 6 e o MIDI (segura-se e soa ao oct_up_level).
    layout.add (ranged ("oct_up_mix",    "Octaver Oitava acima", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (toggle ("oct_cut_on",    "Octaver Corte do direto", false));
    layout.add (choice ("oct_down_key", "Octaver Tecla abaixo", octKeyNames, 0));
    layout.add (choice ("oct_up_key", "Octaver Tecla acima", octKeyNames, 0));
    layout.add (toggle ("od_on",       "Overdrive", false));
    layout.add (knob   ("od_drive",    "Overdrive Drive", 5.0f));
    layout.add (knob   ("od_tone",     "Overdrive Tom", 5.0f));
    layout.add (knob   ("od_level",    "Overdrive Nível", 5.0f));
    // Phaser de 4 andares, em frente ao amp (depois do Boost).
    layout.add (toggle ("phaser_on",    "Phaser", false));
    layout.add (ranged ("phaser_rate",  "Phaser Velocidade", { 0.05f, 8.0f, 0.01f, 0.5f }, 0.6f, "Hz"));
    layout.add (ranged ("phaser_depth", "Phaser Profundidade", { 0.0f, 100.0f, 0.1f }, 70.0f, "%"));
    layout.add (ranged ("phaser_fb",    String::fromUTF8 ("Phaser Ressonância"), { 0.0f, 100.0f, 0.1f }, 30.0f, "%"));
    // v0.96: os andares (mais andares, mais vales) e o meio do varrimento. De origem, o som de sempre.
    layout.add (choice ("phaser_andares", "Phaser Andares", StringArray { "4", "6", "8", "12" }, 0));
    layout.add (ranged ("phaser_centro", "Phaser Centro", { 200.0f, 2000.0f, 1.0f, 0.5f }, 600.0f, "Hz"));
    layout.add (toggle ("trem_on",     "Tremolo", false));
    layout.add (ranged ("trem_rate",   "Tremolo Velocidade", { 0.5f, 12.0f, 0.01f, 0.6f }, 5.0f, "Hz"));
    layout.add (ranged ("trem_depth",  "Tremolo Profundidade", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    // Sincronia como a do delay (um ciclo por figura) e a forma da onda. Por omissão: Livre e
    // Suave, o tremolo de antes (os presets antigos soam igual).
    layout.add (choice ("trem_sync", "Tremolo Sincronia",
                                                        StringArray { "Do TAP", "1/4", "1/8 pont.", "1/8", "1/8 terc.", "1/16", "1/2", "1/4 pont.", "1/4 terc.", "1 compasso", "2 compassos", "4 compassos" }, 0));
    layout.add (choice ("trem_wave", "Tremolo Onda",
                                                        StringArray { "Suave", "Triangular", "Quadrada" }, 0));
    // v0.96: o modo (Normal, de sempre; Panorâmico, a esquerda e a direita; Harmónico, graves e agudos).
    layout.add (choice ("trem_modo", "Tremolo Modo",
                        StringArray { "Normal", String::fromUTF8 ("Panorâmico"), String::fromUTF8 ("Harmónico"), String::fromUTF8 ("Válvulas"), String::fromUTF8 ("Fotocélula") }, 0));
    layout.add (toggle ("fuzz_on",     "Fuzz", false));
    layout.add (knob   ("fuzz_drive",  "Fuzz Drive", 6.0f));
    layout.add (knob   ("fuzz_tone",   "Fuzz Tom", 5.0f));
    layout.add (knob   ("fuzz_level",  "Fuzz Nível", 5.0f));

    // Pedal de expressão: Volume no fim da cadeia, ou Wah antes dos pedais.
    layout.add (ranged ("expr", "Pedal de Expressão", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (choice ("expr_mode", String::fromUTF8 ("Pedal Função"), exprModeNames, 1));
    layout.add (toggle ("expr_invert", "Inverter pedal", false));
    {
        StringArray targets;
        for (const auto& t : exprTargets)
            targets.add (String::fromUTF8 (t.second));
        layout.add (choice ("expr_target", "Pedal Destino", targets, 0));
    }
    layout.add (ranged ("expr_min", "Pedal Mínimo", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("expr_max", "Pedal Máximo", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));

    layout.add (toggle ("tuner_on", "Afinador", false));
    layout.add (choice ("tuner_ref", String::fromUTF8 ("Afinador Lá"), tunerRefNames(), 10));
    layout.add (choice ("tuner_tuning", String::fromUTF8 ("Afinador Afinação"), tuner::tuningNames(), 0));
    layout.add (toggle ("per_channel", "Botões por canal", true));

    // MIDI para fora: relógio (24 por tempo) e um Program Change ao carregar cada preset.
    layout.add (toggle ("midi_clock", "Relógio MIDI", false));
    layout.add (ranged ("pc_out", "Program Change ao carregar", { 0.0f, 128.0f, 1.0f }, 0.0f, ""));
    layout.add (ranged ("pc_channel", "Canal do Program Change", { 1.0f, 16.0f, 1.0f }, 1.0f, ""));

    // Looper e metrónomo
    layout.add (ranged ("loop_level", "Loop Nível", { -40.0f, 6.0f, 0.1f }, 0.0f, "dB"));
    layout.add (toggle ("loop_half", "Loop Meia velocidade", false));
    // v1.12: o fecho da primeira gravação cai no compasso do andamento (o do TAP, da DAW ou do metrónomo).
    layout.add (toggle ("loop_quant", "Loop Acertar ao compasso", false));
    layout.add (toggle ("met_on", "Metrónomo", false));
    layout.add (ranged ("met_level", "Metrónomo Nível", { -40.0f, 0.0f, 0.1f }, -14.0f, "dB"));
    layout.add (ranged ("met_bpm", "Metrónomo Andamento", { 40.0f, 240.0f, 1.0f }, 100.0f, "BPM"));

    // Amp
    layout.add (choice ("amp", "Canal", ampNames, 0));
    layout.add (ranged ("input",  "Entrada", { -24.0f, 24.0f, 0.1f }, 0.0f, "dB"));
    // "Drive": o nível que entra no modelo NAM (o gain do amp captado ficou fixo no modelo). O id
    // continua "gain", para os presets, o MIDI e as automações antigas.
    layout.add (knob   ("gain",   "Drive",   4.0f));
    layout.add (knob   ("bass",   "Graves",  5.0f));
    layout.add (knob   ("mid",    "Médios",  5.0f));
    layout.add (knob   ("treble", "Agudos",  5.0f));
    layout.add (ranged ("master", "Master",  { -40.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    layout.add (toggle ("cab",    "Cabine",  true));
    // v0.96: os pedais do loop entre o amp e a coluna (como num loop de efeitos de um amp a sério); o
    // lado estéreo do chorus e do flanger passa por uma segunda coluna. Desligado = o de sempre.
    layout.add (toggle ("loop_antes_cab", "Loop antes da coluna", false));
    // v0.79: «Aperto» (tight), um corte de graves antes do modelo, como o boost/overdrive à frente de
    // um amp de muito ganho: os graves deixam de embolar a distorção. 0 = desligado.
    layout.add (ranged ("nam_tight", "Amp Aperto", { 0.0f, 250.0f, 1.0f }, 0.0f, "Hz"));

    // EQ gráfico de 5 ou 10 bandas (entre o equalizador do amp e a IR de cabine). Cada modo tem os
    // seus faders: trocar de um para o outro não perde o que estava no outro.
    layout.add (toggle ("geq_on", "EQ gráfico", false));
    for (size_t b = 0; b < graphicEqIds.size(); ++b)
        layout.add (ranged (graphicEqIds[b], String::fromUTF8 ("EQ gráfico ") + String::fromUTF8 (graphicEqNames[b]), { -12.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    layout.add (choice ("geq_bands", juce::String::fromUTF8 ("EQ gráfico Bandas"),
                                                        juce::StringArray { "5 bandas", "10 bandas", "7 bandas" }, 2));
    for (size_t b = 0; b < graphicEq10Ids.size(); ++b)
        layout.add (ranged (graphicEq10Ids[b], String::fromUTF8 ("EQ gráfico ") + String::fromUTF8 (graphicEq10Names[b]), { -12.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    // Onde entra o EQ (pedido do utilizador, 29/11/2026: o EQ deixou de ser um pedal do loop e tem um
    // interruptor): no loop, depois do modelo (o de sempre), ou em frente do amp, a entrar no modelo;
    // v0.29: em POST, no fim de tudo (pedido do utilizador). A opção nova vai no fim: os índices
    // de antes não mudam.
    // (v1.12) As 10 bandas (100 Hz a 6,3 kHz, de 2/3 de oitava, ±12 dB) em vez das 7: um interruptor novo, para os estados de antes
    // (com o "geq_bands" que tiverem) continuarem nas 7. Cada modo guarda os seus faders.
    layout.add (toggle ("geq_dez", juce::String::fromUTF8 ("EQ gráfico 10 bandas").toRawUTF8(), false));
    layout.add (choice ("geq_pos", juce::String::fromUTF8 ("EQ gráfico Posição"),
                                                        juce::StringArray { "Loop", "Frente do amp", "Post" }, 0));

    // Efeitos
    layout.add (toggle ("delay_on",    "Delay", false));
    layout.add (ranged ("delay_time",  "Delay Tempo", delayRange, 380.0f, "ms"));
    // Repetições até 110 % (v0.27): acima de 100 % o delay auto-oscila, preso por um limitador suave.
    layout.add (ranged ("delay_fb",    "Delay Repetições", { 0.0f, 110.0f, 0.1f }, 35.0f, "%"));
    layout.add (ranged ("delay_mix",   "Delay Mistura", { 0.0f, 100.0f, 0.1f }, 25.0f, "%"));
    layout.add (choice ("delay_mode", "Delay Modo", StringArray { "Mono", "Ping-pong" }, 0));
    layout.add (choice ("delay_sync", "Delay Sincronia",
                                                        StringArray { "Do TAP", "1/4", "1/8 pont.", "1/8", "1/8 terc.", "1/16", "1/2", "1/4 pont.", "1/4 terc.", "1 compasso" }, 0));   // (v1.12: a linha de atraso tem 4 s e já cabe um compasso)
    // v1.12: o tipo de máquina. De origem a Fita, a de sempre.
    layout.add (choice ("delay_tipo", "Delay Tipo", StringArray { "Fita", String::fromUTF8 ("Analógico"), "Digital", "Reverso" }, 0));
    layout.add (toggle ("reverb_on",   "Reverb", false));
    layout.add (ranged ("reverb_size", "Reverb Sala", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("reverb_mix",  "Reverb Mistura", { 0.0f, 100.0f, 0.1f }, 20.0f, "%"));
    // v0.50: só o Hall no ecrã; o tipo fica para os presets antigos (passam ao Hall, ver PresetManager::sanitise).
    layout.add (choice ("reverb_type", "Reverb Tipo", StringArray { "Sala", "Plate", "Hall", "Mola" }, 2));
    layout.add (toggle ("chorus_on",    "Chorus", false));
    layout.add (ranged ("chorus_rate",  "Chorus Velocidade", { 0.1f, 5.0f, 0.01f, 0.5f }, 0.8f, "Hz"));
    layout.add (ranged ("chorus_depth", "Chorus Profundidade", { 0.0f, 100.0f, 0.1f }, 35.0f, "%"));
    layout.add (ranged ("chorus_mix",   "Chorus Mistura", { 0.0f, 100.0f, 0.1f }, 40.0f, "%"));

    // Sintetizador de guitarra
    layout.add (toggle ("synth_on", "Sintetizador", false));
    layout.add (choice ("synth_wave", "Sintetizador Onda", synthWaveNames, 0));
    layout.add (choice ("synth_pos", String::fromUTF8 ("Sintetizador Posição"), synthPosNames, 1));
    layout.add (ranged ("synth_mix",    "Sintetizador Mistura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (knob   ("synth_filter", "Sintetizador Filtro", 6.0f));
    layout.add (knob   ("synth_reso",   "Sintetizador Ressonância", 3.0f));
    layout.add (knob   ("synth_env",    "Sintetizador Envelope", 5.0f));
    layout.add (knob   ("synth_attack", "Sintetizador Ataque", 0.0f));

    // Arpejador
    layout.add (toggle ("arp_on", "Arpejador", false));
    layout.add (choice ("arp_pattern", String::fromUTF8 ("Arpejo Padrão"), arpPatternNames, 0));
    layout.add (choice ("arp_division", String::fromUTF8 ("Arpejo Divisão"), arpDivisionNames, 0));
    layout.add (ranged ("arp_level", "Arpejo Nível", { -40.0f, 0.0f, 0.1f }, -10.0f, "dB"));
    layout.add (toggle ("arp_sync", "Andamento do anfitrião", false));
    layout.add (choice ("arp_attacks", "Arpejo Ataques", arpAttackNames, 7));   // (v1.27: de origem ao 1.º acorde; era «3 ataques»)
    layout.add (ranged ("arp_swing", "Arpejo Swing", { 0.0f, 100.0f, 1.0f }, 0.0f, "%"));
    layout.add (ranged ("arp_gate", "Arpejo Duração", { 10.0f, 100.0f, 1.0f }, 80.0f, "%"));
    layout.add (choice ("arp_wave", "Arpejo Som",
                                                        StringArray { "Pluck", "Quadrada", "Dente de serra", "Sino", "Pad", "Baixo", juce::String::fromUTF8 ("Órgão"), "Lead" }, 0));
    layout.add (knob ("arp_tone", "Arpejo Tom", 6.0f));
    // (v1.27) Um dos sons do Synth polifónico. «Clássico» (de origem, para os sons guardados não mudarem): os oito de sempre, pelo «Arpejo Som».
    {
        StringArray nomes { String::fromUTF8 ("Clássico") };
        nomes.addArray (sonsPoliNomes);
        layout.add (choice ("arp_som", "Arpejo Som do Synth", nomes, 0));
    }
    // (v0.74) A mistura guitarra/arpejo (a meio, os dois inteiros, como antes) e que notas arpeja.
    layout.add (ranged ("arp_mix", "Arpejo Mistura", { 0.0f, 100.0f, 1.0f }, 50.0f, "%"));
    layout.add (choice ("arp_voz", "Arpejo Notas", arpVozNames, 0));
    // (v0.75) O andamento segue as palhetadas enquanto toca (acelera e abranda com quem toca).
    layout.add (toggle ("arp_seguir", "Arpejo Seguir", true));
    // (v0.76) Oitavas e o sequenciador de passos (todos «Nota» de origem: o arpejo como antes).
    layout.add (choice ("arp_oitavas", "Arpejo Oitavas", arpOitavaNames, 0));
    // (v0.76) Onde o arpejo entra: em frente do amp (passa pelo amp), no loop (depois do amp, antes
    // do looper, do delay e do reverb) ou em POST (no fim de tudo, limpo).
    layout.add (choice ("arp_pos", juce::String::fromUTF8 ("Arpejo Posição"), arpPosNames, 0));
    layout.add (choice ("arp_passos", "Arpejo Passos", arpNumPassosNames, 7));
    for (int i = 1; i <= 16; ++i)
    {
        const auto pid = "arp_p" + juce::String (i);
        layout.add (choice (pid.toRawUTF8(), "Arpejo Passo " + juce::String (i), arpPassoNames, 0));
    }

    // Juntados depois (29/11/2026), no fim para não mexer na ordem dos outros. Os valores por
    // omissão dão o som de antes: os presets antigos soam igual.
    // Boost: o tipo (Médios é o de sempre) e o Foco, que desloca a bossa (5 = onde estava).
    layout.add (choice ("boost_type", "Boost Tipo", boostTypeNames, (int) boostMids));
    layout.add (knob ("boost_focus", "Boost Foco", 5.0f));
    // Overdrive: a voz (Suave é a de sempre) e quanto grave entra na saturação (5 = o de sempre).
    layout.add (choice ("od_voice", "Overdrive Voz", odVoiceNames, 0));
    layout.add (knob ("od_bass", "Overdrive Graves", 5.0f));
    // Octaver: o tom da oitava abaixo (5 = como era; para baixo mais escura, para cima mais clara).
    layout.add (knob ("oct_tone", "Octaver Tom da oitava", 5.0f));

    // v0.25 (pedidos do questionário aos utilizadores), também no fim. Todos desligados por omissão.
    // Univibe: em frente do amp, a seguir ao Phaser.
    layout.add (toggle ("univibe_on", "Univibe", false));
    layout.add (choice ("univibe_mode", "Univibe Modo", StringArray { "Chorus", "Vibrato" }, 0));
    layout.add (ranged ("univibe_rate",  "Univibe Velocidade", { 0.3f, 10.0f, 0.01f, 0.5f }, 1.5f, "Hz"));
    layout.add (ranged ("univibe_depth", "Univibe Intensidade", { 0.0f, 100.0f, 0.1f }, 70.0f, "%"));
    layout.add (knob   ("univibe_level", "Univibe Volume", 5.0f));
    // EQ paramétrico: o primeiro pedal do loop. O passa-alto no mínimo e o passa-baixo no máximo
    // ficam desligados; com os ganhos a 0 dB não mexe no som.
    auto hz = [] (float de, float ate, float centro)
    {
        NormalisableRange<float> r (de, ate, 1.0f);
        r.setSkewForCentre (centro);
        return r;
    };
    layout.add (toggle ("peq_on", juce::String::fromUTF8 ("EQ paramétrico").toRawUTF8(), false));
    layout.add (ranged ("peq_hp",        juce::String::fromUTF8 ("EQ paramétrico Passa-alto").toRawUTF8(), hz (20.0f, 400.0f, 80.0f), 20.0f, "Hz"));
    layout.add (ranged ("peq_low_freq",  juce::String::fromUTF8 ("EQ paramétrico Graves frequência").toRawUTF8(), hz (40.0f, 500.0f, 140.0f), 100.0f, "Hz"));
    layout.add (ranged ("peq_low_gain",  juce::String::fromUTF8 ("EQ paramétrico Graves").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
    layout.add (ranged ("peq_mid_freq",  juce::String::fromUTF8 ("EQ paramétrico Médios frequência").toRawUTF8(), hz (150.0f, 6000.0f, 900.0f), 800.0f, "Hz"));
    layout.add (ranged ("peq_mid_gain",  juce::String::fromUTF8 ("EQ paramétrico Médios").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
    {
        NormalisableRange<float> q (0.3f, 8.0f, 0.01f);
        q.setSkewForCentre (1.5f);
        layout.add (ranged ("peq_mid_q", juce::String::fromUTF8 ("EQ paramétrico Médios Q").toRawUTF8(), q, 1.0f, ""));
        // (v1.13) O segundo sino de médios (de origem a 2 kHz, 0 dB: não mexe).
        layout.add (ranged ("peq_mid2_freq", juce::String::fromUTF8 ("EQ paramétrico Médios 2 frequência").toRawUTF8(), hz (300.0f, 8000.0f, 2000.0f), 2000.0f, "Hz"));
        layout.add (ranged ("peq_mid2_gain", juce::String::fromUTF8 ("EQ paramétrico Médios 2").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
        layout.add (ranged ("peq_mid2_q", juce::String::fromUTF8 ("EQ paramétrico Médios 2 Q").toRawUTF8(), q, 1.0f, ""));
    }
    layout.add (ranged ("peq_high_freq", juce::String::fromUTF8 ("EQ paramétrico Agudos frequência").toRawUTF8(), hz (1000.0f, 10000.0f, 3500.0f), 4000.0f, "Hz"));
    layout.add (ranged ("peq_high_gain", juce::String::fromUTF8 ("EQ paramétrico Agudos").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
    layout.add (ranged ("peq_lp",        juce::String::fromUTF8 ("EQ paramétrico Passa-baixo").toRawUTF8(), hz (2000.0f, 20000.0f, 7000.0f), 20000.0f, "Hz"));
    // Compressor: Ataque e Libertação (os de sempre por omissão) e Mistura (compressão em paralelo;
    // 100 % = só o comprimido, como sempre).
    {
        NormalisableRange<float> ataque (0.5f, 100.0f, 0.1f), libertacao (20.0f, 1500.0f, 1.0f);
        ataque.setSkewForCentre (10.0f);
        libertacao.setSkewForCentre (200.0f);
        layout.add (ranged ("comp_attack",  "Compressor Ataque", ataque, fx::Compressor::defaultAttackMs, "ms"));
        layout.add (ranged ("comp_release", juce::String::fromUTF8 ("Compressor Libertação").toRawUTF8(), libertacao, fx::Compressor::defaultReleaseMs, "ms"));
    }
    layout.add (ranged ("comp_mix", "Compressor Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    // v0.98: o filtro do detetor (passa-alto; 20 Hz = desligado, o de sempre).
    layout.add (ranged ("comp_filtro", "Compressor Filtro", hz (20.0f, 400.0f, 100.0f), 20.0f, "Hz"));
    // (v1.12) A razão: Auto = a do Sustain (o de sempre); as outras fixam-na e o Sustain só desce o limiar.
    layout.add (choice ("comp_ratio", juce::String::fromUTF8 ("Compressor Razão").toRawUTF8(), StringArray { "Auto", "4:1", "8:1", "12:1", "20:1" }, 0));
    // v0.25: a Qualidade do Overdrive e do Fuzz (sobreamostragem: menos aliasing, um pouco de
    // latência). Normal é o som de sempre.
    layout.add (choice ("od_quality", "Overdrive Qualidade", odQualityNames, 0));
    layout.add (choice ("fuzz_quality", "Fuzz Qualidade", qualityNames, 0));
    // v0.26: o Overdrive com mais opções (as vozes Clássico e Corte duro juntam-se no fim do
    // "od_voice"). Os valores de origem dão o som de antes.
    layout.add (choice ("od_diode", juce::String::fromUTF8 ("Overdrive Díodos").toRawUTF8(), odDiodeNames, fx::Overdrive::diodoDoModo));
    layout.add (knob ("od_mid", juce::String::fromUTF8 ("Overdrive Médios").toRawUTF8(), 5.0f));
    layout.add (ranged ("od_mid_freq", juce::String::fromUTF8 ("Overdrive Médios frequência").toRawUTF8(), hz (400.0f, 2000.0f, 900.0f), 800.0f, "Hz"));
    layout.add (ranged ("od_mix", "Overdrive Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (ranged ("od_tight", "Overdrive Aperto", hz (100.0f, 1500.0f, (float) fx::Overdrive::tightOrigem), fx::Overdrive::tightOrigem, "Hz"));
    // v0.27: o gate passou a expansor (ver fx::NoiseGate). A atenuação máxima (range), a razão
    // e a retenção; o Fecho passou a ser a velocidade mínima de descida.
    layout.add (ranged ("gate_range", "Gate Range", { -80.0f, -10.0f, 0.1f }, fx::NoiseGate::defaultRangeDb, "dB"));
    {
        NormalisableRange<float> razao (1.5f, 20.0f, 0.1f);
        razao.setSkewForCentre (4.0f);
        layout.add (ranged ("gate_ratio", juce::String::fromUTF8 ("Gate Razão").toRawUTF8(), razao, fx::NoiseGate::defaultRatio, ":1"));
    }
    layout.add (ranged ("gate_hold", juce::String::fromUTF8 ("Gate Retenção").toRawUTF8(), { 0.0f, 300.0f, 1.0f }, fx::NoiseGate::defaultHoldMs, "ms"));
    // v0.27: o reverb novo (Sala, Plate e Hall em fx::ReverbAlgoritmico) e as vozes do delay. Os
    // valores de origem dão o som de antes: o reverb com o volume e a cauda do antigo, a voz Digital
    // igual, amostra a amostra.
    {
        NormalisableRange<float> pre (0.0f, 250.0f, 0.1f);
        pre.setSkewForCentre (50.0f);
        layout.add (ranged ("reverb_predelay", juce::String::fromUTF8 ("Reverb Pré-atraso").toRawUTF8(), pre, 0.0f, "ms"));
    }
    layout.add (ranged ("reverb_damp", "Reverb Amortecimento", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("reverb_shimmer", "Reverb Shimmer", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (choice ("reverb_shimmer_int", "Reverb Intervalo do shimmer", StringArray { "Oitava (+12)", "Quinta (+7)" }, 0));
    layout.add (toggle ("reverb_hold", "Reverb Hold", false));
    // v0.58: o modo (Hall, Sala ou Ambiente; ver o Reverb.h).
    layout.add (choice ("reverb_mode", "Reverb Modo", StringArray { "Hall", "Sala", "Ambiente", "Mola", "Plate", "Shimmer", "Catedral", "Cortada" }, 0));   // (v1.12: Catedral e Cortada)
    // (v1.12) Dois modos ao mesmo tempo: o 2.º (Nenhum = o de sempre) e quanto de cada um (0 = só o 1.º, 100 = só o 2.º).
    layout.add (choice ("reverb_mode2", "Reverb 2.º modo", StringArray { "Nenhum", "Hall", "Sala", "Ambiente", "Mola", "Plate", "Shimmer", "Catedral", "Cortada" }, 0));
    layout.add (ranged ("reverb_bal", juce::String::fromUTF8 ("Reverb Equilíbrio").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("delay_lowcut", "Delay Corte de graves", hz (20.0f, 800.0f, 120.0f), fx::Delay::graveOrigem, "Hz"));
    layout.add (ranged ("delay_highcut", "Delay Corte de agudos", hz (1000.0f, 20000.0f, 4000.0f), fx::Delay::agudoOrigem, "Hz"));
    layout.add (ranged ("delay_duck", "Delay Ducking", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    // v0.58: a Difusão (as repetições desfazem-se numa cauda; ver o DifusorDelay no Delay.h).
    layout.add (ranged ("delay_diffusion", String::fromUTF8 ("Delay Difusão"), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("delay_age", "Delay Fita", { 0.0f, 100.0f, 0.1f }, fx::Delay::fitaOrigem * 100.0f, "%"));
    // v0.31: o limiar automático do gate (ver fx::NoiseGate): acompanha o ruído da placa e nunca
    // fica abaixo do botão. Ligado nos estados novos; os presets e sessões de antes ficam com ele
    // desligado (PresetManager::sanitise), para soarem igual.
    layout.add (toggle ("gate_auto", "Gate Auto", true));

    // v0.31: o Octaver com dois modos (Clássico e Moderno). As duas oitavas abaixo (com a tecla da
    // oitava abaixo; 0 = desligadas, o som de antes) e a Cor da oitava do Moderno.
    layout.add (ranged ("oct_down2", "Octaver Duas abaixo", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (knob ("oct_color", "Octaver Cor", 3.0f));

    // v0.34: quatro pedais novos, todos desligados por omissão (os presets de antes soam igual).
    // Flanger (no loop, estéreo): o Atraso é o mínimo do varrimento; a Sincronia põe um ciclo do
    // LFO numa figura do andamento (lento e a tempo, com a realimentação alta: o "jato").
    layout.add (toggle ("flanger_on", "Flanger", false));
    {
        NormalisableRange<float> vel (0.02f, 5.0f, 0.01f), atraso (0.1f, 10.0f, 0.01f);
        vel.setSkewForCentre (0.5f);
        atraso.setSkewForCentre (1.5f);
        layout.add (ranged ("flanger_rate", "Flanger Velocidade", vel, 0.3f, "Hz"));
        layout.add (ranged ("flanger_delay", "Flanger Atraso", atraso, 1.0f, "ms"));
    }
    layout.add (ranged ("flanger_depth", "Flanger Profundidade", { 0.0f, 100.0f, 0.1f }, 70.0f, "%"));
    layout.add (ranged ("flanger_fb", juce::String::fromUTF8 ("Flanger Realimentação").toRawUTF8(), { -95.0f, 95.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("flanger_mix", "Flanger Mistura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (choice ("flanger_sync", "Flanger Sincronia", flangerSyncNames, 0));
    // Auto-wah (em frente): o filtro segue a palhetada.
    layout.add (toggle ("awah_on", "Auto-wah", false));
    layout.add (knob ("awah_sens", "Auto-wah Sensibilidade", 5.0f));
    layout.add (ranged ("awah_freq", juce::String::fromUTF8 ("Auto-wah Frequência").toRawUTF8(), hz (150.0f, 1500.0f, 450.0f), 350.0f, "Hz"));
    layout.add (ranged ("awah_range", "Auto-wah Alcance", { 0.5f, 4.0f, 0.01f }, 2.5f, "oct"));
    {
        NormalisableRange<float> q (0.7f, 10.0f, 0.01f);
        q.setSkewForCentre (3.0f);
        layout.add (ranged ("awah_q", "Auto-wah Q", q, 4.0f, ""));
        NormalisableRange<float> ataque (1.0f, 100.0f, 0.1f), libertacao (20.0f, 1000.0f, 1.0f);
        ataque.setSkewForCentre (10.0f);
        libertacao.setSkewForCentre (150.0f);
        layout.add (ranged ("awah_attack", "Auto-wah Ataque", ataque, 8.0f, "ms"));
        layout.add (ranged ("awah_release", juce::String::fromUTF8 ("Auto-wah Libertação").toRawUTF8(), libertacao, 150.0f, "ms"));
    }
    layout.add (choice ("awah_dir", "Auto-wah Sentido", StringArray { "Sobe", "Desce" }, 0));
    layout.add (choice ("awah_type", "Auto-wah Tipo", StringArray { "Passa-banda", "Passa-baixo", "Passa-alto", "Vogal" }, 0));   // (v1.23: os dois últimos)
    layout.add (knob ("awah_level", "Auto-wah Volume", 5.0f));
    // v0.98: o LFO (Controlo «LFO»: o filtro balança sozinho, livre ou a tempo). De origem a palhetada.
    // (o LFO segue sempre o andamento: um balanço por figura, de 2 compassos a 1/16)
    layout.add (choice ("awah_controlo", "Auto-wah Controlo",
                        StringArray { "Palhetada", "LFO 2 compassos", "LFO 1 compasso", "LFO 1/2", "LFO 1/4", "LFO 1/8", "LFO 1/16", String::fromUTF8 ("Fotocélula") }, 0));   // (v1.23: a Fotocélula, no fim para os números de antes ficarem)
    // Pitch (em frente): uma voz transposta, com a afinação fina para o "detune".
    layout.add (toggle ("pitch_on", "Pitch", false));
    layout.add (ranged ("pitch_semi", "Pitch Semitons", { -24.0f, 24.0f, 1.0f }, 12.0f, "st"));
    layout.add (ranged ("pitch_cents", juce::String::fromUTF8 ("Pitch Afinação fina").toRawUTF8(), { -50.0f, 50.0f, 0.1f }, 0.0f, "ct"));
    layout.add (ranged ("pitch_mix", "Pitch Mistura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (toggle ("pitch_v2", "Pitch 2.ª voz", false));   // v0.95: o harmonizador
    layout.add (ranged ("pitch_semi2", "Pitch Semitons 2.ª voz", { -24.0f, 24.0f, 1.0f }, 7.0f, "st"));
    // Slicer (no loop): cortes a tempo, por padrões de passos.
    layout.add (toggle ("slicer_on", "Slicer", false));
    layout.add (choice ("slicer_div", juce::String::fromUTF8 ("Slicer Divisão").toRawUTF8(), slicerDivNames, 2));
    layout.add (choice ("slicer_pattern", juce::String::fromUTF8 ("Slicer Padrão").toRawUTF8(), slicerPatternNames, 0));
    layout.add (ranged ("slicer_depth", "Slicer Profundidade", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (ranged ("slicer_smooth", "Slicer Suavidade", { 0.5f, 20.0f, 0.1f }, 3.0f, "ms"));
    // v0.96: a forma de cada passo e os passos a alternar entre a esquerda e a direita.
    layout.add (choice ("slicer_forma", "Slicer Forma", StringArray { "Corte", "Decaimento", "Crescendo" }, 0));
    layout.add (ranged ("slicer_estereo", juce::String::fromUTF8 ("Slicer Estéreo").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("slicer_duty", juce::String::fromUTF8 ("Slicer Duração").toRawUTF8(), { 10.0f, 100.0f, 0.1f }, 100.0f, "%"));   // (v1.12) 100 = o passo todo

    // v0.37: o modo de um só botão do Looper (ver loop::BotaoUnico) e o botão que o MIDI learn liga a
    // um pedal (não é automatizável: o anfitrião não carrega em botões de pé).
    layout.add (toggle ("loop_1btn", juce::String::fromUTF8 ("Loop Um só botão MIDI").toRawUTF8(), false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "loop_btn", 1 },
                                                      nome ("loop_btn", juce::String::fromUTF8 ("Loop Botão MIDI").toRawUTF8()), false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));
    // v0.40: a Alimentação do Overdrive (9 V, o de origem e o som de antes nas vozes de curva; 18 V:
    // mais folga, menos compressão, limpa mais ao baixar o volume da guitarra).
    layout.add (choice ("od_supply", juce::String::fromUTF8 ("Overdrive Alimentação").toRawUTF8(), odAlimNames, 0));
    // v0.48: o Boost com mais opções (ver fx::BoostMais). Graves e Agudos a meio (neutros); a
    // Saturação a 0 e a Mistura a 100 % (o som de antes); a Alimentação a 9 V.
    layout.add (knob ("boost_bass", "Boost Graves", 5.0f));
    layout.add (knob ("boost_treble", "Boost Agudos", 5.0f));
    layout.add (knob ("boost_drive", juce::String::fromUTF8 ("Boost Saturação").toRawUTF8(), 0.0f));
    layout.add (ranged ("boost_mix", "Boost Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (choice ("boost_supply", juce::String::fromUTF8 ("Boost Alimentação").toRawUTF8(), odSupplyNames, 0));
    // v0.49 (os pedais novos, pedido do utilizador, 05/12/2026): o Reverb com corte de graves e de agudos
    // na cauda (nos extremos não mexem: o som de antes); o Ping-pong do Delay passa a botão (0 % = as
    // repetições ao meio, como no Mono; 100 % = o ping-pong de antes). O "delay_mode" fica, só para os
    // presets antigos (ver PresetManager::sanitise).
    layout.add (ranged ("reverb_lowcut", "Reverb Corte de graves", hz (20.0f, 800.0f, 120.0f), 20.0f, "Hz"));
    layout.add (ranged ("reverb_highcut", "Reverb Corte de agudos", hz (1000.0f, 20000.0f, 4000.0f), 20000.0f, "Hz"));
    layout.add (ranged ("delay_pingpong", "Delay Largura", { 0.0f, 100.0f, 0.1f }, fx::Delay::larguraOrigem * 100.0f, "%"));
    // v0.49: o EQ gráfico de 7 bandas de oitava, ±15 dB (o Seven Sisters; "geq_bands" = 2).
    for (size_t b = 0; b < graphicEq7Ids.size(); ++b)
        layout.add (ranged (graphicEq7Ids[b], String::fromUTF8 ("EQ 7 bandas ") + String::fromUTF8 (graphicEq7Names[b]), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));

    // (v0.85) Arpejador A3: a probabilidade dos passos «talvez», o ritmo euclidiano (Hits 0 =
    // desligado) e o humanizar. De origem não mudam nada: os presets antigos soam igual.
    layout.add (ranged ("arp_chance", "Arpejo Chance", { 0.0f, 100.0f, 1.0f }, 50.0f, "%"));
    layout.add (choice ("arp_eu_hits", "Arpejo Euclidiano", arpEuHitsNames, 0));
    layout.add (choice ("arp_eu_rodar", "Arpejo Rodar", arpEuRodarNames, 0));
    layout.add (ranged ("arp_humano", "Arpejo Humanizar", { 0.0f, 100.0f, 1.0f }, 0.0f, "%"));
    // (v0.85) Os patches pelo MIDI learn e o COMBO (enquanto se carrega).
    for (int i = 0; i < numPatches; ++i)
    {
        const auto id = paramDoPatch (i), texto = "Patch " + String (i + 1);
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, nome (id.toRawUTF8(), texto.toRawUTF8()), false));
    }
    layout.add (toggle ("combo", "Combo", false));
    // v0.86: o reverb com Tom (o corte de agudos da cauda; a meio, o de antes), Ducking (baixa enquanto
    // se toca) e a Tensão da Mola; o modo Mola juntou-se ao fim da lista do Modo.
    layout.add (ranged ("reverb_tom", "Reverb Tom", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("reverb_duck", "Reverb Ducking", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("reverb_tensao", juce::String::fromUTF8 ("Reverb Tensão da mola").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (knob ("boost_graves", "Boost Graves", 5.0f));   // v0.95: 5 = neutro (o som de antes)
    layout.add (ranged ("reverb_width", "Reverb Largura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));   // v0.95: 100 = o de sempre, 0 = cauda em mono
    // v0.88: o Overdrive com o Corte de agudos (no fim do curso, 12 kHz, está desligado: o som de
    // antes) e o Brilho (a meio não mexe); a voz Apertado juntou-se ao fim do "od_voice".
    layout.add (ranged ("od_hicut", "Overdrive Corte de agudos", hz (3000.0f, fx::Overdrive::corteAgudosDesligado, 6000.0f), fx::Overdrive::corteAgudosDesligado, "Hz"));
    layout.add (knob ("od_bright", "Overdrive Brilho", 5.0f));
    // v0.91: as distorções (Rato, Laranja, Setenta) no fim do "od_voice", os díodos novos no fim do
    // "od_diode", e as opções novas (os valores de origem dão o som de antes).
    layout.add (choice ("od_series", juce::String::fromUTF8 ("Overdrive Díodos em série").toRawUTF8(), odSeriesNames, 0));
    layout.add (choice ("od_clip", "Overdrive Onde corta", odClipNames, 0));
    layout.add (choice ("od_opamp", "Overdrive Amp. op.", odOpampNames, 0));
    layout.add (choice ("od_lows", "Overdrive Graves antes do corte", odLowsNames, fx::Overdrive::gravesNormal));
    layout.add (choice ("od_tonetype", "Overdrive Tipo de tom", odToneTypeNames, fx::Overdrive::tomDoModo));
    layout.add (knob ("od_tonebass", "Overdrive Graves do tom", 5.0f));
    layout.add (choice ("od_gain", "Overdrive Ganho", odGainNames, fx::Overdrive::ganhoNormal));
    layout.add (ranged ("od_cleanlo", "Overdrive Graves limpos", { 0.0f, 400.0f, 1.0f }, 0.0f, "Hz"));
    // F4: o Solo (mais 0 a 12 dB depois do pedal; aprende-se no MIDI como os outros); F3: o 2.º andar
    // (outro modo, com o seu Drive; os outros botões são os do 1.º).
    layout.add (toggle ("od_solo", "Overdrive Solo", false));
    layout.add (ranged ("od_solo_db", "Overdrive Solo: ganho", { 0.0f, 12.0f, 0.1f }, 6.0f, "dB"));
    layout.add (choice ("od_stack", "Overdrive Dois andares", odStackNames, 0));
    layout.add (choice ("od_voice2", "Overdrive Modo 2", odVoice2Names, fx::Overdrive::rato));
    layout.add (knob ("od_drive2", "Overdrive Drive 2", 5.0f));
    // v1.05: o Output, o volume geral. Até aqui era o mesmo que o Master do canal (mexer num mexia no outro).
    layout.add (ranged ("saida", "Output", { -40.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    // v1.06: o pedal NAM (um modelo NAM de um pedal; até à v1.05 era o modo «Captura NAM» do Overdrive). O Drive é o nível que
    // entra no modelo, o Tom uma inclinação (a 5 não mexe) e a Mistura junta a guitarra direta. Os quatro últimos só se mostram
    // num patch de antes que os use.
    layout.add (toggle ("nam_on", "Pedal NAM", false));
    layout.add (knob ("nam_drive", "Pedal NAM Drive", 5.0f));
    layout.add (knob ("nam_tone", "Pedal NAM Tom", 5.0f));
    layout.add (knob ("nam_level", juce::String::fromUTF8 ("Pedal NAM Nível").toRawUTF8(), 5.0f));
    layout.add (ranged ("nam_mix", "Pedal NAM Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (ranged ("nam_hicut", "Pedal NAM Corte de agudos", hz (3000.0f, fx::Overdrive::corteAgudosDesligado, 6000.0f), fx::Overdrive::corteAgudosDesligado, "Hz"));
    layout.add (knob ("nam_bright", "Pedal NAM Brilho", 5.0f));
    layout.add (knob ("nam_mid", juce::String::fromUTF8 ("Pedal NAM Médios").toRawUTF8(), 5.0f));
    layout.add (ranged ("nam_mid_freq", juce::String::fromUTF8 ("Pedal NAM Médios Frequência").toRawUTF8(), hz (400.0f, 2000.0f, 900.0f), 800.0f, "Hz"));

    // v1.08: quanto do Shimmer do reverb é a oitava de cima (só no modo Shimmer).
    layout.add (ranged ("reverb_oitava", "Reverb Shimmer: oitava", { 0.0f, 100.0f, 0.1f }, 65.0f, "%"));
    layout.add (toggle ("slicer_ao_tocar", juce::String::fromUTF8 ("Slicer Recomeça ao tocar").toRawUTF8(), true));   // v1.08
    // v1.08: o Phaser e o Univibe a tempo, um ciclo por figura (Livre: a Velocidade, como sempre).
    layout.add (choice ("phaser_sync", "Phaser Sincronia", movimentoSyncNames, 0));
    layout.add (choice ("univibe_sync", "Univibe Sincronia", movimentoSyncNames, 0));
    // v1.10: o Chorus a tempo, e o Tap num pedal MIDI (só para se aprender: a batida trata-se à parte, em applyLearnedMidi).
    layout.add (choice ("chorus_sync", "Chorus Sincronia", movimentoSyncNames, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "tap_btn", 1 }, nome ("tap_btn", "Tap"), false, AudioParameterBoolAttributes().withAutomatable (false)));
    // v1.11: o Chorus largo, e o Phaser e o Univibe em estéreo. Um estado de antes com o pedal ligado fica com o Clássico e com a
    // Largura a 0 (soa igual; ver PresetManager::sanitise); com ele desligado, com os de origem.
    layout.add (choice ("chorus_modo", "Chorus Modo", StringArray { String::fromUTF8 ("Clássico"), "Largo", String::fromUTF8 ("Analógico"), "Ensemble" }, 1));   // (v1.12: o Analógico; v1.23: o Ensemble)
    layout.add (ranged ("chorus_cor", "Chorus Cor", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));   // a dos três: a 0, limpo
    layout.add (ranged ("phaser_cor", "Phaser Cor", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("univibe_cor", "Univibe Cor", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    // v1.12: o circuito medido num pedal verdadeiro (o de origem) ou o modelo de antes («Suave»).
    layout.add (choice ("univibe_modelo", "Univibe Circuito", StringArray { "Suave", "Original" }, 1));
    layout.add (ranged ("phaser_largura", "Phaser Largura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("univibe_largura", "Univibe Largura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    // v1.08: a track do separador YOUTUBE. O volume e o play do leitor da página, para o misturador e o MIDI learn; o áudio dela não passa por
    // aqui. Como o Output, os patches e os presets não lhes mexem.
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "track_vol", 1 }, nome ("track_vol", "Track Volume"), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%").withAutomatable (false)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "track_toca", 1 }, nome ("track_toca", "Track Play"), false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));
    // v1.09: a repetição de um bocado (um botão: cada mudança é um toque no A–B) e a velocidade da track.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "track_repete", 1 }, nome ("track_repete", "Track Repeat"), false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "track_vel", 1 }, nome ("track_vel", "Track Speed"), StringArray { "100%", "75%", "50%" }, 0,
                                                        AudioParameterChoiceAttributes().withAutomatable (false)));
    // v1.16: o «200 Hz Nudge» do Octaver (um sino a 200 Hz, o corpo da oitava abaixo: para cima engorda, para baixo limpa).
    layout.add (ranged ("oct_nudge", "Octaver 200 Hz Nudge", { -12.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    // v1.18: o Tom do Compressor (os de topo têm-no): inclina o som à saída do pedal. Medido com uma DI: com o Sustain alto o
    // compressor sobe os graves (+2,5 dB) e o chiado (+4 a 5 dB dos 5 aos 10 kHz). 5 = neutro (o som de sempre, amostra a amostra).
    layout.add (toggle ("comp_estavel", juce::String::fromUTF8 ("Compressor Volume estável").toRawUTF8(), false));   // v1.26
    layout.add (knob ("comp_tom", "Compressor Tom", 5.0f));
    // v1.19: o outboard (duas unidades a seguir à coluna, cada uma com uma captura NAM).
    layout.add (toggle ("outb1_on", "Outboard 1", false));
    layout.add (knob ("outb1_drive", "Outboard 1 Drive", 5.0f));
    layout.add (ranged ("outb1_mix", "Outboard 1 Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (knob ("outb1_level", juce::String::fromUTF8 ("Outboard 1 Nível").toRawUTF8(), 5.0f));
    layout.add (toggle ("outb1_estavel", juce::String::fromUTF8 ("Outboard 1 Volume estável").toRawUTF8(), false));   // v1.26 (ao pôr uma captura numa unidade vazia, liga-se)
    layout.add (toggle ("outb2_estavel", juce::String::fromUTF8 ("Outboard 2 Volume estável").toRawUTF8(), false));
    layout.add (toggle ("outb2_on", "Outboard 2", false));
    layout.add (knob ("outb2_drive", "Outboard 2 Drive", 5.0f));
    layout.add (ranged ("outb2_mix", "Outboard 2 Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (knob ("outb2_level", juce::String::fromUTF8 ("Outboard 2 Nível").toRawUTF8(), 5.0f));
    // v1.20: o Nível do EQ gráfico (o fader de volume dos EQ de pedaleira: compensa o que as bandas mexem, ou faz do EQ um boost).
    layout.add (ranged ("geq_level", juce::String::fromUTF8 ("EQ gráfico Nível").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
    // v1.24: cada fader do EQ gráfico dá o que marca. Desligado de origem: os sons guardados ficam como estavam; quem começa com os faders
    // a zero já o apanha ligado (poeGeqExatoSePlano).
    layout.add (toggle ("geq_exato", juce::String::fromUTF8 ("EQ gráfico Exato").toRawUTF8(), false));
    // v1.22 («quero um delay de luxo»): a Modulação (o tom das repetições a ondular, em qualquer tipo), a 2.ª cabeça (padrões
    // rítmicos: toca cada repetição mais cedo, a uma fração do Tempo) e o Hold (segura o que está a soar e repete sem fim).
    layout.add (ranged ("delay_mod", juce::String::fromUTF8 ("Delay Modulação").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("delay_modrate", juce::String::fromUTF8 ("Delay Ritmo da modulação").toRawUTF8(), hz (0.1f, 10.0f, 1.0f), fx::Delay::modHzOrigem, "Hz"));
    layout.add (choice ("delay_cabeca2", juce::String::fromUTF8 ("Delay 2.ª cabeça").toRawUTF8(),
                        StringArray { "Desligada", "Colcheia pontuada (3/4)", "Tercina (2/3)", "Metade (1/2)", juce::String::fromUTF8 ("Áurea (0,62)") }, 0));
    layout.add (ranged ("delay_cabeca2_nivel", juce::String::fromUTF8 ("Delay Nível da 2.ª cabeça").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 70.0f, "%"));
    layout.add (toggle ("delay_hold", "Delay Hold", false));
    // v1.22 («e booster de luxo»): a Voz, o Tight e a Cor (ver PluginProcessor.h). Os antigos boost_type, boost_focus, boost_drive,
    // boost_mix e boost_supply continuam na lista sem fazer nada (os estados guardados trazem-nos).
    layout.add (choice ("boost_voz", "Boost Voz", boostVozNames, (int) vozMedios));
    layout.add (knob ("boost_tight", "Boost Tight", 0.0f));
    layout.add (knob ("boost_cor", "Boost Cor", 0.0f));
    // v1.23 («avança com o chorus e os outros todos»): de origem, todos deixam o som como estava.
    layout.add (ranged ("chorus_lowcut", "Chorus Corte de graves", hz (40.0f, 800.0f, 200.0f), fx::ChorusLargo::corteDeOrigem, "Hz"));
    layout.add (ranged ("trem_simetria", "Tremolo Simetria", { 20.0f, 80.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("trem_dinamica", juce::String::fromUTF8 ("Tremolo Dinâmica").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("reverb_mod", juce::String::fromUTF8 ("Reverb Modulação").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("awah_mix", "Auto-wah Mistura", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (toggle ("awah_estavel", juce::String::fromUTF8 ("Auto-wah Volume estável").toRawUTF8(), false));   // v1.26 (os sons prontos ligam-no)
    layout.add (ranged ("awah_cor", "Auto-wah Cor", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    // v1.23: o Phaser com o varrimento medido, o vibrato e o sem fim; o passo a passo do Slicer; a Desafinação e o filtro de 24 dB do
    // Sintetizador; o Ataque e a Desafinação do Octaver; o Looper ao contrário, com desgaste e a desvanecer. De origem, tudo como antes.
    layout.add (choice ("phaser_modo", "Phaser Modo", phaserModoNames, 0));
    layout.add (ranged ("slicer_filtro", "Slicer Filtro", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));   // v1.26, os três: a 0 e desligado, o som de antes
    layout.add (ranged ("slicer_balanco", juce::String::fromUTF8 ("Slicer Balanço").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (toggle ("slicer_estavel", juce::String::fromUTF8 ("Slicer Volume estável").toRawUTF8(), false));
    layout.add (toggle ("slicer_meu", juce::String::fromUTF8 ("Slicer Meu padrão").toRawUTF8(), false));
    for (int i = 1; i <= 16; ++i)
        layout.add (choice (("slicer_p" + juce::String (i)).toRawUTF8(), "Slicer Passo " + juce::String (i), slicerPassoNames, i % 2 == 1 ? 0 : 3));
    // (v1.26) O Synth polifónico. Desligado de origem: os sons guardados ficam com o de antes; um Synth novo entra com ele.
    layout.add (toggle ("phaser_estavel", juce::String::fromUTF8 ("Phaser Volume estável").toRawUTF8(), false));    // v1.27 (os sons prontos ligam-nos)
    layout.add (toggle ("univibe_estavel", juce::String::fromUTF8 ("Univibe Volume estável").toRawUTF8(), false));
    layout.add (toggle ("synth_novo", juce::String::fromUTF8 ("Sintetizador Polifónico").toRawUTF8(), false));
    layout.add (choice ("synth_som", "Sintetizador Som", sonsPoliNomes, 0));
    layout.add (knob ("synth_brilho", "Sintetizador Brilho", 5.0f));
    layout.add (knob ("synth_larga", "Sintetizador Largada", 5.0f));
    layout.add (knob ("synth_espaco", juce::String::fromUTF8 ("Sintetizador Espaço").toRawUTF8(), 5.0f));
    layout.add (knob ("synth_toque", "Sintetizador Toque", 5.0f));     // v1.27
    layout.add (knob ("synth_cresce", "Sintetizador Crescer", 0.0f));
    // (v1.27) O Nível do polifónico. Medido com as gravações do utilizador e um amp: sozinho ficava 8 a 11 dB abaixo da guitarra (5 a 6
    // nos dedilhados). A 0 dB soa 6 dB acima da 1.26; de origem fica a -6, que é o volume da 1.26, para os sons guardados não mudarem.
    // Um Synth novo entra a 0 (synthNovoAoNivel).
    // (v1.28) Os sons ao mesmo volume entre si. Desligado de origem, para os guardados não mudarem; escolher um som liga-o. Não tem botão.
    layout.add (toggle ("synth_igual", juce::String::fromUTF8 ("Sintetizador Sons ao mesmo volume").toRawUTF8(), false));
    layout.add (ranged ("synth_nivel", juce::String::fromUTF8 ("Sintetizador Nível").toRawUTF8(), { -12.0f, 12.0f, 0.1f }, -6.0f, "dB"));
    layout.add (choice ("synth_oitava", "Sintetizador Oitava", synthOitavaNames, 1));
    layout.add (toggle ("synth_polos", "Sintetizador 24 dB", false));
    // v1.25: a Sustentação, o Sub e a Queda do filtro (a zero, o som de sempre).
    layout.add (ranged ("synth_sustain", juce::String::fromUTF8 ("Sintetizador Sustentação").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("synth_sub", "Sintetizador Sub", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (knob   ("synth_queda", "Sintetizador Queda", 0.0f));
    layout.add (ranged ("synth_detune", juce::String::fromUTF8 ("Sintetizador Desafinação").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("oct_ataque", "Octaver Ataque", { 0.0f, 1000.0f, 1.0f, 0.5f }, 0.0f, "ms"));
    layout.add (ranged ("oct_detune", juce::String::fromUTF8 ("Octaver Desafinação").toRawUTF8(), { 0.0f, 20.0f, 0.1f }, 0.0f, "ct"));
    layout.add (toggle ("loop_reverse", juce::String::fromUTF8 ("Loop Ao contrário").toRawUTF8(), false));
    layout.add (ranged ("loop_desgaste", "Loop Desgaste das camadas", { 0.0f, 100.0f, 1.0f }, 0.0f, "%"));
    // v1.23: a coluna. De origem, tudo como antes.
    layout.add (ranged ("cab_mix", "Coluna Microfones", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));   // só com um segundo microfone
    layout.add (ranged ("cab_lowcut", "Coluna Corte de graves", hz (20.0f, 400.0f, 100.0f), fx::CortesColuna::baixoOrigem, "Hz"));
    layout.add (ranged ("cab_highcut", "Coluna Corte de agudos", hz (2000.0f, 20000.0f, 8000.0f), fx::CortesColuna::altoOrigem, "Hz"));
    // (v1.28) De origem a 50: uma correção geral, também nos sons já feitos (pedido do utilizador).
    layout.add (ranged ("cab_corpo", "Coluna Corpo", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("cab_cone", "Coluna Altifalante", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("cab_sala", "Coluna Sala", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("cab_dobra", "Coluna Dobra", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    // v1.23: os modos do Compressor (de origem o Limpo, o de sempre).
    layout.add (choice ("comp_modo", "Compressor Modo", StringArray { "Limpo", String::fromUTF8 ("Ótico"), "FET", String::fromUTF8 ("Clássico"), "Bandas" }, 0));
    // v1.23: o EQ paramétrico. De origem, tudo como antes.
    layout.add (ranged ("peq_mid_din", juce::String::fromUTF8 ("EQ paramétrico Médios dinâmicos").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("peq_mid2_din", juce::String::fromUTF8 ("EQ paramétrico Médios 2 dinâmicos").toRawUTF8(), { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("peq_inclina", juce::String::fromUTF8 ("EQ paramétrico Inclinação").toRawUTF8(), { -6.0f, 6.0f, 0.1f }, 0.0f, "dB"));
    layout.add (ranged ("peq_level", juce::String::fromUTF8 ("EQ paramétrico Nível").toRawUTF8(), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));
    layout.add (toggle ("peq_24db", juce::String::fromUTF8 ("EQ paramétrico Cortes de 24 dB").toRawUTF8(), false));
    layout.add (ranged ("loop_saida", "Loop Desvanecer ao parar", { 0.0f, 10.0f, 0.1f }, 0.0f, "s"));
    layout.add (ranged ("reverb_graves", "Reverb Graves", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    return layout;
}

juce::String BactoneProcessor::parameterName (const juce::String& paramId)
{
    // Os nomes portugueses tiram-se da própria lista dos parâmetros, uma vez (fora do áudio).
    static const auto nomesPt = []
    {
        std::map<juce::String, juce::String> m;
        createLayout (lingua::Lingua::pt, &m);
        return m;
    }();
    const auto it = nomesPt.find (paramId);
    return it == nomesPt.end() ? juce::String() : lingua::parametro (it->second, lingua::dosNomes());
}

bool BactoneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool inOk  = in  == juce::AudioChannelSet::mono() || in  == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void BactoneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    samplesPerBlock = juce::jmax (1, samplesPerBlock);   // um anfitrião estranho pode dizer 0
    prepared = true;
    cargaMedia = 0.0f;
    partesGasto.fill (0);
    for (auto& p : partesMedia)
        p = 0.0f;
    cargaPico = 0.0f;
    cargaEstouros = 0;
    currentSampleRate = sampleRate;
    apertoAtual.fill (0.0f);   // o Aperto recomeça com a taxa nova
    currentBlockSize = samplesPerBlock;
    renovaProntos();   // os modelos dos patches preparam-se para esta taxa e este bloco
    const juce::dsp::ProcessSpec mono  { sampleRate, (juce::uint32) samplesPerBlock, 1 };
    const juce::dsp::ProcessSpec stereo { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    // Pedais
    // O piso de ruído que o gate já sabia (desta vez ou de outra, guardado com o estado) fica: o
    // seguidor parte dele e acerta-o (desce logo, sobe com um segundo parado).
    if (const float p = gate.noiseFloorDb(); std::isfinite (p))
        pisoGuardado.store (p);
    gate.prepare (sampleRate, samplesPerBlock);
    if (const float p = pisoGuardado.load(); std::isfinite (p))
        gate.seedFloor (p);
    humFilter.prepare (sampleRate);
    humAuto.store (0);
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 5.0 / sampleRate);
    dcPasso = (float) (1.0 / (0.020 * sampleRate));
    dcX1 = dcY1 = dcMistura = 0.0f;
    boostGain.prepare (mono);
    boostGain.setRampDurationSeconds (0.035);   // (v1.23: eram 20 ms, e de 6 para 24 dB com blocos curtos ouvia-se um estalo)
    boostSat.reset (sampleRate, 0.05);
    boostSat.setCurrentAndTargetValue (0.0f);
    boostAdaa.reset (boostResiduoAntiderivada2);
    limitadorSaida.prepare (sampleRate);
    boostAtraso = 0.0f;
    for (auto* v : { &boostTightMistura, &boostTightPolo, &boostCorK, &boostCorB, &boostCorPresenca, &boostCorGanho })
        v->reset (sampleRate, 0.05);
    boostTightMistura.setCurrentAndTargetValue (0.0f);
    boostTightPolo.setCurrentAndTargetValue (0.0f);
    boostCorK.setCurrentAndTargetValue (1.0f);
    boostCorB.setCurrentAndTargetValue (0.0f);
    boostCorPresenca.setCurrentAndTargetValue (0.0f);
    boostCorGanho.setCurrentAndTargetValue (1.0f);
    boostTightLp = boostCorEnv = boostCorDc = 0.0f;
    boostCorAtaque = (float) (1.0 - std::exp (-1.0 / (0.010 * sampleRate)));
    boostCorLarga = (float) (1.0 - std::exp (-1.0 / (0.150 * sampleRate)));
    boostCorKDc = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 8.0 / sampleRate));
    boostAgudos.prepare (sampleRate, 1200.0, 0.6f);
    boostGraves.prepare (sampleRate, 150.0, 0.6f, true);
    octNudge.prepareSino (sampleRate, 200.0, 1.0f);
    compTomGraves.prepare (sampleRate, compTomGravesHz, 0.7f, true);
    compTomAgudos.prepare (sampleRate, compTomAgudosHz, 0.7f);

    // Amp
    for (auto* g : { &inputGain, &outputGain })
    {
        g->prepare (mono);
        g->setRampDurationSeconds (0.05);
    }

    for (auto* f : { &boostLow, &boostMid, &bass, &mid, &treble })
        f->reset();
    for (auto& v : boostFiltro)
        v.reset (sampleRate, 0.05);
    for (auto& v : toneNow)
        v.reset (sampleRate, 0.05);

    updateBoost (pBoostOn->load() > 0.5f, true);
    updateToneStack (true);
    // (v0.96) Duas vias: o meio e, com o loop antes da coluna, o lado estéreo (com a mesma IR).
    const juce::dsp::ProcessSpec duasVias { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    for (auto& c : convolutions)
        c.prepare (duasVias);
    ladoResta = 0;
    lastCabAmp = -1;

    const int amp = juce::jlimit (0, numAmps - 1, (int) pAmp->load());

    {
        // O prepareToPlay nunca corre ao mesmo tempo que o processBlock: os modelos entregados
        // entram já, sem crossfade, e os que saíam apagam-se aqui.
        const juce::ScopedLock lock (namTrocaLock);
        apagaLixo();
        for (int a = 0; a < numAmps; ++a)
        {
            auto& c = namCanais[(size_t) a];
            if (auto* t = c.entrada.exchange (nullptr, std::memory_order_acq_rel))
            {
                delete c.atual;
                c.atual = t;
            }
            delete c.saindo;
            c.saindo = nullptr;
            c.fade = 0;
            auto* m = c.atual != nullptr ? c.atual->model.get() : nullptr;
            if (m != nullptr)
                m->prepare (sampleRate, samplesPerBlock);
            storeNamInfo (a, m);
        }
    }
    namFadeLength = juce::jmax (1, juce::roundToInt (sampleRate * namFadeSeconds));
    namEntrada.assign ((size_t) samplesPerBlock, 0.0f);
    namSaindo.assign ((size_t) samplesPerBlock, 0.0f);
    namJaTocou = false;
    gateFechadoAmostras = 0;
    namBlocosDormidos = 0;
    for (int a = 0; a < numAmps; ++a)
    {
        namDrives[(size_t) a].reset (sampleRate, 0.05);
        namDrives[(size_t) a].setCurrentAndTargetValue (dbGain (namDriveDb (a)));
        for (auto& al : alinhamentos[(size_t) a])
        {
            al.buffer.assign (8192, 0.0f);
            al.write = 0;
        }
        alinhamentoAtual[(size_t) a] = 0;
    }
    canalSaindo = -1;
    canalFade = 0;
    canalSaida.assign ((size_t) samplesPerBlock, 0.0f);
    canalGanho.assign ((size_t) samplesPerBlock, 1.0f);
    irSaida.setSize (1, samplesPerBlock);
    irSaidaLado.setSize (1, samplesPerBlock);
    ladoCauda.setSize (1, samplesPerBlock);
    loopAntesSoa = pLoopAntes->load() > 0.5f;
    juce::ignoreUnused (amp);
    updateLatency();

    // Efeitos
    delay.prepare (sampleRate);
    delayCauda.prepare (sampleRate);
    delayReverso.prepare (sampleRate);
    trocasDePresetVistas = trocasDePreset.load();

    reverbAlg.prepare (sampleRate, samplesPerBlock);
    reverbAlgAtivo = false;
    reverbLimpo = reverb2Limpo = reverbDelayLimpo = false;   // (limpam-se nos primeiros blocos)
    leitorFaixa.prepare (sampleRate);
    reverbAlg2.prepare (sampleRate, samplesPerBlock);
    reverb2Ativo = false;
    reverb2Gain.reset (sampleRate, 0.05);
    reverb2Gain.setCurrentAndTargetValue (0.0f);
    reverb2Bal.reset (sampleRate, 0.05);
    reverb2Bal.setCurrentAndTargetValue (0.5f);
    reverbWetGain.reset (sampleRate, 0.05);
    reverbEntra.reset (sampleRate, 0.02);
    revCauda = false;
    revSilencio = 0;
    reverbDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.3) + 1);   // pré-atraso até 35 + 250 ms
    reverbDelay.prepare (stereo);
    reverbDelay.reset();
    reverbWet.setSize (2, samplesPerBlock);
    reverbWet2.setSize (2, samplesPerBlock);
    reverbIn.setSize (2, samplesPerBlock);
    reverbDry.reset (sampleRate, 0.05);
    reverbPredelay.reset (sampleRate, 0.1);
    updateReverb (true);


    arpeggiator.prepare (sampleRate, samplesPerBlock);
    arpInput.setSize (1, samplesPerBlock);
    arpOutput.setSize (2, samplesPerBlock);
    gateChave.setSize (1, samplesPerBlock);
    chunkMidiIn.ensureSize (2048);
    chunkMidiOut.ensureSize (2048);

    // Pedais novos, chorus, pedal de volume e afinador
    wah.prepare (sampleRate);
    octaver.prepare (sampleRate);
    fuzz.prepare (sampleRate, samplesPerBlock);
    overdrive.prepare (sampleRate, samplesPerBlock);
    overdrive2.prepare (sampleRate, samplesPerBlock);
    pedalNam.prepare (sampleRate, samplesPerBlock);
    {
        const juce::ScopedLock lock (capturaLock);
        capturaOd.prepare (sampleRate, samplesPerBlock);
        for (auto& o : outboards)
            o.captura.prepare (sampleRate, samplesPerBlock);
    }
    for (auto& o : outboards)
    {
        o.motor.prepare (sampleRate, samplesPerBlock);
        o.igual.prepare (sampleRate, samplesPerBlock);
    }
    estavelComp.prepare (sampleRate, samplesPerBlock);
    estavelPhaser.prepare (sampleRate, samplesPerBlock);
    estavelUnivibe.prepare (sampleRate, samplesPerBlock);
    odParalelo.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    pedalLatency = latenciaPedais();
    updateLatency();
    tremolo.prepare (sampleRate);
    phaser.prepare (sampleRate);
    univibe.prepare (sampleRate);
    flanger.prepare (sampleRate);
    autoWah.prepare (sampleRate);
    pitchShifter.prepare (sampleRate);
    slicer.prepare (sampleRate);
    parametricEq.prepare (sampleRate);
    chorus.prepare (mono);
    chorus.reset();
    chorus.setCentreDelay (7.0f);
    chorus.setFeedback (0.0f);
    chorus.setMix (1.0f);
    chorusRight.prepare (mono);
    chorusRight.reset();
    chorusRight.setCentreDelay (9.0f);
    chorusRight.setFeedback (0.0f);
    chorusRight.setMix (1.0f);
    chorusBypass.prepare (sampleRate);
    chorusEnche = -1;
    chorusDry.setSize (1, samplesPerBlock);
    chorusEsq.setSize (3, samplesPerBlock);
    chorusLargo.prepare (sampleRate);
    chorusLargoMix.reset (sampleRate, 0.03);
    chorusLargoMix.setCurrentAndTargetValue (rawParam ("chorus_modo")->load() > 0.5f ? 1.0f : 0.0f);
    chorusSide.setSize (1, samplesPerBlock);
    exprVolume.reset (sampleRate, 0.03);
    exprVolume.setCurrentAndTargetValue (1.0f);
    saidaGanho.reset (sampleRate, 0.05);
    saidaGanho.setCurrentAndTargetValue (dbGain (pSaida->load()));
    tunerMute.reset (sampleRate, 0.02);
    tunerMute.setCurrentAndTargetValue (pTunerOn->load() > 0.5f ? 0.0f : 1.0f);
    pitchTracker.prepare (sampleRate);

    compressor.prepare (sampleRate, samplesPerBlock);
    graphicEq.prepare (sampleRate);
    graphicEqR.prepare (sampleRate);
    eqPosSoa = juce::jlimit (0, 2, (int) rawParam ("geq_pos")->load());
    for (int c = 0; c < 2; ++c)
    {
        ordemGanho[(size_t) c].reset (sampleRate, 0.006);
        ordemGanho[(size_t) c].setCurrentAndTargetValue (1.0f);
    }
    ordemSoa = ordemPedida.le();
    metronome.prepare (sampleRate);
    guitarSynth.prepare (sampleRate);
    synthPoli.prepare (sampleRate);
    synthBypass.prepare (sampleRate);
    synthOut.setSize (2, samplesPerBlock);
    arpSeco.reset (sampleRate, 0.05);
    arpMolhado.reset (sampleRate, 0.05);
    arpSeco.setCurrentAndTargetValue (1.0f);
    arpMolhado.setCurrentAndTargetValue (1.0f);
    synthMix.reset (sampleRate, 0.05);
    synthNivel.reset (sampleRate, 0.05);
    synthNivel.setCurrentAndTargetValue (1.0f);
    synthTroca.reset (sampleRate, 0.01);
    synthTroca.setCurrentAndTargetValue (1.0f);
    synthPosSoa = odPilhaSoa = -1;
    chorusMixNow.reset (sampleRate, 0.03);
    chorusMixNow.setCurrentAndTargetValue (pChorusMix->load() * 0.01f);
    cabineMix.fill (-1.0f);
    cabineSeca.setSize (2, samplesPerBlock);
    odSalto.prepare (sampleRate);
    synthMix.setCurrentAndTargetValue (pSynthMix->load() * 0.01f);
    synthWasActive = false;
    cortesColuna.prepare (sampleRate);
    coneColuna.prepare (sampleRate);
    corpoColuna.prepare (sampleRate);
    salaColuna.prepare (sampleRate);
    dobraColuna.prepare (sampleRate);
    looper.prepare (sampleRate, 120.0);   // até 2 minutos de loop (v1.12; antes 60 s)
    recorder.stop();                     // mudou a taxa de amostragem: fecha uma gravação aberta
}

// Saturação suave do topo do Boost: direito até 0,5; daí para cima dobra (tanh) e nunca passa de 1,5.
float BactoneProcessor::boostSaturate (float x)
{
    constexpr float joelho = 0.5f, teto = 1.5f;
    const float a = std::abs (x);
    if (a <= joelho)
        return x;
    return std::copysign (joelho + (teto - joelho) * std::tanh ((a - joelho) / (teto - joelho)), x);
}

// O que a saturação do Boost tira ao som (boostSaturate(x) - x) e a sua antiderivada (zero até ao
// joelho): para o anti-aliasing por antiderivada só na parte que satura.
double BactoneProcessor::boostResiduo (double x)
{
    const double a = std::abs (x);
    return a <= 0.5 ? 0.0 : std::copysign (0.5 + std::tanh (a - 0.5), x) - x;
}

double BactoneProcessor::boostResiduoAntiderivada (double x)
{
    const double a = std::abs (x);
    return a <= 0.5 ? 0.0 : 0.5 * (a - 0.5) + adaa::logCosh (a - 0.5) - 0.5 * (a * a - 0.25);
}

// A 2.ª primitiva do resíduo (ímpar, zero até ao joelho). Com u = |x| - 0,5 e o resíduo tanh(u) - u:
// F2 = ∫ logCosh(t) dt - u³/6, e ∫0..u logCosh = u²/2 - u·ln2 + ½(π²/12 + Li2(-e^(-2u))).
static double dilogNegativo (double z)   // Li2(-z), z em [0, 1]
{
    // Landen: Li2(-z) = -Li2(z/(1+z)) - ½ ln²(1+z); a série de Li2(w) com w <= 0,5 converge depressa.
    const double w = z / (1.0 + z), l = std::log1p (z);
    double soma = 0.0, wk = w;
    for (int k = 1; k <= 40; ++k, wk *= w)
        soma += wk / ((double) k * k);
    return -soma - 0.5 * l * l;
}

double BactoneProcessor::boostResiduoAntiderivada2 (double x)
{
    const double a = std::abs (x);
    if (a <= 0.5)
        return 0.0;
    const double u = a - 0.5;
    const double pi2 = 9.86960440108935861883;
    const double f2 = 0.5 * u * u - u * 0.69314718055994531 + 0.5 * (pi2 / 12.0 + dilogNegativo (std::exp (-2.0 * u))) - u * u * u / 6.0;
    return x < 0.0 ? -f2 : f2;   // (ímpar; o f2 é negativo: nada de copysign)
}

void BactoneProcessor::updateBoost (bool on, bool force)
{
    // (v1.22) A Voz: quatro circuitos de referência, feitos com os mesmos dois filtros (ao trocar, deslizam de uma para a outra).
    //   Limpo: nada (um pré de ganho limpo, plano);  Médios: o de sempre;
    //   Agudos: um treble booster (pouco grave a entrar e os agudos empurrados: -9 dB abaixo de 700 Hz, +6 dB a 3 kHz);
    //   Gordo: um pré de eco de fita (+4 dB abaixo de 200 Hz e o topo um pouco mais macio, -2 dB a 5 kHz).
    const int voz = juce::jlimit (0, (int) numVozesBoost - 1, (int) rawParam ("boost_voz")->load());
    const int chave = on ? 1 + voz : -voz;
    if (! force && chave == lastBoostOn)
        return;

    // O Boost de sempre (os Médios): dois filtros, uma prateleira de -6 dB abaixo de 150 Hz e uma
    // bossa de +5 dB a 800 Hz. Desligado, os filtros ficam neutros (0 dB) em vez de saírem da cadeia: sem estalos.
    // Os coeficientes fazem-se em arrays (sem reservar memória). Até à v0.49 havia outros tipos
    // (Limpo, Agudos, Gordo, Quente, Germânio, Aperto, Transparente e Fita) e até à v0.50 o Foco
    // (deslocava a bossa uma oitava para cada lado; v0.51: fica a 5, a meio): estão no histórico do Git.
    using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto sr = currentSampleRate;
    float shelfHz = 150.0f, shelfDb = 0.0f, peakHz = 800.0f, peakQ = 0.8f, peakDb = 0.0f;
    if (voz == vozAgudos)     { shelfHz = 700.0f; peakHz = 3000.0f; peakQ = 0.6f; }
    else if (voz == vozGorda) { shelfHz = 200.0f; peakHz = 5000.0f; peakQ = 0.6f; }
    if (on)
    {
        if (voz == vozMedios)      { shelfDb = -6.0f; peakDb = 5.0f; }
        else if (voz == vozAgudos) { shelfDb = -9.0f; peakDb = 6.0f; }
        else if (voz == vozGorda)  { shelfDb = 4.0f;  peakDb = -2.0f; }
    }
    peakHz = juce::jmin (peakHz, (float) (0.45 * sr));
    const float alvos[5] = { shelfHz, shelfDb, peakHz, peakQ, peakDb };
    for (size_t i = 0; i < boostFiltro.size(); ++i)
        if (force)
            boostFiltro[i].setCurrentAndTargetValue (alvos[i]);
        else
            boostFiltro[i].setTargetValue (alvos[i]);
    if (force)
    {
        boostLow.poe (fx::BiquadSuave::deJuce (Arr::makeLowShelf (sr, shelfHz, 0.707f, dbGain (shelfDb))));
        boostMid.poe (fx::BiquadSuave::deJuce (Arr::makePeakFilter (sr, peakHz, peakQ, dbGain (peakDb))));
    }
    lastBoostOn = chave;
}

// (v1.22) O Tight: o grave que não entra no ganho. Um polo: o que está abaixo do canto sai a 1/12 (-21,6 dB), o resto passa.
// A 0 não corre (o som de antes, amostra a amostra); entra e sai a deslizar.
void BactoneProcessor::processBoostTight (float* d, int n, bool on)
{
    const float botao = on ? juce::jlimit (0.0f, 10.0f, rawParam ("boost_tight")->load()) : 0.0f;
    boostTightMistura.setTargetValue (juce::jmin (1.0f, botao * 2.0f));
    boostTightPolo.setTargetValue (1.0f - std::exp (-juce::MathConstants<float>::twoPi * boostTightHz (botao) / (float) currentSampleRate));
    if (boostTightMistura.getTargetValue() <= 0.0f && ! boostTightMistura.isSmoothing())
    {
        boostTightPolo.setCurrentAndTargetValue (boostTightPolo.getTargetValue());
        boostTightLp = 0.0f;
        return;
    }
    static const float corta = 1.0f - juce::Decibels::decibelsToGain (boostTightFundoDb);
    for (int i = 0; i < n; ++i)
    {
        boostTightLp += boostTightPolo.getNextValue() * (d[i] - boostTightLp);
        d[i] -= boostTightMistura.getNextValue() * corta * boostTightLp;
    }
}

// Os filtros do Boost: os coeficientes seguem os valores suavizados de 16 em 16 amostras e
// deslizam entre eles (sem estalos ao mexer no Foco, no Tipo ou ao ligar).
void BactoneProcessor::processBoostFilters (float* d, int n)
{
    using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto sr = currentSampleRate;
    for (int pos = 0; pos < n; pos += fx::BiquadSuave::passo)
    {
        const int k = juce::jmin (fx::BiquadSuave::passo, n - pos);
        bool mexe = false;
        for (auto& v : boostFiltro)
            mexe = mexe || v.isSmoothing();
        if (mexe)
        {
            float v[5];
            for (size_t j = 0; j < boostFiltro.size(); ++j)
                v[j] = boostFiltro[j].skip (k);
            boostLow.vaiPara (fx::BiquadSuave::deJuce (Arr::makeLowShelf (sr, v[0], 0.707f, dbGain (v[1]))), k);
            boostMid.vaiPara (fx::BiquadSuave::deJuce (Arr::makePeakFilter (sr, v[2], v[3], dbGain (v[4]))), k);
        }
        for (int i = pos; i < pos + k; ++i)
            d[i] = boostMid.process (boostLow.process (d[i]));
    }
    boostLow.fimDoBloco();
    boostMid.fimDoBloco();
}

void BactoneProcessor::updateToneStack (bool force)
{
    const float alvos[3] = { knobToDb (pBass->load()), knobToDb (pMid->load()), knobToDb (pTreble->load()) };
    for (size_t k = 0; k < toneNow.size(); ++k)
        if (force)
            toneNow[k].setCurrentAndTargetValue (alvos[k]);
        else
            toneNow[k].setTargetValue (alvos[k]);
    if (force)
    {
        const auto sr = currentSampleRate;
        bass.poe (fx::BiquadSuave::deJuce (Coeffs::makeLowShelf (sr, 120.0f, 0.707f, dbGain (alvos[0]))));
        mid.poe (fx::BiquadSuave::deJuce (Coeffs::makePeakFilter (sr, 700.0f, 0.7f, dbGain (alvos[1]))));
        treble.poe (fx::BiquadSuave::deJuce (Coeffs::makeHighShelf (sr, 3000.0f, 0.707f, dbGain (alvos[2]))));
    }
}

// O equalizador do amp (depois do modelo), com os coeficientes a deslizar como os do Boost.
void BactoneProcessor::processToneStack (float* d, int n)
{
    const auto sr = currentSampleRate;
    for (int pos = 0; pos < n; pos += fx::BiquadSuave::passo)
    {
        const int k = juce::jmin (fx::BiquadSuave::passo, n - pos);
        if (toneNow[0].isSmoothing())
            bass.vaiPara (fx::BiquadSuave::deJuce (Coeffs::makeLowShelf (sr, 120.0f, 0.707f, dbGain (toneNow[0].skip (k)))), k);
        if (toneNow[1].isSmoothing())
            mid.vaiPara (fx::BiquadSuave::deJuce (Coeffs::makePeakFilter (sr, 700.0f, 0.7f, dbGain (toneNow[1].skip (k)))), k);
        if (toneNow[2].isSmoothing())
            treble.vaiPara (fx::BiquadSuave::deJuce (Coeffs::makeHighShelf (sr, 3000.0f, 0.707f, dbGain (toneNow[2].skip (k)))), k);
        for (int i = pos; i < pos + k; ++i)
            d[i] = treble.process (mid.process (bass.process (d[i])));
    }
    bass.fimDoBloco();
    mid.fimDoBloco();
    treble.fimDoBloco();
}

double BactoneProcessor::impulseEnergy (const juce::AudioBuffer<float>& ir)
{
    double energy = 0.0;
    for (int i = 0; i < ir.getNumSamples(); ++i)
        energy += (double) ir.getSample (0, i) * ir.getSample (0, i);
    return energy;
}

void BactoneProcessor::updateReverb (bool force)
{
    const float on = pReverbOn->load(), size = pReverbSize->load(), mix = pReverbMix->load();
    const float pre = rawParam ("reverb_predelay")->load();
    // O Tamanho e o Hold vão direto para os ajustes, a cada bloco.
    reverbAjustes.tamanho = size * 0.01f;
    reverbAjustes.hold = rawParam ("reverb_hold")->load() > 0.5f && on > 0.5f;   // (v0.84) sem Hold na cauda
    reverbAjustes.modo = (int) rawParam ("reverb_mode")->load();
    reverbAjustes.tensao = rawParam ("reverb_tensao")->load() * 0.01f;
    reverbAjustes.oitava = rawParam ("reverb_oitava")->load() * 0.01f;
    reverbAjustes.modulacao = rawParam ("reverb_mod")->load() * 0.01f;
    reverbAjustes.graves = rawParam ("reverb_graves")->load() * 0.01f;
    if (! force && on == lastRevOn && size == lastRevSize && mix == lastRevMix && pre == lastRevPre)
        return;

    // Desligado, o wet desce a zero com rampa. O som direto é misturado à parte (reverbDry),
    // porque o wet passa por um pré-atraso. Só o Hall (v0.50; antes havia a Sala, o Plate e a Mola):
    // uma FDN de linhas longas com 35 ms de pré-atraso (o som direto ouve-se antes das reflexões);
    // o Pré-atraso do botão soma-se a esses (0 = o de sempre).
    const float m = on > 0.5f ? mix * 0.01f : 0.0f;
    const float predelayMs = 35.0f + pre;
    // O reverb antigo saía com 1,5 x a Mistura (3 x o wetLevel de m / 2); o novo já vem acertado.
    // (v0.84) Desligado com cauda a soar, o wet fica com a Mistura de quando estava ligado e só a
    // entrada fecha; a cauda acaba sozinha (processReverb).
    if (on > 0.5f)
    {
        revMixLigado = m;
        revCauda = false;
    }
    else if (reverbAlgAtivo && lastRevOn > 0.5f && revMixLigado > 0.0f && ! force)
    {
        revCauda = true;
        revSilencio = 0;
    }
    reverbEntra.setTargetValue (on > 0.5f ? 1.0f : 0.0f);
    reverbWetGain.setTargetValue (revCauda ? revMixLigado : m);
    // O juce::Reverb multiplicava o som direto por 2 (dryScaleFactor): toda a calibração de
    // volumes foi feita assim, por isso o som direto mantém esse ganho.
    reverbDry.setTargetValue (2.0f * (1.0f - m * 0.4f));
    reverbPredelay.setTargetValue (predelayMs * 0.001f * (float) currentSampleRate);
    if (force)
    {
        reverbDry.setCurrentAndTargetValue (reverbDry.getTargetValue());
        reverbPredelay.setCurrentAndTargetValue (reverbPredelay.getTargetValue());
        reverbWetGain.setCurrentAndTargetValue (reverbWetGain.getTargetValue());
        reverbEntra.setCurrentAndTargetValue (reverbEntra.getTargetValue());
    }

    lastRevOn = on; lastRevSize = size; lastRevMix = mix; lastRevPre = pre;
}

void BactoneProcessor::processReverb (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples)
{
    updateReverb (false);
    reverbWet.setSize (2, numSamples, false, false, true);
    reverbWet.clear();
    // Só corre com o wet a soar (ou a descer); ao voltar, recomeça vazio.
    const bool algAtivo = reverbWetGain.isSmoothing() || reverbWetGain.getTargetValue() > 0.0f;
    if (algAtivo)
    {
        if (! reverbAlgAtivo)
        {
            // (v1.27) Só limpa aqui o que não se limpou calado (ligar logo a seguir a desligar).
            if (! reverbLimpo)
                reverbAlg.reset();
            if (! reverbDelayLimpo)
                reverbDelay.reset();
            reverbLimpo = reverbDelayLimpo = false;
        }
        reverbIn.setSize (2, numSamples, false, false, true);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* in = buffer.getReadPointer (ch);
            auto* out = reverbIn.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                // (v0.84) A entrada fecha com o reverb desligado (a cauda continua).
                const float e = ch == 0 ? reverbEntra.getNextValue() : reverbEntra.getCurrentValue();
                reverbDelay.pushSample (ch, in[i] * e);
                out[i] = reverbDelay.popSample (ch, ch == 0 ? reverbPredelay.getNextValue() : reverbPredelay.getCurrentValue());
            }
        }
        reverbAlg.process (reverbIn.getReadPointer (0), numChannels > 1 ? reverbIn.getReadPointer (1) : nullptr,
                           reverbWet.getWritePointer (0), numChannels > 1 ? reverbWet.getWritePointer (1) : nullptr,
                           numSamples, reverbAjustes);
        // (v1.12) O 2.º modo: o mesmo que entra, noutro reverb, e os dois somados pela potência (a meio, cada um a 0,707).
        {
            const int modo2 = juce::jlimit (0, fx::ReverbAlgoritmico::numModos, (int) rawParam ("reverb_mode2")->load());
            if (modo2 > 0)
                reverb2Modo = modo2 - 1;
            reverb2Gain.setTargetValue (modo2 > 0 ? 1.0f : 0.0f);
            reverb2Bal.setTargetValue (rawParam ("reverb_bal")->load() * 0.01f);
            const bool ha2 = reverb2Gain.isSmoothing() || reverb2Gain.getTargetValue() > 0.0f;
            if (ha2)
            {
                if (! reverb2Ativo)
                {
                    if (! reverb2Limpo)
                        reverbAlg2.reset();
                    reverb2Limpo = false;
                    reverb2Bal.setCurrentAndTargetValue (reverb2Bal.getTargetValue());
                }
                auto aj2 = reverbAjustes;
                aj2.modo = reverb2Modo;
                reverbWet2.setSize (2, numSamples, false, false, true);
                reverbAlg2.process (reverbIn.getReadPointer (0), numChannels > 1 ? reverbIn.getReadPointer (1) : nullptr,
                                    reverbWet2.getWritePointer (0), numChannels > 1 ? reverbWet2.getWritePointer (1) : nullptr, numSamples, aj2);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float g2 = reverb2Gain.getNextValue(), ang = juce::MathConstants<float>::halfPi * reverb2Bal.getNextValue();
                    const float w1 = 1.0f + g2 * (std::cos (ang) - 1.0f), w2 = g2 * std::sin (ang);
                    for (int ch = 0; ch < numChannels; ++ch)
                        reverbWet.getWritePointer (ch)[i] = w1 * reverbWet.getSample (ch, i) + w2 * reverbWet2.getSample (ch, i);
                }
            }
            reverb2Ativo = ha2;
        }
        // (v0.86) Ducking: a cauda baixa enquanto se toca e sobe quando se para (a envolvente do som
        // direto, como no delay: todo o ducking a partir de -34 dBFS, nada abaixo de -54 dBFS).
        const float duck = rawParam ("reverb_duck")->load() * 0.01f;
        for (int i = 0; i < numSamples; ++i)
        {
            float g = reverbWetGain.getNextValue();
            if (duck > 0.0f)
            {
                float a = std::abs (buffer.getSample (0, i));
                if (numChannels > 1)
                    a = juce::jmax (a, std::abs (buffer.getSample (1, i)));
                revEnvolvente += (a > revEnvolvente ? revKAtaque : revKLargar) * (a - revEnvolvente);
                g *= 1.0f - duck * juce::jlimit (0.0f, 1.0f, (revEnvolvente - 0.002f) * (1.0f / 0.018f));
            }
            for (int ch = 0; ch < numChannels; ++ch)
                reverbWet.getWritePointer (ch)[i] *= g;
        }
        // (v0.95) Largura: a parte lateral (esquerda menos direita) da cauda desce até zero (cauda em mono).
        if (const float larg = rawParam ("reverb_width")->load() * 0.01f; larg < 0.999f && numChannels > 1)
        {
            auto* wl = reverbWet.getWritePointer (0);
            auto* wr = reverbWet.getWritePointer (1);
            for (int i = 0; i < numSamples; ++i)
            {
                const float m = 0.5f * (wl[i] + wr[i]), sd = 0.5f * (wl[i] - wr[i]) * larg;
                wl[i] = m + sd;
                wr[i] = m - sd;
            }
        }
    }
    else
    {
        reverbPredelay.skip (numSamples);
        reverbEntra.skip (numSamples);
    }
    // (v0.84) A cauda de um reverb desligado: quando se cala (meio segundo abaixo de -100 dB), o wet
    // vai a zero e o reverb para.
    if (revCauda && algAtivo)
    {
        float pico = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            pico = juce::jmax (pico, reverbWet.getMagnitude (ch, 0, numSamples));
        revSilencio = pico < 1.0e-5f ? revSilencio + numSamples : 0;
        if (revSilencio > (juce::int64) (0.5 * currentSampleRate))
        {
            revCauda = false;
            reverbWetGain.setCurrentAndTargetValue (0.0f);
        }
    }
    reverbAlgAtivo = algAtivo;
    if (! algAtivo && reverb2Ativo)
    {
        reverb2Ativo = false;
        reverb2Gain.setCurrentAndTargetValue (0.0f);
    }
    // (v1.27) Calados: uma peça por bloco, para o ligar seguinte ser de graça.
    if (! algAtivo)
    {
        if (! reverbDelayLimpo)
        {
            reverbDelay.reset();
            reverbDelayLimpo = true;
        }
        else if (! reverbLimpo)
            reverbLimpo = reverbAlg.limpaAosPoucos();
    }
    if (! reverb2Ativo && ! reverb2Limpo)
        reverb2Limpo = reverbAlg2.limpaAosPoucos();
    cortaReverb (numChannels, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float dry = reverbDry.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] = buffer.getSample (ch, i) * dry + reverbWet.getSample (ch, i);
    }
}

// Corte de graves e de agudos na cauda. Da v0.49 à v0.59 eram dois botões (20 a 800 Hz e 1 a 20 kHz);
// v0.60: ficam fixos a 100 Hz e a 1,2 kHz (pedido do utilizador) e os botões saíram do pedal.
float BactoneProcessor::corteAgudosDoTom (float tom, int modo)
{
    // Uma oitava por cada quarto do botão: de 300 Hz a 4,8 kHz (a meio, os 1,2 kHz de sempre);
    // a Mola (v0.86) vive dos agudos que pingam, por isso o corte dela fica 3 x mais alto.
    const float hz = reverbCorteAgudos * std::pow (2.0f, (juce::jlimit (0.0f, 100.0f, tom) - 50.0f) / 25.0f);
    return modo == fx::ReverbAlgoritmico::modoMola ? 3.0f * hz : hz;
}

void BactoneProcessor::cortaReverb (int numChannels, int numSamples)
{
    const auto sr = currentSampleRate;
    using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
    const float corte = juce::jmin (corteAgudosDoTom (rawParam ("reverb_tom")->load(), reverbAjustes.modo),
                                    (float) (sr * 0.45));
    if (reverbCorteTaxa != sr)
    {
        const auto kg = fx::BiquadSuave::deJuce (Arr::makeHighPass (sr, reverbCorteGraves, 0.7071f));
        const auto ka = fx::BiquadSuave::deJuce (Arr::makeLowPass (sr, corte, 0.7071f));
        for (size_t ch = 0; ch < 2; ++ch)
        {
            reverbCorteG[ch].reset(); reverbCorteG[ch].poe (kg);
            reverbCorteA[ch].reset(); reverbCorteA[ch].poe (ka);
        }
        reverbCorteTaxa = sr;
        reverbCorteFeito = corte;
        revKAtaque = (float) (1.0 - std::exp (-1.0 / (0.003 * sr)));
        revKLargar = (float) (1.0 - std::exp (-1.0 / (0.25 * sr)));
    }
    else if (corte != reverbCorteFeito)
    {
        // O Tom a mexer: os coeficientes deslizam (20 ms), sem estalos.
        const auto ka = fx::BiquadSuave::deJuce (Arr::makeLowPass (sr, corte, 0.7071f));
        for (size_t ch = 0; ch < 2; ++ch)
            reverbCorteA[ch].vaiPara (ka, (int) (0.02 * sr));
        reverbCorteFeito = corte;
    }
    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
    {
        auto* w = reverbWet.getWritePointer (ch);
        auto& fg = reverbCorteG[(size_t) ch];
        auto& fa = reverbCorteA[(size_t) ch];
        for (int i = 0; i < numSamples; ++i)
            w[i] = fa.process (fg.process (w[i]));
        fg.fimDoBloco(); fa.fimDoBloco();
    }
}

// --- Cabine por IR ---

bool BactoneProcessor::preparaIr (const juce::File& file, double taxaDoPrograma, bool minima, patches::IrPronta& pronta)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    // Ficheiros estragados: sem amostras, ou com uma taxa absurda (um AIFF guarda-a num número de
    // vírgula flutuante, que pode vir NaN ou infinito).
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0
        || ! (reader->sampleRate >= 4000.0 && reader->sampleRate <= 768000.0))
        return false;

    // Só o primeiro canal e no máximo 2 s (v0.79; era 1 s): as IR de coluna têm poucas dezenas de
    // milissegundos, mas as de sala e as de coluna com o ar do estúdio passam do segundo. Cortada,
    // a cauda acaba com 10 ms a descer (sem estalo).
    const auto maximo = (juce::int64) (reader->sampleRate * 2.0);
    const int length = (int) juce::jmin (reader->lengthInSamples, maximo);
    juce::AudioBuffer<float> ir (1, length);
    reader->read (&ir, 0, length, 0, true, false);
    if (reader->lengthInSamples > maximo)
    {
        const int desce = juce::jmin (length, (int) (reader->sampleRate * 0.01));
        ir.applyGainRamp (0, length - desce, desce, 1.0f, 0.0f);
    }

    // Um WAV de vírgula flutuante pode trazer NaN ou infinitos: essas amostras ficam a zero.
    for (int i = 0; i < length; ++i)
        if (! std::isfinite (ir.getSample (0, i)))
            ir.setSample (0, i, 0.0f);

    // v0.79: a IR vai já à taxa do programa, com o reamostrador dos modelos (sinc de Kaiser, plano até
    // aos 20 kHz e 100 dB fora da banda). A Convolution do JUCE reamostrava com um filtro mais curto,
    // que tirava agudos e deixava passar imagens. Se a taxa do programa mudar depois, a Convolution
    // ainda reamostra (como antes).
    double taxa = reader->sampleRate;
    if (taxaDoPrograma >= 8000.0 && std::abs (taxaDoPrograma - taxa) >= 0.5)
    {
        ir = reamostraIr (ir, taxa, taxaDoPrograma);
        taxa = taxaDoPrograma;
    }

    // v0.79, opcional: a IR em fase mínima (a mesma resposta em frequência, com a energia toda no
    // início: tira o atraso do micro até ao cone e o pré-eco; o ataque fica mais seco).
    if (minima)
        ir = faseMinima (ir);

    ir = semSilencioNoInicio (ir, taxa);

    // Ajusta a IR ao volume de uma coluna normal com uma guitarra (v1.03, ver VolumeNam.h; até aí, a uma energia
    // fixa): trocar de cabine não dá saltos de volume, seja qual for o nível a que a IR foi gravada, e um amp com
    // IR soa tão alto como um que já traz a coluna. (A normalização do JUCE deixava o som cerca de 28 dB mais baixo.)
    const double energy = impulseEnergy (ir);
    if (! std::isfinite (energy) || energy <= 1.0e-12)
        return false;
    ir.applyGain ((float) (1.0 / std::sqrt (energy)));
    ir.applyGain (juce::Decibels::decibelsToGain ((float) volumenam::acertoDaIr (ir.getReadPointer (0), ir.getNumSamples(), taxa)));
    pronta.corpoDb = (float) juce::jlimit (-6.0, 6.0, volumenam::acertoDaIr (ir.getReadPointer (0), ir.getNumSamples(), taxa, &fx::CorpoColuna::curva));
    pronta.ir = std::move (ir);
    pronta.taxa = taxa;
    return true;
}

bool BactoneProcessor::loadImpulseResponse (int amp, const juce::File& file)
{
    if (amp < 0 || amp >= numAmps)
        return false;
    patches::IrPronta pronta;
    patches::ChaveIr chave;
    if (! irPreparada (file, pronta, chave))
        return false;
    corpoDaIr[(size_t) amp] = pronta.corpoDb;
    irsDoCanal[(size_t) amp][0] = std::move (pronta);
    entregaIr (amp);
    irLoaded[(size_t) amp] = true;
    irNoCanal[(size_t) amp] = chave;
    params.state.setProperty (irProperty (amp), file.getFullPathName(), nullptr);
    return true;
}

bool BactoneProcessor::irPreparada (const juce::File& file, patches::IrPronta& pronta, patches::ChaveIr& chave)
{
    chave = pedidoDosProntos (false).ir (file);
    if (! prontos.tiraIr (chave, pronta))
    {
        if (! preparaIr (file, chave.taxa, chave.faseMinima, pronta))
            return false;
        prontos.poeIr (chave, pronta);
    }
    return true;
}

void BactoneProcessor::entregaIr (int amp)
{
    auto& [a, b] = irsDoCanal[(size_t) amp];
    const float mistura = rawParam ("cab_mix")->load() * 0.01f;
    auto pronta = a;
    if (b.ir.getNumSamples() > 0 && std::abs (b.taxa - a.taxa) < 0.5)
        pronta.ir = fx::DoisMicrofones::junta (a.ir, b.ir, mistura, a.taxa);
    // A Convolution prepara a IR numa thread própria e troca-a sem interromper o áudio; o pedido
    // chega-lhe pela thread de áudio (ver IrTroca).
    apagaIrsUsadas();
    delete irCanais[(size_t) amp].entrada.exchange (new IrTroca { std::move (pronta.ir), pronta.taxa }, std::memory_order_acq_rel);
    misturaFeita = mistura;
    bool ha = false;
    for (const auto& c : irsDoCanal)
        ha = ha || c[1].ir.getNumSamples() > 0;
    haSegundaIr = ha;
}

bool BactoneProcessor::loadSegundaIr (int amp, const juce::File& file)
{
    if (amp < 0 || amp >= numAmps)
        return false;
    patches::IrPronta pronta;
    patches::ChaveIr chave;
    if (! irPreparada (file, pronta, chave))
        return false;
    irsDoCanal[(size_t) amp][1] = std::move (pronta);
    irBNoCanal[(size_t) amp] = chave;
    params.state.setProperty (irBProperty (amp), file.getFullPathName(), nullptr);
    if (irLoaded[(size_t) amp])
        entregaIr (amp);
    return true;
}

void BactoneProcessor::clearSegundaIr (int amp)
{
    if (amp < 0 || amp >= numAmps)
        return;
    params.state.removeProperty (irBProperty (amp), nullptr);
    irBNoCanal[(size_t) amp] = {};
    if (std::exchange (irsDoCanal[(size_t) amp][1], {}).ir.getNumSamples() > 0 && irLoaded[(size_t) amp])
        entregaIr (amp);
}

juce::File BactoneProcessor::getSegundaIrFile (int amp) const
{
    return juce::File (params.state.getProperty (irBProperty (juce::jlimit (0, numAmps - 1, amp))).toString());
}

// (v1.05) Muitas IR trazem 1 ms quase mudo antes do som (o ar entre o micro e o cone), que só atrasa a guitarra. Começa
// 8 amostras antes de ela passar os -60 dB do pico, com essas a subir do zero; com mais de 10 ms de silêncio fica como está (não
// é uma coluna). O corte da Convolution do JUCE é por um nível fixo, e mudava com o volume da IR.
juce::AudioBuffer<float> BactoneProcessor::semSilencioNoInicio (const juce::AudioBuffer<float>& ir, double taxa)
{
    const int n = ir.getNumSamples(), sobe = 8, maximo = juce::jmin (n, (int) (taxa * 0.01));
    const float limite = ir.getMagnitude (0, 0, n) * 0.001f;
    int i = 0;
    while (i < maximo && std::abs (ir.getSample (0, i)) < limite)
        ++i;
    const int de = i - sobe;
    if (de <= 0 || i >= maximo)
        return ir;
    juce::AudioBuffer<float> out (1, n - de);
    out.copyFrom (0, 0, ir, 0, de, n - de);
    out.applyGainRamp (0, sobe, 0.0f, 1.0f);
    return out;
}

// Reamostra uma IR (mono) de uma taxa para outra, sem atraso: o reamostrador está centrado (cada
// saída é a entrada filtrada na mesma posição); juntam-se zeros no fim para sair a cauda toda.
juce::AudioBuffer<float> BactoneProcessor::reamostraIr (const juce::AudioBuffer<float>& ir, double de, double para)
{
    int64_t num = 1, den = 1;
    resample::ratio (de, para, num, den);
    const int n = ir.getNumSamples();
    resample::Resampler r;
    const int folga = 128;
    r.prepare (num, den, n + folga + 4096, juce::jmin (de, para));
    std::vector<float> entrada ((size_t) (n + r.getHalfWidth() + folga), 0.0f);
    std::copy (ir.getReadPointer (0), ir.getReadPointer (0) + n, entrada.begin());
    std::vector<float> saida ((size_t) r.getMaxOutput());
    const int feitas = r.process (entrada.data(), (int) entrada.size(), saida.data());
    const int quer = juce::jmax (1, (int) std::ceil ((double) n * para / de));
    juce::AudioBuffer<float> out (1, quer);
    out.clear();
    std::copy (saida.begin(), saida.begin() + juce::jmin (quer, feitas), out.getWritePointer (0));
    return out;
}

// Fase mínima pelo cepstro real (método clássico de Oppenheim e Schafer): log do módulo do
// espectro, cepstro dobrado para o lado causal e exponencial de volta. O FFT é 4x mais comprido que
// a IR, para o cepstro não se sobrepor.
juce::AudioBuffer<float> BactoneProcessor::faseMinima (const juce::AudioBuffer<float>& ir)
{
    const int n = ir.getNumSamples();
    int ordem = 1;
    while ((1 << ordem) < n * 4 && ordem < 20)
        ++ordem;
    const int tamanho = 1 << ordem;
    juce::dsp::FFT fft (ordem);
    using C = juce::dsp::Complex<float>;
    std::vector<C> a ((size_t) tamanho), b ((size_t) tamanho);
    for (int i = 0; i < juce::jmin (n, tamanho); ++i)
        a[(size_t) i] = C (ir.getSample (0, i), 0.0f);
    fft.perform (a.data(), b.data(), false);
    for (auto& v : b)
        v = C (std::log (juce::jmax (1.0e-7f, std::abs (v))), 0.0f);
    fft.perform (b.data(), a.data(), true);   // o cepstro real (o inverso do JUCE já divide por N)
    for (int i = 1; i < tamanho / 2; ++i)
        a[(size_t) i] *= 2.0f;
    for (int i = tamanho / 2 + 1; i < tamanho; ++i)
        a[(size_t) i] = C (0.0f, 0.0f);
    fft.perform (a.data(), b.data(), false);
    for (auto& v : b)
        v = std::exp (v);
    fft.perform (b.data(), a.data(), true);
    juce::AudioBuffer<float> out (1, n);
    for (int i = 0; i < n; ++i)
        out.setSample (0, i, a[(size_t) i].real());
    return out;
}

void BactoneProcessor::setIrFaseMinima (bool on)
{
    if (on == getIrFaseMinima())
        return;
    params.state.setProperty ("irFaseMinima", on, nullptr);
    renovaProntos();
    for (int a = 0; a < numAmps; ++a)
        if (const juce::File f (params.state.getProperty (irProperty (a)).toString()); irLoaded[(size_t) a] && f.existsAsFile())
        {
            loadImpulseResponse (a, f);
            if (const auto b = getSegundaIrFile (a); b.existsAsFile())
                loadSegundaIr (a, b);
        }
}

bool BactoneProcessor::getIrFaseMinima() const
{
    return (bool) params.state.getProperty ("irFaseMinima", false);
}

void BactoneProcessor::apanhaIrs()
{
    // (v1.23) O botão «Microfones» rodou: a mistura refaz-se na thread das mensagens (a rodar, ~20 vezes por segundo).
    if (misturaEspera > 0)
        --misturaEspera;
    else if (haSegundaIr.load() && std::abs (rawParam ("cab_mix")->load() * 0.01f - misturaFeita.load()) > 0.0005f)
    {
        misturaEspera = juce::jmax (1, (int) (0.05 * currentSampleRate / juce::jmax (1, getBlockSize())));
        triggerAsyncUpdate();
    }
    for (int a = 0; a < numAmps; ++a)
    {
        auto& c = irCanais[(size_t) a];
        if (c.porDevolver != nullptr && c.devolvida.load (std::memory_order_acquire) == nullptr)
            c.devolvida.store (std::exchange (c.porDevolver, nullptr), std::memory_order_release);
        if (c.porDevolver != nullptr)
            continue;   // a anterior ainda não foi apagada: esta espera um bloco
        auto* troca = c.entrada.exchange (nullptr, std::memory_order_acq_rel);
        if (troca == nullptr)
            continue;
        convolutions[(size_t) a].loadImpulseResponse (std::move (troca->ir), troca->taxa, juce::dsp::Convolution::Stereo::no,
                                                      juce::dsp::Convolution::Trim::yes, juce::dsp::Convolution::Normalise::no);
        if (c.devolvida.load (std::memory_order_acquire) == nullptr)
            c.devolvida.store (troca, std::memory_order_release);
        else
            c.porDevolver = troca;
    }
}

void BactoneProcessor::apagaIrsUsadas()
{
    for (auto& c : irCanais)
        delete c.devolvida.exchange (nullptr, std::memory_order_acq_rel);
}

void BactoneProcessor::clearImpulseResponse (int amp)
{
    if (amp < 0 || amp >= numAmps)
        return;
    irLoaded[(size_t) amp] = false;
    params.state.removeProperty (irProperty (amp), nullptr);
}

juce::String BactoneProcessor::getImpulseResponseName (int amp) const
{
    return getImpulseResponseFile (amp).getFileNameWithoutExtension();
}

void BactoneProcessor::restoreExtrasFromState()
{
    leOrdemDoEstado();   // um preset antigo, sem ordem guardada, volta à de sempre
    leNaFilaDoEstado (false);

    // Os botões que vêm no estado são os do canal escolhido. Um estado antigo, sem botões
    // por canal, dá a todos os canais os mesmos botões.
    cancelPendingUpdate();
    knobAmp = juce::jlimit (0, numAmps - 1, (int) pAmp->load());
    for (int a = 0; a < numAmps; ++a)
        if (a == knobAmp || ! params.state.hasProperty (knobsProperty (a)))
            storeChannelKnobs (a);

    // Depois de carregar um estado ou preset: volta a carregar as IR e os modelos NAM,
    // se os ficheiros existirem neste PC. Até haver uma IR por canal havia uma só ("irPath"),
    // a de todos os canais: um estado antigo dá-a aos três.
    if (const auto antiga = params.state.getProperty ("irPath").toString(); antiga.isNotEmpty())
    {
        for (int amp = 0; amp < numAmps; ++amp)
            if (! params.state.hasProperty (irProperty (amp)))
                params.state.setProperty (irProperty (amp), antiga, nullptr);
        params.state.removeProperty ("irPath", nullptr);
    }
    for (int amp = 0; amp < numAmps; ++amp)
    {
        // (v1.23) O segundo microfone primeiro: a mistura faz-se com os dois.
        if (const auto b = getSegundaIrFile (amp); ! b.existsAsFile())
            clearSegundaIr (amp);
        else if (! (irBNoCanal[(size_t) amp] == pedidoDosProntos (false).ir (b)) && ! loadSegundaIr (amp, b))
            clearSegundaIr (amp);
        const juce::File ir (params.state.getProperty (irProperty (amp)).toString());
        if (ir.existsAsFile() && irLoaded[(size_t) amp].load() && irNoCanal[(size_t) amp] == pedidoDosProntos (false).ir (ir))
            continue;   // já é a que lá está: não se troca por ela mesma
        if (! ir.existsAsFile() || ! loadImpulseResponse (amp, ir))
            clearImpulseResponse (amp);
    }

    std::array<bool, numAmps> forcadas {};   // (carregar um modelo tira-as)
    for (int amp = 0; amp < numAmps; ++amp)
        forcadas[(size_t) amp] = (bool) params.state.getProperty (irForcadaProperty (amp), false);
    for (int amp = 0; amp < numAmps; ++amp)
    {
        const juce::File model (params.state.getProperty (namProperty (amp)).toString());
        juce::String error;
        if (! model.existsAsFile())
            clearNamModel (amp);
        else if (getNamModelFile (amp) != model)
            if (! loadNamModel (amp, model, error))
                clearNamModel (amp);
        poeIrForcada (amp, forcadas[(size_t) amp]);
    }
    // F5: a captura do Overdrive (se o ficheiro existir neste PC).
    {
        const juce::File captura (params.state.getProperty ("odCaptura").toString());
        juce::String erro;
        if (! captura.existsAsFile())
            clearCapturaOd();
        else if (getCapturaOdFile() != captura && ! loadCapturaOd (captura, erro))
            clearCapturaOd();
    }
    // (v1.19) As capturas do outboard, da mesma maneira.
    for (int u = 0; u < numOutboards; ++u)
    {
        const juce::File captura (params.state.getProperty (outboardProperty (u)).toString());
        juce::String erro;
        if (! captura.existsAsFile())
            clearOutboard (u);
        else if (getOutboardFile (u) != captura && ! loadOutboard (u, captura, erro))
            clearOutboard (u);
    }
    // O amp nativo e a coluna nativa acabaram (v0.60): um estado ou preset antigo que os trazia abre
    // sem eles (o canal fica com o seu modelo NAM e a sua IR).
    for (int amp = 0; amp < numAmps; ++amp)
        for (auto* antiga : { "nativo", "nativoVar", "coluna" })
            params.state.removeProperty (antiga + juce::String (amp), nullptr);
}

// --- Modelos NAM ---

bool BactoneProcessor::loadNamModel (int amp, const juce::File& file, juce::String& error)
{
    if (amp < 0 || amp >= numAmps)
        return false;

    // Ler e preparar o modelo pode demorar: faz-se aqui, antes do trinco. Os dos patches já estão prontos (v1.05).
    auto model = prontos.tira (pedidoDosProntos (false).nam (file, true));
    if (model == nullptr)
        model = NamModel::load (file, currentSampleRate, currentBlockSize, error, namQualidade.load(), namA2Lite.load(), namTetoAuto.load());
    if (model == nullptr)
        return false;

    // Um modelo sem nível de entrada: o nível típico da biblioteca, lido uma vez (a janela volta a
    // dá-lo sempre que lê a biblioteca).
    if (! std::isfinite (model->getInputLevel()) && ! nivelTipicoLido.exchange (true) && ! std::isfinite (namNivelTipico.load()))
        namNivelTipico = biblioteca::nivelTipico (biblioteca::modelosNam (namBibliotecaPasta));

    if (getNamModelFile (amp) != file)
        poeIrForcada (amp, false);   // outro modelo: a coluna volta a entrar só se ele precisar
    const juce::ScopedLock lock (namTrocaLock);
    storeNamInfo (amp, model.get());
    entregaModelo (amp, std::move (model));
    updateLatency();
    {
        const juce::ScopedLock filesLock (namFilesLock);
        if (namFiles[(size_t) amp] != file && namFiles[(size_t) amp] != juce::File())
            namAnteriores[(size_t) amp] = namFiles[(size_t) amp];
        namFiles[(size_t) amp] = file;
    }
    namCabinets[(size_t) amp] = (int) biblioteca::cabineDe (file);
    params.state.setProperty (namProperty (amp), file.getFullPathName(), nullptr);
    ajustaAoPc();
    return true;
}

void BactoneProcessor::entregaModelo (int amp, std::unique_ptr<NamModel> model)
{
    apagaLixo();
    auto* troca = new NamTroca { std::move (model) };
    // Uma entrega que a thread de áudio ainda não levou nunca tocou: apaga-se já.
    delete namCanais[(size_t) amp].entrada.exchange (troca, std::memory_order_acq_rel);
}

void BactoneProcessor::apagaLixo()
{
    int start1, size1, start2, size2;
    namLixoFifo.prepareToRead (namLixoFifo.getNumReady(), start1, size1, start2, size2);
    for (int i = 0; i < size1; ++i)
        delete std::exchange (namLixo[(size_t) (start1 + i)], nullptr);
    for (int i = 0; i < size2; ++i)
        delete std::exchange (namLixo[(size_t) (start2 + i)], nullptr);
    namLixoFifo.finishedRead (size1 + size2);
}

bool BactoneProcessor::reformaTroca (NamTroca* troca)
{
    if (troca == nullptr)
        return true;
    int start1, size1, start2, size2;
    namLixoFifo.prepareToWrite (1, start1, size1, start2, size2);
    if (size1 + size2 == 0)
        return false;
    namLixo[(size_t) (size1 > 0 ? start1 : start2)] = troca;
    namLixoFifo.finishedWrite (1);
    return true;
}

void BactoneProcessor::apanhaModelos (int ativo, int saindo)
{
    for (int a = 0; a < numAmps; ++a)
    {
        auto& c = namCanais[(size_t) a];
        const bool toca = a == ativo || a == saindo;   // o que sai numa troca de canal ainda soa
        if (! toca)
            c.fade = 0;   // um canal que não toca não precisa de crossfade
        if (c.fade == 0 && c.saindo != nullptr && reformaTroca (c.saindo))
            c.saindo = nullptr;
        if (c.fade > 0 || c.saindo != nullptr)
            continue;   // ainda em crossfade (ou o lixo está cheio): a entrega seguinte espera

        auto* troca = c.entrada.exchange (nullptr, std::memory_order_acq_rel);
        if (troca == nullptr)
            continue;
        c.saindo = c.atual;
        c.atual = troca;
        if (toca && namJaTocou)
        {
            // O novo caminho fica com o outro atraso do canal, limpo; o que sai leva o seu.
            c.fade = namFadeLength;
            auto& atual = alinhamentoAtual[(size_t) a];
            atual ^= 1;
            auto& novo = alinhamentos[(size_t) a][(size_t) atual];
            std::fill (novo.buffer.begin(), novo.buffer.end(), 0.0f);
        }
        else if (reformaTroca (c.saindo))
        {
            c.saindo = nullptr;
        }
    }
}

biblioteca::Cabine BactoneProcessor::getNamCabinet (int amp) const
{
    if (amp < 0 || amp >= numAmps)
        return biblioteca::Cabine::desconhecida;
    return (biblioteca::Cabine) namCabinets[(size_t) amp].load();
}

void BactoneProcessor::poeIrForcada (int amp, bool sim)
{
    if (amp < 0 || amp >= numAmps)
        return;
    irForcada[(size_t) amp] = sim;
    if (sim)
        params.state.setProperty (irForcadaProperty (amp), true, nullptr);
    else
        params.state.removeProperty (irForcadaProperty (amp), nullptr);
}

void BactoneProcessor::refreshNamCabinets()
{
    for (int amp = 0; amp < numAmps; ++amp)
    {
        const auto file = getNamModelFile (amp);
        namCabinets[(size_t) amp] = file == juce::File() ? (int) biblioteca::Cabine::desconhecida
                                                         : (int) biblioteca::cabineDe (file);
    }
}

void BactoneProcessor::clearNamModel (int amp)
{
    if (amp < 0 || amp >= numAmps)
        return;

    const juce::ScopedLock lock (namTrocaLock);
    params.state.removeProperty (namProperty (amp), nullptr);
    if (getNamModelFile (amp) == juce::File())
        return;   // já está sem modelo: nada a entregar (nem crossfade do som direto para ele mesmo)
    entregaModelo (amp, nullptr);
    storeNamInfo (amp, nullptr);
    updateLatency();
    {
        const juce::ScopedLock filesLock (namFilesLock);
        namFiles[(size_t) amp] = juce::File();
    }
    namCabinets[(size_t) amp] = (int) biblioteca::Cabine::desconhecida;
}

// --- F5: a captura NAM do Overdrive ---

BactoneProcessor::CapturaPedal::~CapturaPedal()
{
    delete entrada.exchange (nullptr);
    delete atual;
    delete saindo;
    apagaLixo();
}

void BactoneProcessor::CapturaPedal::prepare (double sampleRate, int maxBlockSize)
{
    // Nunca ao mesmo tempo que o processBlock: o entregue entra já e o que saía apaga-se.
    apagaLixo();
    if (auto* t = entrada.exchange (nullptr, std::memory_order_acq_rel))
    {
        delete atual;
        atual = t;
    }
    delete saindo;
    saindo = nullptr;
    auto* m = atual != nullptr ? atual->m.get() : nullptr;
    if (m != nullptr)
        m->prepare (sampleRate, maxBlockSize);
    tem = m != nullptr;
    lat = m != nullptr ? m->getLatencySamples() : 0;
    latPedida = lat.load();
    velho.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    fadeLen = juce::jmax (1, juce::roundToInt (0.04 * sampleRate));
    fade = 0;
    tocou = false;
}

void BactoneProcessor::CapturaPedal::apagaLixo()
{
    int s1, n1, s2, n2;
    lixoFifo.prepareToRead (lixoFifo.getNumReady(), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i)
        delete std::exchange (lixo[(size_t) (s1 + i)], nullptr);
    for (int i = 0; i < n2; ++i)
        delete std::exchange (lixo[(size_t) (s2 + i)], nullptr);
    lixoFifo.finishedRead (n1 + n2);
}

bool BactoneProcessor::CapturaPedal::reforma (Troca* t)
{
    if (t == nullptr)
        return true;
    int s1, n1, s2, n2;
    lixoFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 + n2 == 0)
        return false;
    lixo[(size_t) (n1 > 0 ? s1 : s2)] = t;
    lixoFifo.finishedWrite (1);
    return true;
}

void BactoneProcessor::CapturaPedal::entrega (std::unique_ptr<NamModel> m)
{
    apagaLixo();
    latPedida = m != nullptr ? m->getLatencySamples() : 0;
    // Uma entrega que a thread de áudio ainda não levou nunca tocou: apaga-se já.
    delete entrada.exchange (new Troca { std::move (m) }, std::memory_order_acq_rel);
}

void BactoneProcessor::CapturaPedal::apanha()
{
    if (fade == 0 && saindo != nullptr && reforma (saindo))
        saindo = nullptr;
    if (fade > 0 || saindo != nullptr)
        return;   // ainda em crossfade (ou o lixo está cheio): a entrega espera
    auto* t = entrada.exchange (nullptr, std::memory_order_acq_rel);
    if (t == nullptr)
        return;
    saindo = atual;
    atual = t;
    // Só há crossfade entre dois modelos (tirar ou pôr o primeiro é a troca simples do pedal).
    const bool doisModelos = saindo != nullptr && saindo->m != nullptr && atual->m != nullptr;
    if (doisModelos && tocou)
        fade = fadeLen;
    else if (reforma (saindo))
        saindo = nullptr;
    tem.store (atual->m != nullptr, std::memory_order_relaxed);
    lat.store (atual->m != nullptr ? atual->m->getLatencySamples() : 0, std::memory_order_relaxed);
}

void BactoneProcessor::CapturaPedal::processa (float* x, int n)
{
    tocou = true;
    if (atual == nullptr || atual->m == nullptr)
        return;
    n = juce::jmin (n, (int) velho.size());
    const bool emFade = fade > 0 && saindo != nullptr && saindo->m != nullptr;
    if (emFade)
        std::copy (x, x + n, velho.data());
    atual->m->process (x, n);
    if (! emFade)
        return;
    saindo->m->process (velho.data(), n);
    for (int i = 0; i < n && fade > 0; ++i, --fade)
    {
        const float a = (float) fade / (float) fadeLen;   // de 1 (só o antigo) a 0
        x[i] = velho[(size_t) i] * a + x[i] * (1.0f - a);
    }
}

bool BactoneProcessor::loadCapturaOd (const juce::File& file, juce::String& error)
{
    // Lê e prepara fora do trinco; à taxa do programa e sem sobreamostragem (um pedal corta pouco).
    // Num A2 toca o Full ou o Lite, como nos canais (v1.02).
    const bool lite = namA2Lite.load();
    auto model = prontos.tira (pedidoDosProntos (false).nam (file, false));
    if (model == nullptr)
        model = NamModel::load (file, currentSampleRate, currentBlockSize, error, 1, lite, 1, false);
    if (model == nullptr)
        return false;
    biblioteca::Modelo info;
    juce::String erroInfo;
    const bool a2 = biblioteca::leNam (file, info, erroInfo) && info.a2;
    const juce::ScopedLock lock (capturaLock);
    capturaNivel = model->getInputLevel();
    capturaA2 = a2;
    capturaLite = lite;
    capturaCusto = model->getCusto() * (a2 && lite ? NamModel::fullSobreLite : 1.0);
    capturaOd.entrega (std::move (model));
    capturaOdFile = file;
    params.state.setProperty ("odCaptura", file.getFullPathName(), nullptr);
    pedalLatency = latenciaPedais();
    updateLatency();
    ajustaAoPc();
    return true;
}

void BactoneProcessor::clearCapturaOd()
{
    const juce::ScopedLock lock (capturaLock);
    params.state.removeProperty ("odCaptura", nullptr);
    if (capturaOdFile == juce::File())
        return;
    capturaOd.entrega (nullptr);
    capturaOdFile = juce::File();
    capturaA2 = false;
    capturaCusto = 0.0;
    capturaNivel = std::numeric_limits<double>::quiet_NaN();
    pedalLatency = latenciaPedais();
    updateLatency();
}

juce::File BactoneProcessor::getCapturaOdFile() const
{
    const juce::ScopedLock lock (capturaLock);
    return capturaOdFile;
}

// (v1.19) O outboard: como a captura do pedal NAM (à taxa do programa, sem sobreamostragem; num A2, o Full ou o Lite dos canais).
bool BactoneProcessor::loadOutboard (int unidade, const juce::File& file, juce::String& error)
{
    if (unidade < 0 || unidade >= numOutboards)
        return false;
    const bool lite = namA2Lite.load();
    auto model = prontos.tira (pedidoDosProntos (false).nam (file, false));
    if (model == nullptr)
        model = NamModel::load (file, currentSampleRate, currentBlockSize, error, 1, lite, 1, false);
    if (model == nullptr)
        return false;
    biblioteca::Modelo info;
    juce::String erroInfo;
    const bool a2 = biblioteca::leNam (file, info, erroInfo) && info.a2;
    auto& o = outboards[(size_t) unidade];
    const juce::ScopedLock lock (capturaLock);
    o.a2 = a2;
    o.lite = lite;
    o.custo = model->getCusto() * (a2 && lite ? NamModel::fullSobreLite : 1.0);
    o.captura.entrega (std::move (model));
    o.ficheiro = file;
    params.state.setProperty (outboardProperty (unidade), file.getFullPathName(), nullptr);
    pedalLatency = latenciaPedais();
    updateLatency();
    ajustaAoPc();
    return true;
}

void BactoneProcessor::clearOutboard (int unidade)
{
    if (unidade < 0 || unidade >= numOutboards)
        return;
    auto& o = outboards[(size_t) unidade];
    const juce::ScopedLock lock (capturaLock);
    params.state.removeProperty (outboardProperty (unidade), nullptr);
    if (o.ficheiro == juce::File())
        return;
    o.captura.entrega (nullptr);
    o.ficheiro = juce::File();
    o.a2 = false;
    o.custo = 0.0;
    pedalLatency = latenciaPedais();
    updateLatency();
}

juce::File BactoneProcessor::getOutboardFile (int unidade) const
{
    if (unidade < 0 || unidade >= numOutboards)
        return {};
    const juce::ScopedLock lock (capturaLock);
    return outboards[(size_t) unidade].ficheiro;
}

int BactoneProcessor::latenciaOutboards() const
{
    // (o atraso do modelo que lá está, ligado ou não, para o ligar não dar um salto: como no pedal NAM)
    int total = 0;
    for (const auto& o : outboards)
        total += juce::jlimit (0, fx::Overdrive::capturaAtrasoMax - 1, o.captura.latenciaPedida());
    return total;
}

void BactoneProcessor::Estabiliza::prepare (double sampleRate, int bloco)
{
    igual.prepare (sampleRate, 0.0f, 0.5f, 18.0f, 3.0f);
    entrou.assign ((size_t) bloco, 0.0f);
    entrouLado.assign ((size_t) bloco, 0.0f);
    passo = (float) (1.0 / (0.05 * sampleRate));
    mistura = 0.0f;
    conta = quer = false;
}

void BactoneProcessor::Estabiliza::antes (const float* d, int n, bool ligado, const float* lado)
{
    quer = ligado;
    if (ligado && ! conta)
        igual.reset();   // a ligar: sem restos de outra vez
    conta = (ligado || mistura > 0.0f) && n <= (int) entrou.size();
    if (conta)
    {
        std::copy (d, d + n, entrou.begin());
        comLado = lado != nullptr;
        if (comLado)
            std::copy (lado, lado + n, entrouLado.begin());
    }
    else
        mistura = 0.0f;
}

void BactoneProcessor::Estabiliza::depois (float* d, int n, float nivelDb, float* lado)
{
    if (! conta)
        return;
    const float semNivel = juce::Decibels::decibelsToGain (-nivelDb);
    for (int i = 0; i < n; ++i)
    {
        mistura = quer ? juce::jmin (1.0f, mistura + passo) : juce::jmax (0.0f, mistura - passo);
        if (comLado && lado != nullptr)
        {
            const float m = entrou[(size_t) i], l = entrouLado[(size_t) i];
            igual.ouve (m + l, (d[i] + lado[i]) * semNivel);
            igual.ouveDireita (m - l, (d[i] - lado[i]) * semNivel);
        }
        else
            igual.ouve (entrou[(size_t) i], d[i] * semNivel);
        const float g = 1.0f + mistura * (igual.ganho() - 1.0f);
        d[i] *= g;
        if (lado != nullptr)
            lado[i] *= g;
    }
}

void BactoneProcessor::processaOutboards (float* d, int numSamples)
{
    for (auto& o : outboards)
    {
        fx::Overdrive::Extras e;
        e.captura = &o.captura;
        const float mix = o.mix->load();
        e.mistura = (std::abs (mix - 100.0f) < 0.05f ? 100.0f : mix) * 0.01f;
        // O Drive empurra o aparelho (2,4 dB por ponto) e o Nível desce o mesmo: muda a cor, não o volume.
        const float drive = juce::jlimit (0.0f, 10.0f, o.drive->load());
        const float nivel = juce::jlimit (0.0f, 10.0f, o.level->load()) - (drive - 5.0f);
        const bool ligada = o.on->load() > 0.5f;
        // (v1.26) O Volume estável: a unidade fica ao volume do que lhe chega, com qualquer Drive; o Nível conta a partir daí.
        o.igual.antes (d, numSamples, ligada && o.estavel->load() > 0.5f && o.captura.temModelo());
        o.motor.process (d, numSamples, ligada, drive, 5.0f, nivel, fx::Overdrive::captura, 5.0f, 0, e);
        o.igual.depois (d, numSamples, 2.4f * (juce::jlimit (0.0f, 10.0f, o.level->load()) - 5.0f));
    }
}

float BactoneProcessor::capturaCalibracaoDb() const
{
    // Como nos amps: com a calibração ligada e o nível do modelo conhecido, o modelo recebe o que o
    // pedal verdadeiro recebia da guitarra.
    const double nivel = capturaNivel.load();
    if (! calibrationOn.load() || ! std::isfinite (nivel))
        return 0.0f;
    return (float) juce::jlimit (-30.0, 30.0, interfaceDbu.load() - nivel);
}

juce::String BactoneProcessor::getNamModelName (int amp) const
{
    return getNamModelFile (amp).getFileNameWithoutExtension();
}

juce::File BactoneProcessor::getPreviousNamModelFile (int amp) const
{
    if (amp < 0 || amp >= numAmps)
        return {};
    const juce::ScopedLock lock (namFilesLock);
    return namAnteriores[(size_t) amp];
}

juce::File BactoneProcessor::getNamModelFile (int amp) const
{
    // Do ficheiro guardado à parte, não do modelo: assim a janela não toca num modelo que outra
    // thread (setStateInformation, por exemplo) pode estar a trocar.
    if (amp < 0 || amp >= numAmps)
        return {};
    const juce::ScopedLock lock (namFilesLock);
    return namFiles[(size_t) amp];
}

juce::File BactoneProcessor::getImpulseResponseFile (int amp) const
{
    if (amp < 0 || amp >= numAmps || ! irLoaded[(size_t) amp])
        return {};
    return juce::File (params.state.getProperty (irProperty (amp)).toString());
}

double BactoneProcessor::getNamResampleRate (int amp) const
{
    return amp >= 0 && amp < numAmps ? namResampleRates[(size_t) amp].load() : 0.0;
}

void BactoneProcessor::storeNamInfo (int amp, const NamModel* model)
{
    namLatencies[(size_t) amp] = model != nullptr ? model->getLatencySamples() : 0;
    namResampleRates[(size_t) amp] = model != nullptr && model->isResampling() ? model->getModelSampleRate() : 0.0;
    namInputLevels[(size_t) amp] = model != nullptr ? model->getInputLevel() : std::numeric_limits<double>::quiet_NaN();
    namFases[(size_t) amp] = model != nullptr ? model->getOversampling() : 1;
    namDistorcoes[(size_t) amp] = model != nullptr ? model->getDistorcao() : 0.0;
    corpoDoNam[(size_t) amp] = model != nullptr ? model->getCorpoDb() : 0.0f;
    namTem[(size_t) amp] = model != nullptr;
    const bool comLite = namA2Lite.load();
    bool a2 = false;
    if (model != nullptr)
    {
        biblioteca::Modelo info;
        juce::String erro;
        a2 = biblioteca::leNam (model->getFile(), info, erro) && info.a2;
    }
    namA2s[(size_t) amp] = a2;
    namCustos[(size_t) amp] = model != nullptr ? model->getCusto() * (a2 && comLite ? NamModel::fullSobreLite : 1.0) : 0.0;
}

int BactoneProcessor::getNamOversampling (int amp) const
{
    return amp >= 0 && amp < numAmps ? juce::jmax (1, namFases[(size_t) amp].load()) : 1;
}

// --- Qualidade dos modelos NAM ---

juce::File BactoneProcessor::defaultNamQualityFile()
{
    return pastaUtilizador().getChildFile ("Qualidade dos modelos.xml");
}

void BactoneProcessor::setNamQualityFile (const juce::File& file)
{
    namQualityFile = file;
    namQualidade = 0;
    namA2Modo = 0;
    if (auto xml = juce::XmlDocument::parse (file); xml != nullptr && xml->hasTagName ("QualidadeModelos"))
    {
        const int f = xml->getIntAttribute ("fator", 0);
        namQualidade = f >= 4 ? 4 : f >= 2 ? 2 : f >= 1 ? 1 : 0;
        const auto a2 = xml->getStringAttribute ("a2");
        namA2Modo = a2 == "lite" ? 2 : a2 == "full" ? 1 : 0;
        synthLeveAuto = juce::jlimit (0, 2, xml->getIntAttribute ("synthLeve", 0));
    }
    namTetoAuto = 4;
    cargaAltaSegundos = 0;
    namA2Lite = namA2Modo.load() == 2;
    // O que o automático aprendeu neste PC (v1.03): com duas sessões a não chegar, começa-se logo aí,
    // em vez de voltar a falhar o som uns segundos em cada arranque. Uma só pode ter sido um acaso
    // (outro programa a trabalhar): recomeça-se do topo.
    aprendidoSessoes = 0;
    aprendidoNesta = false;
    if (auto xml = juce::XmlDocument::parse (file); xml != nullptr && xml->hasTagName ("QualidadeModelos"))
        if (xml->getIntAttribute ("aprendidoMotor", 1) == versaoDoMotorNam)   // aprendido com outro motor: não serve
            aprendidoSessoes = juce::jlimit (0, 2, xml->getIntAttribute ("aprendidoSessoes", 0));
    if (aprendidoSessoes >= 2)
        if (auto xml = juce::XmlDocument::parse (file))
        {
            const int teto = xml->getIntAttribute ("aprendidoTeto", 4);
            namTetoAuto = teto >= 4 ? 4 : teto >= 2 ? 2 : 1;
            if (namA2Modo.load() == 0)
                namA2Lite = xml->getBoolAttribute ("aprendidoLite", false);
        }
}

void BactoneProcessor::gravaQualidade()
{
    juce::XmlElement xml ("QualidadeModelos");
    xml.setAttribute ("fator", namQualidade.load());
    const int a2 = namA2Modo.load();
    xml.setAttribute ("a2", a2 == 2 ? "lite" : a2 == 1 ? "full" : "auto");
    if (aprendidoSessoes > 0)
    {
        xml.setAttribute ("aprendidoSessoes", aprendidoSessoes);
        xml.setAttribute ("aprendidoMotor", versaoDoMotorNam);
        xml.setAttribute ("aprendidoTeto", namTetoAuto.load());
        xml.setAttribute ("aprendidoLite", a2 == 0 && namA2Lite.load());
    }
    if (synthLeveAuto.load() > 0)
        xml.setAttribute ("synthLeve", synthLeveAuto.load());
    namQualityFile.getParentDirectory().createDirectory();
    xml.writeTo (namQualityFile);
}

void BactoneProcessor::setNamQuality (int fator)
{
    fator = fator >= 4 ? 4 : fator >= 2 ? 2 : fator >= 1 ? 1 : 0;
    const bool mudou = fator != namQualidade.exchange (fator);
    if (fator == 0)
    {
        namTetoAuto = 4;   // escolher o automático outra vez recomeça do topo (e esquece o aprendido)
        aprendidoSessoes = 0;
        aprendidoNesta = false;
    }
    gravaQualidade();
    if (mudou || fator == 0)
        recarregaModelos();
}

void BactoneProcessor::setNamA2Lite (bool lite)
{
    setNamA2Modo (lite ? 2 : 1);
}

void BactoneProcessor::setNamA2Modo (int modo)
{
    modo = juce::jlimit (0, 2, modo);
    namA2Modo = modo;
    const bool lite = modo == 2;   // o automático recomeça pelo Full (e esquece o aprendido)
    if (modo == 0)
    {
        aprendidoSessoes = 0;
        aprendidoNesta = false;
    }
    const bool mudou = lite != namA2Lite.exchange (lite);
    gravaQualidade();
    if (mudou)
        recarregaModelos();
}

bool BactoneProcessor::tocaA2() const
{
    bool a2 = false;
    for (int a = 0; a < numAmps; ++a)
        a2 = a2 || (namTem[(size_t) a].load() && namA2s[(size_t) a].load());
    // O pedal NAM também conta, se está a tocar (v1.02), e o outboard (v1.19).
    a2 = a2 || (rawParam ("nam_on")->load() > 0.5f && capturaCusto.load() > 0.0 && capturaA2.load());
    for (const auto& o : outboards)
        a2 = a2 || (o.on->load() > 0.5f && o.custo.load() > 0.0 && o.a2.load());
    return a2;
}

int BactoneProcessor::maisFasesPedidas() const
{
    int fases = 1;
    for (int a = 0; a < numAmps; ++a)
        if (namTem[(size_t) a].load() && namDistorcoes[(size_t) a].load() > 0.0)
            fases = juce::jmax (fases, namDistorcoes[(size_t) a].load() >= NamModel::distorcaoMuitoGanho ? 4 : 2);
    return fases;
}

bool BactoneProcessor::degrauAbaixo (int& teto, bool& lite) const
{
    const bool fasesAuto = namQualidade.load() == 0, a2Auto = namA2Modo.load() == 0;
    const int fases = juce::jmin (teto, maisFasesPedidas());
    if (fasesAuto && fases > 2)
        teto = 2;
    else if (a2Auto && ! lite && tocaA2())
        lite = true;
    else if (fasesAuto && fases > 1)
        teto = 1;
    else
        return false;
    return true;
}

bool BactoneProcessor::degrauAcima (int& teto, bool& lite) const
{
    const bool fasesAuto = namQualidade.load() == 0, a2Auto = namA2Modo.load() == 0;
    const int pedidas = maisFasesPedidas();
    if (fasesAuto && teto < 2 && pedidas > 1)
        teto = 2;
    else if (a2Auto && lite && tocaA2())
        lite = false;
    else if (fasesAuto && teto < 4 && pedidas > 2)
        teto = 4;
    else
        return false;
    return true;
}

// As qualidades, da mais leve à melhor: a sobreamostragem e os A2 (1 = Full, 2 = Lite). O Lite a 2x tem menos aliasing do que o Full a 1x e gasta
// menos de metade (docs/dsp/12).
static constexpr int asQualidades[BactoneProcessor::numQualidades][2] { { 0, 0 }, { 1, 2 }, { 2, 2 }, { 2, 1 }, { 4, 1 } };

void BactoneProcessor::setQualidade (int qual)
{
    qual = juce::jlimit (0, numQualidades - 1, qual);
    const int fases = asQualidades[qual][0], a2 = asQualidades[qual][1];
    const bool lite = a2 == 2;
    const bool mudou = fases != namQualidade.exchange (fases), mudouLite = lite != namA2Lite.exchange (lite);
    namA2Modo = a2;
    if (qual == automatica)
    {
        namTetoAuto = 4;   // recomeça do topo, como ao escolher cada automático
        synthLeveAuto = 0;
        aprendidoSessoes = 0;
        aprendidoNesta = false;
    }
    gravaQualidade();
    if (mudou || mudouLite || qual == automatica)
        recarregaModelos();
}

int BactoneProcessor::getQualidade() const
{
    for (int q = 0; q < numQualidades; ++q)
        if (namQualidade.load() == asQualidades[q][0] && namA2Modo.load() == asQualidades[q][1])
            return q;
    return aMinha;
}

int BactoneProcessor::getSynthLeve() const
{
    if (poupanca.load())
        return 2;
    const int q = getQualidade();
    return q == baixa ? 2 : q == media ? 1 : q == alta || q == maxima ? 0 : synthLeveAuto.load();
}

bool BactoneProcessor::synthAdapta() const
{
    const int q = getQualidade();
    return ! poupanca.load() && (q == automatica || q == aMinha)
           && ((rawParam ("synth_on")->load() > 0.5f && rawParam ("synth_novo")->load() > 0.5f) || (pArpOn->load() > 0.5f && somDoArpejo() >= 0));
}

double BactoneProcessor::cargaDaQualidade (int qual) const
{
    if (qual <= automatica || qual >= numQualidades)
        return cargaPrevista (namTetoAuto.load(), namA2Lite.load());
    return cargaPrevista (4, asQualidades[qual][1] == 2, asQualidades[qual][0]);
}

double BactoneProcessor::cargaPrevista (int teto, bool lite, int fasesEscolhidas) const
{
    auto deUm = [lite] (double custo, bool a2) { return a2 && lite ? custo / NamModel::fullSobreLite : custo; };
    // Só toca um canal de cada vez: conta o mais pesado.
    double amp = 0.0;
    for (int a = 0; a < numAmps; ++a)
        if (namTem[(size_t) a].load())
        {
            const double d = namDistorcoes[(size_t) a].load();
            const int fases = d <= 0.0 ? 1 : fasesEscolhidas > 0 ? fasesEscolhidas : juce::jmin (teto, d >= NamModel::distorcaoMuitoGanho ? 4 : 2);
            amp = juce::jmax (amp, fases * deUm (namCustos[(size_t) a].load(), namA2s[(size_t) a].load()));
        }
    double total = amp;
    if (rawParam ("nam_on")->load() > 0.5f)
        total += deUm (capturaCusto.load(), capturaA2.load());
    for (const auto& o : outboards)
        if (o.on->load() > 0.5f)
            total += deUm (o.custo.load(), o.a2.load());
    return total;
}

void BactoneProcessor::ajustaAoPc()
{
    if (aAjustar.exchange (true))
        return;   // a recarregar por causa de um ajuste
    int teto = namTetoAuto.load();
    bool lite = namA2Lite.load(), mudou = false;
    while (cargaPrevista (teto, lite) > cargaFolga && degrauAbaixo (teto, lite))
        mudou = true;
    if (mudou)
    {
        namTetoAuto = teto;
        namA2Lite = lite;
        recarregaModelos();
    }
    aAjustar = false;
}

void BactoneProcessor::timerCallback()
{
    // Nos testes o custo é inventado e o automático só anda quando se lhe pede.
    const int blocos = cargaBlocos.load();
    const bool toca = blocos != blocosVistos;
    blocosVistos = blocos;
    const float pico = picoDoAutomatico.exchange (0.0f);
    if (! toca || isNonRealtime() || NamModel::custoDeTeste.load() >= 0.0)
        return;
    ajustaAoPc();   // ligar o pedal NAM ou uma unidade do outboard também pesa
    const int estouros = cargaEstouros.load();
    const bool falhou = estouros > 0 && estouros != estourosVistos;   // (o prepareToPlay põe a conta a zero)
    estourosVistos = estouros;
    verificaCarga (cargaMedia.load(), pico < 0.003f, falhou);
}

bool BactoneProcessor::verificaCarga (float carga, bool calado, bool falhou)
{
    // Só mexe com um modelo a tocar e com algum automático ligado.
    int teto = namTetoAuto.load();
    bool lite = namA2Lite.load();
    // Acima de 100 % o som já está a falhar: conta a dobrar (desce em 2 s, não em 3).
    cargaAltaSegundos = carga > cargaAlta ? cargaAltaSegundos + (carga > 1.0f ? 2 : 1) : 0;
    falhasRecentes = ((falhasRecentes << 1) | (falhou ? 1u : 0u)) & 0x3ffu;   // os últimos dez segundos
    if (falhou)
        folgaSegundos = 0;
    if (cargaAltaSegundos >= 3 || juce::countNumberOfBits (falhasRecentes) >= falhasParaDescer)
    {
        cargaAltaSegundos = folgaSegundos = 0;
        falhasRecentes = 0;
        folgaSynth = 0;
        // Primeiro o Synth, que muda sem se dar por isso; depois os modelos; e só no fim o Synth no mínimo.
        const bool synth = synthAdapta();
        const int leve = synthLeveAuto.load();
        if (synth && leve == 0)
            synthLeveAuto = 1;
        else if (degrauAbaixo (teto, lite))
            ;
        else if (synth && leve == 1)
            synthLeveAuto = 2;
        else
            return false;
        if (subiuNesta)   // a subida não chegou a servir: a próxima espera mais
            esperaSubir = juce::jmin (1800, esperaSubir * 5);
        subiuNesta = false;
        namTetoAuto = teto;
        namA2Lite = lite;
        if (! aprendidoNesta)   // uma vez por sessão, desça quantos degraus descer
            aprendidoSessoes = juce::jmin (2, aprendidoSessoes + 1);
        aprendidoNesta = true;
        gravaQualidade();
        if (synthLeveAuto.load() == leve)
            recarregaModelos();
        return true;
    }

    // O Synth volta a subir com folga, mesmo a meio de uma nota: só as que começam a seguir é que mudam.
    folgaSynth = synthAdapta() && synthLeveAuto.load() > 0 && carga * 1.3f < cargaFolga && ! falhou ? folgaSynth + 1 : 0;
    if (folgaSynth >= esperaSubir)
    {
        folgaSynth = 0;
        subiuNesta = true;
        --synthLeveAuto;
        gravaQualidade();
        return false;
    }

    // Há folga para o degrau de cima? Pela carga medida (como se tudo fosse o modelo, o pior caso) e pelo custo dele.
    const int tetoAntes = teto;
    if (! degrauAcima (teto, lite))
    {
        folgaSegundos = 0;
        return false;
    }
    const float vezes = teto != tetoAntes ? 2.2f : (float) NamModel::fullSobreLite;
    folgaSegundos = carga * vezes < cargaFolga && cargaPrevista (teto, lite) < cargaFolga ? folgaSegundos + 1 : 0;
    if (folgaSegundos < esperaSubir || ! calado)
        return false;
    folgaSegundos = 0;
    subiuNesta = true;
    namTetoAuto = teto;
    namA2Lite = lite;
    int t = teto;
    bool l = lite;
    if (! degrauAcima (t, l))
        aprendidoSessoes = 0;   // outra vez no topo: o que se tinha aprendido já não serve
    gravaQualidade();
    recarregaModelos();
    return false;
}

double BactoneProcessor::getNamDistorcao (int amp) const
{
    return amp >= 0 && amp < numAmps ? namDistorcoes[(size_t) amp].load() : 0.0;
}

void BactoneProcessor::recarregaModelos()
{
    // Os modelos dos canais voltam a carregar com a qualidade nova (entram com o crossfade de sempre).
    renovaProntos();
    std::array<juce::File, numAmps> ficheiros;
    {
        const juce::ScopedLock filesLock (namFilesLock);
        for (int a = 0; a < numAmps; ++a)
            ficheiros[(size_t) a] = namFiles[(size_t) a];
    }
    for (int a = 0; a < numAmps; ++a)
        if (ficheiros[(size_t) a] != juce::File())
        {
            juce::String erro;
            loadNamModel (a, ficheiros[(size_t) a], erro);
        }
    // A captura do Overdrive só muda com o Full / Lite dos A2 (corre sempre sem sobreamostragem).
    if (const auto captura = getCapturaOdFile(); captura != juce::File() && capturaA2.load() && capturaLite.load() != namA2Lite.load())
    {
        juce::String erro;
        loadCapturaOd (captura, erro);
    }
    for (int u = 0; u < numOutboards; ++u)
        if (const auto captura = getOutboardFile (u); captura != juce::File() && outboards[(size_t) u].a2.load() && outboards[(size_t) u].lite.load() != namA2Lite.load())
        {
            juce::String erro;
            loadOutboard (u, captura, erro);
        }
}

// --- Calibração da entrada dos modelos NAM ---

juce::File BactoneProcessor::defaultCalibrationFile()
{
    return pastaUtilizador().getChildFile (juce::String::fromUTF8 ("Calibração da entrada.xml"));
}

void BactoneProcessor::setCalibrationFile (const juce::File& file)
{
    calibrationFile = file;
    calibrationOn = false;
    calibrationAsked = false;
    interfaceDbu = 12.0;
    loadCalibration();
}

void BactoneProcessor::loadCalibration()
{
    auto xml = juce::XmlDocument::parse (calibrationFile);
    if (xml == nullptr || ! xml->hasTagName ("CalibracaoEntrada"))
        return;
    const double dbu = xml->getDoubleAttribute ("placaDbu", 12.0);
    interfaceDbu = std::isfinite (dbu) ? juce::jlimit (-10.0, 30.0, dbu) : 12.0;
    calibrationOn = xml->getBoolAttribute ("ligada", false);
    calibrationAsked = true;   // o ficheiro só se escreve com uma escolha
}

bool BactoneProcessor::calibrationQuestionPending() const
{
    if (calibrationAsked.load())
        return false;
    for (int amp = 0; amp < numAmps; ++amp)
        if (std::isfinite (getNamInputLevel (amp)))
            return true;
    return false;
}

void BactoneProcessor::setInputCalibration (bool on, double dbu)
{
    calibrationOn = on;
    calibrationAsked = true;
    if (std::isfinite (dbu))
        interfaceDbu = juce::jlimit (-10.0, 30.0, dbu);

    juce::XmlElement xml ("CalibracaoEntrada");
    xml.setAttribute ("ligada", on);
    xml.setAttribute ("placaDbu", interfaceDbu.load());
    calibrationFile.getParentDirectory().createDirectory();
    xml.writeTo (calibrationFile);
}

double BactoneProcessor::getNamInputLevel (int amp) const
{
    return amp >= 0 && amp < numAmps ? namInputLevels[(size_t) amp].load() : std::numeric_limits<double>::quiet_NaN();
}

double BactoneProcessor::getNamCalibrationDb (int amp) const
{
    // A placa dá 0 dBFS com 'interfaceDbu'; a do modelo dava com 'level'. Para o modelo receber o
    // mesmo nível que o amp recebia da guitarra, soma-se a diferença (limitada, por segurança).
    double level = getNamInputLevel (amp);
    if (! std::isfinite (level) && namTemModelo (amp))
        level = namNivelTipico.load();
    if (! calibrationOn.load() || ! std::isfinite (level))
        return 0.0;
    return juce::jlimit (-30.0, 30.0, interfaceDbu.load() - level);
}

bool BactoneProcessor::namNivelEstimado (int amp) const
{
    return namTemModelo (amp) && ! std::isfinite (getNamInputLevel (amp)) && std::isfinite (namNivelTipico.load());
}

float BactoneProcessor::namDriveDb (int amp) const
{
    return knobToDb (pGain->load()) + (float) getNamCalibrationDb (amp);
}

void BactoneProcessor::setPoupanca (bool on)
{
    // Na thread das mensagens (a janela): a latência dos pedais muda com a Qualidade efetiva.
    if (poupanca.exchange (on) == on)
        return;
    pedalLatency = latenciaPedais();
    updateLatency();
}

void BactoneProcessor::updateLatency()
{
    int total = 0;   // a guitarra direta não tem latência
    for (int a = 0; a < numAmps; ++a)
        total = juce::jmax (total, latenciaDoCanal (a));
    totalLatency = total;
    // Mais a dos pedais com a Qualidade Alta ou Máxima (estão antes do amp: somam-se).
    total += pedalLatency.load();
    if (total != getLatencySamples())
        setLatencySamples (total);
}

void BactoneProcessor::alignAmpPath (Alinhamento& a, float* data, int numSamples, int pathLatency)
{
    if (a.buffer.empty())
        return;
    const int mask = (int) a.buffer.size() - 1;
    const int delay = juce::jlimit (0, mask, totalLatency.load() - pathLatency);
    for (int i = 0; i < numSamples; ++i)
    {
        a.buffer[(size_t) a.write] = data[i];
        data[i] = a.buffer[(size_t) ((a.write - delay) & mask)];
        a.write = (a.write + 1) & mask;
    }
}

int BactoneProcessor::latenciaDoCanal (int amp) const
{
    // A da reamostragem do modelo NAM do canal.
    return namLatencies[(size_t) amp].load();
}

void BactoneProcessor::processaCabine (int canal, bool usouModelo, float* d, int n, float* lado)
{
    // A IR do canal: só com um modelo a soar, a cabine ligada, uma IR no canal e o modelo sem cabine.
    // (v0.96) Com «lado», o lado estéreo passa pela mesma coluna (2.º canal da Convolution).
    // (v1.03) Ligar, desligar, pôr ou tirar a coluna a tocar: entra e sai em 20 ms.
    const float alvo = usouModelo && pCab->load() > 0.5f && irLoaded[(size_t) canal] && ! cabinetSkipped (canal) ? 1.0f : 0.0f;
    auto& mistura = cabineMix[(size_t) canal];
    if (mistura < 0.0f)
        mistura = alvo;
    if (mistura <= 0.0f && alvo <= 0.0f)
        return;
    const bool rampa = mistura != alvo && n <= cabineSeca.getNumSamples();
    if (mistura <= 0.0f)
        convolutions[(size_t) canal].reset();   // sem restos de quando tocou antes
    if (rampa)
    {
        cabineSeca.copyFrom (0, 0, d, n);
        if (lado != nullptr)
            cabineSeca.copyFrom (1, 0, lado, n);
    }
    float* canais[] { d, lado };
    juce::dsp::AudioBlock<float> bloco (canais, lado != nullptr ? 2u : 1u, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> ctx (bloco);
    convolutions[(size_t) canal].process (ctx);
    if (! rampa)
    {
        mistura = alvo;
        return;
    }
    const float passo = (float) (1.0 / (0.02 * currentSampleRate));
    const auto* seco = cabineSeca.getReadPointer (0);
    const auto* secoLado = cabineSeca.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        mistura = alvo > mistura ? juce::jmin (alvo, mistura + passo) : juce::jmax (alvo, mistura - passo);
        d[i] = seco[i] + mistura * (d[i] - seco[i]);
        if (lado != nullptr)
            lado[i] = secoLado[i] + mistura * (lado[i] - secoLado[i]);
    }
}

// O Aperto (v0.79): passa-altos de 2.ª ordem (Butterworth) antes do modelo. Fica de fora até se
// ligar a primeira vez; desligado depois, desliza para 10 Hz (não se ouve) em vez de saltar.
void BactoneProcessor::processaAperto (float* x, int n, int amp)
{
    const float hz = pAperto->load();
    auto& f = apertoFiltro[(size_t) amp];
    auto& a = apertoAtual[(size_t) amp];
    if (hz < 1.0f && a <= 0.0f)
        return;
    using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
    const float alvo = hz < 1.0f ? 10.0f : hz;
    if (a <= 0.0f)
    {
        f.reset();
        f.poe (fx::BiquadSuave::deJuce (Arr::makeHighPass (currentSampleRate, 10.0f, 0.7071f)));
        a = 10.0f;
    }
    if (alvo != a)
    {
        f.vaiPara (fx::BiquadSuave::deJuce (Arr::makeHighPass (currentSampleRate, alvo, 0.7071f)), juce::jmax (1, n));
        a = alvo;
    }
    for (int i = 0; i < n; ++i)
        x[i] = f.process (x[i]);
    f.fimDoBloco();
}

bool BactoneProcessor::processNam (float* d, int n, int amp)
{
    auto& c = namCanais[(size_t) amp];
    auto* novo = c.atual != nullptr ? c.atual->model.get() : nullptr;
    const bool emFade = c.fade > 0;
    auto* velho = emFade && c.saindo != nullptr ? c.saindo->model.get() : nullptr;
    n = juce::jmin (n, (int) namEntrada.size());

    // O caminho que sai começa pela guitarra tal como chega (o som direto, se não tinha modelo).
    if (emFade)
        std::copy (d, d + n, namSaindo.data());

    // Com um modelo NAM, o Gain é o nível que entra no modelo: -12 a +12 dB (5 = 0 dB), mais a
    // calibração da entrada, se estiver ligada e o modelo disser o nível com que foi captado.
    // Os dois modelos de um crossfade recebem a mesma entrada.
    if (novo != nullptr || velho != nullptr)
    {
        auto& drive = namDrives[(size_t) amp];
        drive.setTargetValue (dbGain (namDriveDb (amp)));
        for (int i = 0; i < n; ++i)
            namEntrada[(size_t) i] = d[i] * drive.getNextValue();
        processaAperto (namEntrada.data(), n, amp);
    }

    if (novo != nullptr)
    {
        std::copy (namEntrada.data(), namEntrada.data() + n, d);
        novo->process (d, n);
    }
    const int atual = alinhamentoAtual[(size_t) amp];
    alignAmpPath (alinhamentos[(size_t) amp][(size_t) atual], d, n, novo != nullptr ? novo->getLatencySamples() : 0);

    if (emFade)
    {
        float* s = namSaindo.data();
        if (velho != nullptr)
        {
            std::copy (namEntrada.data(), namEntrada.data() + n, s);
            velho->process (s, n);
        }
        alignAmpPath (alinhamentos[(size_t) amp][(size_t) (atual ^ 1)], s, n, velho != nullptr ? velho->getLatencySamples() : 0);

        // Cosseno levantado: a soma dos dois ganhos é sempre 1 e começa e acaba sem esquina.
        for (int i = 0; i < n; ++i)
        {
            if (c.fade > 0)
            {
                const float t = 1.0f - (float) c.fade / (float) namFadeLength;
                const float gNovo = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
                d[i] = gNovo * d[i] + (1.0f - gNovo) * s[i];
                --c.fade;
            }
        }
    }
    return novo != nullptr || velho != nullptr;
}

// --- MIDI ---

void BactoneProcessor::setParam (const char* id, float realValue)
{
    if (auto* p = params.getParameter (id); p != nullptr && std::isfinite (realValue))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

void BactoneProcessor::toggleParam (const char* id)
{
    if (auto* p = params.getParameter (id))
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
}

void BactoneProcessor::applyMidiNote (int note, int sampleOffset)
{
    // v0.80: os pads de origem são ligações MIDI como as outras (semeiaMidiDeOrigem); fica aqui só o Tap
    // do arpejador, que não é um parâmetro, e o Fuzz enquanto não está disponível.
    using namespace MidiMap;
    if (applyLearnedMidi (true, note, 127))
        return;
    if (note == padTap)
        arpeggiator.tap (sampleOffset);
    else if (note == padFuzz && fuzzDisponivel)
        toggleParam ("fuzz_on");
}

void BactoneProcessor::applyMidiCC (int cc, int value)
{
    // v0.80: os CC de origem passaram a ligações MIDI (semeiaMidiDeOrigem), que se veem e mudam na página
    // dos controladores. Um CC sem ligação não faz nada.
    applyLearnedMidi (false, cc, value);
}

// --- MIDI aprendido ---

juce::File BactoneProcessor::defaultMidiLearnFile()
{
    return pastaUtilizador().getChildFile ("MIDI aprendido.xml");
}

int BactoneProcessor::paramIndex (const juce::String& id) const
{
    const auto& all = getParameters();
    for (int i = 0; i < all.size(); ++i)
        if (auto* p = dynamic_cast<const juce::HostedAudioProcessorParameter*> (all[i]); p != nullptr && p->getParameterID() == id)
            return i;
    return -1;
}

juce::String BactoneProcessor::paramIdAt (int index) const
{
    const auto& all = getParameters();
    if (index >= 0 && index < all.size())
        if (auto* p = dynamic_cast<const juce::HostedAudioProcessorParameter*> (all[index]))
            return p->getParameterID();
    return {};
}

void BactoneProcessor::startMidiLearn (const juce::String& paramId, bool juntar)
{
    learnJuntar = juntar;
    learnTarget = paramIndex (paramId);
}

juce::String BactoneProcessor::nomeDoModoMidi (int modo)
{
    switch (modo)
    {
        case midiAlterna:    return lingua::T ("Alterna");
        case midiMomentaneo: return lingua::T ("Enquanto carrega");
        case midiLiga:       return lingua::T ("Só liga");
        case midiDesliga:    return lingua::T ("Só desliga");
        case midiSeguinte:   return lingua::T ("Seguinte");
        case midiAnterior:   return lingua::T ("Anterior");
        default:             return lingua::T ("Automático");
    }
}

std::vector<BactoneProcessor::LigacaoMidi> BactoneProcessor::ligacoesDe (const juce::String& paramId) const
{
    std::vector<LigacaoMidi> out;
    const int index = paramIndex (paramId);
    if (index < 0)
        return out;
    for (const bool nota : { false, true })
        for (int n = 0; n < 128; ++n)
            if ((nota ? learnedNote : learnedCC)[(size_t) n].load() == index)
            {
                const auto& x = (nota ? extraNote : extraCC)[(size_t) n];
                out.push_back ({ nota, n, x.modo.load(), x.minimo.load(), x.maximo.load() });
            }
    return out;
}

void BactoneProcessor::setLigacaoMidi (const LigacaoMidi& l)
{
    if (l.numero < 0 || l.numero > 127 || (l.nota ? learnedNote : learnedCC)[(size_t) l.numero].load() < 0)
        return;
    auto& x = (l.nota ? extraNote : extraCC)[(size_t) l.numero];
    x.modo = juce::jlimit (0, numModosMidi - 1, l.modo);
    x.minimo = juce::jlimit (0.0f, 1.0f, l.minimo);
    x.maximo = juce::jlimit (0.0f, 1.0f, l.maximo);
    saveMidiLearn();
}

void BactoneProcessor::esqueceLigacaoMidi (bool nota, int numero)
{
    if (numero < 0 || numero > 127)
        return;
    (nota ? learnedNote : learnedCC)[(size_t) numero] = -1;
    saveMidiLearn();
}

void BactoneProcessor::semeiaMidiDeOrigem()
{
    // Os CC e os pads de sempre (MidiMap.h: MiniLab, pedaleira Chocolate, pedal de expressão), nos números
    // que ainda não têm ligação. O Feedback do delay ia até 90 % do botão de antes (agora até 110 %).
    using namespace MidiMap;
    struct Origem { bool nota; int numero; const char* id; int modo; float maxReal; };
    const Origem lista[] = {
        { false, ampPrev, "amp", midiAnterior, -1 }, { false, ampNext, "amp", midiSeguinte, -1 },
        { false, boostOn, "boost_on", midiLiga, -1 }, { false, boostOff, "boost_on", midiDesliga, -1 },
        { false, octaverOn, "oct_on", midiLiga, -1 }, { false, octaverOff, "oct_on", midiDesliga, -1 },
        { false, delayOn, "delay_on", midiLiga, -1 }, { false, delayOff, "delay_on", midiDesliga, -1 },
        { false, MidiMap::bass, "bass", midiAuto, -1 }, { false, MidiMap::mid, "mid", midiAuto, -1 },
        { false, MidiMap::treble, "treble", midiAuto, -1 }, { false, MidiMap::gain, "gain", midiAuto, -1 },
        { false, MidiMap::delayMix, "delay_mix", midiAuto, -1 }, { false, MidiMap::delayFb, "delay_fb", midiAuto, 90.0f },
        { false, MidiMap::octLevel, "oct_level", midiAuto, -1 }, { false, MidiMap::fuzzDrive, "fuzz_drive", midiAuto, -1 }, { false, MidiMap::octDry, "oct_dry", midiAuto, -1 },
        { false, expression, "expr", midiAuto, -1 },
        { true, padBoost, "boost_on", midiAlterna, -1 }, { true, padOctaver, "oct_on", midiAlterna, -1 },
        { true, padReverb, "reverb_on", midiAlterna, -1 }, { true, padDelay, "delay_on", midiAlterna, -1 },
        { true, padCompressor, "comp_on", midiAlterna, -1 }, { true, padLooper, "loop_btn", midiAuto, -1 },
    };
    for (const auto& o : lista)
    {
        auto& alvo = (o.nota ? learnedNote : learnedCC)[(size_t) o.numero];
        const int index = paramIndex (o.id);
        if (alvo.load() >= 0 || index < 0)
            continue;
        alvo = index;
        auto& x = (o.nota ? extraNote : extraCC)[(size_t) o.numero];
        x.modo = o.modo;
        x.minimo = 0.0f;
        x.maximo = 1.0f;
        if (o.maxReal >= 0.0f)
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (getParameters()[index]))
                x.maximo = r->convertTo0to1 (o.maxReal);
    }
}

void BactoneProcessor::reporMidiDeOrigem()
{
    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            target = -1;
    semeiaMidiDeOrigem();
    saveMidiLearn();
}

juce::String BactoneProcessor::getMidiLearnTarget() const
{
    return paramIdAt (learnTarget.load());
}

juce::StringArray BactoneProcessor::describeMidiFor (const juce::String& paramId) const
{
    juce::StringArray out;
    const int index = paramIndex (paramId);
    if (index < 0)
        return out;
    for (int n = 0; n < 128; ++n)
    {
        if (learnedCC[(size_t) n].load() == index)   out.add ("CC " + juce::String (n));
        if (learnedNote[(size_t) n].load() == index) out.add (lingua::T ("Nota {n}").replace ("{n}", juce::String (n)));
    }
    return out;
}

juce::String BactoneProcessor::ultimaMensagemMidi() const
{
    const int u = midiUltima.load();
    if (u < 0)
        return {};
    const int tipo = u >> 16, numero = (u >> 8) & 127, valor = u & 127;
    if (tipo == 0)
        return "CC " + juce::String (numero) + " = " + juce::String (valor);
    if (tipo == 1)
        return lingua::T ("Nota {n}").replace ("{n}", juce::String (numero));
    return "Program Change " + juce::String (numero);
}

bool BactoneProcessor::hasLearnedMidi() const
{
    for (int n = 0; n < 128; ++n)
        if (learnedCC[(size_t) n].load() >= 0 || learnedNote[(size_t) n].load() >= 0)
            return true;
    return false;
}

void BactoneProcessor::forgetMidiFor (const juce::String& paramId)
{
    const int index = paramIndex (paramId);
    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            if (index >= 0 && target.load() == index)
                target = -1;
    saveMidiLearn();
}

void BactoneProcessor::forgetAllMidi()
{
    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            target = -1;
    saveMidiLearn();   // (grava mesmo vazio: os de origem não voltam sozinhos)
}

void BactoneProcessor::setMidiLearnFile (const juce::File& file)
{
    midiLearnFile = file;
    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            target = -1;
    loadMidiLearn();
}

void BactoneProcessor::loadMidiLearn()
{
    // Sem ficheiro, ou com um de antes da v0.80 (sem «versao»), juntam-se os CC de origem, que antes
    // funcionavam sempre por baixo do MIDI aprendido.
    for (auto* extras : { &extraCC, &extraNote })
        for (auto& x : *extras)
        {
            x.modo = midiAuto;
            x.minimo = 0.0f;
            x.maximo = 1.0f;
        }
    auto xml = juce::XmlDocument::parse (midiLearnFile);
    const bool valido = xml != nullptr && xml->hasTagName ("MidiAprendido");
    if (valido)
        for (auto* e : xml->getChildIterator())
        {
            const int number = e->getIntAttribute ("numero", -1);
            const int index = paramIndex (e->getStringAttribute ("param"));
            if (number < 0 || number > 127 || index < 0)
                continue;   // um parâmetro que já não existe, ou um número inválido: ignora
            const bool nota = e->hasTagName ("nota");
            if (! nota && ! e->hasTagName ("cc"))
                continue;
            (nota ? learnedNote : learnedCC)[(size_t) number] = index;
            auto& x = (nota ? extraNote : extraCC)[(size_t) number];
            x.modo = juce::jlimit (0, numModosMidi - 1, e->getIntAttribute ("modo", midiAuto));
            x.minimo = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("min", 0.0));
            x.maximo = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("max", 1.0));
        }
    if (! valido || xml->getIntAttribute ("versao", 1) < 2)
        semeiaMidiDeOrigem();
}

bool BactoneProcessor::saveMidiLearn() const
{
    juce::XmlElement xml ("MidiAprendido");
    xml.setAttribute ("versao", 2);
    for (const bool nota : { false, true })
        for (int n = 0; n < 128; ++n)
            if (const auto id = paramIdAt ((nota ? learnedNote : learnedCC)[(size_t) n].load()); id.isNotEmpty())
            {
                const auto& x = (nota ? extraNote : extraCC)[(size_t) n];
                auto* e = xml.createNewChildElement (nota ? "nota" : "cc");
                e->setAttribute ("numero", n);
                e->setAttribute ("param", id);
                if (x.modo.load() != midiAuto)
                    e->setAttribute ("modo", x.modo.load());
                if (x.minimo.load() > 0.0f)
                    e->setAttribute ("min", (double) x.minimo.load());
                if (x.maximo.load() < 1.0f)
                    e->setAttribute ("max", (double) x.maximo.load());
            }
    return midiLearnFile.getParentDirectory().createDirectory() && xml.writeTo (midiLearnFile);
}

bool BactoneProcessor::applyLearnedMidi (bool isNote, int number, int value)
{
    if (number < 0 || number > 127)
        return false;
    const auto& all = getParameters();

    // A aprender: a primeira mensagem que serve fica ligada ao parâmetro escolhido.
    if (const int target = learnTarget.load(); target >= 0 && target < all.size())
    {
        // Uma nota só liga a interruptores e listas (um botão rotativo precisa de um CC).
        if (! isNote || all[target]->isDiscrete())
        {
            if (! learnJuntar)
                for (auto* table : { &learnedCC, &learnedNote })
                    for (auto& t : *table)
                        if (t.load() == target)
                            t = -1;
            (isNote ? learnedNote : learnedCC)[(size_t) number] = target;
            auto& x = (isNote ? extraNote : extraCC)[(size_t) number];
            x.modo = midiAuto;
            x.minimo = 0.0f;
            x.maximo = 1.0f;
            if (! isNote)
                lastCCValue[(size_t) number] = value;
            learnTarget = -1;
            learnDirty = true;
            triggerAsyncUpdate();   // grava o ficheiro na thread da interface
            return true;
        }
    }

    const int target = (isNote ? learnedNote : learnedCC)[(size_t) number].load();
    if (target < 0 || target >= all.size())
        return false;

    auto* p = all[target];
    if (target == indiceTap)
    {
        // (v1.10) O Tap num pedal: cada carregadela é uma batida (o largar não conta).
        const int last = isNote ? 0 : std::exchange (lastCCValue[(size_t) number], value);
        if (isNote || (value > 0 && (last == 0 || value == last)))
            arpeggiator.tap (0);
        return true;
    }
    for (int i = 0; i < numEfeitosATempo; ++i)
        if (target == indiceVelocidade[(size_t) i])
        {
            pendingLivre |= 1 << i;   // rodar a velocidade por MIDI também tira a divisão
            triggerAsyncUpdate();
        }
    if (target == indiceBotaoLooper)
    {
        // O botão do looper: carregar e largar (nota e note off, ou CC com valor e 0). Um CC que
        // manda sempre o mesmo valor conta cada mensagem como um toque.
        if (isNote)
            looperMidi (true);
        else
        {
            const int last = std::exchange (lastCCValue[(size_t) number], value);
            if (value > 0 && (last == 0 || value == last))
                looperMidi (true);
            else if (value == 0 && last > 0)
                looperMidi (false);
        }
        return true;
    }
    const bool isBool = dynamic_cast<juce::AudioParameterBool*> (p) != nullptr;
    const int steps = p->getNumSteps();
    const bool isChoice = ! isBool && dynamic_cast<juce::AudioParameterChoice*> (p) != nullptr;
    // As divisões andam pela ordem em que se veem (ver getOrdemSync), e não pela dos números guardados.
    const std::vector<int>* ordem = nullptr;
    for (int i = 0; i < numEfeitosATempo; ++i)
        if (target == indiceSincronia[(size_t) i])
            ordem = &getOrdemSync (efeitosATempo[i].sincronia);
    const auto lugar = [ordem] (int indice) { return ordem == nullptr ? indice : (int) (std::find (ordem->begin(), ordem->end(), indice) - ordem->begin()); };
    const auto indiceDe = [ordem] (int lugarNaLista) { return ordem == nullptr ? lugarNaLista : (*ordem)[(size_t) juce::jlimit (0, (int) ordem->size() - 1, lugarNaLista)]; };
    auto toggle = [p] { p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); };

    // O modo e os limites da ligação (v0.80). Os modos fixos funcionam com qualquer tipo de parâmetro:
    // num interruptor, o mínimo e o máximo são desligado e ligado.
    const auto& extra = (isNote ? extraNote : extraCC)[(size_t) number];
    const int modo = extra.modo.load();
    const float mn = extra.minimo.load(), mx = extra.maximo.load();
    auto define = [p] (float v) { p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); };
    auto passo = [&] (int dir)
    {
        // Seguinte / anterior: um degrau da lista (ou do interruptor), sem dar a volta, dentro dos limites.
        const int degraus = juce::jmax (2, steps);
        const int lo = juce::roundToInt (juce::jmin (mn, mx) * (float) (degraus - 1));
        const int hi = juce::roundToInt (juce::jmax (mn, mx) * (float) (degraus - 1));
        const int atual = lugar (juce::roundToInt (p->getValue() * (float) (degraus - 1)));
        define ((float) indiceDe (juce::jlimit (lo, hi, atual + dir)) / (float) (degraus - 1));
    };
    if (modo != midiAuto)
    {
        bool carregou = true, largou = false;
        if (! isNote)
        {
            const int last = std::exchange (lastCCValue[(size_t) number], value);
            carregou = value > 0 && (last == 0 || value == last);
            largou = value == 0 && last > 0;
        }
        switch (modo)
        {
            case midiAlterna:    if (carregou) define (p->getValue() > 0.5f * (mn + mx) ? mn : mx); break;
            case midiMomentaneo:
                if (carregou)    { define (mx); if (isNote) momentaneoNote[(size_t) number] = true; }
                else if (largou) define (mn);
                break;
            case midiLiga:       if (carregou) define (mx); break;
            case midiDesliga:    if (carregou) define (mn); break;
            case midiSeguinte:   if (carregou) passo (1); break;
            case midiAnterior:   if (carregou) passo (-1); break;
            default: break;
        }
        return true;
    }

    // As teclas "enquanto se segura" (as do Octaver): ligam ao carregar e voltam ao que estavam
    // ao largar (a nota a desligar, ou o botão a mandar 0).
    const bool held = isBool && isHeldKey (*p);
    auto press = [p] (int& previous) { previous = p->getValue() > 0.5f ? 1 : 0; p->setValueNotifyingHost (1.0f); };

    if (isNote)
    {
        if (held)
            press (heldNote[(size_t) number]);
        else if (isBool)
            toggle();
        else if (isChoice && steps > 1)
        {
            const int current = lugar (juce::roundToInt (p->getValue() * (float) (steps - 1)));
            p->setValueNotifyingHost ((float) indiceDe ((current + 1) % steps) / (float) (steps - 1));
        }
        return true;
    }

    const int last = lastCCValue[(size_t) number];
    lastCCValue[(size_t) number] = value;
    if (held)
    {
        if (value > 0 && last == 0)
            press (heldCC[(size_t) number]);
        else if (value == 0 && last > 0 && heldCC[(size_t) number] >= 0)
            p->setValueNotifyingHost ((float) std::exchange (heldCC[(size_t) number], -1));
    }
    else if (isBool)
    {
        // Botões que mandam 127 ao carregar e 0 ao largar, ou sempre o mesmo valor: cada
        // carregadela alterna. Um botão rotativo só alterna ao sair do zero.
        if (value > 0 && (last == 0 || value == last))
            toggle();
    }
    else
    {
        // Um botão rotativo, fader ou pedal: do mínimo ao máximo (o pedal de expressão pode ir ao contrário).
        float f = (float) value / 127.0f;
        if (target == indiceExpr && pExprInvert->load() > 0.5f)
            f = 1.0f - f;
        const float v = mn + (mx - mn) * f;
        if (isChoice && steps > 1)
            define ((float) indiceDe (juce::roundToInt (v * (float) (steps - 1))) / (float) (steps - 1));
        else
            define (v);
    }
    return true;
}

bool BactoneProcessor::isHeldKey (const juce::AudioProcessorParameter& p) const
{
    const auto* withId = dynamic_cast<const juce::AudioProcessorParameterWithID*> (&p);
    if (withId == nullptr)
        return false;
    const auto& id = withId->paramID;
    // O corte e as duas oitavas (v0.50: as teclas são sempre de segurar; o Trinco saiu).
    return id == "oct_cut_on" || id == "oct_on" || id == "oct_up_on";
}

void BactoneProcessor::releaseLearnedNote (int number)
{
    if (number < 0 || number > 127)
        return;
    const int previous = std::exchange (heldNote[(size_t) number], -1);
    const int target = learnedNote[(size_t) number].load();
    if (std::exchange (momentaneoNote[(size_t) number], false) && target >= 0 && target < getParameters().size())
    {
        getParameters()[target]->setValueNotifyingHost (extraNote[(size_t) number].minimo.load());   // modo momentâneo: largou
        return;
    }
    if (target >= 0 && target == indiceBotaoLooper)
    {
        looperMidi (false);
        return;
    }
    const auto& all = getParameters();
    if (previous >= 0 && target >= 0 && target < all.size())
        all[target]->setValueNotifyingHost ((float) previous);
}

bool BactoneProcessor::guardaLoop (const juce::File& ficheiro, juce::String& erro)
{
    juce::AudioBuffer<float> som;
    if (! looper.guarda (som))
    {
        erro = lingua::T (juce::String::fromUTF8 ("Não há loop para guardar"));
        return false;
    }
    // Em vírgula flutuante: um loop com muitas camadas passa de 0 dB e não se corta.
    ficheiro.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (ficheiro);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> escritor (stream->openedOk() ? wav.createWriterFor (stream.get(), looper.getSampleRate(), 2, 32, {}, 0) : nullptr);
    if (escritor != nullptr)
        stream.release();   // agora é do escritor
    if (escritor == nullptr || ! escritor->writeFromAudioSampleBuffer (som, 0, som.getNumSamples()))
    {
        erro = lingua::T (juce::String::fromUTF8 ("Não deu para escrever o ficheiro"));
        return false;
    }
    return true;
}

bool BactoneProcessor::abreLoop (const juce::File& ficheiro, juce::String& erro)
{
    juce::AudioFormatManager formatos;
    formatos.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (ficheiro));
    if (leitor == nullptr || leitor->lengthInSamples <= 0 || leitor->sampleRate <= 0.0)
    {
        erro = lingua::T (juce::String::fromUTF8 ("Não deu para ler o ficheiro"));
        return false;
    }
    if ((double) leitor->lengthInSamples > 120.0 * leitor->sampleRate)
    {
        erro = lingua::T (juce::String::fromUTF8 ("O loop tem de ter até 2 minutos"));
        return false;
    }
    const int n = (int) leitor->lengthInSamples, canais = juce::jlimit (1, 2, (int) leitor->numChannels);
    juce::AudioBuffer<float> som (canais, n);
    leitor->read (&som, 0, n, 0, true, canais > 1);
    if (const double razao = leitor->sampleRate / looper.getSampleRate(); std::abs (razao - 1.0) > 1.0e-6)
    {
        // Outra taxa: passa para a da placa. O loop dá a volta, por isso o fim lê o princípio.
        const int novo = juce::roundToInt ((double) n / razao), margem = 300;   // (o filtro atrasa 100 amostras)
        juce::AudioBuffer<float> fonte (1, n + 2 * margem), certo (canais, novo);
        std::vector<float> tmp ((size_t) (novo + 4 * margem));
        for (int c = 0; c < canais; ++c)
        {
            for (int i = 0; i < n + 2 * margem; ++i)
                fonte.setSample (0, i, som.getSample (c, ((i - margem) % n + n) % n));
            juce::WindowedSincInterpolator interpolador;
            const int atraso = juce::roundToInt ((double) margem / razao + (double) juce::WindowedSincInterpolator::getBaseLatency() / razao);
            const int quantas = juce::jmin ((int) tmp.size(), (int) std::floor ((double) (n + 2 * margem) / razao) - 2);
            std::fill (tmp.begin(), tmp.end(), 0.0f);
            interpolador.process (razao, fonte.getReadPointer (0), tmp.data(), quantas);
            for (int i = 0; i < novo; ++i)
                certo.setSample (c, i, tmp[(size_t) juce::jmin (i + atraso, quantas - 1)]);
        }
        som = std::move (certo);
    }
    if (! looper.carrega (som))
    {
        erro = lingua::T (juce::String::fromUTF8 ("O ficheiro é curto demais para um loop"));
        return false;
    }
    return true;
}

void BactoneProcessor::looperMidi (bool carregou)
{
    // Sem o modo de um só botão: só o ciclo de sempre (gravar / tocar / sobrepor), ao carregar.
    if (pLoop1Btn->load() < 0.5f)
    {
        if (carregou)
            looper.press();
        return;
    }
    loop::aplica (looper, carregou ? botaoLooper.carregou (tempoEvento, looper.getState()) : botaoLooper.largou (tempoEvento));
}

// --- Botões por canal ---

void BactoneProcessor::storeChannelKnobs (int amp)
{
    if (amp < 0 || amp >= numAmps)
        return;
    juce::StringArray values;
    for (auto* id : channelKnobIds)
        values.add (juce::String (params.getRawParameterValue (id)->load(), 3));
    params.state.setProperty (knobsProperty (amp), values.joinIntoString (" "), nullptr);
}

void BactoneProcessor::recallChannelKnobs (int amp)
{
    const auto text = params.state.getProperty (knobsProperty (amp)).toString();
    juce::StringArray values;
    values.addTokens (text, " ", "");
    // Até ao amp interno sair havia 8 valores (Gain, Graves, Médios, Agudos, Presença,
    // Profundidade, Master e Bright; 7 sem o Bright, antes da v0.15). Desses ficam os cinco que
    // ainda existem; o Master era o sétimo.
    static constexpr std::array<int, 5> antigos { 0, 1, 2, 3, 6 };
    const bool formatoAntigo = values.size() >= 7;
    if (values.size() < (int) channelKnobIds.size())
        return;   // este canal ainda não tem botões guardados: ficam os atuais
    for (size_t i = 0; i < channelKnobIds.size(); ++i)
        setParam (channelKnobIds[i], values[formatoAntigo ? antigos[i] : (int) i].getFloatValue());
}

void BactoneProcessor::syncChannelKnobs()
{
    const int amp = juce::jlimit (0, numAmps - 1, (int) pAmp->load());
    if (amp == knobAmp)
        return;
    if (pPerChannel->load() > 0.5f)
    {
        storeChannelKnobs (knobAmp);
        recallChannelKnobs (amp);
    }
    knobAmp = amp;
}

void BactoneProcessor::parameterChanged (const juce::String& id, float newValue)
{
    // Pode vir da thread de áudio (MIDI): a troca dos botões e dos presets faz-se na thread da interface.
    if (id == "amp")
        triggerAsyncUpdate();
    else if (id == "combo")
    {
        comboPedido = newValue > 0.5f;
        comboMudou = true;
        triggerAsyncUpdate();
    }
    else if (id.startsWith ("patch_"))
    {
        if (newValue > 0.5f)
        {
            patchPedido = id.getTrailingIntValue() - 1;
            triggerAsyncUpdate();
        }
    }
    else if (id == "od_quality" || id == "fuzz_quality" || id == "od_stack")
    {
        // A Qualidade junta latência: diz-se ao anfitrião a nova (na thread das mensagens; da
        // thread de áudio, a automação, vai por mensagem).
        pedalLatency = latenciaPedais();
        if (juce::MessageManager::existsAndIsCurrentThread())
            updateLatency();
        else
        {
            latencyDirty = true;
            triggerAsyncUpdate();
        }
    }
}


bool BactoneProcessor::applyPendingProgramChange()
{
    // Program Change n (0 a 127): o preset n+1 da lista (por ordem alfabética, como na janela).
    const int program = pendingProgram.exchange (-1);
    if (program < 0)
        return false;
    const auto names = presets.getNames();
    return program < names.size() && presets.load (names[program]);
}

juce::StringArray BactoneProcessor::getCombo() const
{
    return juce::StringArray::fromTokens (params.state.getProperty ("combo").toString(), ",", {});
}

void BactoneProcessor::setNoCombo (const juce::String& id, bool dentro)
{
    auto l = getCombo();
    if (dentro)
        l.addIfNotAlreadyThere (id);
    else
        l.removeString (id);
    juce::StringArray ordenada;
    for (const auto& p : pedaisDasFilas())
        if (l.contains (p))
            ordenada.add (p);
    params.state.setProperty ("combo", ordenada.joinIntoString (","), nullptr);
}

void BactoneProcessor::aplicaPedidosDaInterface()
{
    // Um patch pedido pelo MIDI learn: chama-o e o botão volta a desligado (o próximo toque chama outra vez).
    if (const int lugar = patchPedido.exchange (-1); lugar >= 0)
    {
        if (auto* p = params.getParameter (paramDoPatch (lugar)))
            p->setValueNotifyingHost (0.0f);
        if (patchNome (lugar).isNotEmpty())
        {
            comboLigado = false;   // o patch traz o som todo: o que o COMBO tinha ligado fica como o patch diz
            comboGuardados.clear();
            loadPatch (lugar);
        }
    }
    if (comboMudou.exchange (false))
    {
        const bool quer = comboPedido.load();
        if (quer && ! comboLigado)
        {
            comboLigado = true;
            comboGuardados.clear();
            for (const auto& id : getCombo())
                if (const char* on = pedalOnParam (id))
                    if (auto* p = params.getParameter (on); p != nullptr && p->getValue() < 0.5f)
                    {
                        comboGuardados.add (id);
                        p->setValueNotifyingHost (1.0f);
                    }
        }
        else if (! quer && comboLigado)
        {
            comboLigado = false;
            for (const auto& id : comboGuardados)
                if (const char* on = pedalOnParam (id))
                    if (auto* p = params.getParameter (on))
                        p->setValueNotifyingHost (0.0f);
            comboGuardados.clear();
        }
    }
}

const std::vector<BactoneProcessor::ReceitaOd>& BactoneProcessor::receitasOd()
{
    // Os índices das listas: od_voice (fx::Overdrive::Voice), od_lows 0 Cheio / 2 Apertado, od_tonetype
    // (fx::Overdrive::TipoTom), od_supply 1 = 18 V, od_stack 1 = A → B. O resto fica no valor de origem.
    using OD = fx::Overdrive;
    static const std::vector<ReceitaOd> lista {
        { "Empurrar um amp com ganho", "Push a high-gain amp", { { "od_voice", OD::apertado }, { "od_drive", 0.5f }, { "od_level", 8.0f }, { "od_tone", 6.0f } } },
        { "Beira do corte", "Edge of breakup", { { "od_voice", OD::azul }, { "od_drive", 3.0f }, { "od_tone", 5.5f } } },
        { "Blues com palheta", "Pick-driven blues", { { "od_voice", OD::discreto }, { "od_drive", 4.5f }, { "od_tone", 5.0f } } },
        { "Crunch tipo amp", "Amp-like crunch", { { "od_voice", OD::aberto }, { "od_drive", 4.0f }, { "od_supply", 1.0f } } },
        { juce::String::fromUTF8 ("Clássico de sempre"), "Timeless classic", { { "od_voice", OD::classico }, { "od_drive", 5.0f }, { "od_tone", 5.5f } } },
        { "Subir sem mudar o timbre", "Boost without colour", { { "od_voice", OD::transparente }, { "od_drive", 2.0f }, { "od_level", 6.5f } } },
        { juce::String::fromUTF8 ("Estúdio, aberto"), "Open studio drive", { { "od_voice", OD::natural }, { "od_drive", 4.0f }, { "od_tone", 6.0f } } },
        { "Rock dos anos 70", "70s rock", { { "od_voice", OD::setenta }, { "od_drive", 6.0f }, { "od_tone", 5.0f } } },
        { "Grunge", "Grunge", { { "od_voice", OD::rato }, { "od_drive", 6.5f }, { "od_tone", 4.0f } } },
        { "Quase fuzz", "Almost fuzz", { { "od_voice", OD::rato }, { "od_drive", 10.0f }, { "od_tone", 3.0f }, { "od_lows", 0.0f } } },
        { juce::String::fromUTF8 ("Distorção clássica de pedal"), "Classic pedal distortion", { { "od_voice", OD::laranja }, { "od_drive", 6.0f }, { "od_tone", 5.0f } } },
        { "Amp numa caixa", "Amp in a box", { { "od_voice", OD::britanica }, { "od_drive", 6.0f }, { "od_mid", 6.5f }, { "od_mid_freq", 900.0f } } },
        { "Metal moderno", "Modern metal", { { "od_voice", OD::metal }, { "od_drive", 7.0f }, { "od_lows", 2.0f }, { "od_mid", 6.0f }, { "od_mid_freq", 900.0f } } },
        { "Serra sueca", "Swedish chainsaw", { { "od_voice", OD::metal }, { "od_drive", 10.0f }, { "od_tonetype", OD::tomGraveAgudo }, { "od_tone", 9.0f }, { "od_tonebass", 9.0f }, { "od_mid", 3.0f } } },
        { "Baixo com graves firmes", "Bass with firm lows", { { "od_voice", OD::aberto }, { "od_drive", 6.0f }, { "od_cleanlo", 150.0f } } },
        { "Dois andares para solos", "Two stages for leads", { { "od_voice", OD::azul }, { "od_drive", 4.0f }, { "od_stack", 1.0f }, { "od_voice2", OD::classico }, { "od_drive2", 5.0f }, { "od_solo", 1.0f }, { "od_solo_db", 4.0f } } },
    };
    return lista;
}

// (v1.23) Afinados com a guitarra de referência e a sintética, com os graves da guitarra lá. (v1.26) O volume destes sons muda 5 a 7 dB conforme
// se toca (medido com um riff abafado, acordes, notas soltas e um solo): ligam o Volume estável, e o Volume fica a meio. Com
// os valores de origem do pedal (só o passa-banda, sem som direto) os 80 a 200 Hz desciam 17 a 19 dB: era por isso que soava fino.
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsWah()
{
    auto som = [] (const char* nome, float tipo, float sentido, float controlo, float sens, float hz, float alcance, float q, float cor, float mistura, float ataque, float libertacao, float nivel)
    {
        return SomWah { juce::String::fromUTF8 (nome), { { "awah_type", tipo }, { "awah_dir", sentido }, { "awah_controlo", controlo }, { "awah_sens", sens }, { "awah_freq", hz },
                                                         { "awah_range", alcance }, { "awah_q", q }, { "awah_cor", cor }, { "awah_mix", mistura }, { "awah_attack", ataque },
                                                         { "awah_release", libertacao }, { "awah_level", nivel }, { "awah_estavel", 1.0f } } };
    };
    //                                        tipo  sent. contr. sens  base    alc.  Q     cor    mist.   ataque libert. nível
    static const std::vector<SomWah> lista { som ("Funk",         0.0f, 0.0f, 0.0f, 5.0f, 350.0f, 2.3f, 3.5f, 25.0f, 62.0f, 6.0f, 170.0f, 5.0f),
                                             som ("Quá-quá",      0.0f, 0.0f, 0.0f, 5.5f, 480.0f, 1.8f, 5.5f, 35.0f, 70.0f, 3.0f, 80.0f, 5.0f),
                                             som ("Gordo",        1.0f, 0.0f, 7.0f, 5.0f, 220.0f, 3.0f, 3.5f, 30.0f, 100.0f, 8.0f, 260.0f, 5.0f),
                                             som ("Ao contrário", 1.0f, 1.0f, 0.0f, 4.0f, 450.0f, 2.6f, 3.5f, 20.0f, 90.0f, 12.0f, 200.0f, 5.0f),
                                             som ("Fala",         3.0f, 0.0f, 0.0f, 5.0f, 350.0f, 2.5f, 5.0f, 20.0f, 75.0f, 10.0f, 220.0f, 5.0f),
                                             som ("Vaivém",       0.0f, 0.0f, 3.0f, 5.0f, 420.0f, 2.0f, 3.5f, 20.0f, 65.0f, 8.0f, 150.0f, 5.0f) };
    return lista;
}
void BactoneProcessor::aplicaSomWah (int indice)
{
    // Na thread das mensagens. Não liga nem desliga o pedal: dá para escolher antes de o ligar.
    if (indice < 0 || indice >= (int) sonsWah().size())
        return;
    for (const auto& [id, v] : sonsWah()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somWahAgora() const
{
    for (int i = 0; i < (int) sonsWah().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsWah()[(size_t) i].valores)
            if (const juce::String s (id); este && s != "awah_sens" && s != "awah_level" && s != "awah_estavel")   // (os sons da v1.23 a v1.25 não o traziam)
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
// (v1.23) Os sons prontos do EQ paramétrico, para depois do amp: põem os botões todos. O nível compensa o que cada um tira ou junta, menos
// no Solo, que é para sobressair.
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsEq()
{
    struct B { float hp, gHz, g, mHz, m, mQ, mDin, nHz, n, nQ, nDin, aHz, a, lp, inclina, nivel, c24; };
    auto som = [] (const char* nome, B b)
    {
        return SomWah { juce::String::fromUTF8 (nome), { { "peq_hp", b.hp }, { "peq_low_freq", b.gHz }, { "peq_low_gain", b.g }, { "peq_mid_freq", b.mHz }, { "peq_mid_gain", b.m }, { "peq_mid_q", b.mQ },
                                                         { "peq_mid_din", b.mDin }, { "peq_mid2_freq", b.nHz }, { "peq_mid2_gain", b.n }, { "peq_mid2_q", b.nQ }, { "peq_mid2_din", b.nDin },
                                                         { "peq_high_freq", b.aHz }, { "peq_high_gain", b.a }, { "peq_lp", b.lp }, { "peq_inclina", b.inclina }, { "peq_level", b.nivel }, { "peq_24db", b.c24 } } };
    };
    //                                              corte  graves       médios              din.   médios 2             din.   agudos        corte     incl. nível 24
    static const std::vector<SomWah> lista {
        som ("Plano",        { 20.0f, 100.0f, 0.0f,  800.0f, 0.0f, 1.0f,  0.0f, 2000.0f, 0.0f, 1.0f,  0.0f, 4000.0f, 0.0f, 20000.0f, 0.0f, 0.0f, 0.0f }),
        som ("Sem lama",     { 90.0f, 100.0f, 0.0f,  300.0f, -4.5f, 1.0f, 40.0f, 2500.0f, 1.5f, 0.8f, 0.0f, 4000.0f, 0.0f, 20000.0f, 0.0f, 0.6f, 0.0f }),
        som ("Sem aspereza", { 20.0f, 100.0f, 0.0f,  800.0f, 0.0f, 1.0f,  0.0f, 3200.0f, -7.0f, 1.4f, 70.0f, 6000.0f, -1.5f, 9000.0f, 0.0f, 0.4f, 0.0f }),
        som ("Solo",         { 90.0f, 100.0f, 0.0f,  900.0f, 5.0f, 0.8f,  0.0f, 2600.0f, 2.0f, 1.0f,  0.0f, 4000.0f, 0.0f, 10000.0f, 0.0f, 0.0f, 0.0f }),
        som ("Cavado",       { 60.0f, 110.0f, 3.0f,  600.0f, -6.0f, 0.8f, 0.0f, 2000.0f, 0.0f, 1.0f,  0.0f, 3500.0f, 2.5f, 20000.0f, 0.0f, 3.0f, 0.0f }),
        som ("Telefone",     { 400.0f, 100.0f, 0.0f, 1300.0f, 6.0f, 1.0f, 0.0f, 2000.0f, 0.0f, 1.0f,  0.0f, 4000.0f, 0.0f, 3000.0f, 0.0f, -2.0f, 1.0f }) };
    return lista;
}
void BactoneProcessor::aplicaSomEq (int indice)
{
    if (indice < 0 || indice >= (int) sonsEq().size())
        return;
    for (const auto& [id, v] : sonsEq()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somEqAgora() const
{
    for (int i = 0; i < (int) sonsEq().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsEq()[(size_t) i].valores)
            if (este && juce::String (id) != "peq_level")
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
// (v1.27) Os sons prontos dos pedais de movimento e do reverb. A sincronia fica livre: o TAP ou um toque nela põem-nos a tempo.
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsDoPedal (const juce::String& pedal)
{
    auto t = [] (const char* s) { return juce::String::fromUTF8 (s); };
    // O varrimento: 0 Moderno, 1 Clássico, 2 Vibrato, 3 sobe sem fim, 4 desce sem fim; os andares: 0 quatro, 1 seis, 2 oito, 3 doze.
    auto ph = [t] (const char* nome, float modo, float andares, float hz, float prof, float fb, float centro, float cor, float largura)
    {
        return SomWah { t (nome), { { "phaser_modo", modo }, { "phaser_andares", andares }, { "phaser_sync", 0.0f }, { "phaser_rate", hz }, { "phaser_depth", prof }, { "phaser_fb", fb },
                                    { "phaser_centro", centro }, { "phaser_cor", cor }, { "phaser_largura", largura }, { "phaser_estavel", 1.0f } } };
    };
    static const std::vector<SomWah> phaser { ph ("Anos 70",        1.0f, 0.0f, 0.45f, 80.0f, 20.0f, 600.0f, 60.0f, 30.0f),
                                              ph ("Lento e largo",  0.0f, 1.0f, 0.12f, 85.0f, 35.0f, 650.0f, 40.0f, 100.0f),
                                              ph ("Funk",           0.0f, 0.0f, 1.40f, 65.0f, 50.0f, 850.0f, 50.0f, 40.0f),
                                              ph ("Avião",          0.0f, 3.0f, 0.10f, 100.0f, 80.0f, 700.0f, 50.0f, 70.0f),
                                              ph ("Bolhas",         0.0f, 2.0f, 4.20f, 55.0f, 60.0f, 900.0f, 35.0f, 80.0f),
                                              ph ("Escada sem fim", 3.0f, 1.0f, 0.18f, 85.0f, 45.0f, 600.0f, 30.0f, 80.0f) };
    auto uv = [t] (const char* nome, float modo, float circuito, float hz, float prof, float cor, float largura)
    {
        return SomWah { t (nome), { { "univibe_mode", modo }, { "univibe_modelo", circuito }, { "univibe_sync", 0.0f }, { "univibe_rate", hz }, { "univibe_depth", prof }, { "univibe_cor", cor },
                                    { "univibe_largura", largura }, { "univibe_level", 5.0f }, { "univibe_estavel", 1.0f } } };
    };
    static const std::vector<SomWah> univibe { uv ("Psicadélico", 0.0f, 1.0f, 1.60f, 85.0f, 60.0f, 40.0f),
                                               uv ("Nevoeiro",    0.0f, 1.0f, 0.65f, 80.0f, 45.0f, 90.0f),
                                               uv ("Coração",     0.0f, 1.0f, 3.60f, 95.0f, 75.0f, 25.0f),
                                               uv ("Rotativo",    0.0f, 0.0f, 6.40f, 70.0f, 50.0f, 100.0f),
                                               uv ("Tremido",     1.0f, 1.0f, 5.20f, 60.0f, 40.0f, 0.0f),
                                               uv ("Seda",        0.0f, 0.0f, 0.95f, 50.0f, 20.0f, 100.0f) };
    // 0 Clássico, 1 Largo, 2 Analógico, 3 Ensemble.
    auto ch = [t] (const char* nome, float modo, float hz, float prof, float mistura, float cor, float corte)
    {
        return SomWah { t (nome), { { "chorus_modo", modo }, { "chorus_sync", 0.0f }, { "chorus_rate", hz }, { "chorus_depth", prof }, { "chorus_mix", mistura }, { "chorus_cor", cor }, { "chorus_lowcut", corte } } };
    };
    static const std::vector<SomWah> chorus { ch ("Limpo dos 80",   2.0f, 0.65f, 45.0f, 50.0f, 50.0f, 150.0f),
                                              ch ("Parede larga",   1.0f, 0.35f, 40.0f, 60.0f, 25.0f, 180.0f),
                                              ch ("Quase nada",     1.0f, 0.25f, 22.0f, 28.0f, 20.0f, 250.0f),
                                              ch ("Doze cordas",    1.0f, 1.10f, 18.0f, 70.0f, 0.0f, 300.0f),
                                              ch ("Conjunto",       3.0f, 0.60f, 55.0f, 65.0f, 40.0f, 120.0f),
                                              ch ("Debaixo de água", 2.0f, 2.80f, 85.0f, 80.0f, 65.0f, 80.0f) };
    auto tr = [t] (const char* nome, float onda, float modo, float hz, float prof, float simetria, float dinamica)
    {
        return SomWah { t (nome), { { "trem_wave", onda }, { "trem_modo", modo }, { "trem_sync", 0.0f }, { "trem_rate", hz }, { "trem_depth", prof }, { "trem_simetria", simetria }, { "trem_dinamica", dinamica } } };
    };
    // 0 Normal, 1 Panorâmico, 2 Harmónico, 3 Válvulas, 4 Fotocélula.
    static const std::vector<SomWah> tremolo { tr ("Amp antigo",   0.0f, 3.0f, 5.2f, 55.0f, 50.0f, 0.0f),
                                               tr ("Surf",         1.0f, 0.0f, 7.4f, 75.0f, 50.0f, 0.0f),
                                               tr ("Deserto",      0.0f, 4.0f, 2.6f, 80.0f, 55.0f, 0.0f),
                                               tr ("Metralhadora", 2.0f, 0.0f, 9.0f, 100.0f, 50.0f, 0.0f),
                                               tr ("Harmónico",    0.0f, 2.0f, 3.8f, 80.0f, 50.0f, 0.0f),
                                               tr ("Pingue-pongue", 1.0f, 1.0f, 3.0f, 85.0f, 50.0f, 0.0f),
                                               tr ("Respira",      0.0f, 0.0f, 4.4f, 70.0f, 45.0f, 70.0f) };
    // 0 Hall, 1 Sala, 2 Ambiente, 3 Mola, 4 Plate, 5 Shimmer, 6 Catedral, 7 Cortada.
    auto rv = [t] (const char* nome, float modo, float sala, float mistura, float antes, float tom, float duck, float mod, float graves)
    {
        return SomWah { t (nome), { { "reverb_mode", modo }, { "reverb_mode2", 0.0f }, { "reverb_size", sala }, { "reverb_mix", mistura }, { "reverb_predelay", antes }, { "reverb_tom", tom },
                                    { "reverb_duck", duck }, { "reverb_mod", mod }, { "reverb_graves", graves }, { "reverb_width", 100.0f }, { "reverb_hold", 0.0f } } };
    };
    static const std::vector<SomWah> reverb { rv ("Palco",      0.0f, 50.0f, 22.0f, 20.0f, 48.0f, 20.0f, 50.0f, 40.0f),
                                              rv ("Quarto",     1.0f, 32.0f, 20.0f,  0.0f, 50.0f,  0.0f, 30.0f, 45.0f),
                                              rv ("Praia",      3.0f, 55.0f, 34.0f,  0.0f, 58.0f,  0.0f, 40.0f, 40.0f),
                                              rv ("Placa",      4.0f, 55.0f, 26.0f, 25.0f, 60.0f, 15.0f, 45.0f, 40.0f),
                                              rv ("Céu",        5.0f, 80.0f, 38.0f, 30.0f, 50.0f, 35.0f, 65.0f, 35.0f),
                                              rv ("Pedra",      6.0f, 85.0f, 34.0f, 35.0f, 42.0f, 25.0f, 50.0f, 45.0f),
                                              rv ("Anos 80",    7.0f, 50.0f, 34.0f,  0.0f, 55.0f,  0.0f, 40.0f, 45.0f) };
    auto oc = [t] (const char* nome, float modo, float abaixo, float acima, float direto, float ataque, float desafina, float nudge)
    {
        return SomWah { t (nome), { { "oct_mode", modo }, { "oct_level", abaixo }, { "oct_up_mix", acima }, { "oct_dry", direto }, { "oct_ataque", ataque }, { "oct_detune", desafina }, { "oct_nudge", nudge } } };
    };
    static const std::vector<SomWah> octaver { oc ("Grave de sempre", 0.0f, 60.0f,  0.0f,  80.0f,   0.0f, 0.0f, 0.0f),
                                               oc ("Baixista",        1.0f, 100.0f, 0.0f,   0.0f,   0.0f, 0.0f, 1.5f),
                                               oc ("Doze cordas",     1.0f, 0.0f,  45.0f, 100.0f,   0.0f, 6.0f, 0.0f),
                                               oc ("Órgão",           1.0f, 60.0f, 60.0f,  35.0f, 110.0f, 8.0f, 0.0f),
                                               oc ("Violinos",        1.0f, 0.0f,  80.0f,  40.0f, 220.0f, 10.0f, 0.0f),
                                               oc ("Muralha",         0.0f, 75.0f, 40.0f,  90.0f,   0.0f, 5.0f, -2.0f) };
    static const std::vector<SomWah> nenhum;
    return pedal == "PHASER" ? phaser : pedal == "UNIVIBE" ? univibe : pedal == "CHORUS" ? chorus : pedal == "TREMOLO" ? tremolo : pedal == "REVERB" ? reverb : pedal == "OCTAVER" ? octaver : nenhum;
}
void BactoneProcessor::aplicaSomDoPedal (const juce::String& pedal, int indice)
{
    const auto& sons = sonsDoPedal (pedal);
    if (indice < 0 || indice >= (int) sons.size())
        return;
    for (const auto& [id, v] : sons[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somDoPedalAgora (const juce::String& pedal) const
{
    static const juce::StringArray deQuemToca { "phaser_estavel", "univibe_estavel", "univibe_level", "chorus_mix", "reverb_mix", "reverb_hold", "phaser_sync", "univibe_sync", "chorus_sync", "trem_sync" };
    const auto& sons = sonsDoPedal (pedal);
    for (int i = 0; i < (int) sons.size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sons[(size_t) i].valores)
            if (este && ! deQuemToca.contains (id))
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
bool BactoneProcessor::pedalDeOrigem (const juce::String& pedal) const
{
    const auto& sons = sonsDoPedal (pedal);
    if (sons.empty())
        return false;
    for (const auto& [id, v] : sons.front().valores)
        if (std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->getDefaultValue()) > 0.004f)
            return false;
    return true;
}
const char* BactoneProcessor::estavelDoPedal (const juce::String& pedal)
{
    return pedal == "PHASER" ? "phaser_estavel" : pedal == "UNIVIBE" ? "univibe_estavel" : nullptr;
}

// (v1.25) Os sons prontos do Arpeggiator: o padrão, o som e o desenho dos passos. O Tom, a Mistura, o Nível e a Posição são de quem toca.
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsArp()
{
    // Os passos: n nota, A acento, - ligada, . pausa.
    auto som = [] (const char* nome, float padrao, float divisao, float oitavas, const char* timbre, float tomDe, float duracao, float humano, const char* passos, float swing, float nivel)
    {
        static constexpr const char* ids[] { "arp_p1", "arp_p2", "arp_p3", "arp_p4", "arp_p5", "arp_p6", "arp_p7", "arp_p8",
                                             "arp_p9", "arp_p10", "arp_p11", "arp_p12", "arp_p13", "arp_p14", "arp_p15", "arp_p16" };
        const int qual = sonsPoliNomes.indexOf (juce::String::fromUTF8 (timbre));
        jassert (qual >= 0);
        SomWah s { juce::String::fromUTF8 (nome), { { "arp_pattern", padrao }, { "arp_division", divisao }, { "arp_oitavas", oitavas - 1.0f }, { "arp_som", (float) (qual + 1) }, { "arp_tone", tomDe },
                                                    { "arp_gate", duracao }, { "arp_humano", humano }, { "arp_swing", swing }, { "arp_eu_hits", 0.0f } } };
        const int n = (int) std::strlen (passos);
        s.valores.push_back ({ "arp_level", nivel });   // (todos ao mesmo volume)
        s.valores.push_back ({ "arp_attacks", 7.0f });  // (arrancam ao primeiro acorde, também num som guardado com «3 ataques»)
        s.valores.push_back ({ "arp_passos", (float) (n - 1) });
        for (int i = 0; i < n && i < 16; ++i)
            s.valores.push_back ({ ids[i], passos[i] == 'A' ? 1.0f : passos[i] == '-' ? 2.0f : passos[i] == '.' ? 3.0f : passos[i] == '2' ? 4.0f : 0.0f });
        return s;
    };
    using P = arp::Arpeggiator::Pattern;
    // (v1.27) Doze, com os sons do Synth. A divisão: 0 colcheias, 1 semicolcheias, 2 tercinas, 3 semínimas.
    //                                                 padrão                       div.  oit.  som                   tom   dur.    hum.   passos              swing  nível
    static const std::vector<SomWah> lista {
        som ("Cascata",         (float) (int) P::up,       1.0f, 2.0f, "Harpa",             7.0f,  90.0f, 15.0f, "AnnnAnnnAnnnAnnn",  0.0f, -10.0f),
        som ("Caixa de música", (float) (int) P::upDown,   0.0f, 2.0f, "Caixa de música",   6.0f, 100.0f, 20.0f, "AnnnAnnn",          0.0f, -10.0f),
        som ("Estrelas",        (float) (int) P::upDown,   1.0f, 3.0f, "Constelação",       6.0f,  60.0f, 10.0f, "A.nnA.n.A.nnA.n.",  0.0f, -10.0f),
        som ("Pulsar",          (float) (int) P::pedal,    1.0f, 1.0f, "Polissíntese",      6.0f,  45.0f,  0.0f, "AnnAnnAnAnnAnnAn",  0.0f, -10.0f),
        som ("Estádio",         (float) (int) P::up,       1.0f, 2.0f, "Muralha",           6.0f,  55.0f,  0.0f, "AnnAnnAnAnnAnnA2",  0.0f, -10.0f),
        som ("Nuvem",           (float) (int) P::converge, 0.0f, 2.0f, "Aurora",            6.0f, 100.0f, 10.0f, "A-n-n-n-",          0.0f, -10.0f),
        som ("Barroco",         (float) (int) P::upDown,   1.0f, 2.0f, "Cravo",             6.0f,  80.0f, 12.0f, "AnnnnnAnnnnn",      0.0f, -10.0f),
        som ("Dança",           (float) (int) P::diverge,  2.0f, 2.0f, "Kalimba",           6.5f,  80.0f, 18.0f, "AnnAn.AnnA.n",      0.0f, -10.0f),
        som ("Serenata",        (float) (int) P::pedal,    0.0f, 2.0f, "Pizzicato",         7.0f,  70.0f, 20.0f, "AnnAnnAn",         20.0f, -10.0f),
        som ("Ácido",           (float) (int) P::random,   1.0f, 1.0f, "Baixo ácido",       6.5f,  60.0f,  0.0f, "An-nA.nnA-nAn.An",  0.0f, -10.0f),
        som ("Baixo vivo",      (float) (int) P::up,       0.0f, 1.0f, "Baixo analógico",   6.0f,  65.0f,  5.0f, "An.nA-nn",          0.0f, -10.0f),
        som ("Consola",         (float) (int) P::up,       2.0f, 3.0f, "Consola",           6.0f,  40.0f,  0.0f, "AnnAnnAnnAnn",      0.0f, -10.0f) };
    return lista;
}
int BactoneProcessor::somDoArpejo() const
{
    return juce::jlimit (0, sonsPoliNomes.size(), (int) rawParam ("arp_som")->load()) - 1;
}
void BactoneProcessor::escolheSomDoArpejo (int poli, int classico)
{
    auto poe = [this] (const char* id, float v)
    {
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    };
    if (poli < 0)
        poe ("arp_wave", (float) classico);
    poe ("arp_som", (float) (poli + 1));
}
void BactoneProcessor::aplicaSomArp (int indice)
{
    if (indice < 0 || indice >= (int) sonsArp().size())
        return;
    for (const auto& [id, v] : sonsArp()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somArpAgora() const
{
    for (int i = 0; i < (int) sonsArp().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsArp()[(size_t) i].valores)
            if (este && juce::String (id) != "arp_tone" && juce::String (id) != "arp_level" && juce::String (id) != "arp_attacks")
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
bool BactoneProcessor::arpDeOrigem() const
{
    for (const auto& [id, v] : sonsArp().front().valores)
        if (std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->getDefaultValue()) > 0.004f)
            return false;
    return true;
}
// (v1.25) Os sons prontos do Synth. A Mistura é de quem toca: mudá-la não tira o som escolhido.
// (v1.26) Os sons prontos do Slicer: cada um traz o seu padrão, com acentos (no «Meu padrão»), e o Volume estável. A Divisão e a Profundidade são de quem
// toca: mudá-las não tira o som escolhido.
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsSlicer()
{
    // Os passos: A cheio, m meio, f fraco, . mudo.
    auto som = [] (const char* nome, float divisao, const char* passos, float forma, float suavidade, float duracao, float estereo, float filtro, float balanco)
    {
        static constexpr const char* ids[] { "slicer_p1", "slicer_p2", "slicer_p3", "slicer_p4", "slicer_p5", "slicer_p6", "slicer_p7", "slicer_p8",
                                             "slicer_p9", "slicer_p10", "slicer_p11", "slicer_p12", "slicer_p13", "slicer_p14", "slicer_p15", "slicer_p16" };
        SomWah s { juce::String::fromUTF8 (nome), { { "slicer_div", divisao }, { "slicer_depth", 100.0f }, { "slicer_forma", forma }, { "slicer_smooth", suavidade },
                                                    { "slicer_duty", duracao }, { "slicer_estereo", estereo }, { "slicer_filtro", filtro },
                                                    { "slicer_balanco", balanco }, { "slicer_estavel", 1.0f }, { "slicer_ao_tocar", 1.0f } } };
        for (int i = 0; i < 16; ++i)
            s.valores.push_back ({ ids[i], passos[i] == 'A' ? 0.0f : passos[i] == 'm' ? 1.0f : passos[i] == 'f' ? 2.0f : 3.0f });
        s.valores.push_back ({ "slicer_meu", 1.0f });
        return s;
    };
    //                                            div.  passos              forma suav.  dur.    est.   filtro bal.
    static const std::vector<SomWah> lista { som ("Trance",   4.0f, "A.m.A.mmA.m.Am.m", 0.0f,  3.0f, 100.0f, 25.0f,  0.0f,  0.0f),
                                             som ("Galope",   4.0f, "A.mmA.mmA.mmA.mm", 1.0f,  2.0f,  90.0f,  0.0f, 20.0f,  0.0f),
                                             som ("Máquina",  4.0f, "AmmmAmmmAmmmAmAm", 0.0f,  1.5f,  45.0f,  0.0f,  0.0f,  0.0f),
                                             som ("Balanço",  2.0f, "AmAmAmAmAmAmAmAm", 1.0f,  4.0f, 100.0f,  0.0f, 30.0f, 80.0f),
                                             som ("Maré",     2.0f, "A.A.A.A.A.A.A.A.", 2.0f, 15.0f, 100.0f, 40.0f, 50.0f,  0.0f),
                                             som ("Sombra",   4.0f, "A..A..A.A..A..A.", 1.0f,  8.0f, 100.0f, 20.0f, 85.0f,  0.0f) };
    return lista;
}
void BactoneProcessor::aplicaSomSlicer (int indice)
{
    if (indice < 0 || indice >= (int) sonsSlicer().size())
        return;
    for (const auto& [id, v] : sonsSlicer()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somSlicerAgora() const
{
    for (int i = 0; i < (int) sonsSlicer().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsSlicer()[(size_t) i].valores)
            if (const juce::String s (id); este && s != "slicer_div" && s != "slicer_depth")
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
bool BactoneProcessor::slicerDeOrigem() const
{
    if (std::abs (params.getParameter ("slicer_pattern")->getValue() - params.getParameter ("slicer_pattern")->getDefaultValue()) > 0.004f)
        return false;
    for (const auto& [id, v] : sonsSlicer().front().valores)
        if (std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->getDefaultValue()) > 0.004f)
            return false;
    return true;
}

const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsSynth()
{
    auto som = [] (const char* nome, float onda, float mistura, float filtro, float reso, float env, float ataque, float queda, float sustem, float sub, float desafina, float polos)
    {
        return SomWah { juce::String::fromUTF8 (nome), { { "synth_wave", onda }, { "synth_mix", mistura }, { "synth_filter", filtro }, { "synth_reso", reso }, { "synth_env", env },
                                                         { "synth_attack", ataque }, { "synth_queda", queda }, { "synth_sustain", sustem }, { "synth_sub", sub },
                                                         { "synth_detune", desafina }, { "synth_polos", polos } } };
    };
    //                                                 onda  mist.  filtro reso  env.  ataque queda sust.  sub    desaf. 24 dB
    static const std::vector<SomWah> lista { som ("Baixo",     2.0f, 70.0f, 3.9f, 3.0f, 4.0f, 0.0f, 4.0f, 45.0f, 90.0f,  0.0f, 1.0f),
                                             som ("Lead",      2.0f, 65.0f, 6.2f, 3.5f, 3.0f, 0.0f, 0.0f, 70.0f,  0.0f, 30.0f, 0.0f),
                                             som ("Pad",       3.0f, 50.0f, 4.6f, 1.5f, 2.0f, 6.0f, 0.0f, 85.0f,  0.0f, 40.0f, 0.0f),
                                             som ("Órgão",     0.0f, 55.0f, 5.2f, 0.0f, 0.0f, 1.5f, 0.0f, 90.0f, 80.0f,  0.0f, 0.0f),
                                             som ("Dedilhado", 2.0f, 60.0f, 3.5f, 6.0f, 9.0f, 0.0f, 6.0f, 25.0f, 20.0f, 10.0f, 1.0f),
                                             som ("Muralha",   4.0f, 60.0f, 7.0f, 2.0f, 2.0f, 0.5f, 0.0f, 65.0f, 30.0f, 45.0f, 0.0f) };
    return lista;
}
// (v1.26) Um som do Synth polifónico: põe o som e os botões a meio (o que o som traz). A Mistura e a Posição são de quem toca.
static constexpr std::pair<const char*, float> botoesDoPoli[] { { "synth_brilho", 5.0f }, { "synth_attack", 0.0f }, { "synth_larga", 5.0f }, { "synth_espaco", 5.0f },
                                                                { "synth_sustain", 80.0f }, { "synth_oitava", 1.0f }, { "synth_cresce", 0.0f }, { "synth_novo", 1.0f } };
void BactoneProcessor::aplicaSomPoli (int indice)
{
    if (indice < 0 || indice >= sonsPoliNomes.size())
        return;
    auto poe = [this] (const char* id, float v)
    {
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    };
    poe ("synth_som", (float) indice);
    poe ("synth_igual", 1.0f);   // (v1.28: escolher um som põe-nos todos ao mesmo volume)
    for (const auto& [id, v] : botoesDoPoli)
        poe (id, v);
}
void BactoneProcessor::synthNovoAoNivel()
{
    if (auto* p = params.getParameter ("synth_nivel"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
        p->endChangeGesture();
    }
}
int BactoneProcessor::somPoliAgora() const
{
    // (o som escolhido fica à vista mesmo com os botões mexidos: são dele)
    return rawParam ("synth_novo")->load() > 0.5f ? juce::jlimit (0, sonsPoliNomes.size() - 1, (int) rawParam ("synth_som")->load()) : -1;
}
void BactoneProcessor::aplicaSomSynth (int indice)
{
    if (indice < 0 || indice >= (int) sonsSynth().size())
        return;
    for (const auto& [id, v] : sonsSynth()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somSynthAgora() const
{
    for (int i = 0; i < (int) sonsSynth().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsSynth()[(size_t) i].valores)
            if (este && juce::String (id) != "synth_mix")
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
bool BactoneProcessor::synthDeOrigem() const
{
    for (const auto& [id, v] : sonsSynth().front().valores)
        if (std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->getDefaultValue()) > 0.004f)
            return false;
    return true;
}
// (v1.24) Os sons prontos do EQ gráfico: as 10 bandas, exatas, e o Nível que os deixa ao volume de antes (o Solo sobe de propósito).
const std::vector<BactoneProcessor::SomWah>& BactoneProcessor::sonsGeq()
{
    auto som = [] (const char* nome, std::array<float, 10> db, float nivel)
    {
        SomWah s { juce::String::fromUTF8 (nome), { { "geq_dez", 1.0f }, { "geq_exato", 1.0f } } };
        for (size_t b = 0; b < db.size(); ++b)
            s.valores.push_back ({ graphicEq10Ids[b], db[b] });
        s.valores.push_back ({ "geq_level", nivel });
        return s;
    };
    //                                                      100   160   250   400   630   1k    1,6k  2,5k  4k    6,3k
    static const std::vector<SomWah> lista { som ("Plano",    {  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f }, 0.0f),
                                             som ("Solo",     { -3.0f, -2.0f, -1.0f,  0.0f,  2.0f,  4.0f,  4.0f,  3.0f,  0.0f, -2.0f }, 0.5f),
                                             som ("Corpo",    {  1.0f,  3.0f,  3.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f, -1.0f, -2.0f }, 0.0f),
                                             som ("Sem lama", {  0.0f, -1.0f, -4.0f, -3.0f, -1.0f,  0.0f,  1.0f,  1.0f,  0.0f,  0.0f }, 0.0f),
                                             som ("Presença", {  0.0f,  0.0f,  0.0f, -1.0f, -1.0f,  0.0f,  1.0f,  3.0f,  3.0f,  1.0f }, -0.5f),
                                             som ("Cavado",   {  4.0f,  3.0f,  0.0f, -3.0f, -5.0f, -4.0f, -1.0f,  2.0f,  3.0f,  2.0f }, 0.8f),
                                             som ("Macio",    {  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f, -2.0f, -4.0f, -7.0f }, 0.0f) };
    return lista;
}
void BactoneProcessor::aplicaSomGeq (int indice)
{
    if (indice < 0 || indice >= (int) sonsGeq().size())
        return;
    for (const auto& [id, v] : sonsGeq()[(size_t) indice].valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}
int BactoneProcessor::somGeqAgora() const
{
    for (int i = 0; i < (int) sonsGeq().size(); ++i)
    {
        bool este = true;
        for (const auto& [id, v] : sonsGeq()[(size_t) i].valores)
            if (este && juce::String (id) != "geq_level")   // o volume é de quem toca
                este = std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->convertTo0to1 (v)) < 0.004f;
        if (este)
            return i;
    }
    return -1;
}
fx::GraphicEq::Gains BactoneProcessor::getGeqFaders() const
{
    fx::GraphicEq::Gains g {};
    for (int b = 0; b < fx::GraphicEq::bandCount (eqModo()); ++b)
        g[(size_t) b] = params.getRawParameterValue (eqBandaId (eqModo(), b))->load();
    return g;
}
void BactoneProcessor::poeGeqExatoSePlano()
{
    auto* p = params.getParameter ("geq_exato");
    if (p == nullptr || p->getValue() > 0.5f)
        return;
    for (int modo = 0; modo < 3; ++modo)
        for (int b = 0; b < fx::GraphicEq::bandCount (modo); ++b)
            if (std::abs (params.getRawParameterValue (eqBandaId (modo, b))->load()) > 0.01f)
                return;   // um som já feito: não se lhe mexe
    p->setValueNotifyingHost (1.0f);
}
void BactoneProcessor::poeCorteDeAspereza (const fx::AchaAspereza::Resultado& r)
{
    const std::pair<const char*, float> valores[] { { "peq_mid2_freq", r.hz }, { "peq_mid2_gain", r.corteDb }, { "peq_mid2_q", r.q }, { "peq_mid2_din", 50.0f }, { "peq_on", 1.0f } };
    for (const auto& [id, v] : valores)
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}

bool BactoneProcessor::wahDeOrigem() const
{
    for (const auto& [id, v] : sonsWah().front().valores)
        if (std::abs (params.getParameter (id)->getValue() - params.getParameter (id)->getDefaultValue()) > 0.004f)
            return false;
    return true;
}

void BactoneProcessor::aplicaReceitaOd (int indice)
{
    // Na thread das mensagens. Todos os botões do Overdrive (menos ligar, a Qualidade e a Mistura) aos
    // valores de origem e depois os da receita; liga o pedal.
    const auto& lista = receitasOd();
    if (indice < 0 || indice >= (int) lista.size())
        return;
    static const char* const todos[] { "od_voice", "od_drive", "od_tone", "od_level", "od_bass", "od_tight", "od_mid", "od_mid_freq",
                                       "od_diode", "od_series", "od_clip", "od_opamp", "od_lows", "od_tonetype", "od_tonebass", "od_gain",
                                       "od_supply", "od_hicut", "od_bright", "od_cleanlo", "od_stack", "od_voice2", "od_drive2", "od_solo", "od_solo_db" };
    auto poe = [this] (const char* id, std::optional<float> valor)
    {
        if (auto* p = params.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (valor ? dynamic_cast<juce::RangedAudioParameter*> (p)->convertTo0to1 (*valor) : p->getDefaultValue());
            p->endChangeGesture();
        }
    };
    for (const char* id : todos)
        poe (id, std::nullopt);
    for (const auto& [id, v] : lista[(size_t) indice].valores)
        poe (id, v);
    poe ("od_on", 1.0f);
}

int BactoneProcessor::latenciaPedais()
{
    // (o 2.º andar do Overdrive soma o seu atraso em série; em paralelo os dois têm o mesmo)
    const bool doisEmSerie = juce::roundToInt (rawParam ("od_stack")->load()) == 1
                             || juce::roundToInt (rawParam ("od_stack")->load()) == 2;
    // (o pedal NAM: o atraso do modelo que lá está, ligado ou não, para o ligar não dar um salto)
    return (fuzzDisponivel ? fuzz.getQualityLatency (qualidadeEfetiva (pFuzzQuality)) : 0)
           + juce::jlimit (0, fx::Overdrive::capturaAtrasoMax - 1, capturaOd.latenciaPedida()) + overdrive.getQualityLatency (qualidadeOd())
           + (doisEmSerie ? overdrive2.getQualityLatency (qualidadeOd()) : 0) + latenciaOutboards();
}

float BactoneProcessor::ruidoOd() const
{
    // F2: o ruído que o ajuste do Overdrive levanta (dB); com dois andares em série soma-se o do 2.º.
    if (rawParam ("od_on")->load() < 0.5f)
        return 0.0f;
    const float ganho = (float) (juce::roundToInt (rawParam ("od_gain")->load()) - 1) * 6.0f;   // ±8 dB, comprimido
    float r = fx::Overdrive::ruidoDb ((int) pOdVoice->load(), rawParam ("od_drive")->load()) + ganho;
    const int pilha = juce::roundToInt (rawParam ("od_stack")->load());
    if (pilha == 1 || pilha == 2)
        r += fx::Overdrive::ruidoDb ((int) rawParam ("od_voice2")->load(), rawParam ("od_drive2")->load());
    else if (pilha == 3)
        r = juce::jmax (r, fx::Overdrive::ruidoDb ((int) rawParam ("od_voice2")->load(), rawParam ("od_drive2")->load()));
    return juce::jmax (0.0f, r);
}

void BactoneProcessor::handleAsyncUpdate()
{
    // F6: a medição do Overdrive (ou do pedal NAM, ou do Compressor) acabou: o Nível passa a dar o mesmo volume do som sem o pedal.
    for (const auto& [ig, id] : { std::pair<Igualar*, const char*> { &igualarOd, "od_level" }, { &igualarNam, "nam_level" }, { &igualarComp, "comp_level" } })
        if (int pronto = 2; ig->estado.compare_exchange_strong (pronto, 4))
            if (auto* p = params.getParameter (id))
            {
                const float nivel = rawParam (id)->load();
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (ig == &igualarComp ? juce::jlimit (0.0f, 10.0f, nivel - ig->db.load() / fx::Compressor::dbPorNivel)
                                                                               : igualarNivelOd (nivel, ig->db.load())));
                p->endChangeGesture();
            }
    if (haSegundaIr.load() && std::abs (rawParam ("cab_mix")->load() * 0.01f - misturaFeita.load()) > 0.0005f)
        for (int a = 0; a < numAmps; ++a)
            if (irLoaded[(size_t) a] && irsDoCanal[(size_t) a][1].ir.getNumSamples() > 0)
                entregaIr (a);
    applyPendingProgramChange();
    aplicaPedidosDaInterface();
    syncChannelKnobs();
    if (const int quais = pendingLivre.exchange (0); quais != 0)
        for (int i = 0; i < numEfeitosATempo; ++i)
            if ((quais & (1 << i)) != 0)
                poeLivre (i);
    if (const float bpm = pendingTapBpm.exchange (0.0f); bpm > 0.0f)
        aplicaTap (bpm);
    if (learnDirty.exchange (false))
        saveMidiLearn();
    if (latencyDirty.exchange (false))
        updateLatency();
}

// --- Processamento ---

void BactoneProcessor::blendSynth (float* d, int n, float wetGain, float* lado)
{
    // Mistura de potência constante: a 50 % ouvem-se os dois sem o volume subir.
    // (v1.26) O polifónico é estéreo: o canal 1 é o meio e o 2 a metade da diferença entre os lados.
    const auto* s = synthOut.getReadPointer (0);
    const auto* sl = synthOut.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float m = synthBypass.next() * synthTroca.getNextValue();
        const float angle = synthMix.getNextValue() * juce::MathConstants<float>::halfPi;
        const float dry = 1.0f - m + m * std::cos (angle), wet = m * std::sin (angle) * wetGain;
        d[i] = d[i] * dry + s[i] * wet;
        if (lado != nullptr)
            lado[i] = lado[i] * dry + sl[i] * wet;
    }
}

void BactoneProcessor::applyExpressionTarget (float pedal)
{
    // Pedal de expressão no modo "Parâmetro": move o parâmetro escolhido entre o Mínimo e o
    // Máximo (em % da gama dele). Só quando o pedal, o destino ou os limites mudam (como uma
    // mensagem MIDI): o resto do tempo o parâmetro fica livre para ser mexido à mão.
    const int target = juce::jlimit (0, (int) exprTargets.size() - 1, (int) rawParam ("expr_target")->load());
    const float lo = rawParam ("expr_min")->load() * 0.01f;
    const float hi = rawParam ("expr_max")->load() * 0.01f;
    const float wanted = lo + (hi - lo) * pedal;
    if (target == lastExprTarget && std::abs (wanted - lastExprValue) < 0.002f)
        return;
    lastExprTarget = target;
    lastExprValue = wanted;
    if (auto* p = params.getParameter (exprTargets[(size_t) target].first))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, wanted));
}

void BactoneProcessor::poeLivre (int efeito)
{
    // Rodou-se a velocidade à mão: ela só se ouve em «Do TAP» (a 1.ª opção, antes chamada Livre).
    if (auto* p = params.getParameter (efeitosATempo[efeito].sincronia); p != nullptr && p->getValue() > 0.0f)
        p->setValueNotifyingHost (0.0f);
}

void BactoneProcessor::aplicaTap (double bpm)
{
    if (bpm < 30.0)
        return;
    // O andamento fica, e escrito no metrónomo (vai com o patch, e é por onde se começa quando ainda não se bateu nenhum Tap).
    tapFixo = (float) bpm;
    if (auto* p = params.getParameter ("met_bpm"))
        if (const float n = p->convertTo0to1 ((float) bpm); std::abs (n - p->getValue()) > 1.0e-4f)
            p->setValueNotifyingHost (n);
    // Quem está em «Do TAP» fica com o que se bateu, um ciclo (ou uma repetição) por batida, escrito no botão dele, que se pode afinar a seguir.
    // Quem tem uma divisão segue-o sem mais nada.
    for (const auto& e : efeitosATempo)
        if (auto* vel = params.getParameter (e.velocidade); vel != nullptr && juce::roundToInt (rawParam (e.sincronia)->load()) == 0)
        {
            const auto& gama = vel->getNormalisableRange();
            vel->setValueNotifyingHost (vel->convertTo0to1 (juce::jlimit (gama.start, gama.end, (float) (e.eDelay ? 60000.0 / bpm : bpm / 60.0))));
        }
}

double BactoneProcessor::tempoBpm (double hostBpm) const
{
    // O andamento vem do arpejador (Tap, ataques ou DAW, se o souber); senão, do último Tap; senão, da DAW; senão, o BPM
    // do metrónomo.
    double bpm = arpeggiator.getStatus().bpm;
    if (bpm <= 0.0)
        bpm = tapFixo.load();   // (v1.10) o arpejador esquece o Tap ao desligar-se; os efeitos não
    if (bpm <= 0.0)
        bpm = hostBpm;
    if (bpm <= 0.0)
        bpm = pMetBpm->load();
    return bpm;
}

float BactoneProcessor::delayTimeMs (double hostBpm) const
{
    // Sincronia: uma figura do andamento. "Do TAP": o botão Tempo, em ms.
    const int sync = juce::jlimit (0, 9, (int) rawParam ("delay_sync")->load());
    if (sync == 0)
        return pDelayTime->load();
    // Uma figura que não caiba na linha de atraso (1/2 muito devagar) fica com metade: continua a tempo.
    float ms = (float) (60000.0 / tempoBpm (hostBpm)) * syncBeats[sync];
    while (ms > (float) (maxDelaySeconds * 1000.0) - 10.0f)
        ms *= 0.5f;
    return juce::jmax (20.0f, ms);
}

float BactoneProcessor::tremoloHz (double hostBpm) const
{
    // Sincronia: um ciclo (uma descida) por figura do andamento. "Do TAP": o botão Velocidade.
    const int sync = juce::jlimit (0, 11, (int) rawParam ("trem_sync")->load());
    if (sync == 0)
        return rawParam ("trem_rate")->load();
    return juce::jlimit (0.03f, 20.0f, (float) (tempoBpm (hostBpm) / 60.0) / syncBeats[sync]);
}

float BactoneProcessor::autoWahHz (double hostBpm) const
{
    // v0.98: um ciclo do LFO do auto-wah por figura (2 compassos de 4 tempos a 1/16).
    static constexpr float tempos[] = { 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    const int sync = juce::jlimit (0, 5, (int) rawParam ("awah_controlo")->load() - 1);
    return juce::jlimit (0.02f, 20.0f, (float) (tempoBpm (hostBpm) / 60.0) / tempos[sync]);
}

float BactoneProcessor::flangerHz (double hostBpm) const
{
    // Sincronia: um ciclo do LFO por figura (1/4, 1/2, 1, 2 ou 4 compassos de 4 tempos).
    static constexpr float tempos[] = { 0.0f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    const int sync = juce::jlimit (0, 5, (int) rawParam ("flanger_sync")->load());
    if (sync == 0)
        return rawParam ("flanger_rate")->load();
    return juce::jlimit (0.02f, 10.0f, (float) (tempoBpm (hostBpm) / 60.0) / tempos[sync]);
}

float BactoneProcessor::movimentoHz (const char* sincronia, const char* velocidade, double hostBpm) const
{
    // v1.08, o Phaser e o Univibe (v1.10: e o Chorus): um ciclo por figura (de 1/16 a 4 compassos de 4 tempos).
    const int sync = juce::jlimit (0, 11, (int) rawParam (sincronia)->load());
    if (sync == 0)
        return rawParam (velocidade)->load();
    return juce::jlimit (0.03f, 16.0f, (float) (tempoBpm (hostBpm) / 60.0) / movimentoBeats[sync]);
}

double BactoneProcessor::slicerPassoHz (double hostBpm) const
{
    // Um passo por Divisão: 1/4, 1/8 pontuada, 1/8, 1/8 tercina, 1/16, 1/16 tercina (em tempos).
    static constexpr double tempos[] = { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0 };
    const int div = juce::jlimit (0, 5, (int) rawParam ("slicer_div")->load());
    return tempoBpm (hostBpm) / 60.0 / tempos[div];
}

float BactoneProcessor::pingPongAgora() const
{
    if ((int) rawParam ("delay_mode")->load() == 1)
        return 1.0f;
    return juce::jlimit (0.0f, 1.0f, rawParam ("delay_pingpong")->load() * 0.01f);
}

void BactoneProcessor::processDelay (juce::AudioBuffer<float>& buffer, int numCanais, int numAmostras)
{
    // Um só delay (v0.62), em estéreo quando há dois canais. Desligar o pedal só corta a entrada: as
    // repetições que já lá estão acabam sozinhas.
    // (v0.84) Mudou o preset: as repetições que soam passam para a outra instância, que as deixa acabar
    // com os ajustes do preset que saiu (sem entrada); este delay recomeça vazio com os do novo.
    if (const int t = trocasDePreset.load(); t != trocasDePresetVistas)
    {
        trocasDePresetVistas = t;
        if (! delay.parado())
        {
            std::swap (delay, delayCauda);
            ajustesCauda = ultimosAjustesDelay;
            ajustesCauda.entra = false;
            delay.adormece();
        }
    }
    float* esq = buffer.getWritePointer (0);
    float* dir = numCanais >= 2 ? buffer.getWritePointer (1) : nullptr;
    auto a = delayAjustes();
    // (v1.12) O Reverso é outra máquina: a guitarra entra só na do tipo escolhido e a outra acaba a cauda sozinha.
    const bool reverso = a.tipo == fx::Delay::tipoReverso;
    delayReverso.ajusta (a.tempoMs, a.repeticoes, a.mistura, a.corteAgudos, a.entra && reverso);
    a.entra = a.entra && ! reverso;
    delay.ajusta (a);
    delay.processa (esq, dir, numAmostras);
    delayReverso.processa (esq, dir, numAmostras);
    ultimosAjustesDelay = a;
    if (! delayCauda.parado())
    {
        delayCauda.ajusta (ajustesCauda);
        delayCauda.processa (esq, dir, numAmostras);
    }
    else
        delayCauda.arruma();   // (v1.27) a dormir, vai limpando a fita: quando voltar a ser o delay, acorda de graça
}

fx::Delay::Ajustes BactoneProcessor::delayAjustes() const
{
    fx::Delay::Ajustes a;
    a.tempoMs = currentDelayMs.load();
    a.repeticoes = pDelayFb->load() * 0.01f;
    a.mistura = pDelayMix->load() * 0.01f;
    a.fita = rawParam ("delay_age")->load() * 0.01f;
    a.corteGraves = rawParam ("delay_lowcut")->load();
    a.corteAgudos = rawParam ("delay_highcut")->load();
    a.ducking = rawParam ("delay_duck")->load() * 0.01f;
    a.difusao = rawParam ("delay_diffusion")->load() * 0.01f;
    a.largura = pingPongAgora();
    a.entra = pDelayOn->load() > 0.5f;
    a.tipo = (int) rawParam ("delay_tipo")->load();
    a.modulacao = rawParam ("delay_mod")->load() * 0.01f;
    a.modHz = rawParam ("delay_modrate")->load();
    a.cabeca2 = fx::Delay::razaoDoPadrao ((int) rawParam ("delay_cabeca2")->load());
    a.cabeca2Nivel = rawParam ("delay_cabeca2_nivel")->load() * 0.01f;
    a.hold = rawParam ("delay_hold")->load() > 0.5f;
    return a;
}

// Mede o tempo de um processBlock (do princípio ao fim, por onde quer que saia) e guarda a carga.
struct BactoneProcessor::MedeCarga
{
    MedeCarga (BactoneProcessor& p, int n) : proc (p), amostras (n), inicio (juce::Time::getHighResolutionTicks()) {}
    ~MedeCarga()
    {
        const double gasto = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
        const double orcamento = (double) amostras / juce::jmax (1.0, proc.currentSampleRate);
        const float carga = (float) (gasto / orcamento);
        proc.cargaMedia.store (proc.cargaMedia.load() + 0.05f * (carga - proc.cargaMedia.load()));
        for (size_t p = 0; p < proc.partesGasto.size(); ++p)
        {
            const float parte = (float) (juce::Time::highResolutionTicksToSeconds (std::exchange (proc.partesGasto[p], 0)) / orcamento);
            proc.partesMedia[p].store (proc.partesMedia[p].load() + 0.05f * (parte - proc.partesMedia[p].load()));
        }
        if (carga > proc.cargaPico.load())
            proc.cargaPico.store (carga);
        if (carga > 1.0f)
            proc.cargaEstouros.fetch_add (1);
        proc.cargaBloco.store (amostras);
        proc.cargaBlocos.fetch_add (1);
    }
    BactoneProcessor& proc;
    int amostras;
    juce::int64 inicio;
};

// (v1.26) O mesmo para uma parte da cadeia, a somar durante o bloco.
struct BactoneProcessor::MedeParte
{
    MedeParte (BactoneProcessor& p, Parte q) : gasto (p.partesGasto[(size_t) q]), inicio (juce::Time::getHighResolutionTicks()) {}
    ~MedeParte() { gasto += juce::Time::getHighResolutionTicks() - inicio; }
    juce::int64& gasto;
    juce::int64 inicio;
};

std::array<float, BactoneProcessor::numPartes> BactoneProcessor::getPartesDaCarga() const
{
    std::array<float, numPartes> r {};
    for (size_t p = 0; p < r.size(); ++p)
        r[p] = partesMedia[p].load();
    return r;
}

BactoneProcessor::Carga BactoneProcessor::getCarga()
{
    return { cargaMedia.load(), cargaPico.exchange (0.0f), cargaEstouros.load(), currentSampleRate, cargaBloco.load() };
}

void BactoneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || buffer.getNumChannels() == 0)
        return;
    const MedeCarga medeCarga (*this, numSamples);
    if (! prepared)   // processBlock sem prepareToPlay (um anfitrião com problemas): silêncio
    {
        buffer.clear();
        midi.clear();
        return;
    }

    // Uma guitarra não manda NaN nem infinitos, mas um driver ou anfitrião com problemas pode:
    // um só valor desses estragava os filtros até reabrir o programa.
    {
        auto* in = buffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
            if (! std::isfinite (in[i]))
                in[i] = 0.0f;
    }

    // Medidor de entrada: o pico da guitarra tal como chega da placa de som.
    {
        const float peak = buffer.getMagnitude (0, 0, numSamples);
        float previous = inputPeak.load();
        while (peak > previous && ! inputPeak.compare_exchange_weak (previous, peak)) {}
        if (peak > picoDoAutomatico.load())
            picoDoAutomatico.store (peak);
        if (peak >= inputClipLevel)
            ++inputClips;
    }

    // Alguns anfitriões mandam blocos maiores do que anunciaram no prepareToPlay. A
    // sobreamostragem e os modelos NAM não aguentam: parte-se o bloco em pedaços.
    if (numSamples <= currentBlockSize)
    {
        processChunk (buffer, midi);
        return;
    }
    chunkMidiOut.clear();
    for (int pos = 0; pos < numSamples; pos += currentBlockSize)
    {
        const int n = juce::jmin (currentBlockSize, numSamples - pos);
        juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), pos, n);
        chunkMidiIn.clear();
        chunkMidiIn.addEvents (midi, pos, n, -pos);
        processChunk (part, chunkMidiIn);
        chunkMidiOut.addEvents (chunkMidiIn, 0, n, pos);
    }
    midi.swapWith (chunkMidiOut);
}

void BactoneProcessor::processChunk (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int numSamples = buffer.getNumSamples();
    const int numOut = getTotalNumOutputChannels();

    for (int taps = uiTaps.exchange (0); taps > 0; --taps)
        arpeggiator.tap (0);

    apanhaIrs();   // as IR novas entram na Convolution aqui, na thread de áudio

    // O bloco anterior saiu com NaN (ver o limitador): o delay, o reverb e o chorus guardavam-no
    // e repetiam-no para sempre. Recomeçam vazios (sem reservar memória).
    if (saidaEstragada)
    {
        saidaEstragada = false;
        ++saidasEstragadas;
        delay.reset();
        delayReverso.reset();
        delayCauda.adormece();
        reverbAlg.reset();
        reverbAlg2.reset();
        reverb2Ativo = false;
        reverbDelay.reset();
        reverbLimpo = reverb2Limpo = reverbDelayLimpo = false;
        chorus.reset();
        chorusRight.reset();
        chorusLargo.reset();
        flanger.reset();
    }

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        tempoEvento = tempoMidi + (double) meta.samplePosition / currentSampleRate;
        if (m.isController() || m.isNoteOn() || m.isProgramChange())
        {
            const int tipo = m.isController() ? 0 : m.isNoteOn() ? 1 : 2;
            const int numero = m.isController() ? m.getControllerNumber() : m.isNoteOn() ? m.getNoteNumber() : m.getProgramChangeNumber();
            const int valor = m.isController() ? m.getControllerValue() : m.isNoteOn() ? m.getVelocity() : 0;
            midiUltima = (tipo << 16) | ((numero & 127) << 8) | (valor & 127);
            midiContador.fetch_add (1);
        }
        if (m.isController())
        {
            applyMidiCC (m.getControllerNumber(), m.getControllerValue());
        }
        else if (m.isNoteOn())   // velocidade 0 é um "note off" e não conta
        {
            applyMidiNote (m.getNoteNumber(), meta.samplePosition);
        }
        else if (m.isNoteOff())   // largar uma tecla "enquanto se segura" aprendida
        {
            releaseLearnedNote (m.getNoteNumber());
            if (m.getNoteNumber() == MidiMap::padLooper && learnedNote[(size_t) MidiMap::padLooper].load() < 0)
                looperMidi (false);   // largar o pad do looper (o modo de um só botão sabe que se segurou)
        }
        else if (m.isProgramChange())
        {
            // Carregar um preset não se faz na thread de áudio: fica para a thread da interface.
            pendingProgram = m.getProgramChangeNumber();
            triggerAsyncUpdate();
        }
    }
    midi.clear();   // a partir daqui, o buffer leva só as notas que o arpejador produz
    // O botão do looper seguro há 1 ou 2 s (modo de um só botão).
    tempoMidi += (double) numSamples / currentSampleRate;
    if (pLoop1Btn->load() > 0.5f)
        loop::aplica (looper, botaoLooper.avanca (tempoMidi));
    else
        botaoLooper.esquece();

    // Uma ordem de pedais nova: as cadeias que mudam baixam até ao silêncio (6 ms), trocam juntas
    // no início de um bloco e voltam a subir. Nada se reserva: só muda a ordem dos lugares. Um pedal
    // que muda de cadeia muda as duas: trocam no mesmo bloco (v0.34).
    {
        // (v0.96) Mudar o loop para antes ou depois da coluna é como mudar a ordem do loop.
        CodigoOrdem quer = ordemSoa;
        ordemPedida.tentaLer (quer);   // a meio de uma escrita: fica a que soa (o bloco seguinte vê a nova)
        const bool antesQuer = pLoopAntes->load() > 0.5f;
        if (quer != ordemSoa || antesQuer != loopAntesSoa)
        {
            const auto o = ordemDescodifica (quer), soa = ordemDescodifica (ordemSoa);
            bool todasCaladas = true;
            for (int c = 0; c < 2; ++c)
            {
                const bool muda = o.n[c] != soa.n[c] || ! std::equal (o.lista[c].begin(), o.lista[c].begin() + o.n[c], soa.lista[c].begin())
                                  || (c == 1 && antesQuer != loopAntesSoa);
                auto& g = ordemGanho[(size_t) c];
                if (muda)
                    g.setTargetValue (0.0f);
                todasCaladas = todasCaladas && (! muda || (! g.isSmoothing() && g.getCurrentValue() <= 0.0f));
            }
            if (todasCaladas)
            {
                ordemSoa = quer;
                if (antesQuer && ! loopAntesSoa)
                {
                    // Para antes da coluna: com o loop calado depois da coluna, as colunas tinham o som do
                    // amp sem pedais. Recomeçam vazias (o som que entra sobe da rampa, sem saltos).
                    for (auto& c : convolutions)
                        c.reset();
                    corpoColuna.limpa();
                    ladoResta = 0;
                }
                if (antesQuer != loopAntesSoa)
                    loopTrocaEspera = (int) (0.04 * currentSampleRate);   // o chorus e o flanger leem até ~30 ms atrás
                loopAntesSoa = antesQuer;
            }
        }
        if (loopTrocaEspera > 0)
            loopTrocaEspera = juce::jmax (0, loopTrocaEspera - numSamples);
        else if (ordemSoa == quer && loopAntesSoa == antesQuer)
            for (auto& g : ordemGanho)
                if (g.getTargetValue() < 1.0f)
                    g.setTargetValue (1.0f);
    }
    const auto ordem = ordemDescodifica (ordemSoa);
    // (v0.76) Onde o arpejo entra (0 frente, 1 loop, 2 POST) e em que fila está o pedal.
    const int arpPos = juce::jlimit (0, 2, (int) pArpPos->load());
    bool arpNaFila[2] {};
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < ordem.n[c]; ++k)
            arpNaFila[c] = arpNaFila[c] || ordem.lista[c][(size_t) k] == pArpejo;

    // O arpejador e o afinador ouvem a guitarra tal como entra, antes de qualquer efeito.
    arpInput.setSize (1, numSamples, false, false, true);
    arpInput.copyFrom (0, 0, buffer, 0, 0, numSamples);
    pitchTracker.push (arpInput.getReadPointer (0), numSamples);

    // Sintetizador: também ouve a guitarra crua.
    synthBypass.setOn (pSynthOn->load() > 0.5f);
    const bool synthActive = synthBypass.isActive();
    // (o sítio e, a partir da v1.26, qual dos dois motores: mudar qualquer um cala-o primeiro)
    if (const int quer = (int) pSynthPos->load() + (rawParam ("synth_novo")->load() > 0.5f ? 2 : 0); ! synthActive || synthPosSoa < 0 || (quer != synthPosSoa && synthTroca.getCurrentValue() <= 0.0f))
    {
        synthPosSoa = quer;
        synthTroca.setTargetValue (1.0f);
    }
    else
        synthTroca.setTargetValue (quer == synthPosSoa ? 1.0f : 0.0f);
    const bool synthBeforeAmp = (synthPosSoa & 1) == 0, synthNovo = synthPosSoa >= 2;
    if (std::exchange (synthEraNovo, synthNovo) != synthNovo || ! synthWasActive)
    {
        if (synthActive && synthNovo)
        {
            synthPoli.reset();
            synthNivel.setCurrentAndTargetValue (dbGain (rawParam ("synth_nivel")->load() + 6.0f));
        }
        else if (synthActive)
            guitarSynth.reset();
    }
    if (synthActive && synthNovo)
    {
        synth::SintePoli::Ajustes s;
        s.som = juce::jlimit (0, synth::SintePoli::numSons() - 1, (int) rawParam ("synth_som")->load());
        s.brilho = rawParam ("synth_brilho")->load();
        s.ataque = pSynthAttack->load();
        s.larga = rawParam ("synth_larga")->load();
        s.sustentacao = rawParam ("synth_sustain")->load() * 0.01f;
        s.espaco = rawParam ("synth_espaco")->load();
        s.oitava = juce::jlimit (0, 2, (int) rawParam ("synth_oitava")->load()) - 1;
        s.toque = rawParam ("synth_toque")->load();
        s.cresce = rawParam ("synth_cresce")->load();
        s.igual = rawParam ("synth_igual")->load() > 0.5f;
        s.leve = getSynthLeve();
        const MedeParte mede (*this, parteSynth);
        synthOut.setSize (2, numSamples, false, false, true);
        float* e = synthOut.getWritePointer (0);
        float* d = synthOut.getWritePointer (1);
        synthPoli.process (arpInput.getReadPointer (0), e, d, numSamples, s);
        synthNivel.setTargetValue (dbGain (rawParam ("synth_nivel")->load() + 6.0f));   // (-6 dB, o de origem, dá 1: o volume da 1.26)
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = synthNivel.getNextValue(), meio = 0.5f * (e[i] + d[i]) * g;
            d[i] = 0.5f * (e[i] - d[i]) * g;
            e[i] = meio;
        }
        synthMix.setTargetValue (juce::jlimit (0.0f, 1.0f, pSynthMix->load() * 0.01f));
    }
    else if (synthActive)
    {
        synth::GuitarSynth::Settings s;
        s.wave = (synth::GuitarSynth::Wave) juce::jlimit (0, synthWaveNames.size() - 1, (int) pSynthWave->load());
        s.filter = pSynthFilter->load();
        s.resonance = pSynthReso->load();
        s.envelope = pSynthEnv->load();
        s.attack = pSynthAttack->load();
        s.detune = rawParam ("synth_detune")->load() * 0.01f;
        s.quatroPolos = rawParam ("synth_polos")->load() > 0.5f;
        s.sustentacao = rawParam ("synth_sustain")->load() * 0.01f;
        s.sub = rawParam ("synth_sub")->load() * 0.01f;
        s.queda = rawParam ("synth_queda")->load();
        synthOut.setSize (2, numSamples, false, false, true);
        synthOut.clear (1, 0, numSamples);
        const MedeParte mede (*this, parteSynth);
        guitarSynth.process (arpInput.getReadPointer (0), synthOut.getWritePointer (0), numSamples, s);
        synthMix.setTargetValue (juce::jlimit (0.0f, 1.0f, pSynthMix->load() * 0.01f));
    }
    synthWasActive = synthActive;

    // --- Arpejador: ouve a guitarra crua; o som entra onde o pedal ARPEJO estiver na ordem (v0.36;
    // antes, sempre depois de tudo, antes do delay: é o fim do loop). Corre aqui, antes da cadeia. ---
    double bpmDoAnfitriao = 0.0;   // o andamento do anfitrião (DAW), se houver
    double temposDoAnfitriao = -1.0;   // (v1.08) onde vai a música, em semínimas, se a DAW estiver a tocar
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
        {
            if (auto bpm = position->getBpm())
                bpmDoAnfitriao = *bpm;
            if (auto ppq = position->getPpqPosition(); ppq.hasValue() && position->getIsPlaying())
                temposDoAnfitriao = juce::jmax (0.0, *ppq);
        }
    {
        const double hostBpm = pArpSync->load() > 0.5f ? bpmDoAnfitriao : 0.0;
        arp::Arpeggiator::Settings arpSettings;
        arpSettings.enabled = pArpOn->load() > 0.5f;
        arpSettings.pattern = (arp::Arpeggiator::Pattern) juce::jlimit (0, arpPatternNames.size() - 1, (int) pArpPattern->load());
        static constexpr int stepsPerBeat[] = { 2, 4, 3, 1 };   // colcheias, semicolcheias, tercinas, semínimas
        arpSettings.stepsPerBeat = stepsPerBeat[juce::jlimit (0, 3, (int) pArpDivision->load())];
        arpSettings.swing = rawParam ("arp_swing")->load() * 0.01f;
        arpSettings.gate = rawParam ("arp_gate")->load() * 0.01f;
        arpSettings.wave = (int) rawParam ("arp_wave")->load();
        arpSettings.poli = somDoArpejo();
        arpSettings.leve = getSynthLeve();
        arpSettings.tone = rawParam ("arp_tone")->load();
        arpSettings.synthGain = dbGain (pArpLevel->load());
        arpSettings.hostBpm = hostBpm;
        const int ataques = (int) rawParam ("arp_attacks")->load();
        arpSettings.attacksNeeded = ataques >= 7 ? 1 : 2 + ataques;   // (a última opção: ao 1.º acorde)
        arpSettings.comoTocado = (int) rawParam ("arp_voz")->load() == 0;
        arpSettings.seguir = rawParam ("arp_seguir")->load() > 0.5f;
        arpSettings.oitavas = 1 + (int) rawParam ("arp_oitavas")->load();
        arpSettings.numPassos = 1 + (int) rawParam ("arp_passos")->load();
        for (size_t i = 0; i < 16; ++i)
            arpSettings.passos[i] = (arp::Arpeggiator::Passo) juce::jlimit (0, arp::Arpeggiator::numTiposPasso - 1, (int) pArpPassos[i]->load());
        // (v0.85) A3: talvez, euclidiano, humanizar.
        arpSettings.chance = rawParam ("arp_chance")->load() * 0.01f;
        arpSettings.euHits = (int) rawParam ("arp_eu_hits")->load();
        arpSettings.euRodar = (int) rawParam ("arp_eu_rodar")->load();
        arpSettings.humano = rawParam ("arp_humano")->load() * 0.01f;

        // A mistura: até meio só sobe o arpejo (a guitarra inteira); daí para cima a guitarra desce
        // até se calar (só o arpejo). Com o arpejador desligado, a guitarra passa inteira.
        const float m = juce::jlimit (0.0f, 1.0f, rawParam ("arp_mix")->load() * 0.01f);
        const bool ligado = arpSettings.enabled;
        arpSeco.setTargetValue (ligado ? juce::jmin (1.0f, 2.0f * (1.0f - m)) : 1.0f);
        arpMolhado.setTargetValue (juce::jmin (1.0f, 2.0f * m));

        arpOutput.setSize (2, numSamples, false, false, true);
        arpOutput.clear();
        arpeggiator.process (arpInput.getReadPointer (0), arpOutput.getWritePointer (0), arpOutput.getWritePointer (1), numSamples, midi, arpSettings);

        // O Tap, para os efeitos todos (ver aplicaTap).
        if (const auto status = arpeggiator.getStatus(); status.taps != lastTaps)
        {
            lastTaps = status.taps;
            if (status.bpm > 0.0f)
            {
                pendingTapBpm = status.bpm;
                triggerAsyncUpdate();
            }
        }
        tempoAgora = (float) tempoBpm (bpmDoAnfitriao);
    }

    juce::dsp::AudioBlock<float> block (buffer);
    auto mono = block.getSingleChannelBlock (0);   // a guitarra entra no canal 1
    juce::dsp::ProcessContextReplacing<float> ctx (mono);

    // --- Pedais ---
    inputGain.setGainDecibels (pInput->load());
    inputGain.process (ctx);

    // Medir o ruído grava a entrada crua; depois sai o zumbido da corrente (se o filtro estiver
    // ligado); o gate ouve aqui (a guitarra limpa) e atua à saída do amp (mais abaixo).
    gate.record (mono.getChannelPointer (0), numSamples);
    {
        // Em Auto fica com a corrente que o gate reconheceu (50 ou 60 Hz) com a guitarra parada, e
        // não a larga: com o filtro ligado o gate já não a ouve.
        const int zumbido = (int) rawParam ("hum")->load();
        int hz = zumbido == 1 ? 50 : zumbido == 2 ? 60 : 0;
        if (zumbido == 3)
        {
            hz = humAuto.load (std::memory_order_relaxed);
            if (hz == 0 && (hz = gate.humHz()) != 0)
                humAuto.store (hz, std::memory_order_relaxed);
        }
        humFilter.process (mono.getChannelPointer (0), numSamples, hz);
    }
    {
        fx::NoiseGate::Ajustes g;
        g.on = pGateOn->load() > 0.5f;
        g.limiarDb = pGateThresh->load();
        g.fechoMs = rawParam ("gate_release")->load();
        g.reducao = rawParam ("gate_nr")->load() * 0.01f;
        g.rangeDb = rawParam ("gate_range")->load();
        g.razao = rawParam ("gate_ratio")->load();
        g.holdMs = rawParam ("gate_hold")->load();
        g.automatico = rawParam ("gate_auto")->load() > 0.5f;
        // O arpejador em frente (v0.36) entra antes do amp, e o gate atua à saída do amp: se só
        // ouvisse a guitarra, fechava-se ao parar de tocar e calava o arpejo, que continua sozinho.
        // Com ele em frente, o gate ouve a guitarra e o arpejo (no loop ou no fim entra depois do gate).
        if (arpPos == 0)   // (v0.76: a posição escolhida)
        {
            gateChave.setSize (1, numSamples, false, false, true);
            juce::FloatVectorOperations::add (gateChave.getWritePointer (0), mono.getChannelPointer (0), arpOutput.getReadPointer (0), numSamples);
            gate.detect (gateChave.getReadPointer (0), numSamples, g);
        }
        else
            gate.detect (mono.getChannelPointer (0), numSamples, g);
    }

    // Os pedais em frente, pela ordem do som (ver setPedalOrder): o de sempre é compressor,
    // octaver, fuzz, overdrive, boost, phaser e univibe. O sintetizador antes do amp e o wah entram
    // logo a seguir ao compressor se ele for o primeiro (o som de sempre); senão, à cabeça.
    const auto exprMode = (ExprMode) juce::jlimit (0, 3, (int) pExprMode->load());
    const float pedal = juce::jlimit (0.0f, 1.0f, pExpr->load() * 0.01f);
    const int fuzzQuality = qualidadeEfetiva (pFuzzQuality), odQuality = qualidadeOd();   // v0.34: Normal na poupança (v0.40: Leve no Overdrive)
    // O wah (o pedal de expressão) entra antes do primeiro pedal que não é o compressor, o synth ou o
    // arpejador (o sítio de sempre, logo a seguir ao synth "antes do amp"); sem nenhum, no fim.
    bool wahFeito = false;
    auto entraWah = [&]
    {
        wahFeito = true;
        if (exprMode == ExprMode::parameter)
            applyExpressionTarget (pedal);
        wah.process (mono.getChannelPointer (0), numSamples, exprMode == ExprMode::wah, pedal);
    };
    // O lado estéreo do chorus (vazio até um chorus o fazer).
    chorusSide.setSize (1, numSamples, false, false, true);
    chorusSide.clear();
    // Um pedal da frente (mono), onde quer que esteja (v0.34: também no loop, depois do amp).
    bool noLoop = false;   // (v1.11) em frente do amp o Phaser e o Univibe são mono
    auto correFrente = [&] (int qual)
    {
        switch (qual)
        {
            case pSynth:   // o sintetizador "antes do amp" (v0.36: no seu lugar da ordem): passa pelos pedais e pelo amp
                if (synthActive && synthBeforeAmp)
                    blendSynth (mono.getChannelPointer (0), numSamples, synthNovo ? synthPoliGain : synthPreGain);
                break;
            case pArpejo:   // o arpejador (v0.36): o som dele entra aqui (v0.74: com a mistura)
                misturaArpejo (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, arpPos != 0);
                break;
            case pCompressor:
                igualarComp.antes (mono.getChannelPointer (0), numSamples);
                estavelComp.antes (mono.getChannelPointer (0), numSamples, pCompOn->load() > 0.5f && rawParam ("comp_estavel")->load() > 0.5f);
                compressor.process (mono.getChannelPointer (0), numSamples, pCompOn->load() > 0.5f, (int) rawParam ("comp_modo")->load(),
                                    { pCompSustain->load(), pCompLevel->load(), rawParam ("comp_attack")->load(),
                                      rawParam ("comp_release")->load(), rawParam ("comp_mix")->load() * 0.01f,
                                      rawParam ("comp_filtro")->load(),
                                      std::array<float, 5> { 0.0f, 4.0f, 8.0f, 12.0f, 20.0f }[(size_t) juce::jlimit (0, 4, (int) rawParam ("comp_ratio")->load())] });
                {
                    // (v1.18) O Tom: uma inclinação à saída do pedal (agudos para um lado, graves para o outro, metade); só com o
                    // pedal ligado, e a 5 não mexe em nada (as prateleiras a 0 dB deixam o som tal e qual).
                    const float tom = pCompOn->load() > 0.5f ? (juce::jlimit (0.0f, 10.0f, rawParam ("comp_tom")->load()) - 5.0f) * (compTomMaxDb / 5.0f) : 0.0f;
                    compTomAgudos.process (mono.getChannelPointer (0), numSamples, tom);
                    compTomGraves.process (mono.getChannelPointer (0), numSamples, -0.5f * tom);
                }
                estavelComp.depois (mono.getChannelPointer (0), numSamples, fx::Compressor::dbPorNivel * (pCompLevel->load() - 5.5f));   // (o Nível de origem é o zero)
                if (igualarComp.depois (mono.getChannelPointer (0), numSamples, pCompOn->load() > 0.5f, getSampleRate()))
                    triggerAsyncUpdate();
                break;
            case pOctaver:
            {
                fx::Octaver::Vozes vozes;
                vozes.abaixo = pOctOn->load() > 0.5f;
                const float acimaMix = rawParam ("oct_up_mix")->load();
                const bool acimaTecla = rawParam ("oct_up_on")->load() > 0.5f;
                vozes.acima = (vozes.abaixo && acimaMix > 0.0f) || acimaTecla;
                vozes.corte = false;   // (13/12/2026) o Dry Cut saiu (pedido do utilizador); o parâmetro fica para os estados antigos
                vozes.nivelAbaixo = pOctLevel->load() * 0.01f;
                vozes.nivelAcima = (acimaMix > 0.0f ? acimaMix : rawParam ("oct_up_level")->load()) * 0.01f;
                vozes.direto = pOctDry->load() * 0.01f;
                vozes.modo = (fx::Octaver::Mode) juce::jlimit (0, 1, (int) rawParam ("oct_mode")->load());
                vozes.ataque = rawParam ("oct_ataque")->load() * 0.001f;
                vozes.desafina = rawParam ("oct_detune")->load();
                octaver.process (mono.getChannelPointer (0), numSamples, vozes);
                // (v1.16, pedido do utilizador: «um parâmetro que controle os 200 Hz como se fosse um EQ de 1 banda») O 200 Hz Nudge: um
                // sino a 200 Hz à saída do pedal, só com o pedal ligado (com a oitava abaixo ou a de cima); a 0 dB não mexe em nada.
                octNudge.process (mono.getChannelPointer (0), numSamples,
                                  vozes.abaixo || vozes.acima ? juce::jlimit (-12.0f, 12.0f, rawParam ("oct_nudge")->load()) : 0.0f);
            }
                break;
            case pFuzz:
                if (fuzzDisponivel)   // v0.49: o Fuzz saiu por agora (ver fuzzDisponivel)
                    fuzz.process (mono, pFuzzOn->load() > 0.5f, pFuzzDrive->load(), pFuzzTone->load(), pFuzzLevel->load(), fuzzQuality);
                break;
            case pOverdrive:
            {
                fx::Overdrive::Extras extras;
                extras.diodo = (int) rawParam ("od_diode")->load();
                extras.medios = rawParam ("od_mid")->load();
                extras.mediosHz = rawParam ("od_mid_freq")->load();
                extras.mistura = rawParam ("od_mix")->load() * 0.01f;
                extras.apertoHz = rawParam ("od_tight")->load();
                extras.alimentacao = (int) rawParam ("od_supply")->load();
                // v0.88: os modos de circuito veem a guitarra em volts, pela placa da calibração da
                // entrada (12 dBu enquanto ninguém lá escrever outra).
                extras.voltsFS = fx::Overdrive::voltsDeDbu (interfaceDbu.load());
                extras.corteAgudosHz = rawParam ("od_hicut")->load();
                extras.brilho = rawParam ("od_bright")->load();
                extras.serie = (int) rawParam ("od_series")->load();
                extras.ondeCorta = (int) rawParam ("od_clip")->load();
                extras.ampOp = (int) rawParam ("od_opamp")->load();
                extras.graves = (int) rawParam ("od_lows")->load();
                extras.tipoTom = (int) rawParam ("od_tonetype")->load();
                extras.tomGraves = rawParam ("od_tonebass")->load();
                extras.ganho = (int) rawParam ("od_gain")->load();
                extras.limpoHz = rawParam ("od_cleanlo")->load();
                if (std::abs (extras.brilho - 5.0f) < 0.005f)
                    extras.brilho = 5.0f;
                // O Aperto e a Mistura de origem, exatos (um valor guardado pode chegar com um arredondamento).
                if (std::abs (extras.apertoHz - fx::Overdrive::tightOrigem) < 0.5f)
                    extras.apertoHz = fx::Overdrive::tightOrigem;
                if (extras.mistura > 0.9995f)
                    extras.mistura = 1.0f;
                if (std::abs (extras.medios - 5.0f) < 0.005f)
                    extras.medios = 5.0f;
                const bool odOn = rawParam ("od_on")->load() > 0.5f;
                extras.soloDb = rawParam ("od_solo")->load() > 0.5f ? rawParam ("od_solo_db")->load() : 0.0f;
                float* odDados = mono.getChannelPointer (0);
                igualarOd.antes (odDados, numSamples);   // F6: a medir para igualar o volume: o que entra (antes do pedal)
                const int pilha = juce::roundToInt (rawParam ("od_stack")->load());
                if (const int antesDela = std::exchange (odPilhaSoa, pilha); antesDela >= 0 && antesDela != pilha)
                    odSalto.trocou();
                auto andarA = [&] (float* dd, const fx::Overdrive::Extras& e)
                {
                    overdrive.process (dd, numSamples, odOn, rawParam ("od_drive")->load(), rawParam ("od_tone")->load(),
                                       rawParam ("od_level")->load(), (int) pOdVoice->load(), pOdBass->load(), odQuality, e);
                };
                // F3: o 2.º andar: o modo B com o seu Drive, o Nível a 5 (cada modo acerta o seu volume) e
                // os outros botões do 1.º; os díodos, a série e onde corta ficam os do modo B.
                auto e2 = extras;
                e2.diodo = fx::Overdrive::diodoDoModo;
                e2.serie = fx::Overdrive::serieDoModo;
                e2.ondeCorta = fx::Overdrive::cortaDoModo;
                e2.mistura = 1.0f;
                e2.soloDb = 0.0f;
                auto andarB = [&] (float* dd, bool on)
                {
                    overdrive2.process (dd, numSamples, on, rawParam ("od_drive2")->load(), rawParam ("od_tone")->load(),
                                        5.0f, (int) rawParam ("od_voice2")->load(), pOdBass->load(), odQuality, e2);
                };
                if (pilha == 1)        { andarA (odDados, extras); andarB (odDados, odOn); }
                else if (pilha == 2)   { andarB (odDados, odOn); andarA (odDados, extras); }
                else if (pilha == 3 && odParalelo.size() >= (size_t) numSamples)
                {
                    // Em paralelo: os dois do mesmo som, a meias (-6 dB cada; somados ficam perto do volume de um).
                    std::copy (odDados, odDados + numSamples, odParalelo.data());
                    andarA (odDados, extras);
                    andarB (odParalelo.data(), odOn);
                    for (int i = 0; i < numSamples; ++i)
                        odDados[i] = 0.5f * (odDados[i] + odParalelo[(size_t) i]);
                }
                else
                {
                    andarA (odDados, extras);
                    if (odParalelo.size() >= (size_t) numSamples)
                    {
                        // (desligado: num rascunho, sem mexer no som, com as linhas de atraso a acompanhar)
                        std::copy (odDados, odDados + numSamples, odParalelo.data());
                        andarB (odParalelo.data(), false);
                    }
                }
                odSalto.process (odDados, numSamples);
                if (igualarOd.depois (odDados, numSamples, odOn, getSampleRate()))
                    triggerAsyncUpdate();
            }
                break;
            case pNam:
            {
                // v1.06: o modelo NAM de um pedal, com o motor do Overdrive no modo captura (o som direto espera pelo atraso
                // do modelo; ligar, desligar e trocar de modelo não estalam).
                fx::Overdrive::Extras e;
                e.captura = &capturaOd;
                e.capturaDb = capturaCalibracaoDb();
                e.tipoTom = fx::Overdrive::tomInclinacao;
                auto valor = [this] (const char* id, float neutro, float perto)   // (o de origem, exato: ver o Overdrive)
                {
                    const float v = rawParam (id)->load();
                    return std::abs (v - neutro) < perto ? neutro : v;
                };
                e.mistura = valor ("nam_mix", 100.0f, 0.05f) * 0.01f;
                e.corteAgudosHz = rawParam ("nam_hicut")->load();
                e.brilho = valor ("nam_bright", 5.0f, 0.005f);
                e.medios = valor ("nam_mid", 5.0f, 0.005f);
                e.mediosHz = rawParam ("nam_mid_freq")->load();
                float* d = mono.getChannelPointer (0);
                const bool on = rawParam ("nam_on")->load() > 0.5f;
                igualarNam.antes (d, numSamples);
                const MedeParte mede (*this, partePedalNam);
                pedalNam.process (d, numSamples, on, rawParam ("nam_drive")->load(), valor ("nam_tone", 5.0f, 0.005f),
                                  rawParam ("nam_level")->load(), fx::Overdrive::captura, 5.0f, 0, e);
                if (igualarNam.depois (d, numSamples, on, getSampleRate()))
                    triggerAsyncUpdate();
            }
                break;
            case pBoost:
            {
                const bool boostOn = pBoostOn->load() > 0.5f;
                updateBoost (boostOn, false);
                const float boostDb = boostOn ? pBoostLevel->load() : 0.0f;
                boostGain.setGainDecibels (boostDb);
                processBoostTight (mono.getChannelPointer (0), numSamples, boostOn);
                processBoostFilters (mono.getChannelPointer (0), numSamples);
                boostGain.process (ctx);
                // Acima de 12 dB (o topo de antes) entra aos poucos uma saturação suave, toda aos 24 dB: o
                // Boost a fundo arredonda os picos em vez de os mandar sem fim para o amp. Até aos 12 dB não
                // entra nada (o som de antes, amostra a amostra).
                boostSat.setTargetValue (juce::jlimit (0.0f, 1.0f, (boostDb - 12.0f) / 12.0f));
                // (v1.22) A Cor usa a mesma saturação (direita até ao joelho, redonda depois), com o joelho posto pelo botão e
                // desviado para um lado conforme a voz. A 0 é o que era, amostra a amostra.
                const float cor = boostOn ? juce::jlimit (0.0f, 10.0f, rawParam ("boost_cor")->load()) : 0.0f;
                const bool comCor = cor > 0.0f || boostCorPresenca.isSmoothing() || boostCorPresenca.getCurrentValue() > 0.0f;
                if (comCor)
                {
                    const float presenca = juce::jmin (1.0f, cor);
                    // O joelho da saturação é 0,5: o ganho de entrada põe-no no nível pedido. (Com o Level acima de 12 dB e a
                    // Cor baixa, o joelho de sempre, 0,5, manda.)
                    const float kCor = 0.5f / juce::Decibels::decibelsToGain (boostCorJoelhoDb (cor));
                    const float sat = boostSat.getTargetValue();
                    const float kAlvo = kCor < 1.0f ? kCor + (1.0f - kCor) * sat : kCor;
                    boostCorK.setTargetValue (1.0f + presenca * (kAlvo - 1.0f));
                    boostCorB.setTargetValue (presenca * boostCorDesvio ((int) rawParam ("boost_voz")->load()));
                    boostCorPresenca.setTargetValue (presenca);
                    boostCorGanho.setTargetValue (juce::Decibels::decibelsToGain (boostCorCompensaDb (cor)));
                    auto* d = mono.getChannelPointer (0);
                    for (int i = 0; i < numSamples; ++i)
                    {
                        const float x = d[i], k = boostCorK.getNextValue(), p = boostCorPresenca.getNextValue();
                        // O desvio cresce um pouco com o som (o ponto de trabalho do circuito a fugir com as notas fortes).
                        const float a = std::abs (x * k);
                        boostCorEnv += (a > boostCorEnv ? boostCorAtaque : boostCorLarga) * (a - boostCorEnv);
                        const float b = juce::jmin (0.45f, boostCorB.getNextValue() * (1.0f + 0.8f * juce::jmin (1.0f, boostCorEnv)));
                        const float quanto = juce::jmax (boostSat.getNextValue(), p);
                        float y = boostAtraso + quanto * boostAdaa.process ((double) (x * k + b), boostResiduo, boostResiduoAntiderivada, boostResiduoAntiderivada2) / k;
                        boostAtraso = x;
                        // (saturar mais de um lado deixa uma componente contínua: sai aqui, devagar)
                        boostCorDc += boostCorKDc * (y - boostCorDc);
                        d[i] = (y - p * boostCorDc) * boostCorGanho.getNextValue();
                    }
                }
                else
                {
                    // Anti-aliasing por antiderivada de 2.ª ordem na parte que satura (a 1.ª ordem deixava, a 24 dB,
                    // um seno de 4,5 kHz com aliasing a -38 dB). Atrasa uma amostra: a parte direita (d) atrasa
                    // igual, sempre (o Boost tem uma amostra de atraso fixa, ligado ou não, para não haver saltos).
                    auto* d = mono.getChannelPointer (0);
                    for (int i = 0; i < numSamples; ++i)
                    {
                        const float x = d[i];
                        d[i] = boostAtraso + boostSat.getNextValue() * boostAdaa.process ((double) x, boostResiduo, boostResiduoAntiderivada, boostResiduoAntiderivada2);
                        boostAtraso = x;
                    }
                    boostCorEnv = boostCorDc = 0.0f;
                }
                // Os Agudos (a 5 não mexem em nada). v0.51: ±12 dB a 1,2 kHz (eram ±10 dB a 3,2 kHz, que
                // o amp e a coluna quase não deixavam ouvir).
                boostAgudos.process (mono.getChannelPointer (0), numSamples,
                                     boostOn ? (juce::jlimit (0.0f, 10.0f, pBoostTreble->load()) - 5.0f) * agudosDbPorPasso : 0.0f);
                boostGraves.process (mono.getChannelPointer (0), numSamples,
                                     boostOn ? (juce::jlimit (0.0f, 10.0f, rawParam ("boost_graves")->load()) - 5.0f) * agudosDbPorPasso : 0.0f);
                break;
            }
            case pPhaser:   // (v0.36: no loop, antes do chorus; até à v0.35, o último em frente)
                currentPhaserHz = movimentoHz ("phaser_sync", "phaser_rate", hostBpmNow);
                estavelPhaser.antes (mono.getChannelPointer (0), numSamples, rawParam ("phaser_on")->load() > 0.5f && rawParam ("phaser_estavel")->load() > 0.5f,
                                     noLoop && numOut >= 2 ? chorusSide.getReadPointer (0) : nullptr);
                phaser.process (mono.getChannelPointer (0), noLoop && numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr, numSamples, rawParam ("phaser_on")->load() > 0.5f,
                                currentPhaserHz.load(), rawParam ("phaser_depth")->load() * 0.01f,
                                rawParam ("phaser_fb")->load() * 0.01f,
                                fx::Phaser::opcoesAndares[(size_t) juce::jlimit (0, 3, (int) rawParam ("phaser_andares")->load())],
                                rawParam ("phaser_centro")->load(), rawParam ("phaser_largura")->load() * 0.01f, rawParam ("phaser_cor")->load() * 0.01f,
                                (int) rawParam ("phaser_modo")->load());
                estavelPhaser.depois (mono.getChannelPointer (0), numSamples, 0.0f, noLoop && numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr);
                break;
            case pUnivibe:   // a seguir ao Phaser (v0.25)
                currentUnivibeHz = movimentoHz ("univibe_sync", "univibe_rate", hostBpmNow);
                estavelUnivibe.antes (mono.getChannelPointer (0), numSamples, rawParam ("univibe_on")->load() > 0.5f && rawParam ("univibe_estavel")->load() > 0.5f,
                                      noLoop && numOut >= 2 ? chorusSide.getReadPointer (0) : nullptr);
                univibe.process (mono.getChannelPointer (0), noLoop && numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr, numSamples, rawParam ("univibe_on")->load() > 0.5f,
                                 (int) rawParam ("univibe_mode")->load(), currentUnivibeHz.load(),
                                 rawParam ("univibe_depth")->load() * 0.01f, rawParam ("univibe_level")->load(), rawParam ("univibe_largura")->load() * 0.01f, rawParam ("univibe_cor")->load() * 0.01f,
                                 (int) rawParam ("univibe_modelo")->load());
                estavelUnivibe.depois (mono.getChannelPointer (0), numSamples, juce::Decibels::gainToDecibels (fx::Univibe::levelGain (rawParam ("univibe_level")->load())), noLoop && numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr);
                break;
            case pAutoWah:   // v0.34
            {
                auto v = [this] (const char* id) { return rawParam (id)->load(); };
                fx::AutoWah::Ajustes aw;
                aw.sensibilidade = v ("awah_sens");
                aw.baseHz = v ("awah_freq");
                aw.alcance = v ("awah_range");
                aw.q = v ("awah_q");
                aw.ataqueMs = v ("awah_attack");
                aw.libertacaoMs = v ("awah_release");
                aw.desce = v ("awah_dir") > 0.5f;
                aw.tipo = (int) v ("awah_type");
                aw.mistura = v ("awah_mix") * 0.01f;
                aw.cor = v ("awah_cor") * 0.01f;
                aw.estavel = v ("awah_estavel") > 0.5f;
                aw.nivel = v ("awah_level");
                aw.controlo = v ("awah_controlo") < 0.5f ? fx::AutoWah::palheta : v ("awah_controlo") > 6.5f ? fx::AutoWah::fotocelula : fx::AutoWah::lfo;
                aw.lfoHz = autoWahHz (hostBpmNow);
                aw.pelaGuitarra = noLoop;   // (v1.16) no loop segue a guitarra, não o som que vem do amp
                autoWah.process (mono.getChannelPointer (0), noLoop ? chorusSide.getWritePointer (0) : nullptr, numSamples, v ("awah_on") > 0.5f, aw);   // (v1.23) o lado também
                wahAbertura.store (autoWah.getAberturaAgora(), std::memory_order_relaxed);
                break;
            }
            case pPitch:   // v0.34; v1.12: saiu (ver pitchDisponivel)
                if (! pitchDisponivel)
                    break;
                pitchShifter.segundaVoz (rawParam ("pitch_v2")->load() > 0.5f, rawParam ("pitch_semi2")->load());
                pitchShifter.process (mono.getChannelPointer (0), numSamples, rawParam ("pitch_on")->load() > 0.5f,
                                      rawParam ("pitch_semi")->load(), rawParam ("pitch_cents")->load(),
                                      rawParam ("pitch_mix")->load() * 0.01f);
                break;
        }
    };
    // Um pedal do loop (EQ paramétrico, chorus, tremolo, flanger, slicer), onde quer que esteja
    // (v0.34: também em frente, antes do amp). O chorus e o flanger fazem o lado estéreo
    // ("chorusSide"); o tremolo e o slicer tratam dos dois.
    auto correLoop = [&] (int qual)
    {
        if (qual == pParamEq)
        {
            // --- EQ paramétrico: o primeiro pedal do loop (v0.25) ---
            {
                fx::ParametricEq::Settings peq;
                auto v = [this] (const char* id) { return rawParam (id)->load(); };
                peq.hpHz = v ("peq_hp");
                peq.lowHz = v ("peq_low_freq");
                peq.lowDb = v ("peq_low_gain");
                peq.midHz = v ("peq_mid_freq");
                peq.midDb = v ("peq_mid_gain");
                peq.midQ = v ("peq_mid_q");
                peq.mid2Hz = v ("peq_mid2_freq");
                peq.mid2Db = v ("peq_mid2_gain");
                peq.mid2Q = v ("peq_mid2_q");
                peq.highHz = v ("peq_high_freq");
                peq.highDb = v ("peq_high_gain");
                peq.lpHz = v ("peq_lp");
                peq.corte24 = v ("peq_24db") > 0.5f ? 1.0f : 0.0f;
                peq.midDin = v ("peq_mid_din") * 0.01f;
                peq.mid2Din = v ("peq_mid2_din") * 0.01f;
                peq.inclinaDb = v ("peq_inclina");
                peq.nivelDb = v ("peq_level");
                escutaEq.junta (mono.getChannelPointer (0), numSamples);
                parametricEq.process (mono.getChannelPointer (0), numSamples, v ("peq_on") > 0.5f, peq);
            }
        }
        else if (qual == pChorus)
        {
            // --- Chorus estéreo (antes do delay) ---
            // Duas vozes com LFOs diferentes: a soma fica no canal do meio (mono, onde continua a cadeia)
            // e a diferença ("lado") separa a esquerda da direita no fim: L = meio + lado, R = meio - lado.
            // Ligar o chorus: as linhas de atraso tinham som velho (de quando estava ligado) ou nada, e a
            // rampa de entrada apanhava o salto de um para o outro (um estalo). Agora recomeçam limpas e
            // enchem-se 15 ms com o som de agora antes de a rampa começar.
            const bool chorusQuer = pChorusOn->load() > 0.5f;
            if (! chorusQuer)
                chorusEnche = -1;
            else if (! chorusBypass.isActive() && chorusEnche < 0)
            {
                chorus.reset();
                chorusRight.reset();
                chorusLargo.reset();
                chorusEnche = (int) ((rawParam ("chorus_modo")->load() > 0.5f ? 0.025 : 0.015) * currentSampleRate);   // (o Largo tem vozes mais atrás)
            }
            chorusBypass.setOn (chorusQuer && chorusEnche <= 0);
            if (chorusBypass.isActive() || chorusEnche > 0)
            {
                const float depth = 0.05f + 0.6f * pChorusDepth->load() * 0.01f;
                currentChorusHz = movimentoHz ("chorus_sync", "chorus_rate", hostBpmNow);
                const float chorusHz = currentChorusHz.load();
                // A voz da direita anda um pouco desencontrada, para alargar; a tempo, a metade da velocidade, que também cai no compasso.
                const bool chorusATempo = rawParam ("chorus_sync")->load() > 0.5f;
                chorus.setRate (chorusHz);
                chorus.setDepth (depth);
                chorusRight.setRate (chorusHz * (chorusATempo ? 0.5f : 1.13f));
                chorusRight.setDepth (depth);
                chorusDry.setSize (1, numSamples, false, false, true);
                chorusEsq.setSize (3, numSamples, false, false, true);
                chorusEsq.copyFrom (2, 0, chorusSide, 0, 0, numSamples);   // (v1.11) o estéreo que já vem de trás (um Phaser aberto) passa com o direto
                chorusDry.copyFrom (0, 0, buffer, 0, 0, numSamples);
                // (v1.11) O modo: o que entra enche primeiro as linhas de atraso (25 ms, sem se ouvir) e só depois as vozes passam de um para o
                // outro, em 30 ms. Fora das trocas só trabalha o que se ouve.
                const bool largoQuer = rawParam ("chorus_modo")->load() > 0.5f;
                if (chorusEnche > 0)
                {
                    chorusLargoMix.setCurrentAndTargetValue (largoQuer ? 1.0f : 0.0f);
                    chorusModoEspera = 0;
                }
                else if (largoQuer == (chorusLargoMix.getTargetValue() > 0.5f))
                    chorusModoEspera = 0;
                else if (chorusModoEspera > 0)
                {
                    chorusModoEspera = juce::jmax (0, chorusModoEspera - numSamples);
                    if (chorusModoEspera == 0)
                        chorusLargoMix.setTargetValue (largoQuer ? 1.0f : 0.0f);
                }
                else if (! chorusLargoMix.isSmoothing())
                {
                    if (largoQuer)
                        chorusLargo.reset();
                    else
                    {
                        chorus.reset();
                        chorusRight.reset();
                    }
                    chorusModoEspera = (int) (0.025 * currentSampleRate);
                }
                const bool aTrocar = chorusLargoMix.isSmoothing() || chorusModoEspera > 0;
                const bool haLargo = chorusLargoMix.getCurrentValue() > 0.0f || aTrocar;
                const bool haClassico = chorusLargoMix.getCurrentValue() < 1.0f || aTrocar;
                if (haLargo)
                    chorusLargo.process (chorusDry.getReadPointer (0), chorusEsq.getWritePointer (0), chorusEsq.getWritePointer (1), numSamples, chorusHz,
                                         pChorusDepth->load() * 0.01f, chorusATempo, rawParam ("chorus_cor")->load() * 0.01f,
                                         (int) rawParam ("chorus_modo")->load(), rawParam ("chorus_lowcut")->load());
                chorusSide.copyFrom (0, 0, buffer, 0, 0, numSamples);
                if (haClassico)
                {
                    chorus.process (ctx);
                    juce::dsp::AudioBlock<float> sideBlock (chorusSide);
                    juce::dsp::ProcessContextReplacing<float> sideCtx (sideBlock);
                    chorusRight.process (sideCtx);
                }
                if (haLargo)
                {
                    auto *e = mono.getChannelPointer (0), *dd = chorusSide.getWritePointer (0);
                    const float *le = chorusEsq.getReadPointer (0), *ld = chorusEsq.getReadPointer (1);
                    const float forca = 1.0f + 0.5f * (1.0f - pChorusMix->load() * 0.01f) * (1.0f + rawParam ("chorus_cor")->load() * 0.01f);   // com pouca Mistura as vozes ouvem-se na mesma
                    const float passo = (forca - chorusForca) / (float) numSamples;
                    for (int i = 0; i < numSamples; ++i)
                    {
                        const float m = chorusLargoMix.getNextValue();
                        chorusForca += passo;
                        e[i] += m * (chorusForca * le[i] - e[i]);
                        dd[i] += m * (chorusForca * ld[i] - dd[i]);
                    }
                }

                auto* d = mono.getChannelPointer (0);
                auto* side = chorusSide.getWritePointer (0);
                const auto *dry = chorusDry.getReadPointer (0), *ladoDeTras = chorusEsq.getReadPointer (2);
                if (chorusEnche > 0)
                    chorusMixNow.setCurrentAndTargetValue (pChorusMix->load() * 0.01f);
                else
                    chorusMixNow.setTargetValue (pChorusMix->load() * 0.01f);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float a = d[i], b = side[i], mix = chorusMixNow.getNextValue();
                    const float mid = dry[i] * (1.0f - 0.5f * mix) + 0.5f * (a + b) * mix;
                    const float m = chorusBypass.next();
                    d[i] = dry[i] + m * (mid - dry[i]);
                    side[i] = ladoDeTras[i] * (1.0f - m * 0.5f * mix) + m * 0.5f * (a - b) * mix;
                }
            }
            if (chorusEnche > 0)
                chorusEnche = juce::jmax (0, chorusEnche - numSamples);
        }
        else if (qual == pFlanger)
        {
            // --- Flanger (v0.34): estéreo se a saída o for (a esquerda e a direita, meio ± lado). Em
            // frente fica mono (o lado que faz não passa o amp). v0.99: saiu (ver flangerDisponivel). ---
            auto v = [this] (const char* id) { return rawParam (id)->load(); };
            if (flangerDisponivel)
                flanger.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, v ("flanger_on") > 0.5f,
                             numOut >= 2, flangerHz (hostBpmNow), v ("flanger_depth") * 0.01f, v ("flanger_fb") * 0.01f,
                             v ("flanger_delay"), v ("flanger_mix") * 0.01f);
        }
        else if (qual == pSlicer)
        {
            // --- Slicer (v0.34): os cortes a tempo, no meio e no lado ---
            auto v = [this] (const char* id) { return rawParam (id)->load(); };
            // (v1.08) Preso ao compasso da DAW a tocar ou do metrónomo (com o mesmo andamento); senão, a 1.ª palhetada depois de
            // uma pausa recomeça o padrão.
            const double andamento = tempoBpm (hostBpmNow), porPasso = slicerPassoHz (hostBpmNow) * 60.0 / juce::jmax (1.0, andamento);
            double tempoAgora = std::abs (bpmDoAnfitriao - andamento) < 0.5 ? temposDoAnfitriao : -1.0;
            if (tempoAgora < 0.0 && (bpmDoAnfitriao <= 0.0 || arpeggiator.getStatus().bpm > 0.0f))   // o andamento é o do metrónomo
                tempoAgora = metronome.posicao (andamento);
            if (tempoAgora >= 0.0)
                slicer.prende (tempoAgora * porPasso);
            if (v ("slicer_ao_tocar") > 0.5f)
                slicer.ouveGuitarra (arpInput.getReadPointer (0), numSamples, autoWah.getForca());
            const bool meuPadrao = v ("slicer_meu") > 0.5f;
            if (meuPadrao)
            {
                static constexpr float volumes[] = { 1.0f, 0.5f, 0.2f, 0.0f };   // cheio, meio (−6 dB), baixo (−14 dB), mudo
                fx::Slicer::Niveis niveis;
                for (size_t i = 0; i < niveis.size(); ++i)
                    niveis[i] = volumes[juce::jlimit (0, 3, (int) pSlicerPassos[i]->load())];
                slicer.setMeu (niveis);
            }
            slicer.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, v ("slicer_on") > 0.5f,
                            slicerPassoHz (hostBpmNow), meuPadrao ? fx::Slicer::meu : (int) v ("slicer_pattern"), v ("slicer_depth") * 0.01f, v ("slicer_smooth"),
                            (int) v ("slicer_forma"), numOut >= 2 ? v ("slicer_estereo") * 0.01f : 0.0f,
                            { v ("slicer_duty") * 0.01f, v ("slicer_filtro") * 0.01f, v ("slicer_balanco") * 0.01f, v ("slicer_estavel") > 0.5f });
            slicerPasso = slicer.isActive() ? slicer.getPasso() : -1;
        }
        else
        {
            // --- Tremolo (no loop, depois do chorus: o estéreo treme junto) ---
            // (o andamento da DAW é o do bloco anterior: só se sabe mais abaixo, com o arpejador)
            currentTremoloHz = tremoloHz (hostBpmNow);
            tremolo.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples,
                             rawParam ("trem_on")->load() > 0.5f, currentTremoloHz.load(),
                             rawParam ("trem_depth")->load() * 0.01f,
                             (int) rawParam ("trem_wave")->load(),
                             (int) rawParam ("trem_modo")->load(),
                             rawParam ("trem_simetria")->load() * 0.01f, rawParam ("trem_dinamica")->load() * 0.01f);
        }
    };
    auto correPedal = [&] (int qual)
    {
        if (qual == pParamEq || qual == pChorus || qual == pFlanger || qual == pSlicer || qual == pTremolo)
            correLoop (qual);
        else
            correFrente (qual);
    };
    // (v0.76) Com o arpejo em frente mas o pedal noutra fila (mudado pela posição), entra à cabeça.
    if (arpPos == 0 && ! arpNaFila[0])
        misturaArpejo (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, false);
    autoWah.ouveGuitarra (mono.getChannelPointer (0), numSamples);   // (v1.08) a força da guitarra, igual em todos os patches
    for (int k = 0; k < ordem.n[0]; ++k)
    {
        const int qual = ordem.lista[0][(size_t) k];
        if (qual == pArpejo && arpPos != 0)
            continue;   // (v0.76) o arpejo entra no loop ou em POST
        if (! wahFeito && qual != pCompressor && qual != pSynth && qual != pArpejo)
            entraWah();
        correPedal (qual);
    }
    if (! wahFeito)
        entraWah();
    aplicaGanhoOrdem (0, mono.getChannelPointer (0), nullptr, numSamples);

    // EQ gráfico de 5 ou 10 bandas: em frente do amp (aqui, o último antes do modelo), no loop
    // (mais abaixo, depois do modelo) ou em POST (no fim de tudo, estéreo), conforme o "geq_pos".
    // Mudar de sítio: o EQ cala-se (a rampa do bypass) onde está e volta a entrar no sítio novo.
    bool eqLigado = rawParam ("geq_on")->load() > 0.5f;
    {
        const int eqQuer = juce::jlimit (0, 2, (int) rawParam ("geq_pos")->load());
        if (eqQuer != eqPosSoa)
        {
            if (! graphicEq.isActive() && ! graphicEqR.isActive())
            {
                eqPosSoa = eqQuer;
                graphicEq.reset();
                graphicEqR.reset();
            }
            else
                eqLigado = false;
        }
    }
    auto correEq = [this, numSamples, eqLigado] (float* dados, fx::GraphicEq& eq)
    {
        const int modo = eqModo();
        fx::GraphicEq::Gains gains {};
        for (int b = 0; b < fx::GraphicEq::bandCount (modo); ++b)
            gains[(size_t) b] = params.getRawParameterValue (eqBandaId (modo, b))->load();
        eq.process (dados, numSamples, eqLigado, modo, gains, rawParam ("geq_level")->load(), rawParam ("geq_exato")->load() > 0.5f);
    };
    if (eqPosSoa == 1)
        correEq (mono.getChannelPointer (0), graphicEq);

    // --- Amp: o modelo NAM do canal. Sem modelo, a guitarra passa direta (DI). ---
    // Ao trocar de canal, o que sai continua a tocar durante namFadeLength amostras e cruza-se com
    // o que entra: à saída dos modelos (aqui) e à saída das IR (mais abaixo). A IR do canal que
    // entra começa limpa, sem restos de quando tocou antes.
    const int amp = juce::jlimit (0, numAmps - 1, (int) pAmp->load());
    if (amp != lastCabAmp)
    {
        convolutions[(size_t) amp].reset();
        cabineMix[(size_t) amp] = -1.0f;   // o crossfade é o do canal
        if (namJaTocou && lastCabAmp >= 0)
        {
            canalSaindo = lastCabAmp;
            canalFade = namFadeLength;
        }
        lastCabAmp = amp;
    }
    const int saindo = canalFade > 0 ? canalSaindo : -1;
    const int n = juce::jmin (numSamples, (int) canalSaida.size());
    apanhaModelos (amp, saindo);
    float* d = mono.getChannelPointer (0);
    if (saindo >= 0)
        std::copy (d, d + n, canalSaida.data());
    // v0.77: com o gate fechado de todo há mais de namDormirS (e ainda neste bloco), o modelo não
    // corre: o que daria sairia a -70 dB. Sai silêncio e o gate não aprende o chiado deste bloco.
    // Não dorme a meio de uma troca de canal ou de modelo. Ao abrir, o modelo continua de onde
    // ficou (a história dele é o ruído de antes de dormir, ao mesmo nível do de agora).
    const bool fechado = gate.fechadoNoBloco (numSamples);
    const bool dormir = namPodeDormir && fechado && saindo < 0 && namCanais[(size_t) amp].fade == 0
                        && namCanais[(size_t) amp].atual != nullptr
                        && gateFechadoAmostras >= (int64_t) (namDormirS * getSampleRate());
    gateFechadoAmostras = fechado ? gateFechadoAmostras + numSamples : 0;
    if (dormir)
    {
        std::fill (d, d + numSamples, 0.0f);
        namBlocosDormidos.fetch_add (1, std::memory_order_relaxed);
    }
    const bool modelo = dormir || [&] { const MedeParte mede (*this, parteAmp); return processNam (d, numSamples, amp); }();
    bool modeloSaindo = false;
    if (saindo >= 0)
    {
        const MedeParte mede (*this, parteAmp);
        modeloSaindo = processNam (canalSaida.data(), n, saindo);
        for (int i = 0; i < n; ++i)
        {
            // Cosseno levantado, como nas trocas de modelo: a soma dos ganhos é sempre 1.
            const int falta = canalFade - i;
            const float t = falta <= 0 ? 1.0f : 1.0f - (float) falta / (float) namFadeLength;
            const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
            canalGanho[(size_t) i] = g;
            d[i] = g * d[i] + (1.0f - g) * canalSaida[(size_t) i];
        }
    }
    namJaTocou = true;
    {
        // v0.61: um modelo NAM pode deixar uma tensão contínua à saída (medido: -52 dBFS num modelo
        // de ganho alto, com silêncio à entrada). Sai aqui, como no leitor de referência (passa-alto
        // de 5 Hz). Sem modelo não atua.
        const float alvo = (modelo || modeloSaindo) ? 1.0f : 0.0f;
        if (dormir)
        {
            // A dormir: o filtro fica como estava (o modelo, ao acordar, volta com a mesma tensão).
        }
        else if (alvo == 0.0f && dcMistura == 0.0f)
        {
            // Parado: o estado fica a acompanhar o som (saída igual à entrada, ou seja, sem tensão
            // contínua nenhuma por tirar), para entrar sem salto nem balanço.
            dcX1 = dcY1 = d[numSamples - 1];
        }
        else
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = d[i];
                dcY1 = x - dcX1 + dcCoef * dcY1;
                dcX1 = x;
                dcMistura = alvo > dcMistura ? juce::jmin (alvo, dcMistura + dcPasso) : juce::jmax (alvo, dcMistura - dcPasso);
                d[i] = x + dcMistura * (dcY1 - x);
            }
    }
    if (dormir)
        gate.silencia (d, numSamples);
    else
        gate.apply (d, numSamples);   // o chiado do modelo e dos pedais sai com o gate fechado
    if (modelo || modeloSaindo)
    {
        // O modelo já traz o tonestack e o power amp do amplificador: só um equalizador neutro.
        updateToneStack (false);
        processToneStack (d, numSamples);
    }

    // EQ gráfico no loop (o de sempre): entre o amp e a cabine.
    if (eqPosSoa == 0)
        correEq (d, graphicEq);

    // A cadeia do loop (o corpo de sempre; v0.96: corre aqui ou antes da coluna, ver loopAntesSoa).
    // Devolve se o arpejo fica para o fim do loop.
    bool caudaDepois = false;
    bool ladoDoSynth = false;   // (v1.26) o Synth polifónico, ao lado do amp, entra no loop já em estéreo
    auto correCadeiaLoop = [&]
    {
        if (! ladoDoSynth)
            chorusSide.clear();
        noLoop = true;   // daqui em diante há dois lados
        bool estereo = ladoDoSynth, arpNoFim = false;
        for (int k = 0; k < ordem.n[1]; ++k)
        {
            const int qual = ordem.lista[1][(size_t) k];
            if (qual == pArpejo && arpPos != 1)
                continue;   // (v0.76) o arpejo entra em frente ou em POST
            if (qual == pArpejo && k == ordem.n[1] - 1)
            {
                arpNoFim = true;   // o último do loop: entra depois do pedal de volume, como até à v0.35
                continue;
            }
            // Um pedal mono (pedalMono) depois do chorus ou do flanger soma o estéreo. (v1.11: o Phaser e o Univibe já não o são no loop.)
            const bool soma = estereo && qual != pSynth && qual != pArpejo && qual < numPedaisFrente;
            if (soma)
                chorusSide.clear();
            correPedal (qual);
            estereo = estereo || qual == pChorus || (qual == pPhaser && phaser.isActive() && rawParam ("phaser_largura")->load() > 0.0f)
                  || (qual == pUnivibe && univibe.isActive() && rawParam ("univibe_largura")->load() > 0.0f) || (qual == pFlanger && flangerDisponivel)
                  || (qual == pSlicer && slicer.isActive() && rawParam ("slicer_estereo")->load() > 0.0f)   // v0.96
                  || (qual == pTremolo && tremolo.isActive() && (int) rawParam ("trem_modo")->load() == 1);
        }
        if (arpPos == 1 && ! arpNaFila[1])
            arpNoFim = true;   // (v0.76) no loop pela posição, sem lugar na fila: no fim, como os de antes
        // (v0.96) A cauda do lado na coluna, depois de o loop passar para depois dela: soa até ao fim.
        if (caudaDepois)
            chorusSide.addFrom (0, 0, ladoCauda, 0, 0, numSamples);
        aplicaGanhoOrdem (1, mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples);
        return arpNoFim;
    };
    const bool arpNoFimAntes = loopAntesSoa && correCadeiaLoop();

    // A cabine do canal (a IR): só com um modelo a soar, e menos se o modelo já traz a cabine
    // (ver processaCabine). (v0.96) Com o loop antes da coluna, o lado estéreo também passa por ela,
    // enquanto há lado ou a cauda dele soa (ladoResta); depois do loop passar para depois da coluna, a
    // cauda que falta sai aqui (o lado entra a zeros) e junta-se ao lado no fim do loop.
    float* lado = nullptr;
    if (numOut >= 2)
    {
        if (loopAntesSoa)
        {
            auto* s = chorusSide.getWritePointer (0);
            if (juce::FloatVectorOperations::findMaximum (s, numSamples) > 0.0f
                || juce::FloatVectorOperations::findMinimum (s, numSamples) < 0.0f)
                ladoResta = (int) (ladoCaudaS * currentSampleRate) + numSamples;
            if (ladoResta > 0)
                lado = s;
        }
        else if (ladoResta > 0)
        {
            ladoCauda.clear (0, 0, numSamples);
            lado = ladoCauda.getWritePointer (0);
            caudaDepois = true;
        }
    }
    coneColuna.process (d, numSamples, rawParam ("cab_cone")->load() * 0.01f);   // (v1.23) o altifalante, antes do microfone
    if (saindo >= 0)
    {
        // A cabine do canal que sai, sobre o mesmo som, e o crossfade entre as duas.
        irSaida.copyFrom (0, 0, d, n);
        float* ladoSaindo = nullptr;
        if (lado != nullptr)
        {
            irSaidaLado.copyFrom (0, 0, lado, n);
            ladoSaindo = irSaidaLado.getWritePointer (0);
        }
        const MedeParte mede (*this, parteColuna);
        processaCabine (saindo, modeloSaindo, irSaida.getWritePointer (0), n, ladoSaindo);
        processaCabine (amp, modelo, d, numSamples, lado);
        const float* s = irSaida.getReadPointer (0);
        for (int i = 0; i < n; ++i)
            d[i] = canalGanho[(size_t) i] * d[i] + (1.0f - canalGanho[(size_t) i]) * s[i];
        if (lado != nullptr)
            for (int i = 0; i < n; ++i)
                lado[i] = canalGanho[(size_t) i] * lado[i] + (1.0f - canalGanho[(size_t) i]) * ladoSaindo[i];
        canalFade = juce::jmax (0, canalFade - n);
    }
    else
    {
        const MedeParte mede (*this, parteColuna);
        processaCabine (amp, modelo, d, numSamples, lado);
    }
    if (lado != nullptr)
        ladoResta = juce::jmax (0, ladoResta - numSamples);

    cortesColuna.process (d, loopAntesSoa ? chorusSide.getWritePointer (0) : nullptr, numSamples, rawParam ("cab_lowcut")->load(), rawParam ("cab_highcut")->load());
    // (só com um amp a soar: sem modelo, a guitarra passa como está. O lado é o que passou pela coluna, com a cauda que sai depois do loop mudar de sítio)
    corpoColuna.process (d, lado, numSamples, modelo ? rawParam ("cab_corpo")->load() * 0.01f : 0.0f,
                         cabineMix[(size_t) amp] > 0.5f ? corpoDaIr[(size_t) amp].load() : corpoDoNam[(size_t) amp].load());

    // (v1.19) O outboard: a seguir à coluna e antes do Master (o que se empurra o aparelho não muda com o Master). Aqui o som é
    // mono; com o loop antes da coluna há um lado estéreo, que passa ao lado do outboard (como passa ao lado do amp).
    {
        const MedeParte mede (*this, parteOutboard);
        processaOutboards (mono.getChannelPointer (0), numSamples);
    }

    outputGain.setGainDecibels (pMaster->load());
    if (loopAntesSoa)
    {
        // O Master também no lado (antes da coluna o lado já existe aqui).
        float* doisCanais[] { mono.getChannelPointer (0), chorusSide.getWritePointer (0) };
        juce::dsp::AudioBlock<float> bloco2 (doisCanais, 2, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> ctx2 (bloco2);
        outputGain.process (ctx2);
    }
    else
        outputGain.process (ctx);

    if (synthActive && ! synthBeforeAmp && synthNovo && ! loopAntesSoa)
    {
        chorusSide.clear();
        ladoDoSynth = numOut >= 2;
    }
    if (synthActive && ! synthBeforeAmp)
        blendSynth (mono.getChannelPointer (0), numSamples, synthNovo ? synthPoliGain : synthSideGain, synthNovo && numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr);   // limpo, ao lado do amp

    // --- Os pedais do loop, pela ordem do som (v0.29; o de sempre é EQ paramétrico, chorus,
    // tremolo, flanger e slicer, e v0.34: também os da frente que vieram para cá). O lado estéreo que
    // um chorus ou um flanger em frente fez não passa o amp (mono). Um pedal da frente depois do
    // chorus ou do flanger (os que fazem o estéreo) é mono: soma o estéreo (L + R) / 2, que é o
    // meio, e o lado acaba ali, como num pedal mono a sério. O tremolo e o slicer tratam o meio e o
    // lado por igual: o estéreo passa. ---
    const bool arpNoFim = loopAntesSoa ? arpNoFimAntes : correCadeiaLoop();

    // --- (v1.23) A dobra e a sala: depois do loop e antes do looper, do delay e do reverb. Em mono só a sala. ---
    {
        auto* meio = mono.getChannelPointer (0);
        auto* aoLado = numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr;
        dobraColuna.process (meio, aoLado, numSamples, rawParam ("cab_dobra")->load() * 0.01f);
        salaColuna.process (meio, aoLado, numSamples, rawParam ("cab_sala")->load() * 0.01f);
    }

    // --- Pedal de volume ---
    exprVolume.setTargetValue (exprMode == ExprMode::volume ? pedal * pedal : 1.0f);   // curva de volume suave
    if (exprVolume.isSmoothing() || exprVolume.getTargetValue() < 1.0f)
    {
        auto* d = mono.getChannelPointer (0);
        auto* side = chorusSide.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = exprVolume.getNextValue();
            d[i] *= g;
            side[i] *= g;
        }
    }

    // --- Arpejador no fim do loop (os estados de antes): entra aqui, depois do pedal de volume, como
    // sempre entrou. Noutro lugar já entrou na cadeia. ---
    hostBpmNow = bpmDoAnfitriao;   // (as sincronias do tremolo e afins usaram o do bloco anterior, como antes)
    if (arpNoFim)
        misturaArpejo (buffer.getWritePointer (0), chorusSide.getWritePointer (0), numSamples, true);

    // --- Looper (grava o som do amp e do arpejo; o delay e o reverb ficam por cima) ---
    looper.setHalfSpeed (rawParam ("loop_half")->load() > 0.5f);
    looper.setAoContrario (rawParam ("loop_reverse")->load() > 0.5f);
    looper.setDesgaste (rawParam ("loop_desgaste")->load() * 0.01f);
    looper.setSaida (rawParam ("loop_saida")->load());
    looper.setTempo (rawParam ("loop_quant")->load() > 0.5f ? tempoBpm (hostBpmNow) : 0.0);
    looper.process (mono.getChannelPointer (0), numOut >= 2 ? chorusSide.getWritePointer (0) : nullptr, numSamples, dbGain (pLoopLevel->load()));

    // --- Efeitos ---
    currentDelayMs = delayTimeMs (hostBpmNow);

    // Daqui para a frente, estéreo: o meio nos dois canais, mais e menos o lado do chorus.
    for (int ch = 1; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
    if (numOut >= 2)
    {
        buffer.addFrom (0, 0, chorusSide, 0, 0, numSamples);
        buffer.addFrom (1, 0, chorusSide, 0, 0, numSamples, -1.0f);
    }
    processDelay (buffer, numOut, numSamples);   // (v0.62) um só delay, já em estéreo

    processReverb (buffer, juce::jmin (numOut, 2), numSamples);

    // EQ gráfico em POST: o EQ de tudo (v0.29), depois do delay e do reverb (a cauda também) e
    // antes do limitador. Em estéreo, o mesmo EQ em cada lado.
    if (eqPosSoa == 2)
    {
        correEq (buffer.getWritePointer (0), graphicEq);
        if (numOut >= 2)
            correEq (buffer.getWritePointer (1), graphicEqR);
    }

    // (v0.76) Arpejo em POST: no fim de tudo, limpo (sem amp, delay nem reverb), igual nos dois lados.
    if (arpPos == 2)
    {
        // (v0.84) O arpejo em estéreo: cada lado no seu; com uma só saída, a média.
        const float* a = arpOutput.getReadPointer (0);
        const float* b = arpOutput.getReadPointer (1);
        float* esq = buffer.getWritePointer (0);
        float* dir = numOut >= 2 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < numSamples; ++i)
        {
            const float seco = arpSeco.getNextValue(), molhado = arpMolhado.getNextValue();
            if (dir != nullptr)
            {
                esq[i] = esq[i] * seco + a[i] * molhado;
                dir[i] = dir[i] * seco + b[i] * molhado;
            }
            else
                esq[i] = esq[i] * seco + 0.5f * (a[i] + b[i]) * molhado;
        }
    }

    // (v1.05) O Output: o volume de tudo o que sai, igual nos três canais. Antes da proteção, para ela contar com ele.
    saidaGanho.setTargetValue (dbGain (pSaida->load()));
    const float saidaMet = saidaGanho.getTargetValue();   // o metrónomo entra mais abaixo, com o mesmo volume
    if (saidaGanho.isSmoothing())
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = saidaGanho.getNextValue();
            for (int ch = 0; ch < juce::jmin (numOut, 2); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    else if (saidaMet != 1.0f)
        for (int ch = 0; ch < juce::jmin (numOut, 2); ++ch)
            buffer.applyGain (ch, 0, numSamples, saidaMet);

    // Proteção dos ouvidos e das colunas: abaixo de 0,9 (cerca de -1 dB) não mexe em nada;
    // acima disso arredonda suavemente, e a saída nunca passa de 1,0. Importante com modelos
    // NAM sem informação de volume, que podem sair muito altos.
    bool limited = false;   // o limitador teve de atuar neste bloco (para o aviso de clip)
    auto limit = [&]
    {
        for (int ch = 0; ch < juce::jmin (numOut, 2); ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = out[i], a = std::abs (x);
                if (! std::isfinite (x))
                {
                    // Nunca devia acontecer (as entradas, os modelos e as IR já são limpos), mas um
                    // NaN nos ouvidos é pior do que um bocado de silêncio: fica a zero, e os
                    // efeitos com memória recomeçam limpos no bloco seguinte.
                    out[i] = 0.0f;
                    saidaEstragada = true;
                }
                else if (a > 0.9f)
                {
                    limited = true;
                    out[i] = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), x);
                }
            }
        }
    };
    // (v1.16) Primeiro o volume baixa se o som se mantiver acima do teto (uma nota segura sai limpa); o corte fica para os picos curtos.
    if (limitadorSaida.process (buffer.getWritePointer (0), numOut >= 2 ? buffer.getWritePointer (1) : nullptr, numSamples))
        limited = true;
    limit();

    // Gravador: a guitarra crua e o som que sai (sem o metrónomo).
    recorder.write (arpInput.getReadPointer (0), buffer, numSamples);

    // Metrónomo: segue o andamento do arpejador quando é conhecido; senão, o seu próprio.
    // Entra depois do limitador (para não ficar gravado): limita-se outra vez. O som de teste também.
    somDeTeste (buffer, numOut, numSamples);
    {
        const float arpBpm = arpeggiator.getStatus().bpm > 0.0f ? arpeggiator.getStatus().bpm : tapFixo.load();
        metronome.process (buffer, numSamples, pMetOn->load() > 0.5f,
                           arpBpm > 0.0f ? (double) arpBpm : (double) pMetBpm->load(), dbGain (pMetLevel->load()) * saidaMet);
        // (v1.14) A backing track, com o volume da Track (não se grava nem passa pelo amp).
        leitorFaixa.setVolume (rawParam ("track_vol")->load());
        leitorFaixa.processa (buffer.getWritePointer (0), numOut >= 2 ? buffer.getWritePointer (1) : nullptr, numSamples);
        limit();
    }

    // MIDI para fora: o Program Change do preset acabado de carregar e o relógio MIDI.
    sendMidiOut (midi, numSamples);

    // Medidor de saída: o pico deste bloco (a interface lê e repõe) e se o limitador atuou.
    {
        float peak = 0.0f;
        for (int ch = 0; ch < juce::jmin (numOut, 2); ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, numSamples));
        float previous = outputPeak.load();
        while (peak > previous && ! outputPeak.compare_exchange_weak (previous, peak)) {}
        // Cada canal à parte (as duas barras do Output no ecrã novo): o direito, se houver.
        const float direito = numOut >= 2 ? buffer.getMagnitude (1, 0, numSamples) : peak;
        float antes = outputPeakR.load();
        while (direito > antes && ! outputPeakR.compare_exchange_weak (antes, direito)) {}
        const float esquerdo = buffer.getMagnitude (0, 0, numSamples);
        antes = outputPeakL.load();
        while (esquerdo > antes && ! outputPeakL.compare_exchange_weak (antes, esquerdo)) {}
        if (limited)
            ++limiterHits;
    }

    // Afinador ligado: a saída fica em silêncio (com rampa), como num pedal afinador.
    tunerMute.setTargetValue (pTunerOn->load() > 0.5f ? 0.0f : 1.0f);
    if (tunerMute.isSmoothing() || tunerMute.getTargetValue() < 1.0f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = tunerMute.getNextValue();
            for (int ch = 0; ch < numOut; ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
}

// --- Estado ---

// A ordem dos pedais. Índice de cada pedal: os da frente (0 a numPedaisFrente - 1), depois os do
// loop. Codificada num byte por lugar: a cadeia em frente, 0xFF, o loop, 0xFF.
void BactoneProcessor::OrdemAtomica::guarda (const CodigoOrdem& c)
{
    const juce::SpinLock::ScopedLockType sl (tranca);
    const auto s = serie.load (std::memory_order_relaxed);
    serie.store (s + 1, std::memory_order_relaxed);   // ímpar: a meio
    std::atomic_thread_fence (std::memory_order_release);
    for (size_t w = 0; w < palavras.size(); ++w)
    {
        juce::uint64 v = 0;
        for (size_t b = 0; b < 8; ++b)
            v |= (juce::uint64) c[w * 8 + b] << (8 * b);
        palavras[w].store (v, std::memory_order_relaxed);
    }
    serie.store (s + 2, std::memory_order_release);
}

bool BactoneProcessor::OrdemAtomica::tentaLer (CodigoOrdem& c) const noexcept
{
    const auto antes = serie.load (std::memory_order_acquire);
    if ((antes & 1u) != 0)
        return false;
    std::array<juce::uint64, 3> v;
    for (size_t w = 0; w < v.size(); ++w)
        v[w] = palavras[w].load (std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_acquire);
    if (serie.load (std::memory_order_relaxed) != antes)
        return false;
    for (size_t w = 0; w < v.size(); ++w)
        for (size_t b = 0; b < 8; ++b)
            c[w * 8 + b] = (juce::uint8) (v[w] >> (8 * b));
    return true;
}

BactoneProcessor::CodigoOrdem BactoneProcessor::OrdemAtomica::le() const
{
    CodigoOrdem c {};
    while (! tentaLer (c))
        std::this_thread::yield();
    return c;
}

int BactoneProcessor::indicePedal (const juce::String& id)
{
    const auto t = id.trim();
    for (int i = 0; i < numPedaisMoveis; ++i)
        if (t == nomePedal (i))
            return i;
    return -1;
}

juce::String BactoneProcessor::nomePedal (int i)
{
    if (i >= 0 && i < numPedaisFrente)
        return pedaisFrente[(size_t) i];
    if (i >= numPedaisFrente && i < numPedaisMoveis)
        return pedaisLoop[(size_t) (i - numPedaisFrente)];
    return {};
}

int BactoneProcessor::defaultPedalChain (const juce::String& id)
{
    const int i = indicePedal (id);
    return i < 0 ? -1 : (i < numPedaisFrente ? 0 : 1);
}

bool BactoneProcessor::pedalMono (const juce::String& id)
{
    const int i = indicePedal (id);
    return i >= 0 && i != pSynth && i != pArpejo && i < numPedaisFrente;
}

const char* BactoneProcessor::pedalOnParam (const juce::String& id)
{
    static const char* const ids[numPedaisMoveis] { "comp_on", "synth_on", "arp_on", "oct_on", "fuzz_on", "od_on", "nam_on", "boost_on", "awah_on", "pitch_on",
                                                    "peq_on", "phaser_on", "univibe_on", "chorus_on", "flanger_on", "trem_on", "slicer_on" };
    if (id == "EQ")     return "geq_on";
    if (id == "DELAY")  return "delay_on";
    if (id == "REVERB") return "reverb_on";
    const int i = indicePedal (id);
    return i >= 0 ? ids[i] : nullptr;
}

// --- Os pedais nas filas do ecrã (v0.36) ---

const juce::StringArray& BactoneProcessor::pedaisDasFilas()
{
    static const juce::StringArray todos = []
    {
        juce::StringArray l (pedaisFrente.data(), numPedaisFrente);
        l.add ("EQ");
        l.addArray (juce::StringArray (pedaisLoop.data(), numPedaisLoop));
        l.addArray ({ "DELAY", "REVERB" });
        return l;
    }();
    // (as oito combinações do Fuzz, do Flanger e do Pitch, feitas uma vez)
    static const std::array<juce::StringArray, 8> variantes = []
    {
        std::array<juce::StringArray, 8> v;
        for (int k = 0; k < 8; ++k)
        {
            v[(size_t) k] = todos;
            if ((k & 1) == 0) v[(size_t) k].removeString ("FUZZ");
            if ((k & 2) == 0) v[(size_t) k].removeString ("FLANGER");
            if ((k & 4) == 0) v[(size_t) k].removeString ("PITCH");
        }
        return v;
    }();
    return variantes[(size_t) ((fuzzDisponivel ? 1 : 0) + (flangerDisponivel ? 2 : 0) + (pitchDisponivel ? 4 : 0))];
}

const juce::StringArray& BactoneProcessor::naFilaDeOrigem()
{
    // (v1.19: quatro por fila; o Boost e o Tremolo passam a esperar fora, com o «+»)
    static const juce::StringArray l { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "PEDAL NAM", "EQ", "CHORUS", "DELAY", "REVERB" };
    static const juce::StringArray semFuzz = [] { auto c = l; c.removeString ("FUZZ"); return c; }();
    static const juce::StringArray antes { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "PEDAL NAM", "BOOST", "EQ", "CHORUS", "TREMOLO", "DELAY", "REVERB" };
    static const juce::StringArray antesSemFuzz = [] { auto c = antes; c.removeString ("FUZZ"); return c; }();
    if (filasDeAntes)
        return fuzzDisponivel ? antes : antesSemFuzz;
    return fuzzDisponivel ? l : semFuzz;
}

int BactoneProcessor::filaDe (const juce::String& id) const
{
    if (id == "EQ")
        return (int) rawParam ("geq_pos")->load() == 1 ? 0 : 1;
    if (id == "DELAY" || id == "REVERB")
        return 1;
    if (id == "ARPEJO")   // (v0.76) pela posição: em frente, ou no loop (também em POST, no fim)
        return (int) rawParam ("arp_pos")->load() == 0 ? 0 : 1;
    return getPedalChain (id);
}

bool BactoneProcessor::estaNaFila (const juce::String& id) const
{
    return juce::StringArray::fromTokens (params.state.getProperty ("naFila").toString(), ",", {}).contains (id);
}

void BactoneProcessor::setNaFila (const juce::String& id, bool naFila)
{
    auto l = juce::StringArray::fromTokens (params.state.getProperty ("naFila").toString(), ",", {});
    if (naFila)
        l.addIfNotAlreadyThere (id);
    else
        l.removeString (id);
    // Pela ordem de sempre (o ficheiro fica igual para o mesmo conjunto).
    juce::StringArray ordenada;
    for (const auto& p : pedaisDasFilas())
        if (l.contains (p))
            ordenada.add (p);
    params.state.setProperty ("naFila", ordenada.joinIntoString (","), nullptr);
}

juce::StringArray BactoneProcessor::getNaFila (int fila) const
{
    // A ordem da fila: em frente, a do som e o EQ no fim (entra logo antes do amp); no loop, o EQ à
    // cabeça (entre o amp e a coluna) ou no fim (POST), a ordem do som, o delay e o reverb.
    const auto escolhidos = juce::StringArray::fromTokens (params.state.getProperty ("naFila").toString(), ",", {});
    auto aVista = [&] (const juce::String& id)
    {
        if (filaDe (id) != fila || ! pedalDisponivel (id))
            return false;
        if (escolhidos.contains (id))
            return true;
        const char* on = pedalOnParam (id);
        return on != nullptr && params.getRawParameterValue (on)->load() > 0.5f;
    };
    const int eqPos = (int) rawParam ("geq_pos")->load();
    const int arpPos = (int) rawParam ("arp_pos")->load();
    const auto ordemFila = getPedalOrder (fila);
    juce::StringArray l;
    if (fila == 1 && eqPos == 0 && aVista ("EQ"))
        l.add ("EQ");
    // (v0.76) O arpejo em frente pela posição, sem lugar nesta fila: entra à cabeça (como no som).
    if (fila == 0 && arpPos == 0 && ! ordemFila.contains ("ARPEJO") && aVista ("ARPEJO"))
        l.add ("ARPEJO");
    for (const auto& id : ordemFila)
        if (aVista (id) && ! (id == "ARPEJO" && arpPos == 2))
            l.add (id);
    if (fila == 1 && arpPos == 1 && ! ordemFila.contains ("ARPEJO") && aVista ("ARPEJO"))
        l.add ("ARPEJO");
    if (fila == 0 && aVista ("EQ"))
        l.add ("EQ");
    if (fila == 1)
    {
        for (const char* id : { "DELAY", "REVERB" })
            if (aVista (id))
                l.add (id);
        if (eqPos == 2 && aVista ("EQ"))
            l.add ("EQ");
        if (arpPos == 2 && aVista ("ARPEJO"))
            l.add ("ARPEJO");   // (v0.76) em POST: no fim de tudo
    }
    return l;
}

void BactoneProcessor::leNaFilaDoEstado (bool deOrigem)
{
    if (! deOrigem && params.state.hasProperty ("naFila"))
    {
        // (v1.19) Cabem quatro por fila: numa fila de antes com mais, saem os desligados a mais, primeiro os que já não são de
        // origem (o Boost, o Tremolo) e depois do fim para o princípio. Os ligados ficam todos.
        for (int fila = 0; fila < 2 && ! filasDeAntes; ++fila)
        {
            auto l = getNaFila (fila);
            for (const bool soOsDeFora : { true, false })
                for (int i = l.size(); --i >= 0 && l.size() > lugaresDaFila (fila);)
                {
                    const char* on = pedalOnParam (l[i]);
                    if (on != nullptr && params.getRawParameterValue (on)->load() < 0.5f && (! soOsDeFora || ! naFilaDeOrigem().contains (l[i])))
                    {
                        setNaFila (l[i], false);
                        l.remove (i);
                    }
                }
        }
        return;
    }
    // Um estado sem filas (novo, ou de até à v0.35): os de origem. Num de antes, os ligados têm a
    // prioridade: cada fila fica com os ligados e enche-se até maxNaFila com os de origem (que estão
    // desligados). Com mais ligados do que lugares, ficam todos (ver getNaFila).
    juce::StringArray escolhidos;
    for (int fila = 0; fila < 2; ++fila)
    {
        juce::StringArray naFila;
        if (! deOrigem)
            for (const auto& id : pedaisDasFilas())
                if (const char* on = pedalOnParam (id); filaDe (id) == fila && on != nullptr && params.getRawParameterValue (on)->load() > 0.5f)
                    naFila.add (id);
        for (const auto& id : naFilaDeOrigem())
            if (filaDe (id) == fila && naFila.size() < lugaresDaFila (fila))
                naFila.addIfNotAlreadyThere (id);
        escolhidos.addArray (naFila);
    }
    params.state.setProperty ("naFila", {}, nullptr);
    for (const auto& id : escolhidos)
        setNaFila (id, true);
}

namespace
{
    // A ordem de até à v0.35 (os estados e os presets sem "ordemV"): o Phaser e o Univibe em frente,
    // o Synth e o Arpeggiator fora da ordem.
    const char* const frenteAntiga[] { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "PEDAL NAM", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH" };
    const char* const loopAntigo[] { "PARAM EQ", "CHORUS", "TREMOLO", "FLANGER", "SLICER" };
}

BactoneProcessor::CodigoOrdem BactoneProcessor::ordemCodigo (const juce::StringArray* frente, const juce::StringArray* loop, bool antiga)
{
    // As listas que vêm mandam (a da frente primeiro, se um pedal vier nas duas); uma cadeia sem
    // lista é a de sempre sem os que a outra levou; os que faltam vão para o fim da cadeia de
    // sempre, pela ordem de sempre. Na antiga, o Synth e o Arpeggiator não entram (quem lê a
    // ordem antiga põe-nos depois, ver leOrdemDoEstado).
    std::array<juce::Array<int>, 2> cadeias;
    juce::Array<int> vistos;
    const juce::StringArray* listas[2] { frente, loop };
    for (int c = 0; c < 2; ++c)
        if (listas[c] != nullptr)
            for (const auto& id : *listas[c])
                if (const int i = indicePedal (id); i >= 0 && ! vistos.contains (i) && ! (antiga && (i == pSynth || i == pArpejo)))
                {
                    cadeias[(size_t) c].add (i);
                    vistos.add (i);
                }
    if (antiga)
    {
        auto junta = [&] (int c, const char* id)
        {
            if (const int i = indicePedal (id); ! vistos.contains (i))
            {
                cadeias[(size_t) c].add (i);
                vistos.add (i);
            }
        };
        for (const char* id : frenteAntiga)
            junta (0, id);
        for (const char* id : loopAntigo)
            junta (1, id);
    }
    else
        for (int i = 0; i < numPedaisMoveis; ++i)
            if (! vistos.contains (i))
                cadeias[i < numPedaisFrente ? 0 : 1].add (i);
    CodigoOrdem codigo;
    codigo.fill (0xFF);
    size_t k = 0;
    for (const auto& lista : cadeias)
    {
        for (int i : lista)
            codigo[k++] = (juce::uint8) i;
        codigo[k++] = 0xFF;
    }
    return codigo;
}

BactoneProcessor::Ordem BactoneProcessor::ordemDescodifica (const CodigoOrdem& codigo)
{
    // Sem reservas (corre na thread de áudio). Um código estragado acaba onde deixar de fazer sentido.
    Ordem o;
    int c = 0, total = 0;
    juce::uint32 vistos = 0;
    for (size_t k = 0; k < codigo.size() && c < 2; ++k)
    {
        const int i = codigo[k];
        if (i == 0xFF)
        {
            ++c;
            continue;
        }
        if (i >= numPedaisMoveis || (vistos & (1u << i)) != 0 || total >= numPedaisMoveis)
            break;
        vistos |= 1u << i;
        o.lista[c][(size_t) o.n[c]++] = (juce::int8) i;
        ++total;
    }
    return o;
}

juce::StringArray BactoneProcessor::ordemIds (const CodigoOrdem& codigo, int cadeia)
{
    const auto o = ordemDescodifica (codigo);
    juce::StringArray ids;
    for (int k = 0; k < o.n[cadeia]; ++k)
        ids.add (nomePedal (o.lista[cadeia][(size_t) k]));
    return ids;
}

void BactoneProcessor::poeOrdem (const CodigoOrdem& codigo)
{
    ordemPedida.guarda (codigo);
    const auto deSempre = ordemCodigo (nullptr, nullptr);
    // "ordemV" 2: a ordem da v0.36 (com o Synth e o Arpeggiator); sem ela, um estado de antes.
    params.state.setProperty ("ordemV", 2, nullptr);
    for (int c = 0; c < 2; ++c)
    {
        // A de sempre: sem propriedade.
        const char* propriedade = c == 0 ? "ordemFrente" : "ordemLoop";
        const auto ids = ordemIds (codigo, c);
        if (ids == ordemIds (deSempre, c))
            params.state.removeProperty (propriedade, nullptr);
        else
            params.state.setProperty (propriedade, ids.joinIntoString (","), nullptr);
    }
}

void BactoneProcessor::setPedalOrders (const juce::StringArray& frente, const juce::StringArray& loop)
{
    poeOrdem (ordemCodigo (&frente, &loop));
}

void BactoneProcessor::setPedalOrder (int cadeia, const juce::StringArray& ids)
{
    cadeia = juce::jlimit (0, 1, cadeia);
    // A outra cadeia fica como está, sem os que vêm na lista.
    auto outra = getPedalOrder (1 - cadeia);
    for (const auto& id : ids)
        outra.removeString (id.trim());
    poeOrdem (cadeia == 0 ? ordemCodigo (&ids, &outra) : ordemCodigo (&outra, &ids));
}

juce::StringArray BactoneProcessor::getPedalOrder (int cadeia) const
{
    return ordemIds (ordemPedida.le(), juce::jlimit (0, 1, cadeia));
}

void BactoneProcessor::setArpPos (int pos)
{
    if (auto* q = dynamic_cast<juce::AudioParameterChoice*> (params.getParameter ("arp_pos")))
        if (q->getIndex() != juce::jlimit (0, 2, pos))
        {
            q->beginChangeGesture();
            *q = juce::jlimit (0, 2, pos);
            q->endChangeGesture();
        }
}

int BactoneProcessor::getPedalChain (const juce::String& id) const
{
    for (int c = 0; c < 2; ++c)
        if (getPedalOrder (c).contains (id.trim()))
            return c;
    return -1;
}

void BactoneProcessor::leOrdemDoEstado (bool deOrigem)
{
    juce::StringArray listas[2];
    bool tem[2] {};
    for (int c = 0; c < 2; ++c)
    {
        const auto v = params.state.getProperty (c == 0 ? "ordemFrente" : "ordemLoop");
        tem[c] = ! v.isVoid();
        listas[c].addTokens (v.toString(), ",", {});
        listas[c].trim();
        listas[c].removeEmptyStrings();
    }
    // v1.06: uma ordem de antes do pedal NAM: ele entra a seguir ao Overdrive, onde quer que esteja (era lá que a captura tocava).
    if (! listas[0].contains ("PEDAL NAM") && ! listas[1].contains ("PEDAL NAM"))
        for (auto& l : listas)
            if (const int k = l.indexOf ("OVERDRIVE"); k >= 0)
                l.insert (k + 1, "PEDAL NAM");
    if (deOrigem || (int) params.state.getProperty ("ordemV", 0) >= 2)
    {
        poeOrdem (ordemCodigo (tem[0] ? &listas[0] : nullptr, tem[1] ? &listas[1] : nullptr));
        return;
    }

    // Um estado ou um preset de até à v0.35: a ordem que tinha (com o Phaser e o Univibe em frente,
    // se não os mudou), e o Synth e o Arpeggiator onde soavam:
    //   - o Synth "antes do amp" entrava logo a seguir ao compressor, se ele era o primeiro; senão, à cabeça;
    //   - o Arpeggiator entrava depois de tudo, antes do delay: fica no fim do loop (que, no fim,
    //     entra no mesmo sítio, depois do pedal de volume; ver processChunk).
    // Os que estão desligados não mudam o som onde quer que estejam: o Synth (desligado ou ao lado
    // do amp), o Arpeggiator, o Phaser e o Univibe passam aos seus lugares de agora.
    const auto antiga = ordemCodigo (tem[0] ? &listas[0] : nullptr, tem[1] ? &listas[1] : nullptr, true);
    juce::StringArray f = ordemIds (antiga, 0), l = ordemIds (antiga, 1);
    f.insert (! f.isEmpty() && f[0] == "COMPRESSOR" ? 1 : 0, "SINTETIZADOR");
    l.add ("ARPEJO");
    auto ligado = [this] (const char* id) { return params.getRawParameterValue (id)->load() > 0.5f; };
    const juce::StringArray deSempre[2] { juce::StringArray (pedaisFrente.data(), numPedaisFrente), juce::StringArray (pedaisLoop.data(), numPedaisLoop) };
    for (const char* id : { "SINTETIZADOR", "ARPEJO", "PHASER", "UNIVIBE" })
    {
        const juce::String pedal (id);
        bool soa = ligado (pedalOnParam (pedal));
        if (pedal == "SINTETIZADOR")
            soa = soa && (int) rawParam ("synth_pos")->load() == 0;   // ao lado do amp não depende do lugar
        if (soa)
            continue;
        if ((pedal == "PHASER" || pedal == "UNIVIBE") && ! f.contains (pedal))
            continue;   // já estava no loop (mudado na v0.34/0.35): fica onde está
        f.removeString (pedal);
        l.removeString (pedal);
        // No seu lugar de sempre: antes do primeiro da cadeia que, na ordem de sempre, vem depois dele.
        const int c = defaultPedalChain (pedal);
        auto& lista = c == 0 ? f : l;
        const int meu = deSempre[c].indexOf (pedal);
        int onde = lista.size();
        for (int k = 0; k < lista.size(); ++k)
            if (const int dele = deSempre[c].indexOf (lista[k]); dele > meu)
            {
                onde = k;
                break;
            }
        lista.insert (onde, pedal);
    }
    poeOrdem (ordemCodigo (&f, &l));
}

void BactoneProcessor::somDeTeste (juce::AudioBuffer<float>& buffer, int numOut, int numSamples)
{
    // Três notas (Mi2, Si2, Mi3) a entrar com 80 ms entre elas, como um acorde dedilhado, e a
    // morrer devagar. Sem reservas: só as fases.
    if (somDeTestePedido.exchange (false))
    {
        somDeTesteAmostra = 0;
        somDeTesteFase = {};
    }
    if (somDeTesteAmostra < 0)
        return;
    static constexpr double notas[] = { 164.81, 246.94, 329.63 };
    const int total = (int) (1.5 * currentSampleRate), entrada = (int) (0.08 * currentSampleRate);
    const float nivel = juce::Decibels::decibelsToGain (-20.0f) / 3.0f;
    for (int i = 0; i < numSamples; ++i, ++somDeTesteAmostra)
    {
        if (somDeTesteAmostra >= total)
        {
            somDeTesteAmostra = -1;
            return;
        }
        float v = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            const int t = somDeTesteAmostra - k * entrada;
            if (t < 0)
                continue;
            const double seg = (double) t / currentSampleRate;
            // Ataque de 5 ms, queda exponencial e o fim a zero (sem estalo).
            const double env = juce::jmin (1.0, seg / 0.005) * std::exp (-3.0 * seg)
                               * juce::jlimit (0.0, 1.0, (double) (total - somDeTesteAmostra) / (0.05 * currentSampleRate));
            somDeTesteFase[(size_t) k] += juce::MathConstants<double>::twoPi * notas[k] / currentSampleRate;
            v += (float) (env * (std::sin (somDeTesteFase[(size_t) k]) + 0.3 * std::sin (2.0 * somDeTesteFase[(size_t) k])));
        }
        for (int ch = 0; ch < numOut; ++ch)
            buffer.getWritePointer (ch)[i] += v * nivel;
    }
}

void BactoneProcessor::aplicaGanhoOrdem (int cadeia, float* d, float* lado, int n)
{
    auto& g = ordemGanho[(size_t) cadeia];
    if (! g.isSmoothing() && g.getTargetValue() >= 1.0f)
        return;
    for (int i = 0; i < n; ++i)
    {
        const float v = g.getNextValue();
        d[i] *= v;
        if (lado != nullptr)
            lado[i] *= v;
    }
}

void BactoneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    storeChannelKnobs (knobAmp);   // os botões que se veem pertencem ao canal atual
    auto estado = params.copyState();
    estado.setProperty (marcaBotoesAMeio, true, nullptr);   // de uma versão com os botões a meio (v0.47)
    const float pisoAgora = gate.noiseFloorDb();
    if (const float p = std::isfinite (pisoAgora) ? pisoAgora : pisoGuardado.load(); std::isfinite (p))
        estado.setProperty (propriedadePiso, p, nullptr);
    if (auto xml = estado.createXml())
        copyXmlToBinary (*xml, destData);
}

void BactoneProcessor::assinaturaDoEstado (juce::MemoryBlock& destData)
{
    storeChannelKnobs (knobAmp);
    juce::MemoryOutputStream saida (destData, false);
    params.copyState().writeToStream (saida);
}

void BactoneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (params.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (juce::JUCEApplicationBase::isStandaloneApp())
                botoesAMeioNoPrograma (tree);
            PresetManager::sanitise (params, tree);
            if (tree.hasProperty (propriedadePiso))
            {
                // O piso de ruído da última vez: o gate parte dele (não fica no estado que se usa).
                const float p = (float) (double) tree.getProperty (propriedadePiso);
                tree.removeProperty (propriedadePiso, nullptr);
                if (std::isfinite (p))
                {
                    pisoGuardado.store (p);
                    gate.seedFloor (p);
                }
            }
            params.replaceState (tree);
            restoreExtrasFromState();
        }
}

void BactoneProcessor::botoesAMeioNoPrograma (juce::ValueTree& tree)
{
    // v0.47: no programa, o estado que ficou da última vez (de uma versão de antes) passa a ter a
    // meio os botões dos pedais que ainda estavam no valor de origem (ninguém lhes mexeu); os que o
    // utilizador mexeu ficam. Só uma vez (a marca vai no estado). Num anfitrião, não (quem chama
    // vê isso): as sessões gravadas têm de soar como soavam.
    if (tree.hasProperty (marcaBotoesAMeio))
        return;
    for (const auto& [id, antes] : valoresDeAntes())
        if (auto child = tree.getChildWithProperty ("id", id); child.isValid())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (params.getParameter (id)))
                if (std::abs ((float) (double) child.getProperty ("value") - antes) < 1.0e-4f * juce::jmax (1.0f, std::abs (antes)))
                    child.setProperty ("value", p->convertFrom0to1 (p->getDefaultValue()), nullptr);
    tree.setProperty (marcaBotoesAMeio, true, nullptr);
}

juce::AudioProcessorEditor* BactoneProcessor::createEditor()
{
    return new BactoneEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BactoneProcessor();
}

// --- Preset modificado ---

void BactoneProcessor::takePresetSnapshot()
{
    presetSnapshot.clear();
    for (auto* p : getParameters())
        presetSnapshot.push_back (p->getValue());
    estadoSnapshot = estadoDoSom();
}

std::vector<juce::var> BactoneProcessor::estadoDoSom() const
{
    static const std::vector<juce::Identifier> ids = []
    {
        std::vector<juce::Identifier> v { "odCaptura", "ordemFrente", "ordemLoop", "naFila", "combo" };
        for (int a = 0; a < numAmps; ++a)
        {
            v.push_back (namProperty (a));
            v.push_back (irProperty (a));
            v.push_back (irBProperty (a));
            v.push_back (irForcadaProperty (a));
        }
        return v;
    }();
    std::vector<juce::var> r;
    r.reserve (ids.size() + (size_t) numAmps);
    for (const auto& id : ids)
        r.push_back (params.state.getProperty (id));
    for (int a = 0; a < numAmps; ++a)   // (os do canal de agora são os parâmetros)
        r.push_back (a == knobAmp ? juce::var() : params.state.getProperty (knobsProperty (a)));
    return r;
}

bool BactoneProcessor::regravaPatch()
{
    const int lugar = patchAtual;
    if (lugar < 0)
        return false;
    Regravado r { lugar, patchFile (lugar).loadFileAsString(), {}, presetSnapshot, estadoSnapshot };
    if (r.antes.isEmpty() || ! savePatch (lugar, patchAtualNome))
        return false;
    r.depois = patchFile (lugar).loadFileAsString();
    regravado = std::move (r);
    return true;
}

bool BactoneProcessor::desfazRegravacao()
{
    // Só o ficheiro volta ao que era; o som fica como está, outra vez por gravar.
    if (! podeDesfazerRegravacao())
        return false;
    const auto r = std::exchange (regravado, {});
    const auto f = patchFile (r.lugar);
    if (f.loadFileAsString() != r.depois || ! f.replaceWithText (r.antes, false, false, nullptr))
        return false;
    presetSnapshot = r.parametros;
    estadoSnapshot = r.estado;
    renovaProntos();
    return true;
}

bool BactoneProcessor::savePreset (const juce::String& name)
{
    if (! presets.save (name))
        return false;
    passaAoPatch (-1, {});
    takePresetSnapshot();
    return true;
}

// --- Os patches do utilizador (v0.73) ---

juce::String BactoneProcessor::patchNome (int lugar) const
{
    if (lugar < 0 || lugar >= numPatches)
        return {};
    const auto f = patchFile (lugar);
    if (! f.existsAsFile())
        return {};
    if (auto xml = juce::XmlDocument::parse (f))
        return xml->getStringAttribute ("patchNome", juce::String (lugar + 1));
    return {};
}

bool BactoneProcessor::savePatch (int lugar, const juce::String& nome)
{
    if (lugar < 0 || lugar >= numPatches || nome.trim().isEmpty())
        return false;
    storeChannelKnobs (knobAmp);   // (como ao guardar um preset: os botões do canal atual)
    auto tree = params.copyState();
    tree.setProperty ("patchNome", nome.trim(), nullptr);
    const auto xml = tree.createXml();
    const auto pasta = patchesFolder();
    if (xml == nullptr || ! pasta.createDirectory() || ! xml->writeTo (patchFile (lugar)))
        return false;
    passaAoPatch (lugar, nome.trim());
    renovaProntos();
    return true;
}

void BactoneProcessor::passaAoPatch (int lugar, const juce::String& nome)
{
    patchAtual = lugar;
    patchAtualNome = nome;
    regravado = {};
    if (lugar < 0)
        return;
    presets.esquece();
    takePresetSnapshot();   // (o «•» de som mudado conta a partir daqui)
}

juce::String BactoneProcessor::getSomAtual() const
{
    return patchAtual >= 0 ? patchAtualNome : lingua::nomeDePreset (presets.getCurrent());
}

bool BactoneProcessor::loadPatch (int lugar)
{
    if (lugar < 0 || lugar >= numPatches)
        return false;
    auto xml = juce::XmlDocument::parse (patchFile (lugar));
    if (xml == nullptr || ! xml->hasTagName (params.state.getType()))
        return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    const auto nome = tree.getProperty ("patchNome", juce::String (lugar + 1)).toString();
    tree.removeProperty ("patchNome", nullptr);
    PresetManager::sanitise (params, tree);
    PresetManager::mantemSaida (params, tree);
    // (v1.05) O que ainda não estiver pronto lê-se antes de mexer no som: os pedais, o amp e a coluna mudam juntos.
    {
        const auto p = pedidoDosProntos (false);
        auto garante = [&] (const juce::String& caminho, const juce::File& posto, bool amp)
        {
            const juce::File f (caminho);
            if (caminho.isEmpty() || f == posto || ! f.existsAsFile())
                return;
            if (const auto c = p.nam (f, amp); ! prontos.tem (c))
                prontos.poe (c, c.carrega());
        };
        for (int a = 0; a < numAmps; ++a)
            garante (tree.getProperty (namProperty (a)).toString(), getNamModelFile (a), true);
        garante (tree.getProperty ("odCaptura").toString(), getCapturaOdFile(), false);
        for (int u = 0; u < numOutboards; ++u)
            garante (tree.getProperty (outboardProperty (u)).toString(), getOutboardFile (u), false);
    }
    params.replaceState (tree);
    restoreExtrasFromState();
    passaAoPatch (lugar, nome);
    prontos.deitaFora();
    return true;
}

// --- Os patches prontos a chamar (v1.05; ver PatchesProntos.h) ---

patches::Pedido BactoneProcessor::pedidoDosProntos (bool comFicheiros) const
{
    patches::Pedido p;
    if (comFicheiros)
        for (int i = 0; i < numPatches; ++i)
            if (const auto f = patchFile (i); f.existsAsFile())
                p.ficheiros.push_back (f);
    p.taxa = currentSampleRate;
    p.taxaIr = prepared ? currentSampleRate : 0.0;
    p.bloco = currentBlockSize;
    p.qualidade = namQualidade.load();
    p.teto = namTetoAuto.load();
    p.lite = namA2Lite.load();
    p.faseMinima = getIrFaseMinima();
    return p;
}

void BactoneProcessor::renovaProntos()
{
    if (prontos.estaLigado() && prepared)
        prontos.pede (pedidoDosProntos (true));
}

void BactoneProcessor::setPatchesProntos (bool sim)
{
    if (sim != prontos.estaLigado())
        prontos.liga (sim);
    renovaProntos();
}

bool BactoneProcessor::renamePatch (int lugar, const juce::String& nome)
{
    if (nome.trim().isEmpty())
        return false;
    const auto f = patchFile (lugar);
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr)
        return false;
    xml->setAttribute ("patchNome", nome.trim());
    if (patchAtual == lugar)
        patchAtualNome = nome.trim();
    return xml->writeTo (f);
}

bool BactoneProcessor::removePatch (int lugar)
{
    if (patchAtual == lugar)
        patchAtual = -1;
    const auto f = patchFile (lugar);
    const bool saiu = ! f.existsAsFile() || f.deleteFile();
    renovaProntos();
    return saiu;
}

bool BactoneProcessor::isPresetModified() const
{
    // O que não é "som" não conta: o afinador, o pedal de expressão.
    static const juce::StringArray ignored { "tuner_on", "expr", "saida", "track_vol", "track_toca", "track_repete", "track_vel", "tap_btn" };
    const auto& all = getParameters();
    if ((presets.getCurrent().isEmpty() && patchAtual < 0) || presetSnapshot.size() != (size_t) all.size())
        return false;
    for (int i = 0; i < all.size(); ++i)
        if (std::abs (all[i]->getValue() - presetSnapshot[(size_t) i]) > 1.0e-4f)
            if (auto* p = dynamic_cast<juce::HostedAudioProcessorParameter*> (all[i]); p == nullptr || ! ignored.contains (p->getParameterID()))
                return true;
    // (v1.08) Um modelo ou uma IR trocados, os pedais noutra ordem... também contam. Um valor que não existia e está vazio é igual.
    const auto agora = estadoDoSom();
    if (agora.size() == estadoSnapshot.size())
        for (size_t i = 0; i < agora.size(); ++i)
            if (agora[i] != estadoSnapshot[i] && agora[i].toString() != estadoSnapshot[i].toString())
                return true;
    return false;
}

// --- MIDI para fora ---

void BactoneProcessor::queuePresetProgramChange()
{
    // O preset acabado de carregar diz que Program Change mandar (0 = nenhum), por exemplo
    // para mudar o preset do Rabea ao mesmo tempo.
    const int pc = juce::roundToInt (rawParam ("pc_out")->load());
    if (pc <= 0)
        return;
    pendingPcChannel = juce::jlimit (1, 16, juce::roundToInt (rawParam ("pc_channel")->load()));
    pendingPcOut = pc - 1;
}

void BactoneProcessor::sendMidiOut (juce::MidiBuffer& midi, int numSamples)
{
    if (const int pc = pendingPcOut.exchange (-1); pc >= 0)
        midi.addEvent (juce::MidiMessage::programChange (pendingPcChannel.load(), pc), 0);

    // Relógio MIDI: 24 mensagens por tempo, com o andamento do arpejador (Tap, ataques, DAW),
    // senão o da DAW, senão o do metrónomo. Start ao ligar, Stop ao desligar.
    if (rawParam ("midi_clock")->load() < 0.5f)
    {
        if (clockRunning)
        {
            midi.addEvent (juce::MidiMessage::midiStop(), 0);
            clockRunning = false;
        }
        return;
    }
    const double bpm = tempoBpm (hostBpmNow);
    const double perClock = 60.0 * currentSampleRate / (juce::jlimit (20.0, 400.0, bpm) * 24.0);
    if (! clockRunning)
    {
        midi.addEvent (juce::MidiMessage::midiStart(), 0);
        clockRunning = true;
        clockCountdown = 0.0;
    }
    while (clockCountdown < (double) numSamples)
    {
        midi.addEvent (juce::MidiMessage::midiClock(), (int) clockCountdown);
        clockCountdown += perClock;
    }
    clockCountdown -= (double) numSamples;
}


// (v0.74) A guitarra (com o ganho seco) mais o arpejo (com o ganho molhado), no sítio do pedal.
// (v0.84) O arpejo vem em estéreo: o meio (E + D) / 2 junta-se ao som e, com 'comLado', a diferença
// (E - D) / 2 junta-se ao lado (no fim sai E = meio + lado, D = meio - lado). À frente do amp só o meio.
void BactoneProcessor::misturaArpejo (float* d, float* lado, int numSamples, bool comLado)
{
    const float* a = arpOutput.getReadPointer (0);
    const float* b = arpOutput.getReadPointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        const float seco = arpSeco.getNextValue(), molhado = arpMolhado.getNextValue();
        d[i] = d[i] * seco + 0.5f * (a[i] + b[i]) * molhado;
        lado[i] = lado[i] * seco + (comLado ? 0.5f * (a[i] - b[i]) * molhado : 0.0f);
    }
}
