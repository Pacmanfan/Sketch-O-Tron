#include "jobs/path_store.h"

#include <cstring>

#include "common/util.h"
#include "drawing/planner.h"

namespace sot {

namespace {
// Bytes collected before they are appended to the scratch file. Small on
// purpose: this buffer is the only memory a long path costs.
const size_t kWriteChunk = 2048;

// The messages of a path that does not fit the storage, each built in a
// function of its own: PathStore::add() is called for every point from the
// deepest place of a conversion (below the planner and the route), and on the
// device each write below it goes through the file system on the same stack;
// the strings these messages are put together from are kept out of its frame
// (REQ-CHAT-20261206-009).
SOT_NOINLINE Status noStorageForPath(uint64_t storageBytes) {
    return makeError(ErrorCode::StorageFull, "Not enough free storage for this drawing path (" + formatBytes(storageBytes) +
                                                 " available for it); delete artwork or jobs, or lower the detail");
}
SOT_NOINLINE Status pathOutgrewStorage(uint64_t storageBytes, uint32_t points) {
    return makeError(ErrorCode::StorageFull, "The drawing path does not fit in the free storage (" + formatBytes(storageBytes) + " available for it, " +
                                                 std::to_string(points) + " points so far); delete artwork or jobs, or lower the detail");
}
}

PathStore& PathStore::operator=(PathStore&& o) noexcept {
    if (this == &o) return *this;
    clear();
    fs_ = o.fs_;
    std::memcpy(scratch_, o.scratch_, sizeof scratch_);
    memoryBytes_ = o.memoryBytes_;
    storageBytes_ = o.storageBytes_;
    buf_ = std::move(o.buf_);
    fileBytes_ = o.fileBytes_;
    points_ = o.points_;
    last_ = o.last_;
    spilled_ = o.spilled_;
    status_ = o.status_;
    // The scratch file now belongs to this object.
    o.buf_.clear();
    o.fileBytes_ = 0;
    o.points_ = 0;
    o.spilled_ = false;
    o.status_ = Status::Ok();
    return *this;
}

void PathStore::begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes, uint64_t storageBytes) {
    clear();
    fs_ = fs;
    scratch_[0] = '\0';
    if (scratchPath.size() > kScratchNameMax) {
        fs_ = nullptr;
        status_ = makeError(ErrorCode::InvalidArgument, "Scratch path too long: " + scratchPath);
        return;
    }
    std::memcpy(scratch_, scratchPath.c_str(), scratchPath.size() + 1);
    memoryBytes_ = fs ? memoryBytes : static_cast<size_t>(-1);
    storageBytes_ = storageBytes;
    // One block of the allowance at once: a string that grows doubles past
    // it (8 KB became a 15 KB block while the 7.5 KB one was still held, on
    // a heap that had neither to spare, REQ-CHAT-20261205-017).
    if (fs && memoryBytes <= 64u * 1024u) buf_.reserve(memoryBytes + 16);
}

void PathStore::clear() {
    if (spilled_ && fs_) fs_->remove(scratch_);
    std::string().swap(buf_);
    fileBytes_ = 0;
    points_ = 0;
    last_ = IPt(0, 0);
    spilled_ = false;
    status_ = Status::Ok();
}

bool PathStore::add(const IPt& p) {
    if (!status_.ok()) return false;
    appendPathPoint(buf_, last_, p);
    last_ = p;
    points_++;
    if (!spilled_) {
        if (buf_.size() <= memoryBytes_) return true;
        // Too long for memory: continue in the scratch file.
        if (buf_.size() > storageBytes_) {
            status_ = noStorageForPath(storageBytes_);
            return false;
        }
        status_ = fs_->writeFile(scratch_, buf_.data(), buf_.size());
        spilled_ = true;   // the file may exist even after a failed write
        if (!status_.ok()) return false;
        fileBytes_ = buf_.size();
        std::string().swap(buf_);
        buf_.reserve(kWriteChunk + 16);   // from here on only a write buffer of exactly one chunk
        return true;
    }
    if (buf_.size() < kWriteChunk) return true;
    if (fileBytes_ + buf_.size() > storageBytes_) {
        status_ = pathOutgrewStorage(storageBytes_, points_);
        return false;
    }
    status_ = fs_->appendFile(scratch_, buf_.data(), buf_.size());
    if (!status_.ok()) return false;
    fileBytes_ += buf_.size();
    buf_.clear();
    return true;
}

Status PathStore::finish() {
    if (!status_.ok()) return status_;
    if (spilled_ && !buf_.empty()) {
        status_ = fs_->appendFile(scratch_, buf_.data(), buf_.size());
        if (!status_.ok()) return status_;
        fileBytes_ += buf_.size();
        std::string().swap(buf_);
    } else if (!spilled_ && !fs_) {
        buf_.shrink_to_fit();
    }
    // With a scratch file (the device) the in-memory path keeps the buffer
    // begin() took before the conversion's large blocks: a smaller copy made
    // now would land among them and stay there, splitting the heap
    // (REQ-CHAT-20261205-017).
    return Status::Ok();
}

std::unique_ptr<IReadStream> PathStore::openBytes() const {
    if (!spilled_) return std::unique_ptr<IReadStream>(new StringReadStream(buf_));
    // Points still in the write buffer are not readable: finish() first.
    return fs_ ? fs_->openRead(scratch_) : nullptr;
}

JobLayout PathStore::layout() const {
    JobLayout l;
    l.pathOffset = 0;
    l.pathBytes = static_cast<uint32_t>(bytes());
    l.pointCount = points_;
    return l;
}

Status PathStore::open(Reader& r) const {
    r.in_ = openBytes();
    if (!r.in_ || r.in_->size() != bytes()) {
        r.in_.reset();
        return makeError(ErrorCode::IoError, "The drawing path could not be read back");
    }
    return r.reader_.open(*r.in_, layout());
}

Status PathStore::toVector(std::vector<IPt>& out) const {
    out.clear();
    if (empty()) return Status::Ok();
    Reader r;
    Status st = open(r);
    if (!st.ok()) return st;
    out.reserve(points_);
    IPt p;
    while (r.next(p)) out.push_back(p);
    if (out.size() != points_) return makeError(ErrorCode::Corrupt, "The drawing path could not be read back completely");
    return Status::Ok();
}

Status PathStore::render(int drawWidth, int drawHeight, GrayImage& out) const {
    if (points_ < 2) return Status::Ok();
    Reader r;
    Status st = open(r);
    if (!st.ok()) return st;
    IPt p, prev;
    bool have = false;
    while (r.next(p)) {
        if (have) renderSegment(prev, p, drawWidth, drawHeight, out);
        prev = p;
        have = true;
    }
    return r.failed() ? makeError(ErrorCode::Corrupt, "The drawing path could not be read back completely") : Status::Ok();
}

}  // namespace sot
