#include "FaustVibeOrgan.h"
#include "IPlug_include_in_plug_src.h"
#if IPLUG_EDITOR
#include "ConsoleView.h"
#endif
#include <cstdlib>
#include <thread>

using namespace faustorgan;

FaustVibeOrgan::FaustVibeOrgan(const InstanceInfo &info) : iplug::Plugin(info, MakeConfig(kNumParams, 1)) {
    GetParam(kOrgan)->InitEnum("Organ", 4, {"Central German Baroque 1740", "French Symphonic 1880", "French Classical 1750", "North German Baroque 1690",
        "French Romantic 1850", "German Romantic 1890", "Italian Renaissance 1600", "Iberian Baroque 1750", "English Romantic 1900", "French Neoclassical 1960"}, IParam::kFlagCannotAutomate);
    GetParam(kVolume)->InitDouble("Volume", 0., -60., 12., .1, "dB");
    GetParam(kWet)->InitDouble("Church", -1.4, -40., 24., .1, "dB");
    GetParam(kWidth)->InitDouble("Width", 75., 0., 100., 1., "%");
    GetParam(kPitch)->InitDouble("Pitch", 440., 392., 470., .1, "Hz");
    GetParam(kTemperament)->InitEnum("Temperament", 0, {"Equal", "Quarter-comma meantone", "Werckmeister III", "Vallotti", "Pythagorean",
        "Fifth-comma meantone", "Sixth-comma meantone", "Kirnberger III", "Kellner", "Young II", "Lehman Bach"});
    GetParam(kDirect)->InitDouble("Direct", 0., -60., 12., .1, "dB");
    GetParam(kEarly)->InitDouble("Early", 0., -60., 12., .1, "dB");
    GetParam(kLate)->InitDouble("Late", 0., -60., 12., .1, "dB");
    GetParam(kTremRate)->InitDouble("Trem. rate", 5.2, 1., 10., .01, "Hz");
    GetParam(kTremDepth)->InitDouble("Trem. depth", 4., 0., 20., .1, "%");
    for (int d = 0; d < maxDivisions; ++d) GetParam(kTrem0 + d)->InitBool(("Tremulant " + std::to_string(d + 1)).c_str(), false);
    install(int(GetParam(kOrgan)->Value()));
    requested = -1;
#if IPLUG_EDITOR
    mMakeGraphicsFunc = [&] { return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT)); };
    mLayoutFunc = [&](IGraphics *g) { layoutConsole(*g, *this); };
#endif
}

FaustVibeOrgan::~FaustVibeOrgan() = default;

// Main thread. The audio thread adopts the instrument at the start of a block; the old one is freed in OnIdle.
void FaustVibeOrgan::install(int index) {
    std::lock_guard<std::mutex> lock(installing);
    if (index < 0 || index >= kNumInstruments || index == loaded) return;
    int threads = std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 4);
    if (const char *s = std::getenv("FAUST_VIBEORGAN_THREADS")) threads = std::clamp(std::atoi(s), 1, 8);
    auto next = std::make_shared<Organ>(threads);
    next->load(std::string(kInstruments[index].json, kInstruments[index].size), index + 1);
    for (int s = 0; s < kMaxStops; ++s) console.stops[s] = s < int(next->stops.size()) && next->stops[std::size_t(s)].suggested;
    for (int a = 0; a < maxDivisions; ++a)
        for (int b = 0; b < maxDivisions; ++b) console.couplers[a][b] = next->couplers[a][b];
    for (auto &d : console.keys) d[0] = d[1] = 0;
    alive.push_back(next);
    shown = next;
    loaded = index;
    wanted.store(next.get(), std::memory_order_release);
}

void FaustVibeOrgan::OnParamChange(int index) {
    if (index == kOrgan) requested = int(GetParam(kOrgan)->Value());
}

void FaustVibeOrgan::OnIdle() {
    const int index = requested.exchange(-1);
    if (index >= 0) install(index);
    std::lock_guard<std::mutex> lock(installing);
    if (wanted.load() == playing.load())
        alive.erase(std::remove_if(alive.begin(), alive.end(), [&](const Shared &o) { return o != shown; }), alive.end());
}

