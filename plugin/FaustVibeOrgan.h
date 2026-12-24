#pragma once
#include "IPlug_include_in_plug_hdr.h"
#include "Instruments.h"
#include "OrganHost.h"
#include "third_party/vibeorgan/OutputRateConverter.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>

constexpr int kMaxStops = 64;

enum EParams {
    kOrgan = 0, kVolume, kWet, kWidth, kPitch, kTemperament, kDirect, kEarly, kLate, kTremRate, kTremDepth,
    kTrem0, kNumParams = kTrem0 + faustorgan::maxDivisions
};

class FaustVibeOrgan final : public iplug::Plugin {
public:
    // What the console asks for (written by the interface and the host, read by the audio thread) and what it shows.
    struct Console {
        std::atomic<bool> stops[kMaxStops]{}, couplers[faustorgan::maxDivisions][faustorgan::maxDivisions]{};
        std::atomic<std::uint64_t> keys[faustorgan::maxDivisions][2]{};  // pressed with the mouse
        std::atomic<std::uint64_t> down[faustorgan::maxDivisions][2]{};  // held, for display
        std::atomic<float> pressure[faustorgan::maxDivisions]{};
        std::atomic<int> speaking{0};
        std::atomic<bool> panic{false}, demo{false};
    };

    explicit FaustVibeOrgan(const iplug::InstanceInfo &info);
    ~FaustVibeOrgan() override;
    void OnIdle() override;
    void OnParamChange(int index) override;
    bool SerializeState(iplug::IByteChunk &chunk) const override;
    int UnserializeState(const iplug::IByteChunk &chunk, int pos) override;
#if IPLUG_DSP
    void ProcessBlock(iplug::sample **in, iplug::sample **out, int frames) override;
    void ProcessMidiMsg(const iplug::IMidiMsg &msg) override;
    void OnReset() override;
#endif
    const faustorgan::Organ *organ() const { return shown.get(); }
    Console console;

private:
    using Shared = std::shared_ptr<faustorgan::Organ>;
    void install(int index);
    Shared shown;                                       // the interface's reference to the instrument
    std::vector<Shared> alive;                          // kept until the audio thread has left them
    std::atomic<faustorgan::Organ *> wanted{nullptr}, playing{nullptr};
    std::atomic<int> requested{-1};
    int loaded = -1;
    mutable std::mutex installing;
    organ::OutputRateConverter converter;
    std::array<iplug::IMidiMsg, 2048> events{};
    int eventCount = 0;
    void playDemo(const faustorgan::Organ &o, int frames);
    bool demoOn = false;
    double demoTime = 0; // host samples
    std::uint64_t applied[faustorgan::maxDivisions][2]{};
    std::atomic<bool> restart{false};
};
