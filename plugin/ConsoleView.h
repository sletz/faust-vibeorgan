// The console: a column of drawstops per division, their keyboards, couplers, tremulants and the knobs of the church.
#pragma once
#include "FaustVibeOrgan.h"
#include "IControls.h"

using namespace iplug;
using namespace igraphics;

namespace console {
const IColor wood{255, 45, 28, 20}, panel{255, 62, 39, 27}, line{255, 104, 72, 48}, brass{255, 212, 172, 98}, ivory{255, 240, 230, 208},
    ink{255, 38, 26, 20}, faded{255, 176, 152, 124}, stopOff{255, 88, 60, 43}, red{255, 158, 44, 36};
constexpr float margin = 14, top = 58, stopsBottom = 378, keysTop = 420, keysBottom = 604;

inline IText label(float size, const IColor &color, EAlign align = EAlign::Center) { return IText(size, color, "Roboto-Regular", align, EVAlign::Middle); }
inline const char *title(const std::string &id) {
    static const std::pair<const char *, const char *> names[] = {{"great", "Great"}, {"positive", "Positive"}, {"swell", "Swell"}, {"echo", "Echo"}, {"pedal", "Pedal"}, {"choir", "Choir"}};
    for (const auto &[k, v] : names) if (id == k) return v;
    return id.c_str();
}
}

class ConsoleControl final : public IControl {
public:
    ConsoleControl(const IRECT &r, FaustVibeOrgan &p) : IControl(r), plug(p) { mDblAsSingleClick = true; }
    bool IsDirty() override { return true; } // keys and pressures move by themselves

    void Draw(IGraphics &g) override {
        using namespace console;
        hits.clear();
        g.FillRect(wood, mRECT);
        const auto *o = plug.organ();
        if (!o) return;
        if (o != drawn) { drawn = o; held = {-1, -1}; }
        const int n = int(o->divisions.size());
        header(g, *o);
        const float width = (mRECT.W() - 2 * margin + 8) / n;
        for (int d = 0; d < n; ++d) stops(g, *o, d, {margin + d * width, top, margin + d * width + width - 8, stopsBottom});
        couplers(g, *o);
        // Manuals from the top down, then the pedals
        std::vector<int> order;
        for (int d = 0; d < n; ++d) if (o->divisions[std::size_t(d)].id != "pedal") order.insert(order.begin(), d);
        for (int d = 0; d < n; ++d) if (o->divisions[std::size_t(d)].id == "pedal") order.push_back(d);
        const float h = (keysBottom - keysTop) / float(n);
        for (int i = 0; i < n; ++i) keyboard(g, *o, order[std::size_t(i)], {margin, keysTop + i * h, mRECT.R - margin, keysTop + (i + 1) * h - 5});
    }

    void OnMouseDown(float x, float y, const IMouseMod &) override {
        if (press(x, y)) return;
        for (const auto &h : hits) if (h.rect.Contains(x, y)) { const auto action = h.action; action(); SetDirty(false); return; }
    }
    void OnMouseDrag(float x, float y, float, float, const IMouseMod &) override { if (held.first >= 0) press(x, y); }
    void OnMouseUp(float, float, const IMouseMod &) override { liftKey(); }

private:
    struct Hit { IRECT rect; std::function<void()> action; };
    struct Key { IRECT rect; int division, note; bool black; };
    FaustVibeOrgan &plug;
    const faustorgan::Organ *drawn = nullptr;
    std::vector<Hit> hits;
    std::vector<Key> keys;
    std::pair<int, int> held{-1, -1};

    void liftKey() {
        if (held.first >= 0) plug.console.keys[held.first][held.second >> 6] &= ~(std::uint64_t(1) << (held.second & 63));
        held = {-1, -1};
    }
    bool press(float x, float y) {
        const Key *found = nullptr;
        for (const auto &k : keys) if (k.rect.Contains(x, y) && (!found || k.black)) found = &k;
        if (!found) { liftKey(); return false; }
        if (held != std::make_pair(found->division, found->note)) {
            liftKey();
            held = {found->division, found->note};
            plug.console.keys[held.first][held.second >> 6] |= std::uint64_t(1) << (held.second & 63);
        }
        return true;
    }
    void button(IGraphics &g, IRECT r, const char *text, bool on, std::function<void()> action, float size = 13) {
        using namespace console;
        g.FillRoundRect(on ? brass : stopOff, r, 4);
        g.DrawText(label(size, on ? ink : ivory), text, r);
        hits.push_back({r, std::move(action)});
    }

