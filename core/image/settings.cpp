#include "image/settings.h"

#include <cstring>

#include "common/util.h"

namespace sot {

namespace {
const char* kAlgKeys[] = {"threshold", "floyd", "bayer", "halftone", "stipple", "contour", "grayscale", "vector", "line_drawing"};
const char* kAlgLabels[] = {"Threshold", "Floyd-Steinberg", "Bayer dither", "Halftone", "Stippling", "Contour", "Grayscale", "SVG lines",
                            "Line drawing"};
constexpr int kLastAlgorithm = static_cast<int>(Algorithm::Count) - 1;
static_assert(sizeof(kAlgKeys) / sizeof(kAlgKeys[0]) == static_cast<size_t>(Algorithm::Count), "algorithm keys");
static_assert(sizeof(kAlgLabels) / sizeof(kAlgLabels[0]) == static_cast<size_t>(Algorithm::Count), "algorithm labels");
const char* kStyleKeys[] = {"raster", "connected", "outline", "crosshatch", "sketch", "outline_shade"};
const char* kStyleLabels[] = {"Raster", "Connected path", "Outline", "Crosshatch", "Sketch", "Outline + shading"};

#define P(id, key, label, mn, mx, def, group, choices, unit) \
    {Param::id, key, label, mn, mx, def, group, choices, unit}

const ParamInfo kParams[] = {
    P(Algorithm, "algorithm", "Algorithm", 0, 8, 1, "core",
      "Threshold|Floyd-Steinberg|Bayer dither|Halftone|Stippling|Contour|Grayscale|SVG lines|Line drawing", ""),
    P(Style, "style", "Drawing style", 0, 5, 0, "core",
      "Raster|Connected path|Outline|Crosshatch|Sketch|Outline + shading", ""),
    P(Connect, "connect", "Connections", 0, 1, 0, "plan", "Shortest|Artistic", ""),
    P(Quality, "quality", "Quality", 0, 2, 1, "plan", "Maximum quality|Balanced|Fastest drawing", ""),

    P(Brightness, "brightness", "Brightness", -100, 100, 0, "adjust", nullptr, ""),
    P(Contrast, "contrast", "Contrast", -100, 100, 0, "adjust", nullptr, ""),
    P(Gamma, "gamma", "Gamma", 20, 500, 100, "adjust", nullptr, "x0.01"),
    P(Threshold, "threshold", "Threshold", 0, 255, 128, "adjust", nullptr, ""),
    P(Invert, "invert", "Invert", 0, 1, 0, "adjust", "Off|On", ""),

    P(CropX, "crop_x", "Crop left", 0, 90, 0, "frame", nullptr, "%"),
    P(CropY, "crop_y", "Crop top", 0, 90, 0, "frame", nullptr, "%"),
    P(CropW, "crop_w", "Crop width", 10, 100, 100, "frame", nullptr, "%"),
    P(CropH, "crop_h", "Crop height", 10, 100, 100, "frame", nullptr, "%"),
    P(Rotation, "rotation", "Rotation", 0, 3, 0, "frame", "0|90|180|270", "deg"),
    P(Scale, "scale", "Scale", 25, 200, 100, "frame", nullptr, "%"),
    P(Detail, "detail", "Detail level", 1, 10, 5, "frame", nullptr, ""),

    P(DitherStrength, "dither_strength", "Diffusion", 0, 100, 100, "alg:floyd", nullptr, "%"),
    P(BayerSize, "bayer_size", "Matrix size", 0, 2, 1, "alg:bayer", "2x2|4x4|8x8", ""),
    P(BayerSpread, "bayer_spread", "Pattern strength", 10, 100, 100, "alg:bayer", nullptr, "%"),
    P(HalftoneSpacing, "halftone_spacing", "Dot spacing", 3, 24, 6, "alg:halftone", nullptr, "px"),
    P(HalftoneDot, "halftone_dot", "Dot size", 20, 150, 100, "alg:halftone", nullptr, "%"),
    P(HalftonePattern, "halftone_pattern", "Pattern", 0, 2, 1, "alg:halftone", "Square grid|Diagonal grid|Lines", ""),
    P(StippleDensity, "stipple_density", "Point density", 1, 100, 40, "alg:stipple", nullptr, "%"),
    P(StippleSpacing, "stipple_spacing", "Min spacing", 1, 12, 2, "alg:stipple", nullptr, "px"),
    P(StippleDistribution, "stipple_distribution", "Distribution", 0, 1, 0, "alg:stipple", "Tonal|Even", ""),
    P(Seed, "seed", "Random seed", 1, 9999, 1, "alg:stipple;style:sketch,connected", nullptr, ""),
    P(EdgeThreshold, "edge_threshold", "Edge threshold", 5, 250, 24, "alg:contour;style:sketch,outline_shade", nullptr, ""),
    P(EdgeBlur, "edge_blur", "Noise reduction", 0, 4, 1, "alg:contour;style:sketch,outline_shade", nullptr, ""),
    P(ContourSimplify, "contour_simplify", "Contour simplify", 0, 50, 8, "style:outline,sketch,outline_shade", nullptr, "x0.1px"),
    P(ContourMinLength, "contour_min_length", "Min contour length", 2, 60, 6, "style:outline,sketch,outline_shade", nullptr, "px"),

    P(RasterDirection, "raster_direction", "Raster direction", 0, 1, 0, "style:raster", "Horizontal|Vertical", ""),
    P(RasterSpacing, "raster_spacing", "Line spacing", 1, 12, 3, "style:raster", nullptr, "px"),
    P(RasterAmplitude, "raster_amplitude", "Mark height", 10, 100, 80, "style:raster", nullptr, "%"),
    P(HatchLayers, "hatch_layers", "Hatch layers", 1, 4, 2, "style:crosshatch,outline_shade", nullptr, ""),
    P(HatchAngle, "hatch_angle", "Hatch angle", 0, 179, 45, "style:crosshatch,outline_shade", nullptr, "deg"),
    P(HatchSpacing, "hatch_spacing", "Hatch spacing", 2, 24, 5, "style:crosshatch,outline_shade", nullptr, "px"),
    P(HatchAdaptive, "hatch_adaptive", "Adaptive hatching", 0, 1, 1, "style:crosshatch,outline_shade", "Off|On", ""),
    P(HatchTone, "hatch_tone", "Tonal balance", 10, 90, 50, "style:crosshatch,outline_shade", nullptr, "%"),
    P(SketchPasses, "sketch_passes", "Stroke passes", 1, 4, 2, "style:sketch", nullptr, ""),
    P(SketchIrregularity, "sketch_irregularity", "Irregularity", 0, 100, 40, "style:sketch", nullptr, "%"),
    P(OutlineDensity, "outline_density", "Outline density", 0, 100, 70, "style:outline_shade,sketch", nullptr, "%"),
    P(ShadingDensity, "shading_density", "Shading density", 0, 100, 40, "style:outline_shade,sketch", nullptr, "%"),

    P(Simplify, "simplify", "Path simplification", 0, 50, 5, "plan", nullptr, "x0.1"),
};
#undef P

static_assert(sizeof(kParams) / sizeof(kParams[0]) == static_cast<size_t>(Param::Count), "param table size");

bool listContains(const char* list, const char* end, const char* key) {
    // list..end is a comma separated list of names
    size_t klen = strlen(key);
    const char* p = list;
    while (p < end) {
        const char* q = p;
        while (q < end && *q != ',') q++;
        if (static_cast<size_t>(q - p) == klen && strncmp(p, key, klen) == 0) return true;
        p = q + 1;
    }
    return false;
}

ConversionSettings preset(const char* name, std::initializer_list<std::pair<Param, int>> values) {
    ConversionSettings s;
    s.name = name;
    s.builtin = true;
    for (const auto& kv : values) s.set(kv.first, kv.second);
    return s;
}
}  // namespace

const ParamInfo* paramTable() { return kParams; }

const ParamInfo* findParam(const std::string& key) {
    for (const auto& p : kParams)
        if (key == p.key) return &p;
    return nullptr;
}

const char* algorithmKey(Algorithm a) { return kAlgKeys[clampT(static_cast<int>(a), 0, kLastAlgorithm)]; }
const char* styleKey(Style s) { return kStyleKeys[clampT(static_cast<int>(s), 0, 5)]; }
const char* algorithmLabel(Algorithm a) { return kAlgLabels[clampT(static_cast<int>(a), 0, kLastAlgorithm)]; }
const char* styleLabel(Style s) { return kStyleLabels[clampT(static_cast<int>(s), 0, 5)]; }

bool isCompatible(Algorithm a, Style s) {
    switch (s) {
        case Style::Raster:       // marks along scan lines, or tone as amplitude
            return a == Algorithm::Threshold || a == Algorithm::FloydSteinberg || a == Algorithm::Bayer ||
                   a == Algorithm::Halftone || a == Algorithm::Grayscale;
        case Style::Connected:    // one path through the marks
            return a == Algorithm::Stipple || a == Algorithm::Halftone || a == Algorithm::FloydSteinberg ||
                   a == Algorithm::Bayer || a == Algorithm::Threshold;
        case Style::Outline:      // boundaries of a binary image, detected edges, an SVG's lines or the line drawing
            return a == Algorithm::Contour || a == Algorithm::Threshold || a == Algorithm::Vector || a == Algorithm::LineDrawing;
        case Style::Crosshatch:   // needs tone
            return a == Algorithm::Grayscale;
        case Style::Sketch:
            return a == Algorithm::Contour || a == Algorithm::Grayscale;
        case Style::OutlineShade:
            return a == Algorithm::Contour || a == Algorithm::Grayscale;
        default:
            return false;
    }
}

Style compatibleStyle(Algorithm a, Style preferred) {
    if (isCompatible(a, preferred)) return preferred;
    for (int s = 0; s < static_cast<int>(Style::Count); s++)
        if (isCompatible(a, static_cast<Style>(s))) return static_cast<Style>(s);
    return Style::Raster;
}

bool paramApplies(const ParamInfo& p, Algorithm a, Style s) {
    const char* g = p.group;
    // An SVG is drawn as its lines, whole: no framing, adjustment, algorithm
    // or style parameter changes it.
    if (a == Algorithm::Vector) return strcmp(g, "core") == 0 || strcmp(g, "plan") == 0;
    // The line drawing is made from the framed, adjusted picture with fixed
    // values; its resolution follows the free memory (ADR-000215).
    if (a == Algorithm::LineDrawing)
        return strcmp(g, "core") == 0 || strcmp(g, "plan") == 0 || (strcmp(g, "frame") == 0 && p.id != Param::Detail) ||
               (strcmp(g, "adjust") == 0 && p.id != Param::Threshold);
    if (strncmp(g, "alg:", 4) != 0 && strncmp(g, "style:", 6) != 0) return true;
    // one or two ';'-separated clauses
    const char* c = g;
    while (*c) {
        const char* end = c;
        while (*end && *end != ';') end++;
        if (strncmp(c, "alg:", 4) == 0) {
            if (listContains(c + 4, end, algorithmKey(a))) return true;
        } else if (strncmp(c, "style:", 6) == 0) {
            if (listContains(c + 6, end, styleKey(s))) return true;
        }
        c = *end ? end + 1 : end;
    }
    return false;
}

ConversionSettings::ConversionSettings() {
    for (int i = 0; i < static_cast<int>(Param::Count); i++) v[i] = kParams[i].def;
}

void ConversionSettings::set(Param p, int value) {
    const ParamInfo& info = kParams[static_cast<int>(p)];
    v[static_cast<int>(p)] = clampT(value, info.min, info.max);
}

Json ConversionSettings::toJson() const {
    Json j = Json::object();
    j.set("name", name);
    j.set("builtin", builtin);
    for (const auto& p : kParams) j.set(p.key, v[static_cast<int>(p.id)]);
    return j;
}

void ConversionSettings::appendJson(std::string& out) const {
    out += "{\"name\":";
    jsonAppendString(out, name);
    out += builtin ? ",\"builtin\":true" : ",\"builtin\":false";
    for (const auto& p : kParams) {
        out += ",\"";
        out += p.key;
        out += "\":";
        out += std::to_string(v[static_cast<int>(p.id)]);
    }
    out += '}';
}

Status ConversionSettings::fromJson(const Json& j, ConversionSettings& out) {
    if (!j.isObject()) return makeError(ErrorCode::InvalidArgument, "Conversion settings must be an object");
    ConversionSettings s;
    if (j.has("name")) {
        if (!j.get("name").isString() || !isValidName(j.get("name").asString()))
            return makeError(ErrorCode::InvalidArgument, "Invalid profile name");
        s.name = j.get("name").asString();
    }
    s.builtin = false;   // only the built-in table may claim this
    for (const auto& p : kParams) {
        if (!j.has(p.key)) continue;
        const Json& val = j.get(p.key);
        if (!val.isNumber() && !val.isBool())
            return makeError(ErrorCode::InvalidArgument, std::string("Setting '") + p.key + "' must be a number");
        long long n = val.isBool() ? (val.asBool() ? 1 : 0) : val.asInt();
        if (n < p.min || n > p.max)
            return makeError(ErrorCode::InvalidArgument, std::string("Setting '") + p.key + "' is out of range");
        s.v[static_cast<int>(p.id)] = static_cast<int>(n);
    }
    if (!isCompatible(s.algorithm(), s.style()))
        return makeError(ErrorCode::InvalidArgument, std::string("Style '") + styleKey(s.style()) +
                                                         "' cannot draw algorithm '" + algorithmKey(s.algorithm()) + "'");
    out = s;
    return Status::Ok();
}

bool ConversionSettings::operator==(const ConversionSettings& o) const {
    if (name != o.name) return false;
    for (int i = 0; i < static_cast<int>(Param::Count); i++)
        if (v[i] != o.v[i]) return false;
    return true;
}

const std::vector<ConversionSettings>& builtinProfiles() {
    // Built one preset at a time: a single initializer list would hold all ten
    // on the stack at once (about 2 KB), too much for the device's loop task
    // when this first runs deep inside a screen (REQ-CHAT-20261128-004).
    static const std::vector<ConversionSettings> profiles = [] {
        std::vector<ConversionSettings> v;
        v.reserve(10);
        // The line drawing: the default profile since settings version 2 (ADR-000215).
        v.push_back(preset("Lines", {{Param::Algorithm, int(Algorithm::LineDrawing)}, {Param::Style, int(Style::Outline)},
                         {Param::Detail, kLineDrawingDetail}}));
        v.push_back(preset("Photograph", {{Param::Algorithm, int(Algorithm::FloydSteinberg)}, {Param::Style, int(Style::Raster)},
                              {Param::Contrast, 10}, {Param::Detail, 5}, {Param::RasterSpacing, 3}}));
        v.push_back(preset("Portrait", {{Param::Algorithm, int(Algorithm::Grayscale)}, {Param::Style, int(Style::Crosshatch)},
                            {Param::Contrast, 15}, {Param::Gamma, 110}, {Param::HatchLayers, 3},
                            {Param::HatchSpacing, 4}, {Param::Detail, 6}}));
        v.push_back(preset("Landscape", {{Param::Algorithm, int(Algorithm::Contour)}, {Param::Style, int(Style::Sketch)},
                             {Param::Connect, int(Connect::Artistic)}, {Param::EdgeThreshold, 20},
                             {Param::SketchPasses, 2}, {Param::ShadingDensity, 30}, {Param::Detail, 6}}));
        v.push_back(preset("High Contrast", {{Param::Algorithm, int(Algorithm::Threshold)}, {Param::Style, int(Style::Raster)},
                                 {Param::Contrast, 40}, {Param::RasterSpacing, 2}, {Param::Detail, 5}}));
        v.push_back(preset("Fine Detail", {{Param::Algorithm, int(Algorithm::FloydSteinberg)}, {Param::Style, int(Style::Raster)},
                               {Param::Quality, int(Quality::Maximum)}, {Param::Detail, 9},
                               {Param::RasterSpacing, 2}, {Param::Simplify, 2}}));
        v.push_back(preset("Line Art", {{Param::Algorithm, int(Algorithm::Contour)}, {Param::Style, int(Style::Outline)},
                            {Param::EdgeThreshold, 28}, {Param::EdgeBlur, 1}, {Param::Detail, 7}}));
        v.push_back(preset("Logo", {{Param::Algorithm, int(Algorithm::Threshold)}, {Param::Style, int(Style::Outline)},
                        {Param::Contrast, 30}, {Param::ContourSimplify, 5}, {Param::Detail, 7}}));
        v.push_back(preset("Halftone Portrait", {{Param::Algorithm, int(Algorithm::Halftone)}, {Param::Style, int(Style::Connected)},
                                     {Param::HalftoneSpacing, 5}, {Param::HalftonePattern, 1},
                                     {Param::Contrast, 15}, {Param::Detail, 6}}));
        v.push_back(preset("Crosshatched Sketch", {{Param::Algorithm, int(Algorithm::Grayscale)}, {Param::Style, int(Style::OutlineShade)},
                                       {Param::Connect, int(Connect::Artistic)}, {Param::HatchLayers, 2},
                                       {Param::OutlineDensity, 70}, {Param::ShadingDensity, 50}, {Param::Detail, 6}}));
        return v;
    }();
    return profiles;
}

const ConversionSettings* findBuiltinProfile(const std::string& name) {
    for (const auto& p : builtinProfiles())
        if (p.name == name) return &p;
    return nullptr;
}

int workingWidthForDetail(int detail) { return 40 + clampT(detail, 1, 10) * 24; }

}  // namespace sot
