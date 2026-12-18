#include "Tone3000Painel.h"
#include "Registo.h"

namespace stage
{
using namespace colours;
using lingua::T;
using tone3000::Lista;

namespace
{
    const char* const nomesDasListas[tone3000::numListas] = { "Favoritos", "Descarregados", "Os meus", "Em alta", "Novos" };

    // A cor do disco do criador (a inicial do nome lá dentro), sempre a mesma para cada nome.
    juce::Colour corDoCriador (const juce::String& nome)
    {
        const auto h = (juce::uint32) nome.hashCode();
        return juce::Colour::fromHSV ((float) (h % 360) / 360.0f, 0.45f, 0.55f, 1.0f);
    }

    void desenhaCriador (juce::Graphics& g, juce::Rectangle<float> disco, const tone3000::Criador& c)
    {
        const auto nome = c.mostrado().trimCharactersAtStart ("@");
        g.setColour (corDoCriador (c.username.isNotEmpty() ? c.username : nome));
        g.fillEllipse (disco);
        g.setColour (juce::Colours::white);
        g.setFont (letra (disco.getHeight() * 0.5f, 700));
        g.drawText (nome.substring (0, 1).toUpperCase(), disco, juce::Justification::centred, false);
    }

    juce::String tamanhoDe (const juce::String& s)
    {
        if (s.isNotEmpty() && s.containsOnly ("0123456789"))
            return juce::File::descriptionOfSizeInBytes (s.getLargeIntValue());
        return s;
    }

    juce::String quantos (const tone3000::Tone& t)
    {
        if (t.eIr())
            return (t.irs == 1 ? T ("1 IR") : T ("{n} IR")).replace ("{n}", juce::String (t.irs));
        return (t.modelos == 1 ? T ("1 modelo") : T ("{n} modelos")).replace ("{n}", juce::String (t.modelos));
    }
}

Tone3000Painel::Tone3000Painel (juce::File nam, juce::File ir, std::unique_ptr<tone3000::Cliente> c)
    : pastaNam (std::move (nam)), pastaIr (std::move (ir)), cliente (std::move (c))
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    if (cliente == nullptr)
        cliente = std::make_unique<tone3000::Cliente>();
    login = std::make_unique<tone3000::Login> (*cliente);
    login->aoAcabar = [this] (const tone3000::Login::Fim& f) { acabaLogin (f); };

    back.onClick = [this] { voltar(); };
    botaoEntrar.destaque = true;
    botaoEntrar.onClick = [this] { entrar (tone3000::Fluxo::entrar); };
    botaoCancelar.onClick = [this] { cancelaEntrada(); };
    botaoCopiar.onClick = [this]
    {
        if (login != nullptr && login->aEsperar())
        {
            juce::SystemClipboard::copyTextToClipboard (login->endereco().toString (true));
            mensagem = T ("Ligação copiada: cola-a no browser.");
            repaint();
        }
    };
    botaoSair.onClick = [this] { sair(); };
    botaoModelos.destaque = true;
    botaoModelos.onClick = [this] { entrar (tone3000::Fluxo::escolherModelo); };
    botaoIr.onClick = [this] { entrar (tone3000::Fluxo::escolherIr); };
    botaoPedais.onClick = [this] { entrar (tone3000::Fluxo::escolherPedal); };
    botaoSite.onClick = [this]
    {
        if (toneFicha.url.isNotEmpty() && toneFicha.url.startsWithIgnoreCase ("https://"))
            abreBrowser (juce::URL (toneFicha.url));
    };
    botaoCabine.feito = botaoCategoria.feito = true;
    botaoCabine.onClick = [this] { mudaCabine(); };
    botaoCategoria.onClick = [this] { mudaCategoria(); };
    botaoDescarregar.destaque = true;
    botaoDescarregar.feito = true;
    botaoDescarregar.onClick = [this] { descarregar(); };
    botaoCancelarDescarga.onClick = [this] { cancelaDescarga(); };
    usarClean.onClick = [this] { usar (0); };
    usarCrunch.onClick = [this] { usar (1); };
    usarLead.onClick = [this] { usar (2); };
    usarIr.onClick = [this] { usar (-1); };
    usarPedal.onClick = [this] { usar (-2); };

    for (int i = 0; i < tone3000::numListas; ++i)
    {
        separadores[(size_t) i] = std::make_unique<PilulaTexto> (juce::String::fromUTF8 (nomesDasListas[i]));
        separadores[(size_t) i]->px = 14.0f;
        separadores[(size_t) i]->onClick = [this, i] { escolheLista ((Lista) i); };
        addChildComponent (*separadores[(size_t) i]);
    }
    for (auto* l : { &lista, &listaFicheiros })
    {
        l->setColour (juce::ListBox::backgroundColourId, surface);
        l->setColour (juce::ListBox::outlineColourId, line);
        l->setOutlineThickness (1);
        addChildComponent (*l);
    }
    lista.setRowHeight (66);
    listaFicheiros.setRowHeight (46);
    addAndMakeVisible (back);
    for (auto* b : { &botaoEntrar, &botaoCancelar, &botaoCopiar, &botaoSair, &botaoModelos, &botaoIr, &botaoPedais, &botaoSite, &botaoCabine,
                     &botaoCategoria, &botaoDescarregar, &botaoCancelarDescarga, &usarClean, &usarCrunch, &usarLead, &usarIr, &usarPedal })
        addChildComponent (b);

    if (cliente->ligado())
    {
        mudaModo (Modo::lista);
        pedeUtilizador();
        carregaLista (false);
    }
    else
        mudaModo (Modo::entrar);
}

Tone3000Painel::~Tone3000Painel()
{
    *vivo = false;
    stopTimer();
    cancelar = true;
    trabalho.removeAllJobs (true, 40000);
    login.reset();
}

// --- O trabalho de fundo ---

