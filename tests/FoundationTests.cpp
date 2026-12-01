#include "document/DocumentSession.h"
#include "commands/CommandRegistry.h"
#include "document/ModernDocumentView.h"
#include "engine/RuntimeManifest.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QProcess>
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
class PdfViewerCapture : public QObject {
  Q_OBJECT
public:
  QList<QUrl> urls;
  Q_INVOKABLE void capture(const QUrl &url) { urls.append(url); }
};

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

#ifdef Q_OS_UNIX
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
    qInfo("Helper crash/restart path NOT RUN: requires Unix");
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
  void saveCopyIdentityAndFailure() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = work.path() + "/save-copy source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/save-copy-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *copyAction = commands.get("file.saveCopy");
    auto *undoAction = commands.get("edit.undo");
    auto *redoAction = commands.get("edit.redo");
    QVERIFY(copyAction && undoAction && redoAction && !copyAction->enabled);
    QSignalSpy copied(&owned, &lm::DocumentSession::savedCopy);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy selection(&owned, &lm::DocumentSession::selectionReady);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy chooserRequests(&commands,
                               &lm::CommandRegistry::saveCopyRequested);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    const auto selectAll = [&] {
      const auto from = selection.size();
      owned.command(".uno:SelectAll");
      owned.requestSelection();
      QTRY_COMPARE_WITH_TIMEOUT(selection.size(), from + 1, 10000);
    };

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto epoch = owned.documentEpoch();
    const auto url = owned.documentUrl();
    const auto title = owned.title();
    QVERIFY(copyAction->enabled);
    QVERIFY(commands.trigger("file.saveCopy"));
    QCOMPARE(chooserRequests.size(), 1);
    QCOMPARE(copied.size(), 0); // The Classic entry only requests the picker.
    const auto rawResults = results.size();
    owned.command(".uno:SaveACopy");
    QCOMPARE(results.size(), rawResults);
    QCOMPARE(copied.size(), 0);
    QVERIFY(!owned.copyPending() && !owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QVERIFY(owned.error().contains("typed Save a Copy API"));

    const auto invalidDirectory = work.path() + "/directory.odt";
    QVERIFY(QDir().mkpath(invalidDirectory));
    const auto staleTarget = work.path() + "/stale copy.odt";
    QList<QPair<QUrl, quint64>> invalid{
        {{}, epoch},
        {QUrl("https://example.invalid/copy.odt"), epoch},
        {QUrl::fromLocalFile(QStringLiteral("relative-copy.odt")), epoch},
        {QUrl::fromLocalFile(work.path() + "/wrong.docx"), epoch},
        {QUrl::fromLocalFile(invalidDirectory), epoch},
        {QUrl::fromLocalFile(staleTarget), epoch - 1},
    };
#ifdef Q_OS_UNIX
    const auto fifoTarget = work.path() + "/save-copy fifo.odt";
    QCOMPARE(::mkfifo(QFile::encodeName(fifoTarget).constData(), 0600), 0);
    invalid.append({QUrl::fromLocalFile(fifoTarget), epoch});
#endif
    for (const auto &[target, expectedEpoch] : invalid) {
      const auto n = copied.size();
      owned.saveCopy(target, expectedEpoch);
      QCOMPARE(copied.size(), n + 1);
      QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
      QCOMPARE(copied.last()[1].toUrl(), target);
      QCOMPARE(owned.documentUrl(), url);
      QCOMPARE(owned.title(), title);
      QVERIFY(!owned.dirty());
      QCOMPARE(bytes(source), original);
    }
    QVERIFY(!QFile::exists(staleTarget));
    const auto wrongCopy = work.path() + "/wrong-format copy.docx";
    const auto matchingButUnsupported = work.path() + "/wrong-format copy.rtf";
    for (const auto &[path, format] :
         {qMakePair(wrongCopy, QStringLiteral("odt")),
          qMakePair(matchingButUnsupported, QStringLiteral("rtf"))}) {
      const auto before = copied.size();
      owned.saveCopyWithFormat(QUrl::fromLocalFile(path), format, epoch);
      QCOMPARE(copied.size(), before + 1);
      QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
      QVERIFY(!QFile::exists(path));
      QCOMPARE(bytes(source), original);
    }

    QVERIFY(QDir().mkpath(work.path() + "/save-copy-alias"));
    QStringList aliases{
        source,
        work.path() + "/save-copy-alias/../save-copy source 中文.odt"};
#ifdef Q_OS_UNIX
    const auto symlink = work.path() + "/save-copy symbolic.odt";
    QVERIFY(QFile::link(source, symlink));
    const auto hardlink = work.path() + "/save-copy hard.odt";
    std::error_code linkError;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(hardlink).constData()),
        linkError);
    QVERIFY2(!linkError,
             qPrintable(QString::fromStdString(linkError.message())));
    aliases << symlink << hardlink;
    const auto unrelated = work.path() + "/save-copy symlink destination.odt";
    QVERIFY(QFile::copy(fixture, unrelated));
    const auto unrelatedBytes = bytes(unrelated);
    const auto unrelatedSymlink =
        work.path() + "/save-copy unrelated symbolic.odt";
    QVERIFY(QFile::link(unrelated, unrelatedSymlink));
    QVERIFY(QFileInfo(unrelatedSymlink).isSymLink());
    const auto beforeSymlinkReceipt = copied.size();
    owned.saveCopy(QUrl::fromLocalFile(unrelatedSymlink), epoch);
    QCOMPARE(copied.size(), beforeSymlinkReceipt + 1);
    QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(bytes(unrelated), unrelatedBytes);
#else
    qInfo("Save a Copy symlink/hardlink aliases NOT RUN: requires Unix");
#endif
    for (const auto &alias : aliases) {
      const auto n = copied.size();
      owned.saveCopy(QUrl::fromLocalFile(alias), epoch);
      QCOMPARE(copied.size(), n + 1);
      QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
      QCOMPARE(owned.documentUrl(), url);
      QCOMPARE(owned.title(), title);
      QVERIFY(!owned.dirty());
      QCOMPARE(bytes(source), original);
      QCOMPARE(bytes(alias), original);
    }

    const QString marker = QStringLiteral("LM_SAVE_COPY_MARKER_7D31 中文");
    selectAll();
    owned.paste(marker);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(undoAction->stateObserved && undoAction->enabled,
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(redoAction->stateObserved && !redoAction->enabled,
                             10000);
    const auto undoState = undoAction->value;
    const auto redoState = redoAction->value;
    QCOMPARE(bytes(source), original);

    const auto missingParent = work.path() + "/missing-save-copy-parent";
    QVERIFY(!QFileInfo::exists(missingParent));
    auto n = copied.size();
    owned.saveCopy(QUrl::fromLocalFile(missingParent + "/fail.odt"),
                   epoch);
    QVERIFY(owned.copyPending());
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QCOMPARE(bytes(source), original);
    QCOMPARE(saved.size(), 0);

    // An already existing, unrelated ODT is a caller-confirmed overwrite.
    // The API must store the dirty snapshot without taking ownership.
    const auto copy = work.path() + "/existing unrelated copy 中文.odt";
    QVERIFY(QFile::copy(fixture, copy));
    const auto oldCopy = bytes(copy);
    const auto ignoredReentry = work.path() + "/ignored reentry.odt";
    n = copied.size();
    owned.saveCopy(QUrl::fromLocalFile(copy), epoch);
    QVERIFY(owned.copyPending());
    owned.saveCopy(QUrl::fromLocalFile(ignoredReentry), epoch);
    QCOMPARE(copied.size(), n); // Reentry cannot replace the active receipt.
    QVERIFY(!QFile::exists(ignoredReentry));
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(copy));
    QVERIFY(bytes(copy) != oldCopy);
    const auto copiedSnapshot = bytes(copy);
    QVERIFY(!copiedSnapshot.isEmpty());
    QCOMPARE(bytes(source), original);
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(undoAction->value, undoState);
    QCOMPARE(redoAction->value, redoState);
    QVERIFY(undoAction->enabled && !redoAction->enabled);
    QTRY_VERIFY(copyAction->enabled);

    const auto wordCopy = work.path() + "/Word copy 中文.DOCX";
    n = copied.size();
    owned.saveCopyWithFormat(QUrl::fromLocalFile(wordCopy), "docx", epoch);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(wordCopy));
    const auto wordSnapshot = bytes(wordCopy);
    QVERIFY(wordSnapshot.startsWith("PK"));
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QCOMPARE(owned.documentEpoch(), epoch);
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QCOMPARE(undoAction->value, undoState);
    QCOMPARE(redoAction->value, redoState);
    QVERIFY(undoAction->enabled && !redoAction->enabled);
    QCOMPARE(bytes(source), original);
    QCOMPARE(saved.size(), 0);

    // A second session proves the produced package is independently openable
    // and contains the current unsaved snapshot.
    auto readerConfig = lm::RuntimeConfig::discover();
    readerConfig.profile = work.path() + "/save-copy-reader-profile";
    lm::DocumentSession reader(readerConfig);
    QSignalSpy readerSelection(&reader,
                               &lm::DocumentSession::selectionReady);
    reader.open(QUrl::fromLocalFile(copy));
    QTRY_VERIFY_WITH_TIMEOUT(reader.ready(), 20000);
    reader.command(".uno:SelectAll");
    reader.requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!readerSelection.isEmpty(), 10000);
    QCOMPARE(readerSelection.last()[0].toString(), marker);

    // Save a Copy must leave native Undo/Redo usable rather than resetting or
    // adding a history entry.
    auto from = results.size();
    QVERIFY(commands.trigger("edit.undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    selectAll();
    QVERIFY(selection.last()[0].toString() != marker);
    QTRY_VERIFY_WITH_TIMEOUT(redoAction->enabled, 10000);
    from = results.size();
    QVERIFY(commands.trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    selectAll();
    QCOMPARE(selection.last()[0].toString(), marker);
    QTRY_VERIFY_WITH_TIMEOUT(undoAction->enabled && !redoAction->enabled,
                             10000);

    // Collapse the Select All range at the document end before appending a
    // later edit. Only the ordinary Save may update the editable source.
    owned.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    owned.key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.cursorPosition() == marker.size() &&
                                 owned.anchorPosition() == marker.size(),
                             10000);
    owned.paste(QStringLiteral(" Later edit"));
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                              marker + QStringLiteral(" Later edit"), 10000);
    QCOMPARE(bytes(source), original);
    n = saved.size();
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QVERIFY(bytes(source) != original);
    QCOMPARE(bytes(copy), copiedSnapshot);
    QCOMPARE(bytes(wordCopy), wordSnapshot);

    // The official command is available for a readonly Writer document too;
    // storing a copy must not unlock, dirty, or retarget that document.
    const auto readonly = QFileInfo(fixture).dir().filePath(
        "readonly formatting.odt");
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !owned.dirty());
    const auto readonlyEpoch = owned.documentEpoch();
    const auto readonlyUrl = owned.documentUrl();
    const auto readonlyTitle = owned.title();
    QTRY_VERIFY(copyAction->enabled);
    const auto readonlyCopy = work.path() + "/readonly saved copy.odt";
    n = copied.size();
    owned.saveCopy(QUrl::fromLocalFile(readonlyCopy), readonlyEpoch);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(copied.last()[0].toBool() && QFile::exists(readonlyCopy));
    QVERIFY(owned.readOnly() && !owned.dirty() && !owned.copyPending());
    QCOMPARE(owned.documentUrl(), readonlyUrl);
    QCOMPARE(owned.title(), readonlyTitle);
    QCOMPARE(bytes(readonly), readonlyBytes);

    const auto readonlyWord = work.path() + "/readonly Word copy.docx";
    n = copied.size();
    owned.saveCopyWithFormat(QUrl::fromLocalFile(readonlyWord), "docx",
                             readonlyEpoch);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(copied.last()[0].toBool() && QFile::exists(readonlyWord));
    QVERIFY(owned.readOnly() && !owned.dirty() && !owned.copyPending());
    QCOMPARE(owned.documentUrl(), readonlyUrl);
    QCOMPARE(owned.title(), readonlyTitle);
    QCOMPARE(owned.documentEpoch(), readonlyEpoch);
    QCOMPARE(bytes(readonly), readonlyBytes);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_save_copy.py"),
                  copy, source, readonly, readonlyCopy, wordCopy, readonlyWord});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Core's storeToURL cannot be cancelled once queued. Document replacement,
    // close, stop, and New must therefore leave both identity and receipt
    // ownership intact until the copy finishes, even with discard requested.
    const auto interrupted = QUrl::fromLocalFile(
        work.path() + "/interrupted save copy.odt");
    n = copied.size();
    owned.saveCopy(interrupted, readonlyEpoch);
    QVERIFY(owned.copyPending());
    owned.open(QUrl::fromLocalFile(source), true);
    owned.createWriter(true);
    owned.close(true);
    owned.stop(true);
    QCOMPARE(copied.size(), n);
    QVERIFY(owned.copyPending() && owned.ready() && owned.readOnly());
    QCOMPARE(owned.documentEpoch(), readonlyEpoch);
    QCOMPARE(owned.documentUrl(), readonlyUrl);
    QVERIFY(owned.error().contains("Wait for Save a Copy"));
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), n + 1, 10000);
    QVERIFY(copied.last()[0].toBool());
    QCOMPARE(copied.last()[1].toUrl(), interrupted);
    QVERIFY(QFile::exists(interrupted.toLocalFile()));
    QVERIFY(!owned.copyPending() && owned.ready() && owned.readOnly());
    QCOMPARE(owned.documentEpoch(), readonlyEpoch);
    QCOMPARE(owned.documentUrl(), readonlyUrl);

    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(source));
    QVERIFY(!owned.readOnly() && !owned.dirty() && !owned.copyPending());
    QCOMPARE(copied.size(), n + 1);

