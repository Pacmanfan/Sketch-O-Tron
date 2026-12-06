#include "image/image.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "common/arena.h"
#include "common/util.h"

namespace sot {

ResourceLimits ResourceLimits::desktop() {
    ResourceLimits l;
    l.maxUploadBytes = 16u * 1024u * 1024u;
    l.maxSourceDim = 8192;
    l.maxSourcePixels = 40u * 1000u * 1000u;
    l.maxNormalizedDim = 320;
    l.maxWorkingWidth = 280;
    l.maxPathPoints = 400000;
    l.maxMarkPoints = 400000;
    l.pathMemoryBytes = 64u * 1024u * 1024u;   // a desktop keeps the path in memory
    l.maxJobBytes = 2u * 1024u * 1024u;
    l.maxSvgShapePoints = 1000000;
    l.compactPreviews = false;
    l.lowMemoryThreshold = 0;
    l.lowMemoryWorkingWidth = 0;
    l.workMemoryBytes = static_cast<size_t>(-1);
    l.strokeMemoryBytes = static_cast<size_t>(-1);
    return l;
}

ResourceLimits ResourceLimits::embedded() {
    ResourceLimits l;
    // The stored artwork is at most 160 pixels on its long side, so a larger
    // source only costs memory: decoding 320 x 240 needed about 154 KB, more
    // than is free with the access point on (REQ-CHAT-20261205-005). The
    // browser reduces pictures to these limits before the upload.
    l.maxUploadBytes = 64u * 1024u;
    l.maxSourceDim = 160;
    l.maxSourcePixels = 160u * 160u;
    l.maxNormalizedDim = 160;   // stored artwork is no larger than the widest working image
    l.maxWorkingWidth = 160;
    // The path itself goes to a scratch file, so its length is bounded by
    // free storage; this is only the bound of the job format.
    l.maxPathPoints = 4000000;
    l.maxMarkPoints = 20000;
    // Without a platform figure (tests): what is free at the strokes stage
    // with the access point running. The device supplies the live value.
    l.workMemoryBytes = 24u * 1024u;
    l.strokeMemoryBytes = 2048;
    // The path goes to the scratch file from its first point, through a
    // 2 KB write buffer that lives only while it is planned: the path stays
    // in the workspace between conversions, and any buffer of it left on the
    // heap split the block the next conversion and the memory card need
    // (REQ-CHAT-20261205-017).
    l.pathMemoryBytes = 0;
    l.maxJobBytes = 48u * 1024u;
    // 8 KB of points (16 KB while the vector grows); the gallery's SVGs keep
    // every shape under 500 points (tools/vectorize).
    l.maxSvgShapePoints = 1024;
    l.compactPreviews = true;
    // A line drawing at Tier 1: its canvas (17 KB) and the route's arrays
    // (at most 40 KB, docs/audits/line-drawing-on-device.md section 7.2), or
    // the canvas, the mask and the picture they are made from at 160 px.
    l.scratchArenaBytes = 64u * 1024u;
    // With the Wi-Fi access point running about 70 KB less heap is free.
    l.lowMemoryThreshold = 110u * 1024u;
    l.lowMemoryWorkingWidth = 112;
    // A decode is refused unless this much heap stays free beside it (the
    // firmware sets heapNow; REQ-CHAT-20261205-018 step 2.3).
    l.decodeReserveBytes = 8u * 1024u;
    return l;
}

GrayImage::GrayImage(const GrayImage& o) { *this = o; }
GrayImage::GrayImage(GrayImage&& o) noexcept : w_(o.w_), h_(o.h_), px_(o.px_) {
    o.px_ = nullptr;
    o.w_ = o.h_ = 0;
}
GrayImage& GrayImage::operator=(const GrayImage& o) {
    if (this == &o) return *this;
    clear();
    if (o.px_ && create(o.w_, o.h_)) memcpy(px_, o.px_, o.size());
    return *this;
}
GrayImage& GrayImage::operator=(GrayImage&& o) noexcept {
    if (this == &o) return *this;
    clear();
    w_ = o.w_;
    h_ = o.h_;
    px_ = o.px_;
    o.px_ = nullptr;
    o.w_ = o.h_ = 0;
    return *this;
}
GrayImage::~GrayImage() { clear(); }

bool GrayImage::create(int w, int h, uint8_t fill) {
    clear();
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return false;
    size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    px_ = static_cast<uint8_t*>(scratchAllocate(n));   // the scratch arena when this thread holds one (common/arena.h)
    if (!px_) return false;
    memset(px_, fill, n);
    w_ = w;
    h_ = h;
    return true;
}

void GrayImage::clear() {
    scratchFree(px_);
    px_ = nullptr;
    w_ = h_ = 0;
}

float GrayImage::sample(float x, float y) const {
    if (!px_) return 255.0f;
    x = clampT(x, 0.0f, static_cast<float>(w_ - 1));
    y = clampT(y, 0.0f, static_cast<float>(h_ - 1));
    int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    int x1 = x0 + 1 < w_ ? x0 + 1 : x0, y1 = y0 + 1 < h_ ? y0 + 1 : y0;
    float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    float a = static_cast<float>(at(x0, y0)) * (1 - fx) + static_cast<float>(at(x1, y0)) * fx;
    float b = static_cast<float>(at(x0, y1)) * (1 - fx) + static_cast<float>(at(x1, y1)) * fx;
    return a * (1 - fy) + b * fy;
}

bool GrayImage::operator==(const GrayImage& o) const {
    if (w_ != o.w_ || h_ != o.h_) return false;
    if (!px_ || !o.px_) return px_ == o.px_;
    return memcmp(px_, o.px_, size()) == 0;
}

Status resizeImage(const GrayImage& src, int w, int h, GrayImage& out) {
    if (src.empty() || w <= 0 || h <= 0) return makeError(ErrorCode::InvalidArgument, "Invalid resize");
    GrayImage dst;
    if (!dst.create(w, h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to resize the image");
    const double sx = static_cast<double>(src.width()) / w, sy = static_cast<double>(src.height()) / h;
    for (int y = 0; y < h; y++) {
        double y0 = y * sy, y1 = (y + 1) * sy;
        int iy0 = static_cast<int>(y0), iy1 = static_cast<int>(std::ceil(y1));
        if (iy1 > src.height()) iy1 = src.height();
        if (iy1 <= iy0) iy1 = iy0 + 1;
        for (int x = 0; x < w; x++) {
            double x0 = x * sx, x1 = (x + 1) * sx;
            int ix0 = static_cast<int>(x0), ix1 = static_cast<int>(std::ceil(x1));
            if (ix1 > src.width()) ix1 = src.width();
            if (ix1 <= ix0) ix1 = ix0 + 1;
            double sum = 0, wsum = 0;
            for (int yy = iy0; yy < iy1; yy++) {
                double wy = std::min<double>(yy + 1, y1) - std::max<double>(yy, y0);
                if (wy <= 0) wy = 1e-6;
                for (int xx = ix0; xx < ix1; xx++) {
                    double wx = std::min<double>(xx + 1, x1) - std::max<double>(xx, x0);
                    if (wx <= 0) wx = 1e-6;
                    sum += src.at(std::min(xx, src.width() - 1), std::min(yy, src.height() - 1)) * wx * wy;
                    wsum += wx * wy;
                }
            }
            dst.at(x, y) = static_cast<uint8_t>(clampT(static_cast<int>(sum / wsum + 0.5), 0, 255));
        }
    }
    out = std::move(dst);
    return Status::Ok();
}

// The source rows (columns) output row (column) i takes, as resizeImage() has them.
void RowResizer::span(int i, double scale, int limit, int& from, int& to) const {
    const double a = i * scale, b = (i + 1) * scale;
    from = static_cast<int>(a);
    to = static_cast<int>(std::ceil(b));
    if (to > limit) to = limit;
    if (to <= from) to = from + 1;
}

bool RowResizer::begin(int srcW, int srcH, GrayImage& out, int ox, int oy, int outW, int outH) {
    if (srcW <= 0 || srcH <= 0 || outW <= 0 || outH <= 0 || ox < 0 || oy < 0 || ox + outW > out.width() || oy + outH > out.height()) return false;
    out_ = &out;
    srcW_ = srcW;
    srcH_ = srcH;
    ox_ = ox;
    oy_ = oy;
    w_ = outW;
    h_ = outH;
    sx_ = static_cast<double>(srcW) / outW;
    sy_ = static_cast<double>(srcH) / outH;
    next_ = 0;
    firstOpen_ = 0;
    // A source row is taken by at most 2 output rows when reducing, by at
    // most ceil(1 / scale) + 1 when enlarging.
    slots_ = std::min(outH, sy_ >= 1 ? 3 : static_cast<int>(std::ceil(1.0 / sy_)) + 2);
    acc_.reset(new (std::nothrow) Acc[static_cast<size_t>(slots_) * static_cast<size_t>(outW)]);
    return acc_ != nullptr;
}

void RowResizer::addRow(const uint8_t* row) {
    const int yy = next_++;
    if (!acc_ || yy >= srcH_) return;
    for (int y = firstOpen_; y < h_; y++) {
        int iy0 = 0, iy1 = 0;
        span(y, sy_, srcH_, iy0, iy1);
        if (iy0 > yy) break;
        if (iy1 <= yy) continue;
        Acc* a = &acc_[static_cast<size_t>(y % slots_) * static_cast<size_t>(w_)];
        if (iy0 == yy)
            for (int x = 0; x < w_; x++) a[x] = Acc{0, 0};
        // The sums of resizeImage(), term for term.
        const double y0 = y * sy_, y1 = (y + 1) * sy_;
        double wy = std::min<double>(yy + 1, y1) - std::max<double>(yy, y0);
        if (wy <= 0) wy = 1e-6;
        for (int x = 0; x < w_; x++) {
            const double x0 = x * sx_, x1 = (x + 1) * sx_;
            int ix0 = 0, ix1 = 0;
            span(x, sx_, srcW_, ix0, ix1);
            for (int xx = ix0; xx < ix1; xx++) {
                double wx = std::min<double>(xx + 1, x1) - std::max<double>(xx, x0);
                if (wx <= 0) wx = 1e-6;
                a[x].sum += row[std::min(xx, srcW_ - 1)] * wx * wy;
                a[x].wsum += wx * wy;
            }
        }
        if (iy1 - 1 == yy && y == firstOpen_) {
            uint8_t* dst = &out_->at(ox_, oy_ + y);
            for (int x = 0; x < w_; x++) dst[x] = static_cast<uint8_t>(clampT(static_cast<int>(a[x].sum / a[x].wsum + 0.5), 0, 255));
            firstOpen_ = y + 1;
        }
    }
}

Status rotateImage(const GrayImage& src, int quarterTurns, GrayImage& out) {
    if (src.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    int q = ((quarterTurns % 4) + 4) % 4;
    const int w = src.width(), h = src.height();
    GrayImage dst;
    if (!dst.create(q % 2 ? h : w, q % 2 ? w : h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to rotate the image");
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t v = src.at(x, y);
            switch (q) {
                case 0: dst.at(x, y) = v; break;
                case 1: dst.at(h - 1 - y, x) = v; break;
                case 2: dst.at(w - 1 - x, h - 1 - y) = v; break;
                default: dst.at(y, w - 1 - x) = v; break;
            }
        }
    }
    out = std::move(dst);
    return Status::Ok();
}

Status cropImage(const GrayImage& src, int x, int y, int w, int h, GrayImage& out) {
    if (src.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    x = clampT(x, 0, src.width() - 1);
    y = clampT(y, 0, src.height() - 1);
    w = clampT(w, 1, src.width() - x);
    h = clampT(h, 1, src.height() - y);
    GrayImage dst;
    if (!dst.create(w, h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to crop the image");
    for (int yy = 0; yy < h; yy++) memcpy(&dst.at(0, yy), src.data() + static_cast<size_t>(y + yy) * static_cast<size_t>(src.width()) + static_cast<size_t>(x), static_cast<size_t>(w));
    out = std::move(dst);
    return Status::Ok();
}

Status fitWithin(const GrayImage& src, int maxDim, GrayImage& out) {
    if (src.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    int longSide = std::max(src.width(), src.height());
    if (longSide <= maxDim) {
        GrayImage copy(src);
        if (copy.empty()) return makeError(ErrorCode::OutOfMemory, "Not enough memory to copy the image");
        out = std::move(copy);
        return Status::Ok();
    }
    int w = std::max(1, static_cast<int>(std::lround(static_cast<double>(src.width()) * maxDim / longSide)));
    int h = std::max(1, static_cast<int>(std::lround(static_cast<double>(src.height()) * maxDim / longSide)));
    return resizeImage(src, w, h, out);
}

std::string encodeGray(const GrayImage& img) {
    std::string out;
    if (img.empty()) return out;
    out.reserve(img.size() + 12);
    out += "SOTG";
    out += static_cast<char>(img.width() & 0xFF);
    out += static_cast<char>((img.width() >> 8) & 0xFF);
    out += static_cast<char>(img.height() & 0xFF);
    out += static_cast<char>((img.height() >> 8) & 0xFF);
    out.append(reinterpret_cast<const char*>(img.data()), img.size());
    uint32_t c = crc32(out.data(), out.size());
    for (int i = 0; i < 4; i++) out += static_cast<char>((c >> (8 * i)) & 0xFF);
    return out;
}

void grayFileFraming(const GrayImage& img, uint8_t header[8], uint8_t trailer[4]) {
    memcpy(header, "SOTG", 4);
    header[4] = static_cast<uint8_t>(img.width() & 0xFF);
    header[5] = static_cast<uint8_t>((img.width() >> 8) & 0xFF);
    header[6] = static_cast<uint8_t>(img.height() & 0xFF);
    header[7] = static_cast<uint8_t>((img.height() >> 8) & 0xFF);
    uint32_t c = crc32(img.data(), img.size(), crc32(header, 8));
    for (int i = 0; i < 4; i++) trailer[i] = static_cast<uint8_t>((c >> (8 * i)) & 0xFF);
}

Status decodeGray(const std::string& data, GrayImage& out) {
    if (data.size() < 12 || data.compare(0, 4, "SOTG") != 0) return makeError(ErrorCode::Corrupt, "Not a stored image");
    const uint8_t* p = reinterpret_cast<const uint8_t*>(data.data());
    int w = p[4] | (p[5] << 8), h = p[6] | (p[7] << 8);
    size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (w <= 0 || h <= 0 || data.size() != n + 12) return makeError(ErrorCode::Corrupt, "Stored image has a wrong size");
    uint32_t c = 0;
    for (int i = 0; i < 4; i++) c |= static_cast<uint32_t>(p[8 + n + static_cast<size_t>(i)]) << (8 * i);
    if (crc32(p, 8 + n) != c) return makeError(ErrorCode::Corrupt, "Stored image checksum mismatch");
    GrayImage img;
    if (!img.create(w, h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    memcpy(img.data(), p + 8, n);
    out = std::move(img);
    return Status::Ok();
}

std::string encodeBmp(const GrayImage& img) {
    std::string out;
    if (img.empty()) return out;
    const int w = img.width(), h = img.height();
    const int stride = (w + 3) & ~3;
    const uint32_t dataOffset = 14 + 40 + 256 * 4;
    const uint32_t fileSize = dataOffset + static_cast<uint32_t>(stride) * static_cast<uint32_t>(h);
    out.resize(fileSize, '\0');
    uint8_t* p = reinterpret_cast<uint8_t*>(&out[0]);
    auto put32 = [&](size_t off, uint32_t v) { for (int i = 0; i < 4; i++) p[off + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i)); };
    auto put16 = [&](size_t off, uint32_t v) { p[off] = static_cast<uint8_t>(v); p[off + 1] = static_cast<uint8_t>(v >> 8); };
    p[0] = 'B'; p[1] = 'M';
    put32(2, fileSize);
    put32(10, dataOffset);
    put32(14, 40);
    put32(18, static_cast<uint32_t>(w));
    put32(22, static_cast<uint32_t>(h));
    put16(26, 1);
    put16(28, 8);
    put32(34, static_cast<uint32_t>(stride) * static_cast<uint32_t>(h));
    put32(46, 256);
    for (uint32_t i = 0; i < 256; i++) put32(54 + i * 4, i | (i << 8) | (i << 16));
    for (int y = 0; y < h; y++)   // BMP rows are bottom-up
        memcpy(p + dataOffset + static_cast<size_t>(h - 1 - y) * static_cast<size_t>(stride), &img.data()[static_cast<size_t>(y) * static_cast<size_t>(w)], static_cast<size_t>(w));
    return out;
}

std::string encodePreviewBmp(const GrayImage& img, bool compact) {
    std::string out;
    if (img.empty()) return out;
    bool binary = true;
    for (size_t i = 0, n = img.size(); i < n && binary; i++) binary = img.data()[i] == 0 || img.data()[i] == 255;
    if (!binary && !compact) return encodeBmp(img);
    const int bits = binary ? 1 : 4, colours = binary ? 2 : 16;
    const int w = img.width(), h = img.height();
    const int stride = ((w * bits + 31) / 32) * 4;
    const uint32_t dataOffset = 14 + 40 + static_cast<uint32_t>(colours) * 4;
    const uint32_t fileSize = dataOffset + static_cast<uint32_t>(stride) * static_cast<uint32_t>(h);
    out.resize(fileSize, '\0');
    uint8_t* p = reinterpret_cast<uint8_t*>(&out[0]);
    auto put32 = [&](size_t off, uint32_t v) { for (int i = 0; i < 4; i++) p[off + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i)); };
    p[0] = 'B'; p[1] = 'M';
    put32(2, fileSize);
    put32(10, dataOffset);
    put32(14, 40);
    put32(18, static_cast<uint32_t>(w));
    put32(22, static_cast<uint32_t>(h));
    p[26] = 1;
    p[28] = static_cast<uint8_t>(bits);
    put32(34, static_cast<uint32_t>(stride) * static_cast<uint32_t>(h));
    put32(46, static_cast<uint32_t>(colours));
    for (int i = 0; i < colours; i++) {
        uint32_t v = static_cast<uint32_t>(i * 255 / (colours - 1));
        put32(54 + static_cast<size_t>(i) * 4, v | (v << 8) | (v << 16));
    }
    for (int y = 0; y < h; y++) {   // BMP rows are bottom-up
        uint8_t* row = p + dataOffset + static_cast<size_t>(h - 1 - y) * static_cast<size_t>(stride);
        for (int x = 0; x < w; x++) {
            const uint8_t v = img.at(x, y);
            if (binary) {
                if (v) row[x >> 3] = static_cast<uint8_t>(row[x >> 3] | (0x80 >> (x & 7)));
            } else {
                const uint8_t level = static_cast<uint8_t>((v * 15 + 127) / 255);
                row[x >> 1] = static_cast<uint8_t>(row[x >> 1] | ((x & 1) ? level : (level << 4)));
            }
        }
    }
    return out;
}

uint32_t imageChecksum(const GrayImage& img) {
    if (img.empty()) return 0;
    uint32_t dims[2] = {static_cast<uint32_t>(img.width()), static_cast<uint32_t>(img.height())};
    return crc32(img.data(), img.size(), crc32(dims, sizeof(dims)));
}

}  // namespace sot
