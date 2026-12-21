// Public Kit only. Exercise the document-lifetime Writer field identity snapshot.
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {
using Doc = LibreOfficeKitDocument;

enum Phase {
    Load,
    First,
    Between,
    Second,
    BetweenBack,
    FirstReturn,
    FirstSelected,
    Deleted,
    UndoReturned,
    UndoAtStart,
    RedoReturned,
    RedoAtStart,
    RestoreReturned,
    RestoreAtStart,
    Other,
    Back,
    Close,
    Done
};

struct Loop {
    LibreOfficeKit* kit = nullptr;
    Doc* doc = nullptr;
    Doc* other = nullptr;
    int owner = 0;
    int view = -1;
    Phase phase = Load;
    bool active = false;
    bool waiting = false;
    bool readonly = false;
    const char* expectedCommand = nullptr;
} loop;

void log(const QJsonObject& event)
{
    std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
}

int count(Doc* doc, const char* command)
{
    char* raw = doc->pClass->getCommandValues(doc, command);
    if (!raw)
        std::_Exit(3);
    bool ok = false;
    const int value = QByteArray(raw).trimmed().toInt(&ok);
    std::free(raw);
    if (!ok || value < 0)
        std::_Exit(4);
    return value;
}

QJsonObject state(Doc* doc)
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(doc, getWriterCurrentFieldState)
        || !doc->pClass->getWriterCurrentFieldState)
        std::_Exit(5);
    char* raw = doc->pClass->getWriterCurrentFieldState(doc);
    if (!raw)
        std::_Exit(6);
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(raw, &error);
    std::free(raw);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(7);
    return parsed.object();
}

void sample(Doc* doc, const char* label)
{
    const int undo = count(doc, ".uno:UndoCount");
    const int redo = count(doc, ".uno:RedoCount");
    const QJsonObject first = state(doc);
    const QJsonObject second = state(doc);
    if (first != second || count(doc, ".uno:UndoCount") != undo
        || count(doc, ".uno:RedoCount") != redo)
        std::_Exit(8);
    log({ { "label", label },
          { "view", doc->pClass->getView(doc) },
          { "undo", undo },
          { "redo", redo },
          { "state", first } });
}

void key(int code)
{
    loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYINPUT, 0, code);
    loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYUP, 0, code);
}

void dispatch(Phase next, const char* command)
{
    loop.phase = next;
    loop.waiting = true;
    loop.expectedCommand = command;
    loop.doc->pClass->postUnoCommand(loop.doc, command, nullptr, true);
}

void callback(int type, const char* raw, void* context)
{
    if (context != loop.doc || gettid() != loop.owner)
        std::_Exit(9);
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT || !raw)
        return;
    const QJsonObject reply = QJsonDocument::fromJson(raw).object();
    if (!loop.waiting || !loop.expectedCommand
        || reply.value("commandName") != QJsonValue(loop.expectedCommand)
        || reply.value("success") != QJsonValue(true))
        std::_Exit(10);
    log({ { "reply", reply } });
    loop.waiting = false;
    loop.expectedCommand = nullptr;
}

void step()
{
    constexpr int Left = 1026;
    constexpr int Right = 1027;
    constexpr int Delete = 1286;
    constexpr int Shift = 0x1000;

    switch (loop.phase) {
    case Load:
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || !LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, getWriterCurrentFieldState))
            std::_Exit(11);
        loop.doc->pClass->registerCallback(loop.doc, callback, loop.doc);
        loop.doc->pClass->initializeForRendering(loop.doc, "{}");
        loop.view = loop.doc->pClass->getView(loop.doc);
        loop.phase = First;
        return;
    case First:
        sample(loop.doc, "first");
        key(Right);
        loop.phase = Between;
        return;
    case Between:
        sample(loop.doc, "between");
        key(Right);
        loop.phase = Second;
        return;
    case Second:
        sample(loop.doc, "second");
        key(Left);
        loop.phase = BetweenBack;
        return;
    case BetweenBack:
        sample(loop.doc, "between-back");
        key(Left);
        loop.phase = FirstReturn;
        return;
    case FirstReturn:
        sample(loop.doc, "first-return");
        if (loop.readonly)
        {
            loop.phase = Other;
            return;
        }
        key(Right | Shift);
        loop.phase = FirstSelected;
        return;
    case FirstSelected:
        sample(loop.doc, "first-selected");
        key(Delete);
        loop.phase = Deleted;
        return;
    case Deleted:
        sample(loop.doc, "deleted");
        dispatch(UndoReturned, ".uno:Undo");
        return;
    case UndoReturned:
        dispatch(UndoAtStart, ".uno:GoToStartOfDoc");
        return;
    case UndoAtStart:
        sample(loop.doc, "after-undo");
        dispatch(RedoReturned, ".uno:Redo");
        return;
    case RedoReturned:
        dispatch(RedoAtStart, ".uno:GoToStartOfDoc");
        return;
    case RedoAtStart:
        sample(loop.doc, "after-redo");
        dispatch(RestoreReturned, ".uno:Undo");
        return;
    case RestoreReturned:
        dispatch(RestoreAtStart, ".uno:GoToStartOfDoc");
        return;
    case RestoreAtStart:
        sample(loop.doc, "after-restore");
        loop.phase = Other;
        return;
    case Other:
        loop.other = loop.kit->pClass->documentLoad(loop.kit, std::getenv("OTHER"));
        if (!loop.other || !LIBREOFFICEKIT_DOCUMENT_HAS(loop.other, getWriterCurrentFieldState))
            std::_Exit(12);
        loop.other->pClass->initializeForRendering(loop.other, "{}");
        sample(loop.doc, "inactive");
        sample(loop.other, "other");
        loop.other->pClass->destroy(loop.other);
        loop.other = nullptr;
        loop.doc->pClass->setView(loop.doc, loop.view);
        loop.phase = Back;
        return;
    case Back:
        sample(loop.doc, "back");
        loop.phase = Close;
        return;
    case Close:
        loop.doc->pClass->registerCallback(loop.doc, nullptr, nullptr);
        loop.doc->pClass->destroy(loop.doc);
        loop.doc = nullptr;
        loop.phase = Done;
        return;
    case Done:
        std::_Exit(13);
    }
}

int pollOnce(void* context, int)
{
    if (context != &loop || gettid() != loop.owner)
        std::_Exit(14);
    if (loop.active || loop.waiting)
        return 0;
    if (loop.phase == Done)
        return -1;
    loop.active = true;
    step();
    loop.active = false;
    return loop.phase == Done ? -1 : 1;
}
}

int main()
{
    for (const char* key : { "PROGRAM", "PROFILE", "INPUT", "OTHER", "MODE", "TMPDIR",
                             "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS" })
        if (!std::getenv(key))
            return 2;
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll"))
        return 2;
    loop.readonly = !std::strcmp(std::getenv("MODE"), "readonly");
    std::setbuf(stdout, nullptr);
    std::thread([] {
        loop.owner = gettid();
        loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!loop.kit || loop.kit->pClass->nSize != sizeof(LibreOfficeKitClass))
            std::_Exit(15);
        char* version = loop.kit->pClass->getVersionInfo(loop.kit);
        if (!version)
            std::_Exit(16);
        log({ { "version", QJsonDocument::fromJson(version).object() } });
        loop.kit->pClass->freeError(version);
        loop.kit->pClass->runLoop(loop.kit, pollOnce, [](void*) {}, &loop);
        if (loop.phase != Done || loop.doc || loop.other)
            std::_Exit(17);
        loop.kit->pClass->destroy(loop.kit);
    }).join();
    log({ { "joined", true } });
}
