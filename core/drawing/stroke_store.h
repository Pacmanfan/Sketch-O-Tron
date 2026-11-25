// Sketch-O-Tron — strokes that do not have to fit in memory.
//
// A style can produce far more strokes than a small device can hold as
// std::vector objects (a dithered image traced into outlines is thousands
// of tiny polylines, each with its own heap block). A StrokeStore keeps
// them as one sequence of records instead: up to `memoryBytes` in a single
// buffer, beyond that in a scratch file on the storage filesystem, with only
// the write buffer left in memory. Points are stored exactly (no rounding),
// so a result does not depend on whether the store spilled.
//
// Record: point count (uint32), first point, last point, then the points.
// The planner reads the records in order, or — for a set whose strokes it
// may reorder — reads only the 20-byte heads into an index and fetches the
// points of one stroke at a time.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "common/status.h"
#include "drawing/geometry.h"
#include "storage/filesystem.h"

namespace sot {

struct StrokeInfo {
    uint32_t offset = 0;   // of the record in the store
    uint32_t count = 0;    // points
    Pt first, last;
};

class StrokeStore {
public:
    StrokeStore() = default;
    ~StrokeStore() { clear(); }
    StrokeStore(const StrokeStore&) = delete;
    StrokeStore& operator=(const StrokeStore&) = delete;

    // Empties the store and sets where it continues when it outgrows
    // `memoryBytes`. Without a filesystem everything stays in memory.
    void begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes);
    // Releases the memory and removes the scratch file.
    void clear();

    // Appends a stroke (an empty one is ignored). False after a failure.
    bool add(const Stroke& s);
    // Writes out what is still buffered. Call once after the last stroke.
    Status finish();
    Status failure() const { return status_; }

    uint32_t count() const { return count_; }
    uint64_t points() const { return points_; }
    uint64_t bytes() const { return fileBytes_ + buf_.size(); }
    bool empty() const { return count_ == 0; }
    bool onStorage() const { return spilled_; }

    class Reader {
    public:
        // The head of the next record, without its points. False at the end.
        bool nextInfo(StrokeInfo& info);
        // The points of a record found by nextInfo().
        bool load(const StrokeInfo& info, Stroke& out);
        // The next stroke in order.
        bool next(Stroke& out) {
            StrokeInfo i;
            return nextInfo(i) && load(i, out);
        }
        bool failed() const { return failed_; }

    private:
        friend class StrokeStore;
        bool readAt(uint64_t pos, void* dst, size_t n);
        const std::string* mem_ = nullptr;
        std::unique_ptr<IReadStream> in_;
        uint64_t streamPos_ = 0;   // where the stream stands
        uint64_t next_ = 0;        // start of the next record
        uint64_t end_ = 0;
        bool failed_ = false;
    };
    // The store must have been finished and must outlive the reader.
    Status open(Reader& r) const;

private:
    bool flush();
    IFileSystem* fs_ = nullptr;
    std::string scratch_;
    size_t memoryBytes_ = static_cast<size_t>(-1);
    std::string buf_;          // the records (in memory) or the write buffer (on storage)
    uint64_t fileBytes_ = 0;
    uint32_t count_ = 0;
    uint64_t points_ = 0;
    bool spilled_ = false;
    Status status_;
};

}  // namespace sot
