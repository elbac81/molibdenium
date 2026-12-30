# O ouvido do Synth polifónico (v1.26)

A rede do `Source/OuvidoCordas.cpp`: que notas soam na guitarra, em acordes também, de 11 em 11 ms. 17 442 pesos.

- **Dados**: GuitarSet, de Q. Xi, R. Bittner, J. Pauwels, X. Ye e J. P. Bello (ISMIR 2018), **CC BY 4.0**, https://zenodo.org/records/3371780. Não vão para o git.
- **Passos**: descarregar `annotation.zip` e `audio_mono-pickup_mix.zip` para `an/` e `mix/`; `feat.py`; `train.py 1300 16000`; `exporta.py p.pkl`. Python com
  jax, optax, numpy e scipy.
- **Resultado** no guitarrista 05, que ela nunca ouviu (limiar 0,4 nos acordes de três notas ou mais): 94 % das notas certas, 90 % de precisão. Todas as
  tramas, limiar 0,6: F 0,878.
- O que se experimentou antes, com 54 acordes sintéticos: filtros estreitos e regras, 44 % certas; decompor o espetro em notas (NNLS) e regras, 84 % certas e 34 % a
  mais. As gravações do utilizador só serviram para ouvir e ver, não entraram no treino.
