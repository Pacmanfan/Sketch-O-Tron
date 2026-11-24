// Sketch-O-Tron — result/status type shared by every core subsystem.
// The core is built without exceptions (ESP32 Arduino default), so fallible
// operations return a Status.
#pragma once
#include <string>

namespace sot {

enum class ErrorCode {
    Ok = 0,
    InvalidArgument,
    NotFound,
    OutOfRange,      // a coordinate or movement outside the travel limits
    OutOfMemory,
    StorageFull,
    Corrupt,
    Unsupported,
    InvalidState,    // operation not allowed in the current state
    Busy,
    Cancelled,
    TooLarge,
    IoError,
    Forbidden,       // caller lacks control authority
};

inline const char* errorCodeName(ErrorCode c) {
    switch (c) {
        case ErrorCode::Ok: return "ok";
        case ErrorCode::InvalidArgument: return "invalid_argument";
        case ErrorCode::NotFound: return "not_found";
        case ErrorCode::OutOfRange: return "out_of_range";
        case ErrorCode::OutOfMemory: return "out_of_memory";
        case ErrorCode::StorageFull: return "storage_full";
        case ErrorCode::Corrupt: return "corrupt";
        case ErrorCode::Unsupported: return "unsupported";
        case ErrorCode::InvalidState: return "invalid_state";
        case ErrorCode::Busy: return "busy";
        case ErrorCode::Cancelled: return "cancelled";
        case ErrorCode::TooLarge: return "too_large";
        case ErrorCode::IoError: return "io_error";
        case ErrorCode::Forbidden: return "forbidden";
    }
    return "unknown";
}

struct Status {
    ErrorCode code = ErrorCode::Ok;
    std::string message;

    Status() = default;
    Status(ErrorCode c, std::string m) : code(c), message(std::move(m)) {}
    bool ok() const { return code == ErrorCode::Ok; }
    explicit operator bool() const { return ok(); }
    static Status Ok() { return Status(); }
};

inline Status makeError(ErrorCode c, const std::string& m) { return Status(c, m); }

}  // namespace sot
