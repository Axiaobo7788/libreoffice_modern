// Standalone Linux stock LibreOfficeKit probe. No Qt, worker, IPC or application state.
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <vector>
#include <unistd.h>
#ifdef M1_SDK_GUARD
#include "spike/QueueFence.hxx"
#include "spike/GuardedPaste.hxx"
#include "spike/ModifyWitness.hxx"
#include "spike/CellDispatch.hxx"
#include "spike/CloseProbe.hxx"
#include "spike/PairProbe.hxx"
#include "spike/NestedSave.hxx"
#endif

using namespace std::chrono;
namespace {
constexpr char build[] = "861effc5289d539f15c4c18d1ba8579ffd78728b";
constexpr char mime[] = "text/plain;charset=utf-8";
constexpr char first[] = "A1 中文";
constexpr char second[] = "B1 value";
constexpr char third[] = "A2 value";
struct Event {
    long long ns;
    int tid;
    std::string name, detail;
};
std::mutex lock;
std::condition_variable changed;
std::vector<Event> events;

void record(std::string name, std::string detail = {}) {
    std::lock_guard guard(lock);
    auto ns = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
    events.push_back({ns, gettid(), std::move(name), std::move(detail)});
    changed.notify_all();
}
[[noreturn]] void finish(int result) {
    std::lock_guard guard(lock);
    int seq = 0;
    for (auto &e : events) {
        for (char &ch : e.detail)
            if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
        printf("%d\t%lld\t%d\t%s\t%s\n", ++seq, e.ns, e.tid, e.name.c_str(), e.detail.c_str());
    }
    fflush(stdout);
    std::_Exit(result);
}
void callback(int kind, const char *payload, void *) {
    std::string data = payload ? payload : "";
    switch (kind) {
        case LOK_CALLBACK_STATE_CHANGED:
            if (data.find(".uno:StateTableCell=") != 0 && data.find(".uno:ModifiedStatus=") != 0)
                return;
            break;
        case LOK_CALLBACK_UNO_COMMAND_RESULT:
        case LOK_CALLBACK_A11Y_FOCUS_CHANGED:
        case LOK_CALLBACK_A11Y_CARET_CHANGED:
        case LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED:
        case LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR:
            break;
        default: return;
    }
    record("callback." + std::to_string(kind), data);
}
size_t mark() {
    std::lock_guard guard(lock);
    return events.size();
}
bool observed(size_t start, int kind, const char *value, const char *alternative = nullptr) {
    auto key = "callback." + std::to_string(kind);
    std::unique_lock guard(lock);
    return changed.wait_for(guard, seconds(5), [&] {
        for (size_t i = start; i < events.size(); ++i)
            if (events[i].name == key && (events[i].detail.find(value) != std::string::npos ||
                (alternative && events[i].detail.find(alternative) != std::string::npos)))
                return true;
        return false;
    });
}
std::string paragraph(LibreOfficeKitDocument *d) {
    char *raw = d->pClass->getA11yFocusedParagraph(d);
    std::string p = raw ? raw : "";
    free(raw);
    record("paragraph", p);
    return p;
}

#ifndef M1_SDK_GUARD
// Only the generated working copy receives Save. All keys and clipboard data
// belong to this Kit view. No system keyboard shortcuts or desktop clipboard.
void queuedSave(LibreOfficeKitDocument *d, const std::string &mode) {
    auto *api = d->pClass;
    auto setPacket = [&](const char *text) {
        const char *types[] = {mime}, *values[] = {text};
        const size_t sizes[] = {strlen(text)};
        if (!api->setClipboard(d, 1, types, sizes, values)) finish(44);
        record("kit.clipboard", text);
    };
    auto key = [&](int code) {
        api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, code);
        api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, code);
    };
    // offapi awt/Key.idl and include/vcl/keycodes.hxx on the pinned build.
    constexpr int ctrl = 0x2000, tab = 1282, v = 533, s = 530;
    setPacket(second);
    const auto start = mark();
    if (mode == "queue-omit") {
        record("tab.deliberately.omitted");
    } else {
        record("tab.issue");
        key(tab);
        record("tab.posted");
    }
    record("paste.issue", "Ctrl+V");
    key(ctrl | v);
    record("paste.posted");
    if (mode == "queue-replace") setPacket("other packet");
    if (mode == "queue-observe") {
        if (!observed(start, LOK_CALLBACK_A11Y_FOCUS_CHANGED, second))
            record("observation.deadline", "before-save");
        paragraph(d);
    }
    const bool notify = mode == "queue-notify" || mode == "queue-observe";
    const auto save = mark();
    record("save.issue", notify ? "notify" : mode == "queue-silent" ? "silent" : "Ctrl+S");
    if (notify || mode == "queue-silent") api->postUnoCommand(d, ".uno:Save", nullptr, notify);
    else key(ctrl | s);
    record("save.posted");
    // These are observations only. Do not replay, issue a rescue Save or
    // treat a clean event as proof that the queued edit was included.
    if (notify && !observed(save, LOK_CALLBACK_UNO_COMMAND_RESULT, ".uno:Save"))
        record("observation.deadline", "result");
    if (!observed(save, LOK_CALLBACK_STATE_CHANGED, ".uno:ModifiedStatus=false"))
        record("observation.deadline", "clean");
    if (!observed(start, LOK_CALLBACK_A11Y_FOCUS_CHANGED, second, "other packet"))
        record("observation.deadline", "text");
    paragraph(d);
}

