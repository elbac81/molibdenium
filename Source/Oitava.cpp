#include "Oitava.h"

namespace fx
{
// --- A voz do acorde (v1.08) ---

void VozDoAcorde::prepare (double sampleRate, bool meioPassoDepois)
{
    desfasada = meioPassoDepois;
    int ordem = 8;
    while ((1 << (ordem + 1)) <= (int) (0.1 * sampleRate))
        ++ordem;
    tamanho = 1 << ordem;
    // O dobro dos pontos (o resto a zeros), para cada pico cair no sítio certo.
    if (ordem < 14)
        ++ordem;
    pontos = 1 << ordem;
    passo = tamanho / sobreposicao;
    entre = tamanho / 32;
    fft = std::make_unique<FftRapida> (ordem);
    janelaHann.resize ((size_t) tamanho);
    for (int i = 0; i < tamanho; ++i)
        janelaHann[(size_t) i] = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * (i + 0.5) / tamanho);
    norma = 1.0f / (0.375f * (float) sobreposicao);   // a soma das janelas ao quadrado
    const auto meio = (size_t) pontos / 2 + 1;
    entra.assign ((size_t) pontos * 2, 0.0f);
    sai.assign ((size_t) pontos * 2, 0.0f);
    fila.assign ((size_t) tamanho, 0.0f);
    for (auto* v : { &forca, &fase, &faseNova, &antesRe, &antesIm })
        v->assign (meio, 0.0f);
    picos.reserve (meio);
    reset();
}

void VozDoAcorde::reset()
{
    for (auto* v : { &fila, &fase, &faseNova, &antesRe, &antesIm })
        std::fill (v->begin(), v->end(), 0.0f);
    falta = desfasada ? passo / 2 : passo;
    parte = seguidos = ler = 0;
}

float VozDoAcorde::process (const float* x, bool ouve, bool segue, double ratio, double atraso)
{
    const float y = fila[(size_t) ler];
    fila[(size_t) ler] = 0.0f;
    ler = (ler + 1) % tamanho;
    if (--falta <= 0)
    {
        falta = passo;
        if (ouve)
        {
            enche (x);
            segueAgora = segue || seguidos == 0;
            atrasoAgora = atraso;
            parte = 1;
        }
        else
            seguidos = 0;
    }
    else if (parte == 1 && falta == passo - entre / 2)
    {
        fft->direta (entra.data());
        parte = 2;
    }
    else if (parte == 2 && falta == passo - entre)
    {
        achaPicos();
        ratioAgora = ratio;
        parte = 3;
    }
    else if (parte == 3 && falta == passo - entre - entre / 2)
    {
        desloca (segueAgora, ratioAgora, atrasoAgora);
        parte = 4;
    }
    else if (parte == 4 && falta == passo - 2 * entre)
    {
        junta();
        parte = 0;
        seguidos = juce::jmin (seguidos + 1, sobreposicao);
    }
    return y;
}

void VozDoAcorde::enche (const float* x)
{
    // A fase zero no meio da janela.
    const int meia = tamanho / 2;
    std::fill (entra.begin(), entra.end(), 0.0f);
    for (int i = 0; i < meia; ++i)   // (em dois troços seguidos, para o compilador os fazer em SIMD)
        entra[(size_t) (pontos - meia + i)] = x[i] * janelaHann[(size_t) i];
    for (int i = meia; i < tamanho; ++i)
        entra[(size_t) (i - meia)] = x[i] * janelaHann[(size_t) i];
}

void VozDoAcorde::achaPicos()
{
    const int m = pontos / 2;
    float topo = 0.0f;
    for (int k = 0; k <= m; ++k)
    {
        const float re = entra[(size_t) (2 * k)], im = entra[(size_t) (2 * k + 1)];
        forca[(size_t) k] = re * re + im * im;
        topo = juce::jmax (topo, forca[(size_t) k]);
    }
    picos.clear();
    const int perto = juce::jmax (1, pontos / tamanho);
    const float chao = juce::jmax (1.0e-12f, topo * 1.0e-9f);
    for (int k = 2; k < m - perto; ++k)
    {
        const float f = forca[(size_t) k];
        bool pico = f > chao;
        for (int j = 1; j <= perto && pico; ++j)
            pico = f >= forca[(size_t) juce::jmax (0, k - j)] && f > forca[(size_t) (k + j)];
        if (pico)
            picos.push_back (k);
    }
}

