#include "Looper.h"

namespace loop
{
void Looper::prepare (double sampleRate, double maxSeconds)
{
    const juce::ScopedLock l (trinco);
    escrita.reset (sampleRate, 0.005);
    tapaDesce = (float) std::exp (-1.0 / (0.006 * sampleRate));
    escrita.setCurrentAndTargetValue (0.0f);
    desgaste.reset (sampleRate, 0.05);
    desgaste.setCurrentAndTargetValue (desgastePedido);
    aSair = false;
    saidaGanho = 1.0f;
    if (juce::exactlyEqual (sampleRate, rate) && buffer.size() == (size_t) (sampleRate * maxSeconds) && length > 0
        && state != State::empty && state != State::recording)
    {
        // (v1.05) A mesma placa a reabrir (soltou-se o cabo): o loop fica, parado; o botão volta a tocá-lo.
        playGain.reset (sampleRate, 0.01);
        playGain.setCurrentAndTargetValue (0.0f);
        playPos = 0.0;
        state = State::stopped;
        pending = 0;
        return;
    }
    rate = sampleRate;
    buffer.assign ((size_t) (sampleRate * maxSeconds), 0.0f);
    undoBuffer.assign (buffer.size(), 0.0f);
    lado.assign (buffer.size(), 0.0f);
    undoLado.assign (buffer.size(), 0.0f);
    fechaEm = 0;
    emendado = primeiraVolta = false;
    emendaPos = emendaFim = 0;
    sentido = 1;
    numPicos = (int) buffer.size() / passoPico + 1;
    picosGuardados.reset (new std::atomic<float>[(size_t) numPicos]);
    for (int i = 0; i < numPicos; ++i)
        picosGuardados[(size_t) i].store (0.0f);
    fade = juce::jmax (1, (int) (0.005 * sampleRate));   // 5 ms nas pontas do loop, sem estalos
    playGain.reset (sampleRate, 0.01);
    playGain.setCurrentAndTargetValue (0.0f);
    length = position = 0;
    playPos = 0.0;
    esqueceCamadas();
    layers = 0;
    state = State::empty;
    pending = 0;
}

void Looper::esqueceAMaisAntiga()
{
    if (numPilha <= 0)
        return;
    usado -= pilha[0].quantas;
    for (int i = 1; i < numPilha; ++i)
        pilha[(size_t) i - 1] = pilha[(size_t) i];
    --numPilha;
    feitas = juce::jmax (0, feitas - 1);
}

void Looper::abreCamada (int inicio)
{
    // As desfeitas deixam de se poder refazer.
    while (numPilha > feitas)
        usado -= pilha[(size_t) --numPilha].quantas;
    if (numPilha == maxCamadas)
        esqueceAMaisAntiga();
    Camada c;
    c.inicio = inicio;
    c.sentido = sentido;
    if (numPilha > 0)
    {
        const auto& u = pilha[(size_t) numPilha - 1];
        c.onde = (int) (((juce::int64) u.onde + u.quantas) % (juce::int64) undoBuffer.size());
    }
    pilha[(size_t) numPilha++] = c;
    feitas = numPilha;
    lastUndoIndex = -1;
}

void Looper::trocaCamada (const Camada& c)
{
    const int cap = (int) undoBuffer.size();
    int i = c.inicio, j = c.onde;
    for (int k = 0; k < c.quantas; ++k)
    {
        std::swap (buffer[(size_t) i], undoBuffer[(size_t) j]);
        std::swap (lado[(size_t) i], undoLado[(size_t) j]);
        if ((i += c.sentido) >= length) i = 0;
        else if (i < 0)                 i = length - 1;
        if (++j >= cap)                 j = 0;
    }
}

int Looper::fechoAcertado (int amostras) const
{
    if (bpmAcerto <= 0.0 || amostras <= 0)
        return amostras;
    const double tempo = 60.0 * rate / bpmAcerto, compasso = 4.0 * tempo;
    const double unidade = (double) amostras >= 0.75 * compasso ? compasso : tempo;
    double alvo = juce::jmax (1.0, std::round ((double) amostras / unidade)) * unidade;
    while (alvo > (double) buffer.size() && alvo > unidade)   // não cabe na memória: o compasso de antes
        alvo -= unidade;
    return alvo > (double) buffer.size() ? amostras : juce::roundToInt (alvo);
}

void Looper::fechaGravacao (int comprimento)
{
    const int gravadas = position;
    length = juce::jlimit (0, (int) buffer.size(), comprimento);
    position = 0;
    playPos = 0.0;
    fechaEm = 0;
    state = length > 0 ? State::playing : State::empty;
    layers = length > 0 ? 1 : 0;
    saidaGanho = 1.0f;
    aSair = false;
    sentido = 1;
    emendado = primeiraVolta = length > 4 * fade;
    emendaPos = 0;
    emendaFim = emendado ? fade : 0;
    // Fechado depois do compasso: o que se tocou a seguir ao fim já está gravado.
    for (int i = length; emendado && i < gravadas && emendaPos < emendaFim; ++i)
        emenda (buffer[(size_t) i], lado[(size_t) i]);
}

void Looper::emenda (float m, float s)
{
    const float w = (float) emendaPos / (float) emendaFim;
    buffer[(size_t) emendaPos] = w * buffer[(size_t) emendaPos] + (1.0f - w) * m;
    lado[(size_t) emendaPos] = w * lado[(size_t) emendaPos] + (1.0f - w) * s;
    ++emendaPos;
}

void Looper::acabou()
{
    playPos = 0.0;
    aSair = false;
    saidaGanho = 1.0f;
    primeiraVolta = trocou = false;
    tapaM = tapaS = 0.0f;
    escrita.setCurrentAndTargetValue (0.0f);
    if (state == State::empty)
        length = 0;
}

void Looper::handleCommands()
{
    const int cmd = pending.exchange (0);
    if (cmd == 0)
        return;

    if ((cmd & clearCmd) != 0)
    {
        state = State::empty;   // (v1.23: o som sai em 10 ms, e só então o comprimento passa a zero)
        position = 0;
        esqueceCamadas();
        escrita.setCurrentAndTargetValue (0.0f);
        layers = 0;
        fechaEm = 0;
        if (playGain.getCurrentValue() <= 0.0f)
            acabou();
        return;
    }
    const bool desfaz = (cmd & undoCmd) != 0, podeMexer = length > 0 && state != State::recording && state != State::empty;
    if (((cmd & redoCmd) != 0 || (desfaz && feitas == 0)) && podeMexer && state != State::overdubbing && feitas < numPilha)
    {
        // (v1.12) Refazer: a camada desfeita volta.
        escrita.setCurrentAndTargetValue (0.0f);
        trocaCamada (pilha[(size_t) feitas++]);
        refazPicos();
        trocou = true;
        ++layers;
    }
    else if (desfaz && podeMexer && feitas > 0)
    {
        escrita.setCurrentAndTargetValue (0.0f);
        const bool vazia = pilha[(size_t) --feitas].quantas == 0;   // (a sobrepor sem nada escrito ainda: a camada acabada de abrir sai na mesma)
        trocaCamada (pilha[(size_t) feitas]);
        refazPicos();
        trocou = true;
        if (vazia)
            numPilha = feitas;
        layers = juce::jmax (1, layers - 1);
        if (state == State::overdubbing)
            state = State::playing;
    }
    if ((cmd & stopCmd) != 0)
    {
        if (state == State::recording)
        {
            // A parar não se espera pelo compasso: fica o que cabe até aqui (ou tudo, se nem um coube).
            const int alvo = fechoAcertado (position);
            length = alvo <= position ? alvo : position;
            layers = length > 0 ? 1 : 0;
            fechaEm = 0;
            emendado = false;
            playPos = 0.0;
        }
        else if ((state == State::playing || state == State::overdubbing) && saidaSeg > 0.05f && ! aSair)
        {
            state = State::playing;   // desvanece a tocar; pára quando chegar ao silêncio
            aSair = true;
            return;
        }
        if (state != State::empty && length > 0)
            state = State::stopped;
        else
            state = State::empty;
        position = 0;
        if (playGain.getCurrentValue() <= 0.0f)
            acabou();   // senão, sai em 10 ms de onde está, e só depois volta ao princípio
        return;
    }
    if ((cmd & pressCmd) != 0)
    {
        switch (state)
        {
            case State::empty:
                state = State::recording;
                length = position = 0;
                playGain.setCurrentAndTargetValue (0.0f);
                esqueceCamadas();
                fechaEm = 0;
                emendado = false;
                for (int b = 0; b < numPicos; ++b)
                    picosGuardados[(size_t) b].store (0.0f, std::memory_order_relaxed);
                break;
            case State::recording:
                if (fechaEm > 0)
                    break;   // já está à espera do compasso
                if (const int alvo = fechoAcertado (position); alvo > position)
                    fechaEm = alvo;   // continua a gravar até lá
                else
                    fechaGravacao (alvo);
                break;
            case State::playing:
                if (aSair)
                {
                    aSair = false;   // estava a desvanecer: volta a subir
                    break;
                }
                state = State::overdubbing;
                abreCamada (juce::jlimit (0, juce::jmax (0, length - 1), (int) playPos));
                ++layers;
                break;
            case State::overdubbing: state = State::playing; break;
            case State::stopped:
                state = State::playing;
                playGain.setCurrentAndTargetValue (0.0f);
                acabou();
                break;
        }
    }
}

void Looper::notaPico (int index, float valor)
{
    auto& p = picosGuardados[(size_t) (index / passoPico)];
    const float a = std::abs (valor);
    if (a > p.load (std::memory_order_relaxed))
        p.store (a, std::memory_order_relaxed);
}

void Looper::refazPicos()
{
    for (int b = 0; b * passoPico < length; ++b)
    {
        float m = 0.0f;
        for (int i = b * passoPico; i < juce::jmin (length, (b + 1) * passoPico); ++i)
            m = juce::jmax (m, std::abs (buffer[(size_t) i]));
        picosGuardados[(size_t) b].store (m, std::memory_order_relaxed);
    }
}

void Looper::picos (float* saida, int n) const
{
    const int total = uiLength.load();
    const int usados = juce::jmin (numPicos, (total + passoPico - 1) / passoPico);
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        if (usados > 0)
        {
            const int de = i * usados / n, ate = juce::jmax (de + 1, (i + 1) * usados / n);
            for (int b = de; b < ate && b < usados; ++b)
                m = juce::jmax (m, picosGuardados[(size_t) b].load (std::memory_order_relaxed));
        }
        saida[i] = juce::jmin (1.0f, m);
    }
}

