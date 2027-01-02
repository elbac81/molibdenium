#include "Lingua.h"
#include "PastaUtilizador.h"

#include <atomic>
#include <unordered_map>
#include <set>

namespace lingua
{
namespace
{
    // PT -> EN. O texto português é a chave, tal e qual está escrito no código (maiúsculas,
    // pontuação e os {moldes} incluídos). Para juntar um texto: mais uma linha aqui. Um texto
    // igual nas duas línguas também entra (senão conta como falta; ver faltas()).
    // Inglês de guitarrista: Gate, Delay, Reverb, Send/Return, IR e NAM não se traduzem.
    struct Par { const char* pt; const char* en; };
    const Par tabela[] = {
        // --- Mosaicos e os seus ids (o id de um mosaico é o nome dele em português) ---
        { "AMP", "AMP" }, { "COMPRESSOR", "COMPRESSOR" }, { "OCTAVER", "OCTAVER" }, { "FUZZ", "FUZZ" },
        { "BOOST", "BOOST" }, { "DELAY", "DELAY" }, { "REVERB", "REVERB" }, { "CHORUS", "CHORUS" },
        { "SYNTH", "SYNTH" }, { "ARPEGGIATOR", "ARPEGGIATOR" }, { "LOOPER", "LOOPER" }, { "GATE", "GATE" },
        { "PEDAL NAM", "NAM PEDAL" },
        { "OVERDRIVE", "OVERDRIVE" }, { "TREMOLO", "TREMOLO" }, { "PHASER", "PHASER" }, { "UNIVIBE", "UNIVIBE" }, { "PARAM EQ", "PARAM EQ" }, { "TAP", "TAP" },
        { "AUTO-WAH", "AUTO-WAH" }, { "PITCH", "PITCH" }, { "FLANGER", "FLANGER" }, { "SLICER", "SLICER" },
        { "OUTPUT", "OUTPUT" }, { "EQ", "EQ" }, { "CLEAN", "CLEAN" }, { "CRUNCH", "CRUNCH" }, { "LEAD", "LEAD" },
        { "SINTETIZADOR", "SYNTH" }, { "ARPEJO", "ARPEGGIATOR" }, { "AFINADOR", "TUNER" },
        { "+ PEDAL", "+ PEDAL" }, { "×", "×" }, { "‹", "‹" }, { "›", "›" },
        { "AJUSTAR ›", "ADJUST ›" },
        { "MIDI LEARN: MEXE NO CONTROLADOR", "MIDI LEARN: MOVE A CONTROL" },
        { "ESPAÇO", "SPACE" },

        // --- O amp ---
        { "DESL.", "OFF" },
        { "3 CANAIS · 3 MODELOS", "3 CHANNELS · 3 MODELS" },
        { "ENTRA NO MODELO", "BEFORE THE MODEL" }, { "ENTRA", "BEFORE" },
        { "DEPOIS DO MODELO: EQ E VOLUME", "AFTER THE MODEL: EQ AND VOLUME" }, { "DEPOIS DO MODELO", "AFTER THE MODEL" },
        { "CANAL", "CHANNEL" },
        { "SEM MODELO", "NO MODEL" },

        { "som direto", "dry sound" },
        { "só pedal: precisa de amp e cabine", "pedal only: needs amp and cabinet" },
        { "tem cabine? diz na lista", "has a cabinet? set it in the list" },
        { "modelo NAM do {canal}", "{canal} NAM model" },
        { "modelo NAM", "NAM model" },
        { "a guitarra passa direta: escolhe um modelo", "the guitar goes straight through: pick a model" },
        { "cabine desligada", "cabinet off" },
        { "sem modelo: não se aplica", "no model: not used" },
        { "o modelo já tem cabine", "model has a cabinet" },
        { "nenhuma", "none" },
        { "O {canal} precisa de cabine: liga-a", "{canal} needs a cabinet: turn it on" },
        { "O {canal} precisa de cabine: escolhe uma IR", "{canal} needs a cabinet: pick an IR" },
        { "PASTA", "FOLDER" }, { "ANT.", "PREV" }, { "SEG.", "NEXT" }, { "MARCAR", "STAR" }, { "FAV.", "FAV" }, { "A/B", "A/B" },
        { "PASTA ANTERIOR", "PREV FOLDER" }, { "ANTERIOR", "PREVIOUS" }, { "SEGUINTE", "NEXT" },
        { "PASTA SEGUINTE", "NEXT FOLDER" }, { "FAVORITO", "FAVORITE" }, { "FAV. SEGUINTE", "NEXT FAV" },
        { "A/B COM O ANTERIOR", "A/B WITH PREVIOUS" },

        // --- Ecrã novo (v0.36) ---
        { "10", "10" },
        { "5", "5" },
        { "7", "7" },
        { "AMBIENTE", "LOOK" },
        { "APAGAR", "DELETE" },
        { "ARPEG.", "ARPEG." },
        { "Afinador em ecrã inteiro", "Full-screen tuner" },
        { "BANDAS", "BANDS" },
        { "COLUNA", "CABINET" },
        { "Grafite", "Graphite" }, { "Grafite claro", "Light graphite" }, { "Palco", "Stage" }, { "ESQUEMA DE CORES", "COLOUR SCHEME" }, { "Carvão", "Charcoal" }, { "Azul-noite", "Midnight blue" }, { "Monocromo", "Monochrome" }, { "Alumínio", "Aluminium" },
        { "DE FÁBRICA", "FACTORY" },
        { "EM FRENTE", "IN FRONT" },
        { "Empurrar um amp com ganho", "Push a high-gain amp" }, { "Beira do corte", "Edge of breakup" }, { "Blues com palheta", "Pick-driven blues" }, { "Crunch tipo amp", "Amp-like crunch" }, { "Clássico de sempre", "Timeless classic" }, { "Subir sem mudar o timbre", "Boost without colour" }, { "Estúdio, aberto", "Open studio drive" }, { "Rock dos anos 70", "70s rock" }, { "Grunge", "Grunge" }, { "Quase fuzz", "Almost fuzz" }, { "Distorção clássica de pedal", "Classic pedal distortion" }, { "Amp numa caixa", "Amp in a box" }, { "Metal moderno", "Modern metal" }, { "Serra sueca", "Swedish chainsaw" }, { "Baixo com graves firmes", "Bass with firm lows" }, { "Dois andares para solos", "Two stages for leads" }, { "RECEITAS ▾", "RECIPES ▾" }, { "IGUALAR VOLUME", "MATCH VOLUME" }, { "A MEDIR: TOQUE", "MEASURING: PLAY" }, { "SEM SOM: TOQUE E REPITA", "NO SOUND: PLAY AND RETRY" }, { "VOLUME IGUALADO", "VOLUME MATCHED" }, { "RUÍDO", "NOISE" }, { "MODO FINO", "FINE MODE" }, { "10 BANDAS", "10 BANDS" }, { "COMBO", "COMBO" }, { "MAIS ›", "MORE ›" }, { "‹ VOLTAR", "‹ BACK" },

        { "FIM DA CADEIA", "END OF CHAIN" },
        { "GRAVAR O PATCH", "SAVE THE PATCH" },
        { "Gravar como novo", "Save as new" },
        { "Escolher IR", "Choose IR" }, { "Importar IR", "Import IR" }, 
        // v0.53: o painel da coluna (a proposta 6D) e o botão do rodapé.
        { "A mesma coluna nos três canais", "The same cabinet on all three channels" },
        { "Uma coluna para todos os canais", "One cabinet for all channels" }, { "Colunas separadas", "Separate cabinets" },
        { "‹ ANTERIOR", "‹ PREVIOUS" }, { "SEGUINTE ›", "NEXT ›" }, { "Copiar para o {canal}", "Copy to {canal}" },
        { "O que mudares aqui vale para os três canais.", "What you change here applies to all three channels." },
        { "Toca num canal para o escolher (não muda o que está a tocar).", "Tap a channel to pick it (it does not change what is playing)." },

        
        { "MAIS", "MORE" }, { "AJUDA", "HELP" }, { "Dicas ao parar o rato", "Tooltips" }, { "BOTÕES À VISTA", "KNOBS SHOWN" }, { "Parâmetros simples", "Simple parameters" }, { "Parâmetros completos", "Full parameters" }, { "COMPLETO", "FULL" }, { "Estabilizar volume", "Steady the volume" },
        { "MUDAR O NOME", "RENAME" },
        { "NO LOOP", "IN THE LOOP" },
        { "NOME (FICAM OS MODELOS, AS IR, OS PEDAIS E A ORDEM)", "NAME (KEEPS THE MODELS, THE IRS, THE PEDALS AND THE ORDER)" },
        { "PATCHES", "PATCHES" },
        { "Post", "Post" },
        { "Procurar…", "Search…" },
        { "SPEAKER OUT", "SPEAKER OUT" },
        { "Sem IR", "No IR" },
        { "Substituir «{nome}»", "Replace “{nome}”" },
        { "Tirar da cadeia", "Remove from chain" },
        { "No COMBO (liga-se enquanto carrega no COMBO)", "In the COMBO (on while COMBO is held)" },
        { "COMBO: enquanto carrega, liga os pedais do COMBO (para um solo). Os pedais escolhem-se com o botão direito em cada pedal; o botão direito aqui faz o MIDI learn.",
          "COMBO: while held, turns on the COMBO pedals (for a solo). Pick the pedals with a right-click on each pedal; right-click here for MIDI learn." },
        { "Todos os ajustes ›", "All settings ›" },
        { "cabine ligada", "cabinet on" },
        { "desligado", "off" },
        { "em frente", "in front" },
        { "ligado", "on" },
        { "no amp, antes do modelo", "in the amp, before the model" },
        { "no fim da cadeia", "at the end of the chain" },
        { "no loop", "in the loop" },
        { "sem preset", "no preset" },
        { "＋ Gravar", "＋ Save" },
        { "Patch anterior", "Previous patch" },
        { "Patch seguinte", "Next patch" },
        { "Gravar este som como patch (Ctrl+S)", "Save this sound as a patch (Ctrl+S)" },
        { "Mudar o nome", "Rename" },
        { "O nome novo do patch:", "The new name of the patch:" },
        { "Mudar", "Rename" },
        { "Apagar o patch", "Delete the patch" },
        { "Apagar «{nome}»? Não se pode desfazer.", "Delete “{nome}”? This cannot be undone." },
        { "Apagar", "Delete" },
        { "OS MEUS PATCHES", "MY PATCHES" },
        { "Placa de som…", "Audio device…" },
        { "Ligar a guitarra…", "Connect the guitar…" },
        { "Versão nova…", "New version…" },
        { "Guitarra", "Guitar" }, { "a do Tonedraw", "built-in" }, { "MEDIR COM", "MEASURE WITH" }, { "A guitarra do Tonedraw", "The built-in guitar" },
        { "A tua última gravação (faz uma em Gravar DI)", "Your last recording (make one with Record DI)" }, { "A tua última gravação", "Your last recording" },
        { "Escolher um ficheiro…", "Choose a file…" }, { "Escolher a gravação da guitarra", "Choose the guitar recording" },
        { "não deu para usar esta gravação (é preciso um ficheiro de som com 2 segundos ou mais, só com a guitarra)", "this recording could not be used (it takes a sound file of 2 seconds or more, with just the guitar)" },
        { "O filtro a mexer-se com a guitarra. Toca com força: se a marca não chega à zona clara, sobe a Sensibilidade; se fica sempre encostada ao fim, desce-a.",
          "The filter moving with your guitar. Dig in: if the mark does not reach the light zone, raise the Sensitivity; if it is always stuck at the end, lower it." },
        { "Fechado", "Closed" },
        { "Volume dos patches…", "Patch volumes…" }, { "Volume dos patches", "Patch volumes" },
        { "Igualar", "Match volume" }, { "Repor", "Undo" }, { "igual", "matched" }, { "sem som", "no sound" },
        { "A medir o volume de cada patch…", "Measuring the volume of each patch…" },
        { "Ainda não há patches gravados.", "No patches saved yet." },
        { "Os patches já têm o mesmo volume.", "The patches already have the same volume." },
        { "Feito. Estes patches têm agora o mesmo volume.", "Done. These patches now have the same volume." },
        { "Toca num patch para o deixar como está, por exemplo um solo mais alto.", "Tap a patch to leave it as it is, for example a louder solo." },
        { "Controladores MIDI…", "MIDI controllers…" }, { "REPOR DE ORIGEM", "RESET TO DEFAULTS" }, { "Repor de origem", "Reset to defaults" },
        { "Voltar aos CC e pads de origem? As ligações que fizeste saem.", "Go back to the default CCs and pads? Your own assignments will be removed." },
        { "＋ Aprender outro", "＋ Learn another" }, { "MODO", "MODE" },
        { "MÍNIMO", "MINIMUM" }, { "MÁXIMO", "MAXIMUM" }, { "Alterna", "Toggle" }, { "Enquanto carrega", "Momentary" },
        { "Só liga", "On only" }, { "Só desliga", "Off only" }, { "Seguinte", "Next" }, { "Anterior", "Previous" },
 { "CONTROLADORES MIDI", "MIDI CONTROLLERS" }, { "ESQUECER TUDO", "FORGET ALL" },
        { "ENTRADAS MIDI", "MIDI INPUTS" }, { "Esquecer todo o MIDI", "Forget all MIDI" }, { "Esquecer", "Forget" },
        { "Desligar todos os comandos dos controladores MIDI?", "Disconnect every MIDI controller assignment?" },
        { "À espera…", "Waiting…" }, { "Tocar para aprender", "Tap to learn" },
        { "Nenhum controlador MIDI ligado: liga-o por USB (ou escolhe-o em ENTRADAS MIDI).", "No MIDI controller connected: plug it in by USB (or pick it in MIDI INPUTS)." },
        { "Controladores ligados: {n}", "Controllers connected: {n}" }, { "Ainda não chegou nenhuma mensagem.", "No message received yet." },
        { "Última mensagem: {m}", "Last message: {m}" },
        { "Opções", "Options" },
        { "FILA CHEIA: TIRA UM PEDAL", "ROW FULL: REMOVE A PEDAL" },
        { "LARGA PARA TIRAR DA CADEIA", "DROP TO REMOVE FROM THE CHAIN" },
        { "livre", "empty" }, { "Gravar", "Save" }, { "Desfazer", "Undo" }, { "Gravar o patch", "Save the patch" }, { "O nome do patch:", "Patch name:" },
        { "Gravar por cima (o som de agora)", "Overwrite (with the current sound)" }, { "OS MEUS PATCHES", "MY PATCHES" },
        { "Frente", "Front" },
        { "Pedais e parâmetros em português", "Pedals and parameters in Portuguese" },

        // --- Afinador ---
        { "SAÍDA EM SILÊNCIO", "OUTPUT MUTED" }, { "CARREGA PARA SILENCIAR", "TAP TO MUTE" },
        { "TOCA UMA CORDA", "PLAY A STRING" }, { "AGULHA", "NEEDLE" }, { "ESTROBOSCÓPIO", "STROBE" },
        { "OPÇÕES", "OPTIONS" }, { "EM SILÊNCIO", "MUTED" }, { "SILENCIAR", "MUTE" }, { "FECHAR", "CLOSE" },
        { "{n}.ª CORDA", "STRING {n}" }, { "AFINADO", "IN TUNE" },
        { "STROBE", "STROBE" }, { "AFINAÇÃO", "TUNING" }, { "CALIBRAÇÃO", "CALIBRATION" },
        { "ALVO {nota} · {hz} HZ", "TARGET {nota} · {hz} HZ" }, { "TOCA PARA FECHAR", "TAP TO CLOSE" },
        { "Cromático", "Chromatic" }, { "Padrão (Mi)", "Standard (E)" }, { "Drop D (Ré)", "Drop D" },
        { "Meio tom abaixo", "Half step down" }, { "Um tom abaixo (Ré)", "Whole step down (D)" }, { "Drop C (Dó)", "Drop C" },
        { "Drop C# (Dó#)", "Drop C#" }, { "DADGAD", "DADGAD" }, { "Open G (Sol)", "Open G" }, { "Open D (Ré)", "Open D" },
        { "Open E (Mi)", "Open E" }, { "7 cordas (Si)", "7-string (B)" }, { "Baixo de 4 cordas", "4-string bass" },
        { "Baixo de 5 cordas", "5-string bass" },

        // --- Cabeçalho, barra de baixo e estado ---
        { "LIVE MODE", "LIVE MODE" }, { "MODO EDITAR", "EDIT MODE" },
        { "ENTRADA", "INPUT" }, { "ENTRADA ALTA", "INPUT TOO HOT" },
        { "Carga do áudio: quanto do tempo de cada bloco de áudio se gasta a processar (o pior bloco do último meio segundo). "
          "Não é o CPU do Gestor de Tarefas, que é a média de todos os núcleos. A 100 % ouvem-se estalidos. Toca aqui para escolher a qualidade.",
          "Audio load: how much of each audio block's time is spent processing (the worst block of the last half second). "
          "It is not the Task Manager CPU, which averages all cores. At 100 % you hear clicks. Tap here to choose the quality." },
        { "FALHA", "DROPOUT" }, { "FALHAS", "DROPOUTS" },
        { "Presets", "Presets" },
        { "Gravar DI", "Record DI" }, { "Parar gravação", "Stop recording" },
        { "Live mode", "Live mode" }, { "Sair: duplo clique", "Exit: double-click" },
        { "Procurar atualização", "Check for updates" },
        // v1.15: os beta testers
        { "Beta tester…", "Beta tester…" }, { "BETA TESTER", "BETA TESTER" }, { "BETA TESTER N.º {n} DE {t}", "BETA TESTER NO. {n} OF {t}" },
        { "Ligar o código", "Link the code" }, { "Enviar feedback", "Send feedback" }, { "Desligar o código", "Unlink the code" },
        { "Abrir tonedraw.com/beta", "Open tonedraw.com/beta" }, { "A conferir o código…", "Checking the code…" }, { "A enviar…", "Sending…" },
        { "Esse código não existe. Copia-o da tua página em tonedraw.com/beta.", "That code doesn't exist. Copy it from your page at tonedraw.com/beta." },
        { "Não deu para chegar ao tonedraw.com. Vê a ligação à internet e tenta outra vez.", "Couldn't reach tonedraw.com. Check your internet connection and try again." },
        { "Enviado. Obrigado!", "Sent. Thank you!" }, { "Escreve um pouco mais: pelo menos uma frase.", "Write a little more: at least a sentence." },
        { "Muitas tentativas. Espera um pouco e tenta outra vez.", "Too many tries. Wait a while and try again." },
        { "Código desligado. O programa já não envia nada.", "Code unlinked. The program no longer sends anything." },
        { "Com o código ligado, o Tonedraw diz ao tonedraw.com em que dias foi usado e durante quantos minutos (aberto e com guitarra), a versão dele e a do Windows. Mais nada.",
          "With the code linked, Tonedraw tells tonedraw.com on which days it was used and for how many minutes (open and with guitar), its version and your Windows version. Nothing else." },
        { "O que funciona, o que não funciona, o que falta? Escreve aqui:", "What works, what doesn't, what is missing? Write it here:" },
        { "Os primeiros 100 beta testers ficam com o Tonedraw de graça para sempre. Pede um convite em tonedraw.com/beta e cola aqui o teu código.",
          "The first 100 beta testers keep Tonedraw free, forever. Ask for an invite at tonedraw.com/beta and paste your code here." },
        { "Sem código não envia nada.", "Without a code it sends nothing." }, { "A procurar…", "Checking…" }, { "Atualizar para a {v}", "Update to {v}" },
        { "Já tens a última versão", "You have the latest version" }, { "Sem resposta do site", "No answer from the site" },
        { "Procura uma versão nova em tonedraw.com e atualiza o programa", "Looks for a new version on tonedraw.com and updates the program" },
        { "Placa de som", "Sound card" }, { "Estilo", "Layout" },
        { "Editar", "Edit" }, { "Escondidos", "Hidden" }, { "Tema", "Theme" }, { "Repor os de origem", "Reset" },
        { "Concluído", "Done" },
        { "Escondidos ({n})", "Hidden ({n})" }, { "Tema: {nome}", "Theme: {nome}" }, { "Estilo: {nome}", "Layout: {nome}" },
        { "SEM PRESET", "NO PRESET" }, { "SEGUINTE:", "NEXT:" }, { "(FIM)", "(END)" }, { "*MODIFICADO*", "*MODIFIED*" },
        { "ARRASTA PARA MOVER · BORDAS: TAMANHO · ×: ESCONDER · ●: COR", "DRAG TO MOVE · EDGES: SIZE · ×: HIDE · ●: COLOR" },
        { "A GRAVAR DI", "RECORDING DI" }, { "GRAVADO:", "RECORDED:" }, { "Documentos", "Documents" },

        // --- As zonas do Palco ---
        { "PEDAIS EM FRENTE · GUITARRA → INPUT DO AMP", "FRONT PEDALS · GUITAR → AMP INPUT" },
        { "PEDAIS NO LOOP · SEND → RETURN DO AMP", "LOOP PEDALS · SEND → RETURN" },
        { "AMP E COLUNA", "AMP AND CABINET" }, { "PEDAIS EM FRENTE", "FRONT PEDALS" }, { "PEDAIS NO LOOP", "LOOP PEDALS" },
        { "SYNTH E LOOPER", "SYNTH AND LOOPER" }, { "TOOLS", "TOOLS" },
        { "GUITARRA", "GUITAR" }, { "DO SEND", "FROM SEND" },
        { "Sem pedais: a guitarra vai direta ao amp", "No pedals: the guitar goes straight to the amp" },
        { "Loop vazio: o amp vai direto à cabine", "Empty loop: the amp goes straight to the cabinet" },

        // --- O detalhe dos pedais ---
        { "à escuta", "listening" },
        { "vazio", "empty" }, { "a gravar", "recording" }, { "a tocar", "playing" }, { "a sobrepor", "overdubbing" },
        { "parado", "stopped" },

        // --- Painéis: títulos, botões e ações ---
        { "VOLTAR", "BACK" }, { "LIGADO", "ON" }, { "DESLIGADO", "OFF" }, { "Ligar / desligar", "On / off" },
        { "RUÍDO: GATE E FILTROS", "NOISE: GATE AND FILTERS" }, { "MIDI PARA FORA", "MIDI OUT" },
        { "EQ GRÁFICO", "GRAPHIC EQ" }, { "TEMPO", "TEMPO" },
        { "GRAVAR / TOCAR", "RECORD / PLAY" }, { "PARAR", "STOP" }, { "DESFAZER CAMADA", "UNDO LAYER" },
        { "APAGAR LOOP", "CLEAR LOOP" },
        { "A MEDIR… NÃO TOQUES (ABAFA AS CORDAS)", "MEASURING… DON'T PLAY (MUTE THE STRINGS)" },
        { "RUÍDO A {r} dB: LIMIAR A {l} dB · ZUMBIDO DE {z} Hz: FILTRO LIGADO · MEDIR DE NOVO",
          "NOISE AT {r} dB: THRESHOLD AT {l} dB · {z} Hz HUM: FILTER ON · MEASURE AGAIN" },
        { "RUÍDO A {r} dB: LIMIAR A {l} dB · SEM ZUMBIDO · MEDIR DE NOVO",
          "NOISE AT {r} dB: THRESHOLD AT {l} dB · NO HUM · MEASURE AGAIN" },
        { "MEDIR O RUÍDO (2 S SEM TOCAR, CORDAS ABAFADAS)", "MEASURE NOISE (2 S WITHOUT PLAYING, STRINGS MUTED)" },
        { "IMPORTAR MODELO NAM", "IMPORT NAM MODEL" }, { "SEM MODELO (SOM DIRETO)", "NO MODEL (DRY SOUND)" },
        { "IMPORTAR IR DE CABINE", "IMPORT CABINET IR" }, { "SEM IR", "NO IR" },
        { "SUBIR", "MOVE UP" }, { "DESCER", "MOVE DOWN" }, { "TIRAR", "REMOVE" }, { "TOCAR ESTE", "PLAY THIS" },
        { "PRESETS (UM CLIQUE JUNTA AO FIM)", "PRESETS (CLICK TO ADD AT THE END)" },

        // --- Painéis: os nomes dos parâmetros ---
        { "Drive", "Drive" }, { "Graves", "Bass" }, { "Médios", "Mid" }, { "Agudos", "Treble" }, { "Master", "Master" }, { "Output", "Output" },
        { "Entrada", "Input" }, { "Botões por canal", "Knobs per channel" }, { "Cabine ligada", "Cabinet on" }, { "Loop antes da coluna", "Loop before the cabinet" },

        { "Boost", "Boost" }, { "Gate", "Gate" }, 

        { "Sustain", "Sustain" }, { "Nível", "Level" }, { "Modo", "Mode" }, { "Oitava abaixo", "Octave down" },
        { "Oitava acima", "Octave up" }, { "Direto", "Dry" }, { "Tecla abaixo", "Down key" }, { "Tecla acima", "Up key" },
        { "Tom", "Tone" }, { "Velocidade", "Rate" }, { "Profundidade", "Depth" }, { "Ressonância", "Resonance" }, { "Andares", "Stages" }, { "Centro", "Center" }, { "Forma", "Shape" }, { "Estéreo", "Stereo" }, { "Corte", "Cut" },
        { "Onda", "Wave" }, { "Sincronia", "Sync" }, { "Controlo", "Control" }, { "Velocidade (livre)", "Rate (free)" }, { "Tempo (livre)", "Time (free)" }, { "Tempo", "Time" }, { "Alcance", "Range" }, { "Q", "Q" },
        { "Repetições", "Feedback" }, { "Mistura", "Mix" }, { "Difusão", "Diffusion" }, { "Tipo", "Type" }, { "Tamanho", "Size" },
        // (v1.23) Chorus, Tremolo e Reverb.
        { "Ensemble", "Ensemble" }, { "Canais", "Channels" }, { "Microfones", "Mics" }, { "Altifalante", "Speaker" }, { "Dobra", "Doubler" }, { "2.º MICROFONE", "2ND MIC" },
        { "Junta outra IR", "Add another IR" }, { "Escolhe primeiro a IR do canal", "Choose the channel's IR first" }, { "Tirar", "Remove" },
        { "Supersaw", "Supersaw" }, { "Desafinação", "Detune" }, { "24 dB", "24 dB" }, { "Meu padrão", "My pattern" },
        { "Sobe sem fim", "Endless up" }, { "Desce sem fim", "Endless down" }, { "Meio", "Half" }, { "Fraco", "Low" }, { "Mudo", "Mute" },
        { "AO CONTRÁRIO", "REVERSE" }, { "Ao contrário", "Reverse" }, { "MAIS ▾", "MORE ▾" }, { "Desgaste das camadas", "Layer decay" }, { "Desvanecer ao parar", "Fade on stop" },
        { "Tocar num passo: cheio, meio, fraco, mudo. Botão direito: mudo.", "Tap a step: full, half, low, mute. Right click: mute." },
        { "Refazer a camada", "Redo the layer" }, { "Ao sobrepor, as camadas antigas", "When overdubbing, older layers" }, { "Ao parar", "On stop" },
        { "Ficam como estão", "Stay as they are" }, { "Perdem {n} % por volta", "Lose {n}% per pass" }, { "Saem (só fica a nova)", "Go (only the new one stays)" },
        { "Pára logo", "Stop at once" }, { "Desvanece em {n} s", "Fade out over {n} s" }, { "Guardar o loop...", "Save the loop..." }, { "Abrir um loop...", "Open a loop..." },
        { "Guardar o loop", "Save the loop" }, { "Abrir um loop", "Open a loop" }, { "Não há loop para guardar", "There is no loop to save" },
        { "Não deu para escrever o ficheiro", "Could not write the file" }, { "Não deu para ler o ficheiro", "Could not read the file" },
        { "O loop tem de ter até 2 minutos", "The loop can be up to 2 minutes long" }, { "O ficheiro é curto demais para um loop", "The file is too short for a loop" },
        { "Passa-alto", "High-pass" }, { "Vogal", "Vowel" }, { "Simetria", "Symmetry" }, { "Dinâmica", "Dynamics" },
        // (v1.22) O delay e o booster de luxo.
        { "Ritmo", "Rate" }, { "2.ª cabeça", "2nd head" }, { "Nível da 2.ª", "2nd level" }, { "Hold (segurar)", "Hold" },
        { "Desligada", "Off" }, { "Colcheia pontuada (3/4)", "Dotted eighth (3/4)" }, { "Tercina (2/3)", "Triplet (2/3)" },
        { "Metade (1/2)", "Half (1/2)" }, { "Áurea (0,62)", "Golden (0.62)" }, { "Tight", "Tight" },
        { "Posição", "Position" }, { "Filtro", "Filter" }, { "Envelope", "Envelope" }, { "Ataque", "Attack" },
        { "Padrão", "Pattern" }, { "Divisão", "Division" }, { "Ataques", "Attacks" }, { "Tempo da DAW", "DAW tempo" },
        { "Tocar num passo: nota, acento, ratchet x2, ratchet x3, talvez, ligada, pausa. Botão direito: nota.", "Click a step: note, accent, ratchet x2, ratchet x3, maybe, tie, rest. Right click: note." },
        { "EM FRENTE", "FRONT" }, { "MODO FINO", "FINE MODE" }, { "NO LOOP", "LOOP" }, { "EM POST", "POST" },
        { "Swing", "Swing" }, { "Duração", "Length" }, { "Seguir", "Follow" }, { "Recomeça ao tocar", "Restart on pick" }, { "Oitavas", "Octaves" }, { "Passos", "Steps" }, { "Notas", "Notes" }, { "Som", "Sound" },
        { "Nível do loop", "Loop level" }, { "Meia velocidade", "Half speed" }, { "Acertar ao compasso", "Snap to bar" }, { "Metrónomo", "Metronome" },
        { "BPM", "BPM" }, { "Nível do metrónomo", "Metronome level" }, { "BPM do metrónomo", "Metronome BPM" },
        { "Limiar do gate", "Gate threshold" }, { "Fecho do gate", "Gate release" },
        { "Redução de chiado (com a nota a soar)", "Hiss reduction (while notes ring)" },
        { "Filtro de zumbido da corrente", "Mains hum filter" },
        { "Limiar automático (segue o ruído)", "Auto threshold (follows the noise)" },
        { "AUTO: A OUVIR O RUÍDO (1 S SEM TOCAR) · MEDIR O RUÍDO", "AUTO: LISTENING TO THE NOISE (1 S WITHOUT PLAYING) · MEASURE NOISE" },
        { "AUTO: RUÍDO {r} dB · ABRE A {l} dB · MEDIR DE NOVO", "AUTO: NOISE {r} dB · OPENS AT {l} dB · MEASURE AGAIN" },
        { "AUTO: RUÍDO {r} dB · ABRE A {l} dB · ZUMBIDO DE {z} Hz TIRADO · MEDIR DE NOVO", "AUTO: NOISE {r} dB · OPENS AT {l} dB · {z} Hz HUM REMOVED · MEASURE AGAIN" },
        { "Atenuação (range)", "Range" }, { "Razão", "Ratio" }, { "2.º modo", "2nd mode" }, { "Equilíbrio (1.º · 2.º)", "Balance (1st · 2nd)" }, { "Retenção (hold)", "Hold" },
        { "Relógio MIDI", "MIDI clock" },
        { "Program Change deste preset (0 = nenhum)", "Program Change for this preset (0 = none)" },
        { "Canal do Program Change", "Program Change channel" },
        { "Bandas", "Bands" }, { "Afinação", "Tuning" }, { "Lá", "Reference pitch" },
        { "Pedal de expressão", "Expression pedal" }, { "Destino do pedal", "Pedal target" },
        { "Pedal mínimo", "Pedal minimum" }, { "Pedal máximo", "Pedal maximum" }, { "Inverter pedal", "Invert pedal" },
        { "80 Hz", "80 Hz" }, { "240 Hz", "240 Hz" }, { "750 Hz", "750 Hz" }, { "2,2 kHz", "2.2 kHz" }, { "6,6 kHz", "6.6 kHz" },
        { "100 Hz", "100 Hz" }, { "160 Hz", "160 Hz" }, { "250 Hz", "250 Hz" }, { "400 Hz", "400 Hz" }, { "630 Hz", "630 Hz" },
        { "1 kHz", "1 kHz" }, { "1,6 kHz", "1.6 kHz" }, { "2,5 kHz", "2.5 kHz" }, { "4 kHz", "4 kHz" }, { "6,3 kHz", "6.3 kHz" },
        { "200 Hz", "200 Hz" }, { "800 Hz", "800 Hz" }, { "3,2 kHz", "3.2 kHz" }, { "6,4 kHz", "6.4 kHz" },

        // --- Painéis: as opções das listas (os nomes vêm do processador, em português) ---
        { "Sobe", "Up" }, { "Desce", "Down" }, { "Sobe e desce", "Up and down" },
        { "Como tocaste", "As played" }, { "Acorde arrumado", "Arranged chord" }, { "Aleatório", "Random" },
        { "Duas oitavas", "Two octaves" },
        { "Fora para dentro", "Outside in" }, { "Dentro para fora", "Inside out" }, { "Baixo e notas", "Bass & notes" },
        { "1 oitava", "1 octave" }, { "2 oitavas", "2 octaves" }, { "3 oitavas", "3 octaves" }, { "4 oitavas", "4 octaves" },
        { "1 passo", "1 step" }, { "2 passos", "2 steps" }, { "3 passos", "3 steps" }, { "4 passos", "4 steps" }, { "5 passos", "5 steps" }, { "6 passos", "6 steps" }, { "7 passos", "7 steps" }, { "8 passos", "8 steps" }, { "9 passos", "9 steps" }, { "10 passos", "10 steps" }, { "11 passos", "11 steps" }, { "12 passos", "12 steps" }, { "13 passos", "13 steps" }, { "14 passos", "14 steps" }, { "15 passos", "15 steps" }, { "16 passos", "16 steps" },
        { "Nota", "Note" }, { "Acento", "Accent" }, { "Ligada", "Tie" }, { "Pausa", "Rest" }, { "Ratchet x2", "Ratchet x2" }, { "Ratchet x3", "Ratchet x3" }, { "Talvez", "Maybe" },
        { "Chance", "Chance" }, { "Euclidiano", "Euclidean" }, { "Rodar", "Rotate" }, { "Humanizar", "Humanize" },
        { "Colcheias", "Eighth notes" }, { "Semicolcheias", "Sixteenth notes" }, { "Tercinas", "Triplets" },
        { "Semínimas", "Quarter notes" },
        { "2 ataques", "2 attacks" }, { "3 ataques", "3 attacks" }, { "4 ataques", "4 attacks" }, { "5 ataques", "5 attacks" },
        { "6 ataques", "6 attacks" }, { "7 ataques", "7 attacks" }, { "8 ataques", "8 attacks" }, { "Ao 1.º acorde", "First chord" },
        { "Desligado", "Off" }, { "Ligado", "On" }, { "Auto", "Auto" }, { "Volume", "Volume" }, { "Wah", "Wah" }, { "Parâmetro", "Parameter" },
        { "Mistura do sintetizador", "Synth mix" }, { "Filtro do sintetizador", "Synth filter" },
        { "Mistura do reverb", "Reverb mix" }, { "Mistura do delay", "Delay mix" },
        { "Repetições do delay", "Delay feedback" }, { "Drive do fuzz", "Fuzz drive" },
        { "Oitava do octaver", "Octaver octave" }, { "Nível do arpejo", "Arpeggiator level" },
        { "Velocidade do chorus", "Chorus rate" },
        { "Quadrada", "Square" }, { "Dente de serra", "Sawtooth" }, { "Pad", "Pad" }, { "Pluck", "Pluck" }, { "Sino", "Bell" }, { "Baixo", "Bass" }, { "Órgão", "Organ" },
        { "Loop", "Loop" }, { "Antes do amp", "Before the amp" }, { "Ao lado do amp", "Beside the amp" },
        { "Clássico", "Classic" }, { "Natural", "Natural" }, { "Acordes", "Chords" }, { "Acordes rápido", "Fast chords" },
        { "Moderno", "Modern" }, { "Duas abaixo", "Two down" }, { "Cor", "Color" },
        { "Segurar", "Hold" }, { "Trinco", "Latch" },
        { "Foco", "Focus" }, { "Foco (no Quente: brilho)", "Focus (Warm: brightness)" }, { "Voz", "Voice" }, { "Tom da oitava", "Octave tone" },
        { "Qualidade", "Quality" }, { "Normal", "Normal" }, { "Alta (2x)", "High (2x)" }, { "Máxima (4x)", "Maximum (4x)" },
        { "Normal (4x)", "Normal (4x)" }, { "Alta (8x)", "High (8x)" }, { "Máxima (16x)", "Maximum (16x)" }, { "Leve (portáteis)", "Light (laptops)" }, { "9 V", "9 V" }, { "18 V", "18 V" }, { "Alimentação", "Supply" }, { "Saturação", "Saturation" },
        { "Limpo", "Clean" }, { "Gordo", "Fat" }, { "Quente", "Warm" }, { "Clean", "Clean" }, { "Standout Mid", "Standout Mid" }, { "Standout Hi", "Standout Hi" }, { "Chubby", "Chubby" }, { "Cozy", "Cozy" }, { "Germanium Hi", "Germanium Hi" }, { "Tight", "Tight" }, { "Transparent", "Transparent" }, { "Tape Pre", "Tape Pre" }, { "Corte duro", "Hard clip" }, { "Duro", "Hard" },
        { "Silício", "Silicon" }, { "Germânio", "Germanium" }, { "LED", "LED" }, { "Assimétrico", "Asymmetric" },
        { "Sem díodos", "No diodes" }, { "Díodos em série", "Diodes in series" }, { "Onde corta", "Clipping" }, { "No laço", "In the loop" }, { "À massa", "To ground" },
        { "Os dois", "Both" }, { "Do modo", "Mode's own" }, { "Rápido", "Fast" }, { "Lento", "Slow" }, { "Amp. op.", "Op-amp" },
        { "Distorção", "Distortion" }, { "Captura NAM", "NAM capture" }, { "Procurar pedais no Tone3000", "Find pedals on Tone3000" }, { "Usar no Overdrive", "Use in the Overdrive" }, { "Novidades da versão {v}", "What's new in version {v}" }, { "Captura", "Capture" }, { "CAPTURA", "CAPTURE" }, { "Escolher um ficheiro .nam...", "Choose a .nam file..." }, { "Tirar a captura", "Remove the capture" }, { "Captura NAM de um pedal", "NAM capture of a pedal" }, { "MOSFET", "MOSFET" }, { "Schottky", "Schottky" }, { "Overdrive", "Overdrive" }, { "Paralelo", "Parallel" }, { "1 → 2", "1 → 2" }, { "2 → 1", "2 → 1" }, { "Dois andares", "Two stages" }, { "Modo 2", "Mode 2" }, { "Drive 2", "Drive 2" }, { "Solo", "Solo" }, { "Solo: ganho", "Solo: gain" },
        { "Rato", "Mouse" }, { "Setenta", "Seventy" }, { "Aberto", "Open" }, { "Discreto", "Discrete" }, { "Britânica", "British" }, { "Metal", "Metal" },
        { "1 + 1", "1 + 1" }, { "2 + 1", "2 + 1" }, { "2 + 2", "2 + 2" }, { "3 + 2", "3 + 2" }, { "Pilha fraca", "Weak battery" },
        { "Cheio", "Full" }, { "Inclinação", "Tilt" }, { "Cava", "Scoop" }, { "Grave + agudo", "Bass + treble" },
        { "-8 dB", "-8 dB" }, { "0 dB", "0 dB" }, { "+8 dB", "+8 dB" }, { "Graves antes do corte", "Lows before clipping" }, { "Tipo de tom", "Tone type" },
        { "Graves do tom", "Tone bass" }, { "Ganho", "Gain" }, { "Graves limpos", "Clean lows" },
        { "Díodos", "Diodes" }, { "Aperto", "Tight" }, { "Transparente", "Transparent" }, { "Apertado", "Tight" }, { "Brilho", "Brightness" },
        { "50 Hz", "50 Hz" }, { "60 Hz", "60 Hz" },
        { "Livre", "Free" }, { "Do TAP", "From tap" }, { "Largo", "Wide" }, { "1/4", "1/4" }, { "1/8 pont.", "1/8 dot" }, { "1/4 pont.", "1/4 dot" }, { "1/4 terc.", "1/4 trip" }, { "1/8", "1/8" },
        { "1/8 terc.", "1/8 trip" }, { "1/16", "1/16" }, { "Decaimento", "Decay" }, { "Panorâmico", "Panning" }, { "Válvulas", "Tubes" }, { "Fotocélula", "Photocell" }, { "Palhetada", "Picking" }, { "LFO 2 compassos", "LFO 2 bars" }, { "LFO 1 compasso", "LFO 1 bar" }, { "LFO 1/2", "LFO 1/2" }, { "LFO 1/4", "LFO 1/4" }, { "LFO 1/8", "LFO 1/8" }, { "LFO 1/16", "LFO 1/16" }, { "Harmónico", "Harmonic" }, { "Sem patches.", "No patches." }, { "Crescendo", "Swell" }, { "4", "4" }, { "6", "6" }, { "8", "8" }, { "12", "12" },
        { "Suave", "Smooth" }, { "Nenhum", "None" }, { "4:1", "4:1" }, { "8:1", "8:1" }, { "12:1", "12:1" }, { "20:1", "20:1" }, { "Analógico", "Analog" }, { "Digital", "Digital" }, { "Reverso", "Reverse" }, { "Circuito", "Circuit" }, { "Original", "Original" }, { "Triangular", "Triangle" },
        { "5 bandas", "5 bands" }, { "FRENTE", "FRONT" }, { "Frente do amp", "Front of amp" }, { "10 bandas", "10 bands" }, { "7 bandas", "7 bands" },
        { "Mono", "Mono" }, { "Ping-pong", "Ping-pong" },
        { "Sala", "Room" }, { "Plate", "Plate" }, { "Hall", "Hall" }, { "Mola", "Spring" }, { "Catedral", "Cathedral" }, { "Cortada", "Gated" }, { "Ambiente", "Ambient" }, { "Shimmer", "Shimmer" },

        // --- v0.25: Univibe, EQ paramétrico, reverb de mola, compressor ---
        { "Chorus", "Chorus" }, { "Vibrato", "Vibrato" }, { "Intensidade", "Intensity" },
        { "EQ PARAMÉTRICO", "PARAMETRIC EQ" }, { "plano", "flat" },
        { "Passa-alto (no mínimo: desligado)", "Low cut (off at minimum)" },
        { "Passa-baixo (no máximo: desligado)", "High cut (off at maximum)" },
        { "Graves: frequência", "Low freq" }, { "Médios: frequência", "Mid freq" },
        { "Médios: Q (largura)", "Mid Q" }, { "Médios 2: frequência", "Mid 2 freq" }, { "Médios 2", "Mid 2" }, { "Médios 2: Q (largura)", "Mid 2 Q" }, { "200 Hz Nudge", "200 Hz Nudge" }, { "acorde", "chord" }, { "Escolher uma captura…", "Choose a capture…" }, { "Sem captura (som direto)", "No capture (straight through)" },
        { "JUNTAR CAPTURAS", "ADD CAPTURES" }, { "Captura NAM de um aparelho de estúdio", "NAM capture of a piece of studio gear" }, { "à espera de um acorde", "waiting for a chord" }, { "Agudos: frequência", "High freq" },
        { "Libertação", "Release" }, { "Mistura (em paralelo)", "Mix (parallel)" }, { "Filtro (graves)", "Filter (lows)" },
        { "A comprimir", "Compressing" }, { "redução {n} dB", "reduction {n} dB" }, { "CURVA", "CURVE" },
        { "Tamanho (na Mola: decaimento)", "Size (Spring: decay)" },

        // --- v0.27: reverb novo (shimmer, hold) e as vozes do delay ---
        { "Pré-atraso extra", "Extra pre-delay" }, { "Amortecimento", "Damping" }, { "Shimmer", "Shimmer" },
        { "Intervalo do shimmer", "Shimmer interval" }, { "Oitava (+12)", "Octave (+12)" }, { "Quinta (+7)", "Fifth (+7)" },
        { "Hold (congelar a cauda)", "Hold (freeze the tail)" }, { "HOLD", "HOLD" },
        { "Fita", "Tape" }, { "Largura", "Width" },
        { "Corte de graves", "Low cut" }, { "Corte de agudos", "High cut" }, { "Ducking", "Ducking" }, { "Tensão (mola)", "Tension (spring)" },

        // --- v0.34: Flanger, Auto-wah, Pitch e Slicer ---
        { "Sentido", "Direction" }, { "Sensibilidade", "Sensitivity" }, { "Frequência", "Frequency" },
        { "Funk", "Funk" }, { "Ótico", "Optical" },
        { "-1", "-1" }, { "0", "0" }, { "+1", "+1" },   // (a oitava do Synth: uma lista)
        { "Vapor", "Vapor" }, { "Aurora", "Aurora" }, { "Veludo", "Velvet" }, { "Vidro", "Glass" }, { "Coro", "Choir" },
        { "Nebulosa", "Nebula" }, { "Marés", "Tides" }, { "Orquestra", "Orchestra" }, { "Câmara", "Chamber" }, { "Máquina de cordas", "String machine" },
        { "Arcos escuros", "Dark bows" }, { "Pizzicato", "Pizzicato" }, { "Harpa", "Harp" }, { "Piano elétrico", "Electric piano" }, { "Piano digital", "Digital piano" },
        { "Clavinete", "Clavinet" }, { "Órgão de jazz", "Jazz organ" }, { "Órgão de rock", "Rock organ" }, { "Órgão de igreja", "Church organ" }, { "Cravo", "Harpsichord" },
        { "Polissíntese", "Polysynth" }, { "Cristal", "Crystal" }, { "Sinos", "Bells" }, { "Vibrafone", "Vibraphone" }, { "Kalimba", "Kalimba" },
        { "Constelação", "Constellation" }, { "Lead clássico", "Classic lead" }, { "Lead de sync", "Sync lead" }, { "Theremin", "Theremin" }, { "Flauta", "Flute" },
        { "Lead ácido", "Acid lead" }, { "Metais dos 80", "80s brass" }, { "Secção de metais", "Brass section" }, { "Trompas", "Horns" }, { "Harmónio", "Harmonium" },
        { "Baixo analógico", "Analog bass" }, { "Baixo profundo", "Deep bass" }, { "Baixo ácido", "Acid bass" }, { "Baixo FM", "FM bass" }, { "Baixo rasgado", "Torn bass" },
        { "Baixo de dedos", "Finger bass" }, { "Pads", "Pads" }, { "Teclas", "Keys" }, { "Leads", "Leads" }, { "Metais", "Brass" },
        { "Baixos", "Basses" },
        { "Cordas", "Strings" }, { "Largada", "Release" }, { "Polifónico", "Polyphonic" }, { "Oitava", "Octave" },
        { "Volume estável", "Steady volume" }, { "Trance", "Trance" }, { "Máquina", "Machine" }, { "Balanço", "Swing" }, { "Maré", "Tide" }, { "Sombra", "Shadow" },
        { "Anos 70", "70s" }, { "Lento e largo", "Slow and wide" }, { "Avião", "Jet" }, { "Bolhas", "Bubbles" }, { "Escada sem fim", "Endless stairs" },
        { "Psicadélico", "Psychedelic" }, { "Nevoeiro", "Fog" }, { "Coração", "Heartbeat" }, { "Rotativo", "Rotary" }, { "Tremido", "Shaky" },
        { "Seda", "Silk" }, { "Limpo dos 80", "80s clean" }, { "Parede larga", "Wide wall" }, { "Quase nada", "Barely there" }, { "Doze cordas", "Twelve string" },
        { "Conjunto", "String ensemble" }, { "Debaixo de água", "Underwater" }, { "Amp antigo", "Old amp" }, { "Surf", "Surf" }, { "Deserto", "Desert" },
        { "Metralhadora", "Machine gun" }, { "Pingue-pongue", "Ping-pong" }, { "Respira", "Breathing" }, { "Quarto", "Room" }, { "Praia", "Beach" },
        { "Placa", "Plate" }, { "Céu", "Sky" }, { "Pedra", "Stone" }, { "Anos 80", "80s gate" }, { "Sons prontos", "Ready sounds" },
        { "Grave de sempre", "Classic low" }, { "Baixista", "Bass player" }, { "Violinos", "Violins" }, { "Toque", "Touch" }, { "Crescer", "Bloom" },
        { "Estrelas", "Stars" }, { "Estádio", "Stadium" }, { "Barroco", "Baroque" }, { "Dança", "Dance" }, { "Serenata", "Serenade" }, { "Ácido", "Acid" }, { "Clássicos", "Classics" },
        { "Cascata", "Cascade" }, { "Caixa de música", "Music box" }, { "Pulsar", "Pulse" }, { "Baixo vivo", "Live bass" }, { "Nuvem", "Cloud" }, { "Consola", "Console" },
        { "Dedilhado", "Pluck" }, { "Muralha", "Wall" }, { "Sustentação", "Sustain" }, { "Queda", "Decay" }, { "Sub", "Sub" },
        { "Corpo", "Body" }, { "Presença", "Presence" }, { "Macio", "Soft" }, { "EXATO", "EXACT" }, { "Sons", "Sounds" },
        { "Plano", "Flat" }, { "Sem lama", "No mud" }, { "Sem aspereza", "Smooth" }, { "Cavado", "Scooped" }, { "Telefone", "Telephone" },
        { "Médios: dinâmica", "Mid dyn" }, { "Médios 2: dinâmica", "Mid 2 dyn" }, { "Cortes de 24 dB", "24 dB cuts" },
        { "ACHAR ASPEREZA", "FIND HARSHNESS" }, { "Toca durante uns segundos…", "Play for a few seconds…" }, { "Corte posto a {n} Hz", "Cut set at {n} Hz" },
        { "Nada a tirar: os agudos estão lisos", "Nothing to cut: the highs are smooth" },
        { "Arrasta um ponto: para os lados muda a frequência, para cima e para baixo o ganho. A roda do rato muda a largura dos médios. Dois toques repõem o ponto. Por trás, o som que entra no EQ e o que sai.",
          "Drag a point: sideways for frequency, up and down for gain. The mouse wheel sets the width of the mids. Double-click resets the point. Behind it, the sound going into the EQ and the one coming out." }, { "FET", "FET" }, { "Quá-quá", "Quack" }, { "Ao contrário", "Reverse" }, { "Fala", "Talk" }, { "Vaivém", "Rocking" },
        { "Passa-banda", "Band-pass" }, { "Passa-baixo", "Low-pass" }, { "PB", "LP" },
        { "Semitons", "Semitones" }, { "Afinação fina (cents)", "Fine tune (cents)" }, { "2.ª voz", "2nd voice" }, { "Semitons (2.ª voz)", "Semitones (2nd voice)" },
        { "Sincronia (lento: jato)", "Sync (slow: jet)" }, { "Realimentação", "Feedback" }, { "Atraso", "Delay" },
        { "1/2", "1/2" }, { "1 compasso", "1 bar" }, { "2 compassos", "2 bars" }, { "4 compassos", "4 bars" },
        { "1/16 terc.", "1/16 trip" }, { "Suavidade", "Smoothing" },
        { "Alternado", "Alternate" }, { "Pares", "Pairs" }, { "Tresillo", "Tresillo" }, { "Contratempo", "Offbeat" }, { "Pares fora", "Off pairs" }, { "Corrida", "Run" }, { "Quebrado", "Broken" }, { "Galope", "Gallop" }, { "Clave", "Clave" }, { "Sincopado", "Syncopated" },
        { "Três e pausa", "Three and rest" }, { "Pulsos", "Pulses" },

        // --- A lista dos modelos NAM (ecrã inteiro) ---
        { "MAIS OPÇÕES", "MORE OPTIONS" },
        { "MODELOS NAM DO {canal}", "{canal} NAM MODELS" },
        { "AMP DO {canal}", "{canal} AMP" },
        { "Sem modelo. Escolhe um pedal da lista", "No model. Choose a pedal from the list" }, { "Modelo NAM de um pedal", "NAM model of a pedal" },
        { "PEDAL · MODELO NAM", "PEDAL · NAM MODEL" }, { "Sem modelo", "No model" }, { "Toca para escolher um pedal", "Tap to choose a pedal" },
        { "Toca para trocar", "Tap to change" }, { "Misturar", "Blend" }, { "Ruído", "Noise" },
        { "CATEGORIA", "CATEGORY" },
        { "JUNTAR MODELOS", "ADD MODELS" }, { "NOS TRÊS CANAIS", "ALL THREE CHANNELS" },
        { "Calibrar a entrada", "Input calibration" }, { "Qualidade dos modelos", "Model quality" }, { "Modelos A2", "A2 models" }, { "desligada", "off" },

        { "A tocar: o modelo NAM «{m}»", "Playing: the NAM model “{m}”" },

        { "Procurar: nome, marca, pasta (ex.: crunch, lead)", "Search: name, brand, folder (e.g. crunch, lead)" },
        { "Todos", "All" }, { "★ Favoritos", "★ Favorites" }, { "Últimos usados", "Recently used" },
        { "Limpo", "Clean" }, { "Crunch", "Crunch" }, { "Distorcido", "Distorted" }, { "Automático", "Automatic" },
        { "Pastas", "Folders" }, { "Automático ({categoria})", "Automatic ({categoria})" },
        { "Não deu para guardar a categoria em {pasta}", "Couldn't save the category in {pasta}" },
        { "botão direito ou toque longo: categoria", "right-click or long press: category" },

        // --- Ligar a guitarra (a lista da primeira vez, v0.29) ---
        { "Ligar a guitarra", "Connect guitar" }, { "LIGAR A GUITARRA", "CONNECT YOUR GUITAR" },
        { "{n} de {total} feitos", "{n} of {total} done" },
        { "Seis passos para começares a tocar. Cada um fica com um visto quando estiver feito.",
          "Six steps to start playing. Each one gets a tick when it's done." },
        { "Sete passos para começares a tocar. Cada um fica com um visto quando estiver feito.",
          "Seven steps to start playing. Each one gets a tick when it's done." },
        { "Silêncio: mede o ruído", "Silence: measure the noise" }, { "Medir o ruído", "Measure noise" },
        { "A medir... não toques e abafa as cordas.", "Measuring... don't play and mute the strings." },
        { "Medido: {db} dB. O gate e o filtro de zumbido ficaram acertados ao ruído da tua placa.",
          "Measured: {db} dB. The gate and the hum filter are now set to your interface's noise." },
        { "Abafa as cordas com a mão, não toques e carrega em «Medir o ruído» (2 segundos). O gate e o filtro de zumbido acertam-se sozinhos.",
          "Mute the strings with your hand, don't play and press «Measure noise» (2 seconds). The gate and the hum filter set themselves." },
        { "Liga a placa de som", "Connect your audio interface" }, { "Escolhe a placa", "Pick the interface" },
        { "Toca e vê o medidor de entrada", "Play and watch the input meter" }, { "Ouves-te?", "Can you hear yourself?" },
        { "Latência", "Latency" }, { "Escolhe um som", "Pick a sound" },
        { "Ver as placas", "Show interfaces" }, { "Definições de áudio", "Audio settings" },
        { "Tocar som de teste", "Play test sound" }, { "Ouço bem", "I hear it" },
        { "Abrir o tone3000.com", "Open tone3000.com" }, { "Lista dos modelos", "Model list" },
        { "Feito", "Done" }, { "Não mostrar outra vez", "Don't show again" },
        { "Placa ligada: {nome}.", "Interface connected: {nome}." },
        { "Liga a placa de som (a interface de áudio) ao PC e a guitarra à entrada da placa.",
          "Connect the audio interface to the PC, and the guitar to the interface's input." },
        { "Nas definições de áudio, escolhe a tua placa para a entrada e para a saída.",
          "In the audio settings, pick your interface for input and output." },
        { "No Windows, escolhe o tipo ASIO: tem menos atraso.", "On Windows, pick the ASIO type: it has less delay." },
        { "Escolhida: {tipo}, {nome}.", "Selected: {tipo}, {nome}." },
        { "A cortar: baixa o ganho na placa (o botão da entrada da guitarra).",
          "Clipping: turn the gain down on the interface (the guitar input knob)." },
        { "Muito baixo: sobe o ganho na placa (o botão da entrada da guitarra).",
          "Too low: turn the gain up on the interface (the guitar input knob)." },
        { "Bom nível. Assim está bem.", "Good level. That's right." },
        { "Bom nível. Toca outra vez quando quiseres confirmar.", "Good level. Play again whenever you want to check." },
        { "Toca umas notas. Ainda não chega som: confirma o cabo e a entrada escolhida.",
          "Play a few notes. No sound is coming in yet: check the cable and the selected input." },
        { "Escolhe as saídas onde tens os auscultadores ou as colunas, toca o som de teste e sobe o volume com cuidado.",
          "Pick the outputs where your headphones or speakers are, play the test sound and turn the volume up carefully." },
        { "O atraso entre tocar e ouvir aparece aqui quando houver placa.", "The delay between playing and hearing shows here once there's an interface." },
        { "{ms} ms entre tocar e ouvir: não se nota.", "{ms} ms between playing and hearing: you won't notice it." },
        { "{ms} ms: alta. Escolhe um buffer mais pequeno (128 ou 64 amostras); se ouvires estalos, sobe-o um pouco.",
          "{ms} ms: high. Pick a smaller buffer (128 or 64 samples); if you hear crackles, raise it a little." },
        { "Escolhe um modelo de amp na lista (ou um preset em Presets).", "Pick an amp model from the list (or a preset in Presets)." },
        { "Os modelos de amp são gratuitos e descarregam-se do tone3000.com. Para os trazer, arrasta o ficheiro .nam para cima do amp, ou usa MAIS OPÇÕES › Importar modelos NAM na lista dos modelos.",
          "Amp models are free to download from tone3000.com. To bring them in, drag the .nam file onto the amp, or use MORE OPTIONS › Import NAM models in the model list." },
        { "As colunas (IR, .wav) trazem-se da mesma maneira.", "Cabinets (IRs, .wav) come in the same way." },
        { "POST", "POST" },
        { "{n} de {total} modelos", "{n} of {total} models" },
        { "toque: ouvir  ·  duplo toque ou Enter: ficar  ·  ↑ ↓ andar  ·  ☆ favorito",
          "tap: listen  ·  double tap or Enter: keep  ·  ↑ ↓ move  ·  ☆ favorite" },
        { "Ainda não há modelos: em MAIS OPÇÕES, importa ficheiros .nam ou descarrega modelos gratuitos",
          "No models yet: in MORE OPTIONS, import .nam files or download free models" },

        // --- O menu do amp (modelos NAM) ---
        { "AMP DO {canal}", "{canal} AMP" },
        { "Sem modelo (som direto)", "No model (dry sound)" },
        { "FAVORITOS", "FAVORITES" }, { "ÚLTIMOS USADOS", "RECENTLY USED" },
        { "Procurar um modelo...", "Search for a model..." },
        { "Tirar dos favoritos: {nome}", "Remove from favorites: {nome}" },
        { "Juntar aos favoritos: {nome}", "Add to favorites: {nome}" },
        // (v1.14) O separador BACKING TRACKS.
        { "As tuas músicas, para tocares por cima: WAV, MP3, FLAC, OGG ou AIFF.", "Your own songs to play along with: WAV, MP3, FLAC, OGG or AIFF." },
        { "+ Juntar faixas", "+ Add tracks" }, { "Juntar faixas", "Add tracks" },
        { "Ainda não há faixas. Arrasta as tuas músicas para aqui, ou toca em «Juntar faixas».", "No tracks yet. Drag your songs here, or tap Add tracks." },
        { "Escolhe uma faixa à esquerda.", "Choose a track on the left." },
        { "Tocar", "Play" }, { "Pausar", "Pause" }, { "Tirar da lista", "Remove from list" },
        { "Toca na onda para saltar. A-B: um toque no princípio do bocado e outro no fim; fica a repetir. Tom: meio-tom acima ou abaixo, à mesma velocidade.", "Tap the wave to jump. A-B: tap once at the start of the part and again at the end; it loops. Key: a semitone up or down, at the same speed." },
        { "Não deu para ler este ficheiro de som.", "This audio file could not be read." },
        { "Esta faixa é comprida de mais (o máximo são 15 minutos).", "This track is too long (15 minutes at most)." },
        { "Não deu para copiar {nome}.", "Could not copy {nome}." },
        { "Só as melhores capturas (ótimas e boas)", "Only the best captures (excellent and good)" },
        { "Escondidos: {n} (capturas mais fracas ou sem nota)", "Hidden: {n} (weaker captures or no rating)" },
        { "MODELOS NAM", "NAM MODELS" },
        { "AMP · MODELO NAM", "AMP · NAM MODEL" },   // v0.88: por cima do nome do modelo, na caixa do amp
        { "(noutra pasta)", "(in another folder)" },
        { "Ainda não há modelos: importa ficheiros .nam ou arrasta-os para a janela",
          "No models yet: import .nam files or drag them onto the window" },
        { "Importar modelos NAM...", "Import NAM models..." },
        { "Mais modelos gratuitos em tone3000.com...", "More free models at tone3000.com..." }, { "Pedais", "Pedals" }, { "PEDAIS", "PEDALS" }, { "Lead", "Lead" },
        { "Descarregar o WebView2 da Microsoft", "Download Microsoft's WebView2" },
        { "Falta o WebView2 da Microsoft, que o Tonedraw usa para mostrar o YouTube. Instala-o e volta a abrir o Tonedraw.",
          "Microsoft's WebView2, which Tonedraw uses to show YouTube, is missing. Install it and open Tonedraw again." },
        { "Biblioteca", "Library" }, { "BIBLIOTECA", "LIBRARY" }, { "Voltar ao nome original", "Back to the original name" },
        { "O nome novo do modelo (vazio volta ao original):", "The new name of the model (empty goes back to the original):" },
        { "Este modelo tem cabine?", "Does this model include a cabinet?" },
        { "Já tem cabine (a IR do canal não se aplica)", "It includes a cabinet (the channel IR is not used)" },
        { "Precisa de cabine", "It needs a cabinet" },
        { "O que o ficheiro diz: {isto}", "What the file says: {isto}" },
        { "já tem cabine", "includes a cabinet" }, { "precisa de cabine", "needs a cabinet" },
        { "não diz se tem cabine", "doesn't say if it has a cabinet" },
        { "O NÍVEL DA TUA PLACA DE SOM A 0 dBFS (VEM NA FICHA TÉCNICA)", "YOUR SOUND CARD'S LEVEL AT 0 dBFS (SEE ITS SPEC SHEET)" },
        { "Sem calibração: só o Drive", "No calibration: Drive only" },
        { "Este modelo não diz com que nível foi captado: não se calibra",
          "This model doesn't say what level it was captured at: no calibration" },
        { "Este modelo foi captado com a placa a {nivel} dBu: a entrada fica {db} dB",
          "This model was captured with the card at {nivel} dBu: the input is set to {db} dB" },
        { "Este modelo foi captado com a placa a {nivel} dBu", "This model was captured with the card at {nivel} dBu" },
        { "Calibrar a entrada (todos os canais): placa a {nivel} dBu", "Calibrate the input (all channels): card at {nivel} dBu" },
        { "Calibrar a entrada (todos os canais): desligada", "Calibrate the input (all channels): off" },
        { "Normal (1x): o mínimo de CPU", "Normal (1x): the least CPU" },
        { "Alta (2x): menos aliasing nas notas agudas", "High (2x): less aliasing on high notes" },
        { "Automática: 4x nos modelos de muito ganho, 2x nos outros, menos se o CPU não chegar (recomendada)",
          "Automatic: 4x on high-gain models, 2x on the others, less if the CPU can't keep up (recommended)" },
        { "Automática", "Automatic" },
        { "Este modelo não diz com que nível foi captado: usa o típico da biblioteca, {nivel} dBu",
          "This model doesn't say its capture level: it uses your library's typical one, {nivel} dBu" }, { "48 kHz é melhor", "48 kHz is better" },
        { "Automático: o Full, e o Lite se o CPU não chegar (recomendado)", "Automatic: Full, and Lite if the CPU can't keep up (recommended)" },
        { "Full: o som mais fiel", "Full: the most faithful sound" },
        { "Máxima (4x): o 4x do CPU", "Maximum (4x): 4x the CPU" },
        { "Qualidade dos modelos (todos os canais): {q}", "Model quality (all channels): {q}" },
        { "Lite: cerca de um terço do CPU, um pouco menos fiel", "Lite: about a third of the CPU, slightly less faithful" },
        { "Modelos A2 (todos os canais): {q}", "A2 models (all channels): {q}" },
        { "captura ótima", "excellent capture" }, { "captura boa", "good capture" }, { "captura razoável", "fair capture" },
        { "captura fraca", "weak capture" }, { "captura má", "poor capture" },
        { "entrada calibrada: {db} dB", "input calibrated: {db} dB" },
        { "Calibrar a entrada", "Calibrate the input" }, { "Calibrar", "Calibrate" },
        { "A tua placa a 0 dBFS", "Your sound card at 0 dBFS" },
        { "Este modelo diz com que nível foi captado: a placa de quem o fez dava 0 dBFS com {nivel} dBu.",
          "This model says what level it was captured at: its maker's sound card reached 0 dBFS at {nivel} dBu." },
        { "Diz o nível da tua placa de som (os dBu que dão 0 dBFS na entrada da guitarra; vem no manual) e cada modelo "
          "passa a receber a guitarra com a força com que o amp verdadeiro a recebia. O Drive continua a mexer por cima.",
          "Tell us your sound card's level (the dBu that reach 0 dBFS on the guitar input; it's in the manual) and every model "
          "gets the guitar as hot as the real amp did. The Drive still works on top." },
        { "Não sabes? Fica +12 dBu, o de muitas placas. Só se pergunta esta vez: muda-se no menu do modelo, em «Calibrar a entrada».",
          "Don't know? Keep +12 dBu, the level of many cards. You're only asked once: change it in the model menu, under \"Calibrate the input\"." },
        { "Alta", "High" }, { "Máxima", "Maximum" },
        { "Abrir a pasta dos modelos", "Open the models folder" },
        { "Não deu para guardar os favoritos em {pasta}", "Couldn't save the favorites in {pasta}" },
        { "Não deu para guardar se o modelo tem cabine em {pasta}", "Couldn't save the model's cabinet setting in {pasta}" },
        { "AMP DO {canal}: MODELOS COM \"{texto}\"", "{canal} AMP: MODELS WITH \"{texto}\"" },
        { "Nenhum modelo tem estas palavras", "No model has these words" },
        { "... e mais {n}: junta mais palavras", "... and {n} more: add more words" },
        { "Procurar outra vez...", "Search again..." },
        { "Procurar um modelo", "Search for a model" },
        { "Palavras do nome, da marca ou da pasta (por exemplo \"crunch\" ou \"clean brilhante\"):",
          "Words from the name, brand or folder (for example \"crunch\" or \"bright clean\"):" },
        { "Procurar", "Search" }, { "Cancelar", "Cancel" },
        { "A placa de som desligou-se", "The audio interface got disconnected" }, { "A placa de som voltou", "The audio interface is back" },
        { "{nome}: vê o cabo. O som volta sozinho quando ela voltar.", "{nome}: check the cable. The sound comes back by itself when it does." },
        { "Escolher outra", "Choose another" },

        // --- O menu da cabine (IR) ---
        { "O {canal} não tem modelo: a guitarra passa direta, sem IR", "{canal} has no model: the guitar goes straight through, no IR" },

        { "Cabine desligada (nos três canais)", "Cabinet off (all three channels)" },
        { "Sem IR no {canal}", "No IR on {canal}" },
        { "IR DO {canal}", "{canal} IR" },
        // A lista das IR em ecrã inteiro (v0.60).
        { "A coluna (as IR) dos três canais, à esquerda", "The cabinet (the IRs) of the three channels, on the left" },
        { "A tocar: a guitarra direta, sem amp. Escolhe um modelo NAM da lista", "Playing: the dry guitar, no amp. Choose a NAM model from the list" },
        { "O modelo do {canal} já traz a cabine: a IR está desligada. Escolher uma liga-a na mesma",
          "The {canal} model already includes the cabinet, so the IR is off. Choosing one turns it on anyway" },
        { "O {canal} está sem coluna. Escolhe uma IR da lista", "{canal} has no cabinet. Pick an IR from the list" },
        { "IR", "IR" },
        { "COLUNA DO {canal}", "{canal} CABINET" },

        { "Todas", "All" }, { "★ Favoritas", "★ Favorites" }, { "Últimas usadas", "Recently used" },
        { "Procurar: nome ou pasta (ex.: 4x12, 57)", "Search: name or folder (e.g. 4x12, 57)" },
        { "A cabine está desligada nos três canais: escolher uma coluna liga-a", "The cabinet is off on all three channels: picking one turns it on" },

        { "A tocar: a IR «{n}»", "Playing: the IR “{n}”" },

        { "Ainda não há IR: em MAIS OPÇÕES, importa ficheiros .wav ou descarrega IR gratuitas", "No IRs yet: in MORE OPTIONS, import .wav files or download free IRs" },
        { "{n} de {total} IR", "{n} of {total} IRs" },
        { "toque: ouvir  ·  duplo toque ou Enter: ficar  ·  ↑ ↓ andar  ·  ☆ favorita", "tap: listen  ·  double tap or Enter: keep  ·  ↑ ↓ move  ·  ☆ favorite" },
        { "Ainda não há IR: importa ficheiros .wav ou arrasta-os para a janela", "No IRs yet: import .wav files or drag them onto the window" },
        { "Importar IR de cabine...", "Import cabinet IRs..." },
        { "Abrir a pasta das IR", "Open the IR folder" },
        { "Fase mínima (tira o atraso do micro: ataque mais seco)", "Minimum phase (removes the mic delay: drier attack)" },

        // --- Importar ficheiros ---
        { "Importar modelos NAM (podes escolher vários)", "Import NAM models (you can pick several)" },
        { "Importar IR de cabine (podes escolher várias)", "Import cabinet IRs (you can pick several)" },
        { "não deu para ler a IR", "couldn't read the IR" },
        { "tem {n} ficheiros (mais de {max}); importa-os em grupos mais pequenos.",
          "has {n} files (more than {max}); import them in smaller groups." },
        { "Não deu para importar", "Couldn't import" }, { "Alguns ficheiros não entraram", "Some files weren't imported" },
        { "LARGA PARA IMPORTAR", "DROP TO IMPORT" },
        { "O ficheiro não existe.", "The file doesn't exist." }, { "Não deu para ler o ficheiro.", "Couldn't read the file." },
        { "Não é um modelo NAM (falta a arquitetura ou os pesos).", "It isn't a NAM model (the architecture or the weights are missing)." },
        { "Não deu para ler o áudio da IR.", "Couldn't read the IR audio." },
        { "Não parece uma IR de coluna: tem {s} s (uma IR tem menos de 2 s).",
          "It doesn't look like a cabinet IR: it's {s} s long (an IR is shorter than 2 s)." },
        { "Só se importam modelos NAM (.nam) e IR de cabine (.wav, .aif, .flac).",
          "Only NAM models (.nam) and cabinet IRs (.wav, .aif, .flac) can be imported." },
        { "Não deu para criar a pasta {pasta}", "Couldn't create the folder {pasta}" },
        { "Não deu para copiar para {pasta}", "Couldn't copy to {pasta}" },
        { "Não deu para criar os ficheiros em {pasta}", "Couldn't create the files in {pasta}" },
        { "Modelo inválido.", "Invalid model." }, { "Modelo inválido: {razao}", "Invalid model: {razao}" },
        { "o modelo NAM e a IR ficam no {canal} (o canal escolhido)", "the NAM model and the IR go to {canal} (the selected channel)" },

        // --- Presets, MIDI learn e gravação ---
        { "Guardar", "Save" }, { "Guardar «{nome}»", "Save \"{nome}\"" }, { "Guardar como…", "Save as…" },
        { "MIDI para fora…", "MIDI out…" },
        { "Guardar preset", "Save preset" }, { "Nome do preset:", "Preset name:" },
        { "Cancelar o MIDI learn", "Cancel MIDI learn" },
        { "MIDI learn: carrega num botão ou pad do controlador", "MIDI learn: press a button or pad on the controller" },
        { "MIDI learn: roda um botão ou mexe num fader do controlador", "MIDI learn: turn a knob or move a fader on the controller" },
        { "Esquecer o MIDI deste controlo", "Forget this control's MIDI" },
        { "Esquecer todo o MIDI aprendido", "Forget all learned MIDI" },
        { "Não deu para gravar", "Couldn't record" }, { "Nota {n}", "Note {n}" },
        { "MIDI learn: não há nenhum controlador MIDI ligado. Liga-o por USB (tocar aqui cancela).", "MIDI learn: no MIDI controller is connected. Plug it in by USB (tap here to cancel)." },
        { "MIDI learn de «{nome}»: mexe num botão, fader ou pad do controlador (tocar aqui cancela).", "MIDI learn for \"{nome}\": move a knob, fader or pad on your controller (tap here to cancel)." },
        { "Aprendido: {nome} com {midi}.", "Learned: {nome} with {midi}." },

        // --- Modo Editar: disposição, estilo, tema e cores ---
        { "Repor o Palco", "Reset the layout" },
        { "Voltar à disposição, às cores e ao tema de origem?", "Go back to the original layout, colors and theme?" },
        { "Larga aqui para uma fila nova em {zona}", "Drop here for a new row in {zona}" },
        { "Larga aqui um mosaico para uma fila nova na zona dele", "Drop a tile here for a new row in its zone" },
        { "JUNTAR EM FRENTE (ANTES DO AMP)", "ADD IN FRONT (BEFORE THE AMP)" },
        { "JUNTAR NO LOOP (DEPOIS DO AMP)", "ADD TO THE LOOP (AFTER THE AMP)" },
        // v0.34: pedais de uma fila para a outra
        { "MELHOR EM FRENTE", "BEST UP FRONT" },
        { "SOMA EM MONO", "SUMS TO MONO" },
        { "Juntar um pedal", "Add a pedal" },
        { "Juntar {pedal}", "Add {pedal}" },
        { "Abrir {pedal}", "Open {pedal}" },
        { "Já está na cadeia.", "Already on your board." },
        { "Funciona melhor em frente do amp.", "Works best in front of the amp." },
        { "O loop está cheio: para o pôr lá, tira primeiro um pedal do loop.", "The loop is full: to put it there, take a pedal out of the loop first." },
        { "A fila da frente está cheia: para o pôr lá, tira primeiro um pedal.", "The front row is full: to put it there, take a pedal out first." },
        { "Em frente fica em mono. No loop abre em estéreo.", "In front it stays mono. In the loop it opens up in stereo." },
        { "Em frente fica em mono. Para o ter em estéreo, tira um pedal do loop.", "In front it stays mono. For stereo, free a slot in the loop." },
        { "Dinâmica", "Dynamics" },
        { "Altura e synth", "Pitch & synth" },
        { "Filtros e EQ", "Filter & EQ" },
        { "Modulação", "Modulation" },
        { "Delay e reverb", "Delay & reverb" },
        { "ONDE", "PLACE" },
        { "Em frente", "In front" },
        { "No loop", "In the loop" },
        { "FICA MONO", "GOES MONO" },
        { "FILA CHEIA: TIRA UM PEDAL (×)", "ROW FULL: REMOVE A PEDAL (×)" },
        { "Os 4 lugares estão ocupados: tira um pedal (o ×) para pôr outro", "All 4 slots are taken: remove a pedal (the ×) to add another" },
        { "Já estão todos", "They're all here already" },
        { "Não há mosaicos escondidos", "There are no hidden tiles" },
        { "MOSTRAR (VAI PARA A ÚLTIMA FILA)", "SHOW (GOES TO THE LAST ROW)" }, { "Mostrar todos", "Show all" },
        { "ESTILO (VÊ-SE AO CONCLUIR)", "LAYOUT (SHOWN WHEN YOU'RE DONE)" }, { "ESTILO DO PALCO", "STAGE LAYOUT" },
        { "Clássico (amp ao lado)", "Classic (amp beside)" }, { "Cadeia numa linha", "Chain in a row" }, { "Pedaleira", "Pedalboard" },
        { "Escuro", "Dark" }, { "Claro", "Light" }, { "Alto contraste", "High contrast" },
        { "Escuro quente", "Warm dark" }, { "Bege", "Beige" }, { "Azul-noite", "Midnight blue" },
        { "Pedaleira a sério", "Real pedalboard" }, { "Estúdio claro", "Bright studio" }, { "Rack", "Rack" },
        { "Creme e madeira", "Cream and wood" }, { "Neon", "Neon" }, { "Verde militar", "Olive drab" },
        { "Azul surf", "Surf blue" }, { "Ardósia nórdica", "Nordic slate" }, { "Laranja anos 70", "70s orange" },
        { "TEMA", "THEME" }, { "TEMA (M: O SEGUINTE)", "THEME (M: NEXT)" },
        // v0.34: a poupança de CPU.
        { "CORES", "COLOURS" }, { "OLED", "OLED" },
        { "DEPOIS DO AMP", "AFTER THE AMP" }, { "Por canal", "Per channel" }, { "FUNDO", "BACKGROUND" }, { "Liso", "Plain" }, { "Madeira", "Wood" },
        { "BOTÕES ROTATIVOS", "KNOBS" }, { "Botão de aparelho", "Hardware knob" }, { "Anel com número", "Ring with number" },
        { "DESEMPENHO", "PERFORMANCE" }, { "QUALIDADE", "QUALITY" }, { "AGORA, EM MÉDIA: {p} %", "NOW, ON AVERAGE: {p} %" }, { "Qualidade: {q}", "Quality: {q}" }, { "Baixa", "Low" }, { "Média", "Medium" }, { "A minha", "Custom" }, { "Automática: ajusta-se a este PC (recomendada)", "Automatic: adapts to this PC (recommended)" },
        { "Baixa: o mínimo de CPU", "Low: the least CPU" }, { "Média: leve e com pouco aliasing", "Medium: light, with little aliasing" },
        { "Alta: o som mais fiel", "High: the most faithful sound" }, { "Máxima: a mais limpa nas notas agudas", "Maximum: the cleanest on high notes" },
        { "QUALIDADE: % DE UM NÚCLEO NOS MODELOS", "QUALITY: % OF ONE CORE FOR THE MODELS" }, { "A minha (escolhida no menu do amp)", "Custom (set in the amp's menu)" }, { "Poupança de CPU (portáteis)", "CPU saver (laptops)" },

        { "poupança", "saver" }, { "POUPANÇA", "SAVER" }, { "CPU alto", "High CPU" }, { "Ligar", "Turn on" },
        { "O processador está acima de 80 % há algum tempo e o som pode estalar. Baixar a qualidade? "
          "Muda-se quando quiseres, a tocar no medidor do DSP.",
          "The processor has been above 80 % for a while and the sound may crackle. Lower the quality? "
          "You can change it any time by tapping the DSP meter." },
        { "Tema anterior", "Previous theme" }, { "Tema seguinte", "Next theme" },
        { "Tema: {nome} (M)", "Theme: {nome} (M)" },
        { "COR DE {mosaico}", "{mosaico} COLOR" }, { "A de sempre", "The usual one" },
        { "Azul", "Blue" }, { "Laranja", "Orange" }, { "Vermelho", "Red" }, { "Verde", "Green" }, { "Amarelo", "Yellow" },
        { "Roxo", "Purple" }, { "Rosa", "Pink" }, { "Ciano", "Cyan" }, { "Branco", "White" }, { "Cinzento", "Gray" },

        // --- A atualização sem sair do programa (Atualizar.cpp) ---
        { "Atualizar", "Update" }, { "Agora não", "Not now" }, { "Abrir o site", "Open the website" }, { "Fechar", "Close" },
        { "VERSÃO NOVA: {v}", "NEW VERSION: {v}" }, { "NÃO DEU PARA ATUALIZAR", "COULDN'T UPDATE" }, { "Atualização", "Update" },
        { "Atualizar para a versão {v}? O Tonedraw fecha e volta a abrir.", "Update to version {v}? Tonedraw will close and open again." },
        { "Fica uma cópia da versão de agora ao lado da pasta do programa.", "A copy of the current version is kept next to the program folder." },
        { "A descarregar do tonedraw.com…", "Downloading from tonedraw.com…" },
        { "A conferir e a preparar…", "Checking and preparing…" },
        { "A fechar para instalar. O Tonedraw volta a abrir sozinho.", "Closing to install. Tonedraw will open again by itself." },
        { "Podes descarregar a versão nova no site e instalá-la à mão.", "You can download the new version from the website and install it by hand." },
        { "{a} de {b} MB", "{a} of {b} MB" }, { "{a} MB", "{a} MB" },
        { "Sem ligação ao tonedraw.com. Confirma a rede e tenta outra vez.", "No connection to tonedraw.com. Check the network and try again." },
        { "O site não deu o zip da versão nova. Tenta mais tarde.", "The website didn't send the new version's zip. Try again later." },
        { "Não há espaço no disco para a versão nova.", "There isn't enough disk space for the new version." },
        { "O zip descarregado não confere com o publicado (estragado, ou a versão ainda a meio de publicar). Não se instalou nada.",
          "The downloaded zip doesn't match the published one (damaged, or the version is still being published). Nothing was installed." },
        { "O zip não é o do Tonedraw. Não se instalou nada.", "The zip isn't Tonedraw's. Nothing was installed." },
        { "Não deu para extrair o zip. Não se instalou nada.", "Couldn't extract the zip. Nothing was installed." },
        { "Não deu para começar a instalação. Não se instalou nada.", "Couldn't start the installation. Nothing was installed." },
        { "Não deu para instalar a versão nova: o Tonedraw ficou como estava. O motivo está no registo (Documentos\\Tonedraw\\registo.txt).",
          "Couldn't install the new version: Tonedraw was left as it was. The reason is in the log (Documents\\Tonedraw\\registo.txt)." },
        { "O programa foi atualizado para a versão {v}, mas o plugin VST3 não (sem autorização de administrador, ou estava aberto num programa de gravação). Para o atualizar, corre o instalador do site (Tonedraw-Setup.exe).",
          "The program was updated to version {v}, but the VST3 plugin wasn't (no administrator permission, or it was open in a recording program). To update it, run the installer from the website (Tonedraw-Setup.exe)." },
        // --- v0.37 (fase 3): o Looper com botões grandes, a coluna pela IR e os estilos de potenciómetro ---
        { "sem IR", "no IR" }, { "coluna genérica", "generic cabinet" }, { "1 altifalante", "1 speaker" },
        { "{n} altifalantes", "{n} speakers" }, { "Arco de valor", "Value arc" }, { "Anel de LED", "LED ring" },
        { "Plano minimalista", "Flat minimal" }, { "Arco e ponteiro", "Arc and pointer" }, { "Metal escovado", "Brushed metal" },
        { "Potenciómetros do amp", "Amp knobs" }, { "Potenciómetros dos pedais", "Pedal knobs" }, { "GRAVAR / SOBREPOR", "RECORD / OVERDUB" },
        { "TOCAR / PARAR", "PLAY / STOP" }, { "DESFAZER", "UNDO" }, { "gravar", "record" },
        { "fechar o loop", "close the loop" }, { "sobrepor", "overdub" }, { "acabar a camada", "end the layer" },
        { "tocar", "play" }, { "sem loop", "no loop" }, { "parar", "stop" },
        { "tocar do início", "play from the start" }, { "última camada", "last layer" }, { "refazer a camada", "redo the layer" }, { "começar de novo", "start over" },
        { "½ VELOCIDADE", "½ SPEED" }, { "AO COMPASSO", "SNAP TO BAR" }, { "MIDI: UM BOTÃO", "MIDI: ONE BUTTON" }, { "VAZIO", "EMPTY" },
        { "A GRAVAR", "RECORDING" }, { "A TOCAR", "PLAYING" }, { "A SOBREPOR", "OVERDUBBING" },
        { "PARADO", "STOPPED" }, { "1 camada", "1 layer" }, { "{n} camadas", "{n} layers" },
        { "MIDI: um botão", "MIDI: one button" }, { "pad 8", "pad 8" }, { "pedal: toque · 2 toques param · segurar 1 s desfaz, 2 s apaga", "pedal: tap · double tap stops · hold 1 s undoes, 2 s clears" },
        { "Um só botão MIDI", "One-button MIDI" },

        { "{n} de {total}", "{n} of {total}" },

        { "Coluna", "Cabinet" }, 

        // --- v0.38: o amp e a coluna «Ler ao longe» ---
        { "Amp e coluna", "Amp and cabinet" }, { "Ler ao longe", "Read from afar" },
        // --- O Tone3000 (Tone3000.cpp e Tone3000Painel.cpp) ---
        { "1 IR", "1 IR" },
        { "{n} IR", "{n} IRs" },
        { "1 modelo", "1 model" },
        { "{n} modelos", "{n} models" },
        { "A carregar os ficheiros...", "Loading the files..." },
        { "A carregar...", "Loading..." },
        { "A ligação caiu a meio. Tenta outra vez.", "The connection dropped halfway. Try again." },
        { "A resposta do browser não é deste pedido. Tenta outra vez.", "The browser's answer isn't for this request. Try again." },
        { "A sessão do Tone3000 acabou: entra outra vez.", "Your Tone3000 session has ended: sign in again." },
        { "A tua password fica no site do Tone3000: o Tonedraw nunca a vê.", "Your password stays on the Tone3000 website: Tonedraw never sees it." },
        { "Abre o catálogo no browser: o tone que escolheres vem para aqui.", "Opens the catalogue in your browser: the tone you pick comes here." },
        { "Abriu-se o tone3000.com no teu browser. Entra (ou cria uma conta gratuita) e volta aqui: o Tonedraw fica à espera durante 5 minutos.", "tone3000.com opened in your browser. Sign in (or create a free account) and come back here: Tonedraw waits for 5 minutes." },
        { "Amp", "Amp" },
        { "Amp + coluna", "Amp + cabinet" },
        { "Cabine: {c}", "Cabinet: {c}" },
        { "Cancelado: não entrou nada na biblioteca.", "Cancelled: nothing went into the library." },
        { "Cancelado.", "Cancelled." },
        { "Categoria: {c}", "Category: {c}" },
        { "Coluna (IR)", "Cabinet (IR)" },
        { "Copiar a ligação", "Copy the link" },
        { "Demasiados pedidos ao Tone3000: tenta daqui a {s} s.", "Too many requests to Tone3000: try again in {s} s." },
        { "Descarregar 1 ficheiro", "Download 1 file" },
        { "Descarregar {n} ficheiros", "Download {n} files" },
        { "Endereço inválido.", "Invalid address." },
        { "Entrar com o browser", "Sign in with the browser" },
        { "Entraste como", "Signed in as" },
        { "Espaço", "Space" },
        { "Este tone já não existe no Tone3000 (ou ficou privado).", "This tone no longer exists on Tone3000 (or it became private)." },
        { "Experimental", "Experimental" },
        { "Já podes fechar este separador e voltar ao Tonedraw.", "You can close this tab and go back to Tonedraw." },
        { "Licença {l}", "License {l}" },
        { "Licença {l}:", "License {l}:" },
        { "Ligação copiada: cola-a no browser.", "Link copied: paste it in your browser." },
        { "Milhares de modelos NAM e IR de coluna, gratuitos, feitos por outros guitarristas. Precisas de uma conta gratuita no tone3000.com: o Tonedraw abre o teu browser para entrares e, depois, o que escolheres lá vem para a tua biblioteca.", "Thousands of free NAM models and cabinet IRs, made by other guitarists. You need a free account on tone3000.com: Tonedraw opens your browser for you to sign in and, after that, what you pick there comes into your library." },
        { "Modelos e IR da comunidade do Tone3000", "Models and IRs from the Tone3000 community" },
        { "Mostrar mais", "Show more" },
        { "Nada aqui ainda.", "Nothing here yet." },
        { "Não deu para abrir uma porta neste computador para o browser voltar ao Tonedraw.", "Couldn't open a port on this computer for the browser to come back to Tonedraw." },
        { "Não deu para escrever no disco.", "Couldn't write to the disk." },
        { "Não deu para guardar a licença e o criador em {pasta}", "Couldn't save the license and the creator in {pasta}" },
        { "O Tone3000 não aceitou a entrada ({n}). Tenta outra vez.", "Tone3000 didn't accept the sign-in ({n}). Try again." },
        { "O Tone3000 não deixou entrar. Tenta outra vez.", "Tone3000 didn't let you sign in. Try again." },
        { "O Tone3000 respondeu com um erro ({n}).", "Tone3000 answered with an error ({n})." },
        { "O browser não abriu: copia a ligação e cola-a no browser.", "The browser didn't open: copy the link and paste it in your browser." },
        { "O browser não abriu? Copia a ligação e cola-a no browser.", "The browser didn't open? Copy the link and paste it in your browser." },
        { "O ficheiro é grande demais.", "The file is too big." },
        { "O sistema não deu números aleatórios para entrar com segurança.", "The system didn't give random numbers to sign in safely." },
        { "O tempo para entrar acabou. Tenta outra vez.", "The time to sign in ran out. Try again." },
        { "O tone3000.com mandou para outro lado vezes demais.", "tone3000.com redirected too many times." },
        { "Os modelos e as IR são dos seus criadores; cada tone tem a sua licença.", "The models and IRs belong to their creators; each tone has its own license." },
        { "Outboard", "Outboard" },
        { "Pedal", "Pedal" },
        { "Procurar IR no Tone3000", "Find IRs on Tone3000" },
        { "Procurar modelos no Tone3000", "Find models on Tone3000" },
        { "Pronto", "Done" },
        { "Pronto: 1 IR em {pasta}", "Done: 1 IR in {pasta}" },
        { "Pronto: 1 modelo em {pasta}", "Done: 1 model in {pasta}" },
        { "Pronto: {n} IR em {pasta}", "Done: {n} IRs in {pasta}" },
        { "Pronto: {n} modelos em {pasta}", "Done: {n} models in {pasta}" },
        { "Sair", "Sign out" },
        { "Saíste da conta do Tone3000 neste computador.", "You signed out of Tone3000 on this computer." },
        { "Sem ligação ao tone3000.com. Confirma a rede e tenta outra vez.", "No connection to tone3000.com. Check the network and try again." },
        { "Usar na cabine", "Use as cabinet" },
        { "Usar no Clean", "Use on Clean" },
        { "Usar no Crunch", "Use on Crunch" },
        { "Usar no Lead", "Use on Lead" },
        { "Ver no tone3000.com", "View on tone3000.com" },
        { "Vão para {pasta}", "They go to {pasta}" },
        { "a descarregar", "downloading" },
        { "automática", "automatic" },
        { "custom (pode não abrir)", "custom (may not open)" },
        { "domínio público: podes fazer o que quiseres com ele.", "public domain: you can do whatever you like with it." },
        { "falhou", "failed" },
        { "o que o ficheiro diz", "what the file says" },
        { "podes tocar e gravar com ele; não podes partilhar nem vender o ficheiro.", "you can play and record with it; you can't share or sell the file." },
        { "podes usar e partilhar sem alterações, dizendo quem o fez, mas não para fins comerciais.", "you can use and share it unchanged, crediting the creator, but not commercially." },
        { "podes usar e partilhar sem alterações, dizendo quem o fez.", "you can use and share it unchanged, crediting the creator." },
        { "podes usar e partilhar, dizendo quem o fez e com a mesma licença.", "you can use and share it, crediting the creator, under the same license." },
        { "podes usar e partilhar, dizendo quem o fez, com a mesma licença e não para fins comerciais.", "you can use and share it, crediting the creator, under the same license and not commercially." },
        { "podes usar e partilhar, dizendo quem o fez, mas não para fins comerciais.", "you can use and share it, crediting the creator, but not commercially." },
        { "podes usar e partilhar, dizendo quem o fez.", "you can use and share it, crediting the creator." },
        { "por {criador}", "by {criador}" },
        { "vê a licença na página do tone.", "see the license on the tone's page." },
        { "À espera do browser...", "Waiting for the browser..." },
        { "À espera do browser: escolhe um tone no tone3000.com.", "Waiting for the browser: pick a tone on tone3000.com." },
        { "é um pedal", "it's a pedal" },
        { "‹ LISTA", "‹ LIST" },
        { "Favoritos", "Favourites" },
        { "Descarregados", "Downloaded" },
        { "Os meus", "Mine" },
        { "Em alta", "Trending" },
        { "Novos", "New" },
        { "Mais IR gratuitas em tone3000.com...", "More free IRs at tone3000.com..." },
    };

