#include "NamModel.h"
#include "Lingua.h"
#include "NamMotor.h"
#include "VolumeNam.h"
#include "ColunaLuxo.h"

#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <optional>

namespace
{
    constexpr double referenceLoudnessDb = -18.0;
    constexpr double volumeDeReferenciaDb = -22.5;

    // As medidas guardadas: uma linha por modelo, «impressão digital, volume, distorção, corpo». A 1.ª linha é a versão da
    // medida (sobe quando o VolumeNam.h ou o medeDistorcao mudam: as antigas deixam de valer).
    struct Medida { double volume = 0.0, distorcao = 0.0, corpo = 0.0; };   // corpo (v1.28): ver fx::CorpoColuna
    const juce::String versaoDasMedidas = "tonedraw-medidas-2";
    std::mutex trincoMedidas;
    std::map<juce::String, Medida> medidas;
    juce::File ficheiroMedidas;
    bool medidasEscolhidas = false;

    // O conteúdo (FNV-1a de 64 bits e o tamanho) e o Lite ou o Full.
    juce::String impressaoDigital (const juce::File& file, bool lite)
    {
        juce::MemoryBlock dados;
        if (! file.loadFileAsData (dados) || dados.getSize() == 0)
            return {};
        juce::uint64 h = 14695981039346656037ull;
        for (const char c : dados)
            h = (h ^ (juce::uint8) c) * 1099511628211ull;
        return juce::String::toHexString ((juce::int64) h) + "-" + juce::String ((juce::int64) dados.getSize()) + (lite ? "-l" : "-f");
    }

    std::optional<Medida> medidaGuardada (const juce::String& chave)
    {
        const std::lock_guard<std::mutex> l (trincoMedidas);
        const auto m = medidas.find (chave);
        return chave.isEmpty() || m == medidas.end() ? std::nullopt : std::optional<Medida> (m->second);
    }

    void guardaMedida (const juce::String& chave, Medida m)
    {
        if (chave.isEmpty() || ! std::isfinite (m.volume) || ! std::isfinite (m.distorcao) || ! std::isfinite (m.corpo))
            return;
        const std::lock_guard<std::mutex> l (trincoMedidas);
        medidas[chave] = m;
        if (ficheiroMedidas == juce::File())
            return;
        ficheiroMedidas.getParentDirectory().createDirectory();
        juce::FileOutputStream s (ficheiroMedidas);   // junta ao fim
        if (! s.openedOk())
            return;
        if (s.getPosition() == 0)
            s << versaoDasMedidas << "\n";
        s << chave << " " << juce::String (m.volume, 3) << " " << juce::String (m.distorcao, 5) << " " << juce::String (m.corpo, 3) << "\n";
    }
}

void NamModel::guardaMedidasEm (const juce::File& ficheiro, bool recomeca)
{
    const std::lock_guard<std::mutex> l (trincoMedidas);
    if (std::exchange (medidasEscolhidas, true) && ! recomeca)
        return;
    if (recomeca)
        medidas.clear();
    ficheiroMedidas = ficheiro;
    if (ficheiro == juce::File())
        return;
    juce::StringArray linhas;
    ficheiro.readLines (linhas);
    if (linhas.isEmpty())
        return;
    if (linhas[0] != versaoDasMedidas || linhas.size() > 20000)
    {
        ficheiro.deleteFile();   // de outra versão da medida (ou enorme): recomeça
        return;
    }
    for (int i = 1; i < linhas.size(); ++i)
    {
        const auto p = juce::StringArray::fromTokens (linhas[i], " ", "");
        const Medida m { p[1].getDoubleValue(), p[2].getDoubleValue(), p[3].getDoubleValue() };
        if (p.size() == 4 && p[0].length() > 16 && m.volume >= -200.0 && m.volume <= 100.0 && m.distorcao >= 0.0 && m.distorcao <= 1.0 && std::abs (m.corpo) <= 6.0)
            medidas[p[0]] = m;
    }
}

NamModel::~NamModel() = default;

