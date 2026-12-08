# Tone Draw — Comparar o amp nativo com um NAM, e frases de escuta

3 dez 2026

Duas ferramentas do `BactoneTeste` para afinar o amp nativo (`docs/dsp/05-amp-nativo.md`). Correm à mão,
não entram nos testes normais (só as contas delas têm testes rápidos, «comparar amps: …» e «escuta: …»). O
código está em `Testes/ComparaAmp.h` e só usa a API pública do amp nativo (`ampnativo::Amp`) e do `NamModel`:
continua a servir quando o circuito mudar.

Os modelos NAM e as IR são do utilizador: estas ferramentas leem-nos do disco, nunca os copiam para o
repositório nem os juntam aos relatórios (o relatório só diz o nome do ficheiro).

## `--compara-nam`: o nativo contra um modelo NAM

```
BactoneTeste --compara-nam modelo.nam --canal clean|crunch|lead
             [--ir ir.wav] [--ir-nativo ir.wav] [--ganho-nam dB]
             [--botoes drive=6,graves=4,...] [--afinar] [--saida pasta]
```

No PC (PowerShell, na pasta do projeto, depois de compilar):

```powershell
.\build\Release\BactoneTeste.exe --compara-nam "$env:USERPROFILE\Documents\Tonedraw\NAM\O meu crunch.nam" `
    --canal crunch --ir "$env:USERPROFILE\Documents\Tonedraw\IR\A minha 2x12.wav" --afinar --saida comparacoes
```

(os caminhos são um exemplo: usa os de onde estão os modelos e as IR). Escreve
`comparacoes\comparacao-<modelo>-<canal>.md` e mostra o progresso no terminal. Sem `--afinar` leva uns
segundos; com `--afinar`, 2 a 3 minutos (cerca de 230 avaliações do amp nativo a 4x).

- **O NAM** recebe a entrada tal como está (o Gain a 5, 0 dB); `--ganho-nam -3` dá-lhe 3 dB a menos, como
  o Gain do canal.
- **O nativo** usa os botões de origem (Drive 4, o resto a 5) ou os de `--botoes` (também com os nomes em
  inglês: `gain`, `bass`, `mid`, `treble`, `presence`, `depth`, `power`), sempre a 4x.
- **A IR**: `--ir` põe-na nos dois (para um NAM só de amp, que precisa de coluna); `--ir-nativo` só no
  nativo (para uma captura com a coluna, «full rig»). Sem IR compara-se o amp sozinho.

### O que mede

Os dois recebem o mesmo sinal: uma sequência de senos e uma nota, com silêncios entre eles (`fazBateria`).

| Medida | Como | No relatório |
| --- | --- | --- |
| Resposta de frequência | um seno a -40 dBFS em cada centro de terço de oitava de 40 Hz a 12,5 kHz (26 bandas), o ganho da fundamental (Goertzel, janela com um número inteiro de ciclos) | dB em relação à média de cada um: a forma, sem o volume |
| Harmónicos | senos de 110, 220 e 440 Hz a -30, -18 e -6 dBFS; o 2.º ao 5.º em dBc (piso -80) e a THD | os quatro de cada um, lado a lado |
| Compressão | seno de 220 Hz de -50 a 0 dBFS, de 5 em 5 dB; o RMS da saída | as duas curvas alinhadas a -20 dBFS e a inclinação (1 = linear, 0 = já não sobe) |
| Ataque | uma nota de 110 Hz dedilhada (a guitarra sintética, picos a -6 dBFS); RMS em janelas de 10 ms durante 1,5 s | dB abaixo do pico em 0, 10, 20, 50 … 1490 ms |

A **distância** de cada medida é o RMS das diferenças, em dB, sem o volume: a resposta tira a média das
diferenças, a compressão alinha-se a -20 dBFS, os harmónicos são em dBc e a envolvente é relativa ao pico. A
**total** é a média pesada (resposta 1, harmónicos 0,5, compressão 1, ataque 0,5): 0 seria igual nestas
medidas; abaixo de ~2 dB já é parecido. O volume vai à parte: «o Master do nativo sobe/desce N dB».

### `--afinar`

Procura os sete botões do canal (Drive, Graves, Médios, Agudos, Presença, Ressonância, Potência, de 0 a 10)
que tornam a distância total mais pequena: primeiro o Drive de 0 a 10 com o resto como veio, depois
Nelder-Mead nos sete a partir do melhor (simplex com passo 2, até 220 avaliações, os pontos fora de 0..10
avaliam-se na borda com uma penalização). É determinístico: a mesma linha dá sempre o mesmo resultado. Junta
ao relatório a secção «Afinado» com os mesmos quadros e a linha para repetir (`--botoes drive=…`). **Não muda
o código**: os valores servem para acertar os de origem dos canais ou para ver o que o circuito não consegue
(se mesmo afinado a resposta ou a compressão ficam longe, o que falta é do circuito, não dos botões).

Limites: os senos e uma nota não são uma guitarra a tocar (a intermodulação dos acordes não entra); um NAM
de alto ganho com ruído dá harmónicos difíceis de comparar; a procura acha um mínimo local.

## `--escuta`: frases para comparar de ouvido

```
BactoneTeste --escuta [--saida pasta] [--di ficheiro.wav] [--nam modelo.nam] [--ganho-nam dB]
                      [--ir ir.wav] [--botoes drive=6,...]
