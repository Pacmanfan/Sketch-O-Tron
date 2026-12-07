#include "drawing/stroke_store.h"

#include <cmath>
#include <cstring>

#include "common/util.h"

namespace sot {

namespace {
const size_t kHeader = 16;
const size_t kSlack = 256;   // room for a record beyond the allowance of a spilling buffer

const Status kDamaged(ErrorCode::IoError, "The working file of the drawing could not be read");

size_t putVarint(uint8_t* out, uint32_t v) {
    size_t n = 0;
    while (v >= 0x80) {
        out[n++] = static_cast<uint8_t>(v | 0x80);
        v >>= 7;
    }
    out[n++] = static_cast<uint8_t>(v);
    return n;
}

uint32_t zig(int32_t v) { return (static_cast<uint32_t>(v) << 1) ^ static_cast<uint32_t>(v >> 31); }
int32_t unzig(uint32_t v) { return static_cast<int32_t>(v >> 1) ^ -static_cast<int32_t>(v & 1); }

int32_t quantize(float v) {
    const double q = std::nearbyint(static_cast<double>(v) * kStrokeIrScale);
    return static_cast<int32_t>(clampT(q, -1073741824.0, 1073741823.0));
}

void writeHeader(uint8_t* h, int w, int hgt, bool ordered) {
    memset(h, 0, kHeader);
    memcpy(h, "SOTS", 4);
    h[4] = kStrokeIrVersion;
    h[5] = ordered ? 1 : 0;
    h[6] = static_cast<uint8_t>(kStrokeIrShift);
    h[8] = static_cast<uint8_t>(w & 0xFF);
    h[9] = static_cast<uint8_t>((w >> 8) & 0xFF);
    h[10] = static_cast<uint8_t>(hgt & 0xFF);
    h[11] = static_cast<uint8_t>((hgt >> 8) & 0xFF);
}
}  // namespace

StrokeStore::StrokeStore() { clear(); }

void StrokeStore::begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes) {
    clear();
    fs_ = fs;
    scratch_ = scratchPath;
    memoryBytes_ = fs ? memoryBytes : static_cast<size_t>(-1);
    // A buffer that may spill is sized once, with room for a typical record
    // beyond the allowance: growing it by doubling would briefly hold three
    // times the allowance (old and new block) on a small heap.
    if (fs && memoryBytes <= 64u * 1024u) buf_.reserve(memoryBytes + kSlack);
}

void StrokeStore::clear() {
    if (spilled_ && fs_ && fs_->exists(scratch_)) fs_->remove(scratch_);
    std::string().swap(buf_);
    fileBytes_ = 0;
    endAt_ = 0;
    count_ = 0;
    points_ = 0;
    crc_ = 0;
    frameW_ = frameH_ = 0;
    ordered_ = false;
    spilled_ = false;
    finished_ = false;
    status_ = Status::Ok();
    uint8_t h[kHeader];
    writeHeader(h, 0, 0, false);
    buf_.assign(reinterpret_cast<const char*>(h), kHeader);
}

void StrokeStore::describe(int frameWidth, int frameHeight, bool ordered) {
    if (count_ != 0 || spilled_ || buf_.size() < kHeader) return;   // only before the first stroke
    frameW_ = clampT(frameWidth, 0, 0xFFFF);
    frameH_ = clampT(frameHeight, 0, 0xFFFF);
    ordered_ = ordered;
    writeHeader(reinterpret_cast<uint8_t*>(&buf_[0]), frameW_, frameH_, ordered_);
}

void StrokeStore::put(const uint8_t* p, size_t n) {
    buf_.append(reinterpret_cast<const char*>(p), n);
}

bool StrokeStore::flush() {
    if (buf_.empty()) return true;
    Status st = spilled_ ? fs_->appendFile(scratch_, buf_.data(), buf_.size()) : fs_->writeFile(scratch_, buf_.data(), buf_.size());
    if (!st.ok()) {
        status_ = st.code == ErrorCode::StorageFull
                      ? makeError(ErrorCode::StorageFull, "Storage is full: this drawing needs more working space than is free; delete jobs or artwork, or lower the detail")
                      : st;
        return false;
    }
    spilled_ = true;
    fileBytes_ += buf_.size();
    buf_.clear();
    return true;
}

