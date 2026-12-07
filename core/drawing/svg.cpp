#include "drawing/svg.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "drawing/planner.h"
#include "storage/filesystem.h"

namespace sot {

namespace {

constexpr size_t kMaxName = 64;      // element and attribute names
constexpr size_t kMaxValue = 1024;   // attribute values that are kept (not path data)
constexpr size_t kMaxNumber = 40;    // characters of one number
constexpr size_t kMaxDepth = 32;     // open elements
constexpr double kPi = 3.14159265358979323846;

Status corrupt(const std::string& why) { return makeError(ErrorCode::Corrupt, "Not a readable SVG drawing: " + why); }

// 2-D affine transform [a c e; b d f].
struct Mat {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    // this after m: (this * m)(p) = this(m(p)).
    Mat operator*(const Mat& m) const {
        Mat r;
        r.a = a * m.a + c * m.b;
        r.b = b * m.a + d * m.b;
        r.c = a * m.c + c * m.d;
        r.d = b * m.c + d * m.d;
        r.e = a * m.e + c * m.f + e;
        r.f = b * m.e + d * m.f + f;
        return r;
    }
    Pt apply(double x, double y) const { return Pt(static_cast<float>(a * x + c * y + e), static_cast<float>(b * x + d * y + f)); }
    double scale() const { return std::sqrt(std::fabs(a * d - b * c)); }
};

bool isSpace(char ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r'; }
bool isNameChar(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ':' || ch == '-' || ch == '_' ||
           ch == '.';
}

// A number in SVG syntax, without the locale: [sign] digits [. digits] [e [sign] digits].
bool parseNumber(const char* s, size_t n, double& out) {
    size_t i = 0;
    bool neg = false;
    if (i < n && (s[i] == '+' || s[i] == '-')) neg = s[i++] == '-';
    double v = 0;
    bool digits = false;
    while (i < n && s[i] >= '0' && s[i] <= '9') {
        v = v * 10 + (s[i++] - '0');
        digits = true;
    }
    if (i < n && s[i] == '.') {
        i++;
        double scale = 0.1;
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            v += (s[i++] - '0') * scale;
            scale *= 0.1;
            digits = true;
        }
    }
    if (!digits) return false;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        bool eneg = false;
        if (i < n && (s[i] == '+' || s[i] == '-')) eneg = s[i++] == '-';
        int ex = 0;
        bool edigits = false;
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            ex = std::min(ex * 10 + (s[i++] - '0'), 400);
            edigits = true;
        }
        if (!edigits) return false;
        v *= std::pow(10.0, eneg ? -ex : ex);
    }
    if (i != n || !std::isfinite(v)) return false;
    out = neg ? -v : v;
    return true;
}

// The numbers of a short attribute value ("1 2,3e1 -4"); a trailing unit
// ("12px", "50%") ends the list.
std::vector<double> numbersOf(const std::string& s) {
    std::vector<double> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (isSpace(s[i]) || s[i] == ',')) i++;
        size_t j = i;
        if (j < s.size() && (s[j] == '+' || s[j] == '-')) j++;
        while (j < s.size() && ((s[j] >= '0' && s[j] <= '9') || s[j] == '.')) j++;
        if (j < s.size() && (s[j] == 'e' || s[j] == 'E') && j + 1 < s.size() &&
            ((s[j + 1] >= '0' && s[j + 1] <= '9') || s[j + 1] == '+' || s[j + 1] == '-')) {
            j += 2;
            while (j < s.size() && s[j] >= '0' && s[j] <= '9') j++;
        }
        double v;
        if (j == i || !parseNumber(s.data() + i, j - i, v)) break;
        out.push_back(v);
        i = j;
        while (i < s.size() && ((s[i] >= 'a' && s[i] <= 'z') || s[i] == '%')) i++;   // a unit
    }
    return out;
}

double lengthOf(const std::string& s, double def = 0) {
    const std::vector<double> v = numbersOf(s);
    return v.empty() ? def : v[0];
}

// A transform list: "translate(10 20) rotate(30) ...", applied right to left.
bool parseTransform(const std::string& s, Mat& out) {
    out = Mat();
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (isSpace(s[i]) || s[i] == ',')) i++;
        if (i >= s.size()) break;
        size_t j = i;
        while (j < s.size() && ((s[j] >= 'a' && s[j] <= 'z') || (s[j] >= 'A' && s[j] <= 'Z'))) j++;
        if (j == s.size() && i == j) break;
        const std::string name = s.substr(i, j - i);
        size_t open = s.find('(', j), close = open == std::string::npos ? open : s.find(')', open);
        if (open == std::string::npos || close == std::string::npos) return false;
        for (size_t k = j; k < open; k++)
            if (!isSpace(s[k])) return false;
        const std::vector<double> a = numbersOf(s.substr(open + 1, close - open - 1));
        Mat m;
        if (name == "matrix" && a.size() == 6) {
            m.a = a[0], m.b = a[1], m.c = a[2], m.d = a[3], m.e = a[4], m.f = a[5];
        } else if (name == "translate" && (a.size() == 1 || a.size() == 2)) {
            m.e = a[0];
            m.f = a.size() == 2 ? a[1] : 0;
        } else if (name == "scale" && (a.size() == 1 || a.size() == 2)) {
            m.a = a[0];
            m.d = a.size() == 2 ? a[1] : a[0];
        } else if (name == "rotate" && (a.size() == 1 || a.size() == 3)) {
            const double r = a[0] * kPi / 180, co = std::cos(r), si = std::sin(r);
            m.a = co, m.b = si, m.c = -si, m.d = co;
            if (a.size() == 3) {   // about (cx, cy)
                Mat t1, t2;
                t1.e = a[1], t1.f = a[2];
                t2.e = -a[1], t2.f = -a[2];
                m = t1 * m * t2;
            }
        } else if (name == "skewX" && a.size() == 1) {
            m.c = std::tan(a[0] * kPi / 180);
        } else if (name == "skewY" && a.size() == 1) {
            m.b = std::tan(a[0] * kPi / 180);
        } else {
            return false;
        }
        out = out * m;
        i = close + 1;
    }
    return true;
}

