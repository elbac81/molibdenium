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
                              "Fica à frente dos outros pedais. Com a Mistura abaixo de 100 % junta o som direto (compressão em paralelo), que guarda o ataque da palheta. "
                              "O Ratio diz quanto aperta: Auto sobe com o Sustain; de 4:1 a 20:1 fica fixo.",
                              "Pedal compressor: it turns loud notes down and quiet ones up, so the sound is more even and notes last longer. "
                              "It sits before the other pedals. With Mix below 100 % it blends in the dry sound (parallel compression), which keeps the pick attack. "
                              "Ratio sets how hard it squeezes: Auto rises with Sustain; 4:1 to 20:1 keeps it fixed." } },
            { "OCTAVER", { "Junta à guitarra a mesma nota uma oitava abaixo (e, se quiseres, uma acima). A oitava abaixo é para uma nota de cada vez; a de cima também serve para acordes. "
                           "Clássico é o divisor dos pedais analógicos, gordo e sujo; Moderno é mais limpo e segue melhor as notas. "
                           "As três teclas do mosaico ligam a oitava abaixo, cortam o som direto e ligam a oitava acima.",
                           "Adds the same note one octave below (and, if you want, one above). The octave down is for one note at a time; the octave up also works with chords. "
                           "Classic is the divider of analogue pedals, fat and dirty; Modern is cleaner and tracks notes better. "
                           "The tile's three keys turn on the octave below, cut the dry sound and turn on the octave above." } },
            { "FUZZ", { "Fuzz: uma distorção muito forte, quase quadrada, com muito sustain. "
                        "Fica à frente do amp; soa melhor num canal limpo ou com pouco ganho.",
                        "Fuzz: a very strong, almost square distortion with lots of sustain. "
                        "It sits before the amp; it sounds best into a clean or low-gain channel." } },
            { "BOOST", { "Sobe o volume que entra no amp, para o empurrar para mais distorção ou para um solo. "
                         "Corta um pouco os graves e realça os médios; o Foco muda onde fica o realce e o Tom os agudos. "
                         "Acima de 12 dB o próprio boost começa a saturar um pouco.",
                         "Raises the level going into the amp, to push it into more distortion or for a solo. "
                         "It trims the lows a little and lifts the mids; Focus moves where the lift sits and Tone sets the treble. "
                         "Above 12 dB the boost itself starts to saturate a little." } },
            { "OVERDRIVE", { "Overdrive: uma distorção suave, como os pedais que se põem à frente de um amp. "
                             "A Voz escolhe o circuito (Suave, Médios, Transparente, Clássico, Corte duro) e os Díodos, nos dois últimos, a forma do corte. "
                             "Com o Nível a 5 o volume fica perto do da guitarra sem pedal, com qualquer Drive.",
                             "Overdrive: a smooth distortion, like the pedals you put before an amp. "
                             "Voice picks the circuit (Smooth, Mids, Transparent, Classic, Hard clip) and Diodes, on the last two, the shape of the clipping. "
                             "With Level at 5 the volume stays close to the guitar without the pedal, at any Drive." } },
            { "PEDAL NAM", { "Pedal NAM: um pedal verdadeiro, captado num modelo NAM. Escolhe o modelo na caixa ou com ‹ ›; "
                             "toca ao mesmo tempo que o Overdrive, se os ligares aos dois.",
                             "NAM Pedal: a real pedal, captured as a NAM model. Pick the model in the box or with ‹ ›; "
                             "it can play together with the Overdrive if you turn both on." } },
            { "PHASER", { "Phaser de 4 andares, como os pedais dos anos 70: dois vales no som que sobem e descem devagar e dão aquele «whoosh». "
                          "Com a Sincronia segue o andamento.",
                          "4-stage phaser, like the 70s pedals: two notches in the sound that sweep up and down and give that \"whoosh\". "
                          "With Sync it follows the tempo." } },
            { "UNIVIBE", { "Univibe: o «vibrato de lâmpada» dos anos 60, um pulsar mais largo e irregular do que o do phaser. "
                           "Em Chorus mistura o som direto com o tratado; em Vibrato só se ouve o tratado, e a nota oscila de altura. "
                           "O Circuit escolhe entre o Original (o do pedal verdadeiro) e o Smooth, mais contido.",
                           "Univibe: the 60s \"lamp vibrato\", a wider and less regular pulse than a phaser. "
                           "Chorus mixes the dry sound with the effect; Vibrato plays only the effect, so the pitch wobbles. "
                           "Circuit picks between Original (the real pedal) and Smooth, more restrained." } },
            { "AUTO-WAH", { "Auto-wah: um wah que se mexe sozinho com a força da palhetada, sem pedal. "
                            "Um filtro abre (ou fecha, com o Sentido em Desce) quando tocas mais forte e volta quando a nota baixa. "
                            "Em frente do amp ou no loop: no loop continua a seguir a força da guitarra, e filtra o som já com o amp.",
                            "Auto-wah: a wah that moves by itself with how hard you pick, no pedal needed. "
                            "A filter opens (or closes, with Direction set to Down) when you play harder and comes back as the note fades. "
                            "In front of the amp or in the loop: in the loop it still follows how hard you pick, and filters the sound after the amp." } },
            { "PITCH", { "Pitch: junta à guitarra a mesma nota transposta, de duas oitavas abaixo a duas acima. "
                         "Serve para notas soltas e para acordes. Com poucos cents de Afinação fina e a nota igual, dobra a guitarra (detune).",
                         "Pitch: adds the same note shifted, from two octaves down to two octaves up. "
                         "Works with single notes and chords. With the same note and a few cents of Fine tune, it doubles the guitar (detune)." } },
            { "FLANGER", { "Flanger: soma o som a uma cópia com um atraso muito curto que varia sem parar, e dá o «avião a jato». "
                           "Com a Sincronia lenta e a Realimentação alta o varrimento fica a tempo da música. Fica no loop, em estéreo.",
                           "Flanger: adds a copy with a very short, constantly changing delay, which gives the \"jet plane\" sound. "
                           "With a slow Sync and high Feedback the sweep follows the tempo. It sits in the loop, in stereo." } },
            { "SLICER", { "Slicer: corta o som a tempo, num padrão de passos que soam e passos calados (um tremolo rítmico). "
                          "Segue o andamento do Tap, da DAW ou do metrónomo, e o compasso dos dois últimos quando estão a tocar. Com o «Restart on pick», cada palhetada recomeça o padrão, para o ataque das notas se ouvir sempre; o Length encurta cada passo.",
                          "Slicer: chops the sound in time, in a pattern of steps that play and steps that are silent (a rhythmic tremolo). "
                          "It follows the Tap, DAW or metronome tempo, and the beat of the last two while they play. With \"Restart on pick\", every pick restarts the pattern so note attacks always come through; Length shortens each step." } },
            { "PARAM EQ", { "Equalizador paramétrico no loop (depois do amp): graves e agudos em prateleira, médios em sino com a frequência e a largura à escolha, "
                            "e dois filtros para cortar as pontas. Com os ganhos a 0 dB e os filtros nos extremos não mexe no som. A curva mostra o que está a fazer.",
                            "Parametric EQ in the loop (after the amp): bass and treble shelves, a mid bell with adjustable frequency and width, "
                            "and two filters to cut the extremes. With the gains at 0 dB and the filters at their ends it leaves the sound alone. The curve shows what it does." } },
            { "TREMOLO", { "Tremolo: o volume sobe e desce sem parar. "
                           "A Onda escolhe o feitio (suave, triangular ou a cortar, quadrada) e a Sincronia põe-no a tempo do Tap. "
                           "O Modo muda o tipo: Panning (anda de um lado para o outro), Harmonic, Tubes (quente, de amp a válvulas) ou Photocell (corta seco).",
                           "Tremolo: the volume goes up and down continuously. "
                           "Wave picks the shape (smooth, triangle or choppy square) and Sync locks it to the Tap tempo. "
                           "Mode changes the type: Panning (moves from side to side), Harmonic, Tubes (warm, like a tube amp) or Photocell (choppy)." } },
            { "DELAY", { "Delay: repete o que tocaste depois de um tempo. "
                         "Em estéreo. O Tipo escolhe a máquina: Tape (fita; o botão Tape dá-lhe o carácter), Analog (mais escuro), Digital (limpo) ou Reverse (as repetições ao contrário). "
                         "A Largura espalha as repetições pelos dois lados. "
                         "Repetições acima de 100 % fazem o delay auto-oscilar, preso por um limitador.",
                         "Delay: repeats what you played after a while. "
                         "In stereo. Type picks the machine: Tape (the Tape knob gives it its character), Analog (darker), Digital (clean) or Reverse (the repeats play backwards). "
                         "Width spreads the repeats across both sides. "
                         "Feedback above 100 % makes the delay self-oscillate, held by a limiter." } },
            { "REVERB", { "Reverb: o som de um espaço à volta da guitarra. O Modo escolhe-o (Hall, Room, Ambient, Spring, Plate, Shimmer, Cathedral ou Gated) e o 2nd mode junta-lhe outro ao mesmo tempo. "
                          "O Hold congela a cauda para tocares por cima.",
                          "Reverb: the sound of a space around the guitar. Mode picks it (Hall, Room, Ambient, Spring, Plate, Shimmer, Cathedral or Gated) and 2nd mode adds another one at the same time. "
                          "Hold freezes the tail so you can play over it." } },
            { "CHORUS", { "Chorus: junta uma cópia ligeiramente desafinada e atrasada, que oscila devagar. O som fica mais largo, em estéreo. "
                          "O Modo escolhe o carácter: Classic (uma voz), Wide (quatro vozes, mais cheio) ou Analog (o dos pedais dos anos 80, mais escuro).",
                          "Chorus: adds a slightly detuned, delayed copy that moves slowly. The sound gets wider, in stereo. "
                          "Mode picks the character: Classic (one voice), Wide (four voices, fuller) or Analog (like 80s pedals, darker)." } },
            { "SINTETIZADOR", { "Sintetizador de guitarra: transforma o que tocas numa onda de sintetizador e mistura-a com a guitarra. "
                                "A Quadrada e a Oitava abaixo seguem logo, até com acordes; o Dente de serra e o Pad tocam uma nota de cada vez (num acorde, o baixo). "
                                "O filtro abre com a força da palheta.",
                                "Guitar synth: turns what you play into a synth wave and blends it with the guitar. "
                                "Square and Octave down follow instantly, even with chords; Saw and Pad play one note at a time (on a chord, the bass note). "
                                "The filter opens with how hard you pick." } },
            { "ARPEJO", { "Arpejador: ouve o acorde que tocas e o andamento das tuas palhetadas, e toca esse acorde nota a nota, em ciclo, num som próprio (e em notas MIDI). "
                          "Toca alguns ataques a tempo para ele apanhar o andamento.",
                          "Arpeggiator: it listens to the chord you play and the tempo of your strums, and plays that chord note by note, in a loop, with its own sound (and as MIDI notes). "
                          "Play a few strums in time so it can pick up the tempo." } },
            { "LOOPER", { "Looper: grava uma frase e repete-a, para tocares por cima. "
                          "Um botão faz tudo: grava, toca, sobrepõe camadas e volta a tocar. PARAR guarda o loop em silêncio; DESFAZER tira a última camada e volta a pô-la. "
                          "Em estéreo, até 2 minutos. Com o «Snap to bar» o loop fecha ao compasso.",
                          "Looper: records a phrase and repeats it so you can play over it. "
                          "One button does it all: record, play, overdub and play again. STOP keeps the loop silent; UNDO removes the last layer and brings it back. "
                          "Stereo, up to 2 minutes. With \"Snap to bar\" the loop closes on the bar." } },
            { "GATE", { "Corta o ruído quando não estás a tocar. Ouve a guitarra limpa à entrada e baixa o volume à saída do amp, onde está o chiado. "
                        "Com o Auto o limiar acompanha sozinho o ruído da tua placa; MEDIR O RUÍDO faz o mesmo de uma vez. "
                        "Aqui ficam também a redução de chiado e o filtro do zumbido da corrente.",
                        "Cuts the noise when you are not playing. It listens to the clean guitar at the input and turns the volume down after the amp, where the hiss is. "
                        "With Auto the threshold follows your interface's noise by itself; MEASURE NOISE does the same in one go. "
                        "The hiss reduction and the mains hum filter live here too." } },
            { "MIDI", { "O que o programa manda para fora por MIDI: o relógio (para outros aparelhos seguirem o andamento) e um Program Change ao carregar este preset.",
                        "What the program sends out over MIDI: the clock (so other gear follows the tempo) and a Program Change when this preset loads." } },
            { "EQ", { "Equalizador gráfico de 7 bandas (até 15 dB para cima ou para baixo) ou, com o «10 bands», de 10 bandas mais estreitas (até 12 dB). "
                      "Pode ficar à frente do amp, no loop (depois do modelo) ou no fim de tudo (Post). Com tudo a 0 dB não mexe no som.",
                      "Graphic EQ with 7 bands (up to 15 dB up or down) or, with \"10 bands\", 10 narrower bands (up to 12 dB). "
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
            { "gain", { "O nível que entra no modelo NAM: mais Drive, mais distorção.", "The level going into the NAM model: more Drive, more distortion." } },
            { "bass", { "Os graves, depois do modelo.", "Bass, after the model." } },
            { "mid", { "Os médios, depois do modelo.", "Mids, after the model." } },
            { "treble", { "Os agudos, depois do modelo.", "Treble, after the model." } },
            { "master", { "O volume do canal, depois do modelo e do equalizador. Cada canal tem o seu; o volume geral é o Output.",
                          "The channel volume, after the model and the EQ. Each channel has its own; the overall volume is Output." } },
            { "saida", { "O volume geral: tudo o que sai, em todos os canais. Os patches e os presets não lhe mexem.",
                         "The overall volume: everything that comes out, on every channel. Patches and presets leave it alone." } },
            { "track_vol", { "O volume da track do YouTube. O som dela sai pelo Windows, à parte do Tonedraw: não entra nas gravações. Os patches não lhe mexem.",
                             "The volume of the YouTube track. Its sound comes out through Windows, apart from Tonedraw: it is not in the recordings. Patches leave it alone." } },
            { "track_repete", { "Repete um bocado da track: um toque marca o princípio, outro o fim, e outro tira. Por MIDI é igual, num só botão.",
                                "Repeats part of the track: tap to mark the start, tap again for the end, and again to clear it. The same over MIDI, with one button." } },
            { "track_vel", { "A velocidade da track (100, 75 ou 50 %), sem mudar o tom.", "The speed of the track (100, 75 or 50%), without changing the key." } },
            { "track_toca", { "Toca e pára a track do YouTube.", "Plays and pauses the YouTube track." } },
            { "input", { "O ganho da entrada, antes de tudo (de -24 a +24 dB): para acertar uma guitarra com pouco ou muito sinal.",
                         "Input gain, before everything (-24 to +24 dB): to match a guitar with a weak or hot signal." } },
            { "nam_tight", { "Corta os graves antes do modelo (0 = desligado): como um boost à frente de um amp de muito ganho, a distorção fica mais apertada.",
                             "Cuts bass before the model (0 = off): like a boost in front of a high-gain amp, the distortion gets tighter." } },
            { "per_channel", { "Ligado, cada canal guarda os seus botões (Drive, EQ e Master); desligado, os três partilham os mesmos.",
                               "On, each channel keeps its own knobs (Drive, EQ and Master); off, all three share the same." } },
            { "cab", { "Liga a IR de cabine do canal. Num modelo NAM que já traz a cabine fica desligada sozinha; no cartão da coluna podes ligá-la na mesma.", "Turns on the channel's cabinet IR. If the NAM model already includes the cabinet, it stays off by itself; you can still turn it on from the cabinet card." } },
            { "loop_antes_cab", { "Põe os pedais do loop entre o amp e a coluna, como o loop de efeitos de um amp a sério: o chorus, o flanger e o tremolo passam pela coluna e soam mais escuros e redondos. Desligado, vêm depois da coluna (o som de estúdio, mais limpo).",
                                  "Puts the loop pedals between the amp and the cabinet, like a real amp's effects loop: the chorus, flanger and tremolo pass through the cabinet and sound darker and rounder. Off, they come after the cabinet (the studio sound, cleaner)." } },

            // Compressor
            { "comp_on", { "Liga e desliga o compressor.", "Turns the compressor on and off." } },
            { "comp_modo", { "Limpo: o de sempre, não mexe no timbre. Ótico: macio, larga metade logo e o resto devagar; bom para arpejos e notas longas. FET: agarra o ataque num instante e ganha corpo; bom para funk e rock. Clássico: o aperto dos pedais de sempre, com o estalo da palheta à frente; bom para country e solos. Bandas: graves, médios e agudos cada um por si; o bordão deixa de baixar as cordas agudas.",
                               "Clean: as before, does not change the tone. Optical: smooth, lets half go at once and the rest slowly; good for arpeggios and long notes. FET: grabs the attack in an instant and adds body; good for funk and rock. Classic: the squeeze of the well-known pedals, with the pick snap up front; good for country and leads. Bands: lows, mids and highs each on their own; the bass string stops pulling the treble strings down." } },
            { "comp_sustain", { "Quanto comprime: mais Sustain, notas mais iguais e mais longas.", "How much it compresses: more Sustain, more even and longer notes." } },
            { "comp_level", { "O volume à saída do compressor. O Igualar volume acerta-o por ti.", "The output volume of the compressor. Match volume sets it for you." } },
            { "comp_attack", { "Quanto tempo deixa passar o ataque da palheta antes de comprimir.", "How long it lets the pick attack through before compressing." } },
            { "comp_release", { "Quanto tempo demora a soltar depois de a nota baixar.", "How long it takes to let go after the note gets quieter." } },
            { "comp_ratio", { "Quanto aperta acima do limiar. Auto: a razão sobe com o Sustain (de 2:1 a 10:1), como sempre. 4:1 é suave; 8:1 e 12:1 apertam a sério; 20:1 é quase um limitador. Com a razão fixa, o Sustain só desce o limiar.", "How hard it squeezes above the threshold. Auto: the ratio rises with Sustain (2:1 to 10:1), as before. 4:1 is gentle; 8:1 and 12:1 squeeze hard; 20:1 is almost a limiter. With a fixed ratio, Sustain only lowers the threshold." } },
            { "outb1_drive", { "Quanto se empurra o aparelho: para a direita mais cor e saturação. Sai compensado: muda a cor, não o volume. A 5, como foi captado.",
                               "How hard you push the unit: to the right, more colour and saturation. It is level-matched: it changes the colour, not the volume. At 5, as it was captured." } },
            { "outb1_mix", { "Quanto do som passa pelo aparelho: a 100 % só ele; mais baixo junta o som direto.",
                             "How much of the sound goes through the unit: at 100 % only the unit; lower blends in the dry sound." } },
            { "outb2_drive", { "Quanto se empurra o aparelho: para a direita mais cor e saturação. Sai compensado: muda a cor, não o volume. A 5, como foi captado.",
                               "How hard you push the unit: to the right, more colour and saturation. It is level-matched: it changes the colour, not the volume. At 5, as it was captured." } },
            { "outb2_mix", { "Quanto do som passa pelo aparelho: a 100 % só ele; mais baixo junta o som direto.",
                             "How much of the sound goes through the unit: at 100 % only the unit; lower blends in the dry sound." } },
            { "comp_tom", { "Inclina o som à saída do pedal: para a direita mais brilho e menos graves, para a esquerda o contrário (tira o chiado que o Sustain alto levanta). A 5 não mexe.",
                            "Tilts the sound at the pedal's output: to the right more sparkle and less low end, to the left the opposite (it tames the hiss a high Sustain brings up). At 5 it does nothing." } },
            { "comp_filtro", { "Tira os graves ao que o compressor ouve (não ao som): as cordas graves e o palm mute deixam de puxar a compressão das outras notas. A 20 Hz está desligado.", "Removes the lows from what the compressor listens to (not from the sound): low strings and palm mutes stop pulling down the other notes. At 20 Hz it is off." } },
            { "comp_mix", { "Mistura do som comprimido com o direto (100 % = só o comprimido).", "Blend of compressed and dry sound (100 % = compressed only)." } },

            // Octaver
            { "oct_on", { "Liga a oitava abaixo.", "Turns on the octave below." } },
            { "oct_mode", { "Clássico (a oitava quase quadrada, gorda, como nos pedais analógicos) ou Moderno (redonda e limpa). Os dois seguem as notas da mesma maneira.", "Classic (an almost square octave, fat, like analogue pedals) or Modern (round and clean). Both track notes the same way." } },
            { "oct_level", { "O volume da oitava abaixo.", "The level of the octave below." } },
            { "oct_up_level", { "O volume da oitava acima quando se segura a tecla.", "The level of the octave above while its key is held." } },
            { "oct_up_mix", { "O volume da oitava acima; a 0 % não soa.", "The level of the octave above; at 0 % it is off." } },
            { "oct_dry", { "O volume do som direto da guitarra.", "The level of the dry guitar." } },
            { "cab_mix", { "Quanto se ouve de cada microfone: a 0 só o primeiro (a IR do canal), a 100 só o segundo. Alinham-se sozinhos, para não tirarem frequências um ao outro, e o volume fica igual.", "How much of each mic you hear: at 0 only the first (the channel's IR), at 100 only the second. They align themselves so they don't cancel each other, and the volume stays the same." } },
            { "cab_lowcut", { "Tira graves depois da coluna. No mínimo está desligado. Também funciona nos modelos que já trazem a coluna.", "Takes out lows after the cabinet. Off at the minimum. Also works with models that already have a cabinet." } },
            { "cab_highcut", { "Tira agudos depois da coluna: o áspero de muitas IR vive acima dos 6 a 8 kHz. No máximo está desligado. Também funciona nos modelos que já trazem a coluna.", "Takes out highs after the cabinet: the harshness of many IRs lives above 6 to 8 kHz. Off at the maximum. Also works with models that already have a cabinet." } },
            { "cab_corpo", { "O corpo do som do amp: enche os graves-médios e alivia o som anasalado, sem mudar o volume. De origem a 50; a 0 fica o modelo tal como foi gravado.", "The body of the amp sound: fills the low mids and eases a nasal tone, without changing the volume. 50 by default; at 0 you get the model exactly as it was captured." } },
            { "cab_cone", { "O cone a ceder nas notas graves, como num altifalante puxado: aperta e engrossa o fundo quando tocas forte. Tocado baixo, quase não se nota.", "The cone giving way on low notes, like a speaker driven hard: it tightens and thickens the low end when you dig in. Played softly you hardly notice it." } },
            { "cab_sala", { "A coluna numa sala, à tua frente: as reflexões das paredes nos dois ouvidos. Tira o som de dentro da cabeça com auscultadores. Não é um reverb: quase não tem cauda.", "The cabinet in a room, in front of you: wall reflections reaching both ears. Takes the sound out of your head on headphones. Not a reverb: it has almost no tail." } },
            { "cab_dobra", { "Uma segunda guitarra do outro lado, nunca bem a tempo nem bem afinada com a primeira, como gravar a mesma parte duas vezes. Só em estéreo.", "A second guitar on the other side, never quite in time or in tune with the first, like recording the same part twice. Stereo only." } },
            { "oct_ataque", { "As oitavas crescem devagar a cada nota, como um órgão, e o som direto fica como está. A 0, entram logo.", "The octaves swell in on every note, like an organ, while the dry sound stays as it is. At 0 they start at once." } },
            { "oct_detune", { "Uma segunda voz das oitavas, ligeiramente desafinada (em cents): mais gordas e a mexer; na oitava acima, a lembrar uma guitarra de 12 cordas (à volta de 6).", "A second voice of the octaves, slightly out of tune (in cents): fatter and moving; on the octave up, close to a 12-string guitar (around 6)." } },
            { "oct_nudge", { "Sobe ou desce os 200 Hz à saída do pedal, como um equalizador de uma banda: para cima a oitava fica mais gorda, para baixo mais limpa. A 0 dB não mexe.",
                             "Raises or lowers 200 Hz at the pedal's output, like a one-band equalizer: up makes the octave fatter, down makes it cleaner. At 0 dB it does nothing." } },

            // Fuzz
            { "fuzz_on", { "Liga e desliga o fuzz.", "Turns the fuzz on and off." } },
            { "fuzz_drive", { "Quanto distorce.", "How much it distorts." } },
            { "fuzz_tone", { "Mais escuro ou mais brilhante (o filtro do som).", "Darker or brighter (the sound's filter)." } },
            { "fuzz_level", { "O volume à saída do pedal.", "The pedal's output volume." } },
            { "fuzz_quality", { "Alta e Máxima calculam a distorção a uma taxa mais alta: menos ruído inarmónico nas notas agudas, mais CPU e um pouco de latência.",
                                "High and Maximum compute the distortion at a higher rate: less inharmonic noise on high notes, more CPU and a little latency." } },

            // Boost
            { "boost_on", { "Liga e desliga o boost.", "Turns the boost on and off." } },
            { "boost_graves", { "Os graves depois do boost: a 5 não mexe; até 12 dB a menos ou a mais, abaixo de 150 Hz.",
                                "The bass after the boost: at 5 it does nothing; up to 12 dB less or more, below 150 Hz." } },
            { "boost_voz", { "O carácter do boost. Limpo: só volume, plano. Médios: corta graves e empurra os 800 Hz, para apertar um amplificador. Agudos: um treble booster, pouco grave e muito ataque. Gordo: um pré de eco de fita, mais corpo e o topo macio.",
                             "The character of the boost. Clean: just volume, flat. Mid: cuts lows and pushes 800 Hz, to tighten an amp. Treble: a treble booster, little low end and lots of attack. Fat: a tape echo preamp, more body and a soft top." } },
            { "boost_tight", { "Tira graves antes do ganho, para o amplificador não embrulhar: a 0 não mexe; a fundo corta abaixo de 700 Hz.",
                               "Takes lows out before the gain, so the amp does not get muddy: at 0 it does nothing; at full it cuts below 700 Hz." } },
            { "boost_cor", { "A saturação de um pré-amplificador: tocas baixo e sai limpo, tocas forte e arredonda. Quanto mais rodas, mais cedo satura. Cada voz satura à sua maneira.",
                             "The saturation of a preamp: play soft and it stays clean, dig in and it rounds off. The more you turn it, the sooner it saturates. Each voice saturates its own way." } },
            { "boost_treble", { "Os agudos depois do boost: a 5 não mexe; até 12 dB a menos ou a mais, acima de 1,2 kHz.", "The highs after the boost: at 5 it does nothing; up to 12 dB less or more, above 1.2 kHz." } },
            { "boost_level", { "Quanto sobe o volume (até 24 dB; acima de 12 dB satura um pouco).", "How much it raises the volume (up to 24 dB; above 12 dB it saturates a little)." } },

            // Overdrive
            { "nam_on", { "Liga e desliga o pedal NAM.", "Turns the NAM pedal on and off." } },
            { "nam_drive", { "O nível que entra no modelo: mais Drive, mais distorção (a 5, o nível com que foi captado).", "The level going into the model: more Drive, more distortion (at 5, the level it was captured at)." } },
            { "nam_tone", { "Mais escuro ou mais brilhante (a 5 não mexe).", "Darker or brighter (no change at 5)." } },
            { "nam_level", { "O volume à saída do pedal.", "The pedal's output volume." } },
            { "nam_mix", { "Mistura do pedal com a guitarra direta (100 % = só o pedal).", "Blend of the pedal and the dry guitar (100 % = pedal only)." } },
            { "nam_hicut", { "Corta os agudos do pedal acima desta frequência. No fim do curso, 12 kHz, está desligado.", "Cuts the pedal's treble above this frequency. Fully up, 12 kHz, it is off." } },
            { "nam_bright", { "Mais ou menos brilho acima dos 3,5 kHz (a meio não mexe).", "More or less brightness above 3.5 kHz (no change at the middle)." } },
            { "nam_mid", { "Sobe ou baixa os médios depois do pedal.", "Boosts or cuts the mids after the pedal." } },
            { "nam_mid_freq", { "A frequência dos Médios (400 Hz a 2 kHz).", "The frequency of the Mid control (400 Hz to 2 kHz)." } },
            { "od_on", { "Liga e desliga o overdrive.", "Turns the overdrive on and off." } },
            { "od_voice", { "O circuito. Overdrives: Suave, Médios (bossa nos médios), Transparente (o limpo somado ao cortado, germânio), Clássico (díodos no laço, bossa nos médios), Corte duro, Apertado (o Clássico com os graves cortados, para apertar um amplificador com ganho), Azul (pouco ganho, dois díodos em série no laço), Aberto (MOSFET, muito ganho, sem bossa), Discreto (dois andares de transístor, brilhante, corte suave e duro) e Natural (corte suave e duro juntos, o Tom é o espectro). Distorções: Rato (amp. op. lento e díodos à massa; o Tom é o Filtro), Laranja (a distorção clássica de pedal, com o tom em cava), Setenta (crua e aberta: o Tom troca o condensador dos díodos), Britânica (LED, médios à frente) e Metal (um andar a mais à frente, graves apertados). Do Clássico em diante são circuitos resolvidos peça a peça, com a guitarra em volts (pela calibração da entrada). Captura NAM: um modelo NAM de um pedal verdadeiro no lugar do circuito (escolhe-se em CAPTURA, na gaveta); o Drive é o nível que entra no modelo (-12 a +12 dB) e o Nível, a Mistura, o tom à parte, os graves limpos e o Solo continuam a valer.",
                            "The circuit. Overdrives: Smooth, Mids (mid hump), Transparent (clean summed with clipped, germanium), Classic (diodes in the loop, mid hump), Hard clip, Tight (Classic with the lows cut, to tighten a high-gain amp), Blue (low gain, two diodes in series in the loop), Open (MOSFET, lots of gain, no hump), Discrete (two transistor stages, bright, soft and hard clipping) and Natural (soft and hard clipping together, the Tone is the spectrum). Distortions: Mouse (slow op-amp and diodes to ground; the Tone is the Filter), Orange (the classic pedal distortion, with a scooped tone), Seventy (raw and open: the Tone swaps the diode capacitor), British (LED, mids forward) and Metal (an extra stage in front, tight lows). From Classic on they are circuits solved part by part, with the guitar in volts (from the input calibration). NAM capture: a NAM model of a real pedal instead of the circuit (pick it in CAPTURE, in the drawer); Drive is the level going into the model (-12 to +12 dB), and Level, Mix, the separate tone, clean lows and Solo still work." } },
            { "od_diode", { "Nos modos com díodos: Do modo (os de cada circuito: Silício na maioria, Germânio no Setenta, MOSFET no Aberto, LED na Britânica, Assimétrico no Discreto), Silício, Germânio (mais suave), LED (mais alto e aberto), Assimétrico (harmónicos pares), MOSFET (joelho largo, tipo amp), Schottky (corta cedo, mais comprimido) ou Sem díodos (só o amp. op. a bater nas linhas).",
                            "In the modes with diodes: Mode's own (each circuit's: Silicon in most, Germanium in Seventy, MOSFET in Open, LED in British, Asymmetric in Discrete), Silicon, Germanium (softer), LED (louder and more open), Asymmetric (even harmonics), MOSFET (wide knee, amp-like), Schottky (clips early, more compressed) or No diodes (just the op-amp hitting the rails)." } },
            { "od_series", { "Quantos díodos em série de cada lado (Do modo: 2 + 2 no Azul, 1 + 1 nos outros): mais díodos cortam mais acima (mais volume e mais aberto); 2 + 1 e 3 + 2 cortam diferente em cima e em baixo (harmónicos pares).",
                             "How many diodes in series on each side (Mode's own: 2 + 2 in Blue, 1 + 1 in the others): more diodes clip higher (louder and more open); 2 + 1 and 3 + 2 clip differently on top and bottom (even harmonics)." } },
            { "od_clip", { "Nos modos novos (do Rato em diante): onde estão os díodos. No laço do amp. op. corta suave, como um overdrive; à massa corta duro; os dois juntam as duas coisas. Do modo: no laço no Azul, os dois no Natural e no Discreto, à massa nos outros.",
                           "In the new modes (Mouse onwards): where the diodes sit. In the op-amp loop it clips softly, like an overdrive; to ground it clips hard; both combines the two. Mode's own: in the loop in Blue, both in Natural and Discrete, to ground in the others." } },
            { "od_opamp", { "Nos modos novos: o amp. op. lento (o do Rato e do Setenta) perde agudos com o ganho alto e arredonda os ataques fortes; o rápido fica mais aberto e mais áspero.",
                            "In the new modes: the slow op-amp (Mouse's and Seventy's) loses highs at high gain and rounds off hard attacks; the fast one stays more open and harsher." } },
            { "od_lows", { "Nos modos novos: quantos graves entram no corte. Cheio deixa entrar mais (o Aperto a metade), Apertado menos (o dobro): para o baixo não embrulhar com muito ganho.",
                           "In the new modes: how much low end goes into the clipping. Full lets more in (half the Tight), Tight less (double): so the lows don't get muddy with lots of gain." } },
            { "od_tonetype", { "Nos modos novos: o tom do circuito (Do modo) ou um tom à parte, depois do corte, comandado pelo Tom: Inclinação (mais graves ou mais agudos à volta dos 800 Hz), Cava (tira médios aos 500 Hz, até 10 dB), Filtro (passa-baixo dos 500 Hz aos 12 kHz) ou Grave + agudo (o Tom são os agudos e os Graves do tom os graves).",
                               "In the new modes: the circuit's own tone (Mode's own) or a separate tone after the clipping, set by Tone: Tilt (more lows or more highs around 800 Hz), Scoop (cuts mids at 500 Hz, up to 10 dB), Filter (low-pass from 500 Hz to 12 kHz) or Bass + treble (Tone is the treble and Tone bass the lows)." } },
            { "od_tonebass", { "Os graves do tom Grave + agudo (150 Hz, ±12 dB).",
                               "The lows of the Bass + treble tone (150 Hz, ±12 dB)." } },
            { "od_gain", { "Nos modos de circuito: quanto entra no circuito (-8, 0 ou +8 dB), como um interruptor de ganho; à saída volta a acertar, para o volume ficar parecido.",
                           "In the circuit modes: how much goes into the circuit (-8, 0 or +8 dB), like a gain switch; the output is corrected so the volume stays close." } },
            { "od_cleanlo", { "Abaixo desta frequência passa o som limpo em vez do cortado (graves firmes com muito ganho; bom no baixo). 0 = desligado.",
                              "Below this frequency the clean sound passes instead of the clipped one (firm lows with lots of gain; good on bass). 0 = off." } },
            { "od_stack", { "Dois modos no mesmo pedal: o 1.º (o Modo e os botões de cima) e o Modo 2 com o seu Drive, um depois do outro (1 → 2 ou 2 → 1) ou lado a lado (Paralelo). O 2.º usa o Tom, os Graves e as opções do 1.º.",
                            "Two modes in the same pedal: the first (the Mode and the knobs above) and Mode 2 with its own Drive, one after the other (1 → 2 or 2 → 1) or side by side (Parallel). The second uses the first one's Tone, Bass and options." } },
            { "od_voice2", { "O modo do 2.º andar (com Dois andares ligado).",
                             "The mode of the second stage (with Two stages on)." } },
            { "od_drive2", { "O Drive do 2.º andar.",
                             "The second stage's Drive." } },
            { "od_solo", { "Mais volume depois do pedal, para os solos (aprende-se num pedal MIDI com o clique direito).",
                           "More volume after the pedal, for leads (learn it on a MIDI pedal with a right-click)." } },
            { "od_solo_db", { "Quanto o Solo sobe (0 a 12 dB).",
                              "How much Solo boosts (0 to 12 dB)." } },
            { "od_drive", { "Quanto distorce.", "How much it distorts." } },
            { "od_tone", { "Mais escuro ou mais brilhante.", "Darker or brighter." } },
            { "od_level", { "O volume à saída (a 5, perto do volume sem pedal).", "Output volume (at 5, close to the volume without the pedal)." } },
            { "od_bass", { "Quantos graves entram na distorção: para baixo mais apertado, para cima mais cheio.", "How much bass goes into the distortion: down is tighter, up is fuller." } },
            { "od_tight", { "A frequência abaixo da qual os graves não entram na distorção (720 Hz é o de origem).", "The frequency below which bass stays out of the distortion (720 Hz is the default)." } },
            { "od_mid", { "Sobe ou baixa os médios depois da distorção.", "Boosts or cuts the mids after the distortion." } },
            { "od_mid_freq", { "A frequência dos Médios (400 Hz a 2 kHz).", "The frequency of the Mid control (400 Hz to 2 kHz)." } },
            { "od_mix", { "Mistura do som distorcido com o limpo (100 % = só o distorcido).", "Blend of distorted and clean sound (100 % = distorted only)." } },
            { "od_hicut", { "Corta os agudos do som do pedal acima desta frequência (menos chiado com muito ganho). No fim do curso, 12 kHz, está desligado.",
                            "Cuts the pedal's highs above this frequency (less hiss at high gain). At the end of its travel, 12 kHz, it is off." } },
            { "od_bright", { "Mais ou menos brilho acima dos 3,5 kHz (a meio não mexe).", "More or less brightness above 3.5 kHz (no change at the middle)." } },
            { "od_quality", { "Normal (4x), Alta (8x) e Máxima (16x) calculam a distorção a uma taxa mais alta: menos ruído inarmónico nas notas agudas, um pouco de latência. Leve: sem sobreamostragem, para portáteis fracos.",
                              "Normal (4x), High (8x) and Maximum (16x) compute the distortion at a higher rate: less inharmonic noise on high notes, a little latency. Light: no oversampling, for weak laptops." } },
            { "od_supply", { "A alimentação do circuito: a 18 V há mais folga, comprime menos e limpa mais ao baixar o volume da guitarra; a pilha fraca (só nos modos de circuito) tem pouca folga: o amp. op. bate cedo nas linhas e o som fica comprimido e áspero.",
                             "The circuit's supply voltage: at 18 V there is more headroom, less compression, and it cleans up more as you roll back the guitar volume; a weak battery (circuit modes only) has little headroom: the op-amp hits the rails early and the sound gets compressed and rough." } },

            // Phaser e Univibe
            { "phaser_on", { "Liga e desliga o phaser.", "Turns the phaser on and off." } },
            { "phaser_sync", { "Do TAP: um ciclo por batida (a Velocidade afina-o); as figuras (1/16 a 4 compassos) põem um ciclo nesse tempo do Tap, da DAW ou do metrónomo.", "From tap: one cycle per tap (Rate fine-tunes it); the note values (1/16 to 4 bars) put one cycle in that much of the Tap, DAW or metronome tempo." } },
            { "phaser_rate", { "A velocidade a que os vales sobem e descem.", "How fast the notches sweep." } },
            { "phaser_depth", { "Quanto varrem os vales.", "How far the notches sweep." } },
            { "phaser_fb", { "Afia os vales: mais Ressonância, efeito mais marcado.", "Sharpens the notches: more Resonance, a stronger effect." } },
            { "phaser_andares", { "Quantos filtros tem o phaser: 4 dá dois vales (o clássico), 6, 8 e 12 dão mais vales e um som mais denso.", "How many filter stages the phaser has: 4 gives two notches (the classic), 6, 8 and 12 give more notches and a denser sound." } },
            { "phaser_centro", { "Onde fica o meio do varrimento: mais baixo, um phaser mais escuro e grave; mais alto, mais brilhante.", "Where the middle of the sweep sits: lower for a darker, deeper phaser; higher for a brighter one." } },
            { "univibe_on", { "Liga e desliga o univibe.", "Turns the univibe on and off." } },
            { "univibe_mode", { "Chorus (pulsar, com o som direto) ou Vibrato (a altura da nota oscila).", "Chorus (pulsing, with the dry sound) or Vibrato (the pitch wobbles)." } },
            { "univibe_sync", { "Do TAP: um ciclo por batida (a Velocidade afina-o); as figuras (1/16 a 4 compassos) põem um ciclo nesse tempo do Tap, da DAW ou do metrónomo.", "From tap: one cycle per tap (Rate fine-tunes it); the note values (1/16 to 4 bars) put one cycle in that much of the Tap, DAW or metronome tempo." } },
            { "univibe_rate", { "A velocidade do pulsar.", "How fast it pulses." } },
            { "univibe_depth", { "Quanto mexe o efeito.", "How strong the movement is." } },
            { "univibe_level", { "O volume (a 5, igual ao som direto).", "Volume (at 5, the same as the dry sound)." } },

            // Auto-wah
            { "awah_on", { "Liga e desliga o auto-wah.", "Turns the auto-wah on and off." } },
            { "awah_controlo", { "Palhetada: o filtro segue a força com que tocas (o de sempre). LFO: o filtro balança sozinho, como um pedal de wah a ir e vir, um balanço por figura do andamento, de 2 compassos a 1/16. Fotocélula: segue a palhetada, mas fecha depressa ao princípio e devagar no fim, como nos pedais dos anos 70.", "Picking: the filter follows how hard you play (as always). LFO: the filter sways on its own, like a wah pedal rocking back and forth, one sway per note value of the tempo, from 2 bars to 1/16. Photocell: follows your picking, but closes fast at first and slowly at the end, like the pedals of the 70s." } },
            { "awah_mix", { "Quanto som direto fica por baixo do filtro. A 100, só o filtro.", "How much dry sound stays underneath the filter. At 100, only the filter." } },
            { "phaser_estavel", { "Mantém o phaser ao volume da guitarra, com qualquer Ressonância e modo. Está no menu dos sons prontos.", "Keeps the phaser at the guitar's volume, at any Resonance and mode. It is in the ready sounds menu." } },
            { "univibe_estavel", { "Mantém o univibe ao volume da guitarra, em qualquer modo. O Volume soma a partir daí. Está no menu dos sons prontos.", "Keeps the univibe at the guitar's volume in any mode. Volume adds from there. It is in the ready sounds menu." } },
            { "comp_estavel", { "Mantém o compressor ao volume da guitarra, com qualquer Sustain e toques como tocares. Acerta devagar, para não desfazer a compressão. O Nível soma a partir daí.",
                                "Keeps the compressor at the guitar's volume at any Sustain, however you play. It adjusts slowly, so it does not undo the compression. Level adds from there." } },
            { "awah_estavel", { "Mantém o pedal ao volume da guitarra, toques como tocares: compara o que entra com o que sai e acerta-se devagar. O Volume soma a partir daí.",
                                "Keeps the pedal at the guitar's volume however you play: it compares what goes in with what comes out and adjusts slowly. Volume adds from there." } },
            { "awah_cor", { "A ressonância satura quando tocas com força: mais garganta e menos assobio. A 0, limpa.", "The resonance saturates when you dig in: more throat and less whistle. At 0 it is clean." } },
            { "awah_type", { "Passa-banda (o «uá» clássico), Passa-baixo ressonante (mais gordo), Passa-alto (fino e cortante) ou Vogal (o filtro fala: de «u» a «i» conforme abre).", "Band-pass (the classic \"wah\"), resonant Low-pass (fatter), High-pass (thin and cutting) or Vowel (the filter talks: from \"oo\" to \"ee\" as it opens)." } },
            { "awah_dir", { "Sobe: a palhetada forte abre o filtro para os agudos. Desce: fecha-o para os graves.", "Up: a hard pick opens the filter towards the treble. Down: it closes it towards the bass." } },
            { "awah_sens", { "Quanto a palhetada mexe o filtro: alta, um toque leve já abre muito. O pedal acerta-se sozinho à força da tua guitarra nos primeiros segundos.", "How much your picking moves the filter: high means a light touch already opens it a lot. The pedal adjusts itself to how strong your guitar is in the first few seconds." } },
            { "awah_freq", { "A frequência do filtro em repouso, sem tocar.", "The filter frequency at rest, when you are not playing." } },
            { "awah_range", { "Até onde o filtro vai, em oitavas a partir da Frequência base.", "How far the filter travels, in octaves from the base Frequency." } },
            { "awah_q", { "A ressonância do filtro: alta, o «uá» mais marcado e estreito.", "The filter resonance: high gives a sharper, narrower \"wah\"." } },
            { "awah_attack", { "Quão depressa o filtro abre com a palhetada.", "How quickly the filter opens when you pick." } },
            { "awah_release", { "Quão depressa o filtro volta ao repouso quando a nota baixa.", "How quickly the filter returns to rest as the note fades." } },
            { "awah_level", { "O volume do pedal (a 5, igual ao som direto).", "The pedal volume (at 5, the same as the dry sound)." } },

            // Pitch
            { "pitch_on", { "Liga e desliga o pitch.", "Turns the pitch shifter on and off." } },
            { "pitch_v2", { "Liga uma segunda voz (harmonizador): o pedal toca as duas notas ao mesmo tempo, por exemplo uma terceira ou uma quinta acima.",
                            "Turns on a second voice (harmoniser): the pedal plays two notes at once, for example a third or a fifth above." } },
            { "pitch_semi2", { "Os meios tons da segunda voz (7 = uma quinta acima, 4 = uma terceira maior, 12 = uma oitava).",
                               "The semitones of the second voice (7 = a fifth up, 4 = a major third, 12 = an octave)." } },
            { "pitch_semi", { "Quantos meios tons acima ou abaixo (12 = uma oitava, 7 = uma quinta).", "How many semitones up or down (12 = an octave, 7 = a fifth)." } },
            { "pitch_cents", { "Um acerto fino, até meio tom; uns poucos cents dobram a guitarra.", "A fine adjustment, up to half a semitone; a few cents double the guitar." } },
            { "pitch_mix", { "Mistura da voz transposta com a guitarra (100 % = só a voz).", "Blend of the shifted voice and the guitar (100 % = voice only)." } },

            // Flanger
            { "flanger_on", { "Liga e desliga o flanger.", "Turns the flanger on and off." } },
            { "flanger_sync", { "Do TAP: um ciclo por batida (a Velocidade afina-o); as figuras (1/4 a 4 compassos) põem um ciclo nesse tempo do Tap.", "From tap: one cycle per tap (Rate fine-tunes it); the note values (1/4 to 4 bars) put one cycle in that much of the Tap tempo." } },
            { "flanger_rate", { "A velocidade do varrimento com a Sincronia em Do TAP. O TAP escreve-a aqui, e rodá-la tira a divisão.", "The sweep speed with Sync on From tap. TAP writes it here, and turning it leaves the note value." } },
            { "flanger_depth", { "Quanto varre o atraso (até 4 oitavas acima do mínimo).", "How far the delay sweeps (up to 4 octaves above the minimum)." } },
            { "flanger_fb", { "Afia o efeito: positiva, mais metálico; negativa, mais oco.", "Sharpens the effect: positive is more metallic, negative more hollow." } },
            { "flanger_delay", { "O atraso mais curto do varrimento: mais atraso, efeito mais grave.", "The shortest delay of the sweep: more delay, a lower-pitched effect." } },
            { "flanger_mix", { "Mistura da cópia atrasada com o som direto.", "Blend of the delayed copy and the dry sound." } },

            // Slicer
            { "slicer_on", { "Liga e desliga o slicer.", "Turns the slicer on and off." } },
            { "slicer_div", { "A duração de cada passo, em figuras do andamento (1/4 a 1/16).", "The length of each step, as a note value of the tempo (1/4 to 1/16)." } },
            { "slicer_pattern", { "Que passos soam e quais calam (Alternado, Galope, Clave…).", "Which steps play and which are silent (Alternate, Gallop, Clave…)." } },
            { "slicer_depth", { "Quanto desce o volume nos passos calados.", "How far the volume drops on the silent steps." } },
            { "slicer_filtro", { "Os passos calados escurecem em vez de calar: a 0, corta o volume; a 100, só fecha os agudos.",
                                 "The silent steps go dark instead of quiet: at 0 it cuts the volume; at 100 it only closes the highs." } },
            { "slicer_balanco", { "Atrasa o segundo passo de cada par. A 100, o balanço da tercina.", "Delays the second step of each pair. At 100, a full triplet swing." } },
            { "slicer_estavel", { "Mantém o pedal ao volume da guitarra, com qualquer padrão: compara as partes mais fortes do que entra e do que sai.",
                                  "Keeps the pedal at the guitar's volume with any pattern: it compares the loudest parts of what goes in and what comes out." } },
            { "slicer_meu", { "Usa o padrão desenhado por ti na faixa dos 16 passos. Tocar num passo de um padrão feito copia-o para aqui.", "Uses the pattern you draw on the 16-step strip. Tapping a step of a ready-made pattern copies it here." } },
            { "slicer_p1", { "O volume do passo 1 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 1 of your pattern: full, half, low or mute." } },
            { "slicer_p2", { "O volume do passo 2 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 2 of your pattern: full, half, low or mute." } },
            { "slicer_p3", { "O volume do passo 3 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 3 of your pattern: full, half, low or mute." } },
            { "slicer_p4", { "O volume do passo 4 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 4 of your pattern: full, half, low or mute." } },
            { "slicer_p5", { "O volume do passo 5 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 5 of your pattern: full, half, low or mute." } },
            { "slicer_p6", { "O volume do passo 6 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 6 of your pattern: full, half, low or mute." } },
            { "slicer_p7", { "O volume do passo 7 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 7 of your pattern: full, half, low or mute." } },
            { "slicer_p8", { "O volume do passo 8 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 8 of your pattern: full, half, low or mute." } },
            { "slicer_p9", { "O volume do passo 9 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 9 of your pattern: full, half, low or mute." } },
            { "slicer_p10", { "O volume do passo 10 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 10 of your pattern: full, half, low or mute." } },
            { "slicer_p11", { "O volume do passo 11 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 11 of your pattern: full, half, low or mute." } },
            { "slicer_p12", { "O volume do passo 12 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 12 of your pattern: full, half, low or mute." } },
            { "slicer_p13", { "O volume do passo 13 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 13 of your pattern: full, half, low or mute." } },
            { "slicer_p14", { "O volume do passo 14 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 14 of your pattern: full, half, low or mute." } },
            { "slicer_p15", { "O volume do passo 15 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 15 of your pattern: full, half, low or mute." } },
            { "slicer_p16", { "O volume do passo 16 do teu padrão: cheio, meio, fraco ou mudo.", "The level of step 16 of your pattern: full, half, low or mute." } },
            { "slicer_duty", { "Quanto de cada passo soa. A 100 % soa o passo todo e os passos seguidos ficam ligados; com menos, cada um fecha antes do fim: notas mais curtas e secas.", "How much of each step sounds. At 100 % the whole step sounds and consecutive steps join; lower, each one closes early: shorter, choppier notes." } },
            { "slicer_smooth", { "A rampa de cada corte: pouca, seco e marcado; muita, mais macio.", "The ramp of each cut: little is sharp and choppy, more is smoother." } },
            { "slicer_forma", { "Como soa cada passo: Corte (plano), Decaimento (morre como uma nota dedilhada) ou Crescendo (nasce em swell).", "How each step sounds: Cut (flat), Decay (dies away like a plucked note) or Swell (fades in)." } },
            { "slicer_ao_tocar", { "Cada palhetada recomeça o padrão, para o ataque da nota nunca cair num passo calado. Desligado, o padrão anda sempre seguido. Preso ao compasso da DAW ou do metrónomo, segue o compasso.", "Every pick restarts the pattern, so the attack of a note never lands on a silent step. Off, the pattern just keeps running. Locked to the DAW or metronome beat, it follows the beat." } },
            { "slicer_estereo", { "Os passos que soam alternam entre a esquerda e a direita; 0 fica no meio.", "The playing steps alternate between left and right; 0 stays in the centre." } },

            // EQ paramétrico
            { "peq_on", { "Liga e desliga o EQ paramétrico.", "Turns the parametric EQ on and off." } },
            { "peq_hp", { "Corta os graves abaixo desta frequência (no mínimo, desligado).", "Cuts the bass below this frequency (at minimum, off)." } },
            { "peq_low_freq", { "Onde começa a prateleira dos graves.", "Where the bass shelf starts." } },
            { "peq_low_gain", { "Sobe ou baixa os graves (±15 dB).", "Boosts or cuts the bass (±15 dB)." } },
            { "peq_mid_freq", { "O centro do sino dos médios.", "The centre of the mid bell." } },
            { "peq_mid2_freq", { "Onde fica o segundo sino de médios (de origem a 2 kHz, nos médios-agudos).", "Where the second mid bell sits (2 kHz by default, in the upper mids)." } },
            { "peq_mid2_gain", { "Sobe ou baixa o segundo sino de médios. A 0 dB não mexe no som.", "Raises or lowers the second mid bell. At 0 dB it leaves the sound alone." } },
            { "peq_mid_din", { "Quanto o sino dos médios espera pela guitarra. A 0 está sempre lá; a 100 só trabalha quando essa zona salta acima do que é normal em ti. Bom para cortar a lama só nos acordes fortes.",
                                "How much the mid bell waits for the guitar. At 0 it is always there; at 100 it only works when that range jumps above what is normal for you. Good for cutting mud only on loud chords." } },
            { "peq_mid2_din", { "O mesmo no segundo sino. Com um corte entre 2 e 4 kHz, tira a aspereza das palhetadas fortes sem tapar o resto.",
                                 "The same for the second bell. With a cut between 2 and 4 kHz it removes the harshness of hard picking without dulling the rest." } },
            { "peq_inclina", { "Roda o som todo à volta dos 700 Hz: para a direita mais brilhante, para a esquerda mais escuro.", "Tilts the whole sound around 700 Hz: right is brighter, left is darker." } },
            { "peq_level", { "O volume à saída do EQ, para compensar o que os cortes tiram ou os ganhos juntam.", "The volume out of the EQ, to make up for what the cuts take away or the boosts add." } },
            { "peq_24db", { "Os cortes das pontas (graves e agudos) ficam com o dobro da inclinação: 24 dB por oitava em vez de 12.", "The low and high cuts get twice as steep: 24 dB per octave instead of 12." } },
            { "peq_mid2_q", { "A largura do segundo sino: Q alto, estreito; Q baixo, largo.", "The width of the second bell: high Q is narrow, low Q is wide." } },
            { "peq_mid_gain", { "Sobe ou baixa os médios (±15 dB).", "Boosts or cuts the mids (±15 dB)." } },
            { "peq_mid_q", { "A largura do sino: Q alto, estreito; Q baixo, largo.", "The bell width: high Q is narrow, low Q is wide." } },
            { "peq_high_freq", { "Onde começa a prateleira dos agudos.", "Where the treble shelf starts." } },
            { "peq_high_gain", { "Sobe ou baixa os agudos (±15 dB).", "Boosts or cuts the treble (±15 dB)." } },
            { "peq_lp", { "Corta os agudos acima desta frequência (no máximo, desligado).", "Cuts the treble above this frequency (at maximum, off)." } },

            // Tremolo
            { "trem_on", { "Liga e desliga o tremolo.", "Turns the tremolo on and off." } },
            { "trem_modo", { "Normal (o volume sobe e desce), Panorâmico (o som anda entre a esquerda e a direita; em mono não treme) Harmónico (os graves e os agudos sobem e descem ao contrário um do outro), Válvulas (o tremolo dos amps a válvulas: quente, com um pouco de grão quando o volume desce) ou Fotocélula (corta depressa e volta devagar, mais seco).", "Normal (the volume goes up and down), Panning (the sound moves between left and right; in mono it doesn't throb) or Harmonic (the lows and highs go up and down opposite each other). Tubes is the tube-amp tremolo: warm, with a little grit as the volume dips. Photocell cuts fast and comes back slowly, for a choppier feel." } },
            { "trem_wave", { "Suave, Triangular ou Quadrada (a cortar). Todas têm o mesmo volume médio.", "Smooth, Triangle or Square (choppy). All have the same average volume." } },
            { "trem_sync", { "Do TAP: um ciclo por batida (a Velocidade afina-o); as figuras (1/4, 1/8…) seguem o tempo do Tap.", "From tap: one cycle per tap (Rate fine-tunes it); the note values (1/4, 1/8…) follow the Tap tempo." } },
            { "trem_rate", { "A velocidade com a Sincronia em Do TAP. O TAP escreve-a aqui, e rodá-la tira a divisão.", "The speed with Sync on From tap. TAP writes it here, and turning it leaves the note value." } },
            { "trem_depth", { "Quanto desce o volume em cada ciclo.", "How far the volume drops in each cycle." } },

            // Delay
            { "delay_on", { "Liga e desliga o delay.", "Turns the delay on and off." } },
            { "delay_mode", { "Mono, ou Ping-pong (as repetições saltam da esquerda para a direita).", "Mono, or Ping-pong (repeats bounce left and right)." } },
            { "delay_pingpong", { "A largura em estéreo: as repetições alternam de lado. A 0 %, ao meio; a 100 %, cada uma toda de um lado (ping-pong).", "The stereo width: the repeats alternate sides. At 0 %, in the middle; at 100 %, each one fully on one side (ping-pong)." } },
            { "delay_sync", { "Do TAP: uma repetição por batida (o Tempo afina-a); as figuras (1/4, 1/8…) seguem o tempo do Tap.", "From tap: one repeat per tap (Time fine-tunes it); the note values (1/4, 1/8…) follow the Tap tempo." } },
            { "delay_time", { "O tempo entre repetições com a Sincronia em Do TAP. O TAP escreve-a aqui, e rodá-la tira a divisão. Rodá-lo a tocar faz as repetições subir ou descer de tom, como numa máquina de fita.", "The time between repeats with Sync on From tap. TAP writes it here, and turning it leaves the note value. Turning it while playing makes the repeats rise or fall in pitch, like a tape machine." } },
            { "delay_fb", { "Quantas repetições: acima de 100 % o delay auto-oscila.", "How many repeats: above 100 % the delay self-oscillates." } },
            { "delay_mix", { "O volume das repetições ao lado do som direto.", "The level of the repeats next to the dry sound." } },
            { "delay_lowcut", { "Tira os graves das repetições (no mínimo, desligado).", "Removes bass from the repeats (at minimum, off)." } },
            { "delay_highcut", { "Tira os agudos das repetições: repetições mais escuras.", "Removes treble from the repeats: darker repeats." } },
            { "delay_duck", { "As repetições baixam enquanto tocas e voltam quando paras.", "The repeats duck while you play and come back when you stop." } },
            { "delay_mod", { "As repetições desafinam devagar para cima e para baixo, como numa fita ou num analógico com modulação. A 0, paradas. A fundo, um terço de meio-tom para cada lado.",
                             "The repeats drift slowly sharp and flat, like a tape or a modulated analog delay. At 0, steady. At full, a third of a semitone each way." } },
            { "delay_modrate", { "A que velocidade a modulação anda: perto de 1 Hz soa a chorus, perto de 4 Hz a vibrato.",
                                 "How fast the modulation moves: near 1 Hz sounds like chorus, near 4 Hz like vibrato." } },
            { "delay_cabeca2", { "Uma segunda cabeça a ler a mesma fita, mais perto: junta uma repetição a uma parte do Tempo e faz padrões rítmicos. Só se ouve; quem alimenta as repetições é a cabeça principal.",
                                 "A second head reading the same tape, closer in: it adds a repeat at a fraction of the Time and makes rhythmic patterns. It is only heard; the main head feeds the repeats." } },
            { "delay_cabeca2_nivel", { "O volume da segunda cabeça em relação à principal.", "The volume of the second head next to the main one." } },
            { "delay_hold", { "Segura o que está no delay: repete sem morrer nem escurecer, e o que tocas a seguir passa por cima sem entrar.",
                              "Holds what is in the delay: it repeats without fading or getting darker, and what you play next goes on top without going in." } },
            { "delay_age", { "O carácter de fita: a 0, um delay limpo; a subir, as repetições oscilam um pouco de tom, saturam, ganham corpo nos graves e ficam mais escuras (mais ainda com o Tempo comprido, como numa fita a andar devagar).",
                             "The tape character: at 0, a clean delay; turning it up, the repeats wobble slightly in pitch, saturate, gain some low-end body and get darker (more so at long Times, like tape running slowly)." } },

            // Reverb
            { "reverb_on", { "Liga e desliga o reverb.", "Turns the reverb on and off." } },
            { "delay_diffusion", { "As repetições vão-se desfazendo numa cauda, entre o delay e o reverb. A 0, repetições limpas.",
                                   "The repeats gradually melt into a wash, between a delay and a reverb. At 0, clean repeats." } },
            { "reverb_mode", { "Hall (grande e liso), Sala (curta, com as primeiras reflexões: dá espaço sem lavar o som), Ambiente (a cauda cresce devagar depois da nota e ondula, para pads) Mola (o reverb dos amplificadores de guitarra, com o pingar da mola), Plate (denso e liso, o clássico dos estúdios) Shimmer (o Hall com a cauda a subir uma oitava), Catedral (enorme e escura, de 3 a 12 segundos) ou Cortada (o reverb «gated» dos anos 80: um bloco denso que acaba de repente; o Tamanho é a duração).",
                               "Hall (big and smooth), Room (short, with early reflections: space without washing the sound), Ambient (the tail swells slowly after the note and shimmers, for pads) Spring (the guitar amp reverb, with the spring's drip), Plate (dense and smooth, the studio classic) or Shimmer (the Hall with the tail rising an octave). Cathedral is huge and dark, 3 to 12 seconds. Gated is the 80s gated reverb: a dense burst that stops dead; Size sets its length." } },
            { "reverb_tom", { "A cor da cauda: para a esquerda mais escura, para a direita mais brilhante. A meio, o som de sempre.",
                              "The colour of the tail: left is darker, right is brighter. In the middle, the usual sound." } },
            { "reverb_duck", { "O reverb baixa enquanto tocas e cresce quando paras: as notas ficam claras e a cauda aparece nos intervalos.",
                               "The reverb drops while you play and blooms when you stop: notes stay clear and the tail fills the gaps." } },
            { "reverb_mode2", { "Um segundo modo a tocar ao mesmo tempo que o primeiro (por exemplo Mola com Hall, ou Plate com Shimmer), com o mesmo Tamanho. Nenhum: só o primeiro, como sempre. Gasta o dobro do processador no reverb.", "A second mode playing together with the first (for example Spring with Hall, or Plate with Shimmer), with the same Size. None: only the first, as before. Uses twice the CPU on the reverb." } },
            { "reverb_bal", { "Quanto de cada modo, quando há dois: a 0 só o primeiro, a 100 só o segundo, a meio os dois por igual.", "How much of each mode when two are on: 0 is only the first, 100 only the second, halfway both equally." } },
            { "reverb_width", { "A largura estéreo da cauda: a 100 % é o de sempre, mais baixo a cauda fecha-se para o meio, a 0 fica em mono.",
                                "The stereo width of the tail: at 100 % it is as usual, lower closes the tail towards the centre, at 0 it is mono." } },
            { "reverb_oitava", { "Só no Shimmer: quanto da cauda soa uma oitava acima. A 0 fica um Hall.", "Shimmer only: how much of the tail sounds an octave up. At 0 it is a Hall." } },
            { "reverb_tensao", { "Só na Mola: muda o pingar da mola (mais tensa, mais \"boing\").",
                                 "Spring mode only: changes the spring's drip (tighter, more \"boing\")." } },
            { "reverb_hold", { "Congela a cauda: fica a soar sem morrer, e o que tocas a seguir passa por cima.", "Freezes the tail: it keeps ringing, and what you play next goes on top." } },
            { "reverb_size", { "O tamanho da sala, isto é, quanto dura a cauda.", "The room size, that is, how long the tail lasts." } },
            { "reverb_mix", { "O volume do reverb ao lado do som direto.", "The reverb level next to the dry sound." } },
            { "reverb_predelay", { "Um atraso antes de o reverb começar: as notas ficam mais claras.", "A delay before the reverb starts: notes stay clearer." } },

            // Chorus
            { "chorus_on", { "Liga e desliga o chorus.", "Turns the chorus on and off." } },
            { "chorus_modo", { "Clássico: o de sempre, com uma voz de cada lado. Largo: quatro vozes, mais cheio e mais aberto, sem a nota abanar mais quando a volta é rápida. Analógico: como os pedais de chorus dos anos 80, com um atraso curto que anda em triângulo; mais líquido e mais escuro. Ensemble: três vozes com duas voltas cada uma, uma devagar e outra depressa, como as máquinas de cordas dos anos 70; o mais cheio.", "Classic: the original, with one voice per side. Wide: four voices, fuller and more open, and the pitch does not wobble more at fast rates. Analog: like the chorus pedals of the 80s, a short delay swept by a triangle; more liquid and darker. Ensemble: three voices with two sweeps each, one slow and one fast, like the string machines of the 70s; the lushest." } },
            { "chorus_lowcut", { "Os graves que ficam fora das vozes: sobe-o para o som grave ficar firme no meio e só os agudos ondularem. Não mexe no modo Classic.",
                                 "The lows kept out of the voices: turn it up so the low end stays solid in the middle and only the highs shimmer. It does nothing in Classic mode." } },
            { "trem_simetria", { "A forma da volta. A 50, igual a subir e a descer. Mais baixo, o volume cai depressa e volta devagar; mais alto, o contrário. Na onda quadrada, quanto tempo o som fica em cima.",
                                 "The shape of the cycle. At 50, the same up and down. Lower, the volume drops fast and comes back slowly; higher, the opposite. With the square wave, how long the sound stays up." } },
            { "trem_dinamica", { "O tremolo ouve a palheta: recolhe enquanto tocas com força e volta quando a nota se apaga. A 0, treme sempre igual.",
                                 "The tremolo listens to your picking: it backs off while you dig in and comes back as the note fades. At 0, it always throbs the same." } },
            { "reverb_mod", { "Quanto a cauda ondula. A 50 é a de sempre; a 0 fica parada; mais alto, a cauda ganha um chorus largo.",
                              "How much the tail moves. At 50 it is as always; at 0 it stays still; higher, the tail gets a wide chorus." } },
            { "reverb_graves", { "Quanto tempo duram os graves da cauda. A 50 é o de sempre; mais baixo, a cauda fica limpa por baixo; mais alto, quente e grande. Não mexe na Mola.",
                                 "How long the lows of the tail last. At 50 it is as always; lower, the tail is clean underneath; higher, warm and big. It does nothing with Spring." } },
            { "chorus_cor", { "O carácter das vozes: saturam, escurecem e vagueiam um pouco, como numa linha analógica. A 0, limpas. Nos modos Wide e Analog.", "The character of the voices: they saturate, get darker and drift a little, like an analogue delay line. At 0 they are clean. Wide and Analog modes." } },
            { "phaser_modo", { "Moderno: varre por igual em oitavas. Clássico: varre como um pedal dos anos 70 medido (demora-se em cima e passa depressa em baixo). Vibrato: só a altura a mexer. Sobe e Desce sem fim: os vales andam sempre para o mesmo lado; soam melhor devagar (abaixo de 0,3 Hz).", "Modern: sweeps evenly in octaves. Classic: sweeps like a measured 70s pedal (lingers high, passes quickly through the lows). Vibrato: only the pitch moves. Endless up and down: the notches always move the same way; best when slow (below 0.3 Hz)." } },
            { "phaser_cor", { "O carácter dos phasers antigos: satura um pouco, varre mais longe e a Ressonância fica mais vocal. A 0, limpo.", "The character of old phasers: a little saturation, a longer sweep and a more vocal Resonance. At 0 it is clean." } },
            { "univibe_modelo", { "Original: os quatro andares com os valores medidos num pedal verdadeiro dos anos 60, com os vales muito espalhados e um varrimento de várias oitavas. Suave: o modelo de antes, mais contido.", "Original: the four stages with the values measured on a real 60s pedal, with widely spread notches and a sweep of several octaves. Smooth: the previous model, more restrained." } },
            { "univibe_cor", { "O carácter do original: a entrada satura, a lâmpada varre mais fundo e o volume pulsa com ela. A 0, limpo.", "The character of the original: the input saturates, the lamp sweeps deeper and the volume throbs with it. At 0 it is clean." } },
            { "phaser_largura", { "Abre o phaser para os dois lados: a esquerda e a direita varrem desencontradas. A 0, os dois lados iguais. Só no loop.", "Opens the phaser across both sides: left and right sweep apart. At 0 both sides are the same. In the loop only." } },
            { "univibe_largura", { "Abre o univibe para os dois lados: cada um pulsa na sua vez. A 0, os dois lados iguais. Só no loop.", "Opens the univibe across both sides: each one pulses in turn. At 0 both sides are the same. In the loop only." } },
            { "chorus_sync", { "Do TAP: um ciclo por batida (a Velocidade afina-o); as figuras (1/16 a 4 compassos) põem um ciclo nesse tempo do Tap, da DAW ou do metrónomo.", "From tap: one cycle per tap (Rate fine-tunes it); the note values (1/16 to 4 bars) put one cycle in that much of the Tap, DAW or metronome tempo." } },
            { "tap_btn", { "Marca o tempo a bater. O Delay, o Tremolo, o Chorus, o Phaser, o Univibe, o Slicer, o Auto-wah e o arpejador seguem-no; em Do TAP, um ciclo por batida; numa divisão, a figura escolhida.", "Tap the tempo. Delay, Tremolo, Chorus, Phaser, Univibe, Slicer, Auto-wah and the arpeggiator follow it; on From tap, one cycle per tap; on a note value, that value." } },
            { "chorus_rate", { "A velocidade da oscilação.", "How fast it moves." } },
            { "chorus_depth", { "Quanto desafina a cópia.", "How much the copy is detuned." } },
            { "chorus_mix", { "O volume da cópia ao lado do som direto.", "The level of the copy next to the dry sound." } },

            // Sintetizador
            { "synth_on", { "Liga e desliga o sintetizador.", "Turns the synth on and off." } },
            { "synth_wave", { "Quadrada, Oitava abaixo, Dente de serra ou Pad. As duas últimas tocam uma nota de cada vez; num acorde, o baixo.", "Square, Octave down, Saw or Pad. The last two play one note at a time; on a chord, the bass note." } },
            { "synth_pos", { "Antes do amp (passa pelos pedais e pelo modelo) ou Ao lado do amp (junta-se limpo depois dele).", "Before the amp (goes through the pedals and the model) or Next to the amp (blended in clean after it)." } },
            { "synth_mix", { "Mistura do sintetizador com a guitarra.", "Blend of synth and guitar." } },
            { "synth_novo", { "O sintetizador polifónico: ouve cada corda e toca acordes inteiros. Desligado, o de antes, de uma nota só.",
                              "The polyphonic synth: it hears every string and plays full chords. Off, the earlier one-note synth." } },
            { "synth_toque", { "Quanto a força da palhetada muda o som. A meio, o do som escolhido; a 0, sempre igual; a 10, um toque leve fica escuro e um forte abre-se todo.", "How much your picking strength changes the sound. In the middle, as the sound was made; at 0, always the same; at 10, soft picks stay dark and hard ones open right up." } },
            { "synth_nivel", { "O volume do Synth polifónico. A 0 dB fica ao volume da guitarra pelo amp. Os sons guardados antes da 1.27 ficam a -6 dB, que era como soavam: sobe-o se quiseres o Synth mais à frente.", "The volume of the polyphonic Synth. At 0 dB it sits at the level of the guitar through the amp. Sounds saved before 1.27 stay at -6 dB, which is how they sounded: turn it up if you want the Synth further forward." } },
            { "synth_cresce", { "O som abre-se e ganha vibrato enquanto a nota dura. A 0, fica como começou.", "The sound opens up and gains vibrato while the note lasts. At 0, it stays as it started." } },
            { "synth_som", { "O som do sintetizador polifónico.", "The polyphonic synth's sound." } },
            { "synth_brilho", { "Abre ou fecha o filtro do som. A 5, como ele vem.", "Opens or closes the sound's filter. At 5, as it comes." } },
            { "synth_larga", { "Quanto tempo o som fica depois de a corda parar. A 5, como ele vem.", "How long the sound lingers after the string stops. At 5, as it comes." } },
            { "synth_espaco", { "O reverb do próprio sintetizador. A 0, seco; a 5, como o som vem.", "The synth's own reverb. At 0, dry; at 5, as the sound comes." } },
            { "synth_oitava", { "Toca uma oitava abaixo ou acima da guitarra.", "Plays one octave below or above the guitar." } },
            { "synth_filter", { "O corte do filtro: mais baixo, som mais escuro.", "Filter cutoff: lower is darker." } },
            { "synth_sustain", { "Quanto a nota aguenta o volume: a 0 morre com a corda, no máximo fica quase ao volume da palhetada até a corda se calar.",
                                 "How long the note holds its volume: at 0 it dies with the string, at full it stays close to the pick volume until the string goes quiet." } },
            { "synth_sub", { "Junta uma onda quadrada uma oitava abaixo: dá peso e fundo.", "Adds a square wave one octave below: weight and low end." } },
            { "synth_queda", { "O filtro abre com a palhetada e fecha sozinho, tanto mais depressa quanto mais alto. A 0 segue a corda.",
                               "The filter opens with the pick and closes by itself, the faster the higher this is. At 0 it follows the string." } },
            { "synth_detune", { "Um segundo oscilador ao lado do primeiro, até 25 cents: o som engrossa e bate. No Pad e na Supersaw, abre as vozes.", "A second oscillator next to the first, up to 25 cents away: the sound thickens and beats. On Pad and Supersaw it spreads the voices." } },
            { "synth_polos", { "O filtro de 24 dB por oitava, em escada, como nos sintetizadores clássicos: corta mais a direito e a Ressonância canta. Desligado, o de 12 dB.", "The 24 dB per octave ladder filter, as in classic synths: a steeper cut, and Resonance sings. Off: the 12 dB one." } },
            { "synth_reso", { "Realça a frequência de corte do filtro (som mais «sintético»).", "Emphasises the filter cutoff (a more \"synthy\" sound)." } },
            { "synth_env", { "Quanto a força da palheta abre o filtro.", "How much your picking strength opens the filter." } },
            { "synth_attack", { "O som entra devagar (até ~1,2 s) em vez de logo.", "The sound fades in (up to ~1.2 s) instead of starting at once." } },

            // Arpejador
            { "arp_on", { "Liga e desliga o arpejador.", "Turns the arpeggiator on and off." } },
            { "arp_pattern", { "A ordem das notas do acorde: sobe, desce, sobe e desce, ao acaso, de fora para dentro, de dentro para fora, ou «baixo e notas» (o baixo a alternar com as outras).", "The order of the chord notes: up, down, up and down, random, outside in, inside out, or «bass & notes» (the bass alternating with the others)." } },
            { "arp_division", { "Quantas notas por tempo: colcheias, semicolcheias, tercinas ou semínimas.", "How many notes per beat: eighths, sixteenths, triplets or quarters." } },
            { "arp_attacks", { "Como arranca. «Ao 1.º acorde»: começa logo, com o último andamento que teve (ou 120), e passa ao teu quando ouvir três palhetadas a tempo. De 2 a 8 ataques: espera por essas palhetadas a tempo antes de tocar, para entrar certo com uma banda.", "How it starts. \"First chord\": it starts at once, at the last tempo it had (or 120), and moves to yours once it hears three strums in time. 2 to 8 attacks: it waits for that many strums in time before playing, to come in right with a band." } },
            { "arp_sync", { "Segue o andamento do programa de gravação (DAW) em vez do das palhetadas.", "Follows the recording program's (DAW) tempo instead of your strums." } },
            { "arp_swing", { "Atrasa as notas pares: dá balanço.", "Delays the even notes: adds swing." } },
            { "arp_gate", { "Quanto dura cada nota (curta e picada ou ligada à seguinte).", "How long each note lasts (short and staccato or joined to the next)." } },
            { "arp_som", { "O som do arpejo: um dos 46 do Synth, por famílias, ou os oito clássicos.", "The arpeggio sound: one of the Synth's 46, by family, or the eight classics." } },
            { "arp_wave", { "O som do arpejo: Pluck (corda), Quadrada, Dente de serra, Sino, Pad, Baixo, Órgão ou Lead. As notas abrem-se pelo estéreo.", "The arpeggio sound: Pluck (string), Square, Saw, Bell, Pad, Bass, Organ or Lead. Notes spread across the stereo field." } },
            { "arp_tone", { "Mais escuro ou mais brilhante.", "Darker or brighter." } },
            { "arp_level", { "O volume do arpejo.", "The arpeggio volume." } },
            { "arp_seguir", { "O andamento acompanha as tuas palhetadas enquanto tocas: se aceleras ou abrandas, o arpejo vai contigo.", "The tempo follows your strumming while you play: speed up or slow down and the arpeggio goes with you." } },
            { "arp_mix", { "Guitarra e arpejo: a meio, os dois; para a esquerda, mais guitarra; para a direita, só o arpejo.", "Guitar and arpeggio: in the middle, both; to the left, more guitar; to the right, only the arpeggio." } },
            { "arp_voz", { "Como tocaste: arpeja as notas que tocaste, na tua posição. Acorde arrumado: as notas do acorde a partir do baixo.", "As played: arpeggiates the notes you played, in your voicing. Arranged chord: the chord notes up from the bass." } },
            { "arp_pos", { "Onde o arpejo entra: em frente do amp (passa pelo amp e pelos pedais da frente), no loop (depois do amp, antes do looper, do delay e do reverb) ou em POST (no fim de tudo, limpo).", "Where the arpeggio goes in: in front of the amp (through the amp and the front pedals), in the loop (after the amp, before the looper, delay and reverb) or POST (at the very end, clean)." } },
            { "arp_oitavas", { "Em quantas oitavas o padrão corre as notas do acorde (1 a 4).", "How many octaves the pattern runs the chord notes over (1 to 4)." } },
            { "arp_passos", { "Quantos passos tem o sequenciador antes de voltar ao primeiro. Na faixa por baixo, cada passo é uma nota, um acento, um ratchet (2 ou 3 notas no passo), um talvez (toca com a Chance), uma nota ligada à de antes ou uma pausa.", "How many steps the sequencer has before going back to the first. In the strip below, each step is a note, an accent, a ratchet (2 or 3 notes in the step), a maybe (plays with the Chance), a note tied to the one before or a rest." } },
            { "arp_chance", { "A probabilidade de soarem os passos «talvez» (os do ponto de interrogação): a 50 % tocam metade das vezes, ao acaso.", "How likely the \"maybe\" steps (the ones with a question mark) are to play: at 50 % they play half the time, at random." } },
            { "arp_eu_hits", { "Ritmo euclidiano: espalha este número de notas o mais igual possível pelos passos (3 em 8 é o tresillo). Os outros passos calam-se; os que tocam guardam o acento, o ratchet ou o talvez. Desligado: os passos como estão.", "Euclidean rhythm: spreads this many notes as evenly as possible across the steps (3 in 8 is the tresillo). The other steps go quiet; the ones that play keep their accent, ratchet or maybe. Off: the steps as they are." } },
            { "arp_eu_rodar", { "Roda o ritmo euclidiano este número de passos para a direita.", "Rotates the Euclidean rhythm this many steps to the right." } },
            { "arp_humano", { "Humanizar: cada nota entra até 12 ms mais tarde, ao acaso, e com a força a variar até 25 %, para não soar a máquina.", "Humanize: each note comes in up to 12 ms late, at random, with its strength varying by up to 25 %, so it sounds less like a machine." } },

            // Looper e metrónomo
            { "loop_level", { "O volume do loop.", "The loop volume." } },
            { "delay_tipo", { "A máquina. Fita: a de sempre, com as oscilações e a saturação da fita. Analógico: as repetições escurecem com o Tempo, como num pedal analógico, e o botão Fita passa a ser a saturação. Digital: repetições limpas. Reverso: o que tocaste volta de trás para a frente.", "The machine. Tape: the original, with tape wobble and saturation. Analog: repeats get darker with Time, like an analogue pedal, and the Tape knob becomes its saturation. Digital: clean repeats. Reverse: what you played comes back backwards." } },
            { "loop_reverse", { "O loop toca de trás para a frente. O que se sobrepuser assim fica ao contrário quando voltares à direção normal.", "The loop plays backwards. What you overdub this way will be reversed when you go back to normal." } },
            { "loop_desgaste", { "Quanto as camadas antigas baixam em cada volta a sobrepor: as novas ficam à frente e o loop vai mudando. A 0, ficam como estão.", "How much older layers drop on every overdub pass: new ones stay in front and the loop evolves. At 0 they stay as they are." } },
            { "loop_saida", { "Ao parar, o loop desvanece neste tempo em vez de cortar. Parar outra vez pára logo.", "On stop, the loop fades out over this time instead of cutting. Stopping again stops at once." } },
            { "loop_quant", { "Acertar ao compasso: o loop fica com um número inteiro de compassos do andamento (o do TAP ou do metrónomo). Se fechares cedo, continua a gravar até ao compasso; se fechares tarde, corta.", "Snap to bar: the loop gets a whole number of bars at the current tempo (TAP or metronome). Close early and it keeps recording up to the bar; close late and it trims." } },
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
            { "hum", { "Tira o zumbido da corrente (50 Hz na Europa, 60 Hz nas Américas) e todos os harmónicos até aos 5 kHz. Aprende-o enquanto não tocas e não mexe nas notas.",
                       "Removes mains hum (50 Hz in Europe, 60 Hz in the Americas) and all its harmonics up to 5 kHz. It learns the hum while you are not playing and leaves your notes alone." } },

            // MIDI para fora
            { "midi_clock", { "Manda o relógio MIDI com o andamento, para outros aparelhos o seguirem.", "Sends MIDI clock at the current tempo, so other gear can follow it." } },
            { "pc_out", { "O Program Change que sai ao carregar este preset (0 = nenhum).", "The Program Change sent when this preset loads (0 = none)." } },
            { "pc_channel", { "O canal MIDI desse Program Change.", "The MIDI channel of that Program Change." } },

            // EQ gráfico
            { "geq_on", { "Liga e desliga o EQ gráfico.", "Turns the graphic EQ on and off." } },
            { "geq_level", { "O volume à saída do EQ: compensa o que as bandas sobem ou descem, ou sobe-o para o EQ servir de boost num solo. A 0 dB não mexe.",
                             "The volume at the EQ's output: make up for what the bands raise or cut, or turn it up to use the EQ as a solo boost. At 0 dB it does nothing." } },
            { "geq_exato", { "Cada fader dá o que marca. Desligado, as bandas vizinhas somam-se: vários faders subidos dão mais do que mostram (como estava antes da 1.24).",
                             "Each fader gives what it shows. Off, neighbouring bands add up: several raised faders give more than they show (as it was before 1.24)." } },
            { "geq_dez", { "Dez bandas mais estreitas (100 Hz a 6,3 kHz, ±12 dB) em vez das sete: para acertos mais finos. Cada modo guarda os seus faders; o pedal desenhado mostra sempre as sete.", "Ten narrower bands (100 Hz to 6.3 kHz, ±12 dB) instead of the seven, for finer adjustments. Each mode keeps its own faders; the drawn pedal always shows the seven." } },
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
