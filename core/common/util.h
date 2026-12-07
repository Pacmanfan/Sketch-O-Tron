// Sketch-O-Tron — small shared helpers: CRC-32, deterministic RNG, clamps,
// identifier validation.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// A function that keeps a frame of its own: its locals are not added to its
// caller's frame, so they take no stack while the caller calls something
// else. For the stages of a conversion, whose task has a small stack on the
// device (12,288 bytes, SOT-STO-003): the compiler otherwise puts a function
// that is called once into its caller, and the caller's frame then holds
// every stage's locals for as long as it runs (REQ-CHAT-20261206-009).
#if defined(__GNUC__) || defined(__clang__)
#define SOT_NOINLINE __attribute__((noinline))
#else
#define SOT_NOINLINE
#endif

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
