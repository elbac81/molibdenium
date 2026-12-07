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
    { "DRIVE", { 30.71f, 45.43f, 41.24f, 41.24f }, { 43.91f, 90.09f, 14.84f, 11.00f }, 9.50f, 0xffffd9b8 },
    { "TONE", { 121.38f, 45.43f, 41.24f, 41.24f }, { 134.58f, 90.09f, 14.84f, 11.00f }, 9.50f, 0xffffd9b8 },
    { "LEVEL", { 212.04f, 45.43f, 41.24f, 41.24f }, { 217.86f, 90.09f, 29.59f, 11.00f }, 9.50f, 0xffffd9b8 },
    { "BASS", { 56.14f, 138.00f, 22.35f, 22.35f }, { 59.89f, 162.34f, 14.84f, 11.00f }, 9.50f, 0xffffd9b8 },
    { "MID", { 130.81f, 138.00f, 22.35f, 22.35f }, { 134.56f, 162.34f, 14.84f, 11.00f }, 9.50f, 0xffffd9b8 },
    { "FREQ.", { 205.47f, 138.00f, 22.35f, 22.35f }, { 209.22f, 162.34f, 14.84f, 11.00f }, 9.50f, 0xffffd9b8 },
};
inline constexpr Chip chips_overdrive[] = {
    { "SMOOTH", { 26.77f, 188.00f, 48.34f, 10.00f }, { 26.77f, 190.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "MID", { 83.11f, 188.00f, 26.13f, 10.00f }, { 83.11f, 190.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "TRANSP.", { 117.23f, 188.00f, 48.55f, 10.00f }, { 117.23f, 190.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "CLASSIC", { 173.78f, 188.00f, 47.77f, 10.00f }, { 173.78f, 190.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "CUT", { 229.55f, 188.00f, 27.69f, 10.00f }, { 229.55f, 190.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "SILICON", { 42.42f, 208.00f, 45.14f, 10.00f }, { 42.42f, 210.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "GERMANIUM", { 95.56f, 208.00f, 65.17f, 10.00f }, { 95.56f, 210.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "LED", { 168.73f, 208.00f, 25.69f, 10.00f }, { 168.73f, 210.50f, 5.00f, 5.00f }, 0xffffb060 },
    { "ASYM.", { 202.42f, 208.00f, 39.16f, 10.00f }, { 202.42f, 210.50f, 5.00f, 5.00f }, 0xffffb060 },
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
inline constexpr Botao botoes_delay[] = {
    { "MIX", { 41.17f, 93.40f, 38.96f, 38.96f }, { 48.45f, 135.77f, 24.39f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "FEEDBACK", { 122.50f, 93.40f, 38.96f, 38.96f }, { 129.78f, 135.77f, 24.39f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "TIME", { 203.84f, 93.40f, 38.96f, 38.96f }, { 205.94f, 135.77f, 34.77f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "LOW CUT", { 28.81f, 178.00f, 22.35f, 22.35f }, { 26.33f, 202.34f, 27.31f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "HIGH CUT", { 96.81f, 178.00f, 22.35f, 22.35f }, { 90.36f, 202.34f, 35.27f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "PING-PONG", { 164.81f, 178.00f, 22.35f, 22.35f }, { 163.80f, 202.34f, 24.39f, 11.00f }, 9.50f, 0xffe3e6ea },
    { "DUCKING", { 232.81f, 178.00f, 22.35f, 22.35f }, { 234.86f, 202.34f, 18.25f, 11.00f }, 9.50f, 0xffe3e6ea },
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
    { "OVERDRIVE", botoes_overdrive, 6, chips_overdrive, 9, luzes_overdrive, 1, pes_overdrive, 1 },
    { "BOOST", botoes_boost, 3, nullptr, 0, luzes_boost, 1, pes_boost, 1 },
    { "EQ", nullptr, 0, nullptr, 0, luzes_eq, 1, pes_eq, 1 },
    { "CHORUS", botoes_chorus, 3, nullptr, 0, luzes_chorus, 1, pes_chorus, 1 },
    { "TREMOLO", botoes_tremolo, 2, chips_tremolo, 6, luzes_tremolo, 1, pes_tremolo, 1 },
    { "DELAY", botoes_delay, 7, nullptr, 0, luzes_delay, 2, pes_delay, 2 },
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
