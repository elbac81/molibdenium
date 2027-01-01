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
}
