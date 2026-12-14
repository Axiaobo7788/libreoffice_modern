#pragma once
#include "GuardedPaste.hxx"
#include <cstdlib>

namespace stock_probe {
// Only the current isolated Kit view is touched. Change both possible
// external sources while the job is queued, before its callback can run.
struct PayloadControl {
    LibreOfficeKitDocument *doc;
    std::string caller;
    static constexpr const char *mime = "text/plain;charset=utf-8";
    static constexpr std::string_view other = "second packet";

    bool matches(std::string_view expected) const {
        const char *types[] = {mime, nullptr};
        size_t count = 0, *sizes = nullptr;
        char **formats = nullptr, **streams = nullptr;
        bool ok = doc->pClass->getClipboard(doc, types, &count, &formats, &sizes, &streams)
            && count == 1 && formats && formats[0] && std::string_view(formats[0]) == mime
            && streams && streams[0] && sizes && std::string_view(streams[0], sizes[0]) == expected;
        for (size_t i = 0; i < count; ++i) {
            if (formats) std::free(formats[i]);
            if (streams) std::free(streams[i]);
        }
        std::free(formats);
        std::free(streams);
        std::free(sizes);
        return ok;
    }

    bool replace() {
        for (char &ch : caller) ch = 'x';
        const char *type = mime, *data = other.data();
        const size_t length = other.size();
        return doc->pClass->setClipboard(doc, 1, &type, &length, &data) && matches(other);
    }
};

// Schedule from VCL so a close request can deterministically win *after*
// enqueue but before delivery. No sleeps or nested waits on the VCL thread.
class CloseProbe final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    using Callback = css::uno::Reference<css::awt::XCallback>;
    css::uno::Reference<css::awt::XRequestCallback> queue;
    Callback job;
    std::shared_ptr<QueuedPaste> claim;
    GuardedPaste::Trace trace;
    bool cancel;
    std::shared_ptr<PayloadControl> payload;
public:
    CloseProbe(QueueFence &q, Callback op, std::shared_ptr<QueuedPaste> c,
               GuardedPaste::Trace sink, bool before, std::shared_ptr<PayloadControl> control)
        : queue(q.requestQueue()), job(std::move(op)), claim(std::move(c)), trace(sink), cancel(before),
          payload(std::move(control)) {}

    void SAL_CALL notify(const css::uno::Any &id) override {
        queue->addCallback(job, id);
        trace("paste.enqueued");
        if (payload) {
            if (!payload->replace()) std::_Exit(86);
            trace("caller.reused.clipboard.replaced");
        }
        if (cancel) {
            trace("close.request");
            if (!claim->cancel()) std::_Exit(81);
            trace("cancel.won");
            queue->addCallback(job, id); // Late duplicate must not touch the document either.
        }
    }

    static GuardedPaste::Result run(QueueFence &q, LibreOfficeKitDocument *d, int view,
                                    const Position &target, const char *url, const char *type,
                                    const char *data, GuardedPaste::Trace trace, bool before, bool reuse) {
        Callback retained;
        const std::string original(data);
        auto control = reuse ? std::make_shared<PayloadControl>(PayloadControl{d, original}) : nullptr;
        auto pending = GuardedPaste::enqueue(q, d, view, target, url, type,
            control ? control->caller : original, trace,
            [&](const Callback &job, const css::uno::Any &id, const auto &claim) {
                retained = job;
                Callback schedule(new CloseProbe(q, job, claim, trace, before, control));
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
        if (control) {
            if (control->matches(PayloadControl::other)) trace("kit.second");
            else if (control->matches(data)) trace("kit.request");
            else trace("kit.unexpected");
        }
        return result;
    }
};
}
