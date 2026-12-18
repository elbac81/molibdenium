#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "Biblioteca.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

// Ligação ao Tone3000 (tone3000.com, o catálogo de modelos NAM e IR da comunidade), no escalão
// gratuito da API (produto não comercial): o utilizador entra com a conta dele no browser do
// sistema, escolhe um tone no catálogo deles (o «Select flow») e o Tonedraw descarrega-o com a
// sessão dele para a biblioteca. Dentro do programa só as listas que o escalão gratuito deixa
// (favoritos, descarregados, os meus, em alta, novos); sem pesquisa própria.
//
//   - OAuth 2.0 com PKCE (S256) e 'state', sem segredo no programa: o client_id é a chave
//     publicável (TONEDRAW_T3K_KEY no CMake). O retorno do browser chega a um servidor HTTP
//     mínimo em 127.0.0.1, numa porta escolhida pelo sistema, aberto só durante o login (5 min).
//   - Os tokens guardam-se em Documentos\Tonedraw\tone3000.dat, cifrados com a DPAPI no Windows
//     (só este utilizador do Windows os lê). Nunca no estado do plugin nem nos presets.
//   - Os ficheiros descarregados vão para <biblioteca>/Tone3000/<criador>/<título>/, com um
//     .tone3000.json ao lado (tone, criador, licença, ligação), e passam pelo biblioteca::importa.
//
// Adaptado do exemplo oficial em JUCE (github.com/tone-3000/api, pasta juce/Source/T3K, licença
// MIT, Copyright (c) 2026 TONE3000): os pedidos, os campos e o fluxo. Ver os créditos no LEIA-ME.
//
// Tudo o que vai à rede é síncrono e corre fora da thread da mensagem (o painel usa a sua thread);
// o Login é da thread da mensagem.
namespace tone3000
{
    juce::String chave();     // a chave publicável (client_id)
    // A origem da API: https://www.tone3000.com ou, para os testes, a variável de ambiente
    // TONEDRAW_T3K_API (ex.: http://127.0.0.1:5123). Sem «/» no fim.
    juce::String origem();
    constexpr const char* site = "https://www.tone3000.com";

    // --- Aleatório e PKCE ---
    // Bytes aleatórios do sistema (BCryptGenRandom no Windows, /dev/urandom nos outros): false se
    // não deu (e aí não se entra: nada de aleatório fraco).
    bool bytesAleatorios (void* destino, size_t n);
    juce::String base64Url (const void* dados, size_t n);
    juce::String desafioDe (const juce::String& verificador);   // base64url(SHA-256)

    struct Pkce
    {
        juce::String verificador, desafio, estado;
        bool valido() const { return verificador.length() >= 43 && estado.isNotEmpty(); }
        static Pkce gera();   // inválido se o sistema não deu bytes aleatórios
    };

    // O que se pede ao browser: só entrar, escolher um modelo NAM, escolher uma IR, ou confirmar
    // um tone guardado (o «Load Tone», para a fase dos presets).
    enum class Fluxo { entrar, escolherModelo, escolherIr, carregarTone, escolherPedal };   // escolherPedal (v0.94): só os pedais
    struct PedidoAutorizacao
    {
        Fluxo fluxo = Fluxo::entrar;
        juce::String locale;   // "pt", "en"
        int toneId = 0;        // só no carregarTone
    };
    juce::URL urlAutorizar (const juce::String& origem, const juce::String& chave, const juce::String& retorno,
                            const Pkce&, const PedidoAutorizacao&);

    // O que volta ao 127.0.0.1: ?code=…&state=…[&tone_id=…], ?error=…, ?canceled=true.
    struct Retorno
    {
        juce::String codigo, estado, erro, toneId;
        bool cancelado = false;
        static Retorno le (const juce::String& consultaOuUrl);
    };

    // --- O que a API devolve ---
    struct Criador
    {
        juce::String username, nome, avatar, url;
        bool verificado = false;
        // O nome a mostrar: o display_name (só os verificados o têm), senão @username.
        juce::String mostrado() const;
    };

    struct Tone
    {
        int id = 0;
        Criador criador;
        juce::String titulo, descricao, gear, formato, licenca, url;
        juce::StringArray etiquetas;
        int modelos = 0, irs = 0;
        bool eIr() const { return formato == "ir"; }
        static Tone de (const juce::var&);
    };

    struct Ficheiro
    {
        int id = 0, toneId = 0;
        juce::String nome, url, tamanho, arquitetura;   // arquitetura: "1", "2", "custom" ou vazia (IR)
        juce::String extensao() const;                  // ".nam", ".wav" (do endereço; senão do formato)
        static Ficheiro de (const juce::var&);
    };

    struct Utilizador { juce::String username, nome; };

