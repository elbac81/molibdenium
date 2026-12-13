#include "Atualizar.h"
#include "Lingua.h"
#include "Palco.h"
#include "PastaUtilizador.h"

#include <juce_cryptography/juce_cryptography.h>
#include <vector>

#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

using lingua::T;

namespace atualizacao
{
#if JUCE_WINDOWS
namespace { juce::int64 idDesteProcesso(); bool lancaEscondido (const juce::String& linhaDeComando); }
#endif

bool podeAtualizarAqui (const Publicada& p, bool eOPrograma)
{
   #if JUCE_WINDOWS
    return eOPrograma && p.numero > 0 && p.sha256.length() == 64;
   #else
    juce::ignoreUnused (p, eOPrograma);
    return false;   // o zip publicado é só para Windows
   #endif
}

// --- Conferir e extrair ---

juce::String sha256De (const juce::File& f)
{
    juce::FileInputStream entrada (f);
    if (! entrada.openedOk())
        return {};
    return juce::SHA256 (entrada).toHexString().toLowerCase();
}

bool confereSha256 (const juce::File& f, const juce::String& esperado)
{
    return esperado.length() == 64 && sha256De (f) == esperado.toLowerCase();
}

bool caminhoSeguro (const juce::String& nome)
{
    const auto n = nome.replaceCharacter ('\\', '/');
    if (n.isEmpty() || n.startsWithChar ('/') || n.containsChar (':') || n.containsChar ('\0'))
        return false;
    for (const auto& parte : juce::StringArray::fromTokens (n, "/", {}))
        if (parte == "..")
            return false;
    return true;
}

juce::String confereZip (const juce::File& f)
{
    juce::ZipFile zip (f);
    if (zip.getNumEntries() == 0)
        return juce::String::fromUTF8 ("o zip não abre ou está vazio");
    bool temExe = false;
    juce::int64 soma = 0;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* e = zip.getEntry (i);
        if (! caminhoSeguro (e->filename))
            return "caminho perigoso no zip: " + e->filename;
        if (e->isSymbolicLink)
            return juce::String::fromUTF8 ("ligação simbólica no zip: ") + e->filename;
        soma += e->uncompressedSize;
        if (e->filename.replaceCharacter ('\\', '/') == "Tonedraw/Tonedraw.exe")
            temExe = true;
    }
    if (soma > tamanhoMaximoExtraido)
        return juce::String::fromUTF8 ("o zip extraído ficava grande demais");
    if (! temExe)
        return juce::String::fromUTF8 ("o zip não tem o Tonedraw/Tonedraw.exe");
    return {};
}

juce::Result extrai (const juce::File& f, const juce::File& destino, juce::File& pastaNova)
{
    const auto motivo = confereZip (f);
    if (motivo.isNotEmpty())
        return juce::Result::fail (motivo);
    destino.deleteRecursively();
    if (! destino.createDirectory())
        return juce::Result::fail (juce::String::fromUTF8 ("não deu para criar ") + destino.getFullPathName());
    juce::ZipFile zip (f);
    const auto r = zip.uncompressTo (destino, true);
    if (r.failed())
        return r;
    pastaNova = destino.getChildFile ("Tonedraw");
    if (! pastaNova.getChildFile ("Tonedraw.exe").existsAsFile())
        return juce::Result::fail ("depois de extrair, falta o Tonedraw.exe");
    return juce::Result::ok();
}

// --- O script ---

Instalacao instalacaoDeste (const juce::String& versaoNova, const juce::File& pastaNova, const juce::File& pastaTrabalho)
{
    Instalacao i;
   #if JUCE_WINDOWS
    i.pid = idDesteProcesso();
   #else
    i.pid = (juce::int64) getpid();
   #endif
    i.exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    i.pastaNova = pastaNova;
    i.versaoAntiga = JucePlugin_VersionString;
    i.versaoNova = versaoNova;
    // C:\Program Files\Common Files\VST3\Tonedraw.vst3 (o globalApplicationsDirectory é o Program Files).
    i.vst3 = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                 .getChildFile ("Common Files").getChildFile ("VST3").getChildFile ("Tonedraw.vst3");
    i.registo = registo::ficheiro();
    i.resultado = ficheiroDoResultado();
    i.pastaTrabalho = pastaTrabalho;
    return i;
}