float Looper::boundaryGain (int i) const
{
    if (emendado)
        return primeiraVolta ? juce::jmin (1.0f, (float) i / (float) fade) : 1.0f;   // a emenda já liga o fim ao princípio
    return juce::jmin (1.0f, (float) i / (float) fade, (float) (length - i) / (float) fade);
}

bool Looper::guarda (juce::AudioBuffer<float>& saida) const
{
    const juce::ScopedLock l (trinco);
    const auto st = getState();
    const int n = juce::jmin (uiLength.load(), (int) buffer.size());
    if (st == State::empty || st == State::recording || n <= 0)
        return false;
    saida.setSize (2, n);
    for (int i = 0; i < n; ++i)
    {
        const float g = emendado ? 1.0f : juce::jmin (1.0f, (float) i / (float) fade, (float) (n - i) / (float) fade);
        const float m = g * buffer[(size_t) i], s = g * lado[(size_t) i];
        saida.setSample (0, i, m + s);
        saida.setSample (1, i, m - s);
    }
    return true;
}

bool Looper::carrega (const juce::AudioBuffer<float>& som)
{
    const juce::ScopedLock l (trinco);
    const int n = juce::jmin (som.getNumSamples(), (int) buffer.size());
    if (n <= 4 * fade || som.getNumChannels() < 1)
        return false;
    // Um que ainda esperava pelo áudio (com a placa parada, por exemplo) dá o lugar a este.
    int esperado = 1;
    entradaEstado.compare_exchange_strong (esperado, 0);
    while (entradaEstado.load() == 2)
        juce::Thread::sleep (1);
    entrada.meio.assign (buffer.size(), 0.0f);
    entrada.lado.assign (buffer.size(), 0.0f);
    entrada.picos.assign ((size_t) numPicos, 0.0f);
    const float* e = som.getReadPointer (0);
    const float* d = som.getReadPointer (som.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        entrada.meio[(size_t) i] = 0.5f * (e[i] + d[i]);
        entrada.lado[(size_t) i] = 0.5f * (e[i] - d[i]);
        auto& p = entrada.picos[(size_t) (i / passoPico)];
        p = juce::jmax (p, std::abs (entrada.meio[(size_t) i]));
    }
    entrada.comprimento = n;
    entradaEstado = 1;
    return true;
}

