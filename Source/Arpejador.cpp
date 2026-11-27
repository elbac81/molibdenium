#include "Arpejador.h"

namespace arp
{
namespace
{
    float coefficient (double sampleRate, double seconds)
    {
        return (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
    }

    double noteHz (int midiNote) { return 440.0 * std::pow (2.0, (midiNote - 69) / 12.0); }

    // Gama de notas procuradas: do Mi grave da guitarra (E2) ao Mi da 3.ª oitava acima (E6).
    constexpr int lowestNote = 40, highestNote = 88;
    constexpr int harmonics = 6;
    constexpr int maxNotes = 6;

    constexpr double captureDelaySeconds = 0.10;    // fugir ao ruído da palheta
    constexpr double captureSeconds      = 0.15;    // janela de análise
    constexpr float minChordScore = 0.6f;
}

// --- Nomes ---

juce::String noteName (int midiNote, bool withOctave)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int pc = ((midiNote % 12) + 12) % 12;
    juce::String s (names[pc]);
    if (withOctave)
        s << (midiNote / 12 - 1);
    return s;
}

const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> types = {
        { "",     { 0, 4, 7 } },        // maior
        { "m",    { 0, 3, 7 } },        // menor
        { "7",    { 0, 4, 7, 10 } },    // sétima (dominante)
        { "maj7", { 0, 4, 7, 11 } },    // sétima maior
        { "m7",   { 0, 3, 7, 10 } },    // menor com sétima
        { "sus4", { 0, 5, 7 } },
        { "sus2", { 0, 2, 7 } },
        { "dim",  { 0, 3, 6 } },
        { "5",    { 0, 7 } },           // power chord
    };
    return types;
}

juce::String Chord::getName() const
{
    if (! isValid())
        return "?";
    return noteName (root, false) + chordTypes()[(size_t) type].suffix;
}

// --- Ataques ---

void OnsetDetector::prepare (double sampleRate)
{
    fastAttack  = coefficient (sampleRate, 0.001);
    fastRelease = coefficient (sampleRate, 0.030);
    slowAttack  = coefficient (sampleRate, 0.150);
    slowRelease = coefficient (sampleRate, 0.500);
    holdoffLength = (int) (0.12 * sampleRate);   // no máximo um ataque a cada 120 ms
    reset();
}

void OnsetDetector::reset()
{
    fast = slow = peak = 0.0f;
    holdoff = 0;
    armed = true;
}

bool OnsetDetector::process (float x)
{
    const float a = std::abs (x);
    fast += (a > fast ? fastAttack : fastRelease) * (a - fast);
    slow += (fast > slow ? slowAttack : slowRelease) * (fast - slow);

    // Depois de um ataque, só aceita outro quando o volume tiver descido abaixo de 60 % do pico.
    // Sem isto, o envelope lento ainda a subir dava um falso 2.º ataque uns 120 ms depois.
    peak = juce::jmax (peak, fast);
    if (! armed && fast < 0.6f * peak)
        armed = true;

    if (holdoff > 0)
    {
        --holdoff;
        return false;
    }

    // Ataque: o volume está acima de -40 dBFS e subiu de repente (mais de 1,5x o envelope lento).
    if (armed && fast > 0.01f && fast > slow * 1.5f)
    {
        holdoff = holdoffLength;
        armed = false;
        peak = fast;
        return true;
    }
    return false;
}

// --- Acorde ---

ChordDetector::ChordDetector()
{
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    spectrum.assign ((size_t) fftSize / 2 + 1, 0.0f);
}

void ChordDetector::prepare (double sampleRate)
{
    rate = sampleRate;
}

float ChordDetector::peakAround (double hz) const
{
    const double bin = hz * fftSize / rate;
    const int centre = (int) std::round (bin);
    const int width = juce::jmax (1, (int) std::round (bin * 0.015));   // ±1,5 % (um quarto de tom)
    float m = 0.0f;
    for (int k = centre - width; k <= centre + width; ++k)
        if (k > 0 && k < (int) spectrum.size())
            m = juce::jmax (m, spectrum[(size_t) k]);
    return m;
}

