// Windows: a DPAPI (cifrar os tokens) e o BCryptGenRandom (o aleatório do PKCE). Os cabeçalhos do
// Windows vêm antes dos do JUCE (como no exemplo oficial).
#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <wincrypt.h>
 #include <bcrypt.h>
 #if defined (_MSC_VER)
  #pragma comment (lib, "crypt32.lib")
  #pragma comment (lib, "bcrypt.lib")
 #endif
#endif

#include "Tone3000.h"
#include "Lingua.h"
#include "Registo.h"
#include "PastaUtilizador.h"

#include <juce_cryptography/juce_cryptography.h>
#include <cstdio>
#include <map>

#ifndef TONEDRAW_T3K_KEY
 #define TONEDRAW_T3K_KEY ""
#endif

using lingua::T;

namespace tone3000
{
namespace
{
    constexpr juce::int64 renovarAntesMs = 60 * 1000;   // renova o token 60 s antes de acabar
    constexpr const char* caminhoToken = "/api/v1/oauth/token";

    juce::String texto (const juce::var& v, const char* chave)
    {
        const auto p = v.getProperty (chave, juce::var());
        return p.isVoid() || p.isUndefined() ? juce::String() : p.toString();
    }

    int numero (const juce::var& v, const char* chave)
    {
        const auto p = v.getProperty (chave, juce::var());
        return p.isVoid() || p.isUndefined() ? 0 : (int) p;
    }

    juce::String formulario (std::initializer_list<std::pair<juce::String, juce::String>> campos)
    {
        juce::StringArray partes;
        for (const auto& [k, v] : campos)
            partes.add (juce::URL::addEscapeChars (k, true) + "=" + juce::URL::addEscapeChars (v, true));
        return partes.joinIntoString ("&");
    }

    // "http://maquina:porta" de um endereço (sem o caminho), em minúsculas.
    juce::String servidorDe (const juce::String& url)
    {
        const auto esquema = url.upToFirstOccurrenceOf ("://", false, false).toLowerCase();
        auto resto = url.fromFirstOccurrenceOf ("://", false, false);
        resto = resto.upToFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("?", false, false)
                    .upToFirstOccurrenceOf ("#", false, false).toLowerCase();
        resto = resto.fromLastOccurrenceOf ("@", false, false);   // sem utilizador:password@
        if (! resto.containsChar (':') || resto.endsWithChar (']'))
            resto << ":" << (esquema == "https" ? "443" : "80");
        return esquema + "://" + resto;
    }

    // O caminho e a consulta de um endereço ("/api/v1/...?..."), "/" se não tiver.
    juce::String caminhoDe (const juce::String& url)
    {
        const auto resto = url.fromFirstOccurrenceOf ("://", false, false);
        return resto.containsChar ('/') ? resto.fromFirstOccurrenceOf ("/", true, false) : juce::String ("/");
    }

