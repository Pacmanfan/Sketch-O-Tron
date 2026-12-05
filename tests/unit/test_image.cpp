#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "alloc_track.h"
#include "fixtures.h"
#include "image/convert.h"
#include "image/decode.h"
// A private copy of the PNG writer, to build colour and alpha test files.
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb/stb_image_write.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
size_t marks(const GrayImage& m) {
    size_t n = 0;
    for (size_t i = 0; i < m.size(); i++) n += m.data()[i] == 0;
    return n;
}
bool binary(const GrayImage& m) {
    for (size_t i = 0; i < m.size(); i++)
        if (m.data()[i] != 0 && m.data()[i] != 255) return false;
    return true;
}
const ResourceLimits kLimits = ResourceLimits::desktop();
void appendBytes(void* ctx, void* data, int size) { static_cast<std::string*>(ctx)->append(static_cast<const char*>(data), static_cast<size_t>(size)); }
std::string colorPng(int w, int h, int comp, const std::vector<uint8_t>& px) {
    std::string out;
    stbi_write_png_to_func(appendBytes, &out, w, h, comp, px.data(), w * comp);
    return out;
}
}  // namespace

TEST(image_grayscale_conversion_uses_luma_and_white_background) {
    CHECK_EQ(static_cast<int>(lumaOf(255, 255, 255)), 255);
    CHECK_EQ(static_cast<int>(lumaOf(0, 0, 0)), 0);
    CHECK_EQ(static_cast<int>(lumaOf(255, 0, 0)), 76);
    CHECK_EQ(static_cast<int>(lumaOf(0, 255, 0)), 150);
    CHECK_EQ(static_cast<int>(lumaOf(0, 0, 255)), 29);
    // A PNG round trip of a gray image is exact.
    GrayImage src = gradientImage(64, 16);
    std::string png = encodePng(src);
    GrayImage out;
    ImageInfo info;
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), kLimits, out, &info));
    CHECK(info.format == ImageFormat::Png);
    CHECK(out == src);
}

TEST(image_decodes_png_jpeg_and_bmp) {
    GrayImage src = photoImage(80, 60);
    std::string png = encodePng(src), jpg = encodeJpeg(src, 95), bmp = encodeBmp(src);
    for (const std::string* file : {&png, &jpg, &bmp}) {
        GrayImage out;
        ImageInfo info;
        REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(file->data()), file->size(), kLimits, out, &info));
        CHECK_EQ(out.width(), 80);
        CHECK_EQ(out.height(), 60);
        long diff = 0;
        for (size_t i = 0; i < out.size(); i++) diff += std::abs(out.data()[i] - src.data()[i]);
        CHECK(diff / static_cast<long>(out.size()) <= 3);   // JPEG is lossy, the others exact
    }
    CHECK(detectImageFormat(reinterpret_cast<const uint8_t*>(jpg.data()), jpg.size()) == ImageFormat::Jpeg);
    CHECK(detectImageFormat(reinterpret_cast<const uint8_t*>(bmp.data()), bmp.size()) == ImageFormat::Bmp);
}

TEST(image_decode_is_luma_for_opaque_files_and_composites_alpha_over_white) {
    // Opaque colour: one byte per pixel, stb_image's (77 R + 150 G + 29 B) >> 8.
    std::string rgb = colorPng(4, 1, 3, {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255});
    GrayImage out;
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(rgb.data()), rgb.size(), kLimits, out));
    REQUIRE(out.width() == 4);
    CHECK_EQ(static_cast<int>(out.data()[0]), 76);
    CHECK_EQ(static_cast<int>(out.data()[1]), 149);
    CHECK_EQ(static_cast<int>(out.data()[2]), 28);
    CHECK_EQ(static_cast<int>(out.data()[3]), 255);
    // With alpha: composited over white.
    std::string rgba = colorPng(3, 1, 4, {0, 0, 0, 255, 0, 0, 0, 0, 100, 100, 100, 128});
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(rgba.data()), rgba.size(), kLimits, out));
    CHECK_EQ(static_cast<int>(out.data()[0]), 0);
    CHECK_EQ(static_cast<int>(out.data()[1]), 255);
    CHECK_EQ(static_cast<int>(out.data()[2]), 177);
}

