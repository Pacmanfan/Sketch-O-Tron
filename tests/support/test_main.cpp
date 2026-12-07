#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <atomic>
#include <new>

#include "alloc_track.h"
#include <execinfo.h>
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
std::atomic<size_t> g_live{0}, g_peak{0}, g_cap{0}, g_refused{0}, g_largest{0}, g_trace{0};
const size_t kHeader = 16;   // keeps max_align_t alignment; holds the charged size and the model tag
inline size_t charged(size_t n) { return ((n + 7) & ~static_cast<size_t>(7)) + 8; }

// ---- the device heap model (alloc_track.h) ---------------------------------------
// TLSF as ESP-IDF 5 configures it for a pool of up to 256 KB: 16 second-level
// lists (sl_index_count_log2 4), 4-byte alignment, so classes start at 64
// bytes; a block has a 4-byte header and is at least 12 bytes. Its own
// bookkeeping lives in static arrays: it never allocates.
namespace model {
const int kSlLog2 = 4, kSl = 1 << kSlLog2, kFlShift = kSlLog2 + 2, kSmall = 1 << kFlShift, kFl = 26;
const uint32_t kOverhead = 4, kMinBlock = 12;
const int kMaxNodes = 1 << 17, kMaxRegions = 8;
struct Node {
    uint32_t addr, size;                // payload start and size (TLSF block_size)
    int32_t prevPhys, nextPhys;         // neighbours in the region, -1 at its ends
    int32_t prevFree, nextFree;         // free list links (free blocks), or the pool's
    uint32_t tag;                       // heapModelSetTag() when it was allocated, 0 once free
    uint32_t req;                       // the bytes asked for (heapModelListTagged)
    uint8_t isFree, region;
};
struct Region {
    uint32_t flMap;
    uint32_t slMap[kFl];
    int32_t heads[kFl][kSl];
};
Node nodes[kMaxNodes];
Region regions[kMaxRegions];
int regionCount = 0;
int32_t first[kMaxRegions];              // a region's first block: it stays the first (a block merges into the one before it)
int32_t pool = -1;                       // unused node slots
size_t freeBytes = 0, refused = 0;
size_t lowest = SIZE_MAX;   // the least free since heapModelResetLowest()
uint64_t generation = 0;
uint32_t currentTag = 0;
uint64_t history = 0;       // heapModelHistory(): FNV-1a over the model's events
bool on = false;
std::atomic_flag busy = ATOMIC_FLAG_INIT;
struct Lock {
    Lock() { while (busy.test_and_set(std::memory_order_acquire)) {} }
    ~Lock() { busy.clear(std::memory_order_release); }
};

// One event of the model's history: what happened, and with which figures.
void note(char what, uint32_t a, uint32_t b) {
    for (uint32_t v : {static_cast<uint32_t>(what), a, b})
        for (int k = 0; k < 32; k += 8) history = (history ^ ((v >> k) & 0xFFu)) * 1099511628211ull;
}
int fls(uint32_t v) { return 31 - __builtin_clz(v); }
int ffs(uint32_t v) { return __builtin_ctz(v); }
void mapping(uint32_t size, int& fl, int& sl) {
    if (size < static_cast<uint32_t>(kSmall)) {
        fl = 0;
        sl = static_cast<int>(size) / (kSmall / kSl);
    } else {
        fl = fls(size);
        sl = static_cast<int>(size >> (fl - kSlLog2)) ^ kSl;
        fl -= kFlShift - 1;
    }
}
int32_t takeNode() {
    const int32_t i = pool;
    if (i >= 0) pool = nodes[i].nextFree;
    return i;
}
void giveNode(int32_t i) {
    nodes[i].tag = 0;
    nodes[i].nextFree = pool;
    pool = i;
}
void insertFree(int32_t i) {
    Node& b = nodes[i];
    Region& r = regions[b.region];
    int fl, sl;
    mapping(b.size, fl, sl);
    b.isFree = 1;
    b.tag = 0;
    b.prevFree = -1;
    b.nextFree = r.heads[fl][sl];
    if (b.nextFree >= 0) nodes[b.nextFree].prevFree = i;
    r.heads[fl][sl] = i;
    r.flMap |= 1u << fl;
    r.slMap[fl] |= 1u << sl;
    freeBytes += b.size;
}
void removeFree(int32_t i) {
    Node& b = nodes[i];
    Region& r = regions[b.region];
    int fl, sl;
    mapping(b.size, fl, sl);
    if (b.prevFree >= 0) nodes[b.prevFree].nextFree = b.nextFree;
    else r.heads[fl][sl] = b.nextFree;
    if (b.nextFree >= 0) nodes[b.nextFree].prevFree = b.prevFree;
    if (r.heads[fl][sl] < 0) {
        r.slMap[fl] &= ~(1u << sl);
        if (!r.slMap[fl]) r.flMap &= ~(1u << fl);
    }
    b.isFree = 0;
    freeBytes -= b.size;
}
// Splits used block i so that it keeps `size` bytes; the rest becomes free.
void trim(int32_t i, uint32_t size) {
    Node& b = nodes[i];
    if (b.size < size + kOverhead + kMinBlock) return;
    const int32_t k = takeNode();
    if (k < 0) return;
    Node& rest = nodes[k];
    rest.addr = b.addr + size + kOverhead;
    rest.size = b.size - size - kOverhead;
    rest.region = b.region;
    rest.prevPhys = i;
    rest.nextPhys = b.nextPhys;
    if (b.nextPhys >= 0) nodes[b.nextPhys].prevPhys = k;
    b.nextPhys = k;
    b.size = size;
    insertFree(k);
}
// Merges free block i with its free neighbours; returns the merged block.
int32_t merge(int32_t i) {
    int32_t n = nodes[i].nextPhys;
    if (n >= 0 && nodes[n].isFree) {
        removeFree(n);
        nodes[i].size += nodes[n].size + kOverhead;
        nodes[i].nextPhys = nodes[n].nextPhys;
        if (nodes[n].nextPhys >= 0) nodes[nodes[n].nextPhys].prevPhys = i;
        giveNode(n);
    }
    const int32_t p = nodes[i].prevPhys;
    if (p >= 0 && nodes[p].isFree) {
        removeFree(p);
        nodes[p].size += nodes[i].size + kOverhead;
        nodes[p].nextPhys = nodes[i].nextPhys;
        if (nodes[i].nextPhys >= 0) nodes[nodes[i].nextPhys].prevPhys = p;
        giveNode(i);
        i = p;
    }
    return i;
}
uint32_t adjust(size_t n) {
    const uint32_t a = static_cast<uint32_t>((n + 3) & ~static_cast<size_t>(3));
    return a < kMinBlock ? kMinBlock : a;
}
// The size a request takes (mapping_search). ESP-IDF's TLSF keeps the
// rounded size for the block it hands out: on the board a 25,600-byte picture
// takes a block of 26,624 and a 3,072-byte thumbnail one of 3,200
// (tmp/memtest/frag-3d4bf56.log, "heapmap").
uint32_t rounded(uint32_t size) {
    if (size < static_cast<uint32_t>(kSmall)) return size;
    const uint32_t round = 1u << (fls(size) - kSlLog2);
    return (size + round - 1) & ~(round - 1);
}
// A block of at least `size` in region r, or -1 (search_suitable_block).
int32_t find(int r, uint32_t size) {
    const uint32_t want = rounded(size);
    int fl, sl;
    mapping(want, fl, sl);
    if (fl >= kFl) return -1;
    const Region& R = regions[r];
    uint32_t slMap = R.slMap[fl] & (~0u << sl);
    if (!slMap) {
        const uint32_t flMap = fl + 1 < 32 ? R.flMap & (~0u << (fl + 1)) : 0;
        if (!flMap) return -1;
        fl = ffs(flMap);
        slMap = R.slMap[fl];
    }
    return R.heads[fl][ffs(slMap)];
}
// Allocates; returns the node or -1.
int32_t alloc(size_t n) {
    const uint32_t size = adjust(n);
    for (int r = 0; r < regionCount; r++) {
        const int32_t i = find(r, size);
        if (i < 0) continue;
        removeFree(i);
        trim(i, rounded(size));
        nodes[i].tag = currentTag;
        if (freeBytes < lowest) lowest = freeBytes;
        note('a', size, nodes[i].addr);
        return i;
    }
    refused++;
    note('x', size, 0);
    return -1;
}
void release(int32_t i) {
    if (nodes[i].isFree) return;
    note('f', nodes[i].addr, nodes[i].size);
    insertFree(merge(i));   // merge() works on the used block's neighbours
}
// Grows or shrinks block i in place when its free neighbour allows (TLSF's
// realloc does the same before it moves a block). True when it did.
bool resizeInPlace(int32_t i, size_t n) {
    const uint32_t size = adjust(n);
    Node& b = nodes[i];
    note('r', b.addr, size);
    if (size <= b.size) {
        trim(i, size);
        const int32_t k = b.nextPhys;
        if (k >= 0 && nodes[k].isFree) {   // the freed tail joins a free neighbour
            removeFree(k);
            insertFree(merge(k));
        }
        return true;
    }
    const int32_t nx = b.nextPhys;
    if (nx < 0 || !nodes[nx].isFree || b.size + kOverhead + nodes[nx].size < size) return false;
    removeFree(nx);
    b.size += nodes[nx].size + kOverhead;
    b.nextPhys = nodes[nx].nextPhys;
    if (nodes[nx].nextPhys >= 0) nodes[nodes[nx].nextPhys].prevPhys = i;
    giveNode(nx);
    trim(i, size);
    return true;
}
size_t largest() {
    uint32_t best = 0;
    for (int r = 0; r < regionCount; r++) {
        const Region& R = regions[r];
        if (!R.flMap) continue;
        const int fl = fls(R.flMap);
        for (int32_t i = R.heads[fl][fls(R.slMap[fl])]; i >= 0; i = nodes[i].nextFree)
            if (nodes[i].size > best) best = nodes[i].size;
    }
    if (!best) return 0;
    const uint32_t interval = (1u << fls(best)) / kSl;   // tlsf_fit_size: good fit takes one class lower
    return best & ~(interval - 1);
}
// Pins: small used blocks that split free memory into pieces (heapModelSplit);
// a fixed array, as nothing may be allocated under the model's lock.
int32_t pins[256];
int pinCount = 0;
bool isPin(int32_t i) {
    for (int n = 0; n < pinCount; n++)
        if (pins[n] == i) return true;
    return false;
}
int32_t freeLargerThan(uint32_t size) {
    for (int r = 0; r < regionCount; r++)
        for (int fl = 0; fl < kFl; fl++)
            for (int sl = 0; sl < kSl; sl++)
                for (int32_t i = regions[r].heads[fl][sl]; i >= 0; i = nodes[i].nextFree)
                    if (nodes[i].size > size) return i;
    return -1;
}
}  // namespace model

