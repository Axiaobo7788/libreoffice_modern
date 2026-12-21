// Public Kit only. Exercise identity-correlated Writer field update receipts.
#include <QByteArray>
#include <QCryptographicHash>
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
    Load, Inspect, Between, Second, FirstAgain, Target, TargetObserved,
    FirstAfterEdit, UndoAtTarget, UndoAtFirst, RedoAtTarget, RedoAtFirst,
    Close, Done
};

struct Loop {
    LibreOfficeKit* kit = nullptr;
    Doc* doc = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false;
    bool waiting = false;
    QByteArray mode;
    QByteArray firstIdentity;
    QByteArray initialRender;
    QByteArray updatedRender;
    int observations = 0;
    const char* expectedCommand = nullptr;
} loop;

void log(const QJsonObject& event)
{
    std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
}

QJsonObject parse(char* raw, int failure)
{
    if (!raw)
        std::_Exit(failure);
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(raw, &error);
    std::free(raw);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(failure);
    return parsed.object();
}

QJsonObject state()
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, getWriterCurrentFieldState)
        || !loop.doc->pClass->getWriterCurrentFieldState)
        std::_Exit(3);
    return parse(loop.doc->pClass->getWriterCurrentFieldState(loop.doc), 4);
}

QJsonObject update(const QByteArray& identity, const char* label)
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, updateWriterCurrentField)
        || !loop.doc->pClass->updateWriterCurrentField)
        std::_Exit(5);
    const QJsonObject receipt = parse(
        loop.doc->pClass->updateWriterCurrentField(loop.doc, identity.constData()), 6);
    log({ { "operation", label }, { "receipt", receipt } });
    return receipt;
}

QJsonObject paragraph()
{
    char* rawParagraph = loop.doc->pClass->getA11yFocusedParagraph(loop.doc);
    if (!rawParagraph)
        std::_Exit(18);
    const QJsonObject value = QJsonDocument::fromJson(rawParagraph).object();
    std::free(rawParagraph);
    return value;
}

QByteArray renderHash()
{
    long width = 0;
    long height = 0;
    loop.doc->pClass->getDocumentSize(loop.doc, &width, &height);
    if (width <= 0 || height <= 0)
        std::_Exit(18);
    constexpr int Canvas = 256;
    QByteArray pixels(Canvas * Canvas * 4, Qt::Uninitialized);
    loop.doc->pClass->paintTile(
        loop.doc, reinterpret_cast<unsigned char*>(pixels.data()), Canvas, Canvas,
        0, 0, static_cast<int>(width), static_cast<int>(height));
    return QCryptographicHash::hash(pixels, QCryptographicHash::Sha256).toHex();
}

void sample(const char* label)
{
    const QJsonObject paragraphState = paragraph();
    const auto count = [](const char* command) {
        char* raw = loop.doc->pClass->getCommandValues(loop.doc, command);
        if (!raw)
            std::_Exit(19);
        bool ok = false;
        const int value = QByteArray(raw).trimmed().toInt(&ok);
        std::free(raw);
        if (!ok || value < 0)
            std::_Exit(19);
        return value;
    };
    log({ { "label", label }, { "state", state() }, { "paragraph", paragraphState },
          { "render", QString::fromLatin1(renderHash()) },
          { "undo", count(".uno:UndoCount") }, { "redo", count(".uno:RedoCount") } });
}

void key(int code)
{
    loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYINPUT, 0, code);
    loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYUP, 0, code);
}

void store(const char* target)
{
    if (!loop.doc->pClass->saveAs(loop.doc, target, "odt", nullptr))
        std::_Exit(7);
}

void callback(int type, const char* raw, void* context)
{
    if (context != loop.doc || gettid() != loop.owner)
        std::_Exit(8);
    if (type != LOK_CALLBACK_UNO_COMMAND_RESULT || !raw)
        return;
    const QJsonObject reply = QJsonDocument::fromJson(raw).object();
    if (!loop.waiting || !loop.expectedCommand
        || reply.value("commandName") != QJsonValue(loop.expectedCommand)
        || reply.value("success") != QJsonValue(true))
        std::_Exit(9);
    log({ { "reply", reply } });
    loop.waiting = false;
    loop.expectedCommand = nullptr;
}

