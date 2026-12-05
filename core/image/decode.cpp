#include "image/decode.h"

#include <cstdlib>
#include <cstring>

// stb_image's allocations go through these, so that a decode that fails for
// want of memory is reported as that and not as a damaged file (stb reports
// both as a null result). Per thread: the touchscreen, the web server and the
// conversion task may decode at the same time.
namespace {
thread_local bool tAllocFailed = false;
void* stbMalloc(size_t n) {
    void* p = std::malloc(n);
    if (!p && n) tAllocFailed = true;
    return p;
}
void* stbRealloc(void* p, size_t n) {
    void* q = std::realloc(p, n);
    if (!q && n) tAllocFailed = true;
    return q;
}
}  // namespace
#define STBI_MALLOC(n) stbMalloc(n)
#define STBI_REALLOC(p, n) stbRealloc(p, n)
#define STBI_FREE(p) std::free(p)

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_FAILURE_STRINGS
#define STBI_MAX_DIMENSIONS 16384
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
#include "stb/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace sot {

const char* imageFormatName(ImageFormat f) {
    switch (f) {
        case ImageFormat::Png: return "png";
        case ImageFormat::Jpeg: return "jpeg";
        case ImageFormat::Bmp: return "bmp";
        default: return "unknown";
    }
}

ImageFormat detectImageFormat(const uint8_t* d, size_t len) {
    static const uint8_t png[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (len >= 8 && memcmp(d, png, 8) == 0) return ImageFormat::Png;
    if (len >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) return ImageFormat::Jpeg;
    if (len >= 26 && d[0] == 'B' && d[1] == 'M') return ImageFormat::Bmp;
    return ImageFormat::Unknown;
}

namespace {
// Reads the EXIF orientation tag (0x0112) of a JPEG; 1 when absent/invalid.
int jpegOrientation(const uint8_t* d, size_t len) {
    size_t i = 2;
    while (i + 4 <= len) {
        if (d[i] != 0xFF) return 1;
        uint8_t marker = d[i + 1];
        if (marker == 0xDA || marker == 0xD9) return 1;   // start of scan / end
        size_t segLen = (static_cast<size_t>(d[i + 2]) << 8) | d[i + 3];
        if (segLen < 2 || i + 2 + segLen > len) return 1;
        if (marker == 0xE1 && segLen >= 16 && memcmp(d + i + 4, "Exif\0\0", 6) == 0) {
            const uint8_t* t = d + i + 10;
            size_t tlen = segLen - 8;
            if (tlen < 8) return 1;
            bool le = t[0] == 'I' && t[1] == 'I';
            if (!le && !(t[0] == 'M' && t[1] == 'M')) return 1;
            auto rd16 = [&](size_t o) -> unsigned { return le ? (t[o] | (t[o + 1] << 8)) : ((t[o] << 8) | t[o + 1]); };
            auto rd32 = [&](size_t o) -> unsigned long {
                return le ? (static_cast<unsigned long>(t[o]) | (static_cast<unsigned long>(t[o + 1]) << 8) |
                             (static_cast<unsigned long>(t[o + 2]) << 16) | (static_cast<unsigned long>(t[o + 3]) << 24))
                          : ((static_cast<unsigned long>(t[o]) << 24) | (static_cast<unsigned long>(t[o + 1]) << 16) |
                             (static_cast<unsigned long>(t[o + 2]) << 8) | static_cast<unsigned long>(t[o + 3]));
            };
            size_t ifd = rd32(4);
            if (ifd + 2 > tlen) return 1;
            unsigned n = rd16(ifd);
            for (unsigned k = 0; k < n; k++) {
                size_t e = ifd + 2 + static_cast<size_t>(k) * 12;
                if (e + 12 > tlen) return 1;
                if (rd16(e) == 0x0112) {
                    unsigned v = rd16(e + 8);
                    return (v >= 1 && v <= 8) ? static_cast<int>(v) : 1;
                }
            }
            return 1;
        }
        i += 2 + segLen;
    }
    return 1;
}

Status applyOrientation(GrayImage& img, int orientation) {
    if (orientation <= 1 || orientation > 8) return Status::Ok();
    auto mirror = [](GrayImage& g) {
        for (int y = 0; y < g.height(); y++)
            for (int x = 0; x < g.width() / 2; x++) {
                uint8_t t = g.at(x, y);
                g.at(x, y) = g.at(g.width() - 1 - x, y);
                g.at(g.width() - 1 - x, y) = t;
            }
    };
    // EXIF: 2 mirror, 3 rot180, 4 mirror+rot180, 5 mirror+rot270cw, 6 rot90cw, 7 mirror+rot90cw, 8 rot270cw
    static const int turns[9] = {0, 0, 0, 2, 2, 3, 1, 1, 3};
    static const bool flips[9] = {false, false, true, false, true, true, false, true, false};
    if (flips[orientation]) mirror(img);
    if (turns[orientation]) {
        GrayImage r;
        Status st = rotateImage(img, turns[orientation], r);
        if (!st.ok()) return st;
        img = std::move(r);
    }
    return Status::Ok();
}
}  // namespace

Status probeImage(const uint8_t* data, size_t len, const ResourceLimits& limits, ImageInfo& info) {
    if (!data || len == 0) return makeError(ErrorCode::InvalidArgument, "The image file is empty");
    if (len > limits.maxUploadBytes)
        return makeError(ErrorCode::TooLarge, "The image file is too large (limit " + std::to_string(limits.maxUploadBytes / 1024) + " KB)");
    info = ImageInfo();
    info.format = detectImageFormat(data, len);
    if (info.format == ImageFormat::Unknown)
        return makeError(ErrorCode::Unsupported, "Unsupported image format. Use PNG, JPEG or BMP");
    int w = 0, h = 0, comp = 0;
    if (!stbi_info_from_memory(data, static_cast<int>(len), &w, &h, &comp) || w <= 0 || h <= 0)
        return makeError(ErrorCode::Corrupt, "The image file is damaged or incomplete");
    info.width = w;
    info.height = h;
    if (w > limits.maxSourceDim || h > limits.maxSourceDim ||
        static_cast<size_t>(w) * static_cast<size_t>(h) > limits.maxSourcePixels)
        return makeError(ErrorCode::TooLarge, "The image is " + std::to_string(w) + "x" + std::to_string(h) +
                                                  " pixels, more than this device can process (limit " +
                                                  std::to_string(limits.maxSourcePixels) + " pixels, " +
                                                  std::to_string(limits.maxSourceDim) + " per side)");
    if (info.format == ImageFormat::Jpeg) info.orientation = jpegOrientation(data, len);
    return Status::Ok();
}

Status decodeImage(const uint8_t* data, size_t len, const ResourceLimits& limits, GrayImage& out, ImageInfo* infoOut) {
    ImageInfo info;
    Status st = probeImage(data, len, limits, info);
    if (!st.ok()) return st;
    int w = 0, h = 0, comp = 0;
    // One byte per pixel for an opaque image (stb_image's luma: a JPEG's Y
    // channel, (77 R + 150 G + 29 B) >> 8 otherwise), gray+alpha only when
    // the file has an alpha channel: the decode buffer is the device's
    // largest allocation while importing.
    int fileComp = 0;
    (void)stbi_info_from_memory(data, static_cast<int>(len), &w, &h, &fileComp);
    const int want = (fileComp == 2 || fileComp == 4) ? 2 : 1;
    tAllocFailed = false;
    stbi_uc* px = stbi_load_from_memory(data, static_cast<int>(len), &w, &h, &comp, want);
    if (!px && tAllocFailed) return makeError(ErrorCode::OutOfMemory, "Not enough memory to decode the image");
    if (!px) return makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
    GrayImage img;
    if (!img.create(w, h)) {
        stbi_image_free(px);
        return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    }
    const size_t n = img.size();
    uint8_t* dst = img.data();
    if (want == 1) {
        memcpy(dst, px, n);
    } else {
        for (size_t i = 0; i < n; i++) {
            unsigned g = px[i * 2], a = px[i * 2 + 1];
            dst[i] = static_cast<uint8_t>((g * a + 255u * (255u - a) + 127u) / 255u);   // over white
        }
    }
    stbi_image_free(px);
    st = applyOrientation(img, info.orientation);
    if (!st.ok()) return st;
    out = std::move(img);
    if (infoOut) *infoOut = info;
    return Status::Ok();
}

}  // namespace sot
