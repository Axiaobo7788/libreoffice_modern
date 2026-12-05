#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/SectionActions.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterStructureLinksTocFaultTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  lm::CommandRegistry *commands = nullptr;
  QString owned;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
    commands = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
    commands = harness.commands();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void key(int code) {
    QString err;
    QVERIFY2(harness.sendKey(code, 0, false, true, 10000, &err),
             qPrintable(err));
  }
  void open(const QString &name = QStringLiteral("formatting validation.odt"),
            const QString &dataTag = {}) {
    auto caseName = QString::fromLatin1(QTest::currentTestFunction());
    if (!dataTag.isEmpty())
      caseName += QStringLiteral("-") + dataTag;
    QString err;
    QVERIFY2(harness.openOwnedDocument(
                 name, caseName, 20000, &err,
                 caseName + QStringLiteral(" 中文 font.odt")),
             qPrintable(err));
    owned = harness.ownedDocumentPath();
    session = harness.session();
    commands = harness.commands();
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    owned = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void sectionCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::sectionInsertionFinished);
    QVERIFY(session->insertSection("Crash Section", session->documentEpoch()));
    QVERIFY(session->sectionInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->sectionInsertionPending() &&
            !session->sectionInsertionAvailable());
    const auto recovered = harness.workPath() + "/fresh section recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void sectionRenameCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QSignalSpy inserted(session,
                        &lm::DocumentSession::sectionInsertionFinished),
        renamed(session, &lm::DocumentSession::sectionRenameFinished),
        saved(session, &lm::DocumentSession::saved);
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QVERIFY(session->insertSection(QStringLiteral("Crash Rename Section"),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY(inserted.last()[3].toBool());
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QTRY_VERIFY(session->sectionRenameAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QVERIFY(session->renameOnlySection(QStringLiteral("Never Applied"),
                                       session->documentEpoch()));
    QVERIFY(session->sectionRenamePending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(renamed.size(), 1); QVERIFY(!renamed.last()[3].toBool());
    QVERIFY(!session->sectionRenamePending() &&
            !session->sectionRenameAvailable());
    const auto recovered = harness.workPath() + "/fresh section rename recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->sectionRenameAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void sectionRemovalCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QSignalSpy inserted(session,
                        &lm::DocumentSession::sectionInsertionFinished),
        removed(session, &lm::DocumentSession::sectionRemovalFinished),
        saved(session, &lm::DocumentSession::saved);
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QVERIFY(session->insertSection(QStringLiteral("Crash Remove Section"),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY(inserted.last()[3].toBool());
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QTRY_VERIFY(session->sectionRemovalAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QVERIFY(session->removeOnlySection(session->documentEpoch()));
    QVERIFY(session->sectionRemovalPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(removed.size(), 1); QVERIFY(!removed.last()[1].toBool());
    QVERIFY(!session->sectionRemovalPending() &&
            !session->sectionRemovalAvailable());
    const auto recovered = harness.workPath() + "/fresh section remove recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->sectionRemovalAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void bookmarkCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly)); const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId(); QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session, &lm::DocumentSession::bookmarkInsertionFinished);
    QVERIFY(session->insertBookmark("crash", session->documentEpoch()));
    QVERIFY(session->bookmarkInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(), 10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[2].toBool());
    QVERIFY(!session->bookmarkInsertionPending() && !session->bookmarkInsertionAvailable());
    const auto recovered = harness.workPath() + "/fresh bookmark recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly)); QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void bookmarkNavigationLifecycle() {
    open("bookmark range navigation.odt");
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QSignalSpy finished(
        session, &lm::DocumentSession::bookmarkNavigationFinished);
#ifdef Q_OS_UNIX
    const auto target = QStringLiteral("LM Last % mark");
    QTRY_VERIFY(session->hyperlinkInsertionAvailable());
    const auto contextText = session->surroundingText();
    const auto contextCursor = session->cursorPosition();
    const auto contextGeneration = session->textContextGeneration();

    // The GUI-side deadline is authoritative when the helper is stalled. A
    // later worker deadline/result must not produce a second terminal signal.
    const auto timeoutPid = session->engineProcessId();
    QVERIFY(timeoutPid > 0 && ::kill(timeoutPid, SIGSTOP) == 0);
    auto timeoutResume = qScopeGuard(
        [timeoutPid] { ::kill(timeoutPid, SIGCONT); });
    QVERIFY(session->goToBookmark(target,
                                  session->bookmarkCatalogueGeneration(),
                                  session->documentEpoch()));
    QVERIFY(session->bookmarkNavigationPending());
    // While the exact-name request owns the native cursor, no typed or direct
    // edit may be queued behind it against a stale paragraph position.
    QVERIFY(!session->replaceTextContext(contextText, contextCursor, 0, 0,
                                         QStringLiteral("BLOCKED")));
    QVERIFY(!session->insertHyperlink(
        QStringLiteral("blocked"), QStringLiteral("https://example.com"),
        session->documentEpoch(), contextGeneration));
    session->key(LOK_KEYEVENT_KEYINPUT, 'X', 0);
    session->paste(QStringLiteral("BLOCKED"));
    QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(!session->bookmarkNavigationPending(), 18000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[7].toString().isEmpty());
    QVERIFY(!session->ready());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(!session->bookmarkNavigationAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    // The old helper remains stopped here.  The timeout fence must continue
    // rejecting work until bounded teardown/reopen replaces that process.
    QVERIFY(!session->replaceTextContext(contextText, contextCursor, 0, 0,
                                         QStringLiteral("BLOCKED LATE")));
    QVERIFY(!session->insertHyperlink(
        QStringLiteral("blocked late"),
        QStringLiteral("https://example.com/late"),
        session->documentEpoch(), contextGeneration));
    session->key(LOK_KEYEVENT_KEYINPUT, 'Y', 0);
    session->paste(QStringLiteral("BLOCKED LATE"));
    QVERIFY(!session->dirty());
    QVERIFY(::kill(timeoutPid, SIGCONT) == 0);
    timeoutResume.dismiss();
    QTest::qWait(1000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!session->bookmarkNavigationAvailable());

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != timeoutPid);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(session->goToBookmark(QStringLiteral("LM Middle 中文"),
                                  session->bookmarkCatalogueGeneration(),
                                  session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY(finished.last()[7].toString().isEmpty());
    QCOMPARE(finished.last()[4].toString(), QStringLiteral("exact"));

    // Changing the document owns cancellation and emits exactly one bounded
    // terminal result for the old ticket. The helper's late reply is stale.
    const auto closePid = session->engineProcessId();
    QVERIFY(closePid > 0 && ::kill(closePid, SIGSTOP) == 0);
    auto closeResume =
        qScopeGuard([closePid] { ::kill(closePid, SIGCONT); });
    QVERIFY(session->goToBookmark(target,
                                  session->bookmarkCatalogueGeneration(),
                                  session->documentEpoch()));
    QVERIFY(session->bookmarkNavigationPending());
    session->close(true);
    QCOMPARE(finished.size(), 3);
    QVERIFY(!finished.last()[7].toString().isEmpty());
    QVERIFY(!session->bookmarkNavigationPending() && !session->ready());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(::kill(closePid, SIGCONT) == 0);
    closeResume.dismiss();
    QTest::qWait(1000);
    QCOMPARE(finished.size(), 3);

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());

    // Helper loss during this read-only operation must not request recovery or
    // manufacture dirty state. Reopening a fresh controlled copy restores it.
    const auto crashPid = session->engineProcessId();
    QVERIFY(crashPid > 0 && ::kill(crashPid, SIGSTOP) == 0);
    auto crashResume =
        qScopeGuard([crashPid] { ::kill(crashPid, SIGCONT); });
    QVERIFY(session->goToBookmark(target,
                                  session->bookmarkCatalogueGeneration(),
                                  session->documentEpoch()));
    QVERIFY(session->bookmarkNavigationPending());
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    crashResume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 !session->bookmarkNavigationPending(),
                             10000);
    QCOMPARE(finished.size(), 4);
    QVERIFY(!finished.last()[7].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->bookmarks().isEmpty());
    QCOMPARE(session->bookmarkCatalogueGeneration(), quint64(0));

    const auto recovered = harness.workPath() + "/bookmark navigation recovered.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != crashPid);
    QVERIFY(session->goToBookmark(target,
                                  session->bookmarkCatalogueGeneration(),
                                  session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 5, 12000);
    QCOMPARE(finished.last()[4].toString(), QStringLiteral("exact"));
    QVERIFY(finished.last()[7].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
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
    openInSession(fixture);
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
        session, &lm::DocumentSession::bookmarkNavigationFinished),
        raw(lm::test::SessionTestAccess::engine(*session),
            &lm::LibreOfficeEngine::bookmarkNavigationResult),
        saved(session, &lm::DocumentSession::saved);

    QVERIFY(session->goToBookmark(target, generation, epoch));
    const auto ticket = lm::test::SessionTestAccess::bookmarkState(*session)->navigationTicket;
    QVERIFY(ticket);
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkNavigationResult(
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
    openInSession(fixture);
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
    lm::test::SessionTestAccess::bookmarkState(*session)->selectedName = target;
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationConfirmation = QStringLiteral("exact");
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationPage = 8;
    const auto editIntent = lm::test::SessionTestAccess::markEdited(*session);
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, editIntent, QStringLiteral("Deterministic unchanged edit"));
    QTRY_VERIFY(!session->dirty());

    const auto ticket = ++lm::test::SessionTestAccess::bookmarkState(*session)->nextNavigationTicket;
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationTicket = ticket;
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationGeneration = generation;
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationName = target;
    lm::test::SessionTestAccess::bookmarkState(*session)->navigationDeadline->start(60000);
    QSignalSpy finished(
        session, &lm::DocumentSession::bookmarkNavigationFinished);

    // A catalogue refresh already in flight before Go To is not evidence that
    // native navigation ran. Preserve the ticket and its edit fence until the
    // worker's owned terminal result arrives.
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkCatalogue(
        epoch, generation + 1, names, {});
    QVERIFY(session->ready() && session->bookmarkNavigationPending());
    QVERIFY(finished.isEmpty());
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkNavigationResult(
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
    openInSession(fixture);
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
        session, &lm::DocumentSession::bookmarkNavigationFinished),
        raw(lm::test::SessionTestAccess::engine(*session),
            &lm::LibreOfficeEngine::bookmarkNavigationResult);

    QVERIFY(session->goToBookmark(target, generation, epoch));
    const auto ticket = lm::test::SessionTestAccess::bookmarkState(*session)->navigationTicket;
    QVERIFY(ticket);
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkCatalogue(
        epoch, generation + 1, names, {});
    QVERIFY(session->bookmarkNavigationPending() && session->ready());
    QVERIFY(finished.isEmpty());

    // A success against the superseded generation cannot prove where the
    // native cursor ended. It is malformed for current state and must fence
    // the helper until reopen.
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkNavigationResult(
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
    openInSession(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto target = QStringLiteral("LM Last % mark");
    const QString priorReason = dirtyBefore
        ? QStringLiteral("Existing confirmed edit") : QString();
    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = dirtyBefore;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session) = priorReason;
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionIntent = intent;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionGeneration = generation;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionName = target;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionWasDirty = dirtyBefore;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionWasConfirmedDirty = dirtyBefore;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionValidatedHistoryBoundary = true;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionDirtyReason = priorReason;
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionDeadline->start(60000);
    QSignalSpy finished(
        session, &lm::DocumentSession::bookmarkDeletionFinished);

    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch, intent,
        QStringLiteral(
            "LibreOffice rejected bookmark deletion without changing the document"));
    QVERIFY(session->bookmarkDeletionPending());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::confirmedDirty(*session), dirtyBefore);
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), priorReason);
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch, intent, target, generation, false, false,
        QStringLiteral("LibreOffice did not delete this bookmark"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("did not delete"));
    QVERIFY(!session->bookmarkDeletionPending());
    QVERIFY(session->ready() && !session->recoveryRequired());
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(lm::test::SessionTestAccess::confirmedDirty(*session), dirtyBefore);
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), priorReason);
  }
  void bookmarkDeletionDeadlineKeepsLateSafeNoOpQuarantined() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("protected bookmark deletion.odt");
    openInSession(fixture);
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
        session, &lm::DocumentSession::bookmarkDeletionFinished),
        unchanged(lm::test::SessionTestAccess::engine(*session), &lm::LibreOfficeEngine::editUnchanged),
        raw(lm::test::SessionTestAccess::engine(*session),
            &lm::LibreOfficeEngine::bookmarkDeletionResult);

    QVERIFY(session->deleteBookmark(target, generation, epoch));
    const auto intent = lm::test::SessionTestAccess::bookmarkState(*session)->deletionIntent;
    QVERIFY(intent && session->bookmarkDeletionPending());
    lm::test::SessionTestAccess::bookmarkState(*session)->deletionDeadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 1000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    const auto timeoutError = session->error();
    QVERIFY(!session->bookmarkDeletionPending());
    QCOMPARE(lm::test::SessionTestAccess::bookmarkState(*session)->quarantinedDeletionIntent, intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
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
    QCOMPARE(lm::test::SessionTestAccess::bookmarkState(*session)->quarantinedDeletionIntent, intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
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
    QCOMPARE(lm::test::SessionTestAccess::bookmarkState(*session)->quarantinedDeletionIntent, quint64(0));
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
    cleanup.dismiss();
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
    openInSession(fixture);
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
        session, &lm::DocumentSession::bookmarkDeletionFinished),
        raw(lm::test::SessionTestAccess::engine(*session),
            &lm::LibreOfficeEngine::bookmarkDeletionResult),
        saved(session, &lm::DocumentSession::saved);

    QVERIFY(session->deleteBookmark(target, generation, epoch));
    const auto intent = lm::test::SessionTestAccess::bookmarkState(*session)->deletionIntent;
    QVERIFY(intent && session->bookmarkDeletionPending());
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch - 1, intent, target, generation, true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch, intent + 1, target, generation, true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch, intent, QStringLiteral("LM First % mark"), generation, true,
        true, {});
    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch, intent, target, generation + 1, true, true, {});
    if (identitylessMalformed) {
      emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
          epoch - 1, intent, {}, 0, false, true, error);
      emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
          epoch, intent + 1, {}, 0, false, true, error);
    }
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->bookmarkDeletionPending());

    if (injectNewerMissingCatalogue) {
      auto changedNames = session->bookmarks();
      QVERIFY(changedNames.removeOne(target));
      emit lm::test::SessionTestAccess::engine(*session)->bookmarkCatalogue(
          epoch, generation + 1, changedNames, {});
      QTRY_COMPARE(session->bookmarkCatalogueGeneration(), generation + 1);
      QVERIFY(!session->bookmarks().contains(target));
    }

    emit lm::test::SessionTestAccess::engine(*session)->bookmarkDeletionResult(
        epoch, intent, identitylessMalformed ? QString() : target,
        identitylessMalformed ? 0 : generation, deleted, mutationStarted,
        error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QCOMPARE(finished.last()[4].toString(), expectedProblem);
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QCOMPARE(lm::test::SessionTestAccess::bookmarkState(*session)->quarantinedDeletionIntent, intent);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent));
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
    QCOMPARE(lm::test::SessionTestAccess::bookmarkState(*session)->quarantinedDeletionIntent, quint64(0));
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
    openInSession(fixture);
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
        session, &lm::DocumentSession::bookmarkDeletionFinished);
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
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
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::sectionState(*session)->renameIntent = intent;
    lm::test::SessionTestAccess::sectionState(*session)->renameName = requested;
    lm::test::SessionTestAccess::sectionState(*session)->renameDeadline->start(60000);
    QSignalSpy finished(session,
                        &lm::DocumentSession::sectionRenameFinished),
        saved(session, &lm::DocumentSession::saved);

    // Deterministic transport fault: accepted-looking malformed success and a
    // worker timeout are both inconclusive mutation boundaries. Neither may
    // leave Save or later commands available on the same helper.
    emit lm::test::SessionTestAccess::engine(*session)->sectionRenameResult(
        epoch, intent, previousName, requested, renamed, error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->ready() && session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::TimedOut);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(lm::test::SessionTestAccess::sectionState(*session)->renameBlocked);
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::sectionInsertionFinished),
        finished(session, &lm::DocumentSession::sectionRenameFinished),
        saved(session, &lm::DocumentSession::saved),
        commands(session, &lm::DocumentSession::commandResult),
        rawResult(lm::test::SessionTestAccess::engine(*session),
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
    const auto intent = lm::test::SessionTestAccess::sectionState(*session)->renameIntent;
    QVERIFY(intent && session->sectionRenamePending());
    // Exercise the real application timeout handler without spending the
    // production 16-second budget.  The stopped helper cannot have completed.
    lm::test::SessionTestAccess::sectionState(*session)->renameDeadline->start(1);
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    const auto url = session->documentUrl();
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto diskBytes = file.readAll();
    file.close();
    const auto oldPid = session->engineProcessId();
    const auto epoch = session->documentEpoch();
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::sectionState(*session)->removalIntent = intent;
    lm::test::SessionTestAccess::sectionState(*session)->removalDeadline->start(60000);
    QSignalSpy finished(session,
                        &lm::DocumentSession::sectionRemovalFinished),
        saved(session, &lm::DocumentSession::saved);

    emit lm::test::SessionTestAccess::engine(*session)->sectionRemovalResult(
        epoch - 1, intent, QStringLiteral("Stale Section"), true, true, {});
    emit lm::test::SessionTestAccess::engine(*session)->sectionRemovalResult(
        epoch, intent + 1, QStringLiteral("Late Section"), true, true, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->sectionRemovalPending());
    emit lm::test::SessionTestAccess::engine(*session)->sectionRemovalResult(
        epoch, intent, previousName, removed, mutationStarted, error);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[1].toBool());
    QCOMPARE(finished.last()[2].toString(), expectedProblem);
    if (!quarantined) {
      QVERIFY(session->ready() && !session->recoveryRequired());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!lm::test::SessionTestAccess::sectionState(*session)->removalBlocked &&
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
    QVERIFY(lm::test::SessionTestAccess::sectionState(*session)->removalBlocked);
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
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("mixed script formatting.odt"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::sectionInsertionFinished),
        finished(session, &lm::DocumentSession::sectionRemovalFinished),
        saved(session, &lm::DocumentSession::saved),
        commands(session, &lm::DocumentSession::commandResult),
        rawResult(lm::test::SessionTestAccess::engine(*session),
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
    const auto intent = lm::test::SessionTestAccess::sectionState(*session)->removalIntent;
    QVERIFY(intent && session->sectionRemovalPending());
    lm::test::SessionTestAccess::sectionState(*session)->removalDeadline->start(1);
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
    emit lm::test::SessionTestAccess::engine(*session)->sectionRemovalResult(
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
  void indexEntryCrashRecovery() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      session->key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    }
    barrier();
    QTRY_VERIFY(session->indexEntryAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::indexEntryFinished);
    QVERIFY(session->insertIndexEntry(session->documentEpoch(),
                                      session->textContextGeneration()));
    QVERIFY(session->indexEntryPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty());
    QVERIFY(!session->indexEntryAvailable());
#endif
  }
  void hyperlinkCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->hyperlinkInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::hyperlinkInsertionFinished);
    QVERIFY(session->insertHyperlink("crash", "https://example.com/crash",
                                    session->documentEpoch(),
                                    session->textContextGeneration()));
    QVERIFY(session->hyperlinkInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[4].toBool());
    QVERIFY(!session->hyperlinkInsertionPending() &&
            !session->hyperlinkInsertionAvailable());
    const auto recovered = harness.workPath() + "/fresh hyperlink recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->hyperlinkInsertionAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void hyperlinkOpenCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Last paragraph, start.
    QTRY_VERIFY(session->hyperlinkInsertionAvailable());
    const QString display = QStringLiteral("Open target 中文");
    const QString url = QStringLiteral("https://example.com/lm-open?x=1#frag");
    QSignalSpy inserted(session,
                        &lm::DocumentSession::hyperlinkInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(session->insertHyperlink(display, url, session->documentEpoch(),
                                     session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY2(inserted.last()[4].toBool(),
             qPrintable(inserted.last()[5].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QSignalSpy foundInSession(session, &lm::DocumentSession::findFinished);
    QSignalSpy requested(session, &lm::DocumentSession::hyperlinkOpenRequested);
    QSignalSpy finished(session, &lm::DocumentSession::hyperlinkOpenFinished);
    QVERIFY(session->findLiteral(display, false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 1, 10000);
    QVERIFY(foundInSession.last()[2].toBool());
    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 1, 10000);

    const auto disconnectedEpoch = session->documentEpoch();
    const auto disconnectedRequest = requested.last()[1].toULongLong();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->hyperlinkOpenPending() && !session->dirty() &&
            !session->recoveryRequired());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), disconnectedEpoch);
    QCOMPARE(finished.last()[1].toULongLong(), disconnectedRequest);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("disconnected"));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
#endif
  }
  void referenceCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto target = QStringLiteral("LM_Reference_Crash");
    QSignalSpy bookmark(session,
                        &lm::DocumentSession::bookmarkInsertionFinished);
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QVERIFY(session->insertBookmark(target, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(bookmark.size(), 1, 10000);
    QVERIFY(bookmark.last()[2].toBool());
    QTRY_VERIFY(session->referenceInsertionAvailable());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::referenceInsertionFinished);
    QVERIFY(session->insertReference(target, session->documentEpoch(),
                                     session->textContextGeneration()));
    QVERIFY(session->referenceInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->referenceInsertionPending() &&
            !session->referenceInsertionAvailable());
    const auto recovered = harness.workPath() + "/fresh reference recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->referenceInsertionAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void tableCaptionCrashRecovery() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    QVERIFY(session->insertTable(1, 1, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    session->paste("A1 recovery anchor");
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QStringLiteral("A1 recovery anchor"));
    QTRY_VERIFY(session->tableCaptionAvailable());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
