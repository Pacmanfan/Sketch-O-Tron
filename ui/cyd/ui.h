// Sketch-O-Tron — touchscreen interface (UI Manager, section 4.1 B / 6).
//
// Portable LVGL code: the firmware and the desktop simulator create an LVGL
// display + pointer device and hand them to this class, so the device and
// the simulator show the same interface. The UI only reads state from, and
// issues commands to, the Application; it never touches motion or storage
// directly and does no timing-critical work.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "application/app.h"
#include "lvgl.h"

namespace sot {

enum class Screen {
    Main = 0,
    Browser,
    Detail,
    Convert,
    Params,
    Prepare,
    Manual,
    Drawing,
    Jobs,
    Import,
    Settings,
    SettingsPage,
    Diagnostics,
    Wizard,
    // Simple (kiosk) mode, ui_kiosk.cpp (SOT-UI-010..015)
    KioskPicture,
    KioskPhone,
    KioskGallery,      // the built-in gallery on the memory card (SOT-GAL-004)
    KioskStyle,
    KioskDraw,
    KioskStart,
    KioskDrawing,
    // Full interface: shapes around the stylus, opened from Manual (SOT-UI-005, ADR-000223)
    Shapes,
    Count
};

// Time the gear of the kiosk's stage strip must be held to unlock the full interface.
constexpr uint32_t kUnlockHoldMs = 2000;

const char* screenName(Screen s);

// ---- LVGL's pool (SOT-UI-017, ADR-000224) ----------------------------------
// The widgets live in LVGL's own pool (LV_MEM_SIZE, 28 KB on the device), and
// LVGL does not survive an empty one: while a screen is drawn it writes
// through the null pointer a failed allocation gives. Two rules keep the pool
// from running out. No list grows with what is stored: only one page of
// rows is ever made (kJobsPerPage, kMenuPerPage, the four rows of the
// settings lists). And this much of the pool stays free in one piece: what a
// built screen may still need. Drawing takes at most 2,864 bytes beside the
// widgets (a scaled picture's line buffer of 4 display lines, 2,560 bytes,
// and its draw task) and a notice over the screen 624 bytes (figures of the
// 32-bit device-pool build, docs/PERFORMANCE.md). What is made between two
// checks is one widget, below 1.5 KB (the keyboard is the largest); the two
// larger things, a QR code's first buffer and the log page's text, are told
// to the check (`more`). The pool therefore never has less than 2.5 KB free
// while a screen is made.
constexpr uint32_t kUiPoolFloor = 4096;
constexpr int kJobsPerPage = 3;   // saved jobs on the Jobs screen
constexpr int kMenuPerPage = 4;   // choices of a menu
// Bytes of the pool free in one piece.
uint32_t uiPoolFree();
// Thrown by uiPoolGuard(); caught by Ui::build() and by every function LVGL
// calls back, never passed through LVGL's own (C) frames.
struct UiPoolShort {};
// Called before a widget is made: throws UiPoolShort when less than the
// floor, and `more` for a widget that takes more than 1.5 KB, is free.
void uiPoolGuard(uint32_t more = 0);
// A widget made by LVGL's `create`, after the check. Every widget of this
// interface is made through it (or through the helpers of Ui, which use it),
// except the notices that are shown when the pool is short.
inline lv_obj_t* uiNew(lv_obj_t* (*create)(lv_obj_t*), lv_obj_t* parent, uint32_t more = 0) {
    uiPoolGuard(more);
    return create(parent);
}

class Ui {
public:
    Ui(Application& app, IDisplay* panel);
    ~Ui();

    // Builds the interface on the given LVGL display (320x240 landscape).
    void begin(lv_display_t* display);
    // Call from the main loop after lv_timer_handler(): applies pending
    // navigation, refreshes live values, shows notices, dims the backlight.
    void tick();

