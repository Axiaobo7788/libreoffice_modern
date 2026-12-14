#pragma once
// Only the generated single-view table. The overlap arm deliberately lets
// notified Save start with a queued edit. Never use it for real documents.
#include "GuardedPaste.hxx"
#include <com/sun/star/document/XDocumentEventBroadcaster.hpp>
#include <com/sun/star/document/XDocumentEventListener.hpp>
#include <com/sun/star/util/XModifiable.hpp>
#include <functional>

namespace stock_probe {
class NestedSave final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    using Log = void (*)(std::string, std::string);
    using Job = GuardedPaste;
    using Result = Job::Result;
    class Events final : public cppu::WeakImplHelper1<css::document::XDocumentEventListener> {
        const Log log;
        const sal_Int64 ticket;
        // Own only this claim, never the callback or its document references.
        const std::shared_ptr<QueuedPaste> cancelOnSave;
    public:
        Events(Log sink, sal_Int64 id, std::shared_ptr<QueuedPaste> claim)
            : log(sink), ticket(id), cancelOnSave(std::move(claim)) {}
        void SAL_CALL documentEventOccured(const css::document::DocumentEvent &event) override {
            auto s = rtl::OUStringToOString(event.EventName, RTL_TEXTENCODING_UTF8);
            log("file.event", std::string(s.getStr(), s.getLength()));
            if (cancelOnSave && event.EventName == rtl::OUString::createFromAscii("OnSave")) {
                // A notification can invalidate a pending edit. It cannot veto
                // the save, and losing this race says nothing about the write.
                log(cancelOnSave->cancel() ? "cancel.won" : "cancel.lost", std::to_string(ticket));
            }
        }
        void SAL_CALL disposing(const css::lang::EventObject &) override { log("file.disposed", {}); }
    };

    const sal_Int64 ticket;
    std::atomic<bool> entered{false};
    std::function<bool()> action;
    std::promise<bool> done;

    explicit NestedSave(sal_Int64 id, std::function<bool()> fn) : ticket(id), action(std::move(fn)) {}
    // Only the external owner waits. Drop every captured reference before waking it.
    static bool turn(QueueFence &q, std::function<bool()> fn) {
        auto *op = new NestedSave(q.reserve(), std::move(fn));
        css::uno::Reference<css::awt::XCallback> owner(op);
        auto result = op->done.get_future();
        q.requestQueue()->addCallback(owner, css::uno::Any(op->ticket));
        if (result.wait_for(std::chrono::seconds(5)) != std::future_status::ready) std::_Exit(80);
        return result.get();
    }

public:
    void SAL_CALL notify(const css::uno::Any &payload) override {
        sal_Int64 id = 0;
        if (entered.exchange(true) || !(payload >>= id) || !ticket || id != ticket) std::_Exit(81);
        try {
            const bool result = action();
            action = {};
            done.set_value(result);
        } catch (...) { std::_Exit(82); }
    }

    static Result run(QueueFence &q, LibreOfficeKitDocument *doc, const std::string &source,
                      const std::string &mode, const char *mime, const std::string &a,
                      const std::string &b, Log log, Job::Trace trace) {
        auto *api = doc->pClass;
        const int view = api->getView(doc);
        const auto ctx = q.ctx();
        const auto start = Position::read(ctx, source.c_str());
        if (view < 0 || !start.table.is() || !start.cell.is() || !start.collapsed ||
            start.cell != start.table->getCellByName(rtl::OUString::createFromAscii("A1"))) std::_Exit(83);
        auto target = start;
        target.cell = start.adjacent(false);
        if (!target.cell.is() || target.cell != start.table->getCellByName(
                rtl::OUString::createFromAscii("B1"))) std::_Exit(84);
        css::uno::Reference<css::document::XDocumentEventBroadcaster> files(start.model, css::uno::UNO_QUERY_THROW);
        css::uno::Reference<css::document::XDocumentEventListener> events;
        css::uno::Reference<css::util::XModifiable> model(start.model, css::uno::UNO_QUERY_THROW);
        auto valid = [=](const Position &where, const std::string &expected) {
            const auto here = Position::read(ctx, source.c_str());
            auto text = [](const Position &cell) {
                css::uno::Reference<css::text::XText> x(cell.cell, css::uno::UNO_QUERY_THROW);
                auto bytes = rtl::OUStringToOString(x->getString(), RTL_TEXTENCODING_UTF8);
                return std::string(bytes.getStr(), bytes.getLength());
            };
            return api->getViewsCount(doc) == 1 && api->getView(doc) == view && here.sameTable(where)
                && here.cell == where.cell && here.collapsed && model->isModified()
                && text(start) == a && text(target) == expected;
        };
        auto save = [=] {
            log("save.issue", mode);
            api->postUnoCommand(doc, ".uno:Save", nullptr, true);
            log("save.posted", {});
        };
        auto tab = [=] {
            api->postKeyEvent(doc, LOK_KEYEVENT_KEYINPUT, 0, 1282);
            api->postKeyEvent(doc, LOK_KEYEVENT_KEYUP, 0, 1282);
        };
        const bool overlap = mode == "nested-early" || mode == "nested-cancel";
        const bool watch = mode == "nested-cancel" || mode == "nested-late";
        const auto queue = q.requestQueue();
        auto pending = Job::enqueue(q, doc, view, target, source.c_str(), mime, b, trace,
            [&](const auto &job, const auto &id, const auto &claim) {
                sal_Int64 n = 0;
                if (!(id >>= n) || n <= 0) std::_Exit(86);
                events.set(new Events(log, n, watch ? claim : nullptr));
                turn(q, [=] {
                    files->addDocumentEventListener(events);
                    if (!valid(start, "")) std::_Exit(85);
                    if (mode == "nested-omit") log("tab.deliberately.omitted", {});
                    else { log("tab.issue", {}); tab(); }
                    if (mode == "nested-extra") { log("tab.extra", {}); tab(); }
                    log("edit.queue", std::to_string(n));
                    queue->addCallback(job, id);
                    if (overlap) save();
                    return true;
                });
            });
        const auto effect = pending.drain();
        log("edit.drained", effect == Result::Confirmed ? "confirmed" :
            effect == Result::Rejected ? "rejected" : "unknown");
        bool saved = overlap;
        if (!overlap && effect == Result::Confirmed) {
            if (mode == "nested-move") turn(q, [=] { log("tab.after", {}); tab(); return true; });
            saved = turn(q, [=] {
                if (!valid(target, b)) return false;
                log("save.checked", {});
                save();
                return true;
            });
        }
        if (!saved) log("save.withheld", {});
        turn(q, [=] { files->removeDocumentEventListener(events); return true; });
        if (!q.synchronize()) std::_Exit(87);
        if (mode == "nested-cancel" && effect == Result::Rejected) return effect;
        if (saved) return effect == Result::Confirmed ? effect : Result::Uncertain;
        return effect == Result::Rejected ? effect : Result::Uncertain;
    }
};
}
