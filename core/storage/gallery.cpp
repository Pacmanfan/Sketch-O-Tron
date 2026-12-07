// Sketch-O-Tron — the built-in gallery (see gallery.h).
#include "storage/gallery.h"

#include <cmath>
#include <cstdlib>
#include <memory>

#include "common/util.h"
#include "storage/library.h"

namespace sot {

namespace {

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    while (true) {
        const size_t at = s.find(sep, start);
        out.push_back(s.substr(start, at == std::string::npos ? std::string::npos : at - start));
        if (at == std::string::npos) break;
        start = at + 1;
    }
    return out;
}

std::vector<std::string> list(const std::string& s) {
    std::vector<std::string> out;
    for (auto& item : split(s, ','))
        if (!item.empty()) out.push_back(item);
    return out;
}

uint32_t hashId(const std::string& id) {   // FNV-1a
    uint32_t h = 2166136261u;
    for (unsigned char c : id) h = (h ^ c) * 16777619u;
    return h;
}

bool parseInt(const std::string& s, long lo, long hi, long& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    if (!end || *end != '\0' || v < lo || v > hi) return false;
    out = v;
    return true;
}

}  // namespace

const char* difficultyKey(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return "easy";
        case Difficulty::Medium: return "medium";
        case Difficulty::Advanced: return "advanced";
    }
    return "medium";
}

const char* difficultyLabel(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return "Easy";
        case Difficulty::Medium: return "Medium";
        case Difficulty::Advanced: return "Advanced";
    }
    return "Medium";
}

bool Gallery::validId(const std::string& id) {
    if (id.empty() || id.size() > 40) return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    return true;
}

Status Gallery::parsePicture(const std::string& line, const std::vector<GalleryCategory>& categories, GalleryPicture& out,
                             uint16_t* categoryMask, std::vector<std::string>* unknownCategories) {
    const std::vector<std::string> f = split(line, '\t');
    if (f.empty() || f[0] != "P") return makeError(ErrorCode::InvalidArgument, "not a picture record");
    if (f.size() < 13) return makeError(ErrorCode::Corrupt, "a picture record has 13 fields, this one " + std::to_string(f.size()));
    GalleryPicture p;
    p.id = f[1];
    if (!validId(p.id)) return makeError(ErrorCode::Corrupt, "the id \"" + p.id + "\" is not 1 to 40 of a-z, 0-9, - and _");
    uint16_t mask = 0;
    p.categories = list(f[2]);
    for (const auto& key : p.categories) {
        size_t i = 0;
        while (i < categories.size() && categories[i].key != key) i++;
        if (i < categories.size()) mask = static_cast<uint16_t>(mask | (1u << i));
        else if (unknownCategories) unknownCategories->push_back(key);
    }
    p.name = f[3];
    if (p.name.empty() || p.name.size() > 80) return makeError(ErrorCode::Corrupt, p.id + ": the name is empty or longer than 80 characters");
    if (f[4] == "easy") p.difficulty = Difficulty::Easy;
    else if (f[4] == "medium") p.difficulty = Difficulty::Medium;
    else if (f[4] == "advanced") p.difficulty = Difficulty::Advanced;
    else return makeError(ErrorCode::Corrupt, p.id + ": the difficulty \"" + f[4] + "\" is not easy, medium or advanced");
    char* end = nullptr;
    p.minutes = std::strtof(f[5].c_str(), &end);
    if (f[5].empty() || !end || *end != '\0' || !std::isfinite(p.minutes) || p.minutes < 0)
        return makeError(ErrorCode::Corrupt, p.id + ": the drawing time \"" + f[5] + "\" is not a number of minutes");
    p.looks = list(f[6]);
    p.kind = f[7];
    const std::vector<std::string> size = split(f[8], 'x');
    long w = 0, h = 0;
    if (size.size() != 2 || !parseInt(size[0], 1, 4096, w) || !parseInt(size[1], 1, 4096, h))
        return makeError(ErrorCode::Corrupt, p.id + ": the size \"" + f[8] + "\" is not WIDTHxHEIGHT");
    p.width = static_cast<int>(w);
    p.height = static_cast<int>(h);
    for (const auto& flag : list(f[9]))
        if (flag == "starter") p.starter = true;
        else if (flag == "svg") p.svg = true;
    p.description = f[10];
    p.source = f[11];
    p.licence = f[12];
    if (categoryMask) *categoryMask = mask;
    out = std::move(p);
    return Status::Ok();
}

