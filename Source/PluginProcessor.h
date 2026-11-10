#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PresetManager.h"

class NamModel;

// Cadeia:
//   Pedais (mono): noise gate -> boost
//   Amp    (mono): entrada -> pré-amp do canal (Clean / Crunch / Lead): um modelo NAM, se o canal
//                  tiver um, ou o pré-amp interno (filtro de aperto + saturação sobreamostrada 4x)
//                  -> graves/médios/agudos -> cabine (IR carregada, ou simulada por filtros) -> master
//   Efeitos:       delay (mono, as repetições continuam ao desligar) -> reverb (estéreo)
class BactoneProcessor : public juce::AudioProcessor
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

    const juce::String getName() const override { return "Bactone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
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

    // Modelos NAM, um por canal (0 = Clean, 1 = Crunch, 2 = Lead). Chamar fora da thread de áudio.
    static constexpr int numAmps = 3;
    bool loadNamModel (int amp, const juce::File& file, juce::String& error);
    void clearNamModel (int amp);
    juce::String getNamModelName (int amp) const;
    bool namSampleRateMismatch (int amp) const;   // o modelo foi treinado a outra taxa de amostragem
    double getCurrentSampleRate() const { return currentSampleRate; }

    // MIDI (ver MidiMap.h). Público para os testes.
    void applyMidiCC (int controller, int value);

    // Coeficientes da cabine simulada (6 biquads) e energias, para ajustar o volume das IR.
    static std::array<std::array<float, 6>, 6> simulatedCabCoefficients (double sampleRate);
    static double simulatedCabEnergy (double sampleRate);
    static double impulseEnergy (const juce::AudioBuffer<float>& ir);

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
    void updateVoicing (int amp, bool force);
    void setupCabinet();
    void processDelay (juce::dsp::AudioBlock<float>& mono);

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;

    // Parâmetros
    std::atomic<float> *pGateOn, *pGateThresh, *pBoostOn, *pBoostLevel;
    std::atomic<float> *pAmp, *pInput, *pGain, *pBass, *pMid, *pTreble, *pMaster, *pCab;
    std::atomic<float> *pDelayOn, *pDelayTime, *pDelayFb, *pDelayMix;
    std::atomic<float> *pReverbOn, *pReverbSize, *pReverbMix;

    // Pedais
    juce::dsp::NoiseGate<float> gate;
    Filter boostLow, boostMid;
    juce::dsp::Gain<float> boostGain;
    int lastBoostOn = -1;

    // Amp
    juce::dsp::Gain<float> inputGain, outputGain;
    Filter tightHP;
    juce::dsp::Oversampling<float> oversampling { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    juce::SmoothedValue<float> drive, makeup, bias, stage2;
    int lastAmp = -1;
    Filter bass, mid, treble;
    float lastBass = -1.0f, lastMid = -1.0f, lastTreble = -1.0f;

    // Modelos NAM. A thread de áudio só tenta o trinco (nunca espera); quem troca um modelo
    // segura-o só o tempo de trocar o ponteiro. O modelo antigo é destruído fora do trinco.
    std::array<std::unique_ptr<NamModel>, numAmps> namModels;
    juce::SpinLock namLock;
    juce::SmoothedValue<float> namDrive;
    bool processNam (juce::dsp::AudioBlock<float>& mono, int amp);
    static juce::Identifier namProperty (int amp) { return "nam" + juce::String (amp); }

    // Cabine
    Filter cabHP, cabLowPeak, cabMidDip, cabPresence, cabLP1, cabLP2;
    juce::dsp::Convolution convolution;
    std::atomic<bool> irLoaded { false };

    // Efeitos
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delaySamples, delayMix, delayInput;
    float delayFbState = 0.0f, delayDamp = 0.5f;

    juce::dsp::Reverb reverb;
    float lastRevOn = -1.0f, lastRevSize = -1.0f, lastRevMix = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneProcessor)
};
