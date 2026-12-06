#include "image/bitset.h"

#include <cstring>

#include "common/arena.h"

namespace sot {

bool BitImage::create(int w, int h) {
    clear();
    if (w <= 0 || h <= 0 || w > 32767 || h > 32767) return false;
    const size_t stride = static_cast<size_t>((w + 7) / 8);
    uint8_t* p = static_cast<uint8_t*>(scratchAllocate(stride * static_cast<size_t>(h)));
    if (!p) return false;
    memset(p, 0, stride * static_cast<size_t>(h));
    bits_ = p;
    w_ = w;
    h_ = h;
    stride_ = stride;
    return true;
}

BitImage& BitImage::operator=(BitImage&& o) noexcept {
    if (this == &o) return *this;
    clear();
    bits_ = o.bits_;
    w_ = o.w_;
    h_ = o.h_;
    stride_ = o.stride_;
    o.bits_ = nullptr;
    o.w_ = o.h_ = 0;
    o.stride_ = 0;
    return *this;
}

void BitImage::clear() {
    scratchFree(bits_);
    bits_ = nullptr;
    w_ = h_ = 0;
    stride_ = 0;
}

size_t BitImage::count() const {
    size_t n = 0;
    for (size_t i = 0, e = bytes(); i < e; i++) {
        unsigned v = bits_[i];
        while (v) {
            v &= v - 1;
            n++;
        }
    }
    return n;
}

}  // namespace sot