juce::String soVersao (const juce::String& v)
{
    return v.retainCharacters ("0123456789.").substring (0, 20);
}

juce::File pastaDaCopia (const Instalacao& i)
{
    const auto v = soVersao (i.versaoAntiga);
    return i.exe.getParentDirectory().getSiblingFile ("copia-antes-" + (v.isNotEmpty() ? v : juce::String ("versao-antiga")));
}

juce::String aspas (const juce::String& texto)
{
    // Entre plicas o PowerShell não interpreta nada ($, `); a plica escreve-se dobrada, e as
    // plicas tipográficas (‘ ’ ‚ ‛) contam como plicas para ele: dobram-se também.
    juce::String r ("'");
    for (auto c : texto)
    {
        r += juce::String::charToString (c);
        if (c == '\'' || c == 0x2018 || c == 0x2019 || c == 0x201a || c == 0x201b)
            r += juce::String::charToString (c);
    }
    return r + "'";
}

juce::File ficheiroDoScript (const Instalacao& i)       { return i.pastaTrabalho.getChildFile ("instalar.ps1"); }
juce::File ficheiroDoScriptVst3 (const Instalacao& i)   { return i.pastaTrabalho.getChildFile ("vst3.ps1"); }
juce::File ficheiroDoResultadoVst3 (const Instalacao& i) { return i.pastaTrabalho.getChildFile ("vst3-resultado.txt"); }
juce::File ficheiroDoResultado()                         { return pastaUtilizador().getChildFile ("atualizacao.txt"); }