// State: the drawn stops and the couplers of the instrument, then the parameters.
bool FaustVibeOrgan::SerializeState(IByteChunk &chunk) const {
    const int version = 1;
    int organIndex = int(GetParam(kOrgan)->Value());
    chunk.Put(&version);
    chunk.Put(&organIndex);
    for (const auto &s : console.stops) { const char on = s.load(); chunk.Put(&on); }
    for (const auto &row : console.couplers) for (const auto &c : row) { const char on = c.load(); chunk.Put(&on); }
    return SerializeParams(chunk);
}

int FaustVibeOrgan::UnserializeState(const IByteChunk &chunk, int pos) {
    int version = 0, index = 0;
    char stops[kMaxStops], couplers[maxDivisions * maxDivisions];
    if ((pos = chunk.Get(&version, pos)) < 0 || version != 1 || (pos = chunk.Get(&index, pos)) < 0 || index < 0 || index >= kNumInstruments) return -1;
    if ((pos = chunk.GetBytes(stops, sizeof stops, pos)) < 0 || (pos = chunk.GetBytes(couplers, sizeof couplers, pos)) < 0) return -1;
    pos = UnserializeParams(chunk, pos);
    if (pos < 0) return pos;
    install(index);
    requested = -1;
    for (int s = 0; s < kMaxStops; ++s) console.stops[s] = stops[s] == 1;
    for (int c = 0; c < maxDivisions * maxDivisions; ++c) console.couplers[c / maxDivisions][c % maxDivisions] = couplers[c] == 1;
    return pos;
}

#if IPLUG_DSP
void FaustVibeOrgan::OnReset() {
    restart = true;
    const int rate = int(std::lround(GetSampleRate()));
    SetLatency(rate == faustorgan::sampleRate || !organ::OutputRateConverter::supported(rate) ? 0 : (organ::OutputRateConverter::sourceDelay * rate + 24000) / 48000);
}

void FaustVibeOrgan::ProcessMidiMsg(const IMidiMsg &msg) {
    if (eventCount < int(events.size())) events[std::size_t(eventCount++)] = msg;
    else console.panic = true;
}

// The notes of the demo, as MIDI on the channels of the great and of the pedals.
void FaustVibeOrgan::playDemo(const Organ &o, int frames) {
    const bool on = console.demo;
    if (on != demoOn) {
        demoOn = on;
        demoTime = 0;
        console.panic = true; // both ways: from silence, and back to it
        return;
    }
    if (!on) return;
    int channels[2]{};
    for (int d = 0; d < int(o.divisions.size()); ++d) if (o.divisions[std::size_t(d)].id == "pedal") channels[1] = d;
    const double rate = GetSampleRate(), from = demoTime / rate, to = (demoTime + frames) / rate;
    bool over = true;
    for (int i = 0; i < kScoreLength; ++i) {
        const auto &n = kScore[i];
        const double stop = n.start + n.duration;
        const int channel = channels[n.pedal];
        IMidiMsg msg;
        // Offs first: a repeated key speaks again
        if (stop >= from && stop < to) { msg.MakeNoteOffMsg(n.key, int((stop - from) * rate), channel); ProcessMidiMsg(msg); }
        if (n.start >= from && n.start < to) { msg.MakeNoteOnMsg(n.key, 100, int((n.start - from) * rate), channel); ProcessMidiMsg(msg); }
        over = over && stop < from;
    }
    demoTime += frames;
    if (over) { console.demo = false; demoOn = false; }
    for (int i = 1; i < eventCount; ++i)
        for (int j = i; j > 0 && events[std::size_t(j - 1)].mOffset > events[std::size_t(j)].mOffset; --j) std::swap(events[std::size_t(j - 1)], events[std::size_t(j)]);
}