// Builds the subpaths of one shape, in its own coordinates, from path data
// fed one character at a time (or from drawing calls).
class PathBuilder {
public:
    void begin(double tolerance, size_t maxPoints, bool pointsList) {
        tol_ = std::max(tolerance, 1e-9);
        maxPoints_ = maxPoints;
        pointsList_ = pointsList;
        cmd_ = pointsList ? 'M' : 0;
        nargs_ = 0;
        numLen_ = 0;
        x_ = y_ = sx_ = sy_ = 0;
        lastCmd_ = 0;
        open_ = false;
        subpaths_.clear();
        total_ = 0;
        status_ = Status::Ok();
    }
    Status charIn(char ch) {
        if (!status_.ok()) return status_;
        const bool inNumber = numLen_ > 0;
        const char prev = inNumber ? num_[numLen_ - 1] : 0;
        if (ch >= '0' && ch <= '9') {
            const bool flag = (cmd_ == 'A' || cmd_ == 'a') && (nargs_ == 3 || nargs_ == 4);
            if (flag && !inNumber) {   // an arc flag is one digit and may touch the next number
                num_[numLen_++] = ch;
                return endNumber();
            }
            return addChar(ch);
        }
        if (ch == '.') {
            if (inNumber && (hasDot_ || hasExp_)) {
                Status st = endNumber();
                if (!st.ok()) return st;
            }
            hasDot_ = true;
            return addChar(ch);
        }
        if ((ch == 'e' || ch == 'E') && inNumber && !hasExp_ && prev != '+' && prev != '-') {
            hasExp_ = true;
            return addChar(ch);
        }
        if (ch == '+' || ch == '-') {
            if (inNumber && prev != 'e' && prev != 'E') {
                Status st = endNumber();
                if (!st.ok()) return st;
            }
            return addChar(ch);
        }
        if (isSpace(ch) || ch == ',') return endNumber();
        if (!pointsList_ && std::strchr("MmLlHhVvCcSsQqTtAaZz", ch) && ch != 0) {
            Status st = endNumber();
            if (!st.ok()) return st;
            if (nargs_ != 0) return fail(corrupt(std::string("path data has too few numbers before '") + ch + "'"));
            cmd_ = ch;
            if (ch == 'Z' || ch == 'z') {
                st = closePath();
                if (!st.ok()) return st;
            }
            return Status::Ok();
        }
        return fail(corrupt(std::string("unexpected character '") + ch + "' in path data"));
    }
    // End of the data: the last number, then a check that no command is half given.
    Status end(bool closeIt) {
        Status st = endNumber();
        if (!st.ok()) return st;
        if (nargs_ != 0) return fail(corrupt("path data ends in the middle of a command"));
        if (closeIt) {
            st = closePath();
            if (!st.ok()) return st;
        }
        finishSubpath();
        return status_;
    }

    // Drawing calls (the other shapes).
    Status moveTo(double x, double y) {
        finishSubpath();
        x_ = sx_ = x;
        y_ = sy_ = y;
        return point(x, y, true);
    }
    Status lineTo(double x, double y) {
        if (!open_) {
            Status st = point(x_, y_, true);
            if (!st.ok()) return st;
        }
        x_ = x;
        y_ = y;
        return point(x, y, false);
    }
    Status closePath() {
        if (open_) {
            if (cur_.size() > 1 || x_ != sx_ || y_ != sy_) {
                Status st = point(sx_, sy_, false);
                if (!st.ok()) return st;
            }
            finishSubpath();
        }
        x_ = sx_;
        y_ = sy_;
        lastCmd_ = 'Z';
        return Status::Ok();
    }
    Status arcTo(double rx, double ry, double phiDeg, bool large, bool sweep, double x, double y);
    Status cubicTo(double x1, double y1, double x2, double y2, double x, double y) {
        Status st = cubic(x_, y_, x1, y1, x2, y2, x, y, 0);
        x_ = x;
        y_ = y;
        return st;
    }
    Status ellipse(double cx, double cy, double rx, double ry) {
        const int n = segments(std::max(rx, ry), 2 * kPi);
        Status st = moveTo(cx + rx, cy);
        for (int i = 1; i <= n && st.ok(); i++) st = lineTo(cx + rx * std::cos(2 * kPi * i / n), cy + ry * std::sin(2 * kPi * i / n));
        if (st.ok()) st = closePath();
        return st;
    }

