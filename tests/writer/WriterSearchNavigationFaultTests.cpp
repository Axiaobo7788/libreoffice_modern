#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/LiteralSearch.h"
#include "engine/PageNavigation.h"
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
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterSearchNavigationFaultTests : public QObject {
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
  void physicalPageNavigationLifecycle() {
    open("多页 validation.odt");QTRY_VERIFY(session->pageNavigationAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy finished(session,&lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(8,session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageNavigationPending(),18000);QCOMPARE(finished.size(),1);
    QVERIFY(finished.last()[4].toString().contains("timed out"));QVERIFY(!session->pageNavigationAvailable() && !session->dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);barrier();QCOMPARE(finished.size(),1);QVERIFY(!session->pageNavigationAvailable());
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QTRY_VERIFY(session->pageNavigationAvailable());
    QVERIFY(session->goToPage(4,session->documentEpoch()));QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,12000);QVERIFY(finished.last()[4].toString().isEmpty());
    barrier();QTRY_VERIFY(session->pageNavigationAvailable());const auto oldEpoch=session->documentEpoch();
    QVERIFY(session->goToPage(8,oldEpoch));session->close(true);session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QCOMPARE(finished.size(),2);QTRY_VERIFY(session->pageNavigationAvailable());
    const auto second=session->engineProcessId();QVERIFY(second>0 && ::kill(second,SIGSTOP)==0);
    QVERIFY(session->goToPage(8,session->documentEpoch()));QVERIFY(::kill(second,SIGKILL)==0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->pageNavigationPending(),10000);QCOMPARE(finished.size(),3);
    QVERIFY(!session->dirty() && !session->recoveryRequired() && session->physicalPageCount()==0);
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QTRY_VERIFY(session->pageNavigationAvailable());
    QVERIFY(session->goToPage(8,session->documentEpoch()));QTRY_COMPARE_WITH_TIMEOUT(finished.size(),4,12000);QVERIFY(finished.last()[4].toString().isEmpty());
#endif
  }
  void visiblePageGeometryHelperRestart() {
#ifdef Q_OS_UNIX
    open("多页 validation.odt");
    session->setViewport(QRect(1000, 114000, 4000, 6000),
                         QSize(256, 256), QSize(3840, 3840));
    QTRY_COMPARE_WITH_TIMEOUT(session->currentPhysicalPage(), 8, 10000);
    QVERIFY(!session->dirty());
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QCOMPARE(session->currentPhysicalPage(), 0);
    QCOMPARE(session->physicalPageCount(), 0);
    QVERIFY(!session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->setViewport(QRect(1000, 1000, 4000, 6000), QSize(256, 256),
                         QSize(3840, 3840));
    QTRY_COMPARE_WITH_TIMEOUT(session->currentPhysicalPage(), 1, 10000);
    QCOMPARE(session->physicalPageCount(), 8);
    QVERIFY(!session->dirty());
#endif
  }
  void literalReplaceAllCrashRecovery_data() {
    QTest::addColumn<bool>("selectionOnly");
    QTest::newRow("document") << false;
    QTest::newRow("selected-paragraph") << true;
  }
  void literalReplaceAllCrashRecovery() {
#ifdef Q_OS_UNIX
    QFETCH(bool, selectionOnly);
    open(selectionOnly ? "scoped search.odt" : "search validation.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceAllFinished);
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    if (selectionOnly) {
      key(1028 | 0x2000);
      key(1029 | 0x1000);
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
    }
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QVERIFY(session->replaceAllLiteral(
        selectionOnly ? "target" : "中文查找", "REPLACED", true,
        session->documentEpoch(), session->textContextGeneration(),
        false, selectionOnly, session->caret()));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(replaced.size(), 1);
    QVERIFY(!replaced.last()[1].toBool() &&
            !replaced.last()[2].toString().isEmpty());
    QVERIFY(!session->literalReplacePending() &&
            !session->literalReplaceAllAvailable() &&
            !session->literalScopedReplaceAvailable() && session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), sourceBytes);
#endif
  }
  void literalReplaceCrashRecovery() {
#ifdef Q_OS_UNIX
    open("search validation.odt");
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto ticket = session->findMatchTicket();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QVERIFY(session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(), ticket,
        session->textContextGeneration()));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(replaced.size(), 1);
    QVERIFY(!replaced.last()[2].toBool() &&
            !replaced.last()[6].toString().isEmpty());
    QVERIFY(!session->literalReplacePending() &&
            !session->literalReplaceAvailable() && session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), sourceBytes); source.close();

    const auto recovered = harness.workPath() + "/fresh literal replace recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    const auto foundBefore = found.size();
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), foundBefore + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto replacedBefore = replaced.size();
    QVERIFY(session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replacedBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    session->close(true);
#endif
  }
  void regularExpressionReplaceCrashRecovery_data() {
    QTest::addColumn<bool>("replaceAll");
    QTest::addColumn<bool>("selectionOnly");
    QTest::newRow("current") << false << false;
    QTest::newRow("all") << true << false;
    QTest::newRow("scoped-all") << true << true;
  }
  void regularExpressionReplaceCrashRecovery() {
#ifdef Q_OS_UNIX
    QFETCH(bool, replaceAll);
    QFETCH(bool, selectionOnly);
    const auto buildThreePara = [&](bool readonly, const QString &name,
                                    QString &dst) {
      dst = harness.workPath() + "/" + name + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral("-c"),
           QStringLiteral(
               "import sys, zipfile\n"
               "src, dst = sys.argv[1], sys.argv[2]\n"
               "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
               "new = ("
               "'<text:p text:style-name=\"Uniform\">Alpha00 mid Alpha12 Alpha34 tail Alpha99.</text:p>'"
               "'<text:p text:style-name=\"Uniform\">Outside Alpha56 mid Alpha78.</text:p>'"
               "'<text:p text:style-name=\"Uniform\">Alpha00 mid Alpha12 Alpha34 tail Alpha99.</text:p>')\n"
               "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
               "  for item in zin.infolist():\n"
               "    data = zin.read(item.filename)\n"
               "    if item.filename == 'content.xml':\n"
               "      text = data.decode('utf-8')\n"
               "      assert old in text\n"
               "      data = text.replace(old, new, 1).encode('utf-8')\n"
               "    zout.writestr(item, data)\n"),
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir()
               .filePath(readonly ? "readonly regular expression search.odt"
                                  : "regular expression search.odt"),
           dst});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto selectMidP1 = [&] {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
      for (int i = 0; i < 8; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
      for (int i = 0; i < 24; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      barrier();
      QTRY_COMPARE(session->selectedText(),
                   QString("mid Alpha12 Alpha34 tail"));
    };
    open("regular expression search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    QString targetPath = owned;
    if (selectionOnly) {
      buildThreePara(false, "scoped-regex-crash-source", targetPath);
      session->open(QUrl::fromLocalFile(targetPath), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      owned = targetPath;
    }
    QFile source(targetPath);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replacedCurrent(session,
                               &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session,
                           &lm::DocumentSession::literalReplaceAllFinished);
    if (!replaceAll) {
      QVERIFY(session->findRegularExpression(
          "(Alpha)([0-9]+)", false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QTRY_VERIFY(session->literalReplaceAvailable());
    } else if (selectionOnly) {
      selectMidP1();
      QTRY_VERIFY(session->literalScopedReplaceAvailable() &&
                  session->scopedRegularExpressionSupported());
    } else {
      QTRY_VERIFY(session->literalReplaceAllAvailable());
    }
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    if (replaceAll) {
      QVERIFY(session->replaceAllRegularExpression(
          "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
          session->textContextGeneration(), false, selectionOnly,
          selectionOnly ? session->caret() : QRectF{}));
    } else {
      QVERIFY(session->replaceCurrentRegularExpression(
          "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
          session->findMatchTicket(), session->textContextGeneration()));
    }
    QVERIFY(session->literalReplacePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    if (replaceAll) {
      QCOMPARE(replacedAll.size(), 1);
      QVERIFY(!replacedAll.last()[1].toBool() &&
              !replacedAll.last()[2].toString().isEmpty());
    } else {
      QCOMPARE(replacedCurrent.size(), 1);
      QVERIFY(!replacedCurrent.last()[2].toBool() &&
              !replacedCurrent.last()[6].toString().isEmpty());
    }
    QVERIFY(!session->literalReplacePending() &&
            !session->literalReplaceAvailable() &&
            !session->literalReplaceAllAvailable() &&
            !session->literalScopedReplaceAvailable() && session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), sourceBytes);
    source.close();

    const auto recovered = harness.workPath() + "/fresh-regex-recovery-" +
        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    QVERIFY(QFile::copy(targetPath, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != pid);
    if (selectionOnly) {
      selectMidP1();
      QTRY_VERIFY(session->literalScopedReplaceAvailable() &&
                  session->scopedRegularExpressionSupported());
    } else {
      QTRY_VERIFY(session->literalReplaceAllAvailable());
    }
    const auto allBefore = replacedAll.size();
    QVERIFY(session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, selectionOnly,
        selectionOnly ? session->caret() : QRectF{}));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), allBefore + 1, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QCOMPARE(session->surroundingText(),
             selectionOnly
                 ? QString("Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.")
                 : QString("12-Alpha plain alpha50 34-Alpha."));
    if (selectionOnly) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
           "--phase", recovered,
           R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }
    session->close(true);
#endif
  }
  void literalFindLifecycle() {
    open("search validation.odt");QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto epoch=session->documentEpoch();const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy finished(session,&lm::DocumentSession::findFinished),
      allFinished(session,&lm::DocumentSession::findAllFinished),
      raw(session,&lm::DocumentSession::commandResult);
    QVERIFY(session->findLiteral("alpha",false,false,epoch));QVERIFY(!session->dirty() && session->findPending());
    QTRY_VERIFY_WITH_TIMEOUT(!session->findPending(),18000);QVERIFY(!session->findAvailable() && !session->dirty());
    QCOMPARE(finished.size(),1);QVERIFY(finished.last()[5].toString().contains("timed out"));
    QVERIFY(::kill(pid,SIGCONT)==0);QTRY_VERIFY_WITH_TIMEOUT(!raw.isEmpty(),10000);barrier();
    QCOMPARE(finished.size(),1);QVERIFY(!session->findAvailable() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QTRY_VERIFY(session->findAvailable());
    QVERIFY(session->findLiteral("中文查找",false,false,session->documentEpoch()));QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,10000);QVERIFY(finished.last()[5].toString().isEmpty());
    // Close advances epoch; a queued result cannot complete a reopened document.
    const auto count=finished.size();QVERIFY(session->findLiteral("alpha",false,false,session->documentEpoch()));session->close(true);
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QCOMPARE(finished.size(),count);QTRY_VERIFY(session->findAvailable());
    const auto secondPid=session->engineProcessId();QVERIFY(secondPid>0 && ::kill(secondPid,SIGSTOP)==0);
    QVERIFY(session->findAllLiteral("alpha",false,session->documentEpoch()));QVERIFY(::kill(secondPid,SIGKILL)==0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->findPending(),10000);QCOMPARE(allFinished.size(),1);
    QVERIFY(!allFinished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->recoveryRequired() && !session->findAvailable());
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QTRY_VERIFY(session->findAvailable());
    QVERIFY(session->findAllLiteral("alpha",false,session->documentEpoch()));QTRY_COMPARE_WITH_TIMEOUT(allFinished.size(),2,10000);
    QCOMPARE(allFinished.last()[2].toInt(),3);QVERIFY(allFinished.last()[4].toString().isEmpty() && !session->dirty());
#endif
  }
  void writerViewLayoutFaultRecovery() {
#ifdef Q_OS_UNIX
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown(), 10000);
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QVERIFY(session->viewLayoutAvailable());
    const auto epoch = session->documentEpoch();
    const auto automaticSize = session->documentSize();
    QVERIFY(automaticSize.width() > 0 && automaticSize.height() > 0);

    QSignalSpy finished(session,
                        &lm::DocumentSession::viewLayoutFinished);
    // Hold the owned helper so stale and foreign receipts are proven unable
    // to release the pending transaction before Core responds.
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"), epoch));
    QVERIFY(session->viewLayoutPending());
    const auto ticket = lm::test::SessionTestAccess::viewLayoutState(*session)->ticket;
    QVERIFY(ticket > 0);
    emit lm::test::SessionTestAccess::engine(*session)->viewLayoutResult(
        epoch - 1, ticket, QStringLiteral("book"), QSize(25048, 80904), {});
    emit lm::test::SessionTestAccess::engine(*session)->viewLayoutResult(
        epoch, ticket + 1, QStringLiteral("book"), QSize(25048, 80904), {});
    emit lm::test::SessionTestAccess::engine(*session)->viewLayoutResult(
        epoch, ticket, QStringLiteral("single"), QSize(12808, 129276), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->viewLayoutPending());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("book"));
    QVERIFY(session->documentSize().width() > automaticSize.width());
    QVERIFY(session->documentSize().height() < automaticSize.height());
    QVERIFY(!session->dirty() && session->viewLayoutAvailable());

    // Killing a stopped owned helper while a request is in flight must fail
    // closed, clear pending state and permit a clean reopen.
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    const auto recoveryUrl = session->documentUrl();
    const auto recoveryEpoch = session->documentEpoch();
    const auto recoveryPid = session->engineProcessId();
    QVERIFY(recoveryPid > 0 && ::kill(recoveryPid, SIGSTOP) == 0);
    auto recoveryResume = qScopeGuard([recoveryPid] { ::kill(recoveryPid, SIGCONT); });
    QSignalSpy disconnected(session,
                            &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"),
                                       recoveryEpoch));
    QVERIFY(::kill(recoveryPid, SIGKILL) == 0);
    recoveryResume.dismiss();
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
  void writerSelectionModeFaultRecovery() {
#ifdef Q_OS_UNIX
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(session->selectionModeAvailable());
    const auto epoch = session->documentEpoch();
    const auto undoBefore = session->undoHistory();
    const auto redoBefore = session->redoHistory();

    QSignalSpy finished(session,
                        &lm::DocumentSession::selectionModeFinished);
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QVERIFY(session->setSelectionMode(3, epoch));
    QVERIFY(session->selectionModePending());
    const auto ticket = lm::test::SessionTestAccess::selectionModeState(*session)->ticket;
    emit lm::test::SessionTestAccess::engine(*session)->selectionModeResult(epoch - 1, ticket, 3, {});
    emit lm::test::SessionTestAccess::engine(*session)->selectionModeResult(epoch, ticket + 1, 3, {});
    emit lm::test::SessionTestAccess::engine(*session)->selectionModeResult(epoch, ticket, 2, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->selectionModePending());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->selectionMode(), 3);
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);

    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY(session->selectionModeAvailable());
    const auto recoveryUrl = session->documentUrl();
    const auto recoveryEpoch = session->documentEpoch();
    const auto recoveryPid = session->engineProcessId();
    QVERIFY(recoveryPid > 0 && ::kill(recoveryPid, SIGSTOP) == 0);
    auto recoveryResume = qScopeGuard([recoveryPid] { ::kill(recoveryPid, SIGCONT); });
    QSignalSpy disconnected(session,
                            &lm::DocumentSession::selectionModeFinished);
    QVERIFY(session->setSelectionMode(3, recoveryEpoch));
    QVERIFY(::kill(recoveryPid, SIGKILL) == 0);
    recoveryResume.dismiss();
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
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));barrier();QTRY_VERIFY(session->pageNavigationAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    const auto epoch=session->documentEpoch();QSignalSpy results(session,&lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(8,epoch));const auto ticket=lm::test::SessionTestAccess::pageTicket(*session);
    emit lm::test::SessionTestAccess::engine(*session)->pageNavigationResult(epoch-1,ticket,8,8,QRectF(1418,114286,0,276),QRectF(284,113152,12240,15840),{});
    emit lm::test::SessionTestAccess::engine(*session)->pageNavigationResult(epoch,ticket+1,8,8,QRectF(1418,114286,0,276),QRectF(284,113152,12240,15840),{});
    QTest::qWait(30);QVERIFY(results.isEmpty() && session->pageNavigationPending());
    emit lm::test::SessionTestAccess::engine(*session)->pageNavigationResult(epoch,ticket,7,8,{},QRectF(284,113152,12240,15840),{});
    QTRY_COMPARE(results.size(),1);QVERIFY(results.last()[4].toString().contains("Malformed"));
    QVERIFY(!session->pageNavigationAvailable() && !session->pageNavigationPending() && !session->dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);barrier();QCOMPARE(results.size(),1);QVERIFY(!session->dirty());
#endif
  }
  void literalSearchMalformedReceipt() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"));barrier();
    QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy results(session,&lm::DocumentSession::findFinished);
    const auto epoch=session->documentEpoch();QVERIFY(session->findLiteral("alpha",false,false,epoch));
    const auto ticket=lm::test::SessionTestAccess::findTicket(*session);
    // Deterministic transport fault, explicitly not an observed native callback.
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchResult(epoch-1,ticket,true,"Alpha",QRectF(1,1,20,20),{});
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchResult(epoch,ticket+1,true,"Alpha",QRectF(1,1,20,20),{});
    QTest::qWait(30);QVERIFY(session->findPending() && results.isEmpty());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchResult(epoch,ticket,true,"Alpha",{},{});
    QTRY_COMPARE(results.size(),1);QVERIFY(results.last()[5].toString().contains("Malformed"));
    QVERIFY(!session->findAvailable() && !session->findPending() && !session->dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);barrier();QCOMPARE(results.size(),1);QVERIFY(!session->dirty());