void Tone3000Painel::corre (std::function<void()> naThread)
{
    ++aTrabalhar;
    trabalho.addJob ([this, f = std::move (naThread)]
    {
        f();
        --aTrabalhar;
    });
}

void Tone3000Painel::depois (std::function<void (Tone3000Painel&)> naMensagem)
{
    auto v = vivo;
    juce::MessageManager::callAsync ([this, v, f = std::move (naMensagem)] { if (*v) f (*this); });
}

const std::vector<tone3000::Tone>& Tone3000Painel::tonesDaLista() const
{
    return listas[(size_t) listaAtual].tones;
}

void Tone3000Painel::mudaModo (Modo m)
{
    modo = m;
    atualizaBotoes();
    resized();
    repaint();
}

void Tone3000Painel::atualizaBotoes()
{
    const bool espera = aEsperarBrowser();
    const bool entrarVisivel = modo == Modo::entrar;
    botaoEntrar.setVisible (entrarVisivel && ! espera);
    botaoCancelar.setVisible (espera);
    botaoCopiar.setVisible (espera);
    botaoSair.setVisible (modo != Modo::entrar);
    botaoModelos.setVisible (modo == Modo::lista && ! espera);
    botaoIr.setVisible (modo == Modo::lista && ! espera);
    botaoPedais.setVisible (modo == Modo::lista && ! espera);
    for (int i = 0; i < tone3000::numListas; ++i)
    {
        separadores[(size_t) i]->setVisible (modo == Modo::lista);
        separadores[(size_t) i]->escolhida = (int) listaAtual == i;
        separadores[(size_t) i]->repaint();
    }
    lista.setVisible (modo == Modo::lista);
    const bool ficha = modo == Modo::ficha;
    const bool pronto = ficha && ! feitos.isEmpty() && ! aDescarregar;
    listaFicheiros.setVisible (ficha);
    botaoSite.setVisible (ficha && toneFicha.url.isNotEmpty());
    botaoCabine.setVisible (ficha && ! toneFicha.eIr() && toneFicha.id != 0);
    botaoCategoria.setVisible (ficha && ! toneFicha.eIr() && toneFicha.id != 0);
    botaoCabine.setButtonText (textoCabine());
    botaoCategoria.setButtonText (textoCategoria());
    int n = 0;
    for (size_t i = 0; i < escolhidos.size(); ++i)
        n += escolhidos[i] ? 1 : 0;
    botaoDescarregar.setButtonText ((n == 1 ? T ("Descarregar 1 ficheiro") : T ("Descarregar {n} ficheiros")).replace ("{n}", juce::String (n)));
    botaoDescarregar.setVisible (ficha && ! aDescarregar && ! ficheiros.empty());
    botaoDescarregar.setEnabled (n > 0);
    botaoCancelarDescarga.setVisible (ficha && aDescarregar);
    const bool ePedal = toneFicha.gear == "pedal";
    for (auto* b : { &usarClean, &usarCrunch, &usarLead })
        b->setVisible (pronto && ! toneFicha.eIr() && ! ePedal);
    usarIr.setVisible (pronto && toneFicha.eIr());
    usarPedal.setVisible (pronto && ePedal);   // (v0.94) um pedal vai para a captura do Overdrive
    back.setText (ficha ? juce::String::fromUTF8 ("‹ LISTA") : juce::String ("VOLTAR"));
}

// --- Entrar e sair ---

void Tone3000Painel::entrar (tone3000::Fluxo fluxo)
{
    if (demo || login == nullptr)
        return;
    mensagem.clear();
    juce::String erro;
    tone3000::PedidoAutorizacao pedido;
    pedido.fluxo = fluxo;
    pedido.locale = lingua::codigo (lingua::atual());
    const auto url = login->comeca (pedido, erro);
    if (url.isEmpty())
        mensagem = T (erro);
    else if (! abreBrowser (url))
        mensagem = T ("O browser não abriu: copia a ligação e cola-a no browser.");
    atualizaBotoes();
    resized();
    repaint();
}

void Tone3000Painel::cancelaEntrada()
{
    if (login != nullptr)
        login->cancela();
    atualizaBotoes();
    repaint();
}

void Tone3000Painel::acabaLogin (const tone3000::Login::Fim& f)
{
    using E = tone3000::Login::Estado;
    mensagem = f.erro.isNotEmpty() ? T (f.erro) : juce::String();
    if (f.estado == E::falhou && ! cliente->ligado())
    {
        mudaModo (Modo::entrar);
        return;
    }
    if (cliente->ligado())
    {
        if (nomeDoUtilizador.isEmpty())
            pedeUtilizador();
        if (f.estado == E::ligado && f.toneId > 0)
        {
            abreTone (f.toneId);
            return;
        }
        if (modo == Modo::entrar)
        {
            mudaModo (Modo::lista);
            carregaLista (false);
            return;
        }
    }
    else
        mudaModo (Modo::entrar);
    atualizaBotoes();
    repaint();
}

void Tone3000Painel::sair()
{
    if (demo)
        return;
    if (login != nullptr)
        login->cancela();
    cliente->sai();
    nomeDoUtilizador.clear();
    for (auto& l : listas)
        l = {};
    feitos.clear();
    mensagem = T ("Saíste da conta do Tone3000 neste computador.");
    mudaModo (Modo::entrar);
}

void Tone3000Painel::sessaoAcabou (const juce::String& porque)
{
    nomeDoUtilizador.clear();
    for (auto& l : listas)
        l = {};
    mensagem = porque;
    mudaModo (Modo::entrar);
}

void Tone3000Painel::pedeUtilizador()
{
    if (demo)
        return;
    corre ([this]
    {
        tone3000::Utilizador u;
        tone3000::Erro erro;
        const bool ok = cliente->utilizador (u, erro);
        depois ([ok, u, erro] (Tone3000Painel& p)
        {
            if (ok)
                p.nomeDoUtilizador = u.nome.isNotEmpty() ? u.nome : "@" + u.username;
            else if (erro.estado == 401)
                p.sessaoAcabou (tone3000::textoDoErro (erro));
            p.repaint();
        });
    });
}

