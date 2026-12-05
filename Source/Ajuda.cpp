#include "Ajuda.h"

#include <map>

// Os textos da ajuda, tirados do que o código de cada efeito faz (ver Pedais.h, Delay.h,
// Reverb.h, Sintetizador.h, Arpejador.h e o LEIA-ME). Para um painel ou um botão novo: mais uma
// linha aqui, nas duas línguas (há um teste que lista os que faltam).
namespace ajuda
{
namespace
{
    struct Texto { const char* pt; const char* en; };

    const std::map<juce::String, Texto>& paineis()
    {
        static const std::map<juce::String, Texto> m {
            { "AMP", { "O amplificador: três canais (Clean, Crunch e Lead), cada um com o seu modelo NAM e a sua IR de cabine. "
                       "O Drive é o nível que entra no modelo; os Graves, Médios e Agudos e o Master vêm depois dele. "
                       "Um toque num canal escolhe-o; os botões são os do canal que está a tocar.",
                       "The amplifier: three channels (Clean, Crunch and Lead), each with its own NAM model and cabinet IR. "
                       "Drive is the level going into the model; Bass, Mid, Treble and Master come after it. "
                       "Tap a channel to pick it; the knobs belong to the channel that is playing." } },
            { "COMPRESSOR", { "Compressor de pedal: baixa as notas fortes e sobe as fracas, para o som ficar mais igual e as notas durarem mais. "
                              "Fica à frente dos outros pedais. Com a Mistura abaixo de 100 % junta o som direto (compressão em paralelo), que guarda o ataque da palheta.",
                              "Pedal compressor: it turns loud notes down and quiet ones up, so the sound is more even and notes last longer. "
                              "It sits before the other pedals. With Mix below 100 % it blends in the dry sound (parallel compression), which keeps the pick attack." } },
            { "OCTAVER", { "Junta à guitarra a mesma nota uma oitava abaixo (e, se quiseres, duas abaixo ou uma acima). Toca uma nota de cada vez: com acordes fica confuso. "
                           "Clássico é o divisor dos pedais analógicos, gordo e sujo; Moderno é mais limpo e segue melhor as notas. "
                           "As três teclas do mosaico ligam a oitava abaixo, cortam o som direto e ligam a oitava acima.",
                           "Adds the same note one octave below (and, if you want, two below or one above). Play one note at a time: chords get messy. "
                           "Classic is the divider of analogue pedals, fat and dirty; Modern is cleaner and tracks notes better. "
                           "The tile's three keys turn on the octave below, cut the dry sound and turn on the octave above." } },
            { "FUZZ", { "Fuzz: uma distorção muito forte, quase quadrada, com muito sustain. "
                        "Fica à frente do amp; soa melhor num canal limpo ou com pouco ganho.",
                        "Fuzz: a very strong, almost square distortion with lots of sustain. "
                        "It sits before the amp; it sounds best into a clean or low-gain channel." } },
            { "BOOST", { "Sobe o volume que entra no amp, para o empurrar para mais distorção ou para um solo. "
                         "O Tipo muda a cor: Clean só sobe o volume, os outros mexem nos graves, nos médios ou nos agudos. "
                         "Acima de 12 dB o próprio boost começa a saturar um pouco.",
                         "Raises the level going into the amp, to push it into more distortion or for a solo. "
                         "Type changes the colour: Clean only adds volume, the others shape the bass, mids or treble. "
                         "Above 12 dB the boost itself starts to saturate a little." } },
            { "OVERDRIVE", { "Overdrive: uma distorção suave, como os pedais que se põem à frente de um amp. "
                             "A Voz escolhe o circuito (Suave, Médios, Transparente, Clássico, Corte duro) e os Díodos, nos dois últimos, a forma do corte. "
                             "Com o Nível a 5 o volume fica perto do da guitarra sem pedal, com qualquer Drive.",
                             "Overdrive: a smooth distortion, like the pedals you put before an amp. "
                             "Voice picks the circuit (Smooth, Mids, Transparent, Classic, Hard clip) and Diodes, on the last two, the shape of the clipping. "
                             "With Level at 5 the volume stays close to the guitar without the pedal, at any Drive." } },
            { "PHASER", { "Phaser de 4 andares, como os pedais dos anos 70: dois vales no som que sobem e descem devagar e dão aquele «whoosh». "
                          "Fica à frente do amp.",
                          "4-stage phaser, like the 70s pedals: two notches in the sound that sweep up and down and give that \"whoosh\". "
                          "It sits before the amp." } },
            { "UNIVIBE", { "Univibe: o «vibrato de lâmpada» dos anos 60, um pulsar mais largo e irregular do que o do phaser. "
                           "Em Chorus mistura o som direto com o tratado; em Vibrato só se ouve o tratado, e a nota oscila de altura.",
                           "Univibe: the 60s \"lamp vibrato\", a wider and less regular pulse than a phaser. "
                           "Chorus mixes the dry sound with the effect; Vibrato plays only the effect, so the pitch wobbles." } },
            { "AUTO-WAH", { "Auto-wah: um wah que se mexe sozinho com a força da palhetada, sem pedal. "
                            "Um filtro abre (ou fecha, com o Sentido em Desce) quando tocas mais forte e volta quando a nota baixa. "
                            "Fica à frente do amp.",
                            "Auto-wah: a wah that moves by itself with how hard you pick, no pedal needed. "
                            "A filter opens (or closes, with Direction set to Down) when you play harder and comes back as the note fades. "
                            "It sits before the amp." } },
            { "PITCH", { "Pitch: junta à guitarra a mesma nota transposta, de duas oitavas abaixo a duas acima. "
                         "Pensado para notas soltas; com acordes fica confuso. Com poucos cents de Afinação fina e a nota igual, dobra a guitarra (detune).",
                         "Pitch: adds the same note shifted, from two octaves down to two octaves up. "
                         "Made for single notes; chords get messy. With the same note and a few cents of Fine tune, it doubles the guitar (detune)." } },
            { "FLANGER", { "Flanger: soma o som a uma cópia com um atraso muito curto que varia sem parar, e dá o «avião a jato». "
                           "Com a Sincronia lenta e a Realimentação alta o varrimento fica a tempo da música. Fica no loop, em estéreo.",
                           "Flanger: adds a copy with a very short, constantly changing delay, which gives the \"jet plane\" sound. "
                           "With a slow Sync and high Feedback the sweep follows the tempo. It sits in the loop, in stereo." } },
            { "SLICER", { "Slicer: corta o som a tempo, num padrão de passos que soam e passos calados (um tremolo rítmico). "
                          "Segue o andamento do Tap, da DAW ou do metrónomo. O volume médio fica o mesmo com o pedal ligado.",
                          "Slicer: chops the sound in time, in a pattern of steps that play and steps that are silent (a rhythmic tremolo). "
                          "It follows the Tap, DAW or metronome tempo. The average volume stays the same with the pedal on." } },
            { "PARAM EQ", { "Equalizador paramétrico no loop (depois do amp): graves e agudos em prateleira, médios em sino com a frequência e a largura à escolha, "
                            "e dois filtros para cortar as pontas. Com os ganhos a 0 dB e os filtros nos extremos não mexe no som. A curva mostra o que está a fazer.",
                            "Parametric EQ in the loop (after the amp): bass and treble shelves, a mid bell with adjustable frequency and width, "
                            "and two filters to cut the extremes. With the gains at 0 dB and the filters at their ends it leaves the sound alone. The curve shows what it does." } },
            { "TREMOLO", { "Tremolo: o volume sobe e desce sem parar. "
                           "A Onda escolhe o feitio (suave, triangular ou a cortar, quadrada) e a Sincronia põe-no a tempo do Tap.",
                           "Tremolo: the volume goes up and down continuously. "
                           "Wave picks the shape (smooth, triangle or choppy square) and Sync locks it to the Tap tempo." } },
            { "DELAY", { "Delay: repete o que tocaste depois de um tempo. "
                         "A Voz escolhe o carácter: Digital (limpo), Fita (com oscilações e repetições cada vez mais escuras) ou Analógico (escuro e quente). "
                         "Repetições acima de 100 % fazem o delay auto-oscilar, preso por um limitador.",
                         "Delay: repeats what you played after a while. "
                         "Voice picks the character: Digital (clean), Tape (wobbly, each repeat darker) or Analogue (dark and warm). "
                         "Feedback above 100 % makes the delay self-oscillate, held by a limiter." } },
            { "REVERB", { "Reverb: o som de uma sala à volta da guitarra. Sala, Plate e Hall são algorítmicos; a Mola é o tanque dos amplificadores antigos, com o seu «drip». "
                          "O Shimmer junta à cauda uma oitava (ou quinta) acima, e o Hold congela a cauda para tocares por cima.",
                          "Reverb: the sound of a room around the guitar. Room, Plate and Hall are algorithmic; Spring is the tank of old amps, with its \"drip\". "
                          "Shimmer adds an octave (or fifth) above to the tail, and Hold freezes the tail so you can play over it." } },
            { "CHORUS", { "Chorus: junta uma cópia ligeiramente desafinada e atrasada, que oscila devagar. O som fica mais largo, em estéreo.",
                          "Chorus: adds a slightly detuned, delayed copy that moves slowly. The sound gets wider, in stereo." } },
            { "SINTETIZADOR", { "Sintetizador de guitarra: transforma o que tocas numa onda de sintetizador e mistura-a com a guitarra. "
                                "A Quadrada e a Oitava abaixo seguem logo, até com acordes; o Dente de serra e o Pad são só para notas soltas. "
                                "O filtro abre com a força da palheta.",
                                "Guitar synth: turns what you play into a synth wave and blends it with the guitar. "
                                "Square and Octave down follow instantly, even with chords; Saw and Pad are for single notes. "
                                "The filter opens with how hard you pick." } },
            { "ARPEJO", { "Arpejador: ouve o acorde que tocas e o andamento das tuas palhetadas, e toca esse acorde nota a nota, em ciclo, num som próprio (e em notas MIDI). "
                          "Toca alguns ataques a tempo para ele apanhar o andamento.",
                          "Arpeggiator: it listens to the chord you play and the tempo of your strums, and plays that chord note by note, in a loop, with its own sound (and as MIDI notes). "
                          "Play a few strums in time so it can pick up the tempo." } },
            { "COLUNA NATIVA", { "A coluna nativa é uma coluna de guitarra feita no próprio programa, sem IR: escolhe a coluna (aberta ou fechada, 1 a 4 altifalantes), o altifalante e até três micros. "
                                 "Arrasta cada micro no altifalante: ao centro soa mais brilhante, na borda mais escuro; de lado, mais longe tem menos graves (o efeito de proximidade) e chega mais tarde, e inclinado perde agudos. "
                                 "Dois micros a distâncias diferentes somam-se com um pente (uns vales nos médios e agudos), como num estúdio; «Alinhar os micros» tira-o e «Fase invertida» troca os vales de sítio. "
                                 "Com o amp muito alto, o altifalante parte-se como um verdadeiro (o cone chega ao fim do curso nos graves, os picos arredondam, a bobina aquece e comprime): «Breakup» diz quão cedo (5 de origem: com o volume normal não se ouve; o vintage parte mais cedo, o moderno mais tarde). "
                                 "O volume fica sempre o de uma IR, para comparar de ouvido.",
                                 "The native cabinet is a guitar cabinet made inside the program, no IR needed: pick the cabinet (open or closed back, 1 to 4 speakers), the speaker and up to three mics. "
                                 "Drag each mic on the speaker: at the centre it sounds brighter, at the edge darker; from the side, further away it has less bass (proximity effect) and arrives later, and angled it loses treble. "
                                 "Two mics at different distances add up with a comb (some notches in the mids and highs), as in a studio; \"Align the mics\" removes it and \"Phase inverted\" moves the notches. "
                                 "With the amp very loud, the speaker breaks up like a real one (the cone reaches the end of its travel in the bass, the peaks round off, the voice coil heats up and compresses): \"Breakup\" sets how early (5 by default: at normal volume you don't hear it; the vintage one breaks up earlier, the modern one later). "
                                 "The volume always matches an IR, so you can compare by ear." } },
            { "LOOPER", { "Looper: grava uma frase e repete-a, para tocares por cima. "
                          "Um botão faz tudo: grava, toca, sobrepõe camadas e volta a tocar. PARAR guarda o loop em silêncio; DESFAZER tira a última camada. "
                          "O metrónomo ajuda a gravar a tempo.",
                          "Looper: records a phrase and repeats it so you can play over it. "
                          "One button does it all: record, play, overdub and play again. STOP keeps the loop silent; UNDO removes the last layer. "
                          "The metronome helps you record in time." } },
            { "GATE", { "Corta o ruído quando não estás a tocar. Ouve a guitarra limpa à entrada e baixa o volume à saída do amp, onde está o chiado. "
                        "Com o Auto o limiar acompanha sozinho o ruído da tua placa; MEDIR O RUÍDO faz o mesmo de uma vez. "
                        "Aqui ficam também a redução de chiado e o filtro do zumbido da corrente.",
                        "Cuts the noise when you are not playing. It listens to the clean guitar at the input and turns the volume down after the amp, where the hiss is. "
                        "With Auto the threshold follows your interface's noise by itself; MEASURE NOISE does the same in one go. "
                        "The hiss reduction and the mains hum filter live here too." } },
            { "MIDI", { "O que o programa manda para fora por MIDI: o relógio (para outros aparelhos seguirem o andamento) e um Program Change ao carregar este preset.",
                        "What the program sends out over MIDI: the clock (so other gear follows the tempo) and a Program Change when this preset loads." } },
            { "EQ", { "Equalizador gráfico de 5 ou 10 bandas, até 12 dB para cima ou para baixo em cada uma. "
                      "Pode ficar à frente do amp, no loop (depois do modelo) ou no fim de tudo (Post). Com tudo a 0 dB não mexe no som.",
                      "Graphic EQ with 5 or 10 bands, up to 12 dB up or down each. "
                      "It can sit before the amp, in the loop (after the model) or at the very end (Post). With everything at 0 dB it leaves the sound alone." } },
            { "TAP", { "O tempo: toca no mosaico TAP ao ritmo da música e o delay, o tremolo e o arpejador sincronizados seguem esse andamento. "
                       "Aqui ligas o metrónomo, o andamento e o volume dele.",
                       "Tempo: tap the TAP tile in time with the music and the synced delay, tremolo and arpeggiator follow that tempo. "
                       "Here you turn on the metronome and set its tempo and volume." } },
            { "AFINADOR", { "O afinador está sempre a ouvir; ligá-lo só silencia a saída. Escolhe a afinação para ele mostrar a corda mais próxima e a nota certa, "
                            "e o Lá de referência (440 Hz é o normal). "
                            "Aqui ficam também as opções do pedal de expressão.",
                            "The tuner is always listening; turning it on only mutes the output. Pick a tuning so it shows the nearest string and its target note, "
                            "and the reference A (440 Hz is standard). "
                            "The expression pedal options live here too." } },
        };
        return m;
    }

