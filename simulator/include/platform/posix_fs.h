// Sketch-O-Tron desktop — IFileSystem over a host directory.
// Stands in for the device's internal flash; an optional capacity makes the
// simulator report (and enforce) a flash-sized store.
#pragma once
#include <string>

#include "storage/filesystem.h"

namespace sot {

class PosixFileSystem : public IFileSystem {
public:
    // root: host directory that becomes "/". capacityBytes 0 = unlimited.
    explicit PosixFileSystem(const std::string& root, uint64_t capacityBytes = 0);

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
    uint64_t totalBytes() override;
    uint64_t usedBytes() override;
    const char* kind() const override { return "host directory"; }

    const std::string& root() const { return root_; }

private:
    bool resolve(const std::string& path, std::string& host) const;
    std::string root_;
    uint64_t capacity_;
};

// Whole-file helpers for host paths (examples, test images, reports).
bool readHostFile(const std::string& hostPath, std::string& out);
bool writeHostFile(const std::string& hostPath, const std::string& data);
bool makeHostDirs(const std::string& hostPath);
bool removeHostTree(const std::string& hostPath);

}  // namespace sot
