# O Compressor da v1.23 (29 dez 2026)

## O panorama

Os pedais e plugins de topo dividem-se em quatro famílias: ótico, FET, VCA e OTA ([Guitar World](https://www.guitarworld.com/features/best-compressor-pedals-for-guitarists),
[Guitar Center](https://www.guitarcenter.com/riffs/buying-guides/amplifiers--effects/compressor-pedal-buying-guide)), e há um de várias bandas, o
[Boss CP-1X](https://www.boss.info/US/products/cp-1x), que dá sustain sem mexer no timbre. O nosso só tinha uma, a limpa (a do VCA). Já tinha o
resto do que eles têm: mistura em paralelo, razão, filtro do detetor, tom, medidor e volume igualado.

## O que se fez

| Modo | De onde vem | O que é nosso |
| --- | --- | --- |
| Ótico | [Simionato e Fasciani, 2024](https://arxiv.org/abs/2408.12549), sobre o LA-2A: ataque médio de 10 ms, libertação em dois tempos (0,06 s e depois 0,5 a 5 s), mais lenta quanto mais e há mais tempo se comprime | As equações: metade da redução larga-se logo, a outra é uma «armadilha» que enche enquanto há luz. Eles usam uma rede neuronal; esta conta é muito mais leve |
| FET | De memória (o ataque muito rápido do 1176); as pesquisas não deram os números | Tudo |
| Clássico | Só o esquema geral, pelo resumo da análise do Dyna Comp na pesquisa (amplificador OTA, detetor à saída) | Os tempos, a curva e o tom |
| Bandas | A ideia do CP-1X. Cortes Linkwitz-Riley, matéria de manual | Os cortes, os níveis de cada faixa, e um quarto da redução comum às três |

**Ficaram por ler**, porque a rede não deixou: a análise do Dyna Comp (electrosmash.com), *Parameter Automation in a Dynamic Range Compressor*
(Giannoulis, Massberg e Reiss) e o artigo dos óticos do DAFx de 2023. Nenhum modo é a cópia de um aparelho.

## Medido (48 kHz)

- Volume ao ligar, com a guitarra sintética e todo o Sustain: Ótico −0,7 a +2,3 dB, FET −0,8 a +0,4, Clássico −0,9 a +0,3, Bandas −1,0 a +1,5.
- As diferenças de força entre as notas, numa guitarra gravada (3,3 dB sem pedal), com o Sustain a 8: 0,9 a 1,4 dB, conforme o modo.
- Ótico: 0,12, 0,6 e 2 s depois de uma nota curta restam 23, 4 e 0 % da redução; depois de seis segundos a comprimir, 58, 42 e 24 %.
- O ataque contra a nota assente (energia dos primeiros 6 ms): FET +1,6 dB, Ótico +6,8 dB, Clássico +9,2 dB.
- Um bordão forte por cima de uma nota aguda baixa-a 16 dB no Limpo e 2 dB nas Bandas.
- Harmónicos juntos a 82 Hz: Limpo −139 dB, Bandas −133, Ótico −41, Clássico −39, FET −38.
