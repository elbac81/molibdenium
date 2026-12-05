#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <map>
#include <set>
#include "PresetManager.h"
#include "Biblioteca.h"
#include "Arpejador.h"
#include "Pedais.h"
#include "AmpNativo.h"
#include "ColunaNativa.h"
#include "Reverb.h"
#include "Delay.h"
#include "Afinador.h"
#include "Looper.h"
#include "Gravador.h"
#include "Sintetizador.h"
#include "Lingua.h"

class NamModel;

// Cadeia:
//   Pedais (mono): noise gate (ouve aqui, corta à saída do amp) -> compressor -> wah (pedal de expressão) -> octaver -> fuzz -> overdrive -> boost
//                  -> phaser -> univibe -> auto-wah -> pitch
//   Amp    (mono): entrada -> amp do canal (Clean / Crunch / Lead): o modelo NAM do canal
//                    -> equalizador graves/médios/agudos -> EQ gráfico -> a IR de cabine do canal.
//                    Um canal sem modelo deixa passar a guitarra direta (DI): sem Gain, graves/
//                    médios/agudos nem IR (o EQ gráfico continua).
// -> master -> EQ paramétrico -> chorus -> tremolo -> flanger -> slicer -> pedal de volume -> arpejador -> looper
//   Efeitos:       delay (mono, as repetições continuam ao desligar; vozes em fx::DelayVoz) -> reverb (estéreo;
//                  Sala, Plate e Hall em fx::ReverbAlgoritmico, a Mola em fx::SpringReverb)
//   Afinador: ouve a guitarra crua e, ligado, silencia a saída.
class BactoneProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    BactoneProcessor();
    ~BactoneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // O produto chama-se Tonedraw (antes Bactone, Guitar for Idiots e Molibdenium). Os nomes internos do código e o tipo
    // do estado guardado ("Bactone") ficam iguais, para os presets e estados antigos continuarem a abrir.
    const juce::String getName() const override { return productName; }
    static constexpr const char* productName = "Tonedraw";
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }   // as notas do arpejador
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // v0.47: os botões dos pedais que começam a meio do curso, e o valor de origem que tinham antes
    // (os presets e estados de antes que não os guardaram ficam com ele: soam igual).
    static const std::set<juce::String>& botoesAMeio();
    static const std::map<juce::String, float>& valoresDeAntes();
    static std::map<juce::String, float>& valoresDeAntesMutavel();
    static constexpr const char* marcaBotoesAMeio = "botoesAMeio";
    // Só para os testes: os valores de origem de antes (os testes de som foram afinados com eles).
    static inline bool botoesComoAntes = false;
    // v0.49: o Fuzz saiu por agora (pedido do utilizador): não aparece nas filas nem nos menus e
    // não processa, mas o código fica para voltar. Os testes ligam-no para os testes de som dele.
    static inline bool fuzzDisponivel = false;
    static bool pedalDisponivel (const juce::String& id) { return fuzzDisponivel || id != "FUZZ"; }
    void botoesAMeioNoPrograma (juce::ValueTree& tree);
    // Os parâmetros. Os nomes (o que o programa de gravação mostra) ficam na língua dada, que é a
    // escolhida quando o processador se constrói (trocar de língua só lhes chega ao reabrir); os
    // ids não mudam, e é por eles que os presets, o MIDI e as automações se guardam. As opções
    // das listas acompanham a língua de agora. nomesPt (se o houver) recebe id -> nome português.
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (lingua::Lingua,
                                                                             std::map<juce::String, juce::String>* nomesPt = nullptr);
    // O nome de um parâmetro na língua de agora (para o menu do MIDI learn); vazio se não existe.
    static juce::String parameterName (const juce::String& paramId);
    static const juce::StringArray ampNames;

    // Modelos NAM e IR de cabine, um de cada por canal (0 = Clean, 1 = Crunch, 2 = Lead).
    // Chamar fora da thread de áudio.
    static constexpr int numAmps = 3;

    // Cabine por resposta de impulso, uma por canal.
    bool loadImpulseResponse (int amp, const juce::File& file);
    void clearImpulseResponse (int amp);
    juce::String getImpulseResponseName (int amp) const;
    juce::File getImpulseResponseFile (int amp) const;   // vazio se o canal não tem IR

    bool loadNamModel (int amp, const juce::File& file, juce::String& error);
    void clearNamModel (int amp);
    juce::String getNamModelName (int amp) const;
    // O modelo que o canal tinha antes do de agora (vazio se nunca trocou): para comparar dois (A/B).
    juce::File getPreviousNamModelFile (int amp) const;
    juce::File getNamModelFile (int amp) const;   // vazio sem modelo (o canal passa a guitarra direta)
    // > 0: o modelo do canal foi treinado a outra taxa e corre a esta, reamostrado; 0: não.
    double getNamResampleRate (int amp) const;

    // O amp nativo (AmpNativo.h): em cada canal, em vez do modelo NAM. Escolher um modelo NAM ou
    // "sem modelo" desliga-o; o modelo do canal fica carregado e volta ao desligar o nativo. Guarda-se
    // no estado e nos presets ("nativo0..2"); nunca liga sozinho.
    void setNativeAmp (int amp, bool on);
    bool isNativeAmp (int amp) const { return amp >= 0 && amp < numAmps && nativoQuer[(size_t) amp].load(); }
    // A variação do amp nativo de cada canal (0 = A, a de origem; 1 = B; ver ampnativo::Amp). Como o
    // "nativoN": no estado e nos presets ("nativoVar0..2"), não é parâmetro; trocar a tocar cruza os dois.
    void setNativeVariant (int amp, int variante);
    int getNativeVariant (int amp) const { return amp >= 0 && amp < numAmps ? varQuer[(size_t) amp].load() : 0; }

    // Calibração da entrada dos modelos NAM. Com o nível da placa de som (os dBu que dão 0 dBFS,
    // vem na ficha técnica) e o nível com que cada modelo foi captado ("input_level_dbu"), o
    // modelo recebe da guitarra o mesmo nível que o amplificador a sério recebia, e o Gain fica
    // como ajuste por cima. É da placa, não do som: não vai nos presets, fica num ficheiro na
    // pasta do utilizador (os testes usam outro, com setCalibrationFile).
    void setInputCalibration (bool on, double interfaceDbu);   // e guarda-a
    bool isInputCalibrationOn() const { return calibrationOn.load(); }
    double getInterfaceDbu() const { return interfaceDbu.load(); }
    void setCalibrationFile (const juce::File& file);   // e lê-o
    static juce::File defaultCalibrationFile();
    double getNamInputLevel (int amp) const;      // dBu a 0 dBFS; NaN sem modelo ou se o modelo não diz
    double getNamCalibrationDb (int amp) const;   // o que a calibração junta à entrada do modelo (0 se não se aplica)
    double getCurrentSampleRate() const { return currentSampleRate; }

    // A cabine do modelo NAM de cada canal (ver Biblioteca.h). Num canal com a cabine já no
    // modelo, a IR do canal não se aplica: ficava cabine dupla.
    biblioteca::Cabine getNamCabinet (int amp) const;
    bool cabinetSkipped (int amp) const { return getNamCabinet (amp) == biblioteca::Cabine::incluida; }
    void refreshNamCabinets();   // depois de o utilizador dizer se um modelo tem cabine

    // A coluna nativa de cada canal (ColunaNativa.h): em vez da IR, uma coluna modelada com 1 a 3
    // micros. Guarda-se no estado e nos presets ("colunaN", ausente = a IR, como antes); um canal com
    // ela deixa de precisar de IR. Chamar fora da thread de áudio (calcula os filtros).
    void setColunaNativa (int amp, const colunanativa::Ajustes&);
    colunanativa::Ajustes getColunaNativa (int amp) const;
    bool isColunaNativa (int amp) const { return amp >= 0 && amp < numAmps && colunaQuer[(size_t) amp].load(); }

    // Arpejador (ver Arpejador.h).
    static const juce::StringArray arpPatternNames, arpDivisionNames, arpAttackNames;   // arp_attacks: escolha 0 = 2 ataques
    arp::Arpeggiator::Status getArpStatus() const { return arpeggiator.getStatus(); }
    void tapTempo() { ++uiTaps; }   // botão Tap da interface (qualquer thread)
    void applyPendingNow() { handleUpdateNowIfNeeded(); }   // para os testes: o que espera pela thread da interface

    // Afinador: chamar da interface (não da thread de áudio).
    // Lá de referência: 430 a 450 Hz (a escolha 10 é 440 Hz). Afinação: ver tuner::tuningNames.
    tuner::Reading readTuner()
    {
        return pitchTracker.analyse (430.0f + params.getRawParameterValue ("tuner_ref")->load(),
                                     (int) params.getRawParameterValue ("tuner_tuning")->load());
    }
    static juce::StringArray tunerRefNames()
    {
        juce::StringArray names;
        for (int hz = 430; hz <= 450; ++hz)
            names.add (juce::String::fromUTF8 ("Lá ") + juce::String (hz) + " Hz");
        return names;
    }

    // Looper (qualquer thread) e gravador (fora da thread de áudio).
    loop::Looper looper;
    Recorder recorder;
    bool startRecording (juce::String& error) { return recorder.start (Recorder::defaultFolder(), currentSampleRate, 2, error); }
    float getCompressorReductionDb() const { return compressor.getGainReductionDb(); }
    float getDelayMs() const { return currentDelayMs.load(); }   // o tempo do delay agora (com a sincronia)
    // As teclas do octaver de segurar (ligadas só enquanto se carrega; ver isHeldKey).
    bool teclaDeSegurar (const juce::AudioProcessorParameter& p) const { return isHeldKey (p); }
    float getTremoloHz() const { return currentTremoloHz.load(); }   // a velocidade do tremolo agora (com a sincronia)

    // Medidor de saída (interface): o pico desde a última leitura e quantos blocos foram limitados.
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    float takeOutputPeakL() { return outputPeakL.exchange (0.0f); }   // cada canal (o Output do ecrã novo)
    float takeOutputPeakR() { return outputPeakR.exchange (0.0f); }
    int takeLimiterHits() { return limiterHits.exchange (0); }
    // Quantos blocos tiveram NaN ou infinitos à saída (postos a zero; ver o limitador).
    int getSaidasEstragadas() const { return saidasEstragadas.load(); }

    // Medidor de entrada (interface): o pico da guitarra tal como chega da placa de som (antes
    // do botão Entrada) e quantos blocos chegaram perto de 0 dBFS, onde a placa pode saturar.
    float takeInputPeak() { return inputPeak.exchange (0.0f); }
    int takeInputClips() { return inputClips.exchange (0); }
    static constexpr float inputClipLevel = 0.944f;   // -0,5 dBFS

    // Sintetizador de guitarra (ver Sintetizador.h): "Antes do amp" passa pelo amp como um
    // pedal; "Ao lado do amp" junta-se limpo ao som do amp, depois da cabine.
    static const std::array<const char*, 5> graphicEqIds, graphicEqNames;      // EQ gráfico, modo de 5 bandas
    static const std::array<const char*, 10> graphicEq10Ids, graphicEq10Names; // e o de 10 ("geq_bands")
    static const std::array<const char*, 7> graphicEq7Ids, graphicEq7Names;     // e o de 7 (v0.49)
    // O fader b do modo (0 = 5 bandas, 1 = 10, 2 = 7) e o seu nome.
    static const char* eqBandaId (int modo, int b) { return modo == 1 ? graphicEq10Ids[(size_t) b] : modo == 2 ? graphicEq7Ids[(size_t) b] : graphicEqIds[(size_t) b]; }
    static const char* eqBandaNome (int modo, int b) { return modo == 1 ? graphicEq10Names[(size_t) b] : modo == 2 ? graphicEq7Names[(size_t) b] : graphicEqNames[(size_t) b]; }
    // v0.49: só o de 7 bandas (o Seven Sisters). O "geq_bands" fica para os presets antigos, que
    // passam às 7 bandas ao carregar (PresetManager::sanitise).
    int eqModo() const { return 2; }
    static const juce::StringArray synthWaveNames, synthPosNames, octModeNames;   // octModeNames: os modos do Octaver
    static const juce::StringArray octKeyNames;   // as teclas de oitava do Octaver: Segurar ou Trinco
    float getSynthHz() const { return guitarSynth.getTrackedHz(); }
    // Calibrados nos testes com a guitarra sintética (com o amp interno, que já não existe):
    // só o sintetizador soava como o Clean.
    static constexpr float synthSideGain = 0.53f, synthPreGain = 0.55f;

    // Pedal de expressão.
    static const juce::StringArray exprModeNames;
    // Destinos do pedal no modo "Parâmetro": o pedal varre o parâmetro de Mínimo a Máximo.
    static const std::array<std::pair<const char*, const char*>, 10> exprTargets;
    enum class ExprMode { off = 0, volume = 1, wah = 2, parameter = 3 };

    // Botões por canal: com "per_channel" ligado, cada canal guarda o seu Gain, Graves, Médios,
    // Agudos e Master. Trocar de canal guarda os do canal que sai e repõe os do que entra.
    // Corre na thread da interface (o processador chama-a sozinho); público para os testes,
    // que não têm ciclo de mensagens.
    void syncChannelKnobs();
    static const std::array<const char*, 5> channelKnobIds;

    // MIDI (ver MidiMap.h). Públicos para os testes.
    void applyMidiCC (int controller, int value);
    void applyMidiNote (int note, int sampleOffset);

    // MIDI aprendido (clique direito num controlo da janela): qualquer CC, ou nota de pad, passa
    // a mexer nesse parâmetro e sobrepõe-se ao mapa fixo. CC: os botões rotativos e faders varrem
    // o controlo todo; num interruptor, cada carregadela alterna. Nota: alterna um interruptor
    // ou passa à opção seguinte de uma lista. Guarda-se num ficheiro próprio (vale para todos os
    // presets). A aprendizagem acontece quando a mensagem chega, na thread de áudio.
    void startMidiLearn (const juce::String& paramId);
    void cancelMidiLearn() { learnTarget = -1; }
    juce::String getMidiLearnTarget() const;                       // vazio se não estiver a aprender
    juce::StringArray describeMidiFor (const juce::String& paramId) const;   // por exemplo "CC 74", "Nota 36"
    void forgetMidiFor (const juce::String& paramId);
    void forgetAllMidi();
    bool hasLearnedMidi() const;
    void setMidiLearnFile (const juce::File& file);   // e lê-o
    bool saveMidiLearn() const;
    bool applyLearnedMidi (bool isNote, int number, int value);   // true = a mensagem foi usada
    static juce::File defaultMidiLearnFile();

    // Program Change (pedaleiras MIDI): muda de preset. O processBlock guarda o pedido e a thread
    // da interface carrega o preset (público para os testes, que não têm ciclo de mensagens).
    bool applyPendingProgramChange();

    // Preset modificado: o som mudou desde que o preset atual foi carregado ou guardado.
    bool isPresetModified() const;
    bool savePreset (const juce::String& name);   // guarda e passa a ser a referência
    void takePresetSnapshot();

    // Setlist (ver PresetManager): só na thread da interface. setlistGo/Step carregam o preset.
    juce::StringArray getSetlist() const { return setlist; }
    void setSetlist (const juce::StringArray& names);   // e grava
    void reloadSetlist();                                 // lê o ficheiro (outra pasta de presets)
    int getSetlistIndex() const { return setlistIndex; }
    bool setlistGo (int index);
    bool setlistStep (int delta);

    // A carga do áudio, para o cabeçalho do Palco: quanto do tempo de cada bloco o processamento
    // gasta (média e o pior desde a última leitura), quantos blocos passaram do tempo (cada um é
    // um estalido), a taxa de amostragem e o tamanho do último bloco.
    struct Carga { float media = 0.0f, pico = 0.0f; int estouros = 0; double taxa = 0.0; int bloco = 0; };
    Carga getCarga();   // lê e repõe o pico

    // Poupança de CPU (v0.34, para portáteis): uma preferência do programa (Estilo › Poupança de
    // CPU, guardada no Palco.json), não do preset. Ligada: a Qualidade do Overdrive e do Fuzz fica
    // em Normal e a Mola usa um tanque só (os dois lados iguais); a janela repinta a metade do
    // ritmo. Desligada, o som é o de sempre, amostra a amostra. Chamar da thread das mensagens.
    void setPoupanca (bool on);
    bool getPoupanca() const { return poupanca.load(); }

    // Compensar a latência do amp nativo (v0.43; desligada por omissão): uma preferência do programa,
    // como a calibração da entrada (um ficheiro na pasta do utilizador, lido ao arrancar, para o
    // anfitrião saber a latência mesmo com a janela fechada), não do preset. Ligada, a latência dita
    // ao anfitrião passa a contar sempre as amostras do amp nativo a 4x (6 a 48 kHz), com ou sem ele
    // nos canais e com ou sem a poupança de CPU; os caminhos mais rápidos (NAM sem reamostragem, a
    // guitarra direta, o nativo a 2x) esperam a diferença. Assim só muda quando se liga ou desliga
    // a opção, nunca ao trocar de canal ou de modelo. Chamar da thread das mensagens.
    void setNativeLatencyCompensation (bool on);   // e guarda-a
    bool getNativeLatencyCompensation() const { return compensaNativo.load(); }
    int getNativeLatency() const { return nativoLatencia.load(); }   // as amostras que a opção conta
    void setAudioSettingsFile (const juce::File& file);   // e lê-o (os testes usam outro)
    static juce::File defaultAudioSettingsFile();
    // Os testes põem aqui um ficheiro temporário antes de criar processadores: assim a escolha de quem
    // os corre (no ficheiro a sério) não lhes muda a latência.
    static juce::File& audioSettingsOverride() { static juce::File f; return f; }

    // Medir o ruído para o gate: ouve uns segundos sem tocar; takeLearnedNoise() devolve, uma vez,
    // o pico do ruído (dBFS, à entrada do gate). Ver fx::NoiseGate.
    void learnNoise (double seconds = 2.0) { gate.learn (seconds); }
    bool isLearningNoise() const { return gate.isLearning(); }
    std::optional<fx::NoiseGate::Medida> takeLearnedNoise() { return gate.takeLearned(); }
    // O piso de ruído que o gate aprendeu sozinho (dBFS, NaN enquanto não sabe) e o limiar com
    // que está a abrir (com o Auto, o maior entre o botão e o do piso).
    float gateNoiseFloorDb() const { return gate.noiseFloorDb(); }
    float gateEffectiveThresholdDb() const { return gate.effectiveThresholdDb(); }
    bool applyPendingSetlistStep();

    // Volume das IR: cada uma é ajustada a esta energia (a de uma IR à taxa 'sampleRate'), seja
    // qual for o nível a que foi gravada. É a energia da antiga cabine simulada 4x12 (energia
    // vezes taxa de amostragem: 10 400), para as IR soarem como antes de ela sair.
    static double irReferenceEnergy (double sampleRate) { return 10400.0 / sampleRate; }
    static double impulseEnergy (const juce::AudioBuffer<float>& ir);

    // Desfazer / refazer mexidas nos controlos (a interface fecha cada gesto numa transação).
    juce::UndoManager undoManager;

    // Comparação A/B: dois sons para comparar; trocar guarda o atual e repõe o outro.
    // Na primeira troca, o B começa igual ao A. Carregar um preset esquece o outro som.
    void switchAB();
    int getABSlot() const { return abSlot; }

    juce::AudioProcessorValueTreeState params;
    PresetManager presets;

    // A ordem do som dos pedais (v0.29: arrastar um pedal no Palco muda-a). Em frente e no loop,
    // estes pedais por qualquer ordem (o EQ gráfico tem o seu "geq_pos"; o delay e o reverb,
    // estéreo, ficam no fim). Fica no estado e nos presets (propriedades "ordemFrente" e
    // "ordemLoop", só quando não é a de sempre, e "ordemV").
    // v0.34: qualquer destes pedais muda de cadeia (em frente <-> loop) e o som segue-o. Um pedal
    // mono no loop depois do chorus soma o estéreo do chorus (como num pedal a sério: ver o LEIA-ME).
    // Ecrã novo (v0.36): o Synth e o Arpeggiator passam a pedais da ordem (em frente, logo a seguir
    // ao compressor) e o Phaser e o Univibe passam para o loop (antes do chorus). Um estado ou um
    // preset de antes (sem "ordemV") abre com a ordem de antes (ver leOrdemDoEstado): soa igual.
    static const std::array<const char*, 9> pedaisFrente;   // pela ordem de sempre
    static const std::array<const char*, 7> pedaisLoop;     // os que se movem no loop, pela ordem de sempre
    static constexpr int numPedaisFrente = (int) std::tuple_size<std::remove_const_t<decltype (pedaisFrente)>>::value;
    static constexpr int numPedaisLoop = (int) std::tuple_size<std::remove_const_t<decltype (pedaisLoop)>>::value;
    static constexpr int numPedaisMoveis = numPedaisFrente + numPedaisLoop;   // índice: os da frente, depois os do loop
    static const juce::StringArray flangerSyncNames, slicerDivNames, slicerPatternNames;   // v0.34
    // 0: em frente, 1: no loop. Os ids da lista passam para essa cadeia (saem da outra); os que
    // faltam ficam onde estavam, e os que eram dela e não vêm na lista voltam ao fim da sua cadeia
    // de sempre (pela ordem de sempre). Ids desconhecidos ou repetidos não contam.
    void setPedalOrder (int cadeia, const juce::StringArray& ids);
    void setPedalOrders (const juce::StringArray& frente, const juce::StringArray& loop);   // as duas de uma vez
    juce::StringArray getPedalOrder (int cadeia) const;
    int getPedalChain (const juce::String& id) const;   // 0 em frente, 1 no loop, -1 se não é um destes
    static int defaultPedalChain (const juce::String& id);   // a cadeia de sempre (-1 se não é um destes)
    // Um pedal mono (os da frente de antes, o Phaser e o Univibe): no loop, depois do chorus ou do
    // flanger, soma o estéreo deles em mono (o Phaser e o Univibe só ligados). O Synth e o
    // Arpeggiator só juntam o seu som: não somam.
    static bool pedalMono (const juce::String& id);
    // O parâmetro que liga e desliga cada pedal ("comp_on"...; também "EQ", "DELAY" e "REVERB");
    // nullptr se não é um pedal das filas.
    static const char* pedalOnParam (const juce::String& id);

    // Os pedais que estão nas filas do ecrã (v0.36): até maxNaFila por fila; os outros esperam fora
    // (desligados) e voltam com o «+». Vai no estado e nos presets (propriedade "naFila"), com a
    // ordem: um patch guarda os pedais e o sítio de cada um. Os ids são os da ordem e mais "EQ"
    // (o EQ gráfico, na fila do seu "geq_pos"), "DELAY" e "REVERB" (no fim do loop).
    static constexpr int maxNaFila = 5;
    static const juce::StringArray& pedaisDasFilas();   // todos, pela ordem de sempre
    // A fila de um pedal: 0 em frente, 1 no loop (o EQ: em frente só com "geq_pos" Frente).
    int filaDe (const juce::String& id) const;
    // Os pedais à vista na fila, pela ordem do som: os escolhidos e, sempre, os que estão ligados
    // (um preset antigo com mais de maxNaFila ligados numa fila mostra-os todos: nenhum som se esconde).
    juce::StringArray getNaFila (int fila) const;
    bool estaNaFila (const juce::String& id) const;   // escolhido (sem contar os ligados de fora)
    void setNaFila (const juce::String& id, bool naFila);   // tirar não desliga: quem chama desliga
    // Os de origem (estado novo): em frente Compressor, Octaver, Fuzz, Overdrive e Boost; no loop
    // EQ, Chorus, Tremolo, Delay e Reverb.
    static const juce::StringArray& naFilaDeOrigem();

    // O som de teste da lista "Ligar a guitarra" (v0.29): um acorde curto e baixo (Mi, Si, Mi, a
    // -20 dBFS, 1,5 s), por cima de tudo, para ver se as saídas estão certas.
    void tocaSomDeTeste() { somDeTestePedido.store (true); }

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;

    std::atomic<float>* raw (const char* id) { return params.getRawParameterValue (id); }
    void setParam (const char* id, float realValue);
    void restoreExtrasFromState();
    void updateToneStack (bool force);
    void updateBoost (bool on, bool force);
