#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "MidiMap.h"
#include "NamModel.h"
#include "PastaUtilizador.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdlib>
#include <filesystem>
#include <thread>

namespace
{
    constexpr double maxDelaySeconds = 2.0;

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
                                                            juce::String::fromUTF8 ("Aleatório"), "Duas oitavas" };
const juce::StringArray BactoneProcessor::arpDivisionNames { "Colcheias", "Semicolcheias", "Tercinas", juce::String::fromUTF8 ("Semínimas") };
const juce::StringArray BactoneProcessor::arpAttackNames { "2 ataques", "3 ataques", "4 ataques", "5 ataques", "6 ataques", "7 ataques", "8 ataques" };
const juce::StringArray BactoneProcessor::exprModeNames { "Desligado", "Volume", "Wah", juce::String::fromUTF8 ("Parâmetro") };
const std::array<std::pair<const char*, const char*>, 10> BactoneProcessor::exprTargets { {
    { "synth_mix", "Mistura do sintetizador" }, { "synth_filter", "Filtro do sintetizador" },
    { "reverb_mix", "Mistura do reverb" }, { "delay_mix", "Mistura do delay" }, { "delay_fb", "Repetições do delay" },
    { "gain", "Drive" }, { "fuzz_drive", "Drive do fuzz" }, { "oct_level", "Oitava do octaver" },
    { "arp_level", "Nível do arpejo" }, { "chorus_rate", "Velocidade do chorus" } } };
const juce::StringArray BactoneProcessor::synthWaveNames { "Quadrada", "Oitava abaixo", "Dente de serra", "Pad" };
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
const juce::StringArray BactoneProcessor::odVoiceNames { "Suave", juce::String::fromUTF8 ("Médios"), "Transparente", juce::String::fromUTF8 ("Clássico"), "Corte duro" };
const juce::StringArray BactoneProcessor::odDiodeNames { juce::String::fromUTF8 ("Silício"), juce::String::fromUTF8 ("Germânio"), "LED", juce::String::fromUTF8 ("Assimétrico") };
const juce::StringArray BactoneProcessor::qualityNames { "Normal", "Alta (2x)", juce::String::fromUTF8 ("Máxima (4x)") };
// v0.40: a Qualidade do Overdrive tem a sua lista. Normal passou a 4x (menos aliasing por omissão),
// Alta a 8x, Máxima a 16x, e Leve (no fim, para os presets antigos continuarem a abrir no mesmo
// sítio) é o 1x de antes, para portáteis fracos (a poupança de CPU usa-a).
const juce::StringArray BactoneProcessor::odSupplyNames { "9 V", "18 V" };
// v0.45: o retificador e o tipo de andar de potência do amp nativo (o 1.º de cada é o de sempre).
const juce::StringArray BactoneProcessor::ampRetificadorNames { juce::String::fromUTF8 ("Díodos"), juce::String::fromUTF8 ("Válvula") };
const juce::StringArray BactoneProcessor::ampTipoPotenciaNames { "Do canal", juce::String::fromUTF8 ("Britânica"), "Americana", "Classe A pequena" };
const juce::StringArray BactoneProcessor::odQualityNames { "Normal (4x)", "Alta (8x)", juce::String::fromUTF8 ("Máxima (16x)"), juce::String::fromUTF8 ("Leve (portáteis)") };
// Ecrã novo (v0.36): o Synth e o Arpeggiator logo a seguir ao compressor (onde o synth "antes do
// amp" sempre entrou), o Phaser e o Univibe no loop, antes do chorus (assim não somam o estéreo dele).
// A ordem é a dos enum Pedal (PluginProcessor.h).
const std::array<const char*, 9> BactoneProcessor::pedaisFrente { "COMPRESSOR", "SINTETIZADOR", "ARPEJO", "OCTAVER", "FUZZ", "OVERDRIVE",
                                                                  "BOOST", "AUTO-WAH", "PITCH" };
const std::array<const char*, 7> BactoneProcessor::pedaisLoop { "PARAM EQ", "PHASER", "UNIVIBE", "CHORUS", "FLANGER", "TREMOLO", "SLICER" };
// v0.34: as figuras do Flanger (um ciclo do LFO), as Divisões e os Padrões do Slicer.
const juce::StringArray BactoneProcessor::flangerSyncNames { "Livre", "1/4", "1/2", "1 compasso", "2 compassos", "4 compassos" };
const juce::StringArray BactoneProcessor::slicerDivNames { "1/4", juce::String::fromUTF8 ("1/8 pontuada"), "1/8", juce::String::fromUTF8 ("1/8 tercina"),
                                                           "1/16", juce::String::fromUTF8 ("1/16 tercina") };
const juce::StringArray BactoneProcessor::slicerPatternNames { "Alternado", "Galope", "Clave", "Sincopado", juce::String::fromUTF8 ("Três e pausa"), "Pulsos" };
// Os nomes dos tipos de boost em inglês nas duas línguas (pedido do utilizador, v0.30).
const juce::StringArray BactoneProcessor::boostTypeNames { "Clean", "Standout Mid", "Standout Hi", "Chubby", "Cozy",
                                                           "Germanium Hi", "Tight", "Transparent", "Tape Pre" };   // os 4 últimos: v0.48
const std::array<const char*, 5> BactoneProcessor::channelKnobIds { "gain", "bass", "mid", "treble", "master" };

BactoneProcessor::BactoneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, &undoManager, "Bactone", createLayout (lingua::dosNomes())),
      presets (params, [this] { restoreExtrasFromState(); abSlots = {}; takePresetSnapshot(); queuePresetProgramChange(); }, [this] { storeChannelKnobs (knobAmp); })
{
    heldNote.fill (-1);
    heldCC.fill (-1);
    ordemSoa = ordemCodigo (nullptr, nullptr);   // a ordem de sempre
    leOrdemDoEstado (true);
    leNaFilaDoEstado (true);
    pGateOn     = raw ("gate_on");
    pGateThresh = raw ("gate_thresh");
    pBoostOn    = raw ("boost_on");
    pBoostLevel = raw ("boost_level");
    pBoostType  = raw ("boost_type");
    pBoostFocus = raw ("boost_focus");
    pBoostBass = raw ("boost_bass");
    pBoostTreble = raw ("boost_treble");
    pBoostDrive = raw ("boost_drive");
    pBoostMix = raw ("boost_mix");
    pBoostSupply = raw ("boost_supply");
    pOdVoice    = raw ("od_voice");
    pOdQuality  = raw ("od_quality");
    pFuzzQuality = raw ("fuzz_quality");
    pOdBass     = raw ("od_bass");
    pOctTone    = raw ("oct_tone");

    pAmp    = raw ("amp");
    pInput  = raw ("input");
    pGain   = raw ("gain");
    pBass   = raw ("bass");
    pMid    = raw ("mid");
    pTreble = raw ("treble");
    pMaster = raw ("master");
    pCab    = raw ("cab");
    pAmpPresence = raw ("amp_presence");
    pAmpDepth    = raw ("amp_depth");
    pAmpPower    = raw ("amp_power");
    pAmpHiss     = raw ("amp_hiss");
    pAmpHum      = raw ("amp_hum");
    pAmpBoost    = raw ("amp_boost");
    pAmpBoostDb  = raw ("amp_boost_level");
    pAmpGate     = raw ("amp_gate");
    pAmpGateDb   = raw ("amp_gate_thresh");
    pAmpRetif    = raw ("amp_rectifier");
    pAmpTipoPot  = raw ("amp_power_type");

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
    params.addParameterListener ("setlist_next", this);
    params.addParameterListener ("setlist_prev", this);
    params.addParameterListener ("od_quality", this);
    params.addParameterListener ("fuzz_quality", this);

    for (auto* table : { &learnedCC, &learnedNote })
        for (auto& target : *table)
            target = -1;
    midiLearnFile = defaultMidiLearnFile();
    loadMidiLearn();
    reloadSetlist();

    for (auto& level : namInputLevels)
        level = std::numeric_limits<double>::quiet_NaN();
    calibrationFile = defaultCalibrationFile();
    loadCalibration();
    nativoLatencia = ampsNativos[0].getLatency (poupanca.load());
    audioSettingsFile = audioSettingsOverride() != juce::File() ? audioSettingsOverride() : defaultAudioSettingsFile();
    loadAudioSettings();
}