    // Os nomes dos parâmetros no programa de gravação (o anfitrião) e no menu do MIDI learn. Os
    // ids não mudam: os presets e as automações continuam a funcionar nas duas línguas.
    const Par parametros[] = {
        { "Gate", "Gate" }, { "Gate Limiar", "Gate Threshold" }, { "Gate Fecho", "Gate Release" },
        { "Gate Redução de chiado", "Gate Hiss Reduction" }, { "Filtro de zumbido", "Hum Filter" },
        { "Gate Range", "Gate Range" }, { "Gate Razão", "Gate Ratio" }, { "Compressor Razão", "Compressor Ratio" }, { "Compressor Tom", "Compressor Tone" }, { "Compressor Modo", "Compressor Mode" }, { "EQ paramétrico Médios dinâmicos", "Param EQ Mid dynamics" }, { "EQ paramétrico Médios 2 dinâmicos", "Param EQ Mid 2 dynamics" }, { "EQ paramétrico Inclinação", "Param EQ Tilt" }, { "EQ paramétrico Nível", "Param EQ Level" }, { "EQ paramétrico Cortes de 24 dB", "Param EQ 24 dB cuts" }, { "Outboard 1", "Outboard 1" }, { "Outboard 1 Drive", "Outboard 1 Drive" }, { "Outboard 2", "Outboard 2" }, { "Outboard 2 Drive", "Outboard 2 Drive" },
        { "Outboard 1 Mistura", "Outboard 1 Mix" }, { "Outboard 1 Nível", "Outboard 1 Level" },
        { "Outboard 2 Mistura", "Outboard 2 Mix" }, { "Outboard 2 Nível", "Outboard 2 Level" }, { "Gate Retenção", "Gate Hold" }, { "Gate Auto", "Gate Auto" },
        { "Modelo NAM seguinte", "Next NAM Model" }, { "Modelo NAM anterior", "Previous NAM Model" },
        { "Boost", "Boost" }, { "Boost Nível", "Boost Level" }, { "Boost Tipo", "Boost Type" }, { "Boost Foco", "Boost Focus" }, { "Boost Graves", "Boost Bass" }, { "Boost Agudos", "Boost Treble" }, { "Boost Saturação", "Boost Saturation" }, { "Boost Mistura", "Boost Mix" }, { "Boost Alimentação", "Boost Supply" },
        { "Compressor", "Compressor" }, { "Compressor Sustain", "Compressor Sustain" }, { "Compressor Nível", "Compressor Level" },
        { "Octaver", "Octaver" }, { "Octaver Oitava", "Octaver Octave" }, { "Octaver Direto", "Octaver Dry" },
        { "Octaver Modo", "Octaver Mode" }, { "Octaver Oitava acima", "Octaver Octave Up" }, { "Octaver Oitava acima (tecla)", "Octaver Octave Up (key)" }, { "Octaver Nível acima (tecla)", "Octaver Up Level (key)" },
        { "Octaver Nível acima", "Octaver Up Level" }, { "Octaver Corte do direto", "Octaver Dry Cut" },
        { "Octaver Tecla abaixo", "Octaver Down Key" }, { "Octaver Tecla acima", "Octaver Up Key" },
        { "Octaver Tom da oitava", "Octaver Octave Tone" },
        { "Octaver Duas abaixo", "Octaver Two Down" }, { "Octaver Cor", "Octaver Color" },
        { "Overdrive", "Overdrive" }, { "Overdrive Drive", "Overdrive Drive" }, { "Overdrive Tom", "Overdrive Tone" },
        { "Overdrive Nível", "Overdrive Level" }, { "Overdrive Voz", "Overdrive Voice" }, { "Overdrive Graves", "Overdrive Bass" },
        { "Phaser", "Phaser" }, { "Phaser Velocidade", "Phaser Rate" }, { "Phaser Profundidade", "Phaser Depth" },
        { "Phaser Ressonância", "Phaser Resonance" }, { "Phaser Andares", "Phaser Stages" }, { "Phaser Centro", "Phaser Center" },
        { "Tremolo", "Tremolo" }, { "Tremolo Velocidade", "Tremolo Rate" }, { "Tremolo Profundidade", "Tremolo Depth" },
        { "Tremolo Sincronia", "Tremolo Sync" }, { "Tremolo Onda", "Tremolo Wave" }, { "Tremolo Modo", "Tremolo Mode" }, { "Auto-wah Controlo", "Auto-wah Control" },
        { "Fuzz", "Fuzz" }, { "Fuzz Drive", "Fuzz Drive" }, { "Fuzz Tom", "Fuzz Tone" }, { "Fuzz Nível", "Fuzz Level" },
        { "Pedal de Expressão", "Expression Pedal" }, { "Pedal Função", "Pedal Mode" }, { "Inverter pedal", "Invert Pedal" },
        { "Pedal Destino", "Pedal Target" }, { "Pedal Mínimo", "Pedal Minimum" }, { "Pedal Máximo", "Pedal Maximum" },
        { "Afinador", "Tuner" }, { "Afinador Lá", "Tuner Reference" }, { "Afinador Afinação", "Tuner Tuning" },
        { "Botões por canal", "Knobs per Channel" },
        { "Relógio MIDI", "MIDI Clock" }, { "Program Change ao carregar", "Program Change on Load" },
        { "Canal do Program Change", "Program Change Channel" },
        { "Loop Nível", "Loop Level" }, { "Loop Meia velocidade", "Loop Half Speed" },
        { "Metrónomo", "Metronome" }, { "Metrónomo Nível", "Metronome Level" }, { "Metrónomo Andamento", "Metronome Tempo" },
        { "Canal", "Channel" }, { "Entrada", "Input" }, { "Drive", "Drive" }, { "Graves", "Bass" }, { "Médios", "Mid" },
        { "Agudos", "Treble" }, { "Master", "Master" }, { "Output", "Output" }, { "Cabine", "Cabinet" }, { "Loop antes da coluna", "Loop before the cabinet" }, { "Amp Aperto", "Amp Tight" },
        { "EQ gráfico", "Graphic EQ" }, { "EQ gráfico Bandas", "Graphic EQ Bands" }, { "EQ gráfico 10 bandas", "Graphic EQ 10 bands" }, { "EQ gráfico Exato", "Graphic EQ Exact" }, { "EQ gráfico Posição", "Graphic EQ Position" }, { "EQ gráfico Nível", "Graphic EQ Level" },
        { "EQ gráfico 80 Hz", "Graphic EQ 80 Hz" }, { "EQ gráfico 240 Hz", "Graphic EQ 240 Hz" },
        { "EQ gráfico 750 Hz", "Graphic EQ 750 Hz" }, { "EQ gráfico 2,2 kHz", "Graphic EQ 2.2 kHz" },
        { "EQ gráfico 6,6 kHz", "Graphic EQ 6.6 kHz" },
        { "EQ gráfico 100 Hz", "Graphic EQ 100 Hz" }, { "EQ gráfico 160 Hz", "Graphic EQ 160 Hz" },
        { "EQ gráfico 250 Hz", "Graphic EQ 250 Hz" }, { "EQ gráfico 400 Hz", "Graphic EQ 400 Hz" },
        { "EQ gráfico 630 Hz", "Graphic EQ 630 Hz" }, { "EQ gráfico 1 kHz", "Graphic EQ 1 kHz" },
        { "EQ gráfico 1,6 kHz", "Graphic EQ 1.6 kHz" }, { "EQ gráfico 2,5 kHz", "Graphic EQ 2.5 kHz" },
        { "EQ gráfico 4 kHz", "Graphic EQ 4 kHz" }, { "EQ gráfico 6,3 kHz", "Graphic EQ 6.3 kHz" },
        { "EQ 7 bandas 100 Hz", "7-Band EQ 100 Hz" }, { "EQ 7 bandas 200 Hz", "7-Band EQ 200 Hz" },
        { "EQ 7 bandas 400 Hz", "7-Band EQ 400 Hz" }, { "EQ 7 bandas 800 Hz", "7-Band EQ 800 Hz" },
        { "EQ 7 bandas 1,6 kHz", "7-Band EQ 1.6 kHz" }, { "EQ 7 bandas 3,2 kHz", "7-Band EQ 3.2 kHz" },
        { "EQ 7 bandas 6,4 kHz", "7-Band EQ 6.4 kHz" },
        { "Delay", "Delay" }, { "Delay Tempo", "Delay Time" }, { "Delay Repetições", "Delay Feedback" },
        { "Delay Mistura", "Delay Mix" }, { "Delay Modo", "Delay Mode" }, { "Delay Sincronia", "Delay Sync" },
        { "Reverb", "Reverb" }, { "Reverb Sala", "Reverb Size" }, { "Reverb Mistura", "Reverb Mix" }, { "Reverb Tipo", "Reverb Type" },
        // v0.27
        { "Reverb Pré-atraso", "Reverb Pre-delay" }, { "Reverb Amortecimento", "Reverb Damping" },
        { "Reverb Shimmer", "Reverb Shimmer" }, { "Reverb Intervalo do shimmer", "Reverb Shimmer Interval" },
        // (v1.23)
        { "Chorus Corte de graves", "Chorus Low Cut" }, { "Tremolo Simetria", "Tremolo Symmetry" }, { "Tremolo Dinâmica", "Tremolo Dynamics" },
        { "Reverb Modulação", "Reverb Modulation" }, { "Reverb Graves", "Reverb Bass" }, { "Sintetizador Polifónico", "Synth Polyphonic" }, { "Sintetizador Som", "Synth Sound" }, { "Sintetizador Brilho", "Synth Brightness" },
        { "Sintetizador Largada", "Synth Release" }, { "Sintetizador Espaço", "Synth Space" }, { "Sintetizador Oitava", "Synth Octave" }, { "Auto-wah Volume estável", "Auto-wah Steady volume" }, { "Slicer Volume estável", "Slicer Steady volume" }, { "Compressor Volume estável", "Compressor Steady volume" }, { "Outboard 1 Volume estável", "Outboard 1 Steady volume" }, { "Outboard 2 Volume estável", "Outboard 2 Steady volume" }, { "Slicer Filtro", "Slicer Filter" }, { "Slicer Balanço", "Slicer Swing" }, { "Auto-wah Mistura", "Auto-wah Mix" }, { "Auto-wah Cor", "Auto-wah Color" },
        // (v1.22) O delay e o booster de luxo.
        { "Delay Modulação", "Delay Modulation" }, { "Delay Ritmo da modulação", "Delay Modulation Rate" }, { "Delay 2.ª cabeça", "Delay 2nd Head" },
        { "Delay Nível da 2.ª cabeça", "Delay 2nd Head Level" }, { "Delay Hold", "Delay Hold" },
        { "Boost Voz", "Boost Voice" }, { "Boost Tight", "Boost Tight" }, { "Boost Cor", "Boost Color" },
        { "Reverb Hold", "Reverb Hold" }, { "Delay Corte de graves", "Delay Low Cut" },
        { "Delay Corte de agudos", "Delay High Cut" }, { "Delay Ducking", "Delay Ducking" }, { "Reverb 2.º modo", "Reverb 2nd mode" }, { "Reverb Equilíbrio", "Reverb Balance" }, { "Delay Difusão", "Delay Diffusion" }, { "Reverb Modo", "Reverb Mode" }, { "Reverb Largura", "Reverb Width" }, { "Reverb Tom", "Reverb Tone" }, { "Reverb Ducking", "Reverb Ducking" }, { "Reverb Tensão da mola", "Reverb Spring Tension" }, { "Reverb Shimmer: oitava", "Reverb Shimmer: Octave" }, { "Reverb Corte de graves", "Reverb Low Cut" }, { "Reverb Corte de agudos", "Reverb High Cut" },
        { "Delay Largura", "Delay Width" }, { "Delay Fita", "Delay Tape" },
        // v0.25 (pedais e botões novos)
        { "Overdrive Qualidade", "Overdrive Quality" }, { "Overdrive Díodos", "Overdrive Diodes" },
        { "Overdrive Médios", "Overdrive Mid" }, { "Overdrive Médios frequência", "Overdrive Mid Frequency" },
        { "Pedal NAM", "NAM Pedal" }, { "Pedal NAM Drive", "NAM Pedal Drive" }, { "Pedal NAM Tom", "NAM Pedal Tone" }, { "Pedal NAM Nível", "NAM Pedal Level" },
        { "Pedal NAM Mistura", "NAM Pedal Blend" }, { "Pedal NAM Corte de agudos", "NAM Pedal High Cut" }, { "Pedal NAM Brilho", "NAM Pedal Brightness" },
        { "Pedal NAM Médios", "NAM Pedal Mid" }, { "Pedal NAM Médios Frequência", "NAM Pedal Mid Frequency" },
        { "Overdrive Mistura", "Overdrive Mix" }, { "Overdrive Corte de agudos", "Overdrive High Cut" }, { "Overdrive Brilho", "Overdrive Brightness" }, { "Overdrive Aperto", "Overdrive Tight" }, { "Overdrive Alimentação", "Overdrive Supply" }, { "Overdrive Díodos em série", "Overdrive Diodes in series" }, { "Overdrive Onde corta", "Overdrive Clipping" }, { "Overdrive Amp. op.", "Overdrive Op-amp" }, { "Overdrive Graves antes do corte", "Overdrive Lows before clipping" }, { "Overdrive Tipo de tom", "Overdrive Tone type" }, { "Overdrive Graves do tom", "Overdrive Tone bass" }, { "Overdrive Ganho", "Overdrive Gain" }, { "Overdrive Graves limpos", "Overdrive Clean lows" }, { "Overdrive Solo", "Overdrive Solo" }, { "Overdrive Solo: ganho", "Overdrive Solo: gain" }, { "Overdrive Dois andares", "Overdrive Two stages" }, { "Overdrive Modo 2", "Overdrive Mode 2" }, { "Overdrive Drive 2", "Overdrive Drive 2" }, { "Fuzz Qualidade", "Fuzz Quality" },

        { "Compressor Ataque", "Compressor Attack" }, { "Compressor Libertação", "Compressor Release" }, { "Compressor Mistura", "Compressor Mix" }, { "Compressor Filtro", "Compressor Filter" },
        { "Univibe", "Univibe" }, { "Univibe Modo", "Univibe Mode" }, { "Univibe Velocidade", "Univibe Rate" },
        { "Univibe Intensidade", "Univibe Intensity" }, { "Univibe Volume", "Univibe Volume" },
        { "EQ paramétrico", "Parametric EQ" }, { "EQ paramétrico Passa-alto", "Parametric EQ High-pass" },
        { "EQ paramétrico Graves frequência", "Parametric EQ Low Frequency" }, { "EQ paramétrico Graves", "Parametric EQ Low" },
        { "EQ paramétrico Médios frequência", "Parametric EQ Mid Frequency" }, { "EQ paramétrico Médios 2 frequência", "Parametric EQ Mid 2 Frequency" }, { "EQ paramétrico Médios 2", "Parametric EQ Mid 2" }, { "Octaver 200 Hz Nudge", "Octaver 200 Hz Nudge" }, { "EQ paramétrico Médios 2 Q", "Parametric EQ Mid 2 Q" }, { "EQ paramétrico Médios", "Parametric EQ Mid" },
        { "EQ paramétrico Médios Q", "Parametric EQ Mid Q" }, { "EQ paramétrico Agudos frequência", "Parametric EQ High Frequency" },
        { "EQ paramétrico Agudos", "Parametric EQ High" }, { "EQ paramétrico Passa-baixo", "Parametric EQ Low-pass" },
        { "Chorus", "Chorus" }, { "Chorus Velocidade", "Chorus Rate" }, { "Chorus Profundidade", "Chorus Depth" },
        { "Chorus Mistura", "Chorus Mix" },
        { "Sintetizador", "Synth" }, { "Sintetizador Onda", "Synth Wave" }, { "Sintetizador Posição", "Synth Position" },
        { "Sintetizador Mistura", "Synth Mix" }, { "Sintetizador Filtro", "Synth Filter" },
        { "Sintetizador Ressonância", "Synth Resonance" }, { "Sintetizador Envelope", "Synth Envelope" },
        { "Sintetizador Ataque", "Synth Attack" },
        { "Arpejador", "Arpeggiator" }, { "Arpejo Padrão", "Arpeggiator Pattern" }, { "Arpejo Divisão", "Arpeggiator Division" },
        { "Arpejo Nível", "Arpeggiator Level" }, { "Andamento do anfitrião", "Host Tempo" },
        { "Arpejo Ataques", "Arpeggiator Attacks" }, { "Arpejo Swing", "Arpeggiator Swing" },
        { "Arpejo Mistura", "Arpeggiator Mix" }, { "Arpejo Seguir", "Arpeggiator Follow" }, { "Slicer Recomeça ao tocar", "Slicer Restart On Pick" }, { "Track Volume", "Track Volume" }, { "Track Repeat", "Track Repeat" }, { "Track Speed", "Track Speed" }, { "Track Play", "Track Play" }, { "Arpejo Notas", "Arpeggiator Notes" },
        { "Arpejo Oitavas", "Arpeggiator Octaves" }, { "Arpejo Posição", "Arpeggiator Position" }, { "Arpejo Passos", "Arpeggiator Steps" },
        { "Arpejo Chance", "Arpeggiator Chance" }, { "Arpejo Euclidiano", "Arpeggiator Euclidean" }, { "Arpejo Rodar", "Arpeggiator Rotate" }, { "Arpejo Humanizar", "Arpeggiator Humanize" },
        { "Patch 1", "Patch 1" }, { "Patch 2", "Patch 2" }, { "Patch 3", "Patch 3" }, { "Patch 4", "Patch 4" },
        { "Patch 5", "Patch 5" }, { "Patch 6", "Patch 6" }, { "Patch 7", "Patch 7" }, { "Patch 8", "Patch 8" }, { "Combo", "Combo" },
        { "Arpejo Passo 1", "Arpeggiator Step 1" },
        { "Arpejo Passo 2", "Arpeggiator Step 2" },
        { "Arpejo Passo 3", "Arpeggiator Step 3" },
        { "Arpejo Passo 4", "Arpeggiator Step 4" },
        { "Arpejo Passo 5", "Arpeggiator Step 5" },
        { "Arpejo Passo 6", "Arpeggiator Step 6" },
        { "Arpejo Passo 7", "Arpeggiator Step 7" },
        { "Arpejo Passo 8", "Arpeggiator Step 8" },
        { "Arpejo Passo 9", "Arpeggiator Step 9" },
        { "Arpejo Passo 10", "Arpeggiator Step 10" },
        { "Arpejo Passo 11", "Arpeggiator Step 11" },
        { "Arpejo Passo 12", "Arpeggiator Step 12" },
        { "Arpejo Passo 13", "Arpeggiator Step 13" },
        { "Arpejo Passo 14", "Arpeggiator Step 14" },
        { "Arpejo Passo 15", "Arpeggiator Step 15" },
        { "Arpejo Passo 16", "Arpeggiator Step 16" },
        { "Arpejo Duração", "Arpeggiator Length" }, { "Arpejo Som", "Arpeggiator Sound" }, { "Arpejo Som do Synth", "Arpeggiator Synth Sound" },
        { "Phaser Volume estável", "Phaser Steady volume" }, { "Sintetizador Toque", "Synth Touch" }, { "Sintetizador Nível", "Synth Level" }, { "Sintetizador Sons ao mesmo volume", "Synth Sounds at the same volume" }, { "Sintetizador Crescer", "Synth Bloom" }, { "Univibe Volume estável", "Univibe Steady volume" }, { "Arpejo Tom", "Arpeggiator Tone" },
        // v0.34
        { "Flanger", "Flanger" }, { "Flanger Velocidade", "Flanger Rate" }, { "Flanger Atraso", "Flanger Delay" },
        { "Flanger Profundidade", "Flanger Depth" }, { "Flanger Realimentação", "Flanger Feedback" },
        { "Flanger Mistura", "Flanger Mix" }, { "Flanger Sincronia", "Flanger Sync" }, { "Phaser Sincronia", "Phaser Sync" }, { "Chorus Sincronia", "Chorus Sync" }, { "Chorus Modo", "Chorus Mode" }, { "Delay Tipo", "Delay Type" }, { "Loop Acertar ao compasso", "Loop Snap to bar" }, { "Chorus Cor", "Chorus Color" }, { "Phaser Cor", "Phaser Color" }, { "Univibe Cor", "Univibe Color" }, { "Univibe Circuito", "Univibe Circuit" }, { "Phaser Largura", "Phaser Width" }, { "Univibe Largura", "Univibe Width" }, { "Tap", "Tap" }, { "Univibe Sincronia", "Univibe Sync" },
        { "Auto-wah", "Auto-wah" }, { "Auto-wah Sensibilidade", "Auto-wah Sensitivity" }, { "Auto-wah Frequência", "Auto-wah Frequency" },
        { "Auto-wah Alcance", "Auto-wah Range" }, { "Auto-wah Q", "Auto-wah Q" }, { "Auto-wah Ataque", "Auto-wah Attack" },
        { "Auto-wah Libertação", "Auto-wah Release" }, { "Auto-wah Sentido", "Auto-wah Direction" }, { "Auto-wah Tipo", "Auto-wah Type" },
        { "Auto-wah Volume", "Auto-wah Volume" },
        { "Pitch", "Pitch" }, { "Pitch Semitons", "Pitch Semitones" }, { "Pitch Afinação fina", "Pitch Fine Tune" }, { "Pitch Mistura", "Pitch Mix" }, { "Pitch 2.ª voz", "Pitch 2nd Voice" }, { "Pitch Semitons 2.ª voz", "Pitch 2nd Voice Semitones" },
        { "Slicer", "Slicer" }, { "Slicer Divisão", "Slicer Division" }, { "Slicer Padrão", "Slicer Pattern" },
        { "Slicer Profundidade", "Slicer Depth" }, { "Slicer Duração", "Slicer Length" }, { "Coluna Microfones", "Cabinet Mics" }, { "Coluna Corte de graves", "Cabinet Low Cut" }, { "Coluna Corte de agudos", "Cabinet High Cut" },
        { "Coluna Corpo", "Cabinet Body" }, { "Coluna Altifalante", "Cabinet Speaker" }, { "Coluna Sala", "Cabinet Room" }, { "Coluna Dobra", "Cabinet Doubler" },
        { "Slicer Meu padrão", "Slicer My pattern" }, { "Phaser Modo", "Phaser Mode" }, { "Sintetizador 24 dB", "Synth 24 dB" },
        { "Sintetizador Sustentação", "Synth Sustain" }, { "Sintetizador Sub", "Synth Sub" }, { "Sintetizador Queda", "Synth Decay" },
        { "Sintetizador Desafinação", "Synth Detune" }, { "Octaver Ataque", "Octaver Attack" }, { "Octaver Desafinação", "Octaver Detune" }, { "Loop Ao contrário", "Loop Reverse" },
        { "Loop Desgaste das camadas", "Loop Layer Decay" }, { "Loop Desvanecer ao parar", "Loop Fade on Stop" },
        { "Slicer Passo 1", "Slicer Step 1" }, { "Slicer Passo 2", "Slicer Step 2" }, { "Slicer Passo 3", "Slicer Step 3" }, { "Slicer Passo 4", "Slicer Step 4" },
        { "Slicer Passo 5", "Slicer Step 5" }, { "Slicer Passo 6", "Slicer Step 6" }, { "Slicer Passo 7", "Slicer Step 7" }, { "Slicer Passo 8", "Slicer Step 8" },
        { "Slicer Passo 9", "Slicer Step 9" }, { "Slicer Passo 10", "Slicer Step 10" }, { "Slicer Passo 11", "Slicer Step 11" }, { "Slicer Passo 12", "Slicer Step 12" },
        { "Slicer Passo 13", "Slicer Step 13" }, { "Slicer Passo 14", "Slicer Step 14" }, { "Slicer Passo 15", "Slicer Step 15" }, { "Slicer Passo 16", "Slicer Step 16" },
        { "Slicer Suavidade", "Slicer Smoothing" }, { "Slicer Forma", "Slicer Shape" }, { "Slicer Estéreo", "Slicer Stereo" },
        // v0.37 (fase 3): o modo de um só botão do Looper
        { "Loop Um só botão MIDI", "Loop One-Button MIDI" }, { "Loop Botão MIDI", "Loop MIDI Button" },
    };

