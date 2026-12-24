#pragma once
#include <cstddef>
// The instruments of banks/, embedded by scripts/embed_banks.py.
struct Instrument { const char *slug, *json; std::size_t size; };
constexpr int kNumInstruments = 10;
extern const Instrument kInstruments[kNumInstruments];
// The piece of the Demo button, sorted by start (s).
struct ScoreNote { double start, duration; bool pedal; int key; };
extern const int kScoreLength;
extern const ScoreNote kScore[];
