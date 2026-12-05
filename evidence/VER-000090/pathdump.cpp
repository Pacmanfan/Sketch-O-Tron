// REQ-CHAT-20261205-017 design stage (prototype measurement aid, not product code).
// Draws SVG line drawings through the device's own pipeline exactly as
// `sot-art-lab score-svg` does (embedded limits, 559 x 388 units, margin 20,
// default conversion settings) and writes the planned path, so the paper a
// route crosses can be measured outside the C++ core.
//
//   pathdump <jobs.tsv>     one "<svg> TAB <out.txt>" per line
// out.txt: "points length connector strokes minutes" then one "x y" per line.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <vector>

#include "application/pipeline.h"
#include "configuration/settings.h"
#include "drawing/planner.h"
#include "image/image.h"
#include "image/settings.h"
#include "storage/filesystem.h"

using namespace sot;

static bool readFile(const std::string& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

static void one(const std::string& svgPath, const std::string& outPath) {
    std::string text;
    FILE* o = fopen(outPath.c_str(), "w");
    if (!o) return;
    if (!readFile(svgPath, text)) {
        fprintf(o, "ERROR missing\n");
        fclose(o);
        return;
    }
    GrayImage stored;
    stored.create(16, 16);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) stored.at(x, y) = 255;
    Settings machine;
    const ConversionSettings s;
    StringReadStream svg(text);
    PipelineInput in;
    in.source = &stored;
    in.vectorSource = &svg;
    in.settings = s;
    in.drawWidth = 559;
    in.drawHeight = 388;
    in.margin = 20;
    in.limits = ResourceLimits::embedded();
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    PipelineOutput out;
    Status st = runConversionPipeline(in, out);
    if (!st.ok()) {
        fprintf(o, "ERROR %s\n", st.message.c_str());
        fclose(o);
        return;
    }
    fprintf(o, "%zu %.3f %.3f %u %.3f\n", out.path.size(), out.stats.length, out.stats.connectorLength, out.stats.strokes, out.estimatedSeconds / 60.0);
    for (const IPt& p : out.path) fprintf(o, "%d %d\n", static_cast<int>(p.x), static_cast<int>(p.y));
    fclose(o);
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::string jobsText;
    if (!readFile(argv[1], jobsText)) return 2;
    std::vector<std::pair<std::string, std::string>> jobs;
    std::istringstream is(jobsText);
    std::string line;
    while (std::getline(is, line)) {
        const size_t t = line.find('\t');
        if (t == std::string::npos) continue;
        jobs.emplace_back(line.substr(0, t), line.substr(t + 1));
    }
    std::atomic<size_t> next(0);
    std::vector<std::thread> pool;
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < n; i++)
        pool.emplace_back([&] {
            for (size_t k = next++; k < jobs.size(); k = next++) one(jobs[k].first, jobs[k].second);
        });
    for (auto& t : pool) t.join();
    return 0;
}
