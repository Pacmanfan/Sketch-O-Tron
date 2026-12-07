#include "storage/library.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "common/util.h"
#include "drawing/svg.h"
#include "image/decode.h"
#include "image/looks.h"

namespace sot {

namespace {
const uint64_t kReserveBytes = 48 * 1024;                    // kept free for jobs and settings
// An SVG is copied in pieces of this size: on the device every piece opens
// and closes the file again, and the gallery's drawings are up to ~400 KB.
const size_t kCopyChunk = 4096;

std::string artPath(const std::string& id, const char* ext) { return "/art/" + id + ext; }

}  // namespace

// Writes an image in the stored format piecewise: no second copy of the pixels.
Status writeGrayFile(IFileSystem& fs, const std::string& path, const GrayImage& img) {
    uint8_t header[8], trailer[4];
    grayFileFraming(img, header, trailer);
    const FilePart parts[3] = {{header, 8}, {img.data(), img.size()}, {trailer, 4}};
    return atomicWriteParts(fs, path, parts, 3);
}

namespace {
// A stored picture's header, read from its open file: the size it announces
// must be the file's.
Status readGrayHeader(IReadStream& in, uint8_t header[8], int& w, int& h) {
    if (in.size() < 13 || in.read(header, 8) != 8 || memcmp(header, "SOTG", 4) != 0) return makeError(ErrorCode::Corrupt, "Not a stored image");
    w = header[4] | (header[5] << 8);
    h = header[6] | (header[7] << 8);
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (w <= 0 || h <= 0 || in.size() != n + 12) return makeError(ErrorCode::Corrupt, "Stored image has a wrong size");
    return Status::Ok();
}

bool grayTrailerIs(IReadStream& in, uint32_t crc, Status& st) {
    uint8_t trailer[4];
    if (in.read(trailer, 4) != 4) {
        st = makeError(ErrorCode::Corrupt, "Stored image is truncated");
        return false;
    }
    uint32_t stored = 0;
    for (int i = 0; i < 4; i++) stored |= static_cast<uint32_t>(trailer[i]) << (8 * i);
    if (crc != stored) st = makeError(ErrorCode::Corrupt, "Stored image checksum mismatch");
    return crc == stored;
}

// The pixels of a stored picture whose header has been read: straight into
// the image when it is at most `maxBytes`, else at the largest size of the
// same shape within them, each pixel the mean of the stored pixels that fall
// in it, read a row at a time. The checksum is verified either way. Nothing
// here throws: what it needs is asked for without an exception.
Status readGrayPixels(IReadStream& in, const uint8_t header[8], int w, int h, size_t maxBytes, GrayImage& out, bool* reduced) {
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    Status st = Status::Ok();
    GrayImage img;
    if (reduced) *reduced = n > maxBytes;
    if (n <= maxBytes) {
        if (!img.create(w, h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
        size_t got = 0;
        while (got < n) {
            size_t r = in.read(img.data() + got, n - got);
            if (r == 0) return makeError(ErrorCode::Corrupt, "Stored image is truncated");
            got += r;
        }
        if (!grayTrailerIs(in, crc32(img.data(), n, crc32(header, 8)), st)) return st;
        out = std::move(img);
        return Status::Ok();
    }
    int ow = std::max(1, static_cast<int>(w * std::sqrt(static_cast<double>(maxBytes) / static_cast<double>(n))));
    int oh = std::max(1, h * ow / w);
    while (ow > 1 && static_cast<size_t>(ow) * static_cast<size_t>(oh) > maxBytes) oh = std::max(1, h * --ow / w);
    if (static_cast<size_t>(ow) * static_cast<size_t>(oh) > maxBytes || !img.create(ow, oh))
        return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    std::unique_ptr<uint8_t[]> row(new (std::nothrow) uint8_t[static_cast<size_t>(w)]);
    std::unique_ptr<uint32_t[]> sum(new (std::nothrow) uint32_t[static_cast<size_t>(ow)]());
    std::unique_ptr<uint16_t[]> count(new (std::nothrow) uint16_t[static_cast<size_t>(ow)]());
    if (!row || !sum || !count) return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    auto flush = [&](int oy) {
        uint8_t* dst = img.data() + static_cast<size_t>(oy) * static_cast<size_t>(ow);
        for (int x = 0; x < ow; x++) {
            dst[x] = count[static_cast<size_t>(x)] ? static_cast<uint8_t>(sum[static_cast<size_t>(x)] / count[static_cast<size_t>(x)]) : 255;
            sum[static_cast<size_t>(x)] = 0;
            count[static_cast<size_t>(x)] = 0;
        }
    };
    uint32_t crc = crc32(header, 8);
    int oy = 0;
    for (int y = 0; y < h; y++) {
        size_t got = 0;
        while (got < static_cast<size_t>(w)) {
            const size_t r = in.read(row.get() + got, static_cast<size_t>(w) - got);
            if (r == 0) return makeError(ErrorCode::Corrupt, "Stored image is truncated");
            got += r;
        }
        crc = crc32(row.get(), static_cast<size_t>(w), crc);
        const int ty = static_cast<int>(static_cast<int64_t>(y) * oh / h);
        if (ty != oy) {
            flush(oy);
            oy = ty;
        }
        for (int x = 0; x < w; x++) {
            const int tx = static_cast<int>(static_cast<int64_t>(x) * ow / w);
            sum[static_cast<size_t>(tx)] += row[static_cast<size_t>(x)];
            count[static_cast<size_t>(tx)]++;
        }
    }
    flush(oy);
    if (!grayTrailerIs(in, crc, st)) return st;
    out = std::move(img);
    return Status::Ok();
}
}  // namespace

// Reads a stored image straight into its pixel buffer and verifies the checksum.
Status readGrayFile(IFileSystem& fs, const std::string& path, GrayImage& out) {
    std::unique_ptr<IReadStream> in = fs.openRead(path);
    if (!in) return makeError(ErrorCode::NotFound, "File not found: " + path);
    uint8_t header[8];
    int w = 0, h = 0;
    const Status st = readGrayHeader(*in, header, w, h);
    return st.ok() ? readGrayPixels(*in, header, w, h, static_cast<size_t>(-1), out, nullptr) : st;
}

Status readGrayFileWithin(IFileSystem& fs, const std::string& path, size_t maxBytes, GrayImage& out) {
    std::unique_ptr<IReadStream> in = fs.openRead(path);
    if (!in) return makeError(ErrorCode::NotFound, "File not found: " + path);
    uint8_t header[8];
    int w = 0, h = 0;
    const Status st = readGrayHeader(*in, header, w, h);
    return st.ok() ? readGrayPixels(*in, header, w, h, maxBytes, out, nullptr) : st;
}

// The room is asked with the file open: on the device the memory card is
// mounted by then, and its buffers (one block of 18.7 KB with the shipped
// libraries) have taken their place in the heap before the picture's size is
// chosen. Asked before, the picture was sized for a block the mount then
// took (the board of 2026-12-06: largest block 30.7 KB, every 25.6 KB
// picture refused, ADR-000229).
Status readGrayFileFitting(IFileSystem& fs, const std::string& path, PictureRoom room, void* roomCtx, GrayImage& out, bool* reduced) {
    if (reduced) *reduced = false;
    std::unique_ptr<IReadStream> in = fs.openRead(path);
    if (!in) return makeError(ErrorCode::NotFound, "File not found: " + path);
    uint8_t header[8];
    int w = 0, h = 0;
    const Status st = readGrayHeader(*in, header, w, h);
    if (!st.ok()) return st;
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    const size_t fit = room ? room(roomCtx) : static_cast<size_t>(-1);
    if (n > fit && fit < kLeastPictureBytes) return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    return readGrayPixels(*in, header, w, h, fit, out, reduced);
}
namespace {

std::string jobPath(const std::string& id) { return "/jobs/" + id + ".sotj"; }

bool endsWith(const std::string& s, const char* suffix) {
    size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}
}  // namespace

Json ArtworkMeta::toJson() const {
    Json j = Json::object();
    j.set("version", kArtworkMetaVersion);
    j.set("id", id).set("name", name).set("created", static_cast<long long>(created));
    j.set("favorite", favorite).set("original_format", originalFormat);
    j.set("width", width).set("height", height).set("processed", processed);
    j.set("settings", settings.toJson());
    j.set("job_id", jobId).set("drawn_count", drawnCount).set("last_drawn", static_cast<long long>(lastDrawn));
    j.set("parent_id", parentId);
    return j;
}

Status ArtworkMeta::fromJson(const Json& j, ArtworkMeta& out) {
    if (!j.isObject()) return makeError(ErrorCode::Corrupt, "Artwork metadata is not an object");
    ArtworkMeta m;
    m.id = j.get("id").asString("");
    m.name = j.get("name").asString("");
    if (!isSafeId(m.id) || !isValidName(m.name)) return makeError(ErrorCode::Corrupt, "Artwork metadata has an invalid id or name");
    m.created = j.get("created").asInt(0);
    m.favorite = j.get("favorite").asBool(false);
    m.originalFormat = j.get("original_format").asString("");
    m.width = static_cast<int>(j.get("width").asInt(0));
    m.height = static_cast<int>(j.get("height").asInt(0));
    if (m.width < 1 || m.height < 1 || m.width > 16384 || m.height > 16384) return makeError(ErrorCode::Corrupt, "Artwork metadata has invalid dimensions");
    m.processed = j.get("processed").asBool(false);
    if (j.has("settings") && !ConversionSettings::fromJson(j.get("settings"), m.settings).ok())
        return makeError(ErrorCode::Corrupt, "Artwork metadata has invalid conversion settings");
    const int version = static_cast<int>(j.get("version").asInt(1));
    if (version < 2 && m.processed && retiredLook(m.settings)) {
        // Saved with a look the owner has retired: it opens on Lines, with
        // its framing and adjustments (written as version 2 when it is next saved).
        const Look& lines = looks()[static_cast<size_t>(lookIndex("lines"))];
        int choice[kLookControls];
        lookStartChoices(lines, choice);
        m.settings = applyLook(lines, m.settings, choice, m.isVector());
    }
    m.jobId = j.get("job_id").asString("");
    if (!m.jobId.empty() && !isSafeId(m.jobId)) m.jobId.clear();
    m.drawnCount = static_cast<uint32_t>(j.get("drawn_count").asInt(0));
    m.lastDrawn = j.get("last_drawn").asInt(0);
    m.parentId = j.get("parent_id").asString("");   // an artwork id, or "gallery:<id>" for a copy of a gallery picture
    const bool fromGallery = m.parentId.compare(0, 8, "gallery:") == 0 && isSafeId(m.parentId.substr(8));
    if (!m.parentId.empty() && !isSafeId(m.parentId) && !fromGallery) m.parentId.clear();
    out = m;
    return Status::Ok();
}

namespace {
// Where a picture of iw x ih goes in its thumbnail: fitted, centred on white.
void thumbPlacement(int iw, int ih, int& w, int& h, int& ox, int& oy) {
    const double f = std::min(static_cast<double>(kThumbWidth) / iw, static_cast<double>(kThumbHeight) / ih);
    w = std::min(std::max(1, static_cast<int>(iw * f + 0.5)), kThumbWidth);
    h = std::min(std::max(1, static_cast<int>(ih * f + 0.5)), kThumbHeight);
    ox = (kThumbWidth - w) / 2;
    oy = (kThumbHeight - h) / 2;
}

// Reads a stored picture ("SOTG") from its file a row at a time into a
// rectangle of `out` that `place(width, height, w, h, ox, oy)` chooses from
// the picture's size: copied when the rectangle is the picture's size, else
// reduced by RowResizer. The picture is never in memory whole; the file's
// checksum is verified on the way (on an error `out` holds part of it).
template <typename Place>
Status fitStoredFile(IFileSystem& fs, const std::string& path, GrayImage& out, Place place) {
    std::unique_ptr<IReadStream> in = fs.openRead(path);
    if (!in) return makeError(ErrorCode::NotFound, "File not found: " + path);
    uint8_t header[8];
    if (in->size() < 13 || in->read(header, 8) != 8 || memcmp(header, "SOTG", 4) != 0) return makeError(ErrorCode::Corrupt, "Not a stored image");
    const int w = header[4] | (header[5] << 8), h = header[6] | (header[7] << 8);
    if (w <= 0 || h <= 0 || in->size() != static_cast<uint64_t>(w) * static_cast<uint64_t>(h) + 12) return makeError(ErrorCode::Corrupt, "Stored image has a wrong size");
    int tw = 0, th = 0, ox = 0, oy = 0;
    place(w, h, tw, th, ox, oy);
    if (tw <= 0 || th <= 0 || ox < 0 || oy < 0 || ox + tw > out.width() || oy + th > out.height()) return makeError(ErrorCode::InvalidArgument, "No room for the picture");
    const bool copy = tw == w && th == h;
    RowResizer rs;
    std::unique_ptr<uint8_t[]> buffer;
    if (!copy) {
        buffer.reset(new (std::nothrow) uint8_t[static_cast<size_t>(w)]);
        if (!buffer || !rs.begin(w, h, out, ox, oy, tw, th)) return makeError(ErrorCode::OutOfMemory, "Not enough memory to read the picture");
    }
    uint32_t crc = crc32(header, 8);
    for (int y = 0; y < h; y++) {
        uint8_t* row = copy ? &out.at(ox, oy + y) : buffer.get();
        size_t got = 0;
        while (got < static_cast<size_t>(w)) {
            const size_t r = in->read(row + got, static_cast<size_t>(w) - got);
            if (r == 0) return makeError(ErrorCode::Corrupt, "Stored image is truncated");
            got += r;
        }
        crc = crc32(row, static_cast<size_t>(w), crc);
        if (!copy) rs.addRow(row);
    }
    uint8_t trailer[4];
    if (in->read(trailer, 4) != 4) return makeError(ErrorCode::Corrupt, "Stored image is truncated");
    uint32_t stored = 0;
    for (int i = 0; i < 4; i++) stored |= static_cast<uint32_t>(trailer[i]) << (8 * i);
    if (stored != crc) return makeError(ErrorCode::Corrupt, "Stored image checksum mismatch");
    return Status::Ok();
}

// The thumbnail of a stored picture, read from its file a row at a time.
Status thumbnailOfFile(IFileSystem& fs, const std::string& path, GrayImage& thumb) {
    GrayImage t;
    if (!t.create(kThumbWidth, kThumbHeight, 255)) return makeError(ErrorCode::OutOfMemory, "Not enough memory for a thumbnail");
    const Status st = fitStoredFile(fs, path, t, thumbPlacement);
    if (!st.ok()) return st;
    thumb = std::move(t);
    return Status::Ok();
}

// Writes a stored picture ("SOTG", as writeGrayFile) a band of rows at a time.
class GrayFileWriter : public GrayRowSink {
public:
    GrayFileWriter(IFileSystem& fs, const char* path) : fs_(fs), path_(path) {}
    Status begin(int width, int height) override {
        w_ = width;
        h_ = height;
        uint8_t header[8] = {'S', 'O', 'T', 'G', static_cast<uint8_t>(width & 0xFF), static_cast<uint8_t>((width >> 8) & 0xFF),
                             static_cast<uint8_t>(height & 0xFF), static_cast<uint8_t>((height >> 8) & 0xFF)};
        crc_ = crc32(header, 8);
        return fs_.writeFile(path_, header, 8);
    }
    Status rows(const uint8_t* px, int count) override {
        const size_t n = static_cast<size_t>(w_) * static_cast<size_t>(count);
        crc_ = crc32(px, n, crc_);
        rows_ += count;
        return fs_.appendFile(path_, px, n);
    }
    Status finish() {
        if (rows_ != h_) return makeError(ErrorCode::Corrupt, "The image could not be decoded (damaged or unsupported file)");
        uint8_t trailer[4];
        for (int i = 0; i < 4; i++) trailer[i] = static_cast<uint8_t>((crc_ >> (8 * i)) & 0xFF);
        return fs_.appendFile(path_, trailer, 4);
    }
    int width() const { return w_; }
    int height() const { return h_; }

private:
    IFileSystem& fs_;
    const char* path_;
    int w_ = 0, h_ = 0, rows_ = 0;
    uint32_t crc_ = 0;
};
}  // namespace

// The picture's rows go through the reduction straight into the thumbnail:
// no reduced copy is made beside it (the same pixels as resizing first).
Status makeThumbnail(const GrayImage& img, GrayImage& thumb) {
    if (img.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    GrayImage t;
    if (!t.create(kThumbWidth, kThumbHeight, 255)) return makeError(ErrorCode::OutOfMemory, "Not enough memory for a thumbnail");
    int w = 0, h = 0, ox = 0, oy = 0;
    thumbPlacement(img.width(), img.height(), w, h, ox, oy);
    RowResizer rs;
    if (!rs.begin(img.width(), img.height(), t, ox, oy, w, h)) return makeError(ErrorCode::OutOfMemory, "Not enough memory for a thumbnail");
    for (int y = 0; y < img.height(); y++) rs.addRow(img.data() + static_cast<size_t>(y) * static_cast<size_t>(img.width()));
    thumb = std::move(t);
    return Status::Ok();
}

Status Library::init() {
    problems_.clear();
    artworks_.clear();
    jobs_.clear();
    history_.clear();
    managed_.clear();
    thumbId_.clear();
    // The kept thumbnail's block, made with the lists of the start (see thumbPx_).
    if (!thumbPx_) thumbPx_.reset(new (std::nothrow) uint8_t[static_cast<size_t>(kThumbWidth) * kThumbHeight]);
    for (const char* d : {"/art", "/jobs", "/cfg", "/tmp"}) {
        Status st = fs_.makeDir(d);
        if (!st.ok()) return st;
    }
    int leftovers = removeTempFiles(fs_, "/art") + removeTempFiles(fs_, "/jobs") + removeTempFiles(fs_, "/cfg");
    if (leftovers) log_.logf(LogLevel::Warn, "storage", "Removed %d incomplete file(s) left by an interrupted write", leftovers);
    clearTemp();

    // Id counters. A missing/damaged counter file is rebuilt from the stored ids.
    std::string payload;
    Json ids;
    if (readSealed(fs_, "/cfg/ids", payload).ok() && Json::parse(payload, ids)) {
        nextArt_ = static_cast<uint32_t>(std::max<long long>(1, ids.get("art").asInt(1)));
        nextJob_ = static_cast<uint32_t>(std::max<long long>(1, ids.get("job").asInt(1)));
    }
    auto bump = [](const std::string& id, uint32_t& next) {
        size_t dash = id.find('-');
        if (dash == std::string::npos) return;
        unsigned n = 0;
        if (sscanf(id.c_str() + dash + 1, "%u", &n) == 1 && n >= next) next = n + 1;
    };

    std::vector<FileInfo> entries;
    fs_.list("/art", entries);
    for (const auto& e : entries) {
        if (e.isDir || !endsWith(e.name, ".meta")) continue;
        std::string id = e.name.substr(0, e.name.size() - 5);
        ArtworkMeta m;
        Json j;
        Status st = readSealed(fs_, "/art/" + e.name, payload);
        if (st.ok() && !Json::parse(payload, j)) st = makeError(ErrorCode::Corrupt, "invalid JSON");
        if (st.ok()) st = ArtworkMeta::fromJson(j, m);
        if (st.ok() && m.id != id) st = makeError(ErrorCode::Corrupt, "id mismatch");
        if (st.ok() && !fs_.exists(artPath(id, ".gray"))) st = makeError(ErrorCode::Corrupt, "image data missing");
        if (!st.ok()) {
            problems_.push_back("Artwork '" + id + "' is damaged and was skipped: " + st.message);
            log_.log(LogLevel::Error, "storage", problems_.back());
            continue;
        }
        bump(m.id, nextArt_);
        artworks_.push_back(m);
    }
    fs_.list("/jobs", entries);
    for (const auto& e : entries) {
        if (e.isDir || !endsWith(e.name, ".sotj")) continue;
        std::string id = e.name.substr(0, e.name.size() - 5);
        JobSummary s;
        Status st = isSafeId(id) ? indexJob(id, s) : makeError(ErrorCode::Corrupt, "invalid file name");
        if (!st.ok()) {
            problems_.push_back("Job '" + id + "' is damaged and was skipped: " + st.message);
            log_.log(LogLevel::Error, "storage", problems_.back());
            continue;
        }
        bump(s.id, nextJob_);
        jobs_.push_back(s);
    }
    std::sort(jobs_.begin(), jobs_.end(), [](const JobSummary& a, const JobSummary& b) { return a.id > b.id; });

    Json h;
    if (fs_.exists("/cfg/history")) {
        if (readSealed(fs_, "/cfg/history", payload).ok() && Json::parse(payload, h) && h.isArray()) {
            for (const Json& item : h.items()) {
                HistoryEntry e;
                e.jobId = item.get("job_id").asString("");
                e.jobName = item.get("job_name").asString("");
                e.result = item.get("result").asString("");
                e.when = item.get("when").asInt(0);
                e.seconds = item.get("seconds").asDouble(0);
                e.percent = static_cast<int>(item.get("percent").asInt(0));
                history_.push_back(e);
            }
        } else {
            problems_.push_back("The job history was damaged and has been reset");
            log_.log(LogLevel::Warn, "storage", problems_.back());
        }
    }
    Json managed;
    if (fs_.exists("/cfg/managed_jobs")) {
        if (readSealed(fs_, "/cfg/managed_jobs", payload).ok() && Json::parse(payload, managed) && managed.isArray()) {
            for (const Json& item : managed.items()) {
                const std::string id = item.asString("");
                if (findJob(id) && !isManagedJob(id)) managed_.push_back(id);   // stale ids are dropped
            }
        } else {
            // Unreadable: no job counts as managed, so the retention rule removes nothing.
            problems_.push_back("The list of simple-mode jobs was damaged; all jobs are kept");
            log_.log(LogLevel::Warn, "storage", problems_.back());
        }
    }
    return Status::Ok();
}

bool Library::isManagedJob(const std::string& id) const {
    return !id.empty() && std::find(managed_.begin(), managed_.end(), id) != managed_.end();
}

Status Library::setManagedJob(const std::string& id, bool managed) {
    if (managed && !findJob(id)) return makeError(ErrorCode::NotFound, "No such job");
    const bool has = isManagedJob(id);
    if (managed == has) return Status::Ok();
    std::vector<std::string> next = managed_;
    if (managed) next.push_back(id);
    else next.erase(std::remove(next.begin(), next.end(), id), next.end());
    std::swap(managed_, next);
    Status st = saveManaged();
    if (!st.ok()) std::swap(managed_, next);   // keep memory and storage in step
    return st;
}

Status Library::saveManaged() {
    Json arr = Json::array();
    for (const auto& id : managed_) arr.push(Json(id));
    return writeSealed(fs_, "/cfg/managed_jobs", arr.dump());
}

std::vector<const ArtworkMeta*> Library::filtered(ArtworkFilter f) const {
    std::vector<const ArtworkMeta*> out;
    for (const auto& a : artworks_) {
        if (f == ArtworkFilter::Favorites && !a.favorite) continue;
        if (f == ArtworkFilter::Drawn && a.drawnCount == 0) continue;
        out.push_back(&a);
    }
    // Newest first; ids break ties so the order is stable without a clock.
    std::sort(out.begin(), out.end(), [](const ArtworkMeta* a, const ArtworkMeta* b) {
        return a->created != b->created ? a->created > b->created : a->id > b->id;
    });
    if (f == ArtworkFilter::Recent && out.size() > 8) out.resize(8);
    return out;
}

const ArtworkMeta* Library::find(const std::string& id) const {
    for (const auto& a : artworks_)
        if (a.id == id) return &a;
    return nullptr;
}

ArtworkMeta* Library::findMutable(const std::string& id) {
    for (auto& a : artworks_)
        if (a.id == id) return &a;
    return nullptr;
}

std::string Library::newId(const char* prefix, const char* counterKey) {
    uint32_t& next = strcmp(counterKey, "art") == 0 ? nextArt_ : nextJob_;
    char buf[24];
    snprintf(buf, sizeof(buf), "%s-%04u", prefix, static_cast<unsigned>(next));
    next++;
    Json ids = Json::object();
    ids.set("art", nextArt_).set("job", nextJob_);
    writeSealed(fs_, "/cfg/ids", ids.dump());   // best effort; init() re-derives from stored ids
    return buf;
}

std::string Library::newJobId() { return newId("job", "job"); }

Status Library::writeMeta(const ArtworkMeta& m) { return writeSealed(fs_, artPath(m.id, ".meta"), m.toJson().dump()); }

template <typename WriteImages>
Status Library::storeFiles(ArtworkMeta& meta, int w, int h, uint64_t imageBytes, WriteImages&& writeImages, const uint8_t* original, size_t originalLen,
                           IReadStream* originalStream, std::unique_ptr<IReadStream>* lateOriginal) {
    uint64_t total = fs_.totalBytes(), used = fs_.usedBytes();
    if (used + imageBytes + 1024 + kReserveBytes > total) return makeError(ErrorCode::StorageFull, "Not enough free storage for this artwork");
    meta.id = newId("art", "art");
    meta.width = w;
    meta.height = h;
    // Data files first, metadata last: an artwork exists once its .meta does.
    Status st = writeImages(artPath(meta.id, ".gray"), artPath(meta.id, ".thumb"));
    if (lateOriginal && !originalStream) originalStream = lateOriginal->get();
    if (st.ok() && meta.isVector()) {
        // An SVG artwork is drawn from its SVG: it is kept, or the artwork is not stored.
        if (originalStream) {
            st = copyToFile(fs_, *originalStream, artPath(meta.id, ".orig"), kReserveBytes, kCopyChunk);
        } else if (original && originalLen) {
            st = fs_.usedBytes() + originalLen + kReserveBytes <= total ? atomicWrite(fs_, artPath(meta.id, ".orig"), original, originalLen)
                                                                       : makeError(ErrorCode::StorageFull, "Not enough free storage for this artwork");
        } else {
            st = makeError(ErrorCode::InvalidArgument, "An SVG artwork needs its SVG");
        }
    } else if (st.ok() && original && originalLen) {
        // The original is optional: keep it only when comfortable space remains.
        if (fs_.usedBytes() + originalLen + kReserveBytes * 2 <= total && atomicWrite(fs_, artPath(meta.id, ".orig"), original, originalLen).ok()) {
            // format already set by the caller
        } else {
            meta.originalFormat.clear();
        }
    } else {
        meta.originalFormat.clear();
    }
    if (st.ok()) st = writeMeta(meta);
    if (!st.ok()) {
        for (const char* ext : {".gray", ".thumb", ".orig", ".meta"})
            if (fs_.exists(artPath(meta.id, ext))) fs_.remove(artPath(meta.id, ext));
        return st;
    }
    artworks_.push_back(meta);
    return Status::Ok();
}

Status Library::storeImage(const GrayImage& img, ArtworkMeta& meta, const uint8_t* original, size_t originalLen, IReadStream* originalStream) {
    if (artworks_.size() >= kMaxArtworks) return makeError(ErrorCode::StorageFull, "The library is full (" + std::to_string(kMaxArtworks) + " artworks). Delete some artwork first");
    // Reduce to the stored size only when needed (no copy otherwise).
    GrayImage reduced;
    const GrayImage* norm = &img;
    Status st;
    if (std::max(img.width(), img.height()) > limits_.maxNormalizedDim) {
        st = fitWithin(img, limits_.maxNormalizedDim, reduced);
        if (!st.ok()) return st;
        norm = &reduced;
    }
    GrayImage thumb;
    st = makeThumbnail(*norm, thumb);
    if (!st.ok()) return st;
    return storeFiles(
        meta, norm->width(), norm->height(), norm->size() + thumb.size(),
        [&](const std::string& gray, const std::string& small) {
            Status s = writeGrayFile(fs_, gray, *norm);
            return s.ok() ? writeGrayFile(fs_, small, thumb) : s;
        },
        original, originalLen, originalStream);
}

namespace {
const char* kStagedGray = "/tmp/import.gray";
const char* kStagedThumb = "/tmp/import.thumb";
const size_t kStagedChunk = 1024;   // copied beside the card's buffers and the upload
}  // namespace

Status Library::storeStaged(GrayImage& img, ArtworkMeta& meta, const uint8_t* original, size_t originalLen) {
    if (artworks_.size() >= kMaxArtworks) return makeError(ErrorCode::StorageFull, "The library is full (" + std::to_string(kMaxArtworks) + " artworks). Delete some artwork first");
    int w = 0, h = 0;
    uint64_t bytes = 0;
    {
        GrayImage reduced;
        if (std::max(img.width(), img.height()) > limits_.maxNormalizedDim) {
            Status st = fitWithin(img, limits_.maxNormalizedDim, reduced);
            if (!st.ok()) return st;
            img = std::move(reduced);
        }
        GrayImage thumb;
        Status st = makeThumbnail(img, thumb);
        if (!st.ok()) return st;
        (void)staging_->makeDir("/tmp");
        st = writeGrayFile(*staging_, kStagedGray, img);
        if (st.ok()) st = writeGrayFile(*staging_, kStagedThumb, thumb);
        w = img.width();
        h = img.height();
        bytes = img.size() + thumb.size();
        img.clear();
        if (!st.ok()) {
            (void)staging_->remove(kStagedGray);
            (void)staging_->remove(kStagedThumb);
            return st;
        }
    }
    return commitStaged(meta, w, h, bytes, original, originalLen);
}

Status Library::storeStagedRows(const uint8_t* data, size_t len, ArtworkMeta& meta, ImageInfo& info) {
    if (artworks_.size() >= kMaxArtworks) return makeError(ErrorCode::StorageFull, "The library is full (" + std::to_string(kMaxArtworks) + " artworks). Delete some artwork first");
    (void)staging_->makeDir("/tmp");
    GrayFileWriter picture(*staging_, kStagedGray);
    Status st = decodeImageRows(data, len, limits_, picture, &info);
    if (st.code == ErrorCode::Unsupported) {
        (void)staging_->remove(kStagedGray);
        return st;
    }
    if (st.ok()) st = picture.finish();
    // The thumbnail from the staged picture: its 3 KB, a row and the open
    // rows of the reduction are all that is held.
    GrayImage thumb;
    if (st.ok()) st = thumbnailOfFile(*staging_, kStagedGray, thumb);
    if (st.ok()) st = writeGrayFile(*staging_, kStagedThumb, thumb);
    const uint64_t bytes = static_cast<uint64_t>(picture.width()) * static_cast<uint64_t>(picture.height()) + thumb.size();
    thumb.clear();
    if (!st.ok()) {
        (void)staging_->remove(kStagedGray);
        (void)staging_->remove(kStagedThumb);
        return st;
    }
    return commitStaged(meta, picture.width(), picture.height(), bytes, data, len);
}

Status Library::commitStaged(ArtworkMeta& meta, int w, int h, uint64_t bytes, const uint8_t* original, size_t originalLen) {
    // Only now the memory card: its buffers take the picture's place.
    Status st = storeFiles(
        meta, w, h, bytes,
        [&](const std::string& gray, const std::string& small) {
            const char* from[2] = {kStagedGray, kStagedThumb};
            const std::string* to[2] = {&gray, &small};
            for (int k = 0; k < 2; k++) {
                std::unique_ptr<IReadStream> in = staging_->openRead(from[k]);
                if (!in) return makeError(ErrorCode::IoError, "The imported picture could not be read back");
                Status s = copyToFile(fs_, *in, *to[k], 0, kStagedChunk);
                if (!s.ok()) return s;
            }
            return Status::Ok();
        },
        original, originalLen, nullptr);
    (void)staging_->remove(kStagedGray);
    (void)staging_->remove(kStagedThumb);
    return st;
}

Status Library::importImage(const uint8_t* data, size_t len, const std::string& name, int64_t now, ArtworkMeta& out) {
    if (looksLikeSvg(data, len)) {
        // Read once: checked, and its lines drawn as its picture at the stored size.
        GrayImage img;
        SvgReadStats stats;
        MemoryReadStream in(data, len);
        Status st = renderSvg(in, limits_.maxNormalizedDim, limits_.maxSvgShapePoints, img, &stats);
        if (!st.ok()) return st;
        ArtworkMeta m;
        m.name = sanitizeName(name);
        m.created = now;
        m.originalFormat = "svg";
        st = storeImage(img, m, data, len);
        if (!st.ok()) return st;
        log_.logf(LogLevel::Info, "storage", "Imported '%s' (SVG, %u lines, %u points) as %s", m.name.c_str(), static_cast<unsigned>(stats.strokes),
                  static_cast<unsigned>(stats.points), m.id.c_str());
        out = m;
        return Status::Ok();
    }
    // Through the internal store when the artwork store is a memory card:
    // the card rests while the picture is decoded (REQ-CHAT-20261205-017).
    // A baseline JPEG (what the browser sends a small device) goes there a
    // band of rows at a time; anything else is decoded whole first.
    ArtworkMeta m;
    m.name = sanitizeName(name);
    m.created = now;
    ImageInfo info;
    Status st = makeError(ErrorCode::Unsupported, "");
    if (staging_) {
        fs_.relax();
        m.originalFormat = imageFormatName(ImageFormat::Jpeg);
        st = storeStagedRows(data, len, m, info);
    }
    if (st.code == ErrorCode::Unsupported) {
        GrayImage img;
        st = decodeImage(data, len, limits_, img, &info);
        if (!st.ok()) return st;
        m.originalFormat = imageFormatName(info.format);
        st = staging_ ? storeStaged(img, m, data, len) : storeImage(img, m, data, len);
    }
    if (!st.ok()) return st;
    log_.logf(LogLevel::Info, "storage", "Imported '%s' (%dx%d %s) as %s", m.name.c_str(), info.width, info.height, imageFormatName(info.format), m.id.c_str());
    out = m;
    return Status::Ok();
}

Status Library::addImage(const GrayImage& img, const std::string& name, int64_t now, ArtworkMeta& out) {
    if (img.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    ArtworkMeta m;
    m.name = sanitizeName(name);
    m.created = now;
    Status st = storeImage(img, m, nullptr, 0);
    if (st.ok()) out = m;
    return st;
}

Status Library::addVectorImage(const GrayImage& img, IReadStream& svg, const std::string& name, int64_t now, ArtworkMeta& out) {
    if (img.empty()) return makeError(ErrorCode::InvalidArgument, "Empty image");
    ArtworkMeta m;
    m.name = sanitizeName(name);
    m.created = now;
    m.originalFormat = "svg";
    Status st = storeImage(img, m, nullptr, 0, &svg);
    if (st.ok()) out = m;
    return st;
}

// The picture's file is read twice, a row or a piece at a time: once for the
// thumbnail, which also verifies its checksum before anything of it is
// stored, and once to copy it. Two files of a store are open at the most:
// the source and, for each piece, the copy; the line drawing is opened when
// the picture has been stored.
Status Library::addStoredPicture(IFileSystem& from, const std::string& path, const std::string& svgPath, const std::string& name, int64_t now,
                                 ArtworkMeta& out) {
    if (artworks_.size() >= kMaxArtworks) return makeError(ErrorCode::StorageFull, "The library is full (" + std::to_string(kMaxArtworks) + " artworks). Delete some artwork first");
    int w = 0, h = 0;
    {
        std::unique_ptr<IReadStream> in = from.openRead(path);
        if (!in) return makeError(ErrorCode::NotFound, "File not found: " + path);
        uint8_t header[8];
        const Status st = readGrayHeader(*in, header, w, h);
        if (!st.ok()) return st;
    }
    if (std::max(w, h) > limits_.maxNormalizedDim) return makeError(ErrorCode::TooLarge, "The picture is larger than this device stores");
    GrayImage thumb;
    Status st = thumbnailOfFile(from, path, thumb);
    if (!st.ok()) return st;
    ArtworkMeta m;
    m.name = sanitizeName(name);
    m.created = now;
    if (!svgPath.empty()) m.originalFormat = "svg";
    std::unique_ptr<IReadStream> svg;
    st = storeFiles(
        m, w, h, static_cast<uint64_t>(w) * static_cast<uint64_t>(h) + thumb.size(),
        [&](const std::string& gray, const std::string& small) {
            Status s;
            {
                std::unique_ptr<IReadStream> in = from.openRead(path);
                if (!in) return makeError(ErrorCode::IoError, "The picture could not be read");
                s = copyToFile(fs_, *in, gray, 0, kCopyChunk);
            }
            if (s.ok()) s = writeGrayFile(fs_, small, thumb);
            thumb.clear();
            if (s.ok() && !svgPath.empty()) {
                svg = from.openRead(svgPath);
                if (!svg) s = makeError(ErrorCode::IoError, "The line drawing could not be read");
            }
            return s;
        },
        nullptr, 0, nullptr, &svg);
    if (st.ok()) out = m;
    return st;
}

Status Library::attachSvg(const std::string& id, IReadStream& svg) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (m->isVector()) return Status::Ok();
    if (!m->originalFormat.empty()) return makeError(ErrorCode::InvalidState, "The artwork has an original image of its own");
    Status st = copyToFile(fs_, svg, artPath(id, ".orig"), kReserveBytes, kCopyChunk);
    if (!st.ok()) return st;
    ArtworkMeta next = *m;
    next.originalFormat = "svg";
    st = writeMeta(next);
    if (!st.ok()) {
        fs_.remove(artPath(id, ".orig"));
        return st;
    }
    *m = next;
    return Status::Ok();
}

Status Library::replaceSvg(const std::string& id, IReadStream& svg) {
    const ArtworkMeta* m = find(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (!m->isVector()) return makeError(ErrorCode::InvalidState, "The artwork is not drawn from an SVG");
    return copyToFile(fs_, svg, artPath(id, ".orig"), kReserveBytes, kCopyChunk);
}

Status Library::dropOriginal(const std::string& id) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (m->originalFormat.empty()) return Status::Ok();
    if (m->isVector()) return makeError(ErrorCode::InvalidState, "An SVG artwork is drawn from its original");
    ArtworkMeta next = *m;
    next.originalFormat.clear();
    Status st = writeMeta(next);   // the record first: a file left behind is only space
    if (!st.ok()) return st;
    *m = next;
    if (fs_.exists(artPath(id, ".orig"))) fs_.remove(artPath(id, ".orig"));
    return Status::Ok();
}

std::unique_ptr<IReadStream> Library::openOriginal(const std::string& id) {
    const ArtworkMeta* m = find(id);
    if (!m || m->originalFormat.empty()) return nullptr;
    return fs_.openRead(artPath(id, ".orig"));
}

std::string Library::imageFile(const std::string& id) const { return artPath(id, ".gray"); }

std::unique_ptr<IReadStream> Library::openImage(const std::string& id) {
    if (!find(id)) return nullptr;
    return fs_.openRead(artPath(id, ".gray"));
}

Status Library::loadImage(const std::string& id, GrayImage& out) {
    if (!find(id)) return makeError(ErrorCode::NotFound, "No such artwork");
    return readGrayFile(fs_, artPath(id, ".gray"), out);
}

Status Library::loadImageFitting(const std::string& id, PictureRoom room, void* roomCtx, GrayImage& out, bool* reduced) {
    if (!find(id)) return makeError(ErrorCode::NotFound, "No such artwork");
    return readGrayFileFitting(fs_, artPath(id, ".gray"), room, roomCtx, out, reduced);
}

Status Library::loadImageInto(const std::string& id, GrayImage& canvas, uint8_t fill) {
    if (!find(id)) return makeError(ErrorCode::NotFound, "No such artwork");
    if (canvas.empty()) return makeError(ErrorCode::InvalidArgument, "No canvas for the picture");
    memset(canvas.data(), fill, canvas.size());
    const int cw = canvas.width(), ch = canvas.height();
    const Status st = fitStoredFile(fs_, artPath(id, ".gray"), canvas, [cw, ch](int iw, int ih, int& w, int& h, int& ox, int& oy) {
        const double f = std::min({1.0, static_cast<double>(cw) / iw, static_cast<double>(ch) / ih});
        w = f >= 1.0 ? iw : std::min(std::max(1, static_cast<int>(iw * f + 0.5)), cw);
        h = f >= 1.0 ? ih : std::min(std::max(1, static_cast<int>(ih * f + 0.5)), ch);
        ox = (cw - w) / 2;
        oy = (ch - h) / 2;
    });
    // A screen's read: the memory card rests at once instead of after its
    // idle seconds, so that its buffers (about 20 KB) are not in the heap
    // while whatever comes next (a conversion, an upload) places itself.
    fs_.relax();
    return st;
}

Status Library::loadThumb(const std::string& id, GrayImage& out) {
    if (!find(id)) return makeError(ErrorCode::NotFound, "No such artwork");
    if (id == thumbId_ && thumbTo(out)) return Status::Ok();
    Status st = readGrayFile(fs_, artPath(id, ".thumb"), out);
    if (!st.ok()) {   // a missing/damaged thumbnail is rebuilt from the image
        GrayImage img;
        st = loadImage(id, img);
        if (!st.ok()) return st;
        st = makeThumbnail(img, out);
    }
    if (st.ok()) keepThumb(id, out);
    return st;
}

bool Library::thumbTo(GrayImage& out) const {
    if (!thumbPx_ || thumbW_ <= 0 || thumbH_ <= 0 || !out.create(thumbW_, thumbH_)) return false;
    memcpy(out.data(), thumbPx_.get(), out.size());
    return true;
}

void Library::keepThumb(const std::string& id, const GrayImage& img) {
    thumbId_.clear();
    if (!thumbPx_ || img.empty() || img.width() > kThumbWidth || img.height() > kThumbHeight) return;
    memcpy(thumbPx_.get(), img.data(), img.size());
    thumbW_ = img.width();
    thumbH_ = img.height();
    thumbId_ = id;
}

Status Library::loadOriginal(const std::string& id, std::string& data) {
    const ArtworkMeta* m = find(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (m->originalFormat.empty()) return makeError(ErrorCode::NotFound, "The original image was not kept");
    return fs_.readFile(artPath(id, ".orig"), data, limits_.maxUploadBytes);
}

Status Library::rename(const std::string& id, const std::string& name) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (!isValidName(name)) return makeError(ErrorCode::InvalidArgument, "Invalid name (1-40 characters, no slashes)");
    ArtworkMeta next = *m;
    next.name = name;
    Status st = writeMeta(next);
    if (st.ok()) *m = next;
    return st;
}

Status Library::setParent(const std::string& id, const std::string& parentId) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (parentId.size() > 64) return makeError(ErrorCode::InvalidArgument, "Invalid parent");
    ArtworkMeta next = *m;
    next.parentId = parentId;
    Status st = writeMeta(next);
    if (st.ok()) *m = next;
    return st;
}

Status Library::setFavorite(const std::string& id, bool favorite) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    ArtworkMeta next = *m;
    next.favorite = favorite;
    Status st = writeMeta(next);
    if (st.ok()) *m = next;
    return st;
}

Status Library::duplicate(const std::string& id, const std::string& name, int64_t now, const ConversionSettings* settings, ArtworkMeta& out) {
    const ArtworkMeta* src = find(id);
    if (!src) return makeError(ErrorCode::NotFound, "No such artwork");
    GrayImage img;
    Status st = loadImage(id, img);
    if (!st.ok()) return st;
    ArtworkMeta m;
    m.name = sanitizeName(name.empty() ? src->name + " copy" : name);
    m.created = now;
    m.processed = settings ? true : src->processed;
    m.settings = settings ? *settings : src->settings;
    m.parentId = id;
    if (src->isVector()) {   // the copy is drawn from the same SVG: it gets its own
        std::unique_ptr<IReadStream> svg = openOriginal(id);
        if (!svg) return makeError(ErrorCode::IoError, "The SVG of the artwork could not be read");
        m.originalFormat = "svg";
        st = storeImage(img, m, nullptr, 0, svg.get());
    } else {
        st = storeImage(img, m, nullptr, 0);
    }
    if (st.ok()) out = m;
    return st;
}

Status Library::remove(const std::string& id) {
    if (!find(id)) return makeError(ErrorCode::NotFound, "No such artwork");
    // Metadata first: without it the artwork no longer exists, whatever happens next.
    Status st = fs_.remove(artPath(id, ".meta"));
    if (!st.ok()) return st;
    if (id == thumbId_) thumbId_.clear();
    for (const char* ext : {".gray", ".thumb", ".orig"})
        if (fs_.exists(artPath(id, ext))) fs_.remove(artPath(id, ext));
    artworks_.erase(std::remove_if(artworks_.begin(), artworks_.end(), [&](const ArtworkMeta& a) { return a.id == id; }), artworks_.end());
    log_.logf(LogLevel::Info, "storage", "Deleted artwork %s", id.c_str());
    return Status::Ok();
}

Status Library::saveConversion(const std::string& id, const ConversionSettings& s) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (!isCompatible(s.algorithm(), s.style())) return makeError(ErrorCode::InvalidArgument, "The style cannot draw the selected algorithm");
    ArtworkMeta next = *m;
    next.settings = s;
    next.processed = true;
    Status st = writeMeta(next);
    if (st.ok()) *m = next;
    return st;
}

Status Library::markDrawn(const std::string& id, int64_t now) {
    ArtworkMeta* m = findMutable(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    ArtworkMeta next = *m;
    next.drawnCount++;
    next.lastDrawn = now;
    Status st = writeMeta(next);
    if (st.ok()) *m = next;
    return st;
}

const JobSummary* Library::findJob(const std::string& id) const {
    for (const auto& j : jobs_)
        if (j.id == id) return &j;
    return nullptr;
}

Status Library::indexJob(const std::string& id, JobSummary& out) {
    std::unique_ptr<IReadStream> in = fs_.openRead(jobPath(id));
    if (!in) return makeError(ErrorCode::NotFound, "No such job");
    JobHeader h;
    JobLayout layout;
    Status st = readJobHeader(*in, h, layout);   // full validation happens before execution
    if (!st.ok()) return st;
    if (h.id != id) return makeError(ErrorCode::Corrupt, "id mismatch");
    out.id = h.id;
    out.name = h.name;
    out.artworkId = h.artworkId;
    out.created = h.created;
    out.width = h.width;
    out.height = h.height;
    out.pointCount = h.pointCount;
    out.pathLength = h.pathLength;
    out.estimatedSeconds = h.estimatedSeconds;
    out.algorithm = algorithmKey(h.settings.algorithm());
    out.style = styleKey(h.settings.style());
    out.bytes = in->size();
    return Status::Ok();
}

Status Library::saveJob(const DrawingJob& job) {
    if (!isSafeId(job.header.id)) return makeError(ErrorCode::InvalidArgument, "Invalid job id");
    Status st = validateJob(job, nullptr);
    if (!st.ok()) return st;
    return importJob(serializeJob(job), nullptr, true);
}

Status Library::importJob(const std::string& data, JobSummary* out, bool linkArtwork) {
    if (data.size() > limits_.maxJobBytes)
        return makeError(ErrorCode::TooLarge, "The job is too large to store (" + formatBytes(data.size()) + ", limit " + formatBytes(limits_.maxJobBytes) + ")");
    JobHeader h;
    {
        StringReadStream in(data);
        Status st = validateJobStream(in, nullptr, &h);
        if (!st.ok()) return st;
    }
    const bool replacing = findJob(h.id) != nullptr;
    if (!replacing && jobs_.size() >= kMaxJobs) return makeError(ErrorCode::StorageFull, "The job list is full (" + std::to_string(kMaxJobs) + "). Delete some jobs first");
    if (fs_.usedBytes() + data.size() + 4096 > fs_.totalBytes()) return makeError(ErrorCode::StorageFull, "Not enough free storage for this job");
    Status st = atomicWrite(fs_, jobPath(h.id), data.data(), data.size());
    if (!st.ok()) return st;
    return adoptJob(h.id, h.artworkId, linkArtwork, out);
}

Status Library::adoptJob(const std::string& id, const std::string& artworkId, bool linkArtwork, JobSummary* out) {
    JobSummary s;
    Status st = indexJob(id, s);
    if (!st.ok()) return st;
    jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(), [&](const JobSummary& j) { return j.id == id; }), jobs_.end());
    jobs_.insert(jobs_.begin(), s);
    if (ArtworkMeta* m = linkArtwork ? findMutable(artworkId) : nullptr) {
        ArtworkMeta next = *m;
        next.jobId = id;
        if (writeMeta(next).ok()) *m = next;
    }
    log_.logf(LogLevel::Info, "storage", "Saved job %s (%u points, %s)", id.c_str(), static_cast<unsigned>(s.pointCount), formatBytes(s.bytes).c_str());
    if (out) *out = s;
    return Status::Ok();
}

