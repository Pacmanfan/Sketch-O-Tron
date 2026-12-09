// Scratch probe (never part of the sources): what traceOutlines() and
// roughenStrokes() give at several stroke caps, as checksums.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common/util.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "image/convert.h"
#include "image/decode.h"
#include "platform/posix_fs.h"

using namespace sot;

static uint32_t crcStrokes(const std::vector<Stroke>& v) {
    uint32_t c = 0;
    for (const Stroke& s : v) {
        uint32_t n = static_cast<uint32_t>(s.size());
        c = crc32(reinterpret_cast<const uint8_t*>(&n), 4, c);
        for (const Pt& p : s) c = crc32(reinterpret_cast<const uint8_t*>(&p), sizeof(Pt), c);
    }
    return c;
}
// Strokes that start where the one before ended, put end to end.
static std::vector<Stroke> merged(const std::vector<Stroke>& v) {
    std::vector<Stroke> m;
    for (const Stroke& s : v) {
        if (!m.empty() && !s.empty() && m.back().back().x == s.front().x && m.back().back().y == s.front().y)
            m.back().insert(m.back().end(), s.begin() + 1, s.end());
        else
            m.push_back(s);
    }
    return m;
}
struct Seg { float a, b, c, d; bool operator<(const Seg& o) const { return memcmp(this, &o, sizeof(Seg)) < 0; } };
static uint32_t crcSegments(const std::vector<Stroke>& v, size_t* count) {
    std::vector<Seg> segs;
    for (const Stroke& s : v)
        for (size_t i = 1; i < s.size(); i++) {
            Seg g{s[i - 1].x, s[i - 1].y, s[i].x, s[i].y};
            if (g.a > g.c || (g.a == g.c && g.b > g.d)) g = Seg{g.c, g.d, g.a, g.b};
            if (g.a == g.c && g.b == g.d) continue;
            segs.push_back(g);
        }
    std::sort(segs.begin(), segs.end());
    *count = segs.size();
    return crc32(reinterpret_cast<const uint8_t*>(segs.data()), segs.size() * sizeof(Seg));
}
static std::vector<Stroke> fromStore(const StrokeSet& set) {
    std::vector<Stroke> v;
    if (!set.store) return set.strokes;
    StrokeStore::Reader r;
    if (!set.store->open(r).ok()) return v;
    Stroke s;
    while (r.next(s)) v.push_back(s);
    return v;
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    const char* names[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
    const size_t unlimited = static_cast<size_t>(-1);
    const size_t caps[] = {unlimited, 4096, 256, 128, 64, 16, 8};
    struct Mask { std::string name; GrayImage img; bool edges; };
    std::vector<Mask> masks;
    for (const char* n : names) {
        std::string file;
        GrayImage full, tone;
        if (!readHostFile(dir + "/tests/image_regression/images/" + n + ".png", file)) { printf("missing %s\n", n); return 1; }
        if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return 1;
        if (!fitWithin(full, 160, tone).ok()) return 1;
        for (int thr : {12, 28}) {
            GrayImage em;
            if (!detectEdges(tone, thr, 1, em).ok()) return 1;
            masks.push_back({std::string(n) + "/edges" + std::to_string(thr), em, true});
        }
        GrayImage tm;
        tm.create(tone.width(), tone.height(), 255);
        for (int y = 0; y < tone.height(); y++)
            for (int x = 0; x < tone.width(); x++) tm.at(x, y) = tone.at(x, y) < 128 ? 0 : 255;
        masks.push_back({std::string(n) + "/threshold", tm, false});
    }
    for (uint64_t seed : {1, 2, 3}) {   // dense random marks: long tangled chains
        GrayImage rm;
        rm.create(120, 90, 255);
        Rng rng(seed);
        for (int y = 0; y < 90; y++)
            for (int x = 0; x < 120; x++)
                if (rng.uniform() < 0.25 + 0.1 * static_cast<double>(seed)) rm.at(x, y) = 0;
        masks.push_back({"random" + std::to_string(seed), rm, true});
    }
    for (const Mask& m : masks)
        for (int simplify : {0, 5, 8, 20, 50})
            for (int minLength : {2, 6, 20, 60})
                for (size_t cap : caps) {
                    StrokeSet set;
                    if (!traceOutlines(m.img, m.edges, simplify, minLength, set, cap).ok()) { printf("trace failed\n"); return 1; }
                    const std::vector<Stroke> mg = merged(set.strokes);
                    size_t pts = 0, longest = 0, segs = 0;
                    for (const Stroke& s : set.strokes) { pts += s.size(); longest = std::max(longest, s.size()); }
                    const uint32_t sc = crcSegments(set.strokes, &segs);
                    printf("T %-24s simplify %2d min %2d cap %20zu strokes %5zu points %6zu longest %5zu raw %08x merged %5zu %08x segs %6zu %08x\n", m.name.c_str(), simplify, minLength, cap,
                           set.strokes.size(), pts, longest, crcStrokes(set.strokes), mg.size(), crcStrokes(mg), segs, sc);
                    if (simplify != 8 || minLength != 6) continue;
                    for (int passes : {1, 2, 3}) {
                        StrokeSet in, rough;
                        in.store = std::make_shared<StrokeStore>();
                        in.store->begin(nullptr, "", unlimited);
                        for (const Stroke& s : set.strokes) in.store->add(s);
                        (void)in.store->finish();
                        rough.store = std::make_shared<StrokeStore>();
                        rough.store->begin(nullptr, "", unlimited);
#ifdef PROBE_ROUGH_CAP
                        if (!roughenStrokes(in, passes, 60, 7u, static_cast<float>(m.img.width()), static_cast<float>(m.img.height()), rough, cap).ok()) return 1;
#else
                        if (!roughenStrokes(in, passes, 60, 7u, static_cast<float>(m.img.width()), static_cast<float>(m.img.height()), rough).ok()) return 1;
#endif
                        (void)rough.store->finish();
                        const std::vector<Stroke> rv = fromStore(rough);
                        size_t rs = 0, rlong = 0;
                        for (const Stroke& s : rv) rlong = std::max(rlong, s.size());
                        const uint32_t rc = crcSegments(rv, &rs);
                        printf("R %-24s passes %d cap %20zu strokes %5zu longest %5zu raw %08x segs %6zu %08x\n", m.name.c_str(), passes, cap, rv.size(), rlong, crcStrokes(rv), rs, rc);
                    }
                }
    return 0;
}
