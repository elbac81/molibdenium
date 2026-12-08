#pragma once

#include <juce_core/juce_core.h>

// O registo do programa: um ficheiro de texto em Documentos\Tonedraw\registo.txt com o arranque,
// os erros que apareceram no ecrã, as falhas de áudio e, se o programa rebentar, onde foi. Serve
// para quem tem um problema o poder mandar. Não sai do computador: ninguém o envia sozinho.
// Só escreve depois de liga() (o programa chama-o ao arrancar; os testes e o plugin dentro de um
// programa de gravação não, para não mexerem nos Documentos de quem os corre).
namespace registo
{
    juce::File ficheiro();
    void liga();                               // a partir daqui escreve-se; instala o apanha-erros
    bool ligado();
    void escreve (const juce::String& linha);  // junta "2026-11-28 21:03:10  linha"
    // Para os testes: escreve noutro ficheiro (e liga).
    void ligaEm (const juce::File& destino);
    void desliga();
    static constexpr juce::int64 tamanhoMaximo = 300 * 1024;   // ao passar disto, fica a metade mais recente
}

// As versões publicadas: o fluxo «Versão» do GitHub numera cada uma (TONEDRAW_NUMERO, 0 numa
// compilação feita à mão) e deixa em tonedraw.com/download/versao.txt o número da última. O
// programa (só o programa, não o plugin) lê esse ficheiro ao arrancar e, se houver uma mais nova,
// mostra "Versão nova" no cabeçalho. O pedido não leva nada do utilizador.
namespace atualizacao
{
    // sha256: o do Tonedraw-Windows.zip publicado (64 letras hexadecimais, em minúsculas), para a
    // atualização sem sair do programa (Atualizar.h); vazio nas versões publicadas antes da 0.28.
    struct Publicada { int numero = 0; juce::String versao, commit, sha256; };
    Publicada le (const juce::String& texto);             // "numero=8\nversao=0.23\ncommit=bb1308b\nsha256=…"
    bool haNova (int meuNumero, const Publicada& ultima); // falso numa compilação à mão (número 0)
    // "0.61" é mais nova do que "0.60" (e "0.9" mais velha do que "0.10"): compara número a número.
    bool versaoMaior (const juce::String& a, const juce::String& b);
    juce::String minhaVersao();                           // a do programa ("0.60")
    int meuNumero();
    constexpr const char* endereco = "https://tonedraw.com/download/versao.txt";
    constexpr const char* pagina = "https://tonedraw.com/";

    // Vai buscar o versao.txt noutra thread; pronto() diz se já respondeu e ultima() o que leu.
    class Verifica : private juce::Thread
    {
    public:
        Verifica() : juce::Thread ("Tonedraw versao") {}
        ~Verifica() override { stopThread (3000); }
        void comeca() { if (! isThreadRunning() && ! acabou.load()) startThread(); }
        // O botão «Atualizar» (v0.60): pergunta outra vez ao site, esquecendo a resposta de antes. Pedida à
        // mão, também uma compilação sem número pergunta (e compara as versões, "0.61" contra "0.60").
        void procura()
        {
            if (isThreadRunning())
                return;
            acabou = false;
            nova = false;
            lida = {};
            aMao = true;
            startThread();
        }
        bool pronto() const { return acabou.load(); }
        // Esquece a resposta de antes (para os testes fazerem de conta que o site ainda não respondeu).
        void esquece() { stopThread (3000); acabou = false; nova = false; lida = {}; }
        bool haNova() const { return nova.load(); }
        // O que leu do versao.txt (vazio enquanto não respondeu).
        Publicada ultima() const { return acabou.load() ? lida : Publicada(); }
        // Para os testes e as capturas: faz de conta que o site respondeu isto (sem ir à rede).
        void finge (const Publicada& p, bool eNova = true) { stopThread (3000); lida = p; nova = eNova && p.numero > 0; acabou = true; }

    private:
        void run() override;
        Publicada lida;   // escrita antes de 'acabou' (só se lê depois de o ver a true)
        std::atomic<bool> acabou { false }, nova { false }, aMao { false };
    };
}