inline uint64_t modelTag(int32_t node) { return (model::generation << 32) | static_cast<uint32_t>(node + 1); }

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

// The model's node of an allocation (header word 1), or -1 when it is not in the model.
int32_t modelNode(void* raw) {
    const uint64_t tag = static_cast<uint64_t*>(raw)[1];
    if (!model::on || !tag || (tag >> 32) != model::generation) return -1;
    return static_cast<int32_t>(static_cast<uint32_t>(tag) - 1);
}
// SOT_MEMLAB_TRACE=<bytes>: every allocation and release of at least that
// many bytes, with its place in the heap model; SOT_MEMLAB_STACK=",<n>,<m>,":
// with the call stack of each allocation of exactly those sizes (glibc's
// backtrace; resolve the frames with addr2line -e <test binary>). How the
// blocks a conversion left behind were found (REQ-CHAT-20261205-017).
void trace(const char* what, size_t n, void* raw) {
    const size_t min = g_trace.load(std::memory_order_relaxed);
    if (!min || n < min) return;
    const int32_t node = modelNode(raw);
    fprintf(stderr, "HEAP %s %zu at %ld\n", what, n, node >= 0 ? static_cast<long>(model::nodes[node].addr) : -1L);
    static const char* stackFor = getenv("SOT_MEMLAB_STACK");
    if (stackFor && what[0] == 'a' && strstr(stackFor, ("," + std::to_string(n) + ",").c_str())) {
        void* frames[24];
        const int k = backtrace(frames, 24);
        backtrace_symbols_fd(frames, k, 2);
    }
}

