#pragma once
#include "Position.hxx"
#include "QueueFence.hxx"
#include <atomic>
#include <future>
#include <string>

namespace stock_probe {
// One disposable helper, one document, one queued operation. No Qt callbacks,
// captured stack references, borrowed clipboard buffers or nested waits in notify.
class GuardedPaste final : public cppu::WeakImplHelper1<css::awt::XCallback> {
public:
    enum class Result { Rejected, Dispatched, Declined };
    using Trace = void (*)(const char *);
private:
    const sal_Int64 ticket;
    const std::chrono::steady_clock::time_point deadline;
    LibreOfficeKitDocument *const doc;
    const int view;
    const Position expected;
    const css::uno::Reference<css::uno::XComponentContext> context;
    const std::string source, mime, bytes;
    const Trace trace;
    std::atomic<bool> entered{false};
    std::promise<Result> done;

    GuardedPaste(QueueFence &queue, LibreOfficeKitDocument *d, int v, const Position &target,
                 const char *url, const char *type, std::string data, Trace sink)
        : ticket(queue.reserve()), deadline(std::chrono::steady_clock::now() + std::chrono::seconds(3)),
          doc(d), view(v), expected(target), context(queue.ctx()), source(url),
          mime(type), bytes(std::move(data)), trace(sink) {}

    Result apply() {
        auto *api = doc->pClass;
        if (view < 0 || api->getView(doc) != view || api->getViewsCount(doc) != 1)
            return Result::Rejected;
        const auto actual = Position::read(context, source.c_str());
        if (!actual.sameTable(expected) || actual.cell != expected.cell || !actual.collapsed ||
            std::chrono::steady_clock::now() >= deadline)
            return Result::Rejected;
        if (trace) trace("paste.B.issue");
        return api->paste(doc, mime.c_str(), bytes.data(), bytes.size())
                   ? Result::Dispatched : Result::Declined;
    }
public:
    void SAL_CALL notify(const css::uno::Any &payload) override {
        if (entered.exchange(true)) return;
        sal_Int64 id = 0;
        if (trace) trace("target.check");
        if (!(payload >>= id) || id != ticket || std::chrono::steady_clock::now() >= deadline) {
            done.set_value(Result::Rejected);
            return;
        }
        try {
            done.set_value(apply());
        } catch (...) {
            std::_Exit(77); // The effect may already have happened. Never retry it.
        }
    }

    static Result submit(QueueFence &queue, LibreOfficeKitDocument *d, int view,
                         const Position &target, const char *url, const char *type,
                         std::string data, Trace sink = nullptr) {
        if (!d || !target.cell.is()) return Result::Rejected;
        auto *op = new GuardedPaste(queue, d, view, target, url, type, std::move(data), sink);
        css::uno::Reference<css::awt::XCallback> keep(op);
        if (!op->ticket) return Result::Rejected;
        auto result = op->done.get_future();
        try {
            queue.requestQueue()->addCallback(keep, css::uno::Any(op->ticket));
            // No process may release a borrowed LOK document while a callback can still use it.
            // This fail-stop is only for disposable probes. It is not an editor recovery policy.
            if (result.wait_until(op->deadline) != std::future_status::ready) std::_Exit(78);
            return result.get();
        } catch (...) { std::_Exit(79); }
    }
};
}
