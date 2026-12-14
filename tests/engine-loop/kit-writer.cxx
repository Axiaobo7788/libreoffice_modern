// Public Kit only. One owned process per generated ODT, including each reopen.
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>

namespace {
using namespace std::chrono;
constexpr char mime[] = "text/plain;charset=utf-8";
constexpr char first[] = "A1 中文";
constexpr char multiple[] = "A1 中文\nline-two";
constexpr char second[] = "B1 value";

struct Loop {
    LibreOfficeKit *kit = nullptr;
    LibreOfficeKitDocument *doc = nullptr;
    enum { Load, Jump, Text, Undo, Redo, Close, Done } phase = Load;
    enum { Ordinary, Forward, Reverse, AtFirst, AtLast, Multiple } travel = Ordinary;
    bool listed = false, reopen = false, active = false, worker = false;
    int owner = 0;
    std::mutex mutex;
    std::condition_variable changed;
    unsigned sequence = 0;
    bool jumped = false, cell = false, typed = false, undone = false, redone = false;
} loop;

void log(const char *event, std::string data = {}) {
    for (char &c : data)
        if (c == '\n' || c == '\t' || c == '\r') c = ' ';
    std::lock_guard guard(loop.mutex);
    const auto ns = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch());
    std::printf("%u\t%lld\t%d\t%s\t%s\n", ++loop.sequence, static_cast<long long>(ns.count()),
                gettid(), event, data.c_str());
}

void callback(int kind, const char *payload, void *context) {
    if (context != &loop) std::_Exit(10);
    const std::string data = payload ? payload : "";
    if (kind == LOK_CALLBACK_UNO_COMMAND_RESULT && data.find(".uno:JumpToNextTable") != data.npos) {
        log("jumpResult", data);
        std::lock_guard guard(loop.mutex);
        loop.jumped = true;
    } else if (kind == LOK_CALLBACK_UNO_COMMAND_RESULT && loop.travel != Loop::Ordinary) {
        log("history", data);
        std::lock_guard guard(loop.mutex);
        if (data.find(".uno:Undo") != data.npos) loop.undone = true;
        if (data.find(".uno:Redo") != data.npos) loop.redone = true;
    } else if (kind == LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED) {
        log("cell", data);
        std::lock_guard guard(loop.mutex);
        loop.cell = true;
        // A new paragraph in the same cell can report cell rather than focus.
        if (loop.travel == Loop::Multiple && data.find("line-two") != data.npos) loop.typed = true;
    } else if (kind == LOK_CALLBACK_A11Y_FOCUS_CHANGED) {
        log("focus", data);
        std::lock_guard guard(loop.mutex);
        if (data.find(loop.travel == Loop::Multiple ? "line-two" : first) != data.npos) loop.typed = true;
    }
}

bool ready() {
    std::lock_guard guard(loop.mutex);
    if (loop.phase == Loop::Jump) return loop.jumped && loop.cell;
    if (loop.phase == Loop::Undo) return loop.undone;
    if (loop.phase == Loop::Redo) return loop.redone;
    return loop.phase != Loop::Text || loop.typed;
}