#ifdef Q_OS_UNIX
    // ENOENT from equivalent() is ambiguous when the editable source name has
    // disappeared but a surviving hard link still names the opened inode.
    // The frontend must fail closed instead of overwriting that alias.
    const auto vanishedSource = work.path() + "/vanished source.odt";
    const auto survivingAlias = work.path() + "/vanished hardlink.odt";
    QVERIFY(QFile::copy(fixture, vanishedSource));
    std::error_code vanishedLinkError;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(vanishedSource).constData()),
        std::filesystem::path(QFile::encodeName(survivingAlias).constData()),
        vanishedLinkError);
    QVERIFY2(!vanishedLinkError,
             qPrintable(QString::fromStdString(vanishedLinkError.message())));
    const auto survivingBytes = bytes(survivingAlias);
    owned.open(QUrl::fromLocalFile(vanishedSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto vanishedEpoch = owned.documentEpoch();
    QVERIFY(QFile::remove(vanishedSource));
    n = copied.size();
    owned.saveCopy(QUrl::fromLocalFile(survivingAlias), vanishedEpoch);
    QCOMPARE(copied.size(), n + 1);
    QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(bytes(survivingAlias), survivingBytes);
    QVERIFY(owned.error().contains("unverified file alias"));
#endif
  }
  void saveCopyTimeoutCrashAndRestart() {
#ifdef Q_OS_UNIX
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/save-copy-fault-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *copyAction = commands.get("file.saveCopy");
    QVERIFY(copyAction && !copyAction->enabled);
    const auto source = work.path() + "/save-copy fault source.odt";
    QVERIFY(QFile::copy(document, source));
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    owned.paste(QStringLiteral("Save Copy timeout unsaved 中文"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.surroundingText().contains("Save Copy timeout unsaved"),
        10000);
    QTRY_VERIFY(copyAction->enabled);
    const auto url = owned.documentUrl();
    QSignalSpy copied(&owned, &lm::DocumentSession::savedCopy);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);

    const auto timeoutPid = pid_t(owned.engineProcessId());
    QVERIFY(timeoutPid > 0 && ::kill(timeoutPid, SIGSTOP) == 0);
    const auto timeoutCleanup = qScopeGuard([&owned, timeoutPid] {
      if (owned.engineProcessId() == timeoutPid)
        ::kill(timeoutPid, SIGKILL);
    });
    const auto timeoutTarget =
        QUrl::fromLocalFile(work.path() + "/timeout copy.odt");
    owned.saveCopy(timeoutTarget, owned.documentEpoch());
    QVERIFY(owned.copyPending());
    QTRY_VERIFY(!copyAction->enabled);
    const auto textBeforeBlockedInput = owned.surroundingText();
    const auto cursorBeforeBlockedInput = owned.cursorPosition();
    const auto anchorBeforeBlockedInput = owned.anchorPosition();
    const auto resultsBeforeBlockedInput = results.size();
    const auto copiedBeforeBlockedInput = copied.size();
    owned.paste(QStringLiteral(" blocked paste"));
    owned.key(LOK_KEYEVENT_KEYINPUT, 'x', 'x');
    owned.key(LOK_KEYEVENT_KEYUP, 'x', 'x');
    owned.command(".uno:Undo");
    QTest::qWait(100);
    QCOMPARE(owned.surroundingText(), textBeforeBlockedInput);
    QCOMPARE(owned.cursorPosition(), cursorBeforeBlockedInput);
    QCOMPARE(owned.anchorPosition(), anchorBeforeBlockedInput);
    QCOMPARE(results.size(), resultsBeforeBlockedInput);
    QCOMPARE(copied.size(), copiedBeforeBlockedInput);
    QVERIFY(owned.copyPending() && owned.dirty() &&
            !owned.dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 1, 33000);
    QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(copied.last()[1].toUrl(), timeoutTarget);
    QVERIFY(!owned.ready() && owned.dirty() && owned.recoveryRequired());
    QCOMPARE(owned.lifecycle(), lm::DocumentSession::TimedOut);
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(saved.size(), 0);
    QVERIFY(owned.error().contains("unknown"));

    // A killed Core may leave a document lock whose stale-lock cleanup timing
    // is native/runtime-dependent. Recover to a fresh controlled identity;
    // never delete an ambiguous lock merely to force an editable reopen.
    const auto crashSource =
        work.path() + "/save-copy crash recovery source.odt";
    QVERIFY(QFile::copy(document, crashSource));
    const auto crashUrl = QUrl::fromLocalFile(crashSource);
    owned.open(crashUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    QVERIFY(owned.engineProcessId() > 0 &&
            owned.engineProcessId() != timeoutPid);
    QVERIFY(!owned.dirty() && !owned.recoveryRequired());
    // Opened means the document identity is ready; establish one native
    // selection/operation barrier before testing edits on the replacement
    // helper so the assertion cannot race its initial focus/context delivery.
    QSignalSpy restartedSelection(&owned,
                                  &lm::DocumentSession::selectionReady);
    owned.command(".uno:SelectAll");
    owned.requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!restartedSelection.isEmpty(), 10000);
    owned.paste(QStringLiteral("Save Copy crash unsaved"));
    QElapsedTimer restartedEdit;
    restartedEdit.start();
    while (restartedEdit.elapsed() < 10000 &&
           !(owned.dirty() && !owned.dirtyStateUnknown()))
      QTest::qWait(50);
    QVERIFY2(owned.dirty() && !owned.dirtyStateUnknown(),
             qPrintable(QStringLiteral(
                 "post-restart edit: ready=%1 dirty=%2 unknown=%3 "
                 "recovery=%4 readonly=%5 lifecycle=%6 error=%7")
                            .arg(owned.ready())
                            .arg(owned.dirty())
                            .arg(owned.dirtyStateUnknown())
                            .arg(owned.recoveryRequired())
                            .arg(owned.readOnly())
                            .arg(owned.lifecycle())
                            .arg(owned.error())));
    const auto crashPid = pid_t(owned.engineProcessId());
    QVERIFY(crashPid > 0 && crashPid != timeoutPid &&
            ::kill(crashPid, SIGSTOP) == 0);
    const auto crashCleanup = qScopeGuard([&owned, crashPid] {
      if (owned.engineProcessId() == crashPid)
        ::kill(crashPid, SIGKILL);
    });
    const auto crashTarget =
        QUrl::fromLocalFile(work.path() + "/crash copy.odt");
    owned.saveCopy(crashTarget, owned.documentEpoch());
    QVERIFY(owned.copyPending());
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 2, 10000);
    QVERIFY(!copied.last()[0].toBool() && !owned.copyPending());
    QCOMPARE(copied.last()[1].toUrl(), crashTarget);
    QVERIFY(!owned.ready() && owned.dirty() && owned.recoveryRequired());
    QCOMPARE(owned.lifecycle(), lm::DocumentSession::Crashed);
    QCOMPARE(saved.size(), 0);
    QTest::qWait(100); // Drain duplicate QProcess error/finished notifications.
    QVERIFY(owned.error().contains("Save a Copy output file state is unknown"));

    const auto postCrashSource =
        work.path() + "/save-copy post-crash recovery source.odt";
    QVERIFY(QFile::copy(document, postCrashSource));
    const auto postCrashUrl = QUrl::fromLocalFile(postCrashSource);
    owned.open(postCrashUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.engineProcessId() > 0 &&
            owned.engineProcessId() != crashPid);
    QVERIFY(!owned.dirty() && !owned.recoveryRequired() &&
            !owned.copyPending() && !owned.readOnly());
    QCOMPARE(owned.documentUrl(), postCrashUrl);
    QCOMPARE(copied.size(), 2);
#else
    QSKIP("Actual helper timeout/crash/restart path requires Unix");
#endif
  }
  void saveCopyNativeBypassProtection() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = work.path() + "/native save-copy source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/native-save-copy-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy copied(&native, &lm::LibreOfficeEngine::savedCopy);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    constexpr quint64 epoch = 211;
    native.open(source, epoch);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);

    native.command(".uno:SaveACopy", {}, 301);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), epoch);
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(301));
    QVERIFY(unchanged.last()[2].toString().contains("typed Save a Copy API"));
    QVERIFY(copied.isEmpty());
    QCOMPARE(bytes(source), original);

    const auto unsupported = work.path() + "/native save-copy wrong.rtf";
    native.saveCopy(unsupported, epoch, 304, "rtf");
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 1, 10000);
    QVERIFY(!copied.last()[2].toBool());
    QVERIFY(!QFile::exists(unsupported));

#ifdef Q_OS_UNIX
    const auto fifo = work.path() + "/native save-copy fifo.odt";
    QCOMPARE(::mkfifo(QFile::encodeName(fifo).constData(), 0600), 0);
    native.saveCopy(fifo, epoch, 302);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 2, 10000);
    QVERIFY(!copied.last()[2].toBool());

    const auto survivingAlias =
        work.path() + "/native vanished hardlink.odt";
    const auto wordAlias = work.path() + "/native save-copy same file.docx";
    std::error_code linkError;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(survivingAlias).constData()),
        linkError);
    QVERIFY2(!linkError,
             qPrintable(QString::fromStdString(linkError.message())));
    const auto survivingBytes = bytes(survivingAlias);
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(wordAlias).constData()),
        linkError);
    QVERIFY2(!linkError,
             qPrintable(QString::fromStdString(linkError.message())));
    native.saveCopy(wordAlias, epoch, 305, "docx");
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 3, 10000);
    QVERIFY(!copied.last()[2].toBool());
    QCOMPARE(bytes(source), original);
    QCOMPARE(bytes(wordAlias), original);
    QVERIFY(QFile::remove(source));
    native.saveCopy(survivingAlias, epoch, 303);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 4, 10000);
    QVERIFY(!copied.last()[2].toBool());
    QCOMPARE(bytes(survivingAlias), survivingBytes);
#else
    qInfo("Save a Copy native FIFO/hardlink protection NOT RUN: requires Unix");