namespace
{
    // Os scripts ficam em ASCII (os caminhos com acentos entram pelas variáveis, em UTF-8 com BOM).
    const char* const moldeInstalar = R"PS(# Tonedraw: instalar a versao nova. Escrito pelo programa (Source/Atualizar.cpp) e corrido
# escondido depois de ele fechar. So copia ficheiros: nada do zip se executa.
$ErrorActionPreference = 'Stop'
$Registo    = @REGISTO@
$Resultado  = @RESULTADO@
$Exe        = @EXE@
$Programa   = @PROGRAMA@
$Nova       = @NOVA@
$Copia      = @COPIA@
$Vst3       = @VST3@
$ScriptVst3 = @SCRIPTVST3@
$ResVst3    = @RESVST3@
$Trabalho   = @TRABALHO@
$Versao     = @VERSAO@
$IdAntigo   = @PID@

function Escreve ([string] $t) {
    try { [System.IO.File]::AppendAllText($Registo, (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + '  Atualizar: ' + $t + "`r`n") } catch { }
}
function Fim ([string] $estado, [string] $vst3) {
    try { [System.IO.File]::WriteAllText($Resultado, "estado=$estado`r`nvst3=$vst3`r`nversao=$Versao`r`n") } catch { }
    try { Start-Process -FilePath $Exe -WorkingDirectory $Programa } catch { Escreve ('nao deu para voltar a abrir o Tonedraw: ' + $_.Exception.Message) }
    try { Remove-Item -Recurse -Force -LiteralPath $Trabalho } catch { }
}
# Copia com repeticoes: o Windows pode demorar a largar o Tonedraw.exe depois de o processo acabar.
function CopiaFicheiro ([string] $de, [string] $para) {
    for ($i = 0; $i -lt 20; $i++) {
        try { Copy-Item -Force -LiteralPath $de -Destination $para; return } catch { Start-Sleep -Milliseconds 500 }
    }
    Copy-Item -Force -LiteralPath $de -Destination $para
}

Escreve ('a instalar a versao ' + $Versao + ' em ' + $Programa)

# 1. Esperar que o Tonedraw feche.
try { Wait-Process -Id $IdAntigo -Timeout 90 -ErrorAction Stop } catch { }
if (Get-Process -Id $IdAntigo -ErrorAction SilentlyContinue) {
    Escreve 'o Tonedraw nao fechou em 90 s: nao instalei nada.'
    Fim 'falhou' 'naoAtualizado'
    exit 1
}

# 2. A copia do que esta instalado (uma por versao; se ja existe, fica como esta).
$feitaAgora = $false
if (-not (Test-Path -LiteralPath $Copia)) {
    try {
        [void] [System.IO.Directory]::CreateDirectory($Copia)
        Copy-Item -LiteralPath $Exe -Destination $Copia
        $dll = Join-Path $Programa 'Tonedraw-NAM-AVX2.dll'
        if (Test-Path -LiteralPath $dll) { Copy-Item -LiteralPath $dll -Destination $Copia }
        if (Test-Path -LiteralPath $Vst3) { Copy-Item -Recurse -LiteralPath $Vst3 -Destination $Copia }
        $feitaAgora = $true
        Escreve ('copia do que estava em ' + $Copia)
    } catch {
        Escreve ('nao deu para guardar a copia do que estava (' + $_.Exception.Message + '): nao instalei nada.')
        Fim 'falhou' 'naoAtualizado'
        exit 1
    }
} else {
    Escreve ('a copia ' + $Copia + ' ja existia: ficou como estava.')
}

# 3. O programa e o motor NAM com AVX2.
try {
    CopiaFicheiro (Join-Path $Nova 'Tonedraw.exe') $Exe
    $dllNova = Join-Path $Nova 'Tonedraw-NAM-AVX2.dll'
    if (Test-Path -LiteralPath $dllNova) { CopiaFicheiro $dllNova (Join-Path $Programa 'Tonedraw-NAM-AVX2.dll') }
    foreach ($t in @('LEIA-ME.txt', 'LICENCAS.txt', 'LICENSE-AGPL-3.0.txt', 'DESINSTALAR.bat')) {
        $de = Join-Path $Nova $t
        if (Test-Path -LiteralPath $de) { try { Copy-Item -Force -LiteralPath $de -Destination (Join-Path $Programa $t) } catch { } }
    }
    Escreve 'programa atualizado.'
} catch {
    Escreve ('nao deu para copiar o programa novo: ' + $_.Exception.Message)
    if ($feitaAgora) {
        try {
            CopiaFicheiro (Join-Path $Copia (Split-Path -Leaf $Exe)) $Exe
            $dllCopia = Join-Path $Copia 'Tonedraw-NAM-AVX2.dll'
            if (Test-Path -LiteralPath $dllCopia) { CopiaFicheiro $dllCopia (Join-Path $Programa 'Tonedraw-NAM-AVX2.dll') }
            Escreve 'voltei a por o que estava.'
        } catch { Escreve ('nao deu para repor o que estava: esta em ' + $Copia) }
    }
    Fim 'falhou' 'naoAtualizado'
    exit 1
}

# 4. O plugin VST3, so se estiver instalado: com administrador (o Windows pergunta).
$estadoVst3 = 'ausente'
if ((Test-Path -LiteralPath $Vst3) -and (Test-Path -LiteralPath (Join-Path $Nova 'Tonedraw.vst3'))) {
    try {
        $ps = Join-Path $PSHOME 'powershell.exe'
        Start-Process -FilePath $ps -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"' + $ScriptVst3 + '"'))
        $r = 'sem resposta'
        if (Test-Path -LiteralPath $ResVst3) { $r = ([System.IO.File]::ReadAllText($ResVst3)).Trim() }
        if ($r -eq 'ok') { $estadoVst3 = 'ok'; Escreve 'plugin VST3 atualizado.' }
        else { $estadoVst3 = 'falhou'; Escreve ('o plugin VST3 nao foi atualizado: ' + $r) }
    } catch {
        $estadoVst3 = 'falhou'
        $e = $_.Exception
        while ($e -ne $null) {
            if (($e -is [System.ComponentModel.Win32Exception]) -and ($e.NativeErrorCode -eq 1223)) { $estadoVst3 = 'recusado' }
            $e = $e.InnerException
        }
        Escreve ('o plugin VST3 nao foi atualizado (' + $estadoVst3 + '): ' + $_.Exception.Message)
    }
}

Fim 'ok' $estadoVst3
exit 0
)PS";

