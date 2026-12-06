#include "common/arena.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace sot {

namespace {
// The arenas that hold memory, so that scratchFree() finds a block's arena
// from any thread (a conversion's canvas is freed by the application later).
const int kMaxArenas = 4;
std::atomic<ScratchArena*> g_arenas[kMaxArenas];

void enlist(ScratchArena* a) {
    for (auto& slot : g_arenas) {
        ScratchArena* none = nullptr;
        if (slot.compare_exchange_strong(none, a)) return;
    }
}
void delist(ScratchArena* a) {
    for (auto& slot : g_arenas) {
        ScratchArena* me = a;
        if (slot.compare_exchange_strong(me, nullptr)) return;
    }
}

thread_local ScratchArena* t_arena = nullptr;
thread_local ScratchArena::End t_end = ScratchArena::End::Low;

inline size_t align8(size_t n) { return (n + 7) & ~static_cast<size_t>(7); }
}  // namespace

ScratchArena::~ScratchArena() {
    // Whatever is still in it goes with it (the owner outlives its users).
    if (segCount_ > 0) delist(this);
    for (int i = 0; i < segCount_; i++) std::free(segs_[i].base);
}

size_t ScratchArena::Segment::used() const {
    size_t u = 0;
    for (int i = 0; i < count; i++) u += blocks[i].len;
    return u;
}

size_t ScratchArena::Segment::largestGap() const {
    size_t best = 0, at = 0;
    for (int i = 0; i <= count; i++) {
        const size_t end = i < count ? blocks[i].off : cap;
        if (end - at > best) best = end - at;
        if (i < count) at = blocks[i].off + blocks[i].len;
    }
    return best;
}

bool ScratchArena::addLocked(size_t bytes, size_t fromBlock) {
    bytes &= ~static_cast<size_t>(7);
    if (segCount_ == kMaxSegments || bytes == 0 || bytes > 0xFFFFFFF0u) return false;
    uint8_t* base = nullptr;
    // A spacer takes the bottom of the block first, the arena its top; the
    // spacer is given back at once. The heap looks for a block one size
    // class above the request (ESP-IDF's TLSF: 16 classes per power of two),
    // so the spacer leaves the arena that much more.
    size_t step = 1;
    while ((step << 5) <= bytes) step <<= 1;   // 1/16 of the request's power of two
    const size_t spacer = fromBlock > bytes + step + 1024 ? fromBlock - bytes - step - 64 : 0;
    if (spacer >= 256) {
        void* low = std::malloc(spacer);
        if (low) {
            base = static_cast<uint8_t*>(std::malloc(bytes));
            std::free(low);
        }
    }
    if (!base) base = static_cast<uint8_t*>(std::malloc(bytes));
    if (!base) return false;
    Segment& sg = segs_[segCount_];
    sg.base = base;
    sg.cap = bytes;
    sg.count = 0;
    if (segCount_++ == 0) enlist(this);
    return true;
}

bool ScratchArena::reserve(size_t bytes, size_t fromBlock) {
    Lock l(lock_);
    if (segCount_ > 0 || !addLocked(bytes, fromBlock)) return false;
    peak_ = 0;
    last_ = segs_[0].cap;
    return true;
}

bool ScratchArena::addSegment(size_t bytes, size_t fromBlock) {
    Lock l(lock_);
    if (segCount_ == 0 || !addLocked(bytes, fromBlock)) return false;
    last_ += segs_[segCount_ - 1].cap;
    return true;
}

bool ScratchArena::release() {
    Lock l(lock_);
    if (segCount_ == 0) return true;
    if (usedLocked() > 0) return false;
    delist(this);
    for (int i = 0; i < segCount_; i++) {
        std::free(segs_[i].base);
        segs_[i] = Segment();
    }
    segCount_ = 0;
    return true;
}

bool ScratchArena::owns(const void* p) const {
    for (int i = 0; i < segCount_; i++)
        if (segs_[i].owns(p)) return true;
    return false;
}

size_t ScratchArena::capacity() const {
    Lock l(lock_);
    size_t c = 0;
    for (int i = 0; i < segCount_; i++) c += segs_[i].cap;
    return c;
}

size_t ScratchArena::usedLocked() const {
    size_t u = 0;
    for (int i = 0; i < segCount_; i++) u += segs_[i].used();
    return u;
}

size_t ScratchArena::used() const {
    Lock l(lock_);
    return usedLocked();
}

size_t ScratchArena::largestGap() const {
    Lock l(lock_);
    size_t best = 0;
    for (int i = 0; i < segCount_; i++) best = std::max(best, segs_[i].largestGap());
    return best;
}

void ScratchArena::twoLargestGaps(size_t& first, size_t& second) const {
    Lock l(lock_);
    first = second = 0;
    for (int i = 0; i < segCount_; i++) {
        const size_t g = segs_[i].largestGap();
        if (g > first) {
            second = first;
            first = g;
        } else if (g > second) {
            second = g;
        }
    }
}

size_t ScratchArena::peak() const {
    Lock l(lock_);
    return peak_;
}

