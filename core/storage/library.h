// Sketch-O-Tron — storage manager: artwork library, saved jobs, job history
// and capacity reporting, on top of IFileSystem (section 14).
//
// Layout of the store:
//   /art/<id>.meta    sealed JSON metadata
//   /art/<id>.gray    normalized grayscale artwork ("SOTG")
//   /art/<id>.thumb   64x48 thumbnail ("SOTG")
//   /art/<id>.orig    original file as imported (when space allows)
//   /jobs/<id>.sotj   drawing jobs
//   /cfg/...          settings, profiles, id counters, history, run marker
//   /tmp/...          scratch, cleared at start-up
// Every write is atomic (temporary file + rename) and metadata is sealed
// with a checksum, so an interrupted write never corrupts stored work.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/status.h"
#include "diagnostics/logger.h"
#include "image/image.h"
#include "image/settings.h"
#include "jobs/job.h"
#include "storage/filesystem.h"
#include "jobs/path_store.h"

namespace sot {

struct ImageInfo;   // image/decode.h

constexpr int kThumbWidth = 64;
constexpr int kThumbHeight = 48;
constexpr size_t kMaxArtworks = 64;
constexpr size_t kMaxJobs = 64;
constexpr size_t kMaxHistory = 30;

// The stored image format ("SOTG", width, height, 8-bit pixels, CRC-32): the
// library's pictures and thumbnails, and the built-in gallery's (gallery.h).
Status writeGrayFile(IFileSystem& fs, const std::string& path, const GrayImage& img);
Status readGrayFile(IFileSystem& fs, const std::string& path, GrayImage& out);
// The same, at most `maxBytes` of pixels: a larger image is read smaller, its
// shape kept, each pixel the mean of the stored ones it covers (a picture
// for a conversion when no free block holds it whole, REQ-CHAT-20261205-017).
Status readGrayFileWithin(IFileSystem& fs, const std::string& path, size_t maxBytes, GrayImage& out);

// The artwork metadata's format version. 2 (REQ-CHAT-20261205-017): a
// picture saved by version 1 with a look the owner has since retired opens
// on Lines; version 2 settings are taken as they are (the full mode can
// still choose those algorithms).
constexpr int kArtworkMetaVersion = 2;

struct ArtworkMeta {
    std::string id;
    std::string name;
    int64_t created = 0;
    bool favorite = false;
    std::string originalFormat;      // "png" | "jpeg" | "bmp" | "svg" | "" (no original stored)
    int width = 0;                   // normalized image size
    int height = 0;
    bool processed = false;          // conversion settings were saved for it
    ConversionSettings settings;
    std::string jobId;               // associated saved job, may be empty
    uint32_t drawnCount = 0;
    int64_t lastDrawn = 0;
    std::string parentId;            // artwork this is a version/duplicate of

    // An SVG artwork (REQ-CHAT-20261205-016): its original is an SVG line
    // drawing, which the "lines" look (Algorithm::Vector) draws as it is; its
    // image is a picture of it (a gallery picture's own, or the lines drawn
    // by renderSvg), for the previews and every other look. An SVG original
    // is never dropped to save space: without it the artwork is refused.
    bool isVector() const { return originalFormat == "svg"; }

    Json toJson() const;
    static Status fromJson(const Json& j, ArtworkMeta& out);
};

enum class ArtworkFilter { All = 0, Recent, Favorites, Drawn };

struct JobSummary {
    std::string id;
    std::string name;
    std::string artworkId;
    int64_t created = 0;
    int width = 0, height = 0;
    uint32_t pointCount = 0;
    double pathLength = 0;
    double estimatedSeconds = 0;
    std::string algorithm, style;
    uint64_t bytes = 0;
};

struct HistoryEntry {
    std::string jobId;
    std::string jobName;
    std::string result;      // completed | stopped | fault | interrupted
    int64_t when = 0;
    double seconds = 0;      // drawing time
    int percent = 0;
};

struct StorageUsage {
    uint64_t total = 0, used = 0, free = 0;
    size_t artworkCount = 0, jobCount = 0;
};

class Library {
public:
    Library(IFileSystem& fs, Logger& log, const ResourceLimits& limits) : fs_(fs), log_(log), limits_(limits) {}
    // An internal store for an import while the artwork store is a memory
    // card: the decoded picture and its thumbnail are written there first and
    // leave memory before the card is mounted to take them (the card's
    // buffers, the picture and the upload do not fit in the heap together
    // while the Wi-Fi is on; REQ-CHAT-20261205-017). Null: written directly.
    void setStaging(IFileSystem* fs) { staging_ = fs != &fs_ ? fs : nullptr; }

