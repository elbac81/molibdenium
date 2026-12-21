// Os testes da ligação ao Tone3000 (Source/Tone3000.*, Source/Tone3000Painel.*), com um servidor
// falso em 127.0.0.1: o ambiente dos testes não chega ao tone3000.com, e os testes não podem
// depender da rede nem da conta de ninguém. Incluído no Teste.cpp (usa o verifica e o criaModeloNam).
#pragma once

#include "../Source/Tone3000.h"
#include "../Source/Tone3000Painel.h"

#if ! JUCE_MAC
// A fila de mensagens do JUCE, uma de cada vez (o runDispatchLoopUntil só existe com os ciclos
// modais ligados, e o projeto não os liga). Está no juce_Messaging_linux/windows.cpp.
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }
#endif

namespace
{
    // Um servidor HTTP mínimo: cada pedido vai a 'trata' (na thread do servidor) e fica em 'pedidos'.
    class ServidorFalso : public juce::Thread
    {
    public:
        struct Pedido { juce::String metodo, alvo, corpo; juce::StringPairArray cab; };
        struct Resp
        {
            int estado = 200;
            juce::String corpo;
            juce::MemoryBlock binario;
            juce::StringPairArray cab;
        };
        std::function<Resp (const Pedido&)> trata;

        ServidorFalso() : juce::Thread ("Tone3000 falso")
        {
            escuta.createListener (0, "127.0.0.1");
            porta = escuta.getBoundPort();
            startThread();
        }
        ~ServidorFalso() override
        {
            signalThreadShouldExit();
            stopThread (4000);
            escuta.close();
        }
        juce::String origem() const { return "http://127.0.0.1:" + juce::String (porta); }
        std::vector<Pedido> recebidos() const { const juce::ScopedLock l (trinco); return pedidos; }
        int conta (const juce::String& comeco) const
        {
            int n = 0;
            for (const auto& p : recebidos())
                n += p.alvo.startsWith (comeco) ? 1 : 0;
            return n;
        }
        void esquece() { const juce::ScopedLock l (trinco); pedidos.clear(); }
        int porta = 0;

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                if (escuta.waitUntilReady (true, 100) != 1)
                    continue;
                std::unique_ptr<juce::StreamingSocket> s (escuta.waitForNextConnection());
                if (s != nullptr)
                    atende (*s);
            }
        }
        void atende (juce::StreamingSocket& s)
        {
            juce::MemoryBlock tudo;
            char buf[4096];
            int fimCabeca = -1;
            juce::int64 precisa = -1;
            while (true)
            {
                if (fimCabeca < 0)
                {
                    const auto t = tudo.toString();
                    fimCabeca = t.indexOf ("\r\n\r\n");
                    if (fimCabeca >= 0)
                    {
                        const auto cl = t.substring (0, fimCabeca).fromFirstOccurrenceOf ("Content-Length:", false, true)
                                            .upToFirstOccurrenceOf ("\r\n", false, false).trim();
                        precisa = fimCabeca + 4 + (cl.isEmpty() ? 0 : cl.getLargeIntValue());
                    }
                }
                if (fimCabeca >= 0 && (juce::int64) tudo.getSize() >= precisa)
                    break;
                if (s.waitUntilReady (true, 3000) != 1)
                    break;
                const int n = s.read (buf, (int) sizeof (buf), false);
                if (n <= 0)
                    break;
                tudo.append (buf, (size_t) n);
            }
            // O JUCE em Linux (sem curl) põe uma linha em branco a mais entre os cabeçalhos extra e
            // o corpo: o corpo chega com "\r\n" à frente e os 2 últimos bytes depois do que o
            // Content-Length diz. No Windows (WinINet) não. Aqui lê-se o resto e tira-se a linha.
            if (fimCabeca >= 0 && tudo.getSize() >= 2 && (juce::int64) tudo.getSize() > fimCabeca + 4
                && tudo.toString().substring (fimCabeca + 4).startsWith ("\r\n"))
                while ((juce::int64) tudo.getSize() < precisa + 2 && s.waitUntilReady (true, 300) == 1)
                {
                    const int n = s.read (buf, (int) sizeof (buf), false);
                    if (n <= 0)
                        break;
                    tudo.append (buf, (size_t) n);
                }
            const auto texto = tudo.toString();
            Pedido p;
            const auto cabeca = texto.substring (0, juce::jmax (0, fimCabeca));
            const auto linhas = juce::StringArray::fromLines (cabeca);
            p.metodo = linhas[0].upToFirstOccurrenceOf (" ", false, false);
            p.alvo = linhas[0].fromFirstOccurrenceOf (" ", false, false).upToLastOccurrenceOf (" ", false, false);
            for (int i = 1; i < linhas.size(); ++i)
                if (linhas[i].containsChar (':'))
                    p.cab.set (linhas[i].upToFirstOccurrenceOf (":", false, false).trim(), linhas[i].fromFirstOccurrenceOf (":", false, false).trim());
            p.corpo = fimCabeca >= 0 ? texto.substring (fimCabeca + 4) : juce::String();
            if (p.corpo.startsWith ("\r\n"))
                p.corpo = p.corpo.substring (2);
            {
                const juce::ScopedLock l (trinco);
                pedidos.push_back (p);
            }
            Resp r;
            r.estado = 404;
            if (trata != nullptr)
                r = trata (p);
            juce::MemoryBlock corpo = r.binario.isEmpty() ? juce::MemoryBlock (r.corpo.toRawUTF8(), r.corpo.getNumBytesAsUTF8()) : r.binario;
            juce::String resp;
            resp << "HTTP/1.1 " << r.estado << " X\r\n";
            for (const auto& k : r.cab.getAllKeys())
                resp << k << ": " << r.cab[k] << "\r\n";
            resp << "Content-Length: " << (int) corpo.getSize() << "\r\nConnection: close\r\n\r\n";
            s.write (resp.toRawUTF8(), (int) resp.getNumBytesAsUTF8());
            if (! corpo.isEmpty())
                s.write (corpo.getData(), (int) corpo.getSize());
            s.close();
        }
        juce::StreamingSocket escuta;
        juce::CriticalSection trinco;
        std::vector<Pedido> pedidos;
    };

    juce::String getHttp (const juce::String& url, int* estado = nullptr)
    {
        int codigo = 0;
        auto s = juce::URL (url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                         .withConnectionTimeoutMs (3000).withStatusCode (&codigo));
        if (estado != nullptr)
            *estado = codigo;
        return s != nullptr ? s->readEntireStreamAsString() : juce::String();
    }

    // Corre a fila de mensagens até 'feito' ou ao fim do tempo.
    bool esperaPor (std::function<bool()> feito, int ms = 8000)
    {
        const auto fim = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        while (! feito())
        {
            if (juce::Time::getMillisecondCounter() > fim)
                return false;
           #if ! JUCE_MAC
            if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                juce::Thread::sleep (5);
           #else
            juce::Thread::sleep (5);
           #endif
        }
        return true;
    }

    juce::String parametroDe (const juce::URL& u, const juce::String& nome)
    {
        const auto nomes = u.getParameterNames();
        const auto valores = u.getParameterValues();
        for (int i = 0; i < nomes.size(); ++i)
            if (nomes[i] == nome)
                return valores[i];
        return {};
    }

    juce::String campoDoFormulario (const juce::String& corpo, const juce::String& nome)
    {
        for (const auto& par : juce::StringArray::fromTokens (corpo, "&", {}))
            if (juce::URL::removeEscapeChars (par.upToFirstOccurrenceOf ("=", false, false)) == nome)
                return juce::URL::removeEscapeChars (par.fromFirstOccurrenceOf ("=", false, false).replaceCharacter ('+', ' '));
        return {};
    }

    // A API falsa: OAuth (o código «codigo-bom», o PKCE conferido), renovação, listas, tones,
    // ficheiros (A1, A2 e custom) e as descargas (com Bearer).
    struct ApiFalsa
    {
        ServidorFalso servidor;
        juce::CriticalSection trinco;
        juce::String desafio, retorno, chave = "t3k_pub_teste";
        juce::String tokenAtual = "A1";
        int geracao = 1;
        bool recusaRenovacao = false;
        int proximos401 = 0, proximos429 = 0;
        juce::String retryAfter = "1";
        juce::String aviso;   // X-Tone3000-Deprecations
        juce::MemoryBlock nam;   // o .nam que as descargas devolvem
        juce::String redireciona;   // se não vazio: as descargas vão para aqui (302)

        ApiFalsa()
        {
            servidor.trata = [this] (const ServidorFalso::Pedido& p) { return trata (p); };
        }

        static ServidorFalso::Resp json (const juce::String& corpo, int estado = 200)
        {
            ServidorFalso::Resp r;
            r.estado = estado;
            r.corpo = corpo;
            r.cab.set ("Content-Type", "application/json");
            return r;
        }

        static juce::String tone (int id, const char* titulo, const char* user, const char* nome, const char* gear, const char* formato)
        {
            return juce::String ("{\"id\":") + juce::String (id) + ",\"title\":\"" + titulo + "\",\"gear\":\"" + gear + "\",\"format\":\"" + formato
                   + "\",\"license\":\"t3k\",\"url\":\"https://www.tone3000.com/tones/t-" + juce::String (id) + "\",\"models_count\":2,"
                   + "\"tags\":[{\"id\":1,\"name\":\"crunch\"}],\"user\":{\"id\":7,\"username\":\"" + user + "\",\"display_name\":"
                   + (juce::String (nome).isEmpty() ? juce::String ("null") : "\"" + juce::String (nome) + "\"") + ",\"avatar_url\":null}}";
        }

        ServidorFalso::Resp trata (const ServidorFalso::Pedido& p)
        {
            const juce::ScopedLock l (trinco);
            const auto caminho = p.alvo.upToFirstOccurrenceOf ("?", false, false);
            if (caminho == "/api/v1/oauth/token")
            {
                const auto tipo = campoDoFormulario (p.corpo, "grant_type");
                if (campoDoFormulario (p.corpo, "client_id") != chave)
                    return json ("{\"error\":\"invalid_client\"}", 401);
                if (tipo == "authorization_code")
                {
                    if (campoDoFormulario (p.corpo, "code") != "codigo-bom"
                        || tone3000::desafioDe (campoDoFormulario (p.corpo, "code_verifier")) != desafio
                        || campoDoFormulario (p.corpo, "redirect_uri") != retorno)
                        return json ("{\"error\":\"invalid_grant\"}", 400);
                    tokenAtual = "A1";
                    geracao = 1;
                    return json ("{\"access_token\":\"A1\",\"refresh_token\":\"R1\",\"expires_in\":3600,\"token_type\":\"Bearer\"}");
                }
                if (tipo == "refresh_token")
                {
                    if (recusaRenovacao || campoDoFormulario (p.corpo, "refresh_token") != "R" + juce::String (geracao))
                        return json ("{\"error\":\"invalid_grant\"}", 400);
                    ++geracao;
                    tokenAtual = "A" + juce::String (geracao);
                    return json ("{\"access_token\":\"" + tokenAtual + "\",\"refresh_token\":\"R" + juce::String (geracao) + "\",\"expires_in\":3600}");
                }
                return json ("{\"error\":\"unsupported_grant_type\"}", 400);
            }
            // Tudo o resto precisa do Bearer de agora.
            if (p.cab["Authorization"] != "Bearer " + tokenAtual || proximos401 > 0)
            {
                proximos401 = juce::jmax (0, proximos401 - 1);
                return json ("{\"error\":\"unauthorized\"}", 401);
            }
            if (proximos429 > 0)
            {
                --proximos429;
                auto r = json ("{\"error\":\"rate_limited\"}", 429);
                r.cab.set ("Retry-After", retryAfter);
                return r;
            }
            ServidorFalso::Resp r;
            if (caminho == "/api/v1/user")
                r = json ("{\"id\":7,\"username\":\"rita\",\"display_name\":\"Rita Afinada\"}");
            else if (caminho == "/api/v1/tones/favorited" || caminho == "/api/v1/tones/created" || caminho == "/api/v1/tones/downloaded")
                r = json ("{\"data\":[" + tone (42, "Tweed Teste", "marta", "Marta V", "amp", "nam") + ","
                          + tone (43, "Outro Formato", "ze", "", "amp", "aida-x") + ","
                          + tone (44, "Sala Teste", "ze", "", "cab", "ir") + "],\"page\":1,\"page_size\":20,\"total\":41,\"total_pages\":3}");
            else if (caminho == "/api/v1/tones/trending" || caminho == "/api/v1/tones/latest")
                r = json ("{\"data\":[" + tone (42, "Tweed Teste", "marta", "Marta V", "amp", "nam") + "]}");
            else if (caminho == "/api/v1/tones/42")
                r = json (tone (42, "Tweed Teste", "marta", "Marta V", "amp", "nam"));
            else if (caminho == "/api/v1/tones/44")
                r = json (tone (44, "Sala Teste", "ze", "", "cab", "ir"));
            else if (caminho == "/api/v1/models")
            {
                const auto o = servidor.origem();
                auto modelo = [&] (int id, const char* nome, const char* arq)
                {
                    return juce::String ("{\"id\":") + juce::String (id) + ",\"tone_id\":42,\"name\":\"" + nome + "\",\"size\":\"1234\",\"model_url\":\""
                           + o + "/files/" + juce::String (id) + "/" + juce::String (nome).replaceCharacter (' ', '-') + ".nam\",\"architecture_version\":"
                           + (juce::String (arq).isEmpty() ? juce::String ("null") : "\"" + juce::String (arq) + "\"") + "}";
                };
                if (p.alvo.contains ("tone_id=44"))
                    r = json ("{\"data\":[{\"id\":80,\"tone_id\":44,\"name\":\"Sala 1\",\"size\":\"999\",\"model_url\":\"" + o + "/files/80/sala.wav\",\"architecture_version\":null}]}");
                else if (p.alvo.contains ("architecture=2"))
                    r = json ("{\"data\":[" + modelo (2, "Tweed A2", "2") + "," + modelo (1, "Tweed A1", "1") + "]}");
                else
                    r = json ("{\"data\":[" + modelo (1, "Tweed A1", "1") + "," + modelo (3, "Tweed Custom", "custom") + "]}");
            }
            else if (caminho.startsWith ("/files/"))
            {
                if (redireciona.isNotEmpty())
                {
                    r.estado = 302;
                    r.cab.set ("Location", redireciona + caminho);
                }
                else
                {
                    r.binario = nam;
                    r.cab.set ("Content-Type", "application/octet-stream");
                }
            }
            else
                r = json ("{\"error\":\"not_found\"}", 404);
            if (aviso.isNotEmpty())
                r.cab.set ("X-Tone3000-Deprecations", aviso);
            return r;
        }
    };

    void testaTone3000()
    {
        {
            // Os modelos que vêm com o programa (v0.99): copiados uma vez, com as pastas, sem
            // passar por cima do que já lá está; apagados depois não voltam.
            const auto t = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tonedraw-origem-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            const auto origem = t.getChildFile ("Modelos"), nam = t.getChildFile ("NAM"), ir = t.getChildFile ("IR");
            const auto escreve = [] (const juce::File& f, const char* texto) { f.getParentDirectory().createDirectory(); f.replaceWithText (texto); };
            escreve (origem.getChildFile ("NAM/Tone3000 (livres)/Amp/A/um.nam"), "novo");
            escreve (origem.getChildFile ("NAM/Tone3000 (livres)/Pedal/B/dois.nam"), "x");
            escreve (origem.getChildFile ("IR/Tone3000 (livres)/C/tres.wav"), "x");
            escreve (origem.getChildFile ("CREDITOS.txt"), "autores");
            escreve (nam.getChildFile ("Tone3000 (livres)/Amp/A/um.nam"), "meu");
            const int primeira = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
            const bool certo = nam.getChildFile ("Tone3000 (livres)/Amp/A/um.nam").loadFileAsString() == "meu"
                               && nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").existsAsFile()
                               && ir.getChildFile ("Tone3000 (livres)/C/tres.wav").existsAsFile()
                               && nam.getChildFile ("Tone3000 (livres)/CREDITOS.txt").existsAsFile();
            nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").deleteFile();
            const int segunda = biblioteca::juntaModelosDeOrigem (origem, nam, ir);
            const int semPasta = biblioteca::juntaModelosDeOrigem (t.getChildFile ("nada"), t.getChildFile ("N2"), t.getChildFile ("I2"));
            verifica (primeira == 2 && certo && segunda == 0 && ! nam.getChildFile ("Tone3000 (livres)/Pedal/B/dois.nam").exists()
                          && semPasta == 0 && ! t.getChildFile ("N2").exists(),
                      "biblioteca: os modelos que vêm com o programa entram uma vez, sem pisar os do utilizador");
            t.deleteRecursively();
        }
        using namespace tone3000;
        std::printf ("\n--- Tone3000 ---\n");
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste Tone3000");
        pasta.deleteRecursively();
        pasta.createDirectory();

        {
            // PKCE: o exemplo do RFC 7636 e os gerados (aleatórios a sério, 43 letras base64url).
            const bool rfc = desafioDe ("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM";
            const auto a = Pkce::gera(), b = Pkce::gera();
            const bool formato = a.valido() && a.verificador.length() == 43 && a.verificador.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")
                                 && a.desafio == desafioDe (a.verificador) && a.estado.length() >= 20;
            verifica (rfc && formato && a.verificador != b.verificador && a.estado != b.estado,
                      "tone3000: PKCE S256 (o exemplo do RFC 7636) com verificador e state aleatórios");
        }
        {
            // O endereço de autorização: o Select flow com o catálogo filtrado e a chave do Tonedraw.
            Pkce p;
            p.verificador = juce::String::repeatedString ("a", 43);
            p.desafio = desafioDe (p.verificador);
            p.estado = "estado1";
            const auto u = urlAutorizar ("https://www.tone3000.com", chave(), "http://127.0.0.1:5000/callback", p, { Fluxo::escolherModelo, "pt" });
            const auto s = u.toString (true);
            const auto so = urlAutorizar ("https://www.tone3000.com", chave(), "http://127.0.0.1:5000/callback", p, { Fluxo::entrar, "en" });
            const auto ir = urlAutorizar ("https://www.tone3000.com", chave(), "http://127.0.0.1:5000/callback", p, { Fluxo::escolherIr, "en" });
            const auto load = urlAutorizar ("https://www.tone3000.com", chave(), "http://127.0.0.1:5000/callback", p, { Fluxo::carregarTone, "en", 77 });
            verifica (chave() == "t3k_pub_oWaKtZzDGEJvUDpiiYDethZFdI1LjQIE" && s.startsWith ("https://www.tone3000.com/api/v1/oauth/authorize?")
                          && parametroDe (u, "client_id") == chave() && parametroDe (u, "redirect_uri") == "http://127.0.0.1:5000/callback"
                          && parametroDe (u, "code_challenge_method") == "S256" && parametroDe (u, "code_challenge") == p.desafio
                          && parametroDe (u, "state") == "estado1" && parametroDe (u, "prompt") == "select_tone" && parametroDe (u, "format") == "nam"
                          && parametroDe (u, "architecture") == "2" && parametroDe (u, "locale") == "pt" && parametroDe (u, "response_type") == "code"
                          && parametroDe (so, "prompt").isEmpty() && parametroDe (ir, "format") == "ir" && parametroDe (ir, "gears") == "cab"
                          && parametroDe (load, "prompt") == "load_tone" && parametroDe (load, "tone_id") == "77",
                      "tone3000: o endereço de autorização (chave, retorno, PKCE, state, Select flow, Load Tone)");
            // (v0.94) O catálogo só com pedais (a captura do Overdrive).
            const auto ped = urlAutorizar ("https://www.tone3000.com", chave(), "http://127.0.0.1:5000/callback", p, { Fluxo::escolherPedal, "pt" });
            verifica (parametroDe (ped, "prompt") == "select_tone" && parametroDe (ped, "gears") == "pedal" && parametroDe (ped, "format") == "nam"
                          && parametroDe (ped, "architecture") == "2" && parametroDe (u, "gears") == "amp_amp-cab_pedal",
                      "tone3000 (v0.94): «Procurar pedais» abre o catálogo só com pedais; o dos modelos continua com amps e pedais");
            const auto r = Retorno::le ("http://127.0.0.1:5000/callback?code=abc%2Bd&state=x&tone_id=42");
            const auto c = Retorno::le ("canceled=true&state=y");
            const auto e = Retorno::le ("?error=access_denied&state=z#fim");
            verifica (r.codigo == "abc+d" && r.estado == "x" && r.toneId == "42" && ! r.cancelado && c.cancelado && c.estado == "y"
                          && e.erro == "access_denied" && e.estado == "z",
                      "tone3000: lê o retorno do browser (código, state, tone_id, cancelado, erro)");
        }
        {
            // O servidor do retorno: só 127.0.0.1, 404 a outros caminhos, fecha depois do retorno e
            // ao fim do tempo.
            ServidorLoopback s;
            s.titulo = "Pronto";
            s.mensagem = "Volta";
            juce::String recebido;
            std::atomic<int> vezes { 0 };
            s.aoReceber = [&] (const juce::String& q) { recebido = q; ++vezes; };
            const bool abriu = s.comeca (60000);
            const auto ret = s.retorno();
            int e404 = 0, e200 = 0;
            getHttp ("http://127.0.0.1:" + juce::String (s.porta()) + "/favicon.ico", &e404);
            const bool continua = s.aCorrer();
            const auto pagina = getHttp (ret + "?code=c1&state=s1", &e200);
            juce::Thread::sleep (300);
            int depois = -1;
            getHttp (ret + "?code=c2&state=s2", &depois);
            verifica (abriu && ret.startsWith ("http://127.0.0.1:") && ret.endsWith ("/callback") && e404 == 404 && continua && e200 == 200
                          && pagina.contains ("Volta") && recebido == "code=c1&state=s1" && vezes == 1 && ! s.aCorrer() && depois != 200,
                      "tone3000: o servidor do retorno responde ao /callback, dá 404 ao resto e fecha-se depois");
            ServidorLoopback t;
            std::atomic<bool> acabou { false };
            t.aoAcabarOTempo = [&] { acabou = true; };
            t.comeca (300);
            const auto porta = t.porta();
            juce::Thread::sleep (900);
            int fechado = -1;
            getHttp ("http://127.0.0.1:" + juce::String (porta) + "/callback?code=x", &fechado);
            verifica (acabou && ! t.aCorrer() && fechado != 200, "tone3000: o servidor do retorno fecha-se sozinho ao fim do tempo");
        }

        ApiFalsa api;
        api.nam.reset();
        {
            const auto f = criaModeloNam (pasta.getChildFile ("origem.nam"), "", "");   // sem gear_type: a cabine vem do tone
            f.loadFileAsData (api.nam);
        }
        const auto cofre = pasta.getChildFile ("tone3000.dat");

        {
            // O login completo: o browser volta ao 127.0.0.1 com o código; troca-se (com o
            // verificador do PKCE) e os tokens ficam guardados.
            Cliente c (api.servidor.origem(), api.chave, cofre);
            Login login (c);
            Login::Fim fim;
            int acabou = 0;
            login.aoAcabar = [&] (const Login::Fim& f) { fim = f; ++acabou; };
            juce::String erro;
            const auto u = login.comeca ({ Fluxo::escolherModelo, "pt" }, erro);
            {
                const juce::ScopedLock l (api.trinco);
                api.desafio = parametroDe (u, "code_challenge");
                api.retorno = parametroDe (u, "redirect_uri");
            }
            const auto estado = parametroDe (u, "state");
            const auto pagina = getHttp (api.retorno + "?code=codigo-bom&state=" + estado + "&tone_id=42");
            esperaPor ([&] { return acabou > 0; });
            const auto guardados = leTokens (cofre);
            verifica (! u.isEmpty() && acabou == 1 && fim.estado == Login::Estado::ligado && fim.toneId == 42 && c.ligado()
                          && guardados.acesso == "A1" && guardados.renovacao == "R1" && ! login.aEsperar() && pagina.isNotEmpty()
                          && api.servidor.conta ("/api/v1/oauth/token") == 1,
                      "tone3000: login com o browser: o retorno com o código, a troca com o PKCE, os tokens guardados");

            // Um retorno com outro state não troca nada.
            api.servidor.esquece();
            const auto u2 = login.comeca ({ Fluxo::entrar, "pt" }, erro);
            {
                const juce::ScopedLock l (api.trinco);
                api.desafio = parametroDe (u2, "code_challenge");
                api.retorno = parametroDe (u2, "redirect_uri");
            }
            getHttp (api.retorno + "?code=codigo-bom&state=outro");
            esperaPor ([&] { return acabou > 1; });
            const bool recusou = acabou == 2 && fim.estado == Login::Estado::falhou && api.servidor.conta ("/api/v1/oauth/token") == 0;
            // Cancelado no site, e o erro.
            const auto u3 = login.comeca ({ Fluxo::entrar, "pt" }, erro);
            getHttp (parametroDe (u3, "redirect_uri") + "?canceled=true&state=" + parametroDe (u3, "state"));
            esperaPor ([&] { return acabou > 2; });
            const bool cancelou = fim.estado == Login::Estado::cancelado;
            const auto u4 = login.comeca ({ Fluxo::entrar, "pt" }, erro);
            getHttp (parametroDe (u4, "redirect_uri") + "?error=access_denied&state=" + parametroDe (u4, "state"));
            esperaPor ([&] { return acabou > 3; });
            const bool negou = fim.estado == Login::Estado::falhou && fim.erro.isNotEmpty();
            // Código errado: o Tone3000 recusa a troca.
            const auto u5 = login.comeca ({ Fluxo::entrar, "pt" }, erro);
            {
                const juce::ScopedLock l (api.trinco);
                api.desafio = parametroDe (u5, "code_challenge");
                api.retorno = parametroDe (u5, "redirect_uri");
            }
            getHttp (api.retorno + "?code=codigo-mau&state=" + parametroDe (u5, "state"));
            esperaPor ([&] { return acabou > 4; });
            const bool trocaRecusada = fim.estado == Login::Estado::falhou && fim.erro.contains ("400");
            // O tempo acaba: a porta fecha-se.
            login.comeca ({ Fluxo::entrar, "pt" }, erro, 300);
            const int porta = login.porta();
            esperaPor ([&] { return acabou > 5; }, 3000);
            int fechado = -1;
            getHttp ("http://127.0.0.1:" + juce::String (porta) + "/callback?code=x", &fechado);
            const bool tempo = acabou == 6 && fim.estado == Login::Estado::cancelado && fim.erro.isNotEmpty() && fechado != 200;
            verifica (recusou && cancelou && negou && trocaRecusada && tempo && c.ligado(),
                      "tone3000: login: recusa outro state, cancelado, erro do site, troca recusada e fim do tempo (5 min)");
        }

        {
            // A sessão: renova antes de acabar, repete num 401, e acaba se a renovação for recusada.
            Cliente c (api.servidor.origem(), api.chave, cofre);
            Utilizador u;
            Erro erro;
            const bool primeiro = c.utilizador (u, erro) && u.nome == "Rita Afinada";
            auto t = c.getTokens();
            t.expiraMs = juce::Time::currentTimeMillis() - 1000;   // acabou
            c.poeTokens (t);
            api.servidor.esquece();
            const bool renovou = c.utilizador (u, erro) && c.getTokens().acesso == "A2" && leTokens (cofre).acesso == "A2"
                                 && api.servidor.conta ("/api/v1/oauth/token") == 1;
            {
                const juce::ScopedLock l (api.trinco);
                api.proximos401 = 1;   // o servidor acha que o token já não serve
            }
            api.servidor.esquece();
            const bool repetiu = c.utilizador (u, erro) && c.getTokens().acesso == "A3" && api.servidor.conta ("/api/v1/user") == 2;
            verifica (primeiro && renovou && repetiu, "tone3000: renova o token antes de acabar e repete uma vez num 401");

            // 429: espera o Retry-After curto e repete; um longo diz quanto falta.
            std::vector<Tone> tones;
            int paginas = 0;
            {
                const juce::ScopedLock l (api.trinco);
                api.proximos429 = 1;
                api.retryAfter = "1";
            }
            const auto antes = juce::Time::getMillisecondCounter();
            const bool esperou = c.lista (Lista::emAlta, 1, tones, paginas, erro) && tones.size() == 1
                                 && juce::Time::getMillisecondCounter() - antes >= 900;
            {
                const juce::ScopedLock l (api.trinco);
                api.proximos429 = 2;
                api.retryAfter = "120";
            }
            tones.clear();
            const bool longo = ! c.lista (Lista::emAlta, 1, tones, paginas, erro) && erro.estado == 429 && erro.segundos == 120
                               && textoDoErro (erro).contains ("120");
            {
                const juce::ScopedLock l (api.trinco);
                api.proximos429 = 0;
            }
            verifica (esperou && longo, "tone3000: 429 com Retry-After: espera e repete, ou diz quanto falta");

            // O aviso de parâmetros obsoletos vai para o registo.
            const auto reg = pasta.getChildFile ("registo.txt");
            registo::ligaEm (reg);
            {
                const juce::ScopedLock l (api.trinco);
                api.aviso = "gear=full-rig";
            }
            c.utilizador (u, erro);
            {
                const juce::ScopedLock l (api.trinco);
                api.aviso.clear();
            }
            registo::desliga();
            verifica (reg.loadFileAsString().contains ("gear=full-rig"), "tone3000: os avisos da API (X-Tone3000-Deprecations) vão para o registo");

            // As listas: só NAM e IR, com o criador e as páginas.
            tones.clear();
            const bool listou = c.lista (Lista::favoritos, 2, tones, paginas, erro) && tones.size() == 2 && paginas == 3
                                && tones[0].criador.mostrado() == "Marta V" && tones[1].criador.mostrado() == "@ze" && tones[1].eIr()
                                && tones[0].licenca == "t3k" && tones[0].etiquetas[0] == "crunch"
                                && api.servidor.conta ("/api/v1/tones/favorited?page=2&page_size=20") == 1;
            bool caminhos = true;
            for (int i = 0; i < numListas; ++i)
                caminhos = caminhos && caminhoDaLista ((Lista) i, 1).startsWith ("/api/v1/tones/");
            verifica (listou && caminhos, "tone3000: as listas (favoritos, descarregados, os meus, em alta, novos) sem os formatos que não carregam");

            // Os ficheiros de um NAM: A1 e custom sem 'architecture', A2 com ele; juntos sem repetir.
            Tone tn;
            std::vector<Ficheiro> fs, fsIr;
            api.servidor.esquece();
            const bool ficha = c.tone (42, tn, erro) && tn.titulo == "Tweed Teste" && c.ficheiros (tn, fs, erro);
            Tone sala;
            c.tone (44, sala, erro);
            c.ficheiros (sala, fsIr, erro);
            verifica (ficha && fs.size() == 3 && fs[0].arquitetura == "1" && fs[1].arquitetura == "custom" && fs[2].arquitetura == "2"
                          && api.servidor.conta ("/api/v1/models?") == 3 && fsIr.size() == 1 && fsIr[0].extensao() == ".wav"
                          && fs[0].extensao() == ".nam" && nomeDoFicheiro (fs[0]) == "Tweed A1.nam",
                      "tone3000: os ficheiros de um tone (A1 e A2 em dois pedidos, sem repetidos; a IR num só)");

            // A descarga leva o Bearer; um redirecionamento para outro servidor vai sem ele; um
            // model_url de outro servidor vai pelo caminho a este.
            ServidorFalso outro;
            std::atomic<bool> outroComToken { true };
            outro.trata = [&] (const ServidorFalso::Pedido& p)
            {
                outroComToken = p.cab.containsKey ("Authorization");
                ServidorFalso::Resp r;
                r.binario = api.nam;
                return r;
            };
            const auto d1 = pasta.getChildFile ("vindos").getChildFile ("a1.nam");
            const bool direto = c.descarrega (fs[0], d1, nullptr, erro) && d1.loadFileAsString() == api.nam.toString();
            const auto pedidoFicheiro = api.servidor.recebidos().back();
            {
                const juce::ScopedLock l (api.trinco);
                api.redireciona = outro.origem();
            }
            const auto d2 = pasta.getChildFile ("vindos").getChildFile ("a2.nam");
            const bool redirecionou = c.descarrega (fs[2], d2, nullptr, erro) && d2.existsAsFile() && ! outroComToken.load();
            {
                const juce::ScopedLock l (api.trinco);
                api.redireciona.clear();
            }
            auto estranho = fs[0];
            estranho.url = "https://cdn.exemplo.invalid/files/1/x.nam";
            api.servidor.esquece();
            const auto d3 = pasta.getChildFile ("vindos").getChildFile ("a3.nam");
            const bool reenraizou = c.descarrega (estranho, d3, nullptr, erro) && api.servidor.conta ("/files/1/x.nam") == 1;
            auto inexistente = fs[0];
            inexistente.url = api.servidor.origem() + "/nao/existe.nam";
            const auto d4 = pasta.getChildFile ("vindos").getChildFile ("a4.nam");
            const bool falhou = ! c.descarrega (inexistente, d4, nullptr, erro) && erro.estado == 404 && ! d4.exists()
                                && ! d4.getSiblingFile ("a4.nam.parte").exists();
            verifica (direto && pedidoFicheiro.cab["Authorization"].startsWith ("Bearer ") && redirecionou && reenraizou && falhou,
                      "tone3000: descarrega com o Bearer, que não segue para outro servidor; um 404 não deixa ficheiro");

            // Para a biblioteca: Tone3000/<criador>/<título>/, com o .tone3000.json ao lado.
            const auto raiz = pasta.getChildFile ("NAM");
            const auto destino = pastaDoTone (raiz, tn);
            juce::String e2;
            const auto ficou = biblioteca::importa (d1, destino, e2);
            const bool gravou = gravaMetadados (destino, tn, { { fs[0], ficou } });
            const auto o = origemDe (ficou);
            verifica (ficou.existsAsFile() && destino == raiz.getChildFile ("Tone3000").getChildFile ("marta").getChildFile ("Tweed Teste")
                          && gravou && o.existe && o.toneId == 42 && o.modelId == 1 && o.licenca == "t3k" && o.criador == "Marta V"
                          && o.url.contains ("t-42") && ! origemDe (d2).existe,
                      "tone3000: o ficheiro vai para Tone3000/<criador>/<título> com o tone, o criador e a licença ao lado");

            // A renovação recusada acaba com a sessão (os tokens apagam-se).
            t = c.getTokens();
            t.expiraMs = 0;
            c.poeTokens (t);
            {
                const juce::ScopedLock l (api.trinco);
                api.recusaRenovacao = true;
            }
            const bool acabou = ! c.utilizador (u, erro) && erro.estado == 401 && ! c.ligado() && ! cofre.exists();
            {
                const juce::ScopedLock l (api.trinco);
                api.recusaRenovacao = false;
            }
            verifica (acabou, "tone3000: se a renovação for recusada, a sessão acaba e os tokens apagam-se");
        }

        {
            // Nomes de pastas seguros; os tokens no disco; «Sair» apaga-os.
            const bool nomes = nomeDePasta ("AC/DC: Back?") == "AC DC Back" && nomeDePasta ("con") == "_con" && nomeDePasta ("..") == "Sem nome"
                               && nomeDePasta (juce::String::repeatedString ("x", 90)).length() == 60 && nomeDePasta ("  a..  ") == "a"
                               && nomeDePasta ("..\\..\\fora") == "fora";
            Tokens t { "aa", "rr", 123 };
            const auto f = pasta.getChildFile ("cofre").getChildFile ("tone3000.dat");
            const bool gravou = gravaTokens (f, t);
            const auto lidos = leTokens (f);
            Cliente c ("http://127.0.0.1:1", "x", f);
            const bool ligou = c.ligado();
            c.sai();
            verifica (nomes && gravou && lidos.acesso == "aa" && lidos.renovacao == "rr" && lidos.expiraMs == 123 && ligou && ! c.ligado()
                          && ! f.exists() && ! leTokens (f).valido() && ficheiroDosTokens().getFileName() == "tone3000.dat",
                      "tone3000: nomes de pastas seguros; os tokens guardam-se e «Sair» apaga-os");
            verifica (nomeLicenca ("t3k") == "T3K" && nomeLicenca ("cc-by-nc") == "CC BY-NC" && nomeLicenca ("cco") == "CC0"
                          && fraseLicenca ("t3k").contains ("partilhar") && cabineDoGear ("amp") == biblioteca::Cabine::precisa
                          && cabineDoGear ("amp-cab") == biblioteca::Cabine::incluida && cabineDoGear ("pedal") == biblioteca::Cabine::pedal,
                      "tone3000: o nome e a frase de cada licença; a cabine a partir do tipo do tone");
        }

        {
            // O painel, de ponta a ponta: entrar pelo Select flow, a ficha do tone escolhido,
            // descarregar para a biblioteca e usar no canal.
            cofre.deleteFile();
            const auto nam = pasta.getChildFile ("Biblioteca NAM"), ir = pasta.getChildFile ("Biblioteca IR");
            stage::Tone3000Painel p (nam, ir, std::make_unique<Cliente> (api.servidor.origem(), api.chave, cofre));
            p.setSize (1400, 820);
            juce::URL aberto;
            p.abreBrowser = [&] (const juce::URL& u) { aberto = juce::URL (u.toString (true)); return true; };   // sem copiar (o JUCE copia um MemoryBlock vazio com memcpy nulo)
            const bool semSessao = p.getModo() == stage::Tone3000Painel::Modo::entrar;
            p.entrar (Fluxo::escolherModelo);
            const bool espera = p.aEsperarBrowser() && parametroDe (aberto, "prompt") == "select_tone";
            {
                const juce::ScopedLock l (api.trinco);
                api.desafio = parametroDe (aberto, "code_challenge");
                api.retorno = parametroDe (aberto, "redirect_uri");
            }
            getHttp (api.retorno + "?code=codigo-bom&state=" + parametroDe (aberto, "state") + "&tone_id=42");
            const bool ficha = esperaPor ([&] { return p.getModo() == stage::Tone3000Painel::Modo::ficha && p.numFicheiros() == 3 && ! p.ocupado(); });
            const bool escolhas = p.ficheiroEscolhido (0) && ! p.ficheiroEscolhido (1) && p.ficheiroEscolhido (2)
                                  && p.getTone().titulo == "Tweed Teste" && p.getCabine() == biblioteca::Cabine::precisa;
            esperaPor ([&] { return p.getUtilizador().isNotEmpty(); }, 3000);
            p.createComponentSnapshot (p.getLocalBounds());
            p.escolheFicheiro (2, false);
            p.descarregar();
            const bool veio = esperaPor ([&] { return ! p.ocupado() && ! p.getFeitos().isEmpty(); });
            const auto f = p.getFeitos().isEmpty() ? juce::File() : p.getFeitos()[0];
            const bool naBiblioteca = p.getFeitos().size() == 1 && f.isAChildOf (nam.getChildFile ("Tone3000").getChildFile ("marta"))
                                      && f.getSiblingFile (ficheiroMetadados).existsAsFile() && biblioteca::cabineDe (f) == biblioteca::Cabine::precisa
                                      && p.getMensagem().contains ("Tone3000/marta/Tweed Teste");
            int canal = -1;
            juce::File usado;
            p.onUsarModelo = [&] (int ch, const juce::File& fi) { canal = ch; usado = fi; };
            p.usar (1);
            std::printf ("      Painel: \"%s\" | %s | %s\n", p.getMensagem().toRawUTF8(), p.getUtilizador().toRawUTF8(), f.getFullPathName().toRawUTF8());
            verifica (semSessao && espera && ficha && escolhas && veio && naBiblioteca && canal == 1 && usado == f && p.getUtilizador() == "Rita Afinada",
                      "tone3000: o painel entra pelo Select flow, abre a ficha, descarrega para a biblioteca e usa no canal");

            // As listas no painel, e em inglês sem textos por traduzir (também as vistas da demonstração).
            p.voltar();
            const bool lista = esperaPor ([&] { return p.getModo() == stage::Tone3000Painel::Modo::lista && p.tonesDaLista().size() == 2 && ! p.ocupado(); });
            p.escolheLista (Lista::emAlta);
            esperaPor ([&] { return ! p.ocupado() && p.tonesDaLista().size() == 1; });
            lingua::limpaFaltas();
            lingua::fixa (lingua::Lingua::en);
            p.createComponentSnapshot (p.getLocalBounds());
            stage::Tone3000Painel q (nam, ir, std::make_unique<Cliente> (api.servidor.origem(), api.chave, pasta.getChildFile ("sem.dat")));
            q.setSize (1000, 660);
            for (const char* vista : { "ENTRAR", "ESPERA", "", "FICHA", "PRONTO" })
            {
                q.demonstracao (vista);
                q.createComponentSnapshot (q.getLocalBounds());
            }
            q.mudaCabine();
            q.mudaCategoria();
            q.createComponentSnapshot (q.getLocalBounds());
            for (const char* l : { "t3k", "cc-by", "cc-by-sa", "cc-by-nd", "cc-by-nc", "cc-by-nc-sa", "cc-by-nc-nd", "cco", "outra" })
                fraseLicenca (l);
            for (const char* g : { "amp", "amp-cab", "pedal", "outboard", "cab", "space", "experimental" })
                nomeGear (g);
            const auto faltas = lingua::faltas();
            for (const auto& fa : faltas)
                std::printf ("      Falta a tradução: \"%s\"\n", fa.toRawUTF8());
            lingua::fixa (lingua::Lingua::pt);
            lingua::limpaFaltas();
            p.sair();
            verifica (lista && faltas.isEmpty() && p.getModo() == stage::Tone3000Painel::Modo::entrar && ! cofre.exists(),
                      "tone3000: o painel mostra as listas, sai da conta, e em inglês não tem textos por traduzir");
        }
        {
            // Os pontos de entrada: a lista do amp, a da cabine e a «Ligar a guitarra» abrem o painel.
            BactoneProcessor proc;
            proc.setPlayConfigDetails (1, 2, 48000.0, 256);
            auto editor = abreEditor (proc);
            auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            auto amp = palco->ampMenu (0);
            amp.escolhe (opcao (amp.menu, juce::String::fromUTF8 ("Descarregar modelos gratuitos (tone3000.com)...")));
            const bool doAmp = esperaPor ([&] { return palco->getTone3000Panel() != nullptr; }, 2000) && palco->isPanelOpen();
            palco->closePanel();
            auto cab = palco->cabMenu();
            const int item = opcao (cab.menu, juce::String::fromUTF8 ("Descarregar IR gratuitas (tone3000.com)..."));
            cab.escolhe (item);
            const bool daCabine = item != 0 && esperaPor ([&] { return palco->getTone3000Panel() != nullptr; }, 2000);
            palco->closePanel();
            palco->setChecklistFile (pasta.getChildFile ("PrimeiraVez.txt"));
            palco->estadoDaPlaca = [] { return stage::PrimeiraVez::Placa(); };   // a fingir (só no programa)
            palco->onNovidades = [] (const juce::String&, const juce::String&) {};   // sem a janela das novidades
            palco->openChecklist();
            bool daLista = false;
            if (auto* pv = palco->getChecklist())
            {
                pv->atualiza();
                if (auto* b = pv->botao (stage::PrimeiraVez::som, 0))
                {
                    b->triggerClick();
                    daLista = esperaPor ([&] { return palco->getTone3000Panel() != nullptr; }, 2000);
                }
            }
            palco->closePanel();
            verifica (doAmp && daCabine && daLista && palco->getTone3000Panel() == nullptr,
                      "tone3000: a lista do amp, a da cabine e a «Ligar a guitarra» abrem o painel do Tone3000");
        }
        pasta.deleteRecursively();
    }
}
