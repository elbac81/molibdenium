// Os modelos NAM (WaveNet) com as contas escritas à mão em SSE2 (nam_core, para os processadores sem AVX2) e em AVX2
// (a DLL) (v1.04): os A2 (Full e Lite) e os A1 (Standard, Lite, Feather, Nano e parecidos). O NeuralAmpModelerCore usa o GEMM do Eigen, que volta a arrumar
// as matrizes em cada ponto da convolução e passa o acumulador pela memória, no A2 Lite faz as contas uma a uma, e nos
// A1 chama o std::tanh amostra a amostra.
//
// Aqui cada canal fica na sua fila e fazem-se 8 amostras de cada vez, três (SSE2) ou seis (AVX2) canais de saída por
// passagem, com os acumuladores sempre nos registos; o tanh é o do Eigen, em vetor (igual ao std::tanh a menos de arredondamentos).
//
// Entra pelo a2_fast.cpp do NAM, que se inclui tal como vem: o NAM pergunta-lhe (is_a2_shape) se conhece
// o modelo e pede-lho (create_a2_fast_config); as respostas daqui juntam-lhe os A1. O que não se reconhece (com
// "gating", FiLM, outras ativações...) e os Mac com ARM continuam com o código do NAM.
//
// O NeuralAmpModelerCore é de Steven Atkinson, licença MIT. A ordem dos pesos e as filas em anel são as dele.

#define create_a2_fast_config create_a2_fast_config_de_origem
#define is_a2_shape is_a2_shape_de_origem
#include "NAM/wavenet/a2_fast.cpp"
#undef create_a2_fast_config
#undef is_a2_shape

#include "NAM/wavenet/model.h"
#include "NamWaveNetRapido.h"

// (TONEDRAW_SEM_NAM_RAPIDO: compila sem o motor rápido, como nos Macs com chip Apple, para o experimentar noutra máquina.)
#if defined (TONEDRAW_SEM_NAM_RAPIDO)
#elif defined (__AVX2__)
 #define TONEDRAW_NAM_RAPIDO 1
 #include <immintrin.h>
#elif defined (_M_X64) || defined (__SSE2__)
 #define TONEDRAW_NAM_RAPIDO 1
 #include <emmintrin.h>
#endif

namespace tonedraw
{
    std::atomic<bool> namDeOrigem { false };
   #if TONEDRAW_NAM_RAPIDO
    bool namRapidoExiste() { return true; }
   #else
    bool namRapidoExiste() { return false; }
   #endif
}

namespace nam
{
namespace wavenet
{
namespace a2_fast
{
#if TONEDRAW_NAM_RAPIDO
namespace
{
    // Oito amostras seguidas.
   #if defined (__AVX2__)
    struct Oito
    {
        __m256 v;
        static Oito le (const float* p)       { return { _mm256_loadu_ps (p) }; }
        void escreve (float* p) const         { _mm256_storeu_ps (p, v); }
        Oito mais (Oito b) const              { return { _mm256_add_ps (v, b.v) }; }
        Oito maisVezes (float w, Oito x) const { return { _mm256_fmadd_ps (_mm256_set1_ps (w), x.v, v) }; }
        Oito leaky() const                    { return { _mm256_max_ps (v, _mm256_mul_ps (v, _mm256_set1_ps (kLeakySlope))) }; }
    };
    constexpr int vezesPeso = 1;
    constexpr int porVez = 6;   // canais de saída por passagem: 6 acumuladores, com os 16 registos que há
   #else
    struct Oito
    {
        __m128 v, u;
        static Oito le (const float* p)       { return { _mm_loadu_ps (p), _mm_loadu_ps (p + 4) }; }
        void escreve (float* p) const         { _mm_storeu_ps (p, v); _mm_storeu_ps (p + 4, u); }
        Oito mais (Oito b) const              { return { _mm_add_ps (v, b.v), _mm_add_ps (u, b.u) }; }
        Oito maisVezes (float w, Oito x) const
        {
            const __m128 a = _mm_set1_ps (w);
            return { _mm_add_ps (v, _mm_mul_ps (a, x.v)), _mm_add_ps (u, _mm_mul_ps (a, x.u)) };
        }
        Oito leaky() const
        {
            const __m128 a = _mm_set1_ps (kLeakySlope);
            return { _mm_max_ps (v, _mm_mul_ps (v, a)), _mm_max_ps (u, _mm_mul_ps (u, a)) };
        }
    };
    // (v1.26) Em SSE2 não há como repetir um valor da memória pelo registo todo numa instrução só: cada peso fica já escrito quatro
    // vezes. As contas são as mesmas, com 14 a 17 % menos tempo na convolução.
    constexpr int vezesPeso = 4;
    constexpr int porVez = 3;
   #endif