#endif
  }
  void literalFindAllMalformedReceipt() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy results(session, &lm::DocumentSession::findAllFinished);
    const auto epoch = session->documentEpoch();
    QVERIFY(session->findAllLiteral("alpha", false, epoch));
    const auto ticket = lm::test::SessionTestAccess::findTicket(*session);
    emit lm::test::SessionTestAccess::engine(*session)->literalFindAllResult(
        epoch - 1, ticket, 3, QRectF(1, 1, 20, 20), {});
    emit lm::test::SessionTestAccess::engine(*session)->literalFindAllResult(
        epoch, ticket + 1, 3, QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(session->findPending() && results.isEmpty());
    emit lm::test::SessionTestAccess::engine(*session)->literalFindAllResult(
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
  void literalReplaceMalformedReceipt() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto epoch = session->documentEpoch();
    const auto matchTicket = session->findMatchTicket();
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::literalReplaceIntent(*session) = intent;
    lm::test::SessionTestAccess::literalReplaceSourceMatchTicket(*session) = matchTicket;
    lm::test::SessionTestAccess::literalReplaceSearch(*session) = "alpha";
    lm::test::SessionTestAccess::literalReplaceMatchCase(*session) = false;
    QSignalSpy finished(session,
                        &lm::DocumentSession::literalReplaceFinished);
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch - 1, intent, matchTicket, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent + 1, matchTicket, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, matchTicket + 1, true, true, "alpha",
        QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // A next-match claim without geometry is malformed. Preserve dirty state:
    // this injected transport result cannot prove that native mutation did not
    // occur.
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, matchTicket, true, true, "alpha", {}, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[6].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void literalReplaceAllMalformedReceipt() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("search validation.odt"));
    barrier();
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::literalReplaceIntent(*session) = intent;
    lm::test::SessionTestAccess::literalReplaceAll(*session) = true;
    lm::test::SessionTestAccess::literalReplaceSearch(*session) = "alpha";
    lm::test::SessionTestAccess::literalReplaceMatchCase(*session) = false;
    QSignalSpy finished(session,
                        &lm::DocumentSession::literalReplaceAllFinished);
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch - 1, intent, 0, true, false, {}, {}, {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent + 1, 0, true, false, {}, {}, {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, 1, true, false, {}, {}, {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // Replace All never returns next-match geometry. An injected continuation
    // claim cannot prove the mutation boundary and must preserve dirty-unknown.
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, 0, true, true, "alpha", QRectF(1, 1, 20, 20), {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[2].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending());
    QVERIFY(!session->literalReplaceAllAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void regularExpressionReplaceMalformedReceipt() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("regular expression search.odt"));
    barrier();
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true,
                                           session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto epoch = session->documentEpoch();
    const auto matchTicket = session->findMatchTicket();
    const auto intent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::literalReplaceIntent(*session) = intent;
    lm::test::SessionTestAccess::literalReplaceSourceMatchTicket(*session) = matchTicket;
    lm::test::SessionTestAccess::literalReplaceSearch(*session) = "(Alpha)([0-9]+)";
    lm::test::SessionTestAccess::literalReplaceMatchCase(*session) = true;
    lm::test::SessionTestAccess::literalReplaceRegularExpression(*session) = true;
    QSignalSpy finished(session,
                        &lm::DocumentSession::literalReplaceFinished);
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch - 1, intent, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent + 1, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, matchTicket + 1, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    QTest::qWait(30);
    QVERIFY(finished.isEmpty() && session->literalReplacePending());
    // A valid next-match substring ("Alpha34" != pattern "(Alpha)([0-9]+)")
    // must be accepted rather than rejected by literalSelectionMatches.
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, intent, matchTicket, true, true, "Alpha34",
        QRectF(1, 1, 20, 20), {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.last()[2].toBool() && finished.last()[3].toBool(),
             qPrintable(finished.last()[6].toString()));
    QCOMPARE(finished.last()[4].toString(), QString("Alpha34"));
    QVERIFY(session->findMatchTicket() > matchTicket);
    QVERIFY(!session->literalReplacePending());

    const auto nextTicket = session->findMatchTicket();
    const auto badIntent = lm::test::SessionTestAccess::markEdited(*session);
    lm::test::SessionTestAccess::literalReplaceIntent(*session) = badIntent;
    lm::test::SessionTestAccess::literalReplaceSourceMatchTicket(*session) = nextTicket;
    lm::test::SessionTestAccess::literalReplaceSearch(*session) = "(Alpha)([0-9]+)";
    lm::test::SessionTestAccess::literalReplaceMatchCase(*session) = true;
    lm::test::SessionTestAccess::literalReplaceRegularExpression(*session) = true;
    emit lm::test::SessionTestAccess::engine(*session)->literalReplaceResult(
        epoch, badIntent, nextTicket, true, true, "Alpha34", {}, {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(finished.last()[6].toString().contains("Malformed"));
    QVERIFY(!session->literalReplacePending() && !session->literalReplaceAvailable());
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    session->close(true);
  }
  void workerMalformedSearchReplaceDoesNotStallIpc() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("regular expression search.odt"));
    barrier();
    const auto pidBefore = session->engineProcessId();
    const auto epoch = session->documentEpoch();
    const auto text = session->surroundingText();
    const int cursor = session->cursorPosition();
    const int anchor = session->anchorPosition();
    const auto gen = session->textContextGeneration();
    auto *engine = lm::test::SessionTestAccess::engine(*session);
    QVERIFY(pidBefore > 0 && engine);
    QVERIFY(session->findAvailable() && session->regularExpressionSearchSupported());

    QSignalSpy searchSpy(engine, &lm::LibreOfficeEngine::literalSearchResult);
    QSignalSpy findAllSpy(engine, &lm::LibreOfficeEngine::literalFindAllResult);
    QSignalSpy unchangedSpy(engine, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy replaceSpy(engine, &lm::LibreOfficeEngine::literalReplaceResult);
    QSignalSpy exportSpy(engine, &lm::LibreOfficeEngine::exportedPdf);
    const auto sendRaw = [engine](lm::Message type, const QVariantMap &payload) {
      QMetaObject::invokeMethod(
          engine, [engine, type, payload] { lm::test::EngineTestAccess::send(*engine, type, payload); },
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
             {"path", harness.workPath() + "/rejected-lossless.pdf"},
             {"losslessImages", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 1, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9110));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    sendRaw(lm::Message::ExportPdf,
            {{"request", quint64(9111)},
             {"path", harness.workPath() + "/rejected-quality.pdf"},
             {"jpegQuality", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 2, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9111));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    sendRaw(lm::Message::ExportPdf,
            {{"request", quint64(9112)},
             {"path", harness.workPath() + "/rejected-dpi.pdf"},
             {"imageResolutionDpi", QStringLiteral("bad")}});
    QTRY_COMPARE_WITH_TIMEOUT(exportSpy.size(), 3, 5000);
    QCOMPARE(exportSpy.last()[1].toULongLong(), quint64(9112));
    QVERIFY(!exportSpy.last()[2].toBool());
    barrier();

    QCOMPARE(session->engineProcessId(), pidBefore);
    QVERIFY(session->ready() && !session->dirty());
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findRegularExpression(QStringLiteral("(Alpha)([0-9]+)"),
                                           false, true, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QVERIFY(!session->dirty());
    session->close(true);
  }
  void literalSearchAvailabilityBinding() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly search.odt"));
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
    qml.rootContext()->setContextProperty("documentSession", session);
    QQmlComponent component(&qml);
    component.setData("import QtQml\nQtObject { property bool available: documentSession.findAvailable }", QUrl());
    std::unique_ptr<QObject> first(component.create());
    QVERIFY2(first, qPrintable(component.errorString()));
    QVERIFY(first->property("available").toBool());
    auto *engine = lm::test::SessionTestAccess::engine(*session);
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
    QSignalSpy contexts(session, &lm::DocumentSession::textContextChanged);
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
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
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
};
QTEST_MAIN(WriterSearchNavigationFaultTests)
#include "WriterSearchNavigationFaultTests.moc"
