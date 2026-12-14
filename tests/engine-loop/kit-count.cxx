// Private SVP Kit control. No Modern or Writer-internal headers.
#include <QString>
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {
using Doc = LibreOfficeKitDocument;
constexpr auto name = ".uno:WriterWordCount";
constexpr auto mime = "text/plain;charset=utf-8";
constexpr char prefix[] = "Alpha 中文 ";
enum Phase { Load, Partial, Selected, Undo, OtherSelected, EmptyUndo, EmptyRedo, Redo,
             LockedUndo, Stop, Done };
const char *request(Phase phase) {
    if (phase == Undo || phase == EmptyUndo || phase == LockedUndo) return ".uno:Undo";
    if (phase == Redo || phase == EmptyRedo) return ".uno:Redo";
    if (phase == Partial) return ".uno:StartOfParaSel";
    return ".uno:SelectAll";
}

struct Probe {
    LibreOfficeKit *kit = nullptr;
    Doc *a = nullptr, *b = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false, negativeReceipt = false;
    std::atomic<bool> complete = false;
} probe;

void write(const QJsonObject &data) {
    std::puts(QJsonDocument(data).toJson(QJsonDocument::Compact).constData());
}

QByteArray read(char *value) {
    QByteArray result(value);
    std::free(value);
    return result;
}

void callback(int type, const char *raw, void *ctx) {
    if (!raw) return;
    if (type == LOK_CALLBACK_STATE_CHANGED && !std::strncmp(raw, ".uno:ModifiedStatus=", 20))
        write({{"modified", raw}});
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT) return;
    auto reply = QJsonDocument::fromJson(raw).object();
    const auto command = reply.value("commandName").toString();
    if (command != request(Partial) && command != request(Selected)
        && command != request(Undo) && command != request(Redo))
        return;
    if (gettid() != probe.owner) std::_Exit(4);
    write({{"reply", reply}, {"other", ctx == probe.b}});
    if (ctx != (probe.phase == OtherSelected ? probe.b : probe.a)
        || command != request(probe.phase)
        || !reply.value("success").isBool() || probe.complete.exchange(true)) std::_Exit(4);
    // Keep the failure exit. Still capture actual history and the undo export.
    const bool empty = probe.phase == EmptyUndo || probe.phase == EmptyRedo
                       || probe.phase == LockedUndo;
    if (reply.value("success").toBool() == empty) probe.negativeReceipt = true;
}

Doc *load(const char *key) {
    auto *doc = probe.kit->pClass->documentLoad(probe.kit, std::getenv(key));
    if (!doc || doc->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) std::_Exit(5);
    doc->pClass->registerCallback(doc, callback, doc);
    doc->pClass->initializeForRendering(doc, "{}");
    return doc;
}

QJsonObject state(Doc *doc) {
    auto *api = doc->pClass;
    char *format = nullptr;
    auto text = read(api->getTextSelection(doc, mime, &format));
    std::free(format);
    return {{"selection", QString::fromUtf8(text)}, {"view", api->getView(doc)},
            {"undo", QString::fromUtf8(read(api->getCommandValues(doc, ".uno:UndoCount")))},
            {"redo", QString::fromUtf8(read(api->getCommandValues(doc, ".uno:RedoCount")))},
            {"access", QJsonDocument::fromJson(read(api->getCommandValues(doc, ".uno:ReadOnly"))).object()}};
}

void sample(Doc *doc, const char *label) {
    auto before = state(doc);
    auto counts = read(doc->pClass->getCommandValues(doc, name));
    write({{"label", label}, {"before", before}, {"raw", QString::fromUtf8(counts)},
           {"after", state(doc)}});
}

void dispatch(Doc *doc, Phase next) {
    probe.phase = next;
    probe.complete = false;
    doc->pClass->postUnoCommand(doc, request(next), nullptr, true);
}

