# Bactone

Modelador de guitarra em C++/JUCE: plugin VST3 e aplicação autónoma.

## Som (v0.2)

- **Pedais:** Noise Gate (Limiar) → Boost (Nível, com menos graves e mais médios, ao estilo de um overdrive verde).
- **Amp:** Entrada → filtro de aperto (100 Hz) → pré-amp com saturação assimétrica, sobreamostrado 4x → Graves / Médios / Agudos → cabine simulada (4x12 aproximada por filtros) → Master.
- **Efeitos:** Delay (Tempo, Repetições, Mistura; as repetições escurecem e continuam a desvanecer ao desligar) → Reverb estéreo (Sala, Mistura).

O nível do pré-amp é compensado: rodar o Gain muda o carácter, não tanto o volume.

A guitarra entra pelo canal 1 da placa de som. A saída é estéreo, com o mesmo sinal nos dois lados.

## Compilar

É preciso o Visual Studio 2022 (ou as Build Tools) com C++, e o CMake. Depois, duplo clique em `compilar.bat`. Na primeira vez, o JUCE é descarregado do GitHub.

- Aplicação: `build\Bactone_artefacts\Release\Standalone\Bactone.exe`
- Plugin: `build\Bactone_artefacts\Release\VST3\Bactone.vst3`. Para o Rabea o ver, copiar para `C:\Program Files\Common Files\VST3`.

Na aplicação autónoma, a entrada de áudio começa silenciada para evitar microfonia. Para a ligar, abre Options → Audio/MIDI Settings, escolhe a placa de som e desmarca "Mute audio input".

## Teste automático

Depois de compilar: `build\Release\BactoneTeste.exe`. Passa uma nota sintética pela cadeia toda e verifica que não há NaN, silêncio nem saturação da saída, que o volume não salta com o Gain e que as caudas do delay e do reverb se comportam bem.

## Próximos passos

- Cabine por resposta de impulso (carregar ficheiros .wav de IR)
- Vários amplificadores (clean, crunch, lead)
- Mais pedais: fuzz, chorus
- Presets e controlo por MIDI
