#pragma once

// Testes do Overdrive da v0.40: a resposta ao volume da guitarra (com a entrada mais baixa, menos
// harmónicos), a Alimentação 9 V / 18 V e a Qualidade de origem (4x). Inclui-se no Teste.cpp
// (precisa de 'verifica', 'verificaTempo', 'liga' e 'processaFrase'); BactoneTeste --overdrive corre
// só estes, e BactoneTeste --od-dinamica só mostra as medidas.

#include "../Source/Pedais.h"
#include "GuitarraSintetica.h"

namespace testeOverdrive
{
    using OD = fx::Overdrive;
    using Vec = std::vector<float>;

    inline Vec seno (double sr, double hz, double segundos, float amp)
    {
        Vec x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    }

    // Energia de uma frequência (Goertzel), a partir de 'inicio'.
    inline double energia (const Vec& x, size_t inicio, double hz, double sr)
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
    }

    // O pedal ligado com estes botões (Tom e Nível a 5), em blocos.
    inline Vec corre (const Vec& entrada, double sr, int bloco, int voz, float drive, int qualidade, const OD::Extras& e, float graves = 5.0f)
    {
        OD od;
        od.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            od.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, drive, 5.0f, 5.0f, voz, graves, qualidade, e);
        return x;
    }

    // Distorção harmónica total (dB: harmónicos 2.º a 20.º contra a fundamental) de um seno de
    // 220 Hz com esta amplitude (0,5 = os picos da guitarra sintética, -6 dBFS: o volume todo).
    inline double thdDb (double sr, int bloco, int voz, float drive, float amplitude, const OD::Extras& e, int qualidade = 2)
    {
        constexpr double hz = 220.0;
        const auto y = corre (seno (sr, hz, 1.0, amplitude), sr, bloco, voz, drive, qualidade, e);
        const size_t inicio = y.size() / 2;
        const double f = energia (y, inicio, hz, sr);
        double h = 0.0;
        for (int k = 2; k <= 20 && k * hz < 0.45 * sr; ++k)
            h += energia (y, inicio, k * hz, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    }

    inline OD::Extras extrasCom (int diodo, int alimentacao)
    {
        OD::Extras e;
        e.diodo = diodo;
        e.alimentacao = alimentacao;
        return e;
    }

    // A tabela: THD por voz (e díodo, nos modos de díodos), Drive e nível de entrada.
    inline void mostraDinamica (double sr, int bloco)
    {
        for (int alim = 0; alim < 2; ++alim)
        {
            std::printf ("Alimentação %s (THD em dB; entrada 0 / -6 / -12 / -20 / -30 dB do volume todo):\n", alim == 0 ? "9 V" : "18 V");
            for (int voz = 0; voz < OD::numVoices; ++voz)
                for (int d = 0; d < (OD::modoDiodos (voz) ? OD::numDiodos : 1); ++d)
                {
                    std::printf ("  voz %d díodo %d:", voz, d);
                    for (float drive : { 2.0f, 5.0f, 8.0f })
                    {
                        std::printf ("  D%.0f", drive);
                        for (double nivel : { 0.0, -6.0, -12.0, -20.0, -30.0 })
                            std::printf (" %6.1f", thdDb (sr, bloco, voz, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel), extrasCom (d, alim)));
                    }
                    std::printf ("\n");
                }
        }
    }

    // Volume da frase (volume K) com o pedal ligado com estes parâmetros, contra o som sem pedal.
    inline double volumeProc (double sr, int bloco, const std::vector<std::pair<const char*, float>>& valores)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (auto& [id, v] : valores)
            liga (p, id, v);
        p.prepareToPlay (sr, bloco);
        return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
    }
}

