// Sketch-O-Tron touchscreen UI — conversion workstation, parameter list,
// drawing preparation, manual control and drawing execution screens.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/util.h"
#include "ui.h"

namespace sot {

using namespace theme;

namespace {
const int kPrevW = 168, kPrevH = 120;
lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

std::vector<std::string> splitChoices(const char* choices) {
    std::vector<std::string> out;
    std::string all = choices ? choices : "";
    size_t pos = 0;
    while (pos <= all.size() && !all.empty()) {
        size_t bar = all.find('|', pos);
        if (bar == std::string::npos) bar = all.size();
        out.push_back(all.substr(pos, bar - pos));
        pos = bar + 1;
    }
    return out;
}

std::string paramValueText(const ParamInfo& p, int v) {
    if (p.choices) {
        auto c = splitChoices(p.choices);
        return v >= 0 && v < static_cast<int>(c.size()) ? c[static_cast<size_t>(v)] : std::to_string(v);
    }
    char buf[24];
    if (!strcmp(p.unit, "x0.01")) snprintf(buf, sizeof(buf), "%.2f", v / 100.0);
    else if (!strncmp(p.unit, "x0.1", 4)) snprintf(buf, sizeof(buf), "%.1f", v / 10.0);
    else snprintf(buf, sizeof(buf), "%d%s", v, !strcmp(p.unit, "%") ? "%" : "");
    return buf;
}
}  // namespace

void Ui::startProcessing(bool withPath) {
    Status st = app_.startProcessing(withPath);
    report(st);
    wasProcessing_ = app_.processing();
}

// Fills preview_ (a fixed 168x120 view) from the workspace for the selected
// mode: 0 = before (framed, adjusted image), 1 = after (converted image),
// 2 = the actual connected drawing path.
void Ui::updatePreview() {
    const Workspace& ws = app_.workspace();
    // The buffer is asked for only where the heap has its room: this runs
    // whenever the preview changes, and an attempt the heap refuses is one
    // more failed allocation each time.
    if (preview_.empty() && (app_.pictureRoom() < static_cast<size_t>(kPrevW) * kPrevH || !preview_.create(kPrevW, kPrevH, 0xC9))) return;
    memset(preview_.data(), 0xC9, preview_.size());
    if (app_.processing()) return;   // the workspace is being replaced
    if (previewMode_ == 2) {
        if (ws.hasPath) {
            ws.path.render(ws.drawWidth, ws.drawHeight, preview_);
        } else if (!ws.savedJobId.empty()) {
            std::unique_ptr<IReadStream> in = app_.library().openJob(ws.savedJobId);
            if (in) renderJobStream(*in, preview_);
        }
    } else if (ws.hasConversion) {
        // On the device the images were written to the internal store when
        // the conversion ended: read back for the preview only.
        GrayImage src, scaled;
        if (app_.convertedImage(previewMode_ == 0, src).ok() && resizeImage(src, kPrevW, kPrevH, scaled).ok()) preview_ = std::move(scaled);
    } else if (!ws.artworkId.empty()) {
        // Nothing converted yet: show the stored artwork. Read whole when a
        // block holds it, else smaller (ADR-000229); and when not even the
        // copy at the view's size has room, a row at a time straight into
        // the view, which then is not enlarged.
        bool shown = false;
        {
            GrayImage img, scaled;
            if (app_.library().loadImageFitting(ws.artworkId, Application::pictureRoomOf, &app_, img).ok()) {
                double f = std::min(static_cast<double>(kPrevW) / img.width(), static_cast<double>(kPrevH) / img.height());
                int w = std::max(1, static_cast<int>(img.width() * f)), h = std::max(1, static_cast<int>(img.height() * f));
                if (resizeImage(img, w, h, scaled).ok()) {
                    for (int y = 0; y < h; y++) memcpy(&preview_.at((kPrevW - w) / 2, (kPrevH - h) / 2 + y), &scaled.data()[static_cast<size_t>(y) * static_cast<size_t>(w)], static_cast<size_t>(w));
                    shown = true;
                }
            }
        }
        if (!shown) (void)app_.library().loadImageInto(ws.artworkId, preview_, 0xC9);
    }
}

// ---- conversion workstation --------------------------------------------------------------------

void Ui::buildConvert() {
    header("Convert", true);
    lv_obj_t* c = content();
    const Workspace& ws = app_.workspace();
    if (ws.artworkId.empty()) {
        label(c, "Select an artwork from the library first.", 10, 80, 300, nullptr, kMuted);
        button(c, "Browse Artwork", 85, 110, 150, 40, [this] { go(Screen::Browser); }, 1);
        return;
    }
    if (previewMode_ == 2 && !ws.hasPath) previewMode_ = 1;
    updatePreview();
    previewImg_ = grayImage(c, &preview_, &previewDsc_, 6, 6);
    const char* modes[3] = {"Before", "After", "Path"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t* b = button(c, modes[i], 6 + i * 57, 130, 54, 26, [this, i] {
            previewMode_ = i;
            rebuild();
        }, i == previewMode_ ? 1 : 0);
        lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
        if (i == 2 && !ws.hasPath) setDisabled(b, true);
    }
    // Profile / algorithm / style pickers.
    const int x = 180, w = 134;
    label(c, "Profile", x, 2, w, &lv_font_montserrat_12, kMuted);
    button(c, ws.settings.name.c_str(), x, 16, w, 28, [this] {
        std::vector<std::string> names;
        for (const auto& p : app_.settingsStore().allProfiles()) names.push_back(p.name);
        menu("Conversion profile", names, [this, names](int pick) { report(app_.applyProfile(names[static_cast<size_t>(pick)])); });
    });
    label(c, "Algorithm", x, 46, w, &lv_font_montserrat_12, kMuted);
    button(c, algorithmLabel(ws.settings.algorithm()), x, 60, w, 28, [this] {
        // "SVG lines" only for a picture that has them (an SVG artwork).
        const ArtworkMeta* art = app_.library().find(app_.workspace().artworkId);
        const bool vector = art && art->isVector();
        std::vector<std::string> names;
        std::vector<int> ids;
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
            if (static_cast<Algorithm>(a) == Algorithm::Vector && !vector) continue;
            names.push_back(algorithmLabel(static_cast<Algorithm>(a)));
            ids.push_back(a);
        }
        menu("Algorithm", names, [this, ids](int pick) {
            ConversionSettings s = app_.workspace().settings;
            s.set(Param::Algorithm, ids[static_cast<size_t>(pick)]);
            // Keep the pair valid: fall back to a style that can draw this algorithm.
            s.set(Param::Style, static_cast<int>(compatibleStyle(s.algorithm(), s.style())));
            s.name = "Custom";
            report(app_.setWorkingSettings(s));
        });
    });
    label(c, "Drawing style", x, 90, w, &lv_font_montserrat_12, kMuted);
    button(c, styleLabel(ws.settings.style()), x, 104, w, 28, [this] {
        std::vector<std::string> names;
        std::vector<int> ids;
        Algorithm a = app_.workspace().settings.algorithm();
        for (int s = 0; s < static_cast<int>(Style::Count); s++)
            if (isCompatible(a, static_cast<Style>(s))) {
                names.push_back(styleLabel(static_cast<Style>(s)));
                ids.push_back(s);
            }
        menu("Style for this algorithm", names, [this, ids](int pick) {
            ConversionSettings s = app_.workspace().settings;
            s.set(Param::Style, ids[static_cast<size_t>(pick)]);
            s.name = "Custom";
            report(app_.setWorkingSettings(s));
        });
    });
    button(c, LV_SYMBOL_SETTINGS " Adjust", x, 136, w, 28, [this] {
        listPage_ = 0;
        go(Screen::Params);
    });

