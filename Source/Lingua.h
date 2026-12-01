#pragma once

#include <juce_core/juce_core.h>

// A língua da interface: português (a de origem, em que os textos estão escritos no código) ou
// inglês. Os mosaicos, os painéis e os menus guardam os textos em português e passam-nos por
// T() no momento de os mostrar: trocar de língua é só voltar a pintar, e o código que compara
// textos em português continua a funcionar. Não se traduzem ids de parâmetros nem de mosaicos,
// nomes de ficheiros, de presets ou de modelos (são do utilizador).
//
// Só a interface chama T() (reserva memória): nada disto entra na thread de áudio.
namespace lingua
{
    enum class Lingua { pt, en };

    // A língua em uso. Na primeira vez lê a escolha guardada ("Lingua.txt" na pasta do
    // utilizador); sem ela, fica a da máquina. Depois de fixa() não lê nada.
    Lingua atual();

    // Escolhe a língua e guarda a escolha no disco (no menu «Estilo» do Palco).
    void escolhe (Lingua);

    // Fixa a língua sem ler nem gravar no disco, e daí em diante o escolhe() também não grava:
    // para os testes e as capturas, que não podem mexer nos Documentos de quem os corre.
    void fixa (Lingua);

    // Português se a língua do sistema começar por "pt"; senão inglês.
    Lingua daMaquina();

    juce::String nome (Lingua);            // "Português", "English"
    juce::String codigo (Lingua);          // "pt", "en"
    Lingua doCodigo (const juce::String&, Lingua seNaoFor);

    // O texto na língua em uso: em inglês, a tradução se a houver; senão o próprio texto.
    juce::String T (const juce::String& pt);
    juce::String T (const char* ptUtf8);   // o mesmo, para os textos escritos no código (UTF-8)

    // O mesmo, mas sem contar como falta: para textos que podem ser do utilizador ou números
    // (o valor de um parâmetro, o detalhe de um pedal).
    juce::String tenta (const juce::String& pt);

    // O texto numa língua dada (não na que está em uso), sem contar como falta: para os textos
    // que se fixam uma vez (os nomes dos parâmetros) ou que outro código pede noutra língua.
    juce::String em (Lingua, const juce::String& pt);

    // Os nomes dos pedais, dos parâmetros e das vozes (as opções dos pedais) ficam em inglês por
    // omissão, mesmo com a interface em português (pedido do utilizador, 01/12/2026): são os
    // nomes dos pedais a sério e dos outros programas. A preferência «Pedais e parâmetros em
    // português» (menu Estilo, só com a interface em português) volta a pô-los em português. Os
    // outros textos (menus, avisos, estados, a ajuda) seguem a língua da interface.
    bool nomesEmPortugues();               // a preferência (lida na primeira vez com a língua)
    void escolheNomesEmPortugues (bool);   // muda-a e guarda-a (no ficheiro da língua)
    void fixaNomesEmPortugues (bool);      // sem ler nem gravar no disco (testes e capturas)

    // A língua dos nomes: português só com a interface em português e a preferência ligada.
    Lingua dosNomes();

    // Um nome de pedal, de parâmetro ou de voz na língua dos nomes. Como o T(): sem tradução
    // inglesa, devolve o próprio texto e conta como falta.
    juce::String N (const juce::String& pt);
    juce::String N (const char* ptUtf8);

    // O nome de um parâmetro para o programa de gravação (o anfitrião VST3) e para o menu do MIDI
    // learn ("Delay Mistura" -> "Delay Mix"). Tabela à parte da do Palco: os nomes do anfitrião
    // levam o pedal à frente. Sem tradução, fica o português.
    juce::String parametro (const juce::String& pt, Lingua);
    bool temParametro (const juce::String& pt);   // para os testes: se há tradução para este nome

    // O nome de um preset ao mostrá-lo: os de fábrica têm tradução (o ficheiro continua com o
    // nome português); os do utilizador ficam como estão.
    juce::String nomeDePreset (const juce::String& nome);

    // As janelas do próprio JUCE (a da placa de som, as do programa standalone) estão em inglês e
    // passam por TRANS(): em português, põe-se uma tabela só para esses textos
    // (juce::LocalisedStrings); em inglês, tira-se. Chama-se sozinha ao decidir ou mudar a língua.
    void aplicaAoJuce (Lingua);

    // Para desenvolver e testar: em inglês, cada texto pedido a T() sem tradução fica aqui.
    juce::StringArray faltas();
    void limpaFaltas();
}