void Looper::recebeEntrada()
{
    int esperado = 1;
    if (! entradaEstado.compare_exchange_strong (esperado, 2))
        return;
    if (entrada.meio.size() == buffer.size() && state != State::recording)
    {
        std::swap (buffer, entrada.meio);   // (só troca as memórias: não reserva nem liberta nada aqui)
        std::swap (lado, entrada.lado);
        for (int b = 0; b < numPicos && b < (int) entrada.picos.size(); ++b)
            picosGuardados[(size_t) b].store (entrada.picos[(size_t) b], std::memory_order_relaxed);
        const bool tocava = state == State::playing || state == State::overdubbing;
        length = entrada.comprimento;
        position = 0;
        esqueceCamadas();
        state = tocava ? State::playing : State::stopped;   // (antes do acabou: vazio, esquecia o comprimento)
        acabou();
        emendado = true;    // um ficheiro de loop já vem com o fim ligado ao princípio
        emendaPos = emendaFim = 0;
        layers = 1;
        playGain.setCurrentAndTargetValue (0.0f);
    }
    entradaEstado = 0;
}

void Looper::process (float* io, float* side, int n, float level)
{
    recebeEntrada();
    handleCommands();
    playGain.setTargetValue (state == State::playing || state == State::overdubbing ? 1.0f : 0.0f);
    escrita.setTargetValue (state == State::overdubbing ? 1.0f : 0.0f);
    desgaste.setTargetValue (desgastePedido);
    const double speed = halfSpeed.load() ? 0.5 : 1.0;
    const float passoSaida = 1.0f / juce::jmax (1.0f, saidaSeg * (float) rate), passoVolta = 1.0f / (0.05f * (float) rate);

    for (int i = 0; i < n; ++i)
    {
        const float in = io[i], sideIn = side != nullptr ? side[i] : 0.0f;
        if (state == State::recording)
        {
            notaPico (position, in);
            lado[(size_t) position] = sideIn;
            buffer[(size_t) position++] = in;
            // Chegou ao compasso por que esperava, ou ao fim da memória: o loop fecha e começa a tocar.
            if ((fechaEm > 0 && position >= fechaEm) || position >= (int) buffer.size())
            {
                fechaGravacao (position);
                playGain.setTargetValue (state == State::playing ? 1.0f : 0.0f);
            }
            continue;
        }

        const float g = playGain.getNextValue();
        if (length <= 0)
            continue;
        if (emendaPos < emendaFim)
            emenda (in, sideIn);
        const float w = escrita.getNextValue(), gasta = desgaste.getNextValue();
        if (w <= 0.0f && emendaPos >= emendaFim)
            sentido = aoContrario.load() ? -1 : 1;

        const int index = juce::jlimit (0, length - 1, (int) playPos);
        const float frac = (float) (playPos - (double) index);
        const int next = (index + 1) % length;
        if (primeiraVolta && index >= fade)
            primeiraVolta = false;
        saidaGanho = aSair ? juce::jmax (0.0f, saidaGanho - passoSaida)
                           : state == State::stopped ? saidaGanho : juce::jmin (1.0f, saidaGanho + passoVolta);
        if (g > 0.0f)
        {
            const float sample = buffer[(size_t) index] + frac * (buffer[(size_t) next] - buffer[(size_t) index]);
            const float ganho = level * g * saidaGanho * saidaGanho, ponta = boundaryGain (index);
            float m = ponta * sample, s = ponta * (lado[(size_t) index] + frac * (lado[(size_t) next] - lado[(size_t) index]));
            if (std::exchange (trocou, false))
            {
                tapaM = 2.0f * ultimoM - antesM - m;   // (a contar com o andar do som: repetir a última amostra fazia um canto)
                tapaS = 2.0f * ultimoS - antesS - s;
            }
            if (tapaM != 0.0f || tapaS != 0.0f)
            {
                m += tapaM;
                s += tapaS;
                tapaM = std::abs (tapaM) < 1.0e-6f ? 0.0f : tapaM * tapaDesce;
                tapaS = std::abs (tapaS) < 1.0e-6f ? 0.0f : tapaS * tapaDesce;
            }
            antesM = std::exchange (ultimoM, m);
            antesS = std::exchange (ultimoS, s);
            io[i] += ganho * m;
            if (side != nullptr)
                side[i] += ganho * s;
        }
        if (w > 0.0f && feitas > 0)
        {
            auto& camada = pilha[(size_t) feitas - 1];
            if (index != lastUndoIndex && camada.quantas < length)
            {
                // Guarda antes de sobrepor. Sem lugar, a camada mais antiga deixa de se poder desfazer.
                auto* c = &camada;
                while (usado >= (int) undoBuffer.size() && numPilha > 1)
                {
                    esqueceAMaisAntiga();
                    c = &pilha[(size_t) feitas - 1];
                }
                const size_t j = (size_t) (((juce::int64) c->onde + c->quantas) % (juce::int64) undoBuffer.size());
                undoBuffer[j] = buffer[(size_t) index];
                undoLado[j] = lado[(size_t) index];
                ++c->quantas;
                ++usado;
                lastUndoIndex = index;
            }
            // A meia velocidade, cada amostra é escrita duas vezes.
            float fica = 1.0f - gasta * w;
            if (speed < 1.0)
                fica = std::sqrt (fica);
            if (gasta > 0.0f && index % passoPico == 0)
                picosGuardados[(size_t) (index / passoPico)].store (0.0f, std::memory_order_relaxed);
            buffer[(size_t) index] = fica * buffer[(size_t) index] + in * w * (float) speed;
            if (side != nullptr)
                lado[(size_t) index] = fica * lado[(size_t) index] + sideIn * w * (float) speed;
            notaPico (index, buffer[(size_t) index]);
        }
        if (aSair && saidaGanho <= 0.0f)
        {
            state = State::stopped;   // chegou ao silêncio
            playGain.setCurrentAndTargetValue (0.0f);
            acabou();
            continue;
        }
        if (state == State::playing || state == State::overdubbing || g > 0.0f)
        {
            playPos += sentido * speed;
            if (playPos >= (double) length)
                playPos -= (double) length;
            else if (playPos < 0.0)
                playPos += (double) length;
        }
        if ((state == State::stopped || state == State::empty) && playGain.getCurrentValue() <= 0.0f)
            acabou();
    }

    uiState = (int) state;
    uiLength = state == State::recording ? position : state == State::empty ? 0 : length;
    uiPosition = state == State::recording ? position : (int) playPos;
    uiCanUndo = feitas > 0 && length > 0;
    uiCanRedo = feitas < numPilha && length > 0;
    uiLayers = state == State::empty ? 0 : layers;
    uiASair = aSair;
}

