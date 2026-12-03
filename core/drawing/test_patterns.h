// Sketch-O-Tron — machine test drawings (SOT-MOT-009).
//
// Three patterns that show, by eye and without a ruler, how well the machine
// draws. Each is an ordinary drawing path for a drawing area of the given size:
// it starts at the origin (the area's top-left corner), stays inside the area,
// and ends at the origin. It begins and ends with the same corner mark there,
// so steps lost anywhere in between show as a doubled mark.
//
//   aspect  five circles in a row whose Y/X ratio steps around 1.00:
//           1 - 2s, 1 - s, 1, 1 + s, 1 + 2s from left to right (s = step). The
//           middle one, marked by a short tick below it, is drawn at the
//           current calibration. The roundest one tells the correction: Y steps
//           per unit times its ratio.
//   repeat  an eight-spoke star around the centre, each spoke drawn out and
//           back, several rounds. Repeatable motion leaves single spokes and a
//           sharp centre; backlash or slip leaves doubled spokes.
//   speed   one shape of a row (a square with its inscribed circle), at the
//           position of `slot`. The runner draws each slot at another speed.
//
// The paths are small (a few hundred points), so they are built in memory.
#pragma once
#include <string>
#include <vector>

#include "common/status.h"
#include "drawing/geometry.h"

namespace sot {

enum class TestPattern { Aspect, Repeat, Speed };

struct TestPatternOptions {
    double step = 0.05;   // aspect: ratio step between neighbouring circles, 0.005..0.2
    int rounds = 3;       // repeat: times around the star, 1..10
    int slot = 0;         // speed: the shape drawn, 0..slots-1 from the left
    int slots = 5;        // speed: shapes in the row, 1..8
    int size = 0;         // circle diameter (aspect), star radius (repeat), square side (speed),
                          // drawing units; 0 = chosen from the area
};

constexpr int kAspectCircles = 5;

bool testPatternFromName(const std::string& name, TestPattern& out);
const char* testPatternName(TestPattern p);    // "aspect", "repeat", "speed"
const char* testPatternTitle(TestPattern p);   // "Test aspect ratio", ...

// Y/X ratio of aspect circle i (0..4, left to right).
double aspectRatioOf(int i, double step);

// The pattern's points. InvalidArgument for options out of range, OutOfRange
// when the area is too small for it.
Status makeTestPattern(TestPattern p, const TestPatternOptions& o, int width, int height, std::vector<IPt>& out);

}  // namespace sot