TEST(image_device_limits_take_the_stored_size_and_refuse_larger_sources) {
    // The device stores at most 160 pixels on the long side and decodes
    // nothing larger (REQ-CHAT-20261205-005): 320 x 240 needed about 154 KB.
    const ResourceLimits dev = ResourceLimits::embedded();
    CHECK_EQ(dev.maxSourceDim, 160);
    CHECK_EQ(dev.maxSourceDim, dev.maxNormalizedDim);
    const std::string fits = encodeJpeg(photoImage(160, 120), 90);
    CHECK(fits.size() < dev.maxUploadBytes);
    GrayImage out;
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(fits.data()), fits.size(), dev, out));
    CHECK_EQ(out.width(), 160);
    ImageInfo info;
    const std::string wide = encodeJpeg(photoImage(161, 120), 90);
    CHECK_CODE(probeImage(reinterpret_cast<const uint8_t*>(wide.data()), wide.size(), dev, info), ErrorCode::TooLarge);
    const std::string big = encodeJpeg(photoImage(320, 240), 90);
    Status st = probeImage(reinterpret_cast<const uint8_t*>(big.data()), big.size(), dev, info);
    CHECK_CODE(st, ErrorCode::TooLarge);
    CHECK(st.message.find("320x240") != std::string::npos);
}

TEST(image_rejects_malformed_unsupported_and_oversized_files) {
    GrayImage out;
    ImageInfo info;
    const uint8_t gif[] = "GIF89a..........................";
    CHECK_CODE(probeImage(gif, sizeof(gif), kLimits, info), ErrorCode::Unsupported);
    CHECK_CODE(probeImage(nullptr, 0, kLimits, info), ErrorCode::InvalidArgument);
    std::string png = encodePng(photoImage(64, 64));
    std::string cut = png.substr(0, png.size() / 2);
    CHECK_CODE(decodeImage(reinterpret_cast<const uint8_t*>(cut.data()), cut.size(), kLimits, out), ErrorCode::Corrupt);
    std::string junk = png.substr(0, 8) + std::string(64, '\x5a');
    CHECK(!decodeImage(reinterpret_cast<const uint8_t*>(junk.data()), junk.size(), kLimits, out).ok());
    // Limits of a constrained device are enforced before any pixel is decoded.
    ResourceLimits small = ResourceLimits::embedded();
    std::string big = encodePng(filledImage(800, 600, 200));
    Status st = probeImage(reinterpret_cast<const uint8_t*>(big.data()), big.size(), small, info);
    CHECK_CODE(st, ErrorCode::TooLarge);
    CHECK(st.message.find("800x600") != std::string::npos);
    small.maxUploadBytes = 100;
    CHECK_CODE(probeImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), small, info), ErrorCode::TooLarge);
}

TEST(image_brightness_contrast_gamma_invert) {
    ConversionSettings s;
    GrayImage img = filledImage(4, 4, 100);
    applyAdjustments(img, s);
    CHECK_EQ(static_cast<int>(img.at(0, 0)), 100);            // neutral settings change nothing
    s.set(Param::Brightness, 20);
    img = filledImage(4, 4, 100);
    applyAdjustments(img, s);
    CHECK(img.at(0, 0) > 100);
    s = ConversionSettings();
    s.set(Param::Contrast, 50);
    GrayImage dark = filledImage(2, 2, 60), light = filledImage(2, 2, 200), mid = filledImage(2, 2, 128);
    applyAdjustments(dark, s);
    applyAdjustments(light, s);
    applyAdjustments(mid, s);
    CHECK(dark.at(0, 0) < 60);
    CHECK(light.at(0, 0) > 200);
    CHECK_EQ(static_cast<int>(mid.at(0, 0)), 128);            // contrast pivots on mid-gray
    s = ConversionSettings();
    s.set(Param::Gamma, 200);
    img = filledImage(2, 2, 64);
    applyAdjustments(img, s);
    CHECK_NEAR(img.at(0, 0), 255.0 * std::sqrt(64.0 / 255.0), 1.0);   // gamma 2.0 brightens midtones
    s = ConversionSettings();
    s.set(Param::Invert, 1);
    img = filledImage(2, 2, 10);
    applyAdjustments(img, s);
    CHECK_EQ(static_cast<int>(img.at(0, 0)), 245);
}