    struct FormaCamada { int kernel, dilatacao; };
    // Um grupo de camadas (uma "layer array").
    struct FormaGrupo
    {
        int entrada, canais, cabeca, cabecaKernel, cabecaDilatacao;
        bool cabecaBias, leaky;   // leaky: LeakyReLU (0,01), senão tanh
        std::vector<FormaCamada> camadas;
    };

    class WaveNetRapido final : public DSP
    {
        static constexpr int maxPedaco = 256, vias = 8;   // de 8 em 8 amostras: o que passa do fim do bloco não conta

        // Uma matriz de pesos (com 'pontos' de uma convolução), arrumada pela ordem em que se usa: por cada grupo de
        // até 'porVez' saídas, por ponto, por entrada.
        struct Matriz
        {
            int saidas = 0, entradas = 0, pontos = 1;
            std::vector<float> w;
            std::vector<float> bias;

            void prepara (int s, int e, int p) { saidas = s; entradas = e; pontos = p; w.assign ((size_t) (s * e * p * vezesPeso), 0.0f); bias.assign ((size_t) s, 0.0f); }
            void poe (int s, int e, int p, float valor)
            {
                const int g = s / porVez * porVez, largo = std::min (porVez, saidas - g);
                std::fill_n (w.begin() + (g * entradas * pontos + (p * entradas + e) * largo + (s - g)) * vezesPeso, vezesPeso, valor);
            }
        };
        struct Fila   // um anel por canal, com o princípio repetido no fim: lê-se sempre um pedaço seguido
        {
            int canais = 0, atras = 0, tamanho = 0, mascara = 0, passo = 0, escreve = 0;
            std::vector<float> x, quente;
        };
        struct Camada
        {
            Matriz conv, um;
            std::vector<float> mistura;
            int dilatacao = 1;
            Fila fila;
        };
        struct Grupo
        {
            FormaGrupo forma;
            Matriz entra, cabeca;
            std::vector<Camada> camadas;
            Fila filaCabeca;
        };

    public:
        WaveNetRapido (const std::vector<FormaGrupo>& formas, const std::vector<float>& pesos, double taxa) : DSP (1, 1, taxa)
        {
            size_t lido = 0;
            auto le = [&]
            {
                if (lido >= pesos.size())
                    throw std::runtime_error ("WaveNet: faltam pesos");
                return pesos[lido++];
            };
            auto leMatriz = [&] (Matriz& m, int s, int e, int p, bool bias)
            {
                m.prepara (s, e, p);
                for (int i = 0; i < s; ++i)
                    for (int j = 0; j < e; ++j)
                        for (int k = 0; k < p; ++k)
                            m.poe (i, j, k, le());
                if (bias)
                    for (auto& b : m.bias)
                        b = le();
            };
            aquecer = 1;
            for (const auto& f : formas)
            {
                grupos.emplace_back();
                auto& G = grupos.back();
                G.forma = f;
                maisCanais = std::max (maisCanais, f.canais);
                leMatriz (G.entra, f.canais, f.entrada, 1, false);
                for (const auto& c : f.camadas)
                {
                    G.camadas.emplace_back();
                    auto& L = G.camadas.back();
                    L.dilatacao = c.dilatacao;
                    leMatriz (L.conv, f.canais, f.canais, c.kernel, true);
                    for (int i = 0; i < f.canais; ++i)
                        L.mistura.push_back (le());
                    leMatriz (L.um, f.canais, f.canais, 1, true);
                    L.fila.canais = f.canais;
                    L.fila.atras = (c.kernel - 1) * c.dilatacao;
                    aquecer += L.fila.atras;
                }
                leMatriz (G.cabeca, f.cabeca, f.canais, f.cabecaKernel, f.cabecaBias);
                G.filaCabeca.canais = f.canais;
                G.filaCabeca.atras = (f.cabecaKernel - 1) * f.cabecaDilatacao;
                aquecer += G.filaCabeca.atras;
            }
            escala = le();
            if (lido != pesos.size())
                throw std::runtime_error ("WaveNet: pesos a mais");
            SetMaxBufferSize (0);
        }

