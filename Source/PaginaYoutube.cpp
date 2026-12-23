#include "PaginaYoutube.h"
#include "Aspeto.h"
#include "Lingua.h"

#if JUCE_WINDOWS && JUCE_WEB_BROWSER
 #include <juce_gui_extra/juce_gui_extra.h>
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

juce::String scriptLer()
{
    return juce::String ("(function(){") + acharLeitor
         + R"(var t=window.__tonedraw,novo=false;if(!t){t=window.__tonedraw={v:0};novo=true;)"
           R"(window.addEventListener('keydown',function(e){if(e.key==='F2'){t.v=1;e.preventDefault();}},true);}var volta=t.v;t.v=0;)"
           R"(if(!v||!/^\/(watch|shorts|live|embed)/.test(location.pathname)&&v.paused){return {ha:false,novo:novo,volta:volta,url:location.href};})"
           R"(var d=p&&p.getVideoData?p.getVideoData():null,m=api&&p.isMuted?p.isMuted():v.muted;)"
           R"(return {ha:true,novo:novo,volta:volta,toca:!v.paused&&!v.ended,vol:m?0:(api?p.getVolume():Math.round(v.volume*100)),pos:v.currentTime,)"
           R"(titulo:(d&&d.title)||document.title.replace(/ - YouTube$/,''),url:location.href};})())";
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
        navegador->vai (ultimoEndereco.isNotEmpty() && ficaCaDentro (ultimoEndereco) ? ultimoEndereco : enderecoInicial());
        startTimer (250);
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
    if (navegador != nullptr && estado.ha)
        navegador->corre (scriptToca (sim), nullptr);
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
    if ((bool) v["novo"] || ! novo.ha)
        certo = false;   // outra página: o leitor começa com o volume dele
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