public:
    // Tipos do Boost (boost_type) e a saturação suave do topo do Nível (acima de 12 dB).
    enum BoostType { boostClean = 0, boostMids = 1, boostTreble = 2, boostFat = 3, boostWarm = 4,
                     boostGermanio = 5, boostTight = 6, boostTransparente = 7, boostFita = 8 };   // os 4 últimos: v0.48
    static const juce::StringArray boostTypeNames, odVoiceNames, odDiodeNames, qualityNames, odQualityNames, odSupplyNames;
    static const juce::StringArray ampRetificadorNames, ampTipoPotenciaNames;
    static float boostSaturate (float x);
private:
    void updateReverb (bool force);
    void processDelay (juce::dsp::AudioBlock<float>& mono, bool entra);
    double tempoBpm (double hostBpm) const;     // o andamento das sincronias (Tap, DAW ou metrónomo)
    float delayTimeMs (double hostBpm) const;   // o tempo do delay, livre ou a tempo
    float tremoloHz (double hostBpm) const;     // a velocidade do tremolo, livre ou a tempo
    float flangerHz (double hostBpm) const;     // a velocidade do LFO do flanger, livre ou a tempo (v0.34)
    double slicerPassoHz (double hostBpm) const;   // os passos do slicer por segundo (v0.34)
    void applyExpressionTarget (float pedal);
    int lastExprTarget = -1;
    float lastExprValue = -1.0f;
    std::atomic<float> currentDelayMs { 380.0f };
    std::atomic<float> currentTremoloHz { 5.0f };
    std::atomic<float> pendingTapDelayMs { 0.0f };   // Tap com o Delay em Livre: o Tempo a pôr no botão
    int lastTaps = 0;
    std::atomic<float> outputPeak { 0.0f }, inputPeak { 0.0f }, outputPeakL { 0.0f }, outputPeakR { 0.0f };
    std::atomic<int> inputClips { 0 };
    void sendMidiOut (juce::MidiBuffer&, int numSamples);
    void queuePresetProgramChange();
    std::atomic<int> pendingPcOut { -1 }, pendingPcChannel { 1 };
    bool clockRunning = false;
    double clockCountdown = 0.0;
    std::atomic<int> limiterHits { 0 };
    std::atomic<int> saidasEstragadas { 0 };
    bool saidaEstragada = false;   // o bloco anterior teve NaN à saída: os efeitos com memória recomeçam
    double hostBpmNow = 0.0;
    void processPingPong (juce::AudioBuffer<float>&, int numSamples, bool active);
    void processReverb (juce::AudioBuffer<float>&, int numChannels, int numSamples);
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&);   // no máximo currentBlockSize amostras
    juce::MidiBuffer chunkMidiIn, chunkMidiOut;
    void toggleParam (const char* id);

    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void storeChannelKnobs (int amp);
    void recallChannelKnobs (int amp);
    static juce::Identifier knobsProperty (int amp) { return "knobs" + juce::String (amp); }
    int knobAmp = 0;   // canal a que pertencem os botões que se veem agora
    std::array<juce::ValueTree, 2> abSlots;
    int abSlot = 0;

    // MIDI aprendido: para cada CC e nota, o índice do parâmetro (-1 = nenhum).
    int paramIndex (const juce::String& id) const;
    juce::String paramIdAt (int index) const;
    void loadMidiLearn();
    std::array<std::atomic<int>, 128> learnedCC, learnedNote;
    std::array<int, 128> lastCCValue {};   // só na thread de áudio
    // As teclas "enquanto se segura" (as do Octaver): o valor antes de carregar, por nota e por
    // CC, para voltar a ele ao largar (-1: não está carregada). Só na thread de áudio.
    std::array<int, 128> heldNote, heldCC;
    bool isHeldKey (const juce::AudioProcessorParameter& p) const;
    void releaseLearnedNote (int number);
    // O botão do looper (o pad 8 ou o MIDI aprendido para "loop_btn"): carregar e largar. Só na
    // thread de áudio; o tempo é o da mensagem (tempoEvento), em segundos desde o início.
    void looperMidi (bool carregou);
    loop::BotaoUnico botaoLooper;
    double tempoMidi = 0.0, tempoEvento = 0.0;
    int indiceBotaoLooper = -1;   // o índice do parâmetro "loop_btn"
    std::atomic<int> learnTarget { -1 };
    std::atomic<bool> learnDirty { false };
    juce::File midiLearnFile;
    std::atomic<int> pendingProgram { -1 };
    std::atomic<int> pendingSetlistStep { 0 };
    std::vector<float> presetSnapshot;
    juce::StringArray setlist;
    int setlistIndex = -1;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    bool prepared = false;   // já houve prepareToPlay

    // Parâmetros
    std::atomic<float> *pGateOn, *pGateThresh, *pBoostOn, *pBoostLevel, *pBoostType, *pBoostFocus, *pBoostBass, *pBoostTreble, *pBoostDrive, *pBoostMix, *pBoostSupply, *pOdVoice, *pOdBass, *pOctTone, *pOdQuality, *pFuzzQuality;
    std::atomic<float> *pAmp, *pInput, *pGain, *pBass, *pMid, *pTreble, *pMaster, *pCab;
    std::atomic<float> *pDelayOn, *pDelayTime, *pDelayFb, *pDelayMix;
    std::atomic<float> *pReverbOn, *pReverbSize, *pReverbMix;
    std::atomic<float> *pArpOn, *pArpPattern, *pArpDivision, *pArpLevel, *pArpSync;
    std::atomic<float> *pOctOn, *pOctLevel, *pOctDry, *pFuzzOn, *pFuzzDrive, *pFuzzTone, *pFuzzLevel;
    std::atomic<float> *pChorusOn, *pChorusRate, *pChorusDepth, *pChorusMix;
    std::atomic<float> *pExpr, *pExprMode, *pExprInvert, *pTunerOn, *pPerChannel;
    std::atomic<float> *pCompOn, *pCompSustain, *pCompLevel, *pLoopLevel, *pMetOn, *pMetLevel, *pMetBpm;
    std::atomic<float>* pLoop1Btn = nullptr;
    fx::Compressor compressor;
    fx::GraphicEq graphicEq, graphicEqR;   // o R: o canal direito quando o EQ está em POST (estéreo)
    int eqPosSoa = 0;   // onde o EQ soa agora (0 loop, 1 frente, 2 post); só muda com o EQ calado
    // A ordem dos pedais: a pedida (pela interface, a qualquer momento) e a que soa. Trocar baixa o
    // som das cadeias que mudam uns milissegundos, troca e volta a subir (sem estalos nem reservas).
    // As duas cadeias num só código (v0.34: um pedal que muda de cadeia nunca fica num bloco nas
    // duas, nem em nenhuma): um byte por lugar com o índice do pedal (os da frente, depois os do
    // loop), a cadeia em frente, 0xFF, o loop, 0xFF. Até à v0.35 cabia num uint64 (4 bits por lugar,
    // 14 pedais); com o Synth e o Arpeggiator são 16 e passou a 24 bytes (3 x uint64), trocados
    // entre as threads por um seqlock (OrdemAtomica): a thread de áudio nunca espera nem reserva.
    using CodigoOrdem = std::array<juce::uint8, 24>;
    static_assert (numPedaisMoveis + 2 <= (int) std::tuple_size<CodigoOrdem>::value, "a ordem não cabe no código");
    static_assert (numPedaisMoveis < 0xFF, "0xFF separa as cadeias");
    struct OrdemAtomica
    {
        // Quem escreve (a interface, ou quem carrega um estado) guarda com a tranca; a thread de
        // áudio lê sem tranca: se o número de série mudou a meio (ou é ímpar), a leitura falha e
        // fica a ordem que estava (tenta de novo no bloco seguinte).
        void guarda (const CodigoOrdem&);
        bool tentaLer (CodigoOrdem&) const noexcept;
        CodigoOrdem le() const;   // fora da thread de áudio: espera, se for preciso
    private:
        std::array<std::atomic<juce::uint64>, 3> palavras {};
        std::atomic<juce::uint32> serie { 0 };
        juce::SpinLock tranca;
    };
    OrdemAtomica ordemPedida;
    CodigoOrdem ordemSoa {};
    std::array<juce::SmoothedValue<float>, 2> ordemGanho;
    struct Ordem
    {
        std::array<juce::int8, (size_t) numPedaisMoveis> lista[2] {};
        int n[2] { 0, 0 };
    };
    // Os pedais pelo seu índice (o de pedaisFrente e depois o de pedaisLoop).
    enum Pedal { pCompressor, pSynth, pArpejo, pOctaver, pFuzz, pOverdrive, pBoost, pAutoWah, pPitch,
                 pParamEq, pPhaser, pUnivibe, pChorus, pFlanger, pTremolo, pSlicer };
    static Ordem ordemDescodifica (const CodigoOrdem& codigo);
    // As listas que vêm mandam; os que faltam vão para o fim da sua cadeia de sempre (a de agora,
    // ou com 'antiga' a de até à v0.35: o Phaser e o Univibe em frente, sem o Synth e o Arpeggiator).
    static CodigoOrdem ordemCodigo (const juce::StringArray* frente, const juce::StringArray* loop, bool antiga = false);   // nullptr: a de sempre
    static juce::StringArray ordemIds (const CodigoOrdem& codigo, int cadeia);
    static int indicePedal (const juce::String& id);   // -1 se não é um pedal que se move
    static juce::String nomePedal (int indice);
    void poeOrdem (const CodigoOrdem& codigo);
    void leOrdemDoEstado (bool deOrigem = false);   // deOrigem: o processador acabado de criar (sem estado)
    void leNaFilaDoEstado (bool deOrigem);           // a seguir à ordem: um estado sem "naFila" fica com os de origem e os ligados
    void aplicaGanhoOrdem (int cadeia, float* d, float* lado, int n);
    std::atomic<bool> somDeTestePedido { false };
    int somDeTesteAmostra = -1;                  // -1: calado
    std::array<double, 3> somDeTesteFase {};
    void somDeTeste (juce::AudioBuffer<float>& buffer, int numOut, int numSamples);
    loop::Metronome metronome;

    std::atomic<float> *pSynthOn, *pSynthWave, *pSynthPos, *pSynthMix, *pSynthFilter, *pSynthReso, *pSynthEnv, *pSynthAttack;
    synth::GuitarSynth guitarSynth;
    fx::Bypass synthBypass;
    juce::AudioBuffer<float> synthOut;
    juce::SmoothedValue<float> synthMix;
    bool synthWasActive = false;
    void blendSynth (float* data, int numSamples, float wetGain);

    // Arpejador: ouve a guitarra crua (antes da cadeia) e o som entra antes do delay e do reverb.
    arp::Arpeggiator arpeggiator;
    juce::AudioBuffer<float> arpInput, arpOutput;
    juce::AudioBuffer<float> gateChave;   // o que o gate ouve com o arpejador em frente: a guitarra e o arpejo
    std::atomic<int> uiTaps { 0 };

    // Afinador
    tuner::PitchTracker pitchTracker;
    juce::SmoothedValue<float> tunerMute;

    // Pedais novos, chorus e pedal de volume
    fx::Wah wah;
    fx::Octaver octaver;
    fx::Fuzz fuzz;
    fx::Overdrive overdrive;
    fx::Tremolo tremolo;
    fx::Phaser phaser;
    fx::Univibe univibe;
    fx::Flanger flanger;           // v0.34
    fx::AutoWah autoWah;
    fx::PitchShifter pitchShifter;
    fx::Slicer slicer;
    fx::ParametricEq parametricEq;
    // O reverb de mola (o tipo "Mola" do Reverb): a entrada (mono), a saída e a mistura com rampa.
    fx::SpringReverb springReverb;
    juce::AudioBuffer<float> springIn, reverbSpring;
    juce::SmoothedValue<float> springMix;
    float springDecay = 2.5f;
    bool springAtivo = false;
    juce::dsp::Chorus<float> chorus, chorusRight;   // duas vozes: chorus estéreo
    fx::Bypass chorusBypass;
    int chorusEnche = -1;   // ao ligar o chorus: amostras que faltam para as linhas de atraso se encherem
    juce::AudioBuffer<float> chorusDry, chorusSide;
    juce::SmoothedValue<float> exprVolume;

    // Pedais
    // A carga do áudio (ver getCarga): escrita na thread de áudio, lida pela janela.
    struct MedeCarga;
    std::atomic<float> cargaMedia { 0.0f }, cargaPico { 0.0f };
    std::atomic<bool> poupanca { false };
    int qualidadeEfetiva (const std::atomic<float>* q) const { return poupanca.load (std::memory_order_relaxed) ? 0 : (int) q->load(); }
    // A do Overdrive, já como fator de sobreamostragem (fx::Overdrive): na poupança, a Leve.
    int qualidadeOd() const
    {
        return fx::Overdrive::qualidadeDoParametro (poupanca.load (std::memory_order_relaxed) ? fx::Overdrive::parametroLeve : (int) pOdQuality->load());
    }
    std::atomic<int> cargaEstouros { 0 }, cargaBloco { 0 };

    fx::NoiseGate gate;
    fx::HumFilter humFilter;
    // Os filtros do Boost e do equalizador do amp deslizam (ver fx::BiquadSuave): mexer no Foco,
    // no Tipo, ligar o Boost ou rodar os Graves/Médios/Agudos não estala.
    fx::BiquadSuave boostLow, boostMid;
    // O que os filtros do Boost estão a fazer, suavizado: prateleira (Hz, dB), bossa (Hz, Q, dB).
    std::array<juce::SmoothedValue<float>, 5> boostFiltro;
    void processBoostFilters (float* d, int n);
    juce::dsp::Gain<float> boostGain;
    int lastBoostOn = -1, lastBoostType = -1;
    float lastBoostFocus = -1.0f;
    float boostTrimDb = 0.0f;   // acerto de volume do tipo (ver updateBoost)
    juce::SmoothedValue<float> boostSat;   // quanto da saturação do topo entra (0 até aos 12 dB)
    adaa::FirstOrder boostAdaa;            // o anti-aliasing da saturação do topo (só no resíduo)
    // O tipo Quente (v0.26): um andar de boost a transístor de efeito de campo. Entrada com um
    // passa-baixo suave, saturação assimétrica com anti-aliasing por antiderivada (sempre um
    // pouco, mais com o Nível), passa-altos da parte contínua e passa-baixo de saída (o Foco é o
    // brilho). Entra e sai com uma passagem de 20 ms ao trocar de tipo ou ao ligar.
    struct BoostQuente
    {
        static constexpr double bias = 0.35, folga = 1.5;   // a polarização e onde começa a saturar
        static double curva (double u);
        static double curvaAntiderivada (double u);
        void prepare (double sampleRate);
        void reset();
        void process (float* d, int n, bool ativo, float focoHz, float trimDb);
        double rate = 48000.0;
        juce::SmoothedValue<float> mistura, trim, brilho;
        adaa::FirstOrder adaa;
        fx::BiquadSuave saida;
        float entrada = 0.0f, entradaCoef = 0.0f, dc = 0.0f, dcPrev = 0.0f, dcCoef = 0.0f;
    } boostQuente;
    fx::BoostMais boostMais;   // v0.48: Saturação, Graves/Agudos e Mistura (ver Pedais.h)
    static double boostResiduo (double x);
    static double boostResiduoAntiderivada (double x);

    // Amp
    juce::dsp::Gain<float> inputGain, outputGain;

    // Os Graves/Médios/Agudos são um equalizador neutro depois do modelo (o modelo já traz o
    // tonestack e o power amp do amplificador capturado).
    fx::BiquadSuave bass, mid, treble;
    std::array<juce::SmoothedValue<float>, 3> toneNow;   // Graves, Médios e Agudos do amp, em dB, suavizados
    void processToneStack (float* d, int n);

    // Modelos NAM, sem trincos na thread de áudio. Quem troca um modelo (a janela, um preset)
    // carrega-o fora e entrega-o numa NamTroca, na 'entrada' do canal (um ponteiro atómico). A
    // thread de áudio leva-a no início do bloco seguinte e, no canal que está a tocar, passa do
    // modelo antigo ao novo com um crossfade de namFadeSeconds (a guitarra direta conta como
    // "modelo"; antes de tocar o primeiro bloco, o modelo entra logo). A troca antiga volta pela
    // fila namLixo e é apagada por quem troca o modelo a seguir: a thread de áudio nunca espera,
    // nunca reserva nem liberta memória, e nunca deixa passar o som direto a meio de uma troca.
    struct NamTroca { std::unique_ptr<NamModel> model; };   // model nulo: sem modelo (som direto)
    struct NamCanal
    {
        std::atomic<NamTroca*> entrada { nullptr };   // posta por quem troca, levada pela thread de áudio
        NamTroca* atual = nullptr;    // só a thread de áudio (e o prepareToPlay e o destrutor); nulo: som direto
        NamTroca* saindo = nullptr;   // a anterior: soa durante o crossfade e espera lugar no lixo
        int fade = 0;                 // amostras de crossfade que faltam
    };
    std::array<NamCanal, numAmps> namCanais;
    static constexpr double namFadeSeconds = 0.04;
    int namFadeLength = 1;
    juce::AbstractFifo namLixoFifo { 16 };   // a thread de áudio escreve; quem troca modelos lê e apaga
    std::array<NamTroca*, 16> namLixo {};
    juce::CriticalSection namTrocaLock;      // entre quem troca modelos (a thread de áudio não o usa)
    bool namJaTocou = false;                 // a thread de áudio já tocou desde o prepareToPlay
    std::vector<float> namEntrada, namSaindo;   // do tamanho do bloco
    void entregaModelo (int amp, std::unique_ptr<NamModel> model);   // com o namTrocaLock
    void apagaLixo();                                                // com o namTrocaLock
    void apanhaModelos (int ampAtivo, int ampSaindo);   // thread de áudio, antes do amp (ampSaindo: -1 ou o canal em crossfade)
    bool reformaTroca (NamTroca* troca);   // thread de áudio: false se o lixo estiver cheio
    std::array<juce::File, numAmps> namAnteriores;   // com o namFilesLock
    std::array<std::atomic<int>, numAmps> namCabinets {};   // biblioteca::Cabine de cada canal
    // O ficheiro do modelo de cada canal, para a janela o ler sem tocar no modelo (que pode estar
    // a ser trocado noutra thread). O trinco é só destes ficheiros: a thread de áudio não o usa.
    std::array<juce::File, numAmps> namFiles;
    juce::CriticalSection namFilesLock;
    std::array<juce::SmoothedValue<float>, numAmps> namDrives;   // o que entra no modelo de cada canal
    static juce::Identifier namProperty (int amp) { return "nam" + juce::String (amp); }

    // Latência. Um modelo NAM reamostrado atrasa o som; ao anfitrião anuncia-se a maior dos três
    // canais, e o caminho mais rápido (outro modelo, ou a guitarra direta) espera a diferença
    // (alignAmpPath), para o som não mudar de sítio ao trocar de canal. Os valores de cada canal
    // ficam em atómicos para ninguém precisar de tocar nos modelos para os ler.
    std::array<std::atomic<int>, numAmps> namLatencies {};
    std::array<std::atomic<double>, numAmps> namResampleRates {};
    std::array<std::atomic<double>, numAmps> namInputLevels {};   // NaN: não há nível (ver o construtor)
    std::atomic<bool> calibrationOn { false };
    std::atomic<double> interfaceDbu { 12.0 };
    juce::File calibrationFile;
    void loadCalibration();
    float namDriveDb (int amp) const;   // o Gain e a calibração: o que entra no modelo do canal, em dB
    std::atomic<int> totalLatency { 0 };
    std::atomic<int> pedalLatency { 0 };     // a que a Qualidade do Overdrive e do Fuzz junta
    std::atomic<bool> compensaNativo { false };
    std::atomic<int> nativoLatencia { 0 };   // a do amp nativo (4x; 2x na poupança de CPU)
    juce::File audioSettingsFile;
    void loadAudioSettings();
    std::atomic<bool> latencyDirty { false };
    // Dois atrasos por canal: o do caminho que toca e, durante um crossfade de modelos, o do que
    // sai (cada um com a sua história). Numa troca, o novo caminho fica com o outro, limpo.
    struct Alinhamento { std::vector<float> buffer; int write = 0; };   // potência de 2
    std::array<std::array<Alinhamento, 2>, numAmps> alinhamentos;
    std::array<int, numAmps> alinhamentoAtual {};
    void storeNamInfo (int amp, const NamModel* model);
    void updateLatency();
    void alignAmpPath (Alinhamento& a, float* data, int numSamples, int pathLatency);

    // O amp nativo de cada canal (um por canal, cada um com o seu desenho). A troca NAM <-> Nativo a
    // tocar faz um crossfade de namFadeLength (o equalizador do amp, que é só do caminho NAM, aplica-se
    // a esse caminho antes da mistura); com o canal parado troca logo.
    std::array<ampnativo::Amp, numAmps> ampsNativos { ampnativo::Amp (0), ampnativo::Amp (1), ampnativo::Amp (2) };
    std::array<ampnativo::Amp, numAmps> ampsNativosB { ampnativo::Amp (0, 1), ampnativo::Amp (1, 1), ampnativo::Amp (2, 1) };
    ampnativo::Amp& ampNativo (int amp, int variante) { return variante == 1 ? ampsNativosB[(size_t) amp] : ampsNativos[(size_t) amp]; }
    std::array<std::atomic<int>, numAmps> varQuer {};
    struct VarCanal { int soa = 0, fade = 0; };   // só a thread de áudio: a variação que toca e a troca
    std::array<VarCanal, numAmps> varCanais;
    std::vector<float> varOutro;   // do tamanho do bloco: a variação que sai durante a troca
    static juce::Identifier nativoVarProperty (int amp) { return "nativoVar" + juce::String (amp); }
    std::array<std::atomic<bool>, numAmps> nativoQuer {};   // o que a interface (ou o preset) escolheu
    struct NativoCanal { bool soa = false; int fade = 0; };   // só a thread de áudio
    std::array<NativoCanal, numAmps> nativoCanais;
    std::array<Alinhamento, numAmps> alinhNativo;
    std::vector<float> nativoOutro;   // do tamanho do bloco: o outro caminho durante o crossfade
    std::atomic<float> *pAmpPresence = nullptr, *pAmpDepth = nullptr, *pAmpPower = nullptr;
    std::atomic<float> *pAmpHiss = nullptr, *pAmpHum = nullptr;
    std::atomic<float> *pAmpBoost = nullptr, *pAmpBoostDb = nullptr, *pAmpGate = nullptr, *pAmpGateDb = nullptr;
    std::atomic<float> *pAmpRetif = nullptr, *pAmpTipoPot = nullptr;
    static juce::Identifier nativoProperty (int amp) { return "nativo" + juce::String (amp); }
    int latenciaDoCanal (int amp) const;
    void apanhaNativos (int ampAtivo, int ampSaindo);   // thread de áudio, depois do apanhaModelos
    void processNativo (float* data, int numSamples, int amp);
    // O caminho do amp: se precisa do equalizador do amp (um modelo NAM a soar sozinho) e da IR.
    struct CaminhoAmp { bool eq = false, ir = false; };
    CaminhoAmp processAmp (float* data, int numSamples, int amp);   // o modelo NAM ou o nativo, e o crossfade entre eles
    // O caminho NAM do canal: o modelo (ou o som direto) e o crossfade de uma troca, já alinhado à
    // latência total. Devolve se algum modelo soa.
    bool processNam (float* data, int numSamples, int amp);

    // Cabine: uma convolução por canal. Só a do canal ativo trabalha; ao trocar de canal, a que
    // entra começa limpa (sem restos da última vez que tocou).
    std::array<juce::dsp::Convolution, numAmps> convolutions;
    std::array<std::atomic<bool>, numAmps> irLoaded {};
    // A Convolution do JUCE não aguenta loadImpulseResponse noutra thread ao mesmo tempo que o
    // process (a fila de comandos dela é de uma thread só: dava "double free" a trocar de IR com o
    // som a correr). A IR prepara-se na thread das mensagens e entrega-se numa IrTroca; a thread de
    // áudio passa-a à Convolution (sem reservar memória: o AudioBuffer só muda de dono) e devolve a
    // IrTroca vazia, que a thread das mensagens apaga.
    struct IrTroca { juce::AudioBuffer<float> ir; double taxa = 48000.0; };
    struct IrCanal
    {
        std::atomic<IrTroca*> entrada { nullptr };     // posta pela thread das mensagens
        std::atomic<IrTroca*> devolvida { nullptr };   // já entregue, para apagar fora do áudio
        IrTroca* porDevolver = nullptr;                // só a thread de áudio (a devolvida estava ocupada)
    };
    std::array<IrCanal, numAmps> irCanais;
    void apanhaIrs();         // thread de áudio
    void apagaIrsUsadas();    // thread das mensagens
    int lastCabAmp = -1;
    // Troca de canal: durante namFadeLength amostras, o canal que sai continua a tocar (modelo e IR)
    // e cruza-se com o que entra, à saída dos modelos e à saída das IR.
    int canalSaindo = -1, canalFade = 0;
    std::vector<float> canalSaida, canalGanho;   // do tamanho do bloco: o som do canal que sai e o ganho do que entra
    juce::AudioBuffer<float> irSaida;            // a cabine do canal que sai
    static juce::Identifier irProperty (int amp) { return "irPath" + juce::String (amp); }

    // A coluna nativa (ColunaNativaProcessador.cpp): o desenho de cada canal passa pela caixa; a
    // troca IR <-> nativa a tocar faz um crossfade (as trocas que não mexem na nativa são as de antes).
    std::array<colunanativa::Coluna, numAmps> colunas;
    std::array<colunanativa::Caixa, numAmps> caixasColuna;
    std::array<colunanativa::Ajustes, numAmps> ajustesColuna;   // com o colunaLock
    std::array<std::atomic<bool>, numAmps> colunaQuer {};
    juce::CriticalSection colunaLock;
    struct CabModo { int soa = -1, de = 0, fade = 0; };   // 0 nada, 1 IR, 2 nativa; -1 acabado de limpar
    std::array<CabModo, numAmps> cabModos;
    std::vector<float> cabOutro;   // do tamanho do bloco
    void preparaColunas (double sampleRate, int samplesPerBlock);
    void leColunasDoEstado();
    void desenhaColuna (int amp);   // com o colunaLock
    int cabineQuer (int canal, bool usouModelo) const;
    void processaCabine (int canal, bool usouModelo, float* d, int n);   // thread de áudio
    void limpaCabine (int canal);   // thread de áudio: o canal que entra numa troca de canal
    static juce::Identifier colunaProperty (int amp) { return "coluna" + juce::String (amp); }

    // Efeitos
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delaySamples, delayMix, delayInput;
    fx::DelayVoz delayVoz, pingVoz;   // as vozes (Digital, Fita, Analógico) do delay mono e do ping-pong
    fx::DelayVoz::Ajustes delayAjustes() const;

    // Reverb: Sala, Plate e Hall (fx::ReverbAlgoritmico); o wet sai com a Mistura em reverbWetGain.
    fx::ReverbAlgoritmico reverbAlg;
    fx::ReverbAlgoritmico::Ajustes reverbAjustes;
    juce::SmoothedValue<float> reverbWetGain;
    bool reverbAlgAtivo = false;
    float lastRevOn = -1.0f, lastRevSize = -1.0f, lastRevMix = -1.0f, lastRevPre = -1.0f;
    int lastRevType = -1;
    juce::SmoothedValue<float> reverbDry, reverbPredelay;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> reverbDelay;
    juce::AudioBuffer<float> reverbWet, reverbIn;
    // v0.49: corte de graves e de agudos na cauda do reverb (só correm com um deles fora do extremo).
    std::array<fx::BiquadSuave, 2> reverbCorteG, reverbCorteA;
    float reverbCorteGHz = -1.0f, reverbCorteAHz = -1.0f;
    bool reverbCortes = false;
    void cortaReverb (int numChannels, int numSamples);

    // Delay ping-pong (estéreo)
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> pingLine;
    juce::SmoothedValue<float> pingSamples, pingMix, pingInput, pingCruza;
    float pingPongAgora() const;   // 0 a 1: o botão Ping-pong (o "delay_mode" antigo em Ping-pong = 1)
    juce::int64 pingIdle = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneProcessor)
};
