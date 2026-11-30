#include "tp/core/session/pull_log.hpp"

namespace tp::session {

bool PullLog::record(const LogSample& sample) noexcept {
    if (count_ >= samples_.size()) {
        return false;
    }
    samples_[count_] = sample;
    ++count_;
    return true;
}

}  // namespace tp::session
