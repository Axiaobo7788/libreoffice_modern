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

using namespace std::chrono;
namespace {
constexpr char build[] = "861effc5289d539f15c4c18d1ba8579ffd78728b";
constexpr char mime[] = "text/plain;charset=utf-8";
constexpr char first[] = "A1 中文";
constexpr char second[] = "B1 value";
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
bool observed(size_t start, int kind, const char *value) {
    auto key = "callback." + std::to_string(kind);
    std::unique_lock guard(lock);
    return changed.wait_for(guard, seconds(5), [&] {
        for (size_t i = start; i < events.size(); ++i)
            if (events[i].name == key && events[i].detail.find(value) != std::string::npos)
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
}

int main(int argc, char **argv) {
    // The driver supplies fixed file URLs in a fresh directory and a new profile.
    if (argc != 6 || !getenv("TMPDIR") || !getenv("SAL_USE_VCLPLUGIN")
        || strcmp(getenv("SAL_USE_VCLPLUGIN"), "svp") != 0) return 2;
    const std::string mode = argv[5];
    if (mode != "immediate" && mode != "reload") return 2;
    events.reserve(256);
    record("start", mode);
    auto *office = lok_init_2(argv[1], argv[2]);
    if (!office || office->pClass->nSize != sizeof(LibreOfficeKitClass)) finish(3);
    char *info = office->pClass->getVersionInfo(office);
    record("version", info ? info : "");
    if (!info || !strstr(info, build)) finish(4);
    office->pClass->freeError(info);
    auto *d = office->pClass->documentLoad(office, argv[3]);
    if (!d || d->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) finish(5);
    auto *api = d->pClass;
    api->registerCallback(d, callback, nullptr);
    api->setAccessibilityState(d, api->getView(d), true);
    api->initializeForRendering(d, "{}");
    bool accepted = true;
    if (mode != "reload") {
        const auto beforeJump = mark();
        api->postUnoCommand(d, ".uno:JumpToNextTable", nullptr, true);
        if (!observed(beforeJump, LOK_CALLBACK_UNO_COMMAND_RESULT, ".uno:JumpToNextTable")
            || !observed(beforeJump, LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED, "rowCount"))
            finish(6);
        auto beforeA = mark();
        if (!api->paste(d, mime, first, strlen(first))) finish(7);
        record("paste.A.return", "true");
        if (!observed(beforeA, LOK_CALLBACK_A11Y_FOCUS_CHANGED, first)
            || paragraph(d).find(first) == std::string::npos) finish(8);
        auto beforeTab = mark();
        record("tab.issue");
        api->postKeyEvent(d, LOK_KEYEVENT_KEYINPUT, 0, 1282);
        api->postKeyEvent(d, LOK_KEYEVENT_KEYUP, 0, 1282);
        record("tab.posted");
        record("paste.B.issue");
        accepted = api->paste(d, mime, second, strlen(second));
        record("paste.B.return", accepted ? "true" : "false");
        // Observation only, AFTER the two calls. Always save even on mismatch/timeout.
        if (!observed(beforeTab, LOK_CALLBACK_A11Y_FOCUS_CHANGED, second))
            record("observation.deadline");
        paragraph(d);
    }
    record("save.issue");
    bool saved = api->saveAs(d, argv[4], "odt", "TakeOwnership");
    record("save.return", saved ? "true" : "false");
    api->registerCallback(d, nullptr, nullptr);
    api->destroy(d);
    office->pClass->destroy(office);
    record("closed");
    finish(!saved ? 9 : !accepted ? 10 : 0);
}