void ScratchArena::resetPeak() {
    Lock l(lock_);
    peak_ = usedLocked();
}

bool ScratchArena::acquire(const char* who) {
    const char* none = nullptr;
    return holder_.compare_exchange_strong(none, who ? who : "?");
}

void ScratchArena::giveBack() { holder_.store(nullptr); }

void* ScratchArena::placeLocked(Segment& sg, size_t n, End end) {
    if (n > sg.cap || sg.count == kMaxBlocks) return nullptr;
    // Gap i lies before block i (gap count before the end of the segment).
    int gap = -1;
    size_t gapStart = 0;
    if (end == End::Low) {
        size_t at = 0;
        for (int i = 0; i <= sg.count; i++) {
            const size_t stop = i < sg.count ? sg.blocks[i].off : sg.cap;
            if (stop - at >= n) {
                gap = i;
                gapStart = at;
                break;
            }
            if (i < sg.count) at = sg.blocks[i].off + sg.blocks[i].len;
        }
    } else {
        size_t stop = sg.cap;
        for (int i = sg.count; i >= 0; i--) {
            const size_t at = i > 0 ? sg.blocks[i - 1].off + sg.blocks[i - 1].len : 0;
            if (stop - at >= n) {
                gap = i;
                gapStart = stop - n;
                break;
            }
            if (i > 0) stop = sg.blocks[i - 1].off;
        }
    }
    if (gap < 0) return nullptr;
    for (int i = sg.count; i > gap; i--) sg.blocks[i] = sg.blocks[i - 1];
    sg.blocks[gap] = Block{static_cast<uint32_t>(gapStart), static_cast<uint32_t>(n)};
    sg.count++;
    return sg.base + gapStart;
}

void* ScratchArena::allocate(size_t n, End end) {
    if (n == 0) n = 1;
    n = align8(n);
    Lock l(lock_);
    void* p = nullptr;
    if (end == End::Low) {
        for (int i = 0; i < segCount_ && !p; i++) p = placeLocked(segs_[i], n, end);
    } else {
        for (int i = segCount_ - 1; i >= 0 && !p; i--) p = placeLocked(segs_[i], n, end);
    }
    if (p) {
        const size_t u = usedLocked();
        if (u > peak_) peak_ = u;
    }
    return p;
}

size_t ScratchArena::blockSize(const void* p) const {
    Lock l(lock_);
    for (int s = 0; s < segCount_; s++) {
        const Segment& sg = segs_[s];
        if (!sg.owns(p)) continue;
        const uint32_t off = static_cast<uint32_t>(static_cast<const uint8_t*>(p) - sg.base);
        for (int i = 0; i < sg.count; i++)
            if (sg.blocks[i].off == off) return sg.blocks[i].len;
    }
    return 0;
}

bool ScratchArena::free(void* p) {
    if (!p) return true;
    Lock l(lock_);
    for (int s = 0; s < segCount_; s++) {
        Segment& sg = segs_[s];
        if (!sg.owns(p)) continue;
        const uint32_t off = static_cast<uint32_t>(static_cast<uint8_t*>(p) - sg.base);
        for (int i = 0; i < sg.count; i++)
            if (sg.blocks[i].off == off) {
                for (int k = i; k + 1 < sg.count; k++) sg.blocks[k] = sg.blocks[k + 1];
                sg.count--;
                return true;
            }
        return false;
    }
    return false;
}

ScratchScope::ScratchScope(ScratchArena* arena, ScratchArena::End end) : prevArena_(t_arena), prevEnd_(t_end) {
    t_arena = arena;
    t_end = end;
}

ScratchScope::~ScratchScope() {
    t_arena = prevArena_;
    t_end = prevEnd_;
}

ScratchArena::End scratchEnd(ScratchArena::End end) {
    const ScratchArena::End prev = t_end;
    t_end = end;
    return prev;
}

void* scratchAllocate(size_t n) {
    if (ScratchArena* a = t_arena)
        if (void* p = a->allocate(n, t_end)) return p;
    return std::malloc(n);
}

void* scratchAllocateInArena(size_t n, bool farEnd) {
    ScratchArena* a = t_arena;
    if (!a) return nullptr;
    const ScratchArena::End end = !farEnd ? t_end : t_end == ScratchArena::End::Low ? ScratchArena::End::High : ScratchArena::End::Low;
    return a->allocate(n, end);
}

void* scratchReallocate(void* p, size_t n) {
    if (!p) return scratchAllocate(n);
    for (auto& slot : g_arenas) {
        ScratchArena* a = slot.load();
        if (!a || !a->owns(p)) continue;
        const size_t old = a->blockSize(p);
        void* q = scratchAllocate(n);
        if (!q) return nullptr;
        std::memcpy(q, p, n < old ? n : old);
        a->free(p);
        return q;
    }
    return std::realloc(p, n);
}

void scratchFree(void* p) {
    if (!p) return;
    for (auto& slot : g_arenas) {
        ScratchArena* a = slot.load();
        if (a && a->owns(p) && a->free(p)) return;
    }
    std::free(p);
}

}  // namespace sot