void ChordDetector::removeHarmonics (int midiNote)
{
    // Só até ao 4.º harmónico, e sem os apagar de todo: os harmónicos mais altos coincidem
    // muitas vezes com os de outras notas do acorde (o 5.º do Mi grave, 412 Hz, cai em cima
    // do 2.º do Sol#, 415 Hz), e apagá-los fazia desaparecer a terça do acorde.
    const double f0 = noteHz (midiNote);
    for (int h = 1; h <= 4; ++h)
    {
        const double bin = f0 * h * fftSize / rate;
        const int centre = (int) std::round (bin);
        const int width = juce::jmax (1, (int) std::round (bin * 0.015)) + 1;
        const float keep = h <= 2 ? 0.25f : 0.5f;
        for (int k = centre - width; k <= centre + width; ++k)
            if (k > 0 && k < (int) spectrum.size())
                spectrum[(size_t) k] *= keep;
    }
}

Chord ChordDetector::analyse (const float* samples, int numSamples)
{
    const int n = juce::jmin (numSamples, fftSize);
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float hann = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1));
        fftData[(size_t) i] = samples[i] * hann;
    }
    fft.performFrequencyOnlyForwardTransform (fftData.data());
    std::copy (fftData.begin(), fftData.begin() + (long) spectrum.size(), spectrum.begin());

    const float globalMax = *std::max_element (spectrum.begin(), spectrum.end());
    chroma.fill (0.0f);
    Chord result;
    if (globalMax <= 1.0e-6f)
        return result;

    // Escolhe as notas uma a uma: a de maior saliência (fundamental + harmónicos), depois
    // retira os harmónicos dela para não serem confundidos com notas que não foram tocadas.
    std::array<int, maxNotes> picked {};
    int numPicked = 0;
    float first = 0.0f;
    for (int iteration = 0; iteration < maxNotes; ++iteration)
    {
        int bestNote = -1;
        float best = 0.0f;
        for (int note = lowestNote; note <= highestNote; ++note)
        {
            const double f0 = noteHz (note);
            float s = 0.0f, w = 1.0f;
            for (int h = 1; h <= harmonics && f0 * h < 5000.0; ++h, w *= 0.8f)
                s += w * peakAround (f0 * h);

            // Uma nota sem fundamental quase nunca foi tocada (é só um "eco" dos harmónicos).
            if (peakAround (f0) < 0.05f * globalMax)
                s *= 0.3f;

            if (s > best)
            {
                best = s;
                bestNote = note;
            }
        }

        if (bestNote < 0 || (iteration > 0 && best < 0.15f * first))
            break;
        if (iteration == 0)
            first = best;

        picked[(size_t) numPicked++] = bestNote;
        chroma[(size_t) (bestNote % 12)] += best;
        removeHarmonics (bestNote);
    }

    // Compara o chromagram com os modelos de acordes (semelhança de cosseno).
    float norm = 0.0f;
    for (float c : chroma)
        norm += c * c;
    norm = std::sqrt (norm);
    if (norm <= 0.0f)
        return result;

    int lowest = 1000;
    for (int i = 0; i < numPicked; ++i)
        lowest = juce::jmin (lowest, picked[(size_t) i]);

    const auto& types = chordTypes();
    float bestScore = -1.0f;
    for (int root = 0; root < 12; ++root)
        for (size_t t = 0; t < types.size(); ++t)
        {
            const auto& iv = types[t].intervals;
            float dot = 0.0f;
            for (int i : iv)
                dot += chroma[(size_t) ((root + i) % 12)];
            float score = dot / (norm * std::sqrt ((float) iv.size()));
            if (iv.size() > 3)
                score -= 0.03f;   // a igualdade, prefere a tríade às tétrades
            if (iv.size() < 3)
                score -= 0.05f;   // e só escolhe o power chord quando a terça falta mesmo
            if (lowest % 12 == root)
                score += 0.05f;                                // o baixo é muitas vezes a tónica
            if (score > bestScore)
            {
                bestScore = score;
                result.root = root;
                result.type = (int) t;
            }
        }
    result.score = juce::jlimit (0.0f, 1.0f, bestScore);

    // Nota mais grave que pertence ao acorde (o baixo); se não houver, a tónica na 3.ª oitava.
    const auto& iv = types[(size_t) result.type].intervals;
    auto inChord = [&] (int note)
    {
        const int rel = ((note % 12) - result.root + 12) % 12;
        return std::find (iv.begin(), iv.end(), rel) != iv.end();
    };
    result.bassNote = 48 + result.root;
    for (int i = 0, found = 1000; i < numPicked; ++i)
        if (inChord (picked[(size_t) i]) && picked[(size_t) i] < found)
            result.bassNote = found = picked[(size_t) i];

    // Notas do arpejo, da mais grave para a mais aguda, a partir do baixo, e a primeira
    // outra vez uma oitava acima no topo (por exemplo A2 C3 E3 A3).
    const int rootBelow = result.bassNote - ((result.bassNote % 12) - result.root + 12) % 12;
    for (int octave = 0; octave < 3 && result.numNotes < (int) iv.size(); ++octave)
        for (int i : iv)
        {
            const int note = rootBelow + i + 12 * octave;
            if (note >= result.bassNote && result.numNotes < (int) iv.size())
                result.notes[(size_t) result.numNotes++] = note;
        }
    result.notes[(size_t) result.numNotes] = result.notes[0] + 12;
    ++result.numNotes;
    return result;
}

