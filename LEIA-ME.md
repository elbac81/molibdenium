# Guitar for Idiots

Modelador de guitarra em C++/JUCE: plugin VST3 e aplicação autónoma. Antes chamava-se Bactone. Os nomes internos do código, a pasta do projeto e o tipo do estado guardado ainda dizem "Bactone", para os presets e os estados antigos continuarem a abrir. Os presets da pasta antiga (`Documentos\Bactone\Presets`) são copiados na primeira vez para `Documentos\Guitar for Idiots\Presets`.

## Arpejador (v0.6)

1. Liga **Arpejador** (fila ARPEJADOR). O texto ao lado diz "À escuta".
2. Toca o acorde **três vezes, a tempo**. A média dos dois intervalos dá o andamento (40 a 240 BPM).
3. O acorde é identificado no 1.º ataque: espera 100 ms (para fugir ao ruído da palheta) e analisa 150 ms.
4. O arpejo começa no tempo a seguir ao 3.º ataque e repete em ciclo.
5. Para mudar de acorde, toca o novo acorde uma vez: as notas trocam e o andamento mantém-se.
6. Desligar o Arpejador para as notas. Voltar a ligar mede o andamento de novo.

- **Padrão:** Sobe, Desce, ou Sobe e desce. **Divisão:** colcheias ou semicolcheias.
- **Som:** um sintetizador interno (botão **Arpejo** na fila Efeitos, que também passa pelo delay e pelo reverb) e notas MIDI no canal 1. Na aplicação autónoma, a saída MIDI escolhe-se em Options → Audio/MIDI Settings (por exemplo a loopMIDI Port, para outro programa).
- O arpejador ouve a guitarra tal como entra, antes dos efeitos, por isso o canal e a distorção não o confundem.

**Como funciona (algoritmos clássicos, escritos de raiz, sem bibliotecas nem tecnologia de terceiros):**
- **Ataques:** dois envelopes do volume, um rápido e um lento. Há um ataque quando o rápido sobe de repente acima do lento e acima de -40 dBFS.
- **Acorde:** janela de Hann e FFT de 16384 pontos (a do JUCE). Para cada nota da guitarra soma-se a energia da fundamental e dos harmónicos. Escolhe-se a nota mais forte, retiram-se do espetro os harmónicos dela e repete-se. Assim um harmónico não passa por uma nota que não foi tocada. As notas encontradas dão um chromagram (12 valores), comparado com modelos de acordes: maior, menor, 7, maj7, m7, sus2, sus4, dim e power chord (5). Ganha o que encaixa melhor, e o arpejo usa as notas do acorde da mais grave para a mais aguda, começando no baixo.

**Limitações:** acordes com notas soltas a mais, ou muito distorcidos, podem ser mal identificados. Se o arpejo sair com o acorde errado, toca-o outra vez de forma mais limpa.

## Modelos NAM (v0.4)

Cada canal (Clean, Crunch, Lead) pode ter o seu modelo **NAM** (Neural Amp Modeler): uma captura por rede neural de um amplificador ou pedal real. Há milhares de modelos gratuitos em https://www.tone3000.com (antes ToneHunt). Escolhe os que dizem "amp" ou "head", sem coluna, e deixa a Cabine ligada com uma IR. Se o modelo já inclui a coluna ("full rig"), desliga a Cabine.

- Na fila **MODELO NAM DO CANAL**, o botão "Carregar .nam..." aplica o modelo ao canal que estiver escolhido. Trocar de canal (no ecrã ou com CC 20/21) troca de modelo.
- Com um modelo, o botão **Gain** passa a ser o nível que entra no modelo (5 = 0 dB, de -12 a +12 dB). O som de saída é normalizado pela loudness do modelo, como no plugin oficial.
- Um canal sem modelo usa o pré-amp interno.
- Os modelos são treinados a 48 kHz. Usa a placa de som a 48 kHz; noutra taxa aparece um aviso.
- Os caminhos dos modelos ficam guardados no estado e nos presets.
- No fim da cadeia há um limitador de proteção: abaixo de -1 dB não mexe, e a saída nunca passa de 0 dBFS.

O motor é o NeuralAmpModelerCore v0.6.0 (licença MIT), descarregado do GitHub na primeira configuração.

## Som (v0.3)

