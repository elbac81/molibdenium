#pragma once

#include <juce_core/juce_core.h>
#include <limits>
#include <vector>

// Biblioteca de modelos NAM e de IR de cabine. Os ficheiros importados são copiados para uma
// pasta do utilizador (Documentos\Tonedraw\NAM e \IR) e escolhem-se de uma lista no Palco.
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

    // A categoria do som, para arrumar a lista dos modelos (em vez de por pastas).
    enum class Categoria { automatica = 0, limpo = 1, crunch = 2, distorcido = 3 };

    struct Modelo
    {
        juce::File ficheiro;
        juce::String nome;       // o nome que o utilizador lhe deu (".nomes") ou o dos metadados ou, se não houver, o do ficheiro
        juce::String nomeOriginal;   // o dos metadados ou do ficheiro (o de antes de mudar o nome)
        juce::String detalhe;    // o equipamento, o tipo de som e quem o gravou, se o ficheiro disser
        juce::String tipo;       // o "gear_type" dos metadados ("amp", "amp_cab"...), vazio se não diz
        Cabine cabine = Cabine::desconhecida;   // com a escolha do utilizador, se a fez
        bool escolhida = false;                 // a cabine foi dita pelo utilizador
        juce::StringArray pastas;               // as subpastas da biblioteca até ao modelo ("Fender", "Bassman 50"); vazio no topo
        juce::String tom;                       // o "tone_type" dos metadados ("clean", "hi_gain"...), vazio se não diz
        juce::String equipamento;               // a marca e o modelo do equipamento dos metadados
        Categoria categoria = Categoria::crunch; // nunca automatica: a escolha do utilizador ou a adivinhada
        bool categoriaEscolhida = false;        // a categoria foi dita pelo utilizador (".categorias")
        // A qualidade da captura (v0.65): o "validation_esr" que o treinador grava nos metadados
        // ("training"), a diferença entre o modelo e o amp verdadeiro no áudio de validação. NaN se
        // o ficheiro não diz (os antigos e os de alguns exportadores).
        double esr = std::numeric_limits<double>::quiet_NaN();
        bool a2 = false;   // um A2 com o Full e o Lite no mesmo ficheiro (arquitetura "SlimmableContainer")
        // v0.79: o "input_level_dbu" dos metadados (os dBu da placa a 0 dBFS na captura); NaN se não diz.
        double nivelEntrada = std::numeric_limits<double>::quiet_NaN();
    };

    // A mediana dos níveis de entrada dos modelos que o dizem (NaN se nenhum diz): o que se usa para
    // calibrar os que não dizem (ver BactoneProcessor::setNamNivelTipico).
    double nivelTipico (const std::vector<Modelo>& modelos);

    // O que o ESR diz da captura, com os limites do treinador oficial do NAM (0,01 «Great!»,
    // 0,035 «Not bad!», 0,1 «might sound ok», 0,3 «probably won't sound great»): 0 ótima, 1 boa,
    // 2 razoável, 3 fraca, 4 má; -1 sem ESR.
    int notaCaptura (double esr);
    // "captura ótima (ESR 0,006)"; vazio sem ESR. Na língua da interface.
    juce::String qualidadeCaptura (double esr);

    juce::File pastaNam();   // Documentos\Tonedraw\NAM
    juce::File pastaIr();    // Documentos\Tonedraw\IR

    // Os modelos que vêm com o programa (v0.99; pedido do utilizador: «abrir o programa e já ter
    // NAM»): a pasta "Modelos" ao lado do programa, com "NAM" e "IR" dentro (modelos do Tone3000
    // com licença CC0 ou CC-BY; os autores estão no CREDITOS.txt). Copia-os uma vez para a
    // biblioteca, com as mesmas pastas, sem passar por cima do que lá estiver; fica a marca
    // ".modelos-de-origem" na pasta NAM, e apagados depois não voltam. Devolve quantos copiou.
    int juntaModelosDeOrigem (const juce::File& origem, const juce::File& paraNam, const juce::File& paraIr);
    // Onde procurar essa pasta: ao lado do programa e, no plugin, na pasta onde o instalador põe o
    // programa (%LOCALAPPDATA%\Programs\Tonedraw).
    juce::File pastaModelosDeOrigem();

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

    // Favoritos e últimos usados da lista dos modelos: ficheiros ".favoritos" e ".recentes" na
    // pasta da biblioteca, um modelo por linha (o caminho relativo à pasta, ou o completo se o
    // modelo está fora dela). leLista salta os que já não existem.
    juce::Array<juce::File> leLista (const juce::File& pasta, const juce::String& nome);
    bool gravaLista (const juce::File& pasta, const juce::String& nome, const juce::Array<juce::File>& modelos);
    constexpr int maximoRecentes = 8;
    // Põe o modelo no topo dos últimos usados (sem repetidos, no máximo maximoRecentes).
    void juntaRecente (const juce::File& pasta, const juce::File& modelo);

    // A categoria adivinhada: pelo "tone_type" (clean, crunch; overdrive, hi_gain e fuzz são
    // distorcidos) ou, se não diz, por palavras no texto (nome, equipamento, pastas, ficheiro).
    // Sem pistas, crunch. Nunca devolve automatica.
    Categoria categoriaAutomatica (const juce::String& tom, const juce::String& texto);
    Categoria categoriaAutomatica (const Modelo&);
    // Um pedal (o filtro PEDAIS da lista): o "gear_type" diz "pedal" ou está numa pasta de pedais.
    bool ePedal (const Modelo&);
    // (v1.19) Uma captura de material de estúdio (um pré, uma fita, um canal de mesa): o "gear_type" «studio» dos metadados do NAM
    // («outboard» no Tone3000), ou um ficheiro numa pasta «Outboard» / «Estúdio».
    bool eOutboard (const Modelo&);

    // "limpo", "crunch", "distorcido" (o que vai para o ficheiro) e o nome no ecrã ("Limpo"...).
    juce::String chaveCategoria (Categoria);
    juce::String nomeCategoria (Categoria);   // já traduzido

    // As escolhas do utilizador: ficheiro ".categorias" na pasta da biblioteca, um modelo por linha
    // (o caminho relativo à pasta, um tab e a categoria). automatica tira a escolha.
    bool escolheCategoria (const juce::File& pasta, const juce::File& modelo, Categoria categoria);
    // Põe em cada modelo a categoria escolhida (se houver) ou a adivinhada.
    void aplicaCategorias (const juce::File& pasta, std::vector<Modelo>& modelos);

    // Mudar o nome (21/12/2026, pedido do utilizador): ficheiro ".nomes" na pasta da biblioteca, um
    // modelo por linha (o caminho relativo à pasta, um tab e o nome). O .nam não muda. Um nome vazio
    // (ou igual ao original) volta ao original.
    bool escolheNome (const juce::File& pasta, const juce::File& modelo, const juce::String& nome);
    juce::String nomeProprio (const juce::File& pasta, const juce::File& modelo);   // vazio se não tem
    // O nome sem marcas de um modelo que veio com o programa (".nomes-de-origem", v1.02); vazio nos
    // outros. É o «original» destes: «Voltar ao nome original» volta a ele.
    juce::String nomeDeOrigem (const juce::File& pasta, const juce::File& modelo);
    // O que se mostra: de um ficheiro (IR ou NAM), o nome dado ou sem marcas, senão o do ficheiro; de um
    // modelo NAM, o mesmo mas com o nome dos metadados antes do do ficheiro; e as pastas dele.
    juce::String nomeParaMostrar (const juce::File& pasta, const juce::File& ficheiro);
    juce::String nomeDoModelo (const juce::File& pasta, const juce::File& modelo);
    juce::StringArray pastasParaMostrar (const juce::File& ficheiro, const juce::File& raiz);

    // O modelo para um canal vazio na primeira vez (v1.02): o escolhido para essa categoria entre os
    // que vêm com o programa, se lá estiver; senão o melhor da lista: não é pedal, é dessa
    // categoria, tem a coluna incluída (não precisa de IR) e o menor ESR. Vazio se não há nenhum.
    juce::File modeloPorOmissao (const std::vector<Modelo>& modelos, Categoria categoria, const juce::File& pasta);
    void aplicaNomes (const juce::File& pasta, std::vector<Modelo>& modelos);

    // Para a pesquisa na lista dos modelos: todas as palavras do texto aparecem no nome, nas
    // pastas, no detalhe ou no nome do ficheiro (sem distinguir maiúsculas nem acentos).
    bool procura (const Modelo& modelo, const juce::String& texto);
    // O mesmo para a lista das IR: todas as palavras aparecem no nome do ficheiro ou nas pastas.
    bool procuraIr (const juce::File& ir, const juce::StringArray& pastas, const juce::String& texto,
                    const juce::String& nome = {});   // nome: o que se vê, se não é o do ficheiro
}
