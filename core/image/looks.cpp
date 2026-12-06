#include "image/looks.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace sot {

namespace {

LookControl control(const char* label, Param p, std::initializer_list<LookChoice> choices, int start) {
    LookControl c;
    c.label = label;
    c.param = p;
    for (const LookChoice& ch : choices)
        if (c.count < 3) c.choices[c.count++] = ch;
    c.start = start;
    return c;
}

// Detail is common to every look. Levels above 5 make no difference on the
// device, which converts at most 160 px wide (ResourceLimits::embedded()), so
// the simple mode never offers them; High is what every preset runs at there.
LookControl detail() { return control("Detail", Param::Detail, {{"Low", 3}, {"Normal", 4}, {"High", 5}}, 2); }

ConversionSettings fromPreset(const char* name) {
    const ConversionSettings* p = findBuiltinProfile(name);
    return p ? *p : ConversionSettings();
}

ConversionSettings fromValues(std::initializer_list<std::pair<Param, int>> values) {
    ConversionSettings s;
    for (const auto& kv : values) s.set(kv.first, kv.second);
    return s;
}

Look make(const char* key, const char* label, ConversionSettings base, LookControl c2, LookControl c3) {
    Look l{key, label, base, {}};
    l.controls[0] = detail();
    l.controls[1] = c2;
    l.controls[2] = c3;
    // A look starts at its preset's values (detail: the device's maximum).
    l.base.set(Param::Detail, l.controls[0].choices[l.controls[0].start].value);
    return l;
}

const LookChoice kContrast[3] = {{"Soft", 0}, {"Normal", 10}, {"Strong", 30}};

}  // namespace

int Look::controlCount() const {
    int n = 0;
    for (const auto& c : controls)
        if (c.label) n++;
    return n;
}

const std::vector<Look>& looks() {
    // Built one look at a time, never all on the stack at once: the
    // device's loop task overflowed when this first ran inside a screen.
    // Three looks since REQ-CHAT-20261205-017: the owner retired Photo,
    // Halftone, One line, Line art, Sketch and Outline + shading (they
    // looked bad on the plotter); their algorithms stay for the full mode.
    static const std::vector<Look> all = [] {
        std::vector<Look> v;
        v.reserve(3);
        // Every picture's default: its own SVG lines when it has them, else
        // the line drawing made on the device. Nothing to choose: the
        // resolution follows the free memory (ADR-000215).
        Look lines{"lines", "Lines",
                   fromValues({{Param::Algorithm, int(Algorithm::LineDrawing)}, {Param::Style, int(Style::Outline)}, {Param::Detail, kLineDrawingDetail}}),
                   {}};
        lines.ownSvg = true;
        v.push_back(lines);
        // Pattern and Crosshatch carry values measured over rounds of
        // simulated drawings against their pictures (REQ-CHAT-20261205-003,
        // docs/audits/look-settings-evaluation.md): each won in every class
        // of picture and in both halves of the set, within 15 % more drawing
        // time. Pattern: the marks at full height and the dither's spread
        // at 70 %; Crosshatch: the first layer level with the knobs (lines
        // the toy draws with one knob, no stair steps) and a tonal balance
        // of 60 %.
        v.push_back(make("pattern", "Pattern",
             fromValues({{Param::Algorithm, int(Algorithm::Bayer)}, {Param::Style, int(Style::Raster)}, {Param::BayerSize, 1},
                         {Param::RasterSpacing, 3}, {Param::Contrast, 10}, {Param::BayerSpread, 70}, {Param::RasterAmplitude, 100}}),
             control("Pattern", Param::BayerSize, {{"Coarse", 0}, {"Medium", 1}, {"Fine", 2}}, 1),
             control("Contrast", Param::Contrast, {kContrast[0], kContrast[1], kContrast[2]}, 1)));
        ConversionSettings crosshatch = fromPreset("Portrait");
        crosshatch.set(Param::HatchAngle, 0);
        crosshatch.set(Param::HatchTone, 60);
        v.push_back(make("crosshatch", "Crosshatch", crosshatch,
             control("Layers", Param::HatchLayers, {{"Two", 2}, {"Three", 3}, {"Four", 4}}, 1),
             control("Lines", Param::HatchSpacing, {{"Wide", 6}, {"Normal", 4}, {"Close", 3}}, 1)));
        return v;
    }();
    return all;
}

