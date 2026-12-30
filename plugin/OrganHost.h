// The organ around the Faust programs: it reads an instrument (banks/*.json), gives each speaking pipe a voice
// (dsp/flue.dsp or dsp/reed.dsp), blows them with dsp/wind.dsp and lets them sound in dsp/church_NN.dsp.
// All of it runs at 48 kHz, in tiles of 64 samples. No allocation, lock or file access after load().
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#define FAUSTFLOAT double
#include "../generated/flue_dsp.h"
#include "../generated/reed_dsp.h"
#include "../generated/wind_dsp.h"
#include "nlohmann/json.hpp"
#include "third_party/vibeorgan/RenderWorkers.h" // and ScopedDenormals.h

namespace faustorgan {

dsp *newChurch(int index); // generated/church_NN.cpp

constexpr int tile = 64, maxDivisions = 5, maxZones = 2 * maxDivisions, sampleRate = 48000;

// Cents above equal temperament from C to B, A unchanged (from PitchResampler.h of VibeOrgan).
constexpr int temperamentCount = 11;
extern const std::array<const char *, temperamentCount> temperamentNames;
extern const double temperamentCents[temperamentCount][12];

// The controls of a Faust class, by the last part of their address or by the whole of it.
struct Controls : UI {
    std::vector<std::string> path;
    std::vector<std::pair<std::string, FAUSTFLOAT *>> all;
    void open(const char *n) { path.push_back(n); }
    void openTabBox(const char *n) override { open(n); }
    void openHorizontalBox(const char *n) override { open(n); }
    void openVerticalBox(const char *n) override { open(n); }
    void closeBox() override { path.pop_back(); }
    void add(const char *n, FAUSTFLOAT *z) {
        std::string s;
        for (const auto &p : path) s += p + "/";
        all.push_back({s + n, z});
    }
    void addButton(const char *n, FAUSTFLOAT *z) override { add(n, z); }
    void addCheckButton(const char *n, FAUSTFLOAT *z) override { add(n, z); }
    void addVerticalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { add(n, z); }
    void addHorizontalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { add(n, z); }
    void addNumEntry(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { add(n, z); }
    void addHorizontalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { add(n, z); }
    void addVerticalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { add(n, z); }
    void addSoundfile(const char *, const char *, Soundfile **) override {}
    // The control whose address ends with `name` (whole labels)
    FAUSTFLOAT *find(const std::string &name) const {
        for (const auto &[address, z] : all)
            if (address.size() >= name.size() && address.compare(address.size() - name.size(), name.size(), name) == 0 &&
                (address.size() == name.size() || address[address.size() - name.size() - 1] == '/'))
                return z;
        throw std::runtime_error("no control " + name);
    }
};

// Voices of one kind of pipe. Every instance has its controls at the same offsets.
struct VoicePool {
    std::vector<std::unique_ptr<dsp>> voices;
    std::vector<int> free;
    Controls controls; // those of voice 0
    template <class T> void prepare(int count) {
        for (int i = 0; i < count; ++i) {
            voices.emplace_back(new T);
            voices.back()->init(sampleRate);
            free.push_back(count - 1 - i);
        }
        voices[0]->buildUserInterface(&controls);
    }
    std::ptrdiff_t offset(const std::string &name) const {
        return reinterpret_cast<char *>(controls.find(name)) - reinterpret_cast<char *>(voices[0].get());
    }
    FAUSTFLOAT &at(int voice, std::ptrdiff_t offset) const {
        return *reinterpret_cast<FAUSTFLOAT *>(reinterpret_cast<char *>(voices[std::size_t(voice)].get()) + offset);
    }
};

class Organ {
public:
    struct Division { std::string id; int low, high; };
    struct Stop { std::string name; int division; bool drawn = false, suggested = false; };

    explicit Organ(int threads = 1, int flues = 384, int reeds = 128) : workers(std::max(1, threads)) {
        pools[0].prepare<flue_dsp>(flues);
        pools[1].prepare<reed_dsp>(reeds);
        const char *common[] = {"freq", "gain", "gate", "seed", "pan", "alive"};
        for (int k = 0; k < 2; ++k)
            for (int i = 0; i < 6; ++i) offsets[k][i] = pools[k].offset(common[i]);
        for (auto &r : routes) r = 0;
    }