int advance() {
    auto *doc = loop.doc;
    if (loop.phase == Loop::Load) {
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || loop.doc->pClass->nSize != sizeof(LibreOfficeKitDocumentClass))
            std::_Exit(11);
        auto *api = loop.doc->pClass;
        api->registerCallback(loop.doc, callback, &loop);
        api->setAccessibilityState(loop.doc, api->getView(loop.doc), true);
        api->initializeForRendering(loop.doc, "{}");
        if (!loop.reopen) {
            loop.phase = Loop::Jump;
            log("jump");
            api->postUnoCommand(loop.doc, ".uno:JumpToNextTable", nullptr, true);
            return 1;
        }
        doc = loop.doc;
    }
    if (loop.phase == Loop::Close) {
        if (loop.worker) {
            doc->pClass->registerCallback(doc, nullptr, nullptr);
            log("detached");
        }
        doc->pClass->destroy(doc);
        loop.doc = nullptr;
        loop.phase = Loop::Done;
        log("closed");
        return -1;
    }
    auto *api = doc->pClass;
    auto tab = [&](bool reverse) {
        int key = 1282 | (reverse ? 0x1000 : 0);
        api->postKeyEvent(doc, LOK_KEYEVENT_KEYINPUT, 0, key);
        api->postKeyEvent(doc, LOK_KEYEVENT_KEYUP, 0, key);
    };
    if (loop.phase == Loop::Jump && !loop.listed) {
        int offset = loop.travel == Loop::AtLast ? 3 : loop.travel == Loop::Reverse ? 1 : 0;
        for (int i = 0; i < offset; ++i) tab(false);
        loop.phase = Loop::Text;
        const char *text = loop.travel == Loop::Multiple ? multiple : first;
        if (!api->paste(doc, mime, text, std::strlen(text))) std::_Exit(12);
        return 1;
    }
    if (loop.phase == Loop::Text && loop.travel != Loop::Ordinary) {
        loop.phase = Loop::Undo;
        api->postUnoCommand(doc, ".uno:Undo", R"({"Undo":{"type":"unsigned short","value":1}})", true);
        return 1;
    }
    if (loop.phase == Loop::Undo) {
        loop.phase = Loop::Redo;
        api->postUnoCommand(doc, ".uno:Redo", R"({"Redo":{"type":"unsigned short","value":1}})", true);
        return 1;
    }
    if (!loop.reopen) {
        char *text = api->getA11yFocusedParagraph(doc);
        log("before", text ? text : "");
        std::free(text);
        if (loop.travel == Loop::Multiple) {
            char *format = nullptr;
            char *selected = api->getTextSelection(doc, mime, &format);
            log("range", selected ? selected : "");
            std::free(selected);
            std::free(format);
        }
        // No pump, observer query or wait between physical Tab, paste and save.
        log("tab");
        tab(loop.travel == Loop::Reverse || loop.travel == Loop::AtFirst);
        if (loop.travel == Loop::AtFirst || loop.travel == Loop::AtLast) {
            char *format = nullptr;
            char *selected = api->getTextSelection(doc, mime, &format);
            log("retained", selected ? selected : "");
            std::free(selected);
            std::free(format);
        } else {
            log("paste");
            if (!api->paste(doc, mime, second, std::strlen(second))) std::_Exit(13);
        }
    }
    log("save");
    if (!api->saveAs(doc, std::getenv("OUTPUT"), "odt", "TakeOwnership")) std::_Exit(14);
    log("saved");
    loop.phase = Loop::Close;
    return 1;
}

int pollOnce(void *ctx, int timeoutUs) {
    if (ctx != &loop || gettid() != loop.owner) std::_Exit(15);
    if (loop.active) return 0; // Never issue another operation from a nested pump.
    if (loop.phase == Loop::Done) return -1;
    if (!ready()) {
        if (timeoutUs) {
            std::unique_lock guard(loop.mutex);
            loop.changed.wait_for(guard, microseconds(timeoutUs > 0 ? timeoutUs : 20000));
        }
        return 0;
    }
    loop.active = true;
    log("poll");
    const int rc = advance();
    loop.active = false;
    return rc;
}
void wake(void *ctx) {
    if (ctx != &loop) std::_Exit(16);
    loop.changed.notify_all();
}

void run(const std::string &mode) {
    loop.owner = gettid();
    if (loop.worker == (getpid() == loop.owner)) std::_Exit(17);
    log("start", mode);
    auto *kit = loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
    if (!kit || kit->pClass->nSize != sizeof(LibreOfficeKitClass) || !kit->pClass->runLoop)
        std::_Exit(3);
    char *info = kit->pClass->getVersionInfo(kit);
    if (!info) std::_Exit(4);
    log("version", info);
    kit->pClass->freeError(info);
    kit->pClass->runLoop(kit, pollOnce, wake, &loop);
    log("returned");
    if (loop.phase != Loop::Done || loop.doc) std::_Exit(5);
    if (loop.worker) {
        // Mirror LibreOfficeWorker::shutdown after its final poll, on the
        // initializing thread. The callback context lives through join.
        kit->pClass->destroy(kit);
        loop.kit = nullptr;
        log("destroyed");
    }
}
}

int main(int argc, char **argv) {
    for (const char *name : {"PROGRAM", "PROFILE", "INPUT", "OUTPUT", "MODE", "TMPDIR",
                             "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS"})
        if (!std::getenv(name)) return 2;
    loop.worker = argc == 2 && !std::strcmp(argv[1], "--worker");
    if ((argc != 1 && !loop.worker) || std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll")) return 2;
    const std::string mode = std::getenv("MODE");
    if (mode == "forward") loop.travel = Loop::Forward;
    else if (mode == "reverse") loop.travel = Loop::Reverse;
    else if (mode == "first") loop.travel = Loop::AtFirst;
    else if (mode == "last") loop.travel = Loop::AtLast;
    else if (mode == "multiple") loop.travel = Loop::Multiple;
    else if (mode != "plain" && mode != "list" && mode != "reopen") return 2;
    loop.listed = mode == "list";
    loop.reopen = mode == "reopen";
    std::setbuf(stdout, nullptr);
    if (!loop.worker) {
        run(mode);
        std::_Exit(0);
    }
    std::thread(run, mode).join();
    log("joined");
    return 0;
}