bool StrokeStore::add(const Stroke& s) {
    if (!status_.ok()) return false;
    if (finished_) {
        status_ = makeError(ErrorCode::InvalidState, "A finished stroke store was written to");
        return false;
    }
    if (s.empty()) return true;
    // The checksum covers the header too: it is final once the first record is written.
    if (count_ == 0 && fileBytes_ == 0) crc_ = crc32(buf_.data(), kHeader, 0);
    const uint32_t n = static_cast<uint32_t>(s.size());
    // Worst case of the payload: 10 bytes a point (two 5-byte varints).
    const uint64_t worst = 40 + static_cast<uint64_t>(n) * 10;
    if (bytes() + worst > 0xFFFFFFF0u) {
        status_ = makeError(ErrorCode::TooLarge, "The drawing has too many strokes to plan");
        return false;
    }
    // The record goes out as it is made: the payload's length is counted in
    // a first pass, the head written, then the payload in pieces, and a
    // buffer on storage is written out whenever the next piece would outgrow
    // its room. Built whole in the buffer first (payload, then the head
    // before it), a stroke of 500 points made the buffer grow to twice its
    // size in one block, which a conversion on the device could not get
    // with the memory card mounted and a phone's page open
    // (REQ-CHAT-20261206-014). The bytes are the same in the same order.
    uint8_t tmp[24];
    const int32_t fx = quantize(s.front().x), fy = quantize(s.front().y);
    const int32_t lx = quantize(s.back().x), ly = quantize(s.back().y);
    int32_t px = fx, py = fy;
    uint32_t payload = 0;
    for (uint32_t i = 1; i + 1 < n; i++) {
        const int32_t x = quantize(s[i].x), y = quantize(s[i].y);
        payload += static_cast<uint32_t>(putVarint(tmp, zig(x - px)) + putVarint(tmp, zig(y - py)));
        px = x;
        py = y;
    }
    const auto write = [this](const uint8_t* p, size_t len) {
        if (fs_ && buf_.size() + len > memoryBytes_ + kSlack && !flush()) return false;
        crc_ = crc32(p, len, crc_);
        put(p, len);
        return true;
    };
    uint8_t hd[40];
    size_t k = putVarint(hd, n);
    k += putVarint(hd + k, payload);
    k += putVarint(hd + k, zig(fx));
    k += putVarint(hd + k, zig(fy));
    k += putVarint(hd + k, zig(lx));
    k += putVarint(hd + k, zig(ly));
    if (!write(hd, k)) return false;
    px = fx;
    py = fy;
    for (uint32_t i = 1; i + 1 < n; i++) {
        const int32_t x = quantize(s[i].x), y = quantize(s[i].y);
        size_t m = putVarint(tmp, zig(x - px));
        m += putVarint(tmp + m, zig(y - py));
        if (!write(tmp, m)) return false;
        px = x;
        py = y;
    }
    count_++;
    points_ += n;
    // On storage the buffer is only a write buffer: it is written out once
    // it holds more than its allowance (one record larger than that passes through).
    if (fs_ && buf_.size() > memoryBytes_ && !flush()) return false;
    return true;
}

Status StrokeStore::finish() {
    if (!status_.ok()) return status_;
    if (finished_) return Status::Ok();
    if (count_ == 0 && fileBytes_ == 0) crc_ = crc32(buf_.data(), kHeader, 0);
    endAt_ = bytes();
    const uint8_t marker = 0;
    put(&marker, 1);
    crc_ = crc32(&marker, 1, crc_);
    uint8_t c[4] = {static_cast<uint8_t>(crc_ & 0xFF), static_cast<uint8_t>((crc_ >> 8) & 0xFF), static_cast<uint8_t>((crc_ >> 16) & 0xFF),
                    static_cast<uint8_t>((crc_ >> 24) & 0xFF)};
    put(c, 4);
    if (spilled_ && !flush()) return status_;
    if (spilled_) std::string().swap(buf_);
    finished_ = true;
    return Status::Ok();
}