    // Not from the audio thread. `church` is the index from 1 of the instrument.
    void load(const std::string &bank, int church) {
        const auto j = nlohmann::json::parse(bank);
        name = j.at("name");
        master = j.at("master");
        wetDb = j.at("wetDb");
        stereoWidth = j.at("stereoWidth");
        for (const auto &d : j.at("divisions")) divisions.push_back({d.at("id"), d.at("low"), d.at("high")});
        if (divisions.size() > std::size_t(maxDivisions)) throw std::runtime_error("too many divisions");
        for (const auto &z : j.at("zones")) {
            Zone zone{z.at("width"), z.at("layout"), {}};
            for (std::size_t i = 0; i < 8; ++i) zone.rankOffsets[i] = z.at("rankOffsets").at(i);
            zones.push_back(zone);
        }
        for (int d = 0; d < maxDivisions; ++d) couplers[d][d] = true;
        for (const auto &c : j.at("couplers")) couplers[c.at(0).get<int>()][c.at(1).get<int>()] = true;
        std::vector<Voicing> voicings;
        for (const auto &v : j.at("voices")) voicings.push_back(voicing(v));
        const auto at = [](const nlohmann::json &x, int i) { return x.is_array() ? x.at(std::size_t(i)).get<double>() : x.get<double>(); };
        for (const auto &s : j.at("stops")) {
            const int index = int(stops.size());
            stops.push_back({s.at("name"), s.at("division"), false, s.at("enabled")});
            for (int note = 0; note < 128; ++note)
                for (const auto &r : s.at("ranks")) {
                    const int low = r.at("low"), high = r.at("high");
                    if (note < low || note > high) continue;
                    const auto &voice = voicings[r.at("voice").get<std::size_t>()];
                    const int i = note - low;
                    Pipe p;
                    p.stop = index; p.division = stops.back().division; p.note = note; p.reed = voice.reed;
                    p.zone = 2 * p.division + (note & 1);
                    p.rank = r.at("rank").get<int>() & 7;
                    p.gain = at(r.at("gain"), i);
                    if (p.gain == 0) continue;
                    p.freq = 440 * std::exp2((note - 69) / 12.) * r.at("multiplier").get<double>();
                    p.settings.reserve(voice.fields.size() + 5);
                    for (const auto &[offset, values] : voice.fields)
                        p.settings.push_back({offset, values.size() == 1 ? values[0] : values.at(std::size_t(note - voice.low))});
                    p.bore = at(r.at("bore"), i);
                    p.boreOffset = pools[p.reed].offset("bore");
                    if (!p.reed)
                        for (const char *key : {"tone_gain", "tone_limit", "tone_periods", "tone_phase", "chiff_db"})
                            p.settings.push_back({pools[0].offset(key), at(r.at(key), i)});
                    const double diameter = voice.at("boreDiameter", note), area = 3.14159265358979323846 * diameter * diameter * 2.5e-3;
                    p.aperture = area * (p.reed ? .025 * voice.at("reedGap", note) : .035);
                    p.seed = double(std::int32_t(12345u + std::uint32_t(pipes.size()) * 2654435761u));
                    byNote[std::size_t(note)].push_back(int(pipes.size()));
                    pipes.push_back(std::move(p));
                }
        }
        active.reserve(pipes.size());
        wind.init(sampleRate);
        Controls windControls;
        wind.buildUserInterface(&windControls);
        reservoirs = int(j.at("wind").is_null() ? 0 : j.at("wind").at("reservoirs").size());
        for (int d = 0; d < maxDivisions; ++d) {
            const std::string box = "Division " + std::to_string(d) + "/";
            windControl[d] = {windControls.find(box + "rate"), windControls.find(box + "depth"), windControls.find(box + "load")};
            const bool blown = reservoirs && d < int(divisions.size());
            *windControls.find(box + "bellows") = blown;
            if (!blown) continue;
            reservoirOf[d] = j.at("wind").at("divisions").at(std::size_t(d));
            const auto &r = j.at("wind").at("reservoirs").at(std::size_t(reservoirOf[d]));
            for (const char *key : {"nominal_pa", "capacity_cm2", "droop"}) *windControls.find(box + key) = r.at(key);
            for (const auto &[key, value] : r.at("bellows").items()) *windControls.find(box + key) = value.get<double>();
        }
        room.reset(newChurch(church));
        if (!room) throw std::runtime_error("unknown church");
        room->init(sampleRate);
        Controls c;
        room->buildUserInterface(&c);
        const char *names[] = {"Wet", "Direct", "Early", "Late", "Volume"};
        for (int i = 0; i < 5; ++i) roomControl[std::size_t(i)] = c.find(names[i]);
        setWetDb(wetDb);
        setVolumeDb(0);
        if (room->getNumInputs() != 2 * int(zones.size())) throw std::runtime_error("the church is not that of the instrument");
        for (int channel = 0; channel < 16; ++channel) routes[channel] = channel < int(divisions.size()) ? channel : 0;
    }