    std::vector<Stroke>& subpaths() { return subpaths_; }
    // The shape's subpaths have been handed on. Their memory is given back,
    // except the largest one's, which the next shape's points go into: a
    // buffer made anew for every shape, and grown by doubling each time (1,
    // 2, then 4 KB in one block for 500 points), had to find that block
    // again for every shape, in a heap the radio takes its frames from in
    // between (REQ-CHAT-20261206-014).
    void recycle() {
        Stroke* largest = &cur_;
        for (Stroke& sub : subpaths_)
            if (sub.capacity() > largest->capacity()) largest = &sub;
        if (largest != &cur_) cur_ = std::move(*largest);
        cur_.clear();
        subpaths_.clear();
    }
    double x() const { return x_; }
    double y() const { return y_; }

private:
    Status fail(const Status& st) {
        status_ = st;
        return st;
    }
    Status addChar(char ch) {
        if (numLen_ + 1 >= kMaxNumber) return fail(corrupt("a number in the path data is too long"));
        num_[numLen_++] = ch;
        return Status::Ok();
    }
    Status endNumber() {
        if (numLen_ == 0) return Status::Ok();
        double v;
        const bool ok = parseNumber(num_, numLen_, v);
        numLen_ = 0;
        hasDot_ = hasExp_ = false;
        if (!ok) return fail(corrupt("a number in the path data cannot be read"));
        if (cmd_ == 0) return fail(corrupt("path data does not start with a command"));
        args_[nargs_++] = v;
        if (nargs_ < arity(cmd_)) return Status::Ok();
        nargs_ = 0;
        Status st = segment();
        if (cmd_ == 'M') cmd_ = 'L';   // further pairs after a move are lines
        if (cmd_ == 'm') cmd_ = 'l';
        return st.ok() ? st : fail(st);
    }
    static int arity(char c) {
        switch (c) {
            case 'M': case 'm': case 'L': case 'l': case 'T': case 't': return 2;
            case 'H': case 'h': case 'V': case 'v': return 1;
            case 'C': case 'c': return 6;
            case 'S': case 's': case 'Q': case 'q': return 4;
            case 'A': case 'a': return 7;
            default: return 1000;
        }
    }
    Status segment() {
        const char c = cmd_;
        const bool rel = c >= 'a' && c <= 'z';
        const double ox = rel ? x_ : 0, oy = rel ? y_ : 0;
        const double* a = args_;
        Status st;
        const char up = static_cast<char>(rel ? c - 'a' + 'A' : c);
        switch (up) {
            case 'M': st = moveTo(ox + a[0], oy + a[1]); break;
            case 'L': st = lineTo(ox + a[0], oy + a[1]); break;
            case 'H': st = lineTo(ox + a[0], y_); break;
            case 'V': st = lineTo(x_, oy + a[0]); break;
            case 'C':
                cx_ = ox + a[2], cy_ = oy + a[3];
                st = cubicTo(ox + a[0], oy + a[1], cx_, cy_, ox + a[4], oy + a[5]);
                break;
            case 'S': {
                double x1 = x_, y1 = y_;
                if (lastCmd_ == 'C' || lastCmd_ == 'S') x1 = 2 * x_ - cx_, y1 = 2 * y_ - cy_;
                cx_ = ox + a[0], cy_ = oy + a[1];
                st = cubicTo(x1, y1, cx_, cy_, ox + a[2], oy + a[3]);
                break;
            }
            case 'Q':
                qx_ = ox + a[0], qy_ = oy + a[1];
                st = quadTo(qx_, qy_, ox + a[2], oy + a[3]);
                break;
            case 'T':
                if (lastCmd_ == 'Q' || lastCmd_ == 'T') qx_ = 2 * x_ - qx_, qy_ = 2 * y_ - qy_;
                else qx_ = x_, qy_ = y_;
                st = quadTo(qx_, qy_, ox + a[0], oy + a[1]);
                break;
            case 'A': st = arcTo(a[0], a[1], a[2], a[3] != 0, a[4] != 0, ox + a[5], oy + a[6]); break;
            default: break;
        }
        lastCmd_ = up;
        return st;
    }
    Status quadTo(double qx, double qy, double x, double y) {
        return cubicTo(x_ + 2.0 / 3 * (qx - x_), y_ + 2.0 / 3 * (qy - y_), x + 2.0 / 3 * (qx - x), y + 2.0 / 3 * (qy - y), x, y);
    }
    Status cubic(double x0, double y0, double x1, double y1, double x2, double y2, double x3, double y3, int depth) {
        const double dx = x3 - x0, dy = y3 - y0, len = std::hypot(dx, dy);
        double d1, d2;
        if (len < 1e-12) {
            d1 = std::hypot(x1 - x0, y1 - y0);
            d2 = std::hypot(x2 - x0, y2 - y0);
        } else {
            d1 = std::fabs((x1 - x0) * dy - (y1 - y0) * dx) / len;
            d2 = std::fabs((x2 - x0) * dy - (y2 - y0) * dx) / len;
        }
        if (depth >= 12 || std::max(d1, d2) <= tol_) return lineTo(x3, y3);
        const double ax = (x0 + x1) / 2, ay = (y0 + y1) / 2, bx = (x1 + x2) / 2, by = (y1 + y2) / 2, cx = (x2 + x3) / 2, cy = (y2 + y3) / 2;
        const double abx = (ax + bx) / 2, aby = (ay + by) / 2, bcx = (bx + cx) / 2, bcy = (by + cy) / 2;
        const double mx = (abx + bcx) / 2, my = (aby + bcy) / 2;
        Status st = cubic(x0, y0, ax, ay, abx, aby, mx, my, depth + 1);
        return st.ok() ? cubic(mx, my, bcx, bcy, cx, cy, x3, y3, depth + 1) : st;
    }
    int segments(double radius, double sweep) const {
        double step = radius > tol_ ? 2 * std::acos(std::max(-1.0, 1 - tol_ / radius)) : kPi / 2;
        step = std::max(step, 0.01);
        return std::max(2, std::min(1024, static_cast<int>(std::ceil(std::fabs(sweep) / step))));
    }
    Status point(double x, double y, bool start) {
        if (start) {
            finishSubpath();
            open_ = true;
        }
        if (++total_ > maxPoints_)
            return fail(makeError(ErrorCode::TooLarge, "A shape in the SVG has more than " + std::to_string(maxPoints_) + " points"));
        cur_.emplace_back(static_cast<float>(x), static_cast<float>(y));
        return Status::Ok();
    }
    void finishSubpath() {
        if (open_ && cur_.size() >= 2) subpaths_.push_back(std::move(cur_));
        cur_.clear();
        open_ = false;
    }

