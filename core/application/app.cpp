#include "application/app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "application/pipeline.h"
#include "common/guard.h"
#include "common/util.h"
#include "drawing/line_drawing.h"
#include "image/looks.h"

#ifndef SOT_VERSION
#define SOT_VERSION "1.0.0"
#endif

namespace sot {

namespace {
const uint64_t kControlHoldMs = 15000;   // a controller idle this long can be replaced
const char* kSeededFlag = "/cfg/seeded";
const char* kGalleryStarters = "/cfg/gallery-starters";   // ids of the gallery's starter pictures added so far
const char* kGallerySeededFlag = "/cfg/seeded-gallery";   // before: "1" once the first starters were added
const char* kGalleryLinesChecked = "/cfg/gallery-lines";  // the fingerprint of the gallery index whose line drawings were compared
// A long planned path continues here; /tmp is emptied at every start.
const char* kPathScratch = "/tmp/path.scratch";
const uint64_t kStorageReserve = 32 * 1024;   // storage left alone by the path scratch file
// Strokes that do not fit in memory continue in /tmp/strokes-<n>.scratch.
const char* kStrokeScratchPrefix = "/tmp/strokes-";
// On the device (with a scratch arena): the picture a conversion starts
// from, copied from the memory card, and the images of the last conversion.
const char* kWorkSource = "/tmp/work-source.gray";
const char* kWorkTone = "/tmp/work-tone.gray";
const char* kWorkMask = "/tmp/work-mask.gray";
// Heap a conversion leaves alone (network stack, UI, the tasks' own needs),
// and the least it works with however little is free.
const size_t kHeapReserve = 20 * 1024;
const size_t kMinWorkMemory = 6 * 1024;
// The scratch arena is taken by the processing task, whose stack is then
// already allocated. It leaves the heap what the conversion needs beside it
// (the path's and the strokes' 2 KB buffers, the scratch files' buffers, the
// line stages' small arrays) and what the other tasks take meanwhile (the
// screen, the log, the console), and a little of the largest free block; it
// is not taken at all when it would be smaller than the minimum (the images
// then come from the heap, as without an arena).
const size_t kScratchHeapKeep = 14 * 1024;
// And the least the others are left beside that while a line drawing runs:
// with the Wi-Fi off the touchscreen's and the console's tasks (a Tier 1
// arena with 14 KB beside it took the model's heap down to 1,532 bytes
// with the routes of 214c9e0), with it on the network's share (kWifiHeapKeep).
const size_t kOthersHeapKeep = 3 * 1024;
// With the access point on, a line drawing's route takes the least work
// memory (kMinWorkMemory) beside its arena while the radio takes its frames
// as they come: with only the network's share kept beside the arena the
// board went down to 3,208-3,628 bytes free (44e3399, F-1 Jet at Tier 3 and
// the phone upload, tmp/memtest/quick-44e3399.log, upload-44e3399.log), the
// model with the radio's frames to 3,596. This much more is kept beside a
// line arena while the network's share is kept (about 9.5 KB free left on
// the model).
const size_t kRadioHeapKeep = 2 * 1024;
// And a line arena large enough for Tier 1 with the network's share kept
// only with this much more beside it: at Tier 1 the line stages and the
// route take more beside the arena, and on the model a Tier 1 line drawing
// with the access point on went down to 1,332-4,600 bytes free where Tier 1
// was just possible (idle 79-86 KB). With less room the arena stays below
// Tier 1's least and the line drawing takes Tier 3.
const size_t kWideHeapKeep = 6 * 1024;
// The other looks' planning (dots, hatch runs, the path's buffers) beside
// their images: the board went down to 5,584 bytes free with 24 KB here
// (Pattern of the Celtic Knot, tmp/memtest/looks3-ecdab20.log).
const size_t kRasterHeapKeep = 28 * 1024;
const size_t kRasterHeapLeast = 24 * 1024;   // and what it settles for rather than not converting at all
// While the Wi-Fi is on, its stack and the web server take memory as
// requests come (received frames, a request's answer): a conversion leaves
// this much more of the heap alone, beside the reserves above. Without it a
// line drawing with the access point on took the heap down to 2,564 bytes
// (tmp/memtest/after-ecdab20.log). Kept only while the conversion can still
// be made: rather than fail, the arena takes it back, down to the least that
// is worth taking (reserveScratchFor).
const size_t kWifiHeapKeep = 8 * 1024;
const size_t kScratchSlack = 1024;
// A conversion that found no block for its picture, however small: said
// with what the person can do (finishProcessing).
const char* const kNoRoomForPicture = "Not enough memory to load the image";
// An SVG's lines planned where the memory had no room for the picture behind them.
const char* const kNoViewNote = "Memory is low: the picture behind the lines is not shown.";
// Room for a text that is kept until the next one of its kind (the
// conversion's message, the notice), made once at start-up; a longer text is
// cut to it.
const size_t kKeptTextBytes = 240;
void keepText(std::string& to, const std::string& from) { to.assign(from, 0, std::min(from.size(), std::max<size_t>(to.capacity(), 15))); }
// What the heap keeps (beside the network's share) while the picture is read
// for framing: a picture that does not fit the arena is read smaller rather
// than taken from this. With the access point on, a 17 KB picture read into
// the heap beside the arena took a line drawing down to 3 KB free on the model.
const size_t kFrameHeapKeep = 8 * 1024;
// The whole arena, at least: the canvas (160 x 114, 18,240 bytes) and the
// line stages' least (Tier 5). On the model every look of a sequence of
// twelve converts with it down to 56 KB free, also with the access point on;
// with 24 KB, after a few conversions the largest block (a 23 or 22.5 KB
// class: TLSF lends 23,544 or 22,520 bytes of it) was refused and the line
// drawing failed.
const size_t kMinScratch = 20 * 1024;
const size_t kMinSegment = 12 * 1024;   // one of its blocks (a canvas, a mask, the route's arrays)
const size_t kSpacerKeep = 8 * 1024;    // free heap left while the arena is placed at the top of its block

uint64_t logTime(void* ctx) { return static_cast<IClock*>(ctx)->nowMs(); }
// The saved position (SOT-POS-003): the machine must have been at rest this
// long before its place is written (one write for a burst of jogs), and a
// failed write is not retried sooner than this.
const uint64_t kRestSettleMs = 1000;
const uint64_t kPositionRetryMs = 5000;
}  // namespace

// Input and output of one background processing run. The worker touches
// nothing else, so no application state is shared across threads.
struct Application::ProcessResult {
    // in
    GrayImage source;
    std::string sourceFile;   // read by the task into the arena (when not empty) instead of `source`
    bool useArena = false;
    bool park = false;   // the images are parked on the internal store at the end (the device)
    bool wifi = false;   // the network was on when it started: the heap keeps kWifiHeapKeep more
    bool network = false;   // the access point was on when it started, whatever the look (the SVG look's picture leaves it its share)
    bool viewMissing = false;   // an SVG's lines planned without the picture behind them: the path stands alone
    int wantedWidth = 0;
    int sourceW = 0, sourceH = 0;   // the stored picture's size (the arena's sizing)
    uint64_t pathStorage = 0;       // what the path's scratch file may take
    std::unique_ptr<IReadStream> vector;   // the artwork's SVG, for the "lines" look (Algorithm::Vector)
    ConversionSettings settings;
    bool withPath = false;
    int drawWidth = 0, drawHeight = 0, margin = 0;
    ResourceLimits limits;
    Kinematics kinematics;
    IClock* clock = nullptr;
    Progress* progress = nullptr;
    // out
    Status status;
    Converted converted;
    std::string note;
    PathStore path;
    PathStats stats;
    double estimatedSeconds = 0;
    double convertMs = 0, pathMs = 0;
};

Application::Application(const Platform& platform)
    : p_(platform),
      log_(platform.limits.compactPreviews ? 48 : 256),
      library_(*platform.contentFs(), log_, platform.limits),
      gallery_(*platform.contentFs()),
      settings_(*platform.fs, platform.defaults),
      motion_(position_, log_),
      sim_(platform.simHistory) {
    log_.setTimeSource(logTime, p_.clock);
    // With the pictures on a memory card, an import goes through the internal store.
    if (p_.limits.scratchArenaBytes != 0) library_.setStaging(p_.fs);
    if (!p_.power) p_.power = &nullPower_;
    if (!p_.tasks) p_.tasks = &inlineRunner_;
    // The notes' buffers, made once (resetWorkspace(), finishProcessing()):
    // the longest note, a reduced size, a picture read smaller and the line
    // drawing's tier, is about 260 characters; a longer one still fits (the
    // string grows), it is only not placed in advance.
    ws_.note.reserve(320);
    ws_.converted.note.reserve(192);
    // The same for the texts that are written when something fails and
    // stay until the next one (the conversion's message, the notice): made
    // at the moment of a failure they were placed wherever the heap had
    // room then, in the middle of the block the next conversion needs (the
    // board of 2026-12-06 after a browser's session: blocks of 72 and 92
    // bytes, "Processing failed: Not e..." and its message, between the
    // free ones; REQ-CHAT-20261206-014). Written in place (keepText).
    processingStatus_.message.reserve(kKeptTextBytes);
    notice_.text.reserve(kKeptTextBytes);
}

void Application::resetWorkspace() {
    std::string note, convertedNote;
    note.swap(ws_.note);
    convertedNote.swap(ws_.converted.note);
    ws_ = Workspace();
    note.clear();
    convertedNote.clear();
    ws_.note.swap(note);
    ws_.converted.note.swap(convertedNote);
    // The last conversion's result was that workspace's. Left standing it was
    // shown under the next picture's name as soon as that one was chosen:
    // "Not enough memory to plan this drawing" for a picture nobody had
    // tried yet (REQ-CHAT-20261206-014).
    processingStatus_.code = ErrorCode::Ok;
    processingStatus_.message.clear();   // its room stays (keepText)
}

void Application::clearConverted() {
    std::string convertedNote;
    convertedNote.swap(ws_.converted.note);
    ws_.converted = Converted();
    convertedNote.clear();
    ws_.converted.note.swap(convertedNote);
}

Application::~Application() {
    cancelProcessing();
    // A worker may still be running: wait for it before members go away.
    while (processing_.load() && !processingDone_.load()) {
    }
}

const char* Application::version() const { return SOT_VERSION; }

void Application::notify(LogLevel level, const std::string& text) {
    notice_.seq++;
    notice_.level = level;
    keepText(notice_.text, text);
    log_.log(level, "app", text);
    revision_++;
}

Kinematics Application::stepKinematics(double speedFactor) const {
    Kinematics k = settings_.get().motion.kinematics(speedFactor);
    const MachineProfile& m = settings_.get().machine;
    const double scale = 0.5 * (m.stepsPerUnitX + m.stepsPerUnitY);   // units -> steps
    k.maxSpeed *= scale;
    k.accel *= scale;
    k.decel *= scale;
    k.minSpeed *= scale;
    k.junctionDeviation *= scale;
    return k;
}

void Application::applyMachine() {
    const MachineProfile& m = settings_.get().machine;
    position_.configure(m);
    IStepperDriver* wanted = &nullDriver_;
    if (m.simulated())
        wanted = &sim_;
    else if (m.driver == kMcpDriver && p_.hardwareStepper)
        wanted = p_.hardwareStepper;   // V3: the same engine, the MCP23017 output backend
    if (motion_.driver() != wanted || motion_.state() == MotionState::Uninitialized) {
        motion_.setDriver(wanted);
        Status st = motion_.initialize();
        if (!st.ok()) log_.log(LogLevel::Info, "motion", "Motion unavailable: " + st.message);
    }
    motion_.setHoldWhenIdle(settings_.get().motion.holdMotorsWhenIdle);
    motion_.setKinematics(stepKinematics(1.0));
}

Status Application::start() {
    if (!p_.fs || !p_.clock || !p_.system) return makeError(ErrorCode::InvalidArgument, "Platform is incomplete");
    log_.logf(LogLevel::Info, "app", "Sketch-O-Tron %s starting on %s", version(), p_.system->hardwareProfile().c_str());
    // Tables made on first use are made now, while the heap is still in one
    // piece, not by the first conversion beside its arena, where they would
    // stay for good (REQ-CHAT-20261205-017).
    (void)lineTiers();

    Status st = library_.init();
    if (!st.ok()) {
        notify(LogLevel::Error, "Storage could not be initialized: " + st.message);
        return st;
    }
    for (const auto& problem : library_.problems()) notify(LogLevel::Warn, problem);
    if (p_.contentOnCard()) {
        // The library has cleaned its own store; the scratch files are on the
        // internal store whichever store holds the library.
        p_.fs->makeDir("/tmp");
        std::vector<FileInfo> leftovers;
        if (p_.fs->list("/tmp", leftovers).ok())
            for (const auto& f : leftovers)
                if (!f.isDir) p_.fs->remove("/tmp/" + f.name);
        log_.logf(LogLevel::Info, "app", "Artwork and jobs are on the memory card (%s)", p_.contentFs()->kind());
    }

    st = settings_.load();
    if (!st.ok()) notify(LogLevel::Error, settings_.loadProblem());
    st = settings_.loadProfiles();
    if (!st.ok()) notify(LogLevel::Warn, "Saved conversion profiles could not be loaded: " + st.message);

    // The built-in gallery on the memory card (ADR-000212): read once; its
    // problems are logged, and a damaged index is shown once.
    st = gallery_.open();
    for (const auto& problem : gallery_.problems()) log_.log(LogLevel::Warn, "gallery", problem);
    if (!st.ok()) notify(LogLevel::Warn, st.message);
    else if (gallery_.available())
        log_.logf(LogLevel::Info, "gallery", "Gallery: %u pictures in %u categories", static_cast<unsigned>(gallery_.size()),
                  static_cast<unsigned>(gallery_.categories().size()));
    seedArtwork();

    // A run marker left behind means the previous drawing was cut short.
    // It is never resumed: the job is marked interrupted and the position
    // stays invalid (a saved position is not restored after it, SOT-PROD-004).
    std::string jobId, jobName;
    position_.invalidate("No drawing origin has been set since start-up");
    if (library_.takeInterruptedRun(jobId, jobName)) {
        interruptedAtStartup_ = true;
        HistoryEntry e;
        e.jobId = jobId;
        e.jobName = jobName;
        e.result = "interrupted";
        e.when = p_.clock->unixTime();
        library_.addHistory(e);
        position_.invalidate("The previous drawing was interrupted by a restart; erase, reposition and set a new origin");
        if (const JobSummary* s = library_.findJob(jobId)) {
            std::unique_ptr<IReadStream> in = library_.openJob(s->id);
            JobLayout layout;
            if (in && readJobHeader(*in, jobHeader_, layout).ok()) {
                ws_.savedJobId = jobHeader_.id;
                job_.restore(JobState::Interrupted);
            }
        }
        notify(LogLevel::Warn, "The drawing '" + jobName + "' was interrupted. It will not resume: erase the screen, reposition and set a new origin.");
    }

    applyMachine();   // motion initializes with the outputs disabled
    restorePosition();   // after the profile is applied: the restore rules compare it (SOT-POS-003)
    if (p_.display && p_.display->supportsBacklight()) p_.display->setBacklight(settings_.get().display.brightness);
    if (settings_.get().network.apEnabled && p_.network) {
        st = p_.network->start(settings_.get().network.ssid);
        if (!st.ok()) notify(LogLevel::Warn, "The Wi-Fi access point could not be started: " + st.message);
    }
    started_ = true;
    revision_++;
    log_.logf(LogLevel::Info, "app", "Ready: %u artwork(s), %u job(s)", static_cast<unsigned>(library_.artworks().size()),
              static_cast<unsigned>(library_.jobs().size()));
    return Status::Ok();
}

// ---- artwork and conversion ---------------------------------------------------------

Status Application::importArtwork(const uint8_t* data, size_t len, const std::string& name, ArtworkMeta& out) {
    Status st;
    SOT_GUARD_BEGIN
    st = library_.importImage(data, len, name, p_.clock->unixTime(), out);
    SOT_GUARD_END(st = makeError(ErrorCode::OutOfMemory, "Not enough memory to import this image"))
    lastImport_.seq++;
    lastImport_.ok = st.ok();
    lastImport_.artworkId = st.ok() ? out.id : std::string();
    lastImport_.message = st.ok() ? std::string() : st.message;
    if (!st.ok()) {
        log_.log(LogLevel::Warn, "app", "Import rejected: " + st.message);
        revision_++;
        return st;
    }
    {   // every new picture starts on Lines: an SVG's own lines, else the line drawing (ADR-000215)
        Status s2 = library_.saveConversion(out.id, linesConversion(out.isVector()));
        if (s2.ok()) {
            if (const ArtworkMeta* m = library_.find(out.id)) out = *m;
        } else {
            log_.log(LogLevel::Warn, "app", "The picture's look was not stored: " + s2.message);
        }
    }
    revision_++;
    return st;
}

Status Application::deleteArtwork(const std::string& id) {
    if (processing_.load() && ws_.artworkId == id) return makeError(ErrorCode::Busy, "This artwork is being processed");
    Status st = library_.remove(id);
    if (!st.ok()) return st;
    if (ws_.artworkId == id) {
        std::string keepJob = ws_.savedJobId;
        resetWorkspace();
        ws_.savedJobId = keepJob;
    }
    revision_++;
    return st;
}

// Default pictures (SOT-GAL-005). A store started for the first time gets the
// gallery's starter pictures when the card holds a gallery, otherwise the four
// generated samples; each starter of a gallery is added once, also when a
// newer gallery brings new ones. An interrupted start continues where it
// stopped (existing copies are reused).
void Application::seedArtwork() {
    IFileSystem& fs = *p_.contentFs();
    if (!fs.exists(kSeededFlag)) {
        if (gallery_.starters().empty()) {   // a gallery with starter pictures replaces the generated samples
            for (const auto& sample : sampleArtworks()) {
                bool present = false;
                for (const auto& a : library_.artworks()) present = present || a.name == sample.name;
                if (present) continue;
                GrayImage img;
                if (!img.create(240, 172)) break;
                sample.render(img);
                ArtworkMeta meta;
                Status s2 = library_.addImage(img, sample.name, p_.clock->unixTime(), meta);
                if (!s2.ok()) {
                    log_.log(LogLevel::Warn, "app", "Sample artwork was not stored: " + s2.message);
                    break;
                }
            }
        }
        fs.writeFile(kSeededFlag, "1", 1);
    }
    // The gallery's starter pictures, each added once: kGalleryStarters lists
    // the ids added so far (one per line), so a newer gallery's new starters
    // arrive at the next start and a deleted one is not added again. A copy
    // already in the library counts as added (the older kGallerySeededFlag
    // held no list). One that could not be added is tried at the next start.
    if (gallery_.available()) {
        const std::vector<std::string> starters = gallery_.starters();
        std::string text;
        if (fs.exists(kGalleryStarters)) (void)fs.readFile(kGalleryStarters, text, 16 * 1024);
        std::vector<std::string> done;
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            const std::string id = text.substr(at, end - at);
            if (Gallery::validId(id)) done.push_back(id);
            at = end + 1;
        }
        for (const auto& a : library_.artworks())
            if (a.parentId.compare(0, 8, "gallery:") == 0) done.push_back(a.parentId.substr(8));
        auto isDone = [&done](const std::string& id) { return std::find(done.begin(), done.end(), id) != done.end(); };
        std::vector<std::string> todo;
        for (const auto& id : starters)
            if (!isDone(id)) todo.push_back(id);
        for (auto it = todo.rbegin(); it != todo.rend(); ++it) {   // the first starter ends up newest: shown first
            ArtworkMeta meta;
            Status s2 = galleryCopy(*it, meta);
            if (!s2.ok()) {
                log_.log(LogLevel::Warn, "gallery", "Starter picture " + *it + " was not added: " + s2.message);
                if (s2.code == ErrorCode::StorageFull) break;
                continue;   // tried again at the next start
            }
            done.push_back(*it);
        }
        std::string out;   // every id added so far, once each
        for (size_t i = 0; i < done.size(); i++)
            if (std::find(done.begin(), done.begin() + static_cast<std::ptrdiff_t>(i), done[i]) == done.begin() + static_cast<std::ptrdiff_t>(i))
                out += done[i] + "\n";
        if (out != text) fs.writeFile(kGalleryStarters, out.data(), out.size());
        if (fs.exists(kGallerySeededFlag)) fs.remove(kGallerySeededFlag);
        // Copies made before their gallery picture had its line drawing get it
        // now, once (a copy that has it, or an original of its own, is left
        // alone), and are drawn with it: the "lines" look becomes their
        // conversion; the other looks stay a tap away (REQ-CHAT-20261205-016).
        linkSeededGalleryPictures();
        std::vector<std::pair<std::string, std::string>> plain;   // artwork id, gallery id
        for (const auto& a : library_.artworks())
            if (a.parentId.compare(0, 8, "gallery:") == 0 && a.originalFormat.empty()) plain.emplace_back(a.id, a.parentId.substr(8));
        for (const auto& c : plain) {
            GalleryPicture pic;
            if (!gallery_.find(c.second, pic).ok() || !pic.svg) continue;
            std::unique_ptr<IReadStream> svg = gallery_.openSvg(pic.id);
            if (!svg) continue;
            Status s2 = library_.attachSvg(c.first, *svg);
            svg.reset();
            if (!s2.ok()) {
                log_.log(LogLevel::Warn, "gallery", "The line drawing of " + pic.id + " was not added to " + c.first + ": " + s2.message);
                if (s2.code == ErrorCode::StorageFull) break;
                continue;
            }
            s2 = library_.saveConversion(c.first, linesConversion(true));
            log_.log(s2.ok() ? LogLevel::Info : LogLevel::Warn, "gallery",
                     "Added the line drawing of '" + pic.name + "' to " + c.first + (s2.ok() ? "" : " (its look was not changed: " + s2.message + ")"));
        }
        refreshGalleryLineDrawings();
    }
}

