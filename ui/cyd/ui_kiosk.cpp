// Sketch-O-Tron touchscreen UI — simple (kiosk) mode: Picture, Style, Draw
// (SOT-UI-010..015, docs/ux/KIOSK_UX_AUDIT_SPEC.md, ADR-000207).
//
// A second presentation of the same Application. Every action below is an
// Application operation the full interface (or the browser) also uses:
// selectArtwork, setWorkingSettings, startProcessing, cancelProcessing, jog,
// setOrigin, goToOrigin, saveJob, startDrawing, pauseDrawing, resumeDrawing,
// stopDrawing, clearJob, loadJob, setNetworkEnabled, useGalleryPicture; readiness is
// Application::startBlocker(). The looks are data (core/image/looks.h). The
// kiosk keeps presentation state only: the picture shown, a look chosen
// while a preview is still being prepared, and the user's "erased" answer.
//
// Layout (screen coordinates): a 28 px stage strip; the unlock gear's 48 x 46
// touch area at the top right; every other target at least 46 px tall and
// 4 px from its neighbours; primary actions 154 x 48 at the bottom right.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "common/util.h"
#include "configuration/settings.h"   // wifiJoinText: the join code of the phone screen
#include "image/looks.h"
#include "src/libs/qrcode/qrcodegen.h"   // LVGL's QR encoder (LV_USE_QRCODE): the version a text needs
#include "ui.h"

namespace sot {

using namespace theme;

namespace {
const int kW = 320, kH = 240, kStrip = 28;
const int kGearX = 268, kGearW = 48, kGearH = 46;
const int kPrevX = 4, kPrevY = 32, kPrevW = 192, kPrevH = 137, kPrevScale = 114;   // the 168 x 120 preview, scaled
const int kColX = 200, kColW = 116, kRow1 = 50, kRow2 = 100, kRowH = 46;
const int kBarY = 190, kBtnH = 46, kPrimX = 162, kPrimW = 154, kPrimH = 48, kHalfW = 75;
// Gallery tiles start below the gear: pictures 2 x 2 (154 x 64), categories 3 x 2 (100 x 64).
const int kTileH = 64, kTileY[2] = {52, 120}, kPicW = 154, kPicX[2] = {4, 162}, kCatW = 100, kCatX[3] = {4, 110, 216};
const int kJogUnits = 10, kJogSpeed = 60;
const uint32_t kGearColor = 0x5E636B;

lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

void flat(lv_obj_t* o, uint32_t bg) {
    lv_obj_set_style_bg_color(o, col(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
}

std::string aboutTime(double seconds) {
    const int min = std::max(1, static_cast<int>(std::ceil(seconds / 60.0)));
    char buf[40];
    if (min < 60) snprintf(buf, sizeof(buf), "about %d min", min);
    else snprintf(buf, sizeof(buf), "about %d h %d min", min / 60, min % 60);
    return buf;
}

uint32_t difficultyColor(Difficulty d) { return d == Difficulty::Easy ? kOk : d == Difficulty::Medium ? kWarn : kAccent; }

// A wrapped, height-limited text block.
lv_obj_t* textBlock(lv_obj_t* parent, const std::string& text, int x, int y, int w, int h, const lv_font_t* font, uint32_t color) {
    lv_obj_t* l = uiNew(lv_label_create, parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, h);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, col(color), 0);
    lv_label_set_text(l, text.c_str());
    return l;
}

// The font of a name or an address in a column `width` px wide: 16 px where
// the text fits, else 14 px (a simulator's address with its port beside the
// larger join code). A text too long for that too ends in dots.
const lv_font_t* valueFont(const std::string& text, int width) {
    return lv_text_get_width(text.c_str(), static_cast<uint32_t>(text.size()), &lv_font_montserrat_16, 0) <= width ? &lv_font_montserrat_16
                                                                                                                   : &lv_font_montserrat_14;
}

// A QR code of `text` (SOT-UI-011, REQ-CHAT-20261205-004, -20261206-005)
// whose light square ends at `right` and starts at `y`, at most `maxSide`
// px: LVGL's qrcode widget, black modules on white inside a quiet zone. The
// modules are 3 px and the quiet zone 4 modules wide where that fits; a
// larger code keeps its 3 px modules with a quiet zone of 3 or 2 modules,
// and only then has modules of 2 px (quiet zone 4). The widget is sized to
// the smallest version that holds the text, so it never picks a larger one:
//   up to 26 characters (every address)         version 2   99 x 99 px
//   up to 42 (the join text of the default
//   name, of any name of 9 to 24 characters)    version 3  111 x 111 px
//   up to 62 (a name of up to 44 characters,
//   its backslashes counted)                    version 4  117 x 117 px (quiet zone 3)
//   up to 82, the longest join text             version 5   90 x 90 px (2 px modules)
// Its pixels are one bit each in LVGL's pool (version 3: 87 x 87 px, 965
// bytes) and go with the widget when the screen is rebuilt or left: there
// is one code at a time, and nothing of it on the system heap. Returns the
// square's left edge, or -1 (nothing shown) when the text does not fit or
// cannot be encoded.
int qrCode(lv_obj_t* parent, const std::string& text, int right, int y, int maxSide) {
    const int version = qrcodegen_getMinFitVersion(qrcodegen_Ecc_MEDIUM, text.size());
    if (version <= 0) return -1;
    const int modules = qrcodegen_version2size(version);
    int px = 3, quiet = 4;
    while (quiet > 2 && (modules + 2 * quiet) * px > maxSide) quiet--;
    if ((modules + 2 * quiet) * px > maxSide) {
        px = 2;
        quiet = 4;
    }
    const int side = (modules + 2 * quiet) * px;
    if (side > maxSide) return -1;
    lv_obj_t* square = uiNew(lv_obj_create, parent);
    flat(square, 0xFFFFFF);
    lv_obj_set_pos(square, right - side, y);
    lv_obj_set_size(square, side, side);
    // The widget starts with a buffer of its default size (140 px: 2,528
    // bytes), exchanged below for the code's own.
    lv_obj_t* qr = uiNew(lv_qrcode_create, square, 2700);
    lv_qrcode_set_size(qr, modules * px);
    lv_qrcode_set_dark_color(qr, lv_color_black());
    lv_qrcode_set_light_color(qr, lv_color_white());
    lv_obj_set_pos(qr, quiet * px, quiet * px);
    if (lv_qrcode_update(qr, text.data(), static_cast<uint32_t>(text.size())) != LV_RESULT_OK) {
        lv_obj_delete(square);
        return -1;
    }
    return right - side;
}
}  // namespace

bool Ui::isKiosk(Screen s) { return s >= Screen::KioskPicture && s <= Screen::KioskDrawing; }

Screen Ui::kioskHome() const {
    // A drawing in progress, or one that was interrupted by a restart, is shown first.
    if (app_.drawingActive() || app_.jobState() == JobState::Interrupted) return Screen::KioskDrawing;
    return Screen::KioskPicture;
}

bool Ui::estimateReliable() const {
    const MachineProfile& m = app_.settings().machine;
    return m.simulated() || m.calibrated;   // uncalibrated real motors: no time is shown
}

lv_obj_t* Ui::kioskBody() {
    body_ = uiNew(lv_obj_create, root_);
    flat(body_, kBg);
    lv_obj_set_pos(body_, 0, 0);
    lv_obj_set_size(body_, kW, kH);
    return body_;
}

lv_obj_t* Ui::kioskButton(lv_obj_t* parent, const char* text, int x, int y, int w, int h, Fn fn, int kind, const lv_font_t* font) {
    lv_obj_t* b = button(parent, text, x, y, w, h, std::move(fn), kind);
    lv_obj_t* l = lv_obj_get_child(b, 0);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_height(l, lv_font_get_line_height(font));
    lv_obj_center(l);
    if (kind == 1) lv_obj_add_flag(b, LV_OBJ_FLAG_USER_1);   // primary (checked by the touch-target test)
    return b;
}

// Caption above, value below. With fn: a button (tap cycles or acts); without: information only.
lv_obj_t* Ui::kioskTile(lv_obj_t* parent, int x, int y, int w, int h, const std::string& caption, const std::string& value, uint32_t valueColor,
                        Fn fn) {
    lv_obj_t* t;
    if (fn) {
        t = button(parent, "", x, y, w, h, std::move(fn), 0);
        lv_obj_clean(t);
        lv_obj_set_style_pad_all(t, 0, 0);
    } else {
        t = panel(parent, x, y, w, h);
        lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);
    }
    label(t, caption, 8, 4, w - 14, &lv_font_montserrat_12, kMuted);
    label(t, value, 8, 21, w - (fn ? 26 : 14), &lv_font_montserrat_16, valueColor ? valueColor : kText);
    if (fn) label(t, LV_SYMBOL_RIGHT, w - 18, 24, 0, &lv_font_montserrat_12, kAccent);
    return t;
}

void Ui::kioskStrip(int stage) {
    lv_obj_t* bar = uiNew(lv_obj_create, root_);
    flat(bar, kPanel);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, kW, kStrip);
    if (stage < 0) {
        label(bar, "Drawing", 8, 5, 200, &lv_font_montserrat_16, kAccent);
    } else {
        static const char* names[3] = {"Picture", "Style", "Draw"};
        for (int i = 0; i < 3; i++) {
            const bool done = i < stage, active = i == stage;
            const std::string text = (done ? std::string(LV_SYMBOL_OK) : std::to_string(i + 1)) + " " + names[i];
            label(bar, text, 8 + i * 82, 6, 78, &lv_font_montserrat_14, active ? kAccent : done ? kOk : kMuted);
            if (active) {
                lv_obj_t* u = uiNew(lv_obj_create, bar);
                flat(u, kAccent);
                lv_obj_set_pos(u, 8 + i * 82, 24);
                lv_obj_set_size(u, 62, 3);
            }
        }
    }
    if (app_.networkStatus().active) label(bar, LV_SYMBOL_WIFI, 244, 6, 0, &lv_font_montserrat_14, kAccent);