BactoneProcessor::~BactoneProcessor()
{
    params.removeParameterListener ("amp", this);
    params.removeParameterListener ("setlist_next", this);
    params.removeParameterListener ("setlist_prev", this);
    params.removeParameterListener ("od_quality", this);
    params.removeParameterListener ("fuzz_quality", this);
    cancelPendingUpdate();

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
    layout.add (ranged ("gate_thresh",  "Gate Limiar", { -80.0f, -20.0f, 0.1f }, -60.0f, "dB"));
    layout.add (ranged ("gate_release", "Gate Fecho",  { 20.0f, 500.0f, 1.0f, 0.5f }, 100.0f, "ms"));
    // Mudar de modelo NAM com a pedaleira (MIDI learn): dois gatilhos. Um toque põe-nos a 1; a
    // janela vê, passa ao modelo seguinte ou anterior do canal que está a tocar e repõe-nos a 0
    // (a lista dos modelos é da janela: com a janela do plugin fechada, não fazem nada).
    layout.add (toggle ("nam_next", "Modelo NAM seguinte", false));
    layout.add (toggle ("nam_prev", "Modelo NAM anterior", false));

    // Redução de ruído com o gate aberto (28/11/2026, queixa de ruído por baixo das notas): o
    // passa-baixo que acompanha a nota (ver fx::NoiseGate) e o filtro de zumbido da corrente.
    layout.add (ranged ("gate_nr", String::fromUTF8 ("Gate Redução de chiado"), { 0.0f, 100.0f, 1.0f }, 60.0f, "%"));
    layout.add (choice ("hum", juce::String::fromUTF8 ("Filtro de zumbido"),
                                                        juce::StringArray { "Desligado", "50 Hz", "60 Hz" }, 0));
    layout.add (toggle ("boost_on",    "Boost", false));
    // O Nível ia até 12 dB; daí para cima entra aos poucos uma saturação suave (ver boostSaturate).
    layout.add (ranged ("boost_level", "Boost Nível", { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (toggle ("comp_on",      "Compressor", false));
    layout.add (knob   ("comp_sustain", "Compressor Sustain", 5.0f));
    layout.add (knob   ("comp_level",   "Compressor Nível", 5.0f));
    layout.add (toggle ("oct_on",      "Octaver", false));
    layout.add (ranged ("oct_level",   "Octaver Oitava", { 0.0f, 100.0f, 0.1f }, 60.0f, "%"));
    layout.add (ranged ("oct_dry",     "Octaver Direto", { 0.0f, 100.0f, 0.1f }, 80.0f, "%"));
    layout.add (choice ("oct_mode", "Octaver Modo", octModeNames, 0));
    // O Octaver tem também a oitava acima e o corte do som direto, que se tocam com as três teclas
    // do mosaico (ou MIDI). Cada tecla de oitava: "Segurar" (só soa enquanto carregada) ou
    // "Trinco" (cada toque liga ou desliga). O "oct_on" continua a ser a oitava abaixo.
    layout.add (toggle ("oct_up_on",     "Octaver Oitava acima", false));
    layout.add (ranged ("oct_up_level",  "Octaver Nível acima", { 0.0f, 100.0f, 0.1f }, 60.0f, "%"));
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
    layout.add (toggle ("trem_on",     "Tremolo", false));
    layout.add (ranged ("trem_rate",   "Tremolo Velocidade", { 0.5f, 12.0f, 0.01f, 0.6f }, 5.0f, "Hz"));
    layout.add (ranged ("trem_depth",  "Tremolo Profundidade", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    // Sincronia como a do delay (um ciclo por figura) e a forma da onda. Por omissão: Livre e
    // Suave, o tremolo de antes (os presets antigos soam igual).
    layout.add (choice ("trem_sync", "Tremolo Sincronia",
                                                        StringArray { "Livre", "1/4", String::fromUTF8 ("1/8 pontuada"), "1/8", String::fromUTF8 ("1/8 tercina"), "1/16" }, 0));
    layout.add (choice ("trem_wave", "Tremolo Onda",
                                                        StringArray { "Suave", "Triangular", "Quadrada" }, 0));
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
    // Setlist: Seguinte / Anterior, para ligar a um pedal pelo MIDI learn.
    layout.add (toggle ("setlist_next", "Setlist Seguinte", false));
    layout.add (toggle ("setlist_prev", "Setlist Anterior", false));

    // MIDI para fora: relógio (24 por tempo) e um Program Change ao carregar cada preset.
    layout.add (toggle ("midi_clock", "Relógio MIDI", false));
    layout.add (ranged ("pc_out", "Program Change ao carregar", { 0.0f, 128.0f, 1.0f }, 0.0f, ""));
    layout.add (ranged ("pc_channel", "Canal do Program Change", { 1.0f, 16.0f, 1.0f }, 1.0f, ""));

    // Looper e metrónomo
    layout.add (ranged ("loop_level", "Loop Nível", { -40.0f, 6.0f, 0.1f }, 0.0f, "dB"));
    layout.add (toggle ("loop_half", "Loop Meia velocidade", false));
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
                                                        StringArray { "Livre", "1/4", String::fromUTF8 ("1/8 pontuada"), "1/8", String::fromUTF8 ("1/8 tercina"), "1/16" }, 0));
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
    layout.add (choice ("arp_attacks", "Arpejo Ataques", arpAttackNames, 1));
    layout.add (ranged ("arp_swing", "Arpejo Swing", { 0.0f, 100.0f, 1.0f }, 0.0f, "%"));
    layout.add (ranged ("arp_gate", "Arpejo Duração", { 10.0f, 100.0f, 1.0f }, 80.0f, "%"));
    layout.add (choice ("arp_wave", "Arpejo Som",
                                                        StringArray { "Pluck", "Quadrada", "Dente de serra", "Sino" }, 0));
    layout.add (knob ("arp_tone", "Arpejo Tom", 6.0f));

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
    // v0.25: a Qualidade do Overdrive e do Fuzz (sobreamostragem: menos aliasing, um pouco de
    // latência). Normal é o som de sempre.
    layout.add (choice ("od_quality", "Overdrive Qualidade", odQualityNames, 0));
    layout.add (choice ("fuzz_quality", "Fuzz Qualidade", qualityNames, 0));
    // v0.26: o Overdrive com mais opções (as vozes Clássico e Corte duro juntam-se no fim do
    // "od_voice"). Os valores de origem dão o som de antes.
    layout.add (choice ("od_diode", juce::String::fromUTF8 ("Overdrive Díodos").toRawUTF8(), odDiodeNames, 0));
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
    layout.add (choice ("delay_voice", "Delay Voz", StringArray { "Digital", "Fita", juce::String::fromUTF8 ("Analógico") }, 0));
    layout.add (ranged ("delay_lowcut", "Delay Corte de graves", hz (20.0f, 800.0f, 120.0f), fx::DelayVoz::graveDesligado, "Hz"));
    layout.add (ranged ("delay_highcut", "Delay Corte de agudos", hz (1000.0f, 20000.0f, 4000.0f), fx::DelayVoz::agudoOrigem, "Hz"));
    layout.add (ranged ("delay_duck", "Delay Ducking", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    layout.add (ranged ("delay_age", "Delay Idade", { 0.0f, 100.0f, 0.1f }, 30.0f, "%"));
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
    layout.add (choice ("awah_type", "Auto-wah Tipo", StringArray { "Passa-banda", "Passa-baixo" }, 0));
    layout.add (knob ("awah_level", "Auto-wah Volume", 5.0f));
    // Pitch (em frente): uma voz transposta, com a afinação fina para o "detune".
    layout.add (toggle ("pitch_on", "Pitch", false));
    layout.add (ranged ("pitch_semi", "Pitch Semitons", { -24.0f, 24.0f, 1.0f }, 12.0f, "st"));
    layout.add (ranged ("pitch_cents", juce::String::fromUTF8 ("Pitch Afinação fina").toRawUTF8(), { -50.0f, 50.0f, 0.1f }, 0.0f, "ct"));
    layout.add (ranged ("pitch_mix", "Pitch Mistura", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    // Slicer (no loop): cortes a tempo, por padrões de passos.
    layout.add (toggle ("slicer_on", "Slicer", false));
    layout.add (choice ("slicer_div", juce::String::fromUTF8 ("Slicer Divisão").toRawUTF8(), slicerDivNames, 2));
    layout.add (choice ("slicer_pattern", juce::String::fromUTF8 ("Slicer Padrão").toRawUTF8(), slicerPatternNames, 0));
    layout.add (ranged ("slicer_depth", "Slicer Profundidade", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    layout.add (ranged ("slicer_smooth", "Slicer Suavidade", { 0.5f, 20.0f, 0.1f }, 3.0f, "ms"));

    // v0.37: o modo de um só botão do Looper (ver loop::BotaoUnico) e o botão que o MIDI learn liga a
    // um pedal (não é automatizável: o anfitrião não carrega em botões de pé).
    layout.add (toggle ("loop_1btn", juce::String::fromUTF8 ("Loop Um só botão MIDI").toRawUTF8(), false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "loop_btn", 1 },
                                                      nome ("loop_btn", juce::String::fromUTF8 ("Loop Botão MIDI").toRawUTF8()), false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));
    // v0.40: a Alimentação do Overdrive (9 V, o de origem e o som de antes nas vozes de curva; 18 V:
    // mais folga, menos compressão, limpa mais ao baixar o volume da guitarra).
    layout.add (choice ("od_supply", juce::String::fromUTF8 ("Overdrive Alimentação").toRawUTF8(), odSupplyNames, 0));
    // v0.41: o amp nativo (ver AmpNativo.h). Só mexem no amp nativo: a Presença e a Ressonância
    // tiram realimentação ao andar de potência nos agudos e nos graves; a Potência é quanto o pré o
    // empurra (mais saturação e "sag"). O Drive, os Graves/Médios/Agudos e o Master são os do amp.
    layout.add (knob ("amp_presence", juce::String::fromUTF8 ("Amp nativo Presença").toRawUTF8(), 5.0f));
    layout.add (knob ("amp_depth", juce::String::fromUTF8 ("Amp nativo Ressonância").toRawUTF8(), 5.0f));
    layout.add (knob ("amp_power", juce::String::fromUTF8 ("Amp nativo Potência").toRawUTF8(), 5.0f));
    // v0.42: o ruído das válvulas no amp nativo (desligado por omissão: a 0 é silêncio digital).
    layout.add (knob ("amp_hiss", juce::String::fromUTF8 ("Amp nativo Chiado").toRawUTF8(), 0.0f));
    layout.add (knob ("amp_hum", juce::String::fromUTF8 ("Amp nativo Zumbido").toRawUTF8(), 0.0f));
    // v0.42: o boost à frente do pré do amp nativo (médios e agudos, até +12 dB) e o gate do Lead
    // (ouve a entrada, fecha depois do pré, com histerese). Desligados por omissão.
    layout.add (toggle ("amp_boost", juce::String::fromUTF8 ("Amp nativo Boost").toRawUTF8(), false));
    layout.add (ranged ("amp_boost_level", juce::String::fromUTF8 ("Amp nativo Boost nível").toRawUTF8(), { 0.0f, 12.0f, 0.1f }, 6.0f, "dB"));
    layout.add (toggle ("amp_gate", juce::String::fromUTF8 ("Amp nativo Gate do Lead").toRawUTF8(), false));
    layout.add (ranged ("amp_gate_thresh", juce::String::fromUTF8 ("Amp nativo Gate do Lead limiar").toRawUTF8(), { -90.0f, -30.0f, 0.1f }, -60.0f, "dB"));
    // v0.45: o retificador da fonte (díodos: o de sempre; válvula: mais sag) e o tipo de andar de
    // potência (o do canal: o de sempre; britânico, americano, classe A pequeno). Globais, como a Potência.
    layout.add (choice ("amp_rectifier", juce::String::fromUTF8 ("Amp nativo Retificador").toRawUTF8(), ampRetificadorNames, 0));
    layout.add (choice ("amp_power_type", juce::String::fromUTF8 ("Amp nativo Tipo de potência").toRawUTF8(), ampTipoPotenciaNames, 0));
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
    layout.add (ranged ("delay_pingpong", "Delay Ping-pong", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    // v0.49: o EQ gráfico de 7 bandas de oitava, ±15 dB (o Seven Sisters; "geq_bands" = 2).
    for (size_t b = 0; b < graphicEq7Ids.size(); ++b)
        layout.add (ranged (graphicEq7Ids[b], String::fromUTF8 ("EQ 7 bandas ") + String::fromUTF8 (graphicEq7Names[b]), { -15.0f, 15.0f, 0.1f }, 0.0f, "dB"));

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
    cargaPico = 0.0f;
    cargaEstouros = 0;
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;
    const juce::dsp::ProcessSpec mono  { sampleRate, (juce::uint32) samplesPerBlock, 1 };
    const juce::dsp::ProcessSpec stereo { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    // Pedais
    gate.prepare (sampleRate, samplesPerBlock);
    humFilter.prepare (sampleRate);
    boostGain.prepare (mono);
    boostGain.setRampDurationSeconds (0.02);
    boostSat.reset (sampleRate, 0.05);
    boostSat.setCurrentAndTargetValue (0.0f);
    boostAdaa.reset (boostResiduoAntiderivada);
    boostQuente.prepare (sampleRate);
    boostMais.prepare (sampleRate, samplesPerBlock);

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
    for (auto& c : convolutions)
        c.prepare (mono);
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
    for (int a = 0; a < numAmps; ++a)
    {
        ampsNativos[(size_t) a].prepare (sampleRate, samplesPerBlock);
        ampsNativosB[(size_t) a].prepare (sampleRate, samplesPerBlock);
        varCanais[(size_t) a] = { varQuer[(size_t) a].load(), 0 };
        alinhNativo[(size_t) a].buffer.assign (8192, 0.0f);
        alinhNativo[(size_t) a].write = 0;
        nativoCanais[(size_t) a] = { nativoQuer[(size_t) a].load(), 0 };
    }
    nativoOutro.assign ((size_t) samplesPerBlock, 0.0f);
    varOutro.assign ((size_t) samplesPerBlock, 0.0f);
    canalSaindo = -1;
    canalFade = 0;
    canalSaida.assign ((size_t) samplesPerBlock, 0.0f);
    canalGanho.assign ((size_t) samplesPerBlock, 1.0f);
    irSaida.setSize (1, samplesPerBlock);
    preparaColunas (sampleRate, samplesPerBlock);
    juce::ignoreUnused (amp);
    nativoLatencia = ampsNativos[0].getLatency (poupanca.load());
    updateLatency();

    // Efeitos
    delayLine.setMaximumDelayInSamples ((int) (sampleRate * maxDelaySeconds) + 1);
    delayLine.prepare (mono);
    delayLine.reset();
    delayVoz.prepare (sampleRate);
    pingVoz.prepare (sampleRate);
    delaySamples.reset (sampleRate, 0.25);
    delayMix.reset (sampleRate, 0.05);
    delayInput.reset (sampleRate, 0.01);
    delaySamples.setCurrentAndTargetValue (pDelayTime->load() * 0.001f * (float) sampleRate);

    reverbAlg.prepare (sampleRate, samplesPerBlock);
    reverbAlgAtivo = false;
    reverbWetGain.reset (sampleRate, 0.05);
    reverbDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.3) + 1);   // pré-atraso até 35 + 250 ms
    reverbDelay.prepare (stereo);
    reverbDelay.reset();
    reverbWet.setSize (2, samplesPerBlock);
    reverbIn.setSize (2, samplesPerBlock);
    reverbDry.reset (sampleRate, 0.05);
    reverbPredelay.reset (sampleRate, 0.1);
    springMix.reset (sampleRate, 0.05);   // o tipo Mola (o updateReverb põe-lhe o valor)
    updateReverb (true);

    pingLine.setMaximumDelayInSamples ((int) (sampleRate * maxDelaySeconds) + 1);
    pingLine.prepare (stereo);
    pingLine.reset();
    pingSamples.reset (sampleRate, 0.25);
    pingSamples.setCurrentAndTargetValue (pDelayTime->load() * 0.001f * (float) sampleRate);
    pingMix.reset (sampleRate, 0.05);
    pingCruza.reset (sampleRate, 0.05);
    pingInput.reset (sampleRate, 0.01);
    pingIdle = 0;

    arpeggiator.prepare (sampleRate, samplesPerBlock);
    arpInput.setSize (1, samplesPerBlock);
    arpOutput.setSize (1, samplesPerBlock);
    gateChave.setSize (1, samplesPerBlock);
    chunkMidiIn.ensureSize (2048);
    chunkMidiOut.ensureSize (2048);

    // Pedais novos, chorus, pedal de volume e afinador
    wah.prepare (sampleRate);
    octaver.prepare (sampleRate);
    fuzz.prepare (sampleRate, samplesPerBlock);
    overdrive.prepare (sampleRate, samplesPerBlock);
    pedalLatency = (fuzzDisponivel ? fuzz.getQualityLatency (qualidadeEfetiva (pFuzzQuality)) : 0) + overdrive.getQualityLatency (qualidadeOd());
    updateLatency();
    tremolo.prepare (sampleRate);
    phaser.prepare (sampleRate);
    univibe.prepare (sampleRate);
    flanger.prepare (sampleRate);
    autoWah.prepare (sampleRate);
    pitchShifter.prepare (sampleRate);
    slicer.prepare (sampleRate);
    parametricEq.prepare (sampleRate);
    springReverb.prepare (sampleRate);
    springIn.setSize (1, samplesPerBlock);
    reverbSpring.setSize (2, samplesPerBlock);
    springAtivo = false;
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
    chorusSide.setSize (1, samplesPerBlock);
    exprVolume.reset (sampleRate, 0.03);
    exprVolume.setCurrentAndTargetValue (1.0f);
    tunerMute.reset (sampleRate, 0.02);
    tunerMute.setCurrentAndTargetValue (pTunerOn->load() > 0.5f ? 0.0f : 1.0f);
    pitchTracker.prepare (sampleRate);

    compressor.prepare (sampleRate);
    graphicEq.prepare (sampleRate);
    graphicEqR.prepare (sampleRate);
    eqPosSoa = juce::jlimit (0, 2, (int) params.getRawParameterValue ("geq_pos")->load());
    for (int c = 0; c < 2; ++c)
    {
        ordemGanho[(size_t) c].reset (sampleRate, 0.006);
        ordemGanho[(size_t) c].setCurrentAndTargetValue (1.0f);
    }
    ordemSoa = ordemPedida.le();
    metronome.prepare (sampleRate);
    guitarSynth.prepare (sampleRate);
    synthBypass.prepare (sampleRate);
    synthOut.setSize (1, samplesPerBlock);
    synthMix.reset (sampleRate, 0.05);
    synthMix.setCurrentAndTargetValue (pSynthMix->load() * 0.01f);
    synthWasActive = false;
    looper.prepare (sampleRate, 60.0);   // até 60 s de loop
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

// --- Boost Quente ---

// Saturação de um andar a transístor de efeito de campo, normalizada (inclinação 1 em zero):
// (tanh (u/folga + b) - tanh b) / (1 - tanh² b) x folga. Um lado comprime mais cedo do que o outro
// (harmónicos pares, como a corrente de dreno, que cresce com o quadrado da tensão).
double BactoneProcessor::BoostQuente::curva (double u)
{
    const double t = std::tanh (bias);
    return (std::tanh (u / folga + bias) - t) / (1.0 - t * t) * folga;
}

double BactoneProcessor::BoostQuente::curvaAntiderivada (double u)
{
    const double t = std::tanh (bias);
    return (folga * folga * (adaa::logCosh (u / folga + bias) - adaa::logCosh (bias)) - folga * t * u) / (1.0 - t * t);
}

void BactoneProcessor::BoostQuente::prepare (double sampleRate)
{
    rate = sampleRate;
    mistura.reset (sampleRate, 0.02);
    mistura.setCurrentAndTargetValue (0.0f);
    trim.reset (sampleRate, 0.05);
    brilho.reset (sampleRate, 0.05);
    brilho.setCurrentAndTargetValue (7500.0f);
    entradaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (12000.0, 0.4 * sampleRate) / sampleRate));
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 20.0 / sampleRate);
    reset();
}

void BactoneProcessor::BoostQuente::reset()
{
    adaa.reset (curvaAntiderivada);
    saida.reset();
    saida.poe (fx::BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (rate, juce::jmin (brilho.getTargetValue(), (float) (0.45 * rate)), 0.6f)));
    entrada = dc = dcPrev = 0.0f;
}

void BactoneProcessor::BoostQuente::process (float* d, int n, bool ativo, float focoHz, float trimDb)
{
    mistura.setTargetValue (ativo ? 1.0f : 0.0f);
    if (! mistura.isSmoothing() && mistura.getCurrentValue() == 0.0f)
        return;   // desligado (os estados ficam limpos: ver abaixo)
    if (mistura.getCurrentValue() == 0.0f)
    {
        // A entrar: começa limpo, com o brilho e o volume já certos.
        brilho.setCurrentAndTargetValue (focoHz);
        trim.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (trimDb));
        reset();
    }
    trim.setTargetValue (juce::Decibels::decibelsToGain (trimDb));
    brilho.setTargetValue (focoHz);
    for (int pos = 0; pos < n; pos += fx::BiquadSuave::passo)
    {
        const int k = juce::jmin (fx::BiquadSuave::passo, n - pos);
        if (brilho.isSmoothing())
            saida.vaiPara (fx::BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (
                               rate, juce::jmin (brilho.skip (k), (float) (0.45 * rate)), 0.6f)), k);
        for (int i = pos; i < pos + k; ++i)
        {
            const float x = d[i];
            entrada += entradaCoef * (x - entrada);   // a capacidade de entrada: o "fizz" não satura
            float y = adaa.process ((double) entrada, curva, curvaAntiderivada);
            dc = dcCoef * (dc + y - dcPrev);           // sem a parte contínua da assimetria
            dcPrev = y;
            y = saida.process (dc) * trim.getNextValue();
            d[i] = x + mistura.getNextValue() * (y - x);
        }
    }
    saida.fimDoBloco();
}

void BactoneProcessor::updateBoost (bool on, bool force)
{
    const int tipo = juce::jlimit (0, boostTypeNames.size() - 1, (int) pBoostType->load());
    const float foco = juce::jlimit (0.0f, 10.0f, pBoostFocus->load());
    if (! force && (int) on == lastBoostOn && tipo == lastBoostType && foco == lastBoostFocus)
        return;

    // Dois filtros por tipo, um de prateleira nos graves e uma bossa; o Foco desloca a bossa uma
    // oitava para cada lado (a 5 fica onde está escrito). Desligado (e no tipo Limpo), os filtros
    // ficam neutros (0 dB) em vez de saírem da cadeia: sem estalos. Os coeficientes fazem-se em
    // arrays (sem reservar memória: o Foco mexe-se com o som a passar).
    //   Médios  - o Boost de sempre: -6 dB abaixo de 150 Hz, +5 dB a 800 Hz.
    //   Agudos  - o "treble booster" clássico: os graves e os médios-graves descem 10 dB e há
    //             uma bossa de +4 dB a 2,5 kHz (o Foco desloca as duas coisas).
    //   Gordo   - +3 dB abaixo de 200 Hz e +5 dB a 300 Hz.
    // O acerto de volume de cada tipo novo (boostTrimDb) deixa-o tão alto como o Médios com o
    // mesmo Nível (medido com a guitarra sintética dos testes; o Limpo é só o Nível, sem acerto).
    // No Agudos o acerto acompanha o Foco (a prateleira sobe com ele e leva mais som).
    using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto sr = currentSampleRate;
    const float k = std::pow (2.0f, (foco - 5.0f) / 5.0f);
    float shelfHz = 150.0f, shelfDb = 0.0f, peakHz = 800.0f, peakQ = 0.8f, peakDb = 0.0f, trim = 0.0f;
    if (on)
        switch (tipo)
        {
            case boostMids:   shelfDb = -6.0f;  peakHz = 800.0f * k;  peakDb = 5.0f; break;
            case boostTreble: shelfHz = 700.0f * k; shelfDb = -10.0f; peakHz = 2500.0f * k; peakQ = 0.7f; peakDb = 4.0f; trim = 5.1f + 0.53f * (foco - 5.0f); break;
            case boostFat:    shelfHz = 200.0f; shelfDb = 3.0f; peakHz = 300.0f * k; peakQ = 0.7f; peakDb = 5.0f; trim = -1.4f; break;
            // Quente: graves um pouco apertados e uma bossa larga e leve; o Foco aqui é o brilho
            // (o passa-baixo de saída, em BoostQuente).
            case boostWarm:   shelfHz = 100.0f; shelfDb = -3.0f; peakHz = 1000.0f; peakQ = 0.6f; peakDb = 2.0f; trim = 1.2f; break;
            // v0.48. Germânio: o treble booster de um transístor de germânio (corta mais graves do
            // que o Agudos, bossa mais alta, e satura sempre um pouco, muito assimétrico).
            case boostGermanio: shelfHz = 900.0f * k; shelfDb = -14.0f; peakHz = 3200.0f * k; peakQ = 0.8f; peakDb = 3.0f; trim = 6.6f; break;
            // Aperto: tira os graves antes de um amp de muito ganho (mais definição, menos lama) e
            // uma presença leve; limpo.
            case boostTight:  shelfHz = 280.0f * k; shelfDb = -12.0f; peakHz = 1600.0f * k; peakQ = 0.7f; peakDb = 2.0f; trim = 3.2f; break;
            // Transparente: quase plano (uma bossa larga e leve), para empurrar sem mudar o timbre.
            case boostTransparente: shelfHz = 120.0f; shelfDb = -1.5f; peakHz = 1000.0f * k; peakQ = 0.5f; peakDb = 1.5f; trim = 1.1f; break;
            // Fita: o pré-amplificador de um eco de fita (graves um pouco apertados, brilho largo em
            // cima, e um andar a transístor de efeito de campo que satura sempre um pouco).
            case boostFita:   shelfHz = 100.0f; shelfDb = -4.5f; peakHz = 4500.0f * k; peakQ = 0.5f; peakDb = 4.0f; trim = 1.2f; break;
            default: break;
        }
    peakHz = juce::jmin (peakHz, (float) (0.45 * sr));
    const float alvos[5] = { shelfHz, shelfDb, peakHz, peakQ, peakDb };
    for (size_t k = 0; k < boostFiltro.size(); ++k)
        if (force)
            boostFiltro[k].setCurrentAndTargetValue (alvos[k]);
        else
            boostFiltro[k].setTargetValue (alvos[k]);
    if (force)
    {
        boostLow.poe (fx::BiquadSuave::deJuce (Arr::makeLowShelf (sr, shelfHz, 0.707f, dbGain (shelfDb))));
        boostMid.poe (fx::BiquadSuave::deJuce (Arr::makePeakFilter (sr, peakHz, peakQ, dbGain (peakDb))));
    }
    boostTrimDb = trim;
    lastBoostOn = (int) on;
    lastBoostType = tipo;
    lastBoostFocus = foco;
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
    const float pre = params.getRawParameterValue ("reverb_predelay")->load();
    const int type = juce::jlimit (0, 3, (int) params.getRawParameterValue ("reverb_type")->load());
    // O resto dos botões (amortecimento, shimmer, hold) vai direto para os ajustes, a cada bloco.
    reverbAjustes.tamanho = size * 0.01f;
    reverbAjustes.amortecimento = params.getRawParameterValue ("reverb_damp")->load() * 0.01f;
    reverbAjustes.shimmer = params.getRawParameterValue ("reverb_shimmer")->load() * 0.01f;
    reverbAjustes.semitons = (int) params.getRawParameterValue ("reverb_shimmer_int")->load() == 1 ? 7 : 12;
    reverbAjustes.hold = params.getRawParameterValue ("reverb_hold")->load() > 0.5f;
    if (type <= 2)
        reverbAjustes.motor = type;
    if (! force && on == lastRevOn && size == lastRevSize && mix == lastRevMix && type == lastRevType && pre == lastRevPre)
        return;

    // Desligado, o wet desce a zero com rampa. O som direto é misturado à parte (reverbDry),
    // porque o wet passa por um pré-atraso.
    // Tipos (v0.27; antes eram todos o reverb do JUCE, o de Jezar, com o mesmo volume e a mesma cauda):
    //   Sala  - FDN de 8 linhas curtas, agudos amortecidos, sem pré-atraso;
    //   Plate - o tanque de Dattorro, brilhante e denso, 12 ms de pré-atraso;
    //   Hall  - FDN de linhas longas, 35 ms de pré-atraso (o som direto ouve-se antes das reflexões).
    //   Mola  - o reverb de mola (fx::SpringReverb, v0.25), à parte (os outros ficam calados); o
    //           Tamanho é o decaimento (T60 de 1 a 4 s). A mola tem o seu próprio atraso (a primeira
    //           volta), por isso não leva pré-atraso, nem amortecimento, shimmer ou hold.
    // O Pré-atraso do botão soma-se ao de cada tipo (0 = o de sempre).
    const float m = on > 0.5f ? mix * 0.01f : 0.0f, s = size * 0.01f;
    const bool mola = type == 3;
    springMix.setTargetValue (mola ? m : 0.0f);
    springDecay = fx::SpringReverb::decayFor (s);
    const float predelayMs = (type == 1 ? 12.0f : type == 2 ? 35.0f : 0.0f) + pre;
    // O reverb antigo saía com 1,5 x a Mistura (3 x o wetLevel de m / 2); o novo já vem acertado.
    reverbWetGain.setTargetValue (mola ? 0.0f : m);
    // O juce::Reverb multiplicava o som direto por 2 (dryScaleFactor): toda a calibração de
    // volumes foi feita assim, por isso o som direto mantém esse ganho.
    reverbDry.setTargetValue (2.0f * (1.0f - m * 0.4f));
    reverbPredelay.setTargetValue (predelayMs * 0.001f * (float) currentSampleRate);
    if (force)
    {
        reverbDry.setCurrentAndTargetValue (reverbDry.getTargetValue());
        reverbPredelay.setCurrentAndTargetValue (reverbPredelay.getTargetValue());
        springMix.setCurrentAndTargetValue (springMix.getTargetValue());
        reverbWetGain.setCurrentAndTargetValue (reverbWetGain.getTargetValue());
    }

    lastRevOn = on; lastRevSize = size; lastRevMix = mix; lastRevType = type; lastRevPre = pre;
}

void BactoneProcessor::processReverb (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples)
{
    updateReverb (false);
    reverbWet.setSize (2, numSamples, false, false, true);
    reverbWet.clear();
    // Sala, Plate e Hall: só correm com o wet a soar (ou a descer); ao voltar, recomeçam vazios.
    const bool algAtivo = reverbWetGain.isSmoothing() || reverbWetGain.getTargetValue() > 0.0f;
    if (algAtivo)
    {
        if (! reverbAlgAtivo)
        {
            reverbAlg.reset();
            reverbDelay.reset();
        }
        reverbIn.setSize (2, numSamples, false, false, true);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* in = buffer.getReadPointer (ch);
            auto* out = reverbIn.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                reverbDelay.pushSample (ch, in[i]);
                out[i] = reverbDelay.popSample (ch, ch == 0 ? reverbPredelay.getNextValue() : reverbPredelay.getCurrentValue());
            }
        }
        reverbAlg.process (reverbIn.getReadPointer (0), numChannels > 1 ? reverbIn.getReadPointer (1) : nullptr,
                           reverbWet.getWritePointer (0), numChannels > 1 ? reverbWet.getWritePointer (1) : nullptr,
                           numSamples, reverbAjustes);
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = reverbWetGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                reverbWet.getWritePointer (ch)[i] *= g;
        }
    }
    else
        reverbPredelay.skip (numSamples);
    reverbAlgAtivo = algAtivo;

    // A mola ouve o som antes do pré-atraso (a soma dos dois lados); sai já misturada no wet.
    const bool molaAtiva = springMix.isSmoothing() || springMix.getTargetValue() > 0.0f;
    if (molaAtiva)
    {
        if (! springAtivo)
            springReverb.reset();   // volta a ligar sem restos de quando tocou antes
        springIn.setSize (1, numSamples, false, false, true);
        auto* entrada = springIn.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
        {
            float soma = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                soma += buffer.getSample (ch, i);
            entrada[i] = soma / (float) juce::jmax (1, numChannels);
        }
        reverbSpring.setSize (2, numSamples, false, false, true);
        auto* esquerda = reverbSpring.getWritePointer (0);
        auto* direita = numChannels > 1 ? reverbSpring.getWritePointer (1) : nullptr;
        springReverb.process (entrada, esquerda, direita, numSamples, springDecay, poupanca.load (std::memory_order_relaxed));
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = springMix.getNextValue();
            reverbWet.getWritePointer (0)[i] += g * esquerda[i];
            if (direita != nullptr)
                reverbWet.getWritePointer (1)[i] += g * direita[i];
        }
    }
    springAtivo = molaAtiva;
    cortaReverb (numChannels, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float dry = reverbDry.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] = buffer.getSample (ch, i) * dry + reverbWet.getSample (ch, i);
    }
}