// --- As listas ---

void Tone3000Painel::escolheLista (Lista l)
{
    listaAtual = l;
    atualizaBotoes();
    lista.updateContent();
    lista.scrollToEnsureRowIsOnscreen (0);
    lista.repaint();
    if (! listas[(size_t) l].carregada && ! listas[(size_t) l].aCarregar)
        carregaLista (false);
    repaint();
}

void Tone3000Painel::carregaLista (bool mais)
{
    auto& e = listas[(size_t) listaAtual];
    if (demo || e.aCarregar)
        return;
    const int pagina = mais ? e.pagina + 1 : 1;
    if (! mais)
        e = {};
    e.aCarregar = true;
    e.erro.clear();
    const auto qual = listaAtual;
    corre ([this, qual, pagina, mais]
    {
        std::vector<tone3000::Tone> tones;
        int paginas = 1;
        tone3000::Erro erro;
        const bool ok = cliente->lista (qual, pagina, tones, paginas, erro);
        depois ([=] (Tone3000Painel& p)
        {
            auto& el = p.listas[(size_t) qual];
            el.aCarregar = false;
            if (ok)
            {
                if (! mais)
                    el.tones.clear();
                el.tones.insert (el.tones.end(), tones.begin(), tones.end());
                el.pagina = pagina;
                el.paginas = paginas;
                el.carregada = true;
            }
            else if (erro.estado == 401)
            {
                p.sessaoAcabou (tone3000::textoDoErro (erro));
                return;
            }
            else
                el.erro = tone3000::textoDoErro (erro);
            p.lista.updateContent();
            p.lista.repaint();
            p.repaint();
        });
    });
    lista.updateContent();
    repaint();
}

int Tone3000Painel::Linhas::getNumRows()
{
    const auto& e = painel.listas[(size_t) painel.listaAtual];
    return (int) e.tones.size() + (e.carregada && e.pagina < e.paginas ? 1 : 0);
}

void Tone3000Painel::Linhas::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& e = painel.listas[(size_t) painel.listaAtual];
    const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (line);
    g.drawHorizontalLine (h - 1, 0.0f, (float) w);
    if (row >= (int) e.tones.size())
    {
        g.setColour (e.aCarregar ? muted : ac);
        g.setFont (letra (15.0f, 700));
        g.drawText (e.aCarregar ? T ("A carregar...") : T ("Mostrar mais"), r, juce::Justification::centred);
        return;
    }
    const auto& t = e.tones[(size_t) row];
    if (selected)
        g.fillAll (surface2);
    auto area = r.reduced (14.0f, 10.0f);
    desenhaCriador (g, area.removeFromLeft (44.0f).withSizeKeepingCentre (42.0f, 42.0f), t.criador);
    area.removeFromLeft (14.0f);
    auto direita = area.removeFromRight (180.0f);
    g.setColour (fg);
    g.setFont (letra (18.0f, 700));
    g.drawText (t.titulo, area.removeFromTop (area.getHeight() * 0.55f), juce::Justification::bottomLeft, true);
    g.setColour (muted);
    g.setFont (letra (14.0f, 600));
    juce::String sub = T ("por {criador}").replace ("{criador}", t.criador.mostrado());
    sub << juce::String::fromUTF8 ("  ·  ") << tone3000::nomeGear (t.gear) << juce::String::fromUTF8 ("  ·  ") << quantos (t);
    g.drawText (sub, area, juce::Justification::topLeft, true);
    g.setColour (ac);
    g.setFont (letra (13.0f, 700));
    g.drawText (T ("Licença {l}").replace ("{l}", tone3000::nomeLicenca (t.licenca)) + juce::String::fromUTF8 ("  ›"), direita,
                juce::Justification::centredRight, true);
}

void Tone3000Painel::Linhas::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    const auto& e = painel.listas[(size_t) painel.listaAtual];
    if (row >= (int) e.tones.size())
    {
        painel.carregaLista (true);
        return;
    }
    // A ficha abre logo com o que já se sabe; os ficheiros vêm a seguir.
    painel.toneFicha = e.tones[(size_t) row];
    painel.abreTone (painel.toneFicha.id);
}

// --- A ficha ---

void Tone3000Painel::abreTone (int id)
{
    if (id <= 0)
        return;
    if (toneFicha.id != id)
        toneFicha = {};
    toneFicha.id = id;
    ficheiros.clear();
    escolhidos.clear();
    feitos.clear();
    erroDescarga.clear();
    {
        const juce::ScopedLock l (trincoProgresso);
        progresso.clear();
    }
    cabine = tone3000::cabineDoGear (toneFicha.gear);
    cabineMudada = false;
    categoria = biblioteca::Categoria::automatica;
    mensagem.clear();
    mudaModo (Modo::ficha);
    listaFicheiros.updateContent();
    if (demo)
        return;
    aCarregarFicha = true;
    corre ([this, id]
    {
        tone3000::Tone t;
        std::vector<tone3000::Ficheiro> fs;
        tone3000::Erro erro;
        const bool ok = cliente->tone (id, t, erro) && cliente->ficheiros (t, fs, erro);
        depois ([=] (Tone3000Painel& p)
        {
            if (p.toneFicha.id != id)
                return;
            p.aCarregarFicha = false;
            if (! ok)
            {
                if (erro.estado == 401)
                {
                    p.sessaoAcabou (tone3000::textoDoErro (erro));
                    return;
                }
                p.mensagem = tone3000::textoDoErro (erro);
            }
            else
            {
                p.toneFicha = t;
                p.ficheiros = fs;
                p.escolhidos.assign (fs.size(), true);
                // Os «custom» podem não abrir no motor: vêm por escolher.
                for (size_t i = 0; i < fs.size(); ++i)
                    if (fs[i].arquitetura == "custom")
                        p.escolhidos[i] = false;
                p.cabine = tone3000::cabineDoGear (t.gear);
                const juce::ScopedLock l (p.trincoProgresso);
                p.progresso.assign (fs.size(), {});
            }
            p.listaFicheiros.updateContent();
            p.atualizaBotoes();
            p.resized();
            p.repaint();
        });
    });
}

