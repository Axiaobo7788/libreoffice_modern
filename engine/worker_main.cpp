#include "EngineProtocol.h"
#include "writer/formatting/TableLayoutCellContext.h"
#include "writer/formatting/TableLayoutState.h"
#include "LibreOfficeWorker.h"
#include <QCoreApplication>
#include <QLocalSocket>
#include <QThread>
#include <QTimer>
#include <cstdlib>
int main(int argc, char **argv) {
  int result = 1;
  {
    QCoreApplication app(argc, argv);
    qRegisterMetaType<lm::TileBatch>();
    qRegisterMetaType<lm::Message>();
    // soffice_main also parses the process command line. Pass internal
    // configuration through this child's environment so it sees no foreign
    // --connect/--runtime options and does not return its CLI help early.
    lm::RuntimeConfig config{
        qEnvironmentVariable("LM_LO_RUNTIME"),
        qEnvironmentVariable("LM_LO_PROFILE"), false,
        qEnvironmentVariableIntValue("LM_RUNTIME_REQUIRE_MANIFEST") != 0,
        qEnvironmentVariable("LM_LO_DICTIONARY_EXTENSION")};
    auto latest = std::make_shared<std::atomic<quint64>>(0);
    auto pendingOperations = std::make_shared<std::atomic<int>>(0);
    QThread thread;
    auto *worker = new lm::LibreOfficeWorker(config, latest);
    worker->moveToThread(&thread);
    // shutdown() releases the document, office and callback contexts on the
    // worker thread. Do not run QObject's deferred child destruction after
    // that thread's event loop has stopped: native teardown can leave posted
    // timer/callback events whose delivery races deleteLater and crashes the
    // isolated helper. The process exits with _Exit immediately below, so the
    // remaining inert QObject allocation is reclaimed by the OS without
    // running unsafe late teardown.
    thread.start();
    QLocalSocket socket;
    socket.setReadBufferSize(lm::EngineChannel::MaximumQueuedBytes);
    lm::EngineChannel channel(&socket);
    auto send = [&](lm::Message type, quint64 epoch, QVariantMap data) {
      data["epoch"] = QVariant::fromValue(epoch);
      if (QThread::currentThread() == app.thread()) {
        channel.send(type, data);
      } else {
        QMetaObject::invokeMethod(
            &app,
            [&channel, type, data = std::move(data)]() mutable {
              channel.send(type, data);
            },
            Qt::QueuedConnection);
      }
    };
    QObject::connect(worker, &lm::LibreOfficeWorker::stopped, &app, [&] {
      channel.send(lm::Message::Stopped);
      socket.flush();
      app.quit();
    });
    QObject::connect(worker, &lm::LibreOfficeWorker::opened, &app,
                     [&](quint64 e, QSize s, int n, double ms, QString version,
                         bool readOnly, QStringList fonts, QString fontError,
                         QStringList styles, QString styleError,
                         QStringList characterStyles,
                         QString characterStyleError,
                         bool dictionaryAvailable) {
                       send(lm::Message::Opened, e,
                            {{"size", s},
                             {"parts", n},
                             {"ms", ms},
                             {"version", version},
                             {"readOnly", readOnly},
                             {"fontFamilies", fonts},
                             {"fontCatalogueError", fontError},
                             {"paragraphStyles", styles},
                             {"styleCatalogueError", styleError},
                             {"characterStyles", characterStyles},
                             {"characterStyleCatalogueError",
                              characterStyleError},
                             {"dictionaryAvailable", dictionaryAvailable},
                             {"wholeWordSearchSupported", true},
                             {"diacriticSearchSupported", true},
                             {"regularExpressionSearchSupported", true},
                             {"regularExpressionReplaceSupported", true},
                             {"scopedReplaceSupported", true},
                             {"scopedFindAllSupported", true},
                             {"scopedRegularExpressionSupported", true}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::failed, &app,
                     [&](quint64 e, QString error) {
                       send(lm::Message::Failed, e, {{"error", error}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::textContext, &app,
                     [&](quint64 e, QByteArray paragraph, int cursor) {
                       send(lm::Message::TextContext, e,
                            {{"paragraph", paragraph}, {"cursor", cursor}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::replacementResult, &app,
                     [&](quint64 e, QString error) {
                       send(lm::Message::ReplacementResult, e,
                            {{"error", error}});
                     });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::editUnchanged, &app,
        [&](quint64 e, quint64 intent, const QString &reason) {
          send(lm::Message::EditUnchanged, e,
               {{"intent", QVariant::fromValue(intent)}, {"reason", reason}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::pasteResult, &app,
        [&](quint64 e, quint64 intent, bool accepted, const QString &error,
            bool unconfirmed) {
          send(lm::Message::PasteResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"accepted", accepted},
                {"error", error}, {"unconfirmed", unconfirmed}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::initialized, &app,
                     [&](quint64 e) { send(lm::Message::Initialized, e, {}); });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::callback, &app,
        [&](quint64 e, int type, QByteArray payload) {
          send(lm::Message::Callback, e,
               {{"type", type}, {"payload", payload}});
        },
        Qt::QueuedConnection);
    QObject::connect(worker, &lm::LibreOfficeWorker::selectionReady, &app,
                     [&](quint64 e, QString text) {
                       send(lm::Message::SelectionReady, e, {{"text", text}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::clipboardReady, &app,
                     [&](quint64 e, QByteArray plain, QByteArray html) {
                       send(lm::Message::ClipboardReady, e,
                            {{"plain", plain}, {"html", html}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::imageClipboardReady, &app,
                     [&](quint64 epoch, quint64 ticket, const QByteArray &png) {
                       send(lm::Message::ImageClipboardReady, epoch,
                            {{"ticket", QVariant::fromValue(ticket)}, {"png", png}});
                     });
    QObject::connect(worker, &lm::LibreOfficeWorker::imageCutResult, &app,
                     [&](quint64 epoch, quint64 intent, bool cut, bool unconfirmed) {
                       send(lm::Message::ImageCutResult, epoch,
                            {{"intent", QVariant::fromValue(intent)},
                             {"cut", cut}, {"unconfirmed", unconfirmed}});
                     });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::saved, &app,
        [&](quint64 e, quint64 request, bool ok) {
          send(lm::Message::Saved, e,
               {{"request", QVariant::fromValue(request)}, {"ok", ok}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::graphicContext, &app,
        [&](quint64 e, quint64 generation, QString id, QRectF bounds,
            QVariantList handles, int rotation, bool asChar) {
          send(lm::Message::GraphicContext, e,
               {{"generation", QVariant::fromValue(generation)}, {"id", id},
                {"bounds", bounds}, {"handles", handles},
                {"rotation", rotation}, {"asChar", asChar}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::pointerMenuResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation) {
          send(lm::Message::PointerMenuResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"graphicGeneration", QVariant::fromValue(generation)}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::imageWrapRejected, &app,
        [&](quint64 e, quint64 intent, QString reason) {
          send(lm::Message::ImageWrapRejected, e, {{"intent", QVariant::fromValue(intent)}, {"reason", reason}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageWrapResult, &app,
        [&](quint64 e, quint64 intent, QString uno, bool applied,
            bool unchanged, QString error) {
          send(lm::Message::ImageWrapResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"uno", uno},
                {"applied", applied}, {"unchanged", unchanged},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageAnchorResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, QString id,
            QString uno, bool applied, QString error) {
          send(lm::Message::ImageAnchorResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"id", id}, {"uno", uno}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageArrangeResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, QString id,
            QString uno, bool applied, bool unchanged, QString error) {
          send(lm::Message::ImageArrangeResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"id", id}, {"uno", uno}, {"applied", applied},
                {"unchanged", unchanged}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageAlignResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, QString id,
            QString uno, bool applied, bool unchanged, QString error) {
          send(lm::Message::ImageAlignResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"id", id}, {"uno", uno}, {"applied", applied},
                {"unchanged", unchanged}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageReplacementResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, QString id,
            bool replaced, QString error) {
          send(lm::Message::ImageReplacementResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"id", id}, {"replaced", replaced}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::imageResizeResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, QString id,
            QRectF bounds, bool resized, QString error) {
          send(lm::Message::ImageResizeResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)}, {"id", id},
                {"bounds", bounds}, {"resized", resized}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::physicalPageCountChanged, &app,
        [&](quint64 e, int count, int current, QRectF extent) {
          send(lm::Message::PhysicalPageCount, e,
               {{"count", count}, {"current", current}, {"extent", extent}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::visiblePageGeometry, &app,
        [&](quint64 e, quint64 generation, int viewId, int count,
            QString pageStatus, QRectF visible, QVariantList pages,
            QString error) {
          send(lm::Message::VisiblePageGeometry, e,
               {{"generation", QVariant::fromValue(generation)},
                {"viewId", viewId}, {"count", count},
                {"pageStatus", pageStatus}, {"visible", visible},
                {"pages", pages}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::pageNavigationResult, &app,
        [&](quint64 e, quint64 ticket, int page, int count, QRectF caret, QRectF extent, QString error) {
          send(lm::Message::PageNavigationResult, e, {{"ticket", QVariant::fromValue(ticket)},
               {"page", page}, {"count", count}, {"caret", caret}, {"extent", extent}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::literalSearchResult, &app,
        [&](quint64 e, quint64 ticket, bool found, QString selected, QRectF rectangle, QString error) {
          send(lm::Message::LiteralSearchResult, e, {{"ticket", QVariant::fromValue(ticket)},
               {"found", found}, {"selected", selected}, {"rectangle", rectangle}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::literalFindAllResult,
        &app, [&](quint64 e, quint64 ticket, int count, QRectF bounds,
                  QString error, bool rejectedBeforeSearch) {
          send(lm::Message::LiteralFindAllResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"count", count},
                {"bounds", bounds}, {"error", error},
                {"rejectedBeforeSearch", rejectedBeforeSearch}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::literalReplaceResult,
        &app, [&](quint64 e, quint64 intent, quint64 matchTicket,
                  bool replaced, bool foundNext, QString selected,
                  QRectF rectangle, QString error) {
          send(lm::Message::LiteralReplaceResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"matchTicket", QVariant::fromValue(matchTicket)},
                {"replaced", replaced}, {"foundNext", foundNext},
                {"selected", selected}, {"rectangle", rectangle},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::navigationKeyHandled, &app,
        [&](quint64 e, quint64 ticket) {
          send(lm::Message::NavigationKeyHandled, e, {{"ticket", QVariant::fromValue(ticket)}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableStructureRejected, &app,
        [&](quint64 e, quint64 intent, const QString &reason) {
          send(lm::Message::TableStructureRejected, e, {{"intent", QVariant::fromValue(intent)}, {"reason", reason}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::splitTableCellResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation, int amount,
                  bool horizontal, bool proportional, bool applied,
                  const QString &error) {
          send(lm::Message::SplitTableCellResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"amount", amount}, {"horizontal", horizontal},
                {"proportional", proportional}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableBorderResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &preset, bool applied,
                  const QString &error) {
          send(lm::Message::SetTableBorderResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"preset", preset}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(worker,
        &lm::LibreOfficeWorker::tableCellBackgroundResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &color, bool applied, const QString &error) {
          send(lm::Message::SetTableCellBackgroundResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"color", color}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableCellVerticalAlignmentResult,
        &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &alignment, bool applied, const QString &error) {
          send(lm::Message::SetTableCellVerticalAlignmentResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"alignment", alignment}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableToTextResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &delimiter, bool converted, bool mutationStarted,
            const QString &error) {
          send(lm::Message::TableToTextResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"delimiter", delimiter}, {"converted", converted},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::splitTableResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, int mode,
            bool applied, bool mutationStarted, const QString &error) {
          send(lm::Message::SplitTableResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"mode", mode}, {"applied", applied},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableDistributeRowsResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, bool applied,
            bool unchanged, bool mutationStarted, const QString &error) {
          send(lm::Message::TableDistributeRowsResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"applied", applied}, {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::textSelectionIdentityResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QByteArray &sha256, int utf8Bytes, const QString &error) {
          send(lm::Message::TextSelectionIdentityResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"sha256", sha256}, {"utf8Bytes", utf8Bytes},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::textToTableResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, bool converted,
            bool unchanged, bool mutationStarted, const QString &error) {
          send(lm::Message::TextToTableResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"converted", converted}, {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::sortSelectionIdentityResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QString &mode, const QByteArray &sha256, int utf8Bytes,
            const QString &error) {
          send(lm::Message::SortSelectionIdentityResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"mode", mode}, {"sha256", sha256},
                {"utf8Bytes", utf8Bytes}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::sortSelectionResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &mode, bool descending, bool sorted,
            bool unchanged, bool mutationStarted, const QString &error) {
          send(lm::Message::SortSelectionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"mode", mode}, {"descending", descending},
                {"sorted", sorted}, {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::wordCountResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::WordCountResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::wordCountLiveResult, &app,
        [&](quint64 e, quint64 ticket, const QVariantMap &data,
            const QString &error) {
          send(lm::Message::WordCountLiveResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"data", data},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::spellingDialogResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::SpellingDialogResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::spellingSuggestionResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool changed, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::SpellingSuggestionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"changed", changed},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::thesaurusDialogResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::ThesaurusDialogResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::thesaurusAlternativeResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool changed, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::ThesaurusAlternativeResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"changed", changed},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::documentPropertiesResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::DocumentPropertiesResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::documentPropertiesUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool updated, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::DocumentPropertiesUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"updated", updated},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphIndentsResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::ParagraphIndentsResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphIndentsUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool updated, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::ParagraphIndentsUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"updated", updated},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableLayoutResult, &app,
        [&](quint64 epoch, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::TableLayoutResult, epoch,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableLayoutUpdateResult, &app,
        [&](quint64 epoch, quint64 intent, quint64 generation,
            const QVariantMap &data, bool updated, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::TableLayoutUpdateResult, epoch,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"updated", updated},
                {"unchanged", unchanged}, {"mutationStarted", mutationStarted},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::pageColumnsResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::PageColumnsResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::pageColumnsUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool updated, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::PageColumnsUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"updated", updated},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::characterFormatResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, bool mutationObserved,
            const QString &error) {
          send(lm::Message::CharacterFormatResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success},
                {"mutationObserved", mutationObserved}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::characterSelectionStateResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation,
            const QVariantMap &data, bool success, const QString &error) {
          send(lm::Message::CharacterSelectionStateResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"success", success}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::characterFormatUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QVariantMap &data, bool updated, bool unchanged,
            bool mutationStarted, const QString &error) {
          send(lm::Message::CharacterFormatUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"data", data}, {"updated", updated},
                {"unchanged", unchanged},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::currentFieldUpdateResult, &app,
        [&](quint64 e, quint64 ticket, quint64 generation, bool updated,
            bool unchanged, const QString &error) {
          send(lm::Message::CurrentFieldUpdateResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"generation", QVariant::fromValue(generation)},
                {"updated", updated}, {"unchanged", unchanged},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableSelectionResult, &app,
        [&](quint64 e, quint64 ticket, bool selected, const QString &error) {
          send(lm::Message::TableSelectionResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"selected", selected},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::bookmarkInsertionResult, &app,
        [&](quint64 e, quint64 intent, const QString &name, bool inserted,
            const QString &error) {
          send(lm::Message::BookmarkInsertionResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"name", name},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::bookmarkCatalogue, &app,
        [&](quint64 e, quint64 generation, const QStringList &names,
            const QString &error) {
          send(lm::Message::BookmarkCatalogue, e,
               {{"generation", QVariant::fromValue(generation)},
                {"names", names}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::undoRedoHistory, &app,
        [&](quint64 e, quint64 generation, const QStringList &undo,
            const QStringList &redo, const QString &error, quint64 afterInput) {
          send(lm::Message::UndoRedoHistory, e,
               {{"generation", QVariant::fromValue(generation)},
                {"afterInput", QVariant::fromValue(afterInput)},
                {"undo", undo}, {"redo", redo}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::bookmarkNavigationResult,
        &app, [&](quint64 e, quint64 ticket, const QString &name,
                  quint64 generation, const QString &confirmation,
                  int physicalPage, const QRectF &caret,
                  const QString &error) {
          send(lm::Message::BookmarkNavigationResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"name", name},
                {"generation", QVariant::fromValue(generation)},
                {"confirmation", confirmation},
                {"physicalPage", physicalPage}, {"caret", caret},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::bookmarkDeletionResult,
        &app, [&](quint64 e, quint64 intent, const QString &name,
                  quint64 generation, bool deleted, bool mutationStarted,
                  const QString &error) {
          send(lm::Message::BookmarkDeletionResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"name", name},
                {"generation", QVariant::fromValue(generation)},
                {"deleted", deleted}, {"mutationStarted", mutationStarted},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::sectionInsertionResult,
        &app, [&](quint64 e, quint64 intent, const QString &requestedName,
                  const QString &actualName, bool inserted,
                  const QString &error) {
          send(lm::Message::SectionInsertionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"requestedName", requestedName},
                {"actualName", actualName}, {"inserted", inserted},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::sectionRenameResult,
        &app, [&](quint64 e, quint64 intent, const QString &previousName,
                  const QString &requestedName, bool renamed,
                  const QString &error) {
          send(lm::Message::SectionRenameResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"previousName", previousName},
                {"requestedName", requestedName}, {"renamed", renamed},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::sectionRemovalResult,
        &app, [&](quint64 e, quint64 intent, const QString &previousName,
                  bool removed, bool mutationStarted, const QString &error) {
          send(lm::Message::SectionRemovalResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"previousName", previousName}, {"removed", removed},
                {"mutationStarted", mutationStarted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::hyperlinkInsertionResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &text, const QString &url, bool inserted,
                  const QString &error) {
          send(lm::Message::HyperlinkInsertionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"displayText", text}, {"url", url},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::textCaseResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &uno, bool applied, const QString &error) {
          send(lm::Message::TextCaseResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"uno", uno}, {"applied", applied}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableOfContentsUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, bool updated,
            const QString &error) {
          send(lm::Message::TableOfContentsUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"updated", updated},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::fieldsUpdateResult, &app,
        [&](quint64 e, quint64 intent, bool refreshed,
            const QString &error) {
          send(lm::Message::FieldsUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"refreshed", refreshed}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableOfContentsRemovalResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation, bool removed,
            const QString &error) {
          send(lm::Message::TableOfContentsRemovalResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"removed", removed},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tableOfContentsEditResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &title, bool edited, const QString &error) {
          send(lm::Message::TableOfContentsEditResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"title", title}, {"edited", edited}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::listActionResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &uno, bool applied, const QString &error) {
          send(lm::Message::ListActionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"uno", uno}, {"applied", applied}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::listStructureResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &uno, bool applied, bool unchanged,
            const QString &error) {
          send(lm::Message::ListStructureResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"uno", uno}, {"applied", applied},
                {"unchanged", unchanged}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphStyleUpdateResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &styleName, bool applied, const QString &error) {
          send(lm::Message::ParagraphStyleUpdateResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"styleName", styleName}, {"applied", applied},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphStyleCreationResult, &app,
        [&](quint64 e, quint64 intent, quint64 generation,
            const QString &styleName, bool created,
            const QStringList &paragraphStyles, const QString &error) {
          send(lm::Message::ParagraphStyleCreationResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"styleName", styleName}, {"created", created},
                {"paragraphStyles", paragraphStyles}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphStyleDeletionResult, &app,
        [&](quint64 e, quint64 intent, quint64 catalogueGeneration,
            const QString &styleName, bool deleted,
            const QStringList &paragraphStyles, const QString &error) {
          send(lm::Message::ParagraphStyleDeletionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"catalogueGeneration",
                 QVariant::fromValue(catalogueGeneration)},
                {"styleName", styleName}, {"deleted", deleted},
                {"paragraphStyles", paragraphStyles}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::paragraphStyleCatalogueChanged, &app,
        [&](quint64 e, const QStringList &paragraphStyles,
            const QString &error) {
          send(lm::Message::ParagraphStyleCatalogue, e,
               {{"paragraphStyles", paragraphStyles}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::languageSelectionResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &scope, const QString &language, bool applied,
                  const QString &error) {
          send(lm::Message::LanguageSelectionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"scope", scope}, {"language", language},
                {"applied", applied}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::specialCharacterResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &symbols, const QString &fontName,
                  bool inserted, const QString &error) {
          send(lm::Message::SpecialCharacterResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"symbols", symbols}, {"fontName", fontName},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableOfContentsResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  bool inserted, const QString &error) {
          send(lm::Message::TableOfContentsResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableCaptionResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  quint64 tableGeneration, const QString &caption,
                  bool inserted, const QString &error) {
          send(lm::Message::TableCaptionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"tableGeneration", QVariant::fromValue(tableGeneration)},
                {"caption", caption}, {"inserted", inserted},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::indexEntryResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &selectedText, bool inserted,
                  const QString &error) {
          send(lm::Message::IndexEntryResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"selectedText", selectedText}, {"inserted", inserted},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::imageCaptionResult,
        &app, [&](quint64 e, quint64 intent, quint64 graphicGeneration,
                  const QString &graphicId, const QString &caption,
                  bool inserted, const QString &error) {
          send(lm::Message::ImageCaptionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"graphicGeneration", QVariant::fromValue(graphicGeneration)},
                {"graphicId", graphicId}, {"caption", caption},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::formulaObjectResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  bool inserted, const QString &error) {
          send(lm::Message::FormulaObjectResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::referenceInsertionResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &target, bool inserted, const QString &error) {
          send(lm::Message::ReferenceInsertionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"target", target}, {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::commentInsertionResult,
        &app, [&](quint64 e, quint64 intent, quint64 generation,
                  const QString &text, const QString &author, bool inserted,
                  const QString &error) {
          send(lm::Message::CommentInsertionResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"generation", QVariant::fromValue(generation)},
                {"commentText", text}, {"author", author},
                {"inserted", inserted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::commentCatalogue, &app,
        [&](quint64 e, quint64 generation, const QVariantList &comments,
            const QString &error) {
          send(lm::Message::CommentCatalogue, e,
               {{"generation", QVariant::fromValue(generation)},
                {"comments", comments}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::commentNavigationResult,
        &app, [&](quint64 e, quint64 ticket, const QString &id,
                  quint64 generation, const QRectF &target,
                  const QString &error) {
          send(lm::Message::CommentNavigationResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"id", id},
                {"generation", QVariant::fromValue(generation)},
                {"target", target}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::commentDeletionResult,
        &app, [&](quint64 e, quint64 intent, const QString &id,
                  quint64 generation, bool deleted, const QString &error) {
          send(lm::Message::CommentDeletionResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"id", id},
                {"generation", QVariant::fromValue(generation)},
                {"deleted", deleted}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::redlineCatalogue, &app,
        [&](quint64 e, quint64 generation, const QVariantList &redlines,
            const QString &error) {
          send(lm::Message::RedlineCatalogue, e,
               {{"generation", QVariant::fromValue(generation)},
                {"redlines", redlines}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::redlineNavigationResult,
        &app, [&](quint64 e, quint64 ticket, const QString &id,
                  quint64 generation, const QRectF &target,
                  const QString &error) {
          send(lm::Message::RedlineNavigationResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"id", id},
                {"generation", QVariant::fromValue(generation)},
                {"target", target}, {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::redlineDecisionResult,
        &app, [&](quint64 e, quint64 intent, const QString &id,
                  quint64 generation, lm::RedlineDecisionAction action,
                  bool decided, const QString &error, const QString &nextId,
                  const QRectF &nextTarget) {
          send(lm::Message::RedlineDecisionResult, e,
               {{"intent", QVariant::fromValue(intent)}, {"id", id},
                {"generation", QVariant::fromValue(generation)},
                {"action", int(action)},
                {"accept", action == lm::RedlineDecisionAction::Accept},
                {"decided", decided}, {"error", error},
                {"nextId", nextId}, {"nextTarget", nextTarget}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::trackedChangesVisibilityResult, &app,
        [&](quint64 e, quint64 ticket, bool visible, const QString &error) {
          send(lm::Message::TrackedChangesVisibilityResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"visible", visible}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::formattingMarksResult, &app,
        [&](quint64 e, quint64 ticket, bool visible, const QString &error) {
          send(lm::Message::FormattingMarksResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"visible", visible}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::viewLayoutResult, &app,
        [&](quint64 e, quint64 ticket, const QString &mode,
            const QSize &documentSize, const QString &error) {
          send(lm::Message::ViewLayoutResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"mode", mode},
                {"documentSize", documentSize}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::selectionModeResult, &app,
        [&](quint64 e, quint64 ticket, int mode, const QString &error) {
          send(lm::Message::SelectionModeResult, e,
               {{"ticket", QVariant::fromValue(ticket)}, {"mode", mode},
                {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::spellOnlineResult, &app,
        [&](quint64 e, quint64 ticket, bool enabled, const QString &error) {
          send(lm::Message::SpellOnlineResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"enabled", enabled}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::onlineAutoFormatResult, &app,
        [&](quint64 e, quint64 ticket, bool enabled, const QString &error) {
          send(lm::Message::OnlineAutoFormatResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"enabled", enabled}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::formatPaintbrushStateResult, &app,
        [&](quint64 e, quint64 ticket, bool active, const QString &error) {
          send(lm::Message::FormatPaintbrushStateResult, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"active", active}, {"error", error}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::formatPaintbrushApplyResult, &app,
        [&](quint64 e, quint64 intent, bool applied, bool unchanged,
            const QString &error) {
          send(lm::Message::FormatPaintbrushApplyResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"applied", applied}, {"unchanged", unchanged},
                {"error", error}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::tableInsertionRejected, &app,
        [&](quint64 e, const QString &reason) {
          send(lm::Message::TableInsertionRejected, e, {{"reason", reason}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::imageInsertionRejected, &app,
        [&](quint64 e, const QString &reason) {
          send(lm::Message::ImageInsertionRejected, e, {{"reason", reason}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::documentInsertionResult,
        &app, [&](quint64 e, quint64 intent, const QString &sourceName,
                  bool inserted, const QString &errorCode) {
          send(lm::Message::InsertDocumentResult, e,
               {{"intent", QVariant::fromValue(intent)},
                {"sourceName", sourceName}, {"inserted", inserted},
                {"errorCode", errorCode}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::exportedPdf, &app,
        [&](quint64 e, quint64 request, bool ok) {
          send(lm::Message::ExportedPdf, e,
               {{"request", QVariant::fromValue(request)}, {"ok", ok}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::exportedEpub, &app,
        [&](quint64 e, quint64 request, bool ok) {
          send(lm::Message::ExportedEpub, e,
               {{"request", QVariant::fromValue(request)}, {"ok", ok}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::exportedHtml, &app,
        [&](quint64 e, quint64 request, bool ok) {
          send(lm::Message::ExportedHtml, e,
               {{"request", QVariant::fromValue(request)}, {"ok", ok}});
        });
    QObject::connect(worker, &lm::LibreOfficeWorker::savedCopy, &app,
        [&](quint64 e, quint64 request, bool ok) {
          send(lm::Message::SavedCopy, e,
               {{"request", QVariant::fromValue(request)}, {"ok", ok}});
        });
    QObject::connect(
        worker, &lm::LibreOfficeWorker::tiles, &app,
        [&](quint64 e, quint64 ticket, quint64 revision, lm::TileBatch batch,
            double ms) {
          QVariantList tiles;
          for (const auto &t : batch)
            tiles.append(QVariantMap{
                {"key", t.key},
                {"size", t.image.size()},
                {"bytes",
                 QByteArray(reinterpret_cast<const char *>(t.image.constBits()),
                            t.image.sizeInBytes())}});
          send(lm::Message::Tiles, e,
               {{"ticket", QVariant::fromValue(ticket)},
                {"revision", QVariant::fromValue(revision)},
                {"tiles", tiles},
                {"ms", ms}});
        });
    QObject::connect(&channel, &lm::EngineChannel::protocolError, &app,
                     [&] { app.exit(2); });
    QObject::connect(&socket, &QLocalSocket::disconnected, &app,
                     [&] { app.exit(3); });
    QObject::connect(
        &channel, &lm::EngineChannel::received, &app,
        [&](lm::Message type, QVariantMap data) {
          if (type == lm::Message::CancelPaint) {
            latest->store(data.value("ticket").toULongLong());
            return;
          }
          if (type == lm::Message::Paint)
            latest->store(data.value("ticket").toULongLong());
          if (type == lm::Message::Close || type == lm::Message::Shutdown)
            ++*latest;
          if (type == lm::Message::Shutdown) {
            QMetaObject::invokeMethod(
                worker,
                [worker] { worker->enqueue([worker] { worker->shutdown(); }); },
                Qt::BlockingQueuedConnection);
            return;
          }
          if (pendingOperations->fetch_add(1) >= 128) {
            send(lm::Message::Failed, data.value("epoch").toULongLong(),
                 {{"error", "Helper receive operation queue exceeds limit"}});
            app.exit(2);
            return;
          }
          QMetaObject::invokeMethod(worker, [worker, type, data, &app, &send,
                                             pendingOperations] {
            worker->enqueue([worker, type, data, &app, &send,
                             pendingOperations] {
              struct Completion {
                std::shared_ptr<std::atomic<int>> count;
                ~Completion() { --*count; }
              } completion{pendingOperations};
              using lm::Message;
              const auto e = data.value("epoch").toULongLong();
              switch (type) {
              case Message::Open:
                worker->open(data.value("path").toString(), e,
                             data.value("createWriter").toBool());
                break;
              case Message::Close:
                worker->closeAfterEmbeddedEditor([&send, e] {
                  send(Message::Closed, e, {});
                });
                break;
              case Message::Paint: {
                QList<lm::TileRequest> requests;
                for (auto v : data.value("requests").toList()) {
                  auto t = v.toMap();
                  requests.append({t.value("key").toString(),
                                   t.value("twips").toRect(),
                                   t.value("pixels").toSize()});
                }
                worker->paint(requests, e, data.value("ticket").toULongLong(),
                              data.value("revision").toULongLong());
                break;
              }
              case Message::Command:
                worker->command(data.value("uno").toString(),
                                data.value("args").toByteArray(),
                                data.value("intent").toULongLong(),
                                data.value("validatedPageBreak").toBool(),
                                data.value("validatedAutomaticContent").toBool(),
                                data.value("text").toString(),
                                data.value("cursor", -1).toInt(),
                                data.value("validatedFieldsUpdate").toBool(),
                                data.value("anchor", -1).toInt(),
                                data.value("generation").toULongLong(),
                                data.value("validatedPlainTextContentControl")
                                    .toBool());
                break;
              case Message::GoToPage:
                worker->goToPage(data.value("page").toInt(), data.value("text").toString(),
                    data.value("cursor", -1).toInt(), data.value("caret").toRectF(), e, data.value("ticket").toULongLong(), data.value("anchor", -1).toInt());
                break;
              case Message::LiteralSearch: {
                const auto diacritics = data.value("matchDiacritics");
                const auto regularExpression = data.value("regularExpression");
                if (data.contains("matchDiacritics") &&
                    diacritics.typeId() != QMetaType::Bool) {
                  send(Message::LiteralSearchResult, e,
                       {{"ticket", data.value("ticket")}, {"found", false},
                        {"error", "Find rejected an invalid diacritic option"}});
                  break;
                }
                if (data.contains("regularExpression") &&
                    regularExpression.typeId() != QMetaType::Bool) {
                  send(Message::LiteralSearchResult, e,
                       {{"ticket", data.value("ticket")}, {"found", false},
                        {"error", "Find rejected an invalid regular expression option"}});
                  break;
                }
                worker->findLiteral(data.value("text").toString(), data.value("backward").toBool(),
                                    data.value("matchCase").toBool(), e, data.value("ticket").toULongLong(),
                                    data.value("wholeWords").toBool(), diacritics.toBool(),
                                    regularExpression.toBool());
                break;
              }
              case Message::LiteralFindAll: {
                const auto raw = data.value("selectionScope");
                const auto ticket = data.value("ticket").toULongLong();
                const auto diacritics = data.value("matchDiacritics");
                const auto regularExpression = data.value("regularExpression");
                if (data.contains("matchDiacritics") &&
                    diacritics.typeId() != QMetaType::Bool) {
                  send(Message::LiteralFindAllResult, e,
                       {{"ticket", ticket}, {"count", 0},
                        {"error", "Find All rejected an invalid diacritic option"}});
                  break;
                }
                if (data.contains("regularExpression") &&
                    regularExpression.typeId() != QMetaType::Bool) {
                  send(Message::LiteralFindAllResult, e,
                       {{"ticket", ticket}, {"count", 0},
                        {"error", "Find All rejected an invalid regular expression option"}});
                  break;
                }
                std::optional<lm::LiteralSearchRange> range;
                if (data.contains("selectionScope")) {
                  const auto scope = raw.toMap();
                  const auto paragraph = scope.value("paragraph");
                  const auto cursor = scope.value("cursor");
                  const auto anchor = scope.value("anchor");
                  const auto caret = scope.value("caret");
                  if (raw.typeId() != QMetaType::QVariantMap ||
                      paragraph.typeId() != QMetaType::QString ||
                      cursor.typeId() != QMetaType::Int || anchor.typeId() != QMetaType::Int ||
                      caret.typeId() != QMetaType::QRectF) {
                    send(Message::LiteralFindAllResult, e,
                         {{"ticket", ticket}, {"count", 0}, {"bounds", QRectF()},
                          {"error", "Find All rejected an invalid selection scope"}});
                    break;
                  }
                  range = lm::LiteralSearchRange{paragraph.toString(), cursor.toInt(),
                                                 anchor.toInt(), caret.toRectF()};
                }
                worker->findAllLiteral(data.value("text").toString(),
                    data.value("matchCase").toBool(), e, ticket,
                    data.value("wholeWords").toBool(), range, diacritics.toBool(),
                    regularExpression.toBool());
                break;
              }
              case Message::LiteralReplace: {
                const auto wholeWords = data.value("wholeWords");
                const auto diacritics = data.value("matchDiacritics");
                const auto selectionOnly = data.value("selectionOnly");
                const auto regularExpression = data.value("regularExpression");
                const bool replaceAll = data.value("all").toBool();
                if ((wholeWords.isValid() && wholeWords.typeId() != QMetaType::Bool) ||
                    (data.contains("matchDiacritics") &&
                     diacritics.typeId() != QMetaType::Bool) ||
                    (data.contains("regularExpression") &&
                     regularExpression.typeId() != QMetaType::Bool) ||
                    (selectionOnly.isValid() &&
                     (selectionOnly.typeId() != QMetaType::Bool ||
                      (selectionOnly.toBool() && !replaceAll))) ||
                    (regularExpression.toBool() && wholeWords.toBool())) {
                  const auto intent = data.value("intent").toULongLong();
                  const auto matchTicket = data.value("matchTicket").toULongLong();
                  const auto error = QStringLiteral("Literal replacement rejected before mutation");
                  send(Message::EditUnchanged, e, {{"intent", intent}, {"reason", error}});
                  send(Message::LiteralReplaceResult, e,
                       {{"intent", intent}, {"matchTicket", matchTicket},
                        {"replaced", false}, {"foundNext", false}, {"error", error}});
                  break;
                }
                if (replaceAll)
                  worker->replaceAllLiteral(
                      data.value("text").toString(),
                      data.value("replacement").toString(),
                      data.value("matchCase").toBool(),
                      data.value("expectedText").toString(),
                      data.value("cursor").toInt(),
                      data.value("anchor").toInt(),
                      data.value("generation").toULongLong(), e,
                      data.value("intent").toULongLong(), wholeWords.toBool(),
                      selectionOnly.toBool(), data.value("scopeCaret").toRectF(),
                      diacritics.toBool(), regularExpression.toBool());
                else
                  worker->replaceCurrentLiteral(
                      data.value("text").toString(),
                      data.value("replacement").toString(),
                      data.value("backward").toBool(),
                      data.value("matchCase").toBool(),
                      data.value("expectedText").toString(),
                      data.value("cursor").toInt(), data.value("anchor").toInt(),
                      data.value("expectedSelection").toString(), e,
                      data.value("intent").toULongLong(),
                      data.value("matchTicket").toULongLong(),
                      wholeWords.toBool(), diacritics.toBool(),
                      regularExpression.toBool());
                break;
              }
              case Message::Key:
                worker->key(data.value("type").toInt(),
                            data.value("character").toInt(),
                            data.value("code").toInt(),
                            data.value("intent").toULongLong(),
                            data.value("navigationTicket").toULongLong(), e);
                break;
              case Message::Mouse:
                worker->mouse(data.value("type").toInt(),
                              data.value("x").toInt(), data.value("y").toInt(),
                              data.value("count").toInt(),
                              data.value("buttons").toInt(),
                              data.value("modifiers").toInt(),
                              data.value("formatPaintbrushIntent").toULongLong());
                break;
              case Message::RequestPointerMenu:
                worker->requestPointerMenu(data.value("position").toPoint(), e,
                                           data.value("ticket").toULongLong());
                break;
              case Message::Composition:
                worker->composition(data.value("type").toInt(),
                                    data.value("text").toString());
                break;
              case Message::Paste: {
                const auto mime = data.value("mime").toByteArray();
                const auto bytes = data.value("bytes").toByteArray();
                const auto intent = data.value("intent").toULongLong();
                if (mime == "image/png")
                  worker->pasteImage(bytes, data.value("paragraph").toString(),
                                     data.value("cursor", -1).toInt(),
                                     data.value("caret").toRectF(), e, intent,
                                     data.value("useWriterDefaultAnchor").toBool());
                else
                  worker->paste(bytes, mime, intent);
                break;
              }
              case Message::Copy:
                worker->copy(data.value("cut").toBool(),
                             data.value("intent").toULongLong());
                break;
              case Message::CopyImage:
                worker->copyImage(data.value("id").toString(),
                                  data.value("generation").toULongLong(), e,
                                  data.value("ticket").toULongLong());
                break;
              case Message::CutImage:
                worker->cutImage(data.value("id").toString(),
                                 data.value("generation").toULongLong(), e,
                                 data.value("intent").toULongLong());
                break;
              case Message::Selection:
                worker->selection();
                break;
              case Message::Save:
                worker->save(data.value("path").toString(),
                             data.value("request").toULongLong());
                break;
              case Message::ImageWrap:
                worker->imageWrap(data.value("uno").toString(), data.value("id").toString(),
                                  data.value("generation").toULongLong(), e, data.value("intent").toULongLong());
                break;
              case Message::ImageAnchor:
                worker->imageAnchor(
                    data.value("uno").toString(), data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ImageArrange:
                worker->imageArrange(
                    data.value("uno").toString(), data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ImageAlign:
                worker->imageAlign(
                    data.value("uno").toString(), data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ResizeImage:
                worker->resizeImage(
                    data.value("id").toString(),
                    data.value("generation").toULongLong(),
                    data.value("handle").toInt(),
                    data.value("start").toPoint(), data.value("end").toPoint(),
                    e, data.value("intent").toULongLong());
                break;
              case Message::ReplaceImage:
                worker->replaceImage(
                    data.value("path").toString(), data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::TableStructure:
                worker->tableStructure(data.value("uno").toString(), data.value("text").toString(),
                                       data.value("cursor").toInt(), e, data.value("intent").toULongLong());
                break;
              case Message::SplitTableCell:
                worker->splitTableCell(
                    data.value("amount").toInt(),
                    data.value("horizontal").toBool(),
                    data.value("proportional").toBool(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::SetTableBorder:
                worker->setTableBorder(
                    data.value("preset").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::SetTableCellBackground:
                worker->setTableCellBackground(
                    data.value("color").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::SetTableCellVerticalAlignment:
                worker->setTableCellVerticalAlignment(
                    data.value("alignment").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ConvertTableToText:
                worker->convertTableToText(
                    data.value("delimiter").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::SplitTable:
                worker->splitTable(
                    data.value("mode").metaType() == QMetaType::fromType<int>()
                        ? data.value("mode").toInt()
                        : 0,
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::DistributeTableRows:
                worker->distributeTableRows(
                    data.value("text").metaType() == QMetaType::fromType<QString>()
                        ? data.value("text").toString()
                        : QString(),
                    data.value("cursor").metaType() == QMetaType::fromType<int>()
                        ? data.value("cursor").toInt()
                        : -1,
                    data.value("row").metaType() == QMetaType::fromType<int>()
                        ? data.value("row").toInt()
                        : -1,
                    data.value("column").metaType() == QMetaType::fromType<int>()
                        ? data.value("column").toInt()
                        : -1,
                    data.value("rows").metaType() == QMetaType::fromType<int>()
                        ? data.value("rows").toInt()
                        : 0,
                    data.value("columns").metaType() == QMetaType::fromType<int>()
                        ? data.value("columns").toInt()
                        : 0,
                    data.value("generation").metaType() ==
                            QMetaType::fromType<quint64>()
                        ? data.value("generation").toULongLong()
                        : 0,
                    e,
                    data.value("intent").metaType() ==
                            QMetaType::fromType<quint64>()
                        ? data.value("intent").toULongLong()
                        : 0);
                break;
              case Message::CaptureTextSelectionIdentity:
                worker->captureTextSelectionIdentity(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::ConvertTextToTable:
                worker->convertTextToTable(
                    data.value("sha256").toByteArray(),
                    data.value("utf8Bytes").toInt(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::CaptureSortSelectionIdentity:
                worker->captureSortSelectionIdentity(
                    data.value("mode").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(),
                    data.value("tableGeneration").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SortSelection:
                worker->sortSelection(
                    data.value("mode").toString(),
                    data.value("descending").toBool(),
                    data.value("sha256").toByteArray(),
                    data.value("utf8Bytes").toInt(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(), data.value("row").toInt(),
                    data.value("column").toInt(), data.value("rows").toInt(),
                    data.value("columns").toInt(),
                    data.value("generation").toULongLong(),
                    data.value("tableGeneration").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestWordCount:
                worker->requestWordCount(
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong(),
                    data.value("live").metaType() == QMetaType::fromType<bool>() &&
                        data.value("live").toBool());
                break;
              case Message::CloseLiveWordCount:
                if (data.value("ticket").metaType() ==
                    QMetaType::fromType<quint64>())
                  worker->closeLiveWordCount(e, data.value("ticket").toULongLong());
                break;
              case Message::RequestSpellingDialog:
                worker->requestSpellingDialog(
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::ApplySpellingSuggestion:
                worker->applySpellingSuggestion(
                    data.value("identity").toByteArray(),
                    data.value("suggestion").toString(),
                    data.value("suggestionIndex").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestThesaurusDialog:
                worker->requestThesaurusDialog(
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::ApplyThesaurusAlternative:
                worker->applyThesaurusAlternative(
                    data.value("identity").toByteArray(),
                    data.value("alternative").toString(),
                    data.value("nativeRow").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestDocumentProperties:
                worker->requestDocumentProperties(
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::UpdateDocumentProperties:
                worker->updateDocumentProperties(
                    data.value("expected").toMap(), data.value("values").toMap(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestParagraphIndents:
                worker->requestParagraphIndents(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::UpdateParagraphIndents:
                worker->updateParagraphIndents(
                    data.value("expected").toMap(), data.value("target").toMap(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestTableLayout: {
                const auto cell = lm::TableLayoutCellContext::fromPayload(
                    data.value("cell").toMap());
                const auto ticket = data.value("ticket");
                if (cell && ticket.metaType().id() == QMetaType::ULongLong)
                  worker->requestTableLayout(*cell, e, ticket.toULongLong());
                break;
              }
              case Message::UpdateTableLayout: {
                const auto cell = lm::TableLayoutCellContext::fromPayload(
                    data.value("cell").toMap());
                const auto snapshot = lm::TableLayoutSnapshot::fromPayload(
                    data.value("expected").toMap());
                const auto intent = data.value("intent");
                const auto alignment = data.value("alignment");
                const auto width = data.value("widthHundredths");
                const auto column = data.value("column");
                if (cell && snapshot && intent.metaType().id() == QMetaType::ULongLong &&
                    alignment.metaType().id() == QMetaType::Int &&
                    width.metaType().id() == QMetaType::Int &&
                    column.metaType().id() == QMetaType::Int)
                  worker->updateTableLayout(*cell, *snapshot,
                      static_cast<lm::TableHorizontalAlignment>(alignment.toInt()),
                      width.toInt(), column.toInt(), e, intent.toULongLong());
                break;
              }
              case Message::RequestPageColumns:
                worker->requestPageColumns(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::UpdatePageColumns:
                worker->updatePageColumns(
                    data.value("expected").toMap(), data.value("count").toInt(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RequestCharacterFormat:
                worker->requestCharacterFormat(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::RequestCharacterSelectionState:
                worker->requestCharacterSelectionState(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::UpdateCharacterFormat:
                worker->updateCharacterFormat(
                    data.value("expected").toMap(), data.value("target").toMap(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::UpdateCurrentField:
                worker->updateCurrentField(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SelectTable:
                worker->selectTable(data.value("uno").toString(), data.value("text").toString(), data.value("cursor").toInt(),
                                    data.value("row").toInt(), data.value("column").toInt(),
                                    data.value("rows").toInt(), data.value("columns").toInt(),
                                    data.value("generation").toULongLong(), e,
                                    data.value("ticket").toULongLong());
                break;
              case Message::InsertTable:
                worker->insertTable(data.value("rows").toInt(), data.value("columns").toInt(),
                                    data.value("text").toString(), data.value("cursor").toInt(),
                                    e, data.value("intent").toULongLong(),
                                    data.value("heading").toBool(),
                                    data.value("dontSplit").toBool());
                break;
              case Message::InsertBookmark:
                worker->insertBookmark(data.value("name").toString(),
                                       data.value("text").toString(),
                                       data.value("cursor").toInt(), e,
                                       data.value("intent").toULongLong());
                break;
              case Message::GoToBookmark:
                worker->goToBookmark(
                    data.value("name").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::DeleteBookmark:
                worker->deleteBookmark(
                    data.value("name").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertSection:
                worker->insertSection(data.value("name").toString(),
                                      data.value("text").toString(),
                                      data.value("cursor").toInt(), e,
                                      data.value("intent").toULongLong());
                break;
              case Message::RenameOnlySection:
                worker->renameOnlySection(data.value("name").toString(), e,
                                          data.value("intent").toULongLong());
                break;
              case Message::RemoveOnlySection:
                worker->removeOnlySection(e,
                                          data.value("intent").toULongLong());
                break;
              case Message::InsertHyperlink:
                worker->insertHyperlink(
                    data.value("displayText").toString(),
                    data.value("url").toString(), data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ChangeTextCase:
                worker->changeTextCase(
                    data.value("uno").toString(), data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::UpdateTableOfContents:
                worker->updateTableOfContents(
                    data.value("text").toString(),
                    data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::RemoveTableOfContents:
                worker->removeTableOfContents(
                    data.value("text").toString(),
                    data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::EditTableOfContents:
                worker->editTableOfContents(
                    data.value("title").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ApplyListAction:
                worker->applyListAction(
                    data.value("uno").toString(), data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::ApplyListStructure:
                worker->applyListStructure(
                    data.value("uno").toString(), data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::UpdateParagraphStyle:
                worker->updateParagraphStyle(
                    data.value("styleName").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::CreateParagraphStyle:
                worker->createParagraphStyle(
                    data.value("styleName").toString(),
                    data.value("text").toString(),
                    data.value("cursor").toInt(), data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::DeleteParagraphStyle:
                worker->deleteParagraphStyle(
                    data.value("styleName").toString(),
                    data.value("catalogueGeneration").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::SetLanguage:
                worker->setLanguage(
                    data.value("scope").toString(),
                    data.value("language").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertSpecialCharacter:
                worker->insertSpecialCharacter(
                    data.value("symbols").toString(),
                    data.value("fontName").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertTableOfContents:
                worker->insertTableOfContents(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertTableCaption:
                worker->insertTableCaption(
                    data.value("caption").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("row").toInt(), data.value("column").toInt(),
                    data.value("rows").toInt(), data.value("columns").toInt(),
                    data.value("generation").toULongLong(),
                    data.value("tableGeneration").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertIndexEntry:
                worker->insertIndexEntry(
                    data.value("selectedText").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertImageCaption:
                worker->insertImageCaption(
                    data.value("caption").toString(),
                    data.value("graphicId").toString(),
                    data.value("graphicGeneration").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertFormulaObject:
                worker->insertFormulaObject(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertReference:
                worker->insertReference(
                    data.value("target").toString(), data.value("text").toString(),
                    data.value("cursor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::InsertComment:
                worker->insertComment(
                    data.value("commentText").toString(),
                    data.value("author").toString(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("anchor").toInt(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::GoToComment:
                worker->goToComment(
                    data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::DeleteComment:
                worker->deleteComment(
                    data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("intent").toULongLong());
                break;
              case Message::GoToRedline:
                worker->goToRedline(
                    data.value("id").toString(),
                    data.value("generation").toULongLong(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::DecideRedline: {
                bool actionOk = false;
                const int actionInt = data.contains("action")
                    ? data.value("action").toInt(&actionOk)
                    : ((actionOk = true),
                       data.value("accept").toBool()
                           ? int(lm::RedlineDecisionAction::Accept)
                           : int(lm::RedlineDecisionAction::Reject));
                worker->decideRedline(
                    data.value("id").toString(),
                    data.value("generation").toULongLong(),
                    static_cast<lm::RedlineDecisionAction>(
                        actionOk ? actionInt : -1),
                    data.value("bulk").toBool(),
                    data.value("moveToNext").toBool(), e,
                    data.value("intent").toULongLong());
                break;
              }
              case Message::SetTrackedChangesVisibility:
                worker->setTrackedChangesVisible(
                    data.value("visible").toBool(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetFormattingMarks:
                worker->setFormattingMarks(
                    data.value("visible").toBool(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetViewLayout:
                worker->setViewLayout(
                    data.value("mode").toString(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetSelectionMode:
                worker->setSelectionMode(
                    data.value("mode").toInt(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetSpellOnline:
                worker->setSpellOnline(
                    data.value("enabled").toBool(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetOnlineAutoFormat:
                worker->setOnlineAutoFormat(
                    data.value("enabled").toBool(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::SetFormatPaintbrush:
                worker->setFormatPaintbrush(
                    data.value("active").toBool(),
                    data.value("persistent").toBool(), e,
                    data.value("ticket").toULongLong());
                break;
              case Message::InsertImage:
                worker->insertImage(data.value("path").toString(), data.value("text").toString(),
                                    data.value("cursor").toInt(), e, data.value("intent").toULongLong());
                break;
              case Message::InsertDocument:
                worker->insertDocument(
                    data.value("path").toString(),
                    data.value("sourceName").toString(),
                    data.value("sha256").toByteArray(),
                    data.value("text").toString(), data.value("cursor").toInt(),
                    e, data.value("intent").toULongLong());
                break;
              case Message::ExportPdf: {
                lm::PdfExportOptions options;
                const auto request = data.value("request").toULongLong();
                if (data.contains("losslessImages")) {
                  const auto lossless = data.value("losslessImages");
                  if (lossless.typeId() != QMetaType::Bool) {
                    send(Message::ExportedPdf, e, {{"request", request}, {"ok", false}});
                    break;
                  }
                  options.losslessImages = lossless.toBool();
                }
                if (data.contains("jpegQuality")) {
                  const auto quality = data.value("jpegQuality");
                  if (quality.typeId() != QMetaType::Int) {
                    send(Message::ExportedPdf, e, {{"request", request}, {"ok", false}});
                    break;
                  }
                  options.jpegQuality = quality.toInt();
                }
                if (data.contains("imageResolutionDpi")) {
                  const auto resolution = data.value("imageResolutionDpi");
                  if (resolution.typeId() != QMetaType::Int) {
                    send(Message::ExportedPdf, e, {{"request", request}, {"ok", false}});
                    break;
                  }
                  options.imageResolutionDpi = resolution.toInt();
                }
                if (data.contains("pageRange") || data.contains("observedPageCount"))
                  options.pages = lm::PdfPageSelection{data.value("pageRange").toString(),
                                               data.value("observedPageCount").toInt()};
                worker->exportPdf(data.value("path").toString(), e,
                                  request, options);
                break;
              }
              case Message::ExportEpub:
                worker->exportEpub(data.value("path").toString(), e,
                                   data.value("request").toULongLong());
                break;
              case Message::ExportHtml:
                worker->exportHtml(data.value("path").toString(), e,
                                   data.value("request").toULongLong());
                break;
              case Message::SaveCopy:
                worker->saveCopy(data.value("path").toString(), e,
                                 data.value("request").toULongLong(),
                                 data.value("format").toString());
                break;
              case Message::Viewport:
                worker->viewport(data.value("twips").toRect(),
                                 data.value("pixels").toSize(),
                                 data.value("tileTwips").toSize(), e,
                                 data.value("generation").toULongLong());
                break;
              case Message::ReplaceContext:
                worker->replaceTextContext(
                    data.value("text").toString(), data.value("cursor").toInt(),
                    data.value("from").toInt(), data.value("length").toInt(),
                    data.value("commit").toString(),
                    data.value("intent").toULongLong());
                break;
              case Message::SelectionHandle:
                worker->setSelectionHandle(data.value("start").toBool(),
                                           data.value("point").toPoint());
                break;
              default:
                break;
              }
            });
          });
        });
    socket.connectToServer(qEnvironmentVariable("LM_ENGINE_ENDPOINT"));
    QTimer::singleShot(10000, &app, [&] {
      if (socket.state() != QLocalSocket::ConnectedState)
        app.exit(4);
    });
    result = app.exec();
    QMetaObject::invokeMethod(worker, &lm::LibreOfficeWorker::shutdown,
                              Qt::BlockingQueuedConnection);
    thread.quit();
    thread.wait();
  }
  // All owned document/office/thread/socket resources have already been
  // destroyed. LOK's SwAutoCorrect process globals can access its deinitialized
  // clipboard at libc atexit. The isolated helper skips that unsafe global
  // phase; the GUI exits normally. Keep the original native failure in the
  // validation evidence.
  std::_Exit(result);
}