    Screen current() const { return current_; }
    void go(Screen s);                 // deferred to the next tick()
    void back();
    // Test/automation helpers.
    void goNow(Screen s);
    int settingsCategory() const { return settingsCategory_; }
    void setSettingsCategory(int c) { settingsCategory_ = c; listPage_ = 0; }
    void setListPage(int page) { listPage_ = page; }
    int listPageCount() const { return listPages(current_ == Screen::Diagnostics ? 1 : 0); }
    void setWizardStep(int s) { wizardStep_ = s; }
    bool modalOpen() const { return modal_ != nullptr; }
    // The pool was too short for the current screen: a notice is shown in its place (SOT-UI-017).
    bool poolShort() const { return poolShort_; }
    int jobsPage() const { return jobsPage_; }
    // Touch calibration (ui_touchcal.cpp). Without a calibrator the panel
    // needs none and the setting is shown as not needed.
    void setTouchCalibrator(ITouchCalibrator* calibrator);
    void startTouchCalibration();
    int calibrationStep() const { return calStep_; }   // -1 idle, 0..3 targets, 4 confirm
    // Simple (kiosk) mode.
    static bool isKiosk(Screen s);
    Screen kioskHome() const;               // where the kiosk starts (drawing screen while drawing)
    bool kioskErased() const { return kioskErased_; }
    // Test helpers: the screen's object tree and the preview the screen shows.
    lv_obj_t* rootObject() const { return root_; }
    const GrayImage& previewImage() const { return preview_; }
    // The Picture screen's stored picture: in the preview buffer, while it is shown (else the thumbnail stands in).
    bool kioskPictureShown() const { return !kioskPicId_.empty() && !preview_.empty(); }
    const GrayImage& previewBuffer() const { return preview_; }

private:
    typedef std::function<void()> Fn;
    // ---- framework (ui.cpp) ----
    void build();
    lv_obj_t* header(const char* title, bool withBack);
    lv_obj_t* content();
    lv_obj_t* button(lv_obj_t* parent, const char* text, int x, int y, int w, int h, Fn fn, int kind = 0);
    lv_obj_t* label(lv_obj_t* parent, const std::string& text, int x, int y, int w = 0, const lv_font_t* font = nullptr, uint32_t color = 0);
    lv_obj_t* panel(lv_obj_t* parent, int x, int y, int w, int h);
    void onClick(lv_obj_t* obj, Fn fn);
    void onEvent(lv_obj_t* obj, lv_event_code_t code, Fn fn);
    void setDisabled(lv_obj_t* obj, bool disabled);
    lv_obj_t* grayImage(lv_obj_t* parent, GrayImage* img, lv_image_dsc_t* dsc, int x, int y, int scalePercent = 100);
    void toast(const std::string& text, uint32_t color);
    void report(const Status& st);                 // shows an error (or nothing when ok)
    void confirm(const std::string& title, const std::string& message, const char* okText, Fn onOk);
    void menu(const std::string& title, const std::vector<std::string>& items, std::function<void(int)> onPick);
    void textInput(const std::string& title, const std::string& initial, std::function<void(const std::string&)> onDone);
    void closeModal();
    // A dialog over the screen: opened (the backdrop), deleted with the handlers
    // made for it, and given up when the pool is too short for it.
    void openModal();
    void deleteModal();
    void modalRefused();
    void buildMenu();
    // "< 2 / 5 >": two buttons and the page between them, 130 x 30 px.
    void pager(lv_obj_t* parent, int x, int y, int page, int pages, std::function<void(int)> turn);
    // The notice shown in place of a screen the pool is too short for.
    void buildPoolShort(uint32_t freeBytes);
    void rebuild() { pendingRebuild_ = true; }
    static void eventTrampoline(lv_event_t* e);