void Tone3000Painel::voltar()
{
    if (modo == Modo::ficha && ! aDescarregar)
    {
        mensagem.clear();
        if (cliente->ligado() || demo)
        {
            mudaModo (Modo::lista);
            if (! listas[(size_t) listaAtual].carregada)
                carregaLista (false);
        }
        else
            mudaModo (Modo::entrar);
        return;
    }
    if (modo == Modo::ficha)
        return;   // a descarregar: primeiro Cancelar
    if (onClose != nullptr)
        onClose();
}

void Tone3000Painel::escolheFicheiro (int i, bool sim)
{
    if (i < 0 || i >= (int) escolhidos.size() || aDescarregar)
        return;
    escolhidos[(size_t) i] = sim;
    atualizaBotoes();
    listaFicheiros.repaintRow (i);
}

void Tone3000Painel::mudaCabine()
{
    using biblioteca::Cabine;
    cabine = cabine == Cabine::desconhecida ? Cabine::precisa : cabine == Cabine::precisa ? Cabine::incluida
           : cabine == Cabine::incluida ? Cabine::pedal : Cabine::desconhecida;
    cabineMudada = true;
    atualizaBotoes();
}

void Tone3000Painel::mudaCategoria()
{
    using biblioteca::Categoria;
    categoria = categoria == Categoria::automatica ? Categoria::limpo : categoria == Categoria::limpo ? Categoria::crunch
              : categoria == Categoria::crunch ? Categoria::distorcido : Categoria::automatica;
    atualizaBotoes();
}

juce::String Tone3000Painel::textoCabine() const
{
    using biblioteca::Cabine;
    return T ("Cabine: {c}").replace ("{c}", cabine == Cabine::precisa ? T ("precisa de cabine") : cabine == Cabine::incluida ? T ("já tem cabine")
                                             : cabine == Cabine::pedal ? T ("é um pedal") : T ("o que o ficheiro diz"));
}

juce::String Tone3000Painel::textoCategoria() const
{
    return T ("Categoria: {c}").replace ("{c}", categoria == biblioteca::Categoria::automatica ? T ("automática")
                                                                                              : biblioteca::nomeCategoria (categoria));
}

juce::String Tone3000Painel::pastaMostrada() const
{
    const auto raiz = toneFicha.eIr() ? pastaIr : pastaNam;
    return tone3000::pastaDoTone (raiz, toneFicha).getRelativePathFrom (raiz).replaceCharacter ('\\', '/');
}

void Tone3000Painel::descarregar()
{
    if (demo || aDescarregar || ficheiros.empty())
        return;
    std::vector<std::pair<int, tone3000::Ficheiro>> fila;
    for (size_t i = 0; i < ficheiros.size(); ++i)
        if (escolhidos[i])
            fila.push_back ({ (int) i, ficheiros[i] });
    if (fila.empty())
        return;
    aDescarregar = true;
    cancelar = false;
    feitos.clear();
    erroDescarga.clear();
    mensagem.clear();
    {
        const juce::ScopedLock l (trincoProgresso);
        progresso.assign (ficheiros.size(), {});
    }
    atualizaBotoes();
    startTimerHz (10);
    const auto temporaria = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("Tonedraw Tone3000").getChildFile (juce::String (toneFicha.id));
    corre ([this, fila, temporaria]
    {
        temporaria.deleteRecursively();
        std::vector<std::pair<tone3000::Ficheiro, juce::File>> vindos;
        juce::StringArray erros;
        for (const auto& [i, f] : fila)
        {
            if (cancelar)
                break;
            {
                const juce::ScopedLock l (trincoProgresso);
                progresso[(size_t) i].estado = 1;
            }
            const auto destino = temporaria.getChildFile (tone3000::nomeDoFicheiro (f));
            tone3000::Erro erro;
            const int indice = i;
            const bool ok = cliente->descarrega (f, destino, [this, indice] (juce::int64 rec, juce::int64 tot)
            {
                const juce::ScopedLock l (trincoProgresso);
                progresso[(size_t) indice].recebidos = rec;
                progresso[(size_t) indice].total = tot;
                return ! cancelar.load();
            }, erro);
            const juce::ScopedLock l (trincoProgresso);
            progresso[(size_t) i].estado = ok ? 2 : 3;
            if (ok)
                vindos.push_back ({ f, destino });
            else if (! cancelar)
            {
                progresso[(size_t) i].erro = erro.texto;
                erros.add (f.nome + "\t" + juce::String (erro.estado) + "\t" + erro.texto);
                if (erro.estado == 401)
                    break;
            }
        }
        depois ([vindos, erros, temporaria] (Tone3000Painel& p)
        {
            p.importa (vindos, erros);
            temporaria.deleteRecursively();
        });
    });
}

void Tone3000Painel::cancelaDescarga()
{
    cancelar = true;
}