void dispatch(Phase next, const char* command)
{
    loop.phase = next;
    loop.waiting = true;
    loop.expectedCommand = command;
    loop.doc->pClass->postUnoCommand(loop.doc, command, nullptr, true);
}

void step()
{
    constexpr int Left = 1026;
    constexpr int Right = 1027;
    switch (loop.phase) {
    case Load:
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || !LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, updateWriterCurrentField))
            std::_Exit(10);
        loop.doc->pClass->registerCallback(loop.doc, callback, loop.doc);
        loop.doc->pClass->initializeForRendering(loop.doc, "{}");
        loop.doc->pClass->setAccessibilityState(
            loop.doc, loop.doc->pClass->getView(loop.doc), true);
        loop.phase = Inspect;
        return;
    case Inspect: {
        const QJsonObject initial = state();
        sample("first");
        loop.firstIdentity = initial.value("identity").toString().toUtf8();
        if (loop.firstIdentity.isEmpty())
            std::_Exit(11);
        update("01", "invalid");
        update("999999", "foreign");
        if (loop.mode == "readonly")
        {
            update(loop.firstIdentity, "readonly");
            loop.phase = Close;
            return;
        }
        key(Right);
        loop.phase = Between;
        return;
    }
    case Between:
        sample("between");
        update(loop.firstIdentity, "absent");
        key(Right);
        loop.phase = Second;
        return;
    case Second:
        sample("second");
        update(loop.firstIdentity, "different");
        key(Left);
        key(Left);
        loop.phase = FirstAgain;
        return;
    case FirstAgain:
        sample("first-again");
        dispatch(Target, ".uno:GoToEndOfDoc");
        return;
    case Target:
        key(Left);
        loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYINPUT, 'Z', 0);
        loop.doc->pClass->postKeyEvent(loop.doc, LOK_KEYEVENT_KEYUP, 'Z', 0);
        loop.phase = TargetObserved;
        return;
    case TargetObserved: {
        if (!paragraph().value("content").toString().contains('Z'))
            return;
        sample("target-edited");
        dispatch(FirstAfterEdit, ".uno:GoToStartOfDoc");
        return;
    }
    case FirstAfterEdit:
        sample("before-update");
        loop.initialRender = renderHash();
        update(loop.firstIdentity, "apply");
        sample("after-update");
        loop.updatedRender = renderHash();
        if (loop.updatedRender == loop.initialRender)
            std::_Exit(22);
        dispatch(UndoAtTarget, ".uno:Undo");
        return;
    case UndoAtTarget:
        dispatch(UndoAtFirst, ".uno:GoToStartOfDoc");
        return;
    case UndoAtFirst:
        if (paragraph().value("content").toString()
            != QStringLiteral("First targetxSecond target"))
        {
            if (++loop.observations > 10000)
                std::_Exit(20);
            return;
        }
        loop.observations = 0;
        sample("after-undo");
        dispatch(RedoAtTarget, ".uno:Redo");
        return;
    case RedoAtTarget:
        dispatch(RedoAtFirst, ".uno:GoToStartOfDoc");
        return;
    case RedoAtFirst:
        update(loop.firstIdentity, "redo-refresh");
        if (paragraph().value("content").toString()
            != QStringLiteral("First targeZtxSecond target"))
            std::_Exit(21);
        if (renderHash() != loop.updatedRender)
            std::_Exit(21);
        sample("after-redo");
        store(std::getenv("OUTPUT"));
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
    for (const char* key : { "PROGRAM", "PROFILE", "INPUT", "OUTPUT", "UNDONE",
                             "REDONE", "MODE", "TMPDIR", "SAL_USE_VCLPLUGIN",
                             "SAL_LOK_OPTIONS" })
        if (!std::getenv(key))
            return 2;
    loop.mode = std::getenv("MODE");
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll")
        || (loop.mode != "writable" && loop.mode != "readonly"))
        return 2;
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
        if (loop.phase != Done || loop.doc)
            std::_Exit(17);
        loop.kit->pClass->destroy(loop.kit);
    }).join();
    log({ { "joined", true } });
}
