// Sketch-O-Tron touchscreen UI — framework, main screen, artwork browser,
// artwork detail, job list and import screen.
#include "ui.h"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "common/guard.h"
#include "common/util.h"
#include "image/looks.h"

namespace sot {

using namespace theme;

namespace {
const int kW = 320, kH = 240, kHeader = 26;

lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

void plain(lv_obj_t* o, uint32_t bg) {
    lv_obj_set_style_bg_color(o, col(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

std::string dateText(int64_t t) {
    if (t <= 0) return "unknown";
    time_t tt = static_cast<time_t>(t);
    struct tm tmv;
    gmtime_r(&tt, &tmv);
    char buf[40];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
    return buf;
}
}  // namespace

// ---- LVGL's pool (SOT-UI-017, ADR-000224) ----------------------------------
// A screen that does not fit is unwound with an exception (UiPoolShort).
#if !defined(__cpp_exceptions) && !defined(__EXCEPTIONS)
#error "ui/cyd needs C++ exceptions (-fexceptions): the pool guard unwinds a half-built screen with one"
#endif

uint32_t uiPoolFree() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return static_cast<uint32_t>(m.free_biggest_size);
}

void uiPoolGuard(uint32_t more) {
    if (uiPoolFree() < kUiPoolFloor + more) throw UiPoolShort();
}

const char* screenName(Screen s) {
    static const char* names[] = {"main", "browser", "detail", "convert", "params", "prepare", "manual", "drawing",
                                  "jobs", "import", "settings", "settings_page", "diagnostics", "wizard",
                                  "kiosk_picture", "kiosk_phone", "kiosk_gallery", "kiosk_style", "kiosk_draw", "kiosk_start", "kiosk_drawing",
                                  "shapes"};
    return static_cast<int>(s) < static_cast<int>(Screen::Count) ? names[static_cast<int>(s)] : "?";
}

Ui::Ui(Application& app, IDisplay* panel) : app_(app), panel_(panel) { memset(&previewDsc_, 0, sizeof(previewDsc_)); }

Ui::~Ui() {}

void Ui::begin(lv_display_t* display) {
    display_ = display;
    lv_display_t* prev = lv_display_get_default();
    lv_display_set_default(display);
    root_ = lv_obj_create(nullptr);
    plain(root_, kBg);
    lv_obj_set_style_text_color(root_, col(kText), 0);
    lv_obj_set_style_text_font(root_, &lv_font_montserrat_14, 0);
    lv_screen_load(root_);
    if (prev) lv_display_set_default(prev);
    // The look table (and the presets it is built from) are built here, high in
    // the stack, not the first time a screen needs them deep inside a build.
    (void)looks();
    // First start: the setup wizard. Then the simple mode, unless Settings, System turned it off.
    const SystemSettings& sys = app_.settings().system;
    current_ = !sys.firstRunDone ? Screen::Wizard : sys.kiosk ? kioskHome() : Screen::Main;
    seenRevision_ = app_.revision();
    seenNotice_ = app_.notice().seq;
    build();
}

// ---- framework ---------------------------------------------------------------------------

void Ui::eventTrampoline(lv_event_t* e) {
    Fn* fn = static_cast<Fn*>(lv_event_get_user_data(e));
    // LVGL is C code: nothing may propagate through it. UiPoolShort is
    // caught where widgets are made (build, the dialogs, the calibration
    // overlay); this is the last line, for a handler that makes one itself.
    try {
        if (fn && *fn) (*fn)();
    } catch (const std::bad_alloc&) {
    } catch (const UiPoolShort&) {
    }
}

void Ui::onEvent(lv_obj_t* obj, lv_event_code_t code, Fn fn) {
    handlers_.emplace_back(new Fn(std::move(fn)));
    lv_obj_add_event_cb(obj, eventTrampoline, code, handlers_.back().get());
}

void Ui::onClick(lv_obj_t* obj, Fn fn) { onEvent(obj, LV_EVENT_CLICKED, std::move(fn)); }

void Ui::setDisabled(lv_obj_t* obj, bool disabled) {
    if (disabled) {
        lv_obj_add_state(obj, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(obj, col(kPanel), 0);
        lv_obj_set_style_text_color(obj, col(0x5E636B), 0);
    }
}

lv_obj_t* Ui::label(lv_obj_t* parent, const std::string& text, int x, int y, int w, const lv_font_t* font, uint32_t color) {
    lv_obj_t* l = uiNew(lv_label_create, parent);
    lv_label_set_text(l, text.c_str());
    lv_obj_set_pos(l, x, y);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_height(l, lv_font_get_line_height(font ? font : &lv_font_montserrat_14));
    }
    if (font) lv_obj_set_style_text_font(l, font, 0);
    if (color) lv_obj_set_style_text_color(l, col(color), 0);
    return l;
}

lv_obj_t* Ui::panel(lv_obj_t* parent, int x, int y, int w, int h) {
    lv_obj_t* p = uiNew(lv_obj_create, parent);
    plain(p, kPanel);
    lv_obj_set_style_radius(p, 6, 0);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_size(p, w, h);
    return p;
}

// kind: 0 secondary, 1 primary (amber), 2 destructive, 3 quiet
lv_obj_t* Ui::button(lv_obj_t* parent, const char* text, int x, int y, int w, int h, Fn fn, int kind) {
    lv_obj_t* b = uiNew(lv_button_create, parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    const uint32_t bg = kind == 1 ? kAccent : kind == 2 ? kError : kind == 3 ? kPanel : kPanelHi;
    lv_obj_set_style_bg_color(b, col(bg), 0);
    lv_obj_set_style_bg_color(b, col(kind == 1 ? kAccentDark : 0x444952), LV_STATE_PRESSED);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 2, 0);
    lv_obj_set_style_text_color(b, col(kind == 1 ? 0x1A1205 : kText), 0);
    lv_obj_t* l = uiNew(lv_label_create, b);
    lv_label_set_text(l, text);
    lv_obj_set_width(l, w - 6);
    lv_obj_set_height(l, lv_font_get_line_height(&lv_font_montserrat_14));
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    if (fn) onClick(b, std::move(fn));
    return b;
}

lv_obj_t* Ui::grayImage(lv_obj_t* parent, GrayImage* img, lv_image_dsc_t* dsc, int x, int y, int scalePercent) {
    memset(dsc, 0, sizeof(*dsc));
    dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf = LV_COLOR_FORMAT_L8;
    dsc->header.w = static_cast<uint32_t>(img->width());
    dsc->header.h = static_cast<uint32_t>(img->height());
    dsc->header.stride = static_cast<uint32_t>(img->width());
    dsc->data = img->data();
    dsc->data_size = static_cast<uint32_t>(img->size());
    lv_obj_t* o = uiNew(lv_image_create, parent);
    lv_image_set_src(o, dsc);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, img->width() * scalePercent / 100, img->height() * scalePercent / 100);
    lv_image_set_inner_align(o, LV_IMAGE_ALIGN_STRETCH);
    return o;
}

lv_obj_t* Ui::header(const char* title, bool withBack) {
    lv_obj_t* bar = uiNew(lv_obj_create, root_);
    plain(bar, kPanel);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, kW, kHeader);
    int tx = 8;
    if (withBack) {
        lv_obj_t* b = button(bar, LV_SYMBOL_LEFT, 0, 0, 40, kHeader, [this] { back(); }, 3);
        lv_obj_set_style_radius(b, 0, 0);
        tx = 44;
    }
    lv_obj_t* t = label(bar, title, tx, 4, kW - 100 - tx - 2, &lv_font_montserrat_16, withBack ? kText : kAccent);
    (void)t;
    // Status indicators: Wi-Fi, position validity, machine state.
    statusIcons_ = uiNew(lv_obj_create, bar);
    plain(statusIcons_, kPanel);
    lv_obj_set_pos(statusIcons_, kW - 100, 0);
    lv_obj_set_size(statusIcons_, 100, kHeader);
    label(statusIcons_, LV_SYMBOL_WIFI, 4, 5);
    label(statusIcons_, LV_SYMBOL_GPS, 28, 5);
    label(statusIcons_, "", 50, 6, 48, &lv_font_montserrat_12);
    return bar;
}

lv_obj_t* Ui::content() {
    body_ = uiNew(lv_obj_create, root_);
    plain(body_, kBg);
    lv_obj_set_pos(body_, 0, kHeader);
    lv_obj_set_size(body_, kW, kH - kHeader);
    return body_;
}

// A notice over the screen. It is made inside the floor (a screen leaves
// kUiPoolFloor free for it and for drawing), so it is not checked against
// the floor; with less than its own need free it is not shown.
void Ui::toast(const std::string& text, uint32_t color) {
    lv_obj_t* top = lv_display_get_layer_top(display_);
    if (toast_) lv_obj_delete(toast_);
    toast_ = nullptr;
    if (uiPoolFree() < 1024 + text.size()) return;
    toast_ = lv_obj_create(top);
    plain(toast_, 0x0E0F11);
    lv_obj_set_style_radius(toast_, 6, 0);
    lv_obj_set_style_border_width(toast_, 1, 0);
    lv_obj_set_style_border_color(toast_, col(color), 0);
    lv_obj_set_style_pad_all(toast_, 6, 0);
    lv_obj_set_width(toast_, 300);
    lv_obj_set_height(toast_, LV_SIZE_CONTENT);
    lv_obj_t* l = lv_label_create(toast_);
    lv_obj_set_width(l, 286);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(l, col(kText), 0);
    lv_label_set_text(l, text.c_str());
    lv_obj_align(toast_, LV_ALIGN_TOP_MID, 0, 2);   // over the header, never over the action buttons
    lv_obj_remove_flag(toast_, LV_OBJ_FLAG_CLICKABLE);
    toastUntil_ = app_.nowMs() + 3500 + text.size() * 30;
}

void Ui::report(const Status& st) {
    if (st.ok()) return;
    if (isKiosk(current_)) {
        // The simple mode shows problems inside its own screen, never over the strip or the buttons.
        kioskProblem_ = st.message;
        if (current_ != Screen::KioskStart) rebuild();   // never rebuild under a held arrow
        return;
    }
    toast(st.message, kError);
}

void Ui::closeModal() { pendingCloseModal_ = true; }

namespace {
lv_obj_t* modalBackdrop(lv_display_t* d) {
    lv_obj_t* m = uiNew(lv_obj_create, lv_display_get_layer_top(d));
    plain(m, 0x000000);
    lv_obj_set_style_bg_opa(m, LV_OPA_70, 0);
    lv_obj_set_size(m, kW, kH);
    lv_obj_set_pos(m, 0, 0);
    lv_obj_add_flag(m, LV_OBJ_FLAG_CLICKABLE);   // swallow touches behind the dialog
    lv_obj_set_style_text_color(m, col(kText), 0);
    return m;
}
}  // namespace

// A dialog's widgets hang below modal_; the handlers made for it are the
// ones after modalHandlers_ (nothing else makes handlers while a dialog is
// open), so they are dropped with it: opening dialogs and turning a menu's
// pages does not pile handlers up on the heap until the screen is left.
void Ui::openModal() {
    modalHandlers_ = handlers_.size();
    modal_ = modalBackdrop(display_);
}

void Ui::deleteModal() {
    if (!modal_) return;
    lv_obj_delete(modal_);
    modal_ = nullptr;
    if (handlers_.size() > modalHandlers_) handlers_.resize(modalHandlers_);
}

// The pool is too short for the dialog that was being made (SOT-UI-017):
// what was made of it is deleted, and a message says why nothing opened.
void Ui::modalRefused() {
    deleteModal();
    pendingMenuPick_ = pendingMenuPage_ = -1;
    menuPick_ = nullptr;
    menuItems_.clear();
    app_.log().logf(LogLevel::Warn, "ui", "display memory short: %u bytes free in one piece, a dialog over '%s' was not opened", static_cast<unsigned>(uiPoolFree()),
                    screenName(current_));
    toast("Not enough display memory to open this", kWarn);
}

void Ui::confirm(const std::string& title, const std::string& message, const char* okText, Fn onOk) {
    if (modal_) return;
    try {
        openModal();
        // Large buttons (46 and 48 px tall, 154 px wide), as the simple mode requires (SOT-UI-014).
        lv_obj_t* box = panel(modal_, 0, 30, 320, 180);
        label(box, title, 12, 10, 296, &lv_font_montserrat_16, kAccent);
        lv_obj_t* msg = uiNew(lv_label_create, box);
        lv_obj_set_pos(msg, 12, 38);
        lv_obj_set_size(msg, 296, 70);
        lv_label_set_long_mode(msg, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(msg, &lv_font_montserrat_14, 0);
        lv_label_set_text(msg, message.c_str());
        button(box, "Cancel", 4, 122, 154, 46, [this] { closeModal(); });
        lv_obj_t* ok = button(box, okText, 162, 120, 154, 48, [this, onOk] {
            closeModal();
            if (onOk) onOk();
        }, 2);
        lv_obj_add_flag(ok, LV_OBJ_FLAG_USER_1);
        uiPoolGuard();   // the floor is free once the dialog is made, as after a screen
    } catch (const UiPoolShort&) {
        modalRefused();
    }
}

// A menu: its choices kMenuPerPage at a time, with a page control when there
// are more (SOT-UI-017; a button was made for every choice, and the 34
// conversion profiles a full store has ran the pool out). A tap on a choice
// or on the page control is carried out by tick(), after the tap's event:
// the menu is deleted first, so a choice that opens a dialog of its own
// (rename, delete) finds none open.
void Ui::menu(const std::string& title, const std::vector<std::string>& items, std::function<void(int)> onPick) {
    if (modal_) return;
    menuTitle_ = title;
    menuItems_ = items;
    menuPick_ = std::move(onPick);
    menuPage_ = 0;
    pendingMenuPick_ = pendingMenuPage_ = -1;
    buildMenu();
}

void Ui::buildMenu() {
    const int n = static_cast<int>(menuItems_.size());
    const int pages = std::max(1, (n + kMenuPerPage - 1) / kMenuPerPage);
    menuPage_ = clampT(menuPage_, 0, pages - 1);
    try {
        openModal();
        lv_obj_t* box = panel(modal_, 40, 4, 240, 232);
        label(box, menuTitle_, 10, 8, 180, &lv_font_montserrat_16, kAccent);
        button(box, LV_SYMBOL_CLOSE, 198, 2, 40, 30, [this] { closeModal(); }, 3);
        for (int i = 0; i < kMenuPerPage; i++) {
            const int idx = menuPage_ * kMenuPerPage + i;
            if (idx >= n) break;
            button(box, menuItems_[static_cast<size_t>(idx)].c_str(), 8, 36 + i * 40, 216, 36, [this, idx] { pendingMenuPick_ = idx; });
        }
        if (pages > 1) pager(box, 55, 196, menuPage_, pages, [this](int p) { pendingMenuPage_ = p; });
        uiPoolGuard();
    } catch (const UiPoolShort&) {
        modalRefused();
    }
}

void Ui::textInput(const std::string& title, const std::string& initial, std::function<void(const std::string&)> onDone) {
    if (modal_) return;
    try {
        openModal();
        lv_obj_set_style_bg_opa(modal_, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(modal_, col(kBg), 0);
        label(modal_, title, 8, 4, 300, &lv_font_montserrat_14, kAccent);
        lv_obj_t* ta = uiNew(lv_textarea_create, modal_);
        lv_obj_set_pos(ta, 6, 24);
        lv_obj_set_size(ta, 308, 36);
        lv_textarea_set_one_line(ta, true);
        lv_textarea_set_max_length(ta, 40);
        lv_textarea_set_text(ta, initial.c_str());
        lv_obj_t* kb = uiNew(lv_keyboard_create, modal_);
        lv_obj_set_size(kb, kW, 172);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, ta);
        onEvent(kb, LV_EVENT_READY, [this, ta, onDone] {
            std::string text = lv_textarea_get_text(ta);
            closeModal();
            if (onDone) onDone(text);
        });
        onEvent(kb, LV_EVENT_CANCEL, [this] { closeModal(); });
        uiPoolGuard();   // the keyboard is the largest single widget: checked once it is made
    } catch (const UiPoolShort&) {
        modalRefused();
    }
}

// "< 2 / 5 >": the page control of every paged list and menu.
void Ui::pager(lv_obj_t* parent, int x, int y, int page, int pages, std::function<void(int)> turn) {
    lv_obj_t* prev = button(parent, LV_SYMBOL_LEFT, x, y, 40, 30, [turn, page] { turn(page - 1); });
    char text[32];
    snprintf(text, sizeof(text), "%d / %d", page + 1, pages);
    lv_obj_t* l = label(parent, text, x + 42, y + 7, 46, &lv_font_montserrat_12, kMuted);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* next = button(parent, LV_SYMBOL_RIGHT, x + 90, y, 40, 30, [turn, page] { turn(page + 1); });
    setDisabled(prev, page <= 0);
    setDisabled(next, page >= pages - 1);
}

void Ui::go(Screen s) { pending_ = s; }
void Ui::back() { pendingBack_ = true; }

void Ui::goNow(Screen s) {
    if (s != current_) stack_.push_back(current_);
    current_ = s;
    build();
}

void Ui::build() {
    if (calStep_ >= 0) {   // the calibration overlay stays; rebuild when it ends
        pendingRebuild_ = false;
        return;
    }
    // Leaving the simple mode's upload screen in any way switches its Wi-Fi off.
    if (kioskPhoneActive_ && current_ != Screen::KioskPhone) kioskLeavePhone();
    if (current_ != builtScreen_) {
        kioskProblem_.clear();
        builtScreen_ = current_;
    }
    deleteModal();
    pendingMenuPick_ = pendingMenuPage_ = -1;
    menuPick_ = nullptr;
    menuItems_.clear();
    holdEnd();   // a held arrow is about to be deleted: its release would never arrive
    lv_obj_clean(root_);
    handlers_.clear();
    modalHandlers_ = 0;
    images_.clear();
    dscs_.clear();
    for (auto& l : live_) l = nullptr;
    previewImg_ = nullptr;
    // The Picture screen's picture is in the preview bitmap only while that
    // screen shows it: the others draw their previews into it.
    if (current_ != Screen::KioskPicture) {
        kioskPicId_.clear();
        kioskThumb_.clear();
        kioskThumbId_.clear();
        kioskPicWaiting_ = false;
    }
    // The preview bitmap is only kept while a screen shows it (the kiosk's
    // Picture, Style and Draw screens share it: one block that stays put).
    if (current_ != Screen::Convert && current_ != Screen::Prepare && current_ != Screen::Wizard && current_ != Screen::KioskStyle &&
        current_ != Screen::KioskDraw && current_ != Screen::KioskDrawing && current_ != Screen::KioskPicture)
        preview_.clear();
    statusIcons_ = nullptr;
    body_ = nullptr;
    pendingRebuild_ = false;
    // The screen is made with the pool checked before each widget
    // (uiPoolGuard, SOT-UI-017). A pool too short for it gives a notice in its
    // place: LVGL would otherwise write through a null pointer, while the
    // screen is made or, unchecked by anything, while it is drawn.
    poolShort_ = false;
    try {
        switch (current_) {
            case Screen::Main: buildMain(); break;
            case Screen::Browser: buildBrowser(); break;
            case Screen::Detail: buildDetail(); break;
            case Screen::Convert: buildConvert(); break;
            case Screen::Params: buildParams(); break;
            case Screen::Prepare: buildPrepare(); break;
            case Screen::Manual: buildManual(); break;
            case Screen::Drawing: buildDrawing(); break;
            case Screen::Jobs: buildJobs(); break;
            case Screen::Import: buildImport(); break;
            case Screen::Settings: buildSettings(); break;
            case Screen::SettingsPage: buildSettingsPage(); break;
            case Screen::Diagnostics: buildDiagnostics(); break;
            case Screen::Wizard: buildWizard(); break;
            case Screen::KioskPicture: buildKioskPicture(); break;
            case Screen::KioskPhone: buildKioskPhone(); break;
            case Screen::KioskGallery: buildKioskGallery(); break;
            case Screen::KioskStyle: buildKioskStyle(); break;
            case Screen::KioskDraw: buildKioskDraw(); break;
            case Screen::KioskStart: buildKioskStart(); break;
            case Screen::KioskDrawing: buildKioskDrawing(); break;
            case Screen::Shapes: buildShapes(); break;
            default: buildMain();
        }
        refreshLive();
        uiPoolGuard();   // what the last widget and the live values took
        poolShortLogged_ = Screen::Count;
    } catch (const UiPoolShort&) {
        buildPoolShort(uiPoolFree());
    }
}

// The notice in place of a screen the pool is too short for: three widgets,
// made without the check (they are what is shown when the check fails). The
// button is the simple mode's size (SOT-UI-014). When not even these fit the
// pool is beyond use: LVGL's failure handler restarts the device with its
// message, which is what LVGL itself would do a moment later, less cleanly.
void Ui::buildPoolShort(uint32_t freeBytes) {
    lv_obj_clean(root_);
    handlers_.clear();
    modalHandlers_ = 0;
    images_.clear();
    dscs_.clear();
    for (auto& l : live_) l = nullptr;
    previewImg_ = nullptr;
    statusIcons_ = nullptr;
    body_ = nullptr;
    holdButton_ = nullptr;
    poolShort_ = true;
    if (poolShortLogged_ != current_) {   // once per screen, not at every attempt to build it again
        poolShortLogged_ = current_;
        app_.log().logf(LogLevel::Warn, "ui", "display memory short: %u bytes free in one piece before screen '%s' was complete (at least %u must stay free)",
                        static_cast<unsigned>(freeBytes), screenName(current_), static_cast<unsigned>(kUiPoolFloor));
    }
    if (uiPoolFree() < 2048) sot_lvgl_assert_failed();
    lv_obj_t* title = lv_label_create(root_);
    lv_obj_set_pos(title, 12, 20);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, col(kWarn), 0);
    lv_label_set_text(title, "Not enough display memory");
    lv_obj_t* text = lv_label_create(root_);
    lv_obj_set_pos(text, 12, 56);
    lv_obj_set_size(text, 296, 110);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_14, 0);
    lv_label_set_text(text, "This screen cannot be shown: the display's own memory is too full for it. Nothing is lost. Go back and open it again; "
                            "if this stays, switch the device off and on.");
    lv_obj_t* b = lv_button_create(root_);
    lv_obj_set_pos(b, 83, 180);
    lv_obj_set_size(b, 154, 48);
    lv_obj_set_style_bg_color(b, col(kAccent), 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_USER_1);
    lv_obj_t* l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l, col(0x1A1205), 0);
    lv_label_set_text(l, LV_SYMBOL_LEFT " Back");
    lv_obj_center(l);
    // Back: the screen before this one; in the simple mode its first screen.
    const bool kiosk = isKiosk(current_);
    onClick(b, [this, kiosk] {
        if (kiosk) go(kioskHome());
        else back();
    });
}