void FaustVibeOrgan::ProcessBlock(sample **, sample **out, int frames) {
    auto *o = wanted.load(std::memory_order_acquire);
    const bool changed = o != playing.load(std::memory_order_relaxed);
    playing.store(o, std::memory_order_release);
    const int rate = int(std::lround(GetSampleRate()));
    if (!o || !converter.configure(rate)) {     // 44.1 to 192 kHz
        std::fill_n(out[0], frames, 0.); std::fill_n(out[1], frames, 0.);
        eventCount = 0;
        return;
    }
    if (restart.exchange(false)) converter.reset();
    if (changed) std::memset(applied, 0, sizeof applied);
    if (console.panic.exchange(false)) {
        o->allOff();
        std::memset(applied, 0, sizeof applied);
        for (auto &d : console.keys) d[0] = d[1] = 0;
        eventCount = 0;
    }
    const int divisions = int(o->divisions.size());
    o->setTuning(GetParam(kPitch)->Value(), int(GetParam(kTemperament)->Value()));
    o->setVolumeDb(GetParam(kVolume)->Value() <= -60 ? -80 : GetParam(kVolume)->Value());
    o->setWetDb(GetParam(kWet)->Value() <= -40 ? -80 : GetParam(kWet)->Value());
    o->setStereoWidth(GetParam(kWidth)->Value());
    o->setLevels(GetParam(kDirect)->Value(), GetParam(kEarly)->Value(), GetParam(kLate)->Value());
    for (int d = 0; d < divisions; ++d) {
        o->setTremulant(d, GetParam(kTremRate)->Value(), GetParam(kTrem0 + d)->Bool() ? GetParam(kTremDepth)->Value() / 100 : 0);
        for (int k = 0; k < divisions; ++k) o->setCoupler(d, k, console.couplers[d][k]);
        for (int w = 0; w < 2; ++w) {
            const std::uint64_t now = console.keys[d][w], moved = now ^ applied[d][w];
            for (int b = 0; moved && b < 64; ++b)
                if (moved >> b & 1) (now >> b & 1) ? o->noteOn(d, 64 * w + b) : o->noteOff(d, 64 * w + b);
            applied[d][w] = now;
        }
    }
    for (std::size_t s = 0; s < o->stops.size(); ++s) o->setStop(int(s), console.stops[s]);

    float left[256], right[256];
    double a[256], b[256];
    const auto source = [&](float *l, float *r, int n) {
        o->render(a, b, n);
        for (int i = 0; i < n; ++i) { l[i] = float(a[i]); r[i] = float(b[i]); }
    };
    int cursor = 0;
    const auto render = [&](int end) {
        while (cursor < end) {
            const int n = std::min(256, end - cursor);
            converter.render(left, right, n, source);
            for (int i = 0; i < n; ++i) { out[0][cursor + i] = left[i]; out[1][cursor + i] = right[i]; }
            cursor += n;
        }
    };
    playDemo(*o, frames);
    for (int i = 0; i < eventCount; ++i) {
        const auto &m = events[std::size_t(i)];
        render(std::clamp(m.mOffset, cursor, frames));
        const int d = o->routes[m.Channel() & 15];
        switch (m.StatusMsg()) {
        case IMidiMsg::kNoteOn: m.Velocity() ? o->noteOn(d, m.NoteNumber()) : o->noteOff(d, m.NoteNumber()); break;
        case IMidiMsg::kNoteOff: o->noteOff(d, m.NoteNumber()); break;
        case IMidiMsg::kControlChange:
            if (m.mData1 == 11) o->setExpression(d, m.mData2 / 127.);
            if (m.mData1 == 120 || m.mData1 == 123) { o->allOff(); std::memset(applied, 0, sizeof applied); }
            break;
        default: break;
        }
    }
    render(frames);
    eventCount = 0;
    console.speaking = o->speaking();
    for (int d = 0; d < divisions; ++d) {
        std::uint64_t word[2]{};
        for (int n = 0; n < 128; ++n) if (o->down(d, n)) word[n >> 6] |= std::uint64_t(1) << (n & 63);
        console.down[d][0] = word[0]; console.down[d][1] = word[1];
        console.pressure[d] = float(o->pressure(d));
    }
}
#endif
