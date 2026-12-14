#pragma once
#include "PastePermit.hxx"
#include "Position.hxx"
#include "QueueFence.hxx"
#include <com/sun/star/text/XText.hpp>
#include <algorithm>
#include <atomic>
#include <future>
#include <memory>
#include <string>
#include <string_view>

namespace stock_probe {
// One instance per queued operation in a disposable helper. No Qt callbacks,
// captured stack references, borrowed clipboard buffers or nested waits in notify.
class GuardedPaste final : public cppu::WeakImplHelper1<css::awt::XCallback> {
public:
    enum class Result { Rejected, Confirmed, Uncertain };
    enum class Shape { SingleLine, UpToTwoParagraphs };
    static constexpr bool admits(std::string_view s, Shape shape) {
        if (s.empty() || s.find_first_of("\r\t\0", 0, 3) != std::string_view::npos) return false;
        const auto lf = s.find('\n');
        return lf == std::string_view::npos ||
               (shape == Shape::UpToTwoParagraphs && lf > 0 && lf + 1 < s.size() &&
                s.find('\n', lf + 1) == std::string_view::npos);
    }
    using Trace = void (*)(const char *);
    class Pending {
        std::shared_ptr<QueuedPaste> claim;
        std::shared_future<Result> outcome;
        std::future<void> released;
        std::chrono::steady_clock::time_point deadline;

    public:
        explicit Pending(GuardedPaste &op)
            : claim(op.claim), outcome(op.done.get_future()),
              released(op.release.signal.get_future()), deadline(op.drainDeadline) {}
        Pending(Pending &&) = default;
        ~Pending() {
            if (released.valid()) std::_Exit(78); // Owner dropped an undrained probe.
        }
        bool cancel() { return claim->cancel(); }
        bool hasOutcome() const { return outcome.wait_until(deadline) == std::future_status::ready; }
        Result result() const {
            if (!hasOutcome()) std::_Exit(78);
            return outcome.get();
        }
        bool holdsReferences() const {
            return released.wait_for(std::chrono::seconds(0)) == std::future_status::timeout;
        }

        // Owner thread only. Never block the VCL callback on its own release.
        Result drain() {
            if (!hasOutcome() || released.wait_until(deadline) != std::future_status::ready)
                std::_Exit(78); // Disposable probe only, no early document teardown.
            released.get();
            return outcome.get();
        }
    };
private:
    // Declared first so all captured UNO references have been released before
    // the owner is allowed to close. notify() returning a result is too early.
    struct Release {
        std::promise<void> signal;
        ~Release() { signal.set_value(); }
    } release;
    const std::shared_ptr<QueuedPaste> claim = std::make_shared<QueuedPaste>();
    const sal_Int64 ticket;
    // Expiring the right to write does not release a queued callback's references.
    const std::chrono::steady_clock::time_point drainDeadline;
    const std::chrono::steady_clock::time_point deadline;
    LibreOfficeKitDocument *const doc;
    const int view;
    const Position expected;
    const css::uno::Reference<css::uno::XComponentContext> context;
    const std::string source, mime, bytes, suffix;
    const Shape shape;
    const Trace trace;
    std::atomic<bool> entered{false};
    std::promise<Result> done;

    GuardedPaste(QueueFence &queue, LibreOfficeKitDocument *d, int v, const Position &target,
                 const char *url, const char *type, std::string data, Trace sink,
                 std::chrono::steady_clock::time_point expires, Shape input, std::string original)
        : ticket(queue.reserve()), drainDeadline(std::chrono::steady_clock::now() + std::chrono::seconds(3)),
          deadline(std::min(drainDeadline, expires)),
          doc(d), view(v), expected(target), context(queue.ctx()), source(url),
          mime(type), bytes(std::move(data)), suffix(std::move(original)), shape(input), trace(sink) {}

    bool onTarget() const {
        auto *api = doc->pClass;
        if (view < 0 || api->getView(doc) != view || api->getViewsCount(doc) != 1)
            return false;
        const auto actual = Position::read(context, source.c_str());
        return actual.sameTable(expected) && actual.cell == expected.cell && actual.collapsed;
    }