// Corte de graves e de agudos na cauda (v0.49). Nos extremos (20 Hz e 20 kHz) não corre: o som de
// antes, amostra a amostra. Ao ligar, os filtros começam no extremo e deslizam até ao valor.
void BactoneProcessor::cortaReverb (int numChannels, int numSamples)
{
    const float g = params.getRawParameterValue ("reverb_lowcut")->load();
    const float a = params.getRawParameterValue ("reverb_highcut")->load();
    const bool quer = g > 20.5f || a < 19990.0f;
    const auto sr = currentSampleRate;
    auto coefsG = [sr] (float hz) { return fx::BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sr, hz, 0.7071f)); };
    auto coefsA = [sr] (float hz) { return fx::BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (sr, juce::jmin (hz, (float) (sr * 0.45)), 0.7071f)); };
    if (! quer && ! reverbCortes)
        return;
    if (quer && ! reverbCortes)
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            reverbCorteG[ch].reset(); reverbCorteG[ch].poe (coefsG (20.0f));
            reverbCorteA[ch].reset(); reverbCorteA[ch].poe (coefsA (20000.0f));
        }
        reverbCorteGHz = 20.0f; reverbCorteAHz = 20000.0f;
    }
    if (g != reverbCorteGHz || a != reverbCorteAHz)
    {
        const auto kg = coefsG (g), ka = coefsA (a);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            reverbCorteG[ch].vaiPara (kg, numSamples);
            reverbCorteA[ch].vaiPara (ka, numSamples);
        }
        reverbCorteGHz = g; reverbCorteAHz = a;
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
    // Volta a não correr quando os dois chegam ao extremo e acabam de deslizar.
    reverbCortes = quer || reverbCorteG[0].aDeslizar() || reverbCorteA[0].aDeslizar();
}

