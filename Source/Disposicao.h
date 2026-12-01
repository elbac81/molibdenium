#pragma once

#include <juce_graphics/juce_graphics.h>
#include <vector>

// A disposição do Palco, que o utilizador muda no modo Editar: filas de mosaicos, cada fila com
// a sua altura e cada mosaico com a sua largura e a sua cor, os mosaicos escondidos e o tema.
// Uma só para o programa, em Documentos\Tonedraw\Palco.json.
namespace disposicao
{
    struct Mosaico
    {
        juce::String id;            // "CLEAN", "FUZZ", "OUTPUT"... (ver ids())
        float largura = 1.0f;       // relativa aos outros da mesma fila
        juce::String cor;           // um id da paleta ("azul"...); vazio: a cor de sempre
    };

    struct Fila
    {
        juce::String zona;          // "amp", "frente", "synth", "loop" ou "tools" (ver zonas())
        float altura = 1.0f;        // relativa às outras filas
        std::vector<Mosaico> mosaicos;
    };

    // As zonas do Palco, de cima para baixo pela ordem do som. Cada mosaico pertence a uma zona
    // e não sai dela: dentro da zona muda-se de sítio, de tamanho, de fila e de cor à vontade.
    struct Zona
    {
        const char* id;
        const char* nome;           // o título que aparece por cima da zona
        float altura;               // a altura das filas novas da zona
        std::vector<const char*> mosaicos;   // pela ordem por omissão
    };
    const std::vector<Zona>& zonas();
    juce::String zonaDe (const juce::String& mosaico);   // vazio se o mosaico não existe (a zona de sempre)
    // v0.34: os pedais das duas cadeias (menos o delay e o reverb, que fecham o loop) também podem
    // estar na outra fila de pedais ("frente" <-> "loop"); o som segue-os.
    bool mudaDeFila (const juce::String& mosaico);
    bool zonaPermitida (const juce::String& mosaico, const juce::String& zona);
    bool foraDaFilaPorOmissao (const juce::String& mosaico);   // nasce escondido (junta-se com o "+ PEDAL")
    juce::String nomeDaZona (const juce::String& zona);
    int ordemDaZona (const juce::String& zona);          // -1 se não existe

    struct Disposicao
    {
        juce::String tema = "escuro";   // ver temas()
        juce::String estilo = "classico";   // como se arrumam as zonas no ecrã (ver estilos())
        bool poupanca = false;           // v0.34: a poupança de CPU (ver BactoneProcessor::setPoupanca)
        bool poupancaSugerida = false;   // já se sugeriu ligá-la (com o CPU alto): não se volta a perguntar
        std::vector<Fila> filas;
        juce::StringArray escondidos;

        // A disposição de sempre: uma fila por zona.
        static Disposicao porOmissao();

        // Todos os mosaicos que existem, pela ordem por omissão.
        static const juce::StringArray& ids();

        // Lê de um ficheiro (o que não se ler, ou não existir, fica como por omissão) e arruma.
        static Disposicao le (const juce::File&);
        bool grava (const juce::File&) const;
        juce::var paraVar() const;
        static Disposicao deVar (const juce::var&);

        // Tira os mosaicos desconhecidos e os repetidos, passa para a sua zona os que estão numa
        // fila de outra (por exemplo num ficheiro de antes das zonas), junta à sua zona os que
        // faltam (de uma versão nova), tira as filas vazias, põe as filas pela ordem das zonas e
        // as larguras e alturas dentro dos limites.
        void arruma();

        Mosaico* procura (const juce::String& id);
        bool visivel (const juce::String& id) const;

        // A última fila da zona, ou filas.size() se a zona não tem nenhuma.
        int ultimaFila (const juce::String& zona) const;

        // Põe o mosaico na fila 'fila', antes do que está na posição 'posicao' (no fim, se for
        // maior). A fila tem de ser da zona do mosaico; fila == filas.size(): numa fila nova da
        // zona dele, depois das outras da mesma zona. Também serve para mostrar um escondido.
        // 'zona' (v0.34): a de uma fila nova, se for permitida (ver zonaPermitida); vazia: a de
        // sempre, ou aquela onde o mosaico já está.
        bool move (const juce::String& id, int fila, int posicao, const juce::String& zona = {});
        juce::String zonaAtual (const juce::String& id) const;   // a da fila onde está (escondido: vazio)
        bool esconde (const juce::String& id);

    private:
        void poeNaZona (const Mosaico&);   // no fim da última fila da zona (ou numa fila nova)
        void ordena();                     // as filas pela ordem das zonas
    };

    constexpr float larguraMinima = 0.3f, larguraMaxima = 5.0f;
    constexpr float alturaMinima = 0.4f, alturaMaxima = 4.0f;

    // Paleta para a cor de cada mosaico.
    struct Cor { const char* id; const char* nome; juce::uint32 argb; };
    const std::vector<Cor>& paleta();
    juce::Colour corDe (const juce::String& id);   // transparente se não é da paleta

    // Estilos (como se arrumam as zonas num ecrã largo; no modo Editar e num ecrã estreito fica tudo
    // empilhado):
    //   "classico"  : o amp à esquerda, os pedais no loop e em frente à direita dele, o resto por baixo;
    //   "cadeia"    : numa só faixa, pela ordem do som: pedais em frente, amp, pedais no loop; o resto
    //                 por baixo (pedido do utilizador, 27/11/2026: os desenhos A e B do Palco);
    //   "pedaleira" : o amp em cima, os pedais em frente e no loop por baixo dele e, numa coluna à
    //                 direita, o synth, o looper e as ferramentas, um por linha.
    struct Estilo { const char* id; const char* nome; };
    const std::vector<Estilo>& estilos();
    bool estiloExiste (const juce::String& id);

    // Temas: "escuro" (o de origem), "claro", "contraste" e, desde a v0.33, mais doze (ver temas()).
    struct Tema { const char* id; const char* nome; };
    const std::vector<Tema>& temas();

    juce::File ficheiro();   // Documentos\Tonedraw\Palco.json
}
