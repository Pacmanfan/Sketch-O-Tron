// Sketch-O-Tron — strokes that do not have to fit in memory: the stroke IR.
//
// A style can produce far more strokes than a small device can hold as
// std::vector objects (a dithered image traced into outlines is thousands
// of tiny polylines, each with its own heap block). A StrokeStore keeps
// them as one sequence of compact records instead: up to `memoryBytes` in a
// single buffer, beyond that in a scratch file on the storage filesystem,
// with only the write buffer left in memory.
//
// Stroke IR v1 (ADR-000216, docs/IMAGE_PROCESSING.md section 11). The bytes
// are the same in memory and on storage, so a result never depends on
// whether the store spilled:
//
//   header   "SOTS", u8 version (1), u8 flags (bit 0: ordered), u8 scale
//            shift (3: coordinates in 1/8 working pixel), u8 0,
//            u16 frame width, u16 frame height (working pixels, 0 = not
//            given), u32 0                                       (16 bytes)
//   record   varint n (points, >= 1), varint payload bytes,
//            first point and last point (zig-zag varints x, y),
//            payload: the points 2 .. n-1 as zig-zag varint deltas from
//            the point before
//   end      varint 0, then u32 CRC-32 of every byte before it
//
// Points are rounded to 1/8 working pixel when they are added. The planner
// reads the records in order, or — for a set whose strokes it may reorder —
// reads only the record heads (count, first, last) into an index and
// fetches the points of one stroke at a time.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "common/status.h"
#include "drawing/geometry.h"
#include "storage/filesystem.h"

namespace sot {

constexpr uint8_t kStrokeIrVersion = 1;
constexpr int kStrokeIrShift = 3;                       // 1/8 working pixel
constexpr float kStrokeIrScale = 1 << kStrokeIrShift;

// A coordinate as the IR stores it (nearest 1/8 pixel).
inline float strokeIrRound(float v) { return std::nearbyint(v * kStrokeIrScale) / kStrokeIrScale; }

struct StrokeInfo {
    uint32_t offset = 0;   // of the record in the store
    uint32_t count = 0;    // points
    Pt first, last;
};

class StrokeStore {
public:
    StrokeStore();
    ~StrokeStore() { clear(); }
    StrokeStore(const StrokeStore&) = delete;
    StrokeStore& operator=(const StrokeStore&) = delete;

    // Empties the store and sets where it continues when it outgrows
    // `memoryBytes`. Without a filesystem everything stays in memory.
    void begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes);
    // Records the working frame and whether the strokes are in drawing
    // order, in the header. Call before the first stroke.
    void describe(int frameWidth, int frameHeight, bool ordered);
    // Releases the memory and removes the scratch file.
    void clear();

    // Appends a stroke (an empty one is ignored). False after a failure.
    bool add(const Stroke& s);
    // Writes the end record and what is still buffered. Call once after the
    // last stroke; a store is read only when it has been finished.
    Status finish();
    Status failure() const { return status_; }

    uint32_t count() const { return count_; }
    uint64_t points() const { return points_; }
    uint64_t bytes() const { return fileBytes_ + buf_.size(); }
    // The room of the buffer now (the records in memory, or the write buffer
    // on storage, which is sized once and never grows: a stroke's record
    // goes out in pieces).
    size_t bufferCapacity() const { return buf_.capacity(); }
    bool empty() const { return count_ == 0; }
    bool onStorage() const { return spilled_; }
    bool finished() const { return finished_; }
    int frameWidth() const { return frameW_; }
    int frameHeight() const { return frameH_; }
    bool ordered() const { return ordered_; }

    class Reader {
    public:
        // The head of the next record, without its points. False at the end
        // (and when the store is damaged: failed()).
        bool nextInfo(StrokeInfo& info);
        // The points of a record found by nextInfo().
        bool load(const StrokeInfo& info, Stroke& out);
        // The next stroke in order.
        bool next(Stroke& out) {
            StrokeInfo i;
            return nextInfo(i) && load(i, out);
        }
        // The points of the record at `offset` (an offset nextInfo() gave).
        bool loadAt(uint32_t offset, Stroke& out);
        // Back to the first record (a new pass over the heads).
        void rewind();
        bool failed() const { return failed_; }

    private:
        friend class StrokeStore;
        bool fill(uint64_t pos);
        bool byteAt(uint64_t& pos, uint8_t& b);
        bool varint(uint64_t& pos, uint32_t& v);
        bool zigzag(uint64_t& pos, int32_t& v);
        bool head(uint64_t pos, StrokeInfo& info, uint64_t& payload, uint32_t& payloadBytes, int32_t* firstRaw = nullptr);
        const std::string* mem_ = nullptr;
        std::unique_ptr<IReadStream> in_;
        uint64_t streamPos_ = 0;   // where the stream stands
        uint8_t buf_[96];          // a window of the file
        uint64_t bufPos_ = 0;
        size_t bufLen_ = 0;
        uint64_t next_ = 0;        // start of the next record
        uint64_t end_ = 0;         // where the end record starts
        bool failed_ = false;
    };
    // The store must have been finished and must outlive the reader.
    Status open(Reader& r) const;
    // Reads the whole store once and checks its structure and checksum.
    Status verify() const;

private:
    bool flush();
    void put(const uint8_t* p, size_t n);
    IFileSystem* fs_ = nullptr;
    std::string scratch_;
    size_t memoryBytes_ = static_cast<size_t>(-1);
    std::string buf_;          // the records (in memory) or the write buffer (on storage)
    uint64_t fileBytes_ = 0;
    uint64_t endAt_ = 0;       // offset of the end record (finished stores)
    uint32_t count_ = 0;
    uint64_t points_ = 0;
    uint32_t crc_ = 0;
    int frameW_ = 0, frameH_ = 0;
    bool ordered_ = false;
    bool spilled_ = false;
    bool finished_ = false;
    Status status_;
};

}  // namespace sot
