// Sketch-O-Tron — minimal JSON value, parser and writer.
// Used for settings, profiles, job headers, metadata and the browser API.
// Objects keep insertion order so written files are reproducible.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace sot {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(bool b) : type_(Type::Bool), num_(b ? 1 : 0) {}
    Json(int v) : type_(Type::Number), num_(v) {}
    Json(long v) : type_(Type::Number), num_(static_cast<double>(v)) {}
    Json(long long v) : type_(Type::Number), num_(static_cast<double>(v)) {}
    Json(unsigned v) : type_(Type::Number), num_(v) {}
    Json(unsigned long v) : type_(Type::Number), num_(static_cast<double>(v)) {}
    Json(unsigned long long v) : type_(Type::Number), num_(static_cast<double>(v)) {}
    Json(double v) : type_(Type::Number), num_(v) {}
    Json(const char* s) : type_(Type::String), str_(s ? s : "") {}
    Json(const std::string& s) : type_(Type::String), str_(s) {}

    static Json object() { Json j; j.type_ = Type::Object; return j; }
    static Json array() { Json j; j.type_ = Type::Array; return j; }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool(bool def = false) const { return type_ == Type::Bool ? num_ != 0 : def; }
    double asDouble(double def = 0) const { return type_ == Type::Number ? num_ : def; }
    long long asInt(long long def = 0) const;
    const std::string& asString() const { return str_; }
    std::string asString(const std::string& def) const { return type_ == Type::String ? str_ : def; }

    // Object access. get() returns a shared Null value for a missing key.
    bool has(const std::string& key) const;
    const Json& get(const std::string& key) const;
    Json& set(const std::string& key, Json value);   // returns *this for chaining
    const std::vector<std::pair<std::string, Json>>& members() const { return members_; }

    // Array access.
    size_t size() const { return type_ == Type::Array ? items_.size() : members_.size(); }
    const Json& at(size_t i) const;
    Json& push(Json value);                           // returns *this
    const std::vector<Json>& items() const { return items_; }

    std::string dump(bool pretty = false) const;

    // Parses text into out. Rejects trailing garbage, nesting deeper than 32
    // levels and documents larger than maxBytes.
    static bool parse(const std::string& text, Json& out, std::string* error = nullptr,
                      size_t maxBytes = 1 << 20);
    // The same over bytes the caller holds (a request body that is not a
    // std::string: the firmware's upload buffer, no copy is made).
    static bool parse(const char* text, size_t len, Json& out, std::string* error = nullptr,
                      size_t maxBytes = 1 << 20);

private:
    void dumpTo(std::string& out, bool pretty, int indent) const;
    Type type_ = Type::Null;
    double num_ = 0;
    std::string str_;
    std::vector<Json> items_;
    std::vector<std::pair<std::string, Json>> members_;
};

// Appends a JSON string literal (quoted and escaped). Large responses are
// written as text with this instead of building a Json tree, which costs
// several times the size of the text in heap.
void jsonAppendString(std::string& out, const std::string& s);
// Appends a number exactly as Json::dump() writes it (an integer without a
// fraction, otherwise six significant digits; not finite: null).
void jsonAppendNumber(std::string& out, double v);

// Writes compact JSON text straight into a string, in the format of
// Json::dump(): for documents made often, which as a tree would cost many
// small blocks of heap each time (the live status, four times a second,
// REQ-CHAT-20261205-018). Numbers go through jsonAppendNumber, as a Json
// number holds a double, so the text is the same byte for byte.
//   JsonWriter w(out);
//   w.beginObject().field("a", 1).key("b").beginArray().value("x").endArray().endObject();
class JsonWriter {
public:
    explicit JsonWriter(std::string& out) : out_(out) {}
    JsonWriter& beginObject() { return open('{'); }
    JsonWriter& endObject() { return close('}'); }
    JsonWriter& beginArray() { return open('['); }
    JsonWriter& endArray() { return close(']'); }
    JsonWriter& key(const char* k);
    JsonWriter& null();
    JsonWriter& value(bool b);
    JsonWriter& value(int v) { return number(v); }
    JsonWriter& value(long v) { return number(static_cast<double>(v)); }
    JsonWriter& value(long long v) { return number(static_cast<double>(v)); }
    JsonWriter& value(unsigned v) { return number(v); }
    JsonWriter& value(unsigned long v) { return number(static_cast<double>(v)); }
    JsonWriter& value(unsigned long long v) { return number(static_cast<double>(v)); }
    JsonWriter& value(double v) { return number(v); }
    JsonWriter& value(const char* s);
    JsonWriter& value(const std::string& s);
    template <typename T>
    JsonWriter& field(const char* k, const T& v) {
        key(k);
        return value(v);
    }
    // Where one value already written as JSON text goes (an object's own
    // appendJson(), e.g. ConversionSettings): append it to the string returned.
    std::string& valueText() {
        separate();
        return out_;
    }

private:
    JsonWriter& open(char c);
    JsonWriter& close(char c);
    JsonWriter& number(double v);
    void separate();   // a comma before the second and later members of the open container
    std::string& out_;
    uint32_t used_ = 0;   // bit d-1: the container at depth d has a member already
    int depth_ = 0;
    bool afterKey_ = false;
};

}  // namespace sot