TEST(image_threshold) {
    GrayImage mask;
    REQUIRE_OK(thresholdImage(gradientImage(256, 4), 128, mask));
    CHECK(binary(mask));
    CHECK_EQ(static_cast<int>(mask.at(127, 0)), 0);
    CHECK_EQ(static_cast<int>(mask.at(128, 0)), 255);
    CHECK_EQ(marks(mask), static_cast<size_t>(128 * 4));
}

TEST(image_floyd_steinberg_preserves_average_tone) {
    GrayImage mask;
    GrayImage flat = filledImage(64, 64, 64);              // 75 % dark
    REQUIRE_OK(floydSteinberg(flat, 128, 100, mask));
    CHECK(binary(mask));
    double coverage = static_cast<double>(marks(mask)) / static_cast<double>(mask.size());
    CHECK_NEAR(coverage, 0.75, 0.03);
    // Without diffusion it degenerates to a plain threshold.
    REQUIRE_OK(floydSteinberg(flat, 128, 0, mask));
    CHECK_EQ(marks(mask), mask.size());
    Progress cancelled;
    cancelled.cancel.store(true);
    CHECK_CODE(floydSteinberg(flat, 128, 100, mask, &cancelled), ErrorCode::Cancelled);
}

TEST(image_bayer_dithering_matrix_sizes) {
    GrayImage flat = filledImage(64, 64, 128);
    for (int size = 0; size < 3; size++) {
        GrayImage mask;
        REQUIRE_OK(bayerDither(flat, 128, size, 100, mask));
        CHECK(binary(mask));
        double coverage = static_cast<double>(marks(mask)) / static_cast<double>(mask.size());
        CHECK_NEAR(coverage, 0.5, 0.08);
        // The pattern repeats with the matrix period.
        int n = size == 0 ? 2 : (size == 1 ? 4 : 8);
        CHECK_EQ(static_cast<int>(mask.at(0, 0)), static_cast<int>(mask.at(n, n)));
    }
    GrayImage white = filledImage(16, 16, 255), mask;
    REQUIRE_OK(bayerDither(white, 128, 1, 100, mask));
    CHECK_EQ(marks(mask), static_cast<size_t>(0));
}

TEST(image_halftone_dot_size_follows_darkness) {
    GrayImage mask;
    std::vector<Dot> dots;
    REQUIRE_OK(halftone(gradientImage(120, 60), 6, 100, 0, mask, dots));
    REQUIRE(!dots.empty());
    double leftR = 0, rightR = 0;
    int ln = 0, rn = 0;
    for (const Dot& d : dots) {
        if (d.x < 30) { leftR += d.r; ln++; }
        if (d.x > 80) { rightR += d.r; rn++; }
    }
    REQUIRE(ln > 0);
    CHECK(rn == 0 || leftR / ln > 2 * rightR / rn);        // dark side: bigger dots
    std::vector<Dot> wide;
    REQUIRE_OK(halftone(gradientImage(120, 60), 12, 100, 0, mask, wide));
    CHECK(wide.size() < dots.size());                      // wider spacing: fewer dots
    std::vector<Dot> none;
    REQUIRE_OK(halftone(gradientImage(120, 60), 6, 100, 2, mask, none));   // line pattern
    CHECK(none.empty());
    CHECK(marks(mask) > 0);
}

TEST(image_stippling_is_reproducible_and_respects_spacing) {
    GrayImage tone = photoImage(120, 90), m1, m2, m3;
    std::vector<Dot> a, b, c;
    REQUIRE_OK(stipple(tone, 50, 3, 0, 128, 7, 100000, m1, a));
    REQUIRE_OK(stipple(tone, 50, 3, 0, 128, 7, 100000, m2, b));
    REQUIRE_OK(stipple(tone, 50, 3, 0, 128, 8, 100000, m3, c));
    REQUIRE(a.size() > 50);
    CHECK_EQ(a.size(), b.size());
    CHECK(m1 == m2);                                       // same seed: identical
    CHECK(!(m1 == m3));                                    // another seed: different
    // Even distribution keeps every pair at least the minimum spacing apart.
    std::vector<Dot> even;
    REQUIRE_OK(stipple(filledImage(80, 80, 0), 50, 4, 1, 128, 3, 100000, m1, even));
    REQUIRE(even.size() > 20);
    double minDist = 1e9;
    for (size_t i = 0; i < even.size(); i++)
        for (size_t j = i + 1; j < even.size(); j++) minDist = std::min(minDist, static_cast<double>(std::hypot(even[i].x - even[j].x, even[i].y - even[j].y)));
    CHECK(minDist >= 4.0 - 1e-3);
    // More density, more points; the point limit is honoured.
    std::vector<Dot> dense, capped;
    REQUIRE_OK(stipple(tone, 90, 1, 0, 128, 7, 100000, m1, dense));
    CHECK(dense.size() > a.size());
    REQUIRE_OK(stipple(tone, 90, 1, 0, 128, 7, 40, m1, capped));
    CHECK(capped.size() <= 40);
}

