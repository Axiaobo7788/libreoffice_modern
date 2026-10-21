#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "engine/RuntimeConfig.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QFile>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class SpellingTests : public QObject {
  Q_OBJECT
  static QByteArray bytes(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }
  static QByteArray tileHash(const QImage &image) {
    return QCryptographicHash::hash(
        QByteArrayView(reinterpret_cast<const char *>(image.constBits()),
                       image.sizeInBytes()),
        QCryptographicHash::Sha256);
  }
  static lm::TileRequest tileRequest(lm::DocumentSession &session,
                                     const QString &key) {
    return {key,
            QRect(0, 0, session.documentSize().width(),
                  qMin(session.documentSize().width(),
                       session.documentSize().height())),
            QSize(900, 900)};
  }
  static void barrier(lm::DocumentSession &session) {
    QSignalSpy selected(&session, &lm::DocumentSession::selectionReady);
    session.requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
  }

private slots:
  void spellingSafety() {
    QTemporaryDir work;
    QVERIFY(work.isValid());
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension.clear();
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));

    config.dictionaryExtension = work.path() + "/missing.oxt";
    QVERIFY(config.validate().contains("missing or unsafe"));
    const auto wrong = work.path() + "/wrong.oxt";
    QFile file(wrong);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray wrongPayload("not the pinned LibreOffice dictionary");
    QCOMPARE(file.write(wrongPayload), wrongPayload.size());
    file.close();
    config.dictionaryExtension = wrong;
    QVERIFY(config.validate().contains("SHA256 mismatch"));

    const auto link = work.path() + "/linked.oxt";
    QVERIFY(QFile::link(wrong, link));
    config.dictionaryExtension = link;
    QVERIFY(config.validate().contains("missing or unsafe"));
  }

  void dictionaryUnavailableIsFailClosed() {
    QTemporaryDir work;
    QVERIFY(work.isValid());
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension.clear();
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("spelling validation.odt");
    session.open(QUrl::fromLocalFile(fixture));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             20000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    auto *action = commands.get("writer.spellOnline");
    QVERIFY(action && action->uno == ".uno:SpellOnline" && action->checkable);
    QVERIFY(!session.spellcheckDictionaryAvailable());
    QVERIFY(!session.spellcheckAvailable());
    QVERIFY(!action->enabled && !commands.trigger("writer.spellOnline"));
    QVERIFY(!session.setSpellcheckEnabled(true, session.documentEpoch()));
    QVERIFY(session.error().contains("isolated dictionary"));
    QVERIFY(!session.dirty());
  }

  void spellOnlineWorkflow() {
    const auto dictionary = qEnvironmentVariable("LM_TEST_DICTIONARY_EXTENSION");
    QVERIFY2(!dictionary.isEmpty(),
             "LM_TEST_DICTIONARY_EXTENSION is required for this native gate");
    QTemporaryDir work;
    QVERIFY(work.isValid());
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/spelling workflow 中文.odt";
    const auto control = work.path() + "/spelling control 中文.odt";
    const auto readonly = work.path() + "/readonly spelling workflow 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), control));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    const auto readonlyOriginal = bytes(readonly);
    QVERIFY(!bytes(owned).isEmpty() && !readonlyOriginal.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension = dictionary;
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             30000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    auto *action = commands.get("writer.spellOnline");
    QVERIFY(action && action->uno == ".uno:SpellOnline" &&
            action->shortcut == "Shift+F7" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session.spellcheckDictionaryAvailable() &&
                                 session.spellcheckKnown() &&
                                 session.spellcheckAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);

    const auto epoch = session.documentEpoch();
    QVERIFY(!session.setSpellcheckEnabled(!session.spellcheckEnabled(),
                                          epoch - 1));
    session.command(
        ".uno:SpellOnline",
        R"({"Enable":{"type":"boolean","value":true}})");
    QVERIFY(session.error().contains("typed automatic spellcheck"));
    QVERIFY(!session.dirty());

    QSignalSpy finished(&session, &lm::DocumentSession::spellcheckFinished);
    const auto apply = [&](bool enabled) {
      if (session.spellcheckEnabled() == enabled)
        return;
      const auto count = finished.size();
      QVERIFY(session.setSpellcheckEnabled(enabled, session.documentEpoch()));
      QVERIFY(session.spellcheckPending() && session.reviewOperationPending());
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
      QVERIFY2(finished.last()[3].toString().isEmpty(),
               qPrintable(finished.last()[3].toString()));
      QTRY_COMPARE(session.spellcheckEnabled(), enabled);
      QVERIFY(!session.spellcheckPending() && session.spellcheckAvailable());
      QVERIFY(!session.dirty() && !session.dirtyStateUnknown());
      QVERIFY(!commands.get("edit.undo")->enabled &&
              !commands.get("edit.redo")->enabled);
    };

    apply(false);
    const auto offRequest = tileRequest(session, "spell-off");
    session.setVisibleTiles({offRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session.tile(offRequest.key).isNull(), 10000);
    const auto offHash = tileHash(session.tile(offRequest.key));

    apply(true);
    QTest::qWait(5000); // Native spell analysis completes after state callback.
    const auto onRequest = tileRequest(session, "spell-on");
    session.setVisibleTiles({onRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session.tile(onRequest.key).isNull(), 10000);
    const auto onHash = tileHash(session.tile(onRequest.key));
    QVERIFY2(onHash != offHash,
             "The verified dictionary did not change the rendered spelling output");

    QSignalSpy commandResults(&session, &lm::DocumentSession::commandResult);
    session.command(".uno:GoToStartOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(
        std::any_of(commandResults.cbegin(), commandResults.cend(),
                    [](const auto &arguments) {
                      return QJsonDocument::fromJson(arguments[0].toByteArray())
                                 .object()
                                 .value("commandName")
                                 .toString() == ".uno:GoToStartOfDoc";
                    }),
        10000);
    QTest::qWait(3000); // Pinned runtime completes spell analysis asynchronously.
    session.key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session.key(LOK_KEYEVENT_KEYUP, 0, 1027);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.currentWordMisspelled(), 10000);
    QVERIFY(!session.dirty());

    QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_F7, Qt::ShiftModifier);
    auto shortcutResults = finished.size();
    QVERIFY(commands.dispatchKey(&shortcut));
    ++shortcutResults;
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutResults, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QCOMPARE(session.spellcheckEnabled(), false);
    QVERIFY(!session.spellcheckPending());
    QVERIFY(!session.dirty());
    QVERIFY(commands.dispatchKey(&shortcut));
    ++shortcutResults;
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutResults, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QCOMPARE(session.spellcheckEnabled(), true);
    QVERIFY(!session.spellcheckPending());

    QSignalSpy saved(&session, &lm::DocumentSession::saved);
    session.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session.dirty());
    auto controlConfig = config;
    controlConfig.profile = work.path() + "/control-profile";
    lm::DocumentSession controlSession(controlConfig);
    QSignalSpy controlSaved(&controlSession, &lm::DocumentSession::saved);
    controlSession.open(QUrl::fromLocalFile(control));
    QTRY_VERIFY_WITH_TIMEOUT(controlSession.ready(), 30000);
    controlSession.save();
    QTRY_COMPARE_WITH_TIMEOUT(controlSaved.size(), 1, 10000);
    QVERIFY(controlSaved.last()[0].toBool() && !controlSession.dirty());
    controlSession.close(true);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_spelling.py"),
                  control, owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckDictionaryAvailable() &&
                session.spellcheckKnown() && session.spellcheckAvailable());
    QVERIFY(!session.dirty());

    session.open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() && session.readOnly(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckAvailable());
    const bool readonlyInitial = session.spellcheckEnabled();
    apply(!readonlyInitial);
    apply(readonlyInitial);
    QVERIFY(!session.dirty());
    session.close(true);
    QCOMPARE(bytes(readonly), readonlyOriginal);

#ifdef Q_OS_UNIX
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckAvailable());
    const auto firstPid = session.engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto resultCount = finished.size();
    QVERIFY(session.setSpellcheckEnabled(!session.spellcheckEnabled(),
                                         session.documentEpoch()));
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session.ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), resultCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    const auto recovery = work.path() + "/spelling recovery.odt";
    QVERIFY(QFile::copy(owned, recovery));
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckDictionaryAvailable() &&
                session.spellcheckAvailable());
    QVERIFY(session.engineProcessId() > 0 &&
            session.engineProcessId() != firstPid && !session.dirty());
#endif
  }
};

QTEST_MAIN(SpellingTests)
#include "SpellingTests.moc"
