#pragma once

// Testes da coluna nativa (Source/ColunaNativa.*, v0.43): as respostas de frequência de cada coluna e
// micro (em terços de oitava), o centro e a borda, a distância (proximidade e atraso), fora do eixo,
// o pente de dois micros, os volumes, os estados e presets antigos, sem estalos, sem reservar memória e
// o CPU. Inclui-se no Teste.cpp (precisa de 'verifica', 'verificaTempo', 'liga', 'processaFrase',
// 'contaReservas'); BactoneTeste --coluna corre só estes e mostra as curvas.

#include "../Source/ColunaNativa.h"
#include "GuitarraSintetica.h"

namespace testeColunaNativa
{
    using namespace colunanativa;
    using Vec = std::vector<float>;

    inline Vec impulso (const Ajustes& a, double sr, int n = 8192)
    {
        Coluna c;
        Caixa cx;
        c.prepara (sr, 512);
        cx.escreve (desenha (a, sr, 10400.0 / sr));
        // Um impulso pequeno (v0.45: o breakup do altifalante limitaria um de 1), medido de volta à escala 1.
        Vec x ((size_t) n, 0.0f);
        x[0] = 0.01f;
        for (int pos = 0; pos < n; pos += 512)
            c.processa (cx, x.data() + pos, juce::jmin (512, n - pos));
        for (auto& v : x)
            v *= 100.0f;
        return x;
    }

    inline double magnitudeDb (const Vec& h, double hz, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr;
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < h.size(); ++i)
        {
            re += h[i] * std::cos (w * (double) i);
            im -= h[i] * std::sin (w * (double) i);
        }
        return 10.0 * std::log10 (re * re + im * im + 1.0e-30);
    }

    // A média da potência num terço de oitava (9 pontos): os vales estreitos não enganam.
    inline double bandaDb (const Vec& h, double fc, double sr)
    {
        double p = 0.0;
        for (int k = -4; k <= 4; ++k)
            p += std::pow (10.0, magnitudeDb (h, fc * std::pow (2.0, k / 54.0), sr) / 10.0);
        return 10.0 * std::log10 (p / 9.0);
    }

    static const double bandas[] { 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000 };

    // A referência: a média da potência dos médios (630 Hz a 1,6 kHz, 5 terços), para um vale do
    // pente em 1 kHz não baralhar as curvas.
    inline double mediosDb (const Vec& h, double sr)
    {
        double p = 0.0;
        for (double f : { 630.0, 800.0, 1000.0, 1250.0, 1600.0 })
            p += std::pow (10.0, bandaDb (h, f, sr) / 10.0);
        return 10.0 * std::log10 (p / 5.0);
    }

    // As bandas em dB contra os médios, numa linha.
    inline juce::String curva (const Vec& h, double sr)
    {
        const double ref = mediosDb (h, sr);
        juce::String s;
        for (double f : bandas)
            s << juce::String (bandaDb (h, f, sr) - ref, 1).paddedLeft (' ', 6);
        return s;
    }
    inline juce::String cabecalho()
    {
        juce::String s;
        for (double f : bandas)
            s << (f >= 1000 ? juce::String (f / 1000.0, f >= 10000 ? 0 : 1) + "k" : juce::String ((int) f)).paddedLeft (' ', 6);
        return s;
    }
    inline double rel (const Vec& h, double f, double sr) { return bandaDb (h, f, sr) - mediosDb (h, sr); }

    inline Ajustes umMicro (int tipo, int micro = dinamico, float pos = 0.3f, float dist = 1.0f, float ang = 0.0f)
    {
        auto a = deOrigem (tipo);
        a.ligada = true;
        a.micros[0].tipo = micro;
        a.micros[0].posicao = pos;
        a.micros[0].distancia = dist;
        a.micros[0].angulo = ang;
        return a;
    }

    // O maior salto da 2.ª diferença (o que um estalo faz), de 'inicio' em diante.
    inline double maiorSalto2 (const Vec& y, size_t inicio)
    {
        double m = 0.0;
        for (size_t i = juce::jmax ((size_t) 2, inicio); i < y.size(); ++i)
            m = std::max (m, (double) std::abs (y[i] - 2.0f * y[i - 1] + y[i - 2]));
        return m;
    }

    inline void mostraCurvas (double sr)
    {
        std::printf ("\n      Coluna nativa: bandas de 1/3 de oitava em dB contra os médios de 630 Hz a 1,6 kHz (micro dinâmico a 1 cm, 30 %% do centro)\n");
        std::printf ("      %-26s%s\n", "", cabecalho().toRawUTF8());
        for (int t = 0; t < numTipos; ++t)
            for (int al = 0; al < numAltifalantes; ++al)
            {
                auto a = umMicro (t);
                a.altifalante = al;
                std::printf ("      %-26s%s\n", (juce::String (nomeTipo (t)) + " · " + juce::String (al)).toRawUTF8(), curva (impulso (a, sr), sr).toRawUTF8());
            }
        std::printf ("      Micros na 4x12 fechada:\n");
        for (int m = 0; m < numTiposMicro; ++m)
            std::printf ("      %-26s%s\n", juce::String::fromUTF8 (nomeMicro (m)).toRawUTF8(), curva (impulso (umMicro (fechada4x12, m), sr), sr).toRawUTF8());
        std::printf ("      Posição (dinâmico, 4x12):\n");
        for (float p : { 0.0f, 0.5f, 1.0f })
            std::printf ("      %-26s%s\n", ("pos " + juce::String (p, 1)).toRawUTF8(), curva (impulso (umMicro (fechada4x12, dinamico, p), sr), sr).toRawUTF8());
        std::printf ("      Distância (dinâmico, 4x12):\n");
        for (float d : { 0.0f, 5.0f, 15.0f, 30.0f })
            std::printf ("      %-26s%s\n", (juce::String (d, 0) + " cm").toRawUTF8(), curva (impulso (umMicro (fechada4x12, dinamico, 0.3f, d), sr), sr).toRawUTF8());
        std::printf ("      Ângulo (dinâmico, 4x12):\n");
        for (float g : { 0.0f, 45.0f, 90.0f })
            std::printf ("      %-26s%s\n", (juce::String (g, 0) + " graus").toRawUTF8(), curva (impulso (umMicro (fechada4x12, dinamico, 0.3f, 1.0f, g), sr), sr).toRawUTF8());
    }
}

