#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "alloc_track.h"
#include "common/util.h"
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

// Where framing puts the picture: the same rectangle frameImage fills (the
// rest of the canvas white), and, unrounded, in any box (the line drawing
// places the picture with it in the area inside the margin).
TEST(image_framing_placement_is_where_the_canvas_holds_the_picture) {
    GrayImage src;
    REQUIRE(src.create(200, 100, 0));   // black: every pixel of the picture shows
    ConversionSettings s;
    for (double aspect : {1.4, 2.0, 1.0, 1.4914}) {
        GrayImage out;
        REQUIRE_OK(frameImage(src, s, aspect, kLimits, out));
        const FramePlacement p = framePlacement(src.width(), src.height(), s, aspect, kLimits);
        CHECK_EQ(p.canvasW, out.width());
        CHECK_EQ(p.canvasH, out.height());
        int x0 = out.width(), y0 = out.height(), x1 = -1, y1 = -1;
        for (int y = 0; y < out.height(); y++)
            for (int x = 0; x < out.width(); x++)
                if (out.at(x, y) < 128) {
                    x0 = std::min(x0, x);
                    y0 = std::min(y0, y);
                    x1 = std::max(x1, x);
                    y1 = std::max(y1, y);
                }
        CHECK_EQ(x0, p.x);
        CHECK_EQ(y0, p.y);
        CHECK_EQ(x1 + 1, p.x + p.w);
        CHECK_EQ(y1 + 1, p.y + p.h);
    }
    // In a box: fitted whole and unrounded, a zoom above 100 % clipped to it.
    FrameFit f = fitFrame(200, 100, s, 519, 348);
    CHECK(std::fabs(f.w - 519) < 1e-9);
    CHECK(std::fabs(f.h - 259.5) < 1e-9);
    s.set(Param::Scale, 200);
    f = fitFrame(200, 100, s, 519, 348);
    CHECK(std::fabs(f.w - 519) < 1e-9);
    CHECK(std::fabs(f.h - 348) < 1e-9);
    CHECK(std::fabs(f.rw - 100) < 1e-9);   // the middle half of the width shows
    CHECK(std::fabs(f.rx - 50) < 1e-9);
    // Rotated a quarter turn: the view is 100 x 200.
    s = ConversionSettings();
    s.set(Param::Rotation, 1);
    f = fitFrame(200, 100, s, 519, 348);
    CHECK(std::fabs(f.w - 174) < 1e-9);
    CHECK(std::fabs(f.h - 348) < 1e-9);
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
        // grayscale and the line drawing (made from it by the pipeline) are tone only
        if (static_cast<Algorithm>(a) != Algorithm::Grayscale && static_cast<Algorithm>(a) != Algorithm::LineDrawing) CHECK(c1.hasMask());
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
    CHECK_EQ(presets.size(), static_cast<size_t>(10));
    CHECK_EQ(presets.front().name, std::string("Lines"));             // the default since settings version 2 (ADR-000215)
    CHECK(presets.front().algorithm() == Algorithm::LineDrawing);
    for (const char* name : {"Lines", "Photograph", "Portrait", "Landscape", "High Contrast", "Fine Detail", "Line Art", "Logo", "Halftone Portrait", "Crosshatched Sketch"})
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

namespace {
// ---- files for the decode budget (REQ-CHAT-20261205-018 step 2.3) --------------
// PNG variants stb_image_write cannot make (interlaced, 16-bit, palette,
// tRNS, 1-bit), written here: filter 0 rows, compressed with
// stbi_zlib_compress, CRCs from core/common/util.
void put32(std::string& o, uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) o += static_cast<char>((v >> s) & 255);
}
void pngChunk(std::string& o, const char* type, const std::string& data) {
    put32(o, static_cast<uint32_t>(data.size()));
    std::string body = std::string(type, 4) + data;
    o += body;
    put32(o, crc32(body.data(), body.size()));
}
std::string makePng(int w, int h, int depth, int color, bool interlace, bool trns = false) {
    const int channels = color == 0 ? 1 : color == 2 ? 3 : color == 3 ? 1 : color == 4 ? 2 : 4;
    const unsigned maxv = depth == 16 ? 65535u : (1u << depth) - 1u;
    auto sample = [&](int x, int y, int c) -> unsigned { return (static_cast<unsigned>(x * 7 + y * 13 + c * 29) * 2654435761u >> 8) % (maxv + 1); };
    std::string raw;
    auto rows = [&](int x0, int y0, int dx, int dy) {
        for (int y = y0; y < h; y += dy) {
            raw += '\0';
            unsigned acc = 0;
            int bits = 0;
            for (int x = x0; x < w; x += dx)
                for (int c = 0; c < channels; c++) {
                    const unsigned v = sample(x, y, c);
                    if (depth == 16) {
                        raw += static_cast<char>(v >> 8);
                        raw += static_cast<char>(v & 255);
                    } else if (depth == 8) {
                        raw += static_cast<char>(v);
                    } else {
                        acc = (acc << depth) | v;
                        bits += depth;
                        if (bits == 8) {
                            raw += static_cast<char>(acc);
                            acc = 0;
                            bits = 0;
                        }
                    }
                }
            if (bits) raw += static_cast<char>(acc << (8 - bits));
        }
    };
    if (interlace) {
        static const int xo[7] = {0, 4, 0, 2, 0, 1, 0}, yo[7] = {0, 0, 4, 0, 2, 0, 1}, xs[7] = {8, 8, 4, 4, 2, 2, 1}, ys[7] = {8, 8, 8, 4, 4, 2, 2};
        for (int p = 0; p < 7; p++)
            if (xo[p] < w && yo[p] < h) rows(xo[p], yo[p], xs[p], ys[p]);
    } else {
        rows(0, 0, 1, 1);
    }
    int zlen = 0;
    unsigned char* z = stbi_zlib_compress(reinterpret_cast<unsigned char*>(&raw[0]), static_cast<int>(raw.size()), &zlen, 8);
    std::string out("\x89PNG\r\n\x1a\n", 8), ihdr;
    put32(ihdr, static_cast<uint32_t>(w));
    put32(ihdr, static_cast<uint32_t>(h));
    ihdr += static_cast<char>(depth);
    ihdr += static_cast<char>(color);
    ihdr += std::string(2, '\0');
    ihdr += static_cast<char>(interlace ? 1 : 0);
    pngChunk(out, "IHDR", ihdr);
    if (color == 3) {
        std::string plte;
        for (unsigned i = 0; i <= maxv; i++) plte += std::string{static_cast<char>(i * 3), static_cast<char>(255 - i), static_cast<char>(i * 7)};
        pngChunk(out, "PLTE", plte);
    }
    if (trns) pngChunk(out, "tRNS", color == 3 ? std::string(4, '\x80') : color == 0 ? std::string("\0\x05", 2) : std::string("\0\x05\0\x06\0\x07", 6));
    // Split over chunks of 4 KB, as encoders do, so the decoder's IDAT buffer grows.
    for (int off = 0; off < zlen; off += 4096)
        pngChunk(out, "IDAT", std::string(reinterpret_cast<char*>(z) + off, static_cast<size_t>(std::min(4096, zlen - off))));
    free(z);
    pngChunk(out, "IEND", "");
    return out;
}
std::string colorBmp(int w, int h, int comp) {
    std::string out;
    const std::vector<uint8_t> px = colorPixels(w, h, comp);
    stbi_write_bmp_to_func(appendBytes, &out, w, h, comp, px.data());
    return out;
}
// A progressive JPEG with EXIF orientation 6 (turned on decode): 48x32,
// synthetic, made with Pillow 12.1 (stb_image_write writes baseline only):
//   img = Image.new("RGB", (48, 32)); px[x, y] = ((x*5)&255, (y*7)&255, ((x+y)*3)&255)
//   exif = Image.Exif(); exif[0x0112] = 6
//   img.save(f, "JPEG", quality=60, progressive=True, exif=exif.tobytes())
const uint8_t kProgressiveJpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    0xff, 0xe1, 0x00, 0x22, 0x45, 0x78, 0x69, 0x66, 0x00, 0x00, 0x4d, 0x4d, 0x00, 0x2a, 0x00, 0x00, 0x00, 0x08, 0x00, 0x01,
    0x01, 0x12, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43,
    0x00, 0x0d, 0x09, 0x0a, 0x0b, 0x0a, 0x08, 0x0d, 0x0b, 0x0a, 0x0b, 0x0e, 0x0e, 0x0d, 0x0f, 0x13, 0x20, 0x15, 0x13, 0x12,
    0x12, 0x13, 0x27, 0x1c, 0x1e, 0x17, 0x20, 0x2e, 0x29, 0x31, 0x30, 0x2e, 0x29, 0x2d, 0x2c, 0x33, 0x3a, 0x4a, 0x3e, 0x33,
    0x36, 0x46, 0x37, 0x2c, 0x2d, 0x40, 0x57, 0x41, 0x46, 0x4c, 0x4e, 0x52, 0x53, 0x52, 0x32, 0x3e, 0x5a, 0x61, 0x5a, 0x50,
    0x60, 0x4a, 0x51, 0x52, 0x4f, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x0e, 0x0e, 0x0e, 0x13, 0x11, 0x13, 0x26, 0x15, 0x15, 0x26,
    0x4f, 0x35, 0x2d, 0x35, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f,
    0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f,
    0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0x4f, 0xff, 0xc2, 0x00, 0x11, 0x08, 0x00,
    0x20, 0x00, 0x30, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xff, 0xc4, 0x00, 0x16, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x04, 0x06, 0xff, 0xc4, 0x00,
    0x17, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04,
    0x01, 0x06, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x10, 0x03, 0x10, 0x00, 0x00, 0x01, 0xcf, 0x2b, 0x2e, 0x10,
    0x56, 0x57, 0x50, 0x2b, 0x2b, 0xaa, 0x35, 0x65, 0x9b, 0x9c, 0x05, 0x65, 0x75, 0x82, 0xb2, 0xba, 0xbf, 0xff, 0xc4, 0x00,
    0x16, 0x10, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x05, 0x02, 0x52, 0x29, 0x14, 0x8a, 0x45, 0x22, 0x91, 0x48, 0xa4,
    0x52, 0x29, 0x14, 0x8a, 0x45, 0x22, 0x91, 0x48, 0xa4, 0x52, 0x29, 0x14, 0x8a, 0x45, 0x22, 0x91, 0x48, 0xa4, 0xff, 0xc4,
    0x00, 0x16, 0x11, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x03, 0xff, 0xda, 0x00, 0x08, 0x01, 0x03, 0x01, 0x01, 0x3f, 0x01, 0x4a, 0x09, 0x41, 0x28, 0x25, 0x04, 0xa0, 0x94,
    0x3f, 0xff, 0xc4, 0x00, 0x15, 0x11, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x00, 0xff, 0xda, 0x00, 0x08, 0x01, 0x02, 0x01, 0x01, 0x3f, 0x01, 0x18, 0x61, 0x86, 0x18, 0x6f, 0xff,
    0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x40, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x06, 0x3f, 0x02, 0x47, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01,
    0x00, 0x01, 0x3f, 0x21, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x10, 0xaa, 0xba, 0xe9, 0xa2, 0x8f, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0xff, 0xda, 0x00, 0x08, 0x01, 0x03, 0x01, 0x01,
    0x3f, 0x10, 0x40, 0x01, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0xff, 0xda, 0x00, 0x08, 0x01, 0x02, 0x01, 0x01, 0x3f, 0x10, 0x40, 0x01, 0xff, 0xc4,
    0x00, 0x15, 0x10, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x61, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x3f, 0x10, 0x82, 0x08, 0x20, 0x82, 0x08, 0x20, 0x82, 0x08, 0x20,
    0x82, 0x08, 0x20, 0x82, 0x08, 0x20, 0x82, 0x08, 0x20, 0xff, 0xd9,
};

