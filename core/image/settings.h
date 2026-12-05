// Sketch-O-Tron — conversion settings and profiles.
//
// A ConversionSettings value fully describes how an artwork becomes a
// drawing: image adjustments, the conversion algorithm, the drawing style and
// the path-planning options. Every tunable is an integer parameter described
// by one table (paramTable()), which drives defaults, validation, JSON
// persistence and the generated controls of the touchscreen and browser UIs.
#pragma once
#include <string>
#include <vector>

#include "common/json.h"
#include "common/status.h"

namespace sot {

// Image-conversion algorithms: what marks are derived from the image.
// Vector: no marks are derived; the artwork's own SVG lines are drawn
// (REQ-CHAT-20261205-016). It needs an artwork that has them, and only the
// "core" and "plan" parameters apply to it.
enum class Algorithm { Threshold = 0, FloydSteinberg, Bayer, Halftone, Stipple, Contour, Grayscale, Vector, Count };
// Drawing styles: how marks become stylus movement.
enum class Style { Raster = 0, Connected, Outline, Crosshatch, Sketch, OutlineShade, Count };
// How separate strokes are joined (the stylus cannot lift, section 8).
enum class Connect { Shortest = 0, Artistic, Count };
enum class Quality { Maximum = 0, Balanced, Fastest, Count };

enum class Param {
    Algorithm = 0, Style, Connect, Quality,
    // image adjustments
    Brightness, Contrast, Gamma, Threshold, Invert,
    // framing
    CropX, CropY, CropW, CropH, Rotation, Scale, Detail,
    // algorithm specific
    DitherStrength, BayerSize, BayerSpread,
    HalftoneSpacing, HalftoneDot, HalftonePattern,
    StippleDensity, StippleSpacing, StippleDistribution, Seed,
    EdgeThreshold, EdgeBlur, ContourSimplify, ContourMinLength,
    // style specific
    RasterDirection, RasterSpacing, RasterAmplitude,
    HatchLayers, HatchAngle, HatchSpacing, HatchAdaptive, HatchTone,
    SketchPasses, SketchIrregularity,
    OutlineDensity, ShadingDensity,
    // planning
    Simplify,
    Count
};

struct ParamInfo {
    Param id;
    const char* key;       // JSON / API name
    const char* label;     // UI label
    int min;
    int max;
    int def;
    // Where the control applies: "core", "adjust", "frame", "plan",
    // "alg:<name>[,<name>]" or "style:<name>[,<name>]".
    const char* group;
    const char* choices;   // '|'-separated labels for enumerations, else nullptr
    const char* unit;      // display hint: "", "%", "x0.01", "px", "deg"
};

const ParamInfo* paramTable();                 // Param::Count entries, indexed by Param
const ParamInfo* findParam(const std::string& key);
const char* algorithmKey(Algorithm a);
const char* styleKey(Style s);
const char* algorithmLabel(Algorithm a);
const char* styleLabel(Style s);

// True when the style can draw the output of the algorithm (section 7.1:
// algorithms and styles are combined, not interchangeable).
bool isCompatible(Algorithm a, Style s);
// A compatible style for the algorithm (the given one when it already fits).
Style compatibleStyle(Algorithm a, Style preferred);
// True when the parameter is used by the given algorithm/style combination.
bool paramApplies(const ParamInfo& p, Algorithm a, Style s);

struct ConversionSettings {
    std::string name = "Custom";
    bool builtin = false;
    int v[static_cast<int>(Param::Count)];

    ConversionSettings();                       // table defaults
    int get(Param p) const { return v[static_cast<int>(p)]; }
    void set(Param p, int value);               // clamped to the table range
    Algorithm algorithm() const { return static_cast<Algorithm>(get(Param::Algorithm)); }
    Style style() const { return static_cast<Style>(get(Param::Style)); }
    Connect connect() const { return static_cast<Connect>(get(Param::Connect)); }
    Quality quality() const { return static_cast<Quality>(get(Param::Quality)); }

    Json toJson() const;
    // The same document appended as text (no intermediate tree).
    void appendJson(std::string& out) const;
    // Unknown keys are ignored, out-of-range values are rejected. Missing
    // keys keep their defaults, so older files stay loadable.
    static Status fromJson(const Json& j, ConversionSettings& out);
    bool operator==(const ConversionSettings& o) const;
};

// The nine built-in presets (section 7.2). Never modified at run time.
const std::vector<ConversionSettings>& builtinProfiles();
const ConversionSettings* findBuiltinProfile(const std::string& name);

// Working-image width in pixels for a detail level (1..10).
int workingWidthForDetail(int detail);

}  // namespace sot
