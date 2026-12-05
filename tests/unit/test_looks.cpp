// The simple mode's looks (core/image/looks.h, SOT-UI-012): data over the
// existing algorithms, styles, presets and parameters; no conversion code.
#include <set>

#include "application/app.h"
#include "application/pipeline.h"
#include "image/looks.h"
#include "test.h"

using namespace sot;

namespace {
int choiceIndex(const LookControl& c, int value) {
    for (int k = 0; k < c.count; k++)
        if (c.choices[k].value == value) return k;
    return -1;
}
}  // namespace

TEST(looks_are_the_eight_owner_approved_looks_in_order_then_lines) {
    const auto& all = looks();
    REQUIRE(all.size() == 9);
    // The ninth draws a picture's own SVG lines (REQ-CHAT-20261205-016):
    // only for pictures that have them, with nothing to choose.
    const Look& lines = all[8];
    CHECK_EQ(std::string(lines.key), std::string("lines"));
    CHECK_EQ(std::string(lines.label), std::string("Lines"));
    CHECK(lines.base.algorithm() == Algorithm::Vector && lines.base.style() == Style::Outline);
    CHECK(lines.vectorOnly);
    CHECK_EQ(lines.controlCount(), 0);
    CHECK(lines.availableFor(true) && !lines.availableFor(false));
    CHECK_EQ(lookIndex("lines"), 8);
    CHECK_EQ(lookIndex("photo"), 0);
    CHECK_EQ(lookIndex("nothing"), -1);
    for (size_t i = 0; i < 8; i++) CHECK(!all[i].vectorOnly && all[i].availableFor(false) && all[i].availableFor(true));
    const char* labels[8] = {"Photo", "Pattern", "Halftone", "One line", "Crosshatch", "Line art", "Sketch", "Outline + shading"};
    const Algorithm algs[8] = {Algorithm::FloydSteinberg, Algorithm::Bayer, Algorithm::Halftone, Algorithm::Stipple,
                               Algorithm::Grayscale, Algorithm::Contour, Algorithm::Contour, Algorithm::Grayscale};
    const Style styles[8] = {Style::Raster, Style::Raster, Style::Connected, Style::Connected,
                             Style::Crosshatch, Style::Outline, Style::Sketch, Style::OutlineShade};
    std::set<std::pair<int, int>> pairs;
    std::set<std::string> keys;
    for (size_t i = 0; i < 8; i++) {
        CHECK_EQ(std::string(all[i].label), std::string(labels[i]));
        CHECK(all[i].base.algorithm() == algs[i]);
        CHECK(all[i].base.style() == styles[i]);
        CHECK(isCompatible(all[i].base.algorithm(), all[i].base.style()));
        pairs.insert({static_cast<int>(all[i].base.algorithm()), static_cast<int>(all[i].base.style())});
        keys.insert(all[i].key);
    }
    pairs.insert({static_cast<int>(lines.base.algorithm()), static_cast<int>(lines.base.style())});
    keys.insert(lines.key);
    CHECK_EQ(pairs.size(), all.size());   // each look is its own algorithm/style pair: findLook is unambiguous
    CHECK_EQ(keys.size(), all.size());
}

TEST(looks_controls_use_existing_parameters_within_their_ranges) {
    const ParamInfo* table = paramTable();
    for (const Look& l : looks()) {
        if (l.vectorOnly) {   // an SVG is drawn as it is: no control would change it
            CHECK_EQ(l.controlCount(), 0);
            continue;
        }
        // Detail first, on every look; then one or two of the look's own.
        CHECK(l.controls[0].label != nullptr && l.controls[0].param == Param::Detail);
        CHECK(l.controlCount() >= 2 && l.controlCount() <= kLookControls);
        for (int slot = 0; slot < kLookControls; slot++) {
            const LookControl& c = l.controls[slot];
            if (!c.label) continue;
            const ParamInfo& p = table[static_cast<int>(c.param)];
            CHECK(c.count == 2 || c.count == 3);
            CHECK(c.start >= 0 && c.start < c.count);
            CHECK(p.id != Param::Algorithm && p.id != Param::Style);
            CHECK(paramApplies(p, l.base.algorithm(), l.base.style()));   // the control changes something for this look
            std::set<int> values;
            for (int k = 0; k < c.count; k++) {
                CHECK(c.choices[k].label != nullptr);
                CHECK(c.choices[k].value >= p.min && c.choices[k].value <= p.max);
                values.insert(c.choices[k].value);
            }
            CHECK_EQ(values.size(), static_cast<size_t>(c.count));
        }
    }
}

