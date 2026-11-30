#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/formatting/TableSplitSessionState.h"
#include "document/writer/formatting/ListStructureSessionState.h"
#include "document/writer/images/ImageAlignSessionState.h"
#include "document/writer/images/ImageArrangeSessionState.h"
#include "document/writer/review/RedlineDecisionSessionState.h"
#include "document/writer/view/OnlineAutoFormatSessionState.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/RedlineActions.h"
#include "engine/TileInvalidation.h"
#include "engine/ImageActions.h"
#include "engine/LiteralSearch.h"
#include "engine/PageNavigation.h"
#include "engine/SectionActions.h"
#include "engine/TableActions.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <limits>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif
#include <QtTest>
class LogicHardeningTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  int documentNumber = 0;
  void open(const QString &path) {
    const auto copy =
        work.path() + QString("/document-%1.odt").arg(++documentNumber);
    QVERIFY(QFile::copy(path, copy));
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
  void barrier() {
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
  }
private slots:
  void paragraphDirectionJsonStateIsBounded() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/paragraph-direction-state-profile";
    lm::DocumentSession owned(config);
    QSignalSpy states(&owned, &lm::DocumentSession::commandState);

    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaLeftToRight","disabled":"false","state":"false"})");
    QCOMPARE(states.size(), 0);
    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaLeftToRight","disabled":true,"state":"true"})");
    QCOMPARE(states.size(), 1);
    QCOMPARE(states.last()[0].toString(), QString(".uno:ParaLeftToRight"));
    QCOMPARE(states.last()[1].toString(), QString("disabled"));
    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaRightToLeft","disabled":false,"state":"false"})");
    QCOMPARE(states.size(), 2);
    QCOMPARE(states.last()[0].toString(), QString(".uno:ParaRightToLeft"));
    QCOMPARE(states.last()[1].toString(), QString("false"));
    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:Unrelated","disabled":false,"state":"true"})");
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, QByteArrayLiteral("{"));
    QCOMPARE(states.size(), 2);
  }
  void undoRedoHistoryCatalogueGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/undo-redo-history-profile";
    lm::DocumentSession owned(config);
    owned.m_ready = true;
    owned.m_epoch = 17;

    emit owned.m_engine->undoRedoHistory(
        17, 4,
        {QStringLiteral("Typing: Gamma"), QStringLiteral("Typing: Beta")},
        {QStringLiteral("Redo first")}, {});
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(4));
    QVERIFY(owned.undoRedoHistoryKnown());
    QCOMPARE(owned.undoHistory().size(), 2);
    QCOMPARE(owned.redoHistory().size(), 1);

    emit owned.m_engine->undoRedoHistory(
        16, 5, {QStringLiteral("Wrong document")}, {}, {});
    emit owned.m_engine->undoRedoHistory(
        17, 3, {QStringLiteral("Late generation")}, {}, {});
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(4));
    QCOMPARE(owned.undoHistory().first(), QStringLiteral("Typing: Gamma"));

    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 16, 4));
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 17, 3));
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 3, 17, 4));
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.repeat"), 1, 17, 4));
    owned.m_readOnly = true;
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 17, 4));

    owned.m_readOnly = false;
    emit owned.m_engine->undoRedoHistory(
        17, 5, {QStringLiteral("Line\nBreak")}, {}, {});
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(5));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QVERIFY(owned.undoHistory().isEmpty());
    QVERIFY(owned.undoRedoHistoryError().contains("Malformed"));

    emit owned.m_engine->undoRedoHistory(
        17, 6, {}, {}, QStringLiteral("Native history unavailable"));
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(6));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QCOMPARE(owned.undoRedoHistoryError(),
             QStringLiteral("Native history unavailable"));

    emit owned.m_engine->undoRedoHistory(
        17, 7, {QStringLiteral("Typing: Delta")}, {}, {});
    QVERIFY(owned.undoRedoHistoryKnown());
    emit owned.m_engine->failed(17, QStringLiteral("Helper disconnected"));
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(0));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QVERIFY(owned.undoHistory().isEmpty() && owned.redoHistory().isEmpty());
    QVERIFY(owned.undoRedoHistoryError().isEmpty());
    QCOMPARE(owned.m_undoRedoHistoryError,
             QStringLiteral("Helper disconnected"));
    QCOMPARE(owned.error(), QStringLiteral("Helper disconnected"));
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 17, 7));
  }

  void sectionRemovalReceiptSchemaRejectsCoercion() {
    QVariantMap payload{
        {"intent", QVariant::fromValue<quint64>(42)},
        {"previousName", QStringLiteral("Example Section")},
        {"removed", false},
        {"mutationStarted", false},
        {"error", QStringLiteral(
             "This bounded workflow can remove only a document with one ordinary section")}};
    QVERIFY(lm::sectionRemovalResultPayloadValid(payload));
    for (const auto &key : {"intent", "previousName", "removed",
                            "mutationStarted", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::sectionRemovalResultPayloadValid(missing));
    }
    for (const auto &[key, value] :
         std::initializer_list<std::pair<QString, QVariant>>{
             {"intent", QStringLiteral("42")},
             {"previousName", QByteArray("Example Section")},
             {"removed", 0},
             {"mutationStarted", 0},
             {"error", QByteArray("failure")}}) {
      auto wrongType = payload;
      wrongType.insert(key, value);
      QVERIFY(!lm::sectionRemovalResultPayloadValid(wrongType));
    }
  }
  void validatedHistorySurvivesSaveWithoutBlessingUnknownEdits() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto path = session->documentUrl().toLocalFile();

    session->m_dirty = session->m_confirmedDirty = true;
    session->m_unconfirmedEdits.clear();
    session->m_validatedHistoryBoundary = true;
    session->m_saveRequest = 41;
    session->m_saveGeneration = session->m_editGeneration;
    session->m_savePath = path;
    emit session->m_engine->saved(session->documentEpoch(), 41, true);
    QVERIFY(!session->dirty());
    QVERIFY(session->m_unconfirmedEdits.isEmpty());
    QVERIFY(session->m_validatedHistoryBoundary);

    session->m_validatedHistoryBoundary = true;
    const auto intent = session->markEdited();
    QVERIFY(intent && !session->m_validatedHistoryBoundary);
    // Even a stale/incorrectly retained history bit must not turn an
    // unresolved edit into trusted history when Save acknowledges it.
    session->m_validatedHistoryBoundary = true;
    session->m_saveRequest = 42;
    session->m_saveGeneration = session->m_editGeneration;
    session->m_savePath = path;
    emit session->m_engine->saved(session->documentEpoch(), 42, true);
    QVERIFY(!session->dirty());
    QVERIFY(session->m_unconfirmedEdits.isEmpty());
    QVERIFY(!session->m_validatedHistoryBoundary);
  }
  void saveCopyReceiptFencesIdentityAndReentrantTargets() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto epoch = session->documentEpoch();
    const auto source = session->documentUrl();
    const auto title = session->title();
    const auto target = work.path() + "/receipt-copy.odt";

    session->m_dirty = session->m_confirmedDirty = true;
    session->m_editGeneration += 7;
    session->m_saveGeneration = session->m_editGeneration - 1;
    session->m_validatedHistoryBoundary = true;
    const auto editGeneration = session->m_editGeneration;
    const auto saveGeneration = session->m_saveGeneration;
    const auto request = ++session->m_nextCopyRequest;
    session->m_copyRequest = request;
    session->m_copyPath = target;
    QSignalSpy copies(session.get(), &lm::DocumentSession::savedCopy);

    // A receipt must carry both identities. Zero, stale and future values do
    // not release the in-flight request or alter editable document state.
    emit session->m_engine->savedCopy(0, request, true);
    emit session->m_engine->savedCopy(epoch, 0, true);
    emit session->m_engine->savedCopy(epoch - 1, request, true);
    emit session->m_engine->savedCopy(epoch + 1, request, true);
    emit session->m_engine->savedCopy(epoch, request + 1, true);
    QTest::qWait(30);
    QVERIFY(copies.isEmpty());
    QCOMPARE(session->m_copyRequest, request);
    QCOMPARE(session->m_copyPath, target);
    QCOMPARE(session->documentUrl(), source);
    QCOMPARE(session->title(), title);
    QVERIFY(session->dirty() && session->m_confirmedDirty);
    QCOMPARE(session->m_editGeneration, editGeneration);
    QCOMPARE(session->m_saveGeneration, saveGeneration);
    QVERIFY(session->m_validatedHistoryBoundary);

    emit session->m_engine->savedCopy(epoch, request, true);
    QTRY_COMPARE(copies.size(), 1);
    QVERIFY(copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(!session->copyPending());
    QCOMPARE(session->m_copyPath, target);
    QCOMPARE(session->documentUrl(), source);
    QCOMPARE(session->title(), title);
    QVERIFY(session->dirty() && session->m_confirmedDirty);
    QCOMPARE(session->m_editGeneration, editGeneration);
    QCOMPARE(session->m_saveGeneration, saveGeneration);
    QVERIFY(session->m_validatedHistoryBoundary);

    const auto interruptedEpoch = session->documentEpoch();
    const auto interruptedRequest = ++session->m_nextCopyRequest;
    const auto interruptedPath = work.path() + "/interrupted-copy.odt";
    const auto reentrantPath = work.path() + "/reentrant-copy.odt";
    session->m_copyRequest = interruptedRequest;
    session->m_copyPath = interruptedPath;
    quint64 reentrantRequest = 0;
    QMetaObject::Connection reentrant;
    reentrant = connect(
        session.get(), &lm::DocumentSession::savedCopy, session.get(),
        [&](bool ok, const QUrl &reportedTarget) {
          if (ok || reportedTarget != QUrl::fromLocalFile(interruptedPath))
            return;
          disconnect(reentrant);
          // Model an observer reopening and starting a newer request while the
          // cancelled receipt is being delivered. The old target is already a
          // value snapshot and must not be read again from mutable state.
          session->m_ready = true;
          reentrantRequest = ++session->m_nextCopyRequest;
          session->m_copyRequest = reentrantRequest;
          session->m_copyPath = reentrantPath;
        });

    session->resetDocument();
    disconnect(reentrant);
    QCOMPARE(copies.size(), 2);
    QVERIFY(!copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(interruptedPath));
    QVERIFY(reentrantRequest && session->copyPending());
    QCOMPARE(session->m_copyRequest, reentrantRequest);
    QCOMPARE(session->m_copyPath, reentrantPath);

    // A late old result cannot clear the new reservation, overwrite its
    // target, or manufacture a second terminal receipt for the old request.
    emit session->m_engine->savedCopy(interruptedEpoch, interruptedRequest, true);
    emit session->m_engine->savedCopy(session->documentEpoch(),
                                      interruptedRequest, true);
    emit session->m_engine->savedCopy(interruptedEpoch, reentrantRequest, true);
    QTest::qWait(30);
    QCOMPARE(copies.size(), 2);
    QCOMPARE(session->m_copyRequest, reentrantRequest);
    QCOMPARE(session->m_copyPath, reentrantPath);

    emit session->m_engine->savedCopy(session->documentEpoch(),
                                      reentrantRequest, true);
    QTRY_COMPARE(copies.size(), 3);
    QVERIFY(copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(reentrantPath));
    QVERIFY(!session->copyPending());

    // QProcess may report errorOccurred and finished for one crash. Exercise
    // those engine-thread notifications on a cold isolated session: faking a
    // crash on the suite-wide live helper would leave Session and QProcess in
    // contradictory states and make teardown itself an invalid experiment.
    auto failureConfig = lm::RuntimeConfig::discover();
    failureConfig.profile = work.path() + "/duplicate-failure-profile";
    lm::DocumentSession failedSession(failureConfig);
    QSignalSpy failureCopies(&failedSession, &lm::DocumentSession::savedCopy);
    failedSession.m_copyRequest = ++failedSession.m_nextCopyRequest;
    failedSession.m_copyPath =
        work.path() + "/duplicate-failure-copy.odt";
    failedSession.m_copyOutputStateUnknown = false;
    const auto failureEpoch = failedSession.documentEpoch();
    const auto fail = [&](const QString &problem) {
      auto *engine = failedSession.m_engine;
      return QMetaObject::invokeMethod(engine, [engine, failureEpoch, problem] {
        emit engine->failed(failureEpoch, problem);
      });
    };
    QVERIFY(fail(QStringLiteral("LOK helper first failure")));
    QTRY_COMPARE(failureCopies.size(), 1);
    QVERIFY(failedSession.m_copyOutputStateUnknown);
    QVERIFY(failedSession.error().contains(
        "Save a Copy output file state is unknown"));
    failedSession.m_error = QString::fromUtf8("副本输出状态未知");
    QVERIFY(fail(QStringLiteral("LOK helper second failure")));
    QTest::qWait(30);
    QCOMPARE(failureCopies.size(), 1);
    QVERIFY(failedSession.m_copyOutputStateUnknown);
    QVERIFY(failedSession.error().contains(
        "Save a Copy output file state is unknown"));
  }
  void documentStatusStateIsBoundedAndDocumentLocal() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    QTRY_VERIFY_WITH_TIMEOUT(!session->wordCountStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QCOMPARE(session->pageStyleName(), QString("Default Page Style"));
    const auto initial = session->wordCountStatus();
    QVERIFY(initial.contains("word", Qt::CaseInsensitive));
    QVERIFY(initial.contains("character", Qt::CaseInsensitive));

    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=Selected: 1 word, 1 character");
    QCOMPARE(session->wordCountStatus(),
             QString("Selected: 1 word, 1 character"));
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            QByteArray(".uno:StateWordCount=") +
                                QByteArray(513, 'x'));
    QVERIFY(session->wordCountStatus().isEmpty());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=1 word\n2 characters");
    QVERIFY(session->wordCountStatus().isEmpty());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=2 words, 3 characters");
    QCOMPARE(session->wordCountStatus(), QString("2 words, 3 characters"));
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2 of 8");
    QCOMPARE(session->pageStatus(), QString("Page 2 of 8"));
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2\tof 8");
    QVERIFY(session->pageStatus().isEmpty());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2\x7f of 8");
    QVERIFY(session->pageStatus().isEmpty());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=First Page");
    QVERIFY(session->pageStyleNameObserved());
    QCOMPARE(session->pageStyleName(), QString("First Page"));
    session->m_readOnly = true;
    QCOMPARE(session->pageStyleName(), QString("First Page"));
    session->m_readOnly = false;
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=First\nPage");
    QVERIFY(!session->pageStyleNameObserved());
    QVERIFY(session->pageStyleName().isEmpty());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            QByteArray(".uno:PageStyleName=") +
                                QByteArray(257, 'x'));
    QVERIFY(!session->pageStyleNameObserved());
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=Default Page Style");
    QVERIFY(session->pageStyleNameObserved());

    session->close(true);
    QVERIFY(session->wordCountStatus().isEmpty());
    QVERIFY(session->pageStatus().isEmpty());
    QVERIFY(!session->pageStyleNameObserved());
    QVERIFY(session->pageStyleName().isEmpty());
    Q_UNUSED(initial);
  }
  void tableSelectionCannotMasqueradeAsCollapsedCursor() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt"));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy rejected(session.get(), &lm::DocumentSession::tableInsertionRejected);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"] == uno) return true;
      return false;
    };
    auto from = results.size(); session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from)); QTRY_VERIFY(session->tableInsertionAvailable());
    from = results.size(); QVERIFY(session->insertTable(2, 2, session->documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertTable", from));
    session->paste("A1 中文"); QTRY_COMPARE(session->surroundingText(), QStringLiteral("A1 中文"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1282); session->key(LOK_KEYEVENT_KEYUP, 0, 1282);
    session->paste("B1 value"); QTRY_COMPARE(session->surroundingText(), QStringLiteral("B1 value"));
    from = results.size(); session->command(".uno:JumpToPrevCell");
    QTRY_VERIFY(receipt(".uno:JumpToPrevCell", from));
    QTRY_COMPARE(session->surroundingText(), QStringLiteral("A1 中文"));
    const auto baseline = work.path() + "/selected-table baseline.odt";
    const auto after = work.path() + "/selected-table after.odt";
    session->save(QUrl::fromLocalFile(baseline)); QTRY_COMPARE(saved.size(), 1);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto text = session->surroundingText(); const int cursor = session->cursorPosition();
    const auto epoch = session->documentEpoch();
    const auto caret = session->caret();
    from = results.size();
    QSignalSpy tableSelected(session.get(), &lm::DocumentSession::tableSelectionFinished);
    QTRY_VERIFY(session->tableSelectionAvailable());
    QVERIFY(session->selectTable(epoch));
    QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), 1, 10000);
    QVERIFY(tableSelected.last()[2].toBool() && tableSelected.last()[3].toString().isEmpty());
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_COMPARE(selection.size(), 1);
    QVERIFY(selection.last()[0].toString().contains("A1 中文") && selection.last()[0].toString().contains("B1 value"));
    // Core's focused paragraph still claims a collapsed A1 cursor although
    // the actual selection covers all cells. Exercise the real native fence.
    QTRY_VERIFY(session->textContextValid());
    QVERIFY(!session->textSelectionValid());
    QVERIFY(!session->tableInsertionAvailable());
    QVERIFY(!session->dirty());
    from = results.size(); QVERIFY(!session->insertTable(1, 1, epoch));
    QCOMPARE(rejected.size(), 1); QVERIFY(!session->dirty());
    // Simulate a request queued using the earlier valid A1 snapshot. The
    // helper must reject independently of the newly disabled frontend.
    QMetaObject::invokeMethod(session->m_engine, [this, text, cursor, epoch] {
      session->m_engine->insertTable(1, 1, text, cursor, epoch, 0);
    });
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), 2, 10000);
    QSignalSpy replacement(session.get(), &lm::DocumentSession::replacementRejected);
    QMetaObject::invokeMethod(session->m_engine, [this, text, cursor] {
      session->m_engine->replaceTextContext(text, cursor, 0, 0, "NOT INSERTED", 0);
    });
    QTRY_COMPARE_WITH_TIMEOUT(replacement.size(), 1, 10000);
    QSignalSpy navigation(session->m_engine, &lm::LibreOfficeEngine::pageNavigationResult);
    QMetaObject::invokeMethod(session->m_engine, [this, text, cursor, epoch, caret] {
      session->m_engine->goToPage(1, text, cursor, caret, epoch, 997, cursor);
    });
    QTRY_COMPARE_WITH_TIMEOUT(navigation.size(), 1, 10000);
    QVERIFY(!navigation.last()[6].toString().isEmpty());
    session->save(QUrl::fromLocalFile(after)); QTRY_COMPARE(saved.size(), 2);
    QVERIFY(saved.last()[0].toBool());
    if (const auto output = qEnvironmentVariable("LM_FORMATTING_EVIDENCE"); !output.isEmpty()) {
      QVERIFY(QDir().mkpath(output));
      QVERIFY(QFile::copy(baseline, output + "/selected-table baseline.odt"));
      QVERIFY(QFile::copy(after, output + "/selected-table after.odt"));
    }
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), {QStringLiteral(LM_TEST_SCRIPTS) +
        "/verify_selection_preservation.py", baseline, after});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    QVERIFY(!session->dirty());
    QCOMPARE(rejected.size(), 2);
    QVERIFY(!receipt(".uno:InsertTable", from));
  }
  void physicalPageNavigationSelectedGuards() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));QTRY_VERIFY(session->findAvailable());
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(session->anchorPosition()!=session->cursorPosition());
    const auto epoch=session->documentEpoch();const auto text=session->surroundingText();
    const auto caret=session->caret();const int cursor=session->cursorPosition(), anchor=session->anchorPosition();
    QSignalSpy result(session->m_engine,&lm::LibreOfficeEngine::pageNavigationResult);
    // Marshal onto the real engine thread. These bypass only the GUI API to
    // exercise the native context fence with actual selection state.
    for(int expected : {-1,cursor}) {
      const int n=result.size();
      QMetaObject::invokeMethod(session->m_engine,[this,text,cursor,caret,epoch,expected] {
        session->m_engine->goToPage(8,text,cursor,caret,epoch,1000+expected,expected);
      });
      QTRY_COMPARE_WITH_TIMEOUT(result.size(),n+1,10000);QVERIFY(!result.last()[6].toString().isEmpty());
      QCOMPARE(session->anchorPosition(),anchor);QVERIFY(!session->dirty());
    }
    QSignalSpy finish(session.get(),&lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(8,epoch));QTRY_COMPARE_WITH_TIMEOUT(finish.size(),1,12000);
    QVERIFY(finish.last()[4].toString().isEmpty());QVERIFY(!session->dirty());
  }
  void physicalPageGeometryBounds() {
    const QByteArray raw="284,284,12240,15840;284,16408,12240,15840";
    QCOMPARE(lm::physicalPageRectangle(raw,2,2),QRectF(284,16408,12240,15840));
    for (int page:{-1,0,3,65536})QVERIFY(lm::physicalPageRectangle(raw,page,2).isEmpty());
    for (auto bad:{QByteArray("0,0,NaN,4;0,0,4,4"),QByteArray("0,0,-1,4;0,0,4,4"),QByteArray(1024*1024+1,'x')})
      QVERIFY(lm::physicalPageRectangle(bad,1,2).isEmpty());
    QVERIFY(lm::physicalPageRectangle(raw,1,1).isEmpty());
    const auto caret=lm::pageRectangle("1418,17542,0,276",true);
    QVERIFY(lm::caretInsidePage(caret,lm::physicalPageRectangle(raw,2,2)));
    QVERIFY(!lm::caretInsidePage(caret,lm::physicalPageRectangle(raw,1,2)));
    QCOMPARE(lm::physicalPageForCaret(raw,2,caret),2);
    QCOMPARE(lm::physicalPageForCaret(raw,2,QRectF(0,0,0,4)),0);

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/page-extent-state-profile";
    lm::DocumentSession owned(config);
    owned.m_ready = true;
    owned.m_epoch = 9;
    owned.m_size = QSize(12808, 129276);
    emit owned.m_engine->physicalPageCountChanged(
        8, 2, 1, QRectF(284, 284, 12240, 15840));
    QVERIFY(owned.currentPhysicalPageExtent().isEmpty());
    emit owned.m_engine->physicalPageCountChanged(
        9, 2, 1, QRectF(284, 284, 12240, 15840));
    QCOMPARE(owned.currentPhysicalPage(), 1);
    QCOMPARE(owned.currentPhysicalPageExtent(),
             QRectF(284, 284, 12240, 15840));
    emit owned.m_engine->physicalPageCountChanged(
        9, 2, 1, QRectF(284, 284, -1, 15840));
    QVERIFY(owned.currentPhysicalPageExtent().isEmpty());

    owned.m_pageTicket = 44;
    owned.m_requestedPage = 2;
    emit owned.m_engine->pageNavigationResult(
        9, 44, 2, 2, QRectF(1418, 17000, 0, 276),
        QRectF(284, 16408, 12240, 15840), {});
    QCOMPARE(owned.currentPhysicalPage(), 2);
    QCOMPARE(owned.currentPhysicalPageExtent(),
             QRectF(284, 16408, 12240, 15840));
  }
  void writerViewLayoutWorkflow() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown(), 10000);
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QVERIFY(session->viewLayoutAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto automaticSize = session->documentSize();
    QVERIFY(automaticSize.width() > 0 && automaticSize.height() > 0);
    session->m_findTicket = 99;
    QVERIFY(!session->viewLayoutAvailable());
    QVERIFY(!session->setViewLayoutMode(QStringLiteral("book"), epoch));
    session->m_findTicket = 0;
    QVERIFY(session->viewLayoutAvailable());

    QVERIFY(!session->setViewLayoutMode(QStringLiteral("book"), epoch - 1));
    QVERIFY(session->viewLayoutError().contains(QStringLiteral("current")));
    QVERIFY(!session->setViewLayoutMode(QStringLiteral("multiple"), epoch));
    QVERIFY(session->viewLayoutError().contains(QStringLiteral("unavailable")));

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::viewLayoutFinished);
#ifdef Q_OS_UNIX
    // Hold the owned helper so stale and foreign receipts are proven unable
    // to release the pending transaction before Core responds.
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
#endif
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"), epoch));
    QVERIFY(session->viewLayoutPending());
    const auto ticket = session->m_viewLayoutState->ticket;
    QVERIFY(ticket > 0);
    emit session->m_engine->viewLayoutResult(
        epoch - 1, ticket, QStringLiteral("book"), QSize(25048, 80904), {});
    emit session->m_engine->viewLayoutResult(
        epoch, ticket + 1, QStringLiteral("book"), QSize(25048, 80904), {});
    emit session->m_engine->viewLayoutResult(
        epoch, ticket, QStringLiteral("single"), QSize(12808, 129276), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->viewLayoutPending());
