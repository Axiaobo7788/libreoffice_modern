#pragma once
#include "Position.hxx"
#include <com/sun/star/frame/DispatchHelper.hpp>
#include <com/sun/star/frame/DispatchResultEvent.hpp>
#include <com/sun/star/frame/DispatchResultState.hpp>
#include <com/sun/star/frame/XDispatchProvider.hpp>

namespace stock_probe {
// Diagnostic comparison only. This explicitly moves one cell. It never sends
// Tab and does not implement Writer's context-dependent keyboard handling.
struct CellDispatch {
    const char *state;
    const char *value;

    static CellDispatch run(const css::uno::Reference<css::uno::XComponentContext> &context,
                            const Position &from, bool forward) {
        using namespace css;
        uno::Reference<frame::XDispatchProvider> provider(from.controller->getFrame(), uno::UNO_QUERY_THROW);
        uno::Sequence<beans::PropertyValue> args(forward ? 2 : 1);
        args[0].Name = rtl::OUString::createFromAscii("OnMainThread");
        args[0].Value <<= true;
        if (forward) {
            args[1].Name = rtl::OUString::createFromAscii("AppendLineInReadonlyFlag");
            args[1].Value <<= false;
        }
        const auto command = rtl::OUString::createFromAscii(forward ? ".uno:JumpToNextCell" : ".uno:JumpToPrevCell");
        const auto reply = frame::DispatchHelper::create(context)->executeDispatch(
            provider, command, rtl::OUString::createFromAscii("_self"), 0, args);
        frame::DispatchResultEvent result;
        if (!(reply >>= result)) return {"unavailable", "unknown"};
        bool value = false;
        return {result.State == frame::DispatchResultState::SUCCESS ? "success" :
                result.State == frame::DispatchResultState::FAILURE ? "failure" : "unknown",
                (result.Result >>= value) ? (value ? "true" : "false") :
                result.Result.hasValue() ? "other" : "void"};
    }
};
}