    if (app_.processing()) {
        lv_obj_t* bar = uiNew(lv_bar_create, c);
        lv_obj_set_pos(bar, 6, 176);
        lv_obj_set_size(bar, 220, 14);
        lv_obj_set_style_bg_color(bar, col(kPanelHi), 0);
        lv_obj_set_style_bg_color(bar, col(kAccent), LV_PART_INDICATOR);
        live_[0] = bar;
        live_[1] = label(c, "Processing...", 6, 194, 220, &lv_font_montserrat_12, kMuted);
        button(c, "Cancel", 234, 172, 80, 36, [this] { app_.cancelProcessing(); });
    } else {
        button(c, "Preview", 6, 172, 98, 36, [this] {
            previewMode_ = 1;
            startProcessing(false);
        });
        button(c, "Draw Path", 110, 172, 98, 36, [this] {
            previewMode_ = 2;
            startProcessing(true);
        });
        lv_obj_t* next = button(c, "Next " LV_SYMBOL_RIGHT, 216, 172, 98, 36, [this] { go(Screen::Prepare); }, 1);
        setDisabled(next, !ws.hasPath);
    }
}

// ---- parameter list ------------------------------------------------------------------------------

bool Ui::nextRow(int& y) {
    const int index = rowIndex_++;
    if (index / 4 != listPage_) return false;
    y = rowsShown_++ * 44;
    return true;
}

int Ui::listPages(int extraPages) const { return std::max(1, (rowIndex_ + 3) / 4 + extraPages); }

// "< 2 / 5 >" below a paged list (the page control itself: Ui::pager).
void Ui::listPager(lv_obj_t* parent, int x, int extraPages) {
    const int pages = listPages(extraPages);
    if (listPage_ >= pages) {   // rows disappeared (settings changed): show the last page
        listPage_ = pages - 1;
        rebuild();
    }
    pager(parent, x, 180, listPage_, pages, [this](int p) { listPage_ = p; rebuild(); });
}

void Ui::settingRow(lv_obj_t* list, const std::string& name, const std::string& value, Fn minus, Fn plus, bool available) {
    int y;
    if (!nextRow(y)) return;
    lv_obj_t* row = panel(list, 0, y, 308, 40);
    label(row, name, 8, 3, 198, &lv_font_montserrat_12, kMuted);
    label(row, value, 8, 19, 198, &lv_font_montserrat_14, available ? kText : 0x6B7078);
    if (available && minus) button(row, LV_SYMBOL_MINUS, 212, 3, 44, 34, std::move(minus));
    if (available && plus) button(row, LV_SYMBOL_PLUS, 260, 3, 44, 34, std::move(plus));
}

