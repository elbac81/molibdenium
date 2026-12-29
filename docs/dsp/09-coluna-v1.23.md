# A coluna da v1.23 (29 dez 2026)

Porque foi a escolhida: depois dos dez pedais, era a peça com mais peso no som e menos trabalho. Era uma IR por canal, sem mais nada.

## O que se viu

- Os lançamentos do fim de 2026 (Helix Stadium 1.4 e 1.5, CorOS 4.1 e 4.2) trazem sobretudo mais modelos, mais efeitos e separação de músicas.
- O bloco de coluna dos processadores da Fractal tem um misturador de colunas, com o tipo de coluna a mudar a impedância que o amp vê
  ([Dyna-Cab](https://forum.fractalaudio.com/goto/post?id=2402216)). A impedância não se aplica aqui: um modelo NAM já a traz gravada.

## O que se fez

| Peça | De onde vem | O que é nosso |
| --- | --- | --- |
| Altifalante | Yeh, Bank e Karjalainen, *Nonlinear Modeling of a Guitar Loudspeaker Cabinet*, DAFx-08 ([diapositivos](https://ccrma.stanford.edu/~dtyeh/cabinet08/dafx08cabinet.pdf)): só distorce a sério em baixo, conforme o deslocamento do cone. Filtro de 2.ª ordem para deslocamento, curva, filtro inverso (FIR). Eles próprios dizem que o efeito é subtil | A curva (com um pouco de assimetria), a ressonância (85 Hz) e a força: não usámos o polinómio medido por eles |
| Sala | O método das imagens, de Allen e Berkley (1979), **de memória, sem abrir o artigo** | As medidas da sala (5,2 × 4,1 × 2,7 m), a absorção, a cauda |
| Dois microfones | Correlação cruzada, matéria de manual | Tudo o resto |
| Dobra | Sem fonte: como gravar a parte duas vezes | Tudo |

## Medido (48 kHz)

- Duas IR com 0,7 ms de diferença e a polaridade trocada: somadas a cru perdem 25 dB numa frequência; alinhadas, no máximo 0,7 dB.
- Altifalante a fundo: harmónicos a −6 dB aos 82 Hz tocados com força, −42 dB tocados baixo, −39 dB aos 330 Hz, −61 dB a 1 kHz.
- Sala a fundo: a primeira parede chega 1,2 ms depois do som direto, o volume sobe 0,2 dB, o lado fica 6 dB abaixo do meio.
- Dobra a fundo: a esquerda é a guitarra, sem tirar nem pôr; a direita anda de −8 a +9 cents. Ouvido em mono perde 3 dB.
