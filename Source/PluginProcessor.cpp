#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float bias = 0.2f;              // assimetria do pré-amp: harmónicos pares, como uma válvula
    constexpr double maxDelaySeconds = 2.0;

    float knobToDb (float knob) { return (knob - 5.0f) * 2.4f; }   // 0..10 -> -12..+12 dB
    float dbGain (float db)     { return juce::Decibels::decibelsToGain (db); }

    // Compensação do pré-amp: com pouco ganho fica perto de 1 (limpo à mesma altura que a entrada);
    // saturado, a saída fica perto de 0,15 (cerca de -16 dBFS) seja qual for o Gain.
    // Fica folga para o boost, o delay e o reverb somarem sem saturar a saída.
    constexpr float saturatedLevel = 0.15f;
    float makeupFor (float driveGain) { return saturatedLevel / std::tanh (driveGain * saturatedLevel); }
}

BactoneProcessor::BactoneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Bactone", createLayout())
{
    pGateOn     = raw ("gate_on");
    pGateThresh = raw ("gate_thresh");
    pBoostOn    = raw ("boost_on");
    pBoostLevel = raw ("boost_level");

    pInput  = raw ("input");
    pGain   = raw ("gain");
    pBass   = raw ("bass");
    pMid    = raw ("mid");
    pTreble = raw ("treble");
    pMaster = raw ("master");
    pCab    = raw ("cab");

    pDelayOn   = raw ("delay_on");
    pDelayTime = raw ("delay_time");
    pDelayFb   = raw ("delay_fb");
    pDelayMix  = raw ("delay_mix");

    pReverbOn   = raw ("reverb_on");
    pReverbSize = raw ("reverb_size");
    pReverbMix  = raw ("reverb_mix");
}

