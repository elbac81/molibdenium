#pragma once

// O que os dois motores NAM têm em comum (ver NamMotor.h): ler um .nam com o NeuralAmpModelerCore.
// Inclui-se num só .cpp de cada binário: NamMotor.cpp (no programa) e NamAvx2Dll.cpp (na DLL).

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/container.h"
#include "NAM/convnet.h"
#include "NAM/linear.h"
#include "NAM/lstm.h"
#include "NAM/sequential.h"
#include "NAM/wavenet/model.h"
#include "NAM/nam_file.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>

namespace
{
    // Cada arquitetura do NAM regista-se com um objeto estático no seu próprio .cpp. Numa
    // biblioteca estática, o linker deita fora os .cpp que ninguém referencia, e o registo
    // perde-se ("No config parser registered for architecture"). Referenciar aqui as funções
    // create_config obriga o linker a incluí-los.
    using CreateConfig = std::unique_ptr<nam::ModelConfig> (*) (const nlohmann::json&, double);
    [[maybe_unused]] volatile CreateConfig architectures[] = {
        &nam::wavenet::create_config,
        &nam::linear::create_config,
        &nam::convnet::create_config,
        &nam::lstm::create_config,
        &nam::container::create_config,
        &nam::sequential::create_config,
    };

    // --- Conferir o ficheiro antes de o dar ao NAM ---
    // O NAM confia no ficheiro: num WaveNet ou num LSTM com pesos a menos lê para lá do fim da
    // lista (pode rebentar o programa), pesos NaN ou infinitos dão NaN à saída, e uma arquitetura
    // absurda (milhões de canais, dilatações enormes) pede memória sem fim. Isto apanha esses
    // casos e diz porquê; o resto (arquiteturas novas) continua a ser o NAM a decidir.

    constexpr std::uintmax_t tamanhoMaximoNam = 200u * 1024u * 1024u;   // os maiores modelos têm poucos MB

    // Um inteiro do config entre 'minimo' e 'maximo' (o JSON pode trazer texto, negativos, 1e30...).
    bool inteiro (const nlohmann::json& config, const char* chave, long long minimo, long long maximo, long long& valor,
                  std::string& erro, long long omissao = -1)
    {
        const auto it = config.find (chave);
        if (it == config.end())
        {
            if (omissao >= 0)
            {
                valor = omissao;
                return true;
            }
            erro = std::string ("falta \"") + chave + "\" na configuração";
            return false;
        }
        if (! it->is_number_integer() || it->get<long long>() < minimo || it->get<long long>() > maximo)
        {
            erro = std::string ("\"") + chave + "\" fora dos limites";
            return false;
        }
        valor = it->get<long long>();
        return true;
    }

    // Valores absurdos em qualquer ponto da configuração (também nos submodelos): canais, núcleos,
    // dilatações e camadas grandes demais pedem gigabytes ao NAM.
    bool configRazoavel (const nlohmann::json& v, std::string& erro, int profundidade = 0)
    {
        if (profundidade > 32)
        {
            erro = "configuração encaixada demais";
            return false;
        }
        if (v.is_object())
        {
            for (auto it = v.begin(); it != v.end(); ++it)
            {
                const auto& chave = it.key();
                const auto& valor = it.value();
                long long limite = 0;
                if (chave == "channels" || chave == "hidden_size" || chave == "head_size" || chave == "input_size"
                    || chave == "condition_size" || chave == "in_channels" || chave == "out_channels" || chave == "bottleneck")
                    limite = 4096;
                else if (chave == "kernel_size" || chave == "num_layers")
                    limite = 1024;
                else if (chave == "dilations" || chave == "kernel_sizes")
                {
                    if (! valor.is_array() || valor.size() > 4096)
                    {
                        erro = "\"" + chave + "\" inválido";
                        return false;
                    }
                    for (const auto& d : valor)
                        if (! d.is_number_integer() || d.get<long long>() < 0 || d.get<long long>() > 65536)
                        {
                            erro = "\"" + chave + "\" fora dos limites";
                            return false;
                        }
                    continue;
                }
                if (limite > 0 && valor.is_number() && (! valor.is_number_integer() || valor.get<long long>() < 0
                                                        || valor.get<long long>() > limite))
                {
                    erro = "\"" + chave + "\" fora dos limites";
                    return false;
                }
                if ((valor.is_object() || valor.is_array()) && ! configRazoavel (valor, erro, profundidade + 1))
                    return false;
            }
        }
        else if (v.is_array())
        {
            for (const auto& e : v)
                if ((e.is_object() || e.is_array()) && ! configRazoavel (e, erro, profundidade + 1))
                    return false;
        }
        return true;
    }

