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
    // Built one look at a time, never all eight on the stack at once: the
    // device's loop task overflowed when this first ran inside a screen.
    static const std::vector<Look> all = [] {
        std::vector<Look> v;
        v.reserve(9);
        // Every picture's default: its own SVG lines when it has them, else
        // the line drawing made on the device. Nothing to choose: the
        // resolution follows the free memory (ADR-000215).
        Look lines{"lines", "Lines",
                   fromValues({{Param::Algorithm, int(Algorithm::LineDrawing)}, {Param::Style, int(Style::Outline)}, {Param::Detail, kLineDrawingDetail}}),
                   {}};
        lines.ownSvg = true;
        v.push_back(lines);
        v.push_back(make("photo", "Photo", fromPreset("Photograph"),
             control("Contrast", Param::Contrast, {kContrast[0], kContrast[1], kContrast[2]}, 1),
             control("Lines", Param::RasterSpacing, {{"Wide", 4}, {"Normal", 3}, {"Fine", 2}}, 1)));
        v.push_back(make("pattern", "Pattern",
             fromValues({{Param::Algorithm, int(Algorithm::Bayer)}, {Param::Style, int(Style::Raster)}, {Param::BayerSize, 1},
                         {Param::RasterSpacing, 3}, {Param::Contrast, 10}}),
             control("Pattern", Param::BayerSize, {{"Coarse", 0}, {"Medium", 1}, {"Fine", 2}}, 1),
             control("Contrast", Param::Contrast, {kContrast[0], kContrast[1], kContrast[2]}, 1)));
        v.push_back(make("halftone", "Halftone", fromPreset("Halftone Portrait"),
             control("Dots", Param::HalftoneSpacing, {{"Large", 8}, {"Medium", 5}, {"Small", 3}}, 1),
             control("Dot size", Param::HalftoneDot, {{"Small", 70}, {"Normal", 100}, {"Large", 130}}, 1)));
        v.push_back(make("one_line", "One line",
             fromValues({{Param::Algorithm, int(Algorithm::Stipple)}, {Param::Style, int(Style::Connected)},
                         {Param::StippleDensity, 40}, {Param::StippleDistribution, 0}}),
             control("Points", Param::StippleDensity, {{"Few", 20}, {"Normal", 40}, {"Many", 70}}, 1),
             control("Spread", Param::StippleDistribution, {{"Tonal", 0}, {"Even", 1}}, 0)));
        v.push_back(make("crosshatch", "Crosshatch", fromPreset("Portrait"),
             control("Layers", Param::HatchLayers, {{"Two", 2}, {"Three", 3}, {"Four", 4}}, 1),
             control("Lines", Param::HatchSpacing, {{"Wide", 6}, {"Normal", 4}, {"Close", 3}}, 1)));
        v.push_back(make("line_art", "Line art", fromPreset("Line Art"),
             control("Edges", Param::EdgeThreshold, {{"Few", 40}, {"Normal", 28}, {"Many", 16}}, 1),
             control("Smooth", Param::EdgeBlur, {{"Off", 0}, {"Normal", 1}, {"Strong", 3}}, 1)));
        v.push_back(make("sketch", "Sketch", fromPreset("Landscape"),
             control("Strokes", Param::SketchPasses, {{"One", 1}, {"Two", 2}, {"Three", 3}}, 1),
             control("Shading", Param::ShadingDensity, {{"None", 0}, {"Light", 30}, {"Dark", 60}}, 1)));
        v.push_back(make("outline_shade", "Outline + shading", fromPreset("Crosshatched Sketch"),
             control("Outline", Param::OutlineDensity, {{"Few", 50}, {"Normal", 70}, {"Many", 90}}, 1),
             control("Shading", Param::ShadingDensity, {{"Light", 30}, {"Normal", 50}, {"Dark", 70}}, 1)));
        return v;
    }();
    return all;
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