    // Os textos curtos para o ecrã (já na língua em uso).
    juce::String nomeLicenca (const juce::String& licenca);    // "T3K", "CC BY-NC"...
    juce::String fraseLicenca (const juce::String& licenca);   // o que se pode fazer com o ficheiro
    juce::String nomeGear (const juce::String& gear);          // "Amp + coluna"...
    // A cabine a partir do tipo do tone: amp precisa, amp-cab incluída, pedal; o resto não se sabe.
    biblioteca::Cabine cabineDoGear (const juce::String& gear);

    // As listas do escalão gratuito.
    enum class Lista { favoritos, descarregados, meus, emAlta, novos };
    constexpr int numListas = 5;
    juce::String caminhoDaLista (Lista, int pagina);

    // --- Tokens ---
    struct Tokens
    {
        juce::String acesso, renovacao;
        juce::int64 expiraMs = 0;   // hora (ms desde 1970) em que o de acesso acaba
        bool valido() const { return acesso.isNotEmpty() && renovacao.isNotEmpty(); }
        juce::String paraJson() const;
        static Tokens deJson (const juce::String&);
        static Tokens deResposta (const juce::var& corpo);   // a resposta do /oauth/token
    };

    juce::File ficheiroDosTokens();   // Documentos\Tonedraw\tone3000.dat
    // Grava os tokens (cifrados com a DPAPI no Windows; nos outros sistemas, só para os testes, em
    // claro), com escrita atómica. Tokens inválidos apagam o ficheiro.
    bool gravaTokens (const juce::File&, const Tokens&);
    Tokens leTokens (const juce::File&);

    // --- HTTP ---
    struct Erro
    {
        int estado = 0;          // o código HTTP, ou 0 (sem rede, cancelado, disco)
        juce::String texto;      // em português (passa por T() ao mostrar; ver textoDoErro)
        int segundos = 0;        // num 429: o Retry-After
        bool existe() const { return estado != 0 || texto.isNotEmpty(); }
    };
    juce::String textoDoErro (const Erro&);   // na língua em uso, com os números postos

    struct Resposta
    {
        int estado = 0;
        juce::String erro;                    // sem resposta: porquê (em português)
        juce::MemoryBlock corpo;
        juce::StringPairArray cabecalhos;     // as chaves em minúsculas
        bool ok() const { return estado >= 200 && estado < 300; }
        juce::var json() const;
        juce::String cabecalho (const juce::String& nome) const { return cabecalhos[nome.toLowerCase()]; }
    };

    struct Pedido
    {
        juce::String url, metodo = "GET", corpo;
        juce::StringPairArray cabecalhos;
        int tempoMs = 15000;
        juce::int64 maximo = 8 * 1024 * 1024;           // o corpo não passa disto
        juce::File destino;                             // se não for vazio, o corpo vai para este ficheiro
        std::function<bool (juce::int64, juce::int64)> progresso;   // (recebidos, total ou -1); false cancela
    };
    // Os redirecionamentos seguem-se à mão (até 5): o Authorization só vai para o mesmo servidor.
    Resposta envia (const Pedido&);
    bool mesmoServidor (const juce::String& a, const juce::String& b);   // esquema, máquina e porta

    // --- O cliente ---
    class Cliente
    {
    public:
        explicit Cliente (juce::String origemDaApi = origem(), juce::String chaveDaApi = chave(),
                          juce::File cofre = ficheiroDosTokens());

        const juce::String& getOrigem() const { return api; }
        const juce::String& getChave() const { return client; }
        bool ligado() const;
        Tokens getTokens() const;
        void poeTokens (const Tokens&);   // grava
        void sai();                       // apaga os tokens (e o ficheiro)

        // Síncronos: chamar fora da thread da mensagem. 'false' e o erro se falhou.
        bool trocaCodigo (const juce::String& codigo, const juce::String& verificador, const juce::String& retorno, Erro&);
        bool utilizador (Utilizador&, Erro&);
        bool lista (Lista, int pagina, std::vector<Tone>&, int& paginas, Erro&);
        bool tone (int id, Tone&, Erro&);
        // Os ficheiros de um tone. Num NAM pedem-se duas vezes (sem 'architecture', que dá os A1 e
        // os custom, e com architecture=2) e juntam-se, porque o Tonedraw carrega A1 e A2.
        bool ficheiros (const Tone&, std::vector<Ficheiro>&, Erro&);
        // Descarrega um ficheiro (com o Bearer) para 'destino' (substitui). Até 50 MB.
        bool descarrega (const Ficheiro&, const juce::File& destino, std::function<bool (juce::int64, juce::int64)> progresso, Erro&);

