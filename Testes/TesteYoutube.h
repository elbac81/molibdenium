#pragma once

// O separador YOUTUBE e o misturador da track (v1.08; Source/PaginaYoutube.h), com um navegador a fingir. Os scripts correm num browser a
// sério em Testes/youtube.js, e a página verdadeira no Windows com «BactoneTeste --youtube».

namespace testeYoutube
{
    // Faz de página: percebe os scripts pelo que têm dentro e responde como o leitor do YouTube.
    struct Falso : public youtube::Navegador
    {
        juce::StringArray idas;
        bool ha = false, toca = false, novo = true;
        int vol = 100, volta = 0, rep = 0, vel = 100;
        double pos = 40.0, a = 0.0, b = 0.0;
        bool anuncio = false;
        juce::String titulo = "Slow Blues Backing Track in A", url = "https://www.youtube.com/watch?v=abc";
        void vai (const juce::String& e) override { idas.add (e); }
        void corre (const juce::String& s, std::function<void (const juce::var&)> r) override
        {
            if (s.contains ("/*repete*/") && ha && ! anuncio)
            {
                rep = (rep + 1) % 3;
                (rep == 1 ? a : b) = pos;
            }
            else if (s.contains ("/*velocidade*/") && ha && ! anuncio)
                vel = s.fromFirstOccurrenceOf ("var n=", false, false).getIntValue();
            else if (s.contains ("p.setVolume(n)") && ha)
                vol = s.fromFirstOccurrenceOf ("var n=", false, false).getIntValue();
            else if (s.contains ("playVideo()") && ha)
                toca = true;
            else if (s.contains ("pauseVideo()") && ha)
                toca = false;
            if (r == nullptr || ! s.contains ("__tonedraw"))
                return;
            auto* o = new juce::DynamicObject();
            o->setProperty ("ha", ha);
            o->setProperty ("novo", std::exchange (novo, false));
            o->setProperty ("volta", std::exchange (volta, 0));
            o->setProperty ("toca", toca);
            o->setProperty ("vol", vol);
            o->setProperty ("rep", rep);
            o->setProperty ("a", a);
            o->setProperty ("b", b);
            o->setProperty ("pos", pos);
            o->setProperty ("dura", 240.0);
            o->setProperty ("vel", vel);
            o->setProperty ("anuncio", anuncio);
            o->setProperty ("titulo", titulo);
            o->setProperty ("url", ha ? url : juce::String ("https://www.youtube.com/"));
            r (juce::var (o));
        }
        void paint (juce::Graphics& g) override
        {
            // (Para as capturas) Um vídeo e uma lista, inventados.
            g.fillAll (juce::Colour (0xff0f0f0f));
            auto a = getLocalBounds().reduced (20);
            g.setColour (juce::Colours::white);
            g.setFont (juce::Font (juce::FontOptions (20.0f)));
            g.drawText ("YouTube", a.removeFromTop (40), juce::Justification::centredLeft);
            auto lista = a.removeFromRight (a.getWidth() / 3);
            a.removeFromRight (20);
            g.setColour (juce::Colour (0xff3b4a6b));
            g.fillRoundedRectangle (a.removeFromTop (juce::jmin (a.getHeight() - 60, a.getWidth() * 9 / 16)).toFloat(), 12.0f);
            g.setColour (juce::Colours::white);
            g.drawText (titulo, a.removeFromTop (44), juce::Justification::centredLeft);
            for (int i = 0; i < 5; ++i)
            {
                auto l = lista.removeFromTop (90).withTrimmedBottom (10);
                g.setColour (juce::Colour::fromHSV (0.13f * (float) i, 0.4f, 0.45f, 1.0f));
                g.fillRoundedRectangle (l.removeFromLeft (142).toFloat(), 8.0f);
            }
        }
    };

    inline Falso* deUm (stage::StageView& s) { return dynamic_cast<Falso*> (s.getPaginaYoutube().getNavegador()); }

