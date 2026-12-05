#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <atomic>
#include <new>

#include "alloc_track.h"
#include "test.h"

// ---- heap accounting (alloc_track.h) ------------------------------------------
// operator new/delete are replaced here. With SOT_TEST_WRAP_MALLOC (GNU-style
// linkers, CMakeLists.txt) the test binaries are also linked with
// --wrap=malloc,free,realloc,calloc: every call to them from the project's
// code and the static libraries (GrayImage pixels, stb_image's decode
// buffers) arrives in the __wrap_ functions below and is charged and capped
// like operator new. Allocations inside the C and C++ runtime libraries
// themselves are not wrapped; they are not the project's.
#if SOT_TEST_WRAP_MALLOC
extern "C" void* __real_malloc(size_t n);
extern "C" void* __real_realloc(void* p, size_t n);
extern "C" void __real_free(void* p);
#define SOT_RAW_MALLOC __real_malloc
#define SOT_RAW_REALLOC __real_realloc
#define SOT_RAW_FREE __real_free
#else
#define SOT_RAW_MALLOC std::malloc
#define SOT_RAW_REALLOC std::realloc
#define SOT_RAW_FREE std::free
#endif

namespace {
std::atomic<size_t> g_live{0}, g_peak{0}, g_cap{0}, g_refused{0}, g_largest{0};
const size_t kHeader = 16;   // keeps max_align_t alignment; holds the charged size
inline size_t charged(size_t n) { return ((n + 7) & ~static_cast<size_t>(7)) + 8; }

void notePeak(size_t live) {
    size_t peak = g_peak.load(std::memory_order_relaxed);
    while (live > peak && !g_peak.compare_exchange_weak(peak, live, std::memory_order_relaxed)) {}
}
void noteBlock(size_t n) {
    size_t largest = g_largest.load(std::memory_order_relaxed);
    while (n > largest && !g_largest.compare_exchange_weak(largest, n, std::memory_order_relaxed)) {}
}
// True when `extra` more bytes would pass the cap (the allocation is refused).
bool overCap(size_t extra) {
    const size_t cap = g_cap.load(std::memory_order_relaxed);
    if (cap && g_live.load(std::memory_order_relaxed) + extra > cap) {
        g_refused.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

void* trackedAlloc(size_t n, bool nothrow) {
    const size_t c = charged(n);
    if (overCap(c)) {
        if (nothrow) return nullptr;
        throw std::bad_alloc();
    }
    void* raw = SOT_RAW_MALLOC(n + kHeader);
    if (!raw) {
        if (nothrow) return nullptr;
        throw std::bad_alloc();
    }
    *static_cast<size_t*>(raw) = c;
    notePeak(g_live.fetch_add(c, std::memory_order_relaxed) + c);
    noteBlock(n);
    return static_cast<char*>(raw) + kHeader;
}
void trackedFree(void* p) noexcept {
    if (!p) return;
    void* raw = static_cast<char*>(p) - kHeader;
    g_live.fetch_sub(*static_cast<size_t*>(raw), std::memory_order_relaxed);
    SOT_RAW_FREE(raw);
}
// realloc as the device's heap does it: the new size is charged, the old one
// given back; on refusal the old block stays valid and NULL is returned.
void* trackedRealloc(void* p, size_t n) noexcept {
    if (!p) return trackedAlloc(n, true);
    if (n == 0) {
        trackedFree(p);
        return nullptr;
    }
    void* raw = static_cast<char*>(p) - kHeader;
    const size_t old = *static_cast<size_t*>(raw), c = charged(n);
    if (c > old && overCap(c - old)) return nullptr;
    void* moved = SOT_RAW_REALLOC(raw, n + kHeader);
    if (!moved) return nullptr;
    *static_cast<size_t*>(moved) = c;
    noteBlock(n);
    if (c >= old)
        notePeak(g_live.fetch_add(c - old, std::memory_order_relaxed) + (c - old));
    else
        g_live.fetch_sub(old - c, std::memory_order_relaxed);
    return static_cast<char*>(moved) + kHeader;
}
}  // namespace

#if SOT_TEST_WRAP_MALLOC
extern "C" void* __wrap_malloc(size_t n) { return trackedAlloc(n, true); }
extern "C" void __wrap_free(void* p) { trackedFree(p); }
extern "C" void* __wrap_realloc(void* p, size_t n) { return trackedRealloc(p, n); }
extern "C" void* __wrap_calloc(size_t count, size_t size) {
    if (size && count > static_cast<size_t>(-1) / size) return nullptr;
    void* p = trackedAlloc(count * size, true);
    if (p) std::memset(p, 0, count * size);
    return p;
}
#endif

void* operator new(size_t n) { return trackedAlloc(n, false); }
void* operator new[](size_t n) { return trackedAlloc(n, false); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return trackedAlloc(n, true); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return trackedAlloc(n, true); }
void operator delete(void* p) noexcept { trackedFree(p); }
void operator delete[](void* p) noexcept { trackedFree(p); }
void operator delete(void* p, size_t) noexcept { trackedFree(p); }
void operator delete[](void* p, size_t) noexcept { trackedFree(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { trackedFree(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { trackedFree(p); }

namespace sot_test {
size_t heapLive() { return g_live.load(); }
size_t heapPeak() { return g_peak.load(); }
void heapResetPeak() {
    g_peak.store(g_live.load());
    g_largest.store(0);
}
size_t heapLargestBlock() { return g_largest.load(); }
void heapSetCap(size_t bytes) { g_cap.store(bytes); g_refused.store(0); }
size_t heapFailures() { return g_refused.load(); }
bool heapCountsMalloc() { return SOT_TEST_WRAP_MALLOC != 0; }
}  // namespace sot_test

namespace sot_test {

namespace {
Case* g_head = nullptr;
bool g_failed = false;
std::string g_messages;

std::string xmlEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}
}  // namespace

Registrar::Registrar(const char* name, const char* file, void (*fn)()) {
    Case* c = new Case{name, file, fn, nullptr};
    // Append, so cases run in definition order within a file.
    if (!g_head) {
        g_head = c;
    } else {
        Case* t = g_head;
        while (t->next) t = t->next;
        t->next = c;
    }
}

void fail(const char* file, int line, const std::string& message) {
    g_failed = true;
    const char* base = strrchr(file, '/');
    std::string m = std::string(base ? base + 1 : file) + ":" + std::to_string(line) + ": " + message;
    fprintf(stderr, "    %s\n", m.c_str());
    g_messages += m + "\n";
}

bool currentFailed() { return g_failed; }

}  // namespace sot_test

int main(int argc, char** argv) {
    using namespace sot_test;
    std::vector<std::string> filters;
    bool list = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--list")) list = true;
        else filters.push_back(argv[i]);
    }
    struct Result {
        std::string name, messages;
        double seconds;
        bool failed;
    };
    std::vector<Result> results;
    int failed = 0;
    for (Case* c = g_head; c; c = c->next) {
        bool selected = filters.empty();
        for (const auto& f : filters)
            if (strstr(c->name, f.c_str())) selected = true;
        if (!selected) continue;
        if (list) {
            printf("%s\n", c->name);
            continue;
        }
        g_failed = false;
        g_messages.clear();
        auto t0 = std::chrono::steady_clock::now();
        c->fn();
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("%s %s (%.3fs)\n", g_failed ? "FAIL" : "PASS", c->name, secs);
        fflush(stdout);
        if (g_failed) failed++;
        results.push_back({c->name, g_messages, secs, g_failed});
    }
    if (list) return 0;
    printf("\n%zu test(s), %d failed\n", results.size(), failed);

    if (const char* junit = getenv("PROJECT_TEST_JUNIT")) {
        if (FILE* f = fopen(junit, "w")) {
            const char* exe = strrchr(argv[0], '/');
            fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<testsuite name=\"%s\" tests=\"%zu\" failures=\"%d\">\n",
                    exe ? exe + 1 : argv[0], results.size(), failed);
            for (const auto& r : results) {
                fprintf(f, "  <testcase name=\"%s\" time=\"%.3f\"", xmlEscape(r.name).c_str(), r.seconds);
                if (r.failed) fprintf(f, ">\n    <failure message=\"failed\">%s</failure>\n  </testcase>\n", xmlEscape(r.messages).c_str());
                else fprintf(f, "/>\n");
            }
            fprintf(f, "</testsuite>\n");
            fclose(f);
        }
    }
    if (results.empty()) {
        fprintf(stderr, "no test matched\n");
        return 4;
    }
    return failed ? 1 : 0;
}