    double tol_ = 1;
    size_t maxPoints_ = 0, total_ = 0;
    bool pointsList_ = false;
    char cmd_ = 0, lastCmd_ = 0;
    double args_[7] = {0, 0, 0, 0, 0, 0, 0};
    int nargs_ = 0;
    char num_[kMaxNumber] = {0};
    size_t numLen_ = 0;
    bool hasDot_ = false, hasExp_ = false;
    double x_ = 0, y_ = 0, sx_ = 0, sy_ = 0, cx_ = 0, cy_ = 0, qx_ = 0, qy_ = 0;
    bool open_ = false;
    Stroke cur_;                    // in the shape's own coordinates
    std::vector<Stroke> subpaths_;
    Status status_;
};

// Elliptical arc, endpoint parameterization (SVG 1.1, appendix F.6.5).
Status PathBuilder::arcTo(double rx, double ry, double phiDeg, bool large, bool sweep, double x, double y) {
    const double x1 = x_, y1 = y_;
    if (x1 == x && y1 == y) return Status::Ok();
    rx = std::fabs(rx);
    ry = std::fabs(ry);
    if (rx < 1e-12 || ry < 1e-12) return lineTo(x, y);
    const double phi = phiDeg * kPi / 180, co = std::cos(phi), si = std::sin(phi);
    const double dx = (x1 - x) / 2, dy = (y1 - y) / 2;
    const double x1p = co * dx + si * dy, y1p = -si * dx + co * dy;
    const double lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1) {
        rx *= std::sqrt(lambda);
        ry *= std::sqrt(lambda);
    }
    const double num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
    const double den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
    double k = den > 0 ? std::sqrt(std::max(0.0, num / den)) : 0;
    if (large == sweep) k = -k;
    const double cxp = k * rx * y1p / ry, cyp = -k * ry * x1p / rx;
    const double cx = co * cxp - si * cyp + (x1 + x) / 2, cy = si * cxp + co * cyp + (y1 + y) / 2;
    auto angle = [](double ux, double uy, double vx, double vy) {
        return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
    };
    const double t1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry);
    double dt = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
    if (!sweep && dt > 0) dt -= 2 * kPi;
    if (sweep && dt < 0) dt += 2 * kPi;
    const int n = segments(std::max(rx, ry), dt);
    Status st;
    for (int i = 1; i <= n && st.ok(); i++) {
        if (i == n) {
            st = lineTo(x, y);
            break;
        }
        const double t = t1 + dt * i / n, ex = rx * std::cos(t), ey = ry * std::sin(t);
        st = lineTo(co * ex - si * ey + cx, si * ex + co * ey + cy);
    }
    x_ = x;
    y_ = y;
    return st;
}

enum class Kind { Group, Path, Line, Polyline, Polygon, Rect, Circle, Ellipse, Skip };

Kind kindOf(const char* name) {
    static const struct { const char* n; Kind k; } table[] = {
        {"svg", Kind::Group}, {"g", Kind::Group}, {"a", Kind::Group}, {"switch", Kind::Group},
        {"path", Kind::Path}, {"line", Kind::Line}, {"polyline", Kind::Polyline}, {"polygon", Kind::Polygon},
        {"rect", Kind::Rect}, {"circle", Kind::Circle}, {"ellipse", Kind::Ellipse},
    };
    for (const auto& t : table)
        if (std::strcmp(t.n, name) == 0) return t.k;
    return Kind::Skip;   // defs, text, images, <use>, metadata, editors' own elements: never drawn
}

