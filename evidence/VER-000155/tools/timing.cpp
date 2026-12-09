// Scratch (never part of the sources): time of traceOutlines() by stroke cap.
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
#include "common/util.h"
#include "drawing/styles.h"
#include "image/convert.h"
#include "image/decode.h"
#include "platform/posix_fs.h"
using namespace sot;
int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    const char* names[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
    const size_t unlimited = static_cast<size_t>(-1);
    struct Mask { std::string name; GrayImage img; bool edges; };
    std::vector<Mask> masks;
    for (const char* n : names) {
        std::string file; GrayImage full, tone;
        if (!readHostFile(dir + "/tests/image_regression/images/" + n + ".png", file)) return 1;
        if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return 1;
        if (!fitWithin(full, 160, tone).ok()) return 1;
        GrayImage em;
        if (!detectEdges(tone, 28, 1, em).ok()) return 1;
        masks.push_back({std::string(n) + "/edges28", em, true});
        GrayImage tm; tm.create(tone.width(), tone.height(), 255);
        for (int y = 0; y < tone.height(); y++) for (int x = 0; x < tone.width(); x++) tm.at(x, y) = tone.at(x, y) < 128 ? 0 : 255;
        masks.push_back({std::string(n) + "/threshold", tm, false});
    }
    {   // one chain over the whole image: a serpentine, and a long diagonal staircase
        GrayImage e; e.create(160, 120, 255);
        for (int y = 2; y < 118; y += 4) for (int x = 2; x < 158; x++) e.at(x, y) = 0;
        for (int y = 2; y < 114; y += 8) e.at(157, y + 1) = e.at(157, y + 2) = e.at(157, y + 3) = 0;
        for (int y = 6; y < 114; y += 8) e.at(2, y + 1) = e.at(2, y + 2) = e.at(2, y + 3) = 0;
        masks.push_back({"serpentine", e, true});
        GrayImage z; z.create(160, 120, 255);   // zigzag rows: a comb of 2-pixel teeth, joined into one chain
        for (int y = 4; y < 116; y += 6) {
            for (int x = 2; x < 158; x++) z.at(x, y + ((x / 2) & 1)) = 0;
        }
        for (int y = 4; y < 110; y += 12) for (int k = 1; k < 6; k++) z.at(157, y + k) = 0;
        for (int y = 10; y < 110; y += 12) for (int k = 1; k < 6; k++) z.at(2, y + k) = 0;
        masks.push_back({"zigzag", z, true});
    }
    for (int simplify : {8, 2})
        for (const Mask& m : masks) {
            printf("%-24s simplify %d:", m.name.c_str(), simplify);
            for (size_t cap : {unlimited, static_cast<size_t>(256), static_cast<size_t>(64)}) {
                size_t strokes = 0, longest = 0;
                const auto t0 = std::chrono::steady_clock::now();
                for (int rep = 0; rep < 50; rep++) {
                    StrokeSet set;
                    (void)traceOutlines(m.img, m.edges, simplify, 6, set, cap);
                    strokes = set.strokes.size();
                    for (const auto& s : set.strokes) longest = std::max(longest, s.size());
                }
                const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 50;
                printf("  cap %zu: %7.0f us (%zu strokes)", cap == unlimited ? 0 : cap, us, strokes);
            }
            printf("\n");
        }
    return 0;
}
