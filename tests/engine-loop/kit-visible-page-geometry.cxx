// Public Kit only. Verify the Writer visible-page geometry snapshot contract.
#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {
using Doc = LibreOfficeKitDocument;

struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

enum Phase { Load, Middle, Boundary, Last, PaintBeforeEdit, PaintAfterEdit, Close, Done };

struct Loop {
    LibreOfficeKit* kit = nullptr;
    Doc* doc = nullptr;
    int owner = 0;
    Phase phase = Load;
    bool active = false;
    bool comparePaint = false;
    bool tracePaintEvents = false;
    QList<Rect> pages;
} loop;

void log(const QJsonObject& event)
{
    std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
}

void traceInvalidation(int type, const char* payload, void*)
{
    if (loop.tracePaintEvents && type == LOK_CALLBACK_INVALIDATE_TILES)
        log({ { "tileInvalidation", QString::fromUtf8(payload ? payload : "") } });
}

int count(const char* command)
{
    char* raw = loop.doc->pClass->getCommandValues(loop.doc, command);
    if (!raw)
        std::_Exit(3);
    bool ok = false;
    const int value = QByteArray(raw).trimmed().toInt(&ok);
    std::free(raw);
    if (!ok || value < 0)
        std::_Exit(3);
    return value;
}

QJsonObject geometry()
{
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(loop.doc, getWriterVisiblePageGeometry)
        || !loop.doc->pClass->getWriterVisiblePageGeometry)
        std::_Exit(4);
    char* raw = loop.doc->pClass->getWriterVisiblePageGeometry(loop.doc);
    if (!raw)
        std::_Exit(5);
    QJsonParseError error;
    const QJsonDocument parsed = QJsonDocument::fromJson(raw, &error);
    std::free(raw);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        std::_Exit(5);
    return parsed.object();
}

QJsonObject rectObject(const Rect& rect)
{
    return { { "x", rect.x }, { "y", rect.y }, { "width", rect.width },
             { "height", rect.height } };
}

void sample(const char* stage, const Rect* requested = nullptr)
{
    char* readOnlyRaw = loop.doc->pClass->getCommandValues(loop.doc, ".uno:ReadOnly");
    if (!readOnlyRaw)
        std::_Exit(6);
    QJsonParseError error;
    const QJsonDocument readOnly = QJsonDocument::fromJson(readOnlyRaw, &error);
    std::free(readOnlyRaw);
    if (error.error != QJsonParseError::NoError || !readOnly.isObject())
        std::_Exit(6);
    QJsonObject event{ { "stage", stage }, { "geometry", geometry() },
                       { "undo", count(".uno:UndoCount") },
                       { "redo", count(".uno:RedoCount") },
                       { "readOnly", readOnly.object() } };
    if (requested)
        event.insert("requested", rectObject(*requested));
    log(event);
}

QList<Rect> pageRectangles()
{
    char* raw = loop.doc->pClass->getPartPageRectangles(loop.doc);
    if (!raw)
        std::_Exit(7);
    const QList<QByteArray> entries = QByteArray(raw).split(';');
    std::free(raw);
    QList<Rect> result;
    for (const QByteArray& entry : entries) {
        const QList<QByteArray> values = entry.split(',');
        if (values.size() != 4)
            std::_Exit(7);
        int parsed[4]{};
        for (int i = 0; i < 4; ++i) {
            bool ok = false;
            parsed[i] = values[i].trimmed().toInt(&ok);
            if (!ok || parsed[i] < 0 || (i >= 2 && parsed[i] <= 0))
                std::_Exit(7);
        }
        result.push_back({ parsed[0], parsed[1], parsed[2], parsed[3] });
    }
    return result;
}

Rect inner(const Rect& page)
{
    return { page.x + page.width / 4, page.y + page.height / 4,
             std::max(1, page.width / 2), std::max(1, page.height / 2) };
}

Rect pageBoundary(const Rect& first, const Rect& second)
{
    const int left = std::max(first.x, second.x);
    const int right = std::min(first.x + first.width, second.x + second.width);
    const int width = right - left;
    const int top = first.y + 3 * first.height / 4;
    const int bottom = second.y + second.height / 4;
    if (width < 4 || bottom <= top)
        std::_Exit(8);
    return { left + width / 4, top, std::max(1, width / 2), bottom - top };
}

void expose(const char* stage, const Rect& area)
{
    loop.doc->pClass->setClientVisibleArea(
        loop.doc, area.x, area.y, area.width, area.height);
    // This read intentionally occurs in the same owner-loop turn. The
    // primitive must describe the area just accepted by Writer without a
    // sleep, callback-order heuristic or frontend geometry reconstruction.
    sample(stage, &area);
}

QByteArray paintDigest(const Rect& area)
{
    constexpr int width = 384;
    constexpr int height = 512;
    QByteArray pixels(width * height * 4, '\0');
    loop.doc->pClass->paintTile(loop.doc, reinterpret_cast<unsigned char*>(pixels.data()),
                               width, height, area.x, area.y, area.width, area.height);
    return QCryptographicHash::hash(pixels, QCryptographicHash::Sha256).toHex();
}