    // ---- screens ----
    void buildMain();
    void buildBrowser();
    void buildDetail();
    void buildConvert();
    void buildParams();
    void buildPrepare();
    void buildManual();
    // Manual arrows: the stylus moves while an arrow is held (Application::jogToward)
    // and decelerates to a stop when it is released (stopManual).
    void holdStart(lv_obj_t* button, int dx, int dy, bool reportErrors);
    void holdEnd();
    // Shapes: pick a shape and a size, draw it around the stylus (Application::drawShape).
    void buildShapes();
    void shapePreview(GrayImage& out);
    void buildDrawing();
    void buildJobs();
    void buildImport();
    void buildSettings();
    void buildSettingsPage();
    void buildDiagnostics();
    void buildWizard();
    // ---- simple (kiosk) mode (ui_kiosk.cpp) ----
    void buildKioskPicture();
    void buildKioskPhone();
    void buildKioskGallery();
    void openGallery();
    void kioskGalleryDetail(lv_obj_t* c);
    void kioskGalleryPager(lv_obj_t* c, Fn back, int page, int pages, std::function<void(int)> turn);
    void buildKioskStyle();
    void buildKioskDraw();
    void buildKioskStart();
    void buildKioskDrawing();
    lv_obj_t* kioskBody();
    void kioskStrip(int stage);              // 0..2 = Picture/Style/Draw, -1 = drawing
    lv_obj_t* kioskButton(lv_obj_t* parent, const char* text, int x, int y, int w, int h, Fn fn, int kind, const lv_font_t* font);
    lv_obj_t* kioskTile(lv_obj_t* parent, int x, int y, int w, int h, const std::string& caption, const std::string& value, uint32_t valueColor, Fn fn);
    void kioskShowPreview(lv_obj_t* holder);
    void kioskSetLook(int look, const int choice[3]);
    void kioskApplyPending();
    void kioskLeavePhone();
    // Whether the browser page answers at the access point's address: asked
    // by every screen that shows the address, which shows it only then
    // (SOT-NET-006). tick() builds such a screen again when the answer changes.
    bool pageAnswers(const NetworkLinkStatus& n);
    // True while the heap is quiet enough for the Picture screen to read its
    // 160 px picture: no conversion, Wi-Fi off, and neither has changed for a
    // moment (kPictureSettleMs).
    bool kioskPictureAllowed();
    void kioskPictureBuffer();
    bool estimateReliable() const;
    void refreshLive();
    void updatePreview();
    void startProcessing(bool withPath);
    void settingRow(lv_obj_t* list, const std::string& name, const std::string& value, Fn minus, Fn plus, bool available = true);
    void infoRow(lv_obj_t* list, const std::string& name, const std::string& value, uint32_t color = 0);
    bool nextRow(int& y);                 // false: this row is on another page
    void listPager(lv_obj_t* parent, int x, int extraPages = 0);
    int listPages(int extraPages = 0) const;
    void applySettings(const Settings& s);
    void calibrationShow();
    void calibrationOverlay();            // the widgets of the overlay; throws UiPoolShort
    void calibrationTick();
    bool touchPressed() const;   // a pointer is pressed now (no rebuild under a finger)
    void calibrationEnd(const std::string& message, uint32_t color);
    std::string statusLine() const;

    Application& app_;
    IDisplay* panel_;
    lv_display_t* display_ = nullptr;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* body_ = nullptr;
    lv_obj_t* statusIcons_ = nullptr;
    lv_obj_t* modal_ = nullptr;
    lv_obj_t* toast_ = nullptr;
    uint64_t toastUntil_ = 0;
    std::vector<std::unique_ptr<Fn>> handlers_;
    std::vector<Screen> stack_;
    Screen current_ = Screen::Main;
    Screen pending_ = Screen::Count;
    bool pendingBack_ = false;
    bool pendingRebuild_ = false;
    bool pendingCloseModal_ = false;
    // The dialog's handlers start here in handlers_: they go with the dialog.
    size_t modalHandlers_ = 0;
    // A menu (ui.cpp): its choices are shown kMenuPerPage at a time; a choice
    // and a page turn are carried out by tick(), after the tap's event.
    std::string menuTitle_;
    std::vector<std::string> menuItems_;
    std::function<void(int)> menuPick_;
    int menuPage_ = 0;
    int pendingMenuPick_ = -1;
    int pendingMenuPage_ = -1;
    bool poolShort_ = false;            // the notice stands in for the current screen
    Screen poolShortLogged_ = Screen::Count;   // the screen whose lack was logged last
    uint32_t seenRevision_ = 0;
    uint32_t seenNotice_ = 0;
    uint64_t lastLiveMs_ = 0;
    bool dimmed_ = false;