std::vector<DecodeCase> budgetCases() {
    std::vector<DecodeCase> c = deviceDecodeCases();
    c.push_back({"interlaced grey PNG 160x160", makePng(160, 160, 8, 0, true), 0});
    c.push_back({"interlaced RGB PNG 160x120", makePng(160, 120, 8, 2, true), 0});
    c.push_back({"16-bit RGB PNG 120x90", makePng(120, 90, 16, 2, false), 0});
    c.push_back({"16-bit grey PNG 100x100", makePng(100, 100, 16, 0, false), 0});
    c.push_back({"palette PNG 160x160", makePng(160, 160, 8, 3, false), 0});
    c.push_back({"palette PNG 160x160 with tRNS", makePng(160, 160, 8, 3, false, true), 0});
    c.push_back({"grey PNG 160x160 with tRNS", makePng(160, 160, 8, 0, false, true), 0});
    c.push_back({"RGB PNG 120x120 with tRNS", makePng(120, 120, 8, 2, false, true), 0});
    c.push_back({"1-bit grey PNG 160x160", makePng(160, 160, 1, 0, false), 0});
    c.push_back({"grey+alpha PNG 160x160", makePng(160, 160, 8, 4, false), 0});
    c.push_back({"interlaced RGBA PNG 100x100", makePng(100, 100, 8, 6, true), 0});
    c.push_back({"progressive JPEG 48x32, EXIF 6", std::string(reinterpret_cast<const char*>(kProgressiveJpeg), sizeof kProgressiveJpeg), 0});
    c.push_back({"24-bit BMP 160x120", colorBmp(160, 120, 3), 0});
    c.push_back({"32-bit BMP 120x120", colorBmp(120, 120, 4), 0});
    return c;
}

