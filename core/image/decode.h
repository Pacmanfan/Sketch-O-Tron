// Sketch-O-Tron — image import: validation and decoding of PNG, JPEG and BMP.
#pragma once
#include <cstdint>
#include <string>

#include "common/status.h"
#include "image/image.h"

namespace sot {

enum class ImageFormat { Unknown = 0, Png, Jpeg, Bmp };

const char* imageFormatName(ImageFormat f);

struct ImageInfo {
    ImageFormat format = ImageFormat::Unknown;
    int width = 0;
    int height = 0;
    int orientation = 1;   // EXIF orientation 1..8 (JPEG), 1 when absent
};

// Identifies the format from the file signature (never from a file name).
ImageFormat detectImageFormat(const uint8_t* data, size_t len);

// Validates an image file against the limits without decoding its pixels:
// size, signature, readable header, dimensions. Explains every rejection.
Status probeImage(const uint8_t* data, size_t len, const ResourceLimits& limits, ImageInfo& info);

// Heap a decode of this file needs (REQ-CHAT-20261205-018 step 2.3): stb_image's
// buffers in the order it allocates and frees them, the decoded picture and
// an orientation turn, from the file's header alone (nothing is decoded).
// `peakBytes` is the most held at once, `largestBlock` the largest single
// allocation; both 0 when the header cannot be read. The file itself is not
// included: it is in memory already.
struct DecodeMemory {
    size_t peakBytes = 0;
    size_t largestBlock = 0;
};
DecodeMemory estimateDecodeMemory(const uint8_t* data, size_t len);

// Decodes to grayscale (Rec. 601 weights, alpha composited over white) and
// applies the EXIF orientation, so the result is upright. When the limits
// can tell the heap (ResourceLimits::heapNow), a file whose decode does not
// fit (estimateDecodeMemory plus decodeReserveBytes against the free heap,
// its largest block against the largest free block) is refused with
// OutOfMemory before anything is allocated.
Status decodeImage(const uint8_t* data, size_t len, const ResourceLimits& limits, GrayImage& out,
                   ImageInfo* infoOut = nullptr);

// Receives a decoded picture a band of rows at a time, top to bottom.
class GrayRowSink {
public:
    virtual ~GrayRowSink() = default;
    virtual Status begin(int width, int height) = 0;
    // `count` rows of `width` bytes each, one after the other.
    virtual Status rows(const uint8_t* px, int count) = 0;
};
// Decodes a baseline JPEG to `sink` a band of rows at a time (8 or 16, the
// file's block rows): the picture is never in memory whole, the decode needs
// TJpgDec's 5 KB work area and one band (2.5 KB at 160 px). The pixels are
// decodeImage()'s. Unsupported, with nothing sent, when the file needs the
// whole picture: not a JPEG TJpgDec reads, an EXIF turn, or larger than
// limits.maxNormalizedDim (it would be reduced); decodeImage() then does it.
// A sink's error ends the decode and is returned.
Status decodeImageRows(const uint8_t* data, size_t len, const ResourceLimits& limits, GrayRowSink& sink, ImageInfo* infoOut = nullptr);
// Reference luma (Rec. 601) of an 8-bit RGB triple. The decoder itself uses
// stb_image's integer form of the same weights, (77 R + 150 G + 29 B) >> 8,
// which differs from this by at most one level.
inline uint8_t lumaOf(int r, int g, int b) { return static_cast<uint8_t>((r * 299 + g * 587 + b * 114 + 500) / 1000); }

}  // namespace sot