    const char* const moldeVst3 = R"PS(# Tonedraw: atualizar o plugin VST3 (corre com administrador, lancado pelo instalar.ps1).
# Copia a pasta nova ao lado e so depois troca os nomes: um plugin em uso fica como estava.
$ErrorActionPreference = 'Stop'
$Destino   = @VST3@
$Novo      = @NOVOVST3@
$Resultado = @RESVST3@
$Temp  = $Destino + '.novo'
$Velho = $Destino + '.velho'
$nome  = Split-Path -Leaf $Destino
try {
    if (Test-Path -LiteralPath $Temp) { Remove-Item -Recurse -Force -LiteralPath $Temp }
    if (Test-Path -LiteralPath $Velho) { Remove-Item -Recurse -Force -LiteralPath $Velho }
    Copy-Item -Recurse -LiteralPath $Novo -Destination $Temp
    Rename-Item -LiteralPath $Destino -NewName ($nome + '.velho')
    try { Rename-Item -LiteralPath $Temp -NewName $nome }
    catch { Rename-Item -LiteralPath $Velho -NewName $nome; throw }
    Remove-Item -Recurse -Force -LiteralPath $Velho -ErrorAction SilentlyContinue
    Get-ChildItem -Recurse -LiteralPath $Destino | Unblock-File -ErrorAction SilentlyContinue
    [System.IO.File]::WriteAllText($Resultado, 'ok')
} catch {
    try { if (Test-Path -LiteralPath $Temp) { Remove-Item -Recurse -Force -LiteralPath $Temp } } catch { }
    try { [System.IO.File]::WriteAllText($Resultado, $_.Exception.Message) } catch { }
}
)PS";
}

juce::String script (const Instalacao& i)
{
    return juce::String::fromUTF8 (moldeInstalar)
        .replace ("@REGISTO@", aspas (i.registo.getFullPathName()))
        .replace ("@RESULTADO@", aspas (i.resultado.getFullPathName()))
        .replace ("@EXE@", aspas (i.exe.getFullPathName()))
        .replace ("@PROGRAMA@", aspas (i.exe.getParentDirectory().getFullPathName()))
        .replace ("@NOVA@", aspas (i.pastaNova.getFullPathName()))
        .replace ("@COPIA@", aspas (pastaDaCopia (i).getFullPathName()))
        .replace ("@VST3@", aspas (i.vst3.getFullPathName()))
        .replace ("@SCRIPTVST3@", aspas (ficheiroDoScriptVst3 (i).getFullPathName()))
        .replace ("@RESVST3@", aspas (ficheiroDoResultadoVst3 (i).getFullPathName()))
        .replace ("@TRABALHO@", aspas (i.pastaTrabalho.getFullPathName()))
        .replace ("@VERSAO@", aspas (soVersao (i.versaoNova)))
        .replace ("@PID@", juce::String (i.pid));
}

juce::String scriptVst3 (const Instalacao& i)
{
    return juce::String::fromUTF8 (moldeVst3)
        .replace ("@VST3@", aspas (i.vst3.getFullPathName()))
        .replace ("@NOVOVST3@", aspas (i.pastaNova.getChildFile ("Tonedraw.vst3").getFullPathName()))
        .replace ("@RESVST3@", aspas (ficheiroDoResultadoVst3 (i).getFullPathName()));
}

bool escreveScript (const juce::File& f, const juce::String& texto)
{
    f.deleteFile();
    juce::FileOutputStream saida (f);
    if (! saida.openedOk())
        return false;
    const unsigned char bom[] = { 0xef, 0xbb, 0xbf };
    saida.write (bom, 3);
    const auto crlf = texto.replace ("\r\n", "\n").replace ("\n", "\r\n");
    saida.write (crlf.toRawUTF8(), crlf.getNumBytesAsUTF8());
    saida.flush();
    return ! saida.getStatus().failed();
}

juce::Result preparaELanca (const Instalacao& i)
{
    if (! escreveScript (ficheiroDoScriptVst3 (i), scriptVst3 (i)) || ! escreveScript (ficheiroDoScript (i), script (i)))
        return juce::Result::fail (juce::String::fromUTF8 ("não deu para escrever o script em ") + i.pastaTrabalho.getFullPathName());
    ficheiroDoResultadoVst3 (i).deleteFile();
   #if JUCE_WINDOWS
    // O PowerShell do sistema, pelo caminho inteiro (não o primeiro que aparecer no PATH).
    const auto ps = juce::File::getSpecialLocation (juce::File::windowsSystemDirectory)
                        .getChildFile ("WindowsPowerShell\\v1.0\\powershell.exe");
    const auto linha = "\"" + ps.getFullPathName() + "\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File \""
                       + ficheiroDoScript (i).getFullPathName() + "\"";
    if (! lancaEscondido (linha))
        return juce::Result::fail (juce::String::fromUTF8 ("não deu para lançar o PowerShell"));
    registo::escreve (juce::String::fromUTF8 ("Atualizar: instalar.ps1 lançado (") + ficheiroDoScript (i).getFullPathName() + "); o programa fecha-se.");
    return juce::Result::ok();
   #else
    return juce::Result::fail (juce::String::fromUTF8 ("a atualização sem sair do programa é só no Windows"));
   #endif
}

