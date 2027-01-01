// A geometria comum aos três amps (px de um amp de 700 x 206). É a mesma nos três, para os botões, os canais e o
// nome do modelo não mudarem de sítio quando se troca de canal: só muda o que o amp veste.
(function (r) {
  r.AMP_GEO = {
    w: 700, h: 206,
    corpo: [0, 14, 700, 182],            // x, y, largura, altura da caixa
    cima: [9, 23, 682, 65],              // a frente de cima (pano, grelha)
    painel: [9, 92, 682, 95],            // o painel dos botões
    placa: [196, 38, 308, 35],           // a placa com o nome do modelo (toca-se para abrir a lista)
    setaE: [152, 39, 34, 34], setaD: [514, 39, 34, 34], ajustes: [642, 39, 34, 34],
    jack: [38, 130],
    canais: [[88, 126], [136, 126], [184, 126]],   // centros dos três botões de canal (40 x 24)
    botoes: [[254, 130, 40], [324, 130, 50], [394, 130, 44], [464, 130, 44], [534, 130, 44], [604, 130, 50]],   // centro e diâmetro
    nomes: ['GATE', 'DRIVE', 'BASS', 'MID', 'TREBLE', 'MASTER'],
    rotulo: 166, valor: 179,             // y do nome gravado e do valor (vivo)
    joia: [664, 130],
    // as colunas (190 x 204): a caixa, o pano e onde ficam os altifalantes
    col: { w: 190, h: 204, corpo: [0, 0, 190, 194], pano: [13, 13, 164, 168] }
  };
})(typeof window !== 'undefined' ? window : globalThis);