void Ui::infoRow(lv_obj_t* list, const std::string& name, const std::string& value, uint32_t color) {
    int y;
    if (!nextRow(y)) return;
    lv_obj_t* row = panel(list, 0, y, 308, 40);
    label(row, name, 8, 3, 292, &lv_font_montserrat_12, kMuted);
    label(row, value, 8, 19, 292, &lv_font_montserrat_14, color ? color : kText);
}

void Ui::buildParams() {
    header("Adjust", true);
    lv_obj_t* c = content();
    lv_obj_t* list = uiNew(lv_obj_create, c);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_pos(list, 6, 4);
    lv_obj_set_size(list, 308, 174);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    rowIndex_ = rowsShown_ = 0;
    const ConversionSettings& s = app_.workspace().settings;
    const ParamInfo* table = paramTable();
    for (int i = 0; i < static_cast<int>(Param::Count); i++) {
        const ParamInfo& p = table[i];
        if (p.id == Param::Algorithm || p.id == Param::Style) continue;   // chosen on the previous screen
        if (!paramApplies(p, s.algorithm(), s.style())) continue;
        const int v = s.get(p.id);
        const int step = p.choices ? 1 : std::max(1, (p.max - p.min) / 20);
        auto change = [this, p, step](int dir) {
            ConversionSettings next = app_.workspace().settings;
            int nv = next.get(p.id) + dir * step;
            if (p.choices) {   // enumerations wrap around
                if (nv > p.max) nv = p.min;
                if (nv < p.min) nv = p.max;
            }
            next.set(p.id, nv);
            next.name = "Custom";
            report(app_.setWorkingSettings(next));
            rebuild();
        };
        settingRow(list, p.label, paramValueText(p, v), [change] { change(-1); }, [change] { change(1); });
    }
    listPager(c, 6);
    lv_obj_t* save = button(c, "Save Profile", 140, 180, 92, 30, [this] {
        textInput("Profile name", app_.workspace().settings.name == "Custom" ? "My profile" : app_.workspace().settings.name, [this](const std::string& name) {
            ConversionSettings p = app_.workspace().settings;
            p.name = name;
            Status st = app_.settingsStore().saveProfile(p);
            report(st);
            if (st.ok()) {
                app_.setWorkingSettings(p);
                toast("Profile '" + name + "' saved", kOk);
            }
        });
    });
    lv_obj_set_style_text_font(save, &lv_font_montserrat_12, 0);
    button(c, "Apply " LV_SYMBOL_OK, 236, 180, 78, 30, [this] {
        previewMode_ = 1;
        startProcessing(false);
        back();
    }, 1);
}

// ---- drawing preparation ---------------------------------------------------------------------------