void VozDoAcorde::desloca (bool segue, double ratio, double atraso)
{
    const int m = pontos / 2;
    std::fill (sai.begin(), sai.end(), 0.0f);
    std::copy (fase.begin(), fase.end(), faseNova.begin());
    constexpr double volta = juce::MathConstants<double>::twoPi;
    const auto vale = [&] (int a, int b)   // o ponto mais fraco entre dois picos: onde acaba a zona de um e começa a do outro
    {
        return a + (int) (std::min_element (forca.begin() + a, forca.begin() + b + 1) - (forca.begin() + a));
    };
    int de = 0;
    for (size_t i = 0; i < picos.size(); ++i)
    {
        const int k = picos[i], ate = i + 1 < picos.size() ? vale (k, picos[i + 1]) : m;
        // A frequência certa do pico, pelo que a fase andou desde a janela anterior.
        const double re = entra[(size_t) (2 * k)], im = entra[(size_t) (2 * k + 1)], ar = antesRe[(size_t) k], ai = antesIm[(size_t) k];
        double anda = std::atan2 (im * ar - re * ai, re * ar + im * ai) - volta * k * passo / pontos;
        anda -= volta * std::round (anda / volta);
        const double w = volta * k / pontos + anda / passo;
        // Quanto roda: o que a altura nova andou a mais, ou (enquanto não se ouve) o que falta para ficar com a fase da outra leitura.
        const double f = std::remainder (segue ? w * (0.5 * tamanho * (1.0 + ratio) + 2.0 * entre * ratio - atraso) : fase[(size_t) k] + (ratio - 1.0) * w * passo, volta);
        const int salto = (int) std::lround ((ratio - 1.0) * w * pontos / volta);
        const float gr = (float) std::cos (f), gi = (float) std::sin (f);
        for (int j = de; j < ate; ++j)
        {
            faseNova[(size_t) j] = (float) f;
            const int t = j + salto;
            if (t > 0 && t < m)
            {
                const float a = entra[(size_t) (2 * j)], b = entra[(size_t) (2 * j + 1)];
                sai[(size_t) (2 * t)] += a * gr - b * gi;
                sai[(size_t) (2 * t + 1)] += a * gi + b * gr;
            }
        }
        de = ate;
    }
    fase.swap (faseNova);
    for (int k = 0; k <= m; ++k)
    {
        antesRe[(size_t) k] = entra[(size_t) (2 * k)];
        antesIm[(size_t) k] = entra[(size_t) (2 * k + 1)];
    }
}

void VozDoAcorde::junta()
{
    const int meia = tamanho / 2;
    fft->inversa (sai.data());
    // A fila é circular: em troços seguidos (onde a fila dá a volta, e no meio da janela, onde está a fase zero).
    for (int i = 0; i < tamanho;)
    {
        const int onde = (ler + i) % tamanho, de = (i - meia + pontos) & (pontos - 1);
        const int quantas = juce::jmin (tamanho - i, tamanho - onde, i < meia ? meia - i : tamanho - i);
        float* f = fila.data() + onde;
        const float* h = janelaHann.data() + i;
        const float* s = sai.data() + de;
        for (int k = 0; k < quantas; ++k)
            f[k] += norma * h[k] * s[k];
        i += quantas;
    }
}

// --- A leitura para acordes (v1.08) ---

void LeituraAcordes::prepare (double sampleRate, double r, bool segunda)
{
    rate = sampleRate;
    setRatio (r);
    passo = juce::jmax (1, (int) std::round (sampleRate / 12000.0));
    tamanho = (int) (0.12 * sampleRate) + 64;
    tamanho += passo - tamanho % passo;
    tamanhoLento = tamanho / passo;
    som.assign ((size_t) tamanho * 2, 0.0f);
    lento.assign ((size_t) tamanhoLento * 2, 0.0f);
    marcas.assign ((size_t) (0.04 * sampleRate / passo) + 8, 0.0f);
    kLp = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 3500.0 / sampleRate));
    kRapida = (float) (1.0 - std::exp (-1.0 / (0.0007 * sampleRate)));
    kRapidaDesce = (float) (1.0 - std::exp (-1.0 / (0.012 * sampleRate)));
    kLenta = (float) (1.0 - std::exp (-1.0 / (0.03 * sampleRate)));
    kRatio = 1.0 - std::exp (-1.0 / (0.0025 * sampleRate));
    minimo = juce::jmax (32.0, 0.002 * sampleRate);
    voz.prepare (sampleRate, segunda);
    kForca = (float) (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
    reset();
}

