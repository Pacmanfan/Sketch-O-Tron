#include "jobs/job.h"

#include <algorithm>
#include <cstring>

#include "common/util.h"

namespace sot {

namespace {
Status corrupt(const std::string& m) { return makeError(ErrorCode::Corrupt, m); }

void put32(std::string& out, uint32_t v) {
    for (int i = 0; i < 4; i++) out += static_cast<char>((v >> (8 * i)) & 0xFF);
}
uint32_t get32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
void putVarint(std::string& out, int32_t v) {
    uint32_t z = (static_cast<uint32_t>(v) << 1) ^ static_cast<uint32_t>(v >> 31);   // zig-zag
    while (z >= 0x80) {
        out += static_cast<char>((z & 0x7F) | 0x80);
        z >>= 7;
    }
    out += static_cast<char>(z);
}
bool readExact(IReadStream& in, uint8_t* buf, size_t n) {
    size_t got = 0;
    while (got < n) {
        size_t r = in.read(buf + got, n - got);
        if (r == 0) return false;
        got += r;
    }
    return true;
}
}  // namespace

Json JobHeader::toJson() const {
    Json j = Json::object();
    j.set("format_version", formatVersion);
    j.set("id", id).set("name", name).set("created", static_cast<long long>(created));
    j.set("artwork_id", artworkId);
    j.set("algorithm", algorithmKey(settings.algorithm()));
    j.set("style", styleKey(settings.style()));
    ConversionSettings stored = settings;
    stored.builtin = false;   // a job records values, not preset identity
    j.set("settings", stored.toJson());
    j.set("width", width).set("height", height);
    j.set("coordinates", coordinates);
    j.set("point_count", pointCount).set("movements", movements);
    j.set("path_length", pathLength).set("direction_changes", directionChanges);
    j.set("estimated_seconds", estimatedSeconds);
    j.set("validated", validated);
    return j;
}

Status JobHeader::fromJson(const Json& j, JobHeader& out) {
    if (!j.isObject()) return corrupt("Job header is not an object");
    JobHeader h;
    h.formatVersion = static_cast<int>(j.get("format_version").asInt(0));
    if (h.formatVersion < kJobFormatOldestVersion || h.formatVersion > kJobFormatVersion)
        return makeError(ErrorCode::Unsupported, "Unsupported job format version " + std::to_string(h.formatVersion));
    h.id = j.get("id").asString("");
    h.name = j.get("name").asString("");
    if (!isSafeId(h.id)) return corrupt("Job has an invalid identifier");
    if (!isValidName(h.name)) return corrupt("Job has an invalid name");
    h.created = j.get("created").asInt(0);
    h.artworkId = j.get("artwork_id").asString("");
    if (!h.artworkId.empty() && !isSafeId(h.artworkId)) return corrupt("Job has an invalid artwork reference");
    Status st = ConversionSettings::fromJson(j.get("settings"), h.settings);
    if (!st.ok()) return corrupt("Job conversion settings are invalid: " + st.message);
    h.width = static_cast<int>(j.get("width").asInt(0));
    h.height = static_cast<int>(j.get("height").asInt(0));
    if (h.width < 1 || h.height < 1 || h.width > 32000 || h.height > 32000) return corrupt("Job has invalid drawing dimensions");
    if (j.get("coordinates").asString("") != kJobCoordinateSystem) return makeError(ErrorCode::Unsupported, "Job uses an unknown coordinate system");
    h.coordinates = kJobCoordinateSystem;
    long long pc = j.get("point_count").asInt(-1);
    if (pc < 2 || pc > static_cast<long long>(kMaxJobPoints)) return corrupt("Job has an invalid point count");
    h.pointCount = static_cast<uint32_t>(pc);
    h.movements = static_cast<uint32_t>(j.get("movements").asInt(0));
    h.pathLength = j.get("path_length").asDouble(0);
    h.directionChanges = static_cast<uint32_t>(j.get("direction_changes").asInt(0));
    h.estimatedSeconds = j.get("estimated_seconds").asDouble(0);
    if (h.pathLength < 0 || h.estimatedSeconds < 0) return corrupt("Job has invalid movement metadata");
    h.validated = j.get("validated").asBool(false);
    out = h;
    return Status::Ok();
}

void appendPathPoint(std::string& out, const IPt& prev, const IPt& p) {
    putVarint(out, p.x - prev.x);
    putVarint(out, p.y - prev.y);
}

std::string jobFilePrefix(const JobHeader& header, uint32_t pointCount, uint32_t pathBytes) {
    JobHeader h = header;
    h.formatVersion = kJobFormatVersion;   // a job is always written in the current version
    h.pointCount = pointCount;
    h.movements = pointCount ? pointCount - 1 : 0;
    const std::string json = h.toJson().dump();
    std::string out;
    out.reserve(json.size() + 24);
    out += "SOTJ";
    out += static_cast<char>(kJobFormatVersion);
    out += '\0';
    out += '\0';
    out += '\0';
    put32(out, static_cast<uint32_t>(json.size()));
    out += json;
    put32(out, pointCount);
    put32(out, pathBytes);
    return out;
}

std::string serializeJob(const DrawingJob& job) {
    std::string path;
    path.reserve(job.path.size() * 2);
    IPt prev(0, 0);
    for (const IPt& p : job.path) {
        appendPathPoint(path, prev, p);
        prev = p;
    }
    std::string out = jobFilePrefix(job.header, static_cast<uint32_t>(job.path.size()), static_cast<uint32_t>(path.size()));
    out.reserve(out.size() + path.size() + 4);
    out += path;
    put32(out, crc32(out.data(), out.size()));
    return out;
}

Status readJobHeader(IReadStream& in, JobHeader& header, JobLayout& layout) {
    if (!in.seek(0)) return makeError(ErrorCode::IoError, "Cannot read the job file");
    uint8_t fixed[12];
    if (!readExact(in, fixed, 12)) return corrupt("The job file is truncated");
    if (memcmp(fixed, "SOTJ", 4) != 0) return corrupt("Not a Sketch-O-Tron job file");
    if (fixed[4] < kJobFormatOldestVersion || fixed[4] > kJobFormatVersion)
        return makeError(ErrorCode::Unsupported, "Unsupported job format version " + std::to_string(fixed[4]));
    uint32_t hlen = get32(fixed + 8);
    if (hlen < 2 || hlen > 16384 || 12ull + hlen + 12 > in.size()) return corrupt("The job header length is invalid");
    std::string text(hlen, '\0');
    if (!readExact(in, reinterpret_cast<uint8_t*>(&text[0]), hlen)) return corrupt("The job file is truncated");
    Json j;
    if (!Json::parse(text, j)) return corrupt("The job header is not valid JSON");
    Status st = JobHeader::fromJson(j, header);
    if (!st.ok()) return st;
    uint8_t counts[8];
    if (!readExact(in, counts, 8)) return corrupt("The job file is truncated");
    layout.pointCount = get32(counts);
    layout.pathBytes = get32(counts + 4);
    layout.pathOffset = 12ull + hlen + 8;
    if (layout.pointCount != header.pointCount) return corrupt("The job point count does not match its header");
    if (layout.pathOffset + layout.pathBytes + 4 != in.size()) return corrupt("The job file has a wrong size");
    return Status::Ok();
}

Status JobPathReader::open(IReadStream& in, const JobLayout& layout) {
    in_ = &in;
    layout_ = layout;
    bufLen_ = bufPos_ = 0;
    remaining_ = layout.pathBytes;
    index_ = 0;
    x_ = y_ = 0;
    failed_ = false;
    if (!in.seek(layout.pathOffset)) {
        failed_ = true;
        return makeError(ErrorCode::IoError, "Cannot read the job path");
    }
    return Status::Ok();
}

bool JobPathReader::fill() {
    if (remaining_ == 0) return false;
    size_t want = remaining_ < sizeof(buf_) ? remaining_ : sizeof(buf_);
    size_t got = in_->read(buf_, want);
    if (got == 0) return false;
    bufLen_ = got;
    bufPos_ = 0;
    remaining_ -= static_cast<uint32_t>(got);
    return true;
}

bool JobPathReader::readVarint(int32_t& v) {
    uint32_t z = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (bufPos_ >= bufLen_ && !fill()) return false;
        uint8_t b = buf_[bufPos_++];
        z |= static_cast<uint32_t>(b & 0x7F) << shift;
        if (!(b & 0x80)) {
            v = static_cast<int32_t>((z >> 1) ^ (~(z & 1) + 1));
            return true;
        }
    }
    return false;   // over-long varint
}