    // Os presets de fábrica (ver PresetManager::factoryList): só o nome que se mostra.
    const Par presetsDeFabrica[] = {
        { "Clean Brilhante", "Bright Clean" }, { "Crunch Classico", "Classic Crunch" }, { "Lead com Delay", "Lead with Delay" },
        { "Sintetizador Quadrada", "Square Synth" }, { "Pad Ambiente", "Ambient Pad" }, { "Oitava em Acordes", "Octave Chords" },
        { "Fuzz com Oitava", "Fuzz with Octave" }, { "Arpejo Sobe e Desce", "Up and Down Arpeggio" },
        { "Lead com Gate Auto", "Lead with Auto Gate" }, { "Baixo uma Oitava Abaixo", "Bass One Octave Down" },
        { "Oitava Classica Suja", "Dirty Classic Octave" }, { "Pad Hall para o Hold", "Hall Pad for Hold" },
        { "Delay Escuro com Ducking", "Dark Delay with Ducking" }, { "Clean com EQ no Fim", "Clean with Post EQ" },
        { "Boost e Delay Escuro", "Boost and Dark Delay" }, { "Compressor em Paralelo", "Parallel Compressor" },
        { "Amp Nativo Limpo", "Native Amp Clean" }, { "Amp Nativo Blues", "Native Amp Blues" },
        { "Amp Nativo Rock", "Native Amp Rock" }, { "Amp Nativo Alto Ganho", "Native Amp High Gain" },
    };

