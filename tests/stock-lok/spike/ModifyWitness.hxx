#pragma once
#include "Position.hxx"
#include <com/sun/star/util/XModifyBroadcaster.hpp>
#include <cppuhelper/implbase1.hxx>
#include <atomic>

namespace stock_probe {
// Diagnostic only. An ordinary UNO modify listener can run inside paste().
// The controlled variant moves the existing caret once without editing text.
class ModifyWitness final : public cppu::WeakImplHelper1<css::util::XModifyListener> {
    std::atomic<bool> fired{false};
    css::uno::Reference<css::text::XTextViewCursor> cursor;
    css::uno::Reference<css::text::XTextRange> destination;
    void (*trace)(const char *);
public:
    ModifyWitness(const Position &from, const css::uno::Reference<css::table::XCell> &cell,
                  bool move, void (*sink)(const char *)) : trace(sink) {
        using namespace css;
        if (move) {
            cursor = uno::Reference<text::XTextViewCursorSupplier>(
                from.controller, uno::UNO_QUERY_THROW)->getViewCursor();
            destination = uno::Reference<text::XText>(cell, uno::UNO_QUERY_THROW)->getStart();
        }
    }

    void SAL_CALL disposing(const css::lang::EventObject &) override {}
    void SAL_CALL modified(const css::lang::EventObject &) override {
        if (fired.exchange(true)) return;
        trace("modify.first");
        if (destination.is() && cursor.is()) {
            try {
                cursor->gotoRange(destination, false);
                trace("modify.moved");
            } catch (const css::uno::Exception &) {
                trace("modify.move-declined");
            }
        }
        trace("modify.end");
    }
};
}