struct FakeHeap {
    size_t freeBytes = 0, largest = 0;
    bool known = true;
    static bool read(void* ctx, size_t& f, size_t& l) {
        const FakeHeap* h = static_cast<const FakeHeap*>(ctx);
        f = h->freeBytes;
        l = h->largest;
        return h->known;
    }
};
}  // namespace

// The estimate replays stb_image's allocations from the header; it must never
// be below what a decode really takes (malloc counted), nor far above it.
TEST(image_decode_memory_estimate_covers_what_the_decode_takes) {
    const ResourceLimits dev = ResourceLimits::embedded();
    for (const DecodeCase& c : budgetCases()) {
        const uint8_t* d = reinterpret_cast<const uint8_t*>(c.file.data());
        const DecodeMemory est = estimateDecodeMemory(d, c.file.size());
        GrayImage out;
        ImageInfo info;
        size_t used = 0, largest = 0;
        Status st;
        {
            HeapBudget budget(4u * 1024u * 1024u);
            st = decodeImage(d, c.file.size(), dev, out, &info);
            used = budget.used();
            largest = heapLargestBlock();
        }
        if (getenv("SOT_MEMLAB"))
            printf("LAB estimate %-36s peak %7zu B, estimate %7zu B (%+5.1f %%); largest %6zu B, estimate %6zu B\n", c.name, used, est.peakBytes,
                   used ? 100.0 * (static_cast<double>(est.peakBytes) - static_cast<double>(used)) / static_cast<double>(used) : 0.0, largest,
                   est.largestBlock);
        if (!st.ok()) fail(__FILE__, __LINE__, std::string(c.name) + ": " + st.message);
        if (!heapCountsMalloc()) continue;
        if (est.peakBytes < used) fail(__FILE__, __LINE__, std::string(c.name) + ": estimate " + std::to_string(est.peakBytes) + " < " + std::to_string(used));
        CHECK(est.peakBytes <= used + used / 4 + 1024);   // not far above (realloc counted as old + new)
        CHECK(est.largestBlock >= largest);
        CHECK(est.largestBlock <= largest * 2 + 64);
    }
    CHECK_EQ(estimateDecodeMemory(nullptr, 0).peakBytes, 0u);
    const std::string junk = "\x89PNG\r\n\x1a\n" + std::string(40, 'x');
    CHECK_EQ(estimateDecodeMemory(reinterpret_cast<const uint8_t*>(junk.data()), junk.size()).peakBytes, 0u);
}