    const std::map<juce::String, Texto>& parametros()
    {
        static const std::map<juce::String, Texto> m {
            // Amp
            { "gain", { "O nível que entra no modelo NAM (ou o ganho do pré do amp nativo): mais Drive, mais distorção.", "The level going into the NAM model (or the native amp's preamp gain): more Drive, more distortion." } },
            { "bass", { "Os graves, depois do modelo.", "Bass, after the model." } },
            { "mid", { "Os médios, depois do modelo.", "Mids, after the model." } },
            { "treble", { "Os agudos, depois do modelo.", "Treble, after the model." } },
            { "master", { "O volume do canal, depois do modelo e do equalizador.", "The channel volume, after the model and the EQ." } },
            { "input", { "O ganho da entrada, antes de tudo (de -24 a +24 dB): para acertar uma guitarra com pouco ou muito sinal.",
                         "Input gain, before everything (-24 to +24 dB): to match a guitar with a weak or hot signal." } },
            { "per_channel", { "Ligado, cada canal guarda os seus botões (Drive, EQ e Master); desligado, os três partilham os mesmos.",
                               "On, each channel keeps its own knobs (Drive, EQ and Master); off, all three share the same." } },
            { "amp_presence", { "Só no amp nativo: tira realimentação nos agudos do andar de potência (mais brilho e mordida). É a mesma nos três canais.",
                                "Native amp only: removes feedback in the power amp's treble (more sparkle and bite). Shared by all three channels." } },
            { "amp_depth", { "Só no amp nativo: tira realimentação à volta dos 90 Hz (graves mais soltos e fundos). É a mesma nos três canais.",
                             "Native amp only: removes feedback around 90 Hz (looser, deeper bass). Shared by all three channels." } },
            { "amp_power", { "Só no amp nativo: quanto o pré empurra o andar de potência (mais saturação e a fonte a ceder). É a mesma nos três canais.",
                             "Native amp only: how hard the preamp drives the power amp (more saturation and sag). Shared by all three channels." } },
            { "amp_hiss", { "Só no amp nativo: o chiado das válvulas (o primeiro andar, amplificado pelos outros: mais com mais Drive). A 0 não há nenhum. É o mesmo nos três canais.",
                            "Native amp only: tube hiss (from the first stage, amplified by the others: more with more Drive). At 0 there is none. Shared by all three channels." } },
            { "amp_hum", { "Só no amp nativo: o zumbido da corrente (50 Hz e harmónicos, na fonte do andar de potência). A 0 não há nenhum. É o mesmo nos três canais.",
                           "Native amp only: mains hum (50 Hz and harmonics, in the power amp supply). At 0 there is none. Shared by all three channels." } },
            { "amp_boost", { "Só no amp nativo: um boost à frente do pré, de médios e agudos (corta os graves, aperta e dá mais ganho). É o mesmo nos três canais.",
                             "Native amp only: a mid and treble boost in front of the preamp (cuts bass, tightens and adds gain). Shared by all three channels." } },
            { "amp_boost_level", { "Quanto o boost do amp nativo sobe os médios: de 0 a +12 dB.", "How much the native amp boost lifts the mids: 0 to +12 dB." } },
            { "amp_gate", { "Só no Lead do amp nativo: um gate que ouve a guitarra e fecha depois do pré (o chiado dos andares sai). Só fecha 6 dB abaixo do limiar e devagar: não corta o fim das notas.",
                            "Native amp Lead only: a gate that listens to the guitar and closes after the preamp (the stages' hiss goes away). It only closes 6 dB below the threshold, and slowly: it does not cut note tails." } },
            { "amp_rectifier", { "Só no amp nativo: o retificador da fonte. Díodos é firme (o de sempre); Válvula cede mais ao tocar forte, com o ataque mais macio e a recuperar devagar. É o mesmo nos três canais.",
                                 "Native amp only: the power supply rectifier. Diodes is firm (the original); Tube sags more when you dig in, with a softer attack and a slow recovery. Shared by all three channels." } },
            { "amp_power_type", { "Só no amp nativo: as válvulas de potência. Do canal é o de sempre; Britânica tem os médios à frente e parte cedo; Americana tem muita folga e graves firmes; Classe A pequena comprime cedo e é mais quente (2.º harmónico). É o mesmo nos três canais.",
                                  "Native amp only: the power tubes. Channel's own is the original; British pushes the mids and breaks up early; American has lots of headroom and tight bass; Small class A compresses early and sounds warmer (2nd harmonic). Shared by all three channels." } },
            { "amp_gate_thresh", { "O nível da guitarra a que o gate do Lead abre (fecha 6 dB abaixo).", "The guitar level at which the Lead gate opens (it closes 6 dB below)." } },
            { "cab", { "Liga a IR de cabine do canal. Desliga-a se o modelo NAM já tiver a cabine.", "Turns on the channel's cabinet IR. Turn it off if the NAM model already includes the cabinet." } },

            // Compressor
            { "comp_on", { "Liga e desliga o compressor.", "Turns the compressor on and off." } },
            { "comp_sustain", { "Quanto comprime: mais Sustain, notas mais iguais e mais longas.", "How much it compresses: more Sustain, more even and longer notes." } },
            { "comp_level", { "O volume à saída do compressor.", "The output volume of the compressor." } },
            { "comp_attack", { "Quanto tempo deixa passar o ataque da palheta antes de comprimir.", "How long it lets the pick attack through before compressing." } },
            { "comp_release", { "Quanto tempo demora a soltar depois de a nota baixar.", "How long it takes to let go after the note gets quieter." } },
            { "comp_mix", { "Mistura do som comprimido com o direto (100 % = só o comprimido).", "Blend of compressed and dry sound (100 % = compressed only)." } },

            // Octaver
            { "oct_on", { "Liga a oitava abaixo.", "Turns on the octave below." } },
            { "oct_mode", { "Clássico (divisor analógico, gordo e sujo) ou Moderno (limpo, segue melhor as notas).", "Classic (analogue divider, fat and dirty) or Modern (clean, tracks notes better)." } },
            { "oct_level", { "O volume da oitava abaixo.", "The level of the octave below." } },
            { "oct_down2", { "O volume das duas oitavas abaixo (entra com a tecla da oitava abaixo; a 0, desligadas).", "The level of two octaves below (comes in with the octave-below key; at 0, off)." } },
            { "oct_tone", { "Mais escura (para baixo) ou mais clara (para cima) a oitava abaixo.", "Darker (down) or brighter (up) octave below." } },
            { "oct_color", { "Só no Moderno: a onda da oitava abaixo, de redonda a quadrada.", "Modern only: the shape of the octave below, from round to square." } },
            { "oct_up_level", { "O volume da oitava acima.", "The level of the octave above." } },
            { "oct_dry", { "O volume do som direto da guitarra.", "The level of the dry guitar." } },
            { "oct_down_key", { "Segurar: a oitava abaixo só soa com a tecla carregada. Trinco: cada toque liga ou desliga.", "Hold: the octave below sounds only while the key is pressed. Latch: each press turns it on or off." } },
            { "oct_up_key", { "Segurar: a oitava acima só soa com a tecla carregada. Trinco: cada toque liga ou desliga.", "Hold: the octave above sounds only while the key is pressed. Latch: each press turns it on or off." } },

            // Fuzz
            { "fuzz_on", { "Liga e desliga o fuzz.", "Turns the fuzz on and off." } },
            { "fuzz_drive", { "Quanto distorce.", "How much it distorts." } },
            { "fuzz_tone", { "Mais escuro ou mais brilhante.", "Darker or brighter." } },
            { "fuzz_level", { "O volume à saída do pedal.", "The pedal's output volume." } },
            { "fuzz_quality", { "Alta e Máxima calculam a distorção a uma taxa mais alta: menos ruído inarmónico nas notas agudas, mais CPU e um pouco de latência.",
                                "High and Maximum compute the distortion at a higher rate: less inharmonic noise on high notes, more CPU and a little latency." } },

            // Boost
            { "boost_on", { "Liga e desliga o boost.", "Turns the boost on and off." } },
            { "boost_type", { "A cor do boost: Clean (só volume), Standout Mid (médios), Standout Hi (agudos), Chubby (graves cheios), Cozy (quente), Germanium Hi (treble booster de germânio, satura sempre um pouco), Tight (tira os graves antes de um amp de muito ganho), Transparent (quase plano) ou Tape Pre (pré de um eco de fita: brilho largo e um pouco de saturação).",
                              "The boost colour: Clean (volume only), Standout Mid (mids), Standout Hi (treble), Chubby (full bass), Cozy (warm), Germanium Hi (germanium treble booster, always a little saturated), Tight (cuts the lows before a high-gain amp), Transparent (almost flat) or Tape Pre (a tape echo preamp: wide sparkle and a little saturation)." } },
            { "boost_bass", { "Os graves depois do boost: a 5 não mexe; até 10 dB a menos ou a mais.", "The lows after the boost: at 5 it does nothing; up to 10 dB less or more." } },
            { "boost_treble", { "Os agudos depois do boost: a 5 não mexe; até 10 dB a menos ou a mais.", "The highs after the boost: at 5 it does nothing; up to 10 dB less or more." } },
            { "boost_drive", { "Quanto o andar do boost satura (com a curva do tipo). A 0 fica limpo; o volume quase não muda ao rodar.",
                               "How hard the boost stage saturates (with the type's curve). At 0 it stays clean; the volume barely changes as you turn it." } },
            { "boost_supply", { "A alimentação do boost: a 18 V há 6 dB de folga a mais (satura mais tarde e mais limpo).",
                                "The boost's supply: at 18 V there is 6 dB more headroom (it saturates later and cleaner)." } },
            { "boost_mix", { "Junta o boost com o som de antes do pedal (em paralelo). A 100 % só o boost.", "Blends the boost with the sound from before the pedal (in parallel). At 100% only the boost." } },
            { "boost_level", { "Quanto sobe o volume (até 24 dB; acima de 12 dB satura um pouco).", "How much it raises the volume (up to 24 dB; above 12 dB it saturates a little)." } },
            { "boost_focus", { "Desloca a zona que o boost realça uma oitava para baixo ou para cima (no Cozy: o brilho).", "Moves the boosted area an octave down or up (in Cozy: the brightness)." } },

            // Overdrive
            { "od_on", { "Liga e desliga o overdrive.", "Turns the overdrive on and off." } },
            { "od_voice", { "O circuito: Suave, Médios (bossa nos médios), Transparente (guarda o som limpo), Clássico ou Corte duro.",
                            "The circuit: Smooth, Mids (mid hump), Transparent (keeps the clean sound), Classic or Hard clip." } },
            { "od_diode", { "Só no Clássico e no Corte duro: Silício, Germânio (mais suave), LED (mais alto e aberto) ou Assimétrico (harmónicos pares).",
                            "Classic and Hard clip only: Silicon, Germanium (softer), LED (louder and more open) or Asymmetric (even harmonics)." } },
            { "od_drive", { "Quanto distorce.", "How much it distorts." } },
            { "od_tone", { "Mais escuro ou mais brilhante.", "Darker or brighter." } },
            { "od_level", { "O volume à saída (a 5, perto do volume sem pedal).", "Output volume (at 5, close to the volume without the pedal)." } },
            { "od_bass", { "Quantos graves entram na distorção: para baixo mais apertado, para cima mais cheio.", "How much bass goes into the distortion: down is tighter, up is fuller." } },
            { "od_tight", { "A frequência abaixo da qual os graves não entram na distorção (720 Hz é o de origem).", "The frequency below which bass stays out of the distortion (720 Hz is the default)." } },
            { "od_mid", { "Sobe ou baixa os médios depois da distorção.", "Boosts or cuts the mids after the distortion." } },
            { "od_mid_freq", { "A frequência dos Médios (400 Hz a 2 kHz).", "The frequency of the Mid control (400 Hz to 2 kHz)." } },
            { "od_mix", { "Mistura do som distorcido com o limpo (100 % = só o distorcido).", "Blend of distorted and clean sound (100 % = distorted only)." } },
            { "od_quality", { "Normal (4x), Alta (8x) e Máxima (16x) calculam a distorção a uma taxa mais alta: menos ruído inarmónico nas notas agudas, um pouco de latência. Leve: sem sobreamostragem, para portáteis fracos.",
                              "Normal (4x), High (8x) and Maximum (16x) compute the distortion at a higher rate: less inharmonic noise on high notes, a little latency. Light: no oversampling, for weak laptops." } },
            { "od_supply", { "A alimentação do circuito: a 18 V há mais folga, comprime menos e limpa mais ao baixar o volume da guitarra.",
                             "The circuit's supply voltage: at 18 V there is more headroom, less compression, and it cleans up more as you roll back the guitar volume." } },

            // Phaser e Univibe
            { "phaser_on", { "Liga e desliga o phaser.", "Turns the phaser on and off." } },
            { "phaser_rate", { "A velocidade a que os vales sobem e descem.", "How fast the notches sweep." } },
            { "phaser_depth", { "Quanto varrem os vales.", "How far the notches sweep." } },
            { "phaser_fb", { "Afia os vales: mais Ressonância, efeito mais marcado.", "Sharpens the notches: more Resonance, a stronger effect." } },
            { "univibe_on", { "Liga e desliga o univibe.", "Turns the univibe on and off." } },
            { "univibe_mode", { "Chorus (pulsar, com o som direto) ou Vibrato (a altura da nota oscila).", "Chorus (pulsing, with the dry sound) or Vibrato (the pitch wobbles)." } },
            { "univibe_rate", { "A velocidade do pulsar.", "How fast it pulses." } },
            { "univibe_depth", { "Quanto mexe o efeito.", "How strong the movement is." } },
            { "univibe_level", { "O volume (a 5, igual ao som direto).", "Volume (at 5, the same as the dry sound)." } },

            // Auto-wah
            { "awah_on", { "Liga e desliga o auto-wah.", "Turns the auto-wah on and off." } },
            { "awah_type", { "Passa-banda (o «uá» clássico) ou Passa-baixo ressonante (mais gordo).", "Band-pass (the classic \"wah\") or resonant Low-pass (fatter)." } },
            { "awah_dir", { "Sobe: a palhetada forte abre o filtro para os agudos. Desce: fecha-o para os graves.", "Up: a hard pick opens the filter towards the treble. Down: it closes it towards the bass." } },
            { "awah_sens", { "Quanto a palhetada mexe o filtro: alta, um toque leve já abre muito.", "How much your picking moves the filter: high means a light touch already opens it a lot." } },
            { "awah_freq", { "A frequência do filtro em repouso, sem tocar.", "The filter frequency at rest, when you are not playing." } },
            { "awah_range", { "Até onde o filtro vai, em oitavas a partir da Frequência base.", "How far the filter travels, in octaves from the base Frequency." } },
            { "awah_q", { "A ressonância do filtro: alta, o «uá» mais marcado e estreito.", "The filter resonance: high gives a sharper, narrower \"wah\"." } },
            { "awah_attack", { "Quão depressa o filtro abre com a palhetada.", "How quickly the filter opens when you pick." } },
            { "awah_release", { "Quão depressa o filtro volta ao repouso quando a nota baixa.", "How quickly the filter returns to rest as the note fades." } },
            { "awah_level", { "O volume do pedal (a 5, igual ao som direto).", "The pedal volume (at 5, the same as the dry sound)." } },

            // Pitch
            { "pitch_on", { "Liga e desliga o pitch.", "Turns the pitch shifter on and off." } },
            { "pitch_semi", { "Quantos meios tons acima ou abaixo (12 = uma oitava, 7 = uma quinta).", "How many semitones up or down (12 = an octave, 7 = a fifth)." } },
            { "pitch_cents", { "Um acerto fino, até meio tom; uns poucos cents dobram a guitarra.", "A fine adjustment, up to half a semitone; a few cents double the guitar." } },
            { "pitch_mix", { "Mistura da voz transposta com a guitarra (100 % = só a voz).", "Blend of the shifted voice and the guitar (100 % = voice only)." } },

            // Flanger
            { "flanger_on", { "Liga e desliga o flanger.", "Turns the flanger on and off." } },
            { "flanger_sync", { "Livre usa a Velocidade; as figuras (1/4 a 4 compassos) põem um ciclo nesse tempo do Tap.", "Free uses Speed; the note values (1/4 to 4 bars) put one cycle in that much of the Tap tempo." } },
            { "flanger_rate", { "A velocidade do varrimento quando a Sincronia está em Livre.", "The sweep speed when Sync is set to Free." } },
            { "flanger_depth", { "Quanto varre o atraso (até 4 oitavas acima do mínimo).", "How far the delay sweeps (up to 4 octaves above the minimum)." } },
            { "flanger_fb", { "Afia o efeito: positiva, mais metálico; negativa, mais oco.", "Sharpens the effect: positive is more metallic, negative more hollow." } },
            { "flanger_delay", { "O atraso mais curto do varrimento: mais atraso, efeito mais grave.", "The shortest delay of the sweep: more delay, a lower-pitched effect." } },
            { "flanger_mix", { "Mistura da cópia atrasada com o som direto.", "Blend of the delayed copy and the dry sound." } },

            // Slicer
            { "slicer_on", { "Liga e desliga o slicer.", "Turns the slicer on and off." } },
            { "slicer_div", { "A duração de cada passo, em figuras do andamento (1/4 a 1/16).", "The length of each step, as a note value of the tempo (1/4 to 1/16)." } },
            { "slicer_pattern", { "Que passos soam e quais calam (Alternado, Galope, Clave…).", "Which steps play and which are silent (Alternate, Gallop, Clave…)." } },
            { "slicer_depth", { "Quanto desce o volume nos passos calados.", "How far the volume drops on the silent steps." } },
            { "slicer_smooth", { "A rampa de cada corte: pouca, seco e marcado; muita, mais macio.", "The ramp of each cut: little is sharp and choppy, more is smoother." } },

            // EQ paramétrico
            { "peq_on", { "Liga e desliga o EQ paramétrico.", "Turns the parametric EQ on and off." } },
            { "peq_hp", { "Corta os graves abaixo desta frequência (no mínimo, desligado).", "Cuts the bass below this frequency (at minimum, off)." } },
            { "peq_low_freq", { "Onde começa a prateleira dos graves.", "Where the bass shelf starts." } },
            { "peq_low_gain", { "Sobe ou baixa os graves (±15 dB).", "Boosts or cuts the bass (±15 dB)." } },
            { "peq_mid_freq", { "O centro do sino dos médios.", "The centre of the mid bell." } },
            { "peq_mid_gain", { "Sobe ou baixa os médios (±15 dB).", "Boosts or cuts the mids (±15 dB)." } },
            { "peq_mid_q", { "A largura do sino: Q alto, estreito; Q baixo, largo.", "The bell width: high Q is narrow, low Q is wide." } },
            { "peq_high_freq", { "Onde começa a prateleira dos agudos.", "Where the treble shelf starts." } },
            { "peq_high_gain", { "Sobe ou baixa os agudos (±15 dB).", "Boosts or cuts the treble (±15 dB)." } },
            { "peq_lp", { "Corta os agudos acima desta frequência (no máximo, desligado).", "Cuts the treble above this frequency (at maximum, off)." } },

            // Tremolo
            { "trem_on", { "Liga e desliga o tremolo.", "Turns the tremolo on and off." } },
            { "trem_wave", { "Suave, Triangular ou Quadrada (a cortar). Todas têm o mesmo volume médio.", "Smooth, Triangle or Square (choppy). All have the same average volume." } },
            { "trem_sync", { "Livre usa a Velocidade; as figuras (1/4, 1/8…) seguem o tempo do Tap.", "Free uses Speed; the note values (1/4, 1/8…) follow the Tap tempo." } },
            { "trem_rate", { "A velocidade quando a Sincronia está em Livre.", "The speed when Sync is set to Free." } },
            { "trem_depth", { "Quanto desce o volume em cada ciclo.", "How far the volume drops in each cycle." } },

            // Delay
            { "delay_on", { "Liga e desliga o delay.", "Turns the delay on and off." } },
            { "delay_voice", { "Digital (limpo), Fita (oscila e escurece) ou Analógico (escuro e quente).", "Digital (clean), Tape (wobbles and darkens) or Analogue (dark and warm)." } },
            { "delay_mode", { "Mono, ou Ping-pong (as repetições saltam da esquerda para a direita).", "Mono, or Ping-pong (repeats bounce left and right)." } },
            { "delay_pingpong", { "Quanto as repetições saltam da esquerda para a direita: 0 %, ao meio; 100 %, sempre de um lado para o outro.", "How much the repeats bounce left and right: 0 %, in the middle; 100 %, always from one side to the other." } },
            { "delay_sync", { "Livre usa o Tempo; as figuras (1/4, 1/8…) seguem o tempo do Tap.", "Free uses Time; the note values (1/4, 1/8…) follow the Tap tempo." } },
            { "delay_time", { "O tempo entre repetições quando a Sincronia está em Livre.", "The time between repeats when Sync is set to Free." } },
            { "delay_fb", { "Quantas repetições: acima de 100 % o delay auto-oscila.", "How many repeats: above 100 % the delay self-oscillates." } },
            { "delay_mix", { "O volume das repetições ao lado do som direto.", "The level of the repeats next to the dry sound." } },
            { "delay_lowcut", { "Tira os graves das repetições (no mínimo, desligado).", "Removes bass from the repeats (at minimum, off)." } },
            { "delay_highcut", { "Tira os agudos das repetições: repetições mais escuras.", "Removes treble from the repeats: darker repeats." } },
            { "delay_duck", { "As repetições baixam enquanto tocas e voltam quando paras.", "The repeats duck while you play and come back when you stop." } },
            { "delay_age", { "Só na Fita e no Analógico: mais idade, repetições mais escuras e mais sujas.", "Tape and Analogue only: more age, darker and dirtier repeats." } },

            // Reverb
            { "reverb_on", { "Liga e desliga o reverb.", "Turns the reverb on and off." } },
            { "reverb_type", { "Sala, Plate, Hall ou Mola.", "Room, Plate, Hall or Spring." } },
            { "reverb_hold", { "Congela a cauda: fica a soar sem morrer, e o que tocas a seguir passa por cima.", "Freezes the tail: it keeps ringing, and what you play next goes on top." } },
            { "reverb_size", { "O tamanho da sala, isto é, quanto dura a cauda (na Mola: o decaimento).", "The room size, that is, how long the tail lasts (in Spring: the decay)." } },
            { "reverb_mix", { "O volume do reverb ao lado do som direto.", "The reverb level next to the dry sound." } },
            { "reverb_predelay", { "Um atraso antes de o reverb começar: as notas ficam mais claras.", "A delay before the reverb starts: notes stay clearer." } },
            { "reverb_lowcut", { "Tira os graves da cauda (no mínimo, desligado): menos lama.", "Cuts the bass from the tail (at minimum, off): less mud." } },
            { "reverb_highcut", { "Tira os agudos da cauda (no máximo, desligado): mais escura.", "Cuts the treble from the tail (at maximum, off): darker." } },
            { "reverb_damp", { "Quanto os agudos morrem mais depressa do que os graves: mais, cauda mais escura.", "How much faster the treble dies than the bass: more means a darker tail." } },
            { "reverb_shimmer", { "Junta à cauda a nota transposta para cima, que vai subindo.", "Adds an upward-shifted copy to the tail, which keeps rising." } },
            { "reverb_shimmer_int", { "O intervalo do shimmer: uma oitava ou uma quinta acima.", "The shimmer interval: an octave or a fifth above." } },

            // Chorus
            { "chorus_on", { "Liga e desliga o chorus.", "Turns the chorus on and off." } },
            { "chorus_rate", { "A velocidade da oscilação.", "How fast it moves." } },
            { "chorus_depth", { "Quanto desafina a cópia.", "How much the copy is detuned." } },
            { "chorus_mix", { "O volume da cópia ao lado do som direto.", "The level of the copy next to the dry sound." } },

            // Sintetizador
            { "synth_on", { "Liga e desliga o sintetizador.", "Turns the synth on and off." } },
            { "synth_wave", { "Quadrada, Oitava abaixo, Dente de serra ou Pad (as duas últimas só com notas soltas).", "Square, Octave down, Saw or Pad (the last two for single notes only)." } },
            { "synth_pos", { "Antes do amp (passa pelos pedais e pelo modelo) ou Ao lado do amp (junta-se limpo depois dele).", "Before the amp (goes through the pedals and the model) or Next to the amp (blended in clean after it)." } },
            { "synth_mix", { "Mistura do sintetizador com a guitarra.", "Blend of synth and guitar." } },
            { "synth_filter", { "O corte do filtro: mais baixo, som mais escuro.", "Filter cutoff: lower is darker." } },
            { "synth_reso", { "Realça a frequência de corte do filtro (som mais «sintético»).", "Emphasises the filter cutoff (a more \"synthy\" sound)." } },
            { "synth_env", { "Quanto a força da palheta abre o filtro.", "How much your picking strength opens the filter." } },
            { "synth_attack", { "O som entra devagar (até ~1,2 s) em vez de logo.", "The sound fades in (up to ~1.2 s) instead of starting at once." } },

            // Arpejador
            { "arp_on", { "Liga e desliga o arpejador.", "Turns the arpeggiator on and off." } },
            { "arp_pattern", { "A ordem das notas do acorde (sobe, desce, sobe e desce…).", "The order of the chord notes (up, down, up and down…)." } },
            { "arp_division", { "Quantas notas por tempo: colcheias, semicolcheias, tercinas ou semínimas.", "How many notes per beat: eighths, sixteenths, triplets or quarters." } },
            { "arp_attacks", { "Quantos ataques ouve para medir o andamento (2 a 8).", "How many strums it listens to before measuring the tempo (2 to 8)." } },
            { "arp_sync", { "Segue o andamento do programa de gravação (DAW) em vez do das palhetadas.", "Follows the recording program's (DAW) tempo instead of your strums." } },
            { "arp_swing", { "Atrasa as notas pares: dá balanço.", "Delays the even notes: adds swing." } },
            { "arp_gate", { "Quanto dura cada nota (curta e picada ou ligada à seguinte).", "How long each note lasts (short and staccato or joined to the next)." } },
            { "arp_wave", { "O som do arpejo: Pluck, Quadrada, Dente de serra ou Sino.", "The arpeggio sound: Pluck, Square, Saw or Bell." } },
            { "arp_tone", { "Mais escuro ou mais brilhante.", "Darker or brighter." } },
            { "arp_level", { "O volume do arpejo.", "The arpeggio volume." } },

            // Looper e metrónomo
            { "loop_level", { "O volume do loop.", "The loop volume." } },
            { "loop_half", { "Meia velocidade: o loop toca uma oitava abaixo e com o dobro da duração.", "Half speed: the loop plays an octave lower and twice as long." } },
            { "loop_1btn", { "Um só botão MIDI: o pedal aprendido (clique direito em GRAVAR) faz tudo. Toque: gravar, tocar, sobrepor. "
                             "Dois toques seguidos: parar. Segurar 1 s: desfazer a última camada; 2 s: apagar o loop (só com pedais que mandam o largar).",
                             "One-button MIDI: the learned pedal (right-click RECORD) does it all. Tap: record, play, overdub. "
                             "Double tap: stop. Hold 1 s: undo the last layer; 2 s: clear the loop (only with pedals that send the release)." } },
            { "met_on", { "Liga e desliga o metrónomo.", "Turns the metronome on and off." } },
            { "met_bpm", { "O andamento do metrónomo (batidas por minuto).", "The metronome tempo (beats per minute)." } },
            { "met_level", { "O volume do metrónomo.", "The metronome volume." } },

            // Gate
            { "gate_on", { "Liga e desliga o gate.", "Turns the gate on and off." } },
            { "gate_thresh", { "O nível acima do qual o gate abre. Com o Auto é o mínimo; no mínimo do botão, sem Auto, não corta nada.", "The level above which the gate opens. With Auto it is the minimum; at the knob's minimum, without Auto, it cuts nothing." } },
            { "gate_auto", { "O limiar acompanha sozinho o ruído da placa (aprende-o em ~1 s sem tocar).", "The threshold follows the interface's noise by itself (it learns it in ~1 s without playing)." } },
            { "gate_release", { "A velocidade mínima a que o gate fecha quando a nota acaba.", "The slowest the gate closes when a note ends." } },
            { "gate_range", { "Quanto baixa o volume com o gate fechado.", "How far the volume drops with the gate closed." } },
            { "gate_ratio", { "Quão depressa baixa abaixo do limiar: mais Razão, mais seco.", "How quickly it drops below the threshold: more Ratio, more abrupt." } },
            { "gate_hold", { "Quanto tempo fica aberto depois de a nota baixar, antes de começar a fechar.", "How long it stays open after the note drops, before it starts closing." } },
            { "gate_nr", { "Tira o chiado dos agudos enquanto a nota morre, com o gate aberto.", "Removes treble hiss while a note fades, with the gate open." } },
            { "hum", { "Tira o zumbido da corrente (50 Hz na Europa, 60 Hz nas Américas) e os seus harmónicos.", "Removes mains hum (50 Hz in Europe, 60 Hz in the Americas) and its harmonics." } },

            // MIDI para fora
            { "midi_clock", { "Manda o relógio MIDI com o andamento, para outros aparelhos o seguirem.", "Sends MIDI clock at the current tempo, so other gear can follow it." } },
            { "pc_out", { "O Program Change que sai ao carregar este preset (0 = nenhum).", "The Program Change sent when this preset loads (0 = none)." } },
            { "pc_channel", { "O canal MIDI desse Program Change.", "The MIDI channel of that Program Change." } },

            // EQ gráfico
            { "geq_on", { "Liga e desliga o EQ gráfico.", "Turns the graphic EQ on and off." } },
            { "geq_bands", { "5 bandas (graves, corpo, médios, ataque e brilho), 7 bandas de oitava (100 Hz a 6,4 kHz, ±15 dB) ou 10 bandas mais estreitas. Cada modo guarda os seus faders.",
                             "5 bands (bass, body, mids, attack and brightness), 7 octave bands (100 Hz to 6.4 kHz, ±15 dB) or 10 narrower bands. Each mode keeps its own faders." } },

            // Afinador e pedal de expressão
            { "tuner_on", { "Ligado, silencia a saída enquanto afinas (o afinador lê sempre).", "On, it mutes the output while you tune (the tuner always reads)." } },
            { "tuner_tuning", { "Cromático (a nota mais próxima) ou uma afinação: mostra a corda mais próxima e a nota certa dela.", "Chromatic (the nearest note) or a tuning: it shows the nearest string and its target note." } },
            { "tuner_ref", { "A frequência do Lá de referência (430 a 450 Hz; 440 Hz é o normal).", "The reference A frequency (430 to 450 Hz; 440 Hz is standard)." } },
            { "expr_mode", { "O que faz o pedal de expressão: nada, Volume, Wah ou um Parâmetro à escolha.", "What the expression pedal does: nothing, Volume, Wah or a Parameter of your choice." } },
            { "expr_target", { "O parâmetro que o pedal mexe, no modo Parâmetro.", "The parameter the pedal moves, in Parameter mode." } },
            { "expr_min", { "O valor com o pedal todo atrás.", "The value with the pedal fully back." } },
            { "expr_max", { "O valor com o pedal todo à frente.", "The value with the pedal fully forward." } },
            { "expr_invert", { "Troca a frente e o calcanhar do pedal.", "Swaps the pedal's toe and heel." } },
        };
        return m;
    }