Status Library::saveJobFromPath(const JobHeader& header, const PathStore& path, const MachineProfile* machine, JobSummary* out) {
    if (!isSafeId(header.id)) return makeError(ErrorCode::InvalidArgument, "Invalid job id");
    if (path.points() < 2) return makeError(ErrorCode::InvalidState, "There is no drawing path to save");
    if (path.points() > kMaxJobPoints)
        return makeError(ErrorCode::TooLarge, "The drawing has " + std::to_string(path.points()) + " points; a job holds at most " + std::to_string(kMaxJobPoints));
    const bool replacing = findJob(header.id) != nullptr;
    if (!replacing && jobs_.size() >= kMaxJobs) return makeError(ErrorCode::StorageFull, "The job list is full (" + std::to_string(kMaxJobs) + "). Delete some jobs first");
    const std::string prefix = jobFilePrefix(header, path.points(), static_cast<uint32_t>(path.bytes()));
    const uint64_t need = prefix.size() + path.bytes() + 4;
    if (fs_.usedBytes() + need + 4096 > fs_.totalBytes())
        return makeError(ErrorCode::StorageFull, "Not enough free storage for this job (" + formatBytes(need) + " needed); delete artwork or jobs");
    std::unique_ptr<IReadStream> in = path.openBytes();
    if (!in || in->size() != path.bytes()) return makeError(ErrorCode::IoError, "The drawing path could not be read back");

    const std::string tmp = jobPath(header.id) + ".tmp";
    Status st = fs_.writeFile(tmp, prefix.data(), prefix.size());
    uint32_t crc = crc32(prefix.data(), prefix.size());
    {
        std::vector<uint8_t> buf(2048);
        uint64_t left = path.bytes();
        while (st.ok() && left > 0) {
            size_t got = in->read(buf.data(), left < buf.size() ? static_cast<size_t>(left) : buf.size());
            if (got == 0) {
                st = makeError(ErrorCode::IoError, "The drawing path could not be read back");
                break;
            }
            crc = crc32(buf.data(), got, crc);
            st = fs_.appendFile(tmp, buf.data(), got);
            left -= got;
        }
    }
    in.reset();
    if (st.ok()) {
        const uint8_t tail[4] = {static_cast<uint8_t>(crc & 0xFF), static_cast<uint8_t>((crc >> 8) & 0xFF), static_cast<uint8_t>((crc >> 16) & 0xFF),
                                 static_cast<uint8_t>((crc >> 24) & 0xFF)};
        st = fs_.appendFile(tmp, tail, 4);
    }
    // Nothing unchecked becomes a job: the file just written is validated in full.
    if (st.ok()) {
        std::unique_ptr<IReadStream> written = fs_.openRead(tmp);
        st = written ? validateJobStream(*written, machine, nullptr) : makeError(ErrorCode::IoError, "The job could not be read back");
    }
    if (st.ok()) st = fs_.rename(tmp, jobPath(header.id));
    if (!st.ok()) {
        fs_.remove(tmp);
        return st;
    }
    return adoptJob(header.id, header.artworkId, true, out);
}

