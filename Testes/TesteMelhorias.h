#pragma once

// (v1.28) O Metal do Overdrive mais limpo na qualidade Normal, e o Auto-wah novo que entra com o Volume estável.
inline void testaMelhorias (double sr, int bloco)
{
    // O Metal contra o Laranja (a outra distorção que fazia mais ruído inarmónico), com uma nota aguda e o Drive no máximo.
    {
        auto mede = [sr] (int voz)
        {
            return aliasingDb ([voz] (BactoneProcessor& p)
                               {
                                   liga (p, "gate_on", 0.0f);
                                   liga (p, "od_on", 1.0f);
                                   liga (p, "od_voice", (float) voz);
                                   liga (p, "od_drive", 10.0f);
                                   liga (p, "od_quality", 0.0f);
                               }, sr, 1244.5, 0.25f, 40);
        };
        const double metal = mede (fx::Overdrive::metal), laranja = mede (fx::Overdrive::laranja);
        std::printf ("      Overdrive na Normal, Drive a 10, aliasing a 1245 Hz: Metal %.1f dB, Laranja %.1f dB\n", metal, laranja);
        verifica (metal < -66.0 && laranja < -70.0, "overdrive (v1.28): na Normal, o Metal fica abaixo de -66 dB de aliasing (eram -60) e o Laranja de -70 (eram -65)");
    }
    // Um Auto-wah posto na fila entra com um som pronto, que traz o Volume estável; um que já lá estava, guardado sem ele, fica como era.
    {
        BactoneProcessor p;
        p.prepareToPlay (sr, bloco);
        auto estavel = [] (BactoneProcessor& q) { return q.params.getRawParameterValue ("awah_estavel")->load() > 0.5f; };
        const bool deOrigem = estavel (p);
        auto editor = abreEditor (p);
        auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        for (const auto& outro : p.getNaFila (p.filaDe ("AUTO-WAH")))
            if (p.estaNaFila (outro))
                palco->removePedal (outro);
        const bool novo = palco->poePedal ("AUTO-WAH") && estavel (p);
        BactoneProcessor q;
        liga (q, "awah_on", 1.0f);
        liga (q, "awah_sens", 7.0f);
        juce::MemoryBlock estado;
        q.getStateInformation (estado);
        BactoneProcessor r;
        r.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (! deOrigem && novo && ! estavel (r), "auto-wah (v1.28): um novo entra com o Volume estável, um guardado sem ele fica como era");
    }
    // O Corpo: a 50 enche os graves-médios e alivia 1 kHz sem mudar o volume; a 0 o som passa igual ao bit.
    {
        auto banda = [sr] (double hz, float valor)
        {
            fx::CorpoColuna c;
            c.prepare (sr);
            std::vector<float> x ((size_t) sr);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = (float) (0.1 * std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr));
            c.process (x.data(), nullptr, (int) x.size(), valor);
            float m = 0.0f;
            for (size_t i = x.size() / 2; i < x.size(); ++i)
                m = juce::jmax (m, std::abs (x[i]));
            return 20.0 * std::log10 (m / 0.1);
        };
        const double cheio = banda (170.0, 0.5f), nariz = banda (1050.0, 0.5f), agudo = banda (7777.0, 0.5f), nada = banda (1050.0, 0.0f);
        std::printf ("      Corpo a 50: %+.1f dB a 170 Hz, %+.1f a 1050, %+.1f a 7777; a 0: %+.4f\n", cheio, nariz, agudo, nada);
        verifica (cheio > 1.5 && nariz < -3.0 && std::abs (agudo) < 1.6 && std::abs (nada) < 1.0e-3, "coluna (v1.28): o Corpo enche os graves-médios e alivia o som anasalado, e a 0 não mexe");
        const BactoneProcessor p;
        verifica (std::abs (p.params.getRawParameterValue ("cab_corpo")->load() - 50.0f) < 0.01f, "coluna (v1.28): o Corpo vem ligado de origem");
    }
}
