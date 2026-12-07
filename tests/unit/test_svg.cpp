// Reading line drawings from SVG (REQ-CHAT-20261205-016): the subset the
// stylus draws, streamed without a tree.
#include <cmath>
#include <string>
#include <vector>

#include "drawing/svg.h"
#include "storage/filesystem.h"
#include "test.h"

using namespace sot;

namespace {

struct Read {
    Status status;
    SvgFrame frame;
    SvgReadStats stats;
    std::vector<Stroke> strokes;
};

Read readText(const std::string& text, double tol = 0.01, size_t maxShape = 20000) {
    Read r;
    SvgReadOptions opt;
    opt.onFrame = [tol](const SvgFrame&) { return tol; };
    opt.onStroke = [&r](const Stroke& s) {
        r.strokes.push_back(s);
        return true;
    };
    opt.maxShapePoints = maxShape;
    r.status = readSvgText(text, opt, &r.frame, &r.stats);
    return r;
}

std::string svg(const std::string& body, const std::string& root = "viewBox=\"0 0 100 50\"") {
    return "<?xml version=\"1.0\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" " + root + ">" + body + "</svg>";
}

bool near(const Pt& p, double x, double y, double tol = 1e-3) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol; }

// A stream that hands out one byte per read: every state of the reader is
// crossed at a chunk boundary.
class TrickleStream : public IReadStream {
public:
    explicit TrickleStream(std::string s) : s_(std::move(s)) {}
    size_t read(uint8_t* buf, size_t n) override {
        if (pos_ >= s_.size() || n == 0) return 0;
        buf[0] = static_cast<uint8_t>(s_[pos_++]);
        return 1;
    }
    uint64_t size() const override { return s_.size(); }
    bool seek(uint64_t p) override {
        pos_ = static_cast<size_t>(p);
        return true;
    }

private:
    std::string s_;
    size_t pos_ = 0;
};

}  // namespace

TEST(svg_path_commands_absolute_and_relative) {
    Read r = readText(svg("<path d='M10 10 L20 10 H30 V20 l-5,5 h-5 v5 z m40 0 l10 0'/>"));
    REQUIRE_OK(r.status);
    CHECK(r.frame.w == 100 && r.frame.h == 50);
    REQUIRE(r.strokes.size() == 2);
    const Stroke& a = r.strokes[0];
    REQUIRE(a.size() == 8);
    CHECK(near(a[0], 10, 10) && near(a[1], 20, 10) && near(a[2], 30, 10) && near(a[3], 30, 20));
    CHECK(near(a[4], 25, 25) && near(a[5], 20, 25) && near(a[6], 20, 30) && near(a[7], 10, 10));   // z closes it
    Read closed = readText(svg("<path d='M0 0 L10 0 L10 10 Z'/>"));
    REQUIRE(closed.strokes.size() == 1);
    CHECK(closed.strokes[0].size() == 4 && near(closed.strokes[0][3], 0, 0));
    // After z, m is relative to the closed subpath's start.
    const Stroke& b = r.strokes[1];
    CHECK(near(b[0], 50, 10) && near(b[1], 60, 10));
}

TEST(svg_compact_numbers_and_implicit_commands) {
    // Numbers that touch: signs, second dots, exponents; pairs after M are lines.
    Read r = readText(svg("<path d='M1-2-3.5.5L1e1,2E-1 .5.5'/>"));
    REQUIRE_OK(r.status);
    REQUIRE(r.strokes.size() == 1);
    const Stroke& s = r.strokes[0];
    REQUIRE(s.size() == 4);
    CHECK(near(s[0], 1, -2) && near(s[1], -3.5, 0.5) && near(s[2], 10, 0.2) && near(s[3], 0.5, 0.5));
}