#endif

    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void pdfExportIdentityAndFailure() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=work.path()+"/export source 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"),source));
    const auto bytes=[](const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/pdf-profile";
    lm::DocumentSession owned(config);lm::CommandRegistry commands(&owned);
    QSignalSpy exported(&owned,&lm::DocumentSession::exportedPdf), saved(&owned,&lm::DocumentSession::saved);
    PdfViewerCapture viewer;
    QDesktopServices::setUrlHandler("file", &viewer, "capture");
    const auto restoreViewer = qScopeGuard([] { QDesktopServices::unsetUrlHandler("file"); });
    const auto exportAndView = [&](const QUrl &target, quint64 epoch) {
      owned.exportPdfWithOptions(target, {}, 0, false, 0, epoch, -1, true);
    };
    auto *exportAction=commands.get("file.exportPdf");QVERIFY(exportAction && !exportAction->enabled);
    QSignalSpy chooserRequests(&commands,&lm::CommandRegistry::exportPdfRequested);
    owned.exportPdf({},owned.documentEpoch());QCOMPARE(exported.size(),1);QVERIFY(!exported.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    const auto epoch=owned.documentEpoch();const auto url=owned.documentUrl();const auto title=owned.title();
    QVERIFY(exportAction->enabled);QVERIFY(commands.trigger("file.exportPdf"));QCOMPARE(chooserRequests.size(),1);
    QCOMPARE(exported.size(),1); // Requesting a chooser never sends a native dialog command.
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:ExportDirectToPDF")),Q_ARG(QString,QString("disabled")));
    QVERIFY(exportAction->enabled); // Local API availability is independent of a Core shell dialog.
    for(const auto &target:{QUrl(),QUrl("https://example.invalid/export.pdf"),QUrl::fromLocalFile(work.path()+"/wrong.odt")}) {
      const auto n=exported.size();exportAndView(target,epoch);QCOMPARE(exported.size(),n+1);QVERIFY(!exported.last()[0].toBool());QVERIFY(!owned.dirty());
    }
    QVERIFY(viewer.urls.isEmpty());
    // A PDF-suffixed alias must never overwrite the editable ODT, even when writable.
    const auto hard=work.path()+"/export-alias.pdf";
    std::error_code error;
    std::filesystem::create_hard_link(std::filesystem::path(QFile::encodeName(source).constData()),std::filesystem::path(QFile::encodeName(hard).constData()),error);
    QVERIFY2(!error,qPrintable(QString::fromStdString(error.message())));
    auto n=exported.size();owned.exportPdf(QUrl::fromLocalFile(hard),epoch);QCOMPARE(exported.size(),n+1);QVERIFY(!exported.last()[0].toBool());QCOMPARE(bytes(source),original);
    const auto symlink=work.path()+"/export-symbolic.pdf";QVERIFY(QFile::link(source,symlink));
    n=exported.size();owned.exportPdf(QUrl::fromLocalFile(symlink),epoch);QCOMPARE(exported.size(),n+1);QVERIFY(!exported.last()[0].toBool());QCOMPARE(bytes(source),original);
    QSignalSpy selection(&owned,&lm::DocumentSession::selectionReady);
    commands.trigger("edit.selectAll");owned.requestSelection();QTRY_VERIFY(!selection.isEmpty());
    owned.paste("PDF export 中文\nSecond line");QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QFile blocker(work.path()+"/pdf-blocker");QVERIFY(blocker.open(QIODevice::WriteOnly));blocker.write("owned blocker");blocker.close();
    n=exported.size();owned.exportPdf(QUrl::fromLocalFile(blocker.fileName()+"/fail.pdf"),epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+1,10000);QVERIFY(!exported.last()[0].toBool() && owned.dirty());
    // Existing directory passes file-identity checking but Core cannot write a PDF over it.
    const auto blocked=work.path()+"/blocked.pdf";QVERIFY(QDir().mkpath(blocked));
    n=exported.size();exportAndView(QUrl::fromLocalFile(blocked),epoch);
    QVERIFY(owned.exportPending() && !owned.savePending());QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+1,10000);
    QVERIFY(!exported.last()[0].toBool() && owned.dirty() && !owned.exportPending());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);
    QVERIFY(viewer.urls.isEmpty());
    const auto target=work.path()+"/exported 中文.PDF";
    n=exported.size();exportAndView(QUrl::fromLocalFile(target),epoch);
    QVERIFY(owned.exportPending() && !commands.get("file.saveAs")->enabled && !exportAction->enabled && !commands.get("file.save")->enabled);
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:Save")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!commands.get("file.save")->enabled && !commands.trigger("file.save") && !commands.trigger("file.exportPdf"));
    owned.exportPdf({},epoch);QCOMPARE(exported.size(),n); // Reentry cannot cancel the active ack.
    QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);
    owned.close();QCOMPARE(protection.size(),1);QVERIFY(owned.ready());
    owned.paste(" Later edit");
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+1,10000);QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(),QUrl::fromLocalFile(target));
    QCOMPARE(viewer.urls, QList<QUrl>{QUrl::fromLocalFile(target)});
    QVERIFY(!owned.exportPending() && owned.dirty() && !owned.savePending());QCOMPARE(saved.size(),0);
    QCOMPARE(owned.documentUrl(),url);QCOMPARE(owned.title(),title);QCOMPARE(bytes(source),original);QVERIFY(bytes(target).startsWith("%PDF-"));
    owned.save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QCOMPARE(owned.documentUrl(),url);QVERIFY(bytes(source)!=original);
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_pdf_export.py"),target,source});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (const auto evidence=qEnvironmentVariable("LM_EXPORT_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(target,evidence+"/pdf-export-snapshot.pdf"));
      QVERIFY(QFile::copy(source,evidence+"/odt-save-after-pdf.odt"));
      QFile result(evidence+"/serialization-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    // A clean export also must not manufacture dirty or a save acknowledgement.
    n=exported.size();owned.exportPdf(QUrl::fromLocalFile(work.path()+"/clean.pdf"),epoch);QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+1,10000);
    QVERIFY(exported.last()[0].toBool() && !owned.dirty());QCOMPARE(saved.size(),1);QCOMPARE(owned.documentUrl(),url);
    QCOMPARE(viewer.urls.size(), 1);
    // A completion observer can enqueue another export during changed().
    // Each receipt must identify its own target, not the new request's path.
    const auto firstReceipt=QUrl::fromLocalFile(work.path()+"/first-receipt.pdf");
    const auto secondReceipt=QUrl::fromLocalFile(work.path()+"/second-receipt.pdf");
    int receiptStage=1;
    const auto chained=connect(&owned,&lm::DocumentSession::changed,this,[&] {
      if (receiptStage==1 && owned.ready() && !owned.exportPending()) {
        receiptStage=2;owned.exportPdf(secondReceipt,epoch);
      }
    });
    n=exported.size();exportAndView(firstReceipt,epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+2,10000);disconnect(chained);
    QCOMPARE(receiptStage,2);
    QCOMPARE(exported[n][1].toUrl(),firstReceipt);
    QCOMPARE(exported[n+1][1].toUrl(),secondReceipt);
    QCOMPARE(viewer.urls.size(), 2);
    QCOMPARE(viewer.urls.last(), firstReceipt);
    QVERIFY(exported[n][0].toBool() && exported[n+1][0].toBool());
    QVERIFY(!owned.exportPending() && !owned.dirty());QCOMPARE(saved.size(),1);QCOMPARE(owned.documentUrl(),url);
    // Controlled readonly export is a copy, and cannot unlock or modify its source.
    const auto readonly=dir.filePath("readonly formatting.odt");const auto readonlyBytes=bytes(readonly);
    n=exported.size();exportAndView(QUrl::fromLocalFile(work.path()+"/interrupted.pdf"),epoch);QVERIFY(owned.exportPending());
    bool resetObserved=false;
    const auto observeReset=connect(&owned,&lm::DocumentSession::exportedPdf,this,[&](bool ok,const QUrl &) {
      if (!ok) resetObserved=!owned.ready() && owned.documentEpoch()!=epoch && !owned.exportPending();
    });
    owned.open(QUrl::fromLocalFile(readonly),true);QCOMPARE(exported.size(),n+1);QVERIFY(resetObserved);disconnect(observeReset);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && exportAction->enabled && !commands.get("file.save")->enabled);
    QCOMPARE(exported.size(),n+1); // A late old-document ack cannot succeed in the replacement.
    QCOMPARE(viewer.urls.size(), 2);

    const auto readonlyTarget=QUrl::fromLocalFile(work.path()+"/readonly.pdf");
    n=exported.size();exportAndView(readonlyTarget,epoch);QCOMPARE(exported.size(),n+1);QVERIFY(!exported.last()[0].toBool()); // Old epoch.
    QCOMPARE(viewer.urls.size(), 2);
    n=exported.size();exportAndView(readonlyTarget,owned.documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(exported.size(),n+1,10000);
    QVERIFY(exported.last()[0].toBool() && owned.readOnly() && !owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);QCOMPARE(owned.documentUrl(),QUrl::fromLocalFile(readonly));
    QCOMPARE(viewer.urls.size(), 3);
    QCOMPARE(viewer.urls.last(), readonlyTarget);
    owned.close();QTRY_VERIFY(!owned.ready() && !owned.exportPending());
  }
  void pdfExportImageCompression() {
    const auto fixtures = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.filePath("PDF image export source.odt");
    const auto readonly = work.filePath("PDF image export readonly.odt");
    QVERIFY(QFile::copy(fixtures.filePath("PDF images.odt"), source));
    QVERIFY(QFile::copy(fixtures.filePath("readonly PDF images.odt"), readonly));
    const auto fileBytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = fileBytes(source);
    const auto originalReadonly = fileBytes(readonly);
    QVERIFY(!original.isEmpty() && !originalReadonly.isEmpty());
    QImage expected(192, 128, QImage::Format_RGB32);
    for (int y = 0; y < expected.height(); ++y)
      for (int x = 0; x < expected.width(); ++x)
        expected.setPixel(x, y, qRgb((x * 11 + y * 3) % 256,
                                    (x * 5 + y * 17) % 256,
                                    ((x / 4) ^ (y * 13)) % 256));

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.filePath("pdf-compression-profile");
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QTRY_COMPARE(owned.physicalPageCount(), 3);
    owned.paste("Additional unsaved body text");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QTRY_VERIFY(commands.get("edit.undo")->enabled);
    const bool redo = commands.get("edit.redo")->enabled;
    QSignalSpy exported(&owned, &lm::DocumentSession::exportedPdf);
    const auto epoch = owned.documentEpoch();
    const auto invalidTarget = QUrl::fromLocalFile(work.filePath("invalid quality.pdf"));
    for (const auto &[lossless, quality] :
         {qMakePair(false, -1), qMakePair(false, 101), qMakePair(true, 50)}) {
      const auto before = exported.size();
      owned.exportPdfWithOptions(invalidTarget, {}, 0, lossless, quality, epoch);
      QCOMPARE(exported.size(), before + 1);
      QVERIFY(!exported.last()[0].toBool() && !owned.exportPending());
      QVERIFY(!QFileInfo::exists(invalidTarget.toLocalFile()));
    }
    for (const int dpi : {-2, 74, 1201}) {
      const auto before = exported.size();
      owned.exportPdfWithOptions(invalidTarget, {}, 0, true, 0, epoch, dpi);
      QCOMPARE(exported.size(), before + 1);
      QVERIFY(!exported.last()[0].toBool() && !owned.exportPending());
      QVERIFY(!QFileInfo::exists(invalidTarget.toLocalFile()));
    }
    QMap<int, quint64> errorByQuality;
    const auto exportImage = [&](const QString &name, bool lossless,
                                 const QString &range, int observedCount,
                                 int quality = 0, int dpi = -1) {
      const auto target = work.filePath(name + ".pdf");
      const auto requestCount = exported.size();
      if (quality || dpi >= 0)
        owned.exportPdfWithOptions(QUrl::fromLocalFile(target), range,
                                   observedCount, lossless, quality,
                                   owned.documentEpoch(), dpi);
      else
        owned.exportPdfWithOptions(QUrl::fromLocalFile(target), range,
                                   observedCount, lossless, owned.documentEpoch());
      QTRY_COMPARE_WITH_TIMEOUT(exported.size(), requestCount + 1, 12000);
      QVERIFY(exported.last()[0].toBool());
      QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(target));
      const auto prefix = work.filePath(name + "-decoded");
      QProcess images;
      images.start("pdfimages", {target, prefix});
      QVERIFY(images.waitForFinished(10000));
      QVERIFY2(images.exitStatus() == QProcess::NormalExit && images.exitCode() == 0,
               images.readAllStandardError().constData());
      const QImage decoded(prefix + "-000.ppm");
      if (dpi == 75) {
        QVERIFY(decoded.width() < expected.width());
        QVERIFY(decoded.height() < expected.height());
      } else {
        QCOMPARE(decoded.size(), expected.size());
        QCOMPARE(decoded.convertToFormat(QImage::Format_RGB32) == expected, lossless);
      }
      QVERIFY(!QFileInfo::exists(prefix + "-001.ppm"));
      if (quality) {
        quint64 error = 0;
        for (int y = 0; y < expected.height(); ++y) {
          for (int x = 0; x < expected.width(); ++x) {
            const auto actual = decoded.pixel(x, y);
            const auto original = expected.pixel(x, y);
            error += qAbs(qRed(actual) - qRed(original)) +
                     qAbs(qGreen(actual) - qGreen(original)) +
                     qAbs(qBlue(actual) - qBlue(original));
          }
        }
        errorByQuality.insert(quality, error);
      }
    };
    exportImage("JPEG all pages", false, {}, 0);
    exportImage("JPEG 1", false, "1", 3, 1);
    exportImage("JPEG 100", false, "1", 3, 100);
    QVERIFY(errorByQuality.contains(1) && errorByQuality.contains(100));
    QVERIFY(errorByQuality[1] > errorByQuality[100]);
    QVERIFY(QFileInfo(work.filePath("JPEG 1.pdf")).size() <
            QFileInfo(work.filePath("JPEG 100.pdf")).size());
    exportImage("Lossless first page", true, "1", 3);
    exportImage("Lossless without downsampling", true, "1", 3, 0, 0);
    exportImage("Lossless downsampled to 75 DPI", true, "1", 3, 0, 75);
    QCOMPARE(owned.documentEpoch(), epoch);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(source));
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QVERIFY(commands.get("edit.undo")->enabled);
    QCOMPARE(commands.get("edit.redo")->enabled, redo);
    QCOMPARE(fileBytes(source), original);

    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    exportImage("Lossless readonly", true, {}, 0);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(readonly));
    QVERIFY(owned.readOnly() && !owned.dirty());
    QCOMPARE(fileBytes(readonly), originalReadonly);
  }
  void pdfExportPhysicalPages() {
    const auto directory = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = QUrl::fromLocalFile(directory.filePath("readonly pdf page range.odt"));
    const auto target = QUrl::fromLocalFile(work.path() + "/physical-pages.pdf");
    const auto bytes = [](const QUrl &url) {
      QFile file(url.toLocalFile());
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/pdf-page-range-profile";
    lm::DocumentSession owned(config);
    QSignalSpy exported(&owned, &lm::DocumentSession::exportedPdf);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    owned.open(source);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly());
    QTRY_COMPARE(owned.physicalPageCount(), 3);
    const auto epoch = owned.documentEpoch();
    QTRY_VERIFY(owned.undoRedoHistoryKnown());
    const auto undo = owned.undoHistory();
    const auto redo = owned.redoHistory();
    const auto reject = [&](const QString &range, int count, quint64 requestEpoch) {
      const auto previous = exported.size();
      owned.exportPdfPages(target, range, count, requestEpoch);
      QCOMPARE(exported.size(), previous + 1);
      QCOMPARE(exported.last()[1].toUrl(), target);
      QVERIFY(!exported.last()[0].toBool() && !owned.exportPending());
    };
    reject("", 3, epoch);
    reject("2,z", 3, epoch);
    reject("2-4", 3, epoch);
    reject("2,", 3, epoch);
    reject("2", 4, epoch);
    reject("2", 3, epoch - 1);
    QVERIFY(!QFile::exists(target.toLocalFile()));

    const auto previous = exported.size();
    owned.exportPdfPages(target, " 2-3, 1 ", 3, epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), previous + 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), target);

    QProcess oracle;
    oracle.start("pdftotext", {target.toLocalFile(), "-"});
    QVERIFY(oracle.waitForFinished(10000));
    QCOMPARE(oracle.exitCode(), 0);
    auto pages = QString::fromUtf8(oracle.readAllStandardOutput()).split(u'\f');
    QCOMPARE(pages.size(), 4);
    QCOMPARE(pages[0].trimmed(), QString());
    QCOMPARE(pages[1].trimmed(), QString("Right-page chapter starts here"));
    QCOMPARE(pages[2].trimmed(), QString("First physical page"));
    QVERIFY(pages[3].isEmpty());

    const auto pdfBytes = bytes(target);
    reject("1,4", 3, epoch);
    QCOMPARE(bytes(target), pdfBytes);
    QCOMPARE(bytes(source), sourceBytes);
    QCOMPARE(owned.documentUrl(), source);
    QCOMPARE(owned.documentEpoch(), epoch);
    QTRY_VERIFY(owned.undoRedoHistoryKnown());
    QCOMPARE(owned.undoHistory(), undo);
    QCOMPARE(owned.redoHistory(), redo);
    QVERIFY(owned.readOnly() && !owned.dirty() && saved.isEmpty());
  }
  void epubExportIdentityHistoryAndFailure() {
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.path() + "/EPUB source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/epub-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    QSignalSpy exported(&owned, &lm::DocumentSession::exportedEpub);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy chooser(&commands, &lm::CommandRegistry::exportEpubRequested);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i) {
        const auto object =
            QJsonDocument::fromJson(results[i][0].toByteArray()).object();
        if (object.value("commandName") == name)
          return true;
      }
      return false;
    };
    auto *action = commands.get("file.exportEpub");
    auto *undoAction = commands.get("edit.undo");
    auto *redoAction = commands.get("edit.redo");
    QVERIFY(action && undoAction && redoAction && !action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportDirectToEPUB"));
    owned.exportEpub({}, owned.documentEpoch());
    QCOMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto epoch = owned.documentEpoch();
    const auto url = owned.documentUrl();
    const auto title = owned.title();
    QVERIFY(action->enabled && commands.trigger("file.exportEpub"));
    QCOMPARE(chooser.size(), 1);
    QCOMPARE(exported.size(), 1);
    // The native dialog commands have no typed target or lifecycle guards.
    // They must never bypass the application-owned exporter.
    owned.command(".uno:ExportDirectToEPUB");
    QVERIFY(owned.error().contains("typed export"));
    QCOMPARE(results.size(), 0);
    for (const auto &target :
         {QUrl(), QUrl("https://example.invalid/export.epub"),
          QUrl::fromLocalFile(work.path() + "/wrong.odt")}) {
      const auto count = exported.size();
      owned.exportEpub(target, epoch);
      QCOMPARE(exported.size(), count + 1);
      QVERIFY(!exported.last()[0].toBool());
      QVERIFY(!owned.dirty());
    }

    const auto hardLink = work.path() + "/source-alias.epub";
    std::error_code error;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(hardLink).constData()), error);
    QVERIFY2(!error, qPrintable(QString::fromStdString(error.message())));
    auto count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(hardLink), epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    QCOMPARE(bytes(source), original);
    const auto symlink = work.path() + "/source-symbolic.epub";
    QVERIFY(QFile::link(source, symlink));
    count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(symlink), epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    QCOMPARE(bytes(source), original);

    QSignalSpy selection(&owned, &lm::DocumentSession::selectionReady);
    const auto selectAll = [&] {
      const auto count = selection.size();
      QVERIFY(commands.trigger("edit.selectAll"));
      owned.requestSelection();
      QTRY_COMPARE_WITH_TIMEOUT(selection.size(), count + 1, 10000);
    };
    commands.trigger("edit.selectAll");
    owned.requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    owned.paste("EPUB export 中文\nSecond line");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QFile blocker(work.path() + "/epub-blocker");
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.write("controlled blocker");
    blocker.close();
    count = exported.size();
    owned.exportEpub(
        QUrl::fromLocalFile(blocker.fileName() + "/failure.epub"), epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(!exported.last()[0].toBool() && owned.dirty());

    const auto blocked = work.path() + "/blocked.epub";
    QVERIFY(QDir().mkpath(blocked));
    count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(blocked), epoch);
    QVERIFY(owned.exportPending());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(!exported.last()[0].toBool() && owned.dirty() &&
            !owned.exportPending());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);

    const auto target = work.path() + "/exported 中文.EPUB";
    count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(target), epoch);
    QVERIFY(owned.exportPending());
    QVERIFY(!commands.get("file.save")->enabled && !action->enabled &&
            !commands.get("file.exportPdf")->enabled);
    owned.exportEpub({}, epoch);
    QCOMPARE(exported.size(), count);
    owned.close();
    QVERIFY(owned.ready());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QVERIFY(!owned.exportPending() && owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QCOMPARE(bytes(source), original);
    QVERIFY(bytes(target).startsWith("PK"));

    // Export is not a Writer edit and must not add a history entry. The one
    // Undo removes the controlled paste; Redo restores it.
    int from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    selectAll();
    QTRY_VERIFY(!owned.dirty());
    QVERIFY(selection.last()[0].toString() !=
            QString::fromUtf8("EPUB export 中文\nSecond line"));
    QTRY_VERIFY_WITH_TIMEOUT(redoAction->enabled, 10000);
    from = results.size();
    QVERIFY(commands.trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    selectAll();
    QCOMPARE(selection.last()[0].toString(),
             QString::fromUtf8("EPUB export 中文\nSecond line"));
    // A normal Save after the non-owning export must still write to the ODT
    // source and acknowledge the existing edit.
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QVERIFY(bytes(source) != original);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_epub_export.py"),
                  target, source});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    if (const auto evidence = qEnvironmentVariable("LM_EPUB_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(target, evidence + "/epub-export-snapshot.epub"));
      QVERIFY(QFile::copy(source, evidence + "/odt-save-after-epub.odt"));
      QFile result(evidence + "/serialization-check.json");
      QVERIFY(result.open(QIODevice::WriteOnly));
      result.write(oracle.readAllStandardOutput());
    }

    count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(work.path() + "/clean.epub"),
                     epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool() && !owned.dirty());
    QCOMPARE(saved.size(), 1);
    QCOMPARE(owned.documentUrl(), url);

    const auto readOnly = fixtureDir.filePath("readonly formatting.odt");
    const auto readOnlyBytes = bytes(readOnly);
    count = exported.size();
    owned.open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    QVERIFY(action->enabled);
    owned.exportEpub(QUrl::fromLocalFile(work.path() + "/stale.epub"),
                     epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    count = exported.size();
    owned.exportEpub(QUrl::fromLocalFile(work.path() + "/readonly.epub"),
                     owned.documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool() && owned.readOnly() &&
            !owned.dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(readOnly));

#ifdef Q_OS_UNIX
    // A helper disconnect must complete the HTML receipt before recovery and
    // must not let a late success escape into the replacement document.
    owned.open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    owned.paste(QStringLiteral(" HTML crash recovery"));
    QTRY_VERIFY(owned.dirty());
    const auto crashPid = pid_t(owned.engineProcessId());
    QVERIFY(crashPid > 0 && ::kill(crashPid, SIGSTOP) == 0);
    const auto cleanup = qScopeGuard([&owned, crashPid] {
      if (owned.engineProcessId() == crashPid)
        ::kill(crashPid, SIGKILL);
    });
    bool failureStateComplete = false;
    QSignalSpy htmlExported(&owned, &lm::DocumentSession::exportedHtml);
    const auto failureReceipt = connect(
        &owned, &lm::DocumentSession::exportedHtml, this,
        [&](bool ok, const QUrl &failedTarget) {
          if (!ok && failedTarget.fileName() == "crash.html")
            failureStateComplete =
                owned.lifecycle() == lm::DocumentSession::Crashed &&
                !owned.ready() && !owned.exportPending() &&
                owned.recoveryRequired();
        });
    count = htmlExported.size();
    owned.exportHtml(QUrl::fromLocalFile(work.path() + "/crash.html"),
                     owned.documentEpoch());
    QVERIFY(owned.exportPending() && ::kill(crashPid, SIGKILL) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(htmlExported.size(), count + 1, 10000);
    disconnect(failureReceipt);
    QVERIFY(!htmlExported.last()[0].toBool() && failureStateComplete);
    QVERIFY(owned.dirty() && owned.recoveryRequired());

    owned.open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    QVERIFY(owned.engineProcessId() != crashPid);
    const auto recoveredTarget = work.path() + "/recovered.html";
    count = htmlExported.size();
    owned.exportHtml(QUrl::fromLocalFile(recoveredTarget),
                     owned.documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(htmlExported.size(), count + 1, 10000);
    QVERIFY(htmlExported.last()[0].toBool() && !owned.exportPending() &&
            !owned.dirty());
    const auto recoveredHtml = bytes(recoveredTarget);
    QVERIFY(recoveredHtml.contains("EPUB export"));
    QVERIFY(!recoveredHtml.contains("HTML crash recovery"));
#else
    qInfo("HTML helper disconnect/restart NOT RUN: requires Unix signals");
#endif
    owned.close();
    QTRY_VERIFY(!owned.ready() && !owned.exportPending());
  }
  void htmlExportIdentityHistoryAndFailure() {
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.path() + "/HTML source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/html-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    QSignalSpy exported(&owned, &lm::DocumentSession::exportedHtml);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy chooser(&commands, &lm::CommandRegistry::exportRequested);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy selection(&owned, &lm::DocumentSession::selectionReady);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i) {
        const auto object =
            QJsonDocument::fromJson(results[i][0].toByteArray()).object();
        if (object.value("commandName") == name)
          return true;
      }
      return false;
    };
    const auto selectAll = [&] {
      const auto count = selection.size();
      QVERIFY(commands.trigger("edit.selectAll"));
      owned.requestSelection();
      QTRY_COMPARE_WITH_TIMEOUT(selection.size(), count + 1, 10000);
    };
    auto *action = commands.get("file.exportGeneric");
    QVERIFY(action && !action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportTo"));
    QCOMPARE(action->label, QString("Export..."));
    owned.exportHtml({}, owned.documentEpoch());
    QCOMPARE(exported.size(), 1);
    QVERIFY(!exported.last()[0].toBool());

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto epoch = owned.documentEpoch();
    const auto url = owned.documentUrl();
    const auto title = owned.title();
    QVERIFY(action->enabled && commands.trigger("file.exportGeneric"));
    QCOMPARE(chooser.size(), 1);
    QCOMPARE(exported.size(), 1);
    owned.command(".uno:ExportTo");
    QVERIFY(owned.error().contains("typed export"));
    QCOMPARE(results.size(), 0);
    for (const auto &target :
         {QUrl(), QUrl("https://example.invalid/export.html"),
          QUrl::fromLocalFile(work.path() + "/wrong.odt")}) {
      const auto count = exported.size();
      owned.exportHtml(target, epoch);
      QCOMPARE(exported.size(), count + 1);
      QVERIFY(!exported.last()[0].toBool());
      QVERIFY(!owned.dirty());
    }

    auto count = exported.size();
#ifdef Q_OS_UNIX
    const auto hardLink = work.path() + "/source-alias.html";
    std::error_code error;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(hardLink).constData()), error);
    QVERIFY2(!error, qPrintable(QString::fromStdString(error.message())));
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(hardLink), epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    const auto symlink = work.path() + "/source-symbolic.html";
    QVERIFY(QFile::link(source, symlink));
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(symlink), epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    QCOMPARE(bytes(source), original);
#endif

    const auto cleanTarget = work.path() + "/clean-before-edit.html";
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(cleanTarget), epoch);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QVERIFY2(!owned.dirty(),
             qPrintable(QString("clean HTML export marked the source dirty: %1")
                            .arg(owned.error())));

    selectAll();
    owned.paste(QStringLiteral("HTML export 中文\nSecond line"));
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto target = work.path() + "/exported 中文.HTML";
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(target), epoch);
    QVERIFY(owned.exportPending());
    QVERIFY(!commands.get("file.save")->enabled && !action->enabled &&
            !commands.get("file.exportPdf")->enabled &&
            !commands.get("file.exportEpub")->enabled);
    owned.close();
    QVERIFY(owned.ready());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(!owned.exportPending() && owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(owned.title(), title);
    QCOMPARE(bytes(source), original);
    const auto html = bytes(target);
    QVERIFY(html.contains("HTML export"));
    QVERIFY(html.contains(QStringLiteral("中文").toUtf8()));

    // Export must not add a native history entry: the first Undo removes the
    // paste rather than an export action. Writer's HTML filter changes Core's
    // modified baseline when exporting an already-dirty document, so the
    // session revokes clean-boundary trust until Save.
    int from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    selectAll();
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QVERIFY(selection.last()[0].toString() !=
            QStringLiteral("HTML export 中文\nSecond line"));
    QTRY_VERIFY_WITH_TIMEOUT(commands.get("edit.redo")->enabled, 10000);
    from = results.size();
    QVERIFY(commands.trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    selectAll();
    QVERIFY(owned.dirty() && owned.dirtyStateUnknown());
    QCOMPARE(selection.last()[0].toString(),
             QStringLiteral("HTML export 中文\nSecond line"));
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QCOMPARE(owned.documentUrl(), url);
    QVERIFY(bytes(source) != original);

    const auto readOnly = fixtureDir.filePath("readonly formatting.odt");
    const auto readOnlyBytes = bytes(readOnly);
    owned.open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    QVERIFY(action->enabled);
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(work.path() + "/stale.html"), epoch);
    QCOMPARE(exported.size(), count + 1);
    QVERIFY(!exported.last()[0].toBool());
    count = exported.size();
    owned.exportHtml(QUrl::fromLocalFile(work.path() + "/readonly.html"),
                     owned.documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), count + 1, 10000);
    QVERIFY(exported.last()[0].toBool() && owned.readOnly() &&
            !owned.dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(owned.documentUrl(), QUrl::fromLocalFile(readOnly));
    owned.close();
    QTRY_VERIFY(!owned.ready() && !owned.exportPending());
  }
  void epubExportNativeBypassProtection() {
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.path() + "/EPUB native source.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/epub-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy exported(&native, &lm::LibreOfficeEngine::exportedEpub);
    QSignalSpy exportedPdf(&native, &lm::LibreOfficeEngine::exportedPdf);
    QSignalSpy exportedHtml(&native, &lm::LibreOfficeEngine::exportedHtml);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    constexpr quint64 epoch = 411;
    native.open(source, epoch);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
#ifdef Q_OS_UNIX
    const auto hardLink = work.path() + "/native hardlink.epub";
    std::error_code error;
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(hardLink).constData()), error);
    QVERIFY2(!error, qPrintable(QString::fromStdString(error.message())));
    native.exportEpub(hardLink, epoch, 1);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
    QVERIFY(!exported.last()[2].toBool());
    QCOMPARE(bytes(source), original);
    const auto symlink = work.path() + "/native symbolic.epub";
    QVERIFY(QFile::link(source, symlink));
    native.exportEpub(symlink, epoch, 2);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
    QVERIFY(!exported.last()[2].toBool());
    QCOMPARE(bytes(source), original);
    const auto pdfHardLink = work.path() + "/native hardlink.pdf";
    error.clear();
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(pdfHardLink).constData()),
        error);
    QVERIFY2(!error, qPrintable(QString::fromStdString(error.message())));
    native.exportPdf(pdfHardLink, epoch, 4);
    QTRY_COMPARE_WITH_TIMEOUT(exportedPdf.size(), 1, 10000);
    QVERIFY(!exportedPdf.last()[2].toBool());
    QCOMPARE(bytes(source), original);
    const auto htmlHardLink = work.path() + "/native hardlink.html";
    error.clear();
    std::filesystem::create_hard_link(
        std::filesystem::path(QFile::encodeName(source).constData()),
        std::filesystem::path(QFile::encodeName(htmlHardLink).constData()),
        error);
    QVERIFY2(!error, qPrintable(QString::fromStdString(error.message())));
    native.exportHtml(htmlHardLink, epoch, 5);
    QTRY_COMPARE_WITH_TIMEOUT(exportedHtml.size(), 1, 10000);
    QVERIFY(!exportedHtml.last()[2].toBool());
    QCOMPARE(bytes(source), original);
