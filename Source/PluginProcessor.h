#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <limits>
#include <map>
#include <set>
#include "PresetManager.h"
#include "PatchesProntos.h"
#include "ColunaLuxo.h"
#include "CompressorModos.h"
#include "EqEspectro.h"
#include "Biblioteca.h"
#include "Arpejador.h"
#include "Pedais.h"
#include "Limitador.h"
#include "Reverb.h"
#include "Delay.h"
#include "Afinador.h"
#include "Looper.h"
#include "Faixa.h"
#include "Gravador.h"
#include "Sintetizador.h"
#include "SintePoli.h"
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
//   Efeitos:       delay (estéreo, uma máquina de fita com duas cabeças: fx::Delay; as repetições
//                  continuam ao desligar) -> reverb (estéreo;
//                  o Hall em fx::ReverbAlgoritmico)
//   Afinador: ouve a guitarra crua e, ligado, silencia a saída.
class BactoneProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater,
                         private juce::Timer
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
    void assinaturaDoEstado (juce::MemoryBlock& destData);   // o estado sem o piso de ruído, que muda sozinho (v1.05)
    void setStateInformation (const void* data, int sizeInBytes) override;

    // v0.47: os botões dos pedais que começam a meio do curso, e o valor de origem que tinham antes
    // (os presets e estados de antes que não os guardaram ficam com ele: soam igual).
    static const std::set<juce::String>& botoesAMeio();
    static const std::map<juce::String, float>& valoresDeAntes();
    static std::map<juce::String, float>& valoresDeAntesMutavel();
    static constexpr const char* marcaBotoesAMeio = "botoesAMeio";
    // v0.61: um estado ou preset com o gate já como o de origem de agora (ver PresetManager::gateDaV061).
    static constexpr const char* marcaGate061 = "gate061";
    // v0.62: um estado ou preset já com o delay de agora (ver PresetManager::delayDaV062).
    static constexpr const char* marcaDelay062 = "delay062";
    // v1.08: um estado ou preset já com o volume do compressor de agora (ver PresetManager::compressorDaV108).
    static constexpr const char* marcaComp108 = "comp108";
    // O piso de ruído que o gate aprendeu vai com o estado (não com os presets): da próxima vez o
    // gate já arranca fechado, sem o segundo de ruído enquanto aprende.
    static constexpr const char* propriedadePiso = "pisoRuido";
    // O zumbido da corrente que o filtro em Auto está a tirar (0, 50 ou 60 Hz).
    int humAutoHz() const { return humAuto.load (std::memory_order_relaxed); }
    // Só para os testes: os valores de origem de antes (os testes de som foram afinados com eles).
    static inline bool botoesComoAntes = false;
    // v0.77: o modelo NAM dorme com o gate fechado de todo há mais de namDormirS segundos (o que
    // ele daria sairia a -70 dB): não gasta CPU nas pausas. Falso: corre sempre (para os testes).
    static inline bool namPodeDormir = true;
    static constexpr double namDormirS = 0.5;
    // Blocos em que o modelo dormiu desde o prepareToPlay (para os testes e para mostrar).
    int64_t getNamBlocosDormidos() const { return namBlocosDormidos.load (std::memory_order_relaxed); }
    // v0.49: o Fuzz saiu por agora (pedido do utilizador): não aparece nas filas nem nos menus e
    // não processa, mas o código fica para voltar. Os testes ligam-no para os testes de som dele.
    static inline bool fuzzDisponivel = false;
    // v0.99 (pedido do utilizador, 20/12/2026: «remove o flanger do software, não quero esse efeito»):
    // o Flanger sai como o Fuzz: não aparece nas filas nem nos menus, não processa nem tem tecla. O
    // código fica (os testes ligam-no para continuarem a conferi-lo); os presets com ele abrem sem ele.
    static inline bool flangerDisponivel = false;
    // v1.12 (pedido do utilizador, 25/12/2026: «remove o pitch, elimina esse pedal»): o Pitch sai como o Fuzz e o Flanger.
    static inline bool pitchDisponivel = false;
    static bool pedalDisponivel (const juce::String& id)
    {
        return (fuzzDisponivel || id != "FUZZ") && (flangerDisponivel || id != "FLANGER") && (pitchDisponivel || id != "PITCH");
    }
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
    // (v1.23) O segundo microfone da coluna: outra IR no mesmo canal, alinhada com a primeira e misturada pelo «Microfones» (cab_mix).
    // As duas ficam numa só antes de irem para o áudio: não pesa mais. Sem a primeira, não soa.
    bool loadSegundaIr (int amp, const juce::File& file);
    void clearSegundaIr (int amp);
    juce::File getSegundaIrFile (int amp) const;
    juce::String getImpulseResponseName (int amp) const;
    juce::File getImpulseResponseFile (int amp) const;   // vazio se o canal não tem IR

    bool loadNamModel (int amp, const juce::File& file, juce::String& error);
    // v1.02: um modelo da biblioteca em cada canal vazio (Clean limpo, Crunch crunch, Lead distorcido;
    // ver biblioteca::modeloPorOmissao). Corre na primeira vez, depois de copiar os que vêm com o programa.
    void poeModelosPorOmissao (const juce::File& pastaDaBiblioteca);
    // v1.02: um botão do Overdrive que, como o pedal está, não muda o som (os díodos na Captura NAM ou
    // na Suave, o Modo 2 sem os dois andares...): o painel mostra-o esbatido. Medido nos testes.
    bool odSemEfeito (const juce::String& paramId) const;
    // v0.91, o Overdrive: F6 (igualar o volume: mede ~2 s de som a passar pelo pedal ligado e acerta
    // o Nível para ficar igual ao som sem ele), F2 (a luz de corte e o ruído que o ajuste levanta).
    // (v1.06: o Overdrive e o pedal NAM têm cada um a sua medição)
    struct Igualar
    {
        std::atomic<int> estado { 0 };   // 0 parado, 1 a medir, 2 medido, 3 sem som, 4 Nível acertado
        std::atomic<float> db { 0.0f };
        void pede() { amostras = total = 0; entrada = saida = 0.0; estado.store (1); }
        void esquece() { int e = 4; estado.compare_exchange_strong (e, 0); e = 3; estado.compare_exchange_strong (e, 0); }
        // Na thread de áudio, à volta do pedal: o que entra e o que sai. Verdadeiro quando acaba de medir.
        void antes (const float* d, int n)
        {
            aMedir = estado.load (std::memory_order_relaxed) == 1;
            soma = 0.0;
            for (int i = 0; aMedir && i < n; ++i)
                soma += (double) d[i] * d[i];
        }
        bool depois (const float* d, int n, bool on, double taxa)
        {
            if (! aMedir)
                return false;
            double fora = 0.0;
            for (int i = 0; i < n; ++i)
                fora += (double) d[i] * d[i];
            // Só conta o som a sério (acima de -50 dBFS) com o pedal ligado; 2 s chegam; ao fim de 8 s sem som desiste.
            total += n;
            if (on && soma / n > 1.0e-5)
            {
                entrada += soma;
                saida += fora;
                amostras += n;
            }
            if (amostras >= (int) (2.0 * taxa))
            {
                db.store ((float) (10.0 * std::log10 ((saida + 1.0e-20) / (entrada + 1.0e-20))));
                estado.store (2);
                return true;
            }
            if (total >= (int) (8.0 * taxa))
                estado.store (3);
            return false;
        }
    private:
        double entrada = 0.0, saida = 0.0, soma = 0.0;
        int amostras = 0, total = 0;
        bool aMedir = false;
    };
    Igualar igualarOd, igualarNam, igualarComp;
    float luzCorteOd() const { return juce::jmax (overdrive.getLuzCorte(), overdrive2.getLuzCorte()); }
    float ruidoOd() const;
    // F1: as receitas do Overdrive (pontos de partida por estilo): cada uma põe todos os botões do
    // pedal nos valores de origem e depois os seus.
    struct ReceitaOd { juce::String nome, nomeEn; std::vector<std::pair<const char*, float>> valores; };
    static const std::vector<ReceitaOd>& receitasOd();
    void aplicaReceitaOd (int indice);
    // (v1.23, «o autowah é complicado de obter um bom som. dá para simplificar o layout?») Os sons prontos do Auto-wah. A Sensibilidade e o
    // Volume são de quem toca: mudá-los não tira o som escolhido.
    struct SomWah { juce::String nome; std::vector<std::pair<const char*, float>> valores; };
    static const std::vector<SomWah>& sonsWah();
    void aplicaSomWah (int indice);
    int somWahAgora() const;        // o que está posto, ou -1
    bool wahDeOrigem() const;       // ninguém mexeu em nenhum botão dele
    // (v1.23) Os sons prontos do EQ paramétrico (o mesmo molde do Auto-wah).
    static const std::vector<SomWah>& sonsEq();
    void aplicaSomEq (int indice);
    int somEqAgora() const;
    // (v1.25) Os do Arpeggiator.
    // (v1.27) Sons prontos do Phaser, Univibe, Chorus, Tremolo e Reverb, num menu na linha do nome. Vazio nos outros pedais. O volume, a
    // Mistura e o Volume estável são de quem toca: mudá-los não tira o som escolhido.
    static const std::vector<SomWah>& sonsDoPedal (const juce::String& pedal);
    void aplicaSomDoPedal (const juce::String& pedal, int indice);
    int somDoPedalAgora (const juce::String& pedal) const;
    bool pedalDeOrigem (const juce::String& pedal) const;
    static const char* estavelDoPedal (const juce::String& pedal);   // o parâmetro do Volume estável, ou nulo
    static const std::vector<SomWah>& sonsArp();
    void aplicaSomArp (int indice);
    int somArpAgora() const;
    int somDoArpejo() const;   // (v1.27) o som do Synth que o arpejador toca, ou -1 (os oito de sempre, pelo arp_wave)
    void escolheSomDoArpejo (int poli, int classico = 0);
    bool arpDeOrigem() const;
    // (v1.26) Os do Slicer.
    static const std::vector<SomWah>& sonsSlicer();
    void aplicaSomSlicer (int indice);
    int somSlicerAgora() const;
    bool slicerDeOrigem() const;
    // (v1.26) Os do Synth polifónico (SintePoli.h).
    static const juce::StringArray sonsPoliNomes, synthOitavaNames;
    void aplicaSomPoli (int indice);
    // (v1.27) Um Synth polifónico novo (posto na fila, ou o «Polifónico» ligado à mão) entra ao volume da guitarra pelo amp: o Nível a 0 dB.
    // Os sons guardados ficam no Nível com que foram feitos (-6 dB, o de origem: o volume da 1.26).
    void synthNovoAoNivel();
    int somPoliAgora() const;
    // (v1.25) Os do Synth.
    static const std::vector<SomWah>& sonsSynth();
    void aplicaSomSynth (int indice);
    int somSynthAgora() const;
    bool synthDeOrigem() const;
    // (v1.24) Os do EQ gráfico, os faders de agora, e o Exato ligado em quem ainda tem tudo a zero (o som não muda).
    static const std::vector<SomWah>& sonsGeq();
    void aplicaSomGeq (int indice);
    int somGeqAgora() const;
    fx::GraphicEq::Gains getGeqFaders() const;
    void poeGeqExatoSePlano();
    float getEqAtua (int sino) const { return parametricEq.getAtua (sino); }
    void poeCorteDeAspereza (const fx::AchaAspereza::Resultado& r);   // no segundo sino, dinâmico
    fx::EscutaEq escutaEq;

    float getWahAbertura() const { return wahAbertura.load(); }   // 0..1, onde vai o filtro; -1 desligado
    float igualarNivelOd (float nivel, float diferencaDb) const   // o Nível novo para tirar diferencaDb
    {
        return juce::jlimit (0.0f, 10.0f, nivel - diferencaDb / 2.4f);
    }
    void clearNamModel (int amp);
    // v0.92 (F5): a captura NAM de um pedal (até à v1.05 um modo do Overdrive; desde a v1.06 o pedal NAM). Carrega fora da
    // thread de áudio e entra com um crossfade; o preset guarda o caminho ("odCaptura").
    bool loadCapturaOd (const juce::File& file, juce::String& error);
    void clearCapturaOd();
    juce::File getCapturaOdFile() const;
    bool getCapturaOdLite() const { return capturaA2.load() && capturaLite.load(); }   // a captura toca o Lite de um A2
    // (v1.19, pedido do utilizador: «outboard gear, a seguir à coluna… NAMs de outboard gear») O outboard: duas unidades em série,
    // cada uma com uma captura NAM de material de estúdio (um pré, uma fita, um canal de mesa), logo a seguir à coluna e antes do
    // Master. O motor é o do pedal NAM (o som direto espera pelo atraso do modelo; ligar, desligar e trocar não estalam). O Drive é
    // quanto se empurra o aparelho (5 = como foi captado) e sai compensado, para mudar a cor e não o volume; o preset guarda os
    // caminhos ("outboard1", "outboard2").
    static constexpr int numOutboards = 2;
    bool loadOutboard (int unidade, const juce::File& file, juce::String& error);
    void clearOutboard (int unidade);
    juce::File getOutboardFile (int unidade) const;
    static juce::String outboardProperty (int unidade) { return "outboard" + juce::String (unidade + 1); }
    static juce::String outboardParam (int unidade, const char* nome) { return "outb" + juce::String (unidade + 1) + "_" + nome; }
    juce::String getNamModelName (int amp) const;
    // O modelo que o canal tinha antes do de agora (vazio se nunca trocou): para comparar dois (A/B).
    juce::File getPreviousNamModelFile (int amp) const;
    juce::File getNamModelFile (int amp) const;   // vazio sem modelo (o canal passa a guitarra direta)
    // > 0: o modelo do canal foi treinado a outra taxa e corre a esta, reamostrado; 0: não.
    double getNamResampleRate (int amp) const;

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
    // Perguntar uma vez (v0.65): ao carregar o 1.º modelo que diga o nível da captura, o Palco
    // pergunta o nível da placa (+12 dBu, se não se sabe) e a calibração fica ligada. Já se
    // perguntou se houve uma escolha (o ficheiro existe): «Agora não» desliga-a e não volta a perguntar.
    bool isCalibrationAsked() const { return calibrationAsked.load(); }
    bool calibrationQuestionPending() const;   // ainda não se perguntou e um canal tem um modelo que diz o nível
    double getNamInputLevel (int amp) const;      // dBu a 0 dBFS; NaN sem modelo ou se o modelo não diz
    double getNamCalibrationDb (int amp) const;   // o que a calibração junta à entrada do modelo (0 se não se aplica)
    // v0.79: os modelos que não dizem o nível calibram-se com o nível típico da biblioteca (a
    // mediana dos que dizem; a janela dá-o ao ler a biblioteca). NaN: não se calibram (0 dB).
    void setNamNivelTipico (double dbu) { namNivelTipico = dbu; nivelTipicoLido = true; }
    void setNamBibliotecaPasta (const juce::File& pasta) { namBibliotecaPasta = pasta; nivelTipicoLido = false; }
    juce::File getNamBibliotecaPasta() const { return namBibliotecaPasta; }
    double getNamNivelTipico() const { return namNivelTipico.load(); }
    bool namNivelEstimado (int amp) const;   // o canal tem um modelo sem nível e usa o típico
    double getCurrentSampleRate() const { return currentSampleRate; }

    // Qualidade dos modelos NAM (v0.64): a sobreamostragem (ver NamModel.h), 0 (Automática, a de
    // origem desde a v0.79: 4x nos modelos de muito ganho, 2x nos outros, e menos se o CPU não
    // chegar), 1 (Normal), 2 (Alta) ou 4 (Máxima). É do PC, não do som: fica num ficheiro na pasta do utilizador
    // (os testes usam outro, com setNamQualityFile). Mudar volta a carregar os modelos dos canais.
    void setNamQuality (int fator);   // e guarda-a
    int getNamQuality() const { return namQualidade.load(); }
    void setNamQualityFile (const juce::File& file);   // e lê-o
    static juce::File defaultNamQualityFile();
    // Modelos A2 (v0.65): o ficheiro traz o Full e o Lite. O Lite gasta cerca de um terço do CPU,
    // com um som um pouco menos fiel; vem o Full. É do PC: fica no ficheiro da Qualidade. Mudar
    // volta a carregar os modelos dos canais.
    void setNamA2Lite (bool lite);   // e guarda-a
    bool getNamA2Lite() const { return namA2Lite.load(); }   // o Lite está a tocar (escolhido ou pelo automático)
    // v0.79: 0 = automático (o Full, e o Lite se o CPU não chegar; o de origem), 1 = Full, 2 = Lite.
    void setNamA2Modo (int modo);   // e guarda-a
    // Reamostra uma IR (mono) de 'de' para 'para' Hz, sem atraso (v0.79; ver loadImpulseResponse).
    static juce::AudioBuffer<float> reamostraIr (const juce::AudioBuffer<float>& ir, double de, double para);
    static juce::AudioBuffer<float> semSilencioNoInicio (const juce::AudioBuffer<float>& ir, double taxa);   // (v1.05)
    static juce::AudioBuffer<float> faseMinima (const juce::AudioBuffer<float>& ir);
    // Lê uma IR e deixa-a pronta a entregar à Convolution (taxaDoPrograma 0: fica à dela). Corre em qualquer thread.
    static bool preparaIr (const juce::File&, double taxaDoPrograma, bool faseMinima, patches::IrPronta&);
    // As IR em fase mínima (v0.79, desligado de origem; fica no estado e nos presets). Mudar volta
    // a carregar as IR dos canais.
    void setIrFaseMinima (bool on);
    bool getIrFaseMinima() const;
    int getNamA2Modo() const { return namA2Modo.load(); }
    // O automático (Qualidade e A2): chamado de segundo a segundo com a carga do áudio (0 a 1, a média). Com 3 s
    // seguidos acima de 'cargaAlta', desce um degrau e recarrega os modelos (com o crossfade). Devolve se desceu.
    // Os degraus (v1.23, do melhor para o mais leve): 4x; 2x; 2x com os A2 em Lite; 1x com os A2 em Lite. A passagem de
    // 4x para 2x poupa metade e mal se ouve; o Lite muda mais o som.
    // (v1.23) E também sobe: com folga para o degrau de cima ('cargaFolga' já com ele contado) durante 'esperaSubir'
    // segundos, sobe um quando a guitarra está calada. Se a seguir voltar a não chegar, a próxima subida espera mais.
    static constexpr float cargaAlta = 0.75f;
    static constexpr float gateLimiarMax = -62.0f;   // o máximo do botão do gate (dB)
    static constexpr float cargaFolga = 0.5f;
    // (v1.26) falhou: neste segundo houve blocos que passaram do tempo. Com a média em baixo o som estala na mesma por causa dos piores
    // blocos: com 'falhasParaDescer' segundos desses em dez, desce também.
    static constexpr int falhasParaDescer = 3;
    bool verificaCarga (float carga, bool calado = true, bool falhou = false);
    int getEsperaSubir() const { return esperaSubir; }
    // (v1.23) O que os modelos carregados devem gastar neste PC (parte de um núcleo), pelo custo medido em cada um, com
    // o teto e o Full / Lite dados. Ao carregar um modelo que não caiba em 'cargaFolga', o automático desce logo, antes
    // de o som falhar.
    double cargaPrevista (int teto, bool lite) const { return cargaPrevista (teto, lite, namQualidade.load()); }
    double cargaPrevista (int teto, bool lite, int fasesEscolhidas) const;
    // (v1.26, pedido do utilizador: «algo em que pudesse escolher a qualidade, como num jogo se definem os gráficos») Uma escolha só, que põe
    // a sobreamostragem e o Full / Lite. Sai das duas: mudá-las uma a uma no menu do amp dá 'aMinha'.
    enum Qualidade { automatica = 0, baixa, media, alta, maxima, numQualidades, aMinha = numQualidades };
    void setQualidade (int qual);
    int getQualidade() const;
    // (v1.26) O Synth polifónico também obedece à Qualidade: 0 tudo, 1 menos osciladores por nota, 2 ainda menos e a rede a metade do ritmo. Na
    // Automática (e na «minha») começa em 0 e vai-se adaptando no 'verificaCarga'; a Poupança põe-no em 2.
    int getSynthLeve() const;
    double cargaDaQualidade (int qual) const;   // o que os modelos carregados devem gastar nela (parte de um núcleo)
    int getNamTetoAuto() const { return namTetoAuto.load(); }
    double getNamDistorcao (int amp) const;   // a medida ao carregar o modelo do canal (0 sem modelo)
    int getNamOversampling (int amp) const;   // a do modelo do canal (1 sem modelo ou num "Linear")

    // A cabine do modelo NAM de cada canal (ver Biblioteca.h). Num canal com a cabine já no
    // modelo, a IR do canal não se aplica: ficava cabine dupla.
    biblioteca::Cabine getNamCabinet (int amp) const;
    // (v1.05) Mas o utilizador pode ligá-la na mesma (irForcada, vai no estado e nos patches); outro modelo no canal volta ao
    // que é preciso.
    bool cabinetSkipped (int amp) const { return getNamCabinet (amp) == biblioteca::Cabine::incluida && ! irForcada[(size_t) amp].load(); }
    void poeIrForcada (int amp, bool);
    void refreshNamCabinets();   // depois de o utilizador dizer se um modelo tem cabine

    // Arpejador (ver Arpejador.h).
    static const juce::StringArray arpPatternNames, arpDivisionNames, arpAttackNames, arpVozNames, arpOitavaNames, arpNumPassosNames, arpPassoNames, arpPosNames, arpEuHitsNames, arpEuRodarNames;   // arp_attacks: escolha 0 = 2 ataques
    arp::Arpeggiator::Status getArpStatus() const { return arpeggiator.getStatus(); }
    int getArpPasso() const { return arpeggiator.getPassoAtual(); }   // (v0.76) o passo do sequenciador a soar (-1 parado)
    float getTapFixo() const { return tapFixo.load(); }         // o último Tap (ou o BPM escrito à mão); 0: ainda nenhum
    float getTempoAgora() const { return tempoAgora.load(); }   // o andamento que os efeitos seguem (BPM)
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
    // (v1.23) O loop num ficheiro WAV (fora da thread de áudio). Falso: o porquê fica em erro.
    bool guardaLoop (const juce::File& ficheiro, juce::String& erro);
    bool abreLoop (const juce::File& ficheiro, juce::String& erro);
    int getSlicerPasso() const { return slicerPasso.load(); }   // o passo a soar (-1: desligado)
    Recorder recorder;
    bool startRecording (juce::String& error) { return recorder.start (Recorder::defaultFolder(), currentSampleRate, 2, error); }
    float getCompressorReductionDb() const { return compressor.getGainReductionDb(); }
    float getDelayMs() const { return currentDelayMs.load(); }   // o tempo do delay agora (com a sincronia)
    // As teclas do octaver de segurar (ligadas só enquanto se carrega; ver isHeldKey).
    bool teclaDeSegurar (const juce::AudioProcessorParameter& p) const { return isHeldKey (p); }
    float getTremoloHz() const { return currentTremoloHz.load(); }   // a velocidade do tremolo agora (com a sincronia)
    float getChorusHz() const { return currentChorusHz.load(); }
    float getPhaserHz() const { return currentPhaserHz.load(); }
    float getUnivibeHz() const { return currentUnivibeHz.load(); }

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
    // (v1.14) O leitor das backing tracks: soma-se à saída, depois do limitador (como o metrónomo), com o volume da Track.
    faixa::Leitor& getLeitorFaixa() { return leitorFaixa; }
    int eqModo() const { return params.getRawParameterValue ("geq_dez")->load() > 0.5f ? 1 : 2; }   // (v1.12) 7 bandas, ou 10 com o interruptor
    static const juce::StringArray synthWaveNames, synthPosNames, octModeNames;   // octModeNames: os modos do Octaver
    static const juce::StringArray octKeyNames;   // as teclas de oitava do Octaver: Segurar ou Trinco
    float getSynthHz() const { return guitarSynth.getTrackedHz(); }
    int getSynthNotas() const { return synthPoli.notasASoar(); }   // (v1.26) as que o Synth polifónico está a tocar
    // Calibrados nos testes com a guitarra sintética (com o amp interno, que já não existe):
    // só o sintetizador soava como o Clean.
    static constexpr float synthSideGain = 0.53f, synthPreGain = 0.55f, synthPoliGain = 1.0f;
    // Os Agudos do Boost: dB por cada passo do botão a partir do 5 (v0.51: ±12 dB; era ±10).
    static constexpr float agudosDbPorPasso = 2.4f;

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

    // MIDI (ver MidiMap.h). Públicos para os testes.
    void applyMidiCC (int controller, int value);
    void applyMidiNote (int note, int sampleOffset);

    // MIDI aprendido (clique direito num controlo da janela): qualquer CC, ou nota de pad, passa
    // a mexer nesse parâmetro e sobrepõe-se ao mapa fixo. CC: os botões rotativos e faders varrem
    // o controlo todo; num interruptor, cada carregadela alterna. Nota: alterna um interruptor
    // ou passa à opção seguinte de uma lista. Guarda-se num ficheiro próprio (vale para todos os
    // presets). A aprendizagem acontece quando a mensagem chega, na thread de áudio.
    // Aprender: a mensagem seguinte fica ligada ao parâmetro. Sem 'juntar', as ligações que ele já tinha
    // saem (o clique direito e o primeiro toque na página); com 'juntar' fica mais uma (v0.80).
    void startMidiLearn (const juce::String& paramId, bool juntar = false);
    // As ligações MIDI (v0.80): cada CC e cada nota manda num parâmetro, com um modo e, nos que variam,
    // um mínimo e um máximo (0..1 do parâmetro). Os CC de origem (MidiMap.h) são ligações como as outras.
    enum ModoMidi { midiAuto = 0, midiAlterna, midiMomentaneo, midiLiga, midiDesliga, midiSeguinte, midiAnterior, numModosMidi };
    struct LigacaoMidi { bool nota = false; int numero = 0, modo = midiAuto; float minimo = 0.0f, maximo = 1.0f; };
    std::vector<LigacaoMidi> ligacoesDe (const juce::String& paramId) const;
    void setLigacaoMidi (const LigacaoMidi&);       // muda o modo e os limites de uma ligação que existe
    void esqueceLigacaoMidi (bool nota, int numero);
    void reporMidiDeOrigem();                       // volta aos CC e pads de origem (os outros saem)
    static juce::String nomeDoModoMidi (int modo);  // «Automático», «Alterna»...
    void cancelMidiLearn() { learnTarget = -1; }
    juce::String getMidiLearnTarget() const;                       // vazio se não estiver a aprender
    juce::StringArray describeMidiFor (const juce::String& paramId) const;   // por exemplo "CC 74", "Nota 36"
    void forgetMidiFor (const juce::String& paramId);
    void forgetAllMidi();
    // A última mensagem MIDI que chegou (v0.80, para a página dos controladores): «CC 74 = 63», «Nota 36»,
    // «Program Change 3»; vazio se nada chegou. O número muda a cada mensagem.
    juce::String ultimaMensagemMidi() const;
    int contadorMidi() const { return midiContador.load(); }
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
    // (v0.73) Os patches do utilizador: 8 lugares na fila «My patches». Cada um guarda o som todo (o modelo
    // NAM dos canais, os pedais ligados e os ajustes) num ficheiro da pasta Patches, ao lado da dos presets,
    // com o nome dado pelo utilizador. Chamar um põe esse som (os pedais que estavam desligados desligam-se).
    static constexpr int numPatches = 8;
    juce::File patchesFolder() const { return presets.getFolder().getParentDirectory().getChildFile ("Patches"); }
    juce::String patchNome (int lugar) const;   // vazio: lugar livre
    juce::File patchFile (int lugar) const { return patchesFolder().getChildFile ("Patch " + juce::String (lugar + 1) + ".bactone"); }
    void patchesMudaram() { renovaProntos(); }   // (v1.07) os ficheiros mudaram por fora (o volume igual)
    static const std::array<const char*, 5> channelKnobIds;   // os botões que cada canal guarda, e onde
    static juce::Identifier knobsProperty (int amp) { return "knobs" + juce::String (amp); }
    bool savePatch (int lugar, const juce::String& nome);
    bool loadPatch (int lugar);
    // (v1.05) Os modelos e as IR dos 8 patches ficam prontos em memória (a janela do programa liga-o).
    void setPatchesProntos (bool);
    patches::Prontos& getProntos() { return prontos; }
    bool renamePatch (int lugar, const juce::String& nome);
    bool removePatch (int lugar);
    int getPatchAtual() const { return patchAtual; }
    // v1.08: gravar por cima do patch que toca, com um toque, e voltar atrás enquanto ninguém gravou outra coisa.
    bool regravaPatch();
    bool desfazRegravacao();
    bool podeDesfazerRegravacao() const { return regravado.lugar >= 0 && regravado.lugar == patchAtual; }
    // v1.07: o nome do som de agora: o do patch ou o do preset, o último que se chamou (vazio: nenhum). Antes, com um
    // patch a tocar, via-se o nome do preset de antes.
    juce::String getSomAtual() const;
    // (v0.85) Cada lugar tem um parâmetro "patch_1".."patch_8" para o MIDI learn: ao passar a ligado,
    // chama o patch (na thread da interface) e volta a desligado.
    static juce::String paramDoPatch (int lugar) { return "patch_" + juce::String (lugar + 1); }

    // (v0.85) COMBO: um conjunto de pedais que só fica ligado enquanto se carrega (no ecrã ou no
    // controlador, parâmetro "combo"), para dar ênfase a um solo. Ao largar, cada pedal volta ao que
    // estava. O conjunto vai no estado e nos patches (propriedade "combo").
    juce::StringArray getCombo() const;
    bool estaNoCombo (const juce::String& id) const { return getCombo().contains (id); }
    void setNoCombo (const juce::String& id, bool dentro);
    bool comboAtivo() const { return comboLigado; }
    void aplicaPedidosDaInterface();   // os patches e o COMBO pedidos (também para os testes)
    void takePresetSnapshot();


    // A carga do áudio, para o cabeçalho do Palco: quanto do tempo de cada bloco o processamento
    // gasta (média e o pior desde a última leitura), quantos blocos passaram do tempo (cada um é
    // um estalido), a taxa de amostragem e o tamanho do último bloco.
    struct Carga { float media = 0.0f, pico = 0.0f; int estouros = 0; double taxa = 0.0; int bloco = 0; };
    Carga getCarga();   // lê e repõe o pico
    // (v1.26) O que gasta cada parte, em média (parte do tempo de cada bloco); os pedais são o resto da cargaMedia.
    enum Parte { parteAmp = 0, partePedalNam, parteOutboard, parteColuna, parteSynth, numPartes };
    std::array<float, numPartes> getPartesDaCarga() const;
    float getCargaMedia() const { return cargaMedia.load(); }

    // Poupança de CPU (v0.34, para portáteis): uma preferência do programa (Estilo › Poupança de
    // CPU, guardada no Palco.json), não do preset. Ligada: a Qualidade do Overdrive e do Fuzz fica
    // em Normal e a Mola usa um tanque só (os dois lados iguais); a janela repinta a metade do
    // ritmo. Desligada, o som é o de sempre, amostra a amostra. Chamar da thread das mensagens.
    void setPoupanca (bool on);
    bool getPoupanca() const { return poupanca.load(); }

    // Medir o ruído para o gate: ouve uns segundos sem tocar; takeLearnedNoise() devolve, uma vez,
    // o pico do ruído (dBFS, à entrada do gate). Ver fx::NoiseGate.
    void learnNoise (double seconds = 2.0) { gate.learn (seconds); }
    bool isLearningNoise() const { return gate.isLearning(); }
    std::optional<fx::NoiseGate::Medida> takeLearnedNoise() { return gate.takeLearned(); }
    // O piso de ruído que o gate aprendeu sozinho (dBFS, NaN enquanto não sabe) e o limiar com
    // que está a abrir (com o Auto, o maior entre o botão e o do piso).
    float gateNoiseFloorDb() const { return gate.noiseFloorDb(); }
    float gateEffectiveThresholdDb() const { return gate.effectiveThresholdDb(); }

    // Volume das IR: cada uma é ajustada a esta energia (a de uma IR à taxa 'sampleRate'), seja
    // qual for o nível a que foi gravada. É a energia da antiga cabine simulada 4x12 (energia
    // vezes taxa de amostragem: 10 400), para as IR soarem como antes de ela sair.
    static double irReferenceEnergy (double sampleRate) { return 10400.0 / sampleRate; }
    static double impulseEnergy (const juce::AudioBuffer<float>& ir);


    juce::AudioProcessorValueTreeState params;
    // v0.98: um parâmetro pelo nome escrito no código (texto fixo), sem a procura na árvore (ver o .cpp).
    std::atomic<float>* rawParam (const char* id) const;
    struct CacheParam { std::atomic<const char*> chave { nullptr }; std::atomic<std::atomic<float>*> valor { nullptr }; };
    static constexpr size_t numCacheParams = 1024;
    mutable std::array<CacheParam, numCacheParams> cacheParams;
    PresetManager presets;
    int patchAtual = -1;   // (v0.73) o último patch chamado ou gravado
    juce::String patchAtualNome;
    void passaAoPatch (int lugar, const juce::String& nome);   // -1: o som deixou de ser o de um patch

    // A ordem do som dos pedais (v0.29: arrastar um pedal no Palco muda-a). Em frente e no loop,
    // estes pedais por qualquer ordem (o EQ gráfico tem o seu "geq_pos"; o delay e o reverb,
    // estéreo, ficam no fim). Fica no estado e nos presets (propriedades "ordemFrente" e
    // "ordemLoop", só quando não é a de sempre, e "ordemV").
    // v0.34: qualquer destes pedais muda de cadeia (em frente <-> loop) e o som segue-o. Um pedal
    // mono no loop depois do chorus soma o estéreo do chorus (como num pedal a sério: ver o LEIA-ME).
    // Ecrã novo (v0.36): o Synth e o Arpeggiator passam a pedais da ordem (em frente, logo a seguir
    // ao compressor) e o Phaser e o Univibe passam para o loop (antes do chorus). Um estado ou um
    // preset de antes (sem "ordemV") abre com a ordem de antes (ver leOrdemDoEstado): soa igual.
    static const std::array<const char*, 10> pedaisFrente;   // pela ordem de sempre
    static const std::array<const char*, 7> pedaisLoop;     // os que se movem no loop, pela ordem de sempre
    static constexpr int numPedaisFrente = (int) std::tuple_size<std::remove_const_t<decltype (pedaisFrente)>>::value;
    static constexpr int numPedaisLoop = (int) std::tuple_size<std::remove_const_t<decltype (pedaisLoop)>>::value;
    static constexpr int numPedaisMoveis = numPedaisFrente + numPedaisLoop;   // índice: os da frente, depois os do loop
    static const juce::StringArray flangerSyncNames, slicerDivNames, slicerPatternNames, slicerPassoNames, phaserModoNames;   // v0.34
    static const std::vector<int>& getOrdemSync (const juce::String& paramId);   // (v1.10) as divisões pela ordem de se mostrarem; vazia nos outros
    static const juce::StringArray movimentoSyncNames;   // v1.08: o Phaser e o Univibe
    // 0: em frente, 1: no loop. Os ids da lista passam para essa cadeia (saem da outra); os que
    // faltam ficam onde estavam, e os que eram dela e não vêm na lista voltam ao fim da sua cadeia
    // de sempre (pela ordem de sempre). Ids desconhecidos ou repetidos não contam.
    void setPedalOrder (int cadeia, const juce::StringArray& ids);
    void setPedalOrders (const juce::StringArray& frente, const juce::StringArray& loop);   // as duas de uma vez
    juce::StringArray getPedalOrder (int cadeia) const;
    int getPedalChain (const juce::String& id) const;   // 0 em frente, 1 no loop, -1 se não é um destes
    void setArpPos (int pos);   // (v0.76) 0 em frente, 1 no loop, 2 em POST (o parâmetro arp_pos, com gesto)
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
    // (v1.19, escolha do utilizador: «apenas 4 pedais disponíveis para o front of amp e loop, e com o espaço que ganharmos metemos
    // o outboard») Quatro por fila. Um estado ou preset de antes com mais: os desligados a mais saem da fila (ficam à espera, com o
    // «+»); os ligados ficam todos (nenhum som se esconde), e a fila mostra-os mais estreitos.
    // filasDeAntes (só os testes de até à v1.18 a ligam, como o botoesComoAntes): as filas de antes, com cinco de origem e seis
    // lugares, e sem o outboard no ecrã. O que esses testes verificam (ordem, arrastar, gavetas, presets) é o mesmo código.
    static inline bool filasDeAntes = false;
    static int maxNaFila() { return filasDeAntes ? 5 : 4; }
    // v1.06: em frente cabem seis (com o pedal NAM a fila de origem já tem cinco, e o «+» tem de ter lugar).
    // v1.16 (pedido do utilizador: o Auto-wah e o pedal NAM «deviam dar para pôr no loop»; a fila do loop já vinha cheia de origem,
    // sem o «+»): no loop também cabem seis.
    static int lugaresDaFila (int) { return filasDeAntes ? 6 : 4; }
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
    std::atomic<int> patchPedido { -1 };
    std::atomic<bool> comboPedido { false }, comboMudou { false };
    bool comboLigado = false;
    juce::StringArray comboGuardados;   // os pedais que o COMBO ligou (os que já estavam ligados não)
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;

    std::atomic<float>* raw (const char* id) { return params.getRawParameterValue (id); }
    void setParam (const char* id, float realValue);
    void restoreExtrasFromState();
    void updateToneStack (bool force);
    void updateBoost (bool on, bool force);
