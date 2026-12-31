# O peso no CPU (v1.23, 29/12/2026)

## O que gasta

Medido no Xeon a 2,1 GHz da sessão (motor sem AVX2, 48 kHz; em % de um núcleo):

- Pedais: leves. O mais pesado é o Octaver (~2,6 %), depois o Univibe (~1,7 %).
- Modelos NAM: um A2 Full ~4,5 % a 1x, o dobro a 2x, quatro vezes a 4x. O Lite 0,87 % (5,2 vezes menos).
- Um rig com amp a 4x, pedal NAM e dois outboards: ~37 % (soma dos custos). Tudo em Lite a 1x: ~9 %.
- Janela: pintar o Palco inteiro 23 ms (só ao mudar o que se vê), a atualização normal 0,07 ms, um mosaico 0,13 ms.
- Latência do programa: 0 a 1x, 0,83 ms com sobreamostragem a 48 kHz.

## Aliasing em cada degrau (seno de 2994 Hz, dB contra o total)

| | 1x | 2x |
|---|---|---|
| A2 Full | -33 a -41 | -46 a -60 |
| A2 Lite | -31 a -37 | -47 a -55 |

Os pesos do A2 dos testes são inventados: servem para comparar degraus, não para dizer como soa um amp verdadeiro. O Lite a 2x fica com
menos aliasing do que o Full a 1x e gasta menos de metade: por isso o 1x é o último degrau.

## O que ficou

Ver `ajustaAoPc`, `verificaCarga`, `degrauAbaixo` e `degrauAcima` no `PluginProcessor.cpp`.

## O que se estudou e ficou de fora

- **Dividir as fases da sobreamostragem por vários núcleos**: experiência à parte (120 us de trabalho em blocos de 64 amostras). Com o PC livre
  não se ganhou nada nesse tamanho; com 4 programas a ocupar os 4 núcleos, 1 % dos blocos passou de 0,13 ms para 4,6 ms (o bloco dura 1,33). Dava estalos.
- **Podar os modelos** (Sato e Silverstein, DAFx26, arXiv 2607.10086): 90 % dos pesos fora, mas é preciso treinar cada modelo de novo.
- **Ativações mais suaves** (Sato e Smith, arXiv 2505.04082) e **afinar o modelo contra o aliasing** (Carson, Wright e Bilbao, arXiv
  2505.11375; melhor do que 2x, dizem os autores): também pedem treino. Serve se um dia houver modelos nossos.
- **Modelos que encolhem** (arXiv 2511.07470): é o que os A2 já trazem (Full e Lite).

Por medir: um PC lento a sério (os valores de um processador sem AVX2 são estimativas).

## Os picos (30/12/2026)

A média por bloco não chega: conta-se também o bloco pior (`BactoneTeste --picos`, blocos de 64, cada um o mais rápido de cinco corridas). Todos
os pedais ficavam em 1 a 3 % do bloco, menos o Octaver (17,8 %) e o Arpeggiator (59 % na primeira versão da 1.25). A causa eram transformadas de
Fourier (a do JUCE, sem IPP nem vDSP, usa um motor lento) e procuras feitas de uma vez. Regra para código novo: nada acima de ~50 us seguidos.

## O motor sem AVX2 (30/12/2026)

- Em SSE2, repetir um peso pelas quatro vias custa uma carga e uma baralhada por peso. Com os pesos já repetidos na memória (quatro vezes maior,
  ~200 KB num A2 Full) a convolução gasta 14 a 17 % menos tempo neste Xeon, e o modelo inteiro 8 a 9 % (A2 Full 5,0 -> 4,6 %; A1 Standard 6,6 -> 6,1 %). As contas são as mesmas, na mesma ordem.
- **Convolução à Winograd** (F(2,3) no tempo, duas saídas à distância da dilatação): só serve nas camadas com a dilatação menor do que o bloco e
  maior do que o vetor (17 e 41 no A2, com blocos de 64). Estimado em ~8 % do modelo; não paga a complicação.
- **O amp num núcleo e o outboard noutro**: estão em série, por isso só em cadeia, com mais um bloco de latência. Ficou de fora, com a experiência de
  cima (os picos de quando o PC está ocupado).
