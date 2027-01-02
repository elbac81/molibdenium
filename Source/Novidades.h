#pragma once

// As novidades de cada versão, para a janela que aparece na primeira vez que o programa arranca
// depois de uma atualização (v0.93, pedido do utilizador: «as próximas versões devem sempre dizer
// quais as novidades a primeira vez que o programa arranca»).
//
// REGRA: cada versão nova junta aqui a sua entrada, no topo, em português e em inglês, curta (o que
// o utilizador vê, sem pormenores técnicos). O resumo longo continua no LEIA-ME.

#include <juce_core/juce_core.h>
#include <vector>

namespace novidades
{
    struct Item { const char* pt; const char* en; };
    struct Versao { const char* versao; std::vector<Item> itens; };

    // A mais recente primeiro.
    inline const std::vector<Versao>& lista()
    {
        static const std::vector<Versao> l {
            { "1.30", {
                { "Overdrive na qualidade Leve (a que o programa usa quando poupa processador): todas as vozes ficam muito mais limpas, as distorções com os agudos menos ásperos e as outras com o brilho de volta.",
                  "Overdrive in Light quality (the one used when saving CPU): every voice is much cleaner: the distortions have less harsh highs and the others get their sparkle back." },
                { "Auto-wah: se um som antigo sobe de volume ao ligá-lo, o botão diz «Steady the volume» (Estabilizar volume). Um toque resolve.",
                  "Auto-wah: if an older sound jumps in volume when you turn it on, the button says Steady the volume. One tap fixes it." } } },
            { "1.29", {
                { "Parâmetros simples ou completos: cada pedal tem no canto da gaveta um botão «Completo». Apagado, só se vê o que se mexe a tocar; aceso, vê-se tudo. Em Opções escolhes para todos de uma vez. O som não muda.",
                  "Simple or full parameters: each pedal has a Full button in the corner of its drawer. Off, you only see what you reach for while playing; on, you see everything. Options sets them all at once. The sound doesn't change." },
                { "Coluna com dois microfones: um já não tira os graves ao outro. O som fica tão cheio como o dos dois.",
                  "Cabinet with two mics: one no longer takes the lows out of the other. The sound stays as full as the two of them." } } },
            { "1.28", {
                { "Som do amp com mais corpo e menos anasalado, em todos os teus sons e sem mudar o volume. No botão Corpo, na página «Som» da coluna, dás mais ou menos; a 0 fica como era.",
                  "A fuller, less nasal amp sound, in all your sounds and at the same volume. The Body knob, on the cabinet's Sound page, gives you more or less of it; at 0 it is as it was." },
                { "Coluna com dois microfones: alinham-se também pelos graves, para não deixarem o som fino.",
                  "Cabinet with two mics: they now line up by the lows as well, so they no longer thin the sound out." },
                { "O Synth responde mais depressa: as notas soltas entram uns 15 ms mais cedo e os acordes até 20, e toca menos notas que não tocaste.",
                  "The Synth answers faster: single notes come in about 15 ms sooner and chords up to 20, and it plays fewer notes you didn't." },
                { "Os sons do Synth ficam mais perto uns dos outros em volume: trocar de som já não salta tanto. Os que já tinhas guardado não mudam de volume.",
                  "The Synth's sounds sit closer to each other in volume: changing sound no longer jumps as much. The ones you had saved keep their volume." },
                { "Overdrive: o Metal e o Laranja ficam mais limpos nas notas agudas com muito ganho.",
                  "Overdrive: the Metal and Orange voices are cleaner on high notes with a lot of gain." } } },
            { "1.27", {
                { "O Arpejador toca os 46 sons do Synth, com doze arpejos prontos: Cascata, Estrelas, Estádio, Barroco, Dança, Ácido… Toca em «Som» para escolher.",
                  "The Arpeggiator plays the Synth's 46 sounds, with twelve ready-made arpeggios: Cascade, Stars, Stadium, Baroque, Dance, Acid… Tap Sound to choose." },
                { "Sons prontos no Octaver, Phaser, Univibe, Chorus, Tremolo e Reverb: 38 ao todo, num menu ao lado do nome.",
                  "Ready sounds for the Octaver, Phaser, Univibe, Chorus, Tremolo and Reverb: 38 in all, in a menu next to the name." },
                { "Synth com dois botões novos: Toque (a força da palhetada muda o som) e Crescer (o som abre-se e ganha vibrato enquanto a nota dura).",
                  "Two new Synth knobs: Touch (your picking strength changes the sound) and Bloom (the sound opens up and gains vibrato while the note lasts)." },
                { "Phaser e Univibe com Volume estável: ficam ao volume da guitarra em qualquer modo e com qualquer Ressonância.",
                  "Phaser and Univibe with Steady volume: they stay at the guitar's volume in any mode and at any Resonance." },
                { "O Arpejador arranca ao primeiro acorde, mesmo a tempo livre, e passa ao teu andamento quando ouve três palhetadas a tempo. Em «Ataques» podes pô-lo a esperar por elas, como antes.",
                  "The Arpeggiator starts on your first chord, even in free time, and moves to your tempo once it hears three strums in time. In Attacks you can make it wait for them, as before." },
                { "Synth com botão de Nível: um Synth novo entra ao volume da guitarra pelo amp (6 dB acima). Os sons que já tinhas ficam como estavam, a -6 dB.",
                  "Synth Level knob: a new Synth comes in at the volume of the guitar through the amp (6 dB up). The sounds you already had stay as they were, at -6 dB." },
                { "Correções: o Synth falhava nas notas muito graves do «Baixo de dedos» na oitava de baixo; as cordas dedilhadas do Synth e a Mola do Reverb soavam diferente a 96 kHz; ligar o Delay ou o Reverb pesava num instante.",
                  "Fixes: the Synth misbehaved on the lowest notes of Finger bass an octave down; the Synth's plucked strings and the Spring reverb sounded different at 96 kHz; switching the Delay or the Reverb on cost a burst of CPU." } } },
            { "1.26", {
                { "Synth novo, polifónico: ouve cada corda com uma rede neuronal treinada em guitarra e toca acordes inteiros, em estéreo, com 46 sons em sete famílias: pads, cordas, teclas, sinos, leads, metais e baixos. Segue bends e vibrato.",
                  "New polyphonic Synth: it hears every string with a neural network trained on guitar and plays full chords, in stereo, with 46 sounds in seven families: pads, strings, keys, bells, leads, brass and basses. It follows bends and vibrato." },
                { "O Synth adapta-se ao processador: segue a Qualidade e, na Automática, fica mais leve sozinho quando o PC não chega.",
                  "The Synth adapts to your processor: it follows the Quality setting and, on Automatic, gets lighter by itself when the PC can't keep up." },
                { "Slicer novo: seis sons prontos com acentos, Filtro (os passos escurecem em vez de calar), Balanço e Volume estável.",
                  "New Slicer: six ready-made sounds with accents, Filter (steps go dark instead of quiet), Swing and Steady volume." },
                { "Qualidade como nos jogos: Automática, Baixa, Média, Alta ou Máxima, com o que cada uma gasta no teu PC. Nas Opções, ou a tocar no medidor do DSP.",
                  "Quality like in a game: Automatic, Low, Medium, High or Maximum, with what each one costs on your PC. In Options, or tap the DSP meter." },
                { "Compressor com Volume estável: fica ao volume da guitarra, com qualquer Sustain, num riff, num acorde ou num solo.",
                  "Compressor with Steady volume: it stays at the guitar's volume at any Sustain, on a riff, a chord or a solo." },
                { "Outboard com Volume estável, no menu de cada unidade: ouves a cor do aparelho e não o volume dele, com qualquer Drive. Liga-se sozinho ao pores uma captura numa unidade vazia.",
                  "Outboard with Steady volume, in each unit's menu: you hear the unit's colour, not its loudness, at any Drive. It turns itself on when you load a capture into an empty unit." },
                { "Ao tocar no medidor do DSP vês o que gasta cada parte: amp, pedal NAM, outboard, coluna e pedais.",
                  "Tap the DSP meter to see what each part costs: amp, NAM pedal, outboard, cabinet and pedals." },
                { "A qualidade Automática passa a descer também quando o som falha, mesmo com o processador folgado em média.",
                  "Automatic quality now also steps down when the sound drops out, even if the processor looks free on average." },
                { "Quando o processador não chega, o programa propõe baixar a qualidade.",
                  "When the processor can't keep up, the program offers to lower the quality." },
                { "Modelos NAM mais leves nos processadores sem AVX2, com o mesmo som.",
                  "Lighter NAM models on processors without AVX2, with the same sound." },
                { "Auto-wah com Volume estável: o pedal fica ao volume da guitarra, seja num riff abafado, num acorde ou num solo. Os seis sons prontos já o trazem ligado; os teus sons guardados ficam como estavam.",
                  "Auto-wah with Steady volume: the pedal stays at the guitar's volume, on a muted riff, a chord or a solo. The six ready-made sounds have it on; your saved sounds stay as they were." },
                { "Synth: deixa de tocar a oitava errada a seguir às palhetadas graves abafadas.",
                  "Synth: it no longer plays the wrong octave right after low muted picks." } } },
            { "1.25", {
                { "Synth refeito: segue os bends e o vibrato de perto, apanha melhor as notas a seguir à palhetada, e tem seis sons prontos (Baixo, Lead, Pad, Órgão, Dedilhado e Muralha). A Sustentação segura a nota, o Sub junta uma oitava abaixo e a Queda fecha o filtro sozinha. Quatro botões à vista; o resto está em «Mais».",
                  "Synth rebuilt: it follows bends and vibrato closely, catches notes better right after the pick, and has six ready-made sounds (Bass, Lead, Pad, Organ, Pluck and Wall). Sustain holds the note, Sub adds an octave below and Decay closes the filter by itself. Four knobs in view; the rest is under More." },
                { "Arpeggiator com seis sons prontos (Cascata, Caixa de música, Pulsar, Baixo vivo, Nuvem e Consola) e quatro botões à vista. Corrige mais depressa o acorde e o baixo depois da palhetada, e já não inventa acordes num bend.",
                  "Arpeggiator with six ready-made sounds (Cascade, Music box, Pulse, Live bass, Cloud and Console) and four knobs in view. It corrects the chord and the bass faster after the pick, and no longer invents chords on a bend." },
                { "Mais leve onde dava picos: o Arpeggiator e o Octaver faziam contas pesadas de uma só vez, o que podia estalar num PC mais fraco. Agora vão repartidas, com o mesmo som.",
                  "Lighter where it spiked: the Arpeggiator and the Octaver did heavy sums all at once, which could crackle on a slower PC. Now they are spread out, with the same sound." },
                { "Outboard: o nível de cada unidade, no menu dela. Compressor: de origem já não baixa tanto o volume.",
                  "Outboard: the level of each unit, in its menu. Compressor: by default it no longer lowers the volume as much." } } },
            { "1.24", {
                { "EQ gráfico que diz a verdade: com o Exato, cada fader dá mesmo o que marca (antes, dez faders a +6 davam quase +10). A curva desenha-se por trás dos faders e há seis sons prontos: Solo, Corpo, Sem lama, Presença, Cavado e Macio. Os teus sons guardados ficam como estavam; liga o Exato neles se quiseres.",
                  "A graphic EQ that tells the truth: with Exact on, each fader gives just what it shows (before, ten faders at +6 gave almost +10). The curve is drawn behind the faders and there are six ready-made sounds: Solo, Body, No mud, Presence, Scooped and Soft. Your saved sounds stay as they were; turn Exact on in them if you like." },
                { "Auto-wah: o volume do Funk, Quá-quá, Fala e Ao contrário foi acertado com gravações de guitarra a sério.",
                  "Auto-wah: the volume of Funk, Quack, Talk and Reverse was set with real guitar recordings." } } },
            { "1.23", {
                { "Mais leve em qualquer PC: o Tonedraw mede o processador ao carregar os modelos e começa logo na melhor qualidade que ele aguenta. Baixa se o processador ficar ocupado e volta a subir, com a guitarra calada, quando há folga.",
                  "Lighter on any PC: Tonedraw measures the processor when it loads the models and starts straight at the best quality it can take. It steps down if the processor gets busy and climbs back, while the guitar is silent, when there is room." },
                { "EQ paramétrico refeito: uma curva grande com pontos que se arrastam e o som a mexer por trás, seis sons prontos, médios dinâmicos (só cortam quando essa zona salta), cortes de 24 dB, Inclinação e Nível. «Achar aspereza» ouve-te tocar uns segundos e põe o corte sozinho.",
                  "Param EQ rebuilt: a large curve with points you drag and the sound moving behind it, six ready-made sounds, dynamic mids (they only cut when that range jumps out), 24 dB cuts, Tilt and Level. \"Find harshness\" listens to you for a few seconds and sets the cut by itself." },
                { "Compressor com cinco modos: Limpo (o de sempre), Ótico (macio, larga em dois tempos), FET (agarra o ataque e ganha corpo), Clássico (o aperto dos pedais de sempre, com o estalo da palheta à frente) e Bandas (graves, médios e agudos cada um por si).",
                  "Compressor with five modes: Clean (as before), Optical (smooth, two-stage release), FET (grabs the attack and adds body), Classic (the squeeze of the well-known pedals, with the pick snap up front) and Bands (lows, mids and highs each on their own)." },
                { "Auto-wah mais simples: seis sons prontos (Funk, Quá-quá, Gordo, Ao contrário, Fala e Vaivém), quatro botões à vista e uma barra que mostra o filtro a abrir com a tua palhetada. O resto está em «Mais». Ao juntar o pedal, entra logo o Funk.",
                  "Simpler Auto-wah: six ready-made sounds (Funk, Quack, Fat, Reverse, Talk and Rocking), four knobs in view and a bar that shows the filter opening as you pick. The rest is under More. Adding the pedal starts you on Funk." },
                { "Coluna: segundo microfone (outra IR no mesmo canal, alinhada sozinha com a primeira), cortes de graves e de agudos, Altifalante (o cone cede nas notas graves), Sala (a coluna à tua frente, não dentro da cabeça) e Dobra (uma segunda guitarra do outro lado). Carrega na coluna e depois em «Som».",
                  "Cabinet: second mic (another IR on the same channel, aligned with the first by itself), low and high cut, Speaker (the cone gives way on low notes), Room (the cabinet in front of you, not inside your head) and Doubler (a second guitar on the other side). Tap the cabinet, then Sound." },
                { "Chorus: modo Ensemble (três vozes com duas voltas cada, como as máquinas de cordas) e Corte de graves, para o som grave ficar firme no meio. O Analógico ganhou os filtros dos pedais a sério.",
                  "Chorus: Ensemble mode (three voices with two sweeps each, like the string machines) and Low cut, to keep the low end solid in the middle. Analog now has the filters of the real pedals." },
                { "Tremolo: Simetria (cai depressa e volta devagar, ou o contrário) e Dinâmica (recolhe quando tocas com força e volta quando a nota se apaga).",
                  "Tremolo: Symmetry (drops fast and comes back slowly, or the opposite) and Dynamics (backs off when you dig in and comes back as the note fades)." },
                { "Auto-wah: tipos Passa-alto e Vogal (o filtro fala), Mistura, Cor (a ressonância satura) e Fotocélula (fecha devagar no fim). No loop, também filtra o estéreo do Chorus.",
                  "Auto-wah: High-pass and Vowel types (the filter talks), Mix, Color (the resonance saturates) and Photocell (closes slowly at the end). In the loop it now filters the stereo of the Chorus too." },
                { "Reverb: Modulação (da cauda parada à cauda a ondular) e Graves (quanto tempo dura o fundo da cauda).",
                  "Reverb: Modulation (from a still tail to a moving one) and Bass (how long the low end of the tail lasts)." },
                { "Univibe: com a Cor, cada andar satura como no pedal medido, mais de um lado do que do outro.",
                  "Univibe: with Color, each stage saturates like the measured pedal, more on one side than the other." },
                { "Phaser: cinco modos. O Clássico varre como um pedal dos anos 70 medido, o Vibrato mexe só na altura, e o Sobe e o Desce sem fim nunca voltam para trás.",
                  "Phaser: five modes. Classic sweeps like a measured 70s pedal, Vibrato moves only the pitch, and Endless up and down never turn back." },
                { "Sintetizador: onda Supersaw (sete serras desafinadas), Desafinação (um segundo oscilador) e filtro de 24 dB em escada.",
                  "Synth: Supersaw wave (seven detuned saws), Detune (a second oscillator) and a 24 dB ladder filter." },
                { "Slicer: Meu padrão. Desenha os 16 passos na faixa, cada um cheio, a meio, fraco ou mudo.",
                  "Slicer: My pattern. Draw the 16 steps on the strip, each one full, half, low or mute." },
                { "Octaver: Ataque (as oitavas crescem a cada nota, como um órgão) e Desafinação (uma segunda voz das oitavas).",
                  "Octaver: Attack (the octaves swell in on every note, like an organ) and Detune (a second voice of the octaves)." },
                { "Looper: desfaz várias camadas, toca ao contrário, as camadas antigas podem perder volume, desvanece ao parar, e o loop guarda-se e abre-se de um ficheiro. A volta emenda sem buraco.",
                  "Looper: undo several layers, reverse, older layers can fade as you add new ones, fade out on stop, and save or open the loop as a file. The loop point now joins without a gap." },
            } },
            { "1.22", {
                { "Delay: Modulação (as repetições ondulam, como numa fita), 2.ª cabeça (uma repetição a 3/4, 2/3, 1/2 ou 0,62 do Tempo, para padrões rítmicos) e Hold (segura o que está a soar e tocas por cima).",
                  "Delay: Modulation (the repeats drift, like a tape), 2nd head (a repeat at 3/4, 2/3, 1/2 or 0.62 of the Time, for rhythmic patterns) and Hold (holds what is ringing while you play on top)." },
                { "Delay Analógico refeito como os pedais de chip: cada repetição mais escura do que a anterior, o som mais sujo nos tempos compridos e o sopro a sumir com as repetições.",
                  "Analog delay rebuilt like the chip pedals: each repeat darker than the last, grittier at long times, and the hiss fading away with the repeats." },
                { "Boost: Voz (Limpo, Médios, Agudos, Gordo), Tight (tira graves antes do ganho) e Cor (toca baixo e sai limpo, toca forte e satura). Com tudo como estava, o som é o de antes.",
                  "Boost: Voice (Clean, Mid, Treble, Fat), Tight (takes lows out before the gain) and Color (play soft and it stays clean, dig in and it saturates). Left as it was, it sounds as before." },
            } },
            { "1.21", {
                { "A entrada «Beta tester…» saiu das Options: o programa de beta testers está parado. O Tonedraw continua igual para toda a gente.",
                  "The \"Beta tester…\" entry is gone from Options: the beta tester programme is on hold. Tonedraw stays the same for everyone." },
            } },
            { "1.20", {
                { "EQ gráfico: fader novo, Level, o último da gaveta. Compensa o que as bandas sobem ou descem, ou sobe-o para o EQ servir de boost num solo. A 0 dB não mexe.",
                  "Graphic EQ: a new fader, Level, the last one in the drawer. Make up for what the bands raise or cut, or turn it up to use the EQ as a solo boost. At 0 dB it does nothing." },
            } },
            { "1.19", {
                { "Outboard: duas unidades de rack a seguir à coluna, cada uma com uma captura NAM de material de estúdio (um pré, uma fita, um canal de mesa). Um toque no nome escolhe a captura, as setas andam pelas da pasta.",
                  "Outboard: two rack units after the cabinet, each with a NAM capture of studio gear (a preamp, a tape machine, a console channel). Tap the name to choose the capture; the arrows step through the folder." },
                { "Em cada unidade: Drive (quanto se empurra o aparelho, sem mexer no volume) e Mix (junta o som direto).",
                  "On each unit: Drive (how hard you push it, without changing the volume) and Mix (blends in the dry sound)." },
                { "As filas passam a ter quatro pedais cada, para dar lugar ao outboard. Num patch com mais, os desligados a mais ficam à espera no «+»; os ligados ficam todos.",
                  "Each row now holds four pedals, to make room for the outboard. In a patch with more, the extra ones that are off wait behind the +; the ones that are on all stay." },
            } },
            { "1.18", {
                { "Compressor: botão novo, Tom. Para a direita mais brilho e menos graves; para a esquerda o contrário, e tira o chiado que o Sustain alto levanta. A 5 não mexe.",
                  "Compressor: a new knob, Tone. To the right more sparkle and less low end; to the left the opposite, and it tames the hiss a high Sustain brings up. At 5 it does nothing." },
                { "Corrigido: o 200 Hz Nudge do Octaver não aparecia na gaveta do pedal.",
                  "Fixed: the Octaver's 200 Hz Nudge did not show in the pedal's drawer." },
                { "O instalador pede ao Windows para refrescar os ícones: o atalho deixa de mostrar o ícone antigo.",
                  "The installer asks Windows to refresh its icons: the shortcut stops showing the old icon." },
            } },
            { "1.17", {
                { "Ícone novo: o botão de amp de sempre, agora sobre um fundo grafite com o ponteiro âmbar.",
                  "New icon: the same amp knob, now on a graphite background with an amber pointer." },
            } },
            { "1.16", {
                { "As dicas (o texto que aparece ao parar o rato num botão) leem-se melhor: fundo opaco, letra maior e sem negrito, por baixo do rato.",
                  "Tooltips are easier to read: solid background, larger regular text, shown below the pointer." },
                { "E podem desligar-se: Options, Tooltips (ligadas de origem).",
                  "And you can turn them off: Options, Tooltips (on by default)." },
                { "Saída: um som alto de mais deixa de sair distorcido. O volume baixa sozinho quando passa do limite; os picos curtos ficam como eram.",
                  "Output: a sound that is too loud no longer comes out distorted. The level drops by itself past the limit; short peaks stay as they were." },
                { "Auto-wah no loop: lá continua a seguir a força da palhetada (ouve a guitarra antes do amp) e filtra o som já com o amp.",
                  "Auto-wah in the loop: there it still follows how hard you pick (it hears the guitar before the amp) and filters the sound after the amp." },
                { "No loop cabem agora seis pedais, como em frente: o «+» aparece nas duas filas.",
                  "The loop now takes six pedals, like the front row: the + shows on both rows." },
                { "Octaver: botão novo, 200 Hz Nudge, que sobe ou desce os 200 Hz como um equalizador de uma banda.",
                  "Octaver: a new knob, 200 Hz Nudge, raises or lowers 200 Hz like a one-band equalizer." },
                { "Arpeggiator: o acorde que ele está a ler aparece no pedal e no painel.",
                  "Arpeggiator: the chord it is reading shows on the pedal and in its panel." },
                { "Logótipo novo.",
                  "New logo." },
                { "Modelos NAM com menos atraso: meio milissegundo a menos a 48 kHz e um milissegundo a 44,1 kHz, com o mesmo som.",
                  "NAM models with less delay: half a millisecond less at 48 kHz and one millisecond at 44.1 kHz, with the same sound." },
            } },
            { "1.15", {
                { "Beta testers: em Options › Beta tester cola-se o código da inscrição em tonedraw.com/beta. Os primeiros 100 ficam com o Tonedraw de graça para sempre.",
                  "Beta testers: in Options › Beta tester, paste the code from your sign-up at tonedraw.com/beta. The first 100 keep Tonedraw free, forever." },
                { "Com o código ligado, o programa conta os minutos em que está aberto e em que se toca, e mais nada. Sem código não envia nada.",
                  "With the code linked, the program counts the minutes it is open and the minutes you play, and nothing else. Without a code it sends nothing." },
                { "Na mesma janela manda-se feedback sem sair do programa.",
                  "The same window sends feedback without leaving the program." },
                { "Backing tracks: muda o tom de cada música, até seis meios-tons acima ou abaixo, à mesma velocidade. Fica guardado com a faixa.",
                  "Backing tracks: change the key of each song, up to six semitones up or down, at the same speed. It is saved with the track." },
                { "Corrigido: em inglês, o botão de pausa das backing tracks dizia «Rest».",
                  "Fixed: in English, the pause button of the backing tracks said \"Rest\"." },
            } },
            { "1.14", {
                { "Separador BACKING TRACKS (F3): junta as tuas músicas (WAV, MP3, FLAC, OGG ou AIFF) e toca por cima delas.",
                  "BACKING TRACKS tab (F3): add your own songs (WAV, MP3, FLAC, OGG or AIFF) and play along with them." },
                { "Em cada faixa: A-B para repetir um bocado, e 75 % ou 50 % da velocidade sem mudar o tom. Tocar na onda salta para esse sítio.",
                  "On each track: A-B to loop a part, and 75 % or 50 % speed without changing the pitch. Tap the wave to jump there." },
                { "O misturador de baixo (Guitar e Track) manda nas tuas faixas tal como no YouTube, com os mesmos pedais MIDI.",
                  "The mixer at the bottom (Guitar and Track) controls your tracks just like YouTube, with the same MIDI pedals." },
                { "Cores novas: mais contraste, letras mais claras e cada pedal ligado com a cor da sua família.",
                  "New colours: more contrast, brighter text and each pedal that is on shows its family colour." },
            } },
            { "1.13", {
                { "Parametric EQ com uma segunda banda de médios: Mid 2 freq, Mid 2 e Mid 2 Q.",
                  "Parametric EQ gains a second mid band: Mid 2 freq, Mid 2 and Mid 2 Q." },
                { "Slicer: o ataque das notas deixou de sair mais forte do que o som sem o pedal.",
                  "Slicer: note attacks no longer come out louder than the sound without the pedal." },
                { "Tremolo Photocell: os picos ficam ao nível do tremolo normal, mesmo com a Depth no máximo.",
                  "Tremolo Photocell: peaks stay at the level of the normal tremolo, even with Depth at maximum." },
                { "As gavetas com muitos botões usam a largura toda na janela pequena, e a ajuda de cada pedal fala dos modos novos.",
                  "Drawers with many knobs use the full width in a small window, and each pedal's help covers the new modes." },
            } },
            { "1.12", {
                { "Delay com quatro tipos (Tape, Analog, Digital e Reverse), até 4 segundos, e a divisão de 1 compasso.",
                  "Delay now has four types (Tape, Analog, Digital and Reverse), up to 4 seconds, and a 1-bar note value." },
                { "Looper em estéreo, com 2 minutos, «Snap to bar» (fecha a volta ao compasso) e refazer a última camada.",
                  "Stereo Looper with 2 minutes, \"Snap to bar\" (closes the loop on the bar) and redo for the last layer." },
                { "Modos novos: Univibe Original (o circuito do pedal), Chorus Analog, Tremolo Tubes e Photocell.",
                  "New modes: Univibe Original (the pedal's circuit), Chorus Analog, Tremolo Tubes and Photocell." },
                { "Reverb com Cathedral e Gated, e dois modos ao mesmo tempo (2nd mode e Balance).",
                  "Reverb gains Cathedral and Gated, and two modes at once (2nd mode and Balance)." },
                { "Slicer: 12 padrões, botão Length, e cada palhetada recomeça o padrão, para o ataque das notas se ouvir sempre.",
                  "Slicer: 12 patterns, a Length knob, and every pick restarts the pattern so note attacks always come through." },
                { "Compressor com o botão Ratio, e o EQ com 10 bandas (botão «10 bands»).",
                  "Compressor gets a Ratio knob, and the EQ gets 10 bands (the \"10 bands\" button)." },
                { "No menu dos modelos do amp: «Only the best captures» esconde as capturas mais fracas.",
                  "In the amp's model menu: \"Only the best captures\" hides the weaker captures." },
                { "Saíram o separador Library e o pedal Pitch. Os teus patches soam como soavam (os que tinham o Pitch soam sem ele).",
                  "The Library tab and the Pitch pedal are gone. Your patches sound the way they did (those with Pitch play without it)." },
            } },
            { "1.11", {
                { "Ecrã novo para juntar um pedal: tocas no «+», vês o que cada um faz e escolhes se entra em frente do amp ou no loop.",
                  "New screen to add a pedal: tap the \"+\", see what each one does and choose whether it goes in front of the amp or in the loop." },
                { "O Chorus tem um modo novo, o Wide, com quatro vozes. O de antes ficou como Classic.",
                  "Chorus has a new Wide mode with four voices. The previous one stays as Classic." },
                { "O Phaser e o Univibe abrem em estéreo no loop, com o botão Width.",
                  "Phaser and Univibe now open up in stereo in the loop, with the Width knob." },
                { "Botão Color no Chorus, no Phaser e no Univibe: dá-lhes a saturação e o movimento dos pedais antigos. Os teus patches soam como soavam.",
                  "A Color knob on Chorus, Phaser and Univibe adds the saturation and movement of old pedals. Your patches sound the way they did." },
            } },
            { "1.10", {
                { "O TAP manda em todos os efeitos com tempo: Delay, Tremolo, Chorus, Phaser, Univibe, Slicer, Auto-wah e Arpeggiator.",
                  "TAP now drives every time-based effect: Delay, Tremolo, Chorus, Phaser, Univibe, Slicer, Auto-wah and Arpeggiator." },
                { "«Free» passou a «From tap»: bates o tempo e o efeito fica com ele. Rodar o botão à mão continua a funcionar.",
                  "\"Free\" is now \"From tap\": tap the tempo and the effect takes it. Turning the knob by hand still works." },
                { "As mesmas divisões em todos os efeitos, de 1/16 a 4 compassos, com pontuadas e tercinas. No Delay vão até 1/2.",
                  "The same note values on every effect, from 1/16 to 4 bars, with dotted and triplets. On Delay they go up to 1/2." },
                { "O tempo do TAP mantém-se quando mudas de patch, e o botão TAP aprende um pedal MIDI (botão direito).",
                  "The TAP tempo stays when you switch patches, and the TAP button can learn a MIDI pedal (right-click)." },
            } },
            { "1.09", {
                { "Track do YouTube: o botão A–B repete um bocado (um toque no princípio, outro no fim, outro para tirar), e há 100, 75 e 50 % de velocidade, sem mudar o tom.",
                  "YouTube track: the A–B button repeats a section (tap at the start, tap at the end, tap again to clear it), and speed can be 100, 75 or 50%, in the same key." },
                { "Os medidores IN e OUT mostram a verde onde o som deve bater quando tocas forte.",
                  "The IN and OUT meters show in green where your loudest playing should peak." },
                { "O afinador tem setas: apontam para onde a corda tem de ir, e são mais quando falta muito.",
                  "The tuner has arrows: they point where the string has to go, and there are more of them when you are far off." },
            } },
            { "1.08", {
                { "Separador YOUTUBE (F2): toca por cima de uma backing track sem sair do programa. Em baixo tens o volume da guitarra e o da track.",
                  "YOUTUBE tab (F2): play over a backing track without leaving the program. The guitar and track volumes are at the bottom." },
                { "Pitch, e a oitava acima do Octaver, agora também com acordes, dos maiores aos menores.",
                  "Pitch, and the Octaver's octave up, now also work with chords, major and minor." },
                { "Compressor: já não suja as cordas graves nem baixa o som, e mostra quanto está a comprimir.",
                  "Compressor: it no longer muddies the low strings or drops the volume, and it shows how much it is compressing." },
                { "Shimmer: a oitava ouve-se a sério, e tem um botão só para ela.",
                  "Shimmer: the octave is now clearly heard, and has its own knob." },
                { "O Auto-wah abre igual com qualquer guitarra, o Synth apanha as notas mais depressa e o Slicer recomeça quando tocas.",
                  "Auto-wah opens the same with any guitar, Synth catches notes faster and Slicer restarts when you play." },
                { "O Phaser e o Univibe podem seguir o andamento (Sincronia), e o Tremolo já não baixa o som.",
                  "Phaser and Univibe can follow the tempo (Sync), and Tremolo no longer drops the volume." },
                { "Se mexeres num patch, o quadrado dele mostra «Gravar»: um toque grava por cima, com «Desfazer».",
                  "If you change a patch, its button shows \"Save\": one tap saves over it, with \"Undo\"." },
                { "Há mais botões à vista no Reverb, no Tremolo, no Boost e no Arpeggiator.",
                  "More knobs are in view on Reverb, Tremolo, Boost and Arpeggiator." },
            } },
            { "1.07", {
                { "Volume dos patches: nas Opções, mede os teus patches e deixa-os ao mesmo volume com um toque. Tira o visto a um solo que queiras mais alto.",
                  "Patch volumes: in Options, measure your patches and set them to the same volume with one tap. Untick a solo you want louder." },
                { "A lista das IR está mais simples: botões por formato, favoritas e últimas usadas.",
                  "The IR list is simpler: buttons by cabinet size, favorites and recently used." },
                { "Ao chamar um patch, o Live mode mostra o nome dele.",
                  "When you call a patch, Live mode shows its name." },
            } },
            { "1.06", {
                { "Pedal novo: o NAM Pedal, para tocar com modelos NAM de pedais. Escolhe o modelo na caixa ou com ‹ ›. Pode tocar ao mesmo tempo que o Overdrive.",
                  "New pedal: NAM Pedal, to play NAM models of pedals. Pick the model in the box or with ‹ ›. It can play together with the Overdrive." },
                { "Os patches que usavam a captura do Overdrive abrem com o NAM Pedal e o mesmo modelo.",
                  "Patches that used the Overdrive capture open with the NAM Pedal and the same model." },
                { "O Overdrive está mais arrumado: o Modo e os Díodos são menus.",
                  "The Overdrive is tidier: Mode and Diodes are now menus." },
                { "O modo escuro está mais claro, e os medidores dos lados são mais largos.",
                  "Dark mode is lighter, and the side meters are wider." },
            } },
            { "1.05", {
                { "Trocar de patch é imediato: os amps e as colunas dos teus patches ficam prontos, e tudo muda ao mesmo tempo.",
                  "Switching patches is instant: the amps and cabs in your patches are kept ready, and everything changes at once." },
                { "O Output passou a ser o volume geral, separado do Master de cada amp. Os patches não lhe mexem.",
                  "Output is now the overall volume, separate from each amp's Master. Patches leave it alone." },
                { "Se a placa de som ou o controlador MIDI se desligarem, o programa avisa e volta a ligá-los sozinho. O teu som guarda-se enquanto tocas.",
                  "If the audio interface or a MIDI controller drops out, the program tells you and reconnects by itself. Your sound is saved while you play." },
                { "Quando o amp já traz coluna, a do programa fica desligada. Podes ligá-la na mesma.",
                  "When the amp model already includes a cab, the program's cab stays off. You can still turn it on." },
                { "Os pedais veem-se melhor, ligados e desligados, e os menus estão mais fáceis de ler.",
                  "Pedals are easier to see, both on and off, and the menus are easier to read." },
                { "A lista dos amps está mais limpa, com os Favoritos e os Últimos usados ao lado dos filtros. A captura do Overdrive escolhe-se na mesma lista.",
                  "The amp list is cleaner, with Favorites and Recently used next to the filters. The Overdrive capture is chosen from the same list." },
            } },
            { "1.04", {
                { "A coluna passou para cima, ao lado do amp, com um desenho maior e as setas para trocar de IR. Toca nela para abrir as opções em baixo.",
                  "The cab moved up, next to the amp, with a bigger drawing and arrows to change the IR. Tap it to open its options below." },
                { "Os pedais são mais largos: as duas filas ocupam a janela toda.",
                  "Pedals are wider: both rows now use the full width of the window." },
                { "Os modelos NAM gastam bem menos CPU, com o mesmo som. Num PC mais fraco, o programa volta a experimentar a melhor qualidade.",
                  "NAM models use much less CPU, with the same sound. On a slower PC, the program tries the best quality again." },
            } },
            { "1.03", {
                { "Os amps e as colunas soam com volumes mais iguais: trocar de um para outro dá saltos bem menores. Os teus patches podem mudar um pouco de volume.",
                  "Amps and cabs play at more even volumes, so switching between them jumps much less. Your patches may change slightly in volume." },
                { "Trocar de sons e mexer nos pedais a tocar já não faz estalos: a coluna, a captura do Overdrive, o Chorus, o Octaver, o EQ e outros.",
                  "No more clicks when you switch sounds or turn knobs while playing: the cab, the Overdrive capture, Chorus, Octaver, EQ and others." },
                { "Ligar o Phaser já não baixa o volume.",
                  "Turning on the Phaser no longer drops the volume." },
                { "Num PC mais fraco, o programa lembra-se da qualidade que ele aguenta, em vez de o som falhar uns segundos em cada arranque.",
                  "On a slower PC, the program remembers the quality it can handle, instead of dropping out for a few seconds on every start." },
            } },
            { "1.02", {
                { "Na primeira vez, o Clean, o Crunch e o Lead já abrem com um amp cada um.",
                  "On first run, Clean, Crunch and Lead each open with an amp already loaded." },
                { "Os modelos e as IR que vêm com o programa têm nomes mais simples. Também podes mudar o nome das IR: clique direito ou toque longo.",
                  "The models and IRs that come with the program have simpler names. You can rename IRs too: right-click or long-press." },
                { "Overdrive: no painel inteiro, o Modo e os Díodos são menus, e fica esbatido o que não muda o som nesse modo.",
                  "Overdrive: on the full panel, Mode and Diodes are menus, and whatever doesn't change the sound in that mode is dimmed." },
                { "Captura NAM no Overdrive mais leve: segue a escolha Full ou Lite dos amps, e no automático desce para Lite se o CPU não chegar.",
                  "Lighter NAM capture in the Overdrive: it follows the amps' Full or Lite choice, and on automatic it drops to Lite if the CPU can't keep up." },
            } },
            { "1.01", {
                { "Dois separadores no cabeçalho: RIG (o amp, os pedais, a coluna e os patches, com mais espaço) e BIBLIOTECA (patches, NAM e IR em página inteira, com filtros e colunas).",
                  "Two tabs in the header: RIG (the amp, pedals, cab and patches, with more room) and LIBRARY (patches, NAMs and IRs on a full page, with filters and columns)." },
                { "Medidores de entrada (IN) e de saída (OUT) ao alto, nas bordas da janela, com a escala em dB e o pico.",
                  "Input (IN) and output (OUT) meters standing on the window edges, with a dB scale and the peak." },
                { "Mudar o nome dos NAM: clique direito ou toque longo num modelo. O ficheiro não muda.",
                  "Rename NAMs: right-click or long-press a model. The file doesn't change." },
                { "Saiu o botão Combo (os patches fazem o mesmo).",
                  "The Combo button is gone (patches do the same)." },
            } },
            { "1.0", {
                { "Lista dos NAM com filtros por botão: Clean, Crunch, Lead e Pedais. Abre no filtro do canal que estás a escolher.",
                  "NAM list with filter buttons: Clean, Crunch, Lead and Pedals. It opens on the filter of the channel you're choosing." },
                { "Mais modelos e IR: os menus abrem o tone3000.com no browser; o que descarregares entra com Importar ou arrastando para a janela.",
                  "More models and IRs: the menus open tone3000.com in your browser; bring what you download in with Import or by dragging it onto the window." },
            } },
            { "0.99", {
                { "Modelos NAM incluídos: o instalador traz 81 capturas gratuitas (amps, pedais e colunas) do Tone3000, já na biblioteca na primeira vez que abre.",
                  "NAM models included: the installer brings 81 free captures (amps, pedals and cabs) from Tone3000, already in the library the first time it opens." },
                { "Saiu o Flanger.",
                  "The Flanger is gone." },
                { "O medidor «CPU» chama-se agora «DSP»: mostra a carga do áudio, não a do computador.",
                  "The «CPU» meter is now called «DSP»: it shows the audio load, not the computer's." },
            } },
            { "0.98", {
                { "Compressor: botão Filtro. O compressor deixa de ouvir os graves: as cordas graves e o palm mute já não baixam as outras notas.",
                  "Compressor: a Filter knob. The compressor stops listening to the lows: low strings and palm mutes no longer pull the other notes down." },
                { "Auto-wah: botão Controlo. Palhetada (como antes) ou LFO, em que o filtro vai e vem sozinho a tempo.",
                  "Auto-wah: a Control button. Picking (as before) or LFO, where the filter sways on its own in time." },
                { "Mais rápido: com tudo ligado, gasta cerca de metade do CPU.",
                  "Faster: with everything on, it uses about half the CPU." },
            } },
            { "0.97", {
                { "Tremolo: botão Modo. Normal (o de sempre), Panorâmico (o som anda entre a esquerda e a direita) e Harmónico (os graves e os agudos sobem e descem ao contrário um do outro).",
                  "Tremolo: a Mode button. Normal (as always), Panning (the sound moves between left and right) and Harmonic (the lows and highs go up and down opposite each other)." },
            } },
            { "0.96", {
                { "Pitch: uma 2.ª voz (harmonizador), com os seus semitons.",
                  "Pitch: a 2nd voice (harmonizer), with its own semitones." },
                { "Univibe: o varrimento segue uma lâmpada e uma LDR modeladas, como nos pedais a sério.",
                  "Univibe: the sweep follows a modelled lamp and LDR, like the real pedals." },
                { "Loop antes da coluna: um botão no amp põe os pedais do loop entre o amp e a coluna.",
                  "Loop before the cab: a button on the amp puts the loop pedals between the amp and the cab." },
                { "Phaser: botões Andares (4, 6, 8 ou 12) e Centro.",
                  "Phaser: Stages (4, 6, 8 or 12) and Center knobs." },
                { "Slicer: Forma (Corte, Decaimento, Crescendo) e Estéreo.",
                  "Slicer: Shape (Cut, Decay, Swell) and Stereo." },
                { "Sem presets de fábrica: ficam só os teus patches. Os de fábrica que alteraste continuam lá.",
                  "No factory presets: only your patches remain. Factory ones you changed are kept." },
            } },
            { "0.95", {
                { "Reverb: dois modos novos, Plate (denso e liso, o clássico dos estúdios) e Shimmer (a cauda sobe uma oitava), e um botão Largura para fechar a cauda para o meio.",
                  "Reverb: two new modes, Plate (dense and smooth, the studio classic) and Shimmer (the tail rises an octave), and a Width knob to close the tail towards the centre." },
                { "Boost: menos aliasing (distorção digital nos agudos) com o Nível a fundo, e um botão Graves novo.",
                  "Boost: less aliasing (digital distortion in the highs) with the Level turned right up, and a new Bass knob." },
            } },
            { "0.94", {
                { "Tone3000: novo botão «Procurar pedais no Tone3000», com o catálogo só de pedais; o que descarregares usa-se logo na captura do Overdrive («Usar no Overdrive»).",
                  "Tone3000: a new «Find pedals on Tone3000» button, with the catalogue of pedals only; whatever you download can be used straight away in the Overdrive capture («Use in the Overdrive»)." },
                { "Overdrive em modo Captura: os díodos, que aí não fazem nada, deixam de aparecer.",
                  "Overdrive in Capture mode: the diodes, which do nothing there, are no longer shown." },
            } },
            { "0.93", {
                { "Novidades: esta janela aparece na primeira vez que o programa arranca depois de cada atualização.",
                  "What's new: this window appears the first time the program starts after each update." },
                { "Live mode: os pedais desligados ficam todos em cinzento (a cor só quando estão ligados) e os nomes dos pedais estão maiores.",
                  "Live mode: switched-off pedals are all grey (colour only when on) and the pedal names are bigger." },
                { "Overdrive desenhado: os seletores Modo e Díodos têm as 16 e as 8 posições; tocar no nome abre a lista por grupos.",
                  "Drawn Overdrive: the Mode and Diodes selectors have all 16 and 8 positions; tapping the name opens the grouped list." },
            } },
            { "0.92", {
                { "Overdrive, modo Captura NAM: um modelo NAM de um pedal verdadeiro no lugar do circuito (CAPTURA ▾ na gaveta).",
                  "Overdrive, NAM capture mode: a NAM model of a real pedal instead of the circuit (CAPTURE ▾ in the drawer)." },
            } },
            { "0.91", {
                { "Overdrive com 15 modos, entre overdrives e distorções, e opções por bloco (díodos, tom, ganho, alimentação...).",
                  "Overdrive with 15 modes, overdrives and distortions, and per-block options (diodes, tone, gain, supply...)." },
            } },
            { "0.90", {
                { "Live mode novo: ecrã preto de alto contraste, pedais ligados em blocos cheios na cor da família.",
                  "New Live mode: high-contrast black screen, pedals that are on shown as full blocks in their family colour." },
            } },
        };
        return l;
    }