bool Ui::touchPressed() const {
    for (lv_indev_t* i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
        if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
    return false;
}

void Ui::tick() {
    if (!root_) return;
    if (pendingCloseModal_) {
        pendingCloseModal_ = false;
        deleteModal();
        pendingMenuPick_ = pendingMenuPage_ = -1;
        menuPick_ = nullptr;   // a menu that was closed keeps nothing
        menuItems_.clear();
    }
    // A menu's choice or page turn, after the tap's event: the menu is
    // deleted first, then the choice is carried out (it may open a dialog of
    // its own) or the other page is made.
    if (pendingMenuPick_ >= 0 && modal_) {
        const int pick = pendingMenuPick_;
        pendingMenuPick_ = pendingMenuPage_ = -1;
        deleteModal();
        const std::function<void(int)> chosen = std::move(menuPick_);
        menuPick_ = nullptr;
        menuItems_.clear();
        SOT_GUARD_BEGIN
        if (chosen) chosen(pick);
        SOT_GUARD_END(toast("Not enough memory", kError))
    } else if (pendingMenuPage_ >= 0 && modal_) {
        menuPage_ = pendingMenuPage_;
        pendingMenuPage_ = -1;
        deleteModal();
        buildMenu();
    }
    if (pendingBack_) {
        pendingBack_ = false;
        pending_ = Screen::Count;
        if (!stack_.empty()) {
            current_ = stack_.back();
            stack_.pop_back();
        } else {
            current_ = Screen::Main;
        }
        build();
    } else if (pending_ != Screen::Count) {
        Screen s = pending_;
        pending_ = Screen::Count;
        if (s == Screen::Main) stack_.clear();
        else if (s != current_) stack_.push_back(current_);
        if (stack_.size() > 12) stack_.erase(stack_.begin());
        current_ = s;
        build();
    } else if (pendingRebuild_) {
        build();
    }
    // A held manual arrow stops as soon as it is no longer pressed, even if its release event was lost.
    if (holdButton_ && (current_ != Screen::Manual || !lv_obj_has_state(holdButton_, LV_STATE_PRESSED))) holdEnd();

    calibrationTick();

    const Notice& n = app_.notice();
    if (n.seq != seenNotice_) {
        seenNotice_ = n.seq;
        if (!isKiosk(current_)) {
            toast(n.text, n.level == LogLevel::Error ? kError : n.level == LogLevel::Warn ? kWarn : kOk);
        } else if (n.level != LogLevel::Info) {   // the simple mode shows warnings in its own screen
            kioskProblem_ = n.text;
            if (current_ != Screen::KioskStart) pendingRebuild_ = true;
        }
    }
    const uint64_t now = app_.nowMs();
    if (toast_ && now > toastUntil_) {
        lv_obj_delete(toast_);
        toast_ = nullptr;
    }

    // Screens with live values or in-progress input are refreshed in place;
    // the others are rebuilt when the application state changed.
    const bool liveOnly = current_ == Screen::Manual || current_ == Screen::Drawing || current_ == Screen::Params ||
                          current_ == Screen::Wizard || current_ == Screen::Diagnostics || current_ == Screen::KioskStart ||
                          current_ == Screen::KioskDrawing || current_ == Screen::KioskGallery;   // the gallery reads the card: not on every change
    // Nothing is rebuilt under a finger: the pressed button would be deleted
    // and the tap lost (a preview finishing in the background between the
    // press and the release). The rebuild follows the release.
    const bool pressed = touchPressed();
    if (app_.revision() != seenRevision_ && !pressed) {
        seenRevision_ = app_.revision();
        if (!liveOnly && !modal_) build();
        else refreshLive();
    }
    // A background conversion finished while a live-only screen is shown.
    const bool processingNow = app_.processing();
    // Simple mode: a look chosen while the previous preview was still being prepared.
    if (isKiosk(current_) && kioskWantLook_ >= 0 && !processingNow && !modal_ && !pressed) {
        kioskApplyPending();
        build();
    } else if (wasProcessing_ && !processingNow && !modal_ && !pressed &&
               (current_ == Screen::Wizard || current_ == Screen::KioskStyle || current_ == Screen::KioskDraw)) {
        build();
    }
    if (!pressed) wasProcessing_ = app_.processing();
    if (now - lastLiveMs_ >= 200) {
        lastLiveMs_ = now;
        refreshLive();
        // The Picture screen: its picture once the heap is quiet, its buffer
        // given up when the Wi-Fi comes on. (Followed on every screen: a
        // Wi-Fi switched off on the phone screen is still settling when
        // Picture opens.)
        const bool allowed = kioskPictureAllowed();
        if (current_ == Screen::KioskPicture) kioskPictureBuffer();
        if (current_ == Screen::KioskPicture && !modal_ && !pressed &&
            ((kioskPicWaiting_ && allowed) || (!preview_.empty() && app_.networkStatus().active)))
            build();
        // The phone screen's code follows the access point's stations
        // (SOT-UI-011, REQ-CHAT-20261206-005): the screen is built again
        // when a phone has joined (the address code) and when the last one
        // has left (the join code), so there is one code at a time.
        if (current_ == Screen::KioskPhone && kioskPhoneActive_ && kioskReceived_.empty() && !modal_ && !pressed) {
            const NetworkLinkStatus net = app_.networkStatus();
            if ((net.active && net.clients > 0) != kioskPhoneJoined_) build();
        }
        // A screen that shows the page's address is built again when the
        // page starts or stops answering (SOT-NET-006): the access point
        // being on does not mean that the web server is listening, and an
        // address that answers nobody is not shown.
        const bool showsAddress = (current_ == Screen::KioskPhone && kioskPhoneActive_ && kioskReceived_.empty()) || current_ == Screen::Import ||
                                  (current_ == Screen::SettingsPage && settingsCategory_ == 4) || (current_ == Screen::Wizard && wizardStep_ == 3);
        if (showsAddress && !modal_ && !pressed) {
            const NetworkLinkStatus net = app_.networkStatus();
            const bool page = net.active && net.pageReady;
            if (page != pageShown_) {
                pageShown_ = page;   // also when the builder does not come to ask: never a rebuild on every pass
                build();
            }
        }
    }

    // Backlight: dim after the configured idle time; drawing continues regardless.
    if (panel_ && panel_->supportsBacklight()) {
        const DisplaySettings& d = app_.settings().display;
        const bool idle = d.timeoutSeconds > 0 && lv_display_get_inactive_time(display_) > static_cast<uint32_t>(d.timeoutSeconds) * 1000u;
        if (idle != dimmed_) {
            dimmed_ = idle;
            panel_->setBacklight(idle ? 6 : d.brightness);
        }
    }
}

std::string Ui::statusLine() const {
    const MotionState ms = app_.motion().state();
    const JobState js = app_.jobState();
    if (ms == MotionState::Fault || js == JobState::Fault) return "FAULT";
    if (js == JobState::Running) return "Drawing";
    if (js == JobState::Paused) return "Paused";
    if (app_.shapeActive()) return "Shape";
    if (app_.processing()) return "Working";
    if (ms == MotionState::Uninitialized) return "No motors";
    if (ms != MotionState::Idle) return "Moving";
    return app_.settings().machine.simulated() ? "DEMO" : "Ready";
}

// ---- main screen -----------------------------------------------------------------------------

void Ui::buildMain() {
    lv_obj_t* bar = header("Sketch-O-Tron", false);
    // Back to the simple mode (SOT-UI-015).
    lv_obj_t* simple = button(bar, "Simple mode", 126, 0, 94, kHeader, [this] { go(kioskHome()); }, 3);
    lv_obj_set_style_radius(simple, 0, 0);
    lv_obj_set_style_text_font(lv_obj_get_child(simple, 0), &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(simple, 0), col(kAccent), 0);
    lv_obj_t* c = content();
    // Current artwork and job.
    lv_obj_t* card = panel(c, 6, 6, 308, 84);
    std::string artId = app_.workspace().artworkId;
    if (artId.empty()) artId = app_.currentJob().artworkId;
    const ArtworkMeta* art = app_.library().find(artId);
    if (art) {
        images_.emplace_back(new GrayImage());
        dscs_.emplace_back(new lv_image_dsc_t());
        if (app_.library().loadThumb(art->id, *images_.back()).ok()) grayImage(card, images_.back().get(), dscs_.back().get(), 6, 6, 150);
        label(card, art->name, 110, 6, 190, &lv_font_montserrat_16);
    } else {
        lv_obj_t* ph = panel(card, 6, 6, 96, 72);
        lv_obj_set_style_bg_color(ph, col(kPanelHi), 0);
        lv_obj_t* icon = label(ph, LV_SYMBOL_IMAGE, 0, 0, 0, &lv_font_montserrat_28, kMuted);
        lv_obj_center(icon);
        label(card, "No artwork selected", 110, 6, 190, &lv_font_montserrat_16, kMuted);
    }
    const JobState js = app_.jobState();
    std::string jobText = std::string("Job: ") + jobStateName(js);
    if (app_.hasCurrentJob()) jobText += " - " + app_.currentJob().name;
    label(card, jobText, 110, 28, 192, &lv_font_montserrat_12, js == JobState::Fault || js == JobState::Interrupted ? kWarn : kMuted);
    const bool valid = app_.position().valid();
    const bool restored = valid && app_.position().originSource() == OriginSource::Restored;
    label(card, restored ? "Position: restored" : valid ? "Position: valid" : "Position: not set", 110, 44, 192,
          &lv_font_montserrat_12, valid ? kOk : kWarn);
    StorageUsage u = app_.library().usage();
    label(card, "Storage: " + formatBytes(u.free) + " free, " + std::to_string(u.artworkCount) + " artworks", 110, 60, 192, &lv_font_montserrat_12, kMuted);

    // Primary actions.
    struct Action {
        const char* icon;
        const char* text;
        Screen target;
    };
    const Action actions[5] = {{LV_SYMBOL_IMAGE, "Artwork", Screen::Browser},
                               {LV_SYMBOL_UPLOAD, "Import", Screen::Import},
                               {LV_SYMBOL_GPS, "Manual", Screen::Manual},
                               {LV_SYMBOL_EDIT, "Job", Screen::Jobs},
                               {LV_SYMBOL_SETTINGS, "Settings", Screen::Settings}};
    for (int i = 0; i < 5; i++) {
        Screen target = actions[i].target;
        lv_obj_t* b = button(c, "", 6 + i * 62, 96, 58, 58, [this, target] {
            if (target == Screen::Jobs && app_.drawingActive()) go(Screen::Drawing);
            else go(target);
        });
        lv_obj_clean(b);
        lv_obj_t* ic = label(b, actions[i].icon, 0, 0, 0, &lv_font_montserrat_20, kAccent);
        lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 6);
        lv_obj_t* tx = label(b, actions[i].text, 0, 0, 0, &lv_font_montserrat_12);
        lv_obj_align(tx, LV_ALIGN_BOTTOM_MID, 0, -4);
    }

    // Start Drawing: enabled only for a valid, prepared job on a ready machine.
    if (app_.drawingActive()) {
        button(c, LV_SYMBOL_PLAY "  Drawing in progress", 6, 162, 308, 46, [this] { go(Screen::Drawing); }, 1);
    } else {
        Status blocker = app_.startBlocker();
        lv_obj_t* start = button(c, LV_SYMBOL_PLAY "  Start Drawing", 6, 162, 308, blocker.ok() ? 46 : 30, [this] {
            Status st = app_.startDrawing(kTouchController);
            if (st.ok()) go(Screen::Drawing);
            else report(st);
        }, 1);
        if (!blocker.ok()) {
            setDisabled(start, true);
            label(c, blocker.message, 8, 195, 304, &lv_font_montserrat_12, kMuted);
        }
    }
}

