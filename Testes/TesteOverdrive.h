#pragma once

// Testes do Overdrive da v0.40: a resposta ao volume da guitarra (com a entrada mais baixa, menos
// harmónicos) e a Qualidade de origem (4x). (A Alimentação 9 V / 18 V saiu na v0.50.) Inclui-se no Teste.cpp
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
    inline Vec corre (const Vec& entrada, double sr, int bloco, int voz, float drive, int diodo, bool leve)
    {
        OD od;
        od.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            od.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, drive, 5.0f, 5.0f, voz, diodo, leve);
        return x;
    }

    // Distorção harmónica total (dB: harmónicos 2.º a 20.º contra a fundamental) de um seno de
    // 220 Hz com esta amplitude (0,5 = os picos da guitarra sintética, -6 dBFS: o volume todo).
    inline double thdDb (double sr, int bloco, int voz, float drive, float amplitude, int diodo = OD::silicio, bool leve = false)
    {
        constexpr double hz = 220.0;
        const auto y = corre (seno (sr, hz, 1.0, amplitude), sr, bloco, voz, drive, diodo, leve);
        const size_t inicio = y.size() / 2;
        const double f = energia (y, inicio, hz, sr);
        double h = 0.0;
        for (int k = 2; k <= 20 && k * hz < 0.45 * sr; ++k)
            h += energia (y, inicio, k * hz, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    }

    // A tabela: THD por voz (e díodo, nos modos de díodos), Drive e nível de entrada.
    inline void mostraDinamica (double sr, int bloco)
    {
        std::printf ("THD em dB; entrada 0 / -6 / -12 / -20 / -30 dB do volume todo:\n");
        for (int voz = 0; voz < OD::numVoices; ++voz)
            for (int d = 0; d < (OD::modoDiodos (voz) ? OD::numDiodos : 1); ++d)
            {
                std::printf ("  voz %d díodo %d:", voz, d);
                for (float drive : { 2.0f, 5.0f, 8.0f })
                {
                    std::printf ("  D%.0f", drive);
                    for (double nivel : { 0.0, -6.0, -12.0, -20.0, -30.0 })
                        std::printf (" %6.1f", thdDb (sr, bloco, voz, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel), d));
                }
                std::printf ("\n");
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
    std::printf ("\n--- v0.40: Overdrive (volume da guitarra, Qualidade de origem) ---\n");

    // 1. Baixar o volume da guitarra limpa o som: um seno de 220 Hz com os picos da guitarra
    // sintética (o volume todo) e 12 e 20 dB abaixo (o volume da guitarra a meio), Drive 5.
    {
        bool limpa20 = true, limpa12 = true, desce = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const double cheio = thdDb (sr, bloco, voz, 5.0f, 0.5f);
            const double m12 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f));
            const double m20 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-20.0f));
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

    // 2. A Qualidade de origem (Normal, 4x) contra a Leve (a da poupança de CPU, o 1x de antes): o aliasing de cada voz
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
                const bool leve = k == 0;
                double pior = -300.0;
                for (double hz : { 3001.0, 4567.0 })
                    pior = juce::jmax (pior, aliasingDb ([=] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                    liga (p, "od_drive", 10.0f); p.setPoupanca (leve); }, sr, hz, 0.3f, 40));
                db[k] = pior;
            }
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (db[0], 1) << " -> " << juce::String (db[1], 1) << "  ";
            baixa = baixa && db[1] < db[0] - 15.0;
            piorNormal = juce::jmax (piorNormal, db[1]);

            cpu << BactoneProcessor::odVoiceNames[voz];
            for (bool leve : { true, false })
            {
                OD od;
                od.prepare (sr, bloco);
                auto x = fr;
                for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)   // aquece
                    od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, OD::silicio, leve);
                x = fr;
                const auto inicio = juce::Time::getHighResolutionTicks();
                int blocos = 0;
                for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
                    od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, OD::silicio, leve);
                const double us = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
                cpu << " " << juce::String (us, 1);
                if (! leve)
                    piorCpu = juce::jmax (piorCpu, us);
            }
            cpu << "  ";
        }
        std::printf ("      Overdrive, aliasing com o Drive a 10, Leve -> Normal (dB): %s\n", txt.toRawUTF8());
        std::printf ("      Overdrive, CPU por bloco de 256 (us), Leve / Normal: %s\n", cpu.toRawUTF8());
        verifica (baixa && piorNormal < -50.0, "qualidade: a Normal (4x) tem pelo menos 15 dB menos aliasing do que a Leve em todas as vozes, e fica abaixo de -50 dB");
        verificaTempo (piorCpu < 300.0, "qualidade: a Normal (4x) gasta pouco (menos de 300 us por bloco de 256 em todas as vozes)");
    }

    // 4. O Tom (v0.51): a 5 o de sempre; nos extremos muda muito os agudos (até à v0.50 era só um
    // passa-baixo de 1,2 a 7 kHz, que o amp e a coluna quase não deixavam ouvir). Um seno baixo
    // (quase sem saturar), a 3 kHz e a 400 Hz, em todas as vozes.
    {
        auto saiDb = [&] (int voz, float tom, double hz)
        {
            OD od;
            od.prepare (sr, bloco);
            auto x = seno (sr, hz, 0.5, 0.005f);
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                od.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, 2.0f, tom, 5.0f, voz);
            return 10.0 * std::log10 (energia (x, x.size() / 2, hz, sr) + 1.0e-30);
        };
        bool bem = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const double escuro = saiDb (voz, 0.0f, 3000.0) - saiDb (voz, 5.0f, 3000.0);
            const double claro = saiDb (voz, 10.0f, 3000.0) - saiDb (voz, 5.0f, 3000.0);
            const double graves = saiDb (voz, 10.0f, 400.0) - saiDb (voz, 5.0f, 400.0);
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (escuro, 1) << " / +" << juce::String (claro, 1)
                << " / " << juce::String (graves, 1) << "  ";
            bem = bem && escuro < -9.0 && claro > 7.0 && std::abs (graves) < 2.5;
        }
        std::printf ("      Overdrive, Tom 0 / Tom 10 a 3 kHz e Tom 10 a 400 Hz (dB em relação ao Tom 5): %s\n", txt.toRawUTF8());
        verifica (bem, "overdrive (v0.51): o Tom muda muito os agudos (mais de 9 dB a menos no 0 e 7 dB a mais no 10, a 3 kHz) sem mexer nos graves");
    }
}
