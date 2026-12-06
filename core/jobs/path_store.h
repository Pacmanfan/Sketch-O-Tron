// Sketch-O-Tron — a planned drawing path that does not have to fit in memory.
//
// The path is kept in the job file's own path encoding (about two bytes per
// movement). Up to `memoryBytes` it stays in memory; beyond that it is
// written to a scratch file on the storage filesystem and only a small write
// buffer remains in memory. Everything that uses a planned path — the
// preview, the statistics, saving it as a job, the browser download — reads
// it back as a stream, so the length of a drawing is bounded by free
// storage, not by the heap.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/image.h"
#include "jobs/job.h"
#include "storage/filesystem.h"

namespace sot {

class PathStore : public IPathSink {
public:
    // The longest scratch file name: it is kept in the object, not on the
    // heap. The workspace's path is kept from one conversion to the next,
    // and a name on the heap was made while the conversion ran, wherever the
    // heap had room (with the access point on, in the Picture screen's
    // buffer's place, REQ-CHAT-20261205-017).
    static constexpr size_t kScratchNameMax = 47;
    PathStore() = default;
    ~PathStore() { clear(); }
    PathStore(const PathStore&) = delete;
    PathStore& operator=(const PathStore&) = delete;
    PathStore(PathStore&& o) noexcept { *this = std::move(o); }
    PathStore& operator=(PathStore&& o) noexcept;

    // Empties the store and sets where a long path goes. Without a
    // filesystem the path stays in memory whatever its size. `storageBytes`
    // is the most the scratch file may take. A scratch path longer than
    // kScratchNameMax characters is refused (failure()).
    void begin(IFileSystem* fs, const std::string& scratchPath, size_t memoryBytes, uint64_t storageBytes);
    // Releases the memory and removes the scratch file.
    void clear();

    bool add(const IPt& p) override;
    Status failure() const override { return status_; }
    // Writes out what is still buffered. Call once after the last point.
    Status finish();

    uint32_t points() const { return points_; }
    uint64_t bytes() const { return fileBytes_ + buf_.size(); }
    bool empty() const { return points_ == 0; }
    bool onStorage() const { return spilled_; }

    // The encoded path bytes as a stream of its own (for a scratch file: a
    // separate file handle), or nullptr when the file cannot be opened.
    std::unique_ptr<IReadStream> openBytes() const;
    JobLayout layout() const;

    // Reads the points back in order.
    class Reader {
    public:
        bool next(IPt& p) { return in_ && reader_.next(p); }
        bool failed() const { return !in_ || reader_.failed(); }

    private:
        friend class PathStore;
        std::unique_ptr<IReadStream> in_;
        JobPathReader reader_;
    };
    Status open(Reader& r) const;
    // The whole path in memory (desktop tools and tests).
    Status toVector(std::vector<IPt>& out) const;
    // Draws the path into an existing image.
    Status render(int drawWidth, int drawHeight, GrayImage& out) const;

private:
    IFileSystem* fs_ = nullptr;
    // The scratch file's name, in the object (kScratchNameMax).
    char scratch_[kScratchNameMax + 1] = {};
    size_t memoryBytes_ = static_cast<size_t>(-1);
    uint64_t storageBytes_ = 0;
    std::string buf_;          // the path (in memory) or the write buffer (on storage)
    uint64_t fileBytes_ = 0;   // bytes already in the scratch file
    uint32_t points_ = 0;
    IPt last_;
    bool spilled_ = false;
    Status status_;
};

}  // namespace sot