// --- Arpejador ---

void Arpeggiator::prepare (double sampleRate, int)
{
    rate = sampleRate;
    onsets.prepare (sampleRate);
    detector.prepare (sampleRate);
    capture.assign ((size_t) (captureSeconds * sampleRate), 0.0f);
    decay = (float) std::exp (-1.0 / (0.35 * sampleRate));      // cada nota decai em ~0,35 s
    attackStep = (float) (1.0 / (0.003 * sampleRate));         // e entra em 3 ms, sem estalo
    releaseCoef = (float) std::exp (-1.0 / (0.015 * sampleRate));   // e acaba em ~15 ms depois da duração
    for (auto& v : voices)
        v = {};
    state = State::off;
    source = TempoSource::attacks;
    numAttacks = 0;
    numTaps = 0;
    numPendingTaps = 0;
    captureStart = -1;
    midiNoteOn = -1;
    chord = {};
    now = 0;
    publish();
}

void Arpeggiator::startCapture (juce::int64 when)
{
    captureStart = when;
    captured = 0;
}

void Arpeggiator::tap (int offsetInBlock)
{
    if (numPendingTaps < (int) pendingTaps.size())
        pendingTaps[(size_t) numPendingTaps++] = juce::jmax (0, offsetInBlock);
}

void Arpeggiator::onTap (juce::int64 when)
{
    if (source == TempoSource::host)
        return;   // o anfitrião manda no andamento

    // Mais de 2 s sem batidas: recomeça a contagem.
    if (numTaps > 0 && when - tapTimes[(size_t) numTaps - 1] > (juce::int64) (2.0 * rate))
        numTaps = 0;
    if (numTaps == (int) tapTimes.size())
    {
        for (size_t i = 1; i < tapTimes.size(); ++i)
            tapTimes[i - 1] = tapTimes[i];
        --numTaps;
    }
    tapTimes[(size_t) numTaps++] = when;
    if (numTaps < 2)
        return;

    const double interval = (double) (tapTimes[(size_t) numTaps - 1] - tapTimes[0]) / (numTaps - 1);
    const double bpm = 60.0 * rate / interval;
    if (bpm < 40.0 || bpm > 240.0)
    {
        tapTimes[0] = when;
        numTaps = 1;
        return;
    }

    beatSamples = interval;
    source = TempoSource::tap;
    ++uiTaps;

    // A batida também acerta o tempo: o passo seguinte cai nela.
    if (state == State::playing)
    {
        nextStep = (double) when;
        oddStep = false;
    }
    else if (state == State::listening && chord.isValid())
    {
        state = State::playing;
        step = 0;
        nextStep = (double) when;
        oddStep = false;
    }
}

