#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace stock_probe {
// The original controls know their exact route. The prefix control only
// admits a fresh paste-only epoch with consecutive generation IDs from 1.
// Its caller must freeze the last intended ID before publishing the save.
// Only the IPC owner calls these methods. No callback, disk or Qt state here.
inline constexpr std::size_t SessionPrefix = 0;
template <std::size_t Writes>
class TableSave {
    static_assert(Writes == 2 || Writes == 3 || Writes == SessionPrefix);
public:
    using Id = std::uint64_t;
    using Clock = std::chrono::steady_clock;
    enum class Action { None, Send, Refuse };
    // Save and Save a Copy allocate request numbers independently.
    enum class Storage { Unknown, Current, Copy };

    explicit TableSave(Id epoch) : document(epoch) {}

    bool issue(Id epoch, Id intent) {
        if (!document || document != epoch || !intent || request || !append(intent)) {
            failed = true;
            return false;
        }
        ++issued;
        return true;
    }

    void receipt(Id epoch, Id intent, bool confirmed) {
        if (epoch != document || finished) return;
        // The worker sends ordered, final replies. A gap or a replay is
        // ambiguous, even if the number of positive replies looks right.
        if (received == issued || !matches(intent) || !confirmed) {
            failed = true;
            return;
        }
        ++received;
    }

    bool reserve(Id epoch, Storage kind, Id save, Clock::time_point until, Id through = 0) {
        if ((kind != Storage::Current && kind != Storage::Copy) || !save || request
            || epoch != document || !document)
            return false;
        if constexpr (Writes == SessionPrefix) {
            // A save can arrive during the notification of an edit which
            // the caller has not yet handed to the IPC owner. Refuse now.
            if (!through || through != issued) failed = true;
        } else if (issued != Writes || through) {
            return false;
        }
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
    bool append(Id intent) {
        if constexpr (Writes == SessionPrefix) {
            return intent == issued + 1;
        } else {
            if (issued == Writes || (issued && intent <= ids[issued - 1])) return false;
            ids[issued] = intent;
            return true;
        }
    }
    bool matches(Id intent) const {
        if constexpr (Writes == SessionPrefix) return intent == received + 1;
        else return intent == ids[received];
    }

    Id document, request = 0;
    Storage operation = Storage::Unknown;
    std::array<Id, Writes> ids{};
    Id issued = 0, received = 0;
    bool failed = false, finished = false;
    Clock::time_point deadline{};
};

using PairSave = TableSave<2>;
using ReturnSave = TableSave<3>;
using PrefixSave = TableSave<SessionPrefix>;
}
