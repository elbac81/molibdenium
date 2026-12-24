#include "PaginaYoutube.h"
#include "Aspeto.h"
#include "Lingua.h"

#if JUCE_WINDOWS && JUCE_WEB_BROWSER
 #include <juce_gui_extra/juce_gui_extra.h>
 #include <windows.h>
#endif

using lingua::T;

namespace youtube
{
#if JUCE_WINDOWS && JUCE_WEB_BROWSER
namespace
{
    juce::WebBrowserComponent::Options opcoes()
    {
        // Os dados do site (a sessão, o consentimento) numa pasta do Tonedraw: num plugin, a de origem é a da DAW e pode não se
        // poder escrever nela. A página fica viva quando se muda para o RIG. Sem ligação do site ao programa (withNativeIntegration):
        // o Tonedraw pergunta-lhe, ele não chama nada do Tonedraw.
        using O = juce::WebBrowserComponent::Options;
        return O().withBackend (O::Backend::webview2)
                  .withKeepPageLoadedWhenBrowserIsHidden()
                  .withWinWebView2Options (O::WinWebView2()
                      .withUserDataFolder (juce::File::getSpecialLocation (juce::File::windowsLocalAppData).getChildFile ("Tonedraw").getChildFile ("YouTube"))
                      .withStatusBarDisabled()
                      .withBackgroundColour (juce::Colour (0xff0f0f0f)));
    }

    // Os browsers não deixam uma página dar som sem alguém lhe ter tocado; o play do misturador é um toque, mas a página não o vê. O WebView2 lê
    // as opções a mais desta variável quando se cria: põe-se só durante a criação (num plugin, o processo é da DAW) e só se ninguém a usa.
    struct DeixaTocar
    {
        static constexpr const wchar_t* nome = L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS";
        const bool minha = GetEnvironmentVariableW (nome, nullptr, 0) == 0;
        DeixaTocar()  { if (minha) SetEnvironmentVariableW (nome, L"--autoplay-policy=no-user-gesture-required"); }
        ~DeixaTocar() { if (minha) SetEnvironmentVariableW (nome, nullptr); }
    };

    class Edge : public Navegador
    {
    public:
        Edge() { addAndMakeVisible (web); }
        void resized() override { web.setBounds (getLocalBounds()); }
        void vai (const juce::String& e) override { web.goToURL (e); }
        void corre (const juce::String& script, std::function<void (const juce::var&)> resposta) override
        {
            web.evaluateJavascript (script, [resposta = std::move (resposta)] (juce::WebBrowserComponent::EvaluationResult r)
            {
                if (resposta != nullptr)
                    resposta (r.getResult() != nullptr ? *r.getResult() : juce::var());
            });
        }

    private:
        struct Web : public juce::WebBrowserComponent
        {
            Web() : juce::WebBrowserComponent (opcoes()) {}
            bool pageAboutToLoad (const juce::String& e) override
            {
                if (ficaCaDentro (e))
                    return true;
                juce::URL (e).launchInDefaultBrowser();
                return false;
            }
            void newWindowAttemptingToLoad (const juce::String& e) override
            {
                if (ficaCaDentro (e))
                    goToURL (e);
                else
                    juce::URL (e).launchInDefaultBrowser();
            }
        };
        Web web;
    };
}
#endif

Fabrica& fabrica()
{
#if JUCE_WINDOWS && JUCE_WEB_BROWSER
    static Fabrica f = []() -> std::unique_ptr<Navegador>
    {
        // Sem o WebView2 (o Windows 10 sem atualizações), o JUCE usava o Internet Explorer: antes nada.
        if (! juce::WebBrowserComponent::areOptionsSupported (opcoes()))
            return nullptr;
        const DeixaTocar deixa;
        return std::make_unique<Edge>();
    };
#else
    static Fabrica f;
#endif
    return f;
}

bool disponivel() { return fabrica() != nullptr; }

juce::String enderecoInicial() { return "https://www.youtube.com/results?search_query=guitar+backing+track"; }

bool ficaCaDentro (const juce::String& endereco)
{
    if (endereco.startsWithIgnoreCase ("about:"))
        return true;
    if (! endereco.startsWithIgnoreCase ("https://") && ! endereco.startsWithIgnoreCase ("http://"))
        return false;
    const auto casa = endereco.fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf ("/", false, false)
                              .upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false)
                              .fromLastOccurrenceOf ("@", false, false).upToFirstOccurrenceOf (":", false, false).toLowerCase();
    if (casa == "youtu.be")
        return true;
    for (const auto* dono : { "youtube.com", "youtube-nocookie.com" })
        if (casa == dono || casa.endsWith (juce::String (".") + dono))
            return true;
    // A conta: accounts.google.com e as versões de cada país (accounts.google.pt...).
    if (casa.startsWith ("accounts.google."))
    {
        const auto pais = casa.fromFirstOccurrenceOf ("accounts.google.", false, false);
        const auto fim = pais.startsWith ("com.") ? pais.substring (4) : pais.startsWith ("co.") ? pais.substring (3) : pais;
        return pais == "com" || (fim.length() == 2 && fim.containsOnly ("abcdefghijklmnopqrstuvwxyz"));
    }
    return casa == "consent.google.com" || casa == "myaccount.google.com";
}

