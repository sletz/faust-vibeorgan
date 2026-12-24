#!/usr/bin/env bash
# iPlug2 at the commit the plugin is built with, and the VST3 and CLAP SDKs, in build/iPlug2.
#   scripts/fetch_iplug2.sh [build-validator]     also the VST3 validator, build/iPlug2/Dependencies/IPlug/VST3_SDK/validator
set -euo pipefail
cd "$(dirname "$0")/.."
IPLUG2=04619fa22e87946e4a01a95dff5b0c7fb4d91f2b
VST3=v3.8.1_build_84
CLAP=1.2.8
if [ -d build/iPlug2 ]; then echo "build/iPlug2 exists: nothing to do"; exit 0; fi
git init -q build/iPlug2
cd build/iPlug2
git fetch -q --depth 1 https://github.com/iPlug2/iPlug2.git "$IPLUG2"
git -c advice.detachedHead=false checkout -q FETCH_HEAD
cd Dependencies/IPlug
./download-vst3-sdk.sh "$VST3" "${1:-}"
./download-clap-sdks.sh "$CLAP"