    Result apply() {
        // Same cell identity alone would allow appending to an intervening edit.
        if (mime != "text/plain;charset=utf-8" || !admits(bytes, shape) || !onTarget())
            return Result::Rejected;
        css::uno::Reference<css::text::XText> text(expected.cell, css::uno::UNO_QUERY);
        if (!text.is()) return Result::Rejected;
        // Only a collapsed start in the captured plain-text cell. A detached
        // range measures the prefix without touching the view selection.
        auto matches = [&](std::string_view prefix) -> bool {
            const auto whole = rtl::OUStringToOString(text->getString(), RTL_TEXTENCODING_UTF8);
            const std::string_view actual(whole.getStr(), whole.getLength());
            if (actual.size() != prefix.size() + suffix.size() ||
                actual.substr(0, prefix.size()) != prefix || actual.substr(prefix.size()) != suffix)
                return false;
            if (suffix.empty()) return true; // Preserve the original blank-cell experiment.
            css::uno::Reference<css::text::XTextViewCursorSupplier> viewSource(expected.controller,
                                                                             css::uno::UNO_QUERY_THROW);
            auto range = text->createTextCursorByRange(viewSource->getViewCursor()->getStart());
            if (!range.is()) return false;
            range->gotoStart(true);
            if (prefix.empty()) return range->isCollapsed();
            const auto left = rtl::OUStringToOString(range->getString(), RTL_TEXTENCODING_UTF8);
            return std::string_view(left.getStr(), left.getLength()) == prefix;
        };
        if ((!suffix.empty() && (shape != Shape::SingleLine || !admits(suffix, shape))) ||
            !matches({}) ||
            std::chrono::steady_clock::now() >= deadline)
            return Result::Rejected;
        if (!claim->start()) return Result::Rejected;
        if (trace) trace("paste.B.issue");
        const bool dispatched = doc->pClass->paste(doc, mime.c_str(), bytes.data(), bytes.size());
        if (trace) trace(dispatched ? "native.true" : "native.false");
        if (!dispatched || !onTarget())
            return Result::Uncertain;
        if (!matches(bytes) ||
            std::chrono::steady_clock::now() >= deadline)
            return Result::Uncertain;
        if (trace) trace("paste.B.readback");
        return Result::Confirmed;
    }
public:
    void SAL_CALL notify(const css::uno::Any &payload) override {
        if (entered.exchange(true)) return;
        sal_Int64 id = 0;
        if (claim->cancelled()) {
            if (trace) trace("cancel.before-access");
            done.set_value(Result::Rejected);
            return;
        }
        if (!(payload >>= id) || id != ticket || std::chrono::steady_clock::now() >= deadline) {
            if (trace) trace("refused.before-access");
            done.set_value(Result::Rejected);
            return;
        }
        if (trace) trace("target.check");
        try {
            done.set_value(apply());
        } catch (...) {
            std::_Exit(77); // The effect may already have happened. Never retry it.
        }
    }

    template<class Post>
    [[nodiscard]] static Pending enqueue(QueueFence &queue, LibreOfficeKitDocument *d, int view,
                                       const Position &target, const char *url, const char *type,
                                       std::string data, Trace sink, Post post,
                                       std::chrono::steady_clock::time_point expires =
                                           std::chrono::steady_clock::time_point::max(),
                                       Shape shape = Shape::SingleLine, std::string original = {}) {
        auto *op = new GuardedPaste(queue, d, view, target, url, type, std::move(data), sink, expires, shape, std::move(original));
        css::uno::Reference<css::awt::XCallback> keep(op);
        Pending pending(*op);
        if (!d || !target.cell.is() || !op->ticket) {
            op->done.set_value(Result::Rejected);
            return pending;
        }
        try {
            post(keep, css::uno::Any(op->ticket), op->claim);
        } catch (...) { std::_Exit(79); }
        return pending;
    }

    static Result submit(QueueFence &queue, LibreOfficeKitDocument *d, int view,
                         const Position &target, const char *url, const char *type,
                         std::string data, Trace sink = nullptr, Shape shape = Shape::SingleLine,
                         std::string original = {}) {
        try {
            return enqueue(queue, d, view, target, url, type, std::move(data), sink,
                           [&](const auto &callback, const auto &id, const auto &) {
                               queue.requestQueue()->addCallback(callback, id);
                           }, std::chrono::steady_clock::time_point::max(), shape, std::move(original)).drain();
        } catch (...) { std::_Exit(79); }
    }
};
}
