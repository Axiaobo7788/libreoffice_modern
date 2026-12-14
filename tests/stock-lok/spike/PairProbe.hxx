#pragma once
#include "GuardedPaste.hxx"

namespace stock_probe {
// Two requests admitted together, one active writer. Only the calling thread
// waits. A previous write can still hold references when its effect is known.
// Never derive the intended destination from an eventual caret.
class PairProbe final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    using Job = GuardedPaste;
    using Callback = css::uno::Reference<css::awt::XCallback>;
    using Log = void (*)(std::string, std::string);
    struct Slot {
        Callback job;
        css::uno::Any id;
        std::shared_ptr<QueuedPaste> claim;
        auto capture() {
            return [this](const Callback &op, const css::uno::Any &payload, const auto &decision) {
                job = op;
                id = payload;
                claim = decision;
            };
        }
        sal_Int64 number() const {
            sal_Int64 n = 0;
            if (!job.is() || !claim || !(id >>= n) || n <= 0) std::_Exit(90);
            return n;
        }
    };
    const css::uno::Reference<css::awt::XRequestCallback> queue;
    LibreOfficeKitDocument *const doc;
    const sal_Int64 ticket;
    const std::string mode;
    const Log log;
    const bool second;
    std::atomic<bool> delivered{false};
    Slot current, previous;
    Position required;
    css::uno::Reference<css::uno::XComponentContext> context;
    const std::string source;
    const int view;

    PairProbe(QueueFence &q, LibreOfficeKitDocument *d, int v, const char *url, Position before,
              bool later, const std::string &test, Log sink)
        : queue(q.requestQueue()), doc(d), ticket(q.reserve()), mode(test), log(sink), second(later),
          required(std::move(before)), context(q.ctx()), source(url), view(v) {}

    void post() {
        auto *api = doc->pClass;
        const auto position = Position::read(context, source.c_str());
        if (api->getView(doc) != view || api->getViewsCount(doc) != 1 ||
            !position.sameTable(required) || !position.collapsed || position.cell != required.cell) {
            log("source.changed", std::to_string(current.number()));
            drop();
            return;
        }
        log(second ? "tab.next.issue" : "tab.issue", {});
        api->postKeyEvent(doc, LOK_KEYEVENT_KEYINPUT, 0, 1282);
        api->postKeyEvent(doc, LOK_KEYEVENT_KEYUP, 0, 1282);
        log(second ? "tab.next.posted" : "tab.posted", {});
        log(second ? "A2.queue" : "B1.queue", std::to_string(current.number()));
        if (second && mode == "pair-stale") {
            log("A2.inject-old-id", std::to_string(previous.number()));
            queue->addCallback(current.job, previous.id);
        }
        queue->addCallback(current.job, current.id);
        if (mode == (second ? "pair-cancel-next" : "pair-cancel-first")) {
            if (!current.claim->cancel()) std::_Exit(92);
            log("cancel.won", std::to_string(current.number()));
        }
        if (second && mode == "pair-duplicate") {
            log("B1.late", std::to_string(previous.number()));
            queue->addCallback(previous.job, previous.id);
        }
    }
    void drop() {
        if (!current.claim->cancel()) std::_Exit(96);
        // Complete the cancelled job without accessing the document.
        queue->addCallback(current.job, current.id);
    }
    void deliver(const Callback &turn) {
        if (mode == "pair-owner") post();
        else queue->addCallback(turn, css::uno::Any(ticket));
    }
public:
    void SAL_CALL notify(const css::uno::Any &arg) override {
        sal_Int64 id = 0;
        if (!(arg >>= id) || id != ticket) std::_Exit(93);
        // Deduplicating just the paste would still allow another Tab or
        // an attempt to cancel a write which has already committed.
        if (delivered.exchange(true)) {
            log("turn.duplicate", std::to_string(current.number()));
            return;
        }
        try { post(); } catch (...) { std::_Exit(94); }
    }

    static Job::Result run(QueueFence &q, LibreOfficeKitDocument *doc, int view,
                           const Position &start, const char *url, const char *mime,
                           const char *b, const char *a2, const std::string &mode, Log log,
                           Job::Trace bLog, Job::Trace aLog) {
        using Clock = std::chrono::steady_clock;
        auto target = start;
        target.cell = start.adjacent(false);
        auto after = target;
        after.cell = target.adjacent(false);
        if (!after.cell.is() || after.adjacent(true) != target.cell ||
            target.cell != start.table->getCellByName(rtl::OUString::createFromAscii("B1")) ||
            after.cell != start.table->getCellByName(rtl::OUString::createFromAscii("A2")))
            std::_Exit(95);
        auto *first = new PairProbe(q, doc, view, url, start, false, mode, log);
        Callback before(first);
        auto *next = new PairProbe(q, doc, view, url, target, true, mode, log);
        Callback later(next);
        std::string buffer(b);
        auto one = Job::enqueue(q, doc, view, target, url, mime, buffer, bLog, first->current.capture());
        buffer.assign(a2);
        auto two = Job::enqueue(q, doc, view, after, url, mime, buffer, aLog, next->current.capture(),
                                mode == "pair-expired" ? Clock::now() : Clock::time_point::max(),
                                mode == "pair-paragraphs" ? Job::Shape::UpToTwoParagraphs : Job::Shape::SingleLine);
        buffer.assign("reused");
        if (!first->ticket || !next->ticket || next->current.number() <= first->current.number())
            std::_Exit(91);
        log("B1.admitted", std::to_string(first->current.number()));
        log("A2.admitted", std::to_string(next->current.number()));
        if (mode == "pair-duplicate" || mode == "pair-stale") next->previous = first->current;
        first->deliver(before);
        const auto effect = one.result();
        if (mode == "pair-replay") {
            log("turn.replay", std::to_string(first->current.number()));
            first->deliver(before);
            if (!q.synchronize()) std::_Exit(97);
        }
        before.clear();
        // Only a known write or a deliberate pre-dispatch cancellation can
        // advance. The second key also checks its own origin at delivery.
        if (effect == Job::Result::Confirmed ||
            (effect == Job::Result::Rejected && mode == "pair-cancel-first")) {
            log("advance", std::to_string(next->current.number()));
            next->deliver(later);
        } else {
            log("withheld", std::to_string(next->current.number()));
            next->drop();
        }
        later.clear();
        const auto left = one.drain(), right = two.drain();
        auto describe = [](Job::Result result) {
            return result == Job::Result::Confirmed ? "confirmed" :
                   result == Job::Result::Rejected ? "rejected" : "uncertain";
        };
        // Collection order is not execution order. Native events have separate tags.
        log("B1.drained", describe(left));
        log("A2.drained", describe(right));
        if (left == Job::Result::Uncertain || right == Job::Result::Uncertain)
            return Job::Result::Uncertain;
        return left == Job::Result::Confirmed ? right : left;
    }
};
}
