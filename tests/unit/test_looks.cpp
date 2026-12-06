// The simple mode's looks (core/image/looks.h, SOT-UI-012): data over the
// existing algorithms, styles, presets and parameters; no conversion code.
#include <cmath>
#include <set>

#include "application/app.h"
#include "application/pipeline.h"
#include "drawing/line_drawing.h"
#include "image/looks.h"
#include "storage/library.h"
#include "test.h"

using namespace sot;

namespace {
int choiceIndex(const LookControl& c, int value) {
    for (int k = 0; k < c.count; k++)
        if (c.choices[k].value == value) return k;
    return -1;
}
}  // namespace

TEST(looks_are_lines_pattern_and_crosshatch_in_order) {
    const auto& all = looks();
    REQUIRE(all.size() == 3);
    // The first, every picture's default (ADR-000215): the picture's own SVG
    // lines when it has them, else the line drawing made on the device; with
    // nothing to choose.
    const Look& lines = all[0];
    CHECK_EQ(std::string(lines.key), std::string("lines"));
    CHECK_EQ(std::string(lines.label), std::string("Lines"));
    CHECK(lines.base.algorithm() == Algorithm::LineDrawing && lines.base.style() == Style::Outline);
    CHECK(lines.ownSvg);
    CHECK_EQ(lines.controlCount(), 0);
    CHECK_EQ(lookIndex("lines"), 0);
    CHECK_EQ(lookIndex("pattern"), 1);
    CHECK_EQ(lookIndex("crosshatch"), 2);
    CHECK_EQ(lookIndex("photo"), -1);   // retired (REQ-CHAT-20261205-017)
    CHECK_EQ(lookIndex("nothing"), -1);
    int start[kLookControls];
    lookStartChoices(lines, start);
    const ConversionSettings raster = applyLook(lines, ConversionSettings(), start, false);
    const ConversionSettings svg = applyLook(lines, ConversionSettings(), start, true);
    CHECK(raster.algorithm() == Algorithm::LineDrawing && raster.style() == Style::Outline);
    CHECK(svg.algorithm() == Algorithm::Vector && svg.style() == Style::Outline);
    int ch[kLookControls];
    CHECK_EQ(findLook(raster, ch), 0);
    CHECK_EQ(findLook(svg, ch), 0);
    const char* labels[2] = {"Pattern", "Crosshatch"};
    const Algorithm algs[2] = {Algorithm::Bayer, Algorithm::Grayscale};
    const Style styles[2] = {Style::Raster, Style::Crosshatch};
    std::set<std::pair<int, int>> pairs;
    std::set<std::string> keys;
    for (size_t i = 0; i < 2; i++) {
        const Look& l = all[i + 1];
        CHECK(!l.ownSvg);
        CHECK_EQ(std::string(l.label), std::string(labels[i]));
        CHECK(l.base.algorithm() == algs[i]);
        CHECK(l.base.style() == styles[i]);
        CHECK(isCompatible(l.base.algorithm(), l.base.style()));
        // the same look for a picture with SVG lines and without
        const ConversionSettings a = applyLook(l, ConversionSettings(), nullptr, false), b = applyLook(l, ConversionSettings(), nullptr, true);
        CHECK(a == b);
        pairs.insert({static_cast<int>(l.base.algorithm()), static_cast<int>(l.base.style())});
        keys.insert(l.key);
        CHECK(retiredLook(a) == nullptr);
    }
    pairs.insert({static_cast<int>(lines.base.algorithm()), static_cast<int>(lines.base.style())});
    pairs.insert({static_cast<int>(Algorithm::Vector), static_cast<int>(Style::Outline)});
    keys.insert(lines.key);
    CHECK_EQ(pairs.size(), all.size() + 1);   // each look is its own algorithm/style pair (Lines: two): findLook is unambiguous
    CHECK_EQ(keys.size(), all.size());
    CHECK(retiredLook(raster) == nullptr && retiredLook(svg) == nullptr);
}

