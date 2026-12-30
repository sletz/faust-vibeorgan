// The Faust pipes against those of VibeOrgan, sample by sample: every rank of an instrument, some notes of
// each, held then released, on the same wind and with the same random seeds. A flue pipe is played twice, the second
// time 13 ms after the end of the first: its wind has stopped, its sound has not died.
//   compare_pipes in.organ.json in.bank.json [step in semitones] [worst accepted, dB]
#include "OrganDocumentInternal.h"
#include "dsp/PipeModel.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#define FAUSTFLOAT double
#include "../generated/flue_dsp.h"
#include "../generated/reed_dsp.h"

namespace organ::document {
void pipe(std::ostream &out, const Voice &v, int note, double f, double gain, int zone, int sr, int rank, bool windModel, bool character);
}
using organ::document::J;
struct Zones : UI {
    std::map<std::string, double *> zone;
    void openTabBox(const char *) override {}
    void openHorizontalBox(const char *) override {}
    void openVerticalBox(const char *) override {}
    void closeBox() override {}
    void addButton(const char *n, double *z) override { zone[n] = z; }
    void addCheckButton(const char *n, double *z) override { zone[n] = z; }
    void addVerticalSlider(const char *n, double *z, double, double, double, double) override { zone[n] = z; }
    void addHorizontalSlider(const char *n, double *z, double, double, double, double) override { zone[n] = z; }
    void addNumEntry(const char *n, double *z, double, double, double, double) override { zone[n] = z; }
    void addHorizontalBargraph(const char *n, double *z, double, double) override { zone[n] = z; }
    void addVerticalBargraph(const char *n, double *z, double, double) override { zone[n] = z; }
    void addSoundfile(const char *, const char *, Soundfile **) override {}
};
static double at(const J &x, int i) { return x.is_array() ? x[std::size_t(i)].get<double>() : x.get<double>(); }