#ifdef Q_OS_UNIX
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
#endif
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("book"));
    QVERIFY(session->documentSize().width() > automaticSize.width());
    QVERIFY(session->documentSize().height() < automaticSize.height());
    QVERIFY(!session->dirty() && session->viewLayoutAvailable());

    QVERIFY(session->setViewLayoutMode(QStringLiteral("single"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("single"));
    QCOMPARE(session->documentSize(), automaticSize);
    QVERIFY(!session->dirty());

    QVERIFY(session->setViewLayoutMode(QStringLiteral("automatic"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QCOMPARE(session->documentSize(), automaticSize);
    QVERIFY(!session->dirty());

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(session->viewLayoutAvailable());
    QSignalSpy readonlyFinished(session.get(),
                                &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"),
                                       session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 1, 15000);
    QVERIFY(readonlyFinished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("book"));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    // Killing a stopped owned helper while a request is in flight must fail
    // closed, clear pending state and permit a clean reopen.
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    const auto recoveryUrl = session->documentUrl();
    const auto recoveryEpoch = session->documentEpoch();
    const auto recoveryPid = session->engineProcessId();
    QVERIFY(recoveryPid > 0 && ::kill(recoveryPid, SIGSTOP) == 0);
    QSignalSpy disconnected(session.get(),
                            &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"),
                                       recoveryEpoch));
    QVERIFY(::kill(recoveryPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(disconnected.size(), 1, 10000);
    QVERIFY(!disconnected.last().at(3).toBool());
    QVERIFY(!disconnected.last().at(4).toString().isEmpty());
    QVERIFY(!session->viewLayoutPending() && !session->viewLayoutKnown());
    QVERIFY(!session->dirty());
    session->open(recoveryUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->viewLayoutKnown() && session->viewLayoutAvailable());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QVERIFY(!session->dirty());
#endif
  }
  void writerSelectionModeWorkflow() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(session->selectionModeAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto undoBefore = session->undoHistory();
    const auto redoBefore = session->redoHistory();

    QVERIFY(!session->setSelectionMode(3, epoch - 1));
    QVERIFY(session->selectionModeError().contains(QStringLiteral("current")));
    QVERIFY(!session->setSelectionMode(-1, epoch));
    QVERIFY(session->selectionModeError().contains(QStringLiteral("unavailable")));

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::selectionModeFinished);
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
#endif
    QVERIFY(session->setSelectionMode(3, epoch));
    QVERIFY(session->selectionModePending());
    const auto ticket = session->m_selectionModeState->ticket;
    emit session->m_engine->selectionModeResult(epoch - 1, ticket, 3, {});
    emit session->m_engine->selectionModeResult(epoch, ticket + 1, 3, {});
    emit session->m_engine->selectionModeResult(epoch, ticket, 2, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->selectionModePending());
#ifdef Q_OS_UNIX
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
#endif
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->selectionMode(), 3);
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);

    QSignalSpy viewLayoutFinished(session.get(),
                                  &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(viewLayoutFinished.size(), 1, 15000);
    QVERIFY(viewLayoutFinished.last().at(3).toBool());
    QTRY_VERIFY(session->selectionModeKnown() &&
                session->selectionModeAvailable());
    QCOMPARE(session->selectionMode(), 3);
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);

    for (const int mode : {1, 2, 0}) {
      const int expectedFinished = finished.size() + 1;
      QVERIFY(session->setSelectionMode(mode, epoch));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), expectedFinished, 15000);
      QVERIFY(finished.last().at(3).toBool());
      QCOMPARE(session->selectionMode(), mode);
      QVERIFY(!session->dirty());
      QCOMPARE(session->undoHistory(), undoBefore);
      QCOMPARE(session->redoHistory(), redoBefore);
    }

    const auto reopenUrl = session->documentUrl();
    session->open(reopenUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(!session->dirty());

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(session->selectionModeAvailable());
    QSignalSpy readonlyFinished(session.get(),
                                &lm::DocumentSession::selectionModeFinished);
    QVERIFY(session->setSelectionMode(2, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 1, 15000);
    QVERIFY(readonlyFinished.last().at(3).toBool());
    QCOMPARE(session->selectionMode(), 2);
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY(session->selectionModeAvailable());
    const auto recoveryUrl = session->documentUrl();
    const auto recoveryEpoch = session->documentEpoch();
    const auto recoveryPid = session->engineProcessId();
    QVERIFY(recoveryPid > 0 && ::kill(recoveryPid, SIGSTOP) == 0);
    QSignalSpy disconnected(session.get(),
                            &lm::DocumentSession::selectionModeFinished);
    QVERIFY(session->setSelectionMode(3, recoveryEpoch));
    QVERIFY(::kill(recoveryPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(disconnected.size(), 1, 10000);
    QVERIFY(!disconnected.last().at(3).toBool());
    QVERIFY(!disconnected.last().at(4).toString().isEmpty());
    QVERIFY(!session->selectionModePending() &&
            !session->selectionModeKnown());
    QVERIFY(!session->dirty());
    session->open(recoveryUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(session->selectionModeAvailable());
    QVERIFY(!session->dirty());
#endif
  }
  void physicalPageMalformedReceipt() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));barrier();QTRY_VERIFY(session->pageNavigationAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    const auto epoch=session->documentEpoch();QSignalSpy results(session.get(),&lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(8,epoch));const auto ticket=session->m_pageTicket;
    emit session->m_engine->pageNavigationResult(epoch-1,ticket,8,8,QRectF(1418,114286,0,276),QRectF(284,113152,12240,15840),{});
    emit session->m_engine->pageNavigationResult(epoch,ticket+1,8,8,QRectF(1418,114286,0,276),QRectF(284,113152,12240,15840),{});
    QTest::qWait(30);QVERIFY(results.isEmpty() && session->pageNavigationPending());
    emit session->m_engine->pageNavigationResult(epoch,ticket,7,8,{},QRectF(284,113152,12240,15840),{});
    QTRY_COMPARE(results.size(),1);QVERIFY(results.last()[4].toString().contains("Malformed"));
    QVERIFY(!session->pageNavigationAvailable() && !session->pageNavigationPending() && !session->dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);barrier();QCOMPARE(results.size(),1);QVERIFY(!session->dirty());
#endif
  }
  void bookmarkNavigationAmbiguousReceiptQuarantinesSession_data() {
    QTest::addColumn<bool>("dirtyBefore");
    QTest::newRow("clean") << false;
    QTest::newRow("confirmed-dirty") << true;
  }
  void bookmarkNavigationAmbiguousReceiptQuarantinesSession() {
#ifdef Q_OS_UNIX
    QFETCH(bool, dirtyBefore);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    if (dirtyBefore) {
      session->key(LOK_KEYEVENT_KEYINPUT, 'D', 0);
      barrier();
      QTRY_VERIFY(session->dirty());
    }
    QTRY_VERIFY(session->bookmarkNavigationAvailable());

    const auto url = session->documentUrl();
    QFile source(url.toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto diskBytes = source.readAll();
    source.close();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Last % mark");
    const auto context = session->surroundingText();
    const auto cursor = session->cursorPosition();
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([oldPid] { ::kill(oldPid, SIGCONT); });
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished),
        raw(session->m_engine,
            &lm::LibreOfficeEngine::bookmarkNavigationResult),
        saved(session.get(), &lm::DocumentSession::saved);

    QVERIFY(session->goToBookmark(target, generation, epoch));
    const auto ticket = session->m_bookmarkState->navigationTicket;
    QVERIFY(ticket);
    emit session->m_engine->bookmarkNavigationResult(
        epoch, ticket, target, generation, {}, 0, {},
        QStringLiteral("Bookmark navigation timed out; reopen before retrying"));

    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(raw.size(), 1);
    QVERIFY(finished.last()[7].toString().contains("timed out"));
    QVERIFY(session->error().contains("timed out"));
    QVERIFY(!session->bookmarkNavigationPending() && !session->ready());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->recoveryRequired(), dirtyBefore);
    QVERIFY(!session->bookmarkNavigationAvailable());

    QVERIFY(!session->replaceTextContext(
        context, cursor, 0, 0, QStringLiteral("must remain blocked")));
    session->key(LOK_KEYEVENT_KEYINPUT, 'X', 0);
    session->paste(QStringLiteral("must remain blocked"));
    QCOMPARE(session->dirty(), dirtyBefore);
    const auto saveCount = saved.size();
    session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());

    // The old helper still owns the real queued request. Its late terminal
    // receipt must not release the quarantine or reach the UI a second time.
    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() >= 2, 12000);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->ready());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->recoveryRequired(), dirtyBefore);
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void bookmarkCatalogueRefreshBeforeSafeRejectionIsRetryable() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto names = session->bookmarks();
    const auto target = QStringLiteral("LM Last % mark");

    // markEdited() is the common reservation path for typed mutations. It
    // must clear an exact bookmark-location claim even when a particular API
    // has no separate cursor invalidation call.
    session->m_bookmarkState->selectedName = target;
    session->m_bookmarkState->navigationConfirmation = QStringLiteral("exact");
    session->m_bookmarkState->navigationPage = 8;
    const auto editIntent = session->markEdited();
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);
    emit session->m_engine->editUnchanged(
        epoch, editIntent, QStringLiteral("Deterministic unchanged edit"));
    QTRY_VERIFY(!session->dirty());

    const auto ticket = ++session->m_bookmarkState->nextNavigationTicket;
    session->m_bookmarkState->navigationTicket = ticket;
    session->m_bookmarkState->navigationGeneration = generation;
    session->m_bookmarkState->navigationName = target;
    session->m_bookmarkState->navigationDeadline->start(60000);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished);

    // A catalogue refresh already in flight before Go To is not evidence that
    // native navigation ran. Preserve the ticket and its edit fence until the
    // worker's owned terminal result arrives.
    emit session->m_engine->bookmarkCatalogue(
        epoch, generation + 1, names, {});
    QVERIFY(session->ready() && session->bookmarkNavigationPending());
    QVERIFY(finished.isEmpty());
    emit session->m_engine->bookmarkNavigationResult(
        epoch, ticket, target, generation, {}, 0, {},
        QStringLiteral(
            "The bookmark list changed; choose the bookmark again"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!session->bookmarkNavigationPending() && session->ready());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::DocumentOpen);
    QCOMPARE(session->bookmarkCatalogueGeneration(), generation + 1);
    QVERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
  }
  void bookmarkCatalogueReplacementQuarantinesAmbiguousNavigation() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());

    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto names = session->bookmarks();
    const auto target = QStringLiteral("LM Last % mark");
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([oldPid] { ::kill(oldPid, SIGCONT); });
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished),
        raw(session->m_engine,
            &lm::LibreOfficeEngine::bookmarkNavigationResult);

    QVERIFY(session->goToBookmark(target, generation, epoch));
    const auto ticket = session->m_bookmarkState->navigationTicket;
    QVERIFY(ticket);
    emit session->m_engine->bookmarkCatalogue(
        epoch, generation + 1, names, {});
    QVERIFY(session->bookmarkNavigationPending() && session->ready());
    QVERIFY(finished.isEmpty());

    // A success against the superseded generation cannot prove where the
    // native cursor ended. It is malformed for current state and must fence
    // the helper until reopen.
    emit session->m_engine->bookmarkNavigationResult(
        epoch, ticket, target, generation, QStringLiteral("exact"), 8,
        QRectF(1418, 114286, 0, 276), {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[7].toString().contains("Malformed"));
    QVERIFY(session->error().contains("Malformed"));
    QVERIFY(!session->bookmarkNavigationPending() && !session->ready());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);

    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() >= 2, 12000);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->ready());

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void commentNavigationStaleAndAmbiguousGuards() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("comment navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());

    const auto url = session->documentUrl();
    QFile source(url.toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto diskBytes = source.readAll();
    source.close();
    const auto epoch = session->documentEpoch();
    const auto generation = session->commentCatalogueGeneration();
    const auto comments = session->comments();
    const auto targetId = comments.at(2).toMap().value("id").toString();
    QVERIFY(!targetId.isEmpty());

    // Malformed, missing, and stale generation/epoch requests fail before IPC.
    QVERIFY(!session->goToComment(QString(), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("0"), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("01"), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("99999"), generation, epoch));
    QVERIFY(!session->goToComment(targetId, 0, epoch));
    QVERIFY(!session->goToComment(targetId, generation - 1, epoch));
    QVERIFY(!session->goToComment(targetId, generation, epoch - 1));
    QVERIFY(!session->commentNavigationPending() && !session->dirty());
    QVERIFY(session->commentNavigationAvailable());

    // Simulate superseded catalogue generation + ambiguous/malformed completion.
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([oldPid] { ::kill(oldPid, SIGCONT); });
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::commentNavigationFinished),
        raw(session->m_engine,
            &lm::LibreOfficeEngine::commentNavigationResult);

    QVERIFY(session->goToComment(targetId, generation, epoch));
    const auto ticket = session->m_commentNavigationTicket;
    QVERIFY(ticket);
    QVERIFY(!session->commentNavigationAvailable());
    emit session->m_engine->commentCatalogue(
        epoch, generation + 1, comments, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[4].toString().contains("comment list changed"));
    QVERIFY(!session->commentNavigationPending() && session->ready());
    QCOMPARE(session->commentCatalogueGeneration(), generation + 1);
    QVERIFY(session->commentNavigationAvailable());

    // Re-issue on generation + 1 and deliver a malformed/superseded receipt.
    QVERIFY(session->goToComment(targetId, generation + 1, epoch));
    const auto secondTicket = session->m_commentNavigationTicket;
    QVERIFY(secondTicket);
    emit session->m_engine->commentNavigationResult(
        epoch, secondTicket, targetId, generation,
        QRectF(1418, 114286, 100, 276), {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(!session->commentNavigationPending());
    QVERIFY(!session->commentNavigationAvailable());
    QVERIFY(session->selectedCommentId().isEmpty());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    // Late receipts from the suspended worker must be ignored and never unblock.
    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() >= 2, 12000);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 2);
    QVERIFY(!session->commentNavigationAvailable());
    QVERIFY(!session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();

    // Fresh reopen clears the navigation block and restores comment navigation.
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());
    const auto reopenedId =
        session->comments().at(2).toMap().value("id").toString();
    QVERIFY(session->goToComment(reopenedId,
                                 session->commentCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 12000);
    QVERIFY2(finished.last()[4].toString().isEmpty(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(session->selectedCommentId(), reopenedId);
    QVERIFY(!session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void bookmarkDeletionAmbiguousResultQuarantinesSession_data() {
    QTest::addColumn<bool>("deleted");
    QTest::addColumn<bool>("mutationStarted");
    QTest::addColumn<QString>("error");
    QTest::addColumn<QString>("expectedProblem");
    QTest::addColumn<bool>("injectNewerMissingCatalogue");
    QTest::addColumn<bool>("identitylessMalformed");
    QTest::newRow("success-without-new-catalogue")
        << true << true << QString()
        << QStringLiteral("Malformed bookmark deletion result") << false
        << false;
    QTest::newRow("post-dispatch-unconfirmed")
        << false << true
        << QStringLiteral(
               "LibreOffice did not confirm bookmark deletion; unsaved state remains protected (history unavailable)")
        << QStringLiteral(
               "LibreOffice did not confirm bookmark deletion; unsaved state remains protected (history unavailable)")
        << false << false;
    QTest::newRow("unknown-safe-flag-must-not-fail-open")
        << false << false << QStringLiteral("Arbitrary failure")
        << QStringLiteral("Malformed bookmark deletion result") << false
        << false;
    QTest::newRow("safe-flag-after-newer-missing-catalogue")
        << false << false
        << QStringLiteral("LibreOffice did not delete this bookmark")
        << QStringLiteral("Malformed bookmark deletion result") << true
        << false;
    QTest::newRow("owned-sanitized-malformed-result")
        << false << true
        << QStringLiteral(
               "LibreOffice did not confirm bookmark deletion; unsaved state remains protected")
        << QStringLiteral(
               "LibreOffice did not confirm bookmark deletion; unsaved state remains protected")
        << false << true;
  }
  void bookmarkDeletionSafeNoOpRestoresPriorDirtyBoundary_data() {
    QTest::addColumn<bool>("dirtyBefore");
    QTest::newRow("clean") << false;
    QTest::newRow("confirmed-dirty") << true;
  }
  void bookmarkDeletionSafeNoOpRestoresPriorDirtyBoundary() {
    QFETCH(bool, dirtyBefore);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Last % mark");
    const QString priorReason = dirtyBefore
        ? QStringLiteral("Existing confirmed edit") : QString();
    session->m_dirty = session->m_confirmedDirty = dirtyBefore;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason = priorReason;
    const auto intent = session->markEdited();
    session->m_bookmarkState->deletionIntent = intent;
    session->m_bookmarkState->deletionGeneration = generation;
    session->m_bookmarkState->deletionName = target;
    session->m_bookmarkState->deletionWasDirty = dirtyBefore;
    session->m_bookmarkState->deletionWasConfirmedDirty = dirtyBefore;
    session->m_bookmarkState->deletionValidatedHistoryBoundary = true;
    session->m_bookmarkState->deletionDirtyReason = priorReason;
    session->m_bookmarkState->deletionDeadline->start(60000);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkDeletionFinished);

    emit session->m_engine->editUnchanged(
        epoch, intent,
        QStringLiteral(
            "LibreOffice rejected bookmark deletion without changing the document"));
    QVERIFY(session->bookmarkDeletionPending());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->m_confirmedDirty, dirtyBefore);
    QVERIFY(session->m_validatedHistoryBoundary);
    QCOMPARE(session->m_dirtyReason, priorReason);
    emit session->m_engine->bookmarkDeletionResult(
        epoch, intent, target, generation, false, false,
        QStringLiteral("LibreOffice did not delete this bookmark"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("did not delete"));
    QVERIFY(!session->bookmarkDeletionPending());
    QVERIFY(session->ready() && !session->recoveryRequired());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->m_confirmedDirty, dirtyBefore);
    QVERIFY(session->m_validatedHistoryBoundary);
    QCOMPARE(session->m_dirtyReason, priorReason);
  }
  void bookmarkDeletionDeadlineKeepsLateSafeNoOpQuarantined() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("protected bookmark deletion.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    const auto url = session->documentUrl();
    QFile source(url.toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto diskBytes = source.readAll();
    source.close();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Exact 中文 %");
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([this, oldPid] {
      if (session && session->engineProcessId() == oldPid) {
        ::kill(oldPid, SIGCONT);
        ::kill(oldPid, SIGKILL);
      }
    });
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkDeletionFinished),
        unchanged(session->m_engine, &lm::LibreOfficeEngine::editUnchanged),
        raw(session->m_engine,
            &lm::LibreOfficeEngine::bookmarkDeletionResult);

    QVERIFY(session->deleteBookmark(target, generation, epoch));
    const auto intent = session->m_bookmarkState->deletionIntent;
    QVERIFY(intent && session->bookmarkDeletionPending());
    session->m_bookmarkState->deletionDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 1000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    const auto timeoutError = session->error();
    QVERIFY(!session->bookmarkDeletionPending());
    QCOMPARE(session->m_bookmarkState->quarantinedDeletionIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());

    const auto unchangedBeforeResume = unchanged.size();
    const auto rawBeforeResume = raw.size();
    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(unchanged.size() > unchangedBeforeResume, 12000);
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() > rawBeforeResume, 12000);
    QCOMPARE(unchanged.last()[1].toULongLong(), intent);
    QCOMPARE(raw.last()[1].toULongLong(), intent);
    QVERIFY(!raw.last()[4].toBool());
    QVERIFY(!raw.last()[5].toBool());
    QVERIFY(raw.last()[6].toString().contains("did not delete"));
    QTest::qWait(50);
    QCOMPARE(finished.size(), 1);
    QCOMPARE(session->error(), timeoutError);
    QCOMPARE(session->m_bookmarkState->quarantinedDeletionIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_bookmarkState->quarantinedDeletionIntent, quint64(0));
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
    cleanup.dismiss();
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void bookmarkDeletionAmbiguousResultQuarantinesSession() {
#ifdef Q_OS_UNIX
    QFETCH(bool, deleted);
    QFETCH(bool, mutationStarted);
    QFETCH(QString, error);
    QFETCH(QString, expectedProblem);
    QFETCH(bool, injectNewerMissingCatalogue);
    QFETCH(bool, identitylessMalformed);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    const auto url = session->documentUrl();
    QFile source(url.toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto diskBytes = source.readAll();
    source.close();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Last % mark");
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([this, oldPid] {
      if (session && session->engineProcessId() == oldPid) {
        ::kill(oldPid, SIGCONT);
        ::kill(oldPid, SIGKILL);
      }
    });
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkDeletionFinished),
        raw(session->m_engine,
            &lm::LibreOfficeEngine::bookmarkDeletionResult),
        saved(session.get(), &lm::DocumentSession::saved);

    QVERIFY(session->deleteBookmark(target, generation, epoch));
    const auto intent = session->m_bookmarkState->deletionIntent;
    QVERIFY(intent && session->bookmarkDeletionPending());
    emit session->m_engine->bookmarkDeletionResult(
        epoch - 1, intent, target, generation, true, true, {});
    emit session->m_engine->bookmarkDeletionResult(
        epoch, intent + 1, target, generation, true, true, {});
    emit session->m_engine->bookmarkDeletionResult(
        epoch, intent, QStringLiteral("LM First % mark"), generation, true,
        true, {});
    emit session->m_engine->bookmarkDeletionResult(
        epoch, intent, target, generation + 1, true, true, {});
    if (identitylessMalformed) {
      emit session->m_engine->bookmarkDeletionResult(
          epoch - 1, intent, {}, 0, false, true, error);
      emit session->m_engine->bookmarkDeletionResult(
          epoch, intent + 1, {}, 0, false, true, error);
    }
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->bookmarkDeletionPending());

    if (injectNewerMissingCatalogue) {
      auto changedNames = session->bookmarks();
      QVERIFY(changedNames.removeOne(target));
      emit session->m_engine->bookmarkCatalogue(
          epoch, generation + 1, changedNames, {});
      QTRY_COMPARE(session->bookmarkCatalogueGeneration(), generation + 1);
      QVERIFY(!session->bookmarks().contains(target));
    }

    emit session->m_engine->bookmarkDeletionResult(
        epoch, intent, identitylessMalformed ? QString() : target,
        identitylessMalformed ? 0 : generation, deleted, mutationStarted,
        error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QCOMPARE(finished.last()[4].toString(), expectedProblem);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QCOMPARE(session->m_bookmarkState->quarantinedDeletionIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(!session->bookmarkDeletionPending() &&
            !session->bookmarkDeletionAvailable());
    const auto saveCount = saved.size();
    session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();

    // The real helper request was queued before the synthetic terminal
    // receipt. Its late result must remain ignored by the quarantined session.
    const auto rawBeforeResume = raw.size();
    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() > rawBeforeResume, 12000);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->ready() && session->dirtyStateUnknown());

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_bookmarkState->quarantinedDeletionIntent, quint64(0));
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
    cleanup.dismiss();
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void bookmarkDeletionHelperFailureIsTerminal() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    open(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Last % mark");
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::bookmarkDeletionFinished);
    QVERIFY(session->deleteBookmark(target, generation, epoch));
    QVERIFY(session->bookmarkDeletionPending());
    QVERIFY(::kill(oldPid, SIGKILL) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!finished.last()[4].toString().isEmpty());
    QVERIFY(!session->bookmarkDeletionPending());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#else
    QSKIP("Helper failure injection is Unix-specific");
#endif
  }
  void literalSearchContractBounds() {
    QVERIFY(lm::validLiteralSearch("中文 alpha")); QVERIFY(lm::validLiteralSearch(" "));
    for (const auto &text : {QString(), QString(1025, 'x'), QString("a\nb"), QString("a\rb"), QString(QChar(0)), QString(QChar(0xd800))})
      QVERIFY(!lm::validLiteralSearch(text));
    const auto args = QJsonDocument::fromJson(lm::literalSearchArguments("中文 alpha", true, true)).object();
    QCOMPARE(args.value("SearchItem.Command").toObject(), (QJsonObject{{"type","short"},{"value",0}}));
    QCOMPARE(args.value("SearchItem.AlgorithmType2").toObject(), (QJsonObject{{"type","short"},{"value",1}}));
    QCOMPARE(args.value("SearchItem.TransliterateFlags").toObject().value("value").toInt(), 0x40000000);
    QCOMPARE(args.value("SearchItem.Backward").toObject().value("value"), QJsonValue(true));
    for (const auto &strict : {
             lm::literalSearchArguments("cafe", true, false, false, true),
             lm::literalFindAllArguments("cafe", false, false, false, true),
             lm::literalReplaceArguments("cafe", "Tea", false, false, false, true),
             lm::literalReplaceAllArguments("cafe", "Tea", false, false, false, true)}) {
      QCOMPARE(QJsonDocument::fromJson(strict).object()
                   .value("SearchItem.TransliterateFlags").toObject(),
               (QJsonObject{{"type", "long"}, {"value", 0x100}}));
    }
    QCOMPARE(lm::literalTransliterationFlags(true, true), 0);
    QVERIFY(lm::literalSelectionMatches("café", "cafe", true, false));
    QVERIFY(lm::literalSelectionMatches("Cafe\u0301", "cafe", false, false));
    QVERIFY(!lm::literalSelectionMatches("Café", "cafe", true, false));
    QVERIFY(!lm::literalSelectionMatches("café", "cafe", false, true));
    QVERIFY(!lm::literalSelectionMatches("decafé", "cafe", false, false));
    QVERIFY(!lm::literalSelectionMatches("\u0301", "\u0300", false, false));
    QVERIFY(!lm::literalSelectionMatches(QString(8193, QChar(0x0301)), "a", false, false));
    const auto findAllArgs = QJsonDocument::fromJson(
        lm::literalFindAllArguments("\u4e2d\u6587 alpha", true)).object();
    QCOMPARE(findAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(findAllArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(false));
    QCOMPARE(findAllArgs.value("SearchItem.TransliterateFlags")
                 .toObject()
                 .value("value")
                 .toInt(),
             0x40000000);
    QVERIFY(lm::literalFindAllArguments({}, false).isEmpty());
    const auto regexpFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("Alpha[0-9]+", true, false, false, false, true)).object();
    const auto searchItem = [&](const QString &key) {
      return regexpFindAll.value("SearchItem." + key).toObject();
    };
    QCOMPARE(searchItem("SearchString"),
             (QJsonObject{{"type", "string"}, {"value", "Alpha[0-9]+"}}));
    QCOMPARE(searchItem("Command"), (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(searchItem("AlgorithmType"), (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(searchItem("AlgorithmType2"), (QJsonObject{{"type", "short"}, {"value", 2}}));
    QVERIFY(lm::literalFindAllArguments("Alpha[0-9]+", true, true,
                                        false, false, true).isEmpty());
    QVERIFY(lm::literalSearchArgumentsForCommand("Alpha[0-9]+", false, true, 0,
                                                 false, true, false, true).isEmpty());
    const auto scopedRegexFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("Alpha[0-9]+", true, false, true, false, true)).object();
    QVERIFY(!scopedRegexFindAll.isEmpty());
    QCOMPARE(scopedRegexFindAll.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    for (const auto &arguments : {
             lm::literalSearchArguments("cat", false, false, true),
             lm::literalFindAllArguments("cat", false, true),
             lm::literalReplaceArguments("cat", "DOG", false, false, true),
             lm::literalReplaceAllArguments("cat", "DOG", false, true)}) {
      const auto flags = QJsonDocument::fromJson(arguments)
                             .object().value("SearchItem.SearchFlags").toObject();
      QCOMPARE(flags.value("type").toString(), QString("long"));
      QCOMPARE(flags.value("value").toInt(), 0x10);
    }
    const auto scopedFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("target", true, true, true)).object();
    QCOMPARE(scopedFindAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1810}}));
    QVERIFY(lm::literalSearchArgumentsForCommand("target", false, true, 0,
                                                 false, true).isEmpty());
    const auto scopedArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("target", "CHANGED", true, true, true))
                                .object();
    QCOMPARE(scopedArgs.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1810}}));
    QVERIFY(lm::literalReplacementArguments("target", "CHANGED", false, true,
                                            2, false, true).isEmpty());
    QVERIFY(lm::validLiteralReplacement(QString()));
    QVERIFY(lm::validLiteralReplacement(QStringLiteral("替换 Beta")));
    for (const auto &text : {QString(1025, 'x'), QString("a\nb"),
                             QString("a\rb"), QString(QChar(0)),
                             QString(QChar(0xd800))})
      QVERIFY(!lm::validLiteralReplacement(text));
    const auto replaceArgs = QJsonDocument::fromJson(
        lm::literalReplaceArguments("中文 alpha", "替换 Beta", true, true))
                                 .object();
    QCOMPARE(replaceArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(replaceArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "替换 Beta"}}));
    QCOMPARE(replaceArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(true));
    const auto replaceAllArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("中文 alpha", "替换 Beta", false))
                                    .object();
    QCOMPARE(replaceAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(replaceAllArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(false));
    QCOMPARE(replaceAllArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "替换 Beta"}}));
    const auto regexReplaceArgs = QJsonDocument::fromJson(
        lm::literalReplaceArguments("(Alpha)([0-9]+)", "$2-$1", true, true,
                                    false, false, true)).object();
    QCOMPARE(regexReplaceArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "$2-$1"}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(true));
    const auto regexReplaceAllArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "", false, false,
                                       false, false, true)).object();
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", ""}}));
    QVERIFY(lm::literalReplaceArguments("Alpha[0-9]+", "$0", false, true, true,
                                        false, true).isEmpty());
    QVERIFY(lm::literalReplacementArguments("Alpha[0-9]+", "$0", false, true, 2,
                                            false, true, false, true).isEmpty());
    QVERIFY(lm::literalReplaceAllArguments("Alpha[0-9]+", "$0", true, true,
                                           false, false, true).isEmpty());
    QVERIFY(lm::literalReplaceAllArguments("Alpha[0-9]+", "$0", true, true,
                                           true, false, true).isEmpty());
    const auto scopedRegexReplaceAll = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "$2-$1", true, false,
                                       true, false, true)).object();
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "$2-$1"}}));
    const auto scopedRegexEmptyAll = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "", true, false,
                                       true, false, true)).object();
    QCOMPARE(scopedRegexEmptyAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    QCOMPARE(scopedRegexEmptyAll.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", ""}}));
    QVERIFY(lm::literalReplaceArguments({}, "replacement", false, false)
                .isEmpty());
    QVERIFY(lm::literalReplaceArguments("query", QString(1025, 'x'),
                                        false, false)
                .isEmpty());
    QCOMPARE(lm::literalTextSelectionBounds("1418, 1418, 586, 280"),
             QRectF(1418, 1418, 586, 280));
    QCOMPARE(lm::literalTextSelectionBounds(
                 "1418, 1418, 586, 280; 1418, 1698, 200, 280"),
             QRectF(1418, 1418, 586, 560));
    QCOMPARE(lm::literalTextSelectionBounds(
                 "1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"),
             QRectF(1417, 1694, 9973, 551));
    for (const auto &badSelection : QList<QByteArray>{
             "", "EMPTY", "1417, 1970, 9973, 0", "1417, 1970, 0, 275",
             "-1, 1418, 100, 200", "2147483647, 1970, 1, 10",
             QByteArray(65537, 'x')})
      QVERIFY(lm::literalTextSelectionBounds(badSelection).isEmpty());
    const QByteArray payload = R"({"searchString":"alpha","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1418, 1418, 586, 280;1418,1698,200,280"}]})";
    QCOMPARE(lm::literalSearchRectangle(payload,"alpha"),QRectF(1418,1418,586,560));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"}]})",
                 "^$"),
             QRectF(1417, 1694, 9973, 551));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"90000,90000,50,0; 1417,1694,0,275; 1418,1694,9972,275"}]})",
                 "^$"),
             QRectF(1418, 1694, 9972, 275));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1418, 1418, 586, 280; 1418, 1698, 0, 280"}]})",
                 "^$"),
             QRectF(1418, 1418, 586, 280));
    for (const auto &bad : QList<QByteArray>{"{}",QByteArray(payload).replace("alpha","different"),
        QByteArray(payload).replace("\"false\"","\"true\""),QByteArray(payload).replace("\"0\"","\"1\""),
        QByteArray(payload).replace("586","-1"),QByteArray(payload).replace("586","9999999999999"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 9973, 0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 0, 275"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 9973, 0; 1418, 1694, 0, 275; 0, 0, 0, 0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;-1,1970,50,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,-1,50,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,1970,-1,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,1970,0,-1"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;2147483647,1970,1,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;9999999999999,1970,0,0"),
        QByteArray(65537,'x')})
      QVERIFY(lm::literalSearchRectangle(bad,"alpha").isEmpty());
    const QByteArray allPayload = R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280"},{"part":"0","rectangles":"2064,1418,520,280;2064,1698,100,200"},{"part":"0","rectangles":"3680,1418,586,280"}]})";
    const auto all = lm::literalFindAllSelection(allPayload, "alpha");
    QVERIFY(all.valid); QCOMPARE(all.count, 3);
    QCOMPARE(all.bounds, QRectF(1418, 1418, 2848, 480));
    const auto mixedAll = lm::literalFindAllSelection(
        R"({"searchString":"^$","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"},{"part":"0","rectangles":"90000, 90000, 50, 0; 1417, 2800, 0, 275; 1418, 2800, 9972, 275"}]})",
        "^$");
    QVERIFY(mixedAll.valid); QCOMPARE(mixedAll.count, 2);
    QCOMPARE(mixedAll.bounds, QRectF(1417, 1694, 9973, 1381));
    for (const auto &bad : QList<QByteArray>{
             "{}", QByteArray(allPayload).replace("alpha", "different"),
             QByteArray(allPayload).replace("\"true\"", "\"false\""),
             QByteArray(allPayload).replace("\"0\"", "\"1\""),
             QByteArray(allPayload).replace("586", "-1"),
             QByteArray(allPayload).replace("586", "2147483647"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417,1970,9973,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417,1970,0,275"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280"},{"part":"0","rectangles":"1417,1970,9973,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;1417,1970,-1,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;1417,1970,0,-1"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;-1,1970,50,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;2147483647,1970,1,0"}]})"),
             QByteArray(65537, 'x')}) {
      const auto parsed = lm::literalFindAllSelection(bad, "alpha");
      QVERIFY(!parsed.valid); QCOMPARE(parsed.count, 0);
      QVERIFY(parsed.bounds.isEmpty());
    }
  }
  void literalSearchMalformedReceipt() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"));barrier();
    QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy results(session.get(),&lm::DocumentSession::findFinished);
    const auto epoch=session->documentEpoch();QVERIFY(session->findLiteral("alpha",false,false,epoch));
    const auto ticket=session->m_findTicket;
    // Deterministic transport fault, explicitly not an observed native callback.
    emit session->m_engine->literalSearchResult(epoch-1,ticket,true,"Alpha",QRectF(1,1,20,20),{});
    emit session->m_engine->literalSearchResult(epoch,ticket+1,true,"Alpha",QRectF(1,1,20,20),{});
    QTest::qWait(30);QVERIFY(session->findPending() && results.isEmpty());
    emit session->m_engine->literalSearchResult(epoch,ticket,true,"Alpha",{},{});
    QTRY_COMPARE(results.size(),1);QVERIFY(results.last()[5].toString().contains("Malformed"));
    QVERIFY(!session->findAvailable() && !session->findPending() && !session->dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);barrier();QCOMPARE(results.size(),1);QVERIFY(!session->dirty());