#endif
    const auto valid = work.path() + "/native valid.epub";
    native.exportEpub(valid, epoch, 3);
#ifdef Q_OS_UNIX
    constexpr int expectedReceipts = 3;
#else
    constexpr int expectedReceipts = 1;
#endif
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), expectedReceipts, 10000);
    QVERIFY(exported.last()[2].toBool());
    QVERIFY(bytes(valid).startsWith("PK"));
    QCOMPARE(bytes(source), original);
    const auto validPdf = work.path() + "/native valid.pdf";
    const auto pdfReceiptCount = exportedPdf.size();
    native.exportPdf(validPdf, epoch, 6);
    QTRY_COMPARE_WITH_TIMEOUT(exportedPdf.size(), pdfReceiptCount + 1, 10000);
    QVERIFY(exportedPdf.last()[2].toBool());
    QVERIFY(bytes(validPdf).startsWith("%PDF-"));
    const auto confirmedBytes = bytes(validPdf);
    native.exportPdf(validPdf, epoch, 8, {lm::PdfPageSelection{"1", 0}, std::nullopt});
    QTRY_COMPARE_WITH_TIMEOUT(exportedPdf.size(), pdfReceiptCount + 2, 10000);
    QVERIFY(!exportedPdf.last()[2].toBool());
    QCOMPARE(bytes(validPdf), confirmedBytes);
    const auto validHtml = work.path() + "/native valid.html";
    const auto htmlReceiptCount = exportedHtml.size();
    native.exportHtml(validHtml, epoch, 7);
    QTRY_COMPARE_WITH_TIMEOUT(exportedHtml.size(), htmlReceiptCount + 1, 10000);
    QVERIFY(exportedHtml.last()[2].toBool());
    QVERIFY(bytes(validHtml).contains("<html"));
    QCOMPARE(bytes(source), original);
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void tableNativePreDispatchRejection() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=dir.filePath("mixed script formatting.odt");
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-boundary-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),rejected(&native,&lm::LibreOfficeEngine::tableInsertionRejected),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(source,91);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    // Bypass the frontend limits intentionally: the helper must never enter
    // its zero-argument native dialog or allocate an unbounded table.
    for(const auto size:QList<QSize>{{0,2},{33,1},{32,32}}) {
      const auto n=rejected.size();const auto intent=quint64(500+n);
      native.insertTable(size.height(),size.width(),"",0,91,intent);
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_COMPARE(unchanged.size(),n+1);
      QCOMPARE(unchanged.last()[0].toULongLong(),quint64(91));QCOMPARE(unchanged.last()[1].toULongLong(),intent);
    }
    auto n=rejected.size();native.insertTable(2,2,"",0,90,600);QCOMPARE(rejected.size(),n+1);QCOMPARE(unchanged.last()[0].toULongLong(),quint64(90));
    // The worker's composition gate is independent of the GUI cursor cache.
    native.composition(LOK_EXT_TEXTINPUT,{});n=rejected.size();native.insertTable(2,2,"",0,91,601);
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);native.composition(LOK_EXT_TEXTINPUT_END,{});
    const auto after=work.path()+"/table rejected-before-dispatch.odt";
    native.save(after,700);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[2].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),source,after});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(after,evidence+"/table-native-rejected.odt"));QFile result(evidence+"/native-boundary-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void tableNativeCellContextRejection() {
    const auto source=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-cell-context-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),callbacks(&native,&lm::LibreOfficeEngine::callback),context(&native,&lm::LibreOfficeEngine::textContext),replacement(&native,&lm::LibreOfficeEngine::replacementResult),rejected(&native,&lm::LibreOfficeEngine::tableInsertionRejected),structureRejected(&native,&lm::LibreOfficeEngine::tableStructureRejected),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),pasteResults(&native,&lm::LibreOfficeEngine::pasteResult),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto paragraph=[&]{return context.isEmpty()?QJsonObject():QJsonDocument::fromJson(context.last()[1].toByteArray()).object();};
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<callbacks.size();++i)if(callbacks[i][1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT && QJsonDocument::fromJson(callbacks[i][2].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto key=[&](int code){native.key(LOK_KEYEVENT_KEYINPUT,0,code);native.key(LOK_KEYEVENT_KEYUP,0,code);};
    native.open(source,77);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    auto from=callbacks.size();native.command(".uno:GoToEndOfDoc",{});QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("Beta 字体测试。"));
    from=callbacks.size();native.insertTable(2,2,"Beta 字体测试。",10,77,900);QTRY_VERIFY(receipt(".uno:InsertTable",from));
    const auto blank=work.path()+"/cell-context blank.odt",filled=work.path()+"/cell-context filled.odt";
    native.save(blank,901);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[2].toBool());
    from=callbacks.size();native.command(".uno:Undo",{});QTRY_VERIFY(receipt(".uno:Undo",from));from=callbacks.size();native.command(".uno:Redo",{});QTRY_VERIFY(receipt(".uno:Redo",from));
    native.paste(QStringLiteral("A1 中文").toUtf8(),"text/plain;charset=utf-8",77,910);QTRY_COMPARE(pasteResults.size(),1);QVERIFY(pasteResults.last()[2].toBool() && pasteResults.last()[3].toString().isEmpty());QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("A1 中文"));
    key(1282);native.paste("B1 value","text/plain;charset=utf-8",77,911);QTRY_COMPARE(pasteResults.size(),2);QVERIFY(pasteResults.last()[2].toBool());QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));
    const auto stalePaste=unchanged.size();native.paste("STALE","text/plain;charset=utf-8",76,912);QCOMPARE(unchanged.size(),stalePaste+1);QCOMPARE(unchanged.last()[0].toULongLong(),quint64(76));QCOMPARE(unchanged.last()[1].toULongLong(),quint64(912));QCOMPARE(pasteResults.size(),2);QCOMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));
    key(1282|0x1000);key(1029);QTRY_VERIFY(!context.isEmpty() && !paragraph().contains("content") && context.last()[2].toInt()==-1);
    // Bypass the GUI intentionally. Native cache can still claim B1/offset5
    // while the cursor is in A1. Both worker mutations must reject it.
    native.replaceTextContext("B1 value",5,-1,1,"BAD",990);QTRY_COMPARE(replacement.size(),1);QVERIFY(replacement.last()[1].toString().contains("unavailable"));
    native.insertTable(2,2,"B1 value",5,77,991);QTRY_COMPARE(rejected.size(),1);QVERIFY(rejected.last()[1].toString().contains("available"));
    QTRY_VERIFY(unchanged.size()>=2);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(991));
    // Even a known enabled native row command must not use this stale cell.
    QTRY_VERIFY(([&]{for(const auto &c:callbacks)if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray()==".uno:InsertRowsAfter=enabled")return true;return false;})());
    native.tableStructure(".uno:InsertRowsAfter","B1 value",5,77,993);QTRY_COMPARE(structureRejected.size(),1);
    QVERIFY(structureRejected.last()[2].toString().contains("available"));QTRY_VERIFY(unchanged.size()>=3);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(993));
    // An explicit native selection, unlike a caret-only event, refreshes the
    // real cell paragraph. It must still contain the unmodified A1 text.
    key(1028);key(1029|0x1000);QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("A1 中文"));
    key(1028);key(1282);key(1029|0x1000);QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));key(1028);
    native.save(filled,992);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[2].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),source,blank,filled});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{blank,filled})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile check(evidence+"/cell-context-odf-check.json");QVERIFY(check.open(QIODevice::WriteOnly));check.write(oracle.readAllStandardOutput());
      QJsonArray events;for(const auto &event:callbacks){const int type=event[1].toInt();if(type==LOK_CALLBACK_A11Y_FOCUS_CHANGED || type==LOK_CALLBACK_A11Y_CARET_CHANGED || type==LOK_CALLBACK_A11Y_TEXT_SELECTION_CHANGED || type==LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED)events.append(QJsonObject{{"type",type},{"payload",QJsonDocument::fromJson(event[2].toByteArray()).object()}});}
      QFile trace(evidence+"/cell-context-callbacks.json");QVERIFY(trace.open(QIODevice::WriteOnly));trace.write(QJsonDocument(events).toJson());
    }
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void tableInsertionApiWorkflow() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),source=work.path()+"/table source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-api-profile";
    lm::DocumentSession owned(config);
    QSignalSpy rejected(&owned,&lm::DocumentSession::tableInsertionRejected),results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    QVERIFY(!owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("unavailable"));
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    const auto epoch=owned.documentEpoch();
    for(const auto size:QList<QSize>{{0,2},{2,0},{-1,2},{2,-1},{33,1},{1,33},{32,32},{257,1},{65536,1},{INT_MAX,INT_MAX}}) {
      QVERIFY(!owned.insertTable(size.height(),size.width(),epoch));QVERIFY(!owned.dirty());QCOMPARE(bytes(source),original);
    }
    QVERIFY(!owned.insertTable(2,2,epoch-1));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("document changed"));
    owned.command(".uno:SelectAll");QTRY_VERIFY(owned.textSelectionValid() && owned.anchorPosition()!=owned.cursorPosition());
    QVERIFY(!owned.tableInsertionAvailable() && !owned.insertTable(2,2,epoch));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("without a selection"));
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
#ifdef Q_OS_UNIX
    const auto pid=owned.engineProcessId();QVERIFY(pid>0);QVERIFY(::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    // The UI still has a collapsed cursor. The worker must reject the newly
    // selected native range before InsertTable's DelRight can delete it.
    owned.command(".uno:SelectAll");const auto staleRejected=rejected.size();
    QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),staleRejected+1,10000);QTRY_VERIFY(!owned.dirty());QVERIFY(owned.ready());QCOMPARE(bytes(source),original);
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
#endif
    int from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    QTRY_VERIFY(owned.tableInsertionAvailable() && owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.cursorPosition()==owned.surroundingText().size());
    from=results.size();QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);
    QJsonObject inserted;for(int i=from;i<results.size();++i){auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertTable"))inserted=r;}
    // This pinned native handler returns Void false even when it inserts.
    QCOMPARE(inserted["result"].toObject()["type"].toString(),QString("void"));QCOMPARE(inserted["success"],QJsonValue(false));
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto insertedPath=work.path()+"/table inserted.odt",undoPath=work.path()+"/table undo.odt",redoPath=work.path()+"/table redo.odt",filledPath=work.path()+"/table filled.odt",reopenPath=work.path()+"/table reopened.odt",minimumPath=work.path()+"/table minimum.odt",maximumPath=work.path()+"/table maximum.odt";
    const auto saveTo=[&](const QString &path){owned.save(QUrl::fromLocalFile(path));};
    auto n=saved.size();saveTo(insertedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QCOMPARE(bytes(source),original);
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",from));n=saved.size();saveTo(undoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",from));n=saved.size();saveTo(redoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.paste("A1 中文");QTRY_VERIFY(owned.surroundingText()==QStringLiteral("A1 中文"));
    from=results.size();owned.command(".uno:JumpToNextCell");QTRY_VERIFY(receipt(".uno:JumpToNextCell",from));owned.paste("B1 value");QTRY_VERIFY(owned.surroundingText()==QStringLiteral("B1 value"));
    n=saved.size();saveTo(filledPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(filledPath));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();saveTo(reopenPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    for(const auto &pair:QList<QPair<QSize,QString>>{{QSize(1,1),minimumPath},{QSize(8,32),maximumPath}}) {
      owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
      from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));QTRY_VERIFY(owned.cursorPosition()==owned.surroundingText().size() && owned.surroundingText()==QStringLiteral("Beta 字体测试。"));
      from=results.size();QVERIFY(owned.insertTable(pair.first.height(),pair.first.width(),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
      n=saved.size();saveTo(pair.second);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    }
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),fixture,insertedPath,undoPath,redoPath,filledPath,reopenPath,minimumPath,maximumPath});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,insertedPath,undoPath,redoPath,filledPath,reopenPath,minimumPath,maximumPath})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=dir.filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);QVERIFY(!readonlyBytes.isEmpty());
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !owned.tableInsertionAvailable());
    from=results.size();QVERIFY(!owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("read-only"));QCOMPARE(results.size(),from);QCOMPARE(bytes(readonly),readonlyBytes);
