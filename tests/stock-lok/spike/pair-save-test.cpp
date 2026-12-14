#include "PairSave.hxx"

using Cut = stock_probe::PairSave;
using Storage = Cut::Storage;

static int exercise(Storage kind) {
    const auto other = kind == Storage::Current ? Storage::Copy : Storage::Current;
    using A = Cut::Action;
    const auto now = Cut::Clock::now();
    const auto end = now + std::chrono::seconds(1);
    for (int completed : {0, 1, 2}) {
        Cut cut(42);
        if (cut.reserve(42, kind, 9, end) || !cut.issue(42, 7)) return 1;
        if (completed) cut.receipt(42, 7, true);
        if (!cut.issue(42, 12)) return 2;
        if (completed == 2) cut.receipt(42, 12, true);
        if (cut.reserve(42, Storage::Unknown, 9, end)) return 12;
        if (cut.reserve(41, kind, 9, end) || !cut.reserve(42, kind, 9, end)
            || cut.reserve(42, kind, 10, end)) return 3;
        if (cut.reserve(42, other, 9, end) || cut.take(42, other, 9, now) != A::None)
            return 13;
        cut.receipt(41, 12, true);
        if (cut.take(41, kind, 9, end) != A::None || cut.take(42, kind, 10, end) != A::None) return 4;
        if (!completed) cut.receipt(42, 7, true);
        if (completed < 2) {
            if (cut.take(42, kind, 9, now) != A::None) return 5;
            cut.receipt(42, 12, true);
        }
        if (cut.take(42, other, 9, now) != A::None
            || cut.take(42, Storage::Unknown, 9, now) != A::None) return 14;
        if (cut.take(42, kind, 9, now) != A::Send || cut.take(42, kind, 9, end) != A::None) return 6;
    }
    enum Fault { OutOfOrder, FirstRejected, Duplicate, ForeignIntent,
                 NewEdit, Missing, SecondRejected, AtDeadline };
    for (auto cause : {OutOfOrder, FirstRejected, Duplicate, ForeignIntent,
                       NewEdit, Missing, SecondRejected, AtDeadline}) {
        Cut cut(42);
        if (!cut.issue(42, 7) || !cut.issue(42, 12) || !cut.reserve(42, kind, 9, end)) return 7;
        if (cause == OutOfOrder) cut.receipt(42, 12, true); // out of order
        cut.receipt(42, 7, cause != FirstRejected);
        if (cause == Duplicate) cut.receipt(42, 7, true); // replay
        if (cause == ForeignIntent) cut.receipt(42, 15, true); // wrong intent
        if (cause == NewEdit && cut.issue(42, 13)) return 8; // later mutation
        if (cause != Missing) cut.receipt(42, 12, cause != SecondRejected);
        const auto decision = cause == Missing || cause == AtDeadline ? end : now;
        if (cut.take(42, other, 9, decision) != A::None) return 15;
        if (cut.take(42, kind, 9, decision) != A::Refuse) return 9;
        cut.receipt(42, 12, true);
        if (cut.take(42, kind, 9, end) != A::None) return 10;
    }
    Cut missing(0), malformed(42);
    if (missing.issue(0, 1) || malformed.issue(41, 1) || malformed.issue(42, 0)
        || !malformed.issue(42, 1) || malformed.issue(42, 1)
        || !malformed.issue(42, 4) || malformed.reserve(42, kind, 0, end)
        || !malformed.reserve(42, kind, 5, end) || malformed.take(42, kind, 5, now) != A::Refuse)
        return 11;
    return 0;
}

int main() {
    for (auto kind : {Storage::Current, Storage::Copy})
        if (int result = exercise(kind)) return result;
}
