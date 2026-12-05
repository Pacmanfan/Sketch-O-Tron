// Sketch-O-Tron — storage interface.
// V1 stores everything on the internal flash filesystem (LittleFS on the CYD,
// a host directory in the simulator). The application only uses this
// interface, so a microSD-backed implementation can be added later.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/status.h"

namespace sot {

struct FileInfo {
    std::string name;     // entry name without directory
    uint64_t size = 0;
    bool isDir = false;
};

class IReadStream {
public:
    virtual ~IReadStream() = default;
    virtual size_t read(uint8_t* buf, size_t n) = 0;   // bytes read, 0 at end
    virtual uint64_t size() const = 0;
    virtual bool seek(uint64_t pos) = 0;
};

// Read stream over an in-memory buffer (owns a copy).
class StringReadStream : public IReadStream {
public:
    explicit StringReadStream(std::string data) : data_(std::move(data)) {}
    size_t read(uint8_t* buf, size_t n) override;
    uint64_t size() const override { return data_.size(); }
    bool seek(uint64_t pos) override;

private:
    std::string data_;
    size_t pos_ = 0;
};

// Read stream over bytes the caller keeps alive (no copy: an upload body).
class MemoryReadStream : public IReadStream {
public:
    MemoryReadStream(const uint8_t* data, size_t len) : data_(data), len_(len) {}
    size_t read(uint8_t* buf, size_t n) override;
    uint64_t size() const override { return len_; }
    bool seek(uint64_t pos) override;

private:
    const uint8_t* data_;
    size_t len_;
    size_t pos_ = 0;
};

// Paths are absolute within the store, '/'-separated, e.g. "/art/a0001.meta".
class IFileSystem {
public:
    virtual ~IFileSystem() = default;
    virtual bool exists(const std::string& path) = 0;
    virtual int64_t fileSize(const std::string& path) = 0;          // -1 when missing
    virtual Status readFile(const std::string& path, std::string& out, size_t maxBytes) = 0;
    virtual Status writeFile(const std::string& path, const void* data, size_t len) = 0;
    // Appends to an existing file (used to write large files piecewise, without one big buffer).
    virtual Status appendFile(const std::string& path, const void* data, size_t len) = 0;
    virtual Status remove(const std::string& path) = 0;
    virtual Status rename(const std::string& from, const std::string& to) = 0;   // replaces `to`
    virtual Status makeDir(const std::string& path) = 0;             // ok when it exists
    virtual Status list(const std::string& dir, std::vector<FileInfo>& out) = 0;
    virtual std::unique_ptr<IReadStream> openRead(const std::string& path) = 0;
    virtual uint64_t totalBytes() = 0;
    virtual uint64_t usedBytes() = 0;
    virtual const char* kind() const = 0;
    // A hint that no operation will follow for a while: a store that holds
    // resources only while it is in use (a memory card driver and its
    // buffers) may give them back. The next operation takes them again.
    virtual void relax() {}
};

// Copies a stream into a file in pieces of `chunk` bytes, through
// `path`.tmp renamed at the end (removed when anything fails): the copy is
// never in memory as a whole. Fails with StorageFull when the copy would
// leave less than `reserve` bytes free.
Status copyToFile(IFileSystem& fs, IReadStream& in, const std::string& path, uint64_t reserve = 0, size_t chunk = 2048);

// In-memory filesystem with a capacity limit and fault injection. Used by
// the unit tests and available as a volatile store.
class MemFileSystem : public IFileSystem {
public:
    explicit MemFileSystem(uint64_t capacityBytes = 4 * 1024 * 1024) : capacity_(capacityBytes) {}

    bool exists(const std::string& path) override;
    int64_t fileSize(const std::string& path) override;
    Status readFile(const std::string& path, std::string& out, size_t maxBytes) override;
    Status writeFile(const std::string& path, const void* data, size_t len) override;
    Status appendFile(const std::string& path, const void* data, size_t len) override;
    Status remove(const std::string& path) override;
    Status rename(const std::string& from, const std::string& to) override;
    Status makeDir(const std::string& path) override;
    Status list(const std::string& dir, std::vector<FileInfo>& out) override;
    std::unique_ptr<IReadStream> openRead(const std::string& path) override;
    uint64_t totalBytes() override { return capacity_; }
    uint64_t usedBytes() override;
    const char* kind() const override { return "memory"; }

    // Fault injection: the Nth following writeFile() stores only half of the
    // data and reports an I/O error (a power cut mid-write); 0 disables.
    void failWriteAfter(int writes) { failAfter_ = writes; }
    // Fault injection: a removed card. While unavailable every operation
    // fails with an I/O error and nothing is found.
    void setAvailable(bool on) { available_ = on; }
    // How often relax() was called (tests of the memory-card policy).
    void relax() override { relaxed_++; }
    int relaxCount() const { return relaxed_; }
    // Direct access for corruption tests.
    std::string* raw(const std::string& path);
    size_t fileCount() const { return files_.size(); }

private:
    std::vector<std::pair<std::string, std::string>> files_;
    std::vector<std::string> dirs_;
    uint64_t capacity_;
    int failAfter_ = 0;
    bool available_ = true;
    int relaxed_ = 0;
    int find(const std::string& path) const;
};

// ---- Safe writes -------------------------------------------------------------
// Atomic replace: the data is written to "<path>.tmp" and renamed over the
// target, so an interrupted write leaves the previous file intact.
Status atomicWrite(IFileSystem& fs, const std::string& path, const void* data, size_t len);

// The same for a file given as several pieces, written one after the other,
// so the caller never has to assemble one large buffer.
struct FilePart {
    const void* data;
    size_t len;
};
Status atomicWriteParts(IFileSystem& fs, const std::string& path, const FilePart* parts, size_t count);

// Sealed text files carry a header line "SOT1 <crc32-hex> <length>\n" in
// front of the payload; reading verifies both, so truncation and corruption
// are detected instead of being parsed.
Status writeSealed(IFileSystem& fs, const std::string& path, const std::string& payload);
Status readSealed(IFileSystem& fs, const std::string& path, std::string& payload, size_t maxBytes = 256 * 1024);

// Removes "*.tmp" leftovers of interrupted writes below dir. Returns the count.
int removeTempFiles(IFileSystem& fs, const std::string& dir);

}  // namespace sot
