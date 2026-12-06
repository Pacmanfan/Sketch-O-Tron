#include "common/util.h"

#include <cstdio>

namespace sot {

namespace {
// The CRC-32 table, made by the compiler: a constant, so on the device it is
// read from flash instead of taking 1 KB of RAM (REQ-CHAT-20261205-018).
struct Crc32Table {
    uint32_t v[256];
    constexpr Crc32Table() : v() {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            v[i] = c;
        }
    }
};
constexpr Crc32Table kCrc32Table;
}  // namespace

uint32_t crc32(const void* data, size_t len, uint32_t seed) {
    const uint32_t* table = kCrc32Table.v;
    uint32_t c = seed ^ 0xFFFFFFFFu;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; i++) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

bool isSafeId(const std::string& id) {
    if (id.empty() || id.size() > 48) return false;
    for (char c : id) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool isValidName(const std::string& name) {
    if (name.empty() || name.size() > 40) return false;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F || c == '/' || c == '\\') return false;
    }
    return name.front() != ' ' && name.back() != ' ';
}

std::string sanitizeName(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F || c == '/' || c == '\\') continue;
        if (out.size() >= 40) break;
        out += static_cast<char>(c);
    }
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.empty()) out = "Untitled";
    return out;
}

std::string formatDuration(double seconds) {
    if (seconds < 0) seconds = 0;
    long s = static_cast<long>(seconds + 0.5);
    char buf[32];
    if (s >= 3600) snprintf(buf, sizeof(buf), "%ldh %02ldm", s / 3600, (s % 3600) / 60);
    else if (s >= 60) snprintf(buf, sizeof(buf), "%ldm %02lds", s / 60, s % 60);
    else snprintf(buf, sizeof(buf), "%lds", s);
    return buf;
}

std::string formatBytes(uint64_t bytes) {
    char buf[32];
    if (bytes >= 1024ull * 1024ull) snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    else if (bytes >= 1024) snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    else snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    return buf;
}

}  // namespace sot
