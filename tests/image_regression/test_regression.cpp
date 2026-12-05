// Image regression suite (section 23): every built-in profile against the
// nine reference images. Checks reproducibility, compares against stored
// reference results and writes a comparison table.
//
//   SOT_UPDATE_REFERENCES=1 ./sot_image_regression    rewrite the references
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>

#include "application/pipeline.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "fixtures.h"
#include "image/decode.h"
#include "jobs/job.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;

namespace {
const char* kImages[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
const std::string kDir = std::string(SOT_SOURCE_DIR) + "/tests/image_regression";

struct Result {
    Status status;
    uint32_t previewCrc = 0, pathCrc = 0;
    PathStats stats;
    double seconds = 0, ms = 0;
    std::vector<IPt> path;
    std::string line() const {
        char buf[160];
        if (!status.ok()) snprintf(buf, sizeof(buf), "refused:%s", errorCodeName(status.code));
        else snprintf(buf, sizeof(buf), "%08x\t%08x\t%u\t%.0f\t%.0f\t%.1f", previewCrc, pathCrc, static_cast<unsigned>(stats.movements), stats.length, stats.connectorLength, seconds);
        return buf;
    }
};

bool loadImage(const std::string& name, GrayImage& out) {
    std::string file;
    GrayImage full;
    if (!readHostFile(kDir + "/images/" + name + ".png", file)) return false;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return false;
    return fitWithin(full, ResourceLimits::desktop().maxNormalizedDim, out).ok();   // as the library stores it
}

Result runOne(const GrayImage& img, const ConversionSettings& profile, const ResourceLimits& limits) {
    Settings defaults;
    PipelineInput in;
    in.source = &img;
    in.settings = profile;
    in.limits = limits;
    in.kinematics = defaults.motion.kinematics(qualitySpeedFactor(profile.quality()));
    PipelineOutput out;
    Result r;
    auto t0 = std::chrono::steady_clock::now();
    r.status = runConversionPipeline(in, out);
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (!r.status.ok()) return r;
    r.previewCrc = imageChecksum(out.converted.preview());
    for (const IPt& p : out.path) {   // little-endian bytes, whatever the host is
        const uint8_t le[4] = {static_cast<uint8_t>(p.x & 0xFF), static_cast<uint8_t>((p.x >> 8) & 0xFF), static_cast<uint8_t>(p.y & 0xFF), static_cast<uint8_t>((p.y >> 8) & 0xFF)};
        r.pathCrc = crc32(le, 4, r.pathCrc);
    }
    r.stats = out.stats;
    r.seconds = out.estimatedSeconds;
    r.path = std::move(out.path);
    return r;
}

std::map<std::string, std::string> readReference() {
    std::map<std::string, std::string> ref;
    std::string text;
    if (!readHostFile(kDir + "/reference.tsv", text)) return ref;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.empty() || line[0] == '#') continue;
        size_t t1 = line.find('\t'), t2 = line.find('\t', t1 + 1);
        if (t1 == std::string::npos || t2 == std::string::npos) continue;
        ref[line.substr(0, t2)] = line.substr(t2 + 1);
    }
    return ref;
}
}  // namespace

TEST(regression_all_test_images_are_present_and_decode) {
    for (const char* name : kImages) {
        GrayImage img;
        if (!loadImage(name, img)) sot_test::fail(__FILE__, __LINE__, std::string("cannot load test image ") + name);
        else CHECK(img.width() == 320 || img.height() == 320 || img.width() <= 320);
    }
}

TEST(regression_identical_settings_give_identical_results) {
    for (const char* name : kImages) {
        GrayImage img;
        REQUIRE(loadImage(name, img));
        for (const auto& profile : builtinProfiles()) {
            Result a = runOne(img, profile, ResourceLimits::desktop()), b = runOne(img, profile, ResourceLimits::desktop());
            if (a.line() != b.line() || a.path != b.path) sot_test::fail(__FILE__, __LINE__, std::string("not reproducible: ") + name + " / " + profile.name);
        }
    }
}

