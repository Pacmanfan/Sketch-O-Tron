// Sketch-O-Tron — a one-bit image: one bit per pixel, rows packed into
// bytes (bit x & 7 of byte x >> 3, least significant bit first). The line
// drawing (drawing/line_drawing.h) keeps its line and tone masks in these,
// at an eighth of the memory of a grey image of the same size.
#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>

namespace sot {

class BitImage {
public:
    BitImage() = default;
    BitImage(BitImage&& o) noexcept { *this = std::move(o); }
    BitImage& operator=(BitImage&& o) noexcept;
    BitImage(const BitImage&) = delete;
    BitImage& operator=(const BitImage&) = delete;
    ~BitImage() { clear(); }

    // Allocates w x h clear pixels. False (and an empty image) when the size
    // is invalid or the memory is not available; nothing is thrown.
    bool create(int w, int h);
    void clear();
    bool empty() const { return !bits_; }
    int width() const { return w_; }
    int height() const { return h_; }
    size_t stride() const { return stride_; }                 // bytes a row
    size_t bytes() const { return stride_ * static_cast<size_t>(h_); }
    static size_t bytesFor(int w, int h) { return w > 0 && h > 0 ? static_cast<size_t>((w + 7) / 8) * static_cast<size_t>(h) : 0; }

    // Pixels outside the image read as clear.
    bool get(int x, int y) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        return (bits_[static_cast<size_t>(y) * stride_ + static_cast<size_t>(x >> 3)] >> (x & 7)) & 1;
    }
    void set(int x, int y) { bits_[static_cast<size_t>(y) * stride_ + static_cast<size_t>(x >> 3)] |= static_cast<uint8_t>(1u << (x & 7)); }
    void reset(int x, int y) { bits_[static_cast<size_t>(y) * stride_ + static_cast<size_t>(x >> 3)] &= static_cast<uint8_t>(~(1u << (x & 7))); }
    uint8_t* row(int y) { return bits_ + static_cast<size_t>(y) * stride_; }
    const uint8_t* row(int y) const { return bits_ + static_cast<size_t>(y) * stride_; }
    size_t count() const;

private:
    uint8_t* bits_ = nullptr;   // from scratchAllocate (common/arena.h)
    int w_ = 0, h_ = 0;
    size_t stride_ = 0;
};

}  // namespace sot
