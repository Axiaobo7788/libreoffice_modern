#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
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

class WriterExportImportTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  QString document;
private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    qputenv("LM_LO_PROFILE", (work.path() + "/profile").toUtf8());
    document = work.path() + "/文档 safety.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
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
  void epubExportCrashRecovery() {
#ifdef Q_OS_UNIX
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.path() + "/EPUB fault source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/epub-fault-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy selection(&owned, &lm::DocumentSession::selectionReady);
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    const auto url = owned.documentUrl();
    commands.trigger("edit.selectAll");
    owned.requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    owned.paste("EPUB export 中文\nSecond line");
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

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
    auto count = htmlExported.size();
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
    owned.close();
    QTRY_VERIFY(!owned.ready() && !owned.exportPending());
#else
    QSKIP("HTML helper disconnect/restart NOT RUN: requires Unix signals");
#endif
  }
  void documentInsertionCrashRecovery() {
#ifdef Q_OS_UNIX
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto blankFixture = fixtureDir.filePath("mixed script formatting.odt");
    const auto importFixture =
        fixtureDir.filePath("formatting validation.odt");
    QVERIFY(QFileInfo::exists(blankFixture));
    QVERIFY(QFileInfo::exists(importFixture));
    const auto target = work.path() + "/insert document fault target 中文.odt";
    const auto imported = work.path() + "/import fault source 中文.odt";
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
    config.profile = work.path() + "/insert-document-fault-profile";
    lm::DocumentSession owned(config);
    QSignalSpy inserted(&owned,
                        &lm::DocumentSession::documentInsertionFinished);
    owned.open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() &&
                                 owned.documentInsertionAvailable(),
                             20000);

    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] {
      if (owned.engineProcessId() == pid)
        ::kill(pid, SIGCONT);
    });
    auto fromInsertion = inserted.size();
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
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
};
QTEST_MAIN(WriterExportImportTests)
#include "WriterExportImportTests.moc"