// The six looks the owner retired (REQ-CHAT-20261205-017) are recognised by
// their algorithm and style, so that a picture saved with one opens on Lines;
// none of them is a look any more, and the full mode keeps their presets.
TEST(looks_retired_ones_are_recognised_and_no_longer_offered) {
    const struct { const char* key; const char* preset; } retired[] = {
        {"photo", "Photograph"}, {"halftone", "Halftone Portrait"}, {"line_art", "Line Art"},
        {"sketch", "Landscape"}, {"outline_shade", "Crosshatched Sketch"}};
    for (const auto& r : retired) {
        CHECK(isRetiredLookKey(r.key));
        CHECK_EQ(lookIndex(r.key), -1);
        const ConversionSettings* preset = findBuiltinProfile(r.preset);
        REQUIRE(preset != nullptr);
        int ch[kLookControls];
        CHECK_EQ(findLook(*preset, ch), -1);
        const char* key = retiredLook(*preset);
        REQUIRE(key != nullptr);
        CHECK_EQ(std::string(key), std::string(r.key));
    }
    ConversionSettings oneLine;
    oneLine.set(Param::Algorithm, static_cast<int>(Algorithm::Stipple));
    oneLine.set(Param::Style, static_cast<int>(Style::Connected));
    REQUIRE(retiredLook(oneLine) != nullptr);
    CHECK_EQ(std::string(retiredLook(oneLine)), std::string("one_line"));
    CHECK(isRetiredLookKey("one_line"));
    CHECK(!isRetiredLookKey("pattern") && !isRetiredLookKey("lines") && !isRetiredLookKey("nothing"));
    // Settings of the full mode that were never a look are not retired ones.
    CHECK(retiredLook(*findBuiltinProfile("High Contrast")) == nullptr);
    CHECK(retiredLook(*findBuiltinProfile("Logo")) == nullptr);
}