    // EN -> PT dos textos do JUCE que aparecem no programa (TRANS em
    // juce_AudioDeviceSelectorComponent.cpp e juce_StandaloneFilterWindow.h, JUCE 8.0.4).
    const Par doJuce[] = {
        { "Audio/MIDI Settings", "Definições de áudio/MIDI" }, { "Audio/MIDI Settings...", "Definições de áudio/MIDI..." },
        { "Audio device type:", "Tipo de placa:" }, { "Output:", "Saída:" }, { "Input:", "Entrada:" },
        { "Device:", "Placa:" }, { "Test", "Testar" }, { "Plays a test tone", "Toca um som de teste" },
        { "Sample rate:", "Frequência de amostragem:" }, { "Audio buffer size:", "Tamanho do buffer:" },
        { "Active output channels:", "Canais de saída ligados:" }, { "Active input channels:", "Canais de entrada ligados:" },
        { "(no audio output channels found)", "(não há canais de saída)" },
        { "(no audio input channels found)", "(não há canais de entrada)" },
        { "Active MIDI inputs:", "Entradas MIDI ligadas:" }, { "No MIDI inputs available", "Não há entradas MIDI" },
        { "MIDI Output:", "Saída MIDI:" },
        { "Control Panel", "Painel de controlo" }, { "Opens the device's own control panel", "Abre o painel de controlo da própria placa" },
        { "Reset Device", "Reiniciar a placa" },
        { "Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel",
          "Reinicia a placa de som: às vezes é preciso depois de mudar alguma coisa no painel de controlo dela" },
        { "Show advanced settings...", "Mostrar as definições avançadas..." },
        { "Error when trying to open audio device!", "Não deu para abrir a placa de som!" },
        { "OK", "OK" }, { "none", "nenhuma" },
        { "Bluetooth MIDI", "MIDI por Bluetooth" }, { "Scan for bluetooth MIDI devices", "Procurar aparelhos MIDI por Bluetooth" },
        { "Save current state", "Guardar o estado atual" }, { "Save current state...", "Guardar o estado atual..." },
        { "Load a saved state", "Abrir um estado guardado" }, { "Load a saved state...", "Abrir um estado guardado..." },
        { "Reset to default state", "Repor o estado de origem" },
        { "Error whilst saving", "Erro ao guardar" }, { "Error whilst loading", "Erro ao abrir" },
        { "Couldn't write to the specified file!", "Não deu para escrever no ficheiro!" },
        { "Couldn't read from the specified file!", "Não deu para ler o ficheiro!" },
    };

