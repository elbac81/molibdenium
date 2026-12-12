#pragma once

// Bancada dos acordes do arpejador (v0.74): ~50 formas de guitarra (abertas, com pestana, power
// chords, sétimas, sus, add9, 6, 9, diminutos, aumentados e inversões), rasgadas de cima para baixo
// com a guitarra sintética (Karplus-Strong, GuitarraSintetica.h): cada corda entra uns milissegundos
// depois da anterior, com força e afinação um pouco diferentes. Mede quantos o detetor acerta, com
// som limpo e com distorção forte, na janela que o arpejador usa depois do ataque.
//
// Corre com os testes (com mínimos) e à parte com «BactoneTeste --bancada-acordes» (lista tudo).

#include "../Source/Arpejador.h"
#include "GuitarraSintetica.h"

namespace bancada
{
    struct Forma { const char* nome; std::vector<int> notas; };

    inline const std::vector<Forma>& formas()
    {
        static const std::vector<Forma> f = {
            // Abertos e com pestana
            { "C",     { 48, 52, 55, 60, 64 } },          // x32010
            { "A",     { 45, 52, 57, 61, 64 } },          // x02220
            { "G",     { 43, 47, 50, 55, 59, 67 } },      // 320003
            { "E",     { 40, 47, 52, 56, 59, 64 } },      // 022100
            { "D",     { 50, 57, 62, 66 } },              // xx0232
            { "F",     { 41, 48, 53, 57, 60, 65 } },      // 133211
            { "B",     { 47, 54, 59, 63, 66 } },          // x24442
            { "Am",    { 45, 52, 57, 60, 64 } },          // x02210
            { "Em",    { 40, 47, 52, 55, 59, 64 } },      // 022000
            { "Dm",    { 50, 57, 62, 65 } },              // xx0231
            { "Bm",    { 47, 54, 59, 62, 66 } },          // x24432
            { "F#m",   { 42, 49, 54, 57, 61, 66 } },      // 244222
            { "Cm",    { 48, 55, 60, 63, 67 } },          // x35543
            // Power chords
            { "E5",    { 40, 47, 52 } },
            { "A5",    { 45, 52, 57 } },
            { "G5",    { 43, 50, 55 } },
            { "D5",    { 50, 57, 62 } },
            // Sétimas
            { "G7",    { 43, 47, 50, 55, 59, 65 } },      // 320001
            { "C7",    { 48, 52, 58, 60, 64 } },          // x32310
            { "D7",    { 50, 57, 60, 66 } },              // xx0212
            { "A7",    { 45, 52, 55, 61, 64 } },          // x02020
            { "E7",    { 40, 47, 50, 56, 59, 64 } },      // 020100
            { "B7",    { 47, 51, 57, 59, 66 } },          // x21202
            { "Cmaj7", { 48, 52, 55, 59, 64 } },          // x32000
            { "Fmaj7", { 53, 57, 60, 64 } },              // xx3210
            { "Amaj7", { 45, 52, 56, 61, 64 } },          // x02120
            { "Dmaj7", { 50, 57, 61, 66 } },              // xx0222
            { "Am7",   { 45, 52, 55, 60, 64 } },          // x02010
            { "Em7",   { 40, 47, 52, 55, 62, 64 } },      // 022030
            { "Dm7",   { 50, 57, 60, 65 } },              // xx0211
            { "Bm7",   { 47, 54, 57, 62, 66 } },          // x20202 (com o 5.º no 2)
            // Sus
            { "Asus2", { 45, 52, 57, 59, 64 } },          // x02200
            { "Dsus2", { 50, 57, 62, 64 } },              // xx0230
            { "Asus4", { 45, 52, 57, 62, 64 } },          // x02230
            { "Dsus4", { 50, 57, 62, 67 } },              // xx0233
            { "Esus4", { 40, 47, 52, 57, 59, 64 } },      // 022200
            { "A7sus4",{ 45, 52, 55, 62, 64 } },          // x02030
            // Cores
            { "Cadd9", { 48, 52, 55, 62, 67 } },          // x32033
            { "Emadd9",{ 40, 47, 54, 55, 59, 64 } },      // 024000
            { "C6",    { 48, 55, 60, 64, 69 } },          // x35555
            { "A6",    { 45, 52, 57, 61, 66 } },          // x02222
            { "Am6",   { 45, 52, 57, 60, 66 } },          // x02212
            { "E9",    { 40, 47, 50, 56, 59, 66 } },      // 020102
            { "C9",    { 48, 52, 58, 62 } },              // x3233x
            { "Bdim",  { 47, 53, 59, 62 } },              // x2343x
            { "Bdim7", { 47, 53, 56, 62 } },              // x2313x
            { "Bm7b5", { 47, 53, 57, 62 } },              // x2323x
            { "Caug",  { 48, 52, 56, 60 } },              // x3211x
            // Inversões
            { "C/E",   { 40, 48, 52, 55, 60, 64 } },      // 032010
            { "D/F#",  { 42, 50, 57, 62, 66 } },          // 2x0232
            { "G/B",   { 47, 50, 55, 59, 67 } },          // x20003
        };
        return f;
    }