TEST(looks_controls_use_existing_parameters_within_their_ranges) {
    const ParamInfo* table = paramTable();
    for (const Look& l : looks()) {
        if (l.ownSvg) {   // Lines: an SVG is drawn as it is, the line drawing has fixed values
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
    const struct { const char* look; const char* preset; } basedOn[] = {{"crosshatch", "Portrait"}};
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
        if (l.ownSvg) continue;   // no detail: the line drawing's resolution follows the free memory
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

// The values measured over rounds of simulated drawings against their
// pictures (REQ-CHAT-20261205-003, docs/audits/look-settings-evaluation.md):
// Pattern's marks at full height and its dither's spread at 70 %, Crosshatch's
// first layer level with the knobs and its tonal balance at 60 %, the rest the
// presets'. The joins stay Shortest (routed back over ink: the no-lift rule,
// SOT-DRAW-002) and the path's simplification the default, as in every look.
TEST(looks_pattern_and_crosshatch_start_at_their_measured_values) {
    const Look& pattern = looks()[static_cast<size_t>(lookIndex("pattern"))];
    const Look& crosshatch = looks()[static_cast<size_t>(lookIndex("crosshatch"))];
    CHECK_EQ(pattern.base.get(Param::BayerSpread), 70);
    CHECK_EQ(pattern.base.get(Param::RasterAmplitude), 100);
    CHECK_EQ(pattern.base.get(Param::RasterSpacing), 3);
    CHECK_EQ(pattern.base.get(Param::Contrast), 10);
    CHECK_EQ(crosshatch.base.get(Param::HatchAngle), 0);
    CHECK_EQ(crosshatch.base.get(Param::HatchTone), 60);
    const ConversionSettings* portrait = findBuiltinProfile("Portrait");
    REQUIRE(portrait != nullptr);
    CHECK_EQ(portrait->get(Param::HatchAngle), 45);   // the full mode's preset is not changed
    CHECK_EQ(portrait->get(Param::HatchTone), 50);
    for (Param p : {Param::Contrast, Param::Gamma, Param::HatchLayers, Param::HatchSpacing, Param::HatchAdaptive})
        CHECK_EQ(crosshatch.base.get(p), portrait->get(p));
    const ConversionSettings defaults;
    for (const Look& l : looks()) {
        int start[kLookControls];
        lookStartChoices(l, start);
        const ConversionSettings s = applyLook(l, ConversionSettings(), start, false);
        CHECK(s.connect() == Connect::Shortest);
        CHECK_EQ(s.get(Param::Simplify), defaults.get(Param::Simplify));
    }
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
                    const ConversionSettings s = applyLook(l, current, ch, false);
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
    const int pattern = lookIndex("pattern");
    ConversionSettings saved = applyLook(looks()[static_cast<size_t>(pattern)], ConversionSettings(), nullptr, false);
    saved.set(Param::Detail, 3);
    CHECK_EQ(findLook(saved, ch), pattern);
    CHECK_EQ(choiceIndex(looks()[static_cast<size_t>(pattern)].controls[0], 3), ch[0]);
    saved.set(Param::Detail, 8);
    findLook(saved, ch);
    CHECK_EQ(ch[0], 2);
}

// The line drawing lies exactly where framing centres the picture in the
// area inside the margin: the canvas holds the picture only to a whole pixel
// (about 3 drawing units), which once put every line drawing up to 1.6 units
// to one side. A disc in the middle of a square picture is drawn about the
// middle of the area, at every tier.
TEST(looks_lines_draws_the_picture_exactly_where_framing_centres_it) {
    GrayImage source;
    REQUIRE(source.create(120, 120, 255));
    for (int y = 0; y < 120; y++)
        for (int x = 0; x < 120; x++)
            if ((x - 59.5) * (x - 59.5) + (y - 59.5) * (y - 59.5) <= 30.0 * 30.0) source.at(x, y) = 0;
    const Look& lines = looks()[0];
    int start[kLookControls];
    lookStartChoices(lines, start);
    for (const LineTier& tier : lineTiers()) {
        PipelineInput in;
        in.source = &source;
        in.settings = applyLook(lines, ConversionSettings(), start, false);
        in.limits = ResourceLimits::embedded();
        in.limits.workMemoryBytes = tier.needs;
        in.drawWidth = 559;   // the owner's machine: the area inside the margin is 519 x 348,
        in.drawHeight = 388;  // the canvas 160 x 107 with the picture at x 26 of 53 px to spare
        in.margin = 20;
        PipelineOutput out;
        REQUIRE_OK(runConversionPipeline(in, out));
        REQUIRE(out.lineTier == tier.number);
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
        for (const IPt& p : out.path) {
            if (p.x <= 20 || p.y <= 20 || p.x >= 539 || p.y >= 368) continue;   // the way in along the margin
            x0 = std::min<int>(x0, p.x);
            y0 = std::min<int>(y0, p.y);
            x1 = std::max<int>(x1, p.x);
            y1 = std::max<int>(y1, p.y);
        }
        REQUIRE(x1 > x0);
        // The disc is 60 of the picture's 120 px: about 174 of the 348 units.
        CHECK(std::abs((x1 - x0) - 174) <= 6);
        CHECK(std::abs((y1 - y0) - 174) <= 6);
        const double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
        if (std::fabs(cx - 279.5) > 0.75 || std::fabs(cy - 194.0) > 0.75)
            sot_test::fail(__FILE__, __LINE__, "tier " + std::to_string(tier.number) + ": the disc's middle is at " + std::to_string(cx) + ", " +
                                         std::to_string(cy) + ", not 279.5, 194");
    }
}

// The art lab's search gives the line drawing other values through
// PipelineInput::lineParams (REQ-CHAT-20261205-003); without them the line
// drawing is the device's, LineDrawingParams(), and nothing else changes.
TEST(looks_lines_values_from_the_tools_change_only_their_own_drawing) {
    GrayImage source;
    REQUIRE(source.create(120, 90, 255));
    for (int y = 0; y < 90; y++)
        for (int x = 0; x < 120; x++)
            if ((x - 59.5) * (x - 59.5) + (y - 44.5) * (y - 44.5) <= 30.0 * 30.0) source.at(x, y) = static_cast<uint8_t>(40 + x);
    const Look& lines = looks()[0];
    int start[kLookControls];
    lookStartChoices(lines, start);
    auto run = [&](const LineDrawingParams* values, PipelineOutput& out) {
        PipelineInput in;
        in.source = &source;
        in.settings = applyLook(lines, ConversionSettings(), start, false);
        in.limits = ResourceLimits::embedded();
        in.drawWidth = 559;
        in.drawHeight = 388;
        in.margin = 20;
        in.lineParams = values;
        REQUIRE_OK(runConversionPipeline(in, out));
    };
    PipelineOutput device, same, wider;
    const LineDrawingParams defaults;
    LineDrawingParams spaced;
    spaced.spacing = 6.0;   // hatching twice as wide
    run(nullptr, device);
    run(&defaults, same);
    run(&spaced, wider);
    CHECK(device.path.size() > 2);
    CHECK(device.path == same.path);
    CHECK(device.lineTier == wider.lineTier);
    CHECK(wider.path != device.path);
    CHECK(wider.stats.length < device.stats.length);   // fewer hatch lines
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
                for (bool hasSvg : {false, true}) {
                    if (hasSvg && !l.ownSvg) continue;   // every other look is the same with an SVG
                    PipelineInput in;
                    in.source = &source;
                    in.settings = applyLook(l, ConversionSettings(), ch, hasSvg);
                    in.limits = ResourceLimits::embedded();
                    // Lines draws the picture's SVG when it has one; SVG lines without one is refused.
                    StringReadStream svg("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 160 115'><path d='M10 10 L150 105 M10 105 L150 10'/>"
                                         "<circle cx='80' cy='57' r='40'/></svg>");
                    if (hasSvg) {
                        PipelineOutput none;
                        CHECK_CODE(runConversionPipeline(in, none), ErrorCode::InvalidArgument);
                        in.vectorSource = &svg;
                    }
                    PipelineOutput out;
                    REQUIRE_OK(runConversionPipeline(in, out));
                    CHECK(out.stats.movements > 0);
                    CHECK(out.path.size() >= 2);
                    CHECK(out.converted.tone.width() <= ResourceLimits::embedded().maxWorkingWidth);
                    // the line drawing: at the tier the embedded work memory allows (24 KB: Tier 3), and said so
                    if (l.ownSvg && !hasSvg) {
                        CHECK_EQ(out.lineTier, 3);
                        CHECK_EQ(out.converted.tone.width(), 160);
                        CHECK(out.converted.note.find("tier 3 of 5") != std::string::npos);
                    } else {
                        CHECK_EQ(out.lineTier, 0);
                    }
                }
                if (slot < 0) break;
            }
        }
    }
}