#endif
  }
  void literalFindAllMalformedReceipt() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy results(session.get(), &lm::DocumentSession::findAllFinished);
    const auto epoch = session->documentEpoch();
    QVERIFY(session->findAllLiteral("alpha", false, epoch));
    const auto ticket = session->m_findTicket;
    emit session->m_engine->literalFindAllResult(
        epoch - 1, ticket, 3, QRectF(1, 1, 20, 20), {});
    emit session->m_engine->literalFindAllResult(
        epoch, ticket + 1, 3, QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(session->findPending() && results.isEmpty());
    emit session->m_engine->literalFindAllResult(
        epoch, ticket, 3, QRectF(), {}, true);
    QTRY_COMPARE(results.size(), 1);
    QVERIFY(results.last()[4].toString().contains("Malformed"));
    QVERIFY(!session->findAvailable() && !session->findPending() &&
            !session->dirty());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    barrier();
    QCOMPARE(results.size(), 1);
    QVERIFY(!session->dirty());
#endif
  }
  void literalDiacriticCompatibilityGuard() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("search validation.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    QVERIFY(session->diacriticSearchSupported());
    emit session->m_engine->literalSearchCapabilities(epoch, true, true, true, false, true, true, true);
    QTRY_VERIFY(!session->diacriticSearchSupported());
    emit session->m_engine->literalSearchCapabilities(epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->findLiteral("alpha", false, false, epoch, false, true));
    QVERIFY(!session->findAllLiteral("alpha", false, epoch, false, false, 0, {}, true));
    QVERIFY(!session->replaceAllLiteral("alpha", "tea", false, epoch,
                                        session->textContextGeneration(), false, false, {}, true));
    QVERIFY(!session->findPending() && !session->literalReplacePending() && !session->dirty());
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha"));
    QVERIFY(found.last()[5].toString().isEmpty() && !session->dirty());
  }
  void regularExpressionCompatibilityGuard() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("search validation.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    QVERIFY(session->regularExpressionSearchSupported());
    QVERIFY(session->regularExpressionReplaceSupported());
    QVERIFY(session->scopedRegularExpressionSupported());
    // A mixed installation's older helper sends no regex capability. Its
    // literal search path must remain usable and never misinterpret a pattern.
    emit session->m_engine->literalSearchCapabilities(epoch, true, true, true, true, false, false, false);
    QTRY_VERIFY(!session->regularExpressionSearchSupported() &&
                !session->regularExpressionReplaceSupported() &&
                !session->scopedRegularExpressionSupported());
    emit session->m_engine->literalSearchCapabilities(epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->findRegularExpression("alpha", false, false, epoch));
    QVERIFY(!session->findAllRegularExpression("alpha", false, epoch));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "Alpha", "BETA", true, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->replaceAllRegularExpression(
        "Alpha", "BETA", true, epoch, session->textContextGeneration()));
    QVERIFY(!session->findPending() && !session->literalReplacePending() && !session->dirty());
    QSignalSpy result(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(result.size(), 1, 10000);
    QCOMPARE(result.last()[3].toString(), QString("Alpha"));
    QVERIFY(result.last()[5].toString().isEmpty() && !session->dirty());

    // A mixed helper from the earlier Find-only milestone reports regex Find
    // without regex Replace. Keep regex Find working while rejecting Replace.
    emit session->m_engine->literalSearchCapabilities(
        epoch, true, true, true, true, true, false, false);
    QTRY_VERIFY(session->regularExpressionSearchSupported() &&
                !session->regularExpressionReplaceSupported() &&
                !session->scopedRegularExpressionSupported());
    QVERIFY(session->findRegularExpression("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(result.size(), 2, 10000);
    QCOMPARE(result.last()[3].toString(), QString("alpha"));
    QVERIFY(result.last()[2].toBool() && session->findMatchTicket() > 0);
    QVERIFY(!session->replaceCurrentRegularExpression(
        "alpha", "BETA", false, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->replaceAllRegularExpression(
        "alpha", "BETA", false, epoch, session->textContextGeneration()));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->literalReplacePending() && !session->dirty());

    // A mixed helper from the unscoped regex Replace milestone reports all
    // existing regex/scoped flags except scopedRegularExpressionSupported.
    emit session->m_engine->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x1000);
    barrier();
    QTRY_VERIFY(session->literalScopedFindAllAvailable() &&
                session->literalScopedReplaceAvailable());
    emit session->m_engine->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, false);
    QTRY_VERIFY(!session->scopedRegularExpressionSupported());
    QVERIFY(session->regularExpressionSearchSupported() &&
            session->regularExpressionReplaceSupported() &&
            session->literalScopedFindAllAvailable() &&
            session->literalScopedReplaceAvailable());
    emit session->m_engine->literalSearchCapabilities(
        epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->scopedRegularExpressionSupported());
    const auto scopeGen = session->textContextGeneration();
    const auto scopeCaret = session->caret();
    QVERIFY(!session->findAllRegularExpression(
        "alpha", false, epoch, false, true, scopeGen, scopeCaret));
    QVERIFY(!session->replaceAllRegularExpression(
        "alpha", "BETA", false, epoch, scopeGen, false, true, scopeCaret));
    QVERIFY(!session->findPending() && !session->literalReplacePending() &&
            !session->dirty());
    QSignalSpy findAllSpy(session.get(), &lm::DocumentSession::findAllFinished);
    QVERIFY(session->findAllRegularExpression("alpha", false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 1, 10000);
    QVERIFY(findAllSpy.last()[2].toInt() >= 1 && !session->dirty());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x1000);
    barrier();
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QVERIFY(session->findAllLiteral("alpha", false, epoch, false, true,
                                    session->textContextGeneration(),
                                    session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 2, 10000);
    QVERIFY(findAllSpy.last()[2].toInt() >= 1 && !session->dirty());
    emit session->m_engine->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported());
  }
  void literalReplaceMalformedReceipt() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto epoch = session->documentEpoch();
    const auto matchTicket = session->findMatchTicket();
    const auto intent = session->markEdited();
    session->m_literalReplaceIntent = intent;
    session->m_literalReplaceSourceMatchTicket = matchTicket;
    session->m_literalReplaceSearch = "alpha";
    session->m_literalReplaceMatchCase = false;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    emit session->m_engine->literalReplaceResult(
        epoch - 1, intent, matchTicket, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent + 1, matchTicket, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent, matchTicket + 1, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // A next-match claim without geometry is malformed. Preserve dirty state:
    // this injected transport result cannot prove that native mutation did not
    // occur.
    emit session->m_engine->literalReplaceResult(
        epoch, intent, matchTicket, true, true, "alpha", {}, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[6].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void literalReplaceAllMalformedReceipt() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto intent = session->markEdited();
    session->m_literalReplaceIntent = intent;
    session->m_literalReplaceAll = true;
    session->m_literalReplaceSearch = "alpha";
    session->m_literalReplaceMatchCase = false;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::literalReplaceAllFinished);
    emit session->m_engine->literalReplaceResult(
        epoch - 1, intent, 0, true, false, {}, {}, {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent + 1, 0, true, false, {}, {}, {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent, 1, true, false, {}, {}, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // Replace All never returns next-match geometry. An injected continuation
    // claim cannot prove the mutation boundary and must preserve dirty-unknown.
    emit session->m_engine->literalReplaceResult(
        epoch, intent, 0, true, true, "alpha", QRectF(1, 1, 20, 20), {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[2].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending());
    QVERIFY(!session->literalReplaceAllAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void regularExpressionReplaceMalformedReceipt() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("regular expression search.odt"));
    barrier();
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true,
                                           session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto epoch = session->documentEpoch();
    const auto matchTicket = session->findMatchTicket();
    const auto intent = session->markEdited();
    session->m_literalReplaceIntent = intent;
    session->m_literalReplaceSourceMatchTicket = matchTicket;
    session->m_literalReplaceSearch = "(Alpha)([0-9]+)";
    session->m_literalReplaceMatchCase = true;
    session->m_literalReplaceRegularExpression = true;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    emit session->m_engine->literalReplaceResult(
        epoch - 1, intent, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent + 1, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    emit session->m_engine->literalReplaceResult(
        epoch, intent, matchTicket + 1, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // A valid next-match substring ("Alpha34" != pattern "(Alpha)([0-9]+)")
    // must be accepted rather than rejected by literalSelectionMatches.
    emit session->m_engine->literalReplaceResult(
        epoch, intent, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.last()[2].toBool() && finished.last()[3].toBool(),
             qPrintable(finished.last()[6].toString()));
    QCOMPARE(finished.last()[4].toString(), QString("Alpha34"));
    QVERIFY(session->findMatchTicket() > matchTicket);
    QVERIFY(!session->literalReplacePending());

    const auto nextTicket = session->findMatchTicket();
    const auto badIntent = session->markEdited();
    session->m_literalReplaceIntent = badIntent;
    session->m_literalReplaceSourceMatchTicket = nextTicket;
    session->m_literalReplaceSearch = "(Alpha)([0-9]+)";
    session->m_literalReplaceMatchCase = true;
    session->m_literalReplaceRegularExpression = true;
    emit session->m_engine->literalReplaceResult(
        epoch, badIntent, nextTicket, true, true, "Alpha34", {}, {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(finished.last()[6].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending() && !session->literalReplaceAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void workerMalformedSearchReplaceDoesNotStallIpc() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("regular expression search.odt"));
    barrier();
    const auto pidBefore = session->engineProcessId();
    const auto epoch = session->documentEpoch();
    const auto text = session->surroundingText();
    const int cursor = session->cursorPosition();
    const int anchor = session->anchorPosition();
    const auto gen = session->textContextGeneration();
    auto *engine = session->m_engine;
    QVERIFY(pidBefore > 0 && engine);
    QVERIFY(session->findAvailable() && session->regularExpressionSearchSupported());

    QSignalSpy searchSpy(engine, &lm::LibreOfficeEngine::literalSearchResult);
    QSignalSpy findAllSpy(engine, &lm::LibreOfficeEngine::literalFindAllResult);
    QSignalSpy unchangedSpy(engine, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy replaceSpy(engine, &lm::LibreOfficeEngine::literalReplaceResult);
    QSignalSpy exportSpy(engine, &lm::LibreOfficeEngine::exportedPdf);
    const auto sendRaw = [engine](lm::Message type, const QVariantMap &payload) {
      QMetaObject::invokeMethod(
          engine, [engine, type, payload] { engine->send(type, payload); },
          Qt::BlockingQueuedConnection);
    };

    // Message::LiteralSearch invalid option rejections on worker thread.
    sendRaw(lm::Message::LiteralSearch,
            {{"text", QStringLiteral("Alpha")},
             {"ticket", quint64(9101)},
             {"matchDiacritics", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(searchSpy.size(), 1, 5000);
    QCOMPARE(searchSpy.last()[0].toULongLong(), epoch);
    QCOMPARE(searchSpy.last()[1].toULongLong(), quint64(9101));
    QVERIFY(!searchSpy.last()[2].toBool());
    QVERIFY(searchSpy.last()[5].toString().contains("diacritic"));
    barrier();

    sendRaw(lm::Message::LiteralSearch,
            {{"text", QStringLiteral("Alpha")},
             {"ticket", quint64(9102)},
             {"regularExpression", 1}});
    QTRY_COMPARE_WITH_TIMEOUT(searchSpy.size(), 2, 5000);
    QCOMPARE(searchSpy.last()[1].toULongLong(), quint64(9102));
    QVERIFY(!searchSpy.last()[2].toBool());
    QVERIFY(searchSpy.last()[5].toString().contains("regular expression"));
    barrier();

    // Message::LiteralFindAll invalid option/scope rejections on worker thread.
    sendRaw(lm::Message::LiteralFindAll,
            {{"text", QStringLiteral("Alpha")},
             {"ticket", quint64(9103)},
             {"matchDiacritics", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 1, 5000);
    QCOMPARE(findAllSpy.last()[1].toULongLong(), quint64(9103));
    QCOMPARE(findAllSpy.last()[2].toInt(), 0);
    QVERIFY(findAllSpy.last()[4].toString().contains("diacritic"));
    barrier();

    sendRaw(lm::Message::LiteralFindAll,
            {{"text", QStringLiteral("Alpha")},
             {"ticket", quint64(9104)},
             {"regularExpression", 1}});
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 2, 5000);
    QCOMPARE(findAllSpy.last()[1].toULongLong(), quint64(9104));
    QCOMPARE(findAllSpy.last()[2].toInt(), 0);
    QVERIFY(findAllSpy.last()[4].toString().contains("regular expression"));
    barrier();

    sendRaw(lm::Message::LiteralFindAll,
            {{"text", QStringLiteral("Alpha")},
             {"ticket", quint64(9105)},
             {"selectionScope", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 3, 5000);
    QCOMPARE(findAllSpy.last()[1].toULongLong(), quint64(9105));
    QCOMPARE(findAllSpy.last()[2].toInt(), 0);
    QVERIFY(findAllSpy.last()[4].toString().contains("selection scope"));
    barrier();

    // Message::LiteralReplace invalid/mutually-exclusive option rejections.
    sendRaw(lm::Message::LiteralReplace,
            {{"all", true},
             {"text", QStringLiteral("(Alpha)([0-9]+)")},
             {"replacement", QStringLiteral("X")},
             {"matchCase", true},
             {"wholeWords", true},
             {"selectionOnly", false},
             {"regularExpression", true},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"intent", quint64(9106)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 1, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 1, 5000);
    QCOMPARE(unchangedSpy.last()[1].toULongLong(), quint64(9106));
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9106));
    QVERIFY(!replaceSpy.last()[3].toBool() && !replaceSpy.last()[4].toBool());
    QVERIFY(!replaceSpy.last()[7].toString().isEmpty());
    barrier();

    sendRaw(lm::Message::LiteralReplace,
            {{"all", false},
             {"text", QStringLiteral("Alpha")},
             {"replacement", QStringLiteral("Beta")},
             {"matchCase", true},
             {"wholeWords", false},
             {"selectionOnly", true},
             {"regularExpression", false},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"matchTicket", quint64(1)},
             {"intent", quint64(9107)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 2, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 2, 5000);
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9107));
    QCOMPARE(replaceSpy.last()[2].toULongLong(), quint64(1));
    QVERIFY(!replaceSpy.last()[3].toBool() && !replaceSpy.last()[4].toBool());
    QVERIFY(!replaceSpy.last()[7].toString().isEmpty());
    barrier();

    // Worker-side scope rejection when selectionOnly+regularExpression arrives
    // with no active native selection / empty scopeCaret.
    sendRaw(lm::Message::LiteralReplace,
            {{"all", true},
             {"text", QStringLiteral("Alpha")},
             {"replacement", QStringLiteral("Beta")},
             {"matchCase", true},
             {"wholeWords", false},
             {"selectionOnly", true},
             {"regularExpression", true},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"intent", quint64(9108)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 3, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 3, 5000);
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9108));
    QVERIFY(!replaceSpy.last()[3].toBool());
    barrier();

    // worker_main.cpp rejections for selectionOnly && !all and wholeWords && regularExpression.
    sendRaw(lm::Message::LiteralReplace,
            {{"all", false},
             {"text", QStringLiteral("Alpha")},
             {"replacement", QStringLiteral("Beta")},
             {"matchCase", true},
             {"wholeWords", false},
             {"selectionOnly", true},
             {"regularExpression", true},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"matchTicket", quint64(1)},
             {"intent", quint64(9118)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 4, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 4, 5000);
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9118));
    QVERIFY(!replaceSpy.last()[3].toBool() && !replaceSpy.last()[4].toBool());
    QVERIFY(replaceSpy.last()[7].toString().contains("rejected before mutation"));
    barrier();

    sendRaw(lm::Message::LiteralReplace,
            {{"all", true},
             {"text", QStringLiteral("Alpha")},
             {"replacement", QStringLiteral("Beta")},
             {"matchCase", true},
             {"wholeWords", true},
             {"selectionOnly", true},
             {"regularExpression", true},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"intent", quint64(9119)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 5, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 5, 5000);
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9119));
    QVERIFY(!replaceSpy.last()[3].toBool() && !replaceSpy.last()[4].toBool());
    QVERIFY(replaceSpy.last()[7].toString().contains("rejected before mutation"));
    barrier();

    sendRaw(lm::Message::LiteralReplace,
            {{"all", true},
             {"text", QStringLiteral("Alpha")},
             {"replacement", QStringLiteral("Beta")},
             {"matchCase", true},
             {"matchDiacritics", QStringLiteral("bad")},
             {"expectedText", text},
             {"cursor", cursor},
             {"anchor", anchor},
             {"generation", gen},
             {"intent", quint64(9109)}});
    QTRY_COMPARE_WITH_TIMEOUT(unchangedSpy.size(), 6, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(replaceSpy.size(), 6, 5000);
    QCOMPARE(replaceSpy.last()[1].toULongLong(), quint64(9109));
    QVERIFY(!replaceSpy.last()[3].toBool());
    barrier();

    // Message::ExportPdf invalid option type rejections on worker thread.
    sendRaw(lm::Message::ExportPdf,
            {{"request", quint64(9110)},
             {"path", work.path() + "/rejected-lossless.pdf"},
             {"losslessImages", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 1, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9110));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    sendRaw(lm::Message::ExportPdf,
            {{"request", quint64(9111)},
             {"path", work.path() + "/rejected-quality.pdf"},
             {"jpegQuality", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 2, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9111));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    sendRaw(lm::Message::ExportPdf,
            {{"request", quint64(9112)},
             {"path", work.path() + "/rejected-dpi.pdf"},
             {"imageResolutionDpi", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 3, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9112));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    QCOMPARE(session->engineProcessId(), pidBefore);
    QVERIFY(session->ready() && !session->dirty());
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findRegularExpression(QStringLiteral("(Alpha)([0-9]+)"),
                                           false, true, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QVERIFY(!session->dirty());
    session->close(true);
  }
  void literalSearchAvailabilityBinding() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly search.odt"));
    barrier();
    QVERIFY(session->readOnly());
    QTRY_VERIFY(session->findAvailable());
    QFile source(session->documentUrl().toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto original = source.readAll();
    source.close();
#ifdef Q_OS_UNIX
    const auto text = session->surroundingText();
    const auto cursor = session->cursorPosition();
    const auto epoch = session->documentEpoch();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QQmlEngine qml;
    qml.rootContext()->setContextProperty("documentSession", session.get());
    QQmlComponent component(&qml);
    component.setData("import QtQml\nQtObject { property bool available: documentSession.findAvailable }", QUrl());
    std::unique_ptr<QObject> first(component.create());
    QVERIFY2(first, qPrintable(component.errorString()));
    QVERIFY(first->property("available").toBool());
    auto *engine = session->m_engine;
    // Explicitly injected callback transitions on a real readonly document.
    // Pausing the owned helper makes notification failures deterministic.
    QMetaObject::invokeMethod(engine, [engine, epoch] {
      emit engine->textContext(epoch, {}, -1);
    }, Qt::BlockingQueuedConnection);
    QTRY_VERIFY(!session->textContextValid());
    QVERIFY(!session->findAvailable());
    QVERIFY(!first->property("available").toBool());
    std::unique_ptr<QObject> second(component.create());
    QVERIFY2(second, qPrintable(component.errorString()));
    QVERIFY(!second->property("available").toBool());
    const auto restored = QJsonDocument(QJsonObject{{"content", text}, {"start", "-1"}, {"end", "-1"}})
                              .toJson(QJsonDocument::Compact);
    QSignalSpy contexts(session.get(), &lm::DocumentSession::textContextChanged);
    QMetaObject::invokeMethod(engine, [engine, epoch, restored, cursor] {
      emit engine->textContext(epoch - 1, restored, cursor);
    }, Qt::BlockingQueuedConnection);
    QTest::qWait(30);
    QVERIFY(contexts.isEmpty() && !session->findAvailable());
    QVERIFY(!first->property("available").toBool() && !second->property("available").toBool());
    QMetaObject::invokeMethod(engine, [engine, epoch, restored, cursor] {
      emit engine->textContext(epoch, restored, cursor);
    }, Qt::BlockingQueuedConnection);
    QTRY_VERIFY(session->textContextValid());
    QVERIFY(session->findAvailable());
    QVERIFY(first->property("available").toBool() && second->property("available").toBool());
    QVERIFY(!session->dirty());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    barrier();
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("中文查找", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QVERIFY(!session->dirty());
#endif
    session->close(true);
    QVERIFY(!session->ready() && !session->findPending());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), original);
  }
  void sectionRenameAmbiguousResultQuarantinesSession_data() {
    QTest::addColumn<bool>("renamed");
    QTest::addColumn<QString>("previousName");
    QTest::addColumn<QString>("error");
    QTest::newRow("malformed-success")
        << true << QStringLiteral("Requested Section") << QString();
    QTest::newRow("worker-timeout")
        << false << QString()
        << QStringLiteral(
               "Section rename timed out; unsaved state remains protected");
  }
  void sectionRenameAmbiguousResultQuarantinesSession() {
    QFETCH(bool, renamed);
    QFETCH(QString, previousName);
    QFETCH(QString, error);
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    const auto url = session->documentUrl();
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto diskBytes = file.readAll();
    file.close();
    const auto oldPid = session->engineProcessId();
    const auto epoch = session->documentEpoch();
    const auto requested = QStringLiteral("Requested Section");
    const auto intent = session->markEdited();
    session->m_sectionState->renameIntent = intent;
    session->m_sectionState->renameName = requested;
    session->m_sectionState->renameDeadline->start(60000);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::sectionRenameFinished),
        saved(session.get(), &lm::DocumentSession::saved);

    // Deterministic transport fault: accepted-looking malformed success and a
    // worker timeout are both inconclusive mutation boundaries. Neither may
    // leave Save or later commands available on the same helper.
    emit session->m_engine->sectionRenameResult(
        epoch, intent, previousName, requested, renamed, error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(session->m_sectionState->renameBlocked);
    QVERIFY(!session->sectionRenamePending() &&
            !session->sectionRenameAvailable());
    const auto saveCount = saved.size();
    session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->recoveryRequired() && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();
    session->close(true);
  }
  void sectionRenameTimeoutQuarantinesLateWorker() {
#ifdef Q_OS_UNIX
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished),
        finished(session.get(), &lm::DocumentSession::sectionRenameFinished),
        saved(session.get(), &lm::DocumentSession::saved),
        commands(session.get(), &lm::DocumentSession::commandResult),
        rawResult(session->m_engine,
                  &lm::LibreOfficeEngine::sectionRenameResult);
    const auto originalName = QStringLiteral("Timeout Section 中文");
    QVERIFY(session->insertSection(originalName, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY2(inserted.last()[3].toBool(),
             qPrintable(inserted.last()[4].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto url = session->documentUrl();
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto diskBytes = file.readAll();
    file.close();

    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([this, oldPid] {
      if (session && session->engineProcessId() == oldPid) {
        ::kill(oldPid, SIGCONT);
        ::kill(oldPid, SIGKILL);
      }
    });
    const auto epoch = session->documentEpoch();
    const auto requested = QStringLiteral("Late Rename Must Be Quarantined");
    QVERIFY(session->renameOnlySection(requested, epoch));
    const auto intent = session->m_sectionState->renameIntent;
    QVERIFY(intent && session->sectionRenamePending());
    // Exercise the real application timeout handler without spending the
    // production 16-second budget.  The stopped helper cannot have completed.
    session->m_sectionState->renameDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 2000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(!session->sectionRenamePending());

    const auto savedBefore = saved.size();
    const auto commandsBefore = commands.size();
    session->save();
    QCOMPARE(saved.size(), savedBefore + 1);
    QVERIFY(!saved.last()[0].toBool());
    session->command(".uno:Undo");
    session->command(".uno:Redo");
    session->paste("must not dispatch while quarantined");
    QTest::qWait(50);
    QCOMPARE(commands.size(), commandsBefore);
    QVERIFY(!session->renameOnlySection(QStringLiteral("second"), epoch));

    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(rawResult.size(), 1, 20000);
    QCOMPARE(rawResult.last()[0].toULongLong(), epoch);
    QCOMPARE(rawResult.last()[1].toULongLong(), intent);
    QCOMPARE(rawResult.last()[3].toString(), requested);
    QVERIFY2(rawResult.last()[4].toBool(),
             qPrintable(rawResult.last()[5].toString()));
    QTest::qWait(100);
    QCOMPARE(finished.size(), 1); // Late result is not a second UI receipt.
    QVERIFY(!session->ready() && session->recoveryRequired());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->recoveryRequired() && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();
    cleanup.dismiss();
    session->close(true);
#else
    QSKIP("Actual helper delay/recovery signals require Unix");
#endif
  }
  void sectionRemovalAmbiguousResultQuarantinesSession_data() {
    QTest::addColumn<QString>("previousName");
    QTest::addColumn<bool>("removed");
    QTest::addColumn<bool>("mutationStarted");
    QTest::addColumn<QString>("error");
    QTest::addColumn<QString>("expectedProblem");
    QTest::addColumn<bool>("quarantined");
    QTest::newRow("malformed-success")
        << QString() << true << true << QString()
        << QStringLiteral("Malformed section removal result") << true;
    QTest::newRow("staged-failure")
        << QStringLiteral("Requested Section") << false << true
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << true;
    QTest::newRow("timeout-before-native-phase-known")
        << QString() << false << false
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << true;
    QTest::newRow("timeout-after-mutation-without-name")
        << QString() << false << true
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << QStringLiteral(
               "Section removal timed out; unsaved state remains protected")
        << true;
    QTest::newRow("unsupported-dialog-contract-confirmed-unchanged")
        << QString() << false << false
        << QStringLiteral(
               "LibreOffice returned an unsupported section-removal dialog contract")
        << QStringLiteral(
               "LibreOffice returned an unsupported section-removal dialog contract")
        << false;
    QTest::newRow("unsupported-dialog-contract-ambiguous")
        << QString() << false << true
        << QStringLiteral(
               "LibreOffice returned an unsupported section-removal dialog contract")
        << QStringLiteral(
               "LibreOffice returned an unsupported section-removal dialog contract")
        << true;
    QTest::newRow("ambiguous-missing-context")
        << QString() << false << true << QStringLiteral("Arbitrary failure")
        << QStringLiteral("Malformed section removal result") << true;
    QTest::newRow("arbitrary-safe-flag-must-not-fail-open")
        << QString() << false << false << QStringLiteral("Arbitrary failure")
        << QStringLiteral("Malformed section removal result") << true;
  }
  void sectionRemovalAmbiguousResultQuarantinesSession() {
    QFETCH(QString, previousName);
    QFETCH(bool, removed);
    QFETCH(bool, mutationStarted);
    QFETCH(QString, error);
    QFETCH(QString, expectedProblem);
    QFETCH(bool, quarantined);
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    const auto url = session->documentUrl();
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto diskBytes = file.readAll();
    file.close();
    const auto oldPid = session->engineProcessId();
    const auto epoch = session->documentEpoch();
    const auto intent = session->markEdited();
    session->m_sectionState->removalIntent = intent;
    session->m_sectionState->removalDeadline->start(60000);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::sectionRemovalFinished),
        saved(session.get(), &lm::DocumentSession::saved);

    emit session->m_engine->sectionRemovalResult(
        epoch - 1, intent, QStringLiteral("Stale Section"), true, true, {});
    emit session->m_engine->sectionRemovalResult(
        epoch, intent + 1, QStringLiteral("Late Section"), true, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->sectionRemovalPending());
    emit session->m_engine->sectionRemovalResult(
        epoch, intent, previousName, removed, mutationStarted, error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[1].toBool());
    QCOMPARE(finished.last()[2].toString(), expectedProblem);
    if (!quarantined) {
      QVERIFY(session->ready() && !session->recoveryRequired());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!session->m_sectionState->removalBlocked &&
              !session->sectionRemovalPending());
      QVERIFY(file.open(QIODevice::ReadOnly));
      QCOMPARE(file.readAll(), diskBytes);
      file.close();
      const auto saveCount = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      session->close(true);
      return;
    }
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(session->m_sectionState->removalBlocked);
    QVERIFY(!session->sectionRemovalPending() &&
            !session->sectionRemovalAvailable());
    const auto saveCount = saved.size();
    session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->recoveryRequired() && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();
    session->close(true);
  }
  void sectionRemovalTimeoutQuarantinesLateWorker() {
#ifdef Q_OS_UNIX
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished),
        finished(session.get(), &lm::DocumentSession::sectionRemovalFinished),
        saved(session.get(), &lm::DocumentSession::saved),
        commands(session.get(), &lm::DocumentSession::commandResult),
        rawResult(session->m_engine,
                  &lm::LibreOfficeEngine::sectionRemovalResult);
    QVERIFY(session->insertSection(QStringLiteral("Timeout Remove Section"),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY2(inserted.last()[3].toBool(),
             qPrintable(inserted.last()[4].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(session->sectionRemovalAvailable());
    const auto url = session->documentUrl();
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto diskBytes = file.readAll();
    file.close();

    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([this, oldPid] {
      if (session && session->engineProcessId() == oldPid) {
        ::kill(oldPid, SIGCONT);
        ::kill(oldPid, SIGKILL);
      }
    });
    const auto epoch = session->documentEpoch();
    QVERIFY(session->removeOnlySection(epoch));
    const auto intent = session->m_sectionState->removalIntent;
    QVERIFY(intent && session->sectionRemovalPending());
    session->m_sectionState->removalDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 2000);
    QVERIFY(!finished.last()[1].toBool());
    QVERIFY(finished.last()[2].toString().contains("timed out"));
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(!session->sectionRemovalPending());

    // A worker receipt can arrive after the session deadline.  Even an exact
    // success receipt must not escape the quarantine or produce a second UI
    // result once the pending intent has been cleared.
    emit session->m_engine->sectionRemovalResult(
        epoch, intent, QStringLiteral("Timeout Remove Section"), true, true,
        {});
    QTRY_COMPARE_WITH_TIMEOUT(rawResult.size(), 1, 2000);
    QTest::qWait(100);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    rawResult.clear();

    const auto savedBefore = saved.size();
    const auto commandsBefore = commands.size();
    session->save();
    QCOMPARE(saved.size(), savedBefore + 1);
    QVERIFY(!saved.last()[0].toBool());
    session->command(".uno:Undo");
    session->command(".uno:Redo");
    session->paste("must not dispatch while quarantined");
    QTest::qWait(50);
    QCOMPARE(commands.size(), commandsBefore);
    QVERIFY(!session->removeOnlySection(epoch));

    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(rawResult.size(), 1, 20000);
    QCOMPARE(rawResult.last()[0].toULongLong(), epoch);
    QCOMPARE(rawResult.last()[1].toULongLong(), intent);
    QVERIFY(rawResult.last()[4].toBool());
    const auto previousName = rawResult.last()[2].toString();
    const bool removed = rawResult.last()[3].toBool();
    const auto error = rawResult.last()[5].toString();
    const bool lateSuccess = removed &&
        previousName == QStringLiteral("Timeout Remove Section") &&
        error.isEmpty();
    const bool canonicalLateTimeout = !removed &&
        (previousName.isEmpty() ||
         previousName == QStringLiteral("Timeout Remove Section")) &&
        error == QStringLiteral(
            "Section removal timed out; unsaved state remains protected");
    QVERIFY2(lateSuccess || canonicalLateTimeout, qPrintable(error));
    QTest::qWait(100);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->recoveryRequired() && !session->dirty());
    QTRY_VERIFY(session->sectionRemovalAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), diskBytes);
    file.close();
    cleanup.dismiss();
    session->close(true);
#endif
  }
  QVariantMap validWordCountData() const {
    return {{"title", QStringLiteral("Word Count")},
            {"selectionLabel", QStringLiteral("Selection")},
            {"documentLabel", QStringLiteral("Document")},
            {"wordsLabel", QStringLiteral("Words")},
            {"charactersIncludingSpacesLabel",
             QStringLiteral("Characters including spaces")},
            {"charactersExcludingSpacesLabel",
             QStringLiteral("Characters excluding spaces")},
            {"cjkLabel", QStringLiteral("Asian characters and Korean words")},
            {"standardizedPagesLabel", QStringLiteral("Standardized pages")},
            {"commentsLabel", QStringLiteral("Comments")},
            {"closeLabel", QStringLiteral("Close")},
            {"selectionWords", QStringLiteral("0")},
            {"documentWords", QStringLiteral("3")},
            {"selectionCharacters", QStringLiteral("0")},
            {"documentCharacters", QStringLiteral("13")},
            {"selectionCharactersNoSpaces", QStringLiteral("0")},
            {"documentCharactersNoSpaces", QStringLiteral("13")},
            {"selectionCjk", QStringLiteral("0")},
            {"documentCjk", QStringLiteral("0")},
            {"comments", QStringLiteral("0")},
            {"selectionStandardizedPages", QStringLiteral("0")},
            {"documentStandardizedPages", QStringLiteral("0")},
            {"cjkVisible", true},
            {"standardizedPagesVisible", false}};
  }
  QVariantMap validSpellingDialogData() const {
    return {{"title", QStringLiteral("Spelling: English (USA)")},
            {"language", QStringLiteral("English (USA)")},
            {"suggestions", QVariantList{QStringLiteral("propeller")}},
            {"errorImage", QStringLiteral("data:image/png;base64,AA==")},
            {"identity", QByteArray(32, '\x2a')},
            {"changeLabel", QStringLiteral("Change")},
            {"closeLabel", QStringLiteral("Close")}};
  }
  void spellingDialogProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap snapshot{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validSpellingDialogData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::spellingDialogResultPayloadValid(snapshot));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = snapshot;
      missing.remove(key);
      QVERIFY(!lm::spellingDialogResultPayloadValid(missing));
    }
    auto invalid = snapshot;
    auto data = invalid.value("data").toMap();
    data.remove("identity");
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    data = invalid.value("data").toMap();
    data["identity"] = QByteArray(31, '\x2a');
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    data = invalid.value("data").toMap();
    data["suggestions"] = QStringList{QStringLiteral("propeller")};
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    snapshot["data"] = QVariantMap();
    snapshot["success"] = false;
    snapshot["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::spellingDialogResultPayloadValid(snapshot));
    snapshot["error"] = QString();
    QVERIFY(!lm::spellingDialogResultPayloadValid(snapshot));

    QVariantMap correction{
        {"intent", QVariant::fromValue<quint64>(91)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validSpellingDialogData()}, {"changed", true},
        {"unchanged", false}, {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    for (const auto &key : {"intent", "generation", "data", "changed",
                            "unchanged", "mutationStarted", "error"}) {
      auto missing = correction;
      missing.remove(key);
      QVERIFY(!lm::spellingSuggestionResultPayloadValid(missing));
    }
    invalid = correction;
    invalid["unchanged"] = true;
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(invalid));
    invalid = correction;
    invalid["mutationStarted"] = false;
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(invalid));
    correction["data"] = QVariantMap();
    correction["changed"] = false;
    correction["unchanged"] = true;
    correction["mutationStarted"] = false;
    correction["error"] = QStringLiteral("suggestion changed");
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    correction["unchanged"] = false;
    correction["mutationStarted"] = true;
    correction["error"] = QStringLiteral("mutation state unknown");
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    correction["error"] = QString();
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(correction));
  }
  QVariantMap validDocumentPropertiesData() const {
    return {{"title", QStringLiteral("Example title")},
            {"subject", QStringLiteral("Example subject")},
            {"keywords", QStringLiteral("alpha, beta")},
            {"comments", QStringLiteral("Example description\n中文")}};
  }
  void documentPropertiesProtocolSchemaValidation() {
    QVariantMap result{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validDocumentPropertiesData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::documentPropertiesResultPayloadValid(result));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::documentPropertiesResultPayloadValid(missing));
    }
    auto invalid = result;
    auto data = invalid.value("data").toMap();
    data.remove("subject");
    invalid["data"] = data;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    invalid = result;
    data = invalid.value("data").toMap();
    data["comments"] = QByteArray("not text");
    invalid["data"] = data;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    invalid = result;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    result["data"] = QVariantMap();
    result["success"] = false;
    result["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::documentPropertiesResultPayloadValid(result));
    result["error"] = QString();
    QVERIFY(!lm::documentPropertiesResultPayloadValid(result));

    QVariantMap update{
        {"intent", QVariant::fromValue<quint64>(91)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validDocumentPropertiesData()}, {"updated", true},
        {"unchanged", false}, {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    for (const auto &key : {"intent", "generation", "data", "updated",
                            "unchanged", "mutationStarted", "error"}) {
      auto missing = update;
      missing.remove(key);
      QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(missing));
    }
    invalid = update;
    invalid["unchanged"] = true;
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(invalid));
    invalid = update;
    invalid["mutationStarted"] = false;
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(invalid));
    update["data"] = QVariantMap();
    update["updated"] = false;
    update["unchanged"] = true;
    update["mutationStarted"] = false;
    update["error"] = QStringLiteral("unchanged");
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    update["unchanged"] = false;
    update["mutationStarted"] = true;
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    update["error"] = QString();
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(update));
  }
  void documentPropertiesRequestIsContextBoundAndSingleFlight() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy prepared(
        session.get(), &lm::DocumentSession::documentPropertiesPrepared);
    QVERIFY(!session->requestDocumentProperties(epoch - 1, generation));
    QVERIFY(!session->requestDocumentProperties(epoch, generation + 1));
    QVERIFY(!session->dirty());
    QVERIFY(session->requestDocumentProperties(epoch, generation));
    QVERIFY(session->documentPropertiesPending());
    QVERIFY(!session->documentPropertiesAvailable());
    QVERIFY(!session->requestDocumentProperties(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto data = prepared.last()[3].toMap();
    QCOMPARE(data.size(), 4);
    QVERIFY(data.contains("title") && data.contains("subject") &&
            data.contains("keywords") && data.contains("comments"));
    QVERIFY(!session->documentPropertiesPending());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    constexpr quint64 staleTicket = 1204;
    session->m_documentPropertiesTicket = staleTicket;
    session->m_documentPropertiesContextGeneration = generation;
    session->m_documentPropertiesDeadline->start(60000);
    ++session->m_textContextGeneration;
    emit session->m_engine->documentPropertiesResult(
        epoch, staleTicket, generation, validDocumentPropertiesData(), true,
        false, {});
    QTRY_COMPARE(prepared.size(), 2);
    QVERIFY(!prepared.last()[4].toBool());
    QVERIFY(prepared.last()[5].toString().contains("context changed"));
    QVERIFY(!session->documentPropertiesPending() && !session->dirty());
  }
  void wordCountProtocolSchemaRejectsCoercionAndImpossibleStates() {
    QVariantMap payload{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validWordCountData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::wordCountResultPayloadValid(missing));
    }
    auto invalid = payload;
    auto data = invalid.value("data").toMap();
    data.remove("documentWords");
    invalid["data"] = data;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    data = invalid.value("data").toMap();
    data["documentWords"] = 3;
    invalid["data"] = data;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["error"] = QStringLiteral("failure");
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));

    payload["data"] = QVariantMap();
    payload["success"] = false;
    payload["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    payload["mutationObserved"] = true;
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    payload["error"] = QString();
    QVERIFY(!lm::wordCountResultPayloadValid(payload));
  }
  void liveWordCountSchemaAndSessionRejectStaleUpdates() {
    const quint64 epoch = session->documentEpoch();
    constexpr quint64 ticket = 62;
    const auto data = validWordCountData();
    QVariantMap update{{"ticket", QVariant::fromValue(ticket)}, {"data", data},
                       {"error", QString()}};
    QVERIFY(lm::wordCountLiveResultPayloadValid(update));
    update["error"] = QStringLiteral("wrong");
    QVERIFY(!lm::wordCountLiveResultPayloadValid(update));
    update["data"] = QVariantMap();
    QVERIFY(lm::wordCountLiveResultPayloadValid(update));
    update["ticket"] = QStringLiteral("62");
    QVERIFY(!lm::wordCountLiveResultPayloadValid(update));

    auto live = data;
    live.insert("live", true);
    QVariantMap receipt{{"ticket", QVariant::fromValue(ticket)},
                        {"generation", QVariant::fromValue<quint64>(7)},
                        {"data", live}, {"success", true},
                        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = QVariant::fromValue<quint64>(0);
    QVERIFY(lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = 0;
    QVERIFY(!lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = QVariant::fromValue<quint64>(7);
    live.insert("live", QStringLiteral("true"));
    receipt["data"] = live;
    QVERIFY(!lm::wordCountResultPayloadValid(receipt));

    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto currentEpoch = session->documentEpoch();
    QVERIFY(epoch != currentEpoch);
    session->m_wordCount.liveTicket = ticket;
    QSignalSpy changed(session.get(), &lm::DocumentSession::wordCountLiveChanged);
    emit session->m_engine->wordCountLiveResult(epoch, ticket, data, {});
    emit session->m_engine->wordCountLiveResult(currentEpoch, ticket + 1, {}, {});
    QTest::qWait(20);
    QVERIFY(changed.isEmpty());
    emit session->m_engine->wordCountLiveResult(currentEpoch, ticket, data, {});
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(changed.last()[2].toMap(), data);
    session->closeLiveWordCount(epoch, ticket);
    QVERIFY(!session->m_wordCount.closing);
    session->closeLiveWordCount(currentEpoch, ticket);
    QVERIFY(session->m_wordCount.closing);
    emit session->m_engine->wordCountLiveResult(currentEpoch, ticket, data, {});
    emit session->m_engine->wordCountLiveResult(currentEpoch, ticket, {}, {});
    QTRY_COMPARE(changed.size(), 2);
    QVERIFY(changed.last()[2].toMap().isEmpty());
    QVERIFY(!session->dirty() && !session->wordCountPending() &&
            !session->m_wordCount.liveTicket);
  }
  void wordCountRequestIsReadOnlyContextBoundAndSingleFlight() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy finished(session.get(), &lm::DocumentSession::wordCountFinished);
    QVERIFY(!session->requestWordCount(epoch - 1, generation));
    QVERIFY(!session->requestWordCount(epoch, generation + 1));
    QVERIFY(!session->dirty());
    QVERIFY(session->requestWordCount(epoch, generation));
    QVERIFY(session->wordCountPending());
    QVERIFY(!session->wordCountAvailable());
    QVERIFY(!session->requestWordCount(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    const auto data = finished.last()[3].toMap();
    QCOMPARE(data.value("title").toString(), QStringLiteral("Word Count"));
    QVERIFY(!data.value("documentWords").toString().isEmpty());
    QVERIFY(!data.value("documentCharacters").toString().isEmpty());
    QVERIFY(!session->wordCountPending());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    constexpr quint64 staleTicket = 999;
    session->m_wordCount.ticket = staleTicket;
    session->m_wordCount.contextGeneration = generation;
    session->m_wordCount.deadline->start(60000);
    ++session->m_textContextGeneration;
    emit session->m_engine->wordCountResult(
        epoch, staleTicket, generation, validWordCountData(), true, false, {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains("context changed"));
    QVERIFY(!session->wordCountPending() && !session->dirty());
    --session->m_textContextGeneration;

    session->m_wordCount.ticket = staleTicket + 1;
    session->m_wordCount.contextGeneration = generation;
    session->m_wordCount.deadline->start(1);
    QTRY_COMPARE(finished.size(), 3);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(session->m_wordCount.blocked && !session->dirty() &&
            session->ready() && !session->recoveryRequired());
    emit session->m_engine->wordCountResult(
        epoch, staleTicket + 1, generation, validWordCountData(), true, false,
        {});
    QTest::qWait(20);
    QCOMPARE(finished.size(), 3);
  }
  void wordCountMutationReceiptQuarantinesAndLateSuccessIsIgnored() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    constexpr quint64 ticket = 504;
    QSignalSpy finished(session.get(), &lm::DocumentSession::wordCountFinished);
    session->m_wordCount.ticket = ticket;
    session->m_wordCount.contextGeneration = generation;
    session->m_wordCount.deadline->start(60000);
    emit session->m_engine->wordCountResult(
        epoch, ticket, generation, {}, false, true,
        QStringLiteral("native history changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && session->m_wordCount.blocked);
    emit session->m_engine->wordCountResult(
        epoch, ticket, generation, validWordCountData(), true, false, {});
    QTest::qWait(20);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->dirty() && session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QTRY_VERIFY(session->wordCountAvailable());
  }
  void wordCountHelperExitClearsPendingAndReopenRestoresFeature() {
#ifndef Q_OS_UNIX
    QSKIP("Process termination coverage requires POSIX signals");
#else
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto oldPid = session->engineProcessId();
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([oldPid] {
      ::kill(oldPid, SIGCONT);
      ::kill(oldPid, SIGKILL);
    });
    QSignalSpy finished(session.get(), &lm::DocumentSession::wordCountFinished);
    QVERIFY(session->requestWordCount(epoch, generation));
    QVERIFY(session->wordCountPending());
    QVERIFY(::kill(oldPid, SIGKILL) == 0);
    cleanup.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains("disconnected"));
    QVERIFY(!session->wordCountPending() && session->m_wordCount.blocked);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QTRY_VERIFY(session->wordCountAvailable());

    const auto reopenedEpoch = session->documentEpoch();
    QVERIFY(session->requestWordCount(reopenedEpoch,
                                      session->textContextGeneration(), true));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QVERIFY(finished.last()[3].toMap().value("live").toBool());
    QVERIFY(!session->wordCountPending() && !session->wordCountAvailable());
    const auto liveTicket = session->m_wordCount.liveTicket;
    QVERIFY(liveTicket);
    QVERIFY(::kill(session->engineProcessId(), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->m_wordCount.liveTicket && !session->dirty());
    QSignalSpy updates(session.get(), &lm::DocumentSession::wordCountLiveChanged);
    emit session->m_engine->wordCountLiveResult(reopenedEpoch, liveTicket,
                                               validWordCountData(), {});
    QTest::qWait(20);
    QVERIFY(updates.isEmpty() && !session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QTRY_VERIFY(session->wordCountAvailable());
#endif
  }
  void sortProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap identity{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"mode", QStringLiteral("text")},
        {"sha256", QByteArray(32, 'a')},
        {"utf8Bytes", 29},
        {"error", QString()}};
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(identity));
    identity["mode"] = QStringLiteral("table");
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(identity));
    for (const auto &key : {"ticket", "generation", "mode", "sha256",
                            "utf8Bytes", "error"}) {
      auto missing = identity;
      missing.remove(key);
      QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(missing));
    }
    for (const auto &mode : {QString(), QStringLiteral("rows"),
                             QStringLiteral("TEXT")}) {
      auto invalid = identity;
      invalid["mode"] = mode;
      QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(invalid));
    }
    auto failedIdentity = identity;
    failedIdentity["sha256"] = QByteArray();
    failedIdentity["utf8Bytes"] = 0;
    failedIdentity["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(failedIdentity));
    auto coercedIdentity = identity;
    coercedIdentity["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(coercedIdentity));

    QVariantMap result{
        {"intent", QVariant::fromValue<quint64>(51)},
        {"generation", QVariant::fromValue<quint64>(9)},
        {"mode", QStringLiteral("text")},
        {"descending", false},
        {"sorted", true},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::sortSelectionResultPayloadValid(result));
    result["mode"] = QStringLiteral("table");
    result["descending"] = true;
    QVERIFY(lm::sortSelectionResultPayloadValid(result));
    auto safeNoOp = result;
    safeNoOp["sorted"] = false;
    safeNoOp["unchanged"] = true;
    safeNoOp["mutationStarted"] = false;
    safeNoOp["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::sortSelectionResultPayloadValid(safeNoOp));
    auto uncertain = result;
    uncertain["sorted"] = false;
    uncertain["error"] = QStringLiteral("history was inconclusive");
    QVERIFY(lm::sortSelectionResultPayloadValid(uncertain));
    for (const auto &key : {"intent", "generation", "mode", "descending",
                            "sorted", "unchanged", "mutationStarted",
                            "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::sortSelectionResultPayloadValid(missing));
    }
    auto impossible = result;
    impossible["sorted"] = true;
    impossible["unchanged"] = true;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = safeNoOp;
    impossible["mutationStarted"] = true;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = result;
    impossible["mode"] = QStringLiteral("rows");
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = result;
    impossible["descending"] = 1;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
  }
  void sortPreparationIsSingleUseAndContextBound() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->m_nativeTextSelectionActive, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::sortSelectionPrepared);

    QVERIFY(!session->prepareSortSelection(
        QStringLiteral("rows"), epoch, generation));
    QVERIFY(!session->prepareSortSelection(
        QStringLiteral("text"), epoch - 1, generation));
    QVERIFY(!session->prepareSortSelection(
        QStringLiteral("text"), epoch, generation + 1));
    QVERIFY(!session->dirty());

    QVERIFY(session->prepareSortSelection(
        QStringLiteral("text"), epoch, generation));
    QVERIFY(session->sortPending());
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QCOMPARE(prepared.last()[0].toULongLong(), epoch);
    QCOMPARE(prepared.last()[1].toULongLong(), generation);
    const auto ticket = prepared.last()[2].toULongLong();
    QVERIFY(ticket > 0);
    QCOMPARE(prepared.last()[3].toString(), QStringLiteral("text"));
    QVERIFY(!session->sortPending());
    QCOMPARE(session->m_preparedSortSelectionTicket, ticket);
    QCOMPARE(session->m_preparedSortSelectionSha256.size(), 32);

    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextGeneration() != generation,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY(!prepared.last()[4].toBool());
    QVERIFY(!session->m_preparedSortSelectionTicket);
    QVERIFY(!session->sortSelection(QStringLiteral("text"), false, epoch,
                                    generation, ticket));
    QVERIFY(!session->dirty());

    const auto commandsBefore = session->m_unconfirmedEdits.size();
    session->command(".uno:SortDialog");
    session->command(".uno:TableSort");
    QCOMPARE(session->m_unconfirmedEdits.size(), commandsBefore);
    QVERIFY(!session->dirty());
    QVERIFY(session->sortError().contains("typed Sort API"));
  }
  void sortSafeNoOpRestoresBoundaryAndUncertainResultQuarantines() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 79;
    constexpr quint64 ticket = 17;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::sortSelectionFinished);

    session->m_dirty = session->m_confirmedDirty = true;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason = QStringLiteral("pre-existing verified edit");
    auto intent = session->markEdited();
    session->m_pendingSortIntent = intent;
    session->m_pendingSortContextGeneration = generation;
    session->m_pendingSortSelectionTicket = ticket;
    session->m_pendingSortMode = QStringLiteral("text");
    session->m_pendingSortDescending = false;
    session->m_pendingSortWasDirty = true;
    session->m_pendingSortWasConfirmedDirty = true;
    session->m_pendingSortValidatedHistoryBoundary = true;
    session->m_pendingSortDirtyReason =
        QStringLiteral("pre-existing verified edit");
    session->m_sortDeadline->start(60000);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(!saved.last()[0].toBool());
    QTemporaryDir targets;
    QVERIFY(targets.isValid());
    session->saveAs(
        QUrl::fromLocalFile(targets.filePath("sort-pending.odt")),
        QStringLiteral("odt"), epoch);
    QTRY_COMPARE(saved.size(), 2);
    QVERIFY(!saved.last()[0].toBool());
    QSignalSpy exported(session.get(), &lm::DocumentSession::exportedPdf);
    session->exportPdf(
        QUrl::fromLocalFile(targets.filePath("sort-pending.pdf")), epoch);
    QTRY_COMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());
    QSignalSpy copied(session.get(), &lm::DocumentSession::savedCopy);
    session->saveCopy(
        QUrl::fromLocalFile(targets.filePath("sort-pending-copy.odt")),
        epoch);
    QTRY_COMPARE(copied.size(), 1);
    QVERIFY(!copied.last()[0].toBool());
    emit session->m_engine->editUnchanged(
        epoch, intent, QStringLiteral("Sort rejected before mutation"));
    QVERIFY(session->m_pendingSortNoMutationObserved);
    emit session->m_engine->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("text"), false,
        false, true, false, QStringLiteral("selection changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[5].toBool());
    QVERIFY(!session->sortPending() && session->ready() &&
            !session->recoveryRequired());
    QVERIFY(session->dirty() && session->m_confirmedDirty);
    QVERIFY(session->m_validatedHistoryBoundary);
    QCOMPARE(session->m_dirtyReason,
             QStringLiteral("pre-existing verified edit"));
    QVERIFY(!session->m_unconfirmedEdits.contains(intent));

    session->m_dirty = session->m_confirmedDirty = false;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason.clear();
    intent = session->markEdited();
    session->m_pendingSortIntent = intent;
    session->m_pendingSortContextGeneration = generation;
    session->m_pendingSortSelectionTicket = ticket + 1;
    session->m_pendingSortMode = QStringLiteral("table");
    session->m_pendingSortDescending = true;
    session->m_pendingSortWasDirty = false;
    session->m_pendingSortWasConfirmedDirty = false;
    session->m_pendingSortValidatedHistoryBoundary = true;
    session->m_sortDeadline->start(60000);
    emit session->m_engine->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("table"), true,
        false, true, false, QStringLiteral("forged safe result"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[5].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->m_quarantinedSortIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());

    emit session->m_engine->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit session->m_engine->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("table"), true,
        true, false, true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 2);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_quarantinedSortIntent, quint64(0));
  }
  void tableToTextSafeLookingResultWithoutNoMutationProofQuarantines() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 63;
    const auto intent = session->markEdited();
    session->m_pendingTableToTextIntent = intent;
    session->m_pendingTableToTextContextGeneration = generation;
    session->m_pendingTableToTextDelimiter = QStringLiteral("\t");
    session->m_pendingTableToTextWasDirty = false;
    session->m_pendingTableToTextWasConfirmedDirty = false;
    session->m_pendingTableToTextValidatedHistoryBoundary = true;
    session->m_pendingTableToTextNoMutationObserved = false;
    session->m_tableToTextDeadline->start(60000);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableToTextFinished);

    // A typed false/false result is only the second half of the proof. Without
    // the matching editUnchanged signal it may be forged, reordered or omit a
    // post-dispatch mutation, so it must retain the intent and quarantine.
    emit session->m_engine->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTableToTextIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(session->dirty());
    QVERIFY(!session->m_pendingTableToTextNoMutationObserved);
  }
  void tableToTextSafeNoOpRestoresPriorDirtyBoundary_data() {
    QTest::addColumn<bool>("dirtyBefore");
    QTest::addColumn<bool>("confirmedDirtyBefore");
    QTest::addColumn<bool>("validatedHistoryBefore");
    QTest::newRow("clean-validated") << false << false << true;
    QTest::newRow("validated-dirty") << true << false << true;
    QTest::newRow("confirmed-dirty") << true << true << false;
  }
  void tableToTextSafeNoOpRestoresPriorDirtyBoundary() {
    QFETCH(bool, dirtyBefore);
    QFETCH(bool, confirmedDirtyBefore);
    QFETCH(bool, validatedHistoryBefore);
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const QString priorReason = dirtyBefore
        ? QStringLiteral("Existing bounded edit") : QString();
    const auto configureBoundary = [&] {
      session->m_dirty = dirtyBefore;
      session->m_confirmedDirty = confirmedDirtyBefore;
      session->m_validatedHistoryBoundary = validatedHistoryBefore;
      session->m_dirtyReason = priorReason;
      session->m_unconfirmedEdits.clear();
      session->m_visualEditPending = false;
    };

    // Exercise the synchronous second validation after markEdited(). A
    // reentrant observer changes the table generation while the reservation
    // sentinel owns the request; rejection must restore the exact snapshot.
    configureBoundary();
    session->m_nativeEditStateKnown = true;
    session->m_viewReadOnly = session->m_readOnly = false;
    session->m_recoveryRequired = false;
    session->m_tableCommandsEnabled.insert(QStringLiteral(".uno:SplitCell"));
    session->m_tableContextValid = true;
    session->m_tableContextGeneration = 71;
    session->m_tableRow = session->m_tableColumn = 0;
    session->m_tableRows = session->m_tableColumns = 1;
    session->m_contextText = QStringLiteral("cell");
    session->m_contextCursor = session->m_contextAnchor = 4;
    session->m_contextValid = session->m_contextNoSelection = true;
    session->m_selectionValid = false;
    session->m_graphicSelectionKnown = true;
    session->m_graphicSelectionActive = false;
    QVERIFY(session->tableToTextAvailable());
    QMetaObject::Connection reentrant;
    reentrant = connect(
        session.get(), &lm::DocumentSession::changed, this, [&] {
          if (session->m_pendingTableToTextIntent ==
              std::numeric_limits<quint64>::max()) {
            ++session->m_tableContextGeneration;
            disconnect(reentrant);
          }
        }, Qt::DirectConnection);
    QVERIFY(!session->convertTableToText(
        QStringLiteral("\t"), session->documentEpoch(), 71));
    disconnect(reentrant);
    QVERIFY(!session->tableToTextPending());
    QVERIFY(session->m_unconfirmedEdits.isEmpty());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->m_confirmedDirty, confirmedDirtyBefore);
    QCOMPARE(session->m_validatedHistoryBoundary, validatedHistoryBefore);
    QCOMPARE(session->m_dirtyReason, priorReason);
    QVERIFY(!session->m_pendingTableToTextWasDirty);
    QVERIFY(!session->m_pendingTableToTextWasConfirmedDirty);
    QVERIFY(!session->m_pendingTableToTextValidatedHistoryBoundary);
    QVERIFY(session->m_pendingTableToTextDirtyReason.isEmpty());

    // A worker pre-dispatch rejection emits a generic editUnchanged followed
    // by the owned typed result. The first signal must retain the guard (and
    // therefore never expose a transient false-clean state); only the paired
    // result may restore the exact pre-reservation boundary.
    configureBoundary();
    const auto epoch = session->documentEpoch();
    const auto generation = session->m_tableContextGeneration;
    const auto intent = session->markEdited();
    session->m_pendingTableToTextIntent = intent;
    session->m_pendingTableToTextContextGeneration = generation;
    session->m_pendingTableToTextDelimiter = QStringLiteral("\t");
    session->m_pendingTableToTextWasDirty = dirtyBefore;
    session->m_pendingTableToTextWasConfirmedDirty = confirmedDirtyBefore;
    session->m_pendingTableToTextValidatedHistoryBoundary =
        validatedHistoryBefore;
    session->m_pendingTableToTextDirtyReason = priorReason;
    session->m_tableToTextDeadline->start(60000);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableToTextFinished);
    emit session->m_engine->editUnchanged(
        epoch, intent,
        QStringLiteral("Table to Text rejected before mutation"));
    QTRY_VERIFY(session->m_tableToTextError.contains("rejected"));
    QVERIFY(session->tableToTextPending());
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(session->m_pendingTableToTextNoMutationObserved);
    QVERIFY(session->dirty());
    QCOMPARE(session->m_dirtyReason,
             QStringLiteral("Edit intent awaits authoritative native confirmation"));
    emit session->m_engine->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending());
    QVERIFY(session->m_unconfirmedEdits.isEmpty());
    QVERIFY(!session->m_pendingTableToTextNoMutationObserved);
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->m_confirmedDirty, confirmedDirtyBefore);
    QCOMPARE(session->m_validatedHistoryBoundary, validatedHistoryBefore);
    QCOMPARE(session->m_dirtyReason, priorReason);
    QVERIFY(session->ready() && !session->recoveryRequired());
  }
  void tableToTextResultSchemaRejectsCoercion() {
    QVariantMap payload{
        {"intent", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"delimiter", QStringLiteral("\t")},
        {"converted", true},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::tableToTextResultPayloadValid(payload));
    for (const auto &key : {"intent", "generation", "delimiter", "converted",
                            "mutationStarted", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::tableToTextResultPayloadValid(missing));
    }
    for (const auto &[key, value] :
         std::initializer_list<std::pair<QString, QVariant>>{
             {"intent", QStringLiteral("42")},
             {"generation", 7},
             {"delimiter", QByteArray("\\t")},
             {"converted", 1},
             {"mutationStarted", 1},
             {"error", QByteArray("failure")}}) {
      auto wrongType = payload;
      wrongType.insert(key, value);
      QVERIFY(!lm::tableToTextResultPayloadValid(wrongType));
    }
  }
  void textToTableProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap identity{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"sha256", QByteArray(32, 'a')},
        {"utf8Bytes", 29},
        {"error", QString()}};
    QVERIFY(lm::textSelectionIdentityResultPayloadValid(identity));
    for (const auto &key : {"ticket", "generation", "sha256", "utf8Bytes",
                            "error"}) {
      auto missing = identity;
      missing.remove(key);
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(missing));
    }
    auto failedIdentity = identity;
    failedIdentity["sha256"] = QByteArray();
    failedIdentity["utf8Bytes"] = 0;
    failedIdentity["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::textSelectionIdentityResultPayloadValid(failedIdentity));
    for (const auto &badHash : {QByteArray(31, 'a'), QByteArray(33, 'a')}) {
      auto malformed = identity;
      malformed["sha256"] = badHash;
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(malformed));
    }
    for (const int badSize : {0, 65537}) {
      auto malformed = identity;
      malformed["utf8Bytes"] = badSize;
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(malformed));
    }
    auto coercedIdentity = identity;
    coercedIdentity["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::textSelectionIdentityResultPayloadValid(coercedIdentity));

    QVariantMap result{
        {"intent", QVariant::fromValue<quint64>(51)},
        {"generation", QVariant::fromValue<quint64>(9)},
        {"converted", true},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::textToTableResultPayloadValid(result));
    auto safeNoOp = result;
    safeNoOp["converted"] = false;
    safeNoOp["unchanged"] = true;
    safeNoOp["mutationStarted"] = false;
    safeNoOp["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::textToTableResultPayloadValid(safeNoOp));
    auto ambiguous = result;
    ambiguous["converted"] = false;
    ambiguous["error"] = QStringLiteral("history was inconclusive");
    QVERIFY(lm::textToTableResultPayloadValid(ambiguous));
    for (const auto &key : {"intent", "generation", "converted", "unchanged",
                            "mutationStarted", "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::textToTableResultPayloadValid(missing));
    }
    auto impossible = result;
    impossible["converted"] = true;
    impossible["unchanged"] = true;
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
    impossible = safeNoOp;
    impossible["mutationStarted"] = true;
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
    impossible = result;
    impossible["converted"] = false;
    impossible["mutationStarted"] = false;
    impossible["error"] = QStringLiteral("unowned failure");
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
  }
  void textToTableNativeSelectionPreparationIsBoundAndInvalidated() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->m_nativeTextSelectionActive, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable(), 10000);
    QVERIFY(!session->textSelectionValid() ||
            session->anchorPosition() != session->cursorPosition());

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto catalogueGeneration = session->m_redlineCatalogueGeneration;
    QVERIFY(catalogueGeneration);

    // Text to Table is unsafe while tracked changes exist because Core accepts
    // the conversion inside redlines.  The authoritative document catalogue,
    // including its readiness/error state, therefore gates both visibility and
    // capture rather than trying to infer selection-local redline absence.
    session->m_redlines = {
        QVariantMap{{"id", QStringLiteral("synthetic-redline")}}};
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    QVERIFY(!session->textToTablePending());
    session->m_redlines.clear();
    session->m_redlineCatalogueGeneration = 0;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    session->m_redlineCatalogueGeneration = catalogueGeneration;
    session->m_redlineCatalogueError = QStringLiteral("catalogue unavailable");
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    session->m_redlineCatalogueError.clear();
    session->m_readOnly = true;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    session->m_readOnly = false;
    session->m_viewReadOnly = true;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    session->m_viewReadOnly = false;
    QVERIFY(session->textToTableAvailable());

    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::textToTablePrepared);
    QVERIFY(session->prepareTextToTable(epoch, generation));
    QVERIFY(session->textToTablePending());
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY(prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[0].toULongLong(), epoch);
    QCOMPARE(prepared.last()[1].toULongLong(), generation);
    const auto ticket = prepared.last()[2].toULongLong();
    QVERIFY(ticket && !session->textToTablePending());
    QCOMPARE(session->m_preparedTextToTableSelectionTicket, ticket);
    QCOMPARE(session->m_preparedTextToTableContextGeneration, generation);
    QCOMPARE(session->m_preparedTextToTableSelectionSha256.size(), 32);
    QVERIFY(session->m_preparedTextToTableSelectionUtf8Bytes > 0);

    // A real native-context generation replaces the selection identity.  A
    // dialog may never dispatch using the old digest/ticket afterward.
    const auto cursor = session->cursorPosition();
    const auto collapsed = QJsonDocument(QJsonObject{
        {"content", session->surroundingText()},
        {"start", cursor}, {"end", cursor},
        {"nativeSelectionType", LOK_SELTYPE_NONE}}).toJson(
            QJsonDocument::Compact);
    emit session->m_engine->textContext(epoch, collapsed, cursor);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 1000);
    QVERIFY(!prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[2].toULongLong(), ticket);
    QVERIFY(prepared.last()[4].toString().contains("changed"));
    QVERIFY(!session->m_preparedTextToTableSelectionTicket);
    QVERIFY(!session->convertTextToTable(
        epoch, session->textContextGeneration(), ticket));
    QVERIFY(!session->dirty());
  }
  void textToTableSafeNoOpRestoresBoundaryAndTypedOnlyFailureQuarantines() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 91;
    constexpr quint64 ticket = 17;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::textToTableFinished);

    const QString priorReason = QStringLiteral("Existing confirmed edit");
    session->m_dirty = session->m_confirmedDirty = true;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason = priorReason;
    auto intent = session->markEdited();
    session->m_pendingTextToTableIntent = intent;
    session->m_pendingTextToTableContextGeneration = generation;
    session->m_pendingTextToTableSelectionTicket = ticket;
    session->m_pendingTextToTableWasDirty = true;
    session->m_pendingTextToTableWasConfirmedDirty = true;
    session->m_pendingTextToTableValidatedHistoryBoundary = true;
    session->m_pendingTextToTableDirtyReason = priorReason;
    session->m_textToTableDeadline->start(60000);
    emit session->m_engine->textToTableResult(
        epoch - 1, intent, generation, true, false, true, {});
    emit session->m_engine->textToTableResult(
        epoch, intent + 1, generation, true, false, true, {});
    emit session->m_engine->textToTableResult(
        epoch, intent, generation + 1, true, false, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->textToTablePending());
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    emit session->m_engine->editUnchanged(
        epoch, intent,
        QStringLiteral("Text to Table rejected before mutation"));
    QVERIFY(session->textToTablePending());
    QVERIFY(session->m_pendingTextToTableNoMutationObserved);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    emit session->m_engine->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("The native text selection changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QCOMPARE(finished.last()[2].toULongLong(), ticket);
    QVERIFY(!session->textToTablePending());
    QVERIFY(session->ready() && !session->recoveryRequired());
    QVERIFY(session->dirty() && session->m_confirmedDirty);
    QVERIFY(session->m_validatedHistoryBoundary);
    QCOMPARE(session->m_dirtyReason, priorReason);
    QVERIFY(session->m_unconfirmedEdits.isEmpty());

    // A typed safe-looking result without the paired generic no-mutation proof
    // is ambiguous and must retain the edit guard and quarantine this epoch.
    session->m_dirty = session->m_confirmedDirty = false;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason.clear();
    intent = session->markEdited();
    session->m_pendingTextToTableIntent = intent;
    session->m_pendingTextToTableContextGeneration = generation;
    session->m_pendingTextToTableSelectionTicket = ticket + 1;
    session->m_pendingTextToTableWasDirty = false;
    session->m_pendingTextToTableWasConfirmedDirty = false;
    session->m_pendingTextToTableValidatedHistoryBoundary = true;
    session->m_textToTableDeadline->start(60000);
    emit session->m_engine->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("The native text selection changed"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTextToTableIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    emit session->m_engine->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit session->m_engine->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("late safe claim"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 2);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTextToTableIntent, quint64(0));
  }
  void textToTableTimeoutAndSaveSerializationFailClosed() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = qMax<quint64>(1, session->textContextGeneration());
    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::textToTablePrepared),
        saved(session.get(), &lm::DocumentSession::saved),
        exported(session.get(), &lm::DocumentSession::exportedPdf);

    session->command(".uno:ConvertTextToTable");
    QVERIFY(session->textToTableError().contains("typed Text to Table API"));
    QVERIFY(!session->dirty());
    session->command(".uno:ConvertTableToText");
    QVERIFY(session->tableToTextError().contains("typed Table to Text API"));
    QVERIFY(!session->dirty());
    session->command(".uno:ConvertTableText");
    QVERIFY(session->textToTableError().contains(
        "direction-sensitive raw command"));
    QVERIFY(session->tableToTextError().contains(
        "direction-sensitive raw command"));
    QVERIFY(!session->dirty());

    session->m_pendingTextToTableCaptureTicket = 31;
    session->m_pendingTextToTableCaptureGeneration = generation;
    session->m_textToTableCaptureDeadline->start(60000);
    session->save({});
    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(!saved.last()[0].toBool());
    session->exportPdf(QUrl::fromLocalFile(work.path() + "/blocked.pdf"),
                       epoch);
    QTRY_COMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());
    QVERIFY(!session->savePending() && !session->exportPending());
    session->m_textToTableCaptureDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 1000);
    QVERIFY(!prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[2].toULongLong(), quint64(31));
    QVERIFY(session->ready() && !session->recoveryRequired() &&
            !session->dirty());
    QVERIFY(session->m_textToTableBlocked);

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->m_textToTableBlocked);
    const auto conversionEpoch = session->documentEpoch();
    const auto intent = session->markEdited();
    session->m_pendingTextToTableIntent = intent;
    session->m_pendingTextToTableContextGeneration = generation;
    session->m_pendingTextToTableSelectionTicket = 32;
    session->m_textToTableDeadline->start(1);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::textToTableFinished);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 1000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTextToTableIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    emit session->m_engine->textToTableResult(
        conversionEpoch, intent, generation, false, true, false,
        QStringLiteral("late timeout result"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
  }
  void textToTableHelperFailureQuarantinesAndReopenClears() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 119;
    constexpr quint64 ticket = 53;
    const auto intent = session->markEdited();
    session->m_pendingTextToTableIntent = intent;
    session->m_pendingTextToTableContextGeneration = generation;
    session->m_pendingTextToTableSelectionTicket = ticket;
    session->m_textToTableDeadline->start(60000);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::textToTableFinished);

    auto *engine = session->m_engine;
    QVERIFY(QMetaObject::invokeMethod(
        engine,
        [engine, epoch] {
          emit engine->failed(
              epoch,
              QStringLiteral(
                  "LOK helper disconnected during Text to Table"));
        },
        Qt::BlockingQueuedConnection));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 1000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toULongLong(), generation);
    QCOMPARE(finished.last()[2].toULongLong(), ticket);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->textToTablePending());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QCOMPARE(session->m_quarantinedTextToTableIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    // Late transport results cannot release the quarantined edit guard.
    emit engine->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("late result after helper disconnect"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    // A forced reopen replaces the failed helper epoch and clears the bounded
    // quarantine instead of reusing the uncertain selection or intent.
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(!session->textToTablePending());
    QCOMPARE(session->m_quarantinedTextToTableIntent, quint64(0));
  }
  void tableToTextResultIdentitySafeNoOpAndQuarantine() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 71;
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableToTextFinished);

    auto intent = session->markEdited();
    session->m_pendingTableToTextIntent = intent;
    session->m_pendingTableToTextContextGeneration = generation;
    session->m_pendingTableToTextDelimiter = QStringLiteral("\t");
    session->m_tableToTextDeadline->start(60000);
    emit session->m_engine->tableToTextResult(
        epoch - 1, intent, generation, QStringLiteral("\t"), true, true, {});
    emit session->m_engine->tableToTextResult(
        epoch, intent + 1, generation, QStringLiteral("\t"), true, true, {});
    emit session->m_engine->tableToTextResult(
        epoch, intent, generation + 1, QStringLiteral("\t"), true, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->tableToTextPending());

    emit session->m_engine->tableToTextResult(
        epoch, intent, generation, QStringLiteral(";"), true, true, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains(
        "Malformed Table to Text result"));
    QVERIFY(!session->tableToTextPending() && !session->ready() &&
            session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTableToTextIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    emit session->m_engine->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit session->m_engine->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTableToTextIntent, quint64(0));

    const auto safeEpoch = session->documentEpoch();
    intent = session->markEdited();
    session->m_pendingTableToTextIntent = intent;
    session->m_pendingTableToTextContextGeneration = generation;
    session->m_pendingTableToTextDelimiter = QStringLiteral("\t");
    session->m_tableToTextDeadline->start(60000);
    emit session->m_engine->editUnchanged(
        safeEpoch, intent,
        QStringLiteral("Table to Text rejected before mutation"));
    emit session->m_engine->tableToTextResult(
        safeEpoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending() && session->ready() &&
            !session->recoveryRequired());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->m_quarantinedTableToTextIntent, quint64(0));

    intent = session->markEdited();
    session->m_pendingTableToTextIntent = intent;
    session->m_pendingTableToTextContextGeneration = generation;
    session->m_pendingTableToTextDelimiter = QStringLiteral("\t");
    session->m_tableToTextDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 1000);
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->tableToTextPending() && !session->ready() &&
            session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTableToTextIntent, intent);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));
    emit session->m_engine->editUnchanged(
        safeEpoch, intent, QStringLiteral("late timeout result"));
    emit session->m_engine->tableToTextResult(
        safeEpoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("late timeout result"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 3);
    QVERIFY(session->m_unconfirmedEdits.contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(session->m_quarantinedTableToTextIntent, quint64(0));
  }
  void initTestCase() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    session = std::make_unique<lm::DocumentSession>(config);
  }
  void personalProfileAfterConfigRelocation() {
#ifdef Q_OS_LINUX
    const bool wasSet = qEnvironmentVariableIsSet("XDG_CONFIG_HOME");
    const auto previous = qgetenv("XDG_CONFIG_HOME");
    auto restore = qScopeGuard([&] {
      if (wasSet)
        qputenv("XDG_CONFIG_HOME", previous);
      else
        qunsetenv("XDG_CONFIG_HOME");
    });
    const auto relocated = work.path() + "/relocated-config";
    QVERIFY(QDir().mkpath(relocated + "/libreoffice"));
    qputenv("XDG_CONFIG_HOME", relocated.toUtf8());
    QCOMPARE(QStandardPaths::writableLocation(
                 QStandardPaths::GenericConfigLocation), relocated);
    auto config = lm::RuntimeConfig::discover();
    for (const auto &personal : {QDir::homePath() + "/.config/libreoffice",
                                relocated + "/libreoffice"}) {
      config.profile = personal + "/4/user";
      QCOMPARE(config.validate(),
               QString("Personal LibreOffice profile is forbidden"));
    }
    // The symlink is inside our fixture and targets a controlled profile root.
    const auto alias = work.path() + "/xdg-profile-alias";
    QVERIFY(QFile::link(relocated + "/libreoffice", alias));
    config.profile = alias + "/4/user/new-helper";
    QCOMPARE(config.validate(),
             QString("Personal LibreOffice profile is forbidden"));
    config.profile = work.path() + "/dedicated-helper";
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));
#else
    QSKIP("XDG config relocation fixture is Linux-specific");