        void process (NAM_SAMPLE** in, NAM_SAMPLE** out, int n) override
        {
            for (int pos = 0; pos < n; pos += pedaco)
                corre (in[0] + pos, out[0] + pos, std::min (pedaco, n - pos));
        }

        using DSP::prewarm;
        void prewarm (const NAM_SAMPLE* constante, NAM_SAMPLE* saida) override
        {
            if (GetMaxBufferSize() == 0)
                SetMaxBufferSize (NAM_DEFAULT_MAX_BUFFER_SIZE);
            const NAM_SAMPLE x = constante == nullptr ? (NAM_SAMPLE) 0 : constante[0];
            if (temQuente && x == quenteEntrada)
                cadaFila ([] (Fila& f) { enche (f); });
            else
            {
                std::array<NAM_SAMPLE, maxPedaco> e, s;
                e.fill (x);
                for (int falta = aquecer; falta > 0; falta -= pedaco)
                    corre (e.data(), s.data(), pedaco);
                quenteSaida = s[(size_t) pedaco - 1];
                cadaFila ([] (Fila& f) { lembra (f); });
                quenteEntrada = x;
                temQuente = true;
            }
            if (saida != nullptr)
                saida[0] = quenteSaida;
        }
        bool ConstantInputGivesConstantOutput() const override { return true; }
        int GetPrewarmSamples() override { return aquecer; }

    protected:
        void SetMaxBufferSize (int maximo) override
        {
            DSP::SetMaxBufferSize (maximo);
            pedaco = maximo > 0 ? std::min (maximo, maxPedaco) : maxPedaco;
            fio = pedaco + vias;
            for (auto* v : { &sinal, &soma, &outro })
                v->assign ((size_t) (maisCanais * fio), 0.0f);
            cond.assign ((size_t) fio, 0.0f);
            cadaFila ([this] (Fila& f)
            {
                f.tamanho = 1;
                while (f.tamanho < f.atras + pedaco)
                    f.tamanho *= 2;
                f.mascara = f.tamanho - 1;
                f.passo = f.tamanho + pedaco + vias;
                f.x.assign ((size_t) (f.canais * f.passo), 0.0f);
                f.quente.resize ((size_t) f.canais);
                f.escreve = f.atras & f.mascara;
            });
        }

    private:
        template <typename F>
        void cadaFila (F&& faz)
        {
            for (auto& G : grupos)
            {
                for (auto& L : G.camadas)
                    faz (L.fila);
                faz (G.filaCabeca);
            }
        }
        static void enche (Fila& f)
        {
            for (int c = 0; c < f.canais; ++c)
                std::fill_n (f.x.begin() + c * f.passo, f.passo, f.quente[(size_t) c]);
            f.escreve = f.atras & f.mascara;
        }
        static void lembra (Fila& f)
        {
            for (int c = 0; c < f.canais; ++c)
                f.quente[(size_t) c] = f.x[(size_t) (c * f.passo + ((f.escreve - 1) & f.mascara))];
        }
        void escreveFila (Fila& f, const float* x, int n) const
        {
            const int um = std::min (n, f.tamanho - f.escreve), espelho = f.escreve < pedaco ? std::min (um, pedaco - f.escreve) : 0;
            for (int c = 0; c < f.canais; ++c)
            {
                float* d = f.x.data() + c * f.passo;
                const float* s = x + c * fio;
                std::copy_n (s, um, d + f.escreve);
                std::copy_n (s, espelho, d + f.tamanho + f.escreve);
                std::copy_n (s + um, n - um, d);
                std::copy_n (s + um, n - um, d + f.tamanho);
            }
            f.escreve = (f.escreve + n) & f.mascara;
        }

