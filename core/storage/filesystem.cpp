#include "storage/filesystem.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/util.h"

namespace sot {

namespace {
std::string parentOf(const std::string& path) {
    size_t p = path.find_last_of('/');
    return p == std::string::npos || p == 0 ? "/" : path.substr(0, p);
}
}  // namespace

size_t StringReadStream::read(uint8_t* buf, size_t n) {
    size_t left = data_.size() - pos_;
    if (n > left) n = left;
    memcpy(buf, data_.data() + pos_, n);
    pos_ += n;
    return n;
}

bool StringReadStream::seek(uint64_t pos) {
    if (pos > data_.size()) return false;
    pos_ = static_cast<size_t>(pos);
    return true;
}

size_t MemoryReadStream::read(uint8_t* buf, size_t n) {
    size_t left = len_ - pos_;
    if (n > left) n = left;
    if (n) memcpy(buf, data_ + pos_, n);
    pos_ += n;
    return n;
}

bool MemoryReadStream::seek(uint64_t pos) {
    if (pos > len_) return false;
    pos_ = static_cast<size_t>(pos);
    return true;
}

Status copyToFile(IFileSystem& fs, IReadStream& in, const std::string& path, uint64_t reserve, size_t chunk) {
    const uint64_t total = fs.totalBytes(), used = fs.usedBytes();
    if (used + in.size() + reserve > total) return makeError(ErrorCode::StorageFull, "Not enough free storage to keep the file");
    const std::string tmp = path + ".tmp";
    std::vector<uint8_t> buf(std::max<size_t>(chunk, 64));
    Status st = fs.writeFile(tmp, "", 0);
    uint64_t copied = 0;
    while (st.ok()) {
        const size_t n = in.read(buf.data(), buf.size());
        if (n == 0) break;
        st = fs.appendFile(tmp, buf.data(), n);
        copied += n;
    }
    if (st.ok() && copied != in.size()) st = makeError(ErrorCode::IoError, "The file could not be read whole: " + path);
    if (st.ok() && fs.fileSize(tmp) != static_cast<int64_t>(copied)) st = makeError(ErrorCode::IoError, "Short write: " + path);
    if (st.ok()) st = fs.rename(tmp, path);
    if (!st.ok()) fs.remove(tmp);
    return st;
}

int MemFileSystem::find(const std::string& path) const {
    for (size_t i = 0; i < files_.size(); i++)
        if (files_[i].first == path) return static_cast<int>(i);
    return -1;
}

bool MemFileSystem::exists(const std::string& path) {
    if (!available_) return false;
    if (find(path) >= 0) return true;
    for (const auto& d : dirs_)
        if (d == path) return true;
    return false;
}

int64_t MemFileSystem::fileSize(const std::string& path) {
    if (!available_) return -1;
    int i = find(path);
    return i < 0 ? -1 : static_cast<int64_t>(files_[static_cast<size_t>(i)].second.size());
}

Status MemFileSystem::readFile(const std::string& path, std::string& out, size_t maxBytes) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    int i = find(path);
    if (i < 0) return makeError(ErrorCode::NotFound, "File not found: " + path);
    const std::string& d = files_[static_cast<size_t>(i)].second;
    if (d.size() > maxBytes) return makeError(ErrorCode::TooLarge, "File too large: " + path);
    out = d;
    return Status::Ok();
}

uint64_t MemFileSystem::usedBytes() {
    uint64_t n = 0;
    for (const auto& f : files_) n += f.second.size() + 64;   // 64: per-file overhead model
    return n;
}

Status MemFileSystem::writeFile(const std::string& path, const void* data, size_t len) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    int i = find(path);
    uint64_t existing = i >= 0 ? files_[static_cast<size_t>(i)].second.size() + 64 : 0;
    if (failAfter_ > 0 && --failAfter_ == 0) {
        std::string half(static_cast<const char*>(data), len / 2);
        if (i >= 0) files_[static_cast<size_t>(i)].second = half;
        else files_.emplace_back(path, half);
        return makeError(ErrorCode::IoError, "Write interrupted: " + path);
    }
    if (usedBytes() - existing + len + 64 > capacity_)
        return makeError(ErrorCode::StorageFull, "Storage is full");
    std::string d(static_cast<const char*>(data), len);
    if (i >= 0) files_[static_cast<size_t>(i)].second = std::move(d);
    else files_.emplace_back(path, std::move(d));
    return Status::Ok();
}

Status MemFileSystem::appendFile(const std::string& path, const void* data, size_t len) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    int i = find(path);
    if (i < 0) return makeError(ErrorCode::NotFound, "File not found: " + path);
    if (failAfter_ > 0 && --failAfter_ == 0) return makeError(ErrorCode::IoError, "Write interrupted: " + path);
    if (usedBytes() + len > capacity_) return makeError(ErrorCode::StorageFull, "Storage is full");
    files_[static_cast<size_t>(i)].second.append(static_cast<const char*>(data), len);
    return Status::Ok();
}

