#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace stock_probe {
// Fix the expected writes before the first paste. A confirmed forward pair
// cannot authorize storage of a round trip that also edits the return cell.
// Only the IPC owner calls these methods. No callback, disk or Qt state here.
template <std::size_t Writes>
class TableSave {
    static_assert(Writes == 2 || Writes == 3);
public:
    using Id = std::uint64_t;
    using Clock = std::chrono::steady_clock;
    enum class Action { None, Send, Refuse };
    // Save and Save a Copy allocate request numbers independently.
    enum class Storage { Unknown, Current, Copy };

    explicit TableSave(Id epoch) : document(epoch) {}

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

    bool reserve(Id epoch, Storage kind, Id save, Clock::time_point until) {
        if ((kind != Storage::Current && kind != Storage::Copy) || !save || request
            || epoch != document || !document || issued != ids.size())
            return false;
        operation = kind;
        request = save;
        deadline = until;
        return true;
    }

    Action take(Id epoch, Storage kind, Id save, Clock::time_point now) {
        if (!request || finished || epoch != document || kind != operation || save != request)
            return Action::None;
        if (!failed && now < deadline && received < issued) return Action::None;
        finished = true;
        return failed || now >= deadline ? Action::Refuse : Action::Send;
    }

private:
    Id document, request = 0;
    Storage operation = Storage::Unknown;
    std::array<Id, Writes> ids{};
    std::size_t issued = 0, received = 0;
    bool failed = false, finished = false;
    Clock::time_point deadline{};
};

using PairSave = TableSave<2>;
using ReturnSave = TableSave<3>;
}