void* trackedAlloc(size_t n, bool nothrow) {
    const size_t c = charged(n);
    if (overCap(c)) {
        if (nothrow) return nullptr;
        throw std::bad_alloc();
    }
    int32_t node = -1;
    if (model::on) {
        model::Lock lock;
        if (model::on) {
            node = model::alloc(c);
            if (node >= 0) model::nodes[node].req = static_cast<uint32_t>(n);
            if (node < 0) {   // no block large enough: refused as on the device
                g_refused.fetch_add(1, std::memory_order_relaxed);
                if (g_trace.load(std::memory_order_relaxed)) fprintf(stderr, "HEAP refused %zu (largest %zu)\n", n, model::largest());
                if (nothrow) return nullptr;
                throw std::bad_alloc();
            }
        }
    }
    void* raw = SOT_RAW_MALLOC(n + kHeader);
    if (!raw) {
        if (node >= 0) {
            model::Lock lock;
            model::release(node);
        }
        if (nothrow) return nullptr;
        throw std::bad_alloc();
    }
    static_cast<size_t*>(raw)[0] = c;
    static_cast<uint64_t*>(raw)[1] = node >= 0 ? modelTag(node) : 0;
    notePeak(g_live.fetch_add(c, std::memory_order_relaxed) + c);
    noteBlock(n);
    trace("alloc", n, raw);
    return static_cast<char*>(raw) + kHeader;
}
void trackedFree(void* p) noexcept {
    if (!p) return;
    void* raw = static_cast<char*>(p) - kHeader;
    trace("free", static_cast<size_t*>(raw)[0], raw);
    g_live.fetch_sub(*static_cast<size_t*>(raw), std::memory_order_relaxed);
    if (model::on) {
        model::Lock lock;
        const int32_t node = modelNode(raw);
        if (node >= 0) model::release(node);
    }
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
    if (model::on) {   // in place when the neighbour allows, else a new block, as TLSF does
        model::Lock lock;
        const int32_t node = modelNode(raw);
        if (node >= 0 && !model::resizeInPlace(node, c)) {
            const int32_t moved = model::alloc(c);
            if (moved < 0) {
                g_refused.fetch_add(1, std::memory_order_relaxed);
                return nullptr;
            }
            model::release(node);
            static_cast<uint64_t*>(raw)[1] = modelTag(moved);
        }
    }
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

void heapModelBegin(const size_t* regionBytes, int regions) {
    using namespace model;
    Lock lock;
    generation++;
    pool = -1;
    for (int32_t i = kMaxNodes - 1; i >= 0; i--) giveNode(i);
    freeBytes = refused = 0;
    // Nothing of the model before this one: a case that left its model early
    // (a failed REQUIRE) must not hand its tag, its pins or its lowest figure
    // to the next (REQ-CHAT-20261206-012).
    currentTag = 0;
    pinCount = 0;
    lowest = SIZE_MAX;
    history = 14695981039346656037ull;
    regionCount = regions < kMaxRegions ? regions : kMaxRegions;
    uint32_t base = 0x1000;
    for (int r = 0; r < regionCount; r++) {
        Region& R = model::regions[r];
        R.flMap = 0;
        for (int fl = 0; fl < kFl; fl++) {
            R.slMap[fl] = 0;
            for (int sl = 0; sl < kSl; sl++) R.heads[fl][sl] = -1;
        }
        const int32_t i = takeNode();
        Node& b = nodes[i];
        b.addr = base + kOverhead;
        b.size = static_cast<uint32_t>(regionBytes[r]) - 2 * kOverhead;   // tlsf_pool_overhead
        b.prevPhys = b.nextPhys = -1;
        b.region = static_cast<uint8_t>(r);
        first[r] = i;
        insertFree(i);
        base += static_cast<uint32_t>(regionBytes[r]) + 0x10000;   // regions are not adjacent
    }
    on = true;
}
void heapModelEnd() {
    model::Lock lock;
    model::on = false;
}
bool heapModelOn() { return model::on; }
size_t heapModelFree() {
    model::Lock lock;
    return model::freeBytes;
}
// The largest request that succeeds, as the board reports it: ESP-IDF's
// multi_heap_get_info trims the block's fit size by the poisoning overhead
// (the board's "largest 26,612" is a 26,624-byte block), the model by its
// charge per block.
size_t heapModelLargest() {
    model::Lock lock;
    const size_t fit = model::largest();
    return fit > charged(0) ? fit - charged(0) : 0;
}
void heapModelSplit(size_t piece) {
    model::Lock lock;
    const uint32_t pin = 64;
    const uint32_t size = static_cast<uint32_t>(piece) & ~3u;
    while (model::pinCount < 256) {
        const int32_t i = model::freeLargerThan(size + model::kOverhead + pin + model::kOverhead + model::kMinBlock);
        if (i < 0) break;
        model::removeFree(i);
        model::trim(i, size);   // i keeps `size`, the rest is free
        const int32_t k = model::nodes[i].nextPhys;
        model::removeFree(k);
        model::trim(k, pin);    // a pin, then the rest free again
        model::pins[model::pinCount++] = k;
        model::insertFree(model::merge(i));
    }
}
void heapModelCarve(const size_t* pieces, int count) {
    model::Lock lock;
    const uint32_t pin = 64;
    int32_t keep[64];   // the pieces, out of the free lists while carving goes on (nothing is allocated under the lock)
    int kept = 0;
    for (int n = 0; n < count && n < 64 && model::pinCount < 255; n++) {
        const uint32_t size = static_cast<uint32_t>(pieces[n]) & ~3u;
        const int32_t i = model::freeLargerThan(size + model::kOverhead + pin + model::kOverhead);
        if (i < 0) break;
        model::removeFree(i);
        model::trim(i, size);   // i keeps `size`, the rest is free
        const int32_t k = model::nodes[i].nextPhys;
        if (k >= 0 && model::nodes[k].isFree) {
            model::removeFree(k);
            model::trim(k, pin);   // a pin after the piece, then the rest free again
            model::pins[model::pinCount++] = k;
        }
        keep[kept++] = i;
    }
    // Whatever else is free is held whole.
    for (int32_t i = model::freeLargerThan(0); i >= 0 && model::pinCount < 256; i = model::freeLargerThan(0)) {
        model::removeFree(i);
        model::pins[model::pinCount++] = i;
    }
    for (int n = 0; n < kept; n++) model::insertFree(keep[n]);
}
// The board's "heapmap" on the model: per region, free blocks of at least
// `minFree` bytes and the used blocks between them (runs counted; used blocks
// of 1 KB and more listed with the tag they were allocated under).
void heapModelMap(size_t minFree) {
    static char out[32768];   // written under the model's lock, printed after it (nothing may allocate under it)
    size_t len = 0;
    auto put = [&](const char* fmt, auto... v) {
        if (len < sizeof out) len += static_cast<size_t>(snprintf(out + len, sizeof out - len, fmt, v...));
        if (len > sizeof out) len = sizeof out;
    };
    {
        model::Lock lock;
        for (int r = 0; r < model::regionCount; r++) {
            int32_t start = -1;
            for (int fl = 0; fl < model::kFl && start < 0; fl++)
                for (int sl = 0; sl < model::kSl && start < 0; sl++)
                    if (model::regions[r].heads[fl][sl] >= 0) start = model::regions[r].heads[fl][sl];
            if (start < 0) {
                put("MAP region %d: nothing free\n", r);
                continue;
            }
            while (model::nodes[start].prevPhys >= 0) start = model::nodes[start].prevPhys;
            put("MAP region %d from %u\n", r, model::nodes[start].addr);
            size_t runBlocks = 0, runBytes = 0;
            auto flush = [&]() {
                if (runBlocks) put("MAP     ... %zu blocks, %zu bytes\n", runBlocks, runBytes);
                runBlocks = runBytes = 0;
            };
            for (int32_t i = start; i >= 0; i = model::nodes[i].nextPhys) {
                const model::Node& b = model::nodes[i];
                if (b.isFree && b.size >= minFree) {
                    flush();
                    put("MAP   free %6u at %u\n", b.size, b.addr);
                } else if (!b.isFree && b.size >= (minFree < 1024 ? minFree : 1024)) {
                    flush();
                    put("MAP   used %6u at %u tag %u (asked %u)\n", b.size, b.addr, b.tag, b.req);
                } else {
                    runBlocks++;
                    runBytes += b.size + model::kOverhead;
                }
            }
            flush();
        }
    }
    fwrite(out, 1, len, stderr);
}
void heapModelUnsplit() {
    model::Lock lock;
    for (int n = 0; n < model::pinCount; n++) model::release(model::pins[n]);
    model::pinCount = 0;
}
size_t heapModelLowest() {
    model::Lock lock;
    return model::lowest == SIZE_MAX ? model::freeBytes : model::lowest;
}
void heapModelResetLowest() {
    model::Lock lock;
    model::lowest = model::freeBytes;
}
size_t heapModelFailures() {
    model::Lock lock;
    return model::refused;
}
void heapTrace(size_t minBytes) { g_trace.store(minBytes); }
uint32_t heapModelSetTag(uint32_t tag) {
    model::Lock lock;
    const uint32_t before = model::currentTag;
    model::currentTag = tag;
    return before;
}
void heapModelListTagged(uint32_t tag, const char* label) {
    static char out[8192];   // written under the model's lock, printed after it
    size_t len = 0;
    {
        model::Lock lock;
        for (int32_t i = 0; tag && i < model::kMaxNodes && len < sizeof out - 96; i++)
            if (model::nodes[i].tag == tag && !model::nodes[i].isFree)
                len += static_cast<size_t>(snprintf(out + len, sizeof out - len, "LAB kept  %-20s %6u bytes (block %u) at %u\n", label,
                                                    model::nodes[i].req, model::nodes[i].size, model::nodes[i].addr));
    }
    fwrite(out, 1, len, stderr);
}
// The blocks in use, region by region in address order; pins (heapModelSplit,
// heapModelCarve) are the model's own and are not counted.
size_t heapModelUsed(size_t* bytes) {
    model::Lock lock;
    size_t n = 0, b = 0;
    for (int r = 0; r < model::regionCount; r++)
        for (int32_t i = model::first[r]; i >= 0; i = model::nodes[i].nextPhys) {
            if (model::nodes[i].isFree || model::isPin(i)) continue;
            n++;
            b += model::nodes[i].size;
        }
    if (bytes) *bytes = b;
    return n;
}
void heapModelListUsed(const char* label) {
    static char out[8192];   // written under the model's lock, printed after it
    size_t len = 0;
    {
        model::Lock lock;
        for (int r = 0; r < model::regionCount; r++)
            for (int32_t i = model::first[r]; i >= 0 && len < sizeof out - 128; i = model::nodes[i].nextPhys)
                if (!model::nodes[i].isFree && !model::isPin(i))
                    len += static_cast<size_t>(snprintf(out + len, sizeof out - len, "LAB held  %-20s %6u bytes (block %u) at %u, tag %u\n", label,
                                                        model::nodes[i].req, model::nodes[i].size, model::nodes[i].addr, model::nodes[i].tag));
    }
    fwrite(out, 1, len, stderr);
}
uint64_t heapModelHistory() {
    model::Lock lock;
    return model::history;
}
size_t heapModelTagged(uint32_t tag, size_t* bytes) {
    model::Lock lock;
    size_t n = 0, b = 0;
    if (tag)
        for (int32_t i = 0; i < model::kMaxNodes; i++)
            if (model::nodes[i].tag == tag && !model::nodes[i].isFree) {
                n++;
                b += model::nodes[i].size;
            }
    if (bytes) *bytes = b;
    return n;
}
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
