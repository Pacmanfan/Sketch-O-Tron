// Sketch-O-Tron — "looks": the curated drawing styles of the simple (kiosk)
// touchscreen mode (SOT-UI-012, ADR-000207).
//
// A look is data, not code: an existing algorithm + drawing style with preset
// values, plus up to three friendly controls that each set one existing
// parameter to one of two or three fixed values. Applying a look produces an
// ordinary ConversionSettings value, which the one conversion pipeline
// processes exactly as it processes the full interface's settings. Nothing
// here converts images or plans paths.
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
    const char* key;               // stable identifier ("photo")
    const char* label;             // shown on the touchscreen ("Photo")
    ConversionSettings base;       // algorithm, style and preset values
    LookControl controls[kLookControls];
    int controlCount() const;
};

// The looks of the simple mode, in the order a tap cycles through them.
const std::vector<Look>& looks();

// Settings for a look: its base values, the picture's own framing and image
// adjustments kept from `current` (crop, rotation, scale, brightness, invert),
// then the chosen value of each control (`choice` indexes, one per control;
// out-of-range indexes take the control's start). The result is a compatible
// algorithm/style pair named after the look.
ConversionSettings applyLook(const Look& look, const ConversionSettings& current, const int choice[kLookControls]);
// The start choices of a look.
void lookStartChoices(const Look& look, int choice[kLookControls]);

// Which look `s` is (its algorithm and style), or -1, and for each control
// the choice nearest to the value in `s`.
int findLook(const ConversionSettings& s, int choice[kLookControls]);

}  // namespace sot
