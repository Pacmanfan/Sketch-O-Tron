// Sketch-O-Tron — drawing-job format (section 9, docs/DRAWING_JOB_FORMAT.md).
//
// A job is a self-contained, hardware-independent description of one
// drawing: metadata plus a single continuous path in integer drawing units.
// File layout (little-endian):
//
//   "SOTJ"            magic
//   u8  version       format version (kJobFormatVersion; 1 and 2 are read)
//   u8  flags         reserved, 0
//   u16 reserved      0
//   u32 headerLength
//   header            UTF-8 JSON (JobHeader)
//   u32 pointCount
//   u32 pathLength    bytes of path data
//   path              first point, then deltas: zig-zag LEB128 varints (x, y)
//   u32 crc32         over every preceding byte
//
// Jobs are read as streams, so a device never has to hold a whole path in
// memory to validate, preview or execute it.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/json.h"
#include "common/status.h"
#include "configuration/settings.h"
#include "drawing/geometry.h"
#include "drawing/planner.h"
#include "image/settings.h"
#include "storage/filesystem.h"

namespace sot {

// Version 2 (ADR-000215): the header's algorithm may be line_drawing; the
// layout is version 1's. Jobs are written as version 2; version 1 files are
// read as before.
constexpr uint8_t kJobFormatVersion = 2;
constexpr uint8_t kJobFormatOldestVersion = 1;
constexpr const char* kJobCoordinateSystem = "drawing-units;x-right;y-down;origin-at-start";

struct JobHeader {
    int formatVersion = kJobFormatVersion;
    std::string id;
    std::string name;
    int64_t created = 0;                 // unix seconds, 0 when the clock is unknown
    std::string artworkId;               // source artwork, may be empty
    ConversionSettings settings;         // algorithm, style and every parameter used
    int width = 0;                       // drawing size in drawing units
    int height = 0;
    // The one coordinate system there is (a file with another is refused):
    // the constant itself, so that a header holds no copy of it on the heap
    // (the application makes a new header for every conversion, and with the
    // access point on the 44-character copy stayed in the Picture screen's
    // buffer's place, REQ-CHAT-20261205-017).
    const char* coordinates = kJobCoordinateSystem;
    uint32_t pointCount = 0;
    uint32_t movements = 0;
    double pathLength = 0;               // drawing units
    uint32_t directionChanges = 0;
    double estimatedSeconds = 0;         // at the kinematics in effect when created
    bool validated = false;              // set by the creator after validation

    Json toJson() const;
    static Status fromJson(const Json& j, JobHeader& out);
};

struct DrawingJob {
    JobHeader header;
    std::vector<IPt> path;
};

// Serializes a job (fills pointCount from the path).
std::string serializeJob(const DrawingJob& job);

// The pieces of a job file, for writing one without holding it in memory:
//   jobFilePrefix() | path bytes | CRC-32 of everything before it (4 bytes LE)
// Path bytes: one appendPathPoint() per point, each relative to the point
// before it; the first point is relative to (0,0).
void appendPathPoint(std::string& out, const IPt& prev, const IPt& p);
std::string jobFilePrefix(const JobHeader& header, uint32_t pointCount, uint32_t pathBytes);
// The largest point count a job file may declare.
constexpr uint32_t kMaxJobPoints = 4000000;

// Reads the header and positions information about the path section.
struct JobLayout {
    uint64_t pathOffset = 0;
    uint32_t pathBytes = 0;
    uint32_t pointCount = 0;
};
Status readJobHeader(IReadStream& in, JobHeader& header, JobLayout& layout);

// Streams path points out of a job file.
class JobPathReader {
public:
    // The stream must stay alive while the reader is used.
    Status open(IReadStream& in, const JobLayout& layout);
    // Next point; returns false at the end or on malformed data (see error()).
    bool next(IPt& p);
    uint32_t index() const { return index_; }          // points returned so far
    uint32_t count() const { return layout_.pointCount; }
    bool failed() const { return failed_; }
    // Path bytes not consumed yet (0 after the last point of a well-formed job).
    uint32_t unreadBytes() const { return remaining_ + static_cast<uint32_t>(bufLen_ - bufPos_); }

private:
    bool readVarint(int32_t& v);
    bool fill();
    IReadStream* in_ = nullptr;
    JobLayout layout_;
    uint8_t buf_[256];
    size_t bufLen_ = 0, bufPos_ = 0;
    uint32_t remaining_ = 0;       // unread path bytes
    uint32_t index_ = 0;
    int32_t x_ = 0, y_ = 0;
    bool failed_ = false;
};

// Full validation of a stored job, streaming (constant memory):
// magic, supported version, checksum, header fields, point count, every
// coordinate inside the drawing, a start at the origin, no zero-length move.
// With a machine profile, also that the drawing fits its travel limits and,
// when the profile keeps a margin, that no point but the first (the origin)
// and a last one back at the origin enters it: the margin is a safe zone
// along the edges of the machine's area.
Status validateJobStream(IReadStream& in, const MachineProfile* machine, JobHeader* headerOut = nullptr);

// In-memory variants (desktop tools, tests, browser path preview).
Status deserializeJob(const std::string& data, DrawingJob& out);
// Validates an in-memory job before it is saved.
Status validateJob(const DrawingJob& job, const MachineProfile* machine);

// Renders a stored job's path into an existing image (streaming).
Status renderJobStream(IReadStream& in, GrayImage& out, uint32_t maxPoints = 0xFFFFFFFFu);

// A job's path as a byte stream of little-endian int16 x,y pairs (the
// browser's path format), produced point by point from the job's own stream.
class PathBinStream : public IReadStream {
public:
    // Takes ownership of `in`, which holds path bytes described by `layout`.
    PathBinStream(std::unique_ptr<IReadStream> in, const JobLayout& layout);
    size_t read(uint8_t* buf, size_t n) override;
    uint64_t size() const override { return static_cast<uint64_t>(layout_.pointCount) * 4; }
    bool seek(uint64_t pos) override;   // only back to the start

private:
    std::unique_ptr<IReadStream> in_;
    JobLayout layout_;
    JobPathReader reader_;
    uint8_t pending_[4];
    size_t pendingLen_ = 0, pendingPos_ = 0;
    bool open_ = false;
};

}  // namespace sot