void Ui::buildPrepare() {
    header("Prepare Drawing", true);
    lv_obj_t* c = content();
    const Workspace& ws = app_.workspace();
    const bool hasJob = app_.hasCurrentJob();
    if (!ws.hasPath && !hasJob && !app_.processing()) {
        label(c, "No drawing is prepared.", 10, 70, 300, nullptr, kMuted);
        button(c, "Browse Artwork", 6, 100, 150, 40, [this] { go(Screen::Browser); }, 1);
        button(c, "Saved Jobs", 164, 100, 150, 40, [this] { go(Screen::Jobs); });
        return;
    }
    int saved = previewMode_;
    previewMode_ = 2;   // this screen always shows the real path
    updatePreview();
    previewMode_ = saved;
    previewImg_ = grayImage(c, &preview_, &previewDsc_, 6, 6);

    const JobHeader& h = app_.currentJob();
    const int x = 180, w = 136;
    const int width = ws.hasPath ? ws.drawWidth : h.width, height = ws.hasPath ? ws.drawHeight : h.height;
    const uint32_t moves = ws.hasPath ? ws.stats.movements : h.movements;
    const double secs = ws.hasPath ? ws.estimatedSeconds : h.estimatedSeconds;
    const ConversionSettings& s = ws.hasPath ? ws.settings : h.settings;
    static const char* qualities[3] = {"Max quality", "Balanced", "Fastest"};
    label(c, std::to_string(width) + " x " + std::to_string(height) + " units", x, 4, w, &lv_font_montserrat_12);
    label(c, std::to_string(moves) + " movements", x, 20, w, &lv_font_montserrat_12);
    label(c, "Est. " + formatDuration(secs), x, 36, w, &lv_font_montserrat_14, kAccent);
    label(c, styleLabel(s.style()), x, 56, w, &lv_font_montserrat_12, kMuted);
    label(c, std::string("Speed: ") + qualities[clampT(static_cast<int>(s.quality()), 0, 2)], x, 72, w, &lv_font_montserrat_12, kMuted);
    char simp[40];
    snprintf(simp, sizeof(simp), "Simplify %.1f, %s", s.get(Param::Simplify) / 10.0, s.connect() == Connect::Artistic ? "artistic" : "shortest");
    label(c, simp, x, 88, w, &lv_font_montserrat_12, kMuted);
    Status fits = app_.position().machine().validate();
    if (fits.ok() && (width > app_.settings().machine.travelMaxX || height > app_.settings().machine.travelMaxY))
        fits = makeError(ErrorCode::OutOfRange, "Exceeds travel limits");
    label(c, fits.ok() ? LV_SYMBOL_OK " Within travel limits" : LV_SYMBOL_WARNING " " + fits.message, x, 106, w, &lv_font_montserrat_12, fits.ok() ? kOk : kError);

    if (app_.processing()) {
        lv_obj_t* bar = uiNew(lv_bar_create, c);
        lv_obj_set_pos(bar, 6, 150);
        lv_obj_set_size(bar, 220, 14);
        lv_obj_set_style_bg_color(bar, col(kPanelHi), 0);
        lv_obj_set_style_bg_color(bar, col(kAccent), LV_PART_INDICATOR);
        live_[0] = bar;
        live_[1] = label(c, "Generating the drawing path...", 6, 170, 220, &lv_font_montserrat_12, kMuted);
        button(c, "Cancel", 234, 146, 80, 36, [this] { app_.cancelProcessing(); });
        return;
    }
    Status blocker = app_.startBlocker();
    const bool savedJob = hasJob && app_.library().findJob(h.id);
    std::string hint = blocker.ok() ? std::string("Ready to draw.") : (!savedJob && ws.hasPath ? std::string("Not saved yet. ") + blocker.message : blocker.message);
    if (!ws.note.empty() && !blocker.ok() && ws.hasPath && !savedJob) hint = ws.note;   // the device reduced the conversion: say so
    label(c, hint, 6, 130, 308, &lv_font_montserrat_12, blocker.ok() ? kOk : kWarn);

    lv_obj_t* edit = button(c, "Edit", 6, 148, 72, 30, [this] { go(Screen::Convert); });
    lv_obj_t* recalc = button(c, "Recalculate", 82, 148, 100, 30, [this] { startProcessing(true); });
    setDisabled(edit, ws.artworkId.empty());
    setDisabled(recalc, ws.artworkId.empty());
    lv_obj_t* save = button(c, savedJob ? LV_SYMBOL_OK " Saved" : "Save Job", 186, 148, 128, 30, [this] { report(app_.saveJob("", nullptr)); });
    setDisabled(save, savedJob || !ws.hasPath);
    button(c, "Position", 6, 181, 86, 30, [this] { go(Screen::Manual); });
    button(c, "Set Origin", 96, 181, 86, 30, [this] { report(app_.setOrigin(kTouchController)); });
    button(c, app_.jobState() == JobState::Ready ? LV_SYMBOL_PLAY " Start" : "Ready to Draw", 186, 181, 128, 30, [this] {
        if (app_.jobState() == JobState::Ready) {
            Status st = app_.startDrawing(kTouchController);
            if (st.ok()) go(Screen::Drawing);
            else report(st);
        } else {
            report(app_.makeReady());
        }
    }, 1);
}

// ---- manual control -----------------------------------------------------------------------------------

