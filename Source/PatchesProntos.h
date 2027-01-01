#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "NamModel.h"

// Os modelos NAM e as IR dos patches, já lidos e preparados (v1.05): chamar um patch passa a ser imediato, e o amp, a
// coluna e os pedais mudam ao mesmo tempo. Uma thread própria, com pouca prioridade, lê os ficheiros dos patches e
// mantém um exemplar pronto de cada modelo; quem chama um patch leva-o e ela faz outro. Um modelo tem memória do som, por
// isso não se partilha entre canais.
namespace patches
{
    struct ChaveNam
    {
        juce::String caminho;
        juce::int64 data = 0;   // quando o ficheiro mudou: um modelo trocado por outro com o mesmo nome não serve
        double taxa = 48000.0;
        int bloco = 0, qualidade = 0, teto = 4;
        bool lite = false, amp = true;
        auto tudo() const { return std::tie (caminho, data, taxa, bloco, qualidade, teto, lite, amp); }
        bool operator< (const ChaveNam& o) const { return tudo() < o.tudo(); }
        std::unique_ptr<NamModel> carrega() const;
    };

    struct IrPronta { juce::AudioBuffer<float> ir; double taxa = 48000.0; float corpoDb = 0.0f; };   // corpoDb: ver fx::CorpoColuna
    struct ChaveIr
    {
        juce::String caminho;
        juce::int64 data = 0;
        double taxa = 0.0;   // a do programa (0: ainda não se sabe, fica à da IR)
        bool faseMinima = false;
        auto tudo() const { return std::tie (caminho, data, taxa, faseMinima); }
        bool operator< (const ChaveIr& o) const { return tudo() < o.tudo(); }
        bool operator== (const ChaveIr& o) const { return tudo() == o.tudo(); }
    };

    // O que é preciso para ter tudo pronto, com as definições de agora.
    struct Pedido
    {
        std::vector<juce::File> ficheiros;   // os patches
        double taxa = 48000.0, taxaIr = 0.0;   // (a das IR é 0 enquanto o programa não sabe a da placa)
        int bloco = 0, qualidade = 0, teto = 4;
        bool lite = false, faseMinima = false;
        ChaveNam nam (const juce::File&, bool amp) const;
        ChaveIr ir (const juce::File&) const;
    };

    class Prontos : private juce::Thread
    {
    public:
        Prontos();
        ~Prontos() override;

        // A thread que os mantém prontos (só no programa: num anfitrião cada janela gastava a memória toda).
        void liga (bool);
        bool estaLigado() const { return ligado.load(); }

        // Mudou um patch, a qualidade ou a placa: a thread volta a ver o que é preciso.
        void pede (const Pedido&);

        // Um modelo pronto, ou nullptr. Levado, faz-se outro.
        std::unique_ptr<NamModel> tira (const ChaveNam&);
        bool tem (const ChaveNam&) const;
        void poe (const ChaveNam&, std::unique_ptr<NamModel>);   // para o levar a seguir (o loadPatch, sem a thread)
        void deitaFora();                                        // o que se pôs com 'poe' e ninguém levou

        // As IR não têm memória: a pronta copia-se.
        bool tiraIr (const ChaveIr&, IrPronta&) const;
        void poeIr (const ChaveIr&, const IrPronta&);

        // Para os testes: quantos modelos estão prontos, e se já está tudo.
        int quantos() const;
        bool completo() const;

    private:
        void run() override;
        void leOsPatches (const Pedido&);
        bool fazUm();   // false: não há nada por fazer

        mutable juce::CriticalSection trinco;
        std::map<ChaveNam, std::vector<std::unique_ptr<NamModel>>> modelos;
        std::map<ChaveNam, int> queridos;        // quantos exemplares de cada (o mesmo modelo em dois canais: dois)
        std::set<ChaveNam> estragados;           // não carregam: não se insiste
        std::map<ChaveIr, IrPronta> irs;
        std::set<ChaveIr> irsQueridas, irsEstragadas;
        Pedido pedido;
        bool haPedido = false, aFazer = false;
        std::atomic<bool> ligado { false };
    };
}
