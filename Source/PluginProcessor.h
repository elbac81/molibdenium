#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Cadeia:
//   Pedais (mono): noise gate -> boost
//   Amp    (mono): entrada -> filtro de aperto -> pré-amp sobreamostrado 4x
//                  -> graves/médios/agudos -> cabine simulada -> master
//   Efeitos:       delay (mono, as repetições continuam ao desligar) -> reverb (estéreo)
class BactoneProcessor : public juce::AudioProcessor
{
public:
    BactoneProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bactone"; }
    bool acceptsMidi() const override { return false; }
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

    juce::AudioProcessorValueTreeState params;

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;

    std::atomic<float>* raw (const char* id) { return params.getRawParameterValue (id); }
    void updateToneStack (bool force);
    void updateBoost (bool on, bool force);
    void updateReverb (bool force);
    void setupCabinet();
    void processDelay (juce::dsp::AudioBlock<float>& mono);

    double currentSampleRate = 48000.0;

    // Parâmetros
    std::atomic<float> *pGateOn, *pGateThresh, *pBoostOn, *pBoostLevel;
    std::atomic<float> *pInput, *pGain, *pBass, *pMid, *pTreble, *pMaster, *pCab;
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
    juce::SmoothedValue<float> drive, makeup;
    Filter bass, mid, treble;
    float lastBass = -1.0f, lastMid = -1.0f, lastTreble = -1.0f;
    Filter cabHP, cabLowPeak, cabMidDip, cabPresence, cabLP1, cabLP2;

    // Efeitos
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delaySamples, delayMix, delayInput;
    float delayFbState = 0.0f, delayDamp = 0.5f;

    juce::dsp::Reverb reverb;
    float lastRevOn = -1.0f, lastRevSize = -1.0f, lastRevMix = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneProcessor)
};