Status StrokeStore::open(Reader& r) const {
    r = Reader();
    if (!status_.ok()) return status_;
    if (!finished_) return makeError(ErrorCode::InvalidState, "The strokes of the drawing are not complete");
    if (spilled_) {
        r.in_ = fs_->openRead(scratch_);
        if (!r.in_) return kDamaged;
    } else {
        r.mem_ = &buf_;
    }
    r.end_ = endAt_;
    r.next_ = kHeader;
    return Status::Ok();
}

Status StrokeStore::verify() const {
    Reader r;
    Status st = open(r);
    if (!st.ok()) return st;
    const uint64_t total = endAt_ + 5;
    uint32_t crc = 0;
    uint8_t chunk[64];
    for (uint64_t pos = 0; pos < endAt_ + 1;) {
        const size_t n = static_cast<size_t>(std::min<uint64_t>(sizeof(chunk), endAt_ + 1 - pos));
        for (size_t i = 0; i < n; i++) {
            uint64_t p = pos + i;
            if (!r.byteAt(p, chunk[i])) return kDamaged;
        }
        crc = crc32(chunk, n, crc);
        pos += n;
    }
    uint8_t c[4];
    for (int i = 0; i < 4; i++) {
        uint64_t p = endAt_ + 1 + static_cast<uint64_t>(i);
        if (!r.byteAt(p, c[i])) return kDamaged;
    }
    const uint32_t stored = static_cast<uint32_t>(c[0]) | (static_cast<uint32_t>(c[1]) << 8) | (static_cast<uint32_t>(c[2]) << 16) |
                            (static_cast<uint32_t>(c[3]) << 24);
    if (stored != crc || total != bytes()) return makeError(ErrorCode::Corrupt, "The working file of the drawing is damaged");
    uint8_t h[kHeader];
    for (size_t i = 0; i < kHeader; i++) {
        uint64_t p = i;
        if (!r.byteAt(p, h[i])) return kDamaged;
    }
    if (memcmp(h, "SOTS", 4) != 0 || h[4] != kStrokeIrVersion || h[6] != kStrokeIrShift)
        return makeError(ErrorCode::Corrupt, "The working file of the drawing is damaged");
    StrokeInfo info;
    Stroke pts;
    uint32_t n = 0;
    while (r.nextInfo(info)) {
        if (!r.load(info, pts) || pts.size() != info.count) return kDamaged;
        n++;
    }
    if (r.failed() || n != count_) return makeError(ErrorCode::Corrupt, "The working file of the drawing is damaged");
    return Status::Ok();
}

bool StrokeStore::Reader::fill(uint64_t pos) {
    if (streamPos_ != pos) {
        // A short gap is read over: cheaper than a seek on flash.
        uint8_t skip[64];
        while (streamPos_ < pos && pos - streamPos_ <= 256) {
            const size_t want = static_cast<size_t>(std::min<uint64_t>(sizeof(skip), pos - streamPos_));
            const size_t got = in_->read(skip, want);
            if (got == 0) break;
            streamPos_ += got;
        }
        if (streamPos_ != pos) {
            if (!in_->seek(pos)) return false;
            streamPos_ = pos;
        }
    }
    const size_t got = in_->read(buf_, sizeof(buf_));
    if (got == 0) return false;
    bufPos_ = pos;
    bufLen_ = got;
    streamPos_ += got;
    return true;
}