namespace {
// Reads up to n bytes (fewer only at the end).
size_t readFull(IReadStream& in, uint8_t* buf, size_t n) {
    size_t got = 0;
    for (size_t k; got < n && (k = in.read(buf + got, n - got)) > 0;) got += k;
    return got;
}
// The two streams hold the same bytes (read from where they stand, in small pieces).
bool sameBytes(IReadStream& a, IReadStream& b) {
    std::vector<uint8_t> buf(1024);
    uint8_t* pa = buf.data();
    uint8_t* pb = buf.data() + 512;
    for (;;) {
        const size_t na = readFull(a, pa, 512), nb = readFull(b, pb, 512);
        if (na != nb || std::memcmp(pa, pb, na) != 0) return false;
        if (na < 512) return true;
    }
}
}  // namespace

// A newer gallery copied to the card, its line drawings made again
// (tools/vectorize; REQ-CHAT-20261206-002): a copy drawn from its gallery
// picture's SVG gets the gallery's when the two differ, its look and
// settings kept, with a line in the log. Another size is seen at every
// start (two file sizes a copy); files of the same size are compared byte
// by byte once for each gallery index (its fingerprint is kept in
// kGalleryLinesChecked when every copy was compared).
void Application::refreshGalleryLineDrawings() {
    IFileSystem& fs = *p_.contentFs();
    char mark[16];
    snprintf(mark, sizeof(mark), "%08x", static_cast<unsigned>(gallery_.fingerprint()));
    std::string seen;
    if (fs.exists(kGalleryLinesChecked)) (void)fs.readFile(kGalleryLinesChecked, seen, 64);
    const bool compareBytes = seen != mark;
    std::vector<std::pair<std::string, std::string>> drawn;   // artwork id, gallery id
    for (const auto& a : library_.artworks())
        if (a.parentId.compare(0, 8, "gallery:") == 0 && a.isVector()) drawn.emplace_back(a.id, a.parentId.substr(8));
    bool complete = true;
    for (const auto& c : drawn) {
        GalleryPicture pic;
        if (!gallery_.find(c.second, pic).ok() || !pic.svg) continue;
        std::unique_ptr<IReadStream> theirs = gallery_.openSvg(pic.id);
        std::unique_ptr<IReadStream> mine = library_.openOriginal(c.first);
        if (!theirs || !mine) {
            complete = false;
            continue;
        }
        const uint64_t before = mine->size(), after = theirs->size();
        bool differs = before != after;
        if (!differs && compareBytes) differs = !sameBytes(*mine, *theirs);
        mine.reset();
        if (!differs) continue;
        Status st = theirs->seek(0) ? library_.replaceSvg(c.first, *theirs) : makeError(ErrorCode::IoError, "the gallery's file could not be read again");
        theirs.reset();
        if (st.ok()) {
            log_.log(LogLevel::Info, "gallery",
                     "The line drawing of '" + pic.name + "' (" + c.first + ") was replaced by the gallery's newer one (" + std::to_string(before) +
                         " -> " + std::to_string(after) + " bytes); its look and settings are kept");
        } else {
            log_.log(LogLevel::Warn, "gallery", "'" + pic.name + "' (" + c.first + ") kept its line drawing, the gallery's newer one was not copied: " + st.message);
            complete = false;
            if (st.code == ErrorCode::StorageFull) break;
        }
    }
    if (complete && compareBytes) (void)fs.writeFile(kGalleryLinesChecked, mark, std::strlen(mark));
}

// An older firmware seeded the gallery's pictures from its own files (the
// owner's pictures, each imported with a PNG of its stored picture) without
// linking them to the gallery. Such a picture is recognised by the same name,
// the same size and the same stored picture, and linked as the copy it is; it
// loses that raster original, which the gallery holds, and so gets the line
// drawing at the next step like any copy made before it had one
// (REQ-CHAT-20261205-020). A picture of the owner's own that only shares a
// name is left alone.
void Application::linkSeededGalleryPictures() {
    // A copy the format-1 firmware made has the link (written to its record,
    // which that firmware did not read back) and a PNG of its gallery picture
    // as its original. Once the gallery has the picture's line drawing, the
    // original goes (the gallery holds the picture) if the stored picture is
    // still the gallery's, and the next step adds the drawing
    // (REQ-CHAT-20261205-021).
    std::vector<std::pair<std::string, std::string>> linked;   // artwork id, gallery id
    for (const auto& a : library_.artworks())
        if (a.parentId.compare(0, 8, "gallery:") == 0 && !a.originalFormat.empty() && !a.isVector()) linked.emplace_back(a.id, a.parentId.substr(8));
    for (const auto& c : linked) {
        GalleryPicture pic;
        if (!gallery_.find(c.second, pic).ok() || !pic.svg) continue;
        if (!sameStoredPicture(c.first, pic.id)) {
            log_.log(LogLevel::Warn, "gallery", c.first + " is linked to the gallery's " + pic.id + " but holds another picture: left as it is");
            continue;
        }
        Status st = library_.dropOriginal(c.first);
        if (st.ok()) log_.log(LogLevel::Info, "gallery", "'" + pic.name + "' (" + c.first + ") is the gallery's " + pic.id + ": its PNG gives way to the line drawing");
        else log_.log(LogLevel::Warn, "gallery", "'" + pic.name + "' (" + c.first + ") kept its PNG: " + st.message);
    }
    struct Candidate {
        std::string id, name;
        int width, height;
    };
    std::vector<Candidate> candidates;
    for (const auto& a : library_.artworks())
        if (a.parentId.empty() && !a.originalFormat.empty() && !a.isVector()) candidates.push_back({a.id, a.name, a.width, a.height});
    std::vector<GalleryPicture> page;
    for (size_t first = 0; !candidates.empty() && first < gallery_.size(); first += 16) {
        if (!gallery_.page(-1, first, 16, page).ok()) return;
        for (const auto& pic : page) {
            if (!pic.svg) continue;
            for (auto c = candidates.begin(); c != candidates.end(); ++c) {
                if (c->name != pic.name || c->width != pic.width || c->height != pic.height || !sameStoredPicture(c->id, pic.id)) continue;
                Status st = library_.setParent(c->id, "gallery:" + pic.id);
                if (st.ok()) st = library_.dropOriginal(c->id);
                if (st.ok()) log_.log(LogLevel::Info, "gallery", "'" + pic.name + "' (" + c->id + ") is the gallery's " + pic.id + ": linked to it");
                else log_.log(LogLevel::Warn, "gallery", "'" + pic.name + "' (" + c->id + ") was not linked to the gallery: " + st.message);
                candidates.erase(c);
                break;
            }
        }
    }
}

// The same picture: both stored images of the same size, on average at most
// four grey levels apart (the gallery's stored picture against the device's
// decoding of the PNG that was made of it: the same pixels, give or take the
// decoder). Two images of 160 x 160 at most, briefly.
bool Application::sameStoredPicture(const std::string& artworkId, const std::string& galleryId) {
    bool same = false;
    SOT_GUARD_BEGIN
    GrayImage mine, theirs;
    if (library_.loadImage(artworkId, mine).ok() && gallery_.loadPicture(galleryId, p_.limits, theirs).ok() && mine.width() == theirs.width() &&
        mine.height() == theirs.height() && !mine.empty()) {
        uint64_t diff = 0;
        const size_t n = static_cast<size_t>(mine.width()) * static_cast<size_t>(mine.height());
        const uint8_t* a = mine.data();
        const uint8_t* b = theirs.data();
        for (size_t i = 0; i < n; i++) diff += static_cast<uint64_t>(a[i] > b[i] ? a[i] - b[i] : b[i] - a[i]);
        same = diff <= 4 * n;
    }
    SOT_GUARD_END(same = false)
    return same;
}

ConversionSettings Application::linesConversion(bool hasSvg) const {
    const int i = lookIndex("lines");
    if (i < 0) return defaultConversion();
    int choice[kLookControls];
    lookStartChoices(looks()[static_cast<size_t>(i)], choice);
    return applyLook(looks()[static_cast<size_t>(i)], defaultConversion(), choice, hasSvg);
}

ConversionSettings Application::defaultConversion() const {
    ConversionSettings def;
    settings_.findProfile(settings_.get().drawing.profile, def);
    def.set(Param::Quality, settings_.get().drawing.quality);
    return def;
}