int main(int argc, char **argv) {
    using namespace organ;
    if (argc < 3) return 2;
    const int step = argc > 3 ? std::atoi(argv[3]) : 6;
    const double accepted = argc > 4 ? std::atof(argv[4]) : 0;
    J organDoc, bank;
    std::ifstream(argv[1]) >> organDoc;
    std::ifstream(argv[2]) >> bank;
    // The voices of the bank are those of the instrument, in the same order.
    std::vector<const J *> sources;
    std::vector<std::string> names;
    const J &root = organDoc.contains("organ") ? organDoc["organ"] : organDoc;
    for (const auto &entry : root["stops"])
        for (const auto &v : entry["stop"]["voices"]) { sources.push_back(&v["voice"]); names.push_back(v["id"]); }
    std::map<int, std::unique_ptr<document::Voice>> voices;
    std::unique_ptr<dsp> faust[2]{std::unique_ptr<dsp>(new flue_dsp), std::unique_ptr<dsp>(new reed_dsp)};
    Zones zones[2];
    for (int k = 0; k < 2; ++k) { faust[k]->init(48000); faust[k]->buildUserInterface(&zones[k]); }
    double worst = -1e9, mine[5]{}, theirs[5]{};
    int count = 0, counts[5]{};
    for (const auto &stop : bank["stops"])
        for (const auto &rank : stop["ranks"]) {
            const int id = rank["voice"], low = rank["low"], high = rank["high"];
            const J &voice = bank["voices"][std::size_t(id)];
            const bool reed = voice["type"] == "reed";
            auto &source = voices[id];
            if (!source) source.reset(new document::Voice(*sources[std::size_t(id)]));
            double stopWorst = -1e9; int worstNote = 0;
            for (int note = low; note <= high; note += step) {
                const int i = note - low;
                const double gain = at(rank["gain"], i);
                if (gain == 0) continue;
                const double f = 440 * std::pow(2., (note - 69) / 12.) * rank["multiplier"].get<double>();
                const std::uint32_t seed = 12345u + std::uint32_t(++count) * 2654435761u;
                std::stringstream record; record.imbue(std::locale::classic()); record << std::setprecision(17);
                document::pipe(record, *source, note, f, gain, 0, 48000, 0, true, true);
                detail::Reader r{record};
                detail::Pipe p; p.read(r, 48000, 1, true, true, true, true);
                if (const char *off = std::getenv("OFF")) {   // to locate a difference
                    const std::string o = off;
                    if (o.find('w') != o.npos) p.wanderDepth = 0;
                    if (o.find('t') != o.npos) p.jd.turbulence = 0;
                    if (o.find('n') != o.npos) p.parameters[detail::FlueParam::NoiseAttack] = 0;
                    if (o.find('m') != o.npos) p.jd.toneLength = 0;
                }
                p.note = note; p.rng = seed; p.seedWander();
                auto &z = zones[reed].zone;
                for (const auto &[key, value] : voice.items())
                    if (z.count(key)) *z.at(key) = at(value, note - voice["low"].get<int>());
                    else if (key != "type" && key != "low") { std::cerr << "no control " << key << "\n"; return 1; }
                for (const char *key : {"gain", "bore", "tone_gain", "tone_limit", "tone_periods", "tone_phase", "chiff_db"})
                    if (z.count(key)) *z.at(key) = at(rank.at(key), i);
                if (const char *off = reed ? nullptr : std::getenv("OFF")) {
                    const std::string o = off;
                    if (o.find('w') != o.npos) *z.at("wander_depth") = 0;
                    if (o.find('t') != o.npos) *z.at("turbulence") = 0;
                    if (o.find('n') != o.npos) *z.at("noiseAttack") = 0;
                    if (o.find('m') != o.npos) *z.at("tone_periods") = 0;
                }
                *z.at("freq") = f; *z.at("seed") = double(std::int32_t(seed)); *z.at("pan") = 0;
                faust[reed]->instanceClear();
                const int held = 48000, total = 48000 * 3 / 2, block = 64;
                const auto down = [&](int n) { return n < held && (reed || n < 24000 || n >= 24640); };
                std::vector<double> wind(total), a(total), b(total), side(total);
                for (int n = 0; n < total; ++n) wind[n] = n < 24000 ? 1 : 1 + .2 * std::sin(6.2831853 * 5 * (n - 24000) / 48000.);
                auto t0 = std::chrono::steady_clock::now();
                for (int n = 0; n < total; n += block) {
                    if (down(n) && !p.gate) { p.gate = true; p.tail = 0; }   // as Engine::Impl::updateNote
                    if (!down(n) && p.gate) p.beginRelease();
                    p.render(&wind[n], 1, block, 48000, [&](int k, double y) { a[n + k] = y; });
                }
                auto t1 = std::chrono::steady_clock::now();
                for (int n = 0; n < total; n += block) {
                    *z.at("gate") = down(n);
                    double *in[1]{&wind[n]}, *out[2]{&b[n], &side[n]};
                    faust[reed]->compute(block, in, out);
                }
                auto t2 = std::chrono::steady_clock::now();
                const int family = reed ? 4 : p.factor == 1 ? 0 : p.factor == 4 ? 1 : p.factor == 8 ? 2 : 3;
                ++counts[family];
                theirs[family] += std::chrono::duration<double>(t1 - t0).count();
                mine[family] += std::chrono::duration<double>(t2 - t1).count();
                if (std::getenv("DUMP") && reed) {
                    for (int n = 0; n < 420; n += 15) std::cout << std::scientific << std::setprecision(8) << n << " " << a[n] << " " << b[n] - a[n] << "\n";
                    return 0;
                }
                double e = 0, s = 0; int first = -1;
                for (int n = 0; n < total; ++n) {
                    e += (a[n] - b[n]) * (a[n] - b[n]); s += a[n] * a[n];
                    if (first < 0 && std::abs(a[n] - b[n]) > 1e-6 * gain) first = n;
                }
                const double db = 10 * std::log10((e + 1e-300) / (s + 1e-300));
                if (std::getenv("NOTES")) std::cout << "    note " << note << " f " << f << " error " << db << " dB, first " << first
                    << ", alive " << *z.at("alive") << " tail " << p.tail << " rms " << std::sqrt(s / total) << "\n";
                if (!(db <= stopWorst)) { stopWorst = db; worstNote = note; }
            }
            std::cout << std::left << std::setw(28) << stop["name"].get<std::string>() << " " << std::setw(44) << names[std::size_t(id)] << std::right << std::setw(8)
                      << std::fixed << std::setprecision(1) << stopWorst << " dB (note " << worstNote << ")\n";
            if (!(stopWorst <= worst)) worst = stopWorst;
        }
    std::cout << count << " notes, worst error " << worst << " dB\n";
    const char *families[]{"flue", "flue x4", "flue x8", "flue x16", "reed"};
    for (int k = 0; k < 5; ++k)
        if (counts[k]) std::cout << families[k] << ": " << counts[k] << " notes, ns per sample: original " << 1e6 * theirs[k] / counts[k] / 1.5 / 48
                                 << ", Faust " << 1e6 * mine[k] / counts[k] / 1.5 / 48 << "\n";
    return worst <= accepted ? 0 : 1;
}