void BactoneProcessor::processPingPong (juce::AudioBuffer<float>& buffer, int numSamples, bool active)
{
    // Ping-pong: duas linhas de atraso cruzadas. A guitarra entra só na esquerda; cada repetição
    // passa para o outro lado (esquerda, direita, esquerda...). Desligar (ou mudar para Mono)
    // corta a entrada e as repetições que lá estão desvanecem.
    if (buffer.getNumChannels() < 2)
        return;
    pingInput.setTargetValue (active && pDelayOn->load() > 0.5f ? 1.0f : 0.0f);
    if (pingInput.isSmoothing() || pingInput.getTargetValue() > 0.0f)
        pingIdle = 0;
    else if (pingIdle > (juce::int64) (12.0 * currentSampleRate))
        return;   // sem entrada há 12 s: as repetições já morreram (a linha foi limpa)
    else if ((pingIdle += numSamples) > (juce::int64) (12.0 * currentSampleRate))
    {
        pingLine.reset();
        pingVoz.reset();
        return;
    }

    const float fb = pDelayFb->load() * 0.01f;
    const float maxSamples = (float) (currentSampleRate * maxDelaySeconds) - 2.0f;
    pingSamples.setTargetValue (juce::jmin (currentDelayMs.load() * 0.001f * (float) currentSampleRate, maxSamples));
    pingMix.setTargetValue (pDelayMix->load() * 0.01f);
    pingCruza.setTargetValue (pingPongAgora());
    pingVoz.ajusta (delayAjustes(), pingSamples.getTargetValue());

    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        pingLine.setDelay (pingVoz.tempo (pingSamples.getNextValue(), maxSamples));
        const float wl = pingLine.popSample (0), wr = pingLine.popSample (1);
        const auto ll = pingVoz.le (0, wl), lr = pingVoz.le (1, wr);   // repetições cada vez mais escuras
        const float seco = 0.5f * (l[i] + r[i]);
        const float in = seco * pingInput.getNextValue();
        // Cruza: 1 = o ping-pong de sempre (entra à esquerda, cada repetição muda de lado); abaixo
        // disso, a direita também ouve a guitarra e cada repetição fica em parte do mesmo lado.
        const float c = pingCruza.getNextValue();
        pingLine.pushSample (0, pingVoz.grava (0, in + (lr.retorno * c + ll.retorno * (1.0f - c)) * fb));
        pingLine.pushSample (1, pingVoz.grava (1, in * (1.0f - c) + (ll.retorno * c + lr.retorno * (1.0f - c)) * fb));
        const float mx = pingMix.getNextValue() * pingVoz.ganhoDucking (seco);
        l[i] += ll.mistura * mx;
        r[i] += lr.mistura * mx;
    }
}

// --- Cabine por IR ---

bool BactoneProcessor::loadImpulseResponse (int amp, const juce::File& file)
{
    if (amp < 0 || amp >= numAmps)
        return false;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    // Ficheiros estragados: sem amostras, ou com uma taxa absurda (um AIFF guarda-a num número de
    // vírgula flutuante, que pode vir NaN ou infinito).
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0
        || ! (reader->sampleRate >= 4000.0 && reader->sampleRate <= 768000.0))
        return false;

    // Só o primeiro canal e no máximo 1 s: as IR de coluna têm poucas dezenas de milissegundos.
    const int length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) reader->sampleRate);
    juce::AudioBuffer<float> ir (1, length);
    reader->read (&ir, 0, length, 0, true, false);

    // Um WAV de vírgula flutuante pode trazer NaN ou infinitos: essas amostras ficam a zero.
    for (int i = 0; i < length; ++i)
        if (! std::isfinite (ir.getSample (0, i)))
            ir.setSample (0, i, 0.0f);

    // Ajusta a IR a uma energia fixa (irReferenceEnergy): trocar de cabine não dá saltos de
    // volume, seja qual for o nível a que a IR foi gravada. (A normalização do JUCE deixava o som
    // cerca de 28 dB mais baixo.)
    const double energy = impulseEnergy (ir);
    if (! std::isfinite (energy) || energy <= 1.0e-12)
        return false;
    ir.applyGain ((float) std::sqrt (irReferenceEnergy (reader->sampleRate) / energy));

    // A Convolution prepara a IR numa thread própria e troca-a sem interromper o áudio; o pedido
    // chega-lhe pela thread de áudio (ver IrTroca).
    apagaIrsUsadas();
    delete irCanais[(size_t) amp].entrada.exchange (new IrTroca { std::move (ir), reader->sampleRate }, std::memory_order_acq_rel);
    irLoaded[(size_t) amp] = true;
    params.state.setProperty (irProperty (amp), file.getFullPathName(), nullptr);
    return true;
}

void BactoneProcessor::apanhaIrs()
{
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
        const juce::File ir (params.state.getProperty (irProperty (amp)).toString());
        if (! ir.existsAsFile() || ! loadImpulseResponse (amp, ir))
            clearImpulseResponse (amp);
    }

    // O amp nativo de cada canal (v0.41): lê-se antes de carregar os modelos, que o desligam.
    std::array<bool, numAmps> nativos {};
    for (int amp = 0; amp < numAmps; ++amp)
        nativos[(size_t) amp] = (bool) params.state.getProperty (nativoProperty (amp), false);

    for (int amp = 0; amp < numAmps; ++amp)
    {
        const juce::File model (params.state.getProperty (namProperty (amp)).toString());
        juce::String error;
        if (! model.existsAsFile())
            clearNamModel (amp);
        else if (getNamModelFile (amp) != model)
            if (! loadNamModel (amp, model, error))
                clearNamModel (amp);
    }
    for (int amp = 0; amp < numAmps; ++amp)
    {
        setNativeAmp (amp, nativos[(size_t) amp]);
        setNativeVariant (amp, (int) params.state.getProperty (nativoVarProperty (amp), 0));
    }
    leColunasDoEstado();
}

// --- Modelos NAM ---

bool BactoneProcessor::loadNamModel (int amp, const juce::File& file, juce::String& error)
{
    if (amp < 0 || amp >= numAmps)
        return false;

    // Ler e preparar o modelo pode demorar: faz-se aqui, antes do trinco.
    auto model = NamModel::load (file, currentSampleRate, currentBlockSize, error);
    if (model == nullptr)
        return false;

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
    setNativeAmp (amp, false);   // escolher um modelo é escolher o NAM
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

    setNativeAmp (amp, false);   // "sem modelo" é o som direto, não o amp nativo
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
}

void BactoneProcessor::setInputCalibration (bool on, double dbu)
{
    calibrationOn = on;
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
    const double level = getNamInputLevel (amp);
    if (! calibrationOn.load() || ! std::isfinite (level))
        return 0.0;
    return juce::jlimit (-30.0, 30.0, interfaceDbu.load() - level);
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
    pedalLatency = (fuzzDisponivel ? fuzz.getQualityLatency (qualidadeEfetiva (pFuzzQuality)) : 0) + overdrive.getQualityLatency (qualidadeOd());
    nativoLatencia = ampsNativos[0].getLatency (on);   // a poupança põe o amp nativo a 2x (4 amostras em vez de 6)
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
    // A da reamostragem do modelo NAM do canal (mesmo com o amp nativo ligado). A do amp nativo (a
    // sobreamostragem: 6 amostras a 4x, 4 a 2x na poupança de CPU) só se conta com a opção «Compensar a
    // latência do amp nativo», e então em todos os canais: se contasse só com ele ligado, a latência
    // mudava a meio da troca NAM <-> Nativo e o caminho que toca saltava de sítio (estalava).
    // Sem a opção, cobre-a a dos modelos, quando há.
    const int nam = namLatencies[(size_t) amp].load();
    return compensaNativo.load() ? juce::jmax (nam, nativoLatencia.load()) : nam;
}

juce::File BactoneProcessor::defaultAudioSettingsFile()
{
    return pastaUtilizador().getChildFile (juce::String::fromUTF8 ("Definições de áudio.xml"));
}

void BactoneProcessor::setAudioSettingsFile (const juce::File& file)
{
    audioSettingsFile = file;
    compensaNativo = false;
    loadAudioSettings();
    updateLatency();
}

void BactoneProcessor::loadAudioSettings()
{
    auto xml = juce::XmlDocument::parse (audioSettingsFile);
    if (xml == nullptr || ! xml->hasTagName ("DefinicoesAudio"))
        return;
    compensaNativo = xml->getBoolAttribute ("compensarAmpNativo", false);
}

void BactoneProcessor::setNativeLatencyCompensation (bool on)
{
    if (compensaNativo.exchange (on) != on)
        updateLatency();
    juce::XmlElement xml ("DefinicoesAudio");
    xml.setAttribute ("compensarAmpNativo", on);
    audioSettingsFile.getParentDirectory().createDirectory();
    xml.writeTo (audioSettingsFile);
}

void BactoneProcessor::setNativeAmp (int amp, bool on)
{
    if (amp < 0 || amp >= numAmps)
        return;
    if (on)
        params.state.setProperty (nativoProperty (amp), true, nullptr);
    else
        params.state.removeProperty (nativoProperty (amp), nullptr);
    nativoQuer[(size_t) amp].store (on);
}

void BactoneProcessor::setNativeVariant (int amp, int variante)
{
    if (amp < 0 || amp >= numAmps)
        return;
    variante = juce::jlimit (0, ampnativo::Amp::numVariantes - 1, variante);
    // A A não se escreve: um estado ou preset sem "nativoVarN" é o de antes.
    if (variante != 0)
        params.state.setProperty (nativoVarProperty (amp), variante, nullptr);
    else
        params.state.removeProperty (nativoVarProperty (amp), nullptr);
    varQuer[(size_t) amp].store (variante);
}

