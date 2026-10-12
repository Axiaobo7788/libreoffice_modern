#include "document/DocumentSession.h"
#include "commands/CommandRegistry.h"
#include "document/ModernDocumentView.h"
#include "engine/RuntimeManifest.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <filesystem>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif
class FoundationTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  QString document;
private slots:
  void initTestCase() {
    qputenv("LM_LO_PROFILE", (work.path() + "/profile").toUtf8());
    document = work.path() + "/文档 safety.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
    session =
        std::make_unique<lm::DocumentSession>(lm::RuntimeConfig::discover());
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             30000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QCOMPARE(session->lifecycle(), lm::DocumentSession::DocumentOpen);
  }
  void saveAndCloseProtection() {
    QSignalSpy protectedAction(session.get(),
                               &lm::DocumentSession::protectedAction);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->paste("Unsaved safety 中文");
    QVERIFY(session->dirty());
    session->close();
    QCOMPARE(protectedAction.count(), 1);
    QVERIFY(session->ready());
    session->open(QUrl::fromLocalFile(document));
    QCOMPARE(protectedAction.count(), 2);
    QFile blocker(work.path() + "/parent-is-a-file");
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.write("blocking parent");
    blocker.close();
    session->save(QUrl::fromLocalFile(blocker.fileName() + "/fail.odt"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
    QVERIFY(!saved.last().first().toBool());
    QVERIFY(session->dirty());
    const auto target = QUrl::fromLocalFile(work.path() + "/saved.odt");
    session->save(target);
    QVERIFY(session->savePending());
    // A later edit is deliberately queued after the save. The old save ack
    // must not certify this later edit as durable.
    session->paste(" Later edit");
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 10000);
    QVERIFY(saved.last().first().toBool());
    QVERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 3, 10000);
    QVERIFY(saved.last().first().toBool());
    QVERIFY(!session->dirty());
    QVERIFY(QFile::exists(target.toLocalFile()));
    session->close();
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QVERIFY(!session->ready());
    session->open(target);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    session->command(".uno:SelectAll");
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QVERIFY(selected.last().first().toString().contains("Later edit"));
  }
  void readOnlySaveAsFileIdentity() {
    const auto source = work.path() + "/readonly identity 中文.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly mixed script.odt");
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/readonly-identity-profile";
    lm::DocumentSession owned(config);
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !owned.dirty());
    const auto hash = [](const QString &path) {
      QFile file(path);
      if (!file.open(QIODevice::ReadOnly)) return QByteArray();
      return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
    };
    const auto original = hash(source);
    QVERIFY(!original.isEmpty());
    QVERIFY(QDir().mkpath(work.path() + "/alias-dir"));
    QStringList targets{source, work.path() + "/alias-dir/../readonly identity 中文.odt"};
#ifdef Q_OS_UNIX
    const auto symlink = work.path() + "/symlink identity.odt";
    QVERIFY(QFile::link(source, symlink));
    QCOMPARE(QFileInfo(symlink).canonicalFilePath(), QFileInfo(source).canonicalFilePath());
    const auto hardlink = work.path() + "/hardlink identity.odt";
    std::error_code error;
    std::filesystem::create_hard_link(QFile::encodeName(source).constData(),
                                    QFile::encodeName(hardlink).constData(), error);
    QVERIFY2(!error, error.message().c_str());
    targets << symlink << hardlink;
#else
    qInfo("Unix symlink/hardlink rows NOT RUN; same-path/relative-alias/copy still run");