// With the heap known (the device), a decode that does not fit is refused
// before stb_image allocates anything, with the figures; one that fits runs.
TEST(image_decode_is_refused_before_allocating_when_the_heap_is_short) {
    const std::string file = colorPng(160, 160, 3, colorPixels(160, 160, 3));   // about 155 KB to decode
    const uint8_t* d = reinterpret_cast<const uint8_t*>(file.data());
    const DecodeMemory need = estimateDecodeMemory(d, file.size());
    REQUIRE(need.peakBytes > 150u * 1024u);
    FakeHeap heap;
    ResourceLimits lim = ResourceLimits::embedded();
    lim.heapNow = &FakeHeap::read;
    lim.heapNowCtx = &heap;
    REQUIRE(lim.decodeReserveBytes > 0u);
    struct Try {
        size_t freeBytes, largest;
        bool known, fits;
    };
    const Try tries[] = {
        {need.peakBytes + lim.decodeReserveBytes, need.largestBlock, true, true},          // just enough
        {need.peakBytes + lim.decodeReserveBytes - 1, need.largestBlock, true, false},     // a byte short of the reserve
        {4u * 1024u * 1024u, need.largestBlock - 1, true, false},                          // free, but no block large enough
        {100u * 1024u, 90u * 1024u, true, false},                                          // as with the access point on
        {0, 0, false, true},                                                               // heap unknown: not checked
    };
    for (const Try& t : tries) {
        heap.freeBytes = t.freeBytes;
        heap.largest = t.largest;
        heap.known = t.known;
        GrayImage out;
        Status st;
        size_t used = 0;
        {
            HeapBudget budget(4u * 1024u * 1024u);
            st = decodeImage(d, file.size(), lim, out);
            used = budget.used();
        }
        CHECK_EQ(st.ok(), t.fits);
        if (t.fits) {
            CHECK_EQ(out.width(), 160);
            continue;
        }
        CHECK(st.code == ErrorCode::OutOfMemory);
        CHECK(st.message.find("needs about") != std::string::npos);
        CHECK(st.message.find(std::to_string((need.peakBytes + 1023) / 1024) + " KB") != std::string::npos);
        if (heapCountsMalloc()) CHECK(used < 1024u);   // refused before stb_image allocated anything
    }
    // A picture small enough decodes with what is free with the access point on.
    heap.freeBytes = 100u * 1024u;
    heap.largest = 90u * 1024u;
    heap.known = true;
    GrayImage small;
    const std::string grey = encodePng(photoImage(160, 114));
    CHECK_OK(decodeImage(reinterpret_cast<const uint8_t*>(grey.data()), grey.size(), lim, small));
}
