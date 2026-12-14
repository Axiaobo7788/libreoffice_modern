#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>

namespace stock_probe {
// Disposable single-owner helper experiment. Tracks only operations observed
// by the worker. This cannot acknowledge a key in Core or cover other views.
class PastePermit {
public:
    using Clock = std::chrono::steady_clock;
    using Id = std::uint64_t;

    void invalidate() {
        active = false;
        intent = 0;
    }

    Id begin(Id document, Clock::time_point expires) {
        invalidate();
        if (!document || order == std::numeric_limits<Id>::max()) return 0;
        epoch = document;
        deadline = expires;
        active = true;
        return ++order;
    }

    // Bind the first dependent paste at admission, before it can be delayed.
    bool bind(Id ticket, Id messageEpoch, Id request) {
        if (!active || ticket != order || !request || intent || messageEpoch != epoch)
            return false;
        intent = request;
        return true;
    }

    bool consume(Id ticket, Id liveEpoch, Id request, Clock::time_point now) {
        if (!active || ticket != order) return false;
        const bool valid = intent && request == intent && liveEpoch == epoch && now < deadline;
        invalidate(); // A mismatched or expired delivery cannot be retried.
        return valid;
    }

private:
    Id epoch = 0, order = 0, intent = 0;
    Clock::time_point deadline{};
    bool active = false;
};

// One instance per admitted paste, shared with its VCL callback. Cancellation
// can guarantee no dispatch only if it wins before the last pre-write check.
// A lost race says nothing about the actual effect. Never reset or reuse it.
class QueuedPaste {
public:
    bool cancel() { return claim(State::Cancelled); }
    bool start() { return claim(State::Started); }
    bool cancelled() const { return state.load() == State::Cancelled; }

private:
    enum class State { Pending, Cancelled, Started };
    std::atomic<State> state{State::Pending};
    bool claim(State next) {
        auto expected = State::Pending;
        return state.compare_exchange_strong(expected, next);
    }
};
}
