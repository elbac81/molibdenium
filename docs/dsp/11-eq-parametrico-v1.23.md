# O EQ paramétrico da v1.23 (29 dez 2026)

## O que se leu e o que deu

| Fonte | O que se trouxe |
| --- | --- |
| [Grachten, Deruty e Tanguy, 2018](https://arxiv.org/abs/1807.08636) | Achar uma ressonância: o espectro menos ele próprio alisado, só o que sobra. Os 15 profissionais do teste preferiram atenuar pouco (mediana de 0,19 em 1), por isso o corte é dinâmico a 50 % e não passa de 9 dB |
| [Wishnick, DAFx 2014](https://www.dafx14.fau.de/papers/dafx14_aaron_wishnick_time_varying_filters_for_.pdf) | O filtro de variáveis de estado aguenta mexer-se a cada amostra (provado e testado com 21 ouvintes). Já era o nosso desde a v1.03: serve para os sinos dinâmicos |
| [Neural DSP, guia de EQ](https://neuraldsp.com/articles/electric-guitar-eq-guide) | Os sítios: cortar abaixo de 70 Hz, lama a 250–500 Hz com −3 a −5 dB, clareza a 800 Hz, reduzir acima de 10 kHz |
| [Sound On Sound, EQ dinâmico](https://www.soundonsound.com/techniques/cubase-frequency-2s-dynamic-eq) | O costume: limiar, razão, ataque, libertação e ponto de partida por banda. Ficou num botão só (a dinâmica), com o limiar a seguir a guitarra |
| [Vicanek, 2016](https://www.vicanek.de/articles/BiquadFits.pdf) | Filtros que não se apertam junto aos 24 kHz. **Não se usou**: mudava o som dos presets que já existem, e a coluna corta quase tudo aí |

**Não abriram**: a página da Fractal e a da Nail The Mix (recusam leitura automática) e a da Guitar Player.

## Patentes

Uma pesquisa (não é um parecer) não encontrou nenhuma em vigor sobre isto; as mais próximas ([US4327250](https://patents.google.com/patent/US4327250A/en),
[US4899387](https://patents.google.com/patent/US4899387A/en), [US6405227](https://patents.google.com/patent/US6405227)) aparecem como expiradas e
tratam de altifalantes. Não se fez um supressor de ressonâncias que mexe no espectro todo, como os plugins comerciais: aqui há dois sinos
que se veem e se mexem. O código é nosso, sem marcas nem desenhos de ninguém.

## Como funciona o sino dinâmico

Um passa-banda no sítio do sino mede a força dessa zona (sobe em 6 ms, desce em 90) e compara-a com a média dos últimos 6 segundos, sem contar
as pausas. De 2 a 8 dB acima da média, o sino abre de nada a tudo. Não há limiar para acertar: tocar mais baixo dá o mesmo.

## Medido (48 kHz)

- O som e a curva desenhada diferem menos de 0,001 dB. Duas oitavas abaixo do corte: −24,1 dB (12 dB) e −48,2 dB (24 dB).
- Sino dinâmico de −9 dB a 3 kHz: a palhetada normal perde 0,1 dB, a áspera 9,0 dB; igual com a guitarra 20 dB mais baixa.
- Achar aspereza: posta a 2300 e a 4100 Hz num som sintético, achada a 2335 e 4172. Num som liso não põe nada.
- Sons prontos com a guitarra de referência e a sintética, limpas e com distorção: o volume muda menos de 1 dB; o Solo sobe 2,4 a 3,9 dB, de propósito.
- De origem, e com os botões que já existiam, o som é o da 1.22 (−240 dB de diferença).
