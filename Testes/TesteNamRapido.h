#pragma once

// As contas escritas à mão dos modelos NAM (Source/NamWaveNetRapido.cpp, v1.04) contra as de origem do NAM: o mesmo som,
// com blocos de vários tamanhos, e menos CPU. Inclui-se no Teste.cpp, a seguir ao TesteCustoNam.h.

#include "../Source/NamWaveNetRapido.h"

namespace testeNamRapido
{
    std::vector<float> toca (const juce::File& f, bool lite, bool deOrigem, nam_motor::Motor motor, int maximo, const std::vector<int>& blocos)
    {
        juce::String erro;
        tonedraw::namDeOrigem = deOrigem;
        auto m = nam_motor::carrega (f, erro, motor, lite ? 0.0 : 1.0);
        tonedraw::namDeOrigem = false;
        if (m == nullptr)
            return {};
        auto x = testeCustoNam::sinal (24000, 48000.0);
        std::vector<float> y (x.size());
        // Duas vezes: a segunda parte do aquecimento guardado, e tem de dar o mesmo.
        for (int volta = 0; volta < 2; ++volta)
        {
            m->reset (48000.0, maximo);
            size_t i = 0;
            for (size_t k = 0; i < x.size(); ++k)
            {
                const int n = juce::jmin (blocos[k % blocos.size()], (int) (x.size() - i));
                m->process (x.data() + i, y.data() + i, n);
                i += (size_t) n;
            }
        }
        return y;
    }

    double diferencaDb (const std::vector<float>& a, const std::vector<float>& b)
    {
        if (a.empty() || a.size() != b.size())
            return 100.0;
        double e = 0.0, s = 0.0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            e += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
            s += (double) b[i] * b[i];
        }
        return s > 0.0 && std::isfinite (e) ? 10.0 * std::log10 (e / s + 1.0e-20) : 100.0;
    }

    void testes (const juce::File& pasta)
    {
        using nam_motor::Motor;
        auto lista = testeCustoNam::modelos (pasta);
        const juce::File exemplos (BACTONE_NAM_EXEMPLOS);
        lista.push_back ({ "com tudo", exemplos.getChildFile ("wavenet_a2_feature_test.nam"), false });         // estes ficam com o código do NAM
        lista.push_back ({ "com condição", exemplos.getChildFile ("wavenet_condition_dsp.nam"), false });
        juce::String linha;
        for (const auto& m : lista)
        {
            const auto origem = toca (m.ficheiro, m.lite, true, Motor::normal, 64, { 64 });
            double pior = -200.0;
            pior = juce::jmax (pior, diferencaDb (toca (m.ficheiro, m.lite, false, Motor::normal, 64, { 64 }), origem));
            pior = juce::jmax (pior, diferencaDb (toca (m.ficheiro, m.lite, false, Motor::normal, 64, { 1, 37, 64, 8, 3 }), origem));
            pior = juce::jmax (pior, diferencaDb (toca (m.ficheiro, m.lite, false, Motor::normal, 1024, { 1024, 300, 5 }), origem));
            if (nam_motor::dllAvx2Pronta())
                pior = juce::jmax (pior, diferencaDb (toca (m.ficheiro, m.lite, false, Motor::avx2, 64, { 64, 7 }), origem));
            linha << m.nome << " " << juce::String (pior, 0) << "  ";
            verifica (pior < -100.0, ("NAM rápido: o modelo " + m.nome + " soa como no código de origem, com blocos de qualquer tamanho").toRawUTF8());
        }
        std::printf ("      Diferença para o código de origem (dB): %s\n", linha.toRawUTF8());

        linha.clear();
        for (const auto& m : lista)
        {
            if (m.nome != "A2 Full" && m.nome != "A2 Lite" && m.nome != "A1 Standard")
                continue;
            bool certo = false;
            tonedraw::namDeOrigem = true;
            const double antes = testeCustoNam::custoMotor (m, Motor::normal, 64, 0.5, 5, certo);
            tonedraw::namDeOrigem = false;
            const double agora = testeCustoNam::custoMotor (m, Motor::normal, 64, 0.5, 5, certo);
            linha << m.nome << " " << juce::String (antes, 1) << " -> " << juce::String (agora, 1) << "  ";
            // (sem motor rápido, como nos Macs com chip Apple, os dois são o mesmo código: não há o que comparar)
            if (tonedraw::namRapidoExiste())
                verificaTempo (agora < antes * 0.95, ("NAM rápido: o modelo " + m.nome + " gasta menos CPU do que com o código de origem").toRawUTF8());
        }
        std::printf ("      Motor normal, blocos de 64, %% de um núcleo: %s\n", linha.toRawUTF8());
    }
}
