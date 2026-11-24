// Sketch-O-Tron — drawing-job state machine (section 13).
#pragma once
#include <cstdint>
#include <string>

#include "common/status.h"

namespace sot {

enum class JobState : uint8_t {
    Empty = 0,     // no job selected
    Importing,     // an image is being received/decoded
    Processing,    // conversion / path generation is running
    Prepared,      // a job exists and passed validation of its content
    Ready,         // validated against the machine, origin set: may start
    Running,
    Paused,
    Completed,
    Stopped,       // stopped by the user; cannot continue
    Fault,
    Interrupted,   // execution was cut short by a restart/power loss
    Count
};

const char* jobStateName(JobState s);

// The transition table. Notable refusals:
//   Prepared -> Running      a job cannot start before validation (Ready)
//   Stopped/Interrupted/Fault -> Running or Paused   no silent continuation
bool canTransition(JobState from, JobState to);

class JobStateMachine {
public:
    JobState state() const { return state_; }
    // Applies the transition or returns InvalidState and leaves the state.
    Status transition(JobState to);
    // Start-up only: restores a state recorded before a restart.
    void restore(JobState s) { state_ = s; }
    bool active() const { return state_ == JobState::Running || state_ == JobState::Paused; }

private:
    JobState state_ = JobState::Empty;
};

}  // namespace sot