// The attributes that are kept (path data and point lists are streamed).
const char* const kKept[] = {"transform", "style", "display", "visibility", "viewBox", "width", "height", "x", "y", "rx", "ry",
                             "cx", "cy", "r", "x1", "y1", "x2", "y2", "data-sot-order"};

class Parser {
public:
    Parser(const SvgReadOptions& opt, SvgReadStats& stats) : opt_(opt), stats_(stats) {}

    Status feed(const char* p, size_t n) {
        for (size_t i = 0; i < n; i++) {
            Status st = step(p[i]);
            if (!st.ok()) return st;
        }
        return Status::Ok();
    }
    Status finish() {
        if (!rootSeen_) return corrupt("there is no <svg> element");
        if (state_ != S::Text || !stack_.empty() || !rootClosed_) return corrupt("the document ends before the </svg> that closes it");
        return Status::Ok();
    }
    const SvgFrame& frame() const { return frame_; }

private:
    enum class S { Text, Lt, Bang, Comment, CData, Decl, PI, EndName, StartName, AttrSpace, AttrName, AttrEq, AttrQuote, AttrValue, SelfClose };
    enum class Sink { None, Keep, Path, Points };
    struct Open {
        Mat ctm;
        bool skip;
    };

    Status step(char ch) {
        switch (state_) {
            case S::Text:
                if (ch == '<') state_ = S::Lt;
                return Status::Ok();
            case S::Lt:
                if (ch == '/') {
                    name_.clear();
                    state_ = S::EndName;
                } else if (ch == '!') {
                    bang_.clear();
                    state_ = S::Bang;
                } else if (ch == '?') {
                    prev_ = 0;
                    state_ = S::PI;
                } else if (isNameChar(ch)) {
                    name_.assign(1, ch);
                    state_ = S::StartName;
                } else {
                    return corrupt("a '<' that starts no element");
                }
                return Status::Ok();
            case S::Bang: {
                bang_ += ch;
                static const std::string comment = "--", cdata = "[CDATA[";
                if (bang_ == comment) {
                    prev_ = prev2_ = 0;
                    state_ = S::Comment;
                } else if (bang_ == cdata) {
                    prev_ = prev2_ = 0;
                    state_ = S::CData;
                } else if (comment.compare(0, bang_.size(), bang_) != 0 && cdata.compare(0, std::min(bang_.size(), cdata.size()), bang_) != 0) {
                    declDepth_ = 0;
                    state_ = S::Decl;
                    for (char c : bang_) declChar(c);
                }
                return Status::Ok();
            }
            case S::Comment:
            case S::CData: {
                const char closer = state_ == S::Comment ? '-' : ']';
                if (ch == '>' && prev_ == closer && prev2_ == closer) state_ = S::Text;
                prev2_ = prev_;
                prev_ = ch;
                return Status::Ok();
            }
            case S::Decl:
                declChar(ch);
                return Status::Ok();
            case S::PI:
                if (ch == '>' && prev_ == '?') state_ = S::Text;
                prev_ = ch;
                return Status::Ok();
            case S::EndName:
                if (ch == '>') return endElement();
                if (!isSpace(ch) && name_.size() < kMaxName) name_ += ch;
                return Status::Ok();
            case S::StartName:
                if (isNameChar(ch)) {
                    if (name_.size() >= kMaxName) return corrupt("an element name is too long");
                    name_ += ch;
                    return Status::Ok();
                }
                {
                    Status st = beginElement();
                    if (!st.ok()) return st;
                }
                return afterName(ch);
            case S::AttrSpace:
                return afterName(ch);
            case S::AttrName:
                if (isNameChar(ch)) {
                    if (attr_.size() >= kMaxName) return corrupt("an attribute name is too long");
                    attr_ += ch;
                } else if (ch == '=') {
                    state_ = S::AttrQuote;
                } else if (isSpace(ch)) {
                    state_ = S::AttrEq;
                } else {
                    return corrupt("an attribute without a value");
                }
                return Status::Ok();
            case S::AttrEq:
                if (ch == '=') state_ = S::AttrQuote;
                else if (!isSpace(ch)) return corrupt("an attribute without a value");
                return Status::Ok();
            case S::AttrQuote:
                if (ch == '"' || ch == '\'') {
                    quote_ = ch;
                    state_ = S::AttrValue;
                    return beginAttr();
                }
                if (!isSpace(ch)) return corrupt("an attribute value without quotes");
                return Status::Ok();
            case S::AttrValue:
                if (ch == quote_) {
                    state_ = S::AttrSpace;
                    return endAttr();
                }
                return valueChar(ch);
            case S::SelfClose:
                if (ch != '>') return corrupt("'/' inside an element");
                return endStartTag(true);
        }
        return Status::Ok();
    }

    void declChar(char ch) {
        if (ch == '[') declDepth_++;
        else if (ch == ']' && declDepth_ > 0) declDepth_--;
        else if (ch == '>' && declDepth_ == 0) state_ = S::Text;
    }