std::unique_ptr<NamModel> NamModel::load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error,
                                          int oversampling, bool lite, int tetoAuto, bool amp)
{
    if (! file.existsAsFile())
    {
        error = lingua::T ("O ficheiro não existe.");
        return nullptr;
    }

    std::unique_ptr<NamModel> model (new NamModel());
    model->file = file;
    const double tamanho = lite ? 0.0 : 1.0;   // nos A2: o Lite ou o Full
    model->dsp = nam_motor::carrega (file, error, nam_motor::Motor::automatico, tamanho);   // o AVX2, se o PC o tiver (ver NamMotor.h)
    if (model->dsp == nullptr)
    {
        // O motor diz "Modelo inválido." ou "Modelo inválido: <razão da biblioteca, em inglês>".
        const auto invalido = juce::String::fromUTF8 ("Modelo inválido");
        if (error.isEmpty() || error == invalido + ".")
            error = lingua::T ("Modelo inválido.");
        else if (error.startsWith (invalido + ": "))
            error = lingua::T ("Modelo inválido: {razao}").replace ("{razao}", error.fromFirstOccurrenceOf (": ", false, false));
        return nullptr;
    }

    if (model->dsp->temLoudness())
        model->outputNormalisation = (float) std::pow (10.0, (referenceLoudnessDb - model->dsp->loudness()) / 20.0);
    // O volume e a distorção (v1.03): guardados de outra vez, ou medidos agora. A captura de um pedal não os usa.
    if (amp)
    {
        const auto chave = impressaoDigital (file, lite);
        auto medida = medidaGuardada (chave);
        if (! medida)
        {
            double corpo = 0.0;
            const double volume = medeVolume (*model->dsp, corpo);
            medida = Medida { volume, model->dsp->qualquerTaxa() ? 0.0 : medeDistorcao (*model->dsp), corpo };
            guardaMedida (chave, *medida);
        }
        model->distorcao = medida->distorcao;
        model->corpoDb = (float) medida->corpo;
        if (medida->volume > -100.0)
            model->outputNormalisation = (float) std::pow (10.0, juce::jlimit (-60.0, 60.0, volumeDeReferenciaDb - medida->volume) / 20.0);
    }
    if (model->dsp->temNivelDeEntrada() && std::isfinite (model->dsp->nivelDeEntrada()))
        model->inputLevel = model->dsp->nivelDeEntrada();

    // Qualidade automática (v0.79, oversampling 0): mede quanto o modelo distorce e escolhe as fases.
    // Os de muito ganho (onde o aliasing se ouve) vão a 4x; os limpos e os crunch a 2x. 'tetoAuto'
    // baixa o máximo quando o CPU não chega (ver BactoneProcessor::verificaCarga).
    if (! model->dsp->qualquerTaxa())
    {
        if (! amp)
            model->distorcao = medeDistorcao (*model->dsp);
        if (oversampling <= 0)
        {
            const int escolha = model->distorcao >= distorcaoMuitoGanho ? 4 : 2;
            oversampling = juce::jlimit (1, 4, juce::jmin (escolha, tetoAuto));
        }
    }

    const double doTeste = custoDeTeste.load();
    model->custo = doTeste >= 0.0 ? doTeste / (lite ? fullSobreLite : 1.0) : medeCusto (*model->dsp, juce::jlimit (16, 256, maxBlockSize));

    // As outras fases: o mesmo ficheiro, no mesmo motor (o som tem de ser igual nas M cópias).
    model->fases = model->dsp->qualquerTaxa() ? 1 : (oversampling >= 4 ? 4 : oversampling >= 2 ? 2 : 1);
    for (int k = 1; k < model->fases; ++k)
    {
        juce::String erroCopia;
        auto copia = nam_motor::carrega (file, erroCopia, model->dsp->motor(), tamanho);
        if (copia == nullptr)
        {
            model->fases = 1;   // não devia acontecer (o ficheiro já carregou uma vez): fica a 1x
            model->copias.clear();
            break;
        }
        model->copias.push_back (std::move (copia));
    }

    model->prepare (sampleRate, maxBlockSize);
    return model;
}

std::atomic<double> NamModel::custoDeTeste { -1.0 };