Status MemFileSystem::remove(const std::string& path) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    int i = find(path);
    if (i < 0) return makeError(ErrorCode::NotFound, "File not found: " + path);
    files_.erase(files_.begin() + i);
    return Status::Ok();
}

Status MemFileSystem::rename(const std::string& from, const std::string& to) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    int i = find(from);
    if (i < 0) return makeError(ErrorCode::NotFound, "File not found: " + from);
    int j = find(to);
    if (j >= 0) {
        files_[static_cast<size_t>(j)].second = std::move(files_[static_cast<size_t>(i)].second);
        files_.erase(files_.begin() + i);
    } else {
        files_[static_cast<size_t>(i)].first = to;
    }
    return Status::Ok();
}

Status MemFileSystem::makeDir(const std::string& path) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    for (const auto& d : dirs_)
        if (d == path) return Status::Ok();
    dirs_.push_back(path);
    return Status::Ok();
}

Status MemFileSystem::list(const std::string& dir, std::vector<FileInfo>& out) {
    if (!available_) return makeError(ErrorCode::IoError, "The storage is not available (memory card removed?)");
    out.clear();
    for (const auto& f : files_) {
        if (parentOf(f.first) == dir) {
            FileInfo fi;
            fi.name = f.first.substr(f.first.find_last_of('/') + 1);
            fi.size = f.second.size();
            out.push_back(fi);
        }
    }
    return Status::Ok();
}

std::unique_ptr<IReadStream> MemFileSystem::openRead(const std::string& path) {
    if (!available_) return nullptr;
    int i = find(path);
    if (i < 0) return nullptr;
    return std::unique_ptr<IReadStream>(new StringReadStream(files_[static_cast<size_t>(i)].second));
}

std::string* MemFileSystem::raw(const std::string& path) {
    int i = find(path);
    return i < 0 ? nullptr : &files_[static_cast<size_t>(i)].second;
}

// ---- Safe writes -------------------------------------------------------------

Status atomicWrite(IFileSystem& fs, const std::string& path, const void* data, size_t len) {
    const std::string tmp = path + ".tmp";
    Status st = fs.writeFile(tmp, data, len);
    if (!st.ok()) {
        fs.remove(tmp);
        return st;
    }
    if (fs.fileSize(tmp) != static_cast<int64_t>(len)) {
        fs.remove(tmp);
        return makeError(ErrorCode::IoError, "Short write: " + path);
    }
    st = fs.rename(tmp, path);
    if (!st.ok()) fs.remove(tmp);
    return st;
}

Status atomicWriteParts(IFileSystem& fs, const std::string& path, const FilePart* parts, size_t count) {
    const std::string tmp = path + ".tmp";
    size_t total = 0;
    Status st = count ? fs.writeFile(tmp, parts[0].data, parts[0].len) : fs.writeFile(tmp, "", 0);
    for (size_t i = 0; i < count && st.ok(); i++) {
        if (i > 0) st = fs.appendFile(tmp, parts[i].data, parts[i].len);
        total += parts[i].len;
    }
    if (st.ok() && fs.fileSize(tmp) != static_cast<int64_t>(total)) st = makeError(ErrorCode::IoError, "Short write: " + path);
    if (st.ok()) st = fs.rename(tmp, path);
    if (!st.ok() && fs.exists(tmp)) fs.remove(tmp);
    return st;
}

Status writeSealed(IFileSystem& fs, const std::string& path, const std::string& payload) {
    char header[40];
    snprintf(header, sizeof(header), "SOT1 %08x %u\n", static_cast<unsigned>(crc32(payload.data(), payload.size())),
             static_cast<unsigned>(payload.size()));
    std::string all = header;
    all += payload;
    return atomicWrite(fs, path, all.data(), all.size());
}

Status readSealed(IFileSystem& fs, const std::string& path, std::string& payload, size_t maxBytes) {
    std::string all;
    Status st = fs.readFile(path, all, maxBytes + 40);
    if (!st.ok()) return st;
    size_t nl = all.find('\n');
    if (nl == std::string::npos || nl > 39 || all.compare(0, 5, "SOT1 ") != 0)
        return makeError(ErrorCode::Corrupt, "Missing file header: " + path);
    unsigned crc = 0, len = 0;
    if (sscanf(all.c_str() + 5, "%8x %u", &crc, &len) != 2)
        return makeError(ErrorCode::Corrupt, "Bad file header: " + path);
    if (all.size() - nl - 1 != len) return makeError(ErrorCode::Corrupt, "Truncated file: " + path);
    if (crc32(all.data() + nl + 1, len) != crc) return makeError(ErrorCode::Corrupt, "Checksum mismatch: " + path);
    payload.assign(all, nl + 1, len);
    return Status::Ok();
}

int removeTempFiles(IFileSystem& fs, const std::string& dir) {
    std::vector<FileInfo> entries;
    if (!fs.list(dir, entries).ok()) return 0;
    int n = 0;
    for (const auto& e : entries) {
        if (e.isDir) continue;
        if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".tmp") == 0) {
            if (fs.remove(dir + "/" + e.name).ok()) n++;
        }
    }
    return n;
}

}  // namespace sot