static void testaOverdrive (double sr, int bloco)
{
    using namespace testeOverdrive;
    std::printf ("\n--- v0.40: Overdrive (volume da guitarra, Alimentação, Qualidade de origem) ---\n");

    // 1. Baixar o volume da guitarra limpa o som: um seno de 220 Hz com os picos da guitarra
    // sintética (o volume todo) e 12 e 20 dB abaixo (o volume da guitarra a meio), Drive 5.
    {
        bool limpa20 = true, limpa12 = true, desce = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const auto e = extrasCom (OD::silicio, 0);
            const double cheio = thdDb (sr, bloco, voz, 5.0f, 0.5f, e);
            const double m12 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), e);
            const double m20 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-20.0f), e);
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (cheio, 1) << " / " << juce::String (m12, 1) << " / " << juce::String (m20, 1) << "  ";
            limpa20 = limpa20 && m20 < cheio - 8.0;
            desce = desce && m12 < cheio - 0.5 && m20 < m12;
            // Nos modos de díodos o corte fica no patamar até perto do joelho dos díodos (no
            // Clássico, além disso, o limpo somado pesa menos a -12 dB): aí os harmónicos só
            // começam a descer. As vozes de curva têm de descer pelo menos 3 dB.
            if (! OD::modoDiodos (voz))
                limpa12 = limpa12 && m12 < cheio - 3.0;
        }
        std::printf ("      Overdrive, THD de um Lá com o Drive a 5, volume todo / -12 dB / -20 dB (dB): %s\n", txt.toRawUTF8());
        verifica (limpa20, "overdrive: com o volume da guitarra a meio (-20 dB) todas as vozes limpam (THD 8 dB ou mais abaixo do volume todo)");
        verifica (limpa12 && desce, "overdrive: a -12 dB os harmónicos já descem (3 dB ou mais nas vozes de curva) e continuam a descer até aos -20 dB");
    }

    // 2. A Alimentação: a 18 V as vozes de curva comprimem menos (menos THD com o volume todo e a
    // meio); nos modos de díodos não muda nada (os díodos cortam muito abaixo das linhas).
    {
        bool menos = true, diodosIguais = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const double a9 = thdDb (sr, bloco, voz, 5.0f, 0.5f, extrasCom (OD::silicio, 0));
            const double a18 = thdDb (sr, bloco, voz, 5.0f, 0.5f, extrasCom (OD::silicio, 1));
            const double b9 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), extrasCom (OD::silicio, 0));
            const double b18 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), extrasCom (OD::silicio, 1));
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (a9, 1) << " -> " << juce::String (a18, 1)
                << " (-12 dB: " << juce::String (b9, 1) << " -> " << juce::String (b18, 1) << ")  ";
            if (OD::modoDiodos (voz))
                diodosIguais = diodosIguais && std::abs (b18 - b9) < 0.05 && std::abs (a18 - a9) < 0.05;
            else
                menos = menos && a18 < a9 - 3.0 && b18 < b9 - 5.0;
        }
        std::printf ("      Overdrive, THD 9 V -> 18 V (Drive 5): %s\n", txt.toRawUTF8());
        verifica (menos, "overdrive: a 18 V as vozes de curva comprimem menos (3 dB menos de THD no volume todo, 5 dB a -12 dB)");
        verifica (diodosIguais, "overdrive: nos modos de díodos a Alimentação não muda o som (os díodos cortam muito abaixo das linhas)");

        // O volume a 18 V fica perto do som sem pedal com qualquer Drive (±1,5 dB), como a 9 V.
        const double semPedal = volumeProc (sr, bloco, {});
        double pior = 0.0;
        juce::String vtxt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            vtxt << BactoneProcessor::odVoiceNames[voz] << ":";
            for (const float drive : { 0.0f, 3.0f, 6.0f, 10.0f })
            {
                const double v = volumeProc (sr, bloco, { { "od_on", 1.0f }, { "od_voice", (float) voz }, { "od_drive", drive }, { "od_supply", 1.0f } }) - semPedal;
                vtxt << " " << juce::String (v, 1);
                pior = juce::jmax (pior, std::abs (v));
            }
            vtxt << "  ";
        }
        std::printf ("      Overdrive a 18 V, volume contra o som sem pedal (Drive 0, 3, 6, 10): %s\n", vtxt.toRawUTF8());
        verifica (pior < 1.5, "volumes: o overdrive a 18 V fica perto do volume sem pedal com qualquer Drive (±1,5 dB)");

        // Trocar a Alimentação com o som a passar não estala (sai e volta a entrar, como a voz).
        auto maiorSalto = [&] (bool troca)
        {
            OD o;
            o.prepare (sr, bloco);
            auto x = seno (sr, 220.0, 1.0, 0.1f);
            int b = 0;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco, ++b)
                o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, 5.0f, 5.0f, 5.0f, OD::suave, 5.0f, 2,
                           extrasCom (OD::silicio, troca ? (b / 8) % 2 : 0));
            float salto = 0.0f;
            for (size_t i = (size_t) (0.1 * sr) + 1; i < x.size(); ++i)
                salto = juce::jmax (salto, std::abs (x[i] - x[i - 1]));
            return salto;
        };
        const float sem = maiorSalto (false), com = maiorSalto (true);
        std::printf ("      Overdrive, maior salto a trocar de 9 V para 18 V e voltar %.4f (sem trocar %.4f)\n", com, sem);
        verifica (com < 3.0f * sem, "overdrive: trocar a Alimentação com o som a passar não estala");
    }

    // 3. A Qualidade de origem (Normal, 4x) contra a Leve (o 1x de antes): o aliasing de cada voz
    // com o Drive a 10 (senos de 3001 e 4567 Hz) e o CPU do pedal (a guitarra sintética, Drive 7).
    {
        auto frase = sintetica::frase (sr);
        std::vector<float> fr (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        bool baixa = true;
        double piorNormal = -300.0, piorCpu = 0.0;
        juce::String txt, cpu;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            double db[2];
            for (int k = 0; k < 2; ++k)
            {
                const int valor = k == 0 ? OD::parametroLeve : 0;
                double pior = -300.0;
                for (double hz : { 3001.0, 4567.0 })
                    pior = juce::jmax (pior, aliasingDb ([=] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                    liga (p, "od_drive", 10.0f); liga (p, "od_quality", (float) valor); }, sr, hz, 0.3f, 40));
                db[k] = pior;
            }
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (db[0], 1) << " -> " << juce::String (db[1], 1) << "  ";
            baixa = baixa && db[1] < db[0] - 15.0;
            piorNormal = juce::jmax (piorNormal, db[1]);

            cpu << BactoneProcessor::odVoiceNames[voz];
            for (int valor : { OD::parametroLeve, 0, 1, 2 })
            {
                OD od;
                od.prepare (sr, bloco);
                const int q = OD::qualidadeDoParametro (valor);
                auto x = fr;
                for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)   // aquece
                    od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                x = fr;
                const auto inicio = juce::Time::getHighResolutionTicks();
                int blocos = 0;
                for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
                    od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                const double us = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
                cpu << " " << juce::String (us, 1);
                if (valor == 0)
                    piorCpu = juce::jmax (piorCpu, us);
            }
            cpu << "  ";
        }
        std::printf ("      Overdrive, aliasing com o Drive a 10, Leve -> Normal (dB): %s\n", txt.toRawUTF8());
        std::printf ("      Overdrive, CPU por bloco de 256 (us), Leve / Normal / Alta / Máxima: %s\n", cpu.toRawUTF8());
        verifica (baixa && piorNormal < -50.0, "qualidade: a Normal (4x) tem pelo menos 15 dB menos aliasing do que a Leve em todas as vozes, e fica abaixo de -50 dB");
        verificaTempo (piorCpu < 300.0, "qualidade: a Normal (4x) gasta pouco (menos de 300 us por bloco de 256 em todas as vozes)");
    }
}
