#pragma once

#include <array>
#include <chrono>
#include <cstdint>

namespace stock_probe {
// One disposable epoch, two serial helper writes, one dependent Save.
// Only the IPC owner calls these methods. No callback, disk or Qt state here.
class PairSave {
public:
    using Id = std::uint64_t;
    using Clock = std::chrono::steady_clock;
    enum class Action { None, Send, Refuse };

    explicit PairSave(Id epoch) : document(epoch) {}

    bool issue(Id epoch, Id intent) {
        if (!document || document != epoch || !intent || request || issued == ids.size()
            || (issued && intent <= ids[issued - 1])) {
            failed = true;
            return false;
        }
        ids[issued++] = intent;
        return true;
    }

    void receipt(Id epoch, Id intent, bool confirmed) {
        if (epoch != document || finished) return;
        // The worker sends ordered, final replies. A gap or a replay is
        // ambiguous, even if the number of positive replies looks right.
        if (received == issued || ids[received] != intent || !confirmed) {
            failed = true;
            return;
        }
        ++received;
    }

    bool reserve(Id epoch, Id save, Clock::time_point until) {
        if (!save || request || epoch != document || !document || issued != ids.size())
            return false;
        request = save;
        deadline = until;
        return true;
    }

    Action take(Id epoch, Id save, Clock::time_point now) {
        if (!request || finished || epoch != document || save != request)
            return Action::None;
        if (!failed && now < deadline && received < issued) return Action::None;
        finished = true;
        return failed || now >= deadline ? Action::Refuse : Action::Send;
    }

private:
    Id document, request = 0;
    std::array<Id, 2> ids{};
    std::size_t issued = 0, received = 0;
    bool failed = false, finished = false;
    Clock::time_point deadline{};
};
}
