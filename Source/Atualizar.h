#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Registo.h"

#include <atomic>

// Atualizar sem sair do programa (pedido do utilizador, 30/11/2026: «atualizar direto do site»).
// Só o programa para Windows: o plugin, dentro de um programa de gravação, tem a DLL em uso e o
// botão «Versão nova» continua a abrir o site (e o mesmo no Mac e nas versões publicadas sem o
// sha256 no versao.txt).
//
//   1. a Janela pergunta se se atualiza;
//   2. a Descarga (thread própria) descarrega o Tonedraw-Windows.zip do endereço fixo, confere o
//      SHA-256 com o do versao.txt, confere o zip (tem o Tonedraw.exe, sem caminhos com «..») e
//      extrai-o para a pasta temporária;
//   3. o programa escreve o instalar.ps1 (e o vst3.ps1), lança-o escondido e fecha-se como ao
//      sair (guarda o estado); o script espera que o processo acabe, guarda uma cópia do que
//      estava instalado, copia o programa novo, atualiza o VST3 com administrador (se lá estiver),
//      escreve o resultado e volta a abrir o Tonedraw.
//
// Nada do zip se executa: o script é escrito aqui, a partir do código, e só copia ficheiros.
namespace atualizacao
{
    constexpr const char* enderecoZip = "https://tonedraw.com/download/Tonedraw-Windows.zip";
    constexpr juce::int64 tamanhoMaximoZip = 300 * 1024 * 1024;              // o de hoje tem ~15 MB
    constexpr juce::int64 tamanhoMaximoExtraido = 1024 * 1024 * 1024;

    // Se o clique em «Versão nova» atualiza aqui (Windows, programa, sha256 publicado) ou abre o site.
    bool podeAtualizarAqui (const Publicada&, bool eOPrograma);

    juce::String sha256De (const juce::File&);                  // em minúsculas; vazio se não ler
    bool confereSha256 (const juce::File&, const juce::String& esperado);

    // "" se o zip serve; senão o motivo, em português (passa por T() ao mostrar).
    juce::String confereZip (const juce::File& zip);
    bool caminhoSeguro (const juce::String& nomeNoZip);         // sem «..», sem raiz nem unidade
    // Extrai o zip (já conferido) para 'destino'; devolve a pasta «Tonedraw» lá dentro.
    juce::Result extrai (const juce::File& zip, const juce::File& destino, juce::File& pastaNova);

    // O que o script precisa de saber.
    struct Instalacao
    {
        juce::int64 pid = 0;            // o processo do Tonedraw que vai fechar
        juce::File exe;                 // o Tonedraw.exe a correr (a pasta dele é a que se atualiza)
        juce::File pastaNova;           // a pasta «Tonedraw» extraída do zip
        juce::String versaoAntiga, versaoNova;
        juce::File vst3;                // ...\Common Files\VST3\Tonedraw.vst3 (atualiza-se se existir)
        juce::File registo;             // o registo.txt do programa
        juce::File resultado;           // o que o script deixa para o programa ler ao voltar a abrir
        juce::File pastaTrabalho;       // a pasta temporária (zip, extraído, scripts); apaga-se no fim
    };
    // A de agora: o processo e as pastas deste programa (o resto vem de quem chama).
    Instalacao instalacaoDeste (const juce::String& versaoNova, const juce::File& pastaNova, const juce::File& pastaTrabalho);

    juce::File pastaDaCopia (const Instalacao&);     // <pasta do programa>\..\copia-antes-<versão antiga>
    juce::String aspas (const juce::String&);        // 'texto' para o PowerShell, com as plicas dobradas
    juce::String soVersao (const juce::String&);     // só algarismos e pontos (vem da rede)
    juce::String script (const Instalacao&);         // o instalar.ps1
    juce::String scriptVst3 (const Instalacao&);     // o vst3.ps1 (corre com administrador)
    juce::File ficheiroDoScript (const Instalacao&);
    juce::File ficheiroDoScriptVst3 (const Instalacao&);
    juce::File ficheiroDoResultadoVst3 (const Instalacao&);
    bool escreveScript (const juce::File&, const juce::String&);   // UTF-8 com BOM (o PowerShell 5.1 precisa dele para os acentos)
    // Escreve os dois scripts e lança o instalar.ps1 escondido (só no Windows; nos outros falha).
    juce::Result preparaELanca (const Instalacao&);