#ifdef Q_OS_UNIX
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableCaptionFinished);
    QVERIFY(session->insertTableCaption(
        "Crash caption", session->documentEpoch(),
        session->textContextGeneration(), session->tableContextGeneration()));
    QVERIFY(session->tableCaptionPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() &&
            !finished.last()[5].toString().isEmpty());
    QVERIFY(!session->tableCaptionPending() &&
            !session->tableCaptionAvailable() && session->dirty());
    QFile unchanged(owned); QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes); unchanged.close();
    const auto recovered = harness.workPath() + "/table-caption-recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
    key(1028);
    key(1029 | 0x1000);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("A1 recovery anchor"), 10000);
    key(1028); // Collapse the real selection at the start of that cell.
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void tableCaptionLateResult() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    QVERIFY(session->insertTable(1, 1, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    barrier(); QTRY_VERIFY(session->tableCaptionAvailable());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
#ifdef Q_OS_UNIX
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableCaptionFinished);
    QVERIFY(session->insertTableCaption(
        "Late caption", session->documentEpoch(),
        session->textContextGeneration(), session->tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 19000);
    QVERIFY(!finished.last()[4].toBool() &&
            finished.last()[5].toString().contains("timed out"));
    QVERIFY(!session->ready() && session->recoveryRequired() &&
            session->dirty() && !session->tableCaptionPending());
    QVERIFY(::kill(pid, SIGCONT) == 0); resume.dismiss();
    QTest::qWait(3000);
    QCOMPARE(finished.size(), 1); // Late native result stays fenced.
    QVERIFY(!session->ready() && session->recoveryRequired() &&
            session->dirty());
    QFile unchanged(owned); QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void imageCaptionCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    const auto png = harness.workPath() + "/caption crash image.png";
    QImage image(120, 80, QImage::Format_ARGB32);
    image.fill(QColor(23, 158, 86));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic", from), 10000);
    QTRY_VERIFY(session->imageCaptionAvailable());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto id = session->graphicSelectionId();
    const auto generation = session->graphicSelectionGeneration();
    const auto epoch = session->documentEpoch();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::imageCaptionFinished);
    QVERIFY(session->insertImageCaption("Crash image caption", epoch, id,
                                        generation));
    QVERIFY(session->imageCaptionPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() &&
            !finished.last()[5].toString().isEmpty());
    QVERIFY(!session->imageCaptionPending() &&
            !session->imageCaptionAvailable() && session->dirty());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/image-caption-recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void imageCaptionLateResult() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    const auto png = harness.workPath() + "/caption late image.png";
    QImage image(120, 80, QImage::Format_ARGB32);
    image.fill(QColor(219, 68, 55));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic", from), 10000);
    QTRY_VERIFY(session->imageCaptionAvailable());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto id = session->graphicSelectionId();
    const auto generation = session->graphicSelectionGeneration();
    const auto epoch = session->documentEpoch();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::imageCaptionFinished);
    QVERIFY(session->insertImageCaption("Late image caption", epoch, id,
                                        generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 19000);
    QVERIFY(!finished.last()[4].toBool() &&
            finished.last()[5].toString().contains("timed out"));
    QVERIFY(!session->ready() && session->recoveryRequired() &&
            session->dirty() && !session->imageCaptionPending());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTest::qWait(3000);
    QCOMPARE(finished.size(), 1);
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    session->close(true);
#endif
  }
  void tableOfContentsUpdateCrashRecovery() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsUpdateAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsUpdateFinished);
    QVERIFY(session->updateTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->tableOfContentsUpdatePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toString().isEmpty());
    QVERIFY(!session->tableOfContentsUpdatePending() &&
            !session->tableOfContentsUpdateAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/toc update recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsUpdateAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void tableOfContentsUpdateLateResult() {
#ifdef Q_OS_UNIX
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsUpdateAvailable());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsUpdateFinished);
    QVERIFY(session->updateTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->tableOfContentsUpdatePending() && session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(!session->tableOfContentsUpdatePending(), 18000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[2].toBool() &&
            finished.last()[3].toString().contains("timed out"));
    QVERIFY(session->dirty() && session->dirtyStateUnknown() &&
            !session->tableOfContentsUpdateAvailable());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTest::qWait(3000);
    QCOMPARE(finished.size(), 1); // Late native result cannot finish twice.
    // Core can still confirm the late native mutation via ModifiedStatus. The
    // document remains dirty, while the timed-out typed action stays blocked.
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->tableOfContentsUpdateAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void tableOfContentsEditCrashRecovery() {
#ifdef Q_OS_UNIX
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsEditAvailable());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsEditFinished);
    QVERIFY(session->editTableOfContents(
        "Crash fenced title", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->tableOfContentsEditPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty());
    QVERIFY(!session->tableOfContentsEditPending() &&
            !session->tableOfContentsEditAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/toc edit recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsEditAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void tableOfContentsEditLateResult() {
#ifdef Q_OS_UNIX
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsEditAvailable());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsEditFinished);
    QVERIFY(session->editTableOfContents(
        "Late fenced title", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->tableOfContentsEditPending() && session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(!session->tableOfContentsEditPending(), 18000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool() &&
            finished.last()[4].toString().contains("timed out"));
    QVERIFY(session->dirty() && session->dirtyStateUnknown() &&
            !session->tableOfContentsEditAvailable());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTest::qWait(3000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->dirty() && !session->tableOfContentsEditAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void tableOfContentsRemovalCrashRecovery() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsRemovalAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsRemovalFinished);
    QVERIFY(session->removeTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->tableOfContentsRemovalPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toString().isEmpty());
    QVERIFY(!session->tableOfContentsRemovalPending() &&
            !session->tableOfContentsRemovalAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/toc removal recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsRemovalAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void tableOfContentsRemovalLateResult() {
#ifdef Q_OS_UNIX
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsRemovalAvailable());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsRemovalFinished);
    QVERIFY(session->removeTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->tableOfContentsRemovalPending() && session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(!session->tableOfContentsRemovalPending(), 18000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[2].toBool() &&
            finished.last()[3].toString().contains("timed out"));
    QVERIFY(session->dirty() && session->dirtyStateUnknown() &&
            !session->tableOfContentsRemovalAvailable());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTest::qWait(3000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->dirty() && !session->tableOfContentsRemovalAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void tableOfContentsCrashRecovery() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->tableOfContentsPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toString().isEmpty());
    QVERIFY(!session->tableOfContentsPending() &&
            !session->tableOfContentsAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/toc recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void documentPropertiesCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    QTRY_VERIFY(session->documentPropertiesAvailable());
    QSignalSpy prepared(
        session, &lm::DocumentSession::documentPropertiesPrepared);
    QSignalSpy updated(
        session, &lm::DocumentSession::documentPropertiesUpdated);
    QVERIFY(session->requestDocumentProperties(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto updateTicket = prepared.last()[2].toULongLong();
    QVERIFY(updateTicket);
    const QString subject = QStringLiteral("Example Writer Subject");
    const QString keywords = QStringLiteral("alpha, beta, 文档");
    const QString comments =
        QStringLiteral("Writer metadata description\n第二行");
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto updateCount = updated.size();
    QVERIFY(session->updateDocumentProperties(
        QStringLiteral("Interrupted title"), subject, keywords, comments,
        session->documentEpoch(), session->textContextGeneration(),
        updateTicket));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->documentPropertiesPending());
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QTRY_VERIFY(session->documentPropertiesAvailable());
#endif
  }
};
QTEST_MAIN(WriterStructureLinksTocFaultTests)
#include "WriterStructureLinksTocFaultTests.moc"
