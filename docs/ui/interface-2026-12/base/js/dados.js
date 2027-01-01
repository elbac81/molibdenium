// Dados das maquetes: os pedais, os amps, as colunas e as faixas.
// Os nomes dos pedais, dos modos e dos sons prontos são os do programa (v1.27, em inglês, como no ecrã).
// Os nomes de amps, de colunas, de capturas e de músicas são exemplos inventados.
window.TD = {};
(function (TD) {
'use strict';

// Um botão rotativo: nome, mínimo, máximo, valor de origem, casas decimais, unidade.
const k = (n, a, b, v, c, u) => ({ n, a, b, v, c: c === undefined ? 1 : c, u: u || '' });
// Uma escolha (no programa de hoje, muitas estão vestidas de botão rotativo).
const s = (n, o, v) => ({ n, o, v: v || 0 });
// As divisões do tempo dos pedais que andam ao compasso.
const SYNC = ['From tap', '1/16', '1/8 trip', '1/8', '1/8 dot', '1/4 trip', '1/4', '1/4 dot', '1/2', '1 bar', '2 bars', '4 bars'];

// As famílias: a cor que o programa já usa (PedalPill::corDaCategoria).
TD.FAM = {
  dyn:   { n: 'Dynamics & EQ', c: '#f5c83a' },
  drive: { n: 'Drive',         c: '#ff8a3d' },
  pitch: { n: 'Pitch & synth', c: '#b98cff' },
  mod:   { n: 'Modulation',    c: '#58b4ff' },
  delay: { n: 'Delay',         c: '#46d68a' },
  rev:   { n: 'Reverb',        c: '#3fd3cf' }
};

// Onde cada pedal pode estar: 'livre' (em frente ou depois), 'frente' (só em frente) ou 'fim' (preso no fim da cadeia).
TD.PED = {
  COMP: { n: 'Compressor', fam: 'dyn', onde: 'livre', ic: 'M3 12h7M7 9l3 3-3 3M21 12h-7M17 9l-3 3 3 3M12 5v14',
    desc: 'Evens out your picking and adds sustain.',
    modoN: 'Mode', modos: ['Clean', 'Optical', 'FET', 'Classic', 'Bands'],
    main: [k('Sustain', 0, 10, 5, 2), k('Level', 0, 10, 5.76, 2), k('Attack', 1, 100, 5, 1, 'ms'), k('Mix', 0, 100, 100, 0, '%')],
    mais: [{ t: 'Time', i: [k('Release', 20, 1000, 150, 0, 'ms')] }, { t: 'Tone', i: [k('Filter', 20, 400, 20, 0, 'Hz'), k('Tone', 0, 10, 5, 2)] }, { t: 'Ratio', i: [s('Ratio', ['Auto', '4:1', '8:1', '12:1', '20:1'])] }],
    tg: ['Steady volume'], acoes: ['Match volume'], vis: 'gr' },
  WAH: { n: 'Auto-wah', fam: 'drive', onde: 'livre', ic: 'M3 17h4q3 0 5-9 2 9 5 9h4M12 4v2.5',
    desc: 'A wah that moves by itself with how hard you pick.',
    sons: ['Funk', 'Quack', 'Fat', 'Reverse', 'Talk', 'Rocking'],
    main: [k('Sensitivity', 0, 10, 5, 2), k('Frequency', 150, 1500, 350, 0, 'Hz'), k('Resonance', 1, 12, 4, 2), k('Volume', 0, 10, 5, 2)],
    mais: [{ t: 'Sweep', i: [k('Range', 0.5, 4, 2.5, 2, 'oct'), s('Direction', ['Up', 'Down']), s('Type', ['Band-pass', 'Low-pass', 'High-pass', 'Vowel'])] }, { t: 'Feel', i: [k('Attack', 1, 100, 8, 0, 'ms'), k('Release', 20, 1000, 150, 0, 'ms')] }, { t: 'Output', i: [k('Mix', 0, 100, 100, 0, '%'), k('Color', 0, 100, 0, 0, '%')] }],
    tg: ['Steady volume'], vis: 'filtro' },
  OCT: { n: 'Octaver', fam: 'pitch', onde: 'livre', ic: 'M3 8q2.25-6 4.5 0t4.5 0 4.5 0 4.5 0M3 17q4.5-8 9 0t9 0',
    desc: 'Adds an octave below, above, or both.',
    modoN: 'Engine', modos: ['Classic', 'Modern'],
    sons: ['Classic low', 'Bass player', 'Twelve string', 'Organ', 'Violins', 'Wall'],
    main: [k('Octave down', 0, 100, 60, 0, '%'), k('Octave up', 0, 100, 0, 0, '%'), k('Dry', 0, 100, 80, 0, '%'), k('Attack', 0, 100, 0, 0)],
    mais: [{ t: 'Fine', i: [k('Detune', 0, 100, 0, 0, '%'), k('200 Hz nudge', 0, 10, 0, 1)] }] },
  OD: { n: 'Overdrive', fam: 'drive', onde: 'livre', ic: 'M2.5 12l3-6h4.5l4 12h4.5l3-6',
    desc: 'From edge of breakup to pedal distortion, fifteen circuits.',
    sonsN: 'Recipe', sons: ['Push a high-gain amp', 'Edge of breakup', 'Pick-driven blues', 'Amp-like crunch', 'Timeless classic', 'Boost without colour', 'Open studio drive', '70s rock', 'Grunge', 'Almost fuzz', 'Classic pedal distortion', 'Amp in a box', 'Modern metal', 'Swedish chainsaw', 'Bass with firm lows', 'Two stages for leads'],
    main: [k('Drive', 0, 10, 5, 2), k('Tone', 0, 10, 5, 2), k('Level', 0, 10, 5, 2), k('High cut', 1000, 20000, 12000, 0, 'Hz')],
    mais: [{ t: 'Circuit', i: [s('Mode', ['Smooth', 'Mid', 'Transparent', 'Classic', 'Hard clip', 'Tight', 'Mouse', 'Orange', 'Seventy', 'Blue', 'Open', 'Discrete', 'Natural', 'British', 'Metal']), s('Diodes', ["Mode's own", 'Silicon', 'Germanium', 'LED', 'Asymmetric', 'MOSFET', 'Schottky', 'No diodes'])] }, { t: 'Tone', i: [k('Brightness', 0, 10, 5, 2)] }],
    acoes: ['Match volume'] },
  NAM: { n: 'NAM Pedal', fam: 'drive', onde: 'livre', ic: 'M5 3.5h14a2 2 0 0 1 2 2v13a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-13a2 2 0 0 1 2-2zM6 12h2.2l1.8-4 3.2 8 2-4H18',
    desc: 'A captured pedal: pick a model, set drive and level.',
    sonsN: 'Model', sons: ['Brown Drive G6 T5', 'Green Overdrive 9 D3 T5 L5', 'Yellow Fuzz, full', 'Treble Booster, bright'],
    main: [k('Drive', 0, 10, 5, 2), k('Tone', 0, 10, 5, 2), k('Level', 0, 10, 5, 2), k('Blend', 0, 100, 100, 0, '%')],
    mais: [], acoes: ['Match volume'] },
  BOOST: { n: 'Boost', fam: 'drive', onde: 'livre', ic: 'M12 18V5M7 10l5-5 5 5M6 20.5h12',
    desc: 'More level into the amp, with four voices.',
    modoN: 'Voice', modos: ['Clean', 'Mid', 'Treble', 'Fat'], modo0: 1,
    main: [k('Level', 0, 24, 6, 1, 'dB'), k('Bass', 0, 10, 5, 2), k('Treble', 0, 10, 5, 2), k('Tight', 0, 10, 0, 2)],
    mais: [{ t: 'Character', i: [k('Color', 0, 10, 0, 2)] }] },
  EQ: { n: 'EQ', fam: 'dyn', onde: 'eq', ic: 'M6 4v3M6 11v9M12 4v9M12 17v3M18 4v1.5M18 9.5V20M4 9a2 2 0 1 0 4 0a2 2 0 1 0-4 0M10 15a2 2 0 1 0 4 0a2 2 0 1 0-4 0M16 7.5a2 2 0 1 0 4 0a2 2 0 1 0-4 0',
    desc: 'Seven bands and a level, in front, in the amp loop, or on everything.',
    sons: ['Flat', 'Solo', 'Body', 'No mud', 'Presence', 'Scooped', 'Soft'],
    main: ['100', '200', '400', '800', '1.6k', '3.2k', '6.4k', 'Level'].map((n, i) => k(n, -15, 15, [2, 0, -2, -1, 1, 2, 1, 0][i], 1, 'dB')),
    mais: [], tg: ['Exact', '10 bands'], vis: 'faders' },
  PEQ: { n: 'Param EQ', fam: 'dyn', onde: 'livre', ic: 'M3 16h4.5c2.2 0 2.7-8 4.5-8s2.3 8 4.5 8H21M3 20h18',
    desc: 'Four bands you can move, with cuts at both ends.',
    sons: ['Flat', 'No mud', 'Smooth', 'Solo', 'Scooped', 'Telephone'],
    main: [k('Bass', -15, 15, 0, 1, 'dB'), k('Mid', -15, 15, 0, 1, 'dB'), k('Mid 2', -15, 15, 0, 1, 'dB'), k('Treble', -15, 15, 0, 1, 'dB')],
    mais: [{ t: 'Cuts', i: [k('Low cut', 20, 400, 20, 0, 'Hz'), k('High cut', 2000, 20000, 20000, 0, 'Hz')] }, { t: 'Where', i: [k('Bass freq', 40, 500, 100, 0, 'Hz'), k('Mid freq', 150, 6000, 800, 0, 'Hz'), k('Mid 2 freq', 300, 8000, 2000, 0, 'Hz')] }, { t: 'Output', i: [k('Tilt', -6, 6, 0, 1, 'dB'), k('Level', -15, 15, 0, 1, 'dB')] }],
    tg: ['24 dB cuts'], acoes: ['Find harshness'], vis: 'curva' },
  PHASER: { n: 'Phaser', fam: 'mod', onde: 'livre', sync: 1, ic: 'M3 12q2.25-7 4.5 0t4.5 0 4.5 0 4.5 0M7.5 5v2.5M16.5 16.5V19',
    desc: 'Notches that sweep up and down, like the 70s pedals.',
    sons: ['70s', 'Slow and wide', 'Funk', 'Jet', 'Bubbles', 'Endless stairs'],
    main: [k('Rate', 0.05, 8, 0.6, 2, 'Hz'), k('Depth', 0, 100, 70, 0, '%'), k('Resonance', 0, 100, 30, 0, '%'), k('Center', 200, 2000, 600, 0, 'Hz')],
    mais: [{ t: 'Sweep', i: [s('Stages', ['4', '6', '8', '12']), s('Sweep', ['Modern', 'Classic', 'Vibrato', 'Endless up', 'Endless down'])] }, { t: 'Space', i: [k('Color', 0, 100, 50, 0, '%'), k('Width', 0, 100, 50, 0, '%')] }],
    tg: ['Steady volume'] },
  UNIVIBE: { n: 'Univibe', fam: 'mod', onde: 'livre', sync: 1, ic: 'M12 4a8 8 0 0 1 8 8M12 20a8 8 0 0 1-8-8M10 12a2 2 0 1 0 4 0a2 2 0 1 0-4 0',
    desc: 'The swirling, uneven throb of the late 60s.',
    modoN: 'Mode', modos: ['Chorus', 'Vibrato'],
    sons: ['Psychedelic', 'Fog', 'Heartbeat', 'Rotary', 'Shaky', 'Silk'],
    main: [k('Rate', 0.3, 10, 1.5, 2, 'Hz'), k('Intensity', 0, 100, 70, 0, '%'), k('Color', 0, 100, 50, 0, '%'), k('Volume', 0, 10, 5, 2)],
    mais: [{ t: 'Circuit', i: [s('Circuit', ['Original', 'Smooth'])] }, { t: 'Space', i: [k('Width', 0, 100, 50, 0, '%')] }],
    tg: ['Steady volume'] },
  CHO: { n: 'Chorus', fam: 'mod', onde: 'livre', sync: 1, ic: 'M3 9.5q3-6 6 0t6 0 6 0M3 16q3-6 6 0t6 0 6 0',
    desc: 'Doubles and widens the sound, from subtle to ensemble.',
    modoN: 'Mode', modos: ['Classic', 'Wide', 'Analog', 'Ensemble'], modo0: 1,
    sons: ['80s clean', 'Wide wall', 'Barely there', 'Twelve string', 'String ensemble', 'Underwater'],
    main: [k('Rate', 0.1, 5, 0.8, 2, 'Hz'), k('Depth', 0, 100, 35, 0, '%'), k('Mix', 0, 100, 40, 0, '%'), k('Color', 0, 100, 50, 0, '%')],
    mais: [{ t: 'Tone', i: [k('Low cut', 20, 800, 120, 0, 'Hz')] }],
    tg: ['Steady volume'] },
  TREM: { n: 'Tremolo', fam: 'mod', onde: 'livre', sync: 1, ic: 'M2.5 12l2-2 2 5 2-9 2 13 2-13 2 9 2-5 2 2 1 0',
    desc: 'The volume going up and down, from old amps to machine gun.',
    modoN: 'Wave', modos: ['Smooth', 'Triangle', 'Square'],
    sons: ['Old amp', 'Surf', 'Desert', 'Machine gun', 'Harmonic', 'Ping-pong', 'Breathing'],
    main: [k('Rate', 0.5, 12, 5, 2, 'Hz'), k('Depth', 0, 100, 50, 0, '%'), k('Symmetry', 0, 100, 50, 0, '%'), k('Dynamics', 0, 100, 0, 0, '%')],
    mais: [{ t: 'Circuit', i: [s('Mode', ['Normal', 'Panning', 'Harmonic', 'Tubes', 'Photocell'])] }],
    tg: ['Steady volume'] },
  SLICER: { n: 'Slicer', fam: 'mod', onde: 'livre', ic: 'M4.5 6v10M8.5 6v10M15.5 6v10M19.5 6v10M3 19.5h18',
    desc: 'Chops the sound into a rhythm you choose.',
    sons: ['Trance', 'Gallop', 'Machine', 'Swing', 'Tide', 'Shadow'],
    main: [k('Depth', 0, 100, 100, 0, '%'), k('Filter', 0, 100, 0, 0, '%'), k('Swing', 0, 100, 0, 0, '%'), k('Smooth', 0.5, 20, 3, 1, 'ms')],
    mais: [{ t: 'Rhythm', i: [s('Division', ['1/8', '1/4', '1/8 dot', '1/8 trip', '1/16', '1/16 trip']), s('Shape', ['Cut', 'Decay', 'Swell'])] }, { t: 'Space', i: [k('Stereo', 0, 100, 0, 0, '%'), k('Length', 10, 100, 100, 0, '%')] }],
    tg: ['Restart on pick', 'Steady volume'], vis: 'passos' },
  SYNTH: { n: 'Synth', fam: 'pitch', onde: 'frente', ic: 'M3 16V8h6v8h6V8h6v8',
    desc: 'Plays a synth with your guitar, one note or whole chords.',
    sons: ['Vapor', 'Aurora', 'Velvet', 'Glass', 'Choir', 'Nebula', 'Cathedral', 'Tides'], som0: 1,
    main: [k('Mix', 0, 100, 50, 0, '%'), k('Brightness', 0, 10, 5, 2), k('Space', 0, 10, 5, 2), k('Sustain', 0, 10, 0, 1)],
    mais: [{ t: 'Filter', i: [k('Filter', 0, 10, 6, 2), k('Resonance', 0, 10, 3, 2), k('Envelope', 0, 10, 5, 2)] }, { t: 'Shape', i: [k('Attack', 0, 10, 0, 2), k('Decay', 0, 10, 0, 2)] }, { t: 'Voices', i: [k('Sub', 0, 100, 0, 0, '%'), k('Detune', 0, 100, 0, 0, '%')] }],
    tg: ['Polyphonic', '24 dB'] },
  ARP: { n: 'Arpeggiator', fam: 'pitch', onde: 'livre', ic: 'M3 18.5h4v-4h4.5v-4H16v-4h5',
    desc: 'Plays the notes of your chord one after another, in time.',
    sons: ['Cascade', 'Music box', 'Stars', 'Pulse', 'Stadium', 'Cloud', 'Baroque', 'Dance', 'Serenade', 'Acid', 'Live bass', 'Console'],
    main: [k('Tone', 0, 10, 6, 2), k('Mix', 0, 100, 50, 0, '%'), k('Length', 10, 100, 80, 0, '%'), k('Swing', 0, 100, 0, 0, '%')],
    mais: [{ t: 'Pattern', i: [s('Division', ['Eighth notes', 'Sixteenth notes', 'Triplets', 'Quarter notes']), s('Pattern', ['Up', 'Down', 'Up and down', 'Random', 'Two octaves', 'Outside in', 'Inside out', 'Bass & notes']), s('Octaves', ['1 octave', '2 octaves', '3 octaves', '4 octaves'])] }, { t: 'Notes', i: [s('Notes', ['As played', 'Arranged chord']), s('Steps', ['8 steps', '4 steps', '6 steps', '12 steps', '16 steps'])] }, { t: 'Feel', i: [k('Humanize', 0, 100, 0, 0, '%'), k('Chance', 0, 100, 50, 0, '%'), k('Level', -40, 0, -10, 1, 'dB')] }],
    tg: ['Follow', 'DAW tempo'], vis: 'passos' },
  DEL: { n: 'Delay', fam: 'delay', onde: 'fim', sync: 1, ic: 'M4.5 4.5v15M10 7v10M15 9.2v5.6M19.5 10.8v2.4',
    desc: 'Repeats what you played, after a time you set or tap.',
    modoN: 'Type', modos: ['Tape', 'Analog', 'Digital', 'Reverse'],
    main: [k('Mix', 0, 100, 25, 0, '%'), k('Feedback', 0, 110, 35, 0, '%'), k('Time', 40, 3000, 380, 0, 'ms'), k('Tape', 0, 100, 35, 0, '%')],
    mais: [{ t: 'Tone', i: [k('Low cut', 20, 800, 100, 0, 'Hz'), k('High cut', 1000, 20000, 4000, 0, 'Hz')] }, { t: 'Space', i: [k('Width', 0, 100, 50, 0, '%'), k('Diffusion', 0, 100, 0, 0, '%'), k('Ducking', 0, 100, 0, 0, '%')] }, { t: 'Motion', i: [k('Modulation', 0, 100, 0, 0, '%'), k('Rate', 0.1, 5, 1.1, 1, 'Hz')] }, { t: 'Second head', i: [s('Head', ['Off', 'Dotted eighth', 'Triplet', 'Half', 'Golden']), k('Level', 0, 100, 70, 0, '%')] }],
    tg: ['Hold'] },
  REV: { n: 'Reverb', fam: 'rev', onde: 'fim', ic: 'M6.5 8.5a5 5 0 0 1 0 7M11 5.5a9.5 9.5 0 0 1 0 13M15.5 3a13.5 13.5 0 0 1 0 18M3.6 12h.01',
    desc: 'Puts the sound in a room, a hall, a spring or a sky.',
    modoN: 'Type', modos: ['Hall', 'Room', 'Ambient', 'Spring', 'Plate', 'Shimmer', 'Cathedral', 'Gated'],
    sons: ['Stage', 'Room', 'Beach', 'Plate', 'Sky', 'Stone', '80s gate'],
    main: [k('Size', 0, 100, 50, 0, '%'), k('Mix', 0, 100, 20, 0, '%'), k('Tone', 0, 100, 50, 0, '%'), k('Pre-delay', 0, 200, 0, 0, 'ms')],
    mais: [{ t: 'Space', i: [k('Width', 0, 100, 100, 0, '%'), k('Ducking', 0, 100, 0, 0, '%')] }, { t: 'Motion', i: [k('Modulation', 0, 100, 50, 0, '%'), k('Bass', 0, 100, 50, 0, '%')] }, { t: 'Second reverb', i: [s('Type', ['None', 'Hall', 'Room', 'Ambient', 'Spring', 'Plate', 'Shimmer', 'Cathedral', 'Gated'])] }],
    tg: ['Hold'] }
};
TD.SYNC = SYNC;

// Os três canais: um amp por canal (nomes de exemplo), com o acabamento da mini head de cada um.
TD.CANAIS = ['Clean', 'Crunch', 'Lead'];
TD.ACAB = ['creme', 'ouro', 'aco'];
TD.LAMP = ['#4aa8ff', '#ffa928', '#ff3b30'];
TD.NAMS = [
  ['Tweed Clean', 'Glass Clean, bright', 'Modern Clean', 'Warm Jazz Combo'],
  ['Brit 59', 'Brit 68, both channels', 'Tweed, cranked', 'Chime Crunch'],
  ['High Gain Lead', 'Modern Tight', 'Brown Lead', 'Solo Lead']
];
// Os botões do amp: o Gate é comum; os outros cinco são de cada canal.
TD.AMP = [k('Gate', -80, -20, -68, 1, 'dB'), k('Drive', 0, 10, 5.5, 2), k('Bass', 0, 10, 5, 2), k('Mid', 0, 10, 6, 2), k('Treble', 0, 10, 5, 2), k('Master', -40, 12, 0, 1, 'dB')];
TD.AMP0 = [[3.2, 5, 5, 6, 0], [5.5, 5, 6, 5, 0], [7.8, 4.5, 5.5, 6, -2]];   // Drive, Bass, Mid, Treble, Master de origem de cada canal
// O que hoje ficou sem porta no ecrã (estava no «AJUSTAR» do amp).
TD.AMPX = [k('Input', -24, 24, 0, 1, 'dB'), k('Tight', 20, 400, 20, 0, 'Hz')];
TD.GATE = [k('Release', 10, 500, 100, 0, 'ms'), k('Range', -90, 0, -70, 0, 'dB'), k('Hiss reduction', 0, 100, 60, 0, '%')];

TD.CABS = ['4x12 Closed', '2x12 Open back', '1x12 Tweed', '4x12 Dark'];
TD.CABK = [k('Low cut', 20, 400, 20, 0, 'Hz'), k('High cut', 2000, 20000, 20000, 0, 'Hz'), k('Speaker', 0, 100, 0, 0, '%'), k('Room', 0, 100, 0, 0, '%'), k('Doubler', 0, 100, 0, 0, '%')];
TD.OUTS = ['Console Pre Warm', 'Tape Machine 15 ips', 'Tube Leveler, gentle', 'Channel Strip, bright'];
TD.OUTK = [k('Drive', 0, 10, 6.5, 2), k('Mix', 0, 100, 100, 0, '%')];
TD.FAIXAS = [['Slow Blues in A', '2:30'], ['Funk Groove 100 bpm', '3:05'], ['Rock Ballad in G', '3:40'], ['Shuffle in E', '2:48']];

// Os patches com que as maquetes abrem (exemplos): o canal e os pedais ligados de cada um.
TD.PATCHES0 = [
  { n: 'Clean Chords', canal: 0, on: ['COMP', 'CHO', 'REV'] },
  { n: 'Crunch Riff', canal: 1, on: ['EQ', 'REV'] },
  { n: 'Lead Solo', canal: 2, on: ['NAM', 'EQ', 'DEL', 'REV'] },
  { n: 'Ambient Pad', canal: 0, on: ['COMP', 'OCT', 'CHO', 'DEL', 'REV'] }
];
})(window.TD);