void LeituraAcordes::reset()
{
    std::fill (som.begin(), som.end(), 0.0f);
    std::fill (lento.begin(), lento.end(), 0.0f);
    ratio = alvo;
    escritas = escritasLentas = 0;
    ataqueEm = 0;   // antes disto não há som: acima de 1 não se salta para lá
    faltaLento = 0;
    lp1 = lp2 = envRapida = envLenta = 0.0f;
    // A subir, começa com folga para o 1.º salto só vir ao fim de uns 30 ms, já com som para comparar (quem liga o pedal a meio
    // de uma nota espera esses 30 ms calado).
    atraso = atrasoDePartida();
    ouvia = true;
    atrasoNovo = atraso;
    semelhanca = 1.0f;
    transicao = falta = espera = 0;
    haAtaque = false;
    voz.reset();
    mexeuEm = 0;
    sujoEm = -1;
    sujos = 0;
    mistura = forcaSaltos = forcaVoz = 0.0f;
}

double LeituraAcordes::le (double atrasado) const
{
    // Cúbico de Hermite: a amostra lida há 'atrasado' amostras (a última escrita está a 0).
    const double pos = (double) tamanho - atrasado;
    const int i = (int) std::floor (pos);
    const double f = pos - i;
    const int agora = (int) ((escritas - 1) % tamanho);
    const float* s = som.data() + agora + i;   // entre agora + 1 e agora + tamanho: dentro da memória dupla
    const double a0 = s[-1], a1 = s[0], a2 = s[1], a3 = s[2];
    return a1 + 0.5 * f * (a2 - a0 + f * (2.0 * a0 - 5.0 * a1 + 4.0 * a2 - a3 + f * (3.0 * (a1 - a2) + a3 - a0)));
}

float LeituraAcordes::parecenca (const float* a, const float* b, int n)
{
    // Oito somas a par, para o compilador as pôr em paralelo.
    float ab[8] {}, aa[8] {}, bb[8] {};
    for (int i = 0; i + 8 <= n; i += 8)
        for (int k = 0; k < 8; ++k)
        {
            const float u = a[-i - k], v = b[-i - k];
            ab[k] += u * v;
            aa[k] += u * u;
            bb[k] += v * v;
        }
    float sab = 0.0f, saa = 0.0f, sbb = 0.0f;
    for (int k = 0; k < 8; ++k)
    {
        sab += ab[k];
        saa += aa[k];
        sbb += bb[k];
    }
    // Silêncio dos dois lados: encaixa em qualquer sítio.
    if (saa < 1.0e-9f && sbb < 1.0e-9f)
        return 1.0f;
    return sab / std::sqrt (saa * sbb + 1.0e-18f);
}

