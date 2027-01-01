.DEFAULT_GOAL := help

FAUSTRS ?= faust-rs
FAUSTPROBE ?= faustprobe
FAUST ?= faust
PYTHON ?= python3
NODE ?= node
CMAKE ?= cmake
# Of binaryen: same samples, a third less time for the pipes, which browsers do not optimize as clang does
WASMOPT ?= wasm-opt -O3 --enable-bulk-memory --enable-nontrapping-float-to-int --enable-sign-ext
PORT ?= 8090
JOBS ?= 6
# The folders of faust that have faust/gui/UI.h, faust/gui/meta.h and faust/dsp/dsp.h
FAUST_INC_DIR ?= $(shell $(FAUST) --includedir)
FAUST_ARCH_DIR ?= $(shell $(FAUST) --archdir)
# A checkout of VibeOrgan at the commit of reference/UPSTREAM_COMMIT, for banks and parity
VIBEORGAN ?= build/vibeorgan

NN = 01 02 03 04 05 06 07 08 09 10
VOICES = flue reed wind
LIB = dsp/pipeorgan.lib
# The order of the instructions (breadth first): a church takes 2 % less time in the plugin, 4 % on the page
CHURCHFLAGS = -ss 1
CPP = $(FAUSTRS) -lang cpp -i --timeout 0 -A "$(FAUST_ARCH_DIR)" -I "$(FAUST_INC_DIR)" -I dsp -a plugin/faust-class.cpp

.PHONY: help check check-lib lib-doc check-robust stops cpp web web-serve iplug2 plugin
.DELETE_ON_ERROR:

help:
	@printf '%s\n' \
	  'Faust VibeOrgan: the Faust port of VibeOrgan, physically modelled pipe organs' '' \
	  '  make check         The version, every program of dsp/ compiled, the library (check-lib)' \
	  '  make check-lib     dsp/pipeorgan.lib: every public function documented, its Usage, Example and Test compiled and run' \
	  '  make lib-doc       Rewrite docs/pipeorgan.md and tests/pipeorgan_tests.dsp from the documentation of the library' \
	  '  make check-robust  faustcheck: extremes, jumps, reinit, long, sr, precision (faustcheck.json), some 5 min' \
	  '  make web           Compile the programs of the page to web/wasm (committed)' \
	  '  make web-serve     Serve the page on http://127.0.0.1:$(PORT)/web/' \
	  '  make cpp           Write the C++ of the programs and the instruments to generated/' \
	  '  make iplug2        Download iPlug2 and the VST3 and CLAP SDKs to build/iPlug2, at pinned versions' \
	  '  make plugin        Build the plugin: build/plugin/out/FaustVibeOrgan.{app,vst3,clap,component}' \
	  '  make parity        The pipes, the wind, the churches, the whole organ and the web engine against VibeOrgan' \
	  '  make banks         Rewrite banks/ and dsp/rooms/ from the instruments of VibeOrgan' \
	  '  make stops         Rewrite dsp/stops.lib from banks/' '' \
	  'VIBEORGAN=DIR for parity and banks: a checkout of VibeOrgan (default: downloaded to build/vibeorgan).' \
	  'Needs faust-rs 0.10 (the pipes use ondemand), the Faust libraries 2.89, faustprobe, Node 18; for make web wasm-opt (binaryen); for make cpp the headers of faust;' \
	  'for the plugin CMake and a C++20 compiler; for check-robust: python3 -m pip install faustcheck'

check:
	$(PYTHON) scripts/version.py
	ls dsp/*.dsp | xargs -P 4 -I{} $(FAUSTRS) --timeout 0 -I dsp {} -o /dev/null
	$(MAKE) check-lib

check-lib:
	FAUSTRS="$(FAUSTRS)" FAUSTPROBE="$(FAUSTPROBE)" FAUST="$(FAUST)" $(PYTHON) scripts/check_lib.py

lib-doc:
	FAUSTRS="$(FAUSTRS)" FAUSTPROBE="$(FAUSTPROBE)" FAUST="$(FAUST)" $(PYTHON) scripts/check_lib.py --write

check-robust:
	for s in extremes jumps reinit long sr precision; do $(PYTHON) -m faustcheck $$s faustcheck.json || exit 1; done

stops:
	$(PYTHON) scripts/gen_stops.py

# ---- C++
cpp: $(VOICES:%=generated/%_dsp.h) $(NN:%=generated/church_%_dsp.h) $(NN:%=generated/church_%.cpp) generated/Instruments.cpp

$(VOICES:%=generated/%_dsp.h): generated/%_dsp.h: dsp/%.dsp $(LIB) plugin/faust-class.cpp
	@mkdir -p generated
	$(CPP) -double -cn $*_dsp $< -o $@

$(NN:%=generated/church_%_dsp.h): generated/church_%_dsp.h: dsp/church_%.dsp $(LIB) plugin/faust-class.cpp
	@mkdir -p generated
	$(CPP) -single $(CHURCHFLAGS) -cn church_$*_dsp $< -o $@

$(NN:%=generated/church_%.cpp): generated/church_%.cpp: Makefile
	@mkdir -p generated
	@printf '#define FAUSTFLOAT double\n#include "church_$*_dsp.h"\nnamespace faustorgan { dsp *newChurch$*() { return new church_$*_dsp; } }\n' > $@

generated/Instruments.cpp: scripts/embed_banks.py music/toccata.json $(wildcard banks/*.json)
	@mkdir -p generated
	$(PYTHON) scripts/embed_banks.py $@

# ---- Web
web: $(VOICES:%=web/wasm/%.wasm) $(NN:%=web/wasm/church_%.wasm)

$(VOICES:%=web/wasm/%.wasm): web/wasm/%.wasm: dsp/%.dsp $(LIB)
	$(FAUSTRS) -lang wasm -double --timeout 0 -I dsp $< -o $@
	$(WASMOPT) $@ -o $@

$(NN:%=web/wasm/church_%.wasm): web/wasm/church_%.wasm: dsp/church_%.dsp $(LIB)
	$(FAUSTRS) -lang wasm -single $(CHURCHFLAGS) --timeout 0 -I dsp $< -o $@
	$(WASMOPT) $@ -o $@

web-serve:
	$(PYTHON) scripts/web_serve.py $(PORT)

# ---- Plugin
iplug2:
	scripts/fetch_iplug2.sh

plugin: cpp
	$(CMAKE) -S plugin -B build/plugin -DCMAKE_BUILD_TYPE=Release -DFAUST_INCLUDE_DIR="$(FAUST_INC_DIR)" $(CMAKE_FLAGS)
	$(CMAKE) --build build/plugin --config Release --parallel $(JOBS)

include tests/parity.mk
