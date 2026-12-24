#!/usr/bin/env bash
# iPlug2 at the commit the plugin is built with, and the VST3 and CLAP SDKs, in build/iPlug2.
#   scripts/fetch_iplug2.sh [build-validator]     also the VST3 validator, build/iPlug2/Dependencies/IPlug/VST3_SDK/validator
set -euo pipefail
cd "$(dirname "$0")/.."
IPLUG2=04619fa22e87946e4a01a95dff5b0c7fb4d91f2b
VST3=v3.8.1_build_84
CLAP=e0657772aac32bb40ab383d9bc2e342ee77aab6a           # 1.2.11
CLAP_HELPERS=a380c978f429103e08afc1d17e9efbf3e3c96ee2   # no tag; follows the last CLAP
fetch() {   # DIR REPOSITORY COMMIT
  git init -q "$1"
  git -C "$1" fetch -q --depth 1 "https://github.com/$2.git" "$3"
  git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
}
if [ -d build/iPlug2 ]; then echo "build/iPlug2 exists: nothing to do"; exit 0; fi
fetch build/iPlug2 iPlug2/iPlug2 "$IPLUG2"
cd build/iPlug2/Dependencies/IPlug
./download-vst3-sdk.sh "$VST3" "${1:-}"
fetch CLAP_SDK free-audio/clap "$CLAP"
fetch CLAP_HELPERS free-audio/clap-helpers "$CLAP_HELPERS"
