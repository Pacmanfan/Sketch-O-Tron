// The built-in gallery: reading the index, paging, pictures and thumbnails,
// and what a damaged or foreign bundle does (SOT-GAL-002, ADR-000212).
#include <algorithm>

#include "fixtures.h"
#include "storage/gallery.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
const ResourceLimits kDevice = ResourceLimits::embedded();

void writeIndex(MemFileSystem& fs, const std::string& text) {
    (void)fs.makeDir("/gallery");
    REQUIRE_OK(fs.writeFile("/gallery/index.tsv", text.data(), text.size()));
}
std::string picture(const std::string& id, const std::string& cats, const std::string& extra = "") {
    return "P\t" + id + "\t" + cats + "\tName " + id + "\tmedium\t4.5\tphoto\traster\t160x120\t\tdesc\tsrc\tlic" + extra + "\n";
}
bool mentions(const Gallery& g, const std::string& text) {
    for (const auto& p : g.problems())
        if (p.find(text) != std::string::npos) return true;
    return false;
}
}  // namespace

TEST(gallery_index_gives_categories_pages_pictures_and_starters) {
    MemFileSystem fs;
    const std::vector<std::string> ids = writeTestGallery(fs);
    Gallery g(fs);
    REQUIRE_OK(g.open());
    CHECK(g.available());
    CHECK(g.problems().empty());
    CHECK_EQ(g.size(), static_cast<size_t>(8));
    REQUIRE(g.categories().size() == 2);
    CHECK_EQ(g.categories()[0].key, std::string("animals"));
    CHECK_EQ(g.categories()[1].label, std::string("Calibration & Test"));
    CHECK_EQ(g.count(0), static_cast<size_t>(8));                // c0 is in both
    CHECK_EQ(g.count(1), static_cast<size_t>(1));
    CHECK_EQ(g.count(-1), static_cast<size_t>(8));
    // Pages of six, in index order.
    std::vector<GalleryPicture> page;
    REQUIRE_OK(g.page(0, 0, 6, page));
    REQUIRE(page.size() == 6);
    CHECK_EQ(page[0].id, std::string("a0"));
    CHECK_EQ(page[5].id, std::string("a5"));
    REQUIRE_OK(g.page(0, 6, 6, page));
    REQUIRE(page.size() == 2);
    CHECK_EQ(page[1].id, std::string("c0"));
    REQUIRE_OK(g.page(1, 0, 6, page));
    REQUIRE(page.size() == 1);
    CHECK_EQ(page[0].name, std::string("Chart"));
    CHECK(page[0].difficulty == Difficulty::Medium);
    // Every field of one record.
    GalleryPicture a0;
    REQUIRE_OK(g.find("a0", a0));
    CHECK_EQ(a0.name, std::string("Picture 0"));
    CHECK(a0.difficulty == Difficulty::Easy);
    CHECK_NEAR(a0.minutes, 2.5, 1e-6);
    REQUIRE(a0.looks.size() == 2);
    CHECK_EQ(a0.looks[0], std::string("crosshatch"));
    CHECK_EQ(a0.kind, std::string("raster"));
    CHECK(a0.width == 160 && a0.height == 120);
    CHECK(a0.starter);
    CHECK_EQ(a0.licence, std::string("test licence"));
    CHECK(g.find("nope", a0).code == ErrorCode::NotFound);
    const std::vector<std::string> starters = g.starters();
    CHECK(starters == (std::vector<std::string>{"a0", "a3"}));
    // The picture and its thumbnail decode within the device's limits.
    GrayImage img, thumb;
    REQUIRE_OK(g.loadPicture("a1", kDevice, img));
    CHECK(img.width() == 160 && img.height() == 120);
    REQUIRE_OK(g.loadThumb("a1", thumb));
    CHECK(thumb.width() <= 64 && thumb.height() <= 48);
    // Larger than the device takes, or not a stored image: refused before anything is allocated or with the reason.
    REQUIRE_OK(writeGrayFile(fs, "/gallery/a2.gray", photoImage(200, 120)));
    CHECK(g.loadPicture("a2", kDevice, img).code == ErrorCode::TooLarge);
    REQUIRE_OK(writeGrayFile(fs, "/gallery/a2.t.gray", photoImage(80, 48)));
    CHECK(g.loadThumb("a2", thumb).code == ErrorCode::TooLarge);
    const std::string png = encodePng(photoImage(160, 120));
    REQUIRE_OK(fs.writeFile("/gallery/a3.gray", png.data(), png.size()));
    CHECK(g.loadPicture("a3", kDevice, img).code == ErrorCode::Corrupt);
    (void)ids;
}