#endif
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    for (const auto &target : targets) {
      const auto count = saved.size();
      owned.save(QUrl::fromLocalFile(target));
      QTRY_COMPARE(saved.size(), count + 1);
      QVERIFY(!saved.last()[0].toBool() && !owned.savePending());
      QCOMPARE(owned.title(), QFileInfo(source).fileName());
      QVERIFY(owned.readOnly() && !owned.dirty());
      QCOMPARE(hash(source), original);
      QCOMPARE(hash(target), original);
    }
    // A genuinely different, not-yet-existing target must remain supported.
    const auto copy = work.path() + "/new readonly copy 中文.odt";
    const auto count = saved.size();
    owned.save(QUrl::fromLocalFile(copy));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && QFile::exists(copy));
    QCOMPARE(owned.title(), QFileInfo(copy).fileName());
    QVERIFY(owned.readOnly() && !owned.dirty());
    QCOMPARE(hash(source), original);
    owned.open(QUrl::fromLocalFile(copy));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !owned.dirty());
  }
  void saveAsRequestFence() {
    const auto source = work.path() + "/save-as fence 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    auto config = lm::RuntimeConfig::discover(); config.profile = work.path() + "/save-as-fence-profile";
    lm::DocumentSession owned(config); lm::CommandRegistry commands(&owned);
    auto *action = commands.get("file.saveAs"); QVERIFY(action && !action->enabled);
    owned.open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(source));
    const auto epoch = owned.documentEpoch(); QTRY_VERIFY(action->enabled);
    QSignalSpy requested(&commands, &lm::CommandRegistry::saveAsRequested);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy selected(&owned, &lm::DocumentSession::selectionReady);
    QVERIFY(commands.trigger(action->id)); QCOMPARE(requested.size(), 1);
    owned.requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QVERIFY(results.isEmpty() && !owned.dirty() && !owned.savePending());
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    owned.paste("Save As fence 中文"); QVERIFY(owned.dirty());
    owned.saveAs({}, "odt", epoch); QCOMPARE(saved.size(), 1);
    QVERIFY(!saved.last()[0].toBool() && owned.dirty() && !owned.savePending());
    owned.saveAs(QUrl::fromLocalFile(source), "docx", epoch); QCOMPARE(saved.size(), 2);
    QVERIFY(!saved.last()[0].toBool() && owned.dirty());
    owned.saveAs(QUrl("https://example.invalid/owned.docx"), "docx", epoch); QCOMPARE(saved.size(), 3);
    QVERIFY(!saved.last()[0].toBool()); QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(source));
    owned.open(QUrl::fromLocalFile(source), true); QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.documentEpoch() != epoch && !owned.dirty());
    const auto target = work.path() + "/fenced target 中文.odt";
    owned.saveAs(QUrl::fromLocalFile(target), "odt", epoch); QCOMPARE(saved.size(), 4);
    QVERIFY(!saved.last()[0].toBool() && !QFile::exists(target) && !owned.dirty());
    owned.paste("Current epoch 中文"); QVERIFY(owned.dirty());
    owned.saveAs(QUrl::fromLocalFile(target), "odt", owned.documentEpoch());
    QVERIFY(owned.savePending() && !action->enabled && !commands.trigger(action->id));
    QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(commands.dispatchKey(&shortcut)); QCOMPARE(requested.size(), 1);
    // Invalid reentry must not emit false and cancel the active request's ack.
    owned.saveAs({}, "odt", epoch); QCOMPARE(saved.size(), 4);
    owned.paste(" Later edit"); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool() && owned.dirty());
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(target)); QTRY_VERIFY(action->enabled);
    owned.save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 6, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(target)); QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.dirty());
    owned.close(); QTRY_VERIFY(!owned.ready()); QVERIFY(!action->enabled);
  }
  void manifestIntegrityAndCache() {
    const auto root = work.path() + "/manifest runtime";
    QVERIFY(QDir().mkpath(root));
    QFile library(root + "/library.so");
    const QByteArray original("original library");
    QVERIFY(library.open(QIODevice::WriteOnly));
    QCOMPARE(library.write(original), original.size());
    library.close();
    const auto hash =
        QCryptographicHash::hash(original, QCryptographicHash::Sha256).toHex();
    QFile manifest(root + "/manifest.json");
    QVERIFY(manifest.open(QIODevice::WriteOnly));
    manifest.write(
        QJsonDocument(
            QJsonObject{{"schema", 1},
                        {"architecture", QSysInfo::currentCpuArchitecture()},
                        {"sourceCommit", lm::RuntimeManifest::validatedBuild},
                        {"files", QJsonArray{QJsonObject{
                                      {"path", "library.so"},
                                      {"sha256", QString::fromLatin1(hash)}}}}})
            .toJson());
    manifest.close();
    QVERIFY(lm::RuntimeManifest::verify(root, true).isEmpty());
    QVERIFY(
        lm::RuntimeManifest::verify(root, true).isEmpty()); // Cached content
    QFile hidden(root + "/.unlisted-injection");
    QVERIFY(hidden.open(QIODevice::WriteOnly));
    hidden.write("not in manifest");
    hidden.close();
    QVERIFY(lm::RuntimeManifest::verify(root, true).contains("Unmanifested"));
    QVERIFY(hidden.remove());
    QVERIFY(library.open(QIODevice::WriteOnly));
    library.write("tampered library with changed size");
    library.close();
    QVERIFY(
        lm::RuntimeManifest::verify(root, true).contains("SHA256 mismatch"));
  }
  void realParagraphContext() {
    session->command(".uno:SelectAll");
    session->paste("Paragraph context 中文");
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QString("Paragraph context 中文"), 10000);
    QCOMPARE(session->cursorPosition(), session->surroundingText().size());
    QCOMPARE(session->anchorPosition(), session->cursorPosition());
  }
  void crashWithUnsavedAndPendingSave() {
#ifdef Q_OS_UNIX
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy protectedAction(session.get(),
                               &lm::DocumentSession::protectedAction);
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0);
    // Kill before queued save reaches the dead helper; no completion can be
    // fabricated by transport disconnect or by a replacement process.
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    session->save(QUrl::fromLocalFile(work.path() + "/crash-save.odt"));
    QVERIFY(session->savePending());
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->error().isEmpty(),
                             10000);
    QVERIFY(session->dirty());
    QVERIFY(session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::Crashed);
    QTRY_COMPARE(saved.count(), 1);
    QVERIFY(!saved.first().first().toBool());
    session->open(QUrl::fromLocalFile(document));
    QCOMPARE(protectedAction.count(), 1);
    QVERIFY(session->recoveryRequired());
    session->open(QUrl::fromLocalFile(work.path() + "/missing.odt"), true);
    QTRY_VERIFY_WITH_TIMEOUT(!session->error().isEmpty(), 15000);
    QVERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->engineProcessId() != pid);
    QVERIFY(!session->dirty());
    QVERIFY(!session->recoveryRequired());
    QCOMPARE(session->lifecycle(), lm::DocumentSession::DocumentOpen);
