#include "jobs/job_state.h"

namespace sot {

const char* jobStateName(JobState s) {
    static const char* names[] = {"empty", "importing", "processing", "prepared", "ready", "running",
                                  "paused", "completed", "stopped", "fault", "interrupted"};
    return static_cast<int>(s) < static_cast<int>(JobState::Count) ? names[static_cast<int>(s)] : "unknown";
}

bool canTransition(JobState from, JobState to) {
    using S = JobState;
    if (from == to) return false;
    switch (from) {
        case S::Empty: return to == S::Importing || to == S::Processing || to == S::Prepared;
        case S::Importing: return to == S::Empty || to == S::Processing || to == S::Fault;
        case S::Processing: return to == S::Prepared || to == S::Empty || to == S::Fault;
        case S::Prepared: return to == S::Ready || to == S::Processing || to == S::Empty || to == S::Importing;
        case S::Ready: return to == S::Running || to == S::Prepared || to == S::Processing || to == S::Empty || to == S::Importing;
        case S::Running: return to == S::Paused || to == S::Completed || to == S::Stopped || to == S::Fault || to == S::Interrupted;
        case S::Paused: return to == S::Running || to == S::Stopped || to == S::Fault || to == S::Interrupted;
        // After any ending the job must be prepared (and validated) again.
        case S::Completed:
        case S::Stopped:
        case S::Interrupted: return to == S::Prepared || to == S::Processing || to == S::Empty || to == S::Importing;
        case S::Fault: return to == S::Prepared || to == S::Empty;
        default: return false;
    }
}

Status JobStateMachine::transition(JobState to) {
    if (!canTransition(state_, to))
        return makeError(ErrorCode::InvalidState, std::string("A job cannot go from '") + jobStateName(state_) + "' to '" + jobStateName(to) + "'");
    state_ = to;
    return Status::Ok();
}

}  // namespace sot
