// Public Kit only. Exercise one atomic Writer character-format transaction.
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

enum Phase { Load, Select, Apply, Undo, Redo, Close, Done };

struct Loop {
    LibreOfficeKit* kit = nullptr;
    Doc* doc = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false;
    bool waiting = false;
    QByteArray mode;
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
        std::_Exit(19);
    char* raw = doc->pClass->getWriterCharacterState(doc);
    if (!raw)
        std::_Exit(20);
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
        std::_Exit(21);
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

QJsonObject state(Doc* doc)
{
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(
        readCharacterState(doc), &error);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(5);
    return parsed.object();
}

void sample(const char* label)
{
    log({ { "label", label },
          { "view", loop.doc->pClass->getView(loop.doc) },
          { "selectionType", loop.doc->pClass->getSelectionType(loop.doc) },
          { "undo", count(loop.doc, ".uno:UndoCount") },
          { "redo", count(loop.doc, ".uno:RedoCount") },
          { "state", state(loop.doc) } });
}

QJsonObject apply(const char* label)
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, applyWriterCharacterFormat))
        std::_Exit(6);
    char* raw = loop.doc->pClass->applyWriterCharacterFormat(
        loop.doc, "Liberation Sans", 360, 1, 1);
    if (!raw)
        std::_Exit(7);
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(raw, &error);
    std::free(raw);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(8);
    const QJsonObject receipt = parsed.object();
    log({ { "transaction", label }, { "receipt", receipt } });
    return receipt;
}

void store(const char* target)
{
    if (!loop.doc->pClass->saveAs(loop.doc, target, "odt", nullptr))
        std::_Exit(9);
}

void callback(int type, const char* raw, void* context)
{
    if (context != loop.doc || gettid() != loop.owner)
        std::_Exit(10);
    if (type == LOK_CALLBACK_STATE_CHANGED && raw
        && !std::strncmp(raw, ".uno:ModifiedStatus=", 20))
    {
        log({ { "modified", raw } });
    }
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT || !raw)
        return;
    const QJsonObject reply = QJsonDocument::fromJson(raw).object();
    if (!loop.waiting || !loop.expectedCommand
        || reply.value("commandName") != QJsonValue(loop.expectedCommand)
        || reply.value("success") != QJsonValue(true))
        std::_Exit(11);
    log({ { "reply", reply } });
    loop.waiting = false;
    loop.expectedCommand = nullptr;
}

void dispatch(Phase phase, const char* command)
{
    loop.phase = phase;
    loop.waiting = true;
    loop.expectedCommand = command;
    loop.doc->pClass->postUnoCommand(loop.doc, command, nullptr, true);
}

void step()
{
    switch (loop.phase) {
    case Load:
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || !LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, applyWriterCharacterFormat))
            std::_Exit(12);
        verifyLegacyTunnelRemoved(loop.doc);
        loop.doc->pClass->registerCallback(loop.doc, callback, loop.doc);
        loop.doc->pClass->initializeForRendering(loop.doc, "{}");
        dispatch(Select, ".uno:SelectAll");
        return;
    case Select:
        sample("before");
        if (loop.mode == "reopen")
        {
            loop.phase = Close;
            return;
        }
        apply("first");
        sample("after");
        if (loop.mode == "readonly")
        {
            loop.phase = Close;
            return;
        }
        apply("repeat");
        sample("repeat");
        store(std::getenv("OUTPUT"));
        dispatch(Undo, ".uno:Undo");
        return;
    case Apply:
        std::_Exit(13);
    case Undo:
        sample("undo");
        store(std::getenv("UNDONE"));
        dispatch(Redo, ".uno:Redo");
        return;
    case Redo:
        sample("redo");
        store(std::getenv("REDONE"));
        loop.phase = Close;
        return;
    case Close:
        loop.doc->pClass->registerCallback(loop.doc, nullptr, nullptr);
        loop.doc->pClass->destroy(loop.doc);
        loop.doc = nullptr;
        loop.phase = Done;
        return;
    case Done:
        std::_Exit(14);
    }
}

int pollOnce(void* context, int)
{
    if (context != &loop || gettid() != loop.owner)
        std::_Exit(15);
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
    for (const char* key : { "PROGRAM", "PROFILE", "INPUT", "OUTPUT", "UNDONE", "REDONE",
                             "MODE", "TMPDIR", "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS" })
        if (!std::getenv(key))
            return 2;
    loop.mode = std::getenv("MODE");
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll")
        || (loop.mode != "writable" && loop.mode != "readonly" && loop.mode != "reopen"))
        return 2;
    std::setbuf(stdout, nullptr);
    std::thread([] {
        loop.owner = gettid();
        loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!loop.kit || loop.kit->pClass->nSize != sizeof(LibreOfficeKitClass))
            std::_Exit(16);
        char* version = loop.kit->pClass->getVersionInfo(loop.kit);
        if (!version)
            std::_Exit(17);
        log({ { "version", QJsonDocument::fromJson(version).object() } });
        loop.kit->pClass->freeError(version);
        loop.kit->pClass->runLoop(loop.kit, pollOnce, [](void*) {}, &loop);
        if (loop.phase != Done || loop.doc)
            std::_Exit(18);
        loop.kit->pClass->destroy(loop.kit);
    }).join();
    log({ { "joined", true } });
}