std::unique_ptr<IReadStream> Library::openJob(const std::string& id) {
    if (!isSafeId(id) || !findJob(id)) return nullptr;
    return fs_.openRead(jobPath(id));
}

Status Library::readJob(const std::string& id, std::string& data) {
    if (!isSafeId(id) || !findJob(id)) return makeError(ErrorCode::NotFound, "No such job");
    return fs_.readFile(jobPath(id), data, limits_.maxJobBytes + 1024);
}

Status Library::removeJob(const std::string& id) {
    if (!isSafeId(id) || !findJob(id)) return makeError(ErrorCode::NotFound, "No such job");
    Status st = fs_.remove(jobPath(id));
    if (!st.ok()) return st;
    jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(), [&](const JobSummary& j) { return j.id == id; }), jobs_.end());
    if (isManagedJob(id)) setManagedJob(id, false);   // best effort: init() drops stale ids anyway
    for (auto& a : artworks_) {
        if (a.jobId != id) continue;
        ArtworkMeta next = a;
        next.jobId.clear();
        if (writeMeta(next).ok()) a = next;
    }
    return Status::Ok();
}

Status Library::saveHistory() {
    Json arr = Json::array();
    for (const auto& e : history_) {
        Json j = Json::object();
        j.set("job_id", e.jobId).set("job_name", e.jobName).set("result", e.result);
        j.set("when", static_cast<long long>(e.when)).set("seconds", e.seconds).set("percent", e.percent);
        arr.push(j);
    }
    return writeSealed(fs_, "/cfg/history", arr.dump());
}