void Arpeggiator::onAttack (juce::int64 when)
{
    if (state == State::playing)
    {
        // A tocar: um ataque novo pode ser um acorde novo. Analisa outra vez; o andamento mantém-se.
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));
        return;
    }

    if (tempoIsFixed())
    {
        // O andamento já é conhecido (Tap ou anfitrião): basta um ataque para o acorde.
        chord = {};
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));
        state = State::playing;
        step = 0;
        nextStep = (double) when + beatSamples;
        oddStep = false;
        return;
    }

    // À escuta: se passaram mais de 2 s desde o último ataque, recomeça a contagem.
    if (numAttacks > 0 && when - attackTimes[(size_t) numAttacks - 1] > (juce::int64) (2.0 * rate))
        numAttacks = 0;

    // Menos de 0,25 s depois do anterior (mais de 240 BPM): não é um tempo, é o volume do acorde
    // a oscilar (as notas fazem batimentos). Não conta.
    if (numAttacks > 0 && when - attackTimes[(size_t) numAttacks - 1] < (juce::int64) (0.25 * rate))
        return;

    if (numAttacks == 0)
    {
        chord = {};
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));   // acorde: perto do 1.º ataque
    }
    attackTimes[(size_t) numAttacks++] = when;

    if (numAttacks < attacksNeeded)
        return;

    // Os intervalos entre ataques seguidos: o andamento é a média deles.
    double shortest = 1.0e30, longest = 0.0, sum = 0.0;
    for (int k = 1; k < numAttacks; ++k)
    {
        const double interval = (double) (attackTimes[(size_t) k] - attackTimes[(size_t) k - 1]);
        shortest = juce::jmin (shortest, interval);
        longest = juce::jmax (longest, interval);
        sum += interval;
    }

    // Intervalos muito diferentes: provavelmente um ataque a mais. Esquece o mais antigo e
    // espera por outro (com 2 ataques só há um intervalo e isto nunca acontece).
    if (longest - shortest > 0.35 * longest)
    {
        for (int k = 1; k < numAttacks; ++k)
            attackTimes[(size_t) k - 1] = attackTimes[(size_t) k];
        --numAttacks;
        return;
    }

    beatSamples = sum / (double) (numAttacks - 1);
    const double bpm = 60.0 * rate / beatSamples;
    if (bpm < 40.0 || bpm > 240.0)
    {
        attackTimes[0] = when;
        numAttacks = 1;
        return;
    }

    // Começa no tempo seguinte, alinhado com os ataques.
    state = State::playing;
    step = 0;
    nextStep = (double) when + beatSamples;
    oddStep = false;
}

int Arpeggiator::nextNote()
{
    const int k = chord.numNotes;
    const int s = step++;
    switch (pattern)
    {
        case Pattern::down:   return chord.notes[(size_t) (k - 1 - s % k)];
        case Pattern::upDown:
        {
            if (k < 2)
                return chord.notes[0];
            const int period = 2 * k - 2;   // sobe e desce sem repetir as pontas
            const int p = s % period;
            return chord.notes[(size_t) (p < k ? p : period - p)];
        }
        case Pattern::random:
        {
            // Uma nota do acorde ao acaso, sem repetir a anterior.
            int i = random.nextInt (k);
            if (k > 1 && i == lastRandom)
                i = (i + 1 + random.nextInt (k - 1)) % k;
            lastRandom = i;
            return chord.notes[(size_t) i];
        }
        case Pattern::twoOctaves:
        {
            // Sobe o acorde e depois o mesmo acorde uma oitava acima.
            const int p = s % (2 * k);
            return p < k ? chord.notes[(size_t) p] : juce::jmin (108, chord.notes[(size_t) (p - k)] + 12);
        }
        case Pattern::up:
        default:              return chord.notes[(size_t) (s % k)];
    }
}

