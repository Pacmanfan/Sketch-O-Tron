#include <algorithm>
#include <cmath>
#include <cstring>

#include "alloc_track.h"
#include "configuration/settings.h"
#include "fixtures.h"
#include "platform/posix_fs.h"
#include "storage/library.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
struct LibRig {
    MemFileSystem fs;
    Logger log{32};
    Library lib;
    explicit LibRig(uint64_t capacity = 4 * 1024 * 1024) : fs(capacity), lib(fs, log, ResourceLimits::desktop()) { lib.init(); }
    std::string add(const std::string& name, int64_t now = 100) {
        std::string png = encodePng(photoImage(120, 90));
        ArtworkMeta m;
        return lib.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), name, now, m).ok() ? m.id : "";
    }
};
DrawingJob jobFor(const std::string& id, const std::string& art) {
    DrawingJob j;
    j.header.id = id;
    j.header.name = "Job";
    j.header.artworkId = art;
    j.header.width = 560;
    j.header.height = 400;
    j.path = {{0, 0}, {10, 0}, {10, 10}};
    return j;
}
}  // namespace

TEST(storage_atomic_write_survives_an_interrupted_write) {
    MemFileSystem fs;
    REQUIRE_OK(writeSealed(fs, "/cfg/x", "version one"));
    fs.failWriteAfter(1);                                       // power cut during the next write
    CHECK(!writeSealed(fs, "/cfg/x", "version two, much longer").ok());
    std::string payload;
    REQUIRE_OK(readSealed(fs, "/cfg/x", payload));
    CHECK_EQ(payload, std::string("version one"));              // the committed file is intact
    CHECK(!fs.exists("/cfg/x.tmp"));
}

TEST(storage_sealed_files_detect_corruption_and_truncation) {
    MemFileSystem fs;
    REQUIRE_OK(writeSealed(fs, "/cfg/x", "{\"a\":1}"));
    std::string payload;
    std::string* raw = fs.raw("/cfg/x");
    REQUIRE(raw != nullptr);
    std::string original = *raw;
    (*raw)[raw->size() - 2] = '9';
    CHECK_CODE(readSealed(fs, "/cfg/x", payload), ErrorCode::Corrupt);
    *raw = original.substr(0, original.size() - 3);
    CHECK_CODE(readSealed(fs, "/cfg/x", payload), ErrorCode::Corrupt);
    *raw = "garbage";
    CHECK_CODE(readSealed(fs, "/cfg/x", payload), ErrorCode::Corrupt);
    CHECK_CODE(readSealed(fs, "/cfg/missing", payload), ErrorCode::NotFound);
}

TEST(storage_save_load_delete_artwork) {
    LibRig r;
    std::string id = r.add("Flowers");
    REQUIRE(!id.empty());
    const ArtworkMeta* m = r.lib.find(id);
    REQUIRE(m != nullptr);
    CHECK_EQ(m->name, std::string("Flowers"));
    CHECK_EQ(m->originalFormat, std::string("png"));
    CHECK_EQ(m->width, 120);
    GrayImage img, thumb;
    REQUIRE_OK(r.lib.loadImage(id, img));
    CHECK(img == photoImage(120, 90));
    REQUIRE_OK(r.lib.loadThumb(id, thumb));
    CHECK_EQ(thumb.width(), kThumbWidth);
    CHECK_EQ(thumb.height(), kThumbHeight);
    std::string original;
    REQUIRE_OK(r.lib.loadOriginal(id, original));
    CHECK(original.compare(1, 3, "PNG") == 0);
    REQUIRE_OK(r.lib.remove(id));
    CHECK(r.lib.find(id) == nullptr);
    CHECK_CODE(r.lib.loadImage(id, img), ErrorCode::NotFound);
    CHECK_CODE(r.lib.remove(id), ErrorCode::NotFound);
    std::vector<FileInfo> left;
    r.fs.list("/art", left);
    CHECK(left.empty());                                        // no orphaned files
}

namespace {
// A library on a file system that streams (MemFileSystem holds a file
// whole), as the board has it without a card: the rig works in its scratch
// directory and the store's root is as long as the board's mount point
// (BoardDir, fixtures.h; the internal store's, the longer of the two), so
// what the file system layer asks the heap for to open a file is the
// board's. With the scratch directory as the root, the count of a picture
// that is copied was that directory's path (112 bytes with a path of 1
// character, 160 at 58, 304 at 200, 4,104 at 4,000; REQ-CHAT-20261206-017).
struct BoardLibRig {
    BoardDir dir;
    PosixFileSystem fs;
    Logger log{32};
    Library lib;
    explicit BoardLibRig(const std::string& name)
        : dir(name), fs(dir.entered ? std::string(kBoardInternal) : dir.path, 4 * 1024 * 1024), lib(fs, log, ResourceLimits::embedded()) {}
    ~BoardLibRig() {
        dir.leave();
        removeHostTree(dir.path);
    }
};
// Library::loadImageInto with what it holds beside the canvas counted. The
// read ends with nothing it made still held: a block that stayed would be
// something made on first use and kept, which the first read of a process
// would count and every later one would not, so a figure would depend on
// what ran before.
Status readIntoCanvas(Library& lib, const std::string& id, GrayImage& canvas, size_t& used) {
    const size_t before = heapLive();
    Status st;
    {
        const HeapBudget budget(1 << 20);
        st = lib.loadImageInto(id, canvas, 0xC9);
        used = budget.used();
    }
    if (st.ok()) CHECK_EQ(heapLive(), before);   // (a failure's message is held by `st`)
    return st;
}
}  // namespace

