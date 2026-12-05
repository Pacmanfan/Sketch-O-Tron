// Sketch-O-Tron — Phase 1 baseline harness (REQ-CHAT-20261205-018, WORK-000080).
// NOT part of the product build. Measures the host heap peak of the device
// pipeline INCLUDING malloc'ed buffers (GrayImage pixels, stb_image), which
// the test suite's operator-new tracker (tests/support/alloc_track.h) does
// not see. malloc/free/realloc/calloc of the core library are wrapped at link
// time (-Wl,--wrap=...), and operator new/delete are routed through them.
// The ESP32 heap's own cost per block (size rounded up to 4, plus about 8
// bytes of bookkeeping and the light-poisoning canary) is NOT modelled: raw
// requested bytes are counted, so the figures are the requested working set
// (64-bit host: pointers and container headers are twice the device's size).
//
// Build (from a configured desktop tree):
//   g++ -std=c++17 -O1 -I core -I simulator/include -I third_party heap_baseline.cpp \
//       build/debug/libsot_core.a build/debug/libsot_desktop.a build/debug/libsot_core.a \
//       -Wl,--wrap=malloc,--wrap=free,--wrap=realloc,--wrap=calloc -lpthread -o heap_baseline
// Run: ./heap_baseline <scratch dir> [image files ...]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "application/app.h"
#include "application/pipeline.h"
#include "image/decode.h"
#include "jobs/path_store.h"
#include "platform/posix_fs.h"

extern "C" {
void* __real_malloc(size_t);
void __real_free(void*);
void* __real_realloc(void*, size_t);
void* __real_calloc(size_t, size_t);

static size_t gLive = 0, gPeak = 0, gBlocks = 0, gPeakBlocks = 0, gLargest = 0;
static const size_t kHdr = 16;

static void charge(size_t n) {
    gLive += n;
    gBlocks++;
    if (n > gLargest) gLargest = n;
    if (gLive > gPeak) gPeak = gLive;
    if (gBlocks > gPeakBlocks) gPeakBlocks = gBlocks;
}
void* __wrap_malloc(size_t n) {
    unsigned char* p = static_cast<unsigned char*>(__real_malloc(n + kHdr));
    if (!p) return nullptr;
    memcpy(p, &n, sizeof n);
    charge(n);
    return p + kHdr;
}
void __wrap_free(void* q) {
    if (!q) return;
    unsigned char* p = static_cast<unsigned char*>(q) - kHdr;
    size_t n;
    memcpy(&n, p, sizeof n);
    gLive -= n;
    gBlocks--;
    __real_free(p);
}
void* __wrap_realloc(void* q, size_t n) {
    if (!q) return __wrap_malloc(n);
    if (!n) {
        __wrap_free(q);
        return nullptr;
    }
    void* r = __wrap_malloc(n);
    if (!r) return nullptr;
    unsigned char* p = static_cast<unsigned char*>(q) - kHdr;
    size_t old;
    memcpy(&old, p, sizeof old);
    memcpy(r, q, old < n ? old : n);
    __wrap_free(q);
    return r;
}
void* __wrap_calloc(size_t a, size_t b) {
    void* p = __wrap_malloc(a * b);
    if (p) memset(p, 0, a * b);
    return p;
}
}

void* operator new(size_t n) {
    void* p = __wrap_malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](size_t n) { return operator new(n); }
void operator delete(void* p) noexcept { __wrap_free(p); }
void operator delete[](void* p) noexcept { __wrap_free(p); }
void operator delete(void* p, size_t) noexcept { __wrap_free(p); }
void operator delete[](void* p, size_t) noexcept { __wrap_free(p); }

using namespace sot;