#ifdef Q_OS_UNIX
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    const auto faultPid=owned.engineProcessId();QVERIFY(faultPid>0);QVERIFY(::kill(faultPid,SIGSTOP)==0);
    auto restartStopped=qScopeGuard([&]{::kill(faultPid,SIGCONT);});
    QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(owned.dirty());
    QVERIFY(::kill(faultPid,SIGKILL)==0);restartStopped.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),10000);QVERIFY(owned.dirty() && !owned.tableInsertionAvailable());QCOMPARE(bytes(source),original);
    QSignalSpy protectedAction(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protectedAction.size(),1);
    owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);QVERIFY(!owned.dirty());
#endif
  }
  void tableInsertionOptionsWorkflow() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto receipt=[](const QSignalSpy &results,const QString &name,int from){
      for(int i=from;i<results.size();++i)
        if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;
      return false;
    };
    struct Option { const char *mode; bool heading; bool dontSplit; };
    const QList<Option> options{{"heading-split",true,false},
                                {"heading-dontsplit",true,true},
                                {"no-heading-split",false,false},
                                {"no-heading-dontsplit",false,true}};
    QStringList oracle{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                       "--options",fixture};
    for(const auto &option:options) {
      const QString mode=QString::fromLatin1(option.mode);
      const auto source=work.path()+"/options "+mode+" source.odt";
      QVERIFY(QFile::copy(fixture,source));
      auto config=lm::RuntimeConfig::discover();
      config.profile=work.path()+"/options "+mode+" profile";
      lm::DocumentSession owned(config);
      QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
      owned.open(QUrl::fromLocalFile(source));
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
      auto from=results.size();owned.command(".uno:GoToEndOfDoc");
      QTRY_VERIFY(receipt(results,".uno:GoToEndOfDoc",from));
      QTRY_VERIFY(owned.tableInsertionAvailable());
      const auto epoch=owned.documentEpoch();
      QVERIFY(!owned.insertTableWithOptions(4,2,option.heading,option.dontSplit,epoch-1));
      QVERIFY(!owned.dirty());
      from=results.size();
      QVERIFY(owned.insertTableWithOptions(4,2,option.heading,option.dontSplit,epoch));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(results,".uno:InsertTable",from),10000);
      QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
      const auto applied=work.path()+"/options "+mode+" applied.odt";
      auto saveCount=saved.size();owned.save(QUrl::fromLocalFile(applied));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
      oracle << mode+"="+applied;
      if(mode=="heading-dontsplit") {
        const auto undone=work.path()+"/options undo.odt";
        const auto redone=work.path()+"/options redo.odt";
        const auto reopened=work.path()+"/options reopened.odt";
        from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(results,".uno:Undo",from));
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(results,".uno:Redo",from));
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        oracle << "undo="+undone << mode+"="+redone << mode+"="+reopened;
      }
    }
    QProcess check;check.start(QStringLiteral(LM_PYTHON_EXECUTABLE),oracle);
    QVERIFY(check.waitForFinished(10000));QVERIFY2(check.exitCode()==0,check.readAllStandardError().constData());
    const auto readonly=dir.filePath("readonly mixed script.odt");
    QFile readonlyFile(readonly);QVERIFY(readonlyFile.open(QIODevice::ReadOnly));const auto original=readonlyFile.readAll();
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/options readonly profile";
    lm::DocumentSession readOnly(config);readOnly.open(QUrl::fromLocalFile(readonly),true);
    QTRY_VERIFY_WITH_TIMEOUT(readOnly.ready(),20000);QVERIFY(readOnly.readOnly());
    QVERIFY(!readOnly.insertTableWithOptions(4,2,true,true,readOnly.documentEpoch()));
    QVERIFY(!readOnly.dirty());QFile unchanged(readonly);QVERIFY(unchanged.open(QIODevice::ReadOnly));QCOMPARE(unchanged.readAll(),original);
  }
  void documentInsertionApiWorkflow() {
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto blankFixture = fixtureDir.filePath("mixed script formatting.odt");
    const auto importFixture =
        fixtureDir.filePath("formatting validation.odt");
    QVERIFY(QFileInfo::exists(blankFixture));
    QVERIFY(QFileInfo::exists(importFixture));
    const auto target = work.path() + "/insert document target 中文.odt";
    const auto imported = work.path() + "/import source 中文.odt";
    QVERIFY(QFile::copy(blankFixture, target));
    QVERIFY(QFile::copy(importFixture, imported));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto targetOriginal = bytes(target);
    const auto importedOriginal = bytes(imported);
    QVERIFY(!targetOriginal.isEmpty() && !importedOriginal.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/insert-document-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy inserted(&owned,
                        &lm::DocumentSession::documentInsertionFinished);
    QSignalSpy selected(&owned, &lm::DocumentSession::selectionReady);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy invalidations(&owned, &lm::DocumentSession::invalidated);
    const auto receipt = [&](const QString &command, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == command)
          return true;
      return false;
    };
    const auto selectAll = [&] {
      const auto from = selected.size();
      auto fromResult = results.size();
      owned.command(".uno:GoToStartOfDoc");
      QTRY_VERIFY_WITH_TIMEOUT(
          receipt(".uno:GoToStartOfDoc", fromResult), 10000);
      fromResult = results.size();
      owned.command(".uno:SelectAll");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", fromResult), 10000);
      owned.requestSelection();
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(), from + 1, 10000);
    };
    const auto saveTo = [&](const QString &path) {
      const auto from = saved.size();
      owned.save(QUrl::fromLocalFile(path));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), from + 1, 10000);
      QVERIFY(saved.last()[0].toBool());
    };

    QVERIFY(!owned.insertDocument(QUrl::fromLocalFile(imported),
                                  owned.documentEpoch()));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);
    auto *action = registry.get("writer.insertDocument");
    QVERIFY(action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:InsertDoc"));
    QCOMPARE(action->label, QString("Text from File..."));
    const auto epoch = owned.documentEpoch();

    for (const auto &url : QList<QUrl>{
             {}, QUrl("https://example.invalid/sample.odt"),
             QUrl::fromLocalFile(work.path() + "/missing.odt"),
             QUrl::fromLocalFile(work.path())}) {
      QVERIFY(!owned.insertDocument(url, epoch));
      QVERIFY(!owned.dirty());
      QCOMPARE(bytes(target), targetOriginal);
    }
    QVERIFY(!owned.insertDocument(QUrl::fromLocalFile(imported), epoch - 1));
    QVERIFY(!owned.dirty());
    const auto wrongExtension = work.path() + "/valid package.docx";
    QVERIFY(QFile::copy(imported, wrongExtension));
    QVERIFY(!owned.insertDocument(QUrl::fromLocalFile(wrongExtension), epoch));
    QVERIFY(!owned.dirty());
    QFile oversized(work.path() + "/oversized.odt");
    QVERIFY(oversized.open(QIODevice::WriteOnly));
    QVERIFY(oversized.resize(32 * 1024 * 1024 + 1));
    oversized.close();
    QVERIFY(!owned.insertDocument(QUrl::fromLocalFile(oversized.fileName()),
                                  epoch));
    QVERIFY(!owned.dirty());

    const auto rawResults = results.size();
    owned.command(".uno:InsertDoc", "{}");
    QCOMPARE(results.size(), rawResults);
    QVERIFY(!owned.dirty());
    QVERIFY(owned.error().contains("typed Text from File API"));

    QFile malformed(work.path() + "/malformed.odt");
    QVERIFY(malformed.open(QIODevice::WriteOnly));
    malformed.write("Controlled non-ODT bytes");
    malformed.close();
    auto fromInsertion = inserted.size();
    QVERIFY(owned.insertDocument(QUrl::fromLocalFile(malformed.fileName()),
                                 epoch));
    QVERIFY(owned.documentInsertionPending());
    QVERIFY(!owned.documentInsertionAvailable());
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), fromInsertion + 1, 10000);
    QVERIFY(!inserted.last()[2].toBool());
    QVERIFY(inserted.last()[3].toString().contains("valid local"));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(), 10000);
    QVERIFY(owned.ready() && owned.documentInsertionAvailable());
    QCOMPARE(bytes(target), targetOriginal);