#else
    QSKIP("Process-kill fixture requires Unix; platform test remains pending");
#endif
  }
  void normalStopAndRestart() {
    session->stop();
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Stopped, 15000);
    QCOMPARE(session->engineProcessId(), 0);
    QCOMPARE(QDir(work.path() + "/profile")
                 .entryList({"helper-*"}, QDir::Dirs | QDir::NoDotAndDotDot)
                 .size(),
             0);
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    const auto pid = session->engineProcessId();
    session->stop();
    session->open(
        QUrl::fromLocalFile(document)); // while Closing, no reentrancy
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->engineProcessId() != pid);
  }
  void coldAndRepeatedStop() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/cold-profile";
    lm::DocumentSession cold(config);
    cold.stop();
    QTRY_COMPARE_WITH_TIMEOUT(cold.lifecycle(), lm::DocumentSession::Stopped,
                              3000);
    QCOMPARE(cold.engineProcessId(), 0);
    cold.stop();
    cold.open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(cold.ready(), 15000);
    cold.stop();
    QTRY_COMPARE_WITH_TIMEOUT(cold.lifecycle(), lm::DocumentSession::Stopped,
                              15000);
    cold.stop();
    QTRY_COMPARE_WITH_TIMEOUT(cold.lifecycle(), lm::DocumentSession::Stopped,
                              3000);
    cold.open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(cold.ready(), 15000);
  }
  void stalledHelperDeadline() {
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    session->stop();
    session->stop(); // Idempotent while the shutdown deadline is active.
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::TimedOut, 15000);
    QVERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->engineProcessId() != pid);
#else
    QSKIP("Process stall fixture requires Unix");
#endif
  }
  void destructionDuringStalledStop() {
#ifdef Q_OS_UNIX
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/destruction-profile";
    auto owned = std::make_unique<lm::DocumentSession>(config);
    owned->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(owned->ready(), 15000);
    const auto pid = owned->engineProcessId();
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    owned->stop();
    QElapsedTimer elapsed;
    elapsed.start();
    owned.reset(); // Blocking destruction must not reenter resource cleanup.
    QVERIFY(elapsed.elapsed() < 15000);
    QCOMPARE(::kill(pid_t(pid), 0), -1);
    QCOMPARE(QDir(config.profile)
                 .entryList({"helper-*"}, QDir::Dirs | QDir::NoDotAndDotDot)
                 .size(),
             0);
#else
    QSKIP("Process stall fixture requires Unix");
#endif
  }
  void cleanupTestCase() { session.reset(); }
};
QTEST_MAIN(FoundationTests)
#include "FoundationTests.moc"