    // O que o script deixou (estado=ok|falhou, vst3=ok|ausente|recusado|falhou, versao=...).
    struct Resultado { bool existe = false; juce::String estado, vst3, versao; };
    Resultado leResultado (const juce::File&);
    juce::File ficheiroDoResultado();                // Documentos\Tonedraw\atualizacao.txt
    // O aviso a mostrar ao voltar a abrir (vazio se correu tudo bem); já na língua em uso.
    juce::String avisoDoResultado (const Resultado&);

    // Descarrega, confere e extrai numa thread própria (nem a do áudio nem a da interface).
    class Descarga : private juce::Thread
    {
    public:
        enum class Estado { aDescarregar, aVerificar, pronto, erro, cancelado };

        Descarga (const Publicada& p, const juce::File& pastaTrabalho, const juce::String& deOnde = enderecoZip)
            : juce::Thread ("Tonedraw atualizar"), publicada (p), trabalho (pastaTrabalho), url (deOnde) {}
        ~Descarga() override { stopThread (20000); }   // cada leitura espera no máximo os 15 s da ligação

        void comeca() { if (! isThreadRunning()) startThread(); }
        void cancela() { signalThreadShouldExit(); }
        bool aCorrer() const { return isThreadRunning(); }
        void espera (int ms) { waitForThreadToExit (ms); }

        Estado estado() const { return est.load(); }
        juce::int64 recebidos() const { return rec.load(); }
        juce::int64 total() const { return tot.load(); }          // -1: o servidor não disse
        juce::String erro() const { const juce::ScopedLock l (trinco); return motivo; }   // em português
        juce::File pastaNova() const { const juce::ScopedLock l (trinco); return nova; }

    private:
        void run() override;
        void falha (const juce::String& m);
        Publicada publicada;
        juce::File trabalho;
        juce::String url;
        std::atomic<Estado> est { Estado::aDescarregar };
        std::atomic<juce::int64> rec { 0 }, tot { -1 };
        juce::CriticalSection trinco;
        juce::String motivo;
        juce::File nova;
    };

    // A janela da atualização: por cima do Palco, com a pergunta, a barra do descarregamento e
    // os erros. Não é a do browser.
    class Janela : public juce::Component,
                   private juce::Timer
    {
    public:
        enum class Passo { pergunta, aDescarregar, aVerificar, aFechar, erro };

        Janela (const Publicada&, const juce::File& pastaTrabalho, const juce::String& deOnde = enderecoZip);
        ~Janela() override;

        std::function<void()> onFechar;    // tirar a janela
        std::function<void()> onSite;      // abrir o tonedraw.com (a alternativa)
        // Com o zip extraído: lança o script e fecha o programa (o erro volta para a janela).
        std::function<juce::Result (const juce::File& pastaNova)> onInstalar;

        Passo passo() const { return agora; }
        juce::String textoDoErro() const { return erroMostrado; }
        void atualizar();                                        // o «Atualizar»
        void cancelar();                                         // o «Cancelar»
        void mostraErro (const juce::String& emPortugues);
        void mostraProgresso (juce::int64 recebidos, juce::int64 total);   // para as capturas
        Descarga* getDescarga() { return descarga.get(); }       // para os testes
        void verificaJa() { timerCallback(); }                   // para os testes

        void paint (juce::Graphics&) override;
        void resized() override;
        using juce::Component::keyPressed;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        class Botao : public juce::Button
        {
        public:
            Botao (const juce::String& t, bool principal) : juce::Button (t), cheio (principal) {}
            void paintButton (juce::Graphics&, bool highlighted, bool down) override;
            bool cheio;
        };

        void timerCallback() override;
        void mudaPara (Passo);
        juce::Rectangle<int> cartao() const;

        Publicada publicada;
        juce::File trabalho;
        juce::String endereco;
        Passo agora = Passo::pergunta;
        juce::String erroMostrado;
        juce::int64 mostraRec = 0, mostraTot = -1;
        std::unique_ptr<Descarga> descarga;
        Botao sim { "Atualizar", true }, nao { juce::String::fromUTF8 ("Agora não"), false }, cancela { "Cancelar", false },
              site { "Abrir o site", true }, fechar { "Fechar", false };
    };
}