TEST(image_contour_tracing_finds_the_disc_edge) {
    GrayImage mask;
    REQUIRE_OK(detectEdges(discImage(100, 100), 60, 1, mask));
    CHECK(binary(mask));
    size_t n = marks(mask);
    REQUIRE(n > 100);
    // Every edge pixel lies near the circle of radius 30.
    for (int y = 0; y < 100; y++)
        for (int x = 0; x < 100; x++)
            if (mask.at(x, y) == 0) CHECK(std::fabs(std::hypot(x - 50.0, y - 50.0) - 30.0) < 4.0);
    GrayImage none;
    REQUIRE_OK(detectEdges(filledImage(50, 50, 128), 60, 1, none));
    CHECK_EQ(marks(none), static_cast<size_t>(0));       // flat image: no edges
    GrayImage strict;
    REQUIRE_OK(detectEdges(photoImage(100, 100), 200, 1, strict));
    GrayImage loose;
    REQUIRE_OK(detectEdges(photoImage(100, 100), 10, 1, loose));
    CHECK(marks(loose) > marks(strict));                   // threshold control
}

TEST(image_framing_crop_rotate_scale_detail) {
    GrayImage src = gradientImage(200, 100), out;
    ConversionSettings s;
    REQUIRE_OK(frameImage(src, s, 1.4, kLimits, out));
    CHECK_EQ(out.width(), workingWidthForDetail(5));
    CHECK_EQ(out.height(), static_cast<int>(std::lround(out.width() / 1.4)));
    s.set(Param::Detail, 10);
    GrayImage big;
    REQUIRE_OK(frameImage(src, s, 1.4, kLimits, big));
    CHECK(big.width() > out.width());
    // Rotation by 90 degrees turns the left-right gradient into top-bottom.
    s = ConversionSettings();
    s.set(Param::Rotation, 1);
    GrayImage rot;
    REQUIRE_OK(frameImage(src, s, 1.0, kLimits, rot));
    int cx = rot.width() / 2;
    CHECK(rot.at(cx, rot.height() / 4) < rot.at(cx, rot.height() * 3 / 4));
    // Cropping to the right half keeps only the light part.
    s = ConversionSettings();
    s.set(Param::CropX, 50);
    s.set(Param::CropW, 50);
    GrayImage crop;
    REQUIRE_OK(frameImage(src, s, 2.0, kLimits, crop));
    CHECK(crop.at(2, crop.height() / 2) > 110);
    // A device limit caps the working width.
    ResourceLimits small = ResourceLimits::embedded();
    s = ConversionSettings();
    s.set(Param::Detail, 10);
    GrayImage capped;
    REQUIRE_OK(frameImage(src, s, 1.4, small, capped));
    CHECK_EQ(capped.width(), small.maxWorkingWidth);
    CHECK_CODE(frameImage(GrayImage(), s, 1.4, kLimits, out), ErrorCode::InvalidArgument);
}

TEST(image_conversion_is_reproducible_for_every_algorithm) {
    GrayImage working;
    ConversionSettings base;
    REQUIRE_OK(prepareWorkingImage(photoImage(240, 180), base, 1.4, kLimits, working));
    for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
        ConversionSettings s;
        s.set(Param::Algorithm, a);
        s.set(Param::Style, static_cast<int>(compatibleStyle(static_cast<Algorithm>(a), Style::Raster)));
        Converted c1, c2;
        if (static_cast<Algorithm>(a) == Algorithm::Vector) {   // SVG lines are drawn, not converted from a picture
            CHECK_CODE(convertImage(working, s, kLimits, c1), ErrorCode::InvalidArgument);
            continue;
        }
        REQUIRE_OK(convertImage(working, s, kLimits, c1));
        REQUIRE_OK(convertImage(working, s, kLimits, c2));
        CHECK(c1.preview() == c2.preview());
        CHECK_EQ(c1.dots.size(), c2.dots.size());
        CHECK(c1.tone == working);
        if (static_cast<Algorithm>(a) != Algorithm::Grayscale) CHECK(c1.hasMask());
    }
}