namespace {
// The densest value of every setting (as tests/unit/test_memory.cpp denseSettings).
ConversionSettings denseSettings(int algorithm, int style) {
    ConversionSettings s;
    s.set(Param::Algorithm, algorithm);
    s.set(Param::Style, style);
    s.set(Param::Detail, 10);
    s.set(Param::Simplify, 0);
    s.set(Param::Quality, 0);
    s.set(Param::RasterSpacing, 1);
    s.set(Param::RasterAmplitude, 100);
    s.set(Param::HatchLayers, 4);
    s.set(Param::HatchSpacing, 2);
    s.set(Param::HatchAdaptive, 0);
    s.set(Param::SketchPasses, 4);
    s.set(Param::SketchIrregularity, 100);
    s.set(Param::OutlineDensity, 100);
    s.set(Param::ShadingDensity, 100);
    s.set(Param::ContourSimplify, 0);
    s.set(Param::ContourMinLength, 2);
    s.set(Param::EdgeThreshold, 5);
    s.set(Param::EdgeBlur, 0);
    s.set(Param::HalftoneSpacing, 3);
    s.set(Param::HalftoneDot, 150);
    s.set(Param::StippleDensity, 100);
    s.set(Param::StippleSpacing, 1);
    s.set(Param::BayerSize, 0);
    return s;
}

struct Trace {
    size_t base = 0;
    std::string text;
    static void hook(const char* stage, void* ctx) {
        Trace* t = static_cast<Trace*>(ctx);
        char buf[48];
        snprintf(buf, sizeof buf, " %s:%zu", stage, (gLive - t->base) / 1024);
        t->text += buf;
    }
};

std::vector<uint8_t> readAll(const char* path) {
    std::vector<uint8_t> d;
    FILE* f = fopen(path, "rb");
    if (!f) return d;
    unsigned char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
    fclose(f);
    return d;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: heap_baseline <scratch dir> [images...]\n");
        return 2;
    }
    const std::string dir = argv[1];
    // 1. decodeImage peak (stb_image + output) for each file given, device limits.
    for (int i = 2; i < argc; i++) {
        std::vector<uint8_t> file = readAll(argv[i]);
        ResourceLimits lim = ResourceLimits::embedded();
        GrayImage out;
        ImageInfo info;
        const size_t base = gLive;
        gPeak = gLive;
        gLargest = 0;
        Status st = decodeImage(file.data(), file.size(), lim, out, &info);
        printf("DECODE %-28s %6zu bytes %3dx%-3d %-5s -> %-4s peak %6zu B above the file, largest block %6zu B, result kept %6zu B\n", argv[i], file.size(),
               info.width, info.height, imageFormatName(info.format), st.ok() ? "ok" : "FAIL", gPeak - base, gLargest, gLive - base);
    }
    // 2. Pipeline peak per algorithm x style at the densest settings, device limits.
    printf("PIPE %-14s %-9s %-13s %-6s %7s %8s %8s %6s |%s\n", "artwork", "alg", "style", "result", "points", "peak_B", "largest", "blocks", " live KiB at stage start");
    for (const auto& art : sampleArtworks()) {
        GrayImage big, src;
        big.create(240, 172, 255);
        art.render(big);
        (void)resizeImage(big, 160, 115, src);
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
            for (int st = 0; st < static_cast<int>(Style::Count); st++) {
                if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
                PosixFileSystem fs(dir);
                (void)fs.makeDir("/tmp");
                PathStore path;
                PipelineInput in;
                GrayImage copy = src;   // the stored artwork, as Library::loadImage gives it
                in.source = &copy;
                in.releaseSource = &copy;
                in.settings = denseSettings(a, st);
                in.limits = ResourceLimits::embedded();
                if (getenv("SOT_LOW")) in.limits.maxWorkingWidth = in.limits.lowMemoryWorkingWidth;   // Wi-Fi on: reduced width
                if (getenv("SOT_WORK")) in.limits.workMemoryBytes = static_cast<size_t>(atol(getenv("SOT_WORK")));
                in.scratchFs = &fs;
                in.scratchPrefix = "/tmp/strokes-";
                path.begin(&fs, "/tmp/path.scratch", in.limits.pathMemoryBytes, 2u * 1024u * 1024u);
                in.pathSink = &path;
                Trace trace;
                in.trace = &Trace::hook;
                in.traceCtx = &trace;
                PipelineOutput out;
                const size_t base = gLive - copy.size();   // the source counts as part of the run
                trace.base = base;
                gPeak = gLive;
                gLargest = 0;
                const size_t blocks0 = gBlocks;
                gPeakBlocks = gBlocks;
                Status r = runConversionPipeline(in, out);
                if (r.ok()) r = path.finish();
                printf("PIPE %-14s %-9s %-13s %-6s %7u %8zu %8zu %6zu |%s\n", art.name, algorithmKey(static_cast<Algorithm>(a)),
                       styleKey(static_cast<Style>(st)), r.ok() ? "ok" : "FAIL", static_cast<unsigned>(path.points()), gPeak - base, gLargest,
                       gPeakBlocks - blocks0, trace.text.c_str());
            }
    }
    return 0;
}