```

```powershell
.\build\Release\BactoneTeste.exe --escuta --saida escuta-0.42 --ir "$env:USERPROFILE\Documents\Tonedraw\IR\A minha 2x12.wav"
```

Grava na pasta (por omissão `escuta`) cinco frases fixas, feitas com a guitarra sintética dos testes
(Karplus-Strong; as notas com vibrato e bend com o atraso a variar), por cada canal do amp nativo:

| Ficheiro | O que testa |
| --- | --- |
| `<canal>-acordes-abertos.wav` | Mi, Lá, Ré, Sol, Dó e Mi tocados para baixo: a limpeza com várias notas (intermodulação), o brilho, o corpo |
| `<canal>-power-chords.wav` | power chords em Mi, Lá e Sol abafados com a palma (colcheias a 140) e um aberto: o aperto dos graves, o sag |
| `<canal>-notas-agudas-vibrato.wav` | Mi5 a Mi6 com vibrato: a aspereza dos agudos, o aliasing (notas fora do tom a mexer ao contrário), o sustain |
| `<canal>-frase-lead.wav` | Lá menor pentatónico: notas rápidas, um bend de um tom com vibrato e uma nota longa: articulação e compressão |
| `<canal>-ataque-forte.wav` | um acorde atacado com força (picos a -3 dBFS) a soar até morrer: o bias shift e onde a distorção limpa |

`<canal>` é `clean`, `crunch` ou `lead`; com `--nam` junta `nam-<frase>.wav`; os `di-<frase>.wav` são a
entrada (para passar por outro programa). Com `--di`, em vez das frases usa essa DI: `clean-di.wav`,
`crunch-di.wav`, `lead-di.wav` (e `nam-di.wav`). Todos em WAV 48 kHz, 24 bits, mono; os do amp ao mesmo
volume (-23 dB com a ponderação K, como os LUFS), para comparar o som e não o volume. As frases e os nomes
não mudam de versão para versão: guarda-se a pasta de cada versão e compara-se com a seguinte. O terminal
diz o pico de cada ficheiro (avisa se cortar). A pasta leva um `LEIA-ME.txt` com o que cada frase testa, os
botões e a IR usados.

## Ver também

`08-regua-amp.md`: a régua do amp nativo (`BactoneTeste --amp-regua`). Diz, entre outras coisas, o
`--ganho-nam` certo para um modelo que traga o nível da captura (`input_level_dbu`), para o NAM e o nativo
verem a mesma guitarra em volts.