    // Quantos pesos tem de ter o modelo (-1 se não se sabe calcular: fica o NAM a conferir).
    // O LSTM e o WaveNet clássico (o "A1" do treinador oficial, quase todos os .nam que há).
    long long pesosEsperados (const std::string& arquitetura, const nlohmann::json& config, std::string& erro)
    {
        if (arquitetura == "LSTM")
        {
            long long camadas = 0, entrada = 0, h = 0, saidas = 0;
            if (! inteiro (config, "num_layers", 1, 64, camadas, erro) || ! inteiro (config, "input_size", 1, 4096, entrada, erro)
                || ! inteiro (config, "hidden_size", 1, 4096, h, erro) || ! inteiro (config, "out_channels", 1, 64, saidas, erro, 1))
                return -2;
            long long total = 0;
            for (long long l = 0; l < camadas; ++l)
                total += 4 * h * ((l == 0 ? entrada : h) + h) + 4 * h + h + h;   // pesos, bias, h e c iniciais
            return total + saidas * h + saidas;                                 // a cabeça
        }
        if (arquitetura == "WaveNet")
        {
            static const char* const doTopo[] = { "layers", "head", "head_scale" };
            static const char* const daCamada[] = { "input_size", "condition_size", "head_size", "channels", "kernel_size",
                                                    "dilations", "activation", "gated", "head_bias" };
            auto so = [] (const nlohmann::json& o, const auto& chaves)
            {
                if (! o.is_object())
                    return false;
                for (auto it = o.begin(); it != o.end(); ++it)
                    if (std::find_if (std::begin (chaves), std::end (chaves), [&] (const char* c) { return it.key() == c; }) == std::end (chaves))
                        return false;
                return true;
            };
            const auto camadas = config.find ("layers");
            if (! so (config, doTopo) || camadas == config.end() || ! camadas->is_array() || camadas->empty()
                || ! config.value ("head", nlohmann::json()).is_null())
                return -1;   // um WaveNet mais novo (A2, FiLM, condição...): confere o NAM
            long long total = 1;   // head_scale
            for (const auto& la : *camadas)
            {
                if (! so (la, daCamada) || ! la.contains ("dilations") || ! la["dilations"].is_array())
                    return -1;
                long long entrada = 0, cond = 0, cabeca = 0, c = 0, k = 0;
                if (! inteiro (la, "input_size", 1, 4096, entrada, erro) || ! inteiro (la, "condition_size", 1, 4096, cond, erro)
                    || ! inteiro (la, "head_size", 1, 4096, cabeca, erro) || ! inteiro (la, "channels", 1, 4096, c, erro)
                    || ! inteiro (la, "kernel_size", 1, 1024, k, erro))
                    return -2;
                const auto gated = la.find ("gated");
                const auto bias = la.find ("head_bias");
                if ((gated != la.end() && ! gated->is_boolean()) || (bias != la.end() && ! bias->is_boolean()))
                    return -1;
                const long long meio = (gated != la.end() && gated->get<bool>()) ? 2 * c : c;
                const long long porCamada = c * meio * k + meio   // a convolução dilatada (com bias)
                                          + cond * meio           // a mistura com a entrada
                                          + c * c + c;            // o 1x1 (com bias)
                total += entrada * c                              // o "rechannel" (sem bias)
                       + porCamada * (long long) la["dilations"].size()
                       + c * cabeca + ((bias != la.end() && bias->get<bool>()) ? cabeca : 0);   // a cabeça
            }
            return total;
        }
        return -1;
    }

    // Confere um modelo (e os submodelos, se for um contentor). false com a razão em 'erro'.
    bool confereModelo (const nlohmann::json& j, std::string& erro, int profundidade = 0)
    {
        if (profundidade > 8 || ! j.is_object())
        {
            erro = "não é um modelo";
            return false;
        }
        const auto arquitetura = j.find ("architecture");
        const auto pesos = j.find ("weights");
        const auto config = j.find ("config");
        const auto versao = j.find ("version");
        if (arquitetura == j.end() || ! arquitetura->is_string() || versao == j.end() || ! versao->is_string())
        {
            erro = "falta a arquitetura ou a versão";
            return false;
        }
        if (pesos == j.end() || ! pesos->is_array())
        {
            erro = "faltam os pesos";
            return false;
        }
        if (config == j.end() || ! (config->is_object() || config->is_null()))
        {
            erro = "falta a configuração";
            return false;
        }
        for (const auto& w : *pesos)
            if (! w.is_number() || ! std::isfinite (w.get<double>()) || std::abs (w.get<double>()) > 1.0e30)
            {
                erro = "há pesos que não são números (NaN, infinito ou texto)";
                return false;
            }
        if (const auto sr = j.find ("sample_rate"); sr != j.end() && ! sr->is_null()
            && (! sr->is_number() || ! std::isfinite (sr->get<double>()) || sr->get<double>() < 0.0 || sr->get<double>() > 1.0e6))
        {
            erro = "taxa de amostragem inválida";
            return false;
        }
        if (config->is_object())
        {
            if (! configRazoavel (*config, erro))
                return false;
            const auto esperados = pesosEsperados (arquitetura->get<std::string>(), *config, erro);
            if (esperados == -2)
                return false;
            if (esperados >= 0 && esperados != (long long) pesos->size())
            {
                erro = "tem " + std::to_string (pesos->size()) + " pesos e a arquitetura pede " + std::to_string (esperados);
                return false;
            }
            // Os submodelos de um contentor (SlimmableContainer) são modelos completos.
            if (const auto sub = config->find ("submodels"); sub != config->end() && sub->is_array())
                for (const auto& s : *sub)
                    if (s.is_object() && s.contains ("model") && ! confereModelo (s["model"], erro, profundidade + 1))
                        return false;
        }
        return true;
    }