void Gallery::problem(const std::string& text) {
    if (problems_.size() < 32) problems_.push_back("Gallery: " + text);
}

Status Gallery::open() {
    available_ = false;
    fingerprint_ = 0;
    categories_.clear();
    entries_.clear();
    problems_.clear();
    const std::string path = dir_ + "/index.tsv";
    if (!fs_.exists(path)) return Status::Ok();   // no gallery on this store
    std::unique_ptr<IReadStream> in = fs_.openRead(path);
    if (!in) {
        problem("the index could not be opened");
        return makeError(ErrorCode::IoError, "The gallery's index could not be opened");
    }
    std::vector<std::string> ids;   // only while reading: duplicate ids
    long announced = -1;
    bool header = false;
    Status fatal;
    size_t lineNo = 0;
    auto handle = [&](const std::string& line, uint64_t start, bool tooLong) {
        lineNo++;
        fingerprint_ = crc32("\n", 1, crc32(line.data(), line.size(), fingerprint_));
        const std::string where = "line " + std::to_string(lineNo) + ": ";
        if (lineNo == 1) {
            const std::vector<std::string> f = split(line, '\t');
            long version = 0;
            if (f.size() < 2 || f[0] != "#sot-gallery" || !parseInt(f[1], 0, 1000000, version)) {
                fatal = makeError(ErrorCode::Corrupt, "The gallery's index is not a Sketch-O-Tron gallery index");
            } else if (version < kGalleryFormat) {
                fatal = makeError(ErrorCode::Unsupported, "The gallery on the card is in an older format (version " + std::to_string(version) +
                                                              "): build it again with tools/gallery/build_gallery.py and copy it to the card");
            } else if (version != kGalleryFormat) {
                fatal = makeError(ErrorCode::Unsupported, "The gallery was made for index version " + std::to_string(version) +
                                                              "; this firmware reads version " + std::to_string(kGalleryFormat));
            } else {
                header = true;
                if (f.size() >= 3 && !parseInt(f[2], 0, 100000, announced)) announced = -1;
            }
            if (!fatal.ok()) problem(fatal.message);
            return;
        }
        if (line.empty() || line[0] == '#') return;
        if (tooLong) {
            problem(where + "longer than " + std::to_string(kMaxGalleryLine) + " characters, skipped");
            return;
        }
        if (line.compare(0, 2, "C\t") == 0) {
            const std::vector<std::string> f = split(line, '\t');
            if (f.size() < 3 || !validId(f[1]) || f[2].empty()) {
                problem(where + "a category needs a key (a-z, 0-9, - and _) and a label, skipped");
                return;
            }
            for (const auto& c : categories_)
                if (c.key == f[1]) {
                    problem(where + "the category " + f[1] + " is listed twice");
                    return;
                }
            if (categories_.size() >= kMaxGalleryCategories) {
                problem(where + "more than " + std::to_string(kMaxGalleryCategories) + " categories, " + f[1] + " skipped");
                return;
            }
            GalleryCategory c;
            c.key = f[1];
            c.label = f[2];
            categories_.push_back(c);
            return;
        }
        if (line.compare(0, 2, "P\t") != 0) return;   // a record of a later version
        GalleryPicture p;
        uint16_t mask = 0;
        std::vector<std::string> unknown;
        Status st = parsePicture(line, categories_, p, &mask, &unknown);
        if (!st.ok()) {
            problem(where + st.message + ", skipped");
            return;
        }
        for (const auto& u : unknown) problem(where + p.id + ": unknown category " + u);
        if (mask == 0) {
            problem(where + p.id + " is in no known category, skipped");
            return;
        }
        for (const auto& id : ids)
            if (id == p.id) {
                problem(where + "the id " + p.id + " is used twice, skipped");
                return;
            }
        if (entries_.size() >= kMaxGalleryPictures) {
            if (entries_.size() == kMaxGalleryPictures) problem(where + "more than " + std::to_string(kMaxGalleryPictures) + " pictures, the rest skipped");
            return;
        }
        Entry e;
        e.offset = static_cast<uint32_t>(start);
        e.idHash = hashId(p.id);
        e.length = static_cast<uint16_t>(line.size());
        e.categories = mask;
        e.starter = p.starter;
        entries_.push_back(e);
        ids.push_back(p.id);
    };

    std::string line;
    line.reserve(160);
    uint64_t pos = 0, start = 0;
    bool tooLong = false;
    uint8_t buf[256];
    size_t n;
    while (fatal.ok() && (n = in->read(buf, sizeof(buf))) > 0) {
        for (size_t i = 0; i < n && fatal.ok(); i++, pos++) {
            const char c = static_cast<char>(buf[i]);
            if (c == '\n') {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                handle(line, start, tooLong);
                line.clear();
                tooLong = false;
                start = pos + 1;
            } else if (line.size() < kMaxGalleryLine) {
                line.push_back(c);
            } else {
                tooLong = true;
            }
        }
    }
    if (fatal.ok() && (!line.empty() || tooLong)) {
        if (line.back() == '\r') line.pop_back();
        handle(line, start, tooLong);
    }
    if (!fatal.ok()) {
        categories_.clear();
        entries_.clear();
        return fatal;
    }
    if (!header) {
        problem("the index is empty");
        return makeError(ErrorCode::Corrupt, "The gallery's index is empty");
    }
    if (announced >= 0 && static_cast<size_t>(announced) != entries_.size())
        problem("the index names " + std::to_string(announced) + " pictures, " + std::to_string(entries_.size()) +
                " could be read (copied only in part?)");
    for (const auto& e : entries_)
        for (size_t i = 0; i < categories_.size(); i++)
            if (e.categories & (1u << i)) categories_[i].count++;
    // A category without a picture is not shown.
    std::vector<GalleryCategory> used;
    std::vector<int> remap(categories_.size(), -1);
    for (size_t i = 0; i < categories_.size(); i++)
        if (categories_[i].count > 0) {
            remap[i] = static_cast<int>(used.size());
            used.push_back(categories_[i]);
        }
    if (used.size() != categories_.size())
        for (auto& e : entries_) {
            uint16_t m = 0;
            for (size_t i = 0; i < categories_.size(); i++)
                if ((e.categories & (1u << i)) && remap[i] >= 0) m = static_cast<uint16_t>(m | (1u << remap[i]));
            e.categories = m;
        }
    categories_.swap(used);
    available_ = true;
    return Status::Ok();
}