    inline void testes()
    {
        std::printf ("\n--- v1.08: o separador YOUTUBE e o misturador da track ---\n");
        const auto antes = youtube::fabrica();

        // Os endereços: o YouTube e a conta da Google cá dentro; o resto, incluindo os que se fazem passar por eles, no browser.
        {
            bool certo = true;
            for (const auto* e : { "https://www.youtube.com/watch?v=x", "https://youtu.be/x", "https://m.youtube.com", "https://consent.youtube.com/m?continue=x",
                                   "https://accounts.google.com/signin", "https://accounts.google.pt/x", "https://accounts.google.co.uk", "about:blank" })
                certo = certo && youtube::ficaCaDentro (e);
            for (const auto* e : { "https://youtube.com.mau.net/", "https://mauyoutube.com/", "https://accounts.google.mau.com/", "https://www.youtube.com@mau.net/",
                                   "https://exemplo.pt/?u=youtube.com", "file:///C:/x.html", "javascript:alert(1)", "https://accounts.google.com.mau.net" })
                certo = certo && ! youtube::ficaCaDentro (e);
            verifica (certo, "youtube: só o YouTube e a conta da Google se abrem dentro do Tonedraw");
        }

        // Sem com que mostrar a página (Mac e Linux): tudo como antes.
        youtube::fabrica() = nullptr;
        {
            BactoneProcessor p;
            const auto editor = abreEditor (p);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            stage->mostraYoutube (true);
            // (v1.14) O misturador e o separador BACKING TRACKS há sempre: as faixas não precisam do navegador.
            verifica (! stage->getAbaYoutube().isVisible() && ! stage->estaNoYoutube() && stage->getFaixaTrack().isVisible() && stage->getAbaFaixas().isVisible()
                          && stage->getAbaRig().isVisible() && ! stage->getAbaRig().getBounds().intersects (stage->getAbaFaixas().getBounds()),
                      "youtube: onde não há navegador o separador YOUTUBE não aparece; o BACKING TRACKS e o misturador sim");
        }

        youtube::fabrica() = [] { return std::make_unique<Falso>(); };
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, 48000.0, 128);
            p.prepareToPlay (48000.0, 128);
            const auto editor = abreEditor (p);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            auto& pag = stage->getPaginaYoutube();
            auto& faixa = stage->getFaixaTrack();
            auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
            auto refresca = [&] { stage->refresh ({}, {}, {}, {}); };

            // Nada sobreposto, do mais pequeno ao maior.
            juce::String mal;
            for (const auto& [w, h] : std::vector<std::pair<int, int>> { { 1000, 660 }, { 1200, 760 }, { 1400, 820 }, { 1600, 940 }, { 1920, 1080 } })
            {
                editor->setSize (w, h);
                const auto f = faixa.getBounds();
                bool bem = stage->getAbaYoutube().isVisible() && faixa.isVisible() && stage->getLocalBounds().contains (f)
                           && ! f.intersects (stage->getRodapeLooper().getBounds()) && ! f.intersects (stage->getCpuArea()) && stage->getCpuArea().getWidth() >= 60
                           && ! stage->getAbasArea().intersects (stage->getTunerTile().getBounds())
                           && ! stage->getAbaYoutube().getBounds().intersects (stage->getAbaBiblioteca().getBounds())
                           && ! stage->getAbaBiblioteca().getBounds().intersects (stage->getAbaRig().getBounds())
                           && faixa.areaFader (0).getWidth() > 30.0f && faixa.areaFader (1).getWidth() > 30.0f && ! faixa.areaFader (0).intersects (faixa.areaFader (1))
                           && faixa.areaRepete().getWidth() > 20.0f && ! faixa.areaRepete().intersects (faixa.areaVelocidade()) && ! faixa.areaRepete().intersects (faixa.areaNome())
                           && faixa.areaVelocidade().getRight() < faixa.areaFader (0).getX();
                if (! bem)
                    mal << w << "x" << h << " ";
            }
            if (mal.isNotEmpty())
                std::printf ("      mal arrumado a %s\n", mal.toRawUTF8());
            verifica (mal.isEmpty(), "youtube: o separador e o misturador cabem, sem nada por cima de nada");
            editor->setSize (1400, 820);