void step() {
    auto *&a = probe.a;
    auto *&b = probe.b;
    switch (probe.phase) {
    case Load:
        a = load(!std::strcmp(std::getenv("MODE"), "locked") ? "OTHER" : "INPUT");
        sample(a, "open");
        if (!std::strcmp(std::getenv("MODE"), "control")
            || !std::strcmp(std::getenv("MODE"), "reopen")) {
            probe.phase = Stop;
            return;
        }
        if (!std::strcmp(std::getenv("MODE"), "locked")) {
            dispatch(a, LockedUndo);
            return;
        }
        if (!std::strcmp(std::getenv("MODE"), "history")) {
            dispatch(a, EmptyUndo);
            return;
        }
        if (!a->pClass->paste(a, mime, prefix, sizeof(prefix) - 1)) std::_Exit(6);
        sample(a, "edit");
        dispatch(a, std::strcmp(std::getenv("MODE"), "edit") ? Selected : Partial);
        return;
    case Partial:
        sample(a, "partial");
        dispatch(a, Selected);
        return;
    case Selected:
        sample(a, "selection");
        if (!a->pClass->saveAs(a, std::getenv("OUTPUT"), "odt", nullptr)) std::_Exit(7);
        if (!std::strcmp(std::getenv("MODE"), "undo")) {
            dispatch(a, Undo);
        } else {
            b = load("OTHER");
            sample(b, "locked");
            dispatch(b, OtherSelected);
        }
        return;
    case Undo:
        sample(a, "undo");
        if (!a->pClass->saveAs(a, std::getenv("UNDONE"), "odt", nullptr)) std::_Exit(11);
        if (!std::strcmp(std::getenv("MODE"), "history")) {
            dispatch(a, Redo);
            return;
        }
        probe.phase = Stop;
        return;
    case EmptyUndo:
        sample(a, "empty-undo");
        dispatch(a, EmptyRedo);
        return;
    case EmptyRedo:
        sample(a, "empty-redo");
        if (!a->pClass->paste(a, mime, prefix, sizeof(prefix) - 1)) std::_Exit(6);
        sample(a, "edit");
        dispatch(a, Undo);
        return;
    case Redo:
        sample(a, "redo");
        if (!a->pClass->saveAs(a, std::getenv("OUTPUT"), "odt", nullptr)) std::_Exit(7);
        probe.phase = Stop;
        return;
    case LockedUndo:
        sample(a, "locked-undo");
        probe.phase = Stop;
        return;
    case OtherSelected: {
        sample(b, "locked-selection");
        // A foreign handle must never return B's selection.
        auto result = read(a->pClass->getCommandValues(a, name));
        write({{"inactive", QString::fromUtf8(result)}});
        sample(b, "after-foreign");
        probe.phase = Stop;
        return;
    }
    case Stop:
        for (auto *doc : {b, a}) {
            if (!doc) continue;
            doc->pClass->registerCallback(doc, nullptr, nullptr);
            doc->pClass->destroy(doc);
        }
        a = b = nullptr;
        probe.phase = Done;
        return;
    case Done: std::_Exit(8);
    }
}

int pollOnce(void *context, int) {
    if (context != &probe || gettid() != probe.owner) std::_Exit(9);
    if (probe.active) return 0;
    if (probe.phase == Done) return -1;
    if (probe.phase != Load && probe.phase != Stop && !probe.complete) return 0;
    probe.active = true;
    step();
    probe.active = false;
    return probe.phase == Done ? -1 : 1;
}
}

int main() {
    for (auto *key : {"INPUT", "OUTPUT", "MODE", "PROGRAM", "PROFILE", "OTHER", "UNDONE",
                      "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS", "TMPDIR"})
        if (!std::getenv(key)) return 2;
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll")) return 2;
    std::setbuf(stdout, nullptr);
    std::thread([] {
        probe.owner = gettid();
        auto *kit = probe.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!kit || kit->pClass->nSize != sizeof(LibreOfficeKitClass)) std::_Exit(3);
        auto *version = kit->pClass->getVersionInfo(kit);
        if (!version) std::_Exit(3);
        write({{"version", QJsonDocument::fromJson(version).object()}});
        kit->pClass->freeError(version);
        kit->pClass->runLoop(kit, pollOnce, [](void*) {}, &probe);
        if (probe.phase != Done || probe.a || probe.b) std::_Exit(10);
        kit->pClass->destroy(kit);
    }).join();
    write({{"joined", true}});
    return probe.negativeReceipt ? 4 : 0;
}
