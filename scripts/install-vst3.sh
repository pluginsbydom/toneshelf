#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

plugins="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$plugins"
rm -rf "$plugins/ToneShelf.vst3"
ditto "build-ninja/ToneShelf_artefacts/Release/VST3/ToneShelf.vst3" "$plugins/ToneShelf.vst3"
echo "Installed VST3: $plugins/ToneShelf.vst3"