    juce::String escolhe (const Texto& t, lingua::Lingua l)
    {
        return juce::String::fromUTF8 (l == lingua::Lingua::en ? t.en : t.pt);
    }
}

juce::String painel (const juce::String& chave, lingua::Lingua l)
{
    const auto k = (chave == "CLEAN" || chave == "CRUNCH" || chave == "LEAD") ? juce::String ("AMP") : chave;
    const auto it = paineis().find (k);
    return it == paineis().end() ? juce::String() : escolhe (it->second, l);
}

juce::String painel (const juce::String& chave) { return ajuda::painel (chave, lingua::atual()); }

juce::String parametro (const juce::String& id, lingua::Lingua l)
{
    const auto it = parametros().find (id);
    if (it != parametros().end())
        return escolhe (it->second, l);
    // As bandas do EQ gráfico (geq_80, geq10_1000...): todas fazem o mesmo.
    if (id.startsWith ("geq_") || id.startsWith ("geq10_"))
        return l == lingua::Lingua::en ? juce::String ("Raises or lowers this band, up to 12 dB.")
                                       : juce::String::fromUTF8 ("Sobe ou baixa esta banda, até 12 dB.");
    // As 7 bandas de oitava (v0.49, o Seven Sisters).
    if (id.startsWith ("geq7_"))
        return l == lingua::Lingua::en ? juce::String ("Raises or lowers this octave band, up to 15 dB.")
                                       : juce::String::fromUTF8 ("Sobe ou baixa esta banda de oitava, até 15 dB.");
    return {};
}

juce::String parametro (const juce::String& id) { return ajuda::parametro (id, lingua::atual()); }
}