    struct Hash
    {
        size_t operator() (const juce::String& s) const noexcept { return (size_t) s.hash(); }
    };

    const std::unordered_map<juce::String, juce::String, Hash>& mapa()
    {
        static const auto m = []
        {
            std::unordered_map<juce::String, juce::String, Hash> r;
            r.reserve (std::size (tabela) * 2);
            for (const auto& p : tabela)
                r.emplace (juce::String::fromUTF8 (p.pt), juce::String::fromUTF8 (p.en));
            // A referência do afinador ("Lá 440 Hz"; ver BactoneProcessor::tunerRefNames).
            for (int hz = 400; hz <= 480; ++hz)
                r.emplace (juce::String::fromUTF8 ("Lá ") + juce::String (hz) + " Hz", "A = " + juce::String (hz) + " Hz");
            return r;
        }();
        return m;
    }

    const std::unordered_map<juce::String, juce::String, Hash>& mapaDosParametros()
    {
        static const auto m = []
        {
            std::unordered_map<juce::String, juce::String, Hash> r;
            r.reserve (std::size (parametros) * 2);
            for (const auto& p : parametros)
                r.emplace (juce::String::fromUTF8 (p.pt), juce::String::fromUTF8 (p.en));
            return r;
        }();
        return m;
    }

    // -1: ainda por decidir (lê-se o ficheiro na primeira vez que for preciso).
    std::atomic<int> emUso { -1 };
    std::atomic<bool> semDisco { false };
    // Os nomes em português (a preferência): -1 por decidir, 0 não, 1 sim.
    std::atomic<int> nomesPt { -1 };