// O leitor da página: o «movie_player» do YouTube (tem as funções dele) e o vídeo lá dentro. As pré-visualizações da lista também são
// vídeos: só contam os de uma página de ver.
static const char* const acharLeitor = R"(var p=document.getElementById('movie_player'),v=p&&p.querySelector('video');)"
                                       R"(if(!v&&/^\/(watch|shorts|live|embed)/.test(location.pathname)){v=document.querySelector('video');}var api=p&&p.setVolume&&p.getVolume;)";

// (v1.09) O que fica na página entre perguntas: a tecla F2 e o bocado a repetir (a e b, em segundos), que é só daquele vídeo. Quem salta
// para trás é a própria página, a cada «timeupdate» do vídeo e com um temporizador para os últimos décimos: assim é certo com o separador
// escondido, e não espera pela próxima pergunta do Tonedraw.
static const char* const guardaNaPagina = R"(var t=window.__tonedraw,novo=false;if(!t){t=window.__tonedraw={v:0,a:null,b:null,id:'',video:null,espera:0};novo=true;)"
    R"(window.addEventListener('keydown',function(e){if(e.key==='F2'){t.v=1;e.preventDefault();}},true);)"
    R"(t.ident=function(){return location.pathname+'|'+(new URLSearchParams(location.search).get('v')||'');};)"
    R"(t.anuncio=function(){var l=document.getElementById('movie_player');return !!(l&&l.classList.contains('ad-showing'));};)"
    R"(t.anel=function(){var w=t.video;if(!w||t.b===null||w.paused||t.id!==t.ident()||t.anuncio()){return;}var falta=t.b-w.currentTime;)"
    R"(if(falta<=0.02){w.currentTime=t.a;}else if(falta<0.6&&!t.espera){t.espera=setTimeout(function(){t.espera=0;t.anel();},Math.max(5,falta*1000/(w.playbackRate||1)-10));}};})"
    R"(if(t.id!==t.ident()){t.id=t.ident();t.a=t.b=null;}if(v&&t.video!==v){t.video=v;v.addEventListener('timeupdate',t.anel);})";

juce::String scriptLer()
{
    return juce::String ("(function(){") + acharLeitor + guardaNaPagina
         + R"(var volta=t.v;t.v=0;)"
           R"(if(!v||!/^\/(watch|shorts|live|embed)/.test(location.pathname)&&v.paused){return {ha:false,novo:novo,volta:volta,url:location.href};})"
           R"(t.anel();var d=p&&p.getVideoData?p.getVideoData():null,m=api&&p.isMuted?p.isMuted():v.muted;)"
           R"(return {ha:true,novo:novo,volta:volta,toca:!v.paused&&!v.ended,vol:m?0:(api?p.getVolume():Math.round(v.volume*100)),pos:v.currentTime,)"
           R"(dura:isFinite(v.duration)?v.duration:0,rep:t.b!==null?2:t.a!==null?1:0,a:t.a||0,b:t.b||0,vel:Math.round(v.playbackRate*100),anuncio:t.anuncio(),)"
           R"(titulo:(d&&d.title)||document.title.replace(/ - YouTube$/,''),url:location.href};})())";
}