size_t Gallery::count(int category) const {
    if (category < 0) return entries_.size();
    if (static_cast<size_t>(category) >= categories_.size()) return 0;
    return categories_[static_cast<size_t>(category)].count;
}

Status Gallery::readRecord(IReadStream& in, const Entry& e, GalleryPicture& out) const {
    std::string line(e.length, '\0');
    if (!in.seek(e.offset) || in.read(reinterpret_cast<uint8_t*>(&line[0]), line.size()) != line.size())
        return makeError(ErrorCode::IoError, "The gallery's index could not be read (was the memory card removed?)");
    // The index is read once at start; a record that no longer parses means the file changed since.
    Status st = parsePicture(line, categories_, out);
    if (!st.ok()) return makeError(ErrorCode::Corrupt, "The gallery's index changed since start-up; restart to read it again");
    return st;
}

Status Gallery::page(int category, size_t first, size_t n, std::vector<GalleryPicture>& out) const {
    out.clear();
    if (!available_) return makeError(ErrorCode::NotFound, "There is no gallery on the memory card");
    std::unique_ptr<IReadStream> in = fs_.openRead(dir_ + "/index.tsv");
    if (!in) return makeError(ErrorCode::IoError, "The gallery's index could not be opened (was the memory card removed?)");
    size_t at = 0;
    for (const auto& e : entries_) {
        if (category >= 0 && !(e.categories & (1u << category))) continue;
        if (at++ < first) continue;
        if (out.size() >= n) break;
        GalleryPicture p;
        Status st = readRecord(*in, e, p);
        if (!st.ok()) return st;
        out.push_back(std::move(p));
    }
    return Status::Ok();
}