    // Um acorde rasgado de cima para baixo (da corda grave para a aguda), com a guitarra sintética
    // e o filtro das cordas e do captador; picos a -6 dBFS. 'distorcido' passa-o por uma
    // distorção forte (tanh), como um amp de ganho alto à frente do arpejador.
    inline std::vector<float> rasga (const std::vector<int>& notas, double sr, bool distorcido, int semente,
                                     double segundos = 0.6, double espaco = 0.012)
    {
        juce::AudioBuffer<float> b (1, (int) (sr * segundos));
        b.clear();
        juce::Random rng (semente);
        for (size_t i = 0; i < notas.size(); ++i)
        {
            const double cents = (rng.nextDouble() - 0.5) * 12.0;          // ±6 cents
            const double hz = sintetica::hzDe (notas[i]) * std::pow (2.0, cents / 1200.0);
            const float forca = 0.10f + 0.06f * rng.nextFloat();
            const double quando = 0.02 + espaco * (double) i * (0.7 + 0.6 * rng.nextDouble());
            sintetica::dedilha (b, sr, quando, hz, segundos, forca, 0.0f, rng);
        }
        const float a = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / sr);
        float y = 0.0f, pico = 1.0e-6f;
        auto* d = b.getWritePointer (0);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            y = (1.0f - a) * d[i] + a * y;
            d[i] = y;
            pico = juce::jmax (pico, std::abs (y));
        }
        std::vector<float> x ((size_t) b.getNumSamples());
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float v = d[i] * 0.5f / pico;
            if (distorcido)
                v = 0.5f * std::tanh (v * 24.0f) / std::tanh (12.0f);
            x[(size_t) i] = v;
        }
        return x;
    }

    // Diagnóstico: as ativações de cada nota (as acima de 5 % da maior) de um rasgado.
    inline void mostra (const std::vector<int>& notas, double sr, int semente)
    {
        arp::ChordDetector d;
        d.prepare (sr);
        const auto x = rasga (notas, sr, false, semente);
        const int inicio = (int) ((0.02 + arp::ChordDetector::atrasoSegundos) * sr);
        const auto c = d.analyse (x.data() + inicio, (int) std::round (arp::ChordDetector::janelaSegundos * sr));
        const auto& a = d.getAtivacoes();
        const float m = *std::max_element (a.begin(), a.end());
        std::printf ("%s:", c.getName().toRawUTF8());
        for (int i = 0; i < arp::ChordDetector::numNotas; ++i)
            if (a[(size_t) i] > 0.05f * m)
                std::printf (" %s=%.2f", arp::noteName (arp::ChordDetector::notaMin + i, true).toRawUTF8(), a[(size_t) i] / m);
        std::printf ("  | tocadas:");
        for (int i = 0; i < c.numPlayed; ++i)
            std::printf (" %s", arp::noteName (c.played[(size_t) i], true).toRawUTF8());
        std::printf ("\n");
    }

    struct Resultado { int certosLimpo = 0, certosDistorcido = 0, total = 0; juce::String erros; };

    // Analisa cada forma como o arpejador: a janela começa 'atraso' segundos depois do ataque (o
    // início do rasgado) e dura o que o detetor pede. 'vezes' rasgados diferentes de cada forma.
    inline Resultado mede (double sr, int vezes = 2, bool lista = false)
    {
        Resultado r;
        arp::ChordDetector detetor;
        detetor.prepare (sr);
        int semente = 100;
        for (const auto& f : formas())
            for (int vez = 0; vez < vezes; ++vez)
                for (bool dist : { false, true })
                {
                    const auto x = rasga (f.notas, sr, dist, semente++);
                    const int inicio = (int) ((0.02 + arp::ChordDetector::atrasoSegundos) * sr);
                    const int n = (int) std::round (arp::ChordDetector::janelaSegundos * sr);
                    const auto c = detetor.analyse (x.data() + inicio, n);
                    const bool certo = c.getName() == f.nome;
                    (dist ? r.certosDistorcido : r.certosLimpo) += certo ? 1 : 0;
                    if (! certo)
                        r.erros << f.nome << "->" << c.getName() << (dist ? "(d) " : " ");
                    if (lista)
                        std::printf ("  %-7s %s -> %-7s %s\n", f.nome, dist ? "dist." : "limpo", c.getName().toRawUTF8(), certo ? "" : "X");
                }
        r.total = (int) formas().size() * vezes;
        return r;
    }
}
