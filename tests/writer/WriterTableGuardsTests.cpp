#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/formatting/TableSplitSessionState.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/TableActions.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterTableGuardsTests : public QObject {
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
  QString formattingEvidenceDir() const {
    const QString base = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    return base.isEmpty() ? QString()
                          : QDir(base).filePath(QStringLiteral("writer-table-guards"));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); }
  void tableSelectionCannotMasqueradeAsCollapsedCursor() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt"));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy rejected(session, &lm::DocumentSession::tableInsertionRejected);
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
    const auto baseline = harness.workPath() + "/selected-table baseline.odt";
    const auto after = harness.workPath() + "/selected-table after.odt";
    session->save(QUrl::fromLocalFile(baseline)); QTRY_COMPARE(saved.size(), 1);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto text = session->surroundingText(); const int cursor = session->cursorPosition();
    const auto epoch = session->documentEpoch();
    const auto caret = session->caret();
    from = results.size();
    QSignalSpy tableSelected(session, &lm::DocumentSession::tableSelectionFinished);
    QTRY_VERIFY(session->tableSelectionAvailable());
    QVERIFY(session->selectTable(epoch));
    QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), 1, 10000);
    QVERIFY(tableSelected.last()[2].toBool() && tableSelected.last()[3].toString().isEmpty());
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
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
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [this, text, cursor, epoch] {
      lm::test::SessionTestAccess::engine(*session)->insertTable(1, 1, text, cursor, epoch, 0);
    });
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), 2, 10000);
    QSignalSpy replacement(session, &lm::DocumentSession::replacementRejected);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [this, text, cursor] {
      lm::test::SessionTestAccess::engine(*session)->replaceTextContext(text, cursor, 0, 0, "NOT INSERTED", 0);
    });
    QTRY_COMPARE_WITH_TIMEOUT(replacement.size(), 1, 10000);
    QSignalSpy navigation(lm::test::SessionTestAccess::engine(*session), &lm::LibreOfficeEngine::pageNavigationResult);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [this, text, cursor, epoch, caret] {
      lm::test::SessionTestAccess::engine(*session)->goToPage(1, text, cursor, caret, epoch, 997, cursor);
    });
    QTRY_COMPARE_WITH_TIMEOUT(navigation.size(), 1, 10000);
    QVERIFY(!navigation.last()[6].toString().isEmpty());
    session->save(QUrl::fromLocalFile(after)); QTRY_COMPARE(saved.size(), 2);
    QVERIFY(saved.last()[0].toBool());
    if (const auto output = formattingEvidenceDir(); !output.isEmpty()) {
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
  void sortPreparationIsSingleUseAndContextBound() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(lm::test::SessionTestAccess::nativeTextSelectionActive(*session), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy prepared(session,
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
    QCOMPARE(lm::test::SessionTestAccess::preparedSortSelectionTicket(*session), ticket);
    QCOMPARE(lm::test::SessionTestAccess::preparedSortSelectionSha256(*session).size(), 32);

    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextGeneration() != generation,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY(!prepared.last()[4].toBool());
    QVERIFY(!lm::test::SessionTestAccess::preparedSortSelectionTicket(*session));
    QVERIFY(!session->sortSelection(QStringLiteral("text"), false, epoch,
                                    generation, ticket));
    QVERIFY(!session->dirty());

    const auto commandsBefore = lm::test::SessionTestAccess::unconfirmedEdits(*session).size();
    session->command(".uno:SortDialog");
    session->command(".uno:TableSort");
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), commandsBefore);
    QVERIFY(!session->dirty());
    QVERIFY(session->sortError().contains("typed Sort API"));
  }
  void sortSafeNoOpRestoresBoundaryAndUncertainResultQuarantines() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 79;
    constexpr quint64 ticket = 17;
    QSignalSpy finished(session,
                        &lm::DocumentSession::sortSelectionFinished);

    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = true;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session) = QStringLiteral("pre-existing verified edit");
    auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingSortIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingSortContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingSortSelectionTicket(*session) = ticket;
    lm::test::SessionTestAccess::pendingSortMode(*session) = QStringLiteral("text");
    lm::test::SessionTestAccess::pendingSortDescending(*session) = false;
    lm::test::SessionTestAccess::pendingSortWasDirty(*session) = true;
    lm::test::SessionTestAccess::pendingSortWasConfirmedDirty(*session) = true;
    lm::test::SessionTestAccess::pendingSortValidatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::pendingSortDirtyReason(*session) =
        QStringLiteral("pre-existing verified edit");
    lm::test::SessionTestAccess::sortDeadline(*session)->start(60000);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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
    QSignalSpy exported(session, &lm::DocumentSession::exportedPdf);
    session->exportPdf(
        QUrl::fromLocalFile(targets.filePath("sort-pending.pdf")), epoch);
    QTRY_COMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());
    QSignalSpy copied(session, &lm::DocumentSession::savedCopy);
    session->saveCopy(
        QUrl::fromLocalFile(targets.filePath("sort-pending-copy.odt")),
        epoch);
    QTRY_COMPARE(copied.size(), 1);
    QVERIFY(!copied.last()[0].toBool());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent, QStringLiteral("Sort rejected before mutation"));
    QVERIFY(lm::test::SessionTestAccess::pendingSortNoMutationObserved(*session));
    emit lm::test::SessionTestAccess::engine(*session)->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("text"), false,
        false, true, false, QStringLiteral("selection changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[5].toBool());
    QVERIFY(!session->sortPending() && session->ready() &&
            !session->recoveryRequired());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::confirmedDirty(*session));
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session),
             QStringLiteral("pre-existing verified edit"));
    QVERIFY(!lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = false;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session).clear();
    intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingSortIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingSortContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingSortSelectionTicket(*session) = ticket + 1;
    lm::test::SessionTestAccess::pendingSortMode(*session) = QStringLiteral("table");
    lm::test::SessionTestAccess::pendingSortDescending(*session) = true;
    lm::test::SessionTestAccess::pendingSortWasDirty(*session) = false;
    lm::test::SessionTestAccess::pendingSortWasConfirmedDirty(*session) = false;
    lm::test::SessionTestAccess::pendingSortValidatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::sortDeadline(*session)->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("table"), true,
        false, true, false, QStringLiteral("forged safe result"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[5].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedSortIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());

    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit lm::test::SessionTestAccess::engine(*session)->sortSelectionResult(
        epoch, intent, generation, QStringLiteral("table"), true,
        true, false, true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 2);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedSortIntent(*session), quint64(0));
  }
  void tableToTextSafeLookingResultWithoutNoMutationProofQuarantines() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 63;
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTableToTextIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTableToTextContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTableToTextDelimiter(*session) = QStringLiteral("\t");
    lm::test::SessionTestAccess::pendingTableToTextWasDirty(*session) = false;
    lm::test::SessionTestAccess::pendingTableToTextWasConfirmedDirty(*session) = false;
    lm::test::SessionTestAccess::pendingTableToTextValidatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::pendingTableToTextNoMutationObserved(*session) = false;
    lm::test::SessionTestAccess::tableToTextDeadline(*session)->start(60000);
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableToTextFinished);

    // A typed false/false result is only the second half of the proof. Without
    // the matching editUnchanged signal it may be forged, reordered or omit a
    // post-dispatch mutation, so it must retain the intent and quarantine.
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    QVERIFY(session->dirty());
    QVERIFY(!lm::test::SessionTestAccess::pendingTableToTextNoMutationObserved(*session));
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const QString priorReason = dirtyBefore
        ? QStringLiteral("Existing bounded edit") : QString();
    const auto configureBoundary = [&] {
      lm::test::SessionTestAccess::dirty(*session) = dirtyBefore;
      lm::test::SessionTestAccess::confirmedDirty(*session) = confirmedDirtyBefore;
      lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = validatedHistoryBefore;
      lm::test::SessionTestAccess::dirtyReason(*session) = priorReason;
      lm::test::SessionTestAccess::unconfirmedEdits(*session).clear();
      lm::test::SessionTestAccess::visualEditPending(*session) = false;
    };

    // Exercise the synchronous second validation after markEdited(). A
    // reentrant observer changes the table generation while the reservation
    // sentinel owns the request; rejection must restore the exact snapshot.
    configureBoundary();
    lm::test::SessionTestAccess::nativeEditStateKnown(*session) = true;
    lm::test::SessionTestAccess::viewReadOnly(*session) = lm::test::SessionTestAccess::readOnly(*session) = false;
    lm::test::SessionTestAccess::recoveryRequired(*session) = false;
    lm::test::SessionTestAccess::tableCommandsEnabled(*session).insert(QStringLiteral(".uno:SplitCell"));
    lm::test::SessionTestAccess::tableContextValid(*session) = true;
    lm::test::SessionTestAccess::tableContextGeneration(*session) = 71;
    lm::test::SessionTestAccess::tableRow(*session) = lm::test::SessionTestAccess::tableColumn(*session) = 0;
    lm::test::SessionTestAccess::tableRows(*session) = lm::test::SessionTestAccess::tableColumns(*session) = 1;
    lm::test::SessionTestAccess::contextText(*session) = QStringLiteral("cell");
    lm::test::SessionTestAccess::contextCursor(*session) = lm::test::SessionTestAccess::contextAnchor(*session) = 4;
    lm::test::SessionTestAccess::contextValid(*session) = lm::test::SessionTestAccess::contextNoSelection(*session) = true;
    lm::test::SessionTestAccess::selectionValid(*session) = false;
    lm::test::SessionTestAccess::graphicSelectionKnown(*session) = true;
    lm::test::SessionTestAccess::graphicSelectionActive(*session) = false;
    QVERIFY(session->tableToTextAvailable());
    QMetaObject::Connection reentrant;
    reentrant = connect(
        session, &lm::DocumentSession::changed, this, [&] {
          if (lm::test::SessionTestAccess::pendingTableToTextIntent(*session) ==
              std::numeric_limits<quint64>::max()) {
            ++lm::test::SessionTestAccess::tableContextGeneration(*session);
            disconnect(reentrant);
          }
        }, Qt::DirectConnection);
    QVERIFY(!session->convertTableToText(
        QStringLiteral("\t"), session->documentEpoch(), 71));
    disconnect(reentrant);
    QVERIFY(!session->tableToTextPending());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).isEmpty());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::confirmedDirty(*session), confirmedDirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::validatedHistoryBoundary(*session), validatedHistoryBefore);
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), priorReason);
    QVERIFY(!lm::test::SessionTestAccess::pendingTableToTextWasDirty(*session));
    QVERIFY(!lm::test::SessionTestAccess::pendingTableToTextWasConfirmedDirty(*session));
    QVERIFY(!lm::test::SessionTestAccess::pendingTableToTextValidatedHistoryBoundary(*session));
    QVERIFY(lm::test::SessionTestAccess::pendingTableToTextDirtyReason(*session).isEmpty());

    // A worker pre-dispatch rejection emits a generic editUnchanged followed
    // by the owned typed result. The first signal must retain the guard (and
    // therefore never expose a transient false-clean state); only the paired
    // result may restore the exact pre-reservation boundary.
    configureBoundary();
    const auto epoch = session->documentEpoch();
    const auto generation = lm::test::SessionTestAccess::tableContextGeneration(*session);
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTableToTextIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTableToTextContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTableToTextDelimiter(*session) = QStringLiteral("\t");
    lm::test::SessionTestAccess::pendingTableToTextWasDirty(*session) = dirtyBefore;
    lm::test::SessionTestAccess::pendingTableToTextWasConfirmedDirty(*session) = confirmedDirtyBefore;
    lm::test::SessionTestAccess::pendingTableToTextValidatedHistoryBoundary(*session) =
        validatedHistoryBefore;
    lm::test::SessionTestAccess::pendingTableToTextDirtyReason(*session) = priorReason;
    lm::test::SessionTestAccess::tableToTextDeadline(*session)->start(60000);
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableToTextFinished);
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent,
        QStringLiteral("Table to Text rejected before mutation"));
    QTRY_VERIFY(lm::test::SessionTestAccess::tableToTextError(*session).contains("rejected"));
    QVERIFY(session->tableToTextPending());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    QVERIFY(lm::test::SessionTestAccess::pendingTableToTextNoMutationObserved(*session));
    QVERIFY(session->dirty());
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session),
             QStringLiteral("Edit intent awaits authoritative native confirmation"));
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).isEmpty());
    QVERIFY(!lm::test::SessionTestAccess::pendingTableToTextNoMutationObserved(*session));
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::confirmedDirty(*session), confirmedDirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::validatedHistoryBoundary(*session), validatedHistoryBefore);
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), priorReason);
    QVERIFY(session->ready() && !session->recoveryRequired());
  }
  void textToTableNativeSelectionPreparationIsBoundAndInvalidated() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(lm::test::SessionTestAccess::nativeTextSelectionActive(*session), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable(), 10000);
    QVERIFY(!session->textSelectionValid() ||
            session->anchorPosition() != session->cursorPosition());

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto catalogueGeneration = lm::test::SessionTestAccess::redlineCatalogueGeneration(*session);
    QVERIFY(catalogueGeneration);

    // Text to Table is unsafe while tracked changes exist because Core accepts
    // the conversion inside redlines.  The authoritative document catalogue,
    // including its readiness/error state, therefore gates both visibility and
    // capture rather than trying to infer selection-local redline absence.
    lm::test::SessionTestAccess::redlines(*session) = {
        QVariantMap{{"id", QStringLiteral("synthetic-redline")}}};
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    QVERIFY(!session->textToTablePending());
    lm::test::SessionTestAccess::redlines(*session).clear();
    lm::test::SessionTestAccess::redlineCatalogueGeneration(*session) = 0;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    lm::test::SessionTestAccess::redlineCatalogueGeneration(*session) = catalogueGeneration;
    lm::test::SessionTestAccess::redlineCatalogueError(*session) = QStringLiteral("catalogue unavailable");
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    lm::test::SessionTestAccess::redlineCatalogueError(*session).clear();
    lm::test::SessionTestAccess::readOnly(*session) = true;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    lm::test::SessionTestAccess::readOnly(*session) = false;
    lm::test::SessionTestAccess::viewReadOnly(*session) = true;
    QVERIFY(!session->textToTableAvailable());
    QVERIFY(!session->prepareTextToTable(epoch, generation));
    lm::test::SessionTestAccess::viewReadOnly(*session) = false;
    QVERIFY(session->textToTableAvailable());

    QSignalSpy prepared(session,
                        &lm::DocumentSession::textToTablePrepared);
    QVERIFY(session->prepareTextToTable(epoch, generation));
    QVERIFY(session->textToTablePending());
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY(prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[0].toULongLong(), epoch);
    QCOMPARE(prepared.last()[1].toULongLong(), generation);
    const auto ticket = prepared.last()[2].toULongLong();
    QVERIFY(ticket && !session->textToTablePending());
    QCOMPARE(lm::test::SessionTestAccess::preparedTextToTableSelectionTicket(*session), ticket);
    QCOMPARE(lm::test::SessionTestAccess::preparedTextToTableContextGeneration(*session), generation);
    QCOMPARE(lm::test::SessionTestAccess::preparedTextToTableSelectionSha256(*session).size(), 32);
    QVERIFY(lm::test::SessionTestAccess::preparedTextToTableSelectionUtf8Bytes(*session) > 0);

    // A real native-context generation replaces the selection identity.  A
    // dialog may never dispatch using the old digest/ticket afterward.
    const auto cursor = session->cursorPosition();
    const auto collapsed = QJsonDocument(QJsonObject{
        {"content", session->surroundingText()},
        {"start", cursor}, {"end", cursor},
        {"nativeSelectionType", LOK_SELTYPE_NONE}}).toJson(
            QJsonDocument::Compact);
    emit lm::test::SessionTestAccess::engine(*session)->textContext(epoch, collapsed, cursor);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 1000);
    QVERIFY(!prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[2].toULongLong(), ticket);
    QVERIFY(prepared.last()[4].toString().contains("changed"));
    QVERIFY(!lm::test::SessionTestAccess::preparedTextToTableSelectionTicket(*session));
    QVERIFY(!session->convertTextToTable(
        epoch, session->textContextGeneration(), ticket));
    QVERIFY(!session->dirty());
  }
  void textToTableSafeNoOpRestoresBoundaryAndTypedOnlyFailureQuarantines() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 91;
    constexpr quint64 ticket = 17;
    QSignalSpy finished(session,
                        &lm::DocumentSession::textToTableFinished);

    const QString priorReason = QStringLiteral("Existing confirmed edit");
    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = true;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session) = priorReason;
    auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTextToTableIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTextToTableContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTextToTableSelectionTicket(*session) = ticket;
    lm::test::SessionTestAccess::pendingTextToTableWasDirty(*session) = true;
    lm::test::SessionTestAccess::pendingTextToTableWasConfirmedDirty(*session) = true;
    lm::test::SessionTestAccess::pendingTextToTableValidatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::pendingTextToTableDirtyReason(*session) = priorReason;
    lm::test::SessionTestAccess::textToTableDeadline(*session)->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch - 1, intent, generation, true, false, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch, intent + 1, generation, true, false, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch, intent, generation + 1, true, false, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->textToTablePending());
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent,
        QStringLiteral("Text to Table rejected before mutation"));
    QVERIFY(session->textToTablePending());
    QVERIFY(lm::test::SessionTestAccess::pendingTextToTableNoMutationObserved(*session));
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("The native text selection changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QCOMPARE(finished.last()[2].toULongLong(), ticket);
    QVERIFY(!session->textToTablePending());
    QVERIFY(session->ready() && !session->recoveryRequired());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::confirmedDirty(*session));
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), priorReason);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).isEmpty());

    // A typed safe-looking result without the paired generic no-mutation proof
    // is ambiguous and must retain the edit guard and quarantine this epoch.
    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = false;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session).clear();
    intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTextToTableIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTextToTableContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTextToTableSelectionTicket(*session) = ticket + 1;
    lm::test::SessionTestAccess::pendingTextToTableWasDirty(*session) = false;
    lm::test::SessionTestAccess::pendingTextToTableWasConfirmedDirty(*session) = false;
    lm::test::SessionTestAccess::pendingTextToTableValidatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::textToTableDeadline(*session)->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("The native text selection changed"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTextToTableIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("late safe claim"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 2);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTextToTableIntent(*session), quint64(0));
  }
  void textToTableTimeoutAndSaveSerializationFailClosed() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = qMax<quint64>(1, session->textContextGeneration());
    QSignalSpy prepared(session,
                        &lm::DocumentSession::textToTablePrepared),
        saved(session, &lm::DocumentSession::saved),
        exported(session, &lm::DocumentSession::exportedPdf);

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

    lm::test::SessionTestAccess::pendingTextToTableCaptureTicket(*session) = 31;
    lm::test::SessionTestAccess::pendingTextToTableCaptureGeneration(*session) = generation;
    lm::test::SessionTestAccess::textToTableCaptureDeadline(*session)->start(60000);
    session->save({});
    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(!saved.last()[0].toBool());
    session->exportPdf(QUrl::fromLocalFile(harness.workPath() + "/blocked.pdf"),
                       epoch);
    QTRY_COMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());
    QVERIFY(!session->savePending() && !session->exportPending());
    lm::test::SessionTestAccess::textToTableCaptureDeadline(*session)->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 1000);
    QVERIFY(!prepared.last()[3].toBool());
    QCOMPARE(prepared.last()[2].toULongLong(), quint64(31));
    QVERIFY(session->ready() && !session->recoveryRequired() &&
            !session->dirty());
    QVERIFY(lm::test::SessionTestAccess::textToTableBlocked(*session));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!lm::test::SessionTestAccess::textToTableBlocked(*session));
    const auto conversionEpoch = session->documentEpoch();
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTextToTableIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTextToTableContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTextToTableSelectionTicket(*session) = 32;
    lm::test::SessionTestAccess::textToTableDeadline(*session)->start(1);
    QSignalSpy finished(session,
                        &lm::DocumentSession::textToTableFinished);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 1000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTextToTableIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    emit lm::test::SessionTestAccess::engine(*session)->textToTableResult(
        conversionEpoch, intent, generation, false, true, false,
        QStringLiteral("late timeout result"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
  }
  void textToTableHelperFailureQuarantinesAndReopenClears() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 119;
    constexpr quint64 ticket = 53;
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTextToTableIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTextToTableContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTextToTableSelectionTicket(*session) = ticket;
    lm::test::SessionTestAccess::textToTableDeadline(*session)->start(60000);
    QSignalSpy finished(session,
                        &lm::DocumentSession::textToTableFinished);

    auto *engine = lm::test::SessionTestAccess::engine(*session);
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
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTextToTableIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    // Late transport results cannot release the quarantined edit guard.
    emit engine->textToTableResult(
        epoch, intent, generation, false, true, false,
        QStringLiteral("late result after helper disconnect"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    // A forced reopen replaces the failed helper epoch and clears the bounded
    // quarantine instead of reusing the uncertain selection or intent.
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(!session->textToTablePending());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTextToTableIntent(*session), quint64(0));
  }
  void tableToTextResultIdentitySafeNoOpAndQuarantine() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    constexpr quint64 generation = 71;
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableToTextFinished);

    auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTableToTextIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTableToTextContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTableToTextDelimiter(*session) = QStringLiteral("\t");
    lm::test::SessionTestAccess::tableToTextDeadline(*session)->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch - 1, intent, generation, QStringLiteral("\t"), true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent + 1, generation, QStringLiteral("\t"), true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent, generation + 1, QStringLiteral("\t"), true, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->tableToTextPending());

    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent, generation, QStringLiteral(";"), true, true, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains(
        "Malformed Table to Text result"));
    QVERIFY(!session->tableToTextPending() && !session->ready() &&
            session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent, QStringLiteral("late safe claim"));
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        epoch, intent, generation, QStringLiteral("\t"), true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), quint64(0));

    const auto safeEpoch = session->documentEpoch();
    intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTableToTextIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTableToTextContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTableToTextDelimiter(*session) = QStringLiteral("\t");
    lm::test::SessionTestAccess::tableToTextDeadline(*session)->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        safeEpoch, intent,
        QStringLiteral("Table to Text rejected before mutation"));
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        safeEpoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("The native cell context changed"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->tableToTextPending() && session->ready() &&
            !session->recoveryRequired());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), quint64(0));

    intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::pendingTableToTextIntent(*session) = intent;
    lm::test::SessionTestAccess::pendingTableToTextContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::pendingTableToTextDelimiter(*session) = QStringLiteral("\t");
    lm::test::SessionTestAccess::tableToTextDeadline(*session)->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 1000);
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->tableToTextPending() && !session->ready() &&
            session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        safeEpoch, intent, QStringLiteral("late timeout result"));
    emit lm::test::SessionTestAccess::engine(*session)->tableToTextResult(
        safeEpoch, intent, generation, QStringLiteral("\t"), false, false,
        QStringLiteral("late timeout result"));
    QTest::qWait(30);
    QCOMPARE(finished.size(), 3);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));

    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::quarantinedTableToTextIntent(*session), quint64(0));
  }
  void splitTableGuardsAndRecovery() {
    createEmptySession(QStringLiteral("splittable-guards-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("table split validation.odt");
    const auto key = [&](int code) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, code);
      session->key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto enterRow2 = [&]() {
      QSignalSpy results(session, &lm::DocumentSession::commandResult);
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

    openInSession(fixture);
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
    QSignalSpy finished(session,
                        &lm::DocumentSession::splitTableFinished);
    QVERIFY(session->splitTable(2, epoch, generation));
    QVERIFY(session->splitTablePending() && session->dirty());
    const auto pendingIntent = lm::test::SessionTestAccess::tableSplitState(*session)->intent;
    QVERIFY(pendingIntent > 0);
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->splitTableAvailable() &&
            !session->splitTableCellAvailable() &&
            !session->tableToTextAvailable());
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->splitTable(1, epoch, generation));
    QCOMPARE(lm::test::SessionTestAccess::tableSplitState(*session)->intent, pendingIntent);

    // Stale or mismatched receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(epoch - 1, pendingIntent,
                                             generation, 2, true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(epoch, pendingIntent + 1,
                                             generation, 2, true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(epoch, pendingIntent,
                                             generation - 1, 2, true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->splitTablePending());

    // Deadline expiry quarantines safely.
    lm::test::SessionTestAccess::tableSplitState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->splitTablePending() &&
            lm::test::SessionTestAccess::tableSplitState(*session)->blocked);
    QVERIFY(!session->splitTableAvailable());
    QVERIFY(session->dirty() &&
            lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(pendingIntent));

    // Late receipt after timeout is ignored.
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(epoch, pendingIntent, generation,
                                             2, true, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::tableSplitState(*session)->blocked && session->dirty());

    ::kill(pid, SIGCONT);
    openInSession(fixture);
    enterRow2();
    QVERIFY(!lm::test::SessionTestAccess::tableSplitState(*session)->blocked && !session->dirty());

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
    const auto intent2 = lm::test::SessionTestAccess::tableSplitState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(
        epoch2, intent2, gen2, 3, true, true,
        QStringLiteral("contradictory error"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(lm::test::SessionTestAccess::tableSplitState(*session)->blocked &&
            !session->splitTableAvailable());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Verified unchanged restores clean state without quarantine.
    openInSession(fixture);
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
    const auto intent3 = lm::test::SessionTestAccess::tableSplitState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit lm::test::SessionTestAccess::engine(*session)->splitTableResult(
        epoch3, intent3, gen3, 1, false, false,
        QStringLiteral("LibreOffice left the table unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!lm::test::SessionTestAccess::tableSplitState(*session)->blocked);
    QVERIFY(!session->dirty() && !lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent3));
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
    openInSession(fixture);
    enterRow2();
    QVERIFY(!session->splitTablePending() && !lm::test::SessionTestAccess::tableSplitState(*session)->blocked);
    QVERIFY(!session->dirty());
#endif
  }
};
QTEST_MAIN(WriterTableGuardsTests)
#include "WriterTableGuardsTests.moc"
