#include "image/decode.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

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
#include "tjpgd/tjpgd.h"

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

namespace {
// The header of a file whose format the signature has told: dimensions and
// channels. stbi_info_from_memory would try every format, JPEG first, and
// allocate the JPEG decoder's state (about 18 KB) for a PNG or a BMP too.
// A JPEG's frame header (SOF0, SOF1 or SOF2: the ones stb_image decodes),
// checked as stb_image checks it: `f` points at its precision byte. Read
// here rather than by stb_image, whose header probe takes its whole 18 KB
// decoder state from the heap.
bool jpegFrame(const uint8_t* d, size_t len, uint8_t& marker, const uint8_t*& f) {
    if (len < 4 || d[0] != 0xFF || d[1] != 0xD8) return false;
    for (size_t i = 2; i + 4 <= len;) {
        if (d[i] != 0xFF) return false;
        const uint8_t m = d[i + 1];
        if (m == 0xFF) {   // fill byte
            i++;
            continue;
        }
        if (m == 0xD9 || m == 0xDA) return false;   // no frame header before the image data
        const size_t seg = (size_t(d[i + 2]) << 8) | d[i + 3];
        if (seg < 2 || i + 2 + seg > len) return false;
        if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
            if (m > 0xC2 || seg < 8) return false;   // lossless, hierarchical, arithmetic coding
            const uint8_t* p = d + i + 4;
            const size_t nf = p[5];
            if (p[0] != 8 || (nf != 1 && nf != 3 && nf != 4) || seg != 8 + 3 * nf) return false;
            if (!((p[1] << 8) | p[2]) || !((p[3] << 8) | p[4])) return false;
            for (size_t c = 0; c < nf; c++) {
                const unsigned hv = p[6 + 3 * c + 1], tq = p[6 + 3 * c + 2];
                if ((hv >> 4) < 1 || (hv >> 4) > 4 || (hv & 15) < 1 || (hv & 15) > 4 || tq > 3) return false;
            }
            marker = m;
            f = p;
            return true;
        }
        i += 2 + seg;
    }
    return false;
}

bool headerInfo(const uint8_t* data, size_t len, ImageFormat format, int& w, int& h, int& comp) {
    stbi__context s;
    stbi__start_mem(&s, data, static_cast<int>(len));
    switch (format) {
        case ImageFormat::Png: return stbi__png_info(&s, &w, &h, &comp) != 0;
        case ImageFormat::Jpeg: {
            uint8_t marker = 0;
            const uint8_t* f = nullptr;
            if (!jpegFrame(data, len, marker, f)) return false;
            h = (f[1] << 8) | f[2];
            w = (f[3] << 8) | f[4];
            comp = f[5] >= 3 ? 3 : 1;
            return true;
        }
        case ImageFormat::Bmp: return stbi__bmp_info(&s, &w, &h, &comp) != 0;
        default: return false;
    }
}
}  // namespace