Status Application::galleryCopy(const std::string& galleryId, ArtworkMeta& out) {
    const std::string parent = "gallery:" + galleryId;
    for (const auto& a : library_.artworks())
        if (a.parentId == parent) {
            out = a;
            return Status::Ok();
        }
    GalleryPicture pic;
    Status st = gallery_.find(galleryId, pic);
    if (!st.ok()) return st;
    SOT_GUARD_BEGIN
    // The stored picture as it is, file to file: no decoding, and never in
    // memory whole. Read whole it took a block of its size (25,600 bytes at
    // 160 x 160) beside the one the Gallery screen holds for the same
    // picture and beside the card's mount (ADR-000229). Its size is checked
    // from the file's length before anything is copied.
    IFileSystem& store = gallery_.store();
    const std::string file = gallery_.pictureFile(pic.id);
    const std::string what = "The gallery's picture " + pic.id;
    const int64_t size = store.fileSize(file);
    const uint64_t most = static_cast<uint64_t>(p_.limits.maxNormalizedDim) * static_cast<uint64_t>(p_.limits.maxNormalizedDim) + 12;
    if (size < 0) st = makeError(ErrorCode::NotFound, what + " is missing from the memory card");
    else if (size < 13 || static_cast<uint64_t>(size) > most) st = makeError(ErrorCode::TooLarge, what + " is larger than this device accepts");
    // With its line drawing when it has one (copied in small pieces);
    // without, if that is not there, rather than not at all.
    std::string svgFile = st.ok() && pic.svg ? gallery_.svgFile(pic.id) : std::string();
    if (!svgFile.empty() && !store.exists(svgFile)) {
        svgFile.clear();
        log_.log(LogLevel::Warn, "gallery", "The line drawing of " + pic.id + " is missing; the picture is added without it");
    }
    if (st.ok()) {
        st = library_.addStoredPicture(store, file, svgFile, pic.name, p_.clock->unixTime(), out);
        // What is wrong with the gallery's file is said of the gallery's
        // picture; what the library lacks (room, storage) as it says it.
        if (st.code == ErrorCode::TooLarge) st = makeError(st.code, what + " is larger than this device accepts");
        else if (st.code == ErrorCode::Corrupt || st.code == ErrorCode::NotFound || st.code == ErrorCode::OutOfMemory) st = makeError(st.code, what + ": " + st.message);
    }
    SOT_GUARD_END(st = makeError(ErrorCode::OutOfMemory, "Not enough memory to use this picture. " + memoryAdvice()))
    if (!st.ok()) return st;
    log_.log(LogLevel::Info, "gallery", "Added '" + pic.name + "' from the gallery as " + out.id);
    st = library_.setParent(out.id, parent);
    // The first recommended look this firmware has is saved as the copy's
    // conversion, so the Style screen opens with it; without one, Lines, every
    // new picture's look (ADR-000215). The user may still choose any other.
    ConversionSettings look = linesConversion(out.isVector());
    for (const auto& key : pic.looks) {
        const int i = lookIndex(key.c_str());
        if (i < 0) continue;   // a look this firmware does not have
        int choice[kLookControls];
        lookStartChoices(looks()[static_cast<size_t>(i)], choice);
        look = applyLook(looks()[static_cast<size_t>(i)], defaultConversion(), choice, out.isVector());
        break;
    }
    if (st.ok()) st = library_.saveConversion(out.id, look);
    if (const ArtworkMeta* m = library_.find(out.id)) out = *m;
    if (!st.ok()) log_.log(LogLevel::Warn, "gallery", "The copy of " + galleryId + " was not fully linked: " + st.message);
    revision_++;
    return Status::Ok();   // the copy exists and is usable even if the link or the look were not stored
}

Status Application::useGalleryPicture(const std::string& galleryId, ArtworkMeta* out) {
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    ArtworkMeta copy;
    Status st = galleryCopy(galleryId, copy);
    if (!st.ok()) return st;
    st = selectArtwork(copy.id);
    if (st.ok() && out) *out = copy;
    return st;
}

Status Application::selectArtwork(const std::string& id) {
    const ArtworkMeta* m = library_.find(id);
    if (!m) return makeError(ErrorCode::NotFound, "No such artwork");
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (ws_.artworkId == id) return Status::Ok();
    uint32_t rev = ws_.revision + 1;
    resetWorkspace();
    ws_.revision = rev;
    ws_.artworkId = id;
    if (m->processed) {
        ws_.settings = m->settings;
    } else {
        ConversionSettings def;
        if (settings_.findProfile(settings_.get().drawing.profile, def)) ws_.settings = def;
        ws_.settings.set(Param::Quality, settings_.get().drawing.quality);
    }
    revision_++;
    return Status::Ok();
}

Status Application::setWorkingSettings(const ConversionSettings& s) {
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (!isCompatible(s.algorithm(), s.style()))
        return makeError(ErrorCode::InvalidArgument, std::string(styleLabel(s.style())) + " cannot draw the output of " + algorithmLabel(s.algorithm()));
    if (!(s == ws_.settings)) {
        ws_.settings = s;
        ws_.hasPath = false;        // the previews no longer match the settings
        ws_.hasConversion = false;
        ws_.savedJobId.clear();
        ws_.revision++;
        revision_++;
    }
    return Status::Ok();
}

Status Application::applyProfile(const std::string& profileName) {
    ConversionSettings p;
    if (!settings_.findProfile(profileName, p)) return makeError(ErrorCode::NotFound, "No such conversion profile");
    return setWorkingSettings(p);
}

Status Application::startProcessing(bool withPath) {
    if (ws_.artworkId.empty()) return makeError(ErrorCode::InvalidState, "Select an artwork first");
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is already in progress");
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    if (job_.state() == JobState::Fault) return makeError(ErrorCode::InvalidState, "Clear the fault before preparing a drawing");
    const MachineProfile& m = settings_.get().machine;
    Status st = m.validate();
    if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);

    // The previous previews are released first: a constrained device cannot
    // hold the old and the new result at the same time.
    ws_.hasConversion = ws_.hasPath = false;
    clearConverted();
    ws_.path.clear();
    ws_.revision++;
    removeParked();
    std::unique_ptr<ProcessResult> job(new ProcessResult());
    // With a scratch arena (the device) the picture is read by the
    // processing task into the arena, from a copy on the internal store: the
    // conversion never needs the memory card's mount beside the arena.
    // The arena is sized from the platform's heap figures: none without them.
    job->park = p_.limits.scratchArenaBytes != 0 && p_.system && p_.system->memory().available;
    job->useArena = job->park && ws_.settings.algorithm() != Algorithm::Vector;
    // The network's share is kept where the conversion sizes itself from the heap.
    job->wifi = job->useArena && networkStatus().active;
    wifiKeep_.store(job->wifi ? kWifiHeapKeep : 0);
    job->network = job->park && networkStatus().active;
    // Where the heap is measured (the device) the picture is read by the
    // conversion's task from the working copy, whole when a block holds it
    // and smaller when none does: also for a picture's own SVG lines, whose
    // picture is only the "before" view. Read here, whole, it asked the
    // main loop for a block of its size beside the card's mount, and in a
    // split heap the SVG look could not start (ADR-000229).
    if (job->park) {
        st = prepareWorkingSource(job->sourceFile);
        if (const ArtworkMeta* am = library_.find(ws_.artworkId)) {
            job->sourceW = am->width;
            job->sourceH = am->height;
        }
    } else {
        st = library_.loadImage(ws_.artworkId, job->source);
    }
    if (!st.ok()) return st;
    if (ws_.settings.algorithm() == Algorithm::Vector) {
        // The SVG is read at the start of the conversion, into the strokes'
        // scratch storage. Its open stream keeps a memory card mounted
        // until then (relax() below leaves it); the conversion's task closes
        // it when it has been read, before the path is planned.
        const ArtworkMeta* am = library_.find(ws_.artworkId);
        if (!am || !am->isVector()) return makeError(ErrorCode::InvalidArgument, "This picture has no lines of its own (SVG): choose another look");
        // The view alone needs no lines: without a path the SVG is not
        // opened, and the card's buffers are not held for it (18.7 KB with
        // the shipped libraries, which the view's picture then has).
        if (withPath) {
            job->vector = library_.openOriginal(ws_.artworkId);
            if (!job->vector) return makeError(ErrorCode::IoError, "The SVG of the picture could not be read");
        }
    }
    // Nothing more is read from the artwork store until the result is saved:
    // a memory card can give its buffers back to the conversion. Scratch
    // files are always on the internal store for the same reason.
    p_.contentFs()->relax();
    job->settings = ws_.settings;
    job->withPath = withPath;
    job->drawWidth = m.drawWidth;
    job->drawHeight = m.drawHeight;
    job->margin = m.margin;
    job->limits = p_.limits;
    ws_.note.clear();
    job->wantedWidth = workingWidthForDetail(ws_.settings.get(Param::Detail));
    MemoryInfo mem = p_.system->memory();
    // Without an arena the size is chosen now (with one, by the task once it
    // holds the arena: lowerWorkingWidth()).
    if (!job->useArena) ws_.note.assign(lowerWorkingWidth(*job, mem, true));   // into the reserved buffer
    // The path is written out as it is planned. What does not fit in the
    // small memory allowance goes to a scratch file, which may take half of
    // the free storage: saving the path as a job needs the other half.
    {
        const uint64_t total = p_.fs->totalBytes(), used = p_.fs->usedBytes();
        const uint64_t freeBytes = total > used ? total - used : 0;
        job->pathStorage = freeBytes > kStorageReserve ? (freeBytes - kStorageReserve) / 2 : 0;
        job->path.begin(p_.fs, kPathScratch, p_.limits.pathMemoryBytes, job->pathStorage);
    }
    // The stages size their working structures from the memory that is free
    // when they need it (minus a reserve for everything else that runs),
    // and work in pieces within it.
    if (mem.available) {
        job->limits.workMemory = [](void* ctx) -> size_t {
            Application* self = static_cast<Application*>(ctx);
            const MemoryInfo mi = self->p_.system->memory();
            const size_t wifi = self->wifiKeep_.load();
            const size_t reserve = kHeapReserve + wifi;
            const size_t spare = mi.freeHeap > reserve ? mi.freeHeap - reserve : 0;
            // The least it works with never takes the network's share.
            const size_t floor = std::min<size_t>(kMinWorkMemory, mi.freeHeap > wifi ? mi.freeHeap - wifi : 0);
            return std::max<size_t>(std::min<size_t>(spare, mi.largestBlock), floor);
        };
        job->limits.workMemoryCtx = this;
    }
    job->kinematics = settings_.get().motion.kinematics(qualitySpeedFactor(ws_.settings.quality()));
    job->clock = p_.clock;
    job->progress = &progress_;
    progress_.pause = [](void* ctx) { static_cast<ITaskRunner*>(ctx)->breathe(); };
    progress_.pauseCtx = p_.tasks;

    stateBeforeProcessing_ = job_.state();
    if (job_.state() != JobState::Processing) {
        st = job_.transition(JobState::Processing);
        if (!st.ok()) return st;
    }
    jobHeader_ = JobHeader();
    ws_.savedJobId.clear();
    progress_.percent.store(0);
    progress_.cancel.store(false);
    processingDone_.store(false);
    processingStatus_.code = ErrorCode::Ok;
    processingStatus_.message.clear();   // its room stays (keepText)
    pending_ = std::move(job);
    processing_.store(true);
    revision_++;
    if (!p_.tasks->run(&Application::processEntry, this)) {
        processing_.store(false);
        pending_.reset();
        job_.transition(JobState::Empty);
        // The task's stack is a block of the heap (12 KB on the device): no
        // block for it is what this is, and the person is told what to do.
        return makeError(ErrorCode::OutOfMemory, "Not enough memory to start preparing the picture. " + memoryAdvice(false));
    }
    if (processingDone_.load()) finishProcessing();   // inline runner: already complete
    return Status::Ok();
}

// Memory-aware processing: with little free memory (Wi-Fi running) a
// conversion other than the line drawing is done at a reduced size rather
// than failing, never silently. The line drawing always starts from the
// 160 px canvas; its resolution follows the free memory as it runs (a
// reduction is noted by the pipeline). `checkMemory` false: the width was
// already chosen from the memory (the arena, reserveScratchFor()).
std::string Application::lowerWorkingWidth(ProcessResult& job, const MemoryInfo& mem, bool checkMemory) {
    // Lines follows the memory with its tier; an SVG drawing (Vector) has no working image.
    if (job.settings.algorithm() == Algorithm::LineDrawing || job.settings.algorithm() == Algorithm::Vector) return std::string();
    if (checkMemory && p_.limits.lowMemoryThreshold && mem.available && mem.freeHeap < p_.limits.lowMemoryThreshold) {
        job.limits.maxWorkingWidth = std::min(job.limits.maxWorkingWidth, p_.limits.lowMemoryWorkingWidth);
        return "Memory is low" + std::string(networkStatus().active ? " while Wi-Fi is on" : "") + ": converted at reduced size (" +
               std::to_string(std::min(job.wantedWidth, job.limits.maxWorkingWidth)) + " px wide).";
    }
    if (job.wantedWidth > p_.limits.maxWorkingWidth)
        return "This device converts at most " + std::to_string(p_.limits.maxWorkingWidth) + " px wide; detail level " +
               std::to_string(job.settings.get(Param::Detail)) + " was limited to that.";
    return std::string();
}

void Application::processEntry(void* ctx) { static_cast<Application*>(ctx)->runProcessing(); }

namespace {
// The stage marks of the conversion's task (ResourceLimits::stageMark) for
// what it does around the pipeline (REQ-CHAT-20261206-013). The pipeline
// marks its own stages and its end; before its first mark the task takes
// the scratch arena and reads the picture, and after its last it finishes
// the path, stores the images and gives the arena back. Those times had no
// mark, so a platform that measures the heap between marks could count them
// only with the time between two conversions. Now every moment of the task
// lies in a named period: "start", "arena" (the arena is taken: for a
// moment the heap's largest block is in use whole, common/arena.cpp),
// "read" (the picture), the pipeline's stages, "store", and nullptr when
// the task has nothing left to do. A conversion made again is one of its
// own for the platform: the attempt that failed ends (nullptr) and the next
// begins with "again", so the periods kept are those of the attempt that
// gave the result.
struct TaskStages {
    void (*mark)(void* ctx, const char* stage) = nullptr;
    void* ctx = nullptr;
    void operator()(const char* stage) const {
        if (mark) mark(ctx, stage);
    }
    // For the pipeline: its stages as they are; its end is not the task's.
    static void fromPipeline(void* self, const char* stage) { (*static_cast<const TaskStages*>(self))(stage ? stage : "store"); }
};
}  // namespace