// (v1.23) O que o modelo gasta neste PC: quatro bocados de ~21 ms de áudio, e conta o mais rápido (os outros podem ter
// apanhado o PC ocupado). Num PC lento são uns 10 ms, uma vez por modelo carregado.
double NamModel::medeCusto (nam_motor::Modelo& m, int bloco)
{
    const double taxa = m.taxaEsperada() > 0.0 ? m.taxaEsperada() : 48000.0;
    m.reset (taxa, bloco);
    std::vector<float> x ((size_t) bloco), y ((size_t) bloco);
    juce::Random acaso (7);
    for (auto& v : x)
        v = 0.1f * (acaso.nextFloat() - 0.5f);
    const int blocos = juce::jmax (1, 1024 / bloco);
    double melhor = 1.0e9;
    for (int k = 0; k < 4; ++k)
    {
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int b = 0; b < blocos; ++b)
            m.process (x.data(), y.data(), bloco);
        melhor = juce::jmin (melhor, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0));
    }
    return melhor * taxa / (blocos * bloco);
}

// A distorção do modelo: uma sinusoide de 1 kHz a -20 dBFS (uma nota forte de uma guitarra, com
// a calibração de origem) passa pelo modelo à taxa dele; mede-se a parte da saída que não é a
// fundamental (0 = limpo, 1 = só harmónicos). Os 100 ms do fim, com um número inteiro de períodos:
// a fundamental sai exata por correlação, sem janela.
double NamModel::medeDistorcao (nam_motor::Modelo& m)
{
    const double taxa = m.taxaEsperada() > 0.0 ? m.taxaEsperada() : 48000.0;
    const int bloco = 512;
    m.reset (taxa, bloco);
    const int total = (int) (taxa * 0.2), analise = (int) (taxa * 0.1);
    const double w = juce::MathConstants<double>::twoPi * 1000.0 / taxa;
    std::vector<float> x ((size_t) total), y ((size_t) total);
    for (int i = 0; i < total; ++i)
        x[(size_t) i] = (float) (0.1 * std::sin (w * i));
    for (int i = 0; i < total; i += bloco)
        m.process (x.data() + i, y.data() + i, juce::jmin (bloco, total - i));
    double re = 0.0, im = 0.0, energia = 0.0, media = 0.0;
    const int inicio = total - analise;
    for (int i = inicio; i < total; ++i)
        media += y[(size_t) i];
    media /= analise;
    for (int i = inicio; i < total; ++i)
    {
        const double v = y[(size_t) i] - media;
        re += v * std::cos (w * i);
        im += v * std::sin (w * i);
        energia += v * v;
    }
    if (! std::isfinite (energia) || energia <= 1.0e-20)
        return 0.0;
    const double fundamental = 2.0 * (re * re + im * im) / analise;   // a energia da fundamental
    return juce::jlimit (0.0, 1.0, 1.0 - fundamental / energia);
}

// O volume com que o modelo soa a uma guitarra (ver VolumeNam.h), à taxa dele.
double NamModel::medeVolume (nam_motor::Modelo& m, double& corpo)
{
    const double taxa = m.taxaEsperada() > 0.0 ? m.taxaEsperada() : 48000.0;
    const int bloco = 512;
    m.reset (taxa, bloco);
    auto x = volumenam::guitarra (taxa);
    std::vector<float> y (x.size());
    for (int i = 0; i < (int) x.size(); i += bloco)
        m.process (x.data() + i, y.data() + i, juce::jmin (bloco, (int) x.size() - i));
    const double volume = volumenam::mede (y, taxa);
    // (v1.28) Quanto volume o Corpo a 50 tira a este modelo. (Menos 0,5 dB: com a gravação do utilizador, em dez modelos com coluna, esta
    // guitarra de medida pedia em média mais 0,5 do que o preciso.)
    fx::CorpoColuna c;
    c.prepare (taxa);
    c.process (y.data(), nullptr, (int) y.size(), 0.5f);
    const double com = volumenam::mede (y, taxa);
    corpo = volume > -100.0 && com > -100.0 ? juce::jlimit (-6.0, 6.0, volume - com - 0.5) : 0.0;
    return volume;
}