void Arpeggiator::startStep (int offset, juce::MidiBuffer& midiOut, float)
{
    const int note = nextNote();
    const double stepLength = beatSamples / (double) stepsPerBeat;
    const int length = juce::jmax (1, (int) (gate * stepLength));   // a duração da nota

    if (midiNoteOn >= 0)
        midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), offset);
    midiOut.addEvent (juce::MidiMessage::noteOn (midiChannel, note, (juce::uint8) 100), offset);
    midiNoteOn = note;
    midiNoteOffAt = now + offset + length;

    auto& v = voices[(size_t) nextVoice];
    nextVoice = (nextVoice + 1) % (int) voices.size();
    v.phase = v.modPhase = 0.0;
    v.increment = juce::MathConstants<double>::twoPi * noteHz (note) / rate;
    v.env = 1.0f;
    v.attack = 0.0f;
    v.hold = length;
}

namespace
{
    // PolyBLEP (V. Välimäki e A. Huovilainen, 2007): ondas com saltos sem aliasing.
    float blep (double t, double dt)
    {
        if (t < dt)       { t /= dt;            return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
}

void Arpeggiator::stopNotes (juce::MidiBuffer& midiOut, int offset)
{
    if (midiNoteOn >= 0)
        midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), offset);
    midiOut.addEvent (juce::MidiMessage::allNotesOff (midiChannel), offset);
    midiNoteOn = -1;
}