    Status afterName(char ch) {
        if (isSpace(ch)) {
            state_ = S::AttrSpace;
        } else if (ch == '>') {
            return endStartTag(false);
        } else if (ch == '/') {
            state_ = S::SelfClose;
        } else if (isNameChar(ch)) {
            attr_.assign(1, ch);
            state_ = S::AttrName;
        } else {
            return corrupt("unexpected character in an element");
        }
        return Status::Ok();
    }

    Status beginElement() {
        const size_t colon = name_.rfind(':');   // svg:path
        const std::string local = colon == std::string::npos ? name_ : name_.substr(colon + 1);
        if (!rootSeen_ && local != "svg") return corrupt("the document's first element is <" + name_ + ">, not <svg>");
        if (rootClosed_) return corrupt("an element after the closing </svg>");
        kind_ = kindOf(local.c_str());
        isRoot_ = !rootSeen_;
        rootSeen_ = true;
        parentSkip_ = !stack_.empty() && stack_.back().skip;
        kept_.clear();
        shapeStarted_ = false;
        return Status::Ok();
    }

    double localTolerance() const {
        const double s = stack_.empty() ? 1.0 : stack_.back().ctm.scale();
        return tol_ / std::max(s, 1e-9);
    }

    Status beginAttr() {
        sink_ = Sink::None;
        value_.clear();
        const bool shape = !parentSkip_ && kind_ != Kind::Skip && kind_ != Kind::Group;
        if (shape && kind_ == Kind::Path && attr_ == "d") {
            sink_ = Sink::Path;
        } else if (shape && (kind_ == Kind::Polyline || kind_ == Kind::Polygon) && attr_ == "points") {
            sink_ = Sink::Points;
        } else {
            for (const char* k : kKept)
                if (attr_ == k) sink_ = Sink::Keep;
        }
        if (sink_ == Sink::Path || sink_ == Sink::Points) {
            if (shapeStarted_) return corrupt("a shape with its path given twice");
            shapeStarted_ = true;
            path_.begin(localTolerance(), opt_.maxShapePoints, sink_ == Sink::Points);
        }
        return Status::Ok();
    }
    Status valueChar(char ch) {
        switch (sink_) {
            case Sink::Path:
            case Sink::Points: return path_.charIn(ch);
            case Sink::Keep:
                if (value_.size() >= kMaxValue) return corrupt("the attribute " + attr_ + " is longer than " + std::to_string(kMaxValue) + " characters");
                value_ += ch;
                return Status::Ok();
            case Sink::None: return Status::Ok();
        }
        return Status::Ok();
    }
    Status endAttr() {
        if (sink_ == Sink::Path || sink_ == Sink::Points) return path_.end(sink_ == Sink::Points && kind_ == Kind::Polygon);
        if (sink_ == Sink::Keep) kept_.emplace_back(attr_, value_);
        return Status::Ok();
    }
    const std::string* kept(const char* name) const {
        for (const auto& kv : kept_)
            if (kv.first == name) return &kv.second;
        return nullptr;
    }
    double num(const char* name, double def = 0) const {
        const std::string* v = kept(name);
        return v ? lengthOf(*v, def) : def;
    }
    bool hidden() const {
        const std::string* d = kept("display");
        const std::string* v = kept("visibility");
        if (d && d->find("none") != std::string::npos) return true;
        if (v && (v->find("hidden") != std::string::npos || v->find("collapse") != std::string::npos)) return true;
        if (const std::string* s = kept("style")) {
            std::string t;
            for (char c : *s)
                if (!isSpace(c)) t += c;
            if (t.find("display:none") != std::string::npos || t.find("visibility:hidden") != std::string::npos) return true;
        }
        return false;
    }

    Status endStartTag(bool selfClosing) {
        state_ = S::Text;
        Mat local;
        if (const std::string* t = kept("transform"))
            if (!parseTransform(*t, local)) return corrupt("a transform that cannot be read: " + t->substr(0, 60));
        const Mat parent = stack_.empty() ? Mat() : stack_.back().ctm;
        const Mat ctm = parent * local;
        bool skip = parentSkip_ || kind_ == Kind::Skip || hidden();
        if (isRoot_) {
            Status st = rootFrame();
            if (!st.ok()) return st;
            skip = false;
        }
        if (!parentSkip_ && (kind_ == Kind::Skip || hidden())) stats_.skipped++;
        if (!skip && kind_ != Kind::Group) {
            Status st = shape();
            if (!st.ok()) return st;
            st = emit(ctm);
            if (!st.ok()) return st;
        }
        if (isRoot_ && selfClosing) rootClosed_ = true;
        if (!selfClosing) {
            if (stack_.size() >= kMaxDepth) return corrupt("elements nested more than " + std::to_string(kMaxDepth) + " deep");
            stack_.push_back(Open{ctm, skip});
        }
        return Status::Ok();
    }