TEST(image_resize_and_stored_format) {
    GrayImage src = gradientImage(100, 50), half;
    REQUIRE_OK(resizeImage(src, 50, 25, half));
    CHECK_NEAR(half.at(25, 10), src.at(50, 20), 4);
    GrayImage fitted;
    REQUIRE_OK(fitWithin(src, 40, fitted));
    CHECK_EQ(fitted.width(), 40);
    CHECK_EQ(fitted.height(), 20);
    std::string enc = encodeGray(src);
    GrayImage back;
    REQUIRE_OK(decodeGray(enc, back));
    CHECK(back == src);
    enc[20] = static_cast<char>(enc[20] ^ 0x40);
    CHECK_CODE(decodeGray(enc, back), ErrorCode::Corrupt);         // checksum catches a flipped bit
    CHECK_CODE(decodeGray(enc.substr(0, 30), back), ErrorCode::Corrupt);
    GrayImage huge;
    CHECK(!huge.create(20000, 20000));                             // refused, not crashed
    CHECK(huge.empty());
}

TEST(image_profiles_builtin_presets_are_valid_and_compatible) {
    const auto& presets = builtinProfiles();
    CHECK_EQ(presets.size(), static_cast<size_t>(9));
    for (const char* name : {"Photograph", "Portrait", "Landscape", "High Contrast", "Fine Detail", "Line Art", "Logo", "Halftone Portrait", "Crosshatched Sketch"})
        CHECK(findBuiltinProfile(name) != nullptr);
    for (const auto& p : presets) {
        CHECK(p.builtin);
        CHECK(isCompatible(p.algorithm(), p.style()));
        ConversionSettings back;
        REQUIRE_OK(ConversionSettings::fromJson(p.toJson(), back));
        CHECK(!back.builtin);                                      // files can never claim to be built-in
        back.builtin = true;
        CHECK(back == p);
    }
    ConversionSettings s;
    Json bad = s.toJson();
    bad.set("gamma", 9999);
    CHECK_CODE(ConversionSettings::fromJson(bad, s), ErrorCode::InvalidArgument);
    bad = ConversionSettings().toJson();
    bad.set("algorithm", static_cast<int>(Algorithm::Stipple)).set("style", static_cast<int>(Style::Crosshatch));
    CHECK_CODE(ConversionSettings::fromJson(bad, s), ErrorCode::InvalidArgument);   // incompatible pair
    CHECK(paramApplies(*findParam("bayer_size"), Algorithm::Bayer, Style::Raster));
    CHECK(!paramApplies(*findParam("bayer_size"), Algorithm::Halftone, Style::Raster));
    CHECK(paramApplies(*findParam("hatch_layers"), Algorithm::Grayscale, Style::Crosshatch));
    CHECK(paramApplies(*findParam("brightness"), Algorithm::Stipple, Style::Connected));
}

TEST(image_preview_bmp_uses_the_smallest_adequate_depth) {
    GrayImage mask;
    REQUIRE_OK(thresholdImage(gradientImage(160, 114), 128, mask));
    std::string one = encodePreviewBmp(mask, true), eight = encodeBmp(mask);
    CHECK(one.size() < eight.size() / 6);                  // 1 bit per pixel for black/white
    CHECK_EQ(static_cast<int>(one[28]), 1);
    GrayImage back;
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(one.data()), one.size(), kLimits, back));
    CHECK(back == mask);                                   // and it is the same picture
    GrayImage tone = gradientImage(160, 114);
    std::string four = encodePreviewBmp(tone, true);
    CHECK_EQ(static_cast<int>(four[28]), 4);
    CHECK(four.size() < eight.size() * 6 / 10);
    REQUIRE_OK(decodeImage(reinterpret_cast<const uint8_t*>(four.data()), four.size(), kLimits, back));
    long worst = 0;
    for (size_t i = 0; i < back.size(); i++) worst = std::max<long>(worst, std::abs(back.data()[i] - tone.data()[i]));
    CHECK(worst <= 9);                                     // 16 grey levels
    CHECK_EQ(encodePreviewBmp(tone, false), encodeBmp(tone));   // full depth where memory allows
}