void BactoneProcessor::apanhaNativos (int ativo, int saindo)
{
    for (int a = 0; a < numAmps; ++a)
    {
        auto& nc = nativoCanais[(size_t) a];
        const bool quer = nativoQuer[(size_t) a].load();
        if (nc.fade > 0 || quer == nc.soa)
            continue;
        const bool toca = a == ativo || a == saindo;
        // A tocar, espera que acabe um crossfade de modelos neste canal ou uma troca de canal (o
        // equalizador do amp só pode correr uma vez por bloco).
        if (toca && (namCanais[(size_t) a].fade > 0 || canalFade > 0))
            continue;
        nc.soa = quer;
        if (quer)
        {
            // O amp nativo volta a tocar: já com a variação escolhida, sem troca.
            varCanais[(size_t) a] = { varQuer[(size_t) a].load(), 0 };
            ampNativo (a, varCanais[(size_t) a].soa).reset();
            std::fill (alinhNativo[(size_t) a].buffer.begin(), alinhNativo[(size_t) a].buffer.end(), 0.0f);
        }
        else
        {
            auto& al = alinhamentos[(size_t) a][(size_t) alinhamentoAtual[(size_t) a]];
            std::fill (al.buffer.begin(), al.buffer.end(), 0.0f);
        }
        nc.fade = toca && namJaTocou ? namFadeLength : 0;
    }
}

void BactoneProcessor::processNativo (float* d, int n, int amp)
{
    ampnativo::Amp::Botoes b;
    b.drive = pGain->load();
    b.graves = pBass->load();
    b.medios = pMid->load();
    b.agudos = pTreble->load();
    b.presenca = pAmpPresence->load();
    b.ressonancia = pAmpDepth->load();
    b.potencia = pAmpPower->load();
    b.chiado = pAmpHiss->load();
    b.zumbido = pAmpHum->load();
    b.boost = pAmpBoost->load() > 0.5f;
    b.boostDb = pAmpBoostDb->load();
    b.gate = pAmpGate->load() > 0.5f;
    b.gateLimiarDb = pAmpGateDb->load();
    b.retificador = juce::roundToInt (pAmpRetif->load());
    b.tipoPotencia = juce::roundToInt (pAmpTipoPot->load());
    const bool leve = poupanca.load (std::memory_order_relaxed);

    // A variação A/B: trocar a tocar faz um crossfade (as duas tocam namFadeLength amostras).
    auto& vc = varCanais[(size_t) amp];
    if (vc.fade == 0 && varQuer[(size_t) amp].load() != vc.soa)
    {
        vc.soa = varQuer[(size_t) amp].load();
        ampNativo (amp, vc.soa).reset();
        vc.fade = namFadeLength;
    }
    auto& a = ampNativo (amp, vc.soa);
    if (vc.fade > 0)
    {
        n = juce::jmin (n, (int) varOutro.size());
        float* sai = varOutro.data();
        std::copy (d, d + n, sai);
        ampNativo (amp, 1 - vc.soa).process (sai, n, b, leve);
        a.process (d, n, b, leve);
        for (int i = 0; i < n && vc.fade > 0; ++i, --vc.fade)
        {
            const float t = 1.0f - (float) vc.fade / (float) namFadeLength;
            const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
            d[i] = g * d[i] + (1.0f - g) * sai[i];
        }
    }
    else
        a.process (d, n, b, leve);
    alignAmpPath (alinhNativo[(size_t) amp], d, n, a.getLatency (leve));
}

BactoneProcessor::CaminhoAmp BactoneProcessor::processAmp (float* d, int n, int amp)
{
    auto& nc = nativoCanais[(size_t) amp];
    n = juce::jmin (n, (int) nativoOutro.size());
    if (nc.fade == 0)
    {
        if (nc.soa)
        {
            processNativo (d, n, amp);
            return { false, true };
        }
        const bool modelo = processNam (d, n, amp);
        return { modelo, modelo };
    }

    // A troca NAM <-> Nativo: os dois caminhos tocam e cruzam-se (cosseno levantado, como as outras
    // trocas). O equalizador do amp é do caminho NAM: aplica-se aqui, só a ele.
    float* outro = nativoOutro.data();
    std::copy (d, d + n, outro);
    float* caminhoNam = nc.soa ? outro : d;
    float* caminhoNativo = nc.soa ? d : outro;
    const bool modelo = processNam (caminhoNam, n, amp);
    processNativo (caminhoNativo, n, amp);
    if (modelo)
    {
        updateToneStack (false);
        processToneStack (caminhoNam, n);
    }
    for (int i = 0; i < n; ++i)
    {
        if (nc.fade > 0)
        {
            const float t = 1.0f - (float) nc.fade / (float) namFadeLength;
            const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
            d[i] = g * d[i] + (1.0f - g) * outro[i];
            --nc.fade;
        }
    }
    return { false, true };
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
    using namespace MidiMap;
    switch (note)
    {
        case padBoost:   toggleParam ("boost_on");  break;
        case padOctaver: toggleParam ("oct_on");    break;
        case padFuzz:    if (fuzzDisponivel) toggleParam ("fuzz_on"); break;
        case padReverb:  toggleParam ("reverb_on"); break;
        case padDelay:   toggleParam ("delay_on");  break;
        case padTap:     arpeggiator.tap (sampleOffset); break;
        case padCompressor: toggleParam ("comp_on"); break;
        case padLooper:  looperMidi (true); break;
        default: break;
    }
}

void BactoneProcessor::applyMidiCC (int cc, int value)
{
    using namespace MidiMap;
    const bool pressed = value >= triggerMin;
    const float fraction = (float) value / 127.0f;
    const int amp = (int) pAmp->load();

    switch (cc)
    {
        case octaverOn:  if (pressed) setParam ("oct_on", 1.0f); break;
        case octaverOff: if (pressed) setParam ("oct_on", 0.0f); break;
        case MidiMap::fuzzDrive: setParam ("fuzz_drive", fraction * 10.0f); break;
        case MidiMap::octLevel:  setParam ("oct_level", fraction * 100.0f); break;
        case MidiMap::octDry:    setParam ("oct_dry",   fraction * 100.0f); break;
        case MidiMap::expression:
            setParam ("expr", (pExprInvert->load() > 0.5f ? 1.0f - fraction : fraction) * 100.0f);
            break;

        case ampPrev:  if (pressed) setParam ("amp", (float) juce::jmax (0, amp - 1)); break;
        case ampNext:  if (pressed) setParam ("amp", (float) juce::jmin (ampNames.size() - 1, amp + 1)); break;
        case boostOn:  if (pressed) setParam ("boost_on", 1.0f); break;
        case boostOff: if (pressed) setParam ("boost_on", 0.0f); break;
        case delayOn:  if (pressed) setParam ("delay_on", 1.0f); break;
        case delayOff: if (pressed) setParam ("delay_on", 0.0f); break;

        case MidiMap::bass:   setParam ("bass",   fraction * 10.0f); break;
        case MidiMap::mid:    setParam ("mid",    fraction * 10.0f); break;
        case MidiMap::treble: setParam ("treble", fraction * 10.0f); break;
        case MidiMap::gain:   setParam ("gain",   fraction * 10.0f); break;
        case MidiMap::delayMix: setParam ("delay_mix", fraction * 100.0f); break;
        case MidiMap::delayFb:  setParam ("delay_fb",  fraction * 90.0f);  break;
        default: break;
    }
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

void BactoneProcessor::startMidiLearn (const juce::String& paramId)
{
    learnTarget = paramIndex (paramId);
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
    saveMidiLearn();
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
    auto xml = juce::XmlDocument::parse (midiLearnFile);
    if (xml == nullptr || ! xml->hasTagName ("MidiAprendido"))
        return;
    for (auto* e : xml->getChildIterator())
    {
        const int number = e->getIntAttribute ("numero", -1);
        const int index = paramIndex (e->getStringAttribute ("param"));
        if (number < 0 || number > 127 || index < 0)
            continue;   // um parâmetro que já não existe, ou um número inválido: ignora
        if (e->hasTagName ("cc"))   learnedCC[(size_t) number] = index;
        if (e->hasTagName ("nota")) learnedNote[(size_t) number] = index;
    }
}

bool BactoneProcessor::saveMidiLearn() const
{
    juce::XmlElement xml ("MidiAprendido");
    for (int n = 0; n < 128; ++n)
    {
        if (const auto id = paramIdAt (learnedCC[(size_t) n].load()); id.isNotEmpty())
        {
            auto* e = xml.createNewChildElement ("cc");
            e->setAttribute ("numero", n);
            e->setAttribute ("param", id);
        }
        if (const auto id = paramIdAt (learnedNote[(size_t) n].load()); id.isNotEmpty())
        {
            auto* e = xml.createNewChildElement ("nota");
            e->setAttribute ("numero", n);
            e->setAttribute ("param", id);
        }
    }
    if (xml.getNumChildElements() == 0 && ! midiLearnFile.existsAsFile())
        return true;   // nada aprendido: não cria o ficheiro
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
            for (auto* table : { &learnedCC, &learnedNote })
                for (auto& t : *table)
                    if (t.load() == target)
                        t = -1;
            (isNote ? learnedNote : learnedCC)[(size_t) number] = target;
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
    auto toggle = [p] { p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); };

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
            const int current = juce::roundToInt (p->getValue() * (float) (steps - 1));
            p->setValueNotifyingHost ((float) ((current + 1) % steps) / (float) (steps - 1));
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
    else if (isChoice && steps > 1)
        p->setValueNotifyingHost ((float) juce::roundToInt ((float) value / 127.0f * (float) (steps - 1)) / (float) (steps - 1));
    else
        p->setValueNotifyingHost ((float) value / 127.0f);
    return true;
}

bool BactoneProcessor::isHeldKey (const juce::AudioProcessorParameter& p) const
{
    const auto* withId = dynamic_cast<const juce::AudioProcessorParameterWithID*> (&p);
    if (withId == nullptr)
        return false;
    const auto& id = withId->paramID;
    if (id == "oct_cut_on")
        return true;
    if (id == "oct_on")
        return params.getRawParameterValue ("oct_down_key")->load() < 0.5f;   // 0: Segurar
    if (id == "oct_up_on")
        return params.getRawParameterValue ("oct_up_key")->load() < 0.5f;
    return false;
}

void BactoneProcessor::releaseLearnedNote (int number)
{
    if (number < 0 || number > 127)
        return;
    const int previous = std::exchange (heldNote[(size_t) number], -1);
    const int target = learnedNote[(size_t) number].load();
    if (target >= 0 && target == indiceBotaoLooper)
    {
        looperMidi (false);
        return;
    }
    const auto& all = getParameters();
    if (previous >= 0 && target >= 0 && target < all.size())
        all[target]->setValueNotifyingHost ((float) previous);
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
    else if (id == "od_quality" || id == "fuzz_quality")
    {
        // A Qualidade junta latência: diz-se ao anfitrião a nova (na thread das mensagens; da
        // thread de áudio, a automação, vai por mensagem).
        pedalLatency = (fuzzDisponivel ? fuzz.getQualityLatency (qualidadeEfetiva (pFuzzQuality)) : 0) + overdrive.getQualityLatency (qualidadeOd());
        if (juce::MessageManager::existsAndIsCurrentThread())
            updateLatency();
        else
        {
            latencyDirty = true;
            triggerAsyncUpdate();
        }
    }
    else if ((id == "setlist_next" || id == "setlist_prev") && newValue > 0.5f)
    {
        // Seguinte / Anterior: são "botões" (o parâmetro volta a 0 logo a seguir).
        pendingSetlistStep += id == "setlist_next" ? 1 : -1;
        triggerAsyncUpdate();
    }
}

// --- Setlist ---

void BactoneProcessor::setSetlist (const juce::StringArray& names)
{
    setlist = names;
    presets.saveSetlist (setlist);
    setlistIndex = setlist.indexOf (presets.getCurrent());
}

void BactoneProcessor::reloadSetlist()
{
    setlist = presets.loadSetlist();
    setlistIndex = setlist.indexOf (presets.getCurrent());
}

bool BactoneProcessor::setlistGo (int index)
{
    if (index < 0 || index >= setlist.size() || ! presets.load (setlist[index]))
        return false;
    setlistIndex = index;
    return true;
}

bool BactoneProcessor::setlistStep (int delta)
{
    if (setlist.isEmpty() || delta == 0)
        return false;
    // Ainda fora da setlist: "seguinte" vai para o primeiro, "anterior" para o último.
    const int from = setlistIndex < 0 ? (delta > 0 ? -1 : setlist.size()) : setlistIndex;
    return setlistGo (juce::jlimit (0, setlist.size() - 1, from + delta));
}

bool BactoneProcessor::applyPendingSetlistStep()
{
    const int step = pendingSetlistStep.exchange (0);
    for (auto* id : { "setlist_next", "setlist_prev" })
        if (auto* p = params.getParameter (id); p != nullptr && p->getValue() > 0.5f)
            p->setValueNotifyingHost (0.0f);
    return step != 0 && setlistStep (step);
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

void BactoneProcessor::handleAsyncUpdate()
{
    applyPendingProgramChange();
    applyPendingSetlistStep();
    syncChannelKnobs();
    if (const float ms = pendingTapDelayMs.exchange (0.0f); ms > 0.0f)
        if (auto* p = params.getParameter ("delay_time"))
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (50.0f, 1500.0f, ms)));
    if (learnDirty.exchange (false))
        saveMidiLearn();
    if (latencyDirty.exchange (false))
        updateLatency();
}