void LeituraAcordes::procura()
{
    const bool abaixo = ratio < 1.0;
    const int sentido = abaixo ? 1 : -1;
    const double saltoMax = 0.035 * rate;
    // A transição: 10 ms; muito acima da oitava encurta, porque a leitura se aproxima mais depressa da escrita.
    const double aproxima = std::abs (1.0 - ratio);
    int duracao = (int) (0.010 * rate / juce::jmax (1.0, ratio - 1.0));
    double saltoMin = juce::jmax (0.006 * rate, aproxima * duracao + 0.003 * rate);
    double limite = saltoMax;
    bool obriga;
    if (abaixo)
    {
        limite = juce::jmin (saltoMax, atraso - minimo - 2.0);
        if (limite < saltoMin + 2.0 * passo)
            return;
        obriga = atraso > minimo + saltoMax + 2.0;
    }
    else if (haAtaque && (double) (escritas - ataqueEm) < atraso - 0.0005 * rate)
    {
        // Entrou uma nota que a leitura ainda não alcançou. Se lá chegar com pouca folga, o salto seguinte só tinha o que estava
        // antes dela (um buraco logo a seguir ao ataque): salta-se já, ainda no som de antes, o que falta. Com folga a mais, a
        // nota chegava tarde: a leitura vai para a frente.
        haAtaque = false;
        const int curta = (int) (transicaoCurta * rate / juce::jmax (1.0, ratio - 1.0));
        const double precisa = juce::jmax (depoisDoAtaque * rate, curta * aproxima + 0.0015 * rate + 8.0 * passo);   // som depois do ataque para o salto curto
        const double folga = minimo + curta * aproxima + 2.0 + precisa * aproxima / ratio;         // o atraso ao chegar ao ataque
        const double idade = (double) (escritas - ataqueEm);
        const double chega = atraso - aproxima * (atraso - idade) / ratio;
        if (chega > folga + 0.002 * rate)
        {
            atrasoNovo = atraso - (chega - folga) * ratio;
            semelhanca = 0.0f;
            transicao = falta = juce::jmax (16, (int) juce::jmin (0.003 * rate, 0.8 * (atrasoNovo - idade) / ratio));
            return;
        }
        if (chega >= folga)
            return;
        duracao = juce::jmax (16, (int) juce::jmin (0.0025 * rate, 0.8 * (atraso - juce::jmax (2.0, idade)) / ratio));
        saltoMin = juce::jmax ((folga - chega) * ratio, 0.002 * rate);
        limite = saltoMin + 0.012 * rate;
        obriga = true;
    }
    else
    {
        if (atraso > minimo + duracao * aproxima + 2.0)
            return;
        obriga = true;
        // Não voltar para trás do último ataque, se couber: repetia-o, ou caía no silêncio de antes dele. Logo a seguir ao
        // ataque ainda há pouco som para onde saltar: espera-se até ao fim da folga e faz-se um salto curto.
        const double desdeAtaque = (double) (escritas - ataqueEm) - atraso;
        // (Com o ataque ainda à frente da leitura também se espera: a meio de uma transição ele apagava-se.)
        if (desdeAtaque > -atraso && desdeAtaque < saltoMin + 0.012 * rate)
        {
            const int curta = (int) (transicaoCurta * rate / juce::jmax (1.0, ratio - 1.0));
            if (atraso > minimo + curta * aproxima + 2.0)
                return;
            duracao = curta;
            saltoMin = curta * aproxima + 0.0015 * rate;
            if (desdeAtaque > saltoMin + 4.0 * passo)
                limite = juce::jmin (limite, desdeAtaque);
        }
        else if (desdeAtaque > 0.0)
            limite = juce::jmin (limite, desdeAtaque);
    }

    // A leitura que sai nunca passa a escrita a meio da transição.
    if (ratio > 1.0)
        duracao = juce::jlimit (16, duracao < 16 ? 16 : duracao, (int) ((atraso - 2.0) / aproxima));
    if (abaixo && haAtaque)
    {
        // Uma nota nova: a leitura vai já para ao pé da escrita, com uma transição curta.
        haAtaque = false;
        atrasoNovo = minimo + 0.004 * rate * (1.0 - ratio);
        semelhanca = 0.0f;
        transicao = falta = juce::jmax (16, (int) (0.003 * rate));
        return;
    }

    espera = abaixo ? (int) (0.002 * rate) : 0;   // acima, a folga gasta-se depressa: quem espera é o atraso
    const int n = 8 * juce::jmax (4, (int) (0.015 * rate / passo) / 8);
    const int agoraL = (int) ((escritasLentas - 1) % tamanhoLento) + tamanhoLento;
    const int aqui = (int) (atraso / passo);
    const auto ponto = [&] (int recuo) { return lento.data() + agoraL - recuo; };
    const int de = juce::jmax (1, (int) (saltoMin / passo)), ate = juce::jmin ((int) (limite / passo), (int) marcas.size() - 1);
    // Os troços têm de caber na memória (por segurança: com estes limites cabem sempre).
    if (aqui + n + (abaixo ? 0 : ate) + 4 >= tamanhoLento)
    {
        atrasoNovo = minimo + 0.015 * rate;
        semelhanca = 0.0f;
        transicao = falta = duracao;
        return;
    }
    // (v1.25) A energia do troço de agora é sempre a mesma, e a do outro só troca uma amostra de cada vez: por salto fica um só produto, um
    // terço das contas (eram 0,2 ms de seguida, a cada salto).
    {
        const float* aq = ponto (aqui);
        const float* bq = ponto (aqui - sentido * de);
        double saa = 0.0, sbb = 0.0;
        for (int i = 0; i < n; ++i)
        {
            saa += (double) aq[-i] * aq[-i];
            sbb += (double) bq[-i] * bq[-i];
        }
        for (int l = de; l <= ate; ++l)
        {
            float ab[8] {};
            for (int i = 0; i + 8 <= n; i += 8)
                for (int k = 0; k < 8; ++k)
                    ab[k] += aq[-i - k] * bq[-i - k];
            float sab = 0.0f;
            for (float v : ab)
                sab += v;
            marcas[(size_t) l] = saa < 1.0e-9 && sbb < 1.0e-9 ? 1.0f : sab / (float) std::sqrt (saa * juce::jmax (0.0, sbb) + 1.0e-18);
            // O troço seguinte: para a frente (sentido 1) entra a amostra a seguir e sai a mais antiga; para trás, ao contrário.
            const float sai = sentido > 0 ? bq[-(n - 1)] : bq[0];
            bq += sentido;
            const float entra = sentido > 0 ? bq[0] : bq[-(n - 1)];
            sbb += (double) entra * entra - (double) sai * sai;
        }
    }
    // O melhor pico; os saltos compridos pagam um pouco (o atraso que custam).
    float melhor = -9.0f;
    int salto = -1;
    const float custo = 0.02f * 100.0f * (float) passo / (float) rate;
    for (int l = de + 1; l < ate; ++l)
        if (marcas[(size_t) l] >= marcas[(size_t) (l - 1)] && marcas[(size_t) l] >= marcas[(size_t) (l + 1)])
        {
            const float c = marcas[(size_t) l] - custo * (float) l;
            if (c > melhor)
            {
                melhor = c;
                salto = l;
            }
        }
    if (salto < 0)
    {
        if (! obriga)
            return;
        salto = juce::jmax (de, juce::jmin (ate, de + 1));
    }

    // À amostra, à volta do pico.
    const int agora = (int) ((escritas - 1) % tamanho) + tamanho, aquiF = (int) atraso, nF = n * passo / 8 * 8;
    const auto pontoF = [&] (int recuo) { return som.data() + agora - recuo; };
    const auto c = [&] (int l) { return parecenca (pontoF (aquiF), pontoF (aquiF - sentido * l), nF); };
    const int centro = salto * passo, a = juce::jmax ((int) saltoMin, centro - passo - 1), b = juce::jmin ((int) limite - 1, centro + passo + 1);
    float m = -2.0f, antes = 0.0f, depois = 0.0f, ultimo = -2.0f;
    int fino = centro;
    bool pedeDepois = false;
    for (int l = a; l <= b; ++l)
    {
        const float v = c (l);
        if (pedeDepois)
        {
            depois = v;
            pedeDepois = false;
        }
        if (v > m)
        {
            m = v;
            fino = l;
            antes = ultimo;
            depois = -2.0f;
            pedeDepois = true;
        }
        ultimo = v;
    }
    // Quanto mais atraso já há, menos se exige do encaixe.
    const double cheio = atraso / (minimo + saltoMax);
    if (! obriga && m < 0.985 * (1.0 - 0.5 * cheio * cheio))
        return;
    double fracao = 0.0;
    if (antes > -2.0f && depois > -2.0f && antes - 2.0f * m + depois < 0.0f)
        fracao = juce::jlimit (-0.5, 0.5, 0.5 * (double) (antes - depois) / (double) (antes - 2.0f * m + depois));
    atrasoNovo = atraso - sentido * (fino + fracao);
    semelhanca = juce::jlimit (0.0f, 1.0f, m);
    transicao = falta = duracao;
    // Um acorde: dois encaixes maus depois do mesmo ataque.
    if (escritas - mexeuEm > (juce::int64) (0.03 * rate))
    {
        sujos = juce::jlimit (0, 2, sujos + (semelhanca < encaixeSujo ? 1 : -1));
        if (semelhanca < encaixeSujo && sujos == 2)
            sujoEm = escritas;
    }
}

