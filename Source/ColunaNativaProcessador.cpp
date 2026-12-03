#include "PluginProcessor.h"

// A coluna nativa no processador (ver ColunaNativa.h): os ajustes de cada canal, o estado e a
// cabine do canal na thread de áudio (a IR ou a coluna nativa, e o crossfade entre elas).

void BactoneProcessor::preparaColunas (double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock lock (colunaLock);
    for (int a = 0; a < numAmps; ++a)
    {
        colunas[(size_t) a].prepara (sampleRate, samplesPerBlock);
        cabModos[(size_t) a] = {};
        desenhaColuna (a);
    }
    cabOutro.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
}

void BactoneProcessor::desenhaColuna (int amp)
{
    caixasColuna[(size_t) amp].escreve (colunanativa::desenha (ajustesColuna[(size_t) amp], currentSampleRate,
                                                               irReferenceEnergy (currentSampleRate)));
}

void BactoneProcessor::setColunaNativa (int amp, const colunanativa::Ajustes& novos)
{
    if (amp < 0 || amp >= numAmps)
        return;
    auto a = novos;
    a.micros[0].ligado = true;
    const juce::ScopedLock lock (colunaLock);
    // Os de origem com a IR não se escrevem: um estado ou preset sem "colunaN" é o de antes.
    if (a == colunanativa::Ajustes())
        params.state.removeProperty (colunaProperty (amp), nullptr);
    else
        params.state.setProperty (colunaProperty (amp), colunanativa::paraTexto (a), nullptr);
    const bool mudou = a != ajustesColuna[(size_t) amp];
    ajustesColuna[(size_t) amp] = a;
    colunaQuer[(size_t) amp].store (a.ligada);
    if (mudou)
        desenhaColuna (amp);
}

colunanativa::Ajustes BactoneProcessor::getColunaNativa (int amp) const
{
    const juce::ScopedLock lock (colunaLock);
    return ajustesColuna[(size_t) juce::jlimit (0, numAmps - 1, amp)];
}

void BactoneProcessor::leColunasDoEstado()
{
    for (int amp = 0; amp < numAmps; ++amp)
    {
        colunanativa::Ajustes a;
        if (! colunanativa::doTexto (params.state.getProperty (colunaProperty (amp)).toString(), a))
            a = {};
        setColunaNativa (amp, a);
    }
}

int BactoneProcessor::cabineQuer (int canal, bool usouModelo) const
{
    // Como até aqui: só com um modelo (ou o amp nativo) a soar, a cabine ligada e o modelo sem cabine.
    // O amp nativo não traz cabine.
    if (! (usouModelo && pCab->load() > 0.5f && (nativoCanais[(size_t) canal].soa || ! cabinetSkipped (canal))))
        return 0;
    if (colunaQuer[(size_t) canal].load())
        return 2;
    return irLoaded[(size_t) canal] ? 1 : 0;
}

void BactoneProcessor::limpaCabine (int canal)
{
    colunas[(size_t) canal].limpa();
    cabModos[(size_t) canal] = {};
}

void BactoneProcessor::processaCabine (int canal, bool usouModelo, float* d, int n)
{
    auto& m = cabModos[(size_t) canal];
    const int quer = cabineQuer (canal, usouModelo);
    if (quer != m.soa)
    {
        // Entrar na nativa ou sair dela a tocar cruza os dois sons; o resto troca logo, como antes.
        const bool cruza = m.soa >= 0 && (quer == 2 || m.soa == 2);
        if (quer == 2 && m.soa != 2)
            colunas[(size_t) canal].limpa();
        if (quer == 1 && m.soa == 2)
            convolutions[(size_t) canal].reset();
        m.de = m.soa;
        m.fade = cruza ? namFadeLength : 0;
        m.soa = quer;
    }
    auto corre = [this, canal] (int modo, float* x, int len)
    {
        if (modo == 1)
        {
            float* canais[] { x };
            juce::dsp::AudioBlock<float> bloco (canais, 1, (size_t) len);
            juce::dsp::ProcessContextReplacing<float> ctx (bloco);
            convolutions[(size_t) canal].process (ctx);
        }
        else if (modo == 2)
            colunas[(size_t) canal].processa (caixasColuna[(size_t) canal], x, len);
    };
    if (m.fade <= 0)
    {
        corre (m.soa, d, n);
        return;
    }
    const int len = juce::jmin (n, (int) cabOutro.size());
    std::copy (d, d + len, cabOutro.data());
    corre (m.de, cabOutro.data(), len);
    corre (m.soa, d, len);
    for (int i = 0; i < len; ++i)
    {
        const int falta = m.fade - i;
        const float t = falta <= 0 ? 1.0f : 1.0f - (float) falta / (float) namFadeLength;
        const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
        d[i] = g * d[i] + (1.0f - g) * cabOutro[(size_t) i];
    }
    m.fade = juce::jmax (0, m.fade - len);
}