void Ui::buildManual() {
    header("Manual Control", true);
    lv_obj_t* c = content();
    // Direction pad: the stylus moves while an arrow is held and stops when it is released.
    // Logical Y grows downwards, like the image.
    auto arrow = [this, c](const char* symbol, int x, int y, int dx, int dy) {
        lv_obj_t* b = button(c, symbol, x, y, 48, 50, nullptr);
        onEvent(b, LV_EVENT_PRESSED, [this, b, dx, dy] { holdStart(b, dx, dy, true); });
        // Still held, but the press found the machine busy (the last move still slowing down): try again.
        onEvent(b, LV_EVENT_LONG_PRESSED_REPEAT, [this, b, dx, dy] { if (!holdButton_) holdStart(b, dx, dy, false); });
        onEvent(b, LV_EVENT_RELEASED, [this] { holdEnd(); });
        onEvent(b, LV_EVENT_PRESS_LOST, [this] { holdEnd(); });
    };
    arrow(LV_SYMBOL_UP, 58, 4, 0, -1);
    arrow(LV_SYMBOL_LEFT, 6, 58, -1, 0);
    button(c, LV_SYMBOL_STOP, 58, 58, 48, 50, [this] { app_.stopDrawing(); }, 2);
    arrow(LV_SYMBOL_RIGHT, 110, 58, 1, 0);
    arrow(LV_SYMBOL_DOWN, 58, 112, 0, 1);
    // Shapes around the stylus (SOT-UI-005): in the pad's free corner, beside the arrows that place it.
    lv_obj_t* shapes = button(c, "Shape", 110, 112, 48, 50, [this] { go(Screen::Shapes); });
    lv_obj_set_style_text_font(shapes, &lv_font_montserrat_12, 0);

    const int x = 164, w = 152;
    live_[0] = label(c, "", x, 2, 74, &lv_font_montserrat_16);
    live_[1] = label(c, "", x + 76, 2, 76, &lv_font_montserrat_16);
    live_[2] = label(c, "", x, 24, w, &lv_font_montserrat_12, kMuted);
    live_[3] = label(c, "", x, 40, w, &lv_font_montserrat_12);
    const MachineProfile& m = app_.settings().machine;
    char lim[48];
    snprintf(lim, sizeof(lim), "Travel X %d..%d Y %d..%d", m.travelMinX, m.travelMaxX, m.travelMinY, m.travelMaxY);
    label(c, lim, x, 56, w, &lv_font_montserrat_12, kMuted);
    live_[4] = label(c, "", x, 72, w, &lv_font_montserrat_12, kMuted);

    button(c, LV_SYMBOL_MINUS, 164, 96, 38, 30, [this] {
        jogSpeed_ = clampT(jogSpeed_ - 20, 20, 100);
        rebuild();
    });
    char sp[24];
    snprintf(sp, sizeof(sp), "Speed %d%%", jogSpeed_);
    lv_obj_t* spl = label(c, sp, 204, 103, 72, &lv_font_montserrat_12);
    lv_obj_set_style_text_align(spl, LV_TEXT_ALIGN_CENTER, 0);
    button(c, LV_SYMBOL_PLUS, 278, 96, 38, 30, [this] {
        jogSpeed_ = clampT(jogSpeed_ + 20, 20, 100);
        rebuild();
    });
    // Back to the origin (the core refuses it, with a message, without an origin or while moving).
    button(c, LV_SYMBOL_HOME " Go to Origin", 164, 132, 152, 34, [this] { report(app_.goToOrigin(kTouchController)); });

    button(c, "Set Origin", 6, 172, 100, 38, [this] { report(app_.setOrigin(kTouchController)); }, 1);
    button(c, "Clear Origin", 110, 172, 100, 38, [this] {
        confirm("Clear origin?", "The logical origin is removed. Motor counters are not changed.", "Clear", [this] { report(app_.clearOrigin(kTouchController)); });
    });
    button(c, "Prepare " LV_SYMBOL_RIGHT, 214, 172, 100, 38, [this] { go(Screen::Prepare); });
}

void Ui::holdStart(lv_obj_t* button, int dx, int dy, bool reportErrors) {
    if (app_.motion().moving()) return;   // the previous move is still slowing down; the repeat event retries
    Status st = app_.jogToward(dx, dy, jogSpeed_, kTouchController);
    if (st.ok()) holdButton_ = button;
    else if (reportErrors) report(st);
}

void Ui::holdEnd() {
    if (!holdButton_) return;
    holdButton_ = nullptr;
    app_.stopManual();
}

// ---- shapes around the stylus (SOT-UI-005, ADR-000223) -----------------------------------------------