// The picture behind a picture's own SVG lines, on the device: it gives the
// "before" view only. The canvas it is framed into has a fixed size and is
// held with it for a moment, so the canvas's room is held first (when a
// block has it) and the picture takes what is left: whole where a block
// holds it while the heap keeps kFrameHeapKeep and, with the Wi-Fi on, the
// network's share, and smaller when no block does. The lines drawn are the
// SVG's: a smaller picture is logged and is no loss of detail to put in the
// note. The view is framed at the full working width where the heap is
// above the low-memory threshold and a block holds its canvas, else at the
// reduced width, as the other looks' working image is (18 KB at the full
// width, 9 KB at the reduced one; the lines are planned in drawing units
// and do not depend on it). Without a block for the canvas or room for a
// picture it is refused here, before anything is asked of the heap.
Status Application::readViewPicture(ProcessResult& r, GrayImage& picture, int& maxWorkingWidth) {
    size_t canvas = canvasBytesFor(r, maxWorkingWidth);
    const MemoryInfo m0 = p_.system->memory();
    if (((r.limits.lowMemoryThreshold && m0.freeHeap < r.limits.lowMemoryThreshold) || m0.largestBlock < canvas + kScratchSlack) &&
        r.limits.lowMemoryWorkingWidth > 0 && r.limits.lowMemoryWorkingWidth < maxWorkingWidth) {
        maxWorkingWidth = r.limits.lowMemoryWorkingWidth;
        canvas = canvasBytesFor(r, maxWorkingWidth);
        log_.logf(LogLevel::Debug, "app", "The view behind the lines is made %d px wide (free heap %u, largest block %u)", maxWorkingWidth,
                  static_cast<unsigned>(m0.freeHeap), static_cast<unsigned>(m0.largestBlock));
    }
    void* canvasRoom = p_.system->memory().largestBlock >= canvas + kScratchSlack ? std::malloc(canvas) : nullptr;
    const MemoryInfo mi = p_.system->memory();
    const size_t keep = kFrameHeapKeep + (r.network ? kWifiHeapKeep : 0);
    const size_t fit = std::min<size_t>(mi.largestBlock > kScratchSlack ? mi.largestBlock - kScratchSlack : 0, mi.freeHeap > keep ? mi.freeHeap - keep : 0);
    size_t room = fit;
    bool reduced = false;
    Status st;
    if (!canvasRoom) st = makeError(ErrorCode::OutOfMemory, "");
    else st = readGrayFileFitting(*p_.fs, r.sourceFile, [](void* bytes) { return *static_cast<size_t*>(bytes); }, &room, picture, &reduced);
    std::free(canvasRoom);
    if (st.ok() && reduced)
        log_.logf(LogLevel::Info, "app", "Picture read at %dx%d for the view behind the lines (room %u, free heap %u, largest block %u)", picture.width(),
                  picture.height(), static_cast<unsigned>(fit), static_cast<unsigned>(mi.freeHeap), static_cast<unsigned>(mi.largestBlock));
    if (st.code == ErrorCode::OutOfMemory) st = makeError(ErrorCode::OutOfMemory, kNoRoomForPicture);
    return st;
}

void Application::runProcessing() {
    ProcessResult& r = *pending_;
    TaskStages stages;
    stages.mark = r.limits.stageMark;
    stages.ctx = r.limits.stageMarkCtx;
    stages("start");
    std::string memoryNote;
    PipelineOutput out;
    // With an arena: a first attempt with the images in it; should that run
    // out of memory beside it, one more at the reduced width with them on the
    // heap, so that a look never fails where it worked without an arena.
    // With the Wi-Fi on the first attempt leaves the network its share
    // (kWifiHeapKeep); should that leave too little, the conversion is made
    // again without it before the arena is given up: a look does not fail
    // for the network's share. A line drawing keeps its working width on
    // the heap (its tier follows the memory) and, should that run out too,
    // is made once more at the reduced width: on the model, a heap split by
    // an access point cycle (no block over 17.4 KB, 83 KB free) failed the
    // line drawing at full width ("Not enough memory to process the image").
    const bool keptNetwork = r.wifi;
    const bool lines = r.settings.algorithm() == Algorithm::LineDrawing;
    const bool canReduce = p_.limits.lowMemoryWorkingWidth > 0 && r.limits.maxWorkingWidth > p_.limits.lowMemoryWorkingWidth;
    for (int attempt = 0; attempt < 4; attempt++) {
        if (attempt == 1 && !keptNetwork) continue;
        if (attempt == 3 && (!r.useArena || !lines || !canReduce)) break;
        const bool withArena = r.useArena && attempt < 2;
        if (attempt > 0) {
            stages(nullptr);
            stages("again");
        }
        if (attempt == 1) {
            out = PipelineOutput();
            r.source.clear();
            scratch_.release();
            r.path.begin(p_.fs, kPathScratch, p_.limits.pathMemoryBytes, r.pathStorage);
            r.progress->percent.store(0);
            r.wifi = false;
            wifiKeep_.store(0);
            log_.logf(LogLevel::Info, "app", "Converting again without the network's reserve: %s", r.status.message.c_str());
        } else if (attempt >= 2) {
            out = PipelineOutput();
            r.source.clear();
            scratch_.release();
            r.path.begin(p_.fs, kPathScratch, p_.limits.pathMemoryBytes, r.pathStorage);
            const bool reduce = !lines || attempt == 3;
            if (reduce && p_.limits.lowMemoryWorkingWidth > 0)
                r.limits.maxWorkingWidth = std::min(r.limits.maxWorkingWidth, p_.limits.lowMemoryWorkingWidth);
            r.progress->percent.store(0);
            memoryNote = !reduce ? std::string()
                                 : "Memory is low: converted at reduced size (" + std::to_string(std::min(r.wantedWidth, r.limits.maxWorkingWidth)) + " px wide).";
            log_.logf(LogLevel::Info, "app", attempt == 2 ? "Converting again without the scratch arena: %s" : "Converting again at the reduced width: %s",
                      r.status.message.c_str());
        }
        if (r.useArena) {
            // Taken now, once this task's stack exists, from what is left:
            // the picture at its top (freed after framing), what is kept (the
            // canvas, the mask) from its bottom.
            if (withArena) {
                stages("arena");
                memoryNote = reserveScratchFor(r);
            }
            stages("read");
            {
                const bool inArena = withArena && scratch_.reserved();
                // The picture and the canvas it is framed into are held
                // together for a moment. The canvas has a fixed size, the
                // picture can be read smaller: the canvas's room is held first
                // (where the canvas will go: the arena's bottom, else the
                // heap's best-fitting block) and the picture takes what is
                // left, read smaller when no block holds it whole. On the
                // board, after a Wi-Fi cycle (84 KB free, no block over 21.5
                // KB), the whole picture took the one block the canvas could
                // have had and the line drawing failed (tmp/memtest/after-3d4bf56.log).
                void* canvasRoom = nullptr;
                {
                    ScratchScope low(inArena ? &scratch_ : nullptr, ScratchArena::End::Low);
                    canvasRoom = scratchAllocate(canvasBytesFor(r, r.limits.maxWorkingWidth));
                }
                {
                    ScratchScope scope(inArena ? &scratch_ : nullptr, ScratchArena::End::High);
                    // Where the picture may go: the arena's largest gap, or a
                    // heap block while the heap keeps kFrameHeapKeep and the
                    // network's share. When neither holds it whole it is
                    // read smaller, to fit the larger of them.
                    auto room = [&]() -> size_t {
                        const MemoryInfo mi = p_.system->memory();
                        if (!mi.available) return static_cast<size_t>(-1);
                        const size_t keep = kFrameHeapKeep + wifiKeep_.load();
                        const size_t heapRoom = std::min<size_t>(mi.largestBlock > kScratchSlack ? mi.largestBlock - kScratchSlack : 0,
                                                                 mi.freeHeap > keep ? mi.freeHeap - keep : 0);
                        return std::max(inArena ? scratch_.largestGap() : 0, heapRoom);
                    };
                    const size_t source = static_cast<size_t>(std::max(r.sourceW, 0)) * static_cast<size_t>(std::max(r.sourceH, 0));
                    r.status = room() >= source ? readGrayFile(*p_.fs, r.sourceFile, r.source) : makeError(ErrorCode::OutOfMemory, "");
                    if (r.status.code == ErrorCode::OutOfMemory) {
                        const MemoryInfo mi = p_.system->memory();
                        const size_t fit = room();
                        r.status = readGrayFileWithin(*p_.fs, r.sourceFile, fit, r.source);
                        if (r.status.ok()) {
                            memoryNote += std::string(memoryNote.empty() ? "" : " ") + "Memory is low: the picture was read at " +
                                          std::to_string(r.source.width()) + " x " + std::to_string(r.source.height()) + " px.";
                            log_.logf(LogLevel::Info, "app", "Picture read at %dx%d (room %u, free heap %u, largest block %u)", r.source.width(),
                                      r.source.height(), static_cast<unsigned>(fit), static_cast<unsigned>(mi.freeHeap), static_cast<unsigned>(mi.largestBlock));
                        }
                    }
                }
                scratchFree(canvasRoom);   // the canvas takes it again at once (the arena's bottom, or the heap's block of its size)
            }
            if (!r.status.ok()) {
                if (r.status.code == ErrorCode::OutOfMemory) r.status = makeError(ErrorCode::OutOfMemory, kNoRoomForPicture);
                if ((withArena || attempt == 2) && r.status.code == ErrorCode::OutOfMemory) continue;
                break;
            }
        } else if (r.source.empty() && !r.sourceFile.empty() && !r.withPath) {
            // A picture's own SVG lines on the device, the view alone (no
            // path): the picture is the "before" view and is read now.
            stages("read");
            r.status = readViewPicture(r, r.source, r.limits.maxWorkingWidth);
            if (!r.status.ok()) break;
        }
        // With a path the same picture is read last (lateView below): the
        // lines are read and planned first, with nothing of the view in
        // memory, and the SVG is closed as soon as it has been read, which
        // gives a memory card's buffers back before the planning. On the
        // board, with a phone's page open and the shipped libraries, 19.7 KB
        // were free when this task had its stack and the card was mounted;
        // the view's canvas and picture were asked of that first, and the
        // conversion ended there (tmp/phonemem/phoneflow-fix1-stock-b.log,
        // REQ-CHAT-20261206-014).
        struct LateView {
            Application* self;
            ProcessResult* r;
        } lateView{this, &r};
        const bool viewLast = r.source.empty() && !r.sourceFile.empty() && r.withPath && r.vector;
        PipelineInput in;
        in.source = &r.source;
        in.releaseSource = &r.source;
        in.vectorSource = r.vector.get();
        if (viewLast) {
            in.viewCtx = &lateView;
            in.viewSource = [](void* ctx, GrayImage& picture, int& maxWorkingWidth) {
                LateView* v = static_cast<LateView*>(ctx);
                return v->self->readViewPicture(*v->r, picture, maxWorkingWidth);
            };
            in.vectorRead = [](void* ctx) {
                LateView* v = static_cast<LateView*>(ctx);
                v->r->vector.reset();               // closed: nothing reads the SVG again
                v->self->p_.contentFs()->relax();   // a memory card gives its buffers back now
            };
        }
        in.settings = r.settings;
        in.withPath = r.withPath;
        in.drawWidth = r.drawWidth;
        in.drawHeight = r.drawHeight;
        in.margin = r.margin;
        in.limits = r.limits;
        if (stages.mark) {
            in.limits.stageMark = &TaskStages::fromPipeline;
            in.limits.stageMarkCtx = &stages;
        }
        in.kinematics = r.kinematics;
        in.clock = r.clock;
        in.progress = r.progress;
        in.pathSink = &r.path;
        in.scratchFs = p_.fs;
        in.scratchPrefix = kStrokeScratchPrefix;
        in.scratch = withArena && scratch_.reserved() ? &scratch_ : nullptr;
        in.trace = [](const char* stage, void* ctx) {
            Application* self = static_cast<Application*>(ctx);
            MemoryInfo m = self->p_.system->memory();
            if (m.available) self->log_.logf(LogLevel::Debug, "pipeline", "%s: heap free %u, largest block %u", stage, static_cast<unsigned>(m.freeHeap), static_cast<unsigned>(m.largestBlock));
        };
        in.traceCtx = this;
        SOT_GUARD_BEGIN
        // This thread's images and the line route's arrays: in the arena,
        // from its bottom (what is kept is made first: the canvas, the mask).
        ScratchScope scope(in.scratch ? &scratch_ : nullptr, ScratchArena::End::Low);
        r.status = runConversionPipeline(in, out);
        SOT_GUARD_END(r.status = makeError(ErrorCode::OutOfMemory, "Not enough memory for this conversion; lower the detail level or the density"))
        r.source.clear();
        if (r.status.ok() && r.withPath) r.status = r.path.finish();
        if (r.status.ok() && out.viewMissing) {
            r.viewMissing = true;
            memoryNote += std::string(memoryNote.empty() ? "" : " ") + kNoViewNote;
            const MemoryInfo mi = p_.system->memory();
            log_.logf(LogLevel::Info, "app", "The picture behind the lines is left out: %s (free heap %u, largest block %u)", out.viewStatus.message.c_str(),
                      static_cast<unsigned>(mi.freeHeap), static_cast<unsigned>(mi.largestBlock));
        }
        if ((withArena || attempt == 2) && r.status.code == ErrorCode::OutOfMemory && !r.progress->cancelled()) {
            out.converted = Converted();   // out of the arena before it goes
            r.path.clear();
            continue;
        }
        break;
    }
    r.source.clear();
    r.vector.reset();   // closed: the memory card may rest again
    if (!r.status.ok()) r.path.clear();
    // On the device the images leave memory for the internal store, and the
    // arena goes back to the heap whole: nothing large stays between conversions.
    if (r.park) {
        if (r.status.ok()) parkConverted(out.converted);
        else out.converted = Converted();
    }
    if (scratch_.reserved() && !scratch_.release()) log_.logf(LogLevel::Warn, "app", "The scratch arena is still in use after a conversion");
    if (r.status.ok()) {
        r.note = memoryNote.empty() ? out.converted.note : out.converted.note.empty() ? memoryNote : memoryNote + " " + out.converted.note;
        r.converted = std::move(out.converted);
        r.stats = out.stats;
        r.estimatedSeconds = out.estimatedSeconds;
        r.convertMs = out.convertMs;
        r.pathMs = out.pathMs;
    }
    if (r.status.ok() && r.progress->cancelled()) r.status = makeError(ErrorCode::Cancelled, "Processing was cancelled");
    stages(nullptr);
    processingDone_.store(true);
}