Status Gallery::find(const std::string& id, GalleryPicture& out) const {
    if (!available_) return makeError(ErrorCode::NotFound, "There is no gallery on the memory card");
    const uint32_t h = hashId(id);
    std::unique_ptr<IReadStream> in;
    for (const auto& e : entries_) {
        if (e.idHash != h) continue;
        if (!in) in = fs_.openRead(dir_ + "/index.tsv");
        if (!in) return makeError(ErrorCode::IoError, "The gallery's index could not be opened (was the memory card removed?)");
        GalleryPicture p;
        Status st = readRecord(*in, e, p);
        if (!st.ok()) return st;
        if (p.id == id) {
            out = std::move(p);
            return Status::Ok();
        }
    }
    return makeError(ErrorCode::NotFound, "The gallery has no picture " + id);
}

std::vector<std::string> Gallery::starters() const {
    std::vector<std::string> ids;
    if (!available_) return ids;
    std::unique_ptr<IReadStream> in = fs_.openRead(dir_ + "/index.tsv");
    if (!in) return ids;
    for (const auto& e : entries_) {
        if (!e.starter) continue;
        GalleryPicture p;
        if (readRecord(*in, e, p).ok()) ids.push_back(p.id);
    }
    return ids;
}

// Pictures and thumbnails are in the stored image format: read straight into
// the image, no decoder and no second buffer. The size is checked from the
// file's length before anything is allocated.
// `fitting`: for a screen, read smaller when `room` says that the whole
// picture has no place (readGrayFileFitting); a picture read smaller is
// within the limits its file's length was checked against.
Status Gallery::loadGray(const std::string& path, const std::string& what, int maxW, int maxH, GrayImage& out, bool fitting, PictureRoom room, void* roomCtx,
                         bool* reduced) const {
    if (reduced) *reduced = false;
    const int64_t size = fs_.fileSize(path);
    if (size < 0) return makeError(ErrorCode::NotFound, what + " is missing from the memory card");
    if (size < 13 || static_cast<uint64_t>(size) > static_cast<uint64_t>(maxW) * static_cast<uint64_t>(maxH) + 12)
        return makeError(ErrorCode::TooLarge, what + " is larger than this device accepts");
    GrayImage img;
    Status st = fitting ? readGrayFileFitting(fs_, path, room, roomCtx, img, reduced) : readGrayFile(fs_, path, img);
    if (!st.ok()) return makeError(st.code, what + ": " + st.message);
    if (img.width() > maxW || img.height() > maxH) return makeError(ErrorCode::TooLarge, what + " is larger than this device accepts");
    out = std::move(img);
    return Status::Ok();
}

Status Gallery::loadPictureFitting(const std::string& id, const ResourceLimits& limits, PictureRoom room, void* roomCtx, GrayImage& out, bool* reduced) const {
    if (!validId(id)) return makeError(ErrorCode::InvalidArgument, "Not a gallery picture id");
    return loadGray(dir_ + "/" + id + ".gray", "The gallery's picture " + id, limits.maxNormalizedDim, limits.maxNormalizedDim, out, true, room, roomCtx, reduced);
}

Status Gallery::loadPicture(const std::string& id, const ResourceLimits& limits, GrayImage& out) const {
    if (!validId(id)) return makeError(ErrorCode::InvalidArgument, "Not a gallery picture id");
    return loadGray(dir_ + "/" + id + ".gray", "The gallery's picture " + id, limits.maxNormalizedDim, limits.maxNormalizedDim, out);
}

Status Gallery::loadThumb(const std::string& id, GrayImage& out) const {
    if (!validId(id)) return makeError(ErrorCode::InvalidArgument, "Not a gallery picture id");
    return loadGray(dir_ + "/" + id + ".t.gray", "The gallery's thumbnail of " + id, kGalleryThumbW, kGalleryThumbH, out);
}

std::unique_ptr<IReadStream> Gallery::openSvg(const std::string& id) const {
    if (!validId(id)) return nullptr;
    const std::string path = dir_ + "/" + id + ".svg";
    if (!fs_.exists(path)) return nullptr;
    return fs_.openRead(path);
}

}  // namespace sot