#endif
  }
  void graphicSelectionIdentityContract() {
    const QByteArray valid=R"(4604, 1884, 3599, 1799, 0, {"id":"94057773926352","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"id":"0","kind":"1","point":{"x":"4604","y":"1884"}}],"2":[{"id":"1","kind":"2","point":{"x":"6403","y":"1884"}}],"3":[{"id":"2","kind":"3","point":{"x":"8203","y":"1884"}}],"4":[{"id":"3","kind":"4","point":{"x":"4604","y":"2783"}}],"5":[{"id":"4","kind":"5","point":{"x":"8203","y":"2783"}}],"6":[{"id":"5","kind":"6","point":{"x":"4604","y":"3683"}}],"7":[{"id":"6","kind":"7","point":{"x":"6403","y":"3683"}}],"8":[{"id":"7","kind":"8","point":{"x":"8203","y":"3683"}}]}}}})";
    QCOMPARE(lm::writerGraphicId(valid),QString("94057773926352"));
    const auto selection=lm::writerGraphicSelection(valid);
    QVERIFY(selection.valid);QCOMPARE(selection.bounds,QRect(4604,1884,3599,1799));
    QCOMPARE(selection.rotation,0);QCOMPARE(selection.handles[0],QPoint(4604,1884));
    QCOMPARE(selection.handles[7],QPoint(8203,3683));
    for(const auto &bad:QList<QByteArray>{"EMPTY","",QByteArray(valid).replace("true","false"),
        "0,0,1,1,0,{\"id\":123,\"isWriterGraphic\":true}",
        "0,0,1,1,0,{\"id\":\"../private\",\"isWriterGraphic\":true}",
        "0,0,-1,1,0,{\"id\":\"123\",\"isWriterGraphic\":true}",
        "999999999999,0,1,1,0,{\"id\":\"123\",\"isWriterGraphic\":true}",
        "0,0,1,1,0,{invalid}", QByteArray(65537,'x')})QVERIFY(lm::writerGraphicId(bad).isEmpty());
    QVERIFY(lm::writerGraphicId(QByteArray(valid).replace("\"8\":[", "\"9\":[")).isEmpty());
    QVERIFY(!lm::isImageWrapCommand(".uno:WrapThroughTransparency"));

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/graphic-size-status-profile";
    lm::DocumentSession owned(config);
    owned.m_ready = true;
    owned.m_graphicSelectionKnown = true;
    owned.m_graphicSelectionActive = true;
    owned.m_writerGraphicId = selection.id;
    owned.m_graphicGeneration = 7;
    owned.m_graphicBounds = selection.bounds;
    owned.m_graphicRotation = 0;
    QVERIFY(owned.graphicSelectionSizeAvailable());
    owned.m_readOnly = true;
    QVERIFY(owned.graphicSelectionSizeAvailable());
    owned.m_graphicRotation = 9000;
    QVERIFY(!owned.graphicSelectionSizeAvailable());
    owned.m_graphicRotation = 0;
    owned.invalidateGraphicContext();
    QVERIFY(!owned.graphicSelectionSizeAvailable());
  }
  void noOpUndoRedoCut() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->command(".uno:Undo");
    session->command(".uno:Redo");
    session->copy(true);
    QVERIFY(session->dirty()); // asynchronous guard is immediate
    barrier();
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->dirtyStateUnknown());
    session->command(".uno:SelectAll");
    session->copy(false);
    barrier();
    QVERIFY(!session->dirty());
  }
  void emptyBoundaryDelete() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1283);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1286);
    barrier();
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->dirtyStateUnknown());
  }
  void failedCommandRetainsUnknown() {
    session->command(".uno:LMGuaranteedNonexistentCommand");
    barrier();
    QVERIFY(session->dirty());
    QVERIFY(session->dirtyStateUnknown());
    QVERIFY(!session->dirtyStateReason().isEmpty());
    // Failed asynchronous UNO dispatch is not proof of no partial mutation.
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(QUrl::fromLocalFile(work.path() + "/confirmed.odt"));
    QTRY_VERIFY(!saved.isEmpty());
    QVERIFY(saved.last().first().toBool());
    QVERIFY(!session->dirty());
  }
  void cancelledCompositionIsConservative() {
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    session->composition(LOK_EXT_TEXTINPUT, "temporary preedit");
    session->composition(LOK_EXT_TEXTINPUT, "");
    session->composition(LOK_EXT_TEXTINPUT_END, "");
    barrier();
    QVERIFY(session->dirty());
    QVERIFY(!session->dirtyStateReason().isEmpty());
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->command(".uno:SelectAll");
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last().first().toString().trimmed(), QString());
    // The public API posts composition asynchronously; cancellation cannot
    // certify global document state. Keep the unknown guard until save.
  }
  void rejectedReplacementRemainsClean() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textContextValid());
    const auto text = session->surroundingText();
    const auto cursor = session->cursorPosition();
    QSignalSpy rejected(session.get(),
                        &lm::DocumentSession::replacementRejected);
    QVERIFY(session->replaceTextContext(text, cursor, 1, 1, "invalid range"));
    QTRY_VERIFY(!rejected.isEmpty());
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->replaceTextContext("stale text", cursor, -1, 1, "stale"));
    QVERIFY(!session->dirty());
  }
  void invalidationPayloads() {
    QCOMPARE(lm::tileDirtyRegion("10, 20, 30, 40"),
             std::optional(QRect(10, 20, 30, 40)));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,-1"));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,0"));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,0,0"));
    for (const auto &payload :
         {"EMPTY", "EMPTY,0", "10,20,30,40,3", "10,20,30,40,0,1",
          "2147483640,0,100,1", "0,0,-1,1", "nonsense"})
      QVERIFY(!lm::tileDirtyRegion(payload));
  }
  void nativeReadOnlyFileIsVisible() {
    const auto owned = work.path() + "/lock-regression.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("readonly validation.odt"),
                        owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->readOnly());
    session->paste("must not write");
    session->command(".uno:Bold");
    session->copy(true);
    session->composition(LOK_EXT_TEXTINPUT, "must not write");
    session->key(LOK_KEYEVENT_KEYINPUT, 'x', 0);
    barrier();
    QVERIFY(!session->dirty());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void regionalCacheEviction() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QList<lm::TileRequest> tiles{
        {"left", QRect(0, 0, 4000, 4000), QSize(256, 256)},
        {"right", QRect(4000, 0, 4000, 4000), QSize(256, 256)}};
    session->setVisibleTiles(tiles);
    QTRY_VERIFY(!session->tile("left").isNull() &&
                !session->tile("right").isNull());
    const auto left = session->tile("left");
    QSignalSpy invalidations(session.get(),
                             &lm::DocumentSession::tileInvalidationObserved);
    // Deterministic callback payload injection: native Core emission itself
    // is separately observed in the real-document test, never assumed here.
    session->invalidate("4100,100,100,100,0");
    QCOMPARE(session->tile("left"), left);
    QVERIFY(session->tile("right").isNull());
    QVERIFY(invalidations.last()[1].toBool());
    QCOMPARE(invalidations.last()[2].toInt(), 1);
    session->setVisibleTiles(tiles);
    QTRY_VERIFY(!session->tile("right").isNull());
    session->invalidate("EMPTY");
    QVERIFY(session->tile("left").isNull());
    QVERIFY(session->tile("right").isNull());
    QVERIFY(!invalidations.last()[1].toBool());
    // This invalidation comes after every paint ACK. Visible demand must
    // refill itself without an extra setVisibleTiles call from a view.
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile("left").isNull() &&
                                !session->tile("right").isNull() &&
                                session->pendingTileCount() == 0,
                            10000);
  }
  void realInvalidationMatchesFreshPaint_data() {
    QTest::addColumn<QString>("fixture");
    QTest::newRow("text-line-page-reflow") << QString("多页 validation.odt");
    QTest::newRow("image-table-reflow") << QString("layout validation.odt");
  }
  void realInvalidationMatchesFreshPaint() {
    QFETCH(QString, fixture);
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath(fixture));
    QList<lm::TileRequest> visible;
    for (int y = 0; y < 12; ++y)
      for (int x = 0; x < 3; ++x)
        visible.append({QString("region-%1-%2").arg(x).arg(y),
                        QRect(x * 4000, y * 4000, 4000, 4000),
                        QSize(256, 256)});
    auto complete = [&](const QList<lm::TileRequest> &tiles) {
      for (const auto &t : tiles)
        if (session->tile(t.key).isNull())
          return false;
      return session->pendingTileCount() == 0;
    };
    session->setViewport(QRect(0, 0, 12000, 48000), QSize(256, 256),
                         QSize(4000, 4000));
    session->setVisibleTiles(visible);
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 10000);
    QSignalSpy invalidations(session.get(),
                             &lm::DocumentSession::tileInvalidationObserved);
    const QStringList edits{
        "x", " text crossing the current line " + QString(600, 'w'),
        QString("page reflow\n").repeated(150)};
    for (const auto &edit : edits) {
      QList<QImage> prior;
      for (const auto &t : visible)
        prior.append(session->tile(t.key));
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(1500, 1500), 1, 1,
                     0);
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(1500, 1500), 1, 1, 0);
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
      barrier();
      QTRY_VERIFY(session->textContextValid());
      session->paste(edit);
      barrier();
      QTRY_VERIFY_WITH_TIMEOUT(
          session->dirty() && !session->dirtyStateUnknown(), 10000);
      QSignalSpy completed(session.get(), &lm::DocumentSession::commandResult);
      session->command(".uno:SelectAll");
      QTRY_VERIFY(!completed.isEmpty());
      QSignalSpy readback(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY(!readback.isEmpty());
      const auto text = readback.last().first().toString();
      qInfo() << "readback length" << text.size() << "expected" << edit.size()
              << "last text" << text.right(100);
      // Writer selection omits a terminal paragraph separator. Verify every
      // inserted character and paragraph, with that native normalization.
      QVERIFY(text.contains(edit.endsWith('\n') ? edit.chopped(1) : edit));
      QTRY_VERIFY(!invalidations.isEmpty());
      session->setVisibleTiles(visible);
      QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
      QList<QImage> actual;
      for (const auto &t : visible)
        actual.append(session->tile(t.key));
      bool changed = false;
      for (int i = 0; i < actual.size(); ++i)
        changed |= actual[i] != prior[i];
      QVERIFY(changed);
      auto fresh = visible;
      for (auto &t : fresh)
        t.key.prepend(QString::number(session->revision()) + "/oracle/");
      session->setVisibleTiles(fresh);
      QTRY_VERIFY_WITH_TIMEOUT(complete(fresh), 15000);
      for (int i = 0; i < fresh.size(); ++i)
        QCOMPARE(actual[i], session->tile(fresh[i].key));
      session->setVisibleTiles(visible);
      QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
      for (const auto &event : invalidations)
        qInfo() << "invalidation event (empty payload = conservative fallback)"
                << event;
      invalidations.clear();
    }
    // A document-wide format change after reflow, followed by a document
    // switch, must also discard all old images and preserve save guards.
    const auto revision = session->revision();
    session->command(".uno:SelectAll");
    barrier();
    session->command(".uno:Bold");
    barrier();
    QTRY_VERIFY(session->revision() > revision);
    session->setVisibleTiles(visible);
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
    QList<QImage> styled;
    for (const auto &t : visible)
      styled.append(session->tile(t.key));
    auto oracle = visible;
    for (auto &t : oracle)
      t.key.prepend("styled-oracle/");
    session->setVisibleTiles(oracle);
    QTRY_VERIFY_WITH_TIMEOUT(complete(oracle), 15000);
    for (int i = 0; i < oracle.size(); ++i)
      QCOMPARE(styled[i], session->tile(oracle[i].key));
    open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    QVERIFY(session->tile(oracle.first().key).isNull());
    QVERIFY(!session->dirty());
  }
  void rapidEditsAndZoomMatchFreshPaint() {
    open(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QList<lm::TileRequest> visible;
    // Interleave native edits with geometry changes before either the old
    // paint ACK or the edit callbacks arrive. The final cache must contain
    // exactly the current document/zoom, not a cancelled generation.
    for (int generation = 0; generation < 4; ++generation) {
      const int twips = 4000 / (generation + 1);
      session->paste(QString("RapidZoomMarker%1 ").arg(generation));
      visible.clear();
      for (int i = 0; i < 12; ++i)
        visible.append({QString("edit-zoom-%1-%2").arg(generation).arg(i),
                        QRect(i % 3 * twips, i / 3 * twips, twips, twips),
                        QSize(512, 512)});
      session->setViewport(QRect(0, 0, twips * 3, twips * 4), QSize(512, 512),
                           QSize(twips, twips));
      session->setVisibleTiles(visible);
    }
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->command(".uno:SelectAll");
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    for (int generation = 0; generation < 4; ++generation)
      QVERIFY(selected.last().first().toString().contains(
          QString("RapidZoomMarker%1").arg(generation)));
    auto complete = [&](const QList<lm::TileRequest> &tiles) {
      for (const auto &tile : tiles)
        if (session->tile(tile.key).isNull())
          return false;
      return session->pendingTileCount() == 0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
    QList<QImage> current;
    for (const auto &tile : visible)
      current.append(session->tile(tile.key));
    auto oracle = visible;
    for (auto &tile : oracle)
      tile.key.prepend("fresh-edit-zoom/");
    session->setVisibleTiles(oracle);
    QTRY_VERIFY_WITH_TIMEOUT(complete(oracle), 15000);
    for (int i = 0; i < oracle.size(); ++i)
      QCOMPARE(current[i], session->tile(oracle[i].key));
    const auto requests = session->paintRequests();
    for (int i = 0; i < 50; ++i)
      session->setVisibleTiles(oracle);
    QTest::qWait(100);
    QCOMPARE(session->paintRequests(), requests);
    QCOMPARE(session->pendingTileCount(), 0);
  }
  void textCaseGuardsAndRecovery() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/textcase-guards-profile";
    session = std::make_unique<lm::DocumentSession>(config);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("text case validation.odt");
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->changeTextCase(QString(), epoch, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToNotReal"),
                                     epoch, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToSentenceCase"),
                                     epoch - 1, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToTitleCase"),
                                     epoch, generation - 1));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToToggleCase"),
                                     epoch, 0));
    QVERIFY(!session->dirty() && !session->textCasePending());

