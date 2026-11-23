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
    constexpr int octaverOn  = 24;
    constexpr int octaverOff = 25;

    // MiniLab: faders e rotativos (0..127 varre o controlo todo, como no Rabea;
    // as gamas curtas ficam limitadas no próprio MiniLab, memória User 5)
    constexpr int bass     = 82;   // fader 1 (EQ Lo)
    constexpr int mid      = 83;   // fader 2 (EQ Lo-Mid)
    constexpr int treble   = 85;   // fader 3 (EQ Hi-Mid)
    // O fader 4 (CC 17) mexia na Presença, que saiu com o amp interno: está livre.
    constexpr int gain     = 74;   // rotativo 1
    constexpr int delayMix = 93;   // rotativo 5
    constexpr int delayFb  = 18;   // rotativo 6
    constexpr int fuzzDrive = 71;  // rotativo 2 (no Rabea: Fuzz Colossus)
    constexpr int octLevel  = 76;  // rotativo 3 (Oct Down do Chaos Bed)
    constexpr int octDry    = 77;  // rotativo 4 (Octave Direct Level)

    // Pedal de expressão (EHX CNTL na entrada Control do MiniLab). No Rabea era o CC 11.
    constexpr int expression = 11;

    // Pads do MiniLab (Bank A): notas 36 a 40, como no Rabea. Cada nota alterna um pedal.
    // Aceita as notas em qualquer canal (no MiniLab vêm no canal 10).
    constexpr int padBoost   = 36;   // pad 1 (no Rabea: Overdrive)
    constexpr int padOctaver = 37;   // pad 2
    constexpr int padFuzz    = 38;   // pad 3
    constexpr int padReverb  = 39;   // pad 4
    constexpr int padDelay   = 40;   // pad 5
    constexpr int padCompressor = 41;   // pad 6: compressor, como no Rabea
    constexpr int padTap     = 42;   // pad 7: Tap do arpejador
    constexpr int padLooper  = 43;   // pad 8: botão do looper (gravar / tocar / sobrepor)
}
