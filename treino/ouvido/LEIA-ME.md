# O ouvido do Synth polifónico (v1.26)

A rede do `Source/OuvidoCordas.cpp`: que notas soam na guitarra, em acordes também, de 11 em 11 ms. 19 426 pesos (v1.28; a da v1.26 tinha 17 442).

- **Dados**: GuitarSet, de Q. Xi, R. Bittner, J. Pauwels, X. Ye e J. P. Bello (ISMIR 2018), **CC BY 4.0**, https://zenodo.org/records/3371780. Não vão para o git.
- **Passos**: descarregar `annotation.zip` e `audio_mono-pickup_mix.zip` para `an/` e `mix/`; `feat.py`; `train.py 1300 16000`; `exporta.py p.pkl`. Python com
  jax, optax, numpy e scipy.
- **Resultado** no guitarrista 05, que ela nunca ouviu (limiar 0,4 nos acordes de três notas ou mais): 94 % das notas certas, 90 % de precisão. Todas as
  tramas, limiar 0,6: F 0,878.
- O que se experimentou antes, com 54 acordes sintéticos: filtros estreitos e regras, 44 % certas; decompor o espetro em notas (NNLS) e regras, 84 % certas e 34 % a
  mais. As gravações do utilizador só serviram para ouvir e ver, não entraram no treino.

## A rede da v1.28 (mais rápida)

- `feat.py`, depois `feat2.py` (a janela de 21 ms e a idade de cada nota, `X3.npy` e `I.npy`), `train2.py 900 9000 6 q6.pkl` (5 minutos em 4 núcleos), `exporta.py q6.pkl`.
- Mais uma janela de 21 ms (agora e há uma trama) e a de 43 ms há uma trama; a nota pede-se 6 ms depois do ataque (eram 18), e o que fica no meio não conta.
- `ev.py` mede nota a nota no guitarrista 05, com as regras do `SintePoli`: o atraso, as apanhadas e as a mais. Treinar 24 000 passos não deu melhor do que 9 000.