    Status rootFrame() {
        std::vector<double> vb;
        if (const std::string* v = kept("viewBox")) vb = numbersOf(*v);
        if (vb.size() == 4 && vb[2] > 0 && vb[3] > 0) {
            frame_.x = vb[0], frame_.y = vb[1], frame_.w = vb[2], frame_.h = vb[3];
        } else {
            frame_.x = frame_.y = 0;
            frame_.w = num("width");
            frame_.h = num("height");
        }
        if (!(frame_.w > 0) || !(frame_.h > 0))
            return makeError(ErrorCode::InvalidArgument, "The SVG gives no size: it needs a viewBox, or a width and a height");
        const std::string* order = kept("data-sot-order");
        frame_.asWritten = order && *order == "as-written";
        tol_ = opt_.onFrame ? opt_.onFrame(frame_) : std::max(frame_.w, frame_.h) / 1000;
        if (!(tol_ > 0)) tol_ = std::max(frame_.w, frame_.h) / 1000;
        return Status::Ok();
    }

    // The geometry of a shape that is not path data; a path's is already built.
    Status shape() {
        const bool streamed = kind_ == Kind::Path || kind_ == Kind::Polyline || kind_ == Kind::Polygon;
        if (streamed) {
            if (!shapeStarted_) path_.begin(localTolerance(), opt_.maxShapePoints, false);   // no data: nothing to draw
            return Status::Ok();
        }
        path_.begin(localTolerance(), opt_.maxShapePoints, false);
        Status st;
        switch (kind_) {
            case Kind::Line:
                st = path_.moveTo(num("x1"), num("y1"));
                if (st.ok()) st = path_.lineTo(num("x2"), num("y2"));
                break;
            case Kind::Rect: {
                const double x = num("x"), y = num("y"), w = num("width"), h = num("height");
                if (!(w > 0) || !(h > 0)) break;
                double rx = num("rx", -1), ry = num("ry", -1);
                if (rx < 0) rx = ry;
                if (ry < 0) ry = rx;
                rx = std::min(std::max(rx, 0.0), w / 2);
                ry = std::min(std::max(ry, 0.0), h / 2);
                if (rx <= 0 || ry <= 0) {
                    st = path_.moveTo(x, y);
                    if (st.ok()) st = path_.lineTo(x + w, y);
                    if (st.ok()) st = path_.lineTo(x + w, y + h);
                    if (st.ok()) st = path_.lineTo(x, y + h);
                    if (st.ok()) st = path_.closePath();
                    break;
                }
                st = path_.moveTo(x + rx, y);
                if (st.ok()) st = path_.lineTo(x + w - rx, y);
                if (st.ok()) st = path_.arcTo(rx, ry, 0, false, true, x + w, y + ry);
                if (st.ok()) st = path_.lineTo(x + w, y + h - ry);
                if (st.ok()) st = path_.arcTo(rx, ry, 0, false, true, x + w - rx, y + h);
                if (st.ok()) st = path_.lineTo(x + rx, y + h);
                if (st.ok()) st = path_.arcTo(rx, ry, 0, false, true, x, y + h - ry);
                if (st.ok()) st = path_.lineTo(x, y + ry);
                if (st.ok()) st = path_.arcTo(rx, ry, 0, false, true, x + rx, y);
                if (st.ok()) st = path_.closePath();
                break;
            }
            case Kind::Circle: {
                const double r = num("r");
                if (r > 0) st = path_.ellipse(num("cx"), num("cy"), r, r);
                break;
            }
            case Kind::Ellipse: {
                const double rx = num("rx"), ry = num("ry");
                if (rx > 0 && ry > 0) st = path_.ellipse(num("cx"), num("cy"), rx, ry);
                break;
            }
            default: break;
        }
        if (st.ok()) st = path_.end(false);
        return st;
    }

    Status emit(const Mat& ctm) {
        auto& subs = path_.subpaths();
        if (subs.empty()) return Status::Ok();
        stats_.shapes++;
        // Each subpath is moved to the document's frame where it is, and
        // the receiver may change it further (SvgReadOptions::onStroke): a
        // copy of a shape's points (4 KB for a shape of 500, in one block)
        // was what a conversion on the device could not get beside the
        // memory card's buffers with a phone's page open
        // (REQ-CHAT-20261206-014). The subpaths are dropped right after,
        // the largest one's memory kept for the next shape.
        for (auto& sub : subs) {
            for (Pt& p : sub) p = ctm.apply(p.x, p.y);
            stats_.strokes++;
            stats_.points += sub.size();
            if (opt_.onStroke && !opt_.onStroke(sub)) return makeError(ErrorCode::Cancelled, "Stopped");
        }
        path_.recycle();
        return Status::Ok();
    }

    Status endElement() {
        state_ = S::Text;
        if (stack_.empty()) return corrupt("a closing </" + name_ + "> without its element");
        stack_.pop_back();
        if (stack_.empty()) rootClosed_ = true;
        return Status::Ok();
    }

    const SvgReadOptions& opt_;
    SvgReadStats& stats_;
    S state_ = S::Text;
    std::string name_, attr_, value_, bang_;
    char quote_ = '"', prev_ = 0, prev2_ = 0;
    int declDepth_ = 0;
    Sink sink_ = Sink::None;
    Kind kind_ = Kind::Skip;
    bool isRoot_ = false, rootSeen_ = false, rootClosed_ = false, parentSkip_ = false, shapeStarted_ = false;
    std::vector<std::pair<std::string, std::string>> kept_;
    std::vector<Open> stack_;
    PathBuilder path_;
    SvgFrame frame_;
    double tol_ = 1;
};

}  // namespace

