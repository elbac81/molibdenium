// Gerado por preparar-juce.py a partir das maquetas aprovadas (05/12/2026). Não editar à mão.
// Posições em px CSS de um pedal de 284 x 418 (+9 do rebordo), a contar do canto de cima à esquerda.
#pragma once
#include <array>
namespace desenho
{
struct Caixa { float x, y, w, h; };
struct Botao { const char* nome; Caixa disco; Caixa valor; float letra; unsigned cor; };
struct Chip { const char* texto; Caixa caixa; Caixa luz; unsigned cor; };
struct Luz { Caixa caixa; unsigned cor; };
struct Pedal
{
    const char* chave;
    const Botao* botoes; int nBotoes;
    const Chip* chips; int nChips;
    const Luz* luzes; int nLuzes;
    const Caixa* pes; int nPes;
};
inline constexpr Botao botoes_compressor[] = {
    { "SUSTAIN", { 21.36f, 115.59f, 57.28f, 57.28f }, { 41.41f, 176.47f, 17.19f, 14.00f }, 11.00f, 0xffe0a070 },
    { "LEVEL", { 113.36f, 115.59f, 57.28f, 57.28f }, { 124.86f, 176.47f, 34.27f, 14.00f }, 11.00f, 0xffe0a070 },
    { "MIX", { 205.36f, 115.59f, 57.28f, 57.28f }, { 216.31f, 176.47f, 35.36f, 14.00f }, 11.00f, 0xffe0a070 },
    { "ATTACK", { 68.08f, 215.47f, 45.83f, 45.83f }, { 75.41f, 264.78f, 31.17f, 11.00f }, 9.50f, 0xffe0a070 },
    { "RELEASE", { 170.08f, 215.47f, 45.83f, 45.83f }, { 178.69f, 264.78f, 28.63f, 11.00f }, 9.50f, 0xffe0a070 },
};
inline constexpr Luz luzes_compressor[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffffb43a },
};
inline constexpr Caixa pes_compressor[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_octaver[] = {
    { "DOWN", { 27.08f, 41.47f, 45.83f, 45.83f }, { 37.80f, 90.78f, 24.39f, 11.00f }, 9.50f, 0xff3b2a18 },
    { "UP", { 119.08f, 41.47f, 45.83f, 45.83f }, { 129.80f, 90.78f, 24.39f, 11.00f }, 9.50f, 0xff3b2a18 },
    { "DRY", { 211.08f, 41.47f, 45.83f, 45.83f }, { 221.80f, 90.78f, 24.39f, 11.00f }, 9.50f, 0xff3b2a18 },
};
inline constexpr Chip chips_octaver[] = {
    { "CLASSIC", { 85.77f, 120.00f, 52.17f, 11.00f }, { 85.77f, 123.00f, 5.00f, 5.00f }, 0xffff4a1f },
    { "MODERN", { 145.94f, 120.00f, 52.30f, 11.00f }, { 145.94f, 123.00f, 5.00f, 5.00f }, 0xffff4a1f },
};
inline constexpr Luz luzes_octaver[] = {
    { { 52.66f, 296.00f, 8.00f, 8.00f }, 0xffff4a1f },
    { { 137.98f, 296.00f, 8.00f, 8.00f }, 0xffff4a1f },
    { { 223.33f, 296.00f, 8.00f, 8.00f }, 0xffff4a1f },
};
inline constexpr Caixa pes_octaver[] = {
    { 28.61f, 324.95f, 56.11f, 56.11f },
    { 113.94f, 324.95f, 56.11f, 56.11f },
    { 199.28f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_overdrive[] = {
    { "DRIVE", { 23.82f, 59.57f, 55.00f, 55.00f }, { 42.73f, 118.14f, 17.19f, 14.00f }, 11.00f, 0xffffd9b8 },
    { "TONE", { 114.49f, 59.57f, 55.00f, 55.00f }, { 133.41f, 118.14f, 17.19f, 14.00f }, 11.00f, 0xffffd9b8 },
    { "LEVEL", { 205.15f, 59.57f, 55.00f, 55.00f }, { 215.52f, 118.14f, 34.27f, 14.00f }, 11.00f, 0xffffd9b8 },
    // (v0.56, à mão) Os dois seletores rotativos: a voz e os díodos (os nomes à volta desenha-os o programa).
    { "VOICE", { 52.00f, 168.00f, 40.00f, 40.00f }, { 32.00f, 212.00f, 80.00f, 12.00f }, 9.50f, 0xffffd9b8 },
    { "DIODES", { 192.00f, 168.00f, 40.00f, 40.00f }, { 172.00f, 212.00f, 80.00f, 12.00f }, 9.50f, 0xffffd9b8 },
};
inline constexpr Luz luzes_overdrive[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffff3b30 },
};
inline constexpr Caixa pes_overdrive[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_boost[] = {
    { "LEVEL", { 25.94f, 69.50f, 48.13f, 48.13f }, { 29.05f, 121.13f, 41.89f, 11.00f }, 9.50f, 0xfffff1d6 },
    { "TONE", { 117.94f, 69.50f, 48.13f, 48.13f }, { 134.58f, 121.13f, 14.84f, 11.00f }, 9.50f, 0xfffff1d6 },
    { "FOCUS", { 209.94f, 69.50f, 48.13f, 48.13f }, { 226.58f, 121.13f, 14.84f, 11.00f }, 9.50f, 0xfffff1d6 },
};
inline constexpr Luz luzes_boost[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffffb43a },
};
inline constexpr Caixa pes_boost[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Luz luzes_eq[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffff3b30 },
};
inline constexpr Caixa pes_eq[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_chorus[] = {
    { "RATE", { 27.26f, 43.50f, 48.10f, 48.10f }, { 36.39f, 95.09f, 29.86f, 11.00f }, 9.50f, 0xfff3f1dc },
    { "DEPTH", { 117.94f, 43.50f, 48.10f, 48.10f }, { 129.80f, 95.09f, 24.39f, 11.00f }, 9.50f, 0xfff3f1dc },
    { "MIX", { 208.59f, 43.50f, 48.10f, 48.10f }, { 220.45f, 95.09f, 24.39f, 11.00f }, 9.50f, 0xfff3f1dc },
};
inline constexpr Luz luzes_chorus[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffff3b30 },
};
inline constexpr Caixa pes_chorus[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_tremolo[] = {
    { "RATE", { 42.06f, 49.64f, 61.88f, 61.88f }, { 55.70f, 115.16f, 34.58f, 14.00f }, 11.00f, 0xff1d1f23 },
    { "DEPTH", { 180.06f, 49.64f, 61.88f, 61.88f }, { 196.88f, 115.16f, 28.25f, 14.00f }, 11.00f, 0xff1d1f23 },
};
inline constexpr Chip chips_tremolo[] = {
    { "FREE", { 44.30f, 273.00f, 30.75f, 10.00f }, { 44.30f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
    { "1/4", { 83.05f, 273.00f, 22.75f, 10.00f }, { 83.05f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
    { "1/8·", { 113.80f, 273.00f, 25.88f, 10.00f }, { 113.80f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
    { "1/8", { 147.67f, 273.00f, 22.55f, 10.00f }, { 147.67f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
    { "1/8³", { 178.22f, 273.00f, 26.91f, 10.00f }, { 178.22f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
    { "1/16", { 213.13f, 273.00f, 26.56f, 10.00f }, { 213.13f, 275.50f, 5.00f, 5.00f }, 0xffe01b10 },
};
inline constexpr Luz luzes_tremolo[] = {
    { { 88.00f, 355.00f, 9.00f, 9.00f }, 0xffe01b10 },
};
inline constexpr Caixa pes_tremolo[] = {
    { 113.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_delay[] = {   // (v0.62: 9 botões; a cara foi refeita à mão, não pelo preparar-juce.py)
    { "MIX", { 16.02f, 93.40f, 38.96f, 38.96f }, { 18.11f, 135.77f, 34.77f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "FEEDBACK", { 87.02f, 93.40f, 38.96f, 38.96f }, { 89.11f, 135.77f, 34.77f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "TIME", { 158.02f, 93.40f, 38.96f, 38.96f }, { 160.12f, 135.77f, 34.77f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "TAPE", { 229.02f, 93.40f, 38.96f, 38.96f }, { 231.12f, 135.77f, 34.77f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "LOW CUT", { 25.82f, 178.00f, 22.35f, 22.35f }, { 19.36f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "HIGH CUT", { 78.33f, 178.00f, 22.35f, 22.35f }, { 71.86f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "WIDTH", { 130.82f, 178.00f, 22.35f, 22.35f }, { 124.36f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "DIFFUSION", { 183.32f, 178.00f, 22.35f, 22.35f }, { 176.87f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "DUCKING", { 235.82f, 178.00f, 22.35f, 22.35f }, { 229.37f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
};
inline constexpr Luz luzes_delay[] = {
    { { 112.00f, 355.00f, 9.00f, 9.00f }, 0xffff3b30 },
    { { 163.00f, 355.00f, 9.00f, 9.00f }, 0xffff3b30 },
};
inline constexpr Caixa pes_delay[] = {
    { 32.95f, 324.95f, 56.11f, 56.11f },
    { 194.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Botao botoes_reverb[] = {
    { "DECAY", { 108.35f, 43.57f, 55.00f, 55.00f }, { 122.77f, 102.14f, 26.19f, 14.00f }, 11.00f, 0xffdfe8ff },
    { "MIX", { 28.81f, 144.00f, 22.35f, 22.35f }, { 27.80f, 168.34f, 24.39f, 11.00f }, 9.50f, 0xffdfe8ff },
    { "PRE-DELAY", { 96.81f, 144.00f, 22.35f, 22.35f }, { 93.67f, 168.34f, 28.63f, 11.00f }, 9.50f, 0xffdfe8ff },
    { "LOW CUT", { 164.81f, 144.00f, 22.35f, 22.35f }, { 162.33f, 168.34f, 27.31f, 11.00f }, 9.50f, 0xffdfe8ff },
    { "HIGH CUT", { 232.81f, 144.00f, 22.35f, 22.35f }, { 226.36f, 168.34f, 35.27f, 11.00f }, 9.50f, 0xffdfe8ff },
};
inline constexpr Luz luzes_reverb[] = {
    { { 112.00f, 355.00f, 9.00f, 9.00f }, 0xff8fb4ff },
    { { 163.00f, 355.00f, 9.00f, 9.00f }, 0xff8fb4ff },
};
inline constexpr Caixa pes_reverb[] = {
    { 32.95f, 324.95f, 56.11f, 56.11f },
    { 194.95f, 324.95f, 56.11f, 56.11f },
};
inline constexpr Pedal pedais[] = {
    { "COMPRESSOR", botoes_compressor, 5, nullptr, 0, luzes_compressor, 1, pes_compressor, 1 },
    { "OCTAVER", botoes_octaver, 3, chips_octaver, 2, luzes_octaver, 3, pes_octaver, 3 },
    { "OVERDRIVE", botoes_overdrive, 5, nullptr, 0, luzes_overdrive, 1, pes_overdrive, 1 },
    { "BOOST", botoes_boost, 3, nullptr, 0, luzes_boost, 1, pes_boost, 1 },
    { "EQ", nullptr, 0, nullptr, 0, luzes_eq, 1, pes_eq, 1 },
    { "CHORUS", botoes_chorus, 3, nullptr, 0, luzes_chorus, 1, pes_chorus, 1 },
    { "TREMOLO", botoes_tremolo, 2, chips_tremolo, 6, luzes_tremolo, 1, pes_tremolo, 1 },
    { "DELAY", botoes_delay, 9, nullptr, 0, luzes_delay, 2, pes_delay, 2 },
    { "REVERB", botoes_reverb, 5, nullptr, 0, luzes_reverb, 2, pes_reverb, 2 },
};
// A agulha do VU do compressor: o mostrador, o eixo e a ponta (no desenho, a -14 graus).
inline constexpr Caixa vuCaixa = { 59.11f, 25.11f, 165.36f, 67.08f };
inline constexpr float vuEixoX = 106.00f, vuEixoY = 120.00f, vuRaio = 98.00f, vuTraco = 1.60f;
inline constexpr Caixa visorDelay = { 110.66f, 34.00f, 39.00f, 26.00f };
inline constexpr float visorLetra = 20.00f;
inline constexpr unsigned visorCor = 0xffe3e6ea;
inline constexpr Caixa syncDelay = { 126.03f, 222.00f, 31.94f, 20.00f }, syncLuz = { 140.75f, 238.00f, 4.00f, 4.00f };
inline constexpr std::array<Caixa, 3> formasTrem { { { 85.00f, 246.00f, 34.00f, 20.00f }, { 125.00f, 246.00f, 34.00f, 20.00f }, { 165.00f, 246.00f, 34.00f, 20.00f } } };
inline constexpr std::array<Caixa, 7> eqCalhas { { { 45.50f, 50.00f, 5.00f, 170.00f }, { 76.83f, 50.00f, 5.00f, 170.00f }, { 108.16f, 50.00f, 5.00f, 170.00f }, { 139.50f, 50.00f, 5.00f, 170.00f }, { 170.83f, 50.00f, 5.00f, 170.00f }, { 202.16f, 50.00f, 5.00f, 170.00f }, { 233.50f, 50.00f, 5.00f, 170.00f } } };
inline constexpr std::array<Caixa, 7> eqValores { { { 30.00f, 225.00f, 36.00f, 12.00f }, { 61.33f, 225.00f, 36.00f, 12.00f }, { 92.66f, 225.00f, 36.00f, 12.00f }, { 124.00f, 225.00f, 36.00f, 12.00f }, { 155.33f, 225.00f, 36.00f, 12.00f }, { 186.66f, 225.00f, 36.00f, 12.00f }, { 218.00f, 225.00f, 36.00f, 12.00f } } };
inline constexpr float eqValorLetra = 9.00f;
inline constexpr unsigned eqValorCor = 0xffd2d6dc;
}
