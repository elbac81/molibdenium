# Estudo do aspeto e propostas de redesign (dezembro de 2026)

Pedido do utilizador a 16/12/2026: estudar só o aspeto do programa (a estrutura do ecrã fica como
está) e propor várias direções. O relatório completo foi-lhe entregue em PDF (29 páginas: auditoria,
mercado, fóruns, seis direções, comparação e plano). O PDF não está no git. Aqui fica o que é preciso
para continuar o trabalho noutra sessão.

## O que se mediu (v0.87, captura a 1600 × 940)

- **No código**: 300 cores diferentes escritas à mão (441 ocorrências; 177 são cinzentos), 20 tamanhos
  de letra (9,5 a 34), 18 raios de canto, 55 funções de pintura (43 no `Palco.cpp`).
- **Contraste** (WCAG 2, texto contra o fundo, em `contraste.json`): 23 de 29 textos passam os 4,5:1.
  Falham: canais à volta do seletor 2,10; «empty» das posições 2,33; etiqueta NAM do ecrã do amp 3,64;
  separador de canal apagado 3,68; n.º da posição de patch 3,87; etiquetas dos botões do amp 4,46.
- **Tamanho da letra**: 19 de 28 textos têm maiúsculas com 8 px de altura ou menos (muitos 6 a 7).
- **Cor**: oito famílias de cor saturada ao mesmo tempo com os pedais todos ligados.
- **Coerência**: quatro linguagens no mesmo programa (o palco em vidro escuro e azul; os ecrãs inteiros
  em verde e amarelo com títulos grandes; a coluna com cabeçalho cor de latão; o amp numa faixa escura).
  Os esquemas de cor (Carvão, Alumínio, OLED) só mudam os fundos.
- **O amp**: oito cores recusadas no estilo de vidro. Conclusão: num pedal a cor é identidade, num
  painel grande é só luz a mais; o amp precisa de forma, letra e hierarquia (Drive e Master maiores,
  Gate menor, nome do modelo grande).

## Fase 0: arrumar o sistema (serve a qualquer direção)

| | Hoje | Alvo |
|---|---|---|
| Cores | 300 escritas à mão | cerca de 24 com nome |
| Tamanhos de letra | 20 | 6 (por exemplo 11, 12, 14, 16, 20, 28) |
| Raios de canto | 18 | 3 |
| Texto mais pequeno | 6 a 7 px de altura | 8 px de altura (corpo 11) |
| Destaque | o azul faz cinco trabalhos | azul só para «escolhido» |
| Ligado | pílula verde com ponto vermelho | um só sinal, igual em todo o lado |
| Ecrãs inteiros | verde, amarelo, títulos gigantes | a mesma linguagem do palco |
| Fundo | foto de madeira a 80 % de escuro | liso, ou com textura que se veja |

## As seis direções

Todas mantêm a estrutura. As pontuações (1 a 5) são juízo de quem fez o estudo, não medições:
legibilidade, identidade, credibilidade, familiaridade, coerência, pouco esforço, leveza, durabilidade.

| | Nome | Ideia | Soma | Maquete |
|---|---|---|---|---|
| D1 | Grafite | Plano e monocromático, um só destaque, ícones nos pedais | 32 | [d1](img/d1.jpg) |
| D2 | Vidro 2.0 | A evolução da v0.87: o vidro dos pedais como material de tudo | 29 | [d2](img/d2.jpg) |
| D3 | Bancada | Hardware estilizado: amp com painel, pedais vistos de cima | 24 | [d3](img/d3.jpg) |
| D4 | Instrumento | Claro, tipo aparelho: teclas com relevo, ecrãs pretos, um laranja | 31 | [d4](img/d4.jpg) |
| D5 | Palco | Preto, letra grande, blocos de cor por categoria | 31 | [d5](img/d5.jpg) |
| D6 | Desenho | Tudo a traço, como um desenho técnico (tone + draw) | 34 | [d6](img/d6.jpg) |

Variações: [D6b](img/d6b.jpg) (o traço em grafite, sem grelha), [D6i](img/d6i.jpg) (letra normal no
texto, mono só nos números) e [D1c](img/d1c.jpg) (Grafite com as cores próprias dos pedais).

**Recomendação do estudo**: D6 com a disciplina do D1 (e a letra do D6i); D1 como alternativa segura;
D2 como caminho mais curto; D5 para o Live mode; D4 como esquema claro opcional; D3 só com tempo para
ilustrar cada pedal.