    // Creates the directories, removes leftovers of interrupted writes and
    // scratch files, and indexes the stored artwork and jobs. Damaged
    // entries are skipped and reported, never deleted automatically.
    Status init();
    const std::vector<std::string>& problems() const { return problems_; }

    // ---- artwork ------------------------------------------------------------------
    const std::vector<ArtworkMeta>& artworks() const { return artworks_; }
    std::vector<const ArtworkMeta*> filtered(ArtworkFilter f) const;   // newest first
    const ArtworkMeta* find(const std::string& id) const;

    // Validates, decodes, normalizes and stores an image file; an SVG
    // (looksLikeSvg) is read once to check it and to draw its picture.
    Status importImage(const uint8_t* data, size_t len, const std::string& name, int64_t now, ArtworkMeta& out);
    // Stores an already decoded image (bundled samples).
    Status addImage(const GrayImage& img, const std::string& name, int64_t now, ArtworkMeta& out);
    // Stores an image with the SVG drawing made of it (a gallery picture),
    // the SVG copied from `svg` in small pieces.
    Status addVectorImage(const GrayImage& img, IReadStream& svg, const std::string& name, int64_t now, ArtworkMeta& out);
    // Gives an artwork that has no original the SVG drawing made of its picture
    // (a gallery copy made before the gallery had it).
    Status attachSvg(const std::string& id, IReadStream& svg);
    // Replaces the SVG an artwork is drawn from with `svg` (a gallery copy
    // whose gallery holds a newer line drawing, REQ-CHAT-20261206-002): written
    // beside it and renamed over it, so the old one stays if the copy fails;
    // the record, its settings and its picture are not changed.
    Status replaceSvg(const std::string& id, IReadStream& svg);
    // Forgets an artwork's raster original, the file and its format (a
    // picture the gallery seeded from its own files: the gallery keeps it).
    // An SVG original, which the artwork is drawn from, is never dropped.
    Status dropOriginal(const std::string& id);
    // The original file as a stream (an SVG is read as it is drawn, never whole).
    std::unique_ptr<IReadStream> openOriginal(const std::string& id);
    Status loadImage(const std::string& id, GrayImage& out);
    // The stored picture's file (the format of writeGrayFile) as a stream,
    // and its path on the library's store.
    std::unique_ptr<IReadStream> openImage(const std::string& id);
    std::string imageFile(const std::string& id) const;
    // The stored picture fitted into an existing `canvas` (never enlarged,
    // centred, the rest `fill`), read a row at a time: nothing as large as
    // the picture is allocated, so a screen can keep one buffer for it.
    // On an error the canvas holds part of the picture.
    Status loadImageInto(const std::string& id, GrayImage& canvas, uint8_t fill);
    Status loadThumb(const std::string& id, GrayImage& out);
    // The thumbnail read last, when it is `id`'s: never reads the store.
    bool cachedThumb(const std::string& id, GrayImage& out) const {
        if (id.empty() || id != thumbId_ || thumb_.empty()) return false;
        out = thumb_;
        return !out.empty();
    }
    Status loadOriginal(const std::string& id, std::string& data);
    Status rename(const std::string& id, const std::string& name);
    Status setFavorite(const std::string& id, bool favorite);
    // Links an artwork to what it was made from (another artwork's id, or
    // "gallery:<id>" for a copy of a gallery picture).
    Status setParent(const std::string& id, const std::string& parentId);
    // Copies an artwork (optionally with new conversion settings: "Save as New Version").
    Status duplicate(const std::string& id, const std::string& name, int64_t now, const ConversionSettings* settings, ArtworkMeta& out);
    Status remove(const std::string& id);
    Status saveConversion(const std::string& id, const ConversionSettings& s);
    Status markDrawn(const std::string& id, int64_t now);