public:
    // Tipos do Boost (boost_type; desde a v0.50 só o Médios soa: o parâmetro fica para ler os presets)
    // e a saturação suave do topo do Nível (acima de 12 dB).
    enum BoostType { boostClean = 0, boostMids = 1, boostTreble = 2, boostFat = 3, boostWarm = 4,
                     boostGermanio = 5, boostTight = 6, boostTransparente = 7, boostFita = 8 };   // os 4 últimos: v0.48
    static const juce::StringArray boostTypeNames, odVoiceNames, odVoice2Names, odDiodeNames, qualityNames, odQualityNames, odSupplyNames,
                                   odSeriesNames, odClipNames, odOpampNames, odLowsNames, odToneTypeNames,
                                   odGainNames, odAlimNames, odStackNames;
    static float boostSaturate (float x);
private:
    void updateReverb (bool force);
    void processDelay (juce::AudioBuffer<float>&, int numCanais, int numAmostras);
    double tempoBpm (double hostBpm) const;     // o andamento das sincronias (Tap, DAW ou metrónomo)
    float delayTimeMs (double hostBpm) const;   // o tempo do delay, livre ou a tempo
    float tremoloHz (double hostBpm) const;
    float autoWahHz (double hostBpm) const;     // v0.98: o LFO do auto-wah, livre ou a tempo     // a velocidade do tremolo, livre ou a tempo
    float movimentoHz (const char* sincronia, const char* velocidade, double hostBpm) const;   // v1.08: a do Phaser e do Univibe
    float flangerHz (double hostBpm) const;     // a velocidade do LFO do flanger, livre ou a tempo (v0.34)
    double slicerPassoHz (double hostBpm) const;   // os passos do slicer por segundo (v0.34)
    void applyExpressionTarget (float pedal);
    int lastExprTarget = -1;
    float lastExprValue = -1.0f;
    std::atomic<float> currentDelayMs { 380.0f };
    std::atomic<float> currentTremoloHz { 5.0f };
    std::atomic<float> currentChorusHz { 0.8f };
    std::atomic<float> currentPhaserHz { 0.6f }, currentUnivibeHz { 1.5f };   // v1.08: idem, do Phaser e do Univibe
    // (v1.10) O Tap manda em todos os efeitos com tempo: quem estiver em «Do TAP» (antes, «Livre») fica com o que se bateu, os outros com a divisão
    // que têm; e rodar a velocidade à mão tira a divisão, como nos pedais. Faz-se na thread da interface (handleAsyncUpdate), para a DAW e o painel o verem.
    void aplicaTap (double bpm);
    void poeLivre (int efeito);
    std::atomic<float> pendingTapBpm { 0.0f };
    std::atomic<int> pendingLivre { 0 };             // um bit por efeito cuja velocidade se rodou por MIDI
    struct RodaVelocidade : public juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override { if (aRodar && rodou != nullptr) rodou(); }
        void parameterGestureChanged (int, bool comeca) override { aRodar = comeca; }
        std::function<void()> rodou;
        bool aRodar = false;
    };
    static constexpr int numEfeitosATempo = 5;
    std::array<RodaVelocidade, (size_t) numEfeitosATempo> rodaVelocidade;
    std::array<int, (size_t) numEfeitosATempo> indiceSincronia {};
    std::array<int, (size_t) numEfeitosATempo> indiceVelocidade {};   // os índices dos parâmetros da velocidade
    int indiceTap = -1;
    std::atomic<float> tempoAgora { 0.0f };
    // O último Tap fica, mude-se de patch ou ligue-se e desligue-se o arpejador, até outro Tap ou até se rodar o BPM.
    std::atomic<float> tapFixo { 0.0f };
    RodaVelocidade rodaBpm;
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
    void processReverb (juce::AudioBuffer<float>&, int numChannels, int numSamples);
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&);   // no máximo currentBlockSize amostras
    juce::MidiBuffer chunkMidiIn, chunkMidiOut;
    void toggleParam (const char* id);

    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void storeChannelKnobs (int amp);
    void recallChannelKnobs (int amp);
    int knobAmp = 0;   // canal a que pertencem os botões que se veem agora

    // MIDI aprendido: para cada CC e nota, o índice do parâmetro (-1 = nenhum).
    int paramIndex (const juce::String& id) const;
    juce::String paramIdAt (int index) const;
    void loadMidiLearn();
    std::array<std::atomic<int>, 128> learnedCC, learnedNote;
    std::array<int, 128> lastCCValue {};   // só na thread de áudio
    struct ExtraMidi { std::atomic<int> modo { 0 }; std::atomic<float> minimo { 0.0f }, maximo { 1.0f }; };
    std::array<ExtraMidi, 128> extraCC, extraNote;
    std::array<bool, 128> momentaneoNote {};   // a nota está carregada (modo momentâneo); só na thread de áudio
    bool learnJuntar = false;
    void semeiaMidiDeOrigem();   // as ligações de origem nos números que estão livres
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
    int indiceExpr = -1;          // o do pedal de expressão ("expr"), que pode ir ao contrário
    std::atomic<int> learnTarget { -1 };
    std::atomic<int> midiUltima { -1 }, midiContador { 0 };   // tipo << 16 | número << 8 | valor
    std::atomic<bool> learnDirty { false };
    juce::File midiLearnFile;
    std::atomic<int> pendingProgram { -1 };
    std::vector<float> presetSnapshot;
    // v1.08: e o que não são parâmetros (os modelos, as IR, a ordem e os pedais das filas, os botões dos outros canais).
    std::vector<juce::var> estadoSnapshot;
    std::vector<juce::var> estadoDoSom() const;
    // A última gravação por cima (regravaPatch), para o Desfazer.
    struct Regravado { int lugar = -1; juce::String antes, depois; std::vector<float> parametros; std::vector<juce::var> estado; } regravado;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    bool prepared = false;   // já houve prepareToPlay

    // Parâmetros
    std::atomic<float> *pGateOn, *pGateThresh, *pBoostOn, *pBoostLevel, *pBoostTreble, *pOdVoice, *pOdBass, *pOdQuality, *pFuzzQuality;
    std::atomic<float> *pAmp, *pInput, *pGain, *pBass, *pMid, *pTreble, *pMaster, *pSaida, *pCab, *pLoopAntes;
    std::atomic<float> *pDelayOn, *pDelayTime, *pDelayFb, *pDelayMix;
    std::atomic<float> *pReverbOn, *pReverbSize, *pReverbMix;
    std::atomic<float> *pArpOn, *pArpPattern, *pArpDivision, *pArpLevel, *pArpSync, *pArpPos;
    std::array<std::atomic<float>*, 16> pSlicerPassos {};   // (v1.23) slicer_p1..slicer_p16
    std::atomic<int> slicerPasso { -1 };
    std::atomic<float> wahAbertura { -1.0f };
    std::array<std::atomic<float>*, 16> pArpPassos {};   // (v0.76) arp_p1..arp_p16
    std::atomic<float> *pOctOn, *pOctLevel, *pOctDry, *pFuzzOn, *pFuzzDrive, *pFuzzTone, *pFuzzLevel;
    std::atomic<float> *pChorusOn, *pChorusRate, *pChorusDepth, *pChorusMix;
    std::atomic<float> *pExpr, *pExprMode, *pExprInvert, *pTunerOn, *pPerChannel;
    std::atomic<float> *pCompOn, *pCompSustain, *pCompLevel, *pLoopLevel, *pMetOn, *pMetLevel, *pMetBpm;
    std::atomic<float>* pLoop1Btn = nullptr;
    fx::CompressorComModos compressor;   // (v1.23) o Limpo é o fx::Compressor de sempre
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
    enum Pedal { pCompressor, pSynth, pArpejo, pOctaver, pFuzz, pOverdrive, pNam, pBoost, pAutoWah, pPitch,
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
    synth::SintePoli synthPoli;
    fx::Bypass synthBypass;
    juce::AudioBuffer<float> synthOut;
    juce::SmoothedValue<float> synthMix;
    juce::SmoothedValue<float> synthNivel;   // (v1.27) o Nível do Synth polifónico (1 = o volume da 1.26)
    // (v1.03) As trocas que se faziam de um salto: o synth sai antes de mudar de sítio, a mistura do chorus
    // desliza, a coluna de cada canal entra e sai em 20 ms (-1 = ainda não soou: começa onde estiver), e o segundo
    // andar do Overdrive entra com o salto do atraso tapado.
    juce::SmoothedValue<float> synthTroca, chorusMixNow;
    int synthPosSoa = -1, odPilhaSoa = -1;
    std::array<float, numAmps> cabineMix {};
    juce::AudioBuffer<float> cabineSeca;
    fx::SemSalto odSalto;
    bool synthEraNovo = false;
    bool synthWasActive = false;
    void blendSynth (float* data, int numSamples, float wetGain, float* lado = nullptr);

    // Arpejador: ouve a guitarra crua (antes da cadeia) e o som entra antes do delay e do reverb.
    arp::Arpeggiator arpeggiator;
    juce::AudioBuffer<float> arpInput, arpOutput;
    // (v0.74) Mistura guitarra/arpejo no sítio do pedal: o ganho da guitarra e o do arpejo.
    juce::SmoothedValue<float> arpSeco, arpMolhado;
    void misturaArpejo (float* d, float* lado, int numSamples, bool comLado);   // 'lado': o lado estéreo, com o mesmo ganho seco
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
    fx::Overdrive overdrive2;   // v0.91 (F3): o 2.º andar do Overdrive (od_stack)
    fx::Overdrive pedalNam;     // v1.06: o pedal NAM (sempre no modo captura)
    // F5: a captura do Overdrive. Quem troca entrega um modelo (entrega, com o capturaLock); a thread de
    // áudio leva-o no início do bloco seguinte (apanha) e passa do antigo ao novo com um crossfade de
    // 40 ms. O antigo volta por uma fila e é apagado por quem troca a seguir: a thread de áudio nunca
    // espera, nunca reserva nem liberta memória.
    class CapturaPedal : public fx::Overdrive::FonteCaptura
    {
    public:
        ~CapturaPedal() override;
        void prepare (double sampleRate, int maxBlockSize);
        void entrega (std::unique_ptr<NamModel> m);   // fora da thread de áudio (com o capturaLock)
        void apanha() override;
        void processa (float* x, int n) override;
        int latencia() const override { return lat.load (std::memory_order_relaxed); }
        bool temModelo() const override { return tem.load (std::memory_order_relaxed); }
        int latenciaPedida() const { return latPedida.load(); }   // a do último entregue
    private:
        struct Troca { std::unique_ptr<NamModel> m; };
        std::atomic<Troca*> entrada { nullptr };
        Troca* atual = nullptr;
        Troca* saindo = nullptr;
        int fade = 0, fadeLen = 1;
        bool tocou = false;
        juce::AbstractFifo lixoFifo { 16 };
        std::array<Troca*, 16> lixo {};
        std::vector<float> velho;
        std::atomic<int> lat { 0 }, latPedida { 0 };
        std::atomic<bool> tem { false };
        void apagaLixo();
        bool reforma (Troca* t);
    };
    CapturaPedal capturaOd;
    // (v1.26) O Volume estável à volta de um efeito que mexe no volume conforme se toca (o outboard, o Compressor): antes() guarda o que entra,
    // depois() acerta o que sai, devagar (a média de 3 s), para não desfazer a compressão. Entra e sai em 50 ms.
    struct Estabiliza
    {
        fx::VolumeIgual igual;
        std::vector<float> entrou, entrouLado;
        bool comLado = false;
        float mistura = 0.0f, passo = 0.0f;
        bool conta = false, quer = false;
        void prepare (double sampleRate, int bloco);
        void antes (const float* d, int n, bool ligado, const float* lado = nullptr);
        void depois (float* d, int n, float nivelDb, float* lado = nullptr);   // nivelDb: o que o botão do Nível põe a mais, que não é para tirar
    };
    Estabiliza estavelComp, estavelPhaser, estavelUnivibe;
    struct Outboard
    {
        CapturaPedal captura;
        fx::Overdrive motor;
        juce::File ficheiro;                                   // com o capturaLock
        std::atomic<bool> a2 { false }, lite { false };
        std::atomic<double> custo { 0.0 };                     // o do Full a 1x (v1.23)
        std::atomic<float>* on = nullptr, *drive = nullptr, *mix = nullptr, *level = nullptr, *estavel = nullptr;
        Estabiliza igual;                                      // (v1.26) o Volume estável
    };
    std::array<Outboard, numOutboards> outboards;
    void processaOutboards (float* d, int numSamples);
    int latenciaOutboards() const;
    juce::CriticalSection capturaLock;
    juce::File capturaOdFile;              // com o capturaLock
    std::atomic<double> capturaNivel { std::numeric_limits<double>::quiet_NaN() };   // input_level_dbu do modelo
    std::atomic<double> capturaCusto { 0.0 };
    std::atomic<bool> capturaA2 { false }, capturaLite { false };   // a captura é um A2, e qual dos dois toca (v1.02)
    float capturaCalibracaoDb() const;
    int latenciaPedais();       // o atraso da Qualidade do Fuzz e do Overdrive (os dois andares)
    std::vector<float> odParalelo;      // F3: o 2.º andar em paralelo (do tamanho do bloco)
    fx::Tremolo tremolo;
    fx::Phaser phaser;
    fx::Univibe univibe;
    fx::Flanger flanger;           // v0.34
    fx::AutoWah autoWah;
    fx::PitchShifter pitchShifter;
    fx::Slicer slicer;
    fx::ParametricEq parametricEq;
    juce::dsp::Chorus<float> chorus, chorusRight;   // duas vozes: chorus estéreo
    fx::Bypass chorusBypass;
    int chorusEnche = -1;   // ao ligar o chorus: amostras que faltam para as linhas de atraso se encherem
    fx::ChorusLargo chorusLargo;                    // (v1.11) o modo Largo
    juce::SmoothedValue<float> chorusLargoMix;      // 0 o Clássico, 1 o Largo
    float chorusForca = 1.3f;                       // quanto se reforçam as vozes do Largo
    int chorusModoEspera = 0;                       // a trocar de modo: amostras até o que entra ter som nas linhas
    juce::AudioBuffer<float> chorusEsq;             // as vozes do Largo (esquerda e direita) e o lado que vem de trás
    juce::AudioBuffer<float> chorusDry, chorusSide;
    juce::SmoothedValue<float> exprVolume;
    juce::SmoothedValue<float> saidaGanho;   // o Output (v1.05)

    // Pedais
    // A carga do áudio (ver getCarga): escrita na thread de áudio, lida pela janela.
    struct MedeCarga;
    struct MedeParte;
    std::array<juce::int64, numPartes> partesGasto {};   // (só na thread de áudio)
    std::array<std::atomic<float>, numPartes> partesMedia {};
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
    std::atomic<int> humAuto { 0 };   // o filtro de zumbido em Auto: a corrente que o gate reconheceu
    std::atomic<float> pisoGuardado { std::numeric_limits<float>::quiet_NaN() };
    // Tira a tensão contínua que um modelo NAM pode deixar à saída (passa-alto de 1.ª ordem, 5 Hz).
    // O filtro corre sempre (o estado acompanha o som) e entra e sai em 20 ms: sem modelo, a
    // guitarra passa direta, como sempre, e as trocas de modelo não dão saltos.
    float dcX1 = 0.0f, dcY1 = 0.0f, dcCoef = 0.999f, dcMistura = 0.0f, dcPasso = 0.001f;
    // Os filtros do Boost e do equalizador do amp deslizam (ver fx::BiquadSuave): mexer no Foco,
    // no Tipo, ligar o Boost ou rodar os Graves/Médios/Agudos não estala.
    fx::BiquadSuave boostLow, boostMid;
    // O que os filtros do Boost estão a fazer, suavizado: prateleira (Hz, dB), bossa (Hz, Q, dB).
    std::array<juce::SmoothedValue<float>, 5> boostFiltro;
    void processBoostFilters (float* d, int n);
    juce::dsp::Gain<float> boostGain;
    int lastBoostOn = -1;
    juce::SmoothedValue<float> boostSat;   // quanto da saturação do topo entra (0 até aos 12 dB)
    adaa::SecondOrder boostAdaa;
    fx::LimitadorSaida limitadorSaida;     // (v1.16) baixa o volume quando a saída se mantém acima do teto, antes do corte suave
    float boostAtraso = 0.0f;              // a amostra anterior: o ADAA de 2.ª ordem atrasa uma, e a parte direita atrasa igual           // o anti-aliasing da saturação do topo (só no resíduo)
    // (v1.18) O Tom do Compressor: agudos (prateleira a 2,5 kHz, ±8 dB) e graves (a 250 Hz, metade e ao contrário).
    static constexpr double compTomAgudosHz = 2500.0, compTomGravesHz = 250.0;
    static constexpr float compTomMaxDb = 8.0f;
    fx::Prateleira compTomAgudos, compTomGraves;
    fx::Prateleira octNudge;      // (v1.16) o «200 Hz Nudge» do Octaver: um sino a 200 Hz, ±12 dB, à saída do pedal
    fx::Prateleira boostGraves;   // os Graves (v0.95): prateleira de graves a 150 Hz, ±12 dB
    fx::Prateleira boostAgudos;   // os Agudos (ver Pedais.h)
    static double boostResiduo (double x);
    static double boostResiduoAntiderivada (double x);
    static double boostResiduoAntiderivada2 (double x);   // a 2.ª primitiva (ADAA de 2.ª ordem)
    // (v1.22, o «booster de luxo») A Voz (quatro circuitos de referência), o Tight (corta os graves antes do ganho, como o andar de
    // entrada de um overdrive de médios: uma prateleira de 1.ª ordem, -21,6 dB em baixo, com o canto dos 40 aos 720 Hz) e a Cor
    // (a saturação de um pré-amplificador: o joelho é um nível, não uma posição do botão, por isso as notas fracas saem limpas e
    // as fortes arredondam; cada voz satura mais de um lado do que do outro, o que dá harmónicos pares).
public:
    enum BoostVoz { vozLimpa = 0, vozMedios = 1, vozAgudos = 2, vozGorda = 3, numVozesBoost = 4 };
    static const juce::StringArray boostVozNames;
    static constexpr float boostTightFundoDb = -21.6f;   // 1/12: o que um andar de 4,7 kOhm + 51 kOhm deixa passar em baixo
    static float boostTightHz (float botao) { return 40.0f * std::pow (18.0f, juce::jlimit (0.0f, 10.0f, botao) * 0.1f); }
    // O joelho da Cor (dBFS, depois do Level): +2 com o botão a 0 (nunca lá chega) a -20 com ele a fundo.
    static float boostCorJoelhoDb (float botao) { return 2.0f - 2.2f * juce::jlimit (0.0f, 10.0f, botao); }
    // O volume que a Cor devolve (dB), medido com a guitarra dos testes (volume K, Level a 6 dB): até meio do botão a saturação
    // não tira volume que se ouça; daí para cima tira até 2,4 dB, e é isso que volta.
    static float boostCorCompensaDb (float botao) { const float t = juce::jlimit (0.0f, 1.0f, (botao - 5.0f) * 0.2f); return 2.4f * t * t; }
    // Quanto cada voz satura mais de um lado (em partes do joelho; 0 = igual dos dois lados).
    static float boostCorDesvio (int voz)
    {
        static constexpr float d[numVozesBoost] { 0.0f, 0.08f, 0.30f, 0.20f };
        return d[(size_t) juce::jlimit (0, numVozesBoost - 1, voz)];
    }
private:
    juce::SmoothedValue<float> boostTightMistura, boostTightPolo, boostCorK, boostCorB, boostCorPresenca, boostCorGanho;
    float boostTightLp = 0.0f, boostCorEnv = 0.0f, boostCorDc = 0.0f, boostCorAtaque = 0.0f, boostCorLarga = 0.0f, boostCorKDc = 0.0f;
    void processBoostTight (float* d, int n, bool on);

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
    int64_t gateFechadoAmostras = 0;         // há quantas amostras o gate está fechado de todo (v0.77)
    std::atomic<int64_t> namBlocosDormidos { 0 };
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
    std::array<std::atomic<bool>, numAmps> irForcada {};
    static juce::Identifier irForcadaProperty (int amp) { return "irForcada" + juce::String (amp); }

    // Latência. Um modelo NAM reamostrado atrasa o som; ao anfitrião anuncia-se a maior dos três
    // canais, e o caminho mais rápido (outro modelo, ou a guitarra direta) espera a diferença
    // (alignAmpPath), para o som não mudar de sítio ao trocar de canal. Os valores de cada canal
    // ficam em atómicos para ninguém precisar de tocar nos modelos para os ler.
    std::array<std::atomic<int>, numAmps> namLatencies {};
    std::array<std::atomic<double>, numAmps> namResampleRates {};
    std::array<std::atomic<double>, numAmps> namInputLevels {};   // NaN: não há nível (ver o construtor)
    std::atomic<bool> calibrationOn { false };
    std::atomic<bool> calibrationAsked { false };
    std::atomic<double> interfaceDbu { 12.0 };
    std::atomic<double> namNivelTipico { std::numeric_limits<double>::quiet_NaN() };
    std::atomic<bool> nivelTipicoLido { false };
    juce::File namBibliotecaPasta { biblioteca::pastaNam() };
    juce::File calibrationFile;
    void loadCalibration();
    std::atomic<int> namQualidade { 0 };
    std::atomic<bool> namA2Lite { false };
    std::atomic<int> namA2Modo { 0 };
    std::atomic<int> namTetoAuto { 4 };
    int cargaAltaSegundos = 0;
    std::atomic<int> synthLeveAuto { 0 };
    int folgaSynth = 0;
    bool synthAdapta() const;   // a tocar, e com o degrau entregue ao automático
    int folgaSegundos = 0, esperaSubir = 20;   // (v1.23) subir: há quanto tempo há folga, e quanto se espera por ela
    bool subiuNesta = false;
    std::array<std::atomic<double>, numAmps> namCustos {};   // o do Full a 1x
    std::atomic<bool> aAjustar { false };
    void ajustaAoPc();                         // desce até os modelos caberem (só o automático)
    bool degrauAbaixo (int& teto, bool& lite) const;   // o degrau seguinte, ou falso se não há
    bool degrauAcima (int& teto, bool& lite) const;
    bool tocaA2() const;
    int maisFasesPedidas() const;              // 4 com um modelo de muito ganho nos canais, 2 com outro, 1 sem nenhum
    void timerCallback() override;             // de segundo a segundo: o automático, mesmo com a janela fechada
    std::atomic<int> cargaBlocos { 0 };        // blocos tocados (parado, a carga é antiga)
    std::atomic<float> picoDoAutomatico { 0.0f };
    int blocosVistos = 0;
    int estourosVistos = 0;                    // (v1.26) as falhas de áudio já contadas pelo automático
    unsigned falhasRecentes = 0;               // um bit por segundo, o de agora à direita
    // Subir quando os modelos passam a gastar menos CPU: esquece o que o automático aprendeu com o motor de antes.
    static constexpr int versaoDoMotorNam = 3;   // 2: v1.04, NamWaveNetRapido.cpp; 3: v1.26, os pesos repetidos
    int aprendidoSessoes = 0;       // em quantas sessões o automático teve de descer neste PC (até 2; v1.03)
    bool aprendidoNesta = false;    // já desceu nesta
    std::array<std::atomic<double>, numAmps> namDistorcoes {};
    std::array<std::atomic<bool>, numAmps> namA2s {};
    std::array<std::atomic<bool>, numAmps> namTem {};    // o canal tem um modelo
    bool namTemModelo (int amp) const { return amp >= 0 && amp < numAmps && namTem[(size_t) amp].load(); }   // o modelo do canal é um A2 (Full e Lite)
    juce::File namQualityFile;
    void gravaQualidade();      // o fator e a escolha dos A2, no ficheiro
    void recarregaModelos();    // os modelos dos canais outra vez (com a Qualidade e o A2 de agora)
    std::array<std::atomic<int>, numAmps> namFases {};
    float namDriveDb (int amp) const;
    void processaAperto (float* x, int n, int amp);   // o «Aperto» antes do modelo
    std::atomic<float>* pAperto = nullptr;
    std::array<fx::BiquadSuave, numAmps> apertoFiltro;
    std::array<float, numAmps> apertoAtual {};   // a frequência de agora (0 = nunca ligado)   // o Gain e a calibração: o que entra no modelo do canal, em dB
    std::atomic<int> totalLatency { 0 };
    std::atomic<int> pedalLatency { 0 };     // a que a Qualidade do Overdrive e do Fuzz junta
    std::atomic<bool> latencyDirty { false };
    // Dois atrasos por canal: o do caminho que toca e, durante um crossfade de modelos, o do que
    // sai (cada um com a sua história). Numa troca, o novo caminho fica com o outro, limpo.
    struct Alinhamento { std::vector<float> buffer; int write = 0; };   // potência de 2
    std::array<std::array<Alinhamento, 2>, numAmps> alinhamentos;
    std::array<int, numAmps> alinhamentoAtual {};
    void storeNamInfo (int amp, const NamModel* model);
    void updateLatency();
    void alignAmpPath (Alinhamento& a, float* data, int numSamples, int pathLatency);

    int latenciaDoCanal (int amp) const;
    // O caminho NAM do canal: o modelo (ou o som direto) e o crossfade de uma troca, já alinhado à
    // latência total. Devolve se algum modelo soa.
    bool processNam (float* data, int numSamples, int amp);

    // Cabine: uma convolução por canal. Só a do canal ativo trabalha; ao trocar de canal, a que
    // entra começa limpa (sem restos da última vez que tocou).
    std::array<juce::dsp::Convolution, numAmps> convolutions;
    std::array<std::atomic<bool>, numAmps> irLoaded {};
    std::array<patches::ChaveIr, numAmps> irNoCanal;   // thread das mensagens: a IR que lá está, tal como foi preparada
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
    patches::Prontos prontos;
    patches::Pedido pedidoDosProntos (bool comFicheiros) const;   // com as definições de agora
    void renovaProntos();
    void apanhaIrs();         // thread de áudio
    void apagaIrsUsadas();    // thread das mensagens
    int lastCabAmp = -1;
    // Troca de canal: durante namFadeLength amostras, o canal que sai continua a tocar (modelo e IR)
    // e cruza-se com o que entra, à saída dos modelos e à saída das IR.
    int canalSaindo = -1, canalFade = 0;
    std::vector<float> canalSaida, canalGanho;   // do tamanho do bloco: o som do canal que sai e o ganho do que entra
    juce::AudioBuffer<float> irSaida;            // a cabine do canal que sai
    // (v0.96) Loop antes da coluna: os pedais do loop correm entre o amp e a coluna, e o lado estéreo
    // (chorus, flanger) passa pela mesma coluna, no 2.º canal da Convolution (o JUCE dá-lhe a mesma IR
    // mono). ladoResta conta as amostras que o lado ainda tem de passar pela coluna depois do último
    // lado com som (a cauda); a 0, o 2.º canal está limpo e a coluna volta a correr só com o meio.
    juce::AudioBuffer<float> irSaidaLado, ladoCauda;
    bool loopAntesSoa = false;
    int loopTrocaEspera = 0;   // depois de mudar de sítio, o loop fica calado mais um pouco (a memória dos pedais)
    int ladoResta = 0;
    static constexpr double ladoCaudaS = 2.1;   // as IR têm no máximo 2 s (loadImpulseResponse)
    static juce::Identifier irProperty (int amp) { return "irPath" + juce::String (amp); }
    static juce::Identifier irBProperty (int amp) { return "irB" + juce::String (amp); }

    // (v1.23) Thread das mensagens: as duas IR de cada canal, já preparadas, para as voltar a misturar quando o botão roda.
    bool irPreparada (const juce::File&, patches::IrPronta&, patches::ChaveIr&);
    void entregaIr (int amp);
    std::array<std::array<patches::IrPronta, 2>, numAmps> irsDoCanal;
    std::array<patches::ChaveIr, numAmps> irBNoCanal;
    std::atomic<bool> haSegundaIr { false };
    std::atomic<float> misturaFeita { -1.0f };   // a mistura das IR que lá estão
    int misturaEspera = 0;                       // thread de áudio: não se pede mais do que ~20 vezes por segundo
    fx::CortesColuna cortesColuna;
    fx::ConeColuna coneColuna;
    fx::CorpoColuna corpoColuna;
    std::array<std::atomic<float>, numAmps> corpoDaIr {}, corpoDoNam {};   // o acerto de volume do Corpo: com a IR, ou só com o modelo
    fx::SalaColuna salaColuna;
    fx::DobraColuna dobraColuna;

    void processaCabine (int canal, bool usouModelo, float* d, int n, float* lado = nullptr);   // thread de áudio: a IR do canal

    // Efeitos
    // O delay (v0.62): um só, em estéreo quando há dois canais (ver o Delay.h).
    fx::Delay delay;
    fx::Delay::Ajustes delayAjustes() const;
    // (v0.84) A cauda ao mudar de preset: as repetições do preset que sai acabam noutra instância,
    // com os ajustes dele e sem entrada; o delay do preset novo começa vazio.
    fx::Delay delayCauda;
    fx::DelayReverso delayReverso;   // (v1.12) o tipo Reverso
    fx::Delay::Ajustes ajustesCauda, ultimosAjustesDelay;
    std::atomic<int> trocasDePreset { 0 };
    int trocasDePresetVistas = 0;
    float pingPongAgora() const;   // 0 a 1: a Largura (o "delay_mode" antigo em Ping-pong = 1)

    // Reverb: o Hall (fx::ReverbAlgoritmico); o wet sai com a Mistura em reverbWetGain.
    faixa::Leitor leitorFaixa;
    fx::ReverbAlgoritmico reverbAlg;
    // (v1.12) Um 2.º modo ao mesmo tempo ("reverb_mode2"; 0 = nenhum, o de sempre): outro reverb igual, com a mesma entrada e o mesmo
    // Tamanho; os dois misturam-se pela potência ("reverb_bal"). Entra e sai em rampa (50 ms).
    fx::ReverbAlgoritmico reverbAlg2;
    juce::SmoothedValue<float> reverb2Gain, reverb2Bal;
    bool reverb2Ativo = false;
    // (v1.27) Calados, os reverbs vão-se limpando uma peça por bloco: ligá-los já não limpa tudo de uma vez.
    bool reverbLimpo = false, reverb2Limpo = false, reverbDelayLimpo = false;
    int reverb2Modo = 0;
    fx::ReverbAlgoritmico::Ajustes reverbAjustes;
    juce::SmoothedValue<float> reverbWetGain;
    bool reverbAlgAtivo = false;
    float lastRevOn = -1.0f, lastRevSize = -1.0f, lastRevMix = -1.0f, lastRevPre = -1.0f;
    // (v0.84) Desligar o reverb (ou um preset sem ele) só fecha a entrada: a cauda acaba com a
    // Mistura que tinha. reverbEntra é a entrada (0 ou 1, com rampa); revMixLigado, a última Mistura
    // com o reverb ligado; revSilencio, há quantas amostras a cauda está calada.
    juce::SmoothedValue<float> reverbEntra;
    float revMixLigado = 0.0f;
    bool revCauda = false;
    juce::int64 revSilencio = 0;
    juce::SmoothedValue<float> reverbDry, reverbPredelay;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> reverbDelay;
    juce::AudioBuffer<float> reverbWet, reverbIn, reverbWet2;
    // v0.49: corte de graves e de agudos na cauda do reverb (só correm com um deles fora do extremo).
    std::array<fx::BiquadSuave, 2> reverbCorteG, reverbCorteA;
    double reverbCorteTaxa = 0.0;   // a taxa para que os dois filtros foram feitos
    float reverbCorteFeito = -1.0f;   // o corte de agudos com que o filtro foi feito (v0.86: pelo Tom)
    // v0.86: o ducking do reverb (a envolvente do que entra) e as suas constantes.
    float revEnvolvente = 0.0f, revKAtaque = 0.0f, revKLargar = 0.0f;
public:
    // Os cortes da cauda do reverb, fixos desde a v0.60 (antes eram dois botões do pedal). v0.86: o
    // de agudos vai com o Tom (a meio, 1,2 kHz; na Mola, 3 x mais alto).
    static constexpr float reverbCorteGraves = 100.0f, reverbCorteAgudos = 1200.0f;
    static float corteAgudosDoTom (float tom, int modo);   // tom de 0 a 100
private:
    void cortaReverb (int numChannels, int numSamples);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneProcessor)
};
