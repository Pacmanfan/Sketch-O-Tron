// Sketch-O-Tron — "looks": the curated drawing styles of the simple (kiosk)
// touchscreen mode (SOT-UI-012, ADR-000207).
//
// A look is data, not code: an existing algorithm + drawing style with preset
// values, plus up to three friendly controls that each set one existing
// parameter to one of two or three fixed values. The first look, "Lines", is
// every picture's default (ADR-000215): it draws a picture's own SVG lines
// when it has them (Algorithm::Vector, REQ-CHAT-20261205-016), and the
// on-device line drawing of any other picture (Algorithm::LineDrawing); it
// has no controls. Applying a look produces an ordinary ConversionSettings
// value, which the one conversion pipeline processes exactly as it processes
// the full interface's settings. Nothing here converts images or plans paths.
#pragma once
#include <vector>

#include "image/settings.h"

namespace sot {

constexpr int kLookControls = 3;   // at most three controls per look

struct LookChoice {
    const char* label;   // what the button says ("Normal")
    int value;           // the parameter value it sets
};

struct LookControl {
    const char* label = nullptr;   // nullptr: no control in this slot
    Param param = Param::Detail;
    LookChoice choices[3] = {};
    int count = 0;                 // 2 or 3
    int start = 0;                 // the choice a look starts with
};

struct Look {
    const char* key;               // stable identifier ("pattern")
    const char* label;             // shown on the touchscreen ("Pattern")
    ConversionSettings base;       // algorithm, style and preset values
    LookControl controls[kLookControls];
    // "Lines": a picture with SVG lines (ArtworkMeta::isVector) is drawn
    // from them (Algorithm::Vector) instead of the base's line drawing.
    bool ownSvg = false;
    int controlCount() const;
};

// The looks of the simple mode, in the order a tap cycles through them:
// "lines", "pattern", "crosshatch" (the owner retired the other six,
// REQ-CHAT-20261205-017).
const std::vector<Look>& looks();
// The key of the retired look whose algorithm and style `s` has ("photo",
// "halftone", "one_line", "line_art", "sketch", "outline_shade"), or nullptr
// (also when a current look matches). A picture saved with a retired look
// opens on Lines (ArtworkMeta format version 2).
const char* retiredLook(const ConversionSettings& s);
// True for the key of a retired look (an older gallery may still name one).
bool isRetiredLookKey(const char* key);
// The index of the look with this key, or -1.
int lookIndex(const char* key);

// Settings for a look: its base values, the picture's own framing and image
// adjustments kept from `current` (crop, rotation, scale, brightness, invert),
// then the chosen value of each control (`choice` indexes, one per control;
// out-of-range indexes take the control's start). `hasSvg`: the picture has
// its own SVG lines, which "lines" then draws (Algorithm::Vector). The result
// is a compatible algorithm/style pair named after the look.
ConversionSettings applyLook(const Look& look, const ConversionSettings& current, const int choice[kLookControls], bool hasSvg);
// The start choices of a look.
void lookStartChoices(const Look& look, int choice[kLookControls]);

// Which look `s` is (its algorithm and style; "lines" for the line drawing
// and for SVG lines), or -1, and for each control the choice nearest to the
// value in `s`.
int findLook(const ConversionSettings& s, int choice[kLookControls]);

}  // namespace sot