// --- O modo de um só botão ---

int BotaoUnico::carregou (double t, Looper::State estado)
{
    if (premido)
        largaVisto = false;   // carregou outra vez sem largar: este controlador não diz quando se larga
    premido = true;
    tPremido = t;
    nivelSegurar = 0;
    if (t - tUltimo <= duploToque)
    {
        // O segundo toque: para, e desfaz o que o primeiro começou.
        tUltimo = -100.0;
        segurarBloqueado = true;
        int a = para;
        if (antes == Looper::State::playing)
            a |= desfaz;   // começou uma camada: sai
        else if (antes == Looper::State::empty)
            a = apaga;     // começou a gravar: não fica nada
        return a;
    }
    antes = estado;
    tUltimo = t;
    segurarBloqueado = false;
    return carrega;
}

int BotaoUnico::largou (double)
{
    premido = false;
    largaVisto = true;
    return nada;
}

int BotaoUnico::avanca (double t)
{
    if (! premido || ! largaVisto || segurarBloqueado)
        return nada;
    if (nivelSegurar < 2 && t - tPremido >= segurarApaga)
    {
        nivelSegurar = 2;
        tUltimo = -100.0;
        return apaga;
    }
    if (nivelSegurar < 1 && t - tPremido >= segurarDesfaz)
    {
        nivelSegurar = 1;
        tUltimo = -100.0;
        return desfaz;
    }
    return nada;
}

