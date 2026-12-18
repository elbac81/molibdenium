// Bancada do Overdrive: passa um ficheiro de amostras (float32, mono, cru) só pelo fx::Overdrive.
// uso: bancada_od entrada.f32 saida.f32 sr voz drive tom nivel graves qualidade diodo medios mediosHz mistura aperto alim [volts corteAgudos brilho serie onde amp gravesB3 tipoTom tomGraves ganho limpoHz]
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Pedais.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main (int argc, char** argv)
{
    if (argc < 16) { std::printf ("argumentos a menos\n"); return 1; }
    const double sr = std::atof (argv[3]);
    const int voz = std::atoi (argv[4]);
    const float drive = (float) std::atof (argv[5]), tom = (float) std::atof (argv[6]), nivel = (float) std::atof (argv[7]), graves = (float) std::atof (argv[8]);
    const int qualidade = std::atoi (argv[9]);
    fx::Overdrive::Extras e;
    e.diodo = std::atoi (argv[10]);
    e.medios = (float) std::atof (argv[11]);
    e.mediosHz = (float) std::atof (argv[12]);
    e.mistura = (float) std::atof (argv[13]);
    e.apertoHz = (float) std::atof (argv[14]);
    e.alimentacao = std::atoi (argv[15]);
    if (argc > 16) e.voltsFS = (float) std::atof (argv[16]);
    if (argc > 17) e.corteAgudosHz = (float) std::atof (argv[17]);
    if (argc > 18) e.brilho = (float) std::atof (argv[18]);
    if (argc > 19) e.serie = std::atoi (argv[19]);
    if (argc > 20) e.ondeCorta = std::atoi (argv[20]);
    if (argc > 21) e.ampOp = std::atoi (argv[21]);
    if (argc > 22) e.graves = std::atoi (argv[22]);
    if (argc > 23) e.tipoTom = std::atoi (argv[23]);
    if (argc > 24) e.tomGraves = (float) std::atof (argv[24]);
    if (argc > 25) e.ganho = std::atoi (argv[25]);
    if (argc > 26) e.limpoHz = (float) std::atof (argv[26]);
    FILE* f = std::fopen (argv[1], "rb");
    if (f == nullptr) return 2;
    std::fseek (f, 0, SEEK_END);
    const long n = std::ftell (f) / 4;
    std::fseek (f, 0, SEEK_SET);
    std::vector<float> x ((size_t) n);
    if (std::fread (x.data(), 4, (size_t) n, f) != (size_t) n) return 3;
    std::fclose (f);
    if (const char* j = std::getenv ("JOELHO")) fx::Overdrive::joelhoDist = std::atof (j);
    fx::Overdrive od;
    const int bloco = 256;
    od.prepare (sr, bloco);
    // meio segundo de silêncio primeiro, para as rampas dos botões assentarem
    std::vector<float> z ((size_t) (sr / 2), 0.0f);
    for (size_t pos = 0; pos < z.size(); pos += (size_t) bloco)
        od.process (z.data() + pos, (int) std::min ((size_t) bloco, z.size() - pos), true, drive, tom, nivel, voz, graves, qualidade, e);
    for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
        od.process (x.data() + pos, (int) std::min ((size_t) bloco, x.size() - pos), true, drive, tom, nivel, voz, graves, qualidade, e);
    f = std::fopen (argv[2], "wb");
    std::fwrite (x.data(), 4, x.size(), f);
    std::fclose (f);
    std::printf ("latencia %d\n", od.getQualityLatency (qualidade));
    return 0;
}
