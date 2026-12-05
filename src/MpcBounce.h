#pragma once

#include <cstdint>

// The One Gen 2 can restart and resize the processing graph for both bounce
// and live playback. Confirm the restart with the cadence of real blocks.
class MpcBounce {
public:
    void stop() { stopped_ = true; resized_ = observing_ = confirmed_ = false; }
    void resize() { resized_ = stopped_; }
    void start() {
        observing_ = resized_;
        stopped_ = resized_ = confirmed_ = false;
        lastStart_ = lastPeriod_ = 0;
        fast_ = paced_ = 0;
    }

    bool observing() const { return observing_; }

    bool accelerated(int64_t start, int64_t period) {
        if (confirmed_) return true; // A pause between preroll and tick zero is still part of the take.
        if (!observing_) return false;
        if (lastPeriod_) {
            const auto elapsed = start - lastStart_;
            const bool fast = elapsed >= 0 && elapsed < lastPeriod_ / 2;
            if (fast) {
                paced_ = 0;
                confirmed_ = ++fast_ == 3;
            } else {
                fast_ = 0;
                if (++paced_ == 8) observing_ = false;
            }
        }
        lastStart_ = start;
        lastPeriod_ = period;
        return confirmed_;
    }

private:
    bool stopped_ = false, resized_ = false, observing_ = false, confirmed_ = false;
    int64_t lastStart_ = 0, lastPeriod_ = 0;
    unsigned fast_ = 0, paced_ = 0;
};
