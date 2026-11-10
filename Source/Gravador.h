#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>

// Gravador: grava ao mesmo tempo a guitarra crua (DI, mono) e o som processado (estéreo)
// em dois .wav de 24 bits, em Documentos\Guitar for Idiots\Gravacoes.
// A DI serve para voltar a passar a mesma interpretação pela cadeia com outras regulações
// (BactoneTeste.exe --processa), sem ter de tocar outra vez.
// A thread de áudio só põe as amostras numa fila (ThreadedWriter do JUCE); uma thread própria
// escreve no disco.
class Recorder
{
public:
    Recorder();
    ~Recorder();

    static juce::File defaultFolder();

    // Chamar fora da thread de áudio.
    bool start (const juce::File& folder, double sampleRate, int outputChannels, juce::String& error);
    void stop();
    bool isRecording() const { return recording.load(); }
    double getSeconds() const { return seconds.load(); }
    juce::File getLastDiFile() const { return lastDi; }

    // Thread de áudio. Nunca espera: se o gravador estiver a ser trocado, perde-se este bloco.
    void write (const float* di, const juce::AudioBuffer<float>& output, int numSamples);

private:
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> open (const juce::File& file, double sampleRate, int channels);

    juce::TimeSliceThread thread { "Gravador" };
    juce::SpinLock lock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> diWriter, outWriter;
    std::atomic<bool> recording { false };
    std::atomic<double> seconds { 0.0 };
    double rate = 48000.0;
    juce::int64 written = 0;
    int outChannels = 2;
    juce::File lastDi;
};