    // O tamanho de um modelo A2 (v0.65): um "SlimmableContainer" com submodelos de vários
    // tamanhos, cada um com o seu "max_value" (o A2 oficial traz o Lite até 0,5 e o Full até 1).
    // 'tamanho' de 0 (o mais pequeno) a 1 (o maior, que é o que o NAM escolhe sozinho). A loudness
    // passa a ser a do submodelo que toca: a do contentor é a do maior, e o Lite do exemplo soa
    // 2,3 dB mais alto (a normalização da saída tem de seguir quem toca). Outros modelos ficam.
    void aplicaTamanho (nam::DSP& dsp, const nlohmann::json& j, double tamanho)
    {
        if (tamanho >= 1.0 || ! j.is_object())
            return;
        const auto arquitetura = j.find ("architecture");
        if (arquitetura == j.end() || ! arquitetura->is_string() || arquitetura->get<std::string>() != "SlimmableContainer")
            return;
        auto* reduzivel = dynamic_cast<nam::SlimmableModel*> (&dsp);
        const auto config = j.find ("config");
        if (reduzivel == nullptr || config == j.end() || ! config->is_object())
            return;
        reduzivel->SetSlimmableSize (tamanho);
        // O submodelo escolhido: o primeiro com max_value acima do tamanho (ordenados, como o
        // NAM confere ao carregar); se nenhum, o último.
        const auto sub = config->find ("submodels");
        if (sub == config->end() || ! sub->is_array() || sub->empty())
            return;
        const nlohmann::json* escolhido = &sub->back();
        for (const auto& s : *sub)
            if (s.is_object() && s.contains ("max_value") && s["max_value"].is_number() && tamanho < s["max_value"].get<double>())
            {
                escolhido = &s;
                break;
            }
        if (! escolhido->is_object() || ! escolhido->contains ("model"))
            return;
        const auto& modelo = (*escolhido)["model"];
        if (modelo.is_object() && modelo.contains ("metadata") && modelo["metadata"].is_object())
            if (const auto l = modelo["metadata"].find ("loudness"); l != modelo["metadata"].end() && l->is_number())
                if (const double v = l->get<double>(); std::isfinite (v))
                    dsp.SetLoudness (v);
    }

    // nullptr (e a razão em 'erro', em UTF-8) se o ficheiro não for um modelo que o motor carregue.
    // 'tamanhoA2': o dos modelos A2 (ver aplicaTamanho); 1 = o maior.
    std::unique_ptr<nam::DSP> carregaDsp (const std::filesystem::path& ficheiro, std::string& erro, double tamanhoA2 = 1.0)
    {
        try
        {
            std::error_code ec;
            const auto tamanho = std::filesystem::file_size (ficheiro, ec);
            if (ec || tamanho == 0)
            {
                erro = "Modelo inválido: o ficheiro está vazio ou não se lê.";
                return nullptr;
            }
            if (tamanho > tamanhoMaximoNam)
            {
                erro = "Modelo inválido: o ficheiro é grande demais.";
                return nullptr;
            }
            const auto j = nam::validate_nam_file (ficheiro);
            std::string razao;
            if (! confereModelo (j, razao))
            {
                erro = "Modelo estragado: " + razao + ".";
                return nullptr;
            }
            if (auto dsp = nam::get_dsp (j))
            {
                aplicaTamanho (*dsp, j, tamanhoA2);
                return dsp;
            }
            erro = "Modelo inválido.";
        }
        catch (const std::exception& e)
        {
            erro = std::string ("Modelo inválido: ") + e.what();
        }
        catch (...)
        {
            erro = "Modelo inválido.";
        }
        return nullptr;
    }
}