bool StrokeStore::Reader::byteAt(uint64_t& pos, uint8_t& b) {
    if (failed_) return false;
    if (mem_) {
        if (pos >= mem_->size()) {
            failed_ = true;
            return false;
        }
        b = static_cast<uint8_t>((*mem_)[static_cast<size_t>(pos)]);
        pos++;
        return true;
    }
    if (pos < bufPos_ || pos >= bufPos_ + bufLen_) {
        if (!fill(pos)) {
            failed_ = true;
            return false;
        }
    }
    b = buf_[pos - bufPos_];
    pos++;
    return true;
}

bool StrokeStore::Reader::varint(uint64_t& pos, uint32_t& v) {
    v = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        uint8_t b;
        if (!byteAt(pos, b)) return false;
        v |= static_cast<uint32_t>(b & 0x7F) << shift;
        if (!(b & 0x80)) return true;
    }
    failed_ = true;   // over-long varint
    return false;
}

bool StrokeStore::Reader::zigzag(uint64_t& pos, int32_t& v) {
    uint32_t u;
    if (!varint(pos, u)) return false;
    v = unzig(u);
    return true;
}

bool StrokeStore::Reader::head(uint64_t pos, StrokeInfo& info, uint64_t& payload, uint32_t& payloadBytes, int32_t* firstRaw) {
    uint32_t n;
    if (!varint(pos, n)) return false;
    if (n == 0) return false;
    int32_t fx, fy, lx, ly;
    if (!varint(pos, payloadBytes) || !zigzag(pos, fx) || !zigzag(pos, fy) || !zigzag(pos, lx) || !zigzag(pos, ly)) return false;
    info.count = n;
    if (firstRaw) {
        firstRaw[0] = fx;
        firstRaw[1] = fy;
    }
    info.first = Pt(static_cast<float>(fx) / kStrokeIrScale, static_cast<float>(fy) / kStrokeIrScale);
    info.last = Pt(static_cast<float>(lx) / kStrokeIrScale, static_cast<float>(ly) / kStrokeIrScale);
    payload = pos;
    return true;
}

bool StrokeStore::Reader::nextInfo(StrokeInfo& info) {
    if (failed_ || next_ >= end_) {
        if (!failed_ && next_ != end_) failed_ = true;
        return false;
    }
    uint64_t payload = 0;
    uint32_t bytes = 0;
    if (!head(next_, info, payload, bytes)) {
        failed_ = true;
        return false;
    }
    if (payload + bytes > end_ || next_ > 0xFFFFFFFFu) {
        failed_ = true;
        return false;
    }
    info.offset = static_cast<uint32_t>(next_);
    next_ = payload + bytes;
    return true;
}

bool StrokeStore::Reader::loadAt(uint32_t offset, Stroke& out) {
    StrokeInfo h;
    uint64_t pos = 0;
    uint32_t bytes = 0;
    if (failed_ || offset < kHeader || offset >= end_ || !head(offset, h, pos, bytes)) {
        failed_ = true;
        return false;
    }
    h.offset = offset;
    return load(h, out);
}

void StrokeStore::Reader::rewind() {
    next_ = kHeader;
    failed_ = false;
}

bool StrokeStore::Reader::load(const StrokeInfo& info, Stroke& out) {
    StrokeInfo h;
    uint64_t pos = 0;
    uint32_t bytes = 0;
    int32_t raw[2] = {0, 0};
    if (!head(info.offset, h, pos, bytes, raw) || h.count != info.count) {
        failed_ = true;
        return false;
    }
    out.resize(h.count);
    out[0] = h.first;
    int32_t x = raw[0], y = raw[1];
    const uint64_t stop = pos + bytes;
    for (uint32_t i = 1; i + 1 < h.count; i++) {
        int32_t dx, dy;
        if (!zigzag(pos, dx) || !zigzag(pos, dy)) return false;
        x += dx;
        y += dy;
        out[i] = Pt(static_cast<float>(x) / kStrokeIrScale, static_cast<float>(y) / kStrokeIrScale);
    }
    if (pos != stop) {
        failed_ = true;
        return false;
    }
    if (h.count > 1) out[h.count - 1] = h.last;
    return true;
}

}  // namespace sot
