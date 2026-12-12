#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/ModernDocumentView.h"
#include "engine/RuntimeManifest.h"
#ifdef LM_STOCK_LOK26
#include "tests/support/SessionTestAccess.h"
#endif
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <filesystem>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <sys/stat.h>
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
  void undoRedoHistoryWorkflow() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/undo-redo-history-workflow-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy selections(&owned, &lm::DocumentSession::selectionReady);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy specialCharacters(
        &owned, &lm::DocumentSession::specialCharacterFinished);
    const auto resultObserved = [&](const QString &name, int from) {
      for (int index = from; index < results.size(); ++index) {
        const auto object = QJsonDocument::fromJson(
            results.at(index).at(0).toByteArray()).object();
        if (object.value(QStringLiteral("commandName")).toString() == name)
          return true;
      }
      return false;
    };
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = work.path() + "/undo-redo-history-source.odt";
    QVERIFY(QFile::copy(fixture, source));
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.undoRedoHistoryGeneration() > 0, 10000);
    QVERIFY2(owned.undoRedoHistoryKnown(),
             qPrintable(owned.undoRedoHistoryError()));
    QVERIFY(owned.undoHistory().isEmpty() && owned.redoHistory().isEmpty());
    const auto epoch = owned.documentEpoch();
    const auto initialHistoryGeneration = owned.undoRedoHistoryGeneration();

    auto selectionFrom = selections.size();
    owned.command(QStringLiteral(".uno:SelectAll"));
    owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), selectionFrom + 1, 10000);
    const auto originalDocumentText =
        selections.last().at(0).toString().trimmed();
    QVERIFY(!originalDocumentText.isEmpty());

    const auto navigationFrom = results.size();
    owned.command(QStringLiteral(".uno:GoToEndOfDoc"));
    QTRY_VERIFY_WITH_TIMEOUT(
        resultObserved(QStringLiteral(".uno:GoToEndOfDoc"), navigationFrom),
        10000);
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                              QStringLiteral("Beta 字体测试。"), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(owned.cursorPosition(),
                              owned.surroundingText().size(), 10000);
    owned.paste(QStringLiteral(" Alpha Beta"));
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                              QStringLiteral("Beta 字体测试。 Alpha Beta"),
                              10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.undoRedoHistoryGeneration() > initialHistoryGeneration, 10000);
    QVERIFY2(owned.undoRedoHistoryKnown(),
             qPrintable(owned.undoRedoHistoryError()));
    QVERIFY2(owned.undoHistory().size() >= 1,
             qPrintable(QStringLiteral("Undo entries: %1; error: %2")
                            .arg(owned.undoHistory().size())
                            .arg(owned.undoRedoHistoryError())));
    owned.command(QStringLiteral(".uno:SelectAll"));
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.textSelectionValid() && owned.specialCharacterAvailable(),
        10000);
    QVERIFY(owned.insertSpecialCharacter(
        QStringLiteral("Ω"), {}, epoch, owned.textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(specialCharacters.size(), 1, 10000);
    QVERIFY2(specialCharacters.last().at(4).toBool(),
             qPrintable(specialCharacters.last().at(5).toString()));
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("Ω"),
                              10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.undoHistory().size() >= 2, 10000);
    QVERIFY(owned.dirty());
    auto generation = owned.undoRedoHistoryGeneration();
    const auto undoLabels = owned.undoHistory();
    QVERIFY(std::all_of(undoLabels.cbegin(), undoLabels.cend(),
                        [](const QString &label) { return !label.isEmpty(); }));
    QTRY_VERIFY_WITH_TIMEOUT(commands.get("edit.undo")->enabled, 10000);
    generation = owned.undoRedoHistoryGeneration();

    auto from = results.size();
    QVERIFY2(owned.applyUndoRedoHistory(
                 QStringLiteral("edit.undo"), 2, epoch, generation),
             qPrintable(owned.error()));
    QTRY_VERIFY_WITH_TIMEOUT(resultObserved(QStringLiteral(".uno:Undo"), from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.undoRedoHistoryGeneration() > generation &&
            owned.redoHistory().size() >= 2,
        10000);
    selectionFrom = selections.size();
    owned.command(QStringLiteral(".uno:SelectAll"));
    owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), selectionFrom + 1, 10000);
    QCOMPARE(selections.last().at(0).toString().trimmed(),
             originalDocumentText);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(), 10000);

    QTRY_VERIFY_WITH_TIMEOUT(commands.get("edit.redo")->enabled, 10000);
    generation = owned.undoRedoHistoryGeneration();
    from = results.size();
    QVERIFY2(owned.applyUndoRedoHistory(
                 QStringLiteral("edit.redo"), 2, epoch, generation),
             qPrintable(owned.error()));
    QTRY_VERIFY_WITH_TIMEOUT(resultObserved(QStringLiteral(".uno:Redo"), from),
                             10000);
    selectionFrom = selections.size();
    owned.command(QStringLiteral(".uno:SelectAll"));
    owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), selectionFrom + 1, 10000);
    QCOMPARE(selections.last().at(0).toString().trimmed(),
             QStringLiteral("Ω"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty(), 10000);

    const auto target = work.path() + "/undo-redo-history-saved.odt";
    owned.saveAs(QUrl::fromLocalFile(target), QStringLiteral("odt"), epoch);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last().at(0).toBool());
    QVERIFY(QFileInfo(target).size() > 0);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(), 10000);

    owned.open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 30000);
    selectionFrom = selections.size();
    owned.command(QStringLiteral(".uno:SelectAll"));
    owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), selectionFrom + 1, 10000);
    QCOMPARE(selections.last().at(0).toString().trimmed(),
             QStringLiteral("Ω"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.undoRedoHistoryKnown(), 10000);
    QVERIFY(owned.undoHistory().isEmpty() && owned.redoHistory().isEmpty());
  }
  void newWriterDocumentLifecycle() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/new-writer-profile";
    lm::DocumentSession owned(config);
    QSignalSpy protectedAction(&owned, &lm::DocumentSession::protectedAction);
    QSignalSpy saveAsRequired(&owned,
                              &lm::DocumentSession::saveAsRequired);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy selected(&owned, &lm::DocumentSession::selectionReady);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    const auto selectAll = [&] {
      const auto from = selected.size();
      owned.command(".uno:SelectAll");
      owned.requestSelection();
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(), from + 1, 10000);
    };

    owned.open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    owned.paste("protected");
    QTRY_VERIFY(owned.dirty());
    const auto protectedEpoch = owned.documentEpoch();
    const auto protectedUrl = owned.documentUrl();
    owned.createWriter();
    QCOMPARE(protectedAction.size(), 1);
    QCOMPARE(protectedAction.last()[0].toString(), QString("new"));
    QCOMPARE(owned.documentEpoch(), protectedEpoch);
    QCOMPARE(owned.documentUrl(), protectedUrl);
    QVERIFY(owned.ready() && owned.dirty());

    owned.createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.documentEpoch() != protectedEpoch);
    QCOMPARE(owned.documentUrl(), QUrl());
    QCOMPARE(owned.title(), QString("Untitled 1"));
    QVERIFY(!owned.readOnly() && !owned.dirty());
    const auto untitledEpoch = owned.documentEpoch();
    owned.save();
    QCOMPARE(saveAsRequired.size(), 1);
    QCOMPARE(saveAsRequired.last()[0].toULongLong(), untitledEpoch);
    QCOMPARE(saved.size(), 0);
    QVERIFY(!owned.savePending() && !owned.dirty());

    owned.paste(QStringLiteral("Fresh Writer 中文"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty(), 10000);
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("Fresh Writer 中文"));
    auto from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    // The synchronous paste result now proves this edit entered native history,
    // so Undo may trust Core's clean boundary instead of retaining an unknown
    // intent fence.
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty() && !owned.dirtyStateUnknown(), 10000);
    selectAll();
    QCOMPARE(selected.last()[0].toString(), QString());
    from = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty(), 10000);
    selectAll();
    QCOMPARE(selected.last()[0].toString(), QStringLiteral("Fresh Writer 中文"));

    const auto target = work.path() + "/new Writer saved 中文.odt";
    owned.saveAs(QUrl::fromLocalFile(target), "odt",
                 owned.documentEpoch() - 1);
    QCOMPARE(saved.size(), 1);
    QVERIFY(!saved.last()[0].toBool());
    QVERIFY(!QFile::exists(target) && owned.dirty());
    owned.saveAs(QUrl::fromLocalFile(target), "odt",
                 owned.documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(QFile::exists(target) && !owned.dirty());
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(target));
    QCOMPARE(owned.title(), QFileInfo(target).fileName());

    owned.close();
    QTRY_VERIFY(!owned.ready());
    owned.open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    selectAll();
    QCOMPARE(selected.last()[0].toString(), QStringLiteral("Fresh Writer 中文"));
    QVERIFY(!owned.dirty() && !owned.readOnly());

  }

  void newWriterDocumentCrashRecovery() {
#ifdef Q_OS_UNIX
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/new-writer-fault-profile";
    lm::DocumentSession owned(config);
    owned.open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto oldPid = pid_t(owned.engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.lifecycle() == lm::DocumentSession::Crashed ||
            owned.lifecycle() == lm::DocumentSession::TimedOut,
        10000);
    owned.createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.engineProcessId() > 0 &&
            owned.engineProcessId() != oldPid);
    QCOMPARE(owned.documentUrl(), QUrl());
    QCOMPARE(owned.title(), QString("Untitled 1"));
    QVERIFY(!owned.readOnly() && !owned.dirty());