juce::String scriptRepete()
{
    return juce::String ("(function(){/*repete*/") + acharLeitor + guardaNaPagina
         + R"(if(!v||t.anuncio()){return false;}var s=v.currentTime,fim=isFinite(v.duration)?v.duration-0.15:s;)"
           R"(if(t.a===null){t.a=s;}else if(t.b===null){if(s>t.a+0.3){t.b=Math.min(s,fim);v.currentTime=t.a;}else{t.a=s;}}else{t.a=t.b=null;}return true;})())";
}

juce::String scriptVelocidade (float percentagem)
{
    const auto n = juce::String (juce::roundToInt (juce::jlimit (25.0f, 200.0f, percentagem)));
    return juce::String ("(function(){/*velocidade*/") + acharLeitor
         + "if(!v||p&&p.classList.contains('ad-showing')){return false;}var n=" + n
         + ";if(p&&p.setPlaybackRate){p.setPlaybackRate(n/100);}v.playbackRate=n/100;return true;})()";
}

juce::String scriptVolume (float volume)
{
    const auto n = juce::String (juce::roundToInt (juce::jlimit (0.0f, 100.0f, volume)));
    return juce::String ("(function(){") + acharLeitor + "if(!v){return false;}var n=" + n
         + R"(;if(api){if(n>0&&p.unMute&&p.isMuted&&p.isMuted()){p.unMute();}p.setVolume(n);}else{v.volume=n/100;v.muted=n===0;}return true;})())";
}

juce::String scriptToca (bool toca)
{
    return juce::String ("(function(){") + acharLeitor + "if(!v){return false;}"
         + (toca ? "if(p&&p.playVideo){p.playVideo();}else{v.play();}" : "if(p&&p.pauseVideo){p.pauseVideo();}if(!v.paused){v.pause();}")
         + "return true;})()";
}

// --- A página ---

Pagina::Pagina()
{
    descarregar.onClick = [] { juce::URL ("https://go.microsoft.com/fwlink/p/?LinkId=2124703").launchInDefaultBrowser(); };
    addChildComponent (descarregar);
}

Pagina::~Pagina() { stopTimer(); }

void Pagina::abre (const juce::String& ultimoEndereco)
{
    if (navegador != nullptr)
        return;
    navegador = fabrica() != nullptr ? fabrica()() : nullptr;
    semMotor = navegador == nullptr;
    descarregar.setButtonText (T ("Descarregar o WebView2 da Microsoft"));
    descarregar.setVisible (semMotor);
    if (navegador != nullptr)
    {
        addAndMakeVisible (*navegador);
        navegador->setVisible (! tapada);
        resized();
        // A última track volta parada: sem isto começava a tocar ao abrir o separador (a página toca sozinha).
        const bool volta = ultimoEndereco.isNotEmpty() && ficaCaDentro (ultimoEndereco);
        aParar = volta;
        navegador->vai (volta ? ultimoEndereco : enderecoInicial());
        startTimer (volta ? 60 : 250);
    }
    resized();
    repaint();
}

void Pagina::setTapada (bool sim)
{
    if (sim == tapada)
        return;
    tapada = sim;
    if (navegador != nullptr)
        navegador->setVisible (! tapada);
}

void Pagina::setVolume (float v)
{
    v = juce::jlimit (0.0f, 100.0f, v);
    if (juce::roundToInt (v) == juce::roundToInt (volume) && certo)
        return;
    volume = v;
    pedidoEm = juce::Time::getMillisecondCounter();
    if (navegador != nullptr && estado.ha)
        navegador->corre (scriptVolume (volume), nullptr);
}

void Pagina::setToca (bool sim)
{
    if (std::exchange (aParar, false))
        startTimer (250);   // já se mandou tocar (ou parar): fica como se pediu
    if (navegador != nullptr && estado.ha)
        navegador->corre (scriptToca (sim), nullptr);
}

void Pagina::repete()
{
    if (navegador != nullptr && estado.ha)
    {
        navegador->corre (scriptRepete(), nullptr);
        le();   // para se ver logo
    }
}