    // screen state
    std::string detailId_;
    int browserFilter_ = 0;
    int browserPage_ = 0;
    int jobsPage_ = 0;                  // page of the Jobs screen's list
    int previewMode_ = 1;               // 0 before, 1 after, 2 path
    lv_obj_t* holdButton_ = nullptr;    // the manual arrow held down while its move runs
    int jogSpeed_ = 60;
    int shapeKind_ = 0;                 // ShapeKind chosen on the Shapes screen
    int shapeSizeMm_ = 40;              // its size (width) in millimetres
    bool shapeSeenActive_ = false;      // the Shapes screen was built while a shape was being drawn
    int settingsCategory_ = 0;
    int wizardStep_ = 0;
    // Paged lists: long lists are shown four rows at a time, which bounds the
    // number of LVGL objects (the device's LVGL pool is small; SOT-UI-017).
    int listPage_ = 0;
    int rowIndex_ = 0;
    int rowsShown_ = 0;
    bool wasProcessing_ = false;
    bool wantPathAfter_ = false;
    // images shown by the current screen (LVGL references the pixel data)
    std::vector<std::unique_ptr<GrayImage>> images_;
    std::vector<std::unique_ptr<lv_image_dsc_t>> dscs_;
    GrayImage preview_;
    lv_image_dsc_t previewDsc_;
    lv_obj_t* previewImg_ = nullptr;
    uint32_t previewRevision_ = 0xFFFFFFFFu;
    // touch calibration
    ITouchCalibrator* calibrator_ = nullptr;
    TouchCalibration appliedCal_;       // what the calibrator currently uses (stored value)
    TouchCalibration calNew_;
    RawTouch calRaw_[4];
    int calStep_ = -1;
    int calSamples_ = 0;
    long calSumU_ = 0, calSumV_ = 0;
    bool calReleased_ = false;
    bool calKeep_ = false;
    uint64_t calDeadline_ = 0;
    // live widgets (valid for the current screen only)
    lv_obj_t* live_[12] = {nullptr};
    // simple (kiosk) mode: presentation state only; the drawing state is the Application's
    int kioskIndex_ = -1;                  // picture shown on Picture (-1: the selected one)
    bool kioskStartPreview_ = false;       // Style: prepare the preview when it opens
    int kioskWantLook_ = -1;               // a look chosen while a preview was still being prepared
    int kioskWantChoice_[3] = {0, 0, 0};
    bool kioskErased_ = false;             // "the screen is shaken clean" (the user's word, not a measurement)
    int32_t kioskErasedAt_[2] = {0, 0};    // motor position when it was given: any movement withdraws it
    bool kioskPhoneActive_ = false;        // the upload screen switched Wi-Fi on
    bool kioskPhoneJoined_ = false;        // the upload screen was built for a phone on the access point (the address code, not the join code)
    bool pageShown_ = false;               // the screen that shows the page's address was built for a page that answers (SOT-NET-006)
    uint32_t kioskImportSeen_ = 0;         // last import event already handled on the upload screen
    std::string kioskReceived_;            // artwork received on the upload screen
    std::string kioskProblem_;             // a reason shown on the current kiosk screen
    int kioskGalCategory_ = -1;            // gallery: the category shown (-1: the list of categories)
    int kioskGalCategoryPage_ = 0;         // gallery: page of the list of categories
    int kioskGalPage_ = 0;                 // gallery: page of the category's pictures
    std::string kioskGalPick_;             // gallery: the picture shown large (empty: none)
    uint64_t gearPressMs_ = 0;
    bool gearFired_ = false;
    int kioskSeenJob_ = -1;                // job state the drawing screen was built for
    Screen builtScreen_ = Screen::Count;   // the screen built last (kiosk notices belong to one screen)
    // The Picture screen's stored picture (up to 160 x 160, 25.6 KB): kept
    // between rebuilds and read only while the heap is quiet, so that it never
    // lands inside the block a conversion or the Wi-Fi is using (on the board
    // it was read again on every rebuild, in the middle of a free 56 KB block
    // after a conversion or a Wi-Fi cycle; REQ-CHAT-20261205-017). Meanwhile
    // the 64 x 48 thumbnail stands in.
    std::string kioskPicId_;               // the picture preview_ holds for the Picture screen (empty: none)
    GrayImage kioskThumb_;                 // the stand-in, the store's cached thumbnail: the store (a memory
    std::string kioskThumbId_;             // card) is not read while a conversion or the Wi-Fi is busy
    bool kioskPicWaiting_ = false;         // the thumbnail stands in: rebuild once the heap is quiet
    bool lastNetActive_ = false;           // the Wi-Fi state seen last
    uint64_t heapQuietAt_ = 0;             // no conversion or Wi-Fi change since this long before it
    bool kioskBufTried_ = false;           // the Picture screen's buffer was made again (or tried) since the Wi-Fi went off
};

// Colours of the design system (graphite + amber).
namespace theme {
constexpr uint32_t kBg = 0x17191C;
constexpr uint32_t kPanel = 0x24272C;
constexpr uint32_t kPanelHi = 0x30343B;
constexpr uint32_t kText = 0xF2F2F2;
constexpr uint32_t kMuted = 0x9AA0A8;
constexpr uint32_t kAccent = 0xFF9A1F;
constexpr uint32_t kAccentDark = 0xB86A0C;
constexpr uint32_t kOk = 0x4CC38A;
constexpr uint32_t kWarn = 0xF2C14E;
constexpr uint32_t kError = 0xE5484D;
constexpr uint32_t kScreen = 0xC9CCC6;   // the "magic screen" grey of previews
}  // namespace theme

}  // namespace sot
