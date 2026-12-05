// Host time of Photograph and Lines, split into the conversion and the path,
// on the four bundled samples at the ESP32 limits (REQ-CHAT-20261205-017 step 6).
#include <chrono>
#include <cstdio>
#include "application/pipeline.h"
#include "image/image.h"
#include "image/settings.h"
#include "application/app.h"
#include <string>
#include <algorithm>
using namespace sot;
int main() {
    for (const auto& s : sampleArtworks()) {
        GrayImage big, src;
        big.create(240, 172);
        s.render(big);
        fitWithin(big, ResourceLimits::embedded().maxNormalizedDim, src);
        for (const char* name : {"Photograph", "Lines"}) {
            const ConversionSettings* p = findBuiltinProfile(name);
            double conv = 1e9, path = 1e9;
            for (int rep = 0; rep < 20; rep++) {
                PipelineInput in;
                in.source = &src;
                in.settings = *p;
                in.limits = ResourceLimits::embedded();
                PipelineOutput out;
                struct T { std::chrono::steady_clock::time_point t0, t1; } t;
                in.trace = [](const char* stage, void* c) {
                    T* t = static_cast<T*>(c);
                    if (std::string(stage) == "strokes" || std::string(stage) == "lines") t->t1 = std::chrono::steady_clock::now();
                };
                in.traceCtx = &t;
                t.t0 = std::chrono::steady_clock::now();
                t.t1 = t.t0;
                runConversionPipeline(in, out);
                auto t2 = std::chrono::steady_clock::now();
                conv = std::min(conv, std::chrono::duration<double, std::milli>(t.t1 - t.t0).count());
                path = std::min(path, std::chrono::duration<double, std::milli>(t2 - t.t1).count());
            }
            printf("%s\t%s\t%.3f\t%.3f\n", s.name, name, conv, path);
        }
    }
}