// ---- artwork browser ----------------------------------------------------------------------------

void Ui::buildBrowser() {
    header("Artwork", true);
    lv_obj_t* c = content();
    const char* filters[4] = {"All", "Recent", "Favorites", "Drawn"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t* b = button(c, filters[i], 4 + i * 63, 4, 60, 28, [this, i] {
            browserFilter_ = i;
            browserPage_ = 0;
            rebuild();
        }, i == browserFilter_ ? 1 : 0);
        lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
    }
    auto list = app_.library().filtered(static_cast<ArtworkFilter>(browserFilter_));
    const int perPage = 6;
    const int pages = std::max(1, static_cast<int>((list.size() + perPage - 1) / perPage));
    if (browserPage_ >= pages) browserPage_ = pages - 1;
    lv_obj_t* prev = button(c, LV_SYMBOL_LEFT, 258, 4, 28, 28, [this] { browserPage_--; rebuild(); });
    lv_obj_t* next = button(c, LV_SYMBOL_RIGHT, 288, 4, 28, 28, [this] { browserPage_++; rebuild(); });
    setDisabled(prev, browserPage_ == 0);
    setDisabled(next, browserPage_ >= pages - 1);
    if (list.empty()) {
        label(c, browserFilter_ == 0 ? "The library is empty. Use Import to add images." : "No artwork matches this filter.", 10, 90, 300, &lv_font_montserrat_14, kMuted);
        return;
    }
    for (int i = 0; i < perPage; i++) {
        size_t idx = static_cast<size_t>(browserPage_ * perPage + i);
        if (idx >= list.size()) break;
        const ArtworkMeta* m = list[idx];
        std::string id = m->id;
        lv_obj_t* cell = button(c, "", 5 + (i % 3) * 104, 36 + (i / 3) * 88, 100, 84, [this, id] {
            detailId_ = id;
            go(Screen::Detail);
        }, 3);
        lv_obj_clean(cell);
        images_.emplace_back(new GrayImage());
        dscs_.emplace_back(new lv_image_dsc_t());
        if (app_.library().loadThumb(id, *images_.back()).ok()) {
            lv_obj_t* img = grayImage(cell, images_.back().get(), dscs_.back().get(), 8, 2, 125);
            lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        }
        std::string name = (m->favorite ? std::string(LV_SYMBOL_OK " ") : std::string()) + m->name;
        label(cell, name, 2, 64, 92, &lv_font_montserrat_12, m->processed ? kText : kMuted);
    }
}