    std::string name;
    std::vector<Division> divisions;
    std::vector<Stop> stops;
    double wetDb = 0;
    bool couplers[maxDivisions][maxDivisions]{}; // [keys][sounding division]
    int routes[16];                              // MIDI channel to division

    void noteOn(int division, int note) { if (valid(division, note) && held[division][note] < 65535 && ++held[division][note] == 1) update(note); }
    void noteOff(int division, int note) { if (valid(division, note) && held[division][note] && --held[division][note] == 0) update(note); }
    void allOff() { std::memset(held, 0, sizeof held); updateAll(); }
    bool down(int division, int note) const { return valid(division, note) && held[division][note]; }
    void setStop(int stop, bool drawn) {
        auto &s = stops[std::size_t(stop)];
        if (s.drawn != drawn) { s.drawn = drawn; updateAll(); }
    }
    void setCoupler(int keys, int sounding, bool on) {
        if (keys != sounding && couplers[keys][sounding] != on) { couplers[keys][sounding] = on; updateAll(); }
    }
    void setTremulant(int division, double rate, double depth) { *windControl[division].rate = rate; *windControl[division].depth = depth; }
    // Swell box of a division: 0 closed (-24 dB) to 1 open
    void setExpression(int division, double open) { expression[2 * division].target = expression[2 * division + 1].target = std::pow(10., -1.2 * (1 - std::clamp(open, 0., 1.))); }
    // Applies to the notes played from now on (VibeOrgan resamples its pipes instead, once they are silent).
    void setTuning(double a4, int temperament) {
        for (int k = 0; k < 12; ++k) ratio[k] = a4 / 440 * std::exp2(temperamentCents[temperament][k] / 1200);
    }
    // VibeOrgan's wet / dry ratio in dB
    void setWetDb(double db) {
        const auto fraction = [](double x) { return 2 / 3.14159265358979323846 * std::atan(std::pow(10., x / 20)); };
        db = std::min(db, 24.);
        const double t = std::max(0., (db - 12) / 12);
        *roomControl[0] = db <= -80 ? 0 : std::min(1., fraction(db) + (1 - fraction(24)) * t * t);
    }
    void setLevels(double direct, double early, double late) { *roomControl[1] = trim(direct); *roomControl[2] = trim(early); *roomControl[3] = trim(late); }
    void setVolumeDb(double db) { *roomControl[4] = master * (db <= -80 ? 0 : std::pow(10., db / 20)); }
    void setStereoWidth(double percent) { stereoWidth = percent; }
    int speaking() const { return int(active.size()); }
    double pressure(int division) const { return division < maxDivisions ? windNow[division] : 1; }

    void render(double *left, double *right, int frames) {
        organ::ScopedDenormals denormals;
        bool pending = false;
        int before = 0, slot = 0;
        for (int begin = 0; begin < frames; begin += tile) {
            const int n = std::min(tile, frames - begin);
            pipesAndChurch(n, buses[slot], pending ? &buses[slot ^ 1] : nullptr, left + begin - before, right + begin - before, before);
            pending = true;
            before = n;
            slot ^= 1;
        }
        if (pending) church(buses[slot ^ 1], left + frames - before, right + frames - before, before);
    }

private:
    struct Zone { double width; int layout; double rankOffsets[8]; };
    struct Voicing {
        bool reed = false;
        int low = 0;
        std::vector<std::pair<std::ptrdiff_t, std::vector<double>>> fields;
        std::vector<double> diameter, gap;
        double at(const char *key, int note) const {
            const auto &v = std::strcmp(key, "reedGap") ? diameter : gap;
            return v.size() == 1 ? v[0] : v.at(std::size_t(note - low));
        }
    };
    struct Pipe {
        int stop = 0, division = 0, note = 0, zone = 0, rank = 0, voice = -1;
        bool reed = false, gate = false;
        double gain = 0, freq = 0, bore = 0, aperture = 0, seed = 0;
        std::ptrdiff_t boreOffset = 0;
        std::vector<std::pair<std::ptrdiff_t, double>> settings;
    };
    using Bus = std::array<std::array<double, tile>, 2 * maxZones>;
    struct Fader { double gain = 1, target = 1; };
    struct WindControl { FAUSTFLOAT *rate, *depth, *load; };
    enum { Freq, Gain, Gate, Seed, Pan, Alive };
    static constexpr int maxJobs = 33;