TEST(gallery_damaged_records_are_skipped_and_named) {
    MemFileSystem fs;
    std::string text = "#sot-gallery\t2\t9\r\nC\tanimals\tAnimals\nC\tempty\tNo pictures\nC\tbad key!\tX\n";
    text += picture("good", "animals");
    text += picture("../evil", "animals");                                       // an id that would leave the folder
    text += "P\tshort\tanimals\tName\n";                                         // too few fields
    text += "P\thard\tanimals\tHard\tvery-hard\t1\tphoto\traster\t160x120\t\td\ts\tl\n";
    text += "P\tsize\tanimals\tSize\teasy\t1\tphoto\traster\t160by120\t\td\ts\tl\n";
    text += picture("lost", "nowhere");                                          // no known category
    text += picture("mixed", "animals,nowhere");                                 // kept, the unknown category named
    text += picture("good", "animals");                                          // the same id again
    text += "X\tsomething a later version adds\n";                              // ignored without a word
    text += picture("long", "animals", std::string(1100, 'x'));                  // longer than a record may be
    text += picture("last", "animals");                                          // no newline at the end
    text.pop_back();
    writeIndex(fs, text);
    Gallery g(fs);
    REQUIRE_OK(g.open());
    CHECK(g.available());
    CHECK_EQ(g.size(), static_cast<size_t>(3));                  // good, mixed, last
    REQUIRE(g.categories().size() == 1);                         // "empty" has no picture, "bad key!" is refused
    CHECK(mentions(g, "line 4: a category needs a key"));
    CHECK(mentions(g, "../evil"));
    CHECK(mentions(g, "13 fields"));
    CHECK(mentions(g, "very-hard"));
    CHECK(mentions(g, "160by120"));
    CHECK(mentions(g, "lost is in no known category"));
    CHECK(mentions(g, "mixed: unknown category nowhere"));
    CHECK(mentions(g, "the id good is used twice"));
    CHECK(mentions(g, "longer than 1024"));
    CHECK(mentions(g, "names 9 pictures, 3 could be read"));
    CHECK(!mentions(g, "later version"));
    GalleryPicture last;
    REQUIRE_OK(g.find("last", last));
    CHECK_EQ(last.licence, std::string("lic"));
    // A missing picture file is reported when it is used, not at start.
    GrayImage img;
    Status st = g.loadPicture("good", kDevice, img);
    CHECK(st.code == ErrorCode::NotFound);
    CHECK(st.message.find("missing") != std::string::npos);
    CHECK(g.loadPicture("../evil", kDevice, img).code == ErrorCode::InvalidArgument);
    CHECK(g.loadThumb("../evil", img).code == ErrorCode::InvalidArgument);
}