#else
    QSKIP("Helper crash/restart path NOT RUN: requires Unix");
#endif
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
    QVERIFY(QDir().mkpath(root + "/program"));
    QFile library(root + "/program/libsofficeapp.so");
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
                                      {"path", "program/libsofficeapp.so"},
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
  void runtimeDualBuildContract() {
    auto writeFile = [](const QString &path, const QByteArray &data) {
      QFile file(path);
      if (!file.open(QIODevice::WriteOnly))
        return false;
      const auto written = file.write(data);
      file.close();
      return written == data.size();
    };
    auto createRuntime = [&](const QString &root, const QString &sourceCommit,
                             const QString &coreLib) {
      QVERIFY(QDir().mkpath(root + "/program"));
      QVERIFY(QDir().mkpath(root + "/share"));
      QJsonArray files;
      const QStringList required{"program/fundamentalrc", "program/bootstraprc",
                                 "program/services.rdb", "program/types.rdb"};
      QStringList allFiles = required;
      if (!coreLib.isEmpty())
        allFiles.append(coreLib);
      for (const auto &rel : allFiles) {
        const QByteArray payload = ("synthetic " + rel).toUtf8();
        QVERIFY(writeFile(root + '/' + rel, payload));
        const auto digest =
            QCryptographicHash::hash(payload, QCryptographicHash::Sha256)
                .toHex();
        files.append(QJsonObject{{"path", rel},
                                 {"sha256", QString::fromLatin1(digest)}});
      }
      QVERIFY(writeFile(
          root + "/manifest.json",
          QJsonDocument(
              QJsonObject{{"schema", 1},
                          {"architecture", QSysInfo::currentCpuArchitecture()},
                          {"sourceCommit", sourceCommit},
                          {"files", files}})
              .toJson()));
    };

    // 1. Positive dual-build RuntimeConfig::validate() + RuntimeManifest::verify()
    const auto splitRoot = work.path() + "/dual-split-runtime";
    createRuntime(splitRoot, lm::RuntimeManifest::validatedBuild,
                  "program/libsofficeapp.so");
    lm::RuntimeConfig splitConfig;
    splitConfig.root = splitRoot;
    splitConfig.profile = work.path() + "/dual-split-profile";
    splitConfig.requireManifest = true;
    QVERIFY2(splitConfig.validate().isEmpty(),
             qPrintable(splitConfig.validate()));

    const auto mergedRoot = work.path() + "/dual-merged-runtime";
    createRuntime(mergedRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    lm::RuntimeConfig mergedConfig;
    mergedConfig.root = mergedRoot;
    mergedConfig.profile = work.path() + "/dual-merged-profile";
    mergedConfig.requireManifest = true;
    QVERIFY2(mergedConfig.validate().isEmpty(),
             qPrintable(mergedConfig.validate()));
    QVERIFY2(lm::RuntimeManifest::verify(mergedRoot, true).isEmpty(),
             qPrintable(lm::RuntimeManifest::verify(mergedRoot, true)));

    // 2. Negative RuntimeConfig::validate() missing both core libraries,
    // directory-named core libs, directory-named config files, file-named share,
    // and escaping/broken core-lib symlinks even with requireManifest=false.
    const auto incompleteRoot = work.path() + "/dual-incomplete-runtime";
    createRuntime(incompleteRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  QString());
    lm::RuntimeConfig incompleteConfig;
    incompleteConfig.root = incompleteRoot;
    incompleteConfig.profile = work.path() + "/dual-incomplete-profile";
    incompleteConfig.requireManifest = true;
    QVERIFY(incompleteConfig.validate().contains("Runtime incomplete:"));
    QVERIFY(lm::RuntimeManifest::verify(incompleteRoot, true)
                .contains("missing core LibreOffice library"));

    for (const auto *fakeCoreDir :
         {"program/libmergedlo.so", "program/libsofficeapp.so"}) {
      const auto dirCoreRoot =
          work.path() + QString("/dual-dir-core-") +
          QFileInfo(QString::fromLatin1(fakeCoreDir)).fileName();
      createRuntime(dirCoreRoot, lm::RuntimeManifest::validatedReleaseBuild,
                    QString());
      QVERIFY(QDir().mkpath(dirCoreRoot + '/' + fakeCoreDir));
      lm::RuntimeConfig cfg;
      cfg.root = dirCoreRoot;
      cfg.profile = dirCoreRoot + "-profile";
      cfg.requireManifest = true;
      QVERIFY(cfg.validate().contains("Runtime incomplete:"));
      cfg.requireManifest = false;
      QVERIFY(cfg.validate().contains("Runtime incomplete:"));
      QVERIFY(lm::RuntimeManifest::verify(dirCoreRoot, true)
                  .contains("missing core LibreOffice library"));
    }

    const auto badRcRoot = work.path() + "/dual-dir-fundamentalrc";
    createRuntime(badRcRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(QFile::remove(badRcRoot + "/program/fundamentalrc"));
    QVERIFY(QDir().mkpath(badRcRoot + "/program/fundamentalrc"));
    lm::RuntimeConfig badRcConfig;
    badRcConfig.root = badRcRoot;
    badRcConfig.profile = badRcRoot + "-profile";
    badRcConfig.requireManifest = false;
    QVERIFY(badRcConfig.validate().contains("Runtime incomplete: program/fundamentalrc"));

    const auto fileShareRoot = work.path() + "/dual-file-share";
    createRuntime(fileShareRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(QDir(fileShareRoot + "/share").removeRecursively());
    QVERIFY(writeFile(fileShareRoot + "/share", "not a directory"));
    lm::RuntimeConfig fileShareConfig;
    fileShareConfig.root = fileShareRoot;
    fileShareConfig.profile = fileShareRoot + "-profile";
    fileShareConfig.requireManifest = false;
    QVERIFY(fileShareConfig.validate().contains("Runtime incomplete: share"));

#ifdef Q_OS_UNIX
    const auto outsideLib = work.path() + "/outside-libmergedlo.so";
    QVERIFY(writeFile(outsideLib, "outside core lib"));
    const auto escapingCoreRoot = work.path() + "/dual-escaping-core";
    createRuntime(escapingCoreRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  QString());
    QVERIFY(QFile::link(outsideLib, escapingCoreRoot + "/program/libmergedlo.so"));
    lm::RuntimeConfig escapingCoreConfig;
    escapingCoreConfig.root = escapingCoreRoot;
    escapingCoreConfig.profile = escapingCoreRoot + "-profile";
    escapingCoreConfig.requireManifest = false;
    QVERIFY(escapingCoreConfig.validate().contains("Runtime incomplete:"));

    const auto symlinkShareRoot = work.path() + "/dual-symlink-share";
    const auto outsideShare = work.path() + "/outside-share";
    QVERIFY(QDir().mkpath(outsideShare));
    createRuntime(symlinkShareRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(QDir(symlinkShareRoot + "/share").removeRecursively());
    QVERIFY(QFile::link(outsideShare, symlinkShareRoot + "/share"));
    lm::RuntimeConfig symlinkShareConfig;
    symlinkShareConfig.root = symlinkShareRoot;
    symlinkShareConfig.profile = symlinkShareRoot + "-profile";
    symlinkShareConfig.requireManifest = false;
    QVERIFY(symlinkShareConfig.validate().contains("Runtime incomplete: share"));

    // Dual-core shadowing regressions (B1.8a/b/c and mirror cases): an invalid
    // sibling core-lib path must fail closed even when the other core library
    // is a valid manifested regular file.
    for (const auto &pair : QList<QPair<QString, QString>>{
             {"program/libmergedlo.so", "program/libsofficeapp.so"},
             {"program/libsofficeapp.so", "program/libmergedlo.so"}}) {
      const auto &validLib = pair.first;
      const auto &shadowLib = pair.second;
      const auto tag = QFileInfo(shadowLib).fileName();
      const auto commit = validLib.endsWith("libmergedlo.so")
                              ? lm::RuntimeManifest::validatedReleaseBuild
                              : lm::RuntimeManifest::validatedBuild;

      // Empty directory at sibling core-lib path (B1.8a & mirror).
      const auto shadowDirRoot = work.path() + "/dual-shadow-dir-" + tag;
      createRuntime(shadowDirRoot, commit, validLib);
      QVERIFY(QDir().mkpath(shadowDirRoot + '/' + shadowLib));
      lm::RuntimeConfig shadowDirCfg;
      shadowDirCfg.root = shadowDirRoot;
      shadowDirCfg.profile = shadowDirRoot + "-profile";
      shadowDirCfg.requireManifest = true;
      QVERIFY(shadowDirCfg.validate().contains("Runtime incomplete: " + shadowLib));
      shadowDirCfg.requireManifest = false;
      QVERIFY(shadowDirCfg.validate().contains("Runtime incomplete: " + shadowLib));
      QVERIFY(lm::RuntimeManifest::verify(shadowDirRoot, true)
                  .contains("Runtime incomplete: " + shadowLib));

      // Escaping symlink at sibling core-lib path (B1.8b/c).
      const auto shadowEscRoot = work.path() + "/dual-shadow-esc-" + tag;
      createRuntime(shadowEscRoot, commit, validLib);
      QVERIFY(QFile::link(outsideLib, shadowEscRoot + '/' + shadowLib));
      lm::RuntimeConfig shadowEscCfg;
      shadowEscCfg.root = shadowEscRoot;
      shadowEscCfg.profile = shadowEscRoot + "-profile";
      shadowEscCfg.requireManifest = false;
      QVERIFY(shadowEscCfg.validate().contains("Runtime incomplete: " + shadowLib));
      shadowEscCfg.requireManifest = true;
      QVERIFY(shadowEscCfg.validate().contains("Runtime incomplete: " + shadowLib));
      QVERIFY(lm::RuntimeManifest::verify(shadowEscRoot, true)
                  .contains("Runtime incomplete: " + shadowLib));
    }

    // Broken symlink and FIFO at sibling core-lib path.
    const auto shadowBrokenRoot = work.path() + "/dual-shadow-broken-soffice";
    createRuntime(shadowBrokenRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(QFile::link("missing-target.so",
                        shadowBrokenRoot + "/program/libsofficeapp.so"));
    lm::RuntimeConfig shadowBrokenCfg;
    shadowBrokenCfg.root = shadowBrokenRoot;
    shadowBrokenCfg.profile = shadowBrokenRoot + "-profile";
    shadowBrokenCfg.requireManifest = false;
    QVERIFY(shadowBrokenCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    shadowBrokenCfg.requireManifest = true;
    QVERIFY(shadowBrokenCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    QVERIFY(lm::RuntimeManifest::verify(shadowBrokenRoot, true)
                .contains("Runtime incomplete: program/libsofficeapp.so"));

    const auto shadowFifoRoot = work.path() + "/dual-shadow-fifo-soffice";
    createRuntime(shadowFifoRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    const auto shadowFifoPath = shadowFifoRoot + "/program/libsofficeapp.so";
    QCOMPARE(::mkfifo(shadowFifoPath.toLocal8Bit().constData(), 0600), 0);
    lm::RuntimeConfig shadowFifoCfg;
    shadowFifoCfg.root = shadowFifoRoot;
    shadowFifoCfg.profile = shadowFifoRoot + "-profile";
    shadowFifoCfg.requireManifest = false;
    QVERIFY(shadowFifoCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    shadowFifoCfg.requireManifest = true;
    QVERIFY(shadowFifoCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    QVERIFY(lm::RuntimeManifest::verify(shadowFifoRoot, true)
                .contains("Runtime incomplete: program/libsofficeapp.so"));

    // Symlinked runtime root with real program/ and regular core lib + manifest
    // must remain accepted (leaf isSymLink() checks only the file itself).
    const auto symlinkedRootLink = work.path() + "/dual-symlinked-merged-root";
    std::filesystem::create_symlink(mergedRoot.toStdString(),
                                    symlinkedRootLink.toStdString());
    lm::RuntimeConfig symlinkedRootCfg;
    symlinkedRootCfg.root = symlinkedRootLink;
    symlinkedRootCfg.profile = work.path() + "/dual-symlinked-merged-profile";
    symlinkedRootCfg.requireManifest = true;
    QVERIFY2(symlinkedRootCfg.validate().isEmpty(),
             qPrintable(symlinkedRootCfg.validate()));
    QVERIFY2(lm::RuntimeManifest::verify(symlinkedRootLink, true).isEmpty(),
             qPrintable(lm::RuntimeManifest::verify(symlinkedRootLink, true)));

    // Manifested internal core-library symlinks must fail closed across
    // RuntimeConfig::validate(req=true/false) and RuntimeManifest::verify()
    // (both cold and warm cache) so unaudited ELFs in share/ cannot be loaded.
    auto appendManifestEntry = [&](const QString &rtRoot, const QString &rel,
                                   const QByteArray &payload) {
      QFile mf(rtRoot + "/manifest.json");
      QVERIFY(mf.open(QIODevice::ReadOnly));
      auto doc = QJsonDocument::fromJson(mf.readAll()).object();
      mf.close();
      auto files = doc.value("files").toArray();
      const auto digest =
          QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
      files.append(QJsonObject{{"path", rel},
                               {"sha256", QString::fromLatin1(digest)}});
      doc.insert("files", files);
      QVERIFY(writeFile(rtRoot + "/manifest.json", QJsonDocument(doc).toJson()));
    };

    const QByteArray evilPayload("synthetic share evil library");
    // (a) Dual-core: valid libmergedlo.so + manifested libsofficeapp.so -> ../share/evil.so
    const auto intCoreDualRoot = work.path() + "/dual-internal-core-sym-dual";
    createRuntime(intCoreDualRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(writeFile(intCoreDualRoot + "/share/evil.so", evilPayload));
    std::filesystem::create_symlink(
        "../share/evil.so",
        (intCoreDualRoot + "/program/libsofficeapp.so").toStdString());
    appendManifestEntry(intCoreDualRoot, "share/evil.so", evilPayload);
    appendManifestEntry(intCoreDualRoot, "program/libsofficeapp.so",
                        evilPayload);
    lm::RuntimeConfig intCoreDualCfg;
    intCoreDualCfg.root = intCoreDualRoot;
    intCoreDualCfg.profile = intCoreDualRoot + "-profile";
    intCoreDualCfg.requireManifest = true;
    QVERIFY(intCoreDualCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    intCoreDualCfg.requireManifest = false;
    QVERIFY(intCoreDualCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    QVERIFY(lm::RuntimeManifest::verify(intCoreDualRoot, true)
                .contains("Runtime incomplete: program/libsofficeapp.so"));

    // (b) Single-core: manifested program/libmergedlo.so -> ../share/evil.so
    const auto intCoreSingleRoot =
        work.path() + "/dual-internal-core-sym-single";
    createRuntime(intCoreSingleRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  QString());
    QVERIFY(writeFile(intCoreSingleRoot + "/share/evil.so", evilPayload));
    std::filesystem::create_symlink(
        "../share/evil.so",
        (intCoreSingleRoot + "/program/libmergedlo.so").toStdString());
    appendManifestEntry(intCoreSingleRoot, "share/evil.so", evilPayload);
    appendManifestEntry(intCoreSingleRoot, "program/libmergedlo.so",
                        evilPayload);
    lm::RuntimeConfig intCoreSingleCfg;
    intCoreSingleCfg.root = intCoreSingleRoot;
    intCoreSingleCfg.profile = intCoreSingleRoot + "-profile";
    intCoreSingleCfg.requireManifest = true;
    QVERIFY(intCoreSingleCfg.validate().contains(
        "Runtime incomplete: program/libmergedlo.so"));
    intCoreSingleCfg.requireManifest = false;
    QVERIFY(intCoreSingleCfg.validate().contains(
        "Runtime incomplete: program/libmergedlo.so"));
    QVERIFY(lm::RuntimeManifest::verify(intCoreSingleRoot, true)
                .contains("Runtime incomplete: program/libmergedlo.so"));

    // (c) Sibling non-ELF symlink: manifested program/libsofficeapp.so -> fundamentalrc
    const auto intCoreSiblingRoot =
        work.path() + "/dual-internal-core-sym-fundamentalrc";
    createRuntime(intCoreSiblingRoot,
                  lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    std::filesystem::create_symlink(
        "fundamentalrc",
        (intCoreSiblingRoot + "/program/libsofficeapp.so").toStdString());
    appendManifestEntry(intCoreSiblingRoot, "program/libsofficeapp.so",
                        QByteArray("synthetic program/fundamentalrc"));
    lm::RuntimeConfig intCoreSiblingCfg;
    intCoreSiblingCfg.root = intCoreSiblingRoot;
    intCoreSiblingCfg.profile = intCoreSiblingRoot + "-profile";
    intCoreSiblingCfg.requireManifest = true;
    QVERIFY(intCoreSiblingCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    intCoreSiblingCfg.requireManifest = false;
    QVERIFY(intCoreSiblingCfg.validate().contains(
        "Runtime incomplete: program/libsofficeapp.so"));
    QVERIFY(lm::RuntimeManifest::verify(intCoreSiblingRoot, true)
                .contains("Runtime incomplete: program/libsofficeapp.so"));

    // (d) Warm-cache invalidation when a core library is swapped to an internal symlink
    const auto warmCoreSymRoot = work.path() + "/dual-warm-cache-core-sym";
    createRuntime(warmCoreSymRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    QVERIFY(writeFile(warmCoreSymRoot + "/share/evil.so", evilPayload));
    appendManifestEntry(warmCoreSymRoot, "share/evil.so", evilPayload);
    QVERIFY2(lm::RuntimeManifest::verify(warmCoreSymRoot, true).isEmpty(),
             qPrintable(lm::RuntimeManifest::verify(warmCoreSymRoot, true)));
    QVERIFY2(lm::RuntimeManifest::verify(warmCoreSymRoot, true).isEmpty(),
             qPrintable(lm::RuntimeManifest::verify(warmCoreSymRoot, true)));
    std::filesystem::create_symlink(
        "../share/evil.so",
        (warmCoreSymRoot + "/program/libsofficeapp.so").toStdString());
    QVERIFY(lm::RuntimeManifest::verify(warmCoreSymRoot, true)
                .contains("Runtime incomplete: program/libsofficeapp.so"));
    QVERIFY(QFile::remove(warmCoreSymRoot + "/program/libsofficeapp.so"));
    QVERIFY(QFile::remove(warmCoreSymRoot + "/program/libmergedlo.so"));
    std::filesystem::create_symlink(
        "../share/evil.so",
        (warmCoreSymRoot + "/program/libmergedlo.so").toStdString());
    QVERIFY(lm::RuntimeManifest::verify(warmCoreSymRoot, true)
                .contains("Runtime incomplete: program/libmergedlo.so"));

    // (e) Symlinked root manifest.json (escaping, internal, broken) must fail closed
    const auto symManifestRoot = work.path() + "/dual-symlink-manifest";
    createRuntime(symManifestRoot, lm::RuntimeManifest::validatedReleaseBuild,
                  "program/libmergedlo.so");
    const auto outsideManifest = work.path() + "/outside-manifest.json";
    QVERIFY(QFile::copy(symManifestRoot + "/manifest.json", outsideManifest));
    QVERIFY(QFile::remove(symManifestRoot + "/manifest.json"));
    std::filesystem::create_symlink(
        outsideManifest.toStdString(),
        (symManifestRoot + "/manifest.json").toStdString());
    QVERIFY(lm::RuntimeManifest::verify(symManifestRoot, true)
                .contains("Runtime manifest cannot be a symlink"));
    QVERIFY(lm::RuntimeManifest::verify(symManifestRoot, false)
                .contains("Runtime manifest cannot be a symlink"));
    QVERIFY(QFile::remove(symManifestRoot + "/manifest.json"));
    QVERIFY(QFile::copy(outsideManifest,
                        symManifestRoot + "/share/copied-manifest.json"));
    std::filesystem::create_symlink(
        "share/copied-manifest.json",
        (symManifestRoot + "/manifest.json").toStdString());
    QVERIFY(lm::RuntimeManifest::verify(symManifestRoot, true)
                .contains("Runtime manifest cannot be a symlink"));
    QVERIFY(QFile::remove(symManifestRoot + "/manifest.json"));
    std::filesystem::create_symlink(
        "missing-manifest.json",
        (symManifestRoot + "/manifest.json").toStdString());
    QVERIFY(lm::RuntimeManifest::verify(symManifestRoot, false)
                .contains("Runtime manifest cannot be a symlink"));
#endif

    // 3. Negative RuntimeManifest::verify() wrong sourceCommit, hidden file, tampered content
    const auto wrongCommitRoot = work.path() + "/dual-wrong-commit";
    createRuntime(wrongCommitRoot, QString(40, QLatin1Char('0')),
                  "program/libmergedlo.so");
    QVERIFY(lm::RuntimeManifest::verify(wrongCommitRoot, true)
                .contains("validated Core commit"));

    QVERIFY(writeFile(mergedRoot + "/.hidden-extra", "unlisted"));
    QVERIFY(lm::RuntimeManifest::verify(mergedRoot, true)
                .contains("Unmanifested"));
    QVERIFY(QFile::remove(mergedRoot + "/.hidden-extra"));

    QVERIFY(writeFile(mergedRoot + "/program/libmergedlo.so",
                      "tampered merged core library"));
    QVERIFY(lm::RuntimeManifest::verify(mergedRoot, true)
                .contains("SHA256 mismatch"));

    // 4. Positive & negative RuntimeManifest::validateVersion()
    QVERIFY(lm::RuntimeManifest::isValidatedBuild(
        lm::RuntimeManifest::validatedBuild));
    QVERIFY(lm::RuntimeManifest::isValidatedBuild(
        lm::RuntimeManifest::validatedReleaseBuild));
    QVERIFY(!lm::RuntimeManifest::isValidatedBuild(QString(40, QLatin1Char('0'))));
    const auto stock = lm::RuntimeManifest::validateVersion(
        R"({"ProductVersion":"26.8","ProductExtension":".3.1","BuildId":"861effc5289d539f15c4c18d1ba8579ffd78728b"})");
#ifdef LM_STOCK_LOK26
    QVERIFY(stock.isEmpty());
    // A real typed request must return a bounded rejection instead of
    // opening an invisible VCL dialog or timing out in the helper.
    QSignalSpy nativeCount(lm::test::SessionTestAccess::engine(*session),
                           &lm::LibreOfficeEngine::wordCountResult);
    QSignalSpy count(session.get(), &lm::DocumentSession::wordCountFinished);
    const auto beforeUndo = session->undoHistory();
    const auto beforeRedo = session->redoHistory();
    const auto beforeDirty = session->dirty();
    QVERIFY(session->requestWordCount(session->documentEpoch(),
                                      session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(count.size(), 1, 5000);
    QVERIFY(!count.first().at(4).toBool());
    QCOMPARE(nativeCount.size(), 1);
    QVERIFY(!nativeCount.first().at(4).toBool());
    QVERIFY(!nativeCount.first().at(5).toBool());
    QCOMPARE(nativeCount.first().at(6).toString(),
             QStringLiteral("Word Count is unavailable for this document context"));
    QCOMPARE(count.first().at(5).toString(),
             lm::DocumentSession::tr("Word Count could not be read safely; reopen before retrying"));
    QVERIFY(!session->wordCountAvailable());
    QVERIFY(!session->wordCountPending());
    QVERIFY(session->ready());
    QCOMPARE(session->dirty(), beforeDirty);
    QCOMPARE(session->undoHistory(), beforeUndo);
    QCOMPARE(session->redoHistory(), beforeRedo);
    QVERIFY(lm::RuntimeManifest::validateVersion(
        R"({"ProductVersion":"26.8","ProductExtension":".3.2","BuildId":"861effc5289d539f15c4c18d1ba8579ffd78728b"})")
        .contains("LOK ABI incompatible"));
    QVERIFY(lm::RuntimeManifest::validateVersion(
        R"({"ProductVersion":"25.8","BuildId":"f48bd21eb74b0791477f054da186b072e103d642"})")
        .contains("LOK ABI incompatible"));
    QVERIFY(lm::RuntimeManifest::validateVersion(
        R"({"ProductVersion":"25.8","BuildId":"8ca8d55c161d602844f5428fa4b58097424e324e"})")
        .contains("LOK ABI incompatible"));
    QVERIFY(!lm::RuntimeManifest::verifyStockInstallation(mergedRoot).isEmpty());
#else
    QVERIFY(stock.contains("LOK ABI incompatible"));
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductVersion":"25.8","BuildId":"f48bd21eb74b0791477f054da186b072e103d642"})")
                .isEmpty());
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductName":"LibreOffice","ProductVersion":"25.8","ProductExtension":".3.2","BuildId":"8ca8d55c161d602844f5428fa4b58097424e324e"})")
                .isEmpty());
#endif
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductVersion":"25.8","BuildId":"0000000000000000000000000000000000000000"})")
                .contains("LOK ABI incompatible"));
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductVersion":"26.8","BuildId":"8ca8d55c161d602844f5428fa4b58097424e324e"})")
                .contains("LOK ABI incompatible"));
    QVERIFY(lm::RuntimeManifest::validateVersion("{}")
                .contains("LOK ABI incompatible"));

    // 5. Positive & negative RuntimeManifest::validateLoadedLibraryMaps()
    const auto mapsMergedRoot = work.path() + "/maps-merged-root";
    const auto mapsSplitRoot = work.path() + "/maps-split-root";
    const auto mapsForeignRoot = work.path() + "/maps-foreign-root";
    QVERIFY(QDir().mkpath(mapsMergedRoot + "/program"));
    QVERIFY(QDir().mkpath(mapsSplitRoot + "/program"));
    QVERIFY(QDir().mkpath(mapsForeignRoot + "/program"));
    const auto mergedLib = mapsMergedRoot + "/program/libmergedlo.so";
    const auto unoSalLib = mapsMergedRoot + "/program/libuno_sal.so.3";
    const auto splitLib = mapsSplitRoot + "/program/libsofficeapp.so";
    const auto vclSvpLib = mapsSplitRoot + "/program/libvclplug_svplo.so";
    const auto foreignMerged = mapsForeignRoot + "/program/libmergedlo.so";
    const auto foreignUnoSal = mapsForeignRoot + "/program/libuno_sal.so.3";
    QVERIFY(writeFile(mergedLib, "merged"));
    QVERIFY(writeFile(unoSalLib, "sal"));
    QVERIFY(writeFile(splitLib, "split"));
    QVERIFY(writeFile(vclSvpLib, "svp"));
    QVERIFY(writeFile(foreignMerged, "foreign merged"));
    QVERIFY(writeFile(foreignUnoSal, "foreign sal"));

    auto makeMapLine = [](const QString &path) {
      return QByteArray("7f0000000000-7f0000001000 r-xp 00000000 08:01 12345 ") +
             path.toUtf8() + '\n';
    };

    QStringList mappedPaths;
    const auto mergedMaps = makeMapLine("/lib/x86_64-linux-gnu/libc.so.6") +
                            makeMapLine(mergedLib) + makeMapLine(unoSalLib);
    QVERIFY2(lm::RuntimeManifest::validateLoadedLibraryMaps(
                 mapsMergedRoot, mergedMaps, &mappedPaths)
                 .isEmpty(),
             qPrintable(lm::RuntimeManifest::validateLoadedLibraryMaps(
                 mapsMergedRoot, mergedMaps)));
    QCOMPARE(mappedPaths.size(), 2);

    mappedPaths.clear();
    const auto splitMaps = makeMapLine(splitLib) + makeMapLine(vclSvpLib);
    QVERIFY2(lm::RuntimeManifest::validateLoadedLibraryMaps(
                 mapsSplitRoot, splitMaps, &mappedPaths)
                 .isEmpty(),
             qPrintable(lm::RuntimeManifest::validateLoadedLibraryMaps(
                 mapsSplitRoot, splitMaps)));
    QCOMPARE(mappedPaths.size(), 2);

    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                mapsMergedRoot, makeMapLine(mergedLib) + makeMapLine(foreignMerged))
                .contains("Mixed LibreOffice internal library"));
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                mapsMergedRoot, makeMapLine(mergedLib) + makeMapLine(foreignUnoSal))
                .contains("Mixed LibreOffice internal library"));
    const auto fileProgramRoot = work.path() + "/maps-file-program-root";
    QVERIFY(QDir().mkpath(fileProgramRoot));
    QVERIFY(writeFile(fileProgramRoot + "/program", "regular file not dir"));
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                fileProgramRoot, makeMapLine(foreignMerged))
                .contains("Runtime program directory is missing"));
#ifdef Q_OS_UNIX
    const auto symlinkEscapeRoot = work.path() + "/maps-symlink-root";
    QVERIFY(QDir().mkpath(symlinkEscapeRoot + "/program"));
    const auto escapedLink = symlinkEscapeRoot + "/program/libmergedlo.so";
    QVERIFY(QFile::link(foreignMerged, escapedLink));
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                symlinkEscapeRoot, makeMapLine(escapedLink))
                .contains("Mixed LibreOffice internal library"));

    const auto symlinkProgramRoot = work.path() + "/maps-symlink-program-root";
    QVERIFY(QDir().mkpath(symlinkProgramRoot));
    QVERIFY(QFile::link(mapsForeignRoot + "/program",
                        symlinkProgramRoot + "/program"));
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                symlinkProgramRoot, makeMapLine(foreignMerged))
                .contains("Runtime program directory is missing"));
#endif
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                mapsMergedRoot, makeMapLine("/lib/x86_64-linux-gnu/libc.so.6"))
                .contains("No LibreOffice library mapping found"));
    QVERIFY(lm::RuntimeManifest::validateLoadedLibraryMaps(
                work.path() + "/nonexistent-runtime-root", mergedMaps)
                .contains("Runtime program directory is missing"));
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
    if (!session->dirty()) {
      session->paste("Unsaved crash safety 中文");
      QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    }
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