    static double trim(double db) { return std::max(-60., db); }
    bool valid(int d, int n) const { return d >= 0 && d < int(divisions.size()) && n >= 0 && n < 128; }

    Voicing voicing(const nlohmann::json &v) const {
        Voicing out;
        out.reed = v.at("type") == "reed";
        out.low = v.at("low");
        for (const auto &[key, value] : v.items()) {
            if (key == "type" || key == "low") continue;
            std::vector<double> values = value.is_array() ? value.get<std::vector<double>>() : std::vector<double>{value.get<double>()};
            if (key == "boreDiameter") out.diameter = values;
            if (key == "reedGap") out.gap = values;
            out.fields.push_back({pools[out.reed].offset(key), std::move(values)});
        }
        return out;
    }
    double angle(const Pipe &p) const {
        const auto &z = zones[std::size_t(p.zone)];
        const auto &d = divisions[std::size_t(p.division)];
        const double t = double(p.note - d.low) / std::max(1, d.high - d.low), sign = p.note & 1 ? 1 : -1;
        const double place = z.layout == 1 ? 2 * t - 1 : z.layout == 2 ? 1 - 2 * t : z.layout == 3 ? sign * (.15 + .65 * (1 - t)) : sign * (.15 + .65 * t);
        if (z.layout == 0) return 0;
        return std::clamp(place + z.rankOffsets[p.rank], -1., 1.) * 3.14159265358979323846 / 4 * z.width * stereoWidth / 10000;
    }
    void updateAll() { for (int n = 0; n < 128; ++n) update(n); }
    void update(int note) {
        bool sounding[maxDivisions]{};
        for (int k = 0; k < int(divisions.size()); ++k)
            if (held[k][note])
                for (int d = 0; d < int(divisions.size()); ++d) sounding[d] = sounding[d] || couplers[k][d];
        for (int id : byNote[std::size_t(note)]) {
            auto &p = pipes[std::size_t(id)];
            const bool want = stops[std::size_t(p.stop)].drawn && sounding[p.division];
            if (want == p.gate) continue;
            if (want && !start(id)) continue;
            p.gate = want;
            set(p, Gate, want);
            aperture[reservoirOf[p.division]] = std::max(0., aperture[reservoirOf[p.division]] + (want ? p.aperture : -p.aperture));
        }
    }
    void set(const Pipe &p, int control, double value) { pools[p.reed].at(p.voice, offsets[p.reed][control]) = value; }
    // A pipe that still rings takes its voice back; another takes a free voice, or that of the pipe released first.
    bool start(int id) {
        auto &p = pipes[std::size_t(id)];
        if (p.voice >= 0) return true;
        auto &pool = pools[p.reed];
        if (pool.free.empty()) {
            const auto oldest = std::find_if(active.begin(), active.end(), [&](int i) { return pipes[std::size_t(i)].reed == p.reed && !pipes[std::size_t(i)].gate; });
            if (oldest == active.end()) return false;
            pool.free.push_back(pipes[std::size_t(*oldest)].voice);
            pipes[std::size_t(*oldest)].voice = -1;
            active.erase(oldest);
        }
        p.voice = pool.free.back();
        pool.free.pop_back();
        for (const auto &[offset, value] : p.settings) pool.at(p.voice, offset) = value;
        const double r = ratio[p.note % 12];
        pool.at(p.voice, p.boreOffset) = p.bore / r;
        set(p, Freq, p.freq * r); set(p, Gain, p.gain); set(p, Seed, p.seed); set(p, Pan, angle(p));
        pool.voices[std::size_t(p.voice)]->instanceClear();
        p.seed = double(std::int32_t(std::uint32_t(std::int32_t(p.seed)) * 747796405u + 2891336453u)); // another noise next time
        active.push_back(id);
        return true;
    }