bool NamModel::usesAvx2() const
{
    return dsp->motor() == nam_motor::Motor::avx2;
}

void NamModel::prepare (double sampleRate, int maxBlockSize)
{
    const int maxBlock = juce::jmax (1, maxBlockSize);

    // Os modelos que não dizem a taxa foram treinados a 48 kHz (o plugin oficial assume o mesmo).
    const double expected = getExpectedSampleRate();
    const double trained = expected > 0.0 ? expected : 48000.0;
    modelRate = dsp->qualquerTaxa() ? sampleRate : trained;

    // A taxa interna: a do modelo vezes as fases. Só se reamostra se não for a do programa (um
    // modelo de 48 kHz a 2x num programa a 96 kHz corre as duas fases sem filtros).
    const double interna = modelRate * fases;
    resampling = std::abs (interna - sampleRate) >= 0.5;
    int bloco = maxBlock;
    if (resampling)
    {
        roundTrip.prepare (sampleRate, interna, maxBlock);
        bloco = roundTrip.getMaxInnerBlock();
    }

    // Cada fase recebe no máximo uma em cada 'fases' amostras de um pedaço (e mais uma).
    modelBlock = fases > 1 ? bloco / fases + 1 : bloco;
    input.assign ((size_t) modelBlock, 0.0f);
    faseEntrada.assign ((size_t) fases, std::vector<float> ((size_t) modelBlock, 0.0f));
    faseSaida.assign ((size_t) fases, std::vector<float> ((size_t) modelBlock, 0.0f));
    faseAtual = 0;
    dsp->reset (modelRate, modelBlock);   // também "aquece" o modelo, para não arrancar com ruído
    for (auto& copia : copias)
        copia->reset (modelRate, modelBlock);
}

double NamModel::getExpectedSampleRate() const
{
    return dsp->taxaEsperada();
}

void NamModel::process (float* data, int numSamples)
{
    if (resampling)
        roundTrip.process (data, numSamples, [this] (float* x, int n) { runModel (x, n); });
    else
        runModel (data, numSamples);
}

void NamModel::runModel (float* data, int numSamples)
{
    // Em pedaços de no máximo modelBlock amostras (por fase), que é o que o modelo preparou.
    const int pedaco = fases > 1 ? (modelBlock - 1) * fases : modelBlock;
    for (int offset = 0; offset < numSamples; offset += pedaco)
    {
        const int n = juce::jmin (pedaco, numSamples - offset);
        float* out = data + offset;
        if (fases == 1)
        {
            std::copy (data + offset, data + offset + n, input.begin());
            dsp->process (input.data(), out, n);
        }
        else
        {
            // Cada amostra vai para a cópia da sua fase; as saídas voltam a entrelaçar-se.
            std::array<int, 4> conta {};
            for (int i = 0, k = faseAtual; i < n; ++i, k = (k + 1 == fases ? 0 : k + 1))
                faseEntrada[(size_t) k][(size_t) conta[(size_t) k]++] = out[i];
            for (int k = 0; k < fases; ++k)
                if (conta[(size_t) k] > 0)
                    (k == 0 ? dsp : copias[(size_t) (k - 1)])->process (faseEntrada[(size_t) k].data(), faseSaida[(size_t) k].data(), conta[(size_t) k]);
            conta.fill (0);
            for (int i = 0, k = faseAtual; i < n; ++i, k = (k + 1 == fases ? 0 : k + 1))
                out[i] = faseSaida[(size_t) k][(size_t) conta[(size_t) k]++];
            faseAtual = (faseAtual + n) % fases;
        }

        // Um modelo com pesos muito grandes (ou que diverge) pode dar infinitos ou NaN: um só
        // valor desses estragava o resto da cadeia (o delay e o reverb guardam-no). Fica silêncio.
        for (int i = 0; i < n; ++i)
        {
            const float y = out[i] * outputNormalisation;
            out[i] = std::isfinite (y) ? y : 0.0f;
        }
    }
}