// --- Processamento ---

void BactoneProcessor::blendSynth (float* d, int n, float wetGain)
{
    // Mistura de potência constante: a 50 % ouvem-se os dois sem o volume subir.
    const auto* s = synthOut.getReadPointer (0);
    for (int i = 0; i < n; ++i)
    {
        const float m = synthBypass.next();
        const float angle = synthMix.getNextValue() * juce::MathConstants<float>::halfPi;
        const float dry = 1.0f - m + m * std::cos (angle), wet = m * std::sin (angle) * wetGain;
        d[i] = d[i] * dry + s[i] * wet;
    }
}

void BactoneProcessor::applyExpressionTarget (float pedal)
{
    // Pedal de expressão no modo "Parâmetro": move o parâmetro escolhido entre o Mínimo e o
    // Máximo (em % da gama dele). Só quando o pedal, o destino ou os limites mudam (como uma
    // mensagem MIDI): o resto do tempo o parâmetro fica livre para ser mexido à mão.
    const int target = juce::jlimit (0, (int) exprTargets.size() - 1, (int) params.getRawParameterValue ("expr_target")->load());
    const float lo = params.getRawParameterValue ("expr_min")->load() * 0.01f;
    const float hi = params.getRawParameterValue ("expr_max")->load() * 0.01f;
    const float wanted = lo + (hi - lo) * pedal;
    if (target == lastExprTarget && std::abs (wanted - lastExprValue) < 0.002f)
        return;
    lastExprTarget = target;
    lastExprValue = wanted;
    if (auto* p = params.getParameter (exprTargets[(size_t) target].first))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, wanted));
}

// As figuras das sincronias (delay e tremolo), em tempos: Livre, 1/4, 1/8 pontuada, 1/8,
// 1/8 tercina, 1/16.
static constexpr float syncBeats[] = { 0.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f };

double BactoneProcessor::tempoBpm (double hostBpm) const
{
    // O andamento vem do arpejador (Tap, ataques ou DAW, se o souber); senão, da DAW; senão, o BPM
    // do metrónomo.
    double bpm = arpeggiator.getStatus().bpm;
    if (bpm <= 0.0)
        bpm = hostBpm;
    if (bpm <= 0.0)
        bpm = pMetBpm->load();
    return bpm;
}

float BactoneProcessor::delayTimeMs (double hostBpm) const
{
    // Sincronia: uma figura do andamento. "Livre": o botão Tempo, em ms.
    const int sync = juce::jlimit (0, 5, (int) params.getRawParameterValue ("delay_sync")->load());
    if (sync == 0)
        return pDelayTime->load();
    return juce::jlimit (20.0f, (float) (maxDelaySeconds * 1000.0) - 10.0f, (float) (60000.0 / tempoBpm (hostBpm)) * syncBeats[sync]);
}

float BactoneProcessor::tremoloHz (double hostBpm) const
{
    // Sincronia: um ciclo (uma descida) por figura do andamento. "Livre": o botão Velocidade.
    const int sync = juce::jlimit (0, 5, (int) params.getRawParameterValue ("trem_sync")->load());
    if (sync == 0)
        return params.getRawParameterValue ("trem_rate")->load();
    return juce::jlimit (0.1f, 20.0f, (float) (tempoBpm (hostBpm) / 60.0) / syncBeats[sync]);
}