    void header(IGraphics &g, const faustorgan::Organ &o) {
        using namespace console;
        keys.clear();
        g.DrawText(label(22, brass, EAlign::Near), "Faust VibeOrgan", {margin, 6, 192, 36});
        g.DrawText(label(11, faded, EAlign::Near), "version " PLUG_VERSION_STR, {margin, 34, 192, 50});
        const IRECT menu{196, 14, 596, 44};
        g.FillRoundRect(panel, menu, 5);
        g.DrawRoundRect(line, menu, 5);
        g.DrawText(label(17, ivory, EAlign::Near), o.name.c_str(), menu.GetPadded(-10, 0, -30, 0));
        g.FillTriangle(brass, menu.R - 24, 25, menu.R - 12, 25, menu.R - 18, 33);
        hits.push_back({menu, [this, menu] { PromptUserInput(menu, 0); }});
        float x = 606;
        const auto registration = [&](const char *name, float w, std::function<bool(const faustorgan::Organ::Stop &)> draw) {
            button(g, {x, 14, x + w, 44}, name, false, [this, &o, draw] {
                for (std::size_t s = 0; s < o.stops.size(); ++s) plug.console.stops[s] = draw(o.stops[s]);
            });
            x += w + 6;
        };
        const auto pitched = [](const std::string &name, const char *feet) { const std::string f = std::string(" ") + feet; return name.size() > f.size() && name.compare(name.size() - f.size(), f.size(), f) == 0; };
        registration("Default", 66, [](const auto &s) { return s.suggested; });
        registration("8' + 4'", 60, [pitched](const auto &s) { return pitched(s.name, "8") || pitched(s.name, "4") || pitched(s.name, "16"); });
        registration("Tutti", 52, [](const auto &) { return true; });
        registration("Cancel", 58, [](const auto &) { return false; });
        button(g, {x, 14, x + 52, 44}, "Demo", plug.console.demo, [this] { plug.console.demo = !plug.console.demo; });
        x += 58;
        button(g, {x, 14, x + 48, 44}, "Panic", false, [this] { plug.console.demo = false; plug.console.panic = true; });
        g.DrawText(label(13, faded, EAlign::Far), (std::to_string(plug.console.speaking.load()) + " pipes").c_str(), {mRECT.R - 70, 14, mRECT.R - margin, 44});
    }

    void stops(IGraphics &g, const faustorgan::Organ &o, int d, IRECT r) {
        using namespace console;
        g.FillRoundRect(panel, r, 6);
        g.DrawRoundRect(line, r, 6);
        g.DrawText(label(17, brass, EAlign::Near), title(o.divisions[std::size_t(d)].id), {r.L + 10, r.T + 4, r.R, r.T + 30});
        // Pressure in the chest, 0.8 to 1.1 of the nominal one
        const IRECT gauge{r.R - 74, r.T + 14, r.R - 10, r.T + 20};
        const float p = std::clamp((plug.console.pressure[d].load() - .8f) / .3f, 0.f, 1.f);
        g.FillRoundRect(wood, gauge, 2);
        g.FillRoundRect(brass, gauge.FracRectHorizontal(std::max(.02f, p)), 2);
        g.DrawText(label(11, faded, EAlign::Far), "wind", {gauge.L - 40, r.T + 8, gauge.L - 5, r.T + 26});
        int row = 0;
        for (std::size_t s = 0; s < o.stops.size(); ++s) {
            if (o.stops[s].division != d) continue;
            const float w = (r.W() - 16) / 2, h = 34;
            const IRECT cell = IRECT(r.L + 8 + (row % 2) * w, r.T + 32 + (row / 2) * h, r.L + 8 + (row % 2) * w + w, r.T + 32 + (row / 2 + 1) * h).GetPadded(-2);
            const bool on = plug.console.stops[s];
            g.FillRoundRect(on ? ivory : stopOff, cell, 5);
            g.FillCircle(on ? red : wood, cell.L + 10, cell.MH(), 4);
            std::string text = o.stops[s].name;
            IText style = label(12.5f, on ? ink : ivory, EAlign::Near);
            const IRECT area{cell.L + 19, cell.T, cell.R - 2, cell.B};
            IRECT measure;
            while (g.MeasureText(style, text.c_str(), measure = area), measure.W() > area.W() && style.mSize > 8) style = style.WithSize(style.mSize - .5f);
            g.DrawText(style, text.c_str(), area);
            hits.push_back({cell, [this, s] { plug.console.stops[s] = !plug.console.stops[s]; }});
            ++row;
        }
        const bool on = plug.GetParam(kTrem0 + d)->Bool();
        button(g, {r.L + 10, r.B - 28, r.R - 10, r.B - 6}, "Tremulant", on, [this, d, on] {
            plug.BeginInformHostOfParamChangeFromUI(kTrem0 + d);
            plug.SendParameterValueFromUI(kTrem0 + d, on ? 0. : 1.);
            plug.EndInformHostOfParamChangeFromUI(kTrem0 + d);
        });
    }

