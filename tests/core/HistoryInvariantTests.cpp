#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>

class HistoryInvariantTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  QString document;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    document = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); }
  void lateHistoryAfterNewerInput() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/history-input-profile";
    lm::DocumentSession owned(config);
    using Access = lm::test::SessionTestAccess;
    Access::ready(owned) = true;
    Access::epoch(owned) = 17;
    auto *engine = Access::engine(owned);
    emit engine->undoRedoHistory(17, 4, {"Paste"}, {}, {});
    QVERIFY(owned.undoRedoHistoryKnown());
    owned.key(LOK_KEYEVENT_KEYINPUT, 'b', 513);
    const auto first = Access::editGeneration(owned);
    QVERIFY(first);
    QVERIFY(!owned.undoRedoHistoryKnown());
    owned.key(LOK_KEYEVENT_KEYINPUT, 'b', 513);
    const auto second = Access::editGeneration(owned);
    QVERIFY(second > first);
    // Higher delivery generations, identical labels, different input.
    emit engine->undoRedoHistory(17, 5, {"Paste"}, {}, {});
    emit engine->undoRedoHistory(17, 6, {"Typing", "Paste"}, {}, {}, first);
    emit engine->undoRedoHistory(16, 7, {"Typing", "Paste"}, {}, {}, second);
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(4));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QVERIFY(!owned.applyUndoRedoHistory("edit.undo", 1, 17, 6));
    QCOMPARE(Access::editGeneration(owned), second);
    emit engine->undoRedoHistory(17, 8, {"Typing", "Paste"}, {}, {}, second);
    QVERIFY(owned.undoRedoHistoryKnown());
    emit engine->undoRedoHistory(17, 9, {"Paste"}, {}, {}, first);
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(8));
    QCOMPARE(owned.undoHistory().size(), 2);
    QVERIFY(owned.dirty());
  }
  void undoRedoHistoryCatalogueGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/undo-redo-history-profile";
    lm::DocumentSession owned(config);
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 17;

    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
        17, 4,
        {QStringLiteral("Typing: Gamma"), QStringLiteral("Typing: Beta")},
        {QStringLiteral("Redo first")}, {});
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(4));
    QVERIFY(owned.undoRedoHistoryKnown());
    QCOMPARE(owned.undoHistory().size(), 2);
    QCOMPARE(owned.redoHistory().size(), 1);

    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
        16, 5, {QStringLiteral("Wrong document")}, {}, {});
    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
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
    lm::test::SessionTestAccess::readOnly(owned) = true;
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 17, 4));

    lm::test::SessionTestAccess::readOnly(owned) = false;
    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
        17, 5, {QStringLiteral("Line\nBreak")}, {}, {});
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(5));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QVERIFY(owned.undoHistory().isEmpty());
    QVERIFY(owned.undoRedoHistoryError().contains("Malformed"));

    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
        17, 6, {}, {}, QStringLiteral("Native history unavailable"));
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(6));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QCOMPARE(owned.undoRedoHistoryError(),
             QStringLiteral("Native history unavailable"));

    emit lm::test::SessionTestAccess::engine(owned)->undoRedoHistory(
        17, 7, {QStringLiteral("Typing: Delta")}, {}, {});
    QVERIFY(owned.undoRedoHistoryKnown());
    emit lm::test::SessionTestAccess::engine(owned)->failed(17, QStringLiteral("Helper disconnected"));
    QCOMPARE(owned.undoRedoHistoryGeneration(), quint64(0));
    QVERIFY(!owned.undoRedoHistoryKnown());
    QVERIFY(owned.undoHistory().isEmpty() && owned.redoHistory().isEmpty());
    QVERIFY(owned.undoRedoHistoryError().isEmpty());
    QCOMPARE(lm::test::SessionTestAccess::undoRedoHistoryError(owned),
             QStringLiteral("Helper disconnected"));
    QCOMPARE(owned.error(), QStringLiteral("Helper disconnected"));
    QVERIFY(!owned.applyUndoRedoHistory(
        QStringLiteral("edit.undo"), 1, 17, 7));
  }
  void validatedHistorySurvivesSaveWithoutBlessingUnknownEdits() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto path = session->documentUrl().toLocalFile();

    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = true;
    lm::test::SessionTestAccess::unconfirmedEdits(*session).clear();
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::saveRequest(*session) = 41;
    lm::test::SessionTestAccess::saveGeneration(*session) = lm::test::SessionTestAccess::editGeneration(*session);
    lm::test::SessionTestAccess::savePath(*session) = path;
    emit lm::test::SessionTestAccess::engine(*session)->saved(session->documentEpoch(), 41, true);
    QVERIFY(!session->dirty());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).isEmpty());
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));

    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    QVERIFY(intent && !lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    // Even a stale/incorrectly retained history bit must not turn an
    // unresolved edit into trusted history when Save acknowledges it.
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::saveRequest(*session) = 42;
    lm::test::SessionTestAccess::saveGeneration(*session) = lm::test::SessionTestAccess::editGeneration(*session);
    lm::test::SessionTestAccess::savePath(*session) = path;
    emit lm::test::SessionTestAccess::engine(*session)->saved(session->documentEpoch(), 42, true);
    QVERIFY(!session->dirty());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).isEmpty());
    QVERIFY(!lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
  }
  void noOpUndoRedoCut() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1283);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1286);
    barrier();
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->dirtyStateUnknown());
  }
  void failedCommandRetainsUnknown() {
    openInSession(lm::test::fixtureFilePath(QStringLiteral("blank validation.odt")));
    session->command(".uno:LMGuaranteedNonexistentCommand");
    barrier();
    QVERIFY(session->dirty());
    QVERIFY(session->dirtyStateUnknown());
    QVERIFY(!session->dirtyStateReason().isEmpty());
    // Failed asynchronous UNO dispatch is not proof of no partial mutation.
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(QUrl::fromLocalFile(harness.workPath() + "/confirmed.odt"));
    QTRY_VERIFY(!saved.isEmpty());
    QVERIFY(saved.last().first().toBool());
    QVERIFY(!session->dirty());
  }
  void cancelledCompositionIsConservative() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    session->composition(LOK_EXT_TEXTINPUT, "temporary preedit");
    session->composition(LOK_EXT_TEXTINPUT, "");
    session->composition(LOK_EXT_TEXTINPUT_END, "");
    barrier();
    QVERIFY(session->dirty());
    QVERIFY(!session->dirtyStateReason().isEmpty());
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->command(".uno:SelectAll");
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last().first().toString().trimmed(), QString());
    // The public API posts composition asynchronously; cancellation cannot
    // certify global document state. Keep the unknown guard until save.
  }
  void rejectedReplacementRemainsClean() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textContextValid());
    const auto text = session->surroundingText();
    const auto cursor = session->cursorPosition();
    QSignalSpy rejected(session,
                        &lm::DocumentSession::replacementRejected);
    QVERIFY(session->replaceTextContext(text, cursor, 1, 1, "invalid range"));
    QTRY_VERIFY(!rejected.isEmpty());
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->replaceTextContext("stale text", cursor, -1, 1, "stale"));
    QVERIFY(!session->dirty());
  }
};
QTEST_MAIN(HistoryInvariantTests)
#include "HistoryInvariantTests.moc"
