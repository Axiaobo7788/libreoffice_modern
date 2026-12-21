// Public Kit only. Read authoritative Writer character state without a dialog.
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
enum Phase { Load, Uniform, Cjk, Mixed, Other, Close, Done };
struct Loop {
    LibreOfficeKit* kit = nullptr;
    Doc* doc = nullptr;
    Doc* other = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false;
    bool waiting = false;
    const char* expectedCommand = nullptr;
} loop;

void log(const QJsonObject& event)
{
    std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
}

QByteArray read(Doc* doc, const char* command)
{
    char* raw = doc->pClass->getCommandValues(doc, command);
    if (!raw)
        std::_Exit(3);
    const QByteArray value(raw);
    std::free(raw);
    return value;
}

QByteArray readCharacterState(Doc* doc)
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(doc, getWriterCharacterState)
        || !doc->pClass->getWriterCharacterState)
        std::_Exit(18);
    char* raw = doc->pClass->getWriterCharacterState(doc);
    if (!raw)
        std::_Exit(19);
    const QByteArray value(raw);
    std::free(raw);
    return value;
}

void verifyLegacyTunnelRemoved(Doc* doc)
{
    char* raw = doc->pClass->getCommandValues(doc, ".uno:WriterCharacterState");
    if (raw)
    {
        std::free(raw);
        std::_Exit(20);
    }
}

int count(Doc* doc, const char* command)
{
    bool ok = false;
    const int value = read(doc, command).trimmed().toInt(&ok);
    if (!ok || value < 0)
        std::_Exit(4);
    return value;
}

void sample(Doc* doc, const char* label)
{
    const int beforeView = doc->pClass->getView(doc);
    const int undo = count(doc, ".uno:UndoCount");
    const int redo = count(doc, ".uno:RedoCount");
    const QByteArray first = readCharacterState(doc);
    const QByteArray second = readCharacterState(doc);
    const int afterView = doc->pClass->getView(doc);
    if (first != second || beforeView < 0 || afterView != beforeView
        || count(doc, ".uno:UndoCount") != undo || count(doc, ".uno:RedoCount") != redo)
        std::_Exit(5);
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(first, &error);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(6);
    const QJsonDocument access = QJsonDocument::fromJson(read(doc, ".uno:ReadOnly"), &error);
    if (error.error != QJsonParseError::NoError || !access.isObject())
        std::_Exit(15);
    log({ { "label", label },
          { "view", beforeView },
          { "selectionType", doc->pClass->getSelectionType(doc) },
          { "undo", undo },
          { "redo", redo },
          { "access", access.object() },
          { "state", parsed.object() } });
}

void callback(int type, const char* raw, void* context)
{
    if (context != loop.doc || gettid() != loop.owner)
        std::_Exit(7);
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT || !raw)
        return;
    const QJsonObject reply = QJsonDocument::fromJson(raw).object();
    if (!loop.waiting || !loop.expectedCommand
        || reply.value("commandName") != QJsonValue(loop.expectedCommand)
        || reply.value("success") != QJsonValue(true))
        std::_Exit(8);
    log({ { "reply", reply } });
    loop.waiting = false;
    loop.expectedCommand = nullptr;
}

void step()
{
    switch (loop.phase) {
    case Load:
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || loop.doc->pClass->nSize != sizeof(LibreOfficeKitDocumentClass))
            std::_Exit(9);
        verifyLegacyTunnelRemoved(loop.doc);
        loop.doc->pClass->registerCallback(loop.doc, callback, loop.doc);
        loop.doc->pClass->initializeForRendering(loop.doc, "{}");
        loop.phase = Uniform;
        return;
    case Uniform:
        sample(loop.doc, "uniform");
        loop.phase = Cjk;
        loop.waiting = true;
        loop.expectedCommand = ".uno:GoToEndOfLine";
        loop.doc->pClass->postUnoCommand(loop.doc, loop.expectedCommand, nullptr, true);
        return;
    case Cjk:
        // A readonly Writer currently acknowledges GoToEndOfLine without
        // moving the caret. Record the observed post-command state rather
        // than treating command success as semantic navigation completion.
        sample(loop.doc, "afterEnd");
        loop.phase = Mixed;
        loop.waiting = true;
        loop.expectedCommand = ".uno:SelectAll";
        loop.doc->pClass->postUnoCommand(loop.doc, loop.expectedCommand, nullptr, true);
        return;
    case Mixed:
        sample(loop.doc, "mixed");
        loop.phase = Other;
        return;
    case Other: {
        loop.other = loop.kit->pClass->documentLoad(loop.kit, std::getenv("OTHER"));
        if (!loop.other || loop.other->pClass->nSize != sizeof(LibreOfficeKitDocumentClass))
            std::_Exit(16);
        loop.other->pClass->initializeForRendering(loop.other, "{}");
        const int undo = count(loop.doc, ".uno:UndoCount");
        const int redo = count(loop.doc, ".uno:RedoCount");
        const QByteArray first = readCharacterState(loop.doc);
        const QByteArray second = readCharacterState(loop.doc);
        if (first != second || count(loop.doc, ".uno:UndoCount") != undo
            || count(loop.doc, ".uno:RedoCount") != redo)
            std::_Exit(17);
        log({ { "label", "inactive" }, { "raw", QString::fromUtf8(first) },
              { "undo", undo }, { "redo", redo } });
        sample(loop.other, "other");
        loop.phase = Close;
        return;
    }
    case Close:
        loop.other->pClass->destroy(loop.other);
        loop.other = nullptr;
        loop.doc->pClass->registerCallback(loop.doc, nullptr, nullptr);
        loop.doc->pClass->destroy(loop.doc);
        loop.doc = nullptr;
        loop.phase = Done;
        return;
    case Done:
        std::_Exit(10);
    }
}

int pollOnce(void* context, int)
{
    if (context != &loop || gettid() != loop.owner)
        std::_Exit(11);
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
    for (const char* key : { "PROGRAM", "PROFILE", "INPUT", "OTHER", "TMPDIR", "SAL_USE_VCLPLUGIN",
                             "SAL_LOK_OPTIONS" })
        if (!std::getenv(key))
            return 2;
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll"))
        return 2;
    std::setbuf(stdout, nullptr);
    std::thread([] {
        loop.owner = gettid();
        loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!loop.kit || loop.kit->pClass->nSize != sizeof(LibreOfficeKitClass))
            std::_Exit(12);
        char* version = loop.kit->pClass->getVersionInfo(loop.kit);
        if (!version)
            std::_Exit(13);
        log({ { "version", QJsonDocument::fromJson(version).object() } });
        loop.kit->pClass->freeError(version);
        loop.kit->pClass->runLoop(loop.kit, pollOnce, [](void*) {}, &loop);
        if (loop.phase != Done || loop.doc || loop.other)
            std::_Exit(14);
        loop.kit->pClass->destroy(loop.kit);
    }).join();
    log({ { "joined", true } });
}