// --- O resultado, ao voltar a abrir ---

Resultado leResultado (const juce::File& f)
{
    Resultado r;
    if (! f.existsAsFile())
        return r;
    r.existe = true;
    for (const auto& linha : juce::StringArray::fromLines (f.loadFileAsString().substring (0, 1000)))
    {
        const auto chave = linha.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto valor = linha.fromFirstOccurrenceOf ("=", false, false).trim().substring (0, 40);
        if (chave == "estado")      r.estado = valor;
        else if (chave == "vst3")   r.vst3 = valor;
        else if (chave == "versao") r.versao = soVersao (valor);
    }
    return r;
}

juce::String avisoDoResultado (const Resultado& r)
{
    if (! r.existe)
        return {};
    if (r.estado != "ok")
        return T ("Não deu para instalar a versão nova: o Tonedraw ficou como estava. O motivo está no registo (Documentos\\Tonedraw\\registo.txt).");
    if (r.vst3 == "recusado" || r.vst3 == "falhou")
        return T ("O programa foi atualizado para a versão {v}, mas o plugin VST3 não (sem autorização de administrador, ou estava aberto num programa de gravação). Para o atualizar, corre o instalador do site (Tonedraw-Setup.exe).")
                   .replace ("{v}", r.versao);
    return {};
}

// --- A descarga ---

void Descarga::falha (const juce::String& m)
{
    {
        const juce::ScopedLock l (trinco);
        motivo = m;
    }
    est = Estado::erro;
}

