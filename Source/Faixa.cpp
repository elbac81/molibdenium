#include "Faixa.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace faixa
{
juce::StringArray extensoes()
{
    return { ".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3" };
}

bool eFaixa (const juce::File& f)
{
    return f.existsAsFile() && extensoes().contains (f.getFileExtension().toLowerCase());
}

std::shared_ptr<const Som> le (const juce::File& ficheiro, juce::String& erro)
{
    juce::AudioFormatManager formatos;
    formatos.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (ficheiro));
    if (leitor == nullptr || leitor->lengthInSamples <= 0 || leitor->sampleRate <= 0.0 || leitor->numChannels == 0)
    {
        erro = "Não deu para ler este ficheiro de som.";
        return nullptr;
    }
    if ((double) leitor->lengthInSamples / leitor->sampleRate > maxMinutos * 60.0)
    {
        erro = "Esta faixa é comprida de mais (o máximo são 15 minutos).";
        return nullptr;
    }
    auto som = std::make_shared<Som>();
    const int n = (int) leitor->lengthInSamples;
    som->dados.setSize (2, n);
    som->dados.clear();
    if (! leitor->read (&som->dados, 0, n, 0, true, true))
    {
        erro = "Não deu para ler este ficheiro de som.";
        return nullptr;
    }
    if (leitor->numChannels == 1)
        som->dados.copyFrom (1, 0, som->dados, 0, 0, n);
    som->taxa = leitor->sampleRate;
    som->nome = ficheiro.getFileNameWithoutExtension();
    som->ficheiro = ficheiro;
    som->picos.assign ((size_t) numPicos, 0.0f);
    const auto* l = som->dados.getReadPointer (0);
    const auto* r = som->dados.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        auto& p = som->picos[(size_t) juce::jmin (numPicos - 1, (int) ((juce::int64) i * numPicos / n))];
        p = juce::jmax (p, std::abs (l[i]), std::abs (r[i]));
    }
    erro.clear();
    return som;
}

Leitor::~Leitor()
{
    paraAudio.store (nullptr);
}

void Leitor::prepare (double sampleRate)
{
    taxaSaida = sampleRate > 0.0 ? sampleRate : 48000.0;
    // O maior que pode ser preciso (um ficheiro a 192 kHz): 40 ms de janela.
    constexpr int maxN = 7680;
    janela.assign ((size_t) maxN, 0.0f);
    for (auto& c : cauda) c.assign ((size_t) maxN / 2, 0.0f);
    for (auto& f : fila)  f.assign ((size_t) maxN / 2, 0.0f);
    filaLida = filaHa = 0;
    fracao = 0.0;
    primeiro = true;
    ganhoAgora = ganhoDoVolume (volume.load());
    tocaAgora = 0.0f;
    for (auto& h : hist)
        for (auto& v : h)
            v = 0.0f;
    geracaoAudio = -1;   // volta a adotar a faixa (as medidas da janela dependem dela)
}

void Leitor::poe (std::shared_ptr<const Som> novo)
{
    // As que a thread de áudio já largou podem ir embora; a que está a tocar fica guardada até ela adotar a nova.
    if (geracaoVista.load() == geracao.load())
        antigas.clear();
    if (antigas.size() > 3)
        antigas.erase (antigas.begin(), antigas.end() - 3);   // (o áudio parado: sem ele ninguém lhes mexe; ao voltar adota primeiro a nova)
    if (atual != nullptr)
        antigas.push_back (atual);
    atual = std::move (novo);
    pedeToca.store (false);
    marcaA.store (-1.0);
    marcaB.store (-1.0);
    pedePos.store (0.0);
    posVista.store (0.0);
    paraAudio.store (atual.get());
    geracao.fetch_add (1);
}

void Leitor::toca (bool sim)
{
    pedeToca.store (sim && atual != nullptr);
}

void Leitor::vaiPara (double segundos)
{
    if (atual == nullptr)
        return;
    const double s = juce::jlimit (0.0, atual->segundos(), segundos);
    pedePos.store (s);
    posVista.store (s);
}

void Leitor::repete()
{
    if (atual == nullptr)
        return;
    const double a = marcaA.load(), b = marcaB.load(), pos = posVista.load();
    if (b >= 0.0 || (a >= 0.0 && pos < a + 0.2))
    {
        marcaA.store (-1.0);
        marcaB.store (-1.0);
    }
    else if (a >= 0.0)
        marcaB.store (pos);
    else
        marcaA.store (pos);
}