void Application::finishProcessing() {
    std::unique_ptr<ProcessResult> r = std::move(pending_);
    processing_.store(false);
    processingDone_.store(false);
    // A conversion that ends for want of memory says what the person can do
    // (ADR-000229). A picture's own SVG lines have no detail or density to
    // lower, which is what the pipeline's and the planner's own messages
    // propose: their conversion holds the memory card's mount for its whole
    // length, and with the Wi-Fi on as well the planning has too little,
    // whether an allocation is refused or the lines cannot be joined in what
    // is left.
    const bool svgLines = r->settings.algorithm() == Algorithm::Vector;
    if (r->status.code == ErrorCode::OutOfMemory || (svgLines && isNoRoomToJoin(r->status))) {
        if (r->status.message == kNoRoomForPicture) {
            r->status.message += ". " + memoryAdvice(false);
        } else if (svgLines) {
            r->status.code = ErrorCode::OutOfMemory;
            r->status.message = "Not enough memory to plan this drawing. ";
            r->status.message += r->network ? "The Wi-Fi takes part of it: prepare the picture at the device with the Wi-Fi off, or switch the device off and on."
                                            : "Switch the device off and on, then try again.";
        }
    }
    processingStatus_.code = r->status.code;
    keepText(processingStatus_.message, r->status.message);
    ws_.revision++;
    if (!r->status.ok()) {
        ws_.hasConversion = ws_.hasPath = false;
        clearConverted();
        ws_.path.clear();
        job_.transition(JobState::Empty);
        if (r->status.code != ErrorCode::Cancelled) notify(LogLevel::Warn, "Processing failed: " + r->status.message);
        else revision_++;
        return;
    }
    // The notes go into the buffers reserved at start-up, not into blocks
    // made now or while the conversion ran: those were made wherever the heap
    // had room at the time (the arena's block, or with the access point on the
    // Picture screen's buffer's place) and would stay there.
    std::string noteBuffer;
    noteBuffer.swap(ws_.converted.note);
    noteBuffer.assign(r->converted.note);
    ws_.converted = std::move(r->converted);
    ws_.converted.note.swap(noteBuffer);   // the conversion's own string goes with noteBuffer
    if (!r->note.empty()) {
        if (!ws_.note.empty()) ws_.note += ' ';
        ws_.note += r->note;
    }
    // Without the view (an SVG's lines planned in a memory that had no room
    // for the picture behind them) the path stands alone, as it does when
    // the previews had to go (releaseScratch).
    ws_.hasConversion = !r->viewMissing;
    ws_.convertMs = r->convertMs;
    ws_.drawWidth = r->drawWidth;
    ws_.drawHeight = r->drawHeight;
    if (r->withPath) {
        ws_.path = std::move(r->path);
        ws_.stats = r->stats;
        ws_.estimatedSeconds = r->estimatedSeconds;
        ws_.pathMs = r->pathMs;
        ws_.hasPath = true;
        job_.transition(JobState::Prepared);
        log_.logf(LogLevel::Info, "app", "Prepared path: %u movements, %.0f units, est. %s (convert %.0f ms, path %.0f ms)",
                  static_cast<unsigned>(ws_.stats.movements), ws_.stats.length, formatDuration(ws_.estimatedSeconds).c_str(), ws_.convertMs, ws_.pathMs);
    } else {
        ws_.hasPath = false;
        ws_.path.clear();
        job_.transition(JobState::Empty);
    }
    revision_++;
}

// The arena of a conversion, taken on its task (the stack is then already
// allocated). The line drawing takes as much as the heap gives while it
// keeps kScratchHeapKeep: its route's arrays use the room. The other looks
// take what their images need, the picture and the canvas, then the canvas
// and the mask, at the full working width when that fits beside the heap
// they use for planning (kRasterHeapKeep), else at the reduced width, which
// is noted. Without room for an arena the images come from the heap (and
// the width follows lowMemoryThreshold, as without an arena).
// The canvas a job's picture is framed into, in bytes (8-byte blocks).
size_t Application::canvasBytesFor(const ProcessResult& job, int width) const {
    const int m0 = std::max(job.margin, 0);
    const double aspect = static_cast<double>(std::max(job.drawWidth - 2 * m0, 1)) / std::max(job.drawHeight - 2 * m0, 1);
    ResourceLimits l = job.limits;
    l.maxWorkingWidth = width;
    ConversionSettings s = job.settings;   // the line drawing frames at its own detail (pipeline: lineFraming)
    if (s.algorithm() == Algorithm::LineDrawing) s.set(Param::Detail, kLineDrawingDetail);
    const FramePlacement p = framePlacement(std::max(job.sourceW, 1), std::max(job.sourceH, 1), s, aspect, l);
    return (static_cast<size_t>(p.canvasW) * static_cast<size_t>(p.canvasH) + 7) & ~static_cast<size_t>(7);
}

std::string Application::reserveScratchFor(ProcessResult& job) {
    const size_t limit = p_.limits.scratchArenaBytes;
    const MemoryInfo mem = p_.system->memory();
    // What the arena may take while the heap keeps `keep`: in one block when
    // the heap has one that large, else in up to ScratchArena::kMaxSegments
    // (a heap split by the Wi-Fi's leftovers still lends its free memory).
    auto room = [&](size_t keep) -> size_t { return std::min<size_t>(mem.freeHeap > keep ? mem.freeHeap - keep : 0, limit); };
    const size_t network = job.wifi ? kWifiHeapKeep : 0;
    // The largest block first: the picture needs one block for itself. A
    // block is taken whole when the arena needs it all (after a Wi-Fi cycle
    // the largest is about the picture's size), else what is still missing.
    auto take = [&](size_t target) -> bool {
        size_t total = 0;
        MemoryInfo m = mem;
        while (total < target && scratch_.segments() < ScratchArena::kMaxSegments) {
            const size_t want = std::min<size_t>(target - total, m.largestBlock);
            if (want < kMinSegment) break;
            bool got = false;
            for (size_t seg : {want, want > 64 ? want - 64 : 0, want > kScratchSlack ? want - kScratchSlack : 0}) {
                if (seg < kMinSegment) break;
                // At the top of its block when the heap can lend the rest of the
                // block for a moment (ScratchArena::reserve).
                const size_t from = m.freeHeap >= m.largestBlock + kSpacerKeep ? m.largestBlock : 0;
                if ((total == 0 ? scratch_.reserve(seg, from) : scratch_.addSegment(seg, from))) {
                    total += seg & ~static_cast<size_t>(7);
                    got = true;
                    break;
                }
            }
            if (!got) break;
            m = p_.system->memory();
        }
        if (total > 0 && total < kMinScratch) {   // too little to be worth it: the images use the heap
            scratch_.release();
            total = 0;
        }
        if (total > 0) {
            log_.logf(LogLevel::Debug, "app", "Scratch arena: %u bytes in %d block(s)", static_cast<unsigned>(scratch_.capacity()), scratch_.segments());
            return true;
        }
        log_.logf(LogLevel::Debug, "app", "No scratch arena: free heap %u, largest block %u", static_cast<unsigned>(mem.freeHeap),
                  static_cast<unsigned>(mem.largestBlock));
        return false;
    };
    // The images at a working width: the picture with the canvas, then the
    // canvas with the mask (8-byte blocks); for Lines the canvas with the
    // line stages' memory at Tier 1, and the route's.
    const bool lines = job.settings.algorithm() == Algorithm::LineDrawing;
    auto need = [&](int width) -> size_t {
        const size_t canvas = canvasBytesFor(job, width);
        const size_t source = (static_cast<size_t>(job.sourceW) * static_cast<size_t>(job.sourceH) + 7) & ~static_cast<size_t>(7);
        if (lines) {
            const LineTier& t1 = lineTiers().front();
            return std::max({source + canvas, canvas + t1.strokeNeeds, static_cast<size_t>(t1.needs)}) + 512;
        }
        return std::max(source + canvas, 2 * canvas) + 256;
    };
    if (lines) {
        // Only what Tier 1 needs, so that the heap keeps its reserve beside it;
        // with less, the tier follows what was taken (and the heap's work memory).
        // The network's share makes the arena smaller, but not below the least
        // worth taking: without an arena the line drawing cannot be made.
        const size_t want = need(job.limits.maxWorkingWidth);
        const size_t others = network > 0 ? network + kRadioHeapKeep : kOthersHeapKeep;
        size_t target = std::min(room(kScratchHeapKeep + others), want);
        if (network > 0) {
            // The least arena with which Tier 1 can be chosen: the canvas and
            // Tier 1's stages, less the heap's least work memory beside it.
            const size_t wideAt = canvasBytesFor(job, job.limits.maxWorkingWidth) + lineTiers().front().strokeNeeds - kMinWorkMemory;
            if (target >= wideAt) {
                const size_t wide = room(kScratchHeapKeep + others + kWideHeapKeep);
                target = wide >= wideAt ? std::min(target, wide) : wideAt - kScratchSlack;
            }
        }
        if (target < kMinScratch + kScratchSlack) target = std::min({room(kScratchHeapKeep), want, kMinScratch + kScratchSlack});
        take(target);
        return std::string();
    }
    // The full width with every reserve kept, else the reduced width, keeping
    // the network's share and the raster looks' reserve while that is
    // possible and less of it rather than not converting.
    const size_t full = need(job.limits.maxWorkingWidth);
    if (room(kRasterHeapKeep + network) >= full && take(full)) return lowerWorkingWidth(job, mem, false);
    const int reduced = std::min(job.limits.maxWorkingWidth, p_.limits.lowMemoryWorkingWidth > 0 ? p_.limits.lowMemoryWorkingWidth : job.limits.maxWorkingWidth);
    const size_t small = need(reduced);
    for (size_t keep : {kRasterHeapKeep + network, kRasterHeapKeep, kRasterHeapLeast}) {
        if (room(keep) < small || !take(small)) continue;
        if (reduced >= job.limits.maxWorkingWidth) return lowerWorkingWidth(job, mem, false);
        job.limits.maxWorkingWidth = reduced;
        return "Memory is low" + std::string(networkStatus().active ? " while Wi-Fi is on" : "") + ": converted at reduced size (" +
               std::to_string(std::min(job.wantedWidth, reduced)) + " px wide).";
    }
    return lowerWorkingWidth(job, p_.system->memory(), true);
}

// The working copy of the picture on the internal store (kWorkSource):
// made once per picture from the memory card, streamed in small pieces, so
// that only the card's own buffers are needed while it is read. A picture
// stored on the internal store is read where it is.
Status Application::prepareWorkingSource(std::string& path) {
    if (!library_.find(ws_.artworkId)) return makeError(ErrorCode::NotFound, "No such artwork");
    if (p_.contentFs() == p_.fs) {
        path = library_.imageFile(ws_.artworkId);
        return Status::Ok();
    }
    path = kWorkSource;
    if (workSourceId_ == ws_.artworkId && p_.fs->exists(kWorkSource)) return Status::Ok();
    std::unique_ptr<IReadStream> in = library_.openImage(ws_.artworkId);
    if (!in) return makeError(ErrorCode::IoError, "The picture could not be read");
    workSourceId_.clear();
    (void)p_.fs->remove(kWorkSource);
    char buf[1024];
    bool first = true;
    Status st = Status::Ok();
    for (;;) {
        const size_t n = in->read(reinterpret_cast<uint8_t*>(buf), sizeof buf);
        if (n == 0) break;
        st = first ? p_.fs->writeFile(kWorkSource, buf, n) : p_.fs->appendFile(kWorkSource, buf, n);
        first = false;
        if (!st.ok()) break;
    }
    in.reset();
    if (st.ok() && first) st = makeError(ErrorCode::IoError, "The picture could not be read");
    if (!st.ok()) {
        (void)p_.fs->remove(kWorkSource);
        return makeError(st.code, "The picture could not be copied for the conversion: " + st.message);
    }
    workSourceId_ = ws_.artworkId;
    return Status::Ok();
}

// The images of a finished conversion, out of memory: written to the
// internal store; one in the arena that cannot be written is copied to the
// heap instead (or, without room there, dropped: the previews go, the path
// stays).
void Application::parkConverted(Converted& c) {
    const int w = c.tone.width(), h = c.tone.height();
    struct Item {
        GrayImage* img;
        const char* file;
        bool* parked;
    } items[] = {{&c.tone, kWorkTone, &c.toneParked}, {&c.mask, kWorkMask, &c.maskParked}};
    for (Item& it : items) {
        if (it.img->empty()) continue;
        if (writeGrayFile(*p_.fs, it.file, *it.img).ok()) {
            *it.parked = true;
            it.img->clear();
            continue;
        }
        (void)p_.fs->remove(it.file);
        if (!scratch_.owns(it.img->data())) continue;
        GrayImage copy = *it.img;   // outside any scope: from the heap
        *it.img = std::move(copy);
    }
    if (c.toneParked) {
        c.parkedWidth = w;
        c.parkedHeight = h;
    }
    // The dots (stippling, halftone) were only needed to plan the path.
    std::vector<Dot>().swap(c.dots);
}

void Application::removeParked() {
    if (!p_.limits.scratchArenaBytes) return;
    (void)p_.fs->remove(kWorkTone);
    (void)p_.fs->remove(kWorkMask);
}

Status Application::convertedImage(bool before, GrayImage& out) const {
    const Converted& c = ws_.converted;
    if (!ws_.hasConversion) return makeError(ErrorCode::NotFound, "Nothing has been converted");
    const bool mask = !before && (c.maskParked || !c.mask.empty());
    if (mask) {
        if (!c.maskParked) {
            out = c.mask;
            return out.empty() ? makeError(ErrorCode::OutOfMemory, "Not enough memory for the preview") : Status::Ok();
        }
        return readGrayFile(*p_.fs, kWorkMask, out);
    }
    if (!c.toneParked) {
        out = c.tone;
        return out.empty() && !c.tone.empty() ? makeError(ErrorCode::OutOfMemory, "Not enough memory for the preview") : Status::Ok();
    }
    return readGrayFile(*p_.fs, kWorkTone, out);
}

bool Application::releaseScratch() {
    if (processing_.load()) return false;
    if (!scratch_.reserved()) return true;
    // The workspace's images move to the heap (copies made outside any
    // scope); without room for them the previews go, the path stays.
    for (GrayImage* img : {&ws_.converted.tone, &ws_.converted.mask}) {
        if (img->empty() || !scratch_.owns(img->data())) continue;
        GrayImage copy = *img;
        if (copy.empty()) {
            clearConverted();
            ws_.hasConversion = false;
            ws_.revision++;
            revision_++;
            break;
        }
        *img = std::move(copy);
    }
    return scratch_.release();
}

void Application::cancelProcessing() {
    if (processing_.load()) progress_.cancel.store(true);
}

Status Application::saveConversion() {
    if (ws_.artworkId.empty()) return makeError(ErrorCode::InvalidState, "Select an artwork first");
    Status st = library_.saveConversion(ws_.artworkId, ws_.settings);
    if (st.ok()) revision_++;
    return st;
}

// ---- jobs ---------------------------------------------------------------------------

bool Application::jobRemovableByKiosk(const std::string& id) const {
    const JobSummary* j = library_.findJob(id);
    if (!j || !library_.isManagedJob(id)) return false;          // not kiosk-managed: protected
    if (job_.active() && jobHeader_.id == id) return false;       // being drawn
    const ArtworkMeta* a = library_.find(j->artworkId);
    return !(a && a->favorite);                                   // a favourite picture's jobs are protected
}