bool JobPathReader::next(IPt& p) {
    if (failed_ || index_ >= layout_.pointCount) return false;
    int32_t dx, dy;
    if (!readVarint(dx) || !readVarint(dy)) {
        failed_ = true;
        return false;
    }
    x_ += dx;
    y_ += dy;
    if (x_ < -32768 || x_ > 32767 || y_ < -32768 || y_ > 32767) {
        failed_ = true;
        return false;
    }
    p = IPt(x_, y_);
    index_++;
    return true;
}

Status validateJobStream(IReadStream& in, const MachineProfile* machine, JobHeader* headerOut) {
    // 1. Checksum over the whole file.
    uint64_t size = in.size();
    if (size < 28) return corrupt("The job file is truncated");
    if (!in.seek(0)) return makeError(ErrorCode::IoError, "Cannot read the job file");
    uint32_t crc = 0;
    uint8_t buf[512];
    if (!readExact(in, buf, 4)) return corrupt("The job file is truncated");
    if (memcmp(buf, "SOTJ", 4) != 0) return corrupt("Not a Sketch-O-Tron job file");
    if (!in.seek(0)) return makeError(ErrorCode::IoError, "Cannot read the job file");
    uint64_t left = size - 4;
    while (left > 0) {
        size_t want = left < sizeof(buf) ? static_cast<size_t>(left) : sizeof(buf);
        if (!readExact(in, buf, want)) return corrupt("The job file is truncated");
        crc = crc32(buf, want, crc);
        left -= want;
    }
    if (!readExact(in, buf, 4)) return corrupt("The job file is truncated");
    // The version byte is checked first so an unknown future format is
    // reported as unsupported rather than as corrupt.
    JobHeader header;
    JobLayout layout;
    Status st = readJobHeader(in, header, layout);
    if (st.code == ErrorCode::Unsupported) return st;
    if (get32(buf) != crc) return corrupt("The job file is damaged (checksum mismatch)");
    if (!st.ok()) return st;

    // 2. Every point.
    // With a machine profile that keeps a margin, the margin is a safe zone the
    // stylus must not enter (it would scrape the screen's edges): every point
    // lies inside the machine's area less the margin, except the first, the
    // origin at the area's corner, and a last point that returns to it.
    const bool zone = machine && machine->margin > 0 && machine->validate().ok();
    const int zm = zone ? machine->margin : 0;
    const int zx = zone ? std::min(machine->drawWidth, machine->travelMaxX) - zm : 0;
    const int zy = zone ? std::min(machine->drawHeight, machine->travelMaxY) - zm : 0;
    JobPathReader reader;
    st = reader.open(in, layout);
    if (!st.ok()) return st;
    IPt p, prev;
    for (uint32_t i = 0; i < layout.pointCount; i++) {
        if (!reader.next(p)) return corrupt("The job path data is malformed");
        if (p.x < 0 || p.y < 0 || p.x > header.width || p.y > header.height)
            return makeError(ErrorCode::OutOfRange, "Job movement " + std::to_string(i) + " leaves the drawing area");
        if (i == 0 && (p.x != 0 || p.y != 0)) return corrupt("The job path does not start at the origin");
        if (i > 0 && p == prev) return corrupt("The job contains a zero-length movement");
        if (zone && i > 0 && !(i + 1 == layout.pointCount && p.x == 0 && p.y == 0) && (p.x < zm || p.y < zm || p.x > zx || p.y > zy))
            return makeError(ErrorCode::OutOfRange, "Job movement " + std::to_string(i) + " enters the safe zone at the edges (" + std::to_string(zm) +
                                                        " units, Settings > Machine)");
        prev = p;
    }
    if (reader.unreadBytes() != 0) return corrupt("The job has data after its last movement");
    if (machine) {
        st = machine->validate();
        if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);
        if (machine->travelMinX > 0 || machine->travelMinY > 0 || header.width > machine->travelMaxX || header.height > machine->travelMaxY)
            return makeError(ErrorCode::OutOfRange, "The job (" + std::to_string(header.width) + " x " + std::to_string(header.height) +
                                                        " units) exceeds the travel limits");
    }
    if (headerOut) *headerOut = header;
    return Status::Ok();
}