    // The unlock gear: a 48 x 46 touch area with a small dim icon. Held for
    // kUnlockHoldMs it asks to confirm; a short tap does nothing.
    lv_obj_t* gear = uiNew(lv_button_create, root_);
    lv_obj_set_pos(gear, kGearX, 0);
    lv_obj_set_size(gear, kGearW, kGearH);
    lv_obj_set_style_bg_opa(gear, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(gear, LV_OPA_TRANSP, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(gear, 0, 0);
    lv_obj_set_style_border_width(gear, 0, 0);
    lv_obj_set_style_pad_all(gear, 0, 0);
    lv_obj_t* icon = uiNew(lv_label_create, gear);
    lv_label_set_text(icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(icon, col(kGearColor), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 5);
    onEvent(gear, LV_EVENT_PRESSED, [this] {
        gearPressMs_ = app_.nowMs();
        gearFired_ = false;
    });
    onEvent(gear, LV_EVENT_PRESSING, [this, icon] {
        const uint64_t held = app_.nowMs() - gearPressMs_;
        lv_obj_set_style_text_color(icon, col(held > 400 ? kAccent : kGearColor), 0);
        if (gearFired_ || held < kUnlockHoldMs) return;
        gearFired_ = true;
        confirm("Open full mode?", "Every tool and setting of the full interface opens. Its Simple mode button comes back here.", "Open",
                [this] { go(app_.drawingActive() ? Screen::Drawing : Screen::Main); });
    });
    onEvent(gear, LV_EVENT_RELEASED, [icon] { lv_obj_set_style_text_color(icon, col(kGearColor), 0); });
    onEvent(gear, LV_EVENT_PRESS_LOST, [icon] { lv_obj_set_style_text_color(icon, col(kGearColor), 0); });
}

void Ui::kioskShowPreview(lv_obj_t* holder) {
    if (preview_.empty()) {
        // Asked for only where the heap has its room (pictureRoom()): made
        // while a conversion holds the memory it was refused, once for every
        // time the screen was built (the board: two refusals of 20,160 bytes
        // on the way from the gallery to the Style screen).
        if (app_.pictureRoom() < 168u * 120u || !preview_.create(168, 120, 0xC9)) return;
        memset(preview_.data(), 0xC9, preview_.size());
    }
    // While a new preview is being prepared the previous one stays visible.
    if (!app_.processing() && kioskWantLook_ < 0) {
        const int saved = previewMode_;
        previewMode_ = 2;   // the planned path, the drawing itself
        updatePreview();
        previewMode_ = saved;
    }
    previewImg_ = grayImage(holder, &preview_, &previewDsc_, 0, 0, kPrevScale);
    lv_obj_remove_flag(previewImg_, LV_OBJ_FLAG_CLICKABLE);
}

void Ui::kioskSetLook(int look, const int choice[3]) {
    kioskWantLook_ = look;
    for (int i = 0; i < 3; i++) kioskWantChoice_[i] = choice[i];
    kioskProblem_.clear();
    if (app_.processing()) app_.cancelProcessing();   // the newer choice wins; applied when it has stopped
    kioskApplyPending();
    rebuild();
}

void Ui::kioskApplyPending() {
    if (kioskWantLook_ < 0 || app_.processing()) return;
    const int look = kioskWantLook_;
    kioskWantLook_ = -1;
    const ArtworkMeta* art = app_.library().find(app_.workspace().artworkId);
    const ConversionSettings s = applyLook(looks()[static_cast<size_t>(look)], app_.workspace().settings, kioskWantChoice_, art && art->isVector());
    Status st = app_.setWorkingSettings(s);
    if (st.ok() && !app_.workspace().hasPath) st = app_.startProcessing(true);   // unchanged settings: nothing to redo
    if (!st.ok()) kioskProblem_ = st.message;
    wasProcessing_ = app_.processing();
}

// The Picture screen's picture waits this long after a conversion ends or
// the Wi-Fi is switched on or off before it is read from the store: the
// conversion's task gives its stack back meanwhile. (Its buffer is made
// again at once when the Wi-Fi goes off: kioskPictureBuffer().)
const uint64_t kPictureSettleMs = 2000;
// The Picture screen's buffer is the preview's (kioskShowPreview), filled
// with the frame's "magic screen" grey around the picture.
const int kPicBufW = 168, kPicBufH = 120;
const uint8_t kPicFill = 0xC9;

bool Ui::kioskPictureAllowed() {
    const uint64_t now = app_.nowMs();
    const bool net = app_.networkStatus().active;
    const bool busy = app_.processing();
    if (net != lastNetActive_ || busy) heapQuietAt_ = now + kPictureSettleMs;
    lastNetActive_ = net;
    return !net && !busy && now >= heapQuietAt_;
}

// The Picture screen's buffer, made again on the first tick after the
// Wi-Fi went off (the picture is read into it later, kioskPictureAllowed):
// the radio's buffers are given back when it stops, and the buffer then
// takes the place it had before the Wi-Fi was on, before anything else
// (the memory card's buffers for the picture's read, a conversion, an
// upload) can take it. Made two seconds later, with the picture, it was
// placed after the card's buffers, inside the block a line drawing needs:
// on the board the Lines after the Wi-Fi went off read its picture at 129 x
// 86 px (44e3399, tmp/memtest/quick-44e3399.log).
void Ui::kioskPictureBuffer() {
    if (app_.networkStatus().active) {
        kioskBufTried_ = false;
        return;
    }
    if (!preview_.empty() || kioskBufTried_ || app_.processing()) return;
    kioskBufTried_ = true;
    if (app_.pictureRoom() >= static_cast<size_t>(kPicBufW) * kPicBufH) preview_.create(kPicBufW, kPicBufH, kPicFill);
}

void Ui::kioskLeavePhone() {
    if (!kioskPhoneActive_) return;
    kioskPhoneActive_ = false;
    kioskReceived_.clear();
    if (app_.networkStatus().active) app_.setNetworkEnabled(false);
}

// ---- 1: Picture --------------------------------------------------------------------------------

void Ui::buildKioskPicture() {
    lv_obj_t* c = kioskBody();
    kioskStrip(0);
    const auto list = app_.library().filtered(ArtworkFilter::All);   // newest first
    const bool phone = app_.networkStatus().supported;
    if (list.empty()) {
        label(c, "No pictures yet", 16, 60, 288, &lv_font_montserrat_20, kText);
        textBlock(c, phone ? "Choose one from the gallery, send one from your phone, or add pictures in full mode (hold the gear)."
                           : "Choose one from the gallery, or add pictures in full mode: hold the gear at the top right.",
                  16, 92, 288, 64, &lv_font_montserrat_14, kMuted);
        if (phone) kioskButton(c, LV_SYMBOL_WIFI " From phone", kPrimX, kBarY, kPrimW, kPrimH, [this] { go(Screen::KioskPhone); }, 1, &lv_font_montserrat_16);
        kioskButton(c, LV_SYMBOL_IMAGE " Gallery", 4, kBarY, kPrimW, kBtnH, [this] { openGallery(); }, 0, &lv_font_montserrat_16);
        return;
    }
    const int n = static_cast<int>(list.size());
    const std::string selected = app_.workspace().artworkId;
    if (kioskIndex_ < 0 || kioskIndex_ >= n) {
        kioskIndex_ = 0;
        for (int i = 0; i < n; i++)
            if (list[static_cast<size_t>(i)]->id == selected) kioskIndex_ = i;
    }
    const ArtworkMeta* m = list[static_cast<size_t>(kioskIndex_)];
    const std::string id = m->id;
    const bool chosen = id == selected;
    auto previous = [this, n] { kioskIndex_ = (kioskIndex_ + n - 1) % n; rebuild(); };
    auto next = [this, n] { kioskIndex_ = (kioskIndex_ + 1) % n; rebuild(); };
    kioskButton(c, LV_SYMBOL_LEFT, 4, 50, 60, 116, previous, 0, &lv_font_montserrat_28);
    kioskButton(c, LV_SYMBOL_RIGHT, 256, 50, 60, 116, next, 0, &lv_font_montserrat_28);
    // The picture: tapping it shows the next one; it never chooses or starts anything.
    lv_obj_t* frame = button(c, "", 68, 32, 184, 134, next, 3);
    lv_obj_clean(frame);
    lv_obj_set_style_pad_all(frame, 0, 0);
    lv_obj_set_style_radius(frame, 4, 0);
    lv_obj_set_style_bg_color(frame, col(kScreen), 0);
    lv_obj_set_style_border_width(frame, 3, 0);
    lv_obj_set_style_border_color(frame, col(chosen ? kAccent : kPanelHi), 0);
    // The stored picture (160 px), not the 64 x 48 thumbnail, in the Style
    // screen's preview buffer (168 x 120): one block, allocated once and kept
    // while the kiosk's screens show it, instead of the picture's own 25 KB
    // block, which landed wherever the heap had room at that moment (in the
    // middle of the block a conversion needs; tmp/memtest/apmap-3d4bf56.log).
    // It is read, and the buffer made, only while the heap is quiet
    // (kioskPictureAllowed); until then the thumbnail stands in, the store's
    // cached one: nothing is read from the store meanwhile. While the Wi-Fi
    // is on the buffer is given up (the radio and a conversion with it on
    // need the room) and the picture's thumbnail, made from it, stands in.
    if (kioskPicId_ != id) kioskPicId_.clear();
    if (kioskThumbId_ != id) {
        kioskThumb_.clear();
        kioskThumbId_.clear();
    }
    if (app_.networkStatus().active && !preview_.empty()) {
        if (!kioskPicId_.empty() && kioskThumb_.empty() && makeThumbnail(preview_, kioskThumb_).ok()) kioskThumbId_ = id;
        preview_.clear();
        kioskPicId_.clear();
    }
    const bool allowed = kioskPictureAllowed();
    if (kioskPicId_.empty() && allowed) {
        if (preview_.empty() && app_.pictureRoom() >= static_cast<size_t>(kPicBufW) * kPicBufH) preview_.create(kPicBufW, kPicBufH, kPicFill);
        if (!preview_.empty() && app_.library().loadImageInto(id, preview_, kPicFill).ok()) kioskPicId_ = id;
        else if (!preview_.empty()) memset(preview_.data(), kPicFill, preview_.size());   // a part of it is not shown
    }
    if (!kioskPicId_.empty()) {
        kioskThumb_.clear();
        kioskThumbId_.clear();
    } else if (kioskThumb_.empty() && (allowed ? app_.library().loadThumb(id, kioskThumb_).ok() : app_.library().cachedThumb(id, kioskThumb_))) {
        kioskThumbId_ = id;
    }
    kioskPicWaiting_ = kioskPicId_.empty() && !allowed;   // a picture that could not be read is not tried again until the next rebuild
    GrayImage* shown = !kioskPicId_.empty() ? &preview_ : !kioskThumb_.empty() ? &kioskThumb_ : nullptr;
    if (shown) {
        lv_image_dsc_t* dsc = &previewDsc_;
        if (shown != &preview_) {
            dscs_.emplace_back(new lv_image_dsc_t());
            dsc = dscs_.back().get();
        }
        const int scale = std::min(178 * 100 / shown->width(), 128 * 100 / shown->height());
        const int w = shown->width() * scale / 100, h = shown->height() * scale / 100;
        lv_obj_t* im = grayImage(frame, shown, dsc, (178 - w) / 2, (128 - h) / 2, scale);
        lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
        if (shown == &preview_) previewImg_ = im;
    }
    if (chosen) {
        lv_obj_t* badge = uiNew(lv_obj_create, frame);
        flat(badge, kAccent);
        lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_pos(badge, 150, 4);
        lv_obj_set_size(badge, 24, 24);
        lv_obj_t* tick = label(badge, LV_SYMBOL_OK, 0, 0, 0, &lv_font_montserrat_14, 0x1A1205);
        lv_obj_center(tick);
    }
    if (!kioskProblem_.empty()) {
        label(c, kioskProblem_, 4, 170, 248, &lv_font_montserrat_12, kWarn);
    } else {
        lv_obj_t* name = label(c, m->name, 68, 168, 184, &lv_font_montserrat_16);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    }
    char pos[24];
    snprintf(pos, sizeof(pos), "%d / %d", kioskIndex_ + 1, n);
    lv_obj_t* where = label(c, pos, 256, 170, 60, &lv_font_montserrat_12, kMuted);
    lv_obj_set_style_text_align(where, LV_TEXT_ALIGN_CENTER, 0);
    // Where pictures come from: the gallery on the card, and a phone (Wi-Fi only for that).
    if (phone) {
        kioskButton(c, "Gallery", 4, kBarY, kHalfW, kBtnH, [this] { openGallery(); }, 0, &lv_font_montserrat_16);
        kioskButton(c, "Phone", 4 + kHalfW + 4, kBarY, kHalfW, kBtnH, [this] { go(Screen::KioskPhone); }, 0, &lv_font_montserrat_16);
    } else {
        kioskButton(c, LV_SYMBOL_IMAGE " Gallery", 4, kBarY, kPrimW, kBtnH, [this] { openGallery(); }, 0, &lv_font_montserrat_16);
    }
    kioskButton(c, "Next: Style " LV_SYMBOL_RIGHT, kPrimX, kBarY, kPrimW, kPrimH, [this, id] {
        Status st = app_.selectArtwork(id);
        if (!st.ok()) {
            report(st);
            return;
        }
        kioskStartPreview_ = true;
        go(Screen::KioskStyle);
    }, 1, &lv_font_montserrat_16);
}

// ---- 1b: From phone ----------------------------------------------------------------------------------

void Ui::buildKioskPhone() {
    lv_obj_t* c = kioskBody();
    kioskStrip(0);
    NetworkLinkStatus net = app_.networkStatus();
    if (!kioskPhoneActive_) {   // entering: the access point is switched on for this upload only
        kioskPhoneActive_ = true;
        kioskImportSeen_ = app_.lastImport().seq;
        kioskReceived_.clear();
        if (net.supported && !net.active) {
            Status st = app_.setNetworkEnabled(true);
            if (!st.ok()) kioskProblem_ = "Wi-Fi did not start: " + st.message;
            net = app_.networkStatus();
        }
    }
    kioskPhoneJoined_ = net.active && net.clients > 0;   // a station is on the access point: the address code, not the join code
    const bool page = pageAnswers(net);                  // the web server is listening: only then is the address shown (SOT-NET-006)
    const ImportEvent& ev = app_.lastImport();
    if (ev.seq != kioskImportSeen_) {
        kioskImportSeen_ = ev.seq;
        if (ev.ok && app_.library().find(ev.artworkId)) {
            kioskReceived_ = ev.artworkId;
            kioskProblem_.clear();
        } else if (!ev.ok) {
            kioskProblem_ = "That picture could not be used: " + ev.message;
        }
    }
    lv_obj_t* box = panel(c, 4, 32, 312, 152);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    const ArtworkMeta* got = kioskReceived_.empty() ? nullptr : app_.library().find(kioskReceived_);
    if (!net.supported) {
        label(box, "This device has no Wi-Fi.", 12, 14, 288, &lv_font_montserrat_16, kWarn);
        textBlock(box, "Add pictures in full mode instead.", 12, 44, 288, 40, &lv_font_montserrat_14, kMuted);
    } else if (got) {
        images_.emplace_back(new GrayImage());
        dscs_.emplace_back(new lv_image_dsc_t());
        if (app_.library().loadThumb(got->id, *images_.back()).ok()) grayImage(box, images_.back().get(), dscs_.back().get(), 12, 14, 150);
        label(box, LV_SYMBOL_OK " Picture received", 120, 14, 184, &lv_font_montserrat_16, kOk);
        label(box, got->name, 120, 40, 184, &lv_font_montserrat_14);
        textBlock(box, "Continue switches Wi-Fi off and shows the styles.", 120, 64, 184, 60, &lv_font_montserrat_12, kMuted);
    } else {
        // The two steps, and beside them one QR code at a time (SOT-UI-011,
        // REQ-CHAT-20261206-005): until a phone has joined the access
        // point, the code that joins it (the name shown, as the access
        // point reports it); while one is joined, the code of exactly the
        // address text shown (REQ-CHAT-20261205-004); the join code again
        // when the last one has left (tick() builds the screen again). The
        // step the code belongs to is the bright one, and the line below
        // says what scanning does. The steps and that line take the column
        // left of the code, the line three rows (a reason why a picture
        // could not be used).
        // The access point being on does not mean that the page answers
        // (SOT-NET-006, REQ-CHAT-20261206-011): while the web server is not
        // listening there is no address and no address code, and the line
        // below says that the page is not ready. tick() builds the screen
        // again when it is.
        const bool joined = kioskPhoneJoined_;
        const bool hasAddress = page && !net.address.empty();
        const std::string name = net.active ? net.ssid : std::string("(starting...)");
        const std::string address = hasAddress ? "http://" + net.address : net.active && !page ? std::string("(starting...)") : std::string("-");
        const std::string code = !net.active ? std::string() : !joined ? wifiJoinText(net.ssid) : hasAddress ? address : std::string();
        const int qrRight = 306, qrY = 28;
        const int qrX = !code.empty() ? qrCode(box, code, qrRight, qrY, 152 - qrY - 4) : -1;
        const int colEnd = qrX >= 0 ? qrX - 8 : 302;
        const uint32_t step1 = joined ? kMuted : kText, step2 = joined || qrX < 0 ? kText : kMuted;
        label(box, "Send a picture from your phone", 12, 6, 290, &lv_font_montserrat_16, kAccent);
        if (joined) label(box, "1  " LV_SYMBOL_OK " Phone joined", 12, 28, colEnd - 12, &lv_font_montserrat_14, kOk);
        else label(box, "1  Join the Wi-Fi", 12, 28, colEnd - 12, &lv_font_montserrat_14, step1);
        label(box, name, 26, 44, colEnd - 26, valueFont(name, colEnd - 26), step1);
        label(box, "2  Open in the browser", 12, 68, colEnd - 12, &lv_font_montserrat_14, step2);
        label(box, address, 26, 84, colEnd - 26, valueFont(address, colEnd - 26), step2);
        const bool pageWait = joined && !page;   // a phone has joined and has nothing to open yet
        const std::string status = !kioskProblem_.empty() ? kioskProblem_ + " Try another picture."
                                   : !net.active         ? std::string("Wi-Fi is not on yet.")
                                   : pageWait            ? std::string("The page is not ready yet. One moment.")
                                   : qrX < 0             ? std::string("Waiting for a picture...")
                                   : joined              ? std::string("Now scan to open the page.")
                                                         : std::string("Scan the code to join.");
        textBlock(box, status, 12, 106, colEnd - 12, 45, &lv_font_montserrat_12, !kioskProblem_.empty() || pageWait ? kWarn : qrX >= 0 ? kText : kMuted);
    }
    kioskButton(c, LV_SYMBOL_LEFT " Cancel", 4, kBarY, kPrimW, kBtnH, [this] {
        kioskLeavePhone();   // Wi-Fi off before going back
        go(Screen::KioskPicture);
    }, 0, &lv_font_montserrat_16);
    lv_obj_t* cont = kioskButton(c, "Continue " LV_SYMBOL_RIGHT, kPrimX, kBarY, kPrimW, kPrimH, [this] {
        const std::string id = kioskReceived_;
        if (id.empty()) return;
        // Wi-Fi off, and confirmed off, before the picture is prepared at full detail.
        Status st = app_.setNetworkEnabled(false);
        if (st.ok() && app_.networkStatus().active) st = makeError(ErrorCode::InvalidState, "Wi-Fi is still on");
        if (!st.ok()) {
            kioskProblem_ = st.message + ". Try again.";
            rebuild();
            return;
        }
        kioskPhoneActive_ = false;
        kioskReceived_.clear();
        st = app_.selectArtwork(id);
        if (!st.ok()) {
            report(st);
            return;
        }
        kioskIndex_ = -1;
        kioskStartPreview_ = true;
        go(Screen::KioskStyle);
    }, 1, &lv_font_montserrat_16);
    if (!got) setDisabled(cont, true);
}

// ---- 1c: Gallery (SOT-GAL-004, ADR-000212) ---------------------------------------------------------
// Categories -> a category's pictures -> one picture -> the Style screen. The
// pictures are read from the card a page at a time; nothing here changes the
// gallery: choosing a picture imports a copy (Application::useGalleryPicture).

void Ui::openGallery() {
    kioskGalCategory_ = -1;
    kioskGalCategoryPage_ = 0;
    kioskGalPage_ = 0;
    kioskGalPick_.clear();
    kioskProblem_.clear();
    go(Screen::KioskGallery);
}

// The bottom bar of a gallery list: Back, and with more than one page the page arrows and "n / m".
void Ui::kioskGalleryPager(lv_obj_t* c, Fn back, int page, int pages, std::function<void(int)> turn) {
    kioskButton(c, LV_SYMBOL_LEFT " Back", 4, kBarY, 96, kBtnH, std::move(back), 0, &lv_font_montserrat_16);
    if (pages <= 1) return;
    char where[32];
    snprintf(where, sizeof(where), "%d / %d", page + 1, pages);
    lv_obj_t* w = label(c, where, 160, 205, 92, &lv_font_montserrat_14, kMuted);
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
    kioskButton(c, LV_SYMBOL_UP, 104, kBarY, 52, kBtnH, [turn, page, pages] { turn((page + pages - 1) % pages); }, 0, &lv_font_montserrat_20);
    kioskButton(c, LV_SYMBOL_DOWN, 256, kBarY, 60, kBtnH, [turn, page, pages] { turn((page + 1) % pages); }, 0, &lv_font_montserrat_20);
}

void Ui::buildKioskGallery() {
    lv_obj_t* c = kioskBody();
    kioskStrip(0);
    const Gallery& g = app_.gallery();
    if (!g.available() || g.size() == 0) {
        label(c, g.available() ? "The gallery is empty" : "No gallery found", 16, 52, 288, &lv_font_montserrat_20, kText);
        textBlock(c, "The gallery is a folder on the memory card. Copy it to the card from a computer (see the manual), then switch on again.",
                  16, 84, 288, 96, &lv_font_montserrat_14, kMuted);
        kioskButton(c, LV_SYMBOL_LEFT " Back", 4, kBarY, kPrimW, kBtnH, [this] { go(Screen::KioskPicture); }, 0, &lv_font_montserrat_16);
        return;
    }
    if (!kioskGalPick_.empty()) {
        kioskGalleryDetail(c);
        return;
    }
    if (kioskGalCategory_ < 0) {   // the categories, six to a page
        const auto& cats = g.categories();
        const int per = 6, n = static_cast<int>(cats.size()), pages = std::max(1, (n + per - 1) / per);
        kioskGalCategoryPage_ = clampT(kioskGalCategoryPage_, 0, pages - 1);
        label(c, "Gallery: choose a subject", 8, 31, 256, &lv_font_montserrat_14, kText);
        for (int i = 0; i < per; i++) {
            const int k = kioskGalCategoryPage_ * per + i;
            if (k >= n) break;
            const GalleryCategory& cat = cats[static_cast<size_t>(k)];
            lv_obj_t* t = button(c, "", kCatX[i % 3], kTileY[i / 3], kCatW, kTileH, [this, k] {
                kioskGalCategory_ = k;
                kioskGalPage_ = 0;
                rebuild();
            }, 0);
            lv_obj_clean(t);
            lv_obj_set_style_pad_all(t, 0, 0);
            textBlock(t, cat.label, 6, 4, kCatW - 12, 36, &lv_font_montserrat_14, kText);
            label(t, std::to_string(cat.count) + (cat.count == 1 ? " picture" : " pictures"), 6, 44, kCatW - 12, &lv_font_montserrat_12, kMuted);
        }
        kioskGalleryPager(c, [this] { go(Screen::KioskPicture); }, kioskGalCategoryPage_, pages,
                          [this](int p) { kioskGalCategoryPage_ = p; rebuild(); });
        return;
    }
    // A category's pictures, four to a page: thumbnail, name and difficulty.
    if (static_cast<size_t>(kioskGalCategory_) >= g.categories().size()) kioskGalCategory_ = 0;
    const int per = 4, n = static_cast<int>(g.count(kioskGalCategory_)), pages = std::max(1, (n + per - 1) / per);
    kioskGalPage_ = clampT(kioskGalPage_, 0, pages - 1);
    lv_obj_t* title = label(c, "Gallery: " + g.categories()[static_cast<size_t>(kioskGalCategory_)].label, 8, 31, 256, &lv_font_montserrat_14, kText);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    std::vector<GalleryPicture> items;
    Status st = g.page(kioskGalCategory_, static_cast<size_t>(kioskGalPage_ * per), per, items);
    if (!st.ok()) textBlock(c, st.message, 8, 56, 300, 120, &lv_font_montserrat_14, kWarn);
    for (size_t i = 0; i < items.size(); i++) {
        const GalleryPicture& pic = items[i];
        const std::string id = pic.id;
        lv_obj_t* cell = button(c, "", kPicX[i % 2], kTileY[i / 2], kPicW, kTileH, [this, id] {
            kioskGalPick_ = id;
            kioskProblem_.clear();
            rebuild();
        }, 0);
        lv_obj_clean(cell);
        lv_obj_set_style_pad_all(cell, 0, 0);
        images_.emplace_back(new GrayImage());
        dscs_.emplace_back(new lv_image_dsc_t());
        GrayImage& thumb = *images_.back();
        if (g.loadThumb(id, thumb).ok() && !thumb.empty()) {   // at most 64 x 48, shown as it is
            lv_obj_t* im = grayImage(cell, &thumb, dscs_.back().get(), 4 + (64 - thumb.width()) / 2, 8 + (48 - thumb.height()) / 2, 100);
            lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
        }
        textBlock(cell, pic.name, 72, 4, 78, 36, &lv_font_montserrat_14, kText);
        label(cell, difficultyLabel(pic.difficulty), 72, 44, 78, &lv_font_montserrat_12, difficultyColor(pic.difficulty));
    }
    kioskGalleryPager(c, [this] { kioskGalCategory_ = -1; kioskProblem_.clear(); rebuild(); }, kioskGalPage_, pages,
                      [this](int p) { kioskGalPage_ = p; rebuild(); });
}

// One picture shown large, with its name, difficulty, description and the looks it suits.
void Ui::kioskGalleryDetail(lv_obj_t* c) {
    GalleryPicture pic;
    Status st = app_.gallery().find(kioskGalPick_, pic);
    if (!st.ok()) {
        kioskGalPick_.clear();
        textBlock(c, st.message, 8, 52, 300, 120, &lv_font_montserrat_14, kWarn);
        kioskButton(c, LV_SYMBOL_LEFT " Back", 4, kBarY, kPrimW, kBtnH, [this] { rebuild(); }, 0, &lv_font_montserrat_16);
        return;
    }
    lv_obj_t* frame = panel(c, 4, 34, 184, 150);
    lv_obj_remove_flag(frame, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(frame, col(kScreen), 0);
    lv_obj_set_style_pad_all(frame, 0, 0);
    images_.emplace_back(new GrayImage());
    dscs_.emplace_back(new lv_image_dsc_t());
    GrayImage& img = *images_.back();
    // The picture for this view only: whole when a block holds it once the
    // card is mounted, else smaller and scaled to the same place (the file
    // is used as it is by "Next: Style", whatever is shown here). Read
    // whole, 25,600 bytes in one block beside the card's mount, it was
    // refused on the board in a heap whose largest block was 30.7 KB
    // (REQ-CHAT-20261206-014, ADR-000229).
    bool coarse = false;
    Status ld = app_.gallery().loadPictureFitting(pic.id, app_.limits(), Application::pictureRoomOf, &app_, img, &coarse);
    if (ld.code == ErrorCode::OutOfMemory) ld = makeError(ld.code, "Not enough memory to show this picture. " + app_.memoryAdvice());
    if (ld.ok() && !img.empty()) {
        const int scale = std::min(178 * 100 / img.width(), 144 * 100 / img.height());
        const int w = img.width() * scale / 100, h = img.height() * scale / 100;
        lv_obj_t* im = grayImage(frame, &img, dscs_.back().get(), (178 - w) / 2, (144 - h) / 2, scale);
        lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
        // Said only when it shows: less than half the stored picture's side.
        coarse = coarse && img.width() * 2 < pic.width;
    } else {
        coarse = false;
        textBlock(frame, ld.message, 8, 30, 166, 100, &lv_font_montserrat_12, kWarn);
    }
    textBlock(c, pic.name, 194, 50, 122, 40, &lv_font_montserrat_16, kText);
    label(c, difficultyLabel(pic.difficulty), 194, 92, 122, &lv_font_montserrat_14, difficultyColor(pic.difficulty));
    std::string tryLooks;
    for (const auto& key : pic.looks)
        for (const auto& l : looks())
            if (key == l.key) tryLooks += (tryLooks.empty() ? "" : ", ") + std::string(l.label);
    std::string text = pic.description;
    if (!tryLooks.empty()) text += (text.empty() ? "" : " ") + std::string("Try: ") + tryLooks + ".";
    if (coarse) text = "Shown coarse: memory is low. The drawing is not affected.";
    textBlock(c, kioskProblem_.empty() ? text : kioskProblem_, 194, 112, 122, 74, &lv_font_montserrat_12, kioskProblem_.empty() ? kMuted : kWarn);
    kioskButton(c, LV_SYMBOL_LEFT " Back", 4, kBarY, kPrimW, kBtnH, [this] {
        kioskGalPick_.clear();
        kioskProblem_.clear();
        rebuild();
    }, 0, &lv_font_montserrat_16);
    const std::string id = pic.id;
    lv_obj_t* next = kioskButton(c, "Next: Style " LV_SYMBOL_RIGHT, kPrimX, kBarY, kPrimW, kPrimH, [this, id] {
        // A copy goes into the library (the first time) and becomes the
        // picture; the Style screen opens at its recommended look.
        Status u = app_.useGalleryPicture(id);
        if (!u.ok()) {
            kioskProblem_ = u.message;
            rebuild();
            return;
        }
        kioskGalPick_.clear();
        kioskIndex_ = -1;
        kioskStartPreview_ = true;
        go(Screen::KioskStyle);
    }, 1, &lv_font_montserrat_16);
    // A picture that cannot be shown can still be used: its copy is made
    // file to file and needs no block of the picture's size. Only a picture
    // that is missing or damaged cannot.
    if (!ld.ok() && ld.code != ErrorCode::OutOfMemory) setDisabled(next, true);
}

// ---- 2: Style -------------------------------------------------------------------------------------------

void Ui::buildKioskStyle() {
    lv_obj_t* c = kioskBody();
    kioskStrip(1);
    const Workspace& ws = app_.workspace();
    if (ws.artworkId.empty()) {
        label(c, "Choose a picture first.", 16, 80, 288, &lv_font_montserrat_16, kMuted);
        kioskButton(c, LV_SYMBOL_LEFT " Picture", 4, kBarY, kPrimW, kBtnH, [this] { go(Screen::KioskPicture); }, 0, &lv_font_montserrat_16);
        return;
    }
    if (kioskStartPreview_) {
        kioskStartPreview_ = false;
        if (!app_.processing() && !ws.hasPath && kioskWantLook_ < 0) startProcessing(true);
    }
    int choice[kLookControls] = {0, 0, 0};
    int look;
    if (kioskWantLook_ >= 0) {
        look = kioskWantLook_;
        for (int i = 0; i < kLookControls; i++) choice[i] = kioskWantChoice_[i];
    } else {
        look = findLook(ws.settings, choice);
    }
    const bool busy = app_.processing() || kioskWantLook_ >= 0;
    // Every look suits every picture; "lines" draws a picture's own SVG
    // lines when it has them, else the line drawing made here.
    const ArtworkMeta* art = app_.library().find(ws.artworkId);
    const bool vector = art && art->isVector();
    std::vector<int> avail;
    for (size_t i = 0; i < looks().size(); i++) avail.push_back(static_cast<int>(i));
    const int count = static_cast<int>(avail.size());

    // The preview is the control: a tap shows the next look.
    lv_obj_t* pv = button(c, "", kPrevX, kPrevY, kPrevW, kPrevH, [this, avail] {
        int ch[kLookControls];
        const int cur = kioskWantLook_ >= 0 ? kioskWantLook_ : findLook(app_.workspace().settings, ch);
        // A setting made in full mode (-1) starts at the first look.
        const auto at = std::find(avail.begin(), avail.end(), cur);
        const int next = at == avail.end() ? avail.front() : avail[static_cast<size_t>(at - avail.begin() + 1) % avail.size()];
        lookStartChoices(looks()[static_cast<size_t>(next)], ch);
        kioskSetLook(next, ch);
    }, 3);
    lv_obj_clean(pv);
    lv_obj_set_style_pad_all(pv, 0, 0);
    lv_obj_set_style_radius(pv, 2, 0);
    lv_obj_set_style_bg_color(pv, col(kScreen), 0);
    kioskShowPreview(pv);
    lv_obj_t* band = uiNew(lv_obj_create, pv);
    flat(band, 0x000000);
    lv_obj_set_style_bg_opa(band, LV_OPA_60, 0);
    lv_obj_set_pos(band, 0, kPrevH - 24);
    lv_obj_set_size(band, kPrevW, 24);
    label(band, look >= 0 ? looks()[static_cast<size_t>(look)].label : "Your own settings", 6, 4, 160, &lv_font_montserrat_14, kText);
    label(band, LV_SYMBOL_RIGHT, kPrevW - 18, 6, 0, &lv_font_montserrat_12, kAccent);
    if (busy) {
        lv_obj_t* bar = uiNew(lv_bar_create, c);
        lv_obj_set_pos(bar, kPrevX, 175);
        lv_obj_set_size(bar, kPrevW, 8);
        lv_obj_set_style_bg_color(bar, col(kPanelHi), 0);
        lv_obj_set_style_bg_color(bar, col(kAccent), LV_PART_INDICATOR);
        lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
        live_[0] = bar;
    } else {
        for (int i = 0; i < count; i++) {   // where this look is in the cycle
            lv_obj_t* dot = uiNew(lv_obj_create, c);
            flat(dot, avail[static_cast<size_t>(i)] == look ? kAccent : 0x4A4F57);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_pos(dot, kPrevX + kPrevW / 2 - count * 7 + i * 14 + 4, 175);
            lv_obj_set_size(dot, 7, 7);
        }
    }
    // Controls: the look's own two on the right; Detail (every look) at the bottom.
    auto cycle = [this](int lookIndex, int slot) {
        return [this, lookIndex, slot] {
            int ch[kLookControls];
            if (kioskWantLook_ == lookIndex) {
                for (int i = 0; i < kLookControls; i++) ch[i] = kioskWantChoice_[i];
            } else {
                findLook(app_.workspace().settings, ch);
            }
            const LookControl& ctl = looks()[static_cast<size_t>(lookIndex)].controls[slot];
            ch[slot] = (ch[slot] + 1) % ctl.count;
            kioskSetLook(lookIndex, ch);
        };
    };
    if (look >= 0) {
        const Look& l = looks()[static_cast<size_t>(look)];
        for (int slot = 1; slot < kLookControls; slot++) {
            const LookControl& ctl = l.controls[slot];
            if (!ctl.label) continue;
            kioskTile(c, kColX, slot == 1 ? kRow1 : kRow2, kColW, kRowH, ctl.label, ctl.choices[choice[slot]].label, 0, cycle(look, slot));
        }
        const LookControl& detail = l.controls[0];
        if (detail.label) kioskTile(c, 74, kBarY, 84, kBtnH, detail.label, detail.choices[choice[0]].label, 0, cycle(look, 0));
        if (l.controlCount() == 0)   // Lines: the picture's own lines drawn as they are, or the line drawing made here
            textBlock(c, vector ? "The picture's own lines, made on a computer. Nothing to adjust."
                                : "A line drawing of the picture, made here as one line. Nothing to adjust.",
                      kColX, kRow1, kColW, 90, &lv_font_montserrat_12, kMuted);
    } else {
        textBlock(c, "Made in full mode. Tap the picture to choose a look.", kColX, kRow1, kColW, 90, &lv_font_montserrat_12, kMuted);
    }
    std::string note = kioskProblem_;
    uint32_t noteColor = kWarn;
    const Status& done = app_.processingStatus();
    if (note.empty() && !busy && !done.ok() && done.code != ErrorCode::Cancelled) note = "This look could not be prepared: " + done.message;
    if (note.empty()) {
        noteColor = kMuted;
        if (busy) note = "Preparing the drawing...";
        else if (app_.networkStatus().active) note = "Wi-Fi is on, so there is less detail.";
        // The application converted at a reduced size (little free memory, e.g. with a
        // memory card mounted after Wi-Fi was on): Detail cannot add anything now. Say so.
        // The line drawing's tier below 1 says the same in a long note (ADR-000215).
        else if (ws.note.find("Memory is low") != std::string::npos || ws.note.rfind("Less detail", 0) == 0) note = "Less detail: memory is low.";
        else if (!ws.note.empty()) note = ws.note;
        else if (look >= 0) note = "Tap the picture for the next look.";
    }
    textBlock(c, note, kColX, 150, kColW, 36, &lv_font_montserrat_12, noteColor);
    kioskButton(c, LV_SYMBOL_LEFT " Back", 4, kBarY, 66, kBtnH, [this] {
        kioskWantLook_ = -1;
        if (app_.processing()) app_.cancelProcessing();
        go(Screen::KioskPicture);
    }, 0, &lv_font_montserrat_14);
    lv_obj_t* next = kioskButton(c, "Next: Draw " LV_SYMBOL_RIGHT, kPrimX, kBarY, kPrimW, kPrimH, [this] { go(Screen::KioskDraw); }, 1, &lv_font_montserrat_16);
    if (busy || !ws.hasPath) setDisabled(next, true);   // only a finished, valid path goes on to Draw
}

// ---- 3: Draw ----------------------------------------------------------------------------------------------

void Ui::buildKioskDraw() {
    lv_obj_t* c = kioskBody();
    kioskStrip(2);
    const Workspace& ws = app_.workspace();
    const JobSummary* saved = ws.savedJobId.empty() ? nullptr : app_.library().findJob(ws.savedJobId);
    if (ws.artworkId.empty() && !saved) {
        label(c, "Choose a picture first.", 16, 80, 288, &lv_font_montserrat_16, kMuted);
        kioskButton(c, LV_SYMBOL_LEFT " Picture", 4, kBarY, kPrimW, kBtnH, [this] { go(Screen::KioskPicture); }, 0, &lv_font_montserrat_16);
        return;
    }
    if (!ws.hasPath && !saved && !app_.processing() && kioskWantLook_ < 0) startProcessing(true);
    const bool busy = app_.processing() || kioskWantLook_ >= 0;
    PositionManager& pos = app_.position();
    // "Erased" holds only while the stylus has not moved since: any movement may have drawn a line.
    if (kioskErased_ && (pos.physicalX() != kioskErasedAt_[0] || pos.physicalY() != kioskErasedAt_[1])) kioskErased_ = false;

    lv_obj_t* pv = panel(c, kPrevX, kPrevY, kPrevW, kPrevH);
    lv_obj_remove_flag(pv, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(pv, 2, 0);
    lv_obj_set_style_bg_color(pv, col(kScreen), 0);
    kioskShowPreview(pv);
    lv_obj_t* area = uiNew(lv_obj_create, pv);   // the drawing area's boundary
    flat(area, kScreen);
    lv_obj_set_style_bg_opa(area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(area, 1, 0);
    lv_obj_set_style_border_color(area, col(0x6B7078), 0);
    lv_obj_set_pos(area, 0, 0);
    lv_obj_set_size(area, kPrevW, kPrevH);

    const MachineProfile& mach = app_.settings().machine;
    const int w = ws.hasPath ? ws.drawWidth : saved ? saved->width : 0, h = ws.hasPath ? ws.drawHeight : saved ? saved->height : 0;
    const Status fits = w > 0 ? pos.checkDrawingFits(w, h) : Status::Ok();
    std::string fitText = LV_SYMBOL_OK " Fits the drawing area";
    uint32_t fitColor = kOk;
    if (busy) fitText = "Preparing the drawing...", fitColor = kMuted;
    else if (!mach.hasMotors()) fitText = "No motors are connected", fitColor = kWarn;
    else if (!fits.ok()) fitText = LV_SYMBOL_WARNING " Too big for the drawing area", fitColor = kError;
    label(c, fitText, kPrevX, 172, kPrevW, &lv_font_montserrat_12, fitColor);

    // 1: the start point (only asked for when the position or the stylus requires it)
    const bool valid = pos.valid(), atStart = app_.atOrigin(), moving = app_.motion().moving();
    const bool startOk = valid && atStart && !moving;
    if (moving) {
        kioskTile(c, kColX, kRow1, kColW, kRowH, "1  Start point", "Moving...", kMuted, nullptr);
    } else if (!valid) {
        kioskTile(c, kColX, kRow1, kColW, kRowH, "1  Start point", "Set it", kWarn, [this] {
            kioskErased_ = false;
            go(Screen::KioskStart);
        });
    } else if (!atStart) {
        // Home: back to the start point, also the one kept from the last stop (SOT-POS-003).
        kioskTile(c, kColX, kRow1, kColW, kRowH, "1  Start point", LV_SYMBOL_HOME " Home", kWarn, [this] {
            kioskErased_ = false;
            report(app_.goToOrigin(kTouchController));
            rebuild();
        });
    } else {
        kioskTile(c, kColX, kRow1, kColW, kRowH, "1  Start point", "Set " LV_SYMBOL_OK, kOk, [this] {
            kioskErased_ = false;
            go(Screen::KioskStart);
        });
    }
    // 2: erased, after the start point (the user's answer; the machine cannot see the screen)
    if (!startOk) kioskErased_ = false;
    if (startOk) {
        kioskTile(c, kColX, kRow2, kColW, kRowH, "2  Erase screen", kioskErased_ ? "Done " LV_SYMBOL_OK : "Not yet", kioskErased_ ? kOk : kWarn, [this] {
            kioskErased_ = !kioskErased_;
            kioskErasedAt_[0] = app_.position().physicalX();
            kioskErasedAt_[1] = app_.position().physicalY();
            rebuild();
        });
    } else {
        kioskTile(c, kColX, kRow2, kColW, kRowH, "2  Erase screen", "After 1", kMuted, nullptr);
    }
    const Status blocker = app_.startBlocker(true);   // the full interface's own readiness check
    std::string info = kioskProblem_;
    uint32_t infoColor = kWarn;
    if (info.empty()) {
        infoColor = kMuted;
        if (busy) info = "One moment...";
        else if (!valid) info = "Set the start point first.";
        else if (!atStart && pos.originSource() == OriginSource::Restored) info = "Kept from the last stop. Tap Home.";
        else if (!atStart) info = "Returning draws a line; erase after it.";
        else if (!kioskErased_) info = "Shake the toy to erase it, then tap 2.";
        else if (!blocker.ok()) info = blocker.message, infoColor = kWarn;
        else if (estimateReliable() && (ws.hasPath ? ws.estimatedSeconds : saved ? saved->estimatedSeconds : 0) > 0)
            info = "Takes " + aboutTime(ws.hasPath ? ws.estimatedSeconds : saved->estimatedSeconds) + ".", infoColor = kText;
        else info = "Ready to draw.", infoColor = kOk;
    }
    textBlock(c, info, kColX, 150, kColW, 36, &lv_font_montserrat_12, infoColor);

    kioskButton(c, LV_SYMBOL_LEFT " Style", 4, kBarY, kPrimW, kBtnH, [this] { go(Screen::KioskStyle); }, 0, &lv_font_montserrat_16);
    lv_obj_t* start = kioskButton(c, LV_SYMBOL_PLAY " Start drawing", kPrimX, kBarY, kPrimW, kPrimH, [this] {
        // Saved as a simple-mode job (retention rule in Application::saveJob), then the
        // authoritative start: makeReady() and startBlocker() inside startDrawing().
        Status st = app_.saveJob("", nullptr, JobSave::Kiosk);
        if (st.ok()) st = app_.startDrawing(kTouchController);
        if (!st.ok()) {
            report(st);
            return;
        }
        kioskErased_ = false;
        go(Screen::KioskDrawing);
    }, 1, &lv_font_montserrat_16);
    if (busy || !kioskErased_ || !blocker.ok()) setDisabled(start, true);
}

// ---- 3b: Start point -----------------------------------------------------------------------------------------

void Ui::buildKioskStart() {
    lv_obj_t* c = kioskBody();
    kioskStrip(2);
    kioskErased_ = false;   // the stylus moves here
    auto pad = [this, c](const char* symbol, int x, int y, int w, int dx, int dy) {
        lv_obj_t* b = kioskButton(c, symbol, x, y, w, 46, nullptr, 0, &lv_font_montserrat_20);
        // Tap: one validated 10-unit jog. Hold: another each time the previous one has finished.
        onEvent(b, LV_EVENT_SHORT_CLICKED, [this, dx, dy] {
            if (app_.motion().moving()) return;
            report(app_.jog(dx * kJogUnits, dy * kJogUnits, kJogSpeed, kTouchController));
        });
        onEvent(b, LV_EVENT_LONG_PRESSED_REPEAT, [this, dx, dy] {
            if (!app_.motion().moving()) app_.jog(dx * kJogUnits, dy * kJogUnits, kJogSpeed, kTouchController);
        });
    };
    pad(LV_SYMBOL_UP, 66, 32, 60, 0, -1);
    pad(LV_SYMBOL_LEFT, 4, 82, 58, -1, 0);
    pad(LV_SYMBOL_RIGHT, 130, 82, 58, 1, 0);
    pad(LV_SYMBOL_DOWN, 66, 132, 60, 0, 1);
    kioskButton(c, LV_SYMBOL_STOP, 66, 82, 60, 46, [this] { app_.stopDrawing(); }, 2, &lv_font_montserrat_20);
    live_[0] = textBlock(c, "Move the dot to the top-left corner.", kColX, 50, kColW, 52, &lv_font_montserrat_14, kText);
    if (app_.position().valid() && !app_.atOrigin()) {
        // A start point is set and the stylus is elsewhere: one tap takes it back (this draws a line).
        kioskButton(c, LV_SYMBOL_HOME " Home", kColX, 110, kColW, 46, [this] {
            report(app_.goToOrigin(kTouchController));
        }, 0, &lv_font_montserrat_14);
    } else {
        // The toy's screen with the start point: the drawing's top-left corner (Y grows downwards).
        lv_obj_t* toy = uiNew(lv_obj_create, c);
        flat(toy, kScreen);
        lv_obj_set_style_radius(toy, 4, 0);
        lv_obj_set_style_border_width(toy, 4, 0);
        lv_obj_set_style_border_color(toy, col(kError), 0);
        lv_obj_set_pos(toy, kColX, 106);
        lv_obj_set_size(toy, kColW, 62);
        lv_obj_t* dot = uiNew(lv_obj_create, toy);
        flat(dot, 0x202225);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_pos(dot, 4, 4);
        lv_obj_set_size(dot, 8, 8);
        label(toy, "start here", 18, 2, 0, &lv_font_montserrat_12, 0x55595F);
    }
    label(c, "Hold to keep going.", kColX, 172, kColW, &lv_font_montserrat_12, kMuted);
    kioskButton(c, LV_SYMBOL_LEFT " Cancel", 4, kBarY, kPrimW, kBtnH, [this] { go(Screen::KioskDraw); }, 0, &lv_font_montserrat_16);
    kioskButton(c, "Start here " LV_SYMBOL_OK, kPrimX, kBarY, kPrimW, kPrimH, [this] {
        Status st = app_.setOrigin(kTouchController);
        if (!st.ok()) {
            report(st);
            return;
        }
        go(Screen::KioskDraw);
    }, 1, &lv_font_montserrat_16);
}

// ---- Drawing ---------------------------------------------------------------------------------------------------

void Ui::buildKioskDrawing() {
    lv_obj_t* c = kioskBody();
    kioskStrip(-1);
    const JobState s = app_.jobState();
    kioskSeenJob_ = static_cast<int>(s);
    const bool active = app_.drawingActive();
    lv_obj_t* pv = panel(c, kPrevX, kPrevY, kPrevW, kPrevH);
    lv_obj_remove_flag(pv, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(pv, 2, 0);
    lv_obj_set_style_bg_color(pv, col(kScreen), 0);
    kioskShowPreview(pv);
    live_[0] = label(c, "", kColX + 4, 36, kColW - 4, &lv_font_montserrat_28, kAccent);   // percent
    live_[1] = label(c, "", kColX + 4, 76, kColW - 4, &lv_font_montserrat_12, kMuted);    // time left
    live_[2] = label(c, "", kColX + 4, 96, kColW - 4, &lv_font_montserrat_16, kOk);       // state
    lv_obj_t* bar = uiNew(lv_bar_create, c);
    lv_obj_set_pos(bar, 4, 176);
    lv_obj_set_size(bar, 312, 10);
    lv_obj_set_style_bg_color(bar, col(kPanelHi), 0);
    lv_obj_set_style_bg_color(bar, col(kAccent), LV_PART_INDICATOR);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    live_[3] = bar;
    if (active) {
        textBlock(c, "Keep the toy still.", kColX + 4, 122, kColW - 4, 36, &lv_font_montserrat_12, kMuted);
        lv_obj_t* pause = kioskButton(c, LV_SYMBOL_PAUSE " Pause", 4, kBarY, kPrimW, kPrimH, [this] {
            if (app_.jobState() == JobState::Running) report(app_.pauseDrawing(kTouchController));
            else if (app_.jobState() == JobState::Paused) report(app_.resumeDrawing(kTouchController));
        }, 1, &lv_font_montserrat_16);
        live_[4] = lv_obj_get_child(pause, 0);
        kioskButton(c, LV_SYMBOL_STOP " Stop", kPrimX, kBarY, kPrimW, kPrimH, [this] {
            if (!app_.drawingActive()) return;
            confirm("Stop drawing?", "The drawing ends here and cannot be continued.", "Stop", [this] { report(app_.stopDrawing()); });
        }, 2, &lv_font_montserrat_16);
        return;
    }
    // The end: an honest message for each way a drawing can end, and what to do next.
    std::string text;
    bool again = app_.hasCurrentJob() && app_.library().findJob(app_.currentJob().id);
    switch (s) {
        case JobState::Completed: text = "Shake to erase before the next one."; break;
        case JobState::Stopped: text = "It was stopped and cannot be continued."; break;
        case JobState::Interrupted: text = "The power went off. Drawings never continue by themselves."; break;
        case JobState::Fault: text = "The machine needs help: hold the gear for full mode."; again = false; break;
        default: text = "No drawing is running."; again = false; break;
    }
    textBlock(c, text, kColX + 4, 122, kColW - 4, 50, &lv_font_montserrat_12, s == JobState::Fault ? kError : kMuted);
    auto newPicture = [this] {
        if (!app_.drawingActive()) app_.clearJob();
        kioskErased_ = false;
        kioskIndex_ = -1;
        go(Screen::KioskPicture);
    };
    if (again) kioskButton(c, "New picture", 4, kBarY, kPrimW, kBtnH, newPicture, 0, &lv_font_montserrat_16);
    else kioskButton(c, "New picture " LV_SYMBOL_RIGHT, kPrimX, kBarY, kPrimW, kPrimH, newPicture, 1, &lv_font_montserrat_16);
    if (again) {
        kioskButton(c, LV_SYMBOL_REFRESH " Draw again", kPrimX, kBarY, kPrimW, kPrimH, [this] {
            Status st = app_.loadJob(app_.currentJob().id);   // the same drawing, ready again (never resumed)
            if (!st.ok()) {
                report(st);
                return;
            }
            kioskErased_ = false;
            go(Screen::KioskDraw);
        }, 1, &lv_font_montserrat_16);
    }
}

}  // namespace sot