            // Só se cria ao abrir; ao voltar ao RIG fica viva, escondida.
            const bool nada = ! pag.criada();
            stage->getAbaYoutube().onClick();
            auto* falso = deUm (*stage);
            verifica (falso != nullptr, "youtube: o separador abre a página");
            if (falso == nullptr)
            {
                youtube::fabrica() = antes;
                return;
            }
            const bool aberta = stage->estaNoYoutube() && pag.isVisible() && stage->getAbaYoutube().escolhida && ! stage->getAbaRig().escolhida
                                && falso->idas == juce::StringArray (youtube::enderecoInicial());
            falso->ha = falso->toca = true;
            pag.le();
            stage->getAbaRig().onClick();
            const bool noRig = ! stage->estaNoYoutube() && ! pag.isVisible() && deUm (*stage) == falso && falso->toca && pag.getEstado().toca;
            stage->handleKey (juce::KeyPress (juce::KeyPress::F2Key));
            const bool f2 = stage->estaNoYoutube() && falso->idas.size() == 1;   // (não recarrega)
            falso->volta = 1;
            pag.le();
            verifica (nada && aberta && noRig && f2 && ! stage->estaNoYoutube(), "youtube: alterna com o RIG (o separador e a tecla F2) sem parar nem recarregar a página");
            stage->mostraBiblioteca (true);
            const bool bib = stage->estaNaBiblioteca() && ! stage->estaNoYoutube() && stage->getAbaBiblioteca().escolhida;
            stage->mostraYoutube (true);
            verifica (bib && ! stage->estaNaBiblioteca(), "youtube: um separador de cada vez");

            // O volume da track: o misturador manda na página; mexido na página, o misturador vai atrás.
            pag.le();
            const bool nosso = falso->vol == juce::roundToInt (valor ("track_vol"));
            liga (p, "track_vol", 30.0f);
            refresca();
            const bool mandou = falso->vol == 30;
            pag.le();
            juce::Thread::sleep (1050);
            falso->vol = 77;
            pag.le();
            verifica (nosso && mandou && std::abs (valor ("track_vol") - 77.0f) < 0.5f, "youtube: o volume da track e o do leitor são o mesmo, mexa-se onde se mexer");
            falso->novo = true;
            falso->vol = 100;   // outra página, com o volume dela
            pag.le();
            pag.le();
            verifica (falso->vol == 77 && std::abs (valor ("track_vol") - 77.0f) < 0.5f, "youtube: uma página nova fica com o volume do misturador");

            // O play: no misturador, no MIDI (o parâmetro) e na página.
            faixa.onPlay();
            const bool parou = ! falso->toca && valor ("track_toca") < 0.5f;
            pag.le();
            liga (p, "track_toca", 1.0f);
            refresca();
            const bool midi = falso->toca;
            pag.le();
            falso->toca = false;
            pag.le();
            refresca();
            verifica (parou && midi && ! falso->toca && valor ("track_toca") < 0.5f, "youtube: o play e a pausa no misturador, por MIDI e na página");

