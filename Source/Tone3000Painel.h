#pragma once

#include "Palco.h"
#include "Tone3000.h"

// O painel do Tone3000, em ecrã inteiro como a lista dos modelos (MAIS OPÇÕES › «Descarregar
// modelos gratuitos (tone3000.com)…» na lista do amp, o mesmo na da cabine e o «Abrir o
// tone3000.com» da «Ligar a guitarra»):
//   - sem sessão: o que é e «Entrar com o browser» (o browser do sistema; o retorno chega ao
//     127.0.0.1). Enquanto espera: «Cancelar» e «Copiar a ligação» (se o browser não abriu);
//   - com sessão: «Procurar modelos» e «Procurar IR» (o catálogo deles no browser, o Select flow:
//     o tone escolhido volta para a ficha) e as listas Favoritos · Descarregados · Os meus · Em
//     alta · Novos, cada tone com o criador e a licença;
//   - a ficha de um tone: título, criador, tipo, licença com uma frase, a descrição, «Ver no
//     tone3000.com», os ficheiros (escolhem-se), a cabine e a categoria, «Descarregar» com o
//     progresso de cada ficheiro e, no fim, «Usar no Clean / Crunch / Lead» (ou na cabine).
// «Powered by TONE3000» em texto no fundo de todas as vistas.
namespace stage
{
    class Tone3000Painel : public juce::Component,
                           private juce::Timer
    {
    public:
        // Sem cliente: um com a API de verdade e os tokens do utilizador.
        Tone3000Painel (juce::File pastaNam, juce::File pastaIr, std::unique_ptr<tone3000::Cliente> cliente = nullptr);
        ~Tone3000Painel() override;

        std::function<void()> onClose;
        std::function<void (int canal, const juce::File&)> onUsarModelo;   // canal 0 Clean, 1 Crunch, 2 Lead
        std::function<void (const juce::File&)> onUsarIr;
        std::function<void (const juce::File&)> onUsarPedal;   // (v0.94) um pedal descarregado: a captura do Overdrive
        std::function<void()> onBibliotecaMudou;
        // Abre o endereço no browser do sistema (os testes trocam-no).
        std::function<bool (const juce::URL&)> abreBrowser = [] (const juce::URL& u) { return u.launchInDefaultBrowser(); };

        enum class Modo { entrar, lista, ficha };
        Modo getModo() const { return modo; }

        // As ações (os botões; também para os testes).
        void entrar (tone3000::Fluxo);
        void cancelaEntrada();
        void sair();
        void escolheLista (tone3000::Lista);
        tone3000::Lista getLista() const { return listaAtual; }
        void abreTone (int id);
        void voltar();               // da ficha para a lista; da lista fecha
        void descarregar();
        void cancelaDescarga();
        void usar (int canal);       // depois de descarregar: carrega o 1.º no canal (ou a IR)

        bool aEsperarBrowser() const { return login != nullptr && login->aEsperar(); }
        tone3000::Login* getLogin() { return login.get(); }
        bool ocupado() const { return aTrabalhar.load() > 0; }
        const std::vector<tone3000::Tone>& tonesDaLista() const;
        const tone3000::Tone& getTone() const { return toneFicha; }
        int numFicheiros() const { return (int) ficheiros.size(); }
        bool ficheiroEscolhido (int i) const { return i >= 0 && i < (int) escolhidos.size() && escolhidos[(size_t) i]; }
        void escolheFicheiro (int i, bool sim);
        const juce::Array<juce::File>& getFeitos() const { return feitos; }
        const juce::String& getMensagem() const { return mensagem; }
        const juce::String& getUtilizador() const { return nomeDoUtilizador; }
        biblioteca::Cabine getCabine() const { return cabine; }
        void mudaCabine();
        void mudaCategoria();

        // Para as capturas: dados falsos, com nomes inventados ("" a lista, "ENTRAR", "ESPERA",
        // "FICHA", "PRONTO"). Não vai à rede.
        void demonstracao (const juce::String& qual);

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        struct EstadoLista
        {
            std::vector<tone3000::Tone> tones;
            int pagina = 0, paginas = 1;
            bool aCarregar = false, carregada = false;
            juce::String erro;
        };
        struct Linhas : public juce::ListBoxModel
        {
            explicit Linhas (Tone3000Painel& p) : painel (p) {}
            int getNumRows() override;
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            Tone3000Painel& painel;
        };
        struct Ficheiros : public juce::ListBoxModel
        {
            explicit Ficheiros (Tone3000Painel& p) : painel (p) {}
            int getNumRows() override { return painel.numFicheiros(); }
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            Tone3000Painel& painel;
        };
        // O estado de cada ficheiro a descarregar (escrito pela thread, lido ao pintar).
        struct Progresso { int estado = 0; juce::int64 recebidos = 0, total = -1; juce::String erro; };   // 0 por fazer, 1 a vir, 2 veio, 3 falhou

        void timerCallback() override;
        void corre (std::function<void()> naThread);   // na thread do painel
        void depois (std::function<void (Tone3000Painel&)> naMensagem);   // da thread para a da mensagem
        void mudaModo (Modo);
        void carregaLista (bool mais);
        void pedeUtilizador();
        void sessaoAcabou (const juce::String& porque);
        void acabaLogin (const tone3000::Login::Fim&);
        void importa (const std::vector<std::pair<tone3000::Ficheiro, juce::File>>& vindos, const juce::StringArray& erros);
        void atualizaBotoes();
        juce::String textoCabine() const;
        juce::String textoCategoria() const;
        juce::String pastaMostrada() const;

        juce::File pastaNam, pastaIr;
        std::unique_ptr<tone3000::Cliente> cliente;
        std::unique_ptr<tone3000::Login> login;
        Modo modo = Modo::entrar;
        bool demo = false;
        juce::String nomeDoUtilizador, mensagem;
        tone3000::Lista listaAtual = tone3000::Lista::favoritos;
        std::array<EstadoLista, tone3000::numListas> listas;

        tone3000::Tone toneFicha;
        std::vector<tone3000::Ficheiro> ficheiros;
        std::vector<bool> escolhidos;
        bool aCarregarFicha = false;
        biblioteca::Cabine cabine = biblioteca::Cabine::desconhecida;
        bool cabineMudada = false;
        biblioteca::Categoria categoria = biblioteca::Categoria::automatica;
        juce::CriticalSection trincoProgresso;
        std::vector<Progresso> progresso;
        std::atomic<bool> cancelar { false };
        bool aDescarregar = false;
        juce::Array<juce::File> feitos;
        juce::String erroDescarga;

        Linhas linhas { *this };
        Ficheiros ficheirosModel { *this };
        juce::ListBox lista { "Tones", &linhas }, listaFicheiros { "Ficheiros", &ficheirosModel };
        ActionTile back { "VOLTAR" };
        BarButton botaoEntrar { "Entrar com o browser" }, botaoCancelar { "Cancelar" }, botaoCopiar { juce::String::fromUTF8 ("Copiar a ligação") },
                  botaoSair { "Sair" }, botaoModelos { "Procurar modelos no Tone3000" }, botaoIr { "Procurar IR no Tone3000" }, botaoPedais { "Procurar pedais no Tone3000" },
                  botaoSite { "Ver no tone3000.com" }, botaoCabine { "Cabine" }, botaoCategoria { "Categoria" },
                  botaoDescarregar { "Descarregar" }, botaoCancelarDescarga { "Cancelar" },
                  usarClean { "Usar no Clean" }, usarCrunch { "Usar no Crunch" }, usarLead { "Usar no Lead" },
                  usarIr { "Usar na cabine" }, usarPedal { "Usar no Overdrive" };
        std::array<std::unique_ptr<PilulaTexto>, tone3000::numListas> separadores;
        juce::Rectangle<int> titulo, rodape, utilizadorArea, cartao, info, estadoArea, dicaArea;

        std::atomic<int> aTrabalhar { 0 };
        juce::ThreadPool trabalho { 1 };
        std::shared_ptr<std::atomic<bool>> vivo = std::make_shared<std::atomic<bool>> (true);
    };
}