#ifdef Q_OS_UNIX
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] {
      if (owned.engineProcessId() == pid)
        ::kill(pid, SIGCONT);
    });
    fromInsertion = inserted.size();
    QVERIFY(owned.insertDocument(QUrl::fromLocalFile(imported),
                                 owned.documentEpoch()));
    QFile changed(imported);
    QVERIFY(changed.open(QIODevice::WriteOnly | QIODevice::Truncate));
    changed.write("Source changed after UI validation");
    changed.close();
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), fromInsertion + 1, 10000);
    QVERIFY(!inserted.last()[2].toBool());
    QVERIFY(inserted.last()[3].toString().contains("changed before"));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(), 10000);
    QVERIFY(QFile::remove(imported));
    QVERIFY(QFile::copy(importFixture, imported));
    QCOMPARE(bytes(imported), importedOriginal);

    owned.open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeStale = qScopeGuard([&] {
      if (owned.engineProcessId() == pid)
        ::kill(pid, SIGCONT);
    });
    owned.command(".uno:GoToEndOfDoc");
    fromInsertion = inserted.size();
    QVERIFY(owned.insertDocument(QUrl::fromLocalFile(imported),
                                 owned.documentEpoch()));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeStale.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), fromInsertion + 1, 10000);
    QVERIFY(!inserted.last()[2].toBool());
    QVERIFY(inserted.last()[3].toString().contains("changed"));
    // The rejected typed insertion removes its own edit intent. The raw
    // navigation command is conservatively classified and may retain an
    // unrelated unknown-dirty fence until the controlled document is reopened.
