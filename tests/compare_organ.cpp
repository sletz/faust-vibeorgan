// The whole Faust organ against VibeOrgan: same instrument, chords on every division, tremulant, default stops, wind
// and church. The pipes have the same random seeds, so the two can be subtracted.
//   compare_organ in.organ.json in.bank.json church [worst accepted, dB] [threads] [out.wav-like raw float file]
#include "../plugin/OrganHost.h"
#include "OrganDocumentInternal.h"
#include "OrganEngine.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

int main(int argc, char **argv) {
    std::istringstream compiled(organ::compileDocument(argv[1], 48000));
    auto theirs = organ::Engine::load(compiled);
    std::ifstream in(argv[2]);
    faustorgan::Organ mine(argc > 5 ? std::atoi(argv[5]) : 4);
    mine.load(std::string(std::istreambuf_iterator<char>(in), {}), std::atoi(argv[3]));
    for (std::size_t s = 0; s < mine.stops.size(); ++s) mine.setStop(int(s), theirs->stops()[s].enabled);
    theirs->setWetDb(theirs->defaultWetDb()); theirs->setGainDb(0); theirs->setStereoWidth(theirs->defaultStereoWidth());
    const int divisions = int(mine.divisions.size());
    for (int d = 0; d < divisions; ++d) theirs->setTremulant(d, 5.2 + .1 * d, d == 1 ? .04 : 0), mine.setTremulant(d, 5.2 + .1 * d, d == 1 ? .04 : 0);
    const int frames = 48000 * 4, block = 512;
    std::vector<float> l(frames), r(frames);
    std::vector<double> a(frames), b(frames);
    double times[2]{};
    int most = 0;
    for (int n = 0; n < frames; n += block) {
        const int chord = n / block;
        for (int d = 0; d < divisions; ++d)
            for (int k : {0, 4, 7, 12}) {
                const int note = (mine.divisions[d].id == "pedal" ? 36 : 55) + k;
                if (chord == 8 * d) { theirs->noteOnDivision(d, note); mine.noteOn(d, note); }
                if (chord == 220 + 8 * d) { theirs->noteOffDivision(d, note); mine.noteOff(d, note); }
            }
        const int count = std::min(block, frames - n);
        auto t0 = std::chrono::steady_clock::now();
        theirs->render(&l[n], &r[n], count);
        auto t1 = std::chrono::steady_clock::now();
        mine.render(&a[n], &b[n], count);
        auto t2 = std::chrono::steady_clock::now();
        times[0] += std::chrono::duration<double>(t1 - t0).count(); times[1] += std::chrono::duration<double>(t2 - t1).count();
        most = std::max(most, mine.speaking());
        if (chord == 100) for (int d = 0; d < divisions; ++d)
            if (std::abs(theirs->windPressure(d) - mine.pressure(d)) > .1 * std::abs(1 - mine.pressure(d)) + .05) std::cout << "wind " << d << ": " << theirs->windPressure(d) << " " << mine.pressure(d) << "\n";
    }
    double e = 0, s = 0, peak = 0;
    for (int n = 0; n < frames; ++n) {
        e += std::pow(l[n] - a[n], 2) + std::pow(r[n] - b[n], 2); s += double(l[n]) * l[n] + double(r[n]) * r[n];
        peak = std::max({peak, std::abs(a[n]), std::abs(b[n])});
    }
    if (argc > 6) { std::ofstream f(argv[6], std::ios::binary); for (int n = 0; n < frames; ++n) { float x[2]{float(a[n]), float(b[n])}; f.write(reinterpret_cast<char *>(x), 8); } }
    const double db = 10 * std::log10(e / s);
    std::cout << mine.name << ": error " << db << " dB, " << most << " pipes, peak " << peak << ", % of real time: original " << times[0] * 25 << ", Faust " << times[1] * 25 << "\n";
    return db <= (argc > 4 ? std::atof(argv[4]) : 0) ? 0 : 1;
}