    juce::CriticalSection trincoDasFaltas;
    std::set<juce::String>& conjuntoDasFaltas()
    {
        static std::set<juce::String> f;
        return f;
    }

    juce::File ficheiro()
    {
        return pastaUtilizador().getChildFile ("Lingua.txt");
    }

    // O ficheiro da língua: na 1.ª linha o código ("pt", "en"); na 2.ª, com a preferência ligada,
    // "nomes: pt" (as versões antigas só leem o começo do ficheiro).
    juce::StringArray linhasDoFicheiro()
    {
        const auto f = ficheiro();
        return f.existsAsFile() ? juce::StringArray::fromLines (f.loadFileAsString().trim()) : juce::StringArray();
    }

    void grava()
    {
        if (semDisco.load())
            return;
        const auto f = ficheiro();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (codigo (atual()) + (nomesEmPortugues() ? "\nnomes: pt" : ""));
    }

    juce::String traduz (const juce::String& pt, Lingua l, bool contaFalta)
    {
        if (pt.isEmpty() || l == Lingua::pt)
            return pt;
        const auto& m = mapa();
        if (const auto it = m.find (pt); it != m.end())
            return it->second;
        if (contaFalta)
        {
            const juce::ScopedLock sl (trincoDasFaltas);
            conjuntoDasFaltas().insert (pt);
        }
        return pt;
    }
}

Lingua atual()
{
    int l = emUso.load (std::memory_order_relaxed);
    if (l < 0)
    {
        // v0.49: o programa é só em inglês (pedido do utilizador, 05/12/2026: «sempre e só em
        // inglês»). O português fica no código (os textos de origem e a tabela) e só os testes o
        // pedem, com fixa(); a escolha guardada de antes já não conta.
        l = (int) Lingua::en;
        emUso = l;
        aplicaAoJuce ((Lingua) l);
    }
    return (Lingua) l;
}

void escolhe (Lingua l)
{
    emUso = (int) l;
    aplicaAoJuce (l);
    grava();
}

bool nomesEmPortugues()
{
    int n = nomesPt.load (std::memory_order_relaxed);
    if (n < 0)
    {
        // Desligada por omissão; sem disco (testes), também.
        n = 0;
        if (! semDisco.load())
            for (const auto& linha : linhasDoFicheiro())
                if (linha.trim().removeCharacters (" ").equalsIgnoreCase ("nomes:pt"))
                    n = 1;
        nomesPt = n;
    }
    return n == 1;
}

void escolheNomesEmPortugues (bool sim)
{
    nomesPt = sim ? 1 : 0;
    grava();
}

void fixaNomesEmPortugues (bool sim)
{
    semDisco = true;
    nomesPt = sim ? 1 : 0;
}

Lingua dosNomes()
{
    return atual() == Lingua::pt && nomesEmPortugues() ? Lingua::pt : Lingua::en;
}

juce::String N (const juce::String& pt)
{
    return traduz (pt, dosNomes(), true);
}

juce::String N (const char* ptUtf8)
{
    return traduz (juce::String::fromUTF8 (ptUtf8), dosNomes(), true);
}

void fixa (Lingua l)
{
    semDisco = true;
    emUso = (int) l;
    aplicaAoJuce (l);
}

Lingua daMaquina()
{
    return juce::SystemStats::getUserLanguage().toLowerCase().startsWith ("pt") ? Lingua::pt : Lingua::en;
}

juce::String nome (Lingua l)
{
    return l == Lingua::pt ? juce::String::fromUTF8 ("Português") : juce::String ("English");
}

juce::String codigo (Lingua l)
{
    return l == Lingua::pt ? "pt" : "en";
}

Lingua doCodigo (const juce::String& texto, Lingua seNaoFor)
{
    const auto t = texto.trim().toLowerCase();
    return t.startsWith ("pt") ? Lingua::pt : t.startsWith ("en") ? Lingua::en : seNaoFor;
}

juce::String T (const juce::String& pt)
{
    return traduz (pt, atual(), true);
}

juce::String T (const char* ptUtf8)
{
    return traduz (juce::String::fromUTF8 (ptUtf8), atual(), true);
}

juce::String tenta (const juce::String& pt)
{
    return traduz (pt, atual(), false);
}

juce::String em (Lingua l, const juce::String& pt)
{
    if (pt.isEmpty() || l == Lingua::pt)
        return pt;
    const auto& m = mapa();
    const auto it = m.find (pt);
    return it != m.end() ? it->second : pt;
}

juce::String parametro (const juce::String& pt, Lingua l)
{
    if (l == Lingua::pt)
        return pt;
    const auto& m = mapaDosParametros();
    const auto it = m.find (pt);
    return it != m.end() ? it->second : pt;
}

void aplicaAoJuce (Lingua l)
{
    if (l == Lingua::en)
    {
        juce::LocalisedStrings::setCurrentMappings (nullptr);
        return;
    }
    // O formato dos ficheiros de tradução do JUCE: "original" = "tradução", uma por linha.
    juce::String texto ("language: Portuguese\ncountries: pt br\n");
    for (const auto& p : doJuce)
        texto << "\"" << juce::String::fromUTF8 (p.pt) << "\" = \"" << juce::String::fromUTF8 (p.en) << "\"\n";
    juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (texto, false));
}

juce::String nomeDePreset (const juce::String& nome)
{
    if (atual() == Lingua::pt)
        return nome;
    for (const auto& p : presetsDeFabrica)
        if (nome == p.pt)
            return juce::String::fromUTF8 (p.en);
    return nome;
}

bool temParametro (const juce::String& pt)
{
    return mapaDosParametros().count (pt) > 0;
}

juce::StringArray faltas()
{
    const juce::ScopedLock sl (trincoDasFaltas);
    juce::StringArray f;
    for (const auto& t : conjuntoDasFaltas())
        f.add (t);
    return f;
}

void limpaFaltas()
{
    const juce::ScopedLock sl (trincoDasFaltas);
    conjuntoDasFaltas().clear();
}
}
