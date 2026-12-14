#pragma once
#include "GuardedPaste.hxx"

namespace stock_probe {
// Schedule from VCL so a close request can deterministically win *after*
// enqueue but before delivery. No sleeps or nested waits on the VCL thread.
class CloseProbe final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    using Callback = css::uno::Reference<css::awt::XCallback>;
    css::uno::Reference<css::awt::XRequestCallback> queue;
    Callback job;
    std::shared_ptr<QueuedPaste> claim;
    GuardedPaste::Trace trace;
    bool cancel;
public:
    CloseProbe(QueueFence &q, Callback op, std::shared_ptr<QueuedPaste> c,
               GuardedPaste::Trace sink, bool before)
        : queue(q.requestQueue()), job(std::move(op)), claim(std::move(c)), trace(sink), cancel(before) {}

    void SAL_CALL notify(const css::uno::Any &id) override {
        queue->addCallback(job, id);
        trace("paste.enqueued");
        if (cancel) {
            trace("close.request");
            if (!claim->cancel()) std::_Exit(81);
            trace("cancel.won");
            queue->addCallback(job, id); // Late duplicate must not touch the document either.
        }
    }

    static GuardedPaste::Result run(QueueFence &q, LibreOfficeKitDocument *d, int view,
                                    const Position &target, const char *url, const char *type,
                                    const char *data, GuardedPaste::Trace trace, bool before) {
        Callback retained;
        auto pending = GuardedPaste::enqueue(q, d, view, target, url, type, data, trace,
            [&](const Callback &job, const css::uno::Any &id, const auto &claim) {
                retained = job;
                Callback schedule(new CloseProbe(q, job, claim, trace, before));
                q.requestQueue()->addCallback(schedule, id);
            });
        if (!pending.hasOutcome()) std::_Exit(82);
        trace("outcome.ready");
        if (!before) {
            trace("close.request");
            if (pending.cancel()) std::_Exit(83);
            trace("cancel.lost");
        }
        if (!q.synchronize()) std::_Exit(84);
        // Even an acknowledged queue marker must not authorize close while
        // another strong callback reference still holds the cell and model.
        if (!retained.is() || !pending.holdsReferences()) std::_Exit(85);
        trace("close.held");
        retained.clear();
        auto result = pending.drain();
        trace("document.refs.released");
        return result;
    }
};
}