void samplePaint(const char* phase, const Rect& area)
{
    const auto geometryBeforePaint = geometry();
    const auto pixels = paintDigest(area);
    const auto repeat = paintDigest(area);
    log({ { "paint", phase }, { "geometryBeforePaint", geometryBeforePaint },
          { "geometryAfterPaint", geometry() }, { "pixels", QString::fromLatin1(pixels) },
          { "repeatPixels", QString::fromLatin1(repeat) }, { "undo", count(".uno:UndoCount") },
          { "redo", count(".uno:RedoCount") } });
}

void step()
{
    switch (loop.phase) {
    case Load: {
        loop.doc = loop.kit->pClass->documentLoad(loop.kit, std::getenv("INPUT"));
        if (!loop.doc || loop.doc->pClass->nSize != sizeof(LibreOfficeKitDocumentClass))
            std::_Exit(9);
        if (loop.comparePaint)
            loop.doc->pClass->registerCallback(loop.doc, traceInvalidation, nullptr);
        loop.doc->pClass->initializeForRendering(loop.doc, "{}");
        long width = 0;
        long height = 0;
        loop.doc->pClass->getDocumentSize(loop.doc, &width, &height);
        loop.pages = pageRectangles();
        if (width <= 0 || height <= 0 || loop.pages.size() < 4
            || loop.doc->pClass->getParts(loop.doc) != loop.pages.size())
            std::_Exit(10);
        QJsonArray pages;
        for (const Rect& page : std::as_const(loop.pages))
            pages.push_back(rectObject(page));
        log({ { "document", QJsonObject{ { "width", static_cast<qint64>(width) },
                                          { "height", static_cast<qint64>(height) },
                                          { "pages", pages },
                                          { "viewId", loop.doc->pClass->getView(loop.doc) } } } });
        sample("initial");
        expose("first", inner(loop.pages.first()));
        loop.phase = Middle;
        return;
    }
    case Middle:
        expose("middle", inner(loop.pages.at(loop.pages.size() / 2)));
        loop.phase = Boundary;
        return;
    case Boundary:
        expose("boundary", pageBoundary(loop.pages.at(0), loop.pages.at(1)));
        loop.phase = Last;
        return;
    case Last:
        expose("last", inner(loop.pages.last()));
        loop.phase = loop.comparePaint ? PaintBeforeEdit : Close;
        return;
    case PaintBeforeEdit: {
        const Rect area = loop.pages.first();
        loop.doc->pClass->setClientVisibleArea(loop.doc, area.x, area.y, area.width, area.height);
        samplePaint("before-edit", area);
        // The worker also registers before rendering initialization. Limit the
        // trace to the edit and subsequent owner-loop turns.
        loop.tracePaintEvents = true;
        constexpr char text[] = "Visible tile edit ";
        log({ { "renderProbeBoundary", "paste-enter" } });
        const bool pasted = loop.doc->pClass->paste(
            loop.doc, "text/plain;charset=utf-8", text, sizeof(text) - 1);
        log({ { "renderProbePasteAccepted", pasted } });
        if (!pasted)
            std::_Exit(16);
        loop.phase = PaintAfterEdit;
        return;
    }
    case PaintAfterEdit:
        // Use the same exact tile and viewport without waiting on an unrelated
        // callback. The driver checks that a real edit changed native history.
        log({ { "renderProbeBoundary", "paint-after-enter" } });
        samplePaint("after-edit", loop.pages.first());
        loop.phase = Close;
        return;
    case Close:
        loop.doc->pClass->destroy(loop.doc);
        loop.doc = nullptr;
        loop.phase = Done;
        return;
    case Done:
        std::_Exit(11);
    }
}

int pollOnce(void* context, int)
{
    if (context != &loop || gettid() != loop.owner)
        std::_Exit(12);
    if (loop.active)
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
    for (const char* key : { "PROGRAM", "PROFILE", "INPUT", "TMPDIR",
                             "SAL_USE_VCLPLUGIN", "SAL_LOK_OPTIONS" })
        if (!std::getenv(key))
            return 2;
    if (std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::strcmp(std::getenv("SAL_LOK_OPTIONS"), "unipoll"))
        return 2;
    loop.comparePaint = std::getenv("LM_RENDER_PROBE_COMPARE_PAINT") != nullptr;
    std::setbuf(stdout, nullptr);
    std::thread([] {
        loop.owner = gettid();
        loop.kit = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
        if (!loop.kit || loop.kit->pClass->nSize != sizeof(LibreOfficeKitClass))
            std::_Exit(13);
        char* version = loop.kit->pClass->getVersionInfo(loop.kit);
        if (!version)
            std::_Exit(14);
        log({ { "version", QJsonDocument::fromJson(version).object() } });
        loop.kit->pClass->freeError(version);
        loop.kit->pClass->runLoop(loop.kit, pollOnce, [](void*) {}, &loop);
        if (loop.phase != Done || loop.doc)
            std::_Exit(15);
        loop.kit->pClass->destroy(loop.kit);
    }).join();
    log({ { "joined", true } });
}