        // Um pedido à API com a sessão: renova o token 60 s antes de acabar (uma renovação de
        // cada vez), repete uma vez num 401 e, num 429, espera o Retry-After se for curto
        // (até esperaMaxima) e repete uma vez.
        Resposta pede (const juce::String& caminho, Erro&);
        int esperaMaxima = 5;   // s

        static constexpr juce::int64 tamanhoMaximoFicheiro = 50 * 1024 * 1024;

    private:
        // O mesmo do pede(), para um caminho da API ou um endereço deste servidor; com 'destino',
        // o corpo vai para esse ficheiro (até tamanhoMaximoFicheiro).
        Resposta pedeCom (const juce::String& caminhoOuUrl, const juce::File& destino,
                          std::function<bool (juce::int64, juce::int64)> progresso, Erro&);
        juce::String tokenParaPedir (bool forcaRenovacao);
        bool renova();   // false: a sessão acabou (os tokens foram apagados)
        static void registaAvisos (const Resposta&, const juce::String& caminho);
        juce::String urlDoFicheiro (const juce::String& modelUrl) const;

        juce::String api, client;
        juce::File ficheiroCofre;
        mutable juce::CriticalSection trinco;
        Tokens tokens;
        std::mutex umaRenovacao;
    };

    // --- O servidor do retorno do browser ---
    // Ouve em 127.0.0.1 numa porta escolhida pelo sistema. Responde a GET /callback com uma página
    // curta («Já podes voltar ao Tonedraw»), passa a consulta a 'aoReceber' (na thread dele) e
    // fecha-se. Fecha-se também ao fim de limiteMs.
    class ServidorLoopback : private juce::Thread
    {
    public:
        ServidorLoopback();
        ~ServidorLoopback() override;
        bool comeca (juce::uint32 limiteMs = 5 * 60 * 1000);
        void para();
        bool aCorrer() const { return isThreadRunning(); }
        int porta() const { return portaUsada.load(); }
        juce::String retorno() const;   // http://127.0.0.1:<porta>/callback
        std::function<void (const juce::String& consulta)> aoReceber;   // na thread do servidor
        std::function<void()> aoAcabarOTempo;                           // na thread do servidor
        juce::String titulo, mensagem;   // a página de volta (já traduzidas)

    private:
        void run() override;
        bool atende (juce::StreamingSocket&);   // true: era o retorno
        juce::StreamingSocket escuta;
        std::atomic<int> portaUsada { 0 };
        juce::uint32 limite = 0;
    };

    // --- O login (da thread da mensagem) ---
    class Login
    {
    public:
        explicit Login (Cliente&);
        ~Login();

        enum class Estado { ligado, cancelado, falhou };
        struct Fim { Estado estado = Estado::falhou; int toneId = 0; juce::String erro; };   // erro em português
        std::function<void (const Fim&)> aoAcabar;

        // Abre o servidor e devolve o endereço para o browser (quem chama abre-o: os testes não).
        // Vazio, e 'erro', se não deu.
        juce::URL comeca (const PedidoAutorizacao&, juce::String& erro, juce::uint32 limiteMs = 5 * 60 * 1000);
        void cancela();
        bool aEsperar() const { return ativo; }
        const juce::URL& endereco() const { return url; }
        int porta() const { return servidor.porta(); }

    private:
        void recebe (const juce::String& consulta);
        void acaba (const Fim&);
        Cliente& cliente;
        ServidorLoopback servidor;
        Pkce pkce;
        juce::String retorno;
        juce::URL url;
        bool ativo = false;
        std::shared_ptr<std::atomic<bool>> vivo = std::make_shared<std::atomic<bool>> (true);
        std::unique_ptr<juce::Thread> troca;
    };

    // --- A biblioteca ---
    // Um nome de pasta seguro (sem / \ : * ? " < > |, sem pontos nem espaços nas pontas, até 60).
    juce::String nomeDePasta (const juce::String&, const juce::String& seVazio = "Sem nome");
    juce::File pastaDoTone (const juce::File& raiz, const Tone&);   // raiz/Tone3000/<criador>/<título>
    juce::String nomeDoFicheiro (const Ficheiro&);                   // o nome seguro com a extensão
    constexpr const char* ficheiroMetadados = ".tone3000.json";
    // Junta ao .tone3000.json da pasta o tone e os ficheiros (o model_id e o nome no disco).
    bool gravaMetadados (const juce::File& pasta, const Tone&, const std::vector<std::pair<Ficheiro, juce::File>>&);

    // De onde veio um ficheiro da biblioteca (lido do .tone3000.json da pasta dele).
    struct Origem
    {
        bool existe = false;
        int toneId = 0, modelId = 0;
        juce::String titulo, criador, licenca, url;
    };
    Origem origemDe (const juce::File& ficheiro);
}
