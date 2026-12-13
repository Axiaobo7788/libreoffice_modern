#pragma once
// Experimental: only supports one open existing ODT with one Writer view.
#include <com/sun/star/frame/Desktop.hpp>
#include <com/sun/star/frame/XModel.hpp>
#include <com/sun/star/beans/XPropertySet.hpp>
#include <com/sun/star/text/XTextViewCursorSupplier.hpp>
#include <com/sun/star/text/XTextTable.hpp>
#include <com/sun/star/text/XTextTableCursor.hpp>
#include <com/sun/star/table/XCell.hpp>

namespace stock_probe {
struct Position {
    css::uno::Reference<css::frame::XModel> model;
    css::uno::Reference<css::frame::XController> controller;
    css::uno::Reference<css::text::XTextTable> table;
    css::uno::Reference<css::table::XCell> cell;
    bool collapsed = false;
    bool sameTable(const Position &other) const {
        return cell.is() && other.cell.is() && table.is() && table == other.table &&
               model == other.model && controller == other.controller;
    }
    // A detached Writer table cursor, not the editing cursor. No expansion or row insertion.
    // Failure (including an edge with no existing adjacent cell) grants no paste authority.
    css::uno::Reference<css::table::XCell> adjacent(bool backward) const {
        if (!cell.is() || !table.is()) return {};
        try {
            css::uno::Reference<css::beans::XPropertySet> props(cell, css::uno::UNO_QUERY_THROW);
            rtl::OUString name;
            props->getPropertyValue(rtl::OUString::createFromAscii("CellName")) >>= name;
            if (name.isEmpty() || table->getCellByName(name) != cell) return {};
            auto cursor = table->createCursorByCellName(name);
            if (!cursor.is() || cursor->getRangeName() != name) return {};
            if (!(backward ? cursor->goLeft(1, false) : cursor->goRight(1, false))) return {};
            auto next = cursor->getRangeName();
            if (next.isEmpty() || next == name || next.indexOf(':') >= 0) return {};
            auto destination = table->getCellByName(next);
            if (destination != cell) return destination;
        } catch (const css::uno::Exception &) { return {}; }
        return {};
    }
    static Position read(const css::uno::Reference<css::uno::XComponentContext> &ctx,
                         const char *source) {
        using namespace css;
        using uno::Reference;
        using uno::UNO_QUERY_THROW;
        Position p;
        try {
            auto desktop = frame::Desktop::create(ctx);
            auto docs = desktop->getComponents()->createEnumeration();
            if (!docs->hasMoreElements()) return {};
            p.model.set(docs->nextElement(), UNO_QUERY_THROW);
            if (docs->hasMoreElements() || p.model->getURL() != rtl::OUString::fromUtf8(source)) return {};
            p.controller = p.model->getCurrentController();
            auto cursor = Reference<text::XTextViewCursorSupplier>(p.controller, UNO_QUERY_THROW)->getViewCursor();
            if (!cursor.is()) return {};
            p.collapsed = cursor->isCollapsed();
            Reference<beans::XPropertySet> props(cursor,UNO_QUERY_THROW);
            props->getPropertyValue(rtl::OUString::createFromAscii("Cell")) >>= p.cell;
            props->getPropertyValue(rtl::OUString::createFromAscii("TextTable")) >>= p.table;
        } catch (const uno::Exception &) { return {}; }
        return p;
    }
};
}