void Descarga::run()
{
    registo::escreve ("Atualizar: a descarregar " + url + juce::String::fromUTF8 (" (versão ") + publicada.versao + ")");
    trabalho.deleteRecursively();
    if (! trabalho.createDirectory())
    {
        registo::escreve (juce::String::fromUTF8 ("Atualizar: não deu para criar ") + trabalho.getFullPathName());
        return falha (juce::String::fromUTF8 ("Não há espaço no disco para a versão nova."));
    }
    const auto zip = trabalho.getChildFile ("Tonedraw-Windows.zip");
    {
        const juce::URL origem (url);
        int codigo = 0;
        auto entrada = origem.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                       .withConnectionTimeoutMs (15000)
                                                       .withNumRedirectsToFollow (5)
                                                       .withStatusCode (&codigo));
        if (threadShouldExit())
            return (void) (est = Estado::cancelado);
        if (entrada == nullptr)
        {
            registo::escreve (juce::String::fromUTF8 ("Atualizar: sem ligação a ") + url);
            return falha (juce::String::fromUTF8 ("Sem ligação ao tonedraw.com. Confirma a rede e tenta outra vez."));
        }
        if (! origem.isLocalFile() && codigo != 200)
        {
            registo::escreve ("Atualizar: o site respondeu " + juce::String (codigo));
            return falha (juce::String::fromUTF8 ("O site não deu o zip da versão nova. Tenta mais tarde."));
        }
        const auto tamanho = entrada->getTotalLength();
        tot = tamanho;
        if (tamanho > tamanhoMaximoZip)
            return falha (juce::String::fromUTF8 ("O zip não é o do Tonedraw. Não se instalou nada."));
        const auto livre = trabalho.getBytesFreeOnVolume();
        if (tamanho > 0 && livre > 0 && livre < tamanho * 3 + 50 * 1024 * 1024)
        {
            registo::escreve (juce::String::fromUTF8 ("Atualizar: só há ") + juce::File::descriptionOfSizeInBytes (livre) + " livres");
            return falha (juce::String::fromUTF8 ("Não há espaço no disco para a versão nova."));
        }
        juce::FileOutputStream saida (zip);
        if (! saida.openedOk())
            return falha (juce::String::fromUTF8 ("Não há espaço no disco para a versão nova."));
        juce::HeapBlock<char> bloco (64 * 1024);
        juce::int64 recebido = 0;
        while (! entrada->isExhausted())
        {
            if (threadShouldExit())
            {
                registo::escreve ("Atualizar: cancelado a meio do descarregamento.");
                return (void) (est = Estado::cancelado);
            }
            const int n = entrada->read (bloco.getData(), 64 * 1024);
            if (n < 0)
                break;
            if (n == 0)
            {
                if (tamanho > 0 && recebido < tamanho)
                    break;   // a ligação caiu a meio
                continue;
            }
            if (! saida.write (bloco.getData(), (size_t) n))
            {
                registo::escreve (juce::String::fromUTF8 ("Atualizar: não deu para gravar o zip (disco cheio?)"));
                return falha (juce::String::fromUTF8 ("Não há espaço no disco para a versão nova."));
            }
            recebido += n;
            rec = recebido;
            if (recebido > tamanhoMaximoZip)
                return falha (juce::String::fromUTF8 ("O zip não é o do Tonedraw. Não se instalou nada."));
        }
        saida.flush();
        if (saida.getStatus().failed())
            return falha (juce::String::fromUTF8 ("Não há espaço no disco para a versão nova."));
        if (recebido == 0 || (tamanho > 0 && recebido != tamanho))
        {
            registo::escreve ("Atualizar: chegaram " + juce::String (recebido) + " de " + juce::String (tamanho) + " bytes");
            return falha (juce::String::fromUTF8 ("Sem ligação ao tonedraw.com. Confirma a rede e tenta outra vez."));
        }
    }

    est = Estado::aVerificar;
    if (! confereSha256 (zip, publicada.sha256))
    {
        registo::escreve ("Atualizar: o SHA-256 do zip (" + sha256De (zip) + juce::String::fromUTF8 (") não é o publicado (") + publicada.sha256 + ")");
        return falha (juce::String::fromUTF8 ("O zip descarregado não confere com o publicado (estragado, ou a versão ainda a meio de publicar). Não se instalou nada."));
    }
    if (threadShouldExit())
        return (void) (est = Estado::cancelado);
    juce::File pasta;
    const auto r = extrai (zip, trabalho.getChildFile ("novo"), pasta);
    if (r.failed())
    {
        registo::escreve ("Atualizar: zip recusado: " + r.getErrorMessage());
        return falha (confereZip (zip).isEmpty() ? juce::String::fromUTF8 ("Não deu para extrair o zip. Não se instalou nada.")
                                                 : juce::String::fromUTF8 ("O zip não é o do Tonedraw. Não se instalou nada."));
    }
    zip.deleteFile();   // já não faz falta
    {
        const juce::ScopedLock l (trinco);
        nova = pasta;
    }
    registo::escreve (juce::String::fromUTF8 ("Atualizar: zip conferido e extraído em ") + pasta.getFullPathName());
    est = Estado::pronto;
}

// --- A janela ---

Janela::Janela (const Publicada& p, const juce::File& pastaTrabalho, const juce::String& end)
    : publicada (p), trabalho (pastaTrabalho), endereco (end)
{
    setWantsKeyboardFocus (true);
    for (auto* b : { &sim, &nao, &cancela, &site, &fechar })
        addChildComponent (b);
    sim.onClick = [this] { atualizar(); };
    nao.onClick = [this] { if (onFechar) onFechar(); };
    fechar.onClick = [this] { if (onFechar) onFechar(); };
    cancela.onClick = [this] { cancelar(); };
    site.onClick = [this] { if (onSite) onSite(); if (onFechar) onFechar(); };
    mudaPara (Passo::pergunta);
}

Janela::~Janela()
{
    stopTimer();
    if (descarga != nullptr)
        descarga->cancela();
}

void Janela::mudaPara (Passo p)
{
    agora = p;
    sim.setVisible (p == Passo::pergunta);
    nao.setVisible (p == Passo::pergunta);
    cancela.setVisible (p == Passo::aDescarregar || p == Passo::aVerificar);
    site.setVisible (p == Passo::erro);
    fechar.setVisible (p == Passo::erro);
    resized();
    repaint();
}