namespace {
const int kShapePrevW = 104, kShapePrevH = 72;
const int kShapeMinMm = 5, kShapeMaxMm = 200, kShapeStepMm = 5;

// A line of value v in the image (Bresenham), clipped to it.
void plot(GrayImage& img, int x0, int y0, int x1, int y1, uint8_t v) {
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int guard = 0; guard < 4096; guard++) {
        if (x0 >= 0 && y0 >= 0 && x0 < img.width() && y0 < img.height()) img.at(x0, y0) = v;
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
}  // namespace

// The drawing area (grey, the edge safe zone's border darker), the stylus and
// the chosen shape around it, as drawShape would draw it.
void Ui::shapePreview(GrayImage& out) {
    if (!out.create(kShapePrevW, kShapePrevH, 0x6A)) return;
    const MachineProfile& m = app_.settings().machine;
    const double w = std::max(1, std::min(m.drawWidth, m.travelMaxX)), h = std::max(1, std::min(m.drawHeight, m.travelMaxY));
    const double f = std::min((kShapePrevW - 1) / w, (kShapePrevH - 1) / h);
    const int ox = static_cast<int>((kShapePrevW - 1 - w * f) / 2), oy = static_cast<int>((kShapePrevH - 1 - h * f) / 2);
    auto px = [&](double x) { return ox + static_cast<int>(std::lround(x * f)); };
    auto py = [&](double y) { return oy + static_cast<int>(std::lround(y * f)); };
    for (int y = py(0); y <= py(h); y++)
        for (int x = px(0); x <= px(w); x++)
            if (x >= 0 && y >= 0 && x < kShapePrevW && y < kShapePrevH) out.at(x, y) = 0xC9;   // the screen
    if (m.margin > 0) {
        const double a = m.margin, b = w - m.margin, c = h - m.margin;
        plot(out, px(a), py(a), px(b), py(a), 0xA8);
        plot(out, px(b), py(a), px(b), py(c), 0xA8);
        plot(out, px(b), py(c), px(a), py(c), 0xA8);
        plot(out, px(a), py(c), px(a), py(a), 0xA8);
    }
    PositionManager& pos = app_.position();
    if (!pos.valid()) return;
    const double cx = pos.logicalX(), cy = pos.logicalY();
    ShapePath path;
    const double tolerance = 2.0 / (m.stepsPerUnitX + m.stepsPerUnitY);
    if (path.init(static_cast<ShapeKind>(shapeKind_), shapeSizeMm_ / m.mmPerUnit, clampT(tolerance, 0.01, 10.0)).ok()) {
        const uint8_t ink = app_.shapeActive() || app_.shapeFits(static_cast<ShapeKind>(shapeKind_), shapeSizeMm_).ok() ? 0x10 : 0x58;
        for (uint32_t i = 1; i < path.count(); i++) {
            const ShapePoint a = path.at(i - 1), b = path.at(i);
            plot(out, px(cx + a.x), py(cy + a.y), px(cx + b.x), py(cy + b.y), ink);
        }
    }
    const int sx = px(cx), sy = py(cy);   // the stylus: a small cross
    plot(out, sx - 2, sy, sx + 2, sy, 0x30);
    plot(out, sx, sy - 2, sx, sy + 2, 0x30);
}

void Ui::buildShapes() {
    header("Shapes", true);
    lv_obj_t* c = content();
    const ShapeKind kind = static_cast<ShapeKind>(clampT(shapeKind_, 0, kShapeKinds - 1));
    shapeKind_ = static_cast<int>(kind);
    const ShapeStatus st = app_.shapeStatus();
    shapeSeenActive_ = st.active;
    for (int i = 0; i < kShapeKinds; i++) {
        lv_obj_t* b = button(c, shapeTitle(static_cast<ShapeKind>(i)), 6 + i * 62, 4, 58, 40, [this, i] {
            shapeKind_ = i;
            rebuild();
        }, i == shapeKind_ ? 1 : 0);
        lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
    }
    images_.emplace_back(new GrayImage());
    dscs_.emplace_back(new lv_image_dsc_t());
    shapePreview(*images_.back());
    if (!images_.back()->empty()) grayImage(c, images_.back().get(), dscs_.back().get(), 6, 50);

    // The size: the shape's width.
    button(c, LV_SYMBOL_MINUS, 116, 50, 44, 34, [this] {
        shapeSizeMm_ = clampT(shapeSizeMm_ - kShapeStepMm, kShapeMinMm, kShapeMaxMm);
        rebuild();
    });
    char text[64];
    snprintf(text, sizeof(text), "%d mm", shapeSizeMm_);
    lv_obj_t* size = label(c, text, 162, 56, 106, &lv_font_montserrat_16);
    lv_obj_set_style_text_align(size, LV_TEXT_ALIGN_CENTER, 0);
    button(c, LV_SYMBOL_PLUS, 270, 50, 44, 34, [this] {
        shapeSizeMm_ = clampT(shapeSizeMm_ + kShapeStepMm, kShapeMinMm, kShapeMaxMm);
        rebuild();
    });

    const MachineProfile& m = app_.settings().machine;
    const Status fits = app_.shapeFits(kind, shapeSizeMm_);
    const int largest = app_.largestShapeMm(kind);
    std::string fit = fits.message;   // e.g. no motors, a drawing in progress
    if (st.active) {
        fit = "Stop ends it for good";   // a stopped shape is never continued
    } else if (!app_.position().valid()) {
        fit = "Set an origin first";
    } else if (fits.ok() || fits.code == ErrorCode::OutOfRange) {
        if (fits.ok()) snprintf(text, sizeof(text), "Fits here (up to %d mm)", largest);
        else if (largest > 0) snprintf(text, sizeof(text), "Too big here: up to %d mm", largest);
        else snprintf(text, sizeof(text), "Too close to the edge");
        fit = text;
    }
    live_[0] = label(c, fit, 116, 90, 198, &lv_font_montserrat_12, st.active ? kMuted : fits.ok() ? kOk : kWarn);
    // The radius line: the one line over blank paper, drawn out and back.
    snprintf(text, sizeof(text), "Centre line %.0f mm, retraced", shapeRadiusLine(kind) * shapeSizeMm_);
    label(c, text, 116, 108, 198, &lv_font_montserrat_12, kMuted);
    snprintf(text, sizeof(text), "%.0f units, %.3g mm per unit", shapeSizeMm_ / m.mmPerUnit, m.mmPerUnit);
    label(c, text, 116, 124, 198, &lv_font_montserrat_12, kMuted);
    live_[1] = label(c, "", 6, 146, 308, &lv_font_montserrat_12);

    button(c, LV_SYMBOL_LEFT " Move", 6, 172, 100, 38, [this] { back(); });
    lv_obj_t* stop = button(c, LV_SYMBOL_STOP " Stop", 110, 172, 100, 38, [this] { report(app_.stopDrawing()); }, 2);
    setDisabled(stop, !st.active);
    lv_obj_t* draw = button(c, "Draw", 214, 172, 100, 38, [this] {
        report(app_.drawShape(static_cast<ShapeKind>(shapeKind_), shapeSizeMm_, kTouchController));
        rebuild();
    }, 1);
    setDisabled(draw, st.active || !fits.ok());
}

// ---- drawing execution -----------------------------------------------------------------------------------

void Ui::buildDrawing() {
    header("Drawing", true);
    lv_obj_t* c = content();
    const JobHeader& h = app_.currentJob();
    const ArtworkMeta* art = app_.library().find(h.artworkId);
    if (art) {
        images_.emplace_back(new GrayImage());
        dscs_.emplace_back(new lv_image_dsc_t());
        if (app_.library().loadThumb(art->id, *images_.back()).ok()) grayImage(c, images_.back().get(), dscs_.back().get(), 6, 6, 150);
    } else {
        panel(c, 6, 6, 96, 72);
    }
    label(c, h.name.empty() ? std::string("No job") : h.name, 110, 4, 204, &lv_font_montserrat_16);
    live_[0] = label(c, "0%", 110, 26, 110, &lv_font_montserrat_28, kAccent);
    live_[4] = label(c, "", 216, 34, 98, &lv_font_montserrat_14);
    live_[2] = label(c, "", 110, 62, 204, &lv_font_montserrat_12, kMuted);
    lv_obj_t* bar = uiNew(lv_bar_create, c);
    lv_obj_set_pos(bar, 6, 86);
    lv_obj_set_size(bar, 308, 16);
    lv_obj_set_style_bg_color(bar, col(kPanelHi), 0);
    lv_obj_set_style_bg_color(bar, col(kAccent), LV_PART_INDICATOR);
    live_[1] = bar;
    live_[3] = label(c, "", 6, 108, 308, &lv_font_montserrat_12);
    live_[6] = label(c, "", 6, 126, 308, &lv_font_montserrat_12, kMuted);

    lv_obj_t* pause = button(c, "Pause", 6, 160, 150, 48, [this] {
        const JobState s = app_.jobState();
        if (s == JobState::Running) report(app_.pauseDrawing(kTouchController));
        else if (s == JobState::Paused) report(app_.resumeDrawing(kTouchController));
        else go(Screen::Main);
    }, 1);
    live_[5] = lv_obj_get_child(pause, 0);
    lv_obj_t* stop = button(c, LV_SYMBOL_STOP " Stop", 164, 160, 150, 48, [this] {
        if (!app_.drawingActive()) return;
        confirm("Stop drawing?", "The drawing ends here and cannot be continued.", "Stop", [this] { report(app_.stopDrawing()); });
    }, 2);
    live_[7] = stop;
}

// ---- live refresh --------------------------------------------------------------------------------------------

void Ui::refreshLive() {
    if (statusIcons_) {
        NetworkLinkStatus n = app_.networkStatus();
        lv_obj_set_style_text_color(lv_obj_get_child(statusIcons_, 0), col(n.active ? kAccent : 0x4A4F57), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(statusIcons_, 1), col(app_.position().valid() ? kOk : kWarn), 0);
        lv_obj_t* st = lv_obj_get_child(statusIcons_, 2);
        std::string text = statusLine();
        if (strcmp(lv_label_get_text(st), text.c_str()) != 0) lv_label_set_text(st, text.c_str());
        lv_obj_set_style_text_color(st, col(text == "FAULT" ? kError : text == "No motors" ? kWarn : kMuted), 0);
    }
    char buf[96];
    if ((current_ == Screen::Convert || current_ == Screen::Prepare || current_ == Screen::KioskStyle) && live_[0]) {
        lv_bar_set_value(live_[0], app_.processingPercent(), LV_ANIM_OFF);
    }
    if (current_ == Screen::KioskStart && live_[0]) {   // a problem replaces the instruction (no rebuild under a held arrow)
        const std::string text = kioskProblem_.empty() ? std::string("Move the dot to the top-left corner.") : kioskProblem_;
        if (strcmp(lv_label_get_text(live_[0]), text.c_str()) != 0) {
            lv_label_set_text(live_[0], text.c_str());
            lv_obj_set_style_text_color(live_[0], col(kioskProblem_.empty() ? kText : kWarn), 0);
        }
    }
    if (current_ == Screen::KioskDrawing && live_[0]) {
        const JobState s = app_.jobState();
        if (static_cast<int>(s) != kioskSeenJob_) {   // started, finished, stopped: other buttons
            rebuild();
            return;
        }
        const JobProgress pr = app_.progress();
        snprintf(buf, sizeof(buf), "%d%%", pr.percent);
        lv_label_set_text(live_[0], buf);
        lv_bar_set_value(live_[3], pr.percent, LV_ANIM_OFF);
        std::string left;
        if (app_.drawingActive() && estimateReliable() && pr.remainingSeconds > 0) {
            const int min = std::max(1, static_cast<int>(pr.remainingSeconds / 60.0 + 0.999));
            snprintf(buf, sizeof(buf), min < 60 ? "about %d min left" : "about %d h left", min < 60 ? min : (min + 59) / 60);
            left = buf;
        }
        lv_label_set_text(live_[1], left.c_str());
        const char* state = s == JobState::Running ? "Drawing" : s == JobState::Paused ? "Paused" : s == JobState::Completed ? "Finished!"
                            : s == JobState::Stopped ? "Stopped" : s == JobState::Interrupted ? "Interrupted" : s == JobState::Fault ? "Needs help" : "";
        lv_label_set_text(live_[2], state);
        lv_obj_set_style_text_color(live_[2], col(s == JobState::Running || s == JobState::Completed ? kOk : s == JobState::Fault ? kError : kWarn), 0);
        if (live_[4]) lv_label_set_text(live_[4], s == JobState::Paused ? LV_SYMBOL_PLAY " Resume" : LV_SYMBOL_PAUSE " Pause");
        return;
    }
    if (current_ == Screen::Manual && live_[0]) {
        PositionManager& p = app_.position();
        if (p.valid()) {
            snprintf(buf, sizeof(buf), "X %.1f", p.logicalX());
            lv_label_set_text(live_[0], buf);
            snprintf(buf, sizeof(buf), "Y %.1f", p.logicalY());
            lv_label_set_text(live_[1], buf);
        } else {
            lv_label_set_text(live_[0], "X --");      // unknown, never a made-up number
            lv_label_set_text(live_[1], "Y --");
        }
        snprintf(buf, sizeof(buf), "Motors %ld, %ld steps", static_cast<long>(p.physicalX()), static_cast<long>(p.physicalY()));
        lv_label_set_text(live_[2], buf);
        lv_label_set_text(live_[3], !p.valid() ? "No origin: position invalid"
                                    : p.originSource() == OriginSource::Restored ? "Restored from last stop"
                                                                                 : "Origin set, position valid");
        lv_obj_set_style_text_color(live_[3], col(p.valid() ? kOk : kWarn), 0);
        const MotionState ms = app_.motion().state();
        std::string mtext = ms == MotionState::Uninitialized ? "No motor hardware"
                            : std::string("Motion ") + motionStateName(ms) + (app_.settings().machine.simulated() ? " (simulated)" : "");
        if (!p.valid() && ms == MotionState::Idle) mtext = "No limits without origin";
        lv_label_set_text(live_[4], mtext.c_str());
    }
    if (current_ == Screen::Shapes && live_[1]) {
        const ShapeStatus s = app_.shapeStatus();
        if (s.active != shapeSeenActive_) {   // started or ended: other buttons and the fit
            rebuild();
            return;
        }
        std::string text;
        uint32_t color = kText;
        if (s.active) {
            snprintf(buf, sizeof(buf), "Drawing the %s... %d%%", shapeName(s.kind), s.percent);
            text = buf;
        } else if (!strcmp(s.result, "completed")) {
            snprintf(buf, sizeof(buf), "%s %g mm drawn; the stylus is back at its centre", shapeTitle(s.kind), s.sizeMm);
            text = buf;
            color = kOk;
        } else if (!strcmp(s.result, "stopped") || !strcmp(s.result, "fault")) {
            text = !strcmp(s.result, "fault") ? "The shape was stopped by a fault" : "The shape was stopped; it is not continued";
            color = kWarn;
        }
        if (strcmp(lv_label_get_text(live_[1]), text.c_str()) != 0) {
            lv_label_set_text(live_[1], text.c_str());
            lv_obj_set_style_text_color(live_[1], col(color), 0);
        }
    }
    if (current_ == Screen::Drawing && live_[0]) {
        const JobState s = app_.jobState();
        JobProgress pr = app_.progress();
        snprintf(buf, sizeof(buf), "%d%%", pr.percent);
        lv_label_set_text(live_[0], buf);
        lv_bar_set_value(live_[1], pr.percent, LV_ANIM_OFF);
        lv_label_set_text(live_[4], jobStateName(s));
        lv_obj_set_style_text_color(live_[4], col(s == JobState::Fault ? kError : s == JobState::Running ? kOk : kWarn), 0);
        if (app_.drawingActive()) {
            snprintf(buf, sizeof(buf), "Elapsed %s   Remaining %s", formatDuration(pr.elapsedSeconds).c_str(), formatDuration(pr.remainingSeconds).c_str());
            lv_label_set_text(live_[2], buf);
        } else {
            lv_label_set_text(live_[2], s == JobState::Completed ? "Finished" : s == JobState::Stopped ? "Stopped - cannot be continued" : "");
        }
        PositionManager& p = app_.position();
        if (p.valid()) snprintf(buf, sizeof(buf), "X %.0f  Y %.0f   Speed %.0f units/s", p.logicalX(), p.logicalY(), pr.speed);
        else snprintf(buf, sizeof(buf), "Position invalid");
        lv_label_set_text(live_[3], buf);
        snprintf(buf, sizeof(buf), "%lu / %lu movements%s", static_cast<unsigned long>(pr.done), static_cast<unsigned long>(pr.total),
                 app_.settings().machine.simulated() ? "   (simulated motors)" : "");
        lv_label_set_text(live_[6], buf);
        lv_label_set_text(live_[5], s == JobState::Running ? LV_SYMBOL_PAUSE " Pause" : s == JobState::Paused ? LV_SYMBOL_PLAY " Resume" : "Done");
        if (live_[7]) {
            if (app_.drawingActive()) lv_obj_remove_state(live_[7], LV_STATE_DISABLED);
            else lv_obj_add_state(live_[7], LV_STATE_DISABLED);
        }
    }
}

}  // namespace sot