    // ---- jobs ----------------------------------------------------------------------
    const std::vector<JobSummary>& jobs() const { return jobs_; }
    const JobSummary* findJob(const std::string& id) const;
    std::string newJobId();
    // Validates and stores the job, and links it to its artwork.
    Status saveJob(const DrawingJob& job);
    // Writes a job from a stored path, piece by piece (the job never exists
    // in memory), validates the written file (with a machine profile: also
    // against its travel limits) and only then makes it a job.
    Status saveJobFromPath(const JobHeader& header, const PathStore& path, const MachineProfile* machine, JobSummary* out = nullptr);
    // Stores a serialized job. linkArtwork: associate it with the local
    // artwork it names (only meaningful for jobs created on this device).
    Status importJob(const std::string& data, JobSummary* out = nullptr, bool linkArtwork = false);
    std::unique_ptr<IReadStream> openJob(const std::string& id);
    Status readJob(const std::string& id, std::string& data);
    Status removeJob(const std::string& id);
    // Jobs saved by the simple (kiosk) mode (ADR-000207): their ids are kept in
    // /cfg/managed_jobs, a sealed list beside the history; the job files are
    // unchanged. Only these jobs may be removed by the kiosk's retention rule
    // (Application::saveJob); every other job is protected. A missing or
    // damaged list means that no job is managed, so nothing becomes removable.
    bool isManagedJob(const std::string& id) const;
    Status setManagedJob(const std::string& id, bool managed);
    const std::vector<std::string>& managedJobs() const { return managed_; }

    // ---- history / interruption marker ----------------------------------------------
    const std::vector<HistoryEntry>& history() const { return history_; }
    Status addHistory(const HistoryEntry& e);
    // Written when a drawing starts, removed when it ends in any way. If it
    // exists at start-up, the previous execution was interrupted.
    Status setRunMarker(const std::string& jobId, const std::string& jobName);
    Status clearRunMarker();
    bool takeInterruptedRun(std::string& jobId, std::string& jobName);

    // ---- capacity -------------------------------------------------------------------
    StorageUsage usage();
    int clearTemp();
    // Removes all artwork, jobs and history (factory reset).
    Status eraseAll();

private:
    Status writeMeta(const ArtworkMeta& m);
    // The original comes from memory (`original`) or a stream; an SVG one
    // (meta.originalFormat "svg") is required, any other kept only when there
    // is room for it.
    Status storeImage(const GrayImage& img, ArtworkMeta& meta, const uint8_t* original, size_t originalLen, IReadStream* originalStream = nullptr);
    // storeImage through the staging store; `img` is released on the way.
    Status storeStaged(GrayImage& img, ArtworkMeta& meta, const uint8_t* original, size_t originalLen);
    // A baseline JPEG decoded straight to the staging store, a band of rows at
    // a time, and its thumbnail made from there: the picture is never in
    // memory whole. Unsupported (nothing written) when the file needs the
    // whole picture (decodeImageRows).
    Status storeStagedRows(const uint8_t* data, size_t len, ArtworkMeta& meta, ImageInfo& info);
    // The staged picture and thumbnail (w x h, `bytes` together) to the
    // artwork store, with the original; the staged files are removed.
    Status commitStaged(ArtworkMeta& meta, int w, int h, uint64_t bytes, const uint8_t* original, size_t originalLen);
    // The files of an artwork of w x h pixels: `writeImages(grayPath, thumbPath)`
    // writes the picture and its thumbnail (`imageBytes` together), then the
    // original and the metadata follow; nothing is left of a failed one.
    template <typename WriteImages>
    Status storeFiles(ArtworkMeta& meta, int w, int h, uint64_t imageBytes, WriteImages&& writeImages, const uint8_t* original, size_t originalLen,
                      IReadStream* originalStream);
    Status indexJob(const std::string& id, JobSummary& out);
    Status adoptJob(const std::string& id, const std::string& artworkId, bool linkArtwork, JobSummary* out);
    std::string newId(const char* prefix, const char* counterKey);
    ArtworkMeta* findMutable(const std::string& id);
    Status saveHistory();
    Status saveManaged();

    IFileSystem& fs_;
    IFileSystem* staging_ = nullptr;
    // The thumbnail read last (3 KB). The touchscreen shows the selected
    // artwork again and again; the store (a memory card that is released
    // during a conversion) is not asked each time.
    std::string thumbId_;
    GrayImage thumb_;
    Logger& log_;
    ResourceLimits limits_;
    std::vector<ArtworkMeta> artworks_;
    std::vector<JobSummary> jobs_;
    std::vector<HistoryEntry> history_;
    std::vector<std::string> managed_;   // kiosk-managed job ids, oldest first
    std::vector<std::string> problems_;
    uint32_t nextArt_ = 1, nextJob_ = 1;
};

// Thumbnail of an image: fitted into 64x48 on white.
Status makeThumbnail(const GrayImage& img, GrayImage& thumb);

}  // namespace sot