// A separate savepoint control in A1. No Tab, SDK, intermediate Copy or helper.
void editAcrossSave(LibreOfficeKitDocument *d, const char *path, bool pasteLast) {
    auto *api = d->pClass;
    auto edit = [&](bool initial) {
        const auto before = mark();
        const char *text = initial ? "b" : "c";
        record("edit.issue", text);
        if (!initial && pasteLast) {
            if (!api->paste(d, mime, text, 1)) finish(42);
        } else {
            const int code = initial ? 513 : 514;
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, text[0], code);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, text[0], code);
        }
        record("edit.return");
        if (!observed(before, LOK_CALLBACK_A11Y_FOCUS_CHANGED, initial ? "\"b\"" : "\"bc\"")
            || !observed(before, LOK_CALLBACK_STATE_CHANGED, ".uno:ModifiedStatus=true"))
            finish(43);
        paragraph(d);
    };
    edit(true);
    const auto before = mark();
    record("save.issue");
    if (!api->saveAs(d, path, "odt", "TakeOwnership")) finish(9);
    record("save.return", "true");
    if (!observed(before, LOK_CALLBACK_STATE_CHANGED, ".uno:ModifiedStatus=false")) finish(44);
    edit(false);
    for (const char *id : {".uno:Undo", ".uno:Redo"}) {
        const auto start = mark();
        record("command.issue", id);
        api->postUnoCommand(d, id, nullptr, true);
        if (!observed(start, LOK_CALLBACK_UNO_COMMAND_RESULT, id)) finish(45);
        paragraph(d);
        char *raw = api->getCommandValues(d, ".uno:Undo");
        record("undo.list", raw ? raw : "");
        free(raw);
    }
}
#endif
}

