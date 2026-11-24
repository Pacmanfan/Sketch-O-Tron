// Sketch-O-Tron — small shared helpers: CRC-32, deterministic RNG, clamps,
// identifier validation.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace sot {

// CRC-32 (IEEE 802.3, reflected), incremental: pass the previous result as seed.
uint32_t crc32(const void* data, size_t len, uint32_t seed = 0);

// Deterministic generator (xorshift64*): identical seeds give identical
// sequences on every platform, which the conversion algorithms rely on.
class Rng {
public:
    explicit Rng(uint64_t seed = 1) : s_(seed ? seed : 0x9E3779B97F4A7C15ull) {}
    uint64_t next() {
        s_ ^= s_ >> 12;
        s_ ^= s_ << 25;
        s_ ^= s_ >> 27;
        return s_ * 0x2545F4914F6CDD1Dull;
    }
    // Uniform in [0, 1).
    double uniform() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
    // Uniform in [lo, hi).
    double range(double lo, double hi) { return lo + (hi - lo) * uniform(); }
    uint32_t below(uint32_t n) { return n ? static_cast<uint32_t>(next() >> 33) % n : 0; }

private:
    uint64_t s_;
};

template <typename T>
inline T clampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// True for identifiers that are safe as a file-name component:
// 1..48 characters of [A-Za-z0-9_-]. Rejects path separators and dots, so an
// identifier can never escape its directory.
bool isSafeId(const std::string& id);

// Display names: printable, 1..40 bytes, no control characters or slashes.
bool isValidName(const std::string& name);
std::string sanitizeName(const std::string& name);

std::string formatDuration(double seconds);   // "1h 05m", "4m 10s", "12s"
std::string formatBytes(uint64_t bytes);      // "1.4 MB"

}  // namespace sot