TEST(svg_curves_and_arcs_are_flattened_within_the_tolerance) {
    // A quarter circle as a cubic, a quadratic, and as an arc: every point
    // on the circle within the tolerance, endpoints exact.
    const double k = 0.5522847498 * 40;
    const double tol = 0.05;
    for (const std::string& d : {"M50 10 C" + std::to_string(50 + k) + " 10 90 " + std::to_string(50 - k) + " 90 50",
                                std::string("M50 10 A40 40 0 0 1 90 50"), std::string("M50 10 a40 40 0 0 1 40 40")}) {
        Read r = readText(svg("<path d='" + d + "'/>", "viewBox='0 0 100 100'"), tol);
        REQUIRE_OK(r.status);
        REQUIRE(r.strokes.size() == 1);
        const Stroke& s = r.strokes[0];
        CHECK(s.size() > 4);
        CHECK(near(s.front(), 50, 10) && near(s.back(), 90, 50));
        for (const Pt& p : s) CHECK(std::fabs(std::hypot(p.x - 50, p.y - 50) - 40) <= tol + 0.03);
    }
    // S reflects the previous control point; T the previous quadratic one: a
    // smooth S-curve passes through its middle point.
    Read s = readText(svg("<path d='M0 50 C0 0 50 0 50 50 S100 100 100 50 M0 0 Q25 50 50 0 T100 0'/>", "viewBox='0 0 100 100'"));
    REQUIRE_OK(s.status);
    REQUIRE(s.strokes.size() == 2);
    bool through = false;
    for (const Pt& p : s.strokes[0]) through = through || near(p, 50, 50, 1e-3);
    CHECK(through);
    // T mirrors Q's control point: the second hump goes below (y < 0).
    float minY = 1e9f;
    for (const Pt& p : s.strokes[1]) minY = std::min(minY, p.y);
    CHECK(minY < -20);
    // Arc flags may touch the numbers after them.
    Read flags = readText(svg("<path d='M10 50a40 40 0 0080 0'/>", "viewBox='0 0 100 100'"));
    REQUIRE_OK(flags.status);
    REQUIRE(flags.strokes.size() == 1);
    CHECK(near(flags.strokes[0].back(), 90, 50));
}

TEST(svg_shapes_and_transforms) {
    Read r = readText(svg("<line x1='1' y1='2' x2='3' y2='4'/>"
                          "<polyline points='0,0 10,0 10,10'/><polygon points='20 20 30 20 30 30'/>"
                          "<rect x='40' y='0' width='10' height='5'/>"
                          "<circle cx='50' cy='25' r='10'/><ellipse cx='80' cy='25' rx='10' ry='5'/>"
                          "<rect x='0' y='30' width='20' height='10' rx='3'/>"));
    REQUIRE_OK(r.status);
    REQUIRE(r.strokes.size() == 7);
    CHECK(r.strokes[0].size() == 2 && near(r.strokes[0][1], 3, 4));
    CHECK(r.strokes[1].size() == 3);                                       // polyline stays open
    CHECK(r.strokes[2].size() == 4 && near(r.strokes[2][3], 20, 20));      // polygon is closed
    CHECK(r.strokes[3].size() == 5 && near(r.strokes[3][2], 50, 5));
    for (const Pt& p : r.strokes[4]) CHECK(std::fabs(std::hypot(p.x - 50, p.y - 25) - 10) < 0.02);
    for (const Pt& p : r.strokes[5]) CHECK(std::fabs(std::pow((p.x - 80) / 10, 2) + std::pow((p.y - 25) / 5, 2) - 1) < 0.01);
    float minX = 1e9f;
    for (const Pt& p : r.strokes[6]) minX = std::min(minX, p.x);
    CHECK(near(r.strokes[6].front(), 3, 30) && minX >= -1e-3f);           // rounded corners

    // Group and element transforms compose, in SVG order.
    Read t = readText(svg("<g transform='translate(10 20)'><g transform='scale(2)'>"
                          "<line x1='1' y1='1' x2='2' y2='1' transform='rotate(90 1 1)'/></g></g>"
                          "<line x1='0' y1='0' x2='1' y2='0' transform='matrix(1 0 0 1 5 6) skewX(45)'/>"
                          "<line x1='0' y1='1' x2='1' y2='1' transform='skewX(45)'/>"));
    REQUIRE_OK(t.status);
    REQUIRE(t.strokes.size() == 3);
    CHECK(near(t.strokes[0][0], 12, 22) && near(t.strokes[0][1], 12, 24));
    CHECK(near(t.strokes[1][0], 5, 6) && near(t.strokes[1][1], 6, 6));
    CHECK(near(t.strokes[2][0], 1, 1) && near(t.strokes[2][1], 2, 1));
}