namespace {
// ---- what a decode needs (REQ-CHAT-20261205-018 step 2.3) -------------------
// Replays stb_image 2.30's allocations for this file, in the order it makes
// and frees them, from the header alone. Keep it in step with
// third_party/stb/stb_image.h when stb is updated: the unit test
// image_decode_memory_estimate_covers_what_the_decode_takes compares it with
// the counted heap of real decodes.
struct HeapReplay {
    static constexpr size_t kBlockOverhead = 16;   // the device heap's bookkeeping per block, rounded up
    size_t live = 0, peak = 0, largest = 0;
    void add(size_t n) {
        live += n + kBlockOverhead;
        if (live > peak) peak = live;
        if (n > largest) largest = n;
    }
    void sub(size_t n) { live -= n + kBlockOverhead; }
    // realloc: the new block is made before the old one is given back.
    void grow(size_t from, size_t to) {
        add(to);
        if (from) sub(from);
    }
};

uint32_t be32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
unsigned be16(const uint8_t* p) { return (unsigned(p[0]) << 8) | unsigned(p[1]); }
unsigned le16(const uint8_t* p) { return unsigned(p[0]) | (unsigned(p[1]) << 8); }

// stbi__parse_png_file (SCAN_load), stbi__create_png_image(_raw),
// stbi__expand_png_palette, then stbi__do_png's conversion to `want`
// channels and stbi__convert_16_to_8. Returns the bytes of the result.
bool replayPng(const uint8_t* d, size_t len, int want, HeapReplay& m, size_t& result) {
    if (len < 33 || be32(d + 8) != 13 || memcmp(d + 12, "IHDR", 4) != 0) return false;
    const size_t w = be32(d + 16), h = be32(d + 20);
    const int depth = d[24], color = d[25], interlace = d[28];
    if (!w || !h || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) return false;
    int palN = color == 3 ? 3 : 0;
    bool hasTrans = false;
    size_t idataLimit = 0, ioff = 0;
    for (size_t pos = 8; pos + 12 <= len;) {
        const size_t clen = be32(d + pos);
        const uint8_t* type = d + pos + 4;
        if (clen > len - pos - 12) break;
        if (memcmp(type, "tRNS", 4) == 0) {
            if (palN) palN = 4;
            else hasTrans = true;
        } else if (memcmp(type, "IDAT", 4) == 0) {
            if (ioff + clen > idataLimit) {   // grown by doubling from max(chunk, 4096)
                size_t next = idataLimit ? idataLimit : (clen > 4096 ? clen : 4096);
                while (ioff + clen > next) next *= 2;
                m.grow(idataLimit, next);
                idataLimit = next;
            }
            ioff += clen;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + clen;
    }
    if (!idataLimit) return false;
    const size_t imgN = palN ? 1 : static_cast<size_t>(((color & 2) ? 3 : 1) + ((color & 4) ? 1 : 0));
    const size_t bytes = depth == 16 ? 2 : 1;
    auto rowBytes = [&](size_t x) { return (imgN * x * static_cast<size_t>(depth) + 7) / 8; };
    // zlib output: a first guess, doubled while the data is longer.
    size_t expanded = 0;
    if (interlace) {
        static const int xorig[7] = {0, 4, 0, 2, 0, 1, 0}, yorig[7] = {0, 0, 4, 0, 2, 0, 1};
        static const int xspc[7] = {8, 8, 4, 4, 2, 2, 1}, yspc[7] = {8, 8, 8, 4, 4, 2, 2};
        for (int p = 0; p < 7; p++) {
            const size_t x = (w - xorig[p] + xspc[p] - 1) / xspc[p], y = (h - yorig[p] + yspc[p] - 1) / yspc[p];
            if (x && y) expanded += (rowBytes(x) + 1) * y;
        }
    } else {
        expanded = (rowBytes(w) + 1) * h;
    }
    size_t zout = ((w * static_cast<size_t>(depth) + 7) / 8) * h * imgN + h;
    m.add(zout);
    while (zout < expanded) {
        m.grow(zout, zout * 2);
        zout *= 2;
    }
    m.sub(idataLimit);
    size_t outN = ((static_cast<size_t>(want) == imgN + 1 && want != 3 && !palN) || hasTrans) ? imgN + 1 : imgN;
    size_t out = w * h * outN * bytes;
    m.add(out);
    if (interlace) {   // each pass decoded on its own, then copied into the final picture
        static const int xorig[7] = {0, 4, 0, 2, 0, 1, 0}, yorig[7] = {0, 0, 4, 0, 2, 0, 1};
        static const int xspc[7] = {8, 8, 4, 4, 2, 2, 1}, yspc[7] = {8, 8, 8, 4, 4, 2, 2};
        for (int p = 0; p < 7; p++) {
            const size_t x = (w - xorig[p] + xspc[p] - 1) / xspc[p], y = (h - yorig[p] + yspc[p] - 1) / yspc[p];
            if (!x || !y) continue;
            m.add(x * y * outN * bytes);
            m.add(rowBytes(x) * 2);
            m.sub(rowBytes(x) * 2);
            m.sub(x * y * outN * bytes);
        }
    } else {
        m.add(rowBytes(w) * 2);   // two lines of filter workspace
        m.sub(rowBytes(w) * 2);
    }
    if (palN) {   // the palette indices become colours (want < 3: palN channels)
        m.add(w * h * static_cast<size_t>(palN));
        m.sub(out);
        outN = static_cast<size_t>(palN);
        out = w * h * outN;
    }
    m.sub(zout);
    if (static_cast<size_t>(want) != outN) {
        m.add(w * h * static_cast<size_t>(want) * bytes);
        m.sub(out);
        out = w * h * static_cast<size_t>(want) * bytes;
    }
    if (bytes == 2) {
        m.add(w * h * static_cast<size_t>(want));
        m.sub(out);
        out = w * h * static_cast<size_t>(want);
    }
    result = out;
    return true;
}

// stbi__jpeg_load: the decoder's state, every component's samples (and its
// coefficients when progressive), then one line buffer per component and
// the output.
bool replayJpeg(const uint8_t* d, size_t len, int want, HeapReplay& m, size_t& result) {
    for (size_t i = 2; i + 4 <= len;) {
        if (d[i] != 0xFF) return false;
        const uint8_t marker = d[i + 1];
        if (marker == 0xFF) {   // fill byte
            i++;
            continue;
        }
        if (marker == 0xD9 || marker == 0xDA) return false;   // no frame header before the image data
        const size_t seg = be16(d + i + 2);
        if (seg < 2 || i + 2 + seg > len) return false;
        if (marker == 0xC0 || marker == 0xC1 || marker == 0xC2) {
            if (seg < 8) return false;
            const uint8_t* f = d + i + 4;
            const size_t h = be16(f + 1), w = be16(f + 3), nf = f[5];
            if (!w || !h || !nf || seg < 8 + 3 * nf) return false;
            size_t hmax = 1, vmax = 1;
            for (size_t c = 0; c < nf; c++) {
                const size_t hc = f[6 + 3 * c + 1] >> 4, vc = f[6 + 3 * c + 1] & 15;
                if (!hc || !vc) return false;
                hmax = hc > hmax ? hc : hmax;
                vmax = vc > vmax ? vc : vmax;
            }
            if (nf > 4) return false;   // stb reads at most 4 components
            const size_t mcux = (w + hmax * 8 - 1) / (hmax * 8), mcuy = (h + vmax * 8 - 1) / (vmax * 8);
            size_t held[8];
            size_t blocks = 0;
            m.add(sizeof(stbi__jpeg));
            for (size_t c = 0; c < nf; c++) {
                const size_t hc = f[6 + 3 * c + 1] >> 4, vc = f[6 + 3 * c + 1] & 15;
                const size_t w2 = mcux * hc * 8, h2 = mcuy * vc * 8;
                held[blocks++] = w2 * h2 + 15;                            // samples
                if (marker == 0xC2) held[blocks++] = w2 * h2 * 2 + 15;   // coefficients of a progressive file
            }
            for (size_t b = 0; b < blocks; b++) m.add(held[b]);
            for (size_t c = 0; c < nf; c++) m.add(w + 3);   // at most one line buffer per component
            const size_t out = static_cast<size_t>(want) * w * h + 1;
            m.add(out);
            for (size_t c = 0; c < nf; c++) m.sub(w + 3);
            for (size_t b = 0; b < blocks; b++) m.sub(held[b]);
            m.sub(sizeof(stbi__jpeg));
            result = out;
            return true;
        }
        i += 2 + seg;
    }
    return false;
}

// ---- baseline JPEG in a small work area (TJpgDec, third_party/tjpgd) ------------
// stb_image holds every component of a JPEG whole and its own 18 KB state:
// a 160 x 160 picture from the phone (4:2:0, quality 90) needs 83 KB, more
// than the device ever has free. TJpgDec decodes it block by block in
// kTinyJpegPool bytes, writing the luma straight into the grey picture, so
// the decode needs the picture and 5 KB (REQ-CHAT-20261205-017). It reads
// baseline files with the usual samplings; anything else goes to stb_image.
const size_t kTinyJpegPool = 5 * 1024;

// True when the frame header is one TJpgDec decodes: baseline (SOF0/SOF1),
// grey or Y/Cb/Cr, luma sampled 1x1, 2x1 or 2x2, chroma 1x1.
bool tinyJpegReads(const uint8_t* d, size_t len) {
    uint8_t marker = 0;
    const uint8_t* f = nullptr;
    if (!jpegFrame(d, len, marker, f) || marker == 0xC2) return false;
    if (f[5] == 1) return true;
    if (f[5] != 3) return false;
    const uint8_t ys = f[7];
    return (ys == 0x11 || ys == 0x21 || ys == 0x22) && f[10] == 0x11 && f[13] == 0x11;
}

struct TinyJpegSource {
    const uint8_t* data;
    size_t len, pos;
    GrayImage* out;
};
size_t tinyJpegInput(JDEC* jd, uint8_t* buf, size_t n) {
    TinyJpegSource& s = *static_cast<TinyJpegSource*>(jd->device);
    n = std::min(n, s.len - s.pos);
    if (buf) memcpy(buf, s.data + s.pos, n);
    s.pos += n;
    return n;
}
int tinyJpegOutput(JDEC* jd, void* bitmap, JRECT* r) {
    TinyJpegSource& s = *static_cast<TinyJpegSource*>(jd->device);
    const uint8_t* src = static_cast<const uint8_t*>(bitmap);
    const size_t w = static_cast<size_t>(r->right - r->left + 1);
    for (unsigned y = r->top; y <= r->bottom; y++, src += w) memcpy(&s.out->at(r->left, static_cast<int>(y)), src, w);
    return 1;
}

// Decodes into `out` (w x h, from the header). False with `st` set when it
// cannot: Unsupported when stb_image should try (a frame TJpgDec does not
// read, too little work area), else the reason.
bool decodeTinyJpeg(const uint8_t* data, size_t len, int w, int h, GrayImage& out, Status& st) {
    std::unique_ptr<uint8_t[]> pool(new (std::nothrow) uint8_t[kTinyJpegPool]);
    if (!pool) {
        st = makeError(ErrorCode::OutOfMemory, "Not enough memory to decode the image");
        return false;
    }
    TinyJpegSource src{data, len, 0, &out};
    JDEC jd;
    JRESULT rc = jd_prepare(&jd, tinyJpegInput, pool.get(), kTinyJpegPool, &src);
    if (rc == JDR_FMT3 || rc == JDR_MEM1 || rc == JDR_MEM2) {
        st = makeError(ErrorCode::Unsupported, "");
        return false;
    }
    if (rc != JDR_OK || jd.width != w || jd.height != h) {
        st = makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
        return false;
    }
    if (!out.create(w, h)) {
        st = makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
        return false;
    }
    rc = jd_decomp(&jd, tinyJpegOutput, 0);
    if (rc != JDR_OK) {
        out.clear();
        st = makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
        return false;
    }
    return true;
}

// The same decode, to a sink a band of block rows at a time.
struct TinyJpegBands {
    const uint8_t* data;
    size_t len, pos;
    GrayRowSink* sink;
    uint8_t* band;   // width x one block row
    int width;
    Status st;
};
size_t tinyJpegBandInput(JDEC* jd, uint8_t* buf, size_t n) {
    TinyJpegBands& s = *static_cast<TinyJpegBands*>(jd->device);
    n = std::min(n, s.len - s.pos);
    if (buf) memcpy(buf, s.data + s.pos, n);
    s.pos += n;
    return n;
}
int tinyJpegBandOutput(JDEC* jd, void* bitmap, JRECT* r) {
    TinyJpegBands& s = *static_cast<TinyJpegBands*>(jd->device);
    const uint8_t* src = static_cast<const uint8_t*>(bitmap);
    const size_t w = static_cast<size_t>(r->right - r->left + 1);
    const size_t stride = static_cast<size_t>(s.width);
    for (unsigned y = r->top; y <= r->bottom; y++, src += w) memcpy(s.band + (y - r->top) * stride + r->left, src, w);
    if (r->right + 1u < static_cast<unsigned>(s.width)) return 1;   // the block row goes on
    s.st = s.sink->rows(s.band, static_cast<int>(r->bottom - r->top + 1));
    return s.st.ok() ? 1 : 0;
}

// stbi__bmp_load: the picture at 3 or 4 channels, then reduced to `want`.
bool replayBmp(const uint8_t* d, size_t len, int want, HeapReplay& m, size_t& result) {
    if (len < 30) return false;
    const uint32_t hsz = le32(d + 14);
    size_t w = 0, h = 0;
    unsigned bpp = 0;
    if (hsz == 12) {
        w = le16(d + 18);
        h = le16(d + 20);
        bpp = le16(d + 24);
    } else {
        const int32_t hh = static_cast<int32_t>(le32(d + 22));
        w = le32(d + 18);
        h = static_cast<size_t>(hh < 0 ? -static_cast<int64_t>(hh) : hh);
        bpp = le16(d + 28);
    }
    if (!w || !h || !bpp) return false;
    // 3 channels, 4 when the header can carry an alpha mask (stb: ma ? 4 : 3).
    const size_t target = (bpp == 24 || (bpp < 16 && hsz <= 40)) ? 3 : 4;
    m.add(w * h * target);
    size_t out = w * h * target;
    if (static_cast<size_t>(want) != target) {
        m.add(w * h * static_cast<size_t>(want));
        m.sub(out);
        out = w * h * static_cast<size_t>(want);
    }
    result = out;
    return true;
}
}  // namespace

DecodeMemory estimateDecodeMemory(const uint8_t* data, size_t len) {
    DecodeMemory need;
    int w = 0, h = 0, fileComp = 0;
    const ImageFormat format = data && len ? detectImageFormat(data, len) : ImageFormat::Unknown;
    if (format == ImageFormat::Unknown || !headerInfo(data, len, format, w, h, fileComp) || w <= 0 || h <= 0) return need;
    const int want = (fileComp == 2 || fileComp == 4) ? 2 : 1;   // as decodeImage asks for it
    HeapReplay m;
    size_t px = 0;
    bool ok = false;
    switch (format) {
        case ImageFormat::Png: ok = replayPng(data, len, want, m, px); break;
        case ImageFormat::Jpeg:
            if (tinyJpegReads(data, len)) {   // TJpgDec: its work area, then the picture it writes into
                m.add(kTinyJpegPool);
                m.add(static_cast<size_t>(w) * static_cast<size_t>(h));
                m.sub(kTinyJpegPool);
                static const int turns[9] = {0, 0, 0, 2, 2, 3, 1, 1, 3};
                if (turns[jpegOrientation(data, len)]) {
                    m.add(static_cast<size_t>(w) * static_cast<size_t>(h));
                    m.sub(static_cast<size_t>(w) * static_cast<size_t>(h));
                }
                need.peakBytes = m.peak;
                need.largestBlock = m.largest;
                return need;
            }
            m.add(sizeof(stbi__jpeg));   // the header probes' and stbi__jpeg_test's decoder state, given back at once
            m.sub(sizeof(stbi__jpeg));
            ok = replayJpeg(data, len, want, m, px);
            break;
        case ImageFormat::Bmp: ok = replayBmp(data, len, want, m, px); break;
        default: break;
    }
    if (!ok) return need;
    // decodeImage: the grey picture beside stb's result, then an orientation turn.
    const size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
    m.add(pixels);
    m.sub(px);
    if (format == ImageFormat::Jpeg) {
        static const int turns[9] = {0, 0, 0, 2, 2, 3, 1, 1, 3};
        if (turns[jpegOrientation(data, len)]) {
            m.add(pixels);
            m.sub(pixels);
        }
    }
    need.peakBytes = m.peak;
    need.largestBlock = m.largest;
    return need;
}

Status probeImage(const uint8_t* data, size_t len, const ResourceLimits& limits, ImageInfo& info) {
    if (!data || len == 0) return makeError(ErrorCode::InvalidArgument, "The image file is empty");
    if (len > limits.maxUploadBytes)
        return makeError(ErrorCode::TooLarge, "The image file is too large (limit " + std::to_string(limits.maxUploadBytes / 1024) + " KB)");
    info = ImageInfo();
    info.format = detectImageFormat(data, len);
    if (info.format == ImageFormat::Unknown)
        return makeError(ErrorCode::Unsupported, "Unsupported image format. Use PNG, JPEG or BMP");
    int w = 0, h = 0, comp = 0;
    if (!headerInfo(data, len, info.format, w, h, comp) || w <= 0 || h <= 0)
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

Status decodeImageRows(const uint8_t* data, size_t len, const ResourceLimits& limits, GrayRowSink& sink, ImageInfo* infoOut) {
    ImageInfo info;
    Status st = probeImage(data, len, limits, info);
    if (!st.ok()) return st;
    if (info.format != ImageFormat::Jpeg || info.orientation != 1 || std::max(info.width, info.height) > limits.maxNormalizedDim ||
        !tinyJpegReads(data, len))
        return makeError(ErrorCode::Unsupported, "The picture is decoded whole");
    std::unique_ptr<uint8_t[]> pool(new (std::nothrow) uint8_t[kTinyJpegPool]);
    if (!pool) return makeError(ErrorCode::OutOfMemory, "Not enough memory to decode the image");
    TinyJpegBands src{data, len, 0, &sink, nullptr, info.width, Status::Ok()};
    JDEC jd;
    JRESULT rc = jd_prepare(&jd, tinyJpegBandInput, pool.get(), kTinyJpegPool, &src);
    if (rc == JDR_FMT3 || rc == JDR_MEM1 || rc == JDR_MEM2) return makeError(ErrorCode::Unsupported, "The picture is decoded whole");
    if (rc != JDR_OK || jd.width != info.width || jd.height != info.height)
        return makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
    const size_t bandRows = static_cast<size_t>(jd.msy) * 8;
    std::unique_ptr<uint8_t[]> band(new (std::nothrow) uint8_t[static_cast<size_t>(info.width) * bandRows]);
    if (!band) return makeError(ErrorCode::OutOfMemory, "Not enough memory to decode the image");
    src.band = band.get();
    st = sink.begin(info.width, info.height);
    if (!st.ok()) return st;
    rc = jd_decomp(&jd, tinyJpegBandOutput, 0);
    if (!src.st.ok()) return src.st;
    if (rc != JDR_OK) return makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
    if (infoOut) *infoOut = info;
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
    (void)headerInfo(data, len, info.format, w, h, fileComp);
    const int want = (fileComp == 2 || fileComp == 4) ? 2 : 1;
    // Refused before anything is allocated when the decode cannot fit now.
    size_t freeBytes = 0, largestFree = 0;
    if (limits.heapNow && limits.heapNow(limits.heapNowCtx, freeBytes, largestFree)) {
        const DecodeMemory need = estimateDecodeMemory(data, len);
        if (need.peakBytes && (need.peakBytes + limits.decodeReserveBytes > freeBytes || need.largestBlock > largestFree))
            return makeError(ErrorCode::OutOfMemory, "Not enough memory to decode this picture now: it needs about " +
                                                         std::to_string((need.peakBytes + 1023) / 1024) + " KB, " +
                                                         std::to_string(freeBytes / 1024) + " KB are free (largest block " +
                                                         std::to_string(largestFree / 1024) + " KB)");
    }
    if (info.format == ImageFormat::Jpeg && tinyJpegReads(data, len)) {
        GrayImage img;
        if (decodeTinyJpeg(data, len, w, h, img, st)) {
            st = applyOrientation(img, info.orientation);
            if (!st.ok()) return st;
            out = std::move(img);
            if (infoOut) *infoOut = info;
            return Status::Ok();
        }
        if (st.code != ErrorCode::Unsupported) return st;
    }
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