        // z = bias + soma dos pontos e das entradas, 8 amostras de 'saidas' canais. Cada ponto k lê em x[k], com as
        // entradas de 'passo' em 'passo'. Devolve o sítio dos pesos seguintes. Com os registos à vista, um a um (sem o
        // Oito): é aqui que se gasta o tempo quase todo, e o compilador da Microsoft guarda os struct na pilha.
       #if defined (__AVX2__)
        template <int saidas>
        static const float* soma8 (const float* w, const float* const* x, int de, int pontos, int entradas, int passo, const float* bias, float* z)
        {
            __m256 a = _mm256_set1_ps (bias[0]), b = a, c = a, d = a, e = a, g = a;
            if constexpr (saidas > 1) b = _mm256_set1_ps (bias[1]);
            if constexpr (saidas > 2) c = _mm256_set1_ps (bias[2]);
            if constexpr (saidas > 3) d = _mm256_set1_ps (bias[3]);
            if constexpr (saidas > 4) e = _mm256_set1_ps (bias[4]);
            if constexpr (saidas > 5) g = _mm256_set1_ps (bias[5]);
            for (int k = 0; k < pontos; ++k)
            {
                const float* p = x[k] + de;
                for (int j = 0; j < entradas; ++j, p += passo, w += saidas)
                {
                    const __m256 o = _mm256_loadu_ps (p);
                    a = _mm256_fmadd_ps (o, _mm256_set1_ps (w[0]), a);
                    if constexpr (saidas > 1) b = _mm256_fmadd_ps (o, _mm256_set1_ps (w[1]), b);
                    if constexpr (saidas > 2) c = _mm256_fmadd_ps (o, _mm256_set1_ps (w[2]), c);
                    if constexpr (saidas > 3) d = _mm256_fmadd_ps (o, _mm256_set1_ps (w[3]), d);
                    if constexpr (saidas > 4) e = _mm256_fmadd_ps (o, _mm256_set1_ps (w[4]), e);
                    if constexpr (saidas > 5) g = _mm256_fmadd_ps (o, _mm256_set1_ps (w[5]), g);
                }
            }
            _mm256_storeu_ps (z, a);
            if constexpr (saidas > 1) _mm256_storeu_ps (z + 8, b);
            if constexpr (saidas > 2) _mm256_storeu_ps (z + 16, c);
            if constexpr (saidas > 3) _mm256_storeu_ps (z + 24, d);
            if constexpr (saidas > 4) _mm256_storeu_ps (z + 32, e);
            if constexpr (saidas > 5) _mm256_storeu_ps (z + 40, g);
            return w;
        }
       #else
        static __m128 maisVezes (__m128 z, __m128 w, __m128 x) { return _mm_add_ps (z, _mm_mul_ps (w, x)); }
        template <int saidas>
        static const float* soma8 (const float* w, const float* const* x, int de, int pontos, int entradas, int passo, const float* bias, float* z)
        {
            __m128 a0 = _mm_set1_ps (bias[0]), a1 = a0, b0 = a0, b1 = a0, c0 = a0, c1 = a0;
            if constexpr (saidas > 1) b0 = b1 = _mm_set1_ps (bias[1]);
            if constexpr (saidas > 2) c0 = c1 = _mm_set1_ps (bias[2]);
            for (int k = 0; k < pontos; ++k)
            {
                const float* p = x[k] + de;
                for (int j = 0; j < entradas; ++j, p += passo, w += saidas * vezesPeso)
                {
                    const __m128 x0 = _mm_loadu_ps (p), x1 = _mm_loadu_ps (p + 4);
                    const __m128 wa = _mm_loadu_ps (w);
                    a0 = maisVezes (a0, wa, x0); a1 = maisVezes (a1, wa, x1);
                    if constexpr (saidas > 1)
                    {
                        const __m128 wb = _mm_loadu_ps (w + 4);
                        b0 = maisVezes (b0, wb, x0); b1 = maisVezes (b1, wb, x1);
                    }
                    if constexpr (saidas > 2)
                    {
                        const __m128 wc = _mm_loadu_ps (w + 8);
                        c0 = maisVezes (c0, wc, x0); c1 = maisVezes (c1, wc, x1);
                    }
                }
            }
            _mm_storeu_ps (z, a0); _mm_storeu_ps (z + 4, a1);
            if constexpr (saidas > 1) { _mm_storeu_ps (z + 8, b0); _mm_storeu_ps (z + 12, b1); }
            if constexpr (saidas > 2) { _mm_storeu_ps (z + 16, c0); _mm_storeu_ps (z + 20, c1); }
            return w;
        }
       #endif
        // Os canais todos de 'm' para z (8 amostras seguidas por canal).
        static void aplica (const Matriz& m, const float* const* x, int de, int passo, float* z)
        {
            const float* w = m.w.data();
            for (int s = 0; s < m.saidas; s += porVez)
            {
                const float* b = m.bias.data() + s;
                float* zs = z + vias * s;
                switch (std::min (porVez, m.saidas - s))
                {
                    case 1:  w = soma8<1> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                    case 2:  w = soma8<2> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                    case 3:  w = soma8<3> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                   #if defined (__AVX2__)
                    case 4:  w = soma8<4> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                    case 5:  w = soma8<5> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                    case 6:  w = soma8<6> (w, x, de, m.pontos, m.entradas, passo, b, zs); break;
                   #endif
                    default: break;
                }
            }
        }