TEST(gallery_missing_foreign_or_newer_index) {
    {
        MemFileSystem fs;   // no gallery: not an error, nothing to show
        Gallery g(fs);
        REQUIRE_OK(g.open());
        CHECK(!g.available());
        CHECK(g.problems().empty());
        std::vector<GalleryPicture> page;
        CHECK(g.page(-1, 0, 6, page).code == ErrorCode::NotFound);
        CHECK(g.starters().empty());
    }
    {
        MemFileSystem fs;
        writeIndex(fs, "id\tname\nP\ta\tb\n");
        Gallery g(fs);
        Status st = g.open();
        CHECK(st.code == ErrorCode::Corrupt);
        CHECK(!g.available());
        CHECK(g.size() == 0);
    }
    {
        MemFileSystem fs;
        writeIndex(fs, "#sot-gallery\t3\t1\nC\ta\tA\n" + picture("x", "a"));
        Gallery g(fs);
        Status st = g.open();
        CHECK(st.code == ErrorCode::Unsupported);
        CHECK(st.message.find("version 3") != std::string::npos);
        CHECK(!g.available());
    }
    {
        MemFileSystem fs;   // format 1 (PNG pictures): to be built and copied again
        writeIndex(fs, "#sot-gallery\t1\t1\nC\ta\tA\n" + picture("x", "a"));
        Gallery g(fs);
        Status st = g.open();
        CHECK(st.code == ErrorCode::Unsupported);
        CHECK(st.message.find("older format") != std::string::npos);
        CHECK(!g.available());
    }
    {
        MemFileSystem fs;
        writeIndex(fs, "");
        Gallery g(fs);
        CHECK(g.open().code == ErrorCode::Corrupt);
        CHECK(!g.available());
    }
}

TEST(gallery_holds_little_and_reads_records_when_asked) {
    MemFileSystem fs;
    std::string text = "#sot-gallery\t2\t300\nC\tall\tAll\n";
    for (int i = 0; i < 300; i++) text += picture("p" + std::to_string(i), "all");
    writeIndex(fs, text);
    Gallery g(fs);
    REQUIRE_OK(g.open());
    CHECK_EQ(g.size(), kMaxGalleryPictures);                      // a bounded index
    CHECK(mentions(g, "more than 256 pictures"));
    std::vector<GalleryPicture> page;
    REQUIRE_OK(g.page(0, 250, 6, page));
    REQUIRE(page.size() == 6);
    CHECK_EQ(page[0].id, std::string("p250"));
    // The index changed on the card after start: reported, not misread.
    std::string* raw = fs.raw("/gallery/index.tsv");
    REQUIRE(raw != nullptr);
    std::replace(raw->begin(), raw->end(), '\t', ' ');
    CHECK(g.page(0, 0, 6, page).code == ErrorCode::Corrupt);
    // Removed card.
    fs.setAvailable(false);
    CHECK(!g.page(0, 0, 6, page).ok());
}

TEST(gallery_line_drawings_are_flagged_and_read_as_streams) {
    MemFileSystem fs;
    std::string text = "#sot-gallery\t2\t2\nC\tanimals\tAnimals\n";
    text += "P\tcat\tanimals\tCat\teasy\t14.5\tlines,photo\traster\t160x120\tstarter,svg,later\td\ts\tl\n";   // a flag a later version adds is ignored
    text += picture("dog", "animals");
    writeIndex(fs, text);
    const std::string svg = lineDrawingSvg();
    REQUIRE_OK(fs.writeFile("/gallery/cat.svg", svg.data(), svg.size()));
    Gallery g(fs);
    REQUIRE_OK(g.open());
    CHECK(g.problems().empty());
    GalleryPicture cat, dog;
    REQUIRE_OK(g.find("cat", cat));
    CHECK(cat.svg);
    CHECK(cat.starter);
    REQUIRE(!cat.looks.empty());
    CHECK_EQ(cat.looks.front(), std::string("lines"));
    REQUIRE_OK(g.find("dog", dog));
    CHECK(!dog.svg);
    std::unique_ptr<IReadStream> in = g.openSvg("cat");
    REQUIRE(in != nullptr);
    CHECK(readAll(*in) == svg);
    CHECK(g.openSvg("dog") == nullptr);        // it has none
    CHECK(g.openSvg("../cat") == nullptr);     // never outside the gallery
}
