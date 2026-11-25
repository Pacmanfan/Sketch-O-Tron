// Sketch-O-Tron — geometry types of the drawing pipeline.
#pragma once
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "common/status.h"

namespace sot {

// A point in working-image pixels (style engine) — fractional.
struct Pt {
    float x = 0;
    float y = 0;
    Pt() = default;
    Pt(float px, float py) : x(px), y(py) {}
};

inline float dist(const Pt& a, const Pt& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// A stroke: a polyline the stylus should follow.
typedef std::vector<Pt> Stroke;

// Strokes produced by a style. An ordered set is already in drawing order
// and direction (raster passes, hatch lines); an unordered set may be
// reordered and reversed by the planner to shorten the connections.
//
// A set can also be *generated*: instead of holding every stroke, it hands
// them out one at a time in drawing order (generator returns false when
// done). The planner consumes each stroke before asking for the next, so a
// long raster drawing never exists in memory as a whole.
class StrokeStore;
struct StrokeSet {
    std::vector<Stroke> strokes;
    // Optional: the strokes are kept here instead of in `strokes` — in one
    // buffer or in a scratch file (drawing/stroke_store.h). The styles of a
    // conversion always use a store; `strokes` serves small hand-made sets.
    std::shared_ptr<StrokeStore> store;
    bool ordered = false;
    std::function<bool(Stroke&)> generator;   // optional; implies ordered
    size_t estimatedPoints = 0;               // optional hint for reserving the path
};

// A point of a planned path in drawing units (job coordinates): integers,
// X to the right, Y down, (0,0) at the logical origin.
struct IPt {
    int16_t x = 0;
    int16_t y = 0;
    IPt() = default;
    IPt(int px, int py) : x(static_cast<int16_t>(px)), y(static_cast<int16_t>(py)) {}
    bool operator==(const IPt& o) const { return x == o.x && y == o.y; }
    bool operator!=(const IPt& o) const { return !(*this == o); }
};

// Receives the points of a planned path one at a time, in drawing order.
// The planner writes into a sink, so a path never has to exist in memory as
// a whole: on the device the sink is a scratch file (jobs/path_store.h).
class IPathSink {
public:
    virtual ~IPathSink() = default;
    // False when the point could not be taken (storage full, I/O error).
    // The producer stops and reports failure().
    virtual bool add(const IPt& p) = 0;
    virtual Status failure() const { return Status::Ok(); }
};

// Sink into a vector (desktop tools and tests).
class VectorPathSink : public IPathSink {
public:
    explicit VectorPathSink(std::vector<IPt>& out) : out_(out) {}
    bool add(const IPt& p) override {
        out_.push_back(p);
        return true;
    }

private:
    std::vector<IPt>& out_;
};

}  // namespace sot