float LeituraAcordes::process (float x, bool ouve)
{
    const auto i = (size_t) (escritas % tamanho);
    som[i] = som[i + (size_t) tamanho] = x;
    ++escritas;
    lp1 += kLp * (x - lp1);
    lp2 += kLp * (lp1 - lp2);
    if (--faltaLento <= 0)
    {
        faltaLento = passo;
        const auto j = (size_t) (escritasLentas % tamanhoLento);
        lento[j] = lento[j + (size_t) tamanhoLento] = lp2;
        ++escritasLentas;
    }
    // Um ataque: o som de agora a passar bem acima do que havia.
    const float a = std::abs (x);
    envRapida += (a > envRapida ? kRapida : kRapidaDesce) * (a - envRapida);
    if (escritas > (juce::int64) (0.03 * rate) && envRapida > 2.5f * envLenta + 0.002f && escritas - ataqueEm > (juce::int64) (0.05 * rate))
    {
        ataqueEm = escritas;
        haAtaque = true;
        espera = 0;
        // A subir, com um salto a meio: a leitura que sai apanhava o ataque e apagava-se, e a que entra dava-o outra vez. A
        // transição acaba antes de ela lá chegar.
        const int resta = (int) ((atraso - 2.0) / ratio);
        if (falta > 0 && ratio > 1.0 && falta > resta)
        {
            transicao = juce::jmax (1, (int) std::lround ((double) transicao * juce::jmax (8, resta) / falta));
            falta = juce::jmin (transicao, juce::jmax (8, resta));
        }
    }
    // Um ataque mais fraco, ou as cordas a calarem-se: a VozDoAcorde sai já, que só os dava tarde.
    if (ataqueEm == escritas || (escritas - mexeuEm > (juce::int64) (0.03 * rate) && (envRapida > 1.8f * envLenta + 0.002f || envRapida < 0.4f * envLenta)))
    {
        mexeuEm = escritas;
        sujos = 0;
    }
    // Nos primeiros 30 ms não há «antes» com que comparar: ligar a meio de uma nota não é um ataque.
    if (escritas < (juce::int64) (0.03 * rate))
        envLenta = envRapida;
    else
        envLenta += kLenta * (envRapida - envLenta);
    if (haAtaque && escritas - ataqueEm > (juce::int64) (0.02 * rate))
        haAtaque = false;

    if (ratio != alvo)
    {
        ratio += kRatio * (alvo - ratio);
        if (std::abs (alvo - ratio) < 1.0e-5)
            ratio = alvo;
    }

    // (v1.25) Ninguém a ouve (o Octaver só com a oitava abaixo): o som e os ataques continuam a guardar-se, e mais nada. Ao voltar, parte da
    // folga do costume, já com o som todo na memória.
    if (! ouve)
    {
        if (ouvia)
        {
            voz.reset();
            sujoEm = -1;
            sujos = transicao = falta = 0;
            mistura = forcaSaltos = forcaVoz = 0.0f;
            ouvia = false;
        }
        return 0.0f;
    }
    if (! ouvia)
    {
        ouvia = true;
        atraso = atrasoNovo = atrasoDePartida();
        semelhanca = 1.0f;
        espera = 0;
    }

    if (falta == 0 && ratio != 1.0 && --espera <= 0)
        procura();

    const float y = salta();
    // A VozDoAcorde só analisa quando houve um acorde há menos de 2 s: com notas soltas não gasta nada.
    const float v = voz.process (som.data() + ((escritas - 1) % tamanho) + tamanho - voz.janela() + 1, sujoEm >= 0 && escritas - sujoEm < (juce::int64) (2.0 * rate),
                                 mistura <= 0.0f, ratio, falta > 0 ? atrasoNovo : atraso);
    const bool quer = escritas - mexeuEm > (juce::int64) (depoisDoAtaqueAcorde * rate) && voz.cheia() && (mistura > 0.0f || sujos == 2);
    mistura = juce::jlimit (0.0f, 1.0f, mistura + (quer ? 1.0f / (float) (entraEm * rate) : -1.0f / (float) (saiEm * rate)));
    forcaSaltos += kForca * (y * y - forcaSaltos);
    forcaVoz += kForca * (v * v - forcaVoz);
    if (mistura <= 0.0f)
        return y;
    // A VozDoAcorde ouve 85 ms de cada vez: quando o acorde se cala, a cauda dela ficava. Passado 1 dB acima da outra leitura, desce com ela.
    const float cauda = forcaVoz > 1.26f * forcaSaltos ? std::sqrt (1.26f * forcaSaltos / forcaVoz) : 1.0f;
    const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * mistura);
    return y + g * (cauda * v - y);
}