TEST(looks_start_at_their_presets_and_detail_stays_within_the_device) {
    const struct { const char* look; const char* preset; } basedOn[] = {
        {"photo", "Photograph"}, {"halftone", "Halftone Portrait"}, {"crosshatch", "Portrait"},
        {"line_art", "Line Art"}, {"sketch", "Landscape"}, {"outline_shade", "Crosshatched Sketch"}};
    for (const auto& b : basedOn) {
        const Look* l = nullptr;
        for (const Look& x : looks())
            if (std::string(x.key) == b.look) l = &x;
        REQUIRE(l != nullptr);
        const ConversionSettings* preset = findBuiltinProfile(b.preset);
        REQUIRE(preset != nullptr);
        for (int slot = 1; slot < kLookControls; slot++) {   // the middle (start) value is the preset's
            const LookControl& c = l->controls[slot];
            if (!c.label) continue;
            CHECK_EQ(c.choices[c.start].value, preset->get(c.param));
        }
        CHECK(l->base.algorithm() == preset->algorithm() && l->base.style() == preset->style());
    }
    // Detail: Low 3, Normal 4, High 5 (start); 5 is the widest the device converts.
    const int deviceMax = ResourceLimits::embedded().maxWorkingWidth;
    for (const Look& l : looks()) {
        if (l.vectorOnly) continue;   // no detail: nothing is converted
        const LookControl& d = l.controls[0];
        REQUIRE(d.count == 3);
        CHECK_EQ(d.choices[0].value, 3);
        CHECK_EQ(d.choices[1].value, 4);
        CHECK_EQ(d.choices[2].value, 5);
        CHECK_EQ(d.start, 2);
        CHECK_EQ(workingWidthForDetail(d.choices[2].value), deviceMax);
        for (int k = 0; k < d.count; k++) CHECK(workingWidthForDetail(d.choices[k].value) <= deviceMax);
    }
    CHECK_EQ(workingWidthForDetail(3), 112);
    CHECK_EQ(workingWidthForDetail(4), 136);
}

TEST(looks_apply_keeps_the_pictures_framing_and_round_trips) {
    ConversionSettings current;
    current.set(Param::CropX, 10);
    current.set(Param::CropY, 5);
    current.set(Param::CropW, 80);
    current.set(Param::CropH, 70);
    current.set(Param::Rotation, 1);
    current.set(Param::Scale, 120);
    current.set(Param::Brightness, -20);
    current.set(Param::Invert, 1);
    for (size_t i = 0; i < looks().size(); i++) {
        const Look& l = looks()[i];
        int choice[kLookControls];
        lookStartChoices(l, choice);
        // every combination of choices
        const int n0 = l.controls[0].label ? l.controls[0].count : 1, n1 = l.controls[1].label ? l.controls[1].count : 1, n2 = l.controls[2].label ? l.controls[2].count : 1;
        for (int a = 0; a < n0; a++)
            for (int b = 0; b < n1; b++)
                for (int c = 0; c < n2; c++) {
                    const int ch[kLookControls] = {a, b, c};
                    const ConversionSettings s = applyLook(l, current, ch);
                    CHECK(isCompatible(s.algorithm(), s.style()));
                    CHECK_EQ(std::string(s.name), std::string(l.label));
                    for (Param p : {Param::CropX, Param::CropY, Param::CropW, Param::CropH, Param::Rotation, Param::Scale, Param::Brightness, Param::Invert})
                        CHECK_EQ(s.get(p), current.get(p));
                    int back[kLookControls];
                    CHECK_EQ(findLook(s, back), static_cast<int>(i));
                    if (l.controls[0].label) CHECK_EQ(back[0], a);
                    if (l.controls[1].label) CHECK_EQ(back[1], b);
                    if (l.controls[2].label) CHECK_EQ(back[2], c);
                }
    }
    // Settings made in full mode with another algorithm/style are no look; nothing is guessed.
    ConversionSettings custom;
    custom.set(Param::Algorithm, static_cast<int>(Algorithm::Threshold));
    custom.set(Param::Style, static_cast<int>(Style::Raster));
    int ch[kLookControls];
    CHECK_EQ(findLook(custom, ch), -1);
    // A deliberately saved detail is kept as the nearest choice (High for the presets' 6..9).
    ConversionSettings saved = applyLook(looks()[0], ConversionSettings(), nullptr);
    saved.set(Param::Detail, 3);
    CHECK_EQ(findLook(saved, ch), 0);
    CHECK_EQ(choiceIndex(looks()[0].controls[0], 3), ch[0]);
    saved.set(Param::Detail, 8);
    findLook(saved, ch);
    CHECK_EQ(ch[0], 2);
}

TEST(looks_every_look_and_extreme_plans_a_path_at_the_device_limits) {
    GrayImage rendered, source;
    REQUIRE(rendered.create(240, 172));                           // as the application renders its samples
    sampleArtworks()[0].render(rendered);
    REQUIRE_OK(resizeImage(rendered, 160, rendered.height() * 160 / rendered.width(), source));
    for (const Look& l : looks()) {
        int start[kLookControls];
        lookStartChoices(l, start);
        for (int slot = -1; slot < kLookControls; slot++) {
            for (int k : {0, 2}) {
                int ch[kLookControls] = {start[0], start[1], start[2]};
                if (slot >= 0) {
                    if (!l.controls[slot].label) continue;
                    ch[slot] = std::min(k, l.controls[slot].count - 1);
                }
                PipelineInput in;
                in.source = &source;
                in.settings = applyLook(l, ConversionSettings(), ch);
                in.limits = ResourceLimits::embedded();
                // The lines look draws the picture's SVG; without one it is refused.
                StringReadStream svg("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 160 115'><path d='M10 10 L150 105 M10 105 L150 10'/>"
                                     "<circle cx='80' cy='57' r='40'/></svg>");
                if (l.vectorOnly) {
                    PipelineOutput none;
                    CHECK_CODE(runConversionPipeline(in, none), ErrorCode::InvalidArgument);
                    in.vectorSource = &svg;
                }
                PipelineOutput out;
                REQUIRE_OK(runConversionPipeline(in, out));
                CHECK(out.stats.movements > 0);
                CHECK(out.path.size() >= 2);
                CHECK(out.converted.tone.width() <= ResourceLimits::embedded().maxWorkingWidth);
                if (slot < 0) break;
            }
        }
    }
}