Status Library::addHistory(const HistoryEntry& e) {
    history_.insert(history_.begin(), e);
    if (history_.size() > kMaxHistory) history_.resize(kMaxHistory);
    return saveHistory();
}

Status Library::setRunMarker(const std::string& jobId, const std::string& jobName) {
    Json j = Json::object();
    j.set("job_id", jobId).set("job_name", jobName);
    return writeSealed(fs_, "/cfg/running", j.dump());
}

Status Library::clearRunMarker() {
    if (!fs_.exists("/cfg/running")) return Status::Ok();
    return fs_.remove("/cfg/running");
}

bool Library::takeInterruptedRun(std::string& jobId, std::string& jobName) {
    if (!fs_.exists("/cfg/running")) return false;
    std::string payload;
    Json j;
    jobId.clear();
    jobName = "Unknown job";
    if (readSealed(fs_, "/cfg/running", payload).ok() && Json::parse(payload, j)) {
        jobId = j.get("job_id").asString("");
        jobName = j.get("job_name").asString("Unknown job");
    }
    fs_.remove("/cfg/running");
    return true;
}

StorageUsage Library::usage() {
    StorageUsage u;
    u.total = fs_.totalBytes();
    u.used = fs_.usedBytes();
    u.free = u.total > u.used ? u.total - u.used : 0;
    u.artworkCount = artworks_.size();
    u.jobCount = jobs_.size();
    return u;
}

int Library::clearTemp() {
    std::vector<FileInfo> entries;
    fs_.list("/tmp", entries);
    int n = 0;
    for (const auto& e : entries)
        if (!e.isDir && fs_.remove("/tmp/" + e.name).ok()) n++;
    return n;
}

Status Library::eraseAll() {
    for (const char* dir : {"/art", "/jobs", "/tmp"}) {
        std::vector<FileInfo> entries;
        fs_.list(dir, entries);
        for (const auto& e : entries)
            if (!e.isDir) fs_.remove(std::string(dir) + "/" + e.name);
    }
    for (const char* f : {"/cfg/history", "/cfg/ids", "/cfg/running", "/cfg/managed_jobs"})
        if (fs_.exists(f)) fs_.remove(f);
    thumbId_.clear();
    artworks_.clear();
    jobs_.clear();
    history_.clear();
    managed_.clear();
    managed_.clear();
    nextArt_ = nextJob_ = 1;
    return Status::Ok();
}

}  // namespace sot
