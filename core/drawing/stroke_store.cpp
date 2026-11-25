#include "drawing/stroke_store.h"

#include <cstring>

namespace sot {

namespace {
const size_t kHead = sizeof(uint32_t) + 2 * sizeof(Pt);   // count, first, last
}

void StrokeStore::begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes) {
    clear();
    fs_ = fs;
    scratch_ = scratchPath;
    memoryBytes_ = fs ? memoryBytes : static_cast<size_t>(-1);
}

void StrokeStore::clear() {
    if (spilled_ && fs_ && fs_->exists(scratch_)) fs_->remove(scratch_);
    std::string().swap(buf_);
    fileBytes_ = 0;
    count_ = 0;
    points_ = 0;
    spilled_ = false;
    status_ = Status::Ok();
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
    if (s.empty()) return true;
    const size_t bytes = kHead + s.size() * sizeof(Pt);
    if (bytes > 0xFFFFFFFFu - bytes || this->bytes() + bytes > 0xFFFFFFF0u) {
        status_ = makeError(ErrorCode::TooLarge, "The drawing has too many strokes to plan");
        return false;
    }
    // On storage the buffer is only a write buffer: it is emptied before it
    // would outgrow its allowance (one stroke larger than that passes through).
    if (fs_ && buf_.size() + bytes > memoryBytes_ && !flush()) return false;
    const uint32_t n = static_cast<uint32_t>(s.size());
    const size_t at = buf_.size();
    buf_.resize(at + bytes);
    char* p = &buf_[at];
    memcpy(p, &n, sizeof(n));
    memcpy(p + sizeof(n), &s.front(), sizeof(Pt));
    memcpy(p + sizeof(n) + sizeof(Pt), &s.back(), sizeof(Pt));
    memcpy(p + kHead, s.data(), s.size() * sizeof(Pt));
    count_++;
    points_ += n;
    return true;
}

Status StrokeStore::finish() {
    if (!status_.ok()) return status_;
    if (spilled_ && !flush()) return status_;
    if (spilled_) std::string().swap(buf_);
    return Status::Ok();
}

Status StrokeStore::open(Reader& r) const {
    r = Reader();
    if (!status_.ok()) return status_;
    if (spilled_) {
        r.in_ = fs_->openRead(scratch_);
        if (!r.in_) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
        r.end_ = fileBytes_;
    } else {
        r.mem_ = &buf_;
        r.end_ = buf_.size();
    }
    return Status::Ok();
}

bool StrokeStore::Reader::readAt(uint64_t pos, void* dst, size_t n) {
    if (failed_ || pos + n > end_) {
        failed_ = true;
        return false;
    }
    if (mem_) {
        memcpy(dst, mem_->data() + pos, n);
        return true;
    }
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
            if (!in_->seek(pos)) {
                failed_ = true;
                return false;
            }
            streamPos_ = pos;
        }
    }
    uint8_t* out = static_cast<uint8_t*>(dst);
    size_t done = 0;
    while (done < n) {
        const size_t got = in_->read(out + done, n - done);
        if (got == 0) {
            failed_ = true;
            return false;
        }
        done += got;
        streamPos_ += got;
    }
    return true;
}

bool StrokeStore::Reader::nextInfo(StrokeInfo& info) {
    if (failed_ || next_ >= end_) return false;
    char head[kHead];
    if (!readAt(next_, head, kHead)) return false;
    info.offset = static_cast<uint32_t>(next_);
    memcpy(&info.count, head, sizeof(uint32_t));
    memcpy(&info.first, head + sizeof(uint32_t), sizeof(Pt));
    memcpy(&info.last, head + sizeof(uint32_t) + sizeof(Pt), sizeof(Pt));
    const uint64_t size = kHead + static_cast<uint64_t>(info.count) * sizeof(Pt);
    if (info.count == 0 || next_ + size > end_) {
        failed_ = true;
        return false;
    }
    next_ += size;
    return true;
}

bool StrokeStore::Reader::load(const StrokeInfo& info, Stroke& out) {
    out.resize(info.count);
    return readAt(static_cast<uint64_t>(info.offset) + kHead, out.data(), static_cast<size_t>(info.count) * sizeof(Pt));
}

}  // namespace sot