float LeituraAcordes::salta()
{
    double y = le (atraso);
    if (falta > 0)
    {
        const double t = 1.0 - (double) falta / transicao;
        const double g = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * t), h = 1.0 - g;
        y = (h * y + g * le (atrasoNovo)) / std::sqrt (g * g + h * h + 2.0 * g * h * semelhanca);
        atrasoNovo = juce::jlimit (2.0, (double) tamanho - 4.0, atrasoNovo + 1.0 - ratio);
        if (--falta == 0)
        {
            atraso = atrasoNovo;
            return (float) y;
        }
    }
    atraso = juce::jlimit (2.0, (double) tamanho - 4.0, atraso + 1.0 - ratio);
    return (float) y;
}

// --- O período rápido ---

void PeriodoRapido::prepare (double sampleRate)
{
    rate = sampleRate;
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 60.0 / sampleRate);
    lpCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 500.0 / sampleRate));
    envSobe = (float) (1.0 - std::exp (-1.0 / (0.0005 * sampleRate)));
    envDesce = (float) (1.0 - std::exp (-1.0 / (0.03 * sampleRate)));
    reset();
}

void PeriodoRapido::reset()
{
    hpState = hpPrev = lp1 = lp2 = env = anterior = hz = 0.0f;
    armado = false;
    desde = ultimo = semNota = 0;
}