void Arpeggiator::process (const float* in, float* out, int numSamples, juce::MidiBuffer& midiOut, const Settings& settings)
{
    pattern = settings.pattern;
    stepsPerBeat = juce::jlimit (1, 4, settings.stepsPerBeat);
    swing = (stepsPerBeat == 2 || stepsPerBeat == 4) ? juce::jlimit (0.0f, 1.0f, settings.swing) : 0.0f;
    gate = juce::jlimit (0.1f, 1.0f, settings.gate);
    wave = juce::jlimit (0, 3, settings.wave);
    toneCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 300.0 * std::pow (40.0, juce::jlimit (0.0f, 10.0f, settings.tone) / 10.0) / rate));
    attacksNeeded = juce::jlimit (2, maxAttacks, settings.attacksNeeded);
    if (numAttacks >= attacksNeeded && state != State::playing)
        numAttacks = 0;   // passou a precisar de menos ataques a meio da contagem: recomeça

    if (settings.hostBpm > 0.0)
    {
        beatSamples = 60.0 * rate / juce::jlimit (20.0, 400.0, settings.hostBpm);
        source = TempoSource::host;
    }
    else if (source == TempoSource::host)
    {
        // O anfitrião deixou de dar andamento: volta a ouvir os ataques.
        source = TempoSource::attacks;
        if (state == State::playing)
            state = State::listening;
        numAttacks = 0;
    }

    if (! settings.enabled && state != State::off)
    {
        stopNotes (midiOut, 0);
        state = State::off;
        numAttacks = 0;
        numTaps = 0;
        captureStart = -1;
        chord = {};
        if (source == TempoSource::tap)
            source = TempoSource::attacks;   // desligar esquece o andamento do Tap
    }
    else if (settings.enabled && state == State::off)
    {
        // Ligar põe o arpejador à escuta (dos ataques, ou de um só se o andamento já é conhecido).
        state = State::listening;
        numAttacks = 0;
        captureStart = -1;
        chord = {};
        onsets.reset();
    }

    int tapIndex = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const juce::int64 t = now + i;

        while (tapIndex < numPendingTaps && pendingTaps[(size_t) tapIndex] <= i)
        {
            onTap (t);
            ++tapIndex;
        }

        if (state != State::off && onsets.process (in[i]))
            onAttack (t);

        // Captura e análise do acorde.
        if (captureStart >= 0 && t >= captureStart)
        {
            capture[(size_t) captured++] = in[i];
            if (captured == (int) capture.size())
            {
                const auto found = detector.analyse (capture.data(), captured);
                const bool different = ! chord.isValid() || found.root != chord.root || found.type != chord.type;
                if (found.isValid() && found.score >= minChordScore && different)
                    chord = found;
                captureStart = -1;
            }
        }

        if (midiNoteOn >= 0 && t >= midiNoteOffAt)
        {
            midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), i);
            midiNoteOn = -1;
        }

        // Swing: as notas "pares" (a 2.ª de cada par) entram mais tarde, até 1/3 do passo.
        const double stepLength = beatSamples / (double) stepsPerBeat;
        const double swingDelay = oddStep ? swing * stepLength / 3.0 : 0.0;
        if (state == State::playing && (double) t >= nextStep + swingDelay)
        {
            if (chord.isValid())
                startStep (i, midiOut, settings.synthGain);
            nextStep += stepLength;   // o andamento pode ter mudado neste bloco
            oddStep = ! oddStep;
        }

        // Sintetizador: cada nota com a sua onda, que decai; depois da duração, acaba depressa.
        float s = 0.0f;
        for (auto& v : voices)
        {
            if (v.env < 1.0e-4f)
                continue;
            v.attack = juce::jmin (1.0f, v.attack + attackStep);
            const double p = v.phase, twoPi = juce::MathConstants<double>::twoPi;
            const double norm = p / twoPi, dt = v.increment / twoPi;
            float w;
            switch (wave)
            {
                case 1:   // quadrada
                    w = 0.5f * ((norm < 0.5 ? 1.0f : -1.0f) + blep (norm, dt) - blep (std::fmod (norm + 0.5, 1.0), dt));
                    break;
                case 2:   // dente de serra
                    w = 0.55f * ((float) (2.0 * norm - 1.0) - blep (norm, dt));
                    break;
                case 3:   // sino: modulação de frequência (a modulação diminui com a nota)
                    w = 0.9f * (float) std::sin (p + 2.2 * v.env * std::sin (v.modPhase));
                    v.modPhase += v.increment * 3.5;
                    if (v.modPhase > twoPi) v.modPhase -= twoPi;
                    break;
                default:  // pluck: fundamental + 2 harmónicos
                    w = (float) (std::sin (p) + 0.3 * std::sin (2.0 * p) + 0.1 * std::sin (3.0 * p));
                    break;
            }
            s += v.env * v.attack * w;
            v.phase += v.increment;
            if (v.phase > twoPi)
                v.phase -= twoPi;
            v.env *= decay;
            if (v.hold > 0)
                --v.hold;
            else
                v.env *= releaseCoef;
        }
        toneState += toneCoef * (s - toneState);   // Tom: o brilho do som
        out[i] += toneState * settings.synthGain * 0.25f;
    }

    // Batidas para lá do fim do bloco contam na última amostra.
    for (; tapIndex < numPendingTaps; ++tapIndex)
        onTap (now + numSamples - 1);
    numPendingTaps = 0;

    now += numSamples;
    publish();
}

void Arpeggiator::publish()
{
    uiState = (int) state;
    uiAttacks = numAttacks;
    uiAttacksNeeded = attacksNeeded;
    uiSource = (int) source;
    const bool tempoKnown = state == State::playing || tempoIsFixed();
    uiBpm = tempoKnown && beatSamples > 0.0 ? (float) (60.0 * rate / beatSamples) : 0.0f;
    uiRoot = chord.root;
    uiType = chord.type;
    uiBass = chord.bassNote;
    uiNumNotes = chord.numNotes;
    for (size_t i = 0; i < uiNotes.size(); ++i)
        uiNotes[i] = chord.notes[i];
}

Arpeggiator::Status Arpeggiator::getStatus() const
{
    Status s;
    s.state = (State) uiState.load();
    s.attacks = uiAttacks;
    s.attacksNeeded = uiAttacksNeeded;
    s.bpm = uiBpm;
    s.taps = uiTaps;
    s.source = (TempoSource) uiSource.load();
    s.chord.root = uiRoot;
    s.chord.type = uiType;
    s.chord.bassNote = uiBass;
    s.chord.numNotes = uiNumNotes;
    for (size_t i = 0; i < uiNotes.size(); ++i)
        s.chord.notes[i] = uiNotes[i];
    return s;
}
}
