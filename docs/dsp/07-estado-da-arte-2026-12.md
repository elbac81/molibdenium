# Estado da arte, pedal a pedal (25/12/2026)

Pedido do utilizador: «procura a informação do material topo de gama e põe igual na minha cena», em todos os pedais, e também o leitor
de NAM («NAMs com o máximo de qualidade possível, menos ruído»). Isto é o levantamento: o que cada referência tem, o que o Tonedraw tem
hoje (visto no código, v1.11) e o que vale a pena trazer. Ainda nada disto está feito.

De onde vem a informação: páginas dos fabricantes e análises (dizem que funções há, não como soam) e artigos científicos (dizem como é
feito, com medidas). Só o artigo do Uni-Vibe se conseguiu abrir inteiro; os do Phase 90 e do compressor (dafx.de) recusaram a ligação a
partir da sessão na nuvem e ficam por ler.

Regra de sempre: trazer o som e as funções, com código e algoritmos livres. Antes de fazer cada um, ver as patentes (como se fez no
gate e no octaver) e não usar nomes nem desenhos das marcas.

## Onde o Tonedraw está mais atrasado

| Pedal | Última vez que levou trabalho | Hoje | Referência de topo | Distância |
|---|---|---|---|---|
| Looper | v0.10 (a onda no ecrã na v0.83) | mono, 60 s, desfaz 1 camada, meia velocidade | 6 pistas estéreo, acerto ao compasso, efeitos por pista, memória (Boss RC-600) | grande |
| Delay | v0.63 | 1 máquina (fita, 2 cabeças), até 2 s | 12 máquinas: fita, analógico (BBD), digital, reverso, multi-toques… e 2 ao mesmo tempo (Strymon TimeLine) | grande |
| Reverb | v0.95 (Shimmer na v1.08) | 6 modos | 12 modos, dois ao mesmo tempo, respostas a impulso (Strymon BigSky MX) | média |
| Slicer | v1.08 | 6 padrões, 3 formas | 88 padrões, 7 modos estéreo, ataque e duração do passo (Boss SL-2) | média |
| Univibe | v1.11 | 4 andares, lâmpada modelada | o circuito medido (ver abaixo) | média, e há números |
| Chorus | v1.11 | Clássico (chorus do JUCE) e Largo | modelos de linha BBD: o atraso anda em triângulo de 1,5 a 4 ms; vários tipos (Strymon Mobius) | média |
| Tremolo | v1.08 | Normal, Panorâmico, Harmónico | três circuitos: harmónico, válvulas de potência e fotocélula (Strymon Flint) | pequena |
| Auto-wah | v1.08 | passa-banda e passa-baixo | + passa-alto, gama e resposta ótica (Mu-Tron III) | pequena |
| Compressor | v1.08 | Sustain, ataque, libertação, mistura, filtro | FET tipo 1176: razão 4:1 a 20:1, paralelo, medidor (Origin Cali76) | pequena |
| EQ gráfico | v0.49 | 7 bandas, ±15 dB | 10 bandas, ±18 dB, gráfico ou paramétrico, estéreo (Source Audio EQ2) | pequena |
| EQ paramétrico | v0.25 | graves, 1 sino de médios, agudos, 2 filtros | idem | pequena |
| Pitch / Octaver | v1.08 | Pitch com 2 vozes e acordes; Octaver | 6 vozes (±2 oitavas e 5.ª), ataque lento, filtro, desafinação (EHX POG3) | pequena |
| Synth | v1.08 | 4 ondas | 171 sons polifónicos (Boss SY-200) | grande, mas é outro produto |
| Phaser | v1.11 | 4 a 12 andares, Cor, estéreo | modelos de circuito com os JFET medidos | pequena |
| Gate e ruído | v0.79 | ouve a guitarra antes dos pedais e fecha depois do amp, limiar automático, cancelador de zumbido, redutor de chiado | o mesmo princípio (ISP Decimator G String) | ao nível |
| Leitor de NAM | v1.04 | ver abaixo | ver abaixo | ao nível |

Decisão antiga que se mantém: **não** propor acordes na oitava abaixo do Octaver.

## Univibe: o que as medidas dizem

Darabundit, Wedelich e Bischoff, «Digital Grey Box Model of the Uni-Vibe Effects Pedal», DAFx 2019 (mediram um pedal verdadeiro):

- Condensadores dos 4 andares: **15 nF, 220 nF, 470 pF e 4,7 nF**. São 470 vezes entre o maior e o menor. No Tonedraw os andares estão
  em 110, 330, 1000 e 3200 Hz: só 29 vezes. Os vales do original ficam muito mais espalhados.
- As fotorresistências vão de cerca de **7 a 13 kΩ** (lâmpada acesa) a **2,6 a 4,2 MΩ** (apagada), e não são iguais entre si. Cada
  andar varre várias oitavas; no Tonedraw varre até ±1 oitava (1,8 com a Cor).
- Cada andar corta o sinal **de forma assimétrica** (medido); o Tonedraw só satura à entrada.
- Os ganhos dos dois ramos de cada andar não são iguais (0,95 a 1,01 contra 1,09 a 1,11) e há um condensador de bloqueio: cada andar
  é uma **prateleira de agudos que varre**, não um passa-tudo puro. É parte do «pulsar» de volume do original.