int main(int argc, char **argv) {
    // The driver supplies fixed file URLs in a fresh directory and a new profile.
    if (argc != 6 || !getenv("TMPDIR") || !getenv("SAL_USE_VCLPLUGIN")
        || strcmp(getenv("SAL_USE_VCLPLUGIN"), "svp") != 0) return 2;
    const std::string mode = argv[5];
    const bool savepoint = mode == "savepoint-key" || mode == "savepoint-paste";
#ifndef M1_SDK_GUARD
    const bool inPlace = mode == "queue-keys" || mode == "queue-notify" || mode == "queue-silent" ||
                        mode == "queue-replace" || mode == "queue-omit" || mode == "queue-observe";
#else
    const bool inPlace = mode == "nested-early" || mode == "nested-ordered" || mode == "nested-omit" ||
                        mode == "nested-extra" || mode == "nested-move" ||
                        mode == "nested-cancel" || mode == "nested-late";
#endif
    const bool saveInput = mode == "save-key" || mode == "save-text" || savepoint || inPlace;
    const bool keyControl = mode == "keys" || mode == "history-keys" || mode == "exit-keys";
#ifdef M1_SDK_GUARD
    const bool prefilled = mode == "prefilled" || mode == "shift" || mode == "select" || mode == "changed";
    const bool witness = mode == "watch" || mode == "move";
    const bool cells = mode == "kit-cells" || mode == "uno-cells";
    const bool replace = mode == "cancel-replace" || mode == "written-replace";
    const bool reuse = mode == "cancel-payload" || mode == "written-payload";
    const bool lifetime = replace || reuse || mode == "cancel-close";
    const bool pair = mode == "pair-move" || mode == "pair-owner" || mode == "pair-turn" ||
                      mode == "pair-paragraphs" ||
                      mode == "pair-stale" || mode == "pair-expired" ||
                      mode == "pair-duplicate" || mode == "pair-replay" ||
                      mode == "pair-cancel-first" || mode == "pair-cancel-next";
    if (!prefilled && !inPlace && !pair && !lifetime && !witness && !cells && mode != "guard" && mode != "omitted" && mode != "extra" &&
        mode != "interposed" && mode != "occupied" && mode != "reload") return 2;
    stock_probe::QueueFence queue;
#else
    const bool tail = mode == "tail-key" || mode == "tail-text";
    const bool history = mode == "history-repeat" || mode == "history-control";
    const bool returning = mode == "return-direct" || mode == "return-observed";
    if (!returning && mode != "immediate" && mode != "double-immediate" && mode != "reload"
        && !keyControl && !saveInput && !tail && !history) return 2;
#endif
    events.reserve(256);
    record("start", mode);
    auto *office = lok_init_2(argv[1], argv[2]);
    if (!office || !office->pClass || office->pClass->nSize != sizeof(LibreOfficeKitClass)) finish(3);
    char *info = office->pClass->getVersionInfo(office);
    record("version", info ? info : "");
    if (!info || !strstr(info, build)) finish(4);
    office->pClass->freeError(info);
    // The driver pre-populates the new output only for an in-place Save.
    auto *d = office->pClass->documentLoad(office, inPlace ? argv[4] : argv[3]);
    if (!d || !d->pClass || d->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) finish(5);
    auto *api = d->pClass;
    api->registerCallback(d, callback, nullptr);
    api->setAccessibilityState(d, api->getView(d), true);
    api->initializeForRendering(d, "{}");
    bool accepted = true;
    bool uncertain = false;
    if (!keyControl && mode != "reload") {
        const auto beforeJump = mark();
        api->postUnoCommand(d, ".uno:JumpToNextTable", nullptr, true);
        if (!observed(beforeJump, LOK_CALLBACK_UNO_COMMAND_RESULT, ".uno:JumpToNextTable")
            || !observed(beforeJump, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "rowCount"))
            finish(6);
        if (!savepoint) {
            auto beforeA = mark();
            if (!api->paste(d, mime, first, strlen(first))) finish(7);
            record("paste.A.return", "true");
            if (!observed(beforeA, LOK_CALLBACK_A11Y_FOCUS_CHANGED, first)
                || (inPlace && !observed(beforeA, LOK_CALLBACK_STATE_CHANGED, ".uno:ModifiedStatus=true"))
                || paragraph(d).find(first) == std::string::npos) finish(8);
        }
    }
    if (keyControl) {
        // Independent observation test. No second paste and no SDK listeners.
        auto command = [&](const char *id, const char *args = nullptr) {
            auto boundary = mark();
            api->postUnoCommand(d, id, args, true);
            if (!observed(boundary, LOK_CALLBACK_UNO_COMMAND_RESULT, id)) finish(31);
        };
        command(".uno:GoToEndOfDoc");
        auto beforeInsert = mark();
        command(".uno:InsertTable", R"({"Columns":{"type":"unsigned short","value":2},)"
                                   R"("Rows":{"type":"unsigned short","value":2},)"
                                   R"("Flags":{"type":"long","value":9}})");
        if (!observed(beforeInsert, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "rowCount")) finish(32);
        if (mode == "exit-keys") {
            const auto beforeExit = mark();
            command(".uno:GoToStartOfDoc");
            if (!observed(beforeExit, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "outCount")) finish(35);
        }
        if (mode != "keys") {
            command(".uno:Undo");
            command(".uno:Redo");
        }
        auto beforeA = mark();
        if (!api->paste(d, mime, first, strlen(first))) finish(33);
        if (!observed(beforeA, LOK_CALLBACK_A11Y_FOCUS_CHANGED, first)
            || paragraph(d).find(first) == std::string::npos) finish(34);
        auto beforeTab = mark();
        record("tab.issue");
        api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
        api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
        record("tab.posted");
        api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 'b', 0);
        api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 'b', 0);
        record("key.b.posted");
        if (!observed(beforeTab, LOK_CALLBACK_A11Y_FOCUS_CHANGED, "\"b\""))
            record("text.deadline");
        if (!observed(beforeTab, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "col"))
            record("cell.deadline");
        paragraph(d);