void Tone3000Painel::importa (const std::vector<std::pair<tone3000::Ficheiro, juce::File>>& vindos, const juce::StringArray& erros)
{
    using biblioteca::Cabine;
    aDescarregar = false;
    stopTimer();
    const auto raiz = toneFicha.eIr() ? pastaIr : pastaNam;
    const auto pasta = tone3000::pastaDoTone (raiz, toneFicha);
    std::vector<std::pair<tone3000::Ficheiro, juce::File>> naBiblioteca;
    juce::StringArray problemas;
    for (const auto& e : erros)
    {
        // "nome \t estado \t texto em português", vindo da thread.
        const auto partes = juce::StringArray::fromTokens (e, "\t", {});
        problemas.add (partes[0] + ": " + tone3000::textoDoErro ({ partes[1].getIntValue(), partes[2] }));
    }
    for (const auto& [f, temporario] : vindos)
    {
        juce::String erro;
        // O biblioteca::importa confirma que o motor carrega o .nam (ou que a IR se lê).
        const auto ficou = biblioteca::importa (temporario, pasta, erro);
        if (ficou == juce::File())
        {
            problemas.add (f.nome + ": " + erro);
            continue;
        }
        naBiblioteca.push_back ({ f, ficou });
        feitos.add (ficou);
        if (! toneFicha.eIr())
        {
            // A cabine: a escolhida na ficha, ou a do tipo do tone se o ficheiro não disser.
            biblioteca::Modelo m;
            juce::String e2;
            const bool leu = biblioteca::leNam (ficou, m, e2);
            const bool ficheiroDiz = leu && biblioteca::cabineDoTipo (m.tipo) != Cabine::desconhecida;
            if (cabine != Cabine::desconhecida && (cabineMudada || ! ficheiroDiz))
                biblioteca::escolheCabine (ficou, cabine);
            if (categoria != biblioteca::Categoria::automatica)
                biblioteca::escolheCategoria (pastaNam, ficou, categoria);
        }
    }
    if (! naBiblioteca.empty() && ! tone3000::gravaMetadados (pasta, toneFicha, naBiblioteca))
        problemas.add (T ("Não deu para guardar a licença e o criador em {pasta}").replace ("{pasta}", pasta.getFullPathName()));
    if (! naBiblioteca.empty())
        registo::escreve ("Tone3000: " + juce::String ((int) naBiblioteca.size()) + " ficheiro(s) do tone " + juce::String (toneFicha.id)
                          + " para " + pasta.getFullPathName());
    if (cancelar && naBiblioteca.empty())
        mensagem = T ("Cancelado: não entrou nada na biblioteca.");
    else if (! naBiblioteca.empty())
    {
        const int n = (int) naBiblioteca.size();
        mensagem = (toneFicha.eIr() ? (n == 1 ? T ("Pronto: 1 IR em {pasta}") : T ("Pronto: {n} IR em {pasta}"))
                                    : (n == 1 ? T ("Pronto: 1 modelo em {pasta}") : T ("Pronto: {n} modelos em {pasta}")))
                       .replace ("{n}", juce::String (n)).replace ("{pasta}", pastaMostrada());
    }
    erroDescarga = problemas.joinIntoString ("\n");
    if (onBibliotecaMudou != nullptr && ! naBiblioteca.empty())
        onBibliotecaMudou();
    listaFicheiros.repaint();
    atualizaBotoes();
    resized();
    repaint();
}

void Tone3000Painel::usar (int canal)
{
    if (feitos.isEmpty())
        return;
    if (canal == -2)
    {
        if (onUsarPedal != nullptr)
            onUsarPedal (feitos.getFirst());
    }
    else if (canal < 0)
    {
        if (onUsarIr != nullptr)
            onUsarIr (feitos.getFirst());
    }
    else if (onUsarModelo != nullptr)
        onUsarModelo (juce::jlimit (0, 2, canal), feitos.getFirst());
}

void Tone3000Painel::timerCallback()
{
    listaFicheiros.repaint();
}

void Tone3000Painel::Ficheiros::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= painel.numFicheiros())
        return;
    const auto& f = painel.ficheiros[(size_t) row];
    Progresso pr;
    {
        const juce::ScopedLock l (painel.trincoProgresso);
        if (row < (int) painel.progresso.size())
            pr = painel.progresso[(size_t) row];
    }
    juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (line);
    g.drawHorizontalLine (h - 1, 0.0f, (float) w);
    if (pr.estado == 1 && pr.total > 0)
    {
        g.setColour (ac.withAlpha (0.18f));
        g.fillRect (r.withWidth (r.getWidth() * (float) juce::jlimit (0.0, 1.0, (double) pr.recebidos / (double) pr.total)));
    }
    auto area = r.reduced (14.0f, 0.0f);
    const auto caixa = area.removeFromLeft (22.0f).withSizeKeepingCentre (20.0f, 20.0f);
    const bool sim = painel.ficheiroEscolhido (row);
    g.setColour (sim ? ac : muted);   // v0.89: no azul do destaque (antes, verde)
    g.drawRoundedRectangle (caixa, 4.0f, 1.5f);
    if (sim)
    {
        g.fillRoundedRectangle (caixa.reduced (4.0f), 2.0f);
    }
    area.removeFromLeft (12.0f);
    auto direita = area.removeFromRight (juce::jmin (330.0f, area.getWidth() * 0.45f));
    g.setColour (fg);
    g.setFont (letra (16.0f, 600));
    g.drawText (f.nome, area, juce::Justification::centredLeft, true);
    juce::String d;
    if (f.arquitetura == "1" || f.arquitetura == "2")
        d << "A" << f.arquitetura;
    else if (f.arquitetura == "custom")
        d << T ("custom (pode não abrir)");
    else
        d << "IR";
    const auto tam = tamanhoDe (f.tamanho);
    if (tam.isNotEmpty())
        d << juce::String::fromUTF8 ("  ·  ") << tam;
    juce::Colour cor = muted;
    if (pr.estado == 1)
    {
        d << juce::String::fromUTF8 ("  ·  ") << (pr.total > 0 ? juce::String (juce::roundToInt (100.0 * (double) pr.recebidos / (double) pr.total)) + " %"
                                                              : T ("a descarregar"));
        cor = ac;
    }
    else if (pr.estado == 2)
    {
        d << juce::String::fromUTF8 ("  ·  ✓");
        cor = colours::on;
    }
    else if (pr.estado == 3)
    {
        d << juce::String::fromUTF8 ("  ·  ") << T ("falhou");
        cor = juce::Colour (0xffff6a6a);
    }
    g.setColour (cor);
    g.setFont (letra (14.0f, 600));
    g.drawText (d, direita, juce::Justification::centredRight, true);
}