            // (v1.09) O A–B: um botão, três toques (o princípio, o fim, tirar), no misturador e por MIDI; e a velocidade.
            {
                auto onde = [&] (juce::Rectangle<float> r)
                {
                    const auto agora = juce::Time::getCurrentTime();
                    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), r.getCentre(), juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                              &faixa, &faixa, agora, r.getCentre(), agora, 1, false);
                    faixa.mouseDown (e);
                    faixa.mouseUp (e);
                    pag.le();
                };
                onde (faixa.areaRepete());
                const bool um = falso->rep == 1 && pag.getEstado().repete == 1 && std::abs (pag.getEstado().a - 40.0) < 0.01;
                falso->pos = 55.0;
                liga (p, "track_repete", valor ("track_repete") > 0.5f ? 0.0f : 1.0f);
                refresca();
                refresca();
                pag.le();
                const bool dois = falso->rep == 2 && std::abs (pag.getEstado().b - 55.0) < 0.01;
                liga (p, "track_repete", valor ("track_repete") > 0.5f ? 0.0f : 1.0f);
                refresca();
                verifica (um && dois && falso->rep == 0, "youtube: o A–B marca o princípio, o fim e tira, com um botão só (e por MIDI)");

                onde (faixa.areaVelocidade());
                const bool v75 = falso->vel == 75 && std::abs (valor ("track_vel") - 1.0f) < 0.1f;
                liga (p, "track_vel", 2.0f);
                refresca();
                const bool v50 = falso->vel == 50;
                pag.le();
                falso->novo = true;   // outra página: vem à velocidade normal, e fica com a nossa
                falso->vel = 100;
                pag.le();
                const bool outra = falso->vel == 50;
                pag.le();
                juce::Thread::sleep (1050);
                falso->vel = 125;     // mexida no leitor
                pag.le();
                refresca();
                const bool dela = falso->vel == 125 && std::abs (pag.getVelocidade() - 125.0f) < 0.5f;
                falso->anuncio = true;
                onde (faixa.areaVelocidade());
                const bool anuncio = falso->vel == 125;   // num anúncio não se mexe; depois dele, sim
                falso->anuncio = false;
                pag.le();
                verifica (v75 && v50 && outra && dela && anuncio && falso->vel == 100 && valor ("track_vel") < 0.5f,
                          "youtube: a velocidade da track no misturador, por MIDI e no leitor, sem tocar nos anúncios");
            }

            // O Guitar é o Output.
            liga (p, "saida", -6.0f);
            refresca();
            const auto fader = faixa.areaFader (0);
            const auto agora = juce::Time::getCurrentTime();
            auto toque = [&] (juce::Point<float> onde)
            {
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), onde, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &faixa, &faixa, agora, onde, agora, 1, false);
            };
            faixa.mouseDown (toque ({ fader.getRight() - 1.0f, fader.getCentreY() }));
            const float cima = valor ("saida");
            faixa.mouseDrag (toque ({ fader.getX() + 1.0f, fader.getCentreY() }));
            const float baixo = valor ("saida");
            faixa.mouseUp (toque ({ fader.getX() + 1.0f, fader.getCentreY() }));
            faixa.mouseDoubleClick (toque (fader.getCentre()));
            verifica (cima > 11.5f && baixo < -39.5f && std::abs (valor ("saida")) < 0.05f, "youtube: o Guitar do misturador é o próprio Output (e o duplo clique põe-no a 0 dB)");

            // Os patches não mexem na track.
            p.presets.save ("Track");
            liga (p, "track_vol", 12.0f);
            const bool carregou = p.presets.load ("Track");
            verifica (carregou && std::abs (valor ("track_vol") - 12.0f) < 0.5f && ! p.isPresetModified(), "youtube: chamar um som não mexe no volume da track, e ela não o marca como alterado");

            // Uma janela do Tonedraw por cima: o navegador (uma janela do Windows) sai da frente.
            refresca();
            const bool aVista = falso->isVisible();
            stage->openPanel ("PRESETS");
            refresca();
            const bool tapado = stage->isPanelOpen() && ! falso->isVisible();
            stage->closePanel();
            refresca();
            verifica (aVista && tapado && falso->isVisible(), "youtube: com uma janela do Tonedraw aberta, a página sai da frente e depois volta");

            // A última track volta ao abrir, parada, e o play do misturador põe-na a tocar.
            {
                youtube::Pagina outra;
                outra.abre ("https://www.youtube.com/watch?v=abc");
                auto* f = dynamic_cast<Falso*> (outra.getNavegador());
                f->ha = f->toca = true;
                outra.le();
                const bool parada = f->idas == juce::StringArray ("https://www.youtube.com/watch?v=abc") && ! f->toca && ! outra.getEstado().toca;
                outra.setToca (true);
                outra.le();
                outra.le();
                verifica (parada && f->toca && outra.getEstado().toca, "youtube: a última track volta parada, e toca quando se carrega no play");
            }

            // O Live mode só tem o RIG; o misturador fica, com os volumes presos.
            stage->setConcertMode (true);
            refresca();
            const bool live = ! stage->estaNoYoutube() && ! stage->getAbaYoutube().isVisible() && faixa.isVisible() && faixa.locked;
            stage->setConcertMode (false);
            refresca();
            verifica (live && ! faixa.locked && stage->getAbaYoutube().isVisible(), "youtube: no Live mode fica só o misturador, e a música continua");
        }
        youtube::fabrica() = antes;
    }

    // BactoneTeste --youtube [endereço] [captura]: a página verdadeira, no Windows. Diz de segundo a segundo o que o leitor faz; esconde-a
    // a meio para confirmar que continua a tocar, muda o volume e carrega na pausa. «--youtube som»: o mesmo com uma página nossa. Não conta como teste (depende do YouTube).
    inline int aSerio (const juce::String& endereco)
    {
        if (! youtube::disponivel())
        {
            std::printf ("Sem navegador neste sistema.\n");
            return 1;
        }
        struct Janela : public juce::DocumentWindow
        {
            Janela() : juce::DocumentWindow ("Tonedraw YouTube", juce::Colours::black, 0) { setUsingNativeTitleBar (true); }
        } janela;
        youtube::Pagina pag;
        juce::Component dentro;
        dentro.setSize (1200, 700);
        dentro.addAndMakeVisible (pag);
        pag.setBounds (dentro.getLocalBounds());
        janela.setContentNonOwned (&dentro, true);
        janela.centreWithSize (1200, 700);
        janela.setVisible (true);
        pag.setVolume (35.0f);
        const bool som = endereco == "som";   // em vez do YouTube, uma página nossa com um som, para ver o play, a pausa e a página escondida
        pag.abre (endereco.isNotEmpty() && ! som ? endereco : som ? juce::String ("about:blank") : youtube::enderecoInicial());
        std::printf ("Navegador: %s\n", pag.getNavegador() != nullptr ? "criado" : "NÃO HÁ (falta o WebView2)");
        struct Passo : public juce::Timer
        {
            youtube::Pagina& pag;
            const bool som;
            int s = 0;
            Passo (youtube::Pagina& x, bool y) : pag (x), som (y) {}
            void timerCallback() override
            {
                ++s;
                if (s == 4 && som)
                    pag.getNavegador()->corre ("(function(){var n=8000*60,b=new Uint8Array(44+n),d=new DataView(b.buffer),t=function(o,x){for(var i=0;i<x.length;i++)b[o+i]=x.charCodeAt(i);};"
                                               "t(0,'RIFF');d.setUint32(4,36+n,true);t(8,'WAVEfmt ');d.setUint32(16,16,true);d.setUint16(20,1,true);d.setUint16(22,1,true);d.setUint32(24,8000,true);"
                                               "d.setUint32(28,8000,true);d.setUint16(32,1,true);d.setUint16(34,8,true);t(36,'data');d.setUint32(40,n,true);for(var i=0;i<n;i++)b[44+i]=128+20*Math.sin(i*0.3);"
                                               "document.body.innerHTML='<div id=movie_player><video controls></video></div>';var p=document.getElementById('movie_player'),v=p.firstChild;v.src=URL.createObjectURL(new Blob([b],{type:'audio/wav'}));"
                                               "p.playVideo=function(){v.play().then(function(){document.title='a tocar';},function(e){document.title='recusado: '+e.name;});};p.pauseVideo=function(){v.pause();};})()", nullptr);
                if (s == 8 && som) { pag.setToca (true); /* já não é a «última track», que se pára ao abrir */ pag.getNavegador()->corre (youtube::scriptToca (true), nullptr); std::printf ("-- play\n"); }
                if (s == 10) { pag.setToca (true); std::printf ("-- play\n"); }
                if (s == 13) { pag.repete(); std::printf ("-- A\n"); }
                if (s == 16) { pag.repete(); std::printf ("-- B: daqui em diante repete\n"); }
                if (s == 23) { pag.setVelocidade (50.0f); std::printf ("-- a 50 %%, escondida\n"); }
                if (s == 29) { pag.repete(); std::printf ("-- sem repetir\n"); }
                if (s == 18) { pag.setVisible (false); std::printf ("-- escondida (como no RIG)\n"); }
                if (s == 26) { pag.setVolume (70.0f); std::printf ("-- volume a 70, escondida\n"); }
                if (s == 30) { pag.setVisible (true); std::printf ("-- à vista\n"); }
                if (s == 34) { pag.setToca (false); std::printf ("-- pausa\n"); }
                const auto& e = pag.getEstado();
                if (auto* n = pag.getNavegador())
                    n->corre ("(function(){var v=document.querySelector('video');return {t:v?v.currentTime:-1,mp:!!document.getElementById('movie_player'),d:document.title,h:document.hidden,"
                              "x:document.body?document.body.innerText.slice(0,160).replace(/\\s+/g,' '):''};})()",
                              [k = s] (const juce::var& v) { std::printf ("   %2d s: tempo do vídeo %.1f, leitor %d, escondida %d, «%s» | %s\n", k, (double) v["t"], (int) (bool) v["mp"], (int) (bool) v["h"],
                                                                                    v["d"].toString().toRawUTF8(), k % 10 == 9 ? v["x"].toString().toRawUTF8() : ""); });
                std::printf ("%2d s: vídeo %d, a tocar %d, repete %d (%.1f a %.1f), a %.0f %%, volume %.0f, «%s» %s\n", s, (int) e.ha, (int) e.toca, e.repete, e.a, e.b, (double) e.velocidade, (double) e.volume, e.titulo.toRawUTF8(), e.endereco.toRawUTF8());
                if (s >= 40)
                {
                    stopTimer();
                    juce::MessageManager::getInstance()->stopDispatchLoop();
                }
            }
        } passo (pag, som);
        passo.startTimer (1000);
        juce::MessageManager::getInstance()->runDispatchLoop();
        return 0;
    }
}