namespace {
// Test files at the device's limits (160 px, the stored size), as the audit's
// heap harness measured them (docs/audits/memory-pipeline-audit.md §6.1,
// VER-000082). Synthetic: made here, from the fixtures' photo image.
std::vector<uint8_t> colorPixels(int w, int h, int comp) {
    const GrayImage g = photoImage(w, h);
    std::vector<uint8_t> px(static_cast<size_t>(w) * static_cast<size_t>(h) * static_cast<size_t>(comp));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t v = g.at(x, y);
            uint8_t* p = &px[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * static_cast<size_t>(comp)];
            p[0] = v;
            if (comp >= 3) {
                p[1] = static_cast<uint8_t>(255 - v);
                p[2] = static_cast<uint8_t>((x * 3 + y) & 255);
            }
            if (comp == 2 || comp == 4) p[comp - 1] = static_cast<uint8_t>(128 + (x & 127));
        }
    return px;
}
std::string colorJpeg(int w, int h, int comp, int quality) {
    std::string out;
    const std::vector<uint8_t> px = colorPixels(w, h, comp);
    stbi_write_jpg_to_func(appendBytes, &out, w, h, comp, px.data(), quality);
    return out;
}
struct DecodeCase {
    const char* name;
    std::string file;
    size_t bound;   // the most the decode may need above the file (regression guard)
};
std::vector<DecodeCase> deviceDecodeCases() {
    std::vector<DecodeCase> c;
    // Bounds: the figures measured on 2026-12-05 (malloc and operator new
    // counted, 64-bit host; docs/PERFORMANCE.md) plus 13 to 16 %. The
    // audit's harness measured the same PNGs within 30 bytes (§6.1).
    // stb_image_write writes every JPEG as Y, Cb and Cr, without chroma
    // subsampling above quality 90; stb_image decodes all three components
    // even when only the luma is wanted. A paletted BMP is expanded to RGB
    // before it is reduced to grey.
    c.push_back({"grey PNG 160x114", encodePng(photoImage(160, 114)), 42 * 1024});
    c.push_back({"grey PNG 160x160", encodePng(photoImage(160, 160)), 57 * 1024});
    c.push_back({"RGB PNG 160x160", colorPng(160, 160, 3, colorPixels(160, 160, 3)), 171 * 1024});
    c.push_back({"RGBA PNG 160x160", colorPng(160, 160, 4, colorPixels(160, 160, 4)), 227 * 1024});
    c.push_back({"JPEG q95 160x160 of a grey picture (4:4:4)", encodeJpeg(photoImage(160, 160), 95), 134 * 1024});
    c.push_back({"colour JPEG q95 160x160 (4:4:4)", colorJpeg(160, 160, 3, 95), 134 * 1024});
    c.push_back({"colour JPEG q75 160x160 (4:2:0)", colorJpeg(160, 160, 3, 75), 92 * 1024});
    c.push_back({"grey BMP 160x160 (8-bit palette)", encodeBmp(photoImage(160, 160)), 113 * 1024});
    return c;
}
}  // namespace

// The audit's heap harness as a test (REQ-CHAT-20261205-018 step 2.2): what
// decoding a file at the device's limits needs, with stb_image's buffers and
// the image's pixels counted (they are malloc'ed, which the test runner counts
// since step 2.2). Every figure stays below its recorded bound.
TEST(image_decode_memory_at_the_device_limits_is_counted_and_bounded) {
    const ResourceLimits dev = ResourceLimits::embedded();
    for (const DecodeCase& c : deviceDecodeCases()) {
        GrayImage out;
        size_t used = 0;
        Status st;
        {
            HeapBudget budget(4u * 1024u * 1024u);
            st = decodeImage(reinterpret_cast<const uint8_t*>(c.file.data()), c.file.size(), dev, out);
            used = budget.used();
        }
        if (getenv("SOT_MEMLAB")) printf("LAB decode %-44s file %6zu B  peak %7zu B\n", c.name, c.file.size(), used);
        REQUIRE_OK(st);
        CHECK(used <= c.bound);
        if (heapCountsMalloc()) CHECK(used >= out.size());   // at least the decoded picture itself
    }
}
