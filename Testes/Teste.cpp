// Teste automático do Bactone: passa uma nota sintética pela cadeia inteira
// e confirma que a saída é válida (sem NaN, sem silêncio, sem picos absurdos)
// e que o delay e o reverb deixam cauda depois de a nota parar.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/NamModel.h"
#include "../Source/NamMotor.h"
#include "../Source/VolumeNam.h"
#include "../Source/Registo.h"
#include "../Source/Atualizar.h"
#include "../Source/Lingua.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <atomic>
#include <cstdio>
#include <map>
#include <numeric>
#include <thread>
#if defined (_MSC_VER)
 #include <crtdbg.h>
#endif
#if JUCE_WINDOWS
// Para o teste do TONEDRAW_NAM_MOTOR (o JUCE lê-a com GetEnvironmentVariableW), sem o windows.h.
extern "C" __declspec (dllimport) int __stdcall SetEnvironmentVariableW (const wchar_t* nome, const wchar_t* valor);
#endif
#include "GuitarraSintetica.h"
#include "../Source/Ajuda.h"
#include "../Source/Coluna.h"
#include "../Source/MidiMap.h"
#include "../Source/Icones.h"
#include "../Source/Novidades.h"
#include "TesteOitava.h"
#include "TesteAcordes.h"

// Reservas de memória no caminho do áudio (Linux, sem os verificadores de memória): a thread de
// áudio não pode pedir memória (o malloc pode ficar à espera de outra thread e o som estala). Com
// 'contaReservas' ligado, cada malloc/calloc/realloc/free desta thread conta.
#if JUCE_LINUX && ! defined (__SANITIZE_ADDRESS__) && ! defined (TONEDRAW_SEM_CONTAR_RESERVAS)
 #define TONEDRAW_CONTA_RESERVAS 1
 extern "C"
 {
    void* __libc_malloc (size_t);
    void* __libc_calloc (size_t, size_t);
    void* __libc_realloc (void*, size_t);
    void* __libc_memalign (size_t, size_t);
    void __libc_free (void*);
 }
 static thread_local bool contaReservas = false;
 static thread_local int reservasFeitas = 0;
 extern "C"
 {
    void* malloc (size_t n)                   { if (contaReservas) ++reservasFeitas; return __libc_malloc (n); }
    void* calloc (size_t a, size_t b)         { if (contaReservas) ++reservasFeitas; return __libc_calloc (a, b); }
    void* realloc (void* p, size_t n)         { if (contaReservas) ++reservasFeitas; return __libc_realloc (p, n); }
    void* memalign (size_t a, size_t n)       { if (contaReservas) ++reservasFeitas; return __libc_memalign (a, n); }
    void* aligned_alloc (size_t a, size_t n)  { if (contaReservas) ++reservasFeitas; return __libc_memalign (a, n); }
    int posix_memalign (void** p, size_t a, size_t n)
    {
        if (contaReservas) ++reservasFeitas;
        *p = __libc_memalign (a, n);
        return *p != nullptr ? 0 : 12;   // ENOMEM
    }
    void free (void* p)                       { if (contaReservas && p != nullptr) ++reservasFeitas; __libc_free (p); }
 }
#else
 #define TONEDRAW_CONTA_RESERVAS 0
#endif

namespace
{
    int falhas = 0;

    void verifica (bool ok, const char* descricao)
    {
        std::printf ("%s  %s\n", ok ? "OK   " : "FALHA", descricao);
        if (! ok) ++falhas;
    }

    // Um teste de rapidez (CPU, tempo real): com TONEDRAW_SEM_TEMPOS=1 no ambiente (a compilação
    // com os verificadores de memória, 5 a 20 vezes mais lenta) não conta; o resto corre igual.
    void verificaTempo (bool ok, const char* descricao)
    {
        static const bool semTempos = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_SEM_TEMPOS", {}).isNotEmpty();
        if (semTempos)
            std::printf ("SALTO  %s (TONEDRAW_SEM_TEMPOS)\n", descricao);
        else
            verifica (ok, descricao);
    }

    // Os modos do Octaver para as medidas.
    std::vector<testeOitava::Modo> modosOitava (bool)
    {
        std::vector<testeOitava::Modo> r;
        for (int i = 0; i < BactoneProcessor::octModeNames.size(); ++i)
            r.push_back ({ BactoneProcessor::octModeNames[i], i, {} });
        return r;
    }

    // Os objetivos da pesquisa para cada medida (ver TesteOitava.h): exigidos (contam como testes)
    // ou só objetivos (imprimem-se com «*» se não chegam). O índice é o do modo (0 Clássico, 1 Moderno).
    testeOitava::ObjetivoDe objetivosOitava (std::vector<testeOitava::Modo> modos)
    {
        return [modos] (const juce::String& medida, int i) -> std::optional<testeOitava::Objetivo>
        {
            const int modo = modos[(size_t) i].modo;
            const bool moderno = modo == 1;
            auto tem = [&] (const char* t) { return medida.contains (juce::String::fromUTF8 (t)); };
            using O = testeOitava::Objetivo;
            if (tem ("Ataque -1"))           return O { 5.0, false, moderno };
            if (tem ("Ataque +1"))           return O { 10.0, false, moderno };
            if (tem ("Recaída"))             return O { -9.0, true, false };
            if (tem ("Impureza -1"))         return O { -40.0, false, true };
            if (tem ("Impureza +1"))         return O { -35.0, false, moderno };
            if (tem ("Mistura") && tem ("mínimo")) return O { -2.0, true, true };
            if (tem ("Mistura -1") && tem ("máximo")) return O { 3.0, false, moderno };
            if (tem ("Corpo -1") && ! tem ("DI")) return O { 50.0, true, true };
            if (tem ("Seguimento") && tem ("vibrato") && tem ("cents")) return O { 5.0, false, moderno || tem ("-1") };
            if (tem ("Seguimento") && tem ("bend") && tem ("% más")) return O { 0.0, false, moderno || tem ("-1") };
            if (tem ("Seguimento") && tem ("legato") && tem ("% más")) return O { 8.0, false, false };
            if (tem ("Estalos"))             return O { 10.0, false, false };
            if (tem ("Ruído"))               return O { -90.0, false, true };
            if (tem ("Nota a morrer"))       return O { 5.0, false, true };
            if (tem ("CPU"))                 return O { 3.0, false, false };
            return std::nullopt;
        };
    }

    // Abre a janela com os presets numa pasta temporária: a janela cria e atualiza os presets
    // de fábrica, e os testes não podem mexer nos presets a sério de quem os corre.
    // Cada janela começa numa pasta limpa, sem restos das anteriores; apaga-se no fim dos testes.
    juce::File pastaJanela() { return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste janela"); }

    std::unique_ptr<juce::AudioProcessorEditor> abreEditor (BactoneProcessor& p)
    {
        pastaJanela().deleteRecursively();
        p.presets.setFolder (pastaJanela().getChildFile ("Presets"));
        p.setCalibrationFile (pastaJanela().getChildFile ("Calibracao.xml"));   // a janela pode mudá-la
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        if (auto* e = dynamic_cast<BactoneEditor*> (editor.get()))   // e a biblioteca de NAM e IR e a disposição também
        {
            e->getStageView()->setLibraryFolders (pastaJanela().getChildFile ("NAM"), pastaJanela().getChildFile ("IR"));
            e->getStageView()->setLayoutFile (pastaJanela().getChildFile ("Palco.json"));
        }
        return editor;
    }

    // Rato simulado: carrega em 'de', arrasta até 'ate' (em cinco passos) e larga. Os eventos vão
    // para o componente que está em 'de', como faz o rato a sério. Coordenadas da 'janela'.
    void arrasta (juce::Component& janela, juce::Point<int> de, juce::Point<int> ate,
                  juce::ModifierKeys botoes = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier))
    {
        auto* alvo = janela.getComponentAt (de);
        if (alvo == nullptr)
            return;
        auto fonte = juce::Desktop::getInstance().getMainMouseSource();
        const auto agora = juce::Time::getCurrentTime();
        const auto inicio = alvo->getLocalPoint (&janela, de).toFloat();
        auto evento = [&] (juce::Point<int> p, bool arrastou)
        {
            return juce::MouseEvent (fonte, alvo->getLocalPoint (&janela, p).toFloat(),
                                     botoes, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     alvo, alvo, agora, inicio, agora, 1, arrastou);
        };
        alvo->mouseDown (evento (de, false));
        if (de != ate)
            for (int k = 1; k <= 5; ++k)
                alvo->mouseDrag (evento (de + (ate - de) * k / 5, true));
        alvo->mouseUp (evento (ate, de != ate));
    }

    void clica (juce::Component& janela, juce::Point<int> p) { arrasta (janela, p, p); }

    // Só carregar ou só largar o rato (para as teclas que contam enquanto se seguram).
    void rato (juce::Component& janela, juce::Point<int> p, bool carregar)
    {
        auto* alvo = janela.getComponentAt (p);
        if (alvo == nullptr)
            return;
        auto fonte = juce::Desktop::getInstance().getMainMouseSource();
        const auto agora = juce::Time::getCurrentTime();
        const auto local = alvo->getLocalPoint (&janela, p).toFloat();
        const juce::MouseEvent e (fonte, local, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  alvo, alvo, agora, local, agora, 1, false);
        if (carregar)
            alvo->mouseDown (e);
        else
            alvo->mouseUp (e);
    }

    // As opções de um menu, como "100*:Nome" (o número da opção, * se está marcada, e o texto).
    juce::StringArray opcoes (const juce::PopupMenu& menu)
    {
        juce::StringArray lista;
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (const auto& item = it.getItem(); item.itemID != 0)
                lista.add (juce::String (item.itemID) + (item.isTicked ? "*" : "") + ":" + item.text);
        return lista;
    }

    // O número da opção cujo texto tem 'texto' (0 se não há).
    int opcao (const juce::PopupMenu& menu, const juce::String& texto)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (const auto& item = it.getItem(); item.itemID != 0 && item.text.contains (texto))
                return item.itemID;
        return 0;
    }

    bool marcada (const juce::PopupMenu& menu, const juce::String& texto)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (const auto& item = it.getItem(); item.itemID != 0 && item.text.contains (texto))
                return item.isTicked;
        return false;
    }

    struct Medida { float pico = 0.0f; double rms = 0.0; bool finito = true; };

    Medida mede (const juce::AudioBuffer<float>& b, int canal)
    {
        Medida m;
        double soma = 0.0;
        const auto* d = b.getReadPointer (canal);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            if (! std::isfinite (d[i])) m.finito = false;
            m.pico = juce::jmax (m.pico, std::abs (d[i]));
            soma += (double) d[i] * d[i];
        }
        m.rms = std::sqrt (soma / b.getNumSamples());
        return m;
    }

    void liga (BactoneProcessor& p, const char* id, float valorReal)
    {
        auto* param = p.params.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (valorReal));
    }

    // Corre 'segundos' de áudio; com nota=true, uma nota de 110 Hz (Lá grave) que decai.
    Medida corre (BactoneProcessor& p, double sr, int bloco, double segundos, bool nota, int canal)
    {
        const int total = (int) (sr * segundos);
        juce::AudioBuffer<float> tudo (2, total), buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            if (nota)
                for (int i = 0; i < n; ++i)
                {
                    const double t = (pos + i) / sr;
                    buf.setSample (0, i, (float) (0.25 * std::exp (-1.5 * t) * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t)));
                }
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                tudo.copyFrom (ch, pos, buf, ch, 0, n);
        }
        return mede (tudo, canal);
    }

    // Passa uma gravação mono pelo processador (já preparado) e devolve a saída estéreo.
    juce::AudioBuffer<float> processaDI (BactoneProcessor& p, const juce::AudioBuffer<float>& di, int bloco)
    {
        const int total = di.getNumSamples();
        juce::AudioBuffer<float> tudo (2, total), buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            buf.copyFrom (0, 0, di, 0, pos, n);
            midi.clear();
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                tudo.copyFrom (ch, pos, buf, ch, 0, n);
        }
        return tudo;
    }

    // Passa a guitarra sintética pelo processador (já preparado) e devolve a saída estéreo.
    juce::AudioBuffer<float> processaFrase (BactoneProcessor& p, double sr, int bloco)
    {
        return processaDI (p, sintetica::frase (sr), bloco);
    }

    // A mesma gravação noutra taxa de amostragem (interpolação sinc com janela).
    juce::AudioBuffer<float> reamostra (const juce::AudioBuffer<float>& origem, double deTaxa, double paraTaxa)
    {
        const double razao = deTaxa / paraTaxa;
        const int n = (int) (origem.getNumSamples() / razao);
        std::vector<float> entrada ((size_t) origem.getNumSamples() + 256, 0.0f);   // folga para o fim
        std::copy (origem.getReadPointer (0), origem.getReadPointer (0) + origem.getNumSamples(), entrada.begin());
        juce::AudioBuffer<float> saida (1, n);
        juce::WindowedSincInterpolator interpolador;
        interpolador.process (razao, entrada.data(), saida.getWritePointer (0), n);
        return saida;
    }

    bool gravaWav (const juce::File& destino, const juce::AudioBuffer<float>& b, double sr)
    {
        destino.deleteFile();
        juce::WavAudioFormat wav;
        auto stream = std::make_unique<juce::FileOutputStream> (destino);
        std::unique_ptr<juce::AudioFormatWriter> escritor (stream->openedOk()
            ? wav.createWriterFor (stream.get(), sr, (unsigned int) b.getNumChannels(), 24, {}, 0) : nullptr);
        if (escritor == nullptr)
            return false;
        stream.release();
        return escritor->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    // Um modelo NAM minúsculo (Linear, deixa o som igual) com metadados: o nome e o tipo de
    // equipamento ("amp", "amp_cab"...), como os que o treinador oficial grava. Vazio: não diz.
    // 'ganho': o modelo multiplica o som por ele (negativo: troca a polaridade).
    juce::File criaModeloNam (const juce::File& destino, const juce::String& nome, const juce::String& tipo,
                              const juce::String& marca = {}, double ganho = 1.0)
    {
        auto* meta = new juce::DynamicObject();
        if (nome.isNotEmpty())  meta->setProperty ("name", nome);
        if (tipo.isNotEmpty())  meta->setProperty ("gear_type", tipo);
        if (marca.isNotEmpty()) meta->setProperty ("gear_make", marca);
        meta->setProperty ("loudness", -18.0);
        auto* config = new juce::DynamicObject();
        config->setProperty ("receptive_field", 2);
        config->setProperty ("bias", false);
        auto* modelo = new juce::DynamicObject();
        modelo->setProperty ("version", "0.5.4");
        modelo->setProperty ("architecture", "Linear");
        modelo->setProperty ("sample_rate", 48000);
        modelo->setProperty ("config", juce::var (config));
        modelo->setProperty ("weights", juce::Array<juce::var> { ganho, 0.0 });
        modelo->setProperty ("metadata", juce::var (meta));
        destino.getParentDirectory().createDirectory();
        destino.replaceWithText (juce::JSON::toString (juce::var (modelo)));
        return destino;
    }

    // Sem amp interno, um canal sem modelo deixa passar a guitarra direta e não usa a IR. Para
    // testar a IR, o Gain e o equalizador, o canal leva este modelo: neutro (o som passa igual,
    // à mesma altura) e de um amp sem cabine (a IR aplica-se).
    juce::File modeloNeutro()
    {
        static const auto ficheiro = criaModeloNam (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                                        .getChildFile ("BactoneTeste modelos").getChildFile ("Neutro.nam"),
                                                    "Neutro", "amp");
        return ficheiro;
    }

    void poeModeloNeutro (BactoneProcessor& p, int canal)
    {
        juce::String erro;
        if (! p.loadNamModel (canal, modeloNeutro(), erro))
            std::printf ("      erro no modelo neutro: %s\n", erro.toRawUTF8());
    }

    // Aliasing: um seno puro de 'hz' passa pela cadeia; tudo o que sai fora dos harmónicos
    // (múltiplos de hz) é aliasing (ou ruído). Devolve essa energia relativa ao total, em dB.
    // largura: quantos bins à volta de cada harmónico não contam (a saia da janela).
    double aliasingDb (std::function<void (BactoneProcessor&)> configura, double sr, double hz, float amplitude = 0.3f, int largura = 8)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, 512);
        configura (p);
        p.prepareToPlay (sr, 512);

        constexpr int ordem = 15, n = 1 << ordem;
        const int aquecer = (int) sr;   // 1 s para os filtros e os envelopes assentarem
        juce::AudioBuffer<float> buf (2, 512);
        std::vector<float> saida;
        saida.reserve ((size_t) (aquecer + n + 512));
        juce::MidiBuffer midi;
        for (int pos = 0; (int) saida.size() < aquecer + n; pos += 512)
        {
            buf.clear();
            for (int i = 0; i < 512; ++i)
                buf.setSample (0, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (pos + i) / sr));
            p.processBlock (buf, midi);
            midi.clear();
            for (int i = 0; i < 512; ++i)
                saida.push_back (buf.getSample (0, i));
        }

        std::vector<float> dados ((size_t) n * 2, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float janela = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1));
            dados[(size_t) i] = saida[(size_t) (aquecer + i)] * janela;
        }
        juce::dsp::FFT fft (ordem);
        fft.performFrequencyOnlyForwardTransform (dados.data());

        const double binHz = sr / n;
        double total = 0.0, fora = 0.0;
        for (int k = (int) (20.0 / binHz); k < n / 2; ++k)
        {
            const double f = k * binHz, e = (double) dados[(size_t) k] * dados[(size_t) k];
            const double harmonico = std::round (f / hz) * hz;
            total += e;
            if (std::abs (f - harmonico) > largura * binHz)
                fora += e;
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-30, fora / juce::jmax (1.0e-30, total)));
    }

    // "Zipper": um seno de 220 Hz (-20 dBFS) passa enquanto um botão vai e vem (mexido em cada
    // bloco, como faz a interface ou uma automação; com mexer=false fica parado). Tudo o que é
    // linear não devia pôr nada acima de 3 kHz; os estalos de coeficientes que saltam põem. Devolve
    // essa energia em relação ao total, em dB.
    struct Mexe { juce::String nome; const char* id; float de, ate; std::vector<std::pair<const char*, float>> valores; bool nam = false; };
    double zipperDb (const Mexe& m, bool mexer)
    {
        const double taxa = 48000.0;
        constexpr int bloco = 256;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, taxa, bloco);
        for (auto& [id, v] : m.valores)
            liga (p, id, v);
        if (m.nam)
            poeModeloNeutro (p, 0);
        liga (p, m.id, m.de);
        p.prepareToPlay (taxa, bloco);
        constexpr int ordem = 16, n = 1 << ordem;
        const int aquecer = (int) taxa;
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        std::vector<float> saida;
        for (int pos = 0; (int) saida.size() < aquecer + n; pos += bloco)
        {
            if (mexer && pos >= aquecer - 4 * bloco)
            {
                double fase = std::fmod ((pos - aquecer) / taxa / 0.6, 1.0);   // vai e volta em 0,6 s
                if (fase < 0) fase += 1.0;
                fase = fase < 0.5 ? 2.0 * fase : 2.0 - 2.0 * fase;
                liga (p, m.id, m.de + (float) fase * (m.ate - m.de));
            }
            buf.clear();
            for (int i = 0; i < bloco; ++i)
                buf.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (pos + i) / taxa));
            p.processBlock (buf, midi);
            midi.clear();
            for (int i = 0; i < bloco; ++i)
                saida.push_back (buf.getSample (0, i));
        }
        std::vector<float> dados ((size_t) n * 2, 0.0f);
        for (int i = 0; i < n; ++i)
            dados[(size_t) i] = saida[(size_t) (aquecer + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
        juce::dsp::FFT fft (ordem);
        fft.performFrequencyOnlyForwardTransform (dados.data());
        double total = 0.0, alto = 0.0;
        for (int k = 1; k < n / 2; ++k)
        {
            const double f = k * taxa / n, en = (double) dados[(size_t) k] * dados[(size_t) k];
            total += en;
            if (f > 3000.0)
                alto += en;
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-30, alto / juce::jmax (1.0e-30, total)));
    }
}

// v0.61: o ruído com os modelos NAM, no processador: a tensão contínua do modelo sai, o piso do
// gate vai com o estado, o filtro de zumbido em Auto liga-se sozinho e o gate de um estado de antes
// passa ao de agora (só no programa).
static void testaRuidoNoProcessador (double sr, int bloco)
{
    const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
    auto valor = [] (BactoneProcessor& p, const char* id) { return p.params.getRawParameterValue (id)->load(); };
    {
        // Silêncio à entrada de um modelo de ganho alto, com o gate desligado: a saída do amp não
        // fica com tensão contínua (o modelo deixa -52 dBFS, medido).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "amp", 1.0f);
        liga (p, "gate_on", 0.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        const bool carregou = p.loadNamModel (1, exemplo, erro);
        juce::AudioBuffer<float> silencio (1, (int) (3.0 * sr));
        silencio.clear();
        const auto saida = processaDI (p, silencio, bloco);
        float pico = 0.0f;
        for (int i = saida.getNumSamples() / 2; i < saida.getNumSamples(); ++i)
            pico = juce::jmax (pico, std::abs (saida.getSample (0, i)));
        std::printf ("      Modelo NAM com silêncio à entrada e o gate desligado: pico à saída %.3g (%.1f dBFS)\n", (double) pico,
                     (double) juce::Decibels::gainToDecibels (pico, -200.0f));
        verifica (carregou && pico < 1.0e-5f, "ruído (v0.61): a tensão contínua que o modelo NAM deixa à saída não passa (abaixo de -100 dBFS)");
    }
    {
        // O piso que o gate aprendeu vai com o estado e outro processador parte dele.
        BactoneProcessor a, b;
        a.setPlayConfigDetails (1, 2, sr, bloco);
        b.setPlayConfigDetails (1, 2, sr, bloco);
        a.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> ruido (1, (int) (3.0 * sr));
        juce::Random r (3);
        for (int i = 0; i < ruido.getNumSamples(); ++i)
            ruido.setSample (0, i, 0.001f * (r.nextFloat() + r.nextFloat() + r.nextFloat() + r.nextFloat() - 2.0f));
        processaDI (a, ruido, bloco);
        const float aprendido = a.gateNoiseFloorDb();
        juce::MemoryBlock estado;
        a.getStateInformation (estado);
        b.setStateInformation (estado.getData(), (int) estado.getSize());
        b.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> umBloco (1, bloco);
        umBloco.clear();
        processaDI (b, umBloco, bloco);
        std::printf ("      Piso de ruído guardado com o estado: aprendido %.1f dBFS, o outro processador parte de %.1f dBFS\n", aprendido, b.gateNoiseFloorDb());
        verifica (std::isfinite (aprendido) && std::abs (b.gateNoiseFloorDb() - aprendido) < 0.01f
                      && ! b.params.state.hasProperty (BactoneProcessor::propriedadePiso),
                  "ruído (v0.61): o piso de ruído que o gate aprendeu vai com o estado (e não fica nos presets)");
    }
    {
        // O filtro de zumbido vem em Auto e liga-se sozinho com o zumbido da corrente (60 Hz aqui).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> zumbido (1, (int) (5.0 * sr));
        juce::Random r (4);
        for (int i = 0; i < zumbido.getNumSamples(); ++i)
        {
            const double t = (double) i / sr;
            double v = 0.0;
            for (int k = 1; k <= 7; k += 2)
                v += std::sin (juce::MathConstants<double>::twoPi * 60.0 * k * t + k) / k;
            zumbido.setSample (0, i, (float) (0.002 * v) + 0.0001f * (r.nextFloat() * 2.0f - 1.0f));
        }
        const bool antes = p.humAutoHz() == 0;
        const auto saida = processaDI (p, zumbido, bloco);
        // Sem o filtro (desligado à mão), para comparar o que chega ao fim da cadeia com o gate desligado.
        std::printf ("      Filtro de zumbido em Auto com 5 s de zumbido de 60 Hz: reconheceu %d Hz\n", p.humAutoHz());
        verifica ((int) valor (p, "hum") == 3 && antes && p.humAutoHz() == 60, "ruído (v0.61): o filtro de zumbido vem em Auto e liga-se sozinho à corrente certa");
        juce::ignoreUnused (saida);
    }
    {
        // O gate de um estado de antes: no programa passa ao de agora; num anfitrião fica como estava.
        BactoneProcessor p;
        auto deAntes = [&p] (float limiar)
        {
            auto tree = p.params.copyState();
            tree.removeProperty (BactoneProcessor::marcaGate061, nullptr);
            auto poe = [&tree] (const char* id, float v) { tree.getChildWithProperty ("id", id).setProperty ("value", v, nullptr); };
            poe ("gate_range", -40.0f);
            poe ("gate_ratio", 8.0f);
            poe ("gate_auto", 0.0f);
            poe ("gate_thresh", limiar);
            poe ("hum", 0.0f);
            return tree;
        };
        auto le = [] (const juce::ValueTree& tree, const char* id) { return (float) (double) tree.getChildWithProperty ("id", id).getProperty ("value"); };
        auto noPrograma = deAntes (-60.0f), comLimiar = deAntes (-45.0f), noAnfitriao = deAntes (-60.0f);
        PresetManager::gateDaV061 (noPrograma, true);
        PresetManager::gateDaV061 (comLimiar, true);
        PresetManager::gateDaV061 (noAnfitriao, false);
        auto outraVez = noAnfitriao.createCopy();
        PresetManager::gateDaV061 (outraVez, true);   // já tem a marca: não mexe
        verifica (le (noPrograma, "gate_range") == -70.0f && le (noPrograma, "gate_ratio") == 12.0f && le (noPrograma, "gate_auto") == 1.0f
                      && le (noPrograma, "hum") == 3.0f,
                  "ruído (v0.61): no programa, o gate de um estado de antes passa ao de agora (-70 dB, razão 12, limiar automático, zumbido em Auto)");
        verifica (le (comLimiar, "gate_auto") == 0.0f && le (comLimiar, "gate_range") == -70.0f,
                  "ruído (v0.61): quem acertou o limiar à mão fica sem o limiar automático, como estava");
        verifica (le (noAnfitriao, "gate_range") == -40.0f && le (noAnfitriao, "gate_auto") == 0.0f && le (outraVez, "gate_range") == -40.0f
                      && noAnfitriao.hasProperty (BactoneProcessor::marcaGate061) && p.params.state.hasProperty (BactoneProcessor::marcaGate061),
                  "ruído (v0.61): num anfitrião o estado de antes fica como estava, e a mudança faz-se só uma vez");
    }
}

// v0.31: o limiar automático do gate (fx::NoiseGate com 'automatico'). Ruído de placa a vários
// níveis, uma nota a morrer, tocar sem parar e uma placa que muda a meio.
static void testaGateAuto (double sr, int bloco)
{
    // Ruído de placa: branco (quase gaussiano) a 'nivelDb' dBFS RMS e zumbido de 50 Hz (com o 2.º e o 3.º harmónicos).
    auto ruidoPlaca = [sr] (float nivelDb, double segundos, int semente)
    {
        juce::Random r (semente);
        const float a = juce::Decibels::decibelsToGain (nivelDb) * 0.8660254f;   // 4 uniformes somadas: RMS 1
        std::vector<float> x ((size_t) (segundos * sr));
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            float v = 0.0f;
            for (int k = 0; k < 4; ++k)
                v += r.nextFloat() * 2.0f - 1.0f;
            const double zumbido = std::sqrt (2.0) * (0.7079 * std::sin (juce::MathConstants<double>::twoPi * 50.0 * t)
                                                     + 0.3548 * std::sin (juce::MathConstants<double>::twoPi * 100.0 * t + 1.0)
                                                     + 0.2512 * std::sin (juce::MathConstants<double>::twoPi * 150.0 * t + 2.0));
            x[i] = a * v + juce::Decibels::decibelsToGain (nivelDb) * (float) zumbido;
        }
        return x;
    };
    // Os ganhos do gate a uma entrada (a guitarra limpa), e o piso e o limiar efetivo no fim de cada bloco.
    struct Corrida { std::vector<float> ganhos, piso, limiar; };
    auto corre = [sr, bloco] (const std::vector<float>& x, const fx::NoiseGate::Ajustes& a)
    {
        fx::NoiseGate g;
        g.prepare (sr, bloco);
        Corrida c;
        c.ganhos.resize (x.size());
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
        {
            const int m = (int) juce::jmin ((size_t) bloco, x.size() - pos);
            g.detect (x.data() + pos, m, a);
            for (int i = 0; i < m; ++i)
                c.ganhos[pos + (size_t) i] = g.gainAt (i);
            c.piso.push_back (g.noiseFloorDb());
            c.limiar.push_back (g.effectiveThresholdDb());
        }
        return c;
    };
    // A atenuação (dB) do ruído em janelas de 250 ms: RMS de x * ganho menos RMS de x.
    auto atenuacoes = [sr] (const std::vector<float>& x, const std::vector<float>& gs)
    {
        const size_t w = (size_t) (0.25 * sr);
        std::vector<double> at;
        for (size_t de = 0; de + w <= x.size(); de += w)
        {
            double a = 0.0, b = 0.0;
            for (size_t i = de; i < de + w; ++i)
            {
                a += (double) x[i] * x[i];
                b += (double) x[i] * gs[i] * x[i] * gs[i];
            }
            at.push_back (10.0 * std::log10 ((b + 1.0e-30) / (a + 1.0e-30)));
        }
        return at;
    };
    // Desde quando (s, a contar de 'de') todas as janelas ficam no fundo do range (3 dB de folga).
    auto chegaAoFundo = [] (const std::vector<double>& at, double de, double rangeDb)
    {
        double t = -1.0;
        for (size_t j = 0; j < at.size(); ++j)
        {
            const double inicio = (double) j * 0.25;
            if (inicio < de)
                continue;
            if (at[j] > rangeDb + 3.0)
                t = -1.0;
            else if (t < 0.0)
                t = inicio - de;
        }
        return t;
    };
    auto mediaDe = [] (const std::vector<double>& at, size_t de)
    {
        double s = 0.0;
        for (size_t j = de; j < at.size(); ++j)
            s += std::pow (10.0, at[j] / 10.0);
        return 10.0 * std::log10 (s / (double) (at.size() - de));
    };
    float piorSalto = 0.0f;
    auto saltos = [&piorSalto] (const std::vector<float>& gs)
    {
        for (size_t i = 1; i < gs.size(); ++i)
            piorSalto = juce::jmax (piorSalto, std::abs (gs[i] - gs[i - 1]));
    };

    fx::NoiseGate::Ajustes fixo;            // o de origem: limiar -60, sem Auto
    fx::NoiseGate::Ajustes automatico;      // o mesmo, com o Auto
    automatico.automatico = true;
    const float range = fixo.rangeDb;

    // 1. Ruído de placa a -70, -55 e -45 dBFS, 10 s sem tocar.
    bool fundoAuto = true, fixoAberto = true;
    juce::String linha;
    for (const float nivel : { -70.0f, -55.0f, -45.0f })
    {
        const auto x = ruidoPlaca (nivel, 10.0, 31 + (int) nivel);
        const auto ca = corre (x, automatico), cf = corre (x, fixo);
        saltos (ca.ganhos);
        const auto aa = atenuacoes (x, ca.ganhos), af = atenuacoes (x, cf.ganhos);
        const double t = chegaAoFundo (aa, 0.0, range);
        const double fixoFim = mediaDe (af, af.size() / 2), autoFim = mediaDe (aa, aa.size() / 2);
        const auto medido = fx::NoiseGate::analisa (x.data(), (int) (2.0 * sr), sr);
        linha << juce::String (nivel, 0) << " dBFS: piso " << juce::String (ca.piso.back(), 1) << " (medido à mão "
              << juce::String (medido.ruidoDb, 1) << "), abre a " << juce::String (ca.limiar.back(), 1) << "; Auto no fundo em "
              << juce::String (t, 2) << " s (" << juce::String (autoFim, 1) << " dB); fixo -60: " << juce::String (fixoFim, 1) << " dB | ";
        fundoAuto = fundoAuto && t >= 0.0 && t <= 3.0 && autoFim < range + 2.0;
        if (nivel > -60.0f)
            fixoAberto = fixoAberto && fixoFim > -6.0;
    }
    std::printf ("      Gate Auto, ruído de placa sem tocar (10 s): %s\n", linha.toRawUTF8());
    verifica (fundoAuto, "gate Auto: com ruído de placa a -70, -55 e -45 dBFS chega ao fundo do range em 3 s ou menos");
    verifica (fixoAberto, "gate Auto: com o limiar fixo de -60, a -55 e a -45 dBFS o gate fica aberto (por isso o Auto)");

    // 2. Uma nota longa a morrer (12 dB/s, de -14 dBFS de pico) depois de 6 s de ruído: com o Auto
    //    não acaba mais cedo do que com o limiar medido à mão (2 s de ruído no «Medir o ruído»).
    //    «Medir o ruído» acha o zumbido e liga o filtro de zumbido: os dois ouvem a guitarra com ele.
    bool naoCorta = true;
    linha = {};
    for (const float nivel : { -70.0f, -55.0f, -45.0f })
    {
        const double inicio = 6.0, segundos = 16.0;
        const auto ruido = ruidoPlaca (nivel, segundos, 77 + (int) nivel);
        std::vector<float> nota (ruido.size(), 0.0f);
        for (size_t i = (size_t) (inicio * sr); i < nota.size(); ++i)
        {
            const double t = (double) i / sr - inicio;
            const double env = std::pow (10.0, (-14.0 - 12.0 * t) / 20.0);
            double v = 0.0;
            for (int h = 1; h <= 4; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * 196.0 * h * t + h) / (h * 1.9);
            nota[i] = (float) (env * v);
        }
        std::vector<float> entrada (ruido.size());
        for (size_t i = 0; i < entrada.size(); ++i)
            entrada[i] = ruido[i] + nota[i];
        const auto medidaMao = fx::NoiseGate::analisa (ruido.data(), (int) (2.0 * sr), sr);
        {
            fx::HumFilter filtro;
            filtro.prepare (sr);
            for (size_t pos = 0; pos < entrada.size(); pos += (size_t) bloco)
                filtro.process (entrada.data() + pos, (int) juce::jmin ((size_t) bloco, entrada.size() - pos), medidaMao.zumbidoHz);
        }
        fx::NoiseGate::Ajustes mao = fixo;
        mao.limiarDb = fx::NoiseGate::suggestedThreshold (medidaMao.ruidoDb);
        const auto ca = corre (entrada, automatico), cm = corre (entrada, mao);
        saltos (ca.ganhos);
        // Até quando se ouve a nota (à saída, em janelas de 10 ms, acima do ruído sem gate).
        auto fim = [&] (const std::vector<float>& gs)
        {
            const size_t w = (size_t) (0.01 * sr);
            double f = 0.0;
            for (size_t de = (size_t) (inicio * sr); de + w <= nota.size(); de += w)
            {
                double s = 0.0;
                for (size_t i = de; i < de + w; ++i)
                    s += (double) nota[i] * gs[i] * nota[i] * gs[i];
                if (10.0 * std::log10 (s / (double) w + 1.0e-30) >= nivel)
                    f = (double) (de + w) / sr - inicio;
            }
            return f;
        };
        std::vector<float> um (nota.size(), 1.0f);
        const double fSem = fim (um), fAuto = fim (ca.ganhos), fMao = fim (cm.ganhos);
        const size_t blocoNota = (size_t) (inicio * sr) / (size_t) bloco;
        linha << juce::String (nivel, 0) << " dBFS: sem gate " << juce::String (fSem, 2) << " s, Auto " << juce::String (fAuto, 2)
              << " s (abre a " << juce::String (ca.limiar[blocoNota], 1) << "), à mão " << juce::String (fMao, 2) << " s (abre a "
              << juce::String (mao.limiarDb, 1) << ") | ";
        naoCorta = naoCorta && fAuto >= fMao - 0.015;
    }
    std::printf ("      Gate Auto, nota a morrer a 12 dB/s sobre o ruído: %s\n", linha.toRawUTF8());
    verifica (naoCorta, "gate Auto: uma nota longa a morrer não acaba mais cedo do que com o limiar medido à mão");

    // 3. Tocar sem parar 30 s (um riff de colcheias a 132 bpm: palm mutes, power chords, notas
    //    soltas; e, à parte, tremolo picking numa nota só, sempre ao mesmo nível) sobre ruído a
    //    -70 dBFS, depois de 5 s só de ruído: o piso não sobe para o nível da guitarra.
    {
        auto riff = [&] (bool tremolo)
        {
            const double antes = 5.0, tocar = 30.0;
            auto x = ruidoPlaca (-70.0f, antes + tocar + 1.0, 5);
            const double passo = tremolo ? 60.0 / 132.0 / 4.0 : 60.0 / 132.0 / 2.0;
            juce::Random r (9);
            std::vector<std::pair<double, double>> soando;   // (fase, frequência) não interessa: soma por golpe
            for (int k = 0; (double) k * passo < tocar; ++k)
            {
                const size_t de = (size_t) ((antes + k * passo) * sr);
                // O golpe: tipo, notas, nível, quanto dura a soar e como acaba.
                double f1 = 82.41, f2 = 0.0, nivelDb = -16.0, decai = 8.0, abafa = 0.0;
                if (tremolo)
                {
                    f1 = 146.8;
                    nivelDb = -30.0 + (r.nextFloat() - 0.5f) * 2.0;
                    decai = 6.0;
                }
                else
                {
                    const int tipo = (k % 8 < 4) ? 0 : (k % 8 < 6 ? 1 : 2);
                    if (tipo == 0) { abafa = 0.05; nivelDb = -18.0; }                                    // palm mute
                    else if (tipo == 1) { f1 = 110.0; f2 = 164.8; nivelDb = -12.0; decai = 6.0; }       // power chord
                    else { f1 = 196.0 * std::pow (2.0, (k % 5) / 12.0); nivelDb = -15.0; decai = 10.0; } // nota solta
                    nivelDb += (r.nextFloat() - 0.5f) * 4.0;
                }
                const size_t ate = juce::jmin (x.size(), de + (size_t) (passo * sr));
                for (size_t i = de; i < ate; ++i)
                {
                    const double t = (double) (i - de) / sr;
                    double env = std::pow (10.0, (nivelDb - decai * t) / 20.0) * juce::jmin (1.0, t / 0.002);
                    if (abafa > 0.0 && t > abafa)
                        env *= std::exp (-(t - abafa) / 0.006);
                    double v = 0.0;
                    for (int h = 1; h <= 4; ++h)
                    {
                        v += std::sin (juce::MathConstants<double>::twoPi * f1 * h * t + h) / (h * 1.9);
                        if (f2 > 0.0)
                            v += std::sin (juce::MathConstants<double>::twoPi * f2 * h * t + 2 * h) / (h * 1.9);
                    }
                    x[i] += (float) (env * v);
                }
            }
            const auto c = corre (x, automatico);
            saltos (c.ganhos);
            const size_t blocoAntes = (size_t) (antes * sr) / (size_t) bloco - 1;
            float maxDurante = -200.0f;
            for (size_t b = blocoAntes + 1; b < c.piso.size() && (double) b * bloco / sr < antes + tocar; ++b)
                if (std::isfinite (c.piso[b]))
                    maxDurante = juce::jmax (maxDurante, c.piso[b]);
            return std::pair<float, float> { c.piso[blocoAntes], maxDurante };
        };
        const auto [antesR, duranteR] = riff (false);
        const auto [antesT, duranteT] = riff (true);
        std::printf ("      Gate Auto, 30 s a tocar sem parar sobre ruído a -70 dBFS: piso antes %.1f, o mais alto durante o riff %.1f;"
                     " tremolo a -30 dBFS: antes %.1f, durante %.1f\n", antesR, duranteR, antesT, duranteT);
        verifica (duranteR < antesR + 3.0f && duranteT < antesT + 3.0f,
                  "gate Auto: a tocar sem parar 30 s, o piso de ruído não sobe para o nível da guitarra");
    }

    // 3b. Sons afinados e parados não passam por ruído: um seno agudo (4567 Hz, -10 dBFS) e um
    //     acorde preso a -30 dBFS, 5 s cada, sem ruído por baixo: o seguidor não fica com piso.
    {
        auto parado = [&] (bool agudo)
        {
            std::vector<float> x ((size_t) (5.0 * sr));
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double t = (double) i / sr;
                if (agudo)
                    x[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 4567.0 * t);
                else
                    for (const double f : { 110.0, 164.8, 220.0 })
                        for (int h = 1; h <= 6; ++h)
                            x[i] += 0.03f * (float) (std::sin (juce::MathConstants<double>::twoPi * f * h * t + h) / (h * 1.9));
            }
            return corre (x, automatico).piso.back();
        };
        const float pAgudo = parado (true), pAcorde = parado (false);
        std::printf ("      Gate Auto, sons parados sem ruído: seno de 4567 Hz -> piso %.1f; acorde preso -> piso %.1f (NaN = não aprendeu)\n", pAgudo, pAcorde);
        verifica (std::isnan (pAgudo) && std::isnan (pAcorde), "gate Auto: um seno agudo ou um acorde preso não passam por ruído");
    }

    // 4. A placa muda a meio: ruído de -70 para -50 dBFS aos 8 s.
    {
        auto x = ruidoPlaca (-70.0f, 18.0, 41);
        const auto alto = ruidoPlaca (-50.0f, 10.0, 43);
        std::copy (alto.begin(), alto.end(), x.begin() + (ptrdiff_t) (8.0 * sr));
        const auto c = corre (x, automatico);
        saltos (c.ganhos);
        const auto at = atenuacoes (x, c.ganhos);
        const double t = chegaAoFundo (at, 8.0, range);
        std::printf ("      Gate Auto, a placa muda de -70 para -50 dBFS: piso %.1f -> %.1f, no fundo do range %.2f s depois\n",
                     c.piso[(size_t) (7.9 * sr) / (size_t) bloco], c.piso.back(), t);
        verifica (t >= 0.0 && t <= 5.0, "gate Auto: a placa muda de -70 para -50 dBFS e adapta-se em 5 s ou menos");
    }

    // 5. «Medir o ruído» semeia o piso; e sem estalos (o ganho em rampa).
    {
        fx::NoiseGate g;
        g.prepare (sr, bloco);
        const auto x = ruidoPlaca (-60.0f, 2.5, 3);
        g.learn (2.0);
        for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco)
            g.record (x.data() + pos, bloco);
        const auto m = g.takeLearned();
        std::vector<float> zero ((size_t) bloco, 0.0f);
        g.detect (zero.data(), bloco, automatico);   // um bloco basta: o piso vem da medida
        std::printf ("      Gate Auto: medido %.1f dBFS -> piso %.1f, abre a %.1f; maior salto do ganho %.4f por amostra\n",
                     m ? m->ruidoDb : 0.0f, g.noiseFloorDb(), g.effectiveThresholdDb(), piorSalto);
        verifica (m.has_value() && std::abs (g.noiseFloorDb() - m->ruidoDb) < 0.01f
                      && std::abs (g.effectiveThresholdDb() - fx::NoiseGate::suggestedThreshold (m->ruidoDb)) < 0.01f,
                  "gate Auto: «Medir o ruído» semeia o piso e o limiar efetivo");
        verifica (piorSalto < 0.12f, "gate Auto: sem estalos (o ganho muda em rampa, também quando o limiar se mexe)");
    }

    // 6. v0.61: o zumbido da corrente (bobinas simples) também é piso. Zumbido de 50, 60 e 49,9 Hz
    //    (harmónicos ímpares até ao 19.º e pares mais fracos; pico a -50 dBFS) 22 dB acima do chiado
    //    (-72 dBFS), 10 s sem tocar: o gate chega ao fundo do range e diz que corrente é.
    auto zumbidoDe = [sr] (double f0, float picoDb, float chiadoDb, double segundos, int semente)
    {
        std::vector<float> x ((size_t) (segundos * sr));
        std::vector<double> z (x.size());
        double maior = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            double v = 0.0;
            for (int k = 1; k < 20; k += 2)
                v += std::sin (juce::MathConstants<double>::twoPi * f0 * k * t + 0.7 * k) / k;
            for (int k = 2; k < 9; k += 2)
                v += 0.5 * std::sin (juce::MathConstants<double>::twoPi * f0 * k * t) / k;
            z[i] = v;
            maior = juce::jmax (maior, std::abs (v));
        }
        juce::Random r (semente);
        const float a = juce::Decibels::decibelsToGain (chiadoDb) * 0.8660254f;
        const double escala = juce::Decibels::decibelsToGain ((double) picoDb) / maior;
        for (size_t i = 0; i < x.size(); ++i)
        {
            float v = 0.0f;
            for (int k = 0; k < 4; ++k)
                v += r.nextFloat() * 2.0f - 1.0f;
            x[i] = a * v + (float) (escala * z[i]);
        }
        return x;
    };
    // Como o 'corre', mas devolve também a corrente que o gate reconheceu no fim.
    auto correComZumbido = [sr, bloco] (const std::vector<float>& x, const fx::NoiseGate::Ajustes& a, float semente = std::numeric_limits<float>::quiet_NaN())
    {
        fx::NoiseGate g;
        g.prepare (sr, bloco);
        if (std::isfinite (semente))
            g.seedFloor (semente);
        std::vector<float> ganhos (x.size());
        float pisoMaior = -200.0f;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
        {
            const int m = (int) juce::jmin ((size_t) bloco, x.size() - pos);
            g.detect (x.data() + pos, m, a);
            for (int i = 0; i < m; ++i)
                ganhos[pos + (size_t) i] = g.gainAt (i);
            if (std::isfinite (g.noiseFloorDb()))
                pisoMaior = juce::jmax (pisoMaior, g.noiseFloorDb());
        }
        struct Fim { std::vector<float> ganhos; int hz; float piso, pisoMaior; };
        return Fim { ganhos, g.humHz(), g.noiseFloorDb(), pisoMaior };
    };
    {
        bool fecha = true, corrente = true;
        juce::String linha;
        for (const double f0 : { 50.0, 60.0, 49.9 })
        {
            const auto x = zumbidoDe (f0, -50.0f, -72.0f, 10.0, 71);
            const auto c = correComZumbido (x, automatico);
            saltos (c.ganhos);
            const auto at = atenuacoes (x, c.ganhos);
            const double t = chegaAoFundo (at, 0.0, range);
            const int esperada = f0 > 55.0 ? 60 : 50;
            linha << juce::String (f0, 1) << " Hz: piso " << juce::String (c.piso, 1) << ", no fundo em " << juce::String (t, 2)
                  << " s (" << juce::String (mediaDe (at, at.size() / 2), 1) << " dB), corrente " << c.hz << " | ";
            fecha = fecha && t >= 0.0 && t <= 3.0 && mediaDe (at, at.size() / 2) < range + 2.0;
            corrente = corrente && c.hz == esperada;
        }
        std::printf ("      Gate Auto, zumbido da corrente a -50 dBFS de pico sobre chiado a -72 dBFS (10 s): %s\n", linha.toRawUTF8());
        verifica (fecha, "gate Auto (v0.61): com zumbido da corrente (50, 60 e 49,9 Hz) bem acima do chiado chega ao fundo do range em 3 s ou menos");
        verifica (corrente, "gate Auto (v0.61): diz que corrente é (50 ou 60 Hz), para o filtro de zumbido em Auto");

        // Só chiado (sem zumbido): não vê corrente nenhuma.
        std::vector<float> branco ((size_t) (6.0 * sr));
        juce::Random r (5);
        for (auto& v : branco)
            v = 0.001f * (r.nextFloat() + r.nextFloat() + r.nextFloat() + r.nextFloat() - 2.0f);
        verifica (correComZumbido (branco, automatico).hz == 0 && correComZumbido (ruidoPlaca (-60.0f, 6.0, 8), automatico).hz == 0,
                  "gate Auto (v0.61): só com chiado (ou com o zumbido ao nível dele) não vê zumbido da corrente");
    }

    // 6b. Notas perto dos harmónicos da corrente não passam por zumbido: Sol2 (98 Hz), Si3 (246,9 Hz)
    //     e Si2 (123,5 Hz, ao pé dos 120), de -30 dBFS a morrer 3 dB/s durante 6 s, sobre chiado a
    //     -75 dBFS, depois de 4 s só de chiado: o piso não sobe com a nota.
    {
        bool bem = true;
        juce::String linha;
        for (const double f : { 98.0, 246.94, 123.47 })
        {
            const double antes = 4.0, dura = 6.0;
            std::vector<float> x ((size_t) ((antes + dura) * sr));
            juce::Random r (17);
            const float a = juce::Decibels::decibelsToGain (-75.0f) * 0.8660254f;
            for (size_t i = 0; i < x.size(); ++i)
            {
                float v = 0.0f;
                for (int k = 0; k < 4; ++k)
                    v += r.nextFloat() * 2.0f - 1.0f;
                x[i] = a * v;
                const double t = (double) i / sr - antes;
                if (t >= 0.0)
                {
                    const double env = std::pow (10.0, (-30.0 - 3.0 * t) / 20.0) * juce::jmin (1.0, t / 0.002);
                    for (int h = 1; h <= 4; ++h)
                        x[i] += (float) (env * std::sin (juce::MathConstants<double>::twoPi * f * h * t + h) / (h * 1.9));
                }
            }
            std::vector<float> soChiado (x.begin(), x.begin() + (ptrdiff_t) (antes * sr));
            const float pisoAntes = correComZumbido (soChiado, automatico).piso;
            const auto c = correComZumbido (x, automatico);
            linha << juce::String (f, 1) << " Hz: piso antes " << juce::String (pisoAntes, 1) << ", o mais alto " << juce::String (c.pisoMaior, 1)
                  << ", corrente " << c.hz << " | ";
            bem = bem && c.pisoMaior < pisoAntes + 3.0f && c.hz == 0;
        }
        std::printf ("      Gate Auto, notas ao pé dos harmónicos da corrente (a morrer 3 dB/s): %s\n", linha.toRawUTF8());
        verifica (bem, "gate Auto (v0.61): uma nota ao pé de um harmónico da corrente (Sol2, Si3, Si2) não passa por zumbido nem sobe o piso");
    }

    // 6c. Fecha mais cedo ao arrancar (a 1.ª vez basta meio segundo parado), e logo se parte do piso
    //     que já sabia (guardado com o estado).
    {
        const auto x = ruidoPlaca (-70.0f, 3.0, 23);
        const auto at = atenuacoes (x, correComZumbido (x, automatico).ganhos);
        const auto semente = atenuacoes (x, correComZumbido (x, automatico, -62.0f).ganhos);
        std::printf ("      Gate Auto ao arrancar (ruído a -70 dBFS): de 1,0 a 1,25 s tira %.1f dB; com o piso guardado, de 0,25 a 0,5 s tira %.1f dB\n", -at[4], -semente[1]);
        verifica (at[4] < -20.0, "gate Auto (v0.61): ao arrancar aprende o piso em meio segundo (ao fim de 1 s já tira mais de 20 dB)");
        verifica (semente[1] < -8.0 && semente[2] < -22.0, "gate Auto (v0.61): com o piso guardado da última vez fecha logo ao arrancar");
    }

   #if TONEDRAW_CONTA_RESERVAS
    {
        fx::NoiseGate g;
        g.prepare (sr, bloco);
        const auto x = ruidoPlaca (-50.0f, 3.0, 13);
        std::vector<float> y (x);
        reservasFeitas = 0;
        contaReservas = true;
        for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco)
        {
            g.detect (x.data() + pos, bloco, automatico);
            g.apply (y.data() + pos, bloco);
        }
        contaReservas = false;
        verifica (reservasFeitas == 0, "gate Auto: o seguidor do piso não reserva memória na thread de áudio");
    }
   #endif

    // 6. Estados: um novo vem com o Auto; um de antes (sem gate_auto) fica sem ele, para soar igual.
    {
        BactoneProcessor p;
        const bool deOrigem = p.params.getRawParameterValue ("gate_auto")->load() > 0.5f;
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
        bool tirou = false;
        if (xml != nullptr)
            for (auto* filho : xml->getChildIterator())
                if (filho->getStringAttribute ("id") == "gate_auto")
                {
                    xml->removeChildElement (filho, true);
                    tirou = true;
                    break;
                }
        juce::MemoryBlock antigo;
        if (xml != nullptr)
            juce::AudioProcessor::copyXmlToBinary (*xml, antigo);
        BactoneProcessor q;
        q.setStateInformation (antigo.getData(), (int) antigo.getSize());
        const bool antigoLigado = q.params.getRawParameterValue ("gate_auto")->load() > 0.5f;
        BactoneProcessor r;
        r.setStateInformation (estado.getData(), (int) estado.getSize());
        const bool novoLigado = r.params.getRawParameterValue ("gate_auto")->load() > 0.5f;
        verifica (deOrigem && tirou && ! antigoLigado && novoLigado,
                  "gate Auto: ligado nos estados novos; um estado de antes (sem ele) fica desligado, para soar igual");
    }
}

// --- v0.34: a precisão do afinador e as afinações ---

// A frequência verdadeira de uma nota num sinal: o máximo do espectro contínuo (DTFT com janela
// de Hann) à volta de 'perto', procurado por secção de ouro. Para a guitarra sintética, cuja
// nota não é exatamente a pedida (o filtro da corda junta um pouco de atraso).
static double frequenciaVerdadeira (const std::vector<float>& x, size_t inicio, size_t n, double sr, double perto)
{
    auto potencia = [&] (double hz)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr;
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double jan = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) (n - 1));
            const double v = jan * x[inicio + i];
            re += v * std::cos (w * (double) i);
            im -= v * std::sin (w * (double) i);
        }
        return re * re + im * im;
    };
    double a = perto * std::pow (2.0, -40.0 / 1200.0), b = perto * std::pow (2.0, 40.0 / 1200.0);
    // Uma volta grossa e depois a secção de ouro à volta do melhor.
    double melhor = a, pMelhor = -1.0;
    for (int k = 0; k <= 80; ++k)
    {
        const double f = a + (b - a) * k / 80.0;
        const double pw = potencia (f);
        if (pw > pMelhor) { pMelhor = pw; melhor = f; }
    }
    a = melhor - (b - a) / 80.0;
    b = melhor + (b - a) / 80.0;
    const double ouro = 0.6180339887498949;
    double c = b - ouro * (b - a), d = a + ouro * (b - a), pc = potencia (c), pd = potencia (d);
    for (int k = 0; k < 60; ++k)
    {
        if (pc > pd) { b = d; d = c; pd = pc; c = b - ouro * (b - a); pc = potencia (c); }
        else         { a = c; c = d; pc = pd; d = a + ouro * (b - a); pd = potencia (d); }
    }
    return 0.5 * (a + b);
}

static void testaAfinador (double sr0)
{
    const double referencia = 440.0;
    auto hzDe = [] (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); };

    // Uma nota com harmónicos (amplitude 1/h^inclinacao, fases ao acaso, os agudos a morrer mais
    // depressa) e um pouco de ruído. 'fundamental' baixa a 1.ª (captador perto da ponte).
    auto nota = [] (double sr, double hz, double segundos, int harmonicos, float fundamental, float ruido, int semente)
    {
        std::vector<float> x ((size_t) (sr * segundos), 0.0f);
        juce::Random rng (semente);
        for (int h = 1; h <= harmonicos && h * hz < 0.45 * sr; ++h)
        {
            const double fase = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const double amp = (h == 1 ? fundamental : 1.0f) / (double) h;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double t = (double) i / sr;
                x[i] += (float) (amp * std::exp (-t * (0.8 + 0.4 * h)) * std::sin (juce::MathConstants<double>::twoPi * hz * h * t + fase));
            }
        }
        float pico = 1.0e-9f;
        for (float v : x) pico = juce::jmax (pico, std::abs (v));
        for (auto& v : x) v = v * 0.3f / pico + ruido * (rng.nextFloat() * 2.0f - 1.0f);
        return x;
    };

    // O afinador a ouvir 'x' até 'ate' segundos (a leitura vê os últimos 100 ms).
    auto le = [] (double sr, const std::vector<float>& x, double ate, int afinacao)
    {
        tuner::PitchTracker t;
        t.prepare (sr);
        const int n = juce::jmin ((int) x.size(), (int) (ate * sr));
        for (int pos = 0; pos < n; pos += 256)
            t.push (x.data() + pos, juce::jmin (256, n - pos));
        return t.analyse (440.0f, afinacao);
    };
    auto centsEntre = [] (double hz, double alvo) { return 1200.0 * std::log2 (hz / alvo); };

    // 1. Senos e notas com harmónicos, do Si grave do baixo de 5 cordas ao Dó da 20.ª casa da
    // 1.ª corda, desafinadas ao acaso, a 44,1, 48 e 96 kHz. Objetivo: a menos de 0,5 cents.
    {
        const double notas[] = { 23, 28, 33, 36, 40, 45, 50, 55, 59, 64, 69, 76, 84 };
        double piorSeno = 0.0, piorHarm = 0.0, piorFraca = 0.0;
        bool todasLidas = true;
        juce::Random rng (2026);
        for (const double taxa : { 44100.0, sr0, 96000.0 })
            for (const double n : notas)
            {
                const double desvio = rng.nextDouble() * 40.0 - 20.0;
                const double hz = hzDe (n) * std::pow (2.0, desvio / 1200.0);
                const auto rs = le (taxa, nota (taxa, hz, 0.6, 1, 1.0f, 0.0f, (int) n), 0.5, 0);
                const auto rh = le (taxa, nota (taxa, hz, 0.6, 12, 1.0f, 0.002f, (int) n + 7), 0.5, 0);
                const auto rf = le (taxa, nota (taxa, hz, 0.6, 12, 0.25f, 0.002f, (int) n + 9), 0.5, 0);
                for (auto* r : { &rs, &rh, &rf })
                    todasLidas = todasLidas && r->valid && r->midiNote == (int) n;
                if (! (rs.valid && rh.valid && rf.valid))
                    continue;
                piorSeno = juce::jmax (piorSeno, std::abs (centsEntre (rs.hz, hz)));
                piorHarm = juce::jmax (piorHarm, std::abs (centsEntre (rh.hz, hz)));
                piorFraca = juce::jmax (piorFraca, std::abs (centsEntre (rf.hz, hz)));
                if (taxa == sr0 && (n == 23 || n == 40 || n == 64 || n == 84))
                    std::printf ("      Afinador, MIDI %2d %+5.1f cents (%.3f Hz): seno %+.3f, harmónicos %+.3f, fundamental fraca %+.3f cents\n",
                                 (int) n, desvio, hz, centsEntre (rs.hz, hz), centsEntre (rh.hz, hz), centsEntre (rf.hz, hz));
            }
        std::printf ("      Afinador, pior erro (44,1/48/96 kHz, 13 notas de 31 Hz a 1047 Hz): seno %.3f, harmónicos %.3f, fundamental fraca %.3f cents\n",
                     piorSeno, piorHarm, piorFraca);
        verifica (todasLidas, "afinador: a nota certa do Si grave do baixo (31 Hz) ao Dó agudo (1047 Hz), com e sem harmónicos");
        verifica (piorSeno < 0.5 && piorHarm < 0.5 && piorFraca < 0.5,
                  "afinador: notas paradas a menos de 0,5 cents (senos, harmónicos e fundamental fraca)");
    }

    // 2. A guitarra sintética (Karplus-Strong): cada corda solta, lida a meio da nota, contra a
    // frequência verdadeira da corda (o máximo do espectro de 1 s).
    {
        double pior = 0.0;
        bool lidas = true;
        const int cordas[] = { 40, 45, 50, 55, 59, 64, 52, 47 };
        for (int k = 0; k < 8; ++k)
        {
            juce::AudioBuffer<float> b (1, (int) (sr0 * 1.6));
            b.clear();
            juce::Random rng (40 + k);
            sintetica::dedilha (b, sr0, 0.0, hzDe (cordas[k]), 1.6, 0.4f, 0.0f, rng);
            std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            const double verdade = frequenciaVerdadeira (x, (size_t) (0.3 * sr0), (size_t) sr0, sr0, hzDe (cordas[k]));
            for (const double t : { 0.35, 0.6, 0.85 })
            {
                const auto r = le (sr0, x, t, 1);
                lidas = lidas && r.valid;
                if (r.valid)
                    pior = juce::jmax (pior, std::abs (centsEntre (r.hz, verdade)));
            }
        }
        std::printf ("      Afinador, guitarra sintética (8 cordas, 3 leituras cada): pior erro %.3f cents\n", pior);
        verifica (lidas && pior < 0.5, "afinador: a guitarra sintética a menos de 0,5 cents da frequência verdadeira da corda");
    }

    // 3. A corda certa em cada afinação, com a corda desafinada até 30 cents para cada lado.
    {
        bool certas = true;
        juce::Random rng (7);
        const auto nomes = tuner::tuningNames();
        for (int a = 1; a < nomes.size(); ++a)
        {
            const auto cordas = tuner::tuningStrings (a);
            for (size_t i = 0; i < cordas.size(); ++i)
            {
                const double desvio = rng.nextDouble() * 60.0 - 30.0;
                const double hz = hzDe (cordas[i]) * std::pow (2.0, desvio / 1200.0);
                const auto r = le (sr0, nota (sr0, hz, 0.6, 8, 1.0f, 0.001f, a * 10 + (int) i), 0.5, a);
                const bool ok = r.valid && r.midiNote == cordas[i] && r.string == (int) (cordas.size() - i)
                                && std::abs (r.cents - desvio) < 0.5 && std::abs (centsEntre (r.targetHz, hzDe (cordas[i]))) < 0.01;
                if (! ok)
                    std::printf ("      Afinador, %s, corda %d: lida %d (MIDI %d, %+.2f cents; esperava %+.2f)  (X)\n",
                                 nomes[a].toRawUTF8(), (int) (cordas.size() - i), r.string, r.midiNote, r.cents, desvio);
                certas = certas && ok;
            }
        }
        verifica (nomes.size() == 14 && tuner::tuningStrings (11).size() == 7 && tuner::tuningStrings (12).size() == 4
                      && tuner::tuningStrings (13).size() == 5,
                  "afinador: 13 afinações (Padrão a Baixo de 5 cordas) além do cromático");
        verifica (certas, "afinador: em cada afinação, a corda certa, a nota alvo e os cents (guitarra, 7 cordas e baixo)");

        // As escolhas de antes continuam com o mesmo número (o parâmetro guarda-o).
        verifica (tuner::tuningStrings (1) == std::vector<int> { 40, 45, 50, 55, 59, 64 } && tuner::tuningStrings (2).front() == 38
                      && tuner::tuningStrings (3).front() == 39 && tuner::tuningStrings (4).front() == 38 && tuner::tuningStrings (5).front() == 36,
                  "afinador: as afinações de antes ficam com o mesmo número (presets e sessões)");
    }

    // 4. A nota muda: a leitura segue a nova e não mistura as duas.
    {
        auto x = nota (sr0, hzDe (45), 0.5, 8, 1.0f, 0.001f, 3);
        const auto y = nota (sr0, hzDe (50) * std::pow (2.0, 7.0 / 1200.0), 0.5, 8, 1.0f, 0.001f, 4);
        x.insert (x.end(), y.begin(), y.end());
        const auto r = le (sr0, x, 0.6, 0);
        verifica (r.valid && r.midiNote == 50 && std::abs (r.cents - 7.0f) < 0.5f,
                  "afinador: 100 ms depois de mudar de nota, lê a nova a menos de 0,5 cents");
    }

    // 5. Ler não reserva memória (corre 20 vezes por segundo na thread da interface).
   #if TONEDRAW_CONTA_RESERVAS
    {
        tuner::PitchTracker t;
        t.prepare (sr0);
        const auto x = nota (sr0, hzDe (40), 1.0, 8, 1.0f, 0.001f, 5);
        int pos = (int) (0.5 * sr0);
        t.push (x.data(), pos);
        t.analyse (440.0f, 12);   // aquece
        reservasFeitas = 0;
        contaReservas = true;
        bool lida = true;
        for (int a = 0; a < 14; ++a)
        {
            t.push (x.data() + pos, 256);
            pos += 256;
            lida = t.analyse (440.0f, a).valid && lida;
        }
        contaReservas = false;
        verifica (lida && reservasFeitas == 0, "afinador: ler a nota (e copiar a guitarra) não reserva memória");
    }
   #endif

    // 6. O CPU de uma leitura (na thread da interface, 20 vezes por segundo).
    {
        tuner::PitchTracker t;
        t.prepare (sr0);
        const auto x = nota (sr0, hzDe (28), 0.5, 8, 1.0f, 0.001f, 6);
        t.push (x.data(), (int) x.size());
        t.analyse (440.0f, 13);
        const auto inicio = juce::Time::getHighResolutionTicks();
        for (int k = 0; k < 50; ++k)
            t.analyse (440.0f, 13);
        const double ms = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / 50 * 1000.0;
        std::printf ("      Afinador: %.3f ms por leitura (baixo de 5 cordas, 48 kHz)\n", ms);
        verificaTempo (ms < 2.0, "afinador: cada leitura gasta menos de 2 ms (20 por segundo, na thread da interface)");
    }
    juce::ignoreUnused (referencia);
}

#include "TestePedaisNovos.h"

namespace
{
    void testaModelosDeOrigem()
    {
        {
            // Os modelos que vêm com o programa (v0.99): copiados uma vez, com as pastas, sem
            // passar por cima do que já lá está; apagados depois não voltam.
            const auto t = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tonedraw-origem-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            const auto origem = t.getChildFile ("Modelos"), nam = t.getChildFile ("NAM"), ir = t.getChildFile ("IR");
            const auto escreve = [] (const juce::File& f, const char* texto) { f.getParentDirectory().createDirectory(); f.replaceWithText (texto); };
            escreve (origem.getChildFile ("NAM/Tone3000 (livres)/Amp/A/um.nam"), "novo");
            escreve (origem.getChildFile ("NAM/Tone3000 (livres)/Pedal/B/dois.nam"), "x");
            escreve (origem.getChildFile ("IR/Tone3000 (livres)/C/tres.wav"), "x");
            escreve (origem.getChildFile ("CREDITOS.txt"), "autores");
            escreve (nam.getChildFile ("Tone3000 (livres)/Amp/A/um.nam"), "meu");
            const int primeira = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
            const bool certo = nam.getChildFile ("Tone3000 (livres)/Amp/A/um.nam").loadFileAsString() == "meu"
                               && nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").existsAsFile()
                               && ir.getChildFile ("Tone3000 (livres)/C/tres.wav").existsAsFile()
                               && nam.getChildFile ("Tone3000 (livres)/CREDITOS.txt").existsAsFile();
            nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").deleteFile();
            const int segunda = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
            const int semPasta = biblioteca::juntaModelosDeOrigem (t.getChildFile ("nada"), t.getChildFile ("N2"), t.getChildFile ("I2"));
            verifica (primeira == 2 && certo && segunda == 0 && ! nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").exists()
                          && semPasta == 0 && ! t.getChildFile ("N2").exists(),
                      "biblioteca: os modelos que vêm com o programa entram uma vez, sem pisar os do utilizador");
            t.deleteRecursively();
        }
    }
}
#include "TesteOverdrive.h"
#include "TesteBoost.h"
#include "TesteCustoNam.h"
#include "TesteCaptura.h"
#include "TesteConcerto.h"
#include "TesteVolumes.h"
#include "TesteEstalos.h"

// --- v0.47: os botões dos pedais começam a meio, e o que o utilizador mexe fica ---

static void testeBotoesAMeio()
{
    BactoneProcessor::botoesComoAntes = false;
    {
        // 1. Um processador novo: cada botão dos pedais a meio do curso.
        BactoneProcessor p;
        int fora = 0;
        juce::String quais;
        for (const auto& id : BactoneProcessor::botoesAMeio())
        {
            auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (id));
            if (rp == nullptr || std::abs (rp->getDefaultValue() - 0.5f) > 0.01f || std::abs (rp->getValue() - 0.5f) > 0.01f)
            {
                ++fora;
                quais << id << " ";
            }
        }
        std::printf ("      Botões a meio: %d de %d (fora: %s)\n", (int) BactoneProcessor::botoesAMeio().size() - fora,
                     (int) BactoneProcessor::botoesAMeio().size(), quais.isEmpty() ? "nenhum" : quais.toRawUTF8());
        verifica (fora == 0 && BactoneProcessor::botoesAMeio().size() == BactoneProcessor::valoresDeAntes().size(),
                  "botões a meio: um processador novo tem os botões dos pedais a meio do curso");
        const float gateDeOrigem = p.params.getParameter ("gate_thresh") != nullptr
                                       ? p.params.getParameter ("gate_thresh")->getDefaultValue() : -1.0f;
        verifica (BactoneProcessor::botoesAMeio().count ("gate_thresh") == 0 && gateDeOrigem >= 0.0f
                      && BactoneProcessor::botoesAMeio().count ("reverb_shimmer") == 0,
                  "botões a meio: o gate, o amp e o que ligaria um efeito a mais (shimmer…) ficam como estavam");

        // 2. O que o utilizador mexe fica no estado (ao fechar e voltar a abrir).
        p.params.getParameter ("oct_level")->setValueNotifyingHost (0.77f);
        p.params.getParameter ("delay_mix")->setValueNotifyingHost (0.12f);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor r;
        r.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (std::abs (r.params.getParameter ("oct_level")->getValue() - 0.77f) < 0.002f
                      && std::abs (r.params.getParameter ("delay_mix")->getValue() - 0.12f) < 0.002f
                      && std::abs (r.params.getParameter ("reverb_mix")->getValue() - 0.5f) < 0.01f,
                  "botões a meio: os botões mexidos voltam como ficaram; os outros a meio");

        // 3. Um estado (ou preset) de antes que não guardou um botão fica com o valor de antes.
        auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
        bool tirou = false;
        if (xml != nullptr)
        {
            xml->removeAttribute (BactoneProcessor::marcaBotoesAMeio);
            for (auto* filho : xml->getChildIterator())
                if (filho->getStringAttribute ("id") == "chorus_mix")
                {
                    xml->removeChildElement (filho, true);
                    tirou = true;
                    break;
                }
        }
        juce::MemoryBlock antigo;
        if (xml != nullptr)
            juce::AudioProcessor::copyXmlToBinary (*xml, antigo);
        BactoneProcessor q;
        q.setStateInformation (antigo.getData(), (int) antigo.getSize());
        const float chorusAntes = BactoneProcessor::valoresDeAntes().at ("chorus_mix");
        verifica (tirou && std::abs (q.params.getRawParameterValue ("chorus_mix")->load() - chorusAntes) < 0.01f,
                  "botões a meio: um estado de antes sem o botão fica com o valor de antes (soa igual)");

        // 4. No programa, o estado da última vez (de uma versão de antes) passa a ter a meio os botões
        //    que ninguém mexeu; os mexidos ficam. Só uma vez.
        juce::ValueTree velho ("PARAMETERS");
        auto param = [&velho] (const char* id, float v)
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", id, nullptr);
            c.setProperty ("value", v, nullptr);
            velho.appendChild (c, nullptr);
        };
        param ("reverb_mix", BactoneProcessor::valoresDeAntes().at ("reverb_mix"));   // nunca mexido
        param ("delay_mix", 61.0f);                                                     // mexido
        q.botoesAMeioNoPrograma (velho);
        const float reverb = (float) velho.getChildWithProperty ("id", "reverb_mix").getProperty ("value");
        const float delay = (float) velho.getChildWithProperty ("id", "delay_mix").getProperty ("value");
        velho.getChildWithProperty ("id", "delay_mix").setProperty ("value", 33.0f, nullptr);
        q.botoesAMeioNoPrograma (velho);   // a segunda vez não mexe
        const float delay2 = (float) velho.getChildWithProperty ("id", "delay_mix").getProperty ("value");
        verifica (std::abs (reverb - 50.0f) < 0.01f && std::abs (delay - 61.0f) < 0.01f && std::abs (delay2 - 33.0f) < 0.01f
                      && velho.hasProperty (BactoneProcessor::marcaBotoesAMeio),
                  "botões a meio: no programa, os botões do estado antigo que ninguém mexeu passam a meio, uma vez");
    }
    BactoneProcessor::botoesComoAntes = true;
}

// --- v0.49: o Fuzz saiu por agora: não aparece nas filas nem nos menus, não processa, sem latência ---

static void testeSemFuzz (double sr, int bloco)
{
    BactoneProcessor::fuzzDisponivel = false;
    {
        verifica (! BactoneProcessor::pedaisDasFilas().contains ("FUZZ") && ! BactoneProcessor::naFilaDeOrigem().contains ("FUZZ")
                      && BactoneProcessor::pedaisDasFilas().contains ("OVERDRIVE"),
                  "sem fuzz: não está na lista dos pedais nem nas filas de origem");
        auto passa = [&] (bool fuzzLigado, int& latencia, bool& naFila)
        {
            BactoneProcessor p;
            p.params.getParameter ("fuzz_on")->setValueNotifyingHost (fuzzLigado ? 1.0f : 0.0f);
            p.params.getParameter ("fuzz_drive")->setValueNotifyingHost (1.0f);
            p.params.getParameter ("fuzz_quality")->setValueNotifyingHost (1.0f);
            p.setNaFila ("FUZZ", true);
            p.prepareToPlay (sr, bloco);
            latencia = p.getLatencySamples();
            naFila = p.getNaFila (0).contains ("FUZZ") || p.getNaFila (1).contains ("FUZZ");
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, bloco), tudo (2, bloco * 40);
            for (int b = 0; b < 40; ++b)
            {
                for (int i = 0; i < bloco; ++i)
                {
                    const double t = (b * bloco + i) / sr;
                    buf.setSample (0, i, (float) (0.25 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)));
                    buf.setSample (1, i, 0.0f);
                }
                p.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    tudo.copyFrom (ch, b * bloco, buf, ch, 0, bloco);
            }
            return tudo;
        };
        int latLigado = 0, latDesligado = 0;
        bool naFilaLigado = false, naFilaDesligado = false;
        const auto ligado = passa (true, latLigado, naFilaLigado), desligado = passa (false, latDesligado, naFilaDesligado);
        float dif = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < ligado.getNumSamples(); ++i)
                dif = juce::jmax (dif, std::abs (ligado.getSample (ch, i) - desligado.getSample (ch, i)));
        std::printf ("      Sem fuzz: diferença entre fuzz_on 1 e 0 = %.2g, latência %d / %d amostras\n", dif, latLigado, latDesligado);
        verifica (dif < 1.0e-6f, "sem fuzz: ligá-lo (um preset antigo) não muda o som");
        verifica (latLigado == latDesligado, "sem fuzz: a qualidade dele não acrescenta latência");
        verifica (! naFilaLigado && ! naFilaDesligado, "sem fuzz: não aparece nas filas, mesmo ligado ou guardado na fila");
    }
    BactoneProcessor::fuzzDisponivel = true;
}

// --- v0.99: o Flanger saiu (pedido do utilizador): não aparece, não processa, um preset com ele soa sem ele ---

static void testeSemFlanger (double sr, int bloco)
{
    BactoneProcessor::flangerDisponivel = false;
    verifica (! BactoneProcessor::pedaisDasFilas().contains ("FLANGER") && BactoneProcessor::pedaisDasFilas().contains ("SLICER"),
              "sem flanger: não está na lista dos pedais");
    auto passa = [&] (bool ligado, bool& naFila)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.params.getParameter ("flanger_on")->setValueNotifyingHost (ligado ? 1.0f : 0.0f);
        p.params.getParameter ("flanger_mix")->setValueNotifyingHost (1.0f);
        p.setNaFila ("FLANGER", true);
        p.prepareToPlay (sr, bloco);
        naFila = p.getNaFila (0).contains ("FLANGER") || p.getNaFila (1).contains ("FLANGER");
        return processaFrase (p, sr, bloco);
    };
    bool naFilaLigado = true, naFilaDesligado = true;
    const auto com = passa (true, naFilaLigado), sem = passa (false, naFilaDesligado);
    float dif = 0.0f;
    for (int ch = 0; ch < com.getNumChannels(); ++ch)
        for (int i = 0; i < com.getNumSamples(); ++i)
            dif = juce::jmax (dif, std::abs (com.getSample (ch, i) - sem.getSample (ch, i)));
    std::printf ("      Sem flanger: diferença entre flanger_on 1 e 0 = %.2g\n", dif);
    verifica (dif == 0.0f, "sem flanger: ligá-lo (um preset antigo) não muda o som");
    verifica (! naFilaLigado && ! naFilaDesligado, "sem flanger: não aparece nas filas, mesmo ligado ou guardado na fila");
    BactoneProcessor::flangerDisponivel = true;
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);   // sem memória intermédia: se rebentar, vê-se até onde chegou
   #if defined (_MSC_VER) && defined (_DEBUG)
    // Em Debug, os avisos do Visual C++ vão para o terminal em vez de uma janela que fica à espera.
    for (int tipo : { _CRT_WARN, _CRT_ERROR, _CRT_ASSERT })
    {
        _CrtSetReportMode (tipo, _CRTDBG_MODE_FILE);
        _CrtSetReportFile (tipo, _CRTDBG_FILE_STDERR);
    }
   #endif
    juce::ScopedJuceInitialiser_GUI juce;
    // A língua fixa, sem ler nem gravar a escolha de quem corre os testes: os testes procuram os
    // textos em português (o inglês tem o seu teste, e as capturas o --lingua en).
    lingua::fixa (lingua::Lingua::pt);
    // Os nomes dos pedais e dos parâmetros como vêm de origem: em inglês (a preferência desligada).
    lingua::fixaNomesEmPortugues (false);
    // Os testes de som foram afinados com os valores de origem de antes da v0.47 (os botões dos
    // pedais a meio têm o seu teste, testeBotoesAMeio).
    BactoneProcessor::botoesComoAntes = true;
    // O Fuzz saiu por agora (v0.49), mas os testes de som dele continuam (testeSemFuzz vê-o fora).
    BactoneProcessor::fuzzDisponivel = true;
    BactoneProcessor::flangerDisponivel = true;   // v0.99: saiu, mas os testes dele continuam (testeSemFlanger vê-o fora)
    NamModel::guardaMedidasEm ({});   // só em memória, sem mexer nas medidas de quem corre os testes
    const double sr = 48000.0;
    const int bloco = 256;

    // BactoneTeste --afinador-medidas: só os testes da precisão do afinador e das afinações.
    if (argc >= 2 && juce::String (argv[1]) == "--afinador-medidas")
    {
        testaAfinador (sr);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --pedais-novos: só os testes do Flanger, Auto-wah, Pitch e Slicer (v0.34).
    if (argc >= 2 && juce::String (argv[1]) == "--pedais-novos")
    {
        testaPedaisNovos (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --boost: só os testes do Boost da v0.48.
    // BactoneTeste --concerto [minutos] [semente]: o ensaio de concerto (2 h de som em poucos minutos).
    if (argc >= 2 && juce::String (argv[1]) == "--concerto")
    {
        testaConcerto (48000.0, 128, argc >= 3 ? juce::String (argv[2]).getDoubleValue() : 120.0, argc >= 4 ? juce::String (argv[3]).getIntValue() : 1);
        return falhas == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--custo-dois")
    {
        testeCustoNam::tabelaDois();
        return 0;
    }
    // BactoneTeste --custo-nam: quanto CPU gasta cada tipo de modelo NAM (tabela; uns 2 min).
    if (argc >= 2 && juce::String (argv[1]) == "--custo-nam")
    {
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste-custo");
        testeCustoNam::tabela (pasta);
        pasta.deleteRecursively();
        return 0;
    }

    // BactoneTeste --le-nam <pasta>: lê, carrega e corre um bocado de cada .nam da pasta (e das
    // subpastas); diz os que falham. Serve para conferir os modelos que vêm no instalador.
    // BactoneTeste --volumes: só os testes do volume igual entre amps (v1.03).
    if (argc >= 2 && juce::String (argv[1]) == "--volumes")
    {
        testaVolumes (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --estalos: as trocas todas com um tom puro, da que estala mais à que estala menos (v1.03).
    if (argc >= 2 && juce::String (argv[1]) == "--estalos")
    {
        for (const int b : { 64, 128, 256, 480 })
            testaEstalos (sr, b, b == 128);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --volumes-nam lista.txt gravacao.wav...: o volume (volumenam::mede) de cada modelo da lista com cada
    // gravação e com a guitarra de medida a vários níveis, para afinar o VolumeNam.h. Uma linha por modelo.
    if (argc >= 4 && juce::String (argv[1]) == "--volumes-nam")
    {
        juce::StringArray lista;
        juce::File (argv[2]).readLines (lista);
        lista.removeEmptyStrings();
        std::vector<std::vector<float>> sinais;
        for (int a = 3; a < argc; ++a)
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> l (wav.createReaderFor (juce::File (argv[a]).createInputStream().release(), true));
            if (l == nullptr)
                return 1;
            juce::AudioBuffer<float> b (1, (int) l->lengthInSamples);
            l->read (&b, 0, b.getNumSamples(), 0, true, false);
            sinais.emplace_back (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        }
        {   // Quanto demora carregar um modelo, com e sem a medida do volume (o melhor de 3).
            double com = 1.0e9, sem = 1.0e9;
            for (int vez = 0; vez < 3; ++vez)
                for (const bool amp : { true, false })
                {
                    juce::String erro;
                    const double t0 = juce::Time::getMillisecondCounterHiRes();
                    NamModel::load (juce::File (lista[0]), 48000.0, 128, erro, 2, false, 4, amp);
                    auto& melhor = amp ? com : sem;
                    melhor = juce::jmin (melhor, juce::Time::getMillisecondCounterHiRes() - t0);
                }
            std::fprintf (stderr, "      Carregar %s: %.0f ms com a medida, %.0f ms sem\n", juce::File (lista[0]).getFileName().toRawUTF8(), com, sem);
        }
        const auto guitarra = volumenam::guitarra (48000.0);
        for (double db = 6.0; db >= -15.0; db -= 3.0)
        {
            auto g = guitarra;
            for (auto& v : g)
                v *= juce::Decibels::decibelsToGain ((float) db);
            sinais.push_back (g);
        }
        for (const auto& caminho : lista)
        {
            juce::String erro;
            auto m = nam_motor::carrega (juce::File (caminho), erro);
            if (m == nullptr)
                continue;
            std::printf ("%s\t%.2f", juce::File (caminho).getFileName().toRawUTF8(), m->temLoudness() ? m->loudness() : 0.0);
            for (const auto& x : sinais)
            {
                std::vector<float> y (x.size());
                m->reset (48000.0, 512);
                for (size_t i = 0; i < x.size(); i += 512)
                    m->process (const_cast<float*> (x.data()) + i, y.data() + i, (int) std::min<size_t> (512, x.size() - i));
                std::printf ("\t%.2f", volumenam::mede (y, 48000.0));
            }
            std::printf ("\n");
        }
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--le-nam")
    {
        int bons = 0, maus = 0;
        std::vector<float> e (512), sd (512);
        for (int i = 0; i < 512; ++i)
            e[(size_t) i] = 0.3f * std::sin ((float) i * 0.05f);
        for (const auto& it : juce::RangedDirectoryIterator (juce::File (argv[2]), true, "*.nam", juce::File::findFiles))
        {
            biblioteca::Modelo m;
            juce::String erro;
            bool ok = biblioteca::leNam (it.getFile(), m, erro);
            if (ok)
            {
                auto modelo = nam_motor::carrega (it.getFile(), erro);
                ok = modelo != nullptr;
                if (ok)
                {
                    modelo->reset (48000.0, 512);
                    modelo->process (e.data(), sd.data(), 512);
                    for (float v : sd)
                        ok = ok && std::isfinite (v);
                    if (! ok)
                        erro = "saída não finita";
                }
            }
            if (ok)
                ++bons;
            else
            {
                ++maus;
                std::printf ("FALHA %s: %s\n", it.getFile().getFullPathName().toRawUTF8(), erro.toRawUTF8());
            }
        }
        std::printf ("%d bons, %d com problemas\n", bons, maus);
        return maus == 0 ? 0 : 1;
    }

    if (argc >= 2 && juce::String (argv[1]) == "--boost")
    {
        testaBoostMais (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --od-painel: só o painel inteiro do Overdrive (menus e botões esbatidos).
    if (argc >= 2 && juce::String (argv[1]) == "--od-painel")
    {
        testaPainelOd (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --overdrive: só os testes do Overdrive da v0.40.
    if (argc >= 2 && juce::String (argv[1]) == "--overdrive")
    {
        testaOverdrive (sr, bloco);
        testaCapturaOd (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste --od-dinamica: a distorção do Overdrive pelo nível de entrada (só mostra).
    if (argc >= 2 && juce::String (argv[1]) == "--od-dinamica")
    {
        testeOverdrive::mostraDinamica (sr, bloco);
        return 0;
    }


    // BactoneTeste --gate-auto: só os testes do limiar automático do gate.
    if (argc >= 2 && juce::String (argv[1]) == "--gate-auto")
    {
        testaGateAuto (sr, bloco);
        testaRuidoNoProcessador (sr, bloco);
        return falhas == 0 ? 0 : 1;
    }

    // BactoneTeste.exe --aliasing: mede o aliasing dos pedais que distorcem, com senos agudos
    // (sem modelo NAM: a guitarra passa direta, e o que se mede é só o pedal).
    if (argc >= 2 && juce::String (argv[1]) == "--aliasing")
    {
        struct Caso { const char* nome; std::vector<std::pair<const char*, float>> valores; };
        const Caso casos[] = {
            { "Fuzz",          { { "fuzz_on", 1 }, { "fuzz_drive", 10 }, { "fuzz_tone", 10 } } },
            { "Fuzz + boost",  { { "fuzz_on", 1 }, { "fuzz_drive", 10 }, { "fuzz_tone", 10 }, { "boost_on", 1 } } },
            { "Limitador (master +12)", { { "master", 12 } } },
            { "Boost 6 dB",    { { "master", -20 }, { "boost_on", 1 } } },
            { "Boost 12 dB",   { { "master", -20 }, { "boost_on", 1 }, { "boost_level", 12 } } },
            { "Boost 18 dB",   { { "master", -20 }, { "boost_on", 1 }, { "boost_level", 18 } } },
            { "Boost 24 dB",   { { "master", -20 }, { "boost_on", 1 }, { "boost_level", 24 } } },
            { "Boost agudos 24", { { "master", -20 }, { "boost_on", 1 }, { "boost_level", 24 }, { "boost_treble", 10 } } },
            { "Overdrive 10",  { { "master", -20 }, { "od_on", 1 }, { "od_drive", 10 } } },
            { "Overdrive 5",   { { "master", -20 }, { "od_on", 1 } } },
            { "Overdrive cl. 10", { { "master", -20 }, { "od_on", 1 }, { "od_drive", 10 }, { "od_voice", 3 } } },
            { "Overdrive duro 10", { { "master", -20 }, { "od_on", 1 }, { "od_drive", 10 }, { "od_voice", 4 } } },
        };
        // A reamostragem do NAM (modelo de 48 kHz noutras taxas), com um modelo neutro: o que sai
        // fora dos harmónicos é dela.
        for (double taxa : { 44100.0, 48000.0, 88200.0, 96000.0 })
            for (double hz : { 1234.5, 9876.0, 15000.0 })
                std::printf ("NAM neutro a %.1f kHz, seno de %.0f Hz: %.1f dB\n", taxa / 1000.0, hz,
                             aliasingDb ([] (BactoneProcessor& p) { liga (p, "gate_on", 0.0f); poeModeloNeutro (p, 0); }, taxa, hz, 0.3f, 40));
        BactoneProcessor modelo;   // para saber que parâmetros e valores existem
        for (double hz : { 1234.5, 2953.0, 4567.0 })
        {
            std::printf ("%.0f Hz:\n", hz);
            for (const auto& c : casos)
            {
                bool existe = true;
                for (auto& [id, v] : c.valores)
                {
                    auto* par = dynamic_cast<juce::RangedAudioParameter*> (modelo.params.getParameter (id));
                    existe = existe && par != nullptr && v <= par->getNormalisableRange().end;
                }
                if (! existe)
                    continue;
                const double db = aliasingDb ([&] (BactoneProcessor& p) { for (auto& [id, v] : c.valores) liga (p, id, v); }, sr, hz, 0.3f, 40);
                std::printf ("  %-22s %6.1f dB\n", c.nome, db);
            }
        }
        return 0;
    }

    // BactoneTeste.exe --ruido: o que cada parte da cadeia faz ao ruído. Três entradas: silêncio
    // puro, ruído de placa (branco a -80 dBFS RMS com zumbido de 50 Hz a -80 dBFS) e um seno de
    // 1 kHz fraquinho (o ganho de pequeno sinal: o que o ruído "tem de" subir). Diz o nível à
    // saída por bandas (dBFS) e o ganho do ruído em cada uma.
    if (argc >= 2 && juce::String (argv[1]) == "--ruido")
    {
        struct Caso { juce::String nome; std::vector<std::pair<const char*, float>> valores; double taxa = 48000.0; int nam = 0; };
        std::vector<Caso> casos;
        const std::pair<const char*, float> semGate { "gate_on", 0.0f };
        casos.push_back ({ "nada (gate desligado)", { semGate } });
        casos.push_back ({ "por omissão (gate ligado)", {} });
        casos.push_back ({ "gate + chiado 100 %", { { "gate_nr", 100 } } });
        casos.push_back ({ "zumbido 50 Hz", { semGate, { "hum", 1 } } });
        casos.push_back ({ "entrada +12 dB", { semGate, { "input", 12 } } });
        casos.push_back ({ "compressor 5", { semGate, { "comp_on", 1 } } });
        casos.push_back ({ "compressor 10", { semGate, { "comp_on", 1 }, { "comp_sustain", 10 } } });
        casos.push_back ({ "octaver", { semGate, { "oct_on", 1 } } });
        casos.push_back ({ "fuzz 5", { semGate, { "fuzz_on", 1 } } });
        casos.push_back ({ "fuzz 10", { semGate, { "fuzz_on", 1 }, { "fuzz_drive", 10 } } });
        const char* vozes[] = { "suave", "médios", "transp.", "clássico", "corte duro" };
        const int nVozes = BactoneProcessor::odVoiceNames.size();
        for (int v = 0; v < nVozes; ++v)
            for (float dr : { 5.0f, 10.0f })
                casos.push_back ({ juce::String ("overdrive ") + juce::String::fromUTF8 (vozes[v]) + " " + juce::String (dr, 0),
                                   { semGate, { "od_on", 1 }, { "od_voice", (float) v }, { "od_drive", dr } } });
        for (float nv : { 6.0f, 24.0f })
            casos.push_back ({ "boost " + juce::String (nv, 0), { semGate, { "boost_on", 1 }, { "boost_level", nv } } });
        casos.push_back ({ "phaser", { semGate, { "phaser_on", 1 } } });
        casos.push_back ({ "univibe", { semGate, { "univibe_on", 1 } } });
        casos.push_back ({ "auto-wah", { semGate, { "awah_on", 1 } } });
        casos.push_back ({ "pitch", { semGate, { "pitch_on", 1 } } });
        casos.push_back ({ "eq gráfico", { semGate, { "geq_on", 1 } } });
        for (double taxa : { 48000.0, 44100.0, 96000.0 })
            casos.push_back ({ "NAM neutro " + juce::String (taxa / 1000.0, 1) + " kHz", { semGate }, taxa, 1 });
        casos.push_back ({ "NAM + IR", { semGate, { "cab", 1 } }, 48000.0, 2 });
        casos.push_back ({ "eq paramétrico", { semGate, { "peq_on", 1 } } });
        casos.push_back ({ "chorus", { semGate, { "chorus_on", 1 } } });
        casos.push_back ({ "tremolo", { semGate, { "trem_on", 1 } } });
        casos.push_back ({ "flanger", { semGate, { "flanger_on", 1 } } });
        casos.push_back ({ "slicer", { semGate, { "slicer_on", 1 } } });
        casos.push_back ({ "delay", { semGate, { "delay_on", 1 } } });
        casos.push_back ({ "reverb", { semGate, { "reverb_on", 1 } } });
        casos.push_back ({ "master +12", { semGate, { "master", 12 } } });
        if (argc >= 3)   // só os casos com este texto no nome
        {
            const auto filtro = juce::String::fromUTF8 (argv[2]);
            casos.erase (std::remove_if (casos.begin(), casos.end(), [&] (const Caso& c) { return ! c.nome.contains (filtro); }), casos.end());
        }

        const auto pastaR = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste ruido");
        pastaR.createDirectory();
        {
            juce::AudioBuffer<float> impulso (1, 2000);
            juce::Random acasoIr (3);
            for (int i = 0; i < 2000; ++i)
                impulso.setSample (0, i, (float) (0.3 * std::exp (-i / 200.0) * (acasoIr.nextFloat() * 2.0 - 1.0)));
            impulso.setSample (0, 0, 0.5f);
            gravaWav (pastaR.getChildFile ("ir.wav"), impulso, 48000.0);
        }
        struct Bandas { double total, b1, b2, b3, b4; float pico; };
        auto corre1 = [&] (const Caso& c, int entrada)
        {
            const double taxa = c.taxa;
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, taxa, bloco);
            for (auto& [id, v] : c.valores)
                liga (p, id, v);
            if (c.nam > 0)
            {
                poeModeloNeutro (p, 0);
                if (c.nam > 1)
                    p.loadImpulseResponse (0, pastaR.getChildFile ("ir.wav"));
            }
            p.prepareToPlay (taxa, bloco);
            constexpr int ordem = 15, n = 1 << ordem;
            const int aquecer = (int) (1.5 * taxa);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            std::vector<float> saida;
            juce::Random acaso (11);
            const float ruido = juce::Decibels::decibelsToGain (-80.0f) * std::sqrt (3.0f);   // RMS -80 dBFS
            const float zumbido = juce::Decibels::decibelsToGain (-80.0f);
            for (int pos = 0; (int) saida.size() < aquecer + n; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    const double t = (pos + i) / taxa;
                    float x = 0.0f;
                    if (entrada == 1)
                        x = ruido * (acaso.nextFloat() * 2.0f - 1.0f) + zumbido * (float) std::sin (juce::MathConstants<double>::twoPi * 50.0 * t);
                    else if (entrada == 2)
                        x = 0.001f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * t);
                    buf.setSample (0, i, x);
                }
                p.processBlock (buf, midi);
                midi.clear();
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            Bandas r {};
            for (int i = 0; i < n; ++i)
                r.pico = juce::jmax (r.pico, std::abs (saida[(size_t) (aquecer + i)]));
            std::vector<float> dados ((size_t) n * 2, 0.0f);
            for (int i = 0; i < n; ++i)
                dados[(size_t) i] = saida[(size_t) (aquecer + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
            juce::dsp::FFT fft (ordem);
            fft.performFrequencyOnlyForwardTransform (dados.data());
            double e[5] = {};
            for (int k = 1; k < n / 2; ++k)
            {
                const double f = k * taxa / n, en = (double) dados[(size_t) k] * dados[(size_t) k];
                e[0] += en;
                e[f < 1000.0 ? 1 : f < 4000.0 ? 2 : f < 8000.0 ? 3 : 4] += en;
            }
            // Para dBFS RMS: a janela de Hann tem potência média 3/8; a FFT soma |X|^2 = n * sum x^2 / 2 (meio espetro).
            auto db = [&] (double en) { return 10.0 * std::log10 (juce::jmax (1.0e-30, 2.0 * en / ((double) n * n * 0.375))); };
            r.total = db (e[0]); r.b1 = db (e[1]); r.b2 = db (e[2]); r.b3 = db (e[3]); r.b4 = db (e[4]);
            return r;
        };
        std::printf ("%-28s %10s | %-41s | %-41s | %s\n", "", "silêncio", "ruído à saída (dBFS): total <1k 1-4k 4-8k >8k",
                     "ganho do ruído (dB): total <1k 1-4k 4-8k >8k", "seno 1k fraco");
        const auto base = corre1 (casos[0], 1);
        const auto baseSeno = corre1 (casos[0], 2);
        for (const auto& c : casos)
        {
            const auto s = corre1 (c, 0), r = corre1 (c, 1), g = corre1 (c, 2);
            std::printf ("%-28s %10.2g | %7.1f %7.1f %7.1f %7.1f %7.1f | %7.1f %7.1f %7.1f %7.1f %7.1f | %+6.1f dB\n",
                         c.nome.toRawUTF8(), (double) s.pico, r.total, r.b1, r.b2, r.b3, r.b4,
                         r.total - base.total, r.b1 - base.b1, r.b2 - base.b2, r.b3 - base.b3, r.b4 - base.b4, g.total - baseSeno.total);
        }

        // "Zipper": um seno de 220 Hz (-20 dBFS) passa enquanto um botão vai e vem (mexido em cada
        // bloco, como faz a interface ou uma automação). Tudo o que é linear não devia pôr nada
        // acima de 3 kHz; os estalos de coeficientes que saltam põem. Diz essa energia em relação
        // ao seno, parado e a mexer.
        std::vector<Mexe> mexes = {
            { "entrada", "input", -12, 12, { semGate } },
            { "master", "master", -12, 12, { semGate } },
            { "graves (amp)", "bass", 0, 10, { semGate }, true },
            { "médios (amp)", "mid", 0, 10, { semGate }, true },
            { "agudos (amp)", "treble", 0, 10, { semGate }, true },
            { "drive (amp)", "gain", 0, 10, { semGate }, true },
            { "boost nível", "boost_level", 0, 12, { semGate, { "boost_on", 1 } } },
            { "boost agudos", "boost_treble", 0, 10, { semGate, { "boost_on", 1 } } },
            { "boost liga/desliga", "boost_on", 0, 1, { semGate } },
            { "eq gráfico 800", "geq7_800", -15, 15, { semGate, { "geq_on", 1 } } },
            { "eq param. médios", "peq_mid_gain", -15, 15, { semGate, { "peq_on", 1 } } },
            { "eq param. freq.", "peq_mid_freq", 150, 6000, { semGate, { "peq_on", 1 }, { "peq_mid_gain", 10 } } },
            { "eq param. passa-baixo", "peq_lp", 2000, 20000, { semGate, { "peq_on", 1 } } },
            { "compressor nível", "comp_level", 0, 10, { semGate, { "comp_on", 1 } } },
            { "tremolo prof.", "trem_depth", 0, 100, { semGate, { "trem_on", 1 } } },
            { "delay mistura", "delay_mix", 0, 100, { semGate, { "delay_on", 1 } } },
            { "reverb mistura", "reverb_mix", 0, 100, { semGate, { "reverb_on", 1 } } },
            { "gate liga/desliga", "gate_on", 0, 1, {} },
            { "chorus liga/desliga", "chorus_on", 0, 1, { semGate } },
        };
        if (argc >= 3)
        {
            const auto filtro = juce::String::fromUTF8 (argv[2]);
            mexes.erase (std::remove_if (mexes.begin(), mexes.end(), [&] (const Mexe& m) { return ! m.nome.contains (filtro); }), mexes.end());
        }
        std::printf ("\nAcima de 3 kHz com um seno de 220 Hz (dB em relação ao total): parado / a mexer o botão\n");
        for (const auto& m : mexes)
            std::printf ("%-28s %7.1f / %7.1f\n", m.nome.toRawUTF8(), zipperDb (m, false), zipperDb (m, true));
        pastaR.deleteRecursively();
        return 0;
    }

    // BactoneTeste.exe --volume a.wav [b.wav ...]: o volume percebido de cada ficheiro (canal 1),
    // como nos testes de volume (volumeK). Para comparar o que o --processa grava.
    // BactoneTeste --reverb: o volume do reverb (sozinho, com ruído) e a cauda no processador.
    if (argc >= 2 && juce::String (argv[1]) == "--reverb")
    {
        const double sr = 48000.0;
        const int bloco = 256;
        for (int modo = 0; modo < fx::ReverbAlgoritmico::numModos; ++modo)
        for (float tam : { 0.0f, 0.5f, 1.0f })
        {
            fx::ReverbAlgoritmico r;
            r.prepare (sr, bloco);
            fx::ReverbAlgoritmico::Ajustes aj;
            aj.tamanho = tam;
            aj.modo = modo;
            juce::Random rng (3);
            std::vector<float> x ((size_t) bloco), l ((size_t) bloco), d ((size_t) bloco);
            double ex = 0.0, ey = 0.0;
            for (int pos = 0; pos < (int) (sr * 4.0); pos += bloco)
            {
                for (auto& v : x) v = 0.1f * (rng.nextFloat() * 2.0f - 1.0f);
                r.process (x.data(), nullptr, l.data(), d.data(), bloco, aj);
                if (pos > (int) (sr * 2.0))
                    for (int i = 0; i < bloco; ++i) { ex += (double) x[(size_t) i] * x[(size_t) i]; ey += (double) l[(size_t) i] * l[(size_t) i]; }
            }
            std::printf ("Reverb sozinho, modo %d, Tamanho %.0f %%: o que sai contra o que entra (ruído) %+.1f dB\n", modo, tam * 100.0f, 10.0 * std::log10 (ey / ex));
        }
        {
            // Trocar de modo a tocar (Hall -> Ambiente a 1 s -> Sala a 2 s): onde está o maior salto.
            fx::ReverbAlgoritmico r;
            r.prepare (sr, bloco);
            fx::ReverbAlgoritmico::Ajustes aj;
            std::vector<float> x ((size_t) (sr * 3.0)), l (x.size()), d (x.size());
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            {
                const double t = (double) pos / sr;
                aj.modo = t < 1.0 ? 0 : t < 2.0 ? 2 : 1;
                r.process (x.data() + pos, nullptr, l.data() + pos, d.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), aj);
            }
            double pior = 0.0; size_t onde = 0;
            for (size_t i = 2; i < l.size(); ++i)
            {
                const double d2 = std::abs ((double) l[i] - 2.0 * l[i - 1] + l[i - 2]);
                if ((double) i / sr > 0.6 && d2 > pior) { pior = d2; onde = i; }
            }
            std::printf ("Troca: maior salto %.5f aos %.4f s; amostras:", pior, (double) onde / sr);
            for (size_t i = onde - 4; i < onde + 4; ++i) std::printf (" %.4f", l[i]);
            std::printf ("\n");
        }
        // A resposta a um impulso de cada modo (Tamanho a meio): energia em janelas de 50 ms.
        for (int modo = 0; modo < fx::ReverbAlgoritmico::numModos; ++modo)
        {
            fx::ReverbAlgoritmico r;
            r.prepare (sr, bloco);
            fx::ReverbAlgoritmico::Ajustes aj;
            aj.modo = modo;
            std::vector<float> x ((size_t) (sr * 3.0), 0.0f), l (x.size()), d (x.size());
            x[0] = 1.0f;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                r.process (x.data() + pos, nullptr, l.data() + pos, d.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), aj);
            const size_t w = (size_t) (sr * 0.05);
            std::printf ("Impulso, modo %d (dB por 50 ms):", modo);
            for (size_t pos = 0; pos + w <= (size_t) (sr * 1.5); pos += w)
            {
                double e = 0.0;
                for (size_t k = pos; k < pos + w; ++k) e += (double) l[k] * l[k];
                std::printf (" %.0f", 10.0 * std::log10 (e + 1.0e-30));
            }
            std::printf ("\n");
        }
        for (float mistura : { 20.0f, 50.0f, 100.0f })
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            auto liga = [&] (const char* id, float v) { auto* q = dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (id)); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            liga ("gate_on", 0.0f);
            liga ("reverb_on", 1.0f);
            liga ("reverb_mix", mistura);
            p.prepareToPlay (sr, bloco);
            const auto fr = sintetica::frase (sr);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double frase = 0.0, cauda = 0.0, fim = 0.0, logo = 0.0;
            for (int pos = 0; pos < (int) (sr * 3.2); pos += bloco)
            {
                buf.clear();
                if (pos + bloco <= (int) (sr * 2.0))
                    buf.copyFrom (0, 0, fr, 0, pos, bloco);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                {
                    const double v = buf.getSample (0, i), t = (double) (pos + i) / sr;
                    if (t < 2.0) frase += v * v;
                    else if (t >= 2.1 && t < 3.1) cauda += v * v;
                    if (t >= 1.5 && t < 2.0) fim += v * v;
                    else if (t >= 2.05 && t < 2.55) logo += v * v;
                }
            }
            std::printf ("Processador, Mistura %.0f %%: logo depois (2,05 a 2,55 s) contra o fim da frase (1,5 a 2 s) %.1f dB\n", mistura, 10.0 * std::log10 ((logo + 1.0e-30) / (fim + 1.0e-30)));
            std::printf ("Processador, Mistura %.0f %%: cauda (2,1 a 3,1 s) contra a frase %.1f dB\n", mistura, 10.0 * std::log10 ((cauda + 1.0e-30) / (frase / 2.0 + 1.0e-30)));
        }
        {
            // O reverb sozinho no processador: com a Mistura a 50 %, a diferença entre ligado e desligado
            // (ruído constante) contra o som desligado.
            auto corre = [&] (bool on, float mix)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                auto liga = [&] (const char* id, float v) { auto* q = dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (id)); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
                liga ("gate_on", 0.0f);
                liga ("reverb_on", on ? 1.0f : 0.0f);
                liga ("reverb_mix", mix);
                p.prepareToPlay (sr, bloco);
                juce::Random rng (5);
                juce::AudioBuffer<float> buf (2, bloco);
                juce::MidiBuffer midi;
                std::vector<float> y;
                for (int pos = 0; pos < (int) (sr * 4.0); pos += bloco)
                {
                    buf.clear();
                    for (int i = 0; i < bloco; ++i) buf.setSample (0, i, 0.05f * (rng.nextFloat() * 2.0f - 1.0f));
                    p.processBlock (buf, midi);
                    for (int i = 0; i < bloco; ++i) y.push_back (buf.getSample (0, i));
                }
                return y;
            };
            const auto seco = corre (false, 0.0f);
            for (float mix : { 20.0f, 50.0f, 100.0f })
            {
                const auto com = corre (true, mix);
                double ew = 0.0, ed = 0.0;
                for (size_t i = (size_t) (sr * 2.5); i < com.size(); ++i)
                {
                    const double w = com[i] - seco[i] * (2.0 * (1.0 - mix * 0.004)) / 2.0;
                    ew += w * w;
                    ed += (double) seco[i] * seco[i];
                }
                std::printf ("Processador, ruído constante, Mistura %.0f %%: o reverb contra o som sem reverb %+.1f dB\n", mix, 10.0 * std::log10 (ew / ed));
            }
        }
        return 0;
    }

    if (argc >= 2 && juce::String (argv[1]) == "--bancada-acordes")
    {
        if (argc >= 3)
        {
            for (int semente = 1; semente <= 4; ++semente)
                for (const auto& f : bancada::formas())
                    if (juce::String (f.nome) == argv[2])
                        bancada::mostra (f.notas, 48000.0, semente);
            return 0;
        }
        const auto r = bancada::mede (48000.0, 3, true);
        std::printf ("Acordes certos: limpo %d/%d, distorcido %d/%d\n", r.certosLimpo, r.total, r.certosDistorcido, r.total);
        return 0;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--volume")
    {
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        for (int a = 2; a < argc; ++a)
        {
            const auto ficheiro = juce::File::getCurrentWorkingDirectory().getChildFile (argv[a]);
            std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (ficheiro));
            if (leitor == nullptr)
            {
                std::printf ("Não deu para ler %s\n", ficheiro.getFullPathName().toRawUTF8());
                return 1;
            }
            juce::AudioBuffer<float> b ((int) leitor->numChannels, (int) leitor->lengthInSamples);
            leitor->read (&b, 0, b.getNumSamples(), 0, true, true);
            std::printf ("%7.1f  %s\n", sintetica::volumeK (b, 0, leitor->sampleRate), ficheiro.getFileName().toRawUTF8());
        }
        return 0;
    }

    // BactoneTeste --perfil id=valor ...: processa a frase sintética 10 vezes com esses parâmetros (para
    // medir com um perfilador, ex. valgrind --tool=callgrind) e diz o tempo por bloco de 256.
    if (argc >= 2 && juce::String (argv[1]) == "--perfil")
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, 256);
        for (int a = 2; a < argc; ++a)
        {
            const auto arg = juce::String (argv[a]);
            if (auto* q = p.params.getParameter (arg.upToFirstOccurrenceOf ("=", false, false)))
                q->setValueNotifyingHost (q->convertTo0to1 (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
        }
        p.prepareToPlay (sr, 256);
        processaFrase (p, sr, 256);
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int k = 0; k < 10; ++k)
            processaFrase (p, sr, 256);
        const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        std::printf ("%.1f us por bloco de 256\n", s / (10.0 * std::ceil (6.0 * sr / 256)) * 1.0e6);
        return 0;
    }

    // BactoneTeste.exe --sintetica di.wav: grava a guitarra sintética dos testes (para o --processa).
    if (argc >= 3 && juce::String (argv[1]) == "--sintetica")
    {
        const auto destino = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        const bool ok = gravaWav (destino, sintetica::frase (sr), sr);
        std::printf ("%s %s\n", ok ? "Guitarra sintética gravada em" : "Não deu para gravar", destino.getFullPathName().toRawUTF8());
        return ok ? 0 : 1;
    }

    // BactoneTeste.exe --atualiza-presets pasta: faz aos presets dessa pasta o que o programa
    // faz quando abre (v0.96: tira os de fábrica intactos), e diz quais tirou.
    if (argc >= 3 && juce::String (argv[1]) == "--atualiza-presets")
    {
        BactoneProcessor p;
        p.presets.setFolder (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        const auto nomes = p.presets.retiraFabrica();
        std::printf ("Presets de fábrica retirados: %d\n", nomes.size());
        for (const auto& nome : nomes)
            std::printf ("  %s\n", nome.toRawUTF8());
        return 0;
    }

    // BactoneTeste.exe --biblioteca [pastaNam pastaIr]: mede quanto demora a ler a biblioteca
    // (por omissão a de Documentos\Tonedraw) e a montar as listas do Palco. Só lê.
    if (argc >= 2 && juce::String (argv[1]) == "--biblioteca")
    {
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        const auto nam = argc >= 3 ? cwd.getChildFile (argv[2]) : biblioteca::pastaNam();
        const auto ir = argc >= 4 ? cwd.getChildFile (argv[3]) : biblioteca::pastaIr();
        auto agora = [] { return juce::Time::getMillisecondCounterHiRes(); };
        std::vector<biblioteca::Modelo> modelos;
        for (int vez = 1; vez <= 2; ++vez)
        {
            const auto t0 = agora();
            modelos = biblioteca::modelosNam (nam);
            const auto t1 = agora();
            const auto lista = biblioteca::irs (ir);
            const auto t2 = agora();
            std::printf ("%s vez: %d modelos NAM em %.0f ms, %d IR em %.0f ms\n", vez == 1 ? "Primeira" : "Segunda",
                         (int) modelos.size(), t1 - t0, (int) lista.size(), t2 - t1);
        }
        std::map<juce::String, int> porPasta, porCabine;
        for (const auto& m : modelos)
        {
            ++porPasta[m.pastas.joinIntoString (juce::String::fromUTF8 (" › "))];
            ++porCabine[m.tipo.isEmpty() ? juce::String ("(sem tipo)") : m.tipo];
        }
        std::printf ("%d pastas com modelos. Tipos:", (int) porPasta.size());
        for (const auto& [tipo, n] : porCabine)
            std::printf (" %s %d", tipo.toRawUTF8(), n);
        std::printf ("\n");
        for (const auto& [pasta, n] : porPasta)
            if (pasta.startsWith ("Fender"))
                std::printf ("  %s: %d\n", pasta.toRawUTF8(), n);

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->setLibraryFolders (nam, ir);
        const auto t0 = agora();
        const auto amp = stage->ampMenu (0);
        const auto t1 = agora();
        const auto cab = stage->cabMenu();
        const auto t2 = agora();
        auto doTopo = [] (const juce::PopupMenu& menu)
        {
            juce::StringArray nomes;
            for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                if (it.getItem().subMenu != nullptr)
                    nomes.add (it.getItem().text);
            return nomes.joinIntoString (", ");
        };
        std::printf ("Lista do amp em %.0f ms (submenus: %s)\n", t1 - t0, doTopo (amp.menu).toRawUTF8());
        std::printf ("Lista da cabine em %.0f ms (submenus: %s)\n", t2 - t1, doTopo (cab.menu).toRawUTF8());
        return 0;
    }

    // BactoneTeste.exe --captura janela.png [largura altura]: desenha a janela para um PNG.
    // BactoneTeste.exe --od-volumes: o volume do Overdrive (Nível 5) em relação ao som sem pedal,
    // nos modos de díodos, por díodo e Drive, e com os Graves a 0 e a 10 (para as tabelas de acerto).
    if (argc >= 2 && juce::String (argv[1]) == "--od-volumes")
    {
        auto volumeDe = [&] (std::function<void (BactoneProcessor&)> configura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
        };
        const double semPedal = volumeDe ([] (BactoneProcessor&) {});
        for (int alim = 0; alim < 2; ++alim)
        for (int voz = 0; voz < BactoneProcessor::odVoiceNames.size(); ++voz)
            for (int diodo = 0; diodo < (fx::Overdrive::modoDiodos (voz) ? 4 : 1); ++diodo)
            {
                std::printf ("%s voz %d díodo %d:", alim == 0 ? "9 V" : "18 V", voz, diodo);
                for (const float drive : { 0.0f, 2.5f, 5.0f, 7.5f, 10.0f })
                    std::printf (" %+6.2f", volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                 liga (p, "od_supply", (float) alim);
                                                                                 liga (p, "od_diode", (float) diodo); liga (p, "od_drive", drive); }) - semPedal);
                if (diodo == 0 && alim == 0)
                {
                    std::printf ("   graves 0 / 10 (Drive 2,5 e 7,5, contra os Graves 5):");
                    for (const float graves : { 0.0f, 10.0f })
                        for (const float drive : { 2.5f, 7.5f })
                        {
                            auto v = [&] (float g) { return volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                              liga (p, "od_drive", drive); liga (p, "od_bass", g); }); };
                            std::printf (" %+6.2f", v (graves) - v (5.0f));
                        }
                }
                std::printf ("\n");
            }
        return 0;
    }

    // BactoneTeste.exe --pintura [n]: quanto demora a pintar o Palco e a lista dos modelos NAM
    // com n modelos (por omissão 600), a 1400x820. A pintura corre na thread da interface, mas
    // tira CPU ao áudio se for pesada.
    if (argc >= 2 && juce::String (argv[1]) == "--pintura")
    {
        const int quantos = argc >= 3 ? juce::String (argv[2]).getIntValue() : 600;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        const auto pastaNam = pastaJanela().getChildFile ("NAM");
        for (int k = 0; k < quantos; ++k)
            criaModeloNam (pastaNam.getChildFile ("Pasta " + juce::String (k % 12)).getChildFile ("Modelo " + juce::String (k) + ".nam"),
                           "Modelo " + juce::String (k), "amp");
        auto* e = dynamic_cast<BactoneEditor*> (editor.get());
        e->getStageView()->setLibraryFolders (pastaNam, pastaJanela().getChildFile ("IR"));
        auto mede = [&] (juce::Component& c, juce::Rectangle<int> zona, int vezes)
        {
            c.createComponentSnapshot (zona);   // aquece
            const auto inicio = juce::Time::getHighResolutionTicks();
            for (int k = 0; k < vezes; ++k)
                c.createComponentSnapshot (zona);
            return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / vezes * 1000.0;
        };
        std::printf ("Palco inteiro: %.2f ms por pintura\n", mede (*editor, editor->getLocalBounds(), 20));
        std::printf ("Palco, um mosaico (200x120): %.2f ms\n", mede (*editor, { 300, 300, 200, 120 }, 50));
        // O temporizador da janela (20 vezes por segundo): quanto custa cada volta, sem pintar.
        {
            const auto inicio = juce::Time::getHighResolutionTicks();
            for (int k = 0; k < 200; ++k)
                e->getStageView()->refresh (tuner::Reading(), {}, {}, {});
            std::printf ("Atualização do Palco (20 vezes por segundo): %.3f ms por volta\n",
                         juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / 200 * 1000.0);
        }
        const auto inicio = juce::Time::getHighResolutionTicks();
        e->getStageView()->openPanel ("NAM");
        std::printf ("Abrir a lista dos modelos (%d): %.1f ms\n", quantos,
                     juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) * 1000.0);
        std::printf ("Lista dos modelos inteira: %.2f ms por pintura\n", mede (*editor, editor->getLocalBounds(), 20));
        std::printf ("Lista dos modelos, uma linha (1000x40): %.2f ms\n", mede (*editor, { 350, 300, 1000, 40 }, 50));
        // O rato a passar por cima da lista e do Palco: quantas pinturas pede.
        return 0;
    }

    // BactoneTeste.exe --desenho [segundos [silencio]]: quanto custa desenhar o ecrã novo a 1600x940
    // (software renderer). Sem segundos: 300 pinturas inteiras e as zonas que mudam sozinhas. Com
    // segundos: a janela a sério (precisa de ecrã; em Linux, xvfb-run), com o áudio a correr em tempo
    // real (a guitarra sintética, ou silêncio), e o CPU do processo nesse tempo (com e sem janela,
    // para tirar o do áudio: --desenho 10 [silencio] sem-janela).
    if (argc >= 2 && juce::String (argv[1]) == "--desenho")
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* e = dynamic_cast<BactoneEditor*> (editor.get());
        if (argc < 3)
        {
            auto mede = [&] (juce::Rectangle<int> zona, int vezes)
            {
                editor->createComponentSnapshot (zona);   // aquece
                const auto inicio = juce::Time::getHighResolutionTicks();
                for (int k = 0; k < vezes; ++k)
                    editor->createComponentSnapshot (zona);
                return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / vezes * 1000.0;
            };
            std::printf ("Ecrã inteiro (1600x940): %.2f ms por pintura (300 pinturas)\n", mede (editor->getLocalBounds(), 300));
            auto* stage = e->getStageView();
            for (const char* id : { "AFINADOR", "TAP", "OUTPUT" })
            {
                const auto r = stage->getTileBounds (id) + stage->getPosition();
                std::printf ("  %s (%dx%d): %.3f ms\n", id, r.getWidth(), r.getHeight(), mede (r, 300));
            }
            const juce::Rectangle<int> barra (0, editor->getHeight() - 60, editor->getWidth() / 2, 60);
            std::printf ("  barra de baixo, à esquerda (%dx%d): %.3f ms\n", barra.getWidth(), barra.getHeight(), mede (barra, 300));
            return 0;
        }
        const double segundos = juce::String (argv[2]).getDoubleValue();
        bool silencio = false, semJanela = false;
        for (int a = 3; a < argc; ++a)
        {
            silencio = silencio || juce::String (argv[a]) == "silencio";
            semJanela = semJanela || juce::String (argv[a]) == "sem-janela";
        }
        if (! semJanela)
        {
            editor->addToDesktop (0);
            editor->setVisible (true);
        }
        // O áudio em tempo real, noutra thread (como a placa de som): os medidores e o afinador mexem.
        std::atomic<bool> parar { false };
        std::thread audio ([&]
        {
            const auto frase = sintetica::frase (sr);
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            int pos = 0;
            auto proxima = std::chrono::steady_clock::now();
            while (! parar)
            {
                b.clear();
                if (! silencio)
                    for (int i = 0; i < bloco; ++i)
                        b.setSample (0, i, frase.getSample (0, (pos + i) % frase.getNumSamples()));
                pos += bloco;
                p.processBlock (b, m);
                proxima += std::chrono::microseconds ((long long) (1.0e6 * bloco / sr));
                std::this_thread::sleep_until (proxima);
            }
        });
        struct Fim : juce::Timer { void timerCallback() override { stopTimer(); juce::MessageManager::getInstance()->stopDispatchLoop(); } } fim;
        fim.startTimer ((int) (segundos * 1000.0));
        const auto cpu0 = std::clock();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        juce::MessageManager::getInstance()->runDispatchLoop();
        const double cpu = (double) (std::clock() - cpu0) / CLOCKS_PER_SEC, real = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        parar = true;
        audio.join();
        std::printf ("%s, %s: CPU do processo %.1f %% de um núcleo (%.2f s em %.1f s)\n", semJanela ? "Sem janela" : "Com janela",
                     silencio ? "silêncio" : "a tocar", 100.0 * cpu / real, cpu, real);
        editor->removeFromDesktop();
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--captura")
    {
        BactoneProcessor::fuzzDisponivel = false;   // as capturas mostram o programa como sai
        BactoneProcessor::flangerDisponivel = false;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        if (argc >= 6 && juce::String (argv[5]) == "--midi-learn")
        {
            // Para ver o MIDI learn: o Gain à espera e o Drive do fuzz com um CC aprendido.
            p.setMidiLearnFile (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GFI captura midi.xml"));
            p.startMidiLearn ("fuzz_drive");
            p.applyLearnedMidi (false, 71, 64);
            p.startMidiLearn ("gain");
        }
        juce::File bibliotecaCaptura;   // com --nam-exemplos, a pasta dos modelos de exemplo
        // --lingua en|pt: a língua da captura (sem isso, português).
        // --nomes pt: os pedais e os parâmetros em português (a preferência do menu Estilo).
        for (int a = 5; a + 1 < argc; ++a)
        {
            if (juce::String (argv[a]) == "--lingua")
                lingua::fixa (lingua::doCodigo (argv[a + 1], lingua::Lingua::pt));
            if (juce::String (argv[a]) == "--nomes")
                lingua::fixaNomesEmPortugues (juce::String (argv[a + 1]).startsWith ("pt"));
        }
        // --ligados: alguns pedais ligados.
        for (int a = 5; a < argc; ++a)
        {
            if (juce::String (argv[a]) == "--afinador" || juce::String (argv[a]) == "--estrobo")
            {
                // O afinador ligado, em standard, a ouvir um Mi grave 12 cents abaixo.
                liga (p, "tuner_on", 1);
                liga (p, "tuner_tuning", 1);
                p.params.state.setProperty ("afinadorEstrobo", juce::String (argv[a]) == "--estrobo", nullptr);
                juce::AudioBuffer<float> b (2, bloco);
                juce::MidiBuffer m;
                for (int pos = 0; pos < (int) (0.4 * sr); pos += bloco)
                {
                    b.clear();
                    for (int i = 0; i < bloco; ++i)
                        b.setSample (0, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 81.84 * (pos + i) / sr));
                    p.processBlock (b, m);
                }
            }
            if (juce::String (argv[a]) == "--entrada-alta")
            {
                // Uma guitarra a chegar perto de 0 dBFS, para ver o medidor de entrada a avisar.
                juce::AudioBuffer<float> b (2, bloco);
                juce::MidiBuffer m;
                for (int pos = 0; pos < (int) (0.2 * sr); pos += bloco)
                {
                    b.clear();
                    for (int i = 0; i < bloco; ++i)
                        b.setSample (0, i, 0.97f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (pos + i) / sr));
                    p.processBlock (b, m);
                }
            }
            // --param id=valor: um parâmetro com um valor (para as capturas do site).
            if (juce::String (argv[a]) == "--param" && a + 1 < argc)
            {
                const juce::String par (argv[a + 1]);
                const auto id = par.upToFirstOccurrenceOf ("=", false, false);
                // Um id que não existe rebentava (liga com um parâmetro nulo): diz qual e sai.
                if (! par.contains ("=") || p.params.getParameter (id) == nullptr)
                {
                    std::printf ("Parâmetro desconhecido: %s\n", id.toRawUTF8());
                    return 1;
                }
                liga (p, id.toRawUTF8(), par.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
            }
            // --ordem "FRENTE,...|LOOP,...": a ordem do som dos pedais (v0.34: um pedal na outra fila).
            if (juce::String (argv[a]) == "--ordem" && a + 1 < argc)
            {
                const auto ordem = juce::String::fromUTF8 (argv[a + 1]);
                juce::StringArray frente, loop;
                frente.addTokens (ordem.upToFirstOccurrenceOf ("|", false, false), ",", {});
                loop.addTokens (ordem.fromFirstOccurrenceOf ("|", false, false), ",", {});
                p.setPedalOrders (frente, loop);
            }
            // --maquete: o estado da maquete do aspeto (docs/ui/estudo-aspeto-2026-12/maquetes/final.html),
            // para pôr a captura ao lado dela: o preset, os pedais ligados, as IR dos três canais e o
            // tempo (os patches põem-se mais abaixo, com a janela aberta). Nomes inventados, sem marcas.
            if (juce::String (argv[a]) == "--maquete")
            {
                p.presets.escreveFabricaAntiga();   // (sem os de fábrica não havia o que carregar)
                p.presets.load ("Crunch Classico");   // («Classic Crunch» em inglês)
                for (auto id : { "oct_on", "boost_on", "geq_on", "trem_on" })
                    liga (p, id, 0);
                for (auto id : { "comp_on", "od_on", "chorus_on", "delay_on", "reverb_on", "met_on" })
                    liga (p, id, 1);
                liga (p, "met_bpm", 120);
                liga (p, "met_level", -40);
                const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste captura IR");
                pasta.createDirectory();
                const char* nomes[] = { "2x12 Open back", "4x12 Closed", "4x12 Dark" };
                for (int c = 0; c < 3; ++c)
                {
                    juce::AudioBuffer<float> ir (1, 256);
                    for (int i = 0; i < 256; ++i)
                        ir.setSample (0, i, 0.5f * std::exp (-0.05f * (float) i) * (i % 2 == 0 ? 1.0f : -0.6f));
                    const auto f = pasta.getChildFile (juce::String (nomes[c]) + ".wav");
                    gravaWav (f, ir, 48000.0);
                    p.loadImpulseResponse (c, f);
                }
            }
            // --ir-nome "Greenback 2x12": uma IR com esse nome no canal escolhido (a coluna segue-a).
            if (juce::String (argv[a]) == "--ir-nome" && a + 1 < argc)
            {
                const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste captura IR");
                pasta.createDirectory();
                const auto f = pasta.getChildFile (juce::String::fromUTF8 (argv[a + 1]) + ".wav");
                f.deleteFile();
                juce::WavAudioFormat wav;
                if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), 48000.0, 1, 24, {}, 0)); w != nullptr)
                {
                    juce::AudioBuffer<float> ir (1, 256);
                    for (int i = 0; i < 256; ++i)
                        ir.setSample (0, i, 0.5f * std::exp (-0.05f * (float) i) * (i % 2 == 0 ? 1.0f : -0.6f));
                    w->writeFromAudioSampleBuffer (ir, 0, 256);
                }
                p.loadImpulseResponse ((int) p.params.getRawParameterValue ("amp")->load(), f);
            }
            // --looper: o looper a sobrepor a 2.ª camada (com o modo de um só botão ligado).
            if (juce::String (argv[a]) == "--looper")
            {
                liga (p, "loop_1btn", 1);
                juce::AudioBuffer<float> b (2, bloco);
                juce::MidiBuffer m;
                auto toca = [&] (double s)
                {
                    for (int pos = 0; pos < (int) (s * sr); pos += bloco)
                    {
                        for (int i = 0; i < bloco; ++i)
                            b.setSample (0, i, 0.2f * (float) std::sin (0.03 * (pos + i)));
                        p.processBlock (b, m);
                    }
                };
                p.looper.press();
                toca (4.0);
                p.looper.press();
                toca (2.6);
                p.looper.press();
                toca (0.5);
            }
            if (juce::String (argv[a]) == "--ligados")
            {
                liga (p, "amp", 1);
                liga (p, "od_on", 1);
                liga (p, "reverb_on", 1);
                liga (p, "oct_on", 1);
                liga (p, "oct_mode", 1);
                liga (p, "delay_on", 1);
            }
            if (juce::String (argv[a]) == "--todos-ligados")
                for (auto id : { "comp_on", "oct_on", "od_on", "boost_on", "geq_on", "chorus_on", "trem_on", "delay_on", "reverb_on" })
                    liga (p, id, 1);
            if (juce::String (argv[a]) == "--nam-exemplos")
            {
                // Modelos NAM de exemplo: o Clean precisa de cabine, o Crunch (o escolhido) já a
                // traz e o do Lead não diz.
                const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste captura NAM");
                pasta.deleteRecursively();   // sem restos de capturas antigas
                juce::String erro;
                // Nomes inventados, sem marcas: estas capturas vão para o site.
                p.loadNamModel (0, criaModeloNam (pasta.getChildFile ("tweed.nam"), "Tweed Clean", "amp", "Tweed"), erro);
                p.loadNamModel (1, criaModeloNam (pasta.getChildFile ("brit59.nam"), "Brit 59 4x12", "amp_cab", "Brit"), erro);
                p.loadNamModel (2, criaModeloNam (pasta.getChildFile ("lead.nam"), "High Gain Lead", ""), erro);
                // Mais uns, em pastas, para a lista dos modelos (--painel NAM).
                for (const auto* nome : { "Brit 800 Crunch", "Brit 800 Lead", "Brit 900 Hi Gain" })
                    criaModeloNam (pasta.getChildFile ("Brit").getChildFile (nome + juce::String (".nam")), nome, "amp", "Brit");
                for (const auto* nome : { "Modern Clean", "Modern Lead", "Modern 120", "Boutique Studio Head + 2x12 BMD G3 T5M5B5 Vol7 P5 BF A1" })
                    criaModeloNam (pasta.getChildFile ("Modern").getChildFile (nome + juce::String (".nam")), nome, "amp", "Modern");
                // E umas IR, com os nomes sem marcas (só se listam, não se carregam).
                for (const auto* nome : { "Californian 2x12 SM57 Cap Edge", "Californian 2x12 Ribbon Room", "Small Combo 1x8",
                                          "Single Speaker 1x12 Condenser 421 Blend Position 3 Off Axis" })
                {
                    const auto f = pasta.getChildFile ("Colunas").getChildFile (nome + juce::String (".wav"));
                    f.getParentDirectory().createDirectory();
                    f.replaceWithText ("uma IR");
                }
                bibliotecaCaptura = pasta;
                liga (p, "amp", 1);
            }
        }
        // --canal N: o canal que toca (0 Clean, 1 Crunch, 2 Lead; v0.53, para as caras dos amps).
        for (int a = 5; a + 1 < argc; ++a)
            if (juce::String (argv[a]) == "--canal")
                liga (p, "amp", (float) juce::String (argv[a + 1]).getIntValue());
        auto editor = abreEditor (p);
        if (argc >= 5)
            editor->setSize (juce::String (argv[3]).getIntValue(), juce::String (argv[4]).getIntValue());
        std::unique_ptr<atualizacao::Janela> janelaAtualizar;   // com --atualizar pergunta|progresso|erro
        if (auto* e = dynamic_cast<BactoneEditor*> (editor.get()))
        {
            if (bibliotecaCaptura != juce::File())
                e->getStageView()->setLibraryFolders (bibliotecaCaptura, bibliotecaCaptura);
            for (int a = 5; a + 1 < argc; ++a)   // (o esquema antes dos painéis: as listas tomam as cores ao abrir)
                if (juce::String (argv[a]) == "--ambiente" || juce::String (argv[a]) == "--tema")
                    e->getStageView()->setAmbiente (argv[a + 1]);
            for (int a = 5; a + 1 < argc; ++a)   // --painel DELAY: abre o painel desse efeito
                if (juce::String (argv[a]) == "--painel")
                {
                    const auto chave = juce::String::fromUTF8 (argv[a + 1]);
                    e->getStageView()->openPanel (chave);
                }
            for (int a = 5; a < argc; ++a)
            {
                // --ajuda: com a caixa da ajuda do painel aberta; --poupanca: com a poupança de CPU.
                if (juce::String (argv[a]) == "--ajuda" && e->getStageView()->getPanel() != nullptr)
                    e->getStageView()->getPanel()->abreAjuda();
                if (juce::String (argv[a]) == "--poupanca")
                    e->getStageView()->setPoupanca (true);
            }
            for (int a = 5; a < argc; ++a)
            {
                // --ambiente ambar|grafite|creme: o ambiente das cores; --abre DELAY: esse pedal nas
                // propriedades (em baixo); --gravar: a caixa de gravar o patch.
                if ((juce::String (argv[a]) == "--ambiente" || juce::String (argv[a]) == "--tema") && a + 1 < argc)
                    e->getStageView()->setAmbiente (argv[a + 1]);
                // --fundo liso|madeira|metal (v0.83).
                if (juce::String (argv[a]) == "--fundo" && a + 1 < argc)
                    e->getStageView()->setFundo (argv[a + 1]);
                if (juce::String (argv[a]) == "--abre" && a + 1 < argc)
                {
                    // (--abre COLUNA: o painel da coluna, v0.53)
                    if (juce::String (argv[a + 1]) == "COLUNA")
                        e->getStageView()->abreColuna (true);
                    else
                        e->getStageView()->abrePropriedades (juce::String::fromUTF8 (argv[a + 1]));
                }
                // --lado 0..2 (presets, NAM, IR) ou «recolhido»: o painel do lado (v0.67).
                if (juce::String (argv[a]) == "--lado" && a + 1 < argc)
                {
                    // (21/12/2026: o painel do lado é a página do separador BIBLIOTECA; «recolhido» é o RIG)
                    if (juce::String (argv[a + 1]) == "recolhido")
                        e->getStageView()->mostraBiblioteca (false);
                    else
                    {
                        e->getStageView()->mostraBiblioteca (true);
                        e->getStageView()->getPainelLado().setSeparador (juce::String (argv[a + 1]).getIntValue());
                    }
                }
                if (juce::String (argv[a]) == "--gravar")
                    e->getStageView()->abreGravar();
                // --amp classico|longe: o aspeto do amp e da coluna (v0.38; sem isto, o de origem, ao longe).
                if (juce::String (argv[a]) == "--amp" && a + 1 < argc)
                    e->getStageView()->setVistaAmp (argv[a + 1]);
                // --pot arco,led: o estilo dos potenciómetros do amp e o dos pedais (v0.37).
                if (juce::String (argv[a]) == "--pot" && a + 1 < argc)
                {
                    const juce::String pots (argv[a + 1]);
                    e->getStageView()->setEstiloPot (true, pots.upToFirstOccurrenceOf (",", false, false));
                    e->getStageView()->setEstiloPot (false, pots.fromFirstOccurrenceOf (",", false, false));
                }
                // --atualizar botao|nova: o botão «Procurar atualização» do rodapé, como no programa (nova:
                // com uma versão à espera).
                if (juce::String (argv[a]) == "--atualizar" && a + 1 < argc
                    && (juce::String (argv[a + 1]) == "botao" || juce::String (argv[a + 1]) == "nova"))
                {
                    auto* s = e->getStageView();
                    s->instalaAtualizacao = [] (const atualizacao::Publicada&, const juce::File&) { return juce::Result::ok(); };
                    if (juce::String (argv[a + 1]) == "nova")
                    {
                        atualizacao::Publicada pub;
                        pub.numero = 99;
                        pub.versao = "0.61";
                        s->verificaVersao.finge (pub);
                    }
                    s->atualizaBotaoDaVersao();
                }
                // --atualizar pergunta|progresso|erro: a janela da atualização por cima do Palco.
                else if (juce::String (argv[a]) == "--atualizar" && a + 1 < argc)
                {
                    atualizacao::Publicada pub;
                    pub.numero = 99;
                    pub.versao = "0.28.0";
                    janelaAtualizar = std::make_unique<atualizacao::Janela> (pub, juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste captura atualizar"));
                    e->getStageView()->addAndMakeVisible (*janelaAtualizar);
                    janelaAtualizar->setBounds (e->getStageView()->getLocalBounds());
                    if (juce::String (argv[a + 1]) == "progresso")
                        janelaAtualizar->mostraProgresso (6 * 1024 * 1024 + 300 * 1024, 15 * 1024 * 1024);
                    if (juce::String (argv[a + 1]) == "erro")
                        janelaAtualizar->mostraErro (juce::String::fromUTF8 ("Sem ligação ao tonedraw.com. Confirma a rede e tenta outra vez."));
                }
                // --primeira-vez vazia|meio: a lista "Ligar a guitarra" (vazia: sem placa nem modelos;
                // meio: uma placa sem ASIO e com latência alta, e modelos na biblioteca).
                if (juce::String (argv[a]) == "--primeira-vez" && a + 1 < argc)
                {
                    auto* s = e->getStageView();
                    const bool meio = juce::String (argv[a + 1]) == "meio";
                    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste captura primeira vez");
                    pasta.deleteRecursively();
                    pasta.getChildFile ("NAM").createDirectory();
                    s->setChecklistFile (pasta.getChildFile ("PrimeiraVez.txt"));
                    if (! meio)
                        s->setLibraryFolders (pasta.getChildFile ("NAM"), pasta.getChildFile ("IR"));
                    s->estadoDaPlaca = [meio]
                    {
                        stage::PrimeiraVez::Placa placa;
                        if (meio)
                        {
                            placa.escolhida = true;
                            placa.nome = "USB Audio";
                            placa.tipo = "Windows Audio";
                            placa.haAsio = true;
                            placa.entradas = 1;
                            placa.saidas = 2;
                            placa.latenciaMs = 23.4;
                        }
                        return placa;
                    };
                    s->setAudioSettingsAction ([] {});
                    s->openChecklist();
                }
                if (juce::String (argv[a]) == "--afinador" || juce::String (argv[a]) == "--estrobo")
                    e->getStageView()->setTunerOpen (true);   // o ecrã inteiro só abre pelo AJUSTAR
                if (juce::String (argv[a]) == "--live")   // v0.90: o Live mode (o aspeto da maquete D5)
                    e->getStageView()->setConcertMode (true);
            }
        }
        // A janela atualiza-se a 20 Hz: deixa passar uma atualização, para a captura mostrar o
        // estado verdadeiro (o medidor de entrada, os modelos NAM, os detalhes dos pedais).
        // (Três voltas: com uma só, o ecrã inteiro do afinador às vezes ainda não tinha aberto.)
        for (int volta = 0; volta < 3; ++volta)
        {
            juce::Thread::sleep (volta == 0 ? 120 : 60);
            juce::Timer::callPendingTimersSynchronously();
        }
        // --maquete: os quatro patches da maquete, com o segundo a tocar.
        for (int a = 5; a < argc; ++a)
            if (juce::String (argv[a]) == "--maquete")
                if (auto* e = dynamic_cast<BactoneEditor*> (editor.get()))
                {
                    juce::StringArray nomes { "Clean Chords", "Crunch Riff", "Lead Solo", "Ambient Pad" };
                    while (nomes.size() < 8)
                        nomes.add ({});
                    e->getStageView()->getFilaPatches().set (nomes, 1);
                }
        auto imagem = editor->createComponentSnapshot (editor->getLocalBounds());
        // --menu: desenha por cima a lista do botão Opções, como o JUCE a desenharia (v0.81).
        for (int a = 5; a < argc; ++a)
            if (juce::String (argv[a]) == "--menu")
                if (auto* e = dynamic_cast<BactoneEditor*> (editor.get()))
                {
                    auto* s = e->getStageView();
                    auto& aspeto = s->getMenuLook();
                    auto menu = s->styleMenu().menu;
                    struct Linha { const juce::PopupMenu::Item* item; int h; };
                    std::vector<Linha> linhas;
                    int largura = 0, altura = 0;
                    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    {
                        auto& item = it.getItem();
                        int w = 0, h = 0;
                        if (item.isSectionHeader)
                            h = 26;
                        else
                            aspeto.getIdealPopupMenuItemSize (item.text, item.isSeparator, -1, w, h);
                        largura = juce::jmax (largura, w);
                        altura += h;
                        linhas.push_back ({ &item, h });
                    }
                    const int borda = aspeto.getPopupMenuBorderSize();
                    juce::Graphics g (imagem);
                    const int x0 = 20, y0 = imagem.getHeight() - 70 - altura - 2 * borda;
                    g.setOrigin (x0, y0);
                    g.reduceClipRegion (0, 0, largura, altura + 2 * borda);   // (o fundo do menu pinta tudo o que lhe deixam)
                    aspeto.drawPopupMenuBackground (g, largura, altura + 2 * borda);
                    int y = borda;
                    int n = 0;
                    for (auto& l : linhas)
                    {
                        const juce::Rectangle<int> r (0, y, largura, l.h);
                        juce::Graphics::ScopedSaveState guarda (g);
                        if (l.item->isSectionHeader)
                            aspeto.drawPopupMenuSectionHeader (g, r, l.item->text);
                        else
                            aspeto.drawPopupMenuItem (g, r, l.item->isSeparator, l.item->isEnabled, n++ == 2, l.item->isTicked,
                                                      l.item->subMenu != nullptr, l.item->text, {}, nullptr, nullptr);
                        y += l.h;
                    }
                }
        juce::File destino (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        destino.deleteFile();
        juce::FileOutputStream saida (destino);
        juce::PNGImageFormat png;
        const bool ok = saida.openedOk() && png.writeImageToStream (imagem, saida);
        std::printf ("%s %s (%d x %d)\n", ok ? "Captura gravada em" : "Falhou a captura:", destino.getFullPathName().toRawUTF8(),
                     imagem.getWidth(), imagem.getHeight());
        return ok ? 0 : 1;
    }

    // BactoneTeste.exe --processa entrada.wav saida.wav [preset.bactone] [id=valor ...] [id=de:até[:segundos] ...]
    // Passa uma gravação (por exemplo uma DI do Gravar DI) pela cadeia toda e grava o resultado.
    // id=de:até muda o parâmetro aos poucos do início ao fim; com :segundos, vai e volta nesse
    // tempo (expr=0:100:1.5 com expr_mode=2 é o wah a ser mexido).
    // nam:modelo.nam, ir:coluna.wav e captura:pedal.nam carregam os modelos (ver o folha-audicao.py).
    // BactoneTeste --oitava-medidas [DI.wav]: só as medidas do Octaver (ataque, pureza, acordes,
    // mistura, corpo, seguimento, estalos, ruído, CPU), em todos os modos.
    // BactoneTeste --oitava-ouvir DI.wav pasta prefixo: a DI por cada modo à vista, com a oitava
    // abaixo e com a de cima (mistura por omissão), ao mesmo volume: <prefixo>-<modo>-abaixo.wav e -acima.wav.
    if (argc >= 2 && juce::String (argv[1]) == "--oitava-medidas")
    {
        const auto falhados = testeOitava::mede (sr, bloco, modosOitava (true), objetivosOitava (modosOitava (true)),
                                                 argc >= 3 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]) : juce::File());
        for (const auto& f : falhados)
            std::printf ("FALHA  %s\n", f.toRawUTF8());
        return 0;
    }
    // BactoneTeste --oitava-cru in.f32 out.f32 modo voz: float32 cru, mono, 48 kHz (para
    // medir à parte); voz: abaixo, acima, mistura (direto 80 %, oitava 60 %).
    if (argc >= 6 && juce::String (argv[1]) == "--oitava-cru")
    {
        juce::MemoryBlock dados;
        juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]).loadFileAsData (dados);
        std::vector<float> x (dados.getSize() / 4);
        std::memcpy (x.data(), dados.getData(), x.size() * 4);
        fx::Octaver o;
        o.prepare (sr);
        fx::Octaver::Vozes v;
        v.modo = (fx::Octaver::Mode) juce::String (argv[4]).getIntValue();
        const juce::String voz (argv[5]);
        if (voz == "abaixo") { v.abaixo = true; v.nivelAbaixo = 1.0f; v.direto = 0.0f; }
        else if (voz == "acima") { v.acima = true; v.nivelAcima = 1.0f; v.direto = 0.0f; }
        else v.abaixo = true;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), v);
        juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]).replaceWithData (x.data(), x.size() * 4);
        return 0;
    }
    if (argc >= 5 && juce::String (argv[1]) == "--oitava-ouvir")
    {
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (cwd.getChildFile (argv[2])));
        if (leitor == nullptr)
            return 1;
        const double taxa = leitor->sampleRate;
        juce::AudioBuffer<float> b (1, (int) leitor->lengthInSamples);
        leitor->read (&b, 0, b.getNumSamples(), 0, true, false);
        const std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        const auto pasta = cwd.getChildFile (argv[3]);
        pasta.createDirectory();
        for (const auto& m : modosOitava (false))
            for (int voz = 0; voz < 2; ++voz)
            {
                auto y = testeOitava::corre (taxa, 256, m, voz == 0 ? testeOitava::Voz::abaixoMistura : testeOitava::Voz::acimaMistura, x);
                // Todos ao mesmo volume (RMS de -20 dBFS).
                double s2 = 0.0;
                for (float v : y)
                    s2 += (double) v * v;
                const float g = (float) (0.1 / std::sqrt (std::max (1.0e-20, s2 / (double) y.size())));
                juce::AudioBuffer<float> out (1, (int) y.size());
                for (size_t i = 0; i < y.size(); ++i)
                    out.setSample (0, (int) i, juce::jlimit (-1.0f, 1.0f, y[i] * g));
                const auto nome = juce::String (argv[4]) + "-" + m.nome.toLowerCase().replaceCharacter (' ', '-')
                                                                   .replace (juce::String::fromUTF8 ("á"), "a").replace (juce::String::fromUTF8 ("é"), "e")
                                  + (voz == 0 ? "-abaixo.wav" : "-acima.wav");
                const auto f = pasta.getChildFile (juce::File::createLegalFileName (nome));
                f.deleteFile();
                juce::WavAudioFormat wav;
                auto stream = std::make_unique<juce::FileOutputStream> (f);
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), taxa, 1, 24, {}, 0));
                if (w == nullptr)
                    return 1;
                stream.release();
                w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
                std::printf ("%s\n", f.getFullPathName().toRawUTF8());
            }
        return 0;
    }

    if (argc >= 4 && juce::String (argv[1]) == "--processa")
    {
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        const juce::File entrada (cwd.getChildFile (argv[2])), saida (cwd.getChildFile (argv[3]));
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (entrada));
        if (leitor == nullptr)
        {
            std::printf ("Não deu para ler %s\n", entrada.getFullPathName().toRawUTF8());
            return 1;
        }
        const double taxa = leitor->sampleRate;
        const int n = (int) leitor->lengthInSamples, cauda = (int) (2.0 * taxa), blocoP = 512;

        BactoneProcessor p;
        struct Varrimento { juce::String id; float de, ate; double segundos; };   // segundos 0: uma rampa só
        std::vector<Varrimento> varrimentos;
        for (int a = 4; a < argc; ++a)
        {
            const juce::String arg (argv[a]);
            if (arg.containsChar ('='))
            {
                const auto id = arg.upToFirstOccurrenceOf ("=", false, false);
                if (p.params.getParameter (id) == nullptr)
                {
                    std::printf ("Parâmetro desconhecido: %s\n", id.toRawUTF8());
                    return 1;
                }
                const auto valor = arg.fromFirstOccurrenceOf ("=", false, false);
                juce::StringArray partes;
                partes.addTokens (valor, ":", {});
                if (partes.size() >= 2)
                    varrimentos.push_back ({ id, partes[0].getFloatValue(), partes[1].getFloatValue(),
                                             partes.size() > 2 ? partes[2].getDoubleValue() : 0.0 });
                liga (p, id.toRawUTF8(), partes[0].getFloatValue());
            }
            else if (arg.startsWith ("nam:") || arg.startsWith ("ir:"))
            {
                // nam:modelo.nam e ir:coluna.wav: o modelo NAM e a IR do canal que toca (o «amp=N» vem antes).
                const int canal = juce::jlimit (0, 2, (int) p.params.getRawParameterValue ("amp")->load());
                const auto ficheiro = cwd.getChildFile (arg.fromFirstOccurrenceOf (":", false, false));
                juce::String erro;
                const bool bem = arg.startsWith ("nam:") ? p.loadNamModel (canal, ficheiro, erro) : p.loadImpulseResponse (canal, ficheiro);
                if (! bem)
                {
                    std::printf ("Não deu para carregar %s %s\n", ficheiro.getFullPathName().toRawUTF8(), erro.toRawUTF8());
                    return 1;
                }
            }
            else if (arg.startsWith ("captura:"))
            {
                // captura:pedal.nam: a captura do Overdrive (com od_on=1 e od_voice=15).
                juce::String erro;
                if (! p.loadCapturaOd (cwd.getChildFile (arg.fromFirstOccurrenceOf (":", false, false)), erro))
                {
                    std::printf ("Não deu para carregar a captura: %s\n", erro.toRawUTF8());
                    return 1;
                }
            }
            else if (auto xml = juce::XmlDocument::parse (cwd.getChildFile (arg)))
            {
                juce::MemoryBlock estado;
                juce::AudioProcessor::copyXmlToBinary (*xml, estado);
                p.setStateInformation (estado.getData(), (int) estado.getSize());
            }
            else
            {
                std::printf ("Não deu para ler o preset %s\n", arg.toRawUTF8());
                return 1;
            }
        }
        p.setPlayConfigDetails (1, 2, taxa, blocoP);
        p.prepareToPlay (taxa, blocoP);

        juce::AudioBuffer<float> tudo ((int) leitor->numChannels, n);
        leitor->read (&tudo, 0, n, 0, true, true);
        juce::AudioBuffer<float> resultado (2, n + cauda), buf (2, blocoP);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < n + cauda; pos += blocoP)
        {
            const int k = juce::jmin (blocoP, n + cauda - pos);
            buf.setSize (2, k, false, false, true);
            buf.clear();
            if (pos < n)
                buf.copyFrom (0, 0, tudo, 0, pos, juce::jmin (k, n - pos));   // canal 1 da gravação
            for (const auto& v : varrimentos)
            {
                double fase = juce::jlimit (0.0, 1.0, (double) pos / juce::jmax (1, n));
                if (v.segundos > 0.0)
                {
                    fase = std::fmod (pos / taxa / v.segundos, 1.0);
                    fase = fase < 0.5 ? 2.0 * fase : 2.0 - 2.0 * fase;   // vai e volta
                }
                liga (p, v.id.toRawUTF8(), v.de + (float) fase * (v.ate - v.de));
            }
            midi.clear();
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                resultado.copyFrom (ch, pos, buf, ch, 0, k);
        }

        saida.deleteFile();
        juce::WavAudioFormat wav;
        auto stream = std::make_unique<juce::FileOutputStream> (saida);
        std::unique_ptr<juce::AudioFormatWriter> escritor (stream->openedOk() ? wav.createWriterFor (stream.get(), taxa, 2, 24, {}, 0) : nullptr);
        if (escritor == nullptr)
        {
            std::printf ("Não deu para escrever %s\n", saida.getFullPathName().toRawUTF8());
            return 1;
        }
        stream.release();
        escritor->writeFromAudioSampleBuffer (resultado, 0, resultado.getNumSamples());
        const auto m = mede (resultado, 0);
        std::printf ("Processado: %s (%.1f s, pico %.3f, RMS %.4f)\n", saida.getFullPathName().toRawUTF8(),
                     resultado.getNumSamples() / taxa, m.pico, m.rms);
        return 0;
    }

    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);

        const auto limpo = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Predefinição: pico %.3f, RMS %.4f\n", limpo.pico, limpo.rms);
        verifica (limpo.finito, "predefinição: sem NaN nem infinitos");
        verifica (limpo.rms > 0.001, "predefinição: há som à saída");
        verifica (limpo.pico < 1.0f, "predefinição: não satura a saída (pico < 0 dBFS)");
    }

    {
        // O volume não deve dar saltos ao rodar o Gain (só efeitos desligados).
        double rms[3] {};
        const float ganhos[3] { 0.0f, 5.0f, 10.0f };
        for (int k = 0; k < 3; ++k)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 1.0f);   // Crunch
            liga (p, "gain", ganhos[k]);
            p.prepareToPlay (sr, bloco);
            rms[k] = corre (p, sr, bloco, 1.0, true, 0).rms;
        }
        const double db0 = juce::Decibels::gainToDecibels (rms[0]);
        const double db5 = juce::Decibels::gainToDecibels (rms[1]);
        const double db10 = juce::Decibels::gainToDecibels (rms[2]);
        std::printf ("      RMS por Gain: 0 -> %.1f dB, 5 -> %.1f dB, 10 -> %.1f dB\n", db0, db5, db10);
        verifica (std::abs (db10 - db5) < 6.0, "Gain 5 e Gain 10 com volume parecido (< 6 dB)");
        verifica (std::abs (db5 - db0) < 12.0, "Gain 0 e Gain 5 sem salto exagerado (< 12 dB)");
    }

    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "amp", 2.0f);   // Lead: o pior caso
        liga (p, "gate_on", 1.0f);
        liga (p, "boost_on", 1.0f);
        liga (p, "gain", 10.0f);
        liga (p, "delay_on", 1.0f);
        liga (p, "delay_mix", 50.0f);
        liga (p, "delay_fb", 60.0f);
        liga (p, "reverb_on", 1.0f);
        liga (p, "reverb_mix", 50.0f);
        p.prepareToPlay (sr, bloco);

        const auto esq = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Tudo ligado, gain 10: pico %.3f, RMS %.4f\n", esq.pico, esq.rms);
        verifica (esq.finito, "tudo ligado: sem NaN nem infinitos");
        verifica (esq.rms > 0.001, "tudo ligado: há som à saída");
        verifica (esq.pico < 1.0f, "tudo ligado: não satura a saída (pico < 0 dBFS)");

        const auto cauda = corre (p, sr, bloco, 0.5, false, 1);
        std::printf ("      Cauda (canal direito, sem nota): RMS %.5f\n", cauda.rms);
        verifica (cauda.finito, "cauda: sem NaN nem infinitos");
        verifica (cauda.rms > 0.0005, "cauda: delay e reverb continuam depois da nota");

        liga (p, "delay_on", 0.0f);
        liga (p, "reverb_on", 0.0f);
        corre (p, sr, bloco, 4.0, false, 0);
        const auto fim = corre (p, sr, bloco, 0.5, false, 0);
        std::printf ("      Depois de desligar os efeitos e esperar 4 s: pico %.5f, RMS %.5f\n", fim.pico, fim.rms);
        verifica (fim.rms < cauda.rms * 0.01, "efeitos desligados: a cauda desce mais de 40 dB em 4 s");
    }

    {
        // Os três canais: som válido e volumes na mesma ordem de grandeza.
        double db[3] {};
        bool ok = true;
        for (int amp = 0; amp < 3; ++amp)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", (float) amp);
            liga (p, "gain", 5.0f);
            p.prepareToPlay (sr, bloco);
            const auto m = corre (p, sr, bloco, 1.0, true, 0);
            ok = ok && m.finito && m.pico < 1.0f && m.rms > 0.001;
            db[amp] = juce::Decibels::gainToDecibels (m.rms);
        }
        std::printf ("      RMS por canal (Gain 5): Clean %.1f dB, Crunch %.1f dB, Lead %.1f dB\n", db[0], db[1], db[2]);
        verifica (ok, "canais: os três dão som válido, sem saturar a saída");
        const double maior = juce::jmax (db[0], db[1], db[2]), menor = juce::jmin (db[0], db[1], db[2]);
        verifica (maior - menor < 10.0, "canais: diferença de volume entre canais < 10 dB");
    }

    {
        // MIDI: os mesmos CC que o Rabea.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };

        p.applyMidiCC (21, 127);
        p.applyMidiCC (21, 127);
        verifica (valor ("amp") == 2.0f, "MIDI: CC 21 duas vezes leva de Clean a Lead");
        p.applyMidiCC (21, 127);
        verifica (valor ("amp") == 2.0f, "MIDI: CC 21 no Lead não dá a volta");
        p.applyMidiCC (20, 127);
        verifica (valor ("amp") == 1.0f, "MIDI: CC 20 recua para Crunch");
        p.applyMidiCC (20, 0);
        verifica (valor ("amp") == 1.0f, "MIDI: CC com valor 0 não dispara");

        p.applyMidiCC (22, 127);
        verifica (valor ("boost_on") > 0.5f, "MIDI: CC 22 liga o boost");
        p.applyMidiCC (23, 127);
        verifica (valor ("boost_on") < 0.5f, "MIDI: CC 23 desliga o boost");

        p.applyMidiCC (74, 127);
        verifica (std::abs (valor ("gain") - 10.0f) < 0.02f, "MIDI: CC 74 a 127 põe o Gain no máximo");
        p.applyMidiCC (82, 0);
        verifica (valor ("bass") < 0.02f, "MIDI: CC 82 a 0 põe os Graves no mínimo");

        // Pelo caminho real: uma mensagem MIDI dentro do processBlock.
        juce::AudioBuffer<float> buf (2, bloco);
        buf.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 26, 127), 0);
        p.processBlock (buf, midi);
        verifica (valor ("delay_on") > 0.5f, "MIDI: CC 26 no processBlock liga o delay");
    }

    const auto pastaTeste = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste");
    pastaTeste.deleteRecursively();

    {
        // (v0.84) A cauda ao mudar de preset: as repetições do delay e a cauda do reverb do preset que
        // sai acabam sozinhas, mesmo que o preset novo os traga desligados e com a Mistura a 0.
        auto ensaio = [&] (bool doDelay, bool trocar)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            p.presets.setFolder (pastaTeste.getChildFile ("PresetsCauda"));
            liga (p, doDelay ? "delay_on" : "reverb_on", 1.0f);
            liga (p, doDelay ? "delay_mix" : "reverb_mix", 50.0f);
            if (doDelay)
            {
                liga (p, "delay_fb", 40.0f);
                liga (p, "delay_time", 300.0f);
            }
            p.presets.save ("Com");
            liga (p, doDelay ? "delay_on" : "reverb_on", 0.0f);
            liga (p, doDelay ? "delay_mix" : "reverb_mix", 0.0f);
            p.presets.save ("Sem");
            p.presets.load ("Com");
            const int total = (int) (sr * 1.6);
            juce::AudioBuffer<float> tudo (2, total), buf (2, bloco);
            juce::MidiBuffer midi;
            bool trocou = false;
            for (int pos = 0; pos < total; pos += bloco)
            {
                const int n = juce::jmin (bloco, total - pos);
                buf.setSize (2, n, false, false, true);
                buf.clear();
                for (int i = 0; i < n; ++i)
                {
                    const double t = (pos + i) / sr;
                    if (t < 0.12)
                        buf.setSample (0, i, (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)));
                }
                if (trocar && ! trocou && pos >= (int) (0.2 * sr))
                {
                    p.presets.load ("Sem");
                    trocou = true;
                }
                midi.clear();
                p.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    tudo.copyFrom (ch, pos, buf, ch, 0, n);
            }
            double e = 0.0;
            const int de = (int) (0.35 * sr), ate = (int) (1.0 * sr);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = de; i < ate; ++i)
                    e += (double) tudo.getSample (ch, i) * tudo.getSample (ch, i);
            return 10.0 * std::log10 (juce::jmax (1.0e-30, e / (2.0 * (ate - de))));
        };
        const double dFica = ensaio (true, false), dTroca = ensaio (true, true);
        const double rFica = ensaio (false, false), rTroca = ensaio (false, true);
        std::printf ("      Cauda ao mudar de preset (0,35 a 1 s): delay %.1f dB sem trocar, %.1f dB a trocar; reverb %.1f / %.1f dB\n",
                     dFica, dTroca, rFica, rTroca);
        verifica (dFica > -60.0 && dTroca > dFica - 3.0, "presets: mudar de preset deixa acabar as repetições do delay (não corta)");
        verifica (rFica > -60.0 && rTroca > rFica - 3.0, "presets: mudar de preset deixa acabar a cauda do reverb (não corta)");
    }

    {
        // Presets
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.presets.setFolder (pastaTeste.getChildFile ("Presets"));
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };

        p.presets.escreveFabricaAntiga();
        verifica (p.presets.getNames().size() == PresetManager::nomesFabricaAntiga().size(), "presets: (a simular uma versão antiga) escreve os de fábrica de antes");

        liga (p, "gain", 8.7f);
        verifica (p.presets.save ("Teste"), "presets: guarda um preset");
        liga (p, "gain", 1.0f);
        verifica (p.presets.load ("Teste") && std::abs (valor ("gain") - 8.7f) < 0.02f, "presets: ao carregar, o Gain volta a 8,7");

        verifica (p.presets.load ("Lead com Delay") && valor ("amp") == 2.0f && valor ("delay_on") > 0.5f,
                  "presets: 'Lead com Delay' põe o canal Lead e liga o delay");
        verifica (p.presets.remove ("Teste") && p.presets.getNames().size() == PresetManager::nomesFabricaAntiga().size(), "presets: apaga um preset");

        // Um preset de fábrica apagado não volta; numa pasta antiga (só os 3 primeiros, sem a
        // lista dos criados) aparecem os novos e os antigos ficam como o utilizador os deixou.
        p.presets.remove ("Pad Ambiente");
        p.presets.escreveFabricaAntiga();
        verifica (! p.presets.getNames().contains ("Pad Ambiente"), "presets: um preset de fábrica apagado não volta");

        const auto antiga = pastaTeste.getChildFile ("PresetsAntigos");
        {
            BactoneProcessor q;
            q.presets.setFolder (antiga);
            q.presets.escreveFabricaAntiga();
            for (const auto& nome : PresetManager::nomesFabricaAntiga())
                if (! juce::StringArray ({ "Clean Brilhante", "Crunch Classico", "Lead com Delay" }).contains (nome))
                    antiga.getChildFile (nome + ".bactone").deleteFile();
            antiga.getChildFile (".fabrica").deleteFile();
            liga (q, "gain", 9.9f);
            q.presets.save ("Clean Brilhante");   // o utilizador mudou este
            q.presets.escreveFabricaAntiga();
            q.presets.load ("Clean Brilhante");
            verifica (q.presets.getNames().size() == PresetManager::nomesFabricaAntiga().size()
                      && std::abs (q.params.getRawParameterValue ("gain")->load() - 9.9f) < 0.02f,
                      "presets: numa pasta antiga aparecem os novos e os do utilizador ficam como estão");
        }

        {
            // Atualizar o programa atualiza os presets de fábrica que ninguém alterou.
            const auto pasta = pastaTeste.getChildFile ("PresetsAtualizados");
            const auto marcas = pasta.getChildFile (".fabrica-marcas");
            BactoneProcessor q;
            q.presets.setFolder (pasta);
            auto ficheiro = [&] (const juce::String& nome) { return pasta.getChildFile (nome + ".bactone"); };
            auto le = [&] (const juce::String& nome, const char* id)
            {
                auto xml = juce::XmlDocument::parse (ficheiro (nome));
                return xml->getChildByAttribute ("id", id)->getDoubleAttribute ("value");
            };
            auto muda = [&] (const juce::String& nome, const char* id, double valor)
            {
                auto xml = juce::XmlDocument::parse (ficheiro (nome));
                xml->getChildByAttribute ("id", id)->setAttribute ("value", valor);
                xml->writeTo (ficheiro (nome));
            };
            auto deFabrica = [] (const juce::String& nome, const char* id)
            {
                for (const auto& f : PresetManager::factoryList())
                    if (nome == f.name)
                        for (const auto& v : f.values)
                            if (juce::String (v.id) == id)
                                return (double) v.value;
                return 0.0;
            };
            auto perto = [] (double a, double b) { return std::abs (a - b) < 0.01; };
            // O que uma versão anterior do programa teria deixado: outro Master, com a marca certa.
            auto versaoAnterior = [&] (const juce::String& nome, double master)
            {
                muda (nome, "master", master);
                juce::StringArray linhas;
                linhas.addLines (marcas.loadFileAsString());
                for (auto& linha : linhas)
                    if (linha.endsWith ("\t" + nome))
                        linha = PresetManager::marcaDe (ficheiro (nome)) + "\t" + nome;
                marcas.replaceWithText (linhas.joinIntoString ("\n"));
            };

            verifica (q.presets.escreveFabricaAntiga().isEmpty() && q.presets.escreveFabricaAntiga().isEmpty()
                          && ! pasta.getChildFile (".fabrica").loadFileAsString().containsChar ('\t'),
                      "presets: sem versão nova, nada é atualizado (e o .fabrica continua legível pelas versões antigas)");

            versaoAnterior ("Fuzz com Oitava", -20.0);
            versaoAnterior ("Lead com Delay", -20.0);      // este vai ter uma IR do utilizador
            {
                auto xml = juce::XmlDocument::parse (ficheiro ("Lead com Delay"));
                xml->setAttribute ("irPath", "C:/minha cabine.wav");
                xml->writeTo (ficheiro ("Lead com Delay"));
            }
            muda ("Crunch Classico", "gain", 9.0);         // o utilizador mudou este
            liga (q, "gain", 8.0f);
            q.presets.save ("O meu preset");
            const auto meu = ficheiro ("O meu preset").loadFileAsString();
            auto atualizados = q.presets.escreveFabricaAntiga();
            verifica (atualizados.size() == 1 && atualizados[0] == "Fuzz com Oitava"
                          && perto (le ("Fuzz com Oitava", "master"), deFabrica ("Fuzz com Oitava", "master")),
                      "presets: um preset de fábrica intacto passa a ter os valores da versão nova");
            verifica (perto (le ("Crunch Classico", "gain"), 9.0) && perto (le ("Lead com Delay", "master"), -20.0)
                          && ficheiro ("O meu preset").loadFileAsString() == meu,
                      "presets: os alterados pelo utilizador (valores ou IR) e os dele ficam como estão");

            q.presets.remove ("Oitava em Acordes");
            versaoAnterior ("Pad Ambiente", -20.0);
            verifica (q.presets.escreveFabricaAntiga().contains ("Pad Ambiente")
                          && ! ficheiro ("Oitava em Acordes").exists(),
                      "presets: ao atualizar, um preset de fábrica apagado não volta");

            // Pastas das versões até à v0.19, sem marcas: reconhece os valores que a fábrica teve.
            marcas.deleteFile();
            muda ("Fuzz com Oitava", "master", -12.0);
            muda ("Arpejo Sobe e Desce", "master", -3.0);
            muda ("Pad Ambiente", "master", 7.0);          // nunca foi um valor de fábrica
            atualizados = q.presets.escreveFabricaAntiga();
            verifica (atualizados.size() == 2 && atualizados.contains ("Fuzz com Oitava") && atualizados.contains ("Arpejo Sobe e Desce")
                          && perto (le ("Fuzz com Oitava", "master"), deFabrica ("Fuzz com Oitava", "master"))
                          && perto (le ("Pad Ambiente", "master"), 7.0) && perto (le ("Crunch Classico", "gain"), 9.0),
                      "presets: vindos de uma versão antiga, só se atualizam os que têm os valores de fábrica");

            // As versões mais antigas não gravavam os parâmetros que apareceram depois: um preset
            // intacto dessas versões fica com eles e com a marca (para se atualizar no futuro).
            marcas.deleteFile();
            {
                auto xml = juce::XmlDocument::parse (ficheiro ("Clean Brilhante"));
                xml->removeChildElement (xml->getChildByAttribute ("id", "arp_swing"), true);
                xml->writeTo (ficheiro ("Clean Brilhante"));
            }
            atualizados = q.presets.escreveFabricaAntiga();
            verifica (atualizados.contains ("Clean Brilhante") && ficheiro ("Clean Brilhante").loadFileAsString().contains ("\"arp_swing\"")
                          && marcas.loadFileAsString().contains ("\tClean Brilhante") && q.presets.escreveFabricaAntiga().isEmpty(),
                      "presets: um preset intacto de uma versão mais antiga, sem os parâmetros novos, fica com eles e com a marca");
        }

        {
            // v0.96: os presets de fábrica saem. Numa pasta de uma versão antiga, abrir o programa apaga os
            // de fábrica intactos (também os de uma pasta sem marcas), fica o que o utilizador mudou e os dele.
            const auto pasta = pastaTeste.getChildFile ("PresetsRetirar");
            BactoneProcessor q;
            q.presets.setFolder (pasta);
            q.presets.escreveFabricaAntiga();
            liga (q, "gain", 9.9f);
            q.presets.save ("Crunch Classico");   // o utilizador gravou por cima deste
            q.presets.save ("O meu som");
            const auto retirados = q.presets.retiraFabrica();
            const auto ficam = q.presets.getNames();
            const bool marcasForam = ! pasta.getChildFile (".fabrica").exists() && ! pasta.getChildFile (".fabrica-marcas").exists();
            const bool segunda = q.presets.retiraFabrica().isEmpty();
            // Pasta sem marcas (até à v0.19): reconhece-os pelos valores.
            const auto semMarcas = pastaTeste.getChildFile ("PresetsRetirarSemMarcas");
            BactoneProcessor r;
            r.presets.setFolder (semMarcas);
            r.presets.escreveFabricaAntiga();
            semMarcas.getChildFile (".fabrica").deleteFile();
            semMarcas.getChildFile (".fabrica-marcas").deleteFile();
            const int tiradosSem = r.presets.retiraFabrica().size();
            std::printf ("      Presets de fábrica retirados: %d de %d (ficam: %s); sem marcas %d\n", retirados.size(),
                         PresetManager::nomesFabricaAntiga().size(), ficam.joinIntoString (", ").toRawUTF8(), tiradosSem);
            verifica (retirados.size() == PresetManager::nomesFabricaAntiga().size() - 1 && ficam.size() == 2
                          && ficam.contains ("Crunch Classico") && ficam.contains ("O meu som") && marcasForam && segunda
                          && tiradosSem == PresetManager::nomesFabricaAntiga().size() && PresetManager::factoryNames().isEmpty(),
                      "presets (v0.96): os de fábrica intactos saem da pasta; os mudados pelo utilizador e os dele ficam");
        }

        // Program Change n: o preset n+1 da lista (por ordem alfabética).
        const auto nomes = p.presets.getNames();
        juce::AudioBuffer<float> b (2, bloco);
        b.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::programChange (1, 2), 0);
        p.processBlock (b, midi);
        const bool carregou = p.applyPendingProgramChange();
        verifica (carregou && p.presets.getCurrent() == nomes[2], "MIDI: Program Change 2 carrega o 3.º preset da lista");
        midi.clear();
        midi.addEvent (juce::MidiMessage::programChange (1, 120), 0);
        p.processBlock (b, midi);
        verifica (! p.applyPendingProgramChange() && p.presets.getCurrent() == nomes[2],
                  "MIDI: um Program Change sem preset correspondente não muda nada");
    }

    {
        // Cabine por IR: duas IR com a forma de uma coluna (um passa-alto a 75 Hz e dois passa-baixo
        // a 5 kHz), uma delas gravada 20 dB mais baixo, para testar o ajuste de volume.
        auto gravaIr = [&] (const juce::File& destino, float nivel)
        {
            const int n = (int) (sr * 0.1);
            juce::AudioBuffer<float> ir (1, n);
            ir.clear();
            ir.setSample (0, 0, nivel);
            juce::dsp::AudioBlock<float> block (ir);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            using C = juce::dsp::IIR::ArrayCoefficients<float>;
            for (const auto& c : { C::makeHighPass (sr, 75.0f, 0.707f), C::makeLowPass (sr, 5000.0f, 0.707f), C::makeLowPass (sr, 5000.0f, 0.707f) })
            {
                juce::dsp::IIR::Filter<float> f;
                *f.coefficients = c;
                f.reset();
                f.process (ctx);
            }
            gravaWav (destino, ir, sr);
        };
        pastaTeste.createDirectory();
        const auto irFile = pastaTeste.getChildFile ("ir_teste.wav"), irForte = pastaTeste.getChildFile ("ir_forte.wav");
        gravaIr (irFile, 0.1f);
        gravaIr (irForte, 1.0f);

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        poeModeloNeutro (p, 0);
        verifica (p.loadImpulseResponse (0, irForte), "IR: carrega um ficheiro .wav");
        verifica (p.getImpulseResponseName (0) == "ir_forte" && p.getImpulseResponseName (1).isEmpty(),
                  "IR: mostra o nome do ficheiro, e é só do canal onde foi posta");

        // A IR é carregada numa thread própria: dá-lhe tempo enquanto o áudio corre.
        auto deixaCarregar = [&]
        {
            Medida m;
            for (int volta = 0; volta < 5; ++volta)
            {
                juce::Thread::sleep (100);
                m = corre (p, sr, bloco, 0.5, true, 0);
            }
            return m;
        };
        const auto forte = deixaCarregar();
        p.loadImpulseResponse (0, irFile);
        const auto m = deixaCarregar();
        const double dbForte = juce::Decibels::gainToDecibels (forte.rms), dbIr = juce::Decibels::gainToDecibels (m.rms);
        std::printf ("      IR a 0 dB: %.1f dB; a mesma IR gravada 20 dB abaixo: %.1f dB (pico %.3f)\n", dbForte, dbIr, m.pico);
        verifica (m.finito && m.rms > 0.001 && m.pico < 1.0f, "IR: som válido com a IR carregada, sem saturar");
        verifica (std::abs (dbIr - dbForte) < 0.5, "IR gravada 20 dB abaixo: volume igual ao da mesma IR a 0 dB (< 0,5 dB)");

        // A energia de referência é a da antiga cabine simulada 4x12, a qualquer taxa.
        verifica (std::abs (BactoneProcessor::irReferenceEnergy (48000.0) - 0.21666) < 0.001
                      && std::abs (BactoneProcessor::irReferenceEnergy (96000.0) * 2.0 - BactoneProcessor::irReferenceEnergy (48000.0)) < 1.0e-9,
                  "IR: a energia de referência é a da antiga cabine 4x12 (0,217 a 48 kHz) e segue a taxa da IR");

        p.loadImpulseResponse (2, irForte);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (q.getImpulseResponseName (0) == "ir_teste" && q.getImpulseResponseName (1).isEmpty() && q.getImpulseResponseName (2) == "ir_forte",
                  "IR: o estado guardado volta a carregar a IR de cada canal");

        // Um estado de antes de haver uma IR por canal tem uma só ("irPath"): passa para os três.
        {
            auto xml = BactoneProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
            for (int c = 0; c < 3; ++c)
                xml->removeAttribute ("irPath" + juce::String (c));
            xml->setAttribute ("irPath", irFile.getFullPathName());
            juce::MemoryBlock antigo;
            juce::AudioProcessor::copyXmlToBinary (*xml, antigo);
            BactoneProcessor r;
            r.setStateInformation (antigo.getData(), (int) antigo.getSize());
            juce::MemoryBlock depois;
            r.getStateInformation (depois);
            const bool semAntigo = ! BactoneProcessor::getXmlFromBinary (depois.getData(), (int) depois.getSize())->hasAttribute ("irPath");
            verifica (r.getImpulseResponseName (0) == "ir_teste" && r.getImpulseResponseName (1) == "ir_teste"
                          && r.getImpulseResponseName (2) == "ir_teste" && semAntigo,
                      "IR: um estado antigo, com uma IR para todos, dá-a aos três canais");
        }

        p.clearImpulseResponse (0);
        verifica (p.getImpulseResponseName (0).isEmpty() && p.getImpulseResponseName (2) == "ir_forte",
                  "IR: 'Sem IR' tira só a do canal");
    }

    {
        // A IR muda mesmo o som? Uma IR com um eco a 50 ms (dois impulsos iguais):
        // se for aplicada, cada clique à entrada aparece duas vezes à saída.
        const auto irFile = pastaTeste.getChildFile ("eco.wav");
        const int eco = (int) (sr * 0.05);
        {
            juce::AudioBuffer<float> ir (1, eco + 1);
            ir.clear();
            ir.setSample (0, 0, 0.5f);
            ir.setSample (0, eco, 0.5f);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (irFile), sr, 1, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
        }

        // Um clique pequeno no Clean, com o modelo neutro (ou sem modelo) e a IR no Clean ou no Crunch.
        auto ecoRelativo = [&] (bool comModelo, int canalDaIr)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            if (comModelo)
                poeModeloNeutro (p, 0);
            if (canalDaIr >= 0)
                p.loadImpulseResponse (canalDaIr, irFile);

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            auto umBloco = [&] (bool clique)
            {
                buf.clear();
                if (clique) buf.setSample (0, 0, 0.05f);
                p.processBlock (buf, midi);
            };

            // 0,5 s de silêncio com pausas: a IR é preparada noutra thread e entra com uma transição de 50 ms.
            for (int i = 0; i < (int) (sr * 0.5) / bloco; ++i)
            {
                if (i % 20 == 0) juce::Thread::sleep (20);
                umBloco (false);
            }

            std::vector<float> saida;
            for (int pos = 0; pos < eco * 2; pos += bloco)
            {
                umBloco (pos == 0);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            auto pico = [&] (int de, int ate)
            {
                float m = 0.0f;
                for (int i = juce::jmax (0, de); i < ate && i < (int) saida.size(); ++i)
                    m = juce::jmax (m, std::abs (saida[(size_t) i]));
                return m;
            };
            const int lat = p.getLatencySamples();
            return pico (eco - 100, eco + lat + 400) / juce::jmax (1.0e-9f, pico (0, lat + 400));
        };

        const float semIr = ecoRelativo (true, -1), comIr = ecoRelativo (true, 0), noOutro = ecoRelativo (true, 1),
                    semModelo = ecoRelativo (false, 0);
        std::printf ("      Eco a 50 ms (relativo ao clique): sem IR %.3f, IR com eco %.3f, IR no Crunch %.3f, sem modelo %.3f\n",
                     semIr, comIr, noOutro, semModelo);
        verifica (semIr < 0.05f, "IR: sem IR, não há eco a 50 ms");
        verifica (comIr > 0.5f, "IR: a IR carregada é mesmo aplicada (o eco aparece)");
        verifica (noOutro < 0.05f, "IR: a IR do Crunch não se ouve no Clean");
        verifica (semModelo < 0.05f, "IR: num canal sem modelo (som direto) a IR não se aplica");
    }

    {
        // v0.96: loop antes da coluna. Com a IR do eco (dois impulsos a 50 ms) e o chorus ligado no loop,
        // o lado estéreo ((L - R) / 2) tem de ter o eco: antes da coluna, porque passa por ela; depois,
        // porque o chorus já recebe o som com o eco. Sem a coluna no lado, antes ficava sem ele.
        const auto irEco = pastaTeste.getChildFile ("eco.wav"), irLp = pastaTeste.getChildFile ("ir_forte.wav");
        const int eco = (int) (sr * 0.05);
        auto novo = [&] (bool antes, const juce::File& ir, bool chorus)
        {
            auto p = std::make_unique<BactoneProcessor>();
            p->setPlayConfigDetails (1, 2, sr, bloco);
            p->prepareToPlay (sr, bloco);
            poeModeloNeutro (*p, 0);
            p->loadImpulseResponse (0, ir);
            liga (*p, "gate_on", 0.0f);
            liga (*p, "chorus_on", chorus ? 1.0f : 0.0f);
            liga (*p, "chorus_mix", 100.0f);
            liga (*p, "loop_antes_cab", antes ? 1.0f : 0.0f);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int i = 0; i < (int) (sr * 0.6) / bloco; ++i)   // a IR entra noutra thread
            {
                if (i % 20 == 0) juce::Thread::sleep (20);
                buf.clear();
                p->processBlock (buf, midi);
            }
            return p;
        };
        // Um clique; devolve o lado e o meio ao longo de 2 ecos.
        auto clique = [&] (BactoneProcessor& p, std::vector<float>& lado, std::vector<float>& meio)
        {
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < eco * 2; pos += bloco)
            {
                buf.clear();
                if (pos == 0) buf.setSample (0, 0, 0.05f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                {
                    lado.push_back (0.5f * (buf.getSample (0, i) - buf.getSample (1, i)));
                    meio.push_back (0.5f * (buf.getSample (0, i) + buf.getSample (1, i)));
                }
            }
        };
        auto energia = [] (const std::vector<float>& v, int de, int ate)
        {
            double e = 0.0;
            for (int i = juce::jmax (0, de); i < ate && i < (int) v.size(); ++i)
                e += (double) v[(size_t) i] * v[(size_t) i];
            return e;
        };
        double ecoLado[2] {}, ecoMeio[2] {};
        for (int antes = 0; antes < 2; ++antes)
        {
            auto p = novo (antes == 1, irEco, true);
            std::vector<float> lado, meio;
            clique (*p, lado, meio);
            const int lat = p->getLatencySamples(), janela = (int) (sr * 0.03);
            ecoLado[antes] = energia (lado, eco + lat - 100, eco + lat + janela) / juce::jmax (1.0e-20, energia (lado, 0, lat + janela));
            ecoMeio[antes] = energia (meio, eco + lat - 100, eco + lat + janela) / juce::jmax (1.0e-20, energia (meio, 0, lat + janela));
        }
        std::printf ("      Loop antes da coluna (IR com eco, chorus): eco no lado depois %.3f, antes %.3f; no meio depois %.3f, antes %.3f\n",
                     ecoLado[0], ecoLado[1], ecoMeio[0], ecoMeio[1]);
        verifica (ecoLado[0] > 0.5 && ecoLado[1] > 0.5 && ecoMeio[0] > 0.5 && ecoMeio[1] > 0.5,
                  "loop antes da coluna: o lado estéreo do chorus também passa pela coluna, e o meio também");

        // Com os pedais do loop desligados, antes ou depois dá exatamente o mesmo som.
        double difMax = 0.0, nivel = 0.0;
        {
            auto a = novo (false, irLp, false), b = novo (true, irLp, false);
            juce::Random r (7);
            juce::AudioBuffer<float> ba (2, bloco), bb (2, bloco);
            juce::MidiBuffer midi;
            for (int k = 0; k < (int) sr / bloco; ++k)
            {
                ba.clear();
                for (int i = 0; i < bloco; ++i)
                    ba.setSample (0, i, 0.1f * (r.nextFloat() * 2.0f - 1.0f));
                bb.makeCopyOf (ba);
                a->processBlock (ba, midi);
                b->processBlock (bb, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < bloco; ++i)
                    {
                        difMax = juce::jmax (difMax, (double) std::abs (ba.getSample (c, i) - bb.getSample (c, i)));
                        nivel = juce::jmax (nivel, (double) std::abs (ba.getSample (c, i)));
                    }
            }
        }
        std::printf ("      Loop antes da coluna, pedais do loop desligados: diferença máxima %.2g (pico %.3f)\n", difMax, nivel);
        verifica (nivel > 0.01 && difMax < 1.0e-5 * nivel + 1.0e-7, "loop antes da coluna: sem pedais no loop, o som é igual ao de sempre");

        // Mudar a tocar (um seno com o chorus): o maior salto entre amostras fica como o do próprio som.
        {
            auto p = novo (false, irLp, true);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double fase = 0.0, saltoNormal = 0.0, saltoTroca = 0.0;
            float antL = 0.0f, antR = 0.0f;
            const int blocos = (int) (2.0 * sr) / bloco;
            for (int k = 0; k < blocos * 3; ++k)
            {
                if (k == blocos) liga (*p, "loop_antes_cab", 1.0f);
                if (k == blocos * 2) liga (*p, "loop_antes_cab", 0.0f);
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    buf.setSample (0, i, 0.1f * (float) std::sin (fase));
                    fase += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr;
                }
                p->processBlock (buf, midi);
                const bool perto = (k >= blocos && k < blocos + (int) (0.1 * sr) / bloco + 1) || (k >= 2 * blocos && k < 2 * blocos + (int) (0.1 * sr) / bloco + 1);
                for (int i = 0; i < bloco; ++i)
                {
                    const float l = buf.getSample (0, i), rr = buf.getSample (1, i);
                    const double salto = juce::jmax (std::abs (l - antL), std::abs (rr - antR));
                    antL = l;
                    antR = rr;
                    if (k < (int) (0.3 * sr) / bloco)
                        continue;
                    (perto ? saltoTroca : saltoNormal) = juce::jmax (perto ? saltoTroca : saltoNormal, salto);
                }
            }
            std::printf ("      Loop antes da coluna, mudar a tocar: salto %.4f (o som sozinho %.4f)\n", saltoTroca, saltoNormal);
            verifica (saltoNormal > 0.0 && saltoTroca < 1.3 * saltoNormal, "loop antes da coluna: mudar a tocar não estala");
        }
    }

    {
        // NAM: um modelo real (WaveNet "standard" dos exemplos do NAM) dá som válido e corre em tempo real.
        // O tempo mede-se na Qualidade Normal (1x), como até à v0.63: a Alta (2x) gasta o dobro no
        // modelo (o teste da Qualidade diz quanto), e o PC de cada um escolhe.
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        BactoneProcessor p;
        pastaTeste.createDirectory();
        p.setNamQualityFile (pastaTeste.getChildFile ("Qualidade-tempo.xml"));
        p.setNamQuality (1);
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "amp", 1.0f);
        p.prepareToPlay (sr, bloco);

        juce::String erro;
        const auto antesDeCarregar = juce::Time::getMillisecondCounterHiRes();
        const bool carregou = p.loadNamModel (1, exemplo, erro);
        const double msCarregar = juce::Time::getMillisecondCounterHiRes() - antesDeCarregar;
        p.loadNamModel (1, exemplo, erro);
        std::printf ("      NAM WaveNet (%d KB): carregar demora %.0f ms (à segunda vez %.0f ms)\n", (int) (exemplo.getSize() / 1024),
                     msCarregar, juce::Time::getMillisecondCounterHiRes() - antesDeCarregar - msCarregar);
        verifica (carregou, "NAM: carrega um modelo WaveNet .nam");
        if (! carregou) std::printf ("      erro: %s\n", erro.toRawUTF8());
        verifica (p.getNamModelName (1) == "wavenet_a1_standard", "NAM: mostra o nome do modelo do canal Crunch");
        verifica (p.getNamModelName (0).isEmpty(), "NAM: o canal Clean continua sem modelo");

        const auto inicio = juce::Time::getMillisecondCounterHiRes();
        const auto m = corre (p, sr, bloco, 2.0, true, 0);
        const double fator = (juce::Time::getMillisecondCounterHiRes() - inicio) / 2000.0;
        std::printf ("      NAM WaveNet: pico %.3f, RMS %.4f; 2 s de áudio processados em %.0f%% do tempo real\n",
                     m.pico, m.rms, fator * 100.0);
        verifica (m.finito && m.rms > 0.0001, "NAM: som válido com o modelo");
        verifica (m.pico <= 1.0f, "NAM: modelo sem informação de volume não passa de 1,0 à saída (limitador)");
        verificaTempo (fator < 0.5, "NAM: a cadeia inteira corre a menos de metade do tempo real");
        pastaTeste.getChildFile ("Qualidade-tempo.xml").deleteFile();
    }

    // NAM: os modelos de cada tamanho (A2 Full/Lite, A1 Standard/Lite/Feather/Nano) e o que gastam.
    testeCustoNam::testes (pastaTeste.getChildFile ("custo-nam"));

    {
        // NAM a dormir (v0.77): com o gate fechado de todo há mais de meio segundo, o modelo não
        // corre. O mesmo sinal (ruído a -80 dBFS, uma palhetada, ruído, outra palhetada) passa a
        // dormir e sempre a correr: depois de cada palhetada as duas saídas têm de ser iguais (a
        // diferença bem abaixo da nota), e a dormir gasta menos.
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        const int total = (int) (sr * 6.0);
        std::vector<float> x ((size_t) total);
        std::mt19937 gerador (7);
        std::normal_distribution<float> ruido (0.0f, 1.0e-4f);
        const int ataques[] = { (int) (sr * 2.0), (int) (sr * 5.0) };
        for (int i = 0; i < total; ++i)
        {
            float v = ruido (gerador);
            for (int a : ataques)
                if (i >= a && i < a + (int) sr)
                {
                    const double t = (i - a) / sr;
                    v += (float) (0.25 * std::exp (-3.0 * t) * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t));
                }
            x[(size_t) i] = v;
        }
        auto passa = [&] (bool dorme, double& segundos, int64_t& dormidos)
        {
            BactoneProcessor::namPodeDormir = dorme;
            BactoneProcessor p;
            pastaTeste.createDirectory();
            p.setNamQualityFile (pastaTeste.getChildFile ("Qualidade-dormir.xml"));
            p.setNamQuality (2);
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 1.0f);
            liga (p, "gate_thresh", BactoneProcessor::gateLimiarMax);   // o mais perto dos -60 de origem de antes da v0.79
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            p.loadNamModel (1, exemplo, erro);
            juce::AudioBuffer<float> di (1, total);
            di.copyFrom (0, 0, x.data(), total);
            const auto inicio = juce::Time::getMillisecondCounterHiRes();
            auto saida = processaDI (p, di, bloco);
            segundos = (juce::Time::getMillisecondCounterHiRes() - inicio) / 1000.0;
            dormidos = p.getNamBlocosDormidos();
            BactoneProcessor::namPodeDormir = true;
            pastaTeste.getChildFile ("Qualidade-dormir.xml").deleteFile();
            return std::vector<float> (saida.getReadPointer (0), saida.getReadPointer (0) + total);
        };
        double tDorme = 0.0, tCorre = 0.0;
        int64_t dDorme = 0, dCorre = 0;
        const auto a = passa (true, tDorme, dDorme);
        const auto b = passa (false, tCorre, dCorre);
        auto rms = [] (const std::vector<float>& v, int de, int ate, const std::vector<float>* menos = nullptr)
        {
            double e = 0.0;
            for (int i = de; i < ate; ++i)
            {
                const double d = v[(size_t) i] - (menos != nullptr ? (*menos)[(size_t) i] : 0.0f);
                e += d * d;
            }
            return std::sqrt (e / juce::jmax (1, ate - de));
        };
        // Nos primeiros 50 ms o modelo acorda com o ruído de antes de dormir na memória, em vez do
        // ruído de agora: o mesmo nível, outras amostras (não dão zero a subtrair, mas não se
        // distinguem). Aí conta o volume e não haver estalo; daí em diante, tem de ser igual.
        auto salto = [] (const std::vector<float>& v, int de, int ate)
        {
            float m = 0.0f;
            for (int i = de + 1; i < ate; ++i)
                m = juce::jmax (m, std::abs (v[(size_t) i] - v[(size_t) i - 1]));
            return m;
        };
        double piorDb = -300.0, volumeDb = 0.0;
        float saltoDorme = 0.0f, saltoCorre = 0.0f;
        const int j50 = (int) (sr * 0.05);
        for (int at : ataques)
        {
            volumeDb = juce::jmax (volumeDb, std::abs (20.0 * std::log10 (rms (a, at, at + j50) / juce::jmax (1.0e-12, rms (b, at, at + j50)))));
            saltoDorme = juce::jmax (saltoDorme, salto (a, at - bloco, at + j50));
            saltoCorre = juce::jmax (saltoCorre, salto (b, at - bloco, at + j50));
            for (int j = 1; j < 6; ++j)   // de 50 em 50 ms, até aos 300 ms
            {
                const int de = at + j * j50, ate = de + j50;
                const double nota = rms (b, de, ate), dif = rms (a, de, ate, &b);
                piorDb = juce::jmax (piorDb, 20.0 * std::log10 (dif / juce::jmax (1.0e-12, nota) + 1.0e-15));
            }
        }
        const double pausaCorre = rms (b, (int) (sr * 1.0), (int) (sr * 1.9));
        std::printf ("      NAM a dormir: %lld blocos dormidos de %d; nos primeiros 50 ms o volume difere %.2f dB e o maior salto"
                     " é %.3f (%.3f sem dormir); dos 50 aos 300 ms a diferença fica %.0f dB abaixo da nota; na pausa sempre a"
                     " correr sai %.0f dBFS; tempo %.2f s contra %.2f s (%.0f%% menos)\n",
                     (long long) dDorme, total / bloco, volumeDb, saltoDorme, saltoCorre, -piorDb,
                     20.0 * std::log10 (pausaCorre + 1.0e-12), tDorme, tCorre, 100.0 * (1.0 - tDorme / juce::jmax (1.0e-9, tCorre)));
        verifica (dDorme > (int64_t) (1.5 * sr / bloco) && dCorre == 0,
                  "NAM a dormir: com o gate fechado o modelo dorme (e não dorme se não puder)");
        verifica (volumeDb < 0.5 && saltoDorme <= saltoCorre * 1.1f,
                  "NAM a dormir: ao acordar, o mesmo volume e sem estalo");
        verifica (piorDb < -60.0, "NAM a dormir: depois de acordar o som é o mesmo (diferença 60 dB abaixo da nota)");
        verificaTempo (tDorme < tCorre, "NAM a dormir: gasta menos tempo do que sempre a correr");

        // Com o range a -30 dB o amp ainda se ouve com o gate fechado: o modelo não dorme.
        {
            fx::NoiseGate g;
            g.prepare (sr, bloco);
            fx::NoiseGate::Ajustes aj;
            aj.limiarDb = -40.0f;
            std::vector<float> zeros ((size_t) bloco, 0.0f);
            for (int r = 0; r < 600; ++r) g.detect (zeros.data(), bloco, aj);   // fecha a 60 dB/s: ~1,2 s
            const bool aSetenta = g.fechadoNoBloco (bloco);
            aj.rangeDb = -30.0f;
            for (int r = 0; r < 200; ++r) g.detect (zeros.data(), bloco, aj);
            verifica (aSetenta && ! g.fechadoNoBloco (bloco),
                      "NAM a dormir: só com o range do gate a -60 dB ou abaixo (com menos o amp ainda se ouve)");
        }
    }

    {
        // NAM: o modelo é mesmo usado? Um modelo "Linear" com um eco a 50 ms (o som direto não tem eco).
        const auto modelo = pastaTeste.getChildFile ("eco.nam");
        const int eco = (int) (sr * 0.05);
        {
            juce::String pesos;
            for (int i = 0; i <= eco; ++i)
                pesos << (i == 0 || i == eco ? "0.5" : "0") << (i < eco ? "," : "");
            pastaTeste.createDirectory();
            modelo.replaceWithText ("{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"sample_rate\": 48000,"
                                    " \"config\": {\"receptive_field\": " + juce::String (eco + 1) + ", \"bias\": false},"
                                    " \"weights\": [" + pesos + "]}");
        }

        auto ecoRelativo = [&] (bool comModelo, int canal)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", (float) canal);
            liga (p, "gain", 5.0f);
            liga (p, "cab", 0.0f);
            liga (p, "gate_on", 0.0f);   // o gate (desde a v0.27) fecha antes do eco: o clique acabou
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            if (comModelo && ! p.loadNamModel (0, modelo, erro))
                std::printf ("      erro: %s\n", erro.toRawUTF8());

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int i = 0; i < 20; ++i) { buf.clear(); p.processBlock (buf, midi); }

            std::vector<float> saida;
            for (int pos = 0; pos < eco * 2; pos += bloco)
            {
                buf.clear();
                if (pos == 0) buf.setSample (0, 0, 0.05f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            auto pico = [&] (int de, int ate)
            {
                float mx = 0.0f;
                for (int i = juce::jmax (0, de); i < ate && i < (int) saida.size(); ++i)
                    mx = juce::jmax (mx, std::abs (saida[(size_t) i]));
                return mx;
            };
            const int lat = p.getLatencySamples();
            return pico (eco - 100, eco + lat + 400) / juce::jmax (1.0e-9f, pico (0, lat + 400));
        };

        const float direto = ecoRelativo (false, 0), comModelo = ecoRelativo (true, 0), outroCanal = ecoRelativo (true, 1);
        std::printf ("      Eco a 50 ms: sem modelo %.3f, modelo no Clean %.3f, canal Crunch (sem modelo) %.3f\n",
                     direto, comModelo, outroCanal);
        verifica (direto < 0.05f, "NAM: sem modelo, a guitarra passa direta (sem eco)");
        verifica (comModelo > 0.5f, "NAM: com o modelo no canal, o modelo é mesmo usado (o eco aparece)");
        verifica (outroCanal < 0.05f, "NAM: o modelo do Clean não afeta o Crunch");

        // Estado guardado e modelo inválido.
        BactoneProcessor p;
        juce::String erro;
        p.loadNamModel (2, modelo, erro);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (q.getNamModelName (2) == "eco", "NAM: o estado guardado volta a carregar o modelo do canal");

        const auto lixo = pastaTeste.getChildFile ("lixo.nam");
        lixo.replaceWithText ("isto nao e um modelo");
        verifica (! p.loadNamModel (0, lixo, erro) && erro.isNotEmpty(), "NAM: um ficheiro inválido dá erro, sem rebentar");
        p.clearNamModel (2);
        verifica (p.getNamModelName (2).isEmpty(), "NAM: 'Sem modelo' tira o modelo do canal");
    }

    {
        // Trocar de modelo a tocar: um crossfade de 40 ms, sem saltos e sem nunca passar o som
        // direto a meio. Os modelos de teste só trocam a polaridade; o som direto fica a mais do dobro deles.
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste troca");
        const auto mais = criaModeloNam (pasta.getChildFile ("mais.nam"), "Mais", "amp_cab", {}, 0.5);
        const auto menos = criaModeloNam (pasta.getChildFile ("menos.nam"), "Menos", "amp_cab", {}, -0.5);
        const double taxa = 48000.0;
        const int tamanho = 256;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, taxa, tamanho);
        liga (p, "amp", 0.0f);
        liga (p, "cab", 0.0f);
        liga (p, "gain", 0.0f);   // (v1.03) o volume dos modelos é sempre igual: é o Drive, a -12 dB, que os põe abaixo do som direto
        p.prepareToPlay (taxa, tamanho);
        juce::String erro;
        p.loadNamModel (0, mais, erro);

        juce::AudioBuffer<float> buf (2, tamanho);
        juce::MidiBuffer midi;
        juce::int64 pos = 0;
        auto toca = [&] (int blocos, std::vector<float>& saida)
        {
            for (int b = 0; b < blocos; ++b)
            {
                buf.clear();
                for (int i = 0; i < tamanho; ++i)
                    buf.setSample (0, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (double) (pos + i) / taxa));
                pos += tamanho;
                p.processBlock (buf, midi);
                for (int i = 0; i < tamanho; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
        };
        auto maiorSalto = [] (const std::vector<float>& s, size_t de, size_t ate)
        {
            float m = 0.0f;
            for (size_t i = de + 1; i < ate; ++i)
                m = std::max (m, std::abs (s[i] - s[i - 1]));
            return m;
        };
        auto pico = [] (const std::vector<float>& s, size_t de, size_t ate)
        {
            float m = 0.0f;
            for (size_t i = de; i < ate; ++i)
                m = std::max (m, std::abs (s[i]));
            return m;
        };

        std::vector<float> s;
        toca (100, s);   // o modelo x0,5 entra logo (ainda não tinha tocado) e o som assenta
        const size_t inicio = s.size();
        const float picoMais = pico (s, inicio - 4800, inicio);
        // 30 blocos = 160 ms; os picos medem-se nos últimos 100 ms, já depois do crossfade.
        p.loadNamModel (0, menos, erro);   toca (30, s);
        const float picoMenos = pico (s, s.size() - 4800, s.size());
        p.clearNamModel (0);               toca (30, s);
        const float picoDireto = pico (s, s.size() - 4800, s.size());
        const float saltoDireto = maiorSalto (s, s.size() - 4800, s.size());
        // v0.61: ao voltar o modelo volta o passa-alto de 5 Hz da tensão contínua, que demora uns
        // 100 ms a assentar (um desvio de 1 %, abaixo do que se ouve): mede-se depois disso.
        p.loadNamModel (0, mais, erro);    toca (60, s);
        const float picoFim = pico (s, s.size() - 4800, s.size());
        const float saltoTrocas = maiorSalto (s, inicio - 1, s.size());
        std::printf ("      Troca de modelo a tocar: pico x0,5 %.3f, x-0,5 %.3f, direto %.3f, de novo x0,5 %.3f; "
                     "maior salto entre amostras %.4f (no som direto, sem trocas: %.4f)\n",
                     picoMais, picoMenos, picoDireto, picoFim, saltoTrocas, saltoDireto);
        verifica (std::abs (picoMenos - picoMais) < 0.01f * picoMais && std::abs (picoFim - picoMais) < 0.01f * picoMais
                      && picoDireto > 1.8f * picoMais,
                  "NAM: trocar de modelo a tocar acaba no modelo novo (e 'Sem modelo' no som direto)");
        verifica (saltoTrocas < 1.2f * saltoDireto,
                  "NAM: trocar de modelo a tocar faz um crossfade, sem saltos (nem da polaridade trocada)");

        // Outra thread a trocar de modelo sem parar enquanto toca (como a janela ou um preset):
        // nunca espera, nunca rebenta e nunca deixa passar o som direto, que teria o dobro do pico.
        std::atomic<bool> acabou { false };
        std::thread trocador ([&]
        {
            juce::String e;
            for (int i = 0; i < 300; ++i)
                p.loadNamModel (0, i % 2 == 0 ? mais : menos, e);
            acabou = true;
        });
        std::vector<float> c;
        while (! acabou)
            toca (1, c);
        trocador.join();
        toca (20, c);
        const float picoTrocas = pico (c, 0, c.size());
        const bool numeros = std::all_of (c.begin(), c.end(), [] (float v) { return std::isfinite (v); });
        std::printf ("      300 trocas noutra thread, %d blocos tocados: pico %.3f (x0,5: %.3f; direto: %.3f)\n",
                     (int) (c.size() / (size_t) tamanho), picoTrocas, picoMais, picoDireto);
        verifica (numeros && picoTrocas < 1.05f * picoMais && p.getNamModelName (0) == "menos",
                  "NAM: trocas noutra thread enquanto toca nunca deixam passar o som direto");
    }

    {
        // Trocar de canal a tocar: o canal que sai e o que entra cruzam-se em 40 ms, à saída dos
        // modelos e à saída das IR. Dois casos com a polaridade trocada entre o Clean e o Crunch
        // (sem crossfade, a troca dava um salto): nos modelos (x0,5 e x-0,5, a mesma IR) e nas IR
        // (o mesmo modelo, IR com impulsos de sinais contrários).
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste canais");
        const auto mais = criaModeloNam (pasta.getChildFile ("mais.nam"), "Mais", "amp", {}, 0.5);
        const auto menos = criaModeloNam (pasta.getChildFile ("menos.nam"), "Menos", "amp", {}, -0.5);
        auto impulso = [&] (const char* nome, float valor)
        {
            juce::AudioBuffer<float> b (1, 64);
            b.clear();
            b.setSample (0, 0, valor);
            const auto f = pasta.getChildFile (nome);
            gravaWav (f, b, sr);
            return f;
        };
        const auto irMais = impulso ("ir mais.wav", 0.5f), irMenos = impulso ("ir menos.wav", -0.5f);

        auto trocas = [&] (const juce::File& modelo1, const juce::File& ir1, float& saltoTrocas, float& saltoNormal, double& polaridade)
        {
            const double taxa = 48000.0;
            const int tamanho = 256;
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, taxa, tamanho);
            liga (p, "amp", 0.0f);
            liga (p, "cab", 1.0f);
            p.prepareToPlay (taxa, tamanho);
            juce::String erro;
            p.loadNamModel (0, mais, erro);
            p.loadNamModel (1, modelo1, erro);
            p.loadImpulseResponse (0, irMais);
            p.loadImpulseResponse (1, ir1);
            juce::AudioBuffer<float> buf (2, tamanho);
            juce::MidiBuffer midi;
            buf.clear();
            p.processBlock (buf, midi);   // as IR chegam à convolução pela thread de áudio...
            juce::Thread::sleep (300);    // ... e preparam-se numa thread própria
            juce::int64 pos = 0;
            std::vector<float> entrada, saida;
            auto toca = [&] (int blocos)
            {
                for (int b = 0; b < blocos; ++b)
                {
                    buf.clear();
                    for (int i = 0; i < tamanho; ++i)
                    {
                        const float x = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (double) (pos + i) / taxa);
                        buf.setSample (0, i, x);
                        entrada.push_back (x);
                    }
                    pos += tamanho;
                    p.processBlock (buf, midi);
                    for (int i = 0; i < tamanho; ++i)
                        saida.push_back (buf.getSample (0, i));
                }
            };
            auto maiorSalto = [&] (size_t de, size_t ate)
            {
                float m = 0.0f;
                for (size_t i = de + 1; i < ate; ++i)
                    m = std::max (m, std::abs (saida[i] - saida[i - 1]));
                return m;
            };
            auto correlacao = [&] (size_t de, size_t ate)
            {
                double s = 0.0;
                for (size_t i = de; i < ate; ++i)
                    s += (double) saida[i] * entrada[i];
                return s;
            };
            toca (100);   // as IR entram e o som assenta
            const size_t inicio = saida.size();
            saltoNormal = maiorSalto (inicio - 4800, inicio);
            const double antes = correlacao (inicio - 4800, inicio);
            liga (p, "amp", 1.0f);
            toca (40);
            const double depois = correlacao (saida.size() - 4800, saida.size());
            liga (p, "amp", 0.0f);
            toca (40);
            saltoTrocas = maiorSalto (inicio - 1, saida.size());
            polaridade = depois / antes;   // negativa: o Crunch soa mesmo com a polaridade trocada
        };
        float saltoModelos = 0.0f, normalModelos = 0.0f, saltoIr = 0.0f, normalIr = 0.0f;
        double polaridadeModelos = 0.0, polaridadeIr = 0.0;
        trocas (menos, irMais, saltoModelos, normalModelos, polaridadeModelos);
        trocas (mais, irMenos, saltoIr, normalIr, polaridadeIr);
        std::printf ("      Troca de canal a tocar: maior salto %.4f com modelos opostos e %.4f com IR opostas (sem trocas: %.4f e %.4f)\n",
                     saltoModelos, saltoIr, normalModelos, normalIr);
        verifica (polaridadeModelos < 0.0 && polaridadeIr < 0.0, "canais: depois da troca soa o canal novo (o seu modelo e a sua IR)");
        verifica (saltoModelos < 1.3f * normalModelos && saltoIr < 1.3f * normalIr,
                  "canais: trocar de canal a tocar faz um crossfade, sem saltos (nos modelos e nas IR)");
    }

    {
        // O motor AVX2 (numa DLL; ver NamMotor.h): soa igual ao normal e é o que os modelos usam
        // quando o processador o tem. TONEDRAW_NAM_MOTOR=normal obriga ao normal.
        const bool cpu = nam_motor::processadorTemAvx2();
        const bool dll = nam_motor::dllAvx2Pronta();
        std::printf ("      Motor NAM: processador com AVX2: %s; DLL do motor AVX2: %s\n",
                     cpu ? "sim" : juce::String::fromUTF8 ("não").toRawUTF8(), dll ? "carregada" : juce::String::fromUTF8 ("não").toRawUTF8());
        const auto frase = sintetica::frase (48000.0);
        const std::vector<float> entrada (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        auto corre = [&] (nam_motor::Modelo& m, std::vector<float>& saida)
        {
            constexpr int tamanho = 256;
            m.reset (48000.0, tamanho);
            saida.assign (entrada.size(), 0.0f);
            std::vector<float> copia (entrada);
            const auto inicio = juce::Time::getMillisecondCounterHiRes();
            for (size_t pos = 0; pos + tamanho <= copia.size(); pos += tamanho)
                m.process (copia.data() + pos, saida.data() + pos, tamanho);
            return juce::Time::getMillisecondCounterHiRes() - inicio;
        };

        bool igual = true, motorCerto = true;
        for (auto* nome : { "wavenet_a1_standard.nam", "A2.nam" })
        {
            const juce::File ficheiro (juce::String (BACTONE_NAM_EXEMPLOS) + "/" + nome);
            juce::String erro;
            auto normal = nam_motor::carrega (ficheiro, erro, nam_motor::Motor::normal);
            auto avx2 = nam_motor::carrega (ficheiro, erro, nam_motor::Motor::avx2);
            if (normal == nullptr || avx2 == nullptr)
            {
                std::printf ("      %s não carregou: %s\n", nome, erro.toRawUTF8());
                igual = false;
                continue;
            }
            motorCerto = motorCerto && normal->motor() == nam_motor::Motor::normal
                         && (avx2->motor() == nam_motor::Motor::avx2) == dll;
            std::vector<float> a, b;
            double tNormal = 1.0e9, tAvx2 = 1.0e9;
            for (int vez = 0; vez < 3; ++vez)   // o melhor de três (a primeira aquece as caches)
            {
                tNormal = std::min (tNormal, corre (*normal, a));
                tAvx2 = std::min (tAvx2, corre (*avx2, b));
            }
            double sinal = 0.0, diferenca = 0.0;
            for (size_t i = 0; i < a.size(); ++i)
            {
                sinal += (double) a[i] * a[i];
                diferenca += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
            }
            const double nuloDb = 10.0 * std::log10 ((diferenca + 1.0e-30) / (sinal + 1.0e-30));
            std::printf ("      %s, %.1f s de guitarra: normal %.0f ms, %s %.0f ms (%.0f%% menos); diferença %.0f dB\n",
                         nome, (double) entrada.size() / 48000.0, tNormal, dll ? "AVX2" : "outra vez o normal", tAvx2,
                         100.0 * (1.0 - tAvx2 / tNormal), nuloDb);
            igual = igual && nuloDb < -90.0;
        }

        // O NamModel escolhe sozinho; a variável de ambiente obriga ao normal.
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        juce::String erro;
        auto automatico = NamModel::load (exemplo, 48000.0, 256, erro);
       #if JUCE_WINDOWS
        SetEnvironmentVariableW (L"TONEDRAW_NAM_MOTOR", L"normal");
        auto obrigado = NamModel::load (exemplo, 48000.0, 256, erro);
        SetEnvironmentVariableW (L"TONEDRAW_NAM_MOTOR", nullptr);
        const bool obrigadoNormal = obrigado != nullptr && ! obrigado->usesAvx2();
       #else
        const bool obrigadoNormal = true;
       #endif
        verifica (igual && motorCerto, "NAM: o motor AVX2 soa igual ao normal (diferença abaixo de -90 dB) nos modelos A1 e A2");
        verifica (automatico != nullptr && automatico->usesAvx2() == dll && obrigadoNormal,
                  "NAM: os modelos usam o motor AVX2 quando o PC o tem; TONEDRAW_NAM_MOTOR=normal obriga ao normal");
    }

    {
        // Modelos A2 (v0.65): o ficheiro traz o Lite e o Full (um "SlimmableContainer"). Com o Lite
        // toca o submodelo pequeno: igual a carregá-lo sozinho, com a loudness dele (a do contentor
        // é a do Full) e o nível de entrada do contentor (a calibração continua a valer). Vem o
        // Full; um modelo que não é A2 não muda com o Lite.
        const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        const juce::File wavenet (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste A2");
        pasta.deleteRecursively();
        pasta.createDirectory();
        const auto submodelos = juce::JSON::parse (a2.loadFileAsString())["config"]["submodels"];
        const auto soLite = pasta.getChildFile ("so-lite.nam");
        soLite.replaceWithText (juce::JSON::toString (submodelos[0]["model"], true));

        constexpr int blocoA2 = 256;
        std::vector<float> entrada (96000);
        for (size_t i = 0; i < entrada.size(); ++i)
        {
            const double t = (double) i / 48000.0;
            entrada[i] = (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t)
                                  + 0.1 * std::sin (juce::MathConstants<double>::twoPi * 659.0 * t));
        }
        auto toca = [&] (NamModel& m)
        {
            std::vector<float> s (entrada);
            for (size_t pos = 0; pos < s.size(); pos += blocoA2)
                m.process (s.data() + pos, (int) juce::jmin ((size_t) blocoA2, s.size() - pos));
            return s;
        };
        auto relativoDb = [] (const std::vector<float>& ref, const std::vector<float>& x)
        {
            double sinal = 0.0, resto = 0.0;
            for (size_t i = ref.size() / 2; i < ref.size(); ++i)
            {
                sinal += (double) ref[i] * ref[i];
                resto += ((double) ref[i] - x[i]) * ((double) ref[i] - x[i]);
            }
            return 10.0 * std::log10 ((resto + 1.0e-30) / (sinal + 1.0e-30));
        };

        juce::String erro;
        auto full = NamModel::load (a2, 48000.0, blocoA2, erro);
        auto lite = NamModel::load (a2, 48000.0, blocoA2, erro, 1, true);
        auto sozinho = NamModel::load (soLite, 48000.0, blocoA2, erro);
        auto wn = NamModel::load (wavenet, 48000.0, blocoA2, erro);
        auto wnLite = NamModel::load (wavenet, 48000.0, blocoA2, erro, 1, true);
        if (full == nullptr || lite == nullptr || sozinho == nullptr || wn == nullptr || wnLite == nullptr)
        {
            std::printf ("      A2: um modelo não carregou: %s\n", erro.toRawUTF8());
            verifica (false, "A2: o Lite toca o submodelo pequeno, com a loudness dele");
        }
        else
        {
            const auto sFull = toca (*full), sLite = toca (*lite), sSozinho = toca (*sozinho);
            const bool wnIgual = toca (*wn) == toca (*wnLite);
            const double liteVsSozinho = relativoDb (sSozinho, sLite), fullVsLite = relativoDb (sFull, sLite);
            const double normaDb = 20.0 * std::log10 ((double) lite->getOutputNormalisation() / full->getOutputNormalisation());

            // O CPU (o melhor de três): o Lite gasta uma fração do Full.
            auto tempo = [&] (NamModel& m)
            {
                double melhor = 1.0e9;
                for (int vez = 0; vez < 3; ++vez)
                {
                    const auto inicio = juce::Time::getMillisecondCounterHiRes();
                    toca (m);
                    melhor = std::min (melhor, juce::Time::getMillisecondCounterHiRes() - inicio);
                }
                return melhor;
            };
            const double msFull = tempo (*full), msLite = tempo (*lite);

            // O mesmo no motor AVX2 (no Windows com a DLL; senão é outra vez o normal).
            auto motorNormal = nam_motor::carrega (a2, erro, nam_motor::Motor::normal, 0.0);
            auto motorAvx2 = nam_motor::carrega (a2, erro, nam_motor::Motor::avx2, 0.0);
            double avx2VsNormal = 0.0;
            if (motorNormal != nullptr && motorAvx2 != nullptr)
            {
                std::vector<float> a (entrada.size()), b (entrada.size()), x (entrada);
                motorNormal->reset (48000.0, blocoA2);
                motorAvx2->reset (48000.0, blocoA2);
                for (size_t pos = 0; pos < x.size(); pos += blocoA2)
                {
                    motorNormal->process (x.data() + pos, a.data() + pos, blocoA2);
                    motorAvx2->process (x.data() + pos, b.data() + pos, blocoA2);
                }
                avx2VsNormal = relativoDb (a, b);
                // E o AVX2 com o Lite é o mesmo Lite (o tamanho atravessa a fronteira da DLL); o
                // NamModel junta a normalização da loudness.
                for (auto& v : b)
                    v *= lite->getOutputNormalisation();
                avx2VsNormal = std::max (avx2VsNormal, relativoDb (sLite, b));
            }
            std::printf ("      A2: Lite vs o submodelo sozinho %.0f dB; Full vs Lite %.1f dB; normalização do Lite %+.2f dB;"
                         " nível %.2f dBu; CPU Full %.0f ms, Lite %.0f ms (%.0f%%); AVX2 vs normal (Lite) %.0f dB\n",
                         liteVsSozinho, fullVsLite, normaDb, lite->getInputLevel(), msFull, msLite, 100.0 * msLite / msFull, avx2VsNormal);
            verifica (liteVsSozinho < -100.0 && fullVsLite > -40.0 && wnIgual,
                      "A2: o Lite toca o submodelo pequeno (o Full é outro som); um modelo que não é A2 não muda");
            verifica (lite->getOutputNormalisation() == sozinho->getOutputNormalisation() && std::abs (normaDb) < 6.0
                          && std::abs (lite->getInputLevel() - 14.76) < 1.0e-4,
                      "A2: o Lite fica com o volume medido nele (como o submodelo sozinho) e com o nível de entrada do contentor");
            verifica (avx2VsNormal < -90.0, "A2: o Lite soa igual no motor AVX2 e no normal");
            verificaTempo (msLite < 0.6 * msFull, "A2: o Lite gasta menos de 60% do CPU do Full");
        }
        pasta.deleteRecursively();
    }

    {
        // Reamostragem para 48 kHz e de volta, sem nada pelo meio: a latência é exata e fixa seja
        // qual for o tamanho dos blocos, nunca faltam amostras, e o som volta igual.
        bool latenciaCerta = true, semFalhas = true;
        double piorNivel = 0.0, piorNulo = -200.0, piorNuloAgudo = -200.0;
        juce::String latencias;
        for (const double taxa : { 44100.0, 88200.0, 96000.0, 32000.0, 192000.0 })
        {
            constexpr int maxBloco = 1024;
            resample::RoundTrip rt;
            rt.prepare (taxa, 48000.0, maxBloco);
            const int lat = rt.getLatency();
            latencias << (latencias.isEmpty() ? "" : ", ") << juce::String (taxa / 1000.0, 1) << " kHz: " << lat;

            // Em blocos de tamanho aleatório (1 a maxBloco), como um anfitrião desarrumado.
            auto passa = [&] (std::vector<float> sinal)
            {
                rt.reset();
                juce::Random aleatorio (42);
                for (size_t pos = 0; pos < sinal.size();)
                {
                    const int n = (int) juce::jmin ((size_t) aleatorio.nextInt ({ 1, maxBloco + 1 }), sinal.size() - pos);
                    rt.process (sinal.data() + pos, n, [] (float*, int) {});
                    pos += (size_t) n;
                }
                semFalhas = semFalhas && rt.getUnderflows() == 0;
                return sinal;
            };

            std::vector<float> impulso ((size_t) (taxa / 4), 0.0f);
            impulso[1000] = 1.0f;
            const auto r = passa (impulso);
            const auto pico = std::max_element (r.begin(), r.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); });
            latenciaCerta = latenciaCerta && (int) std::distance (r.begin(), pico) == 1000 + lat;

            // Senos abaixo do corte: o mesmo nível e, atrasados de 'lat', anulam-se com o original.
            for (const double hz : { 100.0, 1000.0, 5000.0, 15000.0 })
            {
                if (hz > 0.35 * juce::jmin (taxa, 48000.0))
                    continue;
                std::vector<float> seno ((size_t) (taxa / 2));
                for (size_t i = 0; i < seno.size(); ++i)
                    seno[i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / taxa);
                const auto s = passa (seno);
                double entrada = 0.0, saida = 0.0, resto = 0.0;
                for (size_t i = seno.size() / 2; i < seno.size(); ++i)
                {
                    const double original = seno[i - (size_t) lat];
                    entrada += original * original;
                    saida += (double) s[i] * s[i];
                    resto += (s[i] - original) * (s[i] - original);
                }
                piorNivel = juce::jmax (piorNivel, std::abs (10.0 * std::log10 (saida / entrada)));
                const double nulo = 10.0 * std::log10 (juce::jmax (1.0e-30, resto) / entrada);
                (hz > 10000.0 ? piorNuloAgudo : piorNulo) = juce::jmax (hz > 10000.0 ? piorNuloAgudo : piorNulo, nulo);
            }
        }
        std::printf ("      Reamostragem ida e volta: latência (amostras) %s\n", latencias.toRawUTF8());
        std::printf ("      Pior diferença de nível %.4f dB; resto depois de anular %.1f dB (até 5 kHz), %.1f dB (15 kHz)\n",
                     piorNivel, piorNulo, piorNuloAgudo);
        verifica (latenciaCerta, "reamostragem: o impulso sai exatamente com a latência anunciada, com blocos de qualquer tamanho");
        verifica (semFalhas, "reamostragem: nunca faltam amostras à saída");
        verifica (piorNivel < 0.05, "reamostragem: senos de 100 Hz a 15 kHz voltam ao mesmo nível (menos de 0,05 dB)");
        verifica (piorNulo < -60.0 && piorNuloAgudo < -40.0, "reamostragem: o som volta igual (anula-se com o original atrasado)");
    }

    {
        // NAM a 44,1 e a 96 kHz: o modelo (treinado a 48 kHz) corre reamostrado e soa como a 48 kHz.
        // Um seno de 300 Hz (um número inteiro de períodos às três taxas): a fundamental e os
        // harmónicos que o amp acrescenta têm de sair com a mesma amplitude.
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        auto harmonicos = [&] (double taxa, bool& reamostrado)
        {
            std::vector<double> amplitude (8, 0.0);
            juce::String erro;
            auto modelo = NamModel::load (exemplo, taxa, 256, erro);
            if (modelo == nullptr)
                return amplitude;
            reamostrado = modelo->isResampling();
            const int periodo = (int) std::lround (taxa / 300.0);
            const int aquecer = (int) taxa / 2, medir = periodo * 100;
            std::vector<float> x ((size_t) (aquecer + medir));
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 300.0 * (double) i / taxa);
            for (size_t pos = 0; pos < x.size(); pos += 256)
                modelo->process (x.data() + pos, (int) juce::jmin ((size_t) 256, x.size() - pos));
            for (int h = 1; h <= 8; ++h)
            {
                const double w = juce::MathConstants<double>::twoPi * 300.0 * h / taxa;
                double re = 0.0, im = 0.0;
                for (int i = 0; i < medir; ++i)
                {
                    re += x[(size_t) (aquecer + i)] * std::cos (w * i);
                    im += x[(size_t) (aquecer + i)] * std::sin (w * i);
                }
                amplitude[(size_t) h - 1] = 2.0 * std::sqrt (re * re + im * im) / medir;
            }
            return amplitude;
        };
        bool r48 = true, r44 = false, r96 = false;
        const auto a48 = harmonicos (48000.0, r48), a44 = harmonicos (44100.0, r44), a96 = harmonicos (96000.0, r96);
        double pior = a48[0] > 0.0 ? 0.0 : 99.0;
        std::printf ("      Harmónicos de 300 Hz (dB) a 48 / 44,1 / 96 kHz:");
        for (size_t h = 0; h < a48.size(); ++h)
        {
            auto db = [] (double a) { return 20.0 * std::log10 (juce::jmax (1.0e-12, a)); };
            std::printf (" %s%.1f/%.1f/%.1f", h == 0 ? "" : "| ", db (a48[h]), db (a44[h]), db (a96[h]));
            if (a48[h] > a48[0] * 0.003)   // os que estão a menos de 50 dB da fundamental
                pior = juce::jmax (pior, std::abs (db (a44[h]) - db (a48[h])), std::abs (db (a96[h]) - db (a48[h])));
        }
        std::printf ("\n      Pior diferença: %.3f dB\n", pior);
        verifica (! r48 && r44 && r96, "NAM: o modelo de 48 kHz só é reamostrado quando o programa corre a outra taxa");
        verifica (pior < 0.2, "NAM: a 44,1 e a 96 kHz o modelo soa como a 48 kHz (harmónicos a menos de 0,2 dB)");

        // No processador, a 44,1 kHz: a latência anunciada passa a ser a da reamostragem, e o som
        // direto (num canal sem modelo) espera a diferença, para os canais ficarem alinhados.
        const double taxa = 44100.0;
        auto cliqueNoClean = [&] (bool comModelo, int& latencia, double& reamostrado)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, taxa, bloco);
            liga (p, "amp", 0.0f);
            liga (p, "cab", 0.0f);
            p.prepareToPlay (taxa, bloco);
            juce::String erro;
            if (comModelo)
                p.loadNamModel (1, exemplo, erro);   // no Crunch; o clique passa no Clean (sem modelo)
            latencia = p.getLatencySamples();
            reamostrado = p.getNamResampleRate (1);

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int i = 0; i < 20; ++i) { buf.clear(); p.processBlock (buf, midi); }
            std::vector<float> saida;
            for (int b = 0; b < 4; ++b)
            {
                buf.clear();
                if (b == 0) buf.setSample (0, 0, 0.3f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            const auto pico = std::max_element (saida.begin(), saida.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); });
            return (int) std::distance (saida.begin(), pico);
        };
        int latSem = 0, latCom = 0;
        double taxaSem = 0.0, taxaCom = 0.0;
        const int picoSem = cliqueNoClean (false, latSem, taxaSem), picoCom = cliqueNoClean (true, latCom, taxaCom);
        juce::String erro;
        // O processador carrega os modelos com a Qualidade do PC (Alta, 2x, se não houver ficheiro).
        BactoneProcessor qual;
        const auto sozinho = NamModel::load (exemplo, taxa, bloco, erro, qual.getNamQuality());
        const int latModelo = sozinho != nullptr ? sozinho->getLatencySamples() : -1;
        std::printf ("      A 44,1 kHz: latência sem modelo %d, com modelo %d (reamostragem %d); clique do Clean na amostra %d e %d\n",
                     latSem, latCom, latModelo, picoSem, picoCom);
        verifica (taxaSem == 0.0 && taxaCom == 48000.0, "NAM: a janela sabe que o modelo do canal corre a 48 kHz, reamostrado");
        // v0.40: sem modelos fica só a latência do Overdrive na Qualidade de origem (4x, poucas
        // amostras, conta sempre, ligado ou não); a do modelo soma-se (está depois dele).
        fx::Overdrive odSo;
        odSo.prepare (taxa, bloco);
        const int latOd = odSo.getQualityLatency (fx::Overdrive::qualidadeDoParametro (0));
        verifica (latCom == latSem + latModelo, "NAM: a latência anunciada inclui a da reamostragem");
        verifica (latSem == latOd && latOd < 10 && picoCom - picoSem == latCom - latSem,
                  "NAM: sem modelos só há a latência do Overdrive (poucas amostras), e o som direto espera a do modelo de outro canal (canais alinhados)");
    }

    {
        // Qualidade (v0.64): o modelo a 2x e a 4x (as fases em cópias do modelo). A 48 kHz, um seno
        // de 300 Hz dá os mesmos harmónicos que a 1x e, atrasado da latência anunciada, anula-se
        // com o de 1x; um seno agudo com ganho alto dobra muito menos para baixo dos 20 kHz (o que
        // não é harmónico: aliasing); a 96 kHz um modelo de 48 kHz a 2x não reamostra (latência 0).
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        constexpr int n = 1 << 16, blocoQ = 256;
        auto corre = [&] (int fator, double taxa, double hz, float nivel, int& latencia, int& fases, double& ms)
        {
            std::vector<float> x;
            juce::String erro;
            auto modelo = NamModel::load (exemplo, taxa, blocoQ, erro, fator);
            if (modelo == nullptr)
                return x;
            latencia = modelo->getLatencySamples();
            fases = modelo->getOversampling();
            const int aquecer = 16384;
            x.resize ((size_t) (aquecer + n));
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = nivel * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / taxa);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (size_t pos = 0; pos < x.size(); pos += blocoQ)
                modelo->process (x.data() + pos, (int) juce::jmin ((size_t) blocoQ, x.size() - pos));
            ms = (juce::Time::getMillisecondCounterHiRes() - t0) / ((double) x.size() / taxa);
            x.erase (x.begin(), x.begin() + aquecer);
            return x;
        };
        // Aliasing: um seno num número inteiro de períodos em n amostras (bin 4245, 3,11 kHz). A
        // saída repete-se de n em n: a energia fica em bins inteiros, os harmónicos nos múltiplos
        // de 4245 abaixo do Nyquist, o resto (até 20 kHz) é o que dobrou.
        auto asr = [&] (const std::vector<float>& y)
        {
            std::vector<float> d ((size_t) n * 2, 0.0f);
            std::copy (y.begin(), y.begin() + n, d.begin());
            juce::dsp::FFT fft (16);
            fft.performFrequencyOnlyForwardTransform (d.data());
            double harm = 0.0, resto = 0.0;
            const int lim = (int) (20000.0 / 48000.0 * n);
            for (int k = 1; k < lim; ++k)
                (k % 4245 == 0 ? harm : resto) += (double) d[(size_t) k] * d[(size_t) k];
            return 10.0 * std::log10 (resto / harm + 1.0e-30);
        };
        const double agudo = 4245.0 * 48000.0 / n;
        int lat1 = 0, lat2 = 0, lat4 = 0, f1 = 0, f2 = 0, f4 = 0, lat96 = -1, f96 = 0, latA = 0, fA = 0;
        double ms1 = 0.0, ms2 = 0.0, ms4 = 0.0, msA = 0.0;
        const auto a1 = corre (1, 48000.0, agudo, 0.5f, lat1, f1, ms1), a2 = corre (2, 48000.0, agudo, 0.5f, lat2, f2, ms2),
                   a4 = corre (4, 48000.0, agudo, 0.5f, lat4, f4, ms4);
        const auto s1 = corre (1, 48000.0, 300.0, 0.3f, latA, fA, msA), s2 = corre (2, 48000.0, 300.0, 0.3f, lat2, f2, msA);
        corre (2, 96000.0, 300.0, 0.3f, lat96, f96, msA);
        const bool fezTudo = ! a1.empty() && ! a2.empty() && ! a4.empty() && ! s1.empty() && ! s2.empty();
        double nulo = 0.0, ref = 0.0;
        if (fezTudo)
            for (int i = 4096; i < n - 4096; ++i)
            {
                const double d = s2[(size_t) (i + lat2)] - s1[(size_t) i];
                nulo += d * d;
                ref += (double) s1[(size_t) i] * s1[(size_t) i];
            }
        const double nuloDb = 10.0 * std::log10 (nulo / juce::jmax (1.0e-30, ref) + 1.0e-30);
        const double asr1 = fezTudo ? asr (a1) : 0.0, asr2 = fezTudo ? asr (a2) : 0.0, asr4 = fezTudo ? asr (a4) : 0.0;
        std::printf ("      Qualidade NAM (A1, 48 kHz): aliasing de um seno de 3,1 kHz %.1f dB (1x), %.1f dB (2x), %.1f dB (4x);"
                     " 300 Hz a 2x contra 1x: resto %.1f dB; latência %d / %d / %d amostras; a 96 kHz com 2x: latência %d (%d fases);"
                     " CPU %.1f / %.1f / %.1f ms por segundo de áudio\n",
                     asr1, asr2, asr4, nuloDb, lat1, lat2, lat4, lat96, f96, ms1, ms2, ms4);
        verifica (fezTudo && f1 == 1 && f2 == 2 && f4 == 4 && lat1 == 0 && lat2 > 0 && lat2 <= 48 && lat4 <= 48,
                  "qualidade NAM: 2x e 4x correm as fases em cópias do modelo, com menos de 1 ms de latência a 48 kHz");
        verifica (asr2 < asr1 - 10.0 && asr4 <= asr2 + 1.0, "qualidade NAM: a 2x e a 4x o seno agudo com ganho alto dobra muito menos (10 dB ou mais)");
        verifica (nuloDb < -35.0, "qualidade NAM: a 2x o som é o de 1x (atrasado da latência anunciada, anula-se)");
        verifica (lat96 == 0 && f96 == 2, "qualidade NAM: a 96 kHz um modelo de 48 kHz a 2x corre as duas fases sem reamostrar");

        // No processador: a Qualidade é do PC (fica num ficheiro), vem Alta (2x), e mudá-la volta a
        // carregar o modelo do canal com o fator novo.
        const auto ficheiro = pastaTeste.getChildFile ("Qualidade.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        int deOrigem = 0, normal = 0, maxima = 0, lida = 0;
        {
            BactoneProcessor p;
            p.setNamQualityFile (ficheiro);
            p.setPlayConfigDetails (1, 2, 48000.0, bloco);
            p.prepareToPlay (48000.0, bloco);
            juce::String erro;
            p.loadNamModel (1, exemplo, erro);
            deOrigem = p.getNamOversampling (1);
            p.setNamQuality (1);
            normal = p.getNamOversampling (1);
            p.setNamQuality (4);
            maxima = p.getNamOversampling (1);
        }
        {
            BactoneProcessor p;
            p.setNamQualityFile (ficheiro);
            lida = p.getNamQuality();
        }
        std::printf ("      Qualidade no processador: de origem %dx, Normal %dx, Máxima %dx, lida do ficheiro %dx\n", deOrigem, normal, maxima, lida);
        verifica (deOrigem >= 2 && normal == 1 && maxima == 4 && lida == 4,
                  "qualidade NAM: vem a Automática (2x ou 4x), mudar recarrega o modelo do canal, e fica guardada para a próxima vez");
        ficheiro.deleteFile();
    }

    {
        // v0.79: a Qualidade automática mede a distorção do modelo ao carregar (4x nos de muito
        // ganho, 2x nos outros) e desce um degrau quando o CPU não chega (o A2 para o Lite primeiro).
        const auto ficheiro = pastaTeste.getChildFile ("Qualidade-auto.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        juce::String erro;
        bool coerentes = true;
        for (auto* nome : { "wavenet.nam", "wavenet_a1_standard.nam", "A2.nam" })
        {
            const juce::File f (juce::String (BACTONE_NAM_EXEMPLOS) + "/" + nome);
            auto m = NamModel::load (f, 48000.0, bloco, erro, 0);
            if (m == nullptr) { coerentes = false; continue; }
            const int esperado = m->getDistorcao() >= NamModel::distorcaoMuitoGanho ? 4 : 2;
            std::printf ("      Automática: %s distorce %.2f -> %dx\n", nome, m->getDistorcao(), m->getOversampling());
            coerentes = coerentes && m->getOversampling() == esperado && m->getDistorcao() >= 0.0 && m->getDistorcao() <= 1.0;
            auto teto = NamModel::load (f, 48000.0, bloco, erro, 0, false, 1);
            coerentes = coerentes && teto != nullptr && teto->getOversampling() == 1;
        }
        verifica (coerentes, "qualidade NAM: a Automática escolhe 4x pela distorção medida (2x nos outros) e respeita o teto do CPU");

        BactoneProcessor p;
        p.setNamQualityFile (ficheiro);
        p.setPlayConfigDetails (1, 2, 48000.0, bloco);
        p.prepareToPlay (48000.0, bloco);
        const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        const juce::File wn (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        p.loadNamModel (0, a2, erro);
        const bool vemAuto = p.getNamQuality() == 0 && p.getNamA2Modo() == 0 && ! p.getNamA2Lite();
        const bool aguenta = ! p.verificaCarga (0.9f) && ! p.verificaCarga (0.9f) && ! p.verificaCarga (0.3f) && ! p.verificaCarga (0.9f);
        const bool desceLite = ! p.verificaCarga (0.9f) && p.verificaCarga (0.9f) && p.getNamA2Lite();
        p.clearNamModel (0);
        // (v1.02) A captura do Overdrive segue a mesma escolha: Full ou Lite, e o automático também a conta.
        p.setNamA2Modo (1);
        p.loadCapturaOd (a2, erro);
        const bool capturaFull = ! p.getCapturaOdLite();
        p.setNamA2Modo (2);
        const bool capturaLite = p.getCapturaOdLite();
        p.setNamA2Modo (0);
        const bool parada = ! p.verificaCarga (0.9f) && ! p.verificaCarga (0.9f) && ! p.verificaCarga (0.9f) && ! p.getCapturaOdLite();
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) fx::Overdrive::captura);
        const bool desceCaptura = ! p.verificaCarga (0.9f) && ! p.verificaCarga (0.9f) && p.verificaCarga (0.9f) && p.getCapturaOdLite();
        verifica (capturaFull && capturaLite && parada && desceCaptura,
                  "captura (v1.02): num A2 toca o Full ou o Lite como nos canais, e desce para o Lite quando o CPU não chega");
        liga (p, "od_on", 0.0f);
        p.clearCapturaOd();
        p.loadNamModel (1, wn, erro);
        const int antes = p.getNamOversampling (1);
        for (int k = 0; k < 3; ++k)
            p.verificaCarga (0.95f);
        const int depois = p.getNamOversampling (1);
        p.setNamA2Modo (1);
        const bool fixoFull = ! p.getNamA2Lite();
        std::printf ("      Automática no processador: A2 desce para o Lite: %s; WaveNet %dx -> %dx\n", desceLite ? "sim" : "não", antes, depois);
        verifica (vemAuto && aguenta && desceLite && depois == antes / 2 && fixoFull,
                  "qualidade NAM: com o CPU acima de 75% durante 3 s desce um degrau (A2 para o Lite, depois as fases); escolher o Full fica Full");
        ficheiro.deleteFile();

        // (v1.03) O automático lembra-se do nível deste PC: uma sessão a descer não chega (pode ter sido um
        // acaso), à segunda a seguinte já arranca aí; escolher o Automático outra vez esquece-o.
        auto sessao = [&] (int descidas)
        {
            BactoneProcessor q;
            q.setNamQualityFile (ficheiro);
            q.setPlayConfigDetails (1, 2, 48000.0, bloco);
            q.prepareToPlay (48000.0, bloco);
            q.loadNamModel (0, a2, erro);
            const auto arranque = std::make_pair (q.getNamA2Lite(), q.getNamTetoAuto());
            int desceu = 0;
            for (int k = 0; k < 20 && desceu < descidas; ++k)
                desceu += q.verificaCarga (1.2f) ? 1 : 0;
            return arranque;
        };
        const auto s1 = sessao (2), s2 = sessao (2), s3 = sessao (0), s4 = sessao (0);
        int segundosAMais = 0;
        {
            BactoneProcessor q;
            q.setNamQualityFile (ficheiro);
            q.setNamA2Modo (0);
            q.setNamQuality (0);
            q.setPlayConfigDetails (1, 2, 48000.0, bloco);
            q.prepareToPlay (48000.0, bloco);
            q.loadNamModel (0, a2, erro);
            while (segundosAMais < 5 && ! q.verificaCarga (1.2f))
                ++segundosAMais;
        }
        const auto topo = std::make_pair (false, 4);
        std::printf ("      Automático aprendido: arranques %d/%dx, %d/%dx, %d/%dx, %d/%dx; acima de 100%% desce em %d s\n", (int) s1.first, s1.second,
                     (int) s2.first, s2.second, (int) s3.first, s3.second, (int) s4.first, s4.second, segundosAMais + 1);
        ficheiro.deleteFile();
        verifica (s1 == topo && s2 == topo && s3.first && s3.second < 4 && s4 == s3 && segundosAMais + 1 == 2,
                  "qualidade NAM (v1.03): o nível a que o automático desceu em duas sessões fica para as seguintes; acima de 100% desce em 2 s");
    }

    {
        // v0.79: o Aperto corta os graves antes do modelo (um modelo "Linear" neutro deixa medir).
        auto rms = [&] (float aperto, double hz)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, 48000.0, bloco);
            liga (p, "amp", 0.0f);
            liga (p, "cab", 0.0f);
            liga (p, "nam_tight", aperto);
            p.prepareToPlay (48000.0, bloco);
            juce::String erro;
            p.loadNamModel (0, modeloNeutro(), erro);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            int conta = 0;
            for (int pos = 0; pos < 48000; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (pos + i) / 48000.0));
                p.processBlock (buf, midi);
                if (pos >= 24000)
                    for (int i = 0; i < bloco; ++i, ++conta)
                        soma += (double) buf.getSample (0, i) * buf.getSample (0, i);
            }
            return std::sqrt (soma / juce::jmax (1, conta));
        };
        const double grave = 20.0 * std::log10 (rms (200.0f, 60.0) / rms (0.0f, 60.0));
        const double agudo = 20.0 * std::log10 (rms (200.0f, 2000.0) / rms (0.0f, 2000.0));
        std::printf ("      Aperto a 200 Hz: 60 Hz %.1f dB, 2 kHz %.2f dB\n", grave, agudo);
        verifica (grave < -15.0 && std::abs (agudo) < 0.2, "Aperto: corta os graves antes do modelo e deixa os agudos");
    }

    {
        // v0.79: a IR passa à taxa do programa com o reamostrador dos modelos: um impulso de 44,1 kHz
        // a 48 kHz fica plano até aos 18 kHz (±0,1 dB) e com a mesma energia.
        juce::AudioBuffer<float> ir (1, 2048);
        ir.clear();
        ir.setSample (0, 100, 1.0f);
        const auto r = BactoneProcessor::reamostraIr (ir, 44100.0, 48000.0);
        const int ordem = 13, n = 1 << ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<float> dados ((size_t) n * 2, 0.0f);
        for (int i = 0; i < juce::jmin (n, r.getNumSamples()); ++i)
            dados[(size_t) i] = r.getSample (0, i);
        fft.performFrequencyOnlyForwardTransform (dados.data());
        double pior = 0.0;
        const float ref = juce::jmax (1.0e-9f, dados[1]);
        for (int k = 1; k * 48000.0 / n <= 18000.0; ++k)
            pior = juce::jmax (pior, std::abs (20.0 * std::log10 (juce::jmax (1.0e-9f, dados[(size_t) k]) / ref)));
        int pico = 0;
        for (int i = 0; i < r.getNumSamples(); ++i)
            if (std::abs (r.getSample (0, i)) > std::abs (r.getSample (0, pico)))
                pico = i;
        std::printf ("      IR 44,1 -> 48 kHz: %d -> %d amostras, pico na %d, desvio até 18 kHz %.3f dB\n",
                     ir.getNumSamples(), r.getNumSamples(), pico, pior);
        verifica (std::abs (r.getNumSamples() - 2229) <= 1 && std::abs (pico - 109) <= 1 && pior < 0.1,
                  "IR: reamostrada para a taxa do programa sem atraso e plana até aos 18 kHz");

        // Fase mínima: um impulso atrasado 60 amostras com um eco passa a começar logo, com a mesma energia.
        juce::AudioBuffer<float> eco (1, 1024);
        eco.clear();
        eco.setSample (0, 60, 1.0f);
        eco.setSample (0, 90, -0.5f);
        const auto m = BactoneProcessor::faseMinima (eco);
        int picoM = 0;
        double energiaM = 0.0;
        for (int i = 0; i < m.getNumSamples(); ++i)
        {
            energiaM += (double) m.getSample (0, i) * m.getSample (0, i);
            if (std::abs (m.getSample (0, i)) > std::abs (m.getSample (0, picoM)))
                picoM = i;
        }
        std::printf ("      Fase mínima: pico na amostra %d (era 60), energia %.3f (era 1,250)\n", picoM, energiaM);
        verifica (picoM <= 1 && std::abs (energiaM - 1.25) < 0.01, "IR: a fase mínima tira o atraso e guarda a energia");
    }

    {
        // Calibração da entrada. O "wavenet.nam" dos exemplos foi captado com a placa a +18,3 dBu:
        // com a nossa placa a +12,3 dBu, o modelo recebe -6 dB, e tem de soar exatamente como sem
        // calibração com o Gain a 2,5 (também -6 dB). Um modelo que não diz o nível não muda.
        const auto ficheiro = pastaTeste.getChildFile ("Calibracao.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        const juce::File comNivel (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        const juce::File semNivel (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");

        auto toca = [&] (const juce::File& modelo, bool calibrar, float gain, double& calibracaoDb)
        {
            BactoneProcessor p;
            p.setCalibrationFile (ficheiro);
            p.setNamBibliotecaPasta (pastaTeste.getChildFile ("biblioteca vazia"));
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 1.0f);
            liga (p, "gain", gain);
            liga (p, "cab", 0.0f);
            p.setInputCalibration (calibrar, 12.3);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            p.loadNamModel (1, modelo, erro);
            calibracaoDb = p.getNamCalibrationDb (1);

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            std::vector<float> s;
            for (int pos = 0; pos < (int) sr; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (pos + i) / sr));
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    s.push_back (buf.getSample (0, i));
            }
            return s;
        };
        // A diferença entre duas saídas, na segunda metade (já sem rampas), relativa à primeira, em dB.
        auto diferenca = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double sinal = 0.0, resto = 0.0;
            for (size_t i = a.size() / 2; i < a.size() && i < b.size(); ++i)
            {
                sinal += (double) a[i] * a[i];
                resto += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
            }
            return 10.0 * std::log10 (juce::jmax (1.0e-30, resto) / juce::jmax (1.0e-30, sinal));
        };

        double calCom = 0.0, calDesligada = 0.0, calGain = 0.0, calSemNivel = 0.0, calSemNivelDesligada = 0.0;
        const auto calibrado = toca (comNivel, true, 5.0f, calCom);
        const auto gainAbaixo = toca (comNivel, false, 2.5f, calGain);
        const auto semCalibrar = toca (comNivel, false, 5.0f, calDesligada);
        const auto semNivelCal = toca (semNivel, true, 5.0f, calSemNivel);
        const auto semNivelSem = toca (semNivel, false, 5.0f, calSemNivelDesligada);
        const double igualAoGain = diferenca (calibrado, gainAbaixo), mudou = diferenca (calibrado, semCalibrar);
        const double semNivelIgual = diferenca (semNivelCal, semNivelSem);
        std::printf ("      Calibração: placa +12,3 dBu, modelo +18,3 dBu -> %.2f dB; calibrado vs Gain -6 dB: %.1f dB;"
                     " vs sem calibrar: %.1f dB; modelo sem nível: %.2f dB (%.1f dB)\n",
                     calCom, igualAoGain, mudou, calSemNivel, semNivelIgual);
        // O motor do NAM guarda o nível do modelo num float: 18,3 fica 18,3000008.
        verifica (std::abs (calCom + 6.0) < 1.0e-4 && calDesligada == 0.0 && calSemNivel == 0.0,
                  "calibração: soma à entrada a diferença entre a placa e o nível do modelo (só se ligada e se o modelo diz)");
        verifica (igualAoGain < -80.0 && mudou > -20.0, "calibração: calibrar 6 dB abaixo soa igual a baixar o Gain 6 dB");
        verifica (semNivelIgual < -120.0, "calibração: um modelo que não diz o nível soa igual com ou sem calibração");

        // v0.79: com o nível típico da biblioteca (a mediana dos modelos que o dizem), os que não dizem
        // calibram-se com ele.
        {
            std::vector<biblioteca::Modelo> lista (4);
            lista[0].nivelEntrada = 10.0; lista[1].nivelEntrada = 18.0; lista[2].nivelEntrada = 14.0;
            const double mediana = biblioteca::nivelTipico (lista);
            const bool semNenhum = std::isnan (biblioteca::nivelTipico (std::vector<biblioteca::Modelo> (2)));
            BactoneProcessor p;
            p.setCalibrationFile (ficheiro);
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.setInputCalibration (true, 12.3);
            p.prepareToPlay (sr, bloco);
            p.setNamNivelTipico (mediana);
            juce::String erro;
            p.loadNamModel (1, semNivel, erro);
            const double estimado = p.getNamCalibrationDb (1);
            biblioteca::Modelo lido;
            const bool leu = biblioteca::leNam (comNivel, lido, erro) && std::abs (lido.nivelEntrada - 18.3) < 1.0e-3;
            std::printf ("      Nível típico da biblioteca: %.1f dBu; modelo sem nível com a placa a +12,3: %.2f dB\n", mediana, estimado);
            verifica (mediana == 14.0 && semNenhum && std::abs (estimado + 1.7) < 1.0e-6 && p.namNivelEstimado (1) && leu,
                      "calibração: um modelo sem nível usa a mediana dos níveis da biblioteca");
        }

        // Fica no ficheiro (é da placa) e um estado guardado, ou um preset, não lhe mexe.
        BactoneProcessor a;
        a.setCalibrationFile (ficheiro);
        a.setInputCalibration (true, 16.0);
        BactoneProcessor outro;
        juce::MemoryBlock estado;
        outro.getStateInformation (estado);
        BactoneProcessor b;
        b.setCalibrationFile (ficheiro);
        b.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (b.isInputCalibrationOn() && b.getInterfaceDbu() == 16.0,
                  "calibração: fica guardada no ficheiro, e um estado guardado ou um preset não lhe mexe");

        // Na lista do amp: escolher o nível da placa liga a calibração e mostra o que ela faz.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::String erro;
        p.loadNamModel (0, comNivel, erro);
        const auto antes = stage->ampMenu (0);
        const bool desligadaNaLista = opcoes (antes.menu).joinIntoString ("\n").contains ("30*:")
                                      && ! p.isInputCalibrationOn();
        antes.escolhe (opcao (antes.menu, "+16 dBu"));
        const auto depois = opcoes (stage->ampMenu (0).menu).joinIntoString ("\n");
        std::printf ("      Lista da calibração: %s\n", depois.fromFirstOccurrenceOf ("56", true, false)
                                                                .upToFirstOccurrenceOf ("\n", false, false).toRawUTF8());
        verifica (desligadaNaLista && p.isInputCalibrationOn() && p.getInterfaceDbu() == 16.0 && depois.contains ("56*:+16 dBu")
                      && depois.contains (juce::String::fromUTF8 ("a entrada fica -2,3 dB"))
                      && pastaJanela().getChildFile ("Calibracao.xml").existsAsFile(),
                  "calibração: na lista do amp, escolher o nível da placa liga-a e mostra quanto muda a entrada");
    }

    {
        // v0.65: a calibração pergunta-se uma vez, só quando um canal tem um modelo que diz o nível
        // da captura. Qualquer escolha (Calibrar ou «Agora não») conta, e fica no ficheiro.
        const auto ficheiro = pastaTeste.getChildFile ("Calibracao-pergunta.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        const juce::File comNivel (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        const juce::File semNivel (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        bool antes = false, semNivelNaoPergunta = false, comNivelPergunta = false, depois = false, lida = false, agoraNao = false;
        {
            BactoneProcessor p;
            p.setCalibrationFile (ficheiro);
            juce::String erro;
            antes = ! p.isCalibrationAsked() && ! p.calibrationQuestionPending();
            p.loadNamModel (0, semNivel, erro);
            semNivelNaoPergunta = ! p.calibrationQuestionPending();
            p.loadNamModel (2, comNivel, erro);
            comNivelPergunta = p.calibrationQuestionPending();
            p.setInputCalibration (true, 12.0);
            depois = p.isCalibrationAsked() && ! p.calibrationQuestionPending() && p.isInputCalibrationOn();
        }
        {
            BactoneProcessor p;
            p.setCalibrationFile (ficheiro);
            lida = p.isCalibrationAsked() && p.isInputCalibrationOn() && p.getInterfaceDbu() == 12.0;
        }
        ficheiro.deleteFile();
        {
            BactoneProcessor p;
            p.setCalibrationFile (ficheiro);
            p.setInputCalibration (false, p.getInterfaceDbu());   // «Agora não»
            BactoneProcessor q;
            q.setCalibrationFile (ficheiro);
            juce::String erro;
            q.loadNamModel (1, comNivel, erro);
            agoraNao = q.isCalibrationAsked() && ! q.isInputCalibrationOn() && ! q.calibrationQuestionPending();
        }
        ficheiro.deleteFile();
        verifica (antes && semNivelNaoPergunta && comNivelPergunta && depois && lida && agoraNao,
                  "calibração: pergunta-se uma vez, ao haver um modelo que diz o nível; «Agora não» também conta");

        // O texto da pergunta, nas duas línguas (sem textos por traduzir).
        const auto pt = stage::StageView::calibrationQuestionText (14.76);
        lingua::fixa (lingua::Lingua::en);
        lingua::limpaFaltas();
        const auto en = stage::StageView::calibrationQuestionText (14.76);
        const auto faltas = lingua::faltas();
        lingua::limpaFaltas();
        lingua::fixa (lingua::Lingua::pt);
        verifica (pt.contains ("+14,8 dBu") && pt.contains ("+12 dBu") && en.contains ("+14.8 dBu") && faltas.isEmpty(),
                  "calibração: a pergunta diz o nível do modelo e sugere +12 dBu, em português e em inglês");
    }

    {
        // v0.65: na biblioteca, a qualidade da captura (o ESR do treino, com os limites do treinador
        // oficial) e os A2 (o Full e o Lite no mesmo ficheiro). O A2 de exemplo tem os metadados no
        // fim (depois de 650 KB de pesos): junta-se-lhe um ESR para ver que se lê lá também.
        using biblioteca::notaCaptura;
        const juce::File wavenet (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        const juce::File lstm (juce::String (BACTONE_NAM_EXEMPLOS) + "/lstm.nam");
        const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste ESR");
        pasta.deleteRecursively();
        pasta.createDirectory();
        auto json = juce::JSON::parse (a2.loadFileAsString());
        auto* treino = new juce::DynamicObject();
        treino->setProperty ("validation_esr", 0.0063);
        json["metadata"].getDynamicObject()->setProperty ("training", juce::var (treino));
        const auto a2Esr = pasta.getChildFile ("A2 com ESR.nam");
        a2Esr.replaceWithText (juce::JSON::toString (json, true));

        biblioteca::Modelo mW, mL, mA, mE;
        juce::String erro;
        const bool leu = biblioteca::leNam (wavenet, mW, erro) && biblioteca::leNam (lstm, mL, erro)
                         && biblioteca::leNam (a2, mA, erro) && biblioteca::leNam (a2Esr, mE, erro);
        const auto qW = biblioteca::qualidadeCaptura (mW.esr), qE = biblioteca::qualidadeCaptura (mE.esr);
        lingua::fixa (lingua::Lingua::en);
        lingua::limpaFaltas();
        const auto qWen = biblioteca::qualidadeCaptura (mW.esr);
        const auto faltas = lingua::faltas();
        lingua::limpaFaltas();
        lingua::fixa (lingua::Lingua::pt);
        std::printf ("      ESR: wavenet %s, lstm %s, A2 %s (A2 %d); com ESR: %s (A2 %d); em inglês: %s\n",
                     qW.toRawUTF8(), std::isnan (mL.esr) ? "sem" : "?", std::isnan (mA.esr) ? "sem" : "?", (int) mA.a2,
                     qE.toRawUTF8(), (int) mE.a2, qWen.toRawUTF8());
        verifica (leu && qW == juce::String::fromUTF8 ("captura fraca (ESR 0,133)") && std::isnan (mL.esr) && std::isnan (mA.esr)
                      && biblioteca::qualidadeCaptura (mL.esr).isEmpty() && qWen == "weak capture (ESR 0.133)" && faltas.isEmpty(),
                  "biblioteca: lê o ESR do treino (validation_esr) e diz a qualidade da captura; sem ESR não diz nada");
        verifica (mA.a2 && mE.a2 && ! mW.a2 && ! mL.a2 && qE == juce::String::fromUTF8 ("captura ótima (ESR 0,0063)"),
                  "biblioteca: os A2 (Full e Lite num ficheiro) ficam marcados, e o ESR lê-se nos metadados do fim");
        verifica (notaCaptura (0.0099) == 0 && notaCaptura (0.01) == 1 && notaCaptura (0.0349) == 1 && notaCaptura (0.035) == 2
                      && notaCaptura (0.0999) == 2 && notaCaptura (0.1) == 3 && notaCaptura (0.2999) == 3 && notaCaptura (0.3) == 4
                      && notaCaptura (std::numeric_limits<double>::quiet_NaN()) == -1,
                  "biblioteca: a nota da captura usa os limites do treinador oficial (0,01, 0,035, 0,1 e 0,3)");
        pasta.deleteRecursively();
    }

    {
        // v0.65: a escolha dos A2 (Full ou Lite) é do PC, como a Qualidade: fica no mesmo ficheiro e
        // recarrega os modelos dos canais. O Full trocado pelo Lite a meio acaba a tocar como o Lite
        // escolhido desde o início. Na lista do amp: a escolha, o [A2] e a qualidade da captura.
        const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        const juce::File wavenet (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");
        const auto qualidade = pastaTeste.getChildFile ("Qualidade-a2.xml");
        const auto calibracao = pastaTeste.getChildFile ("Calibracao-a2.xml");
        pastaTeste.createDirectory();
        qualidade.deleteFile();
        calibracao.deleteFile();
        auto toca = [&] (bool liteAntes, bool trocaAMeio)
        {
            BactoneProcessor p;
            p.setNamQualityFile (qualidade);
            p.setCalibrationFile (calibracao);
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 1.0f);
            liga (p, "cab", 0.0f);
            p.prepareToPlay (sr, bloco);
            p.setNamA2Lite (liteAntes);
            juce::String erro;
            p.loadNamModel (1, a2, erro);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            std::vector<float> s;
            for (int pos = 0; pos < (int) sr; pos += bloco)
            {
                if (trocaAMeio && pos >= (int) sr / 2 && pos < (int) sr / 2 + bloco)
                    p.setNamA2Lite (true);
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (pos + i) / sr));
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    s.push_back (buf.getSample (0, i));
            }
            return s;
        };
        // A diferença no último quarto, relativa à primeira, em dB.
        auto quarto = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double sinal = 0.0, resto = 0.0;
            for (size_t i = a.size() * 3 / 4; i < a.size() && i < b.size(); ++i)
            {
                sinal += (double) a[i] * a[i];
                resto += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
            }
            return 10.0 * std::log10 ((resto + 1.0e-30) / (sinal + 1.0e-30));
        };
        const auto liteDesdeOInicio = toca (true, false), trocado = toca (false, true), soFull = toca (false, false);
        const double trocadoVsLite = quarto (liteDesdeOInicio, trocado), fullVsLite = quarto (liteDesdeOInicio, soFull);

        bool vemFull = false, guardou = false;
        {
            qualidade.deleteFile();
            BactoneProcessor p;
            p.setNamQualityFile (qualidade);
            vemFull = ! p.getNamA2Lite();
            p.setNamQuality (4);
            p.setNamA2Lite (true);
            BactoneProcessor q;
            q.setNamQualityFile (qualidade);
            guardou = q.getNamA2Lite() && q.getNamQuality() == 4;
        }
        std::printf ("      A2 no processador: trocado a meio vs Lite %.0f dB, Full vs Lite %.1f dB\n", trocadoVsLite, fullVsLite);
        verifica (vemFull && guardou, "A2: vem o Full; o Lite fica guardado com a Qualidade, para a próxima vez");
        verifica (trocadoVsLite < -80.0 && fullVsLite > -40.0, "A2: escolher o Lite volta a carregar o modelo do canal com o Lite");

        // Na lista do amp (com os modelos na biblioteca da janela).
        qualidade.deleteFile();
        BactoneProcessor p;
        p.setNamQualityFile (qualidade);
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto biblio = pastaJanela().getChildFile ("NAM");
        biblio.createDirectory();
        wavenet.copyFileTo (biblio.getChildFile ("wavenet.nam"));
        a2.copyFileTo (biblio.getChildFile ("A2.nam"));
        const auto menu = stage->ampMenu (0);
        const auto texto = opcoes (menu.menu).joinIntoString ("\n");
        const bool fullMarcado = marcada (menu.menu, "o Full, e o Lite se");
        menu.escolhe (opcao (menu.menu, "Lite: cerca de"));
        const bool liteMarcado = marcada (stage->ampMenu (0).menu, "Lite: cerca de");
        verifica (texto.contains (juce::String::fromUTF8 ("captura fraca (ESR 0,133)")) && texto.contains ("[A2]") && fullMarcado
                      && p.getNamA2Lite() && liteMarcado && qualidade.existsAsFile(),
                  "A2: a lista do amp mostra a qualidade da captura e os A2, e escolhe o Full ou o Lite");
        editor.reset();
        qualidade.deleteFile();
        calibracao.deleteFile();
    }

    {
        // Categorias da lista dos modelos (limpo, crunch, distorcido): os nomes de uma biblioteca
        // a sério (só aqui, como texto), o tone_type dos metadados e a escolha do utilizador.
        using biblioteca::Categoria;
        struct Caso { const char* nome; const char* pastas; Categoria esperada; };
        const Caso casos[] = {
            { "[AMP] Lynx50-CL Ch1-Lo Spankin Tele - DI", "", Categoria::limpo },
            { "[AMP] UBER.BLUE-Mar412-CLEAN Cookie - DI", "", Categoria::limpo },
            { "Uberschall Capture 16 Clean - Emil Rohbe", "", Categoria::limpo },
            { "Tim R Fender TwinVerb Norm Bright", "", Categoria::limpo },
            { "73 Twin N676 DI", "Fender/Twin Reverb", Categoria::limpo },
            { "Mesa Boogie Mark IIC+ Compressed Clean", "", Categoria::limpo },
            { "[AMP] PRS.ARC50C-CLEAN Clean Shovel - DI", "", Categoria::limpo },
            { "SLAMMIN_DUMBLE_FORD_CLN_KLEAN_S", "", Categoria::limpo },
            { "Fender Bassman 50 - Normal Channel - Bright Off - G1", "", Categoria::limpo },
            { "[AMP] Mes.BADLND-S 100W VARC CLEAN Divine Sheep #04 - DI", "", Categoria::limpo },
            { "[POW] PRS.ARC50C-CL P5 D5 (Mesa4x12) - DI", "", Categoria::limpo },
            { "SLAMMIN_MARSHALL_J45_V3_LOCUT_P8_S", "", Categoria::crunch },
            { "Marshall 1959BJA HIGH 2", "", Categoria::crunch },
            { "JCM800 2203 - P5 B5 M5 T5 MV5 G6 - AZG - 700", "", Categoria::crunch },
            { "[AMP] Lynx50-CL Ch1-Hi One Dime - DI", "", Categoria::crunch },
            { "[AMP] Mes.BADLND-S 100W VARC CLEAN Rock-Crunch #01 - DI", "", Categoria::crunch },
            { "Fender Bassman 50 - Normal Channel - Bright Off - G2", "", Categoria::crunch },
            { "[AMP] PRS.ARC50C-LEAD Rhino - DI", "", Categoria::distorcido },
            { "[PRE] PRS.ARC50C-LEAD Sphere of Pain", "", Categoria::distorcido },
            { "[AMP] UBER.BLUE-Mar412-LEAD Rosemary - DI", "", Categoria::distorcido },
            { "JCM800 2203 - P5 B5 M5 T5 MV6 G10 - AZG - 700", "", Categoria::distorcido },
            { "[AMP] Mes.BADLND-S 100W BOLD CRUSH Noon #05 - DI", "", Categoria::distorcido },
            { "Mesa Boogie IIC+ Combo Fat Gain", "", Categoria::distorcido },
            { "3. MESA DUAL RECTIFIER 2025 _ RHYTHM #3", "", Categoria::distorcido },
        };
        int certos = 0;
        for (const auto& c : casos)
        {
            const auto obtida = biblioteca::categoriaAutomatica ({}, juce::String (c.nome) + " " + juce::String (c.pastas).replaceCharacter ('/', ' '));
            if (obtida == c.esperada)
                ++certos;
            else
                std::printf ("      Categoria errada: \"%s\" deu %s\n", c.nome, biblioteca::chaveCategoria (obtida).toRawUTF8());
        }
        const int total = (int) (sizeof (casos) / sizeof (casos[0]));
        std::printf ("      Categorias pelo nome: %d de %d certas\n", certos, total);
        verifica (certos == total, "biblioteca: categorias pelo nome (limpo, crunch, distorcido) numa biblioteca a sério");

        // O tone_type passa à frente das palavras; sem pistas, crunch; "G12" é um altifalante.
        const bool peloTom = biblioteca::categoriaAutomatica ("clean", "Rhino LEAD") == Categoria::limpo
                             && biblioteca::categoriaAutomatica ("hi_gain", "Twin Clean") == Categoria::distorcido
                             && biblioteca::categoriaAutomatica ("fuzz", "") == Categoria::distorcido
                             && biblioteca::categoriaAutomatica ("overdrive", "") == Categoria::distorcido
                             && biblioteca::categoriaAutomatica ("crunch", "Clean") == Categoria::crunch
                             && biblioteca::categoriaAutomatica ({}, "Amp X") == Categoria::crunch
                             && biblioteca::categoriaAutomatica ({}, "Twin G12 Clean") == Categoria::limpo
                             && biblioteca::categoriaAutomatica ({}, "Classico") == Categoria::crunch;   // "cl" só como palavra
        verifica (peloTom, "biblioteca: categorias pelo tone_type dos metadados, e crunch sem pistas");

        // A escolha do utilizador fica no ".categorias" da biblioteca e passa à frente; Automático tira-a.
        const auto pastaCat = pastaTeste.getChildFile ("Biblioteca categorias");
        const auto limpoNome = criaModeloNam (pastaCat.getChildFile ("Fender").getChildFile ("Twin Clean.nam"), "Twin Clean", "amp");
        criaModeloNam (pastaCat.getChildFile ("Lead.nam"), "Rhino LEAD", "amp");
        auto lista = biblioteca::modelosNam (pastaCat);
        auto catDe = [&lista] (const juce::String& nome)
        {
            for (const auto& m : lista)
                if (m.nome == nome)
                    return m;
            return biblioteca::Modelo();
        };
        const bool antes = catDe ("Twin Clean").categoria == Categoria::limpo && catDe ("Rhino LEAD").categoria == Categoria::distorcido;
        const bool gravou = biblioteca::escolheCategoria (pastaCat, limpoNome, Categoria::distorcido);
        const auto linhaGravada = pastaCat.getChildFile (".categorias").loadFileAsString().trim();
        lista = biblioteca::modelosNam (pastaCat);
        const bool escolhida = catDe ("Twin Clean").categoria == Categoria::distorcido && catDe ("Twin Clean").categoriaEscolhida;
        const bool procuraLead = biblioteca::procura (catDe ("Twin Clean"), "lead") && biblioteca::procura (catDe ("Rhino LEAD"), "distorcido")
                                 && ! biblioteca::procura (catDe ("Rhino LEAD"), "limpo");
        biblioteca::escolheCategoria (pastaCat, limpoNome, Categoria::automatica);
        lista = biblioteca::modelosNam (pastaCat);
        const bool voltou = catDe ("Twin Clean").categoria == Categoria::limpo && ! catDe ("Twin Clean").categoriaEscolhida
                            && ! pastaCat.getChildFile (".categorias").exists();
        std::printf ("      .categorias: \"%s\"\n", linhaGravada.toRawUTF8());
        verifica (antes && gravou && linhaGravada == "Fender/Twin Clean.nam\tdistorcido" && escolhida && procuraLead && voltou,
                  "biblioteca: a categoria escolhida fica no .categorias, passa à frente, procura-se, e Automático volta à adivinhada");

        // (21/12/2026) Mudar o nome: fica no ".nomes" da biblioteca, o .nam não muda; vazio ou igual ao
        // original volta ao original (e o ficheiro sai).
        const auto tamanhoAntes = limpoNome.getSize();
        const bool mudou = biblioteca::escolheNome (pastaCat, limpoNome, "O Meu Limpo");
        lista = biblioteca::modelosNam (pastaCat);
        const bool comNome = catDe ("O Meu Limpo").ficheiro == limpoNome && catDe ("O Meu Limpo").nomeOriginal == "Twin Clean"
                             && catDe ("Twin Clean").ficheiro == juce::File() && biblioteca::nomeProprio (pastaCat, limpoNome) == "O Meu Limpo"
                             && pastaCat.getChildFile (".nomes").loadFileAsString().trim() == "Fender/Twin Clean.nam\tO Meu Limpo"
                             && limpoNome.getSize() == tamanhoAntes;
        biblioteca::escolheNome (pastaCat, limpoNome, "Twin Clean");
        lista = biblioteca::modelosNam (pastaCat);
        const bool igualVolta = catDe ("Twin Clean").ficheiro == limpoNome && ! pastaCat.getChildFile (".nomes").exists();
        biblioteca::escolheNome (pastaCat, limpoNome, "Outro\tnome");
        biblioteca::escolheNome (pastaCat, limpoNome, "");
        lista = biblioteca::modelosNam (pastaCat);
        const bool vazioVolta = catDe ("Twin Clean").ficheiro == limpoNome && biblioteca::nomeProprio (pastaCat, limpoNome).isEmpty();
        verifica (mudou && comNome && igualVolta && vazioVolta,
                  "biblioteca: mudar o nome de um NAM fica no .nomes (o .nam não muda); vazio ou o original voltam ao original");
    }

    {
        // v1.02: os modelos que vêm com o programa aparecem com nomes sem marcas (".nomes-de-origem",
        // que acompanha sempre o programa), nas pastas dos tones e sem o equipamento no detalhe;
        // o nome sem marcas é o «original». E na primeira vez, um modelo em cada canal.
        using biblioteca::Categoria;
        const auto t = pastaTeste.getChildFile ("Nomes de origem");
        t.deleteRecursively();
        const auto origem = t.getChildFile ("Modelos"), nam = t.getChildFile ("NAM"), ir = t.getChildFile ("IR");
        const juce::String base = "Tone3000 (livres)/Amplificador e coluna/";
        const auto limpo = criaModeloNam (origem.getChildFile ("NAM/" + base + "Two Rock Studio Signature + OX Box 2x12 Two Rock Cab (V2)/All 5s Traditional.nam"),
                                          "Two Rock All 5s", "amp_cab", "Two Rock");
        criaModeloNam (origem.getChildFile ("NAM/" + base + "Marshall jubilee 2555x/Marshall Jubilee.nam"), "Jubilee", "amp_cab", "Marshall");
        criaModeloNam (origem.getChildFile ("NAM/Tone3000 (livres)/Pedais/Klon/KLON 2.nam"), "Klon", "pedal", "Klon");
        const auto nomes = origem.getChildFile ("NAM/.nomes-de-origem");
        nomes.replaceWithText (base + "Two Rock Studio Signature + OX Box 2x12 Two Rock Cab (V2)/\tBoutique Studio Head + 2x12\n"
                               + base + "Two Rock Studio Signature + OX Box 2x12 Two Rock Cab (V2)/All 5s Traditional.nam\tBoutique Studio Head + 2x12 All 5s Traditional\n"
                               + base + "Marshall jubilee 2555x/Marshall Jubilee.nam\tBritish Silver Head\n");
        const int copiados = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
        const auto copiado = nam.getChildFile (base + "Two Rock Studio Signature + OX Box 2x12 Two Rock Cab (V2)/All 5s Traditional.nam");
        auto lista = biblioteca::modelosNam (nam);
        auto doFicheiro = [&lista] (const juce::File& f)
        {
            for (const auto& m : lista)
                if (m.ficheiro == f)
                    return m;
            return biblioteca::Modelo {};
        };
        const auto m = doFicheiro (copiado);
        const bool semMarcas = m.nome == "Boutique Studio Head + 2x12 All 5s Traditional" && m.nomeOriginal == m.nome
                               && ! m.detalhe.contains ("Two Rock") && m.pastas.joinIntoString ("/").contains ("Boutique Studio Head + 2x12")
                               && ! m.pastas.joinIntoString ("/").contains ("Two Rock")
                               && biblioteca::nomeProprio (nam, copiado) == m.nome && biblioteca::nomeDeOrigem (nam, copiado) == m.nome;
        // Mudar o nome passa por cima; voltar ao original volta ao sem marcas.
        biblioteca::escolheNome (nam, copiado, "O Meu Limpo");
        lista = biblioteca::modelosNam (nam);
        const bool mudou = doFicheiro (copiado).nome == "O Meu Limpo";
        biblioteca::escolheNome (nam, copiado, "Boutique Studio Head + 2x12 All 5s Traditional");
        lista = biblioteca::modelosNam (nam);
        const bool voltou = doFicheiro (copiado).nome == m.nome && ! nam.getChildFile (".nomes").exists();
        // Os nomes acompanham o programa mesmo depois da primeira cópia (quem já tinha os modelos).
        nomes.replaceWithText (base + "Marshall jubilee 2555x/Marshall Jubilee.nam\tBritish Silver Head 2\n");
        const int segunda = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
        lista = biblioteca::modelosNam (nam);
        const bool acompanha = segunda == 0 && doFicheiro (nam.getChildFile (base + "Marshall jubilee 2555x/Marshall Jubilee.nam")).nome == "British Silver Head 2";

        // As IR têm o mesmo: o nome e a pasta sem marcas, procura-se por ele, e muda-se o nome.
        {
            const auto wav = ir.getChildFile ("Tone3000 (livres)/Mesa 2x12/DarkDays-Mesa2x12-V30_SM57.wav");
            const auto outra = ir.getChildFile ("Minha.wav");
            // Aqui só contam os nomes: o conteúdo não se lê.
            for (const auto& f : { wav, outra })
            {
                f.getParentDirectory().createDirectory();
                f.replaceWithText ("uma IR");
            }
            origem.getChildFile ("IR").createDirectory();
            origem.getChildFile ("IR/.nomes-de-origem").replaceWithText ("Tone3000 (livres)/Mesa 2x12/\tCalifornian 2x12\n"
                "Tone3000 (livres)/Mesa 2x12/DarkDays-Mesa2x12-V30_SM57.wav\tCalifornian 2x12 SM57\n");
            biblioteca::juntaModelosDeOrigem (origem, nam, ir);
            const auto pastas = biblioteca::pastasParaMostrar (wav, ir);
            const auto nome = biblioteca::nomeParaMostrar (ir, wav);
            const bool semMarca = nome == "Californian 2x12 SM57" && pastas.joinIntoString ("/") == "Tone3000 (livres)/Californian 2x12"
                                  && biblioteca::nomeParaMostrar (ir, outra) == "Minha" && biblioteca::pastasParaMostrar (outra, ir).isEmpty();
            const bool procura = biblioteca::procuraIr (wav, pastas, "californian sm57", nome) && ! biblioteca::procuraIr (outra, {}, "californian", "Minha");
            biblioteca::escolheNome (ir, wav, "A Minha Coluna");
            const bool dado = biblioteca::nomeParaMostrar (ir, wav) == "A Minha Coluna";
            biblioteca::escolheNome (ir, wav, "");
            const bool deVolta = biblioteca::nomeParaMostrar (ir, wav) == nome && wav.loadFileAsString() == "uma IR";
            verifica (semMarca && procura && dado && deVolta,
                      "biblioteca (v1.02): as IR que vêm com o programa têm nomes sem marcas, procuram-se por eles e podem mudar de nome (o ficheiro não muda)");
        }

        // O modelo de cada canal: o escolhido se lá está, senão o melhor (não pedal, da categoria, com coluna).
        const auto paraLimpo = biblioteca::modeloPorOmissao (lista, Categoria::limpo, nam);
        const auto paraLead = biblioteca::modeloPorOmissao (lista, Categoria::distorcido, nam);
        bool lidos = true;
        {
            BactoneProcessor p;
            juce::String erro;
            p.loadNamModel (1, modeloNeutro(), erro);
            p.poeModelosPorOmissao (nam);
            lidos = p.getNamModelFile (0) == copiado && p.getNamModelFile (1) == modeloNeutro()
                    && p.getNamModelFile (2) != juce::File() && ! biblioteca::ePedal (doFicheiro (p.getNamModelFile (2)));
        }
        std::printf ("      %d copiados; lead: %s\n", copiados, paraLead.getFileName().toRawUTF8());
        verifica (copiados == 3 && semMarcas && mudou && voltou && acompanha && paraLimpo == copiado && paraLead != juce::File()
                      && ! paraLead.getFileName().contains ("KLON") && lidos,
                  "biblioteca: os modelos que vêm com o programa têm nomes sem marcas (e pastas), o original é o sem marcas; e na primeira vez um modelo em cada canal");
        t.deleteRecursively();
    }

    {
        // Biblioteca de NAM e IR: os metadados, se o modelo tem cabine, importar sem duplicar e a
        // escolha do utilizador para os modelos que não dizem.
        using biblioteca::Cabine;
        const auto pasta = pastaTeste.getChildFile ("Biblioteca NAM");
        const auto pastaIr = pastaTeste.getChildFile ("Biblioteca IR");
        const auto fora = pastaTeste.getChildFile ("Descarregados");
        const auto comCab = criaModeloNam (fora.getChildFile ("Plexi com cabine.nam"), "Plexi 1959", "amp_cab", "Marshall");
        const auto semCab = criaModeloNam (fora.getChildFile ("Twin.nam"), "Twin Reverb", "amp");
        const auto semInfo = criaModeloNam (fora.getChildFile ("Misterio.nam"), "", "");

        biblioteca::Modelo m;
        juce::String erro;
        const bool leuComCab = biblioteca::leNam (comCab, m, erro) && m.nome == "Plexi 1959" && m.cabine == Cabine::incluida
                               && m.detalhe.contains ("Marshall");
        const bool leuSemInfo = biblioteca::leNam (semInfo, m, erro) && m.nome == "Misterio" && m.cabine == Cabine::desconhecida;
        verifica (leuComCab && leuSemInfo && biblioteca::cabineDe (semCab) == Cabine::precisa
                      && biblioteca::cabineDoTipo ("amp_pedal_cab") == Cabine::incluida && biblioteca::cabineDoTipo ("preamp") == Cabine::precisa,
                  "biblioteca: lê o nome do modelo NAM e se já tem cabine (ou se precisa, ou se não diz)");

        const auto a = biblioteca::importa (comCab, pasta, erro);
        const auto b = biblioteca::importa (comCab, pasta, erro);
        const auto outro = criaModeloNam (fora.getChildFile ("outra").getChildFile ("Plexi com cabine.nam"), "Outro Plexi", "amp");
        const auto c = biblioteca::importa (outro, pasta, erro);
        const auto lixo = fora.getChildFile ("lixo.nam");
        lixo.replaceWithText ("isto nao e um modelo");
        juce::String erroLixo;
        const auto d = biblioteca::importa (lixo, pasta, erroLixo);
        verifica (a.getParentDirectory() == pasta && a.existsAsFile() && b == a && c.getFileName() == "Plexi com cabine (2).nam"
                      && d == juce::File() && erroLixo.isNotEmpty() && biblioteca::modelosNam (pasta).size() == 2,
                  "biblioteca: importa sem duplicar, dá outro nome a um modelo diferente e recusa o que não é um modelo");

        juce::AudioBuffer<float> impulso (1, 2000);
        impulso.clear();
        impulso.setSample (0, 0, 0.5f);
        const auto ir = fora.getChildFile ("Cabine 4x12.wav");
        gravaWav (ir, impulso, sr);
        const auto falsa = fora.getChildFile ("falsa.wav");
        falsa.replaceWithText ("nao e audio");
        juce::String erroFalsa;
        verifica (biblioteca::importa (ir, pastaIr, erro).existsAsFile() && biblioteca::importa (falsa, pastaIr, erroFalsa) == juce::File()
                      && erroFalsa.isNotEmpty() && biblioteca::irs (pastaIr).size() == 1,
                  "biblioteca: importa IR de cabine e recusa um .wav que não se lê");

        // Um .wav comprido (a demo de um pack, uma música) não é uma IR de coluna, e um modelo de
        // uma arquitetura que o motor não conhece não entra na biblioteca.
        juce::AudioBuffer<float> demo (1, (int) (sr * 3.0));
        demo.clear();
        demo.setSample (0, 0, 0.5f);
        const auto musica = fora.getChildFile ("Demo do pack.wav");
        gravaWav (musica, demo, sr);
        juce::String erroMusica, erroEstranho;
        const bool recusouMusica = biblioteca::importa (musica, pastaIr, erroMusica) == juce::File() && erroMusica.contains ("3.0 s");
        auto json = juce::JSON::parse (semCab);
        json.getDynamicObject()->setProperty ("architecture", "Transformer");
        const auto estranho = fora.getChildFile ("Estranho.nam");
        estranho.replaceWithText (juce::JSON::toString (json));
        const bool recusouEstranho = biblioteca::importa (estranho, pasta, erroEstranho) == juce::File() && erroEstranho.isNotEmpty();
        std::printf ("      Recusados: \"%s\" | \"%s\"\n", erroMusica.toRawUTF8(), erroEstranho.toRawUTF8());
        verifica (recusouMusica && recusouEstranho && biblioteca::irs (pastaIr).size() == 1 && ! pasta.getChildFile ("Estranho.nam").exists()
                      && biblioteca::cabineDoTipo ("pedal") == Cabine::pedal,
                  "biblioteca: recusa um .wav de mais de 2 s como IR e um modelo que o motor não carrega; um pedal é só pedal");

        {
            // As mesmas recusas em inglês (as mensagens aparecem no ecrã).
            lingua::fixa (lingua::Lingua::en);
            lingua::limpaFaltas();
            const auto lixoEn = fora.getChildFile ("lixo-en.nam");
            lixoEn.replaceWithText ("isto nao e um modelo");
            const auto texto = fora.getChildFile ("notas.txt");
            texto.replaceWithText ("nada");
            juce::String eLixo, eFalsa, eMusica, eTexto, eNada, eEstranho, eModelo;
            biblioteca::importa (lixoEn, pasta, eLixo);
            biblioteca::importa (falsa, pastaIr, eFalsa);
            biblioteca::importa (musica, pastaIr, eMusica);
            biblioteca::importa (texto, pasta, eTexto);
            biblioteca::importa (fora.getChildFile ("nao existe.nam"), pasta, eNada);
            biblioteca::importa (estranho, pasta, eEstranho);
            NamModel::load (fora.getChildFile ("nao existe.nam"), sr, 256, eModelo);
            const auto faltas = lingua::faltas();
            lingua::limpaFaltas();
            lingua::fixa (lingua::Lingua::pt);
            std::printf ("      Em ingles: \"%s\" | \"%s\" | \"%s\" | \"%s\"\n", eLixo.toRawUTF8(), eMusica.toRawUTF8(),
                         eTexto.toRawUTF8(), eEstranho.toRawUTF8());
            juce::StringArray todos { eLixo, eFalsa, eMusica, eTexto, eNada, eEstranho, eModelo };
            bool semAcentos = true;
            for (const auto& e : todos)
                semAcentos = semAcentos && e.isNotEmpty() && ! e.containsAnyOf (juce::String::fromUTF8 ("áàâãçéêíóôõú"));
            verifica (semAcentos && faltas.isEmpty() && eMusica == "It doesn't look like a cabinet IR: it's 3.0 s long (an IR is shorter than 2 s)."
                          && eNada == "The file doesn't exist." && eModelo == eNada && eTexto.startsWith ("Only NAM models"),
                      "língua: as mensagens de erro da biblioteca e do modelo NAM saem em inglês");
        }

        const auto naBiblioteca = biblioteca::importa (semInfo, pasta, erro);
        const bool escolheu = biblioteca::escolheCabine (naBiblioteca, Cabine::incluida) && biblioteca::cabineDe (naBiblioteca) == Cabine::incluida;
        biblioteca::leNam (naBiblioteca, m, erro);
        const bool marcada = m.escolhida;
        const bool voltou = biblioteca::escolheCabine (naBiblioteca, Cabine::desconhecida) && biblioteca::cabineDe (naBiblioteca) == Cabine::desconhecida
                            && ! pasta.getChildFile (".cabines").exists();
        verifica (escolheu && marcada && voltou, "biblioteca: o utilizador diz se um modelo tem cabine, e pode voltar ao que o ficheiro diz");

        // Um modelo que já tem cabine: a IR do canal não se aplica; num modelo que precisa de
        // cabine, aplica-se.
        auto saida = [&] (const juce::File& modelo, bool cabine, const juce::File& irCabine)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "cab", cabine ? 1.0f : 0.0f);
            p.prepareToPlay (sr, bloco);
            juce::String e;
            p.loadNamModel (0, modelo, e);
            if (irCabine != juce::File())
                p.loadImpulseResponse (0, irCabine);
            juce::Thread::sleep (200);   // a IR prepara-se numa thread própria
            return processaFrase (p, sr, bloco);
        };
        auto diferenca = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y)
        {
            float mx = 0.0f;
            for (int i = 0; i < juce::jmin (x.getNumSamples(), y.getNumSamples()); ++i)
                mx = juce::jmax (mx, std::abs (x.getSample (0, i) - y.getSample (0, i)));
            return mx;
        };
        const float comCabIr = diferenca (saida (a, true, ir), saida (a, false, {}));
        const float semCabDif = diferenca (saida (semCab, true, ir), saida (semCab, false, {}));
        std::printf ("      Cabine ligada/desligada: modelo com cabine %.6f (IR); sem cabine %.3f\n", comCabIr, semCabDif);
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.loadNamModel (1, a, erro);
        q.loadNamModel (2, semCab, erro);
        verifica (comCabIr < 1.0e-6f && semCabDif > 0.01f && q.cabinetSkipped (1) && ! q.cabinetSkipped (2)
                      && ! q.cabinetSkipped (0),
                  "NAM: num canal com um modelo que já tem cabine, a cabine não se aplica (não fica cabine dupla)");

        // No Palco: importar (pelo botão ou a arrastar) põe o modelo e a IR na biblioteca e no
        // canal; o que não entra é dito.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        liga (p, "cab", 0.0f);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto erros = stage->importFiles (juce::StringArray (semCab.getFullPathName(), ir.getFullPathName(), lixo.getFullPathName()), 2);
        const auto bibliotecaJanela = pastaJanela().getChildFile ("NAM");
        verifica (erros.size() == 1 && erros[0].startsWith ("lixo.nam") && p.getNamModelFile (2).getParentDirectory() == bibliotecaJanela
                      && p.getImpulseResponseFile (2).getParentDirectory() == pastaJanela().getChildFile ("IR")
                      && p.getImpulseResponseFile (0) == juce::File() && p.params.getRawParameterValue ("cab")->load() > 0.5f,
                  "Palco: importar põe o modelo e a IR no canal (e liga a cabine), e diz o que não entrou");

        // Uma pasta (um pack de modelos): o modelo entra no canal, a IR do pack entra na biblioteca
        // mas não troca a cabine, e a demo comprida não entra. Uma pasta com mais de 50 ficheiros
        // não importa nada.
        const auto pack = pastaTeste.getChildFile ("Pack de modelos");
        criaModeloNam (pack.getChildFile ("JCM800.nam"), "JCM800", "amp");
        gravaWav (pack.getChildFile ("Cab do pack.wav"), impulso, sr);
        gravaWav (pack.getChildFile ("Demo.wav"), demo, sr);
        const auto irAntes = p.getImpulseResponseFile (0);
        const auto errosPack = stage->importFiles (juce::StringArray (pack.getFullPathName()), 0);
        const auto irsJanela = pastaJanela().getChildFile ("IR");
        const bool packBem = errosPack.size() == 1 && errosPack[0].startsWith ("Demo.wav") && p.getNamModelName (0) == "JCM800"
                             && p.getImpulseResponseFile (0) == irAntes && irsJanela.getChildFile ("Cab do pack.wav").existsAsFile();
        const auto grande = pastaTeste.getChildFile ("Pasta grande");
        grande.createDirectory();
        for (int k = 0; k < 51; ++k)
            gravaWav (grande.getChildFile ("ir" + juce::String (k) + ".wav"), impulso, sr);
        const auto errosGrande = stage->importFiles (juce::StringArray (grande.getFullPathName()), 0);
        const bool grandeRecusada = errosGrande.size() == 1 && errosGrande[0].contains ("51") && biblioteca::irs (irsJanela).size() == 2;
        std::printf ("      Pasta: %s | %s\n", errosPack.joinIntoString (" / ").toRawUTF8(), errosGrande.joinIntoString (" / ").toRawUTF8());
        verifica (packBem && grandeRecusada,
                  "Palco: uma pasta importa os modelos e as IR (sem trocar a cabine nem aceitar uma demo), e uma pasta grande não importa nada");
        verifica (stage->isInterestedInFileDrag ({ "C:/x/modelo.nam" }) && stage->isInterestedInFileDrag ({ "C:/x/cab.wav" })
                      && ! stage->isInterestedInFileDrag ({ "C:/x/notas.txt" }),
                  "Palco: aceita arrastar modelos NAM e IR (e mais nada)");
    }

    {
        // O Gain e os Graves/Médios/Agudos, pelo processador inteiro: com um modelo no canal, o
        // Gain é o nível que entra no modelo e o equalizador vem depois dele; sem modelo, a
        // guitarra passa direta e nenhum deles mexe no som.
        auto nivelEm = [&] (const char* id, float valor, double hz, bool comModelo = true)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "cab", 0.0f);
            liga (p, id, valor);
            p.prepareToPlay (sr, bloco);
            if (comModelo)
                poeModeloNeutro (p, 0);
            const int total = (int) (sr * 0.5);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            int contados = 0;
            for (int pos = 0; pos < total; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, (float) (0.02 * std::sin (juce::MathConstants<double>::twoPi * hz * (pos + i) / sr)));
                p.processBlock (buf, midi);
                if (pos > total / 2)
                    for (int i = 0; i < bloco; ++i, ++contados)
                        soma += juce::square ((double) buf.getSample (0, i));
            }
            return juce::Decibels::gainToDecibels (std::sqrt (soma / contados));
        };
        auto sobe = [&] (const char* id, double hz, bool comModelo)
        {
            return nivelEm (id, 10.0f, hz, comModelo) - nivelEm (id, 0.0f, hz, comModelo);
        };
        const double gain = sobe ("gain", 1000.0, true), graves = sobe ("bass", 80.0, true),
                     medios = sobe ("mid", 700.0, true), agudos = sobe ("treble", 6000.0, true);
        const double semModelo = std::abs (sobe ("gain", 1000.0, false)) + std::abs (sobe ("bass", 80.0, false))
                               + std::abs (sobe ("mid", 700.0, false)) + std::abs (sobe ("treble", 6000.0, false));
        std::printf ("      0 -> 10 com o modelo neutro: Gain %+.1f dB, Graves %+.1f dB a 80 Hz, Médios %+.1f dB a 700 Hz,"
                     " Agudos %+.1f dB a 6 kHz; sem modelo, os quatro mexem %.2f dB\n", gain, graves, medios, agudos, semModelo);
        verifica (std::abs (gain - 24.0) < 0.5, "amp: o Gain mexe no nível que entra no modelo (-12 a +12 dB)");
        verifica (graves > 15.0 && medios > 15.0 && agudos > 15.0, "amp: cada botão do equalizador sobe a sua zona depois do modelo");
        verifica (semModelo < 0.1, "amp: sem modelo, a guitarra passa direta (o Gain e o equalizador não mexem no som)");
    }

    // --- Arpejador ---

    // Acorde de guitarra sintético: cada corda com 10 harmónicos que decaem (os agudos mais depressa).
    auto acorde = [&] (std::initializer_list<int> notas, double segundos, bool distorcido, int semente)
    {
        const int n = (int) (sr * segundos);
        std::vector<float> x ((size_t) n, 0.0f);
        juce::Random r (semente);
        for (int nota : notas)
        {
            const double f0 = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
            for (int h = 1; h <= 10; ++h)
            {
                const double fase = r.nextDouble() * juce::MathConstants<double>::twoPi;
                for (int i = 0; i < n; ++i)
                {
                    const double t = i / sr;
                    x[(size_t) i] += (float) (std::exp (-t * (1.5 + 0.3 * h)) / h * std::sin (juce::MathConstants<double>::twoPi * f0 * h * t + fase));
                }
            }
        }
        float pico = 0.0f;
        for (float v : x) pico = juce::jmax (pico, std::abs (v));
        for (auto& v : x)
        {
            v *= 0.3f / pico;
            if (distorcido)
                v = 0.3f * std::tanh (v * 20.0f) / std::tanh (6.0f);   // distorção forte
        }
        return x;
    };

    struct Caso { const char* nome; std::initializer_list<int> notas; };
    const Caso casos[] = {
        { "C",  { 48, 52, 55, 60, 64 } },
        { "Am", { 45, 52, 57, 60, 64 } },
        { "E",  { 40, 47, 52, 56, 59, 64 } },
        { "G",  { 43, 47, 50, 55, 59, 67 } },
        { "D",  { 50, 57, 62, 66 } },
        { "Em", { 40, 47, 52, 55, 59, 64 } },
        { "G7", { 43, 47, 50, 53, 59, 67 } },
        { "A5", { 45, 52, 57 } },
    };

    {
        arp::ChordDetector detetor;
        detetor.prepare (sr);
        int certosLimpo = 0, certosDistorcido = 0;
        juce::String linhaLimpo, linhaDistorcido;
        int semente = 1;
        for (const auto& c : casos)
        {
            for (bool dist : { false, true })
            {
                const auto x = acorde (c.notas, 0.3, dist, semente++);
                const int inicio = (int) (0.1 * sr), comprimento = (int) (0.15 * sr);
                const auto encontrado = detetor.analyse (x.data() + inicio, comprimento);
                const bool certo = encontrado.getName() == c.nome;
                (dist ? certosDistorcido : certosLimpo) += certo ? 1 : 0;
                (dist ? linhaDistorcido : linhaLimpo) << c.nome << "->" << encontrado.getName() << (certo ? "" : "(X)") << " ";
            }
        }
        std::printf ("      Acordes, som limpo:      %s\n", linhaLimpo.toRawUTF8());
        std::printf ("      Acordes, som distorcido: %s\n", linhaDistorcido.toRawUTF8());
        verifica (certosLimpo == (int) std::size (casos), "arpejador: identifica os 8 acordes com som limpo");
        verifica (certosDistorcido >= (int) std::size (casos) - 2, "arpejador: com distorção forte, acerta pelo menos 6 de 8");
    }

    {
        // Número de ataques escolhido: 2, 5 e 8 ataques a 100 BPM (0,6 s); com 5 escolhidos e só 3
        // tocados, não começa.
        auto primeiraNota = [&] (int escolhidos, int tocados, float& bpm)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "arp_on", 1.0f);
            liga (p, "arp_attacks", (float) (escolhidos - 2));
            p.prepareToPlay (sr, bloco);
            const int total = (int) (sr * (0.2 + 0.6 * tocados + 1.5));
            std::vector<float> guitarra ((size_t) total, 0.0f);
            for (int k = 0; k < tocados; ++k)
            {
                const auto x = acorde ({ 45, 52, 57, 60, 64 }, 0.6, false, 20 + k);
                const int inicio = (int) ((0.2 + 0.6 * k) * sr);
                for (size_t i = 0; i < x.size() && inicio + (int) i < total; ++i)
                    guitarra[(size_t) inicio + i] += x[i];
            }
            double primeira = -1.0;
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco && pos + i < total; ++i)
                    buf.setSample (0, i, guitarra[(size_t) (pos + i)]);
                midi.clear();
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                    if (meta.getMessage().isNoteOn() && primeira < 0.0)
                        primeira = (pos + meta.samplePosition) / sr;
            }
            bpm = p.getArpStatus().bpm;
            return primeira;
        };
        bool todos = true;
        for (int n : { 2, 5, 8 })
        {
            float bpm = 0.0f;
            const double t = primeiraNota (n, n, bpm);
            const double esperado = 0.2 + 0.6 * n;   // um tempo depois do último ataque
            std::printf ("      Arpejo com %d ataques: começa aos %.3f s (esperado %.3f), %.1f BPM\n", n, t, esperado, bpm);
            todos = todos && std::abs (t - esperado) < 0.06 && std::abs (bpm - 100.0f) < 2.0f;
        }
        verifica (todos, "arpejador: com 2, 5 ou 8 ataques escolhidos, começa um tempo depois do último");
        float bpm = 0.0f;
        verifica (primeiraNota (5, 3, bpm) < 0.0, "arpejador: com 5 ataques escolhidos, 3 não chegam para começar");
    }

    {
        // De ponta a ponta: três ataques de Lá menor a 120 BPM, depois um Mi maior, depois desligar.
        // (v0.74: com o acorde arrumado, Lá Dó Mi; «Como tocaste» tem teste próprio.)
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "arp_on", 1.0f);
        liga (p, "arp_voz", 1.0f);
        liga (p, "arp_seguir", 0.0f);   // (v0.75: com o andamento fixo; «Seguir» tem teste próprio)
        p.prepareToPlay (sr, bloco);

        const int total = (int) (sr * 7.0);
        std::vector<float> guitarra ((size_t) total, 0.0f);
        auto poe = [&] (std::initializer_list<int> notas, double quando, int semente)
        {
            const auto x = acorde (notas, 3.0, false, semente);
            const int inicio = (int) (quando * sr);
            for (size_t i = 0; i < x.size() && inicio + (int) i < total; ++i)
                guitarra[(size_t) inicio + i] += x[i];
        };
        poe ({ 45, 52, 57, 60, 64 }, 0.2, 11);
        poe ({ 45, 52, 57, 60, 64 }, 0.7, 12);
        poe ({ 45, 52, 57, 60, 64 }, 1.2, 13);
        poe ({ 40, 47, 52, 56, 59, 64 }, 4.0, 14);

        struct Nota { double t; int nota; };
        std::vector<Nota> notas;
        bool todasDesligadas = false;
        float bpmAos2s = 0.0f;
        juce::String acordeAos2s, acordeAos5s;
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            if (pos >= (int) (6.0 * sr) && pos < (int) (6.0 * sr) + bloco)
                liga (p, "arp_on", 0.0f);
            buf.clear();
            for (int i = 0; i < bloco && pos + i < total; ++i)
                buf.setSample (0, i, guitarra[(size_t) (pos + i)]);
            midi.clear();
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn())
                    notas.push_back ({ (pos + meta.samplePosition) / sr, m.getNoteNumber() });
                if (m.isAllNotesOff())
                    todasDesligadas = true;
            }
            if (pos <= (int) (2.0 * sr) && pos + bloco > (int) (2.0 * sr))
            {
                bpmAos2s = p.getArpStatus().bpm;
                acordeAos2s = p.getArpStatus().chord.getName();
            }
            if (pos <= (int) (5.0 * sr) && pos + bloco > (int) (5.0 * sr))
                acordeAos5s = p.getArpStatus().chord.getName();
        }

        std::printf ("      Arpejo: %.1f BPM, acorde %s; depois do novo ataque: %s; %d notas tocadas\n",
                     bpmAos2s, acordeAos2s.toRawUTF8(), acordeAos5s.toRawUTF8(), (int) notas.size());
        verifica (std::abs (bpmAos2s - 120.0f) < 2.0f, "arpejador: três ataques a 0,5 s dão 120 BPM");
        verifica (acordeAos2s == "Am", "arpejador: identifica o Lá menor tocado");
        verifica (! notas.empty() && std::abs (notas.front().t - 1.7) < 0.02,
                  "arpejador: o arpejo começa no tempo a seguir ao 3.º ataque");

        bool espacamento = notas.size() > 4;
        for (size_t i = 1; i < notas.size(); ++i)
            espacamento = espacamento && std::abs ((notas[i].t - notas[i - 1].t) - 0.25) < 0.002;
        verifica (espacamento, "arpejador: as notas vêm em colcheias certas (0,25 s a 120 BPM)");

        bool soLaMenor = true, subida = true, soMiMaior = true, depoisDeDesligar = false;
        int contadas = 0;
        for (size_t i = 0; i < notas.size(); ++i)
        {
            const int pc = notas[i].nota % 12;
            if (notas[i].t < 4.1)
            {
                soLaMenor = soLaMenor && (pc == 9 || pc == 0 || pc == 4);
                if (contadas < 3 && i + 1 < notas.size())
                    subida = subida && notas[i + 1].nota > notas[i].nota;
                ++contadas;
            }
            if (notas[i].t > 4.6 && notas[i].t < 6.0)
                soMiMaior = soMiMaior && (pc == 4 || pc == 8 || pc == 11);
            if (notas[i].t > 6.02)
                depoisDeDesligar = true;
        }
        verifica (soLaMenor && subida, "arpejador: toca Lá, Dó, Mi a subir");
        verifica (acordeAos5s == "E" && soMiMaior, "arpejador: um acorde novo (Mi maior) troca as notas e mantém o andamento");
        verifica (todasDesligadas && ! depoisDeDesligar, "arpejador: desligar para as notas e manda 'all notes off'");
    }

    // --- v0.7: afinador, pedais novos, chorus, pedal de expressão, pads, botões por canal, Tap ---

    auto seno = [&] (double hz, double segundos, float amplitude)
    {
        std::vector<float> x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    };

    // Energia de uma frequência num sinal (algoritmo de Goertzel).
    auto energiaEm = [&] (const std::vector<float>& x, size_t inicio, double hz)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = inicio; i < x.size(); ++i)
        {
            const double s0 = x[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return s1 * s1 + s2 * s2 - c * s1 * s2;
    };

    {
        // Afinador: senos e notas de guitarra com harmónicos.
        struct CasoAfinador { const char* nome; std::vector<float> sinal; int nota; float cents; };
        std::vector<CasoAfinador> casosAfinador;
        casosAfinador.push_back ({ "Mi grave (82,41 Hz)", seno (82.407, 0.5, 0.2f), 40, 0.0f });
        casosAfinador.push_back ({ "La (110 Hz)", seno (110.0, 0.5, 0.2f), 45, 0.0f });
        casosAfinador.push_back ({ "Mi agudo (329,63 Hz)", seno (329.63, 0.5, 0.2f), 64, 0.0f });
        casosAfinador.push_back ({ "La +10 cents", seno (110.0 * std::pow (2.0, 10.0 / 1200.0), 0.5, 0.2f), 45, 10.0f });
        casosAfinador.push_back ({ "Re -20 cents", seno (146.832 * std::pow (2.0, -20.0 / 1200.0), 0.5, 0.2f), 50, -20.0f });
        casosAfinador.push_back ({ "Mi grave de guitarra", acorde ({ 40 }, 0.5, false, 77), 40, 0.0f });
        casosAfinador.push_back ({ "Sol de guitarra", acorde ({ 55 }, 0.5, false, 78), 55, 0.0f });

        bool todos = true;
        for (auto& c : casosAfinador)
        {
            tuner::PitchTracker afinador;
            afinador.prepare (sr);
            afinador.push (c.sinal.data(), (int) c.sinal.size());
            const auto r = afinador.analyse();
            const bool certo = r.valid && r.midiNote == c.nota && std::abs (r.cents - c.cents) < 2.0f;
            std::printf ("      Afinador, %s: %s %.2f Hz, %+.1f cents%s\n", c.nome,
                         r.valid ? arp::noteName (r.midiNote, true).toRawUTF8() : "-", r.hz, r.cents, certo ? "" : "  (X)");
            todos = todos && certo;
        }
        verifica (todos, "afinador: nota certa e erro abaixo de 2 cents (senos e notas de guitarra)");

        // Lá de referência e afinações.
        const auto la432 = tuner::readingFor (432.0f, 432.0f);
        const auto la440em432 = tuner::readingFor (440.0f, 432.0f);
        verifica (la432.midiNote == 69 && std::abs (la432.cents) < 0.01f && std::abs (la440em432.cents - 31.8f) < 0.2f,
                  "afinador: com Lá = 432 Hz, 432 Hz é Lá certo e 440 Hz fica 32 cents acima");
        const auto reGrave = tuner::readingFor (73.42f, 440.0f, 2);   // Ré grave em drop D
        const auto miEmDropD = tuner::readingFor (82.41f, 440.0f, 2);  // a 6.ª ainda em Mi
        const auto si = tuner::readingFor (246.94f, 440.0f, 1);
        verifica (reGrave.string == 6 && reGrave.midiNote == 38 && std::abs (reGrave.cents) < 1.0f,
                  "afinador: em drop D, a 6.ª corda é Ré");
        verifica (miEmDropD.string == 6 && miEmDropD.cents > 150.0f,
                  "afinador: em drop D, a 6.ª ainda em Mi mostra que está 2 meios tons acima");
        verifica (si.string == 2 && si.midiNote == 59, "afinador: em standard, 247 Hz é a 2.ª corda (Si)");
        const auto meioTom = tuner::readingFor (77.78f, 440.0f, 3);
        verifica (meioTom.string == 6 && meioTom.midiNote == 39 && std::abs (meioTom.cents) < 1.0f,
                  "afinador: meio tom abaixo, a 6.ª corda é Mi bemol");

        tuner::PitchTracker silencio;
        silencio.prepare (sr);
        std::vector<float> zeros ((size_t) sr / 4, 0.0f);
        silencio.push (zeros.data(), (int) zeros.size());
        verifica (! silencio.analyse().valid, "afinador: em silêncio não mostra nota");
        testaAfinador (sr);

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "tuner_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        corre (p, sr, bloco, 0.1, true, 0);
        const auto mudo = corre (p, sr, bloco, 0.5, true, 0);
        verifica (mudo.pico < 1.0e-6f, "afinador: ligado, a saída fica em silêncio");
    }

    {
        // Octaver: um Lá a 220 Hz deve ganhar um Lá a 110 Hz (só a oitava, sem som direto).
        fx::Octaver oct;
        oct.prepare (sr);
        auto x = seno (220.0, 1.0, 0.2f);
        for (size_t i = 0; i < x.size(); i += (size_t) bloco)
            oct.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 1.0f, 0.0f);
        const double e110 = energiaEm (x, x.size() / 2, 110.0), e220 = energiaEm (x, x.size() / 2, 220.0);
        std::printf ("      Octaver: 110 Hz %.1f dB acima dos 220 Hz\n", 10.0 * std::log10 (e110 / e220));
        verifica (e110 > 4.0 * e220, "octaver: a nota sai uma oitava abaixo");

        // Fuzz: sem NaN, com muitos harmónicos, e desligado não mexe no som.
        fx::Fuzz fz;
        fz.prepare (sr, bloco);
        auto y = seno (110.0, 1.0, 0.1f);
        for (size_t i = 0; i < y.size(); i += (size_t) bloco)
        {
            float* canais[] = { y.data() + i };
            juce::dsp::AudioBlock<float> parte (canais, 1, juce::jmin ((size_t) bloco, y.size() - i));
            fz.process (parte, true, 8.0f, 5.0f, 5.0f);
        }
        float picoFuzz = 0.0f;
        bool finito = true;
        for (float v : y) { picoFuzz = juce::jmax (picoFuzz, std::abs (v)); finito = finito && std::isfinite (v); }
        const double f1 = energiaEm (y, y.size() / 2, 110.0);
        double harmonicos = 0.0;
        for (int h = 2; h <= 7; ++h)
            harmonicos += energiaEm (y, y.size() / 2, 110.0 * h);
        std::printf ("      Fuzz: pico %.3f, harmónicos %.1f dB em relação à fundamental\n", picoFuzz, 10.0 * std::log10 (harmonicos / f1));
        verifica (finito && picoFuzz < 1.0f && picoFuzz > 0.02f, "fuzz: som válido, sem picos");
        verifica (harmonicos > 0.1 * f1, "fuzz: distorce (harmónicos fortes)");

        fx::Fuzz desligado;
        desligado.prepare (sr, bloco);
        auto z = seno (110.0, 0.1, 0.1f);
        const auto original = z;
        float* canal[] = { z.data() };
        juce::dsp::AudioBlock<float> parte (canal, 1, (size_t) bloco);
        desligado.process (parte, false, 8.0f, 5.0f, 5.0f);
        bool igual = true;
        for (int i = 0; i < bloco; ++i)
            igual = igual && z[(size_t) i] == original[(size_t) i];
        verifica (igual, "fuzz: desligado, o som passa sem mudanças");

        // Wah: com o pedal atrás passam os graves, à frente os agudos.
        auto ganhoWah = [&] (double hz, float posicao)
        {
            fx::Wah w;
            w.prepare (sr);
            auto s = seno (hz, 0.5, 0.1f);
            for (size_t i = 0; i < s.size(); i += (size_t) bloco)
                w.process (s.data() + i, (int) juce::jmin ((size_t) bloco, s.size() - i), true, posicao);
            return energiaEm (s, s.size() / 2, hz);
        };
        const bool graves = ganhoWah (400.0, 0.0f) > 4.0 * ganhoWah (400.0, 1.0f);
        const bool agudos = ganhoWah (2000.0, 1.0f) > 4.0 * ganhoWah (2000.0, 0.0f);
        verifica (graves && agudos, "wah: o pedal varre o filtro dos graves para os agudos");
    }

    {
        // Chorus, pedais novos e wah na cadeia toda.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "chorus_on", 1.0f);
        liga (p, "oct_on", 1.0f);
        liga (p, "fuzz_on", 1.0f);
        liga (p, "expr_mode", 2.0f);   // wah
        p.prepareToPlay (sr, bloco);
        const auto todos = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Chorus + octaver + fuzz + wah: pico %.3f, RMS %.4f\n", todos.pico, todos.rms);
        verifica (todos.finito && todos.rms > 0.001 && todos.pico < 1.0f, "chorus, octaver, fuzz e wah ligados: som válido");

        BactoneProcessor v;
        v.setPlayConfigDetails (1, 2, sr, bloco);
        v.prepareToPlay (sr, bloco);
        const double cheio = corre (v, sr, bloco, 0.5, true, 0).rms;
        v.applyMidiCC (11, 0);   // pedal de volume todo atrás
        corre (v, sr, bloco, 0.1, true, 0);
        const double fechado = corre (v, sr, bloco, 0.5, true, 0).rms;
        verifica (fechado < cheio * 0.01, "pedal de expressão (CC 11): em Volume, todo atrás fica em silêncio");
        liga (v, "expr_invert", 1.0f);
        v.applyMidiCC (11, 0);
        verifica (v.params.getRawParameterValue ("expr")->load() > 99.0f, "pedal de expressão: Inverter troca o sentido");
    }

    {
        // Pads do MiniLab (notas 36 a 40), CC 24/25 e rotativos.
        BactoneProcessor p;
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        for (int nota = 36; nota <= 40; ++nota)
            p.applyMidiNote (nota, 0);
        const bool ligados = valor ("boost_on") > 0.5f && valor ("oct_on") > 0.5f && valor ("fuzz_on") > 0.5f
                          && valor ("reverb_on") > 0.5f && valor ("delay_on") > 0.5f;
        p.applyMidiNote (38, 0);
        verifica (ligados && valor ("fuzz_on") < 0.5f, "MIDI: os pads 1 a 5 (notas 36 a 40) alternam Boost, Octaver, Fuzz, Reverb e Delay");
        p.applyMidiCC (25, 127);
        const bool desligouOct = valor ("oct_on") < 0.5f;
        p.applyMidiCC (24, 127);
        verifica (desligouOct && valor ("oct_on") > 0.5f, "MIDI: CC 24/25 ligam e desligam o Octaver");
        p.applyMidiCC (71, 127);
        p.applyMidiCC (76, 0);
        verifica (valor ("fuzz_drive") > 9.9f && valor ("oct_level") < 0.1f, "MIDI: CC 71 (Fuzz) e CC 76 (Oitava)");
    }

    {
        // Botões por canal: cada canal lembra-se dos seus.
        BactoneProcessor p;
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto canal = [&] (int amp) { liga (p, "amp", (float) amp); p.syncChannelKnobs(); };
        canal (0);
        liga (p, "gain", 2.0f);
        liga (p, "treble", 8.0f);
        canal (2);
        const bool leadPorOmissao = std::abs (valor ("gain") - 4.0f) < 0.01f;
        liga (p, "gain", 9.0f);
        canal (0);
        const bool cleanVolta = std::abs (valor ("gain") - 2.0f) < 0.01f && std::abs (valor ("treble") - 8.0f) < 0.01f;
        canal (2);
        const bool leadVolta = std::abs (valor ("gain") - 9.0f) < 0.01f;
        verifica (leadPorOmissao && cleanVolta && leadVolta, "botões por canal: trocar de canal guarda e repõe Gain e EQ");

        // O estado guardado leva os botões dos três canais.
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        liga (q, "amp", 0.0f);
        q.syncChannelKnobs();
        verifica (std::abs (q.params.getRawParameterValue ("gain")->load() - 2.0f) < 0.01f,
                  "botões por canal: ficam guardados no estado");

        liga (p, "per_channel", 0.0f);
        liga (p, "gain", 6.0f);
        canal (1);
        verifica (std::abs (valor ("gain") - 6.0f) < 0.01f, "botões por canal: desligado, os botões são partilhados");
    }

    // Arpejador sozinho, com um Lá menor num instante e opções à escolha.
    struct NotaArp { double t; int nota; };
    auto arpeja = [&] (arp::Arpeggiator::Settings s, std::vector<double> taps, double quandoAcorde, double segundos,
                       float* bpmFinal, arp::Arpeggiator::TempoSource* fonte)
    {
        arp::Arpeggiator a;
        a.prepare (sr, bloco);
        const int total = (int) (sr * segundos);
        std::vector<float> guitarra ((size_t) total, 0.0f);
        const auto x = acorde ({ 45, 52, 57, 60, 64 }, 2.5, false, 99);
        const int inicio = (int) (quandoAcorde * sr);
        for (size_t i = 0; i < x.size() && inicio + (int) i < total; ++i)
            guitarra[(size_t) inicio + i] = x[i];

        std::vector<NotaArp> notas;
        std::vector<float> saida ((size_t) bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            for (double t : taps)
                if ((int) (t * sr) >= pos && (int) (t * sr) < pos + n)
                    a.tap ((int) (t * sr) - pos);
            midi.clear();
            std::fill (saida.begin(), saida.end(), 0.0f);
            a.process (guitarra.data() + pos, saida.data(), n, midi, s);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                    notas.push_back ({ (pos + meta.samplePosition) / sr, meta.getMessage().getNoteNumber() });
        }
        if (bpmFinal != nullptr) *bpmFinal = a.getStatus().bpm;
        if (fonte != nullptr) *fonte = a.getStatus().source;
        return notas;
    };

    {
        // Tap a 120 BPM (0,2 s e 0,7 s) e um só acorde a 1,0 s.
        arp::Arpeggiator::Settings s;
        s.enabled = true;
        float bpm = 0.0f;
        arp::Arpeggiator::TempoSource fonte {};
        const auto notas = arpeja (s, { 0.2, 0.7 }, 1.0, 3.0, &bpm, &fonte);
        bool espacadas = notas.size() > 4;
        for (size_t i = 1; i < notas.size(); ++i)
            espacadas = espacadas && std::abs ((notas[i].t - notas[i - 1].t) - 0.25) < 0.002;
        std::printf ("      Tap: %.1f BPM, %d notas, a primeira aos %.3f s\n", bpm, (int) notas.size(), notas.empty() ? 0.0 : notas.front().t);
        verifica (std::abs (bpm - 120.0f) < 1.0f && fonte == arp::Arpeggiator::TempoSource::tap,
                  "arpejador: duas batidas de Tap dão o andamento");
        verifica (! notas.empty() && std::abs (notas.front().t - 1.5) < 0.03 && espacadas,
                  "arpejador: com Tap, basta tocar o acorde uma vez (começa no tempo seguinte)");

        // Andamento do anfitrião (DAW) a 90 BPM: colcheias de 1/3 s.
        arp::Arpeggiator::Settings h;
        h.enabled = true;
        h.hostBpm = 90.0;
        const auto notasDaw = arpeja (h, {}, 0.5, 3.0, &bpm, &fonte);
        bool espacadasDaw = notasDaw.size() > 4;
        for (size_t i = 1; i < notasDaw.size(); ++i)
            espacadasDaw = espacadasDaw && std::abs ((notasDaw[i].t - notasDaw[i - 1].t) - 60.0 / 90.0 / 2.0) < 0.002;
        verifica (espacadasDaw && fonte == arp::Arpeggiator::TempoSource::host, "arpejador: segue o andamento do anfitrião (90 BPM)");

        // Padrão aleatório: só notas do acorde, nunca a mesma duas vezes seguidas.
        h.pattern = arp::Arpeggiator::Pattern::random;
        const auto aleatorias = arpeja (h, {}, 0.5, 4.0, nullptr, nullptr);
        bool soAcorde = aleatorias.size() > 6, semRepetir = true;
        for (size_t i = 0; i < aleatorias.size(); ++i)
        {
            const int pc = aleatorias[i].nota % 12;
            soAcorde = soAcorde && (pc == 9 || pc == 0 || pc == 4);
            if (i > 0)
                semRepetir = semRepetir && aleatorias[i].nota != aleatorias[i - 1].nota;
        }
        verifica (soAcorde && semRepetir, "arpejador: padrão aleatório usa só o acorde e não repete notas seguidas");

        // Duas oitavas: depois do acorde, o mesmo uma oitava acima.
        h.pattern = arp::Arpeggiator::Pattern::twoOctaves;
        const auto oitavas = arpeja (h, {}, 0.5, 4.0, nullptr, nullptr);
        bool sobeOitava = oitavas.size() >= 8;
        for (size_t i = 4; i < 8 && i < oitavas.size(); ++i)
            sobeOitava = sobeOitava && oitavas[i].nota == oitavas[i - 4].nota + 12;
        verifica (sobeOitava, "arpejador: padrão Duas oitavas repete o acorde uma oitava acima");
    }

    {
        // v0.74: a bancada dos acordes (TesteAcordes.h): ~50 formas rasgadas, limpas e com distorção.
        const auto r = bancada::mede (sr, 2);
        std::printf ("      Bancada dos acordes: limpo %d/%d, distorcido %d/%d\n", r.certosLimpo, r.total, r.certosDistorcido, r.total);
        verifica (r.certosLimpo >= (int) (0.82 * r.total), "arpejador: a bancada dos acordes, som limpo, acerta 82 % ou mais");
        verifica (r.certosDistorcido >= (int) (0.65 * r.total), "arpejador: a bancada dos acordes, com distorção, acerta 65 % ou mais");

        // «Como tocaste»: o arpejo sobe pelas notas que se tocaram (Lá menor x02210: A2 E3 A3 C4 E4).
        arp::Arpeggiator::Settings h;
        h.enabled = true;
        h.hostBpm = 90.0;
        h.comoTocado = true;
        const auto tocadas = arpeja (h, {}, 0.5, 3.0, nullptr, nullptr);
        // Começa no baixo (A2), sobe, só notas do acorde, pelo menos 4 diferentes e nada acima de
        // duas oitavas do baixo (as notas «a mais» que o detetor vê uma ou duas oitavas acima são
        // harmónicos das cordas graves).
        bool comoTocou = tocadas.size() >= 6 && tocadas[0].nota == 45;
        int diferentes = 1;
        for (size_t i = 1; i < 6 && i < tocadas.size(); ++i)
        {
            const int pc = tocadas[i].nota % 12;
            comoTocou = comoTocou && (pc == 9 || pc == 0 || pc == 4) && tocadas[i].nota <= 69;
            if (tocadas[i].nota > tocadas[i - 1].nota)
                ++diferentes;
            else
                break;
        }
        comoTocou = comoTocou && diferentes >= 4;
        juce::String lista;
        for (size_t i = 0; i < 6 && i < tocadas.size(); ++i)
            lista << arp::noteName (tocadas[i].nota, true) << " ";
        std::printf ("      Como tocaste (Lá menor x02210): %s\n", lista.toRawUTF8());
        verifica (comoTocou, "arpejador: «Como tocaste» arpeja as notas tocadas, da mais grave para a mais aguda");

        // Troca de acorde sem ataque: o Lá menor apaga-se devagar enquanto um Dó entra devagar
        // (400 ms), sem um ataque que o detetor de ataques ouça; as revisões apanham o Dó.
        arp::Arpeggiator a;
        a.prepare (sr, bloco);
        const int total = (int) (sr * 4.0);
        std::vector<float> g ((size_t) total, 0.0f);
        const auto am = acorde ({ 45, 52, 57, 60, 64 }, 3.5, false, 7);
        const auto doMaior = acorde ({ 48, 52, 55, 60, 64 }, 2.5, false, 8);
        const int i0 = (int) (0.3 * sr), i1 = (int) (1.5 * sr), passa = (int) (0.4 * sr);
        for (int i = 0; i < total; ++i)
        {
            float v = 0.0f;
            if (i >= i0 && i - i0 < (int) am.size())
                v += am[(size_t) (i - i0)] * (i < i1 ? 1.0f : juce::jmax (0.0f, 1.0f - (float) (i - i1) / (float) passa));
            if (i >= i1 && i - i1 < (int) doMaior.size())
                v += doMaior[(size_t) (i - i1)] * juce::jmin (1.0f, (float) (i - i1) / (float) passa) * 0.6f;
            g[(size_t) i] = v;
        }
        arp::Arpeggiator::Settings t;
        t.enabled = true;
        t.hostBpm = 120.0;
        std::vector<float> fora ((size_t) bloco);
        juce::MidiBuffer midi;
        bool doNoFim = true, laNoInicio = true;
        int notasFim = 0;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            midi.clear();
            a.process (g.data() + pos, fora.data(), n, midi, t);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                {
                    const double quando = (pos + meta.samplePosition) / sr;
                    const int pc = meta.getMessage().getNoteNumber() % 12;
                    if (quando > 0.6 && quando < 1.5)
                        laNoInicio = laNoInicio && (pc == 9 || pc == 0 || pc == 4);
                    if (quando > 2.6)
                    {
                        doNoFim = doNoFim && (pc == 0 || pc == 4 || pc == 7);
                        ++notasFim;
                    }
                }
        }
        std::printf ("      Troca sem ataque: no fim o acorde é %s\n", a.getStatus().chord.getName().toRawUTF8());
        verifica (laNoInicio && doNoFim && notasFim > 4, "arpejador: uma troca de acorde sem ataque entra pelas revisões (Lá menor -> Dó)");
    }

    {
        // v0.75: «Seguir». Palhetadas de Lá menor em cada tempo, a acelerar de 100 para 125 BPM em 14
        // tempos. Com «Seguir», as notas do arpejo continuam em cima das palhetadas; sem ele, o
        // andamento fica o das três primeiras e o arpejo foge.
        auto desvio = [&] (bool seguir, float& bpmFinal)
        {
            arp::Arpeggiator a;
            a.prepare (sr, bloco);
            std::vector<double> palhetadas;
            double t = 0.3;
            for (int k = 0; k < 15; ++k)
            {
                palhetadas.push_back (t);
                const double bpm = 100.0 + 25.0 * juce::jmin (1.0, k / 13.0);
                t += 60.0 / bpm;
            }
            const int total = (int) (sr * (t + 0.5));
            std::vector<float> g ((size_t) total, 0.0f);
            int semente = 40;
            for (double p0 : palhetadas)
            {
                const auto x = acorde ({ 45, 52, 57, 60, 64 }, 0.45, false, semente++);
                const int i0 = (int) (p0 * sr);
                for (size_t i = 0; i < x.size() && i0 + (int) i < total; ++i)
                    g[(size_t) i0 + i] = x[i];   // a nova palhetada corta a anterior (abafa)
            }
            arp::Arpeggiator::Settings st;
            st.enabled = true;
            st.seguir = seguir;
            std::vector<double> notas;
            std::vector<float> fora ((size_t) bloco);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += bloco)
            {
                const int n = juce::jmin (bloco, total - pos);
                midi.clear();
                a.process (g.data() + pos, fora.data(), n, midi, st);
                for (const auto meta : midi)
                    if (meta.getMessage().isNoteOn())
                        notas.push_back ((pos + meta.samplePosition) / sr);
            }
            bpmFinal = a.getStatus().bpm;
            // O desvio médio das últimas 4 palhetadas para a nota do arpejo mais perto.
            double soma = 0.0;
            for (size_t k = palhetadas.size() - 4; k < palhetadas.size(); ++k)
            {
                double melhor = 1.0;
                for (double n : notas)
                    melhor = juce::jmin (melhor, std::abs (n - palhetadas[k]));
                soma += melhor;
            }
            return soma / 4.0;
        };
        float bpmCom = 0.0f, bpmSem = 0.0f;
        const double com = desvio (true, bpmCom), sem = desvio (false, bpmSem);
        std::printf ("      Seguir (100 -> 125 BPM): com %.1f ms de desvio no fim (%.1f BPM), sem %.1f ms (%.1f BPM)\n",
                     com * 1000.0, bpmCom, sem * 1000.0, bpmSem);
        verifica (com < 0.025 && std::abs (bpmCom - 125.0f) < 6.0f, "arpejador: «Seguir» acompanha uma aceleração de 100 para 125 BPM");
        verifica (sem > 2.0 * com, "arpejador: sem «Seguir», o andamento fica fixo (o arpejo foge das palhetadas)");
    }

    {
        // v0.76: padrões novos, oitavas e o sequenciador. Três ataques de Lá menor a 120 BPM e o
        // arpejo (acorde arrumado) até aos 4,2 s.
        struct Ev { double t; int nota, vel; bool on; };
        auto corre = [&] (const arp::Arpeggiator::Settings& base)
        {
            arp::Arpeggiator a;
            a.prepare (sr, bloco);
            const int total = (int) (sr * 4.2);
            std::vector<float> g ((size_t) total, 0.0f);
            int semente = 70;
            for (double p0 : { 0.2, 0.7, 1.2 })
            {
                const auto x = acorde ({ 45, 52, 57, 60, 64 }, 0.5, false, semente++);
                const int i0 = (int) (p0 * sr);
                for (size_t i = 0; i < x.size() && i0 + (int) i < total; ++i)
                    g[(size_t) i0 + i] = x[i];
            }
            auto st = base;
            st.enabled = true;
            std::vector<Ev> evs;
            std::vector<float> fora ((size_t) bloco);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += bloco)
            {
                const int n = juce::jmin (bloco, total - pos);
                midi.clear();
                a.process (g.data() + pos, fora.data(), n, midi, st);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn() || m.isNoteOff())
                        evs.push_back ({ (pos + meta.samplePosition) / sr, m.getNoteNumber(), m.getVelocity(), m.isNoteOn() });
                }
            }
            return evs;
        };
        auto so = [] (const std::vector<Ev>& evs)
        {
            std::vector<int> r;
            for (const auto& e : evs)
                if (e.on)
                    r.push_back (e.nota);
            return r;
        };
        arp::Arpeggiator::Settings st;
        const auto sobe = so (corre (st));
        // As notas do acorde: as da subida até repetir.
        std::vector<int> L;
        for (int x : sobe)
        {
            if (! L.empty() && x == L.front())
                break;
            L.push_back (x);
        }
        const int n = (int) L.size();
        auto espera = [&] (auto f, int quantas)
        {
            std::vector<int> r;
            for (int s = 0; s < quantas; ++s)
                r.push_back (f (s));
            return r;
        };
        auto comeca = [] (const std::vector<int>& v, const std::vector<int>& e)
        {
            if (v.size() < e.size())
                return false;
            return std::equal (e.begin(), e.end(), v.begin());
        };
        st.pattern = arp::Arpeggiator::Pattern::converge;
        const auto conv = so (corre (st));
        st.pattern = arp::Arpeggiator::Pattern::diverge;
        const auto div = so (corre (st));
        st.pattern = arp::Arpeggiator::Pattern::pedal;
        const auto ped = so (corre (st));
        st.pattern = arp::Arpeggiator::Pattern::up;
        st.oitavas = 2;
        const auto duas = so (corre (st));
        const auto eConv = espera ([&] (int s) { const int p = s % n; return L[(size_t) (p % 2 == 0 ? p / 2 : n - 1 - p / 2)]; }, 6);
        const auto eDiv = espera ([&] (int s) { const int p = n - 1 - s % n; return L[(size_t) (p % 2 == 0 ? p / 2 : n - 1 - p / 2)]; }, 6);
        const auto ePed = espera ([&] (int s) { return s % 2 == 0 ? L[0] : L[(size_t) (1 + (s / 2) % (n - 1))]; }, 6);
        const auto eDuas = espera ([&] (int s) { const int p = s % (2 * n); return p < n ? L[(size_t) p] : L[(size_t) (p - n)] + 12; }, 2 * n);
        std::printf ("      Padrões: acorde de %d notas (%d..%d); fora para dentro %d %d %d %d; baixo e notas %d %d %d %d\n",
                     n, n > 0 ? L.front() : 0, n > 0 ? L.back() : 0,
                     conv.size() > 3 ? conv[0] : 0, conv.size() > 3 ? conv[1] : 0, conv.size() > 3 ? conv[2] : 0, conv.size() > 3 ? conv[3] : 0,
                     ped.size() > 3 ? ped[0] : 0, ped.size() > 3 ? ped[1] : 0, ped.size() > 3 ? ped[2] : 0, ped.size() > 3 ? ped[3] : 0);
        verifica (n >= 3 && comeca (conv, eConv) && comeca (div, eDiv) && comeca (ped, ePed),
                  "arpejador: «Fora para dentro», «Dentro para fora» e «Baixo e notas» pela ordem certa");
        verifica (n >= 3 && comeca (duas, eDuas), "arpejador: com 2 oitavas, sobe o acorde e depois uma oitava acima");

        // O sequenciador: 4 passos — nota, ligada, acento, pausa. A 120 BPM em colcheias (0,25 s):
        // uma nota de 100 que dura 1,8 passos (0,45 s), meio tempo calado, uma de 127 e outro calado.
        arp::Arpeggiator::Settings sq;
        sq.numPassos = 4;
        sq.passos[0] = arp::Arpeggiator::Passo::nota;
        sq.passos[1] = arp::Arpeggiator::Passo::ligado;
        sq.passos[2] = arp::Arpeggiator::Passo::acento;
        sq.passos[3] = arp::Arpeggiator::Passo::pausa;
        const auto evs = corre (sq);
        std::vector<Ev> ons;
        for (const auto& e : evs)
            if (e.on)
                ons.push_back (e);
        bool ritmo = ons.size() >= 4, forcas = ons.size() >= 4, ligada = false;
        for (size_t i = 1; i < ons.size(); ++i)
            ritmo = ritmo && std::abs ((ons[i].t - ons[i - 1].t) - 0.5) < 0.003;
        for (size_t i = 0; i < ons.size(); ++i)
            forcas = forcas && ons[i].vel == (i % 2 == 0 ? 100 : 127);
        if (! ons.empty())
            for (const auto& e : evs)
                if (! e.on && e.nota == ons[0].nota && e.t > ons[0].t)
                {
                    ligada = std::abs ((e.t - ons[0].t) - 0.45) < 0.003;
                    break;
                }
        std::printf ("      Sequenciador: %d notas, a 1.ª dura %s\n", (int) ons.size(), ligada ? "0,45 s" : "outra coisa");
        verifica (ritmo && forcas, "arpejador: o sequenciador toca nota, cala, acento, cala (de 0,5 em 0,5 s, forças 100 e 127)");
        verifica (ligada, "arpejador: o passo «ligada» prolonga a nota de antes (1,8 passos)");

        // (v0.85) A3. Ratchet: um passo x3 sozinho dá 3 notas por colcheia (de 0,083 em 0,083 s).
        auto onsDe = [&] (const arp::Arpeggiator::Settings& c)
        {
            std::vector<Ev> r;
            for (const auto& e : corre (c))
                if (e.on)
                    r.push_back (e);
            return r;
        };
        arp::Arpeggiator::Settings ra;
        ra.numPassos = 1;
        ra.passos[0] = arp::Arpeggiator::Passo::ratchet3;
        const auto rat = onsDe (ra);
        bool ratOk = rat.size() >= 9;
        for (size_t i = 1; i < rat.size(); ++i)
            ratOk = ratOk && std::abs ((rat[i].t - rat[i - 1].t) - 0.25 / 3.0) < 0.003;
        ra.passos[0] = arp::Arpeggiator::Passo::ratchet2;
        const auto rat2 = onsDe (ra);
        bool rat2Ok = rat2.size() >= 6;
        for (size_t i = 1; i < rat2.size(); ++i)
            rat2Ok = rat2Ok && std::abs ((rat2[i].t - rat2[i - 1].t) - 0.125) < 0.003;
        std::printf ("      Ratchet: x3 %d notas, x2 %d notas\n", (int) rat.size(), (int) rat2.size());
        verifica (ratOk && rat2Ok, "arpejador: ratchet x2 e x3 tocam 2 e 3 notas iguais em cada passo");

        // Talvez: com Chance 0 cala-se, com 100 toca sempre, com 50 mais ou menos metade.
        arp::Arpeggiator::Settings tv;
        tv.numPassos = 1;
        tv.passos[0] = arp::Arpeggiator::Passo::talvez;
        tv.chance = 0.0f;
        const auto t0 = onsDe (tv);
        tv.chance = 1.0f;
        const auto t100 = onsDe (tv);
        tv.chance = 0.5f;
        const auto t50 = onsDe (tv);
        std::printf ("      Talvez: Chance 0 %d notas, 50 %d, 100 %d\n", (int) t0.size(), (int) t50.size(), (int) t100.size());
        verifica (t0.empty() && t100.size() >= 8 && t50.size() * 4 >= t100.size() && t50.size() * 4 <= 3 * t100.size(),
                  "arpejador: o passo «talvez» toca com a Chance (0 nunca, 100 sempre, 50 cerca de metade)");

        // Euclidiano: 3 em 8 (tresillo) toca os passos 1, 4 e 7; rodar 1 passa-os para 2, 5 e 8.
        bool eu = true;
        for (int i = 0; i < 8; ++i)
        {
            eu = eu && arp::Arpeggiator::euclidiano (i, 3, 8, 0) == (i == 0 || i == 3 || i == 6);
            eu = eu && arp::Arpeggiator::euclidiano (i, 3, 8, 1) == (i == 1 || i == 4 || i == 7);
        }
        int contaHits = 0;
        for (int i = 0; i < 16; ++i)
            contaHits += arp::Arpeggiator::euclidiano (i, 5, 16, 3) ? 1 : 0;
        arp::Arpeggiator::Settings ec;
        ec.numPassos = 8;
        ec.euHits = 3;
        ec.passos[3] = arp::Arpeggiator::Passo::acento;
        const auto eus = onsDe (ec);
        bool euRitmo = eus.size() >= 4;
        static constexpr double esperado[] = { 0.75, 0.75, 0.5 };
        for (size_t i = 1; i < eus.size(); ++i)
            euRitmo = euRitmo && std::abs ((eus[i].t - eus[i - 1].t) - esperado[(i - 1) % 3]) < 0.003;
        const bool euAcento = eus.size() >= 2 && eus[0].vel == 100 && eus[1].vel == 127;
        std::printf ("      Euclidiano 3 em 8: %d notas, 5 em 16 dá %d\n", (int) eus.size(), contaHits);
        verifica (eu && contaHits == 5 && euRitmo && euAcento,
                  "arpejador: o ritmo euclidiano (3 em 8 = tresillo, rodar) cala os outros passos e guarda o acento");

        // Humanizar: cada nota até 12 ms depois da grelha e forças diferentes; a 0 fica igual.
        arp::Arpeggiator::Settings hu;
        const auto grelha = onsDe (hu);
        hu.humano = 1.0f;
        const auto huma = onsDe (hu);
        bool huOk = huma.size() == grelha.size() && huma.size() >= 8;
        double maior = 0.0;
        int forcas2 = 0;
        for (size_t i = 0; huOk && i < huma.size(); ++i)
        {
            const double d = huma[i].t - grelha[i].t;
            huOk = d > -0.0005 && d < 0.0125;
            maior = juce::jmax (maior, d);
            forcas2 += huma[i].vel != grelha[i].vel ? 1 : 0;
        }
        std::printf ("      Humanizar: atraso até %.1f ms, %d de %d forças mudaram\n", maior * 1000.0, forcas2, (int) huma.size());
        verifica (huOk && maior > 0.003 && forcas2 * 2 >= (int) huma.size(),
                  "arpejador: humanizar atrasa as notas até 12 ms e varia a força");
    }

    {
        // (v0.85) O COMBO: enquanto está ligado, os pedais do COMBO ligam-se; ao largar voltam ao que
        // estavam (um que já estava ligado continua ligado). E um patch pedido pelo MIDI learn: o botão
        // volta a desligado.
        BactoneProcessor p;
        auto on = [&] (const char* id) { return p.params.getParameter (id)->getValue() > 0.5f; };
        auto poe = [&] (const juce::String& id, float v) { p.params.getParameter (id)->setValueNotifyingHost (v); };
        poe ("boost_on", 0.0f);
        poe ("delay_on", 1.0f);
        p.setNoCombo ("BOOST", true);
        p.setNoCombo ("DELAY", true);
        const bool conjunto = p.getCombo() == juce::StringArray { "BOOST", "DELAY" };
        poe ("combo", 1.0f);
        p.aplicaPedidosDaInterface();
        const bool liga = p.comboAtivo() && on ("boost_on") && on ("delay_on");
        poe ("combo", 0.0f);
        p.aplicaPedidosDaInterface();
        const bool volta = ! p.comboAtivo() && ! on ("boost_on") && on ("delay_on");
        poe (BactoneProcessor::paramDoPatch (2), 1.0f);
        p.aplicaPedidosDaInterface();
        const bool patchVolta = ! on ("patch_3");
        verifica (conjunto && liga && volta && patchVolta,
                  "combo: enquanto carrega liga os pedais do COMBO e ao largar voltam ao que estavam; o botão do patch pelo MIDI volta a desligado");
    }

    {
        // v0.76: a posição do arpejo. Com o reverb ligado, o arpejo em frente (ou no loop) passa pelo
        // reverb e deixa cauda quando se desliga; em POST entra depois dele e cala-se logo. As filas
        // mostram-no em frente, no loop, ou no fim do loop depois do reverb.
        auto cauda = [&] (int pos, juce::StringArray filas[2])
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "arp_on", 1.0f);
            liga (p, "arp_voz", 1.0f);
            liga (p, "arp_seguir", 0.0f);
            liga (p, "arp_mix", 100.0f);   // só o arpejo
            liga (p, "reverb_on", 1.0f);
            liga (p, "reverb_mix", 60.0f);
            liga (p, "reverb_size", 80.0f);
            liga (p, "arp_pos", (float) pos);
            p.prepareToPlay (sr, bloco);
            filas[0] = p.getNaFila (0);
            filas[1] = p.getNaFila (1);
            const int total = (int) (sr * 3.8);
            std::vector<float> guitarra ((size_t) total, 0.0f);
            int semente = 90;
            for (double q : { 0.2, 0.7, 1.2 })
            {
                const auto x = acorde ({ 45, 52, 57, 60, 64 }, 0.8, false, semente++);
                const int i0 = (int) (q * sr);
                for (size_t i = 0; i < x.size() && i0 + (int) i < total; ++i)
                    guitarra[(size_t) i0 + i] += x[i];
            }
            double antes = 0.0, depois = 0.0;
            int nAntes = 0, nDepois = 0;
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int pos0 = 0; pos0 < total; pos0 += bloco)
            {
                if (pos0 >= (int) (3.0 * sr) && pos0 < (int) (3.0 * sr) + bloco)
                    liga (p, "arp_on", 0.0f);
                buf.clear();
                for (int i = 0; i < bloco && pos0 + i < total; ++i)
                    buf.setSample (0, i, guitarra[(size_t) (pos0 + i)]);
                midi.clear();
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                {
                    const double t = (pos0 + i) / sr, v = buf.getSample (0, i);
                    if (t > 2.2 && t < 2.9) { antes += v * v; ++nAntes; }
                    if (t > 3.3 && t < 3.8) { depois += v * v; ++nDepois; }
                }
            }
            const double rmsAntes = std::sqrt (antes / juce::jmax (1, nAntes)), rmsDepois = std::sqrt (depois / juce::jmax (1, nDepois));
            return std::make_pair (rmsAntes, rmsDepois);
        };
        juce::StringArray f0[2], f1[2], f2[2];
        const auto frente = cauda (0, f0), loop = cauda (1, f1), post = cauda (2, f2);
        std::printf ("      Posição do arpejo (som / cauda depois de desligar): frente %.4f / %.5f, loop %.4f / %.5f, POST %.4f / %.5f\n",
                     frente.first, frente.second, loop.first, loop.second, post.first, post.second);
        // Em POST a cauda é só a reverberação da guitarra (desligado, o Mix do arpejo deixa de a tirar); a do
        // arpejo é o que sobra em frente e no loop, tirando essa.
        const auto doArpejo = [&] (double c) { return std::sqrt (juce::jmax (0.0, c * c - post.second * post.second)); };
        verifica (frente.first > 0.01 && loop.first > 0.01 && post.first > 0.01
                  && doArpejo (frente.second) > 2.0 * post.second && doArpejo (loop.second) > 2.0 * post.second,
                  "arpejador: em frente e no loop passa pelo reverb (fica cauda); em POST entra depois dele");
        const bool filas = f0[0].contains ("ARPEJO") && ! f0[1].contains ("ARPEJO")
                           && f1[1].contains ("ARPEJO") && ! f1[0].contains ("ARPEJO") && f1[1].indexOf ("ARPEJO") < f1[1].indexOf ("REVERB")
                           && f2[1].contains ("ARPEJO") && f2[1].indexOf ("ARPEJO") > f2[1].indexOf ("REVERB");
        std::printf ("      Filas: frente [%s | %s], loop [%s | %s], POST [%s | %s]\n",
                     f0[0].joinIntoString (",").toRawUTF8(), f0[1].joinIntoString (",").toRawUTF8(),
                     f1[0].joinIntoString (",").toRawUTF8(), f1[1].joinIntoString (",").toRawUTF8(),
                     f2[0].joinIntoString (",").toRawUTF8(), f2[1].joinIntoString (",").toRawUTF8());
        verifica (filas, "arpejador: as filas mostram-no em frente, no loop, ou em POST depois do reverb");
    }

    {
        // v0.74: a Mistura. A meio, a guitarra passa inteira (como antes); a 100 %, só o arpejo:
        // antes de o arpejo começar, a guitarra cala-se.
        auto nivel = [&] (float mistura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "arp_on", 1.0f);
            liga (p, "arp_mix", mistura);
            liga (p, "gate_on", 0.0f);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            int k = 0;
            for (int pos = 0; pos < (int) (0.5 * sr); pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * (pos + i) / sr));
                midi.clear();
                p.processBlock (buf, midi);
                if (pos > (int) (0.2 * sr))
                    for (int i = 0; i < bloco; ++i, ++k)
                        soma += (double) buf.getSample (0, i) * buf.getSample (0, i);
            }
            return 10.0 * std::log10 (soma / juce::jmax (1, k) + 1.0e-20);
        };
        const double meio = nivel (50.0f), soArpejo = nivel (100.0f), soGuitarra = nivel (0.0f);
        std::printf ("      Mistura: 0 %% %.1f dB, 50 %% %.1f dB, 100 %% %.1f dB\n", soGuitarra, meio, soArpejo);
        verifica (std::abs (meio - soGuitarra) < 0.5 && soArpejo < meio - 40.0, "arpejador: a Mistura cala a guitarra a 100 % e deixa-a inteira até meio");
    }

    {
        // v0.36: o arpejador em frente entra antes do amp, e o gate (ligado de origem) atua à saída do
        // amp. Só com a guitarra na chave, o gate fechava-se quando ela parava e calava o arpejo, que
        // continua sozinho (no fim do loop entra depois do gate). Agora o gate ouve também o arpejo.
        auto depoisDaGuitarra = [&] (bool emFrente, bool gate)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "arp_on", 1.0f);
            liga (p, "gate_on", gate ? 1.0f : 0.0f);
            if (! emFrente)
            {
                auto loop = p.getPedalOrder (1);
                loop.removeString ("ARPEJO");
                loop.add ("ARPEJO");   // o último do loop: o sítio dos estados de antes
                p.setPedalOrder (1, loop);
            }
            p.prepareToPlay (sr, bloco);
            auto di = sintetica::frase (sr);
            const int n = di.getNumSamples();
            di.setSize (1, n + (int) (2.0 * sr), true, true);
            const auto saida = processaDI (p, di, bloco);
            double soma = 0.0;
            for (int i = n + (int) (0.2 * sr); i < saida.getNumSamples(); ++i)
                soma += (double) saida.getSample (0, i) * saida.getSample (0, i);
            return 10.0 * std::log10 (soma / (saida.getNumSamples() - n - (int) (0.2 * sr)) + 1.0e-20);
        };
        const double frenteGate = depoisDaGuitarra (true, true), frenteSem = depoisDaGuitarra (true, false), fimGate = depoisDaGuitarra (false, true);
        std::printf ("      Arpejo depois de a guitarra parar (dBFS RMS): em frente %.1f (sem gate %.1f), no fim %.1f\n", frenteGate, frenteSem, fimGate);
        verifica (frenteSem > -40.0 && std::abs (frenteGate - frenteSem) < 1.0 && std::abs (frenteGate - fimGate) < 3.0,
                  "arpejador: em frente, o gate não cala o arpejo quando a guitarra para (como no fim do loop)");
    }

    // --- v0.8: compressor, looper, metrónomo, gravador ---

    {
        // Compressor: a diferença entre uma nota forte e uma fraca diminui.
        auto saidaComp = [&] (float amplitude, bool on)
        {
            fx::Compressor c;
            c.prepare (sr);
            auto x = seno (220.0, 0.6, amplitude);
            for (size_t i = 0; i < x.size(); i += (size_t) bloco)
                c.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), on, 8.0f, 5.0f);
            double soma = 0.0;
            for (size_t i = x.size() / 2; i < x.size(); ++i)
                soma += (double) x[i] * x[i];
            return 10.0 * std::log10 (soma / (double) (x.size() / 2));
        };
        const double antes = 20.0 * std::log10 (0.5 / 0.05);
        const double depois = saidaComp (0.5f, true) - saidaComp (0.05f, true);
        std::printf ("      Compressor: diferença forte/fraco %.1f dB -> %.1f dB\n", antes, depois);
        verifica (depois < antes - 8.0, "compressor: aperta a diferença entre notas fortes e fracas");
        verifica (std::abs (fx::Compressor::gainDb (-40.0f, -20.0f, 4.0f)) < 1.0e-6f
                  && std::abs (fx::Compressor::gainDb (0.0f, -20.0f, 4.0f) + 15.0f) < 1.0e-4f,
                  "compressor: abaixo do limiar não mexe; 20 dB acima a 4:1 baixa 15 dB");

        BactoneProcessor p;
        p.applyMidiNote (41, 0);
        verifica (p.params.getRawParameterValue ("comp_on")->load() > 0.5f, "MIDI: o pad 6 (nota 41) liga o compressor");
    }

    {
        // (v0.83) A forma de onda do Looper: 1 s gravado (meio segundo de som a 0,2, meio de silêncio);
        // dez picos ao longo do loop: os cinco primeiros à volta de 0,2 e os outros a zero. Vazio: tudo a zero.
        loop::Looper l;
        l.prepare (sr, 60.0);
        float picos[10] {};
        l.picos (picos, 10);
        bool vazio = true;
        for (float v : picos)
            vazio = vazio && v == 0.0f;
        auto frase = seno (330.0, 0.5, 0.2f);
        std::vector<float> io ((size_t) bloco);
        l.press();
        for (int pos = 0; pos < (int) sr; pos += bloco)
        {
            for (int i = 0; i < bloco; ++i)
                io[(size_t) i] = pos + i < (int) frase.size() ? frase[(size_t) (pos + i)] : 0.0f;
            l.process (io.data(), bloco, 1.0f);
        }
        l.press();   // fecha o loop
        std::fill (io.begin(), io.end(), 0.0f);
        l.process (io.data(), bloco, 1.0f);
        l.picos (picos, 10);
        bool certos = true;
        for (int i = 0; i < 10; ++i)
            certos = certos && (i < 4 ? std::abs (picos[i] - 0.2f) < 0.02f : i > 5 ? picos[i] < 0.001f : true);
        std::printf ("      Looper (forma de onda): %.3f %.3f ... %.3f %.3f\n", (double) picos[0], (double) picos[3], (double) picos[6], (double) picos[9]);
        verifica (vazio && certos, "looper: a forma de onda segue o que se gravou (som onde houve som, zero no silêncio)");
    }

    {
        // Looper: grava 0,5 s, fecha o loop, e o mesmo som volta a cada 0,5 s.
        loop::Looper l;
        l.prepare (sr, 60.0);
        const int meio = (int) (0.5 * sr);
        auto frase = seno (330.0, 0.5, 0.2f);
        std::vector<float> io ((size_t) bloco);
        std::vector<float> saida;
        int gravadas = 0;
        l.press();   // começa a gravar
        for (int pos = 0; pos < (int) (2.0 * sr); pos += bloco)
        {
            for (int i = 0; i < bloco; ++i)
                io[(size_t) i] = (pos + i < meio) ? frase[(size_t) (pos + i)] : 0.0f;
            if (pos <= meio && pos + bloco > meio && gravadas == 0)
            {
                // fecha o loop exatamente no início do bloco que passa os 0,5 s
                gravadas = 1;
            }
            if (pos == (meio / bloco + (meio % bloco != 0 ? 1 : 0)) * bloco)
                l.press();
            l.process (io.data(), bloco, 1.0f);
            saida.insert (saida.end(), io.begin(), io.end());
        }
        const double comp = l.getLengthSeconds();
        std::printf ("      Looper: loop de %.3f s, estado %d\n", comp, (int) l.getState());
        const int len = (int) std::round (comp * sr);
        bool repete = len > 0 && l.getState() == loop::Looper::State::playing;
        for (int i = 1000; i < 5000 && repete; ++i)
            repete = std::abs (saida[(size_t) (len + i)] - frase[(size_t) i]) < 1.0e-5f
                  && std::abs (saida[(size_t) (2 * len + i)] - frase[(size_t) i]) < 1.0e-5f;
        verifica (std::abs (comp - 0.5) < 0.01 && repete, "looper: grava e repete o loop, sempre igual");

        // Sobrepor: o loop passa a ter as duas camadas.
        l.press();   // sobrepor
        auto camada = seno (440.0, comp + 0.1, 0.1f);   // um pouco mais do que o loop (que tem 0,501 s)
        std::vector<float> antes (saida.end() - len, saida.end());
        int k = 0;
        for (int pos = 0; pos < len; pos += bloco)
        {
            const int nb = juce::jmin (bloco, len - pos);
            for (int i = 0; i < nb; ++i, ++k)
                io[(size_t) i] = camada[(size_t) k];
            l.process (io.data(), nb, 1.0f);
        }
        l.press();   // volta a tocar
        std::vector<float> depoisSob ((size_t) len, 0.0f);
        for (int pos = 0; pos < len; pos += bloco)
        {
            const int nb = juce::jmin (bloco, len - pos);
            std::fill (io.begin(), io.end(), 0.0f);
            l.process (io.data(), nb, 1.0f);
            std::copy (io.begin(), io.begin() + nb, depoisSob.begin() + pos);
        }
        const double e330 = energiaEm (depoisSob, 0, 330.0), e440 = energiaEm (depoisSob, 0, 440.0);
        verifica (e330 > 0.0 && e440 > 0.1 * e330, "looper: sobrepor junta uma camada nova ao loop");

        l.stop();
        std::fill (io.begin(), io.end(), 0.0f);
        for (int r = 0; r < 10; ++r)
            l.process (io.data(), bloco, 1.0f);
        float picoParado = 0.0f;
        std::fill (io.begin(), io.end(), 0.0f);
        l.process (io.data(), bloco, 1.0f);
        for (float v : io) picoParado = juce::jmax (picoParado, std::abs (v));
        l.clear();
        l.process (io.data(), bloco, 1.0f);
        verifica (picoParado < 1.0e-6f && l.getState() == loop::Looper::State::empty,
                  "looper: Parar silencia e Apagar esvazia o loop");
    }

    {
        // Looper: desfazer a última camada e meia velocidade.
        loop::Looper l;
        l.prepare (sr, 10.0);
        const int meio = (int) (0.5 * sr), b = 240;
        auto passa = [&] (std::function<float (int)> entrada, int amostras)
        {
            std::vector<float> saida ((size_t) amostras);
            for (int pos = 0; pos < amostras; pos += b)
            {
                const int n = juce::jmin (b, amostras - pos);
                for (int i = 0; i < n; ++i)
                    saida[(size_t) (pos + i)] = entrada (pos + i);
                l.process (saida.data() + pos, n, 1.0f);
            }
            return saida;
        };
        auto seno = [&] (double hz, float a) { return [=] (int i) { return a * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr); }; };
        auto nada = [] (int) { return 0.0f; };

        l.press();
        passa (seno (220.0, 0.3f), meio);   // grava A
        l.press();                          // fecha e toca
        const auto soA = passa (nada, meio);
        l.press();                          // sobrepõe B
        passa (seno (330.0, 0.2f), meio);
        l.press();                          // acaba a sobreposição
        const auto comB = passa (nada, meio);
        const bool podiaDesfazer = l.canUndo();
        l.undo();
        const auto desfeito = passa (nada, meio);
        float difAB = 0.0f, difDesfeito = 0.0f;
        for (int i = 2000; i < meio - 2000; ++i)
        {
            difAB = juce::jmax (difAB, std::abs (comB[(size_t) i] - soA[(size_t) i]));
            difDesfeito = juce::jmax (difDesfeito, std::abs (desfeito[(size_t) i] - soA[(size_t) i]));
        }
        verifica (podiaDesfazer && difAB > 0.1f && difDesfeito < 1.0e-5f && ! l.canUndo(),
                  "looper: desfazer tira a última camada e deixa o loop como estava");

        l.setHalfSpeed (true);
        const auto lento = passa (nada, 2 * meio);
        int cruzamentos = 0;
        for (size_t i = 1; i < lento.size(); ++i)
            if (lento[i - 1] < 0.0f && lento[i] >= 0.0f) ++cruzamentos;
        std::printf ("      Looper a meia velocidade: %.1f Hz (o loop tem 220 Hz)\n", cruzamentos / (2.0 * meio / sr));
        verifica (std::abs (cruzamentos / (2.0 * meio / sr) - 110.0) < 2.0, "looper: a meia velocidade toca uma oitava abaixo");
    }


    {
        // Metrónomo a 120 BPM: um clique a cada 0,5 s.
        loop::Metronome m;
        m.prepare (sr);
        juce::AudioBuffer<float> b (2, bloco);
        std::vector<double> cliques;
        float anterior = 0.0f;
        for (int pos = 0; pos < (int) (2.1 * sr); pos += bloco)
        {
            b.clear();
            m.process (b, bloco, true, 120.0, 0.5f);
            for (int i = 0; i < bloco; ++i)
            {
                const float v = std::abs (b.getSample (0, i));
                if (v > 0.05f && anterior <= 0.05f && (cliques.empty() || (pos + i) / sr - cliques.back() > 0.1))
                    cliques.push_back ((pos + i) / sr);
                anterior = v;
            }
        }
        bool certos = cliques.size() == 5;
        for (size_t i = 1; i < cliques.size(); ++i)
            certos = certos && std::abs ((cliques[i] - cliques[i - 1]) - 0.5) < 0.001;
        verifica (certos, "metrónomo: cliques a cada 0,5 s a 120 BPM");
    }

    {
        // Gravador: 1 s de áudio dá um .wav de DI com 1 s e um de som estéreo.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteGravacao");
        pasta.deleteRecursively();
        juce::String erro;
        const bool comecou = p.recorder.start (pasta, sr, 2, erro);
        corre (p, sr, bloco, 1.0, true, 0);
        p.recorder.stop();

        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        const auto ficheiros = pasta.findChildFiles (juce::File::findFiles, false, "*.wav");
        bool di = false, som = false;
        for (const auto& f : ficheiros)
            if (std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (f)); r != nullptr)
            {
                const bool umSegundo = std::abs ((double) r->lengthInSamples - sr) < bloco;
                if (f.getFileName().endsWith ("DI.wav")) di = umSegundo && r->numChannels == 1;
                if (f.getFileName().endsWith ("Som.wav")) som = umSegundo && r->numChannels == 2;
            }
        std::printf ("      Gravador: %d ficheiros em %s\n", ficheiros.size(), pasta.getFullPathName().toRawUTF8());
        verifica (comecou && di && som, "gravador: grava a DI (mono) e o som (estéreo) com a duração certa");
        pasta.deleteRecursively();
    }

    {
        // --- Boost com tipos e Foco, Overdrive com vozes e Graves, Tom da oitava do Octaver (29/11/2026) ---
        auto bufferDe = [] (const std::vector<float>& x)
        {
            juce::AudioBuffer<float> b (1, (int) x.size());
            b.copyFrom (0, 0, x.data(), (int) x.size());
            return b;
        };
        auto vetorDe = [] (const juce::AudioBuffer<float>& b)
        {
            return std::vector<float> (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        };
        auto volumeDe = [&] (std::function<void (BactoneProcessor&)> configura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
        };
        // Quanto sai de um seno (em dB), com o processador configurado; sem gate, para ser a direito.
        auto saiDb = [&] (std::function<void (BactoneProcessor&)> configura, double hz, float amplitude = 0.02f)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "gate_on", 0.0f);
            configura (p);
            p.prepareToPlay (sr, bloco);
            const auto y = vetorDe (processaDI (p, bufferDe (seno (hz, 0.6, amplitude)), bloco));
            return 10.0 * std::log10 (energiaEm (y, (size_t) (0.3 * sr), hz) + 1.0e-30);
        };
        // O ganho do Boost numa frequência: ligado menos desligado.
        auto boostDb = [&] (double hz, float nivel = 6.0f)
        {
            return saiDb ([=] (BactoneProcessor& p) { liga (p, "boost_on", 1.0f); liga (p, "boost_level", nivel); }, hz)
                   - saiDb ([] (BactoneProcessor&) {}, hz);
        };

        // Boost: a resposta (v0.50: só o tipo Médios, o Boost de sempre).
        const double med100 = boostDb (100.0), med800 = boostDb (800.0), med3k = boostDb (3000.0);
        std::printf ("      Boost (Nível 6 dB), ganho a 100 Hz / 800 Hz / 3 kHz: %.1f / %.1f / %.1f dB\n", med100, med800, med3k);
        verifica (std::abs (med100 - 0.4) < 1.0 && std::abs (med800 - 11.0) < 1.0 && med800 > med3k + 3.0,
                  "boost: é o Boost de sempre (menos graves, bossa nos 800 Hz)");

        // v0.51: o Foco saiu (fica a 5): um preset antigo com o Foco noutro sítio soa como a 5.
        {
            auto foco = [&] (float f)
            {
                BactoneProcessor p;
                liga (p, "boost_focus", f);
                auto estado = p.params.copyState();
                PresetManager::sanitise (p.params, estado);
                return estado.getChildWithProperty ("id", "boost_focus").getProperty ("value");
            };
            verifica ((float) foco (0.0f) == 5.0f && (float) foco (10.0f) == 5.0f,
                      "boost (v0.51): o Foco saiu; um preset antigo com o Foco noutro sítio fica a 5");
        }

        // A saturação do topo: a curva não mexe abaixo de 0,5, é ímpar, cresce sempre e não passa de 1,5.
        bool curvaBem = BactoneProcessor::boostSaturate (0.3f) == 0.3f && BactoneProcessor::boostSaturate (-0.5f) == -0.5f;
        for (float u = 0.0f; u < 30.0f; u += 0.01f)
        {
            const float a = BactoneProcessor::boostSaturate (u), b = BactoneProcessor::boostSaturate (u + 0.01f);
            curvaBem = curvaBem && b >= a && b <= 1.5f && BactoneProcessor::boostSaturate (-u) == -a && b - a <= 0.0102f;
        }
        // Até aos 12 dB o Boost é a direito mesmo com a guitarra forte; aos 24 dB arredonda os picos.
        // (O Master em baixo, para o limitador da saída não entrar nas contas; contra o Boost com o
        // Nível a 0, para os filtros não entrarem nas contas.)
        auto forteDb = [&] (float nivel, float amplitude)
        {
            return saiDb ([=] (BactoneProcessor& p) { liga (p, "master", -30.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_level", nivel); }, 440.0, amplitude)
                   - saiDb ([] (BactoneProcessor& p) { liga (p, "master", -30.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_level", 0.0f); }, 440.0, amplitude);
        };
        const double forte12 = forteDb (12.0f, 0.02f), forte12b = forteDb (12.0f, 0.5f), fraco24 = forteDb (24.0f, 0.02f), forte24 = forteDb (24.0f, 0.5f);
        std::printf ("      Boost: a 12 dB dá %.2f dB (guitarra fraca) e %.2f dB (forte); a 24 dB dá %.1f dB (fraca) e %.1f dB (forte: saturado)\n",
                     forte12, forte12b, fraco24, forte24);
        verifica (curvaBem && std::abs (forte12 - 12.0) < 0.2 && std::abs (forte12b - 12.0) < 0.2 && std::abs (fraco24 - 24.0) < 0.3 && forte24 < 14.0 && forte24 > 6.0,
                  "boost: até aos 12 dB é a direito; daí para cima a saturação suave arredonda os picos fortes");

        // v0.95: o anti-aliasing da saturação é de 2.ª ordem; a 24 dB um seno de 4,5 kHz ficava a -38 dB, agora abaixo de -48 dB;
        // até aos 12 dB nada muda (sem aliasing).
        {
            auto aliasBoost = [&] (float nivel, double hz)
            {
                return aliasingDb ([=] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_level", nivel); }, sr, hz, 0.3f, 40);
            };
            const double a24 = juce::jmax (aliasBoost (24.0f, 1234.5), aliasBoost (24.0f, 4567.0)), a12 = aliasBoost (12.0f, 4567.0);
            std::printf ("      Boost, aliasing a 24 dB (pior de 1,2 e 4,5 kHz): %.1f dB; a 12 dB: %.1f dB\n", a24, a12);
            verifica (a24 < -48.0 && a12 < -85.0, "boost (v0.95): a saturação tem anti-aliasing de 2.ª ordem (a 24 dB abaixo de -48 dB; a 12 dB, nenhum)");
        }

        // v0.95: os Graves do Boost (prateleira de graves a 150 Hz): a 5 não mexem; a 10 sobem os graves e deixam os médios.
        {
            auto comGraves = [&] (float graves, double hz)
            {
                return saiDb ([=] (BactoneProcessor& p) { liga (p, "master", -30.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_level", 0.0f); liga (p, "boost_graves", graves); }, hz);
            };
            const double sobe60 = comGraves (10.0f, 60.0) - comGraves (5.0f, 60.0), desce60 = comGraves (0.0f, 60.0) - comGraves (5.0f, 60.0);
            const double medios = comGraves (10.0f, 2000.0) - comGraves (5.0f, 2000.0);
            const double neutro = saiDb ([] (BactoneProcessor& p) { liga (p, "master", -30.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_level", 0.0f); }, 60.0) - comGraves (5.0f, 60.0);
            std::printf ("      Boost, Graves a 10 / 0 contra 5 a 60 Hz: %+.1f / %+.1f dB; a 2 kHz: %+.2f dB\n", sobe60, desce60, medios);
            verifica (sobe60 > 8.0 && desce60 < -8.0 && std::abs (medios) < 0.5 && std::abs (neutro) < 0.01,
                      "boost (v0.95): os Graves sobem e descem os graves (±12 dB) sem mexer nos médios; a 5 não mexem");
        }

        // v0.95: a Largura do reverb: a 100 % o de sempre; a 0 a cauda fica em mono (esquerda = direita).
        {
            auto diferencaLR = [&] (float largura)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "gate_on", 0.0f);
                liga (p, "reverb_on", 1.0f);
                liga (p, "reverb_mix", 100.0f);
                liga (p, "reverb_width", largura);
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, bloco);
                juce::MidiBuffer midi;
                double dif = 0.0, tot = 0.0;
                for (int pos = 0; pos < (int) (sr * 2.0); pos += bloco)
                {
                    buf.clear();
                    for (int i = 0; i < bloco; ++i)
                        buf.setSample (0, i, pos < (int) (sr * 0.3) ? 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * (pos + i) / sr) : 0.0f);
                    p.processBlock (buf, midi);
                    midi.clear();
                    if (pos > (int) (sr * 0.8))
                        for (int i = 0; i < bloco; ++i)
                        {
                            const double a = buf.getSample (0, i), b = buf.getSample (1, i);
                            dif += (a - b) * (a - b);
                            tot += a * a + b * b;
                        }
                }
                return 10.0 * std::log10 ((dif + 1.0e-30) / (tot + 1.0e-30));
            };
            const double larga = diferencaLR (100.0f), meia = diferencaLR (50.0f), mono = diferencaLR (0.0f);
            std::printf ("      Reverb, diferença entre esquerda e direita (dB do total): Largura 100 %% %.1f, 50 %% %.1f, 0 %% %.1f\n", larga, meia, mono);
            verifica (larga > -12.0 && meia < larga - 2.0 && mono < -80.0, "reverb (v0.95): a Largura fecha a cauda para o meio; a 0 é mono");
        }

        // Overdrive: com os valores por omissão (voz Suave, Graves 5) dá, amostra a amostra, o de antes
        // (a conta antiga está aqui escrita outra vez).
        {
            auto x = vetorDe (sintetica::frase (sr));
            x.resize ((size_t) (2.0 * sr));
            auto novo = x, antigo = x;
            fx::Overdrive od;
            od.prepare (sr);
            for (size_t i = 0; i < novo.size(); i += (size_t) bloco)
                od.process (novo.data() + i, (int) juce::jmin ((size_t) bloco, novo.size() - i), true, 6.0f, 4.0f, 5.0f, fx::Overdrive::suave, 5.0f);

            juce::SmoothedValue<float> gain, outGain, toneCoef, mix;
            for (auto* s : { &gain, &outGain, &toneCoef })
                s->reset (sr, 0.05);
            mix.reset (sr, 0.02);
            mix.setCurrentAndTargetValue (0.0f);
            mix.setTargetValue (1.0f);
            const float hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 720.0 / sr);
            float hp = 0.0f, hpPrev = 0.0f, toneState = 0.0f;
            adaa::FirstOrder curve;
            curve.reset (fx::Overdrive::shapeAntiderivative);
            gain.setTargetValue (juce::Decibels::decibelsToGain (12.0f + 3.0f * 6.0f));
            const float compensacao = -1.7f + (6.0f / 2.5f - 2.0f) * (-3.9f + 1.7f);
            outGain.setTargetValue (juce::Decibels::decibelsToGain (-27.0f + 2.4f * 5.0f + compensacao));
            toneCoef.setTargetValue ((float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * (double) (1200.0f * std::pow (7000.0f / 1200.0f, 0.4f)) / sr)));
            for (auto& v : antigo)
            {
                const float e = v;
                hp = hpCoef * (hp + e - hpPrev);
                hpPrev = e;
                const float y = curve.process ((double) ((hp + 0.25f * e) * gain.getNextValue()), fx::Overdrive::shapeD, fx::Overdrive::shapeAntiderivative);
                toneState += toneCoef.getNextValue() * (y - toneState);
                const float wet = toneState * outGain.getNextValue();
                v = e + mix.getNextValue() * (wet - e);
            }
            float diferenca = 0.0f;
            for (size_t i = 0; i < novo.size(); ++i)
                diferenca = std::max (diferenca, std::abs (novo[i] - antigo[i]));
            std::printf ("      Overdrive Suave com os Graves a 5 contra a conta de antes: maior diferença %.2g\n", diferenca);
            verifica (diferenca < 1.0e-6f, "overdrive: a voz Suave com os Graves a 5 é o overdrive de antes (os presets antigos soam igual)");
        }

        // Harmónicos pares: a voz Suave quase não os tem (corte simétrico); a Médios tem (corte
        // assimétrico); a Transparente (v0.88: o circuito, com um par de díodos de germânio um pouco
        // diferentes um do outro) tem-nos fracos.
        double par[3], continua[3];
        for (int voz = 0; voz < 3; ++voz)
        {
            fx::Overdrive od;
            od.prepare (sr);
            auto x = seno (220.0, 1.0, 0.1f);
            for (size_t i = 0; i < x.size(); i += (size_t) bloco)
                od.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 5.0f, 10.0f, 5.0f, voz, 5.0f);
            par[voz] = 10.0 * std::log10 (energiaEm (x, x.size() / 2, 440.0) / energiaEm (x, x.size() / 2, 220.0) + 1.0e-30);
            double soma = 0.0;
            for (size_t i = x.size() / 2; i < x.size(); ++i)
                soma += x[i];
            continua[voz] = std::abs (soma / (double) (x.size() / 2));
        }
        std::printf ("      Overdrive, 2.º harmónico de um Lá: Suave %.0f dB, Médios %.0f dB, Transparente %.0f dB (parte contínua: %.1g, %.1g, %.1g)\n",
                     par[0], par[1], par[2], continua[0], continua[1], continua[2]);
        verifica (par[0] < -60.0 && par[1] > -35.0 && par[2] > -75.0 && par[2] < -30.0,
                  "overdrive: a voz Médios corta assimétrico (harmónicos pares), a Suave não, e a Transparente tem os pares fracos do par de germânio");
        verifica (continua[1] < 1.0e-3 && continua[2] < 1.0e-3, "overdrive: o corte assimétrico não deixa parte contínua no som");

        // A voz Transparente deixa passar o som limpo: uma nota fraca sai quase sem distorção.
        // A voz Médios tem mais médios do que graves.
        auto odDb = [&] (int voz, float graves, double hz, float amplitude)
        {
            fx::Overdrive od;
            od.prepare (sr);
            auto x = seno (hz, 0.6, amplitude);
            for (size_t i = 0; i < x.size(); i += (size_t) bloco)
                od.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 0.0f, 10.0f, 5.0f, voz, graves);
            return 10.0 * std::log10 (energiaEm (x, x.size() / 2, hz) + 1.0e-30);
        };
        const double medForma = odDb (1, 5.0f, 800.0, 0.002f) - odDb (1, 5.0f, 100.0, 0.002f);
        const double suaveForma = odDb (0, 5.0f, 800.0, 0.002f) - odDb (0, 5.0f, 100.0, 0.002f);
        const double transpForma = odDb (2, 5.0f, 800.0, 0.002f) - odDb (2, 5.0f, 100.0, 0.002f);
        std::printf ("      Overdrive (Drive 0, nota fraca), 800 Hz acima dos 100 Hz: Suave %.1f dB, Médios %.1f dB, Transparente %.1f dB\n",
                     suaveForma, medForma, transpForma);
        verifica (medForma > suaveForma + 4.0 && transpForma < suaveForma - 3.0,
                  "overdrive: a voz Médios aperta os graves e dá médios; a Transparente fica mais cheia do que a Suave");

        // Graves: quanto grave entra na saturação (medido com uma nota fraca, onde o pedal é a direito).
        bool gravesBem = true;
        juce::String gravesTexto;
        for (int voz = 0; voz < 3; ++voz)
        {
            const double g0 = odDb (voz, 0.0f, 100.0, 0.002f) - odDb (voz, 0.0f, 2000.0, 0.002f);
            const double g5 = odDb (voz, 5.0f, 100.0, 0.002f) - odDb (voz, 5.0f, 2000.0, 0.002f);
            const double g10 = odDb (voz, 10.0f, 100.0, 0.002f) - odDb (voz, 10.0f, 2000.0, 0.002f);
            gravesTexto << juce::String (g0, 1) << " / " << juce::String (g5, 1) << " / " << juce::String (g10, 1) << "   ";
            gravesBem = gravesBem && g10 > g5 + (voz == 2 ? 1.0 : 3.0) && g5 > g0 + (voz == 2 ? 1.0 : 3.0);
        }
        std::printf ("      Overdrive, 100 Hz em relação a 2 kHz com os Graves a 0 / 5 / 10, por voz: %s(dB)\n", gravesTexto.toRawUTF8());
        verifica (gravesBem && fx::Overdrive::bassMix (5.0f) == 0.25f && fx::Overdrive::bassMix (0.0f) == 0.0f && std::abs (fx::Overdrive::bassMix (10.0f) - 1.0f) < 1.0e-5f,
                  "overdrive: o botão Graves põe mais ou menos graves na saturação (a 5, o quarto de sempre)");

        // Volume: cada voz, com o Nível a 5, fica perto do volume sem pedal com qualquer Drive e
        // com os Graves em qualquer sítio.
        const double semPedal = volumeDe ([] (BactoneProcessor&) {});
        double piorVoz = 0.0, piorGraves = 0.0;
        for (int voz = 0; voz < 3; ++voz)
        {
            juce::String linha;
            for (const float drive : { 0.0f, 1.25f, 2.5f, 3.75f, 5.0f, 6.25f, 7.5f, 8.75f, 10.0f })
            {
                const double v = volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz); liga (p, "od_drive", drive); }) - semPedal;
                linha << juce::String (v, 1) << "  ";
                piorVoz = std::max (piorVoz, std::abs (v));
            }
            linha << "| Graves 0 e 10: ";
            for (const float graves : { 0.0f, 10.0f })
                for (const float drive : { 0.0f, 3.0f, 6.0f, 10.0f })
                {
                    const double v = volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz); liga (p, "od_drive", drive);
                                                                          liga (p, "od_bass", graves); }) - semPedal;
                    linha << juce::String (v, 1) << "  ";
                    piorGraves = std::max (piorGraves, std::abs (v));
                }
            std::printf ("      Overdrive voz %d, volume em relação ao som sem pedal, por Drive: %s\n", voz, linha.toRawUTF8());
        }
        verifica (piorVoz < 1.5, "volumes: as três vozes do overdrive ficam perto do volume sem pedal com qualquer Drive (±1,5 dB)");
        verifica (piorGraves < 2.5, "volumes: o overdrive com os Graves a 0 ou a 10 não salta de volume (±2,5 dB)");

        // Estabilidade: tudo a fundo, entrada muito forte com silêncios, a trocar de voz e a mexer nos Graves.
        {
            fx::Overdrive od;
            od.prepare (sr);
            juce::Random acaso (7);
            std::vector<float> x ((size_t) (3.0 * sr));
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = ((i / 9600) % 3 == 2) ? 0.0f : 4.0f * (acaso.nextFloat() * 2.0f - 1.0f);
            bool finito = true;
            float pico = 0.0f;
            int b = 0;
            for (size_t i = 0; i < x.size(); i += (size_t) bloco, ++b)
            {
                od.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 10.0f, 10.0f, 10.0f, (b / 20) % 3, (float) (b % 11));
                for (size_t k = i; k < juce::jmin (i + (size_t) bloco, x.size()); ++k)
                {
                    finito = finito && std::isfinite (x[k]);
                    pico = std::max (pico, std::abs (x[k]));
                }
            }
            // E trocar de voz a meio de uma nota não estala: o maior salto entre amostras não passa
            // muito do de uma voz só.
            auto maiorSalto = [&] (bool troca)
            {
                fx::Overdrive o;
                o.prepare (sr);
                auto s = seno (220.0, 1.0, 0.1f);
                float salto = 0.0f;
                int bl = 0;
                for (size_t i = 0; i < s.size(); i += (size_t) bloco, ++bl)
                    o.process (s.data() + i, (int) juce::jmin ((size_t) bloco, s.size() - i), true, 5.0f, 5.0f, 5.0f, troca ? 1 + (bl / 8) % 2 : 1, 5.0f);
                for (size_t i = (size_t) (0.1 * sr) + 1; i < s.size(); ++i)
                    salto = std::max (salto, std::abs (s[i] - s[i - 1]));
                return salto;
            };
            const float saltoUma = maiorSalto (false), saltoTroca = maiorSalto (true);
            std::printf ("      Overdrive a fundo com ruído forte, a trocar de voz: pico %.2f; maior salto a trocar de voz numa nota %.4f (sem trocar %.4f)\n",
                         pico, saltoTroca, saltoUma);
            verifica (finito && pico < 20.0f, "overdrive: as três vozes aguentam tudo a fundo sem NaN nem rebentar");
            verifica (saltoTroca < 3.0f * saltoUma, "overdrive: trocar de voz com o som a passar não estala");
        }

        // --- v0.26: Overdrive com os modos de díodos (Clássico, Corte duro) e as opções novas ---
        {
            using OD = fx::Overdrive;
            auto corre1 = [&] (std::vector<float> x, int voz, float drive, OD::Extras ex, float tom = 10.0f, float graves = 5.0f, int qualidade = 0)
            {
                OD od;
                od.prepare (sr, bloco);
                for (size_t i = 0; i < x.size(); i += (size_t) bloco)
                    od.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, drive, tom, 5.0f, voz, graves, qualidade, ex);
                return x;
            };
            auto dbEm = [&] (const std::vector<float>& y, double hz) { return 10.0 * std::log10 (energiaEm (y, y.size() / 2, hz) + 1.0e-30); };
            auto exDiodo = [] (int d) { OD::Extras e; e.diodo = d; return e; };

            // Nos valores de origem as opções novas não mexem nas vozes de antes (nem os díodos,
            // que nelas não contam), com a Qualidade Normal e a Máxima: amostra a amostra.
            {
                auto frase = vetorDe (sintetica::frase (sr));
                frase.resize ((size_t) sr);
                float pior = 0.0f;
                for (int voz = 0; voz < 3; ++voz)
                    for (int q : { 0, 2 })
                    {
                        auto a = frase, b = frase;
                        OD o1, o2;
                        o1.prepare (sr, bloco);
                        o2.prepare (sr, bloco);
                        OD::Extras e;
                        e.diodo = OD::led;
                        for (size_t i = 0; i < a.size(); i += (size_t) bloco)
                        {
                            const int k = (int) juce::jmin ((size_t) bloco, a.size() - i);
                            o1.process (a.data() + i, k, true, 6.0f, 4.0f, 5.0f, voz, 5.0f, q);
                            o2.process (b.data() + i, k, true, 6.0f, 4.0f, 5.0f, voz, 5.0f, q, e);
                        }
                        for (size_t i = 0; i < a.size(); ++i)
                            pior = std::max (pior, std::abs (a[i] - b[i]));
                    }
                verifica (pior == 0.0f, "overdrive: as opções novas nos valores de origem não mexem nas vozes de antes (amostra a amostra)");
            }

            // Harmónicos de um Lá (220 Hz) com o Drive a 5, por modo e díodo.
            juce::String texto;
            double h2[2][4], h3[2][4], impares[2][4];
            for (int m = 0; m < 2; ++m)
                for (int d = 0; d < 4; ++d)
                {
                    const auto y = corre1 (seno (220.0, 1.0, 0.1f), OD::classico + m, 5.0f, exDiodo (d));
                    const double f = dbEm (y, 220.0);
                    h2[m][d] = dbEm (y, 440.0) - f;
                    h3[m][d] = dbEm (y, 660.0) - f;
                    impares[m][d] = 10.0 * std::log10 (energiaEm (y, y.size() / 2, 660.0) + energiaEm (y, y.size() / 2, 1100.0)
                                                       + energiaEm (y, y.size() / 2, 1540.0) + 1.0e-30) - f;
                    texto << (m == 0 ? "Clássico " : "Corte duro ") << juce::String (BactoneProcessor::odDiodeNames[d]) << " "
                          << juce::String (h2[m][d], 0) << "/" << juce::String (h3[m][d], 0) << "/" << juce::String (impares[m][d], 0) << "  ";
                }
            std::printf ("      Overdrive, Lá com o Drive a 5, 2.º / 3.º / ímpares (3.º+5.º+7.º) em dB: %s\n", texto.toRawUTF8());
            verifica (h2[0][OD::silicio] < -50.0 && h2[1][OD::silicio] < -50.0 && h2[0][OD::assimetrico] > -35.0 && h2[1][OD::assimetrico] > -35.0
                      && h2[0][OD::germanio] > -60.0 && h2[1][OD::germanio] > -60.0,
                      "overdrive: silício e LED simétricos (sem pares); assimétrico e germânio com harmónicos pares");
            // v0.88: o Clássico vê a guitarra em volts e deixa passar o som limpo por cima do corte:
            // com a nota forte, o Corte duro (que corta tudo) tem muito mais harmónicos ímpares.
            auto imparesForte = [&] (int voz)
            {
                const auto y = corre1 (seno (220.0, 1.0, 0.5f), voz, 5.0f, exDiodo (OD::silicio));
                return 10.0 * std::log10 (energiaEm (y, y.size() / 2, 660.0) + energiaEm (y, y.size() / 2, 1100.0) + energiaEm (y, y.size() / 2, 1540.0) + 1.0e-30) - dbEm (y, 220.0);
            };
            const double duroForte = imparesForte (OD::corteDuro), classicoForte = imparesForte (OD::classico);
            std::printf ("      Overdrive, Lá forte (0,5) com o Drive a 5, ímpares: Clássico %.1f dB, Corte duro %.1f dB\n", classicoForte, duroForte);
            verifica (duroForte > classicoForte + 3.0, "overdrive: com a nota forte o Corte duro tem mais harmónicos ímpares do que o Clássico (que deixa passar o som limpo)");

            // Onde cortam: o germânio corta mais cedo (tensão mais baixa) e mais suave (menos 3.º
            // harmónico com o mesmo Drive), o LED mais tarde (com uma nota fraca quase não distorce).
            double fraco[4], corteV[4];
            for (int d = 0; d < 4; ++d)
            {
                const auto y = corre1 (seno (220.0, 1.0, 0.01f), OD::classico, 5.0f, exDiodo (d));
                fraco[d] = dbEm (y, 660.0) - dbEm (y, 220.0);
                fx::Diodos c;
                c.configura (d, 1.0e3);
                corteV[d] = c.resolve (5.0);
            }
            std::printf ("      Overdrive Clássico, nota fraca (0,01), 3.º harmónico: Silício %.0f, Germânio %.0f, LED %.0f, Assimétrico %.0f dB; "
                         "tensão de corte (5 V por 1k): %.2f, %.2f, %.2f, %.2f V\n", fraco[0], fraco[1], fraco[2], fraco[3], corteV[0], corteV[1], corteV[2], corteV[3]);
            verifica (corteV[OD::germanio] < corteV[OD::silicio] - 0.15 && corteV[OD::led] > corteV[OD::silicio] + 0.5
                      && h3[0][OD::germanio] < h3[0][OD::silicio] - 6.0 && fraco[OD::led] < fraco[OD::silicio] - 20.0,
                      "overdrive: o germânio corta mais cedo e mais suave do que o silício, e o LED mais tarde");

            // A curva dos díodos: a antiderivada é mesmo a de v(u) (derivada numérica) e v resolve a equação.
            {
                bool certa = true;
                for (int d = 0; d < 4; ++d)
                    for (double r : { 150.0e3, 1.0e3 })
                    {
                        fx::Diodos c;
                        c.configura (d, r);
                        for (double u = -50.0; u <= 50.0; u += 0.37)
                        {
                            const double v = c.resolve (u), h = 1.0e-4;
                            const double resto = v + c.k1 * (std::exp (v / c.a1) - 1.0) - c.k2 * (std::exp (-v / c.a2) - 1.0) - u;
                            const double deriv = (c.antiderivada (u + h) - c.antiderivada (u - h)) / (2.0 * h);
                            certa = certa && std::abs (resto) < 1.0e-9 * (1.0 + std::abs (u)) && std::abs (deriv - v) < 1.0e-5 && std::abs (v) < std::abs (u) + 1.0e-12;
                        }
                    }
                verifica (certa, "overdrive: a curva dos díodos resolve a equação de Shockley e a antiderivada bate certo");
            }

            // Clássico: o grave passa limpo (o passa-altos dos 720 Hz só alimenta o ganho) e há uma
            // bossa nos médios; com o Drive a 10 o condensador do laço corta os agudos mais cedo.
            const double cl100 = dbEm (corre1 (seno (100.0, 0.6, 0.0005f), OD::classico, 0.0f, {}), 100.0);
            const double cl1k = dbEm (corre1 (seno (1000.0, 0.6, 0.0005f), OD::classico, 0.0f, {}), 1000.0);
            const double cl5k0 = dbEm (corre1 (seno (10000.0, 0.6, 0.0005f), OD::classico, 0.0f, {}), 10000.0) - cl1k;
            const double cl5k10 = dbEm (corre1 (seno (10000.0, 0.6, 0.0005f), OD::classico, 10.0f, {}), 10000.0)
                                  - dbEm (corre1 (seno (1000.0, 0.6, 0.0005f), OD::classico, 10.0f, {}), 1000.0);
            std::printf ("      Overdrive Clássico, nota muito fraca: 1 kHz acima de 100 Hz %.1f dB; 10 kHz contra 1 kHz: Drive 0 %.1f, Drive 10 %.1f dB\n",
                         cl1k - cl100, cl5k0, cl5k10);
            verifica (cl1k - cl100 > 8.0 && cl5k10 < cl5k0 - 3.0, "overdrive: o Clássico tem a bossa nos médios e corta os agudos com o Drive (o condensador do laço)");

            // Corte duro: o passa-baixo antes do corte desce com o Drive.
            const double du8k5 = dbEm (corre1 (seno (8000.0, 0.6, 0.00002f), OD::corteDuro, 5.0f, {}), 8000.0)
                                 - dbEm (corre1 (seno (1000.0, 0.6, 0.00002f), OD::corteDuro, 5.0f, {}), 1000.0);
            const double du8k10 = dbEm (corre1 (seno (8000.0, 0.6, 0.000002f), OD::corteDuro, 10.0f, {}), 8000.0)
                                  - dbEm (corre1 (seno (1000.0, 0.6, 0.000002f), OD::corteDuro, 10.0f, {}), 1000.0);
            std::printf ("      Overdrive Corte duro, 8 kHz contra 1 kHz (nota muito fraca): Drive 5 %.1f, Drive 10 %.1f dB\n", du8k5, du8k10);
            verifica (du8k10 < du8k5 - 3.0, "overdrive: no Corte duro o passa-baixo antes do corte desce com o Drive");

            // Médios: +9 / -9 dB na frequência escolhida (um terço volta no volume: +6 / -6 dB).
            auto medios = [&] (float botao, float hzMedios, double hz)
            {
                OD::Extras e;
                e.medios = botao;
                e.mediosHz = hzMedios;
                return dbEm (corre1 (seno (hz, 0.6, 0.002f), OD::suave, 0.0f, e), hz) - dbEm (corre1 (seno (hz, 0.6, 0.002f), OD::suave, 0.0f, {}), hz);
            };
            const double mais = medios (10.0f, 800.0f, 800.0), menos = medios (0.0f, 800.0f, 800.0), longe = medios (10.0f, 800.0f, 4000.0),
                         alto = medios (10.0f, 2000.0f, 2000.0);
            std::printf ("      Overdrive Médios: a 10 %.1f dB, a 0 %.1f dB (800 Hz); a 4 kHz %.1f dB; com 2 kHz, nos 2 kHz %.1f dB\n", mais, menos, longe, alto);
            verifica (mais > 5.0 && mais < 7.0 && menos < -5.0 && menos > -7.0 && longe < -1.5 && alto > 5.0,
                      "overdrive: o botão Médios sobe e desce a bossa na frequência escolhida");

            // Aperto: mais baixo deixa entrar mais graves no corte.
            OD::Extras largo, apertado;
            largo.apertoHz = 150.0f;
            apertado.apertoHz = 1500.0f;
            const double ap150 = dbEm (corre1 (seno (150.0, 0.6, 0.002f), OD::suave, 0.0f, largo), 150.0) - dbEm (corre1 (seno (2000.0, 0.6, 0.002f), OD::suave, 0.0f, largo), 2000.0);
            const double ap1500 = dbEm (corre1 (seno (150.0, 0.6, 0.002f), OD::suave, 0.0f, apertado), 150.0) - dbEm (corre1 (seno (2000.0, 0.6, 0.002f), OD::suave, 0.0f, apertado), 2000.0);
            std::printf ("      Overdrive Aperto, 150 Hz contra 2 kHz: Aperto 150 Hz %.1f dB, 1500 Hz %.1f dB\n", ap150, ap1500);
            verifica (ap150 > ap1500 + 6.0, "overdrive: o Aperto escolhe quanto grave entra no corte");

            // Mistura a 0: o som limpo, sem mais nada (passada a rampa).
            {
                OD::Extras e;
                e.mistura = 0.0f;
                const auto x = seno (220.0, 0.5, 0.1f);
                const auto y = corre1 (x, OD::classico, 10.0f, e);
                float pior = 0.0f;
                for (size_t i = (size_t) (0.1 * sr); i < x.size(); ++i)
                    pior = std::max (pior, std::abs (y[i] - x[i]));
                verifica (pior < 1.0e-6f, "overdrive: a Mistura a 0 deixa só o som limpo");
            }

            // Volume: cada modo e díodo, com o Nível a 5, perto do som sem pedal com qualquer Drive;
            // com a Mistura a meio também.
            const double semPedal = volumeDe ([] (BactoneProcessor&) {});
            double pior = 0.0, piorMistura = 0.0;
            for (int voz : { (int) OD::classico, (int) OD::corteDuro })
                for (int d = 0; d < 4; ++d)
                {
                    juce::String linha;
                    for (const float drive : { 0.0f, 3.0f, 6.0f, 10.0f })
                    {
                        const double v = volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                              liga (p, "od_diode", (float) d); liga (p, "od_drive", drive); }) - semPedal;
                        linha << juce::String (v, 1) << "  ";
                        pior = std::max (pior, std::abs (v));
                    }
                    std::printf ("      Overdrive %s %s, volume contra o som sem pedal (Drive 0, 3, 6, 10): %s\n", voz == OD::classico ? "Clássico" : "Corte duro",
                                 BactoneProcessor::odDiodeNames[d].toRawUTF8(), linha.toRawUTF8());
                }
            for (int voz = 0; voz < OD::numVoices; ++voz)
            {
                const double v = volumeDe ([=] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz); liga (p, "od_mix", 50.0f); }) - semPedal;
                piorMistura = std::max (piorMistura, std::abs (v));
            }
            std::printf ("      Overdrive com a Mistura a 50 %%: pior volume contra o som sem pedal %.1f dB\n", piorMistura);
            verifica (pior < 1.5, "volumes: os modos Clássico e Corte duro, com cada díodo, ficam perto do volume sem pedal com qualquer Drive (±1,5 dB)");
            verifica (piorMistura < 1.5, "volumes: o overdrive com a Mistura a meio não salta de volume (±1,5 dB)");

            // Estabilidade e trocas: tudo a fundo com ruído forte, a trocar de modo e de díodo.
            {
                OD od;
                od.prepare (sr, bloco);
                juce::Random acaso (9);
                std::vector<float> x ((size_t) (3.0 * sr));
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] = ((i / 9600) % 3 == 2) ? 0.0f : 4.0f * (acaso.nextFloat() * 2.0f - 1.0f);
                bool finito = true;
                float pico = 0.0f;
                int b = 0;
                for (size_t i = 0; i < x.size(); i += (size_t) bloco, ++b)
                {
                    OD::Extras e;
                    e.diodo = (b / 7) % 4;
                    e.medios = (float) (b % 11);
                    e.mistura = (b % 5) * 0.25f;
                    e.apertoHz = 100.0f + (float) (b % 15) * 100.0f;
                    od.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 10.0f, 10.0f, 10.0f, OD::classico + (b / 20) % 2,
                                (float) (b % 11), (b / 40) % 3, e);
                    for (size_t k = i; k < juce::jmin (i + (size_t) bloco, x.size()); ++k)
                    {
                        finito = finito && std::isfinite (x[k]);
                        pico = std::max (pico, std::abs (x[k]));
                    }
                }
                auto maiorSalto = [&] (bool troca)
                {
                    OD o;
                    o.prepare (sr, bloco);
                    auto s = seno (220.0, 1.0, 0.1f);
                    float salto = 0.0f;
                    int bl = 0;
                    for (size_t i = 0; i < s.size(); i += (size_t) bloco, ++bl)
                        o.process (s.data() + i, (int) juce::jmin ((size_t) bloco, s.size() - i), true, 5.0f, 5.0f, 5.0f, OD::classico, 5.0f, 0,
                                   exDiodo (troca ? (bl / 8) % 4 : 0));
                    for (size_t i = (size_t) (0.1 * sr) + 1; i < s.size(); ++i)
                        salto = std::max (salto, std::abs (s[i] - s[i - 1]));
                    return salto;
                };
                const float saltoUma = maiorSalto (false), saltoTroca = maiorSalto (true);
                std::printf ("      Overdrive de díodos a fundo com ruído forte: pico %.2f; maior salto a trocar de díodo %.4f (sem trocar %.4f)\n", pico, saltoTroca, saltoUma);
                // (O pico passou de ~6 para ~24 na v0.51: o Tom a 10 junta até 9 dB de agudos, e o ruído
                // branco a 4 x o volume todo tem-nos todos; o limite é para não rebentar.)
                verifica (finito && pico < 20.0f, "overdrive: os modos de díodos aguentam tudo a fundo, a trocar de tudo, sem NaN nem rebentar");
                verifica (saltoTroca < 3.0f * saltoUma, "overdrive: trocar de díodo com o som a passar não estala");
            }

            // CPU (microssegundos por bloco de 256, a guitarra sintética) e aliasing, por modo e Qualidade.
            {
                auto frase = vetorDe (sintetica::frase (sr));
                juce::String linhaCpu, linhaAlias;
                double piorCpu = 0.0;
                for (int voz : { (int) OD::suave, (int) OD::classico, (int) OD::corteDuro })
                    for (int q = 0; q < OD::numQualidades; ++q)
                    {
                        OD od;
                        od.prepare (sr, bloco);
                        auto x = frase;
                        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)   // aquece
                            od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                        x = frase;
                        const auto inicio = juce::Time::getHighResolutionTicks();
                        int blocos = 0;
                        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
                            od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                        const double us = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
                        piorCpu = juce::jmax (piorCpu, us);
                        // O valor do parâmetro que dá este fator (o 2x não tem: só se mede o CPU).
                        int valor = -1;
                        for (int v = 0; v < BactoneProcessor::odQualityNames.size(); ++v)
                            if (OD::qualidadeDoParametro (v) == q)
                                valor = v;
                        const int fator = 1 << q;
                        linhaCpu << BactoneProcessor::odVoiceNames[voz] << " " << fator << "x " << juce::String (us, 1) << "  ";
                        if (valor < 0)
                            continue;
                        double alias = -300.0;
                        for (double hz : { 3001.0, 4567.0 })
                            alias = juce::jmax (alias, aliasingDb ([=] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                              liga (p, "od_drive", 10.0f); liga (p, "od_quality", (float) valor); }, sr, hz, 0.3f, 40));
                        linhaAlias << BactoneProcessor::odVoiceNames[voz] << " " << fator << "x " << juce::String (alias, 1) << "  ";
                    }
                std::printf ("      Overdrive, CPU por bloco de 256 (us): %s\n", linhaCpu.toRawUTF8());
                std::printf ("      Overdrive, aliasing com o Drive a 10 (pior de 3001 e 4567 Hz, dB): %s\n", linhaAlias.toRawUTF8());
                // v0.40: a Máxima passou a 16x (o dobro de antes, e o quádruplo do CPU).
                verificaTempo (piorCpu < 1000.0, "overdrive: os modos de díodos gastam pouco (menos de 1000 us por bloco de 256 mesmo na Qualidade Máxima, 16x)");
            }

            // Mexer nos botões novos não estala: a mexer, nada acima dos 3 kHz que não houvesse parado.
            {
                const std::pair<const char*, float> semGate { "gate_on", 0.0f };
                const std::pair<const char*, float> liga1 { "od_on", 1.0f }, fraco { "od_drive", 0.0f }, transp { "od_voice", 2.0f };
                const Mexe mexes[] = { { "médios", "od_mid", 0, 10, { semGate, liga1, fraco, transp } },
                                       { "frequência", "od_mid_freq", 400, 2000, { semGate, liga1, fraco, transp, { "od_mid", 10 } } },
                                       { "mistura", "od_mix", 0, 100, { semGate, liga1, fraco, transp } } };
                double piorZ = -300.0;
                juce::String z;
                for (const auto& m : mexes)
                {
                    const double a = zipperDb (m, false), b2 = zipperDb (m, true);
                    z << m.nome << " " << juce::String (a, 0) << " -> " << juce::String (b2, 0) << "  ";
                    piorZ = juce::jmax (piorZ, b2 - juce::jmax (a, -100.0));
                }
                std::printf ("      Overdrive, acima de 3 kHz parado -> a mexer (dB): %s\n", z.toRawUTF8());
                verifica (piorZ < 3.0, "overdrive: mexer nos Médios, na frequência e na Mistura não estala");
            }
        }

        // Tudo junto no processador, a fundo e com a guitarra forte: som válido em todos os tipos e vozes.
        bool tudoValido = true;
        for (int k = 0; k < 20; ++k)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (const char* id : { "boost_on", "od_on", "oct_on" })
                liga (p, id, 1.0f);
            liga (p, "od_voice", (float) (k % BactoneProcessor::odVoiceNames.size()));
            liga (p, "od_diode", (float) ((k / 5) % fx::Overdrive::numDiodosParam));
            liga (p, "od_mid", k % 3 == 0 ? 10.0f : 0.0f);
            liga (p, "od_mix", k % 2 == 0 ? 50.0f : 100.0f);
            liga (p, "od_tight", k % 2 == 0 ? 100.0f : 1500.0f);
            liga (p, "oct_mode", (float) (k % 2));
            liga (p, "boost_level", 24.0f);
            liga (p, "boost_treble", k % 2 == 0 ? 0.0f : 10.0f);
            liga (p, "od_drive", 10.0f);
            liga (p, "od_bass", k % 2 == 0 ? 10.0f : 0.0f);
            p.prepareToPlay (sr, bloco);
            auto di = sintetica::frase (sr);
            di.applyGain (4.0f);
            const auto y = processaDI (p, di, bloco);
            for (int i = 0; i < y.getNumSamples(); ++i)
                tudoValido = tudoValido && std::isfinite (y.getSample (0, i)) && std::abs (y.getSample (0, i)) < 50.0f;
        }
        verifica (tudoValido, "boost, overdrive e octaver: todos os tipos, vozes e modos a fundo com a guitarra forte dão som válido");
        verifica (BactoneProcessor::boostTypeNames.size() == 9 && BactoneProcessor::odVoiceNames.size() == 16 && BactoneProcessor::odDiodeNames.size() == fx::Overdrive::numDiodosParam
                  && BactoneProcessor::odVoiceNames.size() == fx::Overdrive::numVoicesParam && BactoneProcessor::odVoice2Names.size() == fx::Overdrive::numVoices,
                  "boost e overdrive: 9 tipos (4 da v0.48), 15 vozes (as distorções e os overdrives da v0.91) mais a Captura NAM (v0.92) e 7 díodos mais «Do modo»");
    }

    {
        // Volumes iguais, com a guitarra sintética e sem modelos (o som que sai é o que entraria
        // no modelo NAM): os três canais soam igual, e ligar um pedal muda o som mas não o nível,
        // para não mexer no quanto o modelo distorce. (Os presets de fábrica tinham o mesmo volume
        // com o amp interno; com modelos NAM, o volume depende do modelo de cada canal.)
        auto volumeDe = [&] (std::function<void (BactoneProcessor&)> configura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
        };

        double canais[3];
        for (int a = 0; a < 3; ++a)
            canais[a] = volumeDe ([a] (BactoneProcessor& p) { liga (p, "amp", (float) a); });
        std::printf ("      Volume por canal: Clean %.1f, Crunch %.1f, Lead %.1f (LUFS aprox.)\n", canais[0], canais[1], canais[2]);
        const double maxCanal = *std::max_element (canais, canais + 3), minCanal = *std::min_element (canais, canais + 3);
        verifica (maxCanal - minCanal < 0.01, "volumes: sem modelos, os três canais soam igual (a guitarra direta)");

        // Ligar o fuzz (Nível 5, o valor por omissão) muda o som mas não salta de volume.
        const double comFuzz = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "fuzz_on", 1.0f); });
        std::printf ("      Fuzz: %.1f (sem pedal %.1f)\n", comFuzz, canais[0]);
        verifica (std::abs (comFuzz - canais[0]) < 1.5, "volumes: o fuzz no Nível 5 fica perto do volume sem pedal (±1,5 dB)");

        // O octaver (botões por omissão) também, nos dois modos.
        bool octaverBem = true;
        for (int m = 0; m < 2; ++m)
        {
            const double v = volumeDe ([m] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_mode", (float) m); });
            std::printf ("      Octaver modo %d: %.1f\n", m, v);
            octaverBem = octaverBem && std::abs (v - canais[0]) < 1.5;
        }
        verifica (octaverBem, "volumes: o octaver fica perto do volume sem pedal nos dois modos (±1,5 dB)");

        // O overdrive no Nível 5 não salta de volume, rode-se o Drive para onde se rodar (o Nível
        // compensa o Drive, como num pedal bem acertado).
        bool overdriveBem = true;
        juce::String overdriveTexto;
        // Os Drive 0, 2,5, 5, 7,5 e 10 são os pontos onde a compensação foi medida; os outros ficam no meio.
        for (const float drive : { 0.0f, 1.25f, 2.5f, 3.75f, 5.0f, 6.25f, 7.5f, 8.75f, 10.0f })
        {
            const double v = volumeDe ([drive] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "od_on", 1.0f); liga (p, "od_drive", drive); });
            overdriveTexto << juce::String (drive, 1) << ": " << juce::String (v, 1) << "  ";
            overdriveBem = overdriveBem && std::abs (v - canais[0]) < 1.5;
        }
        std::printf ("      Overdrive por Drive: %s(sem pedal %.1f)\n", overdriveTexto.toRawUTF8(), canais[0]);
        verifica (overdriveBem, "volumes: o overdrive no Nível 5 fica perto do volume sem pedal com qualquer Drive (±1,5 dB)");

        // O tremolo a 50% baixa um pouco o volume médio, sem saltos.
        const double comTremolo = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "trem_on", 1.0f); });
        std::printf ("      Tremolo: %.1f (sem pedal %.1f)\n", comTremolo, canais[0]);
        verifica (comTremolo < canais[0] - 0.5 && comTremolo > canais[0] - 4.0,
                  "volumes: o tremolo a 50% baixa o volume médio entre 0,5 e 4 dB");
        // As outras ondas, a 50%: perto do volume da suave (medido a 27/11/2026).
        const double triangular = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "trem_on", 1.0f); liga (p, "trem_wave", 1.0f); });
        const double quadrada = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "trem_on", 1.0f); liga (p, "trem_wave", 2.0f); });
        std::printf ("      Tremolo triangular: %.1f; quadrada: %.1f (suave %.1f)\n", triangular, quadrada, comTremolo);
        verifica (std::abs (triangular - comTremolo) < 1.0 && std::abs (quadrada - comTremolo) < 1.0,
                  "volumes: o tremolo triangular e o quadrado ficam a menos de 1 dB do suave");

        // O tremolo em si: com Profundidade 100% e 4 Hz, o volume vai de quase nada ao todo, 4 vezes
        // por segundo.
        {
            fx::Tremolo tremolo;
            tremolo.prepare (sr);
            std::vector<float> uns ((size_t) sr, 1.0f);
            tremolo.process (uns.data(), nullptr, (int) uns.size(), true, 4.0f, 1.0f);
            float minimo = 1.0f, maximo = 0.0f;
            int descidas = 0;
            for (size_t i = (size_t) (0.05 * sr); i < uns.size(); ++i)
            {
                minimo = juce::jmin (minimo, uns[i]);
                maximo = juce::jmax (maximo, uns[i]);
            }
            for (size_t i = 1; i < uns.size(); ++i)
                descidas += (uns[i - 1] >= 0.5f && uns[i] < 0.5f) ? 1 : 0;
            std::printf ("      Tremolo a 4 Hz: de %.3f a %.3f, %d descidas num segundo\n", minimo, maximo, descidas);
            verifica (minimo < 0.02f && maximo > 0.98f && descidas == 4, "tremolo: a 4 Hz e 100%, o volume vai de quase nada ao todo, 4 vezes por segundo");
        }

        // As três ondas do tremolo: todas de quase nada ao todo, 4 vezes por segundo a 4 Hz, com a
        // mesma média (trocar de onda não muda o volume médio); a quadrada passa metade do tempo em
        // cima e metade em baixo, a triangular está a meio em 1/4 do ciclo. Sem estalos: o ganho
        // nunca salta mais de 0,01 de uma amostra para a seguinte (nem a quadrada, nem a trocar de
        // onda a meio).
        {
            const char* nomes[] = { "suave", "triangular", "quadrada" };
            double medias[3] {};
            bool todasOk = true;
            for (int onda = 0; onda < 3; ++onda)
            {
                fx::Tremolo tremolo;
                tremolo.prepare (sr);
                std::vector<float> uns ((size_t) sr, 1.0f);
                tremolo.process (uns.data(), nullptr, (int) uns.size(), true, 4.0f, 1.0f, onda);
                float minimo = 1.0f, maximo = 0.0f, salto = 0.0f;
                int descidas = 0, emBaixo = 0, emCima = 0;
                double soma = 0.0;
                const size_t inicio = (size_t) (0.05 * sr);
                for (size_t i = inicio; i < uns.size(); ++i)
                {
                    minimo = juce::jmin (minimo, uns[i]);
                    maximo = juce::jmax (maximo, uns[i]);
                    salto = juce::jmax (salto, std::abs (uns[i] - uns[i - 1]));
                    emBaixo += uns[i] < 0.02f ? 1 : 0;
                    emCima += uns[i] > 0.98f ? 1 : 0;
                }
                // A média num número inteiro de ciclos (3 ciclos de 0,25 s, a partir de 0,25 s).
                for (size_t i = (size_t) (0.25 * sr); i < (size_t) sr; ++i)
                    soma += uns[i];
                medias[onda] = soma / (double) ((size_t) sr - (size_t) (0.25 * sr));
                for (size_t i = 1; i < uns.size(); ++i)
                    descidas += (uns[i - 1] >= 0.5f && uns[i] < 0.5f) ? 1 : 0;
                const double fracBaixo = emBaixo / (double) (uns.size() - inicio);
                const double fracCima = emCima / (double) (uns.size() - inicio);
                std::printf ("      Tremolo %-10s: de %.3f a %.3f, %d descidas, média %.3f, maior salto %.4f, em baixo %.0f%%, em cima %.0f%%\n",
                             nomes[onda], minimo, maximo, descidas, medias[onda], salto, 100.0 * fracBaixo, 100.0 * fracCima);
                todasOk = todasOk && minimo < 0.02f && maximo > 0.98f && descidas == 4 && salto < 0.01f;
                if (onda == 2)
                    todasOk = todasOk && fracBaixo > 0.45 && fracCima > 0.45;
            }
            verifica (todasOk, "tremolo: as três ondas vão de quase nada ao todo, 4 vezes por segundo a 4 Hz, sem saltos (a quadrada metade em cima, metade em baixo)");
            verifica (std::abs (medias[1] - medias[0]) < 0.01 && std::abs (medias[2] - medias[0]) < 0.01,
                      "tremolo: as três ondas têm o mesmo volume médio");
            verifica (std::abs (fx::Tremolo::shape (1, 0.25, 0.02) - 0.5f) < 1.0e-6f && std::abs (fx::Tremolo::shape (1, 0.5, 0.02) - 1.0f) < 1.0e-6f
                          && fx::Tremolo::shape (2, 0.25, 0.02) == 0.0f && fx::Tremolo::shape (2, 0.75, 0.02) == 1.0f
                          && std::abs (fx::Tremolo::shape (2, 0.5, 0.02) - 0.5f) < 1.0e-6f && std::abs (fx::Tremolo::shape (2, 0.0, 0.02) - 0.5f) < 1.0e-6f,
                      "tremolo: triangular a meio em 1/4 do ciclo; quadrada em baixo na 1.ª metade, em cima na 2.ª, a meio nas rampas");

            // Trocar de onda a tocar (suave -> quadrada -> triangular), a 12 Hz e 100%.
            fx::Tremolo tremolo;
            tremolo.prepare (sr);
            std::vector<float> uns ((size_t) sr, 1.0f);
            const int terco = (int) uns.size() / 3;
            tremolo.process (uns.data(), nullptr, terco + 77, true, 12.0f, 1.0f, 0);
            tremolo.process (uns.data() + terco + 77, nullptr, terco, true, 12.0f, 1.0f, 2);
            tremolo.process (uns.data() + 2 * terco + 77, nullptr, (int) uns.size() - 2 * terco - 77, true, 12.0f, 1.0f, 1);
            float salto = 0.0f;
            for (size_t i = (size_t) (0.05 * sr); i < uns.size(); ++i)
                salto = juce::jmax (salto, std::abs (uns[i] - uns[i - 1]));
            std::printf ("      Tremolo a trocar de onda a 12 Hz: maior salto %.4f\n", salto);
            verifica (salto < 0.01f, "tremolo: trocar de onda a tocar não dá saltos no volume");
        }

        // Tremolo a tempo: 1/8 a 120 BPM (metrónomo) = 4 Hz; 1/4 com Tap a 100 BPM = 1,67 Hz;
        // Livre = o botão Velocidade.
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "trem_on", 1);
            liga (p, "trem_rate", 7.0f);
            liga (p, "met_bpm", 120);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            auto passa = [&] (double segundos)
            {
                for (int pos = 0; pos < (int) (segundos * sr); pos += bloco)
                {
                    b.clear();
                    p.processBlock (b, m);
                }
            };
            passa (0.05);
            const float livre = p.getTremoloHz();
            liga (p, "trem_sync", 3);
            passa (0.05);
            const float colcheia = p.getTremoloHz();
            liga (p, "trem_sync", 1);
            p.tapTempo();
            passa (0.6);
            p.tapTempo();
            passa (0.05);
            const float seminima = p.getTremoloHz();
            std::printf ("      Tremolo a tempo: livre %.2f Hz; 1/8 a 120 BPM %.2f Hz; 1/4 com Tap a 100 BPM %.3f Hz\n", livre, colcheia, seminima);
            verifica (std::abs (livre - 7.0f) < 0.01f && std::abs (colcheia - 4.0f) < 0.01f && std::abs (seminima - 100.0f / 60.0f) < 0.05f,
                      "tremolo a tempo: Livre usa a Velocidade; a tempo segue o metrónomo e o Tap (um ciclo por figura)");
        }
        const double soDireto = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_level", 0.0f); liga (p, "oct_dry", 100.0f); });
        const double soOitava = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_level", 100.0f); liga (p, "oct_dry", 0.0f); });
        std::printf ("      Octaver só direto: %.1f; só oitava: %.1f (sem pedal %.1f)\n", soDireto, soOitava, canais[0]);
        verifica (std::abs (soDireto - canais[0]) < 0.3 && std::abs (soOitava - canais[0]) < 2.0,
                  "volumes: o octaver mantém o volume com outras misturas (só direto, só oitava)");

        // A oitava acima também: sozinha (sem direto) em cada modo, e as duas juntas (com o direto)
        // com os botões por omissão.
        bool acimaBem = true;
        juce::String acimaTexto;
        for (int m = 0; m < 2; ++m)
        {
            const double v = volumeDe ([m] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_level", 0.0f); liga (p, "oct_up_mix", 100.0f);
                                                                  liga (p, "oct_dry", 0.0f); liga (p, "oct_mode", (float) m); });
            acimaTexto << juce::String (v, 1) << "  ";
            acimaBem = acimaBem && std::abs (v - canais[0]) < 2.0;
        }
        const double duasVozes = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_up_mix", 60.0f); });
        std::printf ("      Octaver só oitava acima, por modo: %s; abaixo e acima juntas: %.1f (sem pedal %.1f)\n", acimaTexto.toRawUTF8(), duasVozes, canais[0]);
        verifica (acimaBem && std::abs (duasVozes - canais[0]) < 1.5,
                  "volumes: a oitava acima fica perto do volume sem pedal (sozinha, ±2 dB; com a de baixo, ±1,5 dB)");

        // v0.70: a oitava acima não tem botão: a 0 % não soa, acima de 0 % soa. Um estado de antes
        // fica com a percentagem que tinha se o botão estava ligado, senão com 0 %.
        {
            BactoneProcessor q;
            auto estadoDeAntes = [&q] (float botao, float nivel)
            {
                auto t = q.params.copyState().createCopy();
                t.removeChild (t.getChildWithProperty ("id", "oct_up_mix"), nullptr);
                t.getChildWithProperty ("id", "oct_up_on").setProperty ("value", botao, nullptr);
                t.getChildWithProperty ("id", "oct_up_level").setProperty ("value", nivel, nullptr);
                PresetManager::sanitise (q.params, t);
                return std::pair<float, float> ((float) (double) t.getChildWithProperty ("id", "oct_up_mix").getProperty ("value"),
                                                (float) (double) t.getChildWithProperty ("id", "oct_up_on").getProperty ("value"));
            };
            const auto desligado = estadoDeAntes (0.0f, 60.0f), ligado = estadoDeAntes (1.0f, 80.0f);
            auto novo = q.params.copyState().createCopy();
            novo.getChildWithProperty ("id", "oct_up_mix").setProperty ("value", 35.0f, nullptr);
            PresetManager::sanitise (q.params, novo);
            const bool fica = std::abs ((double) novo.getChildWithProperty ("id", "oct_up_mix").getProperty ("value") - 35.0) < 0.01;
            const double soAbaixo = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_level", 0.0f);
                                                                        liga (p, "oct_dry", 0.0f); liga (p, "oct_up_mix", 0.0f); });
            const double comAcima = volumeDe ([] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_level", 0.0f);
                                                                        liga (p, "oct_dry", 0.0f); liga (p, "oct_up_mix", 100.0f); });
            std::printf ("      Oitava acima: de antes desligada %.0f %% (botão %.0f), ligada %.0f %% (botão %.0f); só a 0 %% %.1f, a 100 %% %.1f\n",
                         (double) desligado.first, (double) desligado.second, (double) ligado.first, (double) ligado.second, soAbaixo, comAcima);
            verifica (desligado.first == 0.0f && std::abs (ligado.first - 80.0f) < 0.01f && ligado.second == 0.0f && fica && comAcima > soAbaixo + 20.0,
                      "octaver: a oitava acima soa pela percentagem (sem botão); os estados de antes ficam como soavam");
        }

        // E o wah, fechado, a meio e aberto.
        double wah[3];
        const float posicoes[] = { 20.0f, 55.0f, 90.0f };
        for (int i = 0; i < 3; ++i)
        {
            const float pos = posicoes[i];
            wah[i] = volumeDe ([pos] (BactoneProcessor& p) { liga (p, "amp", 1.0f); liga (p, "expr_mode", 2.0f); liga (p, "expr", pos); });
        }
        std::printf ("      Wah: %.1f, %.1f, %.1f (sem wah %.1f)\n", wah[0], wah[1], wah[2], canais[1]);
        verifica (std::abs (wah[1] - canais[1]) < 1.5 && std::abs (wah[0] - canais[1]) < 3.0 && std::abs (wah[2] - canais[1]) < 3.0,
                  "volumes: o wah fica perto do volume sem wah (a meio ±1,5 dB, nas pontas ±3 dB)");

        // Os presets de fábrica das versões antigas (estados variados), para o teste das outras taxas de amostragem.
        const auto pasta = pastaTeste.getChildFile ("Volumes");
        {
            BactoneProcessor p;
            p.presets.setFolder (pasta);
            p.presets.escreveFabricaAntiga();
        }

        {
            // Os presets de fábrica carregam todos, com os valores dentro dos limites de cada
            // parâmetro (nada cortado pelo sanitise), e soam todos perto uns dos outros (±2 dB da
            // mediana), sem modelos, com a guitarra sintética: trocar de preset não dá saltos.
            bool carregam = true, dentro = true;
            std::vector<std::pair<double, juce::String>> volumes;
            for (const auto& f : PresetManager::factoryList())
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                p.presets.setFolder (pasta);
                carregam = carregam && p.presets.load (f.name);
                for (const auto& v : f.values)
                {
                    auto* par = p.params.getParameter (v.id);
                    if (par == nullptr || std::abs (p.params.getRawParameterValue (v.id)->load() - v.value) > 0.001f)
                    {
                        dentro = false;
                        std::printf ("      Preset %s: %s fora dos limites ou inexistente\n", f.name, v.id);
                    }
                }
                p.prepareToPlay (sr, bloco);
                // Sem modelo, os dB do Boost passam direitos à saída; num modelo NAM viram sobretudo
                // drive. Nos presets com Boost conta o volume sem o ganho dele.
                const double boost = p.params.getRawParameterValue ("boost_on")->load() > 0.5f
                                         ? p.params.getRawParameterValue ("boost_level")->load() : 0.0;
                volumes.push_back ({ sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr) - boost, f.name });
            }
            auto ordenados = volumes;
            std::sort (ordenados.begin(), ordenados.end());
            const double mediana = ordenados[ordenados.size() / 2].first;
            double pior = 0.0;
            for (const auto& [v, nome] : volumes)
            {
                std::printf ("      Preset %-30s %6.1f (%+.1f dB da mediana)\n", nome.toRawUTF8(), v, v - mediana);
                pior = std::max (pior, std::abs (v - mediana));
            }
            verifica (carregam, "presets de fábrica: carregam todos");
            verifica (dentro, "presets de fábrica: os valores estão dentro dos limites de cada parâmetro");
            verifica (pior <= 2.0, "presets de fábrica: soam todos a ±2 dB da mediana (sem modelos, guitarra sintética)");
        }

        // Outras taxas de amostragem: a mesma guitarra (a frase de 48 kHz reamostrada) soa ao
        // mesmo volume a 44,1, 88,2 e 96 kHz, nos canais, nos pedais e nos presets de fábrica.
        // ±1 dB.
        struct Caso { juce::String nome; std::function<void (BactoneProcessor&)> configura; double tolerancia = 1.0; };
        std::vector<Caso> casos {
            { "Clean",          [] (BactoneProcessor& p) { liga (p, "amp", 0.0f); } },
            { "Crunch",         [] (BactoneProcessor& p) { liga (p, "amp", 1.0f); } },
            { "Lead",           [] (BactoneProcessor& p) { liga (p, "amp", 2.0f); } },
            { "Fuzz",           [] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "fuzz_on", 1.0f); } },
            { "Wah a meio",     [] (BactoneProcessor& p) { liga (p, "amp", 1.0f); liga (p, "expr_mode", 2.0f); liga (p, "expr", 55.0f); } },
        };
        // v0.34: os pedais novos também (o Slicer a tempo do metrónomo, igual em todas as taxas).
        for (const char* id : { "flanger_on", "awah_on", "pitch_on", "slicer_on" })
            casos.push_back ({ id, [id] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, id, 1.0f); } });
        for (int m = 0; m < 2; ++m)
            casos.push_back ({ "Octaver " + juce::String (m), [m] (BactoneProcessor& p) { liga (p, "amp", 0.0f); liga (p, "oct_on", 1.0f); liga (p, "oct_mode", (float) m); } });
        for (const auto& nome : PresetManager::factoryNames())
            casos.push_back ({ nome, [pasta, nome] (BactoneProcessor& p) { p.presets.setFolder (pasta); p.presets.load (nome); } });

        const auto frase48 = sintetica::frase (sr);
        const double taxas[] = { 44100.0, 88200.0, 96000.0 };
        double piorTaxa = 0.0;
        juce::String piorCaso;
        bool taxasBem = true;
        for (const auto& caso : casos)
        {
            BactoneProcessor ref;
            ref.setPlayConfigDetails (1, 2, sr, bloco);
            caso.configura (ref);
            ref.prepareToPlay (sr, bloco);
            const double v48 = sintetica::volumeK (processaDI (ref, frase48, bloco), 0, sr);
            juce::String linha;
            for (double taxa : taxas)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, taxa, bloco);
                caso.configura (p);
                p.prepareToPlay (taxa, bloco);
                const double v = sintetica::volumeK (processaDI (p, reamostra (frase48, sr, taxa), bloco), 0, taxa);
                linha << juce::String (v - v48, 1) << "  ";
                taxasBem = taxasBem && std::abs (v - v48) < caso.tolerancia;
                if (std::abs (v - v48) > std::abs (piorTaxa))
                {
                    piorTaxa = v - v48;
                    piorCaso = caso.nome + " a " + juce::String (taxa / 1000.0, 1) + " kHz";
                }
            }
            std::printf ("      Taxas (44,1 88,2 96 kHz, dB em relação a 48): %-22s %s\n", caso.nome.toRawUTF8(), linha.toRawUTF8());
        }
        std::printf ("      Pior diferença entre taxas: %+.1f dB (%s)\n", piorTaxa, piorCaso.toRawUTF8());
        verifica (taxasBem, "volumes: a 44,1, 88,2 e 96 kHz soa ao mesmo volume que a 48 kHz (±1 dB)");
    }

    {
        // As teclas do Octaver por MIDI aprendido: a nota liga e largá-la volta ao que estava (v0.50:
        // o Trinco saiu). O corte segura também por CC (um botão que manda 127 ao carregar e 0 ao largar).
        const auto ficheiro = pastaTeste.getChildFile ("MIDI teclas do octaver.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setMidiLearnFile (ficheiro);
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto envia = [&] (const juce::MidiMessage& m)
        {
            juce::AudioBuffer<float> b (2, bloco);
            b.clear();
            juce::MidiBuffer midi;
            midi.addEvent (m, 0);
            p.processBlock (b, midi);
        };
        auto notaOn = [&] (int n) { envia (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100)); };
        auto notaOff = [&] (int n) { envia (juce::MidiMessage::noteOff (1, n)); };
        auto cc = [&] (int n, int v) { envia (juce::MidiMessage::controllerEvent (1, n, v)); };

        p.startMidiLearn ("oct_up_on");
        notaOn (60);
        notaOff (60);
        const bool aprendeu = p.describeMidiFor ("oct_up_on") == juce::StringArray ("Nota 60") && valor ("oct_up_on") < 0.5f;
        notaOn (60);
        const bool segura = valor ("oct_up_on") > 0.5f;
        notaOff (60);
        const bool largou = valor ("oct_up_on") < 0.5f;

        p.startMidiLearn ("oct_cut_on");
        cc (20, 0);
        cc (20, 127);
        const bool corteSegura = valor ("oct_cut_on") > 0.5f;
        cc (20, 0);
        const bool corteLargou = valor ("oct_cut_on") < 0.5f;
        verifica (aprendeu && segura && largou && corteSegura && corteLargou,
                  "MIDI: as teclas do Octaver aprendidas seguram (nota ou CC)");
    }

    {
        // (v0.59, «o MIDI learn não faz nada») A faixa do MIDI learn no Palco: diz o que está a aprender,
        // avisa quando não há controlador ligado, diz o que ficou aprendido e tocar nela cancela.
        const auto ficheiro = pastaTeste.getChildFile ("MIDI aprendido (faixa).xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setMidiLearnFile (ficheiro);
        lingua::fixa (lingua::Lingua::pt);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto& faixa = stage->getFaixaMidi();
        auto envia = [&] (const juce::MidiMessage& m)
        {
            juce::AudioBuffer<float> b (2, bloco);
            b.clear();
            juce::MidiBuffer midi;
            midi.addEvent (m, 0);
            p.processBlock (b, midi);
        };
        const bool escondidaAntes = ! faixa.isVisible();
        p.startMidiLearn ("delay_mix");
        stage->refresh ({}, p.getMidiLearnTarget(), {}, {});
        const auto aAprender = faixa.getButtonText();
        const bool mostra = faixa.isVisible() && aAprender.contains ("MIDI learn");
        stage->entradasMidi = [] { return 0; };
        stage->refresh ({}, p.getMidiLearnTarget(), {}, {});
        const bool semControlador = faixa.getButtonText().contains ("USB");
        stage->entradasMidi = [] { return 1; };
        envia (juce::MidiMessage::controllerEvent (1, 21, 64));
        stage->refresh ({}, p.getMidiLearnTarget(), {}, {});
        const auto aprendido = faixa.getButtonText();
        const bool diz = faixa.isVisible() && aprendido.contains ("CC 21");
        p.startMidiLearn ("gain");
        stage->refresh ({}, p.getMidiLearnTarget(), {}, {});
        faixa.onClick();
        const bool cancelou = p.getMidiLearnTarget().isEmpty() && ! faixa.isVisible();
        std::printf ("      Faixa do MIDI learn: «%s» -> «%s»\n", aAprender.toRawUTF8(), aprendido.toRawUTF8());
        verifica (escondidaAntes && mostra && semControlador && diz && cancelou,
                  "MIDI learn: a faixa do Palco diz o que aprende, avisa sem controlador, diz o que aprendeu e tocar nela cancela");
        stage->entradasMidi = nullptr;
        editor.reset();
        p.forgetAllMidi();
        ficheiro.deleteFile();
    }

    {
        // MIDI learn
        const auto ficheiro = pastaTeste.getChildFile ("MIDI aprendido.xml");
        pastaTeste.createDirectory();
        ficheiro.deleteFile();

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setMidiLearnFile (ficheiro);
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto envia = [&] (const juce::MidiMessage& m)
        {
            juce::AudioBuffer<float> b (2, bloco);
            b.clear();
            juce::MidiBuffer midi;
            midi.addEvent (m, 0);
            p.processBlock (b, midi);
        };
        auto cc = [&] (int n, int v) { envia (juce::MidiMessage::controllerEvent (1, n, v)); };
        auto nota = [&] (int n) { envia (juce::MidiMessage::noteOn (10, n, (juce::uint8) 100)); };

        // v0.80: começa só com os CC e pads de origem (o mapa que antes era fixo).
        verifica (p.describeMidiFor ("gain") == juce::StringArray ("CC 74") && p.describeMidiFor ("chorus_on").isEmpty(),
                  "MIDI learn: começa só com os de origem");

        p.startMidiLearn ("gain");
        const float gainAntes = valor ("gain");
        cc (30, 64);
        const bool aprendeu = p.getMidiLearnTarget().isEmpty() && p.describeMidiFor ("gain") == juce::StringArray ("CC 30");
        verifica (aprendeu && valor ("gain") == gainAntes, "MIDI learn: o primeiro CC fica ligado ao Gain (sem mexer no valor)");
        cc (30, 127);
        const float gainMax = valor ("gain");
        cc (30, 0);
        verifica (std::abs (gainMax - 10.0f) < 0.01f && valor ("gain") < 0.01f, "MIDI learn: o CC aprendido varre o Gain de 0 a 10");

        p.startMidiLearn ("delay_mix");
        cc (74, 10);   // o CC 74 é o Gain no mapa fixo
        const float gainFixo = valor ("gain");
        cc (74, 127);
        verifica (std::abs (valor ("delay_mix") - 100.0f) < 0.1f && valor ("gain") == gainFixo,
                  "MIDI learn: um CC aprendido sobrepõe-se ao mapa fixo");

        p.startMidiLearn ("reverb_size");
        const bool boostAntes = valor ("boost_on") > 0.5f;
        nota (36);   // uma nota não serve para um botão rotativo: o pad 1 continua a ser o Boost
        verifica (p.getMidiLearnTarget() == "reverb_size" && (valor ("boost_on") > 0.5f) != boostAntes,
                  "MIDI learn: uma nota não liga a um botão rotativo (e o pad faz o que fazia)");
        p.cancelMidiLearn();
        verifica (p.getMidiLearnTarget().isEmpty(), "MIDI learn: cancelar deixa de estar à escuta");

        p.startMidiLearn ("amp");
        nota (50);
        const float amp0 = valor ("amp");
        nota (50);
        const float amp1 = valor ("amp");
        nota (50); nota (50);
        verifica (amp1 == amp0 + 1.0f && valor ("amp") == 0.0f, "MIDI learn: uma nota aprendida numa lista passa à opção seguinte (e dá a volta)");

        // Interruptor por CC: botões momentâneos (127 / 0) e botões que mandam sempre 127.
        p.startMidiLearn ("chorus_on");
        cc (31, 127);
        const bool depoisDeAprender = valor ("chorus_on") > 0.5f;
        cc (31, 0);
        cc (31, 127);
        const bool ligado = valor ("chorus_on") > 0.5f;
        cc (31, 0);
        cc (31, 127);
        const bool desligado = valor ("chorus_on") < 0.5f;
        cc (31, 127);
        const bool outraVez = valor ("chorus_on") > 0.5f;
        verifica (! depoisDeAprender && ligado && desligado && outraVez,
                  "MIDI learn: num interruptor, cada carregadela alterna (momentâneo ou valor fixo)");

        p.startMidiLearn ("fuzz_drive");
        cc (30, 50);   // o CC 30 era do Gain: passa para o Fuzz Drive
        verifica (p.describeMidiFor ("gain").isEmpty() && p.describeMidiFor ("fuzz_drive") == juce::StringArray ("CC 30"),
                  "MIDI learn: reaprender um CC tira-o do controlo antigo");
        p.startMidiLearn ("fuzz_drive");
        cc (40, 50);
        verifica (p.describeMidiFor ("fuzz_drive") == juce::StringArray ("CC 40"), "MIDI learn: cada controlo fica com um só CC");

        verifica (p.saveMidiLearn() && ficheiro.existsAsFile(), "MIDI learn: grava o ficheiro");
        {
            BactoneProcessor q;
            q.setMidiLearnFile (ficheiro);
            verifica (q.describeMidiFor ("fuzz_drive") == juce::StringArray ("CC 40")
                      && q.describeMidiFor ("amp") == juce::StringArray ("Nota 50"),
                      "MIDI learn: outro arranque lê o que foi aprendido");
        }
        p.forgetMidiFor ("fuzz_drive");
        verifica (p.describeMidiFor ("fuzz_drive").isEmpty() && p.hasLearnedMidi(), "MIDI learn: esquecer um controlo deixa os outros");
        p.forgetAllMidi();
        verifica (! p.hasLearnedMidi(), "MIDI learn: esquecer tudo");

        ficheiro.replaceWithText ("<MidiAprendido><cc numero=\"300\" param=\"gain\"/><cc numero=\"5\" param=\"nao_existe\"/>"
                                  "<nota numero=\"-1\" param=\"amp\"/><cc numero=\"7\" param=\"master\"/></MidiAprendido>");
        p.setMidiLearnFile (ficheiro);
        verifica (p.describeMidiFor ("master") == juce::StringArray ("CC 7") && p.describeMidiFor ("gain") == juce::StringArray ("CC 74"),
                  "MIDI learn: um ficheiro com números ou parâmetros inválidos só perde esses (e, sendo de antes da v0.80, junta os de origem)");
        ficheiro.replaceWithText ("isto não é XML <<<");
        p.setMidiLearnFile (ficheiro);
        verifica (p.describeMidiFor ("gain") == juce::StringArray ("CC 74") && p.describeMidiFor ("master").isEmpty(),
                  "MIDI learn: um ficheiro estragado não rebenta (fica só com os de origem)");
    }

    // --- Robustez ---

    auto saidaValida = [] (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const auto m = mede (b, ch);
            if (! m.finito || m.pico > 1.0f)
                return false;
        }
        return true;
    };

    {
        // Estados estragados: lixo, XML com valores absurdos, caminhos que não existem.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::Random rng (99);
        for (int k = 0; k < 200; ++k)
        {
            juce::MemoryBlock lixo ((size_t) rng.nextInt (2000));
            for (size_t i = 0; i < lixo.getSize(); ++i)
                lixo[i] = (char) rng.nextInt (256);
            p.setStateInformation (lixo.getData(), (int) lixo.getSize());
        }

        juce::String xml ("<Bactone irPath=\"C:\\nao\\existe.wav\" nam0=\"C:\\Windows\" nam1=\"\" "
                          "knobs0=\"a b c\" knobs1=\"nan nan nan nan nan nan nan\" knobs2=\"1e30 -1e30 1 2 3 4 5\">");
        const char* absurdos[] = { "nan", "inf", "-inf", "1e30", "-1e30", "abc", "" };
        int k = 0;
        for (auto* param : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                xml << "<PARAM id=\"" << r->getParameterID() << "\" value=\"" << absurdos[k++ % 7] << "\"/>";
        xml << "</Bactone>";
        if (auto e = juce::parseXML (xml))
        {
            juce::MemoryBlock estado;
            juce::AudioProcessor::copyXmlToBinary (*e, estado);
            p.setStateInformation (estado.getData(), (int) estado.getSize());
        }
        bool parametrosFinitos = true;
        auto confirma = [&] (const char* quando)
        {
            for (auto* param : p.getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    const float real = p.params.getRawParameterValue (r->getParameterID())->load();
                    if (! std::isfinite (param->getValue()) || ! std::isfinite (real))
                    {
                        std::printf ("      %s: %s ficou %f\n", quando, r->getParameterID().toRawUTF8(), real);
                        parametrosFinitos = false;
                    }
                }
        };
        confirma ("depois do estado");
        // Trocar de canal com botões estragados guardados.
        liga (p, "amp", 1.0f);
        p.syncChannelKnobs();
        liga (p, "amp", 2.0f);
        p.syncChannelKnobs();
        confirma ("depois de trocar de canal");
        const auto saida = processaFrase (p, sr, bloco);
        verifica (parametrosFinitos, "robustez: estados com lixo ou valores absurdos dão parâmetros válidos");
        verifica (saidaValida (saida), "robustez: depois de estados estragados, a saída continua válida");
    }

    {
        // Blocos maiores do que o anunciado: o resultado é igual ao de blocos normais.
        juce::AudioBuffer<float> ref, grande;
        for (int caso = 0; caso < 2; ++caso)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (auto id : { "fuzz_on", "oct_on", "chorus_on", "delay_on", "reverb_on", "comp_on" })
                liga (p, id, 1.0f);
            p.prepareToPlay (sr, bloco);
            (caso == 0 ? ref : grande) = processaFrase (p, sr, caso == 0 ? bloco : 4096);
        }
        float diferenca = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < ref.getNumSamples(); ++i)
                diferenca = juce::jmax (diferenca, std::abs (ref.getSample (ch, i) - grande.getSample (ch, i)));
        std::printf ("      Blocos de 4096 com prepareToPlay de 256: diferença máxima %.2e\n", diferenca);
        verifica (diferenca < 1.0e-5f, "robustez: blocos maiores do que o anunciado dão o mesmo som");

        // Blocos de tamanho variável (1 a 700 amostras), com o arpejador a mandar MIDI.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, 512);
        liga (p, "arp_on", 1.0f);
        liga (p, "delay_on", 1.0f);
        p.prepareToPlay (sr, 512);
        const auto di = sintetica::frase (sr);
        juce::Random rng (7);
        juce::AudioBuffer<float> buf (2, 700);
        bool valida = true, midiNoSitio = true;
        for (int pos = 0; pos < di.getNumSamples();)
        {
            const int n = juce::jmin (1 + rng.nextInt (700), di.getNumSamples() - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            buf.copyFrom (0, 0, di, 0, pos, n);
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            valida = valida && saidaValida (buf);
            for (const auto meta : midi)
                midiNoSitio = midiNoSitio && meta.samplePosition >= 0 && meta.samplePosition < n;
            pos += n;
        }
        verifica (valida && midiNoSitio, "robustez: blocos de 1 a 700 amostras dão som válido e MIDI dentro do bloco");
    }

    {
        // Outras taxas de amostragem e blocos pequenos.
        bool todas = true;
        for (double taxa : { 44100.0, 88200.0, 96000.0, 192000.0 })
            for (int b : { 16, 64, 1024 })
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, taxa, b);
                liga (p, "amp", 2.0f);
                liga (p, "fuzz_on", 1.0f);
                liga (p, "reverb_on", 1.0f);
                p.prepareToPlay (taxa, b);
                const auto saida = processaFrase (p, taxa, b);
                const bool ok = saidaValida (saida) && mede (saida, 0).rms > 0.001;
                if (! ok)
                    std::printf ("      Falhou a %.0f Hz com blocos de %d\n", taxa, b);
                todas = todas && ok;
            }
        verifica (todas, "robustez: 44,1 a 192 kHz, blocos de 16 a 1024: som válido");
    }

    {
        // Automação maluca: todos os parâmetros mudam ao acaso em cada bloco, durante a frase.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto di = sintetica::frase (sr);
        juce::Random rng (2024);
        juce::AudioBuffer<float> buf (2, bloco);
        bool valida = true;
        for (int volta = 0; volta < 2; ++volta)
            for (int pos = 0; pos + bloco <= di.getNumSamples(); pos += bloco)
            {
                for (auto* param : p.getParameters())
                    if (rng.nextInt (4) == 0 && param != p.params.getParameter ("tuner_on"))
                        param->setValueNotifyingHost (rng.nextFloat());
                buf.clear();
                buf.copyFrom (0, 0, di, 0, pos, bloco);
                juce::MidiBuffer midi;
                if (rng.nextInt (8) == 0)
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextInt (128), rng.nextInt (128)), 0);
                if (rng.nextInt (8) == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (10, 36 + rng.nextInt (8), (juce::uint8) 100), 0);
                p.processBlock (buf, midi);
                if (valida && ! saidaValida (buf))
                {
                    const auto m0 = mede (buf, 0);
                    std::printf ("      Automação: saída inválida no bloco %d (pico %f, finito %d). Parâmetros:\n",
                                 pos / bloco, m0.pico, (int) m0.finito);
                    for (auto* param : p.getParameters())
                        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                            std::printf ("        %s = %.3f\n", r->getParameterID().toRawUTF8(),
                                         p.params.getRawParameterValue (r->getParameterID())->load());
                    valida = false;
                }
            }
        p.syncChannelKnobs();
        verifica (valida, "robustez: automação ao acaso de todos os parâmetros e MIDI: saída sempre válida");
    }

    {
        // Entrada com NaN e infinitos (driver com problemas): o som recupera logo.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (auto id : { "fuzz_on", "delay_on", "reverb_on", "comp_on", "chorus_on" })
            liga (p, id, 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> buf (2, bloco);
        buf.clear();
        buf.setSample (0, 10, std::numeric_limits<float>::quiet_NaN());
        buf.setSample (0, 20, std::numeric_limits<float>::infinity());
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        const bool primeiro = saidaValida (buf);
        const auto depois = processaFrase (p, sr, bloco);
        verifica (primeiro && saidaValida (depois) && mede (depois, 0).rms > 0.001, "robustez: NaN e infinitos à entrada não estragam o som");
    }

    // --- v0.25: ficheiros estragados ---

    // Um WaveNet clássico pequeno (a configuração do exemplo do NAM, MIT) e um LSTM, com os pesos
    // que se quiser: para os ficheiros com pesos a menos e a mais.
    auto modeloJson = [] (const juce::String& arquitetura, int pesos, const juce::String& extra = {})
    {
        const juce::String config = arquitetura == "LSTM"
            ? juce::String ("{\"input_size\": 1, \"hidden_size\": 3, \"num_layers\": 1}")
            : juce::String ("{\"layers\": [{\"input_size\": 1, \"condition_size\": 1, \"head_size\": 2, \"channels\": 3, \"kernel_size\": 3, "
                            "\"dilations\": [1, 2], \"activation\": \"Tanh\", \"gated\": false, \"head_bias\": false}, "
                            "{\"input_size\": 3, \"condition_size\": 1, \"head_size\": 1, \"channels\": 2, \"kernel_size\": 3, "
                            "\"dilations\": [8], \"activation\": \"Tanh\", \"gated\": false, \"head_bias\": true}], "
                            "\"head\": null, \"head_scale\": 0.02}");
        juce::String w;
        juce::Random rng (5);
        for (int i = 0; i < pesos; ++i)
            w << (i > 0 ? ", " : "") << juce::String (rng.nextFloat() * 0.4f - 0.2f, 5);
        return "{\"version\": \"0.5.4\", \"architecture\": \"" + arquitetura + "\", \"sample_rate\": 48000, "
               "\"metadata\": {\"name\": \"Teste\", \"gear_type\": \"amp\"}, \"config\": " + config + ", \"weights\": [" + w + "]" + extra + "}";
    };
    const auto pastaEstragados = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste estragados");
    pastaEstragados.deleteRecursively();
    pastaEstragados.createDirectory();

    {
        // Modelos NAM estragados: não rebentam, dizem porquê, e o canal continua a dar som.
        struct Caso { const char* nome; juce::String texto; };
        const auto bom = modeloJson ("WaveNet", 131);
        std::vector<Caso> casos {
            { "vazio", "" },
            { "espacos", "   \n\t  " },
            { "lixo", juce::String::fromUTF8 ("\x01\x02\xff\xfe lixo binário \x7f") },
            { "json-invalido", "{\"architecture\": \"WaveNet\", \"weights\": [1, 2," },
            { "cortado", bom.substring (0, bom.length() * 6 / 10) },
            { "nao-objeto", "[1, 2, 3]" },
            { "sem-pesos", "{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}}" },
            { "pesos-texto", "{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}, \"weights\": [\"a\", 1]}" },
            { "pesos-infinitos", "{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}, \"weights\": [1e999, 0]}" },
            { "pesos-enormes", "{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}, \"weights\": [1e35, 0]}" },
            { "wavenet-pesos-a-menos", modeloJson ("WaveNet", 120) },
            { "wavenet-pesos-a-mais", modeloJson ("WaveNet", 140) },
            { "wavenet-sem-pesos", modeloJson ("WaveNet", 0) },
            { "lstm-pesos-a-menos", modeloJson ("LSTM", 60) },
            { "lstm-pesos-a-mais", modeloJson ("LSTM", 80) },
            { "arquitetura-desconhecida", "{\"version\": \"0.5.4\", \"architecture\": \"Banana\", \"config\": {}, \"weights\": [1]}" },
            { "versao-numero", "{\"version\": 5, \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}, \"weights\": [1, 0]}" },
            { "config-texto", "{\"version\": \"0.5.4\", \"architecture\": \"WaveNet\", \"config\": \"abc\", \"weights\": [1]}" },
            { "dilatacao-enorme", modeloJson ("WaveNet", 131).replace ("[1, 2]", "[1, 200000000]") },
            { "canais-enormes", modeloJson ("WaveNet", 131).replace ("\"channels\": 3", "\"channels\": 1000000") },
            { "nucleo-negativo", modeloJson ("WaveNet", 131).replace ("\"kernel_size\": 3", "\"kernel_size\": -3") },
            { "taxa-absurda", modeloJson ("WaveNet", 131).replace ("\"sample_rate\": 48000", "\"sample_rate\": -5") },
        };
        bool nenhumCarregou = true, todosDizem = true, bibliotecaAguenta = true;
        for (const auto& c : casos)
        {
            const auto f = pastaEstragados.getChildFile (juce::String (c.nome) + ".nam");
            f.replaceWithText (c.texto);
            juce::String erro;
            auto m = NamModel::load (f, sr, bloco, erro);
            if (m != nullptr)
            {
                std::printf ("      Modelo estragado carregou: %s\n", c.nome);
                nenhumCarregou = false;
            }
            else if (erro.isEmpty())
                todosDizem = false;
            biblioteca::Modelo info;
            juce::String erroB;
            biblioteca::leNam (f, info, erroB);   // só não pode rebentar
            if (biblioteca::importa (f, pastaEstragados.getChildFile ("importados"), erroB) != juce::File())
                bibliotecaAguenta = false;
        }
        // Enorme (um ficheiro de 201 MB, esparso): recusa sem o ler todo.
        const auto enorme = pastaEstragados.getChildFile ("enorme.nam");
        {
            juce::FileOutputStream s (enorme);
            s.write ("{\"version\": \"0.5.4\", ", 21);
        }
        std::filesystem::resize_file (std::filesystem::path (enorme.getFullPathName().toWideCharPointer()), 201u * 1024u * 1024u);
        {
            juce::String erro;
            const auto inicio = juce::Time::getMillisecondCounterHiRes();
            const bool recusou = NamModel::load (enorme, sr, bloco, erro) == nullptr && erro.isNotEmpty();
            const double ms = juce::Time::getMillisecondCounterHiRes() - inicio;
            std::printf ("      Modelo de 201 MB: recusado em %.0f ms (%s)\n", ms, erro.toRawUTF8());
            nenhumCarregou = nenhumCarregou && recusou;
        }
        enorme.deleteFile();

        // Os bons (WaveNet e LSTM com os pesos certos) continuam a carregar.
        const auto wavenet = pastaEstragados.getChildFile ("bom-wavenet.nam"), lstm = pastaEstragados.getChildFile ("bom-lstm.nam");
        wavenet.replaceWithText (bom);
        lstm.replaceWithText (modeloJson ("LSTM", 70));
        juce::String erroW, erroL;
        const bool bonsCarregam = NamModel::load (wavenet, sr, bloco, erroW) != nullptr && NamModel::load (lstm, sr, bloco, erroL) != nullptr;
        if (! bonsCarregam)
            std::printf ("      Os bons não carregaram: %s | %s\n", erroW.toRawUTF8(), erroL.toRawUTF8());

        // Pelo processador: um estragado não tira o modelo que lá estava, e o som continua.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadNamModel (0, wavenet, erro);
        bool processadorAguenta = true;
        for (const auto& c : casos)
            processadorAguenta = processadorAguenta && ! p.loadNamModel (0, pastaEstragados.getChildFile (juce::String (c.nome) + ".nam"), erro);
        const auto saida = processaFrase (p, sr, bloco);
        processadorAguenta = processadorAguenta && p.getNamModelFile (0) == wavenet && saidaValida (saida) && mede (saida, 0).rms > 0.001;

        verifica (nenhumCarregou && todosDizem, "robustez: modelos NAM estragados (vazio, cortado, pesos a menos/a mais, NaN, arquitetura absurda, enorme) são recusados com a razão");
        verifica (bonsCarregam, "robustez: os modelos bons (WaveNet e LSTM) continuam a carregar depois das verificações novas");
        verifica (bibliotecaAguenta, "robustez: a biblioteca lê os modelos estragados sem rebentar e não os importa");
        verifica (processadorAguenta, "robustez: um modelo estragado não tira o que estava no canal, e o som continua");
    }

    {
        // Um modelo que dá infinitos (pesos grandes mas válidos, a entrada amplifica-os): a saída
        // fica finita (silêncio nesse canal), e o delay e o reverb não ficam com NaN para sempre.
        const auto forte = pastaEstragados.getChildFile ("forte.nam");
        forte.replaceWithText ("{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"config\": {\"receptive_field\": 2, \"bias\": false}, "
                               "\"weights\": [1e29, 1e29]}");
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "delay_on", 1.0f);
        liga (p, "reverb_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        const bool carregou = p.loadNamModel (0, forte, erro);
        const auto saida = processaFrase (p, sr, bloco);
        // Volta um modelo normal: o som regressa.
        poeModeloNeutro (p, 0);
        const auto depois = processaFrase (p, sr, bloco);
        std::printf ("      Modelo com pesos de 1e29: carregou %d, rms a seguir %.4f\n", (int) carregou, mede (depois, 0).rms);
        verifica (saidaValida (saida) && saidaValida (depois) && mede (depois, 0).rms > 0.001,
                  "robustez: um modelo que dá infinitos não deixa NaN à saída, e o som volta com outro modelo");
    }

    {
        // IR estragadas: WAV cortado, sem amostras, taxas absurdas, muitos canais, muito longa,
        // NaN dentro, só zeros. Não rebentam; as que se leem bem carregam; o som fica válido.
        auto wavCru = [] (const juce::File& f, uint32_t taxa, int canais, int bits, int formato, int amostras,
                          std::function<float (int)> valor, int cortarEm = -1)
        {
            juce::MemoryOutputStream m;
            const int bytes = bits / 8;
            const uint32_t dados = (uint32_t) (amostras * canais * bytes);
            m.write ("RIFF", 4); m.writeInt ((int) (36 + dados)); m.write ("WAVE", 4);
            m.write ("fmt ", 4); m.writeInt (16); m.writeShort ((short) formato); m.writeShort ((short) canais);
            m.writeInt ((int) taxa); m.writeInt ((int) (taxa * (uint32_t) (canais * bytes))); m.writeShort ((short) (canais * bytes));
            m.writeShort ((short) bits);
            m.write ("data", 4); m.writeInt ((int) dados);
            for (int i = 0; i < amostras; ++i)
                for (int c = 0; c < canais; ++c)
                {
                    const float v = valor (i);
                    if (formato == 3)
                        m.writeFloat (v);
                    else
                        m.writeShort ((short) juce::jlimit (-32768, 32767, (int) (v * 32767.0f)));
                }
            juce::MemoryBlock b (m.getData(), cortarEm >= 0 ? juce::jmin ((size_t) cortarEm, m.getDataSize()) : m.getDataSize());
            f.replaceWithData (b.getData(), b.getSize());
            return f;
        };
        auto impulso = [] (int i) { return i == 0 ? 0.8f : (float) (0.3 * std::exp (-i / 200.0) * std::sin (i * 0.3)); };
        struct Caso { const char* nome; juce::File f; bool deveCarregar; };
        const auto d = pastaEstragados;
        std::vector<Caso> casos {
            { "cortado no cabeçalho", wavCru (d.getChildFile ("ir-cortada-cab.wav"), 48000, 1, 16, 1, 2000, impulso, 30), false },
            { "cortado nos dados", wavCru (d.getChildFile ("ir-cortada.wav"), 48000, 1, 16, 1, 2000, impulso, 44 + 1000), true },
            { "sem amostras", wavCru (d.getChildFile ("ir-vazia.wav"), 48000, 1, 16, 1, 0, impulso), false },
            { "taxa 1 Hz", wavCru (d.getChildFile ("ir-1hz.wav"), 1, 1, 16, 1, 2000, impulso), false },
            { "taxa 0", wavCru (d.getChildFile ("ir-0hz.wav"), 0, 1, 16, 1, 2000, impulso), false },
            { "taxa 4 GHz", wavCru (d.getChildFile ("ir-4ghz.wav"), 4000000000u, 1, 16, 1, 2000, impulso), false },
            { "8 kHz", wavCru (d.getChildFile ("ir-8k.wav"), 8000, 1, 16, 1, 400, impulso), true },
            { "192 kHz", wavCru (d.getChildFile ("ir-192k.wav"), 192000, 1, 16, 1, 8000, impulso), true },
            { "64 canais", wavCru (d.getChildFile ("ir-64c.wav"), 48000, 64, 16, 1, 1000, impulso), true },
            { "60 s", wavCru (d.getChildFile ("ir-longa.wav"), 48000, 1, 16, 1, 48000 * 60, impulso), true },
            { "NaN e infinitos", wavCru (d.getChildFile ("ir-nan.wav"), 48000, 1, 32, 3, 2000, [&] (int i)
                { return i % 7 == 3 ? std::numeric_limits<float>::quiet_NaN() : i % 11 == 5 ? std::numeric_limits<float>::infinity() : impulso (i); }), true },
            { "só NaN", wavCru (d.getChildFile ("ir-so-nan.wav"), 48000, 1, 32, 3, 500, [] (int) { return std::numeric_limits<float>::quiet_NaN(); }), false },
            { "só zeros", wavCru (d.getChildFile ("ir-zeros.wav"), 48000, 1, 16, 1, 2000, [] (int) { return 0.0f; }), false },
        };
        const auto lixo = d.getChildFile ("ir-lixo.wav");
        lixo.replaceWithText ("RIFF isto não é um wav");
        casos.push_back ({ "lixo", lixo, false });

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        poeModeloNeutro (p, 0);
        bool comoEsperado = true, somValido = true;
        for (const auto& c : casos)
        {
            const bool carregou = p.loadImpulseResponse (0, c.f);
            if (carregou != c.deveCarregar)
            {
                std::printf ("      IR \"%s\": %s\n", c.nome, carregou ? "carregou (não devia)" : "não carregou (devia)");
                comoEsperado = false;
            }
            juce::String erro;
            biblioteca::importa (c.f, d.getChildFile ("importadas"), erro);   // só não pode rebentar
            const auto saida = processaFrase (p, sr, bloco);
            if (! saidaValida (saida) || mede (saida, 0).rms < 0.001)
            {
                std::printf ("      IR \"%s\": saída inválida ou sem som\n", c.nome);
                somValido = false;
            }
        }
        verifica (comoEsperado, "robustez: IR estragadas (cortadas, vazias, taxas absurdas, só NaN, só zeros, lixo) são recusadas; as estranhas mas boas carregam");
        verifica (somValido, "robustez: com cada IR estragada ou estranha, o som continua válido");
    }

    {
        // Presets estragados: XML inválido, outra etiqueta, valores fora dos limites, ids
        // desconhecidos, caminhos que não existem. Não rebentam e os parâmetros ficam válidos.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto pastaP = pastaEstragados.getChildFile ("Presets");
        pastaP.createDirectory();
        p.presets.setFolder (pastaP);
        const auto etiqueta = p.params.state.getType().toString();
        juce::String foraDosLimites ("<" + etiqueta + " nam0=\"/nao/existe.nam\" irPath0=\"\\\\\\\\servidor\\\\nada.wav\" knobs0=\"1e40 -1e40 nan\">");
        const char* absurdos[] = { "1e30", "-1e30", "nan", "inf", "abc", "", "5e-320" };
        int k = 0;
        for (auto* param : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                foraDosLimites << "<PARAM id=\"" << r->getParameterID() << "\" value=\"" << absurdos[k++ % 7] << "\"/>";
        foraDosLimites << "<PARAM id=\"nao_existe\" value=\"3\"/><PARAM value=\"1\"/><COISA/></" << etiqueta << ">";
        struct Caso { const char* nome; juce::String texto; };
        const Caso casos[] = {
            { "vazio", "" },
            { "xml-invalido", "<" + etiqueta + "><PARAM id=\"gain\" value=\"3\"" },
            { "outra-etiqueta", "<Banana><PARAM id=\"gain\" value=\"3\"/></Banana>" },
            { "fora-dos-limites", foraDosLimites },
            { "binario", juce::String::fromUTF8 ("\xef\xbb\xbf\x00\x01\x02") },
        };
        bool valido = true;
        for (const auto& c : casos)
        {
            pastaP.getChildFile (juce::String (c.nome) + ".bactone").replaceWithText (c.texto);
            p.presets.load (c.nome);
            for (auto* param : p.getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    const float real = p.params.getRawParameterValue (r->getParameterID())->load();
                    const auto gama = r->getNormalisableRange();
                    if (! std::isfinite (real) || real < gama.start - 1.0e-3f || real > gama.end + 1.0e-3f)
                    {
                        std::printf ("      Preset \"%s\": %s ficou %f\n", c.nome, r->getParameterID().toRawUTF8(), real);
                        valido = false;
                    }
                }
            const auto saida = processaFrase (p, sr, bloco);
            valido = valido && saidaValida (saida);
        }
        verifica (valido, "robustez: presets estragados (XML inválido, outra etiqueta, valores absurdos, ids desconhecidos) não estragam os parâmetros nem o som");
    }

    {
        // Palco.json estragado: o Palco abre com uma disposição válida (só mosaicos conhecidos,
        // tamanhos finitos dentro dos limites).
        const char* textos[] = {
            "", "[", "null", "42", "\"texto\"", "{\"filas\": 3}", "{\"filas\": [3, \"a\", null]}",
            "{\"filas\": [{\"zona\": \"amp\", \"altura\": 1e999, \"mosaicos\": [{\"id\": \"AMP\", \"largura\": -5}, {\"id\": \"AMP\"}, {\"id\": \"BANANA\"}]}]}",
            "{\"filas\": [{\"zona\": 7, \"altura\": \"x\", \"mosaicos\": [{\"id\": 3, \"largura\": \"abc\", \"cor\": \"#zzzzzz\"}]}], \"estilo\": \"nao\", \"versao\": \"x\"}",
            "{\"filas\": [{\"mosaicos\": [{\"id\": \"DELAY\", \"largura\": 1e30}]}], \"escondidos\": [1, null, \"AMP\", \"AMP\"]}",
        };
        bool valida = true;
        int n = 0;
        for (const auto* t : textos)
        {
            const auto f = pastaEstragados.getChildFile ("Palco" + juce::String (n++) + ".json");
            f.replaceWithText (t);
            const auto d = disposicao::Disposicao::le (f);
            const bool ok = disposicao::ambienteExiste (d.ambiente);
            if (! ok)
            {
                std::printf ("      Palco.json estragado n.º %d deu uma disposição inválida\n", n - 1);
                valida = false;
            }
        }
        // E a janela abre com o ficheiro estragado.
        BactoneProcessor p;
        auto editor = abreEditor (p);
        if (auto* e = dynamic_cast<BactoneEditor*> (editor.get()))
        {
            const auto f = pastaJanela().getChildFile ("Palco.json");
            f.replaceWithText (textos[7]);
            e->getStageView()->setLayoutFile (f);
            editor->setSize (1200, 800);
            juce::Image img (juce::Image::ARGB, 1200, 800, true);
            juce::Graphics g (img);
            editor->paintEntireComponent (g, true);
        }
        editor.reset();
        verifica (valida, "robustez: Palco.json estragado (JSON inválido, tipos errados, ids desconhecidos) dá preferências válidas");
    }

    {
        // As listas da biblioteca (favoritos, recentes) com lixo: lêem-se sem rebentar.
        const auto pasta = pastaEstragados.getChildFile ("Listas");
        pasta.createDirectory();
        pasta.getChildFile ("favoritos.txt").replaceWithText (juce::String::fromUTF8 ("\x01\x02\n\n../../../../etc/passwd\n") + juce::String::repeatedString ("x", 5000));
        const auto lista = biblioteca::leLista (pasta, "favoritos.txt");
        biblioteca::juntaRecente (pasta, pasta.getChildFile ("nada.nam"));
        verifica (lista.size() <= 3, "robustez: listas da biblioteca com lixo lêem-se sem rebentar");
    }

    // --- v0.25: mudanças depressa com o som a correr ---

    {
        // A interface troca de modelo NAM, de IR, de preset, de canal e de modo do octaver muitas
        // vezes por segundo, noutra thread, enquanto o áudio corre. Sem NaN, sem rebentar e (em
        // Linux) sem reservas de memória na thread de áudio.
        const auto pasta = pastaEstragados.getChildFile ("Depressa");
        pasta.createDirectory();
        juce::File modelos[3] = { criaModeloNam (pasta.getChildFile ("a.nam"), "A", "amp"),
                                  criaModeloNam (pasta.getChildFile ("b.nam"), "B", "amp", {}, 0.8),
                                  criaModeloNam (pasta.getChildFile ("c.nam"), "C", "amp", {}, -1.0) };
        juce::File irs[2];
        for (int k = 0; k < 2; ++k)
        {
            juce::AudioBuffer<float> ir (1, 1500);
            for (int i = 0; i < ir.getNumSamples(); ++i)
                ir.setSample (0, i, i == 0 ? 0.7f : (float) (0.2 * std::exp (-i / (60.0 + 200.0 * k)) * std::sin (i * (0.2 + 0.3 * k))));
            irs[k] = pasta.getChildFile ("ir" + juce::String (k) + ".wav");
            gravaWav (irs[k], ir, sr);
        }
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (auto id : { "oct_on", "delay_on", "reverb_on", "chorus_on", "fuzz_on" })
            liga (p, id, 1.0f);
        liga (p, "oct_mode", 1.0f);
        p.prepareToPlay (sr, bloco);
        p.presets.setFolder (pasta.getChildFile ("Presets"));
        juce::String erro;
        for (int a = 0; a < 3; ++a)
        {
            p.loadNamModel (a, modelos[a], erro);
            p.loadImpulseResponse (a, irs[a % 2]);
        }
        p.presets.save ("Um");
        liga (p, "od_on", 1.0f);
        liga (p, "oct_mode", 0.0f);
        liga (p, "fuzz_quality", 2.0f);
        p.presets.save ("Dois");

        std::atomic<bool> parar { false };
        std::atomic<int> trocas { 0 };
        std::thread interface ([&]
        {
            juce::String e;
            for (int k = 0; ! parar.load(); ++k)
            {
                switch (k % 6)
                {
                    case 0: p.loadNamModel ((k / 6) % 3, modelos[(k / 7) % 3], e); break;
                    case 1: p.loadImpulseResponse ((k / 6) % 3, irs[(k / 5) % 2]); break;
                    case 2: p.presets.load ((k / 6) % 2 == 0 ? "Um" : "Dois"); break;
                    case 3: liga (p, "amp", (float) ((k / 6) % 3)); break;
                    case 4: liga (p, "oct_mode", (float) ((k / 6) % 2)); break;
                    default: liga (p, "od_quality", (float) ((k / 6) % 3)); break;
                }
                ++trocas;
                std::this_thread::sleep_for (std::chrono::microseconds (1500));
            }
        });
        const auto di = sintetica::frase (sr);
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        midi.ensureSize (4096);   // como o de um anfitrião (o preset manda um Program Change)
        bool valida = true;
        int reservas = 0;
        for (int volta = 0; volta < 3; ++volta)
            for (int pos = 0; pos + bloco <= di.getNumSamples(); pos += bloco)
            {
                buf.clear();
                buf.copyFrom (0, 0, di, 0, pos, bloco);
               #if TONEDRAW_CONTA_RESERVAS
                reservasFeitas = 0;
                contaReservas = volta > 0 || pos >= 100 * bloco;   // os primeiros blocos aquecem (como no teste do CPU)
               #endif
                p.processBlock (buf, midi);
               #if TONEDRAW_CONTA_RESERVAS
                contaReservas = false;
                reservas += reservasFeitas;
               #endif
                midi.clear();
                valida = valida && saidaValida (buf);
                // Ao ritmo do áudio a sério (mais ou menos): a interface tem tempo de trocar.
                std::this_thread::sleep_for (std::chrono::microseconds (300));
            }
        parar = true;
        interface.join();
        std::printf ("      Trocas pela interface durante o som: %d; reservas na thread de áudio: %d\n", trocas.load(), reservas);
        verifica (valida && trocas.load() > 200, "mudanças depressa: modelos, IR, presets, canais e modos trocados de outra thread, sem NaN nem picos");
       #if TONEDRAW_CONTA_RESERVAS
        verifica (reservas == 0, "mudanças depressa: a thread de áudio não reserva memória enquanto a interface troca tudo");
       #endif
    }

    {
        // Estalidos: um seno a passar enquanto se troca de modelo, de IR e de canal. O maior salto
        // de uma amostra para a seguinte não pode passar muito do maior sem trocas (as trocas
        // fazem-se com passagens suaves).
        const auto pasta = pastaEstragados.getChildFile ("Estalidos");
        pasta.createDirectory();
        const auto mA = criaModeloNam (pasta.getChildFile ("a.nam"), "A", "amp");
        const auto mB = criaModeloNam (pasta.getChildFile ("b.nam"), "B", "amp");   // outro ficheiro: a troca faz a passagem
        juce::File irs[2];
        for (int k = 0; k < 2; ++k)
        {
            juce::AudioBuffer<float> ir (1, 800);
            for (int i = 0; i < ir.getNumSamples(); ++i)
                ir.setSample (0, i, i == 0 ? 0.6f : (float) (0.15 * std::exp (-i / 80.0) * std::cos (i * (0.05 + 0.1 * k))));
            irs[k] = pasta.getChildFile ("ir" + juce::String (k) + ".wav");
            gravaWav (irs[k], ir, sr);
        }
        // irFixa: a IR de todos os canais (0 ou 1), sem trocas; -1: troca tudo.
        auto maiorSalto = [&] (int irFixa)
        {
            const bool trocar = irFixa < 0;
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "gate_on", 0.0f);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            for (int a = 0; a < 3; ++a)
            {
                p.loadNamModel (a, a == 1 ? mB : mA, erro);
                p.loadImpulseResponse (a, irs[trocar ? a % 2 : irFixa]);
            }
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            float anterior = 0.0f, salto = 0.0f;
            const int total = (int) (4.0 * sr);
            for (int pos = 0, b = 0; pos < total; pos += bloco, ++b)
            {
                if (trocar && b > 40 && b % 9 == 0)
                {
                    switch ((b / 9) % 3)
                    {
                        case 0: p.loadNamModel (0, (b / 27) % 2 == 0 ? mB : mA, erro); break;
                        case 1: p.loadImpulseResponse (0, irs[(b / 27) % 2]); break;
                        default: liga (p, "amp", (float) ((b / 27) % 2)); break;
                    }
                }
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * (pos + i) / sr));
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                {
                    const float y = buf.getSample (0, i);
                    if (b > 40)   // depois de assentar
                        salto = juce::jmax (salto, std::abs (y - anterior));
                    anterior = y;
                }
            }
            return salto;
        };
        const float semTrocas = juce::jmax (maiorSalto (0), maiorSalto (1)), comTrocas = maiorSalto (-1);
        std::printf ("      Maior salto entre amostras: sem trocas %.4f, a trocar modelo/IR/canal %.4f\n", semTrocas, comTrocas);
        verifica (comTrocas < 2.0f * semTrocas, "mudanças depressa: trocar de modelo, de IR e de canal com o som a passar não estala");
    }

    // --- v0.25: taxas de amostragem e blocos fora do normal ---

    {
        // 22,05 a 192 kHz, blocos de 1 a 4096: som válido, com o octaver Moderno, o fuzz e o
        // overdrive na Qualidade Máxima, um modelo, uma IR, delay e reverb. A latência não depende
        // do tamanho do bloco.
        auto configura = [&] (BactoneProcessor& p, double taxa, int b)
        {
            p.setPlayConfigDetails (1, 2, taxa, b);
            for (auto id : { "oct_on", "fuzz_on", "od_on", "delay_on", "reverb_on", "comp_on" })
                liga (p, id, 1.0f);
            liga (p, "oct_mode", 1.0f);
            liga (p, "fuzz_quality", 2.0f);
            liga (p, "od_quality", 2.0f);
            p.prepareToPlay (taxa, b);
            poeModeloNeutro (p, 0);
            p.loadImpulseResponse (0, pastaEstragados.getChildFile ("ir-8k.wav"));
        };
        bool todas = true, latenciaIgual = true;
        for (double taxa : { 22050.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            int latencia = -1;
            for (int b : { 1, 7, 64, 2048, 4096 })
            {
                BactoneProcessor p;
                configura (p, taxa, b);
                // Os blocos de 1 e 7 amostras são lentos: meio segundo chega.
                auto di = reamostra (sintetica::frase (48000.0), 48000.0, taxa);
                if (b < 64)
                    di.setSize (1, (int) (0.5 * taxa), true);
                const auto saida = processaDI (p, di, b);
                const bool ok = saidaValida (saida) && mede (saida, 0).rms > 0.001;
                if (! ok)
                    std::printf ("      Falhou a %.0f Hz com blocos de %d\n", taxa, b);
                todas = todas && ok;
                if (latencia >= 0 && p.getLatencySamples() != latencia)
                {
                    std::printf ("      Latência a %.0f Hz: %d com blocos de %d, %d antes\n", taxa, p.getLatencySamples(), b, latencia);
                    latenciaIgual = false;
                }
                latencia = p.getLatencySamples();
            }
        }
        verifica (todas, "taxas e blocos: 22,05 a 192 kHz com blocos de 1, 7, 64, 2048 e 4096 amostras dão som válido");
        verifica (latenciaIgual, "taxas e blocos: a latência dita ao anfitrião não depende do tamanho do bloco");

        // Blocos de tamanho variável entre chamadas (1 a 3000, às vezes maiores do que o anunciado)
        // e prepareToPlay chamado várias vezes com taxas e blocos diferentes no mesmo processador.
        BactoneProcessor p;
        configura (p, 48000.0, 512);
        juce::Random rng (11);
        bool variavel = true, repreparado = true;
        const auto di = sintetica::frase (48000.0);
        juce::AudioBuffer<float> buf (2, 3000);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < di.getNumSamples();)
        {
            const int n = juce::jmin (1 + rng.nextInt (3000), di.getNumSamples() - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            buf.copyFrom (0, 0, di, 0, pos, n);
            p.processBlock (buf, midi);
            midi.clear();
            variavel = variavel && saidaValida (buf);
            pos += n;
        }
        const std::pair<double, int> sequencia[] = { { 96000.0, 64 }, { 22050.0, 4096 }, { 44100.0, 1 }, { 192000.0, 2048 }, { 48000.0, 256 } };
        for (const auto& [taxa, b] : sequencia)
        {
            p.setPlayConfigDetails (1, 2, taxa, b);
            p.prepareToPlay (taxa, b);
            auto frase = reamostra (sintetica::frase (48000.0), 48000.0, taxa);
            frase.setSize (1, (int) (b < 64 ? 0.3 * taxa : taxa), true);
            const auto saida = processaDI (p, frase, b);
            BactoneProcessor novo;
            configura (novo, taxa, b);
            const bool ok = saidaValida (saida) && mede (saida, 0).rms > 0.001 && p.getLatencySamples() == novo.getLatencySamples();
            if (! ok)
                std::printf ("      prepareToPlay outra vez (%.0f Hz, %d): latência %d (novo: %d), rms %.4f\n", taxa, b,
                             p.getLatencySamples(), novo.getLatencySamples(), mede (saida, 0).rms);
            repreparado = repreparado && ok;
        }
        verifica (variavel, "taxas e blocos: blocos de tamanho variável (1 a 3000) dão som válido");
        verifica (repreparado, "taxas e blocos: prepareToPlay várias vezes com taxas e blocos diferentes dá som válido e a latência de um processador novo");
    }

    // --- v0.25: silêncio e sinais extremos ---

    {
        // Zeros, parte contínua, ±1 cheio, ruído forte e um sinal a decair até 1e-30 (denormais):
        // sem NaN e sem passar de 0 dBFS, com tudo ligado. Com denormais o processador não fica
        // muito mais lento (o processBlock desliga-os, ScopedNoDenormals).
        auto tudoLigado = [&] (BactoneProcessor& p)
        {
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (auto id : { "oct_on", "oct_up_on", "fuzz_on", "od_on", "boost_on", "comp_on", "chorus_on", "trem_on", "phaser_on",
                             "delay_on", "reverb_on", "gate_on", "geq_on", "synth_on", "flanger_on", "awah_on", "pitch_on", "slicer_on" })
                liga (p, id, 1.0f);
            liga (p, "oct_mode", 1.0f);
            liga (p, "od_quality", 1.0f);
            p.prepareToPlay (sr, bloco);
            poeModeloNeutro (p, 0);
        };
        const int n = (int) (2.0 * sr);
        juce::Random rng (3);
        struct Sinal { const char* nome; std::function<float (int)> f; };
        const Sinal sinais[] = {
            { "zeros", [] (int) { return 0.0f; } },
            { "contínua 0,5", [] (int) { return 0.5f; } },
            { "contínua -1", [] (int) { return -1.0f; } },
            { "±1 quadrada", [] (int i) { return (i / 50) % 2 == 0 ? 1.0f : -1.0f; } },
            { "ruído ±1", [&] (int) { return rng.nextFloat() * 2.0f - 1.0f; } },
            { "denormais", [&] (int i) { return (float) (0.5 * std::exp (-i * 69.0 / n) * std::sin (i * 0.05)); } },
            { "1e-38 constante", [] (int) { return 1.0e-38f; } },
        };
        bool valido = true;
        for (const auto& s : sinais)
        {
            BactoneProcessor p;
            tudoLigado (p);
            juce::AudioBuffer<float> di (1, n);
            for (int i = 0; i < n; ++i)
                di.setSample (0, i, s.f (i));
            const auto saida = processaDI (p, di, bloco);
            if (! saidaValida (saida))
            {
                std::printf ("      Sinal \"%s\": saída inválida (pico %f)\n", s.nome, mede (saida, 0).pico);
                valido = false;
            }
        }
        verifica (valido, "sinais extremos: zeros, contínua, ±1 cheio, ruído forte e denormais com tudo ligado: sem NaN nem picos acima de 0 dBFS");

        // CPU: a frase, depois o mesmo tempo de um sinal que decai até aos denormais e fica lá.
        auto tempo = [&] (std::function<float (int)> f)
        {
            BactoneProcessor p;
            tudoLigado (p);
            juce::AudioBuffer<float> di (1, n);
            for (int i = 0; i < n; ++i)
                di.setSample (0, i, f (i));
            processaDI (p, di, bloco);   // aquece
            const auto inicio = juce::Time::getHighResolutionTicks();
            processaDI (p, di, bloco);
            return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
        };
        const auto frase = sintetica::frase (sr);
        const double normal = tempo ([&] (int i) { return frase.getSample (0, i % frase.getNumSamples()); });
        const double denormal = tempo ([&] (int i) { return (float) (1.0e-3 * std::exp (-i * 30.0 / n) * std::sin (i * 0.05)) * 1.0e-34f; });
        std::printf ("      CPU com tudo ligado: frase %.0f ms, sinal denormal %.0f ms (2 s de som)\n", normal * 1000.0, denormal * 1000.0);
        verificaTempo (denormal < 2.0 * normal, "sinais extremos: os denormais não põem o CPU a disparar");
    }

    // --- v0.26: ruído e estalos da cadeia ---

    {
        // Silêncio à entrada dá silêncio à saída, com tudo ligado (nada gera ruído sozinho: dither,
        // denormais, filtros instáveis, o crossfade da Qualidade).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (const char* id : { "comp_on", "oct_on", "fuzz_on", "od_on", "boost_on", "phaser_on", "univibe_on", "geq_on", "peq_on",
                                "chorus_on", "trem_on", "delay_on", "reverb_on", "flanger_on", "awah_on", "pitch_on", "slicer_on" })
            liga (p, id, 1.0f);
        liga (p, "gate_on", 0.0f);
        liga (p, "od_quality", 2.0f);
        liga (p, "fuzz_quality", 2.0f);
        liga (p, "boost_level", 24.0f);
        liga (p, "hum", 1.0f);
        poeModeloNeutro (p, 0);
        p.prepareToPlay (sr, bloco);
        const auto m = corre (p, sr, bloco, 3.0, false, 0);
        std::printf ("      Silêncio com os pedais todos ligados: pico à saída %.3g\n", (double) m.pico);
        verifica (m.finito && m.pico == 0.0f, "ruído: silêncio à entrada dá silêncio à saída, com os pedais todos ligados");
    }

    {
        // Mexer nos botões dos filtros não estala: os coeficientes deslizam (fx::BiquadSuave). Antes,
        // o Agudos do amp a ir e vir punha -48 dB acima dos 3 kHz, o Tipo do Boost -53, ligar o
        // Boost -61, o EQ gráfico -67, o EQ paramétrico -70 e ligar o chorus -65.
        const std::pair<const char*, float> semGate { "gate_on", 0.0f };
        const Mexe mexes[] = {
            { "agudos (amp)", "treble", 0, 10, { semGate }, true },
            { "médios (amp)", "mid", 0, 10, { semGate }, true },
            { "graves (amp)", "bass", 0, 10, { semGate }, true },
            { "boost agudos", "boost_treble", 0, 10, { semGate, { "boost_on", 1 } } },
            { "boost liga/desliga", "boost_on", 0, 1, { semGate } },
            { "eq gráfico", "geq7_800", -15, 15, { semGate, { "geq_on", 1 } } },
            { "eq paramétrico", "peq_mid_freq", 150, 6000, { semGate, { "peq_on", 1 }, { "peq_mid_gain", 10 } } },
            { "chorus liga/desliga", "chorus_on", 0, 1, { semGate } },
        };
        double pior = -300.0;
        juce::String texto;
        for (const auto& m : mexes)
        {
            const double db = zipperDb (m, true);
            texto << m.nome << " " << juce::String (db, 0) << "  ";
            pior = juce::jmax (pior, db);
        }
        std::printf ("      Acima de 3 kHz com um seno de 220 Hz e o botão a ir e vir (dB): %s\n", texto.toRawUTF8());
        verifica (pior < -90.0, "ruído: mexer nos equalizadores, no Boost e ligar o chorus não estala (abaixo de -90 dB acima dos 3 kHz)");
    }

    // --- v0.25: Qualidade (sobreamostragem) do Overdrive e do Fuzz ---

    {
        // Aliasing: senos agudos com o ganho no máximo; a Qualidade Alta e a Máxima têm de o
        // baixar. O CPU e a latência que juntam.
        struct Pedal { const char* nome; const char* liga; const char* drive; const char* qualidade; std::vector<int> valores; };
        // No Overdrive (v0.40) o valor 3 é a Leve (o 1x de antes) e vai primeiro: é a referência.
        const Pedal pedais[] = { { "Overdrive", "od_on", "od_drive", "od_quality", { 3, 0, 1, 2 } },
                                 { "Fuzz", "fuzz_on", "fuzz_drive", "fuzz_quality", { 0, 1, 2 } } };
        bool baixa = true, latenciaDita = true, normalIgual = true;
        for (const auto& pd : pedais)
        {
            const int nq = (int) pd.valores.size();
            double db[4] = {};
            for (int k = 0; k < nq; ++k)
            {
                const int q = pd.valores[(size_t) k];
                double pior = -300.0;
                for (double hz : { 3001.0, 4567.0 })
                    pior = juce::jmax (pior, aliasingDb ([&] (BactoneProcessor& p)
                        { liga (p, pd.liga, 1); liga (p, pd.drive, 10); liga (p, pd.qualidade, (float) q); }, sr, hz, 0.3f, 40));
                db[k] = pior;
            }
            // CPU (microssegundos por bloco de 256 a mais do que sem o pedal) e latência.
            double us[4] = {};
            int latencia[4] = {};
            for (int k = 0; k < nq; ++k)
            {
                const int q = pd.valores[(size_t) k];
                auto mede1 = [&] (bool ligado)
                {
                    BactoneProcessor p;
                    p.setPlayConfigDetails (1, 2, sr, bloco);
                    liga (p, pd.liga, ligado ? 1.0f : 0.0f);
                    liga (p, pd.qualidade, (float) q);
                    if (juce::String (pd.liga) == "fuzz_on")   // o Overdrive de origem (4x) também junta latência
                        liga (p, "od_quality", (float) fx::Overdrive::parametroLeve);
                    p.prepareToPlay (sr, bloco);
                    processaFrase (p, sr, bloco);
                    const auto inicio = juce::Time::getHighResolutionTicks();
                    processaFrase (p, sr, bloco);
                    const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
                    if (ligado)
                        latencia[k] = p.getLatencySamples();
                    return s / std::ceil (6.0 * sr / bloco) * 1.0e6;
                };
                us[k] = mede1 (true) - mede1 (false);
            }
            juce::String txtDb, txtUs, txtLat;
            for (int k = 0; k < nq; ++k)
            {
                const auto nome = (juce::String (pd.qualidade) == "od_quality" ? BactoneProcessor::odQualityNames : BactoneProcessor::qualityNames)[pd.valores[(size_t) k]];
                txtDb << nome << " " << juce::String (db[k], 1) << " dB  ";
                txtUs << nome << " " << (us[k] >= 0 ? "+" : "") << juce::String (us[k], 1) << " us  ";
                txtLat << latencia[k] << " ";
            }
            std::printf ("      %s, aliasing (pior de 3001 e 4567 Hz, Drive 10, sem ±58 Hz à volta dos harmónicos): %s\n", pd.nome, txtDb.toRawUTF8());
            std::printf ("      %s, CPU por bloco de 256: %s; latência %s amostras\n", pd.nome, txtUs.toRawUTF8(), txtLat.toRawUTF8());
            for (int k = 1; k < nq; ++k)
            {
                baixa = baixa && db[k] < db[0] - 6.0;
                latenciaDita = latenciaDita && latencia[k] > 0;
            }
            latenciaDita = latenciaDita && latencia[0] == 0;

            // O som (fora o aliasing) fica o mesmo: a guitarra sintética dá o mesmo volume com
            // todas as Qualidades (a Leve, ou a Normal do Fuzz, é o som de antes).
            double v[4] = {};
            for (int k = 0; k < nq; ++k)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, pd.liga, 1.0f);
                liga (p, pd.qualidade, (float) pd.valores[(size_t) k]);
                p.prepareToPlay (sr, bloco);
                v[k] = sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
            }
            juce::String txtV;
            for (int k = 0; k < nq; ++k)
            {
                txtV << juce::String (v[k], 2) << "  ";
                normalIgual = normalIgual && std::abs (v[k] - v[0]) < 0.5;
            }
            std::printf ("      %s, volume da frase pela mesma ordem: %s\n", pd.nome, txtV.toRawUTF8());
        }
        verifica (baixa, "qualidade: as Qualidades com sobreamostragem baixam o aliasing do Overdrive (contra a Leve) e do Fuzz (contra a Normal) em mais de 6 dB");
        verifica (latenciaDita, "qualidade: a latência que juntam é dita ao anfitrião (e a Leve do Overdrive e a Normal do Fuzz não juntam nenhuma)");
        verifica (normalIgual, "qualidade: o volume do som fica o mesmo (±0,5 dB) com todas as Qualidades");

        // Desligar o pedal com a Qualidade Máxima não muda o atraso do som (o som não salta): o
        // impulso sai a mais exatamente a latência que se diz ao anfitrião.
        auto ondeSai = [&] (int qualidade, bool ligado, int& latencia)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "od_quality", (float) qualidade);
            liga (p, "od_on", ligado ? 1.0f : 0.0f);
            liga (p, "gate_on", 0.0f);
            p.prepareToPlay (sr, bloco);
            latencia = p.getLatencySamples();
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            int onde = -1;
            float maior = 0.0f;
            for (int b = 0; b < 4; ++b)
            {
                buf.clear();
                if (b == 1)
                    buf.setSample (0, 0, 0.5f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    if (std::abs (buf.getSample (0, i)) > maior)
                    {
                        maior = std::abs (buf.getSample (0, i));
                        onde = b * bloco + i;
                    }
            }
            return onde;
        };
        int latNormal = 0, latMaxima = 0, latLigado = 0;
        const int normal = ondeSai (fx::Overdrive::parametroLeve, false, latNormal), maxima = ondeSai (2, false, latMaxima);
        ondeSai (2, true, latLigado);
        std::printf ("      Overdrive desligado: o impulso sai na amostra %d (Leve) e %d (Máxima); latência dita %d e %d (ligado: %d)\n",
                     normal, maxima, latNormal, latMaxima, latLigado);
        verifica (maxima - normal == latMaxima - latNormal && latMaxima > latNormal && latLigado == latMaxima,
                  "qualidade: com o pedal desligado ou ligado, o som sai com o atraso que se diz ao anfitrião");
    }

    {
        // CPU: tempo de cada parte num bloco de 256 amostras a 48 kHz (o orçamento é 5,33 ms).
        auto mic = [&] (std::function<void (BactoneProcessor&)> configura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            processaFrase (p, sr, bloco);   // aquece
            const auto inicio = juce::Time::getHighResolutionTicks();
            processaFrase (p, sr, bloco);
            const double segundos = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
            const double blocos = std::ceil (6.0 * sr / bloco);
            return segundos / blocos * 1.0e6;   // microssegundos por bloco
        };
        const double orcamento = bloco / sr * 1.0e6;
        const double base = mic ([] (BactoneProcessor&) {});
        std::printf ("      CPU por bloco de %d (orçamento %.0f us):\n", bloco, orcamento);
        std::printf ("        predefinição (Clean, cabine)  %7.1f us  (%4.1f %%)\n", base, 100.0 * base / orcamento);

        struct Parte { const char* nome; std::vector<std::pair<const char*, float>> valores; };
        const Parte partes[] = {
            { "Lead",        { { "amp", 2.0f } } },
            { "gate",        { { "gate_on", 1.0f } } },
            { "compressor",  { { "comp_on", 1.0f } } },
            { "wah",         { { "expr_mode", 2.0f } } },
            { "octaver",     { { "oct_on", 1.0f } } },
            { "fuzz",        { { "fuzz_on", 1.0f } } },
            { "overdrive",   { { "od_on", 1.0f } } },
            { "boost",       { { "boost_on", 1.0f } } },
            { "chorus",      { { "chorus_on", 1.0f } } },
            { "tremolo",     { { "trem_on", 1.0f } } },
            { "delay",       { { "delay_on", 1.0f } } },
            { "reverb",      { { "reverb_on", 1.0f } } },
            { "arpejador",   { { "arp_on", 1.0f } } },
            { "metrónomo",   { { "met_on", 1.0f } } },
            { "sintetizador (Pad)", { { "synth_on", 1.0f }, { "synth_wave", 3.0f } } },
            { "octaver Clássico com as duas vozes", { { "oct_on", 1.0f }, { "oct_up_mix", 60.0f } } },
            { "octaver Moderno com as duas vozes", { { "oct_on", 1.0f }, { "oct_up_mix", 60.0f }, { "oct_mode", 1.0f } } },
            { "phaser",      { { "phaser_on", 1.0f } } },
            { "univibe",     { { "univibe_on", 1.0f } } },
            { "EQ paramétrico", { { "peq_on", 1.0f }, { "peq_mid_gain", 6.0f }, { "peq_hp", 80.0f } } },
            { "reverb Mola", { { "reverb_on", 1.0f }, { "reverb_type", 3.0f } } },
            // v0.27: os motores novos do reverb e as vozes do delay.
            { "reverb Plate", { { "reverb_on", 1.0f }, { "reverb_type", 1.0f } } },
            { "reverb Hall + shimmer", { { "reverb_on", 1.0f }, { "reverb_type", 2.0f }, { "reverb_shimmer", 60.0f } } },
            { "reverb Sala + hold", { { "reverb_on", 1.0f }, { "reverb_type", 0.0f }, { "reverb_hold", 1.0f } } },
            { "delay com a Fita a 80 %", { { "delay_on", 1.0f }, { "delay_age", 80.0f } } },
            { "delay ping-pong + ducking", { { "delay_on", 1.0f }, { "delay_pingpong", 100.0f }, { "delay_duck", 50.0f } } },
            // v0.34: os pedais novos.
            { "flanger",     { { "flanger_on", 1.0f } } },
            { "auto-wah",    { { "awah_on", 1.0f } } },
            { "pitch",       { { "pitch_on", 1.0f } } },
            { "slicer",      { { "slicer_on", 1.0f } } },
        };
        for (const auto& parte : partes)
        {
            const double t = mic ([&] (BactoneProcessor& p) { for (auto& [id, v] : parte.valores) liga (p, id, v); });
            std::printf ("        + %-28s %+7.1f us\n", parte.nome, t - base);
        }
        const double tudo = mic ([&] (BactoneProcessor& p)
        {
            for (const auto& parte : partes)
                for (auto& [id, v] : parte.valores)
                    liga (p, id, v);
            p.looper.press();   // e o looper a gravar
        });
        std::printf ("        tudo ligado                    %7.1f us  (%4.1f %%)\n", tudo, 100.0 * tudo / orcamento);
        verificaTempo (tudo < 0.5 * orcamento, "CPU: com tudo ligado, gasta menos de metade do tempo de um bloco");

       #if TONEDRAW_CONTA_RESERVAS
        {
            // Sem reservas de memória na thread de áudio: com tudo ligado, um modelo NAM e uma IR em
            // cada canal, a mexer nos botões e a trocar de canal entre blocos, o processBlock não
            // pede nem liberta memória.
            BactoneProcessor q;
            q.setPlayConfigDetails (1, 2, sr, bloco);
            for (const auto& parte : partes)
                for (auto& [id, v] : parte.valores)
                    liga (q, id, v);
            liga (q, "geq_on", 1.0f);
            q.prepareToPlay (sr, bloco);
            juce::String erro;
            const auto pastaR = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste reservas");
            juce::AudioBuffer<float> impulso (1, 2000);
            impulso.clear();
            impulso.setSample (0, 0, 0.5f);
            gravaWav (pastaR.getChildFile ("ir.wav"), impulso, sr);
            for (int amp = 0; amp < 3; ++amp)
            {
                q.loadNamModel (amp, criaModeloNam (pastaR.getChildFile ("m" + juce::String (amp) + ".nam"), "M", "amp"), erro);
                q.loadImpulseResponse (amp, pastaR.getChildFile ("ir.wav"));
            }
            q.looper.press();
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            int total = 0, pior = 0, blocoDoPior = -1;
            juce::String ondeFoi;
            // Os botões que se mexem entre blocos (na thread das mensagens, onde se pode reservar).
            const char* botoes[] = { "gain", "bass", "mid", "treble", "master", "geq7_800", "geq7_3200", "delay_time", "delay_mix",
                                     "reverb_mix", "chorus_rate", "od_drive", "fuzz_drive", "comp_sustain", "gate_thresh", "gate_nr",
                                     "boost_treble", "boost_level", "od_voice", "od_tone",
                                     "univibe_rate", "univibe_mode", "peq_mid_freq", "peq_mid_q", "peq_lp", "peq_hp", "comp_attack",
                                     "comp_release", "comp_mix", "reverb_size", "fuzz_quality",
                                     "od_diode", "gate_range", "gate_ratio", "gate_hold",
                                     "gate_release", "oct_mode",
                                     "reverb_predelay", "delay_lowcut", "delay_highcut",
                                     "delay_duck", "delay_fb", "flanger_rate", "flanger_fb", "flanger_delay", "flanger_sync",
                                     "awah_sens", "awah_freq", "awah_q", "awah_type", "awah_dir", "pitch_semi", "pitch_cents", "pitch_mix",
                                     "slicer_div", "slicer_pattern", "slicer_smooth" };
            for (int b = 0; b < 1500; ++b)
            {
                if (b % 7 == 0)
                    if (auto* par = q.params.getParameter (botoes[(b / 7) % (int) std::size (botoes)]))
                        par->setValueNotifyingHost ((float) ((b * 37) % 100) * 0.01f);
                if (b % 211 == 100)
                    liga (q, "amp", (float) ((b / 211) % 3));
                if (b == 600)
                    liga (q, "geq_bands", 1.0f);
                if (b == 700)
                    liga (q, "hum", 1.0f);    // o filtro de zumbido liga-se a meio
                if (b == 800)
                    liga (q, "hum", 2.0f);
                if (b % 97 == 50)             // pedais a ligar e a desligar
                    for (const char* id : { "chorus_on", "delay_on", "reverb_on", "fuzz_on", "od_on", "comp_on", "trem_on", "synth_on", "oct_on", "gate_on", "cab", "phaser_on", "boost_on",
                                            "univibe_on", "peq_on", "reverb_hold", "flanger_on", "awah_on", "pitch_on", "slicer_on" })
                        if ((b / 97 + (int) juce::String (id).length()) % 2 == 0)
                            liga (q, id, q.params.getRawParameterValue (id)->load() > 0.5f ? 0.0f : 1.0f);
                if (b % 131 == 60)            // a ordem dos pedais e o sítio do EQ mudam a meio (v0.29)
                {
                    if ((b / 131) % 3 == 2)   // v0.34: pedais na outra cadeia (e monos depois do chorus e do flanger)
                        q.setPedalOrders ({ "PARAM EQ", "FLANGER", "BOOST" }, { "CHORUS", "OVERDRIVE", "PITCH", "SLICER", "UNIVIBE", "AUTO-WAH", "TREMOLO" });
                    else
                    {
                        q.setPedalOrder (0, (b / 131) % 3 == 0 ? juce::StringArray { "PITCH", "UNIVIBE", "BOOST", "AUTO-WAH", "OVERDRIVE" } : juce::StringArray {});
                        q.setPedalOrder (1, (b / 131) % 3 == 0 ? juce::StringArray { "SLICER", "TREMOLO", "FLANGER", "CHORUS" } : juce::StringArray {});
                    }
                    liga (q, "geq_on", 1.0f);
                    liga (q, "geq_pos", (float) ((b / 131) % 3));
                }
                if (b == 900)
                    q.looper.press();   // de gravar para tocar
                if (b == 1000 || b == 1100)   // um modelo novo chega a meio (a thread de áudio só o troca)
                    q.loadNamModel (b == 1000 ? 1 : (int) q.params.getRawParameterValue ("amp")->load(),
                                    pastaR.getChildFile (b == 1000 ? "m0.nam" : "m2.nam"), erro);
                if (b == 1050 || b == 1150)   // v0.92: a captura do Overdrive chega e troca a meio
                {
                    q.loadCapturaOd (pastaR.getChildFile (b == 1050 ? "m0.nam" : "m2.nam"), erro);
                    liga (q, "od_on", 1.0f);
                    liga (q, "od_voice", (float) fx::Overdrive::captura);
                }
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 196.0 * (b * bloco + i) / sr));
                buf.clear (1, 0, bloco);
                midi.clear();
                const bool conta = b >= 200;   // os primeiros blocos aquecem (rampas, IR a carregar em segundo plano)
                reservasFeitas = 0;
                contaReservas = conta;
                q.processBlock (buf, midi);
                contaReservas = false;
                if (conta && reservasFeitas > 0)
                {
                    total += reservasFeitas;
                    if (reservasFeitas > pior) { pior = reservasFeitas; blocoDoPior = b; }
                    if (ondeFoi.length() < 200)
                        ondeFoi << b << ":" << reservasFeitas << " ";
                }
            }
            std::printf ("      Reservas de memória na thread de áudio em 1300 blocos: %d (pior bloco: %d, no bloco %d) %s\n",
                         total, pior, blocoDoPior, ondeFoi.toRawUTF8());
            verifica (total == 0, "áudio: o processBlock não reserva nem liberta memória (nada de estalidos por causa do malloc)");
        }
       #endif

        // Números desnormalizados: depois de uma nota, minutos de silêncio não ficam mais lentos.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (auto id : { "delay_on", "reverb_on", "chorus_on", "comp_on" })
            liga (p, id, 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> silencio (2, bloco);
        juce::MidiBuffer midi;
        auto tempoSilencio = [&]
        {
            const auto inicio = juce::Time::getHighResolutionTicks();
            for (int k = 0; k < 2000; ++k)
            {
                silencio.clear();
                p.processBlock (silencio, midi);
            }
            return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
        };
        const double antes = tempoSilencio();
        processaFrase (p, sr, bloco);
        for (int k = 0; k < 4; ++k) tempoSilencio();   // a cauda morre (cerca de 40 s)
        const double depois = tempoSilencio();
        std::printf ("      Silêncio: %.1f ms antes de tocar, %.1f ms depois da cauda morrer (2000 blocos)\n", antes * 1e3, depois * 1e3);
        verifica (depois < 2.0 * antes + 0.005, "CPU: o silêncio depois de uma nota não fica mais lento (desnormalizados)");
        // v0.64: o resto dos filtros a morrer passava por zumbido de 60 Hz, e o filtro em Auto ligava-se.
        verifica (p.humAutoHz() == 0, "gate Auto: o silêncio digital depois de uma nota não passa por zumbido da corrente");
    }

    {
        // Sintetizador: cada onda segue a nota (ou a oitava abaixo).
        using Wave = synth::GuitarSynth::Wave;
        auto toca = [&] (Wave onda, std::vector<std::pair<double, double>> notas, float ataque, float* hzFora = nullptr)
        {
            synth::GuitarSynth s;
            s.prepare (sr);
            synth::GuitarSynth::Settings cfg;
            cfg.wave = onda;
            cfg.filter = 10.0f;
            cfg.envelope = 0.0f;
            cfg.resonance = 0.0f;
            cfg.attack = ataque;
            // Cada nota: (início em s, Hz); dura até à seguinte, ataque de palheta e decaimento.
            const int total = (int) (sr * (notas.back().first + 1.0));
            juce::AudioBuffer<float> in (1, total), out (1, total);
            in.clear();
            for (size_t k = 0; k < notas.size(); ++k)
            {
                const int i0 = (int) (notas[k].first * sr);
                const int i1 = k + 1 < notas.size() ? (int) (notas[k + 1].first * sr) : total;
                for (int i = i0; i < i1; ++i)
                {
                    const double t = (i - i0) / sr;
                    in.setSample (0, i, (float) (0.3 * std::exp (-1.0 * t) * std::sin (juce::MathConstants<double>::twoPi * notas[k].second * t)));
                }
            }
            for (int pos = 0; pos < total; pos += bloco)
                s.process (in.getReadPointer (0, pos), out.getWritePointer (0, pos), juce::jmin (bloco, total - pos), cfg);
            if (hzFora != nullptr)
                *hzFora = s.getTrackedHz();
            return out;
        };
        auto frequencia = [&] (const juce::AudioBuffer<float>& b, double de, double ate)
        {
            // Cruzamentos para cima, com histerese, entre 'de' e 'ate' segundos.
            int cruzamentos = 0;
            bool alto = false;
            float pico = 0.0f;
            for (int i = (int) (de * sr); i < (int) (ate * sr); ++i) pico = juce::jmax (pico, std::abs (b.getSample (0, i)));
            for (int i = (int) (de * sr); i < (int) (ate * sr); ++i)
            {
                const float v = b.getSample (0, i);
                if (! alto && v > 0.3f * pico) { alto = true; ++cruzamentos; }
                else if (alto && v < -0.3f * pico) alto = false;
            }
            return cruzamentos / (ate - de);
        };

        const double fq = frequencia (toca (Wave::square, { { 0.0, 110.0 } }, 0.0f), 0.3, 0.8);
        const double fo = frequencia (toca (Wave::octaveDown, { { 0.0, 110.0 } }, 0.0f), 0.3, 0.8);
        float seguida = 0.0f;
        const double fs = frequencia (toca (Wave::saw, { { 0.0, 110.0 } }, 0.0f, &seguida), 0.3, 0.8);
        std::printf ("      Sintetizador a 110 Hz: quadrada %.1f Hz, oitava abaixo %.1f Hz, dente de serra %.1f Hz (segue %.1f Hz)\n",
                     fq, fo, fs, seguida);
        verifica (std::abs (fq - 110.0) < 3.0, "sintetizador: a quadrada tem a frequência da nota");
        verifica (std::abs (fo - 55.0) < 3.0, "sintetizador: a oitava abaixo tem metade da frequência");
        verifica (std::abs (fs - 110.0) < 3.0 && std::abs (seguida - 110.0f) < 1.5f, "sintetizador: o dente de serra segue a nota");

        float depois = 0.0f;
        const auto troca = toca (Wave::saw, { { 0.0, 110.0 }, { 0.6, 164.8 } }, 0.0f, &depois);
        const double f2 = frequencia (troca, 0.75, 1.2);
        std::printf ("      Sintetizador: Lá (110 Hz) e depois Mi (164,8 Hz): segue %.1f Hz, toca %.1f Hz\n", depois, f2);
        verifica (std::abs (f2 - 164.8) < 4.0, "sintetizador: muda de nota quando a guitarra muda");

        const auto pad = toca (Wave::pad, { { 0.0, 220.0 } }, 0.0f);
        verifica (mede (pad, 0).finito && mede (pad, 0).rms > 0.01, "sintetizador: o Pad toca");

        auto rmsEntre = [&] (const juce::AudioBuffer<float>& b, double de, double ate)
        {
            double soma = 0.0;
            for (int i = (int) (de * sr); i < (int) (ate * sr); ++i) soma += (double) b.getSample (0, i) * b.getSample (0, i);
            return std::sqrt (soma / ((ate - de) * sr));
        };
        const double semAtaque = rmsEntre (toca (Wave::square, { { 0.2, 110.0 } }, 0.0f), 0.2, 0.3);
        const double comAtaque = rmsEntre (toca (Wave::square, { { 0.2, 110.0 } }, 10.0f), 0.2, 0.3);
        verifica (comAtaque < 0.2 * semAtaque, "sintetizador: com Ataque no máximo, o som entra devagar");

        juce::AudioBuffer<float> zeros (1, (int) sr), saidaZeros (1, (int) sr);
        zeros.clear();
        synth::GuitarSynth s;
        s.prepare (sr);
        s.process (zeros.getReadPointer (0), saidaZeros.getWritePointer (0), (int) sr, {});
        verifica (saidaZeros.getMagnitude (0, 0, (int) sr) < 1.0e-5f, "sintetizador: sem guitarra, silêncio");

        // No processador: Mistura 0 = só guitarra; ao lado do amp soa ao volume do Clean.
        auto saidaCom = [&] (std::function<void (BactoneProcessor&)> configura)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            return processaFrase (p, sr, bloco);
        };
        const auto semSynth = saidaCom ([] (BactoneProcessor&) {});
        const auto misturaZero = saidaCom ([] (BactoneProcessor& p) { liga (p, "synth_on", 1); liga (p, "synth_mix", 0); });
        float diferenca = 0.0f;
        for (int i = 0; i < semSynth.getNumSamples(); ++i)
            diferenca = juce::jmax (diferenca, std::abs (semSynth.getSample (0, i) - misturaZero.getSample (0, i)));
        verifica (diferenca < 1.0e-5f, "sintetizador: com Mistura a 0 fica só a guitarra");

        for (int onda = 0; onda < 4; ++onda)
        {
            const auto so = saidaCom ([onda] (BactoneProcessor& p)
                { liga (p, "synth_on", 1); liga (p, "synth_mix", 100); liga (p, "synth_wave", (float) onda); });
            const auto antes = saidaCom ([onda] (BactoneProcessor& p)
                { liga (p, "synth_on", 1); liga (p, "synth_mix", 100); liga (p, "synth_wave", (float) onda); liga (p, "synth_pos", 0); });
            const double vLado = sintetica::volumeK (so, 0, sr), vAntes = sintetica::volumeK (antes, 0, sr);
            std::printf ("      Sintetizador %s, só sintetizador: ao lado do amp %.1f, antes do amp %.1f (o Clean: %.1f)\n",
                         BactoneProcessor::synthWaveNames[onda].toRawUTF8(), vLado, vAntes, sintetica::volumeK (semSynth, 0, sr));
            // As ondas que seguem a nota calam-se nos acordes da frase: mais margem para essas.
            const double clean = sintetica::volumeK (semSynth, 0, sr), margem = onda < 2 ? 3.0 : 6.0;
            verifica (saidaValida (so) && saidaValida (antes) && std::abs (vLado - clean) < margem && std::abs (vAntes - clean) < margem,
                      "sintetizador: só o sintetizador (ao lado ou antes do amp) soa perto do volume do Clean");
        }
    }

    {
        // Octaver: os dois modos dão a oitava abaixo e a acima.
        using Mode = fx::Octaver::Mode;
        auto notaGuitarra = [&] (std::vector<double> hzs, double segundos)
        {
            std::vector<float> x ((size_t) (segundos * sr), 0.0f);
            for (double f0 : hzs)
                for (int h = 1; h <= 8; ++h)
                    for (size_t i = 0; i < x.size(); ++i)
                    {
                        const double t = (double) i / sr;
                        x[i] += (float) (0.12 / h * std::exp (-t * (1.0 + 0.4 * h)) * std::sin (juce::MathConstants<double>::twoPi * f0 * h * t + h));
                    }
            return x;
        };
        auto oitava = [&] (Mode modo, const std::vector<float>& entrada)
        {
            fx::Octaver o;
            o.prepare (sr);
            auto x = entrada;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, 1.0f, 0.0f, modo);
            return x;
        };
        auto alturaEntre = [&] (const std::vector<float>& x, double de)
        {
            const int inicio = (int) (de * sr), w = 4096, lag = (int) (sr / 30.0);
            float clareza = 0.0f;
            return tuner::PitchTracker::yin (x.data() + inicio, w, lag, sr, clareza);
        };
        auto energiaEm = [&] (const std::vector<float>& x, double de, double hz)   // Goertzel
        {
            const int inicio = (int) (de * sr), n = (int) (0.25 * sr);
            const double k = 2.0 * std::cos (juce::MathConstants<double>::twoPi * hz / sr);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
                const double s = x[(size_t) (inicio + i)] * w + k * s1 - s2;
                s2 = s1; s1 = s;
            }
            return s1 * s1 + s2 * s2 - k * s1 * s2;
        };
        auto rms = [] (const std::vector<float>& x, size_t de, size_t ate)
        {
            double s = 0.0;
            for (size_t i = de; i < ate; ++i) s += (double) x[i] * x[i];
            return std::sqrt (s / (double) (ate - de));
        };

        const char* nomes[] = { "Clássico", "Moderno" };
        bool alturas = true;
        double volumes[2] {};
        for (int m = 0; m < 2; ++m)
            for (double f : { 82.41, 220.0 })
            {
                const auto saida = oitava ((Mode) m, notaGuitarra ({ f }, 1.5));
                const float altura = alturaEntre (saida, 0.5);
                std::printf ("      Octaver %s, nota de %.1f Hz: sai %.1f Hz\n", nomes[m], f, altura);
                alturas = alturas && std::abs (altura - f * 0.5) < f * 0.5 * 0.02;
                if (f > 100.0)
                    volumes[m] = juce::Decibels::gainToDecibels (rms (saida, (size_t) (0.3 * sr), (size_t) (1.2 * sr)));
            }
        verifica (alturas, "octaver: os dois modos dão a oitava abaixo (Mi grave e Lá)");
        std::printf ("      Octaver, volume da oitava: Clássico %.1f dB, Moderno %.1f dB\n", volumes[0], volumes[1]);
        verifica (std::abs (volumes[1] - volumes[0]) < 3.0, "octaver: os dois modos dão a oitava ao mesmo volume (±3 dB)");

        // A oitava acima (a tecla da direita): os dois modos dão o dobro da frequência, ao
        // volume da de baixo.
        using Vozes = fx::Octaver::Vozes;
        auto comVozes = [&] (const Vozes& v, const std::vector<float>& entrada)
        {
            fx::Octaver o;
            o.prepare (sr);
            auto x = entrada;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), v);
            return x;
        };
        bool alturasAcima = true;
        double volumesAcima[2] {};
        for (int m = 0; m < 2; ++m)
            for (double f : { 82.41, 220.0 })
            {
                Vozes v;
                v.acima = true;
                v.nivelAcima = 1.0f;
                v.direto = 0.0f;
                v.modo = (Mode) m;
                const auto saida = comVozes (v, notaGuitarra ({ f }, 1.5));
                const float altura = alturaEntre (saida, 0.5);
                std::printf ("      Octaver %s, oitava acima de %.1f Hz: sai %.1f Hz\n", nomes[m], f, altura);
                alturasAcima = alturasAcima && std::abs (altura - f * 2.0) < f * 2.0 * 0.02;
                if (f > 100.0)
                    volumesAcima[m] = juce::Decibels::gainToDecibels (rms (saida, (size_t) (0.3 * sr), (size_t) (1.2 * sr)));
            }
        verifica (alturasAcima, "octaver: os dois modos dão a oitava acima (Mi grave e Lá)");
        std::printf ("      Octaver, volume da oitava acima: Clássico %.1f dB, Moderno %.1f dB\n", volumesAcima[0], volumesAcima[1]);
        // Em RMS, a oitava acima não se compara com a de baixo (tem mais agudos, que soam mais alto):
        // o volume percebido de cada uma está nos testes de volume. Aqui, os modos entre si.
        bool volumeAcimaBem = true;
        for (int m = 1; m < 2; ++m)
            volumeAcimaBem = volumeAcimaBem && std::abs (volumesAcima[m] - volumesAcima[0]) < 3.0;
        verifica (volumeAcimaBem, "octaver: os dois modos dão a oitava acima ao mesmo volume (±3 dB)");

        // A tecla do meio corta o som direto: sozinha, silêncio; com a oitava acima, fica só ela.
        {
            const auto nota = notaGuitarra ({ 220.0 }, 1.0);
            Vozes soCorte;
            soCorte.corte = true;
            const auto calada = comVozes (soCorte, nota);
            Vozes corteEAcima = soCorte;
            corteEAcima.acima = true;
            corteEAcima.nivelAcima = 1.0f;
            corteEAcima.modo = Mode::moderno;
            const auto soAcima = comVozes (corteEAcima, nota);
            const double resto = juce::Decibels::gainToDecibels (rms (calada, (size_t) (0.05 * sr), (size_t) (0.9 * sr)) / rms (nota, (size_t) (0.05 * sr), (size_t) (0.9 * sr)));
            const double original = 10.0 * std::log10 (energiaEm (soAcima, 0.3, 220.0) / energiaEm (soAcima, 0.3, 440.0));
            std::printf ("      Octaver, corte: sozinho deixa %.0f dB; com a oitava acima, a nota original fica %.0f dB abaixo dela\n", resto, original);
            verifica (resto < -80.0 && original < -20.0, "octaver: a tecla do meio corta o som direto (sozinha, silêncio; com uma oitava, só a oitava)");
        }

        // As teclas tocam-se ao ritmo: ligar e desligar a oitava acima a cada 50 ms não dá estalos.
        {
            std::vector<float> seno220 ((size_t) sr);
            for (size_t i = 0; i < seno220.size(); ++i)
                seno220[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
            auto maiorSalto = [] (const std::vector<float>& s, size_t de)
            {
                float m = 0.0f;
                for (size_t i = de + 1; i < s.size(); ++i)
                    m = std::max (m, std::abs (s[i] - s[i - 1]));
                return m;
            };
            auto toca = [&] (int alterna)   // alterna: de quantas em quantas amostras troca (0: sempre ligada)
            {
                fx::Octaver o;
                o.prepare (sr);
                Vozes v;
                v.nivelAcima = 1.0f;
                auto x = seno220;
                for (size_t pos = 0; pos < x.size(); pos += 64)
                {
                    v.acima = alterna == 0 || ((int) pos / alterna) % 2 == 1;
                    o.process (x.data() + pos, (int) juce::jmin ((size_t) 64, x.size() - pos), v);
                }
                return x;
            };
            const float saltoLigada = maiorSalto (toca (0), (size_t) (0.1 * sr));
            const float saltoDireto = maiorSalto (seno220, 0);
            const float saltoAlternando = maiorSalto (toca ((int) (0.05 * sr) / 64 * 64), (size_t) (0.1 * sr));
            std::printf ("      Octaver, oitava acima a ligar e desligar a cada 50 ms: maior salto %.4f (sempre ligada %.4f, sem pedal %.4f)\n",
                         saltoAlternando, saltoLigada, saltoDireto);
            verifica (saltoAlternando < 1.3f * std::max (saltoLigada, saltoDireto), "octaver: as teclas ligam e desligam as vozes sem estalos");

            // Depois de largar, os motores continuam a ouvir: voltar a carregar logo a seguir dá a
            // oitava de imediato (o detetor do Moderno já sabe a nota).
            fx::Octaver o;
            o.prepare (sr);
            Vozes v;
            v.nivelAcima = 1.0f;
            v.direto = 0.0f;
            v.modo = Mode::moderno;
            auto x = seno220;
            const size_t volta = (size_t) (0.7 * sr) / 64 * 64;
            for (size_t pos = 0; pos < x.size(); pos += 64)
            {
                v.acima = pos < (size_t) (0.5 * sr) || pos >= volta;
                o.process (x.data() + pos, (int) juce::jmin ((size_t) 64, x.size() - pos), v);
            }
            const double logo = rms (x, volta + (size_t) (0.007 * sr), volta + (size_t) (0.03 * sr));
            const double depois = rms (x, (size_t) (0.8 * sr), (size_t) (0.95 * sr));
            std::printf ("      Octaver Moderno, voltar a carregar 0,2 s depois: os primeiros 30 ms ficam a %.1f dB do resto\n",
                         juce::Decibels::gainToDecibels (logo / depois));
            verifica (logo > 0.5 * depois, "octaver: uma tecla carregada logo a seguir dá a oitava de imediato (os motores continuam a ouvir)");
        }

        // Atraso da oitava: quando chega a nota, depois de silêncio.
        bool atrasosBons = true;
        for (int m = 0; m < 2; ++m)
        {
            std::vector<float> entrada ((size_t) sr, 0.0f);
            const auto nota = notaGuitarra ({ 220.0 }, 0.5);
            std::copy (nota.begin(), nota.end(), entrada.begin() + (size_t) (0.2 * sr));
            const auto saida = oitava ((Mode) m, entrada);
            const double pico = rms (saida, (size_t) (0.4 * sr), (size_t) (0.5 * sr));
            size_t i = (size_t) (0.2 * sr);
            while (i < saida.size() && std::abs (saida[i]) < 0.25 * pico) ++i;
            const double ms = (i - 0.2 * sr) / sr * 1000.0;
            std::printf ("      Octaver %s: a oitava chega %.1f ms depois da nota\n", nomes[m], ms);
            atrasosBons = atrasosBons && ms < 5.0;
        }
        verifica (atrasosBons, "octaver: a oitava abaixo chega em menos de 5 ms (Clássico e Moderno)");

        // --- v0.31: as medidas do Octaver (a pesquisa de 30/11/2026) ---
        {
            std::printf ("      Octaver, medidas por modo:\n");
            const auto modos = modosOitava (true);
            const auto falhados = testeOitava::mede (sr, bloco, modos, objetivosOitava (modos));
            for (const auto& f : falhados)
                verifica (false, ("octaver, objetivo: " + f).toRawUTF8());
            verifica (falhados.empty(), "octaver: as medidas chegam aos objetivos exigidos (ataque, pureza, mistura, corpo, seguimento, ruído)");
        }

        // --- v0.31: outras taxas, presets antigos ---
        {
            // Outras taxas: as oitavas do Moderno saem certas de 22,05 a 192 kHz.
            bool taxas = true;
            juce::String t2;
            for (double taxa : { 22050.0, 44100.0, 96000.0, 192000.0 })
                for (int voz = 0; voz < 2; ++voz)
                {
                    fx::Octaver o;
                    o.prepare (taxa);
                    Vozes v;
                    v.modo = Mode::moderno;
                    v.direto = 0.0f;
                    (voz == 0 ? v.abaixo : v.acima) = true;
                    v.nivelAbaixo = v.nivelAcima = 1.0f;
                    std::vector<float> y ((size_t) (taxa * 1.0));
                    for (size_t i = 0; i < y.size(); ++i)
                    {
                        const double t = (double) i / taxa;
                        y[i] = (float) (0.1 * (std::sin (juce::MathConstants<double>::twoPi * 110.0 * t) + 0.5 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t + 1.0)));
                    }
                    for (size_t pos = 0; pos < y.size(); pos += 256)
                        o.process (y.data() + pos, (int) juce::jmin ((size_t) 256, y.size() - pos), v);
                    float clareza = 0.0f;
                    const float altura = tuner::PitchTracker::yin (y.data() + (int) (0.5 * taxa), (int) (0.1 * taxa), (int) (taxa / 30.0), taxa, clareza);
                    t2 << juce::String (taxa / 1000.0, 2) << " kHz: " << juce::String (altura, 1) << " Hz; ";
                    taxas = taxas && std::abs (altura - (voz == 0 ? 55.0f : 220.0f)) < 2.0f;
                }
            std::printf ("      Octaver Moderno noutras taxas (110 Hz, abaixo e acima): %s\n", t2.toRawUTF8());
            verifica (taxas, "octaver Moderno: as oitavas saem certas de 22,05 a 192 kHz");

            // Os presets até à v0.30 com o Natural (1), o Acordes (2) ou o Acordes rápido (3) abrem no Moderno.
            bool antigos = true;
            for (int antigo : { 1, 2, 3 })
            {
                BactoneProcessor p;
                auto estado = p.params.copyState();
                if (auto c = estado.getChildWithProperty ("id", "oct_mode"); c.isValid())
                    c.setProperty ("value", antigo, nullptr);
                juce::MemoryBlock bloco2;
                if (auto xml = estado.createXml())
                    juce::AudioProcessor::copyXmlToBinary (*xml, bloco2);
                p.setStateInformation (bloco2.getData(), (int) bloco2.getSize());
                antigos = antigos && (int) p.params.getRawParameterValue ("oct_mode")->load() == 1;
            }
            verifica (antigos, "octaver: os presets antigos com Natural, Acordes ou Acordes rápido abrem no Moderno");
        }
    }

    {
        // EQ gráfico de 5 bandas.
        {
            // Noise gate (v0.27, expansor): o ruído da placa (-85 dBFS) fica no fundo do range, uma
            // nota passa inteira, o fim de uma nota não faz o gate tremer, e medir o ruído dá o pico dele.
            fx::NoiseGate gate;
            gate.prepare (sr, bloco);
            juce::Random aleatorio (7);
            const float ruidoNivel = juce::Decibels::decibelsToGain (-85.0f);
            std::vector<float> ruido ((size_t) sr * 2);
            for (auto& v : ruido)
                v = ruidoNivel * (aleatorio.nextFloat() * 2.0f - 1.0f) * 1.7f;
            auto rmsDb = [] (const std::vector<float>& x, size_t de)
            {
                double soma = 0.0;
                for (size_t i = de; i < x.size(); ++i)
                    soma += (double) x[i] * x[i];
                return juce::Decibels::gainToDecibels (std::sqrt (soma / (double) (x.size() - de)), -200.0);
            };
            // Os ganhos que o gate dá a uma entrada (a guitarra limpa), amostra a amostra.
            auto ganhos = [&] (const std::vector<float>& x, const fx::NoiseGate::Ajustes& a)
            {
                fx::NoiseGate g;
                g.prepare (sr, bloco);
                std::vector<float> gs (x.size());
                for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                {
                    const int m = (int) juce::jmin ((size_t) bloco, x.size() - pos);
                    g.detect (x.data() + pos, m, a);
                    for (int i = 0; i < m; ++i)
                        gs[pos + (size_t) i] = g.gainAt (i);
                }
                return gs;
            };
            // O gate de antes (até à v0.26), para comparar: passa-alto de 100 Hz, pico com 20 ms,
            // abre no limiar e fecha 6 dB abaixo depois de 60 ms, fecho de 100 ms até -80 dB.
            auto ganhosAntigos = [&] (const std::vector<float>& x, float limiarDb)
            {
                const double rc = 1.0 / (2.0 * juce::MathConstants<double>::pi * 100.0);
                const float hpA = (float) (rc / (rc + 1.0 / sr)), decai = (float) std::exp (-1.0 / (0.020 * sr));
                const float abre = juce::Decibels::decibelsToGain (limiarDb), fecha = juce::Decibels::decibelsToGain (limiarDb - 6.0f);
                const float chao = juce::Decibels::decibelsToGain (-80.0f);
                const float kAbre = 1.0f - (float) std::exp (-1.0 / (0.0003 * sr)), kFecha = 1.0f - (float) std::exp (-6.9 / (0.1 * sr));
                float hpX = 0.0f, hpY = 0.0f, env = 0.0f, g = 1.0f;
                int hold = 0;
                bool aberto = true;
                std::vector<float> gs (x.size());
                for (size_t i = 0; i < x.size(); ++i)
                {
                    hpY = hpA * (hpY + x[i] - hpX);
                    hpX = x[i];
                    env = juce::jmax (std::abs (hpY), env * decai);
                    if (env >= abre) { aberto = true; hold = (int) (0.06 * sr); }
                    else if (env < fecha) { if (hold > 0) --hold; else aberto = false; }
                    const float alvo = aberto ? 1.0f : chao;
                    g += (alvo - g) * (alvo > g ? kAbre : kFecha);
                    gs[i] = g;
                }
                return gs;
            };
            auto aplica = [] (std::vector<float> x, const std::vector<float>& gs)
            {
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] *= gs[i];
                return x;
            };
            // Uma nota com 4 harmónicos que morre a 'dbPorS' (começa a -20 dBFS de pico).
            auto notaAMorrer = [&] (double hz, double segundos, double dbPorS, double tauFimMs = 0.0, double fimEm = 0.0)
            {
                std::vector<float> x ((size_t) (segundos * sr));
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double t = (double) i / sr;
                    double env = std::pow (10.0, (-20.0 - dbPorS * t) / 20.0);
                    if (tauFimMs > 0.0 && t > fimEm)
                        env *= std::exp (-(t - fimEm) / (tauFimMs * 0.001));
                    double v = 0.0;
                    for (int h = 1; h <= 4; ++h)
                        v += std::sin (juce::MathConstants<double>::twoPi * hz * h * t + h) / (h * 1.9);
                    x[i] = (float) (env * v);
                }
                return x;
            };
            auto somaRuido = [&] (std::vector<float> x)
            {
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] += ruido[i % ruido.size()];
                return x;
            };

            // Medir o ruído: o pico dele; com zumbido de 50 Hz por cima, acha-o e mede o ruído sem ele.
            gate.reset();
            gate.learn (1.0);
            for (size_t pos = 0; pos < ruido.size(); pos += (size_t) bloco)
                gate.record (ruido.data() + pos, (int) juce::jmin ((size_t) bloco, ruido.size() - pos));
            const auto medido = gate.takeLearned();
            const bool soUmaVez = ! gate.takeLearned().has_value();
            const float limiarSugerido = fx::NoiseGate::suggestedThreshold (medido ? medido->ruidoDb : -80.0f);

            fx::NoiseGate::Ajustes deOrigem;   // limiar -60, fecho 100 ms, range -70, 1:12, retenção 40 ms (v0.61)
            fx::NoiseGate::Ajustes medidoAj;
            medidoAj.limiarDb = limiarSugerido;
            const double antes = rmsDb (ruido, ruido.size() / 2);
            const double depois = rmsDb (aplica (ruido, ganhos (ruido, medidoAj)), ruido.size() / 2);
            fx::NoiseGate::Ajustes alto;
            alto.limiarDb = -50.0f;
            const double depoisAlto = rmsDb (aplica (ruido, ganhos (ruido, alto)), ruido.size() / 2);
            const double depoisOrigem = rmsDb (aplica (ruido, ganhos (ruido, deOrigem)), ruido.size() / 2);
            {
                juce::String varre;
                for (float margem : { 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f })
                {
                    fx::NoiseGate::Ajustes a;
                    a.limiarDb = (medido ? medido->ruidoDb : -80.0f) + margem;
                    varre << "+" << (int) margem << ": " << juce::String (rmsDb (aplica (ruido, ganhos (ruido, a)), ruido.size() / 2) - antes, 1) << " dB; ";
                }
                std::printf ("      Noise gate, o ruído com o limiar a N dB do pico medido: %s\n", varre.toRawUTF8());
            }

            const auto nota = seno (196.0, 1.0, 0.1f);   // -20 dBFS
            const double notaAntes = rmsDb (nota, nota.size() / 4), notaDepois = rmsDb (aplica (nota, ganhos (nota, deOrigem)), nota.size() / 4);

            // Uma nota que decai devagar de -20 até -100 dBFS, com o ruído por cima: o ganho passa
            // os -6 dB uma só vez.
            std::vector<float> decai ((size_t) (sr * 4));
            for (size_t i = 0; i < decai.size(); ++i)
                decai[i] = 0.1f * (float) std::pow (10.0, -4.0 * (double) i / (double) decai.size())
                               * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 196.0 * (double) i / sr)
                           + ruido[i % ruido.size()];
            int trocas = 0;
            {
                bool aberto = true;
                for (const float gv : ganhos (decai, deOrigem))
                    if ((gv > 0.5f) != aberto)
                    {
                        aberto = ! aberto;
                        ++trocas;
                    }
            }
            auto comZumbido = [&] (double hz)
            {
                auto x = ruido;
                for (size_t i = 0; i < x.size(); ++i)
                    for (int h = 1; h <= 4; ++h)
                        x[i] += juce::Decibels::decibelsToGain (-55.0f - 4.0f * (float) h)
                                    * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * h * (double) i / sr + h);
                return x;
            };
            const auto z50 = comZumbido (50.0), z60 = comZumbido (60.0);
            const auto m50 = fx::NoiseGate::analisa (z50.data(), (int) z50.size(), sr);
            const auto m60 = fx::NoiseGate::analisa (z60.data(), (int) z60.size(), sr);
            std::printf ("      Noise gate: ruído %.1f dBFS -> %.1f com o limiar sugerido (%.1f dB), %.1f com o limiar a -50, %.1f com o de origem (-60);"
                         " nota %.1f -> %.1f dBFS; trocas no fim de uma nota %d; ruído medido %.1f dBFS (zumbido %d)\n",
                         antes, depois, limiarSugerido, depoisAlto, depoisOrigem, notaAntes, notaDepois, trocas,
                         medido ? medido->ruidoDb : 0.0f, medido ? medido->zumbidoHz : -1);
            std::printf ("      Medir com zumbido: 50 Hz -> acha %d Hz, ruído %.1f dBFS; 60 Hz -> acha %d Hz, ruído %.1f dBFS\n",
                         m50.zumbidoHz, m50.ruidoDb, m60.zumbidoHz, m60.ruidoDb);
            const double fundo = antes + (double) fx::NoiseGate::defaultRangeDb;   // v0.61: -70 dB (eram -40)
            verifica (std::abs (depois - fundo) < 2.0 && std::abs (depoisAlto - fundo) < 1.0,
                      "noise gate: em silêncio o ruído fica no fundo do range (-70 dB), com o limiar sugerido ao medir");
            verifica (std::abs (notaDepois - notaAntes) < 0.1, "noise gate: uma nota passa inteira");
            verifica (trocas == 1, "noise gate: o fim de uma nota fecha-o uma vez, sem tremer");
            verifica (medido.has_value() && medido->ruidoDb > -85.0f && medido->ruidoDb < -70.0f && medido->zumbidoHz == 0 && soUmaVez,
                      "noise gate: medir o ruído dá o pico dele (uma vez) e não inventa zumbido");
            verifica (m50.zumbidoHz == 50 && m60.zumbidoHz == 60 && m50.ruidoDb < -68.0f && m60.ruidoDb < -68.0f,
                      "medir o ruído: acha o zumbido de 50 ou 60 Hz e mede o ruído sem ele");

            // Nota longa a morrer (12 dB/s, de -20 dBFS até ao ruído), com o limiar de origem: quando
            // deixa de se ouvir (a nota, à saída, abaixo do ruído que se ouviria sem gate) e a que
            // velocidade desce no fim, com o gate novo e com o de antes.
            {
                const double dbPorS = 12.0;
                const auto limpa = notaAMorrer (196.0, 6.5, dbPorS);
                const auto entrada = somaRuido (limpa);
                const double ruidoRms = rmsDb (ruido, 0);
                auto fimEDescida = [&] (const std::vector<float>& saidaNota, double* descidaMax)
                {
                    const size_t w = (size_t) (0.01 * sr);
                    double anterior = 0.0, fim = 0.0;
                    *descidaMax = 0.0;
                    for (size_t de = 0; de + w <= saidaNota.size(); de += w)
                    {
                        double s = 0.0;
                        for (size_t i = de; i < de + w; ++i)
                            s += (double) saidaNota[i] * saidaNota[i];
                        const double db = 10.0 * std::log10 (s / (double) w + 1.0e-30);
                        if (de > 0 && db > ruidoRms)
                            *descidaMax = juce::jmax (*descidaMax, (anterior - db) / 0.01);
                        if (db >= ruidoRms)
                            fim = (double) (de + w) / sr;
                        anterior = db;
                    }
                    return fim;
                };
                double dSem = 0.0, dNovo = 0.0, dAntigo = 0.0;
                const double fimSem = fimEDescida (limpa, &dSem);
                const double fimNovo = fimEDescida (aplica (limpa, ganhos (entrada, deOrigem)), &dNovo);
                const double fimAntigo = fimEDescida (aplica (limpa, ganhosAntigos (entrada, -60.0f)), &dAntigo);
                fx::NoiseGate::Ajustes suave = deOrigem;
                suave.razao = 2.0f;
                double dSuave = 0.0;
                const double fimSuave = fimEDescida (aplica (limpa, ganhos (entrada, suave)), &dSuave);
                fx::NoiseGate::Ajustes medidoNota = deOrigem;
                medidoNota.limiarDb = limiarSugerido;
                double dM = 0.0, dMA = 0.0;
                const double fimMedido = fimEDescida (aplica (limpa, ganhos (entrada, medidoNota)), &dM);
                const double fimMedidoAntigo = fimEDescida (aplica (limpa, ganhosAntigos (entrada, (medido ? medido->ruidoDb : -80.0f) + 10.0f)), &dMA);
                // E com a razão 1:8 (o limiar medido fica mais baixo, perto do de antes).
                fx::NoiseGate::Ajustes medido8 = medidoNota;
                medido8.razao = 8.0f;
                medido8.limiarDb = fx::NoiseGate::suggestedThreshold (medido ? medido->ruidoDb : -80.0f, medido8.rangeDb, 8.0f);
                double dM8 = 0.0;
                const double fimMedido8 = fimEDescida (aplica (limpa, ganhos (entrada, medido8)), &dM8);
                const double ruido8 = rmsDb (aplica (ruido, ganhos (ruido, medido8)), ruido.size() / 2) - rmsDb (ruido, ruido.size() / 2);
                std::printf ("      Noise gate, a mesma nota com o limiar de \"Medir o ruído\": ouve-se até %.2f s com o gate novo (limiar %.1f), %.2f s com o de antes (%.1f);"
                             " a descer no máximo %.0f e %.0f dB/s; com 1:8 (limiar %.1f) %.2f s, %.0f dB/s, o ruído %.1f dB\n", fimMedido, limiarSugerido, fimMedidoAntigo,
                             (medido ? medido->ruidoDb : -80.0f) + 10.0f, dM, dMA, medido8.limiarDb, fimMedido8, dM8, ruido8);
                std::printf ("      Noise gate, nota longa a morrer a %.0f dB/s (limiar -60): ouve-se até %.2f s sem gate, %.2f s com o gate novo"
                             " (1:2: %.2f s), %.2f s com o de antes; a descer no fim, no máximo %.0f dB/s (novo), %.0f (1:2), %.0f (antes)\n",
                             dbPorS, fimSem, fimNovo, fimSuave, fimAntigo, dNovo, dSuave, dAntigo);
                verifica (fimNovo > fimAntigo + 0.25 && fimSuave > fimNovo, "noise gate: uma nota longa ouve-se mais tempo do que com o gate de antes (mais ainda com 1:2)");
                verifica (dNovo < 100.0 && dAntigo > 5.0 * dNovo,
                          "noise gate: uma nota longa desce suave no fim (menos de 100 dB/s), sem o corte do gate de antes");
            }

            // Palm mutes: golpes de 80 ms num Mi grave, abafados em ~4 ms; o gate fecha depressa
            // (sem esperar a retenção) e sem estalos (o ganho em rampa, amostra a amostra).
            {
                const int golpes = 8;
                const double periodo = 0.2, duracao = 0.08;
                std::vector<float> limpa ((size_t) (golpes * periodo * sr + 0.3 * sr), 0.0f);
                for (int k = 0; k < golpes; ++k)
                {
                    const auto g = notaAMorrer (82.41, periodo, 6.0, 4.0, duracao);
                    std::copy (g.begin(), g.end(), limpa.begin() + (size_t) (k * periodo * sr));
                }
                const auto entrada = somaRuido (limpa);
                // Conta-se a partir de quando a guitarra (crua) desce abaixo do fecho do gate (8 dB
                // abaixo do limiar): antes disso nenhum gate a pode distinguir de uma nota.
                const float fechoLin = juce::Decibels::decibelsToGain (deOrigem.limiarDb - fx::NoiseGate::hysteresisDb);
                double abafarAteFecho = 0.0;
                auto fechos = [&] (const std::vector<float>& gs, double limite, double* pior)
                {
                    *pior = 0.0;
                    for (int k = 0; k < golpes; ++k)
                    {
                        size_t abafa = (size_t) ((k * periodo + duracao) * sr);
                        const size_t inicio = abafa;
                        auto picoA = [&] (size_t de) { float m = 0.0f; for (size_t j = de; j < de + (size_t) (0.005 * sr) && j < limpa.size(); ++j) m = juce::jmax (m, std::abs (limpa[j])); return m; };
                        while (abafa < limpa.size() && picoA (abafa) >= fechoLin)
                            ++abafa;
                        abafarAteFecho = (double) (abafa - inicio) / sr * 1000.0;
                        size_t i = abafa;
                        while (i < gs.size() && juce::Decibels::gainToDecibels (gs[i], -200.0f) > limite)
                            ++i;
                        *pior = juce::jmax (*pior, (double) (i - abafa) / sr * 1000.0);
                    }
                };
                const auto gs = ganhos (entrada, deOrigem), gsAntigo = ganhosAntigos (entrada, -60.0f);
                double fecha20 = 0.0, fechaFundo = 0.0, fecha20Antigo = 0.0, fechaFundoAntigo = 0.0;
                fechos (gs, -20.0, &fecha20);
                // v0.61: o range de origem passou de -40 para -70 dB. Mede-se até aos -37 de sempre (o
                // que falta até ao fundo desce a 60 dB/s ou mais, sem se ouvir) e, à parte, até ao fundo.
                double fechaRange = 0.0;
                fechos (gs, -37.0, &fechaFundo);
                fechos (gs, deOrigem.rangeDb + 3.0, &fechaRange);
                fechos (gsAntigo, -20.0, &fecha20Antigo);
                fechos (gsAntigo, -37.0, &fechaFundoAntigo);
                // Estalos: o maior salto do ganho de uma amostra para a outra, e os agudos (acima de
                // 6 kHz) da nota limpa com e sem o gate.
                float salto = 0.0f;
                for (size_t i = 1; i < gs.size(); ++i)
                    salto = juce::jmax (salto, std::abs (gs[i] - gs[i - 1]));
                auto agudos = [&] (const std::vector<float>& x)
                {
                    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                    const float k = (float) (1.0 / (1.0 + 2.0 * juce::MathConstants<double>::pi * 6000.0 / sr));
                    double s = 0.0;
                    for (const float v : x)
                    {
                        y1 = k * (y1 + v - x1); x1 = v;
                        y2 = k * (y2 + y1 - x2); x2 = y1;
                        s += (double) y2 * y2;
                    }
                    return 10.0 * std::log10 (s / (double) x.size() + 1.0e-30);
                };
                const double agudosSem = agudos (limpa), agudosCom = agudos (aplica (limpa, gs));
                std::printf ("      Noise gate, palm mutes (a guitarra passa o fecho %.1f ms depois de abafar): fecha até -20 dB em %.1f ms, até -37 dB"
                             " em %.1f ms e até ao range em %.1f ms (o de antes: %.1f e %.1f ms, sem fechar entre golpes); maior salto do ganho %.4f por amostra;"
                             " agudos da nota %.1f dB sem gate, %.1f dB com ele\n",
                             abafarAteFecho, fecha20, fechaFundo, fechaRange, fecha20Antigo, fechaFundoAntigo, salto, agudosSem, agudosCom);
                verifica (fecha20 <= 30.0 && fechaFundo <= 45.0, "noise gate: depois de um palm mute fecha em 30 ms ou menos");
                verifica (salto < 0.12f && agudosCom < agudosSem + 0.5, "noise gate: sem estalos (o ganho muda em rampa, não junta agudos)");
            }

            // Filtro de zumbido (v0.64, cancelador): o zumbido da corrente sai e fica só o ruído de fundo.
            {
                fx::HumFilter filtro;
                filtro.prepare (sr);
                auto x = z50;
                for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                    filtro.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), 50);
                const double zAntes = rmsDb (z50, z50.size() / 2), zDepois = rmsDb (x, x.size() / 2);
                auto desligado = z50;
                fx::HumFilter f0;
                f0.prepare (sr);
                f0.process (desligado.data(), (int) desligado.size(), 0);
                std::printf ("      Filtro de zumbido: ruído com zumbido %.1f -> %.1f dBFS (só ruído: %.1f)\n", zAntes, zDepois, antes);
                verifica (zDepois < zAntes - 15.0 && zDepois < antes + 1.5, "filtro de zumbido: o zumbido da corrente sai (fica só o ruído de fundo)");
                verifica (desligado == z50, "filtro de zumbido: desligado não mexe no som");

                // Um som forte e parado desde o início (um seno de -13 dBFS a 3001 Hz, a 1 Hz do 60.º
                // harmónico de 50 Hz): o detetor não o pode tomar por zumbido. Antes do teto, o
                // cancelador aprendia-o e punha -54 dB de lixo à volta (o teste do aliasing via-o).
                std::vector<float> seno ((size_t) (3.0 * sr));
                for (size_t i = 0; i < seno.size(); ++i)
                    seno[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 3001.0 * (double) i / sr);
                auto senoFiltrado = seno;
                fx::HumFilter fs;
                fs.prepare (sr);
                for (size_t pos = 0; pos < senoFiltrado.size(); pos += (size_t) bloco)
                    fs.process (senoFiltrado.data() + pos, (int) juce::jmin ((size_t) bloco, senoFiltrado.size() - pos), 50);
                verifica (senoFiltrado == seno, "filtro de zumbido: um som forte e parado (desde o início) não passa por zumbido");
            }

            // Filtro de zumbido com notas: um zumbido como o de umas bobinas simples (60 harmónicos,
            // os ímpares mais fortes, a corrente a mexer ±0,01 Hz), chiado e uma frase com pausas.
            // As notas passam intactas (sem zumbido, o filtro não lhes mexe), nas pausas o zumbido
            // desce pelo menos 20 dB, a tocar não fica pior, e a frequência segue a da corrente.
            {
                const int n = (int) (12.0 * sr);
                std::vector<float> zumbido ((size_t) n), chiado ((size_t) n), notas ((size_t) n, 0.0f);
                std::vector<char> toca ((size_t) n, 0);
                juce::Random acasoZ (5);
                double fase = 0.0;
                std::vector<double> fFim;
                for (int i = 0; i < n; ++i)
                {
                    const double t = i / sr, f = 50.012 + 0.01 * std::sin (juce::MathConstants<double>::twoPi * t / 20.0);
                    fase += juce::MathConstants<double>::twoPi * f / sr;
                    double z = 0.0;
                    for (int h = 1; h <= 60; ++h)
                        z += juce::Decibels::decibelsToGain (-62.0 - 0.3 * h + (h % 2 == 1 ? 6.0 : 0.0)) * std::sin (h * fase + 0.7 * h * h);
                    zumbido[(size_t) i] = (float) z;
                    chiado[(size_t) i] = juce::Decibels::decibelsToGain (-95.0f) * 1.7f * (acasoZ.nextFloat() * 2.0f - 1.0f);
                    if (i == n - 1)
                        fFim.push_back (f);
                }
                // Lá (110 Hz) aos 3 s, Ré (146,8 Hz) aos 5,5 s e um acorde (Mi, Sol, Si) aos 8 s, 1,5 s cada.
                const std::vector<std::pair<double, std::vector<double>>> frase = { { 3.0, { 110.0 } }, { 5.5, { 146.8 } }, { 8.0, { 82.4, 196.0, 246.9 } } };
                for (const auto& [ini, fs] : frase)
                    for (int i = (int) (ini * sr); i < (int) ((ini + 1.5) * sr); ++i)
                    {
                        const double t = i / sr - ini, env = 0.2 * std::exp (-t / 0.6) * juce::jmin (1.0, t / 0.002);
                        double v = 0.0;
                        for (const double f : fs)
                            for (int h = 1; h <= 8; ++h)
                                v += std::sin (juce::MathConstants<double>::twoPi * f * h * t + h) / (h * fs.size());
                        notas[(size_t) i] = (float) (env * v);
                        toca[(size_t) i] = 1;
                    }
                auto corre = [&] (bool comZ, bool comNotas, double* freq)
                {
                    std::vector<float> x ((size_t) n);
                    for (int i = 0; i < n; ++i)
                        x[(size_t) i] = chiado[(size_t) i] + (comZ ? zumbido[(size_t) i] : 0.0f) + (comNotas ? notas[(size_t) i] : 0.0f);
                    fx::HumFilter fz;
                    fz.prepare (sr);
                    for (int pos = 0; pos < n; pos += bloco)
                        fz.process (x.data() + pos, juce::jmin (bloco, n - pos), 50);
                    if (freq != nullptr)
                        *freq = fz.frequency();
                    return x;
                };
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                double freq = 0.0;
                const auto semZ = corre (false, true, nullptr), comZ = corre (true, true, &freq);
                const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 2.0;
                // Energias (dB) da diferença, nas notas, nas pausas (depois dos primeiros 2 s, a aprender) e no fim das notas.
                auto energia = [&] (auto valor, int qual)
                {
                    double s = 0.0;
                    int m = 0;
                    for (int i = (int) (2.0 * sr); i < n; ++i)
                        if ((qual == 1 && toca[(size_t) i]) || (qual == 0 && ! toca[(size_t) i] && ! toca[(size_t) juce::jmax (0, i - (int) (0.4 * sr))]))
                        {
                            const double v = valor (i);
                            s += v * v;
                            ++m;
                        }
                    return 10.0 * std::log10 (s / juce::jmax (1, m) + 1.0e-30);
                };
                const double estrago = energia ([&] (int i) { return semZ[(size_t) i] - notas[(size_t) i] - chiado[(size_t) i]; }, 1)
                                     - energia ([&] (int i) { return notas[(size_t) i]; }, 1);
                const double zPausa = energia ([&] (int i) { return zumbido[(size_t) i]; }, 0);
                const double rPausa = energia ([&] (int i) { return comZ[(size_t) i] - notas[(size_t) i] - chiado[(size_t) i]; }, 0);
                const double zToca = energia ([&] (int i) { return zumbido[(size_t) i]; }, 1);
                const double rToca = energia ([&] (int i) { return comZ[(size_t) i] - notas[(size_t) i] - chiado[(size_t) i]; }, 1);
                std::printf ("      Filtro de zumbido, frase com pausas: o que muda nas notas %.1f dB abaixo delas; zumbido nas pausas %.1f -> %.1f dBFS,"
                             " a tocar %.1f -> %.1f dBFS; frequência %.4f Hz (a da corrente %.4f); %.1f ms por 12 s de áudio\n",
                             estrago, zPausa, rPausa, zToca, rToca, freq, fFim[0], ms);
                verifica (estrago < -60.0, "filtro de zumbido: as notas passam intactas (aprende só com a guitarra parada)");
                verifica (rPausa < zPausa - 20.0, "filtro de zumbido: nas pausas o zumbido desce pelo menos 20 dB (todos os harmónicos até aos 5 kHz)");
                verifica (rToca < zToca, "filtro de zumbido: a tocar o zumbido não fica pior");
                verifica (std::abs (freq - fFim[0]) < 0.005, "filtro de zumbido: segue a frequência da corrente");
            }

            // Redução de chiado com o gate aberto: uma nota fraca (10 dB acima do limiar) com chiado
            // por cima sai com muito menos chiado nos agudos; uma nota forte passa igual.
            {
                auto chiadoAcimaDe5k = [&] (float nivelNotaDb, float reducao, double* notaDb)
                {
                    fx::NoiseGate g2;
                    g2.prepare (sr, bloco);
                    const float a = juce::Decibels::decibelsToGain (nivelNotaDb);
                    std::vector<float> entrada ((size_t) sr * 2), saida;
                    for (size_t i = 0; i < entrada.size(); ++i)
                        entrada[i] = a * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 196.0 * (double) i / sr);
                    // À saída do amp: a nota e chiado forte (o modelo subiu-o), aqui a -50 dBFS.
                    juce::Random r2 (11);
                    saida = entrada;
                    std::vector<float> chiado (entrada.size());
                    for (auto& v : chiado)
                        v = juce::Decibels::decibelsToGain (-50.0f) * (r2.nextFloat() * 2.0f - 1.0f) * 1.7f;
                    for (size_t i = 0; i < saida.size(); ++i)
                        saida[i] += chiado[i];
                    for (size_t pos = 0; pos < entrada.size(); pos += (size_t) bloco)
                    {
                        const int m = (int) juce::jmin ((size_t) bloco, entrada.size() - pos);
                        g2.detect (entrada.data() + pos, m, true, -60.0f, 100.0f, reducao);
                        g2.apply (saida.data() + pos, m);
                    }
                    // A energia acima de 5 kHz (passa-alto simples, duas vezes) na segunda metade.
                    double soma = 0.0, somaNota = 0.0;
                    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                    const float k = (float) (1.0 / (1.0 + 2.0 * juce::MathConstants<double>::pi * 5000.0 / sr));
                    for (size_t i = 0; i < saida.size(); ++i)
                    {
                        y1 = k * (y1 + saida[i] - x1); x1 = saida[i];
                        y2 = k * (y2 + y1 - x2); x2 = y1;
                        if (i >= saida.size() / 2)
                        {
                            soma += (double) y2 * y2;
                            somaNota += (double) saida[i] * saida[i];
                        }
                    }
                    if (notaDb != nullptr)
                        *notaDb = 10.0 * std::log10 (somaNota / (double) (saida.size() / 2) + 1.0e-30);
                    return 10.0 * std::log10 (soma / (double) (saida.size() / 2) + 1.0e-30);
                };
                double notaFracaSem = 0.0, notaFracaCom = 0.0, notaForteSem = 0.0, notaForteCom = 0.0;
                const double fracaSem = chiadoAcimaDe5k (-50.0f, 0.0f, &notaFracaSem), fracaCom = chiadoAcimaDe5k (-50.0f, 0.6f, &notaFracaCom);
                const double forteSem = chiadoAcimaDe5k (-12.0f, 0.0f, &notaForteSem), forteCom = chiadoAcimaDe5k (-12.0f, 0.6f, &notaForteCom);
                std::printf ("      Redução de chiado (60%%): nota fraca, chiado acima de 5 kHz %.1f -> %.1f dB; nota forte %.1f -> %.1f dB (a nota: %.2f -> %.2f dB)\n",
                             fracaSem, fracaCom, forteSem, forteCom, notaForteSem, notaForteCom);
                verifica (fracaCom < fracaSem - 8.0, "redução de chiado: com a nota a morrer, o chiado dos agudos desce bastante (gate aberto)");
                verifica (std::abs (forteCom - forteSem) < 0.5 && std::abs (notaForteCom - notaForteSem) < 0.1,
                          "redução de chiado: com a nota forte não mexe no som");
            }

            // v0.68: a redução de chiado com um amp de ganho alto. A guitarra (a chave do gate) morre
            // 10 dB por segundo, mas à saída do amp a nota continua forte e cheia de agudos (comprimida
            // pela distorção). Antes o corte seguia só a guitarra e abafava a nota que ainda soava; agora
            // olha também para os agudos à saída contra os do chiado (aprendidos com o gate fechado).
            {
                struct Resultado { double perdaNota = 0.0, chiadoFraca = 0.0, chiadoFracaSem = 0.0; };
                auto mede = [&] (float reducao, bool seguirSaida)
                {
                    Resultado r;
                    const int n = (int) (sr * 6.0), ini = (int) sr;   // 1 s só com chiado, depois a nota
                    std::vector<float> di ((size_t) n), saida ((size_t) n), soNota ((size_t) n);
                    juce::Random rr (5);
                    float lp1 = 0.0f, lp2 = 0.0f;
                    const float kLp = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 5000.0f / (float) sr);
                    for (int i = 0; i < n; ++i)
                    {
                        const double t = (i - ini) / sr;
                        const float a = i < ini ? 0.0f : juce::Decibels::decibelsToGain ((float) (-12.0 - 10.0 * t));
                        const float x = a * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * t);
                        di[(size_t) i] = x + 3.0e-5f * (rr.nextFloat() * 2.0f - 1.0f);
                        const float nota = 0.3f * std::tanh (30000.0f * x);   // ~90 dB de ganho: satura até ao fim
                        lp1 += kLp * (nota - lp1);   // a coluna (um passa-baixo de 5 kHz)
                        const float chiado = juce::Decibels::decibelsToGain (-50.0f) * 1.7f * (rr.nextFloat() * 2.0f - 1.0f);
                        lp2 += kLp * (chiado - lp2);
                        soNota[(size_t) i] = lp1;
                        saida[(size_t) i] = lp1 + lp2;
                    }
                    auto processa = [&] (std::vector<float> s, float red)
                    {
                        fx::NoiseGate g2;
                        g2.prepare (sr, bloco);
                        g2.seguirSaida = seguirSaida;
                        for (int pos = 0; pos < n; pos += bloco)
                        {
                            const int m = juce::jmin (bloco, n - pos);
                            g2.detect (di.data() + pos, m, true, -60.0f, 100.0f, red);
                            g2.apply (s.data() + pos, m);
                        }
                        return s;
                    };
                    // A energia acima de 3 kHz entre dois tempos (s depois do início da nota).
                    auto agudos = [&] (const std::vector<float>& s, double de, double ate)
                    {
                        float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                        const float k = (float) (1.0 / (1.0 + 2.0 * juce::MathConstants<double>::pi * 3000.0 / sr));
                        double soma = 0.0;
                        int m = 0;
                        for (int i = 0; i < n; ++i)
                        {
                            y1 = k * (y1 + s[(size_t) i] - x1); x1 = s[(size_t) i];
                            y2 = k * (y2 + y1 - x2); x2 = y1;
                            if (i >= ini + (int) (de * sr) && i < ini + (int) (ate * sr))
                            {
                                soma += (double) y2 * y2;
                                ++m;
                            }
                        }
                        return 10.0 * std::log10 (soma / juce::jmax (1, m) + 1.0e-30);
                    };
                    const auto sem = processa (saida, 0.0f), com = processa (saida, reducao);
                    // O fim da nota, ainda forte à saída (a guitarra de -47 a -62 dBFS): quanto dos agudos se perdeu.
                    r.perdaNota = agudos (com, 3.5, 5.0) - agudos (sem, 3.5, 5.0);
                    // E o chiado com uma nota limpa e fraca (só a fundamental, sem agudos), depois de o
                    // gate ter estado fechado: tem de continuar a sair.
                    std::vector<float> fraca ((size_t) n);
                    juce::Random rf (7);
                    for (int i = 0; i < n; ++i)
                    {
                        const double t = (i - ini) / sr;
                        const float a = i < ini ? 0.0f : juce::Decibels::decibelsToGain (-50.0f);
                        di[(size_t) i] = a * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * t) + 3.0e-5f * (rf.nextFloat() * 2.0f - 1.0f);
                        fraca[(size_t) i] = di[(size_t) i] + juce::Decibels::decibelsToGain (-50.0f) * 1.7f * (rf.nextFloat() * 2.0f - 1.0f);
                    }
                    r.chiadoFracaSem = agudos (processa (fraca, 0.0f), 2.0, 5.0);
                    r.chiadoFraca = agudos (processa (fraca, reducao), 2.0, 5.0);
                    return r;
                };
                const auto antes = mede (0.6f, false), r = mede (0.6f, true);
                const auto antesMax = mede (1.0f, false), rMax = mede (1.0f, true);
                std::printf ("      Redução de chiado com ganho alto, agudos da nota que ainda soa: a 60%% %+.1f dB (até à v0.67 %+.1f),"
                             " a 100%% %+.1f dB (até à v0.67 %+.1f)\n", r.perdaNota, antes.perdaNota, rMax.perdaNota, antesMax.perdaNota);
                std::printf ("      Nota limpa e fraca depois de uma pausa, chiado acima de 3 kHz %.1f dB -> a 60%% %.1f (v0.67 %.1f), a 100%% %.1f (v0.67 %.1f)\n",
                             r.chiadoFracaSem, r.chiadoFraca, antes.chiadoFraca, rMax.chiadoFraca, antesMax.chiadoFraca);
                verifica (r.perdaNota > -0.5 && rMax.perdaNota > -0.5, "redução de chiado: com ganho alto não abafa a nota que ainda soa forte à saída (a v0.67 tirava até 5 dB dos agudos)");
                verifica (rMax.chiadoFraca < rMax.chiadoFracaSem - 10.0, "redução de chiado: a 100 %, depois de uma pausa, uma nota limpa e fraca perde o chiado");
                verifica (r.chiadoFraca < r.chiadoFracaSem - 6.0, "redução de chiado: depois de uma pausa, uma nota limpa e fraca continua a perder o chiado");
            }

            // No plugin, por omissão: o chiado de um fuzz sobre o ruído da placa sai com o gate.
            auto saidaRuido = [&] (bool gateLigado)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "fuzz_on", 1.0f);
                if (! gateLigado)
                    liga (p, "gate_on", 0.0f);
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, (int) ruido.size());
                juce::MidiBuffer midi;
                buf.clear();
                buf.copyFrom (0, 0, ruido.data(), (int) ruido.size());
                for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, buf.getNumSamples() - pos));
                    p.processBlock (b, midi);
                }
                return juce::Decibels::gainToDecibels (buf.getRMSLevel (0, buf.getNumSamples() / 2, buf.getNumSamples() / 2), -200.0f);
            };
            const float semGate = saidaRuido (false), comGate = saidaRuido (true);
            std::printf ("      Noise gate no plugin (fuzz sobre -85 dBFS de ruído): sem gate %.1f dBFS, com o gate de origem %.1f dBFS\n", semGate, comGate);
            verifica (comGate < semGate - 60.0f, "noise gate: vem ligado e tira o chiado dos pedais e do amp (até ao range, -70 dB)");
            testaGateAuto (sr, bloco);
            testaRuidoNoProcessador (sr, bloco);
            testeBotoesAMeio();
            testeSemFuzz (sr, bloco);
            testeSemFlanger (sr, bloco);
            testaPedaisNovos (sr, bloco);
            testaOverdrive (sr, bloco);
            testaCapturaOd (sr, bloco);
            testaPainelOd (sr, bloco);
            testaConcerto (sr, bloco, 4.0, 1);
            testaVolumes (sr, bloco);
            testaEstalos (sr, bloco, false);
            testaBoostMais (sr, bloco);
        }

        {
            // A versão no cabeçalho do Palco: "0.23 · 28/11/2026 · <commit>".
            const auto v = stage::versaoDoPrograma();
            std::printf ("      Versão no ecrã: %s\n", v.toRawUTF8());
            verifica (v.startsWith (juce::String (JucePlugin_VersionString).upToLastOccurrenceOf (".", false, false))
                          && v.matchesWildcard ("*/*/20*", false),
                      "Palco: o cabeçalho mostra a versão e o dia em que se compilou");
        }

        {
            // O registo: só escreve depois de ligado, com a data em cada linha, e não cresce sem fim.
            const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste registo.txt");
            f.deleteFile();
            registo::escreve ("antes de ligar");
            const bool caladoAntes = ! f.exists() && ! registo::ligado();
            registo::ligaEm (f);
            registo::escreve ("primeira linha");
            registo::escreve ("segunda linha");
            const auto linhas = juce::StringArray::fromLines (f.loadFileAsString().trim());
            const bool duas = linhas.size() == 2 && linhas[0].endsWith ("  primeira linha") && linhas[0].matchesWildcard ("20??-??-?? ??:??:??  *", false);
            for (int i = 0; i < 6000; ++i)
                registo::escreve ("linha comprida para encher o ficheiro " + juce::String (i) + " ............................................");
            const bool limitado = f.getSize() < registo::tamanhoMaximo + 4096 && f.loadFileAsString().contains (" 5999 ");
            registo::desliga();
            f.deleteFile();
            std::printf ("      Registo: calado antes de ligar %d, duas linhas com data %d, limitado %d\n", (int) caladoAntes, (int) duas, (int) limitado);
            verifica (caladoAntes && duas && limitado, "registo: escreve só depois de ligado, com a data, e fica com a parte mais recente");

            // A versão publicada: lê o versao.txt e só avisa se for mais nova do que uma versão numerada.
            const auto pub = atualizacao::le ("numero=9\nversao=0.23\ncommit=abc1234\nlixo\n");
            const auto estragado = atualizacao::le ("<html>erro 404</html>\nnumero=12abc");
            verifica (pub.numero == 9 && pub.versao == "0.23" && pub.commit == "abc1234" && estragado.numero == 0
                          && atualizacao::haNova (8, pub) && ! atualizacao::haNova (9, pub) && ! atualizacao::haNova (10, pub)
                          && ! atualizacao::haNova (0, pub) && ! atualizacao::haNova (8, estragado),
                      "versão nova: lê o número publicado e só avisa quando é maior (nunca numa compilação à mão)");
        }

        {
            // A atualização sem sair do programa (Atualizar.h): o versao.txt com o sha256, o SHA-256,
            // o zip (sem «..», com o Tonedraw.exe), extrair, a descarga inteira (por file://), o
            // script com caminhos com espaços, acentos e plicas, e o resultado ao voltar a abrir.
            using namespace atualizacao;
            const auto shaAbc = juce::String ("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
            const auto comSha = le ("numero=12\nversao=0.28.0\ncommit=abc1234\nsha256=" + shaAbc.toUpperCase() + "\n");
            const auto semSha = le ("numero=11\nversao=0.27.0\ncommit=abc1234\n");
            const auto shaMau = le ("numero=12\nsha256=xyz" + shaAbc.substring (3) + "\n");
            verifica (comSha.sha256 == shaAbc && semSha.sha256.isEmpty() && shaMau.sha256.isEmpty() && comSha.numero == 12,
                      "atualizar: o versao.txt traz o sha256 do zip (64 hexadecimais; sem ele ou estragado fica vazio)");
           #if JUCE_WINDOWS
            const bool decide = podeAtualizarAqui (comSha, true) && ! podeAtualizarAqui (comSha, false) && ! podeAtualizarAqui (semSha, true);
           #else
            const bool decide = ! podeAtualizarAqui (comSha, true);   // o zip é só para Windows
           #endif
            verifica (decide, "atualizar: só no programa para Windows e com o sha256 publicado (senão abre o site)");

            const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste atualizar");
            pasta.deleteRecursively();
            pasta.createDirectory();
            const auto abc = pasta.getChildFile ("abc.txt");
            abc.replaceWithText ("abc");
            verifica (sha256De (abc) == shaAbc && confereSha256 (abc, shaAbc) && confereSha256 (abc, shaAbc.toUpperCase())
                          && ! confereSha256 (abc, shaAbc.replace ("ba78", "ba79")) && ! confereSha256 (abc, {}),
                      "atualizar: confere o SHA-256 do zip (certo e errado)");

            // Zips feitos aqui: o bom (como o do montar-zip.ps1) e os que se recusam.
            auto fazZip = [&] (const juce::String& nome, std::vector<std::pair<juce::String, juce::String>> entradas)
            {
                juce::ZipFile::Builder b;
                for (auto& [caminho, texto] : entradas)
                    b.addEntry (new juce::MemoryInputStream (texto.toRawUTF8(), texto.getNumBytesAsUTF8(), true), 6, caminho, juce::Time::getCurrentTime());
                const auto f = pasta.getChildFile (nome);
                f.deleteFile();
                juce::FileOutputStream saida (f);
                b.writeToStream (saida, nullptr);
                return f;
            };
            const auto bom = fazZip ("bom.zip", { { "Tonedraw/Tonedraw.exe", "programa novo" },
                                                  { "Tonedraw/Tonedraw-NAM-AVX2.dll", "motor" },
                                                  { "Tonedraw/Tonedraw.vst3/Contents/x86_64-win/Tonedraw.vst3", "plugin" },
                                                  { "Tonedraw/LEIA-ME.txt", "leia-me" } });
            const auto fuga = fazZip ("fuga.zip", { { "Tonedraw/Tonedraw.exe", "x" }, { "Tonedraw/../../fora.txt", "mau" } });
            const auto fugaBarras = fazZip ("fuga2.zip", { { "Tonedraw/Tonedraw.exe", "x" }, { "Tonedraw\\..\\fora.txt", "mau" } });
            const auto semExe = fazZip ("semexe.zip", { { "Tonedraw/LEIA-ME.txt", "x" } });
            const auto lixo = pasta.getChildFile ("lixo.zip");
            lixo.replaceWithText ("<html>404</html>");
            verifica (confereZip (bom).isEmpty() && confereZip (fuga).isNotEmpty() && confereZip (fugaBarras).isNotEmpty()
                          && confereZip (semExe).isNotEmpty() && confereZip (lixo).isNotEmpty()
                          && ! caminhoSeguro ("/etc/passwd") && ! caminhoSeguro ("C:/Windows/x") && ! caminhoSeguro ("a/../../b")
                          && caminhoSeguro ("Tonedraw/Tonedraw.vst3/Contents/x.dll") && caminhoSeguro ("Tonedraw/a..b.txt"),
                      "atualizar: recusa zips com «..», caminhos absolutos ou sem o Tonedraw.exe");

            juce::File nova;
            const auto rBom = extrai (bom, pasta.getChildFile ("extraido"), nova);
            juce::File naoUsada;
            const auto rFuga = extrai (fuga, pasta.getChildFile ("extraido-fuga"), naoUsada);
            verifica (rBom.wasOk() && nova == pasta.getChildFile ("extraido").getChildFile ("Tonedraw")
                          && nova.getChildFile ("Tonedraw.exe").loadFileAsString() == "programa novo"
                          && nova.getChildFile ("Tonedraw.vst3").getChildFile ("Contents").getChildFile ("x86_64-win").getChildFile ("Tonedraw.vst3").loadFileAsString() == "plugin"
                          && rFuga.failed() && ! pasta.getChildFile ("fora.txt").exists() && ! pasta.getParentDirectory().getChildFile ("fora.txt").exists(),
                      "atualizar: extrai o zip conferido (e não extrai o que tem «..»)");

            // A descarga inteira, por file:// (a de verdade é https): certo, SHA errado e sem ficheiro.
            auto descarrega = [&] (const juce::File& zip, const juce::String& sha, juce::String& erro, juce::File& pastaNova)
            {
                Publicada pub;
                pub.numero = 99;
                pub.versao = "0.28.0";
                pub.sha256 = sha;
                Descarga d (pub, pasta.getChildFile ("trabalho"), juce::URL (zip).toString (false));
                d.comeca();
                d.espera (20000);
                erro = d.erro();
                pastaNova = d.pastaNova();
                return d.estado();
            };
            juce::String erroOk, erroSha, erroRede, erroZip;
            juce::File novaOk, n2, n3, n4;
            const auto eOk = descarrega (bom, sha256De (bom), erroOk, novaOk);
            const bool okTem = novaOk.getChildFile ("Tonedraw.exe").loadFileAsString() == "programa novo";
            const auto eSha = descarrega (bom, shaAbc, erroSha, n2);
            const auto eRede = descarrega (pasta.getChildFile ("nao-existe.zip"), shaAbc, erroRede, n3);
            const auto eZip = descarrega (fuga, sha256De (fuga), erroZip, n4);
            std::printf ("      Atualizar: descarga certa %d, SHA errado \"%s\", sem ficheiro \"%s\", zip com fuga \"%s\"\n", (int) eOk,
                         erroSha.toRawUTF8(), erroRede.toRawUTF8(), erroZip.toRawUTF8());
            verifica (eOk == Descarga::Estado::pronto && okTem && eSha == Descarga::Estado::erro && erroSha.contains (juce::String::fromUTF8 ("não confere"))
                          && eRede == Descarga::Estado::erro && erroRede.startsWith (juce::String::fromUTF8 ("Sem ligação"))
                          && eZip == Descarga::Estado::erro && erroZip.startsWith (juce::String::fromUTF8 ("O zip não é o do Tonedraw")) && n4 == juce::File(),
                      "atualizar: descarrega, confere o SHA-256 e extrai; com o SHA errado, sem rede ou com um zip mau, não instala");

            // O script: caminhos com espaços, acentos e plicas (também as tipográficas) entre plicas.
            verifica (aspas (juce::String::fromUTF8 ("C:\\Users\\João Silva\\AppData\\Local\\Programs\\Tonedraw"))
                              == juce::String::fromUTF8 ("'C:\\Users\\João Silva\\AppData\\Local\\Programs\\Tonedraw'")
                          && aspas ("O'Neil") == "'O''Neil'" && aspas (juce::String::fromUTF8 ("D’Ávila")) == juce::String::fromUTF8 ("'D’’Ávila'")
                          && aspas ("$env:x `n") == "'$env:x `n'" && soVersao ("0.28.0'; rm -r") == "0.28.0",
                      "atualizar: as aspas do PowerShell (plicas dobradas, $ e ` sem efeito)");
            Instalacao i;
            const auto casa = pasta.getChildFile (juce::String::fromUTF8 ("João Silva")).getChildFile (juce::String::fromUTF8 ("O'Neil’s Programs"));
            i.pid = 4321;
            i.exe = casa.getChildFile ("Tonedraw").getChildFile ("Tonedraw.exe");
            i.pastaNova = pasta.getChildFile ("trabalho").getChildFile ("novo").getChildFile ("Tonedraw");
            i.versaoAntiga = "0.27.0";
            i.versaoNova = "0.28.0";
            i.vst3 = casa.getChildFile ("Common Files").getChildFile ("VST3").getChildFile ("Tonedraw.vst3");
            i.registo = pasta.getChildFile ("registo.txt");
            i.resultado = pasta.getChildFile ("atualizacao.txt");
            i.pastaTrabalho = pasta.getChildFile ("trabalho");
            const auto texto = script (i), textoVst3 = scriptVst3 (i);
            const auto copia = pastaDaCopia (i);
            auto linha = [] (const juce::String& t, const juce::String& var)
            {
                for (const auto& l : juce::StringArray::fromLines (t))
                    if (l.startsWith (var + " "))
                        return l.fromFirstOccurrenceOf ("=", false, false).trim();
                return juce::String();
            };
            const bool caminhos = linha (texto, "$Exe") == aspas (i.exe.getFullPathName())
                                  && linha (texto, "$Exe").contains (juce::String::fromUTF8 ("João Silva")) && linha (texto, "$Exe").contains (juce::String::fromUTF8 ("O''Neil’’s Programs"))
                                  && linha (texto, "$Programa") == aspas (casa.getChildFile ("Tonedraw").getFullPathName())
                                  && copia == casa.getChildFile ("copia-antes-0.27.0")
                                  && linha (texto, "$Copia") == aspas (copia.getFullPathName())
                                  && linha (texto, "$Nova") == aspas (i.pastaNova.getFullPathName())
                                  && linha (texto, "$Vst3") == aspas (i.vst3.getFullPathName())
                                  && linha (texto, "$IdAntigo") == "4321" && linha (texto, "$Versao") == "'0.28.0'"
                                  && linha (texto, "$ScriptVst3") == aspas (ficheiroDoScriptVst3 (i).getFullPathName())
                                  && linha (textoVst3, "$Novo") == aspas (i.pastaNova.getChildFile ("Tonedraw.vst3").getFullPathName())
                                  && [&] { for (auto* m : { "@REGISTO@", "@RESULTADO@", "@EXE@", "@PROGRAMA@", "@NOVA@", "@COPIA@", "@VST3@",
                                                            "@SCRIPTVST3@", "@RESVST3@", "@TRABALHO@", "@VERSAO@", "@PID@", "@NOVOVST3@" })
                                               if (texto.contains (m) || textoVst3.contains (m)) return false;
                                           return true; }()
                                  && texto.contains ("Wait-Process -Id $IdAntigo") && texto.contains ("-Verb RunAs")
                                  && texto.contains ("Start-Process -FilePath $Exe");
            const auto ps1 = pasta.getChildFile ("instalar.ps1");
            juce::MemoryBlock bytes;
            const bool escrito = escreveScript (ps1, texto) && ps1.loadFileAsData (bytes) && bytes.getSize() > 3
                                 && (unsigned char) bytes[0] == 0xef && (unsigned char) bytes[1] == 0xbb && (unsigned char) bytes[2] == 0xbf
                                 && bytes.toString().contains ("\r\n") && ! bytes.toString().replace ("\r\n", "").containsChar ('\n')
                                 && juce::String::fromUTF8 ((const char*) bytes.getData() + 3, (int) bytes.getSize() - 3).contains (juce::String::fromUTF8 ("João Silva"));
            verifica (caminhos && escrito, "atualizar: o script tem as pastas certas entre aspas (espaços, acentos, plicas), em UTF-8 com BOM e CRLF");

            // O que o script deixa para o programa ler ao voltar a abrir.
            const auto res = pasta.getChildFile ("resultado.txt");
            res.replaceWithText ("estado=ok\r\nvst3=recusado\r\nversao=0.28.0\r\n");
            const auto rRecusado = leResultado (res);
            res.replaceWithText ("estado=ok\r\nvst3=ok\r\nversao=0.28.0\r\n");
            const auto rOk = leResultado (res);
            res.replaceWithText ("estado=falhou\r\nvst3=naoAtualizado\r\n");
            const auto rFalhou = leResultado (res);
            const auto rNada = leResultado (pasta.getChildFile ("nao-ha.txt"));
            verifica (rRecusado.vst3 == "recusado" && avisoDoResultado (rRecusado).contains ("0.28.0") && avisoDoResultado (rRecusado).contains ("VST3")
                          && avisoDoResultado (rOk).isEmpty() && avisoDoResultado (rFalhou).contains ("ficou como estava")
                          && ! rNada.existe && avisoDoResultado (rNada).isEmpty(),
                      "atualizar: ao voltar a abrir, avisa se a instalação falhou ou se o VST3 ficou por atualizar");

            // A janela: pergunta, descarrega (file://), chama a instalação; o erro mostra o site.
            Publicada pub;
            pub.numero = 99;
            pub.versao = "0.28.0";
            pub.sha256 = sha256De (bom);
            juce::File pedida;
            int fechou = 0, site = 0;
            {
                Janela j (pub, pasta.getChildFile ("trabalho-janela"), juce::URL (bom).toString (false));
                j.setSize (1100, 760);
                j.onFechar = [&] { ++fechou; };
                j.onSite = [&] { ++site; };
                j.onInstalar = [&] (const juce::File& f) { pedida = f; return juce::Result::ok(); };
                const bool pergunta = j.passo() == Janela::Passo::pergunta;
                j.atualizar();
                j.getDescarga()->espera (20000);
                j.verificaJa();
                const bool lancou = j.passo() == Janela::Passo::aFechar && pedida.getChildFile ("Tonedraw.exe").existsAsFile();

                Janela mal (pub, pasta.getChildFile ("trabalho-mal"), juce::URL (pasta.getChildFile ("nao-existe.zip")).toString (false));
                mal.setSize (1100, 760);
                mal.onSite = [&] { ++site; };
                mal.onFechar = [&] { ++fechou; };
                mal.atualizar();
                mal.getDescarga()->espera (20000);
                mal.verificaJa();
                const bool mostraErro = mal.passo() == Janela::Passo::erro && mal.textoDoErro().startsWith (juce::String::fromUTF8 ("Sem ligação"));
                // Em inglês: a janela pinta-se sem textos por traduzir.
                lingua::limpaFaltas();
                lingua::fixa (lingua::Lingua::en);
                j.createComponentSnapshot (j.getLocalBounds());
                mal.createComponentSnapshot (mal.getLocalBounds());
                Janela pergunta2 (pub, pasta.getChildFile ("trabalho-p"));
                pergunta2.setSize (900, 600);
                pergunta2.createComponentSnapshot (pergunta2.getLocalBounds());
                pergunta2.mostraProgresso (5 * 1024 * 1024, 15 * 1024 * 1024);
                pergunta2.createComponentSnapshot (pergunta2.getLocalBounds());
                pergunta2.mostraErro (juce::String::fromUTF8 ("O zip descarregado não confere com o publicado (estragado, ou a versão ainda a meio de publicar). Não se instalou nada."));
                pergunta2.createComponentSnapshot (pergunta2.getLocalBounds());
                const auto faltas = lingua::faltas();
                for (const auto& f : faltas)
                    std::printf ("      Falta a tradução: \"%s\"\n", f.toRawUTF8());
                lingua::fixa (lingua::Lingua::pt);
                lingua::limpaFaltas();
                verifica (pergunta && lancou && mostraErro && faltas.isEmpty(),
                          "atualizar: a janela pergunta, descarrega, chama a instalação, mostra os erros (em PT e EN)");
            }

            // O botão «Versão nova»: sem instalaAtualizacao (o plugin) ou sem sha256, abre o site.
            {
                BactoneProcessor proc;
                proc.setPlayConfigDetails (1, 2, sr, bloco);
                auto editor = abreEditor (proc);
                auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
                int abriuSite = 0;
                palco->abreSite = [&] { ++abriuSite; };
                palco->verificaVersao.finge (pub);
                palco->abreAtualizacao();                      // sem instalaAtualizacao: o plugin
                const bool plugin = abriuSite == 1 && palco->getJanelaAtualizar() == nullptr;
                palco->instalaAtualizacao = [] (const Publicada&, const juce::File&) { return juce::Result::ok(); };
                auto semShaPub = pub;
                semShaPub.sha256 = {};
                palco->verificaVersao.finge (semShaPub);
                palco->abreAtualizacao();
                const bool semShaSite = abriuSite == 2 && palco->getJanelaAtualizar() == nullptr;
                palco->verificaVersao.finge (pub);
                palco->abreAtualizacao();
               #if JUCE_WINDOWS
                const bool comSha = abriuSite == 2 && palco->getJanelaAtualizar() != nullptr
                                    && palco->getJanelaAtualizar()->getBounds() == palco->getLocalBounds();
               #else
                const bool comSha = abriuSite == 3 && palco->getJanelaAtualizar() == nullptr;
               #endif
                palco->fechaAtualizacao();
                verifica (plugin && semShaSite && comSha, "atualizar: o botão abre a janela só no programa para Windows com o sha256; senão o site");
            }

            // O botão «Procurar atualização» (v0.60), no rodapé: só no programa (com instalaAtualizacao) e
            // fora do Live mode; um toque procura; sem versão nova diz que já está na última; com uma à
            // espera diz «Atualizar para a …» e um toque abre logo a atualização; em PT e EN, sem sair do rodapé.
            {
                BactoneProcessor proc;
                proc.setPlayConfigDetails (1, 2, sr, bloco);
                auto editor = abreEditor (proc);
                auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
                auto& botao = palco->getUpdateButton();
                int abriuSite = 0;
                palco->abreSite = [&] { ++abriuSite; };
                juce::StringArray falhas;
                palco->atualizaBotaoDaVersao();
                if (botao.isVisible())
                    falhas.add ("no plugin (sem instalaAtualizacao) o botão não devia aparecer");
                palco->instalaAtualizacao = [] (const Publicada&, const juce::File&) { return juce::Result::ok(); };
                // v0.80: parado, o botão sai do rodapé e «Procurar atualização» está nas Opções; com uma versão
                // nova à espera volta ao rodapé, sem tapar o Live mode, as Opções nem o medidor da entrada.
                for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1400, 820), juce::Point<int> (1100, 700), juce::Point<int> (1000, 660) })
                    for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
                    {
                        lingua::fixa (l);
                        editor->setSize (tamanho.x, tamanho.y);
                        palco->verificaVersao.esquece();
                        palco->atualizaBotaoDaVersao();
                        const auto onde = juce::String (tamanho.x) + " " + lingua::codigo (l) + ": ";
                        if (botao.isVisible())
                            falhas.add (onde + "parado, o botão não devia estar no rodapé");
                        if (opcao (palco->styleMenu().menu, lingua::T (juce::String::fromUTF8 ("Procurar atualização"))) != stage::StageView::idDaProcura)
                            falhas.add (onde + "as Opções não têm «Procurar atualização»");
                        palco->verificaVersao.finge (pub);
                        palco->atualizaBotaoDaVersao();
                        if (! botao.isVisible() || ! palco->getLocalBounds().contains (botao.getBounds())
                            || botao.getBounds().intersects (palco->getConcertButton().getBounds())
                            || botao.getBounds().intersects (palco->getOpcoesButton().getBounds())
                            || botao.getX() < palco->getCpuArea().getRight() || palco->getCpuArea().getWidth() < 60)
                            falhas.add (onde + "com versão nova, o botão fora do rodapé, por cima de outro ou sem lugar para o medidor do DSP");
                        palco->verificaVersao.esquece();
                        palco->atualizaBotaoDaVersao();
                    }
                lingua::fixa (lingua::Lingua::pt);
                editor->setSize (1400, 820);
                // O toque: «A procurar…»; o site responde com a mesma versão: «Já tens a última versão».
                palco->procuraVersao (false);
                const bool aProcurar = palco->textoDoBotaoDaVersao() == juce::String::fromUTF8 ("A procurar…");
                palco->verificaVersao.finge (pub, false);
                palco->atualizaBotaoDaVersao();
                const bool emDia = palco->textoDoBotaoDaVersao() == juce::String::fromUTF8 ("Já tens a última versão") && palco->getJanelaAtualizar() == nullptr;
                // Sem resposta (o site não se alcança).
                palco->verificaVersao.esquece();
                palco->procuraVersao (false);
                palco->verificaVersao.finge ({}, false);
                palco->atualizaBotaoDaVersao();
                const bool semResposta = palco->textoDoBotaoDaVersao() == "Sem resposta do site";
                // Com uma versão nova: o botão diz qual e fica em destaque; no Live mode esconde-se.
                palco->verificaVersao.finge (pub);
                palco->atualizaBotaoDaVersao();
                const bool haNova = palco->textoDoBotaoDaVersao().startsWith ("Atualizar para a " + pub.versao) && botao.isVisible();
                palco->setConcertMode (true);
                palco->atualizaBotaoDaVersao();
                const bool escondido = ! botao.isVisible();
                palco->setConcertMode (false);
                palco->atualizaBotaoDaVersao();
                // Um toque com a versão nova à espera: abre logo a atualização (no Windows a janela, já a
                // descarregar; nos outros o site).
                palco->verificaVersao.finge (pub);
                palco->enderecoDaAtualizacao = "http://127.0.0.1:9/nada.zip";   // ninguém responde: não vai à rede
                palco->procuraVersao (false);
               #if JUCE_WINDOWS
                const bool direto = palco->getJanelaAtualizar() != nullptr && palco->getJanelaAtualizar()->passo() != atualizacao::Janela::Passo::pergunta;
                if (palco->getJanelaAtualizar() != nullptr)
                    palco->getJanelaAtualizar()->cancelar();
               #else
                const bool direto = abriuSite == 1 && palco->getJanelaAtualizar() == nullptr;
               #endif
                palco->fechaAtualizacao();
                for (const auto& f : falhas)
                    std::printf ("      %s\n", f.toRawUTF8());
                std::printf ("      Botão da versão: a procurar %d, em dia %d, sem resposta %d, nova %d, Live mode %d, direto %d\n",
                             (int) aProcurar, (int) emDia, (int) semResposta, (int) haNova, (int) escondido, (int) direto);
                verifica (falhas.isEmpty() && aProcurar && emDia && semResposta && haNova && escondido && direto,
                          "atualizar (v0.80): «Procurar atualização» nas Opções; o botão do rodapé diz o que achou e, com versão nova, atualiza num toque");
                verifica (atualizacao::versaoMaior ("0.61", "0.60.0") && atualizacao::versaoMaior ("0.10", "0.9") && ! atualizacao::versaoMaior ("0.60", "0.60.0")
                              && ! atualizacao::versaoMaior ("0.59", "0.60") && atualizacao::versaoMaior ("1.0", "0.99"),
                          "atualizar: as versões comparam-se número a número (0.10 é mais nova do que 0.9)");
            }
            pasta.deleteRecursively();
            juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Tonedraw-atualizar").deleteRecursively();
        }

        {
            // Phaser: desligado não mexe; ligado, um seno de 600 Hz (o centro do varrimento) sobe e
            // desce com o LFO (os vales passam por ele), e o volume médio de um ruído fica perto do direto.
            // Os dois medem o efeito sem o acerto de volume (fx::Phaser::ganho, v1.03): a energia de uma guitarra
            // está nos graves e médios, onde os vales passam, e o volume que se ouve confere-se com ela mais abaixo.
            fx::Phaser ph;
            ph.prepare (sr);
            auto x = seno (600.0, 4.0, 0.2f);
            const auto direto = x;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                ph.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), false, 1.0f, 0.7f, 0.3f);
            const bool desligadoIgual = x == direto;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                ph.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, 1.0f, 0.7f, 0.3f);
            // O pico em janelas de 50 ms, na segunda metade.
            float minimo = 10.0f, maximo = 0.0f;
            const size_t janela = (size_t) (sr * 0.05);
            for (size_t pos = x.size() / 2; pos + janela <= x.size(); pos += janela)
            {
                float pico = 0.0f;
                for (size_t i = pos; i < pos + janela; ++i)
                    pico = juce::jmax (pico, std::abs (x[i]));
                minimo = juce::jmin (minimo, pico);
                maximo = juce::jmax (maximo, pico);
            }
            juce::Random r3 (5);
            std::vector<float> ruido ((size_t) sr * 4);
            for (auto& v : ruido)
                v = 0.2f * (r3.nextFloat() * 2.0f - 1.0f);
            double antesR = 0.0, depoisR = 0.0;
            for (const float v : ruido)
                antesR += (double) v * v;
            fx::Phaser ph2;
            ph2.prepare (sr);
            for (size_t pos = 0; pos < ruido.size(); pos += (size_t) bloco)
                ph2.process (ruido.data() + pos, (int) juce::jmin ((size_t) bloco, ruido.size() - pos), true, 1.0f, 0.7f, 0.3f);
            bool finito = true;
            for (const float v : ruido)
            {
                depoisR += (double) v * v;
                finito = finito && std::isfinite (v);
            }
            const double volume = 10.0 * std::log10 (depoisR / antesR) - juce::Decibels::gainToDecibels ((double) fx::Phaser::ganho);
            std::printf ("      Phaser: seno de 600 Hz entre %.3f e %.3f (direto 0.200); ruído sem o acerto %+.1f dB\n", minimo, maximo, volume);
            verifica (desligadoIgual, "phaser: desligado não mexe no som");
            verifica (minimo < 0.5f * maximo && maximo < 0.3f * fx::Phaser::ganho && finito, "phaser: os vales varrem (um seno no centro sobe e desce) sem rebentar");
            verifica (std::abs (volume) < 3.0, "phaser: o volume médio do efeito, sem o acerto, fica perto do do som direto");

            // (v1.03) Com a guitarra sintética depois de um amp (o Phaser está no loop), ligar o Phaser não baixa
            // nem sobe o volume que se ouve, com os botões de origem e com os andares e o Centro noutros sítios.
            struct Regulacao { float fb; int andares; float centro; };
            double pior = 0.0, deOrigem = 0.0;
            for (const auto& g : { Regulacao { 0.3f, 4, 600.0f }, { 1.0f, 4, 600.0f }, { 0.3f, 6, 600.0f }, { 0.3f, 12, 600.0f }, { 0.3f, 4, 200.0f },
                                   { 0.3f, 4, 2000.0f } })
            {
                auto frase = sintetica::frase (sr);
                for (int i = 0; i < frase.getNumSamples(); ++i)
                    frase.setSample (0, i, 0.3f * std::tanh (4.0f * frase.getSample (0, i)));
                const double semPhaser = sintetica::volumeK (frase, 0, sr);
                fx::Phaser ph3;
                ph3.prepare (sr);
                for (int pos = 0; pos < frase.getNumSamples(); pos += bloco)
                    ph3.process (frase.getWritePointer (0, pos), juce::jmin (bloco, frase.getNumSamples() - pos), true, 0.6f, 0.7f, g.fb, g.andares, g.centro);
                const double db = sintetica::volumeK (frase, 0, sr) - semPhaser;
                std::printf ("      Phaser, volume com Ressonância %.0f %%, %d andares, Centro %.0f Hz: %+.1f dB\n", 100.0 * g.fb, g.andares, (double) g.centro, db);
                if (g.fb < 0.5f && g.andares == 4 && std::abs (g.centro - 600.0f) < 1.0f)
                    deOrigem = db;
                pior = juce::jmax (pior, std::abs (db));
            }
            verifica (std::abs (deOrigem) < 1.0 && pior < 2.0, "phaser (v1.03): ligá-lo não muda o volume (menos de 1 dB com os botões de origem, de 2 dB nos outros)");
        }
        {
            // v0.96: Andares e Centro. Com a Profundidade a 0 o phaser fica parado: conta-se os vales da
            // resposta (senos de 50 Hz a 16 kHz, sem Ressonância): 4 andares dão 2, 8 dão 4, 12 dão 6. O
            // primeiro vale anda com o Centro (o dobro do Centro, uma oitava acima).
            auto resposta = [&] (int andares, float centro, std::vector<double>& hzs)
            {
                std::vector<double> db;
                hzs.clear();
                for (double hz = 50.0; hz < 16000.0; hz *= std::pow (2.0, 1.0 / 48.0))
                {
                    fx::Phaser ph;
                    ph.prepare (sr);
                    const int n = (int) (sr * 0.15);
                    std::vector<float> x ((size_t) n);
                    for (int i = 0; i < n; ++i)
                        x[(size_t) i] = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr);
                    for (int pos = 0; pos < n; pos += bloco)
                        ph.process (x.data() + pos, juce::jmin (bloco, n - pos), true, 1.0f, 0.0f, 0.0f, andares, centro);
                    double e = 0.0;
                    for (int i = n / 2; i < n; ++i)
                        e += (double) x[(size_t) i] * x[(size_t) i];
                    db.push_back (10.0 * std::log10 (e / (n / 2) / 0.02 + 1.0e-20));
                    hzs.push_back (hz);
                }
                return db;
            };
            auto vales = [] (const std::vector<double>& db, const std::vector<double>& hzs, double& primeiro)
            {
                int c = 0;
                primeiro = 0.0;
                for (size_t i = 1; i + 1 < db.size(); ++i)
                    if (db[i] < -15.0 && db[i] <= db[i - 1] && db[i] < db[i + 1])
                    {
                        if (c == 0) primeiro = hzs[i];
                        ++c;
                    }
                return c;
            };
            std::vector<double> hz4, hz8, hz12, hzAlto;
            double p4 = 0, p8 = 0, p12 = 0, pAlto = 0;
            const int v4 = vales (resposta (4, 600.0f, hz4), hz4, p4), v8 = vales (resposta (8, 600.0f, hz8), hz8, p8),
                      v12 = vales (resposta (12, 600.0f, hz12), hz12, p12), vAlto = vales (resposta (4, 1200.0f, hzAlto), hzAlto, pAlto);
            std::printf ("      Phaser parado: vales com 4 andares %d (1.º a %.0f Hz), 8 andares %d, 12 andares %d; Centro 1200 Hz: 1.º vale a %.0f Hz\n",
                         v4, p4, v8, v12, pAlto);
            verifica (v4 == 2 && v8 == 4 && v12 == 6, "phaser (v0.96): 4, 8 e 12 andares dão 2, 4 e 6 vales");
            verifica (pAlto > 1.8 * p4 && pAlto < 2.2 * p4, "phaser (v0.96): o Centro muda onde ficam os vales (o dobro, uma oitava acima)");

            // Mudar de andares a tocar (com o varrimento e a Ressonância): sem estalos e sem rebentar.
            fx::Phaser ph;
            ph.prepare (sr);
            const int n = (int) (sr * 3.0);
            std::vector<float> x ((size_t) n);
            for (int i = 0; i < n; ++i)
                x[(size_t) i] = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / sr);
            float saltoNormal = 0.0f, saltoTroca = 0.0f, anterior = 0.0f;
            bool finito = true;
            for (int pos = 0, b = 0; pos < n; pos += bloco, ++b)
            {
                const int andares = (pos < n / 3) ? 4 : (pos < 2 * n / 3 ? 12 : 6);
                ph.process (x.data() + pos, juce::jmin (bloco, n - pos), true, 1.0f, 0.7f, 0.6f, andares, 600.0f);
                for (int i = pos; i < juce::jmin (pos + bloco, n); ++i)
                {
                    const float salto = std::abs (x[(size_t) i] - anterior);
                    anterior = x[(size_t) i];
                    finito = finito && std::isfinite (x[(size_t) i]) && std::abs (x[(size_t) i]) < 1.0f;
                    if (i < (int) (sr * 0.3))
                        continue;
                    const bool perto = std::abs (i - n / 3) < (int) (sr * 0.05) || std::abs (i - 2 * n / 3) < (int) (sr * 0.05);
                    (perto ? saltoTroca : saltoNormal) = juce::jmax (perto ? saltoTroca : saltoNormal, salto);
                }
            }
            std::printf ("      Phaser, mudar de andares a tocar: salto %.4f (o som sozinho %.4f)\n", saltoTroca, saltoNormal);
            verifica (finito && saltoTroca < 1.3f * saltoNormal, "phaser (v0.96): mudar de andares a tocar não estala nem rebenta");
        }

        // --- v0.25: Univibe, reverb de mola, EQ paramétrico, compressor com ataque/libertação/mistura ---
        auto emBlocos = [&] (std::vector<float>& x, const std::function<void (float*, int)>& f)
        {
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                f (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos));
        };
        auto todosFinitos = [] (const std::vector<float>& x)
        {
            return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); });
        };
        auto fraseV = [&]
        {
            const auto f = sintetica::frase (sr);
            return std::vector<float> (f.getReadPointer (0), f.getReadPointer (0) + f.getNumSamples());
        };
        auto volumeDe = [&] (const std::vector<float>& x)
        {
            juce::AudioBuffer<float> b (1, (int) x.size());
            b.copyFrom (0, 0, x.data(), (int) x.size());
            return sintetica::volumeK (b, 0, sr);
        };
        auto ruidoV = [&] (double segundos, float amplitude, int semente)
        {
            juce::Random r (semente);
            std::vector<float> x ((size_t) (sr * segundos));
            for (auto& v : x)
                v = amplitude * (r.nextFloat() * 2.0f - 1.0f);
            return x;
        };

        {
            // Univibe: a lâmpada acende depressa e apaga devagar; no Chorus os vales andam (um seno
            // sobe e desce ao ritmo da Velocidade); no Vibrato o volume fica e a altura varia; o volume
            // médio fica perto do direto nos dois modos; o Volume dá ±12 dB.
            using U = fx::Univibe;
            // (v0.96) A lâmpada e a LDR: o varrimento (oitavas) em vários ciclos, a uma Velocidade e Intensidade.
            auto varrimento = [&] (double hz, float intens)
            {
                U::Lampada l;
                l.prepare (sr);
                std::vector<float> o;
                double ph = 0.0;
                for (int i = 0; i < (int) (sr * (2.0 + 4.0 / hz)); ++i)
                {
                    ph += hz / sr;
                    ph -= std::floor (ph);
                    const float v = l.process (U::oscilador (ph, intens));
                    if (i >= (int) (sr * 2.0))
                        o.push_back (v);
                }
                return o;
            };
            auto alcance = [] (const std::vector<float>& o)
            {
                const auto mm = std::minmax_element (o.begin(), o.end());
                return (double) (*mm.second - *mm.first);
            };
            // A subida (10 a 90 %) e a descida (90 a 10 %) num ciclo, em amostras.
            auto subidaDescida = [] (const std::vector<float>& o, double& subida, double& descida)
            {
                const auto mm = std::minmax_element (o.begin(), o.end());
                const float lo = *mm.first, hi = *mm.second, a10 = lo + 0.1f * (hi - lo), a90 = lo + 0.9f * (hi - lo);
                // Do primeiro mínimo para a frente: sobe até ao máximo, depois desce.
                size_t i0 = (size_t) (mm.first - o.begin());
                size_t i = i0, t10s = 0, t90s = 0, t90d = 0, t10d = 0;
                while (i + 1 < o.size() && o[i] < a10) ++i;
                t10s = i;
                while (i + 1 < o.size() && o[i] < a90) ++i;
                t90s = i;
                while (i + 1 < o.size() && o[i] >= a90) ++i;
                t90d = i;
                while (i + 1 < o.size() && o[i] > a10) ++i;
                t10d = i;
                subida = (double) (t90s - t10s);
                descida = (double) (t10d - t90d);
            };
            const auto lento = varrimento (1.0, 1.0f), rapido = varrimento (10.0, 1.0f), parado = varrimento (1.5, 0.0f), ciclo = varrimento (1.5, 1.0f);
            double subida = 0.0, descida = 0.0;
            subidaDescida (ciclo, subida, descida);
            const auto mmLento = std::minmax_element (lento.begin(), lento.end());
            std::printf ("      Univibe (lâmpada e LDR): varrimento a 1 Hz de %+.2f a %+.2f oitavas (%.2f), a 10 Hz %.2f, sem Intensidade %.3f; "
                         "a 1,5 Hz sobe em %.0f ms e desce em %.0f ms\n", *mmLento.first, *mmLento.second, alcance (lento), alcance (rapido),
                         alcance (parado), 1000.0 * subida / sr, 1000.0 * descida / sr);
            const bool lampada = alcance (lento) > 1.8 && alcance (lento) < 2.4 && std::abs (*mmLento.first + *mmLento.second) < 0.3
                                 && alcance (rapido) < 0.75 * alcance (lento) && alcance (rapido) > 0.4 && alcance (parado) < 0.01
                                 && descida > subida;

            auto corre = [&] (std::vector<float> x, bool on, int modo, float hz, float intens, float nivel)
            {
                U u;
                u.prepare (sr);
                emBlocos (x, [&] (float* d, int n) { u.process (d, n, on, modo, hz, intens, nivel); });
                return x;
            };
            const auto s1k = seno (1000.0, 4.0, 0.2f);
            const bool desligadoIgual = corre (s1k, false, U::chorus, 2.0f, 1.0f, 5.0f) == s1k;

            // Chorus: o pico em janelas de 5 ms (do segundo 1 ao 4) e quantas vezes desce do meio.
            const auto ch = corre (s1k, true, U::chorus, 2.0f, 1.0f, 5.0f);
            std::vector<float> env;
            const size_t janela = (size_t) (sr * 0.005);
            for (size_t pos = (size_t) sr; pos + janela <= ch.size(); pos += janela)
            {
                float p = 0.0f;
                for (size_t i = pos; i < pos + janela; ++i)
                    p = juce::jmax (p, std::abs (ch[i]));
                env.push_back (p);
            }
            const float envMin = *std::min_element (env.begin(), env.end()), envMax = *std::max_element (env.begin(), env.end());
            int descidas = 0;
            const float meio = 0.5f * (envMin + envMax);
            for (size_t i = 1; i < env.size(); ++i)
                if (env[i - 1] >= meio && env[i] < meio)
                    ++descidas;

            // Vibrato: o volume quase não mexe e o período de cada ciclo varia.
            const auto vb = corre (s1k, true, U::vibrato, 3.0f, 1.0f, 5.0f);
            float vMin = 10.0f, vMax = 0.0f;
            for (size_t pos = (size_t) sr; pos + janela * 4 <= vb.size(); pos += janela * 4)
            {
                float p = 0.0f;
                for (size_t i = pos; i < pos + janela * 4; ++i)
                    p = juce::jmax (p, std::abs (vb[i]));
                vMin = juce::jmin (vMin, p);
                vMax = juce::jmax (vMax, p);
            }
            double perMin = 1.0e9, perMax = 0.0, ultimo = -1.0;
            for (size_t i = (size_t) sr; i + 1 < vb.size(); ++i)
                if (vb[i] <= 0.0f && vb[i + 1] > 0.0f)
                {
                    const double cruza = (double) i + vb[i] / (vb[i] - vb[i + 1]);
                    if (ultimo > 0.0)
                    {
                        perMin = juce::jmin (perMin, cruza - ultimo);
                        perMax = juce::jmax (perMax, cruza - ultimo);
                    }
                    ultimo = cruza;
                }
            const double centsVibrato = 1200.0 * std::log2 (perMax / perMin);

            // Volume: a guitarra sintética e um ruído, nos dois modos, contra o direto.
            const auto frase = fraseV();
            const auto ruido = ruidoV (4.0, 0.2f, 11);
            const double dFrase = volumeDe (frase), dRuido = volumeDe (ruido);
            const double chFrase = volumeDe (corre (frase, true, U::chorus, 1.5f, 0.7f, 5.0f)) - dFrase;
            const double chRuido = volumeDe (corre (ruido, true, U::chorus, 1.5f, 0.7f, 5.0f)) - dRuido;
            const double vbFrase = volumeDe (corre (frase, true, U::vibrato, 1.5f, 0.7f, 5.0f)) - dFrase;
            const double vbRuido = volumeDe (corre (ruido, true, U::vibrato, 1.5f, 0.7f, 5.0f)) - dRuido;
            const double mais12 = volumeDe (corre (ruido, true, U::vibrato, 1.5f, 0.7f, 10.0f)) - dRuido;
            // Trocar de modo a tocar: sem saltos (a maior diferença entre amostras seguidas fica a de um seno).
            std::vector<float> troca = seno (220.0, 1.0, 0.3f);
            U ut;
            ut.prepare (sr);
            float maiorSalto = 0.0f;
            int blocoN = 0;
            emBlocos (troca, [&] (float* d, int n) { ut.process (d, n, true, (blocoN++ / 40) % 2, 1.5f, 0.7f, 5.0f); });
            for (size_t i = 1; i < troca.size(); ++i)
                maiorSalto = juce::jmax (maiorSalto, std::abs (troca[i] - troca[i - 1]));
            const float saltoSeno = 0.3f * (float) (juce::MathConstants<double>::twoPi * 220.0 / sr) * 1.6f;

            std::printf ("      Univibe: Chorus: seno de 1 kHz entre %.3f e %.3f, "
                         "%d descidas em 3 s (2 Hz); Vibrato: volume %.3f a %.3f, altura ±%.1f cents\n",
                         envMin, envMax, descidas, vMin, vMax, centsVibrato * 0.5);
            std::printf ("      Univibe volume (dB contra o direto): Chorus frase %+.2f ruído %+.2f; Vibrato frase %+.2f ruído %+.2f; "
                         "Volume 10: %+.2f; troca de modo: salto %.4f (seno %.4f)\n",
                         chFrase, chRuido, vbFrase, vbRuido, mais12, maiorSalto, saltoSeno);
            verifica (lampada, "univibe (v0.96): a lâmpada e a LDR varrem ±1 oitava devagar, sobem depressa e descem devagar, e a 10 Hz varrem menos");
            verifica (desligadoIgual && todosFinitos (ch) && todosFinitos (vb), "univibe: desligado não mexe; ligado sem NaN");
            verifica (envMin < 0.6f * envMax && envMax < 0.32f && descidas >= 5 && descidas <= 7,
                      "univibe: no Chorus os vales andam ao ritmo da Velocidade (2 Hz: 6 descidas em 3 s)");
            verifica (vMin > 0.97f * vMax && centsVibrato > 4.0, "univibe: no Vibrato o volume fica e a altura varia");
            verifica (std::abs (chFrase) < 1.5 && std::abs (chRuido) < 1.5 && std::abs (vbFrase) < 0.5 && std::abs (vbRuido) < 0.5
                          && std::abs (mais12 - 12.0) < 0.3,
                      "univibe: o volume médio fica perto do direto nos dois modos, e o Volume a 10 dá +12 dB");
            verifica (maiorSalto < saltoSeno, "univibe: trocar de modo a tocar não estala");
        }

        {
            // --- O reverb (v0.27; v0.50: só o Hall, uma FDN, e o hold) ---
            using R = fx::ReverbAlgoritmico;
            // O que entra no reverb no processador: a guitarra sintética depois do amp (sem reverb o som
            // direto sai a dobrar).
            std::vector<float> entra;
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "gate_on", 0.0f);
                p.prepareToPlay (sr, bloco);
                const auto s0 = processaFrase (p, sr, bloco);
                entra.assign (s0.getReadPointer (0), s0.getReadPointer (0) + s0.getNumSamples());
                for (auto& v : entra)
                    v *= 0.5f;
                entra.resize (entra.size() + (size_t) (sr * 4.0), 0.0f);   // e 4 s de cauda
            }
            // O reverb antigo (o do JUCE, de Jezar), com os ajustes que o processador da v0.26 lhe dava
            // (Mistura a 100 %: wetLevel 0,5).
            auto antigo = [&] (int motor, float tamanho, const std::vector<float>& x)
            {
                juce::dsp::Reverb rv;
                rv.prepare ({ sr, (juce::uint32) bloco, 2 });
                juce::dsp::Reverb::Parameters pr;
                switch (motor)
                {
                    case 1:  pr.roomSize = 0.45f + 0.45f * tamanho; pr.damping = 0.15f; break;
                    case 2:  pr.roomSize = 0.60f + 0.38f * tamanho; pr.damping = 0.35f; break;
                    default: pr.roomSize = 0.30f + 0.65f * tamanho; pr.damping = 0.50f; break;
                }
                pr.width = 1.0f; pr.wetLevel = 0.5f; pr.dryLevel = 0.0f; pr.freezeMode = 0.0f;
                rv.setParameters (pr);
                rv.reset();
                std::vector<float> l (x), r (x);
                for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                {
                    const size_t k = juce::jmin ((size_t) bloco, x.size() - pos);
                    float* ch[] = { l.data() + pos, r.data() + pos };
                    juce::dsp::AudioBlock<float> b (ch, 2, k);
                    juce::dsp::ProcessContextReplacing<float> c (b);
                    rv.process (c);
                }
                return l;
            };
            // O novo (Mistura a 100 %); 'muda' mexe nos ajustes no princípio de cada bloco.
            auto novo = [&] (R::Ajustes aj, const std::vector<float>& x, std::vector<float>* direita = nullptr,
                             std::function<void (R::Ajustes&, double)> muda = {})
            {
                R rv;
                rv.prepare (sr, bloco);
                std::vector<float> l (x.size()), r (x.size());
                for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                {
                    const int k = (int) juce::jmin ((size_t) bloco, x.size() - pos);
                    if (muda)
                        muda (aj, (double) pos / sr);
                    rv.process (x.data() + pos, x.data() + pos, l.data() + pos, r.data() + pos, k, aj);
                }
                if (direita != nullptr)
                    *direita = r;
                return l;
            };
            auto ajustes = [] (float tamanho)
            {
                R::Ajustes a;
                a.tamanho = tamanho;
                return a;
            };
            // T60 na banda de oitava dos 500 Hz: integração de Schroeder, a descida de -5 a -35 dB vezes dois.
            auto t60De = [&] (const std::vector<float>& x)
            {
                juce::dsp::IIR::Filter<float> f1, f2;
                *f1.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sr, 500.0, 1.41f);
                *f2.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sr, 500.0, 1.41f);
                std::vector<double> e (x.size());
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double y = f2.processSample (f1.processSample (x[i]));
                    e[i] = y * y;
                }
                double soma = 0.0;
                for (size_t i = e.size(); i-- > 0;)
                    e[i] = (soma += e[i]);
                double t5 = -1.0, t35 = -1.0;
                for (size_t i = 0; i < e.size() && t35 < 0.0; ++i)
                {
                    const double db = 10.0 * std::log10 (e[i] / e[0] + 1.0e-30);
                    if (t5 < 0.0 && db < -5.0) t5 = (double) i / sr;
                    if (db < -35.0) t35 = (double) i / sr;
                }
                return t5 > 0.0 && t35 > 0.0 ? 2.0 * (t35 - t5) : -1.0;
            };
            // Ecos discretos: a janela de 1 ms mais forte (de 80 ms a 1 s) contra a mediana das 21 à volta (dB).
            auto ecoMaisForte = [&] (const std::vector<float>& x)
            {
                const size_t w = (size_t) (sr * 0.001);
                std::vector<double> e;
                for (size_t pos = 0; pos + w <= juce::jmin (x.size(), (size_t) (sr * 1.2)); pos += w)
                {
                    double s = 0.0;
                    for (size_t i = pos; i < pos + w; ++i)
                        s += (double) x[i] * x[i];
                    e.push_back (s + 1.0e-30);
                }
                double pior = 0.0;
                for (size_t j = 80; j < 1000 && j + 10 < e.size(); ++j)
                {
                    std::vector<double> viz (e.begin() + (long) j - 10, e.begin() + (long) j + 11);
                    std::nth_element (viz.begin(), viz.begin() + 10, viz.end());
                    pior = juce::jmax (pior, e[j] / viz[10]);
                }
                return 10.0 * std::log10 (pior);
            };
            auto impulso = [&] (double segundos)
            {
                std::vector<float> x ((size_t) (sr * segundos), 0.0f);
                x[0] = 1.0f;
                return x;
            };
            auto volumeV = [&] (const std::vector<float>& x)
            {
                juce::AudioBuffer<float> b (1, (int) x.size());
                b.copyFrom (0, 0, x.data(), (int) x.size());
                return sintetica::volumeK (b, 0, sr);
            };
            // RMS (dB) em janelas de 'janela' segundos, de 'de' a 'ate'.
            auto rmsJanelas = [&] (const std::vector<float>& x, double de, double ate, double janela)
            {
                std::vector<double> r;
                for (double t = de; t + janela <= ate + 1.0e-9; t += janela)
                {
                    double s = 0.0;
                    const size_t a = (size_t) (t * sr), b = (size_t) ((t + janela) * sr);
                    for (size_t i = a; i < b; ++i)
                        s += (double) x[i] * x[i];
                    r.push_back (10.0 * std::log10 (s / (double) (b - a) + 1.0e-30));
                }
                return r;
            };
            auto variacao = [] (const std::vector<double>& v)   // dB: o maior desvio da média
            {
                double media = 0.0, pior = 0.0;
                for (auto d : v) media += d;
                media /= (double) v.size();
                for (auto d : v) pior = juce::jmax (pior, std::abs (d - media));
                return pior;
            };
            // Energia acima dos 8 kHz (2 x 2.ª ordem) em janelas de 5 ms: a mais forte entre 'de' e 'ate' (dB).
            auto agudosMax = [&] (const std::vector<float>& x, double de, double ate)
            {
                juce::dsp::IIR::Filter<float> f1, f2;
                *f1.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sr, 8000.0, 0.707f);
                *f2.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sr, 8000.0, 0.707f);
                const size_t w = (size_t) (sr * 0.005);
                double s = 0.0, pior = 1.0e-30;
                for (size_t i = 0; i < (size_t) (ate * sr) && i < x.size(); ++i)
                {
                    const double y = f2.processSample (f1.processSample (x[i]));
                    s += y * y;
                    if ((i + 1) % w == 0)
                    {
                        if ((double) i / sr >= de)
                            pior = juce::jmax (pior, s);
                        s = 0.0;
                    }
                }
                return 10.0 * std::log10 (pior);
            };
            auto banda = [&] (const std::vector<float>& x, double de, double ate, double baixo, double alto)
            {
                // Energia (dB) entre 'baixo' e 'alto' Hz (0 = sem esse lado), de 'de' a 'ate' s.
                juce::dsp::IIR::Filter<float> hp1, hp2, lp1, lp2;
                using C = juce::dsp::IIR::ArrayCoefficients<float>;
                *hp1.coefficients = C::makeHighPass (sr, juce::jmax (10.0, baixo), 0.707f);
                *hp2.coefficients = C::makeHighPass (sr, juce::jmax (10.0, baixo), 0.707f);
                *lp1.coefficients = C::makeLowPass (sr, alto > 0.0 ? alto : 20000.0, 0.707f);
                *lp2.coefficients = C::makeLowPass (sr, alto > 0.0 ? alto : 20000.0, 0.707f);
                double s = 0.0;
                for (size_t i = 0; i < x.size() && i < (size_t) (ate * sr); ++i)
                {
                    const double y = lp2.processSample (lp1.processSample (hp2.processSample (hp1.processSample (x[i]))));
                    if ((double) i / sr >= de)
                        s += y * y;
                }
                return 10.0 * std::log10 (s + 1.0e-30);
            };

            // 1. Volume e cauda contra o reverb antigo, e o T60 a bater com o botão.
            bool t60Bate = true, perto = true, volPerto = true, liso = true;
            {
                const int m = R::hall;   // o antigo com os ajustes que o Hall tinha
                for (float tam : { 0.0f, 0.5f, 1.0f })
                {
                    const auto ia = impulso (14.0);
                    const double tAnt = t60De (antigo (m, tam, ia)), tNovo = t60De (novo (ajustes (tam), ia));
                    const double alvo = R::t60For (m, tam);
                    const double vAnt = volumeV (antigo (m, tam, entra)), vNovo = volumeV (novo (ajustes (tam), entra));
                    std::printf ("      Reverb Hall, Tamanho %3.0f %%: T60 (500 Hz) antes %.2f s, agora %.2f s (botão %.2f s); "
                                 "volume antes %.1f dB, agora %.1f dB\n", tam * 100.0, tAnt, tNovo, alvo, vAnt, vNovo);
                    t60Bate = t60Bate && std::abs (tNovo - alvo) < 0.2 * alvo;
                    perto = perto && std::abs (tNovo - tAnt) < 0.25 * tAnt;
                    volPerto = volPerto && std::abs (vNovo - vAnt) < (tam == 0.5f ? 1.0 : 2.0);
                }
                const auto ia = impulso (1.5);
                const double ecoAnt = ecoMaisForte (antigo (m, 0.5f, ia)), ecoNovo = ecoMaisForte (novo (ajustes (0.5f), ia));
                std::printf ("      Reverb Hall: eco mais forte sobre a média (1 ms, de 80 ms a 1 s): antes %+.1f dB, agora %+.1f dB\n",
                             ecoAnt, ecoNovo);
                liso = liso && ecoNovo < 9.0;
            }
            verifica (t60Bate, "reverb: o T60 bate com o botão Tamanho (±20 %)");
            verifica (perto, "reverb: a cauda fica do comprimento da do reverb antigo (±25 %), para os presets antigos");
            verifica (volPerto, "reverb: o volume fica perto do do reverb antigo com a mesma Mistura (±1 dB no Tamanho de origem, ±2 dB nos extremos)");
            verifica (liso, "reverb: resposta a um impulso lisa, sem ecos discretos fortes (< +9 dB sobre a média)");

            // 1b. (v0.58, «o reverb é desinteressante») Os modos Sala e Ambiente: o T60 de cada um, as primeiras
            // reflexões da Sala, a cauda do Ambiente a crescer, o volume perto do Hall e sem ecos discretos.
            {
                auto comModo = [&] (int modo, float tam)
                {
                    R::Ajustes a = ajustes (tam);
                    a.modo = modo;
                    return a;
                };
                bool t60Modos = true, lisoModos = true, volModos = true;
                for (int modo : { (int) R::modoSala, (int) R::modoAmbiente })
                    for (float tam : { 0.0f, 0.5f, 1.0f })
                    {
                        const double alvo = R::t60Modo (modo, tam);
                        const double t = t60De (novo (comModo (modo, tam), impulso (alvo * 2.0 + 3.0)));
                        const double v = volumeV (novo (comModo (modo, tam), entra)), vHall = volumeV (novo (ajustes (tam), entra));
                        std::printf ("      Reverb %s, Tamanho %3.0f %%: T60 (500 Hz) %.2f s (botão %.2f s); volume %+.1f dB do Hall\n",
                                     modo == R::modoSala ? "Sala" : "Ambiente", tam * 100.0, t, alvo, v - vHall);
                        t60Modos = t60Modos && std::abs (t - alvo) < (modo == R::modoSala ? 0.2 : 0.25) * alvo;
                        volModos = volModos && std::abs (v - vHall) < (tam == 0.5f ? 1.5 : 3.0);
                    }
                // Energia (dB) em janelas de 50 ms da resposta a um impulso.
                auto janelas = [&] (const std::vector<float>& x)
                {
                    std::vector<double> e;
                    const size_t w = (size_t) (sr * 0.05);
                    for (size_t pos = 0; pos + w <= x.size(); pos += w)
                    {
                        double a = 0.0;
                        for (size_t k = pos; k < pos + w; ++k)
                            a += (double) x[k] * x[k];
                        e.push_back (10.0 * std::log10 (a + 1.0e-30));
                    }
                    return e;
                };
                auto picoEm = [&] (const std::vector<double>& e)
                {
                    return 0.05 * (double) (std::max_element (e.begin(), e.end()) - e.begin()) + 0.025;
                };
                const auto eHall = janelas (novo (ajustes (0.5f), impulso (2.0)));
                const auto eSala = janelas (novo (comModo (R::modoSala, 0.5f), impulso (2.0)));
                const auto eAmb = janelas (novo (comModo (R::modoAmbiente, 0.5f), impulso (2.0)));
                // Nos primeiros 50 ms: o Hall ainda quase não soa (as linhas têm 41 ms ou mais), a Sala já reflete.
                const double refl = eSala[0] - eHall[0];
                // O Ambiente: quanto sobe da janela dos 50 ms até ao pico.
                const double sobe = *std::max_element (eAmb.begin(), eAmb.end()) - eAmb[1];
                std::printf ("      Reverb: nos primeiros 50 ms a Sala está %+.1f dB acima do Hall; pico da energia: Hall %.0f ms, "
                             "Sala %.0f ms, Ambiente %.0f ms (sobe %.1f dB desde os 50 ms)\n",
                             refl, picoEm (eHall) * 1000.0, picoEm (eSala) * 1000.0, picoEm (eAmb) * 1000.0, sobe);
                for (int modo : { (int) R::modoSala, (int) R::modoAmbiente })
                {
                    const double eco = ecoMaisForte (novo (comModo (modo, 0.5f), impulso (1.5)));
                    std::printf ("      Reverb %s: eco mais forte sobre a média (1 ms, de 80 ms a 1 s) %+.1f dB\n",
                                 modo == R::modoSala ? "Sala" : "Ambiente", eco);
                    lisoModos = lisoModos && eco < 9.0;
                }
                verifica (t60Modos, "reverb: o T60 da Sala e do Ambiente bate com o botão Tamanho (±20 %, ±25 % no Ambiente)");
                verifica (refl > 10.0 && picoEm (eSala) < 0.1, "reverb: a Sala tem as primeiras reflexões logo à cabeça");
                verifica (picoEm (eAmb) > 0.3 && sobe > 12.0 && picoEm (eHall) < 0.15, "reverb: no Ambiente a cauda cresce devagar depois da nota (pico depois de 300 ms)");
                verifica (volModos, "reverb: a Sala e o Ambiente soam perto do volume do Hall (±1,5 dB a meio, ±3 dB nos extremos)");
                verifica (lisoModos, "reverb: a Sala e o Ambiente sem ecos discretos fortes (< +9 dB sobre a média)");

                // Trocar de modo a tocar: desce e volta a subir, sem estalido (os saltos de amostra para amostra
                // não passam do dobro dos de antes da troca).
                std::vector<float> x ((size_t) (sr * 3.0));
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
                const auto y = novo (ajustes (0.5f), x, nullptr, [] (R::Ajustes& a, double t)
                                     { a.modo = t < 1.0 ? R::modoHall : t < 2.0 ? R::modoAmbiente : R::modoSala; });
                double antes = 0.0, troca = 0.0;
                for (size_t i = 2; i < y.size(); ++i)
                {
                    const double t = (double) i / sr, d2 = std::abs ((double) y[i] - 2.0 * y[i - 1] + y[i - 2]);
                    if (t > 0.6 && t < 0.99) antes = juce::jmax (antes, d2);
                    if ((t > 0.99 && t < 1.2) || (t > 1.99 && t < 2.2)) troca = juce::jmax (troca, d2);
                }
                std::printf ("      Reverb a trocar de modo a tocar: maior salto (2.ª diferença) %.5f, antes da troca %.5f\n", troca, antes);
                verifica (todosFinitos (y) && troca < 2.0 * antes, "reverb: trocar de modo a tocar não estala");
            }

            // 1c. (v0.86) A Mola (cadeia de passa-tudos dentro de uma linha, como Välimäki/Parker/Abel), a entrada
            // estéreo e a prateleira dos graves.
            {
                auto mola = [&] (float tam, float tensao)
                {
                    R::Ajustes a = ajustes (tam);
                    a.modo = R::modoMola;
                    a.tensao = tensao;
                    return a;
                };
                bool t60Mola = true, volMola = true;
                for (float tam : { 0.0f, 0.5f, 1.0f })
                {
                    const double alvo = R::t60Modo (R::modoMola, tam);
                    const double t = t60De (novo (mola (tam, 0.5f), impulso (alvo * 2.0 + 3.0)));
                    const double v = volumeV (novo (mola (tam, 0.5f), entra)), vHall = volumeV (novo (ajustes (tam), entra));
                    std::printf ("      Reverb Mola, Tamanho %3.0f %%: T60 (500 Hz) %.2f s (botão %.2f s); volume %+.1f dB do Hall\n",
                                 tam * 100.0, t, alvo, v - vHall);
                    t60Mola = t60Mola && std::abs (t - alvo) < 0.3 * alvo;
                    volMola = volMola && std::abs (v - vHall) < (tam == 0.5f ? 1.5 : 3.0);
                }
                // A Tensão muda o som (a dispersão), sem mudar muito o volume.
                const auto mBaixa = novo (mola (0.5f, 0.0f), entra), mAlta = novo (mola (0.5f, 1.0f), entra);
                double dif = 0.0, ref = 0.0;
                for (size_t i = 0; i < mBaixa.size(); ++i)
                {
                    dif += ((double) mBaixa[i] - mAlta[i]) * ((double) mBaixa[i] - mAlta[i]);
                    ref += (double) mBaixa[i] * mBaixa[i];
                }
                const double tensaoDb = 10.0 * std::log10 (dif / (ref + 1.0e-30) + 1.0e-30);
                const double tensaoVol = volumeV (mAlta) - volumeV (mBaixa);
                std::printf ("      Reverb Mola: Tensão 0 contra 100 %%: diferença %.1f dB do sinal, volume %+.1f dB\n", tensaoDb, tensaoVol);
                verifica (t60Mola, "reverb: o T60 da Mola bate com o botão Tamanho (±30 %)");
                verifica (volMola, "reverb: a Mola soa perto do volume do Hall (±1,5 dB a meio, ±3 dB nos extremos)");
                verifica (tensaoDb > -10.0 && std::abs (tensaoVol) < 2.0, "reverb: a Tensão da mola muda o som sem mudar o volume (±2 dB)");

                // Trocar para a Mola e de volta a tocar, sem estalido; a Mola com Hold fica estável.
                std::vector<float> x ((size_t) (sr * 3.0));
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
                const auto y = novo (ajustes (0.5f), x, nullptr, [] (R::Ajustes& a, double t)
                                     { a.modo = t < 1.0 ? R::modoHall : t < 2.0 ? R::modoMola : R::modoHall; });
                double antes = 0.0, troca = 0.0;
                for (size_t i = 2; i < y.size(); ++i)
                {
                    const double t = (double) i / sr, d2 = std::abs ((double) y[i] - 2.0 * y[i - 1] + y[i - 2]);
                    if (t > 0.6 && t < 0.99) antes = juce::jmax (antes, d2);
                    if ((t > 0.99 && t < 1.2) || (t > 1.99 && t < 2.2)) troca = juce::jmax (troca, d2);
                }
                std::printf ("      Reverb a trocar para a Mola a tocar: maior salto %.5f, antes da troca %.5f\n", troca, antes);
                verifica (todosFinitos (y) && troca < 2.0 * antes, "reverb: trocar para a Mola e de volta a tocar não estala");
                {
                    std::vector<float> xh ((size_t) (sr * 14.0), 0.0f);
                    for (size_t i = 0; i < (size_t) (sr * 2.0) && i < entra.size(); ++i)
                        xh[i] = entra[i];
                    R::Ajustes a = mola (0.5f, 0.5f);
                    const auto l = novo (a, xh, nullptr, [] (R::Ajustes& b, double t) { b.hold = t >= 2.5; });
                    const auto jan = rmsJanelas (l, 3.5, 13.5, 1.0);
                    std::printf ("      Mola com Hold: 10 s com o volume a variar %.2f dB\n", variacao (jan));
                    verifica (variacao (jan) < 0.5 && jan.front() > -100.0, "reverb: a Mola com o Hold fica estável (±0,5 dB)");
                }

                // 1d. (v0.95) O Plate (tanque de Dattorro) e o Shimmer (o Hall com a cauda a subir uma oitava).
                {
                    auto modoDe = [&] (int modo, float tam)
                    {
                        R::Ajustes a = ajustes (tam);
                        a.modo = modo;
                        return a;
                    };
                    bool t60Plate = true, volNovos = true;
                    for (float tam : { 0.0f, 0.5f, 1.0f })
                    {
                        const double alvo = R::t60Modo (R::modoPlate, tam);
                        const double t = t60De (novo (modoDe (R::modoPlate, tam), impulso (alvo * 2.0 + 3.0)));
                        const double vHall = volumeV (novo (ajustes (tam), entra));
                        const double vPlate = volumeV (novo (modoDe (R::modoPlate, tam), entra)), vShim = volumeV (novo (modoDe (R::modoShimmer, tam), entra));
                        std::printf ("      Reverb Plate, Tamanho %3.0f %%: T60 (500 Hz) %.2f s (botão %.2f s); volume %+.1f dB do Hall; Shimmer %+.1f dB\n",
                                     tam * 100.0, t, alvo, vPlate - vHall, vShim - vHall);
                        t60Plate = t60Plate && std::abs (t - alvo) < 0.3 * alvo;
                        volNovos = volNovos && std::abs (vPlate - vHall) < (tam == 0.5f ? 1.5 : 3.0) && std::abs (vShim - vHall) < (tam == 0.5f ? 1.5 : 3.0);
                    }
                    verifica (t60Plate, "reverb: o T60 do Plate bate com o botão Tamanho (±30 %)");
                    verifica (volNovos, "reverb: o Plate e o Shimmer soam perto do volume do Hall (±1,5 dB a meio, ±3 dB nos extremos)");

                    // O Shimmer sobe a cauda uma oitava: um 440 Hz curto deixa uma cauda com 880 Hz; no Hall não.
                    auto goertzel = [&] (const std::vector<float>& v, double hz, double t0, double t1)
                    {
                        const double w = juce::MathConstants<double>::twoPi * hz / sr;
                        double re = 0.0, im = 0.0;
                        for (size_t i = (size_t) (t0 * sr); i < (size_t) (t1 * sr) && i < v.size(); ++i)
                        {
                            re += v[i] * std::cos (w * (double) i);
                            im += v[i] * std::sin (w * (double) i);
                        }
                        return 10.0 * std::log10 (re * re + im * im + 1.0e-30);
                    };
                    std::vector<float> nota ((size_t) (sr * 4.0), 0.0f);
                    for (size_t i = 0; i < (size_t) (sr * 0.4); ++i)
                        nota[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (double) i / sr);
                    const auto cHall = novo (ajustes (0.5f), nota), cShim = novo (modoDe (R::modoShimmer, 0.5f), nota), cPlate = novo (modoDe (R::modoPlate, 0.5f), nota);
                    const double oitHall = goertzel (cHall, 880.0, 1.0, 3.0) - goertzel (cHall, 440.0, 1.0, 3.0);
                    const double oitShim = goertzel (cShim, 880.0, 1.0, 3.0) - goertzel (cShim, 440.0, 1.0, 3.0);
                    std::printf ("      Reverb Shimmer: o 880 Hz da cauda contra o 440 Hz: Shimmer %+.1f dB, Hall %+.1f dB\n", oitShim, oitHall);
                    verifica (todosFinitos (cPlate) && todosFinitos (cShim) && oitShim > oitHall + 15.0 && oitShim > -25.0,
                              "reverb: o Shimmer sobe a cauda uma oitava (o 880 Hz da cauda a menos de 25 dB do 440 Hz, 15 dB acima do Hall)");

                    // Trocar para o Plate e para o Shimmer a tocar não estala; os dois com Hold ficam estáveis.
                    std::vector<float> x ((size_t) (sr * 4.0));
                    for (size_t i = 0; i < x.size(); ++i)
                        x[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
                    const auto y = novo (ajustes (0.5f), x, nullptr, [] (R::Ajustes& a, double t)
                                         { a.modo = t < 1.0 ? R::modoHall : t < 2.0 ? R::modoPlate : t < 3.0 ? R::modoShimmer : R::modoHall; });
                    double antes = 0.0, troca = 0.0;
                    for (size_t i = 2; i < y.size(); ++i)
                    {
                        const double t = (double) i / sr, d2 = std::abs ((double) y[i] - 2.0 * y[i - 1] + y[i - 2]);
                        if (t > 0.6 && t < 0.99) antes = juce::jmax (antes, d2);
                        if ((t > 0.99 && t < 1.2) || (t > 1.99 && t < 2.2) || (t > 2.99 && t < 3.2)) troca = juce::jmax (troca, d2);
                    }
                    std::printf ("      Reverb a trocar para o Plate e o Shimmer a tocar: maior salto %.5f, antes da troca %.5f\n", troca, antes);
                    verifica (todosFinitos (y) && troca < 2.0 * antes, "reverb: trocar para o Plate e o Shimmer e de volta a tocar não estala");
                    for (int modo : { (int) R::modoPlate, (int) R::modoShimmer })
                    {
                        std::vector<float> xh ((size_t) (sr * 14.0), 0.0f);
                        for (size_t i = 0; i < (size_t) (sr * 2.0) && i < entra.size(); ++i)
                            xh[i] = entra[i];
                        R::Ajustes a = modoDe (modo, 0.5f);
                        const auto l = novo (a, xh, nullptr, [] (R::Ajustes& b, double t) { b.hold = t >= 2.5; });
                        const auto jan = rmsJanelas (l, 3.5, 13.5, 1.0);
                        std::printf ("      %s com Hold: 10 s com o volume a variar %.2f dB\n", modo == (int) R::modoPlate ? "Plate" : "Shimmer", variacao (jan));
                        verifica (variacao (jan) < 0.5 && jan.front() > -100.0, modo == (int) R::modoPlate ? "reverb: o Plate com o Hold fica estável (±0,5 dB)" : "reverb: o Shimmer com o Hold fica estável (±0,5 dB)");
                    }
                }

                // Entrada estéreo: com L e R diferentes a cauda é mais larga do que com mono; com mono, L e R
                // continuam a ser as duas metades das mesmas linhas (o Hall de antes).
                auto correlacao = [&] (const std::vector<float>& inL, const std::vector<float>& inR)
                {
                    R rv;
                    rv.prepare (sr, bloco);
                    R::Ajustes a = ajustes (0.5f);
                    std::vector<float> l (inL.size()), r (inL.size());
                    for (size_t pos = 0; pos < inL.size(); pos += (size_t) bloco)
                    {
                        const int k = (int) juce::jmin ((size_t) bloco, inL.size() - pos);
                        rv.process (inL.data() + pos, inR.data() + pos, l.data() + pos, r.data() + pos, k, a);
                    }
                    double lr = 0.0, ll = 0.0, rr = 0.0;
                    for (size_t i = (size_t) sr; i < l.size(); ++i)
                    {
                        lr += (double) l[i] * r[i]; ll += (double) l[i] * l[i]; rr += (double) r[i] * r[i];
                    }
                    return lr / std::sqrt (ll * rr + 1.0e-30);
                };
                juce::Random rng (11);
                std::vector<float> nL ((size_t) (sr * 4.0)), nR (nL.size());
                for (size_t i = 0; i < nL.size(); ++i)
                {
                    nL[i] = 0.1f * (rng.nextFloat() * 2.0f - 1.0f);
                    nR[i] = 0.1f * (rng.nextFloat() * 2.0f - 1.0f);
                }
                const double cMono = correlacao (nL, nL), cEst = correlacao (nL, nR);
                std::printf ("      Reverb, correlação L/R da cauda: entrada mono %.2f, entrada estéreo %.2f\n", cMono, cEst);
                verifica (std::abs (cEst) < std::abs (cMono) + 0.05 && std::abs (cEst) < 0.3,
                          "reverb: com a entrada estéreo a cauda fica larga (L e R pouco correlacionados)");

                // A prateleira dos graves: a cauda abaixo dos 200 Hz morre mais depressa do que a dos 500 Hz.
                auto t60Em = [&] (const std::vector<float>& x, double hz)
                {
                    juce::dsp::IIR::Filter<float> f1, f2;
                    *f1.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sr, hz, 1.41f);
                    *f2.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sr, hz, 1.41f);
                    std::vector<double> e (x.size());
                    for (size_t i = 0; i < x.size(); ++i)
                    {
                        const double v = f2.processSample (f1.processSample (x[i]));
                        e[i] = v * v;
                    }
                    double soma = 0.0;
                    for (size_t i = e.size(); i-- > 0;)
                        e[i] = (soma += e[i]);
                    double t5 = -1.0, t35 = -1.0;
                    for (size_t i = 0; i < e.size() && t35 < 0.0; ++i)
                    {
                        const double db = 10.0 * std::log10 (e[i] / e[0] + 1.0e-30);
                        if (t5 < 0.0 && db < -5.0) t5 = (double) i / sr;
                        if (db < -35.0) t35 = (double) i / sr;
                    }
                    return t5 > 0.0 && t35 > 0.0 ? 2.0 * (t35 - t5) : -1.0;
                };
                const auto ih = novo (ajustes (1.0f), impulso (14.0));
                const double t100 = t60Em (ih, 100.0), t500 = t60Em (ih, 500.0);
                std::printf ("      Reverb Hall 100 %%: T60 aos 100 Hz %.2f s, aos 500 Hz %.2f s\n", t100, t500);
                verifica (t100 > 0.0 && t100 < 0.9 * t500, "reverb: os graves da cauda morrem mais depressa (não embola)");
            }

            // 1d. (v0.86) No processador: o Tom e o Ducking.
            {
                verifica (std::abs (BactoneProcessor::corteAgudosDoTom (50.0f, R::modoHall) - 1200.0f) < 1.0f
                              && BactoneProcessor::corteAgudosDoTom (100.0f, R::modoHall) > 4000.0f
                              && BactoneProcessor::corteAgudosDoTom (0.0f, R::modoHall) < 400.0f,
                          "reverb: o Tom a meio deixa o corte de sempre (1,2 kHz), e vai de 300 Hz a 4,8 kHz");
                // Ducking: enquanto se toca o reverb fica mais baixo; na cauda, igual.
                auto mede = [&] (float duck)
                {
                    BactoneProcessor p;
                    p.setPlayConfigDetails (1, 2, sr, bloco);
                    liga (p, "gate_on", 0.0f);
                    liga (p, "reverb_on", 1.0f);
                    liga (p, "reverb_mix", 100.0f);
                    liga (p, "reverb_duck", duck);
                    p.prepareToPlay (sr, bloco);
                    const auto fr = sintetica::frase (sr);
                    juce::AudioBuffer<float> buf (2, bloco);
                    juce::MidiBuffer midi;
                    double toca = 0.0, cauda = 0.0;
                    for (int pos = 0; pos < (int) (sr * 4.0); pos += bloco)
                    {
                        buf.clear();
                        if (pos + bloco <= (int) (sr * 2.0))
                            buf.copyFrom (0, 0, fr, 0, pos, bloco);
                        p.processBlock (buf, midi);
                        for (int i = 0; i < bloco; ++i)
                        {
                            const double v = buf.getSample (0, i), t = (double) (pos + i) / sr;
                            if (t >= 0.5 && t < 2.0) toca += v * v;
                            if (t >= 2.8 && t < 4.0) cauda += v * v;
                        }
                    }
                    return std::make_pair (10.0 * std::log10 (toca + 1.0e-30), 10.0 * std::log10 (cauda + 1.0e-30));
                };
                const auto sem = mede (0.0f), com = mede (100.0f);
                std::printf ("      Reverb Ducking 100 %%: a tocar %+.1f dB, na cauda %+.1f dB (contra sem ducking)\n",
                             com.first - sem.first, com.second - sem.second);
                verifica (com.first < sem.first - 2.0 && std::abs (com.second - sem.second) < 1.5,
                          "reverb: o Ducking baixa o reverb enquanto se toca e deixa a cauda");
            }

            // 2. Hold durante 30 s: o volume não mexe (±0,5 dB) e não estala ao entrar nem ao sair.
            auto entradaCurta = [&] (double segundos, double total)
            {
                std::vector<float> x ((size_t) (sr * total), 0.0f);
                const size_t n = (size_t) (sr * segundos), fade = (size_t) (sr * 0.05);
                for (size_t i = 0; i < n && i < entra.size(); ++i)
                    x[i] = entra[i] * (i + fade > n ? (float) (n - i) / (float) fade : 1.0f);
                return x;
            };
            bool holdEstavel = true, holdSemEstalo = true;
            {
                const auto x = entradaCurta (2.0, 34.5);
                std::vector<float> r;
                const auto l = novo (ajustes (0.5f), x, &r, [] (R::Ajustes& a, double t) { a.hold = t >= 2.5 && t < 32.5; });
                const auto jan = rmsJanelas (l, 3.5, 32.5, 1.0), janR = rmsJanelas (r, 3.5, 32.5, 1.0);
                const double v = juce::jmax (variacao (jan), variacao (janR));
                const double antes = agudosMax (l, 2.2, 2.45), entrar = agudosMax (l, 2.45, 2.7);
                const double durante = agudosMax (l, 32.2, 32.45), sair = agudosMax (l, 32.45, 32.8);
                std::printf ("      Hold: 29 s com o volume a variar %.2f dB (de %.1f a %.1f dB); agudos ao entrar %+.1f dB, ao sair %+.1f dB\n",
                             v, jan.front(), jan.back(), entrar - antes, sair - durante);
                holdEstavel = holdEstavel && v < 0.5 && jan.front() > -100.0;
                holdSemEstalo = holdSemEstalo && entrar < antes + 3.0 && sair < durante + 3.0;
            }
            verifica (holdEstavel, "reverb: com o Hold, 30 s com o volume estável (±0,5 dB)");
            verifica (holdSemEstalo, "reverb: o Hold entra e sai sem estalido (cruzamento de 80 ms)");

           #if TONEDRAW_CONTA_RESERVAS
            {
                // 3. Sem reservas de memória: o Tamanho a mudar e o hold a ligar e desligar.
                R rv;
                rv.prepare (sr, bloco);
                std::vector<float> x (entra.begin(), entra.begin() + bloco * 400), l ((size_t) bloco), r ((size_t) bloco);
                int reservas = 0;
                for (int b = 0; b < 400; ++b)
                {
                    R::Ajustes a;
                    a.tamanho = (float) (b % 10) * 0.1f;
                    a.hold = (b / 40) % 3 == 1;
                    reservasFeitas = 0;
                    contaReservas = b > 2;
                    rv.process (x.data() + b * bloco, x.data() + b * bloco, l.data(), r.data(), bloco, a);
                    contaReservas = false;
                    reservas += reservasFeitas;
                }
                verifica (reservas == 0, "reverb: não reserva memória na thread de áudio");
            }
           #endif

            // 4. CPU (microssegundos por bloco de 256).
            {
                auto mic = [&] (R::Ajustes a)
                {
                    R rv;
                    rv.prepare (sr, bloco);
                    std::vector<float> l ((size_t) bloco), r ((size_t) bloco);
                    const int blocos = (int) (entra.size() / (size_t) bloco);
                    for (int b = 0; b < 100; ++b)
                        rv.process (entra.data() + b * bloco, entra.data() + b * bloco, l.data(), r.data(), bloco, a);
                    const auto inicio = juce::Time::getHighResolutionTicks();
                    for (int b = 0; b < blocos; ++b)
                        rv.process (entra.data() + b * bloco, entra.data() + b * bloco, l.data(), r.data(), bloco, a);
                    return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
                };
                juce::String linha;
                double pior = 0.0;
                {
                    pior = mic (ajustes (0.5f));
                    linha << "Hall " << juce::String (pior, 1) << "  ";
                }
                {
                    // O de antes (o do JUCE), para comparar.
                    juce::dsp::Reverb rv;
                    rv.prepare ({ sr, (juce::uint32) bloco, 2 });
                    std::vector<float> l ((size_t) bloco), r ((size_t) bloco);
                    const int blocos = (int) (entra.size() / (size_t) bloco);
                    const auto inicio = juce::Time::getHighResolutionTicks();
                    for (int b = 0; b < blocos; ++b)
                    {
                        std::copy (entra.begin() + b * bloco, entra.begin() + (b + 1) * bloco, l.begin());
                        std::copy (l.begin(), l.end(), r.begin());
                        float* ch[] = { l.data(), r.data() };
                        juce::dsp::AudioBlock<float> bl (ch, 2, (size_t) bloco);
                        juce::dsp::ProcessContextReplacing<float> c (bl);
                        rv.process (c);
                    }
                    linha << "(antes, o do JUCE: " << juce::String (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6, 1) << ")";
                }
                std::printf ("      Reverb, CPU por bloco de 256 (us): %s\n", linha.toRawUTF8());
                verificaTempo (pior < 0.05 * bloco / sr * 1.0e6, "reverb: gasta menos de 5 % de um bloco");
            }

            // 5. No processador: o botão Hold mantém a cauda; desligado, a cauda morre.
            {
                auto cauda = [&] (bool hold)
                {
                    BactoneProcessor p;
                    p.setPlayConfigDetails (1, 2, sr, bloco);
                    liga (p, "gate_on", 0.0f);
                    liga (p, "reverb_on", 1.0f);
                    liga (p, "reverb_mix", 40.0f);
                    p.prepareToPlay (sr, bloco);
                    const auto fr = sintetica::frase (sr);
                    juce::AudioBuffer<float> buf (2, bloco);
                    juce::MidiBuffer midi;
                    double s = 0.0;
                    for (int pos = 0, b = 0; pos < (int) (sr * 16.0); pos += bloco, ++b)
                    {
                        buf.clear();
                        if (pos + bloco <= (int) (sr * 2.0))
                            buf.copyFrom (0, 0, fr, 0, pos, bloco);
                        if (pos == bloco * (int) (2.2 * sr / bloco))
                            liga (p, "reverb_hold", hold ? 1.0f : 0.0f);
                        p.processBlock (buf, midi);
                        if (pos >= (int) (sr * 15.0))
                            for (int i = 0; i < bloco; ++i)
                                s += (double) buf.getSample (0, i) * buf.getSample (0, i);
                    }
                    return 10.0 * std::log10 (s / (sr * 1.0) + 1.0e-30);
                };
                const double com = cauda (true), sem = cauda (false);
                std::printf ("      Hold no processador: aos 15 s, com Hold %.1f dB, sem %.1f dB\n", com, sem);
                verifica (com > -100.0 && com > sem + 30.0, "reverb: o botão Hold segura a cauda no processador");
            }

            // 6. (v0.57, «melhora o reverb, é fraco») A força do reverb no processador, com a Mistura a 50 %
            // e o Tamanho de origem.
            {
                // Ruído constante: o que o reverb junta (com ele ligado, menos o som direto) contra o som sem reverb.
                // v0.60, reverb_lowcut e reverb_highcut fixos: mede-se com ruído só entre 250 e 700 Hz, dentro do
                // que os cortes deixam passar (aí o volume é o de antes); o ruído branco perde os graves e os agudos.
                auto corre = [&] (bool on, float mistura, bool naBanda)
                {
                    BactoneProcessor p;
                    p.setPlayConfigDetails (1, 2, sr, bloco);
                    liga (p, "gate_on", 0.0f);
                    liga (p, "reverb_on", on ? 1.0f : 0.0f);
                    liga (p, "reverb_mix", mistura);
                    p.prepareToPlay (sr, bloco);
                    juce::Random rng (5);
                    juce::AudioBuffer<float> buf (2, bloco);
                    juce::MidiBuffer midi;
                    std::vector<float> y;
                    std::array<juce::IIRFilter, 8> banda;   // reverb_lowcut/reverb_highcut: quatro passa-altos a 250 Hz e quatro passa-baixos a 700 Hz
                    for (size_t k = 0; k < 4; ++k)
                    {
                        banda[k].setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 250.0));
                        banda[4 + k].setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 700.0));
                    }
                    for (int pos = 0; pos < (int) (sr * 4.0); pos += bloco)
                    {
                        buf.clear();
                        for (int i = 0; i < bloco; ++i)
                        {
                            float x = 0.05f * (rng.nextFloat() * 2.0f - 1.0f);
                            if (naBanda)
                            {
                                for (auto& f : banda)
                                    x = f.processSingleSampleRaw (x);
                                x *= 4.0f;
                            }
                            buf.setSample (0, i, x);
                        }
                        p.processBlock (buf, midi);
                        for (int i = 0; i < bloco; ++i)
                            y.push_back (buf.getSample (0, i));
                    }
                    return y;
                };
                auto mede = [&] (float mistura, bool naBanda)
                {
                    const auto seco = corre (false, 0.0f, naBanda);
                    const auto com = corre (true, mistura, naBanda);
                    double ew = 0.0, ed = 0.0;
                    for (size_t i = (size_t) (sr * 2.5); i < com.size(); ++i)
                    {
                        const double w = com[i] - seco[i] * (1.0 - mistura * 0.004);   // o direto desce 0,4 x a Mistura
                        ew += w * w;
                        ed += (double) seco[i] * seco[i];
                    }
                    return 10.0 * std::log10 (ew / ed);
                };
                const double m50 = mede (50.0f, true), m20 = mede (20.0f, true), branco50 = mede (50.0f, false);
                std::printf ("      Reverb no processador (ruído constante, reverb_lowcut e reverb_highcut fixos): o reverb contra o som sem ele, de 250 a 700 Hz Mistura 20 %% %+.1f dB, 50 %% %+.1f dB; ruído branco, 50 %% %+.1f dB\n", m20, m50, branco50);
                verifica (std::abs (m50 + 7.4) < 1.5 && branco50 < -15.0,
                          "reverb (v0.60): com a Mistura a 50 %, dentro da banda que os cortes fixos deixam o volume do Hall é o de antes (-7,4 dB ±1,5 contra o som sem reverb)");
            }
        }

        {
            // --- O delay (v0.62 e v0.63): um só, a fita com duas cabeças, em estéreo; repetições até 110 %, ducking ---
            using D = fx::Delay;
            const double doisPi = juce::MathConstants<double>::twoPi;
            // O fx::Delay sozinho: 'x' entra nos dois lados; sai só o que o delay junta (as repetições).
            struct Par { std::vector<float> e, d; bool parado = false; };
            auto correDelay = [&] (D::Ajustes a, const std::vector<float>& x, bool estereo = true,
                                   std::function<void (D::Ajustes&, double)> muda = {})
            {
                D d;
                d.prepare (sr);
                Par y { std::vector<float> (x.size(), 0.0f), std::vector<float> (x.size(), 0.0f) };
                std::vector<float> le ((size_t) bloco), ld ((size_t) bloco);
                for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco)
                {
                    if (muda)
                        muda (a, (double) pos / sr);
                    std::copy (x.begin() + (long) pos, x.begin() + (long) pos + bloco, le.begin());
                    ld = le;
                    d.ajusta (a);
                    d.processa (le.data(), estereo ? ld.data() : nullptr, bloco);
                    for (size_t k = 0; k < (size_t) bloco; ++k)
                    {
                        y.e[pos + k] = le[k] - x[pos + k];
                        y.d[pos + k] = (estereo ? ld[k] : le[k]) - x[pos + k];
                    }
                }
                y.parado = d.parado();
                return y;
            };
            // A máquina perfeita: sem Fita, sem cortes, só as repetições, ao meio.
            auto limpo = [] (float tempoMs)
            {
                D::Ajustes a;
                a.tempoMs = tempoMs;
                a.fita = 0.0f;
                a.corteGraves = D::graveDesligado;
                a.corteAgudos = D::agudoDesligado;
                a.mistura = 1.0f;
                a.repeticoes = 0.0f;
                a.largura = 0.0f;
                return a;
            };
            auto dbD = [&] (const std::vector<float>& y, double de, double ate)
            {
                double s = 1.0e-30;
                for (size_t k = (size_t) (de * sr); k < (size_t) (ate * sr) && k < y.size(); ++k)
                    s += (double) y[k] * y[k];
                return 10.0 * std::log10 (s / ((ate - de) * sr));
            };
            auto tomD = [&] (double hz, double dura, double total)
            {
                std::vector<float> x ((size_t) (sr * total), 0.0f);
                const size_t n = (size_t) (sr * dura), fade = (size_t) (sr * 0.004);
                for (size_t k = 0; k < n; ++k)
                    x[k] = 0.2f * (float) std::sin (doisPi * hz * (double) k / sr)
                           * juce::jmin (1.0f, (float) k / (float) fade, (float) (n - k) / (float) fade);
                return x;
            };
            // A frequência (Hz) pelas passagens por zero a subir, entre dois instantes.
            auto hzD = [&] (const std::vector<float>& y, double de, double ate)
            {
                double primeiro = -1.0, ultimo = -1.0;
                int n = 0;
                for (size_t k = (size_t) (de * sr); k + 1 < (size_t) (ate * sr) && k + 1 < y.size(); ++k)
                    if (y[k] <= 0.0f && y[k + 1] > 0.0f)
                    {
                        const double onde = (double) k + (double) (-y[k]) / (double) (y[k + 1] - y[k]);
                        if (primeiro < 0.0) primeiro = onde;
                        ultimo = onde;
                        ++n;
                    }
                return n > 1 ? (double) (n - 1) * sr / (ultimo - primeiro) : 0.0;
            };

            // 1. Sem Fita a máquina é perfeita: um estalido volta no tempo certo, com o mesmo tamanho; e a
            // meio de duas amostras (o pior caso da interpolação) os 8 kHz perdem menos de 0,5 dB (a
            // interpolação linear de antes perdia 1,25 dB em cada passagem).
            {
                std::vector<float> x ((size_t) (sr * 1.0), 0.0f);
                const size_t onde = (size_t) (sr * 0.1), tempo = (size_t) std::lround (sr * 0.3);
                x[onde] = 0.5f;
                const auto y = correDelay (limpo (300.0f), x, false);
                size_t pico = 0;
                for (size_t k = 0; k < y.e.size(); ++k)
                    if (std::abs (y.e[k]) > std::abs (y.e[pico])) pico = k;
                const float meiaAmostra = (float) (((double) tempo + 0.5) / sr * 1000.0);
                const auto x8 = tomD (8000.0, 0.1, 0.6);
                const double direto = dbD (x8, 0.02, 0.08);
                const double inteiro = dbD (correDelay (limpo (300.0f), x8, false).e, 0.32, 0.38) - direto;
                const double meio = dbD (correDelay (limpo (meiaAmostra), x8, false).e, 0.32, 0.38) - direto;
                std::printf ("      Delay sem Fita: um estalido aos %zu volta aos %zu (pedido %zu) com %.3f (entrou 0,500); 8 kHz na 1.a repetição %+.2f dB "
                             "(tempo inteiro) e %+.2f dB (a meio de duas amostras)\n", onde, pico, onde + tempo, y.e[pico], inteiro, meio);
                verifica (pico == onde + tempo && std::abs (y.e[pico] - 0.5f) < 0.005f, "delay: sem Fita, a repetição volta no tempo certo e com o mesmo tamanho");
                verifica (std::abs (inteiro) < 0.1 && meio > -0.5, "delay: a leitura da fita quase não tira agudos (menos de 0,5 dB aos 8 kHz)");
            }

            // 2. A física da fita: o que já está gravado sai à razão das velocidades (agora / quando se
            // gravou). Com um tom de 440 Hz na fita, passar o Tempo para metade fá-lo sair uma oitava acima;
            // para o dobro, uma oitava abaixo. Depois de a fita dar a volta, tudo volta ao tom certo.
            {
                const auto x = tomD (440.0, 1.0, 2.0);
                auto mudaPara = [] (float antes, float depois)
                {
                    return [=] (D::Ajustes& a, double t) { a.tempoMs = t >= 1.0 ? depois : antes; };
                };
                const auto sobe = correDelay (limpo (400.0f), x, false, mudaPara (400.0f, 200.0f));
                const auto desce = correDelay (limpo (200.0f), x, false, mudaPara (200.0f, 400.0f));
                const double antes = hzD (sobe.e, 0.6, 0.95), acima = hzD (sobe.e, 1.15, 1.22), abaixo = hzD (desce.e, 1.2, 1.3);
                std::printf ("      Delay, a fita: 440 Hz gravados saem a %.1f Hz; Tempo para metade %.0f Hz (uma oitava acima, 880); para o dobro %.0f Hz (220)\n",
                             antes, acima, abaixo);
                verifica (std::abs (antes - 440.0) < 1.0 && acima > 780.0 && acima < 890.0 && abaixo > 212.0 && abaixo < 250.0
                          && todosFinitos (sobe.e) && todosFinitos (desce.e),
                          "delay: mudar o Tempo faz o que está na fita subir ou descer de tom, como numa máquina");
            }

            // 3. A Fita: a afinação das repetições oscila (o período de um tom de 1 kHz varia), elas perdem
            // agudos e os picos ficam mais redondos. A 0 %, nada disso.
            {
                auto variacao = [&] (float fita)
                {
                    auto a = limpo (300.0f);
                    a.fita = fita;
                    const auto y = correDelay (a, tomD (1000.0, 6.0, 6.0), false).e;
                    std::vector<double> periodos;
                    double ultimo = -1.0;
                    for (size_t k = (size_t) (sr * 1.0); k + 1 < (size_t) (sr * 5.5); ++k)
                        if (y[k] <= 0.0f && y[k + 1] > 0.0f)
                        {
                            const double onde = (double) k + (double) (-y[k]) / (double) (y[k + 1] - y[k]);
                            if (ultimo >= 0.0)
                                periodos.push_back (onde - ultimo);
                            ultimo = onde;
                        }
                    double m = 0.0, v = 0.0;
                    for (auto pp : periodos) m += pp;
                    m /= (double) juce::jmax ((size_t) 1, periodos.size());
                    for (auto pp : periodos) v += (pp - m) * (pp - m);
                    return std::sqrt (v / (double) juce::jmax ((size_t) 1, periodos.size())) / m * 100.0;   // % do período
                };
                auto agudos = [&] (float fita)
                {
                    auto a = limpo (300.0f);
                    a.fita = fita;
                    const auto x6 = tomD (6000.0, 0.1, 0.6);
                    return dbD (correDelay (a, x6, false).e, 0.32, 0.38) - dbD (x6, 0.02, 0.08);
                };
                const double v0 = variacao (0.0f), v35 = variacao (D::fitaOrigem), v100 = variacao (1.0f);
                const double a0 = agudos (0.0f), a35 = agudos (D::fitaOrigem), a100 = agudos (1.0f);
                std::printf ("      Delay, Fita 0 -> %.0f -> 100 %%: a afinação das repetições varia %.4f -> %.3f -> %.3f %%; 6 kHz na 1.a repetição %+.1f -> %+.1f -> %+.1f dB\n",
                             D::fitaOrigem * 100.0f, v0, v35, v100, a0, a35, a100);
                verifica (v0 < 0.01 && v35 > 0.03 && v100 > 2.0 * v35 && v100 < 1.0, "delay: a Fita faz a afinação das repetições oscilar (e a 0 % não)");
                verifica (std::abs (a0) < 0.2 && a35 < -1.0 && a100 < a35 - 6.0, "delay: a Fita tira agudos às repetições (e a 0 % não)");
            }

            // 3b. (v0.63) Como numa fita, a perda de agudos vai com a velocidade: Tempos curtos mais vivos,
            // compridos mais escuros. Sem Fita o Tempo não muda o tom. E abaixo da Fita de origem conta menos.
            {
                auto agudos = [&] (float fita, float tempoMs)
                {
                    auto a = limpo (tempoMs);
                    a.fita = fita;
                    const double t = tempoMs * 0.001, dura = juce::jmin (0.4, t * 0.8);
                    const auto x6 = tomD (6000.0, dura, t + dura + 0.2);
                    return dbD (correDelay (a, x6, false).e, t + 0.25 * dura, t + 0.75 * dura) - dbD (x6, 0.25 * dura, 0.75 * dura);
                };
                const float f = D::fitaOrigem;
                const double c190 = agudos (f, 190.0f), c380 = agudos (f, 380.0f), c760 = agudos (f, 760.0f), c1500 = agudos (f, 1500.0f);
                const double l1500 = agudos (0.0f, 1500.0f), p380 = agudos (0.05f, 380.0f), p1500 = agudos (0.05f, 1500.0f);
                std::printf ("      Delay, agudos pela velocidade da fita (6 kHz na 1.a repetição, Fita %.0f %%): Tempo 190 ms %+.1f dB, 380 ms %+.1f, 760 ms %+.1f, 1500 ms %+.1f; "
                             "sem Fita a 1500 ms %+.2f; com Fita 5 %% %+.1f -> %+.1f\n", f * 100.0f, c190, c380, c760, c1500, l1500, p380, p1500);
                verifica (c190 > c380 + 1.5 && c760 < c380 - 4.0 && c1500 < c760 - 6.0,
                          "delay (v0.63): Tempos compridos = fita devagar = repetições mais escuras (e curtos mais vivos)");
                verifica (std::abs (l1500) < 0.2 && p1500 > p380 - 1.5,
                          "delay (v0.63): sem Fita o Tempo não muda o tom, e com pouca Fita quase não");
                verifica (std::abs (D::cortePerda (f, D::tempoReferencia, sr) - 16000.0 * std::pow (3000.0 / 16000.0, (double) f)) < 1.0
                          && std::abs (D::cortePerda (1.0f, 2.0 * D::tempoReferencia, sr) - 1500.0) < 1.0 && D::cortePerda (1.0f, 2.0, sr) >= 900.0,
                          "delay (v0.63): a perda de agudos ao Tempo de referência é a da v0.62; com o dobro do Tempo, metade da frequência; nunca abaixo de 900 Hz");
            }

            // 3c. (v0.63) O corpo nos graves: a cabeça de leitura realça os 60 a 120 Hz, só com Fita e só
            // no som que sai (o que volta à fita não o leva: a 2.ª repetição não fica com mais do que a 1.ª).
            {
                auto graves = [&] (float fita, float repeticoes, int qual)
                {
                    auto a = limpo (400.0f);
                    a.fita = fita;
                    a.repeticoes = repeticoes;
                    auto x = tomD (100.0, 0.3, 1.6);
                    for (auto& v : x)
                        v *= 0.25f;   // baixo, para a saturação da fita não entrar na conta
                    const auto y = correDelay (a, x, false).e;
                    const double de = 0.4 * (double) qual + 0.08;
                    return dbD (y, de, de + 0.16) - dbD (x, 0.08, 0.24);
                };
                const double g0 = graves (0.0f, 0.0f, 1), g35 = graves (D::fitaOrigem, 0.0f, 1), g100 = graves (1.0f, 0.0f, 1);
                const double primeira = graves (1.0f, 0.5f, 1), segunda = graves (1.0f, 0.5f, 2);
                std::printf ("      Delay, corpo nos graves (100 Hz na 1.a repetição): Fita 0 %% %+.2f dB, %.0f %% %+.1f dB, 100 %% %+.1f dB; "
                             "com Repetições a 50 %%, a 2.a contra a 1.a %+.1f dB (sem realce no laço: abaixo de -6)\n",
                             g0, D::fitaOrigem * 100.0f, g35, g100, segunda - primeira);
                verifica (std::abs (g0) < 0.1 && g35 > 0.5 && g35 < 2.5 && g100 > g35 + 0.5 && g100 < 4.0,
                          "delay (v0.63): a Fita dá um pouco de corpo aos graves das repetições (e a 0 % não)");
                verifica (segunda - primeira < -6.0, "delay (v0.63): o realce dos graves não entra no laço (as repetições não crescem nos graves)");
                verifica (std::abs (D::realceHz (D::tempoReferencia) - 90.0) < 0.01 && D::realceHz (2.0) == 60.0 && D::realceHz (0.02) == 120.0
                          && D::realceDb (0.0f) == 0.0f && std::abs (D::realceDb (1.0f) - 3.5f) < 0.001f,
                          "delay (v0.63): o realce dos graves fica entre os 60 e os 120 Hz e vai até 3,5 dB");
            }

            // 3d. (v0.63) A conta exata da fita: um som gravado chega à cabeça de leitura quando a fita
            // andou a distância entre as cabeças, por maior que seja o salto do Tempo (antes a leitura só
            // andava 24 amostras gravadas por amostra e ficava para trás nos saltos grandes).
            {
                auto atraso = [&] (float antes, float depois)
                {
                    D d;
                    d.prepare (sr);
                    auto a = limpo (antes);
                    const int n = (int) (sr * 3.0), onde = (int) (sr * 0.05), muda = (int) (sr * 0.6), meia = (int) (sr * 0.008);
                    double fita = 0.0, soma = 0.0, peso = 0.0;
                    int previsto = -1;
                    for (int k = 0; k < n; ++k)
                    {
                        if (k == muda)
                            a.tempoMs = depois;
                        const double fora = (double) (k - onde) / ((double) meia * 0.3);
                        const float x = std::abs (k - onde) <= meia ? 0.5f * (float) std::exp (-0.5 * fora * fora) : 0.0f;
                        float v = x;
                        d.ajusta (a);
                        d.processa (&v, nullptr, 1);
                        v -= x;
                        if (k > onde)
                        {
                            fita += 1.0 / ((double) d.tempoAgoraMs() * 0.001 * sr);   // a fita que passou nesta amostra
                            if (previsto < 0 && fita >= 1.0)
                                previsto = k;
                        }
                        if (k >= muda)
                        {
                            soma += (double) k * v * v;
                            peso += (double) v * v;
                        }
                    }
                    return std::pair<double, int> (peso > 0.0 ? soma / peso : -1.0, previsto);
                };
                const auto grande = atraso (2000.0f, 30.0f), medio = atraso (2000.0f, 200.0f);
                std::printf ("      Delay, a conta da fita: um pulso gravado com o Tempo a 2 s, que depois passa a 30 ms (67 vezes mais curto), chega aos %.1f "
                             "(a fita andou a distância entre as cabeças aos %d); a 200 ms, aos %.1f (%d)\n",
                             grande.first, grande.second, medio.first, medio.second);
                verifica (grande.second > 0 && std::abs (grande.first - (double) grande.second) < 3.0
                          && medio.second > 0 && std::abs (medio.first - (double) medio.second) < 3.0,
                          "delay (v0.63): com saltos enormes do Tempo o som chega exatamente quando a fita andou a distância entre as cabeças");
            }

            // 3e. (v0.63) Encurtar muito o Tempo com agudos na fita: o que lá está sobe de tom e, ao passar
            // de metade da frequência de amostragem, dobrava-se para os graves (com 10 kHz na fita e o
            // Tempo de 800 para 100 ms, aparecia um silvo a descer até aos 0 Hz com o tamanho do tom).
            {
                const auto x = tomD (10000.0, 1.25, 2.0);
                const auto y = correDelay (limpo (800.0f), x, false, [] (D::Ajustes& a, double t) { a.tempoMs = t >= 1.0 ? 100.0f : 800.0f; }).e;
                double z[4] { 0.0, 0.0, 0.0, 0.0 }, pico = 0.0;
                const double kk = 1.0 - std::exp (-doisPi * 1500.0 / sr);
                for (size_t k = (size_t) (sr * 1.0); k < (size_t) (sr * 1.3); ++k)
                {
                    double v = y[k];
                    for (auto& e : z)
                    {
                        e += kk * (v - e);
                        v = e;
                    }
                    pico = juce::jmax (pico, std::abs (v));
                }
                const double falsos = 20.0 * std::log10 (pico / 0.2 + 1.0e-12);
                std::printf ("      Delay, encurtar o Tempo de 800 para 100 ms com 10 kHz na fita: abaixo de 1,5 kHz aparece %+.1f dB em relação ao tom (sem o núcleo esticado: cerca de -2 dB)\n", falsos);
                verifica (falsos < -20.0 && todosFinitos (y), "delay (v0.63): encurtar muito o Tempo não dobra os agudos da fita para os graves");
            }

            // 4. Estéreo: as repetições trocam sempre de lado. Com a Largura a 100 % é um ping-pong (a 1.ª só
            // à esquerda, a 2.ª só à direita); a 0 % ficam ao meio (iguais dos dois lados, e iguais ao mono);
            // e a potência das repetições é a mesma em qualquer Largura.
            {
                const auto x = tomD (1000.0, 0.02, 2.0);
                auto com = [&] (float largura, bool estereo = true)
                {
                    auto a = limpo (300.0f);
                    a.repeticoes = 0.6f;
                    a.largura = largura;
                    return correDelay (a, x, estereo);
                };
                const auto meio = com (0.0f), metade = com (0.5f), tudo = com (1.0f), mono = com (0.5f, false);
                float difLados = 0.0f, difMono = 0.0f;
                for (size_t k = 0; k < x.size(); ++k)
                {
                    difLados = juce::jmax (difLados, std::abs (meio.e[k] - meio.d[k]));
                    difMono = juce::jmax (difMono, std::abs (meio.e[k] - mono.e[k]));
                }
                auto potencia = [&] (const Par& y, double de, double ate)
                {
                    return 10.0 * std::log10 (std::pow (10.0, dbD (y.e, de, ate) / 10.0) + std::pow (10.0, dbD (y.d, de, ate) / 10.0));
                };
                const double e1 = dbD (tudo.e, 0.3, 0.33), d1 = dbD (tudo.d, 0.3, 0.33), e2 = dbD (tudo.e, 0.6, 0.63), d2 = dbD (tudo.d, 0.6, 0.63);
                const double m1e = dbD (metade.e, 0.3, 0.33), m1d = dbD (metade.d, 0.3, 0.33), m2e = dbD (metade.e, 0.6, 0.63), m2d = dbD (metade.d, 0.6, 0.63);
                const double p0 = potencia (meio, 0.3, 0.33), p50 = potencia (metade, 0.3, 0.33), p100 = potencia (tudo, 0.3, 0.33);
                std::printf ("      Delay, Largura 100 %%: 1.a repetição esq %.1f dir %.1f dB, 2.a esq %.1f dir %.1f dB; 50 %%: 1.a %+.1f dB para a esquerda, 2.a %+.1f dB "
                             "para a direita; 0 %%: os lados diferem %.1e (do mono %.1e); potência da 1.a a 0/50/100 %%: %.2f / %.2f / %.2f dB\n",
                             e1, d1, e2, d2, m1e - m1d, m2d - m2e, difLados, difMono, p0, p50, p100);
                verifica (d1 < e1 - 60.0 && e2 < d2 - 60.0, "delay: com a Largura a 100 % as repetições alternam de lado (ping-pong)");
                verifica (m1e - m1d > 5.0 && m2d - m2e > 5.0, "delay: com a Largura a meio cada repetição cai para o seu lado");
                verifica (difLados < 1.0e-6f && difMono < 1.0e-6f, "delay: com a Largura a 0 as repetições ficam ao meio, iguais às do mono");
                verifica (std::abs (p50 - p0) < 0.2 && std::abs (p100 - p0) < 0.2, "delay: a potência das repetições não muda com a Largura");
            }

            // 5. Desligar o pedal: a guitarra deixa de entrar, as repetições que lá estão continuam e acabam
            // sozinhas (mesmo com as Repetições a 110 %), e no fim o delay fica parado (sem gastar nada).
            {
                auto x = tomD (330.0, 1.0, 40.0);
                auto desliga = [] (D::Ajustes& a, double t) { a.entra = t < 1.0; };
                auto a = limpo (300.0f);
                a.repeticoes = 0.6f;
                const auto y = correDelay (a, x, true, desliga);
                a.repeticoes = 1.1f;
                a.fita = 1.0f;
                const auto y110 = correDelay (a, x, true, desliga);
                const double antes = dbD (y.e, 0.7, 1.0), logo = dbD (y.e, 1.35, 1.6), depois = dbD (y.e, 2.5, 2.8);
                const double aos5 = dbD (y110.e, 5.0, 5.5), aos20 = dbD (y110.e, 20.0, 20.5);
                std::printf ("      Delay, desligar com som na fita: repetições a tocar %.1f dB; desligado, 0,35 s depois %.1f dB e 1,5 s depois %.1f dB; no fim parado: %s. "
                             "A 110 %%: aos 5 s %.1f dB, aos 20 s %.1f dB, parado: %s\n",
                             antes, logo, depois, y.parado ? "sim" : "não", aos5, aos20, y110.parado ? "sim" : "não");
                verifica (logo > antes - 8.0 && depois < logo - 10.0 && depois > -90.0 && y.parado, "delay: desligar deixa a cauda acabar sozinha (não corta)");
                verifica (aos20 < aos5 - 25.0 && y110.parado && todosFinitos (y110.e), "delay: desligado, a cauda acaba mesmo com as Repetições a 110 %");
            }

            // 6. Aos saltos: o Tempo entre 20 ms e 2 s de meio em meio segundo, com tudo no máximo. Não rebenta.
            {
                const auto fr = fraseV();
                std::vector<float> x ((size_t) (sr * 8.0), 0.0f);
                for (size_t k = 0; k < x.size(); ++k)
                    x[k] = 0.3f * fr[k % fr.size()];
                auto a = limpo (2000.0f);
                a.fita = 1.0f;
                a.repeticoes = 1.1f;
                a.difusao = 1.0f;
                a.largura = 1.0f;
                const auto y = correDelay (a, x, true, [] (D::Ajustes& aj, double t) { aj.tempoMs = ((int) (t * 2.0) & 1) != 0 ? 20.0f : 2000.0f; });
                float pico = 0.0f;
                for (size_t k = 0; k < x.size(); ++k)
                    pico = juce::jmax (pico, std::abs (y.e[k]), std::abs (y.d[k]));
                std::printf ("      Delay, o Tempo aos saltos (20 ms <-> 2 s) com tudo no máximo: pico %.2f\n", pico);
                verifica (todosFinitos (y.e) && todosFinitos (y.d) && pico < 3.0f, "delay: o Tempo aos saltos não rebenta");
            }

            // No processador: a guitarra a 'nivel' (sem chegar ao limitador da saída).
            auto toca = [&] (std::function<void (BactoneProcessor&)> configura, const std::vector<float>& x,
                             std::function<void (BactoneProcessor&, double)> muda = {})
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "gate_on", 0.0f);
                configura (p);
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, bloco);
                juce::MidiBuffer midi;
                std::vector<float> y (x.size(), 0.0f);
                for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco)
                {
                    if (muda)
                        muda (p, (double) pos / sr);
                    buf.clear();
                    buf.copyFrom (0, 0, x.data() + pos, bloco);
                    p.processBlock (buf, midi);
                    std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + bloco, y.begin() + (long) pos);
                }
                return y;
            };
            auto delayCom = [&] (float fb, float mistura, float duck)
            {
                return [=] (BactoneProcessor& p)
                {
                    liga (p, "delay_on", 1.0f);
                    liga (p, "delay_fb", fb);
                    liga (p, "delay_mix", mistura);
                    liga (p, "delay_duck", duck);
                    liga (p, "delay_pingpong", 0.0f);   // as repetições ao meio (mede-se o canal esquerdo)
                };
            };
            auto rmsDb = [&] (const std::vector<float>& x, double de, double ate)
            {
                double s = 0.0;
                for (size_t i = (size_t) (de * sr); i < (size_t) (ate * sr) && i < x.size(); ++i)
                    s += (double) x[i] * x[i];
                return 10.0 * std::log10 (s / ((ate - de) * sr) + 1.0e-30);
            };
            auto guitarra = [&] (double tocar, double total, float nivel)
            {
                const auto fr = fraseV();
                std::vector<float> x ((size_t) (sr * total), 0.0f);
                const size_t n = (size_t) (sr * tocar), fade = (size_t) (sr * 0.02);
                for (size_t i = 0; i < n && i < fr.size(); ++i)
                    x[i] = nivel * fr[i] * (i + fade > n ? (float) (n - i) / (float) fade : 1.0f);
                return x;
            };

            // 7. No processador. Repetições a 110 %: auto-oscila, mas fica presa (não cresce, não rebenta).
            {
                bool presa = true;
                {
                    const auto y = toca (delayCom (110.0f, 50.0f, 0.0f), guitarra (1.5, 25.0, 0.3f));
                    float pico = 0.0f;
                    for (auto v : y)
                        pico = juce::jmax (pico, std::abs (v));
                    const double meio = rmsDb (y, 15.0, 17.0), fim = rmsDb (y, 23.0, 25.0);
                    std::printf ("      Delay a 110 %%: aos 15-17 s %.1f dB, aos 23-25 s %.1f dB, pico %.2f\n", meio, fim, pico);
                    presa = presa && todosFinitos (y) && fim > -40.0 && std::abs (fim - meio) < 3.0 && pico <= 1.0f;
                }
                verifica (presa, "delay: a 110 % auto-oscila mas fica presa pelo limitador");
            }

            // 8. Ducking a 50 %: as repetições baixam enquanto se toca e voltam quando se pára.
            {
                const auto x = guitarra (2.0, 4.0, 0.3f);
                const auto seco = toca ([] (BactoneProcessor&) {}, x);
                auto repeticoes = [&] (float duck)
                {
                    auto y = toca (delayCom (50.0f, 50.0f, duck), x);
                    for (size_t i = 0; i < y.size(); ++i)
                        y[i] -= seco[i];
                    return y;
                };
                const auto sem = repeticoes (0.0f), com = repeticoes (50.0f);
                const double aTocarSem = rmsDb (sem, 0.5, 1.9), aTocarCom = rmsDb (com, 0.5, 1.9);
                const double depoisSem = rmsDb (sem, 2.9, 3.7), depoisCom = rmsDb (com, 2.9, 3.7);
                std::printf ("      Ducking 50 %%: repetições a tocar %.1f -> %.1f dB; depois de parar %.1f -> %.1f dB\n",
                             aTocarSem, aTocarCom, depoisSem, depoisCom);
                verifica (aTocarCom < aTocarSem - 3.0 && std::abs (depoisCom - depoisSem) < 1.5,
                          "delay: o ducking a 50 % baixa as repetições enquanto se toca e deixa-as voltar");
            }

            // 9. Mudar o tempo a tocar: sem estalos (os agudos acima de 8 kHz não sobem).
            {
                std::vector<float> seno ((size_t) (sr * 4.0));
                for (size_t i = 0; i < seno.size(); ++i)
                    seno[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * (double) i / sr);
                bool semEstalos = true;
                juce::String linha;
                {
                    const auto y = toca (delayCom (35.0f, 50.0f, 0.0f), seno, [&] (BactoneProcessor& p, double t)
                    {
                        liga (p, "delay_time", t >= 1.5 && t < 2.5 ? 250.0f : 380.0f);
                    });
                    // O mesmo medidor do reverb (agudos em 5 ms), parado e a mudar.
                    juce::dsp::IIR::Filter<float> f1, f2;
                    *f1.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sr, 8000.0, 0.707f);
                    *f2.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sr, 8000.0, 0.707f);
                    // Em janelas de 5 ms: os agudos contra o sinal todo (dB); um estalo dá agudos fortes.
                    double parado = -300.0, mudando = -300.0, s = 0.0, total = 0.0;
                    const size_t w = (size_t) (sr * 0.005);
                    for (size_t i = 0; i < y.size(); ++i)
                    {
                        const double v = f2.processSample (f1.processSample (y[i]));
                        s += v * v;
                        total += (double) y[i] * y[i];
                        if ((i + 1) % w == 0)
                        {
                            const double t = (double) i / sr, db = 10.0 * std::log10 (s / (total + 1.0e-30) + 1.0e-30);
                            if (t > 0.9 && t < 1.45) parado = juce::jmax (parado, db);
                            if ((t > 1.5 && t < 2.3) || (t > 2.5 && t < 3.3)) mudando = juce::jmax (mudando, db);
                            s = total = 0.0;
                        }
                    }
                    linha << juce::String (parado, 1) << " -> " << juce::String (mudando, 1) << " dB  ";
                    semEstalos = semEstalos && mudando < -40.0 && todosFinitos (y);
                }
                std::printf ("      Delay, agudos (> 8 kHz) contra o sinal, parado -> a mudar o Tempo: %s\n", linha.toRawUTF8());
                verifica (semEstalos, "delay: mudar o Tempo a tocar não estala");
            }

            // 10. A força das repetições (contam como o que sai menos o som seco) e a Difusão.
            {
                auto modo = [&] (float tempoMs)
                {
                    return [=] (BactoneProcessor& p)
                    {
                        liga (p, "delay_on", 1.0f);
                        liga (p, "delay_fb", 0.0f);
                        liga (p, "delay_mix", 100.0f);
                        liga (p, "delay_time", tempoMs);
                        liga (p, "delay_pingpong", 0.0f);
                        liga (p, "delay_age", 0.0f);
                        liga (p, "delay_lowcut", 20.0f);
                    };
                };
                auto repeticoes = [&] (std::function<void (BactoneProcessor&)> c, const std::vector<float>& x)
                {
                    const auto seco = toca ([] (BactoneProcessor&) {}, x);
                    auto y = toca (c, x);
                    for (size_t i = 0; i < y.size(); ++i)
                        y[i] -= seco[i];
                    return std::make_pair (seco, y);
                };
                auto tom = [&] (double hz, double dura, double total, bool subir)
                {
                    std::vector<float> x ((size_t) (sr * total), 0.0f);
                    const size_t n = (size_t) (sr * dura);
                    for (size_t i = 0; i < n; ++i)
                        x[i] = 0.2f * (subir ? (float) i / (float) n : 1.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
                    return x;
                };
                // A força: a 100 % a 1.ª repetição sai ao nível do som direto (a v0.57 subiu-a 3,5 dB; voltou atrás).
                const auto [seco, rep] = repeticoes (modo (300.0f), tom (330.0, 0.05, 1.0, false));
                const double direto = rmsDb (seco, 0.005, 0.045), primeira = rmsDb (rep, 0.305, 0.345);
                std::printf ("      Delay: 1.a repetição a 100 %% %+.1f dB do direto\n", primeira - direto);
                verifica (std::abs (primeira - direto) < 1.0, "delay: a Mistura a 100 % põe as repetições ao nível do som direto");

                // (v0.58) A Difusão: um estalido de 20 ms, repetições de 300 ms com 60 % de realimentação. Sem
                // Difusão os espaços entre repetições ficam em silêncio; com ela enchem-se (a cauda), o ataque
                // da 1.ª continua no tempo e o volume do conjunto fica perto.
                auto comDifusao = [&] (float dif)
                {
                    return [=] (BactoneProcessor& p)
                    {
                        liga (p, "delay_on", 1.0f);
                        liga (p, "delay_fb", 60.0f);
                        liga (p, "delay_mix", 100.0f);
                        liga (p, "delay_time", 300.0f);
                        liga (p, "delay_diffusion", dif);
                        liga (p, "delay_pingpong", 0.0f);
                        liga (p, "delay_age", 0.0f);
                        liga (p, "delay_lowcut", 20.0f);
                    };
                };
                auto energia = [&] (const std::vector<float>& y, double de, double ate)
                {
                    double e = 1.0e-30;
                    for (size_t i = (size_t) (de * sr); i < (size_t) (ate * sr) && i < y.size(); ++i)
                        e += (double) y[i] * y[i];
                    return 10.0 * std::log10 (e / ((ate - de) * sr));
                };
                auto enchimento = [&] (const std::vector<float>& y)
                {
                    // Os espaços entre a 1.ª e a 4.ª repetição contra as próprias repetições (dB).
                    double espacos = 0.0, picos = 0.0;
                    for (int k = 1; k <= 3; ++k)
                    {
                        espacos += std::pow (10.0, energia (y, 0.3 * k + 0.08, 0.3 * (k + 1) - 0.02) / 10.0);
                        picos += std::pow (10.0, energia (y, 0.3 * k, 0.3 * k + 0.03) / 10.0);
                    }
                    return 10.0 * std::log10 (espacos / picos);
                };
                const auto estalido = tom (1000.0, 0.02, 3.0, false);
                const auto y0 = repeticoes (comDifusao (0.0f), estalido).second, y1 = repeticoes (comDifusao (100.0f), estalido).second;
                const double enc0 = enchimento (y0), enc1 = enchimento (y1);
                const double ataque0 = energia (y0, 0.3, 0.32), ataque1 = energia (y1, 0.3, 0.32);
                const double vol0 = energia (y0, 0.25, 2.5), vol1 = energia (y1, 0.25, 2.5);
                std::printf ("      Delay, Difusão 0 -> 100 %%: espaços entre repetições %.1f -> %.1f dB das repetições; ataque da 1.a %.1f -> %.1f dB; "
                             "volume %.1f -> %.1f dB\n", enc0, enc1, ataque0, ataque1, vol0, vol1);
                verifica (enc1 > enc0 + 15.0 && ataque1 > ataque0 - 9.0 && std::abs (vol1 - vol0) < 3.0 && todosFinitos (y1),
                          "delay: a Difusão enche os espaços entre repetições, com o ataque no tempo e o volume perto");
            }

            // 11. CPU (o fx::Delay em estéreo, com Fita, Difusão e ducking): microssegundos por bloco.
            {
                const auto fr = fraseV();
                D d;
                d.prepare (sr);
                D::Ajustes a;
                a.fita = 1.0f;
                a.difusao = 0.5f;
                a.ducking = 0.5f;
                std::vector<float> le ((size_t) bloco), ld ((size_t) bloco);
                const auto inicio = juce::Time::getHighResolutionTicks();
                for (size_t pos = 0; pos + (size_t) bloco <= fr.size(); pos += (size_t) bloco)
                {
                    std::copy (fr.begin() + (long) pos, fr.begin() + (long) pos + bloco, le.begin());
                    ld = le;
                    d.ajusta (a);
                    d.processa (le.data(), ld.data(), bloco);
                }
                const double us = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio)
                                  / (double) (fr.size() / (size_t) bloco) * 1.0e6;
                std::printf ("      Delay, CPU por bloco de %d em estéreo (us): %.1f\n", bloco, us);
                verificaTempo (us < 0.02 * bloco / sr * 1.0e6, "delay: gasta menos de 2 % de um bloco");
            }
        }

        {
            // EQ paramétrico: plano não mexe (amostra a amostra); cada banda faz o que diz na
            // frequência que diz; o som medido bate com a resposta; a mexer nos botões não rebenta.
            using E = fx::ParametricEq;
            E::Settings plano;
            double pior = 0.0;
            for (double hz = 20.0; hz < 20000.0; hz *= 1.1)
                pior = juce::jmax (pior, std::abs (E::responseDb (sr, plano, hz)));
            const auto ruido = ruidoV (1.0, 0.3f, 31);
            auto x = ruido;
            E eq;
            eq.prepare (sr);
            emBlocos (x, [&] (float* d, int n) { eq.process (d, n, true, plano); });
            const bool planoIgual = x == ruido;
            E eqDesl;
            eqDesl.prepare (sr);
            auto xd = ruido;
            emBlocos (xd, [&] (float* d, int n) { eqDesl.process (d, n, false, E::Settings {}); });

            E::Settings medio;
            medio.midHz = 1000.0f; medio.midDb = 9.0f; medio.midQ = 2.0f;
            E::Settings graves;
            graves.lowHz = 100.0f; graves.lowDb = 6.0f;
            E::Settings agudos;
            agudos.highHz = 4000.0f; agudos.highDb = -6.0f;
            E::Settings cortes;
            cortes.hpHz = 200.0f; cortes.lpHz = 3000.0f;
            auto r = [&] (const E::Settings& s, double hz) { return E::responseDb (sr, s, hz); };
            const bool sino = std::abs (r (medio, 1000.0) - 9.0) < 0.05 && r (medio, 250.0) < 1.0 && r (medio, 4000.0) < 1.0;
            const bool prateleiras = std::abs (r (graves, 30.0) - 6.0) < 0.6 && std::abs (r (graves, 2000.0)) < 0.3
                                     && std::abs (r (agudos, 12000.0) + 6.0) < 0.6 && std::abs (r (agudos, 300.0)) < 0.3;
            const bool filtros = r (cortes, 50.0) < -20.0 && std::abs (r (cortes, 200.0) + 3.0) < 0.3
                                 && std::abs (r (cortes, 3000.0) + 3.0) < 0.3 && r (cortes, 12000.0) < -20.0 && std::abs (r (cortes, 800.0)) < 0.5;
            // O som: um seno de 1 kHz com o sino a +9 dB.
            auto s = seno (1000.0, 1.0, 0.1f);
            E eqS;
            eqS.prepare (sr);
            emBlocos (s, [&] (float* d, int n) { eqS.process (d, n, true, medio); });
            float picoS = 0.0f;
            for (size_t i = s.size() / 2; i < s.size(); ++i)
                picoS = juce::jmax (picoS, std::abs (s[i]));
            const double medido = 20.0 * std::log10 (picoS / 0.1);
            // A mexer em todos os botões de bloco a bloco (a frase da guitarra).
            auto frase = fraseV();
            E eqM;
            eqM.prepare (sr);
            juce::Random rr (41);
            emBlocos (frase, [&] (float* d, int n)
            {
                E::Settings v;
                v.hpHz = 20.0f + 380.0f * rr.nextFloat();
                v.lowHz = 40.0f + 460.0f * rr.nextFloat();
                v.lowDb = 30.0f * rr.nextFloat() - 15.0f;
                v.midHz = 150.0f + 5850.0f * rr.nextFloat();
                v.midDb = 30.0f * rr.nextFloat() - 15.0f;
                v.midQ = 0.3f + 7.7f * rr.nextFloat();
                v.highHz = 1000.0f + 9000.0f * rr.nextFloat();
                v.highDb = 30.0f * rr.nextFloat() - 15.0f;
                v.lpHz = 2000.0f + 18000.0f * rr.nextFloat();
                eqM.process (d, n, true, v);
            });
            float picoM = 0.0f;
            for (const float v : frase)
                picoM = juce::jmax (picoM, std::abs (v));
            std::printf ("      EQ paramétrico: plano no máximo %.4f dB; seno de 1 kHz com +9 dB: %+.2f dB; a mexer em tudo: pico %.2f\n",
                         pior, medido, picoM);
            verifica (pior < 0.01 && planoIgual && xd == ruido, "EQ paramétrico: plano (ou desligado) não mexe no som");
            verifica (sino && prateleiras && filtros, "EQ paramétrico: sino, prateleiras, passa-alto e passa-baixo nas frequências certas");
            verifica (std::abs (medido - 9.0) < 0.2, "EQ paramétrico: o som medido bate com a resposta");
            verifica (todosFinitos (frase) && picoM < 4.0f, "EQ paramétrico: a mexer nos botões a tocar, sem NaN nem picos");
        }

        {
            // Compressor: com os valores por omissão é o de antes (amostra a amostra, contra uma cópia do
            // algoritmo antigo); o Ataque lento deixa passar o ataque da nota; a Libertação lenta
            // demora a soltar; a Mistura a 0 é o som direto e a 50 % fica a meio; o medidor mostra a
            // redução.
            struct Antigo
            {
                fx::Bypass bypass;
                float envDb = -120.0f, attack = 0.0f, release = 0.0f;
                juce::SmoothedValue<float> makeup;
                void prepare (double taxa)
                {
                    bypass.prepare (taxa);
                    attack = (float) (1.0 - std::exp (-1.0 / (0.005 * taxa)));
                    release = (float) (1.0 - std::exp (-1.0 / (0.150 * taxa)));
                    makeup.reset (taxa, 0.05);
                }
                void process (float* d, int n, bool on, float sustain, float level)
                {
                    bypass.setOn (on);
                    if (! bypass.isActive())
                        return;
                    const float s = juce::jlimit (0.0f, 10.0f, sustain);
                    const float threshold = -10.0f - 3.5f * s;
                    const float ratio = 2.0f + 0.8f * s;
                    const float autoMakeup = -0.5f * fx::Compressor::gainDb (-12.0f, threshold, ratio);
                    makeup.setTargetValue (juce::Decibels::decibelsToGain (autoMakeup + (juce::jlimit (0.0f, 10.0f, level) - 5.0f) * 2.4f));
                    for (int i = 0; i < n; ++i)
                    {
                        const float x = d[i];
                        const float xDb = juce::Decibels::gainToDecibels (std::abs (x), -120.0f);
                        envDb += (xDb > envDb ? attack : release) * (xDb - envDb);
                        const float g = fx::Compressor::gainDb (envDb, threshold, ratio);
                        const float wet = x * juce::Decibels::decibelsToGain (g) * makeup.getNextValue();
                        const float m = bypass.next();
                        d[i] = x + m * (wet - x);
                    }
                }
            };
            // Os valores por omissão dos parâmetros novos.
            BactoneProcessor p;
            auto v = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
            // (o valor de um parâmetro com escala pode vir com um erro mínimo: 5 ms chega como 4,9999995)
            const bool omissao = std::abs (v ("comp_attack") - fx::Compressor::defaultAttackMs) < 1.0e-3f
                                 && std::abs (v ("comp_release") - fx::Compressor::defaultReleaseMs) < 1.0e-3f
                                 && std::abs (v ("comp_mix") - 100.0f) < 1.0e-3f;
            auto frase = fraseV();
            auto a = frase, b = frase;
            // (o Sustain só muda com o pedal desligado: desde a v1.03 desliza, em vez de saltar)
            Antigo velho;
            velho.prepare (sr);
            fx::Compressor novo;
            novo.prepare (sr);
            int k = 0;
            emBlocos (a, [&] (float* d, int n) { velho.process (d, n, (k / 50) % 3 != 2, 3.0f + (float) (((k + 30) / 150) % 7), 5.0f); ++k; });
            k = 0;
            emBlocos (b, [&] (float* d, int n) { novo.process (d, n, (k / 50) % 3 != 2, 3.0f + (float) (((k + 30) / 150) % 7), 5.0f,
                                                               v ("comp_attack"), v ("comp_release"), v ("comp_mix") * 0.01f); ++k; });
            const bool igual = a == b;

            // Um degrau: 0,5 s fraco, 0,5 s forte, 1 s fraco (seno de 440 Hz).
            auto degrau = [&]
            {
                std::vector<float> x ((size_t) (sr * 2.0));
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double t = (double) i / sr;
                    x[i] = (t >= 0.5 && t < 1.0 ? 0.5f : 0.05f) * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * t);
                }
                return x;
            };
            auto comp = [&] (float ataque, float libertacao, float mistura, float* reducao = nullptr)
            {
                auto x = degrau();
                fx::Compressor c;
                c.prepare (sr);
                float pior = 0.0f;
                emBlocos (x, [&] (float* d, int n) { c.process (d, n, true, 8.0f, 5.0f, ataque, libertacao, mistura); pior = juce::jmin (pior, c.getGainReductionDb()); });
                if (reducao != nullptr)
                    *reducao = pior;
                return x;
            };
            auto picoEntre = [&] (const std::vector<float>& x, double de, double ate)
            {
                float p = 0.0f;
                for (size_t i = (size_t) (de * sr); i < (size_t) (ate * sr); ++i)
                    p = juce::jmax (p, std::abs (x[i]));
                return p;
            };
            const auto rapido = comp (1.0f, 150.0f, 1.0f), lento = comp (40.0f, 150.0f, 1.0f);
            const double ataqueDb = 20.0 * std::log10 (picoEntre (lento, 0.5, 0.505) / picoEntre (rapido, 0.5, 0.505));
            const auto solta = comp (5.0f, 50.0f, 1.0f), segura = comp (5.0f, 1000.0f, 1.0f);
            const double libertacaoDb = 20.0 * std::log10 (picoEntre (solta, 1.15, 1.2) / picoEntre (segura, 1.15, 1.2));
            float reducao = 0.0f;
            const auto todo = comp (5.0f, 150.0f, 1.0f, &reducao);
            const auto meio = comp (5.0f, 150.0f, 0.5f), nada = comp (5.0f, 150.0f, 0.0f);
            const auto direto = degrau();
            // A redução no forte (em dB, do pico): toda, a meio e nenhuma.
            auto reducaoDe = [&] (const std::vector<float>& x) { return 20.0 * std::log10 (picoEntre (x, 0.8, 0.95) / picoEntre (direto, 0.8, 0.95)); };
            auto fracoDe = [&] (const std::vector<float>& x) { return 20.0 * std::log10 (picoEntre (x, 1.8, 1.95) / picoEntre (direto, 1.8, 1.95)); };
            const double dTodo = reducaoDe (todo) - fracoDe (todo), dMeio = reducaoDe (meio) - fracoDe (meio);
            bool nadaIgual = true;
            for (size_t i = (size_t) (0.1 * sr); i < nada.size(); ++i)
                nadaIgual = nadaIgual && std::abs (nada[i] - direto[i]) < 1.0e-6f;
            std::printf ("      Compressor: por omissão igual ao antigo %d; ataque lento +%.1f dB nos primeiros 5 ms; libertação rápida +%.1f dB "
                         "aos 150 ms; forte contra fraco: Mistura 100 %% %.1f dB, 50 %% %.1f dB; medidor %.1f dB\n",
                         (int) igual, ataqueDb, libertacaoDb, dTodo, dMeio, reducao);
            verifica (omissao && igual, "compressor: com os valores por omissão é o de antes, amostra a amostra (os presets soam igual)");
            verifica (ataqueDb > 3.0, "compressor: o Ataque lento deixa passar o ataque da nota");
            verifica (libertacaoDb > 3.0, "compressor: a Libertação rápida solta mais depressa");
            verifica (nadaIgual && dMeio < 0.0 && dMeio > dTodo + 2.0 && dMeio < dTodo * 0.3,
                      "compressor: a Mistura a 0 é o som direto e a 50 % comprime menos (em paralelo)");
            verifica (reducao < -6.0f, "compressor: o medidor mostra a redução de ganho");
        }

        using Eq = fx::GraphicEq;
        for (const int dez : { 0, 1, 2 })   // o modo: 5, 10 e 7 bandas (v0.49)
        {
            const char* modo = dez == 1 ? "10 bandas" : dez == 2 ? "7 bandas" : "5 bandas";
            const int nb = Eq::bandCount (dez);
            Eq::Gains plano {};
            bool planoOk = true;
            for (double hz : { 40.0, 100.0, 500.0, 1000.0, 5000.0, 12000.0 })
                planoOk = planoOk && std::abs (Eq::responseDb (sr, dez, plano, hz)) < 0.01;
            verifica (planoOk, (juce::String::fromUTF8 ("EQ gráfico (") + modo + juce::String::fromUTF8 ("): com tudo a 0 dB não mexe no som")).toRawUTF8());

            bool bandasOk = true;
            for (int b = 0; b < nb; ++b)
            {
                Eq::Gains g {};
                g[(size_t) b] = 12.0f;
                const double centro = Eq::responseDb (sr, dez, g, Eq::frequency (dez, b));
                double vizinhaMax = 0.0;
                if (b > 0)      vizinhaMax = juce::jmax (vizinhaMax, Eq::responseDb (sr, dez, g, Eq::frequency (dez, b - 1)));
                if (b + 1 < nb) vizinhaMax = juce::jmax (vizinhaMax, Eq::responseDb (sr, dez, g, Eq::frequency (dez, b + 1)));
                std::printf ("      EQ gráfico (%s), banda %.0f Hz a +12 dB: %+.1f dB no centro, %+.1f dB na banda vizinha\n",
                             modo, Eq::frequency (dez, b), centro, vizinhaMax);
                bandasOk = bandasOk && std::abs (centro - 12.0) < 0.6 && vizinhaMax < 4.5;
            }
            verifica (bandasOk, (juce::String::fromUTF8 ("EQ gráfico (") + modo + juce::String::fromUTF8 ("): cada banda dá +12 dB no centro e pouco nas vizinhas")).toRawUTF8());

            // Todas a +6 dB: o meio fica plano (sem buracos entre as bandas, nem picos a mais).
            Eq::Gains todas {};
            for (int b = 0; b < nb; ++b)
                todas[(size_t) b] = 6.0f;
            double minimo = 1.0e9, maximo = -1.0e9;
            for (double hz = Eq::frequency (dez, 0); hz <= Eq::frequency (dez, nb - 1); hz *= 1.05)
            {
                const double r = Eq::responseDb (sr, dez, todas, hz);
                minimo = juce::jmin (minimo, r);
                maximo = juce::jmax (maximo, r);
            }
            std::printf ("      EQ gráfico (%s), todas a +6 dB: entre %+.1f e %+.1f dB\n", modo, minimo, maximo);
            verifica (maximo - minimo < 3.5, (juce::String::fromUTF8 ("EQ gráfico (") + modo + "): todas iguais dá uma curva quase plana").toRawUTF8());

            // A sério: um seno no centro de uma banda com essa banda a +12 dB fica cerca de 4 vezes mais forte.
            const int banda = dez == 1 ? 5 : dez == 2 ? 3 : 2;   // 1 kHz, 800 Hz e 750 Hz
            Eq eq;
            eq.prepare (sr);
            Eq::Gains g {};
            g[(size_t) banda] = 12.0f;
            auto x = seno (Eq::frequency (dez, banda), 1.0, 0.1f);
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                eq.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, dez, g);
            double soma = 0.0;
            for (size_t i = x.size() / 2; i < x.size(); ++i)
                soma += (double) x[i] * x[i];
            const double ganho = juce::Decibels::gainToDecibels (std::sqrt (soma / (double) (x.size() / 2)) / (0.1 / std::sqrt (2.0)));
            std::printf ("      EQ gráfico (%s) a processar um seno de %.0f Hz com +12 dB: %+.2f dB\n", modo, Eq::frequency (dez, banda), ganho);
            verifica (std::abs (ganho - 12.0) < 0.5, (juce::String::fromUTF8 ("EQ gráfico (") + modo + "): o processamento dá o ganho certo").toRawUTF8());
        }

        // No plugin (v0.49): mandam só as 7 bandas, mesmo com o "geq_bands" antigo nas 10.
        {
            auto nivelA = [&] (bool dez, const char* id, double hz)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "geq_on", 1.0f);
                liga (p, "geq_bands", dez ? 1.0f : 0.0f);
                if (id != nullptr)
                    p.params.getParameter (id)->setValueNotifyingHost (1.0f);   // +12 dB
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, (int) sr);
                juce::MidiBuffer midi;
                for (int i = 0; i < buf.getNumSamples(); ++i)
                    buf.setSample (0, i, 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
                for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, buf.getNumSamples() - pos));
                    p.processBlock (b, midi);
                }
                return buf.getRMSLevel (0, buf.getNumSamples() / 2, buf.getNumSamples() / 2);
            };
            const float base = nivelA (true, nullptr, 1000.0);
            const float com7 = nivelA (true, "geq7_800", 800.0);
            const float com10 = nivelA (true, "geq10_1000", 1000.0);
            const float com5 = nivelA (true, "geq_750", 1000.0);
            const double sobe = juce::Decibels::gainToDecibels (com7 / juce::jmax (1.0e-9f, nivelA (true, nullptr, 800.0)));
            const double sobe10 = juce::Decibels::gainToDecibels (com10 / juce::jmax (1.0e-9f, base));
            const double sobe5 = juce::Decibels::gainToDecibels (com5 / juce::jmax (1.0e-9f, base));
            std::printf ("      EQ gráfico no plugin: 800 Hz a +15 dB sobe %+.1f dB; os faders antigos de 10 e de 5 bandas mexem %+.1f e %+.1f dB\n", sobe, sobe10, sobe5);
            verifica (sobe > 9.0 && std::abs (sobe10) < 0.1 && std::abs (sobe5) < 0.1, "EQ gráfico no plugin: só mandam as 7 bandas");

            // Um estado de antes com o EQ de 5 (ou de 10) bandas passa às 7, com a mesma curva.
            BactoneProcessor q;
            juce::ValueTree antes (q.params.state.getType());
            auto poe = [&] (juce::ValueTree& tr, const char* id, float v)
            {
                juce::ValueTree c ("PARAM");
                c.setProperty ("id", id, nullptr);
                c.setProperty ("value", v, nullptr);
                tr.appendChild (c, nullptr);
            };
            poe (antes, "geq_bands", 0.0f);
            poe (antes, "geq_80", -6.0f);
            poe (antes, "geq_750", 3.0f);
            poe (antes, "geq_6600", 9.0f);
            PresetManager::sanitise (q.params, antes);
            auto v7 = [&] (const juce::ValueTree& tr, const char* id) { return (float) (double) tr.getChildWithProperty ("id", id).getProperty ("value"); };
            juce::ValueTree dez (q.params.state.getType());
            poe (dez, "geq_bands", 1.0f);
            poe (dez, "geq10_1600", 12.0f);
            PresetManager::sanitise (q.params, dez);
            std::printf ("      EQ antigo -> 7 bandas: 5 bandas dão 100 Hz %+.1f, 800 Hz %+.1f, 6,4 kHz %+.1f; 10 bandas dão 1,6 kHz %+.1f\n",
                         v7 (antes, "geq7_100"), v7 (antes, "geq7_800"), v7 (antes, "geq7_6400"), v7 (dez, "geq7_1600"));
            verifica (v7 (antes, "geq_bands") == 2.0f && v7 (antes, "geq7_100") < -4.0f && std::abs (v7 (antes, "geq7_800") - 3.0f) < 0.6f
                          && v7 (antes, "geq7_6400") > 8.0f && v7 (dez, "geq7_1600") == 12.0f && v7 (dez, "geq_bands") == 2.0f,
                      "EQ gráfico: os presets com 5 ou 10 bandas passam às 7 com a mesma curva");
        }

        // v0.50: os comandos que saíram dos pedais. Um preset de antes com a Sala, o Plate ou a Mola
        // passa ao Hall com a mesma cauda e um volume perto; o resto fica no valor de origem.
        {
            // Toca um estalo de ruído de 40 ms e devolve a saída (canal 0), 3 s.
            auto toca = [&] (const std::map<juce::String, float>& vals)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                for (const auto& [id, v] : vals)
                    liga (p, id.toRawUTF8(), v);
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, (int) (3.0 * sr));
                buf.clear();
                juce::Random r (7);
                for (int i = 0; i < (int) (0.04 * sr); ++i)
                    buf.setSample (0, i, 0.2f * (r.nextFloat() * 2.0f - 1.0f));
                juce::MidiBuffer midi;
                for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, buf.getNumSamples() - pos));
                    p.processBlock (b, midi);
                }
                return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + buf.getNumSamples());
            };
            auto energiaDb = [&] (const std::vector<float>& x, double de, double ate)
            {
                double e = 1.0e-20;
                for (int i = (int) (de * sr); i < (int) (ate * sr) && i < (int) x.size(); ++i)
                    e += (double) x[(size_t) i] * x[(size_t) i];
                return 10.0 * std::log10 (e / ((ate - de) * sr));
            };
            // O estado de antes, passado pelo sanitise; devolve os valores que ficam.
            auto passa = [&] (const std::map<juce::String, float>& vals)
            {
                BactoneProcessor q;
                auto tr = q.params.copyState();
                for (const auto& [id, v] : vals)
                    tr.getChildWithProperty ("id", id).setProperty ("value", v, nullptr);
                PresetManager::sanitise (q.params, tr);
                std::map<juce::String, float> novo;
                for (auto c : tr)
                    novo[c.getProperty ("id").toString()] = (float) (double) c.getProperty ("value");
                return novo;
            };
            auto so = [] (const std::map<juce::String, float>& tudo, std::initializer_list<const char*> ids)
            {
                std::map<juce::String, float> m;
                for (auto* id : ids)
                    m[id] = tudo.at (id);
                return m;
            };

            // O «antes» (o volume de 0 a 3 s e o que a cauda desce de 0,4–1 s até 1,2–1,8 s) foi medido
            // com a Sala, o Plate e a Mola da v0.49, antes de saírem do código (v0.51), neste mesmo teste.
            bool reverbOk = true;
            for (const auto& [nome, tipo, tamanho, nivelA, desceA] : { std::tuple<const char*, float, float, double, double>
                                                                          { "Sala 85", 0.0f, 85.0f, -44.1, 17.2 }, { "Sala 50", 0.0f, 50.0f, -44.2, 33.1 },
                                                                          { "Sala 20", 0.0f, 20.0f, -44.3, 47.5 }, { "Plate 50", 1.0f, 50.0f, -43.9, 28.3 },
                                                                          { "Plate 90", 1.0f, 90.0f, -43.8, 16.6 }, { "Mola 50", 3.0f, 50.0f, -44.3, 21.2 } })
            {
                const std::map<juce::String, float> antes { { "reverb_on", 1.0f }, { "reverb_mix", 50.0f }, { "reverb_type", tipo },
                                                            { "reverb_size", tamanho }, { "gate_on", 0.0f } };
                const auto novo = passa (antes);
                auto ids = so (novo, { "reverb_on", "reverb_mix", "reverb_type", "reverb_size", "reverb_predelay", "reverb_damp", "reverb_shimmer" });
                ids["gate_on"] = 0.0f;
                const auto b = toca (ids);
                const double nivelB = energiaDb (b, 0.0, 3.0), desceB = energiaDb (b, 0.4, 1.0) - energiaDb (b, 1.2, 1.8);
                std::printf ("      v0.50, reverb %s -> Hall %.1f, mistura %.0f: volume %+.1f dB (antes %+.1f), a cauda desce %.1f dB em 0,8 s (antes %.1f)\n",
                             nome, ids["reverb_size"], ids["reverb_mix"], nivelB, nivelA, desceB, desceA);
                reverbOk = reverbOk && ids["reverb_type"] == 2.0f && ids["reverb_shimmer"] == 0.0f
                           && std::abs (nivelB - nivelA) < 3.0 && std::abs (desceB - desceA) < 0.35 * desceA + 1.5;
            }
            verifica (reverbOk, "v0.50: os presets com a Sala, o Plate ou a Mola passam ao Hall com a mesma cauda");

            // v0.62: o delay é um só. As vozes de um preset de antes passam à quantidade de Fita; no
            // programa, o que estava como o de origem de antes passa ao de agora; num anfitrião não.
            {
                BactoneProcessor q;
                auto deAntes = [&q] (float voz, float idade, float ping, float grave)
                {
                    auto tr = q.params.copyState();
                    tr.removeProperty (BactoneProcessor::marcaDelay062, nullptr);
                    auto poe = [&tr] (const char* id, float v)
                    {
                        auto c = tr.getChildWithProperty ("id", id);
                        if (! c.isValid())
                        {
                            c = juce::ValueTree ("PARAM");
                            c.setProperty ("id", id, nullptr);
                            tr.appendChild (c, nullptr);
                        }
                        c.setProperty ("value", v, nullptr);
                    };
                    poe ("delay_voice", voz);
                    poe ("delay_age", idade);
                    poe ("delay_pingpong", ping);
                    poe ("delay_lowcut", grave);
                    return tr;
                };
                auto le = [] (const juce::ValueTree& tr, const char* id) { return (float) (double) tr.getChildWithProperty ("id", id).getProperty ("value"); };
                auto perto = [&le] (const juce::ValueTree& tr, const char* id, float v) { return std::abs (le (tr, id) - v) < 0.01f; };
                auto digital = deAntes (0.0f, 30.0f, 0.0f, 20.0f), fita = deAntes (1.0f, 80.0f, 0.0f, 20.0f), reverso = deAntes (4.0f, 30.0f, 100.0f, 250.0f);
                auto anfDigital = deAntes (0.0f, 30.0f, 0.0f, 20.0f), anfAnalogico = deAntes (2.0f, 60.0f, 0.0f, 20.0f);
                PresetManager::delayDaV062 (digital, true);
                PresetManager::delayDaV062 (fita, true);
                PresetManager::delayDaV062 (reverso, true);
                PresetManager::delayDaV062 (anfDigital, false);
                PresetManager::delayDaV062 (anfAnalogico, false);
                auto outraVez = anfDigital.createCopy();
                PresetManager::delayDaV062 (outraVez, true);   // já tem a marca: não mexe
                verifica (perto (digital, "delay_age", 35.0f) && perto (digital, "delay_pingpong", 50.0f) && perto (digital, "delay_lowcut", 100.0f)
                              && ! digital.getChildWithProperty ("id", "delay_voice").isValid(),
                          "delay (v0.62): no programa, o delay Digital de um estado de antes passa ao de agora (Fita 35 %, Largura 50 %, graves cortados a 100 Hz)");
                verifica (perto (fita, "delay_age", 80.0f) && perto (fita, "delay_pingpong", 50.0f) && perto (reverso, "delay_age", 35.0f)
                              && perto (reverso, "delay_pingpong", 100.0f) && perto (reverso, "delay_lowcut", 250.0f),
                          "delay (v0.62): a Fita de antes fica com a quantidade que tinha, e o que se acertou à mão fica como estava");
                verifica (perto (anfDigital, "delay_age", 0.0f) && perto (anfDigital, "delay_pingpong", 0.0f) && perto (anfDigital, "delay_lowcut", 20.0f)
                              && perto (anfAnalogico, "delay_age", 60.0f) && perto (outraVez, "delay_age", 0.0f)
                              && anfDigital.hasProperty (BactoneProcessor::marcaDelay062) && q.params.state.hasProperty (BactoneProcessor::marcaDelay062),
                          "delay (v0.62): num anfitrião o Digital de antes fica limpo e ao centro, e a mudança faz-se só uma vez");
            }

            const auto resto = passa ({ { "boost_type", 4.0f }, { "boost_drive", 6.0f }, { "oct_down2", 50.0f }, { "od_mid", 9.0f },
                                        { "od_supply", 1.0f }, { "oct_up_key", 1.0f } });
            BactoneProcessor q;
            bool origem = true;
            for (auto* id : PresetManager::comandosTirados())
            {
                auto* par = dynamic_cast<juce::RangedAudioParameter*> (q.params.getParameter (id));
                origem = origem && par != nullptr && std::abs (resto.at (id) - par->convertFrom0to1 (par->getDefaultValue())) < 1.0e-3f;
            }
            verifica (origem && resto.at ("reverb_type") == 2.0f && resto.at ("boost_type") == 1.0f,
                      "v0.50: os comandos que saíram dos pedais ficam no valor de origem (o reverb no Hall)");
            verifica (std::abs (resto.at ("od_mid") - 9.0f) < 1.0e-3f && resto.at ("od_supply") == 1.0f,
                      "v0.53: os Médios e a Alimentação do Overdrive voltaram e ficam como foram guardados");
        }

        // "geq_pos": o EQ em frente do amp (antes do modelo) ou no loop (depois). Sem modelo o caminho
        // é linear: nas duas posições o fader sobe o mesmo, e a 0 dB não muda nada.
        {
            auto nivelNa = [&] (int pos, bool sobe)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "geq_on", 1.0f);
                liga (p, "geq_pos", (float) pos);
                if (sobe)
                    p.params.getParameter ("geq7_800")->setValueNotifyingHost (1.0f);   // +15 dB
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, (int) sr);
                juce::MidiBuffer midi;
                for (int i = 0; i < buf.getNumSamples(); ++i)
                    buf.setSample (0, i, 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 750.0 * i / sr));
                for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, buf.getNumSamples() - pos));
                    p.processBlock (b, midi);
                }
                return (double) buf.getRMSLevel (0, buf.getNumSamples() / 2, buf.getNumSamples() / 2);
            };
            const double loopDb = juce::Decibels::gainToDecibels (nivelNa (0, true) / juce::jmax (1.0e-9, nivelNa (0, false)));
            const double frenteDb = juce::Decibels::gainToDecibels (nivelNa (1, true) / juce::jmax (1.0e-9, nivelNa (1, false)));
            const double postDb = juce::Decibels::gainToDecibels (nivelNa (2, true) / juce::jmax (1.0e-9, nivelNa (2, false)));
            const double planoDb = juce::Decibels::gainToDecibels (nivelNa (1, false) / juce::jmax (1.0e-9, nivelNa (0, false)));
            const double planoPostDb = juce::Decibels::gainToDecibels (nivelNa (2, false) / juce::jmax (1.0e-9, nivelNa (0, false)));
            std::printf ("      EQ gráfico, posição: 750 Hz a +12 dB sobe %+.1f dB no loop, %+.1f dB em frente e %+.1f dB em POST; a 0 dB, em frente fica a %+.2f dB do loop e POST a %+.2f dB\n",
                         loopDb, frenteDb, postDb, planoDb, planoPostDb);
            verifica (loopDb > 9.0 && std::abs (frenteDb - loopDb) < 0.5 && std::abs (postDb - loopDb) < 0.5
                          && std::abs (planoDb) < 0.05 && std::abs (planoPostDb) < 0.05,
                      "EQ gráfico: em frente do amp, no loop ou em POST (geq_pos), mexe no som nos três sítios");
        }

        // As três posições do EQ são mesmo sítios diferentes da cadeia (v0.29):
        //  - em FRENTE o EQ entra no modelo do amp (um WaveNet a sério, que satura): +12 dB sobem
        //    menos (o amp comprime); no loop, depois do modelo, sobem os 12 dB;
        //  - em POST o EQ fica depois do reverb: ligado só na cauda (já sem guitarra), corta-a; em
        //    frente ou no loop não lhe mexe (o que já está no reverb já passou pelo EQ).
        {
            auto tom = [&] (BactoneProcessor& p, double hz, double segundos, float amplitude, double silencioDepois)
            {
                // Toca e devolve a saída esquerda toda.
                const int n = (int) (sr * (segundos + silencioDepois));
                juce::AudioBuffer<float> buf (2, n);
                buf.clear();
                for (int i = 0; i < (int) (sr * segundos); ++i)
                    buf.setSample (0, i, amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
                juce::MidiBuffer midi;
                for (int pos = 0; pos < n; pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, n - pos));
                    p.processBlock (b, midi);
                }
                return buf;
            };
            auto comOd = [&] (int pos, bool sobe)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "amp", 1.0f);
                juce::String erro;
                p.loadNamModel (1, juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam"), erro);
                liga (p, "geq_on", 1.0f);
                liga (p, "geq_pos", (float) pos);
                if (sobe)
                    p.params.getParameter ("geq7_800")->setValueNotifyingHost (1.0f);   // +15 dB
                p.prepareToPlay (sr, bloco);
                const auto buf = tom (p, 750.0, 1.0, 0.3f, 0.0);
                return (double) buf.getRMSLevel (0, buf.getNumSamples() / 2, buf.getNumSamples() / 2);
            };
            const double frenteOd = juce::Decibels::gainToDecibels (comOd (1, true) / juce::jmax (1.0e-9, comOd (1, false)));
            const double loopOd = juce::Decibels::gainToDecibels (comOd (0, true) / juce::jmax (1.0e-9, comOd (0, false)));

            auto cauda = [&] (int pos, bool eqNaCauda)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "reverb_on", 1.0f);
                liga (p, "reverb_mix", 100.0f);
                liga (p, "reverb_size", 80.0f);
                liga (p, "geq_pos", (float) pos);
                for (const char* id : { "geq7_1600", "geq7_3200", "geq7_6400" })
                    p.params.getParameter (id)->setValueNotifyingHost (0.0f);   // -15 dB
                p.prepareToPlay (sr, bloco);
                tom (p, 2200.0, 0.3, 0.2f, 0.0);                  // a guitarra (sem EQ)
                if (eqNaCauda)
                    liga (p, "geq_on", 1.0f);                     // o EQ liga-se só na cauda
                const auto buf = tom (p, 2200.0, 0.0, 0.0f, 0.6);
                return (double) buf.getRMSLevel (0, (int) (sr * 0.1), (int) (sr * 0.4));
            };
            const double postCauda = juce::Decibels::gainToDecibels (cauda (2, true) / juce::jmax (1.0e-9, cauda (2, false)));
            const double loopCauda = juce::Decibels::gainToDecibels (cauda (0, true) / juce::jmax (1.0e-9, cauda (0, false)));
            const double frenteCauda = juce::Decibels::gainToDecibels (cauda (1, true) / juce::jmax (1.0e-9, cauda (1, false)));
            std::printf ("      EQ +12 dB com um modelo NAM que satura: em frente %+.1f dB, no loop %+.1f dB; EQ a cortar ligado na cauda do reverb: POST %+.1f dB, loop %+.1f dB, frente %+.1f dB\n",
                         frenteOd, loopOd, postCauda, loopCauda, frenteCauda);
            verifica (loopOd > 9.0 && frenteOd < loopOd - 3.0,
                      "EQ gráfico em FRENTE entra na distorção do amp (o modelo come o reforço); no loop, sobe tudo");
            verifica (postCauda < -6.0 && std::abs (loopCauda) < 0.5 && std::abs (frenteCauda) < 0.5,
                      "EQ gráfico em POST corta a cauda do reverb; em frente e no loop não lhe chega");
        }

        // A ordem dos pedais (v0.29): o Boost antes do Overdrive empurra-o (comprime: sobe pouco);
        // depois dele sobe os 12 dB. Os presets antigos (sem ordem) dão a ordem de sempre, e trocar
        // de ordem com o som a passar não estala.
        {
            auto comOrdem = [&] (bool boostPrimeiro)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "od_on", 1.0f);
                liga (p, "od_drive", 7.0f);
                liga (p, "od_level", 3.0f);
                liga (p, "boost_on", 1.0f);
                liga (p, "boost_level", 12.0f);
                if (boostPrimeiro)
                    p.setPedalOrder (0, { "BOOST", "OVERDRIVE" });
                p.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, (int) sr);
                juce::MidiBuffer midi;
                for (int i = 0; i < buf.getNumSamples(); ++i)
                    buf.setSample (0, i, 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / sr));
                for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, buf.getNumSamples() - pos));
                    p.processBlock (b, midi);
                }
                return (double) buf.getRMSLevel (0, buf.getNumSamples() / 2, buf.getNumSamples() / 2);
            };
            const double depoisDb = juce::Decibels::gainToDecibels (comOrdem (false)), antesDb = juce::Decibels::gainToDecibels (comOrdem (true));

            BactoneProcessor p;
            const auto deSempre = p.getPedalOrder (0);
            const bool origem = deSempre.joinIntoString (",") == "COMPRESSOR,SINTETIZADOR,ARPEJO,OCTAVER,FUZZ,OVERDRIVE,BOOST,AUTO-WAH,PITCH"
                                && p.getPedalOrder (1).joinIntoString (",") == "PARAM EQ,PHASER,UNIVIBE,CHORUS,FLANGER,TREMOLO,SLICER"
                                && ! p.params.state.hasProperty ("ordemFrente") && (int) p.params.state.getProperty ("ordemV") == 2;
            p.setPedalOrder (0, { "BOOST", "FUZZ" });
            p.setPedalOrder (1, { "TREMOLO", "NAO EXISTE", "CHORUS" });
            const bool mudou = p.getPedalOrder (0).joinIntoString (",") == "BOOST,FUZZ,COMPRESSOR,SINTETIZADOR,ARPEJO,OCTAVER,OVERDRIVE,AUTO-WAH,PITCH"
                               && p.getPedalOrder (1).joinIntoString (",") == "TREMOLO,CHORUS,PARAM EQ,PHASER,UNIVIBE,FLANGER,SLICER";
            // O estado (o que vai para os presets e para a DAW) leva a ordem; um estado antigo, sem ela, volta à de sempre.
            juce::MemoryBlock estado;
            p.getStateInformation (estado);
            BactoneProcessor q;
            q.setStateInformation (estado.getData(), (int) estado.getSize());
            const bool guardou = q.getPedalOrder (0) == p.getPedalOrder (0) && q.getPedalOrder (1) == p.getPedalOrder (1);
            auto antigo = p.params.copyState();
            antigo.removeProperty ("ordemFrente", nullptr);
            antigo.removeProperty ("ordemLoop", nullptr);
            antigo.removeProperty ("ordemV", nullptr);   // um estado de até à v0.35
            juce::MemoryBlock estadoAntigo;
            if (auto xml = antigo.createXml())
                juce::AudioProcessor::copyXmlToBinary (*xml, estadoAntigo);
            q.setStateInformation (estadoAntigo.getData(), (int) estadoAntigo.getSize());
            // A ordem de antes (com os desligados nos lugares de agora: o Synth, o Arpeggiator, o Phaser e
            // o Univibe; o tremolo antes do flanger, como era).
            const bool antigoDeSempre = q.getPedalOrder (0) == deSempre
                                        && q.getPedalOrder (1).joinIntoString (",") == "PARAM EQ,PHASER,UNIVIBE,CHORUS,TREMOLO,FLANGER,SLICER";

            // Trocar a ordem com um som a passar: o maior salto entre amostras fica como sem trocas.
            auto salto = [&] (bool trocar)
            {
                BactoneProcessor r;
                r.setPlayConfigDetails (1, 2, sr, bloco);
                liga (r, "od_on", 1.0f);
                liga (r, "boost_on", 1.0f);
                liga (r, "chorus_on", 1.0f);
                liga (r, "trem_on", 1.0f);
                r.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, bloco);
                juce::MidiBuffer midi;
                float anterior = 0.0f, maior = 0.0f;
                for (int b = 0; b < 600; ++b)
                {
                    if (trocar && b % 40 == 20)
                    {
                        r.setPedalOrder (0, (b / 40) % 2 == 0 ? juce::StringArray { "BOOST", "OVERDRIVE" } : juce::StringArray { "OVERDRIVE", "BOOST" });
                        r.setPedalOrder (1, (b / 40) % 2 == 0 ? juce::StringArray { "TREMOLO", "CHORUS" } : juce::StringArray {});
                    }
                    for (int i = 0; i < bloco; ++i)
                        buf.setSample (0, i, 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (b * bloco + i) / sr));
                    buf.clear (1, 0, bloco);
                    r.processBlock (buf, midi);
                    if (b < 50)
                        continue;   // as rampas de entrada
                    for (int i = 0; i < bloco; ++i)
                    {
                        const float y = buf.getSample (0, i);
                        maior = juce::jmax (maior, std::abs (y - anterior));
                        anterior = y;
                    }
                }
                return maior;
            };
            const float semTrocas = salto (false), comTrocas = salto (true);
            std::printf ("      Ordem: Boost depois do Overdrive %.1f dBFS, antes %.1f dBFS; de origem %d, muda %d, guarda %d, antigo %d; maior salto sem trocas %.4f, a trocar %.4f\n",
                         depoisDb, antesDb, (int) origem, (int) mudou, (int) guardou, (int) antigoDeSempre, semTrocas, comTrocas);
            verifica (depoisDb > antesDb + 4.0, "ordem dos pedais: o Boost antes do Overdrive empurra-o (comprime); depois, sobe o volume");
            verifica (origem && mudou && guardou && antigoDeSempre,
                      "ordem dos pedais: a de sempre por omissão, fica no estado e nos presets, e um preset antigo dá a de sempre");
            verifica (comTrocas <= semTrocas * 1.3f + 1.0e-4f, "ordem dos pedais: trocar com o som a passar não estala");
        }

        // v0.34: um pedal muda de cadeia (em frente <-> loop) e o som segue-o.
        //  - o Boost (limpo, +12 dB) em frente entra no modelo que satura (sobe pouco); no loop, depois
        //    do modelo, sobe os 12 dB;
        //  - o Overdrive no loop processa exatamente o que sai do amp (um Overdrive à parte sobre a
        //    saída sem ele dá o mesmo, amostra a amostra);
        //  - ida e volta dá o som de origem; os presets antigos dão a ordem de sempre; um pedal mono
        //    depois do chorus soma o estéreo (antes dele, fica); mudar de cadeia com som não estala;
        //  - o CPU com tudo como antes não muda.
        {
            auto toca = [&] (BactoneProcessor& p, double segundos, float amplitude)
            {
                const int n = (int) (sr * segundos);
                juce::AudioBuffer<float> buf (2, n);
                buf.clear();
                for (int i = 0; i < n; ++i)
                    buf.setSample (0, i, amplitude * (float) (std::sin (2.0 * juce::MathConstants<double>::pi * 196.0 * i / sr)
                                                              + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 523.0 * i / sr)));
                juce::MidiBuffer midi;
                for (int pos = 0; pos < n; pos += bloco)
                {
                    juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (bloco, n - pos));
                    p.processBlock (b, midi);
                }
                return buf;
            };
            auto comModelo = [&] (BactoneProcessor& p)
            {
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "amp", 1.0f);
                juce::String erro;
                p.loadNamModel (1, juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam"), erro);
            };
            auto rmsDb = [] (const juce::AudioBuffer<float>& b)
            {
                return (double) juce::Decibels::gainToDecibels (b.getRMSLevel (0, b.getNumSamples() / 2, b.getNumSamples() / 2));
            };

            // O Boost a +12 dB, em frente e no loop.
            auto boost = [&] (int cadeia, bool ligado)
            {
                BactoneProcessor p;
                comModelo (p);
                liga (p, "master", -24.0f);   // longe do limitador
                liga (p, "boost_level", 12.0f);
                liga (p, "boost_on", ligado ? 1.0f : 0.0f);
                if (cadeia == 1)
                    p.setPedalOrder (1, { "BOOST" });
                p.prepareToPlay (sr, bloco);
                return rmsDb (toca (p, 1.0, 0.3f));
            };
            const double semBoost = boost (0, false), frenteSobe = boost (0, true) - semBoost, loopSobe = boost (1, true) - semBoost;

            // O Overdrive no loop: igual a um Overdrive à parte sobre o que sai do amp sem ele.
            BactoneProcessor semOd;
            comModelo (semOd);
            liga (semOd, "master", -12.0f);
            liga (semOd, "od_quality", (float) fx::Overdrive::parametroLeve);   // sem latência: as contas ficam amostra a amostra
            semOd.prepareToPlay (sr, bloco);
            // O reverb (mesmo desligado) dá ao som direto um ganho de 2 (o reverbDry): o que sai do
            // loop é metade do que sai do programa.
            auto antes = toca (semOd, 1.0, 0.3f);
            antes.applyGain (0, 0, antes.getNumSamples(), 0.5f);
            BactoneProcessor comOd;
            comModelo (comOd);
            liga (comOd, "master", -12.0f);
            liga (comOd, "od_on", 1.0f);
            liga (comOd, "od_drive", 6.0f);
            liga (comOd, "od_level", 3.0f);
            liga (comOd, "od_quality", (float) fx::Overdrive::parametroLeve);
            comOd.setPedalOrder (1, { "OVERDRIVE" });
            const bool odNoLoop = comOd.getPedalChain ("OVERDRIVE") == 1 && comOd.getPedalOrder (0).indexOf ("OVERDRIVE") < 0
                                  && comOd.getPedalOrder (1).joinIntoString (",") == "OVERDRIVE,PARAM EQ,PHASER,UNIVIBE,CHORUS,FLANGER,TREMOLO,SLICER";
            comOd.prepareToPlay (sr, bloco);
            const auto depois = toca (comOd, 1.0, 0.3f);
            fx::Overdrive od;
            od.prepare (sr, bloco);
            auto v = [&] (const char* id) { return comOd.params.getRawParameterValue (id)->load(); };
            fx::Overdrive::Extras extras;   // como no processador
            extras.diodo = (int) v ("od_diode");
            extras.medios = std::abs (v ("od_mid") - 5.0f) < 0.005f ? 5.0f : v ("od_mid");
            extras.mediosHz = v ("od_mid_freq");
            extras.mistura = v ("od_mix") * 0.01f > 0.9995f ? 1.0f : v ("od_mix") * 0.01f;
            extras.apertoHz = std::abs (v ("od_tight") - fx::Overdrive::tightOrigem) < 0.5f ? fx::Overdrive::tightOrigem : v ("od_tight");
            extras.alimentacao = (int) v ("od_supply");
            for (int pos = 0; pos < antes.getNumSamples(); pos += bloco)
                od.process (antes.getWritePointer (0) + pos, juce::jmin (bloco, antes.getNumSamples() - pos), true, v ("od_drive"), v ("od_tone"),
                            v ("od_level"), (int) v ("od_voice"), v ("od_bass"), fx::Overdrive::qualidadeDoParametro ((int) v ("od_quality")), extras);
            antes.applyGain (0, 0, antes.getNumSamples(), 2.0f);
            float difOd = 0.0f, picoOd = 0.0f;
            for (int i = 0; i < antes.getNumSamples(); ++i)
            {
                difOd = juce::jmax (difOd, std::abs (antes.getSample (0, i) - depois.getSample (0, i)));
                picoOd = juce::jmax (picoOd, std::abs (depois.getSample (0, i)));
            }
            // E é diferente do Overdrive em frente (entra no modelo).
            BactoneProcessor odFrente;
            comModelo (odFrente);
            liga (odFrente, "master", -12.0f);
            liga (odFrente, "od_on", 1.0f);
            liga (odFrente, "od_drive", 6.0f);
            liga (odFrente, "od_level", 3.0f);
            odFrente.prepareToPlay (sr, bloco);
            const auto frenteBuf = toca (odFrente, 1.0, 0.3f);
            float difFrente = 0.0f;
            for (int i = antes.getNumSamples() / 2; i < antes.getNumSamples(); ++i)
                difFrente = juce::jmax (difFrente, std::abs (frenteBuf.getSample (0, i) - depois.getSample (0, i)));

            // Ida e volta: sem som pelo meio, o estado fica como o de origem e o som é o mesmo, amostra a
            // amostra; com som pelo meio (as trocas a acontecer), volta ao mesmo depois de assentar.
            auto todosLigados = [&] (BactoneProcessor& p)
            {
                p.setPlayConfigDetails (1, 2, sr, bloco);
                for (const char* id : { "comp_on", "fuzz_on", "od_on", "boost_on", "phaser_on", "chorus_on", "trem_on", "peq_on" })
                    liga (p, id, 1.0f);
            };
            BactoneProcessor ref, idaVolta, idaVoltaComSom;
            for (auto* p : { &ref, &idaVolta, &idaVoltaComSom })
                todosLigados (*p);
            bool estadoVolta = true;
            for (const char* id : { "COMPRESSOR", "SINTETIZADOR", "ARPEJO", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH",
                                    "PARAM EQ", "CHORUS", "TREMOLO", "FLANGER", "SLICER" })
            {
                const int de = idaVolta.getPedalChain (id);
                idaVolta.setPedalOrder (1 - de, { id });
                const bool foi = idaVolta.getPedalChain (id) == 1 - de;
                auto ordem = idaVolta.getPedalOrder (de);
                ordem.insert (BactoneProcessor::defaultPedalChain (id) == 0 ? juce::StringArray (BactoneProcessor::pedaisFrente.data(), BactoneProcessor::numPedaisFrente).indexOf (id)
                                                                             : juce::StringArray (BactoneProcessor::pedaisLoop.data(), BactoneProcessor::numPedaisLoop).indexOf (id), id);
                idaVolta.setPedalOrder (de, ordem);
                estadoVolta = estadoVolta && foi && idaVolta.getPedalChain (id) == de
                              && ! idaVolta.params.state.hasProperty ("ordemFrente") && ! idaVolta.params.state.hasProperty ("ordemLoop");
            }
            ref.prepareToPlay (sr, bloco);
            idaVolta.prepareToPlay (sr, bloco);
            idaVoltaComSom.prepareToPlay (sr, bloco);
            const auto somRef = toca (ref, 2.0, 0.2f), somVolta = toca (idaVolta, 2.0, 0.2f);
            float difVolta = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < somRef.getNumSamples(); ++i)
                    difVolta = juce::jmax (difVolta, std::abs (somRef.getSample (ch, i) - somVolta.getSample (ch, i)));
            // Com som: o Overdrive vai ao loop a meio e volta; depois de assentar, igual à referência.
            float difVoltaComSom = 0.0f;
            {
                BactoneProcessor r2;
                todosLigados (r2);
                r2.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> a (2, bloco), b (2, bloco);
                juce::MidiBuffer midi;
                for (int k = 0; k < (int) (3.0 * sr / bloco); ++k)
                {
                    if (k == 40)
                        idaVoltaComSom.setPedalOrder (1, { "OVERDRIVE" });
                    if (k == 120)
                        idaVoltaComSom.setPedalOrder (0, { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE" });
                    for (int i = 0; i < bloco; ++i)
                    {
                        const float x = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 196.0 * (k * bloco + i) / sr);
                        a.setSample (0, i, x);
                        b.setSample (0, i, x);
                    }
                    a.clear (1, 0, bloco);
                    b.clear (1, 0, bloco);
                    r2.processBlock (a, midi);
                    idaVoltaComSom.processBlock (b, midi);
                    if (k * bloco > 2.5 * sr)
                        for (int i = 0; i < bloco; ++i)
                            difVoltaComSom = juce::jmax (difVoltaComSom, std::abs (a.getSample (0, i) - b.getSample (0, i)));
                }
            }

            // Os presets antigos: só com a ordem da v0.29 (cada pedal na sua cadeia), ou sem ordem.
            BactoneProcessor velho;
            auto estadoV029 = velho.params.copyState();
            estadoV029.removeProperty ("ordemV", nullptr);   // (de antes da v0.36)
            estadoV029.setProperty ("ordemFrente", "BOOST,OVERDRIVE,COMPRESSOR,OCTAVER,FUZZ,PHASER,UNIVIBE", nullptr);
            estadoV029.setProperty ("ordemLoop", "TREMOLO,CHORUS,PARAM EQ", nullptr);
            juce::MemoryBlock blocoV029;
            if (auto xml = estadoV029.createXml())
                juce::AudioProcessor::copyXmlToBinary (*xml, blocoV029);
            velho.setStateInformation (blocoV029.getData(), (int) blocoV029.getSize());
            // (os pedais da v0.34 entram no fim de cada cadeia, como antes desta mudança; v0.36: o Synth e o
            // Arpeggiator, desligados, nos seus lugares, à cabeça porque o compressor não é o primeiro; o
            // Phaser e o Univibe, desligados, no loop)
            const bool v029 = velho.getPedalOrder (0).joinIntoString (",") == "SINTETIZADOR,ARPEJO,BOOST,OVERDRIVE,COMPRESSOR,OCTAVER,FUZZ,AUTO-WAH,PITCH"
                              && velho.getPedalOrder (1).joinIntoString (",") == "PHASER,UNIVIBE,TREMOLO,CHORUS,PARAM EQ,FLANGER,SLICER";
            // Um estado com um pedal na outra cadeia fica guardado e volta igual.
            velho.setPedalOrders ({ "CHORUS", "FUZZ" }, { "PARAM EQ", "COMPRESSOR", "TREMOLO" });
            juce::MemoryBlock blocoNovo;
            velho.getStateInformation (blocoNovo);
            BactoneProcessor novo;
            novo.setStateInformation (blocoNovo.getData(), (int) blocoNovo.getSize());
            const bool guardaFila = novo.getPedalOrder (0).joinIntoString (",") == "CHORUS,FUZZ,SINTETIZADOR,ARPEJO,OCTAVER,OVERDRIVE,BOOST,AUTO-WAH,PITCH"
                                    && novo.getPedalOrder (1).joinIntoString (",") == "PARAM EQ,COMPRESSOR,TREMOLO,PHASER,UNIVIBE,FLANGER,SLICER"
                                    && novo.getPedalChain ("COMPRESSOR") == 1 && novo.getPedalChain ("CHORUS") == 0;
            // Uma cadeia sem lista: o que era dela e lá não vem volta ao fim da sua cadeia de sempre; o
            // que está na outra fica lá. As duas vazias: a ordem de sempre.
            novo.setPedalOrder (1, {});
            const bool reposto1 = novo.getPedalOrder (1).joinIntoString (",") == "PARAM EQ,PHASER,UNIVIBE,FLANGER,TREMOLO,SLICER"
                                  && novo.getPedalOrder (0).joinIntoString (",") == "CHORUS,FUZZ,SINTETIZADOR,ARPEJO,OCTAVER,OVERDRIVE,BOOST,AUTO-WAH,PITCH,COMPRESSOR";
            novo.setPedalOrders ({}, {});
            const bool reposto = reposto1 && novo.getPedalOrder (1).joinIntoString (",") == "PARAM EQ,PHASER,UNIVIBE,CHORUS,FLANGER,TREMOLO,SLICER"
                                 && ! novo.params.state.hasProperty ("ordemFrente") && ! novo.params.state.hasProperty ("ordemLoop");

            // Um pedal mono depois do chorus soma o estéreo (esquerda = direita); antes dele, fica.
            auto ligaDe = [] (const juce::String& id) -> const char*
            {
                static const std::map<juce::String, const char*> m { { "CHORUS", "chorus_on" }, { "PHASER", "phaser_on" }, { "FLANGER", "flanger_on" },
                                                                    { "SLICER", "slicer_on" }, { "PITCH", "pitch_on" } };
                const auto it = m.find (id);
                return it != m.end() ? it->second : nullptr;
            };
            auto largura = [&] (const juce::StringArray& loop, const juce::StringArray& frente)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                for (const auto& id : loop)   // só os da lista ligados
                    if (const auto* par = ligaDe (id))
                        liga (p, par, 1.0f);
                for (const auto& id : frente)
                    if (const auto* par = ligaDe (id))
                        liga (p, par, 1.0f);
                p.setPedalOrders (frente, loop);
                p.prepareToPlay (sr, bloco);
                const auto b = toca (p, 1.0, 0.2f);
                double lado = 0.0, meio = 0.0;
                for (int i = b.getNumSamples() / 2; i < b.getNumSamples(); ++i)
                {
                    lado += juce::square ((double) b.getSample (0, i) - b.getSample (1, i));
                    meio += juce::square ((double) b.getSample (0, i) + b.getSample (1, i));
                }
                return juce::Decibels::gainToDecibels (std::sqrt (lado / juce::jmax (1.0e-20, meio)), -200.0);
            };
            const double phaserDepois = largura ({ "CHORUS", "PHASER" }, {}), phaserAntes = largura ({ "PHASER", "CHORUS" }, {}),
                         chorusFrente = largura ({}, { "CHORUS" }),
                         // v0.34: o flanger também faz o estéreo (um pedal da frente depois dele soma-o); o
                         // slicer depois do chorus deixa-o passar; o flanger em frente é mono.
                         depoisFlanger = largura ({ "FLANGER", "PITCH" }, {}), slicerDepois = largura ({ "CHORUS", "SLICER" }, {}),
                         flangerFrente = largura ({}, { "FLANGER" }), flangerLoop = largura ({ "FLANGER" }, {});

            // Mudar de cadeia com som a passar: o maior salto entre amostras fica como sem trocas.
            auto salto = [&] (bool trocar)
            {
                BactoneProcessor r;
                r.setPlayConfigDetails (1, 2, sr, bloco);
                for (const char* id : { "od_on", "boost_on", "chorus_on", "trem_on", "phaser_on" })
                    liga (r, id, 1.0f);
                r.prepareToPlay (sr, bloco);
                juce::AudioBuffer<float> buf (2, bloco);
                juce::MidiBuffer midi;
                float anterior = 0.0f, maior = 0.0f;
                for (int b = 0; b < 600; ++b)
                {
                    if (trocar && b % 40 == 20)
                    {
                        if ((b / 40) % 2 == 0)
                            r.setPedalOrders ({ "TREMOLO", "BOOST" }, { "CHORUS", "OVERDRIVE", "PHASER" });
                        else
                            r.setPedalOrders ({}, {});
                    }
                    for (int i = 0; i < bloco; ++i)
                        buf.setSample (0, i, 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (b * bloco + i) / sr));
                    buf.clear (1, 0, bloco);
                    r.processBlock (buf, midi);
                    if (b < 50)
                        continue;
                    for (int i = 0; i < bloco; ++i)
                    {
                        const float y = buf.getSample (0, i);
                        maior = juce::jmax (maior, std::abs (y - anterior));
                        anterior = y;
                    }
                }
                return maior;
            };
            const float saltoSem = salto (false), saltoCom = salto (true);

            // O CPU: a ordem de sempre e com um pedal (desligado) na outra cadeia gastam o mesmo. Medem-se à
            // vez, e fica a melhor de cada: a máquina do GitHub muda de velocidade a meio (14,7 a 24 ms).
            double msSempre = 1.0e9, msMudado = 1.0e9;
            {
                BactoneProcessor deSempre, mudado;
                for (auto* p : { &deSempre, &mudado })
                {
                    p->setPlayConfigDetails (1, 2, sr, bloco);
                    liga (*p, "chorus_on", 1.0f);
                    if (p == &mudado)
                        p->setPedalOrders ({ "CHORUS" }, { "PARAM EQ", "COMPRESSOR", "TREMOLO" });
                    p->prepareToPlay (sr, bloco);
                    toca (*p, 0.5, 0.2f);
                }
                auto mede = [&] (BactoneProcessor& p, double& melhor)
                {
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    toca (p, 3.0, 0.2f);
                    melhor = juce::jmin (melhor, juce::Time::getMillisecondCounterHiRes() - t0);
                };
                for (int vez = 0; vez < 8; ++vez)
                {
                    mede (deSempre, msSempre);
                    mede (mudado, msMudado);
                }
            }

            std::printf ("      Pedais de fila: Boost +12 dB em frente %+.1f dB, no loop %+.1f dB; Overdrive no loop vs. à parte %.2g (pico %.2f), vs. em frente %.3f; no loop %d\n",
                         frenteSobe, loopSobe, (double) difOd, (double) picoOd, (double) difFrente, (int) odNoLoop);
            std::printf ("      Ida e volta: estado %d, som %.2g; com som pelo meio, depois de assentar %.2g; v0.29 %d, guarda %d, repõe %d\n",
                         (int) estadoVolta, (double) difVolta, (double) difVoltaComSom, (int) v029, (int) guardaFila, (int) reposto);
            std::printf ("      Estéreo (lado/meio): phaser depois do chorus %.1f dB, antes %.1f dB, chorus em frente %.1f dB; salto sem trocas %.4f, a mudar de fila %.4f; CPU de sempre %.1f ms, mudado %.1f ms\n",
                         phaserDepois, phaserAntes, chorusFrente, (double) saltoSem, (double) saltoCom, msSempre, msMudado);
            verifica (loopSobe > 10.5 && loopSobe < 13.5 && frenteSobe < loopSobe - 3.0,
                      "pedais de fila: o Boost em frente entra no modelo (sobe pouco); no loop, depois do modelo, sobe os 12 dB");
            verifica (odNoLoop && difOd < 1.0e-5f && picoOd < 0.85f && difFrente > 0.01f,
                      "pedais de fila: o Overdrive no loop processa o que sai do amp (igual a um à parte, amostra a amostra) e soa diferente de em frente");
            verifica (estadoVolta && difVolta == 0.0f && difVoltaComSom < 1.0e-4f,
                      "pedais de fila: cada pedal vai à outra cadeia e volta, e o som é o de origem");
            verifica (v029 && guardaFila && reposto,
                      "pedais de fila: os presets da v0.29 abrem com a ordem deles; o sítio fica no estado e nos presets");
            std::printf ("      Estéreo (v0.34): pitch depois do flanger %.1f dB, flanger sozinho no loop %.1f dB, em frente %.1f dB; slicer depois do chorus %.1f dB\n",
                         depoisFlanger, flangerLoop, flangerFrente, slicerDepois);
            verifica (depoisFlanger < -120.0 && flangerLoop > -60.0 && flangerFrente < -120.0 && slicerDepois > -40.0,
                      "pedais de fila: o flanger faz o estéreo (no loop) e um pedal da frente depois dele soma-o; em frente é mono; o slicer deixa-o passar");
            verifica (phaserDepois < -120.0 && phaserAntes > -40.0 && chorusFrente < -120.0,
                      "pedais de fila: um pedal mono depois do chorus soma o estéreo; antes dele (ou o chorus em frente) é mono só até ao chorus");
            verifica (saltoCom <= saltoSem * 1.3f + 1.0e-4f, "pedais de fila: mudar de cadeia com o som a passar não estala");
            verificaTempo (msMudado < msSempre * 1.25 + 2.0, "pedais de fila: um pedal noutra cadeia não gasta mais CPU");
        }

        // Ligado a 0 dB, o som fica igual.
        auto saidaCom = [&] (bool ligado)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "geq_on", ligado ? 1.0f : 0.0f);
            p.prepareToPlay (sr, bloco);
            return processaFrase (p, sr, bloco);
        };
        const auto desligado = saidaCom (false), ligadoPlano = saidaCom (true);
        float diferenca = 0.0f;
        for (int i = 0; i < desligado.getNumSamples(); ++i)
            diferenca = juce::jmax (diferenca, std::abs (desligado.getSample (0, i) - ligadoPlano.getSample (0, i)));
        verifica (diferenca < 1.0e-4f, "EQ gráfico: ligado com tudo a 0 dB, o som fica igual");
    }

    {
        // Delay a tempo: 1/8 pontuada a 120 BPM (metrónomo) = 375 ms; 1/4 com Tap a 100 BPM = 600 ms.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "delay_on", 1);
        liga (p, "delay_sync", 2);
        liga (p, "met_bpm", 120);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> b (2, bloco);
        juce::MidiBuffer m;
        auto passa = [&] (double segundos)
        {
            for (int pos = 0; pos < (int) (segundos * sr); pos += bloco)
            {
                b.clear();
                p.processBlock (b, m);
            }
        };
        passa (0.05);
        const float pontuada = p.getDelayMs();
        liga (p, "delay_sync", 1);
        p.tapTempo();
        passa (0.6);
        p.tapTempo();
        passa (0.05);
        const float seminima = p.getDelayMs();
        std::printf ("      Delay a tempo: 1/8 pontuada a 120 BPM %.1f ms; 1/4 com Tap a 100 BPM %.1f ms\n", pontuada, seminima);
        verifica (std::abs (pontuada - 375.0f) < 1.0f && std::abs (seminima - 600.0f) < 15.0f,
                  "delay a tempo: segue o metrónomo e o Tap");
    }

    {
        // Tap com o Delay em Livre (como num pedal): duas batidas a 0,5 s (120 BPM) põem o Tempo
        // do Delay a 500 ms; com uma Sincronia escolhida, o botão Tempo não mexe.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "delay_on", 1);
        liga (p, "delay_time", 380.0f);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> b (2, bloco);
        juce::MidiBuffer m;
        auto passa = [&] (double segundos)
        {
            for (int pos = 0; pos < (int) (segundos * sr); pos += bloco)
            {
                b.clear();
                p.processBlock (b, m);
            }
        };
        auto tempo = [&] { return p.params.getRawParameterValue ("delay_time")->load(); };
        passa (0.05);
        p.tapTempo();
        passa (0.5);
        p.tapTempo();
        passa (0.05);
        p.applyPendingNow();   // a mudança do botão faz-se na thread da interface
        const float livre = tempo();
        passa (0.05);
        const float ouvido = p.getDelayMs();
        liga (p, "delay_time", 380.0f);
        liga (p, "delay_sync", 1);
        passa (2.5);   // mais de 2 s: o Tap recomeça a contar
        p.tapTempo();
        passa (0.4);
        p.tapTempo();
        passa (0.05);
        p.applyPendingNow();
        const float comSincronia = tempo();
        std::printf ("      Tap em Livre: Tempo do Delay %.0f ms (ouve-se %.0f ms); com Sincronia 1/4 o botão fica %.0f ms\n",
                     livre, ouvido, comSincronia);
        verifica (std::abs (livre - 500.0f) < 15.0f && std::abs (ouvido - livre) < 1.0f && std::abs (comSincronia - 380.0f) < 1.0f,
                  "delay: em Livre, o Tap acerta o Tempo (um tempo); com Sincronia não mexe no botão");
    }

    {
        // Arpejador: tercinas, swing, duração das notas e os quatro sons.
        auto notasDoArpejo = [&] (std::function<void (BactoneProcessor&)> configura, std::vector<std::pair<double, double>>& notas, double& rms)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "arp_on", 1);
            configura (p);
            p.prepareToPlay (sr, bloco);
            // Tap a 120 BPM e depois o acorde de Lá menor.
            const int total = (int) (sr * 3.0);
            std::vector<float> guitarra ((size_t) total, 0.0f);
            const auto x = acorde ({ 45, 52, 57, 60, 64 }, 2.0, false, 31);
            for (size_t i = 0; i < x.size(); ++i)
                guitarra[(size_t) (0.6 * sr) + i] = x[i];
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            for (int pos = 0; pos < total; pos += bloco)
            {
                if (pos == 0 || pos == (int) (0.5 * sr) / bloco * bloco)
                    p.tapTempo();
                buf.clear();
                for (int i = 0; i < bloco && pos + i < total; ++i)
                    buf.setSample (0, i, guitarra[(size_t) (pos + i)]);
                midi.clear();
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto msg = meta.getMessage();
                    const double t = (pos + meta.samplePosition) / sr;
                    if (msg.isNoteOn())
                        notas.push_back ({ t, -1.0 });
                    else if (msg.isNoteOff() && ! notas.empty() && notas.back().second < 0.0)
                        notas.back().second = t;
                }
                if (pos > (int) (1.5 * sr))
                    soma += (double) buf.getRMSLevel (0, 0, bloco) * buf.getRMSLevel (0, 0, bloco);
            }
            rms = std::sqrt (soma / (1.5 * sr / bloco));
        };
        auto intervalos = [] (const std::vector<std::pair<double, double>>& n)
        {
            std::vector<double> d;
            for (size_t i = 1; i < n.size(); ++i)
                d.push_back (n[i].first - n[i - 1].first);
            return d;
        };

        std::vector<std::pair<double, double>> tercinas, swing, curtas;
        double rmsT = 0.0, rmsS = 0.0, rmsC = 0.0;
        notasDoArpejo ([] (BactoneProcessor& p) { liga (p, "arp_division", 2); }, tercinas, rmsT);
        notasDoArpejo ([] (BactoneProcessor& p) { liga (p, "arp_swing", 100); }, swing, rmsS);
        notasDoArpejo ([] (BactoneProcessor& p) { liga (p, "arp_gate", 25); }, curtas, rmsC);

        bool tercOk = tercinas.size() > 6;
        for (double d : intervalos (tercinas))
            tercOk = tercOk && std::abs (d - 0.5 / 3.0) < 0.003;
        const auto ds = intervalos (swing);
        bool swingOk = ds.size() > 6;
        for (size_t i = 0; i + 1 < ds.size(); i += 2)   // pares: longo (1/3 de passo a mais) e curto
            swingOk = swingOk && std::abs (ds[i] - 2.0 * ds[i + 1]) < 0.004;   // 2:1, seja qual for o andamento exato do Tap
        bool duracaoOk = curtas.size() > 6;
        for (auto& n : curtas)
            if (n.second > 0.0)
                duracaoOk = duracaoOk && std::abs ((n.second - n.first) - 0.25 * 0.25) < 0.003;
        std::printf ("      Arpejo com swing, intervalos (s):");
        for (double d : ds)
            std::printf (" %.3f", d);
        std::printf ("\n");
        std::printf ("      Arpejo: %d notas em tercinas, %d com swing, %d com duração de 25%%\n",
                     (int) tercinas.size(), (int) swing.size(), (int) curtas.size());
        verifica (tercOk, "arpejador: tercinas a 120 BPM, uma nota a cada 1/6 s");
        verifica (swingOk, "arpejador: com swing a 100%, as notas alternam longo/curto (shuffle de tercina)");
        verifica (duracaoOk, "arpejador: com duração de 25%, as notas MIDI acabam a 1/4 do passo");

        // (v0.84) Os oito sons tocam, com volumes parecidos (até 6 dB uns dos outros).
        bool sonsOk = true;
        double rmsMin = 1.0e9, rmsMax = 0.0;
        for (int som = 0; som < arp::SomArpejo::numSons; ++som)
        {
            std::vector<std::pair<double, double>> n;
            double rms = 0.0;
            notasDoArpejo ([som] (BactoneProcessor& p) { liga (p, "arp_wave", (float) som); liga (p, "arp_level", 0); }, n, rms);
            std::printf ("      Arpejo, som %d: RMS %.4f\n", som, rms);
            sonsOk = sonsOk && std::isfinite (rms) && rms > 0.005;
            rmsMin = juce::jmin (rmsMin, rms);
            rmsMax = juce::jmax (rmsMax, rms);
        }
        verifica (sonsOk, "arpejador: os oito sons (pluck, quadrada, dente de serra, sino, pad, baixo, órgão, lead) tocam");
        verifica (rmsMax < rmsMin * 2.0, "arpejador: os oito sons com volumes parecidos (até 6 dB)");
    }

    {
        // Atalhos de teclado no Palco.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* e = dynamic_cast<BactoneEditor*> (editor.get());
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto tecla = [&] (juce::juce_wchar c) { return editor->keyPressed (juce::KeyPress ((int) juce::CharacterFunctions::toUpperCase (c), juce::ModifierKeys(), c)); };
        const bool canal = tecla ('3') && valor ("amp") == 2.0f;
        const bool comp = tecla ('q') && valor ("comp_on") > 0.5f;
        const bool reverb = tecla ('g') && valor ("reverb_on") > 0.5f;
        const bool afinador = tecla ('x') && valor ("tuner_on") > 0.5f;
        const bool esc = editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && valor ("tuner_on") < 0.5f;
        e->getStageView()->openPanel ("DELAY");
        const bool painelBloqueia = ! tecla ('w') && valor ("oct_on") < 0.5f;
        editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        const bool fechou = ! e->getStageView()->isPanelOpen();
        verifica (canal && comp && reverb && afinador && esc && painelBloqueia && fechou,
                  "Palco: atalhos de teclado (3 Lead, Q compressor, G reverb, X afinador, Esc fecha)");
    }

    {
        // Pedal de expressão no modo Parâmetro: varre a mistura do sintetizador de 20% a 60%.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "expr_mode", 3);
        liga (p, "expr_target", 0);
        liga (p, "expr_min", 20);
        liga (p, "expr_max", 60);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> b (2, bloco);
        auto blocoCom = [&] (int cc11)
        {
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 11, cc11), 0);
            b.clear();
            p.processBlock (b, m);
            return p.params.getRawParameterValue ("synth_mix")->load();
        };
        const float atras = blocoCom (0), meio = blocoCom (64), frente = blocoCom (127);
        std::printf ("      Pedal de expressão para a mistura do sintetizador: %.1f%% / %.1f%% / %.1f%%\n", atras, meio, frente);
        verifica (std::abs (atras - 20.0f) < 0.5f && std::abs (meio - 40.2f) < 0.6f && std::abs (frente - 60.0f) < 0.5f,
                  "pedal de expressão: no modo Parâmetro, move o destino entre o mínimo e o máximo");
    }

    {
        // Preset modificado: muda ao mexer no som, não com o afinador, e guardar limpa o aviso.
        BactoneProcessor p;
        const auto pasta = pastaTeste.getChildFile ("Modificado").getChildFile ("Presets");
        p.presets.setFolder (pasta);
        p.presets.escreveFabricaAntiga();
        p.presets.load ("Clean Brilhante");
        const bool limpo = ! p.isPresetModified();
        liga (p, "tuner_on", 1);
        const bool afinadorNaoConta = ! p.isPresetModified();
        liga (p, "gain", 7.5f);
        const bool mexeu = p.isPresetModified();
        const bool guardou = p.savePreset ("Clean Brilhante") && ! p.isPresetModified();
        verifica (limpo && afinadorNaoConta && mexeu && guardou,
                  "presets: aviso de modificado (o afinador não conta; guardar limpa o aviso)");
    }

    {
        // Medidor de saída e aviso do limitador.
        auto medidor = [&] (float masterDb, float amplitude, int& hits)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 2);
            liga (p, "master", masterDb);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            for (int pos = 0; pos < (int) (0.5 * sr); pos += bloco)
            {
                for (int i = 0; i < bloco; ++i)
                    b.setSample (0, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (pos + i) / sr));
                p.processBlock (b, m);
            }
            hits = p.takeLimiterHits();
            return juce::Decibels::gainToDecibels (p.takeOutputPeak());
        };
        int hitsNormal = 0, hitsAlto = 0;
        const float normal = medidor (0.0f, 0.2f, hitsNormal), alto = medidor (12.0f, 0.5f, hitsAlto);
        std::printf ("      Medidor de saída: %.1f dBFS (normal, limitador %d blocos), %.1f dBFS (Master +12, limitador %d blocos)\n",
                     normal, hitsNormal, alto, hitsAlto);
        verifica (normal < -1.0f && normal > -40.0f && hitsNormal == 0 && hitsAlto > 0 && alto <= 0.0f,
                  "medidor de saída: mostra o pico e avisa quando o limitador atua");
    }

    {
        // Medidor de entrada: o pico tal como chega (o botão Entrada não conta) e o aviso perto de 0 dBFS.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "input", -24.0f);
        p.prepareToPlay (sr, bloco);
        auto toca = [&] (float amplitude, int& avisos)
        {
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            for (int k = 0; k < 20; ++k)
            {
                b.clear();
                for (int i = 0; i < bloco; ++i)
                    b.setSample (0, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (k * bloco + i) / sr));
                p.processBlock (b, m);
            }
            avisos = p.takeInputClips();
            return p.takeInputPeak();
        };
        int avisosNormal = 0, avisosAlto = 0;
        const float normal = toca (0.25f, avisosNormal), alto = toca (0.98f, avisosAlto);
        verifica (std::abs (normal - 0.25f) < 0.01f && avisosNormal == 0 && alto > 0.97f && avisosAlto > 0 && p.takeInputPeak() == 0.0f,
                  "medidor de entrada: mostra o pico antes do botão Entrada e avisa perto de 0 dBFS");
    }

    {
        // Modo concerto: os atalhos e os pedais continuam; o resto bloqueia; sair pede duplo clique.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->setConcertMode (true);
        const bool atalho = editor->keyPressed (juce::KeyPress ('Q', juce::ModifierKeys(), 'q'))
                            && p.params.getRawParameterValue ("comp_on")->load() > 0.5f;
        stage->setConcertMode (false);
        verifica (atalho && ! stage->isConcertMode(), "modo concerto: os pedais continuam a responder");
    }

    {
        // v0.80 (pedido do utilizador): na barra de baixo ficam Opções, Gravar DI e Live mode (Presets,
        // Som A/B e Desfazer saíram; o Layout do cabeçalho passou para as Opções). No Live mode saem as
        // Opções e o painel do lado, e o resto começa na margem.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        editor->setSize (1400, 820);
        auto& opcoes = stage->getOpcoesButton();
        const bool naBarra = opcoes.isVisible() && opcoes.getY() > stage->getHeight() - 80
                             && ! opcoes.getBounds().intersects (stage->getConcertButton().getBounds());
        const auto menu = opcao (stage->styleMenu().menu, juce::String::fromUTF8 ("Poupança de CPU")) != 0
                          && opcao (stage->styleMenu().menu, "estado") == 0;   // v0.81: sem guardar/carregar/repor o estado
        // (21/12/2026: o painel do lado é a página do separador BIBLIOTECA; à saída do Live mode volta-se ao RIG)
        stage->mostraBiblioteca (true);
        const bool ladoAntes = stage->getPainelLado().isVisible();
        stage->setConcertMode (true);
        const bool live = ! opcoes.isVisible() && ! stage->getPainelLado().isVisible() && stage->getConcertButton().isVisible();
        stage->setConcertMode (false);
        const bool volta = opcoes.isVisible() && ! stage->getPainelLado().isVisible() && stage->getAbaBiblioteca().isVisible();
        std::printf ("      Barra: Opções no rodapé %d, menu %d, painel do lado %d; Live mode sem Opções nem painel %d, volta %d\n",
                     (int) naBarra, (int) menu, (int) ladoAntes, (int) live, (int) volta);
        verifica (naBarra && menu && ladoAntes && live && volta,
                  "barra (v0.80): o botão Opções no rodapé com o que era do Layout; no Live mode saem as Opções e o painel do lado");
    }

    {
        // v0.80: a página dos controladores MIDI (Opções › Controladores MIDI…): lista os comandos, tocar aprende
        // com a mensagem seguinte, o ✕ esquece, a procura encontra pelo nome e pelo CC, e mostra a última mensagem.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setMidiLearnFile (pastaTeste.getChildFile ("MIDI pagina.xml"));
        p.forgetAllMidi();
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->styleMenu().escolhe (stage::StageView::idDoMidi);
        auto* pagina = stage->getMidiPanel();
        bool aprendeu = false, procurou = false, esqueceu = false, ultima = false;
        if (pagina != nullptr)
        {
            int linha = -1;
            for (int r = 0; r < pagina->numRows(); ++r)
                if (pagina->rowId (r) == "delay_mix")
                    linha = r;
            pagina->clickRow (linha, false);
            juce::AudioBuffer<float> buf (2, bloco);
            buf.clear();
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 102, 64), 0);
            p.processBlock (buf, midi);
            aprendeu = p.describeMidiFor ("delay_mix").contains ("CC 102") && p.getMidiLearnTarget().isEmpty();
            ultima = p.ultimaMensagemMidi() == "CC 102 = 64";
            pagina->setSearch ("cc 102");
            procurou = pagina->numRows() == 1 && pagina->rowId (0) == "delay_mix" && pagina->rowText (0).contains ("CC 102");
            pagina->clickRow (0, true);
            esqueceu = p.describeMidiFor ("delay_mix").isEmpty();
        }
        stage->closePanel();
        std::printf ("      Página MIDI: abriu %d, aprendeu %d, última %d, procura %d, esqueceu %d\n",
                     (int) (pagina != nullptr), (int) aprendeu, (int) ultima, (int) procurou, (int) esqueceu);
        verifica (pagina != nullptr && aprendeu && ultima && procurou && esqueceu,
                  "MIDI (v0.80): a página dos controladores aprende com um toque, mostra a última mensagem, procura e esquece");
    }

    {
        // v0.80: as ligações MIDI têm modo e limites, e os CC de origem são ligações como as outras.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto ficheiro = pastaTeste.getChildFile ("MIDI modos.xml");
        ficheiro.deleteFile();
        p.setMidiLearnFile (ficheiro);
        juce::AudioBuffer<float> buf (2, bloco);
        auto manda = [&] (juce::MidiMessage m)
        {
            buf.clear();
            juce::MidiBuffer midi;
            midi.addEvent (m, 0);
            p.processBlock (buf, midi);
        };
        auto valor = [&] (const char* id) { return p.params.getParameter (id)->getValue(); };
        // Os de origem: CC 22 liga o boost, CC 23 desliga, o pad 36 alterna, o CC 21 passa ao canal seguinte.
        const auto boost = p.ligacoesDe ("boost_on");
        const bool temOrigem = boost.size() == 3 && p.describeMidiFor ("gain").contains ("CC 74");
        p.params.getParameter ("boost_on")->setValueNotifyingHost (0.0f);
        manda (juce::MidiMessage::controllerEvent (1, 22, 127));
        const bool liga = valor ("boost_on") > 0.5f;
        manda (juce::MidiMessage::controllerEvent (1, 23, 127));
        const bool desliga = valor ("boost_on") < 0.5f;
        p.params.getParameter ("amp")->setValueNotifyingHost (0.0f);
        manda (juce::MidiMessage::controllerEvent (1, 21, 127));
        manda (juce::MidiMessage::controllerEvent (1, 21, 0));
        manda (juce::MidiMessage::controllerEvent (1, 21, 127));
        manda (juce::MidiMessage::controllerEvent (1, 21, 0));
        manda (juce::MidiMessage::controllerEvent (1, 21, 127));
        const bool seguinte = std::abs (p.params.getRawParameterValue ("amp")->load() - 2.0f) < 0.01f;   // pára no último
        // Limites: o CC 74 (gain) só de 20 % a 60 %.
        p.setLigacaoMidi ({ false, 74, BactoneProcessor::midiAuto, 0.2f, 0.6f });
        manda (juce::MidiMessage::controllerEvent (1, 74, 127));
        const float cima = valor ("gain");
        manda (juce::MidiMessage::controllerEvent (1, 74, 0));
        const float baixo = valor ("gain");
        const bool limites = std::abs (cima - 0.6f) < 0.01f && std::abs (baixo - 0.2f) < 0.01f;
        // Momentâneo: o pad 39 (reverb) liga enquanto se carrega.
        p.setLigacaoMidi ({ true, 39, BactoneProcessor::midiMomentaneo, 0.0f, 1.0f });
        p.params.getParameter ("reverb_on")->setValueNotifyingHost (0.0f);
        manda (juce::MidiMessage::noteOn (10, 39, (juce::uint8) 100));
        const bool carregado = valor ("reverb_on") > 0.5f;
        manda (juce::MidiMessage::noteOff (10, 39));
        const bool largado = valor ("reverb_on") < 0.5f;
        // Grava e volta a ler o modo e os limites; esquecer tudo não traz os de origem de volta.
        BactoneProcessor q;
        q.setMidiLearnFile (ficheiro);
        bool leu = false;
        for (const auto& l : q.ligacoesDe ("gain"))
            leu = leu || (l.numero == 74 && std::abs (l.maximo - 0.6f) < 0.001f);
        for (const auto& l : q.ligacoesDe ("reverb_on"))
            leu = leu && (! l.nota || l.numero != 39 || l.modo == BactoneProcessor::midiMomentaneo);
        q.forgetAllMidi();
        BactoneProcessor r;
        r.setMidiLearnFile (ficheiro);
        const bool vazio = ! r.hasLearnedMidi();
        r.reporMidiDeOrigem();
        const bool reposto = r.ligacoesDe ("boost_on").size() == 3;
        std::printf ("      MIDI: origem %d, liga %d, desliga %d, seguinte %d, limites %d (%.2f a %.2f), momentâneo %d/%d, gravado %d, esquecer %d, repor %d\n",
                     (int) temOrigem, (int) liga, (int) desliga, (int) seguinte, (int) limites, (double) baixo, (double) cima,
                     (int) carregado, (int) largado, (int) leu, (int) vazio, (int) reposto);
        verifica (temOrigem && liga && desliga && seguinte, "MIDI (v0.80): os CC e pads de origem são ligações (liga, desliga, alterna, seguinte)");
        verifica (limites && carregado && largado && leu, "MIDI (v0.80): mínimo e máximo, modo momentâneo, e ficam gravados");
        verifica (vazio && reposto, "MIDI (v0.80): esquecer tudo não traz os de origem de volta; «Repor de origem» sim");
        ficheiro.deleteFile();
    }

    {
        // v0.80: no Live mode o nome do patch vem para o cabeçalho e tocar-lhe abre a lista grande; um toque
        // num patch escolhe-o e fecha a lista. (v0.96: sem presets de fábrica, dois patches do utilizador.)
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        auto editor = abreEditor (p);   // (põe a pasta dos presets da janela, vazia)
        p.presets.save ("Meu limpo");
        p.presets.save ("Meu sujo");
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        editor->setSize (1400, 820);
        const bool foraSemNome = stage->getPatchNome().isEmpty();
        stage->setConcertMode (true);
        const bool comNome = ! stage->getPatchNome().isEmpty() && ! stage->getPatchNome().intersects (stage->getTunerTile().getBounds());
        stage->abreListaDoPalco();
        auto* lista = stage->getPresetPanel();
        bool escolheu = false;
        if (lista != nullptr)
            for (int r = 0; r < lista->numRows() && ! escolheu; ++r)
                if (! lista->rowIsHeader (r))
                {
                    const auto nome = lista->rowName (r);
                    lista->chooseRow (r, true);
                    escolheu = p.presets.getCurrent() == nome;   // (a lista fecha-se a seguir, na fila de mensagens)
                }
        stage->setConcertMode (false);
        std::printf ("      Live mode: nome fora %d, no cabeçalho %d, lista %d, escolheu e fechou %d\n",
                     (int) foraSemNome, (int) comNome, (int) (lista != nullptr), (int) escolheu);
        verifica (foraSemNome && comNome && escolheu, "Live mode (v0.80): o nome do patch no cabeçalho abre a lista grande; um toque escolhe e fecha");
    }

    {
        // As preferências do ecrã (Palco.json, v0.36): o ambiente e a poupança de CPU. Um ficheiro de
        // antes (com filas, tema e estilo) dá o ambiente de origem e guarda a poupança.
        using disposicao::Disposicao;
        const auto f = pastaTeste.getChildFile ("Palco preferencias.json");
        Disposicao d;
        d.ambiente = "aluminio";
        d.poupanca = true;
        d.grava (f);
        const auto lido = Disposicao::le (f);
        f.replaceWithText ("{\"versao\":3,\"tema\":\"claro\",\"estilo\":\"cadeia\",\"poupanca\":true,\"filas\":[{\"zona\":\"amp\",\"mosaicos\":[{\"id\":\"AMP\"}]}]}");
        const auto antigo = Disposicao::le (f);
        f.replaceWithText ("{\"ambiente\":\"nao existe\",\"fundo\":\"praia\"}");
        const auto estranho = Disposicao::le (f);
        d.fundo = "madeira";
        d.grava (f);
        const auto comFundo = Disposicao::le (f);
        // v0.88 (escolha do utilizador, 16/12/2026): sempre o Grafite com o fundo liso (a madeira saiu); o
        // que estiver gravado já não conta.
        verifica (lido.ambiente == "grafite" && lido.poupanca && antigo.ambiente == "grafite" && antigo.poupanca && estranho.ambiente == "grafite"
                      && estranho.fundo == "liso" && comFundo.fundo == "liso" && antigo.fundo == "liso"
                      && Disposicao::porOmissao().ambiente == "grafite" && Disposicao::porOmissao().fundo == "liso" && ! Disposicao::porOmissao().poupanca,
                  "ecrã novo: o Palco.json guarda a poupança; o esquema de cores e o fundo são sempre o Grafite com o fundo liso (v0.88)");
    }

    {
        // Os três ambientes (a secção 9 da especificação): os nomes nas duas línguas, o contraste do
        // texto (>= 4,5) em cada fundo onde ele aparece, o Palco pinta-se com as cores do escolhido,
        // fica gravado, duas janelas têm cada uma o seu, e mudar com o som a correr não mexe no som.
        const auto& todos = stage::ambiente::todos();
        const auto& nomes = disposicao::ambientes();
        // v0.88: o Grafite (o de origem), Carvão, Alumínio e OLED; v0.89: e o Grafite claro (nas Opções)
        // v0.90: e o Palco do Live mode (maquete D5), o único com o destaque branco (alto contraste).
        bool tres = todos.size() == 6 && nomes.size() == 6 && juce::String (todos[0].id) == "grafite" && juce::String (todos[1].id) == "claro"
                    && juce::String (todos[2].id) == "palco";
        for (size_t k = 0; tres && k < nomes.size(); ++k)
            tres = juce::String (todos[k].id) == nomes[k].id
                   && (juce::String (nomes[k].id) == "oled" || lingua::em (lingua::Lingua::en, juce::String::fromUTF8 (nomes[k].nome)) != juce::String::fromUTF8 (nomes[k].nome))
                   && (juce::String (todos[k].id) == "palco" ? juce::Colour (todos[k].ac) == juce::Colours::white
                                                                 : juce::Colour (todos[k].ac).getHue() > 0.53f && juce::Colour (todos[k].ac).getHue() < 0.62f
                                                                   && juce::Colour (todos[k].ac).getSaturation() > 0.5f);   // o destaque é azul (no Palco, branco)
        double pior = 100.0;
        juce::String piorOnde;
        for (const auto& a : todos)
        {
            stage::aplicaAmbiente (a.id);
            using namespace stage::colours;
            const std::pair<juce::Colour, juce::Colour> pares[] {
                { tx, sup }, { tx2, sup }, { mut, sup }, { mut, fundo }, { tx2, fundo }, { tx, fundo2 }, { mut, fundo2 }, { ac2, fundo2 },
                { ac2, sup }, { ac3, acf }, { stage::legivel (onInk, on), on }, { stage::legivel (frente, fundo), fundo },
                { stage::legivel (ac, fundo), fundo }, { tx2, fundo } };
            for (const auto& [texto, fundoAqui] : pares)
                if (const double c = stage::ambiente::contraste (texto, fundoAqui); c < pior)
                {
                    pior = c;
                    piorOnde = juce::String (a.id) + ": " + texto.toDisplayString (false) + " em " + fundoAqui.toDisplayString (false);
                }
        }
        stage::aplicaAmbiente ("grafite");
        std::printf ("      Ambientes: o pior contraste do texto é %.2f (%s)\n", pior, piorOnde.toRawUTF8());

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        bool pintaCada = true;
        stage->setFundo ("liso");   // para ler a cor do fundo sem a madeira por cima
        for (const auto& a : todos)
        {
            stage->setAmbiente (a.id);
            const auto img = editor->createComponentSnapshot (editor->getLocalBounds());
            const auto canto = img.getPixelAt (4, 600), cartao = img.getPixelAt (stage->getPainelPropriedades().getX() + stage->getPainelPropriedades().getWidth() / 2, stage->getPainelPropriedades().getY() + 7);
            pintaCada = pintaCada && canto == juce::Colour (a.bg) && cartao == juce::Colour (a.sup);
        }
        stage->setAmbiente ("noite");   // já não existe: fica o último escolhido (o OLED)
        // Fica gravado: outra janela abre com ele.
        auto editor2 = std::make_unique<BactoneEditor> (p);
        editor2->getStageView()->setLayoutFile (pastaJanela().getChildFile ("Palco.json"));
        const bool gravado = editor2->getStageView()->getLayout().ambiente == "grafite";   // v0.88: abre sempre no Grafite
        // Duas janelas, cada uma com o seu: cada uma pinta-se com o dela, mesmo pintando-se a outra pelo meio.
        editor2->getStageView()->setLayoutFile (pastaJanela().getChildFile ("Palco outro.json"));
        editor2->getStageView()->setAmbiente ("aluminio");
        editor2->getStageView()->setFundo ("liso");
        editor2->setSize (1100, 700);
        const auto imgB = editor2->createComponentSnapshot (editor2->getLocalBounds());
        const auto imgA = editor->createComponentSnapshot (editor->getLocalBounds());
        const bool cadaUm = imgA.getPixelAt (4, 600) == juce::Colour (stage::ambiente::de ("oled").bg)
                            && imgB.getPixelAt (4, 450) == juce::Colour (stage::ambiente::de ("aluminio").bg);
        stage->setAmbiente ("grafite");
        editor2.reset();
        // Com o som a correr: os ambientes não mexem no som (amostra a amostra) nem reservam memória.
        auto corre = [&] (bool mudar)
        {
            BactoneProcessor q;
            q.setPlayConfigDetails (1, 2, sr, bloco);
            liga (q, "od_on", 1.0f);
            liga (q, "delay_on", 1.0f);
            q.prepareToPlay (sr, bloco);
            auto ed = abreEditor (q);
            auto* palco = dynamic_cast<BactoneEditor*> (ed.get())->getStageView();
            juce::AudioBuffer<float> b (2, bloco), tudo (2, bloco * 200);
            juce::MidiBuffer m;
            int reservas = 0;
            for (int k = 0; k < 200; ++k)
            {
                if (mudar && k % 20 == 10)
                {
                    palco->setAmbiente (k % 40 == 10 ? "aluminio" : "noite");
                    palco->refresh ({}, {}, {}, {});
                }
                for (int i = 0; i < bloco; ++i)
                    b.setSample (0, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * (k * bloco + i) / sr));
                b.clear (1, 0, bloco);
               #if TONEDRAW_CONTA_RESERVAS
                reservasFeitas = 0;
                contaReservas = true;
               #endif
                q.processBlock (b, m);
               #if TONEDRAW_CONTA_RESERVAS
                contaReservas = false;
                reservas += reservasFeitas;
               #endif
                for (int ch = 0; ch < 2; ++ch)
                    tudo.copyFrom (ch, k * bloco, b, ch, 0, bloco);
            }
            return std::make_pair (tudo, reservas);
        };
        const auto [semMudar, r0] = corre (false);
        const auto [aMudar, r1] = corre (true);
        float dif = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < semMudar.getNumSamples(); ++i)
                dif = juce::jmax (dif, std::abs (semMudar.getSample (ch, i) - aMudar.getSample (ch, i)));
        std::printf ("      Ambientes: pinta cada um %d, gravado %d, duas janelas %d; com o som a correr diferença %.2g, reservas %d\n",
                     (int) pintaCada, (int) gravado, (int) cadaUm, (double) dif, r0 + r1);
        verifica (tres, "ambientes: Grafite (o de origem, v0.88), Grafite claro (v0.89), Palco (Live mode, v0.90), Carvão, Alumínio e OLED, com o destaque azul e o nome em português e em inglês");
        verifica (pior >= 4.5, "ambientes: o texto tem contraste >= 4,5 em todos os fundos onde aparece");
        verifica (pintaCada && gravado && cadaUm, "ambientes: o Palco pinta-se com as cores do escolhido; outra janela abre no Grafite (v0.88); pedir um tema que saiu não muda nada; duas janelas, cada uma o seu");
        verifica (dif == 0.0f && r0 + r1 == 0, "ambientes: mudar com o som a correr não mexe no som nem reserva memória na thread de áudio");
        stage->setAmbiente ("grafite");
    }

    {
        // A disposição do ecrã novo a 1600 x 940 (a da especificação) e a 1100 x 700 (janela pequena),
        // em português e em inglês: tudo dentro da janela, nada por cima de nada, as pílulas com pelo
        // menos 44 px de toque e o nome inteiro, os botões do amp e das propriedades com pelo menos
        // 44 px e o nome a caber, os botões da barra com o texto inteiro.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        for (const char* id : { "od_on", "delay_on", "synth_on" })   // (o Synth ligado entra na fila em frente: 6 pílulas)
            liga (p, id, 1.0f);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::StringArray problemas;
        // PT com os nomes em inglês (de origem), PT com os nomes em português (a preferência) e EN.
        for (const auto [lingua, nomesPt] : { std::pair { lingua::Lingua::pt, false }, std::pair { lingua::Lingua::pt, true },
                                              std::pair { lingua::Lingua::en, false } })
            for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1100, 700) })
            {
                lingua::fixa (lingua);
                lingua::fixaNomesEmPortugues (nomesPt);
                editor->setSize (tamanho.x, tamanho.y);
                stage->refresh ({}, {}, {}, {});
                stage->resized();
                const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + (lingua == lingua::Lingua::en ? " EN" : nomesPt ? " PT (nomes PT)" : " PT");
                std::vector<std::pair<juce::String, juce::Rectangle<int>>> partes;
                for (auto* c : stage->getChildren())
                    if (c->isVisible() && dynamic_cast<stage::CaboSpeaker*> (c) == nullptr)
                    {
                        auto r = c->getBounds();
                        if (dynamic_cast<stage::PedalPill*> (c) != nullptr)
                            r = r.reduced (4);   // a margem do contorno do pedal aberto
                        partes.push_back ({ c->getName().isNotEmpty() ? c->getName() : juce::String (typeid (*c).name()), r });
                    }
                for (size_t i = 0; i < partes.size(); ++i)
                {
                    if (! stage->getLocalBounds().contains (partes[i].second))
                        problemas.add (onde + ": fora da janela " + partes[i].first);
                    for (size_t j = i + 1; j < partes.size(); ++j)
                        if (partes[i].second.intersects (partes[j].second))
                            problemas.add (onde + ": " + partes[i].first + " por cima de " + partes[j].first);
                }
                for (int fila = 0; fila < 2; ++fila)
                    for (const auto& id : stage->filaNoEcra (fila))
                        if (auto* pill = stage->getPill (id))
                        {
                            const auto r = pill->getBounds().reduced (4);
                            if (r.getWidth() < 44 || r.getHeight() < 44)
                                problemas.add (onde + ": pílula pequena " + id);
                            if (pill->larguraNatural (pill->letraPx) > (float) r.getWidth() - 4.0f)
                                problemas.add (onde + ": nome cortado " + id + " (" + juce::String (pill->larguraNatural (pill->letraPx), 1) + " em " + juce::String (r.getWidth()) + ")");
                        }
                std::vector<stage::AmpKnob*> botoes { stage->getAmpCombo()->gateKnob.get() };
                for (auto& k : stage->getAmpCombo()->knobs)
                    botoes.push_back (k.get());
                for (const char* id : { "DELAY", "OVERDRIVE", "PARAM EQ", "ARPEJO", "AUTO-WAH" })
                {
                    stage->abrePropriedades (id);
                    for (auto* k : stage->getPainelPropriedades().getKnobs())
                        botoes.push_back (k);
                    for (auto* k : botoes)
                    {
                        if (! k->isVisible())
                            continue;   // (v0.85) a outra página do arpejador
                        if (k->diametro() < 44.0f)
                            problemas.add (onde + ": botão pequeno " + k->getName());
                        if (! k->nomeCabe())
                            problemas.add (onde + ": nome do botão não cabe " + k->getName());
                    }
                    botoes.resize (6);
                }
                stage->abrePropriedades ("DELAY");
            }
        lingua::fixa (lingua::Lingua::pt);
        lingua::fixaNomesEmPortugues (false);
        for (const auto& pr : problemas)
            std::printf ("      %s\n", pr.toRawUTF8());
        verifica (problemas.isEmpty(), "ecrã novo: a 1600 x 940 e a 1100 x 700, em PT e EN, nada sai da janela nem fica por cima de outra coisa, pílulas e botões com 44 px e o texto inteiro");
    }

    // --- v0.38: o amp e a coluna «Ler ao longe» ---
    {
        // De origem «ao longe» (também nos Palco.json de antes, sem a preferência, e com um valor
        // que não existe); muda-se no menu Estilo, grava no Palco.json e não mexe no som.
        using disposicao::Disposicao;
        const auto f = pastaTeste.getChildFile ("Palco vista.json");
        f.replaceWithText ("{\"versao\":4,\"ambiente\":\"creme\",\"potAmp\":\"arco\"}");
        const auto antiga = Disposicao::le (f);
        f.replaceWithText ("{\"versao\":4,\"vistaAmp\":\"nao existe\"}");
        const auto estranha = Disposicao::le (f);
        Disposicao d;
        d.vistaAmp = "classico";
        d.grava (f);
        const bool origem = Disposicao().vistaAmp == "longe" && antiga.vistaAmp == "longe" && antiga.ambiente == "grafite"
                            && estranha.vistaAmp == "longe" && Disposicao::le (f).vistaAmp == "longe";   // v0.69: sempre ao longe

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        editor->setSize (1600, 940);
        auto* combo = stage->getAmpCombo();
        auto& cab = stage->getCabCard();
        auto caboVisivel = [&]
        {
            for (auto* c : stage->getChildren())
                if (dynamic_cast<stage::CaboSpeaker*> (c) != nullptr)
                    return c->isVisible();
            return false;
        };
        // (v0.88) Com a cara do Grafite os botões do amp têm sempre o nome e o valor por baixo: não ficam «ao longe».
        const bool deOrigem = stage->ampAoLonge() && combo->isLonge() && cab.isLonge() && combo->modelChip.longe
                              && (combo->knobs[0]->longe || combo->knobs[0]->aoFundo) && ! caboVisivel();
        // v0.69: o menu Layout já não tem o ambiente, os potenciómetros, «Amp e coluna», o afinador em
        // ecrã inteiro nem o MIDI para fora; e um Palco.json com o clássico abre na mesma «ao longe».
        juce::StringArray textos;
        std::function<void (const juce::PopupMenu&)> junta = [&] (const juce::PopupMenu& m)
        {
            for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
            {
                textos.add (it.getItem().text);
                if (it.getItem().subMenu != nullptr)
                    junta (*it.getItem().subMenu);
            }
        };
        junta (stage->styleMenu().menu);
        bool semEscolhas = true;
        for (const char* t : { "AMBIENTE", "Potenciómetros do amp", "Potenciómetros dos pedais", "Amp e coluna", "Ler ao longe",
                               "Arco e ponteiro", "Afinador em ecrã inteiro", "MIDI para fora…" })
            semEscolhas = semEscolhas && ! (textos.contains (juce::String::fromUTF8 (t)) || textos.contains (lingua::T (juce::String::fromUTF8 (t))));
        {
            Disposicao d;
            d.vistaAmp = "classico";
            d.potAmp = "metal";
            d.ambiente = "noite";
            d.grava (pastaJanela().getChildFile ("Palco.json"));
        }
        stage->setLayoutFile (pastaJanela().getChildFile ("Palco.json"));
        const bool fixo = stage->ampAoLonge() && combo->isLonge() && stage->getLayout().ambiente == "grafite"
                          && stage->getLayout().potAmp == "aparelho" && stage->getLayout().potPedais == "aparelho"
                          && stage::estiloPotAmp == stage::estiloAparelho && stage::estiloPotPedais == stage::estiloAparelho;
        // v0.88: a única escolha de aspeto que o menu tem é o botão rotativo: o de aparelho (o de origem)
        // ou o anel com o número. Vale para o amp e os pedais e fica gravada.
        const bool temBotoes = textos.contains (lingua::T (juce::String::fromUTF8 ("Botão de aparelho")))
                               && textos.contains (lingua::T (juce::String::fromUTF8 ("Anel com número")));
        stage->styleMenu().escolhe (stage::StageView::idDoBotao + 1);
        const auto comAnel = Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
        const bool anel = stage::estiloPotAmp == stage::estiloArco && stage::estiloPotPedais == stage::estiloArco
                          && comAnel.potAmp == "arco" && comAnel.potPedais == "arco";
        stage->styleMenu().escolhe (stage::StageView::idDoBotao);
        const auto deVolta = Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
        const bool aparelho = stage::estiloPotAmp == stage::estiloAparelho && stage::estiloPotPedais == stage::estiloAparelho
                              && deVolta.potAmp == "aparelho" && deVolta.potPedais == "aparelho";
        std::printf ("      Amp ao longe: origem %d, de origem no Palco %d; menu Layout sem as escolhas %d, Palco.json antigo fica fixo %d (%s)\n",
                     (int) origem, (int) deOrigem, (int) semEscolhas, (int) fixo, textos.joinIntoString (" | ").toRawUTF8());
        verifica (origem && deOrigem, "amp ao longe: é o aspeto de origem (também com um Palco.json de antes), sem o cabo SPEAKER OUT");
        verifica (semEscolhas && fixo, "menu Opções: sem «Amp e coluna», afinador nem MIDI; um Palco.json de antes fica no Grafite, com o botão de aparelho e o amp ao longe (v0.88)");
        {
            // v0.89 (escolha do utilizador, 17/12/2026): o esquema de cores nas Opções, escuro (o de origem) ou
            // claro; fica gravado e o claro tem o fundo claro e o texto escuro.
            const auto& lista = disposicao::ambientes();
            int iClaro = -1, iEscuro = -1;
            for (size_t i = 0; i < lista.size(); ++i)
            {
                if (juce::String (lista[i].id) == "claro") iClaro = (int) i;
                if (juce::String (lista[i].id) == "grafite") iEscuro = (int) i;
            }
            const bool temEsquema = textos.contains (lingua::T ("ESQUEMA DE CORES")) && textos.contains (lingua::T ("Claro"))
                                    && textos.contains (lingua::T ("Escuro"));
            stage->styleMenu().escolhe (stage::StageView::idDoAmbiente + iClaro);
            const auto claro = Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
            const bool ficouClaro = claro.ambiente == "claro" && stage::ambienteClaro()
                                    && stage::colours::tx2.getPerceivedBrightness() < 0.3f;
            stage->styleMenu().escolhe (stage::StageView::idDoAmbiente + iEscuro);
            const auto escuro = Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
            const bool voltou = escuro.ambiente == "grafite" && ! stage::ambienteClaro();
            std::printf ("      Esquema de cores: no menu %d, claro gravado %d, de volta ao escuro %d\n", (int) temEsquema, (int) ficouClaro, (int) voltou);
            verifica (temEsquema && ficouClaro && voltou, "esquema de cores (v0.89): Escuro ou Claro nas Opções, fica gravado no Palco.json");
        }
        verifica (temBotoes && anel && aparelho, "menu Opções (v0.88): o botão rotativo escolhe-se (o de aparelho ou o anel com o número), para o amp e os pedais, e fica gravado");

        // Nada cortado nem fora do sítio: nos tamanhos das capturas (e no mais pequeno da janela),
        // em PT e EN, nos três ambientes, com cada canal a tocar, com e sem IR.
        juce::StringArray problemas;
        float menorCanal = 1000.0f, menorBotao = 1000.0f;
        const auto ir = pastaTeste.getChildFile ("Longe").getChildFile ("Greenback 2x12.wav");
        {
            ir.getParentDirectory().createDirectory();
            ir.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (ir.createOutputStream().release(), 48000.0, 1, 24, {}, 0));
            juce::AudioBuffer<float> b (1, 64);
            b.clear();
            b.setSample (0, 0, 0.5f);
            if (w != nullptr)
                w->writeFromAudioSampleBuffer (b, 0, 64);
        }
        for (const bool comIr : { false, true })
        {
            for (int c = 0; c < 3; ++c)
                if (comIr)
                    p.loadImpulseResponse (c, ir);
                else
                    p.clearImpulseResponse (c);
            for (const auto lingua : { lingua::Lingua::pt, lingua::Lingua::en })
                for (const auto& amb : stage::ambiente::todos())
                    for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1400, 820), juce::Point<int> (1280, 720),
                                                juce::Point<int> (1100, 700), juce::Point<int> (1000, 660) })
                        for (int canal = 0; canal < 3; ++canal)
                        {
                            lingua::fixa (lingua);
                            stage->setAmbiente (amb.id);
                            liga (p, "amp", (float) canal);
                            editor->setSize (tamanho.x, tamanho.y);
                            stage->refresh ({}, {}, {}, {});
                            stage->resized();
                            const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + " " + (lingua == lingua::Lingua::en ? "EN" : "PT")
                                              + " " + amb.id + " canal " + juce::String (canal) + (comIr ? " com IR" : " sem IR") + ": ";
                            for (const auto& falta : combo->cortados())
                                problemas.addIfNotAlreadyThere (onde + falta);
                            // (v0.53: o cartão da coluna saiu; o amp fica com a largura toda)
                            if (! stage->getLocalBounds().contains (combo->getBounds()) || cab.isVisible()
                                || combo->getWidth() < stage->getWidth() - 2 * combo->getX() - 2)
                                problemas.add (onde + "o amp fora da janela, sem a largura toda, ou o cartão da coluna à vista");
                            if (combo->getChannel() != canal)
                                problemas.add (onde + "o canal não seguiu");
                            menorCanal = juce::jmin (menorCanal, combo->letraDoCanal());
                            menorBotao = juce::jmin (menorBotao, combo->knobs[0]->diametro());
                            if (! comIr && cab.formatoGrande() != juce::String::fromUTF8 ("—"))
                                problemas.add (onde + "sem IR devia dizer —");
                            if (comIr && cab.formatoGrande() != juce::String::fromUTF8 ("2×12"))
                                problemas.add (onde + "a IR 2x12 devia dizer 2×12, diz " + cab.formatoGrande());
                        }
        }
        // As caras do amp (v0.53; desde a v0.60 são do canal com um modelo NAM): em cada canal a sua, nada
        // cortado, nos dois aspetos, em PT e EN, com e sem o Live mode; sem modelo volta o cartão de sempre.
        {
            juce::StringArray falhas;
            const auto modeloCara = criaModeloNam (pastaTeste.getChildFile ("Caras").getChildFile ("Brit.nam"), "Brit", "amp");
            for (int c = 0; c < 3; ++c)
            {
                juce::String erro;
                p.loadNamModel (c, modeloCara, erro);
            }
            for (const auto* vista : { "longe", "classico" })
                for (const bool concerto : { false, true })
                    for (const auto lingua : { lingua::Lingua::pt, lingua::Lingua::en })
                        for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1400, 820), juce::Point<int> (1280, 720),
                                                    juce::Point<int> (1100, 700), juce::Point<int> (1000, 660) })
                            for (int canal = 0; canal < 3; ++canal)
                            {
                                lingua::fixa (lingua);
                                stage->setVistaAmp (vista);
                                stage->setConcertMode (concerto);
                                liga (p, "amp", (float) canal);
                                editor->setSize (tamanho.x, tamanho.y);
                                stage->refresh ({}, {}, {}, {});
                                stage->resized();
                                const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + " " + vista + (concerto ? " live" : "")
                                                  + (lingua == lingua::Lingua::en ? " EN" : " PT") + " canal " + juce::String (canal) + ": ";
                                if (combo->getCara() != canal)
                                    falhas.add (onde + "sem a cara do canal");
                                for (const auto& falta : combo->cortados())
                                    falhas.addIfNotAlreadyThere (onde + falta);
                                if (combo->modelChip.getBounds().toFloat() != combo->nomeDoCanalArea().toNearestInt().toFloat())
                                    falhas.add (onde + "o visor fora do sítio");
                            }
            stage->setConcertMode (false);
            stage->setVistaAmp ("longe");
            if (combo->modelChip.caraSub != juce::String ("Brit"))
                falhas.add ("o visor da cabeça devia dizer o nome do modelo (" + combo->modelChip.caraSub + ")");
            for (int c = 0; c < 3; ++c)
                p.clearNamModel (c);
            stage->refresh ({}, {}, {}, {});
            // (v0.82, pedido do utilizador) Sem modelo fica a cara C1, com o visor a dizê-lo.
            if (combo->getCara() < 0)
                falhas.add ("sem modelo devia ficar a cara C1");
            for (int i = 0; i < juce::jmin (12, falhas.size()); ++i)
                std::printf ("      %s\n", falhas[i].toRawUTF8());
            verifica (falhas.isEmpty(), "amp (v0.53): com um modelo NAM o canal tem a sua cabeça (Clean, Crunch, Lead), nada cortado em nenhum tamanho; sem modelo fica a cara C1");
        }
        // O painel da coluna (v0.53) no clássico e no Live mode: os botões dentro do painel e os da
        // faixa dentro da faixa, um sem tocar no outro, com e sem IR no canal.
        stage->setVistaAmp ("classico");
        stage->abreColuna (true);
        for (const bool comIrNoCanal : { false, true })
            for (const bool concerto : { false, true })
                for (const auto lingua : { lingua::Lingua::pt, lingua::Lingua::en })
                    for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1400, 820), juce::Point<int> (1280, 720),
                                                juce::Point<int> (1100, 700), juce::Point<int> (1000, 660) })
                    {
                        lingua::fixa (lingua);
                        if (comIrNoCanal)
                            p.loadImpulseResponse (1, ir);
                        else
                            p.clearImpulseResponse (1);
                        liga (p, "amp", 1.0f);
                        stage->setConcertMode (concerto);
                        editor->setSize (tamanho.x, tamanho.y);
                        stage->refresh ({}, {}, {}, {});
                        stage->resized();
                        stage->refresh ({}, {}, {}, {});
                        const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + (concerto ? " Live" : "") + (comIrNoCanal ? " IR" : " sem IR")
                                          + (lingua == lingua::Lingua::en ? " EN" : " PT") + " painel da coluna: ";
                        auto& pc = stage->getPainelColuna();
                        auto& fx = stage->getFaixaColuna();
                        // (v0.83, a proposta A: a caixa à direita das filas, sempre à vista; a gaveta fica com o pedal)
                        if (! pc.isVisible() || fx.isVisible() || stage->getPedalDesenhado().isVisible() || ! stage->getPainelPropriedades().isVisible()
                            || ! stage->getLocalBounds().contains (pc.getBounds()) || pc.getBounds().intersects (stage->getPainelPropriedades().getBounds()))
                            problemas.add (onde + "a caixa não está à vista à direita das filas");
                        for (int fila = 0; fila < 2; ++fila)
                            for (const auto& id : stage->filaNoEcra (fila))
                                if (auto* pl = stage->getPill (id); pl != nullptr && pl->isVisible() && pl->getBounds().reduced (4).intersects (pc.getBounds()))
                                    problemas.add (onde + "a caixa por cima do pedal " + id);
                        if (! pc.getLocalBounds().contains (pc.getLigar().getBounds()) || ! pc.getLigar().soToque)
                            problemas.add (onde + "o LED da coluna fora da caixa");
                        std::vector<juce::Component*> dentro { &pc.getSeparadas() };
                        for (int i = 0; i < 3; ++i)
                            if (pc.getAcao (i).isVisible())
                                dentro.push_back (&pc.getAcao (i));
                        for (size_t i = 0; i < dentro.size(); ++i)
                        {
                            const auto b = dentro[i]->getBounds();
                            if (b.isEmpty() || ! pc.getLocalBounds().contains (b) || dentro[i]->getWidth() < dynamic_cast<stage::PilulaTexto*> (dentro[i])->larguraPara() * 3 / 4)
                                problemas.add (onde + "o botão " + dynamic_cast<stage::PilulaTexto*> (dentro[i])->texto + " cortado ou fora");
                            for (size_t j = i + 1; j < dentro.size(); ++j)
                                if (b.intersects (dentro[j]->getBounds()))
                                    problemas.add (onde + "dois botões um por cima do outro");
                        }
                        for (int c = 0; c < 3; ++c)
                            if (! pc.getLocalBounds().toFloat().contains (pc.getCanalArea (c)))
                                problemas.add (onde + "um canal fora do painel");
                        if (pc.getCanal (1).fonte != (comIrNoCanal ? stage::PainelColuna::fonteIr : stage::PainelColuna::fonteNenhuma)
                            || ! pc.getAcao (0).isVisible() || ! pc.getAcao (1).isVisible() || ! pc.getSeparadas().isVisible())
                            problemas.add (onde + "o cartão do canal não segue a IR, ou faltam Escolher IR, Importar IR e Por canal");
                    }
        p.clearImpulseResponse (1);
        stage->setConcertMode (false);
        stage->abreColuna (false);
        stage->setVistaAmp ("longe");
        lingua::fixa (lingua::Lingua::pt);
        stage->setAmbiente ("grafite");
        liga (p, "amp", 1.0f);
        for (const auto& pr : problemas)
            std::printf ("      %s\n", pr.toRawUTF8());
        std::printf ("      Amp ao longe: a letra do canal no mínimo %.1f px, o botão do amp no mínimo %.1f px (%d problemas)\n",
                     (double) menorCanal, (double) menorBotao, problemas.size());
        verifica (problemas.isEmpty() && menorBotao >= 44.0f,
                  "amp ao longe: de 1000 x 660 a 1600 x 940, em PT e EN e nos três ambientes, com e sem IR, nada cortado nem fora do sítio");

        // Os toques: o painel da coluna (v0.53, no botão «Coluna» do rodapé): o LIGADO liga e desliga a
        // cabine, «Sem IR» tira a IR do canal, «Escolher IR» abre a lista das IR, e o painel
        // fica aberto; o AJUSTAR do amp abre o painel do canal e os canais pequenos trocam.
        editor->setSize (1600, 940);
        stage->refresh ({}, {}, {}, {});
        auto noEditor = [&] (juce::Component& c, juce::Point<float> pt) { return stage->getLocalPoint (&c, pt).roundToInt(); };
        auto toquesDaColuna = [&] (const char* vista)
        {
            // (v0.83) A caixa está sempre à vista e a gaveta fica com o pedal aberto.
            stage->setVistaAmp (vista);
            stage->abrePropriedades ("DELAY");
            stage->refresh ({}, {}, {}, {});
            auto& cab = stage->getPainelColuna();
            const bool abriu = cab.isVisible() && cab.caixa && stage->getPainelPropriedades().isVisible();
            const int canalAgora = (int) p.params.getRawParameterValue ("amp")->load();
            p.loadImpulseResponse (canalAgora, ir);
            stage->refresh ({}, {}, {}, {});
            const float antes = p.params.getRawParameterValue ("cab")->load();
            clica (*stage, noEditor (cab.getLigar(), cab.getLigar().getLocalBounds().getCentre().toFloat()));
            stage->refresh ({}, {}, {}, {});
            const bool desliga = (p.params.getRawParameterValue ("cab")->load() > 0.5f) != (antes > 0.5f) && cab.getLigar().ligada == (antes < 0.5f);
            clica (*stage, noEditor (cab.getLigar(), cab.getLigar().getLocalBounds().getCentre().toFloat()));
            stage->refresh ({}, {}, {}, {});
            const bool volta = (p.params.getRawParameterValue ("cab")->load() > 0.5f) == (antes > 0.5f);
            cab.onSemIr();   // (na caixa o Sem IR está na lista das IR)
            stage->refresh ({}, {}, {}, {});
            const bool semIr = p.getImpulseResponseFile (canalAgora) == juce::File();
            clica (*stage, noEditor (cab.getAcao (0), cab.getAcao (0).getLocalBounds().getCentre().toFloat()));
            const bool lista = stage->getIrPanel() != nullptr;
            stage->closePanel();
            stage->refresh ({}, {}, {}, {});
            const bool fica = cab.isVisible() && cab.getAcao (0).isVisible() && cab.getAcao (1).isVisible() && stage->getPropriedades() == "DELAY";
            std::printf ("      Coluna (%s): à vista %d, LIGADO %d/%d, Sem IR %d, Escolher IR %d, fica %d\n", vista, (int) abriu, (int) desliga, (int) volta,
                         (int) semIr, (int) lista, (int) fica);
            return abriu && desliga && volta && semIr && lista && fica;
        };
        // v0.83 (a proposta A): a Coluna é uma caixa à direita das duas filas, sem tocar nos pedais nem no
        // rodapé, em todos os tamanhos e nas duas línguas; o LED diz se a coluna está ligada. O Looper saiu
        // das filas (botão no rodapé).
        {
            juce::StringArray falhas;
            auto& pc = stage->getPainelColuna();
            for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
                for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1400, 820), juce::Point<int> (1280, 720),
                                            juce::Point<int> (1100, 700), juce::Point<int> (1000, 660) })
                {
                    lingua::fixa (l);
                    editor->setSize (tamanho.x, tamanho.y);
                    stage->refresh ({}, {}, {}, {});
                    stage->resized();
                    const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + " " + lingua::codigo (l) + ": ";
                    const auto b = pc.getBounds();
                    if (! pc.isVisible() || b.getWidth() < 250 || ! stage->getLocalBounds().contains (b))
                        falhas.add (onde + "a caixa da Coluna não está à vista");
                    if (stage->getColunaPill()->isVisible() || stage->getLooperPill()->isVisible())
                        falhas.add (onde + "a Coluna ou o Looper ainda nas filas");
                    for (int fila = 0; fila < 2; ++fila)
                        for (const auto& id : stage->filaNoEcra (fila))
                            if (auto* outra = stage->getPill (id); outra != nullptr && outra->getRight() > b.getX())
                                falhas.add (onde + "o pedal " + id + " não acaba antes da caixa");
                    const auto rl = stage->getRodapeLooper().getBounds();
                    if (! stage->getRodapeLooper().isVisible() || rl.getWidth() < 170 || rl.intersects (stage->getConcertButton().getBounds())
                        || rl.getRight() > stage->getConcertButton().getX() || rl.intersects (stage->getInputArea()) || rl.intersects (stage->getCpuArea()))
                        falhas.add (onde + "o botão do Looper no rodapé fora do sítio");
                }
            lingua::fixa (lingua::Lingua::pt);
            editor->setSize (1600, 940);
            liga (p, "cab", 1.0f);
            stage->refresh ({}, {}, {}, {});
            const bool acesa = pc.getLigar().ligada;
            liga (p, "cab", 0.0f);
            stage->refresh ({}, {}, {}, {});
            const bool apagada = ! pc.getLigar().ligada;
            liga (p, "cab", 1.0f);
            stage->refresh ({}, {}, {}, {});
            for (int i = 0; i < juce::jmin (10, falhas.size()); ++i)
                std::printf ("      %s\n", falhas[i].toRawUTF8());
            verifica (falhas.isEmpty() && apagada && acesa,
                      "coluna (v0.83): uma caixa à direita das filas, sem tocar nos pedais, com o LED; o Looper num botão do rodapé");
        }
        const bool colunaLonge = toquesDaColuna ("longe");
        const bool colunaClassico = toquesDaColuna ("classico");
        stage->setVistaAmp ("longe");
        stage->refresh ({}, {}, {}, {});
        const bool painelDoCanal = combo->ajustarArea().isEmpty();   // v0.81: o amp já não tem o AJUSTAR
        const int outro = combo->getChannel() == 0 ? 1 : 0;
        clica (*stage, noEditor (*combo, combo->channelArea (outro).getCentre()));
        const bool canalTroca = (int) p.params.getRawParameterValue ("amp")->load() == outro;
        std::printf ("      Amp ao longe: sem AJUSTAR no amp %d, canal %d\n", (int) painelDoCanal, (int) canalTroca);
        verifica (colunaLonge && colunaClassico && painelDoCanal && canalTroca,
                  "amp e coluna: a caixa da coluna (LIGADO, Sem IR, Escolher IR) fica à vista com o pedal aberto, o amp sem AJUSTAR, e os canais trocam");

        // O painel da coluna (v0.53): escolher outro canal não muda o que toca; Sem IR mexe nesse canal;
        // «Copiar para» passa a coluna; «A mesma coluna» iguala os três e o que mudar num passa aos outros.
        {
            auto& pc = stage->getPainelColuna();
            auto& fx = stage->getFaixaColuna();
            const auto ir2 = pastaTeste.getChildFile ("Longe").getChildFile ("Outra 4x12.wav");
            ir.copyFileTo (ir2);
            liga (p, "amp", 0.0f);
            for (int c = 0; c < 3; ++c)
                p.clearImpulseResponse (c);
            p.loadImpulseResponse (2, ir);
            stage->abreColuna (true);
            stage->refresh ({}, {}, {}, {});
            clica (*stage, noEditor (pc, pc.getCanalArea (2).getCentre()));
            stage->refresh ({}, {}, {}, {});
            const bool escolhe = stage->canalDaColuna() == 2 && (int) p.params.getRawParameterValue ("amp")->load() == 0
                                 && pc.getCanal (2).fonte == stage::PainelColuna::fonteIr && pc.getCanal (0).fonte == stage::PainelColuna::fonteNenhuma;
            juce::ignoreUnused (fx);   // (v0.72: o «Copiar para» saiu com a faixa; fica «A mesma coluna»)
            const bool copia = true;
            // (v0.83) Na caixa, «Por canal» (as colunas separadas) liga e desliga.
            clica (*stage, noEditor (pc.getSeparadas(), pc.getSeparadas().getLocalBounds().getCentre().toFloat()));
            stage->refresh ({}, {}, {}, {});
            const bool iguala = p.getImpulseResponseFile (0) == ir && p.getImpulseResponseFile (1) == ir && pc.getMesma().escolhida
                                && ! pc.getSeparadas().escolhida;
            p.loadImpulseResponse (1, ir2);   // mudar um canal noutro sítio passa aos outros
            stage->refresh ({}, {}, {}, {});
            const bool segue = p.getImpulseResponseFile (0) == ir2 && p.getImpulseResponseFile (2) == ir2;
            pc.onSemIr();   // Sem IR: nos três
            stage->refresh ({}, {}, {}, {});
            const bool semTodas = p.getImpulseResponseFile (0) == juce::File() && p.getImpulseResponseFile (1) == juce::File()
                                  && p.getImpulseResponseFile (2) == juce::File();
            const bool fica = pc.getMesma().escolhida;
            clica (*stage, noEditor (pc.getSeparadas(), pc.getSeparadas().getLocalBounds().getCentre().toFloat()));   // Colunas separadas
            p.loadImpulseResponse (2, ir);   // já soltos: só no LEAD
            stage->refresh ({}, {}, {}, {});
            const bool solta = fica && ! pc.getMesma().escolhida && pc.getSeparadas().escolhida && p.getImpulseResponseFile (2) == ir && p.getImpulseResponseFile (0) == juce::File()
                               && p.getImpulseResponseFile (1) == juce::File();
            std::printf ("      Painel da coluna: escolhe %d, copia %d, a mesma %d/%d/%d, solta %d\n", (int) escolhe, (int) copia, (int) iguala, (int) segue,
                         (int) semTodas, (int) solta);
            verifica (escolhe && copia && iguala && segue && semTodas && solta,
                      "coluna (v0.53): escolher o canal na caixa não muda o que toca; «Por canal» desligado põe a mesma coluna nos três canais");
            for (int c = 0; c < 3; ++c)
                p.clearImpulseResponse (c);
            stage->abreColuna (false);
        }

        // ‹ › à volta do nome da IR (v0.56): passam à anterior e à seguinte da biblioteca, dão a volta nas
        // pontas, e por baixo diz onde está («2 de 3»).
        {
            auto& pc = stage->getPainelColuna();
            const auto bib = pastaTeste.getChildFile ("IR setas");
            bib.deleteRecursively();
            bib.createDirectory();
            for (const auto* nome : { "A 1x12", "B 2x12", "C 4x12" })
                ir.copyFileTo (bib.getChildFile (juce::String (nome) + ".wav"));
            stage->setLibraryFolders (pastaJanela().getChildFile ("NAM"), bib);
            liga (p, "amp", 0.0f);
            p.clearImpulseResponse (0);
            stage->abreColuna (true);
            stage->refresh ({}, {}, {}, {});
            auto toca = [&] (int dir)
            {
                clica (*stage, noEditor (pc.getPassoIr (dir), pc.getPassoIr (dir).getLocalBounds().getCentre().toFloat()));
                stage->refresh ({}, {}, {}, {});
                return p.getImpulseResponseFile (0).getFileNameWithoutExtension();
            };
            const auto n1 = toca (1), n2 = toca (1);
            const auto pos = pc.getCanal (0).posicao;
            const auto n3 = toca (1), n4 = toca (1), n5 = toca (-1);
            std::printf ("      Setas da IR: %s, %s (%s), %s, %s, %s\n", n1.toRawUTF8(), n2.toRawUTF8(), pos.toRawUTF8(), n3.toRawUTF8(), n4.toRawUTF8(), n5.toRawUTF8());
            verifica (pc.getPassoIr (1).isVisible() && n1 == "A 1x12" && n2 == "B 2x12" && pos == "2 de 3" && n3 == "C 4x12" && n4 == "A 1x12" && n5 == "C 4x12",
                      "coluna (v0.56): ‹ › passam à IR anterior e à seguinte da biblioteca e dão a volta");
            // v0.59: os ‹ › são pisadores (não se pintam como pílulas).
            verifica (pc.getPassoIr (-1).soToque && pc.getPassoIr (1).soToque, "coluna (v0.59): os ‹ › do painel são pisadores");
            p.clearImpulseResponse (0);
            stage->abreColuna (false);
            stage->setLibraryFolders (pastaJanela().getChildFile ("NAM"), pastaJanela().getChildFile ("IR"));
        }

        // A lista das IR em ecrã inteiro (v0.60, como a dos modelos NAM): as pastas da biblioteca à esquerda,
        // a procura filtra, um toque numa linha põe essa IR no canal e a lista fica aberta, as favoritas têm
        // a sua pasta, SEM IR tira a IR do canal e escolher com «fechar» fecha a lista.
        {
            const auto bib = pastaTeste.getChildFile ("IR lista");
            bib.deleteRecursively();
            for (const auto* nome : { "Brit/A 4x12 57", "Brit/B 4x12 121", "Combo/C 1x12" })
            {
                const auto f = bib.getChildFile (juce::String (nome) + ".wav");
                f.getParentDirectory().createDirectory();
                ir.copyFileTo (f);
            }
            stage->setLibraryFolders (pastaJanela().getChildFile ("NAM"), bib);
            liga (p, "amp", 1.0f);
            for (int c = 0; c < 3; ++c)
                p.clearImpulseResponse (c);
            stage->refresh ({}, {}, {}, {});
            stage->openIrPanel (1);
            juce::StringArray falhas;
            if (auto* lista = stage->getIrPanel())
            {
                const auto pastas = lista->folderNames();
                if (lista->getCanal() != 1 || lista->numRows() != 3 || pastas.size() != 5 || pastas[3] != "Brit" || pastas[4] != "Combo")
                    falhas.add ("devia mostrar as 3 IR e as pastas Brit e Combo (" + pastas.joinIntoString (", ") + "; " + juce::String (lista->numRows()) + " linhas)");
                if (! lista->botaoFonte (1).aceso || lista->botaoFonte (0).aceso || lista->rowAtual() != -1)
                    falhas.add ("sem IR no canal devia estar aceso o SEM IR e nenhuma linha");
                lista->setSearch ("121");
                if (lista->numRows() != 1 || ! lista->rowName (0).contains ("B 4x12 121"))
                    falhas.add ("a procura por 121 devia deixar só a B 4x12 121");
                lista->setSearch ({});
                lista->selectFolder (4);
                if (lista->numRows() != 1 || ! lista->rowName (0).contains ("C 1x12"))
                    falhas.add ("a pasta Combo devia ter só a C 1x12");
                lista->selectFolder (0);
                const auto primeira = lista->rowFile (0);
                lista->chooseRow (0, false);
                stage->refresh ({}, {}, {}, {});
                if (p.getImpulseResponseFile (1) != primeira || stage->getIrPanel() != lista || lista->rowAtual() != 0
                    || ! lista->botaoFonte (0).aceso || lista->botaoFonte (1).aceso || p.params.getRawParameterValue ("cab")->load() < 0.5f)
                    falhas.add ("um toque numa linha devia pôr essa IR no canal, acender IR e deixar a lista aberta");
                lista->toggleFavourite (1);
                lista->selectFolder (1);
                if (lista->numRows() != 1 || lista->rowFile (0) != bib.getChildFile ("Brit").getChildFile ("B 4x12 121.wav") || ! lista->isFavourite (lista->rowFile (0)))
                    falhas.add ("a favorita devia aparecer na pasta das favoritas");
                lista->selectFolder (0);
                clica (*stage, stage->getLocalPoint (&lista->botaoFonte (1), lista->botaoFonte (1).getLocalBounds().getCentre()));   // SEM IR
                stage->refresh ({}, {}, {}, {});
                if (p.getImpulseResponseFile (1) != juce::File() || stage->getIrPanel() != lista || ! lista->botaoFonte (1).aceso)
                    falhas.add ("o SEM IR devia tirar a IR do canal e deixar a lista aberta");
                int fechos = 0;   // (o Palco fecha a lista na volta seguinte das mensagens: aqui conta-se o pedido)
                lista->onClose = [&fechos] { ++fechos; };
                lista->chooseRow (2, true);
                if (fechos != 1 || p.getImpulseResponseFile (1) != bib.getChildFile ("Combo").getChildFile ("C 1x12.wav"))
                    falhas.add ("escolher e fechar devia pôr a IR no canal e fechar a lista");
            }
            else
                falhas.add ("a lista não abriu");
            stage->closePanel();
            // De volta à lista: a linha do que toca está marcada e a favorita continua lá (ficou gravada).
            stage->openIrPanel (1);
            if (auto* lista = stage->getIrPanel())
            {
                if (lista->rowAtual() != 2 || ! lista->isFavourite (bib.getChildFile ("Brit").getChildFile ("B 4x12 121.wav")))
                    falhas.add ("ao reabrir devia marcar a IR que toca e lembrar a favorita");
            }
            stage->closePanel();
            for (const auto& f : falhas)
                std::printf ("      Lista das IR: %s\n", f.toRawUTF8());
            verifica (falhas.isEmpty(), "coluna (v0.60): a lista das IR em ecrã inteiro mostra as pastas, procura, põe a IR num toque, lembra as favoritas e tem o SEM IR");
            p.clearImpulseResponse (1);
            stage->setLibraryFolders (pastaJanela().getChildFile ("NAM"), pastaJanela().getChildFile ("IR"));
        }

        // Os mini pedais das filas (v0.53, a proposta B): cada um dentro do seu lugar, mais estreito do
        // que ele (ficam mais separados), com a cor do pedal.
        {
            editor->setSize (1400, 820);
            stage->refresh ({}, {}, {}, {});
            bool bem = true;
            for (const auto& id : stage->filaNoEcra (0))
                if (auto* pill = stage->getPill (id))
                {
                    const auto c = pill->caixa();
                    bem = bem && pill->getLocalBounds().toFloat().contains (c) && c.getWidth() <= (float) pill->getWidth() - 12.0f && c.getHeight() > 90.0f;
                    if (! bem)
                        std::printf ("      Mini pedal %s: caixa %.0f x %.0f no lugar %d x %d\n", id.toRawUTF8(), (double) c.getWidth(), (double) c.getHeight(), pill->getWidth(), pill->getHeight());
                }
            bem = bem && stage::PedalPill::corDe ("OVERDRIVE") != stage::PedalPill::corDe ("DELAY");
            verifica (bem, "pedais (v0.53): os mini pedais de frente cabem no lugar, mais estreitos do que ele, cada um com a sua cor");
        }
    }

    // --- v0.37 (fase 3 do ecrã novo): o Looper com botões grandes, a coluna pela IR, os estilos de potenciómetro ---
    {
        // O painel do Looper a 1600 x 940 e a 1100 x 700, em PT e EN: os quatro botões grandes (pelo
        // menos 44 px, e bem maiores a 1600), o nível e as duas pílulas, tudo dentro do painel e
        // nada por cima de nada; as pílulas com o texto inteiro.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::StringArray problemas;
        int menorGrande = 10000;
        // PT com os nomes em inglês (de origem), PT com os nomes em português (a preferência) e EN.
        for (const auto [lingua, nomesPt] : { std::pair { lingua::Lingua::pt, false }, std::pair { lingua::Lingua::pt, true },
                                              std::pair { lingua::Lingua::en, false } })
            for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1100, 700) })
            {
                lingua::fixa (lingua);
                lingua::fixaNomesEmPortugues (nomesPt);
                editor->setSize (tamanho.x, tamanho.y);
                stage->abrePropriedades ("LOOPER");
                stage->refresh ({}, {}, {}, {});
                auto& painel = stage->getPainelPropriedades();
                painel.resized();
                const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + (lingua == lingua::Lingua::en ? " EN" : nomesPt ? " PT (nomes PT)" : " PT");
                if (painel.getNumBotoesLooper() != 4)
                    problemas.add (onde + ": o Looper não tem os quatro botões");
                std::vector<std::pair<juce::String, juce::Rectangle<int>>> partes;
                for (auto* c : painel.getChildren())
                    if (c->isVisible())
                        partes.push_back ({ typeid (*c).name(), c->getBounds() });
                partes.push_back ({ "Todos os ajustes", painel.getTodosArea() });
                for (size_t i = 0; i < partes.size(); ++i)
                {
                    if (! painel.getLocalBounds().contains (partes[i].second))
                        problemas.add (onde + ": fora do painel " + partes[i].first);
                    for (size_t j = i + 1; j < partes.size(); ++j)
                        if (partes[i].second.intersects (partes[j].second))
                            problemas.add (onde + ": " + partes[i].first + " por cima de " + partes[j].first);
                }
                for (int i = 0; i < painel.getNumBotoesLooper(); ++i)
                {
                    const auto r = painel.getBotaoLooper (i)->getBounds();
                    menorGrande = juce::jmin (menorGrande, r.getWidth(), r.getHeight());
                    if (r.getWidth() < 44 || r.getHeight() < 44)
                        problemas.add (onde + ": botão do Looper pequeno " + juce::String (i));
                    if (r.getX() < 300)
                        problemas.add (onde + ": botão do Looper do lado do estado " + juce::String (i));
                }
                for (int i = 0; i < painel.getNumAcoes(); ++i)
                {
                    auto* b = painel.getAcao (i);
                    if (b->getHeight() < 24 || b->larguraPara() > b->getWidth() + 2)
                        problemas.add (onde + ": pílula do Looper pequena ou cortada " + b->texto);
                }
                if (painel.getKnobIds() != juce::StringArray ("loop_level"))
                    problemas.add (onde + ": o Looper devia ter só o nível");
                else if (painel.getKnobs()[0]->diametro() < 24.0f || ! painel.getKnobs()[0]->nomeCabe())
                    problemas.add (onde + ": o nível do Looper pequeno ou com o nome cortado");
            }
        lingua::fixa (lingua::Lingua::pt);
        lingua::fixaNomesEmPortugues (false);
        editor->setSize (1600, 940);
        stage->abrePropriedades ("LOOPER");
        int aGrande = 10000;
        for (int i = 0; i < stage->getPainelPropriedades().getNumBotoesLooper(); ++i)
            aGrande = juce::jmin (aGrande, stage->getPainelPropriedades().getBotaoLooper (i)->getWidth(),
                                  stage->getPainelPropriedades().getBotaoLooper (i)->getHeight());
        for (const auto& pr : problemas)
            std::printf ("      %s\n", pr.toRawUTF8());
        std::printf ("      Looper: o menor lado dos botões grandes %d px (a 1600 x 940: %d px)\n", menorGrande, aGrande);
        verifica (problemas.isEmpty() && aGrande >= 100,
                  "Looper: quatro botões grandes (>= 44 px; >= 100 a 1600 x 940), o nível e as pílulas, sem sobreposições, a 1600 x 940 e a 1100 x 700 em PT e EN");

        // Os botões fazem o que dizem e mostram o estado: GRAVAR grava (aceso), outra vez toca,
        // outra vez sobrepõe (aceso, laranja); TOCAR/PARAR para; DESFAZER tira a camada; APAGAR esvazia.
        auto& painel = stage->getPainelPropriedades();
        auto bloco1 = [&p] (int n = 1)
        {
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            for (int i = 0; i < n; ++i)
            {
                for (int s = 0; s < bloco; ++s)
                    b.setSample (0, s, 0.2f * (float) std::sin (0.05 * s));
                p.processBlock (b, m);
            }
        };
        auto carrega = [&] (int i)
        {
            clica (painel, painel.getBotaoLooper (i)->getBounds().getCentre());
            bloco1 (4);
            stage->refresh ({}, {}, {}, {});
        };
        using Estado = loop::Looper::State;
        const bool vazioApagado = ! painel.getBotaoLooper (1)->ativo && ! painel.getBotaoLooper (3)->ativo && painel.getEstadoLooper() == "VAZIO";
        carrega (0);
        const bool grava = p.looper.getState() == Estado::recording && painel.getBotaoLooper (0)->aceso && painel.getEstadoLooper() == "A GRAVAR";
        bloco1 (40);
        carrega (0);
        const bool toca = p.looper.getState() == Estado::playing && painel.getBotaoLooper (1)->aceso && p.looper.getLayers() == 1;
        carrega (0);
        const bool sobrepoe = p.looper.getState() == Estado::overdubbing && painel.getBotaoLooper (0)->aceso
                              && painel.getBotaoLooper (0)->cor == juce::Colour (0xffff9a2e) && p.looper.getLayers() == 2;
        carrega (2);
        const bool desfez = p.looper.getState() == Estado::playing && p.looper.getLayers() == 1;
        carrega (1);
        const bool parou = p.looper.getState() == Estado::stopped && painel.getEstadoLooper() == "PARADO";
        carrega (1);
        const bool voltou = p.looper.getState() == Estado::playing;
        carrega (3);
        const bool apagou = p.looper.getState() == Estado::empty && p.looper.getLayers() == 0;
        std::printf ("      Looper (botões): vazio %d, grava %d, toca %d, sobrepõe %d, desfaz %d, para %d, volta %d, apaga %d\n",
                     (int) vazioApagado, (int) grava, (int) toca, (int) sobrepoe, (int) desfez, (int) parou, (int) voltou, (int) apagou);
        verifica (vazioApagado && grava && toca && sobrepoe && desfez && parou && voltou && apagou,
                  "Looper: os botões grandes gravam, tocam, sobrepõem, desfazem, param e apagam, com o estado à vista");
    }

    {
        // O modo de um só botão (loop::BotaoUnico): toque = o ciclo; dois toques param (e desfazem o
        // que o primeiro começou); segurar 1 s desfaz, 2 s apaga; sem «largar» não há toques longos.
        using loop::BotaoUnico;
        using Estado = loop::Looper::State;
        BotaoUnico b;
        bool ok = true;
        ok = ok && b.carregou (0.0, Estado::empty) == BotaoUnico::carrega;   // grava
        ok = ok && b.largou (0.1) == BotaoUnico::nada;
        ok = ok && b.carregou (2.0, Estado::recording) == BotaoUnico::carrega;   // fecha e toca
        b.largou (2.1);
        ok = ok && b.carregou (4.0, Estado::playing) == BotaoUnico::carrega;     // sobrepõe
        b.largou (4.1);
        const int duplo = b.carregou (4.3, Estado::overdubbing);                 // dois toques: para e desfaz a camada
        ok = ok && duplo == (BotaoUnico::para | BotaoUnico::desfaz);
        b.largou (4.35);
        ok = ok && b.avanca (6.0) == BotaoUnico::nada;                           // depois do duplo, segurar não conta
        // Segurar: 1 s desfaz, 2 s apaga (uma vez cada).
        ok = ok && b.carregou (10.0, Estado::overdubbing) == BotaoUnico::carrega;
        ok = ok && b.avanca (10.5) == BotaoUnico::nada && b.avanca (11.0) == BotaoUnico::desfaz && b.avanca (11.5) == BotaoUnico::nada
                && b.avanca (12.0) == BotaoUnico::apaga && b.avanca (13.0) == BotaoUnico::nada;
        b.largou (13.1);
        // Dois toques logo a seguir a começar a gravar: não fica nada.
        b.carregou (20.0, Estado::empty);
        b.largou (20.05);
        ok = ok && b.carregou (20.2, Estado::recording) == BotaoUnico::apaga;
        b.largou (20.25);
        // Toques afastados não são duplos.
        ok = ok && b.carregou (30.0, Estado::playing) == BotaoUnico::carrega;
        b.largou (30.1);
        ok = ok && b.carregou (30.6, Estado::overdubbing) == BotaoUnico::carrega;
        b.largou (30.7);
        // Um controlador que nunca manda o largar: cada mensagem é um toque e não há toques longos.
        BotaoUnico c;
        c.carregou (0.0, Estado::empty);
        c.carregou (3.0, Estado::recording);
        const bool semLargar = c.avanca (6.0) == BotaoUnico::nada;
        verifica (ok && semLargar, "Looper (um só botão): toque = gravar/tocar/sobrepor, dois toques param, segurar 1 s desfaz e 2 s apaga, só com o largar");

        // No processador, com o pad 8 (nota 43, com note off) e o modo ligado no Looper; desligado,
        // o pad faz o de sempre (só o ciclo). O modo fica no estado (e nos presets); um estado de
        // antes, sem ele, fica desligado.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto blocos = [&] (double segundos, std::initializer_list<std::pair<bool, int>> midiNoInicio = {})
        {
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            for (const auto& [on, nota] : midiNoInicio)
                m.addEvent (on ? juce::MidiMessage::noteOn (10, nota, (juce::uint8) 100) : juce::MidiMessage::noteOff (10, nota), 0);
            const int n = juce::jmax (1, (int) std::ceil (segundos * sr / bloco));
            for (int i = 0; i < n; ++i)
            {
                for (int s = 0; s < bloco; ++s)
                    b.setSample (0, s, 0.2f * (float) std::sin (0.03 * s));
                p.processBlock (b, m);
                m.clear();
            }
        };
        const int pad = MidiMap::padLooper;
        // Desligado: segurar 2,5 s não apaga (o de sempre: só o ciclo).
        blocos (0.05, { { true, pad } });
        blocos (0.5, { { false, pad } });
        blocos (0.05, { { true, pad } });
        blocos (2.5);
        blocos (0.05, { { false, pad } });
        const bool deSempre = p.looper.getState() == Estado::playing;
        p.looper.clear();
        blocos (0.05);
        liga (p, "loop_1btn", 1.0f);
        auto toque = [&] { blocos (0.05, { { true, pad } }); blocos (0.6, { { false, pad } }); };
        toque();
        const bool g1 = p.looper.getState() == Estado::recording;
        blocos (0.5);
        toque();
        const bool g2 = p.looper.getState() == Estado::playing;
        toque();
        const bool g3 = p.looper.getState() == Estado::overdubbing;
        toque();
        const bool g4 = p.looper.getState() == Estado::playing && p.looper.getLayers() == 2;
        // Dois toques: para.
        blocos (0.05, { { true, pad } });
        blocos (0.1, { { false, pad } });
        blocos (0.05, { { true, pad } });
        blocos (0.6, { { false, pad } });
        const bool g5 = p.looper.getState() == Estado::stopped && p.looper.getLayers() == 2;
        // Toque (volta a tocar) e, a sobrepor, segurar 1,2 s: a camada sai.
        toque();
        toque();
        blocos (0.05, { { true, pad } });
        blocos (1.2);
        const bool g6 = p.looper.getState() == Estado::playing && p.looper.getLayers() == 2;
        blocos (1.0);
        const bool g7 = p.looper.getState() == Estado::empty;
        blocos (0.05, { { false, pad } });
        // O modo vai no estado; um estado sem ele fica desligado.
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        const bool guardado = q.params.getRawParameterValue ("loop_1btn")->load() > 0.5f;
        auto xml = BactoneProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
        bool antigoDesligado = false;
        if (xml != nullptr)
        {
            for (auto* filho : xml->getChildIterator())
                if (filho->getStringAttribute ("id") == "loop_1btn")
                {
                    xml->removeChildElement (filho, true);
                    break;
                }
            juce::MemoryBlock antigo;
            juce::AudioProcessor::copyXmlToBinary (*xml, antigo);
            BactoneProcessor r;
            r.setStateInformation (antigo.getData(), (int) antigo.getSize());
            antigoDesligado = r.params.getRawParameterValue ("loop_1btn")->load() < 0.5f;
        }
        std::printf ("      Looper (pad 8): de sempre %d, grava %d, toca %d, sobrepõe %d, acaba %d, 2 toques param %d, 1 s desfaz %d, 2 s apaga %d, guardado %d, antigo %d\n",
                     (int) deSempre, (int) g1, (int) g2, (int) g3, (int) g4, (int) g5, (int) g6, (int) g7, (int) guardado, (int) antigoDesligado);
        verifica (deSempre && g1 && g2 && g3 && g4 && g5 && g6 && g7 && guardado && antigoDesligado,
                  "Looper (um só botão): pelo pad 8 com note off faz o ciclo, para, desfaz e apaga; fica no estado; os estados de antes ficam como estavam");

        // Pelo MIDI aprendido (um CC que manda 127 ao carregar e 0 ao largar) para o «loop_btn».
        p.setMidiLearnFile (pastaTeste.getChildFile ("Looper midi.xml"));
        p.looper.clear();
        blocos (0.05);
        p.startMidiLearn ("loop_btn");
        auto cc = [&] (int v)
        {
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 64, v), 0);
            b.clear();
            p.processBlock (b, m);
        };
        cc (127);   // (aprende)
        cc (0);
        cc (127);
        blocos (0.1);
        cc (0);
        const bool aprendeu = p.describeMidiFor ("loop_btn").contains ("CC 64") && p.looper.getState() == Estado::recording;
        verifica (aprendeu, "Looper (um só botão): o MIDI learn liga um CC ao botão do looper");
    }

    {
        // Os altifalantes da coluna pelo nome da IR (e pelas pastas e metadados); sem pistas: 4x12.
        struct Caso { const char* nome; int n, pol; bool sabido; };
        const Caso casos[] {
            { "V30 4x12 SM57 cap", 4, 12, true }, { "Greenback_2x12_R121", 2, 12, true }, { "1x12 Combo Open", 1, 12, true },
            { "Bass 4 x 10 Room", 4, 10, true }, { "Mesa 412 Rectifier", 4, 12, true }, { "Deluxe_112_57", 1, 12, true },
            { "JC 212 clean", 2, 12, true }, { "Tweed 410", 4, 10, true }, { "Ampeg 810 DI", 8, 10, true }, { "Big 1x15", 1, 15, true },
            { juce::CharPointer_UTF8 ("Celestion 2×12 fredman").getAddress(), 2, 12, true },
            { "Fredman Close", 4, 12, false }, { "IR 2012 take 3", 4, 12, false }, { "MIX 01 4x", 4, 12, false }, { "", 4, 12, false },
        };
        juce::StringArray falhas;
        for (const auto& c : casos)
        {
            const auto a = coluna::doTexto (juce::String::fromUTF8 (c.nome));
            if (a.n != c.n || a.polegadas != c.pol || a.sabido != c.sabido)
                falhas.add (juce::String::fromUTF8 (c.nome) + " -> " + juce::String (a.n) + "x" + juce::String (a.polegadas));
        }
        // Uma IR sem nada no nome numa pasta «2x12 V30», e outra com o formato só nos metadados.
        const auto pasta = pastaTeste.getChildFile ("Coluna").getChildFile ("2x12 V30");
        pasta.createDirectory();
        auto escreveIr = [] (const juce::File& f, const juce::StringPairArray& meta)
        {
            f.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), 48000.0, 1, 24, meta, 0));
            juce::AudioBuffer<float> ir (1, 64);
            ir.clear();
            ir.setSample (0, 0, 0.5f);
            if (w != nullptr)
                w->writeFromAudioSampleBuffer (ir, 0, 64);
        };
        escreveIr (pasta.getChildFile ("close mic.wav"), {});
        juce::StringPairArray meta;
        meta.set (juce::WavAudioFormat::riffInfoComment, "Cab: 1x12 open back");
        const auto semNome = pastaTeste.getChildFile ("Coluna").getChildFile ("take 7.wav");
        escreveIr (semNome, juce::WavAudioFormat::createBWAVMetadata ("1x12 open back", "x", "", juce::Time::getCurrentTime(), 0, ""));
        const auto daPasta = coluna::daIr (pasta.getChildFile ("close mic.wav"));
        const auto dosMetadados = coluna::daIr (semNome);
        const bool desenhos = coluna::desenhados ({ 1, 12, true }) == 1 && coluna::desenhados ({ 2, 12, true }) == 2
                           && coluna::desenhados ({ 4, 10, true }) == 4 && coluna::desenhados ({ 8, 10, true }) == 4 && coluna::desenhados ({}) == 4;
        for (const auto& f : falhas)
            std::printf ("      coluna: %s\n", f.toRawUTF8());
        std::printf ("      Coluna: pasta %dx%d, metadados %dx%d (%d)\n", daPasta.n, daPasta.polegadas, dosMetadados.n, dosMetadados.polegadas, (int) dosMetadados.sabido);
        verifica (falhas.isEmpty() && daPasta.n == 2 && daPasta.sabido && dosMetadados.n == 1 && dosMetadados.sabido && desenhos,
                  "coluna: os altifalantes pelo nome da IR (4x12, 2 x 12, 412, 112, 810...), pela pasta ou pelos metadados; sem pistas, 4x12");

        // No Palco: a coluna segue a IR do canal que toca, com a etiqueta; sem IR fica vazia.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        editor->setSize (1600, 940);
        stage->refresh ({}, {}, {}, {});
        auto& cab = stage->getCabCard();
        const auto semIr = cab.etiquetaDaColuna();
        const auto ir = pastaTeste.getChildFile ("Coluna").getChildFile ("Greenback 2x12.wav");
        escreveIr (ir, {});
        const int canal = (int) p.params.getRawParameterValue ("amp")->load();
        p.loadImpulseResponse (canal, ir);
        stage->refresh ({}, {}, {}, {});
        const auto comIr = cab.etiquetaDaColuna();
        const bool doisAltifalantes = cab.getAltifalantes().n == 2;
        std::printf ("      Coluna no Palco: sem IR «%s», com IR «%s»\n", semIr.toRawUTF8(), comIr.toRawUTF8());
        verifica (semIr == "sem IR" && doisAltifalantes && comIr == juce::String::fromUTF8 ("2x12 · 2 altifalantes"),
                  "coluna: no Palco, o desenho segue a IR do canal que toca (2x12: dois altifalantes) e, sem IR, fica vazio");
    }

    {
        // Os estilos de potenciómetro: sete (o clássico e os seis), escolhidos à parte para o amp e
        // os pedais, guardados no Palco.json (não no som); cada um mostra o valor (pinta diferente em
        // 0,2 e em 0,8) e lê-se nos três ambientes (o desenho destaca-se do cartão).
        using disposicao::Disposicao;
        const bool sete = disposicao::estilosPot().size() == (size_t) stage::numEstilosPot && disposicao::indiceDoEstiloPot ("neon") == stage::estiloNeon;
        const auto f = pastaTeste.getChildFile ("Palco potenciometros.json");
        Disposicao d;
        d.potAmp = "metal";
        d.potPedais = "led";
        d.grava (f);
        const auto lido = Disposicao::le (f);
        f.replaceWithText ("{\"versao\":4,\"ambiente\":\"grafite\",\"potAmp\":\"nao existe\"}");
        const auto estranho = Disposicao::le (f);
        // v0.88: o Palco.json só escolhe entre o botão de aparelho (o de origem) e o anel com o número; os
        // estilos de antes que lá estejam não contam (e o esquema é sempre o Grafite).
        const bool guarda = lido.potAmp == "aparelho" && lido.potPedais == "aparelho" && estranho.potAmp == "aparelho"
                            && estranho.potPedais == "aparelho" && estranho.ambiente == "grafite";

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* sv = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::MemoryBlock antes;
        p.getStateInformation (antes);
        sv->setEstiloPot (true, "arco");
        sv->setEstiloPot (false, "plano");
        juce::MemoryBlock depois;
        p.getStateInformation (depois);
        // (o estilo muda no ecrã, para as capturas, mas o ficheiro lido volta ao botão de aparelho)
        const auto noFicheiro = Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
        const bool aParte = stage::estiloPotAmp == stage::estiloArco && stage::estiloPotPedais == stage::estiloPlano
                            && noFicheiro.potAmp == "aparelho" && noFicheiro.potPedais == "aparelho" && antes == depois;
        sv->setEstiloPot (true, "aparelho");
        sv->setEstiloPot (false, "aparelho");

        juce::StringArray fracos;
        for (const auto& amb : stage::ambiente::todos())
        {
            stage::aplicaAmbiente (amb.id);
            for (int e = 0; e < stage::numEstilosPot; ++e)
            {
                auto pinta = [&] (float v)
                {
                    juce::Image img (juce::Image::ARGB, 100, 100, true);
                    juce::Graphics g (img);
                    g.fillAll (stage::colours::sup);
                    stage::desenhaBotao (g, { 10.0f, 10.0f, 80.0f, 80.0f }, v, false, e, "5.0");
                    return img;
                };
                const auto a = pinta (0.2f), b = pinta (0.8f);
                // diferentes: os pontos onde o indicador do valor muda, com contraste >= 3 entre o que
                // lá está em 0,2 e em 0,8 (o indicador lê-se por cima do que tem por baixo);
                // destacados: os pontos do desenho que não são o cartão.
                int diferentes = 0, destacados = 0;
                for (int y = 0; y < 100; ++y)
                    for (int x = 0; x < 100; ++x)
                    {
                        const auto pa = a.getPixelAt (x, y), pb = b.getPixelAt (x, y);
                        if (stage::ambiente::contraste (pa, pb) >= 3.0)
                            ++diferentes;
                        if (stage::ambiente::contraste (pb, stage::colours::sup) >= 1.15)
                            ++destacados;
                    }
                // (v0.88) O anel com o número é de traço fino (uma linha, o arco do valor e o número lá
                // dentro, como na maquete): pinta menos pontos do que os botões cheios.
                if (diferentes < 30 || destacados < (e == stage::estiloArco ? 900 : 1500))
                    fracos.add (juce::String (amb.id) + "/" + disposicao::estilosPot()[(size_t) e].id + " (" + juce::String (diferentes) + ", " + juce::String (destacados) + ")");
            }
        }
        stage::aplicaAmbiente ("grafite");
        for (const auto& fr : fracos)
            std::printf ("      potenciómetro fraco: %s\n", fr.toRawUTF8());
        verifica (sete && guarda, "potenciómetros: oito estilos desenhados; o Palco.json dá o botão de aparelho, o de origem (v0.88)");
        verifica (aParte, "potenciómetros: mudar o desenho (capturas) não mexe no som e o ficheiro fica no botão de aparelho");
        verifica (fracos.isEmpty(), "potenciómetros: todos os estilos mostram o valor e destacam-se do cartão em todos os ambientes");
    }

    {
        // As pílulas: um toque liga e desliga; carregar 0,35 s abre o pedal sem ligar nem
        // desligar, e uma barra em cima vai-se enchendo durante esse tempo; largar antes conta como toque;
        // o clique direito do rato é o MIDI learn; o Looper abre com um toque. O pedal aberto leva o contorno.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->refresh ({}, {}, {}, {});
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto* fuzz = stage->getPill ("FUZZ");
        const auto centro = fuzz != nullptr ? fuzz->getBounds().getCentre() : juce::Point<int>();
        clica (*stage, centro);
        const bool toqueLiga = valor ("fuzz_on") > 0.5f && stage->getPropriedades() != "FUZZ";
        clica (*stage, centro);
        const bool toqueDesliga = valor ("fuzz_on") < 0.5f;
        // Carregar e esperar 0,35 s.
        rato (*stage, centro, true);
        juce::Thread::sleep (175);
        juce::Timer::callPendingTimersSynchronously();
        const float meio = fuzz->progresso();
        const bool aindaNao = stage->getPropriedades() != "FUZZ";
        juce::Thread::sleep (300);
        juce::Timer::callPendingTimersSynchronously();
        const bool abriu = stage->getPropriedades() == "FUZZ" && fuzz->isOpen();
        rato (*stage, centro, false);
        const bool naoMudou = valor ("fuzz_on") < 0.5f;
        // Largar antes do tempo: é um toque.
        rato (*stage, centro, true);
        juce::Thread::sleep (100);
        juce::Timer::callPendingTimersSynchronously();
        rato (*stage, centro, false);
        const bool curtoLiga = valor ("fuzz_on") > 0.5f && fuzz->progresso() == 0.0f;
        // O clique direito: o MIDI learn (sem ligar).
        int midi = 0;
        fuzz->onRightClick = [&] (juce::Component*) { ++midi; };
        arrasta (*stage, centro, centro, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));
        const bool direito = midi == 1 && valor ("fuzz_on") > 0.5f;
        // O Looper: um toque no botão do rodapé abre-o (v0.83: saiu das filas).
        clica (*stage, stage->getRodapeLooper().getBounds().getCentre());
        const bool looper = stage->getPropriedades() == "LOOPER";
        std::printf ("      Pílulas: toque %d/%d, a meio do toque longo barra %.2f, abriu %d sem mudar %d, curto %d, direito %d, Looper %d\n",
                     (int) toqueLiga, (int) toqueDesliga, (double) meio, (int) abriu, (int) naoMudou, (int) curtoLiga, (int) direito, (int) looper);
        verifica (toqueLiga && toqueDesliga && curtoLiga, "pílulas: um toque liga e desliga o pedal (largar antes de 0,35 s conta como toque)");
        verifica (meio > 0.3f && meio < 0.7f && aindaNao && abriu && naoMudou,
                  "pílulas: carregar 0,35 s abre o pedal sem ligar nem desligar, com a barra a encher em cima, e o contorno no aberto");
        verifica (direito && looper, "pílulas: o clique direito do rato é o MIDI learn; o Looper abre com um toque");
    }

    {
        // As filas: no máximo 5 pedais em cada (os de origem: Compressor, Octaver, Fuzz, Overdrive e
        // Boost; EQ, Chorus, Tremolo, Delay e Reverb), todos desligados. «Tirar da cadeia» desliga-o
        // e tira-o; o «+» só aparece com lugar e lista os que esperam fora dessa fila; o pedal volta
        // ao seu lugar da ordem. Com 5 não entra mais nenhum.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->refresh ({}, {}, {}, {});
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        const auto frente = stage->filaNoEcra (0).joinIntoString (","), loop = stage->filaNoEcra (1).joinIntoString (",");
        bool desligados = true;
        for (int fila = 0; fila < 2; ++fila)
            for (const auto& id : stage->filaNoEcra (fila))
                desligados = desligados && valor (BactoneProcessor::pedalOnParam (id)) < 0.5f;
        const bool origem = frente == "COMPRESSOR,OCTAVER,FUZZ,OVERDRIVE,BOOST" && loop == "EQ,CHORUS,TREMOLO,DELAY,REVERB" && desligados
                            && ! stage->getAddButton (0)->isVisible() && ! stage->getAddButton (1)->isVisible();
        // Tirar o Chorus (ligado), arrastando-o para fora da fila (v0.72; o «Tirar da cadeia» saiu): desliga-se
        // e sai; aparece o «+» do loop, com os que esperam fora. Perto da fila não tira.
        liga (p, "chorus_on", 1.0f);
        stage->abrePropriedades ("CHORUS");
        bool foraAvisa = false, pertoNaoTira = false;
        if (auto* pc = stage->getPill ("CHORUS"))
        {
            const auto c = pc->getBounds().getCentre();
            stage->arrastaPedal ("CHORUS", c, 0);
            stage->arrastaPedal ("CHORUS", c.translated (0, pc->getHeight() / 4), 1);
            pertoNaoTira = ! stage->isArrastoFora();
            stage->arrastaPedal ("CHORUS", c.translated (0, pc->getHeight() * 2), 1);
            foraAvisa = stage->isArrastoFora();
            stage->arrastaPedal ("CHORUS", c.translated (0, pc->getHeight() * 2), 2);
        }
        std::printf ("      Arrastar para fora: perto não tira %d, longe avisa %d\n", (int) pertoNaoTira, (int) foraAvisa);
        stage->refresh ({}, {}, {}, {});
        const auto lista = opcoes (stage->addPedalMenu (1).menu).joinIntoString ("|");
        const bool tirou = foraAvisa && pertoNaoTira && valor ("chorus_on") < 0.5f && ! stage->filaNoEcra (1).contains ("CHORUS") && stage->getAddButton (1)->isVisible()
                           && lista.contains ("CHORUS") && lista.contains ("PHASER") && ! lista.contains ("SYNTH") && ! lista.contains ("DELAY")
                           && stage->getPropriedades() != "CHORUS";
        // Pôr o Phaser no lugar: fica entre o EQ e o Tremolo (a ordem do som: antes do chorus).
        auto menu = stage->addPedalMenu (1);
        menu.escolhe (opcao (menu.menu, "PHASER"));
        stage->refresh ({}, {}, {}, {});
        const bool pos = stage->filaNoEcra (1).joinIntoString (",") == "EQ,PHASER,TREMOLO,DELAY,REVERB" && ! stage->getAddButton (1)->isVisible()
                         && stage->getPropriedades() == "PHASER";
        // Cheia: não entra mais nenhum.
        const bool cheia = ! stage->poePedal ("CHORUS") && ! stage->filaNoEcra (1).contains ("CHORUS");
        // Fica no estado e nos presets: outro processador com este estado mostra o mesmo.
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        const bool guardou = q.getNaFila (1).joinIntoString (",") == "EQ,PHASER,TREMOLO,DELAY,REVERB" && q.getNaFila (0) == p.getNaFila (0);
        // Um preset de antes com 6 pedais ligados em frente: aparecem todos (nenhum som se esconde).
        auto antigo = q.params.copyState();
        for (const char* prop : { "naFila", "ordemV", "ordemFrente", "ordemLoop" })
            antigo.removeProperty (prop, nullptr);
        for (const char* id : { "comp_on", "fuzz_on", "od_on", "boost_on", "phaser_on", "awah_on" })
            if (auto c = antigo.getChildWithProperty ("id", id); c.isValid())
                c.setProperty ("value", 1.0f, nullptr);
        juce::MemoryBlock blocoAntigo;
        if (auto xml = antigo.createXml())
            juce::AudioProcessor::copyXmlToBinary (*xml, blocoAntigo);
        BactoneProcessor r;
        r.setStateInformation (blocoAntigo.getData(), (int) blocoAntigo.getSize());
        const auto seis = r.getNaFila (0).joinIntoString (",");
        // Um com 2 ligados no loop (Slicer e Flanger): ficam eles e enchem-se até 5 com os de origem.
        const bool loopAntigo = r.getNaFila (1).size() == 5;
        std::printf ("      Filas: origem [%s] [%s]; tirou %d, «+» [%s], pôs %d, cheia %d, guardou %d; preset antigo [%s]\n",
                     frente.toRawUTF8(), loop.toRawUTF8(), (int) tirou, lista.toRawUTF8(), (int) pos, (int) cheia, (int) guardou, seis.toRawUTF8());
        verifica (origem, "filas: 5 em cada por omissão (Compressor, Octaver, Fuzz, Overdrive, Boost; EQ, Chorus, Tremolo, Delay, Reverb), desligados, sem «+»");
        verifica (tirou && pos && cheia, "filas: arrastar um pedal para longe das filas desliga-o e tira-o (perto não); o «+» lista os de fora dessa fila e põe-nos no seu lugar; com 5 não entra mais nenhum");
        verifica (guardou, "filas: os pedais de cada fila ficam no estado e nos presets");
        verifica (seis == "COMPRESSOR,FUZZ,OVERDRIVE,BOOST,PHASER,AUTO-WAH" && loopAntigo,
                  "filas: um preset de antes com 6 pedais ligados numa fila mostra-os todos (os ligados têm a prioridade)");
    }

    {
        // (v0.73) A fila «My patches»: gravar guarda o som (o pedal ligado e os ajustes) com um nome; chamar
        // repõe-no e desliga o que não estava ligado; mudar o nome e apagar; a fila por baixo da gaveta, dentro
        // da janela, sem tocar nela, a 1600 x 940 e a 1100 x 700.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->gravarPatchSemPerguntar = true;
        stage->refresh ({}, {}, {}, {});
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto& fila = stage->getFilaPatches();
        auto noEditor = [&] (juce::Component& c, juce::Point<float> pt) { return stage->getLocalPoint (&c, pt).roundToInt(); };
        const bool vazia = fila.getNomes().size() == 8 && fila.getNomes().joinIntoString ("").isEmpty();
        liga (p, "delay_on", 1.0f);
        liga (p, "chorus_on", 0.0f);
        liga (p, "delay_mix", 40.0f);
        clica (*stage, noEditor (fila, fila.lugar (2).getCentre()));   // lugar livre: grava
        const bool gravou = p.patchNome (2).isNotEmpty() && p.patchNome (2).endsWith (juce::String::fromUTF8 ("· 3")) && fila.getNomes()[2] == p.patchNome (2);
        liga (p, "delay_on", 0.0f);
        liga (p, "chorus_on", 1.0f);
        liga (p, "delay_mix", 10.0f);
        clica (*stage, noEditor (fila, fila.lugar (2).getCentre()));   // com patch: chama
        const bool chamou = valor ("delay_on") > 0.5f && valor ("chorus_on") < 0.5f && std::abs (valor ("delay_mix") - 40.0f) < 0.01f
                            && p.getPatchAtual() == 2;
        const bool mudou = p.renamePatch (2, "Solo") && p.patchNome (2) == "Solo";
        clica (*stage, noEditor (fila, fila.gravarArea().getCentre()));   // «＋ Gravar»: o 1.º lugar livre
        const bool primeiro = p.patchNome (0).isNotEmpty();
        const bool apagou = p.removePatch (0) && p.patchNome (0).isEmpty();
        bool arrumada = true;
        for (const auto tamanho : { juce::Point<int> (1600, 940), juce::Point<int> (1100, 700) })
        {
            editor->setSize (tamanho.x, tamanho.y);
            stage->resized();
            const auto fb = fila.getBounds();
            arrumada = arrumada && fila.isVisible() && stage->getLocalBounds().contains (fb) && ! fb.intersects (stage->getPainelPropriedades().getBounds())
                       && fila.lugar (0).getHeight() >= 44.0f && fila.lugar (0).getWidth() >= 44.0f;
        }
        std::printf ("      Patches: vazia %d, grava %d (%s), chama %d, nome %d, + Gravar %d, apaga %d, arrumada %d\n", (int) vazia, (int) gravou,
                     p.patchNome (2).toRawUTF8(), (int) chamou, (int) mudou, (int) primeiro, (int) apagou, (int) arrumada);
        verifica (vazia && gravou && chamou && mudou && primeiro && apagou && arrumada,
                  "patches (v0.73): gravar guarda o som com o nome, chamar repõe-no (liga e desliga os pedais), mudar o nome e apagar; a fila cabe por baixo da gaveta");
    }

    {
        // O aspeto novo (v0.88, escolhido pelo utilizador a 16/12/2026: «Grafite com cores»): os nomes
        // como numa frase, a tira vermelha nos pedais ligados (e só neles), um ícone por pedal, o patch
        // que toca claro como um LED e o painel do lado fechado com os separadores ao alto e o nome do
        // preset que toca.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const bool frases = stage::misto ("LOW CUT") == "Low cut" && stage::misto ("PARAM EQ") == "Param EQ"
                            && stage::misto ("1/8 TRIPLET") == "1/8 triplet" && stage::misto ("Classic Crunch") == "Classic Crunch"
                            && stage::misto (juce::String::fromUTF8 ("REPETIÇÕES")) == juce::String::fromUTF8 ("Repetições")
                            && stage::misto ("NAM") == "NAM" && stage::misto ({}).isEmpty();
        // A tira vermelha: pontos da cor da tira no fundo do pedal, só com ele ligado.
        auto daTira = [&] (const char* id)
        {
            auto* pill = stage->getPill (id);
            if (pill == nullptr)
                return -1;
            const auto img = pill->createComponentSnapshot (pill->getLocalBounds());
            int n = 0;
            for (int y = img.getHeight() * 3 / 4; y < img.getHeight(); ++y)
                for (int x = 0; x < img.getWidth(); ++x)
                    if (img.getPixelAt (x, y) == stage::colours::tira)
                        ++n;
            return n;
        };
        liga (p, "od_on", 1.0f);
        liga (p, "chorus_on", 0.0f);
        stage->refresh ({}, {}, {}, {});
        const int tiraLigado = daTira ("OVERDRIVE"), tiraDesligado = daTira ("CHORUS");
        const bool tira = tiraLigado >= 200 && tiraDesligado == 0;
        // Um ícone por pedal: todos desenham alguma coisa e nenhum é o de reserva (o círculo com o ponto).
        auto icone = [] (const juce::String& id)
        {
            juce::Image img (juce::Image::ARGB, 48, 48, true);
            juce::Graphics g (img);
            stage::desenhaIcone (g, id, { 4.0f, 4.0f, 40.0f, 40.0f }, juce::Colours::white);
            return img;
        };
        auto pontos = [] (const juce::Image& img)
        {
            int n = 0;
            for (int y = 0; y < img.getHeight(); ++y)
                for (int x = 0; x < img.getWidth(); ++x)
                    if (img.getPixelAt (x, y).getAlpha() > 100)
                        ++n;
            return n;
        };
        auto iguais = [] (const juce::Image& a, const juce::Image& b)
        {
            for (int y = 0; y < a.getHeight(); ++y)
                for (int x = 0; x < a.getWidth(); ++x)
                    if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                        return false;
            return true;
        };
        const auto reserva = icone ("NAO EXISTE");
        juce::StringArray semIcone;
        for (const auto& id : BactoneProcessor::pedaisDasFilas())
            if (const auto img = icone (id); pontos (img) < 40 || iguais (img, reserva))
                semIcone.add (id);
        // O patch que toca: claro como um LED (os outros ficam escuros).
        auto& fila = stage->getFilaPatches();
        juce::StringArray nomes { "Clean Chords", "Crunch Riff", "Lead Solo" };
        while (nomes.size() < 8)
            nomes.add ({});
        fila.set (nomes, 1);
        const auto imgFila = fila.createComponentSnapshot (fila.getLocalBounds());
        auto luz = [&] (int i) { return imgFila.getPixelAt (juce::roundToInt (fila.lugar (i).getCentreX()), juce::roundToInt (fila.lugar (i).getCentreY())).getBrightness(); };
        const bool led = luz (1) > 0.8f && luz (0) < 0.2f && luz (2) < 0.2f && luz (5) < 0.2f;
        std::printf ("      Aspeto v0.88: frases %d; tira com o pedal ligado %d, desligado %d; sem ícone [%s]; LED %d (%.2f, %.2f)\n",
                     (int) frases, tiraLigado, tiraDesligado, semIcone.joinIntoString (", ").toRawUTF8(), (int) led, (double) luz (1), (double) luz (0));
        verifica (frases, "aspeto (v0.88): os nomes escrevem-se como numa frase («LOW CUT» -> «Low cut»); as siglas e o que já traz minúsculas ficam");
        verifica (tira && semIcone.isEmpty(), "aspeto (v0.88): o pedal ligado tem a tira vermelha (o desligado não) e todos os pedais têm o seu ícone");
        verifica (led, "aspeto (v0.88): o patch que toca fica claro como um LED; os outros lugares ficam escuros");
    }

    {
        // (21/12/2026, pedido do utilizador) Os separadores RIG e BIBLIOTECA, e os medidores ao alto.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        juce::StringArray falhas;
        for (const auto tamanho : { juce::Point<int> (1400, 820), juce::Point<int> (1600, 940), juce::Point<int> (1100, 700) })
        {
            editor->setSize (tamanho.x, tamanho.y);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            stage->mostraBiblioteca (false);
            stage->refresh ({}, {}, {}, {});
            auto& lado = stage->getPainelLado();
            auto& me = stage->getMedidorEntrada();
            auto& ms = stage->getMedidorSaida();
            const auto onde = juce::String (tamanho.x) + "x" + juce::String (tamanho.y) + ": ";
            const int W = stage->getWidth(), H = stage->getHeight();
            if (lado.isVisible() || stage->estaNaBiblioteca())
                falhas.add (onde + "o RIG ainda mostra o painel do lado");
            if (! me.isVisible() || ! ms.isVisible() || me.getX() > 20 || ms.getRight() < W - 20 || me.getHeight() < H * 0.9 || ms.getHeight() < H * 0.9)
                falhas.add (onde + "os medidores não estão nas bordas, de cima a baixo");
            // Nada à frente dos medidores.
            for (auto* c : stage->getChildren())
                if (c->isVisible() && c != &me && c != &ms && c->getBounds() != stage->getLocalBounds()
                    && (c->getBounds().intersects (me.getBounds()) || c->getBounds().intersects (ms.getBounds())))
                    falhas.add (onde + "um componente por cima dos medidores: " + c->getName() + " " + c->getBounds().toString());
            if (! stage->getAbaRig().isVisible() || ! stage->getAbaRig().escolhida || stage->getAbasArea().isEmpty()
                || stage->getAbasArea().intersects (stage->getTunerTile().getBounds()))
                falhas.add (onde + "os separadores fora do cabeçalho ou o RIG não está escolhido");
            stage->getAbaBiblioteca().onClick();
            lado.setSeparador (stage::PainelLado::nam);
            const bool naBib = stage->estaNaBiblioteca() && lado.isVisible() && lado.pagina && stage->getAbaBiblioteca().escolhida
                               && lado.getWidth() > W - 200 && lado.getBottom() <= stage->getConcertButton().getY()
                               && ! lado.getBounds().intersects (me.getBounds()) && lado.getFiltroBotao (2).isVisible()
                               && ! lado.getRecolher().isVisible() && (tamanho.x < 1300 || lado.numColunas() >= 3);
            if (! naBib)
                falhas.add (onde + "a BIBLIOTECA não ocupa a página, sem filtros ou com poucas colunas (" + juce::String (lado.numColunas()) + ")");
            lado.setSeparador (stage::PainelLado::ir);
            if (lado.getFiltroBotao (0).isVisible())
                falhas.add (onde + "os filtros CLEAN/CRUNCH/LEAD/PEDAIS nas IR");
            stage->getAbaRig().onClick();
            if (lado.isVisible() || stage->estaNaBiblioteca())
                falhas.add (onde + "o RIG não voltou");
        }
        // O medidor: sobe logo, cai devagar, e o pico fica.
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto& me = stage->getMedidorEntrada();
        me.set (-6.0f, false);
        me.set (-60.0f, false);
        const bool cai = me.nivel() > -10.0f && me.nivel() < -6.0f && std::abs (me.pico() + 6.0f) < 0.01f;
        // No Live mode não há separadores nem BIBLIOTECA.
        stage->mostraBiblioteca (true);
        stage->setConcertMode (true);
        const bool live = ! stage->estaNaBiblioteca() && ! stage->getPainelLado().isVisible() && ! stage->getAbaBiblioteca().isVisible();
        stage->setConcertMode (false);
        for (const auto& f : falhas)
            std::printf ("      %s\n", f.toRawUTF8());
        verifica (falhas.isEmpty() && cai && live,
                  "separadores: RIG sem o painel do lado e BIBLIOTECA em página inteira (filtros nos NAM, colunas); medidores IN e OUT nas bordas; no Live mode só o RIG");
    }

    {
        // Arrastar uma pílula: muda o lugar e a ordem do som; para a outra fila só com lugar («FILA
        // CHEIA»); o Synth e o Arpeggiator ficam em frente.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->refresh ({}, {}, {}, {});
        auto c = [&] (const char* id) { return stage->getPill (id)->getBounds().getCentre(); };
        arrasta (*stage, c ("BOOST"), c ("COMPRESSOR") - juce::Point<int> (60, 0));
        stage->refresh ({}, {}, {}, {});
        const bool mudou = stage->filaNoEcra (0)[0] == "BOOST" && p.getPedalOrder (0)[0] == "BOOST";
        // Para o loop, cheio: não vai.
        arrasta (*stage, c ("FUZZ"), c ("TREMOLO"));
        stage->refresh ({}, {}, {}, {});
        const bool recusou = stage->filaNoEcra (0).contains ("FUZZ") && p.getPedalChain ("FUZZ") == 0;
        // Com lugar no loop: vai e o som vai com ele.
        stage->removePedal ("TREMOLO");
        arrasta (*stage, c ("FUZZ"), c ("DELAY") - juce::Point<int> (60, 0));
        stage->refresh ({}, {}, {}, {});
        const bool foi = stage->filaNoEcra (1).contains ("FUZZ") && p.getPedalChain ("FUZZ") == 1 && ! stage->filaNoEcra (0).contains ("FUZZ");
        // O Synth não vai para o loop.
        stage->removePedal ("FUZZ");
        stage->poePedal ("SINTETIZADOR");
        stage->refresh ({}, {}, {}, {});
        arrasta (*stage, c ("SINTETIZADOR"), c ("DELAY"));
        stage->refresh ({}, {}, {}, {});
        const bool synthFica = p.getPedalChain ("SINTETIZADOR") == 0;
        // Um toque continua a ligar.
        clica (*stage, c ("BOOST"));
        const bool toque = p.params.getRawParameterValue ("boost_on")->load() > 0.5f;
        verifica (mudou && recusou && foi && synthFica && toque,
                  "pílulas: arrastar muda o lugar e a ordem do som; para a outra fila só com lugar; o Synth fica em frente; um toque continua a ligar");
    }

    {
        // v0.76: o sequenciador na gaveta do arpejador. Tocar no 1.º passo põe-no em acento; tocar no
        // 11.º (para lá dos 8 de origem) estica o comprimento até ele; o botão direito volta a nota.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->abrePropriedades ("ARPEJO");
        stage->refresh ({}, {}, {}, {});
        auto* passos = stage->getPainelPropriedades().getPassosArpejo();
        bool ok = passos != nullptr && passos->isVisible() && passos->getWidth() > 200;
        if (ok)
        {
            auto centro = [&] (int i) { return stage->getLocalPoint (passos, passos->caixa (i).getCentre()).roundToInt(); };
            clica (*stage, centro (0));
            const bool acento = passos->tipo (0) == 1;
            clica (*stage, centro (10));
            const bool estica = passos->comprimento() == 11 && passos->tipo (10) == 0;
            arrasta (*stage, centro (0), centro (0), juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));
            const bool volta = passos->tipo (0) == 0;
            std::printf ("      Sequenciador na gaveta: acento %d, estica %d, botão direito %d\n", (int) acento, (int) estica, (int) volta);
            ok = acento && estica && volta;
        }
        verifica (ok, "arpejador: na gaveta, tocar nos passos muda-os (acento, comprimento, botão direito)");
    }

    {
        // O painel de propriedades (v0.67, ecrã R1: sem o pedal desenhado à esquerda): as vozes em
        // pílulas e os botões todos do pedal na gaveta; o EQ com as 7 bandas em botões, e FRENTE ·
        // LOOP · POST muda a pílula de fila; a coluna com as ações das IR; LIGADO.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto& prop = stage->getPainelPropriedades();
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        stage->abrePropriedades ("DELAY");
        stage->refresh ({}, {}, {}, {});
        const auto ids = prop.getKnobIds();
        const bool delay = prop.getNumVozes() == 6 && prop.getVoz (1) != nullptr && prop.getVoz (1)->texto == "1/4"
                           && ids.contains ("delay_time") && ids.contains ("delay_duck") && ids.contains ("delay_diffusion")
                           && ! prop.isCompacto() && ! stage->getPedalDesenhado().isVisible()
                           && prop.getOnde().contains ("no loop") && ! prop.getTirar().isVisible() && prop.getLigar().isVisible();
        bool mexe = false;
        if (prop.getNumVozes() > 1)
        {
            prop.getVoz (1)->onClick();   // 1/4
            prop.getLigar().onClick();
            stage->refresh ({}, {}, {}, {});
            mexe = valor ("delay_sync") == 1.0f && valor ("delay_on") > 0.5f
                   && prop.getLigar().texto == "LIGADO" && prop.getVoz (1)->escolhida
                   && ! prop.getVoz (0)->escolhida && prop.getOnde().contains ("1/4");
        }
        std::printf ("      Delay: vozes %d, botões [%s], compacto %d\n", prop.getNumVozes(), ids.joinIntoString (",").toRawUTF8(), (int) prop.isCompacto());
        stage->abrePropriedades ("EQ");
        stage->refresh ({}, {}, {}, {});
        const bool sete = prop.getKnobIds().size() == 7 && prop.getKnobIds().contains ("geq7_800") && prop.getNumVozes() == 3;
        liga (p, "geq_bands", 1.0f);
        stage->refresh ({}, {}, {}, {});
        const bool dez = prop.getKnobIds().size() == 7 && prop.getNumFaders() == 0;
        bool emFrente = false, post = false;
        if (prop.getNumVozes() == 3)
        {
            prop.getVoz (0)->onClick();   // FRENTE
            stage->refresh ({}, {}, {}, {});
            emFrente = valor ("geq_pos") == 1.0f && stage->filaNoEcra (0).contains ("EQ") && ! stage->filaNoEcra (1).contains ("EQ");
            prop.getVoz (2)->onClick();   // POST: o último do loop
            stage->refresh ({}, {}, {}, {});
            post = stage->filaNoEcra (1).joinIntoString (",").endsWith ("REVERB,EQ");
        }
        const bool coluna = stage->getCabCard().getAcao (3).isVisible() && stage->getCabCard().getLigar().isVisible();
        verifica (delay && mexe, "propriedades: o Delay com as vozes em pílulas e os botões todos na gaveta; a voz e o LIGADO mudam o pedal");
        verifica (sete && dez && emFrente && post, "propriedades: o EQ com as 7 bandas em botões (sem 5/10) e FRENTE · LOOP · POST, que muda a pílula de fila");
        verifica (coluna, "propriedades: a coluna tem as ações das IR e a cabine no próprio cartão (v0.51)");
    }

    {
        // Os botões dos pedais na gaveta (v0.67): os da cara do pedal (o Panic Attack sem BASS, MID e
        // FREQ, com a voz em pílulas e os díodos num seletor), os interruptores em pílulas que ligam
        // (o octaver), os pedais sem desenho com os botões todos; o looper com os botões grandes.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto& prop = stage->getPainelPropriedades();
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        stage->abrePropriedades ("OVERDRIVE");
        const auto od = prop.getKnobIds();
        // (13/12/2026) Os díodos num 2.º seletor, como o do modo; sem «Todos os ajustes ›». (v0.88) Mais o Corte
        // de agudos e o Brilho, que sem «Todos os ajustes ›» só na gaveta se alcançam.
        const bool panic = od == juce::StringArray ("od_drive", "od_tone", "od_level", "od_hicut", "od_bright") && prop.getNumVozes() >= 2
                           && prop.getSeletor() != nullptr && prop.getSeletor2() != nullptr
                           && prop.getSeletor2()->nomes == BactoneProcessor::odDiodeNames
                           && prop.getTodosArea().isEmpty() && ! stage->getPedalDesenhado().isVisible();
        bool diodo = false;
        if (auto* s2 = prop.getSeletor2(); s2 != nullptr && s2->onEscolhe != nullptr)
        {
            s2->onEscolhe (2);
            stage->refresh ({}, {}, {}, {});
            diodo = (int) valor ("od_diode") == 2 && s2->escolhido == 2;
        }
        stage->abrePropriedades ("OCTAVER");
        auto pilula = [&] (const char* pid) -> stage::PilulaTexto*
        {
            for (int i = 0; i < prop.getNumAcoes(); ++i)
                if (prop.getAcao (i)->getComponentID() == pid)
                    return prop.getAcao (i);
            return nullptr;
        };
        // (13/12/2026) O Dry Cut saiu do Octaver: já não há o interruptor nem «Todos os ajustes ›».
        const bool interruptor = pilula ("oct_cut_on") == nullptr && pilula ("oct_up_on") == nullptr && prop.getTodosArea().isEmpty()
                                 && ! prop.getKnobIds().contains ("oct_cut_on");
        juce::StringArray acoes;
        for (int i = 0; i < prop.getNumAcoes(); ++i)
            acoes.add (prop.getAcao (i)->getComponentID() + "=" + prop.getAcao (i)->mostrado());
        std::printf ("      Octaver: pílulas [%s], botões [%s]\n", acoes.joinIntoString (",").toRawUTF8(), prop.getKnobIds().joinIntoString (",").toRawUTF8());
        stage->abrePropriedades ("PHASER");
        const auto phaser = prop.getKnobIds();
        const bool generico = phaser.contains ("phaser_rate") && phaser.contains ("phaser_depth") && phaser.contains ("phaser_fb");
        stage->abrePropriedades ("LOOPER");
        const bool looper = prop.getNumBotoesLooper() == 4 && ! stage->getPedalDesenhado().isVisible();
        std::printf ("      Gaveta: OD [%s], interruptor %d, Phaser [%s], looper %d\n", od.joinIntoString (",").toRawUTF8(), (int) interruptor,
                     phaser.joinIntoString (",").toRawUTF8(), (int) looper);
        verifica (panic && diodo && interruptor && generico && looper,
                  "gaveta: os botões da cara do pedal (Panic Attack sem BASS, MID e FREQ, com o Corte de agudos e o Brilho, díodos num seletor), Octaver sem Dry Cut, pedais sem desenho, looper");
    }

    {
        // Gravar um patch: o nome sugerido (o modelo e os pedais ligados), gravar e voltar a carregar
        // dá o mesmo som (amostra a amostra) e as mesmas filas; substituir não mexe nos outros; o
        // «•» de alterado liga e desliga; Ctrl+S abre a caixa (e no Live mode não).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::String erro;
        liga (p, "amp", 1.0f);
        p.loadNamModel (1, criaModeloNam (pastaJanela().getChildFile ("NAM").getChildFile ("brit.nam"), "Brit 59", "amp"), erro);
        liga (p, "od_on", 1.0f);
        liga (p, "delay_on", 1.0f);
        stage->refresh ({}, {}, {}, {});
        const auto sugerido = stage->nomeSugerido();
        liga (p, "od_drive", 7.5f);
        stage->removePedal ("TREMOLO");
        stage->poePedal ("SLICER");
        liga (p, "slicer_on", 1.0f);
        const bool gravou = stage->gravaPatch ("Meu som", false);
        stage->refresh ({}, {}, {}, {});
        const bool limpo = ! p.isPresetModified() && p.presets.getCurrent() == "Meu som";
        liga (p, "od_drive", 3.0f);
        stage->refresh ({}, {}, {}, {});
        const bool alterado = p.isPresetModified();
        // Outro patch, gravado como novo com o mesmo nome: fica «Meu som 2» (não estraga o outro).
        stage->gravaPatch ("Meu som", false);
        const bool numero = p.presets.getCurrent() == "Meu som 2";
        // Substituir o «Meu som 2» não mexe no «Meu som».
        liga (p, "od_drive", 1.0f);
        stage->gravaPatch ({}, true);
        auto som = [&] (const juce::String& preset)
        {
            BactoneProcessor q;
            q.setPlayConfigDetails (1, 2, sr, bloco);
            q.presets.setFolder (pastaJanela().getChildFile ("Presets"));
            q.presets.load (preset);
            q.prepareToPlay (sr, bloco);
            return std::make_pair (processaFrase (q, sr, bloco), q.getNaFila (1).joinIntoString (","));
        };
        // O som do «Meu som» carregado num processador novo é o de quando se gravou.
        BactoneProcessor ref;
        ref.setPlayConfigDetails (1, 2, sr, bloco);
        ref.presets.setFolder (pastaJanela().getChildFile ("Presets"));
        ref.loadNamModel (1, pastaJanela().getChildFile ("NAM").getChildFile ("brit.nam"), erro);
        for (const auto& [id, v] : { std::pair<const char*, float> { "amp", 1.0f }, { "od_on", 1.0f }, { "delay_on", 1.0f }, { "od_drive", 7.5f }, { "slicer_on", 1.0f } })
            liga (ref, id, v);
        ref.setNaFila ("TREMOLO", false);
        ref.setNaFila ("SLICER", true);
        ref.prepareToPlay (sr, bloco);
        const auto somRef = processaFrase (ref, sr, bloco);
        const auto [somMeu, filasMeu] = som ("Meu som");
        const auto [som2, filas2] = som ("Meu som 2");
        float dif = 1.0f;
        if (somRef.getNumSamples() == somMeu.getNumSamples())
        {
            dif = 0.0f;
            for (int ch = 0; ch < somRef.getNumChannels(); ++ch)
                for (int i = 0; i < somRef.getNumSamples(); ++i)
                    dif = juce::jmax (dif, std::abs (somRef.getSample (ch, i) - somMeu.getSample (ch, i)));
        }
        BactoneProcessor ver;
        ver.presets.setFolder (pastaJanela().getChildFile ("Presets"));
        ver.presets.load ("Meu som");
        const bool outroIntacto = std::abs (ver.params.getRawParameterValue ("od_drive")->load() - 7.5f) < 0.01f;
        ver.presets.load ("Meu som 2");
        const bool substituido = std::abs (ver.params.getRawParameterValue ("od_drive")->load() - 1.0f) < 0.01f;
        // Ctrl+S abre a caixa; no Live mode, não (e o Gravar está escondido).
        editor->keyPressed (juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 's'));
        const bool caixa = stage->getGravar() != nullptr && stage->getGravar()->getNome().getText() == stage->nomeSugerido()
                           && stage->getGravar()->getSubstituir() != nullptr;
        stage->closePanel();
        stage->setConcertMode (true);
        editor->keyPressed (juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 's'));
        const bool concerto = stage->getGravar() == nullptr && ! stage->getGravarButton().isVisible();
        stage->setConcertMode (false);
        std::printf ("      Patch: sugerido «%s»; gravou %d, limpo %d, alterado %d, número %d; recarregado %.2g, filas [%s]; outro intacto %d, substituído %d; Ctrl+S %d, Live %d\n",
                     sugerido.toRawUTF8(), (int) gravou, (int) limpo, (int) alterado, (int) numero, (double) dif, filasMeu.toRawUTF8(),
                     (int) outroIntacto, (int) substituido, (int) caixa, (int) concerto);
        verifica (sugerido == juce::String::fromUTF8 ("Brit 59 · Overdrive + Delay"), "patch: o nome sugerido é o modelo do canal e os pedais ligados");
        verifica (gravou && dif == 0.0f && filasMeu == "EQ,CHORUS,SLICER,DELAY,REVERB",
                  "patch: gravar e voltar a carregar dá o mesmo som, amostra a amostra, e os mesmos pedais nas filas");
        verifica (numero && outroIntacto && substituido, "patch: gravar como novo não estraga outro com o mesmo nome; substituir só muda esse");
        verifica (limpo && alterado, "patch: o indicador de alterado liga depois de mexer e desliga ao gravar");
        verifica (caixa && concerto, "patch: Ctrl+S abre a caixa com o nome sugerido (e Substituir num patch do utilizador); no Live mode não");
    }




    {
        // Modelos grandes (como os a sério, com centenas de KB de pesos): os metadados leem-se do
        // início ou do fim do ficheiro, sem o ler todo; sem arquitetura não é um modelo.
        auto grande = [&] (const juce::File& f, const juce::String& nome, const juce::String& tipo, int ordem)
        {
            // ordem 0: metadados no início; 1: no fim; 2: arquitetura e metadados no fim; 3: sem arquitetura
            constexpr int n = 12000;
            juce::Array<juce::var> pesos;
            pesos.add (1.0);
            for (int k = 1; k < n; ++k)
                pesos.add (0.0);
            auto* meta = new juce::DynamicObject();
            meta->setProperty ("name", nome);
            meta->setProperty ("gear_type", tipo);
            auto* config = new juce::DynamicObject();
            config->setProperty ("receptive_field", n);
            config->setProperty ("bias", false);
            auto* o = new juce::DynamicObject();
            if (ordem == 0 || ordem == 3)
                o->setProperty ("metadata", juce::var (meta));
            o->setProperty ("version", "0.5.4");
            if (ordem <= 1)
                o->setProperty ("architecture", "Linear");
            o->setProperty ("config", juce::var (config));
            o->setProperty ("weights", pesos);
            o->setProperty ("sample_rate", 48000);
            if (ordem == 1 || ordem == 2)
                o->setProperty ("metadata", juce::var (meta));
            if (ordem == 2)
                o->setProperty ("architecture", "Linear");
            f.getParentDirectory().createDirectory();
            f.replaceWithText (juce::JSON::toString (juce::var (o)));
            return f;
        };
        const auto pasta = pastaTeste.getChildFile ("Modelos grandes");
        const auto g0 = grande (pasta.getChildFile ("inicio.nam"), "Inicio", "amp", 0);
        const auto g1 = grande (pasta.getChildFile ("fim.nam"), "Fim", "amp_cab", 1);
        const auto g2 = grande (pasta.getChildFile ("tudo no fim.nam"), "Tudo no fim", "pedal", 2);
        const auto g3 = grande (pasta.getChildFile ("sem arquitetura.nam"), "Sem", "amp", 3);
        biblioteca::Modelo m;
        juce::String erro;
        const bool inicio = biblioteca::leNam (g0, m, erro) && m.nome == "Inicio" && m.cabine == biblioteca::Cabine::precisa;
        const bool fim = biblioteca::leNam (g1, m, erro) && m.nome == "Fim" && m.cabine == biblioteca::Cabine::incluida;
        const bool tudoNoFim = biblioteca::leNam (g2, m, erro) && m.nome == "Tudo no fim" && m.cabine == biblioteca::Cabine::pedal;
        const bool semArquitetura = ! biblioteca::leNam (g3, m, erro);
        std::printf ("      Modelos de %d KB: inicio %d, fim %d, tudo no fim %d, sem arquitetura recusado %d\n",
                     (int) (g0.getSize() / 1024), (int) inicio, (int) fim, (int) tudoNoFim, (int) semArquitetura);
        verifica (g0.getSize() > 40000 && inicio && fim && tudoNoFim && semArquitetura,
                  "biblioteca: lê os metadados de um modelo grande no início ou no fim, e recusa um sem arquitetura");
    }

    {
        // Biblioteca com subpastas (marca › amp › canal): as listas mostram-nas em submenus, pela
        // ordem natural, com visto no caminho até ao escolhido, e escolher carrega o ficheiro
        // certo. A escolha da cabine de um modelo numa subpasta fica no ".cabines" dessa subpasta,
        // e nada é copiado para o topo.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1140, 746);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto nam = pastaJanela().getChildFile ("NAM");
        const auto irs = pastaJanela().getChildFile ("IR");
        const auto canalBass = nam.getChildFile ("Fender").getChildFile ("Bassman 50").getChildFile ("Canal Bass");
        const auto bass2 = criaModeloNam (canalBass.getChildFile ("Bass 2.nam"), "Bass 2", "amp");
        const auto bass10 = criaModeloNam (canalBass.getChildFile ("Bass 10.nam"), "Bass 10", "amp");
        criaModeloNam (nam.getChildFile ("Fender").getChildFile ("Twin").getChildFile ("Twin.nam"), "Twin", "amp");
        const auto lynx = criaModeloNam (nam.getChildFile ("Bad Cat").getChildFile ("Lynx 50").getChildFile ("Lynx.nam"), "Lynx", "");
        criaModeloNam (nam.getChildFile ("Solto.nam"), "Solto", "amp_cab");
        juce::AudioBuffer<float> impulso (1, 2000);
        impulso.clear();
        impulso.setSample (0, 0, 0.5f);
        const auto pastaSm57 = irs.getChildFile ("Marshall").getChildFile ("1960TV").getChildFile ("SM57");
        const auto pastaMetal = irs.getChildFile (juce::String::fromUTF8 ("Vários")).getChildFile ("Metal");
        pastaSm57.createDirectory();
        pastaMetal.createDirectory();
        const auto sm57 = pastaSm57.getChildFile ("LL.wav");
        gravaWav (sm57, impulso, sr);
        gravaWav (pastaMetal.getChildFile ("A-C.wav"), impulso, sr);

        const auto lista = biblioteca::modelosNam (nam);
        juce::StringArray ordem;
        for (const auto& mo : lista)
            ordem.add (mo.nome);
        const bool listaBem = ordem.joinIntoString (",") == "Solto,Lynx,Bass 2,Bass 10,Twin"
                              && lista[2].pastas.joinIntoString ("/") == "Fender/Bassman 50/Canal Bass"
                              && biblioteca::irs (irs).size() == 2;

        // Os itens de cima de um menu (sem cabeçalhos nem separadores) e um submenu pelo nome.
        auto nomes = [] (const juce::PopupMenu& menu)
        {
            juce::StringArray n;
            for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                if (! it.getItem().isSectionHeader && ! it.getItem().isSeparator)
                    n.add (it.getItem().text);
            return n;
        };
        auto sub = [] (const juce::PopupMenu& menu, const juce::String& nome) -> const juce::PopupMenu::Item*
        {
            for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                if (it.getItem().subMenu != nullptr && it.getItem().text == nome)
                    return &it.getItem();
            return nullptr;
        };

        auto amp = stage->ampMenu (0);
        const auto topo = nomes (amp.menu);
        const auto* fender = sub (amp.menu, "Fender");
        const auto* bassman = fender != nullptr ? sub (*fender->subMenu, "Bassman 50") : nullptr;
        const auto* bass = bassman != nullptr ? sub (*bassman->subMenu, "Canal Bass") : nullptr;
        const auto doBass = bass != nullptr ? nomes (*bass->subMenu) : juce::StringArray();
        std::printf ("      Lista com pastas: %s | Canal Bass: %s\n", topo.joinIntoString (" | ").toRawUTF8(),
                     doBass.joinIntoString (" | ").toRawUTF8());
        const bool submenus = topo.indexOf ("Bad Cat") > 0 && topo.indexOf ("Bad Cat") < topo.indexOf ("Fender")
                              && topo.indexOf ("Fender") < topo.indexOf (juce::String::fromUTF8 ("Solto   -   já tem cabine"))
                              && doBass.size() == 2 && doBass[0].startsWith ("Bass 2 ") && doBass[1].startsWith ("Bass 10 ");

        amp.escolhe (opcao (amp.menu, "Bass 10"));
        const bool carregou = p.getNamModelFile (0) == bass10;
        amp = stage->ampMenu (0);
        fender = sub (amp.menu, "Fender");
        bassman = fender != nullptr ? sub (*fender->subMenu, "Bassman 50") : nullptr;
        bass = bassman != nullptr ? sub (*bassman->subMenu, "Canal Bass") : nullptr;
        const auto* badCat = sub (amp.menu, "Bad Cat");
        const bool vistos = fender != nullptr && fender->isTicked && bassman != nullptr && bassman->isTicked && bass != nullptr
                            && bass->isTicked && badCat != nullptr && ! badCat->isTicked && marcada (amp.menu, "Bass 10")
                            && opcao (amp.menu, "noutra pasta") == 0;

        // A cabine de um modelo numa subpasta: a escolha fica ao lado dele, sem cópia no topo.
        stage->ampMenu (1).escolhe (opcao (stage->ampMenu (1).menu, "Lynx"));
        stage->ampMenu (1).escolhe (20);   // "Já tem cabine"
        const bool cabineNaSubpasta = p.getNamModelFile (1) == lynx && p.cabinetSkipped (1)
                                      && lynx.getParentDirectory().getChildFile (".cabines").existsAsFile()
                                      && ! nam.getChildFile (".cabines").exists() && ! nam.getChildFile ("Lynx.nam").exists();

        // Importar (ou arrastar) um ficheiro que já está numa subpasta não o copia para o topo.
        juce::String erro;
        const auto mesmo = biblioteca::importa (bass2, nam, erro);
        stage->importFiles (juce::StringArray (bass2.getFullPathName()), 2);
        const bool semCopia = mesmo == bass2 && p.getNamModelFile (2) == bass2 && ! nam.getChildFile ("Bass 2.nam").exists();

        // A lista da cabine com as pastas das IR.
        auto cab = stage->cabMenu();
        const auto topoCab = nomes (cab.menu);
        cab.escolhe (opcao (cab.menu, "LL"));
        const auto cabDepois = stage->cabMenu();   // guardado: o submenu aponta para dentro dele
        const auto* marshall = sub (cabDepois.menu, "Marshall");
        const bool cabBem = topoCab.indexOf ("Marshall") >= 0 && topoCab.indexOf ("Marshall") < topoCab.indexOf (juce::String::fromUTF8 ("Vários"))
                            && p.getImpulseResponseFile ((int) p.params.getRawParameterValue ("amp")->load()) == sm57
                            && marshall != nullptr && marshall->isTicked;

        // As setas ‹ › do visor (e as teclas cima/baixo): pela ordem da lista, com volta ao princípio.
        {
            const auto twin = nam.getChildFile ("Fender").getChildFile ("Twin").getChildFile ("Twin.nam");
            const auto solto = nam.getChildFile ("Solto.nam");
            juce::StringArray passos;
            auto passa = [&] (int dir)
            {
                stage->stepNamModel (0, dir);
                const auto [pos, total] = stage->namPosition (0);
                passos.add (p.getNamModelFile (0).getFileNameWithoutExtension() + " " + juce::String (pos) + "/" + juce::String (total));
                return p.getNamModelFile (0);
            };
            // O canal 0 está no Bass 10 (escolhido acima).
            const bool seguinte = passa (1) == twin && passa (1) == solto && passa (1) == lynx;   // no fim volta ao princípio
            const bool anterior = passa (-1) == solto;
            p.clearNamModel (0);
            const bool semModelo = stage->namPosition (0).first == 0 && passa (-1) == solto;   // sem modelo, o -1 vai ao último
            p.clearNamModel (0);
            const bool semModeloFrente = passa (1) == lynx;
            stage->ampMenu (0).escolhe (opcao (stage->ampMenu (0).menu, "Bass 10"));
            std::printf ("      Setas do NAM: %s\n", passos.joinIntoString (" > ").toRawUTF8());
            verifica (seguinte && anterior && semModelo && semModeloFrente && stage->namPosition (0) == std::make_pair (3, 5),
                      "Palco (setas do NAM): o seguinte e o anterior pela ordem da lista, com volta ao princípio");
        }

        // A barra de navegação: pasta seguinte/anterior, favoritos e A/B.
        {
            const auto twin = nam.getChildFile ("Fender").getChildFile ("Twin").getChildFile ("Twin.nam");
            const auto solto = nam.getChildFile ("Solto.nam");
            auto atual = [&] { return p.getNamModelFile (0); };
            // O canal 0 está no Bass 10 (Fender / Bassman 50 / Canal Bass).
            stage->stepNamFolder (0, 1);
            const bool p1 = atual() == twin;
            stage->stepNamFolder (0, 1);
            const bool p2 = atual() == solto;
            stage->stepNamFolder (0, 1);
            const bool p3 = atual() == lynx;                       // volta ao princípio
            stage->stepNamFolder (0, -1);
            const bool p4 = atual() == solto;
            stage->stepNamFolder (0, -1);
            stage->stepNamFolder (0, -1);
            const bool p5 = atual() == bass2;                      // para trás: o primeiro da pasta, não o último

            // Favoritos: marca dois e anda entre eles.
            biblioteca::gravaLista (nam, ".favoritos", {});
            const bool semFavoritos = ! stage->stepNamFavourite (0, 1);
            stage->toggleNamFavourite (0);                         // Bass 2
            stage->stepNamModel (0, 1);
            stage->stepNamModel (0, 1);                            // Twin
            stage->toggleNamFavourite (0);
            stage->stepNamFavourite (0, 1);
            const bool f1 = atual() == bass2;
            stage->stepNamFavourite (0, 1);
            const bool f2 = atual() == twin;
            stage->toggleNamFavourite (0);                         // desmarca o Twin
            const bool f3 = biblioteca::leLista (nam, ".favoritos").size() == 1;
            biblioteca::gravaLista (nam, ".favoritos", {});

            // A/B: volta ao de antes, e outra vez ao de agora.
            stage->ampMenu (0).escolhe (opcao (stage->ampMenu (0).menu, "Lynx"));
            stage->ampMenu (0).escolhe (opcao (stage->ampMenu (0).menu, "Bass 10"));
            stage->swapNamPrevious (0);
            const bool a1 = atual() == lynx;
            stage->swapNamPrevious (0);
            const bool a2 = atual() == bass10;
            // Os gatilhos do MIDI learn: "nam_next" e "nam_prev" a 1 passam o modelo e voltam a 0.
            liga (p, "nam_next", 1.0f);
            stage->refresh ({}, {}, {}, {});
            const bool g1 = atual() == twin && p.params.getRawParameterValue ("nam_next")->load() < 0.5f;
            liga (p, "nam_prev", 1.0f);
            stage->refresh ({}, {}, {}, {});
            stage->refresh ({}, {}, {}, {});   // um toque, um passo: o segundo refresh não anda mais
            const bool g2 = atual() == bass10 && p.params.getRawParameterValue ("nam_prev")->load() < 0.5f;
            std::printf ("      Gatilhos MIDI do NAM: seguinte %d, anterior %d\n", (int) g1, (int) g2);
            verifica (g1 && g2, "Palco (MIDI): os gatilhos do modelo seguinte e anterior mudam o modelo e repõem-se");
            std::printf ("      Barra do NAM: pastas %d%d%d%d%d, favoritos %d%d%d%d, A/B %d%d\n", (int) p1, (int) p2, (int) p3, (int) p4, (int) p5,
                         (int) semFavoritos, (int) f1, (int) f2, (int) f3, (int) a1, (int) a2);
            verifica (p1 && p2 && p3 && p4 && p5, "Palco (barra do NAM): pasta seguinte e anterior vão ao primeiro modelo de cada pasta, com volta");
            verifica (semFavoritos && f1 && f2 && f3, "Palco (barra do NAM): marcar favoritos e andar só entre eles");
            verifica (a1 && a2, "Palco (barra do NAM): o A/B troca entre o modelo de agora e o de antes");
        }

        // A lista dos modelos em ecrã inteiro: pastas, procura ao escrever, um toque carrega, ★.
        {
            stage->openNamPanel (0);
            auto* lista = stage->getNamPanel();
            bool listaBem = lista != nullptr;
            juce::String resumo;
            if (lista != nullptr)
            {
                const auto pastasN = lista->folderNames();
                const bool fechadas = ! lista->foldersOpen();   // as pastas abrem recolhidas
                // Os filtros por botão (CLEAN, CRUNCH, LEAD, PEDAIS): abre no do canal (o Clean).
                const int filtroInicial = lista->filter(), comFiltro = lista->numRows();
                lista->setFilter (-1);
                const int semFiltro = lista->numRows();
                lista->setFilter (3);
                const int pedais = lista->numRows();
                lista->setFilter (0);
                const int soClean = lista->numRows();
                lista->setFilter (-1);
                lista->selectFolder (0);
                const int todos = lista->numRows();
                lista->setSearch ("bass");
                const int doBass = lista->numRows();
                lista->setSearch ("fender twin");
                const int doTwin = lista->numRows();
                lista->chooseRow (0, false);
                const bool carregouTwin = p.getNamModelFile (0).getFileName() == "Twin.nam";
                lista->toggleFavourite (0);
                const bool favorito = lista->isFavourite (p.getNamModelFile (0))
                                      && biblioteca::leLista (nam, ".favoritos").contains (p.getNamModelFile (0));
                lista->setSearch ({});
                lista->selectFolder (1);
                const int favoritos = lista->numRows();
                lista->toggleFavourite (0);
                lista->selectFolder (pastasN.indexOf ("Fender / Bassman 50"));
                const int naPasta = lista->numRows();
                resumo << "pastas " << pastasN.joinIntoString (", ") << "; todos " << todos << ", bass " << doBass
                       << ", twin " << doTwin << ", favoritos " << favoritos << ", na pasta Bassman " << naPasta;
                listaBem = todos == 5 && doBass == 2 && doTwin == 1 && carregouTwin && favorito && favoritos == 1 && naPasta == 2
                           && pastasN[0] == "Todos" && pastasN.contains ("Fender / Bassman 50 / Canal Bass")
                           && pastasN[3] == "Clean" && pastasN[4] == "Crunch" && pastasN[5] == "Lead";
                // As categorias: somam todos; mudar a de um modelo (como no menu) muda as contas.
                using biblioteca::Categoria;
                const int nl = lista->categoryCount (Categoria::limpo), nc = lista->categoryCount (Categoria::crunch),
                          nd = lista->categoryCount (Categoria::distorcido);
                verifica (filtroInicial == 0 && comFiltro == nl && soClean == nl && semFiltro == 5 && pedais == 0,
                          "lista dos NAM: os botões CLEAN, CRUNCH, LEAD e PEDAIS filtram, e abre no do canal");
                lista->selectFolder (3);
                const int naLimpo = lista->numRows();
                lista->selectFolder (0);
                const auto antes = lista->rowCategory (0);
                const auto outra = antes == Categoria::distorcido ? Categoria::limpo : Categoria::distorcido;
                lista->setRowCategory (0, outra);
                const bool mudou = lista->rowCategory (0) == outra && lista->categoryCount (outra) == (outra == Categoria::limpo ? nl : nd) + 1;
                lista->setRowCategory (0, Categoria::automatica);
                const bool voltou = lista->rowCategory (0) == antes && ! nam.getChildFile (".categorias").exists();
                // As pastas não se veem na lista: só as seis linhas fixas.
                const bool semPastas = lista->folderRows() == 6;
                resumo << "; limpo " << nl << ", crunch " << nc << ", distorcido " << nd;
                listaBem = listaBem && nl + nc + nd == todos && naLimpo == nl && mudou && voltou && fechadas && semPastas;
            }
            stage->closePanel();
            std::printf ("      Lista dos modelos: %s\n", resumo.toRawUTF8());
            verifica (listaBem && stage->getNamPanel() == nullptr,
                      "Palco (lista dos modelos): pastas, procura ao escrever, um toque carrega, ★ favoritos");
            stage->ampMenu (0).escolhe (opcao (stage->ampMenu (0).menu, "Bass 10"));
        }

        std::printf ("      Subpastas: lista %d, submenus %d, carregou %d, vistos %d, cabine na subpasta %d, sem copia %d, cabine %d\n",
                     (int) listaBem, (int) submenus, (int) carregou, (int) vistos, (int) cabineNaSubpasta, (int) semCopia, (int) cabBem);
        verifica (listaBem && submenus && carregou && vistos,
                  "Palco (listas): as subpastas da biblioteca aparecem em submenus, pela ordem natural, com visto no caminho do escolhido");
        verifica (cabineNaSubpasta && semCopia,
                  "biblioteca: um modelo numa subpasta é da biblioteca (a escolha da cabine fica ao lado dele, nada é copiado para o topo)");
        verifica (cabBem, "Palco (listas): a da cabine mostra as pastas das IR e escolhe a IR certa");
    }






    {
        // As teclas de atalho seguem as zonas: Q a U os pedais em frente, A a G os do loop (mais o H do
        // EQ paramétrico, que é o primeiro do loop mas chegou depois), C V B o synth e o looper. Cada
        // tecla liga o seu pedal (o EQ também), mesmo tirado da fila.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto tecla = [&] (char c) { return stage->handleKey (juce::KeyPress (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c), {}, (juce::juce_wchar) c)); };

        juce::String mapa;
        for (auto* id : { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "EQ", "PARAM EQ", "CHORUS", "TREMOLO",
                          "DELAY", "REVERB", "SINTETIZADOR", "ARPEJO", "LOOPER", "AUTO-WAH", "PITCH", "FLANGER", "SLICER" })
            mapa << juce::String::charToString (stage::StageView::teclaDe (id));
        std::printf ("      Teclas dos pedais: %s\n", mapa.toRawUTF8());

        bool ligam = true;
        for (const auto& [c, id] : std::initializer_list<std::pair<char, const char*>> {
                 { 'q', "comp_on" }, { 'r', "od_on" }, { 't', "boost_on" }, { 'a', "geq_on" }, { 's', "chorus_on" },
                 { 'd', "trem_on" }, { 'f', "delay_on" }, { 'g', "reverb_on" }, { 'c', "synth_on" }, { 'v', "arp_on" },
                 { 'y', "phaser_on" }, { 'u', "univibe_on" }, { 'h', "peq_on" }, { 'i', "awah_on" }, { 'o', "pitch_on" },
                 { 'j', "flanger_on" }, { 'k', "slicer_on" } })
        {
            const float antes = valor (id);
            ligam = ligam && tecla (c) && valor (id) != antes;
        }
        stage->removePedal ("OVERDRIVE");   // tira-o da fila e desliga-o
        const bool tiradoLiga = valor ("od_on") < 0.5f && tecla ('r') && valor ("od_on") > 0.5f;
        const bool outras = ! tecla ('l') && ! tecla ('p') && stage->teclaDe ("AMP") == 0 && stage->teclaDe ("GATE") == 0;
        verifica (mapa == "QWERTYUAHSDFGCVBIOJK" && ligam && tiradoLiga && outras,
                  "Palco: as teclas seguem as zonas (Q-U e I O em frente, A-H e J K no loop, C V B synth e looper) e ligam o pedal, mesmo tirado da fila");

    }


    {
        // v0.34: a ajuda dentro do programa. Cada painel AJUSTAR tem o «?» com texto nas duas
        // línguas (2 a 5 frases), e cada parâmetro à vista tem a sua descrição (também no rato).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::StringArray faltam;
        bool frasesCertas = true, temInterrogacao = true, caixaAbre = true, tooltips = true;
        auto frases = [] (const juce::String& t)
        {
            int n = 0;
            for (int i = 0; i < t.length(); ++i)
                if ((t[i] == '.' || t[i] == '?' || t[i] == '!') && (i + 1 == t.length() || t[i + 1] == ' ' || t[i + 1] == ')'))
                    ++n;
            return n;
        };
        const auto chaves = stage->getPanelKeys();
        for (const auto& chave : chaves)
        {
            stage->openPanel (chave);
            auto* painel = stage->getPanel();
            if (painel == nullptr)
            {
                faltam.add ("painel " + chave + " (não abre)");
                continue;
            }
            for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
            {
                const auto t = ajuda::painel (chave, l);
                if (t.isEmpty())
                    faltam.add ("painel " + chave + " (" + lingua::codigo (l) + ")");
                else if (frases (t) < 1 || frases (t) > 5)
                {
                    frasesCertas = false;
                    std::printf ("      Ajuda de %s (%s): %d frases\n", chave.toRawUTF8(), lingua::codigo (l).toRawUTF8(), frases (t));
                }
            }
            for (const auto& id : painel->getParamIds())
                for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
                    if (ajuda::parametro (id, l).isEmpty())
                        faltam.addIfNotAlreadyThere (id + " (" + lingua::codigo (l) + ")");
            temInterrogacao = temInterrogacao && ! painel->getAjudaArea().isEmpty() && painel->getAjudaArea().getRight() <= 1400;
            for (int i = 0; i < painel->getNumCards(); ++i)
                tooltips = tooltips && painel->getCard (i)->getTooltip().isNotEmpty();
            painel->abreAjuda();
            caixaAbre = caixaAbre && painel->getCaixaAjuda() != nullptr && painel->getCaixaAjuda()->isVisible();
            painel->fechaAjuda();
            stage->closePanel();
        }
        std::printf ("      Ajuda: %d painéis; sem texto: %s\n", chaves.size(), faltam.isEmpty() ? "nenhum" : faltam.joinIntoString (", ").toRawUTF8());
        verifica (faltam.isEmpty(), "ajuda: todos os painéis e todos os parâmetros à vista têm texto em português e em inglês");
        verifica (frasesCertas, "ajuda: o texto de cada painel tem de 1 a 5 frases");
        verifica (temInterrogacao && caixaAbre, "ajuda: cada painel tem o «?» no cabeçalho, e tocar-lhe abre a caixa da ajuda");
        verifica (tooltips, "ajuda: cada botão dos painéis mostra a sua descrição ao passar o rato");
    }

    {
        // v0.34: a poupança de CPU. Um preset pesado (overdrive Clássico e fuzz na Qualidade Máxima,
        // reverb de mola, delay de fita, chorus), com e sem a poupança.
        const std::vector<std::pair<const char*, float>> pesado = {
            { "od_on", 1.0f }, { "od_voice", 3.0f }, { "od_quality", 2.0f }, { "fuzz_on", 1.0f }, { "fuzz_quality", 2.0f },
            { "reverb_on", 1.0f }, { "reverb_type", 3.0f }, { "delay_on", 1.0f }, { "delay_age", 100.0f }, { "chorus_on", 1.0f } };
        auto prepara = [&] (BactoneProcessor& p, bool poupanca)
        {
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (auto& [id, v] : pesado)
                liga (p, id, v);
            p.setPoupanca (poupanca);
            p.prepareToPlay (sr, bloco);
        };
        auto mic = [&] (bool poupanca)
        {
            double melhor = 1.0e9;
            for (int vez = 0; vez < 3; ++vez)
            {
                BactoneProcessor p;
                prepara (p, poupanca);
                processaFrase (p, sr, bloco);   // aquece
                const auto inicio = juce::Time::getHighResolutionTicks();
                processaFrase (p, sr, bloco);
                const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
                melhor = juce::jmin (melhor, s / std::ceil (6.0 * sr / bloco) * 1.0e6);
            }
            return melhor;
        };
        const double sem = mic (false), com = mic (true);
        const double menos = 100.0 * (1.0 - com / sem);
        std::printf ("      Poupança de CPU, preset pesado: %.1f us -> %.1f us por bloco de 256 (%.0f %% menos)\n", sem, com, menos);
        verificaTempo (menos >= 30.0, "poupança de CPU: num preset pesado o processBlock gasta pelo menos 30 % menos");

        // Desligada (também depois de a ligar e desligar), o som é o de sempre, amostra a amostra.
        BactoneProcessor a, b, c;
        prepara (a, false);
        b.setPoupanca (true);
        prepara (b, false);
        prepara (c, true);
        const auto sa = processaFrase (a, sr, bloco), sb = processaFrase (b, sr, bloco), sc = processaFrase (c, sr, bloco);
        bool iguais = sa.getNumSamples() == sb.getNumSamples();
        for (int ch = 0; ch < sa.getNumChannels() && iguais; ++ch)
            for (int i = 0; i < sa.getNumSamples() && iguais; ++i)
                iguais = sa.getSample (ch, i) == sb.getSample (ch, i);
        verifica (iguais, "poupança de CPU: desligada, o som fica igual amostra a amostra");
        bool valido = true;
        for (int ch = 0; ch < sc.getNumChannels(); ++ch)
            for (int i = 0; i < sc.getNumSamples(); ++i)
                valido = valido && std::isfinite (sc.getSample (ch, i)) && std::abs (sc.getSample (ch, i)) < 2.0f;
        const double va = sintetica::volumeK (sa, 0, sr), vc = sintetica::volumeK (sc, 0, sr);
        std::printf ("      Poupança de CPU: volume %.2f -> %.2f LUFS aprox.; latência %d -> %d amostras\n", va, vc, a.getLatencySamples(), c.getLatencySamples());
        verifica (valido && std::abs (va - vc) < 1.0, "poupança de CPU: ligada, o som continua válido e com o mesmo volume (±1 dB)");
        a.setPoupanca (true);
        const int latLigada = a.getLatencySamples();
        a.setPoupanca (false);
        verifica (latLigada == c.getLatencySamples() && a.getLatencySamples() == b.getLatencySamples() && latLigada < a.getLatencySamples(),
                  "poupança de CPU: a latência dita ao anfitrião acompanha a Qualidade efetiva");

       #if TONEDRAW_CONTA_RESERVAS
        {
            // A ligar e desligar entre blocos: o processBlock não reserva memória.
            BactoneProcessor p;
            prepara (p, false);
            const auto frase = sintetica::frase (sr);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int pos = 0, k = 0; pos + bloco <= frase.getNumSamples(); pos += bloco, ++k)
            {
                if (k % 50 == 0)
                    p.setPoupanca (! p.getPoupanca());
                buf.clear();
                buf.copyFrom (0, 0, frase, 0, pos, bloco);
                if (k == 20)
                    reservasFeitas = 0;
                contaReservas = k >= 20;
                p.processBlock (buf, midi);
                contaReservas = false;
            }
            verifica (reservasFeitas == 0, "poupança de CPU: ligar e desligar a tocar não reserva memória na thread de áudio");
        }
       #endif
    }

    {
        // A poupança no Palco: no menu Estilo, guardada no Palco.json (não no preset), o CPU do
        // cabeçalho diz «POUPANÇA», o estroboscópio a 30 imagens, e a sugestão uma vez só.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const bool deOrigem = ! stage->getPoupanca() && ! p.getPoupanca();
        stage->setPoupanca (true);
        const auto guardado = disposicao::Disposicao::le (pastaJanela().getChildFile ("Palco.json"));
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        const bool noEstado = estado.toString().contains ("poupanca");
        stage->refresh (tuner::Reading(), {}, {}, {});
        const bool fps = stage->getTunerOverlay().getFps() == 30;
        verifica (deOrigem && p.getPoupanca() && guardado.poupanca && ! noEstado && fps,
                  "poupança de CPU: vem desligada, liga-se no Palco, fica no Palco.json (não no preset) e o estroboscópio abranda");
        stage->setPoupanca (false);
        int sugestoes = 0;
        stage->onSugerePoupanca = [&sugestoes] { ++sugestoes; };
        for (int k = 0; k < 39; ++k)
            stage->notaCarga (0.9f);
        const bool antesNao = sugestoes == 0;
        stage->notaCarga (0.5f);   // uma descida recomeça a conta
        for (int k = 0; k < 120; ++k)
            stage->notaCarga (0.9f);
        verifica (antesNao && sugestoes == 1 && disposicao::Disposicao::le (pastaJanela().getChildFile ("Palco.json")).poupancaSugerida,
                  "poupança de CPU: com o CPU acima de 80 % durante 40 leituras seguidas sugere-a, uma vez só");
    }




    {
        // v0.29: "Ligar a guitarra", a lista da primeira vez (só no programa: aqui com uma placa a fingir).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto pastaLista = pastaJanela().getChildFile ("Primeira vez");
        pastaLista.createDirectory();
        const auto ficheiroLista = pastaLista.getChildFile ("PrimeiraVez.txt");
        stage->setChecklistFile (ficheiroLista);
        const auto vazia = pastaLista.getChildFile ("NAM vazio");
        vazia.createDirectory();
        stage->setLibraryFolders (vazia, pastaLista.getChildFile ("IR vazio"));
        stage::PrimeiraVez::Placa placa;
        stage->estadoDaPlaca = [&] { return placa; };
        stage->setAudioSettingsAction ([] {});
        const bool semPlugin = stage->getChecklist() == nullptr;
        stage->verificaPrimeiraVez (1.0);   // a primeira vez: abre sozinha
        auto* lista = stage->getChecklist();
        bool bem = lista != nullptr;
        juce::String resumo;
        if (lista != nullptr)
        {
            using L = stage::PrimeiraVez;
            const bool nadaFeito = ! lista->feito (L::ligar) && ! lista->feito (L::escolher) && ! lista->feito (L::latencia)
                                   && ! lista->feito (L::som) && lista->estadoDaEntrada() == 0;
            // A placa aparece: ASIO, com entradas e saídas, 8 ms.
            placa.escolhida = true;
            placa.nome = "Placa de teste";
            placa.tipo = "Windows Audio";
            placa.haAsio = true;
            placa.entradas = 1;
            placa.saidas = 2;
            placa.latenciaMs = 25.0;
            lista->atualiza();
            const bool pedeAsio = lista->feito (L::ligar) && ! lista->feito (L::escolher) && lista->ajuda (L::escolher).contains ("ASIO")
                                  && ! lista->feito (L::latencia) && lista->ajuda (L::latencia).contains ("buffer");
            placa.tipo = "ASIO";
            placa.latenciaMs = 8.0;
            lista->atualiza();
            const bool asio = lista->feito (L::escolher) && lista->feito (L::latencia);
            // O som de teste e o "Ouço bem".
            if (auto* t = lista->botao (L::ouvir, 0))
                t->onClick();
            juce::AudioBuffer<float> buf (2, bloco * 20);
            buf.clear();
            juce::MidiBuffer midi;
            for (int pos = 0; pos < buf.getNumSamples(); pos += bloco)
            {
                juce::AudioBuffer<float> blocoDeSom (buf.getArrayOfWritePointers(), 2, pos, bloco);
                p.processBlock (blocoDeSom, midi);
            }
            const float pico = buf.getMagnitude (0, 0, buf.getNumSamples());
            const bool somDeTeste = pico > 0.01f && pico < 0.2f;   // baixo: -20 dBFS
            if (auto* o = lista->botao (L::ouvir, 1))
                o->onClick();
            const bool ouve = lista->feito (L::ouvir);
            // Sem modelos na biblioteca: explica o tone3000.com e como os trazer; com um modelo num canal, feito.
            const bool explica = lista->botao (L::som, 0) != nullptr && lista->ajuda (L::som).contains ("tone3000.com")
                                 && lista->ajuda (L::som).contains (".nam") && lista->botao (L::som, 1) != nullptr;
            juce::String erro;
            p.loadNamModel (0, criaModeloNam (pastaLista.getChildFile ("m.nam"), "M", "amp"), erro);
            lista->atualiza();
            const bool comSom = lista->feito (L::som);
            // «Não mostrar outra vez»: fecha e fica escrito.
            if (auto* b = dynamic_cast<juce::Button*> (lista->getChildComponent (lista->getNumChildComponents() - 1)))
                b->onClick();
            const bool fechou = stage->getChecklist() == nullptr && ficheiroLista.loadFileAsString().trim() == "nao-mostrar";
            stage->verificaPrimeiraVez (60.0);
            const bool naoVolta = stage->getChecklist() == nullptr;
            resumo << "nada " << (int) nadaFeito << ", asio " << (int) pedeAsio << (int) asio << ", teste " << pico << ", ouve " << (int) ouve
                   << ", explica " << (int) explica << ", som " << (int) comSom << ", fechou " << (int) fechou << ", não volta " << (int) naoVolta;
            bem = bem && semPlugin && nadaFeito && pedeAsio && asio && somDeTeste && ouve && explica && comSom && fechou && naoVolta;
        }
        std::printf ("      Ligar a guitarra: %s\n", resumo.toRawUTF8());
        verifica (bem, "Ligar a guitarra: abre na primeira vez, os passos ficam feitos com a placa, o som de teste, o modelo; «Não mostrar» fica");
    }

    {
        // v0.93: a janela das novidades na primeira vez que o programa arranca depois de uma atualização.
        // Instalação nova: nada; vinda de uma versão antes da janela (sem marca, a lista já vista): as
        // desta versão; vinda da 0.91: as da 0.92 e desta; depois disso não volta.
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste novidades");   // (o abreEditor apaga a pastaJanela)
        pasta.deleteRecursively();
        pasta.createDirectory();
        const auto lista = pasta.getChildFile ("PrimeiraVez.txt");
        const auto marca = pasta.getChildFile ("Novidades.txt");
        const juce::String atual (JucePlugin_VersionString);
        auto corre = [&] (juce::String& titulo)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            auto editor = abreEditor (p);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            stage->setChecklistFile (lista);
            int vezes = 0;
            stage->onNovidades = [&] (const juce::String& t, const juce::String&) { titulo = t; ++vezes; };
            stage->verificaNovidades();
            stage->verificaNovidades();   // a segunda chamada não faz nada
            return std::make_pair (vezes, stage->getUltimasNovidades());
        };
        juce::String t1, t2, t3, t4;
        const auto nova = corre (t1);
        const bool novaNada = nova.first == 0 && marca.loadFileAsString().trim() == atual;
        marca.deleteFile();
        lista.replaceWithText ("feito");
        const auto antiga = corre (t2);
        const bool soEsta = antiga.first == 1 && antiga.second.contains (novidades::lista().front().versao)
                            && ! antiga.second.contains (juce::String::fromUTF8 ("Versão 0.92")) && ! antiga.second.contains ("Version 0.92") && t2.contains (novidades::lista().front().versao);
        marca.replaceWithText ("0.91");
        const auto duas = corre (t3);
        const bool duasVersoes = duas.first == 1 && duas.second.contains ("0.92") && duas.second.contains (novidades::lista().front().versao)
                                 && ! duas.second.contains ("0.91\n");
        const auto depois = corre (t4);
        const bool naoVolta = depois.first == 0;
        const bool entrada = novidades::compara (novidades::lista().front().versao, atual) == 0
                             && novidades::compara ("0.92", "0.93.0") < 0 && novidades::compara ("0.93", "0.93.0") == 0;
        std::printf ("      Novidades: instalação nova %d, sem marca %d (%s), da 0.91 %d, não volta %d, entrada desta versão %d\n",
                     (int) novaNada, (int) soEsta, t2.toRawUTF8(), (int) duasVersoes, (int) naoVolta, (int) entrada);
        verifica (novaNada && soEsta && duasVersoes && naoVolta && entrada,
                  "novidades (v0.93): a janela aparece uma vez depois de cada atualização, com as versões novas; a versão atual tem a sua entrada");
        pasta.deleteRecursively();
    }

    {
        // As teclas 4, 5 e 6 do teclado, seguradas, tocam as do Octaver (abaixo, corte, acima); a
        // repetição automática do teclado (a mesma tecla outra vez, sem a largar) não conta. (O ecrã
        // novo já não tem as teclas no mosaico do Octaver: ficam o teclado e o MIDI.)
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto numero = [&] (char c) { return stage->handleKey (juce::KeyPress (c, {}, (juce::juce_wchar) c)); };
        bool emBaixo = true;
        auto ve = [&] { stage->checkHeldKeys ([&] (int) { return emBaixo; }); };
        numero ('6');
        numero ('6');
        ve();
        const bool seisSegura = valor ("oct_up_on") > 0.5f;
        emBaixo = false;
        ve();
        const bool seisLargou = valor ("oct_up_on") < 0.5f;
        emBaixo = true;
        numero ('5');
        const bool cinco = valor ("oct_cut_on") > 0.5f;
        emBaixo = false;
        ve();
        const bool cincoLargou = valor ("oct_cut_on") < 0.5f;
        // No modo concerto também.
        stage->setConcertMode (true);
        emBaixo = true;
        numero ('5');
        const bool concerto = valor ("oct_cut_on") > 0.5f;
        emBaixo = false;
        ve();
        stage->setConcertMode (false);
        verifica (seisSegura && seisLargou && cinco && cincoLargou && concerto,
                  "Palco: as teclas 4, 5 e 6 do teclado tocam as do Octaver enquanto se seguram (a repetição do teclado não conta; também no Live mode)");
    }

    {
        // A lista do amp com uma biblioteca grande: procurar por palavras (sem maiúsculas nem
        // acentos), os últimos usados no topo e os favoritos.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto nam = pastaJanela().getChildFile ("NAM");
        criaModeloNam (nam.getChildFile ("Marshall").getChildFile ("Plexi 1959.nam"), "Plexi 1959", "amp", "Marshall");
        criaModeloNam (nam.getChildFile ("Peavey").getChildFile ("5150 Lead.nam"), "5150 Lead", "amp", "Peavey");
        criaModeloNam (nam.getChildFile ("Fender").getChildFile ("Twin Reverb Clássico.nam"), juce::String::fromUTF8 ("Twin Reverb Clássico"), "amp", "Fender");

        const bool temProcurar = opcao (stage->ampMenu (0).menu, "Procurar um modelo") == 12
                                 && opcao (stage->ampMenu (0).menu, "Mais modelos gratuitos em tone3000.com") == 14;
        auto procura = stage->searchMenu (0, "PLEXI marshall");
        const auto achados = opcoes (procura.menu);
        const bool soPlexi = achados.joinIntoString ("\n").contains ("Plexi 1959") && ! achados.joinIntoString ("\n").contains ("5150");
        const bool acentos = opcoes (stage->searchMenu (0, "classico").menu).joinIntoString ("\n").contains ("Twin Reverb");
        const bool nada = opcoes (stage->searchMenu (0, "xyz").menu).joinIntoString ("\n").contains ("Nenhum modelo");
        procura.escolhe (opcao (procura.menu, "Plexi 1959"));
        const bool carregou = p.getNamModelName (0) == "Plexi 1959";

        // Carregar outro pela lista: os dois ficam nos últimos usados, o mais recente primeiro.
        auto lista = stage->ampMenu (0);
        lista.escolhe (opcao (lista.menu, "5150 Lead"));
        const auto comRecentes = opcoes (stage->ampMenu (0).menu).joinIntoString ("\n");
        const bool recentes = comRecentes.contains (juce::String::fromUTF8 ("6000*:5150 Lead")) && comRecentes.contains ("6001:Plexi 1959");

        // Juntar o 5150 aos favoritos: aparece em FAVORITOS, e a opção passa a tirá-lo.
        lista = stage->ampMenu (0);
        lista.escolhe (opcao (lista.menu, "Juntar aos favoritos"));
        const auto comFavorito = opcoes (stage->ampMenu (0).menu).joinIntoString ("\n");
        const bool favorito = comFavorito.contains ("5000*:5150 Lead") && comFavorito.contains ("Tirar dos favoritos: 5150 Lead")
                              && pastaJanela().getChildFile ("NAM").getChildFile (".favoritos").loadFileAsString().contains ("Peavey/5150 Lead.nam");
        lista = stage->ampMenu (0);
        lista.escolhe (opcao (lista.menu, "Tirar dos favoritos"));
        const bool tirou = ! opcoes (stage->ampMenu (0).menu).joinIntoString ("\n").contains ("5000");

        std::printf ("      Lista do amp, procurar \"PLEXI marshall\": %s\n", achados.joinIntoString (" | ").toRawUTF8());
        verifica (temProcurar && soPlexi && acentos && nada && carregou,
                  "Palco: procurar modelos por palavras (sem maiúsculas nem acentos) e escolher um dos resultados");
        verifica (recentes && favorito && tirou, "Palco: a lista do amp mostra os últimos usados e os favoritos (juntar e tirar)");
    }

    {
        // A placa de som (as definições de áudio): no menu Estilo, só com a ação (que o editor só dá
        // no programa); escolher chama-a. «Ligar a guitarra» também lá, só com o estado da placa.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto semPlaca = opcoes (stage->styleMenu().menu).joinIntoString ("\n");
        int aberturas = 0;
        stage->setAudioSettingsAction ([&] { ++aberturas; });
        const auto menu = stage->styleMenu();
        const auto texto = opcoes (menu.menu).joinIntoString ("\n");
        menu.escolhe (stage::StageView::idDaPlaca);
        verifica (! semPlaca.contains ("Placa de som") && texto.contains ("Placa de som") && aberturas == 1 && ! texto.contains ("Ligar a guitarra"),
                  "Palco: «Placa de som…» no menu Estilo abre as definições de áudio (só no programa)");
    }

    {
        // O amp sem avisos quando está tudo bem escolhido: um modelo que precisa de cabine, com a
        // cabine ligada e uma IR. Sem a IR, o aviso aparece na grelha (e só lá); um modelo que já
        // tem cabine também não dá aviso nenhum.
        const auto pasta = pastaTeste.getChildFile ("amp sem avisos");
        pasta.createDirectory();
        const auto amp = criaModeloNam (pasta.getChildFile ("amp.nam"), "Amp", "amp");
        const auto rig = criaModeloNam (pasta.getChildFile ("rig.nam"), "Rig", "amp_cab");
        juce::AudioBuffer<float> impulso (1, 256);
        impulso.clear();
        impulso.setSample (0, 0, 0.5f);
        const auto irFile = pasta.getChildFile ("ir.wav");
        gravaWav (irFile, impulso, sr);

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "cab", 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::String e;
        p.loadNamModel (0, amp, e);
        auto editor = abreEditor (p);
        editor->setSize (1140, 746);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto* combo = stage->getAmpCombo();
        auto avisos = [&]
        {
            stage->refresh ({}, {}, {}, {});
            return stage->getCabCard().getAviso() + "|" + combo->modelChip.getTag();
        };
        const auto semIr = avisos();
        p.loadImpulseResponse (0, irFile);
        const auto tudoCerto = avisos();
        p.loadNamModel (0, rig, e);
        const auto comCabine = avisos();
        std::printf ("      Avisos do amp: sem IR [%s], tudo certo [%s], modelo com cabine [%s]\n",
                     semIr.toRawUTF8(), tudoCerto.toRawUTF8(), comCabine.toRawUTF8());
        verifica (semIr.startsWith ("O CLEAN precisa de cabine") && semIr.endsWith ("|") && tudoCerto == "|"
                      && comCabine == juce::String::fromUTF8 ("o modelo já tem cabine|"),
                  "Palco: com o modelo e a cabine bem escolhidos o amp não mostra avisos; sem a IR, a coluna avisa; com a cabine no modelo, a coluna diz");
    }

    {
        // As listas do Palco: o que mostram e o que faz cada opção (sem abrir janelas), e largar
        // ficheiros em cima de um canal.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1140, 746);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };

        const auto fora = pastaTeste.getChildFile ("Listas");
        const auto comCab = criaModeloNam (fora.getChildFile ("Plexi.nam"), "Plexi 4x12", "amp_cab", "Marshall");
        const auto semCab = criaModeloNam (fora.getChildFile ("Twin.nam"), "Twin so amp", "amp", "Fender");
        juce::AudioBuffer<float> impulso (1, 2000);
        impulso.clear();
        impulso.setSample (0, 0, 0.5f);
        const auto ir = fora.getChildFile ("Mesa 4x12.wav");
        gravaWav (ir, impulso, sr);
        stage->importFiles (juce::StringArray (semCab.getFullPathName(), comCab.getFullPathName()), 0);
        for (int c = 0; c < 3; ++c)
            p.clearImpulseResponse (c);
        liga (p, "cab", 1.0f);

        // A lista do amp do Crunch: "sem modelo" marcado, os dois modelos com o que dizem da cabine.
        auto amp = stage->ampMenu (1);
        const auto lista = opcoes (amp.menu);
        std::printf ("      Lista do amp: %s\n", lista.joinIntoString (" | ").toRawUTF8());
        const bool listaBem = marcada (amp.menu, "Sem modelo (som direto)") && opcao (amp.menu, "Amp interno") == 0
                              && opcao (amp.menu, u8"Plexi 4x12   -   já tem cabine") > 0
                              && opcao (amp.menu, "Twin so amp   -   precisa de cabine") > 0 && opcao (amp.menu, "Importar") == 10;
        amp.escolhe (opcao (amp.menu, "Plexi 4x12"));
        const bool escolheu = p.getNamModelName (1) == "Plexi" && p.cabinetSkipped (1);
        amp = stage->ampMenu (1);
        const bool submenu = marcada (amp.menu, "Plexi 4x12") && marcada (amp.menu, "O que o ficheiro diz");
        amp.escolhe (21);   // "Precisa de cabine"
        const bool mudouCabine = ! p.cabinetSkipped (1) && marcada (stage->ampMenu (1).menu, "Precisa de cabine");
        amp = stage->ampMenu (1);
        amp.escolhe (22);   // de volta ao que o ficheiro diz
        const bool voltou = p.cabinetSkipped (1);
        // Escolher uma IR com o modelo marcado com cabine: o modelo passa a «sem cabine» e a IR soa
        // (queixa de 7/12/2026: «os ajustes não fazem nada»).
        const bool irSoa = stage->escolheIr (1, ir) && ! p.cabinetSkipped (1) && p.getImpulseResponseFile (1) == ir && valor ("cab") > 0.5f;
        std::printf ("      IR escolhida com um modelo marcado com cabine: soa %d\n", (int) irSoa);
        verifica (irSoa, "Palco (listas): escolher uma IR com um modelo marcado com cabine marca-o sem cabine e a IR soa");
        stage->closePanel();
        p.clearImpulseResponse (1);
        stage->ampMenu (1).escolhe (22);
        amp = stage->ampMenu (1);
        amp.escolhe (1);    // sem modelo
        verifica (listaBem && escolheu && submenu && mudouCabine && voltou && p.getNamModelName (1).isEmpty(),
                  "Palco (listas): a do amp mostra os modelos e a cabine de cada um, e cada opção faz o que diz");

        // Um modelo de fora da biblioteca (de um preset antigo): dizer se tem cabine copia-o para a
        // biblioteca e guarda a escolha lá, não na pasta de onde veio. Um modelo de pedal diz que
        // precisa de amp e cabine.
        const auto antigo = criaModeloNam (fora.getChildFile ("Preset antigo").getChildFile ("Misterio.nam"), "Misterio", "");
        juce::String erroAntigo;
        p.loadNamModel (2, antigo, erroAntigo);
        stage->ampMenu (2).escolhe (20);   // "Já tem cabine"
        const auto namJanela = pastaJanela().getChildFile ("NAM");
        const bool copiou = p.getNamModelFile (2).getParentDirectory() == namJanela && p.cabinetSkipped (2)
                            && ! antigo.getParentDirectory().getChildFile (".cabines").exists()
                            && namJanela.getChildFile (".cabines").existsAsFile();
        const auto pedal = criaModeloNam (fora.getChildFile ("Tubescreamer.nam"), "TS808", "pedal");
        stage->importFiles (juce::StringArray (pedal.getFullPathName()), 2);
        const bool pedalDiz = opcao (stage->ampMenu (2).menu, u8"TS808   -   só pedal: precisa de amp e cabine") > 0 && ! p.cabinetSkipped (2);
        std::printf ("      Fora da biblioteca: copiou %d; pedal %d\n", (int) copiou, (int) pedalDiz);
        verifica (copiou && pedalDiz,
                  "Palco (listas): a escolha da cabine fica na biblioteca (um modelo de fora é copiado), e um pedal diz que precisa de amp e cabine");
        p.clearNamModel (2);

        // A lista da cabine: é a do canal escolhido (desligada, sem IR, ou uma IR da biblioteca).
        liga (p, "amp", 1.0f);
        stage->importFiles (juce::StringArray (ir.getFullPathName()), -1);   // fica no canal escolhido
        const bool importouNoCanal = p.getImpulseResponseName (1) == "Mesa 4x12" && p.getImpulseResponseName (0).isEmpty();
        p.clearImpulseResponse (1);
        auto cab = stage->cabMenu();
        const auto listaCab = opcoes (cab.menu);
        std::printf ("      Lista da cabine: %s\n", listaCab.joinIntoString (" | ").toRawUTF8());
        const bool cabLista = marcada (cab.menu, "Sem IR no CRUNCH") && opcao (cab.menu, "Mesa 4x12") >= 100
                              && opcao (cab.menu, "Importar IR") == 10 && opcao (cab.menu, "fechada") == 0;
        cab.escolhe (opcao (cab.menu, "Mesa 4x12"));
        const bool usaIr = p.getImpulseResponseName (1) == "Mesa 4x12" && p.getImpulseResponseName (0).isEmpty()
                           && valor ("cab") > 0.5f && marcada (stage->cabMenu().menu, "Mesa 4x12");
        cab = stage->cabMenu();
        cab.escolhe (1);
        const bool desligou = valor ("cab") < 0.5f;
        cab = stage->cabMenu();
        cab.escolhe (2);    // sem IR no Crunch
        const bool semIr = valor ("cab") > 0.5f && p.getImpulseResponseName (1).isEmpty();
        verifica (importouNoCanal && cabLista && usaIr && desligou && semIr,
                  "Palco (listas): a da cabine é a do canal escolhido: põe uma IR nesse canal, desliga e tira a IR");

        // v0.85 (pedido do utilizador): o esquema de cores e o fundo saíram das Opções (sempre Carvão com madeira).
        {
            const auto m = stage->styleMenu().menu;
            const bool saiu = opcao (m, juce::String::fromUTF8 ("Alumínio")) == 0 && opcao (m, "Madeira") == 0
                              && opcao (m, "OLED") == 0 && opcao (m, "Metal escovado") == 0;
            verifica (saiu, "Palco (listas): as Opções já não escolhem o esquema de cores nem o fundo (v0.85)");
        }
        stage->setAmbiente ("grafite");

        // Largar um modelo em cima do amp com o LEAD escolhido: vai para o LEAD.
        liga (p, "amp", 2.0f);
        const auto ampAqui = stage->getTileBounds ("AMP").getCentre();
        stage->filesDropped (juce::StringArray (comCab.getFullPathName()), ampAqui.x, ampAqui.y);
        verifica (p.getNamModelName (2) == "Plexi", "Palco: largar um modelo em cima do amp põe-no no canal escolhido");

    }

    {
        // Só há o Palco: abre sempre nele e ocupa a janela toda (mesmo que uma sessão de antes da
        // v0.18 diga "vistaPalco" falso), e os painéis têm o que antes só havia na janela de
        // controlos (NAM, IR, cabine, looper).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.params.state.setProperty ("vistaPalco", false, nullptr);
        auto editor = abreEditor (p);
        auto* e = dynamic_cast<BactoneEditor*> (editor.get());
        auto* stage = e->getStageView();
        const bool soPalco = stage->isVisible() && stage->getBounds() == editor->getLocalBounds();

        stage->openPanel ("CRUNCH");
        auto* painel = stage->getPanel();
        const bool acoesAmp = painel != nullptr && painel->getNumActions() == 4
                              && painel->getActionTile (0)->getText() == "IMPORTAR MODELO NAM"
                              && painel->getActionTile (2)->getText() == "IMPORTAR IR DE CABINE"
                              && painel->getActionTile (3)->getText() == "SEM IR";
        stage->closePanel();

        stage->openPanel ("LOOPER");
        painel = stage->getPanel();
        bool gravou = false;
        if (painel != nullptr && painel->getNumActions() == 4)
        {
            painel->getActionTile (0)->onClick();   // GRAVAR / TOCAR
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer m;
            b.clear();
            p.processBlock (b, m);
            gravou = p.looper.getState() == loop::Looper::State::recording;
            painel->getActionTile (3)->onClick();   // APAGAR LOOP
            b.clear();
            p.processBlock (b, m);
            gravou = gravou && p.looper.getState() == loop::Looper::State::empty;
        }
        stage->closePanel();
        std::printf ("      Palco: so Palco %d, botoes do amp %d, looper grava e apaga %d\n", (int) soPalco, (int) acoesAmp, (int) gravou);
        verifica (soPalco && acoesAmp && gravou, "Palco: único ecrã, com NAM, IR e looper nos painéis");
    }

    {
        // v0.43: o painel de cada canal («Ajustar ›»). Desde a v0.60 só os botões de sempre (o amp
        // nativo acabou), sem grupos, os nomes na língua da interface, e tudo à
        // vista sem cortes a 1400x820 e num telemóvel ao alto (430 de largura; aí a grelha rola).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::StringArray problemas;
        float menorLetra = 100.0f;
        // A altura a que o drawFitted escreve o texto (encolhe até caber, até 9 px).
        auto alturaQueCabe = [] (const juce::String& texto, juce::Rectangle<float> area, float maxH)
        {
            float h = juce::jmin (maxH, area.getHeight());
            while (h > 9.0f && juce::GlyphArrangement::getStringWidth (stage::display (h), texto) > area.getWidth())
                h *= 0.93f;
            return juce::GlyphArrangement::getStringWidth (stage::display (h), texto) > area.getWidth() + 1.0f ? 0.0f : h;
        };
        for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
            for (const auto tamanho : { juce::Point<int> (1400, 820), juce::Point<int> (430, 932) })
                for (int canal = 0; canal < 3; ++canal)
                    {
                        lingua::fixa (l);
                        lingua::fixaNomesEmPortugues (false);
                        editor->setSize (tamanho.x, tamanho.y);
                        const juce::String chave = canal == 0 ? "CLEAN" : canal == 1 ? "CRUNCH" : "LEAD";
                        stage->openPanel (chave);
                        auto* painel = stage->getPanel();
                        const auto onde = juce::String (tamanho.x) + " " + lingua::codigo (l) + " " + chave;
                        if (painel == nullptr)
                        {
                            problemas.add (onde + ": não abre");
                            continue;
                        }
                        const auto ids = painel->getParamIds();
                        for (const auto& id : ids)
                            if (id.startsWith ("amp_"))
                                problemas.add (onde + ": ficou um botão do amp nativo (" + id + ")");
                        if (! ids.contains ("gain") || ! ids.contains ("master") || ! ids.contains ("cab"))
                            problemas.add (onde + ": faltam os botões de sempre");
                        juce::StringArray titulos;
                        for (const auto& t : painel->getTitulosGrupo())
                            titulos.addIfNotAlreadyThere (t.texto);
                        if (! titulos.isEmpty())
                            problemas.add (onde + ": grupos " + titulos.joinIntoString ("/"));

                        // Os nomes: na língua da interface (o Chiado em PT, Hiss em EN; os de sempre também).
                        auto& grelha = painel->getGrelha();
                        std::vector<std::pair<juce::String, juce::Rectangle<int>>> partes;
                        for (int i = 0; i < painel->getNumCards(); ++i)
                        {
                            auto* c = painel->getCard (i);
                            const auto pt = c->getTitle();
                            if (c->tituloMostrado() != stage::upper (lingua::em (l, pt)))
                                problemas.add (onde + ": nome noutra língua " + c->tituloMostrado());
                            const float h = alturaQueCabe (c->tituloMostrado(), c->tituloArea(), c->tituloArea().getHeight());
                            menorLetra = juce::jmin (menorLetra, h);
                            if (h < 10.0f)
                                problemas.add (onde + ": nome cortado ou pequeno " + c->tituloMostrado());
                            if (c->getWidth() < 100 || c->getHeight() < 100)
                                problemas.add (onde + ": cartão pequeno " + c->tituloMostrado() + " " + c->getBounds().toString());
                            if (! grelha.getLocalBounds().contains (c->getBounds()))
                                problemas.add (onde + ": fora da grelha " + c->tituloMostrado());
                            partes.push_back ({ c->tituloMostrado(), c->getBounds() });
                        }
                        for (const auto& t : painel->getTitulosGrupo())
                        {
                            const auto texto = stage::upper (lingua::T (t.texto));
                            if (alturaQueCabe (texto, t.area.toFloat(), t.area.getHeight() * 0.8f) < 10.0f)
                                problemas.add (onde + ": título do grupo cortado " + texto);
                            if (! grelha.getLocalBounds().contains (t.area))
                                problemas.add (onde + ": título fora da grelha " + texto);
                            partes.push_back ({ "título " + texto, t.area });
                        }
                        for (size_t i = 0; i < partes.size(); ++i)
                            for (size_t j = i + 1; j < partes.size(); ++j)
                                if (partes[i].second.intersects (partes[j].second))
                                    problemas.add (onde + ": " + partes[i].first + " por cima de " + partes[j].first);
                        // No computador cabe tudo sem rolar; no telemóvel a grelha rola, por baixo do cabeçalho.
                        const auto vista = painel->getVista().getBounds();
                        if (tamanho.x >= 1000 && grelha.getHeight() > vista.getHeight())
                            problemas.add (onde + ": a grelha não cabe sem rolar");
                        if (! painel->getLocalBounds().contains (vista))
                            problemas.add (onde + ": a grelha sai do painel");
                        for (int i = 0; i < painel->getNumActions(); ++i)
                        {
                            auto* a = painel->getActionTile (i);
                            const auto texto = a->feito ? a->getText() : lingua::T (a->getText());
                            const auto r = a->getBounds().toFloat().reduced (1.0f);
                            if (! painel->getLocalBounds().contains (a->getBounds()) || a->getBounds().intersects (vista))
                                problemas.add (onde + ": ação fora do sítio " + texto);
                            const float h = alturaQueCabe (texto, r.reduced (18.0f, 10.0f), r.getHeight() * 0.5f);
                            menorLetra = juce::jmin (menorLetra, h);
                            if (h < 10.0f)
                                problemas.add (onde + ": ação cortada ou pequena " + texto);
                        }
                        stage->closePanel();
                    }
        lingua::fixa (lingua::Lingua::pt);
        lingua::fixaNomesEmPortugues (false);
        std::printf ("      Painel dos canais: letra mais pequena %.1f px; problemas: %s\n", menorLetra,
                     problemas.isEmpty() ? "nenhum" : problemas.joinIntoString ("; ").toRawUTF8());
        verifica (problemas.isEmpty(), "painel dos canais: só os botões de sempre (sem os do amp nativo), "
                                       "na língua da interface e sem cortes a 1400x820 e a 430 de largura");
    }

    {
        // MIDI para fora: relógio (24 por tempo) e o Program Change do preset carregado.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        const auto pasta = pastaTeste.getChildFile ("MidiFora").getChildFile ("Presets");
        p.presets.setFolder (pasta);
        liga (p, "midi_clock", 1);
        liga (p, "met_bpm", 120);
        p.prepareToPlay (sr, bloco);
        int relogio = 0, inicio = 0, programa = -1, canal = -1;
        juce::AudioBuffer<float> b (2, bloco);
        auto passa = [&] (double segundos)
        {
            for (int pos = 0; pos < (int) (segundos * sr); pos += bloco)
            {
                juce::MidiBuffer m;
                b.clear();
                p.processBlock (b, m);
                for (const auto meta : m)
                {
                    const auto msg = meta.getMessage();
                    if (msg.isMidiClock()) ++relogio;
                    if (msg.isMidiStart()) ++inicio;
                    if (msg.isProgramChange()) { programa = msg.getProgramChangeNumber(); canal = msg.getChannel(); }
                }
            }
        };
        passa (1.0);
        std::printf ("      Relógio MIDI a 120 BPM: %d mensagens num segundo (Start: %d)\n", relogio, inicio);
        verifica (inicio == 1 && std::abs (relogio - 48) <= 1, "MIDI para fora: relógio de 24 por tempo (48 por segundo a 120 BPM)");

        liga (p, "midi_clock", 0);
        liga (p, "pc_out", 6);
        liga (p, "pc_channel", 3);
        p.savePreset ("Com PC");
        liga (p, "pc_out", 0);
        p.presets.load ("Com PC");
        passa (0.02);
        verifica (programa == 5 && canal == 3, "MIDI para fora: carregar um preset manda o Program Change dele");
    }

    {
        // Estéreo: chorus, delay (a Largura) e tipos de reverb.
        auto toca = [&] (std::function<void (BactoneProcessor&)> configura, double segundos)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            configura (p);
            p.prepareToPlay (sr, bloco);
            const int total = (int) (segundos * sr);
            juce::AudioBuffer<float> tudo (2, total), buf (2, bloco);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    const double t = (pos + i) / sr - 0.1;   // uma nota curta (50 ms) aos 0,1 s
                    if (t >= 0.0 && t < 0.05)
                        buf.setSample (0, i, (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)));
                }
                p.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    tudo.copyFrom (ch, pos, buf, ch, 0, juce::jmin (bloco, total - pos));
            }
            return tudo;
        };
        auto rmsCanal = [&] (const juce::AudioBuffer<float>& b, int canal, double de, double ate)
        {
            return b.getRMSLevel (canal, (int) (de * sr), (int) ((ate - de) * sr));
        };

        const auto semEfeitos = toca ([] (BactoneProcessor&) {}, 0.5);
        const auto comChorus = toca ([] (BactoneProcessor& p) { liga (p, "chorus_on", 1); liga (p, "chorus_mix", 100); }, 0.5);
        float diferencaSem = 0.0f, diferencaCom = 0.0f;
        for (int i = 0; i < semEfeitos.getNumSamples(); ++i)
        {
            diferencaSem = juce::jmax (diferencaSem, std::abs (semEfeitos.getSample (0, i) - semEfeitos.getSample (1, i)));
            diferencaCom = juce::jmax (diferencaCom, std::abs (comChorus.getSample (0, i) - comChorus.getSample (1, i)));
        }
        verifica (diferencaSem < 1.0e-6f && diferencaCom > 0.02f, "estéreo: sem efeitos L = R; o chorus abre a esquerda e a direita");

        const auto pingPong = toca ([] (BactoneProcessor& p)
        {
            liga (p, "delay_on", 1); liga (p, "delay_mode", 1); liga (p, "delay_time", 300);
            liga (p, "delay_mix", 100); liga (p, "delay_fb", 50);
        }, 1.2);
        // Nota aos 0,1 s: 1.ª repetição aos 0,4 s (esquerda), 2.ª aos 0,7 s (direita).
        const float l1 = rmsCanal (pingPong, 0, 0.40, 0.46), r1 = rmsCanal (pingPong, 1, 0.40, 0.46);
        const float l2 = rmsCanal (pingPong, 0, 0.70, 0.76), r2 = rmsCanal (pingPong, 1, 0.70, 0.76);
        std::printf ("      Ping-pong: 1.ª repetição L %.3f / R %.3f; 2.ª repetição L %.3f / R %.3f\n", l1, r1, l2, r2);
        verifica (l1 > 10.0f * r1 && r2 > 10.0f * l2, "delay ping-pong: as repetições alternam entre a esquerda e a direita");

        // O reverb (v0.50: só o Hall): a cauda ouve-se e é mais longa com mais Tamanho.
        const auto hall = toca ([] (BactoneProcessor& p) { liga (p, "reverb_on", 1); liga (p, "reverb_mix", 60); }, 2.5);
        const auto curto = toca ([] (BactoneProcessor& p) { liga (p, "reverb_on", 1); liga (p, "reverb_mix", 60); liga (p, "reverb_size", 10); }, 2.5);
        const float caudaHall = rmsCanal (hall, 0, 1.2, 2.0), caudaCurta = rmsCanal (curto, 0, 1.2, 2.0);
        std::printf ("      Reverb, cauda entre 1,2 e 2 s: Tamanho de origem %.5f, a 10 %% %.5f\n", caudaHall, caudaCurta);
        verifica (caudaHall > caudaCurta && caudaCurta > 0.0f && saidaValida (hall) && saidaValida (curto),
                  "reverb: soa, e com mais Tamanho a cauda é mais longa");

        // v0.60: os cortes da cauda ficam fixos (graves a 100 Hz, agudos a 1,2 kHz) e os dois botões saíram
        // do pedal: mexer nos parâmetros antigos não muda nada, amostra a amostra, e a cauda de uma rajada
        // grave (50 Hz) ou aguda (5 kHz) fica muito abaixo da de uma rajada a meio (400 Hz).
        const auto salaMexida = toca ([] (BactoneProcessor& p)
        {
            liga (p, "reverb_on", 1); liga (p, "reverb_mix", 60); liga (p, "reverb_lowcut", 800); liga (p, "reverb_highcut", 20000);
        }, 2.5);
        float difMexida = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < hall.getNumSamples(); ++i)
                difMexida = juce::jmax (difMexida, std::abs (hall.getSample (ch, i) - salaMexida.getSample (ch, i)));
        // Uma rajada de seno de 0,3 s aos 0,1 s; a cauda mede-se dos 0,6 aos 1,2 s (já sem o som direto).
        auto caudaDeSeno = [&] (double hz)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "reverb_on", 1); liga (p, "reverb_mix", 60); liga (p, "gate_on", 0);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            int n = 0;
            for (int pos = 0; pos < (int) (1.2 * sr); pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    const double t = (pos + i) / sr - 0.1;
                    if (t >= 0.0 && t < 0.3)
                        buf.setSample (0, i, (float) (0.2 * std::sin (juce::MathConstants<double>::twoPi * hz * t)
                                                          * std::min (1.0, std::min (t, 0.3 - t) / 0.01)));
                }
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    if ((pos + i) / sr > 0.6)
                    {
                        soma += juce::square ((double) buf.getSample (0, i));
                        ++n;
                    }
            }
            return std::sqrt (soma / juce::jmax (1, n));
        };
        const double caudaGrave = caudaDeSeno (50.0), caudaMeio = caudaDeSeno (400.0), caudaAguda = caudaDeSeno (5000.0);
        std::printf ("      Reverb, cauda de uma rajada: 50 Hz %.5f, 400 Hz %.5f, 5 kHz %.5f (mexer nos cortes antigos: dif. %.2g)\n",
                     caudaGrave, caudaMeio, caudaAguda, (double) difMexida);
        verifica (difMexida == 0.0f && caudaMeio > 0.0 && caudaGrave < 0.5 * caudaMeio && caudaAguda < 0.15 * caudaMeio && saidaValida (salaMexida),
                  "reverb (v0.60): os cortes da cauda são fixos (100 Hz e 1,2 kHz) e os botões antigos já não mexem");

        // A Largura (v0.49: o Ping-pong em botão; v0.62: de origem a 50 %). A 100 % é o modo Ping-pong de
        // antes, amostra a amostra; a 0 % as repetições ficam ao meio (L = R); a meio, a 1.ª repetição já
        // se ouve dos dois lados.
        const auto pp100 = toca ([] (BactoneProcessor& p)
        {
            liga (p, "delay_on", 1); liga (p, "delay_pingpong", 100); liga (p, "delay_time", 300);
            liga (p, "delay_mix", 100); liga (p, "delay_fb", 50);
        }, 1.2);
        const auto pp50 = toca ([] (BactoneProcessor& p)
        {
            liga (p, "delay_on", 1); liga (p, "delay_pingpong", 50); liga (p, "delay_time", 300);
            liga (p, "delay_mix", 100); liga (p, "delay_fb", 50);
        }, 1.2);
        const auto pp0 = toca ([] (BactoneProcessor& p)
        {
            liga (p, "delay_on", 1); liga (p, "delay_pingpong", 0); liga (p, "delay_time", 300); liga (p, "delay_mix", 100); liga (p, "delay_fb", 50);
        }, 1.2);
        float dif100 = 0.0f, difLR0 = 0.0f;
        for (int i = 0; i < pingPong.getNumSamples(); ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                dif100 = juce::jmax (dif100, std::abs (pingPong.getSample (ch, i) - pp100.getSample (ch, i)));
            difLR0 = juce::jmax (difLR0, std::abs (pp0.getSample (0, i) - pp0.getSample (1, i)));
        }
        const float l50 = rmsCanal (pp50, 0, 0.40, 0.46), r50 = rmsCanal (pp50, 1, 0.40, 0.46);
        const float l0 = rmsCanal (pp0, 0, 0.40, 0.46);
        std::printf ("      Ping-pong em botão: 100 %% vs o modo de antes, dif. %.2g; 0 %%, L - R %.2g; 50 %%, 1.ª repetição L %.3f / R %.3f (0 %%: %.3f)\n",
                     (double) dif100, (double) difLR0, l50, r50, l0);
        verifica (dif100 == 0.0f && difLR0 < 1.0e-6f && l0 > 0.01f && r50 > 0.2f * l50 && l50 > r50 && saidaValida (pp50),
                  "delay: a Largura (100 % = o modo Ping-pong de antes, 0 % ao meio, a meio dos dois lados)");

        // Um preset de antes com o modo em Ping-pong fica com o botão a 100 % e o modo em Mono.
        {
            BactoneProcessor p;
            auto tree = p.params.copyState();
            tree.removeChild (tree.getChildWithProperty ("id", "delay_pingpong"), nullptr);
            tree.getChildWithProperty ("id", "delay_mode").setProperty ("value", 1.0f, nullptr);
            PresetManager::sanitise (p.params, tree);
            const float pp = (float) (double) tree.getChildWithProperty ("id", "delay_pingpong").getProperty ("value");
            const float modo = (float) (double) tree.getChildWithProperty ("id", "delay_mode").getProperty ("value");
            auto tree2 = p.params.copyState();
            PresetManager::sanitise (p.params, tree2);
            const float ppNovo = (float) (double) tree2.getChildWithProperty ("id", "delay_pingpong").getProperty ("value");
            verifica (pp == 100.0f && modo == 0.0f && ppNovo == 50.0f,
                      "presets: o delay em Ping-pong de antes passa à Largura a 100 % (os de agora ficam como estão)");
        }
    }

    {
        // Aliasing: um seno agudo (4567 Hz) no fuzz no máximo (sem modelo: só o pedal).
        const double fuzzDb = aliasingDb ([] (BactoneProcessor& p)
            { liga (p, "fuzz_on", 1); liga (p, "fuzz_drive", 10); liga (p, "fuzz_tone", 10); }, sr, 4567.0);
        std::printf ("      Aliasing a 4567 Hz: fuzz %.1f dB\n", fuzzDb);
        verifica (fuzzDb < -50.0, "aliasing: abaixo de -50 dB no fuzz no máximo");
    }

    {
        // Língua: T() dá o inglês com a língua em inglês e o português com a língua em português;
        // um texto sem tradução devolve-se a si próprio e fica nas faltas.
        using lingua::Lingua;
        const auto medios = juce::String::fromUTF8 ("Médios");
        lingua::fixa (Lingua::pt);
        lingua::limpaFaltas();
        const bool emPortugues = lingua::T ("LIGADO") == "LIGADO" && lingua::T (medios) == medios
                                 && lingua::T ("Texto por traduzir") == "Texto por traduzir" && lingua::faltas().isEmpty();
        lingua::fixa (Lingua::en);
        const bool emIngles = lingua::T ("LIGADO") == "ON" && lingua::T (medios) == "Mid" && lingua::T ("Médios") == "Mid"
                              && lingua::T ("DELAY") == "DELAY"
                              && lingua::T ("O {canal} precisa de cabine: escolhe uma IR").replace ("{canal}", "CLEAN")
                                     == "CLEAN needs a cabinet: pick an IR"
                              && lingua::faltas().isEmpty();
        const bool falta = lingua::T ("Texto por traduzir") == "Texto por traduzir" && lingua::faltas() == juce::StringArray ("Texto por traduzir");
        lingua::limpaFaltas();
        const bool tenta = lingua::tenta ("Texto por traduzir") == "Texto por traduzir" && lingua::tenta ("Livre") == "Free"
                           && lingua::faltas().isEmpty();
        const bool codigos = lingua::doCodigo ("en", Lingua::pt) == Lingua::en && lingua::doCodigo ("pt-PT", Lingua::en) == Lingua::pt
                             && lingua::doCodigo ("xx", Lingua::en) == Lingua::en && lingua::codigo (Lingua::en) == "en"
                             && lingua::nome (Lingua::pt) == juce::String::fromUTF8 ("Português") && lingua::nome (Lingua::en) == "English";
        lingua::fixa (Lingua::pt);
        verifica (emPortugues && emIngles && falta && tenta && codigos,
                  "língua: T() traduz em inglês, deixa o português como está, e o que não tem tradução fica nas faltas");
    }

    {
        // Os nomes dos parâmetros no anfitrião: na língua com que o processador se constrói, com
        // os mesmos ids nas duas línguas (os presets e as automações vão pelos ids). Um estado
        // guardado em inglês abre igual em português. As opções das listas acompanham a língua de
        // agora e leem-se nas duas. O menu do MIDI learn mostra o nome na língua de agora.
        using lingua::Lingua;
        const auto acentos = juce::String::fromUTF8 ("áàâãçéêíóôõúÁÀÂÃÇÉÊÍÓÔÕÚ");
        auto nomes = [] (BactoneProcessor& p)
        {
            juce::StringPairArray r;
            juce::StringArray ids;
            for (auto* param : p.getParameters())
                if (auto* comId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
                {
                    ids.add (comId->paramID);
                    r.set (comId->paramID, param->getName (100));
                }
            return std::make_pair (ids, r);
        };
        // (os nomes em português pedem a preferência «Pedais e parâmetros em português»; sem ela
        // ficam em inglês também com a interface em português: ver o teste a seguir)
        lingua::fixa (Lingua::en);
        BactoneProcessor ingles;
        lingua::fixa (Lingua::pt);
        lingua::fixaNomesEmPortugues (true);
        BactoneProcessor portugues;
        const auto [idsEn, en] = nomes (ingles);
        const auto [idsPt, pt] = nomes (portugues);

        bool todos = idsEn == idsPt && idsEn.size() > 100;
        int comAcento = 0;
        for (const auto& id : idsPt)
        {
            if (! lingua::temParametro (pt[id]))
            {
                std::printf ("      Parametro sem nome em ingles: %s (\"%s\")\n", id.toRawUTF8(), pt[id].toRawUTF8());
                todos = false;
            }
            if (en[id].containsAnyOf (acentos))
            {
                std::printf ("      Nome em ingles com acentos: %s (\"%s\")\n", id.toRawUTF8(), en[id].toRawUTF8());
                ++comAcento;
            }
        }
        const bool certos = en["delay_mix"] == "Delay Mix" && pt["delay_mix"] == "Delay Mistura" && en["gain"] == "Drive"
                            && en["geq10_1600"] == "Graphic EQ 1.6 kHz" && en["geq_on"] == "Graphic EQ" && en["mid"] == "Mid"
                            && pt["mid"] == juce::String::fromUTF8 ("Médios") && en["tuner_ref"] == "Tuner Reference";

        // Um estado guardado em inglês abre igual em português.
        liga (ingles, "delay_mix", 61.0f);
        liga (ingles, "reverb_type", 2.0f);
        liga (ingles, "amp", 1.0f);
        juce::MemoryBlock estado;
        ingles.getStateInformation (estado);
        portugues.setStateInformation (estado.getData(), (int) estado.getSize());
        auto valor = [] (BactoneProcessor& p, const char* id) { return p.params.getRawParameterValue (id)->load(); };
        const bool estadoIgual = std::abs (valor (portugues, "delay_mix") - 61.0f) < 0.01f && valor (portugues, "reverb_type") > 1.5f
                                 && valor (portugues, "amp") > 0.5f && valor (portugues, "amp") < 1.5f;

        // As opções das listas: o texto na língua de agora, e lê-se nas duas línguas.
        auto* tipo = portugues.params.getParameter ("reverb_type");
        const bool opcoesPt = tipo->getText (0.0f, 50) == "Sala" && std::abs (tipo->getValueForText ("Hall") - tipo->convertTo0to1 (2.0f)) < 0.01f;   // Hall: o 3.º de 4
        lingua::fixa (Lingua::en);
        const bool opcoesEn = tipo->getText (0.0f, 50) == "Room" && tipo->getValueForText ("room") < 0.01f
                              && tipo->getValueForText ("Sala") < 0.01f
                              && portugues.params.getParameter ("delay_sync")->getText (1.0f, 50) == "1/16"
                              && portugues.params.getParameter ("tuner_ref")->getText (portugues.params.getParameter ("tuner_ref")->convertTo0to1 (10.0f), 50) == "A = 440 Hz";
        juce::StringArray opcoesPorTraduzir;
        for (auto* param : portugues.getParameters())
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (param))
                for (int i = 0; i < c->choices.size(); ++i)
                    if (lingua::em (Lingua::en, c->choices[i]).containsAnyOf (acentos)
                        || (c->choices[i].containsAnyOf (acentos) && lingua::em (Lingua::en, c->choices[i]) == c->choices[i]))
                        opcoesPorTraduzir.add (c->choices[i]);
        for (const auto& o : opcoesPorTraduzir)
            std::printf ("      Opcao sem ingles: \"%s\"\n", o.toRawUTF8());

        // O menu do MIDI learn: o nome na língua de agora, mesmo num processador feito noutra.
        bool menuEn = BactoneProcessor::parameterName ("delay_mix") == "Delay Mix"
                      && BactoneProcessor::parameterName ("nao_existe").isEmpty()
                      && lingua::T ("Nota {n}").replace ("{n}", "60") == "Note 60";
        for (const auto& id : idsPt)
            menuEn = menuEn && ! BactoneProcessor::parameterName (id).containsAnyOf (acentos) && BactoneProcessor::parameterName (id).isNotEmpty();
        lingua::fixa (Lingua::pt);
        const bool menuPt = BactoneProcessor::parameterName ("delay_fb") == juce::String::fromUTF8 ("Delay Repetições");
        lingua::fixaNomesEmPortugues (false);
        std::printf ("      Parametros: %d, %d nomes em ingles com acentos, %d opcoes por traduzir\n", idsEn.size(), comAcento,
                     opcoesPorTraduzir.size());
        verifica (todos && comAcento == 0 && certos, "língua: os parâmetros têm nome em inglês, com os mesmos ids");
        verifica (estadoIgual, "língua: um estado guardado com os nomes em inglês abre igual em português");
        verifica (opcoesPt && opcoesEn && opcoesPorTraduzir.isEmpty(), "língua: as opções das listas acompanham a língua e leem-se nas duas");
        verifica (menuEn && menuPt, "língua: o menu do MIDI learn mostra o nome na língua de agora, sem acentos em inglês");
    }

    {
        // Os nomes dos pedais, dos parâmetros e das vozes vêm em inglês por omissão, também com a
        // interface em português (pedido de 01/12/2026); os outros textos (estados, ações, menus)
        // ficam em português. A preferência «Pedais e parâmetros em português» (menu Estilo, só em
        // português) volta a pô-los em português. Não entra no estado nem nos presets.
        using lingua::Lingua;
        const auto acentos = juce::String::fromUTF8 ("áàâãçéêíóôõúÁÀÂÃÇÉÊÍÓÔÕÚ");
        lingua::fixa (Lingua::pt);
        lingua::fixaNomesEmPortugues (false);
        lingua::limpaFaltas();
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1600, 940);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        auto& prop = stage->getPainelPropriedades();
        auto ve = [&]
        {
            stage->refresh ({}, {}, {}, {});
            return editor->createComponentSnapshot (editor->getLocalBounds()).isValid();
        };
        auto botoes = [&]
        {
            juce::StringArray l;
            for (auto* k : prop.getKnobs())
                l.add (k->getName());
            // (v0.49) e os da cara dos pedais sem desenho
            for (int i = 0; i < stage->getPedalDesenhado().getNumBotoes(); ++i)
                if (stage->getPedalDesenhado().getBotaoNome (i).isNotEmpty())
                    l.add (stage->getPedalDesenhado().getBotaoNome (i));
            return l;
        };
        auto vozes = [&]
        {
            juce::StringArray l;
            for (int i = 0; i < prop.getNumVozes(); ++i)
                l.add (prop.getVoz (i)->mostrado());
            return l;
        };
        auto delayNoAnfitriao = [] { BactoneProcessor q; return q.params.getParameter ("delay_mix")->getName (100); };

        // De origem: inglês nos nomes, português no resto.
        liga (p, "delay_sync", 2.0f);   // 1/8 pontuada (v0.50: a voz do delay saiu)
        stage->abrePropriedades ("DELAY");
        bool pintou = ve();
        const auto bDelay = botoes();
        // (v0.49: o tempo, as repetições e a mistura estão no pedal desenhado; no painel ficam estes)
        juce::ignoreUnused (bDelay);   // (os nomes dos pedais desenhados estão na arte, em inglês)
        std::printf ("      Nomes EN: vozes %s, titulo %s, onde %s, ligar %s, tirar %s\n", vozes().joinIntoString ("/").toRawUTF8(),
                     prop.getTituloMostrado().toRawUTF8(), prop.getOnde().toRawUTF8(), prop.getLigar().mostrado().toRawUTF8(), prop.getTirar().mostrado().toRawUTF8());
        const bool nomesEn = true
                             && vozes().size() == 6 && vozes()[0] == "Free" && vozes()[2] == "Dotted 1/8" && vozes()[4] == "1/8 triplet"
                             && prop.getTituloMostrado() == "DELAY"
                             && prop.getOnde().startsWith (juce::String::fromUTF8 ("Dotted 1/8 · ")) && prop.getOnde().endsWith ("desligado")
                             && prop.getLigar().mostrado() == "DESLIGADO";
        stage->abrePropriedades ("LOOPER");
        const bool looperEn = prop.getAcao (0) != nullptr && prop.getAcao (0)->mostrado() == juce::String::fromUTF8 ("½ SPEED")
                              && prop.getEstadoLooper() == "VAZIO";
        const bool anfitriaoEn = BactoneProcessor::parameterName ("delay_mix") == "Delay Mix" && delayNoAnfitriao() == "Delay Mix"
                                 && BactoneProcessor::parameterName ("delay_age") == "Delay Tape" && BactoneProcessor::parameterName ("delay_pingpong") == "Delay Width"
                                 && p.params.getParameter ("delay_sync")->getText (0.4f, 50) == "Dotted 1/8"
                                 && std::abs (p.params.getParameter ("delay_sync")->getValueForText ("1/8 pontuada") - 0.4f) < 0.01f;

        // Todos os pedais e painéis: nenhum nome sem inglês (contam nas faltas) e nenhum com acentos.
        juce::StringArray comAcentos;
        auto veNomes = [&]
        {
            for (const auto& n : botoes())
                if (n.containsAnyOf (acentos)) comAcentos.addIfNotAlreadyThere (n);
            for (const auto& n : vozes())
                if (n.containsAnyOf (acentos)) comAcentos.addIfNotAlreadyThere (n);
            if (prop.getTituloMostrado().containsAnyOf (acentos))
                comAcentos.addIfNotAlreadyThere (prop.getTituloMostrado());
        };
        for (const auto& id : BactoneProcessor::pedaisDasFilas())
        {
            stage->abrePropriedades (id);
            pintou = ve() && pintou;
            veNomes();
        }
        for (const char* id : { "LOOPER", "GATE", "TAP", "EQ" })
        {
            stage->abrePropriedades (id);
            pintou = ve() && pintou;
            veNomes();
        }
        for (const char* nome : { "CLEAN", "COMPRESSOR", "OCTAVER", "FUZZ", "DELAY", "REVERB", "SINTETIZADOR", "ARPEJO", "LOOPER",
                                  "GATE", "MIDI", "PARAM EQ", "EQ", "TAP", "AFINADOR", "AUTO-WAH", "SLICER" })
        {
            stage->openPanel (nome);
            pintou = ve() && pintou;
            stage->closePanel();
        }
        stage->setTunerOpen (true);
        pintou = ve() && pintou;
        stage->setTunerOpen (false);
        const auto faltas = lingua::faltas();
        for (const auto& f : faltas)
            std::printf ("      Nome sem ingles: \"%s\"\n", f.toRawUTF8());
        for (const auto& t : comAcentos)
            std::printf ("      Nome em portugues: \"%s\"\n", t.toRawUTF8());

        // O menu Estilo tem a preferência (desligada); ligá-la põe os nomes em português.
        auto estilo = stage->styleMenu();
        const auto texto = juce::String::fromUTF8 ("Pedais e parâmetros em português");
        const bool noMenu = opcao (estilo.menu, texto) != 0 && ! marcada (estilo.menu, texto);
        juce::MemoryBlock antes, depois;
        p.getStateInformation (antes);
        estilo.escolhe (opcao (estilo.menu, texto));
        stage->abrePropriedades ("DELAY");
        pintou = ve() && pintou;
        const auto bPt = botoes();   // (os nomes dos pedais desenhados estão na arte, em inglês)
        juce::ignoreUnused (bPt);
        const bool nomesPt = lingua::nomesEmPortugues() && marcada (stage->styleMenu().menu, texto)
                             
                             && vozes().size() == 6 && vozes()[0] == "Livre" && vozes()[2] == juce::String::fromUTF8 ("1/8 pontuada")
                             && prop.getOnde().startsWith (juce::String::fromUTF8 ("1/8 pontuada · ")) && prop.getLigar().mostrado() == "DESLIGADO";
        const bool anfitriaoPt = BactoneProcessor::parameterName ("delay_mix") == "Delay Mistura" && delayNoAnfitriao() == "Delay Mistura"
                                 && BactoneProcessor::parameterName ("delay_age") == "Delay Fita" && BactoneProcessor::parameterName ("delay_pingpong") == "Delay Largura"
                                 && p.params.getParameter ("delay_sync")->getText (0.4f, 50) == "1/8 pontuada";
        p.getStateInformation (depois);
        const bool foraDoEstado = antes == depois && ! depois.toString().contains ("nomes");

        // Em inglês a preferência não se aplica nem aparece no menu.
        lingua::fixa (Lingua::en);
        const bool emIngles = lingua::dosNomes() == Lingua::en && opcao (stage->styleMenu().menu, "Pedals and parameters in Portuguese") == 0
                              && BactoneProcessor::parameterName ("delay_mix") == "Delay Mix";
        lingua::fixa (Lingua::pt);
        lingua::fixaNomesEmPortugues (false);
        lingua::limpaFaltas();
        stage->abrePropriedades ("DELAY");
        std::printf ("      Nomes: %d faltas, %d com acentos\n", faltas.size(), comAcentos.size());
        verifica (pintou && nomesEn && looperEn && faltas.isEmpty() && comAcentos.isEmpty(),
                  "nomes: em português, os pedais, os parâmetros e as vozes vêm em inglês e o resto fica em português");
        verifica (anfitriaoEn && anfitriaoPt, "nomes: o anfitrião e o MIDI learn seguem a língua dos nomes, e as vozes leem-se nas duas");
        verifica (noMenu && nomesPt && emIngles,
                  "nomes: a preferência do menu Estilo põe-nos em português (só com a interface em português)");
        verifica (foraDoEstado, "nomes: a preferência não entra no estado nem nos presets");
    }

    {
        // Os presets de fábrica mostram-se em inglês (o ficheiro fica com o nome português); os
        // do utilizador ficam como estão.
        using lingua::Lingua;
        lingua::fixa (Lingua::en);
        bool todos = true;
        juce::StringArray vistos;
        for (const auto& n : PresetManager::factoryNames())
        {
            const auto en = lingua::nomeDePreset (n);
            todos = todos && en != n && ! en.containsAnyOf (juce::String::fromUTF8 ("áàâãçéêíóôõú"));
            vistos.addIfNotAlreadyThere (en);
        }
        const bool certos = lingua::nomeDePreset ("Pad Ambiente") == "Ambient Pad" && lingua::nomeDePreset ("O meu som") == "O meu som"
                            && lingua::nomeDePreset ("Clean") == "Clean";
        lingua::fixa (Lingua::pt);
        const bool emPortugues = lingua::nomeDePreset ("Pad Ambiente") == "Pad Ambiente";
        verifica (todos && certos && emPortugues && vistos.size() == PresetManager::factoryNames().size(),
                  "língua: os presets de fábrica mostram-se em inglês, sem mudar o ficheiro");
    }

    {
        // As janelas do JUCE (placa de som, programa standalone) estão em inglês: em português
        // leva-se uma tabela só para elas; em inglês, nenhuma.
        using lingua::Lingua;
        lingua::fixa (Lingua::pt);
        const bool emPortugues = TRANS ("Audio/MIDI Settings") == juce::String::fromUTF8 ("Definições de áudio/MIDI")
                                 && TRANS ("Sample rate:") == juce::String::fromUTF8 ("Frequência de amostragem:")
                                 && TRANS ("Opens the device's own control panel") == juce::String::fromUTF8 ("Abre o painel de controlo da própria placa")
                                 && TRANS ("Texto do JUCE sem tabela") == "Texto do JUCE sem tabela";
        lingua::fixa (Lingua::en);
        const bool emIngles = TRANS ("Audio/MIDI Settings") == "Audio/MIDI Settings" && TRANS ("Sample rate:") == "Sample rate:";
        lingua::fixa (Lingua::pt);
        verifica (emPortugues && emIngles, "língua: a janela da placa de som sai em português com a língua em português");
    }

    {
        // O Palco todo em inglês: os três ambientes, todos os painéis e as propriedades de cada pedal,
        // o afinador, a caixa de gravar, a lista dos patches, o modo concerto e todos os menus que se
        // fazem sem janela. No fim não pode haver nenhum
        // texto pedido a T() sem tradução (os nomes de modelos, ficheiros e presets não passam
        // por lá), e os menus não podem ter letras com acento (sinal de português que escapou).
        using lingua::Lingua;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        lingua::fixa (Lingua::en);
        lingua::limpaFaltas();

        juce::StringArray textosDosMenus;
        auto ve = [&]
        {
            stage->refresh ({}, {}, {}, {});
            return editor->createComponentSnapshot (editor->getLocalBounds()).isValid();
        };
        auto veMenu = [&] (const stage::StageView::Menu& m)
        {
            for (juce::PopupMenu::MenuItemIterator it (m.menu, true); it.next();)
                textosDosMenus.add (it.getItem().text);
        };
        auto menus = [&]
        {
            for (int amp = 0; amp < 3; ++amp)
                veMenu (stage->ampMenu (amp));
            veMenu (stage->cabMenu());
            veMenu (stage->searchMenu (0, "xyz"));
            veMenu (stage->styleMenu());
            veMenu (stage->addPedalMenu (0));
            veMenu (stage->addPedalMenu (1));
        };

        // Os três ambientes; e o painel de propriedades com cada pedal (e as caixas de gravar e a
        // lista dos patches).
        bool pintou = true;
        for (const char* amb : { "grafite", "carvao", "noite", "mono", "aluminio" })
        {
            stage->setAmbiente (amb);
            pintou = ve() && pintou;
        }
        stage->setAmbiente ("grafite");
        for (const auto& id : BactoneProcessor::pedaisDasFilas())
        {
            stage->abrePropriedades (id);
            pintou = ve() && pintou;
        }
        for (const char* id : { "LOOPER", "GATE", "TAP" })
        {
            stage->abrePropriedades (id);
            pintou = ve() && pintou;
        }
        stage->abreGravar();
        pintou = ve() && pintou;
        stage->closePanel();
        stage->openPanel ("PRESETS");
        pintou = ve() && pintou;
        stage->closePanel();
        menus();

        // Todos os pedais ligados e cada opção das listas que aparecem no detalhe dos mosaicos.
        for (const char* id : { "comp_on", "oct_on", "fuzz_on", "boost_on", "delay_on", "reverb_on", "chorus_on", "synth_on",
                                "arp_on", "gate_on", "od_on", "trem_on", "phaser_on", "geq_on", "met_on", "tuner_on", "univibe_on", "peq_on",
                                "flanger_on", "awah_on", "pitch_on", "slicer_on" })
            liga (p, id, 1.0f);
        liga (p, "peq_mid_gain", 3.0f);   // o EQ paramétrico com ganhos (o detalhe deixa de ser "plano")
        for (const char* id : { "oct_mode", "delay_sync", "delay_mode", "reverb_type", "synth_wave", "trem_sync", "trem_wave",
                                "tuner_tuning", "geq_bands", "univibe_mode", "flanger_sync", "awah_dir", "awah_type", "slicer_div",
                                "slicer_pattern" })
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.params.getParameter (id)))
                for (int i = 0; i < c->choices.size(); ++i)
                {
                    liga (p, id, (float) i);
                    stage->setTunerOpen (juce::String (id) == "tuner_tuning");
                    pintou = ve() && pintou;
                }
        stage->setTunerOpen (false);
        liga (p, "tuner_on", 0.0f);

        // Os painéis (o EQ com 5 e com 10 bandas; o destino do pedal de expressão em cada opção).
        int abertos = 0;
        for (const char* nome : { "CLEAN", "CRUNCH", "LEAD", "COMPRESSOR", "OCTAVER", "FUZZ", "BOOST", "OVERDRIVE", "PHASER",
                                  "UNIVIBE", "PARAM EQ", "TREMOLO", "DELAY", "REVERB", "CHORUS", "SINTETIZADOR", "ARPEJO", "LOOPER", "GATE", "MIDI",
                                  "AUTO-WAH", "PITCH", "FLANGER", "SLICER",
                                  "EQ", "TAP", "AFINADOR", "NAM" })
        {
            stage->openPanel (nome);
            pintou = ve() && pintou;
            if (juce::String (nome) == "EQ")
            {
                liga (p, "geq_bands", 0.0f);
                stage->closePanel();
                stage->refresh ({}, {}, {}, {});
                stage->openPanel (nome);
                pintou = ve() && pintou;
            }
            if (juce::String (nome) == "AFINADOR")
                for (int i = 0; i < (int) BactoneProcessor::exprTargets.size(); ++i)
                {
                    liga (p, "expr_target", (float) i);
                    pintou = ve() && pintou;
                }
            ++abertos;
            stage->closePanel();
        }

        // Um modelo que precisa de cabine: os avisos da grelha (sem IR, e com a cabine desligada).
        juce::String erro;
        p.loadNamModel (0, criaModeloNam (pastaJanela().getChildFile ("NAM").getChildFile ("tweed.nam"), "Tweed Clean", "amp", "Tweed"), erro);
        liga (p, "amp", 0.0f);
        pintou = ve() && pintou;
        liga (p, "cab", 0.0f);
        pintou = ve() && pintou;
        liga (p, "cab", 1.0f);
        stage->openPanel ("NAM");
        pintou = ve() && pintou;
        stage->closePanel();
        p.clearNamModel (0);

        // Pedais fora da fila (para as listas do «+» terem o que mostrar) e o modo concerto.
        stage->removePedal ("FUZZ");
        stage->removePedal ("DELAY");
        pintou = ve() && pintou;
        menus();
        stage->setConcertMode (true);
        pintou = ve() && pintou;
        stage->setConcertMode (false);


        // v0.49: só inglês. O menu do «Estilo» já não oferece a língua.
        const auto estilo = stage->styleMenu();
        const bool naLista = opcao (estilo.menu, juce::String::fromUTF8 ("Português")) == 0 && opcao (estilo.menu, "English") == 0;
        const auto emIngles = textosDosMenus.joinIntoString ("\n");
        const bool menusEmIngles = emIngles.contains ("No model (dry sound)") && emIngles.contains ("Cabinet off (all three channels)")
                                   && emIngles.contains ("CPU saver (laptops)") && emIngles.contains ("FUZZ");
        juce::StringArray comAcentos;
        for (const auto& t : textosDosMenus)
            if (t.containsAnyOf (juce::String::fromUTF8 ("áàâãçéêíóôõúÁÀÂÃÇÉÊÍÓÔÕÚ"))
                && t != juce::String::fromUTF8 ("LÍNGUA / LANGUAGE") && t != juce::String::fromUTF8 ("Português"))
                comAcentos.addIfNotAlreadyThere (t);
        const auto faltas = lingua::faltas();
        for (const auto& f : faltas)
            std::printf ("      Falta a tradução: \"%s\"\n", f.toRawUTF8());
        for (const auto& t : comAcentos)
            std::printf ("      Menu em português: \"%s\"\n", t.toRawUTF8());

        // (os testes ainda pedem o português, com fixa(): os textos de origem estão nele)
        lingua::fixa (Lingua::pt);
        const bool voltou = opcao (stage->styleMenu().menu, juce::String::fromUTF8 ("Poupança de CPU (portáteis)")) != 0;
        lingua::limpaFaltas();
        lingua::fixa (Lingua::pt);
        std::printf ("      Lingua: %d paineis, %d textos de menus, %d faltas, %d menus com acentos\n", abertos, textosDosMenus.size(),
                     faltas.size(), comAcentos.size());
        verifica (pintou && abertos == 28 && faltas.isEmpty(), "língua: o Palco, os painéis e os menus em inglês não pedem nenhum texto sem tradução");
        verifica (menusEmIngles && comAcentos.isEmpty(), "língua: os menus saem em inglês, sem textos em português");
        verifica (naLista && voltou, "língua: só inglês, o menu do Estilo não oferece outra");
    }

    testaModelosDeOrigem();

    {
        // --captura com um --param que não existe (eq_on em vez de geq_on) rebentava: agora diz qual e sai com erro.
        const auto destino = pastaTeste.getChildFile ("captura param.png");
        juce::ChildProcess filho;
        const bool arrancou = filho.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(),
                                                               "--captura", destino.getFullPathName(), "400", "300", "--param", "eq_on=1" });
        const auto saida = arrancou ? filho.readAllProcessOutput() : juce::String();
        const bool acabou = arrancou && filho.waitForProcessToFinish (30000);
        verifica (acabou && filho.getExitCode() == 1 && saida.contains (juce::String::fromUTF8 ("Parâmetro desconhecido: eq_on"))
                      && ! destino.existsAsFile(),
                  "captura: um --param desconhecido diz qual é e sai com erro, sem rebentar");
    }

    pastaTeste.deleteRecursively();
    pastaJanela().deleteRecursively();

    std::printf (falhas == 0 ? "\nTodos os testes passaram.\n" : "\n%d teste(s) falharam.\n", falhas);
    return falhas == 0 ? 0 : 1;
}