Status Application::saveJob(const std::string& name, std::string* jobIdOut, JobSave mode) {
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (!ws_.savedJobId.empty() && library_.findJob(ws_.savedJobId)) {
        if (jobIdOut) *jobIdOut = ws_.savedJobId;
        return Status::Ok();
    }
    if (!ws_.hasPath) return makeError(ErrorCode::InvalidState, "Generate the drawing path first");
    const ArtworkMeta* art = library_.find(ws_.artworkId);
    JobHeader header;
    header.id = library_.newJobId();
    header.name = sanitizeName(!name.empty() ? name : (art ? art->name : std::string("Drawing")));
    header.created = p_.clock->unixTime();
    header.artworkId = art ? art->id : std::string();
    header.settings = ws_.settings;
    header.settings.name = sanitizeName(ws_.settings.name);
    header.width = ws_.drawWidth;
    header.height = ws_.drawHeight;
    header.pathLength = ws_.stats.length;
    header.directionChanges = ws_.stats.directionChanges;
    header.estimatedSeconds = ws_.estimatedSeconds;
    header.pointCount = ws_.path.points();
    header.movements = header.pointCount - 1;
    // The job is written piece by piece from the stored path and validated
    // against the machine before it becomes a job; a job that fails is not kept.
    header.validated = true;
    const bool kiosk = mode == JobSave::Kiosk;
    // The picture's previous kiosk job is replaced once the new one is stored.
    std::string previous = kiosk && art && jobRemovableByKiosk(art->jobId) ? art->jobId : std::string();
    // The oldest removable kiosk job other than `keep` (oldest first, then by id: deterministic).
    auto oldestRemovable = [this](const std::string& keep) {
        const JobSummary* best = nullptr;
        for (const JobSummary& j : library_.jobs()) {
            if (j.id == keep || !jobRemovableByKiosk(j.id)) continue;
            if (!best || j.created < best->created || (j.created == best->created && j.id < best->id)) best = &j;
        }
        return best ? best->id : std::string();
    };
    Status st = library_.saveJobFromPath(header, ws_.path, &settings_.get().machine);
    for (int tries = 0; kiosk && !st.ok() && st.code == ErrorCode::StorageFull && tries < 16; tries++) {
        const std::string victim = !previous.empty() && library_.findJob(previous) ? previous : oldestRemovable(header.id);
        if (victim.empty()) {
            st = makeError(ErrorCode::StorageFull, "Storage is full and only protected drawings are left. Delete some in full mode.");
            break;
        }
        Status rm = deleteJob(victim);
        if (!rm.ok()) return rm;
        log_.log(LogLevel::Info, "app", "Storage full: removed simple-mode job " + victim + " to make room");
        if (victim == previous) previous.clear();
        st = library_.saveJobFromPath(header, ws_.path, &settings_.get().machine);
    }
    if (!st.ok()) return st;
    if (kiosk) {
        Status mk = library_.setManagedJob(header.id, true);
        if (!mk.ok()) log_.log(LogLevel::Warn, "app", "Could not mark the job as a simple-mode job: " + mk.message);
        if (!previous.empty() && previous != header.id && library_.findJob(previous)) {
            if (jobHeader_.id == previous) jobHeader_ = JobHeader();
            Status rm = library_.removeJob(previous);
            if (!rm.ok()) log_.log(LogLevel::Warn, "app", "Could not remove the replaced job: " + rm.message);
        }
        // Keep at most kKioskJobCap kiosk jobs, so the list stays usable for the full interface.
        while (library_.managedJobs().size() > kKioskJobCap) {
            const std::string victim = oldestRemovable(header.id);
            if (victim.empty()) break;
            if (jobHeader_.id == victim) jobHeader_ = JobHeader();
            if (!library_.removeJob(victim).ok()) break;
        }
    }
    art = library_.find(ws_.artworkId);
    if (art) library_.saveConversion(art->id, ws_.settings);
    ws_.savedJobId = header.id;
    jobHeader_ = header;
    if (job_.state() != JobState::Prepared && job_.state() != JobState::Ready) job_.transition(JobState::Prepared);
    if (jobIdOut) *jobIdOut = header.id;
    notify(LogLevel::Info, "Job '" + header.name + "' saved");
    return Status::Ok();
}

Status Application::createTestJob(TestPattern pattern, const TestPatternOptions& options, std::string* idOut) {
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    const MachineProfile& m = settings_.get().machine;
    Status st = m.validate();
    if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);
    const int w = std::min(m.drawWidth, m.travelMaxX), h = std::min(m.drawHeight, m.travelMaxY);
    std::vector<IPt> pts;   // a few hundred points (test_patterns.h)
    st = makeTestPattern(pattern, options, w, h, pts, m.margin);   // inside the safe zone along the edges
    if (!st.ok()) return st;

    JobHeader header;
    header.id = std::string("test-") + testPatternName(pattern);
    header.name = testPatternTitle(pattern);
    if (pattern == TestPattern::Speed) {
        header.id += "-" + std::to_string(options.slot + 1);
        header.name += " " + std::to_string(options.slot + 1);
    }
    header.created = p_.clock->unixTime();
    header.settings.name = "Machine test";
    header.settings.set(Param::Quality, static_cast<int>(Quality::Fastest));
    header.width = w;
    header.height = h;
    const PathStats stats = measurePath(pts);
    header.pathLength = stats.length;
    header.directionChanges = stats.directionChanges;
    header.estimatedSeconds = estimateDrawingTime(pts, settings_.get().motion.kinematics(qualitySpeedFactor(Quality::Fastest)));
    header.pointCount = static_cast<uint32_t>(pts.size());
    header.movements = header.pointCount - 1;
    header.validated = true;
    PathStore path;
    path.begin(nullptr, std::string(), static_cast<size_t>(-1), 0);
    for (const IPt& q : pts) path.add(q);
    st = path.finish();
    if (!st.ok()) return st;
    if (library_.findJob(header.id)) {
        if (jobHeader_.id == header.id) {
            st = clearJob();
            if (!st.ok()) return st;
        }
        st = library_.removeJob(header.id);
        if (!st.ok()) return st;
    }
    st = library_.saveJobFromPath(header, path, &m);
    if (!st.ok()) return st;
    revision_++;
    if (idOut) *idOut = header.id;
    return Status::Ok();
}

Status Application::loadJob(const std::string& id) {
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    std::unique_ptr<IReadStream> in = library_.openJob(id);
    if (!in) return makeError(ErrorCode::NotFound, "No such job");
    JobHeader h;
    Status st = validateJobStream(*in, nullptr, &h);
    if (!st.ok()) return st;
    if (job_.state() != JobState::Prepared) {
        st = job_.transition(JobState::Prepared);
        if (!st.ok()) return st;
    }
    jobHeader_ = h;
    if (ws_.savedJobId != id) {
        // The workspace previews belong to another conversion.
        std::string art = library_.find(h.artworkId) ? h.artworkId : std::string();
        uint32_t rev = ws_.revision + 1;
        resetWorkspace();
        ws_.revision = rev;
        ws_.artworkId = art;
        ws_.settings = h.settings;
        ws_.savedJobId = id;
    }
    revision_++;
    return Status::Ok();
}

Status Application::deleteJob(const std::string& id) {
    if (job_.active() && jobHeader_.id == id) return makeError(ErrorCode::InvalidState, "This job is being drawn");
    Status st = library_.removeJob(id);
    if (!st.ok()) return st;
    if (jobHeader_.id == id) {
        jobHeader_ = JobHeader();
        ws_.savedJobId.clear();
        if (!ws_.hasPath && job_.state() != JobState::Empty) job_.transition(JobState::Empty);
    }
    revision_++;
    return Status::Ok();
}

Status Application::clearJob() {
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    jobHeader_ = JobHeader();
    ws_.savedJobId.clear();
    if (job_.state() != JobState::Empty) {
        Status st = job_.transition(JobState::Empty);
        if (!st.ok()) return st;
    }
    revision_++;
    return Status::Ok();
}

bool Application::atOrigin() const {
    if (!position_.valid()) return false;
    return std::fabs(position_.logicalX()) < 0.75 && std::fabs(position_.logicalY()) < 0.75;
}

Status Application::startBlocker(bool allowUnsavedPath) const {
    const JobState s = job_.state();
    if (s == JobState::Fault || motion_.state() == MotionState::Fault)
        return makeError(ErrorCode::InvalidState, "The machine is in a fault state: " + motion_.faultMessage());
    if (s != JobState::Prepared && s != JobState::Ready)
        return makeError(ErrorCode::InvalidState, s == JobState::Empty ? "No drawing job is prepared" : std::string("The job is ") + jobStateName(s) + "; prepare it again");
    const bool saved = !jobHeader_.id.empty() && library_.findJob(jobHeader_.id);
    // A new workspace path that is not saved yet is what the simple mode will save and draw.
    const bool unsavedPath = allowUnsavedPath && ws_.hasPath && ws_.savedJobId.empty();
    if (!saved && !unsavedPath) return makeError(ErrorCode::InvalidState, "Save the job before drawing");
    Status st = settings_.get().machine.validate();
    if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);
    if (!settings_.get().machine.hasMotors()) return makeError(ErrorCode::Unsupported, "No motor hardware is configured");
    if (motion_.state() == MotionState::Uninitialized) return makeError(ErrorCode::InvalidState, "Motion is not initialized");
    if (!position_.valid()) return makeError(ErrorCode::InvalidState, "The position is not valid: jog to the start and set a drawing origin");
    if (shapeActive_) return makeError(ErrorCode::Busy, "A shape is being drawn");
    if (motion_.state() != MotionState::Idle) return makeError(ErrorCode::Busy, "The machine is still moving");
    if (!atOrigin()) return makeError(ErrorCode::InvalidState, "The stylus is not at the origin: return to it or set a new origin");
    return unsavedPath ? position_.checkDrawingFits(ws_.drawWidth, ws_.drawHeight) : position_.checkDrawingFits(jobHeader_.width, jobHeader_.height);
}

Status Application::makeReady() {
    if (job_.state() == JobState::Prepared && jobHeader_.id.empty() && ws_.hasPath) {
        Status st = saveJob("", nullptr);
        if (!st.ok()) return st;
    }
    Status st = startBlocker();
    if (!st.ok()) return st;
    if (job_.state() != JobState::Ready) {
        st = job_.transition(JobState::Ready);
        if (st.ok()) revision_++;
    }
    return st;
}

Status Application::startDrawing(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    st = makeReady();
    if (!st.ok()) return st;
    std::unique_ptr<IReadStream> in = library_.openJob(jobHeader_.id);
    if (!in) return makeError(ErrorCode::NotFound, "The job file is missing");
    // Full validation (checksum, every movement, travel limits) right before execution.
    JobHeader h;
    st = validateJobStream(*in, &settings_.get().machine, &h);
    if (!st.ok()) return st;
    JobLayout layout;
    st = readJobHeader(*in, h, layout);
    if (!st.ok()) return st;
    runStream_ = std::move(in);
    st = runReader_.open(*runStream_, layout);
    if (!st.ok()) {
        runStream_.reset();
        return st;
    }
    Kinematics k = stepKinematics(qualitySpeedFactor(h.settings.quality()));
    motion_.setKinematics(k);
    runCruiseSteps_ = k.maxSpeed;
    runEstimate_ = h.estimatedSeconds;
    st = markMoving();   // the saved position is never a rest record while drawing (SOT-POS-003)
    if (!st.ok()) {
        runStream_.reset();
        return st;
    }
    st = library_.setRunMarker(h.id, h.name);
    if (!st.ok()) {
        runStream_.reset();
        return makeError(st.code, "The run could not be recorded: " + st.message);
    }
    st = job_.transition(JobState::Running);
    if (!st.ok()) {
        runStream_.reset();
        library_.clearRunMarker();
        return st;
    }
    jobHeader_ = h;
    runFeedDone_ = false;
    runTotal_ = layout.pointCount;
    runStartMs_ = p_.clock->nowMs();
    runPausedMs_ = 0;
    notify(LogLevel::Info, "Drawing '" + h.name + "' started");
    feedMotion();
    return Status::Ok();
}

void Application::feedMotion() {
    while (!runFeedDone_ && motion_.queueFree() > 0) {
        IPt p;
        if (!runReader_.next(p)) {
            if (runReader_.failed()) {
                motion_.stop();
                notify(LogLevel::Error, "The job data could not be read; the drawing was stopped");
                endRun(JobState::Fault, "fault");
                return;
            }
            runFeedDone_ = true;
            break;
        }
        MotionCommand cmd;
        position_.logicalToPhysical(p.x, p.y, cmd.x, cmd.y);
        cmd.cruise = runCruiseSteps_;
        cmd.tag = runReader_.index();
        Status st = motion_.enqueue(cmd);
        if (!st.ok()) {
            if (st.code == ErrorCode::Busy) return;   // queue full; cannot happen after queueFree()
            motion_.stop();
            notify(LogLevel::Error, "A movement was refused (" + st.message + "); the drawing was stopped");
            endRun(JobState::Fault, "fault");
            return;
        }
    }
}

void Application::endRun(JobState finalState, const char* result) {
    JobProgress pr = progress();
    runStream_.reset();
    runFeedDone_ = true;
    library_.clearRunMarker();
    HistoryEntry e;
    e.jobId = jobHeader_.id;
    e.jobName = jobHeader_.name;
    e.result = result;
    e.when = p_.clock->unixTime();
    e.seconds = pr.elapsedSeconds;
    e.percent = finalState == JobState::Completed ? 100 : pr.percent;
    library_.addHistory(e);
    if (finalState == JobState::Completed && !jobHeader_.artworkId.empty()) library_.markDrawn(jobHeader_.artworkId, p_.clock->unixTime());
    job_.transition(finalState);
    motion_.setKinematics(stepKinematics(1.0));
    revision_++;
}

Status Application::pauseDrawing(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    if (job_.state() == JobState::Paused) return Status::Ok();
    if (job_.state() != JobState::Running) return makeError(ErrorCode::InvalidState, "No drawing is running");
    st = motion_.pause();
    if (!st.ok() && motion_.state() != MotionState::Idle) return st;
    job_.transition(JobState::Paused);
    pauseStartMs_ = p_.clock->nowMs();
    notify(LogLevel::Info, "Drawing paused");
    return Status::Ok();
}

Status Application::resumeDrawing(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    if (job_.state() != JobState::Paused) return makeError(ErrorCode::InvalidState, "The drawing is not paused");
    if (!position_.valid()) return makeError(ErrorCode::InvalidState, "The position is no longer valid; the drawing cannot continue");
    motion_.resume();   // the engine may already be idle (queue drained while pausing)
    job_.transition(JobState::Running);
    runPausedMs_ += p_.clock->nowMs() - pauseStartMs_;
    notify(LogLevel::Info, "Drawing resumed");
    return Status::Ok();
}

Status Application::stopDrawing() {
    if (job_.active()) {
        if (job_.state() == JobState::Paused) runPausedMs_ += p_.clock->nowMs() - pauseStartMs_;
        motion_.stop();
        endRun(JobState::Stopped, "stopped");
        notify(LogLevel::Info, "Drawing stopped");
        return Status::Ok();
    }
    if (shapeActive_) {
        endShape("stopped");   // first: nothing more is queued
        notify(LogLevel::Info, "Shape stopped");
    }
    if (motion_.moving() || motion_.state() == MotionState::Paused) {
        motion_.stop();
        revision_++;
    }
    return Status::Ok();
}