Status deserializeJob(const std::string& data, DrawingJob& out) {
    StringReadStream in(data);
    DrawingJob job;
    Status st = validateJobStream(in, nullptr, &job.header);
    if (!st.ok()) return st;
    JobLayout layout;
    JobHeader h;
    st = readJobHeader(in, h, layout);
    if (!st.ok()) return st;
    JobPathReader reader;
    st = reader.open(in, layout);
    if (!st.ok()) return st;
    job.path.reserve(layout.pointCount);
    IPt p;
    while (reader.next(p)) job.path.push_back(p);
    if (job.path.size() != layout.pointCount) return corrupt("The job path data is malformed");
    out = std::move(job);
    return Status::Ok();
}

Status validateJob(const DrawingJob& job, const MachineProfile* machine) {
    StringReadStream in(serializeJob(job));
    return validateJobStream(in, machine, nullptr);
}

Status renderJobStream(IReadStream& in, GrayImage& out, uint32_t maxPoints) {
    JobHeader h;
    JobLayout layout;
    Status st = readJobHeader(in, h, layout);
    if (!st.ok()) return st;
    JobPathReader reader;
    st = reader.open(in, layout);
    if (!st.ok()) return st;
    IPt p, prev;
    uint32_t n = 0;
    while (n < maxPoints && reader.next(p)) {
        if (n > 0) renderSegment(prev, p, h.width, h.height, out);
        prev = p;
        n++;
    }
    return reader.failed() ? corrupt("The job path data is malformed") : Status::Ok();
}

PathBinStream::PathBinStream(std::unique_ptr<IReadStream> in, const JobLayout& layout) : in_(std::move(in)), layout_(layout) { seek(0); }

bool PathBinStream::seek(uint64_t pos) {
    if (pos != 0 || !in_) return false;
    pendingLen_ = pendingPos_ = 0;
    open_ = reader_.open(*in_, layout_).ok();
    return open_;
}

size_t PathBinStream::read(uint8_t* buf, size_t n) {
    size_t done = 0;
    while (done < n) {
        if (pendingPos_ >= pendingLen_) {
            IPt p;
            if (!open_ || !reader_.next(p)) break;
            pending_[0] = static_cast<uint8_t>(p.x & 0xFF);
            pending_[1] = static_cast<uint8_t>((p.x >> 8) & 0xFF);
            pending_[2] = static_cast<uint8_t>(p.y & 0xFF);
            pending_[3] = static_cast<uint8_t>((p.y >> 8) & 0xFF);
            pendingLen_ = 4;
            pendingPos_ = 0;
        }
        buf[done++] = pending_[pendingPos_++];
    }
    return done;
}

}  // namespace sot