        static constexpr int maxPontos = 64, maxCanais = 32;
        void pontosDe (const Fila& f, int n, int pontos, int dilatacao, const float** p) const
        {
            for (int k = 0; k < pontos; ++k)
                p[k] = f.x.data() + ((f.escreve - n - (pontos - 1 - k) * dilatacao) & f.mascara);
        }

        void camada (Camada& L, bool leaky, int n)
        {
            const int canais = L.conv.saidas;
            const float* p[maxPontos];
            pontosDe (L.fila, n, L.conv.pontos, L.dilatacao, p);
            alignas (32) float z[maxCanais * vias], r[maxCanais * vias];
            const float* pz[] { z };
            for (int f = 0; f < n; f += vias)
            {
                aplica (L.conv, p, f, L.fila.passo, z);
                const Oito m = Oito::le (cond.data() + f);
                for (int c = 0; c < canais; ++c)
                {
                    const Oito a = Oito::le (z + vias * c).maisVezes (L.mistura[(size_t) c], m);
                    (leaky ? a.leaky() : a).escreve (z + vias * c);
                }
                if (! leaky)
                {
                    Eigen::Map<Eigen::Array<float, Eigen::Dynamic, 1>, Eigen::Aligned32> t (z, canais * vias);
                    t = t.tanh();
                }
                aplica (L.um, pz, 0, vias, r);
                for (int c = 0; c < canais; ++c)
                {
                    float* s = soma.data() + c * fio + f;
                    Oito::le (s).mais (Oito::le (z + vias * c)).escreve (s);
                    float* x = sinal.data() + c * fio + f;
                    Oito::le (x).mais (Oito::le (r + vias * c)).escreve (x);
                }
            }
        }

        // Uma matriz sobre um bloco inteiro: x (de 'passo' em 'passo') para saida (canais de 'fio' em 'fio').
        void bloco (const Matriz& m, const float* const* x, int passo, float* saida, int n) const
        {
            alignas (32) float z[maxCanais * vias];
            for (int f = 0; f < n; f += vias)
            {
                aplica (m, x, f, passo, z);
                for (int c = 0; c < m.saidas; ++c)
                    std::copy_n (z + vias * c, vias, saida + c * fio + f);
            }
        }

        void corre (const NAM_SAMPLE* in, NAM_SAMPLE* out, int n)
        {
            for (int f = 0; f < n; ++f)
                cond[(size_t) f] = (float) in[f];
            std::copy_n (cond.begin(), n, sinal.begin());
            std::fill (soma.begin(), soma.end(), 0.0f);
            for (auto& G : grupos)
            {
                // As entradas do grupo (a guitarra, ou as saídas do grupo de antes) para os canais dele.
                const float* ps[] { sinal.data() };
                bloco (G.entra, ps, fio, outro.data(), n);
                std::swap (sinal, outro);
                for (auto& L : G.camadas)
                {
                    escreveFila (L.fila, sinal.data(), n);
                    camada (L, G.forma.leaky, n);
                }
                // A cabeça: a soma das camadas passa a ser a soma de partida do grupo seguinte.
                const float* p[maxPontos];
                if (G.cabeca.pontos == 1)
                {
                    p[0] = soma.data();
                    bloco (G.cabeca, p, fio, outro.data(), n);
                }
                else
                {
                    escreveFila (G.filaCabeca, soma.data(), n);
                    pontosDe (G.filaCabeca, n, G.cabeca.pontos, G.forma.cabecaDilatacao, p);
                    bloco (G.cabeca, p, G.filaCabeca.passo, outro.data(), n);
                }
                std::swap (soma, outro);
            }
            for (int f = 0; f < n; ++f)
                out[f] = (NAM_SAMPLE) (soma[(size_t) f] * escala);
        }

