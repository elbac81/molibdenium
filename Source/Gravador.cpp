#include "Gravador.h"

Recorder::Recorder() = default;

Recorder::~Recorder()
{
    stop();
    thread.stopThread (2000);
}

juce::File Recorder::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Guitar for Idiots").getChildFile ("Gravacoes");
}

std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> Recorder::open (const juce::File& file, double sampleRate, int channels)
{
    file.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (file);
    if (! stream->openedOk())
        return nullptr;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sampleRate, (unsigned int) channels, 24, {}, 0));
    if (writer == nullptr)
        return nullptr;
    stream.release();   // agora pertence ao writer

    // Fila de ~1,4 s a 48 kHz: chega para o disco nunca atrasar o áudio.
    return std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), thread, 65536);
}

bool Recorder::start (const juce::File& folder, double sampleRate, int outputChannels, juce::String& error)
{
    stop();
    if (! folder.createDirectory())
    {
        error = juce::String::fromUTF8 ("Não deu para criar a pasta ") + folder.getFullPathName();
        return false;
    }
    if (! thread.isThreadRunning())
        thread.startThread();

    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
    const auto diFile = folder.getChildFile (stamp + " DI.wav");
    const auto outFile = folder.getChildFile (stamp + " Som.wav");
    outChannels = juce::jlimit (1, 2, outputChannels);

    auto di = open (diFile, sampleRate, 1);
    auto out = open (outFile, sampleRate, outChannels);
    if (di == nullptr || out == nullptr)
    {
        error = juce::String::fromUTF8 ("Não deu para criar os ficheiros em ") + folder.getFullPathName();
        return false;
    }

    rate = sampleRate;
    written = 0;
    seconds = 0.0;
    lastDi = diFile;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        diWriter = std::move (di);
        outWriter = std::move (out);
    }
    recording = true;
    return true;
}

void Recorder::stop()
{
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> di, out;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        std::swap (di, diWriter);
        std::swap (out, outWriter);
    }
    recording = false;
    // Destruir os ThreadedWriter escreve o que falta na fila e fecha os ficheiros.
}

void Recorder::write (const float* di, const juce::AudioBuffer<float>& output, int n)
{
    if (! recording.load (std::memory_order_relaxed))
        return;
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || diWriter == nullptr || outWriter == nullptr)
        return;

    const float* diChannels[] = { di };
    diWriter->write (diChannels, n);

    const float* outChannelPtrs[2] = { output.getReadPointer (0),
                                       output.getReadPointer (juce::jmin (1, output.getNumChannels() - 1)) };
    outWriter->write (outChannelPtrs, n);

    written += n;
    seconds = (double) written / rate;
}