void Leitor::marca (double a, double b)
{
    if (atual == nullptr || b <= a || a < 0.0)
    {
        marcaA.store (-1.0);
        marcaB.store (-1.0);
        return;
    }
    marcaA.store (a);
    marcaB.store (juce::jmin (b, atual->segundos()));
}

void Leitor::setVelocidade (float percentagem)
{
    velocidade.store (juce::jlimit (25.0f, 100.0f, percentagem));
}

void Leitor::setVolume (float zeroACem)
{
    volume.store (juce::jlimit (0.0f, 100.0f, zeroACem));
}

void Leitor::setTom (int meiosTons)
{
    tom.store (juce::jlimit (-maxTom, maxTom, meiosTons));
}

Leitor::Estado Leitor::estado() const
{
    Estado e;
    e.ha = atual != nullptr;
    if (! e.ha)
        return e;
    e.toca = pedeToca.load();
    e.titulo = atual->nome;
    e.dura = atual->segundos();
    e.pos = juce::jlimit (0.0, e.dura, posVista.load());
    const double a = marcaA.load(), b = marcaB.load();
    e.repete = b >= 0.0 ? 2 : a >= 0.0 ? 1 : 0;
    e.a = juce::jmax (0.0, a);
    e.b = juce::jmax (0.0, b);
    e.velocidade = velocidade.load();
    e.tom = tom.load();
    return e;
}

float Leitor::amostra (const Som& s, int canal, juce::int64 i) const
{
    return i >= 0 && i < (juce::int64) s.dados.getNumSamples() ? s.dados.getReadPointer (canal)[(int) i] : 0.0f;
}

void Leitor::adota()
{
    const int g = geracao.load();
    if (g == geracaoAudio)
        return;
    somAudio = paraAudio.load();
    geracaoAudio = g;
    geracaoVista.store (g);
    if (somAudio != nullptr)
    {
        N = juce::jlimit (64, (int) janela.size(), 2 * (int) std::lround (0.02 * somAudio->taxa));
        Hs = N / 2;
        procura = (int) std::lround (0.012 * somAudio->taxa);
        for (int k = 0; k < N; ++k)
            janela[(size_t) k] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) k / (float) N);
    }
    for (auto& c : cauda)
        std::fill (c.begin(), c.end(), 0.0f);
    filaLida = filaHa = 0;
    fracao = 0.0;
    pa = 0.0;
    primeiro = true;
    tocaAgora = 0.0f;
    ganhoAgora = ganhoDoVolume (volume.load());   // começa já no volume pedido (sem rampa desde o de antes)
    for (auto& h : hist)
        for (auto& v : h)
            v = 0.0f;
}

void Leitor::grao()
{
    const Som& s = *somAudio;
    // (v1.15) O tom: o que o acerto de taxa vai ler a mais (ou a menos) tem de sair daqui mais comprido (ou mais curto).
    const double vel = (double) juce::jlimit (25.0f, 100.0f, velocidade.load()) * 0.01 / fatorDoTom (tom.load());
    const juce::int64 alvo = (juce::int64) std::llround (pa);
    juce::int64 pos = alvo;
    if (! primeiro && alvo != ultimo + Hs)
    {
        // Onde, até 12 ms à volta do alvo, o som mais se parece com a continuação natural da janela anterior (de 4 em 4 amostras
        // para a conta grossa; depois afina-se à volta da melhor).
        const juce::int64 natural = ultimo + Hs;
        const auto* l = s.dados.getReadPointer (0);
        const auto* r = s.dados.getReadPointer (1);
        const juce::int64 fim = (juce::int64) s.dados.getNumSamples();
        auto mono = [&] (juce::int64 i) { return i >= 0 && i < fim ? l[(int) i] + r[(int) i] : 0.0f; };
        auto parecenca = [&] (juce::int64 candidato, int passo)
        {
            double cruzada = 0.0, energia = 1.0e-9;
            for (int k = 0; k < Hs; k += passo)
            {
                const float a = mono (natural + k), b = mono (candidato + k);
                cruzada += (double) a * b;
                energia += (double) b * b;
            }
            return cruzada / std::sqrt (energia);
        };
        double melhor = -1.0e30;
        juce::int64 onde = alvo;
        for (int d = -procura; d <= procura; d += 4)
            if (const double p = parecenca (alvo + d, 4); p > melhor)
            {
                melhor = p;
                onde = alvo + d;
            }
        const juce::int64 centro = onde;
        melhor = -1.0e30;
        for (int d = -3; d <= 3; ++d)
            if (const double p = parecenca (centro + d, 2); p > melhor)
            {
                melhor = p;
                onde = centro + d;
            }
        pos = onde;
    }
    for (int c = 0; c < 2; ++c)
    {
        auto& saida = fila[(size_t) c];
        auto& resto = cauda[(size_t) c];
        for (int k = 0; k < Hs; ++k)
        {
            saida[(size_t) k] = resto[(size_t) k] + janela[(size_t) k] * amostra (s, c, pos + k);
            resto[(size_t) k] = janela[(size_t) (Hs + k)] * amostra (s, c, pos + Hs + k);
        }
    }
    ultimo = pos;
    primeiro = false;
    filaLida = 0;
    filaHa = Hs;
    // À velocidade normal o alvo seguinte é a continuação do que saiu (o ficheiro tal e qual, também depois de um salto).
    pa = (std::abs (vel - 1.0) < 0.001 ? (double) pos : pa) + vel * (double) Hs;
    const double a = marcaA.load(), b = marcaB.load();
    if (b > a && a >= 0.0 && pa >= b * s.taxa)
        pa = a * s.taxa + juce::jmin (pa - b * s.taxa, (double) Hs);
}

