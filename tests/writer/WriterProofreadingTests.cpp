#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/view/OnlineAutoFormatSessionState.h"
#include "engine/LibreOfficeEngine.h"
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

class WriterProofreadingTests : public QObject {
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
  void languageSelectionWorkflow_data() {
    QTest::addColumn<QString>("choice");
    QTest::addColumn<QString>("status");
    QTest::addColumn<QString>("language");
    QTest::addColumn<QString>("country");
    QTest::newRow("french") << QString("French (France)")
                            << QString("French (France);fr-FR")
                            << QString("fr") << QString("FR");
    QTest::newRow("no-spelling") << QString("LANGUAGE_NONE") << QString("[None];-")
                                 << QString("zxx") << QString("none");
  }
  void languageSelectionWorkflow() {
    QFETCH(QString, choice);
    QFETCH(QString, status);
    QFETCH(QString, language);
    QFETCH(QString, country);
    open("language selection.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    if (choice == "LANGUAGE_NONE") {
      QTRY_VERIFY(session->languageSelectionAvailable());
      QVERIFY(!session->setLanguage("Current", choice, session->documentEpoch(),
                                    session->textContextGeneration()));
      QVERIFY(session->error().contains("requires the current writable text context"));
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    }
    for (int i = 0; i < 5; ++i)
      key(1027 | 0x1000); // Shift+Right.
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(session->languageSelectionAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->setLanguage("Current", "Unknown", epoch, generation));
    if (choice == QStringLiteral("LANGUAGE_NONE")) {
      QVERIFY(!session->setLanguage("Paragraph", choice, epoch, generation));
      QVERIFY(!session->setLanguage("Default", choice, epoch, generation));
    }
    QVERIFY(!session->setLanguage("Current", choice, epoch - 1,
                                  generation));
    QVERIFY(!session->setLanguage("Current", choice, epoch,
                                  generation - 1));
    session->command(
        ".uno:LanguageStatus",
        R"json({"Language":{"type":"string","value":"Current_French (France)"}})json");
    QVERIFY(session->error().contains("typed language-selection API"));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session,
                        &lm::DocumentSession::languageSelectionFinished);
    QVERIFY(session->setLanguage("Current", choice, epoch,
                                 generation));
    QVERIFY(session->languageSelectionPending() && session->dirty());
    QVERIFY(!session->setLanguage("Current", "English (USA)", epoch,
                                  generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    QTRY_COMPARE(session->languageStatus(), status);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QVERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->languageStatus(), status);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                     "/verify_language_selection.py"),
                  owned, language, country});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i)
      key(1027 | 0x1000);
    QTRY_COMPARE(session->languageStatus(), status);
    QVERIFY(!session->dirty());
    QVERIFY(!session->setLanguage("Current", choice,
                                  session->documentEpoch(),
                                  session->textContextGeneration()));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly language selection.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto before = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->languageSelectionAvailable());
    QVERIFY(!session->setLanguage("Current", choice,
                                  session->documentEpoch(),
                                  session->textContextGeneration()));
    session->command(".uno:LanguageStatus");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), before);
  }
  void languageSelectionScopes() {
    open("language selection.odt");
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i)
      key(1027 | 0x1000);
    QTRY_VERIFY(session->languageSelectionAvailable());
    QSignalSpy finished(session,
                        &lm::DocumentSession::languageSelectionFinished);
    QVERIFY(session->setLanguage("Paragraph", "French (France)",
                                 session->documentEpoch(),
                                 session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[4].toBool());
    barrier();
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(!session->dirty());

    // Re-establish an exact current context after native Undo restores its own
    // paragraph selection, then exercise the verified document-wide scope.
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i)
      key(1027 | 0x1000);
    QVERIFY(session->setLanguage("Default", "French (France)",
                                 session->documentEpoch(),
                                 session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last()[4].toBool());
    barrier();
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QVERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QVERIFY(session->dirty());
  }
  void onlineAutoFormatWorkflow() {
    open("spelling validation.odt");
    auto *action = commands->get("writer.onlineAutoFormat");
    QVERIFY(action && action->uno == ".uno:OnlineAutoFormat" &&
            action->label == "While Typing" && action->category == "Tools" &&
            action->checkable && !action->requiresValue &&
            action->shortcut.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    const bool initialOnlineAutoFormat = session->onlineAutoFormatEnabled();
    qInfo() << "P1 initial onlineAutoFormatEnabled=" << initialOnlineAutoFormat
            << "checked=" << action->checked
            << "value=" << action->value;
    QVERIFY(initialOnlineAutoFormat);
    QCOMPARE(action->checked, initialOnlineAutoFormat);

    auto restoreOnlineAutoFormat = qScopeGuard([&] {
      if (!session || !session->ready()) {
        if (!owned.isEmpty() && QFile::exists(owned)) {
          QString restoreErr;
          if (!harness.createEmptySession(
                  QStringLiteral("onlineAutoFormatWorkflow-restore"),
                  &restoreErr))
            return;
          session = harness.session();
          commands = harness.commands();
          session->open(QUrl::fromLocalFile(owned));
          if (!QTest::qWaitFor([&] { return session->ready(); }, 15000))
            return;
        } else {
          return;
        }
      }
      if (session->readOnly()) {
        session->open(QUrl::fromLocalFile(owned), true);
        if (!QTest::qWaitFor([&] { return session->ready(); }, 15000))
          return;
      }
      (void)QTest::qWaitFor([&] { return session->onlineAutoFormatAvailable(); }, 8000);
      if (session->onlineAutoFormatAvailable() &&
          session->onlineAutoFormatEnabled() != initialOnlineAutoFormat) {
        QSignalSpy restoreSpy(session,
                              &lm::DocumentSession::onlineAutoFormatFinished);
        if (session->setOnlineAutoFormatEnabled(initialOnlineAutoFormat,
                                                session->documentEpoch())) {
          (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); }, 10000);
        }
      }
    });

    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(owned);
    QVERIFY(!sourceBytes.isEmpty());

    // Stale epoch and raw UNO rejection.
    QVERIFY(!session->setOnlineAutoFormatEnabled(
        !initialOnlineAutoFormat, session->documentEpoch() - 1));
    session->command(
        ".uno:OnlineAutoFormat",
        R"({"OnlineAutoFormat":{"type":"boolean","value":false}})");
    QVERIFY(session->error().contains("typed automatic formatting"));
    QVERIFY(!session->dirty());

    // P3: Toggle OFF via CommandRegistry, inspect UNO_COMMAND_RESULT, no-op short-circuit, toggle ON.
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy finished(session,
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QVERIFY(commands->trigger("writer.onlineAutoFormat"));
    QVERIFY(session->onlineAutoFormatPending() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(!action->enabled && !commands->trigger("writer.onlineAutoFormat"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    qInfo() << "P3 UNO_COMMAND_RESULTs:" << results;
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(finished.last()[2].toBool(), false);
    QTRY_VERIFY(!session->onlineAutoFormatPending());
    QTRY_VERIFY(session->onlineAutoFormatAvailable() &&
                !session->onlineAutoFormatEnabled());
    QCOMPARE(action->checked, false);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QCOMPARE(bytes(owned), sourceBytes);

    // Same-state no-op short-circuit (must not send UNO command).
    const int resultsBeforeNoop = results.size();
    QVERIFY(session->setOnlineAutoFormatEnabled(false, session->documentEpoch()));
    QTest::qWait(50);
    QVERIFY(!session->onlineAutoFormatPending());
    QCOMPARE(results.size(), resultsBeforeNoop);

    // P5 (part 1): Cross-epoch LM_LO_PROFILE persistence (false persists to new epoch).
    const auto secondCopy = harness.workPath() + "/autocorrect-epoch2.odt";
    QVERIFY(QFile::copy(owned, secondCopy));
    session->open(QUrl::fromLocalFile(secondCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    qInfo() << "P5 epoch2 onlineAutoFormatEnabled=" << session->onlineAutoFormatEnabled();
    QVERIFY(!session->onlineAutoFormatEnabled());
    QVERIFY(!action->checked);

    // Toggle back ON (true) and verify epoch 3 inherits true.
    QVERIFY(session->setOnlineAutoFormatEnabled(true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    qInfo() << "P5 epoch3 onlineAutoFormatEnabled=" << session->onlineAutoFormatEnabled();
    QVERIFY(session->onlineAutoFormatEnabled() && action->checked);

    // P4: Live typing " abotu " ON -> "about ", then toggle OFF -> "abotu ", plus verify_autocorrect.py.
    const auto typeAscii = [&](const QByteArray &text) {
      for (const char ch : text) {
        const int keyCode = (ch == ' ') ? 1284 : (512 + (ch - 'a'));
        session->key(LOK_KEYEVENT_KEYINPUT, int(ch), keyCode);
        session->key(LOK_KEYEVENT_KEYUP, int(ch), keyCode);
      }
      barrier();
    };
    const QString expectedP1 = QStringLiteral(
        "qqqspellerror is intentionally misspelled. This sentence contains valid English words.");
    const QString baseP2 = QStringLiteral("A second controlled English paragraph.");

    key(1029 | 0x2000); // Ctrl+End
    typeAscii(" hello abotu ");
    qInfo() << "P4 surroundingText after ON:" << session->surroundingText();
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("about "), 10000);
    QVERIFY(!session->surroundingText().contains("abotu "));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_autocorrect.py"),
                    owned, QStringLiteral("on"), expectedP1,
                    baseP2 + QStringLiteral(" Hello about ")});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError());
    }

    // Reopen saved ODT, toggle OFF, type "abotu " -> stays literal "abotu ".
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(session->setOnlineAutoFormatEnabled(false, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(!session->onlineAutoFormatEnabled());

    key(1029 | 0x2000); // Ctrl+End
    typeAscii("abotu ");
    qInfo() << "P4 surroundingText after OFF:" << session->surroundingText();
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("abotu "), 10000);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_autocorrect.py"),
                    owned, QStringLiteral("both"), expectedP1,
                    baseP2 + QStringLiteral(" Hello about abotu ")});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError());
    }

    // Restore ON before graphic/readonly tests.
    QVERIFY(session->setOnlineAutoFormatEnabled(true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(session->onlineAutoFormatEnabled());

    // P2 (part 1): Graphic selection gating + text click/cursor recovery.
    const auto png = harness.workPath() + "/autocorrect-graphic.png";
    QImage image(24, 24, QImage::Format_ARGB32);
    image.fill(QColor(66, 133, 244));
    QVERIFY(image.save(png, "PNG"));
    const int beforeInsert = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > beforeInsert, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    QVERIFY(!session->setOnlineAutoFormatEnabled(false, session->documentEpoch()));
    key(1281); // Escape exits graphic selection
    session->command(".uno:GoToStartOfDoc");
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionId().isEmpty() &&
                                 session->textContextValid() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->enabled,
                             10000);
    QVERIFY(session->onlineAutoFormatEnabled());

    // Discard graphic edit by reopening clean copy, then test P2 (part 2): LoadReadonly.
    const auto readonly = harness.workPath() + "/readonly-autocorrect.odt";
    QFile::remove(readonly);
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("readonly spelling validation.odt"),
                        readonly));
    const auto readonlyOriginal = bytes(readonly);
    QVERIFY(!readonlyOriginal.isEmpty());
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown(), 10000);
    qInfo() << "P2 LoadReadonly onlineAutoFormatKnown=" << session->onlineAutoFormatKnown()
            << "enabled=" << session->onlineAutoFormatEnabled()
            << "available=" << session->onlineAutoFormatAvailable();
    QVERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    QVERIFY(!commands->trigger("writer.onlineAutoFormat"));
    QVERIFY(!session->setOnlineAutoFormatEnabled(false, session->documentEpoch()));
    QVERIFY(!session->dirty());
    session->close(true);
    QCOMPARE(bytes(readonly), readonlyOriginal);

  }
  void languageSelectionCrashRecovery() {
    open("language selection.odt");
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i)
      key(1027 | 0x1000);
    QTRY_VERIFY(session->languageSelectionAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::languageSelectionFinished);
    QVERIFY(session->setLanguage("Current", "French (France)",
                                 session->documentEpoch(),
                                 session->textContextGeneration()));
    QVERIFY(session->languageSelectionPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() &&
            !finished.last()[5].toString().isEmpty());
    QVERIFY(!session->languageSelectionPending() &&
            !session->languageSelectionAvailable());
    const auto recovered = harness.workPath() + "/language recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(!session->languageStatus().isEmpty() &&
                session->languageSelectionAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void onlineAutoFormatCrashRecovery() {
#ifdef Q_OS_UNIX
    open("spelling validation.odt");
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown() &&
                                 session->onlineAutoFormatAvailable(),
                             10000);
    QVERIFY(session->onlineAutoFormatEnabled());
    QSignalSpy finished(session,
                        &lm::DocumentSession::onlineAutoFormatFinished);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const int failedCount = finished.size();
    QVERIFY(session->setOnlineAutoFormatEnabled(false, session->documentEpoch()));
    QVERIFY(session->onlineAutoFormatPending() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failedCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->onlineAutoFormatPending());

    const auto recoveryCopy = harness.workPath() + "/autocorrect-post-crash.odt";
    QFile::remove(recoveryCopy);
    QVERIFY(QFile::copy(owned, recoveryCopy));
    session->open(QUrl::fromLocalFile(recoveryCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid && !session->dirty());
    QVERIFY(session->onlineAutoFormatEnabled());
#endif
  }
  void onlineAutoFormatStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/online-autoformat-guards-profile";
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
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 42;
    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = true;
    lm::test::SessionTestAccess::contextValid(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatKnown());
    QVERIFY(!owned.onlineAutoFormatEnabled());
    QVERIFY(!owned.onlineAutoFormatAvailable());
    QVERIFY(!action->enabled && !commands.trigger(action->id));

    // LOK boolean state parsing & fail-closed malformed payloads.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         ".uno:OnlineAutoFormat=true");
    QVERIFY(owned.onlineAutoFormatKnown() && owned.onlineAutoFormatEnabled());
    QVERIFY(owned.onlineAutoFormatAvailable());
    QVERIFY(action->stateObserved && action->enabled && action->checked);
    QCOMPARE(action->value, QStringLiteral("true"));

    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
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
      lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                           ".uno:OnlineAutoFormat=true");
      QVERIFY(owned.onlineAutoFormatKnown());
      lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, malformed);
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
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         ".uno:OnlineAutoFormat=true");
    QVERIFY(owned.onlineAutoFormatAvailable() && action->enabled);

    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    QVERIFY(!commands.trigger(action->id));
    QVERIFY(!owned.setOnlineAutoFormatEnabled(false, 42));
    QVERIFY(!owned.dirty());
    lm::test::SessionTestAccess::readOnly(owned) = false;

    lm::test::SessionTestAccess::viewReadOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    lm::test::SessionTestAccess::viewReadOnly(owned) = false;

    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = false;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = true;

    lm::test::SessionTestAccess::contextValid(owned) = false;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    lm::test::SessionTestAccess::contextValid(owned) = true;

    lm::test::SessionTestAccess::graphicSelectionActive(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.onlineAutoFormatAvailable() && !action->enabled);
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = false;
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
    createEmptySession(QStringLiteral("online-autoformat-live-profile"));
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
          QSignalSpy restoreSpy(session,
                                &lm::DocumentSession::onlineAutoFormatFinished);
          if (session->setOnlineAutoFormatEnabled(baselineOnlineAutoFormat,
                                                  session->documentEpoch())) {
            (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); }, 10000);
          }
        }
      }
    });

    openInSession(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    baselineOnlineAutoFormat = session->onlineAutoFormatEnabled();
    QVERIFY(baselineOnlineAutoFormat);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(lm::test::SessionTestAccess::engine(*session),
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [engine = lm::test::SessionTestAccess::engine(*session)] {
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
    QSignalSpy finished(session,
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QVERIFY(session->setOnlineAutoFormatEnabled(false, epoch1));
    QVERIFY(session->onlineAutoFormatPending() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(!session->onlineAutoFormatAvailable());
    const auto ticket1 = lm::test::SessionTestAccess::onlineAutoFormatState(*session)->ticket;
    QVERIFY(ticket1 > 0);
    // Duplicate dispatch fails without overwriting active ticket.
    QVERIFY(!session->setOnlineAutoFormatEnabled(true, epoch1));
    QCOMPARE(lm::test::SessionTestAccess::onlineAutoFormatState(*session)->ticket, ticket1);

    // Stale epoch, mismatched ticket, or mismatched boolean receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->onlineAutoFormatResult(epoch1 - 1, ticket1, false,
                                                   {});
    emit lm::test::SessionTestAccess::engine(*session)->onlineAutoFormatResult(epoch1, ticket1 + 1, false,
                                                   {});
    emit lm::test::SessionTestAccess::engine(*session)->onlineAutoFormatResult(epoch1, ticket1, true, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->onlineAutoFormatPending());

    // Deadline timeout quarantines safely without marking dirty.
    lm::test::SessionTestAccess::onlineAutoFormatState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->onlineAutoFormatPending() &&
            lm::test::SessionTestAccess::onlineAutoFormatState(*session)->blocked);
    QVERIFY(!session->onlineAutoFormatAvailable());
    QVERIFY(!session->dirty());

    // Late receipt after timeout is ignored.
    emit lm::test::SessionTestAccess::engine(*session)->onlineAutoFormatResult(epoch1, ticket1, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);

    ::kill(pid1, SIGCONT);
    openInSession(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!lm::test::SessionTestAccess::onlineAutoFormatState(*session)->blocked && !session->dirty());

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
    const auto ticket2 = lm::test::SessionTestAccess::onlineAutoFormatState(*session)->ticket;
    QVERIFY(ticket2 > 0);
    emit lm::test::SessionTestAccess::engine(*session)->onlineAutoFormatResult(epoch2, ticket2, target2, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(lm::test::SessionTestAccess::onlineAutoFormatState(*session)->blocked &&
            !session->onlineAutoFormatAvailable());
    QVERIFY(!session->dirty());
    ::kill(pid2, SIGCONT);
    QTRY_VERIFY_WITH_TIMEOUT(!session->onlineAutoFormatPending(), 10000);

    // Rapid reopen while pending clears cleanly.
    openInSession(fixture);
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
    openInSession(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatPending() &&
            !lm::test::SessionTestAccess::onlineAutoFormatState(*session)->blocked);
    QVERIFY(!session->dirty());
    session->close(true);
    resetSession();
#endif
  }
};
QTEST_MAIN(WriterProofreadingTests)
#include "WriterProofreadingTests.moc"