void Janela::atualizar()
{
    descarga = std::make_unique<Descarga> (publicada, trabalho, endereco);
    mostraRec = 0;
    mostraTot = -1;
    mudaPara (Passo::aDescarregar);
    descarga->comeca();
    startTimerHz (15);
}

void Janela::cancelar()
{
    stopTimer();
    if (descarga != nullptr)
    {
        descarga->cancela();
        descarga.reset();   // espera que a thread acabe (sai no bloco seguinte)
    }
    trabalho.deleteRecursively();
    if (onFechar)
        onFechar();
}

void Janela::mostraErro (const juce::String& emPortugues)
{
    stopTimer();
    erroMostrado = emPortugues;
    registo::escreve ("Atualizar: erro mostrado: " + emPortugues);
    mudaPara (Passo::erro);
}

void Janela::mostraProgresso (juce::int64 r, juce::int64 t)
{
    mostraRec = r;
    mostraTot = t;
    mudaPara (Passo::aDescarregar);
}

void Janela::timerCallback()
{
    if (descarga == nullptr)
        return;
    const auto e = descarga->estado();
    if (e == Descarga::Estado::aDescarregar || e == Descarga::Estado::aVerificar)
    {
        mostraRec = descarga->recebidos();
        mostraTot = descarga->total();
        if (e == Descarga::Estado::aVerificar && agora != Passo::aVerificar)
            mudaPara (Passo::aVerificar);
        repaint();
        return;
    }
    stopTimer();
    if (e == Descarga::Estado::erro)
        return mostraErro (descarga->erro());
    if (e == Descarga::Estado::cancelado)
        return;
    // Pronto: lança o script e o programa fecha-se.
    mudaPara (Passo::aFechar);
    const auto pasta = descarga->pastaNova();
    const auto r = onInstalar != nullptr ? onInstalar (pasta) : juce::Result::fail ("sem onInstalar");
    if (r.failed())
    {
        registo::escreve ("Atualizar: " + r.getErrorMessage());
        mostraErro (juce::String::fromUTF8 ("Não deu para começar a instalação. Não se instalou nada."));
    }
}

juce::Rectangle<int> Janela::cartao() const
{
    const int w = juce::jmin (560, getWidth() - 32), h = juce::jmin (270, getHeight() - 32);
    return getLocalBounds().withSizeKeepingCentre (w, h);
}

void Janela::resized()
{
    auto c = cartao().reduced (24, 20);
    auto fila = c.removeFromBottom (40);
    const int b = juce::jmin (170, (fila.getWidth() - 12) / 2);
    auto dois = [&] (juce::Button& esq, juce::Button& dir)
    {
        auto f = fila;
        dir.setBounds (f.removeFromRight (b));
        f.removeFromRight (12);
        esq.setBounds (f.removeFromRight (b));
    };
    dois (nao, sim);
    dois (fechar, site);
    cancela.setBounds (fila.withSizeKeepingCentre (b, fila.getHeight()));
}

bool Janela::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (agora == Passo::aDescarregar || agora == Passo::aVerificar)
            cancelar();
        else if (agora != Passo::aFechar && onFechar)
            onFechar();
        return true;
    }
    if (k == juce::KeyPress::returnKey && agora == Passo::pergunta)
    {
        atualizar();
        return true;
    }
    return true;   // por cima do Palco: as teclas não chegam aos pedais
}

