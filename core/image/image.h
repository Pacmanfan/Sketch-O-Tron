// Sketch-O-Tron — grayscale image container, resource limits and basic
// geometry operations. 0 is black (a mark), 255 is white (untouched screen).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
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
    // Upper bound of the stipple points of one conversion. On a small device
    // the working memory below is what really limits them.
    size_t maxMarkPoints;
    // Memory a stage may use for its working structures (stipple points, the
    // tour of a connected path, the index of strokes being ordered). Within
    // it the stages work in pieces — bands of marks, batches of strokes —
    // instead of failing, so a conversion does not depend on the size of the
    // heap. Unlimited on a desktop. When `workMemory` is set it is asked for
    // the current figure (free heap minus a reserve) each time.
    size_t workMemoryBytes;
    size_t (*workMemory)(void* ctx) = nullptr;
    void* workMemoryCtx = nullptr;
    size_t workBudget() const { return workMemory ? workMemory(workMemoryCtx) : workMemoryBytes; }
    // Stroke bytes a style keeps in memory before they continue in a scratch
    // file on storage (drawing/stroke_store.h).
    size_t strokeMemoryBytes;
    // Encoded path bytes kept in memory before the path continues in a
    // scratch file on storage (jobs/path_store.h).
    size_t pathMemoryBytes;
    size_t maxJobBytes;        // largest job file accepted as an import (it arrives in memory)
    // Points of one SVG shape held while it is read (drawing/svg.h); a larger
    // shape is refused with the reason.
    size_t maxSvgShapePoints;
    // The heap now, asked before an image is decoded so that a decode that
    // cannot fit is refused before it allocates anything (image/decode.h):
    // fills the free bytes and the largest block that can be allocated and
    // returns true. Unset (desktop, tests): not checked.
    bool (*heapNow)(void* ctx, size_t& freeBytes, size_t& largestBlock) = nullptr;
    void* heapNowCtx = nullptr;
    // Heap left to the other tasks (network, display) while a picture is decoded.
    size_t decodeReserveBytes = 0;
    // Called at the start of every conversion stage (application/pipeline.cpp:
    // "frame", "convert", "strokes", "plan", "estimate", "done") and with
    // nullptr when the conversion ends, however it ends, so a platform can
    // record the heap's lowest point per stage for diagnostics. Unset:
    // nothing is called. The application's conversion task adds its own
    // steps around the pipeline's ("start", "arena", "read" before, "store"
    // after; "again" when the conversion is made once more) and gives the
    // platform nullptr only when an attempt is over
    // (Application::runProcessing), so no moment of the task is unmarked.
    void (*stageMark)(void* ctx, const char* stage) = nullptr;
    void* stageMarkCtx = nullptr;
    // The scratch arena a conversion's images are placed in (common/arena.h,
    // Application::scratch()): taken as one block of at most this many
    // bytes (no more than the largest free block allows) by the first
    // conversion and kept, so that the images of the conversions that
    // follow can never split the heap (REQ-CHAT-20261205-017). 0: none, the
    // images come from the heap.
    size_t scratchArenaBytes = 0;
    bool compactPreviews;      // send previews with reduced bit depth (little RAM)
    // Below this much free heap a conversion is run at a reduced size
    // (0 = never). The reduction is reported to the user.
    size_t lowMemoryThreshold;
    int lowMemoryWorkingWidth;

    static ResourceLimits desktop();
    // Provisional values for the ESP32-2432S028 (no PSRAM); see
    // docs/PERFORMANCE.md for how they were derived.
    static ResourceLimits embedded();
};

// Progress reporting and cancellation shared between a worker and the UI.
struct Progress {
    std::atomic<int> percent{0};
    std::atomic<bool> cancel{false};
    // Optional: called from the worker whenever it reports or checks for
    // cancellation, so a platform can let other tasks run during a long
    // computation (ITaskRunner::breathe). Must be cheap.
    void (*pause)(void* ctx) = nullptr;
    void* pauseCtx = nullptr;
    void set(int p) {
        percent.store(p < 0 ? 0 : (p > 100 ? 100 : p));
        if (pause) pause(pauseCtx);
    }
    bool cancelled() const {
        if (pause) pause(pauseCtx);
        return cancel.load();
    }
};

// How many bytes of pixels a picture that is shown or served may take at
// this moment (the platform's free heap; storage/library.h
// readGrayFileFitting, ADR-000229).
using PictureRoom = size_t (*)(void* ctx);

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

// resizeImage() a source row at a time, into a rectangle of an existing
// image: the rows are given top to bottom and each output row is written as
// soon as it is complete, with the same pixels as resizeImage() (the same
// sums in the same order). Only the output rows still open are held (two
// or three when reducing), so a picture can be reduced while it is read
// from a file or decoded, without ever being in memory whole.
class RowResizer {
public:
    // The source is srcW x srcH; the result fills outW x outH at (ox, oy) of
    // `out`, which must contain that rectangle. False when it does not, or
    // when there is no memory for the open rows.
    bool begin(int srcW, int srcH, GrayImage& out, int ox, int oy, int outW, int outH);
    // The next source row (srcW bytes). Ignored past the last one.
    void addRow(const uint8_t* row);
    bool done() const { return next_ >= srcH_; }

private:
    struct Acc {
        double sum, wsum;
    };
    void span(int i, double scale, int limit, int& from, int& to) const;
    GrayImage* out_ = nullptr;
    int srcW_ = 0, srcH_ = 0, ox_ = 0, oy_ = 0, w_ = 0, h_ = 0;
    double sx_ = 1, sy_ = 1;
    int next_ = 0;       // the next source row
    int firstOpen_ = 0;  // the first output row not yet written
    int slots_ = 0;
    std::unique_ptr<Acc[]> acc_;   // slots_ output rows of w_, row y in slot y % slots_
};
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
