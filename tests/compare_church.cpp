// The Faust church against that of VibeOrgan: noise bursts, different in every windchest, then their tail.
//   compare_church in.organ.json [worst accepted, dB]      compiled with -DCHURCH=church_05_dsp -DHEADER="..."
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <vector>
#define FAUSTFLOAT float
#include HEADER
#include "OrganDocumentInternal.h"
#include "OrganEngine.h"
#include "OrganEngineState.h"

static void flushDenormals() {
#if defined(__aarch64__)
    unsigned long long fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr | (1ull << 24)));
#elif defined(__SSE__)
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
}

int main(int argc, char **argv) {
    using namespace organ;
    std::ifstream in(argv[1]);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    std::istringstream compiled(compileDocument(argv[1], 48000));
    auto engine = Engine::load(compiled);
    const auto root = document::J::parse(text);
    // Zones of the original in the order of the port: C side, C-sharp side of each division
    std::vector<std::string> ids;
    for (const auto &z : root["acoustics"]["zones"]) ids.push_back(z["id"]);
    std::vector<int> order;
    for (const auto &d : engine->divisions())
        for (const char *side : {"_c", "_cs"})
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (ids[i] == d.name + side) order.push_back(int(i));
    const int zones = int(order.size()), frames = 48000 * 2, block = 64;
    std::unique_ptr<CHURCH> church(new CHURCH);
    church->init(48000);
    if (church->getNumInputs() != 2 * zones) { std::cerr << "zones\n"; return 1; }
    std::mt19937 random(1);
    std::normal_distribution<double> normal(0, .05);
    std::vector<std::vector<float>> input(2 * zones, std::vector<float>(frames));
    std::vector<double> sources(std::size_t(frames) * 2 * zones);
    for (int z = 0; z < zones; ++z)
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < 24000; ++n) {
                const float x = n % 6000 < 1500 ? float(normal(random)) : 0.f;
                input[2 * z + c][n] = x;
                sources[std::size_t(n) * 2 * zones + order[z] + c * zones] = x;
            }
    std::vector<double> a(2 * frames);
    std::vector<float> l(frames), r(frames);
    auto t0 = std::chrono::steady_clock::now();
    engine->renderMonitor(sources.data(), frames, a.data());
    auto t1 = std::chrono::steady_clock::now();
    flushDenormals();
    for (int n = 0; n < frames; n += block) {
        float *ins[32], *outs[2]{&l[n], &r[n]};
        for (int i = 0; i < 2 * zones; ++i) ins[i] = &input[i][n];
        church->compute(block, ins, outs);
    }
    auto t2 = std::chrono::steady_clock::now();
    double e = 0, s = 0, first = 0;
    for (int n = 0; n < frames; ++n) {
        e += std::pow(a[2 * n] - l[n], 2) + std::pow(a[2 * n + 1] - r[n], 2);
        s += a[2 * n] * a[2 * n] + a[2 * n + 1] * a[2 * n + 1];
        if (n < 3000) first = 10 * std::log10((e + 1e-300) / (s + 1e-300));
    }
    const double db = 10 * std::log10(e / s), us = 1e6 / frames;
    std::cout << argv[1] + std::string(argv[1]).rfind('/') + 1 << ": error " << db << " dB (first 60 ms " << first << "); us per sample: original "
              << std::chrono::duration<double>(t1 - t0).count() * us << ", Faust " << std::chrono::duration<double>(t2 - t1).count() * us << "\n";
    return db <= (argc > 2 ? std::atof(argv[2]) : 0) ? 0 : 1;
}