JobProgress Application::progress() const {
    JobProgress pr;
    if (runTotal_ < 2) return pr;
    pr.total = runTotal_ - 1;
    const JobState s = job_.state();
    if (s == JobState::Completed) {
        pr.done = pr.total;
    } else if (s == JobState::Running || s == JobState::Paused) {
        uint32_t tag = motion_.completedTag();
        pr.done = tag > 0 ? std::min(tag - 1, pr.total) : 0;
    } else {
        return pr;
    }
    pr.percent = static_cast<int>(static_cast<uint64_t>(pr.done) * 100 / pr.total);
    if (job_.active()) {
        uint64_t now = p_.clock->nowMs();
        uint64_t paused = runPausedMs_ + (s == JobState::Paused ? now - pauseStartMs_ : 0);
        pr.elapsedSeconds = static_cast<double>(now - runStartMs_ - paused) / 1000.0;
        double frac = static_cast<double>(pr.done) / pr.total;
        // Blend the planned estimate with the observed rate once there is data.
        double planned = runEstimate_ * (1.0 - frac);
        pr.remainingSeconds = (frac > 0.05) ? 0.5 * planned + 0.5 * pr.elapsedSeconds * (1.0 - frac) / frac : planned;
        const MachineProfile& m = settings_.get().machine;
        pr.speed = motion_.speed() / (0.5 * (m.stepsPerUnitX + m.stepsPerUnitY));
    }
    return pr;
}

// ---- manual control -------------------------------------------------------------------

Status Application::requireIdleMotion() const {
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    if (shapeActive_) return makeError(ErrorCode::Busy, "A shape is being drawn");
    if (!settings_.get().machine.hasMotors()) return makeError(ErrorCode::Unsupported, "No motor hardware is configured");
    if (motion_.state() == MotionState::Fault) return makeError(ErrorCode::InvalidState, "Motion fault: " + motion_.faultMessage());
    if (motion_.state() == MotionState::Uninitialized) return makeError(ErrorCode::InvalidState, "Motion is not initialized");
    return Status::Ok();
}

Status Application::jog(double dxUnits, double dyUnits, int speedPercent, const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    st = requireIdleMotion();
    if (!st.ok()) return st;
    if (!std::isfinite(dxUnits) || !std::isfinite(dyUnits) || std::fabs(dxUnits) > 2000 || std::fabs(dyUnits) > 2000 || (dxUnits == 0 && dyUnits == 0))
        return makeError(ErrorCode::InvalidArgument, "Invalid jog distance");
    if (speedPercent < 5 || speedPercent > 100) return makeError(ErrorCode::InvalidArgument, "Jog speed must be 5..100 percent");
    if (motion_.state() != MotionState::Idle) return makeError(ErrorCode::Busy, "The machine is still moving");
    st = settings_.get().machine.validate();
    if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);
    const MachineProfile& m = settings_.get().machine;
    MotionCommand cmd;
    int32_t sx, sy;
    m.unitsToSteps(dxUnits, dyUnits, sx, sy);
    cmd.x = position_.physicalX() + sx;
    cmd.y = position_.physicalY() + sy;
    Kinematics k = stepKinematics(1.0);
    k.maxSpeed = settings_.get().motion.maxSpeed * 0.5 * (m.stepsPerUnitX + m.stepsPerUnitY);
    motion_.setKinematics(k);
    cmd.cruise = k.maxSpeed * speedPercent / 100.0;
    // Without an origin there is no frame for the travel limits: the jog is
    // "unreferenced" (this is how the user reaches the start position).
    cmd.unreferenced = !position_.valid();
    if (cmd.x != position_.physicalX() || cmd.y != position_.physicalY()) {
        st = position_.checkPhysicalTarget(cmd.x, cmd.y, cmd.unreferenced);   // a refused jog writes nothing
        if (!st.ok()) return st;
        st = markMoving();
        if (!st.ok()) return st;
    }
    st = motion_.enqueue(cmd);
    if (st.ok()) revision_++;
    return st;
}

Status Application::jogToward(int dirX, int dirY, int speedPercent, const std::string& controller) {
    if (dirX < -1 || dirX > 1 || dirY < -1 || dirY > 1 || (dirX == 0 && dirY == 0))
        return makeError(ErrorCode::InvalidArgument, "Invalid jog direction");
    const double kMax = 2000;   // jog()'s largest distance
    double dx = dirX * kMax, dy = dirY * kMax;
    if (position_.valid()) {
        // To the limit on each axis that moves; nothing if that axis is already there.
        const MachineProfile& m = settings_.get().machine;
        const double eps = 0.5 / std::min(m.stepsPerUnitX, m.stepsPerUnitY);
        const double lx = position_.logicalX(), ly = position_.logicalY();
        dx = dirX > 0 ? m.travelMaxX - lx : dirX < 0 ? m.travelMinX - lx : 0;
        dy = dirY > 0 ? m.travelMaxY - ly : dirY < 0 ? m.travelMinY - ly : 0;
        if (dx * dirX <= eps) dx = 0;
        if (dy * dirY <= eps) dy = 0;
        if (dx == 0 && dy == 0) return makeError(ErrorCode::OutOfRange, "At the travel limit");
        dx = clampT(dx, -kMax, kMax);
        dy = clampT(dy, -kMax, kMax);
    }
    return jog(dx, dy, speedPercent, controller);
}

void Application::stopManual() {
    if (job_.active()) return;
    if (shapeActive_) endShape("stopped");   // a shape is a manual movement: it ends here, for good
    if (motion_.moving()) {
        motion_.stop();
        revision_++;
    }
}

Status Application::goToOrigin(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    st = requireIdleMotion();
    if (!st.ok()) return st;
    if (!position_.valid()) return makeError(ErrorCode::InvalidState, "No drawing origin is set");
    if (motion_.state() != MotionState::Idle) return makeError(ErrorCode::Busy, "The machine is still moving");
    MotionCommand cmd;
    position_.logicalToPhysical(0, 0, cmd.x, cmd.y);
    if (cmd.x == position_.physicalX() && cmd.y == position_.physicalY()) return Status::Ok();   // already there
    st = markMoving();
    if (!st.ok()) return st;
    motion_.setKinematics(stepKinematics(1.0));
    st = motion_.enqueue(cmd);
    if (st.ok()) revision_++;
    return st;
}

Status Application::setOrigin(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    st = requireIdleMotion();
    if (!st.ok()) return st;
    if (motion_.state() != MotionState::Idle) return makeError(ErrorCode::Busy, "Wait until the machine has stopped");
    position_.setOrigin();   // logical frame only: the physical counters are untouched
    notify(LogLevel::Info, "Drawing origin set");
    return Status::Ok();
}

Status Application::clearOrigin(const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    if (shapeActive_) return makeError(ErrorCode::InvalidState, "A shape is being drawn");
    position_.clearOrigin();
    notify(LogLevel::Info, "Drawing origin cleared");
    return Status::Ok();
}

// ---- shapes around the stylus (SOT-UI-005, ADR-000223) -------------------------------------------

Status Application::prepareShape(ShapeKind kind, double sizeMm, ShapePath& path) const {
    if (static_cast<int>(kind) >= kShapeKinds) return makeError(ErrorCode::InvalidArgument, "Unknown shape");
    if (!std::isfinite(sizeMm) || sizeMm < 1 || sizeMm > 1000) return makeError(ErrorCode::InvalidArgument, "The shape's size must be 1..1000 mm");
    const MachineProfile& m = settings_.get().machine;
    Status st = m.validate();
    if (!st.ok()) return makeError(ErrorCode::InvalidState, "The machine settings are invalid: " + st.message);
    if (!position_.valid()) return makeError(ErrorCode::InvalidState, "The position is not valid: set a drawing origin first");
    // Chords no farther than one motor step from the curve: round at the machine's resolution.
    const double tolerance = clampT(2.0 / (m.stepsPerUnitX + m.stepsPerUnitY), 0.01, 10.0);
    st = path.init(kind, sizeMm / m.mmPerUnit, tolerance);
    if (!st.ok()) return st;
    if (shapeInside(path)) return Status::Ok();
    char text[200];
    const int largest = largestShapeMm(kind);
    if (largest > 0)
        snprintf(text, sizeof(text), "A %g mm %s does not fit here: the largest that fits around this point is %d mm (a shape stays inside the edge safe zone and the travel limits)",
                 sizeMm, shapeName(kind), largest);
    else
        snprintf(text, sizeof(text), "No %s fits here: move the stylus away from the edge (a shape stays inside the edge safe zone and the travel limits)", shapeName(kind));
    return makeError(ErrorCode::OutOfRange, text);
}

bool Application::shapeInside(const ShapePath& path) const {
    // Every point exactly as it will be queued (its motor steps from the
    // centre), back in the logical frame: inside the drawing area less the
    // margin, which lies inside the travel limits (as for a job). The lines
    // between points stay inside too: the zone is a rectangle.
    const MachineProfile& m = settings_.get().machine;
    const double x0 = m.margin, y0 = m.margin;
    const double x1 = std::min(m.drawWidth, m.travelMaxX) - m.margin, y1 = std::min(m.drawHeight, m.travelMaxY) - m.margin;
    const int32_t px = position_.physicalX(), py = position_.physicalY();
    const double eps = 1e-6;
    for (uint32_t i = 0; i < path.count(); i++) {
        const ShapePoint p = path.at(i);
        int32_t sx, sy;
        m.unitsToSteps(p.x, p.y, sx, sy);
        double lx, ly;
        position_.physicalToLogical(px + sx, py + sy, lx, ly);
        if (lx < x0 - eps || ly < y0 - eps || lx > x1 + eps || ly > y1 + eps) return false;
        if (position_.checkPhysicalTarget(px + sx, py + sy, false).code == ErrorCode::OutOfRange) return false;
    }
    return true;
}

int Application::largestShapeMm(ShapeKind kind) const {
    if (static_cast<int>(kind) >= kShapeKinds || !position_.valid()) return 0;
    const MachineProfile& m = settings_.get().machine;
    if (!m.validate().ok()) return 0;
    const double x0 = m.margin, y0 = m.margin;
    const double x1 = std::min(m.drawWidth, m.travelMaxX) - m.margin, y1 = std::min(m.drawHeight, m.travelMaxY) - m.margin;
    // An upper bound first: points are rounded to motor steps (two steps of
    // room more) and the heart's chords lie inside its curve (1 % more). Then
    // whole millimetres downwards, checked point by point as drawShape will:
    // the first that passes is the largest.
    const double step = 1.0 / std::min(m.stepsPerUnitX, m.stepsPerUnitY);
    const double units = 1.01 * largestShapeSize(kind, position_.logicalX(), position_.logicalY(), x0, y0, x1, y1, -2 * step);
    const double tolerance = clampT(2.0 / (m.stepsPerUnitX + m.stepsPerUnitY), 0.01, 10.0);
    const int top = static_cast<int>(std::min(1000.0, std::floor(units * m.mmPerUnit)));
    for (int mm = top; mm >= 1 && mm > top - 16; mm--) {
        ShapePath path;
        if (!path.init(kind, mm / m.mmPerUnit, tolerance).ok()) {
            if (mm / m.mmPerUnit > kMaxShapeUnits) continue;   // too large for any shape: smaller ones next
            return 0;                                         // smaller than a shape can be
        }
        if (shapeInside(path)) return mm;
    }
    return 0;
}

Status Application::shapeFits(ShapeKind kind, double sizeMm) const {
    ShapePath path;
    return prepareShape(kind, sizeMm, path);
}

Status Application::drawShape(ShapeKind kind, double sizeMm, const std::string& controller) {
    Status st = checkControl(controller);
    if (!st.ok()) return st;
    st = requireIdleMotion();   // no drawing, no other shape, motors, no fault
    if (!st.ok()) return st;
    if (motion_.state() != MotionState::Idle) return makeError(ErrorCode::Busy, "The machine is still moving");
    ShapePath path;
    st = prepareShape(kind, sizeMm, path);   // valid position; every point inside the safe zone and the limits
    if (!st.ok()) return st;
    st = markMoving();   // a restart during the shape leaves the position invalid (SOT-POS-003)
    if (!st.ok()) return st;
    const Quality q = static_cast<Quality>(clampT(settings_.get().drawing.quality, 0, static_cast<int>(Quality::Count) - 1));
    const Kinematics k = stepKinematics(qualitySpeedFactor(q));
    motion_.setKinematics(k);
    shape_ = path;
    shapeActive_ = true;
    shapeNext_ = 0;
    shapeX0_ = position_.physicalX();
    shapeY0_ = position_.physicalY();
    shapeCruise_ = k.maxSpeed;
    ShapeStatus& last = shapeLast_;
    last = ShapeStatus();
    last.active = true;
    last.result = "drawing";
    last.kind = kind;
    last.sizeMm = sizeMm;
    last.sizeUnits = path.size();
    last.total = path.movements();
    last.radiusLineUnits = path.radiusLine();
    last.lengthUnits = path.length();
    {
        // The estimate the jobs get, over the points in whole units.
        DrawingTimeEstimator est(settings_.get().motion.kinematics(qualitySpeedFactor(q)));
        const double cx = position_.logicalX(), cy = position_.logicalY();
        for (uint32_t i = 0; i < path.count(); i++) {
            const ShapePoint p = path.at(i);
            est.add(IPt(static_cast<int>(std::lround(cx + p.x)), static_cast<int>(std::lround(cy + p.y))));
        }
        last.estimatedSeconds = est.finish();
    }
    log_.logf(LogLevel::Info, "shape", "%s %g mm (%.1f units) around %.1f, %.1f: %u movements, radius line %.1f units", shapeName(kind), sizeMm,
              path.size(), position_.logicalX(), position_.logicalY(), static_cast<unsigned>(path.movements()), path.radiusLine());
    feedShape();
    revision_++;
    return Status::Ok();
}

void Application::feedShape() {
    const MachineProfile& m = settings_.get().machine;
    while (shapeActive_ && shapeNext_ < shape_.count() && motion_.queueFree() > 0) {
        const ShapePoint p = shape_.at(shapeNext_);
        int32_t sx, sy;
        m.unitsToSteps(p.x, p.y, sx, sy);   // from the centre: no rounding accumulates, and the last point is the centre itself
        MotionCommand cmd;
        cmd.x = shapeX0_ + sx;
        cmd.y = shapeY0_ + sy;
        cmd.cruise = shapeCruise_;
        cmd.tag = shapeNext_ + 1;
        Status st = motion_.enqueue(cmd);
        if (!st.ok()) {
            if (st.code == ErrorCode::Busy) return;
            motion_.stop();
            endShape("fault");
            notify(LogLevel::Error, "A movement of the shape was refused (" + st.message + "); the shape was stopped");
            return;
        }
        shapeNext_++;
    }
}

void Application::endShape(const char* result) {
    if (!shapeActive_) return;
    shapeLast_ = shapeStatus();
    shapeActive_ = false;
    shapeLast_.active = false;
    shapeLast_.result = result;
    if (std::strcmp(result, "completed") == 0) {
        shapeLast_.done = shapeLast_.total;
        shapeLast_.percent = 100;
    }
    motion_.setKinematics(stepKinematics(1.0));
    revision_++;
}