#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] {
      if (pid > 0) ::kill(pid, SIGCONT);
    });
    QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseToSentenceCase"),
                                    epoch, generation));
    QVERIFY(session->textCasePending() && session->dirty());
    const auto pendingIntent = session->m_pendingTextCaseIntent;
    QVERIFY(pendingIntent > 0);
    // Duplicate pending dispatch must fail without clearing the active intent.
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToTitleCase"),
                                     epoch, generation));
    QCOMPARE(session->m_pendingTextCaseIntent, pendingIntent);
    QVERIFY(!session->textCaseAvailable() && !session->specialCharacterAvailable() &&
            !session->listActionAvailable());

    // Stale or mismatched receipts are ignored while the real intent is pending.
    emit session->m_engine->textCaseResult(
        epoch - 1, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit session->m_engine->textCaseResult(
        epoch, pendingIntent + 1, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit session->m_engine->textCaseResult(
        epoch, pendingIntent, generation - 1,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit session->m_engine->textCaseResult(
        epoch, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToUpper"), true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->textCasePending());

    // Deadline expiry quarantines textCase without dropping unconfirmed dirty state.
    session->m_textCaseDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->textCasePending() && session->m_textCaseBlocked);
    QVERIFY(!session->textCaseAvailable());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(pendingIntent));

    // Late worker completion after timeout must stay ignored.
    emit session->m_engine->textCaseResult(
        epoch, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->m_textCaseBlocked && session->dirty());

    ::kill(pid, SIGCONT);
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(!session->m_textCaseBlocked && session->textCaseAvailable());
    QVERIFY(!session->dirty());

    // Malformed result (applied=true with non-empty error) quarantines safely.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0) ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->textContextGeneration();
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseToToggleCase"),
                                    epoch2, gen2));
    const auto intent2 = session->m_pendingTextCaseIntent;
    emit session->m_engine->textCaseResult(
        epoch2, intent2, gen2, QStringLiteral(".uno:ChangeCaseToToggleCase"),
        true, QStringLiteral("contradictory error"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(session->m_textCaseBlocked && !session->textCaseAvailable());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Rapid close/reopen while a conversion is pending clears state cleanly.
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    const auto epoch3 = session->documentEpoch();
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseRotateCase"),
                                    epoch3, session->textContextGeneration()));
    QVERIFY(session->textCasePending());
    open(fixture);
    barrier();
    QVERIFY(!session->textCasePending() && !session->m_textCaseBlocked);
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(!session->dirty());
    QVERIFY(session->documentEpoch() > epoch3);