        std::vector<Grupo> grupos;
        std::vector<float> sinal, soma, outro, cond;
        float escala = 1.0f;
        int maisCanais = 1, pedaco = maxPedaco, fio = maxPedaco + vias, aquecer = 0;
        bool temQuente = false;
        NAM_SAMPLE quenteEntrada = 0, quenteSaida = 0;
    };

    // Um WaveNet que o de cima sabe tocar? (preenche 'formas')
    bool conhece (const nlohmann::json& config, std::vector<FormaGrupo>& formas)
    {
        if (config.contains ("condition_dsp") && ! config["condition_dsp"].is_null())
            return false;
        const auto wc = parse_config_json (config, 48000.0);
        if (wc.with_head || wc.in_channels != 1 || wc.condition_dsp != nullptr)
            return false;
        int antes = 1, cabecaAntes = 0;
        for (const auto& a : wc.layer_array_params)
        {
            const auto n = a.dilations.size();
            if (a.input_size != antes || a.condition_size != 1 || a.bottleneck != a.channels || a.channels < 1 || a.channels > 32 || a.head_size < 1
                || a.head_size > 32 || a.groups_input != 1 || a.groups_input_mixin != 1 || ! a.layer1x1_params.active || a.layer1x1_params.groups != 1
                || a.head1x1_params.active || a.head_kernel_size < 1 || a.head_kernel_size > 64 || a.head_dilation < 1 || n == 0
                || a.kernel_sizes.size() != n || a.activation_configs.size() != n || a.gating_modes.size() != n || (cabecaAntes > 0 && cabecaAntes != a.channels))
                return false;
            for (const auto* f : { &a.conv_pre_film_params, &a.conv_post_film_params, &a.input_mixin_pre_film_params, &a.input_mixin_post_film_params,
                                   &a.activation_pre_film_params, &a.activation_post_film_params, &a._layer1x1_post_film_params, &a.head1x1_post_film_params })
                if (f->active)
                    return false;
            FormaGrupo g { a.input_size, a.channels, a.head_size, a.head_kernel_size, a.head_dilation, a.head_bias, false, {} };
            using T = activations::ActivationType;
            g.leaky = a.activation_configs[0].type == T::LeakyReLU;
            for (size_t i = 0; i < n; ++i)
            {
                const auto& at = a.activation_configs[i];
                if (a.gating_modes[i] != GatingMode::NONE || a.kernel_sizes[i] < 1 || a.kernel_sizes[i] > 64 || a.dilations[i] < 1
                    || at.type != (g.leaky ? T::LeakyReLU : T::Tanh) || (g.leaky && std::abs (at.negative_slope.value_or (0.01f) - kLeakySlope) > 1.0e-7f))
                    return false;
                g.camadas.push_back ({ a.kernel_sizes[i], a.dilations[i] });
            }
            antes = a.channels;
            cabecaAntes = a.head_size;
            formas.push_back (std::move (g));
        }
        return cabecaAntes == 1;
    }

    struct ConfigRapida final : public ModelConfig
    {
        std::vector<FormaGrupo> formas;
        std::unique_ptr<DSP> create (std::vector<float> pesos, double taxa) override { return std::make_unique<WaveNetRapido> (formas, pesos, taxa); }
    };
}
#endif

bool is_a2_shape (const nlohmann::json& config, int* canais)
{
   #if TONEDRAW_NAM_RAPIDO
    std::vector<FormaGrupo> formas;
    if (! tonedraw::namDeOrigem.load() && conhece (config, formas))
        return true;
   #endif
    return is_a2_shape_de_origem (config, canais);
}

std::unique_ptr<ModelConfig> create_a2_fast_config (const nlohmann::json& config, double sampleRate)
{
   #if TONEDRAW_NAM_RAPIDO
    auto c = std::make_unique<ConfigRapida>();
    if (! tonedraw::namDeOrigem.load() && conhece (config, c->formas))
        return c;
   #endif
    return create_a2_fast_config_de_origem (config, sampleRate);
}
}
}
}