    // Compara "0.92" com "0.93.0": -1, 0 ou 1 (os números que faltam contam como 0).
    inline int compara (const juce::String& a, const juce::String& b)
    {
        auto pa = juce::StringArray::fromTokens (a.trim(), ".", "");
        auto pb = juce::StringArray::fromTokens (b.trim(), ".", "");
        for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
        {
            const int x = i < pa.size() ? pa[i].getIntValue() : 0;
            const int y = i < pb.size() ? pb[i].getIntValue() : 0;
            if (x != y)
                return x < y ? -1 : 1;
        }
        return 0;
    }

    // O texto das versões depois de «vista» até «atual» (inclusive), a mais recente primeiro.
    // Vazio se não houver nada a dizer.
    inline juce::String texto (const juce::String& vista, const juce::String& atual, bool ingles)
    {
        juce::String t;
        for (const auto& v : lista())
        {
            if (compara (v.versao, vista) <= 0 || compara (v.versao, atual) > 0)
                continue;
            if (t.isNotEmpty())
                t << "\n";
            t << (ingles ? "Version " : "Versão ") << v.versao << "\n";
            for (const auto& i : v.itens)
                t << juce::String::fromUTF8 ("• ") << juce::String::fromUTF8 (ingles ? i.en : i.pt) << "\n";
        }
        return t.trimEnd();
    }
}