// Through a staging store (the device with a memory card): a baseline JPEG
// goes there a band of rows at a time and its thumbnail is made from there;
// a PNG is decoded whole first. Either way the stored picture, its thumbnail
// and its original are those of an import written directly, and nothing
// staged is left (REQ-CHAT-20261205-017).
// The kiosk's Picture screen reads the stored picture into its preview
// buffer a row at a time (REQ-CHAT-20261205-017): fitted into the canvas,
// never enlarged, centred on the fill; the same pixels as the picture (or as
// resizeImage of it when it is reduced); a damaged file is refused.
TEST(storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time) {
    BoardLibRig rig("intocanvas");
    REQUIRE(rig.dir.entered);
    PosixFileSystem& fs = rig.fs;
    Library& lib = rig.lib;
    REQUIRE_OK(lib.init());
    for (const auto& size : {std::make_pair(160, 107), std::make_pair(160, 160), std::make_pair(90, 150), std::make_pair(37, 23)}) {
        const std::string png = encodePng(photoImage(size.first, size.second));
        ArtworkMeta m;
        REQUIRE_OK(lib.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Picture", 100, m));
        GrayImage whole;
        REQUIRE_OK(lib.loadImage(m.id, whole));
        GrayImage canvas;
        REQUIRE(canvas.create(168, 120, 0));
        const uint8_t* buffer = canvas.data();
        size_t used = 0;
        REQUIRE_OK(readIntoCanvas(lib, m.id, canvas, used));
        if (getenv("SOT_MEMLAB")) printf("LAB picture into a canvas: %d x %d, %zu B\n", whole.width(), whole.height(), used);
        if (heapCountsMalloc()) CHECK(used < 8 * 1024);   // the picture is never in memory whole: a row, the resizer's open rows
        CHECK(canvas.data() == buffer);
        const double f = std::min({1.0, 168.0 / whole.width(), 120.0 / whole.height()});
        const int w = f >= 1.0 ? whole.width() : static_cast<int>(whole.width() * f + 0.5);
        const int h = f >= 1.0 ? whole.height() : static_cast<int>(whole.height() * f + 0.5);
        GrayImage expect = whole;
        if (f < 1.0) REQUIRE_OK(resizeImage(whole, w, h, expect));
        const int ox = (168 - w) / 2, oy = (120 - h) / 2;
        int wrong = 0;
        for (int y = 0; y < 120; y++)
            for (int x = 0; x < 168; x++) {
                const bool in = x >= ox && x < ox + w && y >= oy && y < oy + h;
                if (canvas.at(x, y) != (in ? expect.at(x - ox, y - oy) : 0xC9)) wrong++;
            }
        CHECK_EQ(wrong, 0);
        // A damaged stored picture is refused.
        std::string file;
        REQUIRE_OK(fs.readFile("/art/" + m.id + ".gray", file, 1 << 20));
        file[file.size() / 2] ^= 0x5A;
        REQUIRE_OK(fs.writeFile("/art/" + m.id + ".gray", file.data(), file.size()));
        CHECK_CODE(lib.loadImageInto(m.id, canvas, 0xC9), ErrorCode::Corrupt);
    }
    GrayImage none;
    CHECK(!lib.loadImageInto("nope", none, 0).ok());
}

// The count is the same wherever the source tree is and whatever the process
// ran before (REQ-CHAT-20261206-017): the picture that is copied (all that
// is held beside the canvas is the file system layer's), read by the rig and
// the counted read of the case above, in a scratch directory with a short
// name and in one whose name is 180 characters longer. Both times the read
// asks the heap for the same blocks in the same order, so no figure counted
// there can differ. What ran before cannot reach a figure either: a read
// ends with nothing it made still held (readIntoCanvas), whichever case of
// the process is the first to read a picture this way.
TEST(storage_a_stored_picture_read_is_the_same_wherever_the_tree_is_and_whatever_ran_before) {
    size_t used[2] = {0, 0};
    uint64_t asked[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        BoardLibRig rig(k ? "intocanvas_dir-" + std::string(180, 'x') : std::string("intocanvas_dir"));
        REQUIRE(rig.dir.entered);
        REQUIRE_OK(rig.lib.init());
        const std::string png = encodePng(photoImage(160, 107));
        ArtworkMeta m;
        REQUIRE_OK(rig.lib.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Picture", 100, m));
        GrayImage canvas;
        REQUIRE(canvas.create(168, 120, 0));
        Status st;
        asked[k] = heapRequestsOf([&] { st = readIntoCanvas(rig.lib, m.id, canvas, used[k]); });
        CHECK_OK(st);
    }
    CHECK(used[0] > 0);   // the open is inside the count
    CHECK_EQ(used[0], used[1]);
    CHECK_EQ(asked[0], asked[1]);
    if (getenv("SOT_MEMLAB"))
        printf("LAB picture into a canvas in two directories: %zu B and %zu B, requests %016llx and %016llx\n", used[0], used[1],
               static_cast<unsigned long long>(asked[0]), static_cast<unsigned long long>(asked[1]));
}

TEST(storage_a_staged_import_stores_what_a_direct_one_does) {
    const ResourceLimits limits = ResourceLimits::embedded();
    const std::string files[] = {encodeJpeg(photoImage(160, 114), 90), encodeJpeg(photoImage(37, 23), 90), encodePng(photoImage(120, 90))};
    for (const std::string& file : files) {
        MemFileSystem card(4 * 1024 * 1024), internal(4 * 1024 * 1024), flat(4 * 1024 * 1024);
        Logger log{32};
        Library staged(card, log, limits), direct(flat, log, limits);
        REQUIRE_OK(staged.init());
        REQUIRE_OK(direct.init());
        staged.setStaging(&internal);
        ArtworkMeta a, b;
        const uint8_t* d = reinterpret_cast<const uint8_t*>(file.data());
        REQUIRE_OK(staged.importImage(d, file.size(), "Phone", 100, a));
        REQUIRE_OK(direct.importImage(d, file.size(), "Phone", 100, b));
        CHECK_EQ(a.originalFormat, b.originalFormat);
        CHECK_EQ(a.width, b.width);
        CHECK_EQ(a.height, b.height);
        GrayImage ia, ib, ta, tb;
        REQUIRE_OK(staged.loadImage(a.id, ia));
        REQUIRE_OK(direct.loadImage(b.id, ib));
        CHECK(ia == ib);
        REQUIRE_OK(staged.loadThumb(a.id, ta));
        REQUIRE_OK(direct.loadThumb(b.id, tb));
        CHECK(ta == tb);
        std::string oa, ob;
        REQUIRE_OK(staged.loadOriginal(a.id, oa));
        REQUIRE_OK(direct.loadOriginal(b.id, ob));
        CHECK(oa == ob && oa == file);
        std::vector<FileInfo> left;
        (void)internal.list("/tmp", left);
        CHECK(left.empty());
    }
    // A damaged JPEG fails and leaves nothing staged or stored.
    MemFileSystem card(4 * 1024 * 1024), internal(4 * 1024 * 1024);
    Logger log{32};
    Library staged(card, log, limits);
    REQUIRE_OK(staged.init());
    staged.setStaging(&internal);
    std::string bad = encodeJpeg(photoImage(160, 114), 90);
    bad.resize(bad.size() / 2);
    ArtworkMeta m;
    CHECK(!staged.importImage(reinterpret_cast<const uint8_t*>(bad.data()), bad.size(), "Bad", 100, m).ok());
    std::vector<FileInfo> left;
    (void)internal.list("/tmp", left);
    CHECK(left.empty());
    CHECK(staged.artworks().empty());
}

TEST(storage_library_persists_across_restart) {
    MemFileSystem fs;
    Logger log(16);
    std::string id, jobId = "job-0001";
    {
        Library lib(fs, log, ResourceLimits::desktop());
        lib.init();
        std::string png = encodePng(photoImage(100, 80));
        ArtworkMeta m;
        REQUIRE_OK(lib.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Keep me", 5, m));
        id = m.id;
        REQUIRE_OK(lib.setFavorite(id, true));
        REQUIRE_OK(lib.rename(id, "Renamed"));
        REQUIRE_OK(lib.saveConversion(id, *findBuiltinProfile("Logo")));
        REQUIRE_OK(lib.saveJob(jobFor(jobId, id)));
        HistoryEntry e;
        e.jobId = jobId;
        e.result = "completed";
        REQUIRE_OK(lib.addHistory(e));
    }
    Library again(fs, log, ResourceLimits::desktop());
    REQUIRE_OK(again.init());
    const ArtworkMeta* m = again.find(id);
    REQUIRE(m != nullptr);
    CHECK_EQ(m->name, std::string("Renamed"));
    CHECK(m->favorite);
    CHECK(m->processed);
    CHECK(m->settings.algorithm() == Algorithm::Threshold);
    CHECK_EQ(m->jobId, jobId);                                  // the job was linked to its artwork
    REQUIRE(again.findJob(jobId) != nullptr);
    CHECK_EQ(again.findJob(jobId)->pointCount, 3u);
    CHECK_EQ(again.history().size(), static_cast<size_t>(1));
    // New ids never collide with stored ones.
    std::string png = encodePng(photoImage(50, 50));
    ArtworkMeta other;
    REQUIRE_OK(again.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Second", 6, other));
    CHECK(other.id != id);
    CHECK(again.newJobId() != jobId);
}

TEST(storage_recovers_from_incomplete_writes_at_startup) {
    MemFileSystem fs;
    Logger log(16);
    {
        Library lib(fs, log, ResourceLimits::desktop());
        lib.init();
    }
    // Leftovers of a write that never committed, plus scratch files.
    fs.writeFile("/art/art-0009.gray.tmp", "partial", 7);
    fs.writeFile("/jobs/job-0003.sotj.tmp", "partial", 7);
    fs.writeFile("/tmp/upload.part", "scratch", 7);
    Library lib(fs, log, ResourceLimits::desktop());
    REQUIRE_OK(lib.init());
    CHECK(!fs.exists("/art/art-0009.gray.tmp"));
    CHECK(!fs.exists("/jobs/job-0003.sotj.tmp"));
    CHECK(!fs.exists("/tmp/upload.part"));
    CHECK(lib.artworks().empty());
    CHECK(lib.jobs().empty());
}

TEST(storage_skips_and_reports_corrupted_files) {
    LibRig r;
    std::string good = r.add("Good"), bad = r.add("Bad");
    REQUIRE_OK(r.lib.saveJob(jobFor("job-0001", good)));
    REQUIRE_OK(r.lib.saveJob(jobFor("job-0002", good)));
    (*r.fs.raw("/art/" + bad + ".meta"))[30] ^= 0x55;           // damaged metadata
    (*r.fs.raw("/jobs/job-0002.sotj"))[1] = 'X';                // damaged job
    Library again(r.fs, r.log, ResourceLimits::desktop());
    REQUIRE_OK(again.init());
    CHECK(again.find(good) != nullptr);
    CHECK(again.find(bad) == nullptr);
    CHECK(again.findJob("job-0001") != nullptr);
    CHECK(again.findJob("job-0002") == nullptr);
    CHECK_EQ(again.problems().size(), static_cast<size_t>(2));  // reported, not silently dropped
    CHECK(r.fs.exists("/art/" + bad + ".meta"));                // and never deleted automatically
    // A damaged image is caught when it is loaded.
    (*r.fs.raw("/art/" + good + ".gray"))[40] ^= 0x10;
    GrayImage img;
    CHECK_CODE(again.loadImage(good, img), ErrorCode::Corrupt);
}

TEST(storage_exhaustion_is_reported_and_leaves_nothing_behind) {
    LibRig r(72 * 1024);                                        // a very small store
    int stored = 0;
    Status last;
    for (int i = 0; i < 20; i++) {
        std::string png = encodePng(photoImage(120, 90));
        ArtworkMeta m;
        last = r.lib.importImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Art", i, m);
        if (!last.ok()) break;
        stored++;
    }
    CHECK(stored >= 1);
    CHECK_CODE(last, ErrorCode::StorageFull);
    CHECK_EQ(r.lib.artworks().size(), static_cast<size_t>(stored));
    std::vector<FileInfo> files;
    r.fs.list("/art", files);
    for (const auto& f : files) CHECK(f.name.find(".tmp") == std::string::npos);
    // Everything that was stored is still readable.
    GrayImage img;
    for (const auto& a : r.lib.artworks()) CHECK_OK(r.lib.loadImage(a.id, img));
    StorageUsage u = r.lib.usage();
    CHECK(u.used <= u.total);
    CHECK_EQ(u.artworkCount, static_cast<size_t>(stored));
}

TEST(storage_filters_duplicate_and_drawn_tracking) {
    LibRig r;
    std::string a = r.add("A", 10), b = r.add("B", 20), c = r.add("C", 30);
    REQUIRE_OK(r.lib.setFavorite(b, true));
    REQUIRE_OK(r.lib.markDrawn(a, 99));
    auto all = r.lib.filtered(ArtworkFilter::All);
    REQUIRE(all.size() == 3);
    CHECK_EQ(all[0]->id, c);                                    // newest first
    CHECK_EQ(r.lib.filtered(ArtworkFilter::Favorites).size(), static_cast<size_t>(1));
    CHECK_EQ(r.lib.filtered(ArtworkFilter::Drawn)[0]->id, a);
    ArtworkMeta copy;
    REQUIRE_OK(r.lib.duplicate(a, "", 40, nullptr, copy));
    CHECK_EQ(copy.name, std::string("A copy"));
    CHECK_EQ(copy.parentId, a);
    CHECK(copy.id != a);
    GrayImage x, y;
    REQUIRE_OK(r.lib.loadImage(a, x));
    REQUIRE_OK(r.lib.loadImage(copy.id, y));
    CHECK(x == y);
    CHECK_CODE(r.lib.rename(a, "bad/name"), ErrorCode::InvalidArgument);
    CHECK_CODE(r.lib.rename("nope", "x"), ErrorCode::NotFound);
}

TEST(storage_jobs_save_list_delete_and_reject_invalid) {
    LibRig r;
    std::string art = r.add("A");
    REQUIRE_OK(r.lib.saveJob(jobFor("job-0001", art)));
    CHECK_EQ(r.lib.jobs().size(), static_cast<size_t>(1));
    std::string data;
    REQUIRE_OK(r.lib.readJob("job-0001", data));
    DrawingJob back;
    REQUIRE_OK(deserializeJob(data, back));
    CHECK_EQ(back.path.size(), static_cast<size_t>(3));
    DrawingJob bad = jobFor("job-0002", art);
    bad.path[1] = IPt(9999, 0);
    CHECK_CODE(r.lib.saveJob(bad), ErrorCode::OutOfRange);      // invalid jobs are never stored
    CHECK(r.lib.findJob("job-0002") == nullptr);
    CHECK_CODE(r.lib.importJob("not a job"), ErrorCode::Corrupt);
    CHECK(r.lib.openJob("../../etc/passwd") == nullptr);        // ids cannot address other files
    CHECK(r.lib.openJob("job-9999") == nullptr);
    REQUIRE_OK(r.lib.removeJob("job-0001"));
    CHECK(r.lib.find(art)->jobId.empty());                      // the artwork link is cleared
    CHECK_CODE(r.lib.removeJob("job-0001"), ErrorCode::NotFound);
}

TEST(storage_run_marker_reports_an_interrupted_run_once) {
    LibRig r;
    std::string id, name;
    CHECK(!r.lib.takeInterruptedRun(id, name));
    REQUIRE_OK(r.lib.setRunMarker("job-0007", "Night sky"));
    Library again(r.fs, r.log, ResourceLimits::desktop());
    again.init();
    REQUIRE(again.takeInterruptedRun(id, name));
    CHECK_EQ(id, std::string("job-0007"));
    CHECK_EQ(name, std::string("Night sky"));
    CHECK(!again.takeInterruptedRun(id, name));                 // consumed
    REQUIRE_OK(again.setRunMarker("job-0008", "x"));
    REQUIRE_OK(again.clearRunMarker());
    CHECK(!again.takeInterruptedRun(id, name));                 // a clean end leaves no marker
}

TEST(storage_posix_filesystem_roundtrip_and_path_safety) {
    std::string dir = scratchDir("posixfs");
    PosixFileSystem fs(dir, 64 * 1024);
    REQUIRE_OK(fs.makeDir("/art"));
    REQUIRE_OK(fs.writeFile("/art/a.bin", "hello", 5));
    std::string data;
    REQUIRE_OK(fs.readFile("/art/a.bin", data, 100));
    CHECK_EQ(data, std::string("hello"));
    CHECK_EQ(fs.fileSize("/art/a.bin"), static_cast<int64_t>(5));
    CHECK_CODE(fs.readFile("/art/a.bin", data, 2), ErrorCode::TooLarge);
    CHECK_CODE(fs.readFile("/../outside", data, 100), ErrorCode::InvalidArgument);   // no traversal
    CHECK(!fs.writeFile("relative.txt", "x", 1).ok());
    REQUIRE_OK(fs.rename("/art/a.bin", "/art/b.bin"));
    std::vector<FileInfo> list;
    REQUIRE_OK(fs.list("/art", list));
    REQUIRE(list.size() == 1);
    CHECK_EQ(list[0].name, std::string("b.bin"));
    std::string big(70 * 1024, 'x');
    CHECK_CODE(fs.writeFile("/art/big", big.data(), big.size()), ErrorCode::StorageFull);   // capacity enforced
    auto in = fs.openRead("/art/b.bin");
    REQUIRE(in != nullptr);
    uint8_t buf[8];
    CHECK_EQ(in->read(buf, 8), static_cast<size_t>(5));
    REQUIRE_OK(fs.remove("/art/b.bin"));
    CHECK(!fs.exists("/art/b.bin"));
    removeHostTree(dir);
}

// ---- configuration ----------------------------------------------------------------

TEST(config_defaults_are_valid_and_roundtrip) {
    Settings s;
    CHECK_OK(s.validate());
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK_EQ(back.toJson().dump(), s.toJson().dump());
    CHECK_EQ(back.version, kSettingsVersion);
    CHECK(!back.network.apEnabled);                             // Wi-Fi is opt-in
    CHECK(!back.machine.calibrated);                            // never claimed without a calibration
}

// SOT-UI-011 (REQ-CHAT-20261206-005): the text of the QR code that joins a
// phone to the access point. The common "WIFI:" form: type "nopass" (the
// access point is open) and the name, with `\ ; , : "` each preceded by a
// backslash; no password field. Read back the way a phone reads it (fields
// end at a ';' that no backslash precedes), it gives the name again for
// every printable character.
TEST(config_wifi_join_text_names_the_open_access_point) {
    CHECK_EQ(wifiJoinText(Settings().network.ssid), std::string("WIFI:T:nopass;S:Sketch-O-Tron;;"));   // the default name
    CHECK_EQ(wifiJoinText("My Etch A Sketch"), std::string("WIFI:T:nopass;S:My Etch A Sketch;;"));     // spaces as they are
    CHECK_EQ(wifiJoinText("a\\b;c,d:e\"f"), std::string("WIFI:T:nopass;S:a\\\\b\\;c\\,d\\:e\\\"f;;"));
    CHECK_EQ(wifiJoinText("100% 'home' <1/2>"), std::string("WIFI:T:nopass;S:100% 'home' <1/2>;;"));  // nothing else is escaped
    CHECK_EQ(wifiJoinText(std::string(32, ';')).size(), static_cast<size_t>(82));                      // the longest: QR version 5
    auto fields = [](const std::string& text) {   // the fields of a WIFI: text, unescaped
        std::vector<std::string> out;
        if (text.compare(0, 5, "WIFI:") != 0) return out;
        std::string cur;
        for (size_t i = 5; i < text.size(); i++) {
            if (text[i] == '\\' && i + 1 < text.size()) cur += text[++i];
            else if (text[i] == ';') out.push_back(cur), cur.clear();
            else cur += text[i];
        }
        if (!cur.empty()) out.push_back("unterminated: " + cur);
        return out;
    };
    std::string all;   // every printable ASCII character, in valid names of 32
    for (char c = 0x20; c < 0x7F; c++) all += c;
    for (size_t at = 0; at < all.size(); at += 32) {
        const std::string name = all.substr(at, 32);
        REQUIRE(isValidSsid(name));
        const std::string text = wifiJoinText(name);
        CHECK(text.size() <= 82);
        const std::vector<std::string> f = fields(text);
        REQUIRE(f.size() == 3);
        CHECK_EQ(f[0], std::string("T:nopass"));
        CHECK_EQ(f[1], "S:" + name);
        CHECK_EQ(f[2], std::string());             // the closing ";;"
    }
}

TEST(config_simple_mode_flag_defaults_on_round_trips_and_old_files_load) {
    Settings s;
    CHECK(s.system.kiosk);                                       // the simple mode at power-on by default
    s.system.kiosk = false;
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK(!back.system.kiosk);
    // A file written before the flag existed has no "kiosk" key: it loads, with the default.
    Json old = Settings().toJson();
    Json sys = Json::object();
    sys.set("first_run_done", true);
    old.set("system", sys);
    Settings fromOld;
    REQUIRE_OK(Settings::fromJson(old, fromOld));
    CHECK(fromOld.system.kiosk);
    CHECK(fromOld.system.firstRunDone);
    CHECK_EQ(fromOld.version, kSettingsVersion);                 // no version change was needed
    // A present but invalid value fails the whole document, as for every key.
    Json bad = Settings().toJson();
    Json badSys = bad.get("system");
    badSys.set("kiosk", 3);
    bad.set("system", badSys);
    Settings out;
    CHECK_CODE(Settings::fromJson(bad, out), ErrorCode::InvalidArgument);
    // The choice persists in the store.
    MemFileSystem fs;
    {
        SettingsStore store(fs, Settings());
        REQUIRE_OK(store.load());
        Settings next = store.get();
        next.system.kiosk = false;
        REQUIRE_OK(store.update(next));
    }
    SettingsStore store(fs, Settings());
    REQUIRE_OK(store.load());
    CHECK(!store.get().system.kiosk);
}

TEST(config_axis_swap_defaults_off_round_trips_and_old_files_load) {
    Settings s;
    CHECK(!s.machine.swapXY);
    s.machine.swapXY = true;
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK(back.machine.swapXY);
    CHECK(!back.machine.sameFrame(Settings().machine));          // the swap is part of the coordinate frame
    // A file written before the key existed loads with the swap off, without a version change.
    Json old = Settings().toJson();
    Json m = Json::object();
    m.set("invert_x", true);
    old.set("machine", m);
    Settings fromOld;
    REQUIRE_OK(Settings::fromJson(old, fromOld));
    CHECK(!fromOld.machine.swapXY);
    CHECK(fromOld.machine.invertX);
    Json bad = Settings().toJson();
    Json badM = bad.get("machine");
    badM.set("swap_xy", 1);
    bad.set("machine", badM);
    Settings out;
    CHECK_CODE(Settings::fromJson(bad, out), ErrorCode::InvalidArgument);
}

TEST(config_margin_defaults_to_zero_round_trips_and_is_validated) {
    Settings s;
    CHECK_EQ(s.machine.margin, 0);
    s.machine.margin = 20;
    REQUIRE_OK(s.validate());
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK_EQ(back.machine.margin, 20);
    CHECK(back.machine.sameFrame(Settings().machine));            // not part of the coordinate frame
    // A file written before the key existed loads with no margin, without a version change.
    Json old = Settings().toJson();
    Json m = Json::object();
    m.set("draw_width", 588);
    old.set("machine", m);
    Settings fromOld;
    REQUIRE_OK(Settings::fromJson(old, fromOld));
    CHECK_EQ(fromOld.machine.margin, 0);
    // Negative, or too large to leave a drawing area of 50 units, is refused.
    Settings badS;
    badS.machine.margin = -1;
    CHECK_CODE(badS.validate(), ErrorCode::InvalidArgument);
    badS.machine.margin = (std::min(badS.machine.drawWidth, badS.machine.drawHeight) - 50) / 2 + 1;
    CHECK_CODE(badS.validate(), ErrorCode::InvalidArgument);
}

TEST(config_mm_per_unit_defaults_round_trips_and_is_validated) {
    // The scale of sizes given in millimetres (the Shapes screen, SOT-UI-005).
    Settings s;
    CHECK_EQ(s.machine.mmPerUnit, 0.25);
    s.machine.mmPerUnit = 0.2547;
    REQUIRE_OK(s.validate());
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK_EQ(back.machine.mmPerUnit, 0.2547);
    CHECK(back.machine.sameFrame(Settings().machine));            // not part of the coordinate frame
    // A file written before the key existed loads with 0.25, without a version change.
    Json old = Settings().toJson();
    Json m = Json::object();
    m.set("draw_width", 588);
    old.set("machine", m);
    Settings fromOld;
    REQUIRE_OK(Settings::fromJson(old, fromOld));
    CHECK_EQ(fromOld.machine.mmPerUnit, 0.25);
    CHECK_EQ(fromOld.version, kSettingsVersion);
    // Out of 0.01..10, or not a number, is refused.
    Settings badS;
    badS.machine.mmPerUnit = 0.005;
    CHECK_CODE(badS.validate(), ErrorCode::InvalidArgument);
    badS.machine.mmPerUnit = 11;
    CHECK_CODE(badS.validate(), ErrorCode::InvalidArgument);
    Json text = Settings().toJson();
    Json tm = Json::object();
    tm.set("mm_per_unit", "a quarter");
    text.set("machine", tm);
    Settings out;
    CHECK_CODE(Settings::fromJson(text, out), ErrorCode::InvalidArgument);
}

TEST(storage_managed_job_list_persists_and_never_names_a_missing_job) {
    LibRig r;
    const std::string art = r.add("A");
    REQUIRE_OK(r.lib.saveJob(jobFor("job-0001", art)));
    REQUIRE_OK(r.lib.saveJob(jobFor("job-0002", art)));
    CHECK(!r.lib.isManagedJob("job-0001"));                      // nothing is managed unless marked
    REQUIRE_OK(r.lib.setManagedJob("job-0002", true));
    CHECK_CODE(r.lib.setManagedJob("job-9999", true), ErrorCode::NotFound);
    {
        Library again(r.fs, r.log, ResourceLimits::desktop());   // survives a restart
        REQUIRE_OK(again.init());
        CHECK(again.isManagedJob("job-0002"));
        CHECK(!again.isManagedJob("job-0001"));
    }
    REQUIRE_OK(r.lib.removeJob("job-0002"));                     // removing a job removes it from the list
    CHECK(!r.lib.isManagedJob("job-0002"));
    CHECK(r.lib.managedJobs().empty());
    // A damaged list: no job is managed (so none can be removed by the retention rule), and it is reported.
    REQUIRE_OK(r.lib.setManagedJob("job-0001", true));
    REQUIRE_OK(r.fs.writeFile("/cfg/managed_jobs", "garbage", 7));
    Library damaged(r.fs, r.log, ResourceLimits::desktop());
    REQUIRE_OK(damaged.init());
    CHECK(damaged.managedJobs().empty());
    CHECK(!damaged.problems().empty());
    // Factory reset forgets the list.
    REQUIRE_OK(r.lib.eraseAll());
    CHECK(r.lib.managedJobs().empty());
    CHECK(!r.fs.exists("/cfg/managed_jobs"));
}

TEST(config_persists_and_survives_restart) {
    MemFileSystem fs;
    {
        SettingsStore store(fs, Settings());
        REQUIRE_OK(store.load());
        Settings s = store.get();
        s.display.brightness = 35;
        s.network.ssid = "My Sketcher";
        s.motion.defaultSpeed = 60;
        s.system.firstRunDone = true;
        REQUIRE_OK(store.update(s));
    }
    SettingsStore store(fs, Settings());
    REQUIRE_OK(store.load());
    CHECK_EQ(store.get().display.brightness, 35);
    CHECK_EQ(store.get().network.ssid, std::string("My Sketcher"));
    CHECK_NEAR(store.get().motion.defaultSpeed, 60, 1e-9);
    CHECK(store.get().system.firstRunDone);
}

// Settings version 2 (ADR-000215): the line drawing ("Lines") is the default
// conversion profile. A version 1 file loads; its default profile becomes
// Lines only when it is still version 1's default.
TEST(config_version_1_files_load_and_the_old_default_profile_becomes_lines) {
    CHECK_EQ(kSettingsVersion, 2);
    CHECK_EQ(Settings().drawing.profile, std::string("Lines"));
    for (const char* stored : {"Photograph", "Portrait"}) {
        MemFileSystem fs;
        Json old = Settings().toJson();
        old.set("version", 1);
        Json drawing = old.get("drawing");
        drawing.set("profile", stored);
        old.set("drawing", drawing);
        Json display = old.get("display");
        display.set("brightness", 42);
        old.set("display", display);
        REQUIRE_OK(fs.makeDir("/cfg"));
        REQUIRE_OK(writeSealed(fs, "/cfg/settings", old.dump()));
        SettingsStore store(fs, Settings());
        REQUIRE_OK(store.load());
        CHECK_EQ(store.get().version, kSettingsVersion);
        CHECK_EQ(store.get().display.brightness, 42);                      // the rest as stored
        const std::string want = std::string(stored) == "Photograph" ? "Lines" : stored;
        CHECK_EQ(store.get().drawing.profile, want);
        REQUIRE_OK(store.save());                                           // written as version 2
        std::string payload;
        REQUIRE_OK(readSealed(fs, "/cfg/settings", payload));
        Json saved;
        REQUIRE(Json::parse(payload, saved));
        CHECK_EQ(saved.get("version").asInt(0), 2);
        // A version 2 file keeps the profile it names, the old default too.
        Settings chosen = store.get();
        chosen.drawing.profile = "Photograph";
        REQUIRE_OK(store.update(chosen));
        SettingsStore again(fs, Settings());
        REQUIRE_OK(again.load());
        CHECK_EQ(again.get().drawing.profile, std::string("Photograph"));
    }
    // The default profile draws the line drawing.
    MemFileSystem fs;
    SettingsStore store(fs, Settings());
    ConversionSettings def;
    REQUIRE(store.findProfile(Settings().drawing.profile, def));
    CHECK(def.algorithm() == Algorithm::LineDrawing && def.style() == Style::Outline);
    // A later version is refused (and the file kept aside), as before.
    Json future = Settings().toJson();
    future.set("version", 3);
    Settings out;
    CHECK_CODE(Settings::fromJson(future, out), ErrorCode::Unsupported);
}

TEST(config_invalid_values_are_rejected_not_applied) {
    MemFileSystem fs;
    SettingsStore store(fs, Settings());
    store.load();
    Settings s = store.get();
    s.machine.stepsPerUnitX = 0;
    CHECK_CODE(store.update(s), ErrorCode::InvalidArgument);
    s = store.get();
    s.motion.defaultSpeed = s.motion.maxSpeed + 1;
    CHECK_CODE(store.update(s), ErrorCode::InvalidArgument);
    s = store.get();
    s.machine.travelMaxX = -5;
    CHECK_CODE(store.update(s), ErrorCode::InvalidArgument);
    s = store.get();
    s.machine.driver = "gpio-13";                               // no speculative hardware
    CHECK_CODE(store.update(s), ErrorCode::InvalidArgument);
    s = store.get();
    s.network.ssid = std::string(33, 'a');
    CHECK_CODE(store.update(s), ErrorCode::InvalidArgument);
    CHECK_OK(store.get().validate());                           // the active settings were never touched
    Json typed = Settings().toJson();
    Json machine = typed.get("machine");
    machine.set("draw_width", "wide");
    typed.set("machine", machine);
    Settings out;
    CHECK_CODE(Settings::fromJson(typed, out), ErrorCode::InvalidArgument);
    Json future = Settings().toJson();
    future.set("version", 99);
    CHECK_CODE(Settings::fromJson(future, out), ErrorCode::Unsupported);
}

TEST(config_corrupt_file_falls_back_to_defaults_and_reports) {
    MemFileSystem fs;
    {
        SettingsStore store(fs, Settings());
        Settings s;
        s.display.brightness = 20;
        REQUIRE_OK(store.update(s));
    }
    (*fs.raw("/cfg/settings"))[25] ^= 0x7F;
    SettingsStore store(fs, Settings());
    Status st = store.load();
    CHECK(!st.ok());                                            // the problem is reported...
    CHECK(!store.loadProblem().empty());
    CHECK_EQ(store.get().display.brightness, Settings().display.brightness);   // ...safe defaults are active...
    CHECK(fs.exists("/cfg/settings.bad"));                      // ...and the old file is kept, not discarded
    CHECK_OK(store.get().validate());
    // A stored but invalid value is treated the same way.
    MemFileSystem fs2;
    Json j = Settings().toJson();
    Json machine = j.get("machine");
    machine.set("steps_per_unit_x", 0);
    j.set("machine", machine);
    REQUIRE_OK(writeSealed(fs2, "/cfg/settings", j.dump()));
    SettingsStore store2(fs2, Settings());
    CHECK(!store2.load().ok());
    CHECK_OK(store2.get().machine.validate());
}

TEST(config_user_profiles_never_overwrite_builtin_presets) {
    MemFileSystem fs;
    SettingsStore store(fs, Settings());
    ConversionSettings mine = *findBuiltinProfile("Photograph");
    mine.set(Param::Contrast, 55);
    CHECK_CODE(store.saveProfile(mine), ErrorCode::Forbidden);  // still named "Photograph"
    mine.name = "My Photo";
    REQUIRE_OK(store.saveProfile(mine));
    ConversionSettings found;
    REQUIRE(store.findProfile("Photograph", found));
    CHECK_EQ(found.get(Param::Contrast), 10);                   // the original preset is preserved
    REQUIRE(store.findProfile("My Photo", found));
    CHECK_EQ(found.get(Param::Contrast), 55);
    CHECK_EQ(store.allProfiles().size(), static_cast<size_t>(11));   // Lines, the nine of V1 and mine
    SettingsStore again(fs, Settings());
    REQUIRE_OK(again.loadProfiles());
    CHECK_EQ(again.userProfiles().size(), static_cast<size_t>(1));
    CHECK_CODE(again.deleteProfile("Portrait"), ErrorCode::Forbidden);
    REQUIRE_OK(again.deleteProfile("My Photo"));
    CHECK_CODE(again.deleteProfile("My Photo"), ErrorCode::NotFound);
}

TEST(config_factory_reset_restores_defaults) {
    MemFileSystem fs;
    SettingsStore store(fs, Settings());
    Settings s;
    s.display.brightness = 30;
    REQUIRE_OK(store.update(s));
    ConversionSettings p;
    p.name = "Mine";
    REQUIRE_OK(store.saveProfile(p));
    REQUIRE_OK(store.factoryReset());
    CHECK_EQ(store.get().display.brightness, Settings().display.brightness);
    CHECK(store.userProfiles().empty());
    SettingsStore again(fs, Settings());
    REQUIRE_OK(again.load());
    REQUIRE_OK(again.loadProfiles());
    CHECK_EQ(again.get().display.brightness, Settings().display.brightness);
    CHECK(again.userProfiles().empty());
}

TEST(storage_unavailable_store_fails_every_operation_cleanly) {
    // A memory card that has been pulled out: nothing is found, every
    // operation reports an I/O error, and the content is there again when
    // the card is back.
    MemFileSystem fs;
    REQUIRE_OK(fs.makeDir("/art"));
    REQUIRE_OK(fs.writeFile("/art/a", "hello", 5));
    fs.setAvailable(false);
    std::string out;
    std::vector<FileInfo> files;
    CHECK(!fs.exists("/art/a"));
    CHECK_EQ(fs.fileSize("/art/a"), static_cast<int64_t>(-1));
    CHECK_CODE(fs.readFile("/art/a", out, 100), ErrorCode::IoError);
    CHECK_CODE(fs.writeFile("/art/b", "x", 1), ErrorCode::IoError);
    CHECK_CODE(fs.appendFile("/art/a", "x", 1), ErrorCode::IoError);
    CHECK_CODE(fs.remove("/art/a"), ErrorCode::IoError);
    CHECK_CODE(fs.rename("/art/a", "/art/c"), ErrorCode::IoError);
    CHECK_CODE(fs.makeDir("/jobs"), ErrorCode::IoError);
    CHECK_CODE(fs.list("/art", files), ErrorCode::IoError);
    CHECK(fs.openRead("/art/a") == nullptr);
    CHECK_CODE(atomicWrite(fs, "/art/a", "new", 3), ErrorCode::IoError);
    fs.setAvailable(true);
    REQUIRE_OK(fs.readFile("/art/a", out, 100));
    CHECK_EQ(out, std::string("hello"));
}

TEST(storage_last_thumbnail_is_served_without_asking_the_store) {
    // The touchscreen shows the selected artwork's thumbnail repeatedly; a
    // memory card that has been released for a conversion must not be woken
    // up for it.
    LibRig r;
    std::string a = r.add("One"), b = r.add("Two");
    GrayImage first, again, other;
    REQUIRE_OK(r.lib.loadThumb(a, first));
    r.fs.setAvailable(false);                         // the store is not reachable now
    REQUIRE_OK(r.lib.loadThumb(a, again));            // same artwork: from memory
    CHECK_EQ(again.width(), first.width());
    CHECK(!r.lib.loadThumb(b, other).ok());           // another one needs the store
    r.fs.setAvailable(true);
    REQUIRE_OK(r.lib.loadThumb(b, other));
    REQUIRE_OK(r.lib.remove(b));
    CHECK(!r.lib.loadThumb(b, other).ok());           // a deleted artwork is not served from the cache
}

// ---- SVG artworks (REQ-CHAT-20261205-016) ------------------------------------------

TEST(storage_svg_artwork_keeps_its_drawing_and_every_copy_has_its_own) {
    LibRig r;
    const std::string svg = lineDrawingSvg();
    ArtworkMeta m;
    REQUIRE_OK(r.lib.importImage(reinterpret_cast<const uint8_t*>(svg.data()), svg.size(), "Lines", 100, m));
    CHECK(m.isVector());
    CHECK_EQ(m.originalFormat, std::string("svg"));
    // Its picture is its lines, in its proportions (160 x 120).
    GrayImage img;
    REQUIRE_OK(r.lib.loadImage(m.id, img));
    CHECK_EQ(img.width() * 3, img.height() * 4);
    int dark = 0;
    for (int y = 0; y < img.height(); y++)
        for (int x = 0; x < img.width(); x++) dark += img.at(x, y) < 128;
    CHECK(dark > img.width());
    std::unique_ptr<IReadStream> in = r.lib.openOriginal(m.id);
    REQUIRE(in != nullptr);
    CHECK(readAll(*in) == svg);
    in.reset();
    // A restart reads it back as an SVG artwork.
    {
        Library again(r.fs, r.log, ResourceLimits::desktop());
        REQUIRE_OK(again.init());
        REQUIRE(again.find(m.id) != nullptr);
        CHECK(again.find(m.id)->isVector());
    }
    // A copy is drawn from its own SVG: removing the first leaves it whole.
    ArtworkMeta copy;
    REQUIRE_OK(r.lib.duplicate(m.id, "", 200, nullptr, copy));
    CHECK(copy.isVector());
    REQUIRE_OK(r.lib.remove(m.id));
    CHECK(!r.fs.exists("/art/" + m.id + ".orig"));
    in = r.lib.openOriginal(copy.id);
    REQUIRE(in != nullptr);
    CHECK(readAll(*in) == svg);
    in.reset();
    REQUIRE_OK(r.lib.remove(copy.id));
    CHECK(!r.fs.exists("/art/" + copy.id + ".orig"));
}

TEST(storage_svg_without_lines_or_broken_is_refused_and_leaves_nothing) {
    LibRig r;
    ArtworkMeta m;
    const std::string text = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><text x=\"1\" y=\"5\">hi</text></svg>";
    CHECK_CODE(r.lib.importImage(reinterpret_cast<const uint8_t*>(text.data()), text.size(), "Text", 100, m), ErrorCode::InvalidArgument);
    const std::string cut = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><path d=\"M0 0 L5 5\"";
    CHECK(!r.lib.importImage(reinterpret_cast<const uint8_t*>(cut.data()), cut.size(), "Cut", 100, m).ok());
    CHECK(r.lib.artworks().empty());
    std::vector<FileInfo> files;
    (void)r.fs.list("/art", files);
    CHECK(files.empty());
}

TEST(storage_svg_is_attached_only_to_a_picture_without_an_original) {
    LibRig r;
    ArtworkMeta plain;   // a gallery copy made before the gallery had its line drawing
    REQUIRE_OK(r.lib.addImage(photoImage(160, 120), "Gallery copy", 100, plain));
    CHECK(plain.originalFormat.empty());
    const std::string svg = lineDrawingSvg();
    StringReadStream s1(svg);
    REQUIRE_OK(r.lib.attachSvg(plain.id, s1));
    REQUIRE(r.lib.find(plain.id) != nullptr);
    CHECK(r.lib.find(plain.id)->isVector());
    StringReadStream s2("<svg/>");
    REQUIRE_OK(r.lib.attachSvg(plain.id, s2));      // it has one: nothing changes
    std::unique_ptr<IReadStream> in = r.lib.openOriginal(plain.id);
    REQUIRE(in != nullptr);
    CHECK(readAll(*in) == svg);
    in.reset();
    const std::string photo = r.add("Photo");        // an upload keeps its own original
    REQUIRE(r.lib.find(photo) != nullptr);
    CHECK_EQ(r.lib.find(photo)->originalFormat, std::string("png"));
    StringReadStream s3(svg);
    CHECK_CODE(r.lib.attachSvg(photo, s3), ErrorCode::InvalidState);
    StringReadStream s4(svg);
    CHECK_CODE(r.lib.attachSvg("nothing", s4), ErrorCode::NotFound);
    Library again(r.fs, r.log, ResourceLimits::desktop());
    REQUIRE_OK(again.init());
    CHECK(again.find(plain.id)->isVector());
    CHECK(!again.find(photo)->isVector());
}

// A picture seeded from the gallery's own PNG gives that original up for its
// line drawing; an SVG artwork never gives up its own (REQ-CHAT-20261205-020).
TEST(storage_drop_original_forgets_a_raster_original_but_never_an_svg) {
    LibRig r;
    const std::string photo = r.add("Seeded");
    REQUIRE(r.lib.openOriginal(photo) != nullptr);
    REQUIRE_OK(r.lib.dropOriginal(photo));
    CHECK(r.lib.find(photo)->originalFormat.empty());
    CHECK(r.lib.openOriginal(photo) == nullptr);
    CHECK(!r.fs.exists("/art/" + photo + ".orig"));
    REQUIRE_OK(r.lib.dropOriginal(photo));            // nothing left to drop
    const std::string svg = lineDrawingSvg();
    StringReadStream in(svg);
    REQUIRE_OK(r.lib.attachSvg(photo, in));           // and it can now take its line drawing
    CHECK(r.lib.find(photo)->isVector());
    CHECK_CODE(r.lib.dropOriginal(photo), ErrorCode::InvalidState);
    CHECK(r.lib.find(photo)->isVector());
    CHECK_CODE(r.lib.dropOriginal("nothing"), ErrorCode::NotFound);
    Library again(r.fs, r.log, ResourceLimits::desktop());
    REQUIRE_OK(again.init());
    CHECK(again.find(photo)->isVector());
}

TEST(storage_svg_needs_room_and_a_full_store_keeps_nothing) {
    LibRig r(256 * 1024);
    std::string big = lineDrawingSvg();
    big.insert(big.rfind("</svg>"), "<!--" + std::string(400 * 1024, 'x') + "-->");
    StringReadStream s(big);
    ArtworkMeta m;
    CHECK_CODE(r.lib.addVectorImage(photoImage(160, 120), s, "Big", 100, m), ErrorCode::StorageFull);
    CHECK(r.lib.artworks().empty());
    std::vector<FileInfo> files;
    (void)r.fs.list("/art", files);
    CHECK(files.empty());
}

TEST(storage_copy_to_file_streams_in_pieces_and_checks_the_length) {
    MemFileSystem fs(64 * 1024);
    std::string data(5000, '\0');
    for (size_t i = 0; i < data.size(); i++) data[i] = static_cast<char>(i * 7);
    MemoryReadStream in(reinterpret_cast<const uint8_t*>(data.data()), data.size());
    REQUIRE_OK(copyToFile(fs, in, "/f", 0, 100));
    std::string back;
    REQUIRE_OK(fs.readFile("/f", back, 1 << 20));
    CHECK(back == data);
    CHECK(!fs.exists("/f.tmp"));
    // A stream that ends before its stated size: nothing is kept.
    struct ShortStream : IReadStream {
        size_t given = 0;
        size_t read(uint8_t* buf, size_t n) override {
            n = std::min(n, static_cast<size_t>(3000 - given));
            std::fill(buf, buf + n, 'a');
            given += n;
            return n;
        }
        uint64_t size() const override { return 5000; }
        bool seek(uint64_t) override { return false; }
    } cut;
    CHECK_CODE(copyToFile(fs, cut, "/g", 0, 100), ErrorCode::IoError);
    CHECK(!fs.exists("/g"));
    CHECK(!fs.exists("/g.tmp"));
    // More than the store holds: refused before anything is written.
    std::string huge(100 * 1024, 'x');
    MemoryReadStream h(reinterpret_cast<const uint8_t*>(huge.data()), huge.size());
    CHECK_CODE(copyToFile(fs, h, "/h"), ErrorCode::StorageFull);
    CHECK(!fs.exists("/h"));
    CHECK(!fs.exists("/h.tmp"));
}

// ---- a stored picture outside a conversion (REQ-CHAT-20261206-014, ADR-000229) --------------------

namespace {
// A file system that counts the files open at once and tells what was open
// when the caller's room was asked for.
struct CountingFs : IFileSystem {
    MemFileSystem inner;
    int open = 0, mostOpen = 0;
    struct Stream : IReadStream {
        std::unique_ptr<IReadStream> in;
        CountingFs* fs;
        Stream(std::unique_ptr<IReadStream> s, CountingFs* f) : in(std::move(s)), fs(f) { fs->mostOpen = std::max(fs->mostOpen, ++fs->open); }
        ~Stream() override { fs->open--; }
        size_t read(uint8_t* b, size_t n) override { return in->read(b, n); }
        uint64_t size() const override { return in->size(); }
        bool seek(uint64_t p) override { return in->seek(p); }
    };
    bool exists(const std::string& p) override { return inner.exists(p); }
    int64_t fileSize(const std::string& p) override { return inner.fileSize(p); }
    Status readFile(const std::string& p, std::string& o, size_t m) override { return inner.readFile(p, o, m); }
    Status writeFile(const std::string& p, const void* d, size_t n) override { return inner.writeFile(p, d, n); }
    Status appendFile(const std::string& p, const void* d, size_t n) override { return inner.appendFile(p, d, n); }
    Status remove(const std::string& p) override { return inner.remove(p); }
    Status rename(const std::string& a, const std::string& b) override { return inner.rename(a, b); }
    Status makeDir(const std::string& p) override { return inner.makeDir(p); }
    Status list(const std::string& d, std::vector<FileInfo>& o) override { return inner.list(d, o); }
    std::unique_ptr<IReadStream> openRead(const std::string& p) override {
        std::unique_ptr<IReadStream> in = inner.openRead(p);
        return in ? std::unique_ptr<IReadStream>(new Stream(std::move(in), this)) : nullptr;
    }
    uint64_t totalBytes() override { return inner.totalBytes(); }
    uint64_t usedBytes() override { return inner.usedBytes(); }
    const char* kind() const override { return "counting"; }
};
struct RoomAsked {
    CountingFs* fs;
    size_t bytes;
    int calls = 0, openThen = 0;
    static size_t of(void* ctx) {
        RoomAsked* r = static_cast<RoomAsked*>(ctx);
        r->calls++;
        r->openThen = r->fs->open;
        return r->bytes;
    }
};
}  // namespace

// The room is asked for once, with the file open (on the device the open
// mounts the memory card, whose buffers take the largest block: asked
// before, the answer was 18.7 KB too large). A picture that fits is the
// file's; one that does not is the same picture with fewer pixels, the
// checksum still verified; and with room for less than 48 x 48 the read
// says so before anything is allocated.
TEST(storage_a_gray_file_is_read_to_fit_the_room_given_once_it_is_open) {
    CountingFs fs;
    const GrayImage pic = photoImage(160, 160);
    REQUIRE_OK(writeGrayFile(fs, "/p.gray", pic));
    GrayImage whole, out;
    REQUIRE_OK(readGrayFile(fs, "/p.gray", whole));

    RoomAsked all{&fs, static_cast<size_t>(-1)};
    bool reduced = true;
    REQUIRE_OK(readGrayFileFitting(fs, "/p.gray", RoomAsked::of, &all, out, &reduced));
    CHECK_EQ(all.calls, 1);
    CHECK_EQ(all.openThen, 1);
    CHECK(!reduced);
    CHECK_EQ(out.width(), 160);
    CHECK(memcmp(out.data(), whole.data(), whole.size()) == 0);

    RoomAsked exact{&fs, 160u * 160u};
    REQUIRE_OK(readGrayFileFitting(fs, "/p.gray", RoomAsked::of, &exact, out, &reduced));
    CHECK(!reduced);
    CHECK_EQ(out.size(), whole.size());

    // 11,108 bytes: what the board's heap of 2026-12-06 23:00 had for a picture beside the card's mount.
    RoomAsked tight{&fs, 11108};
    REQUIRE_OK(readGrayFileFitting(fs, "/p.gray", RoomAsked::of, &tight, out, &reduced));
    CHECK(reduced);
    CHECK(out.size() <= 11108);
    CHECK_EQ(out.width(), out.height());        // the same shape
    CHECK(out.width() >= 100);                  // and the largest that fits (105 x 105)
    GrayImage within;
    REQUIRE_OK(readGrayFileWithin(fs, "/p.gray", 11108, within));
    REQUIRE(within.width() == out.width() && within.height() == out.height());
    CHECK(memcmp(out.data(), within.data(), out.size()) == 0);
    long sumWhole = 0, sumOut = 0;
    for (size_t i = 0; i < whole.size(); i++) sumWhole += whole.data()[i];
    for (size_t i = 0; i < out.size(); i++) sumOut += out.data()[i];
    CHECK(std::abs(static_cast<double>(sumWhole) / whole.size() - static_cast<double>(sumOut) / out.size()) < 2.0);   // the same picture

    // Less than 48 x 48: refused with the message, and nothing was asked of the heap for it.
    // (What opening the file takes in this test's file system is measured first.)
    RoomAsked none{&fs, kLeastPictureBytes - 1};
    out.clear();
    size_t before = heapLive();
    heapResetPeak();
    { std::unique_ptr<IReadStream> in = fs.openRead("/p.gray"); }
    const size_t opening = heapPeak() - before;
    before = heapLive();
    heapResetPeak();
    Status st = readGrayFileFitting(fs, "/p.gray", RoomAsked::of, &none, out, &reduced);
    CHECK_CODE(st, ErrorCode::OutOfMemory);
    CHECK_EQ(st.message, std::string("Not enough memory to load the image"));
    if (heapCountsMalloc()) CHECK(heapPeak() - before < opening + 1024);
    CHECK_EQ(fs.open, 0);

    // A damaged file is found also when it is read smaller.
    std::string* raw = fs.inner.raw("/p.gray");
    REQUIRE(raw != nullptr);
    (*raw)[raw->size() / 2] ^= 0x55;
    CHECK_CODE(readGrayFileFitting(fs, "/p.gray", RoomAsked::of, &tight, out, &reduced), ErrorCode::Corrupt);
    CHECK_CODE(readGrayFileFitting(fs, "/missing.gray", RoomAsked::of, &tight, out, &reduced), ErrorCode::NotFound);
}

// The gallery's copy, file to file: the artwork's files are byte for byte
// what the copy from a picture in memory wrote, and at most two files are
// open at once (the device's card has three).
TEST(storage_a_stored_picture_is_added_file_to_file_byte_for_byte) {
    const GrayImage pic = photoImage(160, 160);
    const std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><path d=\"M1 1 L9 9\"/></svg>";
    CountingFs from;
    REQUIRE_OK(writeGrayFile(from, "/gallery/a.gray", pic));
    REQUIRE_OK(from.writeFile("/gallery/a.svg", svg.data(), svg.size()));

    LibRig memory, files;
    ArtworkMeta a, b;
    {
        std::unique_ptr<IReadStream> in = from.openRead("/gallery/a.svg");
        REQUIRE(in != nullptr);
        REQUIRE_OK(memory.lib.addVectorImage(pic, *in, "Cat", 100, a));
    }
    // (That no block of the picture's size is asked for is shown on the
    // model of the device heap, tests/unit/test_memory.cpp: this test's file
    // system keeps its files in memory.)
    from.mostOpen = 0;
    REQUIRE_OK(files.lib.addStoredPicture(from, "/gallery/a.gray", "/gallery/a.svg", "Cat", 100, b));
    CHECK(from.mostOpen <= 2);
    CHECK_EQ(from.open, 0);
    CHECK_EQ(b.width, 160);
    CHECK_EQ(b.height, 160);
    CHECK(b.isVector());
    CHECK_EQ(a.id, b.id);
    std::vector<FileInfo> la, lb;
    REQUIRE_OK(memory.fs.list("/art", la));
    REQUIRE_OK(files.fs.list("/art", lb));
    REQUIRE(la.size() == lb.size() && la.size() >= 3);
    for (const FileInfo& f : la) {
        std::string x, y;
        REQUIRE_OK(memory.fs.readFile("/art/" + f.name, x, 1 << 20));
        REQUIRE_OK(files.fs.readFile("/art/" + f.name, y, 1 << 20));
        if (f.name.find(".meta") == std::string::npos && f.name.find(".json") == std::string::npos) CHECK(x == y);
    }
    GrayImage back;
    REQUIRE_OK(files.lib.loadImage(b.id, back));
    CHECK(memcmp(back.data(), pic.data(), pic.size()) == 0);

    // Without lines of its own, a file that is not there, a damaged one, one too large for the device.
    ArtworkMeta c;
    REQUIRE_OK(files.lib.addStoredPicture(from, "/gallery/a.gray", "", "Plain", 101, c));
    CHECK(!c.isVector());
    CHECK_CODE(files.lib.addStoredPicture(from, "/gallery/none.gray", "", "x", 102, c), ErrorCode::NotFound);
    CHECK_CODE(files.lib.addStoredPicture(from, "/gallery/a.gray", "/gallery/none.svg", "x", 102, c), ErrorCode::IoError);
    std::string* raw = from.inner.raw("/gallery/a.gray");
    REQUIRE(raw != nullptr);
    (*raw)[raw->size() / 2] ^= 0x55;
    CHECK_CODE(files.lib.addStoredPicture(from, "/gallery/a.gray", "", "x", 103, c), ErrorCode::Corrupt);
    Logger log{8};
    MemFileSystem smallFs;
    ResourceLimits small = ResourceLimits::desktop();
    small.maxNormalizedDim = 120;
    Library limited(smallFs, log, small);
    REQUIRE_OK(limited.init());
    REQUIRE_OK(writeGrayFile(from, "/gallery/b.gray", pic));
    CHECK_CODE(limited.addStoredPicture(from, "/gallery/b.gray", "", "x", 104, c), ErrorCode::TooLarge);
    CHECK_EQ(from.open, 0);
}

// The thumbnail read last is kept in one block made at the start and
// written in place: reading every artwork's thumbnail in turn, as the page's
// artwork list does, makes no new block (on the board the block made by the
// last one stayed in the middle of the heap).
TEST(storage_the_kept_thumbnail_is_one_block_made_at_the_start) {
    LibRig r;
    const std::string a = r.add("A"), b = r.add("B");
    REQUIRE(!a.empty() && !b.empty());
    GrayImage t, c;
    CHECK(!r.lib.cachedThumb(a, c));
    REQUIRE_OK(r.lib.loadThumb(a, t));
    REQUIRE(r.lib.cachedThumb(a, c));
    REQUIRE(c.width() == t.width() && c.height() == t.height());
    CHECK(memcmp(c.data(), t.data(), t.size()) == 0);
    CHECK(!r.lib.cachedThumb(b, c));
    const size_t live = heapLive();
    for (int i = 0; i < 8; i++) {
        GrayImage x;
        REQUIRE_OK(r.lib.loadThumb(i % 2 ? a : b, x));
    }
    CHECK_EQ(heapLive(), live);
    REQUIRE(r.lib.cachedThumb(a, c));
    CHECK(!r.lib.cachedThumb(b, c));
    CHECK(!r.lib.cachedThumb("", c));
    REQUIRE_OK(r.lib.remove(a));
    CHECK(!r.lib.cachedThumb(a, c));
}
