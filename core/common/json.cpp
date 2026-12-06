#include "common/json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace sot {

namespace {
const Json kNull;

void escapeTo(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

struct Parser {
    std::string_view s;
    size_t i = 0;
    std::string err;

    explicit Parser(std::string_view text) : s(text) {}

    void ws() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
    }
    bool fail(const char* m) {
        if (err.empty()) err = std::string(m) + " at offset " + std::to_string(i);
        return false;
    }
    bool literal(const char* lit) {
        size_t n = 0;
        while (lit[n]) n++;
        if (s.compare(i, n, lit) != 0) return fail("invalid literal");
        i += n;
        return true;
    }
    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    bool string(std::string& out) {
        if (i >= s.size() || s[i] != '"') return fail("expected string");
        i++;
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return fail("control character in string");
            if (c != '\\') { out += c; continue; }
            if (i >= s.size()) break;
            char e = s[i++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    if (i + 4 > s.size()) return fail("bad unicode escape");
                    unsigned cp = 0;
                    for (int k = 0; k < 4; k++) {
                        char h = s[i++];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= static_cast<unsigned>(h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= static_cast<unsigned>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') cp |= static_cast<unsigned>(h - 'A' + 10);
                        else return fail("bad unicode escape");
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: return fail("bad escape");
            }
        }
        return fail("unterminated string");
    }
    bool value(Json& out, int depth) {
        if (depth > 32) return fail("nesting too deep");
        ws();
        if (i >= s.size()) return fail("unexpected end");
        char c = s[i];
        if (c == '{') {
            i++;
            out = Json::object();
            ws();
            if (i < s.size() && s[i] == '}') { i++; return true; }
            for (;;) {
                ws();
                std::string key;
                if (!string(key)) return false;
                ws();
                if (i >= s.size() || s[i] != ':') return fail("expected ':'");
                i++;
                Json v;
                if (!value(v, depth + 1)) return false;
                out.set(key, std::move(v));
                ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == '}') { i++; return true; }
                return fail("expected ',' or '}'");
            }
        }
        if (c == '[') {
            i++;
            out = Json::array();
            ws();
            if (i < s.size() && s[i] == ']') { i++; return true; }
            for (;;) {
                Json v;
                if (!value(v, depth + 1)) return false;
                out.push(std::move(v));
                ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == ']') { i++; return true; }
                return fail("expected ',' or ']'");
            }
        }
        if (c == '"') {
            std::string str;
            if (!string(str)) return false;
            out = Json(str);
            return true;
        }
        if (c == 't') { if (!literal("true")) return false; out = Json(true); return true; }
        if (c == 'f') { if (!literal("false")) return false; out = Json(false); return true; }
        if (c == 'n') { if (!literal("null")) return false; out = Json(); return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            size_t start = i;
            if (s[i] == '-') i++;
            while (i < s.size() && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == 'e' ||
                                    s[i] == 'E' || s[i] == '+' || s[i] == '-')) i++;
            std::string num(s.substr(start, i - start));
            char* end = nullptr;
            double d = strtod(num.c_str(), &end);
            if (!end || *end != 0 || !std::isfinite(d)) return fail("bad number");
            out = Json(d);
            return true;
        }
        return fail("unexpected character");
    }
};
}  // namespace

void jsonAppendString(std::string& out, const std::string& s) { escapeTo(out, s); }

void jsonAppendNumber(std::string& out, double v) {
    char buf[32];
    if (std::isfinite(v) && v == std::floor(v) && std::fabs(v) < 9e15) {
        snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(v));
    } else if (std::isfinite(v)) {
        snprintf(buf, sizeof(buf), "%.6g", v);
    } else {
        snprintf(buf, sizeof(buf), "null");
    }
    out += buf;
}

// ---- JsonWriter -----------------------------------------------------------------------