void PeriodoRapido::push (float x)
{
    hpState = hpCoef * (hpState + x - hpPrev);
    hpPrev = x;
    lp1 += lpCoef * (hpState - lp1);
    lp2 += lpCoef * (lp1 - lp2);
    const float a = std::abs (lp2);
    env += (a > env ? envSobe : envDesce) * (a - env);
    ++desde;
    if (! armado && lp2 < -0.2f * env && env > 1.0e-4f)
        armado = true;
    else if (armado && lp2 >= 0.0f && anterior < 0.0f)
    {
        armado = false;
        // A passagem por zero, com a fração da amostra (interpolação linear).
        const int periodo = desde;
        desde = 0;
        if (periodo > rate / 1500.0 && periodo < rate / 40.0)
        {
            if (ultimo > 0 && std::abs (periodo - ultimo) < 0.05 * ultimo)
            {
                hz = (float) (rate / (0.5 * (periodo + ultimo)));
                semNota = 0;
            }
            ultimo = periodo;
        }
        else
            ultimo = 0;
    }
    anterior = lp2;
    // Sem passagens há mais de 30 ms (ou sem guitarra): deixa de saber.
    if (desde > (int) (0.03 * rate) || env < 1.0e-4f)
    {
        if (++semNota > 8)
            hz = 0.0f;
        ultimo = desde > (int) (0.03 * rate) ? 0 : ultimo;
    }
}

// --- Moderno: a oitava abaixo ---

void OitavaGrave::Svf::set (double hz, double sr, double q)
{
    const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, sr * 0.45, hz) / sr);
    const double kk = 1.0 / q;
    const double b1 = 1.0 / (1.0 + g * (g + kk));
    k = (float) kk;
    a1 = (float) b1;
    a2 = (float) (g * b1);
    a3 = (float) (g * g * b1);
}

void OitavaGrave::prepare (double sampleRate)
{
    rate = sampleRate;
    // As envolventes (da guitarra até 1,5 kHz e da fundamental): sobem em 0,5 ms, descem em 40 ms.
    envSobe = (float) (1.0 - std::exp (-1.0 / (0.0005 * sampleRate)));
    envDesce = (float) (1.0 - std::exp (-1.0 / (0.04 * sampleRate)));
    lpEntradaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1500.0 / sampleRate));
    // O centro do filtro anda em ~1,5 ms (em oitavas).
    passoCentro = (float) (1.0 - std::exp (-1.0 / (0.0015 * sampleRate)));
    reset();
}

void OitavaGrave::reset()
{
    alvo = centro = 70.0f;
    faltaSintonizar = 0;
    antes.ic1 = antes.ic2 = quadratura.ic1 = quadratura.ic2 = 0.0f;
    hp = hpPrev = 0.0f;
    bAnterior = 0.0f;
    sinal = 1.0f;
    envolvente = fundamental = lpEntrada = porta = saida = 0.0f;
    sintoniza();
}

