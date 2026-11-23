#pragma once

#include <juce_core/juce_core.h>
#include <vector>

// Biblioteca de modelos NAM e de IR de cabine. Os ficheiros importados são copiados para uma
// pasta do utilizador (Documentos\Molibdenium\NAM e \IR) e escolhem-se de uma lista no Palco.
// A biblioteca pode ter subpastas (marca, amp, canal...): a lista mostra-as em submenus.
//
// Um modelo NAM pode ser só do amplificador (precisa de uma cabine a seguir) ou do amplificador
// com a cabine já gravada (não pode levar outra: ficava abafado). Os modelos feitos com o
// treinador oficial do NAM dizem-no nos metadados ("gear_type"); para os que não dizem, o
// utilizador escolhe, e a escolha fica guardada na biblioteca (ficheiro ".cabines").
namespace biblioteca
{
    // pedal: um modelo só de um pedal ("gear_type" pedal); no lugar do amp precisa de amp e cabine.
    enum class Cabine { desconhecida = 0, incluida = 1, precisa = 2, pedal = 3 };

    // Uma IR de coluna tem poucas dezenas de milissegundos; um .wav mais comprido do que isto é
    // outra coisa (uma demo, uma gravação) e não entra como IR.
    constexpr double duracaoMaximaIr = 2.0;   // segundos

    struct Modelo
    {
        juce::File ficheiro;
        juce::String nome;       // o nome dos metadados ou, se não houver, o do ficheiro
        juce::String detalhe;    // o equipamento, o tipo de som e quem o gravou, se o ficheiro disser
        juce::String tipo;       // o "gear_type" dos metadados ("amp", "amp_cab"...), vazio se não diz
        Cabine cabine = Cabine::desconhecida;   // com a escolha do utilizador, se a fez
        bool escolhida = false;                 // a cabine foi dita pelo utilizador
        juce::StringArray pastas;               // as subpastas da biblioteca até ao modelo ("Fender", "Bassman 50"); vazio no topo
    };

    juce::File pastaNam();   // Documentos\Molibdenium\NAM
    juce::File pastaIr();    // Documentos\Molibdenium\IR

    // O que um "gear_type" diz da cabine.
    Cabine cabineDoTipo (const juce::String& gearType);

    // Lê os metadados de um .nam sem carregar o modelo. false (e o erro) se não é um modelo NAM.
    bool leNam (const juce::File& ficheiro, Modelo& modelo, juce::String& erro);

    // A cabine de um modelo: a escolha do utilizador, se houver; senão, o que o ficheiro diz.
    Cabine cabineDe (const juce::File& modelo);

    // Guarda a escolha do utilizador (desconhecida: volta ao que o ficheiro diz) no ".cabines" da
    // pasta do modelo. false se não deu para gravar. O Palco só a guarda para modelos da
    // biblioteca: um de fora é importado primeiro.
    bool escolheCabine (const juce::File& modelo, Cabine cabine);

    // Os modelos e as IR de uma pasta e das subpastas dela, por ordem das pastas e do nome
    // (ordem natural: "Canal 2" antes de "Canal 10").
    std::vector<Modelo> modelosNam (const juce::File& pasta);
    std::vector<juce::File> irs (const juce::File& pasta);

    // As subpastas de 'raiz' até ao ficheiro (sem ele); vazio se está no topo ou fora de 'raiz'.
    juce::StringArray subpastas (const juce::File& ficheiro, const juce::File& raiz);

    bool eModeloNam (const juce::File&);
    bool eIr (const juce::File&);   // .wav, .aif, .aiff ou .flac

    // Copia um modelo ou uma IR para a pasta da biblioteca e devolve o ficheiro de lá. Um ficheiro
    // que já está na biblioteca (no topo ou numa subpasta) fica onde está. Se já lá está um igual,
    // devolve esse; se há outro com o mesmo nome, fica "nome (2)". Um ficheiro que
    // não é um modelo NAM que o motor carregue, nem uma IR que se leia e dure menos de
    // duracaoMaximaIr, não é copiado: devolve um File vazio e o erro.
    juce::File importa (const juce::File& origem, const juce::File& pasta, juce::String& erro);
}
