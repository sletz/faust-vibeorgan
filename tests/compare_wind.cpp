// The Faust tremulant and bellows against those of VibeOrgan, in relative pressure: the load of a chest jumps every
// half second, the tremulant starts after one second.
//   compare_wind in.bank.json
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include "nlohmann/json.hpp"
#include "dsp/Tremulant.h"
#include "dsp/WindSupply.h"
#define FAUSTFLOAT double
#include "../generated/wind_dsp.h"
#include "faust/gui/MapUI.h"

int main(int argc, char **argv) {
    using namespace organ::detail;
    std::ifstream in(argv[1]);
    const auto bank = nlohmann::json::parse(in);
    const auto &wind = bank["wind"];
    const int divisions = int(wind["divisions"].size()), sr = 48000;
    wind_dsp dsp;
    dsp.init(sr);
    MapUI ui;
    dsp.buildUserInterface(&ui);
    WindSupply supply[5];
    Trem trem[5];
    auto set = [&](int d, const char *name, double v) { ui.setParamValue("/Wind/Division_" + std::to_string(d) + "/" + name, v); };
    for (int d = 0; d < divisions; ++d) {
        const auto &r = wind["reservoirs"][wind["divisions"][d].get<int>()];
        const auto &b = r["bellows"];
        auto &s = supply[d];
        for (const char *k : {"nominal_pa", "capacity_cm2", "droop"}) set(d, k, r[k]);
        for (auto it = b.begin(); it != b.end(); ++it) set(d, it.key().c_str(), it.value());
        s.nominalPa = r["nominal_pa"]; s.capacity = r["capacity_cm2"]; s.droop = r["droop"]; s.recovery = r["recovery_seconds"];
        s.physical = true;
        s.bellows.volumeL = b["volume_l"]; s.bellows.plateAreaM2 = b["plate_area_m2"]; s.bellows.damping = b["damping"];
        s.bellows.trunkLengthM = b["trunk_length_m"]; s.bellows.trunkDiameterCm = b["trunk_diameter_cm"]; s.bellows.chestVolumeL = b["chest_volume_l"];
        s.prepare(sr);
        trem[d].reset();
    }
    const double smooth = 1 - std::exp(-1 / (.025 * sr));
    double worst = 0, lowest = 9, highest = 0, out[5][240], *outs[5];
    for (int d = 0; d < 5; ++d) outs[d] = out[d];
    for (int n = 0; n < sr * 6; n += 240) {
        if (n % (sr / 2) == 0)
            for (int d = 0; d < divisions; ++d) {
                supply[d].load = (n / (sr / 2)) % 2 ? supply[d].capacity * (.2 + .15 * (n / sr)) : 0;
                set(d, "load", supply[d].load);
            }
        if (n == sr)
            for (int d = 0; d < divisions; ++d) {
                trem[d].targetRate = 5.3 + .2 * d; trem[d].targetDepth = .05;
                set(d, "rate", trem[d].targetRate); set(d, "depth", .05);
            }
        dsp.compute(240, nullptr, outs);
        for (int i = 0; i < 240; ++i)
            for (int d = 0; d < divisions; ++d) {
                const double a = supply[d].tick() * trem[d].tick(sr, smooth);
                worst = std::max(worst, std::abs(a - out[d][i]));
                lowest = std::min(lowest, a); highest = std::max(highest, a);
            }
    }
    std::cout << argv[1] << ": pressure from " << lowest << " to " << highest << ", largest difference " << worst << "\n";
    return worst < 1e-9 ? 0 : 1;
}