- Velocidade do original: até **7,6 Hz**.
- A curva de cada fotorresistência muda com a velocidade e a intensidade (640 curvas medidas por cada uma).

Trazer: os quatro andares com estes valores, o varrimento largo, o corte assimétrico por andar e a prateleira. É o pedal onde «pôr
igual» tem mais base.

## Leitor de NAM

O que há de novo no mundo (2026):

- **Arquitetura 2 (A2)**, lançada a 2 de junho de 2026, em duas medidas: Full e Lite. O Tonedraw já a lê (núcleo NAM v0.6.2, com o
  motor próprio mais leve da v1.04) e escolhe Full ou Lite conforme o CPU.
- **Modelos paramétricos**: uma só captura que responde aos botões do amp. A IK lançou os TONEX Parametric em novembro de 2026; há uma
  variante não oficial do NAM que faz o mesmo. O NAM oficial ainda não tem. A acompanhar: quando houver formato oficial, lê-lo.
- **Aliasing** (o som áspero nas notas agudas com muito ganho): a investigação de 2025 resolve-o no treino (ativações mais suaves; um
  afinamento do modelo que tira mais aliasing do que correr a 2×). Do lado de quem toca, o remédio é correr o modelo a 2× ou 4×, que o
  Tonedraw já faz sozinho.

O que o Tonedraw já tem: A2 Full e Lite, 2× e 4× automáticos, calibração da entrada, nota de qualidade de cada captura (o ESR do
treino), volume igual entre modelos, pedal NAM à parte.

O ruído: um modelo NAM não faz ruído sozinho (medido na v0.64: silêncio à entrada dá silêncio exato à saída). O que se ouve é o ruído
da guitarra e da placa, subido cerca de 68 dB por um modelo de muito ganho. Por isso a qualidade ganha-se em três sítios:

1. **Escolher as capturas**: A2 Full, feitas a 48 kHz, com ESR baixo. O programa já mostra a nota; falta um filtro «só as melhores».
2. **Limpar a entrada**: gate, cancelador de zumbido e redutor de chiado já existem. Falta o assistente do ganho de entrada e o
   diagnóstico do ruído (placa, cabo, pickups), que está por fazer desde a v0.68 e precisa de guitarra.
3. **Novo, a estudar**: um limpa-ruído que aprende o perfil do ruído da placa (o «Measure noise» já o mede) e o tira por bandas, sem
   atraso que se note. É o que os programas de estúdio fazem; em tempo real há que medir o atraso e os artefactos antes de prometer.

## Ordem proposta

1. **Univibe** com os valores medidos (pequeno; é o que tem números).
2. **Looper**: estéreo, acerto ao compasso do TAP, mais camadas para desfazer, mais tempo.
3. **Delay**: máquinas novas (analógico, digital limpo, reverso) e mais de 2 s.
4. **Tremolo, Auto-wah e Slicer**: os modos que faltam (pequenos).
5. **Chorus**: um modo de linha BBD a sério no lugar do Clássico do JUCE.
6. **Reverb**: modos novos e a mola por dispersão (Välimäki, Parker e Abel, 2010).
7. **NAM**: filtro «só as melhores» e o limpa-ruído por perfil, depois de medido.

## Fontes

- Uni-Vibe: https://ccrma.stanford.edu/~champ/files/DAFx2019_paper_31.pdf
- Phase 90 (por ler): https://dafx.de/paper-archive/2024/papers/DAFx24_paper_13.pdf
- Compressor (por ler): https://www.dafx.de/paper-archive/2011/Papers/22_e.pdf
- Aliasing nos modelos neuronais: https://arxiv.org/abs/2505.04082 e https://arxiv.org/pdf/2505.11375
- NAM A2: https://www.tone3000.com/blog/introducing-neural-amp-modeler-nam-architecture-2-a2 e https://sonicstate.com/news/2026/06/12/neural-amp-modeler-a2-released-/
- TONEX Parametric: https://ikmultimedia.com/en-us/products/tonex-parametric
- NAM paramétrico (não oficial): https://github.com/phillipmself/neural-amp-modeler-parametric
- Reverb: https://www.strymon.net/product/bigsky-mx/
- Delay: https://www.musicradar.com/reviews/guitars/strymon-timeline-523567
- Looper: https://www.boss.info/US/products/rc-600
- Compressor: https://www.soundonsound.com/reviews/origin-effects-cali76-compressor-pedal
- Modulação: https://www.strymon.net/manuals/Mobius_UserManual_REVF.pdf
- Chorus BBD: https://electricdruid.net/weird-wiggles-bbd-clock-modulation/ e https://www.uaudio.com/webzine/2005/april/text/content2.html
- Tremolo: https://www.strymon.net/amplifier-tremolo-technology-white-paper/
- Slicer: https://www.boss.info/us/whats_new/press_releases/2022/BOSS-Announces-SL-2-Slicer/
- Auto-wah: https://en.wikipedia.org/wiki/Mu-Tron_III
- Oitavas: https://ehx.com/products/pog3
- EQ: https://www.sourceaudio.net/products/eq2
- Synth: https://www.soundonsound.com/reviews/boss-sy-200
- Mola: https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf
