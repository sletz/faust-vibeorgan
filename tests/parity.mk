# make parity: the ten organs against VibeOrgan, compiled from its own sources (build/vibeorgan, or VIBEORGAN=DIR).
REF = $(VIBEORGAN)/sources/windows/VibeOrganPlugins
PARITYFLAGS = -std=c++20 -O2 -ffp-contract=off -fno-slp-vectorize -I $(REF)/src -I $(VIBEORGAN)/dependencies/json/include
COMPARE = pipes wind organ
.PHONY: parity banks

build/vibeorgan:
	git init -q $@
	cd $@ && git fetch -q --depth 1 https://github.com/pemaceelectro-cmd/vibeorgan.git "$$(cat ../../reference/UPSTREAM_COMMIT)" && git checkout -q FETCH_HEAD

build/parity/ref/liborgan_core.a: | $(VIBEORGAN)
	$(CMAKE) -S $(REF) -B build/parity/ref -DCMAKE_BUILD_TYPE=Release -DORGAN_BUILD_APPS=OFF
	$(CMAKE) --build build/parity/ref --target organ_core --parallel $(JOBS)

$(COMPARE:%=build/parity/compare_%): build/parity/compare_%: tests/compare_%.cpp plugin/OrganHost.h build/parity/ref/liborgan_core.a build/parity/liborgan_dsp.a
	$(CXX) $(PARITYFLAGS) $< build/parity/ref/liborgan_core.a build/parity/liborgan_dsp.a -o $@

$(NN:%=build/parity/church_%.o): build/parity/church_%.o: generated/church_%.cpp generated/church_%_dsp.h
	@mkdir -p build/parity
	$(CXX) $(PARITYFLAGS) -c $< -o $@

build/parity/liborgan_dsp.a: $(NN:%=build/parity/church_%.o) plugin/Churches.cpp plugin/Temperaments.cpp plugin/OrganHost.h $(VOICES:%=generated/%_dsp.h)
	$(CXX) $(PARITYFLAGS) -c plugin/Churches.cpp -o build/parity/Churches.o
	$(CXX) $(PARITYFLAGS) -c plugin/Temperaments.cpp -o build/parity/Temperaments.o
	ar rcs $@ $(NN:%=build/parity/church_%.o) build/parity/Churches.o build/parity/Temperaments.o

$(NN:%=build/parity/compare_church_%): build/parity/compare_church_%: tests/compare_church.cpp generated/church_%_dsp.h build/parity/ref/liborgan_core.a
	@mkdir -p build/parity
	$(CXX) $(PARITYFLAGS) -DCHURCH=church_$*_dsp -DHEADER='"../generated/church_$*_dsp.h"' $< build/parity/ref/liborgan_core.a -o $@

parity: cpp $(COMPARE:%=build/parity/compare_%) $(NN:%=build/parity/compare_church_%)
	NODE="$(NODE)" tests/parity.sh "$(VIBEORGAN)/examples/organs"

build/parity/gen_banks: tools/gen_banks.cpp build/parity/ref/liborgan_core.a
	$(CXX) $(PARITYFLAGS) $< build/parity/ref/liborgan_core.a -o $@

banks: build/parity/gen_banks
	for f in "$(VIBEORGAN)"/examples/organs/*.organ.json; do n=$$(basename "$$f" | cut -c1-2); \
	  b=$$(ls banks/$$n-*.json); $< "$$f" $$b dsp/rooms/$$(basename $$b .json).lib || exit 1; done
	$(PYTHON) scripts/gen_stops.py