void aplica (Looper& l, int a)
{
    // A ordem conta: o looper faz o desfazer antes do parar no mesmo bloco (handleCommands).
    if ((a & BotaoUnico::desfaz) != 0) l.undo();
    if ((a & BotaoUnico::apaga) != 0)  l.clear();
    if ((a & BotaoUnico::para) != 0)   l.stop();
    if ((a & BotaoUnico::carrega) != 0) l.press();
}

// --- Metrónomo ---

void Metronome::prepare (double sampleRate)
{
    rate = sampleRate;
    clickLength = (int) (0.03 * sampleRate);
    clickDecay = (float) std::exp (-1.0 / (0.006 * sampleRate));
    restart();
}

void Metronome::process (juce::AudioBuffer<float>& out, int n, bool on, double bpm, float level)
{
    if (! on || bpm <= 0.0)
    {
        wasOn = false;
        if (clickLeft <= 0)
            return;
    }
    else if (! wasOn)
    {
        wasOn = true;
        restart();
    }

    const double beatSamples = bpm > 0.0 ? 60.0 * rate / bpm : 0.0;
    for (int i = 0; i < n; ++i)
    {
        if (wasOn && samplesToBeat <= 0.0)
        {
            const double hz = beat == 0 ? 1600.0 : 1000.0;   // o primeiro tempo do compasso é mais agudo
            increment = juce::MathConstants<double>::twoPi * hz / rate;
            phase = 0.0;
            clickEnv = beat == 0 ? 1.0f : 0.6f;
            clickLeft = clickLength;
            beat = (beat + 1) % 4;
            ++tempos;
            samplesToBeat += beatSamples;
        }
        samplesToBeat -= 1.0;

        if (clickLeft > 0)
        {
            const float s = level * clickEnv * (float) std::sin (phase);
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.getWritePointer (ch)[i] += s;
            phase += increment;
            clickEnv *= clickDecay;
            --clickLeft;
        }
    }
}
}
