#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PresetManager.h"
#include "Biblioteca.h"
#include "AmpModel.h"
#include "Arpejador.h"
#include "Pedais.h"
#include "Afinador.h"
#include "Looper.h"
#include "Gravador.h"
#include "Sintetizador.h"

class NamModel;

// Cadeia:
//   Pedais (mono): noise gate -> compressor -> wah (pedal de expressão) -> octaver -> fuzz -> boost
//   Amp    (mono): entrada -> amp do canal (Clean / Crunch / Lead):
//                    com modelo NAM: modelo -> equalizador graves/médios/agudos
//                    sem modelo: pré-amp de válvulas sobreamostrado 4x -> tonestack -> power amp
// -> cabine (IR carregada, ou simulada por filtros) -> master -> chorus -> pedal de volume
//   -> arpejador -> looper
//   Efeitos:       delay (mono, as repetições continuam ao desligar) -> reverb (estéreo)
//   Afinador: ouve a guitarra crua e, ligado, silencia a saída.
class BactoneProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    BactoneProcessor();
    ~BactoneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // O produto chama-se Molibdenium (antes Bactone e Guitar for Idiots). Os nomes internos do código e o tipo
    // do estado guardado ("Bactone") ficam iguais, para os presets e estados antigos continuarem a abrir.
    const juce::String getName() const override { return productName; }
    static constexpr const char* productName = "Molibdenium";
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }   // as notas do arpejador
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray ampNames;

    // Cabine por resposta de impulso. Chamar fora da thread de áudio.
    bool loadImpulseResponse (const juce::File& file);
    void clearImpulseResponse();
    juce::String getImpulseResponseName() const;
    juce::File getImpulseResponseFile() const;   // vazio se a cabine é a simulada

    // Modelos NAM, um por canal (0 = Clean, 1 = Crunch, 2 = Lead). Chamar fora da thread de áudio.
    static constexpr int numAmps = 3;
    bool loadNamModel (int amp, const juce::File& file, juce::String& error);
    void clearNamModel (int amp);
    juce::String getNamModelName (int amp) const;
    juce::File getNamModelFile (int amp) const;   // vazio com o amp interno
    // > 0: o modelo do canal foi treinado a outra taxa e corre a esta, reamostrado; 0: não.
    double getNamResampleRate (int amp) const;

    // Calibração da entrada dos modelos NAM. Com o nível da placa de som (os dBu que dão 0 dBFS,
    // vem na ficha técnica) e o nível com que cada modelo foi captado ("input_level_dbu"), o
    // modelo recebe da guitarra o mesmo nível que o amplificador a sério recebia, e o Gain fica
    // como ajuste por cima. É da placa, não do som: não vai nos presets, fica num ficheiro na
    // pasta do utilizador (os testes usam outro, com setCalibrationFile).
    void setInputCalibration (bool on, double interfaceDbu);   // e guarda-a
    bool isInputCalibrationOn() const { return calibrationOn.load(); }
    double getInterfaceDbu() const { return interfaceDbu.load(); }
    void setCalibrationFile (const juce::File& file);   // e lê-o
    static juce::File defaultCalibrationFile();
    double getNamInputLevel (int amp) const;      // dBu a 0 dBFS; NaN sem modelo ou se o modelo não diz
    double getNamCalibrationDb (int amp) const;   // o que a calibração junta à entrada do modelo (0 se não se aplica)
    double getCurrentSampleRate() const { return currentSampleRate; }

    // A cabine do modelo NAM de cada canal (ver Biblioteca.h). Num canal com a cabine já no
    // modelo, a cabine do Molibdenium (IR ou simulada) não se aplica: ficava cabine dupla.
    biblioteca::Cabine getNamCabinet (int amp) const;
    bool cabinetSkipped (int amp) const { return getNamCabinet (amp) == biblioteca::Cabine::incluida; }
    void refreshNamCabinets();   // depois de o utilizador dizer se um modelo tem cabine

    // Arpejador (ver Arpejador.h).
    static const juce::StringArray arpPatternNames, arpDivisionNames, arpAttackNames;   // arp_attacks: escolha 0 = 2 ataques
    arp::Arpeggiator::Status getArpStatus() const { return arpeggiator.getStatus(); }
    void tapTempo() { ++uiTaps; }   // botão Tap da interface (qualquer thread)

    // Afinador: chamar da interface (não da thread de áudio).
    // Lá de referência: 430 a 450 Hz (a escolha 10 é 440 Hz). Afinação: ver tuner::tuningNames.
    tuner::Reading readTuner()
    {
        return pitchTracker.analyse (430.0f + params.getRawParameterValue ("tuner_ref")->load(),
                                     (int) params.getRawParameterValue ("tuner_tuning")->load());
    }
    static juce::StringArray tunerRefNames()
    {
        juce::StringArray names;
        for (int hz = 430; hz <= 450; ++hz)
            names.add (juce::String::fromUTF8 ("Lá ") + juce::String (hz) + " Hz");
        return names;
    }

    // Looper (qualquer thread) e gravador (fora da thread de áudio).
    loop::Looper looper;
    Recorder recorder;
    bool startRecording (juce::String& error) { return recorder.start (Recorder::defaultFolder(), currentSampleRate, 2, error); }
    float getCompressorReductionDb() const { return compressor.getGainReductionDb(); }
    float getDelayMs() const { return currentDelayMs.load(); }   // o tempo do delay agora (com a sincronia)

    // Medidor de saída (interface): o pico desde a última leitura e quantos blocos foram limitados.
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    int takeLimiterHits() { return limiterHits.exchange (0); }

    // Medidor de entrada (interface): o pico da guitarra tal como chega da placa de som (antes
    // do botão Entrada) e quantos blocos chegaram perto de 0 dBFS, onde a placa pode saturar.
    float takeInputPeak() { return inputPeak.exchange (0.0f); }
    int takeInputClips() { return inputClips.exchange (0); }
    static constexpr float inputClipLevel = 0.944f;   // -0,5 dBFS

    // Sintetizador de guitarra (ver Sintetizador.h): "Antes do amp" passa pelo amp como um
    // pedal; "Ao lado do amp" junta-se limpo ao som do amp, depois da cabine.
    static const std::array<const char*, 5> graphicEqIds, graphicEqNames;   // EQ gráfico de 5 bandas
    static const juce::StringArray synthWaveNames, synthPosNames, octModeNames;   // octModeNames: os modos do Octaver
    float getSynthHz() const { return guitarSynth.getTrackedHz(); }
    // Calibrados nos testes com a guitarra sintética: só o sintetizador soa como o Clean.
    static constexpr float synthSideGain = 0.53f, synthPreGain = 0.55f;

    // Pedal de expressão.
    static const juce::StringArray exprModeNames;
    // Destinos do pedal no modo "Parâmetro": o pedal varre o parâmetro de Mínimo a Máximo.
    static const std::array<std::pair<const char*, const char*>, 10> exprTargets;
    enum class ExprMode { off = 0, volume = 1, wah = 2, parameter = 3 };

    // Botões por canal: com "per_channel" ligado, cada canal guarda o seu Gain, Graves, Médios,
    // Agudos, Presença, Profundidade e Master. Trocar de canal guarda os do canal que sai e
    // repõe os do que entra. Corre na thread da interface (o processador chama-a sozinho);
    // público para os testes, que não têm ciclo de mensagens.
    void syncChannelKnobs();
    static const std::array<const char*, 8> channelKnobIds;

    // MIDI (ver MidiMap.h). Públicos para os testes.
    void applyMidiCC (int controller, int value);
    void applyMidiNote (int note, int sampleOffset);

    // MIDI aprendido (clique direito num controlo da janela): qualquer CC, ou nota de pad, passa
    // a mexer nesse parâmetro e sobrepõe-se ao mapa fixo. CC: os botões rotativos e faders varrem
    // o controlo todo; num interruptor, cada carregadela alterna. Nota: alterna um interruptor
    // ou passa à opção seguinte de uma lista. Guarda-se num ficheiro próprio (vale para todos os
    // presets). A aprendizagem acontece quando a mensagem chega, na thread de áudio.
    void startMidiLearn (const juce::String& paramId);
    void cancelMidiLearn() { learnTarget = -1; }
    juce::String getMidiLearnTarget() const;                       // vazio se não estiver a aprender
    juce::StringArray describeMidiFor (const juce::String& paramId) const;   // por exemplo "CC 74", "Nota 36"
    void forgetMidiFor (const juce::String& paramId);
    void forgetAllMidi();
    bool hasLearnedMidi() const;
    void setMidiLearnFile (const juce::File& file);   // e lê-o
    bool saveMidiLearn() const;
    bool applyLearnedMidi (bool isNote, int number, int value);   // true = a mensagem foi usada
    static juce::File defaultMidiLearnFile();

    // Program Change (pedaleiras MIDI): muda de preset. O processBlock guarda o pedido e a thread
    // da interface carrega o preset (público para os testes, que não têm ciclo de mensagens).
    bool applyPendingProgramChange();

    // Preset modificado: o som mudou desde que o preset atual foi carregado ou guardado.
    bool isPresetModified() const;
    bool savePreset (const juce::String& name);   // guarda e passa a ser a referência
    void takePresetSnapshot();

    // Setlist (ver PresetManager): só na thread da interface. setlistGo/Step carregam o preset.
    juce::StringArray getSetlist() const { return setlist; }
    void setSetlist (const juce::StringArray& names);   // e grava
    void reloadSetlist();                                 // lê o ficheiro (outra pasta de presets)
    int getSetlistIndex() const { return setlistIndex; }
    bool setlistGo (int index);
    bool setlistStep (int delta);
    bool applyPendingSetlistStep();

    // Coeficientes da cabine simulada (6 biquads) e energias, para ajustar o volume das IR.
    static std::array<std::array<float, 6>, 6> simulatedCabCoefficients (double sampleRate, int type = 0);
    static float cabTrimDb (int type);
    static double simulatedCabEnergy (double sampleRate);
    static double impulseEnergy (const juce::AudioBuffer<float>& ir);

    // Desfazer / refazer mexidas nos controlos (a interface fecha cada gesto numa transação).
    juce::UndoManager undoManager;

    // Comparação A/B: dois sons para comparar; trocar guarda o atual e repõe o outro.
    // Na primeira troca, o B começa igual ao A. Carregar um preset esquece o outro som.
    void switchAB();
    int getABSlot() const { return abSlot; }

    juce::AudioProcessorValueTreeState params;
    PresetManager presets;

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;

    std::atomic<float>* raw (const char* id) { return params.getRawParameterValue (id); }
    void setParam (const char* id, float realValue);
    void restoreExtrasFromState();
    void updateToneStack (bool force);
    void updateBoost (bool on, bool force);
    void updateReverb (bool force);
    void setupCabinet();
    void processDelay (juce::dsp::AudioBlock<float>& mono);
    float delayTimeMs (double hostBpm) const;   // o tempo do delay, livre ou a tempo
    void applyExpressionTarget (float pedal);
    int lastExprTarget = -1;
    float lastExprValue = -1.0f;
    std::atomic<float> currentDelayMs { 380.0f };
    std::atomic<float> outputPeak { 0.0f }, inputPeak { 0.0f };
    std::atomic<int> inputClips { 0 };
    void sendMidiOut (juce::MidiBuffer&, int numSamples);
    void queuePresetProgramChange();
    std::atomic<int> pendingPcOut { -1 }, pendingPcChannel { 1 };
    bool clockRunning = false;
    double clockCountdown = 0.0;
    std::atomic<int> limiterHits { 0 };
    double hostBpmNow = 0.0;
    void processPingPong (juce::AudioBuffer<float>&, int numSamples, bool active);
    void processReverb (juce::AudioBuffer<float>&, int numChannels, int numSamples);
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&);   // no máximo currentBlockSize amostras
    juce::MidiBuffer chunkMidiIn, chunkMidiOut;
    void toggleParam (const char* id);

    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void storeChannelKnobs (int amp);
    void recallChannelKnobs (int amp);
    static juce::Identifier knobsProperty (int amp) { return "knobs" + juce::String (amp); }
    int knobAmp = 0;   // canal a que pertencem os botões que se veem agora
    std::array<juce::ValueTree, 2> abSlots;
    int abSlot = 0;

    // MIDI aprendido: para cada CC e nota, o índice do parâmetro (-1 = nenhum).
    int paramIndex (const juce::String& id) const;
    juce::String paramIdAt (int index) const;
    void loadMidiLearn();
    std::array<std::atomic<int>, 128> learnedCC, learnedNote;
    std::array<int, 128> lastCCValue {};   // só na thread de áudio
    std::atomic<int> learnTarget { -1 };
    std::atomic<bool> learnDirty { false };
    juce::File midiLearnFile;
    std::atomic<int> pendingProgram { -1 };
    std::atomic<int> pendingSetlistStep { 0 };
    std::vector<float> presetSnapshot;
    juce::StringArray setlist;
    int setlistIndex = -1;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    bool prepared = false;   // já houve prepareToPlay

    // Parâmetros
    std::atomic<float> *pGateOn, *pGateThresh, *pBoostOn, *pBoostLevel;
    std::atomic<float> *pAmp, *pInput, *pGain, *pBass, *pMid, *pTreble, *pPresence, *pDepth, *pMaster, *pCab;
    std::atomic<float> *pDelayOn, *pDelayTime, *pDelayFb, *pDelayMix;
    std::atomic<float> *pReverbOn, *pReverbSize, *pReverbMix;
    std::atomic<float> *pArpOn, *pArpPattern, *pArpDivision, *pArpLevel, *pArpSync;
    std::atomic<float> *pOctOn, *pOctLevel, *pOctDry, *pFuzzOn, *pFuzzDrive, *pFuzzTone, *pFuzzLevel;
    std::atomic<float> *pChorusOn, *pChorusRate, *pChorusDepth, *pChorusMix;
    std::atomic<float> *pExpr, *pExprMode, *pExprInvert, *pTunerOn, *pPerChannel;
    std::atomic<float> *pCompOn, *pCompSustain, *pCompLevel, *pLoopLevel, *pMetOn, *pMetLevel, *pMetBpm;
    fx::Compressor compressor;
    fx::GraphicEq graphicEq;
    loop::Metronome metronome;

    std::atomic<float> *pSynthOn, *pSynthWave, *pSynthPos, *pSynthMix, *pSynthFilter, *pSynthReso, *pSynthEnv, *pSynthAttack;
    synth::GuitarSynth guitarSynth;
    fx::Bypass synthBypass;
    juce::AudioBuffer<float> synthOut;
    juce::SmoothedValue<float> synthMix;
    bool synthWasActive = false;
    void blendSynth (float* data, int numSamples, float wetGain);

    // Arpejador: ouve a guitarra crua (antes da cadeia) e o som entra antes do delay e do reverb.
    arp::Arpeggiator arpeggiator;
    juce::AudioBuffer<float> arpInput, arpOutput;
    std::atomic<int> uiTaps { 0 };

    // Afinador
    tuner::PitchTracker pitchTracker;
    juce::SmoothedValue<float> tunerMute;

    // Pedais novos, chorus e pedal de volume
    fx::Wah wah;
    fx::Octaver octaver;
    fx::Fuzz fuzz;
    juce::dsp::Chorus<float> chorus, chorusRight;   // duas vozes: chorus estéreo
    fx::Bypass chorusBypass;
    juce::AudioBuffer<float> chorusDry, chorusSide;
    juce::SmoothedValue<float> exprVolume;

    // Pedais
    juce::dsp::NoiseGate<float> gate;
    Filter boostLow, boostMid;
    juce::dsp::Gain<float> boostGain;
    int lastBoostOn = -1;

    // Amp
    juce::dsp::Gain<float> inputGain, outputGain;
    Filter tightHP, brightFilter;   // Bright: o condensador que deixa passar mais agudos com o Gain baixo
    float lastBrightDb = -100.0f;
    juce::dsp::Oversampling<float> oversampling { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    int lastAmp = -1;
    amp::Preamp preamp;         // amp interno (ver AmpModel.h)
    amp::ToneStack toneStack;
    amp::PowerAmp powerAmp;
    juce::SmoothedValue<float> ampTrim;   // correção de volume do canal e do Gain

    // Com um modelo NAM, os Graves/Médios/Agudos são um equalizador neutro (o modelo já traz
    // o tonestack e o power amp do amplificador capturado).
    Filter bass, mid, treble;
    float lastBass = -1.0f, lastMid = -1.0f, lastTreble = -1.0f;

    // Modelos NAM. A thread de áudio só tenta o trinco (nunca espera); quem troca um modelo
    // segura-o só o tempo de trocar o ponteiro. O modelo antigo é destruído fora do trinco.
    std::array<std::unique_ptr<NamModel>, numAmps> namModels;
    std::array<std::atomic<int>, numAmps> namCabinets {};   // biblioteca::Cabine de cada canal
    // O ficheiro do modelo de cada canal, para a janela o ler sem tocar no modelo (que pode estar
    // a ser trocado noutra thread). O trinco é só destes ficheiros: a thread de áudio não o usa.
    std::array<juce::File, numAmps> namFiles;
    juce::CriticalSection namFilesLock;
    juce::SpinLock namLock;
    juce::SmoothedValue<float> namDrive;
    // 'latency': a latência do modelo usado (a da reamostragem; 0 se corre à taxa do programa).
    bool processNam (juce::dsp::AudioBlock<float>& mono, int amp, int& latency);
    static juce::Identifier namProperty (int amp) { return "nam" + juce::String (amp); }

    // Latência. O pré-amp interno atrasa o som (a sobreamostragem) e um modelo NAM reamostrado
    // também; ao anfitrião anuncia-se a maior, e o caminho mais rápido espera a diferença
    // (alignAmpPath), para o som não mudar de sítio ao trocar de canal. Os valores de cada canal
    // ficam em atómicos para ninguém precisar do trinco dos modelos para os ler.
    std::array<std::atomic<int>, numAmps> namLatencies {};
    std::array<std::atomic<double>, numAmps> namResampleRates {};
    std::array<std::atomic<double>, numAmps> namInputLevels {};   // NaN: não há nível (ver o construtor)
    std::atomic<bool> calibrationOn { false };
    std::atomic<double> interfaceDbu { 12.0 };
    juce::File calibrationFile;
    void loadCalibration();
    float namDriveDb (int amp) const;   // o Gain e a calibração: o que entra no modelo do canal, em dB
    std::atomic<int> totalLatency { 0 };
    int oversamplingLatency = 0;
    std::vector<float> alignBuffer;   // potência de 2
    int alignWrite = 0;
    void storeNamInfo (int amp, const NamModel* model);
    void updateLatency();
    void alignAmpPath (float* data, int numSamples, int pathLatency);

    // Cabine
    Filter cabHP, cabLowPeak, cabMidDip, cabPresence, cabLP1, cabLP2;
    juce::SmoothedValue<float> cabTrim;
    int lastCabType = -1;
    juce::dsp::Convolution convolution;
    std::atomic<bool> irLoaded { false };

    // Efeitos
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delaySamples, delayMix, delayInput;
    float delayFbState = 0.0f, delayDamp = 0.5f;

    juce::dsp::Reverb reverb;
    float lastRevOn = -1.0f, lastRevSize = -1.0f, lastRevMix = -1.0f;
    int lastRevType = -1;
    juce::SmoothedValue<float> reverbDry, reverbPredelay;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> reverbDelay;
    juce::AudioBuffer<float> reverbWet;

    // Delay ping-pong (estéreo)
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> pingLine;
    juce::SmoothedValue<float> pingSamples, pingMix, pingInput;
    float pingDampL = 0.0f, pingDampR = 0.0f;
    juce::int64 pingIdle = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneProcessor)
};