void Janela::paint (juce::Graphics& g)
{
    using namespace stage::colours;
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = cartao().toFloat();
    g.setColour (surface);
    g.fillRoundedRectangle (c, 12.0f);
    g.setColour (line);
    g.drawRoundedRectangle (c.reduced (0.5f), 12.0f, 1.0f);

    auto dentro = c.reduced (24.0f, 20.0f);
    const auto titulo = agora == Passo::erro ? T ("NÃO DEU PARA ATUALIZAR")
                                             : T ("VERSÃO NOVA: {v}").replace ("{v}", soVersao (publicada.versao));
    g.setColour (agora == Passo::erro ? warn : fg);
    stage::drawFitted (g, titulo, dentro.removeFromTop (40.0f), 34.0f, juce::Justification::centredLeft);
    dentro.removeFromTop (12.0f);
    dentro.removeFromBottom (52.0f);

    juce::String texto;
    switch (agora)
    {
        case Passo::pergunta:
            texto = T ("Atualizar para a versão {v}? O Tonedraw fecha e volta a abrir.").replace ("{v}", soVersao (publicada.versao))
                    + "\n\n" + T ("Fica uma cópia da versão de agora ao lado da pasta do programa.");
            break;
        case Passo::aDescarregar: texto = T ("A descarregar do tonedraw.com…"); break;
        case Passo::aVerificar:   texto = T ("A conferir e a preparar…"); break;
        case Passo::aFechar:      texto = T ("A fechar para instalar. O Tonedraw volta a abrir sozinho."); break;
        case Passo::erro:         texto = T (erroMostrado) + "\n\n" + T ("Podes descarregar a versão nova no site e instalá-la à mão."); break;
    }
    g.setColour (muted);
    g.setFont (stage::mono (14.0f));
    const auto zonaTexto = (agora == Passo::aDescarregar || agora == Passo::aVerificar) ? dentro.removeFromTop (28.0f) : dentro;
    g.drawFittedText (texto, zonaTexto.toNearestInt(), juce::Justification::topLeft, 8, 0.9f);

    if (agora == Passo::aDescarregar || agora == Passo::aVerificar)
    {
        // A barra: o que já chegou (ou cheia a conferir); sem tamanho do servidor, só os MB.
        auto barra = dentro.removeFromTop (16.0f);
        g.setColour (surface2);
        g.fillRoundedRectangle (barra, 5.0f);
        const double fracao = agora == Passo::aVerificar ? 1.0 : (mostraTot > 0 ? juce::jlimit (0.0, 1.0, (double) mostraRec / (double) mostraTot) : 0.0);
        g.setColour (stage::colours::on);
        g.fillRoundedRectangle (barra.withWidth ((float) (barra.getWidth() * fracao)), 5.0f);
        dentro.removeFromTop (8.0f);
        auto mb = [] (juce::int64 n) { return juce::String ((double) n / (1024.0 * 1024.0), 1); };
        const auto quanto = mostraTot > 0 ? T ("{a} de {b} MB").replace ("{a}", mb (mostraRec)).replace ("{b}", mb (mostraTot))
                                          : T ("{a} MB").replace ("{a}", mb (mostraRec));
        g.setColour (muted);
        g.setFont (stage::mono (12.0f));
        g.drawText (quanto, dentro.removeFromTop (18.0f), juce::Justification::centredLeft);
    }
}

void Janela::Botao::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace stage::colours;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto fundo = cheio ? on : surface2;
    g.setColour (down ? fundo.darker (0.15f) : highlighted ? fundo.brighter (0.08f) : fundo);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (cheio ? on.darker (0.3f) : line);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setColour (cheio ? onInk : fg);
    g.setFont (stage::mono (13.0f));
    g.drawText (T (getButtonText()), r, juce::Justification::centred);
}
}

// --- Windows: o processo e lançar o PowerShell sem janela ---
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <cwchar>

namespace atualizacao
{
namespace
{
    juce::int64 idDesteProcesso() { return (juce::int64) GetCurrentProcessId(); }

    bool lancaEscondido (const juce::String& linhaDeComando)
    {
        // CreateProcessW com CREATE_NO_WINDOW: nem a consola pisca. Sem pipes: o script continua
        // depois de o programa fechar.
        STARTUPINFOW si {};
        si.cb = sizeof (si);
        PROCESS_INFORMATION pi {};
        // O CreateProcessW pode escrever na linha de comando: vai numa cópia.
        const wchar_t* w = linhaDeComando.toWideCharPointer();
        std::vector<wchar_t> linha (w, w + wcslen (w) + 1);
        if (! CreateProcessW (nullptr, linha.data(), nullptr, nullptr, FALSE,
                              CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB,
                              nullptr, nullptr, &si, &pi))
        {
            // Fora de um job que deixe sair, o CREATE_BREAKAWAY_FROM_JOB falha: tenta sem ele.
            if (! CreateProcessW (nullptr, linha.data(), nullptr, nullptr, FALSE,
                                  CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi))
                return false;
        }
        CloseHandle (pi.hThread);
        CloseHandle (pi.hProcess);
        return true;
    }
}
}
#endif
