# Os artigos da v1.23 (29 dez 2026)

O que se leu, o que se tirou de lá, e o que é nosso. Não se copiou código de ninguém: só equações, valores medidos e ideias publicadas.

## Usados

| Fonte | O que se tirou | Onde está |
| --- | --- | --- |
| Eichas, Fink, Holters e Zölzer, *Physical Modeling of the MXR Phase 90 Guitar Effect Pedal*, DAFx-14 ([PDF](https://dafx14.fau.de/papers/dafx14_felix_eichas_physical_modeling_of_the_.pdf)) | Cada andar corta em 1/(2π·(R∥R_JFET)·C); a condutância do JFET anda com a tensão, logo o varrimento é direito em **hertz**, não em oitavas. As curvas medidas (figuras 7 e 8): o vale de cima entre ~0,5 e ~2,9 kHz, mais tempo a descer do que a subir | Phaser, modo Clássico (`Phaser::voltaClassica`) |
| Esqueda, Välimäki e Parker, *Barberpole Phasing and Flanging Illusions*, DAFx-15 ([PDF](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf)) | Vales em cadeia, espaçados por igual em oitavas, que andam todos para o mesmo lado e nascem e morrem nas pontas com a profundidade em cosseno; ao dar a volta, o estado de cada filtro passa ao vizinho. Soa melhor abaixo de 0,3 Hz | Phaser, Sobe e Desce sem fim |
| Levien, *A matrix approach to the Moog ladder filter* ([PDF](https://levien.com/ladder.pdf)), que traz as equações de Huovilainen (DAFx-04) | Quatro polos seguidos com tanh e a realimentação do último para o primeiro | Sintetizador, 24 dB (a resolução é nossa: laço sem atraso, trapezoidal) |
| Szabo, *How to Emulate the Super Saw* (KTH, 2010), só pelos valores de [uma transcrição em SuperCollider](https://gist.github.com/audionerd/fe50790b7601cba65ddd855caffb05ad) | O afastamento das sete serras, a curva do botão de desafinar, os volumes do centro e dos lados, o passa-alto na nota | Sintetizador, Supersaw |
| Esqueda, Lähdeoja e Välimäki, *Algorithms for Guitar-Driven Synthesis: Application to an Augmented Guitar*, SMC 2018 ([PDF](https://zenodo.org/records/1422641/files/smc_2018_063.pdf)) | Suboitava com limiares que seguem o volume. O nosso Clássico já fazia o equivalente: nada mudou | (Octaver) |

## Por ler

- O Phase 90 de 2024 (DAFx24), o phaser de caixa cinzenta (Kiiski e outros, DAFx-16) e a comparação de modelos do filtro em escada (DAFx26): o
  dafx.de não abre a partir da nuvem.
- A própria tese do Szabo (o endereço da KTH devolve outra página).

## Nossos, sem artigo

Os volumes de cada modo do Phaser, a Desafinação e o Ataque do Octaver, os quatro volumes do Slicer e tudo o que entrou no Looper: acertados por
medida (`BactoneTeste --artigos`), por ouvir com guitarra.

## Medido (48 kHz)

- Phaser Clássico: o vale de cima a 566 Hz no fundo da volta, 2016 a meio da subida, 2851 no cimo. Sem fim: num quinto de volta os vales andam
  +5 e −5 doze-avos de oitava, como nas contas (4,5).
- Sintetizador: em duas oitavas acima do corte, 24 dB com o filtro de antes e 46 com o de escada. Supersaw 1,3 a 1,6 dB abaixo da serra.
- Octaver a 10 cents: as duas vozes vão de +2,4 a −16,3 dB.