#endif

    owned.open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);
    fromInsertion = inserted.size();
    QVERIFY(owned.insertDocument(QUrl::fromLocalFile(imported),
                                 owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), fromInsertion + 1, 20000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QCOMPARE(inserted.last()[1].toString(), QFileInfo(imported).fileName());
    QVERIFY(!owned.documentInsertionPending());
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    selectAll();
    const auto importedText = selected.last()[0].toString();
    QVERIFY(importedText.contains("Alpha formatting sample."));
    QVERIFY(importedText.contains("Beta formatting sample."));
    QCOMPARE(bytes(target), targetOriginal);
    QCOMPARE(bytes(imported), importedOriginal);

    const auto insertedPath = work.path() + "/document inserted.odt";
    const auto undoPath = work.path() + "/document insertion undo.odt";
    const auto redoPath = work.path() + "/document insertion redo.odt";
    const auto reopenedPath = work.path() + "/document insertion reopened.odt";
    saveTo(insertedPath);
    QVERIFY(!owned.dirty());
    auto fromResult = results.size();
    auto fromInvalidation = invalidations.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", fromResult), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(invalidations.size() > fromInvalidation, 10000);
    QTest::qWait(1000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    // Writer can retain the pre-Undo text selection object after removing the
    // imported range. Verify the serialized package below instead of treating
    // getTextSelection() as document-content truth across this boundary.
    saveTo(undoPath);
    fromResult = results.size();
    fromInvalidation = invalidations.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", fromResult), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(invalidations.size() > fromInvalidation, 10000);
    QTest::qWait(1000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty(), 10000);
    selectAll();
    QVERIFY(selected.last()[0].toString().contains("Alpha formatting sample."));
    saveTo(redoPath);
    owned.close();
    QTRY_VERIFY(!owned.ready());
    owned.open(QUrl::fromLocalFile(redoPath));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    selectAll();
    QVERIFY(selected.last()[0].toString().contains("Beta formatting sample."));
    saveTo(reopenedPath);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_document_insertion.py"),
                  blankFixture, importFixture, insertedPath, undoPath,
                  redoPath, reopenedPath});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly =
        fixtureDir.filePath("readonly mixed script.odt");
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !owned.documentInsertionAvailable());
    QVERIFY(!owned.insertDocument(QUrl::fromLocalFile(imported),
                                  owned.documentEpoch()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);

#ifdef Q_OS_UNIX
    owned.open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);
    const auto crashPid = pid_t(owned.engineProcessId());
    QVERIFY(crashPid > 0 && ::kill(crashPid, SIGSTOP) == 0);
    auto crashResume = qScopeGuard([&] {
      if (owned.engineProcessId() == crashPid)
        ::kill(crashPid, SIGCONT);
    });
    fromInsertion = inserted.size();
    QVERIFY(owned.insertDocument(QUrl::fromLocalFile(imported),
                                 owned.documentEpoch()));
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    crashResume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), fromInsertion + 1, 10000);
    QVERIFY(!inserted.last()[2].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),
                             10000);
    QVERIFY(owned.dirty() && !owned.documentInsertionPending());
    QCOMPARE(bytes(target), targetOriginal);
    QCOMPARE(bytes(imported), importedOriginal);
    owned.open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);
    QVERIFY(!owned.dirty());
#endif
  }
  void documentImportPreservesUndoOnUnsupportedPageStyle() {
    const auto fixtures = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto path = work.path() + "/import history target.odt";
    QVERIFY(QFile::copy(fixtures.filePath("mixed script formatting.odt"), path));
    QFile existing(path);
    QVERIFY(existing.open(QIODevice::ReadOnly));
    const auto sourceBytes = existing.readAll();
    existing.close();
    const auto target = QUrl::fromLocalFile(path);
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/import-history-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy inserted(&owned, &lm::DocumentSession::documentInsertionFinished);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    owned.open(target);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.documentInsertionAvailable() &&
                             owned.undoRedoHistoryKnown(), 20000);
    const auto epoch = owned.documentEpoch();
    const auto decline = [&](const char *variant, const char *message) {
      const auto url = QUrl::fromLocalFile(
          fixtures.filePath(QString("import page-style %1.odt").arg(variant)));
      QVERIFY(QFileInfo::exists(url.toLocalFile()));
      const auto priorCount = inserted.size();
      const auto undo = owned.undoHistory();
      const auto redo = owned.redoHistory();
      const bool dirty = owned.dirty();
      QVERIFY(owned.insertDocument(url, epoch));
      QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), priorCount + 1, 10000);
      QVERIFY(!inserted.last()[2].toBool());
      QVERIFY(inserted.last()[3].toString().contains(QString::fromLatin1(message)));
      QTRY_VERIFY(owned.ready() && owned.documentInsertionAvailable() &&
                  owned.undoRedoHistoryKnown() && owned.dirty() == dirty);
      QCOMPARE(owned.undoHistory(), undo);
      QCOMPARE(owned.redoHistory(), redo);
      QCOMPARE(owned.documentEpoch(), epoch);
      QCOMPARE(owned.documentUrl(), target);
      QVERIFY(saved.isEmpty());
      QVERIFY(existing.open(QIODevice::ReadOnly));
      QCOMPARE(existing.readAll(), sourceBytes);
      existing.close();
    };

    QVERIFY(!owned.dirty() && owned.undoHistory().isEmpty());
    decline("header", "page headers or footers");
    owned.paste("Prior editable text");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown() &&
                owned.undoHistory().size() == 1 && owned.documentInsertionAvailable());
    const auto originalUndo = owned.undoHistory();
    decline("header", "page headers or footers");
    decline("footer", "page headers or footers");
    decline("malformed", "could not be checked for safe insertion");

    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last().first().toBool() && !owned.dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), {
        "-c",
        "import sys, zipfile\n"
        "with zipfile.ZipFile(sys.argv[1]) as doc:\n"
        "    body = doc.read('content.xml')\n"
        "    assert b'Prior editable text' in body\n"
        "    assert b'Right-page chapter starts here' not in body\n"
        "    assert b'Controlled imported page' not in doc.read('styles.xml')\n",
        path});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    QCOMPARE(owned.undoHistory(), originalUndo);
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_COMPARE(owned.redoHistory(), originalUndo);
    QVERIFY(owned.undoHistory().isEmpty());
    QVERIFY(owned.dirty());
  }
  void embeddedImageApiWorkflow_data() {
    QTest::addColumn<QString>("suffix");
    QTest::addColumn<QByteArray>("encoding");
    QTest::newRow("png") << QStringLiteral(".png") << QByteArrayLiteral("PNG");
    QTest::newRow("jpeg") << QStringLiteral(".JPEG") << QByteArrayLiteral("JPEG");
  }
  void embeddedImageApiWorkflow() {
    QFETCH(QString, suffix);
    QFETCH(QByteArray, encoding);
    QTemporaryDir imageFiles(work.path() + "/image-api-XXXXXX");
    QVERIFY(imageFiles.isValid());
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath("mixed script formatting.odt");
    const auto source = imageFiles.path() + "/image source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config=lm::RuntimeConfig::discover();config.profile=imageFiles.path()+"/image-api-profile";
    lm::DocumentSession owned(config);
    QSignalSpy rejected(&owned,&lm::DocumentSession::imageInsertionRejected);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned,&lm::DocumentSession::saved);
    const auto bytes=[](const QString &path) { QFile f(path); if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll(); };
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto imagePath=imageFiles.path()+"/图像 sample"+suffix;
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<image.height();++y)for(int x=120;x<image.width();++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(imagePath,encoding.constData()));
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    const auto epoch=owned.documentEpoch();
    const auto receipt=[&](const QString &command,int from) {
      for(int i=from;i<results.size();++i) {
        const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();
        if(r.value("commandName").toString()==command)return true;
      } return false;
    };
    for(const auto &url:QList<QUrl>{{},QUrl("https://example.invalid/image.png"),QUrl::fromLocalFile(imageFiles.path()+"/missing.png"),QUrl::fromLocalFile(imageFiles.path())}) {
      QVERIFY(!owned.insertImage(url,epoch));QVERIFY(!owned.dirty());QCOMPARE(bytes(source),original);
    }
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),epoch-1));QVERIFY(!owned.dirty());
    QFile invalid(imageFiles.path()+"/invalid"+suffix);QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("Controlled undecodable image bytes");invalid.close();
    auto n=rejected.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(invalid.fileName()),epoch));
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_VERIFY(!owned.dirty());QVERIFY(owned.ready());QCOMPARE(bytes(source),original);
    const auto wrongExtension = imageFiles.path() + "/mismatched" +
        (encoding == "PNG" ? ".jpg" : ".png");
    QVERIFY(QFile::copy(imagePath, wrongExtension));
    n = rejected.size();
    const auto beforeMismatch = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(wrongExtension), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), n + 1, 10000);
    QTRY_VERIFY(!owned.dirty());
    QVERIFY(!receipt(".uno:InsertGraphic", beforeMismatch));
    if (encoding == "JPEG") {
      const auto largeImagePath = imageFiles.path() + "/over decoded budget.jpg";
      QImage largeImage(4096, 2049, QImage::Format_Grayscale8);
      largeImage.fill(128);
      QVERIFY(largeImage.save(largeImagePath, "JPEG"));
      n = rejected.size();
      const auto beforeLargeImage = results.size();
      QVERIFY(owned.insertImage(QUrl::fromLocalFile(largeImagePath), epoch));
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), n + 1, 10000);
      QTRY_VERIFY(!owned.dirty());
      QVERIFY(!receipt(".uno:InsertGraphic", beforeLargeImage));
    }
    QFile oversized(imageFiles.path()+"/oversized"+suffix);QVERIFY(oversized.open(QIODevice::WriteOnly));QVERIFY(oversized.resize(16*1024*1024+1));oversized.close();
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(oversized.fileName()),epoch));QVERIFY(!owned.dirty());
    owned.command(".uno:SelectAll");QTRY_VERIFY(owned.textSelectionValid() && owned.anchorPosition()!=owned.cursorPosition());
    QVERIFY(!owned.imageInsertionAvailable());QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),epoch));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
