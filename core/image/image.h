// Sketch-O-Tron — grayscale image container, resource limits and basic
// geometry operations. 0 is black (a mark), 255 is white (untouched screen).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

#include "common/status.h"

namespace sot {

// What a platform can afford. Requests beyond these limits are refused with
// a clear message instead of exhausting memory (section 14.1).
struct ResourceLimits {
    size_t maxUploadBytes;     // largest accepted image file
    int maxSourceDim;          // largest accepted width or height of a source image
    size_t maxSourcePixels;    // largest accepted width*height of a source image
    int maxNormalizedDim;      // stored artwork is reduced to this long side
    int maxWorkingWidth;       // widest working image (detail level cap)
    size_t maxPathPoints;      // largest drawing path (points)
    // Marks a style holds in memory while it orders them (stipple dots, the
    // points of a connected path). More are thinned out, not refused.
    size_t maxMarkPoints;
    // Encoded path bytes kept in memory before the path continues in a
    // scratch file on storage (jobs/path_store.h).
    size_t pathMemoryBytes;
    size_t maxJobBytes;        // largest job file accepted as an import (it arrives in memory)
    bool compactPreviews;      // send previews with reduced bit depth (little RAM)
    // Below this much free heap a conversion is run at a reduced size
    // (0 = never). The reduction is reported to the user.
    size_t lowMemoryThreshold;
    int lowMemoryWorkingWidth;
    size_t lowMemoryMarkPoints;

    static ResourceLimits desktop();
    // Provisional values for the ESP32-2432S028 (no PSRAM); see
    // docs/PERFORMANCE.md for how they were derived.
    static ResourceLimits embedded();
};

// Progress reporting and cancellation shared between a worker and the UI.
struct Progress {
    std::atomic<int> percent{0};
    std::atomic<bool> cancel{false};
    void set(int p) { percent.store(p < 0 ? 0 : (p > 100 ? 100 : p)); }
    bool cancelled() const { return cancel.load(); }
};

class GrayImage {
public:
    GrayImage() = default;
    GrayImage(const GrayImage& o);
    GrayImage(GrayImage&& o) noexcept;
    GrayImage& operator=(const GrayImage& o);
    GrayImage& operator=(GrayImage&& o) noexcept;
    ~GrayImage();

    // Allocates w*h pixels filled with `fill`. Returns false (and leaves the
    // image empty) when the size is invalid or memory is not available.
    bool create(int w, int h, uint8_t fill = 255);
    void clear();
    bool empty() const { return !px_; }
    int width() const { return w_; }
    int height() const { return h_; }
    size_t size() const { return static_cast<size_t>(w_) * static_cast<size_t>(h_); }
    uint8_t* data() { return px_; }
    const uint8_t* data() const { return px_; }
    uint8_t& at(int x, int y) { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }
    uint8_t at(int x, int y) const { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }
    // Clamped read; white outside the image.
    uint8_t get(int x, int y) const { return (x < 0 || y < 0 || x >= w_ || y >= h_) ? 255 : at(x, y); }
    // Bilinear sample at a real position, clamped to the edge.
    float sample(float x, float y) const;
    bool operator==(const GrayImage& o) const;

private:
    int w_ = 0;
    int h_ = 0;
    uint8_t* px_ = nullptr;
};

// Area-averaging resize (reproducible, no ringing).
Status resizeImage(const GrayImage& src, int w, int h, GrayImage& out);
// quarterTurns clockwise: 0..3.
Status rotateImage(const GrayImage& src, int quarterTurns, GrayImage& out);
Status cropImage(const GrayImage& src, int x, int y, int w, int h, GrayImage& out);
// Reduces the image so that neither side exceeds maxDim (never enlarges).
Status fitWithin(const GrayImage& src, int maxDim, GrayImage& out);

// Stored grayscale format "SOTG": magic, u16 width, u16 height, pixels, crc32.
std::string encodeGray(const GrayImage& img);
Status decodeGray(const std::string& data, GrayImage& out);
// The 8-byte header and 4-byte trailer of the stored format for an image,
// so a file can be written as header + pixels + trailer without a copy.
void grayFileFraming(const GrayImage& img, uint8_t header[8], uint8_t trailer[4]);
// 8-bit grayscale BMP, for previews sent to the browser.
std::string encodeBmp(const GrayImage& img);
// Preview BMP that costs as little memory as the content allows: 1 bit per
// pixel for a pure black/white image, otherwise 4 bits (16 grey levels) when
// `compact` is set, else 8 bits.
std::string encodePreviewBmp(const GrayImage& img, bool compact);

uint32_t imageChecksum(const GrayImage& img);

}  // namespace sot
