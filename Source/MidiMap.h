#pragma once

// Mapeamento MIDI do Bactone: os mesmos CC que o Rabea usa (ver as notas do painel
// do Rabea, secção 3), para os mesmos controladores servirem nos dois.
// Aceita CC em qualquer canal.
namespace MidiMap
{
    // Chocolate: botões (dispara com valor >= triggerMin, como o cc_gatilho_min do painel)
    constexpr int triggerMin = 1;
    constexpr int ampPrev    = 20;   // Clean <- Crunch <- Lead (não dá a volta)
    constexpr int ampNext    = 21;   // Clean -> Crunch -> Lead
    constexpr int boostOn    = 22;   // no Rabea: Overdrive
    constexpr int boostOff   = 23;
    constexpr int delayOn    = 26;
    constexpr int delayOff   = 27;
    // CC 24/25 (Octaver) ainda não têm efeito no Bactone.

    // MiniLab: faders e rotativos (0..127 varre o controlo todo, como no Rabea;
    // as gamas curtas ficam limitadas no próprio MiniLab, memória User 5)
    constexpr int bass     = 82;   // fader 1 (EQ Lo)
    constexpr int mid      = 83;   // fader 2 (EQ Lo-Mid)
    constexpr int treble   = 85;   // fader 3 (EQ Hi-Mid)
    constexpr int presence = 17;   // fader 4 (EQ Hi, 5 kHz no Rabea)
    constexpr int gain     = 74;   // rotativo 1
    constexpr int delayMix = 93;   // rotativo 5
    constexpr int delayFb  = 18;   // rotativo 6
}