void Tone3000Painel::Ficheiros::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    painel.escolheFicheiro (row, ! painel.ficheiroEscolhido (row));
}

// --- A demonstração (capturas) ---

void Tone3000Painel::demonstracao (const juce::String& qual)
{
    demo = true;
    if (login != nullptr)
        login->cancela();
    trabalho.removeAllJobs (true, 20000);
    auto tone = [] (int id, const char* tituloDoTone, const char* user, const char* nome, const char* gear, const char* licenca, int n)
    {
        tone3000::Tone t;
        t.id = id;
        t.titulo = juce::String::fromUTF8 (tituloDoTone);
        t.criador.username = user;
        t.criador.nome = juce::String::fromUTF8 (nome);
        t.gear = gear;
        t.formato = juce::String (gear) == "cab" ? "ir" : "nam";
        t.licenca = licenca;
        t.url = "https://www.tone3000.com/tones/exemplo-" + juce::String (id);
        t.modelos = t.formato == "nam" ? n : 0;
        t.irs = t.formato == "ir" ? n : 0;
        return t;
    };
    nomeDoUtilizador = juce::String::fromUTF8 ("Rita Afinada");
    auto& fav = listas[(size_t) Lista::favoritos];
    fav = {};
    fav.carregada = true;
    fav.pagina = 1;
    fav.paginas = 2;
    fav.tones = { tone (101, "Tweed Edge of Breakup", "marta_valvulas", "Marta Válvulas", "amp-cab", "t3k", 6),
                  tone (102, "Vintage Brit Crunch", "oficina_som", "", "amp", "cc-by", 4),
                  tone (103, "Modern High Gain Rhythm", "riffs_do_norte", "Riffs do Norte", "amp-cab", "t3k", 9),
                  tone (104, "Bluesy Boost Pedal", "joao.pedais", "", "pedal", "cc-by-nc", 3),
                  tone (105, "Studio 2x12 IR Pack", "sala_b", "Sala B", "cab", "cco", 12),
                  tone (106, "Clean Jazz Box", "marta_valvulas", "Marta Válvulas", "amp", "cc-by-sa", 2) };
    listaAtual = Lista::favoritos;
    lista.updateContent();
    mensagem.clear();
    if (qual == "ENTRAR" || qual == "ESPERA")
    {
        nomeDoUtilizador.clear();
        mudaModo (Modo::entrar);
        if (qual == "ESPERA")
        {
            // Os botões da espera sem abrir o servidor: só para a imagem.
            botaoEntrar.setVisible (false);
            botaoCancelar.setVisible (true);
            botaoCopiar.setVisible (true);
            mensagem = T ("À espera do browser...");
            resized();
        }
        return;
    }
    if (qual == "FICHA" || qual == "PRONTO")
    {
        toneFicha = fav.tones[0];
        toneFicha.descricao = juce::String::fromUTF8 ("Um combo de 1959 com uma 1x12, gravado com um microfone dinâmico a 5 cm do cone. "
                                                     "Do limpo ao quase a partir, com o volume da guitarra a mandar. Cada ficheiro diz o volume do amp.");
        toneFicha.etiquetas = { "clean", "edge of breakup" };
        modo = Modo::ficha;
        ficheiros.clear();
        const char* nomes[] = { "Tweed Vol 2 Clean", "Tweed Vol 4 Edge", "Tweed Vol 6 Crunch", "Tweed Vol 8 Drive", "Tweed Vol 10 Full", "Tweed Vol 12 (custom)" };
        const char* arqs[] = { "2", "2", "2", "1", "1", "custom" };
        for (int i = 0; i < 6; ++i)
        {
            tone3000::Ficheiro f;
            f.id = 900 + i;
            f.toneId = 101;
            f.nome = nomes[i];
            f.arquitetura = arqs[i];
            f.tamanho = juce::String (i < 3 ? 412000 : 298000);
            ficheiros.push_back (f);
        }
        escolhidos.assign (ficheiros.size(), true);
        escolhidos.back() = false;
        cabine = tone3000::cabineDoGear (toneFicha.gear);
        {
            const juce::ScopedLock l (trincoProgresso);
            progresso.assign (ficheiros.size(), {});
            if (qual == "PRONTO")
                for (int i = 0; i < 5; ++i)
                    progresso[(size_t) i].estado = 2;
            else
            {
                // A meio: dois já vieram, o terceiro a 60 %.
                progresso[0].estado = progresso[1].estado = 2;
                progresso[2] = { 1, 247000, 412000, {} };
            }
        }
        aDescarregar = qual != "PRONTO";
        feitos.clear();
        if (qual == "PRONTO")
        {
            for (int i = 0; i < 5; ++i)
                feitos.add (pastaNam.getChildFile ("demo" + juce::String (i) + ".nam"));
            mensagem = T ("Pronto: {n} modelos em {pasta}").replace ("{n}", "5").replace ("{pasta}", pastaMostrada());
        }
        listaFicheiros.updateContent();
        mudaModo (Modo::ficha);
        return;
    }
    mudaModo (Modo::lista);
}

// --- Desenho ---

bool Tone3000Painel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (aEsperarBrowser())
            cancelaEntrada();
        else
            voltar();
        return true;
    }
    return false;
}