#endif
  }
  void splitTableGuardsAndRecovery() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/splittable-guards-profile";
    session = std::make_unique<lm::DocumentSession>(config);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("table split validation.odt");
    const auto key = [&](int code) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, code);
      session->key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto enterRow2 = [&]() {
      QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
      session->command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() > 0, 10000);
      QVERIFY(!session->splitTableAvailable());
      key(1024);
      key(1024);
      QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                                QStringLiteral("R2C1 中文"), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable(), 10000);
    };

    open(fixture);
    enterRow2();

    const auto epoch = session->documentEpoch();
    const auto generation = session->tableContextGeneration();
    QVERIFY(!session->splitTable(0, epoch, generation));
    QVERIFY(!session->splitTable(5, epoch, generation));
    QVERIFY(!session->splitTable(-1, epoch, generation));
    QVERIFY(!session->splitTable(2, epoch - 1, generation));
    QVERIFY(!session->splitTable(2, epoch, generation - 1));
    QVERIFY(!session->splitTable(2, epoch, 0));
    session->command(".uno:SplitTable");
    QVERIFY(!session->dirty() && !session->splitTablePending());

#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] {
      if (pid > 0)
        ::kill(pid, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::splitTableFinished);
    QVERIFY(session->splitTable(2, epoch, generation));
    QVERIFY(session->splitTablePending() && session->dirty());
    const auto pendingIntent = session->m_tableSplitState->intent;
    QVERIFY(pendingIntent > 0);
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->splitTableAvailable() &&
            !session->splitTableCellAvailable() &&
            !session->tableToTextAvailable());
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->splitTable(1, epoch, generation));
    QCOMPARE(session->m_tableSplitState->intent, pendingIntent);

    // Stale or mismatched receipts are ignored.
    emit session->m_engine->splitTableResult(epoch - 1, pendingIntent,
                                             generation, 2, true, true, {});
    emit session->m_engine->splitTableResult(epoch, pendingIntent + 1,
                                             generation, 2, true, true, {});
    emit session->m_engine->splitTableResult(epoch, pendingIntent,
                                             generation - 1, 2, true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->splitTablePending());

    // Deadline expiry quarantines safely.
    session->m_tableSplitState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->splitTablePending() &&
            session->m_tableSplitState->blocked);
    QVERIFY(!session->splitTableAvailable());
    QVERIFY(session->dirty() &&
            session->m_unconfirmedEdits.contains(pendingIntent));

    // Late receipt after timeout is ignored.
    emit session->m_engine->splitTableResult(epoch, pendingIntent, generation,
                                             2, true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->m_tableSplitState->blocked && session->dirty());

    ::kill(pid, SIGCONT);
    open(fixture);
    enterRow2();
    QVERIFY(!session->m_tableSplitState->blocked && !session->dirty());

    // Malformed receipt (applied=true with non-empty error) quarantines safely.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->tableContextGeneration();
    QVERIFY(session->splitTable(3, epoch2, gen2));
    const auto intent2 = session->m_tableSplitState->intent;
    emit session->m_engine->splitTableResult(
        epoch2, intent2, gen2, 3, true, true,
        QStringLiteral("contradictory error"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(session->m_tableSplitState->blocked &&
            !session->splitTableAvailable());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Verified unchanged restores clean state without quarantine.
    open(fixture);
    enterRow2();
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->tableContextGeneration();
    QVERIFY(session->splitTable(1, epoch3, gen3));
    const auto intent3 = session->m_tableSplitState->intent;
    emit session->m_engine->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit session->m_engine->splitTableResult(
        epoch3, intent3, gen3, 1, false, false,
        QStringLiteral("LibreOffice left the table unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->m_tableSplitState->blocked);
    QVERIFY(!session->dirty() && !session->m_unconfirmedEdits.contains(intent3));
    ::kill(pid3, SIGCONT);

    // Rapid close/reopen while pending clears cleanly.
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->splitTable(4, epoch3, gen3));
    QVERIFY(session->splitTablePending());
    ::kill(pid4, SIGCONT);
    open(fixture);
    enterRow2();
    QVERIFY(!session->splitTablePending() && !session->m_tableSplitState->blocked);
    QVERIFY(!session->dirty());
#endif
  }
  void shadowAndOutlineStateAndArgumentGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/shadow-outline-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *shadow = commands.get("writer.shadow");
    auto *outline = commands.get("writer.outlineFont");
    QVERIFY(shadow && outline);
    QVERIFY(shadow->checkable && !shadow->requiresValue);
    QVERIFY(outline->checkable && !outline->requiresValue);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked);

    owned.m_ready = true;
    owned.m_epoch = 42;
    owned.m_contextValid = true;
    emit owned.changed();
    emit owned.textContextChanged();
    // Never optimistically enable before native LOK_CALLBACK_STATE_CHANGED.
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!outline->stateObserved && !outline->enabled && !commands.trigger(outline->id));

    QSignalSpy states(&owned, &lm::DocumentSession::commandState);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=false");
    QCOMPARE(states.size(), 2);
    QVERIFY(shadow->stateObserved && shadow->enabled && shadow->checked);
    QVERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    // Invalid / malformed / disabled / unparsed JSON payloads fail closed.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=invalid");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=disabled");
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, QByteArrayLiteral("{"));
    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:Shadowed","disabled":false,"state":"true"})");
    QCOMPARE(states.size(), 5);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);

    // Restore valid state then check non-empty args rejection and readonly guard.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=true");
    QVERIFY(shadow->enabled && shadow->checked);
    QVERIFY(outline->enabled && outline->checked);

    owned.command(".uno:Shadowed", R"({"Shadowed":{"type":"boolean","value":false}})");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    owned.m_error.clear();
    owned.command(".uno:OutlineFont", R"({"OutlineFont":{"type":"boolean","value":false}})");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());

    owned.m_readOnly = true;
    emit owned.changed();
    QVERIFY(!shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!outline->enabled && !commands.trigger(outline->id));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    QVERIFY(!shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!owned.dirty());

    owned.m_readOnly = false;
    owned.close(true);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked && shadow->value.isEmpty());
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked && outline->value.isEmpty());
  }
  void reinstateTrackedChangeStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/reinstate-guards-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *reinstate = commands.get("writer.reinstateTrackedChange");
    QVERIFY(reinstate);
    QCOMPARE(reinstate->uno, QStringLiteral(".uno:ReinstateTrackedChange"));
    QCOMPARE(reinstate->label, QStringLiteral("Reject but Track"));
    QCOMPARE(reinstate->category, QStringLiteral("Review"));
    QVERIFY(!reinstate->checkable && !reinstate->requiresValue);
    QVERIFY(!reinstate->enabled);

    // Cold suppression before native edit state and catalogue arrive.
    owned.m_ready = true;
    owned.m_epoch = 42;
    owned.m_contextValid = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable());
    QVERIFY(!reinstate->enabled && !commands.trigger(reinstate->id));

    // Type, selection, catalogue error/generation, and readonly gating.
    owned.m_nativeEditStateKnown = true;
    owned.m_redlineCatalogueGeneration = 10;
    owned.m_redlines = {
        QVariantMap{{"id", "1"}, {"author", "A"}, {"type", "Insert"},
                    {"comment", ""}, {"description", "Insert x"},
                    {"dateTime", "2026-11-27T09:00:00"},
                    {"ranges", QVariantList{QRectF(10, 20, 30, 12)}}},
        QVariantMap{{"id", "2"}, {"author", "A"}, {"type", "Delete"},
                    {"comment", ""}, {"description", "Delete y"},
                    {"dateTime", "2026-11-27T09:01:00"},
                    {"ranges", QVariantList{QRectF(10, 40, 30, 12)}}},
        QVariantMap{{"id", "3"}, {"author", "A"}, {"type", "Format"},
                    {"comment", ""}, {"description", "Format z"},
                    {"dateTime", "2026-11-27T09:02:00"},
                    {"ranges", QVariantList{QRectF(10, 60, 30, 12)}}},
    };
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);

    owned.m_selectedRedlineId = QStringLiteral("3");
    emit owned.changed();
    QVERIFY(owned.redlineDecisionAvailable());
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    QVERIFY(!owned.reinstateRedline("3", 10, 42));
    QVERIFY(!owned.dirty() && !owned.redlineDecisionPending());
    owned.command(".uno:ReinstateTrackedChange");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    owned.m_error.clear();

    owned.m_selectedRedlineId = QStringLiteral("1");
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);
    owned.m_selectedRedlineId = QStringLiteral("2");
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);

    // Malformed / disabled LOK state payloads must fail closed without crash.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         ".uno:ReinstateTrackedChange=disabled");
    owned.handleCallback(
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ReinstateTrackedChange","disabled":"false"})");
    QVERIFY(!owned.dirty());

    owned.m_redlineCatalogueError = QStringLiteral("catalogue unavailable");
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    owned.m_redlineCatalogueError.clear();

    owned.m_redlineCatalogueGeneration = 0;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    owned.m_redlineCatalogueGeneration = 10;

    // Readonly gating.
    owned.m_readOnly = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    QVERIFY(!commands.trigger(reinstate->id));
    QVERIFY(!owned.reinstateRedline("2", 10, 42));
    QVERIFY(!owned.dirty());
    owned.m_readOnly = false;
    owned.m_viewReadOnly = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    owned.m_viewReadOnly = false;
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);

    // Raw UNO argument bypass rejection in DocumentSession::command().
    owned.command(
        ".uno:ReinstateTrackedChange",
        lm::redlineArguments(QStringLiteral("ReinstateTrackedChange"),
                             QStringLiteral("2")));
    QVERIFY(!owned.error().isEmpty() && !owned.dirty() &&
            !owned.redlineDecisionPending());
    owned.m_error.clear();
    owned.command(".uno:ReinstateTrackedChangeToNext");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    owned.m_error.clear();
    owned.command(".uno:ReinstateAllTrackedChanges");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());

    owned.close(true);

