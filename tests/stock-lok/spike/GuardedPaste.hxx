#pragma once
#include "Position.hxx"
#include "QueueFence.hxx"
#include <com/sun/star/text/XText.hpp>
#include <atomic>
#include <future>
#include <string>
#include <string_view>

namespace stock_probe {
// One disposable helper, one document, one queued operation. No Qt callbacks,
// captured stack references, borrowed clipboard buffers or nested waits in notify.
class GuardedPaste final : public cppu::WeakImplHelper1<css::awt::XCallback> {
public:
    enum class Result { Rejected, Confirmed, Uncertain };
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

    bool onTarget() const {
        auto *api = doc->pClass;
        if (view < 0 || api->getView(doc) != view || api->getViewsCount(doc) != 1)
            return false;
        const auto actual = Position::read(context, source.c_str());
        return actual.sameTable(expected) && actual.cell == expected.cell && actual.collapsed;
    }

    Result apply() {
        // The only admitted workflow is single-line plain text into a known blank cell.
        // Same cell identity alone would allow appending to an intervening edit.
        if (mime != "text/plain;charset=utf-8" || bytes.empty() ||
            bytes.find_first_of("\r\n\t\0", 0, 4) != std::string::npos || !onTarget())
            return Result::Rejected;
        css::uno::Reference<css::text::XText> text(expected.cell, css::uno::UNO_QUERY);
        if (!text.is() || !text->getString().isEmpty() ||
            std::chrono::steady_clock::now() >= deadline)
            return Result::Rejected;
        if (trace) trace("paste.B.issue");
        const bool dispatched = doc->pClass->paste(doc, mime.c_str(), bytes.data(), bytes.size());
        if (trace) trace(dispatched ? "native.true" : "native.false");
        if (!dispatched || !onTarget())
            return Result::Uncertain;
        const auto content = rtl::OUStringToOString(text->getString(), RTL_TEXTENCODING_UTF8);
        if (std::string_view(content.getStr(), content.getLength()) != bytes ||
            std::chrono::steady_clock::now() >= deadline)
            return Result::Uncertain;
        if (trace) trace("paste.B.readback");
        return Result::Confirmed;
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