void Pagina::setVelocidade (float v)
{
    velocidade = juce::jlimit (25.0f, 200.0f, v);
    velocidadeEm = juce::Time::getMillisecondCounter();
    if (navegador != nullptr && estado.ha)
        navegador->corre (scriptVelocidade (velocidade), nullptr);
}

void Pagina::le()
{
    if (navegador == nullptr)
        return;
    const auto agora = juce::Time::getMillisecondCounter();
    if (espera && agora - perguntaEm < 3000)
        return;   // a página ainda não respondeu (a carregar)
    espera = true;
    perguntaEm = agora;
    navegador->corre (scriptLer(), [eu = juce::Component::SafePointer<Pagina> (this)] (const juce::var& v)
    {
        if (eu != nullptr)
            eu->recebe (v);
    });
}

void Pagina::recebe (const juce::var& v)
{
    espera = false;
    if (! v.isObject())
        return;
    Estado novo;
    novo.ha = (bool) v["ha"];
    novo.toca = novo.ha && (bool) v["toca"];
    novo.volume = novo.ha ? (float) (double) v["vol"] : 0.0f;
    novo.titulo = novo.ha ? v["titulo"].toString() : juce::String();
    novo.endereco = v["url"].toString();
    if (novo.ha)
    {
        novo.repete = (int) v["rep"];
        novo.a = (double) v["a"];
        novo.b = (double) v["b"];
        novo.pos = (double) v["pos"];
        novo.dura = (double) v["dura"];
        novo.velocidade = (float) (double) v["vel"];
        novo.anuncio = (bool) v["anuncio"];
    }
    if ((bool) v["novo"] || ! novo.ha)
        certo = velocidadeCerta = false;   // outra página: o leitor começa com o volume e a velocidade dele
    const bool mudou = novo.ha != estado.ha || novo.toca != estado.toca || novo.titulo != estado.titulo || novo.endereco != estado.endereco;
    estado = novo;
    if (estado.ha)
    {
        if (std::abs (estado.volume - (float) juce::roundToInt (volume)) <= 1.0f)
            certo = true;
        else if (certo && juce::Time::getMillisecondCounter() - pedidoEm > 1000)
        {
            // Alguém mexeu no volume do próprio leitor: o misturador vai atrás.
            volume = estado.volume;
            if (onVolumeDaPagina != nullptr)
                onVolumeDaPagina (volume);
        }
        else
            navegador->corre (scriptVolume (volume), nullptr);
    }
    if (estado.anuncio)
        velocidadeEm = juce::Time::getMillisecondCounter();   // o que se pediu durante um anúncio faz-se logo a seguir a ele
    else if (estado.ha && estado.velocidade > 0.0f)
    {
        // A velocidade, como o volume: a nossa numa página nova; mudada no leitor, o misturador vai atrás.
        if (std::abs (estado.velocidade - velocidade) < 1.0f)
            velocidadeCerta = true;
        else if (velocidadeCerta && juce::Time::getMillisecondCounter() - velocidadeEm > 1000)
        {
            velocidade = estado.velocidade;
            if (onVelocidadeDaPagina != nullptr)
                onVelocidadeDaPagina (velocidade);
        }
        else
            navegador->corre (scriptVelocidade (velocidade), nullptr);
    }
    if (aParar && (estado.toca || (estado.endereco.isNotEmpty() && estado.ha && ++vezesParada > 50)))
    {
        aParar = false;
        startTimer (250);
        if (estado.toca)
        {
            navegador->corre (scriptToca (false), nullptr);
            estado.toca = false;
        }
    }
    if (mudou && onEstado != nullptr)
        onEstado();
    if ((int) v["volta"] != 0 && onVoltar != nullptr)
        onVoltar();
}

void Pagina::resized()
{
    if (navegador != nullptr)
        navegador->setBounds (getLocalBounds().reduced (1));
    descarregar.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (360, getWidth() - 20), 40).translated (0, 50));
}

void Pagina::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0f0f0f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (18.0f)));
    if (semMotor)
        g.drawFittedText (T ("Falta o WebView2 da Microsoft, que o Tonedraw usa para mostrar o YouTube. Instala-o e volta a abrir o Tonedraw."),
                          getLocalBounds().withSizeKeepingCentre (juce::jmin (620, getWidth() - 40), 60).translated (0, -20), juce::Justification::centred, 2);
}
}