    // [keys][sounding]: "Swell to Great" plays the pipes of the swell from the keys of the great.
    void couplers(IGraphics &g, const faustorgan::Organ &o) {
        using namespace console;
        const int n = int(o.divisions.size());
        std::vector<std::pair<int, int>> pairs;
        for (int k = 0; k < n; ++k)
            for (int s = 0; s < n; ++s)
                if (s != k && o.divisions[std::size_t(s)].id != "pedal" && (o.divisions[std::size_t(k)].id == "pedal" || o.divisions[std::size_t(k)].id == "great")) pairs.push_back({k, s});
        const float w = (mRECT.W() - 2 * margin + 6) / float(std::max<std::size_t>(1, pairs.size()));
        for (std::size_t i = 0; i < pairs.size(); ++i) {
            const auto [k, s] = pairs[i];
            const IRECT r{margin + float(i) * w, stopsBottom + 9, margin + float(i) * w + w - 6, stopsBottom + 33};
            button(g, r, (std::string(title(o.divisions[std::size_t(s)].id)) + " to " + title(o.divisions[std::size_t(k)].id)).c_str(), plug.console.couplers[k][s],
                   [this, k = k, s = s] { plug.console.couplers[k][s] = !plug.console.couplers[k][s]; }, 12.5f);
        }
    }

    void keyboard(IGraphics &g, const faustorgan::Organ &o, int d, IRECT r) {
        using namespace console;
        const auto &division = o.divisions[std::size_t(d)];
        const bool pedal = division.id == "pedal";
        g.DrawText(label(14, brass, EAlign::Near), title(division.id), {r.L + 2, r.T, r.L + 74, r.B});
        r.L += 78;
        const auto black = [](int note) { const int k = note % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; };
        // The keys of the manuals are aligned from the lowest C to the highest key of any division.
        int whites = 0;
        for (int note = 36; note <= 96; ++note) whites += !black(note);
        if (pedal) whites = 22;
        const float w = r.W() / float(whites);
        const auto down = [&](int note) { return plug.console.down[d][note >> 6].load() >> (note & 63) & 1; };
        for (int pass = 0; pass < 2; ++pass) {
            int position = 0;
            for (int note = 36; note <= division.high; ++note) {
                const bool b = black(note);
                if (note >= division.low && b == (pass == 1)) {
                    IRECT k = b ? IRECT(r.L + position * w - .3f * w, r.T, r.L + position * w + .3f * w, r.T + .6f * r.H()) : IRECT(r.L + position * w + .5f, r.T, r.L + (position + 1) * w - .5f, r.B);
                    if (pedal && !b) k = k.GetHPadded(-.12f * w);
                    g.FillRoundRect(down(note) ? brass : b ? (pedal ? IColor(255, 120, 82, 52) : ink) : (pedal ? IColor(255, 196, 160, 116) : ivory), k, 2);
                    keys.push_back({k, d, note, b});
                }
                position += !b;
            }
        }
    }

    void PromptUserInput(const IRECT &r, int) {
        menu.Clear();
        const auto *param = plug.GetParam(kOrgan);
        for (int i = 0; i < kNumInstruments; ++i) menu.AddItem(param->GetDisplayText(i), -1, i == int(param->Value()) ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
        GetUI()->CreatePopupMenu(*this, menu, r);
    }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override {
        if (!selected || selected->GetChosenItemIdx() < 0) return;
        plug.BeginInformHostOfParamChangeFromUI(kOrgan);
        plug.SendParameterValueFromUI(kOrgan, plug.GetParam(kOrgan)->ToNormalized(selected->GetChosenItemIdx()));
        plug.EndInformHostOfParamChangeFromUI(kOrgan);
    }
    IPopupMenu menu;
};

inline void layoutConsole(IGraphics &g, FaustVibeOrgan &plug) {
    using namespace console;
    g.LoadFont("Roboto-Regular", ROBOTO_FN);
    g.AttachCornerResizer(EUIResizerMode::Scale, false);
    g.AttachPanelBackground(wood);
    g.EnableMouseOver(true);
    g.AttachControl(new ConsoleControl({0, 0, PLUG_WIDTH, keysBottom + 4}, plug));
    const IVStyle style = DEFAULT_STYLE.WithColor(kBG, COLOR_TRANSPARENT).WithColor(kFG, stopOff).WithColor(kPR, brass).WithColor(kFR, line).WithColor(kHL, IColor(60, 255, 255, 255))
        .WithColor(kSH, IColor(90, 0, 0, 0)).WithColor(kX1, brass).WithDrawShadows(false).WithLabelText(label(12.5f, faded).WithVAlign(EVAlign::Top)).WithValueText(label(12, ivory).WithVAlign(EVAlign::Bottom));
    const std::pair<int, const char *> knobs[] = {{kVolume, "Volume"}, {kWet, "Church"}, {kDirect, "Direct"}, {kEarly, "Early"}, {kLate, "Late"}, {kWidth, "Width"},
        {kTremRate, "Trem. rate"}, {kTremDepth, "Trem. depth"}, {kPitch, "Pitch"}, {kTemperament, "Temperament"}};
    const float w = (PLUG_WIDTH - 2 * margin - 20) / 10.f;
    for (int i = 0; i < 10; ++i)
        g.AttachControl(new IVKnobControl({margin + i * w, keysBottom + 8, margin + (i + 1) * w - 6, PLUG_HEIGHT - 6.f}, knobs[i].first, knobs[i].second, style));
}