- **Pedais:** Noise Gate (Limiar) → Boost (Nível, com menos graves e mais médios, ao estilo de um overdrive verde).
- **Amp:** três canais, **Clean**, **Crunch** e **Lead**. Entrada → filtro de aperto → pré-amp com saturação assimétrica, sobreamostrado 4x → Graves / Médios / Agudos → Master. Os botões são partilhados pelos três canais. A troca de canal faz-se com rampa, sem estalos.
  - Clean: até 25 dB de ganho, quase simétrico.
  - Crunch: até 45 dB, o som das versões anteriores.
  - Lead: 10 a 60 dB, graves mais apertados e dois andares de saturação.
- **Cabine:** IR carregada de um ficheiro `.wav`, ou cabine simulada (uma 4x12 aproximada por filtros) quando não há IR. O volume da IR é ajustado à energia da cabine simulada, por isso trocar de cabine não dá saltos de volume. O caminho da IR fica guardado no estado e nos presets.
- **Efeitos:** Delay (Tempo, Repetições, Mistura; as repetições escurecem e continuam a desvanecer ao desligar) → Reverb estéreo (Sala, Mistura).

O nível do pré-amp é compensado: rodar o Gain muda o carácter, não tanto o volume.

A guitarra entra pelo canal 1 da placa de som. A saída é estéreo, com o mesmo sinal nos dois lados.

## Compilar

É preciso o Visual Studio 2022 (ou as Build Tools) com C++, e o CMake. Depois, duplo clique em `compilar.bat`. Na primeira vez, o JUCE é descarregado do GitHub.

**ASIO:** para a aplicação autónoma ter ASIO (menos latência, por exemplo com o Focusrite USB ASIO), o ASIO SDK da Steinberg tem de estar em `externo\asiosdk` (a pasta que contém `common\iasiodrv.h`). Descarrega-se em https://www.steinberg.net/asiosdk. Não vai para o git, porque a licença da Steinberg não deixa redistribuí-lo. Sem ele, o programa compila na mesma, mas sem ASIO; ao configurar, o CMake diz se o encontrou ("Bactone: ASIO ativado").

- Aplicação: `build\Bactone_artefacts\Release\Standalone\Guitar for Idiots.exe`
- Plugin: `build\Bactone_artefacts\Release\VST3\Guitar for Idiots.vst3`. Para um anfitrião de plugins (por exemplo o Studio One) o encontrar, copiar para `C:\Program Files\Common Files\VST3`. O Rabea não carrega plugins.

Na aplicação autónoma, a entrada de áudio começa silenciada para evitar microfonia. Para a ligar, abre Options → Audio/MIDI Settings, escolhe a placa de som e desmarca "Mute audio input".

## Presets

A lista de presets e o botão Guardar estão no topo da janela. Os presets ficam em `Documentos\Guitar for Idiots\Presets`, um ficheiro `.bactone` cada. Na primeira vez são criados três presets de fábrica: Clean Brilhante, Crunch Classico e Lead com Delay.

## MIDI

Usa os mesmos CC que o Rabea (ver [Source/MidiMap.h](Source/MidiMap.h)), em qualquer canal:

| CC | Função |
|---|---|
| 20 / 21 | Canal anterior / seguinte (Clean, Crunch, Lead; não dá a volta) |
| 22 / 23 | Boost ligado / desligado (no Rabea é o Overdrive) |
| 26 / 27 | Delay ligado / desligado |
| 82, 83, 85 | Graves, Médios, Agudos (faders 1 a 3 do MiniLab) |
| 74 | Gain (rotativo 1) |
| 93 / 18 | Mistura / Repetições do delay (rotativos 5 e 6) |

Ainda sem efeito: CC 24/25 (Octaver), CC 17 (fader 4), os pads e o pedal de expressão. Na aplicação autónoma, os dispositivos MIDI escolhem-se em Options → Audio/MIDI Settings.

## Teste automático

Depois de compilar: `build\Release\BactoneTeste.exe`. Passa uma nota sintética pela cadeia toda e verifica que não há NaN, silêncio nem saturação da saída, que o volume não salta com o Gain nem entre canais, que as caudas do delay e do reverb se comportam bem, e testa o MIDI, os presets e a IR.

## Próximos passos

- Botões próprios para cada canal (Gain e EQ separados no Clean, Crunch e Lead)
- Mais pedais: octaver e fuzz (para os CC 24/25 e os pads ficarem com efeito), chorus
- Pedal de expressão no Master
- Afinador
