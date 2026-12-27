#!/bin/sh
# Instala o Tonedraw no Mac, depois de compilado (./compilar.sh) ou descarregado
# (o zip da compilação automática, com este script lá dentro). Só para o teu
# utilizador, sem pedir a palavra-passe de administrador:
#   - a aplicação em ~/Applications (aparece no Launchpad e no Spotlight);
#   - o plugin AU em ~/Library/Audio/Plug-Ins/Components (Logic, GarageBand, MainStage);
#   - o plugin VST3 em ~/Library/Audio/Plug-Ins/VST3 (Reaper, Ableton Live, Cubase...).
set -e
cd "$(dirname "$0")"

ART="build-mac/Bactone_artefacts/Release"
if [ -d "$ART/Standalone/Tonedraw.app" ]; then
    # Compilado aqui, com ./compilar.sh
    APP="$ART/Standalone/Tonedraw.app"
    AU="$ART/AU/Tonedraw.component"
    VST="$ART/VST3/Tonedraw.vst3"
else
    # Descarregado (o zip da compilação automática): os ficheiros estão ao lado deste script.
    APP="Tonedraw.app"
    AU="Tonedraw.component"
    VST="Tonedraw.vst3"
fi

if [ ! -d "$APP" ]; then
    echo "Não encontrei a aplicação. Corre primeiro ./compilar.sh"
    exit 1
fi

instala () {   # origem, pasta de destino
    mkdir -p "$2"
    rm -rf "$2/$(basename "$1")"
    cp -R "$1" "$2/"
    # Compilado neste Mac e sem assinatura da Apple: assinatura local e sem a marca de
    # "descarregado da Internet", para o macOS o deixar abrir.
    xattr -dr com.apple.quarantine "$2/$(basename "$1")" 2>/dev/null || true
    codesign --force --deep --sign - "$2/$(basename "$1")" >/dev/null 2>&1 || true
    echo "  $2/$(basename "$1")"
}

echo "A instalar:"
instala "$APP" "$HOME/Applications"
[ -d "$AU" ]  && instala "$AU"  "$HOME/Library/Audio/Plug-Ins/Components"
[ -d "$VST" ] && instala "$VST" "$HOME/Library/Audio/Plug-Ins/VST3"

# Os modelos NAM e as IR livres que vêm com o programa (a pasta "Modelos", ao lado deste script): ficam em
# ~/Library/Application Support/Tonedraw/Modelos; o programa junta-os à tua biblioteca (Documentos/Tonedraw) ao abrir.
if [ -d "Modelos" ]; then
    DEST="$HOME/Library/Application Support/Tonedraw"
    mkdir -p "$DEST"
    rm -rf "$DEST/Modelos"
    cp -R "Modelos" "$DEST/"
    echo "  $DEST/Modelos"
fi

# O macOS guarda uma lista dos AU: isto obriga-o a procurar outra vez.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Pronto. Na primeira vez que abrires a aplicação, o macOS pergunta se pode usar o"
echo "microfone: diz que sim (é a entrada da placa de som, onde está a guitarra)."
echo "Para confirmar que o AU está bem:  auval -v aumf Bact Fial"