void OitavaGrave::sintoniza()
{
    // O filtro de quadratura no centro (Q 0,7: passa a nota inteira, mesmo desafinado); antes dele
    // um passa-baixo a 1,4 x (tira os harmónicos de cima) e um passa-alto de 1.ª ordem a 0,4 x
    // (o ronco e o ruído grave).
    quadratura.set (centro, rate, 0.7);
    antes.set (1.4 * centro, rate, 0.7071);
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 0.4 * centro / rate);
    // A saída perde as pontas finas da onda acima de ~12 x a oitava.
    saidaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (rate * 0.4, 8.0 * centro) / rate));
}

float OitavaGrave::process (float x, float hz, float cor)
{
    // O filtro vai para 0,75 x a nota (em oitavas, sem saltos); sem nota fica onde está.
    if (hz > 0.0f)
        alvo = juce::jlimit (40.0f, 1500.0f, 0.75f * hz);
    if (--faltaSintonizar <= 0)
    {
        faltaSintonizar = 16;
        if (std::abs (alvo - centro) > 0.002f * centro)
        {
            centro *= std::pow (alvo / centro, juce::jmin (1.0f, 16.0f * passoCentro));
            sintoniza();
        }
    }

    // A fundamental: passa-baixo, passa-alto e o filtro de quadratura.
    float bpAntes = 0.0f;
    const float lp = antes.tick (x, bpAntes);
    hp = hpCoef * (hp + lp - hpPrev);
    hpPrev = lp;
    float a = 0.0f;
    const float b = -quadratura.tick (hp, a);   // a: passa-banda; -b: passa-baixo, 90 graus atrás

    // Fase / 2, com o flip-flop na passagem por pi (a < 0, b a mudar de sinal).
    const float r2 = a * a + b * b;
    const float inv = r2 > 1.0e-30f ? 1.0f / std::sqrt (r2) : 0.0f;
    if (a < 0.0f && ((b < 0.0f) != (bAnterior < 0.0f)))
        sinal = -sinal;
    bAnterior = b;
    const float meioCos = 0.5f * a * inv;
    const float c = std::sqrt (juce::jmax (0.0f, 0.5f + meioCos));
    const float d = std::copysign (std::sqrt (juce::jmax (0.0f, 0.5f - meioCos)), b);
    const float er = sinal * (a * c + b * d);
    const float r = r2 * inv;

    // O volume: a envolvente da guitarra (picos, sobe em 0,5 ms, desce em 40 ms), não o da
    // fundamental filtrada: no ataque o filtro ainda pode estar longe da nota (a divisão já está
    // certa, mas a fundamental sai fraca), e numa guitarra com a fundamental fraca a oitava ficava
    // sem corpo. A fundamental só serve de confiança: com ela 30 dB abaixo da guitarra ou mais
    // (sem nota, ruído) a oitava desce na mesma proporção.
    const float ax = std::abs (lpEntrada += lpEntradaCoef * (x - lpEntrada));
    envolvente += (ax > envolvente ? envSobe : envDesce) * (ax - envolvente);
    fundamental += (r > fundamental ? envSobe : envDesce) * (r - fundamental);
    const float confianca = juce::jmin (1.0f, 30.0f * fundamental / (envolvente + 1.0e-12f));
    // A porta: abaixo de ~-74 dBFS a oitava cala-se (expansor suave): o ruído e o fim das notas
    // não dão uma oitava de ruído.
    constexpr float limiar = 2.0e-4f;
    porta = confianca * envolvente * envolvente / (envolvente * envolvente + limiar * limiar);

    // A onda arredondada para o quadrado: tanh (k u) / tanh (k) sobre a onda normalizada (até à
    // v0.49 era o botão Cor; o Moderno ficou com a de origem, 0,3, e o Clássico tem a sua).
    const float k = 0.3f + 4.0f * cor;
    const float u = er * inv;
    // Onde a fundamental quase se anula (um harmónico forte a passar o filtro) a fase roda muito
    // depressa: com o volume da guitarra isso dava um estalo por período. O volume segue também
    // as descidas fundas (r abaixo de 25 % da sua envolvente), como seguia quando era só r.
    const float volume = envolvente * juce::jmin (1.0f, 4.0f * r / (fundamental + 1.0e-12f));
    const float onda = volume * std::tanh (k * u) / std::tanh (k);
    saida += saidaCoef * (onda - saida);
    return porta * saida;
}
}