// A picture saved with a look the owner has since retired opens on Lines
// (REQ-CHAT-20261205-017, SOT-CFG-001): artwork metadata of format version 1
// with a retired look's settings is read as Lines, keeping the picture's own
// framing and adjustments; version 2 metadata is taken as it is (the full
// mode can still choose those algorithms), and so is a current look.
TEST(looks_a_picture_saved_with_a_retired_look_opens_on_lines) {
    ArtworkMeta saved;
    saved.id = "art-0001";
    saved.name = "Cat";
    saved.width = 160;
    saved.height = 120;
    saved.originalFormat = "png";
    saved.processed = true;
    saved.settings = *findBuiltinProfile("Halftone Portrait");
    saved.settings.set(Param::Rotation, 1);
    saved.settings.set(Param::Brightness, -15);
    Json j = saved.toJson();
    CHECK_EQ(j.get("version").asInt(0), static_cast<long long>(kArtworkMetaVersion));
    // As this firmware writes it: kept.
    ArtworkMeta v2;
    REQUIRE_OK(ArtworkMeta::fromJson(j, v2));
    CHECK(v2.settings.algorithm() == Algorithm::Halftone);
    // As the firmware before wrote it (no version): Lines.
    Json old = Json::object();
    for (const auto& kv : j.members())
        if (kv.first != "version") old.set(kv.first, kv.second);
    ArtworkMeta v1;
    REQUIRE_OK(ArtworkMeta::fromJson(old, v1));
    int ch[kLookControls];
    CHECK_EQ(findLook(v1.settings, ch), lookIndex("lines"));
    CHECK(v1.settings.algorithm() == Algorithm::LineDrawing);
    CHECK_EQ(v1.settings.get(Param::Rotation), 1);
    CHECK_EQ(v1.settings.get(Param::Brightness), -15);
    CHECK_EQ(v1.toJson().get("version").asInt(0), 2LL);      // and written as version 2 when saved again
    // Every retired look, from a version 1 file; an SVG picture's Lines draws its own lines.
    for (const char* preset : {"Photograph", "Line Art", "Landscape", "Crosshatched Sketch"}) {
        Json o = old;
        o.set("settings", findBuiltinProfile(preset)->toJson());
        o.set("original_format", "svg");
        ArtworkMeta m;
        REQUIRE_OK(ArtworkMeta::fromJson(o, m));
        CHECK_EQ(findLook(m.settings, ch), lookIndex("lines"));
        CHECK(m.settings.algorithm() == Algorithm::Vector);
    }
    // A current look and a full-mode setting that never was a look stay as they were.
    for (const char* preset : {"Portrait", "High Contrast"}) {
        Json o = old;
        o.set("settings", findBuiltinProfile(preset)->toJson());
        ArtworkMeta m;
        REQUIRE_OK(ArtworkMeta::fromJson(o, m));
        CHECK(m.settings.algorithm() == findBuiltinProfile(preset)->algorithm());
        CHECK(m.settings.style() == findBuiltinProfile(preset)->style());
    }
    // A picture without saved settings is not touched.
    Json unprocessed = old;
    unprocessed.set("processed", false);
    ArtworkMeta u;
    REQUIRE_OK(ArtworkMeta::fromJson(unprocessed, u));
    CHECK(u.settings.algorithm() == Algorithm::Halftone);
}