juce::AudioProcessorValueTreeState::ParameterLayout BactoneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto ranged = [] (const char* id, const char* name, NormalisableRange<float> range, float def, const char* unit)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, String::fromUTF8 (name), range, def,
                                                      AudioParameterFloatAttributes().withLabel (unit));
    };
    auto knob = [&] (const char* id, const char* name, float def)
    {
        return ranged (id, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def, "");
    };
    auto toggle = [] (const char* id, const char* name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, String::fromUTF8 (name), def);
    };

    NormalisableRange<float> delayRange (50.0f, 1500.0f, 1.0f);
    delayRange.setSkewForCentre (400.0f);

    // Pedais
    layout.add (toggle ("gate_on",     "Gate", false));
    layout.add (ranged ("gate_thresh", "Gate Limiar", { -80.0f, -20.0f, 0.1f }, -55.0f, "dB"));
    layout.add (toggle ("boost_on",    "Boost", false));
    layout.add (ranged ("boost_level", "Boost Nível", { 0.0f, 12.0f, 0.1f }, 6.0f, "dB"));

    // Amp
    layout.add (ranged ("input",  "Entrada", { -24.0f, 24.0f, 0.1f }, 0.0f, "dB"));
    layout.add (knob   ("gain",   "Gain",    4.0f));
    layout.add (knob   ("bass",   "Graves",  5.0f));
    layout.add (knob   ("mid",    "Médios",  5.0f));
    layout.add (knob   ("treble", "Agudos",  5.0f));
    layout.add (ranged ("master", "Master",  { -40.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    layout.add (toggle ("cab",    "Cabine",  true));

    // Efeitos
    layout.add (toggle ("delay_on",    "Delay", false));
    layout.add (ranged ("delay_time",  "Delay Tempo", delayRange, 380.0f, "ms"));
    layout.add (ranged ("delay_fb",    "Delay Repetições", { 0.0f, 90.0f, 0.1f }, 35.0f, "%"));
    layout.add (ranged ("delay_mix",   "Delay Mistura", { 0.0f, 100.0f, 0.1f }, 25.0f, "%"));
    layout.add (toggle ("reverb_on",   "Reverb", false));
    layout.add (ranged ("reverb_size", "Reverb Sala", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    layout.add (ranged ("reverb_mix",  "Reverb Mistura", { 0.0f, 100.0f, 0.1f }, 20.0f, "%"));

    return layout;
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
    currentSampleRate = sampleRate;
    const juce::dsp::ProcessSpec mono   { sampleRate, (juce::uint32) samplesPerBlock, 1 };
    const juce::dsp::ProcessSpec stereo { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    // Pedais
    gate.prepare (mono);
    gate.setRatio (10.0f);
    gate.setAttack (1.0f);
    gate.setRelease (120.0f);
    boostGain.prepare (mono);
    boostGain.setRampDurationSeconds (0.02);

    // Amp
    for (auto* g : { &inputGain, &outputGain })
    {
        g->prepare (mono);
        g->setRampDurationSeconds (0.05);
    }

    for (auto* f : { &boostLow, &boostMid, &tightHP, &bass, &mid, &treble,
                     &cabHP, &cabLowPeak, &cabMidDip, &cabPresence, &cabLP1, &cabLP2 })
        f->prepare (mono);

    *tightHP.coefficients = Coeffs::makeHighPass (sampleRate, 100.0f, 0.707f);
    updateBoost (pBoostOn->load() > 0.5f, true);
    updateToneStack (true);
    setupCabinet();

    oversampling.initProcessing ((size_t) samplesPerBlock);
    oversampling.reset();
    setLatencySamples ((int) std::round (oversampling.getLatencyInSamples()));

    const double osRate = sampleRate * (double) oversampling.getOversamplingFactor();
    drive.reset (osRate, 0.05);
    makeup.reset (osRate, 0.05);
    const float driveGain = dbGain (pGain->load() * 5.0f);
    drive.setCurrentAndTargetValue (driveGain);
    makeup.setCurrentAndTargetValue (makeupFor (driveGain));

    // Efeitos
    delayLine.setMaximumDelayInSamples ((int) (sampleRate * maxDelaySeconds) + 1);
    delayLine.prepare (mono);
    delayLine.reset();
    delayFbState = 0.0f;
    delayDamp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 4000.0f / (float) sampleRate);
    delaySamples.reset (sampleRate, 0.25);
    delayMix.reset (sampleRate, 0.05);
    delayInput.reset (sampleRate, 0.01);
    delaySamples.setCurrentAndTargetValue (pDelayTime->load() * 0.001f * (float) sampleRate);

    reverb.prepare (stereo);
    reverb.reset();
    updateReverb (true);
}

void BactoneProcessor::updateBoost (bool on, bool force)
{
    if (! force && (int) on == lastBoostOn)
        return;

    // Desligado, os filtros ficam neutros (0 dB) em vez de saírem da cadeia: sem estalos.
    const auto sr = currentSampleRate;
    *boostLow.coefficients = Coeffs::makeLowShelf   (sr, 150.0f, 0.707f, dbGain (on ? -6.0f : 0.0f));
    *boostMid.coefficients = Coeffs::makePeakFilter (sr, 800.0f, 0.8f,   dbGain (on ?  5.0f : 0.0f));
    lastBoostOn = (int) on;
}

void BactoneProcessor::updateToneStack (bool force)
{
    const float b = pBass->load(), m = pMid->load(), t = pTreble->load();
    const auto sr = currentSampleRate;

    if (force || b != lastBass)
        *bass.coefficients = Coeffs::makeLowShelf (sr, 120.0f, 0.707f, dbGain (knobToDb (b)));
    if (force || m != lastMid)
        *mid.coefficients = Coeffs::makePeakFilter (sr, 700.0f, 0.7f, dbGain (knobToDb (m)));
    if (force || t != lastTreble)
        *treble.coefficients = Coeffs::makeHighShelf (sr, 3000.0f, 0.707f, dbGain (knobToDb (t)));

    lastBass = b; lastMid = m; lastTreble = t;
}

void BactoneProcessor::setupCabinet()
{
    // Aproximação de uma coluna 4x12 fechada. Mais tarde: carregar respostas de impulso (IR).
    const auto sr = currentSampleRate;
    *cabHP.coefficients       = Coeffs::makeHighPass   (sr, 75.0f, 0.707f);
    *cabLowPeak.coefficients  = Coeffs::makePeakFilter (sr, 110.0f, 1.0f, dbGain (4.0f));
    *cabMidDip.coefficients   = Coeffs::makePeakFilter (sr, 400.0f, 1.0f, dbGain (-3.0f));
    *cabPresence.coefficients = Coeffs::makePeakFilter (sr, 2200.0f, 1.5f, dbGain (3.0f));
    *cabLP1.coefficients      = Coeffs::makeLowPass    (sr, 5000.0f, 0.707f);
    *cabLP2.coefficients      = Coeffs::makeLowPass    (sr, 5000.0f, 0.707f);
}

void BactoneProcessor::updateReverb (bool force)
{
    const float on = pReverbOn->load(), size = pReverbSize->load(), mix = pReverbMix->load();
    if (! force && on == lastRevOn && size == lastRevSize && mix == lastRevMix)
        return;

    // Desligado, o wet desce a zero com rampa (o juce::Reverb suaviza os níveis).
    const float m = on > 0.5f ? mix * 0.01f : 0.0f;
    juce::dsp::Reverb::Parameters p;
    p.roomSize   = 0.3f + 0.65f * size * 0.01f;
    p.damping    = 0.5f;
    p.wetLevel   = m * 0.5f;
    p.dryLevel   = 1.0f - m * 0.4f;
    p.width      = 1.0f;
    p.freezeMode = 0.0f;
    reverb.setParameters (p);

    lastRevOn = on; lastRevSize = size; lastRevMix = mix;
}

void BactoneProcessor::processDelay (juce::dsp::AudioBlock<float>& mono)
{
    // Desligar o delay só corta a entrada: as repetições que já lá estão desvanecem.
    const bool on = pDelayOn->load() > 0.5f;
    const float fb = pDelayFb->load() * 0.01f;
    const float maxSamples = (float) (currentSampleRate * maxDelaySeconds) - 2.0f;

    delaySamples.setTargetValue (juce::jmin (pDelayTime->load() * 0.001f * (float) currentSampleRate, maxSamples));
    delayMix.setTargetValue (pDelayMix->load() * 0.01f);
    delayInput.setTargetValue (on ? 1.0f : 0.0f);

    auto* d = mono.getChannelPointer (0);
    for (size_t i = 0; i < mono.getNumSamples(); ++i)
    {
        delayLine.setDelay (delaySamples.getNextValue());
        const float wet = delayLine.popSample (0);
        delayFbState += delayDamp * (wet - delayFbState);   // repetições cada vez mais escuras
        delayLine.pushSample (0, d[i] * delayInput.getNextValue() + delayFbState * fb);
        d[i] += wet * delayMix.getNextValue();
    }
}

void BactoneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numOut = getTotalNumOutputChannels();

    juce::dsp::AudioBlock<float> block (buffer);
    auto mono = block.getSingleChannelBlock (0);   // a guitarra entra no canal 1
    juce::dsp::ProcessContextReplacing<float> ctx (mono);

    // --- Pedais ---
    inputGain.setGainDecibels (pInput->load());
    inputGain.process (ctx);

    if (pGateOn->load() > 0.5f)
    {
        gate.setThreshold (pGateThresh->load());
        gate.process (ctx);
    }

    const bool boostOn = pBoostOn->load() > 0.5f;
    updateBoost (boostOn, false);
    boostGain.setGainDecibels (boostOn ? pBoostLevel->load() : 0.0f);
    boostLow.process (ctx);
    boostMid.process (ctx);
    boostGain.process (ctx);

    // --- Amp ---
    tightHP.process (ctx);

    // Pré-amp: até 50 dB de ganho, saturação tanh assimétrica, compensação de volume.
    const float driveGain = dbGain (pGain->load() * 5.0f);
    drive.setTargetValue (driveGain);
    makeup.setTargetValue (makeupFor (driveGain));

    auto up = oversampling.processSamplesUp (mono);
    auto* d = up.getChannelPointer (0);
    const float tanhBias = std::tanh (bias);
    for (size_t i = 0; i < up.getNumSamples(); ++i)
        d[i] = (std::tanh (d[i] * drive.getNextValue() + bias) - tanhBias) * makeup.getNextValue();
    oversampling.processSamplesDown (mono);

    updateToneStack (false);
    bass.process (ctx);
    mid.process (ctx);
    treble.process (ctx);

    if (pCab->load() > 0.5f)
        for (auto* f : { &cabHP, &cabLowPeak, &cabMidDip, &cabPresence, &cabLP1, &cabLP2 })
            f->process (ctx);

    outputGain.setGainDecibels (pMaster->load());
    outputGain.process (ctx);

    // --- Efeitos ---
    processDelay (mono);

    for (int ch = 1; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    updateReverb (false);
    auto outBlock = block.getSubsetChannelBlock (0, (size_t) juce::jmin (numOut, 2));
    juce::dsp::ProcessContextReplacing<float> outCtx (outBlock);
    reverb.process (outCtx);
}

void BactoneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BactoneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (params.state.getType()))
            params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BactoneProcessor::createEditor()
{
    return new BactoneEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BactoneProcessor();
}