#ifdef Q_OS_UNIX
    // Live stale epoch/generation, concurrent op, timeout quarantine, malformed
    // receipt, editUnchanged restoration, and rapid reopen recovery.
    auto liveConfig = lm::RuntimeConfig::discover();
    liveConfig.profile = work.path() + "/reinstate-live-guards-profile";
    session = std::make_unique<lm::DocumentSession>(liveConfig);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("tracked changes.odt");
    const auto selectFirstInsert = [&](QString *outId = nullptr) {
      QTRY_VERIFY_WITH_TIMEOUT(session->redlines().size() >= 2, 10000);
      QString insertId;
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == QStringLiteral("Insert")) {
          insertId = entry.toMap().value("id").toString();
          break;
        }
      }
      QVERIFY(!insertId.isEmpty());
      QSignalSpy nav(session.get(),
                     &lm::DocumentSession::redlineNavigationFinished);
      QVERIFY(session->goToRedline(insertId,
                                   session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(nav.size(), 1, 12000);
      QVERIFY2(nav.last()[4].toString().isEmpty(),
               qPrintable(nav.last()[4].toString()));
      QTRY_VERIFY(session->redlineReinstateAvailable());
      if (outId)
        *outId = insertId;
    };

    open(fixture);
    // Raw UNO tracked-change rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(session->m_engine,
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(session->m_engine, [engine = session->m_engine] {
      engine->command(".uno:ReinstateTrackedChange", {}, 701);
      engine->command(".uno:ReinstateTrackedChangeToNext", {}, 702);
      engine->command(".uno:AcceptTrackedChange", {}, 703);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 3, 10000);
    for (int i = 0; i < 3; ++i)
      QVERIFY(workerUnchanged.at(i).at(2).toString().contains("typed"));
    QVERIFY(!session->dirty());

    QString id1;
    selectFirstInsert(&id1);
    QVERIFY(!id1.isEmpty());
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->redlineCatalogueGeneration();
    QVERIFY(!session->reinstateRedline(id1, gen1, epoch1 - 1));
    QVERIFY(!session->reinstateRedline(id1, gen1 - 1, epoch1));
    QVERIFY(!session->reinstateRedline("0", gen1, epoch1));
    QVERIFY(!session->dirty());

    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::redlineReinstateFinished);
    QVERIFY(session->reinstateRedline(id1, gen1, epoch1));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    const auto intent1 = session->m_redlineDecisionState->intent;
    QVERIFY(intent1 > 0);
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->redlineReinstateAvailable());
    QVERIFY(!session->reinstateRedline(id1, gen1, epoch1));
    QCOMPARE(session->m_redlineDecisionState->intent, intent1);

    // Mismatched action/epoch/intent receipts are ignored.
    emit session->m_engine->redlineDecisionResult(
        epoch1 - 1, intent1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    emit session->m_engine->redlineDecisionResult(
        epoch1, intent1 + 1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    emit session->m_engine->redlineDecisionResult(
        epoch1, intent1, id1, gen1, lm::RedlineDecisionAction::Reject,
        true, {}, {}, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->redlineDecisionPending());

    // Deadline timeout quarantines safely.
    session->m_redlineDecisionState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out") ||
            finished.last()[4].toString().contains("超时"));
    QVERIFY(!session->redlineDecisionPending() &&
            session->m_redlineDecisionState->blocked);
    QVERIFY(!session->redlineReinstateAvailable());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent1));

    // Late receipt after timeout is ignored.
    emit session->m_engine->redlineDecisionResult(
        epoch1, intent1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);

    ::kill(pid1, SIGCONT);
    open(fixture);
    QString id2;
    selectFirstInsert(&id2);
    QVERIFY(!id2.isEmpty());
    QVERIFY(!session->m_redlineDecisionState->blocked && !session->dirty());

    // Malformed receipt quarantines safely.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->redlineCatalogueGeneration();
    QVERIFY(session->reinstateRedline(id2, gen2, epoch2));
    const auto intent2 = session->m_redlineDecisionState->intent;
    emit session->m_engine->redlineDecisionResult(
        epoch2, intent2, id2, gen2, lm::RedlineDecisionAction::Reinstate,
        true, QStringLiteral("contradictory error"), {}, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(session->m_redlineDecisionState->blocked &&
            !session->redlineReinstateAvailable());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Verified unchanged restores clean state without quarantine.
    open(fixture);
    QString id3;
    selectFirstInsert(&id3);
    QVERIFY(!id3.isEmpty());
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->redlineCatalogueGeneration();
    QVERIFY(session->reinstateRedline(id3, gen3, epoch3));
    const auto intent3 = session->m_redlineDecisionState->intent;
    emit session->m_engine->editUnchanged(
        epoch3, intent3,
        QStringLiteral("LibreOffice rejected the tracked-change decision without changing the document"));
    emit session->m_engine->redlineDecisionResult(
        epoch3, intent3, id3, gen3, lm::RedlineDecisionAction::Reinstate,
        false,
        QStringLiteral("LibreOffice rejected the tracked-change decision without changing the document"),
        {}, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->m_redlineDecisionState->blocked);
    QVERIFY(!session->dirty() && !session->m_unconfirmedEdits.contains(intent3));
    ::kill(pid3, SIGCONT);

    // Rapid reopen while pending clears cleanly.
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->reinstateRedline(id3, gen3, epoch3));
    QVERIFY(session->redlineDecisionPending());
    ::kill(pid4, SIGCONT);
    open(fixture);
    selectFirstInsert();
    QVERIFY(!session->redlineDecisionPending() &&
            !session->m_redlineDecisionState->blocked);
    QVERIFY(!session->dirty());
    session->close(true);
    session.reset();
#endif
  }
  void onlineAutoFormatStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/online-autoformat-guards-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *action = commands.get("writer.onlineAutoFormat");
    QVERIFY(action);
    QCOMPARE(action->uno, QStringLiteral(".uno:OnlineAutoFormat"));
    QCOMPARE(action->label, QStringLiteral("While Typing"));
    QCOMPARE(action->category, QStringLiteral("Tools"));
    QVERIFY(action->checkable && !action->requiresValue);
    QVERIFY(action->shortcut.isEmpty());
    QVERIFY(!action->enabled);

    // Cold suppression before LOK_CALLBACK_STATE_CHANGED arrives.
    owned.m_ready = true;
    owned.m_epoch = 42;
    owned.m_nativeEditStateKnown = true;
    owned.m_contextValid = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatKnown());
    QVERIFY(!owned.onlineAutoFormatEnabled());
    QVERIFY(!owned.onlineAutoFormatAvailable());
    QVERIFY(!action->enabled && !commands.trigger(action->id));

    // LOK boolean state parsing & fail-closed malformed payloads.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         ".uno:OnlineAutoFormat=true");
    QVERIFY(owned.onlineAutoFormatKnown() && owned.onlineAutoFormatEnabled());
    QVERIFY(owned.onlineAutoFormatAvailable());
    QVERIFY(action->stateObserved && action->enabled && action->checked);
    QCOMPARE(action->value, QStringLiteral("true"));

    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         ".uno:OnlineAutoFormat=false");
    QVERIFY(owned.onlineAutoFormatKnown() && !owned.onlineAutoFormatEnabled());
    QVERIFY(owned.onlineAutoFormatAvailable());
    QVERIFY(action->stateObserved && action->enabled && !action->checked);
    QCOMPARE(action->value, QStringLiteral("false"));

    for (const QByteArray &malformed : {
             QByteArray(".uno:OnlineAutoFormat=disabled"),
             QByteArray(".uno:OnlineAutoFormat=invalid"),
             QByteArray(".uno:OnlineAutoFormat="),
             QByteArray("{"),
             QByteArray(R"({"commandName":".uno:OnlineAutoFormat","disabled":"false","state":"true"})"),
         }) {
      owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                           ".uno:OnlineAutoFormat=true");
      QVERIFY(owned.onlineAutoFormatKnown());
      owned.handleCallback(LOK_CALLBACK_STATE_CHANGED, malformed);
      if (malformed.startsWith(".uno:OnlineAutoFormat=")) {
        QVERIFY(!owned.onlineAutoFormatKnown());
        QVERIFY(!owned.onlineAutoFormatEnabled());
        QVERIFY(!owned.onlineAutoFormatAvailable());
        QVERIFY(!action->enabled && !action->checked);
      } else {
        QVERIFY(owned.onlineAutoFormatKnown());
      }
    }

    // Readonly, context, and graphic-selection gating.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         ".uno:OnlineAutoFormat=true");
    QVERIFY(owned.onlineAutoFormatAvailable() && action->enabled);

    owned.m_readOnly = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    QVERIFY(!commands.trigger(action->id));
    QVERIFY(!owned.setOnlineAutoFormatEnabled(false, 42));
    QVERIFY(!owned.dirty());
    owned.m_readOnly = false;

    owned.m_viewReadOnly = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    owned.m_viewReadOnly = false;

    owned.m_nativeEditStateKnown = false;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    owned.m_nativeEditStateKnown = true;

    owned.m_contextValid = false;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    owned.m_contextValid = true;

    owned.m_graphicSelectionActive = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    owned.m_graphicSelectionActive = false;
    emit owned.changed();
    QVERIFY(owned.onlineAutoFormatAvailable() && action->enabled);

    // Raw UNO bypass rejection in DocumentSession::command().
    owned.command(
        ".uno:OnlineAutoFormat",
        R"({"OnlineAutoFormat":{"type":"boolean","value":false}})");
    QVERIFY(!owned.error().isEmpty() && !owned.onlineAutoFormatError().isEmpty());
    QVERIFY(!owned.dirty() && !owned.onlineAutoFormatPending());
    owned.close(true);