// ---- artwork detail -----------------------------------------------------------------------------

void Ui::buildDetail() {
    const ArtworkMeta* m = app_.library().find(detailId_);
    if (!m) {   // deleted meanwhile
        header("Artwork", true);
        content();
        label(body_, "This artwork no longer exists.", 10, 80, 300, nullptr, kMuted);
        return;
    }
    header(m->name.c_str(), true);
    lv_obj_t* c = content();
    images_.emplace_back(new GrayImage());
    dscs_.emplace_back(new lv_image_dsc_t());
    if (app_.library().loadThumb(m->id, *images_.back()).ok()) grayImage(c, images_.back().get(), dscs_.back().get(), 6, 6, 200);
    const int x = 142, w = 174;
    label(c, "Added " + dateText(m->created), x, 6, w, &lv_font_montserrat_12, kMuted);
    label(c, m->processed ? std::string("Method: ") + algorithmLabel(m->settings.algorithm()) : std::string("Original (not converted)"), x, 24, w, &lv_font_montserrat_12);
    label(c, m->processed ? std::string("Style: ") + styleLabel(m->settings.style()) : std::string("Style: -"), x, 40, w, &lv_font_montserrat_12);
    label(c, "Profile: " + (m->processed ? m->settings.name : std::string("-")), x, 56, w, &lv_font_montserrat_12);
    const MachineProfile& mach = app_.settings().machine;
    label(c, "Drawing: " + std::to_string(mach.drawWidth) + " x " + std::to_string(mach.drawHeight) + " units", x, 72, w, &lv_font_montserrat_12);
    const JobSummary* job = m->jobId.empty() ? nullptr : app_.library().findJob(m->jobId);
    label(c, job ? "Job: " + job->name + " (" + formatDuration(job->estimatedSeconds) + ")" : std::string("Job: none saved"), x, 88, w, &lv_font_montserrat_12, job ? kText : kMuted);
    label(c, m->originalFormat.empty() ? std::string("Original: not kept") : "Original: " + m->originalFormat, 6, 108, 130, &lv_font_montserrat_12, kMuted);
    label(c, m->drawnCount ? "Drawn " + std::to_string(m->drawnCount) + "x" : std::string("Never drawn"), x, 108, w, &lv_font_montserrat_12, kMuted);

    std::string id = m->id;
    button(c, "Edit Conversion", 6, 130, 150, 36, [this, id] {
        Status st = app_.selectArtwork(id);
        if (st.ok()) go(Screen::Convert);
        else report(st);
    });
    button(c, "Prepare Drawing", 164, 130, 150, 36, [this, id] {
        Status st = app_.selectArtwork(id);
        if (!st.ok()) { report(st); return; }
        wantPathAfter_ = false;
        if (!app_.workspace().hasPath) startProcessing(true);
        go(Screen::Prepare);
    }, 1);
    button(c, "Select", 6, 172, 98, 36, [this, id] {
        Status st = app_.selectArtwork(id);
        if (st.ok()) go(Screen::Main);
        else report(st);
    });
    const bool fav = m->favorite;
    button(c, fav ? LV_SYMBOL_OK " Favorite" : "Favorite", 110, 172, 98, 36, [this, id, fav] {
        report(app_.library().setFavorite(id, !fav));
        app_.touchRevision();
    });
    std::string name = m->name;
    const bool hasJob = job != nullptr;
    std::string jobId = m->jobId;
    button(c, "More " LV_SYMBOL_DOWN, 216, 172, 98, 36, [this, id, name, hasJob, jobId] {
        std::vector<std::string> items = {"Rename", "Duplicate", "Reprocess", "Save as New Version", "Delete"};
        if (hasJob) items.push_back("Load Saved Job");
        menu("Artwork", items, [this, id, name, jobId](int pick) {
            if (pick == 0) {
                textInput("Rename artwork", name, [this, id](const std::string& text) {
                    report(app_.library().rename(id, text));
                    app_.touchRevision();
                });
            } else if (pick == 1) {
                ArtworkMeta copy;
                Status st = app_.library().duplicate(id, "", app_.platform().clock->unixTime(), nullptr, copy);
                report(st);
                if (st.ok()) {
                    detailId_ = copy.id;
                    app_.touchRevision();
                }
            } else if (pick == 2) {
                Status st = app_.selectArtwork(id);
                if (st.ok()) {
                    startProcessing(true);
                    go(Screen::Prepare);
                } else {
                    report(st);
                }
            } else if (pick == 3) {
                ArtworkMeta copy;
                Status st = app_.selectArtwork(id);
                if (st.ok()) st = app_.library().duplicate(id, name + " v2", app_.platform().clock->unixTime(), &app_.workspace().settings, copy);
                report(st);
                if (st.ok()) {
                    detailId_ = copy.id;
                    app_.touchRevision();
                }
            } else if (pick == 4) {
                confirm("Delete artwork?", "'" + name + "' will be removed from the library. Saved jobs are kept.", "Delete", [this, id] {
                    Status st = app_.deleteArtwork(id);
                    report(st);
                    if (st.ok()) back();
                });
            } else if (pick == 5) {
                Status st = app_.loadJob(jobId);
                if (st.ok()) go(Screen::Prepare);
                else report(st);
            }
        });
    });
}