TEST(svg_what_is_not_drawn_is_skipped) {
    const std::string body =
        "<!-- a comment with <path d='M0 0 L1 1'/> inside -->"
        "<defs><path id='p' d='M0 0 L5 5'/></defs>"
        "<style><![CDATA[ path { stroke: black } <path> ]]></style>"
        "<text x='1' y='1'>Hello<tspan>!</tspan></text>"
        "<use href='#p'/><image href='x.png' width='1' height='1'/>"
        "<g style='display: none'><path d='M0 0 L9 9'/></g>"
        "<path d='M0 0 L8 8' visibility='hidden'/>"
        "<path d='M0 0 L7 7' display='none'/>"
        "<sodipodi:namedview><inkscape:grid/></sodipodi:namedview>"
        "<g><title>A title</title><path d='M1 1 L2 2'/></g>"
        "<path fill='none'/>";
    Read r = readText("\xEF\xBB\xBF<?xml version='1.0'?><!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" [<!ENTITY a 'b'>]>" + svg(body));
    REQUIRE_OK(r.status);
    REQUIRE(r.strokes.size() == 1);
    CHECK(near(r.strokes[0][1], 2, 2));
    CHECK(r.stats.skipped >= 8);
}

TEST(svg_frame_from_viewbox_or_size) {
    Read a = readText(svg("<line x1='0' y1='0' x2='1' y2='1'/>", "viewBox='-10 5 200 100' width='20cm' height='10cm'"));
    REQUIRE_OK(a.status);
    CHECK(a.frame.x == -10 && a.frame.y == 5 && a.frame.w == 200 && a.frame.h == 100);
    Read b = readText(svg("<line x1='0' y1='0' x2='1' y2='1'/>", "width='300px' height='150'"));
    REQUIRE_OK(b.status);
    CHECK(b.frame.x == 0 && b.frame.w == 300 && b.frame.h == 150);
    Read c = readText(svg("<line x1='0' y1='0' x2='1' y2='1'/>", ""));
    CHECK(c.status.code == ErrorCode::InvalidArgument);
}

TEST(svg_streamed_one_byte_at_a_time_reads_the_same) {
    const std::string text = svg("<!-- c --><g transform='rotate(30)'><path d='M10 10 C20 0 30 20 40 10 A5 8 20 1 1 50 30 Z'/>"
                                 "<polygon points='1,1 2,1 2,2'/></g><![CDATA[x]]><circle cx='5' cy='5' r='3'/>");
    Read whole = readText(text);
    REQUIRE_OK(whole.status);
    std::vector<Stroke> trickled;
    SvgReadOptions opt;
    opt.onFrame = [](const SvgFrame&) { return 0.01; };
    opt.onStroke = [&trickled](const Stroke& s) {
        trickled.push_back(s);
        return true;
    };
    TrickleStream in(text);
    REQUIRE_OK(readSvg(in, opt));
    REQUIRE(trickled.size() == whole.strokes.size());
    for (size_t i = 0; i < trickled.size(); i++) {
        REQUIRE(trickled[i].size() == whole.strokes[i].size());
        for (size_t j = 0; j < trickled[i].size(); j++) CHECK(near(trickled[i][j], whole.strokes[i][j].x, whole.strokes[i][j].y, 0));
    }
}

TEST(svg_bad_documents_are_refused_with_the_reason) {
    CHECK(readText("<html><body/></html>").status.code == ErrorCode::Corrupt);
    CHECK(readText("").status.code == ErrorCode::Corrupt);
    CHECK(readText(svg("<path d='M0 0 L1'/>")).status.code == ErrorCode::Corrupt);             // half a command
    CHECK(readText(svg("<path d='10 10'/>")).status.code == ErrorCode::Corrupt);               // no command
    CHECK(readText(svg("<path d='M0 0 X1 1'/>")).status.code == ErrorCode::Corrupt);           // unknown command
    CHECK(readText(svg("<line x1='0' y1='0' x2='1' y2='1' transform='wobble(3)'/>")).status.code == ErrorCode::Corrupt);
    CHECK(readText(svg("<g>")).status.code == ErrorCode::Corrupt);                              // never closed
    CHECK(readText("<svg viewBox='0 0 1 1'><path d='M0 0 L1 1'/>").status.code == ErrorCode::Corrupt);
    std::string deep;
    for (int i = 0; i < 40; i++) deep += "<g>";
    for (int i = 0; i < 40; i++) deep += "</g>";
    CHECK(readText(svg(deep)).status.code == ErrorCode::Corrupt);                               // nested too deep
    // A shape larger than the reader may hold is refused, not truncated.
    std::string d = "M0 0";
    for (int i = 1; i <= 200; i++) d += " L" + std::to_string(i) + " 0";
    Read big = readText(svg("<path d='" + d + "'/>"), 0.01, 100);
    CHECK(big.status.code == ErrorCode::TooLarge);
    Read fits = readText(svg("<path d='" + d + "'/>"), 0.01, 201);
    CHECK(fits.status.ok());
    // The callback may stop the reading.
    SvgReadOptions stop;
    stop.onStroke = [](const Stroke&) { return false; };
    CHECK(readSvgText(svg("<line x1='0' y1='0' x2='1' y2='1'/>"), stop).code == ErrorCode::Cancelled);
}

TEST(svg_is_recognized_from_its_first_bytes) {
    auto is = [](const std::string& s) { return looksLikeSvg(reinterpret_cast<const uint8_t*>(s.data()), s.size()); };
    CHECK(is("<svg viewBox='0 0 1 1'/>"));
    CHECK(is("\xEF\xBB\xBF<?xml version='1.0'?>\n<!-- made by hand -->\n<!DOCTYPE svg>\n<svg>"));
    CHECK(!is("<?xml version='1.0'?><html>"));
    CHECK(!is("\x89PNG\r\n\x1a\n"));
    CHECK(!is("<svgx>"));
    CHECK(!is(""));
}

// ---- the pipeline: an SVG drawn as its lines ------------------------------------
#include "application/pipeline.h"
#include "image/looks.h"
#include "alloc_track.h"
#include "fixtures.h"

namespace {
PipelineOutput drawSvg(const std::string& text, const ResourceLimits& limits, IFileSystem* scratch, Status* status) {
    GrayImage before;
    before.create(200, 100, 255);
    StringReadStream in(text);
    PipelineInput pi;
    pi.source = &before;
    pi.vectorSource = &in;
    pi.drawWidth = 559;
    pi.drawHeight = 388;
    pi.margin = 20;
    pi.limits = limits;
    pi.scratchFs = scratch;
    pi.scratchPrefix = "/tmp/svgtest-";
    PipelineOutput out;
    *status = runConversionPipeline(pi, out);
    return out;
}
bool visits(const std::vector<IPt>& path, int x, int y, int tol = 1) {
    for (const IPt& p : path)
        if (std::abs(p.x - x) <= tol && std::abs(p.y - y) <= tol) return true;
    return false;
}
}  // namespace

TEST(svg_pipeline_draws_the_lines_fitted_inside_the_margin) {
    // A 200 x 100 frame drawn as a rectangle, plus a line that leaves the
    // frame (cut at its edge) and one entirely outside it (dropped).
    const std::string text = svg("<rect x='0' y='0' width='200' height='100'/>"
                                 "<line x1='100' y1='50' x2='300' y2='50'/><line x1='-50' y1='-50' x2='-10' y2='-10'/>",
                                 "viewBox='0 0 200 100'");
    Status st;
    PipelineOutput out = drawSvg(text, ResourceLimits::desktop(), nullptr, &st);
    REQUIRE_OK(st);
    CHECK(!out.converted.tone.empty());   // the "before" view
    REQUIRE(out.path.size() > 4);
    // Inner area 519 x 348; the frame's 2:1 fills its width: 519 x 259.5,
    // centred, so y runs from 20 + 44.25 to 20 + 303.75.
    CHECK(visits(out.path, 20, 64) && visits(out.path, 539, 64) && visits(out.path, 539, 324) && visits(out.path, 20, 324));
    CHECK(visits(out.path, 280, 194));                         // the cut line's inner end
    CHECK(out.path[0] == IPt(0, 0));                            // every path starts at the origin...
    for (size_t i = 1; i < out.path.size(); i++)               // ...and then stays inside the margin
        CHECK(out.path[i].x >= 20 && out.path[i].x <= 539 && out.path[i].y >= 20 && out.path[i].y <= 368);
    CHECK_EQ(out.stats.strokes, static_cast<uint32_t>(2));
}

TEST(svg_pipeline_on_the_device_limits_spills_and_draws_the_same) {
    std::string body;
    for (int i = 0; i < 60; i++)
        body += "<path d='M" + std::to_string(i * 3) + " 5 C" + std::to_string(i * 3 + 20) + " 30 " + std::to_string(i * 3 - 10) + " 60 " +
                std::to_string(i * 3 + 5) + " 95'/>";
    const std::string text = svg(body, "viewBox='0 0 200 100'");
    Status a, b;
    MemFileSystem fs;
    (void)fs.makeDir("/tmp");
    // the same work memory (the route's tiles depend on it), in memory and spilled to storage
    ResourceLimits desktop = ResourceLimits::desktop();
    desktop.workMemoryBytes = ResourceLimits::embedded().workMemoryBytes;
    PipelineOutput desk = drawSvg(text, desktop, nullptr, &a);
    PipelineOutput dev = drawSvg(text, ResourceLimits::embedded(), &fs, &b);
    REQUIRE_OK(a);
    REQUIRE_OK(b);
    REQUIRE(desk.path.size() == dev.path.size());
    CHECK(desk.path == dev.path);
    CHECK(!fs.exists("/tmp/svgtest-0.scratch"));               // scratch removed after planning
    // A shape larger than the device holds is refused with the reason.
    std::string d = "M0 0";
    for (int i = 1; i <= 1100; i++) d += " L" + std::to_string(i % 200) + " " + std::to_string(i % 100);
    Status big;
    drawSvg(svg("<path d='" + d + "'/>", "viewBox='0 0 200 100'"), ResourceLimits::embedded(), &fs, &big);
    CHECK(big.code == ErrorCode::TooLarge);
    // Nothing to draw.
    Status none;
    drawSvg(svg("<text>no lines</text>"), ResourceLimits::desktop(), nullptr, &none);
    CHECK(none.code == ErrorCode::InvalidArgument);
}

// The device's order for an SVG drawing with a path (ADR-000229): the lines
// are read and planned with nothing of the "before" view in memory, the
// SVG's stream is given up as soon as it has been read (a memory card's
// buffers come back before the planning), and the view is made last from a
// picture asked for then. The path is the one the usual order gives. A view
// that cannot be made is no failure: the path stands without it.
TEST(svg_pipeline_makes_the_view_last_when_asked_and_draws_the_same_path) {
    std::string body;
    for (int i = 0; i < 40; i++)
        body += "<path d='M" + std::to_string(i * 4) + " 5 C" + std::to_string(i * 4 + 20) + " 30 " + std::to_string(i * 4 - 10) + " 60 " +
                std::to_string(i * 4 + 5) + " 95'/>";
    body += "<line x1='100' y1='50' x2='300' y2='50'/>";   // leaves the frame: cut at its edge
    const std::string text = svg(body, "viewBox='0 0 200 100'");
    Status usualStatus;
    const PipelineOutput usual = drawSvg(text, ResourceLimits::embedded(), nullptr, &usualStatus);
    REQUIRE_OK(usualStatus);
    REQUIRE(usual.path.size() > 40);

    struct Events {
        std::vector<std::string> seen;
        bool refuse = false;
        int width = 0;
    } ev;
    auto run = [&](PipelineOutput& out) {
        ev.seen.clear();
        StringReadStream in(text);
        PipelineInput pi;
        pi.vectorSource = &in;   // no `source`: the picture comes through viewSource
        pi.drawWidth = 559;
        pi.drawHeight = 388;
        pi.margin = 20;
        pi.limits = ResourceLimits::embedded();
        pi.viewCtx = &ev;
        pi.vectorRead = [](void* ctx) { static_cast<Events*>(ctx)->seen.push_back("<svg read>"); };
        pi.viewSource = [](void* ctx, GrayImage& picture, int& maxWorkingWidth) {
            Events* e = static_cast<Events*>(ctx);
            e->seen.push_back("<picture asked for>");
            if (e->refuse) return makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
            maxWorkingWidth = 112;   // the device's reduced width for the view
            e->width = maxWorkingWidth;
            picture.create(200, 100, 255);
            return Status::Ok();
        };
        pi.trace = [](const char* stage, void* ctx) { static_cast<Events*>(ctx)->seen.push_back(stage); };
        pi.traceCtx = &ev;
        return runConversionPipeline(pi, out);
    };
    PipelineOutput late;
    REQUIRE_OK(run(late));
    const std::vector<std::string> order = {"strokes", "<svg read>", "plan", "estimate", "view", "<picture asked for>", "done"};
    CHECK(ev.seen == order);
    CHECK(late.path == usual.path);
    CHECK(!late.viewMissing);
    CHECK_EQ(late.converted.tone.width(), 112);
    CHECK_EQ(late.stats.strokes, usual.stats.strokes);

    ev.refuse = true;
    PipelineOutput without;
    REQUIRE_OK(run(without));
    CHECK(ev.seen == order);
    CHECK(without.viewMissing);
    CHECK_CODE(without.viewStatus, ErrorCode::OutOfMemory);
    CHECK(without.converted.tone.empty());
    CHECK(without.path == usual.path);

    // The view alone (no path) needs no lines: the SVG is not opened for it.
    const Look& look = looks()[static_cast<size_t>(lookIndex("lines"))];
    int start[kLookControls];
    lookStartChoices(look, start);
    const ConversionSettings lines = applyLook(look, ConversionSettings(), start, true);
    REQUIRE(lines.algorithm() == Algorithm::Vector);
    GrayImage before;
    before.create(200, 100, 255);
    PipelineInput view;
    view.source = &before;
    view.settings = lines;
    view.withPath = false;
    view.drawWidth = 559;
    view.drawHeight = 388;
    view.margin = 20;
    PipelineOutput viewOut;
    REQUIRE_OK(runConversionPipeline(view, viewOut));
    CHECK(!viewOut.converted.tone.empty());
    CHECK(viewOut.path.empty());
    view.withPath = true;   // a path needs the lines
    CHECK_CODE(runConversionPipeline(view, viewOut), ErrorCode::InvalidArgument);
}

// A stroke is moved into the drawing's frame in the reader's own buffer; the
// receiver may change what it is given, and the next stroke is not affected.
TEST(svg_a_stroke_may_be_changed_by_its_receiver) {
    const std::string text = svg("<path d='M10 10 L20 10 L20 20'/><path d='M30 30 L40 30'/>");
    std::vector<Stroke> got;
    SvgReadOptions opt;
    opt.onStroke = [&](Stroke& s) {
        got.push_back(s);
        for (Pt& p : s) p = Pt(-1000, -1000);
        s.clear();
        return true;
    };
    StringReadStream in(text);
    REQUIRE_OK(readSvg(in, opt));
    REQUIRE(got.size() == 2u);
    CHECK(near(got[0][0], 10, 10) && near(got[0][2], 20, 20));
    CHECK(near(got[1][0], 30, 30) && near(got[1][1], 40, 30));
}

// One buffer holds the points of every shape in turn: it is not made anew
// for each shape (on the board a block of 4 KB had to be found again for
// every shape of 500 points, in a heap the radio takes its frames from in
// between, REQ-CHAT-20261206-014). A shape with several subpaths, and a
// receiver that takes a stroke's memory away, change nothing in what is read.
TEST(svg_reader_keeps_one_buffer_for_the_points_of_every_shape) {
    std::string body;
    for (int shape = 0; shape < 24; shape++) {
        body += "<polyline points='";
        for (int i = 0; i < 300; i++) body += std::to_string(i) + "," + std::to_string(shape * 10 + (i & 1)) + " ";
        body += "'/>";
    }
    const std::string text = svg(body, "viewBox='0 0 400 400'");
    std::vector<const Pt*> where;
    std::vector<size_t> room, points;
    where.reserve(24);
    room.reserve(24);
    points.reserve(24);
    size_t withFirst = 0;   // the heap in use while the first shape's stroke is handed over
    SvgReadOptions opt;
    opt.onStroke = [&](Stroke& s) {
        if (where.empty()) {
            withFirst = sot_test::heapLive();
            sot_test::heapResetPeak();
        }
        where.push_back(s.data());
        room.push_back(s.capacity());
        points.push_back(s.size());
        return true;
    };
    StringReadStream in(text);
    REQUIRE_OK(readSvg(in, opt));
    REQUIRE(where.size() == 24u);
    for (size_t i = 1; i < where.size(); i++) {
        CHECK(where[i] == where[0]);
        CHECK_EQ(room[i], room[0]);
        CHECK_EQ(points[i], 300u);
    }
    // The 23 shapes after the first asked for no buffer of their own: made
    // anew, a shape's buffer had 2 KB and 4 KB in use together while it grew.
    if (sot_test::heapCountsMalloc()) CHECK(sot_test::heapPeak() <= withFirst + 1024);

    // Two subpaths in one shape, then a shape after it; the receiver moves
    // the first stroke's memory away.
    const std::string mixed = svg("<path d='M10 10 L20 10 L20 20 M50 50 L60 50'/><path d='M30 30 L40 30 L40 40'/>");
    std::vector<Stroke> got;
    SvgReadOptions take;
    take.onStroke = [&](Stroke& s) {
        got.push_back(got.empty() ? std::move(s) : s);
        return true;
    };
    StringReadStream again(mixed);
    REQUIRE_OK(readSvg(again, take));
    REQUIRE(got.size() == 3u);
    CHECK(got[0].size() == 3u && near(got[0][0], 10, 10) && near(got[0][2], 20, 20));
    CHECK(got[1].size() == 2u && near(got[1][0], 50, 50) && near(got[1][1], 60, 50));
    CHECK(got[2].size() == 3u && near(got[2][0], 30, 30) && near(got[2][2], 40, 40));
}

TEST(svg_a_route_marked_as_written_keeps_its_order) {
    // Three strokes far apart, written right, left, middle: the planner would
    // reorder them by distance; marked as written, they are drawn as given,
    // each in its own direction.
    const std::string body = "<path d='M190 50 L180 50'/><path d='M10 50 L20 50'/><path d='M100 20 L100 80'/>";
    Status a, b;
    PipelineOutput free = drawSvg(svg(body, "viewBox='0 0 200 100'"), ResourceLimits::desktop(), nullptr, &a);
    PipelineOutput kept = drawSvg(svg(body, "viewBox='0 0 200 100' data-sot-order='as-written'"), ResourceLimits::desktop(), nullptr, &b);
    REQUIRE_OK(a);
    REQUIRE_OK(b);
    // The segment that first passes within a unit of (x, y) (collinear points merge, so a stroke's end may be no point of its own).
    auto firstVisit = [](const std::vector<IPt>& path, int x, int y) {
        for (size_t i = 1; i < path.size(); i++) {
            const double ax = path[i - 1].x, ay = path[i - 1].y, dx = path[i].x - ax, dy = path[i].y - ay;
            const double l2 = dx * dx + dy * dy;
            const double t = l2 > 0 ? std::max(0.0, std::min(1.0, ((x - ax) * dx + (y - ay) * dy) / l2)) : 0.0;
            if (std::hypot(ax + t * dx - x, ay + t * dy - y) <= 1.0) return static_cast<long>(i);
        }
        return -1L;
    };
    // as written: the right stroke (ending at x 487), then the left one (46 to
    // 72), then the middle one (from y 116 down).
    const long r1 = firstVisit(kept.path, 487, 194), l1 = firstVisit(kept.path, 72, 194), m0 = firstVisit(kept.path, 280, 116),
               m1 = firstVisit(kept.path, 280, 272);
    CHECK(r1 >= 0 && l1 >= r1 && m0 > l1 && m1 > m0);
    // free: routed as one line from the way in nearest the corner (the left stroke first), so the order differs
    CHECK(firstVisit(free.path, 46, 194) >= 0 && firstVisit(free.path, 46, 194) < firstVisit(free.path, 513, 194));
}