void Tone3000Painel::resized()
{
    auto r = getLocalBounds().reduced (12);
    rodape = r.removeFromBottom (24);
    r.removeFromBottom (6);
    auto top = r.removeFromTop (juce::jmin (80, juce::jmax (56, r.getHeight() / 9)));
    back.setBounds (top.removeFromLeft (160));
    top.removeFromLeft (16);
    utilizadorArea = {};
    if (botaoSair.isVisible())
    {
        botaoSair.setBounds (top.removeFromRight (juce::jmax (90, botaoSair.larguraPara() + 24)).withSizeKeepingCentre (juce::jmax (90, botaoSair.larguraPara() + 24), 38));
        top.removeFromRight (12);
        utilizadorArea = top.removeFromRight (juce::jmin (300, top.getWidth() / 3));
        top.removeFromRight (12);
    }
    titulo = top;
    r.removeFromTop (12);

    if (modo == Modo::entrar)
    {
        cartao = r.withSizeKeepingCentre (juce::jmin (760, r.getWidth()), juce::jmin (340, r.getHeight()));
        auto c = cartao.reduced (28, 24);
        auto botoes = c.removeFromBottom (52);
        dicaArea = c.removeFromBottom (54);
        info = c;
        const int lb = juce::jmin (320, botoes.getWidth());
        botaoEntrar.setBounds (botoes.withSizeKeepingCentre (lb, 52));
        const int lb2 = juce::jmin (220, botoes.getWidth() / 2 - 8);
        botaoCancelar.setBounds (botoes.getCentreX() - lb2 - 8, botoes.getY(), lb2, 48);
        botaoCopiar.setBounds (botoes.getCentreX() + 8, botoes.getY(), lb2, 48);
        return;
    }
    if (modo == Modo::lista)
    {
        auto linha1 = r.removeFromTop (48);
        const int lb = juce::jmin (340, (linha1.getWidth() - 24) / 3);
        botaoModelos.setBounds (linha1.removeFromLeft (lb));
        linha1.removeFromLeft (12);
        botaoIr.setBounds (linha1.removeFromLeft (juce::jmin (280, lb)));
        linha1.removeFromLeft (12);
        botaoPedais.setBounds (linha1.removeFromLeft (juce::jmin (300, lb)));
        linha1.removeFromLeft (16);
        dicaArea = linha1;
        r.removeFromTop (14);
        auto seps = r.removeFromTop (38);
        for (auto& s : separadores)
        {
            const int w = s->larguraPara();
            s->setBounds (seps.removeFromLeft (w).withSizeKeepingCentre (w, 36));
            seps.removeFromLeft (8);
        }
        estadoArea = seps;
        r.removeFromTop (10);
        lista.setBounds (r);
        return;
    }
    // A ficha: o que é em cima (com «Ver no tone3000.com» e as opções), os ficheiros, as ações.
    info = r.removeFromTop (juce::jmin (168, r.getHeight() / 3));
    r.removeFromTop (10);
    auto opcoes = r.removeFromTop (40);
    auto acoes = r.removeFromBottom (48);
    r.removeFromBottom (8);
    estadoArea = r.removeFromBottom (juce::jmax (24, erroDescarga.isNotEmpty() ? 48 : 24));
    r.removeFromBottom (6);
    listaFicheiros.setBounds (r);
    botaoSite.setBounds (opcoes.removeFromRight (juce::jmax (200, botaoSite.larguraPara (13.0f) + 30)));
    const int lc = juce::jmin (300, opcoes.getWidth() / 2 - 8);
    botaoCabine.setBounds (opcoes.removeFromLeft (lc));
    opcoes.removeFromLeft (12);
    botaoCategoria.setBounds (opcoes.removeFromLeft (juce::jmin (260, opcoes.getWidth() - 12)));
    // Descarregar à direita (fica depois de pronto, para trazer outros ficheiros do mesmo tone);
    // os «Usar» à esquerda.
    const int ld = juce::jmin (300, acoes.getWidth() / 4);
    botaoDescarregar.setBounds (acoes.removeFromRight (ld));
    botaoCancelarDescarga.setBounds (botaoDescarregar.getBounds().withLeft (botaoDescarregar.getRight() - juce::jmin (200, ld)));
    acoes.removeFromRight (16);
    usarIr.setBounds (acoes.withWidth (ld));
    usarPedal.setBounds (acoes.withWidth (ld));
    auto u = acoes;
    for (auto* b : { &usarClean, &usarCrunch, &usarLead })
    {
        const int w = juce::jmin (220, (acoes.getWidth() - 36) / 3);
        b->setBounds (u.removeFromLeft (w));
        u.removeFromLeft (12);
    }
}