ShapeStatus Application::shapeStatus() const {
    ShapeStatus s = shapeLast_;
    if (shapeActive_ && s.total > 0) {
        const uint32_t tag = motion_.completedTag();   // point i has tag i + 1; movement i ends at point i
        s.done = tag > 1 ? std::min(tag - 1, s.total) : 0;
        s.percent = static_cast<int>(static_cast<uint64_t>(s.done) * 100 / s.total);
    }
    return s;
}

// ---- control authority -------------------------------------------------------------------

Status Application::acquireControl(const std::string& controller, bool force) {
    if (controller.empty() || controller.size() > 56) return makeError(ErrorCode::InvalidArgument, "Invalid controller id");
    const uint64_t now = p_.clock->nowMs();
    const bool free = controlOwner_.empty() || controlOwner_ == controller || now - controlActivityMs_ > kControlHoldMs;
    // The touchscreen is physically at the machine and always wins.
    if (!free && !force && controller != kTouchController)
        return makeError(ErrorCode::Busy, "Another controller (" + std::string(controlOwner_ == kTouchController ? "the touchscreen" : "a browser session") + ") is in control");
    if (controlOwner_ != controller) {
        log_.logf(LogLevel::Info, "app", "Control taken by %s", controller == kTouchController ? "touchscreen" : "browser session");
        revision_++;
    }
    controlOwner_ = controller;
    controlActivityMs_ = now;
    return Status::Ok();
}

void Application::releaseControl(const std::string& controller) {
    if (controlOwner_ == controller) {
        controlOwner_.clear();
        revision_++;
    }
}

Status Application::checkControl(const std::string& controller) {
    if (controller == kTouchController) return acquireControl(controller, false);
    if (controller.empty() || controlOwner_ != controller)
        return makeError(ErrorCode::Forbidden, "This session does not have control; take control first");
    controlActivityMs_ = p_.clock->nowMs();
    return Status::Ok();
}

// ---- settings / system ---------------------------------------------------------------------

Status Application::updateSettings(const Settings& s) {
    const Settings& cur = settings_.get();
    const MachineProfile &a = s.machine, &b = cur.machine;
    const bool machineChanged = a.name != b.name || a.driver != b.driver || a.drawWidth != b.drawWidth || a.drawHeight != b.drawHeight || a.margin != b.margin ||
                                a.travelMinX != b.travelMinX || a.travelMaxX != b.travelMaxX || a.travelMinY != b.travelMinY ||
                                a.travelMaxY != b.travelMaxY || !a.sameFrame(b) || a.calibrated != b.calibrated;
    const bool motionChanged = s.motion.maxSpeed != cur.motion.maxSpeed || s.motion.defaultSpeed != cur.motion.defaultSpeed ||
                               s.motion.acceleration != cur.motion.acceleration || s.motion.deceleration != cur.motion.deceleration ||
                               s.motion.smoothing != cur.motion.smoothing || s.motion.holdMotorsWhenIdle != cur.motion.holdMotorsWhenIdle;
    if ((machineChanged || motionChanged) && (job_.active() || shapeActive_ || motion_.moving()))
        return makeError(ErrorCode::InvalidState, "Machine and motion settings cannot change while the machine is moving");
    const bool apChanged = s.network.apEnabled != cur.network.apEnabled || s.network.ssid != cur.network.ssid;
    if (s.network.apEnabled && !p_.network) return makeError(ErrorCode::Unsupported, "Wi-Fi is not available on this platform");
    // Switched off, the access point stops before the settings are saved:
    // while it runs too little memory is free for the save (8.5 KB on the
    // board, REQ-CHAT-20261205-018). If the save then fails it stays off
    // (what was asked); the stored setting is unchanged.
    const bool apStopsFirst = apChanged && p_.network && !s.network.apEnabled;
    if (apStopsFirst) p_.network->stop();
    Status st = settings_.update(s);
    if (!st.ok()) return st;
    if (machineChanged || motionChanged) {
        applyMachine();
        if (machineChanged && (ws_.hasPath || !jobHeader_.id.empty())) {
            // Prepared work was planned for the previous machine.
            if (job_.state() == JobState::Ready) job_.transition(JobState::Prepared);
        }
    }
    if (p_.display && p_.display->supportsBacklight()) p_.display->setBacklight(settings_.get().display.brightness);
    if (apChanged && p_.network && !apStopsFirst) {
        p_.network->stop();
        if (s.network.apEnabled) {
            releaseScratch();   // the access point needs the memory more
            st = p_.network->start(s.network.ssid);
            if (!st.ok()) notify(LogLevel::Warn, "The Wi-Fi access point could not be started: " + st.message);
        }
    }
    revision_++;
    return Status::Ok();
}

Status Application::setNetworkEnabled(bool enabled) {
    Settings s = settings_.get();
    s.network.apEnabled = enabled;
    return updateSettings(s);
}

Status Application::factoryReset() {
    if (job_.active() || shapeActive_ || motion_.moving()) return makeError(ErrorCode::InvalidState, "Stop the machine before a factory reset");
    if (processing_.load()) return makeError(ErrorCode::Busy, "Processing is in progress");
    if (p_.network) p_.network->stop();
    library_.eraseAll();
    if (p_.contentFs()->exists(kSeededFlag)) p_.contentFs()->remove(kSeededFlag);
    if (p_.contentFs()->exists(kGallerySeededFlag)) p_.contentFs()->remove(kGallerySeededFlag);
    if (p_.contentFs()->exists(kGalleryStarters)) p_.contentFs()->remove(kGalleryStarters);
    Status st = settings_.factoryReset();
    resetWorkspace();
    jobHeader_ = JobHeader();
    job_.restore(JobState::Empty);
    position_.invalidate("Factory reset: set a drawing origin");
    storePosition(PositionRecord());   // no saved position survives a factory reset
    applyMachine();
    notify(LogLevel::Warn, "Factory reset complete; restart to finish");
    return st;
}

NetworkLinkStatus Application::networkStatus() const { return p_.network ? p_.network->status() : NetworkLinkStatus(); }
PowerStatus Application::powerStatus() const { return p_.power->read(); }
MemoryInfo Application::memoryInfo() const { return p_.system->memory(); }

size_t Application::pictureRoom() const {
    const MemoryInfo mi = p_.system ? p_.system->memory() : MemoryInfo();
    if (!mi.available) return static_cast<size_t>(-1);
    const size_t keep = kFrameHeapKeep + (networkStatus().active ? kWifiHeapKeep : 0);
    return std::min<size_t>(mi.largestBlock > kScratchSlack ? mi.largestBlock - kScratchSlack : 0, mi.freeHeap > keep ? mi.freeHeap - keep : 0);
}

size_t Application::pictureRoomOf(void* application) { return static_cast<const Application*>(application)->pictureRoom(); }

std::string Application::memoryAdvice(bool atDevice) const {
    if (processing_.load()) return "Wait until the picture being prepared is ready, then try again.";
    if (!networkStatus().active) return "Switch the device off and on, then try again.";
    return atDevice ? "Switch the Wi-Fi off, or the device off and on, then try again." : "Try again in a moment. If it stays, switch the device off and on.";
}
std::string Application::hardwareProfile() const { return p_.system->hardwareProfile(); }

void Application::requestRestart() {
    if (job_.active()) stopDrawing();
    log_.log(LogLevel::Warn, "app", "Restart requested");
    p_.system->restart();
}

Status Application::clearMotionFault() {
    if (job_.active()) return makeError(ErrorCode::InvalidState, "A drawing is in progress");
    if (motion_.state() != MotionState::Fault && job_.state() != JobState::Fault) return makeError(ErrorCode::InvalidState, "There is no fault to clear");
    if (motion_.state() == MotionState::Fault) {
        Status st = motion_.clearFault();
        if (!st.ok()) return st;
        st = motion_.initialize();
        if (!st.ok()) return st;
    }
    if (job_.state() == JobState::Fault) job_.transition(jobHeader_.id.empty() ? JobState::Empty : JobState::Prepared);
    notify(LogLevel::Info, "Fault cleared; set a new drawing origin");
    return Status::Ok();
}

// ---- main loop ----------------------------------------------------------------------------

void Application::motionTick(uint32_t elapsedMicros) { motion_.advance(elapsedMicros); }

void Application::tick() {
    if (processing_.load() && processingDone_.load()) finishProcessing();

    const MotionState ms = motion_.state();
    if (job_.active()) {
        if (ms == MotionState::Fault) {
            notify(LogLevel::Error, "Motion fault: " + motion_.faultMessage());
            endRun(JobState::Fault, "fault");
        } else if (!position_.valid()) {
            // The position became uncertain mid-run: never keep drawing blind.
            motion_.stop();
            notify(LogLevel::Error, "The position became uncertain; the drawing was stopped. " + position_.invalidReason());
            endRun(JobState::Stopped, "stopped");
        } else if (job_.state() == JobState::Running) {
            feedMotion();
            if (job_.state() == JobState::Running && runFeedDone_ && motion_.state() == MotionState::Idle && motion_.queueDepth() == 0) {
                endRun(JobState::Completed, "completed");
                notify(LogLevel::Info, "Drawing '" + jobHeader_.name + "' completed");
            }
        }
    } else if (shapeActive_) {
        if (ms == MotionState::Fault) {
            notify(LogLevel::Error, "Motion fault: " + motion_.faultMessage());
            endShape("fault");
        } else if (!position_.valid()) {
            // The position became uncertain: never keep drawing blind.
            motion_.stop();
            endShape("stopped");
            notify(LogLevel::Error, "The position became uncertain; the shape was stopped. " + position_.invalidReason());
        } else if (ms == MotionState::Stopping ||
                   (ms == MotionState::Idle && motion_.queueDepth() == 0 && motion_.completedTag() != shapeNext_)) {
            endShape("stopped");   // stopped from elsewhere: what was queued is gone, nothing more is queued
        } else {
            feedShape();
            if (shapeActive_ && shapeNext_ >= shape_.count() && motion_.state() == MotionState::Idle && motion_.queueDepth() == 0 &&
                motion_.completedTag() == shapeNext_) {
                endShape("completed");
                char text[96];
                snprintf(text, sizeof(text), "%s %g mm drawn, back at its centre", shapeTitle(shapeLast_.kind), shapeLast_.sizeMm);
                notify(LogLevel::Info, text);
            }
        }
        if (job_.state() == JobState::Ready) {   // the stylus has left the origin
            job_.transition(JobState::Prepared);
            revision_++;
        }
    } else if (job_.state() == JobState::Ready && !startBlocker().ok()) {
        job_.transition(JobState::Prepared);   // e.g. the origin was cleared or the stylus moved
        revision_++;
    } else if (ms == MotionState::Fault && job_.state() != JobState::Fault && job_.state() != JobState::Empty &&
               canTransition(job_.state(), JobState::Fault)) {
        job_.transition(JobState::Fault);
        revision_++;
    }
    if (ms != lastMotionState_) {
        lastMotionState_ = ms;
        revision_++;
    }
    trackPosition();
}

// ---- the saved position (SOT-POS-003, ADR-000217) --------------------------------------------

void Application::restorePosition() {
    PositionRecord r;
    Status read = makeError(ErrorCode::NotFound, "No saved position");
    if (p_.fs->exists(kPositionRecordPath)) {
        std::string payload;
        read = readSealed(*p_.fs, kPositionRecordPath, payload, 256);
        if (read.ok()) read = parsePositionRecord(payload, r);
    }
    savedPosition_ = read.ok() ? r : PositionRecord();
    savedPositionReadable_ = read.ok() || read.code == ErrorCode::NotFound;
    if (interruptedAtStartup_) return;   // SOT-PROD-004: the interrupted drawing's reason stands
    const RestoreDecision d = decideRestore(read, r, settings_.get().machine, position_.physicalX(), position_.physicalY());
    if (!d.restore) {
        position_.invalidate(d.reason);
        if (read.code != ErrorCode::NotFound) log_.log(LogLevel::Info, "position", "Position not restored: " + d.reason);
        return;
    }
    position_.restoreOrigin(d.originX, d.originY);   // logical frame only: the counters are untouched
    log_.logf(LogLevel::Info, "position", "Position restored from the last stop: %.1f, %.1f units from the origin", position_.logicalX(),
              position_.logicalY());
}

Status Application::storePosition(const PositionRecord& r) {
    Status st;
    if (r.state == SavedMotion::None) {
        if (!p_.fs->exists(kPositionRecordPath)) {
            savedPosition_ = r;
            savedPositionReadable_ = true;
            return st;
        }
        st = p_.fs->remove(kPositionRecordPath);
    } else {
        p_.fs->makeDir("/cfg");
        st = writeSealed(*p_.fs, kPositionRecordPath, serializePositionRecord(r));
    }
    if (!st.ok()) {
        log_.log(LogLevel::Warn, "position", "The position could not be saved: " + st.message);
        return st;
    }
    savedPosition_ = r;
    savedPositionReadable_ = true;
    positionWrites_++;
    return st;
}

Status Application::markMoving() {
    restingSeen_ = false;
    // Only a rest record would restore a position: anything else stays as it is.
    if (savedPosition_.state != SavedMotion::Idle) return Status::Ok();
    PositionRecord r = savedPosition_;
    r.state = SavedMotion::Moving;
    Status st = storePosition(r);
    if (st.ok()) return st;
    // The rest record must not outlive the movement: remove it instead, and
    // refuse to move when even that fails.
    if (storePosition(PositionRecord()).ok()) return Status::Ok();
    return makeError(st.code, "The position could not be saved before moving: " + st.message);
}

void Application::trackPosition() {
    // At rest: no drawing, nothing moving or queued, every event sent to the motors.
    const MotionState ms = motion_.state();
    const IStepperDriver* driver = motion_.driver();
    const bool moving = job_.active() || shapeActive_ || ms == MotionState::Running || ms == MotionState::Pausing || ms == MotionState::Stopping ||
                        ms == MotionState::Paused || motion_.queueDepth() > 0 || (driver && driver->outputPending() > 0);
    const uint64_t now = p_.clock->nowMs();
    if (moving) {
        restingSeen_ = false;
    } else if (!restingSeen_) {
        restingSeen_ = true;
        restingSinceMs_ = now;
    }
    if (job_.active() || shapeActive_) return;   // a drawing or a shape keeps its "moving" record until it has ended
    PositionRecord want;         // no origin: no record
    if (position_.valid()) {
        want.state = SavedMotion::Idle;
        want.offsetX = position_.physicalX() - position_.originPhysicalX();
        want.offsetY = position_.physicalY() - position_.originPhysicalY();
        want.machine = machineFingerprint(settings_.get().machine);
    }
    if (want == savedPosition_ && savedPositionReadable_) return;
    if (positionRetryMs_ && now < positionRetryMs_) return;
    if (moving) return;   // an invalid position is forgotten, a valid one saved, only at rest
    if (want.state == SavedMotion::Idle && now - restingSinceMs_ < kRestSettleMs) return;
    positionRetryMs_ = storePosition(want).ok() ? 0 : now + kPositionRetryMs;
}

}  // namespace sot