// ---- jobs -------------------------------------------------------------------------------------

void Ui::buildJobs() {
    header("Drawing Jobs", true);
    lv_obj_t* c = content();
    const JobState js = app_.jobState();
    lv_obj_t* cur = panel(c, 6, 6, 308, 52);
    label(cur, app_.hasCurrentJob() ? app_.currentJob().name : std::string("No current job"), 8, 6, 200, &lv_font_montserrat_16, app_.hasCurrentJob() ? kText : kMuted);
    label(cur, std::string("State: ") + jobStateName(js), 8, 30, 200, &lv_font_montserrat_12, js == JobState::Interrupted || js == JobState::Fault ? kWarn : kMuted);
    if (app_.hasCurrentJob() || app_.workspace().hasPath) button(cur, "Open", 222, 8, 78, 36, [this] { go(Screen::Prepare); }, 1);
    if (js == JobState::Fault) button(cur, "Clear fault", 130, 8, 86, 36, [this] { report(app_.clearMotionFault()); });

    const auto& jobs = app_.library().jobs();
    if (jobs.empty()) {
        label(c, "No saved jobs yet. Prepare a drawing from the artwork library.", 10, 80, 300, &lv_font_montserrat_12, kMuted);
        return;
    }
    // The saved jobs, kJobsPerPage to a page: only the page's rows are made, so
    // the screen takes the same from LVGL's pool with 4 jobs and with 64
    // (SOT-UI-017). A row is a button and three labels, about 1,180 bytes of
    // the device's pool; one for every job in a scrolling list left nothing to
    // draw the screen with at 19 jobs, and the board restarted
    // (REQ-CRASH-20261206-002).
    const int n = static_cast<int>(jobs.size());
    const int pages = (n + kJobsPerPage - 1) / kJobsPerPage;
    jobsPage_ = clampT(jobsPage_, 0, pages - 1);   // jobs were deleted: the last page that exists
    for (int i = 0; i < kJobsPerPage; i++) {
        const int idx = jobsPage_ * kJobsPerPage + i;
        if (idx >= n) break;
        const JobSummary& j = jobs[static_cast<size_t>(idx)];
        std::string id = j.id, name = j.name;
        lv_obj_t* b = button(c, "", 6, 62 + i * 39, 308, 36, [this, id, name] {
            menu(name, {"Load", "Delete"}, [this, id, name](int pick) {
                if (pick == 0) {
                    Status st = app_.loadJob(id);
                    if (st.ok()) go(Screen::Prepare);
                    else report(st);
                } else {
                    confirm("Delete job?", "'" + name + "' will be removed.", "Delete", [this, id] { report(app_.deleteJob(id)); });
                }
            });
        });
        lv_obj_clean(b);
        label(b, j.name, 6, 0, 190, &lv_font_montserrat_14);
        label(b, std::to_string(j.pointCount ? j.pointCount - 1 : 0) + " moves, " + formatDuration(j.estimatedSeconds), 6, 17, 220, &lv_font_montserrat_12, kMuted);
        lv_obj_t* style = label(b, j.style, 204, 2, 94, &lv_font_montserrat_12, kAccent);
        lv_obj_set_style_text_align(style, LV_TEXT_ALIGN_RIGHT, 0);
    }
    if (pages > 1) pager(c, 6, 180, jobsPage_, pages, [this](int p) { jobsPage_ = p; rebuild(); });
    lv_obj_t* count = label(c, std::to_string(n) + " of " + std::to_string(kMaxJobs) + " jobs", 150, 187, 164, &lv_font_montserrat_12, kMuted);
    lv_obj_set_style_text_align(count, LV_TEXT_ALIGN_RIGHT, 0);
}