#ifdef M1_SDK_GUARD
    } else if (inPlace) {
        if (!queue.start()) finish(19);
        const auto before = mark();
        const auto result = stock_probe::NestedSave::run(queue, d, argv[4], mode, mime, first,
            second, record, [](const char *event) { record(event); });
        accepted = result == stock_probe::GuardedPaste::Result::Confirmed;
        uncertain = result == stock_probe::GuardedPaste::Result::Uncertain;
        if (mode == "nested-early" || mode == "nested-cancel" || accepted) {
            if (!observed(before, LOK_CALLBACK_UNO_COMMAND_RESULT, ".uno:Save") ||
                !observed(before, LOK_CALLBACK_STATE_CHANGED, ".uno:ModifiedStatus=false"))
                record("observation.deadline");
        }
        paragraph(d);
    } else if (pair) {
        const int view = api->getView(d);
        if (view < 0 || api->getViewsCount(d) != 1 || !queue.start()) finish(19);
        const auto start = stock_probe::Position::read(queue.ctx(), argv[3]);
        if (!start.table.is() || !start.collapsed ||
            start.cell != start.table->getCellByName(rtl::OUString::createFromAscii("A1"))) finish(20);
        record("cursor.object", "A1");
        using Job = stock_probe::GuardedPaste;
        css::uno::Reference<css::util::XModifyBroadcaster> changes;
        css::uno::Reference<css::util::XModifyListener> witnessMove;
        if (mode == "pair-move") {
            const auto cell = start.table->getCellByName(rtl::OUString::createFromAscii("A2"));
            changes.set(start.model, css::uno::UNO_QUERY_THROW);
            witnessMove = new stock_probe::ModifyWitness(start, cell, true, [](const char *e) { record(e); });
            changes->addModifyListener(witnessMove);
        }
        auto result = stock_probe::PairProbe::run(queue, d, view, start, argv[3], mime,
            second, mode == "pair-paragraphs" ? "A2 first\nA2 second" : third, mode, record,
            [](const char *e) { record(std::string("B1.") + e); },
            [](const char *e) { record(std::string("A2.") + e); });
        if (witnessMove.is()) changes->removeModifyListener(witnessMove);
        accepted = result == Job::Result::Confirmed;
        uncertain = result == Job::Result::Uncertain;
        auto end = stock_probe::Position::read(queue.ctx(), argv[3]);
        record("cursor.object", end.sameTable(start) && end.collapsed &&
               end.cell == start.table->getCellByName(rtl::OUString::createFromAscii("A2"))
               ? "A2" : "other");
        paragraph(d);
#else
    } else if (inPlace) {
        queuedSave(d, mode);
    } else if (savepoint) {
        editAcrossSave(d, argv[4], mode == "savepoint-paste");
    } else if (history) {
        const auto start = mark();
        auto key = [&](int ch, int code) {
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, ch, code);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, ch, code);
        };
        record("tab.issue");
        key(0, 1282);
        record("tab.posted");
        if (!observed(start, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "col")) finish(40);
        paragraph(d);
        auto read = [&](const char *id) {
            char *raw = api->getCommandValues(d, id);
            if (!raw) finish(41);
            std::string data(raw);
            free(raw);
            record(id, data);
            return data;
        };
        auto sample = [&](int n, char ch, const std::string &expected) {
            const auto before = mark();
            record("typing", std::to_string(n));
            for (int i = 0; i < n; ++i) key(ch, ch == 'b' ? 513 : 514);
            if (!observed(before, LOK_CALLBACK_A11Y_FOCUS_CHANGED, expected.c_str()))
                record("observation.deadline");
            paragraph(d);
            return std::vector<std::string>{read(".uno:UndoCount"), read(".uno:Undo"),
                                            read(".uno:RedoCount"), read(".uno:Redo")};
        };
        const std::string prefix(64, 'b');
        const char last = mode == "history-repeat" ? 'b' : 'c';
        const auto one = sample(64, 'b', prefix);
        const auto two = sample(1, last, prefix + last);
        // Compare before TSV formatting. Always preserve and reopen the file.
        record("history.comparison", one == two ? "identical" : "different");
    } else if (saveInput || tail) {
        const auto before = mark();
        record("tab.issue");
        api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
        api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
        record("tab.posted");
        // Separate navigation setup from the ordering of the next two edits.
        // The driver checks the actual row, column and paragraph in this trace.
        if (tail) {
            if (!observed(before, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "col")) finish(40);
            paragraph(d);
            record("input.issue");
        }
        const bool key = mode == "save-key" || mode == "tail-key";
        if (key) {
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 'b', 513);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 'b', 513);
        } else {
            api->postWindowExtTextInputEvent(d, 0, LOK_EXT_TEXTINPUT, second);
            api->postWindowExtTextInputEvent(d, 0, LOK_EXT_TEXTINPUT_END, "");
        }
        record("input.posted");
        if (tail) {
            constexpr char suffix[] = "-paste";
            record("paste.tail.issue");
            accepted = api->paste(d, mime, suffix, sizeof(suffix) - 1);
            record("paste.tail.return", accepted ? "true" : "false");
            // Either order ends observation. Only the requested order passes the ODT oracle.
            const std::string prefix = key ? "b" : second;
            if (!observed(before, LOK_CALLBACK_A11Y_FOCUS_CHANGED,
                          (prefix + suffix).c_str(), (suffix + prefix).c_str()))
                record("observation.deadline");
        } else {
            // Preserve this file even when a later copy has the expected text.
            record("save.issue");
            accepted = api->saveAs(d, argv[4], "odt", "TakeOwnership");
            record("save.return", accepted ? "true" : "false");
            if (!observed(before, LOK_CALLBACK_A11Y_FOCUS_CHANGED, key ? "\"b\"" : second))
                record("observation.deadline");
        }
        paragraph(d);