static void testaColunaNativa (double sr, int bloco)
{
    using namespace testeColunaNativa;
    std::printf ("\n--- v0.43: coluna nativa (sem IR) ---\n");
    mostraCurvas (sr);

    // 1. As colunas: fechadas com mais graves do que as abertas, e todas cortam os agudos.
    {
        const double fechada = rel (impulso (umMicro (fechada4x12), sr), 100.0, sr);
        const double aberta = rel (impulso (umMicro (aberta1x12), sr), 100.0, sr);
        const double pequena = rel (impulso (umMicro (pequena1x10), sr), 100.0, sr);
        std::printf ("      100 Hz contra os médios: 4x12 fechada %.1f, 1x12 aberta %.1f, 1x10 pequena %.1f dB\n", fechada, aberta, pequena);
        verifica (fechada > aberta + 3.0 && aberta > pequena + 2.0, "coluna nativa: a 4x12 fechada tem mais graves do que a 1x12 aberta, e esta do que a 1x10 pequena");
        bool cortam = true;
        for (int t = 0; t < numTipos; ++t)
            for (int al = 0; al < numAltifalantes; ++al)
            {
                auto a = umMicro (t);
                a.altifalante = al;
                const auto h = impulso (a, sr);
                cortam = cortam && bandaDb (h, 10000.0, sr) < bandaDb (h, 2500.0, sr) - 12.0;
            }
        verifica (cortam, "coluna nativa: todas as colunas e altifalantes cortam os agudos (10 kHz 12 dB abaixo dos 2,5 kHz)");
        const double vintage = [&] { auto a = umMicro (fechada4x12); a.altifalante = 2; return rel (impulso (a, sr), 4000.0, sr); }();
        const double moderno = [&] { auto a = umMicro (fechada4x12); a.altifalante = 1; return rel (impulso (a, sr), 4000.0, sr); }();
        verifica (moderno > vintage + 3.0, "coluna nativa: o altifalante vintage é mais suave nos agudos do que o moderno");

        // v0.55: o corpo. Medidas em IR verdadeiras de colunas 4x12 (micro dinâmico perto do cone), contra
        // os médios: 250 Hz +3 a +5 dB, 400 Hz +1 a +2,5, 2,5 kHz +5 a +8. A nativa tinha perto de 0 / -5 / +1.
        double piorCorpo = 100.0, piorPres = 100.0;
        juce::String txt;
        for (int al = 0; al < numAltifalantes; ++al)
        {
            auto a = umMicro (fechada4x12);
            a.altifalante = al;
            const auto h = impulso (a, sr);
            const double c250 = rel (h, 250.0, sr), c400 = rel (h, 400.0, sr), p25 = rel (h, 2500.0, sr);
            txt << " " << nomeAltifalante (al) << " " << juce::String (c250, 1) << " / " << juce::String (c400, 1) << " / " << juce::String (p25, 1) << ";";
            piorCorpo = juce::jmin (piorCorpo, c250, c400 + 2.0);
            if (al == 0)
                piorPres = p25;
        }
        std::printf ("      4x12, 250 Hz / 400 Hz / 2,5 kHz contra os médios:%s\n", txt.toRawUTF8());
        verifica (piorCorpo > 1.0 && piorPres > 2.5, "coluna nativa: a 4x12 tem o corpo das verdadeiras (250 Hz acima dos médios, 400 Hz perto deles) e a presença dos 2,5 kHz");
    }

    // 2. Os micros: o dinâmico tem presença, a fita é escura.
    {
        const double din = rel (impulso (umMicro (fechada4x12, dinamico), sr), 5000.0, sr);
        const double con = rel (impulso (umMicro (fechada4x12, condensador), sr), 5000.0, sr);
        const double fit = rel (impulso (umMicro (fechada4x12, fita), sr), 5000.0, sr);
        std::printf ("      5 kHz contra os médios: dinâmico %.1f, condensador %.1f, fita %.1f dB\n", din, con, fit);
        verifica (din > con && con > fit + 3.0, "coluna nativa: dinâmico com mais presença (5 kHz) do que o condensador, e este do que a fita");
    }

    // 3. Centro e borda: mais agudos ao centro.
    {
        const double centro = rel (impulso (umMicro (fechada4x12, dinamico, 0.0f), sr), 4000.0, sr);
        const double borda = rel (impulso (umMicro (fechada4x12, dinamico, 1.0f), sr), 4000.0, sr);
        std::printf ("      4 kHz contra os médios: centro %.1f, borda %.1f dB\n", centro, borda);
        verifica (centro > borda + 6.0, "coluna nativa: ao centro do cone há mais agudos do que na borda (4 kHz, +6 dB)");
    }

    // 4. A distância: proximidade nos graves e atraso.
    {
        // Na 1x12 (sem os outros altifalantes, que de longe fazem pente).
        const double perto = rel (impulso (umMicro (aberta1x12, dinamico, 0.3f, 0.0f), sr), 100.0, sr);
        const double longe = rel (impulso (umMicro (aberta1x12, dinamico, 0.3f, 30.0f), sr), 100.0, sr);
        const double fitaPerto = rel (impulso (umMicro (aberta1x12, fita, 0.3f, 0.0f), sr), 100.0, sr);
        const double fitaLonge = rel (impulso (umMicro (aberta1x12, fita, 0.3f, 30.0f), sr), 100.0, sr);
        std::printf ("      Proximidade na 1x12 (100 Hz contra os médios): dinâmico 0 cm %.1f, 30 cm %.1f; fita 0 cm %.1f, 30 cm %.1f dB\n", perto, longe, fitaPerto, fitaLonge);
        verifica (perto > longe + 4.0 && fitaPerto - fitaLonge > perto - longe,
                  "coluna nativa: o efeito de proximidade (graves a 1 cm contra 30 cm, mais forte na fita)");

        // Dois micros na 1x12 (sem vizinhos), um a 0 cm e outro a 30 cm: o de longe chega mais tarde.
        auto a = umMicro (aberta1x12, dinamico, 0.3f, 0.0f);
        a.micros[1] = a.micros[0];
        a.micros[1].ligado = true;
        a.micros[1].distancia = 30.0f;
        const auto d = desenha (a, sr, 10400.0 / sr);
        const double esperado = (std::sqrt (std::pow (0.3 * 13.0, 2) + std::pow (35.0, 2)) - std::sqrt (std::pow (0.3 * 13.0, 2) + std::pow (5.0, 2))) / 34300.0 * sr;
        // E no som: a correlação entre o micro de longe sozinho e os dois (o de perto quase calado).
        auto so = a;
        so.micros[0] = so.micros[1];
        so.micros[1].ligado = false;
        auto quase = a;
        quase.micros[0].nivel = -30.0f;
        const auto hSo = impulso (so, sr), hDois = impulso (quase, sr);
        int melhor = 0;
        double maior = -1.0;
        for (int lag = 0; lag < 100; ++lag)
        {
            double c = 0.0;
            for (size_t i = 0; i + (size_t) lag < hDois.size(); ++i)
                c += hSo[i] * hDois[i + (size_t) lag];
            if (c > maior) { maior = c; melhor = lag; }
        }
        std::printf ("      Atraso de 0 para 30 cm: desenho %.2f amostras (esperado %.2f, %.3f ms), no som %d amostras\n",
                     d.micros[1].atraso - d.micros[0].atraso, esperado, esperado / sr * 1000.0, melhor);
        verifica (std::abs (d.micros[1].atraso - d.micros[0].atraso - esperado) < 0.01 && std::abs (melhor - esperado) <= 1.0,
                  "coluna nativa: a distância atrasa o micro (a 30 cm chega ~0,9 ms depois do de 0 cm)");
    }

    // 5. Fora do eixo: perde agudos.
    {
        const double eixo = rel (impulso (umMicro (fechada4x12, dinamico, 0.3f, 1.0f, 0.0f), sr), 5000.0, sr);
        const double fora = rel (impulso (umMicro (fechada4x12, dinamico, 0.3f, 1.0f, 90.0f), sr), 5000.0, sr);
        std::printf ("      5 kHz contra os médios: no eixo %.1f, a 90 graus %.1f dB\n", eixo, fora);
        verifica (eixo > fora + 6.0, "coluna nativa: fora do eixo (90 graus) perde agudos (5 kHz, -6 dB)");
    }

    // 6. Dois micros a distâncias diferentes fazem um pente; alinhados, não.
    {
        auto a = umMicro (aberta1x12, dinamico, 0.3f, 0.0f);
        a.micros[0].nivel = -8.0f;
        a.micros[1] = a.micros[0];
        a.micros[1].ligado = true;
        a.micros[1].distancia = 30.0f;
        a.micros[1].nivel = 6.0f;
        const auto d = desenha (a, sr, 10400.0 / sr);
        const double tau = (d.micros[1].atraso - d.micros[0].atraso) / sr;
        const double vale = 1.0 / (2.0 * tau), pico = 1.0 / tau;
        auto profundidade = [&] (const Ajustes& aj)
        {
            const auto h = impulso (aj, sr);
            return magnitudeDb (h, vale, sr) - magnitudeDb (h, pico, sr);
        };
        auto so1 = a;
        so1.micros[1].ligado = false;
        auto alinhados = a;
        alinhados.alinhar = true;
        auto invertido = a;
        invertido.micros[1].fase = true;
        const double base = profundidade (so1), pente = profundidade (a) - base, semPente = profundidade (alinhados) - base;
        const double trocado = profundidade (invertido) - base;
        std::printf ("      Pente (0 e 30 cm na 1x12): vale a %.0f Hz e pico a %.0f Hz; diferença %.1f dB (alinhados %.1f, com a fase invertida %.1f)\n",
                     vale, pico, pente, semPente, trocado);
        verifica (pente < -8.0 && semPente > -3.0 && trocado > 6.0,
                  "coluna nativa: dois micros a distâncias diferentes fazem pente; alinhados não; com a fase invertida os vales trocam com os picos");
    }

    // 7. Volumes: com a guitarra sintética, as colunas e os micros ficam perto uns dos outros (a
    // energia é a das IR) e perto de uma IR.
    {
        auto volumeDe = [&] (const Ajustes& a)
        {
            auto frase = sintetica::frase (sr);
            Coluna c;
            Caixa cx;
            c.prepara (sr, bloco);
            cx.escreve (desenha (a, sr, 10400.0 / sr));
            auto* x = frase.getWritePointer (0);
            for (int pos = 0; pos < frase.getNumSamples(); pos += bloco)
                c.processa (cx, x + pos, juce::jmin (bloco, frase.getNumSamples() - pos));
            return sintetica::volumeK (frase, 0, sr);
        };
        std::vector<double> v;
        juce::String texto;
        for (int t = 0; t < numTipos; ++t)
        {
            v.push_back (volumeDe (umMicro (t)));
            texto << juce::String (v.back(), 1) << "  ";
        }
        texto << "| micros ";
        for (int m = 0; m < numTiposMicro; ++m)
        {
            v.push_back (volumeDe (umMicro (fechada4x12, m)));
            texto << juce::String (v.back(), 1) << "  ";
        }
        auto tres = umMicro (fechada4x12);
        tres.micros[1].ligado = tres.micros[2].ligado = true;
        v.push_back (volumeDe (tres));
        texto << "| 3 micros " << juce::String (v.back(), 1);
        const auto [mn, mx] = std::minmax_element (v.begin(), v.end());
        std::printf ("      Volume K da guitarra sintética: colunas %s; espalhados %.1f dB\n", texto.toRawUTF8(), *mx - *mn);
        verifica (*mx - *mn < 3.0, "coluna nativa: as colunas e os micros soam perto uns dos outros (menos de 3 dB entre o mais baixo e o mais alto)");
    }

    // 7b. O breakup do altifalante (v0.45): com a saída do amp nativo como entrada (a frase, Drive 4 e Drive
    // 10 com a potência no máximo), a coluna com o breakup contra a mesma coluna linear (a entrada 40 dB
    // abaixo e o resultado subido 40 dB). Com o volume normal (Drive 4) não muda (0,2 dB); no máximo, com o
    // botão alto, comprime e junta harmónicos; o vintage parte antes do clássico e este antes do moderno.
    {
        struct Medida { double nivel = 0.0, residuo = -200.0; };
        auto mede = [&] (const Vec& entrada, int alt, float breakup)
        {
            auto a = umMicro (fechada4x12);
            a.altifalante = alt;
            a.breakup = breakup;
            auto corre = [&] (float escala)
            {
                Vec y (entrada);
                for (auto& v : y)
                    v *= escala;
                Coluna c;
                Caixa cx;
                c.prepara (sr, bloco);
                cx.escreve (desenha (a, sr, 10400.0 / sr));
                for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco)
                    c.processa (cx, y.data() + pos, (int) juce::jmin ((size_t) bloco, y.size() - pos));
                for (auto& v : y)
                    v /= escala;
                return y;
            };
            const auto lin = corre (0.01f), y = corre (1.0f);
            double el = 0.0, ey = 0.0, er = 0.0;
            for (size_t i = 0; i < y.size(); ++i)
            {
                el += (double) lin[i] * lin[i];
                ey += (double) y[i] * y[i];
                er += juce::square ((double) y[i] - lin[i]);
            }
            Medida m;
            m.nivel = 10.0 * std::log10 (ey / el);
            m.residuo = 10.0 * std::log10 (er / el + 1.0e-30);
            return m;
        };
        namespace an = testeAmpNativo;
        const auto frase = an::fraseVec (sr);
        double piorNormal = 0.0;
        Medida maxClassico, maxVintage, maxModerno, maxBotao0, maxBotao10;
        const char* nomesCanais[] = { "Clean", "Crunch", "Lead" };
        for (int canal = 0; canal < an::AN::numCanais; ++canal)
        {
            auto bn = an::botoes (4.0f);
            auto bm = an::botoes (10.0f);
            bm.potencia = 10.0f;
            const auto normal = an::correCom (canal, 1, frase, sr, bloco, bn, false, nullptr);
            const auto maximo = an::correCom (canal, 1, frase, sr, bloco, bm, false, nullptr);
            std::printf ("      Breakup, %s B: nível / resíduo (dB contra a coluna linear)", nomesCanais[canal]);
            for (int alt = 0; alt < numAltifalantes; ++alt)
            {
                const auto n = mede (normal, alt, 0.5f), m = mede (maximo, alt, 0.5f);
                piorNormal = juce::jmax (piorNormal, std::abs (n.nivel));
                std::printf (" | alt %d: D4 %+.2f/%.0f, máx %+.2f/%.0f", alt, n.nivel, n.residuo, m.nivel, m.residuo);
                if (canal == 2)
                    (alt == 0 ? maxClassico : alt == 1 ? maxModerno : maxVintage) = m;
            }
            std::printf ("\n");
            if (canal == 2)
            {
                maxBotao0 = mede (maximo, 0, 0.0f);
                maxBotao10 = mede (maximo, 0, 1.0f);
                std::printf ("      Breakup no Lead B no máximo, clássico: botão 0 %+.2f/%.0f, 5 %+.2f/%.0f, 10 %+.2f/%.0f dB\n",
                             maxBotao0.nivel, maxBotao0.residuo, maxClassico.nivel, maxClassico.residuo, maxBotao10.nivel, maxBotao10.residuo);
            }
        }
        verifica (piorNormal < 0.2, "coluna nativa: o breakup do altifalante não mexe no volume normal (Drive 4, 0,2 dB)");
        verifica (maxBotao10.nivel < -1.0 && maxBotao10.residuo > -30.0 && maxBotao0.residuo < maxClassico.residuo - 6.0,
                  "coluna nativa: com o breakup alto e o amp no máximo, o altifalante comprime e junta harmónicos");
        verifica (maxVintage.residuo > maxClassico.residuo + 3.0 && maxClassico.residuo > maxModerno.residuo + 3.0,
                  "coluna nativa: o vintage parte antes do clássico, e este antes do moderno");
    }

    // 8. Estados e presets antigos iguais; o canal com a coluna nativa já não precisa de IR.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        const bool semNada = ! p.params.state.hasProperty ("coluna0") && ! p.isColunaNativa (0);
        // Um estado com a coluna nativa ligada no Crunch, e de volta.
        p.setColunaNativa (1, liga (p.getColunaNativa (1), 1));
        juce::MemoryBlock comColuna;
        p.getStateInformation (comColuna);
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.setStateInformation (comColuna.getData(), (int) comColuna.getSize());
        const bool volta = q.isColunaNativa (1) && q.getColunaNativa (1) == p.getColunaNativa (1) && ! q.isColunaNativa (0);
        // O estado antigo (sem "coluna1") desliga-a.
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        const bool antigo = ! q.isColunaNativa (1) && ! q.params.state.hasProperty ("coluna1");
        verifica (semNada && volta && antigo, "coluna nativa: guarda-se no estado; um estado antigo (sem ela) abre com a IR, como antes");

        // O som de um estado antigo é igual amostra a amostra ao de um processador que nunca a teve.
        auto toca = [&] (BactoneProcessor& r)
        {
            r.setNativeAmp (1, true);
            liga (r, "amp", 1.0f);
            r.prepareToPlay (sr, bloco);
            return processaFrase (r, sr, bloco);
        };
        BactoneProcessor novo, velho;
        novo.setPlayConfigDetails (1, 2, sr, bloco);
        velho.setPlayConfigDetails (1, 2, sr, bloco);
        velho.setColunaNativa (1, liga (velho.getColunaNativa (1), 1));
        velho.setStateInformation (estado.getData(), (int) estado.getSize());
        const auto a = toca (novo), b = toca (velho);
        bool iguais = a.getNumSamples() == b.getNumSamples();
        for (int i = 0; iguais && i < a.getNumSamples(); ++i)
            iguais = a.getSample (0, i) == b.getSample (0, i);
        verifica (iguais, "coluna nativa: um estado antigo soa igual amostra a amostra (a coluna nativa não fica)");

        // Presets: um preset com modelos e sem "colunaN" abre com a IR; um gravado com ela traz-na; os de
        // fábrica do amp nativo ligam-na no canal deles.
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste coluna nativa");
        pasta.deleteRecursively();
        BactoneProcessor r;
        r.setPlayConfigDetails (1, 2, sr, bloco);
        r.prepareToPlay (sr, bloco);
        r.presets.setFolder (pasta);
        r.setNativeAmp (2, true);
        r.savePreset ("Sem coluna");
        r.setColunaNativa (2, liga (r.getColunaNativa (2), 2));
        r.savePreset ("Com coluna");
        r.presets.load ("Sem coluna");
        const bool semColuna = ! r.isColunaNativa (2);
        r.presets.load ("Com coluna");
        const bool comColunaP = r.isColunaNativa (2);
        r.presets.createFactoryPresetsIfEmpty();
        bool fabrica = true, algum = false;
        for (const auto& f : PresetManager::factoryList())
            if (f.nativo >= 0 && f.coluna >= 0)
            {
                algum = true;
                r.presets.load ("Sem coluna");
                r.presets.load (f.name);
                fabrica = fabrica && r.isColunaNativa (f.nativo) && r.getColunaNativa (f.nativo).tipo == f.coluna
                          && ! r.params.state.hasProperty ("colunaFabrica");
            }
        verifica (semColuna && comColunaP && algum && fabrica,
                  "coluna nativa: os presets guardam-na; os antigos abrem com a IR; os de fábrica do amp nativo ligam-na no canal deles");
        pasta.deleteRecursively();

        // Com a coluna nativa e sem IR, o amp nativo soa com coluna (antes: sem nenhuma).
        // Com o master a -12 dB (v0.52): a 0 dB o Lead nativo encosta ao limitador da saída, que faz agudos
        // depois da coluna e estragava a medida (a coluna é que se mede aqui).
        BactoneProcessor s;
        s.setPlayConfigDetails (1, 2, sr, bloco);
        liga (s, "amp", 2.0f);
        liga (s, "master", -12.0f);
        s.setNativeAmp (2, true);
        s.prepareToPlay (sr, bloco);
        const auto seco = processaFrase (s, sr, bloco);
        s.setColunaNativa (2, liga (s.getColunaNativa (2), 2));
        s.prepareToPlay (sr, bloco);
        const auto comCol = processaFrase (s, sr, bloco);
        auto agudos = [&] (const juce::AudioBuffer<float>& b)
        {
            Vec x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            // Em terços de oitava, 8 kHz (v0.45; antes uma só risca a 7 kHz, que mudava 3 dB com qualquer mexida no amp).
            return testeColunaNativa::bandaDb (x, 8000.0, sr) - testeColunaNativa::bandaDb (x, 1000.0, sr);
        };
        auto semBreakup = s.getColunaNativa (2);
        semBreakup.breakup = 0.0f;
        s.setColunaNativa (2, semBreakup);
        s.prepareToPlay (sr, bloco);
        const auto comColLinear = processaFrase (s, sr, bloco);
        std::printf ("      Amp nativo (Lead) sem IR: 8 kHz contra os médios sem coluna %.1f dB, com a coluna nativa %.1f dB (com o breakup a 0: %.1f)\n",
                     agudos (seco), agudos (comCol), agudos (comColLinear));
        // Com terços de oitava a queda é menor do que a da risca (~5 dB, e não ~10): o limiar desceu para 4 dB.
        verifica (agudos (comCol) < agudos (seco) - 4.0 && std::abs (agudos (comColLinear) - agudos (comCol)) < 0.2,
                  "coluna nativa: sem IR, o canal passa a soar com coluna (os agudos da distorção caem; o breakup não mexe)");
    }

    // 8b. Os controlos do painel chegam ao som (queixa de 7/12/2026: «estes controlos não fazem nada»):
    // no processador, a tocar e sem prepareToPlay pelo meio, como no painel. Amp nativo Clean, a 2x12
    // aberta e o micro como na captura do utilizador (dinâmico, 45 %, 15,4 cm, 43 graus).
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "amp", 0.0f);
        liga (p, "master", -12.0f);
        p.setNativeAmp (0, true);
        auto base = liga (p.getColunaNativa (0), 0);
        base.tipo = aberta2x12;
        base.micros[0].posicao = 0.45f;
        base.micros[0].distancia = 15.4f;
        base.micros[0].angulo = 43.0f;
        p.setColunaNativa (0, base);
        p.prepareToPlay (sr, bloco);
        processaFrase (p, sr, bloco);   // (aquece)
        auto ouve = [&] (std::function<void (Ajustes&)> muda, double hz)
        {
            auto a = base;
            muda (a);
            p.setColunaNativa (0, a);
            const auto b = processaFrase (p, sr, bloco);
            Vec x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            return bandaDb (x, hz, sr) - bandaDb (x, 1000.0, sr);
        };
        const double centro = ouve ([] (Ajustes& a) { a.micros[0].posicao = 0.0f; }, 4000.0);
        const double borda = ouve ([] (Ajustes& a) { a.micros[0].posicao = 1.0f; }, 4000.0);
        const double eixo = ouve ([] (Ajustes& a) { a.micros[0].angulo = 0.0f; }, 5000.0);
        const double fora = ouve ([] (Ajustes& a) { a.micros[0].angulo = 90.0f; }, 5000.0);
        const double perto = ouve ([] (Ajustes& a) { a.micros[0].distancia = 0.0f; }, 100.0);
        const double longe = ouve ([] (Ajustes& a) { a.micros[0].distancia = 30.0f; }, 100.0);
        std::printf ("      No processador (Clean nativo, 2x12 aberta): 4 kHz centro %.1f / borda %.1f; 5 kHz eixo %.1f / 90 graus %.1f; 100 Hz 0 cm %.1f / 30 cm %.1f dB\n",
                     centro, borda, eixo, fora, perto, longe);
        verifica (centro > borda + 4.0 && eixo > fora + 4.0 && perto > longe + 3.0,
                  "coluna nativa: no processador, a posição, o ângulo e a distância do micro mudam o som");
        // O nível de um micro sozinho é o volume da coluna (v0.56; antes a normalização comia-o).
        auto volume = [&] (float nivel)
        {
            auto a = base;
            a.micros[0].nivel = nivel;
            p.setColunaNativa (0, a);
            const auto b = processaFrase (p, sr, bloco);
            Vec x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            return bandaDb (x, 1000.0, sr);
        };
        const double v0 = volume (0.0f), v12 = volume (-12.0f);
        std::printf ("      Um micro, Nível 0 dB contra -12 dB: %.1f dB mais baixo\n", v0 - v12);
        verifica (std::abs (v0 - v12 - 12.0) < 1.0, "coluna nativa: com um micro só, o Nível sobe e desce a coluna");
    }

    // 9. Sem estalos: na coluna, trocar de coluna e mexer nos micros a tocar; no processador, IR <-> nativa.
    {
        auto toca = [&] (bool trocar)
        {
            Coluna c;
            Caixa cx;
            c.prepara (sr, bloco);
            auto a = umMicro (fechada4x12);
            cx.escreve (desenha (a, sr, 10400.0 / sr));
            Vec y ((size_t) (sr * 2.0));
            for (size_t i = 0; i < y.size(); ++i)
                y[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (double) i / sr);
            for (size_t pos = 0, k = 0; pos < y.size(); pos += (size_t) bloco, ++k)
            {
                if (trocar && k % 7 == 3)
                {
                    a.tipo = (int) ((k / 7) % numTipos);
                    a.micros[0].posicao = (float) ((k * 37) % 100) / 100.0f;
                    a.micros[0].distancia = (float) ((k * 13) % 30);
                    a.micros[1].ligado = (k / 7) % 2 == 1;
                    a.micros[1].fase = (k / 14) % 2 == 1;
                    cx.escreve (desenha (a, sr, 10400.0 / sr));
                }
                c.processa (cx, y.data() + pos, (int) juce::jmin ((size_t) bloco, y.size() - pos));
            }
            return maiorSalto2 (y, (size_t) (sr * 0.2));
        };
        const double parado = toca (false), aTrocar = toca (true);
        std::printf ("      Estalos (maior 2.ª diferença, Lá de 110 Hz): parado %.5f, a trocar de coluna e micros %.5f\n", parado, aTrocar);
        verifica (aTrocar < parado * 4.0, "coluna nativa: trocar de coluna, de micros e de posição a tocar não estala");

        auto noProcessador = [&] (bool trocar)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 1.0f);
            liga (p, "gate_on", 0.0f);
            liga (p, "master", -12.0f);   // v0.52: abaixo do limitador da saída (a 0 dB a coluna já encostava, e é o crossfade que se mede)
            p.setNativeAmp (1, true);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer midi;
            Vec saida;
            for (int k = 0; k < 400; ++k)
            {
                if (trocar && k % 40 == 20)
                {
                    auto a = p.getColunaNativa (1);
                    a = a.ligada ? (a.ligada = false, a) : liga (a, 1);
                    p.setColunaNativa (1, a);
                }
                b.clear();
                for (int i = 0; i < bloco; ++i)
                    b.setSample (0, i, 0.05f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (k * bloco + i) / sr));
                p.processBlock (b, midi);
                saida.insert (saida.end(), b.getReadPointer (0), b.getReadPointer (0) + bloco);
            }
            return maiorSalto2 (saida, (size_t) (sr * 0.3));
        };
        const double pParado = noProcessador (false), pTroca = noProcessador (true);
        std::printf ("      No processador (amp nativo, sem IR): parado %.5f, a ligar e desligar a coluna nativa %.5f\n", pParado, pTroca);
        verifica (pTroca < pParado * 4.0, "coluna nativa: ligar e desligar a coluna nativa a tocar não estala (crossfade)");
    }

   #if TONEDRAW_CONTA_RESERVAS
    // 10. Sem reservar memória na thread de áudio: a coluna com trocas de desenho, e o processador
    // com a coluna nativa, a troca IR <-> nativa e a troca de canal.
    {
        Coluna c;
        Caixa cx;
        c.prepara (sr, bloco);
        auto a = umMicro (fechada4x12);
        a.micros[1].ligado = a.micros[2].ligado = true;
        a.sala = 0.5f;
        std::vector<Desenho> desenhos;
        for (int t = 0; t < numTipos; ++t)
        {
            a.tipo = t;
            desenhos.push_back (desenha (a, sr, 10400.0 / sr));
        }
        Vec y ((size_t) bloco, 0.1f);
        reservasFeitas = 0;
        contaReservas = true;
        for (int k = 0; k < 60; ++k)
        {
            if (k % 5 == 0)
                cx.escreve (desenhos[(size_t) (k / 5) % desenhos.size()]);   // (a caixa não reserva)
            c.processa (cx, y.data(), bloco);
        }
        contaReservas = false;
        const int naColuna = reservasFeitas;

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.setNativeAmp (0, true);
        p.setNativeAmp (1, true);
        p.setColunaNativa (0, liga (p.getColunaNativa (0), 0));
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> b (2, bloco);
        juce::MidiBuffer midi;
        auto colunaLigada = liga (p.getColunaNativa (1), 1), colunaDesligada = colunaLigada;
        colunaDesligada.ligada = false;
        int noProcessador = 0;
        for (int k = 0; k < 200; ++k)
        {
            if (k % 30 == 10)
                p.setColunaNativa (1, (k / 30) % 2 == 0 ? colunaLigada : colunaDesligada);   // (fora da thread de áudio)
            if (k % 50 == 25)
                liga (p, "amp", (float) ((k / 50) % 2));
            for (int i = 0; i < bloco; ++i)
                b.setSample (0, i, 0.1f * (float) std::sin (0.05 * (k * bloco + i)));
            reservasFeitas = 0;
            contaReservas = k > 20;
            p.processBlock (b, midi);
            contaReservas = false;
            noProcessador += reservasFeitas;
        }
        verifica (naColuna == 0 && noProcessador == 0, "coluna nativa: não reserva memória na thread de áudio (trocas de desenho, IR <-> nativa, troca de canal)");
    }
   #endif

    // 11. O CPU: a coluna nativa contra uma convolução de uma IR (100 ms e 500 ms) do JUCE.
    {
        auto mede = [&] (auto&& processa)
        {
            Vec x ((size_t) bloco);
            juce::Random rng (3);
            for (auto& v : x)
                v = rng.nextFloat() * 0.2f - 0.1f;
            for (int k = 0; k < 200; ++k)
                processa (x.data());
            const auto inicio = juce::Time::getHighResolutionTicks();
            const int n = 2000;
            for (int k = 0; k < n; ++k)
                processa (x.data());
            return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / n * 1.0e6;
        };
        auto custoColuna = [&] (int micros, float sala)
        {
            Coluna c;
            Caixa cx;
            c.prepara (sr, bloco);
            auto a = umMicro (fechada4x12);
            for (int k = 1; k < micros; ++k)
                a.micros[(size_t) k].ligado = true;
            a.sala = sala;
            cx.escreve (desenha (a, sr, 10400.0 / sr));
            return mede ([&] (float* x) { c.processa (cx, x, bloco); });
        };
        auto custoIr = [&] (double segundos)
        {
            juce::dsp::Convolution conv;
            juce::dsp::ProcessSpec spec { sr, (juce::uint32) bloco, 1 };
            conv.prepare (spec);
            juce::AudioBuffer<float> ir (1, (int) (segundos * sr));
            juce::Random rng (5);
            for (int i = 0; i < ir.getNumSamples(); ++i)
                ir.setSample (0, i, (rng.nextFloat() - 0.5f) * std::exp (-6.0f * (float) i / (float) ir.getNumSamples()));
            conv.loadImpulseResponse (std::move (ir), sr, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no,
                                      juce::dsp::Convolution::Normalise::no);
            // A IR carrega noutra thread: espera que entre.
            Vec x ((size_t) bloco, 0.0f);
            for (int k = 0; k < 400; ++k)
            {
                float* canais[] { x.data() };
                juce::dsp::AudioBlock<float> b (canais, 1, (size_t) bloco);
                conv.process (juce::dsp::ProcessContextReplacing<float> (b));
                juce::Thread::sleep (1);
            }
            return mede ([&] (float* xx)
            {
                float* canais[] { xx };
                juce::dsp::AudioBlock<float> b (canais, 1, (size_t) bloco);
                conv.process (juce::dsp::ProcessContextReplacing<float> (b));
            });
        };
        const double um = custoColuna (1, 0.0f), tres = custoColuna (3, 0.5f), ir100 = custoIr (0.1), ir500 = custoIr (0.5);
        std::printf ("      CPU por bloco de %d a %.0f Hz: coluna nativa 1 micro %.1f us, 3 micros com sala %.1f us; IR de 100 ms %.1f us, de 500 ms %.1f us\n",
                     bloco, sr, um, tres, ir100, ir500);
        verificaTempo (tres < 60.0, "coluna nativa: 3 micros com sala gastam menos de 60 us por bloco de 256 (perto de uma IR de 500 ms no Windows)");
    }

    // 12. Outras taxas: as curvas não mudam (44,1 e 96 kHz contra 48 kHz, até 5 kHz).
    {
        const auto a = umMicro (fechada4x12);
        const auto h48 = impulso (a, 48000.0), h44 = impulso (a, 44100.0), h96 = impulso (a, 96000.0, 16384);
        double pior = 0.0;
        for (double f : { 100.0, 250.0, 630.0, 1600.0, 2500.0, 4000.0 })
        {
            const double r = rel (h48, f, 48000.0);
            pior = std::max ({ pior, std::abs (rel (h44, f, 44100.0) - r), std::abs (rel (h96, f, 96000.0) - r) });
        }
        std::printf ("      Outras taxas: a maior diferença da curva (100 Hz a 4 kHz) contra 48 kHz é %.2f dB\n", pior);
        verifica (pior < 1.0, "coluna nativa: a 44,1 e 96 kHz a curva fica a menos de 1 dB da de 48 kHz");
    }
}
