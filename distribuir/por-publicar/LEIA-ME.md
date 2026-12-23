# Por publicar

O que já está aprovado para o tonedraw.com mas espera por uma versão. Esta pasta não vai para o site nem para os zips.

## «Hear it» (entra com a 1.08)

Quatro sons feitos com a DI do utilizador, que autorizou o uso e aprovou os sons (23/12/2026). Só com a 1.08: o Ambient usa o Shimmer novo.

    git apply distribuir/por-publicar/hear-it.patch
    git mv distribuir/por-publicar/sons distribuir/site/assets/sons

Se o `index.html` tiver mudado e o patch não entrar, pôr à mão a secção `#listen`, a ligação «Listen» do menu, o `<script>` e o CSS do fim. Depois apagar o patch
e estas linhas.
