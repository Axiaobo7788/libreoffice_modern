// Isolated SVP owner loop. Only synthetic local tables supplied by the driver.
#include <QString>
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {
using Doc = LibreOfficeKitDocument;
enum Phase { Load, Jump, Undo, Redo, Observe, Close, Done };
struct Loop {
    LibreOfficeKit *kit = nullptr;
    Doc *doc = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false, waiting = false;
    QByteArray mode;
} loop;

void log(const QJsonObject &event) {
    std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
}
const char *command(Phase phase) {
    switch (phase) {
    case Jump: return ".uno:JumpToNextTable";
    case Undo: return ".uno:Undo";
    case Redo: return ".uno:Redo";
    case Observe: return ".uno:SelectAll";
    default: std::_Exit(12);
    }
}
void callback(int type, const char *raw, void *ctx) {
    if (type == LOK_CALLBACK_STATE_CHANGED && raw && !std::strncmp(raw, ".uno:ModifiedStatus=", 20))
        log({{"modified", raw}});
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT) return;
    if (gettid() != loop.owner || ctx != loop.doc || !raw) std::_Exit(3);
    const auto reply = QJsonDocument::fromJson(raw).object();
    log({{"reply", reply}});
    if (!loop.waiting || reply["commandName"] != QJsonValue(command(loop.phase))) std::_Exit(4);
    loop.waiting = false;
}
void dispatch(Phase phase) {
    loop.phase = phase;
    loop.waiting = true;
    loop.doc->pClass->postUnoCommand(loop.doc, command(phase), nullptr, true);
}
void sample(const char *label) {
    auto *doc = loop.doc;
    auto count = [doc](const char *query) {
        char *raw = doc->pClass->getCommandValues(doc, query);
        bool ok = false;
        int value = QByteArray(raw).trimmed().toInt(&ok);
        std::free(raw);
        if (!ok || value < 0) std::_Exit(5);
        return value;
    };
    char *text = doc->pClass->getA11yFocusedParagraph(doc);
    if (!text) std::_Exit(6);
    log({{"stage", label}, {"paragraph", QJsonDocument::fromJson(text).object()},
         {"undo", count(".uno:UndoCount")}, {"redo", count(".uno:RedoCount")}});
    std::free(text);
}
void store(const char *target, bool own = false) {
    if (!loop.doc->pClass->saveAs(loop.doc, target, "odt", own ? "TakeOwnership" : nullptr))
        std::_Exit(7);
}
void key(char value) {
    auto *doc = loop.doc;
    const int code = 512 + value - 'a';
    doc->pClass->postKeyEvent(doc, LOK_KEYEVENT_KEYINPUT, value, code);
    doc->pClass->postKeyEvent(doc, LOK_KEYEVENT_KEYUP, value, code);
}
void step() {
    auto *&doc = loop.doc;
    switch (loop.phase) {
    case Load:
        doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!doc || doc->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) std::_Exit(8);
        doc->pClass->registerCallback(doc, callback, doc);
        doc->pClass->setAccessibilityState(doc, doc->pClass->getView(doc), true);
        doc->pClass->initializeForRendering(doc, "{}");
        if (loop.mode == "reopen") {
            store(std::getenv("OUTPUT"));
            loop.phase = Close;
        } else {
            dispatch(Jump);
        }
        return;
    case Jump:
        key('b');
        sample("before-save");
        store(QByteArray(std::getenv("OUTPUT")) + ".saved.odt", loop.mode != "copy");
        sample("saved");
        if (loop.mode == "paste") {
            if (!doc->pClass->paste(doc, "text/plain;charset=utf-8", "c", 1)) std::_Exit(9);
        } else {
            key('c');
            if (loop.mode == "group") key('d');
        }
        sample("edited");
        dispatch(Undo);
        return;
    case Undo:
        sample("undo");
        store(std::getenv("UNDONE"));
        dispatch(Redo);
        return;
    case Redo:
        sample("redo");
        // The next request records the model's pre-dispatch wasModified.
        dispatch(Observe);
        return;
    case Observe:
        store(std::getenv("OUTPUT"));
        loop.phase = Close;
        return;
    case Close:
        doc->pClass->registerCallback(doc, nullptr, nullptr);
        doc->pClass->destroy(doc);
        doc = nullptr;
        loop.phase = Done;
        return;
    case Done: std::_Exit(10);
    }
}
int pollOnce(void *context, int) {
    if (context != &loop || gettid() != loop.owner) std::_Exit(11);
    if (loop.active || loop.waiting) return 0;
    if (loop.phase == Done) return -1;
    loop.active = true;
    step();
    loop.active = false;
    return loop.phase == Done ? -1 : 1;
}
}

int main() {
    for (auto key : {"PROGRAM", "PROFILE", "INPUT", "OUTPUT", "UNDONE", "MODE", "TMPDIR",
                     "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS"})
        if (!std::getenv(key)) return 2;
    loop.mode = std::getenv("MODE");
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll")
        || (loop.mode != "key" && loop.mode != "group" && loop.mode != "paste"
            && loop.mode != "copy" && loop.mode != "reopen")) return 2;
    std::setbuf(stdout, nullptr);
    std::thread([] {
        loop.owner = gettid();
        auto *kit = loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!kit || kit->pClass->nSize != sizeof(LibreOfficeKitClass)) std::_Exit(13);
        char *version = kit->pClass->getVersionInfo(kit);
        if (!version) std::_Exit(14);
        log({{"version", QJsonDocument::fromJson(version).object()}});
        kit->pClass->freeError(version);
        kit->pClass->runLoop(kit, pollOnce, [](void*) {}, &loop);
        if (loop.phase != Done || loop.doc) std::_Exit(15);
        kit->pClass->destroy(kit);
    }).join();
    log({{"joined", true}});
}
