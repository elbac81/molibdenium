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

    // nullptr (e a razão em 'erro', em UTF-8) se o ficheiro não for um modelo que o motor carregue.
    std::unique_ptr<nam::DSP> carregaDsp (const std::filesystem::path& ficheiro, std::string& erro)
    {
        try
        {
            if (auto dsp = nam::get_dsp (ficheiro))
                return dsp;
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