TEST(regression_results_match_the_stored_references) {
    const char* updateEnv = getenv("SOT_UPDATE_REFERENCES");
    const bool update = updateEnv && std::string(updateEnv) == "1";
    std::map<std::string, std::string> ref = readReference();
    std::string fresh = "# Sketch-O-Tron image regression references (desktop limits, default machine and motion settings).\n"
                        "# image\tprofile\tconverted crc\tpath crc\tmovements\tpath length\tjoin length\testimated seconds\n";
    std::string table = "| Image | Profile | Movements | Path length | Joining strokes | Est. time | Processing |\n|---|---|---:|---:|---:|---:|---:|\n";
    int mismatches = 0, refused = 0, total = 0;
    if (update) makeHostDirs(kDir + "/reference");
    for (const char* name : kImages) {
        GrayImage img;
        REQUIRE(loadImage(name, img));
        for (const auto& profile : builtinProfiles()) {
            Result r = runOne(img, profile, ResourceLimits::desktop());
            total++;
            const std::string key = std::string(name) + "\t" + profile.name;
            fresh += key + "\t" + r.line() + "\n";
            char row[256];
            if (r.status.ok()) {
                snprintf(row, sizeof(row), "| %s | %s | %u | %.0f | %.0f | %s | %.1f ms |\n", name, profile.name.c_str(), static_cast<unsigned>(r.stats.movements), r.stats.length,
                         r.stats.connectorLength, formatDuration(r.seconds).c_str(), r.ms);
                // Every result is a valid, in-bounds job.
                DrawingJob job;
                job.header.id = "job-ref";
                job.header.name = "ref";
                job.header.settings = profile;
                job.header.width = 560;
                job.header.height = 400;
                job.path = r.path;
                MachineProfile machine;
                Status v = validateJob(job, &machine);
                if (!v.ok()) sot_test::fail(__FILE__, __LINE__, key + ": invalid job: " + v.message);
                if (update) {
                    GrayImage png;
                    png.create(280, 200, 0xC9);
                    renderPath(r.path, 560, 400, png);
                    std::string file = profile.name;
                    for (char& c : file) c = c == ' ' ? '_' : static_cast<char>(tolower(c));
                    sot::savePng(kDir + "/reference/" + name + "__" + file + ".png", png);
                }
            } else {
                refused++;
                snprintf(row, sizeof(row), "| %s | %s | - | - | - | - | %s |\n", name, profile.name.c_str(), r.status.message.c_str());
            }
            table += row;
            if (!update) {
                auto it = ref.find(key);
                if (it == ref.end()) {
                    sot_test::fail(__FILE__, __LINE__, "no reference for " + key);
                    mismatches++;
                } else if (it->second != r.line()) {
                    sot_test::fail(__FILE__, __LINE__, key + ": got [" + r.line() + "] expected [" + it->second + "]");
                    mismatches++;
                }
            }
        }
    }
    CHECK_EQ(total, 90);   // 9 images x 10 built-in profiles (Lines since ADR-000215)
    // Some combinations legitimately produce nothing (e.g. edge detection on
    // a nearly flat image); they are recorded, not hidden.
    CHECK(refused < total / 4);
    if (update) {
        REQUIRE(writeHostFile(kDir + "/reference.tsv", fresh));
        printf("    references rewritten: %d combinations, %d refused\n", total, refused);
    }
    makeHostDirs(std::string(SOT_SOURCE_DIR) + "/tmp");
    writeHostFile(std::string(SOT_SOURCE_DIR) + "/tmp/image-regression-table.md", table);
    CHECK_EQ(mismatches, 0);
}

TEST(regression_embedded_limits_never_exceed_the_device_budget) {
    const ResourceLimits limits = ResourceLimits::embedded();
    int ok = 0;
    for (const char* name : kImages) {
        GrayImage full, img;
        REQUIRE(loadImage(name, full));
        REQUIRE_OK(fitWithin(full, limits.maxNormalizedDim, img));
        for (const auto& profile : builtinProfiles()) {
            Result r = runOne(img, profile, limits);
            if (r.status.ok()) {
                ok++;
                // The path length is bounded by storage on the device: the job
                // must fit twice (scratch file + job) into its 2 MB filesystem.
                DrawingJob job;
                job.header.id = "job-ref";
                job.header.name = "ref";
                job.header.settings = profile;
                job.header.width = 560;
                job.header.height = 400;
                job.path = r.path;
                CHECK(serializeJob(job).size() <= 900u * 1024u);
            } else if (r.status.code != ErrorCode::TooLarge && r.status.code != ErrorCode::InvalidArgument) {
                sot_test::fail(__FILE__, __LINE__, std::string(name) + " / " + profile.name + ": " + r.status.message);
            }
        }
    }
    CHECK(ok >= 60);   // the device handles the great majority of the set
}