#endif
    } else if (mode != "reload") {
#ifdef M1_SDK_GUARD
        const int view = api->getView(d);
        if (view < 0 || api->getViewsCount(d) != 1 || !queue.start()) finish(19);
        auto position = [&] { return stock_probe::Position::read(queue.ctx(), argv[3]); };
        const auto from = position();
        if (!from.cell.is() || !from.table.is() || !from.collapsed) finish(20);
        // Exact oracle for the generated 2x2 fixture only. Never infer a general Tab destination.
        auto a = from.table->getCellByName(rtl::OUString::createFromAscii("A1"));
        auto b = from.table->getCellByName(rtl::OUString::createFromAscii("B1"));
        auto a2 = from.table->getCellByName(rtl::OUString::createFromAscii("A2"));
        if (a != from.cell || !b.is() || !a2.is() || a == b || b == a2 || a == a2) finish(20);
        const auto expected = from.adjacent(false);
        if (expected != b || from.adjacent(true).is() || position().cell != a) finish(23);
        record("cursor.object", "A1");
        std::string original;
        if (prefilled) {
            css::uno::Reference<css::text::XText> cell(expected, css::uno::UNO_QUERY_THROW);
            const auto text = rtl::OUStringToOString(cell->getString(), RTL_TEXTENCODING_UTF8);
            original.assign(text.getStr(), text.getLength());
            if (original != "Keep B1 原文") finish(46);
            record("target.before", original);
        }
#endif
        auto beforeTab = mark();
#ifdef M1_SDK_GUARD
        const auto moveCell = [&](bool forward, const char *destination) {
            const auto prior = position();
            if (!prior.sameTable(from) || !prior.collapsed) finish(36);
            const auto target = from.table->getCellByName(rtl::OUString::createFromAscii(destination));
            if (!target.is()) finish(37);
            const auto boundary = mark();
            record("cell.request", forward ? "next" : "previous");
            if (mode == "kit-cells") {
                const char *id = forward ? ".uno:JumpToNextCell" : ".uno:JumpToPrevCell";
                api->postUnoCommand(d, id, forward ?
                    R"({"AppendLineInReadonlyFlag":{"type":"boolean","value":false}})" : nullptr, true);
                if (!observed(boundary, LOK_CALLBACK_UNO_COMMAND_RESULT, id)) finish(38);
            } else {
                const auto receipt = stock_probe::CellDispatch::run(queue.ctx(), prior, forward);
                record("dispatch.state", receipt.state);
                record("dispatch.value", receipt.value);
            }
            const auto current = position();
            if (!current.sameTable(from) || !current.collapsed || current.cell != target) finish(39);
            record("cell.actual", destination);
        };
        if (cells) {
            record("cells.begin");
            moveCell(false, "A1");
            moveCell(true, "B1");
        } else
#endif
        if (mode == "omitted") {
            record("tab.deliberately.omitted");
        } else {
            record("tab.issue");
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
            record("tab.posted");
        }
#ifdef M1_SDK_GUARD
        if (mode == "extra") {
            record("fault.extra-tab");
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
        }
        if (!cells) {
            if (!queue.synchronize()) finish(21);
            record("dispatch.ack");
        }
        const auto to = position();
        record("cursor.object", to.cell == a ? "A1" : to.cell == b ? "B1" :
                                to.cell == a2 ? "A2" : "unknown");
        if (to.cell == b && to.adjacent(true) != a) finish(24);
        if (mode == "interposed") {
            if (to.cell != expected) finish(25);
            record("fault.tab-after-observation");
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
            if (!queue.synchronize() || position().cell != a2) finish(26);
            record("fault.confirmed", "A2");
        }
        if (mode == "occupied") {
            if (to.cell != expected) finish(27);
            record("fault.edit-same-cell");
            if (!api->paste(d, mime, "occupied", 8) || !queue.synchronize()) finish(28);
            auto changed = position();
            css::uno::Reference<css::text::XText> text(changed.cell, css::uno::UNO_QUERY_THROW);
            if (!changed.sameTable(to) || changed.cell != expected || !changed.collapsed ||
                text->getString() != rtl::OUString::createFromAscii("occupied")) finish(29);
            record("fault.confirmed", "B1:occupied");
        }
        if (prefilled && mode != "prefilled") {
            if (to.cell != expected || !to.collapsed) finish(47);
            css::uno::Reference<css::text::XTextViewCursorSupplier> supply(to.controller, css::uno::UNO_QUERY_THROW);
            auto cursor = supply->getViewCursor();
            css::uno::Reference<css::text::XText> text(expected, css::uno::UNO_QUERY_THROW);
            if (mode == "changed") {
                text->setString(rtl::OUString::createFromAscii("Changed B1"));
                cursor->gotoRange(text->getStart(), false);
                if (text->getString() != rtl::OUString::createFromAscii("Changed B1")) finish(48);
            } else if (!cursor->goRight(1, mode == "select")) finish(49);
            const auto after = position();
            auto prefix = text->createTextCursorByRange(cursor->getStart());
            prefix->gotoStart(true);
            if (!after.sameTable(from) || after.cell != expected || after.collapsed != (mode != "select") ||
                (mode == "shift" ? prefix->getString() != rtl::OUString::createFromAscii("K")
                                 : !prefix->isCollapsed())) finish(50);
            record("fault.confirmed", mode);
        }
        // Bind the independently derived target, never the last observed cell.
        auto target = from;
        target.cell = expected;
        auto sink = [](const char *key) { record(key); };
        css::uno::Reference<css::util::XModifyBroadcaster> broadcast;
        css::uno::Reference<css::util::XModifyListener> listener;
        if (witness) {
            if (to.cell != expected) finish(30);
            broadcast.set(to.model, css::uno::UNO_QUERY_THROW);
            listener = new stock_probe::ModifyWitness(to, a2, mode == "move", sink);
            broadcast->addModifyListener(listener);
            record("listener.added");
        }
        using Job = stock_probe::GuardedPaste;
        const auto outcome = lifetime
            ? stock_probe::CloseProbe::run(queue, d, view, target, argv[3], mime, second, sink,
                                           mode != "written-replace" && mode != "written-payload", reuse)
            : Job::submit(queue, d, view, target, argv[3], mime, second, sink,
                          Job::Shape::SingleLine, original);
        if (witness) {
            broadcast->removeModifyListener(listener);
            record("listener.removed");
            const auto last = position();
            record("after.cell", last.cell == b ? "B1" : last.cell == a2 ? "A2" : "unknown");
        }
        accepted = outcome == Job::Result::Confirmed;
        uncertain = outcome == Job::Result::Uncertain;
        if (outcome == Job::Result::Rejected)
            record(lifetime ? "rejected.cancelled" : "rejected.wrong.target");
        else if (uncertain) record("paste.B.uncertain");
        else record("paste.B.return", "true");
#else
        if (returning) {
            // Establish the same occupied B1 in both arms. The driver checks
            // the cell coordinates, paragraph, caret and selection from JSON.
            if (!observed(beforeTab, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "Keep B1 原文")
                || paragraph(d).find("Keep B1 原文") == std::string::npos) finish(46);
        }
        record("paste.B.issue");
        accepted = api->paste(d, mime, second, strlen(second));
        record("paste.B.return", accepted ? "true" : "false");
        if (mode == "double-immediate" && accepted) {
            record("tab.next.issue");
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
            record("tab.next.posted");
            record("paste.A2.issue");
            accepted = api->paste(d, mime, third, strlen(third));
            record("paste.A2.return", accepted ? "true" : "false");
        }
#endif
        if (accepted) {
            // Observe AFTER the two calls. Always save even on mismatch/timeout.
            if (!observed(beforeTab, LOK_CALLBACK_A11Y_FOCUS_CHANGED,
                          mode == "double-immediate" ? third : second))
                record("observation.deadline");
        }
        paragraph(d);
#ifndef M1_SDK_GUARD
        if (returning && accepted) {
            const auto start = mark();
            record("back.issue");
            constexpr int shiftTab = 1282 | 0x1000;
            api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, shiftTab);
            api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, shiftTab);
            record("back.posted");
            if (mode == "return-observed") {
                if (!observed(start, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, first))
                    record("observation.deadline");
                paragraph(d);
            }
            record("paste.return.issue");
            accepted = api->paste(d, mime, "R:", 2);
            record("paste.return.result", accepted ? "true" : "false");
            if (accepted && !observed(start, LOK_CALLBACK_A11Y_FOCUS_CHANGED, "R:"))
                record("observation.deadline");
            paragraph(d);
        }
