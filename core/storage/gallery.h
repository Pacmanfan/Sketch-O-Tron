// Sketch-O-Tron — the built-in gallery: a read-only bundle of pictures on the
// memory card (REQ-CHAT-20261205-008, ADR-000212, SOT-GAL-001..006).
//
// The bundle is a folder made on a PC by tools/gallery/build_gallery.py:
//   /gallery/index.tsv     versioned text index, one record per line
//   /gallery/<id>.gray     the picture at the stored size (<= 160 px), in the
//                          library's stored image format (readGrayFile)
//   /gallery/<id>.t.gray   its thumbnail, at most 64 x 48, the same format
//   /gallery/<id>.svg      for a picture flagged "svg": the line drawing made
//                          of it on a PC (tools/vectorize, REQ-CHAT-20261205-016),
//                          drawn by the "lines" look; read as it is drawn
// The device decodes nothing: decoding a PNG of 160 x 160 needs several large
// blocks at once and failed on the board (REQ-CHAT-20261205-015); format 1 had
// PNG files and is refused.
// index.tsv (tab-separated; '#' lines other than the first are comments):
//   #sot-gallery <TAB> 2 <TAB> <pictures>
//   C <TAB> key <TAB> label
//   P <TAB> id <TAB> categories(a,b) <TAB> name <TAB> easy|medium|advanced <TAB> minutes
//     <TAB> looks(a,b,c) <TAB> kind <TAB> WxH <TAB> flags(starter,svg) <TAB> description <TAB> source <TAB> licence
// Records of an unknown type, unknown flags and looks, and fields after the
// last are ignored (later versions may add them: the "svg" flag and the
// "lines" look were added within format 2, and older firmware simply offers
// the picture without its lines); a record that cannot be read is skipped and named
// in problems().
//
// Memory: open() reads the index once, keeping the categories and, per
// picture, where its record is (16 bytes); a page of pictures is read from
// the file when it is shown, and pictures and thumbnails are decoded one at
// a time, each straight into its image. Nothing here writes: the bundle stays
// as it was copied.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/status.h"
#include "image/image.h"
#include "storage/filesystem.h"

namespace sot {

enum class Difficulty : uint8_t { Easy = 0, Medium, Advanced };
const char* difficultyKey(Difficulty d);     // "easy" | "medium" | "advanced"
const char* difficultyLabel(Difficulty d);   // "Easy" | "Medium" | "Advanced"

constexpr const char* kGalleryDir = "/gallery";
constexpr int kGalleryFormat = 2;
constexpr size_t kMaxGalleryCategories = 16;
constexpr size_t kMaxGalleryPictures = 256;
constexpr size_t kMaxGalleryLine = 1024;
constexpr int kGalleryThumbW = 64, kGalleryThumbH = 48;

struct GalleryCategory {
    std::string key;
    std::string label;
    uint16_t count = 0;   // pictures in it
};

struct GalleryPicture {
    std::string id;                     // [a-z0-9_-], at most 40 characters
    std::string name;
    std::vector<std::string> categories;
    Difficulty difficulty = Difficulty::Medium;
    float minutes = 0;                  // estimated by the builder for its reference machine
    std::vector<std::string> looks;     // recommended looks (keys of looks()), best first
    std::string kind;                   // raster | vector | generated
    int width = 0, height = 0;          // the stored picture
    bool starter = false;               // added to the library once when the gallery is first found
    bool svg = false;                   // has its line drawing, <id>.svg
    std::string description, source, licence;
};

class Gallery {
public:
    explicit Gallery(IFileSystem& fs, std::string dir = kGalleryDir) : fs_(fs), dir_(std::move(dir)) {}

    // Reads the index. A store without the folder has no gallery (not an
    // error); an index that cannot be used is reported and leaves none.
    Status open();
    bool available() const { return available_; }
    const std::vector<std::string>& problems() const { return problems_; }

    const std::vector<GalleryCategory>& categories() const { return categories_; }
    size_t size() const { return entries_.size(); }
    // Pictures in category `category` (an index into categories(); -1: all).
    size_t count(int category) const;
    // The pictures of a category from position `first`, at most `n`, read from the index.
    Status page(int category, size_t first, size_t n, std::vector<GalleryPicture>& out) const;
    Status find(const std::string& id, GalleryPicture& out) const;
    std::vector<std::string> starters() const;   // ids, in index order
    // CRC-32 of the index's lines as read (0 without a gallery): another
    // gallery copied to the card has another one (REQ-CHAT-20261206-002).
    uint32_t fingerprint() const { return fingerprint_; }

    // The picture (at most limits.maxNormalizedDim on each side) and its thumbnail.
    Status loadPicture(const std::string& id, const ResourceLimits& limits, GrayImage& out) const;
    Status loadThumb(const std::string& id, GrayImage& out) const;
    // The picture for a screen: whole when `room` (asked with the file open,
    // readGrayFileFitting) allows it, else smaller, `reduced` saying so. A
    // picture is used through its file (pictureFile), never through this.
    Status loadPictureFitting(const std::string& id, const ResourceLimits& limits, PictureRoom room, void* roomCtx, GrayImage& out,
                              bool* reduced = nullptr) const;
    // The picture's file on the gallery's store, for a copy made file to
    // file (Library::addStoredPicture); empty for an id that is not one.
    std::string pictureFile(const std::string& id) const { return validId(id) ? dir_ + "/" + id + ".gray" : std::string(); }
    std::string svgFile(const std::string& id) const { return validId(id) ? dir_ + "/" + id + ".svg" : std::string(); }
    IFileSystem& store() const { return fs_; }
    // The picture's line drawing (nullptr when it has none or it cannot be opened).
    std::unique_ptr<IReadStream> openSvg(const std::string& id) const;

    // One picture record (the line without its newline), against the known categories.
    static Status parsePicture(const std::string& line, const std::vector<GalleryCategory>& categories, GalleryPicture& out,
                               uint16_t* categoryMask = nullptr, std::vector<std::string>* unknownCategories = nullptr);
    static bool validId(const std::string& id);

private:
    struct Entry {
        uint32_t offset = 0;   // of the record in index.tsv
        uint32_t idHash = 0;
        uint16_t length = 0;   // of the record, without its newline
        uint16_t categories = 0;
        bool starter = false;
    };
    Status readRecord(IReadStream& in, const Entry& e, GalleryPicture& out) const;
    Status loadGray(const std::string& path, const std::string& what, int maxW, int maxH, GrayImage& out, bool fitting = false, PictureRoom room = nullptr,
                    void* roomCtx = nullptr, bool* reduced = nullptr) const;
    void problem(const std::string& text);

    IFileSystem& fs_;
    std::string dir_;
    bool available_ = false;
    uint32_t fingerprint_ = 0;
    std::vector<GalleryCategory> categories_;
    std::vector<Entry> entries_;
    std::vector<std::string> problems_;
};

}  // namespace sot