void Leitor::processa (float* esq, float* dir, int n)
{
    adota();
    const Som* s = somAudio;
    if (s == nullptr)
    {
        tocaVisto.store (false);
        return;
    }
    if (const double p = pedePos.exchange (-1.0); p >= 0.0)
        pa = p * s->taxa;
    const bool quer = pedeToca.load();
    if (! quer && tocaAgora <= 0.0f)
        return;
    const float alvoGanho = ganhoDoVolume (volume.load());
    const float rampa = 1.0f / (0.01f * (float) taxaSaida), kGanho = 1.0f - std::exp (-1.0f / (0.01f * (float) taxaSaida));
    const double passo = s->taxa / taxaSaida * fatorDoTom (tom.load());
    const double fim = (double) s->dados.getNumSamples();
    bool acabou = false;
    for (int i = 0; i < n; ++i)
    {
        tocaAgora = quer ? juce::jmin (1.0f, tocaAgora + rampa) : juce::jmax (0.0f, tocaAgora - rampa);
        if (tocaAgora <= 0.0f && ! quer)
            break;
        ganhoAgora += kGanho * (alvoGanho - ganhoAgora);
        while (fracao >= 1.0)
        {
            if (filaLida >= filaHa)
            {
                if (pa >= fim && marcaB.load() < 0.0)
                    acabou = true;
                grao();
            }
            for (int c = 0; c < 2; ++c)
            {
                hist[c][0] = hist[c][1]; hist[c][1] = hist[c][2]; hist[c][2] = hist[c][3];
                hist[c][3] = fila[(size_t) c][(size_t) filaLida];
            }
            ++filaLida;
            fracao -= 1.0;
        }
        // Hermite de 4 pontos (Catmull-Rom) entre hist[1] e hist[2].
        const float t = (float) fracao, g = ganhoAgora * tocaAgora;
        float sai[2];
        for (int c = 0; c < 2; ++c)
        {
            const float y0 = hist[c][0], y1 = hist[c][1], y2 = hist[c][2], y3 = hist[c][3];
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            sai[c] = ((c3 * t + c2) * t + c1) * t + y1;
        }
        if (dir != nullptr)
        {
            esq[i] += g * sai[0];
            dir[i] += g * sai[1];
        }
        else
            esq[i] += g * 0.5f * (sai[0] + sai[1]);   // saída mono: os dois lados juntos
        fracao += passo;
    }
    if (acabou)
    {
        // Chegou ao fim: para e volta ao princípio.
        pedeToca.store (false);
        pa = 0.0;
        primeiro = true;
        for (auto& c : cauda)
            std::fill (c.begin(), c.end(), 0.0f);
        filaLida = filaHa = 0;
        tocaAgora = 0.0f;
    }
    posVista.store (juce::jlimit (0.0, fim, pa) / s->taxa);
    tocaVisto.store (quer && ! acabou);
}
}