    // Uma thread para uma só tarefa (a troca do código no Login).
    class Tarefa : public juce::Thread
    {
    public:
        explicit Tarefa (std::function<void()> f) : juce::Thread ("Tonedraw Tone3000"), funcao (std::move (f)) {}
        void run() override { funcao(); }
    private:
        std::function<void()> funcao;
    };
}

juce::String chave() { return TONEDRAW_T3K_KEY; }

juce::String origem()
{
    const auto daVariavel = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_T3K_API", {}).trim();
    return (daVariavel.isNotEmpty() ? daVariavel : juce::String (site)).trimCharactersAtEnd ("/");
}

// --- Aleatório e PKCE ---

bool bytesAleatorios (void* destino, size_t n)
{
   #if defined (_WIN32)
    // NTSTATUS: >= 0 é sucesso (o BCRYPT_SUCCESS, sem depender de onde vem o NTSTATUS).
    return (LONG) BCryptGenRandom (nullptr, (PUCHAR) destino, (ULONG) n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
   #else
    // O FileInputStream do JUCE acha que o /dev/urandom está vazio (tamanho 0): fopen.
    auto* f = std::fopen ("/dev/urandom", "rb");
    if (f == nullptr)
        return false;
    const bool ok = std::fread (destino, 1, n, f) == n;
    std::fclose (f);
    return ok;
   #endif
}

juce::String base64Url (const void* dados, size_t n)
{
    return juce::Base64::toBase64 (dados, n).replaceCharacter ('+', '-').replaceCharacter ('/', '_').removeCharacters ("=");
}

juce::String desafioDe (const juce::String& verificador)
{
    const juce::SHA256 sha (verificador.toRawUTF8(), verificador.getNumBytesAsUTF8());
    const auto bruto = sha.getRawData();
    return base64Url (bruto.getData(), bruto.getSize());
}

Pkce Pkce::gera()
{
    Pkce p;
    unsigned char v[32], e[16];
    if (! bytesAleatorios (v, sizeof (v)) || ! bytesAleatorios (e, sizeof (e)))
        return p;
    p.verificador = base64Url (v, sizeof (v));   // 43 letras
    p.desafio = desafioDe (p.verificador);
    p.estado = base64Url (e, sizeof (e));
    return p;
}

juce::URL urlAutorizar (const juce::String& api, const juce::String& id, const juce::String& retorno, const Pkce& pkce,
                        const PedidoAutorizacao& pedido)
{
    auto url = juce::URL (api + "/api/v1/oauth/authorize")
                   .withParameter ("client_id", id)
                   .withParameter ("redirect_uri", retorno)
                   .withParameter ("response_type", "code")
                   .withParameter ("code_challenge", pkce.desafio)
                   .withParameter ("code_challenge_method", "S256")
                   .withParameter ("state", pkce.estado);
    // O catálogo do Select flow já filtrado pelo que o Tonedraw carrega. architecture=2: sem ele o
    // catálogo fica nos A1 e custom (por confirmar se aceita os dois de uma vez; os ficheiros
    // pedem-se depois com e sem, ver Cliente::ficheiros).
    switch (pedido.fluxo)
    {
        case Fluxo::escolherModelo:
            url = url.withParameter ("prompt", "select_tone").withParameter ("gears", "amp_amp-cab_pedal")
                     .withParameter ("format", "nam").withParameter ("architecture", "2").withParameter ("preview", "true");
            break;
        case Fluxo::escolherPedal:
            // (v0.94) O catálogo só com pedais, para a captura do Overdrive.
            url = url.withParameter ("prompt", "select_tone").withParameter ("gears", "pedal")
                     .withParameter ("format", "nam").withParameter ("architecture", "2").withParameter ("preview", "true");
            break;
        case Fluxo::escolherIr:
            url = url.withParameter ("prompt", "select_tone").withParameter ("gears", "cab")
                     .withParameter ("format", "ir").withParameter ("preview", "true");
            break;
        case Fluxo::carregarTone:
            url = url.withParameter ("prompt", "load_tone").withParameter ("tone_id", juce::String (pedido.toneId));
            break;
        case Fluxo::entrar:
            break;
    }
    if (pedido.locale.isNotEmpty())
        url = url.withParameter ("locale", pedido.locale);
    return url;
}

Retorno Retorno::le (const juce::String& consultaOuUrl)
{
    auto consulta = consultaOuUrl.containsChar ('?') ? consultaOuUrl.fromFirstOccurrenceOf ("?", false, false) : consultaOuUrl;
    consulta = consulta.upToFirstOccurrenceOf ("#", false, false);
    Retorno r;
    for (const auto& par : juce::StringArray::fromTokens (consulta, "&", {}))
    {
        const auto k = juce::URL::removeEscapeChars (par.upToFirstOccurrenceOf ("=", false, false));
        const auto v = juce::URL::removeEscapeChars (par.fromFirstOccurrenceOf ("=", false, false).replaceCharacter ('+', ' '));
        if (k == "code") r.codigo = v;
        else if (k == "state") r.estado = v;
        else if (k == "error") r.erro = v;
        else if (k == "tone_id") r.toneId = v;
        else if (k == "canceled") r.cancelado = v == "true";
    }
    return r;
}

// --- Tipos ---

juce::String Criador::mostrado() const
{
    if (nome.isNotEmpty())
        return nome;
    return username.isNotEmpty() ? "@" + username : juce::String ("?");
}

Tone Tone::de (const juce::var& v)
{
    Tone t;
    t.id = numero (v, "id");
    const auto u = v.getProperty ("user", juce::var());
    t.criador.username = texto (u, "username");
    t.criador.nome = texto (u, "display_name");
    t.criador.avatar = texto (u, "avatar_url");
    t.criador.url = texto (u, "url");
    t.criador.verificado = (bool) u.getProperty ("is_verified", false);
    t.titulo = texto (v, "title");
    t.descricao = texto (v, "description");
    t.gear = texto (v, "gear");
    t.formato = texto (v, "format");
    t.licenca = texto (v, "license");
    t.url = texto (v, "url");
    if (auto* a = v.getProperty ("tags", juce::var()).getArray())
        for (const auto& e : *a)
            t.etiquetas.add (e.isObject() ? texto (e, "name") : e.toString());
    t.modelos = numero (v, "models_count");
    t.irs = numero (v, "irs_count");
    return t;
}

juce::String Ficheiro::extensao() const
{
    const auto f = caminhoDe (url).upToFirstOccurrenceOf ("?", false, false).fromLastOccurrenceOf ("/", false, false);
    const auto e = f.containsChar ('.') ? "." + f.fromLastOccurrenceOf (".", false, false).toLowerCase() : juce::String();
    if (e == ".nam" || e == ".wav" || e == ".aif" || e == ".aiff" || e == ".flac")
        return e;
    return arquitetura.isNotEmpty() ? ".nam" : ".wav";
}

Ficheiro Ficheiro::de (const juce::var& v)
{
    Ficheiro f;
    f.id = numero (v, "id");
    f.toneId = numero (v, "tone_id");
    f.nome = texto (v, "name");
    f.url = texto (v, "model_url");
    f.tamanho = texto (v, "size");
    f.arquitetura = texto (v, "architecture_version");
    return f;
}

juce::String nomeLicenca (const juce::String& l)
{
    if (l == "t3k") return "T3K";
    if (l == "cco" || l == "cc0") return "CC0";
    if (l.isEmpty()) return "?";
    return l.toUpperCase().replace ("CC-", "CC ");
}

juce::String fraseLicenca (const juce::String& l)
{
    if (l == "t3k") return T ("podes tocar e gravar com ele; não podes partilhar nem vender o ficheiro.");
    if (l == "cco" || l == "cc0") return T ("domínio público: podes fazer o que quiseres com ele.");
    if (l == "cc-by") return T ("podes usar e partilhar, dizendo quem o fez.");
    if (l == "cc-by-sa") return T ("podes usar e partilhar, dizendo quem o fez e com a mesma licença.");
    if (l == "cc-by-nd") return T ("podes usar e partilhar sem alterações, dizendo quem o fez.");
    if (l == "cc-by-nc") return T ("podes usar e partilhar, dizendo quem o fez, mas não para fins comerciais.");
    if (l == "cc-by-nc-sa") return T ("podes usar e partilhar, dizendo quem o fez, com a mesma licença e não para fins comerciais.");
    if (l == "cc-by-nc-nd") return T ("podes usar e partilhar sem alterações, dizendo quem o fez, mas não para fins comerciais.");
    return T ("vê a licença na página do tone.");
}

juce::String nomeGear (const juce::String& g)
{
    if (g == "amp") return T ("Amp");
    if (g == "amp-cab" || g == "full-rig") return T ("Amp + coluna");
    if (g == "pedal") return T ("Pedal");
    if (g == "outboard") return T ("Outboard");
    if (g == "cab" || g == "ir") return T ("Coluna (IR)");
    if (g == "space") return T ("Espaço");
    if (g == "experimental") return T ("Experimental");
    return g;
}

biblioteca::Cabine cabineDoGear (const juce::String& g)
{
    using biblioteca::Cabine;
    if (g == "amp") return Cabine::precisa;
    if (g == "amp-cab" || g == "full-rig") return Cabine::incluida;
    if (g == "pedal") return Cabine::pedal;
    return Cabine::desconhecida;
}

juce::String caminhoDaLista (Lista l, int pagina)
{
    const juce::String p = "?page=" + juce::String (juce::jmax (1, pagina)) + "&page_size=20";
    switch (l)
    {
        case Lista::favoritos:     return "/api/v1/tones/favorited" + p;
        case Lista::descarregados: return "/api/v1/tones/downloaded" + p;
        case Lista::meus:          return "/api/v1/tones/created" + p;
        case Lista::emAlta:        return "/api/v1/tones/trending";
        case Lista::novos:         return "/api/v1/tones/latest";
    }
    return {};
}

// --- Tokens ---

juce::String Tokens::paraJson() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("access_token", acesso);
    o->setProperty ("refresh_token", renovacao);
    o->setProperty ("expires_at", expiraMs);
    return juce::JSON::toString (juce::var (o), true);
}

Tokens Tokens::deJson (const juce::String& json)
{
    const auto v = juce::JSON::parse (json);
    Tokens t;
    t.acesso = texto (v, "access_token");
    t.renovacao = texto (v, "refresh_token");
    t.expiraMs = (juce::int64) v.getProperty ("expires_at", 0);
    return t;
}

Tokens Tokens::deResposta (const juce::var& corpo)
{
    Tokens t;
    t.acesso = texto (corpo, "access_token");
    t.renovacao = texto (corpo, "refresh_token");
    const auto em = corpo.getProperty ("expires_in", 3600);
    t.expiraMs = juce::Time::currentTimeMillis() + (juce::int64) ((double) em * 1000.0);
    return t;
}

juce::File ficheiroDosTokens() { return pastaUtilizador().getChildFile ("tone3000.dat"); }

bool gravaTokens (const juce::File& f, const Tokens& t)
{
    if (! t.valido())
        return ! f.exists() || f.deleteFile();
    const auto json = t.paraJson();
    juce::MemoryBlock dados;
   #if defined (_WIN32)
    // DPAPI: só este utilizador do Windows decifra (mesmo copiado para outro PC, não serve).
    DATA_BLOB entrada { (DWORD) json.getNumBytesAsUTF8(), (BYTE*) json.toRawUTF8() };
    DATA_BLOB saida {};
    if (! CryptProtectData (&entrada, L"Tonedraw Tone3000", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &saida))
        return false;
    dados.append (saida.pbData, saida.cbData);
    LocalFree (saida.pbData);
   #else
    // Linux e Mac: só para os testes (o Mac, quando houver, deve usar o Keychain).
    dados.append (json.toRawUTF8(), json.getNumBytesAsUTF8());
   #endif
    if (! f.getParentDirectory().createDirectory())
        return false;
    // Escrita atómica: um temporário ao lado e depois troca.
    const auto temporario = f.getSiblingFile (f.getFileName() + ".novo");
    if (! temporario.replaceWithData (dados.getData(), dados.getSize()))
        return false;
    return temporario.moveFileTo (f);
}

Tokens leTokens (const juce::File& f)
{
    juce::MemoryBlock dados;
    if (! f.existsAsFile() || ! f.loadFileAsData (dados) || dados.isEmpty())
        return {};
   #if defined (_WIN32)
    DATA_BLOB entrada { (DWORD) dados.getSize(), (BYTE*) dados.getData() };
    DATA_BLOB saida {};
    if (! CryptUnprotectData (&entrada, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &saida))
        return {};
    const auto json = juce::String::fromUTF8 ((const char*) saida.pbData, (int) saida.cbData);
    LocalFree (saida.pbData);
    return Tokens::deJson (json);
   #else
    return Tokens::deJson (dados.toString());
   #endif
}

// --- HTTP ---

juce::String textoDoErro (const Erro& e)
{
    if (e.texto.isEmpty())
        return T ("O Tone3000 respondeu com um erro ({n}).").replace ("{n}", juce::String (e.estado));
    return T (e.texto).replace ("{n}", juce::String (e.estado)).replace ("{s}", juce::String (e.segundos));
}

juce::var Resposta::json() const
{
    return juce::JSON::parse (corpo.toString());
}

bool mesmoServidor (const juce::String& a, const juce::String& b)
{
    return servidorDe (a) == servidorDe (b);
}

Resposta envia (const Pedido& pedido)
{
    Resposta r;
    juce::String url = pedido.url, metodo = pedido.metodo, corpo = pedido.corpo;
    auto cabecalhos = pedido.cabecalhos;
    for (int salto = 0; salto <= 5; ++salto)
    {
        if (! url.startsWithIgnoreCase ("http://") && ! url.startsWithIgnoreCase ("https://"))
        {
            r.estado = 0;
            r.erro = juce::String::fromUTF8 ("Endereço inválido.");
            return r;
        }
        const bool comCorpo = metodo == "POST";
        juce::URL u (url);
        if (comCorpo)
            u = u.withPOSTData (corpo);
        juce::WebInputStream s (u, comCorpo);
        juce::String linhas;
        for (const auto& k : cabecalhos.getAllKeys())
            linhas << k << ": " << cabecalhos[k] << "\r\n";
        s.withExtraHeaders (linhas).withConnectionTimeout (pedido.tempoMs).withNumRedirectsToFollow (0);
        if (! comCorpo && metodo != "GET")
            s.withCustomRequestCommand (metodo);
        const bool ligou = s.connect (nullptr);
        r.estado = s.getStatusCode();
        r.cabecalhos.clear();
        r.corpo.reset();
        const auto recebidos = s.getResponseHeaders();
        for (const auto& k : recebidos.getAllKeys())
            r.cabecalhos.set (k.toLowerCase(), recebidos[k]);
        if (! ligou && r.estado <= 0)
        {
            r.estado = 0;
            r.erro = juce::String::fromUTF8 ("Sem ligação ao tone3000.com. Confirma a rede e tenta outra vez.");
            return r;
        }
        // Redirecionamento: à mão, para o Authorization não ir para outro servidor.
        const auto destino = r.cabecalho ("location").trim();
        if (r.estado >= 300 && r.estado < 400 && destino.isNotEmpty())
        {
            auto novo = destino;
            if (novo.startsWith ("//"))
                novo = url.upToFirstOccurrenceOf ("//", false, false) + novo;
            else if (novo.startsWithChar ('/'))
                novo = servidorDe (url) + novo;
            else if (! novo.containsIgnoreCase ("://"))
                novo = url.upToLastOccurrenceOf ("/", true, false) + novo;
            if (! mesmoServidor (url, novo))
                cabecalhos.remove ("Authorization");
            if (r.estado == 303 || ((r.estado == 301 || r.estado == 302) && metodo == "POST"))
            {
                metodo = "GET";
                corpo.clear();
            }
            url = novo;
            continue;
        }

        const auto total = s.getTotalLength();
        if (total > pedido.maximo)
        {
            r.erro = juce::String::fromUTF8 ("O ficheiro é grande demais.");
            r.estado = 0;
            return r;
        }
        std::unique_ptr<juce::OutputStream> saida;
        juce::File parte;
        const bool paraFicheiro = pedido.destino != juce::File() && r.estado >= 200 && r.estado < 300;
        if (paraFicheiro)
        {
            parte = pedido.destino.getSiblingFile (pedido.destino.getFileName() + ".parte");
            pedido.destino.getParentDirectory().createDirectory();
            parte.deleteFile();
            auto f = std::make_unique<juce::FileOutputStream> (parte);
            if (! f->openedOk())
            {
                r.erro = juce::String::fromUTF8 ("Não deu para escrever no disco.");
                r.estado = 0;
                return r;
            }
            saida = std::move (f);
        }
        else
            saida = std::make_unique<juce::MemoryOutputStream> (r.corpo, false);

        juce::HeapBlock<char> bloco (64 * 1024);
        juce::int64 lidos = 0;
        bool falhou = false;
        while (! s.isExhausted())
        {
            const int n = s.read (bloco, 64 * 1024);
            if (n <= 0)
                break;
            lidos += n;
            if (lidos > pedido.maximo || ! saida->write (bloco, (size_t) n))
            {
                r.erro = lidos > pedido.maximo ? juce::String::fromUTF8 ("O ficheiro é grande demais.")
                                               : juce::String::fromUTF8 ("Não deu para escrever no disco.");
                falhou = true;
                break;
            }
            if (pedido.progresso != nullptr && ! pedido.progresso (lidos, total))
            {
                r.erro = "Cancelado.";
                falhou = true;
                break;
            }
        }
        if (! falhou && total > 0 && lidos < total)
        {
            r.erro = juce::String::fromUTF8 ("A ligação caiu a meio. Tenta outra vez.");
            falhou = true;
        }
        saida.reset();
        if (paraFicheiro)
        {
            if (falhou || ! parte.moveFileTo (pedido.destino))
            {
                parte.deleteFile();
                if (r.erro.isEmpty())
                    r.erro = juce::String::fromUTF8 ("Não deu para escrever no disco.");
                r.estado = 0;
                return r;
            }
        }
        else if (falhou)
            r.estado = 0;
        return r;
    }
    r.estado = 0;
    r.erro = juce::String::fromUTF8 ("O tone3000.com mandou para outro lado vezes demais.");
    return r;
}

// --- O cliente ---

Cliente::Cliente (juce::String o, juce::String c, juce::File cofre)
    : api (o.trimCharactersAtEnd ("/")), client (std::move (c)), ficheiroCofre (std::move (cofre))
{
    tokens = leTokens (ficheiroCofre);
}

bool Cliente::ligado() const
{
    const juce::ScopedLock l (trinco);
    return tokens.valido();
}

Tokens Cliente::getTokens() const
{
    const juce::ScopedLock l (trinco);
    return tokens;
}

void Cliente::poeTokens (const Tokens& t)
{
    {
        const juce::ScopedLock l (trinco);
        tokens = t;
    }
    if (! gravaTokens (ficheiroCofre, t))
        registo::escreve (juce::String::fromUTF8 ("Tone3000: não deu para guardar a sessão em ") + ficheiroCofre.getFullPathName());
}

void Cliente::sai()
{
    poeTokens ({});
}

bool Cliente::trocaCodigo (const juce::String& codigo, const juce::String& verificador, const juce::String& retorno, Erro& erro)
{
    Pedido p;
    p.url = api + caminhoToken;
    p.metodo = "POST";
    p.cabecalhos.set ("Content-Type", "application/x-www-form-urlencoded");
    p.cabecalhos.set ("Accept", "application/json");
    p.corpo = formulario ({ { "grant_type", "authorization_code" }, { "code", codigo }, { "code_verifier", verificador },
                            { "redirect_uri", retorno }, { "client_id", client } });
    const auto r = envia (p);
    const auto novos = r.ok() ? Tokens::deResposta (r.json()) : Tokens();
    if (! novos.valido())
    {
        erro.estado = r.estado;
        erro.texto = r.estado == 0 ? r.erro : juce::String::fromUTF8 ("O Tone3000 não aceitou a entrada ({n}). Tenta outra vez.");
        registo::escreve ("Tone3000: a troca do código falhou (" + juce::String (r.estado) + ")");
        return false;
    }
    poeTokens (novos);
    return true;
}

bool Cliente::renova()
{
    const std::lock_guard<std::mutex> so (umaRenovacao);
    const auto atual = getTokens();
    if (! atual.valido())
        return false;
    // Outra thread pode já ter renovado enquanto esta esperava.
    if (juce::Time::currentTimeMillis() < atual.expiraMs - renovarAntesMs)
        return true;

    Pedido p;
    p.url = api + caminhoToken;
    p.metodo = "POST";
    p.cabecalhos.set ("Content-Type", "application/x-www-form-urlencoded");
    p.cabecalhos.set ("Accept", "application/json");
    p.corpo = formulario ({ { "grant_type", "refresh_token" }, { "refresh_token", atual.renovacao }, { "client_id", client } });
    const auto r = envia (p);
    if (r.ok())
    {
        auto novos = Tokens::deResposta (r.json());
        if (novos.renovacao.isEmpty())
            novos.renovacao = atual.renovacao;   // há servidores que só mandam o de acesso
        if (novos.valido())
        {
            poeTokens (novos);
            return true;
        }
    }
    if (r.estado == 400 || r.estado == 401)
    {
        // invalid_grant: a renovação já não serve. A sessão acabou.
        registo::escreve (juce::String::fromUTF8 ("Tone3000: a sessão acabou (a renovação respondeu ") + juce::String (r.estado) + ")");
        sai();
        return false;
    }
    return true;   // sem rede ou 5xx: ficam os tokens; este pedido falha
}

juce::String Cliente::tokenParaPedir (bool forca)
{
    auto atual = getTokens();
    if (! atual.valido())
        return {};
    if (forca || juce::Time::currentTimeMillis() > atual.expiraMs - renovarAntesMs)
    {
        if (forca)
        {
            const juce::ScopedLock l (trinco);
            if (tokens.acesso == atual.acesso)
                tokens.expiraMs = 0;   // obriga a renovar mesmo que o relógio diga que ainda serve
        }
        if (! renova())
            return {};
        atual = getTokens();
    }
    return atual.acesso;
}

void Cliente::registaAvisos (const Resposta& r, const juce::String& caminho)
{
    const auto avisos = r.cabecalho ("X-Tone3000-Deprecations");
    if (avisos.isNotEmpty())
        registo::escreve ("Tone3000: aviso da API em " + caminho.upToFirstOccurrenceOf ("?", false, false) + ": " + avisos);
}

Resposta Cliente::pede (const juce::String& caminho, Erro& erro)
{
    return pedeCom (caminho, {}, nullptr, erro);
}

Resposta Cliente::pedeCom (const juce::String& caminhoOuUrl, const juce::File& destino,
                           std::function<bool (juce::int64, juce::int64)> progresso, Erro& erro)
{
    erro = {};
    const auto sessaoAcabou = juce::String::fromUTF8 ("A sessão do Tone3000 acabou: entra outra vez.");
    auto token = tokenParaPedir (false);
    if (token.isEmpty())
    {
        erro = { 401, sessaoAcabou };
        return {};
    }
    auto manda = [&] (const juce::String& t)
    {
        Pedido p;
        p.url = caminhoOuUrl.startsWithIgnoreCase ("http") ? caminhoOuUrl : api + caminhoOuUrl;
        p.cabecalhos.set ("Authorization", "Bearer " + t);
        p.cabecalhos.set ("Accept", destino == juce::File() ? "application/json" : "*/*");
        p.destino = destino;
        p.progresso = progresso;
        if (destino != juce::File())
        {
            p.maximo = tamanhoMaximoFicheiro;
            p.tempoMs = 30000;
        }
        return envia (p);
    };
    auto r = manda (token);
    // 401: o token pode ter acabado entre a verificação e o pedido. Renova e repete uma vez.
    if (r.estado == 401)
    {
        token = tokenParaPedir (true);
        if (token.isEmpty())
        {
            erro = { 401, sessaoAcabou };
            return r;
        }
        r = manda (token);
    }
    // 429: com um Retry-After curto espera e repete uma vez; senão diz quanto falta.
    if (r.estado == 429)
    {
        const auto ra = r.cabecalho ("Retry-After").trim();
        const int s = ra.containsOnly ("0123456789") && ra.isNotEmpty() ? ra.getIntValue() : 60;
        if (s <= esperaMaxima)
        {
            juce::Thread::sleep (juce::jmax (200, s * 1000));
            r = manda (getTokens().acesso);
        }
        if (r.estado == 429)
        {
            const auto ra2 = r.cabecalho ("Retry-After").trim();
            erro = { 429, juce::String::fromUTF8 ("Demasiados pedidos ao Tone3000: tenta daqui a {s} s."),
                     ra2.containsOnly ("0123456789") && ra2.isNotEmpty() ? ra2.getIntValue() : 60 };
            registo::escreve ("Tone3000: 429 em " + caminhoOuUrl.upToFirstOccurrenceOf ("?", false, false));
            return r;
        }
    }
    registaAvisos (r, caminhoOuUrl);
    if (r.estado == 0)
        erro = { 0, r.erro };
    else if (r.estado == 401)
        erro = { 401, sessaoAcabou };
    else if (r.estado == 404)
        erro = { 404, juce::String::fromUTF8 ("Este tone já não existe no Tone3000 (ou ficou privado).") };
    else if (! r.ok())
    {
        erro = { r.estado, juce::String::fromUTF8 ("O Tone3000 respondeu com um erro ({n}).") };
        registo::escreve ("Tone3000: " + juce::String (r.estado) + " em " + caminhoOuUrl.upToFirstOccurrenceOf ("?", false, false));
    }
    return r;
}

bool Cliente::utilizador (Utilizador& u, Erro& erro)
{
    const auto r = pede ("/api/v1/user", erro);
    if (erro.existe())
        return false;
    const auto v = r.json();
    u.username = texto (v, "username");
    u.nome = texto (v, "display_name");
    return true;
}

bool Cliente::lista (Lista qual, int pagina, std::vector<Tone>& tones, int& paginas, Erro& erro)
{
    const auto r = pede (caminhoDaLista (qual, pagina), erro);
    if (erro.existe())
        return false;
    const auto v = r.json();
    paginas = juce::jmax (1, numero (v, "total_pages"));
    if (auto* a = v.getProperty ("data", juce::var()).getArray())
        for (const auto& e : *a)
        {
            auto t = Tone::de (e);
            // Só o que o Tonedraw carrega (AIDA-X, Proteus e afins ficam de fora).
            if (t.formato.isEmpty() || t.formato == "nam" || t.formato == "ir")
                tones.push_back (std::move (t));
        }
    return true;
}

bool Cliente::tone (int id, Tone& t, Erro& erro)
{
    const auto r = pede ("/api/v1/tones/" + juce::String (id) + "?architecture=2", erro);
    if (erro.existe())
        return false;
    t = Tone::de (r.json());
    return t.id != 0;
}

bool Cliente::ficheiros (const Tone& t, std::vector<Ficheiro>& lista, Erro& erro)
{
    const juce::String base = "/api/v1/models?tone_id=" + juce::String (t.id) + "&page_size=100";
    juce::StringArray caminhos { base };
    if (! t.eIr())
        caminhos.add (base + "&architecture=2");
    for (const auto& c : caminhos)
    {
        const auto r = pede (c, erro);
        if (erro.existe())
            return false;
        const auto v = r.json();   // a lista vive dentro dele: guardado até ao fim
        if (auto* a = v.getProperty ("data", juce::var()).getArray())
            for (const auto& e : *a)
            {
                auto f = Ficheiro::de (e);
                if (f.id != 0 && f.url.isNotEmpty()
                    && std::none_of (lista.begin(), lista.end(), [&] (const Ficheiro& x) { return x.id == f.id; }))
                    lista.push_back (std::move (f));
            }
    }
    return true;
}

juce::String Cliente::urlDoFicheiro (const juce::String& modelUrl) const
{
    // O model_url é absoluto; se não for deste servidor, vai pelo caminho a este (como o exemplo
    // oficial): o Bearer nunca sai para outro servidor.
    if (modelUrl.startsWithChar ('/'))
        return api + modelUrl;
    if (mesmoServidor (modelUrl, api))
        return modelUrl;
    return api + caminhoDe (modelUrl);
}

bool Cliente::descarrega (const Ficheiro& f, const juce::File& destino, std::function<bool (juce::int64, juce::int64)> progresso, Erro& erro)
{
    const auto r = pedeCom (urlDoFicheiro (f.url), destino, std::move (progresso), erro);
    return ! erro.existe() && r.ok() && destino.existsAsFile();
}

// --- O servidor do retorno ---

ServidorLoopback::ServidorLoopback() : juce::Thread ("Tonedraw Tone3000 loopback") {}

ServidorLoopback::~ServidorLoopback()
{
    para();
}

bool ServidorLoopback::comeca (juce::uint32 limiteMs)
{
    para();
    // Porta 0: o sistema escolhe uma livre. Só em 127.0.0.1: nada da rede lá chega.
    if (! escuta.createListener (0, "127.0.0.1"))
        return false;
    portaUsada = escuta.getBoundPort();
    if (portaUsada.load() <= 0)
    {
        escuta.close();
        portaUsada = 0;
        return false;
    }
    limite = juce::Time::getMillisecondCounter() + limiteMs;
    startThread();
    return true;
}

void ServidorLoopback::para()
{
    signalThreadShouldExit();
    stopThread (4000);
    escuta.close();
    portaUsada = 0;
}

juce::String ServidorLoopback::retorno() const
{
    return portaUsada.load() > 0 ? "http://127.0.0.1:" + juce::String (portaUsada.load()) + "/callback" : juce::String();
}

void ServidorLoopback::run()
{
    while (! threadShouldExit())
    {
        if (juce::Time::getMillisecondCounter() > limite)
        {
            escuta.close();
            if (aoAcabarOTempo != nullptr)
                aoAcabarOTempo();
            return;
        }
        if (escuta.waitUntilReady (true, 200) != 1)
            continue;
        std::unique_ptr<juce::StreamingSocket> ligacao (escuta.waitForNextConnection());
        if (ligacao == nullptr || threadShouldExit())
            continue;
        if (atende (*ligacao))
        {
            escuta.close();   // um só retorno: depois disto a porta fecha
            return;
        }
    }
}

bool ServidorLoopback::atende (juce::StreamingSocket& s)
{
    // Só a primeira linha interessa: GET /callback?... HTTP/1.1
    juce::MemoryOutputStream cabeca;
    char buf[1024];
    while (! cabeca.toString().contains ("\r\n\r\n") && cabeca.getDataSize() < 16 * 1024)
    {
        if (s.waitUntilReady (true, 2000) != 1)
            break;
        const int n = s.read (buf, (int) sizeof (buf), false);
        if (n <= 0)
            break;
        cabeca.write (buf, (size_t) n);
    }
    const auto linha = cabeca.toString().upToFirstOccurrenceOf ("\r\n", false, false);
    const auto alvo = linha.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    const auto caminho = alvo.upToFirstOccurrenceOf ("?", false, false);
    const bool eRetorno = linha.startsWith ("GET ") && caminho == "/callback";
    juce::String resposta;
    if (eRetorno)
    {
        const auto html = "<!doctype html><html><head><meta charset=\"utf-8\"><title>" + titulo + "</title>"
                          "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
                          "<style>body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;"
                          "background:#0b0e13;color:#ece8e0;font:17px/1.5 Segoe UI,Helvetica,Arial,sans-serif}"
                          "main{text-align:center;padding:32px}h1{font-size:24px;margin:0 0 8px;color:#e0a530}p{margin:0;opacity:.8}</style>"
                          "</head><body><main><h1>" + titulo + "</h1><p>" + mensagem + "</p></main></body></html>";
        resposta << "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: " << (int) html.getNumBytesAsUTF8()
                 << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" << html;
    }
    else
        resposta << "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    s.write (resposta.toRawUTF8(), (int) resposta.getNumBytesAsUTF8());
    s.close();
    if (eRetorno && aoReceber != nullptr)
        aoReceber (alvo.fromFirstOccurrenceOf ("?", false, false));
    return eRetorno;
}

// --- O login ---

Login::Login (Cliente& c) : cliente (c) {}

Login::~Login()
{
    *vivo = false;
    servidor.aoReceber = nullptr;
    servidor.aoAcabarOTempo = nullptr;
    servidor.para();
    if (troca != nullptr)
        troca->stopThread (20000);
}

juce::URL Login::comeca (const PedidoAutorizacao& pedido, juce::String& erro, juce::uint32 limiteMs)
{
    cancela();
    pkce = Pkce::gera();
    if (! pkce.valido())
    {
        erro = juce::String::fromUTF8 ("O sistema não deu números aleatórios para entrar com segurança.");
        return {};
    }
    servidor.titulo = T ("Pronto");
    servidor.mensagem = T ("Já podes fechar este separador e voltar ao Tonedraw.");
    auto v = vivo;
    servidor.aoReceber = [this, v] (const juce::String& consulta)
    {
        juce::MessageManager::callAsync ([this, v, consulta] { if (*v) recebe (consulta); });
    };
    servidor.aoAcabarOTempo = [this, v]
    {
        juce::MessageManager::callAsync ([this, v]
        {
            if (*v && ativo)
                acaba ({ Estado::cancelado, 0, juce::String::fromUTF8 ("O tempo para entrar acabou. Tenta outra vez.") });
        });
    };
    if (! servidor.comeca (limiteMs))
    {
        erro = juce::String::fromUTF8 ("Não deu para abrir uma porta neste computador para o browser voltar ao Tonedraw.");
        return {};
    }
    retorno = servidor.retorno();
    url = urlAutorizar (cliente.getOrigem(), cliente.getChave(), retorno, pkce, pedido);
    ativo = true;
    return url;
}

void Login::cancela()
{
    servidor.para();
    if (ativo)
        acaba ({ Estado::cancelado, 0, {} });
}

void Login::recebe (const juce::String& consulta)
{
    if (! ativo)
        return;
    const auto r = Retorno::le (consulta);
    if (r.estado.isEmpty() || r.estado != pkce.estado)
    {
        registo::escreve ("Tone3000: o retorno do browser veio com outro 'state' (recusado)");
        acaba ({ Estado::falhou, 0, juce::String::fromUTF8 ("A resposta do browser não é deste pedido. Tenta outra vez.") });
        return;
    }
    if (r.cancelado && r.codigo.isEmpty())
    {
        acaba ({ Estado::cancelado, 0, {} });
        return;
    }
    if (r.erro.isNotEmpty() || r.codigo.isEmpty())
    {
        registo::escreve ("Tone3000: o login voltou com erro: " + r.erro.substring (0, 80));
        acaba ({ Estado::falhou, 0, juce::String::fromUTF8 ("O Tone3000 não deixou entrar. Tenta outra vez.") });
        return;
    }
    // O verificador só serve uma vez: vai com este pedido. Cancelado com código: entrou mas não
    // escolheu; os tokens guardam-se na mesma.
    const auto verificador = pkce.verificador;
    pkce = {};
    const int toneId = r.cancelado ? 0 : r.toneId.getIntValue();
    const bool cancelado = r.cancelado;
    auto v = vivo;
    if (troca != nullptr)
        troca->stopThread (20000);
    troca = std::make_unique<Tarefa> ([this, v, codigo = r.codigo, verificador, ret = retorno, toneId, cancelado]
    {
        Erro erro;
        const bool ok = cliente.trocaCodigo (codigo, verificador, ret, erro);
        juce::MessageManager::callAsync ([this, v, ok, erro, toneId, cancelado]
        {
            if (! *v)
                return;
            if (ok)
                acaba ({ cancelado ? Estado::cancelado : Estado::ligado, toneId, {} });
            else
                acaba ({ Estado::falhou, 0, textoDoErro (erro) });
        });
    });
    troca->startThread();
}

void Login::acaba (const Fim& fim)
{
    if (! ativo)
        return;
    ativo = false;
    pkce = {};
    servidor.para();
    if (aoAcabar != nullptr)
        aoAcabar (fim);
}

// --- A biblioteca ---

juce::String nomeDePasta (const juce::String& nome, const juce::String& seVazio)
{
    juce::String s;
    for (auto c : nome)
        s << ((c < 32 || juce::String ("/\\:*?\"<>|").containsChar (c)) ? juce::juce_wchar (' ') : c);
    while (s.contains ("  "))
        s = s.replace ("  ", " ");
    s = s.trim().trimCharactersAtStart (". ").trimCharactersAtEnd (". ");
    if (s.length() > 60)
        s = s.substring (0, 60).trimEnd().trimCharactersAtEnd (". ");
    if (s.isEmpty())
        return seVazio;
    // Nomes que o Windows não deixa usar.
    const auto base = s.upToFirstOccurrenceOf (".", false, false).toUpperCase();
    static const juce::StringArray reservados { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
                                                "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
    if (reservados.contains (base))
        s = "_" + s;
    return s;
}

juce::File pastaDoTone (const juce::File& raiz, const Tone& t)
{
    const auto criador = t.criador.username.isNotEmpty() ? t.criador.username : t.criador.mostrado();
    return raiz.getChildFile ("Tone3000").getChildFile (nomeDePasta (criador, "Tone3000"))
               .getChildFile (nomeDePasta (t.titulo, "Tone " + juce::String (t.id)));
}

juce::String nomeDoFicheiro (const Ficheiro& f)
{
    const auto ext = f.extensao();
    auto nome = f.nome;
    if (nome.endsWithIgnoreCase (ext))
        nome = nome.dropLastCharacters (ext.length());
    return nomeDePasta (nome, "Modelo " + juce::String (f.id)) + ext;
}

bool gravaMetadados (const juce::File& pasta, const Tone& t, const std::vector<std::pair<Ficheiro, juce::File>>& feitos)
{
    const auto f = pasta.getChildFile (ficheiroMetadados);
    auto v = f.existsAsFile() ? juce::JSON::parse (f) : juce::var();
    if (! v.isObject())
        v = juce::var (new juce::DynamicObject());
    auto* o = v.getDynamicObject();
    o->setProperty ("tone_id", t.id);
    o->setProperty ("title", t.titulo);
    o->setProperty ("creator", t.criador.mostrado());
    o->setProperty ("username", t.criador.username);
    o->setProperty ("license", t.licenca);
    o->setProperty ("url", t.url);
    o->setProperty ("gear", t.gear);
    o->setProperty ("format", t.formato);
    o->setProperty ("downloaded", juce::Time::getCurrentTime().toISO8601 (true));
    o->setProperty ("source", "tone3000.com");
    juce::Array<juce::var> lista;
    if (auto* a = o->getProperty ("files").getArray())
        lista = *a;
    for (const auto& [fich, disco] : feitos)
    {
        lista.removeIf ([&] (const juce::var& e) { return (int) e.getProperty ("model_id", 0) == fich.id
                                                          || e.getProperty ("file", "").toString() == disco.getFileName(); });
        auto* e = new juce::DynamicObject();
        e->setProperty ("model_id", fich.id);
        e->setProperty ("name", fich.nome);
        e->setProperty ("file", disco.getFileName());
        e->setProperty ("architecture", fich.arquitetura);
        lista.add (juce::var (e));
    }
    o->setProperty ("files", lista);
    return pasta.createDirectory() && f.replaceWithText (juce::JSON::toString (v));
}

Origem origemDe (const juce::File& ficheiro)
{
    Origem o;
    const auto f = ficheiro.getParentDirectory().getChildFile (ficheiroMetadados);
    if (! f.existsAsFile())
        return o;
    const auto v = juce::JSON::parse (f);
    if (auto* a = v.getProperty ("files", juce::var()).getArray())
        for (const auto& e : *a)
            if (e.getProperty ("file", "").toString() == ficheiro.getFileName())
            {
                o.existe = true;
                o.modelId = (int) e.getProperty ("model_id", 0);
            }
    if (! o.existe)
        return o;
    o.toneId = numero (v, "tone_id");
    o.titulo = texto (v, "title");
    o.criador = texto (v, "creator");
    o.licenca = texto (v, "license");
    o.url = texto (v, "url");
    return o;
}
}