Status readSvg(IReadStream& in, const SvgReadOptions& opt, SvgFrame* frame, SvgReadStats* stats) {
    SvgReadStats local;
    SvgReadStats& st = stats ? *stats : local;
    st = SvgReadStats();
    Parser p(opt, st);
    uint8_t buf[512];
    for (size_t n; (n = in.read(buf, sizeof(buf))) > 0;) {
        Status s = p.feed(reinterpret_cast<const char*>(buf), n);
        if (!s.ok()) return s;
    }
    Status s = p.finish();
    if (s.ok() && frame) *frame = p.frame();
    return s;
}

Status readSvgText(const std::string& text, const SvgReadOptions& opt, SvgFrame* frame, SvgReadStats* stats) {
    StringReadStream in(text);
    return readSvg(in, opt, frame, stats);
}

Status renderSvg(IReadStream& in, int maxDim, size_t maxShapePoints, GrayImage& out, SvgReadStats* stats) {
    constexpr int kSub = 16;   // segments are placed to 1/16 pixel
    double sx = 1, sy = 1, ox = 0, oy = 0;
    bool made = true;
    SvgReadOptions opt;
    opt.maxShapePoints = maxShapePoints;
    opt.onFrame = [&](const SvgFrame& f) {
        const double s = static_cast<double>(std::max(maxDim, 1)) / std::max(f.w, f.h);
        const int w = std::max(1, static_cast<int>(std::lround(f.w * s))), h = std::max(1, static_cast<int>(std::lround(f.h * s)));
        made = out.create(w, h, 255);
        sx = (w - 1) * kSub / f.w;
        sy = (h - 1) * kSub / f.h;
        ox = -f.x * sx;
        oy = -f.y * sy;
        return 0.5 / s;   // half a pixel
    };
    size_t strokes = 0;
    opt.onStroke = [&](const Stroke& st) {
        if (!made) return false;
        const int W = (out.width() - 1) * kSub, H = (out.height() - 1) * kSub;
        for (size_t i = 0; i + 1 < st.size(); i++) {
            // Clipped to the picture (Liang-Barsky): what lies outside it is not drawn.
            const double x0 = st[i].x * sx + ox, y0 = st[i].y * sy + oy;
            const double dx = st[i + 1].x * sx + ox - x0, dy = st[i + 1].y * sy + oy - y0;
            double t0 = 0, t1 = 1;
            bool inside = true;
            for (const auto& pq : {std::make_pair(-dx, x0), std::make_pair(dx, W - x0), std::make_pair(-dy, y0), std::make_pair(dy, H - y0)}) {
                const double pv = pq.first, qv = pq.second;
                if (pv == 0) {
                    if (qv < 0) inside = false;
                } else {
                    const double t = qv / pv;
                    if (pv < 0) t0 = std::max(t0, t);
                    else t1 = std::min(t1, t);
                }
            }
            if (!inside || t0 > t1) continue;
            const IPt a(static_cast<int>(std::lround(x0 + dx * t0)), static_cast<int>(std::lround(y0 + dy * t0)));
            const IPt b(static_cast<int>(std::lround(x0 + dx * t1)), static_cast<int>(std::lround(y0 + dy * t1)));
            renderSegment(a, b, std::max(W, 1), std::max(H, 1), out);
        }
        strokes++;
        return true;
    };
    Status st = readSvg(in, opt, nullptr, stats);
    if (!made) return makeError(ErrorCode::OutOfMemory, "Not enough memory for the picture of the SVG");
    if (st.ok() && strokes == 0) st = makeError(ErrorCode::InvalidArgument, "The SVG has no lines to draw");
    if (!st.ok()) out = GrayImage();
    return st;
}

bool looksLikeSvg(const uint8_t* data, size_t len) {
    const size_t n = std::min<size_t>(len, 1024);
    const char* s = reinterpret_cast<const char*>(data);
    size_t i = 0;
    if (n >= 3 && static_cast<uint8_t>(s[0]) == 0xEF && static_cast<uint8_t>(s[1]) == 0xBB && static_cast<uint8_t>(s[2]) == 0xBF) i = 3;
    auto starts = [&](const char* p) { return std::strncmp(s + i, p, std::min(std::strlen(p), n - i)) == 0 && n - i >= std::strlen(p); };
    while (i < n) {
        if (isSpace(s[i])) {
            i++;
        } else if (starts("<?")) {
            const char* e = static_cast<const char*>(std::memchr(s + i, '>', n - i));
            if (!e) return false;
            i = static_cast<size_t>(e - s) + 1;
        } else if (starts("<!--")) {
            size_t j = i + 4;
            while (j + 2 < n && !(s[j] == '-' && s[j + 1] == '-' && s[j + 2] == '>')) j++;
            if (j + 2 >= n) return false;
            i = j + 3;
        } else if (starts("<!")) {
            const char* e = static_cast<const char*>(std::memchr(s + i, '>', n - i));
            if (!e) return false;
            i = static_cast<size_t>(e - s) + 1;
        } else {
            if (!starts("<svg") || n - i < 5) return false;
            const char c = s[i + 4];
            return isSpace(c) || c == '>' || c == '/';
        }
    }
    return false;
}

}  // namespace sot