**Plano**: Fase 0 (sistema), Fase 1 (palco na direção escolhida), Fase 2 (ecrãs inteiros), Fase 3
opcional (Live mode, esquema claro, site e ícone). Uma versão por fase, com capturas reais para o
utilizador aprovar antes de lançar.

**À espera do utilizador**: a direção (ou mistura), só escuro ou também claro, e se a Fase 0 avança já.

## Ver as propostas (16/12/2026)

**Escolha do utilizador (16/12/2026):** o Desenho (D6) e as variações dele saíram. A principal passa a ser o
**Grafite com cores** (D1c), com **quatro tipos de botão rotativo à escolha** na página: A anel com o número
dentro (o do Grafite), B disco com ponteiro (o do Vidro 2.0), C botão de aparelho com escala, D coroa de 15
luzes (`d1ka`…`d1kd` no `var.py`; o estilo `led` é novo no `base.botao`). O **Vidro 2.0** fica como
alternativa; o **Live mode** (D5) e o **esquema claro** (D4) ficam para aproveitar.
Depois ficaram **só dois tipos de botão, à escolha**: o anel com número (`d1ka`) e o botão de aparelho
(`d1kc`). O **patch ativo** fica quase branco e com brilho, como um LED aceso.

Página simples, com um botão por proposta e a interface em grande, uma de cada vez («Comparar com hoje»
mostra a captura da v0.87 no mesmo sítio): https://claude.ai/artifact/7rpuvp9M7h9MyB13d849SQ. São as
maquetes tal como saem do `maquetes/` (cada uma no seu ficheiro), mais uma página com os botões.

Há também uma tela de design com as mesmas nove lado a lado, à mesma escala:
https://claude.ai/artifact/EtfNUVSctC4hQHoDWg7S6F. Três filas: a recomendada (D6i) com duas variações
(em grafite sem grelha; com a letra mono em tudo), as alternativas (D1, D1c, D2) e os complementos
(D5 para o Live mode, D4 como esquema claro, e a captura real da v0.87). As molduras fazem-se das
maquetes com o `maquetes/tela.js` (passa os estilos para dentro de cada elemento e usa as mesmas
letras pelo Google Fonts); a diferença para a maquete é de menos de 70 píxeis em 1,5 milhões.

## Refazer as maquetes

HTML a 1600 × 940 com a mesma estrutura e o mesmo conteúdo do Palco. Letras dos pacotes `@fontsource`
(todas com a licença SIL Open Font 1.1).

```bash
cd docs/ui/estudo-aspeto-2026-12/maquetes
npm install
for f in d1 d2 d3 d4 d5 d6 var; do python3 $f.py; done
node shot.js d1 d2 d3 d4 d5 d6 d6b d6i d1c
```

O `shot.js` e o `tela.js` precisam do Playwright com o Chromium. `base.py` tem o que é comum (zonas, botões, ícones,
conteúdo); cada `dN.py` tem o estilo e as peças próprias de uma direção; `var.py` faz as variações.

## Passado ao programa (v0.88, 16/12/2026)

O **Grafite com cores** com a maquete `final.html` como referência (fundo liso, Rajdhani, tira vermelha nos pedais
ligados, botão de aparelho de origem e o anel com número nas Opções, patch ativo como um LED, painel do lado como na
maquete). O que ficou onde:
- Cores: o ambiente `grafite` (o primeiro de `ambiente::todos()`, as cores da maquete; tokens novos `up`, `up2`, `tira`).
  O `Palco.json` dá sempre o Grafite com o fundo liso; só guarda o botão rotativo (`botao`: `aparelho` ou `anel`).
- Botões rotativos: `estiloAparelho` (novo, o de origem) e `estiloArco` (redesenhado: o anel com o número lá dentro).
- Ícones dos pedais: `Source/Icones.cpp` (os nove da maquete e os dos outros pedais, de traço).
- Pedais, amp, coluna (`PainelColuna.cpp`), gaveta, patches, painel do lado (`PainelLado.cpp`), cabeçalho e rodapé: no
  `Palco.cpp`. Os nomes passam por `misto()` (como numa frase; as siglas ficam).
- Captura no estado da maquete: `BactoneTeste --captura f.png 1600 940 --lingua en --maquete --nam-exemplos --canal 1
  --abre DELAY` (com `--lado recolhido` para o painel fechado, `--pot arco,arco` para o anel).
- Ficam para a versão a seguir: o Live mode (D5) e o esquema claro (D4). Os ecrãs inteiros (listas NAM/IR, afinador,
  Tone3000) ainda têm o aspeto de antes (verde e amarelo, títulos grandes): é a Fase 2 do plano.