void Tone3000Painel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    grafite::titulo (g, "TONE3000", titulo.toFloat());
    if (! utilizadorArea.isEmpty() && nomeDoUtilizador.isNotEmpty())
    {
        g.setColour (muted);
        g.setFont (letra (12.0f, 600));
        auto u = utilizadorArea.toFloat();
        g.drawText (T ("Entraste como"), u.removeFromTop (u.getHeight() * 0.45f), juce::Justification::bottomRight, true);
        g.setColour (fg);
        g.setFont (letra (16.0f, 700));
        g.drawText (nomeDoUtilizador, u, juce::Justification::topRight, true);
    }

    // O fundo: a atribuição ao Tone3000 em todas as vistas.
    g.setColour (muted);
    g.setFont (letra (13.0f, 700));
    g.drawText ("Powered by TONE3000", rodape, juce::Justification::centredLeft, true);
    g.setFont (letra (13.0f, 600));
    g.drawText (T ("Os modelos e as IR são dos seus criadores; cada tone tem a sua licença."), rodape.withTrimmedLeft (180),
                juce::Justification::centredRight, true);

    if (modo == Modo::entrar)
    {
        desenhaCartao (g, cartao.toFloat());
        auto c = info.toFloat();
        g.setColour (fg);
        g.setFont (letra (26.0f, 800));
        g.drawText (T ("Modelos e IR da comunidade do Tone3000"), c.removeFromTop (40.0f), juce::Justification::centredLeft, true);
        c.removeFromTop (10.0f);
        g.setColour (tx);
        g.setFont (letra (17.0f, 600));
        const bool espera = aEsperarBrowser() || (demo && botaoCancelar.isVisible());
        const auto texto = espera
            ? T ("Abriu-se o tone3000.com no teu browser. Entra (ou cria uma conta gratuita) e volta aqui: o Tonedraw fica à espera durante 5 minutos.")
            : T ("Milhares de modelos NAM e IR de coluna, gratuitos, feitos por outros guitarristas. Precisas de uma conta gratuita no tone3000.com: o Tonedraw abre o teu browser para entrares e, depois, o que escolheres lá vem para a tua biblioteca.");
        g.drawFittedText (texto, c.toNearestInt(), juce::Justification::topLeft, 6, 1.0f);
        auto d = dicaArea.toFloat();
        if (mensagem.isNotEmpty() && ! (demo && espera))
        {
            g.setColour (warn);
            g.setFont (letra (15.0f, 700));
            g.drawFittedText (mensagem, d.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
        }
        else
        {
            g.setColour (muted);
            g.setFont (letra (14.0f, 600));
            g.drawFittedText (espera ? T ("O browser não abriu? Copia a ligação e cola-a no browser.")
                                     : T ("A tua password fica no site do Tone3000: o Tonedraw nunca a vê."),
                              d.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
        }
        return;
    }

    if (modo == Modo::lista)
    {
        g.setColour (muted);
        g.setFont (letra (14.0f, 600));
        g.drawFittedText (aEsperarBrowser() ? T ("À espera do browser: escolhe um tone no tone3000.com.")
                                            : T ("Abre o catálogo no browser: o tone que escolheres vem para aqui."),
                          dicaArea, juce::Justification::centredLeft, 2, 1.0f);
        const auto& e = listas[(size_t) listaAtual];
        juce::String estado;
        if (mensagem.isNotEmpty())
            estado = mensagem;
        else if (e.erro.isNotEmpty())
            estado = e.erro;
        else if (e.aCarregar && e.tones.empty())
            estado = T ("A carregar...");
        else if (e.carregada && e.tones.empty())
            estado = T ("Nada aqui ainda.");
        if (estado.isNotEmpty())
        {
            g.setColour (e.erro.isNotEmpty() || mensagem.isNotEmpty() ? warn : muted);
            g.setFont (letra (14.0f, 700));
            g.drawFittedText (estado, estadoArea.withTrimmedLeft (8), juce::Justification::centredRight, 2, 1.0f);
        }
        return;
    }

    // A ficha.
    auto c = info.toFloat();
    if (toneFicha.titulo.isEmpty())
    {
        g.setColour (muted);
        g.setFont (letra (18.0f, 700));
        g.drawText (aCarregarFicha ? T ("A carregar...") : mensagem, c, juce::Justification::centredLeft, true);
        return;
    }
    desenhaCriador (g, c.removeFromLeft (64.0f).removeFromTop (64.0f).reduced (4.0f), toneFicha.criador);
    c.removeFromLeft (16.0f);
    g.setColour (fg);
    grafite::escreve (g, toneFicha.titulo, c.removeFromTop (40.0f), 28.0f, 600);
    g.setColour (tx);
    g.setFont (letra (16.0f, 600));
    juce::String sub = T ("por {criador}").replace ("{criador}", toneFicha.criador.mostrado());
    sub << juce::String::fromUTF8 ("  ·  ") << tone3000::nomeGear (toneFicha.gear) << juce::String::fromUTF8 ("  ·  ")
        << (toneFicha.eIr() ? juce::String ("IR") : juce::String ("NAM"));
    if (! toneFicha.etiquetas.isEmpty())
        sub << juce::String::fromUTF8 ("  ·  ") << toneFicha.etiquetas.joinIntoString (", ");
    g.drawText (sub, c.removeFromTop (26.0f), juce::Justification::centredLeft, true);
    c.removeFromTop (4.0f);
    {
        auto l = c.removeFromTop (26.0f);
        g.setColour (ac);
        g.setFont (letra (16.0f, 800));
        const auto nome = T ("Licença {l}:").replace ("{l}", tone3000::nomeLicenca (toneFicha.licenca));
        const float w = juce::GlyphArrangement::getStringWidth (letra (16.0f, 800), nome) + 8.0f;
        g.drawText (nome, l.removeFromLeft (w), juce::Justification::centredLeft, false);
        g.setColour (fg);
        g.setFont (letra (16.0f, 600));
        g.drawText (tone3000::fraseLicenca (toneFicha.licenca), l, juce::Justification::centredLeft, true);
    }
    c.removeFromTop (6.0f);
    g.setColour (muted);
    g.setFont (letra (15.0f, 600));
    g.drawFittedText (toneFicha.descricao.replaceCharacters ("\r\n", "  "), c.toNearestInt(), juce::Justification::topLeft,
                      juce::jmax (1, (int) (c.getHeight() / 19.0f)), 1.0f);

    // Debaixo dos ficheiros: a mensagem (pronto / erro) ou o que se vai fazer.
    auto e = estadoArea.toFloat();
    if (erroDescarga.isNotEmpty())
    {
        g.setColour (juce::Colour (ambienteClaro() ? 0xffc03030 : 0xffff6a6a));
        g.setFont (letra (14.0f, 700));
        g.drawFittedText (erroDescarga, e.removeFromBottom (e.getHeight() - 24.0f).toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
    }
    if (mensagem.isNotEmpty())
    {
        g.setColour (feitos.isEmpty() ? warn : colours::on);
        g.setFont (letra (15.0f, 700));
        g.drawText (mensagem, e.removeFromTop (24.0f), juce::Justification::centredLeft, true);
    }
    else if (aCarregarFicha)
    {
        g.setColour (muted);
        g.setFont (letra (14.0f, 600));
        g.drawText (T ("A carregar os ficheiros..."), e.removeFromTop (24.0f), juce::Justification::centredLeft, true);
    }
    else if (! ficheiros.empty())
    {
        g.setColour (muted);
        g.setFont (letra (14.0f, 600));
        g.drawText (T ("Vão para {pasta}").replace ("{pasta}", pastaMostrada()), e.removeFromTop (24.0f), juce::Justification::centredLeft, true);
    }
}
}