#endif
#ifdef M1_SDK_GUARD
        if (cells && accepted) {
            moveCell(false, "A1");
            moveCell(true, "B1");
            moveCell(true, "A2");
            moveCell(true, "B2");
            moveCell(true, "B2");
        }
#endif
    }
    const std::string target = std::string(argv[4]) + (saveInput ? ".copy.odt" : "");
    record(saveInput ? "copy.issue" : "save.issue");
    bool saved = api->saveAs(d, target.c_str(), "odt", saveInput ? nullptr : "TakeOwnership");
    record(saveInput ? "copy.return" : "save.return", saved ? "true" : "false");
    api->registerCallback(d, nullptr, nullptr);
    api->destroy(d);
#ifdef M1_SDK_GUARD
    if (lifetime) record("document.destroyed");
    if (replace) {
        const auto source = std::string(argv[3]) + ".replacement.odt";
        auto *next = office->pClass->documentLoad(office, source.c_str());
        if (!next || !next->pClass || next->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) finish(86);
        record("replacement.open");
        next->pClass->initializeForRendering(next, "{}");
        if (!queue.synchronize()) finish(87);
        const auto output = std::string(argv[4]) + ".replacement.odt";
        if (!next->pClass->saveAs(next, output.c_str(), "odt", "TakeOwnership")) finish(88);
        record("replacement.saved");
        next->pClass->destroy(next);
    }
#endif
    office->pClass->destroy(office);
#ifdef M1_SDK_GUARD
    // Both document destruction and lo_destroy still need the Desktop service.
    queue.stop();
#endif
    record("closed");
    finish(!saved ? 9 : uncertain ? 11 : !accepted ? 10 : 0);
}