    void church(Bus &bus, double *left, double *right, int n) {
        double *in[2 * maxZones], *out[2]{left, right};
        for (std::size_t i = 0; i < 2 * zones.size(); ++i) in[i] = bus[i].data();
        room->compute(n, in, out);
        for (int i = 0; i < n; ++i) { if (!std::isfinite(left[i])) left[i] = 0; if (!std::isfinite(right[i])) right[i] = 0; }
    }

    void pipesAndChurch(int n, Bus &bus, Bus *previous, double *left, double *right, int before) {
        for (int d = 0; d < maxDivisions; ++d) *windControl[d].load = aperture[reservoirOf[d]];
        double *blow[maxDivisions];
        for (int d = 0; d < maxDivisions; ++d) blow[d] = windBuffer[d];
        wind.compute(n, nullptr, blow);
        for (int d = 0; d < maxDivisions; ++d) windNow[d] = windBuffer[d][n - 1];
        // Ranges of pipes for the workers, summed in a fixed order: the result does not depend on their number.
        const int count = int(active.size()), ranges = std::clamp((count + 11) / 12, 1, maxJobs - 1), first = previous ? 1 : 0;
        auto job = [&](int index) noexcept {
            if (index < first) return church(*previous, left, right, before);
            const int k = index - first;
            for (std::size_t z = 0; z < 2 * zones.size(); ++z) std::fill_n(partial[std::size_t(k)][z].data(), n, 0.);
            double mid[tile], side[tile], *out[2]{mid, side};
            for (int i = count * k / ranges; i < count * (k + 1) / ranges; ++i) {
                const auto &p = pipes[std::size_t(active[std::size_t(i)])];
                double *in[1]{windBuffer[p.division]};
                pools[p.reed].voices[std::size_t(p.voice)]->compute(n, in, out);
                auto *to = &partial[std::size_t(k)][std::size_t(2 * p.zone)];
                for (int s = 0; s < n; ++s) { to[0][std::size_t(s)] += mid[s]; to[1][std::size_t(s)] += side[s]; }
            }
        };
        workers.run(first + ranges, job);
        for (std::size_t z = 0; z < 2 * zones.size(); ++z) {
            auto &fader = expression[z / 2];
            double g = fader.gain;
            for (int s = 0; s < n; ++s) {
                double sum = 0;
                for (int k = 0; k < ranges; ++k) sum += partial[std::size_t(k)][z][std::size_t(s)];
                g += smooth * (fader.target - g);
                bus[z][std::size_t(s)] = sum * g;
            }
            if (z & 1) fader.gain = g;
        }
        // Silent pipes give their voice back.
        active.erase(std::remove_if(active.begin(), active.end(), [&](int id) {
            auto &p = pipes[std::size_t(id)];
            if (p.gate || pools[p.reed].at(p.voice, offsets[p.reed][Alive]) != 0) return false;
            pools[p.reed].free.push_back(p.voice);
            p.voice = -1;
            return true;
        }), active.end());
    }

    VoicePool pools[2];
    std::ptrdiff_t offsets[2][6];
    std::vector<Pipe> pipes;
    std::vector<Zone> zones;
    std::array<std::vector<int>, 128> byNote;
    std::vector<int> active;
    int held[maxDivisions][128]{};
    double master = 1, stereoWidth = 0, ratio[12]{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    double aperture[maxDivisions]{}, windBuffer[maxDivisions][tile]{}, windNow[maxDivisions]{1, 1, 1, 1, 1};
    int reservoirs = 0, reservoirOf[maxDivisions]{};
    Fader expression[maxZones];
    const double smooth = 1 - std::exp(-1 / (.025 * sampleRate));
    wind_dsp wind;
    WindControl windControl[maxDivisions];
    std::unique_ptr<dsp> room;
    std::array<FAUSTFLOAT *, 5> roomControl{};
    Bus buses[2]{};
    std::array<Bus, maxJobs - 1> partial{};
    organ::RenderWorkers workers;
};
} // namespace faustorgan