void JsonWriter::separate() {
    if (afterKey_) {
        afterKey_ = false;
        return;
    }
    if (depth_ > 0) {
        const uint32_t bit = 1u << (depth_ - 1);
        if (used_ & bit) out_ += ',';
        used_ |= bit;
    }
}
JsonWriter& JsonWriter::open(char c) {
    separate();
    out_ += c;
    if (depth_ < 32) {
        depth_++;
        used_ &= ~(1u << (depth_ - 1));
    }
    return *this;
}
JsonWriter& JsonWriter::close(char c) {
    out_ += c;
    if (depth_ > 0) depth_--;
    return *this;
}
JsonWriter& JsonWriter::key(const char* k) {
    separate();
    escapeTo(out_, k);
    out_ += ':';
    afterKey_ = true;
    return *this;
}
JsonWriter& JsonWriter::null() {
    separate();
    out_ += "null";
    return *this;
}
JsonWriter& JsonWriter::value(bool b) {
    separate();
    out_ += b ? "true" : "false";
    return *this;
}
JsonWriter& JsonWriter::number(double v) {
    separate();
    jsonAppendNumber(out_, v);
    return *this;
}
JsonWriter& JsonWriter::value(const char* s) {
    separate();
    escapeTo(out_, s ? std::string(s) : std::string());
    return *this;
}
JsonWriter& JsonWriter::value(const std::string& s) {
    separate();
    escapeTo(out_, s);
    return *this;
}

long long Json::asInt(long long def) const {
    if (type_ != Type::Number) return def;
    return static_cast<long long>(std::llround(num_));
}

bool Json::has(const std::string& key) const {
    for (const auto& m : members_)
        if (m.first == key) return true;
    return false;
}

const Json& Json::get(const std::string& key) const {
    for (const auto& m : members_)
        if (m.first == key) return m.second;
    return kNull;
}

Json& Json::set(const std::string& key, Json value) {
    if (type_ != Type::Object) { *this = Json::object(); }
    for (auto& m : members_) {
        if (m.first == key) { m.second = std::move(value); return *this; }
    }
    members_.emplace_back(key, std::move(value));
    return *this;
}

const Json& Json::at(size_t i) const {
    if (type_ == Type::Array && i < items_.size()) return items_[i];
    return kNull;
}

Json& Json::push(Json value) {
    if (type_ != Type::Array) { *this = Json::array(); }
    items_.push_back(std::move(value));
    return *this;
}

void Json::dumpTo(std::string& out, bool pretty, int indent) const {
    auto nl = [&](int ind) {
        if (!pretty) return;
        out += '\n';
        out.append(static_cast<size_t>(ind) * 2, ' ');
    };
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += (num_ != 0 ? "true" : "false"); break;
        case Type::Number: jsonAppendNumber(out, num_); break;
        case Type::String: escapeTo(out, str_); break;
        case Type::Array:
            out += '[';
            for (size_t i = 0; i < items_.size(); i++) {
                if (i) out += ',';
                nl(indent + 1);
                items_[i].dumpTo(out, pretty, indent + 1);
            }
            if (!items_.empty()) nl(indent);
            out += ']';
            break;
        case Type::Object:
            out += '{';
            for (size_t i = 0; i < members_.size(); i++) {
                if (i) out += ',';
                nl(indent + 1);
                escapeTo(out, members_[i].first);
                out += pretty ? ": " : ":";
                members_[i].second.dumpTo(out, pretty, indent + 1);
            }
            if (!members_.empty()) nl(indent);
            out += '}';
            break;
    }
}

std::string Json::dump(bool pretty) const {
    std::string out;
    dumpTo(out, pretty, 0);
    return out;
}

bool Json::parse(const std::string& text, Json& out, std::string* error, size_t maxBytes) {
    return parse(text.data(), text.size(), out, error, maxBytes);
}

bool Json::parse(const char* text, size_t len, Json& out, std::string* error, size_t maxBytes) {
    if (len > maxBytes) {
        if (error) *error = "document too large";
        return false;
    }
    Parser p(std::string_view(text ? text : "", text ? len : 0));
    Json v;
    if (!p.value(v, 0)) {
        if (error) *error = p.err;
        return false;
    }
    p.ws();
    if (p.i != p.s.size()) {
        if (error) *error = "trailing characters at offset " + std::to_string(p.i);
        return false;
    }
    out = std::move(v);
    return true;
}

}  // namespace sot