float BactoneProcessor::flangerHz (double hostBpm) const
{
    // Sincronia: um ciclo do LFO por figura (1/4, 1/2, 1, 2 ou 4 compassos de 4 tempos).
    static constexpr float tempos[] = { 0.0f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    const int sync = juce::jlimit (0, 5, (int) params.getRawParameterValue ("flanger_sync")->load());
    if (sync == 0)
        return params.getRawParameterValue ("flanger_rate")->load();
    return juce::jlimit (0.02f, 10.0f, (float) (tempoBpm (hostBpm) / 60.0) / tempos[sync]);
}

double BactoneProcessor::slicerPassoHz (double hostBpm) const
{
    // Um passo por Divisão: 1/4, 1/8 pontuada, 1/8, 1/8 tercina, 1/16, 1/16 tercina (em tempos).
    static constexpr double tempos[] = { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0 };
    const int div = juce::jlimit (0, 5, (int) params.getRawParameterValue ("slicer_div")->load());
    return tempoBpm (hostBpm) / 60.0 / tempos[div];
}

float BactoneProcessor::pingPongAgora() const
{
    if ((int) params.getRawParameterValue ("delay_mode")->load() == 1)
        return 1.0f;
    return juce::jlimit (0.0f, 1.0f, params.getRawParameterValue ("delay_pingpong")->load() * 0.01f);
}

void BactoneProcessor::processDelay (juce::dsp::AudioBlock<float>& mono, bool entra)
{
    // Desligar o delay só corta a entrada: as repetições que já lá estão desvanecem. Com o
    // Ping-pong acima de 0 a entrada também se corta aqui (vai para as linhas cruzadas).
    const bool on = pDelayOn->load() > 0.5f && entra;
    const float fb = pDelayFb->load() * 0.01f;
    const float maxSamples = (float) (currentSampleRate * maxDelaySeconds) - 2.0f;

    delaySamples.setTargetValue (juce::jmin (currentDelayMs.load() * 0.001f * (float) currentSampleRate, maxSamples));
    delayMix.setTargetValue (pDelayMix->load() * 0.01f);
    delayInput.setTargetValue (on ? 1.0f : 0.0f);
    delayVoz.ajusta (delayAjustes(), delaySamples.getTargetValue());

    // A voz Digital com os valores de origem faz as contas de sempre (o polo nos agudos, e o
    // limitador e o ducking não mexem em nada abaixo de 0 dBFS e a 0 %).
    auto* d = mono.getChannelPointer (0);
    for (size_t i = 0; i < mono.getNumSamples(); ++i)
    {
        delayLine.setDelay (delayVoz.tempo (delaySamples.getNextValue(), maxSamples));
        const auto lido = delayVoz.le (0, delayLine.popSample (0));   // repetições cada vez mais escuras
        delayLine.pushSample (0, delayVoz.grava (0, d[i] * delayInput.getNextValue() + lido.retorno * fb));
        const float duck = delayVoz.ganhoDucking (d[i]);
        d[i] += lido.mistura * duck * delayMix.getNextValue();
    }
}

fx::DelayVoz::Ajustes BactoneProcessor::delayAjustes() const
{
    fx::DelayVoz::Ajustes a;
    a.voz = (int) params.getRawParameterValue ("delay_voice")->load();
    a.corteGraves = params.getRawParameterValue ("delay_lowcut")->load();
    a.corteAgudos = params.getRawParameterValue ("delay_highcut")->load();
    a.idade = params.getRawParameterValue ("delay_age")->load() * 0.01f;
    a.ducking = params.getRawParameterValue ("delay_duck")->load() * 0.01f;
    a.repeticoes = pDelayFb->load() * 0.01f;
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
        if (carga > proc.cargaPico.load())
            proc.cargaPico.store (carga);
        if (carga > 1.0f)
            proc.cargaEstouros.fetch_add (1);
        proc.cargaBloco.store (amostras);
    }
    BactoneProcessor& proc;
    int amostras;
    juce::int64 inicio;
};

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
        delayLine.reset();
        delayVoz.reset();
        reverbAlg.reset();
        reverbDelay.reset();
        pingLine.reset();
        pingVoz.reset();
        chorus.reset();
        chorusRight.reset();
        flanger.reset();
    }

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        tempoEvento = tempoMidi + (double) meta.samplePosition / currentSampleRate;
        if (m.isController())
        {
            if (! applyLearnedMidi (false, m.getControllerNumber(), m.getControllerValue()))
                applyMidiCC (m.getControllerNumber(), m.getControllerValue());
        }
        else if (m.isNoteOn())   // velocidade 0 é um "note off" e não conta
        {
            if (! applyLearnedMidi (true, m.getNoteNumber(), m.getVelocity()))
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
        CodigoOrdem quer = ordemSoa;
        ordemPedida.tentaLer (quer);   // a meio de uma escrita: fica a que soa (o bloco seguinte vê a nova)
        if (quer != ordemSoa)
        {
            const auto o = ordemDescodifica (quer), soa = ordemDescodifica (ordemSoa);
            bool todasCaladas = true;
            for (int c = 0; c < 2; ++c)
            {
                const bool muda = o.n[c] != soa.n[c] || ! std::equal (o.lista[c].begin(), o.lista[c].begin() + o.n[c], soa.lista[c].begin());
                auto& g = ordemGanho[(size_t) c];
                if (muda)
                    g.setTargetValue (0.0f);
                todasCaladas = todasCaladas && (! muda || (! g.isSmoothing() && g.getCurrentValue() <= 0.0f));
            }
            if (todasCaladas)
                ordemSoa = quer;
        }
        if (ordemSoa == quer)
            for (auto& g : ordemGanho)
                if (g.getTargetValue() < 1.0f)
                    g.setTargetValue (1.0f);
    }
    const auto ordem = ordemDescodifica (ordemSoa);

    // O arpejador e o afinador ouvem a guitarra tal como entra, antes de qualquer efeito.
    arpInput.setSize (1, numSamples, false, false, true);
    arpInput.copyFrom (0, 0, buffer, 0, 0, numSamples);
    pitchTracker.push (arpInput.getReadPointer (0), numSamples);

    // Sintetizador: também ouve a guitarra crua.
    synthBypass.setOn (pSynthOn->load() > 0.5f);
    const bool synthActive = synthBypass.isActive();
    const bool synthBeforeAmp = (int) pSynthPos->load() == 0;
    if (synthActive)
    {
        if (! synthWasActive)
            guitarSynth.reset();
        synth::GuitarSynth::Settings s;
        s.wave = (synth::GuitarSynth::Wave) juce::jlimit (0, synthWaveNames.size() - 1, (int) pSynthWave->load());
        s.filter = pSynthFilter->load();
        s.resonance = pSynthReso->load();
        s.envelope = pSynthEnv->load();
        s.attack = pSynthAttack->load();
        synthOut.setSize (1, numSamples, false, false, true);
        guitarSynth.process (arpInput.getReadPointer (0), synthOut.getWritePointer (0), numSamples, s);
        synthMix.setTargetValue (juce::jlimit (0.0f, 1.0f, pSynthMix->load() * 0.01f));
    }
    synthWasActive = synthActive;

    // --- Arpejador: ouve a guitarra crua; o som entra onde o pedal ARPEJO estiver na ordem (v0.36;
    // antes, sempre depois de tudo, antes do delay: é o fim do loop). Corre aqui, antes da cadeia. ---
    double bpmDoAnfitriao = 0.0;   // o andamento do anfitrião (DAW), se houver
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto bpm = position->getBpm())
                bpmDoAnfitriao = *bpm;
    {
        const double hostBpm = pArpSync->load() > 0.5f ? bpmDoAnfitriao : 0.0;
        arp::Arpeggiator::Settings arpSettings;
        arpSettings.enabled = pArpOn->load() > 0.5f;
        arpSettings.pattern = (arp::Arpeggiator::Pattern) juce::jlimit (0, arpPatternNames.size() - 1, (int) pArpPattern->load());
        static constexpr int stepsPerBeat[] = { 2, 4, 3, 1 };   // colcheias, semicolcheias, tercinas, semínimas
        arpSettings.stepsPerBeat = stepsPerBeat[juce::jlimit (0, 3, (int) pArpDivision->load())];
        arpSettings.swing = params.getRawParameterValue ("arp_swing")->load() * 0.01f;
        arpSettings.gate = params.getRawParameterValue ("arp_gate")->load() * 0.01f;
        arpSettings.wave = (int) params.getRawParameterValue ("arp_wave")->load();
        arpSettings.tone = params.getRawParameterValue ("arp_tone")->load();
        arpSettings.synthGain = dbGain (pArpLevel->load());
        arpSettings.hostBpm = hostBpm;
        arpSettings.attacksNeeded = 2 + (int) params.getRawParameterValue ("arp_attacks")->load();

        arpOutput.setSize (1, numSamples, false, false, true);
        arpOutput.clear();
        arpeggiator.process (arpInput.getReadPointer (0), arpOutput.getWritePointer (0), numSamples, midi, arpSettings);

        // Tap com o Delay em Livre: como num pedal, o Tempo do Delay passa a ser um tempo da música.
        // O botão muda na thread da interface (handleAsyncUpdate), para a DAW e o painel o verem.
        if (const auto status = arpeggiator.getStatus(); status.taps != lastTaps)
        {
            lastTaps = status.taps;
            if ((int) params.getRawParameterValue ("delay_sync")->load() == 0 && status.bpm > 0.0f)
            {
                pendingTapDelayMs = (float) (60000.0 / status.bpm);
                triggerAsyncUpdate();
            }
        }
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
        const int zumbido = (int) params.getRawParameterValue ("hum")->load();
        humFilter.process (mono.getChannelPointer (0), numSamples, zumbido == 1 ? 50 : zumbido == 2 ? 60 : 0);
    }
    {
        fx::NoiseGate::Ajustes g;
        g.on = pGateOn->load() > 0.5f;
        g.limiarDb = pGateThresh->load();
        g.fechoMs = params.getRawParameterValue ("gate_release")->load();
        g.reducao = params.getRawParameterValue ("gate_nr")->load() * 0.01f;
        g.rangeDb = params.getRawParameterValue ("gate_range")->load();
        g.razao = params.getRawParameterValue ("gate_ratio")->load();
        g.holdMs = params.getRawParameterValue ("gate_hold")->load();
        g.automatico = params.getRawParameterValue ("gate_auto")->load() > 0.5f;
        // O arpejador em frente (v0.36) entra antes do amp, e o gate atua à saída do amp: se só
        // ouvisse a guitarra, fechava-se ao parar de tocar e calava o arpejo, que continua sozinho.
        // Com ele em frente, o gate ouve a guitarra e o arpejo (no loop ou no fim entra depois do gate).
        bool arpEmFrente = false;
        for (int k = 0; k < ordem.n[0]; ++k)
            arpEmFrente = arpEmFrente || ordem.lista[0][(size_t) k] == pArpejo;
        if (arpEmFrente)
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
    auto correFrente = [&] (int qual)
    {
        switch (qual)
        {
            case pSynth:   // o sintetizador "antes do amp" (v0.36: no seu lugar da ordem): passa pelos pedais e pelo amp
                if (synthActive && synthBeforeAmp)
                    blendSynth (mono.getChannelPointer (0), numSamples, synthPreGain);
                break;
            case pArpejo:   // o arpejador (v0.36): o som dele entra aqui
                juce::FloatVectorOperations::add (mono.getChannelPointer (0), arpOutput.getReadPointer (0), numSamples);
                break;
            case pCompressor:
                compressor.process (mono.getChannelPointer (0), numSamples, pCompOn->load() > 0.5f,
                                    pCompSustain->load(), pCompLevel->load(), params.getRawParameterValue ("comp_attack")->load(),
                                    params.getRawParameterValue ("comp_release")->load(), params.getRawParameterValue ("comp_mix")->load() * 0.01f);
                break;
            case pOctaver:
            {
                fx::Octaver::Vozes vozes;
                vozes.abaixo = pOctOn->load() > 0.5f;
                vozes.acima = params.getRawParameterValue ("oct_up_on")->load() > 0.5f;
                vozes.corte = params.getRawParameterValue ("oct_cut_on")->load() > 0.5f;
                vozes.nivelAbaixo = pOctLevel->load() * 0.01f;
                vozes.nivelAcima = params.getRawParameterValue ("oct_up_level")->load() * 0.01f;
                vozes.direto = pOctDry->load() * 0.01f;
                vozes.tom = pOctTone->load();
                vozes.modo = (fx::Octaver::Mode) juce::jlimit (0, 1, (int) params.getRawParameterValue ("oct_mode")->load());
                vozes.nivelAbaixo2 = params.getRawParameterValue ("oct_down2")->load() * 0.01f;
                vozes.cor = params.getRawParameterValue ("oct_color")->load() * 0.1f;
                octaver.process (mono.getChannelPointer (0), numSamples, vozes);
            }
                break;
            case pFuzz:
                if (fuzzDisponivel)   // v0.49: o Fuzz saiu por agora (ver fuzzDisponivel)
                    fuzz.process (mono, pFuzzOn->load() > 0.5f, pFuzzDrive->load(), pFuzzTone->load(), pFuzzLevel->load(), fuzzQuality);
                break;
            case pOverdrive:
            {
                fx::Overdrive::Extras extras;
                extras.diodo = (int) params.getRawParameterValue ("od_diode")->load();
                extras.medios = params.getRawParameterValue ("od_mid")->load();
                extras.mediosHz = params.getRawParameterValue ("od_mid_freq")->load();
                extras.mistura = params.getRawParameterValue ("od_mix")->load() * 0.01f;
                extras.apertoHz = params.getRawParameterValue ("od_tight")->load();
                extras.alimentacao = (int) params.getRawParameterValue ("od_supply")->load();
                // O Aperto e a Mistura de origem, exatos (um valor guardado pode chegar com um arredondamento).
                if (std::abs (extras.apertoHz - fx::Overdrive::tightOrigem) < 0.5f)
                    extras.apertoHz = fx::Overdrive::tightOrigem;
                if (extras.mistura > 0.9995f)
                    extras.mistura = 1.0f;
                if (std::abs (extras.medios - 5.0f) < 0.005f)
                    extras.medios = 5.0f;
                overdrive.process (mono.getChannelPointer (0), numSamples, params.getRawParameterValue ("od_on")->load() > 0.5f,
                                   params.getRawParameterValue ("od_drive")->load(), params.getRawParameterValue ("od_tone")->load(),
                                   params.getRawParameterValue ("od_level")->load(),
                                   (int) pOdVoice->load(), pOdBass->load(), odQuality, extras);
            }
                break;
            case pBoost:
            {
                const bool boostOn = pBoostOn->load() > 0.5f;
                boostMais.guardaSeco (mono.getChannelPointer (0), numSamples);
                updateBoost (boostOn, false);
                const float boostDb = boostOn ? pBoostLevel->load() : 0.0f;
                const bool quente = boostOn && lastBoostType == boostWarm;
                boostGain.setGainDecibels (boostOn ? boostDb + (quente ? 0.0f : boostTrimDb) : 0.0f);
                processBoostFilters (mono.getChannelPointer (0), numSamples);
                // v0.48: a Saturação, depois dos filtros do tipo e antes do Nível (a 0, não mexe em nada).
                fx::BoostMais::Ajustes bm;
                bm.graves = pBoostBass->load();
                bm.agudos = pBoostTreble->load();
                bm.saturacao = pBoostDrive->load();
                bm.mistura = pBoostMix->load();
                bm.alimentacao = (int) pBoostSupply->load();
                bm.curva = lastBoostType == boostGermanio ? fx::BoostMais::germanio
                         : (lastBoostType == boostFita || lastBoostType == boostWarm) ? fx::BoostMais::fet : fx::BoostMais::simetrica;
                bm.saturacaoMinima = lastBoostType == boostGermanio ? 3.0f : lastBoostType == boostFita ? 2.0f : 0.0f;
                boostMais.processSaturacao (mono.getChannelPointer (0), numSamples, boostOn, bm);
                boostGain.process (ctx);
                boostQuente.process (mono.getChannelPointer (0), numSamples, quente,
                                     7500.0f * std::pow (2.0f, (juce::jlimit (0.0f, 10.0f, pBoostFocus->load()) - 5.0f) / 5.0f), boostTrimDb);
                // Acima de 12 dB (o topo de antes) entra aos poucos uma saturação suave, toda aos 24 dB: o
                // Boost a fundo arredonda os picos em vez de os mandar sem fim para o amp. Até aos 12 dB não
                // entra nada (o som de antes, amostra a amostra).
                boostSat.setTargetValue (quente ? 0.0f : juce::jlimit (0.0f, 1.0f, (boostDb - 12.0f) / 12.0f));   // o Quente tem a sua
                if (boostSat.isSmoothing() || boostSat.getTargetValue() > 0.0f)
                {
                    // Com anti-aliasing por antiderivada na parte que satura (sem ele, a 24 dB um seno de
                    // 3 kHz ganhava aliasing a -35 dB; abaixo do joelho fica igual, amostra a amostra).
                    auto* d = mono.getChannelPointer (0);
                    for (int i = 0; i < numSamples; ++i)
                        d[i] += boostSat.getNextValue() * boostAdaa.process ((double) d[i], boostResiduo, boostResiduoAntiderivada);
                }
                // v0.48: os Graves e Agudos e a Mistura (neutros: não mexem em nada).
                boostMais.processTomEMistura (mono.getChannelPointer (0), numSamples, boostOn, bm);
                break;
            }
            case pPhaser:   // (v0.36: no loop, antes do chorus; até à v0.35, o último em frente)
                phaser.process (mono.getChannelPointer (0), numSamples, params.getRawParameterValue ("phaser_on")->load() > 0.5f,
                                params.getRawParameterValue ("phaser_rate")->load(), params.getRawParameterValue ("phaser_depth")->load() * 0.01f,
                                params.getRawParameterValue ("phaser_fb")->load() * 0.01f);
                break;
            case pUnivibe:   // a seguir ao Phaser (v0.25)
                univibe.process (mono.getChannelPointer (0), numSamples, params.getRawParameterValue ("univibe_on")->load() > 0.5f,
                                 (int) params.getRawParameterValue ("univibe_mode")->load(), params.getRawParameterValue ("univibe_rate")->load(),
                                 params.getRawParameterValue ("univibe_depth")->load() * 0.01f, params.getRawParameterValue ("univibe_level")->load());
                break;
            case pAutoWah:   // v0.34
            {
                auto v = [this] (const char* id) { return params.getRawParameterValue (id)->load(); };
                fx::AutoWah::Ajustes aw;
                aw.sensibilidade = v ("awah_sens");
                aw.baseHz = v ("awah_freq");
                aw.alcance = v ("awah_range");
                aw.q = v ("awah_q");
                aw.ataqueMs = v ("awah_attack");
                aw.libertacaoMs = v ("awah_release");
                aw.desce = v ("awah_dir") > 0.5f;
                aw.tipo = v ("awah_type") > 0.5f ? fx::AutoWah::passaBaixo : fx::AutoWah::passaBanda;
                aw.nivel = v ("awah_level");
                autoWah.process (mono.getChannelPointer (0), numSamples, v ("awah_on") > 0.5f, aw);
                break;
            }
            case pPitch:   // v0.34
                pitchShifter.process (mono.getChannelPointer (0), numSamples, params.getRawParameterValue ("pitch_on")->load() > 0.5f,
                                      params.getRawParameterValue ("pitch_semi")->load(), params.getRawParameterValue ("pitch_cents")->load(),
                                      params.getRawParameterValue ("pitch_mix")->load() * 0.01f);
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
                auto v = [this] (const char* id) { return params.getRawParameterValue (id)->load(); };
                peq.hpHz = v ("peq_hp");
                peq.lowHz = v ("peq_low_freq");
                peq.lowDb = v ("peq_low_gain");
                peq.midHz = v ("peq_mid_freq");
                peq.midDb = v ("peq_mid_gain");
                peq.midQ = v ("peq_mid_q");
                peq.highHz = v ("peq_high_freq");
                peq.highDb = v ("peq_high_gain");
                peq.lpHz = v ("peq_lp");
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
                chorusEnche = (int) (0.015 * currentSampleRate);
            }
            chorusBypass.setOn (chorusQuer && chorusEnche <= 0);
            if (chorusBypass.isActive() || chorusEnche > 0)
            {
                const float depth = 0.05f + 0.6f * pChorusDepth->load() * 0.01f;
                chorus.setRate (pChorusRate->load());
                chorus.setDepth (depth);
                chorusRight.setRate (pChorusRate->load() * 1.13f);   // um pouco desencontrado: mais largo
                chorusRight.setDepth (depth);
                chorusDry.setSize (1, numSamples, false, false, true);
                chorusDry.copyFrom (0, 0, buffer, 0, 0, numSamples);
                chorusSide.copyFrom (0, 0, buffer, 0, 0, numSamples);
                chorus.process (ctx);
                juce::dsp::AudioBlock<float> sideBlock (chorusSide);
                juce::dsp::ProcessContextReplacing<float> sideCtx (sideBlock);
                chorusRight.process (sideCtx);

                auto* d = mono.getChannelPointer (0);
                auto* side = chorusSide.getWritePointer (0);
                const auto* dry = chorusDry.getReadPointer (0);
                const float mix = pChorusMix->load() * 0.01f;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float a = d[i], b = side[i];
                    const float mid = dry[i] * (1.0f - 0.5f * mix) + 0.5f * (a + b) * mix;
                    const float m = chorusBypass.next();
                    d[i] = dry[i] + m * (mid - dry[i]);
                    side[i] = m * 0.5f * (a - b) * mix;
                }
            }
            if (chorusEnche > 0)
                chorusEnche = juce::jmax (0, chorusEnche - numSamples);
        }
        else if (qual == pFlanger)
        {
            // --- Flanger (v0.34): estéreo se a saída o for (a esquerda e a direita, meio ± lado). Em
            // frente fica mono (o lado que faz não passa o amp). ---
            auto v = [this] (const char* id) { return params.getRawParameterValue (id)->load(); };
            flanger.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, v ("flanger_on") > 0.5f,
                             numOut >= 2, flangerHz (hostBpmNow), v ("flanger_depth") * 0.01f, v ("flanger_fb") * 0.01f,
                             v ("flanger_delay"), v ("flanger_mix") * 0.01f);
        }
        else if (qual == pSlicer)
        {
            // --- Slicer (v0.34): os cortes a tempo, no meio e no lado ---
            auto v = [this] (const char* id) { return params.getRawParameterValue (id)->load(); };
            slicer.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples, v ("slicer_on") > 0.5f,
                            slicerPassoHz (hostBpmNow), (int) v ("slicer_pattern"), v ("slicer_depth") * 0.01f, v ("slicer_smooth"));
        }
        else
        {
            // --- Tremolo (no loop, depois do chorus: o estéreo treme junto) ---
            // (o andamento da DAW é o do bloco anterior: só se sabe mais abaixo, com o arpejador)
            currentTremoloHz = tremoloHz (hostBpmNow);
            tremolo.process (mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples,
                             params.getRawParameterValue ("trem_on")->load() > 0.5f, currentTremoloHz.load(),
                             params.getRawParameterValue ("trem_depth")->load() * 0.01f,
                             (int) params.getRawParameterValue ("trem_wave")->load());
        }
    };
    auto correPedal = [&] (int qual)
    {
        if (qual == pParamEq || qual == pChorus || qual == pFlanger || qual == pSlicer || qual == pTremolo)
            correLoop (qual);
        else
            correFrente (qual);
    };
    for (int k = 0; k < ordem.n[0]; ++k)
    {
        const int qual = ordem.lista[0][(size_t) k];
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
    bool eqLigado = params.getRawParameterValue ("geq_on")->load() > 0.5f;
    {
        const int eqQuer = juce::jlimit (0, 2, (int) params.getRawParameterValue ("geq_pos")->load());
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
        eq.process (dados, numSamples, eqLigado, modo, gains);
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
        limpaCabine (amp);
        if (namJaTocou && lastCabAmp >= 0)
        {
            canalSaindo = lastCabAmp;
            canalFade = namFadeLength;
            // Uma troca NAM <-> Nativo a meio acaba já (o equalizador do amp corre uma vez por bloco).
            for (auto& nc : nativoCanais)
                nc.fade = 0;
        }
        lastCabAmp = amp;
    }
    const int saindo = canalFade > 0 ? canalSaindo : -1;
    const int n = juce::jmin (numSamples, (int) canalSaida.size());
    apanhaModelos (amp, saindo);
    apanhaNativos (amp, saindo);
    float* d = mono.getChannelPointer (0);
    if (saindo >= 0)
        std::copy (d, d + n, canalSaida.data());
    const auto caminho = processAmp (d, numSamples, amp);
    CaminhoAmp caminhoSaindo;
    if (saindo >= 0)
    {
        caminhoSaindo = processAmp (canalSaida.data(), n, saindo);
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
    gate.apply (d, numSamples);   // o chiado do modelo e dos pedais sai com o gate fechado
    if (caminho.eq || caminhoSaindo.eq)
    {
        // O modelo já traz o tonestack e o power amp do amplificador: só um equalizador neutro. O amp
        // nativo tem o seu tone stack (os mesmos botões): aqui não passa.
        updateToneStack (false);
        processToneStack (d, numSamples);
    }

    // EQ gráfico no loop (o de sempre): entre o amp e a cabine.
    if (eqPosSoa == 0)
        correEq (d, graphicEq);

    // A cabine do canal (a IR ou a coluna nativa): só com um modelo a soar, e menos se o modelo já
    // traz a cabine (ver processaCabine).
    if (saindo >= 0)
    {
        // A cabine do canal que sai, sobre o mesmo som, e o crossfade entre as duas.
        irSaida.copyFrom (0, 0, d, n);
        processaCabine (saindo, caminhoSaindo.ir, irSaida.getWritePointer (0), n);
        processaCabine (amp, caminho.ir, d, numSamples);
        const float* s = irSaida.getReadPointer (0);
        for (int i = 0; i < n; ++i)
            d[i] = canalGanho[(size_t) i] * d[i] + (1.0f - canalGanho[(size_t) i]) * s[i];
        canalFade = juce::jmax (0, canalFade - n);
    }
    else
        processaCabine (amp, caminho.ir, d, numSamples);

    outputGain.setGainDecibels (pMaster->load());
    outputGain.process (ctx);

    if (synthActive && ! synthBeforeAmp)
        blendSynth (mono.getChannelPointer (0), numSamples, synthSideGain);   // limpo, ao lado do amp

    // --- Os pedais do loop, pela ordem do som (v0.29; o de sempre é EQ paramétrico, chorus,
    // tremolo, flanger e slicer, e v0.34: também os da frente que vieram para cá). O lado estéreo que
    // um chorus ou um flanger em frente fez não passa o amp (mono). Um pedal da frente depois do
    // chorus ou do flanger (os que fazem o estéreo) é mono: soma o estéreo (L + R) / 2, que é o
    // meio, e o lado acaba ali, como num pedal mono a sério. O tremolo e o slicer tratam o meio e o
    // lado por igual: o estéreo passa. ---
    chorusSide.clear();
    bool estereo = false, arpNoFim = false;
    for (int k = 0; k < ordem.n[1]; ++k)
    {
        const int qual = ordem.lista[1][(size_t) k];
        if (qual == pArpejo && k == ordem.n[1] - 1)
        {
            arpNoFim = true;   // o último do loop: entra depois do pedal de volume, como até à v0.35
            continue;
        }
        // Um pedal mono (pedalMono) depois do chorus ou do flanger soma o estéreo. O Phaser e o Univibe
        // (do loop desde a v0.36, antes do chorus) só o somam ligados: desligados, deixam-no passar.
        bool soma = estereo && qual != pSynth && qual != pArpejo && qual < numPedaisFrente;
        if (estereo && qual == pPhaser)
            soma = params.getRawParameterValue ("phaser_on")->load() > 0.5f || phaser.isActive();
        if (estereo && qual == pUnivibe)
            soma = params.getRawParameterValue ("univibe_on")->load() > 0.5f || univibe.isActive();
        if (soma)
            chorusSide.clear();
        correPedal (qual);
        estereo = estereo || qual == pChorus || qual == pFlanger;
    }
    aplicaGanhoOrdem (1, mono.getChannelPointer (0), chorusSide.getWritePointer (0), numSamples);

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
        buffer.addFrom (0, 0, arpOutput, 0, 0, numSamples);

    // --- Looper (grava o som do amp e do arpejo; o delay e o reverb ficam por cima) ---
    looper.setHalfSpeed (params.getRawParameterValue ("loop_half")->load() > 0.5f);
    looper.process (mono.getChannelPointer (0), numSamples, dbGain (pLoopLevel->load()));

    // --- Efeitos ---
    currentDelayMs = delayTimeMs (hostBpmNow);
    // v0.49: o Ping-pong é um botão. A 0 % as repetições ficam ao meio (o Mono de sempre); acima disso
    // vão pelas duas linhas cruzadas. A linha do meio corre sempre, para a cauda não se cortar ao rodar.
    const bool pingPong = pingPongAgora() > 0.0005f && numOut >= 2;
    processDelay (mono, ! pingPong);

    // Daqui para a frente, estéreo: o meio nos dois canais, mais e menos o lado do chorus.
    for (int ch = 1; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
    if (numOut >= 2)
    {
        buffer.addFrom (0, 0, chorusSide, 0, 0, numSamples);
        buffer.addFrom (1, 0, chorusSide, 0, 0, numSamples, -1.0f);
    }
    processPingPong (buffer, numSamples, pingPong);

    processReverb (buffer, juce::jmin (numOut, 2), numSamples);

    // EQ gráfico em POST: o EQ de tudo (v0.29), depois do delay e do reverb (a cauda também) e
    // antes do limitador. Em estéreo, o mesmo EQ em cada lado.
    if (eqPosSoa == 2)
    {
        correEq (buffer.getWritePointer (0), graphicEq);
        if (numOut >= 2)
            correEq (buffer.getWritePointer (1), graphicEqR);
    }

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
    limit();

    // Gravador: a guitarra crua e o som que sai (sem o metrónomo).
    recorder.write (arpInput.getReadPointer (0), buffer, numSamples);

    // Metrónomo: segue o andamento do arpejador quando é conhecido; senão, o seu próprio.
    // Entra depois do limitador (para não ficar gravado): limita-se outra vez. O som de teste também.
    somDeTeste (buffer, numOut, numSamples);
    {
        const float arpBpm = arpeggiator.getStatus().bpm;
        metronome.process (buffer, numSamples, pMetOn->load() > 0.5f,
                           arpBpm > 0.0f ? (double) arpBpm : (double) pMetBpm->load(), dbGain (pMetLevel->load()));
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
    return i >= 0 && i != pSynth && i != pArpejo && (i < numPedaisFrente || i == pPhaser || i == pUnivibe);
}

const char* BactoneProcessor::pedalOnParam (const juce::String& id)
{
    static const char* const ids[numPedaisMoveis] { "comp_on", "synth_on", "arp_on", "oct_on", "fuzz_on", "od_on", "boost_on", "awah_on", "pitch_on",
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
    static const juce::StringArray semFuzz = [] { auto l = todos; l.removeString ("FUZZ"); return l; }();
    return fuzzDisponivel ? todos : semFuzz;
}

const juce::StringArray& BactoneProcessor::naFilaDeOrigem()
{
    static const juce::StringArray l { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "EQ", "CHORUS", "TREMOLO", "DELAY", "REVERB" };
    static const juce::StringArray semFuzz = [] { auto c = l; c.removeString ("FUZZ"); return c; }();
    return fuzzDisponivel ? l : semFuzz;
}

int BactoneProcessor::filaDe (const juce::String& id) const
{
    if (id == "EQ")
        return (int) params.getRawParameterValue ("geq_pos")->load() == 1 ? 0 : 1;
    if (id == "DELAY" || id == "REVERB")
        return 1;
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
    const int eqPos = (int) params.getRawParameterValue ("geq_pos")->load();
    juce::StringArray l;
    if (fila == 1 && eqPos == 0 && aVista ("EQ"))
        l.add ("EQ");
    for (const auto& id : getPedalOrder (fila))
        if (aVista (id))
            l.add (id);
    if (fila == 0 && aVista ("EQ"))
        l.add ("EQ");
    if (fila == 1)
    {
        for (const char* id : { "DELAY", "REVERB" })
            if (aVista (id))
                l.add (id);
        if (eqPos == 2 && aVista ("EQ"))
            l.add ("EQ");
    }
    return l;
}

void BactoneProcessor::leNaFilaDoEstado (bool deOrigem)
{
    if (! deOrigem && params.state.hasProperty ("naFila"))
        return;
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
            if (filaDe (id) == fila && naFila.size() < maxNaFila)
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
    const char* const frenteAntiga[] { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH" };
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
            soa = soa && (int) params.getRawParameterValue ("synth_pos")->load() == 0;   // ao lado do amp não depende do lugar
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

void BactoneProcessor::switchAB()
{
    storeChannelKnobs (knobAmp);
    abSlots[(size_t) abSlot] = params.copyState();
    const int other = 1 - abSlot;
    if (! abSlots[(size_t) other].isValid())
        abSlots[(size_t) other] = abSlots[(size_t) abSlot].createCopy();   // o B começa igual ao A

    auto tree = abSlots[(size_t) other].createCopy();
    PresetManager::sanitise (params, tree);
    params.replaceState (tree);
    restoreExtrasFromState();
    abSlot = other;
}

void BactoneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    storeChannelKnobs (knobAmp);   // os botões que se veem pertencem ao canal atual
    auto estado = params.copyState();
    estado.setProperty (marcaBotoesAMeio, true, nullptr);   // de uma versão com os botões a meio (v0.47)
    if (auto xml = estado.createXml())
        copyXmlToBinary (*xml, destData);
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
}

bool BactoneProcessor::savePreset (const juce::String& name)
{
    if (! presets.save (name))
        return false;
    takePresetSnapshot();
    return true;
}

bool BactoneProcessor::isPresetModified() const
{
    // O que não é "som" não conta: o afinador, o pedal de expressão e os botões da setlist.
    static const juce::StringArray ignored { "tuner_on", "expr", "setlist_next", "setlist_prev" };
    const auto& all = getParameters();
    if (presets.getCurrent().isEmpty() || presetSnapshot.size() != (size_t) all.size())
        return false;
    for (int i = 0; i < all.size(); ++i)
        if (std::abs (all[i]->getValue() - presetSnapshot[(size_t) i]) > 1.0e-4f)
            if (auto* p = dynamic_cast<juce::HostedAudioProcessorParameter*> (all[i]); p == nullptr || ! ignored.contains (p->getParameterID()))
                return true;
    return false;
}

// --- MIDI para fora ---

void BactoneProcessor::queuePresetProgramChange()
{
    // O preset acabado de carregar diz que Program Change mandar (0 = nenhum), por exemplo
    // para mudar o preset do Rabea ao mesmo tempo.
    const int pc = juce::roundToInt (params.getRawParameterValue ("pc_out")->load());
    if (pc <= 0)
        return;
    pendingPcChannel = juce::jlimit (1, 16, juce::roundToInt (params.getRawParameterValue ("pc_channel")->load()));
    pendingPcOut = pc - 1;
}

void BactoneProcessor::sendMidiOut (juce::MidiBuffer& midi, int numSamples)
{
    if (const int pc = pendingPcOut.exchange (-1); pc >= 0)
        midi.addEvent (juce::MidiMessage::programChange (pendingPcChannel.load(), pc), 0);

    // Relógio MIDI: 24 mensagens por tempo, com o andamento do arpejador (Tap, ataques, DAW),
    // senão o da DAW, senão o do metrónomo. Start ao ligar, Stop ao desligar.
    if (params.getRawParameterValue ("midi_clock")->load() < 0.5f)
    {
        if (clockRunning)
        {
            midi.addEvent (juce::MidiMessage::midiStop(), 0);
            clockRunning = false;
        }
        return;
    }
    double bpm = arpeggiator.getStatus().bpm;
    if (bpm <= 0.0)
        bpm = hostBpmNow;
    if (bpm <= 0.0)
        bpm = pMetBpm->load();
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