// ---- import ------------------------------------------------------------------------------------

// The access point being on does not mean that the browser page answers at
// its address: the web server is started with it and may not be listening
// (yet). Every screen that shows the address asks here and shows it only
// when the page answers (SOT-NET-006, REQ-CHAT-20261206-011); what it was
// built for is kept, and tick() builds it again when that changes.
bool Ui::pageAnswers(const NetworkLinkStatus& n) {
    pageShown_ = n.active && n.pageReady;
    return pageShown_;
}

void Ui::buildImport() {
    header("New Image", true);
    lv_obj_t* c = content();
    NetworkLinkStatus n = app_.networkStatus();
    const bool page = pageAnswers(n);
    lv_obj_t* msg = uiNew(lv_label_create, c);
    lv_obj_set_pos(msg, 10, 8);
    lv_obj_set_width(msg, 300);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_12, 0);
    lv_label_set_text(msg, "New images are added from a phone or computer over the device's own Wi-Fi. "
                           "Nothing else needs Wi-Fi: the library, conversion and drawing all work without it.");
    lv_obj_t* box = panel(c, 6, 70, 308, 84);
    if (!n.supported) {
        label(box, "Wi-Fi is not available on this device.", 8, 10, 290, &lv_font_montserrat_14, kWarn);
    } else if (n.active) {
        label(box, "1. Join Wi-Fi: " + n.ssid + " (open)", 8, 6, 292, &lv_font_montserrat_14);
        // The address only while the page answers at it (SOT-NET-006).
        if (page) label(box, "2. Browse to: http://" + n.address, 8, 28, 292, &lv_font_montserrat_14, kAccent);
        else label(box, "2. The page is starting. One moment.", 8, 28, 292, &lv_font_montserrat_14, kWarn);
        label(box, std::to_string(n.clients) + " device(s) connected. The network has no password.", 8, 54, 292, &lv_font_montserrat_12, kMuted);
    } else {
        label(box, "Wi-Fi is off.", 8, 10, 290, &lv_font_montserrat_14, kMuted);
        label(box, "The access point is open (no password).", 8, 34, 290, &lv_font_montserrat_12, kMuted);
    }
    if (n.supported) {
        const bool on = n.active;
        button(c, on ? "Turn Wi-Fi Off" : "Turn Wi-Fi On", 6, 164, 150, 40, [this, on] { report(app_.setNetworkEnabled(!on)); }, on ? 0 : 1);
    }
    button(c, "Browse Artwork", 164, 164, 150, 40, [this] { go(Screen::Browser); });
}

}  // namespace sot