#ifdef Q_OS_UNIX
    const auto pid=owned.engineProcessId();QVERIFY(pid>0);QVERIFY(::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    // The current UI context is still the old caret while the helper is stopped.
    // Revalidate on the native side after the queued navigation actually executes.
    owned.command(".uno:GoToEndOfDoc");n=rejected.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch()));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QVERIFY(owned.ready());QCOMPARE(bytes(source),original);
    // Unknown navigation dirty may be conservative; the rejected image never mutates.
    owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
#endif
    int from=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic",from),10000);
    bool inserted=false;for(int i=from;i<results.size();++i) { const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertGraphic"))inserted=r["success"]==true; }
    QVERIFY(inserted);QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());QTRY_VERIFY(!owned.imageInsertionAvailable());
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch())); // Never silently replace the selected graphic.
    QVERIFY(!owned.tableInsertionAvailable() && !owned.insertTable(2,2,owned.documentEpoch()));
    const auto insertedPath=imageFiles.path()+"/image inserted.odt",undoPath=imageFiles.path()+"/image undo.odt",redoPath=imageFiles.path()+"/image redo.odt",reopenedPath=imageFiles.path()+"/image reopened.odt";
    const auto saveTo=[&](const QString &path) { owned.save(QUrl::fromLocalFile(path)); };
    n=saved.size();saveTo(insertedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QCOMPARE(bytes(source),original);
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();saveTo(undoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();saveTo(redoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());
    const auto retired=imageFiles.path()+"/retired image"+suffix;QVERIFY(QFile::rename(imagePath,retired));QVERIFY(!QFile::exists(imagePath));
    owned.open(QUrl::fromLocalFile(redoPath));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();saveTo(reopenedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_insertion.py"),fixture,retired,insertedPath,undoPath,redoPath,reopenedPath});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE"); !evidence.isEmpty()) {
      if (encoding == "JPEG") evidence += "/jpeg";
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,retired,insertedPath,undoPath,redoPath,reopenedPath})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=dir.filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);QVERIFY(!readonlyBytes.isEmpty());
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !owned.imageInsertionAvailable());
    from=results.size();QVERIFY(!owned.insertImage(QUrl::fromLocalFile(retired),owned.documentEpoch()));QVERIFY(!owned.dirty());QCOMPARE(results.size(),from);QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void pdfExportTimeoutAndCrash() {
#ifdef Q_OS_UNIX
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/pdf-timeout-profile";
    lm::DocumentSession owned(config);
    const auto timeoutSource=work.path()+"/owned timeout source 中文.odt";
    QVERIFY(QFile::copy(document,timeoutSource));
    owned.open(QUrl::fromLocalFile(timeoutSource));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    owned.paste("Export timeout unsaved 中文");QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto url=owned.documentUrl();QSignalSpy exported(&owned,&lm::DocumentSession::exportedPdf),saved(&owned,&lm::DocumentSession::saved);
    PdfViewerCapture viewer;
    QDesktopServices::setUrlHandler("file", &viewer, "capture");
    const auto restoreViewer = qScopeGuard([] { QDesktopServices::unsetUrlHandler("file"); });
    const auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0);QVERIFY(::kill(pid,SIGSTOP)==0);
    const auto cleanup=qScopeGuard([&owned,pid]{if(owned.engineProcessId()==pid)::kill(pid,SIGKILL);});
    owned.exportPdfWithOptions(QUrl::fromLocalFile(work.path()+"/timeout.pdf"),
                              {}, 0, false, 0, owned.documentEpoch(), -1, true);
    QVERIFY(owned.exportPending());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),1,33000);
    QVERIFY(!exported.last()[0].toBool() && !owned.exportPending() && owned.dirty() && owned.recoveryRequired() && !owned.ready());
    QCOMPARE(owned.lifecycle(),lm::DocumentSession::TimedOut);QCOMPARE(owned.documentUrl(),url);QCOMPARE(saved.size(),0);QVERIFY(owned.error().contains("unknown"));
    QVERIFY(viewer.urls.isEmpty());
    const auto newest=QUrl::fromLocalFile(work.path()+"/newest recovery 中文.odt");
    QVERIFY(QFile::copy(document,newest.toLocalFile()));
    bool reentered=false;
    const auto reopenDuringReset=connect(&owned,&lm::DocumentSession::changed,this,[&] {
      if (!reentered && owned.lifecycle()==lm::DocumentSession::Closing) {
        reentered=true;owned.open(newest,true);
      }
    });
    owned.open(url,true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);disconnect(reopenDuringReset);
    QVERIFY(reentered);QCOMPARE(owned.documentUrl(),newest);
    QVERIFY(owned.engineProcessId()!=pid); // Recovery terminates the stalled old helper itself.
    owned.paste("Crash export unsaved");QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto crashPid=pid_t(owned.engineProcessId());QVERIFY(crashPid>0 && crashPid!=pid);QVERIFY(::kill(crashPid,SIGSTOP)==0);
    const auto crashCleanup=qScopeGuard([&owned,crashPid]{if(owned.engineProcessId()==crashPid)::kill(crashPid,SIGKILL);});
    bool completedFailureState=false;
    const auto failureReceipt=connect(&owned,&lm::DocumentSession::exportedPdf,this,[&](bool ok,const QUrl &target) {
      if (!ok && target.fileName()=="crash.pdf")
        completedFailureState=owned.lifecycle()==lm::DocumentSession::Crashed && !owned.ready() && !owned.exportPending() && owned.recoveryRequired();
    });
    owned.exportPdfWithOptions(QUrl::fromLocalFile(work.path()+"/crash.pdf"),
                              {}, 0, false, 0, owned.documentEpoch(), -1, true);
    QVERIFY(owned.exportPending());QVERIFY(::kill(crashPid,SIGKILL)==0);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),2,10000);disconnect(failureReceipt);
    QVERIFY(!exported.last()[0].toBool() && completedFailureState);
    QVERIFY(!owned.exportPending() && !owned.ready() && owned.dirty() && owned.recoveryRequired());QCOMPARE(saved.size(),0);QCOMPARE(owned.documentUrl(),newest);
    QVERIFY(viewer.urls.isEmpty());
#else
    QSKIP("Actual helper signals require Unix; other platforms remain NOT RUN");
#endif
  }
  void epubExportTimeoutAndCrash() {
#ifdef Q_OS_UNIX
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/epub-timeout-profile";
    lm::DocumentSession owned(config);
    const auto timeoutSource =
        work.path() + "/EPUB timeout source 中文.odt";
    QVERIFY(QFile::copy(document, timeoutSource));
    owned.open(QUrl::fromLocalFile(timeoutSource));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    owned.paste("EPUB timeout unsaved 中文");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto url = owned.documentUrl();
    QSignalSpy exported(&owned, &lm::DocumentSession::exportedEpub);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    const auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    const auto cleanup = qScopeGuard([&owned, pid] {
      if (owned.engineProcessId() == pid)
        ::kill(pid, SIGKILL);
    });
    owned.exportEpub(QUrl::fromLocalFile(work.path() + "/timeout.epub"),
                     owned.documentEpoch());
    QVERIFY(owned.exportPending());
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 33000);
    QVERIFY(!exported.last()[0].toBool() && !owned.exportPending() &&
            owned.dirty() && owned.recoveryRequired() && !owned.ready());
    QCOMPARE(owned.lifecycle(), lm::DocumentSession::TimedOut);
    QCOMPARE(owned.documentUrl(), url);
    QCOMPARE(saved.size(), 0);
    QVERIFY(owned.error().contains("unknown"));

    const auto recovered =
        QUrl::fromLocalFile(work.path() + "/EPUB recovered 中文.odt");
    QVERIFY(QFile::copy(document, recovered.toLocalFile()));
    owned.open(recovered, true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.engineProcessId() != pid);
    owned.paste("EPUB crash unsaved");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto crashPid = pid_t(owned.engineProcessId());
    QVERIFY(crashPid > 0 && crashPid != pid && ::kill(crashPid, SIGSTOP) == 0);
    const auto crashCleanup = qScopeGuard([&owned, crashPid] {
      if (owned.engineProcessId() == crashPid)
        ::kill(crashPid, SIGKILL);
    });
    bool failureStateComplete = false;
    const auto failureReceipt = connect(
        &owned, &lm::DocumentSession::exportedEpub, this,
        [&](bool ok, const QUrl &target) {
          if (!ok && target.fileName() == "crash.epub")
            failureStateComplete =
                owned.lifecycle() == lm::DocumentSession::Crashed &&
                !owned.ready() && !owned.exportPending() &&
                owned.recoveryRequired();
        });
    owned.exportEpub(QUrl::fromLocalFile(work.path() + "/crash.epub"),
                     owned.documentEpoch());
    QVERIFY(owned.exportPending());
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
    disconnect(failureReceipt);
    QVERIFY(!exported.last()[0].toBool() && failureStateComplete);
    QVERIFY(!owned.exportPending() && !owned.ready() && owned.dirty() &&
            owned.recoveryRequired());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(owned.documentUrl(), recovered);
#else
    QSKIP("Actual helper signals require Unix; other platforms remain NOT RUN");
#endif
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
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductVersion":"25.8","BuildId":"f48bd21eb74b0791477f054da186b072e103d642"})")
                .isEmpty());
    QVERIFY(lm::RuntimeManifest::validateVersion(
                R"({"ProductName":"LibreOffice","ProductVersion":"25.8","ProductExtension":".3.2","BuildId":"8ca8d55c161d602844f5428fa4b58097424e324e"})")
                .isEmpty());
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
