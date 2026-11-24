#include "platform/posix_fs.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

namespace sot {

namespace {
class FileReadStream : public IReadStream {
public:
    FileReadStream(FILE* f, uint64_t size) : f_(f), size_(size) {}
    ~FileReadStream() override { fclose(f_); }
    size_t read(uint8_t* buf, size_t n) override { return fread(buf, 1, n, f_); }
    uint64_t size() const override { return size_; }
    bool seek(uint64_t pos) override { return fseek(f_, static_cast<long>(pos), SEEK_SET) == 0; }

private:
    FILE* f_;
    uint64_t size_;
};

uint64_t treeSize(const std::string& host) {
    uint64_t total = 0;
    DIR* d = opendir(host.c_str());
    if (!d) return 0;
    while (dirent* e = readdir(d)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        std::string p = host + "/" + e->d_name;
        struct stat st;
        if (stat(p.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) total += treeSize(p);
        else total += static_cast<uint64_t>(st.st_size);
    }
    closedir(d);
    return total;
}
}  // namespace

PosixFileSystem::PosixFileSystem(const std::string& root, uint64_t capacityBytes) : root_(root), capacity_(capacityBytes) {
    makeHostDirs(root_);
}

bool PosixFileSystem::resolve(const std::string& path, std::string& host) const {
    // Store paths are absolute and may not contain "..": nothing can escape the root.
    if (path.empty() || path[0] != '/' || path.find("..") != std::string::npos || path.find('\\') != std::string::npos) return false;
    host = root_ + path;
    return true;
}

bool PosixFileSystem::exists(const std::string& path) {
    std::string h;
    struct stat st;
    return resolve(path, h) && stat(h.c_str(), &st) == 0;
}

int64_t PosixFileSystem::fileSize(const std::string& path) {
    std::string h;
    struct stat st;
    if (!resolve(path, h) || stat(h.c_str(), &st) != 0 || S_ISDIR(st.st_mode)) return -1;
    return static_cast<int64_t>(st.st_size);
}

Status PosixFileSystem::readFile(const std::string& path, std::string& out, size_t maxBytes) {
    std::string h;
    if (!resolve(path, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    int64_t size = fileSize(path);
    if (size < 0) return makeError(ErrorCode::NotFound, "File not found: " + path);
    if (static_cast<uint64_t>(size) > maxBytes) return makeError(ErrorCode::TooLarge, "File too large: " + path);
    FILE* f = fopen(h.c_str(), "rb");
    if (!f) return makeError(ErrorCode::IoError, "Cannot open: " + path);
    out.resize(static_cast<size_t>(size));
    size_t n = size ? fread(&out[0], 1, static_cast<size_t>(size), f) : 0;
    fclose(f);
    if (n != static_cast<size_t>(size)) return makeError(ErrorCode::IoError, "Short read: " + path);
    return Status::Ok();
}

Status PosixFileSystem::writeFile(const std::string& path, const void* data, size_t len) {
    std::string h;
    if (!resolve(path, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    if (capacity_) {
        int64_t old = fileSize(path);
        uint64_t used = usedBytes() - (old > 0 ? static_cast<uint64_t>(old) : 0);
        if (used + len > capacity_) return makeError(ErrorCode::StorageFull, "Storage is full");
    }
    FILE* f = fopen(h.c_str(), "wb");
    if (!f) return makeError(ErrorCode::IoError, "Cannot create: " + path);
    size_t n = len ? fwrite(data, 1, len, f) : 0;
    bool ok = fflush(f) == 0 && n == len;
    fclose(f);
    if (!ok) return makeError(errno == ENOSPC ? ErrorCode::StorageFull : ErrorCode::IoError, "Write failed: " + path);
    return Status::Ok();
}

Status PosixFileSystem::appendFile(const std::string& path, const void* data, size_t len) {
    std::string h;
    if (!resolve(path, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    if (fileSize(path) < 0) return makeError(ErrorCode::NotFound, "File not found: " + path);
    if (capacity_ && usedBytes() + len > capacity_) return makeError(ErrorCode::StorageFull, "Storage is full");
    FILE* f = fopen(h.c_str(), "ab");
    if (!f) return makeError(ErrorCode::IoError, "Cannot open: " + path);
    size_t n = len ? fwrite(data, 1, len, f) : 0;
    bool ok = fflush(f) == 0 && n == len;
    fclose(f);
    return ok ? Status::Ok() : makeError(errno == ENOSPC ? ErrorCode::StorageFull : ErrorCode::IoError, "Write failed: " + path);
}

Status PosixFileSystem::remove(const std::string& path) {
    std::string h;
    if (!resolve(path, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    if (::unlink(h.c_str()) != 0) return makeError(errno == ENOENT ? ErrorCode::NotFound : ErrorCode::IoError, "Cannot delete: " + path);
    return Status::Ok();
}

Status PosixFileSystem::rename(const std::string& from, const std::string& to) {
    std::string a, b;
    if (!resolve(from, a) || !resolve(to, b)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    if (::rename(a.c_str(), b.c_str()) != 0) return makeError(ErrorCode::IoError, "Cannot rename: " + from);
    return Status::Ok();
}

Status PosixFileSystem::makeDir(const std::string& path) {
    std::string h;
    if (!resolve(path, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    return makeHostDirs(h) ? Status::Ok() : makeError(ErrorCode::IoError, "Cannot create directory: " + path);
}

Status PosixFileSystem::list(const std::string& dir, std::vector<FileInfo>& out) {
    out.clear();
    std::string h;
    if (!resolve(dir, h)) return makeError(ErrorCode::InvalidArgument, "Invalid path");
    DIR* d = opendir(h.c_str());
    if (!d) return Status::Ok();   // a missing directory is an empty one
    while (dirent* e = readdir(d)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        struct stat st;
        std::string p = h + "/" + e->d_name;
        if (stat(p.c_str(), &st) != 0) continue;
        FileInfo fi;
        fi.name = e->d_name;
        fi.isDir = S_ISDIR(st.st_mode);
        fi.size = fi.isDir ? 0 : static_cast<uint64_t>(st.st_size);
        out.push_back(fi);
    }
    closedir(d);
    return Status::Ok();
}

std::unique_ptr<IReadStream> PosixFileSystem::openRead(const std::string& path) {
    std::string h;
    int64_t size = fileSize(path);
    if (size < 0 || !resolve(path, h)) return nullptr;
    FILE* f = fopen(h.c_str(), "rb");
    if (!f) return nullptr;
    return std::unique_ptr<IReadStream>(new FileReadStream(f, static_cast<uint64_t>(size)));
}

uint64_t PosixFileSystem::totalBytes() { return capacity_ ? capacity_ : 64ull * 1024ull * 1024ull; }
uint64_t PosixFileSystem::usedBytes() { return treeSize(root_); }

bool readHostFile(const std::string& hostPath, std::string& out) {
    FILE* f = fopen(hostPath.c_str(), "rb");
    if (!f) return false;
    out.clear();
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return true;
}

bool writeHostFile(const std::string& hostPath, const std::string& data) {
    FILE* f = fopen(hostPath.c_str(), "wb");
    if (!f) return false;
    bool ok = data.empty() || fwrite(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return ok;
}

bool makeHostDirs(const std::string& hostPath) {
    std::string cur;
    for (size_t i = 0; i <= hostPath.size(); i++) {
        if (i == hostPath.size() || hostPath[i] == '/') {
            if (!cur.empty() && mkdir(cur.c_str(), 0755) != 0 && errno != EEXIST) return false;
        }
        if (i < hostPath.size()) cur += hostPath[i];
    }
    return true;
}

bool removeHostTree(const std::string& hostPath) {
    DIR* d = opendir(hostPath.c_str());
    if (!d) return ::unlink(hostPath.c_str()) == 0 || errno == ENOENT;
    while (dirent* e = readdir(d)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        removeHostTree(hostPath + "/" + e->d_name);
    }
    closedir(d);
    return rmdir(hostPath.c_str()) == 0;
}

}  // namespace sot