#ifdef Q_OS_UNIX
    auto liveConfig = lm::RuntimeConfig::discover();
    liveConfig.profile = work.path() + "/online-autoformat-live-profile";
    session = std::make_unique<lm::DocumentSession>(liveConfig);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("spelling validation.odt");
    bool baselineOnlineAutoFormat = true;
    auto restoreAutoFormat = qScopeGuard([&] {
      if (session && session->ready()) {
        if (session->onlineAutoFormatPending())
          (void)QTest::qWaitFor(
              [&] { return !session->onlineAutoFormatPending(); }, 8000);
        if (session->onlineAutoFormatAvailable() &&
            session->onlineAutoFormatEnabled() != baselineOnlineAutoFormat) {
          QSignalSpy restoreSpy(session.get(),
                                &lm::DocumentSession::onlineAutoFormatFinished);
          if (session->setOnlineAutoFormatEnabled(baselineOnlineAutoFormat,
                                                  session->documentEpoch())) {
            (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); }, 10000);
          }
        }
      }
    });

    open(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    baselineOnlineAutoFormat = session->onlineAutoFormatEnabled();
    QVERIFY(baselineOnlineAutoFormat);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(session->m_engine,
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(session->m_engine, [engine = session->m_engine] {
      engine->command(".uno:OnlineAutoFormat", {}, 801);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QVERIFY(workerUnchanged.at(0).at(2).toString().contains("typed"));
    QVERIFY(!session->dirty());

    const auto epoch1 = session->documentEpoch();
    QVERIFY(!session->setOnlineAutoFormatEnabled(false, epoch1 - 1));
    QVERIFY(!session->dirty());

    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QVERIFY(session->setOnlineAutoFormatEnabled(false, epoch1));
    QVERIFY(session->onlineAutoFormatPending() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(!session->onlineAutoFormatAvailable());
    const auto ticket1 = session->m_onlineAutoFormatState->ticket;
    QVERIFY(ticket1 > 0);
    // Duplicate dispatch fails without overwriting active ticket.
    QVERIFY(!session->setOnlineAutoFormatEnabled(true, epoch1));
    QCOMPARE(session->m_onlineAutoFormatState->ticket, ticket1);

    // Stale epoch, mismatched ticket, or mismatched boolean receipts are ignored.
    emit session->m_engine->onlineAutoFormatResult(epoch1 - 1, ticket1, false,
                                                   {});
    emit session->m_engine->onlineAutoFormatResult(epoch1, ticket1 + 1, false,
                                                   {});
    emit session->m_engine->onlineAutoFormatResult(epoch1, ticket1, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->onlineAutoFormatPending());

    // Deadline timeout quarantines safely without marking dirty.
    session->m_onlineAutoFormatState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->onlineAutoFormatPending() &&
            session->m_onlineAutoFormatState->blocked);
    QVERIFY(!session->onlineAutoFormatAvailable());
    QVERIFY(!session->dirty());

    // Late receipt after timeout is ignored.
    emit session->m_engine->onlineAutoFormatResult(epoch1, ticket1, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);

    ::kill(pid1, SIGCONT);
    open(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->m_onlineAutoFormatState->blocked && !session->dirty());

    // Malformed receipt (empty error without STATE_CHANGED confirmation) quarantines.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const bool target2 = !session->onlineAutoFormatEnabled();
    QVERIFY(session->setOnlineAutoFormatEnabled(target2, epoch2));
    const auto ticket2 = session->m_onlineAutoFormatState->ticket;
    QVERIFY(ticket2 > 0);
    emit session->m_engine->onlineAutoFormatResult(epoch2, ticket2, target2, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(session->m_onlineAutoFormatState->blocked &&
            !session->onlineAutoFormatAvailable());
    QVERIFY(!session->dirty());
    ::kill(pid2, SIGCONT);
    QTRY_VERIFY_WITH_TIMEOUT(!session->onlineAutoFormatPending(), 10000);

    // Rapid reopen while pending clears cleanly.
    open(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const bool target3 = !session->onlineAutoFormatEnabled();
    QVERIFY(session->setOnlineAutoFormatEnabled(target3, session->documentEpoch()));
    QVERIFY(session->onlineAutoFormatPending());
    ::kill(pid3, SIGCONT);
    open(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatPending() &&
            !session->m_onlineAutoFormatState->blocked);
    QVERIFY(!session->dirty());
    session->close(true);
    session.reset();
#endif
  }
  void imageArrangeStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/image-arrange-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList ids{
        QStringLiteral("writer.imageArrangeBringToFront"),
        QStringLiteral("writer.imageArrangeForwardOne"),
        QStringLiteral("writer.imageArrangeBackOne"),
        QStringLiteral("writer.imageArrangeSendToBack"),
    };
    const QStringList unos{
        QStringLiteral(".uno:BringToFront"),
        QStringLiteral(".uno:ObjectForwardOne"),
        QStringLiteral(".uno:ObjectBackOne"),
        QStringLiteral(".uno:SendToBack"),
    };
    for (int i = 0; i < ids.size(); ++i) {
      auto *action = commands.get(ids.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Image"));
      QCOMPARE(action->uno, unos.at(i));
      QVERIFY(!action->enabled && !action->checkable && !action->stateObserved);
    }

    // Never optimistically enable without STATE_CHANGED + writable graphic selection.
    owned.m_ready = true;
    owned.m_epoch = 17;
    owned.m_nativeEditStateKnown = true;
    owned.m_graphicSelectionKnown = true;
    owned.m_graphicSelectionActive = true;
    owned.m_writerGraphicId = QStringLiteral("12");
    owned.m_graphicGeneration = 3;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);

    for (const auto &uno : unos) {
      owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                           uno.toUtf8() + "=enabled");
      QVERIFY(owned.imageArrangeAvailable(uno));
    }
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);

    // Non-EnabledPayload values must disable, never leak enabled.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:BringToFront=disabled"));
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:BringToFront=enabled"));
    QVERIFY(owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));

    // Read-only, view-read-only, recoveryRequired, and graphic-deselect gates.
    owned.m_readOnly = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled);
    owned.m_readOnly = false;
    owned.m_viewReadOnly = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    owned.m_viewReadOnly = false;
    owned.m_recoveryRequired = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    owned.m_recoveryRequired = false;
    owned.m_graphicSelectionActive = false;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    owned.m_graphicSelectionActive = true;
    emit owned.changed();
    QVERIFY(owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));

    // Stale epoch / generation and raw UNO rejection on clean session.
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:BringToFront"), 16, 3));
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:BringToFront"), 17, 2));
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:SetObjectToForeground"), 17, 3));
    for (const auto &uno : unos) {
      owned.command(uno);
      QVERIFY(owned.imageArrangeError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.imageArrangePending());

    // Live worker + session guards, timeout/malformed quarantine, and
    // spurious ModifiedStatus=true clean no-op restoration.
    auto liveConfig = lm::RuntimeConfig::discover();
    liveConfig.profile = work.path() + "/image-arrange-live-profile";
    session = std::make_unique<lm::DocumentSession>(liveConfig);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("image arrange.odt"));
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(session->m_engine,
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(session->m_engine, [engine = session->m_engine] {
      engine->command(QStringLiteral(".uno:BringToFront"), {}, 802);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QVERIFY(workerUnchanged.at(0).at(2).toString().contains(QStringLiteral("arrange")));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->graphicSelectionGeneration();
    const auto id1 = session->graphicSelectionId();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::imageArrangeFinished);
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  epoch1, gen1));
    QVERIFY(session->imageArrangePending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->imageArrangeAvailable(QStringLiteral(".uno:SendToBack")));
    const auto intent1 = session->m_imageArrangeState->intent;
    QVERIFY(intent1 > 0);
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->imageArrange(QStringLiteral(".uno:SendToBack"),
                                   epoch1, gen1));
    QCOMPARE(session->m_imageArrangeState->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    finished.clear();

    // Stale/mismatched receipts are ignored.
    emit session->m_engine->imageArrangeResult(
        epoch1 - 1, intent1, gen1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit session->m_engine->imageArrangeResult(
        epoch1, intent1 + 1, gen1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit session->m_engine->imageArrangeResult(
        epoch1, intent1, gen1 + 1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit session->m_engine->imageArrangeResult(
        epoch1, intent1, gen1, QStringLiteral("wrong-id"),
        QStringLiteral(".uno:BringToFront"), true, false, {});
    emit session->m_engine->imageArrangeResult(
        epoch1, intent1, gen1, id1, QStringLiteral(".uno:SendToBack"),
        true, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->imageArrangePending());

    // Deadline expiry quarantines safely and protects dirty state.
    session->m_imageArrangeState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->imageArrangePending() &&
            session->m_imageArrangeState->blocked);
    QVERIFY(!session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(session->dirty() &&
            session->m_unconfirmedEdits.contains(intent1));
    ::kill(pid1, SIGCONT);

    // Reopen clears quarantine; test malformed receipt (applied && unchanged).
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->graphicSelectionGeneration();
    const auto id2 = session->graphicSelectionId();
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  epoch2, gen2));
    const auto intent2 = session->m_imageArrangeState->intent;
    emit session->m_engine->imageArrangeResult(
        epoch2, intent2, gen2, id2, QStringLiteral(".uno:BringToFront"),
        true, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(session->m_imageArrangeState->blocked &&
            !session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Clean no-op restores pre-dispatch dirty/history state even when Core
    // emits spurious .uno:ModifiedStatus=true before unchanged completion.
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:SendToBack")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->graphicSelectionGeneration();
    const auto id3 = session->graphicSelectionId();
    QVERIFY(!session->dirty());
    QVERIFY(session->imageArrange(QStringLiteral(".uno:SendToBack"),
                                  epoch3, gen3));
    const auto intent3 = session->m_imageArrangeState->intent;
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(session->m_confirmedDirty && session->dirty());
    emit session->m_engine->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit session->m_engine->imageArrangeResult(
        epoch3, intent3, gen3, id3, QStringLiteral(".uno:SendToBack"),
        false, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[4].toBool() && finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().isEmpty());
    QVERIFY(!session->m_imageArrangeState->blocked);
    QVERIFY(!session->dirty() && !session->m_confirmedDirty &&
            !session->m_unconfirmedEdits.contains(intent3));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending retains dirty/recovery protection and clears
    // pending state cleanly.
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  session->documentEpoch(),
                                  session->graphicSelectionGeneration()));
    QVERIFY(session->imageArrangePending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->imageArrangePending() &&
            !session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    session->close(true);
    session.reset();
#endif
  }
  void imageAlignStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/image-align-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList horizontalIds{
        QStringLiteral("writer.imageAlignLeft"),
        QStringLiteral("writer.imageAlignCenter"),
        QStringLiteral("writer.imageAlignRight"),
    };
    const QStringList verticalIds{
        QStringLiteral("writer.imageAlignTop"),
        QStringLiteral("writer.imageAlignMiddle"),
        QStringLiteral("writer.imageAlignBottom"),
    };
    const QStringList horizontalUnos{
        QStringLiteral(".uno:ObjectAlignLeft"),
        QStringLiteral(".uno:AlignCenter"),
        QStringLiteral(".uno:ObjectAlignRight"),
    };
    const QStringList verticalUnos{
        QStringLiteral(".uno:AlignUp"),
        QStringLiteral(".uno:AlignMiddle"),
        QStringLiteral(".uno:AlignDown"),
    };
    const QStringList allIds = horizontalIds + verticalIds;
    const QStringList allUnos = horizontalUnos + verticalUnos;

    for (int i = 0; i < allIds.size(); ++i) {
      auto *action = commands.get(allIds.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Image"));
      QCOMPARE(action->uno, allUnos.at(i));
      QCOMPARE(action->checkable, i < horizontalIds.size());
      QVERIFY(!action->enabled && !action->checked && !action->stateObserved);
    }

    // Without active writable graphic selection, even STATE_CHANGED=false/true
    // must keep all 6 commands disabled and unchecked.
    owned.m_ready = true;
    owned.m_epoch = 17;
    owned.m_nativeEditStateKnown = true;
    emit owned.changed();
    for (const auto &uno : allUnos) {
      owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                           uno.toUtf8() + "=false");
      QVERIFY(!owned.imageAlignAvailable(uno));
    }
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignLeft=true"));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignLeft"))->checked);
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignLeft=false"));

    // Floating graphic selection enables all 6 (even though IsActivePayload
    // only emits =false/=true and never =enabled!).
    const QByteArray floatingPayload =
        R"(1418, 2828, 1700, 1700, 0, {"id":"12","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"1418","y":"2828"}}],"2":[{"kind":"2","point":{"x":"2268","y":"2828"}}],"3":[{"kind":"3","point":{"x":"3118","y":"2828"}}],"4":[{"kind":"4","point":{"x":"1418","y":"3678"}}],"5":[{"kind":"5","point":{"x":"3118","y":"3678"}}],"6":[{"kind":"6","point":{"x":"1418","y":"4528"}}],"7":[{"kind":"7","point":{"x":"2268","y":"4528"}}],"8":[{"kind":"8","point":{"x":"3118","y":"4528"}}]},"anchor":{"16":[{"id":"12","kind":"16","point":{"x":"1418","y":"1694"}}]}}}})";
    owned.m_writerGraphicId = QStringLiteral("12");
    owned.m_graphicGeneration = 3;
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(!owned.graphicSelectionAsChar());
    for (const auto &id : allIds)
      QVERIFY(commands.get(id)->enabled);

    // Horizontal checked tracking + vertical strictly non-checkable.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignCenter=true"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignMiddle=true"));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignCenter"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignLeft"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignMiddle"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignMiddle"))->checkable);

    // As Character graphic selection disables horizontal 3 and clears checked,
    // while keeping vertical 3 enabled.
    const QByteArray asCharPayload =
        R"(2130, 1712, 1700, 1700, 0, {"id":"12","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"2130","y":"1712"}}],"2":[{"kind":"2","point":{"x":"2980","y":"1712"}}],"3":[{"kind":"3","point":{"x":"3830","y":"1712"}}],"4":[{"kind":"4","point":{"x":"2130","y":"2562"}}],"5":[{"kind":"5","point":{"x":"3830","y":"2562"}}],"6":[{"kind":"6","point":{"x":"2130","y":"3412"}}],"7":[{"kind":"7","point":{"x":"2980","y":"3412"}}],"8":[{"kind":"8","point":{"x":"3830","y":"3412"}}]},"anchor":""}}})";
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, asCharPayload);
    QVERIFY(owned.graphicSelectionAsChar());
    for (const auto &id : horizontalIds) {
      QVERIFY(!commands.get(id)->enabled);
      QVERIFY(!commands.get(id)->checked);
    }
    for (const auto &id : verticalIds)
      QVERIFY(commands.get(id)->enabled);

    // Restore floating selection; test readOnly, viewReadOnly, recoveryRequired,
    // and deselection gates.
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(!owned.graphicSelectionAsChar());
    owned.m_readOnly = true;
    emit owned.changed();
    for (const auto &uno : allUnos)
      QVERIFY(!owned.imageAlignAvailable(uno));
    owned.m_readOnly = false;
    owned.m_viewReadOnly = true;
    emit owned.changed();
    QVERIFY(!owned.imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    owned.m_viewReadOnly = false;
    owned.m_recoveryRequired = true;
    emit owned.changed();
    QVERIFY(!owned.imageAlignAvailable(QStringLiteral(".uno:AlignUp")));
    owned.m_recoveryRequired = false;
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled && !commands.get(id)->checked);

    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(owned.imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));

    // Stale epoch / generation, invalid UNO, and raw UNO rejection on clean session.
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), 16, 3));
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), 17, 2));
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlign"), 17, 3));
    for (const auto &uno : allUnos) {
      owned.command(uno);
      QVERIFY(owned.imageAlignError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.imageAlignPending());

    // Core deduplicates SfxBindings STATE_CHANGED across rapid Undo/Redo and
    // transient GRAPHIC_SELECTION EMPTY/asChar/idChanged callbacks; checked
    // state must survive transient resets while gating on live selection.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignCenter=false"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=true"));
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:AlignCenter")));
    owned.command(QStringLiteral(".uno:Undo"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    emit owned.m_engine->graphicContext(
        17, 4, QStringLiteral("12"), QRectF(1418, 2828, 1700, 1700), {}, 0,
        false);
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, asCharPayload);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=false"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    // Genuine deselection without re-selection clears checked and disables all 6.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=true"));
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    owned.handleCallback(LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    emit owned.m_engine->graphicContext(17, 5, {}, {}, {}, 0, false);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled && !commands.get(id)->checked);

    // Live worker + session guards, timeout/malformed quarantine, and
    // spurious ModifiedStatus=true clean no-op restoration.
    auto liveConfig = lm::RuntimeConfig::discover();
    liveConfig.profile = work.path() + "/image-align-live-profile";
    session = std::make_unique<lm::DocumentSession>(liveConfig);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("image align.odt"));
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(session->m_engine,
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(session->m_engine, [engine = session->m_engine] {
      engine->command(QStringLiteral(".uno:ObjectAlignLeft"), {}, 803);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QVERIFY(workerUnchanged.at(0).at(2).toString().contains(QStringLiteral("align")));
    QVERIFY(!session->dirty());

    // Live worker .uno:Undo -> save -> .uno:Redo checked-state sync on Right.
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    {
      lm::CommandRegistry liveCommands(session.get());
      QTRY_VERIFY_WITH_TIMEOUT(
          liveCommands.get(QStringLiteral("writer.imageAlignRight"))->enabled,
          10000);
      QSignalSpy liveResults(session.get(), &lm::DocumentSession::commandResult);
      QSignalSpy liveAligned(session.get(),
                             &lm::DocumentSession::imageAlignFinished);
      QSignalSpy liveSaved(session.get(), &lm::DocumentSession::saved);
      const auto liveReceipt = [&](const QString &name, int from) {
        for (int i = from; i < liveResults.size(); ++i)
          if (QJsonDocument::fromJson(liveResults[i][0].toByteArray())
                  .object()
                  .value(QStringLiteral("commandName")) == name)
            return true;
        return false;
      };
      int liveSaveCount = 0;
      const auto liveSave = [&](const QString &path) {
        session->save(QUrl::fromLocalFile(path));
        const int expected = ++liveSaveCount;
        QTRY_COMPARE_WITH_TIMEOUT(liveSaved.size(), expected, 10000);
        QVERIFY(liveSaved.last()[0].toBool());
        QTRY_VERIFY(!session->dirty());
      };
      QVERIFY(liveCommands.trigger(QStringLiteral("writer.imageAlignRight")));
      QTRY_COMPARE_WITH_TIMEOUT(liveAligned.size(), 1, 10000);
      QVERIFY(liveAligned.last()[4].toBool() && !liveAligned.last()[5].toBool());
      QTRY_VERIFY(liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      liveSave(work.path() + "/image-align-live-applied.odt");

      int n = liveResults.size();
      QTRY_VERIFY(liveCommands.get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(liveCommands.trigger(QStringLiteral("edit.undo")));
      QTRY_VERIFY(liveReceipt(QStringLiteral(".uno:Undo"), n));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->imageAlignAvailable(
                  QStringLiteral(".uno:ObjectAlignRight")),
          10000);
      QTRY_VERIFY(!liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      liveSave(work.path() + "/image-align-live-undone.odt");

      n = liveResults.size();
      QTRY_VERIFY(liveCommands.get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(liveCommands.trigger(QStringLiteral("edit.redo")));
      QTRY_VERIFY(liveReceipt(QStringLiteral(".uno:Redo"), n));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->imageAlignAvailable(
                  QStringLiteral(".uno:ObjectAlignRight")),
          10000);
      QTRY_VERIFY(liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      QVERIFY(session->imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
      liveSave(work.path() + "/image-align-live-redone.odt");
    }
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);

#ifdef Q_OS_UNIX
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->graphicSelectionGeneration();
    const auto id1 = session->graphicSelectionId();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::imageAlignFinished);
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                epoch1, gen1));
    QVERIFY(session->imageAlignPending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->imageAlignAvailable(QStringLiteral(".uno:AlignCenter")));
    const auto intent1 = session->m_imageAlignState->intent;
    QVERIFY(intent1 > 0);
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->imageAlign(QStringLiteral(".uno:AlignCenter"),
                                 epoch1, gen1));
    QCOMPARE(session->m_imageAlignState->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    finished.clear();

    // Stale/mismatched receipts are ignored.
    emit session->m_engine->imageAlignResult(
        epoch1 - 1, intent1, gen1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit session->m_engine->imageAlignResult(
        epoch1, intent1 + 1, gen1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit session->m_engine->imageAlignResult(
        epoch1, intent1, gen1 + 1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit session->m_engine->imageAlignResult(
        epoch1, intent1, gen1, QStringLiteral("wrong-id"),
        QStringLiteral(".uno:ObjectAlignLeft"), true, false, {});
    emit session->m_engine->imageAlignResult(
        epoch1, intent1, gen1, id1, QStringLiteral(".uno:AlignCenter"),
        true, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->imageAlignPending());

    // Deadline expiry quarantines safely and protects dirty state.
    session->m_imageAlignState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->imageAlignPending() &&
            session->m_imageAlignState->blocked);
    QVERIFY(!session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    QVERIFY(session->dirty() &&
            session->m_unconfirmedEdits.contains(intent1));
    ::kill(pid1, SIGCONT);

    // Reopen clears quarantine; test malformed receipt (applied && unchanged).
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->graphicSelectionGeneration();
    const auto id2 = session->graphicSelectionId();
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                epoch2, gen2));
    const auto intent2 = session->m_imageAlignState->intent;
    emit session->m_engine->imageAlignResult(
        epoch2, intent2, gen2, id2, QStringLiteral(".uno:ObjectAlignLeft"),
        true, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(session->m_imageAlignState->blocked &&
            !session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Clean no-op restores pre-dispatch dirty/history state even when Core
    // emits spurious .uno:ModifiedStatus=true before unchanged completion.
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:AlignUp")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->graphicSelectionGeneration();
    const auto id3 = session->graphicSelectionId();
    QVERIFY(!session->dirty());
    QVERIFY(session->imageAlign(QStringLiteral(".uno:AlignUp"),
                                epoch3, gen3));
    const auto intent3 = session->m_imageAlignState->intent;
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(session->m_confirmedDirty && session->dirty());
    emit session->m_engine->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit session->m_engine->imageAlignResult(
        epoch3, intent3, gen3, id3, QStringLiteral(".uno:AlignUp"),
        false, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[4].toBool() && finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().isEmpty());
    QVERIFY(!session->m_imageAlignState->blocked);
    QVERIFY(!session->dirty() && !session->m_confirmedDirty &&
            !session->m_unconfirmedEdits.contains(intent3));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending retains dirty/recovery protection and clears
    // pending state cleanly.
    open(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                session->documentEpoch(),
                                session->graphicSelectionGeneration()));
    QVERIFY(session->imageAlignPending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->imageAlignPending() &&
            !session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    session->close(true);
    session.reset();
#endif
  }
  void listStructureStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/list-structure-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList ids{
        QStringLiteral("writer.listPromote"),
        QStringLiteral("writer.listDemote"),
        QStringLiteral("writer.listPromoteSubLevels"),
        QStringLiteral("writer.listDemoteSubLevels"),
        QStringLiteral("writer.listInsertUnnumbered"),
    };
    const QStringList unos{
        QStringLiteral(".uno:IncrementLevel"),
        QStringLiteral(".uno:DecrementLevel"),
        QStringLiteral(".uno:IncrementSubLevels"),
        QStringLiteral(".uno:DecrementSubLevels"),
        QStringLiteral(".uno:InsertNeutralParagraph"),
    };
    for (int i = 0; i < ids.size(); ++i) {
      auto *action = commands.get(ids.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Paragraph"));
      QCOMPARE(action->uno, unos.at(i));
      QVERIFY(!action->checkable && action->icon.isEmpty() &&
              action->shortcut.isEmpty());
      QVERIFY(!action->enabled && !action->checked && !action->stateObserved);
    }

    owned.m_ready = true;
    owned.m_epoch = 17;
    owned.m_contextValid = true;
    owned.m_contextNoSelection = true;
    owned.m_contextText = QStringLiteral("Item");
    owned.m_contextCursor = owned.m_contextAnchor = 2;
    owned.m_textContextGeneration = 5;
    owned.m_graphicSelectionKnown = true;
    owned.m_graphicSelectionActive = false;
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=true"));
    // Plain paragraph / mixed selection keeps all 5 disabled.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=false"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultNumbering=false"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=enabled"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=enabled"));
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);

    // Level 0 bullet list enables demote + unnumbered only.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=true"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=disabled"));
    QVERIFY(!commands.get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Level 9 numbered list enables promote + unnumbered only.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=false"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultNumbering=true"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=disabled"));
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=enabled"));
    QVERIFY(commands.get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Mid-level enables all 5; readOnly / viewReadOnly / EditDoc=disabled /
    // recoveryRequired / graphicSelection disable all 5.
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=enabled"));
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=disabled"));
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    owned.handleCallback(LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=true"));
    owned.m_readOnly = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    owned.m_readOnly = false;
    owned.m_viewReadOnly = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    owned.m_viewReadOnly = false;
    owned.m_recoveryRequired = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    owned.m_recoveryRequired = false;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);

    // Stale epoch/generation, excluded commands, and raw UNO rejection.
    QVERIFY(!owned.applyListStructure(QStringLiteral(".uno:IncrementLevel"), 16, 5));
    QVERIFY(!owned.applyListStructure(QStringLiteral(".uno:IncrementLevel"), 17, 4));
    for (const auto &excluded : {QStringLiteral(".uno:MoveUp"),
                                 QStringLiteral(".uno:MoveDown"),
                                 QStringLiteral(".uno:MoveUpSubItems"),
                                 QStringLiteral(".uno:MoveDownSubItems"),
                                 QStringLiteral(".uno:OutlineBullet")}) {
      QVERIFY(!owned.applyListStructure(excluded, 17, 5));
    }
    for (const auto &uno : unos) {
      owned.command(uno);
      QVERIFY(owned.listStructureError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.listStructurePending());

    // Live worker + session guards, timeout/malformed quarantine, and clean
    // no-op restoration (both clean and previously-dirty).
    auto liveConfig = lm::RuntimeConfig::discover();
    liveConfig.profile = work.path() + "/list-structure-live-profile";
    session = std::make_unique<lm::DocumentSession>(liveConfig);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("number list validation.odt"));
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(session->m_engine,
                               &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy workerResult(session->m_engine,
                            &lm::LibreOfficeEngine::listStructureResult);
    QMetaObject::invokeMethod(session->m_engine, [engine = session->m_engine] {
      engine->command(QStringLiteral(".uno:DecrementLevel"), {}, 805);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(workerResult.size(), 1, 10000);
    QVERIFY(!workerResult.last()[4].toBool() && !workerResult.last()[5].toBool());
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->textContextGeneration();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::listStructureFinished);
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        epoch1, gen1));
    QVERIFY(session->listStructurePending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->listStructureAvailable(
        QStringLiteral(".uno:InsertNeutralParagraph")));
    const auto intent1 = session->m_listStructureState->intent;
    QVERIFY(intent1 > 0);
    QVERIFY(!session->applyListStructure(
        QStringLiteral(".uno:InsertNeutralParagraph"), epoch1, gen1));
    QCOMPARE(session->m_listStructureState->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    finished.clear();

    // Pending list-structure operation blocks concurrent commands, undo/redo
    // history, save, saveAs, export*, and saveCopy without mutating history.
    const auto editGenBefore = session->m_editGeneration;
    QCOMPARE(session->m_unconfirmedEdits.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent1));

    session->command(QStringLiteral(".uno:Bold"));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(session->m_editGeneration, editGenBefore);
    QCOMPARE(session->m_unconfirmedEdits.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent1));

    session->command(QStringLiteral(".uno:Undo"));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(session->m_editGeneration, editGenBefore);
    QCOMPARE(session->m_unconfirmedEdits.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent1));

    const auto undoGen = session->undoRedoHistoryGeneration() + 1;
    emit session->m_engine->undoRedoHistory(
        epoch1, undoGen, {QStringLiteral("Prior edit")}, {}, {});
    QVERIFY(session->undoRedoHistoryKnown());
    QVERIFY(!session->applyUndoRedoHistory(QStringLiteral("edit.undo"), 1,
                                            epoch1, undoGen));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(session->m_editGeneration, editGenBefore);
    QCOMPARE(session->m_unconfirmedEdits.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent1));

    QTemporaryDir pendingTargets;
    QVERIFY(pendingTargets.isValid());
    QSignalSpy savedSpy(session.get(), &lm::DocumentSession::saved);
    QSignalSpy exportedPdfSpy(session.get(), &lm::DocumentSession::exportedPdf);
    QSignalSpy exportedEpubSpy(session.get(),
                                &lm::DocumentSession::exportedEpub);
    QSignalSpy exportedHtmlSpy(session.get(),
                                &lm::DocumentSession::exportedHtml);
    QSignalSpy savedCopySpy(session.get(), &lm::DocumentSession::savedCopy);

    session->save();
    QTRY_COMPARE(savedSpy.size(), 1);
    QVERIFY(!savedSpy.last()[0].toBool());
    QVERIFY(!session->savePending() &&
            session->lifecycle() != lm::DocumentSession::Saving &&
            session->m_saveRequest == 0);
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));

    const auto saveAsPath =
        pendingTargets.filePath(QStringLiteral("list-pending.odt"));
    session->saveAs(QUrl::fromLocalFile(saveAsPath), QStringLiteral("odt"),
                    epoch1);
    QTRY_COMPARE(savedSpy.size(), 2);
    QVERIFY(!savedSpy.last()[0].toBool());
    QVERIFY(!session->savePending() && session->m_saveRequest == 0);
    QVERIFY(!QFileInfo::exists(saveAsPath));

    const auto pdfPath =
        pendingTargets.filePath(QStringLiteral("list-pending.pdf"));
    session->exportPdf(QUrl::fromLocalFile(pdfPath), epoch1);
    QTRY_COMPARE(exportedPdfSpy.size(), 1);
    QVERIFY(!exportedPdfSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(pdfPath));

    const auto epubPath =
        pendingTargets.filePath(QStringLiteral("list-pending.epub"));
    session->exportEpub(QUrl::fromLocalFile(epubPath), epoch1);
    QTRY_COMPARE(exportedEpubSpy.size(), 1);
    QVERIFY(!exportedEpubSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(epubPath));

    const auto htmlPath =
        pendingTargets.filePath(QStringLiteral("list-pending.html"));
    session->exportHtml(QUrl::fromLocalFile(htmlPath), epoch1);
    QTRY_COMPARE(exportedHtmlSpy.size(), 1);
    QVERIFY(!exportedHtmlSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(htmlPath));

    const auto copyPath =
        pendingTargets.filePath(QStringLiteral("list-pending-copy.odt"));
    session->saveCopy(QUrl::fromLocalFile(copyPath), epoch1);
    QTRY_COMPARE(savedCopySpy.size(), 1);
    QVERIFY(!savedCopySpy.last()[0].toBool());
    QVERIFY(!session->copyPending() && !QFileInfo::exists(copyPath));

    QVERIFY(session->listStructurePending() && session->dirty() &&
            !session->recoveryRequired());
    QCOMPARE(session->m_listStructureState->intent, intent1);
    QCOMPARE(session->m_editGeneration, editGenBefore);
    QCOMPARE(session->m_unconfirmedEdits.size(), 1);
    QVERIFY(session->m_unconfirmedEdits.contains(intent1));

    // Stale/mismatched receipts are ignored.
    emit session->m_engine->listStructureResult(
        epoch1 - 1, intent1, gen1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit session->m_engine->listStructureResult(
        epoch1, intent1 + 1, gen1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit session->m_engine->listStructureResult(
        epoch1, intent1, gen1 + 1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit session->m_engine->listStructureResult(
        epoch1, intent1, gen1, QStringLiteral(".uno:IncrementLevel"), true,
        false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->listStructurePending());

    // Deadline expiry quarantines safely.
    session->m_listStructureState->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->listStructurePending() &&
            session->m_listStructureState->blocked);
    QVERIFY(!session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            session->m_unconfirmedEdits.contains(intent1));
    ::kill(pid1, SIGCONT);

    // Malformed receipt (applied && unchanged) quarantines.
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->textContextGeneration();
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        epoch2, gen2));
    const auto intent2 = session->m_listStructureState->intent;
    emit session->m_engine->listStructureResult(
        epoch2, intent2, gen2, QStringLiteral(".uno:DecrementLevel"), true,
        true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(session->m_listStructureState->blocked &&
            session->recoveryRequired());
    QVERIFY(session->dirty() && session->m_unconfirmedEdits.contains(intent2));
    ::kill(pid2, SIGCONT);

    // Unchanged no-op restores pre-dispatch clean state with non-empty error
    // and NO quarantine, even across spurious ModifiedStatus=true.
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementSubLevels")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->textContextGeneration();
    QVERIFY(!session->dirty());
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementSubLevels"), epoch3, gen3));
    const auto intent3 = session->m_listStructureState->intent;
    session->handleCallback(LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(session->m_confirmedDirty && session->dirty());
    emit session->m_engine->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit session->m_engine->listStructureResult(
        epoch3, intent3, gen3, QStringLiteral(".uno:DecrementSubLevels"),
        false, true,
        QStringLiteral("LibreOffice left the list structure unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
    QCOMPARE(finished.last()[5].toString(),
             QStringLiteral("LibreOffice left the list structure unchanged"));
    QVERIFY(!session->m_listStructureState->blocked &&
            !session->recoveryRequired());
    QVERIFY(!session->dirty() && !session->m_confirmedDirty &&
            !session->m_unconfirmedEdits.contains(intent3));
    QVERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementSubLevels")));

    // Unchanged no-op also preserves pre-existing dirty/history state.
    session->m_dirty = true;
    session->m_confirmedDirty = false;
    session->m_validatedHistoryBoundary = true;
    session->m_dirtyReason = QStringLiteral("Prior edit");
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementSubLevels"), epoch3, gen3));
    const auto intent3b = session->m_listStructureState->intent;
    emit session->m_engine->editUnchanged(epoch3, intent3b,
                                          QStringLiteral("unchanged"));
    emit session->m_engine->listStructureResult(
        epoch3, intent3b, gen3, QStringLiteral(".uno:DecrementSubLevels"),
        false, true,
        QStringLiteral("LibreOffice left the list structure unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
    QVERIFY(session->dirty() && !session->m_confirmedDirty &&
            session->m_validatedHistoryBoundary);
    QCOMPARE(session->m_dirtyReason, QStringLiteral("Prior edit"));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending triggers failDisconnected cleanly.
    open(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementLevel"), session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->listStructurePending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->listStructurePending() &&
            !session->listStructureAvailable(
                QStringLiteral(".uno:DecrementLevel")));
    session->close(true);
    session.reset();
#endif
  }
  void cleanupTestCase() { session.reset(); }
};
QTEST_MAIN(LogicHardeningTests)
#include "LogicHardeningTests.moc"
