// Sketch-O-Tron — Phase 1 baseline (REQ-CHAT-20261205-018, WORK-000080).
// NOT part of the product build. Structure sizes on the ESP32 target:
//   xtensa-esp32-elf-g++ -std=gnu++17 -I core -S target_sizeof.cpp -o target_sizeof.s
// then read the .word value after each mangled _ZL..sz_<name> label.
// Result at 673fa25: ArtworkMeta 360, JobSummary 168, ConversionSettings 200,
// StrokeInfo 24, Dot 12, LogEntry 72, GalleryPicture 188, Workspace 552,
// Application 3096, MotionCommand 24, HistoryEntry 96, std::string 24.
#include "storage/library.h"
#include "storage/gallery.h"
#include "drawing/stroke_store.h"
#include "image/convert.h"
#include "diagnostics/logger.h"
#include "application/app.h"
extern "C" {
const unsigned sz_ArtworkMeta = sizeof(sot::ArtworkMeta);
const unsigned sz_JobSummary = sizeof(sot::JobSummary);
const unsigned sz_ConversionSettings = sizeof(sot::ConversionSettings);
const unsigned sz_StrokeInfo = sizeof(sot::StrokeInfo);
const unsigned sz_Dot = sizeof(sot::Dot);
const unsigned sz_LogEntry = sizeof(sot::LogEntry);
const unsigned sz_GalleryPicture = sizeof(sot::GalleryPicture);
const unsigned sz_Workspace = sizeof(sot::Workspace);
const unsigned sz_Application = sizeof(sot::Application);
const unsigned sz_MotionCommand = sizeof(sot::MotionCommand);
const unsigned sz_HistoryEntry = sizeof(sot::HistoryEntry);
const unsigned sz_string = sizeof(std::string);
}