// The looks the owner retired (REQ-CHAT-20261205-017), by their key and the
// algorithm and style they drew with: only to recognise a picture saved with
// one (retiredLook()).
namespace {
struct Retired {
    const char* key;
    Algorithm algorithm;
    Style style;
};
const std::vector<Retired>& retired() {
    static const std::vector<Retired> r = [] {
        std::vector<Retired> v;
        auto add = [&](const char* key, const ConversionSettings& s) { v.push_back(Retired{key, s.algorithm(), s.style()}); };
        add("photo", fromPreset("Photograph"));
        add("halftone", fromPreset("Halftone Portrait"));
        add("one_line", fromValues({{Param::Algorithm, int(Algorithm::Stipple)}, {Param::Style, int(Style::Connected)}}));
        add("line_art", fromPreset("Line Art"));
        add("sketch", fromPreset("Landscape"));
        add("outline_shade", fromPreset("Crosshatched Sketch"));
        return v;
    }();
    return r;
}
}  // namespace

const char* retiredLook(const ConversionSettings& s) {
    if (findLook(s, nullptr) >= 0) return nullptr;
    for (const Retired& r : retired())
        if (r.algorithm == s.algorithm() && r.style == s.style()) return r.key;
    return nullptr;
}

bool isRetiredLookKey(const char* key) {
    for (const Retired& r : retired())
        if (strcmp(r.key, key) == 0) return true;
    return false;
}

int lookIndex(const char* key) {
    const auto& all = looks();
    for (size_t i = 0; i < all.size(); i++)
        if (strcmp(all[i].key, key) == 0) return static_cast<int>(i);
    return -1;
}

void lookStartChoices(const Look& look, int choice[kLookControls]) {
    for (int i = 0; i < kLookControls; i++) choice[i] = look.controls[i].start;
}

ConversionSettings applyLook(const Look& look, const ConversionSettings& current, const int choice[kLookControls], bool hasSvg) {
    ConversionSettings s = look.base;
    if (look.ownSvg && hasSvg) s.set(Param::Algorithm, static_cast<int>(Algorithm::Vector));
    // The picture's own framing and adjustments stay as they are.
    for (Param p : {Param::CropX, Param::CropY, Param::CropW, Param::CropH, Param::Rotation, Param::Scale, Param::Brightness, Param::Invert})
        s.set(p, current.get(p));
    for (int i = 0; i < kLookControls; i++) {
        const LookControl& c = look.controls[i];
        if (!c.label || c.count == 0) continue;
        const int k = choice && choice[i] >= 0 && choice[i] < c.count ? choice[i] : c.start;
        s.set(c.param, c.choices[k].value);
    }
    s.name = look.label;
    s.builtin = false;
    return s;
}

int findLook(const ConversionSettings& s, int choice[kLookControls]) {
    const auto& all = looks();
    for (size_t i = 0; i < all.size(); i++) {
        const Look& l = all[i];
        const bool sameAlgorithm = l.base.algorithm() == s.algorithm() || (l.ownSvg && s.algorithm() == Algorithm::Vector);
        if (!sameAlgorithm || l.base.style() != s.style()) continue;
        for (int c = 0; c < kLookControls; c++) {
            const LookControl& ctl = l.controls[c];
            int best = ctl.start;
            if (ctl.label && ctl.count > 0) {
                const int v = s.get(ctl.param);
                for (int k = 0; k < ctl.count; k++)
                    if (std::abs(ctl.choices[k].value - v) < std::abs(ctl.choices[best].value - v)) best = k;
            }
            if (choice) choice[c] = best;
        }
        return static_cast<int>(i);
    }
    if (choice)
        for (int c = 0; c < kLookControls; c++) choice[c] = 0;
    return -1;
}

}  // namespace sot
