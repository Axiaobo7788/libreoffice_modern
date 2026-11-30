#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "engine/BookmarkActions.h"
#include "engine/SectionActions.h"
#include "engine/HyperlinkActions.h"
#include "engine/ReferenceActions.h"
#include "engine/CommentActions.h"
#include "engine/CommentCatalogue.h"
#include "engine/RedlineActions.h"
#include "engine/RedlineCatalogue.h"
#include "engine/writer/review/RedlineDecisionWorkerState.h"
#include "engine/FormattingCatalogue.h"
#include "engine/PageNavigation.h"
#include "engine/writer/formatting/CharacterFormatState.h"
#include "engine/writer/formatting/ListStructureActions.h"
#include "engine/writer/formatting/PageColumnsState.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QProcess>
#include <QSet>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class ExternalUrlCapture : public QObject {
  Q_OBJECT
public:
  QList<QUrl> urls;
  Q_INVOKABLE void capture(const QUrl &url) { urls.append(url); }
};

class FormattingTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  QMap<QString, QString> states;
  QString owned;
  void barrier() {
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
  }
  void key(int code) {
    session->key(LOK_KEYEVENT_KEYINPUT, 0, code);
    barrier();
  }
  void open(const QString &name = "formatting validation.odt",
            const QString &dataTag = {}) {
    auto caseName = QString::fromLatin1(QTest::currentTestFunction());
    if (!dataTag.isEmpty())
      caseName += "-" + dataTag;
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile-" + caseName;
    session = std::make_unique<lm::DocumentSession>(config);
    commands = std::make_unique<lm::CommandRegistry>(session.get());
    states.clear();
    connect(session.get(), &lm::DocumentSession::changed, this, [this] {
      // Reopen/crash must not satisfy assertions with the previous document's
      // callback dictionary. Registry state already has this lifetime guard.
      if (!session->ready()) states.clear();
    });
    connect(session.get(), &lm::DocumentSession::commandState, this,
            [this](const QString &uno, const QString &value) {
              states[uno] = value;
              if (uno == ".uno:FontHeight" || uno == ".uno:CharFontName" ||
                  uno == ".uno:Color" || uno == ".uno:ModifiedStatus" ||
                  uno == ".uno:ResetAttributes" || uno == ".uno:Strikeout" ||
                  uno == ".uno:SuperScript" || uno == ".uno:SubScript" ||
                  uno == ".uno:Shadowed" || uno == ".uno:OutlineFont" ||
                  uno == ".uno:DefaultBullet" || uno == ".uno:DefaultNumbering" ||
                  uno == ".uno:ParaLeftToRight" ||
                  uno == ".uno:ParaRightToLeft" ||
                  uno == ".uno:EditRegion" ||
                  uno.startsWith(".uno:SpacePara"))
                qInfo() << "native formatting state" << uno << value;
            });
    owned = work.path() + "/" + caseName + " 中文 font.odt";
    QFile::remove(owned); // Only this test's owned temporary copy.
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                           .dir().filePath(name), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(), 20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    barrier();
  }
  void verifyResetSave(const QString &phase) {
    QProcess checker;
    checker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                  {QStringLiteral(LM_TEST_SCRIPTS "/verify_reset_odt.py"), owned, phase});
    QVERIFY(checker.waitForFinished(10000));
    const auto errors = checker.readAllStandardError();
    QVERIFY2(checker.exitStatus() == QProcess::NormalExit && checker.exitCode() == 0,
             errors.constData());
    qInfo().noquote() << checker.readAllStandardOutput();
  }
  void verifyAutomaticNoteWorkflow(const QString &commandId, const QString &uno,
                                   const QString &noteClass, const QString &citation,
                                   const QString &body, const QString &prefix) {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto available = [&] {
      return uno == ".uno:InsertFootnote" ? session->footnoteAvailable()
                                           : session->endnoteAvailable();
    };
    const auto insert = [&] {
      return uno == ".uno:InsertFootnote"
          ? session->insertFootnote(session->documentEpoch())
          : session->insertEndnote(session->documentEpoch());
    };
    const auto sourceBytes = bytes(source); QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get(commandId);
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && available());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/" + prefix + " workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000); QVERIFY(saved.last()[0].toBool());
    owned = target; QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/" + prefix + "-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE"); !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");
    const auto staleEpoch = session->documentEpoch() - 1;
    QVERIFY(uno == ".uno:InsertFootnote" ? !session->insertFootnote(staleEpoch)
                                         : !session->insertEndnote(staleEpoch));
    session->command(uno, R"({"NoteAnchorText":{"type":"string","value":"1"}})");
    QVERIFY(!session->dirty()); QCOMPARE(results.size(), 0);
    const auto first = results.size();
    QVERIFY(insert()); QVERIFY(!insert());
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier(); QTRY_COMPARE(session->surroundingText(), QString());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    // Core 25.8 keeps the previous EnabledPayload inside a note. The second
    // real dispatch must prove a native no-op without clearing the first edit.
    const auto nested = results.size(); QVERIFY(insert());
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > nested, 10000);
    receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("success"), QJsonValue(false));
    QTRY_VERIFY(session->error().contains("without changing"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    barrier(); QCOMPARE(session->surroundingText(), QString());

    session->paste(body); barrier(); QTRY_COMPARE(session->surroundingText(), body);
    savePhase("applied");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), QString());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(session->surroundingText().startsWith("Alpha")); savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), body); savePhase("redo");
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess oracle; QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_note.py"),
      noteClass, citation, body}; args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args); QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/" + prefix + " readonly 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"), "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly()); QTRY_COMPARE(states.value(uno), QString("disabled"));
    emit session->commandState(uno, "enabled");
    QVERIFY(!action->enabled && !available()); QVERIFY(!insert());
    session->command(uno); barrier();
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), sourceBytes);
  }
  void verifyNoteCrashRecovery(const QString &uno) {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->lineBreakAvailable() &&
                session->nonBreakingSpaceAvailable() &&
                session->nonBreakingHyphenAvailable() &&
                session->softHyphenAvailable() &&
                session->columnBreakAvailable() &&
                session->pageNumberFieldAvailable() &&
                session->pageCountFieldAvailable() &&
                session->fixedDateFieldAvailable() &&
                session->titleFieldAvailable() &&
                session->footnoteAvailable() && session->endnoteAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly)); const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId(); QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto insert = [&] { return uno == ".uno:InsertLinebreak"
        ? session->insertLineBreak(session->documentEpoch())
        : uno == ".uno:InsertNonBreakingSpace"
        ? session->insertNonBreakingSpace(session->documentEpoch())
        : uno == ".uno:InsertHardHyphen"
        ? session->insertNonBreakingHyphen(session->documentEpoch())
        : uno == ".uno:InsertSoftHyphen"
        ? session->insertSoftHyphen(session->documentEpoch())
        : uno == ".uno:InsertColumnBreak"
        ? session->insertColumnBreak(session->documentEpoch())
        : uno == ".uno:InsertPageNumberField"
        ? session->insertPageNumberField(session->documentEpoch())
        : uno == ".uno:InsertPageCountField"
        ? session->insertPageCountField(session->documentEpoch())
        : uno == ".uno:InsertDateField"
        ? session->insertFixedDateField(session->documentEpoch())
        : uno == ".uno:InsertTitleField"
        ? session->insertTitleField(session->documentEpoch())
        : uno == ".uno:InsertFootnote"
        ? session->insertFootnote(session->documentEpoch())
        : session->insertEndnote(session->documentEpoch()); };
    QVERIFY(insert()); QVERIFY(!insert());
    QVERIFY(!(uno == ".uno:InsertFootnote"
                  ? session->insertEndnote(session->documentEpoch())
                  : session->insertFootnote(session->documentEpoch())));
    QVERIFY(session->dirty() && ::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(), 10000);
    QVERIFY(!session->lineBreakAvailable() &&
            !session->nonBreakingSpaceAvailable() &&
            !session->nonBreakingHyphenAvailable() &&
            !session->softHyphenAvailable() &&
            !session->columnBreakAvailable() &&
            !session->pageNumberFieldAvailable() &&
            !session->pageCountFieldAvailable() &&
            !session->fixedDateFieldAvailable() &&
            !session->titleFieldAvailable() &&
            !session->footnoteAvailable() && !session->endnoteAvailable());
    QSignalSpy protectedClose(session.get(), &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    const auto kind = uno == ".uno:InsertLinebreak" ? QString("line-break")
        : uno == ".uno:InsertNonBreakingSpace" ? QString("non-breaking-space")
        : uno == ".uno:InsertHardHyphen" ? QString("non-breaking-hyphen")
        : uno == ".uno:InsertSoftHyphen" ? QString("soft-hyphen")
        : uno == ".uno:InsertColumnBreak" ? QString("column-break")
        : uno == ".uno:InsertPageNumberField" ? QString("page-number")
        : uno == ".uno:InsertPageCountField" ? QString("page-count")
        : uno == ".uno:InsertDateField" ? QString("fixed-date")
        : uno == ".uno:InsertTitleField" ? QString("title-field")
        : uno == ".uno:InsertFootnote" ? QString("footnote") : QString("endnote");
    const auto recovered = work.path() + "/fresh " + kind + " recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->lineBreakAvailable() &&
                session->nonBreakingSpaceAvailable() &&
                session->nonBreakingHyphenAvailable() &&
                session->softHyphenAvailable() &&
                session->columnBreakAvailable() &&
                session->pageNumberFieldAvailable() &&
                session->pageCountFieldAvailable() &&
                session->fixedDateFieldAvailable() &&
                session->titleFieldAvailable() &&
                session->footnoteAvailable() && session->endnoteAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly)); QCOMPARE(after.readAll(), sourceBytes);
    session->close(true); QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 5000);
#else
    Q_UNUSED(uno);
#endif
  }
  void prepareTrackedRevision() {
    open("mixed script formatting.odt");
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto target = work.path() + "/tracked revision " +
        QString::fromLatin1(QTest::currentTestFunction()) + " 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    key(1028 | 0x2000); // Ctrl+End: controlled insertion at document end.
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:TrackChanges"),
                              QString("true"), 10000);
    session->paste("LM_TRACKED_REVISION_7D3C"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:TrackChanges"),
                              QString("false"), 10000);
    const auto saves = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saves + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // Reopen resets setup-only history so the decision owns the exact one-step
    // Undo/Redo transition asserted by the feature tests.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QVERIFY(session->redlineCatalogueError().isEmpty() && !session->dirty());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
  }
  void prepareTwoTrackedRevisions() {
    open("mixed script formatting.odt");
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto target = work.path() + "/two tracked revisions " +
        QString::fromLatin1(QTest::currentTestFunction()) + " 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:TrackChanges"),
                              QString("true"), 10000);
    key(1029 | 0x2000); // Ctrl+Home.
    session->paste("LM_BULK_REVISION_START_41D2"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    key(1028 | 0x2000); // Ctrl+End.
    session->paste("LM_BULK_REVISION_END_A9C7"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:TrackChanges"),
                              QString("false"), 10000);
    const auto saves = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saves + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    QVERIFY(session->redlineCatalogueError().isEmpty() && !session->dirty());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
  }
private slots:
  void initTestCase() { QVERIFY(work.isValid()); }
  void unsafeFieldUpdateRawDispatchRejected() {
    open("field update validation.odt");
    QFile baseline(owned);
    QVERIFY(baseline.open(QIODevice::ReadOnly));
    const auto baselineBytes = baseline.readAll();
    baseline.close();
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);

    session->command(".uno:UpdateSelectedField");
    QVERIFY(session->error().contains("current-field identity"));
    QVERIFY(session->ready() && !session->dirty() &&
            !session->dirtyStateUnknown());
    QCOMPARE(results.size(), 0);
    session->command(".uno:UpdateAll");
    QVERIFY(session->error().contains("separately verified typed APIs"));
    QVERIFY(session->ready() && !session->dirty() &&
            !session->dirtyStateUnknown());
    QCOMPARE(results.size(), 0);
    session->command(".uno:UpdateAllLinks");
    QVERIFY(session->error().contains("external-link refresh"));
    QVERIFY(session->ready() && !session->dirty() &&
            !session->dirtyStateUnknown());
    QCOMPARE(results.size(), 0);

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/update-all-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    native.open(owned, 79);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.command(".uno:UpdateSelectedField", {}, 992);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), quint64(79));
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(992));
    QVERIFY(unchanged.last()[2].toString().contains("current-field identity"));
    native.command(".uno:UpdateAll", {}, 993);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 2, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), quint64(79));
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(993));
    QVERIFY(unchanged.last()[2].toString().contains("verified typed APIs"));
    native.command(".uno:UpdateAllLinks", {}, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 3, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), quint64(79));
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(994));
    QVERIFY(unchanged.last()[2].toString().contains("external-link refresh"));
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 10000);
    QVERIFY(shutdown.last()[0].toBool());

    QFile unchangedFile(owned);
    QVERIFY(unchangedFile.open(QIODevice::ReadOnly));
    QCOMPARE(unchangedFile.readAll(), baselineBytes);
  }
  void untypedContentControlRawDispatchRejected() {
    open("blank validation.odt");
    QFile baseline(owned);
    QVERIFY(baseline.open(QIODevice::ReadOnly));
    const auto baselineBytes = baseline.readAll();
    baseline.close();
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const QStringList commands{
        ".uno:InsertContentControl",
        ".uno:InsertPictureContentControl",
        ".uno:InsertCheckboxContentControl",
        ".uno:InsertComboBoxContentControl",
        ".uno:InsertDropdownContentControl",
        ".uno:InsertDateContentControl",
        ".uno:ContentControlProperties",
        ".uno:DeleteContentControl",
    };
    for (const auto &uno : commands) {
      session->command(uno);
      QVERIFY2(session->error().contains("verified typed API"),
               qPrintable(uno + ": " + session->error()));
      QVERIFY(session->ready() && !session->dirty() &&
              !session->dirtyStateUnknown());
      QCOMPARE(results.size(), 0);
    }

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/content-control-raw-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    native.open(owned, 83);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    quint64 intent = 1200;
    for (const auto &uno : commands) {
      native.command(uno, {}, intent);
      QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), int(intent - 1199), 10000);
      QCOMPARE(unchanged.last()[0].toULongLong(), quint64(83));
      QCOMPARE(unchanged.last()[1].toULongLong(), intent);
      QVERIFY2(unchanged.last()[2].toString().contains("verified typed API"),
               qPrintable(uno + ": " + unchanged.last()[2].toString()));
      ++intent;
    }
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 10000);
    QVERIFY(shutdown.last()[0].toBool());

    QFile unchangedFile(owned);
    QVERIFY(unchangedFile.open(QIODevice::ReadOnly));
    QCOMPARE(unchangedFile.readAll(), baselineBytes);
  }
  void reloadRawDispatchRejected() {
    open();
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    const auto pid = session->engineProcessId();

    session->command(".uno:Reload");
    QVERIFY(session->ready());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->engineProcessId(), pid);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(session->error().contains("typed document replacement API"));
    QCOMPARE(results.size(), 0);

    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);

    key(1028 | 0x2000); // Ctrl+End.
    session->key(LOK_KEYEVENT_KEYINPUT, 'R', 0);
    barrier();
    QTRY_VERIFY(session->dirty());
    const auto selectionCount = selection.size();
    session->command(".uno:Reload");
    QVERIFY(session->ready() && session->dirty());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->engineProcessId(), pid);
    QVERIFY(session->error().contains("typed document replacement API"));
    QCOMPARE(results.size(), 0);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(selection.size() > selectionCount, 10000);

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(session->ready() && !session->dirty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/reload-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    native.open(owned, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.command(".uno:Reload", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), quint64(77));
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(991));
    QVERIFY(unchanged.last()[2].toString().contains(
        "typed document replacement API"));
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 10000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void repeatRawDispatchRejected() {
    open("mixed script formatting.odt");
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    const auto pid = session->engineProcessId();

    session->command(".uno:Repeat");
    QVERIFY(session->ready());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->engineProcessId(), pid);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(session->error().contains("observable native repeat target"));
    QCOMPARE(results.size(), 0);
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    key(1028 | 0x2000); // Ctrl+End.
    session->paste("R");
    barrier();
    const auto afterEdit = session->surroundingText();
    QVERIFY(afterEdit.contains("R"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);

    session->command(".uno:Repeat");
    QVERIFY(session->ready() && session->dirty());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->engineProcessId(), pid);
    QVERIFY(session->error().contains("observable native repeat target"));
    QCOMPARE(results.size(), 0);
    barrier();
    QCOMPARE(session->surroundingText(), afterEdit);

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(session->surroundingText() != afterEdit);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QCOMPARE(session->surroundingText(), afterEdit);

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(session->ready() && !session->dirty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/repeat-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    native.open(owned, 78);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.command(".uno:Repeat", {}, 992);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QCOMPARE(unchanged.last()[0].toULongLong(), quint64(78));
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(992));
    QVERIFY(unchanged.last()[2].toString().contains(
        "observable native repeat target"));
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 10000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void pasteUnformattedWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("edit.pasteUnformatted");
    auto *special = commands->get("edit.pasteSpecial");
    QVERIFY(action && action->uno == ".uno:PasteUnformatted" &&
            !action->checkable && !action->requiresValue &&
            action->shortcut.isEmpty());
    QVERIFY(special && special->uno == ".uno:PasteSpecial" &&
            !special->checkable && !special->requiresValue &&
            special->shortcut == "Ctrl+Shift+V");
    QSignalSpy chooser(commands.get(),
                       &lm::CommandRegistry::pasteSpecialRequested);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto target = work.path() + "/paste unformatted 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/paste-unformatted-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    auto *htmlOnly = new QMimeData;
    htmlOnly->setHtml("<p><b>HTML only stays available through the chooser</b></p>");
    QGuiApplication::clipboard()->setMimeData(htmlOnly);
    QTRY_VERIFY(!action->enabled);
    QTRY_VERIFY(special->enabled);
    QCOMPARE(commands->pasteSpecialFormats(), QStringList{"html"});
    QVERIFY(commands->trigger("edit.pasteSpecial"));
    QCOMPARE(chooser.size(), 1);
    QVERIFY(!session->dirty()); // Opening the chooser is read-only.
    QVERIFY(!session->pastePlainClipboard(session->documentEpoch() - 1));
    QVERIFY(!session->pastePlainClipboard(session->documentEpoch()));
    QVERIFY(!session->dirty());

    auto *oversize = new QMimeData;
    oversize->setText(QString(16 * 1024 * 1024 + 1, QLatin1Char('x')));
    QGuiApplication::clipboard()->setMimeData(oversize);
    QTRY_VERIFY(!action->enabled && !special->enabled);
    QVERIFY(commands->pasteSpecialFormats().isEmpty());
    QVERIFY(!commands->trigger("edit.pasteSpecial"));
    QCOMPARE(chooser.size(), 1);
    QVERIFY(!session->dirty());

    const QString plain = QStringLiteral("Plain clipboard 中文");
    auto *rich = new QMimeData;
    rich->setText(plain);
    rich->setHtml("<p><b>Plain clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(rich);
    QTRY_VERIFY(action->enabled && special->enabled);
    QCOMPARE(commands->pasteSpecialFormats(),
             (QStringList{"html", "plain"}));
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QVERIFY(session->textSelectionValid());
    QVERIFY(commands->trigger("edit.pasteUnformatted"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    savePhase("applied");

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    // Undo can restore a multi-paragraph native selection whose A11y context
    // intentionally omits a single surrounding paragraph. The exact saved
    // ODF oracle below proves that both original paragraphs return.
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    savePhase("undo");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(session->dirty());
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), plain);
    QVERIFY(!session->dirty());
    savePhase("reopened");

    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS
                                    "/verify_unformatted_paste.py"),
                     plain};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly mixed script.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto before = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!action->enabled && !special->enabled &&
                !session->plainTextPasteAvailable());
    QVERIFY(commands->pasteSpecialFormats().isEmpty());
    QVERIFY(!session->pastePlainClipboard(session->documentEpoch()));
    QVERIFY(!commands->trigger("edit.pasteUnformatted") &&
            !commands->trigger("edit.pasteSpecial") && !session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), before);
#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(action->enabled && special->enabled && !session->dirty());
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !action->enabled &&
                                 !special->enabled,
                             10000);
    QVERIFY(commands->pasteSpecialFormats().isEmpty());
    QVERIFY(!session->dirty() &&
            !session->pastePlainClipboard(session->documentEpoch()));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(action->enabled && special->enabled);
    QCOMPARE(commands->pasteSpecialFormats(),
             (QStringList{"html", "plain"}));
    QVERIFY(!session->dirty() && session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    session->close(true);
#endif
  }
  void physicalPageNavigationWorkflow() {
    open("多页 validation.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->pageNavigationAvailable()); QCOMPARE(session->physicalPageCount(), 8);
    QSignalSpy finished(session.get(), &lm::DocumentSession::pageNavigationFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    for (int bad : {-1, 0, 9, 65536}) QVERIFY(!session->goToPage(bad, epoch));
    QVERIFY(!session->goToPage(1, epoch - 1));
    session->command(".uno:GotoPage", R"({"Page":{"type":"long","value":8}})");
    QVERIFY(!session->pageNavigationPending() && !session->dirty());
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    const auto snapshots = work.path()+"/page-navigation"; QVERIFY(QDir().mkpath(snapshots));
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QVERIFY(QFile::copy(owned, snapshots+"/"+phase+".odt"));
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/"+phase+".odt")); }
    };
    const auto navigate = [&](int page) {
      QTRY_VERIFY(session->pageNavigationAvailable()); const int count=finished.size();
      QVERIFY(session->goToPage(page,session->documentEpoch()));
      QVERIFY(!session->goToPage(page,session->documentEpoch())); // one outstanding request
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,12000);
      QVERIFY2(finished.last()[4].toString().isEmpty(),qPrintable(finished.last()[4].toString()));
      QCOMPARE(finished.last()[2].toInt(),page); barrier(); QTRY_COMPARE(session->currentPhysicalPage(),page);
      QVERIFY(session->surroundingText().contains(QString("page %1").arg(page),Qt::CaseInsensitive));
      const auto caret=finished.last()[3].toRectF(); QVERIFY(caret.height()>0);
      QVERIFY(caret.y() >= 284+(page-1)*16124 && caret.bottom() <= 16124+(page-1)*16124);
    };
    savePhase("baseline");
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QVERIFY(found.last()[2].toBool());
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()!=session->cursorPosition());
    navigate(8); QVERIFY(!session->dirty());
    // Native backward within-paragraph selection, not a fabricated QML value.
    key(1028 | 0x2000);key(1029);key(1028 | 0x1000);
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()>session->cursorPosition());
    navigate(4); QVERIFY(!session->dirty());
    for (int page : {8,4,1,1,8}) { navigate(page); QVERIFY(!session->dirty()); }
    QVERIFY(!commands->get("edit.undo")->enabled); savePhase("after-navigation");
    key(1029 | 0x2000); session->key(LOK_KEYEVENT_KEYINPUT,'Z',0); barrier();QTRY_VERIFY(session->dirty());
    navigate(1); QVERIFY(session->dirty()); navigate(8); QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));barrier();
    QTRY_COMPARE(states.value(".uno:ModifiedStatus"),QString("false"));
    // Existing save safety deliberately retains unresolved edit intents even
    // after native Undo reports clean. Navigation must preserve that protection.
    QVERIFY(session->dirtyStateUnknown()); savePhase("undo-edit");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));barrier();
    QTRY_VERIFY(session->dirty());savePhase("redo-edit");
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();
    navigate(8); QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_navigation.py"),snapshots});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0 && oracle.exitStatus()==QProcess::NormalExit,oracle.readAllStandardError().constData());qInfo().noquote()<<oracle.readAllStandardOutput();
    const auto readonly = work.path()+"/readonly physical pages 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier();
    QVERIFY(session->readOnly()); owned=readonly;
    const auto bytes=[&]{QFile f(owned);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();}();QVERIFY(!bytes.isEmpty());
    navigate(1);navigate(8);QVERIFY(!session->dirty());session->close();
    QFile f(owned);QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),bytes);
  }
  void physicalPageNavigationNativeGuards() {
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/page-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),results(&native,&lm::LibreOfficeEngine::pageNavigationResult),
      context(&native,&lm::LibreOfficeEngine::textContext),callbacks(&native,&lm::LibreOfficeEngine::callback),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("多页 validation.odt"),77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);QTRY_VERIFY(!context.isEmpty());
    QRectF caret;
    const auto latestCaret=[&]{
      QRectF candidate;
      for (const auto &row:callbacks)
        if(row[1].toInt()==LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR)
          candidate=lm::pageRectangle(row[2].toByteArray(),true);
      return candidate;
    };
    QTRY_VERIFY_WITH_TIMEOUT((caret=latestCaret(),caret.height()>0),20000);
    QVERIFY(caret.height()>0);
    const auto text=QJsonDocument::fromJson(context.last()[1].toByteArray()).object().value("content").toString();
    const auto cursor=context.last()[2].toInt();
    int n=0;
    for (const auto &request:QList<QPair<int,QString>>{{0,text},{9,text},{8,text+"stale"}}) {
      native.goToPage(request.first,request.second,cursor,caret,77,++n);
      QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    }
    native.goToPage(8,text,cursor,caret,76,++n);QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    native.goToPage(8,text,cursor,caret.translated(1,0),77,++n);QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    native.goToPage(8,text,cursor,caret,77,++n);QTRY_COMPARE_WITH_TIMEOUT(results.size(),n,12000);
    QVERIFY2(results.last()[6].toString().isEmpty(),qPrintable(results.last()[6].toString()));QCOMPARE(results.last()[2].toInt(),8);
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void physicalPageNavigationLifecycle() {
    open("多页 validation.odt");QTRY_VERIFY(session->pageNavigationAvailable());
#ifdef Q_OS_UNIX
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy finished(session.get(),&lm::DocumentSession::pageNavigationFinished);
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
  void literalFindWorkflow() {
    open("search validation.odt"); key(1028|0x2000); QTRY_VERIFY(session->findAvailable());
    const auto source = owned;
    const auto target = work.path()+"/literal search 中文.odt";
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved), found(session.get(), &lm::DocumentSession::findFinished);
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000); QVERIFY(saved.last()[0].toBool()); owned=target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path=work.path()+"/find-"+phase+".odt"; QVERIFY(QFile::copy(owned,path)); snapshots.append(path);
      const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if(!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName())); }
    };
    savePhase("baseline");
    for (const auto &bad : {QString(),QString(1025,'x'),QString("a\nb")}) QVERIFY(!session->findLiteral(bad,false,false,session->documentEpoch()));
    QVERIFY(!session->findLiteral("alpha",false,false,session->documentEpoch()-1));
    session->command(".uno:ExecuteSearch",R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->findPending());
    struct Case {QString text, selected;bool backward=false,matchCase=false;int cursor=0;};
    const QList<Case> cases{{"alpha","Alpha",false,false,5},{"alpha","alpha",false,false,11},
      {"alpha","Alpha",false,false,22},{"alpha","Alpha",false,false,5},
      {"alpha","Alpha",true,false,17},{"alpha","alpha",true,true,6},
      {"中文查找","中文查找",false,false,16},{"中文查找","中文查找",false,false,33},
      {"NO_MATCH_37B9","",false,false,33}};
    QList<QRectF> rectangles;
    for (const auto &row:cases) {
      QTRY_VERIFY(session->findAvailable());const auto count=found.size();
      QVERIFY(session->findLiteral(row.text,row.backward,row.matchCase,session->documentEpoch()));
      QVERIFY(session->findPending()); QVERIFY(!session->findLiteral(row.text,row.backward,row.matchCase,session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);
      const auto receipt=found.last(); QCOMPARE(receipt[0].toULongLong(),session->documentEpoch());
      QVERIFY(receipt[1].toULongLong()>0); QVERIFY2(receipt[5].toString().isEmpty(),qPrintable(receipt[5].toString()));
      QCOMPARE(receipt[2].toBool(),!row.selected.isEmpty()); QCOMPARE(receipt[3].toString(),row.selected);
      const auto rectangle=receipt[4].toRectF(); QCOMPARE(rectangle.isEmpty(),row.selected.isEmpty());rectangles.append(rectangle);
      barrier();QTRY_COMPARE(session->cursorPosition(),row.cursor); QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!session->findPending());
    }
    QVERIFY(rectangles[0]!=rectangles[1] && rectangles[1]!=rectangles[2]); QCOMPARE(rectangles[0],rectangles[3]);
    QVERIFY(rectangles[6]!=rectangles[7]);savePhase("searched");
    key(1029|0x2000); session->key(LOK_KEYEVENT_KEYINPUT,'Z',0);barrier();QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto count=found.size();QTRY_VERIFY(session->findAvailable());QVERIFY(session->findLiteral("中文查找",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    // Search selection/receipt and Core's Undo availability are separate
    // callbacks; a successful Find must not stand in for an enabled command.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));barrier();savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));barrier();savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();
    QTRY_VERIFY(session->findAvailable());QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_search.py")};args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode()==0 && oracle.exitStatus()==QProcess::NormalExit,oracle.readAllStandardError().constData());qInfo().noquote()<<oracle.readAllStandardOutput();
    const auto readonly=work.path()+"/literal readonly 中文.odt";
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    QFile f(readonly);QVERIFY(f.open(QIODevice::ReadOnly));const auto original=f.readAll();f.close();
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QVERIFY(session->readOnly());QTRY_VERIFY(session->findAvailable());
    const auto roCount=found.size();QVERIFY(session->findLiteral("中文查找",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),roCount+1,10000);QCOMPARE(found.last()[3].toString(),QString("中文查找"));
    QVERIFY(found.last()[5].toString().isEmpty() && !session->dirty());session->close();QVERIFY(!session->ready() && !session->findPending());
    QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),original);
    QVERIFY(QFile::exists(source));
  }
  void regularExpressionFindNavigation_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void regularExpressionFindNavigation() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly regular expression search.odt"
                  : "regular expression search.odt");
    QCOMPARE(session->readOnly(), readonly);
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto original = source.readAll();
    source.close();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->findAvailable());
    const auto epoch = session->documentEpoch();
    const QString pattern = "Alpha[0-9]+";
    QVERIFY(!session->findRegularExpression(pattern, false, true, epoch + 1));
    QSignalSpy finished(session.get(), &lm::DocumentSession::findFinished);
    struct Search {
      QString pattern;
      QString selection;
      bool backward = false;
      bool regularExpression = true;
    };
    const QList<Search> searches{
        {pattern, "Alpha12"},
        {pattern, "Alpha34"},
        {pattern, "Alpha12"},
        {pattern, "Alpha34", true},
        {pattern, "Alpha12", true},
        {"Missing[0-9]+", {}}, {"[", {}}, {"^", {}}, {pattern, {}, false, false}};
    QList<QRectF> geometry;
    quint64 lastTicket = 0;
    for (const auto &search : searches) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = finished.size();
      const bool started = search.regularExpression
          ? session->findRegularExpression(search.pattern, search.backward, true, epoch)
          : session->findLiteral(search.pattern, search.backward, true, epoch);
      QVERIFY(started);
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
      const auto result = finished.last();
      QCOMPARE(result[0].toULongLong(), epoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QVERIFY2(result[5].toString().isEmpty(), qPrintable(result[5].toString()));
      QCOMPARE(result[2].toBool(), !search.selection.isEmpty());
      QCOMPARE(result[3].toString(), search.selection);
      geometry.append(result[4].toRectF());
      QCOMPARE(geometry.last().isEmpty(), search.selection.isEmpty());
      const bool expectTicket =
          !search.selection.isEmpty() && !search.selection.contains('\n');
      QCOMPARE(session->findMatchTicket(), expectTicket ? ticket : quint64(0));
      if (expectTicket && !readonly)
        QTRY_VERIFY(session->literalReplaceAvailable());
      else
        QVERIFY(!session->literalReplaceAvailable());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    }
    QVERIFY(geometry[0] != geometry[1]);
    QCOMPARE(geometry[2], geometry[0]);
    QCOMPARE(geometry[3], geometry[1]);
    QCOMPARE(geometry[4], geometry[0]);
    QVERIFY(!session->findAllRegularExpression(pattern, true, epoch + 1));
    QSignalSpy allFound(session.get(), &lm::DocumentSession::findAllFinished);
    struct SearchAll {
      QString pattern;
      bool matchCase;
      int count;
    };
    for (const auto &[query, matchCase, count] :
         QList<SearchAll>{{pattern, true, 2}, {pattern, false, 3},
                          {"Missing[0-9]+", true, 0}, {"[", true, 0}, {"^", true, 0}}) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(query, matchCase, epoch));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      const auto result = allFound.last();
      QCOMPARE(result[0].toULongLong(), epoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QCOMPARE(result[2].toInt(), count);
      QVERIFY2(result[4].toString().isEmpty(), qPrintable(result[4].toString()));
      const auto bounds = result[3].toRectF();
      QCOMPARE(bounds.isEmpty(), !count);
      if (count > 0)
        QVERIFY(bounds.contains(geometry[0]) && bounds.contains(geometry[1]));
      QCOMPARE(session->findMatchTicket(), quint64(0));
      QVERIFY(!session->literalReplaceAvailable() && !session->dirty());
      QVERIFY(!session->dirtyStateUnknown());
    }
    QVERIFY(!commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), original);
    source.close();

    // Verify ^$ empty-paragraph regex Find, Find All, wrap, and subsequent
    // search recovery without modifying the shared fixture.
    const QString emptyPath =
        work.path() + "/regular-expression-empty-para-" +
        (readonly ? QStringLiteral("readonly") : QStringLiteral("writable")) +
        ".odt";
    QFile::remove(emptyPath);
    QProcess emptyFixture;
    emptyFixture.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral("-c"),
         QStringLiteral(
             "import sys, zipfile\n"
             "src, dst = sys.argv[1], sys.argv[2]\n"
             "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
             "new = ('<text:p text:style-name=\"Uniform\">First Alpha12 line</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Middle line</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Second Alpha34 line</text:p>')\n"
             "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
             "  for item in zin.infolist():\n"
             "    data = zin.read(item.filename)\n"
             "    if item.filename == 'content.xml':\n"
             "      text = data.decode('utf-8')\n"
             "      assert old in text\n"
             "      data = text.replace(old, new, 1).encode('utf-8')\n"
             "    zout.writestr(item, data)\n"),
         owned, emptyPath});
    QVERIFY(emptyFixture.waitForFinished(10000));
    QVERIFY2(emptyFixture.exitStatus() == QProcess::NormalExit &&
                 emptyFixture.exitCode() == 0,
             emptyFixture.readAllStandardError().constData());
    QFile emptySource(emptyPath);
    QVERIFY(emptySource.open(QIODevice::ReadOnly));
    const auto emptyOriginal = emptySource.readAll();
    emptySource.close();
    QVERIFY(!emptyOriginal.isEmpty());
    session->open(QUrl::fromLocalFile(emptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentEpoch() > epoch, 20000);
    barrier();
    QCOMPARE(session->readOnly(), readonly);
    key(1028 | 0x2000);
    QTRY_VERIFY(session->findAvailable());
    const auto emptyEpoch = session->documentEpoch();
    const auto findEmptyStep = [&](const QString &query, bool backward,
                                   QList<QVariant> &result) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = finished.size();
      QVERIFY(session->findRegularExpression(query, backward, true, emptyEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
      result = finished.last();
      QCOMPARE(result[0].toULongLong(), emptyEpoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QVERIFY2(result[5].toString().isEmpty(), qPrintable(result[5].toString()));
      QVERIFY(result[2].toBool());
      const bool expectTicket = !result[3].toString().contains('\n') &&
                                !result[3].toString().contains('\r');
      QCOMPARE(session->findMatchTicket(), expectTicket ? ticket : quint64(0));
      if (expectTicket && !readonly)
        QTRY_VERIFY(session->literalReplaceAvailable());
      else
        QVERIFY(!session->literalReplaceAvailable());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled &&
              !commands->get("edit.redo")->enabled);
    };
    QList<QVariant> emptyStep1;
    findEmptyStep("^$", false, emptyStep1);
    if (QTest::currentTestFailed()) return;
    const auto rect1 = emptyStep1[4].toRectF();
    QVERIFY(!rect1.isEmpty());
    QCOMPARE(emptyStep1[3].toString(), QString("\n"));
    QList<QVariant> emptyStep2;
    findEmptyStep("^$", false, emptyStep2);
    if (QTest::currentTestFailed()) return;
    const auto rect2 = emptyStep2[4].toRectF();
    QVERIFY(!rect2.isEmpty() && rect2 != rect1);
    QCOMPARE(emptyStep2[3].toString(), QString("\n"));
    QList<QVariant> emptyStep3;
    findEmptyStep("^$", true, emptyStep3);
    if (QTest::currentTestFailed()) return;
    QCOMPARE(emptyStep3[4].toRectF(), rect1);
    QCOMPARE(emptyStep3[3].toString(), QString("\n"));
    QList<QVariant> emptyStep4;
    findEmptyStep("^$", true, emptyStep4);
    if (QTest::currentTestFailed()) return;
    QCOMPARE(emptyStep4[4].toRectF(), rect2);
    QCOMPARE(emptyStep4[3].toString(), QString("\n"));

    QTRY_VERIFY(session->findAvailable());
    QList<QVariant> postFindStep;
    findEmptyStep(pattern, false, postFindStep);
    if (QTest::currentTestFailed()) return;
    QVERIFY(!postFindStep[4].toRectF().isEmpty());
    QVERIFY(postFindStep[3].toString() == QString("Alpha12") ||
            postFindStep[3].toString() == QString("Alpha34"));

    const auto findAllEmptyStep = [&](const QString &query, int expectedCount,
                                      QRectF &allBounds) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(query, true, emptyEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      const auto result = allFound.last();
      QCOMPARE(result[0].toULongLong(), emptyEpoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QCOMPARE(result[2].toInt(), expectedCount);
      QVERIFY2(result[4].toString().isEmpty(), qPrintable(result[4].toString()));
      allBounds = result[3].toRectF();
      QVERIFY(!allBounds.isEmpty());
      QCOMPARE(session->findMatchTicket(), quint64(0));
      QVERIFY(!session->literalReplaceAvailable() && !session->dirty());
      QVERIFY(!session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled &&
              !commands->get("edit.redo")->enabled);
    };
    QRectF emptyAllBounds;
    findAllEmptyStep("^$", 2, emptyAllBounds);
    if (QTest::currentTestFailed()) return;
    QVERIFY(emptyAllBounds.contains(rect1) && emptyAllBounds.contains(rect2));
    QRectF postAllBounds;
    findAllEmptyStep(pattern, 2, postAllBounds);
    if (QTest::currentTestFailed()) return;

    session->close(true);
    QVERIFY(emptySource.open(QIODevice::ReadOnly));
    QCOMPARE(emptySource.readAll(), emptyOriginal);
    emptySource.close();
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), original);
  }
  void literalFindAllWorkflow() {
    open("search validation.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    QTRY_VERIFY(session->findAvailable());
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::findAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto baseline = work.path() + "/find-all-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QVERIFY(!session->findAllLiteral({}, false, session->documentEpoch()));
    QVERIFY(!session->findAllLiteral("alpha", false,
                                     session->documentEpoch() - 1));
    QVERIFY(!session->dirty() && !session->findPending());

    QVERIFY(session->findAllLiteral("alpha", false,
                                    session->documentEpoch()));
    QVERIFY(session->findPending());
    QVERIFY(!session->findAllLiteral("alpha", false,
                                     session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), session->documentEpoch());
    QVERIFY(finished.last()[1].toULongLong() > 0);
    QCOMPARE(finished.last()[2].toInt(), 3);
    const auto allBounds = finished.last()[3].toRectF();
    QVERIFY(!allBounds.isEmpty());
    QVERIFY(finished.last()[4].toString().isEmpty());
    barrier();
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->literalReplaceAvailable());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    QVERIFY(session->findAllLiteral("alpha", true,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QCOMPARE(finished.last()[2].toInt(), 1);
    QVERIFY(!finished.last()[3].toRectF().isEmpty() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty());

    QVERIFY(session->findAllLiteral("NO_MATCH_37B9", false,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QCOMPARE(finished.last()[2].toInt(), 0);
    QVERIFY(finished.last()[3].toRectF().isEmpty() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty());

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto searched = work.path() + "/find-all-searched.odt";
    QVERIFY(QFile::copy(owned, searched));
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_find_all.py"),
         baseline, searched});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    QTRY_VERIFY(session->findAvailable());

    const auto readonly = work.path() + "/find-all readonly \u4e2d\u6587.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QTRY_VERIFY(session->findAvailable());
    QVERIFY(session->findAllLiteral("\u4e2d\u6587\u67e5\u627e", false,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QCOMPARE(finished.last()[2].toInt(), 2);
    QVERIFY(finished.last()[4].toString().isEmpty() && !session->dirty());
    session->close();
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void literalFindAllInCurrentSelection_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void literalFindAllInCurrentSelection() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly scoped search.odt" : "scoped search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    QFile file(owned);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto before = file.readAll();
    file.close();
    QCOMPARE(session->readOnly(), readonly);
    QTRY_VERIFY(session->findAvailable());
    QVERIFY(!session->literalScopedFindAllAvailable());
    key(1028 | 0x2000);
    key(1029 | 0x1000);
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto caret = session->caret();
    QSignalSpy results(session.get(), &lm::DocumentSession::findAllFinished);
    QVERIFY(!session->findAllLiteral("target", true, epoch, false, true,
                                     generation + 1, caret));
    QVERIFY(!session->findAllLiteral("target", true, epoch, false, true,
                                     generation, caret.translated(0, 1)));
    QVERIFY(!session->findPending() && !session->dirty());
    QVERIFY(session->findAllLiteral("target", true, epoch, false, true,
                                    generation, caret));
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QCOMPARE(results.last()[0].toULongLong(), epoch);
    QCOMPARE(results.last()[2].toInt(), 2);
    QVERIFY(!results.last()[3].toRectF().isEmpty());
    QVERIFY2(results.last()[4].toString().isEmpty(),
             qPrintable(results.last()[4].toString()));
    barrier();
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
    QVERIFY(!session->findAllLiteral("Scope", true, epoch, false, true,
                                     generation, caret));
    QVERIFY(!session->findPending());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), before);
  }
  void literalReplaceWorkflow() {
    open("search validation.odt");
    key(1028 | 0x2000);
    const auto originalPath = owned;
    const auto originalText =
        QStringLiteral("Alpha alpha 中文查找 Alpha omega 中文查找.");
    const auto replacedText =
        QStringLiteral("BETA alpha 中文查找 Alpha omega 中文查找.");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstMatchTicket = session->findMatchTicket();
    const auto generation = session->textContextGeneration();
    QVERIFY(firstMatchTicket > 0);
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch() - 1,
        firstMatchTicket, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(),
        firstMatchTicket + 1, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "Alpha", false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", QString(1025, 'x'), false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(!session->dirty());
    QVERIFY(session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QString("alpha"));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->findMatchTicket() > firstMatchTicket);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    if (!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(originalPath,
                          evidence + "/literal-replace-result.odt"));
    }
    session->open(QUrl::fromLocalFile(originalPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_literal_replace.py"),
                  originalPath, replacedText});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    const auto beforeReadonlyFind = found.size();
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), beforeReadonlyFind + 1, 10000);
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BLOCKED", false, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalReplaceAllWorkflow_data() {
    QTest::addColumn<bool>("selectionOnly");
    QTest::newRow("document") << false;
    QTest::newRow("selected-paragraph") << true;
  }
  void literalReplaceAllWorkflow() {
    QFETCH(bool, selectionOnly);
    const auto row = QString::fromLatin1(QTest::currentDataTag());
    open(selectionOnly ? "scoped search.odt" : "search validation.odt", row);
    const auto source = owned;
    const auto originalText = selectionOnly
        ? QStringLiteral("Scope target target")
        : QStringLiteral("Alpha alpha 中文查找 Alpha omega 中文查找.");
    const auto replacedText = selectionOnly
        ? QStringLiteral("Scope CHANGED CHANGED")
        : QStringLiteral("Alpha alpha 已替换 Alpha omega 已替换.");
    const auto query = selectionOnly ? QString("target") : QString("中文查找");
    const auto replacement = selectionOnly ? QString("CHANGED") : QString("已替换");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto selectFirstParagraph = [&] {
      key(1028 | 0x2000); // Ctrl+Home
      key(1029 | 0x1000); // Shift+End on the single rendered line
    };
    if (selectionOnly) {
      QVERIFY(!session->literalScopedReplaceAvailable());
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true, session->caret()));
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      const auto oldGeneration = session->textContextGeneration();
      const auto originalCaret = session->caret();
      const int originalCursor = session->cursorPosition();
      const int originalAnchor = session->anchorPosition();
      key(1029 | 0x2000); // Ctrl+End, into the identical third paragraph
      key(1028);
      key(1029 | 0x1000);
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      QTRY_VERIFY(session->caret() != originalCaret);
      QCOMPARE(session->surroundingText(), originalText);
      QCOMPARE(session->cursorPosition(), originalCursor);
      QCOMPARE(session->anchorPosition(), originalAnchor);
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true, originalCaret));
      key(1028 | 0x2000);
      QTRY_VERIFY(!session->literalScopedReplaceAvailable());
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          oldGeneration, false, true, session->caret()));
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true,
          session->caret().translated(0, 1)));
      QVERIFY(!session->dirty());
    }
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->replaceAllLiteral(
        query, replacement, true, epoch - 1, generation, false, selectionOnly,
        session->caret()));
    QVERIFY(!session->replaceAllLiteral(
        query, replacement, true, epoch, generation + 1, false, selectionOnly,
        session->caret()));
    QVERIFY(!session->replaceAllLiteral(
        "same", "same", true, epoch, generation));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path = work.path() + "/replace-all-" + row + "-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    snapshot("baseline");
    QVERIFY(session->replaceAllLiteral(
        query, replacement, true, epoch, generation, false, selectionOnly,
        session->caret()));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty());
    snapshot("reopened");
    QProcess oracle;
    QStringList arguments{QStringLiteral(
        LM_TEST_SCRIPTS "/verify_literal_replace_all.py")};
    if (selectionOnly)
      arguments.append("--selection");
    arguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), arguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto beforeMissing = replaced.size();
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    if (selectionOnly) {
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
    }
    QVERIFY(session->replaceAllLiteral(
        "NO_MATCH_REPLACE_ALL_37B9", "BAD", true,
        session->documentEpoch(), session->textContextGeneration(),
        false, selectionOnly, session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), beforeMissing + 1, 35000);
    QVERIFY(!replaced.last()[1].toBool() &&
            replaced.last()[2].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->surroundingText(), replacedText);

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath(selectionOnly ? "readonly scoped search.odt"
                                                      : "readonly search.odt");
    QFile readOnlyFile(readOnly); QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll(); readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !session->literalReplaceAllAvailable());
    if (selectionOnly)
      selectFirstParagraph();
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllLiteral(
        query, "BLOCKED", false, session->documentEpoch(),
        session->textContextGeneration(), false, selectionOnly, session->caret()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalReplaceAllCrashRecovery_data() {
    literalReplaceAllWorkflow_data();
  }
  void literalReplaceAllCrashRecovery() {
#ifdef Q_OS_UNIX
    QFETCH(bool, selectionOnly);
    open(selectionOnly ? "scoped search.odt" : "search validation.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QSignalSpy replaced(session.get(),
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
  void literalReplaceLastMatchAndSelectionInvalidation() {
    open("search validation.odt");
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    QVERIFY(session->findLiteral("omega", false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto ticket = session->findMatchTicket();
    QVERIFY(session->replaceCurrentLiteral(
        "omega", "FINAL", true, session->documentEpoch(), ticket,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(replaced.last()[4].toString().isEmpty());
    QVERIFY(!session->literalReplaceAvailable() &&
            session->findMatchTicket() == 0);
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(!session->dirty());

    const auto count = found.size();
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto invalidatedTicket = session->findMatchTicket();
    const auto invalidatedGeneration = session->textContextGeneration();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BLOCKED", false, session->documentEpoch(),
        invalidatedTicket, invalidatedGeneration));
    QVERIFY(!session->dirty() && !session->literalReplacePending());
  }
  void literalReplaceCrashRecovery() {
#ifdef Q_OS_UNIX
    open("search validation.odt");
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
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

    const auto recovered = work.path() + "/fresh literal replace recovery.odt";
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
  void regularExpressionReplaceWorkflow() {
    open("regular expression search.odt");
    key(1028 | 0x2000);
    const auto source = owned;
    const QString originalText = QStringLiteral("Alpha12 plain alpha50 Alpha34.");
    const QString step1Text = QStringLiteral("12-Alpha plain alpha50 Alpha34.");
    const QString step2Text = QStringLiteral("12-Alpha plain alpha50 34-Alpha.");
    QCOMPARE(session->surroundingText(), originalText);
    QVERIFY(session->regularExpressionReplaceSupported());
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstTicket = session->findMatchTicket();
    const auto firstGen = session->textContextGeneration();
    QVERIFY(firstTicket > 0);
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket + 1, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen + 1));
    QVERIFY(!session->replaceCurrentLiteral(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", QString(1025, 'x'), true, epoch, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "a\nb", true, epoch, firstTicket, firstGen));
    QVERIFY(!session->dirty());

    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QString("Alpha34"));
    QCOMPARE(session->surroundingText(), step1Text);
    QVERIFY(session->literalReplaceAvailable());
    const auto secondTicket = session->findMatchTicket();
    QVERIFY(secondTicket > firstTicket);

    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, secondTicket,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(replaced.last()[4].toString().isEmpty());
    QCOMPARE(session->surroundingText(), step2Text);
    QVERIFY(!session->literalReplaceAvailable() &&
            session->findMatchTicket() == 0);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), step1Text);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), step2Text);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), step2Text);
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                  QStringLiteral("--phase"), source,
                  QStringLiteral(R"(["12-Alpha plain alpha50 34-Alpha."])")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Sequential identical-text matches + empty replacement "" + ^$ guard.
    const QString seqPath = work.path() + "/regex-identical-empty.odt";
    QFile::remove(seqPath);
    QProcess seqFixture;
    seqFixture.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral("-c"),
         QStringLiteral(
             "import sys, zipfile\n"
             "src, dst = sys.argv[1], sys.argv[2]\n"
             "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
             "new = ('<text:p text:style-name=\"Uniform\">Alpha12 plain Alpha12 end.</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Tail</text:p>')\n"
             "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
             "  for item in zin.infolist():\n"
             "    data = zin.read(item.filename)\n"
             "    if item.filename == 'content.xml':\n"
             "      data = data.decode('utf-8').replace(old, new, 1).encode('utf-8')\n"
             "    zout.writestr(item, data)\n"),
         QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("regular expression search.odt"),
         seqPath});
    QVERIFY(seqFixture.waitForFinished(10000) && seqFixture.exitCode() == 0);
    session->open(QUrl::fromLocalFile(seqPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto seqEpoch = session->documentEpoch();
    const auto foundBeforeSeq = found.size();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true, seqEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), foundBeforeSeq + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto seqTicket1 = session->findMatchTicket();
    const auto replacedBeforeSeq = replaced.size();
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, seqEpoch, seqTicket1,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replacedBeforeSeq + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QString("Alpha12"));
    QCOMPARE(session->surroundingText(), QString("12-Alpha plain Alpha12 end."));
    QVERIFY(session->literalReplaceAvailable());
    const auto seqTicket2 = session->findMatchTicket();
    QVERIFY(seqTicket2 > seqTicket1);
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "", true, seqEpoch, seqTicket2,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replacedBeforeSeq + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QCOMPARE(session->surroundingText(), QString("12-Alpha plain  end."));
    QVERIFY(!session->literalReplaceAvailable());

    const auto emptyFoundBefore = found.size();
    QVERIFY(session->findRegularExpression("^$", false, true, seqEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), emptyFoundBefore + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("\n"));
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentRegularExpression(
        "^$", "", true, seqEpoch, session->findMatchTicket(),
        session->textContextGeneration()));

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly regular expression search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() > seqEpoch, 20000);
    barrier();
    QVERIFY(session->readOnly());
    const auto beforeRoFind = found.size();
    QVERIFY(session->findRegularExpression(
        "(Alpha)([0-9]+)", false, true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), beforeRoFind + 1, 10000);
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":2},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void identicalParagraphsSingleReplace_data() {
    QTest::addColumn<bool>("regularExpression");
    QTest::newRow("regex") << true;
    QTest::newRow("literal") << false;
  }
  void identicalParagraphsSingleReplace() {
    QFETCH(bool, regularExpression);
    const auto row = QString::fromLatin1(QTest::currentDataTag());
    open("regular expression search.odt", row);
    const auto buildOdt = [&](const QString &name, const QString &bodyXml,
                              QString &dst) {
      dst = work.path() + "/" + name + "-" + row + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral("-c"),
           QStringLiteral(
               "import sys, zipfile\n"
               "src, dst, new = sys.argv[1], sys.argv[2], sys.argv[3]\n"
               "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
               "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
               "  for item in zin.infolist():\n"
               "    data = zin.read(item.filename)\n"
               "    if item.filename == 'content.xml':\n"
               "      text = data.decode('utf-8')\n"
               "      assert old in text\n"
               "      data = text.replace(old, new, 1).encode('utf-8')\n"
               "    zout.writestr(item, data)\n"),
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir().filePath("regular expression search.odt"),
           dst, bodyXml});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto verifyXml = [&](const QString &path, const QString &expectedJson) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                    QStringLiteral("--phase"), path, expectedJson});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const QString twoIdentical = QStringLiteral(
        "<text:p text:style-name=\"Uniform\">Alpha12</text:p>"
        "<text:p text:style-name=\"Uniform\">Alpha12</text:p>");
    const QString pattern =
        regularExpression ? QStringLiteral("Alpha[0-9]+")
                          : QStringLiteral("Alpha12");
    const auto findQuery = [&](bool backward, quint64 epoch) {
      return regularExpression
          ? session->findRegularExpression(pattern, backward, true, epoch)
          : session->findLiteral(pattern, backward, true, epoch);
    };
    const auto replaceCurrent = [&](const QString &replacement, quint64 epoch,
                                    quint64 ticket, quint64 gen) {
      return regularExpression
          ? session->replaceCurrentRegularExpression(
                pattern, replacement, true, epoch, ticket, gen)
          : session->replaceCurrentLiteral(
                pattern, replacement, true, epoch, ticket, gen);
    };

    // 1. Forward single Replace across consecutive identical paragraphs.
    QString fwdPath;
    buildOdt("ident-fwd", twoIdentical, fwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(fwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    QVERIFY(findQuery(false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstTicket = session->findMatchTicket();
    QVERIFY(firstTicket > 0);

    QVERIFY(replaceCurrent("Beta", epoch, firstTicket,
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(replaced.last()[6].toString().isEmpty());
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto secondTicket = session->findMatchTicket();
    QVERIFY(secondTicket > firstTicket);

    // Immediate Step 2 without re-finding replaces Paragraph 2 cleanly.
    QVERIFY(replaceCurrent("Beta", epoch, secondTicket,
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(!session->literalReplaceAvailable());
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta"));

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(session->surroundingText(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(fwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() > epoch,
                             20000);
    barrier();
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta"));
    verifyXml(fwdPath, QStringLiteral(R"(["Beta", "Beta"])"));

    // 2. Backward single Replace across consecutive identical paragraphs.
    QString bwdPath;
    buildOdt("ident-bwd", twoIdentical, bwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(bwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    const auto bwdEpoch = session->documentEpoch();
    const auto bwdFoundBefore = found.size();
    QVERIFY(findQuery(true, bwdEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), bwdFoundBefore + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto bwdReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("Gamma", bwdEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), bwdReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(replaceCurrent("Gamma", bwdEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), bwdReplaceBefore + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    const auto savedBeforeBwd = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBeforeBwd + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(bwdPath, QStringLiteral(R"(["Gamma", "Gamma"])"));

    if (!regularExpression)
      return;

    // 3. Regex $0 self-referential & empty "" on consecutive identical paragraphs.
    QString refPath;
    buildOdt("ident-ref", twoIdentical, refPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(refPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto refEpoch = session->documentEpoch();
    const auto refFoundBefore = found.size();
    QVERIFY(findQuery(false, refEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), refFoundBefore + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto refReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("$0", refEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), refReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(replaceCurrent("$0", refEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), refReplaceBefore + 2, 15000);
    // $0 keeps "Alpha12" in Paragraph 1, so Writer wraps back to it.
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());

    QString emptyPath;
    buildOdt("ident-empty", twoIdentical, emptyPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto emptyEpoch = session->documentEpoch();
    const auto emptyFoundBefore = found.size();
    QVERIFY(findQuery(false, emptyEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), emptyFoundBefore + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto emptyReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("", emptyEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(replaceCurrent("", emptyEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyReplaceBefore + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    const auto savedBeforeEmpty = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBeforeEmpty + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyPath, QStringLiteral(R"(["", ""])"));
  }
  void regularExpressionReplaceEdgeCases() {
    open("regular expression search.odt");
    const auto buildOdt = [&](const QString &name, const QString &bodyXml,
                              QString &dst) {
      dst = work.path() + "/" + name + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral("-c"),
           QStringLiteral(
               "import sys, zipfile\n"
               "src, dst, new = sys.argv[1], sys.argv[2], sys.argv[3]\n"
               "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
               "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
               "  for item in zin.infolist():\n"
               "    data = zin.read(item.filename)\n"
               "    if item.filename == 'content.xml':\n"
               "      text = data.decode('utf-8')\n"
               "      assert old in text\n"
               "      data = text.replace(old, new, 1).encode('utf-8')\n"
               "    zout.writestr(item, data)\n"),
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir().filePath("regular expression search.odt"),
           dst, bodyXml});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto verifyXml = [&](const QString &path, const QString &expectedJson) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                    QStringLiteral("--phase"), path, expectedJson});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session.get(),
                           &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);

    // 1. Backward regex Replace after Find Previous (leading <text:s/> space).
    QString bwdPath;
    buildOdt("edge-bwd-regex",
             "<text:p text:style-name=\"Uniform\">Alpha12 mid Alpha34 tail Alpha56.</text:p>",
             bwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(bwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    const auto bwdEpoch = session->documentEpoch();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", true, true, bwdEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha56"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha34"));
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 3, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(session->surroundingText(),
             QStringLiteral(" mid 34-Alpha tail 56-Alpha."));
    for (int i = 0; i < 3; ++i) {
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
    }
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha12 mid Alpha34 tail Alpha56."));
    QTRY_VERIFY(!session->dirty());
    for (int i = 0; i < 3; ++i) {
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
    }
    QCOMPARE(session->surroundingText(),
             QStringLiteral(" mid 34-Alpha tail 56-Alpha."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(bwdPath, QStringLiteral(R"([" mid 34-Alpha tail 56-Alpha."])"));

    // 2. ^$ under Replace All: non-empty cursor, empty cursor, non-empty replacement, no-match.
    QString emptyMultiPath;
    buildOdt("edge-empty-multi",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Second</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Third</text:p>",
             emptyMultiPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyMultiPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QCOMPARE(session->surroundingText(), QStringLiteral("First"));
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyMultiPath, QStringLiteral(R"(["First", "Second", "Third"])"));

    QString emptyCurPath;
    buildOdt("edge-empty-cursor",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Third</text:p>",
             emptyCurPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyCurPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1024);
    QTRY_COMPARE(session->surroundingText(), QString());
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 2, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "FILL", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 3, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyCurPath, QStringLiteral(R"(["First", "FILLThird"])"));

    QString noEmptyPath;
    buildOdt("edge-no-empty",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\">Second</text:p>",
             noEmptyPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(noEmptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "FILL", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 4, 35000);
    QVERIFY(!replacedAll.last()[1].toBool() &&
            replacedAll.last()[2].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // 3. replacement == pattern on matching text (single Replace & Replace All).
    QString samePatPath;
    buildOdt("edge-same-pattern",
             "<text:p text:style-name=\"Uniform\">Alpha12 plain Alpha34.</text:p>",
             samePatPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(samePatPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto patEpoch = session->documentEpoch();
    const auto foundBeforePat = found.size();
    QVERIFY(session->findRegularExpression("Alpha[0-9]+", false, true, patEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), foundBeforePat + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto replaceBeforePat = replaced.size();
    QVERIFY(session->replaceCurrentRegularExpression(
        "Alpha[0-9]+", "Alpha[0-9]+", true, patEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replaceBeforePat + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha34"));
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha[0-9]+ plain Alpha34."));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha12 plain Alpha34."));
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "Alpha[0-9]+", "Alpha[0-9]+", true, patEpoch,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 5, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha[0-9]+ plain Alpha[0-9]+."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(samePatPath,
              QStringLiteral(R"(["Alpha[0-9]+ plain Alpha[0-9]+."])"));
  }
  void regularExpressionReplaceAllWorkflow() {
    open("regular expression search.odt");
    const auto source = owned;
    const QString originalText = QStringLiteral("Alpha12 plain alpha50 Alpha34.");
    const QString replacedText = QStringLiteral("12-Alpha plain alpha50 34-Alpha.");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, generation));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, generation + 1));
    QVERIFY(!session->replaceAllRegularExpression(
        "", "$2-$1", true, epoch, generation));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", QString(1025, 'x'), true, epoch, generation));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path = work.path() + "/regex-replace-all-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    snapshot("baseline");
    QVERIFY(session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, generation));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty());
    snapshot("reopened");
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", snapshots[0], R"(["Alpha12 plain alpha50 Alpha34."])",
         "--phase", snapshots[1], R"(["12-Alpha plain alpha50 34-Alpha."])",
         "--phase", snapshots[2], R"(["Alpha12 plain alpha50 Alpha34."])",
         "--phase", snapshots[3], R"(["12-Alpha plain alpha50 34-Alpha."])",
         "--phase", snapshots[4], R"(["12-Alpha plain alpha50 34-Alpha."])"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // No-match and invalid regex leave !dirty(); replacement == pattern with
    // matchCase=true is NOT rejected by the literal no-op guard.
    for (const auto &[pattern, replacement] :
         QList<QPair<QString, QString>>{
             {"Missing[0-9]+", "$0"}, {"[", "$0"}, {"Alpha[0-9]+", "Alpha[0-9]+"}}) {
      const auto before = replaced.size();
      QTRY_VERIFY(session->literalReplaceAllAvailable());
      QVERIFY(session->replaceAllRegularExpression(
          pattern, replacement, true, session->documentEpoch(),
          session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), before + 1, 35000);
      QVERIFY(!replaced.last()[1].toBool() &&
              replaced.last()[2].toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->surroundingText(), replacedText);
    }

    // Empty replacement "" on regex Replace All.
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto beforeEmptyAll = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "plain ", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), beforeEmptyAll + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QCOMPARE(session->surroundingText(), QString("12-Alpha alpha50 34-Alpha."));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly regular expression search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly() && !session->literalReplaceAllAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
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
      dst = work.path() + "/" + name + ".odt";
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
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy replacedCurrent(session.get(),
                               &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session.get(),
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

    const auto recovered = work.path() + "/fresh-regex-recovery-" +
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
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
  void regularExpressionScopedFindAllWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void regularExpressionScopedFindAllWorkflow() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly regular expression search.odt"
                  : "regular expression search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    const auto target = work.path() + "/scoped-regex-find-all-" +
                        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    QFile::remove(target);
    QProcess builder;
    builder.start(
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
         owned, target});
    QVERIFY(builder.waitForFinished(10000));
    QVERIFY2(builder.exitStatus() == QProcess::NormalExit &&
                 builder.exitCode() == 0,
             builder.readAllStandardError().constData());
    QFile file(target);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto originalBytes = file.readAll();
    file.close();
    session->open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->readOnly(), readonly);
    QVERIFY(session->scopedRegularExpressionSupported());

    const auto selectSpan = [&](int offset, int len) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
      for (int i = 0; i < offset; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
      for (int i = 0; i < len; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      barrier();
    };

    // Multi-paragraph selection (Ctrl+A) must be rejected by worker scope verification.
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!session->selectedText().isEmpty());
    QSignalSpy multiParaFind(session.get(),
                             &lm::DocumentSession::findAllFinished);
    if (session->findAllRegularExpression(
            "Alpha[0-9]+", true, session->documentEpoch(), false, true,
            session->textContextGeneration(), session->caret())) {
      QTRY_COMPARE_WITH_TIMEOUT(multiParaFind.size(), 1, 10000);
      QCOMPARE(multiParaFind.last()[2].toInt(), 0);
      QCOMPARE(multiParaFind.last()[4].toString(),
               tr("The selected range changed or cannot be verified"));
    } else {
      QVERIFY(!session->literalScopedFindAllAvailable());
    }
    // Collapsed cursor must remain excluded at DocumentSession.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QVERIFY(!session->literalScopedFindAllAvailable());
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, session->documentEpoch(), false, true,
        session->textContextGeneration(), session->caret()));

    // Partial single-paragraph selection.
    // LoadReadonly Writer scrolls on unmodified Right; use col 0..19 via Shift+Right
    // on readonly while still excluding Alpha34, Alpha99, P2, and P3.
    const QString scopedSpan = readonly
        ? QStringLiteral("Alpha00 mid Alpha12")
        : QStringLiteral("mid Alpha12 Alpha34 tail");
    const auto selectScopedSpan = [&] {
      selectSpan(readonly ? 0 : 8, readonly ? 19 : 24);
      QTRY_COMPARE(session->selectedText(), scopedSpan);
    };
    selectScopedSpan();
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto gen = session->textContextGeneration();
    const auto caret = session->caret();

    // Stale epoch / generation / caret fail closed without dirtying state.
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch - 1, false, true, gen, caret));
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen + 1, caret));
    QCOMPARE(session->findError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen, caret.translated(0, 1)));
    QCOMPARE(session->findError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->findPending() && !session->dirty());

    QSignalSpy allFound(session.get(), &lm::DocumentSession::findAllFinished);
    QVERIFY(session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen, caret));
    QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), 1, 10000);
    QCOMPARE(allFound.last()[0].toULongLong(), epoch);
    QCOMPARE(allFound.last()[2].toInt(), 2);
    QVERIFY(!allFound.last()[3].toRectF().isEmpty());
    QVERIFY2(allFound.last()[4].toString().isEmpty(),
             qPrintable(allFound.last()[4].toString()));
    barrier();
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    // Anchors remain paragraph-anchored: mid-paragraph boundaries do not match ^/$.
    selectScopedSpan();
    for (const auto &anchorPattern :
         readonly ? QStringList{"Alpha12$"} : QStringList{"^mid", "tail$"}) {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          anchorPattern, true, session->documentEpoch(), false, true,
          session->textContextGeneration(), session->caret()));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 0);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QCOMPARE(session->selectedText(), scopedSpan);
      QVERIFY(!session->dirty());
    }

    // Col-0 selection ("Alpha00 mid") matches ^Alpha[0-9]+ once.
    selectSpan(0, 11);
    QTRY_COMPARE(session->selectedText(), QString("Alpha00 mid"));
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "^Alpha[0-9]+", true, session->documentEpoch(), false, true,
          session->textContextGeneration(), session->caret()));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 1);
      QVERIFY(allFound.last()[4].toString().isEmpty());
    }

    // No-match inside partial selection preserves selection/gen/caret for follow-up Find All.
    selectScopedSpan();
    const auto preservedGen = session->textContextGeneration();
    const auto preservedCaret = session->caret();
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "Outside|Alpha56|Alpha99", true, session->documentEpoch(), false, true,
          preservedGen, preservedCaret));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 0);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QCOMPARE(session->selectedText(), scopedSpan);
      QCOMPARE(session->textContextGeneration(), preservedGen);
      QCOMPARE(session->caret(), preservedCaret);
      QVERIFY(!session->dirty());
    }
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "Alpha[0-9]+", true, session->documentEpoch(), false, true,
          preservedGen, preservedCaret));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 2);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QVERIFY(!session->dirty());
    }
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), originalBytes);
  }
  void regularExpressionScopedReplaceAllWorkflow() {
    open("regular expression search.odt");
    const auto buildThreePara = [&](bool readonly, const QString &name,
                                    QString &dst) {
      dst = work.path() + "/" + name + ".odt";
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
    QString source;
    buildThreePara(false, "scoped-regex-replace-all", source);
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->scopedRegularExpressionSupported());

    const auto selectSpan = [&](bool fromDocEnd, int offset, int len) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, (fromDocEnd ? 1029 : 1028) | 0x2000);
      if (fromDocEnd)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028);
      for (int i = 0; i < offset; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
      for (int i = 0; i < len; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      barrier();
    };

    // Multi-paragraph selection (Ctrl+A) must be rejected by worker scope verification.
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!session->selectedText().isEmpty());
    QSignalSpy multiParaReplace(session.get(),
                                &lm::DocumentSession::literalReplaceAllFinished);
    if (session->replaceAllRegularExpression(
            "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
            session->textContextGeneration(), false, true, session->caret())) {
      QTRY_COMPARE_WITH_TIMEOUT(multiParaReplace.size(), 1, 15000);
      QVERIFY(!multiParaReplace.last()[1].toBool());
      QCOMPARE(multiParaReplace.last()[2].toString(),
               tr("The selected range changed or cannot be verified"));
    } else {
      QVERIFY(!session->literalScopedReplaceAvailable());
    }
    QVERIFY(!session->dirty());
    // Collapsed cursor must remain excluded at DocumentSession.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));

    // Identical P1 vs P3 caret guard.
    selectSpan(false, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    const auto p1Gen = session->textContextGeneration();
    const auto p1Caret = session->caret();
    const auto p1Text = session->surroundingText();

    selectSpan(true, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    QTRY_VERIFY(session->caret() != p1Caret);
    QCOMPARE(session->surroundingText(), p1Text);
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, p1Caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));

    // Re-select P1 and reject stale epoch / generation / caret.
    selectSpan(false, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    const auto epoch = session->documentEpoch();
    const auto gen = session->textContextGeneration();
    const auto caret = session->caret();
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, p1Gen, false, true, caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, gen, false, true, caret));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen + 1, false, true, caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen, false, true,
        caret.translated(0, 1)));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->dirty());

    QSignalSpy replaced(session.get(),
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);

    // Anchor and outside-selection patterns leave !dirty() and selection preserved.
    for (const auto &[pattern, replacement] :
         QList<QPair<QString, QString>>{{"^mid", ""}, {"Outside|Alpha99", "BAD"}}) {
      const auto before = replaced.size();
      QVERIFY(session->replaceAllRegularExpression(
          pattern, replacement, true, epoch, gen, false, true, caret));
      QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), before + 1, 35000);
      QVERIFY(!replaced.last()[1].toBool() &&
              replaced.last()[2].toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->selectedText(),
               QString("mid Alpha12 Alpha34 tail"));
      QCOMPARE(session->caret(), caret);
    }

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path =
          work.path() + "/scoped-regex-replace-all-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    const QString originalP1 =
        QStringLiteral("Alpha00 mid Alpha12 Alpha34 tail Alpha99.");
    const QString replacedP1 =
        QStringLiteral("Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.");
    snapshot("baseline");

    const auto replaceBefore = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen, false, true, caret));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replaceBefore + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedP1);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalP1);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedP1);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedP1);
    QVERIFY(!session->dirty());
    snapshot("reopened");

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", snapshots[0],
         R"(["Alpha00 mid Alpha12 Alpha34 tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[1],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[2],
         R"(["Alpha00 mid Alpha12 Alpha34 tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[3],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[4],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Scoped empty replacement "".
    selectSpan(false, 8, 26);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid 12-Alpha 34-Alpha tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    const auto emptyBefore = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "[0-9]+-Alpha ", "", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyBefore + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QCOMPARE(session->surroundingText(),
             QString("Alpha00 mid tail Alpha99."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess emptyOracle;
    emptyOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", source,
         R"(["Alpha00 mid tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
    QVERIFY(emptyOracle.waitForFinished(10000));
    QVERIFY2(emptyOracle.exitStatus() == QProcess::NormalExit &&
                 emptyOracle.exitCode() == 0,
             emptyOracle.readAllStandardError().constData());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), replacedP1);

    // LoadReadonly + raw .uno:ExecuteSearch Command=3 SearchFlags=0x1800 rejection.
    QString readOnly;
    buildThreePara(true, "readonly-scoped-regex-replace", readOnly);
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    selectSpan(false, 0, 19);
    QTRY_COMPARE(session->selectedText(),
                 QString("Alpha00 mid Alpha12"));
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));
    session->command(
        ".uno:ExecuteSearch",
        R"json({"SearchItem.Command":{"type":"short","value":3},"SearchItem.SearchFlags":{"type":"long","value":6144},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2},"SearchItem.SearchString":{"type":"string","value":"(Alpha)([0-9]+)"},"SearchItem.ReplaceString":{"type":"string","value":"$2-$1"}})json");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalDiacriticWorkflow_data() {
    QTest::addColumn<bool>("readOnly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void literalDiacriticWorkflow() {
    QFETCH(bool, readOnly);
    open(readOnly ? "readonly diacritic search.odt" : "diacritic search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    const auto original = QStringLiteral("cafe café Cafe Café");
    QCOMPARE(session->surroundingText(), original);
    QCOMPARE(session->readOnly(), readOnly);
    QVERIFY(session->diacriticSearchSupported());
    const auto epoch = session->documentEpoch();
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy all(session.get(), &lm::DocumentSession::findAllFinished);
    QSignalSpy replaced(session.get(), &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session.get(), &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);

    const auto findAll = [&](bool matchCase, bool matchDiacritics, int count) {
      const auto size = all.size();
      QVERIFY(session->findAllLiteral("cafe", matchCase, epoch, false, false, 0,
                                      {}, matchDiacritics));
      QTRY_COMPARE_WITH_TIMEOUT(all.size(), size + 1, 10000);
      QVERIFY2(all.last()[4].toString().isEmpty(), qPrintable(all.last()[4].toString()));
      QCOMPARE(all.last()[2].toInt(), count);
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    };
    findAll(false, false, 4);
    findAll(false, true, 2);
    findAll(true, true, 1);

    key(1028 | 0x2000); // Ctrl+Home
    const auto find = [&](const QString &query, bool strict, const QString &expected) {
      const auto size = found.size();
      QVERIFY(session->findLiteral(query, false, true, epoch, false, strict));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), size + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      QCOMPARE(found.last()[3].toString(), expected);
      QTRY_VERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    };
    find("cafe", false, "cafe");
    find("cafe", false, "café");
    find("cafe", true, "cafe");
    QTRY_VERIFY(session->textSelectionValid());
    const auto ticket = session->findMatchTicket();
    QVERIFY(ticket > 0);
    QVERIFY(!session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                            session->textContextGeneration()));
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    if (readOnly) {
      QVERIFY(!session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                              session->textContextGeneration(), false, true));
      QVERIFY(!session->replaceAllLiteral("cafe", "tea", true, epoch,
                                          session->textContextGeneration(), false, false, {}, true));
      QCOMPARE(session->surroundingText(), original);
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
      session->close(true);
      return;
    }

    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                           session->textContextGeneration(), false, true));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(), qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QTRY_COMPARE(session->surroundingText(), QString("tea café Cafe Café"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);

    QTRY_VERIFY(session->literalReplaceAllAvailable());
    QVERIFY(session->replaceAllLiteral("cafe", "tea", false, epoch,
                                       session->textContextGeneration(), false, false, {}, true));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 15000);
    QVERIFY2(replacedAll.last()[1].toBool(), qPrintable(replacedAll.last()[2].toString()));
    const auto expected = QStringLiteral("tea café tea Café");
    QTRY_COMPARE(session->surroundingText(), expected);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_replace.py"), owned, expected});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QCOMPARE(session->surroundingText(), expected);
    QVERIFY(!session->dirty());
  }
  void literalFindNativeGuards() {
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/find-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),results(&native,&lm::LibreOfficeEngine::literalSearchResult),
      allResults(&native,&lm::LibreOfficeEngine::literalFindAllResult),
      unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"),77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    native.findLiteral("alpha",false,false,76,10);QTRY_COMPARE(results.size(),1);QVERIFY(!results.last()[5].toString().isEmpty());
    native.findLiteral(QString(1025,'x'),false,false,77,11);QTRY_COMPARE(results.size(),2);QVERIFY(!results.last()[5].toString().isEmpty());
    native.command(".uno:ExecuteSearch",R"({"SearchItem.Command":{"type":"short","value":3}})",995);
    QTRY_COMPARE(unchanged.size(),1);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(995));
    native.findLiteral("alpha",false,false,77,12);QTRY_COMPARE_WITH_TIMEOUT(results.size(),3,10000);
    QCOMPARE(results.last()[1].toULongLong(),quint64(12));QVERIFY(results.last()[2].toBool() && results.last()[5].toString().isEmpty());
    native.findAllLiteral("alpha",false,76,20);QTRY_COMPARE(allResults.size(),1);QVERIFY(!allResults.last()[4].toString().isEmpty());
    native.findAllLiteral(QString(1025,'x'),false,77,21);QTRY_COMPARE(allResults.size(),2);QVERIFY(!allResults.last()[4].toString().isEmpty());
    native.findAllLiteral("alpha", false, 77, 22, false,
                          lm::LiteralSearchRange{"Alpha", 5, 0, QRectF(1, 1, 1, 1)});
    QTRY_COMPARE(allResults.size(), 3);
    QCOMPARE(allResults.last()[1].toULongLong(), quint64(22));
    QCOMPARE(allResults.last()[2].toInt(), 0);
    QVERIFY(!allResults.last()[4].toString().isEmpty());
    QVERIFY(allResults.last()[5].toBool());
    native.findAllLiteral("alpha", false, 77, 23);
    QTRY_COMPARE_WITH_TIMEOUT(allResults.size(), 4, 10000);
    QCOMPARE(allResults.last()[1].toULongLong(), quint64(23));
    QCOMPARE(allResults.last()[2].toInt(), 3);
    QVERIFY(!allResults.last()[3].toRectF().isEmpty() && allResults.last()[4].toString().isEmpty());
    QVERIFY(!allResults.last()[5].toBool());
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void literalFindLifecycle() {
    open("search validation.odt");QTRY_VERIFY(session->findAvailable());
#ifdef Q_OS_UNIX
    const auto epoch=session->documentEpoch();const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy finished(session.get(),&lm::DocumentSession::findFinished),
      allFinished(session.get(),&lm::DocumentSession::findAllFinished),
      raw(session.get(),&lm::DocumentSession::commandResult);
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
  void footnoteWorkflow() {
    verifyAutomaticNoteWorkflow("writer.insertFootnote", ".uno:InsertFootnote",
                                "footnote", "1", QStringLiteral("Footnote 中文."),
                                "footnote");
  }
  void endnoteWorkflow() {
    verifyAutomaticNoteWorkflow("writer.insertEndnote", ".uno:InsertEndnote",
                                "endnote", "i", QStringLiteral("Endnote 中文."),
                                "endnote");
  }
  void plainTextContentControlWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home: collapsed cursor stays unsupported.
    auto *action = commands->get("writer.insertPlainTextContentControl");
    QVERIFY(action && action->uno == ".uno:InsertPlainTextContentControl" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QVERIFY(!session->textSelectionValid() &&
            !session->plainTextContentControlAvailable() && !action->enabled);
    const auto baseline = work.path() + "/plain-content-control-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    session->command(action->uno);
    QVERIFY(session->error().contains("typed Plain Text Content Control API"));
    QVERIFY(!session->dirty() && results.isEmpty());

    for (int i = 0; i < 5; ++i) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      session->key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    }
    barrier(); // Five native Shift+Right events select exactly "Alpha".
    QTRY_VERIFY(session->textSelectionValid() &&
                session->anchorPosition() != session->cursorPosition());
    QTRY_VERIFY(session->plainTextContentControlAvailable() && action->enabled);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertPlainTextContentControl(epoch - 1, generation));
    QVERIFY(!session->insertPlainTextContentControl(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session.get(),
        &lm::DocumentSession::plainTextContentControlFinished);
    QVERIFY(commands->trigger(action->id));
    QVERIFY(!session->insertPlainTextContentControl(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[2].toBool());
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase, QString *snapshot) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      *snapshot = work.path() + "/plain-content-control-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, *snapshot));
    };
    QString applied;
    savePhase("applied", &applied);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QString undone;
    savePhase("undo", &undone);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QString redone;
    savePhase("redo", &redone);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/plain-content-control-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_plain_text_content_control.py"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/plain-content-control-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", reopened, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    QVERIFY(!session->plainTextContentControlAvailable() && !action->enabled);
    QVERIFY(!session->insertPlainTextContentControl(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
  }
  void plainTextContentControlCrashRecovery() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    for (int i = 0; i < 5; ++i) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      session->key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    }
    barrier();
    QTRY_VERIFY(session->plainTextContentControlAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(
        session.get(),
        &lm::DocumentSession::plainTextContentControlFinished);
    QVERIFY(session->insertPlainTextContentControl(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->plainTextContentControlAvailable() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toString().isEmpty());
    QVERIFY(!session->plainTextContentControlAvailable());
#endif
  }
  void indexEntryWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    auto *action = commands->get("writer.insertIndexEntry");
    QVERIFY(action && action->uno == ".uno:InsertIndexesEntry" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QVERIFY(!session->indexEntryAvailable() && !action->enabled);
    const auto baseline = work.path() + "/index-entry-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    session->command(action->uno);
    QVERIFY(session->error().contains("typed Index Entry API"));
    QVERIFY(!session->dirty() && results.isEmpty());

    for (int i = 0; i < 5; ++i) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      session->key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    }
    barrier();
    QTRY_COMPARE(session->selectedText(), QString("Alpha"));
    QTRY_VERIFY(session->indexEntryAvailable() && action->enabled);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertIndexEntry(epoch - 1, generation));
    QVERIFY(!session->insertIndexEntry(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::indexEntryFinished);
    QSignalSpy requested(commands.get(),
                         &lm::CommandRegistry::insertIndexEntryRequested);
    QVERIFY(commands->trigger(action->id));
    QCOMPARE(requested.size(), 1);
    QVERIFY(session->insertIndexEntry(epoch, generation));
    QVERIFY(!session->insertIndexEntry(epoch, generation));
    QVERIFY(session->indexEntryPending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(finished.last()[2].toString(), QString("Alpha"));
    QVERIFY(finished.last()[4].toString().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase, QString *snapshot) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      *snapshot = work.path() + "/index-entry-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, *snapshot));
    };
    QString applied;
    savePhase("applied", &applied);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QString undone;
    savePhase("undo", &undone);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QString redone;
    savePhase("redo", &redone);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/index-entry-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_index_entry.py"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/index-entry-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", reopened, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    QVERIFY(!session->indexEntryAvailable() && !action->enabled);
    QVERIFY(!session->insertIndexEntry(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty());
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
    QSignalSpy finished(session.get(),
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
  void pageNumberFieldWorkflow() {
    open("mixed script formatting.odt"); key(1029 | 0x2000); // Ctrl+Home.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source); QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.insertPageNumberField");
    QVERIFY(action && action->uno == ".uno:InsertPageNumberField" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->pageNumberFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/page number field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/page-number-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    QVERIFY(!session->insertPageNumberField(session->documentEpoch() - 1));
    session->command(action->uno,
                     R"({"PageNumber":{"type":"string","value":"1"}})");
    QVERIFY(!session->dirty()); QCOMPARE(results.size(), 0);

    const auto first = results.size();
    QVERIFY(session->insertPageNumberField(session->documentEpoch()));
    QVERIFY(!session->insertPageNumberField(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QString appliedParagraph;
    QTRY_VERIFY((appliedParagraph = session->surroundingText()).size() >
                baselineParagraph.size());
    const auto insertedLength = appliedParagraph.size() - baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),
             baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor + insertedLength),
             baselineParagraph.mid(baselineCursor));
    const auto fieldText = appliedParagraph.mid(baselineCursor, insertedLength);
    QVERIFY(!fieldText.isEmpty());
    for (const auto ch : fieldText) QVERIFY(ch.isDigit());
    QCOMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_number_field.py")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/page number field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->pageNumberFieldAvailable());
    QVERIFY(!session->insertPageNumberField(session->documentEpoch()));
    session->command(action->uno); barrier();
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), sourceBytes);
  }
  void pageCountFieldWorkflow() {
    open("mixed script formatting.odt"); key(1029 | 0x2000); // Ctrl+Home.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source); QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.insertPageCountField");
    QVERIFY(action && action->uno == ".uno:InsertPageCountField" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->pageCountFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/page count field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/page-count-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    QVERIFY(!session->insertPageCountField(session->documentEpoch() - 1));
    session->command(action->uno,
                     R"({"PageCount":{"type":"string","value":"1"}})");
    QVERIFY(!session->dirty()); QCOMPARE(results.size(), 0);

    const auto first = results.size();
    QVERIFY(session->insertPageCountField(session->documentEpoch()));
    QVERIFY(!session->insertPageCountField(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QString appliedParagraph;
    QTRY_VERIFY((appliedParagraph = session->surroundingText()).size() >
                baselineParagraph.size());
    const auto insertedLength = appliedParagraph.size() - baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),
             baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor + insertedLength),
             baselineParagraph.mid(baselineCursor));
    const auto fieldText = appliedParagraph.mid(baselineCursor, insertedLength);
    QVERIFY(!fieldText.isEmpty());
    for (const auto ch : fieldText) QVERIFY(ch.isDigit());
    QCOMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_count_field.py")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/page count field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->pageCountFieldAvailable());
    QVERIFY(!session->insertPageCountField(session->documentEpoch()));
    session->command(action->uno); barrier();
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), sourceBytes);
  }
  void fixedDateFieldWorkflow() {
    open("mixed script formatting.odt"); key(1029 | 0x2000); // Ctrl+Home.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source); QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.insertFixedDateField");
    QVERIFY(action && action->uno == ".uno:InsertDateField" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->fixedDateFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/fixed date field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/fixed-date-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    QVERIFY(!session->insertFixedDateField(session->documentEpoch() - 1));
    session->command(action->uno,
                     R"({"Date":{"type":"string","value":"1"}})");
    QVERIFY(!session->dirty()); QCOMPARE(results.size(), 0);

    const auto first = results.size();
    QVERIFY(session->insertFixedDateField(session->documentEpoch()));
    QVERIFY(!session->insertFixedDateField(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QString appliedParagraph;
    QTRY_VERIFY((appliedParagraph = session->surroundingText()).size() >
                baselineParagraph.size());
    const auto insertedLength = appliedParagraph.size() - baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),
             baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor + insertedLength),
             baselineParagraph.mid(baselineCursor));
    const auto fieldText = appliedParagraph.mid(baselineCursor, insertedLength);
    QVERIFY(!fieldText.isEmpty());
    QCOMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_COMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_fixed_date_field.py")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/fixed date field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->fixedDateFieldAvailable());
    QVERIFY(!session->insertFixedDateField(session->documentEpoch()));
    session->command(action->uno); barrier();
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), sourceBytes);
  }
  void titleFieldWorkflow() {
    open("mixed script formatting.odt");
    const QString expectedTitle =
        QStringLiteral("LibreOffice Modern Field Title 中文");
    const auto titledSource = work.path() + "/title field source 中文.odt";
    QProcess fixture;
    fixture.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                  {QStringLiteral(LM_TEST_SCRIPTS
                                  "/make_title_field_fixture.py"),
                   owned, titledSource, expectedTitle});
    QVERIFY(fixture.waitForFinished(10000));
    QVERIFY2(fixture.exitStatus() == QProcess::NormalExit &&
                 fixture.exitCode() == 0,
             fixture.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(titledSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    owned = titledSource;
    barrier();
    key(1029 | 0x2000); // Ctrl+Home.

    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.insertTitleField");
    QVERIFY(action && action->uno == ".uno:InsertTitleField" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->titleFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 &&
            baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/title field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/title-field-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    QVERIFY(!session->insertTitleField(session->documentEpoch() - 1));
    session->command(action->uno,
                     R"({"Title":{"type":"string","value":"fake"}})");
    QVERIFY(!session->dirty());
    QCOMPARE(results.size(), 0);

    const auto first = results.size();
    QVERIFY(session->insertTitleField(session->documentEpoch()));
    QVERIFY(!session->insertTitleField(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QString appliedParagraph;
    QTRY_VERIFY((appliedParagraph = session->surroundingText()).size() >
                baselineParagraph.size());
    const auto insertedLength =
        appliedParagraph.size() - baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),
             baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor + insertedLength),
             baselineParagraph.mid(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor, insertedLength),
             expectedTitle);
    QCOMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), baselineParagraph);
    QCOMPARE(session->cursorPosition(), baselineCursor);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), appliedParagraph);
    QCOMPARE(session->cursorPosition(), baselineCursor + insertedLength);
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS
                                    "/verify_title_field.py"),
                     expectedTitle};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/title field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(action->uno), QString("disabled"));
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->titleFieldAvailable());
    QVERIFY(!session->insertTitleField(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void noteNativeGuards() {
    auto config = lm::RuntimeConfig::discover(); config.profile = work.path() + "/note-native-profile";
    lm::LibreOfficeEngine native(config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
        context(&native, &lm::LibreOfficeEngine::textContext),
        callbacks(&native, &lm::LibreOfficeEngine::callback),
        unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
        shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/note native source.odt"; QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77); QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000); QTRY_VERIFY(!context.isEmpty());
    const auto enabled = [&](const QByteArray &uno) { for (const auto &row : callbacks)
      if (row[1].toInt() == LOK_CALLBACK_STATE_CHANGED && row[2].toByteArray() == uno + "=enabled") return true;
      return false; };
    QTRY_VERIFY(enabled(".uno:InsertFootnote"));
    QTRY_VERIFY(enabled(".uno:InsertEndnote"));
    QTRY_VERIFY(enabled(".uno:InsertPageNumberField"));
    QTRY_VERIFY(enabled(".uno:InsertPageCountField"));
    QTRY_VERIFY(enabled(".uno:InsertDateField"));
    QTRY_VERIFY(enabled(".uno:InsertTitleField"));
    // Writer 25.8.3.2 publishes no InsertLinebreak state callback. The typed
    // path instead verifies the native writable A11y cursor and history fence.
    QVERIFY(!enabled(".uno:InsertLinebreak"));
    const auto current = [&] { const auto row = context.last(); return qMakePair(
      QJsonDocument::fromJson(row[1].toByteArray()).object().value("content").toString(), row[2].toInt()); };
    auto value = current();
    native.command(".uno:InsertFootnote", {}, 991); QTRY_COMPARE(unchanged.size(), 1);
    native.command(".uno:InsertEndnote", {}, 992); QTRY_COMPARE(unchanged.size(), 2);
    native.command(".uno:InsertFootnote", R"({"NoteAnchorText":{"type":"string","value":"1"}})", 993);
    QTRY_COMPARE(unchanged.size(), 3);
    native.command(".uno:InsertEndnote", R"({"FootnoteAnchorText":{"type":"string","value":"i"}})", 994);
    QTRY_COMPARE(unchanged.size(), 4);
    native.insertAutomaticContent(".uno:UnsupportedNote", value.first, value.second, 77, 995);
    QTRY_COMPARE(unchanged.size(), 5);
    native.insertAutomaticContent(".uno:InsertEndnote", value.first, value.second, 76, 996);
    QTRY_COMPARE(unchanged.size(), 6);
    native.insertAutomaticContent(".uno:InsertFootnote", value.first + "stale", value.second, 77, 997);
    QTRY_COMPARE(unchanged.size(), 7);
    native.insertAutomaticContent(".uno:InsertEndnote", value.first, value.second + 1, 77, 998);
    QTRY_COMPARE(unchanged.size(), 8);
    native.command(".uno:InsertPageNumberField", {}, 1001);
    QTRY_COMPARE(unchanged.size(), 9);
    native.command(".uno:InsertPageNumberField",
                   R"({"PageNumber":{"type":"string","value":"1"}})", 1002);
    QTRY_COMPARE(unchanged.size(), 10);
    native.insertAutomaticContent(".uno:InsertPageNumberField",
                                  value.first + "stale", value.second, 77, 1003);
    QTRY_COMPARE(unchanged.size(), 11);
    native.command(".uno:InsertPageCountField", {}, 1005);
    QTRY_COMPARE(unchanged.size(), 12);
    native.command(".uno:InsertPageCountField",
                   R"({"PageCount":{"type":"string","value":"1"}})", 1006);
    QTRY_COMPARE(unchanged.size(), 13);
    native.insertAutomaticContent(".uno:InsertPageCountField",
                                  value.first, value.second + 1, 77, 1007);
    QTRY_COMPARE(unchanged.size(), 14);
    native.command(".uno:InsertDateField", {}, 1009);
    QTRY_COMPARE(unchanged.size(), 15);
    native.command(".uno:InsertDateField",
                   R"({"Date":{"type":"string","value":"2026-10-15"}})", 1010);
    QTRY_COMPARE(unchanged.size(), 16);
    native.insertAutomaticContent(".uno:InsertDateField",
                                  value.first + "stale", value.second, 77, 1011);
    QTRY_COMPARE(unchanged.size(), 17);
    native.command(".uno:InsertLinebreak", {}, 1013);
    QTRY_COMPARE(unchanged.size(), 18);
    native.command(".uno:InsertLinebreak",
                   R"({"Kind":{"type":"short","value":1}})", 1014);
    QTRY_COMPARE(unchanged.size(), 19);
    native.insertAutomaticContent(".uno:InsertLinebreak",
                                  value.first + "stale", value.second, 77, 1015);
    QTRY_COMPARE(unchanged.size(), 20);
    native.insertAutomaticContent(".uno:InsertLinebreak",
                                  value.first, value.second + 1, 77, 1016);
    QTRY_COMPARE(unchanged.size(), 21);
    native.command(".uno:InsertTitleField", {}, 1018);
    QTRY_COMPARE(unchanged.size(), 22);
    native.command(".uno:InsertTitleField",
                   R"({"Title":{"type":"string","value":"fake"}})",
                   1019);
    QTRY_COMPARE(unchanged.size(), 23);
    native.insertAutomaticContent(".uno:InsertTitleField",
                                  value.first + "stale", value.second, 77,
                                  1020);
    QTRY_COMPARE(unchanged.size(), 24);
    const QList<quint64> expectedEpochs{77, 77, 77, 77, 77, 76, 77, 77,
                                        77, 77, 77, 77, 77, 77, 77, 77, 77,
                                        77, 77, 77, 77, 77, 77, 77};
    const QList<quint64> expectedIntents{991, 992, 993, 994, 995, 996, 997,
                                         998, 1001, 1002, 1003, 1005, 1006,
                                         1007, 1009, 1010, 1011, 1013, 1014,
                                         1015, 1016, 1018, 1019, 1020};
    for (int i = 0; i < unchanged.size(); ++i) {
      QCOMPARE(unchanged[i][0].toULongLong(), expectedEpochs[i]);
      QCOMPARE(unchanged[i][1].toULongLong(), expectedIntents[i]);
    }

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly mixed script.odt");
    QVERIFY(QFileInfo::exists(readonly));
    context.clear(); native.open(readonly, 90); QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000); QTRY_VERIFY(!context.isEmpty());
    value = current();
    native.insertAutomaticContent(".uno:InsertFootnote", value.first, value.second, 90, 999); QTRY_COMPARE(unchanged.size(), 25);
    native.insertAutomaticContent(".uno:InsertEndnote", value.first, value.second, 90, 1000); QTRY_COMPARE(unchanged.size(), 26);
    native.insertAutomaticContent(".uno:InsertPageNumberField", value.first,
                                  value.second, 90, 1004);
    QTRY_COMPARE(unchanged.size(), 27);
    native.insertAutomaticContent(".uno:InsertPageCountField", value.first,
                                  value.second, 90, 1008);
    QTRY_COMPARE(unchanged.size(), 28);
    native.insertAutomaticContent(".uno:InsertDateField", value.first,
                                  value.second, 90, 1012);
    QTRY_COMPARE(unchanged.size(), 29);
    native.insertAutomaticContent(".uno:InsertTitleField", value.first,
                                  value.second, 90, 1021);
    QTRY_COMPARE(unchanged.size(), 30);
    native.insertAutomaticContent(".uno:InsertLinebreak", value.first,
                                  value.second, 90, 1017);
    QTRY_COMPARE(unchanged.size(), 31);
    QCOMPARE(unchanged[24][1].toULongLong(), quint64(999));
    QCOMPARE(unchanged[25][1].toULongLong(), quint64(1000));
    QCOMPARE(unchanged[26][1].toULongLong(), quint64(1004));
    QCOMPARE(unchanged[27][1].toULongLong(), quint64(1008));
    QCOMPARE(unchanged[28][1].toULongLong(), quint64(1012));
    QCOMPARE(unchanged[29][1].toULongLong(), quint64(1021));
    QCOMPARE(unchanged[30][1].toULongLong(), quint64(1017));
    native.shutdown(); QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000); QVERIFY(shutdown.last()[0].toBool());
  }
  void footnoteCrashRecovery() { verifyNoteCrashRecovery(".uno:InsertFootnote"); }
  void endnoteCrashRecovery() { verifyNoteCrashRecovery(".uno:InsertEndnote"); }
  void pageNumberFieldCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertPageNumberField");
  }
  void pageCountFieldCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertPageCountField");
  }
  void fixedDateFieldCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertDateField");
  }
  void titleFieldCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertTitleField");
  }
  void commentActionsValidation() {
    using namespace lm;
    QVERIFY(commentInputError(QStringLiteral("Comment 中文 😀"),
                              QStringLiteral("Author 中文 😀")).isEmpty());
    for (const auto &pair : QList<QPair<QString, QString>>{
             {QString(), QStringLiteral("Author")},
             {QStringLiteral("Comment"), QString()},
             {QStringLiteral("Bad\x01"), QStringLiteral("Author")},
             {QString(QChar(0xd800)), QStringLiteral("Author")},
             {QStringLiteral("Comment"), QString(QChar(0xdc00))},
             {QStringLiteral("Comment"), QStringLiteral("Bad\nAuthor")}})
      QVERIFY(!commentInputError(pair.first, pair.second).isEmpty());
    const auto arguments = QJsonDocument::fromJson(commentArguments(
        QStringLiteral("Comment 中文"), QStringLiteral("Author 中文"))).object();
    QCOMPARE(arguments.size(), 2);
    QCOMPARE(arguments.value("Text").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(arguments.value("Text").toObject().value("value"),
             QJsonValue(QStringLiteral("Comment 中文")));
    QCOMPARE(arguments.value("Author").toObject().value("value"),
             QJsonValue(QStringLiteral("Author 中文")));
    for (const auto &id : {QStringLiteral("1"),
                           QStringLiteral("4294967295")}) {
      QVERIFY(commentIdentityError(id).isEmpty());
      const auto deletion = QJsonDocument::fromJson(
          commentDeletionArguments(id)).object();
      QCOMPARE(deletion.size(), 1);
      QCOMPARE(deletion.value("Id").toObject().value("type"),
               QJsonValue("string"));
      QCOMPARE(deletion.value("Id").toObject().value("value"),
               QJsonValue(id));
    }
    for (const auto &id : {QString(), QStringLiteral("0"),
                           QStringLiteral("01"), QStringLiteral("-1"),
                           QStringLiteral("4294967296"),
                           QStringLiteral("not-an-id")}) {
      QVERIFY(!commentIdentityError(id).isEmpty());
      QVERIFY(commentDeletionArguments(id).isEmpty());
    }
    QVERIFY(commentIdentityError("0", true).isEmpty());
  }
  void commentCatalogueValidation() {
    const auto valid = QByteArray(R"({"comments":[
      {"id":7,"parentId":0,"author":"Author 中文","html":"<p>Hello &amp; <b>world</b><br/>第二行</p>","resolved":"false","dateTime":"2026-10-14T12:00:00","anchorPos":"10,20,0,30","textRange":"10,20,40,30;50,20,20,30","layoutStatus":1},
      {"id":"8","parentId":"7","author":"Reviewer","html":"Resolved","resolved":"true","dateTime":"2026-10-14T12:01:00","anchorPos":"10,80,0,30","textRange":"","layoutStatus":0}
    ]})");
    const auto catalogue = lm::parseCommentCatalogue(valid, QSize(1000, 1000));
    QVERIFY2(catalogue.error.isEmpty(), qPrintable(catalogue.error));
    QCOMPARE(catalogue.comments.size(), 2);
    const auto first = catalogue.comments.first().toMap();
    QCOMPARE(first.value("id").toString(), QString("7"));
    QCOMPARE(first.value("parentId").toString(), QString("0"));
    QCOMPARE(first.value("text").toString(),
             QStringLiteral("Hello & world\n第二行"));
    QCOMPARE(first.value("ranges").toList().size(), 2);
    QCOMPARE(lm::commentNavigationTarget(first), QRectF(10, 20, 40, 30));
    const auto second = catalogue.comments.last().toMap();
    QVERIFY(second.value("resolved").toBool());
    QCOMPARE(lm::commentNavigationTarget(second), QRectF(10, 80, 0, 30));
    const auto bookLayoutAnchor = lm::parseCommentCatalogue(
        R"({"comments":[{"id":9,"parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"18188,1418,1,466","textRange":"","layoutStatus":0}]})",
        QSize(17338, 16408));
    QVERIFY2(bookLayoutAnchor.error.isEmpty(),
             qPrintable(bookLayoutAnchor.error));
    QCOMPARE(bookLayoutAnchor.comments.size(), 1);
    auto shifted = bookLayoutAnchor.comments;
    auto shiftedComment = shifted.first().toMap();
    shiftedComment.insert("anchor", QRectF(1418, 1418, 1, 466));
    shiftedComment.insert("layoutStatus", 1);
    shifted[0] = shiftedComment;
    QVERIFY(lm::sameCommentCatalogueContent(bookLayoutAnchor.comments,
                                            shifted));
    auto changed = shifted;
    auto changedComment = changed.first().toMap();
    changedComment.insert("text", QStringLiteral("changed"));
    changed[0] = changedComment;
    QVERIFY(!lm::sameCommentCatalogueContent(bookLayoutAnchor.comments,
                                             changed));
    QString error;
    QVERIFY(lm::validateCommentCatalogue(catalogue.comments,
                                         QSize(1000, 1000), &error));
    QVERIFY(error.isEmpty());

    const auto rejected = [&](const QByteArray &json) {
      const auto result = lm::parseCommentCatalogue(json, QSize(1000, 1000));
      QVERIFY(!result.error.isEmpty());
      QVERIFY(result.comments.isEmpty());
    };
    rejected({});
    rejected(R"({"comments":{}})");
    rejected(R"({"comments":[{"id":1,"parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0},{"id":1,"parentId":0,"author":"B","html":"y","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":1,"parentId":0,"author":"A","html":"","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":1,"parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"1990,20,20,30","textRange":"","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":1,"parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"990,20,20,30","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":0,"parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":"01","parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0}]})");
    rejected(R"({"comments":[{"id":"4294967296","parentId":0,"author":"A","html":"x","resolved":"false","dateTime":"d","anchorPos":"10,20,1,30","textRange":"","layoutStatus":0}]})");
    rejected(QByteArray(lm::MaximumCommentCatalogueBytes + 1, 'x'));
  }
  void redlineContractValidation() {
    using namespace lm;
    for (const auto &id : {QString("1"), QString("4294967295")}) {
      QVERIFY(redlineIdentityError(id).isEmpty());
      for (const auto &name : {QString("AcceptTrackedChange"),
                               QString("AcceptTrackedChangeToNext"),
                               QString("RejectTrackedChangeToNext"),
                               QString("ReinstateTrackedChange")}) {
        const auto arguments = QJsonDocument::fromJson(
            redlineArguments(name, id)).object();
        QCOMPARE(arguments.value(name).toObject().value("type"),
                 QJsonValue("uint32"));
        QCOMPARE(arguments.value(name).toObject().value("value")
                     .toVariant().toULongLong(),
                 id.toULongLong());
      }
    }
    for (const auto &id : {QString(), QString("0"), QString("01"),
                           QString("-1"), QString("4294967296"),
                           QString("x")}) {
      QVERIFY(!redlineIdentityError(id).isEmpty());
      QVERIFY(redlineArguments("RejectTrackedChange", id).isEmpty());
      QVERIFY(redlineArguments("ReinstateTrackedChange", id).isEmpty());
    }
    QVERIFY(RedlineDecisionWorkerState::isReinstateSupportedType("Insert"));
    QVERIFY(RedlineDecisionWorkerState::isReinstateSupportedType("Delete"));
    QVERIFY(!RedlineDecisionWorkerState::isReinstateSupportedType("Format"));
    QVERIFY(!RedlineDecisionWorkerState::isReinstateSupportedType({}));
    const auto valid = QByteArray(R"({"redlines":[
      {"index":1,"author":"Author 中文","type":"Insert","comment":"review note","description":"Insert “Z”","dateTime":"2026-10-15T00:42:02","textRange":"10,20,40,30;50,20,20,30"},
      {"index":2,"author":"Reviewer","type":"Delete","comment":"","description":"Delete “Y”","dateTime":"2026-10-15T00:43:02","textRange":"10,80,0,30"}
    ]})");
    const auto catalogue = parseRedlineCatalogue(valid, QSize(1000, 1000));
    QVERIFY2(catalogue.error.isEmpty(), qPrintable(catalogue.error));
    QCOMPARE(catalogue.redlines.size(), 2);
    const auto first = catalogue.redlines.first().toMap();
    QCOMPARE(first.value("id").toString(), QString("1"));
    QCOMPARE(first.value("type").toString(), QString("Insert"));
    QCOMPARE(first.value("ranges").toList().size(), 2);
    QCOMPARE(redlineNavigationTarget(first), QRectF(10, 20, 40, 30));
    QString error;
    QVERIFY(validateRedlineCatalogue(catalogue.redlines,
                                     QSize(1000, 1000), &error));
    QVERIFY(error.isEmpty());

    // Pure domain-owner outcome evaluation: peer "ranges" geometry shifts
    // must be ignored, Insert stacking preserves ID as Delete, Delete paste
    // preserves original Delete and adds 1 Insert, and unchanged fails cleanly.
    RedlineDecisionWorkerState workerState(nullptr);
    workerState.intent = 11;
    workerState.id = QStringLiteral("1");
    workerState.generation = 1;
    workerState.action = RedlineDecisionAction::Accept;
    workerState.undoBefore = 0;
    workerState.redoBefore = 0;
    workerState.catalogueBefore = catalogue.redlines;
    workerState.receiptObserved = true;
    RedlineCatalogue shiftedAfterAccept;
    shiftedAfterAccept.redlines = {
        QVariantMap{{"id", "2"}, {"author", "Reviewer"}, {"type", "Delete"},
                    {"comment", ""}, {"description", "Delete “Y”"},
                    {"dateTime", "2026-10-15T00:43:02"},
                    {"ranges", QVariantList{QRectF(10, 60, 0, 30)}}},
    };
    const auto acceptOutcome = workerState.evaluateOutcome(
        true, shiftedAfterAccept, {}, {}, 1, 0, {});
    QVERIFY2(acceptOutcome.decided, qPrintable(acceptOutcome.error));

    workerState.reset();
    workerState.intent = 12;
    workerState.id = QStringLiteral("1");
    workerState.generation = 2;
    workerState.action = RedlineDecisionAction::Reinstate;
    workerState.targetTypeBefore = QStringLiteral("Insert");
    workerState.undoBefore = 0;
    workerState.redoBefore = 0;
    workerState.catalogueBefore = catalogue.redlines;
    workerState.modifiedCallbackAction = QStringLiteral("Modify");
    workerState.modifiedCallbackId = QStringLiteral("1");
    workerState.receiptObserved = true;
    RedlineCatalogue insertReinstated;
    insertReinstated.redlines = {
        QVariantMap{{"id", "1"}, {"author", "Author 中文"}, {"type", "Delete"},
                    {"comment", "review note"}, {"description", "Delete “Z”"},
                    {"dateTime", "2026-11-27T09:00:00"},
                    {"ranges", QVariantList{QRectF(10, 20, 0, 30)}}},
        QVariantMap{{"id", "2"}, {"author", "Reviewer"}, {"type", "Delete"},
                    {"comment", ""}, {"description", "Delete “Y”"},
                    {"dateTime", "2026-10-15T00:43:02"},
                    {"ranges", QVariantList{QRectF(10, 65, 0, 30)}}},
    };
    const auto insertOutcome = workerState.evaluateOutcome(
        true, insertReinstated, {}, {}, 1, 0, {});
    QVERIFY2(insertOutcome.decided, qPrintable(insertOutcome.error));

    workerState.reset();
    workerState.intent = 13;
    workerState.id = QStringLiteral("2");
    workerState.generation = 3;
    workerState.action = RedlineDecisionAction::Reinstate;
    workerState.targetTypeBefore = QStringLiteral("Delete");
    workerState.undoBefore = 1;
    workerState.redoBefore = 0;
    workerState.catalogueBefore = catalogue.redlines;
    workerState.sizeCallbackAction = QStringLiteral("Add");
    workerState.sizeCallbackId = QStringLiteral("3");
    workerState.receiptObserved = true;
    RedlineCatalogue deleteReinstated;
    deleteReinstated.redlines = {
        QVariantMap{{"id", "1"}, {"author", "Author 中文"}, {"type", "Insert"},
                    {"comment", "review note"}, {"description", "Insert “Z”"},
                    {"dateTime", "2026-10-15T00:42:02"},
                    {"ranges", QVariantList{QRectF(10, 20, 40, 30)}}},
        QVariantMap{{"id", "2"}, {"author", "Reviewer"}, {"type", "Delete"},
                    {"comment", ""}, {"description", "Delete “Y”"},
                    {"dateTime", "2026-10-15T00:43:02"},
                    {"ranges", QVariantList{QRectF(10, 80, 0, 30)}}},
        QVariantMap{{"id", "3"}, {"author", "Reviewer"}, {"type", "Insert"},
                    {"comment", ""}, {"description", "Insert “Y”"},
                    {"dateTime", "2026-11-27T09:05:00"},
                    {"ranges", QVariantList{QRectF(10, 80, 20, 30)}}},
    };
    const auto deleteOutcome = workerState.evaluateOutcome(
        true, deleteReinstated, {}, {}, 2, 0, {});
    QVERIFY2(deleteOutcome.decided, qPrintable(deleteOutcome.error));

    const auto unchangedOutcome = workerState.evaluateOutcome(
        true, catalogue, {}, {}, 1, 0, {});
    QVERIFY(!unchangedOutcome.decided && unchangedOutcome.unchanged);

    const auto rejected = [&](const QByteArray &json) {
      const auto result = parseRedlineCatalogue(json, QSize(1000, 1000));
      QVERIFY(!result.error.isEmpty());
      QVERIFY(result.redlines.isEmpty());
    };
    rejected({});
    rejected(R"({"redlines":{}})");
    rejected(R"({"redlines":[{"index":1,"author":"A","type":"Insert","comment":"","description":"x","dateTime":"d","textRange":"10,20,1,30"},{"index":1,"author":"B","type":"Delete","comment":"","description":"y","dateTime":"d","textRange":"10,20,1,30"}]})");
    rejected(R"({"redlines":[{"index":0,"author":"A","type":"Insert","comment":"","description":"x","dateTime":"d","textRange":"10,20,1,30"}]})");
    rejected(R"({"redlines":[{"index":1,"author":"A","type":"","comment":"","description":"x","dateTime":"d","textRange":"10,20,1,30"}]})");
    rejected(R"({"redlines":[{"index":1,"author":"A","type":"Insert","comment":"","description":"x","dateTime":"d","textRange":"990,20,20,30"}]})");
    rejected(QByteArray(MaximumRedlineCatalogueBytes + 1, 'x'));
  }
  void redlineWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::newRow("accept") << true;
    QTest::newRow("reject") << false;
  }
  void redlineWorkflow() {
    QFETCH(bool, accept);
    prepareTrackedRevision();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedSnapshot = work.path() + "/tracked-before-" +
        (accept ? QStringLiteral("accept") : QStringLiteral("reject")) +
        ".odt";
    QVERIFY(QFile::copy(owned, trackedSnapshot));
    const auto trackedBytes = bytes(trackedSnapshot); QVERIFY(!trackedBytes.isEmpty());

    auto *previous = commands->get("writer.previousTrackedChange");
    auto *next = commands->get("writer.nextTrackedChange");
    auto *acceptAction = commands->get("writer.acceptTrackedChange");
    auto *rejectAction = commands->get("writer.rejectTrackedChange");
    QVERIFY(previous && previous->uno == ".uno:PreviousTrackedChange" &&
            !previous->checkable && !previous->requiresValue);
    QVERIFY(next && next->uno == ".uno:NextTrackedChange" &&
            !next->checkable && !next->requiresValue);
    QVERIFY(acceptAction && acceptAction->uno == ".uno:AcceptTrackedChange" &&
            !acceptAction->checkable && !acceptAction->requiresValue);
    QVERIFY(rejectAction && rejectAction->uno == ".uno:RejectTrackedChange" &&
            !rejectAction->checkable && !rejectAction->requiresValue);
    QTRY_VERIFY(previous->enabled && next->enabled);
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);

    const auto first = session->redlines().first().toMap();
    const auto id = first.value("id").toString(); QVERIFY(!id.isEmpty());
    const auto generation = session->redlineCatalogueGeneration();
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->goToRedline(id, generation, epoch - 1));
    QVERIFY(!session->goToRedline(id, generation - 1, epoch));
    QVERIFY(!session->goToRedline("0", generation, epoch));
    QVERIFY(!session->dirty());
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, generation, epoch));
    QVERIFY(session->redlineNavigationPending());
    QVERIFY(!session->goToRedline(id, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QCOMPARE(navigated.last()[0].toULongLong(), epoch);
    QCOMPARE(navigated.last()[2].toString(), id);
    QVERIFY2(navigated.last()[4].toString().isEmpty(),
             qPrintable(navigated.last()[4].toString()));
    QCOMPARE(navigated.last()[3].toRectF(),
             lm::redlineNavigationTarget(first));
    barrier();
    QCOMPARE(session->selectedRedlineId(), id);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(session->redlineDecisionAvailable() &&
                acceptAction->enabled && rejectAction->enabled);

    QVERIFY(!session->decideRedline(id, accept, generation, epoch - 1));
    QVERIFY(!session->decideRedline(id, accept, generation - 1, epoch));
    QVERIFY(!session->decideRedline("0", accept, generation, epoch));
    QVERIFY(!session->dirty());
    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto actionId = accept ? QStringLiteral("writer.acceptTrackedChange")
                                 : QStringLiteral("writer.rejectTrackedChange");
    QVERIFY(commands->trigger(actionId));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(!commands->trigger(actionId));
    const auto saveCount = saved.size(); session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), 1, 12000);
    QCOMPARE(decided.last()[0].toULongLong(), epoch);
    QCOMPARE(decided.last()[1].toULongLong(), generation);
    QCOMPARE(decided.last()[2].toString(), id);
    QCOMPARE(decided.last()[3].toBool(), accept);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(session->selectedRedlineId().isEmpty());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QTRY_VERIFY(!session->dirty());
    const auto restoredId =
        session->redlines().first().toMap().value("id").toString();
    QVERIFY(!restoredId.isEmpty());
    QCOMPARE(session->selectedRedlineId(), QString());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto finalSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), finalSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                  accept ? QStringLiteral("accept") : QStringLiteral("reject"),
                  owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/tracked readonly " +
        (accept ? QStringLiteral("accept") : QStringLiteral("reject")) +
        " 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", trackedSnapshot, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    const auto readonlyId =
        session->redlines().first().toMap().value("id").toString();
    QSignalSpy readonlyNavigation(
        session.get(), &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(readonlyId,
                                 session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyNavigation.size(), 1, 12000);
    QVERIFY(readonlyNavigation.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->redlineDecisionAvailable());
    QVERIFY(!session->decideRedline(readonlyId, accept,
                                    session->redlineCatalogueGeneration(),
                                    session->documentEpoch()));
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);
    session->close(); QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(trackedSnapshot), trackedBytes);
  }
  void redlineToNextWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("targetLast");
    QTest::newRow("accept-first") << true << false;
    QTest::newRow("reject-first") << false << false;
    QTest::newRow("accept-last") << true << true;
    QTest::newRow("reject-last") << false << true;
  }
  void redlineToNextSingleWorkflow() {
    prepareTrackedRevision();
    const auto id =
        session->redlines().first().toMap().value("id").toString();
    const auto generation = session->redlineCatalogueGeneration();
    const auto epoch = session->documentEpoch();
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());

    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QVERIFY(session->decideRedlineAndMoveToNext(id, true, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), 1, 12000);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QVERIFY(decided.last()[6].toString().isEmpty());
    QVERIFY(decided.last()[7].toRectF().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(session->selectedRedlineId().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
  }
  void redlineToNextWorkflow() {
    QFETCH(bool, accept);
    QFETCH(bool, targetLast);
    prepareTwoTrackedRevisions();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedSnapshot = work.path() + "/to-next-before-" +
        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    QVERIFY(QFile::copy(owned, trackedSnapshot));
    const auto trackedBytes = bytes(trackedSnapshot);
    QVERIFY(!trackedBytes.isEmpty());

    auto *acceptAction = commands->get("writer.acceptTrackedChangeToNext");
    auto *rejectAction = commands->get("writer.rejectTrackedChangeToNext");
    QVERIFY(acceptAction &&
            acceptAction->uno == ".uno:AcceptTrackedChangeToNext" &&
            !acceptAction->checkable && !acceptAction->requiresValue);
    QVERIFY(rejectAction &&
            rejectAction->uno == ".uno:RejectTrackedChangeToNext" &&
            !rejectAction->checkable && !rejectAction->requiresValue);
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);

    const auto initial = session->redlines();
    QCOMPARE(initial.size(), 2);
    const auto targetIndex = targetLast ? 1 : 0;
    const auto otherIndex = 1 - targetIndex;
    const auto id = initial.at(targetIndex).toMap().value("id").toString();
    const auto nextId = initial.at(otherIndex).toMap().value("id").toString();
    const bool targetAtDocumentEnd =
        lm::redlineNavigationTarget(initial.at(targetIndex).toMap()).y() >
        lm::redlineNavigationTarget(initial.at(otherIndex).toMap()).y();
    const auto generation = session->redlineCatalogueGeneration();
    const auto epoch = session->documentEpoch();
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY2(navigated.last()[4].toString().isEmpty(),
             qPrintable(navigated.last()[4].toString()));
    QTRY_COMPARE(session->selectedRedlineId(), id);
    QTRY_VERIFY(session->redlineDecisionToNextAvailable() &&
                acceptAction->enabled && rejectAction->enabled);

    QVERIFY(!session->decideRedlineAndMoveToNext(
        id, accept, generation, epoch - 1));
    QVERIFY(!session->decideRedlineAndMoveToNext(
        id, accept, generation - 1, epoch));
    QVERIFY(!session->decideRedlineAndMoveToNext(
        nextId, accept, generation, epoch));
    session->command(accept ? ".uno:AcceptTrackedChangeToNext"
                            : ".uno:RejectTrackedChangeToNext",
                     R"({"Unverified":{"type":"uint32","value":1}})");
    QVERIFY(!session->redlineDecisionPending() && !session->dirty());

    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto actionId = accept
        ? QStringLiteral("writer.acceptTrackedChangeToNext")
        : QStringLiteral("writer.rejectTrackedChangeToNext");
    QVERIFY(commands->trigger(actionId));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(!commands->trigger(actionId));
    const auto saveCount = saved.size(); session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), 1, 12000);
    QCOMPARE(decided.last()[0].toULongLong(), epoch);
    QCOMPARE(decided.last()[1].toULongLong(), generation);
    QCOMPARE(decided.last()[2].toString(), id);
    QCOMPARE(decided.last()[3].toBool(), accept);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QCOMPARE(decided.last()[6].toString(), nextId);
    QVERIFY(decided.last()[7].toRectF().height() > 0);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QCOMPARE(session->redlines().first().toMap().value("id").toString(), nextId);
    QCOMPARE(session->selectedRedlineId(), nextId);
    QCOMPARE(decided.last()[7].toRectF(),
             lm::redlineNavigationTarget(session->redlines().first().toMap()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto finalSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), finalSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                  QString("next-%1-%2")
                      .arg(accept ? "accept" : "reject")
                      .arg(targetAtDocumentEnd ? "last" : "first"), owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/to-next readonly " +
        QString::fromLatin1(QTest::currentDataTag()) + " 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", trackedSnapshot, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    const auto readonlyId = session->redlines().at(targetIndex).toMap()
        .value("id").toString();
    const auto navigationCount = navigated.size();
    QVERIFY(session->goToRedline(
        readonlyId, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navigationCount + 1, 12000);
    QTRY_VERIFY(!session->redlineDecisionToNextAvailable());
    QVERIFY(!session->decideRedlineAndMoveToNext(
        readonlyId, accept, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);
    session->close();
    QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(trackedSnapshot), trackedBytes);
  }
  void redlineBulkWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::newRow("accept-all") << true;
    QTest::newRow("reject-all") << false;
  }
  void redlineBulkWorkflow() {
    QFETCH(bool, accept);
    prepareTwoTrackedRevisions();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedSnapshot = work.path() + "/bulk-before-" +
        (accept ? QStringLiteral("accept") : QStringLiteral("reject")) +
        ".odt";
    QVERIFY(QFile::copy(owned, trackedSnapshot));
    const auto trackedBytes = bytes(trackedSnapshot);
    QVERIFY(!trackedBytes.isEmpty());

    auto *acceptAction = commands->get("writer.acceptAllTrackedChanges");
    auto *rejectAction = commands->get("writer.rejectAllTrackedChanges");
    QVERIFY(acceptAction &&
            acceptAction->uno == ".uno:AcceptAllTrackedChanges" &&
            !acceptAction->checkable && !acceptAction->requiresValue);
    QVERIFY(rejectAction &&
            rejectAction->uno == ".uno:RejectAllTrackedChanges" &&
            !rejectAction->checkable && !rejectAction->requiresValue);
    QTRY_VERIFY(session->redlineBulkDecisionAvailable() &&
                acceptAction->enabled && rejectAction->enabled);
    QVERIFY(session->selectedRedlineId().isEmpty());
    const auto generation = session->redlineCatalogueGeneration();
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->decideAllRedlines(accept, generation, epoch - 1));
    QVERIFY(!session->decideAllRedlines(accept, generation - 1, epoch));
    session->command(accept ? ".uno:AcceptAllTrackedChanges"
                            : ".uno:RejectAllTrackedChanges",
                     R"({"Unverified":{"type":"boolean","value":true}})");
    QVERIFY(!session->redlineDecisionPending() && !session->dirty());

    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto actionId = accept
        ? QStringLiteral("writer.acceptAllTrackedChanges")
        : QStringLiteral("writer.rejectAllTrackedChanges");
    QVERIFY(commands->trigger(actionId));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(!commands->trigger(actionId));
    const auto saveCount = saved.size(); session->save();
    QCOMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), 1, 12000);
    QCOMPARE(decided.last()[0].toULongLong(), epoch);
    QCOMPARE(decided.last()[1].toULongLong(), generation);
    QVERIFY(decided.last()[2].toString().isEmpty());
    QCOMPARE(decided.last()[3].toBool(), accept);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!session->redlineBulkDecisionAvailable() &&
            !acceptAction->enabled && !rejectAction->enabled);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(session->redlineBulkDecisionAvailable());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto finalSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), finalSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                  accept ? QStringLiteral("bulk-accept")
                         : QStringLiteral("bulk-reject"),
                  owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/bulk readonly " +
        (accept ? QStringLiteral("accept") : QStringLiteral("reject")) +
        " 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", trackedSnapshot, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    QVERIFY(!session->dirty() && !session->redlineBulkDecisionAvailable());
    QVERIFY(!session->decideAllRedlines(
        accept, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);
    session->close(); QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(trackedSnapshot), trackedBytes);
  }
  void redlineCrashRecovery() {
#ifdef Q_OS_UNIX
    prepareTrackedRevision();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedBytes = bytes(owned); QVERIFY(!trackedBytes.isEmpty());
    auto id = session->redlines().first().toMap().value("id").toString();
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QVERIFY(session->decideRedline(id, true,
                                   session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(decided.size(), 1);
    QVERIFY(!decided.last()[4].toBool() &&
            !decided.last()[5].toString().isEmpty());
    QVERIFY(!session->redlineDecisionPending() &&
            !session->redlineDecisionAvailable() &&
            session->redlines().isEmpty());
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = work.path() + "/fresh redline recovery 中文.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    id = session->redlines().first().toMap().value("id").toString();
    const auto navigationCount = navigated.size();
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navigationCount + 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionAvailable());
    const auto decisionCount = decided.size();
    QVERIFY(session->decideRedline(id, true,
                                   session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), decisionCount + 1, 12000);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true); QCOMPARE(bytes(recovered), trackedBytes);
#endif
  }
  void redlineBulkCrashRecovery() {
#ifdef Q_OS_UNIX
    prepareTwoTrackedRevisions();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedBytes = bytes(owned); QVERIFY(!trackedBytes.isEmpty());
    QTRY_VERIFY(session->redlineBulkDecisionAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QVERIFY(session->decideAllRedlines(
        true, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(decided.size(), 1);
    QVERIFY(decided.last()[2].toString().isEmpty());
    QVERIFY(!decided.last()[4].toBool() &&
            !decided.last()[5].toString().isEmpty());
    QVERIFY(!session->redlineDecisionPending() &&
            !session->redlineBulkDecisionAvailable() &&
            session->redlines().isEmpty());
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = work.path() + "/fresh redline bulk recovery 中文.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    QTRY_VERIFY(session->redlineBulkDecisionAvailable());
    const auto decisionCount = decided.size();
    QVERIFY(session->decideAllRedlines(
        true, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), decisionCount + 1, 12000);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true); QCOMPARE(bytes(recovered), trackedBytes);
#endif
  }
  void redlineToNextCrashRecovery() {
#ifdef Q_OS_UNIX
    prepareTwoTrackedRevisions();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedBytes = bytes(owned);
    QVERIFY(!trackedBytes.isEmpty());
    auto id = session->redlines().first().toMap().value("id").toString();
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy decided(session.get(),
                       &lm::DocumentSession::redlineDecisionFinished);
    QVERIFY(session->decideRedlineAndMoveToNext(
        id, true, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(decided.size(), 1);
    QVERIFY(!decided.last()[4].toBool() &&
            !decided.last()[5].toString().isEmpty());
    QVERIFY(decided.last()[6].toString().isEmpty() &&
            decided.last()[7].toRectF().isEmpty());
    QVERIFY(!session->redlineDecisionPending() &&
            !session->redlineDecisionToNextAvailable() &&
            session->redlines().isEmpty());
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = work.path() +
        "/fresh redline to-next recovery 中文.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    id = session->redlines().first().toMap().value("id").toString();
    const auto navigationCount = navigated.size();
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navigationCount + 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());
    const auto decisionCount = decided.size();
    QVERIFY(session->decideRedlineAndMoveToNext(
        id, true, session->redlineCatalogueGeneration(),
        session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(), decisionCount + 1, 12000);
    QVERIFY2(decided.last()[4].toBool(),
             qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    QCOMPARE(session->selectedRedlineId(), decided.last()[6].toString());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true); QCOMPARE(bytes(recovered), trackedBytes);
#endif
  }
  void redlineReinstateWorkflow_data() {
    QTest::addColumn<QString>("targetType");
    QTest::newRow("insert") << QStringLiteral("Insert");
    QTest::newRow("delete") << QStringLiteral("Delete");
  }
  void redlineReinstateWorkflow() {
    QFETCH(QString, targetType);
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    open("tracked changes.odt");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    auto *reinstateAction = commands->get("writer.reinstateTrackedChange");
    QVERIFY(reinstateAction &&
            reinstateAction->uno == ".uno:ReinstateTrackedChange" &&
            !reinstateAction->checkable && !reinstateAction->requiresValue &&
            reinstateAction->category == "Review" &&
            reinstateAction->label == "Reject but Track");
    QVERIFY(!reinstateAction->enabled && !session->redlineReinstateAvailable());

    const auto findByType = [&](const QString &type) {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == type)
          return entry.toMap();
      }
      return QVariantMap();
    };
    const auto formatEntry = findByType(QStringLiteral("Format"));
    const auto targetEntry = findByType(targetType);
    QVERIFY(!formatEntry.isEmpty() && !targetEntry.isEmpty());

    // Format redlines allow Accept/Reject but must keep Reject but Track disabled.
    const auto formatId = formatEntry.value("id").toString();
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(formatId, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY2(navigated.last()[4].toString().isEmpty(),
             qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(session->redlineDecisionAvailable());
    QVERIFY(!session->redlineReinstateAvailable() && !reinstateAction->enabled);
    QVERIFY(!session->reinstateRedline(formatId,
                                       session->redlineCatalogueGeneration(),
                                       session->documentEpoch()));
    QVERIFY(!session->dirty());

    // Navigate to target Insert or Delete redline.
    const auto targetId = targetEntry.value("id").toString();
    const auto navCount = navigated.size();
    QVERIFY(session->goToRedline(targetId, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navCount + 1, 12000);
    QVERIFY2(navigated.last()[4].toString().isEmpty(),
             qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(session->redlineReinstateAvailable() && reinstateAction->enabled);

    const auto baselinePath = work.path() + "/reinstate-baseline-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, baselinePath));
    const auto baselineBytes = bytes(baselinePath);
    QVERIFY(!baselineBytes.isEmpty());

    const auto epoch = session->documentEpoch();
    const auto generation = session->redlineCatalogueGeneration();
    QVERIFY(!session->reinstateRedline(targetId, generation, epoch - 1));
    QVERIFY(!session->reinstateRedline(targetId, generation - 1, epoch));
    QVERIFY(!session->reinstateRedline("0", generation, epoch));
    session->command(
        ".uno:ReinstateTrackedChange",
        lm::redlineArguments(QStringLiteral("ReinstateTrackedChange"),
                             targetId));
    QVERIFY(!session->dirty() && !session->redlineDecisionPending());

    // Record clipboard state before Reinstate (Delete uses SwTransferable).
    auto *clipboard = QGuiApplication::clipboard();
    if (clipboard)
      clipboard->setText(QStringLiteral("LM_SENTINEL_CLIP_91F2"));

    const auto baselineRedlines = session->redlines();
    QSignalSpy reinstated(session.get(),
                          &lm::DocumentSession::redlineReinstateFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("writer.reinstateTrackedChange"));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(!commands->trigger("writer.reinstateTrackedChange"));
    const auto blockedSaveCount = saved.size();
    session->save();
    QCOMPARE(saved.size(), blockedSaveCount + 1);
    QVERIFY(!saved.last()[0].toBool());

    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), 1, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[0].toULongLong(), epoch);
    QCOMPARE(reinstated.last()[1].toULongLong(), generation);
    QCOMPARE(reinstated.last()[2].toString(), targetId);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(session->selectedRedlineId().isEmpty());

    const auto expectedAfterCount =
        targetType == QStringLiteral("Insert") ? 3 : 4;
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount,
                              10000);
    const auto appliedRedlines = session->redlines();
    qInfo() << "REINSTATE P1/P2" << targetType
            << "trackChangesState=" << states.value(".uno:TrackChanges")
            << "redlinesAfter=" << appliedRedlines;
    if (clipboard)
      QCOMPARE(clipboard->text(), QStringLiteral("LM_SENTINEL_CLIP_91F2"));

    // P3 + P4: Single-step Undo before save must restore exact prior redlines and !dirty.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());
    qInfo() << "REINSTATE P3/P4 after immediate Undo" << targetType
            << "trackChangesState=" << states.value(".uno:TrackChanges")
            << "dirty=" << session->dirty()
            << "redlines=" << session->redlines();

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount,
                              10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    // Save applied snapshot, verify Undo/Redo ODF roundtrip via verify_redline.py.
    const auto appliedSaveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), appliedSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto appliedPath = work.path() + "/reinstate-applied-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, appliedPath));

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(session->dirty());
    const auto undoSaveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), undoSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto undoPath = work.path() + "/reinstate-undo-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, undoPath));

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount,
                              10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto redoSaveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), redoSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto redoPath = work.path() + "/reinstate-redo-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, redoPath));

    // Reopen and verify ODF persistence via verify_redline.py.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount,
                              10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    const auto reopenedPath = work.path() + "/reinstate-reopened-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, reopenedPath));

    const auto runOracle = [&](const QStringList &args) -> QByteArray {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
      if (!oracle.waitForFinished(10000))
        return QByteArrayLiteral("oracle timed out");
      if (oracle.exitStatus() != QProcess::NormalExit ||
          oracle.exitCode() != 0)
        return oracle.readAllStandardOutput() + "\n" +
            oracle.readAllStandardError();
      return {};
    };
    const auto singleError = runOracle(
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
         targetType == QStringLiteral("Insert")
             ? QStringLiteral("reinstate-insert")
             : QStringLiteral("reinstate-delete"),
         reopenedPath});
    QVERIFY2(singleError.isEmpty(), singleError.constData());
    const auto undoError = runOracle(
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
         QStringLiteral("reinstate-undo"), baselinePath, appliedPath, undoPath,
         redoPath, reopenedPath});
    QVERIFY2(undoError.isEmpty(), undoError.constData());

    // P5: LoadReadonly and change-record-protected invariance.
    const auto readonlyFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("readonly tracked changes.odt");
    const auto readonlyCopy = work.path() + "/readonly-reinstate-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(readonlyFixture, readonlyCopy));
    const auto readonlyBytes = bytes(readonlyCopy);
    session->open(QUrl::fromLocalFile(readonlyCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto roTargetId =
        findByType(targetType).value("id").toString();
    QSignalSpy roNav(session.get(),
                     &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(roTargetId,
                                 session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(roNav.size(), 1, 12000);
    QVERIFY(!session->redlineReinstateAvailable() && !reinstateAction->enabled);
    QVERIFY(!session->reinstateRedline(roTargetId,
                                       session->redlineCatalogueGeneration(),
                                       session->documentEpoch()));
    session->close();
    QCOMPARE(bytes(readonlyCopy), readonlyBytes);

    const auto protectedFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("protected tracked changes.odt");
    const auto protectedCopy = work.path() + "/protected-reinstate-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(protectedFixture, protectedCopy));
    const auto protectedBytes = bytes(protectedCopy);
    session->open(QUrl::fromLocalFile(protectedCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto protTargetId =
        findByType(targetType).value("id").toString();
    QSignalSpy protNav(session.get(),
                       &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(protTargetId,
                                 session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(protNav.size(), 1, 12000);
    QVERIFY2(protNav.last()[4].toString().isEmpty(),
             qPrintable(protNav.last()[4].toString()));
    QTRY_VERIFY(session->redlineReinstateAvailable());
    barrier();
    qInfo() << "REINSTATE P5 protected states"
            << "Reinstate=" << states.value(".uno:ReinstateTrackedChange")
            << "Accept=" << states.value(".uno:AcceptTrackedChange");
    const auto protCount = reinstated.size();
    QVERIFY2(session->reinstateRedline(protTargetId,
                                       session->redlineCatalogueGeneration(),
                                       session->documentEpoch()),
             qPrintable(session->error()));
    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), protCount + 1, 12000);
    qInfo() << "REINSTATE P5 protected outcome"
            << "reinstated=" << reinstated.last()[3].toBool()
            << "error=" << reinstated.last()[4].toString()
            << "dirty=" << session->dirty();
    QVERIFY(!reinstated.last()[3].toBool());
    QVERIFY(!session->dirty());
    session->close();
    QCOMPARE(bytes(protectedCopy), protectedBytes);
    QCOMPARE(bytes(baselinePath), baselineBytes);
  }
  void redlineReinstateGuardsAndCrashRecovery() {
#ifdef Q_OS_UNIX
    open("tracked changes.odt");
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedBytes = bytes(owned);
    QVERIFY(!trackedBytes.isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto findInsertId = [&]() {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == QStringLiteral("Insert"))
          return entry.toMap().value("id").toString();
      }
      return QString();
    };
    auto id = findInsertId();
    QVERIFY(!id.isEmpty());
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineReinstateAvailable());

    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy reinstated(session.get(),
                          &lm::DocumentSession::redlineReinstateFinished);
    QVERIFY(session->reinstateRedline(id, session->redlineCatalogueGeneration(),
                                      session->documentEpoch()));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(reinstated.size(), 1);
    QVERIFY(!reinstated.last()[3].toBool() &&
            !reinstated.last()[4].toString().isEmpty());
    QVERIFY(!session->redlineDecisionPending() &&
            !session->redlineReinstateAvailable() &&
            session->redlines().isEmpty());
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = work.path() + "/fresh reinstate recovery 中文.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    id = findInsertId();
    QVERIFY(!id.isEmpty());
    const auto navigationCount = navigated.size();
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navigationCount + 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineReinstateAvailable());
    const auto reinstateCount = reinstated.size();
    QVERIFY(session->reinstateRedline(id, session->redlineCatalogueGeneration(),
                                      session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), reinstateCount + 1, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QCOMPARE(bytes(recovered), trackedBytes);
#endif
  }
  void commentWorkflow_data() {
    QTest::addColumn<bool>("selected");
    QTest::newRow("collapsed-cursor") << false;
    QTest::newRow("selected-text") << true;
  }
  void commentWorkflow() {
    QFETCH(bool, selected);
    open("mixed script formatting.odt");
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll()
                                                               : QByteArray();
    };
    const auto source = owned;
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *action = commands->get("writer.insertComment");
    QVERIFY(action && action->uno == ".uno:InsertAnnotation" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:InsertAnnotation"), QString("enabled"));
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::commentInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/comment-" +
        (selected ? "selected" : "collapsed") + " owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    key(1028 | 0x2000);
    if (selected) {
      key(1029);
      key(1028 | 0x1000);
      QTRY_VERIFY(session->textSelectionValid());
    }
    QTRY_VERIFY(action->enabled && session->commentInsertionAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto text = selected ? QStringLiteral("Selected comment 中文 😀")
                               : QStringLiteral("Collapsed comment 中文 😀");
    const auto author = QStringLiteral("LM Author 中文 😀");
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/comment-" +
          (selected ? "selected-" : "collapsed-") + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
    };
    savePhase("baseline");
    QVERIFY(!session->insertComment(text, author, epoch - 1, generation));
    QVERIFY(!session->insertComment(text, author, epoch, generation - 1));
    QVERIFY(!session->insertComment(QString(), author, epoch, generation));
    session->command(".uno:InsertAnnotation", lm::commentArguments(text, author));
    QVERIFY(!session->dirty() && !session->commentInsertionPending());
    const auto count = finished.size(), receiptCount = results.size();
    QVERIFY(session->insertComment(text, author, epoch, generation));
    QVERIFY(session->commentInsertionPending() && !action->enabled);
    QVERIFY(!session->insertComment(text, author, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toULongLong(), generation);
    QCOMPARE(finished.last()[2].toString(), text);
    QCOMPARE(finished.last()[3].toString(), author);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt = QJsonDocument::fromJson(
        results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:InsertAnnotation"));
    QCOMPARE(receipt.value("success"), QJsonValue(false));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->commentCatalogueGeneration() > 0, 10000);
    QTRY_VERIFY2_WITH_TIMEOUT(session->comments().size() == 1,
        qPrintable(session->commentCatalogueError()), 10000);
    savePhase("applied");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 0, 10000);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 1, 10000);
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");

    QTRY_VERIFY_WITH_TIMEOUT(session->commentCatalogueGeneration() > 0, 10000);
    QTRY_VERIFY2_WITH_TIMEOUT(session->comments().size() == 1,
        qPrintable(session->commentCatalogueError()), 10000);
    QVERIFY(session->commentCatalogueError().isEmpty());
    const auto navigate = [&](bool expectReadOnly) {
      const auto comments = session->comments();
      QCOMPARE(comments.size(), 1);
      const auto id = comments.first().toMap().value("id").toString();
      QVERIFY(!id.isEmpty());
      const auto catalogueGeneration = session->commentCatalogueGeneration();
      const auto currentEpoch = session->documentEpoch();
      QVERIFY(!session->goToComment(id, catalogueGeneration, currentEpoch - 1));
      QVERIFY(!session->goToComment(id, catalogueGeneration - 1, currentEpoch));
      QSignalSpy navigated(session.get(),
                           &lm::DocumentSession::commentNavigationFinished);
      QVERIFY(session->goToComment(id, catalogueGeneration, currentEpoch));
      QVERIFY(session->commentNavigationPending());
      QVERIFY(!session->goToComment(id, catalogueGeneration, currentEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
      QCOMPARE(navigated.last()[0].toULongLong(), currentEpoch);
      QCOMPARE(navigated.last()[2].toString(), id);
      QVERIFY2(navigated.last()[4].toString().isEmpty(),
               qPrintable(navigated.last()[4].toString()));
      QVERIFY(navigated.last()[3].toRectF().height() > 0);
      barrier();
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->readOnly(), expectReadOnly);
      QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                  !commands->get("edit.redo")->enabled);
    };
    navigate(false);
    const auto commentSnapshots = snapshots;
    const auto commentedSnapshot = snapshots.last();
    const auto commentId = session->selectedCommentId();
    QVERIFY(!commentId.isEmpty());
    // EditDoc is an asynchronous native state. A native-only Undo/Redo model
    // may already be disabled after reopen, so history state is not a barrier
    // for the separate writable-context callback.
    QTRY_VERIFY_WITH_TIMEOUT(session->commentDeletionContextAvailable(), 10000);
    auto *deleteAction = commands->get("writer.deleteComment");
    QVERIFY(deleteAction && deleteAction->uno == ".uno:DeleteComment" &&
            !deleteAction->checkable && !deleteAction->requiresValue);
    QTRY_VERIFY(deleteAction->enabled && session->commentDeletionAvailable());
    const auto deleteEpoch = session->documentEpoch();
    const auto deleteGeneration = session->commentCatalogueGeneration();
    QVERIFY(!session->deleteComment(commentId, deleteGeneration,
                                    deleteEpoch - 1));
    QVERIFY(!session->deleteComment(commentId, deleteGeneration - 1,
                                    deleteEpoch));
    QVERIFY(!session->deleteComment("0", deleteGeneration, deleteEpoch));
    QVERIFY(!session->dirty() && session->comments().size() == 1);
    QSignalSpy deleted(session.get(),
                       &lm::DocumentSession::commentDeletionFinished);
    const auto deletionReceipts = results.size();
    QVERIFY(session->deleteComment(commentId, deleteGeneration, deleteEpoch));
    QVERIFY(session->commentDeletionPending() && !deleteAction->enabled);
    QVERIFY(!session->deleteComment(commentId, deleteGeneration, deleteEpoch));
    const auto savesBeforePendingRejection = saved.size();
    session->save();
    QCOMPARE(saved.size(), savesBeforePendingRejection + 1);
    QVERIFY(!saved.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(), 1, 12000);
    QCOMPARE(deleted.last()[0].toULongLong(), deleteEpoch);
    QCOMPARE(deleted.last()[1].toULongLong(), deleteGeneration);
    QCOMPARE(deleted.last()[2].toString(), commentId);
    QVERIFY2(deleted.last()[3].toBool(),
             qPrintable(deleted.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 0, 10000);
    QVERIFY(!session->commentDeletionPending());
    QVERIFY(session->selectedCommentId().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > deletionReceipts, 10000);
    bool deletionReceiptObserved = false;
    for (int i = deletionReceipts; i < results.size(); ++i) {
      const auto receipt = QJsonDocument::fromJson(
          results[i][0].toByteArray()).object();
      if (receipt.value("commandName") == ".uno:DeleteComment") {
        QCOMPARE(receipt.value("success"), QJsonValue(false));
        deletionReceiptObserved = true;
      }
    }
    QVERIFY(deletionReceiptObserved);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 1, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->dirty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("edit.redo")->enabled, 10000);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("deleted");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 0, 10000);
    QVERIFY(!session->dirty() && !deleteAction->enabled);
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_comment.py"),
                     selected ? "selected" : "collapsed", text, author};
    args.append(commentSnapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    const auto readonly = work.path() + "/comment readonly 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", commentedSnapshot, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_VERIFY_WITH_TIMEOUT(session->commentCatalogueGeneration() > 0, 10000);
    QTRY_VERIFY2_WITH_TIMEOUT(session->comments().size() == 1,
        qPrintable(session->commentCatalogueError()), 10000);
    navigate(true);
    const auto readonlyId = session->selectedCommentId();
    QVERIFY(!readonlyId.isEmpty());
    QVERIFY(!deleteAction->enabled && !session->commentDeletionAvailable());
    QVERIFY(!session->commentDeletionContextAvailable());
    QVERIFY(!session->deleteComment(readonlyId,
                                    session->commentCatalogueGeneration(),
                                    session->documentEpoch()));
    QTRY_COMPARE(states.value(".uno:InsertAnnotation"), QString("disabled"));
    emit session->commandState(".uno:InsertAnnotation", "enabled");
    QVERIFY(!action->enabled && !session->commentInsertionAvailable());
    QVERIFY(!session->insertComment(text, author, session->documentEpoch(),
                                    session->textContextGeneration()));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void commentCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->commentInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::commentInsertionFinished);
    QVERIFY(session->insertComment("crash comment", "LM Author",
                                   session->documentEpoch(),
                                   session->textContextGeneration()));
    QVERIFY(session->commentInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[4].toBool());
    QVERIFY(!session->commentInsertionPending() &&
            !session->commentInsertionAvailable());
    const auto recovered = work.path() + "/fresh comment recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->commentInsertionAvailable());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QFile after(owned); QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), sourceBytes);
    key(1028 | 0x2000);
    QTRY_VERIFY(session->commentInsertionAvailable());
    const auto insertedBefore = finished.size();
    QVERIFY(session->insertComment("navigation crash comment", "LM Author",
                                   session->documentEpoch(),
                                   session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), insertedBefore + 1, 12000);
    QVERIFY(finished.last()[4].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 1, 10000);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto navigationPid = session->engineProcessId();
    QVERIFY(navigationPid > 0 && ::kill(navigationPid, SIGSTOP) == 0);
    auto navigationResume = qScopeGuard(
        [navigationPid] { ::kill(navigationPid, SIGCONT); });
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::commentNavigationFinished);
    const auto id = session->comments().first().toMap().value("id").toString();
    QVERIFY(session->goToComment(id, session->commentCatalogueGeneration(),
                                 session->documentEpoch()));
    QVERIFY(session->commentNavigationPending());
    QVERIFY(::kill(navigationPid, SIGKILL) == 0); navigationResume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(),
                             10000);
    QVERIFY(!session->recoveryRequired());
    QCOMPARE(navigated.size(), 1);
    QVERIFY(!navigated.last()[4].toString().isEmpty());
    QVERIFY(!session->commentNavigationPending() && session->comments().isEmpty());
    QVERIFY(!session->dirty());
    const auto deletionSource = work.path() + "/deletion crash source.odt";
    QVERIFY(QFile::copy(recovered, deletionSource));
    QFile savedBytes(deletionSource); QVERIFY(savedBytes.open(QIODevice::ReadOnly));
    const auto beforeRestart = savedBytes.readAll(); savedBytes.close();
    session->open(QUrl::fromLocalFile(deletionSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 1, 10000);
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != navigationPid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(session->goToComment(
        session->comments().first().toMap().value("id").toString(),
        session->commentCatalogueGeneration(), session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 2, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    const auto deletionId = session->selectedCommentId();
    QVERIFY(!deletionId.isEmpty());
    QTRY_VERIFY(session->commentDeletionAvailable());
    const auto deletionPid = session->engineProcessId();
    QVERIFY(deletionPid > 0 && ::kill(deletionPid, SIGSTOP) == 0);
    auto deletionResume = qScopeGuard(
        [deletionPid] { ::kill(deletionPid, SIGCONT); });
    QSignalSpy deleted(session.get(),
                       &lm::DocumentSession::commentDeletionFinished);
    QVERIFY(session->deleteComment(deletionId,
                                   session->commentCatalogueGeneration(),
                                   session->documentEpoch()));
    QVERIFY(session->commentDeletionPending() && session->dirty());
    QVERIFY(::kill(deletionPid, SIGKILL) == 0); deletionResume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(deleted.size(), 1);
    QVERIFY(!deleted.last()[3].toBool() &&
            !deleted.last()[4].toString().isEmpty());
    QVERIFY(!session->commentDeletionPending() &&
            !session->commentDeletionAvailable());
    const auto freshDeletionRecovery =
        work.path() + "/fresh deletion recovery.odt";
    QVERIFY(QFile::copy(recovered, freshDeletionRecovery));
    session->open(QUrl::fromLocalFile(freshDeletionRecovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 1, 10000);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    const auto restartedDeletionId =
        session->comments().first().toMap().value("id").toString();
    QVERIFY(session->goToComment(restartedDeletionId,
                                 session->commentCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 3, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->commentDeletionAvailable());
    QVERIFY(session->deleteComment(restartedDeletionId,
                                   session->commentCatalogueGeneration(),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(), 2, 12000);
    QVERIFY2(deleted.last()[3].toBool(),
             qPrintable(deleted.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 0, 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QFile restarted(freshDeletionRecovery); QVERIFY(restarted.open(QIODevice::ReadOnly));
    QCOMPARE(restarted.readAll(), beforeRestart);
#endif
  }
  void commentNavigationMultiPageWorkflow_data() {
    QTest::addColumn<QString>("fixtureName");
    QTest::addColumn<bool>("expectReadOnly");
    QTest::newRow("writable") << QStringLiteral("comment navigation.odt") << false;
    QTest::newRow("readonly") << QStringLiteral("readonly comment navigation.odt") << true;
  }
  void commentNavigationMultiPageWorkflow() {
    QFETCH(QString, fixtureName);
    QFETCH(bool, expectReadOnly);
    open(fixtureName, expectReadOnly ? QStringLiteral("readonly") : QStringLiteral("writable"));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(owned);
    QVERIFY(!original.isEmpty());
    QCOMPARE(session->readOnly(), expectReadOnly);
    QTRY_VERIFY_WITH_TIMEOUT(session->commentCatalogueGeneration() > 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QVERIFY(session->commentCatalogueError().isEmpty());
    QTRY_VERIFY(session->commentNavigationAvailable());

    const auto comments = session->comments();
    QCOMPARE(comments.at(0).toMap().value("author").toString(),
             QStringLiteral("LM Alpha"));
    QCOMPARE(comments.at(0).toMap().value("resolved").toBool(), false);
    QCOMPARE(comments.at(1).toMap().value("author").toString(),
             QStringLiteral("LM 中文审阅者"));
    QCOMPARE(comments.at(1).toMap().value("resolved").toBool(), true);
    QVERIFY(comments.at(1).toMap().value("text").toString().contains('\n'));
    QCOMPARE(comments.at(2).toMap().value("author").toString(),
             QStringLiteral("LM Omega"));

    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::commentNavigationFinished);
    const auto navigateAndVerify = [&](int index, int expectedPage) {
      const auto entry = comments.at(index).toMap();
      const auto id = entry.value("id").toString();
      const auto expectedCount = navigated.size() + 1;
      QVERIFY(session->goToComment(id, session->commentCatalogueGeneration(),
                                   session->documentEpoch()));
      QVERIFY(session->commentNavigationPending());
      QVERIFY(!session->commentNavigationAvailable());
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), expectedCount, 12000);
      QCOMPARE(navigated.last()[2].toString(), id);
      const auto target = navigated.last()[3].toRectF();
      QVERIFY2(navigated.last()[4].toString().isEmpty(),
               qPrintable(navigated.last()[4].toString()));
      QVERIFY(target.height() > 0);
      QCOMPARE(session->selectedCommentId(), id);
      QTRY_COMPARE_WITH_TIMEOUT(session->currentPhysicalPage(), expectedPage,
                                10000);
      QTRY_VERIFY_WITH_TIMEOUT(
          session->caret().height() > 0 &&
              target.adjusted(-120, -120, 120, 120)
                  .contains(session->caret().center()),
          10000);
      barrier();
      QTRY_VERIFY(session->commentNavigationAvailable());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                  !commands->get("edit.redo")->enabled);
    };

    // Exercise forward, backward, resolved selected-text, and idempotent targets.
    navigateAndVerify(2, 8);
    navigateAndVerify(0, 1);
    navigateAndVerify(1, 4);
    navigateAndVerify(1, 4);

    session->close(true);
    QCOMPARE(bytes(owned), original);
  }
  void hyperlinkWorkflow_data() {
    QTest::addColumn<bool>("selected");
    QTest::newRow("collapsed-cursor") << false;
    QTest::newRow("selected-text") << true;
  }
  void hyperlinkWorkflow() {
    QFETCH(bool, selected);
    open("mixed script formatting.odt");
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll()
                                                               : QByteArray();
    };
    const auto source = owned;
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *action = commands->get("writer.insertHyperlink");
    QVERIFY(action && action->uno == ".uno:HyperlinkDialog" &&
            action->shortcut == "Ctrl+K" && !action->checkable &&
            !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:HyperlinkDialog"), QString("enabled"));
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::hyperlinkInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/hyperlink-" +
        (selected ? "selected" : "collapsed") + " owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    key(1028 | 0x2000); // Last paragraph, start.
    if (selected) {
      key(1029);             // End of the last paragraph.
      key(1028 | 0x1000);    // Shift+Home: real backward text selection.
      QTRY_VERIFY(session->textSelectionValid());
    }
    QTRY_VERIFY(action->enabled && session->hyperlinkInsertionAvailable());
    const QString display = selected ? session->hyperlinkSelectionText()
                                     : QStringLiteral("LM Link 中文");
    QVERIFY(!display.isEmpty());
    const QString url = selected ? QStringLiteral("https://example.org/selected")
                                 : QStringLiteral("https://example.com/lm?x=1#frag");
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(generation > 0);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/hyperlink-" +
          (selected ? "selected-" : "collapsed-") + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        const auto destination = evidence + "/" + QFileInfo(path).fileName();
        QVERIFY(!QFile::exists(destination) || QFile::remove(destination));
        QVERIFY(QFile::copy(path, destination));
      }
    };
    savePhase("baseline");
    QVERIFY(!session->insertHyperlink(display, url, epoch - 1, generation));
    QVERIFY(!session->insertHyperlink(display, url, epoch, generation - 1));
    QVERIFY(!session->insertHyperlink(display, "ftp://example.com/file", epoch,
                                      generation));
    session->command(".uno:HyperlinkDialog");
    session->command(".uno:SetHyperlink", lm::hyperlinkArguments(display, url));
    QVERIFY(!session->dirty() && !session->hyperlinkInsertionPending());
    if (selected)
      QVERIFY(!session->insertHyperlink(display + " changed", url, epoch,
                                        generation));

    const auto count = finished.size();
    const auto receiptCount = results.size();
    QVERIFY(session->insertHyperlink(display, url, epoch, generation));
    QVERIFY(session->hyperlinkInsertionPending() && !action->enabled);
    QVERIFY(!session->insertHyperlink(display, url, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toULongLong(), generation);
    QCOMPARE(finished.last()[2].toString(), display);
    QCOMPARE(finished.last()[3].toString(), url);
    QVERIFY2(finished.last()[4].toBool(), qPrintable(finished.last()[5].toString()));
    QVERIFY(finished.last()[5].toString().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:SetHyperlink"));
    QCOMPARE(receipt.value("success"), QJsonValue(false));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_hyperlink.py"),
                     display, url};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/hyperlink readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(".uno:HyperlinkDialog"), QString("disabled"));
    emit session->commandState(".uno:HyperlinkDialog", "enabled");
    QVERIFY(!action->enabled && !session->hyperlinkInsertionAvailable());
    QVERIFY(!session->insertHyperlink("readonly", "https://example.com",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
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
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/fresh hyperlink recovery.odt";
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
  void hyperlinkOpenNativePreflight() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Last paragraph, start.
    QTRY_VERIFY(session->hyperlinkInsertionAvailable());
    const QString display = QStringLiteral("Open target 中文");
    const QString url = QStringLiteral("https://example.com/lm-open?x=1#frag");
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::hyperlinkInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(session->insertHyperlink(display, url, session->documentEpoch(),
                                     session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY2(inserted.last()[4].toBool(),
             qPrintable(inserted.last()[5].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    session->close(true);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/hyperlink-open-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy found(&native, &lm::LibreOfficeEngine::literalSearchResult);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    native.open(owned, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.findLiteral(display, false, true, 77, 42);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY2(found.last()[2].toBool(),
             qPrintable(found.last()[5].toString()));
    native.command(".uno:OpenHyperlinkOnCursor", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(std::any_of(
        callbacks.cbegin(), callbacks.cend(), [](const QList<QVariant> &row) {
          return row[1].toInt() == LOK_CALLBACK_HYPERLINK_CLICKED;
        }), 10000);
    for (const auto &row : callbacks) {
      if (row[1].toInt() != LOK_CALLBACK_HYPERLINK_CLICKED)
        continue;
      qInfo() << "native hyperlink callback payload" << row[2].toByteArray();
      QCOMPARE(row[0].toULongLong(), quint64(77));
      QCOMPARE(QString::fromUtf8(row[2].toByteArray()), url);
    }
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QSignalSpy foundInSession(session.get(),
                              &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(display, false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 1, 10000);
    QVERIFY(foundInSession.last()[2].toBool());
    QSignalSpy requested(session.get(),
                         &lm::DocumentSession::hyperlinkOpenRequested);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::hyperlinkOpenFinished);
    ExternalUrlCapture captured;
    QDesktopServices::setUrlHandler("https", &captured, "capture");
    auto resetHandler = qScopeGuard([] {
      QDesktopServices::unsetUrlHandler("https");
    });
    const auto sessionEpoch = session->documentEpoch();
    QVERIFY(!session->requestHyperlinkOpenAtCursor(sessionEpoch - 1));
    session->command(".uno:OpenHyperlinkOnCursor", R"({"bad":true})");
    QVERIFY(session->error().contains("does not accept"));
    QVERIFY(!session->dirty());

    QVERIFY(session->requestHyperlinkOpenAtCursor(sessionEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 1, 10000);
    QCOMPARE(requested.last()[0].toULongLong(), sessionEpoch);
    QCOMPARE(requested.last()[2].toUrl(), QUrl(url));
    const auto cancelledRequest = requested.last()[1].toULongLong();
    QVERIFY(session->hyperlinkOpenPending());
    QCOMPARE(session->hyperlinkOpenUrl(), QUrl(url));
    QVERIFY(!session->cancelHyperlinkOpen(sessionEpoch - 1,
                                         cancelledRequest));
    QVERIFY(session->hyperlinkOpenPending());
    QVERIFY(session->cancelHyperlinkOpen(sessionEpoch, cancelledRequest));
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(captured.urls.isEmpty() && !session->dirty());

    QVERIFY(session->requestHyperlinkOpenAtCursor(sessionEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 2, 10000);
    const auto acceptedRequest = requested.last()[1].toULongLong();
    QVERIFY(!session->confirmHyperlinkOpen(sessionEpoch - 1,
                                          acceptedRequest));
    QVERIFY(session->hyperlinkOpenPending());
    QVERIFY(session->confirmHyperlinkOpen(sessionEpoch, acceptedRequest));
    QTRY_COMPARE(captured.urls.size(), 1);
    QCOMPARE(captured.urls.first(), QUrl(url));
    QCOMPARE(finished.size(), 2);
    QVERIFY(finished.last()[3].toBool() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(!session->hyperlinkOpenPending() && !session->dirty());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    QVERIFY(session->requestHyperlinkOpenAtCursor(sessionEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 3, 10000);
    const auto staleRequest = requested.last()[1].toULongLong();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->hyperlinkOpenPending());
    QVERIFY(!session->cancelHyperlinkOpen(sessionEpoch, staleRequest));
    QVERIFY(!session->dirty());

    QVERIFY(session->findLiteral(display, false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 2, 10000);
    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 4, 10000);
#ifdef Q_OS_UNIX
    const auto disconnectedEpoch = session->documentEpoch();
    const auto disconnectedRequest = requested.last()[1].toULongLong();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->hyperlinkOpenPending() && !session->dirty() &&
            !session->recoveryRequired());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), disconnectedEpoch);
    QCOMPARE(finished.last()[1].toULongLong(), disconnectedRequest);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("disconnected"));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
#else
    QVERIFY(session->cancelHyperlinkOpen(
        session->documentEpoch(), requested.last()[1].toULongLong()));
#endif

    const auto readonly = work.path() + "/hyperlink-open-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(session->findLiteral(display, false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 3, 10000);
    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 5, 10000);
    QVERIFY(session->cancelHyperlinkOpen(
        session->documentEpoch(), requested.last()[1].toULongLong()));
    QVERIFY(!session->dirty());
  }
  void bookmarkWorkflow() {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *action = commands->get("writer.insertBookmark");
    QVERIFY(action && action->uno == ".uno:InsertBookmark" && !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:InsertBookmark"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->bookmarkInsertionAvailable());
    QSignalSpy finished(session.get(), &lm::DocumentSession::bookmarkInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/bookmark workflow owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000); QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/bookmark-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE"); !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->insertBookmark(QStringLiteral("LM stale"), epoch - 1));
    for (const auto &name : {QString(), QStringLiteral("Bad/Name"), QStringLiteral("Bad;Name")})
      QVERIFY(!session->insertBookmark(name, epoch));
    session->command(".uno:InsertBookmark");
    session->command(".uno:InsertBookmark",
                     R"({"Bookmark":{"type":"string","value":"raw"}})");
    QVERIFY(!session->dirty() && !session->bookmarkInsertionPending());

    const auto name = QStringLiteral("LM_Bookmark_中文");
    auto count = finished.size(); const auto receiptCount = results.size();
    QVERIFY(session->insertBookmark(name, epoch));
    QVERIFY(session->bookmarkInsertionPending() && !action->enabled);
    QVERIFY(!session->insertBookmark(QStringLiteral("second"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QVERIFY(finished.last()[2].toBool()); QVERIFY(finished.last()[3].toString().isEmpty());
    // Writer 25.8.3.2 reports success=false even though the bookmark exists.
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:InsertBookmark"));
    QCOMPARE(receipt.value("success"), QJsonValue(false));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase("applied");

    count = finished.size(); QVERIFY(session->insertBookmark(name, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QVERIFY(!finished.last()[2].toBool());
    QVERIFY(finished.last()[3].toString().contains("already exists"));
    QVERIFY(!session->dirty() && !session->bookmarkInsertionPending());

    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess oracle; QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_bookmark.py"), name};
    args.append(snapshots); oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/bookmark readonly 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"), "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly()); QTRY_COMPARE(states.value(".uno:InsertBookmark"), QString("disabled"));
    emit session->commandState(".uno:InsertBookmark", "enabled");
    QVERIFY(!action->enabled && !session->bookmarkInsertionAvailable());
    QVERIFY(!session->insertBookmark(QStringLiteral("readonly"), session->documentEpoch()));
    session->command(".uno:InsertBookmark"); barrier();
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void bookmarkNavigationWorkflow() {
    const QString first = QStringLiteral("LM First α");
    const QString middle = QStringLiteral("LM Middle 中文");
    const QString last = QStringLiteral("LM Last % mark");
    const QStringList expectedNames{first, middle, last};
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto waitForCatalogue = [&] {
      QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
      const auto names = session->bookmarks();
      const QSet<QString> actual(names.cbegin(), names.cend());
      const QSet<QString> expected(expectedNames.cbegin(),
                                   expectedNames.cend());
      QVERIFY(actual == expected);
      QVERIFY(session->bookmarkCatalogueGeneration() > 0);
      QVERIFY2(session->bookmarkCatalogueError().isEmpty(),
               qPrintable(session->bookmarkCatalogueError()));
      QTRY_VERIFY(session->bookmarkNavigationAvailable());
    };
    const auto openFixture = [&](const QString &fixtureName,
                                 const QString &ownedName) {
      const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                               .dir().filePath(fixtureName);
      const auto target = work.path() + "/" + ownedName;
      QVERIFY(QFileInfo::exists(fixture));
      QVERIFY(!QFile::exists(target) || QFile::remove(target));
      QVERIFY(QFile::copy(fixture, target));
      owned = target;
      // The preceding history-preservation slice deliberately leaves one
      // controlled edit redone; switching fixtures discards only that owned
      // temporary document.
      session->open(QUrl::fromLocalFile(owned), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      waitForCatalogue();
    };

    open("bookmark range navigation.odt");
    waitForCatalogue();
    QCOMPARE(session->physicalPageCount(), 8);
    QVERIFY(!session->dirty());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::bookmarkNavigationFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    // An edit dispatched immediately before navigation remains fenced even
    // before its native callback arrives.  Once that one real edit is undone,
    // the read-only navigation workflow becomes available again.
    session->paste(QStringLiteral("Q"));
    QVERIFY(session->dirty());
    QVERIFY(!session->goToBookmark(first,
                                   session->bookmarkCatalogueGeneration(),
                                   session->documentEpoch()));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());
    waitForCatalogue();
    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    const auto rejectedCount = finished.size();
    QVERIFY(!session->goToBookmark(first, generation, epoch - 1));
    QVERIFY(!session->goToBookmark(first, generation - 1, epoch));
    QVERIFY(!session->goToBookmark(QStringLiteral("missing"), generation,
                                   epoch));
    QVERIFY(!session->goToBookmark(QStringLiteral("bad\nidentity"),
                                   generation, epoch));
    QCOMPARE(finished.size(), rejectedCount);
    QVERIFY(!session->bookmarkNavigationPending() && !session->dirty());
    session->command(".uno:GotoMark", lm::goToBookmarkArguments(last));
    QVERIFY(!session->bookmarkNavigationPending() && !session->dirty());
    QVERIFY(!session->bookmarkNavigationError().isEmpty());

    const auto navigate = [&](const QString &name, int page,
                              const QString &confirmation, int cursor = -1,
                              bool expectedDirty = false) {
      QTRY_VERIFY(session->bookmarkNavigationAvailable());
      const auto currentEpoch = session->documentEpoch();
      const auto currentGeneration = session->bookmarkCatalogueGeneration();
      const auto count = finished.size();
      QVERIFY(session->goToBookmark(name, currentGeneration, currentEpoch));
      QVERIFY(session->bookmarkNavigationPending());
      QVERIFY(!session->goToBookmark(name, currentGeneration, currentEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
      const auto result = finished.last();
      QCOMPARE(result[0].toULongLong(), currentEpoch);
      QVERIFY(result[1].toULongLong() > 0);
      QCOMPARE(result[2].toString(), name);
      QCOMPARE(result[3].toULongLong(), currentGeneration);
      QCOMPARE(result[4].toString(), confirmation);
      QCOMPARE(result[5].toInt(), page);
      const auto caret = result[6].toRectF();
      QVERIFY(caret.height() > 0 && caret.width() >= 0);
      QVERIFY(caret.y() >= 284 + (page - 1) * 16124);
      QVERIFY(caret.bottom() <= 16124 + (page - 1) * 16124);
      QVERIFY2(result[7].toString().isEmpty(),
               qPrintable(result[7].toString()));
      QVERIFY(!session->bookmarkNavigationPending());
      QCOMPARE(session->bookmarkNavigationConfirmation(), confirmation);
      QCOMPARE(session->bookmarkNavigationPage(), page);
      QTRY_COMPARE(session->currentPhysicalPage(), page);
      QTRY_VERIFY(session->surroundingText().contains(
          QString("page %1").arg(page), Qt::CaseInsensitive));
      if (cursor >= 0)
        QTRY_COMPARE(session->cursorPosition(), cursor);
      QCOMPARE(session->dirty(), expectedDirty);
    };

    // Range marks expose their exact identity through Writer's public query,
    // including the no-movement repeat case.
    navigate(first, 1, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), first);
    navigate(middle, 4, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), middle);
    navigate(last, 8, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), last);
    navigate(last, 8, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), last);
    // The earlier controlled edit was undone. Navigation must preserve that
    // exact history state: no Undo entry of its own, while the real edit
    // remains available through Redo.
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("edit.undo")->enabled &&
                                 commands->get("edit.redo")->enabled,
                             10000);

    // A real edit reservation immediately invalidates the exact-location
    // claim, including typed APIs that bypass key()/paste()/command().
    session->paste(QStringLiteral("I"));
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());
    navigate(last, 8, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), last);

    // Find is read-only history-wise but moves the native selection. It must
    // clear the prior exact bookmark claim before dispatch.
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(QStringLiteral("page 1"), false, false,
                                 session->documentEpoch()));
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    QVERIFY(!session->dirty());
    navigate(last, 8, QStringLiteral("exact"));
    QCOMPARE(session->selectedBookmarkName(), last);

    // Any subsequent real cursor navigation invalidates the exact-location
    // claim while retaining the fresh catalogue.
    const auto navigationGeneration =
        session->bookmarkCatalogueGeneration();
    key(1029);
    QVERIFY(session->selectedBookmarkName().isEmpty());
    QVERIFY(session->bookmarkNavigationConfirmation().isEmpty());
    QCOMPARE(session->bookmarkNavigationPage(), 0);
    QCOMPARE(session->bookmarkCatalogueGeneration(), navigationGeneration);
    QVERIFY(session->bookmarkNavigationAvailable());

    // A clean Save after navigation must not create edit history. Writer may
    // legitimately refresh package metadata, so persistence is verified by
    // reopening the saved document and exercising its native catalogue.
    auto saveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QVERIFY(!bytes(owned).isEmpty());
    navigate(first, 1, QStringLiteral("exact"));
    saveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    waitForCatalogue();
    QVERIFY(session->documentEpoch() != epoch);
    QVERIFY(session->bookmarkCatalogueGeneration() > 0);
    QVERIFY(!session->dirty());

    // Navigation preserves one existing edit as exactly one Undo/Redo entry;
    // it does not insert a hidden history action of its own.
    key(1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYINPUT, 'Z', 0);
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    navigate(middle, 4, QStringLiteral("exact"), -1, true);
    QVERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    // Point marks cannot expose their current identity through public LOK.
    // Movement remains observable; a repeat at the same location is kept as
    // an explicitly weaker, non-exact terminal confirmation.
    openFixture("bookmark point navigation.odt",
                "bookmark point navigation owned.odt");
    QSignalSpy pointFinished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished);
    const auto navigatePoint = [&](const QString &name, int page, int cursor,
                                   const QString &confirmation) {
      QTRY_VERIFY(session->bookmarkNavigationAvailable());
      const auto currentEpoch = session->documentEpoch();
      const auto currentGeneration = session->bookmarkCatalogueGeneration();
      const auto count = pointFinished.size();
      QVERIFY(session->goToBookmark(name, currentGeneration, currentEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(pointFinished.size(), count + 1, 12000);
      const auto result = pointFinished.last();
      QCOMPARE(result[0].toULongLong(), currentEpoch);
      QCOMPARE(result[2].toString(), name);
      QCOMPARE(result[3].toULongLong(), currentGeneration);
      QCOMPARE(result[4].toString(), confirmation);
      QCOMPARE(result[5].toInt(), page);
      QVERIFY(result[6].toRectF().height() > 0);
      QVERIFY2(result[7].toString().isEmpty(),
               qPrintable(result[7].toString()));
      QTRY_COMPARE(session->currentPhysicalPage(), page);
      QTRY_COMPARE(session->cursorPosition(), cursor);
      QTRY_VERIFY(session->surroundingText().contains(
          QString("page %1").arg(page), Qt::CaseInsensitive));
      QVERIFY(session->selectedBookmarkName().isEmpty());
      QVERIFY(!session->dirty());
    };
    navigatePoint(last, 8, 26, QStringLiteral("observed-movement"));
    navigatePoint(first, 1, 3, QStringLiteral("observed-movement"));
    navigatePoint(middle, 4, 13, QStringLiteral("observed-movement"));
    navigatePoint(last, 8, 26, QStringLiteral("observed-movement"));
    navigatePoint(last, 8, 26, QStringLiteral("idempotent-unconfirmed"));
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openFixture("readonly bookmark point navigation.odt",
                "readonly bookmark point navigation owned.odt");
    QVERIFY(session->readOnly());
    const auto readonlyBytes = bytes(owned);
    QVERIFY(!readonlyBytes.isEmpty());
    QSignalSpy readonlyFinished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished);
    const auto readonlyGeneration = session->bookmarkCatalogueGeneration();
    QVERIFY(session->goToBookmark(last, readonlyGeneration,
                                  session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 1, 12000);
    QCOMPARE(readonlyFinished.last()[4].toString(),
             QStringLiteral("observed-movement"));
    QCOMPARE(readonlyFinished.last()[5].toInt(), 8);
    QVERIFY(readonlyFinished.last()[7].toString().isEmpty());
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    QVERIFY(session->goToBookmark(last, readonlyGeneration,
                                  session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 2, 12000);
    QCOMPARE(readonlyFinished.last()[4].toString(),
             QStringLiteral("idempotent-unconfirmed"));
    QVERIFY(!session->dirty());
    session->close(true);
    QCOMPARE(bytes(owned), readonlyBytes);
  }
  void bookmarkDeletionWorkflow() {
    const QString target = QStringLiteral("LM Exact 中文 %");
    const QString neighbor = target + QStringLiteral(" extended");
    const QString unrelated = QStringLiteral("LM Other α");
    const QStringList baselineNames{target, neighbor, unrelated};
    const QStringList deletedNames{neighbor, unrelated};
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto waitForNames = [&](const QStringList &expected) {
      QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks(), expected, 10000);
      QVERIFY2(session->bookmarkCatalogueError().isEmpty(),
               qPrintable(session->bookmarkCatalogueError()));
    };
    const auto openFixture = [&](const QString &fixtureName,
                                 const QString &ownedName) {
      const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                               .dir().filePath(fixtureName);
      const auto destination = work.path() + "/" + ownedName;
      QVERIFY2(QFile::copy(fixture, destination), qPrintable(fixture));
      owned = destination;
      session->open(QUrl::fromLocalFile(owned), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      waitForNames(baselineNames);
    };

    open("bookmark deletion.odt");
    waitForNames(baselineNames);
    QVERIFY(!session->dirty());
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::bookmarkDeletionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/bookmark-delete-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence =
              qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    const auto epoch = session->documentEpoch();
    const auto generation = session->bookmarkCatalogueGeneration();
    QVERIFY(generation > 0);
    QVERIFY(!session->deleteBookmark(target, generation, epoch - 1));
    QVERIFY(!session->deleteBookmark(target, generation - 1, epoch));
    QVERIFY(!session->deleteBookmark(QStringLiteral("missing"), generation,
                                     epoch));
    session->command(".uno:DeleteBookmark",
                     lm::deleteBookmarkArguments(target));
    QVERIFY(!session->dirty() && !session->bookmarkDeletionPending());

    const auto receiptCount = results.size();
    QVERIFY(session->deleteBookmark(target, generation, epoch));
    QVERIFY(session->bookmarkDeletionPending() && session->dirty());
    QVERIFY(!session->deleteBookmark(neighbor, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toULongLong(), generation);
    QCOMPARE(finished.last()[2].toString(), target);
    QVERIFY(finished.last()[3].toBool());
    QVERIFY2(finished.last()[4].toString().isEmpty(),
             qPrintable(finished.last()[4].toString()));
    waitForNames(deletedNames);
    QVERIFY(session->bookmarkCatalogueGeneration() > generation);
    QVERIFY(!session->bookmarkDeletionPending());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:DeleteBookmark"));
    // Writer 25.8.3.2 uses a void receipt even for a successful deletion.
    QCOMPARE(receipt.value("success"), QJsonValue(false));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(!commands->get("edit.redo")->enabled);
    savePhase("deleted");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    waitForNames(baselineNames);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                commands->get("edit.redo")->enabled);
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    waitForNames(deletedNames);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    waitForNames(deletedNames);
    QVERIFY(!session->dirty());
    savePhase("reopened");

    QProcess oracle;
    QStringList oracleArgs{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_bookmark_deletion.py"),
        target, neighbor, unrelated};
    oracleArgs.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArgs);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    openFixture("protected bookmark deletion.odt",
                "protected bookmark deletion owned.odt");
    const auto protectedBytes = bytes(owned);
    const auto protectedGeneration = session->bookmarkCatalogueGeneration();
    // The catalogue can arrive before Writer's asynchronous EditDoc state.
    // Prove the protected fixture is writable before expecting the typed
    // mutation gate; an immediate availability assertion is timing-dependent.
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:EditDoc"), QString("true"),
                              10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->bookmarkDeletionAvailable(), 10000);
    const auto protectedCount = finished.size();
    QVERIFY(session->deleteBookmark(target, protectedGeneration,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), protectedCount + 1, 12000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("did not delete"));
    waitForNames(baselineNames);
    QCOMPARE(session->bookmarkCatalogueGeneration(), protectedGeneration);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QCOMPARE(bytes(owned), protectedBytes);

    openFixture("readonly bookmark deletion.odt",
                "readonly bookmark deletion owned.odt");
    const auto readonlyBytes = bytes(owned);
    QVERIFY(session->readOnly());
    QVERIFY(!session->bookmarkDeletionAvailable());
    QVERIFY(!session->deleteBookmark(target,
                                     session->bookmarkCatalogueGeneration(),
                                     session->documentEpoch()));
    session->command(".uno:DeleteBookmark",
                     lm::deleteBookmarkArguments(target));
    QVERIFY(!session->dirty() && !session->bookmarkDeletionPending());
    waitForNames(baselineNames);
    session->close(true);
    QCOMPARE(bytes(owned), readonlyBytes);
  }
  void sectionWorkflow() {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *action = commands->get("writer.insertSection");
    QVERIFY(action && action->uno == ".uno:InsertSection" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:InsertSection"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionInsertionAvailable());
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/section workflow owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/section-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->insertSection(QStringLiteral("stale"), epoch - 1));
    for (const auto &name : {QString(), QStringLiteral(" leading"),
                             QStringLiteral("trailing "),
                             QStringLiteral("line\nbreak")})
      QVERIFY(!session->insertSection(name, epoch));
    session->command(".uno:InsertSection");
    session->command(".uno:InsertSection", lm::sectionArguments("raw"));
    QVERIFY(!session->dirty() && !session->sectionInsertionPending());

    const auto name = QStringLiteral("Example Section 中文");
    const auto count = finished.size();
    const auto receiptCount = results.size();
    QVERIFY(session->insertSection(name, epoch));
    QVERIFY(session->sectionInsertionPending() && !action->enabled);
    QVERIFY(!session->insertSection(QStringLiteral("second"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toString(), name);
    QCOMPARE(finished.last()[2].toString(), name);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:InsertSection"));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");

    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"),
                     name};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/section readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(".uno:InsertSection"), QString("disabled"));
    emit session->commandState(".uno:InsertSection", "enabled");
    QVERIFY(!action->enabled && !session->sectionInsertionAvailable());
    QVERIFY(!session->insertSection(QStringLiteral("readonly"),
                                    session->documentEpoch()));
    session->command(".uno:InsertSection", lm::sectionArguments("raw"));
    barrier(); QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void sectionRenameWorkflow() {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *insertAction = commands->get("writer.insertSection");
    auto *renameAction = commands->get("writer.editSections");
    QVERIFY(insertAction && renameAction &&
            renameAction->uno == ".uno:EditRegion" &&
            !renameAction->checkable && !renameAction->requiresValue);
    QTRY_VERIFY(insertAction->enabled && session->sectionInsertionAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished),
        renamed(session.get(), &lm::DocumentSession::sectionRenameFinished),
        saved(session.get(), &lm::DocumentSession::saved);
    const auto target = work.path() + "/section rename owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    const auto oldName = QStringLiteral("Original Section 中文");
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QVERIFY(session->insertSection(oldName, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 10000);
    QVERIFY2(inserted.last()[3].toBool(),
             qPrintable(inserted.last()[4].toString()));
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/section-rename-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("enabled"));
    QTRY_VERIFY(renameAction->enabled && session->sectionRenameAvailable());
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->renameOnlySection(QStringLiteral("stale"), epoch - 1));
    for (const auto &name : {QString(), QStringLiteral(" leading"),
                             QStringLiteral("trailing "),
                             QStringLiteral("line\nbreak")})
      QVERIFY(!session->renameOnlySection(name, epoch));
    session->command(".uno:EditRegion");
    session->command(".uno:EditCurrentRegion");
    QVERIFY(!session->dirty() && !session->sectionRenamePending());

    const auto newName = QStringLiteral("Renamed Section 中文");
    auto count = renamed.size();
    QVERIFY(session->renameOnlySection(newName, epoch));
    QVERIFY(session->sectionRenamePending() && session->dirty() &&
            !renameAction->enabled);
    QVERIFY(!session->renameOnlySection(QStringLiteral("second"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), count + 1, 20000);
    QCOMPARE(renamed.last()[0].toULongLong(), epoch);
    QCOMPARE(renamed.last()[1].toString(), oldName);
    QCOMPARE(renamed.last()[2].toString(), newName);
    QVERIFY2(renamed.last()[3].toBool(),
             qPrintable(renamed.last()[4].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened");

    // A same-name submission is a common no-op.  The native dialog must be
    // cancelled before mutation and must not manufacture dirty/history state.
    QTRY_VERIFY_WITH_TIMEOUT(session->sectionRenameAvailable(), 10000);
    count = renamed.size();
    QVERIFY(session->renameOnlySection(newName, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), count + 1, 20000);
    QVERIFY(!renamed.last()[3].toBool());
    QVERIFY(renamed.last()[4].toString().contains("different section name"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"),
                     "--rename", oldName, newName};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // The v1 contract is deliberately narrower than LibreOffice's full
    // Edit Sections dialog. Two sections must fail closed without adding an
    // edit or silently renaming whichever entry Core happens to select.
    const auto secondName = QStringLiteral("Second Section 中文");
    const auto multiPath = work.path() + "/section rename multi 中文.odt";
    QProcess duplicate;
    duplicate.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"), "--duplicate",
         snapshots.last(), multiPath, secondName});
    QVERIFY(duplicate.waitForFinished(10000));
    QVERIFY2(duplicate.exitStatus() == QProcess::NormalExit &&
                 duplicate.exitCode() == 0,
             duplicate.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(multiPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    owned = multiPath;
    QTRY_VERIFY(session->sectionRenameAvailable());
    count = renamed.size();
    QVERIFY(session->renameOnlySection(QStringLiteral("must not apply"),
                                       session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), count + 1, 20000);
    QVERIFY(!renamed.last()[3].toBool());
    QVERIFY(renamed.last()[4].toString().contains("one ordinary section"));
    QTRY_VERIFY(!session->sectionRenamePending() && !session->dirty());
    const auto afterRejected = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), afterRejected + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess multiOracle;
    multiOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"), "--expect",
         owned, newName, secondName});
    QVERIFY(multiOracle.waitForFinished(10000));
    QVERIFY2(multiOracle.exitStatus() == QProcess::NormalExit &&
                 multiOracle.exitCode() == 0,
             multiOracle.readAllStandardError().constData());

    // Special and nested section configurations are outside this bounded
    // v1.  Real EditSectionDialog state must reject them without changing the
    // name, metadata, history, dirty state, or serialized ODF.
    for (const auto &mode : {QStringLiteral("protected"),
                             QStringLiteral("hidden"),
                             QStringLiteral("conditional"),
                             QStringLiteral("nested")}) {
      const auto specialPath =
          work.path() + "/section rename " + mode + " 中文.odt";
      QProcess variant;
      variant.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"), "--variant",
           mode, snapshots.last(), specialPath, QStringLiteral("Nested Section")});
      QVERIFY(variant.waitForFinished(10000));
      QVERIFY2(variant.exitStatus() == QProcess::NormalExit &&
                   variant.exitCode() == 0,
               variant.readAllStandardError().constData());
      session->open(QUrl::fromLocalFile(specialPath));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      owned = specialPath;
      QTRY_VERIFY(states.contains(".uno:EditRegion"));
      if (session->sectionRenameAvailable()) {
        count = renamed.size();
        QVERIFY(session->renameOnlySection(QStringLiteral("must not apply ") +
                                               mode,
                                           session->documentEpoch()));
        QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), count + 1, 20000);
        QVERIFY(!renamed.last()[3].toBool());
        QVERIFY(renamed.last()[4].toString().contains(
                    "one ordinary section") ||
                renamed.last()[4].toString().contains("unsupported"));
      } else {
        QVERIFY(states.value(".uno:EditRegion") == "disabled" ||
                session->readOnly());
      }
      QVERIFY(!session->sectionRenamePending() && !session->dirty());
      const auto specialSave = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), specialSave + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess specialOracle;
      specialOracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"),
           "--expect-variant", mode, specialPath, newName,
           QStringLiteral("Nested Section")});
      QVERIFY(specialOracle.waitForFinished(10000));
      QVERIFY2(specialOracle.exitStatus() == QProcess::NormalExit &&
                   specialOracle.exitCode() == 0,
               specialOracle.readAllStandardError().constData());
    }

    const auto readonly = work.path() + "/section rename readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("disabled"));
    emit session->commandState(".uno:EditRegion", "enabled");
    QVERIFY(!renameAction->enabled && !session->sectionRenameAvailable());
    QVERIFY(!session->renameOnlySection(QStringLiteral("readonly"),
                                        session->documentEpoch()));
    session->command(".uno:EditRegion");
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void sectionRemovalWorkflow() {
    open("mixed script formatting.odt");
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    const auto sectionName = QStringLiteral("Remove Me Section 中文");
    const auto baselineDocument =
        work.path() + "/section removal controlled baseline 中文.odt";
    QProcess fixture;
    fixture.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"),
         "--removal-fixture", source, baselineDocument, sectionName});
    QVERIFY(fixture.waitForFinished(10000));
    QVERIFY2(fixture.exitStatus() == QProcess::NormalExit &&
                 fixture.exitCode() == 0,
             fixture.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(baselineDocument));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    owned = baselineDocument;

    auto *action = commands->get("writer.editSections");
    QVERIFY(action && action->uno == ".uno:EditRegion" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionRemovalAvailable());
    QSignalSpy removed(session.get(),
                       &lm::DocumentSession::sectionRemovalFinished),
        saved(session.get(), &lm::DocumentSession::saved);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/section-remove-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    const auto epoch = session->documentEpoch();
    QVERIFY(!session->removeOnlySection(epoch - 1));
    session->command(".uno:EditRegion");
    session->command(".uno:EditCurrentRegion");
    QVERIFY(!session->dirty() && !session->sectionRemovalPending());

    auto count = removed.size();
    QVERIFY(session->removeOnlySection(epoch));
    QVERIFY(session->sectionRemovalPending() && session->dirty() &&
            !action->enabled && !session->sectionRemovalAvailable());
    QVERIFY(!session->removeOnlySection(epoch));
    QVERIFY(!session->renameOnlySection(QStringLiteral("must not race"),
                                        epoch));
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), count + 1, 20000);
    QCOMPARE(removed.last()[0].toULongLong(), epoch);
    QVERIFY2(removed.last()[1].toBool(),
             qPrintable(removed.last()[2].toString()));
    QVERIFY(!session->sectionRemovalPending() && session->dirty() &&
            !session->dirtyStateUnknown());
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("disabled"));
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    savePhase("removed");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("enabled"));
    barrier();
    QCOMPARE(states.value(".uno:EditRegion"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionRemovalAvailable());
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("disabled"));
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty());
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("disabled"));
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    savePhase("reopened");

    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"),
                     "--remove", sectionName};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Documents with more than one section are outside this bounded v1 and
    // must fail before the native dialog stages a mutation.
    const auto secondName = QStringLiteral("Second Section 中文");
    const auto multiPath = work.path() + "/section removal multi 中文.odt";
    QProcess duplicate;
    duplicate.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"), "--duplicate",
         snapshots.first(), multiPath, secondName});
    QVERIFY(duplicate.waitForFinished(10000));
    QVERIFY2(duplicate.exitStatus() == QProcess::NormalExit &&
                 duplicate.exitCode() == 0,
             duplicate.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(multiPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    owned = multiPath;
    QTRY_VERIFY(session->sectionRemovalAvailable());
    count = removed.size();
    QVERIFY(session->removeOnlySection(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), count + 1, 20000);
    QVERIFY(!removed.last()[1].toBool());
    QVERIFY(removed.last()[2].toString().contains("one ordinary section"));
    QVERIFY(session->ready() && !session->recoveryRequired() &&
            !session->sectionRemovalPending() && !session->dirty());
    QProcess multiOracle;
    multiOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_section.py"), "--expect",
         multiPath, sectionName, secondName});
    QVERIFY(multiOracle.waitForFinished(10000));
    QVERIFY2(multiOracle.exitStatus() == QProcess::NormalExit &&
                 multiOracle.exitCode() == 0,
             multiOracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/section removal readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(".uno:EditRegion"), QString("disabled"));
    emit session->commandState(".uno:EditRegion", "enabled");
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    QVERIFY(!session->removeOnlySection(session->documentEpoch()));
    session->command(".uno:EditRegion");
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void referenceWorkflow() {
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll()
                                                               : QByteArray();
    };
    const auto source = owned;
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    auto *action = commands->get("writer.insertReference");
    QVERIFY(action && action->uno == ".uno:InsertReferenceField" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(states.value(".uno:InsertReferenceField"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->referenceInsertionAvailable());
    QSignalSpy bookmarks(session.get(),
                         &lm::DocumentSession::bookmarkInsertionFinished);
    QSignalSpy references(session.get(),
                          &lm::DocumentSession::referenceInsertionFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto ownedTarget = work.path() + "/reference workflow owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(ownedTarget), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = ownedTarget;

    const auto target = QStringLiteral("LM_Reference_Target_中文");
    QVERIFY(session->insertBookmark(target, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(bookmarks.size(), 1, 10000);
    QVERIFY2(bookmarks.last()[2].toBool(),
             qPrintable(bookmarks.last()[3].toString()));
    const auto savePhase = [&](const QString &phase, QStringList &snapshots) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/reference-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        const auto destination = evidence + "/" + QFileInfo(path).fileName();
        QVERIFY(!QFile::exists(destination) || QFile::remove(destination));
        QVERIFY(QFile::copy(path, destination));
      }
    };
    QStringList snapshots;
    savePhase("baseline", snapshots);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(generation > 0);
    QVERIFY(!session->insertReference(target, epoch - 1, generation));
    QVERIFY(!session->insertReference(target, epoch, generation - 1));
    session->command(".uno:InsertReferenceField");
    session->command(".uno:InsertField", lm::pageReferenceArguments(target));
    QVERIFY(!session->dirty() && !session->referenceInsertionPending());

    auto count = references.size();
    QVERIFY(session->insertReference(QStringLiteral("missing target"), epoch,
                                     generation));
    QTRY_COMPARE_WITH_TIMEOUT(references.size(), count + 1, 10000);
    QVERIFY(!references.last()[3].toBool());
    QVERIFY(references.last()[4].toString().contains("no longer exists"));
    QTRY_VERIFY(!session->dirty() && !session->referenceInsertionPending());

    count = references.size(); const auto receiptCount = results.size();
    QVERIFY(session->insertReference(target, epoch, generation));
    QVERIFY(session->referenceInsertionPending() && !action->enabled);
    QVERIFY(!session->insertReference(target, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(references.size(), count + 1, 10000);
    QCOMPARE(references.last()[0].toULongLong(), epoch);
    QCOMPARE(references.last()[1].toULongLong(), generation);
    QCOMPARE(references.last()[2].toString(), target);
    QVERIFY2(references.last()[3].toBool(),
             qPrintable(references.last()[4].toString()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > receiptCount, 10000);
    const auto receipt = QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(".uno:InsertField"));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied", snapshots);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); savePhase("undo", snapshots);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); savePhase("redo", snapshots);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty()); savePhase("reopened", snapshots);

    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_reference.py"),
                     target};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/reference readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(states.value(".uno:InsertReferenceField"), QString("disabled"));
    emit session->commandState(".uno:InsertReferenceField", "enabled");
    QVERIFY(!action->enabled && !session->referenceInsertionAvailable());
    QVERIFY(!session->insertReference(target, session->documentEpoch(),
                                      session->textContextGeneration()));
    session->command(".uno:InsertField", lm::pageReferenceArguments(target));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void referenceCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    const auto target = QStringLiteral("LM_Reference_Crash");
    QSignalSpy bookmark(session.get(),
                        &lm::DocumentSession::bookmarkInsertionFinished);
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QVERIFY(session->insertBookmark(target, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(bookmark.size(), 1, 10000);
    QVERIFY(bookmark.last()[2].toBool());
    QTRY_VERIFY(session->referenceInsertionAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/fresh reference recovery.odt";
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
  void sectionNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/section-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
        context(&native, &lm::LibreOfficeEngine::textContext),
        callbacks(&native, &lm::LibreOfficeEngine::callback),
        unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
        inserted(&native, &lm::LibreOfficeEngine::sectionInsertionResult),
        shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = work.path() + "/section native source.odt";
    QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QTRY_VERIFY(!context.isEmpty());
    const auto enabled = [&] {
      for (const auto &row : callbacks)
        if (row[1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
            row[2].toByteArray() == ".uno:InsertSection=enabled")
          return true;
      return false;
    };
    QTRY_VERIFY(enabled());
    const auto row = context.last();
    const auto text = QJsonDocument::fromJson(row[1].toByteArray())
                          .object()
                          .value("content")
                          .toString();
    const int cursor = row[2].toInt();
    native.command(".uno:InsertSection", {}, 991);
    QTRY_COMPARE(unchanged.size(), 1);
    native.command(".uno:InsertSection", lm::sectionArguments("raw"), 992);
    QTRY_COMPARE(unchanged.size(), 2);
    native.insertSection("stale", text, cursor, 76, 993);
    QTRY_COMPARE(unchanged.size(), 3); QTRY_COMPARE(inserted.size(), 1);
    native.insertSection("wrong text", text + "stale", cursor, 77, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 4, 10000);
    QTRY_COMPARE(inserted.size(), 2);
    native.insertSection("wrong cursor", text, cursor + 1, 77, 995);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 5, 10000);
    QTRY_COMPARE(inserted.size(), 3);
    for (int i = 0; i < inserted.size(); ++i)
      QVERIFY(!inserted[i][4].toBool());
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void sectionCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->sectionInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished);
    QVERIFY(session->insertSection("Crash Section", session->documentEpoch()));
    QVERIFY(session->sectionInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0); resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!session->sectionInsertionPending() &&
            !session->sectionInsertionAvailable());
    const auto recovered = work.path() + "/fresh section recovery.odt";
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
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished),
        renamed(session.get(), &lm::DocumentSession::sectionRenameFinished),
        saved(session.get(), &lm::DocumentSession::saved);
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
    const auto recovered = work.path() + "/fresh section rename recovery.odt";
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
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::sectionInsertionFinished),
        removed(session.get(), &lm::DocumentSession::sectionRemovalFinished),
        saved(session.get(), &lm::DocumentSession::saved);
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
    const auto recovered = work.path() + "/fresh section remove recovery.odt";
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
  void bookmarkNativeGuards() {
    auto config = lm::RuntimeConfig::discover(); config.profile = work.path() + "/bookmark-native-profile";
    lm::LibreOfficeEngine native(config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
        context(&native, &lm::LibreOfficeEngine::textContext),
        callbacks(&native, &lm::LibreOfficeEngine::callback),
        unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
        inserted(&native, &lm::LibreOfficeEngine::bookmarkInsertionResult),
        catalogues(&native, &lm::LibreOfficeEngine::bookmarkCatalogue),
        navigated(&native, &lm::LibreOfficeEngine::bookmarkNavigationResult),
        shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("bookmark range navigation.odt");
    const auto source = work.path() + "/bookmark native source.odt"; QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77); QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000); QTRY_VERIFY(!context.isEmpty());
    const auto enabled = [&] { for (const auto &row : callbacks)
      if (row[1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
          row[2].toByteArray() == ".uno:InsertBookmark=enabled") return true;
      return false; };
    QTRY_VERIFY(enabled());
    const auto row = context.last();
    const auto text = QJsonDocument::fromJson(row[1].toByteArray()).object().value("content").toString();
    const int cursor = row[2].toInt();
    native.command(".uno:InsertBookmark", {}, 991); QTRY_COMPARE(unchanged.size(), 1);
    native.command(".uno:InsertBookmark", lm::bookmarkArguments("raw"), 992);
    QTRY_COMPARE(unchanged.size(), 2);
    native.insertBookmark("stale", text, cursor, 76, 993);
    QTRY_COMPARE(unchanged.size(), 3); QTRY_COMPARE(inserted.size(), 1);
    native.insertBookmark("wrong text", text + "stale", cursor, 77, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 4, 10000); QTRY_COMPARE(inserted.size(), 2);
    native.insertBookmark("wrong cursor", text, cursor + 1, 77, 995);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 5, 10000); QTRY_COMPARE(inserted.size(), 3);
    for (int i = 0; i < inserted.size(); ++i) QVERIFY(!inserted[i][3].toBool());

    QTRY_VERIFY_WITH_TIMEOUT(!catalogues.isEmpty(), 10000);
    const auto catalogue = catalogues.last();
    QCOMPARE(catalogue[0].toULongLong(), quint64(77));
    const auto generation = catalogue[1].toULongLong();
    QVERIFY(generation > 0);
    QCOMPARE(catalogue[2].toStringList().size(), 3);
    QVERIFY(catalogue[3].toString().isEmpty());
    const auto target = QStringLiteral("LM Last % mark");
    native.command(".uno:GotoMark", lm::goToBookmarkArguments(target), 996);
    QTRY_COMPARE(unchanged.size(), 6);
    const auto assertRejected = [&](const QString &name,
                                    quint64 requestedGeneration,
                                    quint64 requestedEpoch, quint64 ticket) {
      const auto count = navigated.size();
      native.goToBookmark(name, requestedGeneration, requestedEpoch, ticket);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), count + 1, 10000);
      const auto result = navigated.last();
      QCOMPARE(result[0].toULongLong(), requestedEpoch);
      QCOMPARE(result[1].toULongLong(), ticket);
      QCOMPARE(result[2].toString(), name);
      QCOMPARE(result[3].toULongLong(), requestedGeneration);
      QVERIFY(result[4].toString().isEmpty());
      QCOMPARE(result[5].toInt(), 0);
      QVERIFY(result[6].toRectF().isEmpty());
      QVERIFY(!result[7].toString().isEmpty());
    };
    assertRejected(target, generation, 76, 1001);
    assertRejected(target, generation - 1, 77, 1002);
    assertRejected(QStringLiteral("missing"), generation, 77, 1003);
    const auto navigationCount = navigated.size();
    native.goToBookmark(target, generation, 77, 1004);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navigationCount + 1, 12000);
    const auto result = navigated.last();
    QCOMPARE(result[0].toULongLong(), quint64(77));
    QCOMPARE(result[1].toULongLong(), quint64(1004));
    QCOMPARE(result[2].toString(), target);
    QCOMPARE(result[3].toULongLong(), generation);
    QCOMPARE(result[4].toString(), QStringLiteral("exact"));
    QCOMPARE(result[5].toInt(), 8);
    QVERIFY(result[6].toRectF().height() > 0);
    QVERIFY2(result[7].toString().isEmpty(), qPrintable(result[7].toString()));
    native.shutdown(); QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000); QVERIFY(shutdown.last()[0].toBool());
  }
  void bookmarkCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly)); const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId(); QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session.get(), &lm::DocumentSession::bookmarkInsertionFinished);
    QVERIFY(session->insertBookmark("crash", session->documentEpoch()));
    QVERIFY(session->bookmarkInsertionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(), 10000);
    QCOMPARE(finished.size(), 1); QVERIFY(!finished.last()[2].toBool());
    QVERIFY(!session->bookmarkInsertionPending() && !session->bookmarkInsertionAvailable());
    const auto recovered = work.path() + "/fresh bookmark recovery.odt";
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
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished);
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

    const auto recovered = work.path() + "/bookmark navigation recovered.odt";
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
  void lineBreakWorkflow() {
    open("mixed script formatting.odt");
    key(1029 | 0x2000); // Ctrl+End: controlled body insertion point.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.lineBreak");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QCOMPARE(action->uno, QStringLiteral(".uno:InsertLinebreak"));
    QCOMPARE(action->shortcut, QStringLiteral("Shift+Return"));
    QTRY_VERIFY(action->enabled && session->lineBreakAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/line-break workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/line-break-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    session->command(action->uno,
                     R"({"Kind":{"type":"short","value":1}})");
    QVERIFY(!session->dirty());
    QVERIFY(!session->insertLineBreak(session->documentEpoch() - 1));
    QVERIFY(!session->dirty());
    key(1026 | 0x1000); // Shift+Left: selection is outside bounded v1.
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->lineBreakAvailable());
    QVERIFY(!session->insertLineBreak(session->documentEpoch()));
    QVERIFY(!session->dirty());
    key(1027); // Collapse at the original end position.
    QTRY_VERIFY(!session->textSelectionValid() && session->lineBreakAvailable());
    const auto first = results.size();
    QVERIFY(session->insertLineBreak(session->documentEpoch()));
    QVERIFY(!session->insertLineBreak(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_line_break.py")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/line-break readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->lineBreakAvailable());
    QVERIFY(!session->insertLineBreak(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void lineBreakCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertLinebreak");
  }
  void nonBreakingSpaceNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/non-breaking-space-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/non-breaking-space source.odt";
    QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000); // Ctrl+End.
    QTRY_VERIFY_WITH_TIMEOUT(
        !context.isEmpty() && context.last()[2].toInt() == 10 &&
            QJsonDocument::fromJson(context.last()[1].toByteArray())
                    .object().value("content").toString() ==
                QStringLiteral("Beta 字体测试。"),
        10000);
    const auto before = context.last();
    const auto beforeObject = QJsonDocument::fromJson(before[1].toByteArray()).object();
    const auto commandResultCount = [&](const QString &uno) {
      int count = 0;
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result = QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName").toString() == uno) {
          ++count;
        }
      }
      return count;
    };
    const auto text = beforeObject.value("content").toString();
    const auto cursor = before[2].toInt();
    native.command(".uno:InsertNonBreakingSpace", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    native.command(".uno:InsertNonBreakingSpace",
                   R"({"Character":{"type":"string","value":" "}})", 992);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 2, 10000);
    native.insertAutomaticContent(".uno:InsertNonBreakingSpace", text, cursor,
                                  76, 993);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 3, 10000);
    native.insertAutomaticContent(".uno:InsertNonBreakingSpace", text + "stale",
                                  cursor, 77, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 4, 10000);
    native.insertAutomaticContent(".uno:InsertNonBreakingSpace", text,
                                  cursor + 1, 77, 995);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 5, 10000);
    const auto beforeContexts = context.size();
    native.insertAutomaticContent(".uno:InsertNonBreakingSpace", text, cursor,
                                  77, 996);
    QTRY_COMPARE_WITH_TIMEOUT(
        commandResultCount(".uno:InsertNonBreakingSpace"), 1, 10000);
    const auto insertionReceipt = [&] {
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result =
            QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName") == ".uno:InsertNonBreakingSpace")
          return result;
      }
      return QJsonObject();
    }();
    QCOMPARE(insertionReceipt.value("success"), QJsonValue(true));
    QCOMPARE(insertionReceipt.value("wasModified"), QJsonValue(true));
    QTRY_VERIFY_WITH_TIMEOUT(context.size() > beforeContexts, 10000);
    const auto after = context.last();
    const auto savePhase = [&](const QString &phase, quint64 request) {
      const auto path = work.path() + "/non-breaking-space-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("applied", 700);
    native.command(".uno:Undo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Undo") > 0, 10000);
    savePhase("undo", 701);
    native.command(".uno:Redo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Redo") > 0, 10000);
    savePhase("redo", 702);
    context.clear();
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                    .dir().filePath("readonly mixed script.odt"),
                90);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    const auto readonly = context.last();
    const auto readonlyObject =
        QJsonDocument::fromJson(readonly[1].toByteArray()).object();
    native.insertAutomaticContent(
        ".uno:InsertNonBreakingSpace",
        readonlyObject.value("content").toString(), readonly[2].toInt(), 90,
        997);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 6, 10000);
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void nonBreakingHyphenNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/non-breaking-hyphen-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/non-breaking-hyphen source.odt";
    QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000); // Ctrl+End.
    QTRY_VERIFY_WITH_TIMEOUT(
        !context.isEmpty() && context.last()[2].toInt() == 10 &&
            QJsonDocument::fromJson(context.last()[1].toByteArray())
                    .object().value("content").toString() ==
                QStringLiteral("Beta 字体测试。"),
        10000);
    const auto before = context.last();
    const auto beforeObject = QJsonDocument::fromJson(before[1].toByteArray()).object();
    const auto commandResultCount = [&](const QString &uno) {
      int count = 0;
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result = QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName").toString() == uno) {
          ++count;
        }
      }
      return count;
    };
    const auto text = beforeObject.value("content").toString();
    const auto cursor = before[2].toInt();
    native.command(".uno:InsertHardHyphen", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    native.command(".uno:InsertHardHyphen",
                   R"({"Character":{"type":"string","value":" "}})", 992);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 2, 10000);
    native.insertAutomaticContent(".uno:InsertHardHyphen", text, cursor,
                                  76, 993);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 3, 10000);
    native.insertAutomaticContent(".uno:InsertHardHyphen", text + "stale",
                                  cursor, 77, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 4, 10000);
    native.insertAutomaticContent(".uno:InsertHardHyphen", text,
                                  cursor + 1, 77, 995);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 5, 10000);
    const auto beforeContexts = context.size();
    native.insertAutomaticContent(".uno:InsertHardHyphen", text, cursor,
                                  77, 996);
    QTRY_COMPARE_WITH_TIMEOUT(
        commandResultCount(".uno:InsertHardHyphen"), 1, 10000);
    const auto insertionReceipt = [&] {
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result =
            QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName") == ".uno:InsertHardHyphen")
          return result;
      }
      return QJsonObject();
    }();
    QCOMPARE(insertionReceipt.value("success"), QJsonValue(true));
    QCOMPARE(insertionReceipt.value("wasModified"), QJsonValue(true));
    QTRY_VERIFY_WITH_TIMEOUT(context.size() > beforeContexts, 10000);
    const auto after = context.last();
    const auto savePhase = [&](const QString &phase, quint64 request) {
      const auto path = work.path() + "/non-breaking-hyphen-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("applied", 700);
    native.command(".uno:Undo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Undo") > 0, 10000);
    savePhase("undo", 701);
    native.command(".uno:Redo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Redo") > 0, 10000);
    savePhase("redo", 702);
    context.clear();
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                    .dir().filePath("readonly mixed script.odt"),
                90);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    const auto readonly = context.last();
    const auto readonlyObject =
        QJsonDocument::fromJson(readonly[1].toByteArray()).object();
    native.insertAutomaticContent(
        ".uno:InsertHardHyphen",
        readonlyObject.value("content").toString(), readonly[2].toInt(), 90,
        997);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 6, 10000);
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void softHyphenNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/soft-hyphen-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/soft-hyphen source.odt";
    QVERIFY(QFile::copy(fixture, source));
    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000); // Ctrl+End.
    QTRY_VERIFY_WITH_TIMEOUT(
        !context.isEmpty() && context.last()[2].toInt() == 10 &&
            QJsonDocument::fromJson(context.last()[1].toByteArray())
                    .object().value("content").toString() ==
                QStringLiteral("Beta 字体测试。"),
        10000);
    const auto before = context.last();
    const auto beforeObject = QJsonDocument::fromJson(before[1].toByteArray()).object();
    const auto commandResultCount = [&](const QString &uno) {
      int count = 0;
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result = QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName").toString() == uno) {
          ++count;
        }
      }
      return count;
    };
    const auto text = beforeObject.value("content").toString();
    const auto cursor = before[2].toInt();
    native.command(".uno:InsertSoftHyphen", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    native.command(".uno:InsertSoftHyphen",
                   R"({"Character":{"type":"string","value":" "}})", 992);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 2, 10000);
    native.insertAutomaticContent(".uno:InsertSoftHyphen", text, cursor,
                                  76, 993);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 3, 10000);
    native.insertAutomaticContent(".uno:InsertSoftHyphen", text + "stale",
                                  cursor, 77, 994);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 4, 10000);
    native.insertAutomaticContent(".uno:InsertSoftHyphen", text,
                                  cursor + 1, 77, 995);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 5, 10000);
    const auto beforeContexts = context.size();
    native.insertAutomaticContent(".uno:InsertSoftHyphen", text, cursor,
                                  77, 996);
    QTRY_COMPARE_WITH_TIMEOUT(
        commandResultCount(".uno:InsertSoftHyphen"), 1, 10000);
    const auto insertionReceipt = [&] {
      for (const auto &row : callbacks) {
        if (row[1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT) continue;
        const auto result =
            QJsonDocument::fromJson(row[2].toByteArray()).object();
        if (result.value("commandName") == ".uno:InsertSoftHyphen")
          return result;
      }
      return QJsonObject();
    }();
    QCOMPARE(insertionReceipt.value("success"), QJsonValue(true));
    QCOMPARE(insertionReceipt.value("wasModified"), QJsonValue(true));
    QTRY_VERIFY_WITH_TIMEOUT(context.size() > beforeContexts, 10000);
    const auto after = context.last();
    const auto savePhase = [&](const QString &phase, quint64 request) {
      const auto path = work.path() + "/soft-hyphen-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("applied", 700);
    native.command(".uno:Undo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Undo") > 0, 10000);
    savePhase("undo", 701);
    native.command(".uno:Redo", {}, 0);
    QTRY_VERIFY_WITH_TIMEOUT(commandResultCount(".uno:Redo") > 0, 10000);
    savePhase("redo", 702);
    context.clear();
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                    .dir().filePath("readonly mixed script.odt"),
                90);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    const auto readonly = context.last();
    const auto readonlyObject =
        QJsonDocument::fromJson(readonly[1].toByteArray()).object();
    native.insertAutomaticContent(
        ".uno:InsertSoftHyphen",
        readonlyObject.value("content").toString(), readonly[2].toInt(), 90,
        997);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 6, 10000);
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void nonBreakingSpaceWorkflow() {
    open("mixed script formatting.odt");
    key(1029 | 0x2000); // Ctrl+End: controlled body insertion point.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.nonBreakingSpace");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QCOMPARE(action->uno, QStringLiteral(".uno:InsertNonBreakingSpace"));
    QCOMPARE(action->shortcut, QStringLiteral("Ctrl+Shift+Space"));
    QTRY_VERIFY(action->enabled && session->nonBreakingSpaceAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/non-breaking-space workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path =
          work.path() + "/non-breaking-space-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    session->command(
        action->uno,
        R"({"Character":{"type":"string","value":" "}})");
    QVERIFY(!session->dirty());
    QVERIFY(!session->insertNonBreakingSpace(session->documentEpoch() - 1));
    QVERIFY(!session->dirty());
    key(1026 | 0x1000); // Shift+Left: replacement is outside bounded v1.
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->nonBreakingSpaceAvailable());
    QVERIFY(!session->insertNonBreakingSpace(session->documentEpoch()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(!session->textSelectionValid() &&
                session->nonBreakingSpaceAvailable());
    const auto first = results.size();
    QVERIFY(session->insertNonBreakingSpace(session->documentEpoch()));
    QVERIFY(!session->insertNonBreakingSpace(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    QCOMPARE(receipt.value("wasModified"), QJsonValue(true));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。\u00a0"));
    QCOMPARE(session->cursorPosition(), 11);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta 字体测试。"));
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。\u00a0"));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS
                                    "/verify_special_whitespace.py"),
                     QStringLiteral("non-breaking-space")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly =
        work.path() + "/non-breaking-space readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QVERIFY(!action->enabled && !session->nonBreakingSpaceAvailable());
    QVERIFY(!session->insertNonBreakingSpace(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void nonBreakingSpaceCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertNonBreakingSpace");
  }
  void nonBreakingHyphenWorkflow() {
    open("mixed script formatting.odt");
    key(1029 | 0x2000); // Ctrl+End: controlled body insertion point.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.nonBreakingHyphen");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QCOMPARE(action->uno, QStringLiteral(".uno:InsertHardHyphen"));
    QCOMPARE(action->shortcut, QStringLiteral("Ctrl+Shift+-"));
    QTRY_VERIFY(action->enabled && session->nonBreakingHyphenAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/non-breaking-hyphen workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path =
          work.path() + "/non-breaking-hyphen-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    session->command(
        action->uno,
        R"({"Character":{"type":"string","value":" "}})");
    QVERIFY(!session->dirty());
    QVERIFY(!session->insertNonBreakingHyphen(session->documentEpoch() - 1));
    QVERIFY(!session->dirty());
    key(1026 | 0x1000); // Shift+Left: replacement is outside bounded v1.
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->nonBreakingHyphenAvailable());
    QVERIFY(!session->insertNonBreakingHyphen(session->documentEpoch()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(!session->textSelectionValid() &&
                session->nonBreakingHyphenAvailable());
    const auto first = results.size();
    QVERIFY(session->insertNonBreakingHyphen(session->documentEpoch()));
    QVERIFY(!session->insertNonBreakingHyphen(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    QCOMPARE(receipt.value("wasModified"), QJsonValue(true));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。-"));
    QCOMPARE(session->cursorPosition(), 11);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta 字体测试。"));
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。-"));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS
                                    "/verify_special_whitespace.py"),
                     QStringLiteral("non-breaking-hyphen")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly =
        work.path() + "/non-breaking-hyphen readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QVERIFY(!action->enabled && !session->nonBreakingHyphenAvailable());
    QVERIFY(!session->insertNonBreakingHyphen(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void softHyphenWorkflow() {
    open("mixed script formatting.odt");
    key(1029 | 0x2000); // Ctrl+End: controlled body insertion point.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.softHyphen");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QCOMPARE(action->uno, QStringLiteral(".uno:InsertSoftHyphen"));
    QCOMPARE(action->shortcut, QStringLiteral("Ctrl+-"));
    QTRY_VERIFY(action->enabled && session->softHyphenAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/soft-hyphen workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path =
          work.path() + "/soft-hyphen-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    session->command(
        action->uno,
        R"({"Character":{"type":"string","value":" "}})");
    QVERIFY(!session->dirty());
    QVERIFY(!session->insertSoftHyphen(session->documentEpoch() - 1));
    QVERIFY(!session->dirty());
    key(1026 | 0x1000); // Shift+Left: replacement is outside bounded v1.
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->softHyphenAvailable());
    QVERIFY(!session->insertSoftHyphen(session->documentEpoch()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(!session->textSelectionValid() &&
                session->softHyphenAvailable());
    const auto first = results.size();
    QVERIFY(session->insertSoftHyphen(session->documentEpoch()));
    QVERIFY(!session->insertSoftHyphen(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    QCOMPARE(receipt.value("wasModified"), QJsonValue(true));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。-"));
    QCOMPARE(session->cursorPosition(), 11);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta 字体测试。"));
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Beta 字体测试。-"));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS
                                    "/verify_special_whitespace.py"),
                     QStringLiteral("soft-hyphen")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly =
        work.path() + "/soft-hyphen readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QVERIFY(!action->enabled && !session->softHyphenAvailable());
    QVERIFY(!session->insertSoftHyphen(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void nonBreakingHyphenCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertHardHyphen");
  }
  void softHyphenCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertSoftHyphen");
  }
  void columnBreakNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/column-break-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixtures = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = work.path() + "/column-break native source.odt";
    QVERIFY(QFile::copy(fixtures.filePath("mixed script formatting.odt"),
                        source));
    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000); // Ctrl+End.
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    const auto enabled = [&] {
      for (const auto &row : callbacks)
        if (row[1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
            row[2].toByteArray() == ".uno:InsertColumnBreak=enabled")
          return true;
      return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(enabled(), 10000);
    const auto current = [&] {
      const auto row = context.last();
      return qMakePair(QJsonDocument::fromJson(row[1].toByteArray())
                           .object().value("content").toString(),
                       row[2].toInt());
    };
    auto value = current();
    native.command(".uno:InsertColumnBreak", {}, 991);
    QTRY_COMPARE(unchanged.size(), 1);
    native.command(".uno:InsertColumnBreak",
                   R"({"Kind":{"type":"short","value":2}})", 992);
    QTRY_COMPARE(unchanged.size(), 2);
    native.insertAutomaticContent(".uno:InsertColumnBreak", value.first,
                                  value.second, 76, 993);
    QTRY_COMPARE(unchanged.size(), 3);
    native.insertAutomaticContent(".uno:InsertColumnBreak",
                                  value.first + "stale", value.second, 77,
                                  994);
    QTRY_COMPARE(unchanged.size(), 4);
    native.insertAutomaticContent(".uno:InsertColumnBreak", value.first,
                                  value.second + 1, 77, 995);
    QTRY_COMPARE(unchanged.size(), 5);
    context.clear();
    native.open(fixtures.filePath("readonly mixed script.odt"), 90);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(), 10000);
    value = current();
    native.insertAutomaticContent(".uno:InsertColumnBreak", value.first,
                                  value.second, 90, 996);
    QTRY_COMPARE(unchanged.size(), 6);
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void columnBreakWorkflow() {
    open("mixed script formatting.odt");
    key(1029 | 0x2000); // Ctrl+End: controlled body insertion point.
    const auto source = owned;
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.columnBreak");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QCOMPARE(action->uno, QStringLiteral(".uno:InsertColumnBreak"));
    QCOMPARE(action->shortcut, QStringLiteral("Ctrl+Shift+Return"));
    QTRY_VERIFY(action->enabled && session->columnBreakAvailable());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path() + "/column-break workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/column-break-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");

    session->command(action->uno,
                     R"({"Kind":{"type":"short","value":2}})");
    QVERIFY(!session->dirty());
    QVERIFY(!session->insertColumnBreak(session->documentEpoch() - 1));
    QVERIFY(!session->dirty());
    key(1026 | 0x1000); // Shift+Left: replacement is outside bounded v1.
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->columnBreakAvailable());
    QVERIFY(!session->insertColumnBreak(session->documentEpoch()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(!session->textSelectionValid() &&
                session->columnBreakAvailable());
    const auto first = results.size();
    QVERIFY(session->insertColumnBreak(session->documentEpoch()));
    QVERIFY(!session->insertColumnBreak(session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > first, 10000);
    const auto receipt =
        QJsonDocument::fromJson(results.last()[0].toByteArray()).object();
    QCOMPARE(receipt.value("commandName"), QJsonValue(action->uno));
    QCOMPARE(receipt.value("success"), QJsonValue(true));
    barrier();
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    savePhase("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    savePhase("reopened");
    QProcess oracle;
    QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_column_break.py")};
    args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), args);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/column-break readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    emit session->commandState(action->uno, "enabled");
    QVERIFY(!action->enabled && !session->columnBreakAvailable());
    QVERIFY(!session->insertColumnBreak(session->documentEpoch()));
    session->command(action->uno);
    barrier();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true);
    QCOMPARE(bytes(source), sourceBytes);
  }
  void columnBreakCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertColumnBreak");
  }
  void pageBreakWorkflow_data() {
    QTest::addColumn<QString>("position");
    for (const auto &p : {"end", "start", "middle"}) QTest::newRow(p) << QString(p);
  }
  void pageBreakWorkflow() {
    QFETCH(QString, position); open("mixed script formatting.odt");
    const auto source = owned;
    const auto bytes = [](const QString &path) { QFile f(path); if (!f.open(QIODevice::ReadOnly)) return QByteArray(); return f.readAll(); };
    const auto sourceBytes = bytes(source); QVERIFY(!sourceBytes.isEmpty());
    auto *action = commands->get("writer.pageBreak");
    QVERIFY(action && !action->checkable && !action->requiresValue);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved), results(session.get(), &lm::DocumentSession::commandResult);
    const auto target = work.path()+"/pagebreak-"+position+" 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000); QVERIFY(saved.last()[0].toBool());
    owned = target; key(position=="end"?1029|0x2000:1028|0x2000);
    if (position=="middle") for(int i=0;i<4;++i)key(1027);
    QTRY_VERIFY(action->enabled && session->pageBreakAvailable());
    if (position=="middle") QCOMPARE(session->cursorPosition(),4);
    const auto height = session->documentSize().height(); QVERIFY(height>0);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto n=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot=work.path()+"/pagebreak-"+position+"-"+phase+".odt";
      QVERIFY(QFile::copy(owned,snapshot)); snapshots.append(snapshot);
      const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if(!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(snapshot,evidence+"/"+QFileInfo(snapshot).fileName())); }
    };
    savePhase("baseline");
    // Frontend rejects unsupported arguments/old epoch before creating an edit intent.
    session->command(action->uno,R"({"Kind":{"type":"short","value":1}})");
    QVERIFY(!session->dirty()); QVERIFY(!session->insertPageBreak(session->documentEpoch()-1)); QVERIFY(!session->dirty());
    const auto epoch=session->documentEpoch(); const auto n=results.size();
    QVERIFY(session->insertPageBreak(epoch)); QVERIFY(!session->insertPageBreak(epoch));
    QTRY_VERIFY_WITH_TIMEOUT(results.size()>n,10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000); savePhase("applied");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->documentSize().height(),height,10000); savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000); savePhase("redo");
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!action->stateObserved && !action->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000); QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess checker; QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),position,source}; args.append(snapshots);
    checker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args); QVERIFY(checker.waitForFinished(10000));
    const auto errors=checker.readAllStandardError(); QVERIFY2(checker.exitCode()==0 && checker.exitStatus()==QProcess::NormalExit,errors.constData()); qInfo().noquote()<<checker.readAllStandardOutput();
    QCOMPARE(bytes(source),sourceBytes);
    // Native availability must not be trusted when Core sends malformed state.
    emit session->commandState(action->uno,"invalid"); QVERIFY(!action->stateObserved && !action->enabled && !commands->trigger(action->id));
    if(position=="end") {
      // Raw helper bypass paths are exercised by pageBreakNativeGuard,
      // using the existing public engine harness, not the session's thread-owned engine.
      const auto readonly=work.path()+"/readonly pagebreak.odt";
      QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0); const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier(); QVERIFY(session->readOnly());
      emit session->commandState(action->uno,"enabled"); QVERIFY(!action->enabled && !commands->trigger(action->id));
      QVERIFY(!session->insertPageBreak(session->documentEpoch())); QVERIFY(!session->dirty());
      QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly),roBytes);
      session->close(true); QCOMPARE(bytes(source),sourceBytes);
    }
  }
  void pageBreakCrashGuard() {
    // A fault must not leave a source lock that is reused by another data row.
    open("mixed script formatting.odt"); QTRY_VERIFY(session->pageBreakAvailable());
#ifdef Q_OS_UNIX
      const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
      auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
      QVERIFY(session->insertPageBreak(session->documentEpoch()));QVERIFY(session->dirty());QVERIFY(::kill(pid,SIGKILL)==0);
      QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),10000);
      QVERIFY(!session->pageBreakAvailable() && session->dirty());QSignalSpy protectedClose(session.get(),&lm::DocumentSession::protectedAction);session->close();QCOMPARE(protectedClose.size(),1);
#endif
    session->stop(true);
  }
  void pageBreakLateReceipt() {
    open("mixed script formatting.odt");key(1029|0x2000);QTRY_VERIFY(session->pageBreakAvailable());
#ifdef Q_OS_UNIX
    const auto height=session->documentSize().height();const auto epoch=session->documentEpoch();
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),protectedClose(session.get(),&lm::DocumentSession::protectedAction),saved(session.get(),&lm::DocumentSession::saved);
    QVERIFY(session->insertPageBreak(epoch));QVERIFY(!session->insertPageBreak(epoch));
    QTRY_VERIFY_WITH_TIMEOUT(session->error().contains("no native acknowledgement"),18000);
    QVERIFY(session->dirty() && session->dirtyStateUnknown() && !session->pageBreakAvailable());
    session->close();QCOMPARE(protectedClose.size(),1);QVERIFY(session->ready());
    QVERIFY(::kill(pid,SIGCONT)==0);QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(),10000);
    QTRY_VERIFY(!session->dirtyStateUnknown() && session->dirty() && session->error().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000);
    session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
#endif
  }
  void pageBreakNativeGuard() {
    auto config = lm::RuntimeConfig::discover(); config.profile = work.path()+"/pagebreak-native-profile";
    lm::LibreOfficeEngine native(config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened), callbacks(&native,&lm::LibreOfficeEngine::callback),
        context(&native,&lm::LibreOfficeEngine::textContext), unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),
        saved(&native,&lm::LibreOfficeEngine::saved), shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=work.path()+"/pagebreak native source.odt";
    QVERIFY(QFile::copy(fixture,source));
    native.open(source,77); QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000); QTRY_VERIFY(!context.isEmpty());
    // Do not rely on the fixture's saved caret when proving the native guard.
    // Move to the controlled editable-body location used by the real workflow.
    context.clear(); native.key(LOK_KEYEVENT_KEYINPUT,0,1029|0x2000);
    QTRY_VERIFY_WITH_TIMEOUT(!context.isEmpty(),10000);
    const auto enabled=[&] { for(const auto &c:callbacks) if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray()==".uno:InsertPagebreak=enabled") return true; return false; };
    const auto pageBreakStates=[&] { QStringList result; for (const auto &c : callbacks) if (c[1].toInt() == LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray().startsWith(".uno:InsertPagebreak=")) result.append(QString::fromUtf8(c[2].toByteArray())); return result.join(", "); };
    QTRY_VERIFY2(enabled(), qPrintable("Observed states: " + pageBreakStates()));
    const auto receipt=[&] { for(const auto &c:callbacks) if(c[1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT &&
        QJsonDocument::fromJson(c[2].toByteArray()).object().value("commandName")==".uno:InsertPagebreak") return true; return false; };
    native.command(".uno:InsertPagebreak",{},991); QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(),1,10000);
    QCOMPARE(unchanged.last()[1].toULongLong(),quint64(991)); QVERIFY(!receipt());
    native.insertPageBreak("stale text",0,77,992); QTRY_COMPARE(unchanged.size(),2);QVERIFY(unchanged.last()[2].toString().contains("cursor changed"));
    native.insertPageBreak("",0,76,993); QTRY_COMPARE(unchanged.size(),3);
    const auto after=work.path()+"/pagebreak native rejected.odt";
    native.save(after,700);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[2].toBool());
    QProcess oracle; oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"readonly",source,after,after,after,after,after});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=work.path()+"/pagebreak native readonly.odt";
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",after,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    native.open(readonly,90);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),2,20000);context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT,0,1029|0x2000); QTRY_VERIFY(!context.isEmpty());
    auto c=context.last(); const auto text=QJsonDocument::fromJson(c[1].toByteArray()).object().value("content").toString();
    native.insertPageBreak(text,c[2].toInt(),90,994); QTRY_COMPARE(unchanged.size(),4);
    QCOMPARE(unchanged.last()[1].toULongLong(),quint64(994)); QVERIFY(!receipt());
    const auto roAfter=work.path()+"/pagebreak readonly after.odt";
    native.save(roAfter,701);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[2].toBool());
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"readonly",source,roAfter,roAfter,roAfter,roAfter,roAfter});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty())
      for(const auto &path:{after,roAfter})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void fontCatalogueBounds() {
    QString error;
    const auto valid = R"({"commandName":".uno:CharFontName","FontNames":["Font.With.Dots","中文字体","Font.With.Dots"]})";
    QCOMPARE(lm::parseFontFamilies(valid, &error), (QStringList{"Font.With.Dots", "中文字体"}));
    QVERIFY(error.isEmpty());
    for (const auto &invalid : {QByteArray(), QByteArray("{}"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":[]})"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":["Good",5]})"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":["bad\nname"]})"),
          QByteArray(lm::MaximumFormattingCatalogueBytes + 1, ' ')}) {
      QVERIFY(lm::parseFontFamilies(invalid, &error).isEmpty());
      QVERIFY(!error.isEmpty());
    }
    QJsonArray many;
    for (int i=0; i<8193; ++i) many.append(QString::number(i));
    const auto oversized = QJsonDocument(QJsonObject{{"commandName", ".uno:CharFontName"}, {"FontNames", many}}).toJson();
    QVERIFY(lm::parseFontFamilies(oversized, &error).isEmpty());
    QVERIFY(!error.isEmpty());
  }
  void nativeFontCatalogue() {
    open();
    QVERIFY2(session->fontCatalogueError().isEmpty(), qPrintable(session->fontCatalogueError()));
    const auto fonts = session->fontFamilies();
    QVERIFY(fonts.contains("Liberation Serif") && fonts.contains("Liberation Sans") && fonts.contains("Liberation Mono"));
    QVERIFY(fonts.size() <= 8192);
    qInfo() << "native font catalogue" << fonts.size() << "families";
    auto *family = commands->get("writer.fontName");
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(!session->dirty());
    // Documents retain a requested family even when Core substitutes glyphs.
    // Catalogue membership must never replace the actual stored/native value.
    const auto missing = QString("LM Missing Test Font 20261012");
    QVERIFY(!fonts.contains(missing));
    QVERIFY(commands->setValue(family->id, missing)); barrier();
    QTRY_COMPARE(family->value, missing);
    QCOMPARE(session->fontFamilies(), fonts);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QVERIFY(session->fontFamilies().isEmpty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(session->fontFamilies().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->fontFamilies(), fonts);
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(!session->dirty());
  }
  void nativeParagraphStyleContract() {
    open("styles validation.odt");
    QVERIFY2(session->styleCatalogueError().isEmpty(), qPrintable(session->styleCatalogueError()));
    const auto styles = session->paragraphStyles();
    qInfo() << "native paragraph styles" << styles.size() << styles;
    for (const auto &quickStyle : QStringList{
             "Text body", "Title", "Subtitle", "Heading 1", "Heading 2",
             "Heading 3", "Quotations", "Preformatted Text",
             "Horizontal Line"})
      QVERIFY2(styles.contains(quickStyle), qPrintable(quickStyle));
    QTRY_VERIFY(states.contains(".uno:StyleApply"));
    const auto initial = states.value(".uno:StyleApply");
    qInfo() << "initial paragraph style" << initial;
    QVERIFY(!initial.isEmpty() && !session->dirty());
    key(1029 | 0x2000);
    QTRY_VERIFY(states.value(".uno:StyleApply") != initial);
    const auto other = states.value(".uno:StyleApply");
    qInfo() << "cursor paragraph style" << other;
    session->command(".uno:SelectAll"); barrier();
    qInfo() << "mixed paragraph style" << states.value(".uno:StyleApply");
    // A selection barrier does not flush async state callbacks. Wait for the
    // representative paragraph value; it is not an aggregate mixed flag.
    QTRY_COMPARE(states.value(".uno:StyleApply"), initial);
    qInfo() << "settled representative paragraph style" << states.value(".uno:StyleApply");
    // Official sfx.sdi accepts the internal style name and family. Writer's
    // docst.cxx resolves DisplayName before applying; do not invent an enum.
    session->command(".uno:StyleApply", R"({"Style":{"type":"string","value":"Heading 1"},"FamilyName":{"type":"string","value":"ParagraphStyles"}})"); barrier();
    QTRY_COMPARE(states.value(".uno:StyleApply"), QString("Heading 1"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    key(1028 | 0x2000);
    QTRY_COMPARE(states.value(".uno:StyleApply"), initial);
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(".uno:StyleApply"), other);
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:StyleApply"), QString("Heading 1"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(states.value(".uno:StyleApply"), QString("Heading 1"));
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(".uno:StyleApply"), QString("Heading 1"));
    QVERIFY(!session->dirty());
  }
  void nativeCharacterStyleContract() {
    open("styles validation.odt");
    QVERIFY2(session->characterStyleCatalogueError().isEmpty(),
             qPrintable(session->characterStyleCatalogueError()));
    const auto characterStyles = session->characterStyles();
    qInfo() << "native character styles" << characterStyles.size()
            << characterStyles;
    for (const auto &quickStyle : QStringList{
             "Standard", "Emphasis", "Strong Emphasis", "Citation",
             "Source Text"})
      QVERIFY2(characterStyles.contains(quickStyle), qPrintable(quickStyle));
    QVERIFY(characterStyles.size() <= 8192);
    auto *characterStyle = commands->get("writer.characterStyle");
    QVERIFY(characterStyle && characterStyle->requiresValue);
    QTRY_VERIFY(session->textContextValid());
    QVERIFY(!characterStyle->stateObserved && characterStyle->value.isEmpty());
    QTRY_VERIFY(states.contains(".uno:StyleApply"));
    const auto paragraphStyle = states.value(".uno:StyleApply");
    QVERIFY(!paragraphStyle.isEmpty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();

    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(session->characterStyleApplicationAvailable());
    QTRY_VERIFY(characterStyle->enabled);
    QVERIFY(commands->setValue("writer.characterStyle", "Strong Emphasis"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QCOMPARE(states.value(".uno:StyleApply"), paragraphStyle);
    QVERIFY(!characterStyle->stateObserved && characterStyle->value.isEmpty());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!commands->get("writer.bold")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_character_style.py"),
                  owned, QStringLiteral("Strong Emphasis")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();
    if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
        !evidence.isEmpty()) {
      QDir().mkpath(evidence);
      QVERIFY(QFile::copy(owned, evidence + "/character-style-applied.odt"));
    }
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    const auto reopenedCharacterStyles = session->characterStyles();
    QCOMPARE(QSet<QString>(reopenedCharacterStyles.begin(),
                           reopenedCharacterStyles.end()),
             QSet<QString>(characterStyles.begin(), characterStyles.end()));
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QVERIFY(!session->dirty());

    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!characterStyle->enabled);
    QVERIFY(!commands->setValue("writer.characterStyle", "Strong Emphasis"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->applyCharacterStyle("Strong Emphasis", epoch, generation));
    QVERIFY(!session->dirty());
    QVERIFY(!session->applyCharacterStyle(
        "Missing Character Style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());
  }
  void paragraphStyleUpdateWorkflow() {
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_update.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase,
                               const QString &mode) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot =
          work.path() + "/style-update-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(mode, snapshot);
    };

    open("style update validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    auto *update = commands->get("writer.updateParagraphStyle");
    QVERIFY(style && update && !update->requiresValue &&
            update->uno == ".uno:StyleUpdateByExample");
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(update->enabled && update->stateObserved &&
                update->value == "LMBodyA" &&
                session->paragraphStyleUpdateAvailable());
    verify("direct", owned);

    session->command(".uno:StyleUpdateByExample");
    QTRY_VERIFY(session->error().contains("typed API"));
    QTRY_VERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch - 1, generation));
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch, generation - 1));
    QVERIFY(!session->updateParagraphStyle("", epoch, generation));

    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleUpdateFinished);
    QVERIFY(commands->trigger(update->id));
    QVERIFY(session->paragraphStyleUpdatePending() &&
            !session->paragraphStyleUpdateAvailable() && !update->enabled);
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("applied", "updated");
    const auto applied = work.path() + "/style-update-applied.odt";

    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    key(1028 | 0x2000);
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    savePhase("undo", "direct");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    key(1028 | 0x2000);
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    savePhase("redo", "updated");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    verify("updated", applied);

    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(!session->paragraphStyleUpdateAvailable() &&
                !update->enabled);
    QVERIFY(!session->updateParagraphStyle(
        style->value, session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!update->enabled &&
                !session->paragraphStyleUpdateAvailable());
    QVERIFY(!session->updateParagraphStyle(
        "LMBodyA", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    const auto recovery = work.path() + "/style-update-recovery.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(update->enabled);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(commands->trigger(update->id));
    QVERIFY(session->paragraphStyleUpdatePending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleUpdatePending());
    const auto fresh = work.path() + "/style-update-fresh.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(update->enabled && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void paragraphStyleCreationWorkflow() {
    const QString styleName = QStringLiteral("LM New Style 中文");
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_creation.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = work.path() + "/style-create-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(phase, snapshot);
    };

    open("style update validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    auto *create = commands->get("writer.createParagraphStyle");
    auto *update = commands->get("writer.updateParagraphStyle");
    QVERIFY(style && create && update && !create->requiresValue &&
            create->uno == ".uno:StyleNewByExample");
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_VERIFY(create->enabled &&
                session->paragraphStyleCreationAvailable());
    QVERIFY(!session->paragraphStyles().contains(styleName));

    session->command(".uno:StyleNewByExample",
                     R"({"Param":{"type":"string","value":"unsafe"}})");
    QTRY_VERIFY(session->error().contains("typed API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->createParagraphStyle("", epoch, generation));
    QVERIFY(!session->createParagraphStyle(" padded ", epoch, generation));
    QVERIFY(!session->createParagraphStyle("LMBodyA", epoch, generation));
    QVERIFY(!session->createParagraphStyle(styleName, epoch - 1, generation));
    QVERIFY(!session->createParagraphStyle(styleName, epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleCreationFinished);
    QVERIFY(session->createParagraphStyle(styleName, epoch, generation));
    QVERIFY(session->paragraphStyleCreationPending() &&
            !session->paragraphStyleCreationAvailable() &&
            !create->enabled && !update->enabled);
    QVERIFY(!session->createParagraphStyle(styleName, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("created");

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    savePhase("undo");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QVERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(!session->dirty());
    QVERIFY(!session->createParagraphStyle(
        styleName, session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(!session->paragraphStyleCreationAvailable() &&
                !create->enabled);
    QVERIFY(!session->createParagraphStyle(
        "Mixed selection style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!create->enabled &&
                !session->paragraphStyleCreationAvailable());
    QVERIFY(!session->createParagraphStyle(
        "Readonly style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    const auto recovery = work.path() + "/style-create-recovery.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(create->enabled);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(session->createParagraphStyle(
        "Recovery style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->paragraphStyleCreationPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleCreationPending());
    const auto fresh = work.path() + "/style-create-fresh.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(create->enabled && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void paragraphStyleDeletionWorkflow() {
    const QString styleName = QStringLiteral("LMBodyB");
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_deletion.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = work.path() + "/style-delete-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(phase, snapshot);
    };

    open("style update validation.odt");
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(session->paragraphStyleCatalogueGeneration() > 0);
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    session->command(".uno:DeleteStyle",
                     R"({"Param":{"type":"string","value":"LMBodyB"}})");
    QTRY_VERIFY(session->error().contains("typed API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->paragraphStyleCatalogueGeneration();
    QVERIFY(!session->deleteParagraphStyle("", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle(" padded ", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle("MissingStyle", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle(styleName, generation - 1, epoch));
    QVERIFY(!session->deleteParagraphStyle(styleName, generation, epoch - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleDeletionFinished);
    QVERIFY(session->deleteParagraphStyle(styleName, generation, epoch));
    QVERIFY(session->paragraphStyleDeletionPending() &&
            !session->paragraphStyleDeletionAvailable() && session->dirty());
    QVERIFY(!session->deleteParagraphStyle(styleName, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_VERIFY(!session->paragraphStyles().contains(styleName));
    QVERIFY(session->paragraphStyleCatalogueGeneration() > generation);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(!session->paragraphStyles().contains(styleName));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->paragraphStyles().contains(styleName));
    QVERIFY(!session->dirty());
    verify("reopened", owned);

    // Built-in paragraph styles remain in the native catalogue. The typed
    // path reports Core's refusal and proves the speculative dirty guard was
    // removed without weakening deletion success checks.
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const auto builtinGeneration = session->paragraphStyleCatalogueGeneration();
    const auto before = finished.size();
    QVERIFY(session->deleteParagraphStyle("Title", builtinGeneration,
                                          session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("did not delete"));
    QVERIFY(session->paragraphStyles().contains("Title"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->paragraphStyleDeletionAvailable());
    QVERIFY(!session->deleteParagraphStyle(
        styleName, session->paragraphStyleCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    const auto recovery = work.path() + "/style-delete-recovery.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(session->deleteParagraphStyle(
        styleName, session->paragraphStyleCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(session->paragraphStyleDeletionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleDeletionPending());
    const auto fresh = work.path() + "/style-delete-fresh.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable() &&
                !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void nativeListContract() {
    open();
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    QVERIFY(!session->dirty());
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:DefaultBullet"); barrier();
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("true"));
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("true"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    for (const auto &kind : {QString("bullet"), QString("number"), QString("off")}) {
      if (kind == "number") {
        // Official optional On:boolean sets numbering explicitly; absence
        // toggles the native selection (Writer txtnum.cxx / svx.sdi).
        session->command(".uno:DefaultNumbering", R"({"On":{"type":"boolean","value":true}})"); barrier();
      } else if (kind == "off") {
        session->command(".uno:DefaultNumbering"); barrier();
      }
      QTRY_COMPARE(states.value(".uno:DefaultBullet"), kind == "bullet" ? QString("true") : QString("false"));
      QTRY_COMPARE(states.value(".uno:DefaultNumbering"), kind == "number" ? QString("true") : QString("false"));
      const auto count = saved.size();
      session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-list-" + kind + ".odt"));
      }
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code);
        QTRY_COMPARE(states.value(".uno:DefaultBullet"), kind == "bullet" ? QString("true") : QString("false"));
        QTRY_COMPARE(states.value(".uno:DefaultNumbering"), kind == "number" ? QString("true") : QString("false"));
      }
      QVERIFY(!session->dirty());
      session->command(".uno:SelectAll"); barrier();
    }
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    session->command(".uno:DefaultBullet"); barrier();
    QVERIFY(!session->dirty());
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
  }
  void nativeLineSpacingContract() {
    open();
    qInfo() << "initial line-spacing callbacks" << states.value(".uno:SpacePara1")
            << states.value(".uno:SpacePara15") << states.value(".uno:SpacePara2");
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:SpacePara15"); barrier();
    QTRY_COMPARE(states.value(".uno:SpacePara15"), QString("true"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:SpacePara1"), QString("true"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:SpacePara15"), QString("true"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    for (const auto &suffix : {QString("15"), QString("2"), QString("115"), QString("1")}) {
      if (suffix != "15") { session->command(".uno:SpacePara" + suffix); barrier(); }
      for (const auto &known : {QString("1"), QString("15"), QString("2")})
        QTRY_COMPARE(states.value(".uno:SpacePara" + known), suffix == known ? QString("true") : QString("false"));
      const auto count = saved.size();
      session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-spacing-" + suffix + ".odt"));
      }
      session->open(QUrl::fromLocalFile(owned));
      QVERIFY(states.isEmpty());
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code);
        for (const auto &known : {QString("1"), QString("15"), QString("2")})
          QTRY_COMPARE(states.value(".uno:SpacePara" + known), suffix == known ? QString("true") : QString("false"));
      }
      QVERIFY(!session->dirty());
      session->command(".uno:SelectAll"); barrier();
    }
    qInfo() << "SpacePara115 callback observed" << states.contains(".uno:SpacePara115");
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    session->command(".uno:SpacePara2"); barrier();
    QVERIFY(!session->dirty());
  }
  void lineSpacingRegistryWorkflow() {
    open();
    const QStringList ids{"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"};
    for (const auto &id : ids) {
      auto *command = commands->get(id);
      QVERIFY(command && command->checkable && !command->requiresValue);
      if (!command->stateObserved) {
        QVERIFY(!command->enabled && !commands->trigger(id));
      }
    }
    // Explicit user navigation, not a hidden production bootstrap operation.
    key(1029 | 0x2000); key(1028 | 0x2000);
    for (const auto &id : ids) QTRY_VERIFY(commands->get(id)->enabled);
    QTRY_VERIFY(commands->get(ids[0])->checked);
    QVERIFY(commands->trigger(ids[1])); barrier();
    QTRY_VERIFY(commands->get(ids[1])->checked);
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[2])); barrier();
    QTRY_VERIFY(commands->get(ids[2])->checked);
    session->command(".uno:SelectAll"); barrier();
    for (const auto &id : ids) QTRY_VERIFY(!commands->get(id)->checked);
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(commands->trigger(ids[0])); barrier();
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(commands->get(ids[0])->checked && !commands->get(ids[1])->checked && !commands->get(ids[2])->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(commands->get(ids[1])->checked);
    key(1029 | 0x2000); QTRY_VERIFY(commands->get(ids[2])->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(commands->get(ids[0])->checked);
    }
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(commands->get(ids[0])->checked);
    }
    QVERIFY(!session->dirty());
    // Injected malformed state is a deterministic failure-boundary check;
    // earlier values and save/reopen assertions came from actual Core.
    emit session->commandState(".uno:SpacePara15", "invalid");
    QVERIFY(!commands->get(ids[1])->stateObserved && !commands->get(ids[1])->enabled);
    QVERIFY(!commands->trigger(ids[1]));
    session->close(true);
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
  }
  void escapementWorkflow() {
    open("reset validation.odt");
    auto *super=commands->get("writer.superscript"), *sub=commands->get("writer.subscript");
    QVERIFY(super && sub && super->checkable && sub->checkable && !super->requiresValue && !sub->requiresValue);
    const auto check=[&](bool raised,bool lowered) {
      QTRY_VERIFY(super->stateObserved && sub->stateObserved && super->enabled && sub->enabled);
      QTRY_COMPARE(super->checked,raised); QTRY_COMPARE(sub->checked,lowered);
    };
    check(false,false); QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase=[&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty()); verifyResetSave("escapement-"+phase);
      const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if(!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/native-escapement-"+phase+".odt")); }
    };
    for(const auto &phase:{QString("super"),QString("sub"),QString("undo"),QString("redo"),QString("off"),QString("clear")}) {
      if(phase=="clear") { QVERIFY(commands->trigger(super->id)); barrier(); check(true,false); }
      const auto id=phase=="super"?super->id:phase=="undo"?QString("edit.undo"):phase=="redo"?QString("edit.redo"):phase=="clear"?QString("writer.clearDirectFormatting"):sub->id;
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      check(phase=="super" || phase=="undo",phase=="sub" || phase=="redo");
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase(phase);
    }
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!super->stateObserved && !sub->stateObserved && !super->enabled && !sub->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); check(false,false); QVERIFY(!session->dirty());
    key(1028|0x2000); key(1027); QVERIFY(commands->trigger(super->id)); barrier(); check(true,false); savePhase("collapsed-super");
    key(1029|0x2000); check(false,false); QVERIFY(commands->trigger("edit.selectAll")); barrier(); check(false,false);
    QVERIFY(commands->trigger(sub->id)); barrier(); check(false,true); savePhase("mixed-sub");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier(); check(false,false); savePhase("mixed-undo");
    for(auto *c:{super,sub}) { emit session->commandState(c->uno,"invalid"); QVERIFY(!c->stateObserved && !c->checked && !c->enabled && !commands->trigger(c->id)); }
    session->close(true); QVERIFY(super->value.isEmpty() && sub->value.isEmpty());
    open("readonly reset.odt"); QVERIFY(session->readOnly());
    for(const auto &id:{QString("writer.superscript"),QString("writer.subscript")}) {
      auto *c=commands->get(id); QVERIFY(!c->enabled && !commands->trigger(id));
      emit session->commandState(c->uno,"true"); QVERIFY(!c->enabled && !commands->trigger(id));
    }
    QVERIFY(!session->dirty());
  }
  void strikeoutWorkflow() {
    open("reset validation.odt");
    auto *strike = commands->get("writer.strikeout");
    QVERIFY(strike && strike->checkable && !strike->requiresValue);
    QCOMPARE(strike->label, QString("Strikethrough"));
    QTRY_VERIFY(strike->stateObserved && strike->enabled && !strike->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count+1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("strike-"+phase);
      const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/native-strike-"+phase+".odt")); }
    };
    for(const auto &phase:{QString("on"),QString("undo"),QString("redo"),QString("off")}) {
      const auto id=phase=="undo"?QString("edit.undo"):phase=="redo"?QString("edit.redo"):strike->id;
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(strike->checked,phase=="on" || phase=="redo");
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase(phase);
    }
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!strike->enabled && !strike->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier();
    QTRY_VERIFY(strike->enabled && !strike->checked); QVERIFY(!session->dirty());
    key(1028|0x2000); key(1027); // caret inside Alpha, not a selection
    QVERIFY(commands->trigger(strike->id)); barrier(); QTRY_VERIFY(strike->checked);
    savePhase("collapsed");
    key(1029|0x2000); QTRY_VERIFY(!strike->checked); // unformatted Beta
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official IsActivePayload reports false for this mixed range, not a
    // fabricated uniform assertion or a synthetic checked state.
    QTRY_VERIFY(strike->stateObserved && strike->enabled && !strike->checked);
    QVERIFY(commands->trigger(strike->id)); barrier(); QTRY_VERIFY(strike->checked);
    savePhase("mixed-on");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier(); QTRY_VERIFY(!strike->checked);
    savePhase("mixed-undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(strike->checked);
    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier(); QTRY_VERIFY(!strike->checked);
    savePhase("clear");
    emit session->commandState(".uno:Strikeout","invalid");
    QVERIFY(!strike->stateObserved && !strike->enabled && !strike->checked && !commands->trigger(strike->id));
    session->close(true); QVERIFY(!strike->enabled && !strike->stateObserved && strike->value.isEmpty());
    open("readonly reset.odt"); strike=commands->get("writer.strikeout");
    QVERIFY(session->readOnly() && !strike->enabled && !commands->trigger(strike->id));
    emit session->commandState(".uno:Strikeout","true");
    QVERIFY(!strike->enabled && !commands->trigger(strike->id)); QVERIFY(!session->dirty());
  }
  void shadowAndOutlineFontWorkflow() {
    open("reset validation.odt");
    auto *shadow = commands->get("writer.shadow");
    auto *outline = commands->get("writer.outlineFont");
    QVERIFY(shadow && shadow->checkable && !shadow->requiresValue);
    QVERIFY(outline && outline->checkable && !outline->requiresValue);
    QCOMPARE(shadow->uno, QString(".uno:Shadowed"));
    QCOMPARE(outline->uno, QString(".uno:OutlineFont"));
    QCOMPARE(shadow->label, QString("Shadow"));
    QCOMPARE(outline->label, QString("Outline Font Effect"));
    QVERIFY(shadow->shortcut.isEmpty() && outline->shortcut.isEmpty());
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    for (const auto &uno : {QString(".uno:Shadowed"), QString(".uno:OutlineFont")}) {
      session->command(uno, R"({"Value":{"type":"boolean","value":true}})");
      QVERIFY(!session->error().isEmpty());
      QVERIFY(!session->dirty());
    }

    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave(phase);
      const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QFile::remove(evidence + "/native-" + phase + ".odt");
        QVERIFY(QFile::copy(owned, evidence + "/native-" + phase + ".odt"));
      }
    };

    for (const auto &phase : {QString("on"), QString("undo"), QString("redo"), QString("off")}) {
      const auto id = phase == "undo" ? QString("edit.undo")
                    : phase == "redo" ? QString("edit.redo") : shadow->id;
      QTRY_VERIFY(commands->get(id)->enabled);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(shadow->checked, phase == "on" || phase == "redo");
      QVERIFY(!outline->checked);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      savePhase("shadow-" + phase);
    }

    for (const auto &phase : {QString("on"), QString("undo"), QString("redo"), QString("off")}) {
      const auto id = phase == "undo" ? QString("edit.undo")
                    : phase == "redo" ? QString("edit.redo") : outline->id;
      QTRY_VERIFY(commands->get(id)->enabled);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(outline->checked, phase == "on" || phase == "redo");
      QVERIFY(!shadow->checked);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      savePhase("outline-" + phase);
    }

    QVERIFY(commands->trigger(shadow->id)); barrier();
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);

    QSignalSpy prepared(session.get(), &lm::DocumentSession::characterFormatPrepared);
    QTRY_VERIFY(session->characterFormatAvailable());
    QVERIFY(session->requestCharacterFormat(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
    const auto dialogValues = prepared.last()[3].toMap();
    QVERIFY(dialogValues.value("shadow").toBool());
    QVERIFY(dialogValues.value("outline").toBool());

    savePhase("shadow-outline-both");
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!shadow->enabled && !shadow->stateObserved);
    QVERIFY(!outline->enabled && !outline->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(shadow->enabled && shadow->checked);
    QTRY_VERIFY(outline->enabled && outline->checked);
    QVERIFY(!session->dirty());

    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-clear");

    key(1028 | 0x2000); key(1027); // collapsed caret inside Alpha
    QVERIFY(commands->trigger(shadow->id)); barrier();
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    savePhase("shadow-outline-collapsed");

    key(1029 | 0x2000); // unformatted Beta
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official IsActivePayload reports false for mixed ranges.
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);
    QVERIFY(commands->trigger(shadow->id)); barrier();
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    savePhase("shadow-outline-mixed-on");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-mixed-undo");

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-clear");

    emit session->commandState(".uno:Shadowed", "invalid");
    emit session->commandState(".uno:OutlineFont", "disabled");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked && !commands->trigger(shadow->id));
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked && !commands->trigger(outline->id));
    session->close(true);
    QVERIFY(!shadow->enabled && !shadow->stateObserved && shadow->value.isEmpty());
    QVERIFY(!outline->enabled && !outline->stateObserved && outline->value.isEmpty());

    open("readonly reset.odt");
    QFile roFile(owned);
    QVERIFY(roFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = roFile.readAll();
    roFile.close();
    shadow = commands->get("writer.shadow");
    outline = commands->get("writer.outlineFont");
    QVERIFY(session->readOnly());
    for (auto *cmd : {shadow, outline}) {
      QVERIFY(!cmd->enabled && !commands->trigger(cmd->id));
      emit session->commandState(cmd->uno, "true");
      QVERIFY(!cmd->enabled && !commands->trigger(cmd->id));
    }
    QVERIFY(!session->dirty());
    QVERIFY(roFile.open(QIODevice::ReadOnly));
    QCOMPARE(roFile.readAll(), readonlyBytes);
  }
  void clearDirectFormattingWorkflow() {
    open("reset validation.odt");
    auto *reset = commands->get("writer.clearDirectFormatting");
    QVERIFY(reset && !reset->checkable && !reset->requiresValue);
    QCOMPARE(reset->shortcut, QString("Ctrl+M"));
    QTRY_VERIFY(reset->stateObserved && reset->enabled);
    QVERIFY(!session->dirty());
    key(1029 | 0x2000); key(1028 | 0x2000);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Arrange the controlled selection with the previously verified typed
    // native contract. Inherited-style initial family state remains PARKED;
    // this test does not claim the font selector bootstraps that state.
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})"); barrier();
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QVERIFY(commands->setValue("writer.fontSize", "18.5")); barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold" )->enabled);
    QVERIFY(commands->trigger("writer.bold")); barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    for (const auto *id : {"writer.italic", "writer.underline"}) {
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      QTRY_VERIFY(commands->get(id)->checked);
    }
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled);
    QVERIFY(commands->trigger("writer.strikeout")); barrier();
    QTRY_VERIFY(commands->get("writer.strikeout")->checked);
    QTRY_VERIFY(commands->get("writer.alignCenter" )->enabled);
    QVERIFY(commands->trigger("writer.alignCenter")); barrier();
    QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("writer.bullets")->enabled);
    QVERIFY(commands->trigger("writer.bullets")); barrier();
    QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentIncrease")->enabled);
    QVERIFY(commands->trigger("writer.indentIncrease")); barrier();
    QTRY_VERIFY(commands->get("writer.indentDecrease")->enabled);
    QTRY_VERIFY(commands->get("writer.lineSpacing15" )->enabled);
    QVERIFY(commands->trigger("writer.lineSpacing15")); barrier();
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    const auto appliedCopy = work.path() + "/BIU applied 中文.odt";
    for (const auto &phase : {QString("direct"), QString("reset"), QString("undo"), QString("redo")}) {
      if (phase != "direct") {
        const auto id = phase == "reset" ? reset->id : phase == "undo" ? QString("edit.undo") : QString("edit.redo");
        QTRY_VERIFY(commands->get(id)->enabled);
        QVERIFY(commands->trigger(id)); barrier();
      }
      const bool direct = phase == "direct" || phase == "undo";
      QTRY_COMPARE(commands->get("writer.fontSize")->value, direct ? QString("18.5") : QString());
      QTRY_COMPARE(commands->get("writer.fontName")->value, direct ? QString("Liberation Mono") : QString("Liberation Serif"));
      QTRY_COMPARE(commands->get("writer.bold")->checked, direct);
      QTRY_COMPARE(commands->get("writer.italic")->checked, direct);
      QTRY_COMPARE(commands->get("writer.underline")->checked, direct);
      QTRY_COMPARE(commands->get("writer.strikeout")->checked, direct);
      QTRY_COMPARE(commands->get("writer.alignCenter")->checked, direct);
      QTRY_COMPARE(commands->get("writer.lineSpacing15")->checked, direct);
      // Pinned Core clears direct character/paragraph attributes but keeps
      // the existing list identity and level. Do not assume list removal.
      QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("combined-" + phase);
      if (phase == "direct") QVERIFY(QFile::copy(owned, appliedCopy));
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-reset-" + phase + ".odt"));
      }
    }
    session->open(QUrl::fromLocalFile(appliedCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); key(1028 | 0x2000); key(1027);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    for (const auto *id : {"writer.bold", "writer.italic", "writer.underline"})
      QTRY_VERIFY(commands->get(id)->checked && commands->get(id)->enabled);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!reset->enabled && !reset->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (const auto &position : {qMakePair(1028 | 0x2000, QString("12")), qMakePair(1029 | 0x2000, QString("18"))}) {
      key(position.first);
      QTRY_COMPARE(commands->get("writer.fontSize")->value, position.second);
      QTRY_VERIFY(reset->enabled && commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
      QTRY_VERIFY(commands->get("writer.alignLeft")->checked && commands->get("writer.lineSpacing1")->checked);
    }
    QVERIFY(!session->dirty());
    // A real collapsed caret inside the first word must reset that word only,
    // retain surrounding direct formatting and restore it through Undo/Redo.
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})"); barrier();
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QVERIFY(commands->setValue("writer.fontSize", "18.5")); barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold")->enabled && !commands->get("writer.bold")->checked);
    QVERIFY(commands->trigger("writer.bold")); barrier(); QTRY_VERIFY(commands->get("writer.bold")->checked);
    key(1028 | 0x2000); key(1027); // Ctrl+Home then Right: inside Alpha, no selection
    for (const auto &phase : {QString("reset"), QString("undo"), QString("redo")}) {
      const auto id = phase == "reset" ? reset->id : phase == "undo" ? QString("edit.undo") : QString("edit.redo");
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      const bool direct = phase == "undo";
      QTRY_COMPARE(commands->get("writer.fontSize")->value, direct ? QString("18.5") : QString("12"));
      QTRY_COMPARE(commands->get("writer.fontName")->value, direct ? QString("Liberation Mono") : QString("Liberation Serif"));
      QTRY_COMPARE(commands->get("writer.bold")->checked, direct);
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("collapsed-" + phase);
      if (!evidence.isEmpty()) QVERIFY(QFile::copy(owned, evidence + "/native-reset-collapsed-" + phase + ".odt"));
    }
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    key(1028 | 0x2000); key(1027); QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    key(1029 | 0x2000); QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    // Invalid/disabled availability must block both UI and the registered
    // shortcut; swallowing it prevents raw-key fallback to a second dispatch.
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    for (const auto &payload : {QString("invalid"), QString("disabled")}) {
      emit session->commandState(".uno:ResetAttributes", payload);
      QVERIFY(!reset->enabled && !commands->trigger(reset->id));
      QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_M, Qt::ControlModifier);
      QVERIFY(commands->dispatchKey(&shortcut));
      QCOMPARE(triggered.size(), 0); QVERIFY(!session->dirty());
    }
    session->close(true);
    QVERIFY(!reset->enabled && !reset->stateObserved && reset->value.isEmpty());
    open("readonly reset.odt"); reset = commands->get("writer.clearDirectFormatting");
    QTRY_COMPARE(states.value(".uno:ResetAttributes"), QString("disabled"));
    QVERIFY(session->readOnly() && !reset->enabled && !commands->trigger(reset->id));
    emit session->commandState(".uno:ResetAttributes", "enabled"); // stale writable callback fault injection
    QVERIFY(!reset->enabled && !commands->trigger(reset->id));
    QSignalSpy readonlyTriggered(commands.get(), &lm::CommandRegistry::triggered);
    QKeyEvent readonlyShortcut(QEvent::KeyPress, Qt::Key_M, Qt::ControlModifier);
    QVERIFY(commands->dispatchKey(&readonlyShortcut));
    QCOMPARE(readonlyTriggered.size(), 0); QVERIFY(!session->dirty());
  }
  void clearDirectFormattingNativeNoOp() {
    open("styles validation.odt");
    auto *reset = commands->get("writer.clearDirectFormatting");
    QTRY_VERIFY(reset->enabled);
    QTRY_COMPARE(states.value(".uno:ModifiedStatus"), QString("false"));
    QTRY_COMPARE(states.value(".uno:Undo"), QString("disabled"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    // No hidden selection change: first call is at the initial collapsed caret.
    // Native Core reports modified even with no undo item. Preserve that signal
    // rather than clearing dirty based on our assumption that nothing changed.
    for (const bool select : {false, true}) {
      if (select) { QVERIFY(commands->trigger("edit.selectAll")); barrier(); }
      QVERIFY(commands->trigger(reset->id)); barrier();
      QTRY_COMPARE(states.value(".uno:ModifiedStatus"), QString("true"));
      QTRY_COMPARE(states.value(".uno:Undo"), QString("disabled"));
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QSignalSpy protectedClose(session.get(), &lm::DocumentSession::protectedAction);
      session->close();
      QCOMPARE(protectedClose.size(), 1);
      QVERIFY(session->ready() && session->dirty());
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("no-op");
    }
  }
  void paragraphAlignmentWorkflow() {
    open("alignment validation.odt");
    const QStringList unos{".uno:LeftPara", ".uno:CenterPara", ".uno:RightPara", ".uno:JustifyPara"};
    const QStringList ids{"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"};
    const auto check = [&](int active) {
      for (int i = 0; i < unos.size(); ++i) {
        QTRY_COMPARE(states.value(unos[i]), i == active ? QString("true") : QString("false"));
        QTRY_VERIFY(commands->get(ids[i])->stateObserved && commands->get(ids[i])->enabled);
        QCOMPARE(commands->get(ids[i])->checked, i == active);
      }
    };
    check(0); QVERIFY(!session->dirty());
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[1])); barrier(); check(1);
    key(1028 | 0x2000); check(0);
    session->command(".uno:SelectAll"); barrier(); check(-1);
    QVERIFY(commands->trigger(ids[3])); barrier(); check(3);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); check(-1);
    key(1028 | 0x2000); check(0); key(1029 | 0x2000); check(1);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); check(3);
    session->command(".uno:SelectAll"); barrier();
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    for (const int index : {3, 1, 2, 0}) {
      session->command(".uno:SelectAll"); barrier();
      QVERIFY(commands->trigger(ids[index])); barrier(); check(index);
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + QString("/native-alignment-%1.odt").arg(index)));
      }
      session->open(QUrl::fromLocalFile(owned));
      for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier(); check(index);
      for (const int code : {1028 | 0x2000, 1029 | 0x2000}) { key(code); check(index); }
      QVERIFY(!session->dirty());
    }
    // Malformed native state and stale callbacks cannot invent availability.
    emit session->commandState(unos[3], "invalid");
    QVERIFY(!commands->get(ids[3])->enabled && !commands->get(ids[3])->stateObserved && !commands->get(ids[3])->checked);
    QVERIFY(!commands->trigger(ids[3]));
    session->close(true);
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    open("readonly formatting.odt"); QVERIFY(session->readOnly());
    for (int i = 0; i < unos.size(); ++i) {
      emit session->commandState(unos[i], "true"); // fault injection, not real readonly state
      QVERIFY(!commands->get(ids[i])->enabled && !commands->trigger(ids[i]));
    }
    QVERIFY(!session->dirty());
  }
  void paragraphDirectionWorkflow() {
    open("alignment validation.odt");
    const QStringList unos{".uno:ParaLeftToRight",
                           ".uno:ParaRightToLeft"};
    const QStringList ids{"writer.directionLtr", "writer.directionRtl"};
    const auto check = [&](int active) {
      for (int i = 0; i < ids.size(); ++i) {
        QTRY_COMPARE(states.value(unos[i]),
                     i == active ? QString("true") : QString("false"));
        auto *action = commands->get(ids[i]);
        QVERIFY(action && action->stateObserved && action->enabled &&
                action->checkable && !action->requiresValue);
        QCOMPARE(action->checked, i == active);
      }
    };
    check(0);
    QVERIFY(!session->dirty());

    // The official SfxBoolItem commands are argument-free. Refuse an
    // invented payload before it can reserve dirty state or reach Core.
    session->command(unos[1], R"({"Direction":{"type":"string","value":"rtl"}})");
    QVERIFY(session->error().contains("does not accept"));
    QVERIFY(!session->dirty());

    QVERIFY(commands->trigger(ids[1]));
    barrier();
    check(1);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    check(1);
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    QMap<QString, QString> snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = work.path() + "/native-direction-" + phase + ".odt";
      QFile::remove(snapshot);
      QVERIFY(QFile::copy(owned, snapshot));
      snapshots.insert(phase, snapshot);
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        const auto target = evidence + "/native-direction-" + phase + ".odt";
        QFile::remove(target);
        QVERIFY(QFile::copy(owned, target));
      }
    };
    savePhase("rtl");
    QVERIFY(commands->trigger(ids[0]));
    barrier();
    check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    savePhase("ltr");
    session->open(QUrl::fromLocalFile(owned));
    for (const auto &id : ids) {
      QVERIFY(!commands->get(id)->enabled &&
              !commands->get(id)->stateObserved);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    check(0);
    QVERIFY(!session->dirty());
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_direction.py"),
         snapshots.value("rtl"), snapshots.value("ltr")});
    QVERIFY(oracle.waitForFinished(10000));
    QCOMPARE(oracle.exitStatus(), QProcess::NormalExit);
    QCOMPARE(oracle.exitCode(), 0);

    // Make only the first paragraph RTL. Public LOK does not publish a new
    // direction state for the following mixed selection, so the UI must
    // invalidate both endpoint states instead of presenting a false check.
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[1]));
    barrier();
    check(1);
    key(1028 | 0x2000);
    check(0);
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(session->textSelectionValid());
    for (const auto &id : ids) {
      auto *action = commands->get(id);
      QVERIFY(action->stateObserved && action->indeterminate &&
              !action->enabled && !action->checked &&
              !commands->trigger(id));
    }
    QSignalSpy mixedTriggered(commands.get(), &lm::CommandRegistry::triggered);
    QKeyEvent mixedRtlShortcut(QEvent::KeyPress, Qt::Key_D,
                               Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(commands->dispatchKey(&mixedRtlShortcut));
    QCOMPARE(mixedTriggered.size(), 0);

    session->close(true);
    for (const auto &id : ids) {
      QVERIFY(!commands->get(id)->enabled &&
              !commands->get(id)->stateObserved &&
              !commands->get(id)->checked);
    }
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (int i = 0; i < ids.size(); ++i) {
      emit session->commandState(unos[i], "true");
      QVERIFY(!commands->get(ids[i])->enabled &&
              !commands->trigger(ids[i]));
    }
    QKeyEvent rtlShortcut(QEvent::KeyPress, Qt::Key_D,
                          Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(commands->dispatchKey(&rtlShortcut));
    QVERIFY(!session->dirty());
  }
  void listIndentRegistryWorkflow() {
    open();
    auto *increase = commands->get("writer.indentIncrease");
    auto *decrease = commands->get("writer.indentDecrease");
    QVERIFY(increase && decrease && !increase->checkable && !decrease->checkable);
    key(1029 | 0x2000); key(1028 | 0x2000);
    QTRY_VERIFY(increase->stateObserved && decrease->stateObserved);
    QVERIFY(!increase->enabled && !decrease->enabled);
    QSignalSpy blocked(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(increase->id) && !commands->trigger(decrease->id));
    QCOMPARE(blocked.size(), 0); QVERIFY(!session->dirty());
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    // The same official identities change list level, not paragraph margin.
    for (const auto &kind : {QString("bullet"), QString("number")}) {
      open(); increase = commands->get("writer.indentIncrease"); decrease = commands->get("writer.indentDecrease");
      QVERIFY(commands->trigger("edit.selectAll")); barrier();
      auto *list = commands->get(kind == "bullet" ? "writer.bullets" : "writer.numbering");
      QTRY_VERIFY(list->enabled); QVERIFY(commands->trigger(list->id)); barrier();
      QTRY_VERIFY(list->checked && increase->enabled && !decrease->enabled);
      QVERIFY(!commands->trigger(decrease->id));
      QVERIFY(commands->trigger(increase->id)); barrier(); QTRY_VERIFY(decrease->enabled);
      QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier(); QTRY_VERIFY(!decrease->enabled);
      QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier(); QTRY_VERIFY(decrease->enabled);
      QSignalSpy listSaved(session.get(), &lm::DocumentSession::saved);
      QVERIFY(commands->trigger("file.save")); QTRY_VERIFY_WITH_TIMEOUT(!listSaved.isEmpty(), 10000);
      QVERIFY(listSaved.last()[0].toBool() && !session->dirty()); if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-indent-" + kind + "-level2.odt"));
      }
      session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code); QTRY_VERIFY(list->checked && increase->enabled && decrease->enabled);
      }
      QVERIFY(!session->dirty());
      if (kind == "number") {
        QVERIFY(commands->trigger("edit.selectAll")); barrier();
        for (int level = 2; level <= 9; ++level) {
          QTRY_VERIFY(increase->enabled); QVERIFY(commands->trigger(increase->id)); barrier();
        }
        QTRY_VERIFY(!increase->enabled && decrease->enabled);
        QVERIFY(!commands->trigger(increase->id));
        const auto maxSaved = listSaved.size();
        QVERIFY(commands->trigger("file.save")); QTRY_COMPARE_WITH_TIMEOUT(listSaved.size(), maxSaved + 1, 10000);
        QVERIFY(listSaved.last()[0].toBool() && !session->dirty());
        if (!evidence.isEmpty()) QVERIFY(QFile::copy(owned, evidence + "/native-indent-number-max.odt"));
        session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
        for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
          key(code); QTRY_VERIFY(list->checked && !increase->enabled && decrease->enabled);
        }
        QVERIFY(!session->dirty());
        QVERIFY(commands->trigger(decrease->id)); barrier(); QTRY_VERIFY(increase->enabled);
      }
    }
    emit session->commandState(".uno:IncrementIndent", "invalid");
    QVERIFY(!increase->stateObserved && !increase->enabled);
    session->close(true);
    QVERIFY(!increase->stateObserved && !decrease->stateObserved && !increase->enabled && !decrease->enabled);
    open("readonly list.odt"); QVERIFY(session->readOnly());
    // Disabled readonly slots have an empty native Any; IsActivePayload
    // serializes its default false even though the document contains a list.
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
    QVERIFY(!commands->get("writer.bullets")->checked);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
    // Fault injection, not a claim about real readonly checked state. An old
    // writable callback must not bypass this actual document's readonly guard.
    emit session->commandState(".uno:DefaultBullet", "true");
    emit session->commandState(".uno:IncrementIndent", "enabled");
    emit session->commandState(".uno:DecrementIndent", "enabled");
    QVERIFY(commands->get("writer.bullets")->checked);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(session->readOnly() && !session->dirty());
  }
  void paragraphSpacingRegistryWorkflow() {
    open();
    auto *increase = commands->get("writer.paragraphSpacingIncrease");
    auto *decrease = commands->get("writer.paragraphSpacingDecrease");
    QVERIFY(increase && decrease && !increase->checkable && !decrease->checkable);
    key(1029 | 0x2000); key(1028 | 0x2000);
    QTRY_VERIFY(increase->enabled && decrease->stateObserved && !decrease->enabled);
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(decrease->id));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QVERIFY(commands->trigger(increase->id)); barrier();
    QTRY_VERIFY(decrease->enabled && session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!results.isEmpty());
    for (const auto &row : results) {
      const auto result = QJsonDocument::fromJson(row[0].toByteArray()).object();
      if (result.value("commandName") == increase->uno)
        qInfo() << "spacing dispatch result (not a no-change proof)" << result;
    }
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(!decrease->enabled);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(decrease->enabled && session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    for (int step : {1, 2, 1, 0}) {
      if (saved.size() == 1) { QVERIFY(commands->trigger(increase->id)); barrier(); }
      else if (saved.size() > 1) { QVERIFY(commands->trigger(decrease->id)); barrier(); }
      QTRY_VERIFY(increase->enabled && decrease->enabled == (step > 0));
      const auto count = saved.size();
      QVERIFY(commands->trigger("file.save"));
      QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + QString("/native-paragraph-step-%1-value-%2.odt").arg(count).arg(step)));
      }
      session->open(QUrl::fromLocalFile(owned));
      QVERIFY(!increase->enabled && !decrease->enabled && !increase->stateObserved && !decrease->stateObserved);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code); QTRY_VERIFY(increase->enabled && decrease->enabled == (step > 0));
      }
      QVERIFY(!session->dirty());
      QVERIFY(commands->trigger("edit.selectAll")); barrier();
    }
    // Mixed paragraph margins are disabled by the official GetCurAttr state.
    key(1028 | 0x2000);
    QVERIFY(commands->trigger(increase->id)); barrier();
    QTRY_VERIFY(decrease->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!increase->enabled && !decrease->enabled);
    QVERIFY(!commands->trigger(increase->id) && !commands->trigger(decrease->id));
    open("spacing limit.odt");
    key(1029 | 0x2000); key(1028 | 0x2000);
    // open() replaces the test-owned registry; reacquire its command objects.
    increase = commands->get("writer.paragraphSpacingIncrease");
    decrease = commands->get("writer.paragraphSpacingDecrease");
    QTRY_VERIFY(increase->stateObserved && !increase->enabled && decrease->enabled);
    QVERIFY(!commands->trigger(increase->id) && !session->dirty());
    QVERIFY(commands->trigger(decrease->id)); barrier();
    QTRY_VERIFY(increase->enabled && session->dirty() && !session->dirtyStateUnknown());
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (const auto &id : {"writer.paragraphSpacingIncrease", "writer.paragraphSpacingDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
  }
  void listRegistryWorkflow() {
    open();
    auto *bullet = commands->get("writer.bullets");
    auto *number = commands->get("writer.numbering");
    QVERIFY(bullet && number && bullet->checkable && number->checkable);
    QTRY_VERIFY(bullet->enabled && number->enabled);
    QVERIFY(bullet->stateObserved && number->stateObserved);
    QVERIFY(!bullet->checked && !number->checked && !session->dirty());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(bullet->id)); barrier();
    QTRY_VERIFY(bullet->checked);
    QCOMPARE(dispatched.size(), 1);
    key(1028 | 0x2000);
    QTRY_VERIFY(!bullet->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official SelectionHasBullet is false for a nonempty unbulleted
    // paragraph in a mixed selection; it is not an invented mixed flag.
    QTRY_VERIFY(!bullet->checked);
    QVERIFY(commands->trigger(bullet->id)); barrier();
    QTRY_VERIFY(bullet->checked && !number->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(!bullet->checked);
    key(1029 | 0x2000); QTRY_VERIFY(bullet->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(bullet->checked);
    key(1029 | 0x2000); QTRY_VERIFY(bullet->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QVERIFY(commands->trigger(number->id)); barrier();
    QTRY_VERIFY(number->checked && !bullet->checked);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!bullet->enabled && !number->enabled && !bullet->stateObserved && !number->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(number->checked && !bullet->checked);
    }
    QVERIFY(!session->dirty());
    session->close();
    QVERIFY(!bullet->enabled && !number->enabled && !bullet->checked && !number->checked);
    session->open(QUrl::fromLocalFile(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !bullet->enabled && !number->enabled);
    const int count = dispatched.size();
    QVERIFY(!commands->trigger(bullet->id) && !commands->trigger(number->id));
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
  }
  void paragraphStyleRegistryWorkflow() {
    open("styles validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    QVERIFY(style && style->requiresValue);
    QTRY_VERIFY(style->enabled);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QVERIFY(session->paragraphStyles().contains("LMBodyA") && session->paragraphStyles().contains("LMBodyB"));
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(style->id));
    for (const auto &invalid : {QString(), QString("Unknown style must not be created"), QString(".uno:ResetAttributes")})
      QVERIFY(!commands->setValue(style->id, invalid));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyB"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QVERIFY(commands->setValue(style->id, "Heading 1")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_COMPARE(style->value, QString("LMBodyA"));
    key(1029 | 0x2000); QTRY_COMPARE(style->value, QString("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!style->enabled && style->value.isEmpty() && session->paragraphStyles().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    key(1029 | 0x2000); QTRY_COMPARE(style->value, QString("Heading 1"));
    QVERIFY(commands->setValue(style->id, "Text body")); barrier();
    QTRY_VERIFY(!style->value.isEmpty() && style->value != "Heading 1");
    const auto bodyDisplay = style->value;
    qInfo() << "native body display alias" << bodyDisplay;
    QVERIFY(!session->paragraphStyles().contains(bodyDisplay));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    // Same cursor value is not a no-op for a mixed selection: the first
    // paragraph is still Heading 1. Apply the actual native display alias.
    QVERIFY(commands->setValue(style->id, bodyDisplay)); barrier();
    key(1028 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    key(1029 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(style->value, bodyDisplay);
    key(1029 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    session->close();
    QVERIFY(!style->enabled && style->value.isEmpty());
    session->open(QUrl::fromLocalFile(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !style->enabled);
    QVERIFY(!commands->setValue(style->id, "Heading 1"));
    QVERIFY(!session->dirty());
    QString error;
    QVERIFY(lm::parseParagraphStyles(R"({"commandName":".uno:StyleApply","commandValues":{"ParagraphStyles":["Heading 1"],"Commands":[{"id":".uno:ResetAttributes"}]}})", &error)==QStringList{"Heading 1"});
    QVERIFY(error.isEmpty());
    QVERIFY(lm::parseCharacterStyles(R"({"commandName":".uno:StyleApply","commandValues":{"CharacterStyles":["Strong Emphasis"],"ParagraphStyles":["Heading 1"]}})", &error)==QStringList{"Strong Emphasis"});
    QVERIFY(error.isEmpty());
    QVERIFY(lm::parseParagraphStyles(R"({"commandName":".uno:StyleApply","commandValues":{"Commands":[{"id":".uno:ResetAttributes"}]}})", &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QVERIFY(lm::parseCharacterStyles(R"({"commandName":".uno:StyleApply","commandValues":{"ParagraphStyles":["Heading 1"]}})", &error).isEmpty());
    QVERIFY(!error.isEmpty());
  }
  void nativeSelectionAndTypedArguments() {
    open();
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:FontHeight"), QString("12"), 10000);
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Serif"));
    QVERIFY(!session->dirty());
    key(1029 | 0x2000); // Native document end, last uniform paragraph.
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Sans"));
    QVERIFY(!session->dirty());
    session->command(".uno:SelectAll");
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("0"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString());
    qInfo() << "mixed text context" << session->textContextValid();
    // Official svx.sdi/svxitems.sdi member identities and types.
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("0"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString());
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(!session->dirty());
    states.clear();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QVERIFY(!session->dirty());
  }
  void formatPaintbrushWorkflow() {
    open();
    auto *action = commands->get("writer.formatPaintbrush");
    QVERIFY(action && action->uno == ".uno:FormatPaintbrush" &&
            action->checkable && !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->formatPaintbrushKnown() &&
                                 session->formatPaintbrushAvailable() &&
                                 action->stateObserved && action->enabled &&
                                 !action->checked,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:FontHeight"), QString("12"),
                              10000);
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Serif"));
    for (int i = 0; i < 3; ++i)
      key(1027);
    const QPoint target(qRound(session->caret().x()),
                        qRound(session->caret().y() +
                               session->caret().height() / 2.0));
    key(1029 | 0x2000); // Native document end, 18 pt Liberation Sans.
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->setFormatPaintbrushActive(true, false, epoch - 1));
    QVERIFY(!session->dirty());
    session->command(
        ".uno:FormatPaintbrush",
        R"({"PersistentCopy":{"type":"boolean","value":false}})");
    QVERIFY(session->error().contains("typed Clone Formatting"));
    QVERIFY(!session->dirty());
    QSignalSpy stateFinished(
        session.get(), &lm::DocumentSession::formatPaintbrushStateFinished);
    QSignalSpy applied(
        session.get(), &lm::DocumentSession::formatPaintbrushApplyFinished);
    QVERIFY(commands->trigger("writer.formatPaintbrush"));
    QVERIFY(session->formatPaintbrushPending() && !action->enabled);
    QTRY_COMPARE_WITH_TIMEOUT(stateFinished.size(), 1, 10000);
    QVERIFY2(stateFinished.last()[3].toString().isEmpty(),
             qPrintable(stateFinished.last()[3].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:FormatPaintbrush"),
                              QString("true"), 10000);
    QTRY_VERIFY(session->formatPaintbrushActive() && action->checked &&
                action->enabled);
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, target, 1, 1, 0);
    QVERIFY(session->formatPaintbrushPending() && !action->enabled);
    session->command(".uno:Bold", {});
    QVERIFY(session->error().contains("Wait for Clone Formatting"));
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, target, 1, 1, 0);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 10000);
    QVERIFY2(applied.last()[1].toBool(),
             qPrintable(applied.last()[2].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:FormatPaintbrush"),
                              QString("false"), 10000);
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("12"));
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Serif"));
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QSignalSpy commandResults(session.get(),
                              &lm::DocumentSession::commandResult);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(!commandResults.isEmpty(), 10000);
    QCOMPARE(QJsonDocument::fromJson(commandResults.last()[0].toByteArray())
                 .object().value("commandName").toString(),
             QString(".uno:Redo"));
    barrier();
    key(1029 | 0x2000);
    key(1028 | 0x2000);
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QTRY_VERIFY(session->dirty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    for (int i = 0; i < 3; ++i)
      key(1027);
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QVERIFY(!session->dirty());

    const auto readonly = work.path() + "/clone formatting readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->formatPaintbrushKnown());
    QVERIFY(!session->formatPaintbrushAvailable() && !action->enabled &&
            !commands->trigger("writer.formatPaintbrush"));
    QVERIFY(!session->setFormatPaintbrushActive(
        true, false, session->documentEpoch()));
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_VERIFY(session->formatPaintbrushAvailable());
    QVERIFY(commands->trigger("writer.formatPaintbrush"));
    QTRY_VERIFY(session->formatPaintbrushActive());
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto beforeFailure = applied.size();
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, target, 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, target, 1, 1, 0);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), beforeFailure + 1, 10000);
    QVERIFY(!applied.last()[1].toBool() &&
            !applied.last()[2].toString().isEmpty());
    const auto recovery = work.path() + "/clone formatting recovery.odt";
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formatPaintbrushAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void mixedScriptFontWorkflow() {
    open("mixed script formatting.odt");
    auto *family = commands->get("writer.fontName"), *size = commands->get("writer.fontSize");
    QVERIFY(family && size);
    // Real script-specific navigation, measured against the pinned Core.
    // No catalogue value or hidden application bootstrap stands in for state.
    const auto cursorState = [&](const QString &font, const QString &height) {
      QTRY_VERIFY(family->enabled && size->enabled);
      QTRY_COMPARE(family->value, font); QTRY_COMPARE(size->value, height);
      QVERIFY(!family->indeterminate && !size->indeterminate);
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    };
    key(1028 | 0x2000); key(1027); cursorState("Liberation Serif", "12");
    for (int i = 0; i < 6; ++i) key(1027);
    cursorState("DejaVu Sans", "20"); key(1026 | 0x1000);
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), QString("中")); cursorState("DejaVu Sans", "20");
    key(1029 | 0x2000); cursorState("DejaVu Sans", "24");
    key(1028 | 0x2000); for (int i = 0; i < 13; ++i) key(1027);
    cursorState("Liberation Serif", "12");
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(family->enabled && size->enabled && family->indeterminate && size->indeterminate);
    QCOMPARE(states.value(".uno:FontHeight"), QString("0"));
    QCOMPARE(states.value(".uno:CharFontName"), QString());
    QVERIFY(!session->dirty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("cjk-" + phase);
      const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned, evidence + "/native-cjk-" + phase + ".odt")); }
    };
    QVERIFY(commands->setValue(family->id, "Liberation Mono")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(family->indeterminate && size->indeterminate);
    QVERIFY(session->dirty()); // Native Modified=false cannot erase an unsaved operation guard.
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown());
    savePhase("family");
    QVERIFY(commands->setValue(size->id, "18.5")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase("size");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown()); savePhase("undo-size");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase("redo-size");
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!family->stateObserved && !size->stateObserved && !family->enabled && !size->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    // Real user navigation flushes inherited state; no hidden bootstrap or
    // font-catalogue fallback is added to the application.
    key(1028 | 0x2000); key(1027);
    QTRY_COMPARE(family->value, QString("Liberation Mono")); QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!family->indeterminate && !size->indeterminate); QVERIFY(!session->dirty());
    open("readonly mixed script.odt"); QVERIFY(session->readOnly());
    for (const auto &id : {QString("writer.fontName"), QString("writer.fontSize")}) {
      auto *c = commands->get(id);
      const auto value = id == "writer.fontName" ? QString("Liberation Mono") : QString("18.5");
      emit session->commandState(c->uno, value);
      QVERIFY(!c->enabled && !commands->setValue(c->id, value));
    }
    QVERIFY(!session->dirty());
  }
  void readOnlyRejectsFormatting() {
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    // Core's LOK serializer emits the same defaults for disabled and mixed
    // state. Read-only applicability must come from the document contract.
    QTRY_VERIFY(states.contains(".uno:FontHeight"));
    QTRY_VERIFY(states.contains(".uno:CharFontName"));
    const auto beforeHeight = states.value(".uno:FontHeight");
    const auto beforeFamily = states.value(".uno:CharFontName");
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QCOMPARE(states.value(".uno:FontHeight"), beforeHeight);
    QCOMPARE(states.value(".uno:CharFontName"), beforeFamily);
    QVERIFY(!session->increaseFontSizeAvailable() &&
            !session->decreaseFontSizeAvailable());
    QVERIFY(!commands->get("writer.increaseFontSize")->enabled &&
            !commands->get("writer.decreaseFontSize")->enabled);
    QVERIFY(!session->increaseFontSize(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty());
  }
  void saveAsFormatRoundTrip() {
    open("mixed script formatting.odt");
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll(); original.close();
    const QString text = "Save As 中文 formatting\nSecond line";
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    session->paste(text); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    for (const auto *id : {"writer.fontName", "writer.fontSize"})
      QTRY_VERIFY(commands->get(id)->enabled);
    QVERIFY(commands->setValue("writer.fontName", "Liberation Mono")); barrier();
    QVERIFY(commands->setValue("writer.fontSize", "18.5")); barrier();
    for (const auto *id : {"writer.bold", "writer.italic", "writer.underline"}) {
      QTRY_COMPARE(states.value(commands->get(id)->uno), QString("false"));
      QVERIFY(!commands->get(id)->checked);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(states.value(commands->get(id)->uno), QString("true"));
      QTRY_VERIFY(commands->get(id)->checked);
    }
    key(1029 | 0x2000); // Collapse to end before queuing the later insertion.
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto title = session->title();
    session->save(QUrl::fromLocalFile(work.path() + "/unsupported.pdf"));
    QCOMPARE(saved.size(), 1); QVERIFY(!saved.last()[0].toBool());
    QVERIFY(session->dirty() && !session->savePending()); QCOMPARE(session->title(), title);
    QFile blocker(work.path() + "/save-as-blocker");
    QVERIFY(blocker.open(QIODevice::WriteOnly)); blocker.write("owned blocker"); blocker.close();
    session->save(QUrl::fromLocalFile(blocker.fileName() + "/fail.docx"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(!saved.last()[0].toBool() && session->dirty()); QCOMPARE(session->title(), title);
    const auto target = work.path() + "/另存 formatted.DOCX";
    session->save(QUrl::fromLocalFile(target)); QVERIFY(session->savePending());
    session->paste(" 后续 Later edit");
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && session->dirty());
    QCOMPARE(session->title(), QFileInfo(target).fileName());
    const auto verify = [&](const QString &path, const QString &phase) {
      // Preserve the actual file even if the independent oracle fails.
      const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/native-save-as-" + phase +
                                    (path.endsWith(".odt") ? ".odt" : ".docx")));
      }
      QProcess checker;
      checker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                    {QStringLiteral(LM_TEST_SCRIPTS "/verify_save_as.py"), path, phase});
      QVERIFY(checker.waitForFinished(5000));
      QVERIFY2(checker.exitCode() == 0, checker.readAllStandardError().constData());
    };
    verify(target, "initial");
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty()); verify(target, "repeated");
    QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(), originalBytes); original.close();
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); key(1028 | 0x2000); key(1027);
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    for (const auto *id : {"writer.bold", "writer.italic", "writer.underline"})
      QTRY_VERIFY(commands->get(id)->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), text + " 后续 Later edit");
    QVERIFY(!session->dirty() && !session->readOnly());
    const auto back = work.path() + "/roundtrip 中文.odt";
    session->save(QUrl::fromLocalFile(back)); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty()); verify(back, "roundtrip");
    session->open(QUrl::fromLocalFile(back)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    key(1028 | 0x2000); key(1027);
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    for (const auto *id : {"writer.bold", "writer.italic", "writer.underline"})
      QTRY_VERIFY(commands->get(id)->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier(); selected.clear();
    session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), text + " 后续 Later edit");
    QVERIFY(!session->dirty());
  }
  void registryFontWorkflow() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *family = commands->get("writer.fontName");
    QVERIFY(size && family && size->requiresValue && family->requiresValue);
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(size->stateObserved && !size->indeterminate);
    key(1029 | 0x2000);
    QTRY_COMPARE(size->value, QString("18"));
    QTRY_COMPARE(family->value, QString("Liberation Sans"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(size->indeterminate && family->indeterminate);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(size->id));
    QVERIFY(!commands->trigger(family->id));
    for (const auto *value : {"", "1", "0", "-1", "1000", "12.55", "nan", "1e2", "12pt"})
      QVERIFY(!commands->setValue(size->id, value));
    for (const auto &value : {QString(), QString("   "), QString("a\nb"), QString(257, 'x')})
      QVERIFY(!commands->setValue(family->id, value));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QVERIFY(commands->setValue(size->id, "18.5")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(!size->indeterminate);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(size->indeterminate);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(commands->setValue(family->id, "Liberation Mono")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QVERIFY(!family->indeterminate && session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(family->indeterminate);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(!size->stateObserved && size->value.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    session->close(true);
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!commands->setValue(family->id, "Liberation Serif"));
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly() && !size->enabled && !family->enabled);
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!commands->setValue(family->id, "Liberation Serif"));
    QVERIFY(!session->dirty());
  }
  void fontSizeStepWorkflow() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *increase = commands->get("writer.increaseFontSize");
    auto *decrease = commands->get("writer.decreaseFontSize");
    QVERIFY(size && increase && decrease);
    QCOMPARE(increase->uno, QString(".uno:Grow"));
    QCOMPARE(decrease->uno, QString(".uno:Shrink"));
    QVERIFY(!increase->requiresValue && !decrease->requiresValue);
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(size->indeterminate);
    QVERIFY(commands->setValue(size->id, "12"));
    barrier();
    QTRY_COMPARE(size->value, QString("12"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(session->increaseFontSizeAvailable() &&
                session->decreaseFontSizeAvailable() &&
                increase->enabled && decrease->enabled);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->increaseFontSize(epoch - 1, generation));
    QVERIFY(!session->increaseFontSize(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(commands->trigger(increase->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(finished.last()[2].toString(), QString(".uno:Grow"));
    QCOMPARE(finished.last()[3].toDouble(), 14.0);
    QTRY_COMPARE(size->value, QString("14"));
    QVERIFY(!session->fontSizeStepPending() &&
            session->fontSizeStepError().isEmpty());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled &&
                increase->enabled && decrease->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_COMPARE(size->value, QString("14"));

    const auto mixed = work.path() + "/font step mixed selection.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"),
        mixed));
    owned = mixed;
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(size->indeterminate && !increase->enabled &&
                !decrease->enabled);
    QVERIFY(!session->increaseFontSize(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty());

    QVERIFY(commands->setValue(size->id, "2"));
    barrier();
    QTRY_COMPARE(size->value, QString("2"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(increase->enabled && !decrease->enabled);
    const auto resultCount = finished.size();
    session->command(".uno:Shrink");
    QCoreApplication::processEvents();
    QCOMPARE(finished.size(), resultCount);
    QVERIFY(!session->dirty());
    QVERIFY(session->fontSizeStepError().contains("limit"));

    QVERIFY(commands->setValue(size->id, "999.9"));
    barrier();
    QTRY_COMPARE(size->value, QString("999.9"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(!increase->enabled && decrease->enabled);
    session->command(".uno:Grow", R"({"unexpected":true})");
    QCoreApplication::processEvents();
    QVERIFY(!session->dirty());
    QVERIFY(session->fontSizeStepError().contains("arguments"));
  }
  void fontColorWorkflow() {
    open("font color validation.odt");
    auto *color = commands->get("writer.fontColor");
    QVERIFY(color && color->requiresValue && color->uno == ".uno:Color");
    QTRY_VERIFY(color->enabled && color->stateObserved);
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QVERIFY(!color->indeterminate && !session->dirty());

    const auto verify = [&](const QString &phase, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_font_color.py"),
                    phase, path});
      QVERIFY(oracle.waitForFinished(10000));
      const auto error = oracle.readAllStandardError();
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0, error.constData());
    };
    verify("baseline", owned);

    // Native cursor and selection callbacks own the displayed state.
    key(1029 | 0x2000); // Ctrl+End.
    QTRY_COMPARE(color->value, QString("#0000ff"));
    key(1028 | 0x2000); // Ctrl+Home.
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QVERIFY(!commands->setValue(color->id, "#FF0000")); // exact no-op
    for (const auto *invalid : {"", "red", "#123", "#12345678", "#gg0000",
                                "0xff0000", "#008000\n"})
      QVERIFY(!commands->setValue(color->id, invalid));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(color->stateObserved && color->indeterminate);
    QVERIFY(color->value.isEmpty());
    QVERIFY(commands->setValue(color->id, "#008000")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QVERIFY(!color->indeterminate);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    // The generic formatting receipt reports success=false even after Core
    // changes history. Preserve the existing fail-safe dirty fence until save;
    // native state and Redo still prove the Undo itself completed.
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verify("green", owned);
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!color->enabled && !color->stateObserved && color->value.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QVERIFY(!color->indeterminate);
    QVERIFY(!commands->setValue(color->id, "#008000"));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly font color.odt");
    QFile readOnlyFile(readonly); QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto before = readOnlyFile.readAll(); readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->readOnly() && color->stateObserved && !color->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QVERIFY(!commands->setValue(color->id, "#008000"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), before);
    verify("baseline", readonly);
  }
#ifdef Q_OS_UNIX
  void formattingCrashAndRestart() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *family = commands->get("writer.fontName");
    auto *color = commands->get("writer.fontColor");
    QTRY_VERIFY(size->enabled && family->enabled && color->enabled &&
                color->stateObserved);
    QTRY_VERIFY(commands->get("writer.clearDirectFormatting")->enabled && commands->get("writer.clearDirectFormatting")->stateObserved);
    QTRY_VERIFY(commands->get("writer.paragraphSpacingIncrease")->stateObserved &&
                commands->get("writer.paragraphSpacingIncrease")->enabled &&
                commands->get("writer.paragraphSpacingDecrease")->stateObserved);
    QTRY_VERIFY(commands->get("writer.indentIncrease")->stateObserved && commands->get("writer.indentDecrease")->stateObserved);
    QTRY_VERIFY(commands->get("writer.increaseFontSize")->enabled &&
                commands->get("writer.decreaseFontSize")->enabled);
    for (const auto &id : {"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"})
      QTRY_VERIFY(commands->get(id)->stateObserved && commands->get(id)->enabled);
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled && commands->get("writer.strikeout")->stateObserved);
    for(const auto &id:{"writer.superscript","writer.subscript","writer.shadow","writer.outlineFont"}) QTRY_VERIFY(commands->get(id)->enabled && commands->get(id)->stateObserved);
    const auto pid = session->engineProcessId();
    QSignalSpy fontStepFinished(
        session.get(), &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(pid > 0 && ::kill(pid_t(pid), SIGSTOP) == 0);
    QVERIFY(commands->trigger("writer.increaseFontSize"));
    QVERIFY(session->fontSizeStepPending() && session->dirty());
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->error().isEmpty(), 10000);
    QTRY_COMPARE(fontStepFinished.size(), 1);
    QVERIFY(!fontStepFinished.last()[4].toBool() &&
            !fontStepFinished.last()[5].toString().isEmpty());
    QVERIFY(session->fontFamilies().isEmpty());
    QVERIFY(session->paragraphStyles().isEmpty());
    QVERIFY(session->dirty() && session->recoveryRequired());
    QVERIFY(!size->enabled && !family->enabled && !color->enabled);
    QVERIFY(!commands->get("writer.increaseFontSize")->enabled &&
            !commands->get("writer.decreaseFontSize")->enabled &&
            !session->fontSizeStepPending());
    QVERIFY(!size->stateObserved && !family->stateObserved &&
            !color->stateObserved);
    QVERIFY(!commands->get("writer.clearDirectFormatting")->enabled && !commands->get("writer.clearDirectFormatting")->stateObserved);
    QVERIFY(!commands->get("writer.strikeout")->enabled && !commands->get("writer.strikeout")->stateObserved && !commands->get("writer.strikeout")->checked);
    for(const auto &id:{"writer.superscript","writer.subscript","writer.shadow","writer.outlineFont"}) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    QVERIFY(!commands->get("writer.bullets")->enabled && !commands->get("writer.bullets")->stateObserved);
    QVERIFY(!commands->get("writer.numbering")->enabled && !commands->get("writer.numbering")->stateObserved);
    for (const auto &id : {"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.paragraphSpacingIncrease", "writer.paragraphSpacingDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty() &&
            color->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    QSignalSpy protectedAction(session.get(), &lm::DocumentSession::protectedAction);
    session->open(QUrl::fromLocalFile(owned));
    QCOMPARE(protectedAction.size(), 1);
    QVERIFY(session->recoveryRequired());
    session->open(QUrl::fromLocalFile(owned), true); // Explicit discard: test-owned copy only.
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    // SIGKILL leaves Core's lock file: IsLoadReadonly=false is not sufficient
    // proof of editability. Observe actual EditDoc=false, don't delete the lock.
    QTRY_COMPARE(states.value(".uno:EditDoc"), QString("false"));
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(!commands->get("writer.bold")->enabled);
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!session->dirty());
    const auto recovered = work.path() + "/fresh recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_VERIFY(commands->get("writer.increaseFontSize")->enabled &&
                commands->get("writer.decreaseFontSize")->enabled);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(session->engineProcessId() != pid && !session->dirty());
    // A malformed native value must fail closed, then recover from real Core
    // state after a cursor change. This injected part is deterministic only.
    emit session->commandState(".uno:FontHeight", "not-a-number");
    QVERIFY(!size->stateObserved && !size->enabled && size->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    key(1029 | 0x2000);
    QTRY_COMPARE(size->value, QString("18"));
    QTRY_VERIFY(size->enabled);
    QVERIFY(!session->dirty());
  }
#endif
  void saveThenFormatAgain() {
    open();
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})"); barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":12}})"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("12"));
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    const auto secondPath = work.path() + "/saved again 中文.odt";
    session->save(QUrl::fromLocalFile(secondPath));
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":14}})"); barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(secondPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("14"));
  }
  void formattingMarksWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("view.formattingMarks");
    QVERIFY(action && action->uno == ".uno:ControlCodes" &&
            action->shortcut == "Ctrl+F10" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->formattingMarksKnown() &&
                                 session->formattingMarksAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    QCOMPARE(action->checked, session->formattingMarksVisible());
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(owned);
    QVERIFY(!sourceBytes.isEmpty());
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), epoch - 1));
    QVERIFY(!session->dirty());

    // Raw JSON cannot bypass the typed boolean/history contract.
    session->command(
        ".uno:ControlCodes",
        R"({"ControlCodes":{"type":"boolean","value":true}})");
    QVERIFY(session->error().contains("typed formatting-marks"));
    QVERIFY(!session->dirty());

    const auto tileRequest = lm::TileRequest{
        "formatting-marks", QRect(0, 0, session->documentSize().width(),
                                   qMin(session->documentSize().width(),
                                        session->documentSize().height())),
        QSize(768, 768)};
    session->setVisibleTiles({tileRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    const auto tileHash = [](const QImage &image) {
      return QCryptographicHash::hash(
          QByteArrayView(reinterpret_cast<const char *>(image.constBits()),
                         image.sizeInBytes()),
          QCryptographicHash::Sha256);
    };
    const auto initialHash = tileHash(session->tile(tileRequest.key));
    const bool initial = session->formattingMarksVisible();
    const auto initialRevision = session->revision();
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::formattingMarksFinished);
    QSignalSpy invalidated(session.get(),
                           &lm::DocumentSession::tileInvalidationObserved);
    QVERIFY(commands->trigger("view.formattingMarks"));
    QVERIFY(session->formattingMarksPending() &&
            session->reviewOperationPending());
    QVERIFY(!action->enabled && !commands->trigger("view.formattingMarks"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(finished.last()[2].toBool(), !initial);
    QTRY_VERIFY(!session->formattingMarksPending());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_COMPARE(action->checked, !initial);
    QVERIFY(action->enabled && session->formattingMarksAvailable());
    QVERIFY(session->revision() > initialRevision && !invalidated.isEmpty());
    QVERIFY(!invalidated.last()[1].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    QVERIFY(tileHash(session->tile(tileRequest.key)) != initialHash);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_F10, Qt::ControlModifier);
    QVERIFY(commands->dispatchKey(&shortcut));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), initial);
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(), QString("view.formattingMarks"));
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(owned), sourceBytes);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto cleanSavedBytes = bytes(owned);
    QVERIFY(!cleanSavedBytes.isEmpty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksKnown() && action->enabled);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(owned), cleanSavedBytes);

    const auto readonly = work.path() + "/formatting marks readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksKnown());
    QVERIFY(!session->formattingMarksAvailable() && !action->enabled);
    QVERIFY(!commands->trigger("view.formattingMarks"));
    QVERIFY(!session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), session->documentEpoch()));
    QVERIFY(!session->dirty());
    session->close(true);
    QCOMPARE(bytes(readonly), readonlyBytes);

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failedCount = finished.size();
    QVERIFY(session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), session->documentEpoch()));
    QVERIFY(session->formattingMarksPending() &&
            session->reviewOperationPending());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failedCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->formattingMarksPending());
    const auto recovery = work.path() + "/formatting marks recovery.odt";
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid && !session->dirty());
#endif
  }
  void trackedChangesVisibilityWorkflow() {
    prepareTwoTrackedRevisions();
    auto *action = commands->get("writer.showTrackedChanges");
    QVERIFY(action && action->uno == ".uno:ShowTrackedChanges" &&
            action->checkable && !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->trackedChangesVisibilityKnown() &&
                                 session->trackedChangesVisibilityAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    QCOMPARE(action->checked, session->trackedChangesVisible());
    const auto epoch = session->documentEpoch();
    const auto generation = session->redlineCatalogueGeneration();
    const auto catalogue = session->redlines();
    QVERIFY(!session->setTrackedChangesVisible(
        !session->trackedChangesVisible(), epoch - 1));
    QVERIFY(!session->dirty() && session->redlines() == catalogue &&
            session->redlineCatalogueGeneration() == generation);

    // Raw JSON is rejected. The UI can only reach the bounded boolean API.
    session->command(
        ".uno:ShowTrackedChanges",
        R"({"ShowTrackedChanges":{"type":"boolean","value":false}})");
    QVERIFY(session->error().contains("typed tracked-change visibility"));
    QVERIFY(!session->dirty());

    const auto tileRequest = lm::TileRequest{
        "tracked-visibility", QRect(0, 0, session->documentSize().width(),
                                    qMin(session->documentSize().width(),
                                         session->documentSize().height())),
        QSize(768, 768)};
    session->setVisibleTiles({tileRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    const auto tileHash = [](const QImage &image) {
      return QCryptographicHash::hash(
          QByteArrayView(reinterpret_cast<const char *>(image.constBits()),
                         image.sizeInBytes()),
          QCryptographicHash::Sha256);
    };
    const auto initialHash = tileHash(session->tile(tileRequest.key));
    const bool initial = session->trackedChangesVisible();
    const auto initialRevision = session->revision();
    QSignalSpy finished(
        session.get(),
        &lm::DocumentSession::trackedChangesVisibilityFinished);
    QSignalSpy invalidated(session.get(),
                           &lm::DocumentSession::tileInvalidationObserved);
    QVERIFY(commands->trigger("writer.showTrackedChanges"));
    QVERIFY(session->trackedChangesVisibilityPending());
    QVERIFY(!commands->trigger("writer.showTrackedChanges"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(finished.last()[2].toBool(), !initial);
    QTRY_VERIFY(!session->trackedChangesVisibilityPending());
    QTRY_COMPARE(session->trackedChangesVisible(), !initial);
    QTRY_COMPARE(action->checked, !initial);
    QVERIFY(action->enabled && session->trackedChangesVisibilityAvailable());
    QVERIFY(session->revision() > initialRevision && !invalidated.isEmpty());
    QVERIFY(!invalidated.last()[1].toBool()); // forced full repaint
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    QVERIFY(tileHash(session->tile(tileRequest.key)) != initialHash);
    QCOMPARE(session->redlines(), catalogue);
    QCOMPARE(session->redlineCatalogueGeneration(), generation);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QVERIFY(session->setTrackedChangesVisible(initial, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->trackedChangesVisible(), initial);
    QVERIFY(!session->dirty() && session->redlines() == catalogue);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), catalogue.size(),
                              10000);
    QTRY_VERIFY(session->trackedChangesVisibilityKnown() && action->enabled);
    QVERIFY(!session->dirty());

    const auto readonly = work.path() + "/tracked visibility readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->trackedChangesVisibilityAvailable() &&
                action->enabled);
    const bool readonlyInitial = session->trackedChangesVisible();
    const auto readonlyFinished = finished.size();
    QVERIFY(commands->trigger("writer.showTrackedChanges"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), readonlyFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->trackedChangesVisible(), !readonlyInitial);
    QVERIFY(!session->dirty() && session->redlines().size() == catalogue.size());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->trackedChangesVisibilityAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failedCount = finished.size();
    QVERIFY(session->setTrackedChangesVisible(
        !session->trackedChangesVisible(), session->documentEpoch()));
    QVERIFY(session->trackedChangesVisibilityPending());
    QVERIFY(session->reviewOperationPending());
    QVERIFY(!session->trackedChangesVisibilityAvailable() &&
            !session->findAvailable() && !session->tableSelectionAvailable());
    session->paste("MUST_NOT_QUEUE_DURING_VISIBILITY");
    QVERIFY(!session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failedCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->trackedChangesVisibilityPending());
    const auto recovery = work.path() + "/tracked visibility recovery.odt";
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->trackedChangesVisibilityAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid && !session->dirty());
#endif
  }
  void listActionWorkflow() {
    const auto verify = [&](const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                    owned, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto saveAndVerify = [&](const QString &mode) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verify(mode);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned,
                            evidence + "/list-action-" + mode + ".odt"));
      }
    };
    const auto listAtEnd = [&] {
      key(1029 | 0x2000);
      QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
      QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("true"));
      QTRY_VERIFY(session->listActionAvailable());
    };

    open("number list validation.odt");
    listAtEnd();
    auto *remove = commands->get("writer.removeList");
    auto *restart = commands->get("writer.restartNumbering");
    auto *continuation = commands->get("writer.continueNumbering");
    QVERIFY(remove && restart && continuation && remove->checkable &&
            !restart->checkable && !continuation->checkable);
    QTRY_VERIFY(remove->enabled && restart->enabled && continuation->enabled);
    QVERIFY(!remove->checked && remove->stateObserved &&
            restart->stateObserved && continuation->stateObserved);
    session->command(restart->uno);
    QVERIFY(session->error().contains("typed list-action API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->applyListAction(restart->uno, epoch - 1, generation));
    QVERIFY(!session->applyListAction(restart->uno, epoch, generation - 1));
    QSignalSpy restarted(session.get(), &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(restart->id));
    QVERIFY(session->listActionPending());
    QVERIFY(!session->applyListAction(restart->uno, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(restarted.size(), 1, 10000);
    QVERIFY2(restarted.last()[3].toBool(),
             qPrintable(restarted.last()[4].toString()));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    saveAndVerify("restart");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    listAtEnd();
    verify("restart");
    QVERIFY(!session->dirty());

    open("number list validation.odt");
    listAtEnd();
    remove = commands->get("writer.removeList");
    QSignalSpy removed(session.get(), &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(remove->id));
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), 1, 10000);
    QVERIFY2(removed.last()[3].toBool(),
             qPrintable(removed.last()[4].toString()));
    barrier();
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("true"));
    QTRY_VERIFY(!session->dirty());
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty());
    saveAndVerify("remove");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    QVERIFY(!session->dirty());
    verify("remove");

    open("separate number lists.odt");
    listAtEnd();
    continuation = commands->get("writer.continueNumbering");
    QSignalSpy continued(session.get(), &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(continuation->id));
    QTRY_COMPARE_WITH_TIMEOUT(continued.size(), 1, 10000);
    QVERIFY2(continued.last()[3].toBool(),
             qPrintable(continued.last()[4].toString()));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty());
    saveAndVerify("continue");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    listAtEnd();
    verify("continue");
    QVERIFY(!session->dirty());

    // Core exposes no callback for whether a prior distinct list exists and
    // even records history when Continue is posted in a single list.  Do not
    // invent that unavailable state.  The worker must still cleanly reject a
    // definite non-list context without dirtying or adding history.
    open("formatting validation.odt");
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(".uno:DefaultBullet"), QString("false"));
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("false"));
    continuation = commands->get("writer.continueNumbering");
    QVERIFY(!continuation->enabled && !commands->trigger(continuation->id));
    QSignalSpy outsideList(session.get(),
                           &lm::DocumentSession::listActionFinished);
    QVERIFY(session->applyListAction(continuation->uno,
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(outsideList.size(), 1, 10000);
    QVERIFY(!outsideList.last()[3].toBool());
    QVERIFY(outsideList.last()[4].toString().contains("unavailable"));
    QTRY_VERIFY(!session->listActionPending() && !session->dirty() &&
                !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly number list.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    key(1029 | 0x2000);
    for (const auto &id : {"writer.removeList", "writer.restartNumbering",
                           "writer.continueNumbering"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->applyListAction(".uno:NumberingStart",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    session->command(".uno:NumberingStart");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void listActionCrashRecovery() {
    open("separate number lists.odt");
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(".uno:DefaultNumbering"), QString("true"));
    QTRY_VERIFY(session->listActionAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(), &lm::DocumentSession::listActionFinished);
    QVERIFY(session->applyListAction(".uno:ContinueNumbering",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QVERIFY(session->listActionPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toString().isEmpty());
    QVERIFY(!session->listActionPending() && !session->listActionAvailable());
    const auto recovered = work.path() + "/list action recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_VERIFY(session->listActionAvailable());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void listActionNativeGuard() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/list-action-native-profile";
    lm::LibreOfficeEngine native(config,
        std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy results(&native, &lm::LibreOfficeEngine::listActionResult);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly number list.odt");
    native.open(readonly, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_VERIFY(!context.isEmpty());
    const auto row = context.last();
    const auto paragraph = QJsonDocument::fromJson(row[1].toByteArray())
                               .object().value("content").toString();
    const int cursor = row[2].toInt();
    native.command(".uno:NumberingStart", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    native.applyListAction(".uno:NumberingStart", paragraph, cursor, cursor,
                           1, 77, 992);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QCOMPARE(unchanged.size(), 2);
    QVERIFY(!results.last()[4].toBool() &&
            !results.last()[5].toString().isEmpty());
    const auto after = work.path() + "/list native readonly after.odt";
    native.save(after, 700);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[2].toBool());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                  after, "baseline"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void textCaseWorkflow() {
    open("text case validation.odt");
    auto *upper = commands->get("writer.changeCaseUpper");
    auto *lower = commands->get("writer.changeCaseLower");
    QVERIFY(upper && lower && upper->uno == ".uno:ChangeCaseToUpper" &&
            lower->uno == ".uno:ChangeCaseToLower");
    QVERIFY(!upper->checkable && !lower->checkable &&
            !upper->requiresValue && !lower->requiresValue);
    QTRY_VERIFY(session->textCaseAvailable() && upper->enabled && lower->enabled);
    QVERIFY(!upper->stateObserved && !lower->stateObserved);

    // Raw UNO dispatch cannot bypass the typed epoch/context contract.
    session->command(upper->uno);
    QVERIFY(session->error().contains("typed text-case API"));
    QVERIFY(!session->dirty());

    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    const auto select = [&](const QString &text) {
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid());
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    select("MiXeD 中文 LinkText");
    const auto original = session->surroundingText();
    QCOMPARE(original, QString("MiXeD 中文 LinkText SUF"));
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->changeTextCase(upper->uno, epoch - 1, generation));
    QVERIFY(!session->changeTextCase(upper->uno, epoch, generation - 1));

    QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
    QVERIFY(commands->trigger(upper->id));
    QVERIFY(session->textCasePending());
    QVERIFY(!session->changeTextCase(upper->uno, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[3].toBool());
    QVERIFY2(finished.last()[4].toString().isEmpty(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    const QString upperParagraph = "MIXED 中文 LINKTEXT SUF";
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto saveAndVerify = [&](const QString &expected) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                    owned, expected});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    saveAndVerify(upperParagraph);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QVERIFY(!session->dirty());

    select("MIXED 中文 LINKTEXT");
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last()[3].toBool());
    barrier();
    const QString lowerParagraph = "mixed 中文 linktext SUF";
    QTRY_COMPARE(session->surroundingText(), lowerParagraph);
    saveAndVerify(lowerParagraph);

    // A collapsed caret transforms the current word through the same API.
    select("mixed 中文 linktext");
    QVERIFY(commands->trigger(upper->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    saveAndVerify(upperParagraph);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000); // Ctrl+Home: first paragraph, first word.
    key(1027);          // Right: collapsed caret inside the current word.
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    barrier();
    const QString collapsedParagraph = "mixed 中文 LINKTEXT SUF";
    QTRY_COMPARE(session->surroundingText(), collapsedParagraph);
    saveAndVerify(collapsedParagraph);

    // Core deliberately reports a successful, modified no-op on an already
    // lowercase current word. Preserve that native dirty signal.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 5, 10000);
    barrier();
    QCOMPARE(session->surroundingText(), collapsedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    saveAndVerify(collapsedParagraph);

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->textCaseAvailable() && !upper->enabled && !lower->enabled);
    QVERIFY(!session->changeTextCase(lower->uno, session->documentEpoch(),
                                    session->textContextGeneration()));
    session->command(lower->uno);
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void textCaseExtendedModesWorkflow() {
    open("text case validation.odt");
    auto *cycle = commands->get("writer.changeCaseCycle");
    auto *sentence = commands->get("writer.changeCaseSentence");
    auto *title = commands->get("writer.changeCaseTitle");
    auto *toggle = commands->get("writer.changeCaseToggle");
    QVERIFY(cycle && sentence && title && toggle);
    QCOMPARE(cycle->uno, QString(".uno:ChangeCaseRotateCase"));
    QCOMPARE(cycle->shortcut, QString("Shift+F3"));
    QCOMPARE(sentence->uno, QString(".uno:ChangeCaseToSentenceCase"));
    QCOMPARE(sentence->shortcut, QString());
    QCOMPARE(title->uno, QString(".uno:ChangeCaseToTitleCase"));
    QCOMPARE(title->shortcut, QString());
    QCOMPARE(toggle->uno, QString(".uno:ChangeCaseToToggleCase"));
    QCOMPARE(toggle->shortcut, QString());
    for (auto *cmd : {cycle, sentence, title, toggle}) {
      QVERIFY(!cmd->checkable && !cmd->requiresValue && !cmd->stateObserved);
      QTRY_VERIFY(session->textCaseAvailable() && cmd->enabled);
      session->command(cmd->uno);
      QVERIFY(session->error().contains("typed text-case API"));
      QVERIFY(!session->dirty());
    }

    const auto select = [&](const QString &text) {
      QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid());
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    const auto saveAndVerify = [&](const QString &expectedFirst,
                                   const QString &expectedSecond =
                                       QStringLiteral("Second PaRaGraph.")) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                    owned, expectedFirst, expectedSecond});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };

    const QString originalFirst = QStringLiteral("MiXeD 中文 LinkText SUF");
    struct SelectionCase {
      const char *id;
      QString expectedFirst;
    };
    const QList<SelectionCase> selectionCases = {
        {"writer.changeCaseSentence", QStringLiteral("Mixed 中文 linktext SUF")},
        {"writer.changeCaseTitle", QStringLiteral("Mixed 中文 Linktext SUF")},
        {"writer.changeCaseToggle", QStringLiteral("mIxEd 中文 lINKtEXT SUF")},
    };
    for (const auto &item : selectionCases) {
      open("text case validation.odt");
      QTRY_VERIFY(session->textCaseAvailable());
      select("MiXeD 中文 LinkText");
      QCOMPARE(session->surroundingText(), originalFirst);
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger(item.id));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      QVERIFY2(finished.last()[4].toString().isEmpty(),
               qPrintable(finished.last()[4].toString()));
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), originalFirst);
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      saveAndVerify(item.expectedFirst);
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QVERIFY(!session->dirty());
    }

    // Cycle Case multi-step selection rotation and step-by-step Undo unwind.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    select("MiXeD 中文 LinkText");
    const QStringList expectedCycle = {
        QStringLiteral("Mixed 中文 Linktext SUF"),
        QStringLiteral("Mixed 中文 linktext SUF"),
        QStringLiteral("MIXED 中文 LINKTEXT SUF"),
        QStringLiteral("mixed 中文 linktext SUF"),
        QStringLiteral("Mixed 中文 Linktext SUF"),
    };
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      for (int step = 0; step < expectedCycle.size(); ++step) {
        QVERIFY(commands->trigger("writer.changeCaseCycle"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), step + 1, 10000);
        QVERIFY2(finished.last()[3].toBool(),
                 qPrintable(finished.last()[4].toString()));
        barrier();
        QTRY_COMPARE(session->surroundingText(), expectedCycle[step]);
        QTRY_VERIFY(commands->get("edit.undo")->enabled);
      }
      for (int step = expectedCycle.size() - 1; step >= 0; --step) {
        QVERIFY(commands->trigger("edit.undo"));
        barrier();
        const QString expectedUndo =
            step == 0 ? originalFirst : expectedCycle[step - 1];
        QTRY_COMPARE(session->surroundingText(), expectedUndo);
      }
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), expectedCycle.size() + 1, 10000);
      barrier();
      // SwTextShell::m_aRotateCase advances sequentially from Sentence (step 1).
      QTRY_COMPARE(session->surroundingText(), expectedCycle[1]);
      saveAndVerify(expectedCycle[1]);
    }

    // Collapsed caret inside first word: Sentence case expands to sentence.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1028 | 0x2000); // Ctrl+Home
    key(1027);          // Right inside MiXeD
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseSentence"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      barrier();
      const QString sentenceParagraph = QStringLiteral("Mixed 中文 linktext suf");
      QTRY_COMPARE(session->surroundingText(), sentenceParagraph);
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), originalFirst);
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), sentenceParagraph);
      saveAndVerify(sentenceParagraph);
    }

    // Collapsed caret inside first word: Cycle Case selects word and skips Sentence case.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->textCaseAvailable());
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      const QStringList wordCycle = {
          QStringLiteral("Mixed 中文 LinkText SUF"),
          QStringLiteral("MIXED 中文 LinkText SUF"),
          QStringLiteral("mixed 中文 LinkText SUF"),
          QStringLiteral("Mixed 中文 LinkText SUF"),
      };
      for (int step = 0; step < wordCycle.size(); ++step) {
        QVERIFY(commands->trigger("writer.changeCaseCycle"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), step + 1, 10000);
        QVERIFY2(finished.last()[3].toBool(),
                 qPrintable(finished.last()[4].toString()));
        barrier();
        QTRY_COMPARE(session->surroundingText(), wordCycle[step]);
        QVERIFY(session->textSelectionValid());
        QCOMPARE(session->cursorPosition(), 5);
        QCOMPARE(session->anchorPosition(), 0);
      }
      saveAndVerify(wordCycle.last());
    }

    // No-op Capitalize Every Word on already title-cased word ("Mixed") keeps Undo empty.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->textCaseAvailable());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseTitle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      barrier();
      QCOMPARE(session->surroundingText(), QStringLiteral("Mixed 中文 LinkText SUF"));
      QTRY_VERIFY(!commands->get("edit.undo")->enabled);
      QVERIFY(!session->dirtyStateUnknown());
    }

    // Collapsed caret strictly outside a word (inside trailing spaces) causes Core
    // ChangeCaseRotateCase to return success:false without blocking or dirtying.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1029 | 0x2000); // Ctrl+End
    session->paste(QStringLiteral("   "));
    barrier();
    {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
    }
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    key(1026); // Left: strictly inside trailing spaces
    QTRY_VERIFY(session->textCaseAvailable() && !session->dirty());
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(!finished.last()[3].toBool());
      QCOMPARE(finished.last()[4].toString(),
               QStringLiteral("LibreOffice rejected text-case conversion"));
      barrier();
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled);
      QVERIFY(session->textCaseAvailable());
      // Moving back into "MiXeD" still succeeds without quarantine.
      key(1028 | 0x2000);
      key(1027);
      QTRY_VERIFY(session->textCaseAvailable());
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[4].toString()));
    }

    // Multi-paragraph edit.selectAll converts both paragraphs and preserves ODF formatting.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    {
      QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseUpper"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[4].toString()));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("SECOND PARAGRAPH."));
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("Second PaRaGraph."));
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("SECOND PARAGRAPH."));
      saveAndVerify(QStringLiteral("MIXED 中文 LINKTEXT SUF"),
                    QStringLiteral("SECOND PARAGRAPH."));
    }

    // LoadReadonly keeps all four new actions disabled and file bytes unchanged.
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->textCaseAvailable());
    for (auto *cmd : {commands->get("writer.changeCaseCycle"),
                      commands->get("writer.changeCaseSentence"),
                      commands->get("writer.changeCaseTitle"),
                      commands->get("writer.changeCaseToggle")}) {
      QVERIFY(cmd && !cmd->enabled);
      QVERIFY(!session->changeTextCase(cmd->uno, session->documentEpoch(),
                                       session->textContextGeneration()));
      session->command(cmd->uno);
      QVERIFY(session->error().contains("typed text-case API"));
      QVERIFY(!session->dirty());
    }
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void textCaseCrashRecovery() {
    open("text case validation.odt");
    key(1029 | 0x2000);
    QTRY_VERIFY(session->textCaseAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
    QVERIFY(session->changeTextCase(".uno:ChangeCaseToUpper",
                                    session->documentEpoch(),
                                    session->textContextGeneration()));
    QVERIFY(session->textCasePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toString().isEmpty());
    QVERIFY(!session->textCasePending() && !session->textCaseAvailable());
    const auto recovered = work.path() + "/text case recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void specialCharacterWorkflow() {
    open("text case validation.odt");
    auto *action = commands->get("writer.insertSpecialCharacter");
    QVERIFY(action && action->uno == ".uno:InsertSymbol" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->specialCharacterAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked && action->value.isEmpty());

    // Neither the mutation command nor the native-dialog controller may
    // bypass the typed epoch/selection contract.
    for (const auto &uno : {QString(".uno:InsertSymbol"),
                            QString(".uno:CharmapControl")}) {
      session->command(uno);
      QVERIFY(session->error().contains("typed special-character API"));
      QVERIFY(!session->dirty());
    }
    const auto epoch = session->documentEpoch();
    const auto initialGeneration = session->textContextGeneration();
    QVERIFY(!session->insertSpecialCharacter("", "", epoch,
                                             initialGeneration));
    QVERIFY(!session->insertSpecialCharacter("\n", "", epoch,
                                             initialGeneration));
    QVERIFY(!session->insertSpecialCharacter("\u03a9", "Missing Font 123", epoch,
                                             initialGeneration));
    QVERIFY(!session->dirty());

    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    const auto select = [&](const QString &text) {
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid() &&
                  session->specialCharacterAvailable());
      QCOMPARE(session->hyperlinkSelectionText(), text);
    };
    select("MiXeD");
    const auto original = session->surroundingText();
    QCOMPARE(original, QString("MiXeD 中文 LinkText SUF"));
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertSpecialCharacter("中Ω", "", epoch - 1,
                                             generation));
    QVERIFY(!session->insertSpecialCharacter("中Ω", "", epoch,
                                             generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::specialCharacterFinished);
    QVERIFY(session->insertSpecialCharacter("中Ω", "", epoch, generation));
    QVERIFY(session->specialCharacterPending() && !action->enabled);
    QVERIFY(!session->insertSpecialCharacter("✓", "", epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    const QString replaced = "中Ω 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), replaced);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replaced);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);

    // A collapsed caret and an optional available font exercise the exact
    // Symbols:string / FontName:string contract. Writer scopes the font to
    // the inserted run and keeps surrounding direct formatting intact.
    key(1028 | 0x2000); // Ctrl+Home
    key(1027);          // after M
    key(1027);          // after Mi
    QTRY_VERIFY(session->specialCharacterAvailable() &&
                session->cursorPosition() == 2 &&
                session->anchorPosition() == 2);
    QVERIFY(session->fontFamilies().contains("Liberation Mono"));
    const auto collapsedGeneration = session->textContextGeneration();
    QVERIFY(session->insertSpecialCharacter("Ω✓", "Liberation Mono",
                                             epoch, collapsedGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    const QString inserted = "MiΩ✓XeD 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), inserted);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), inserted);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                     "/verify_special_character.py"),
                  owned, inserted, QString("Ω✓"),
                  QString("Liberation Mono")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), inserted);
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->specialCharacterAvailable() && !action->enabled);
    QVERIFY(!session->insertSpecialCharacter(
        "Ω", "", session->documentEpoch(),
        session->textContextGeneration()));
    session->command(".uno:InsertSymbol");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void specialCharacterCrashRecovery() {
    open("text case validation.odt");
    key(1028 | 0x2000);
    key(1027);
    key(1027);
    QTRY_VERIFY(session->specialCharacterAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::specialCharacterFinished);
    QVERIFY(session->insertSpecialCharacter(
        "Ω", "", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->specialCharacterPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[5].toString().isEmpty());
    QVERIFY(!session->specialCharacterPending() &&
            !session->specialCharacterAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = work.path() + "/special character recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->specialCharacterAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void tableCaptionWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+End: controlled collapsed insertion cursor.
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableCaptionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    QVERIFY(session->insertTable(2, 2, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->uno == ".uno:InsertCaptionDialog" &&
            !action->checkable && !action->requiresValue && action->enabled);

    const auto savePhase = [&](const QString &phase, QStringList &snapshots) {
      const auto before = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), before + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/table-caption-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    QStringList snapshots;
    savePhase("baseline", snapshots);

    session->command(".uno:InsertCaptionDialog");
    QVERIFY(session->tableCaptionError().contains("typed caption API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto tableGeneration = session->tableContextGeneration();
    QVERIFY(tableGeneration > 0);
    QVERIFY(!session->insertTableCaption("", epoch, generation,
                                         tableGeneration));
    QVERIFY(!session->insertTableCaption(QString(257, 'x'), epoch, generation,
                                         tableGeneration));
    QVERIFY(!session->insertTableCaption("two\nlines", epoch, generation,
                                         tableGeneration));
    QVERIFY(!session->insertTableCaption("stale epoch", epoch - 1,
                                         generation, tableGeneration));
    QVERIFY(!session->insertTableCaption("stale text", epoch,
                                         generation - 1, tableGeneration));
    QVERIFY(!session->insertTableCaption("stale table", epoch, generation,
                                         tableGeneration - 1));
    QVERIFY(!session->dirty());

    key(1282); // Move to the next real cell and invalidate both contexts.
    QTRY_VERIFY_WITH_TIMEOUT(
        session->tableContextGeneration() != tableGeneration, 10000);
    QVERIFY(!session->insertTableCaption(
        "stale cell", session->documentEpoch(),
        session->textContextGeneration(), tableGeneration));
    QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);

    const QString caption = QStringLiteral("Example caption 中文");
    const auto requestEpoch = session->documentEpoch();
    const auto requestGeneration = session->textContextGeneration();
    const auto requestTableGeneration = session->tableContextGeneration();
    QVERIFY(session->insertTableCaption(caption, requestEpoch,
                                         requestGeneration,
                                         requestTableGeneration));
    QVERIFY(session->tableCaptionPending() && session->dirty());
    QVERIFY(!session->insertTableCaption(caption, requestEpoch,
                                          requestGeneration,
                                          requestTableGeneration));
    QVERIFY(!action->enabled);
    const auto saveWhilePending = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveWhilePending + 1, 3000);
    QVERIFY(!saved.last()[0].toBool());
    session->command(".uno:Undo");
    QVERIFY(session->tableCaptionError().contains("finish"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QCOMPARE(finished.last()[0].toULongLong(), requestEpoch);
    QCOMPARE(finished.last()[1].toULongLong(), requestGeneration);
    QCOMPARE(finished.last()[2].toULongLong(), requestTableGeneration);
    QCOMPARE(finished.last()[3].toString(), caption);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    QVERIFY(!session->tableCaptionPending() && session->dirty() &&
            !session->dirtyStateUnknown());
    savePhase("applied", snapshots);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(session->dirty());
    savePhase("undone", snapshots);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QVERIFY(session->dirty());
    savePhase("redone", snapshots);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/table-caption-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList oracleArguments{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_table_caption.py")};
    oracleArguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/table-caption-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    emit session->commandState(".uno:InsertCaptionDialog", "enabled");
    QVERIFY(!session->tableCaptionAvailable() && !action->enabled);
    QVERIFY(!session->insertTableCaption(
        "readonly", session->documentEpoch(),
        session->textContextGeneration(), session->tableContextGeneration()));
    session->command(".uno:InsertCaptionDialog");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void tableCaptionCrashRecovery() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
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
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
#ifdef Q_OS_UNIX
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/table-caption-recovery.odt";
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
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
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
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
#ifdef Q_OS_UNIX
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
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
  void imageCaptionWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+End.
    const auto png = work.path() + "/caption selected image 中文.png";
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(26, 115, 232));
    for (int y = 0; y < image.height(); ++y)
      for (int x = image.width() / 2; x < image.width(); ++x)
        image.setPixelColor(x, y, QColor(244, 180, 0));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::imageCaptionFinished);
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
    QTRY_VERIFY_WITH_TIMEOUT(session->imageCaptionAvailable(), 10000);
    QVERIFY(!session->tableCaptionAvailable());
    QCOMPARE(session->captionTarget(), QStringLiteral("image"));
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->enabled &&
            action->uno == ".uno:InsertCaptionDialog");
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto before = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), before + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/image-caption-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    savePhase("baseline");

    session->command(".uno:InsertCaptionDialog");
    QVERIFY(session->imageCaptionError().contains("typed caption API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto id = session->graphicSelectionId();
    const auto generation = session->graphicSelectionGeneration();
    QVERIFY(!id.isEmpty() && generation);
    QVERIFY(!session->insertImageCaption("stale epoch", epoch - 1, id,
                                         generation));
    QVERIFY(!session->insertImageCaption("stale image", epoch,
                                         id + "-stale", generation));
    QVERIFY(!session->insertImageCaption("stale generation", epoch, id,
                                         generation + 1));
    QVERIFY(!session->dirty());

    const QString caption = QStringLiteral("Selected image 中文");
    QVERIFY(session->insertImageCaption(caption, epoch, id, generation));
    QVERIFY(session->imageCaptionPending() && session->dirty());
    QVERIFY(!session->insertImageCaption(caption, epoch, id, generation));
    QVERIFY(!action->enabled);
    const auto saveWhilePending = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveWhilePending + 1, 3000);
    QVERIFY(!saved.last()[0].toBool());
    session->command(".uno:Undo");
    QVERIFY(session->imageCaptionError().contains("finish"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QCOMPARE(finished.last()[0].toULongLong(), epoch);
    QCOMPARE(finished.last()[1].toULongLong(), generation);
    QCOMPARE(finished.last()[2].toString(), id);
    QCOMPARE(finished.last()[3].toString(), caption);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QVERIFY(!session->imageCaptionPending() && session->dirty() &&
            !session->dirtyStateUnknown());
    savePhase("applied");

    from = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    savePhase("undone");
    from = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    savePhase("redone");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/image-caption-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList arguments{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_image_caption.py"), caption};
    arguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), arguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readonly = work.path() + "/image-caption-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    emit session->commandState(".uno:InsertCaptionDialog", "enabled");
    QVERIFY(!session->imageCaptionAvailable() && !action->enabled);
    QVERIFY(!session->insertImageCaption("readonly", session->documentEpoch(),
                                         id, generation));
    session->command(".uno:InsertCaptionDialog");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void imageCaptionCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    const auto png = work.path() + "/caption crash image.png";
    QImage image(120, 80, QImage::Format_ARGB32);
    image.fill(QColor(23, 158, 86));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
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
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/image-caption-recovery.odt";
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
    const auto png = work.path() + "/caption late image.png";
    QImage image(120, 80, QImage::Format_ARGB32);
    image.fill(QColor(219, 68, 55));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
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
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
    QSignalSpy finished(session.get(),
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
  void tableOfContentsWorkflow() {
    open("table of contents validation.odt");
    auto *action = commands->get("writer.insertTableOfContents");
    QVERIFY(action && action->uno == ".uno:InsertMultiIndex" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->tableOfContentsAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked && action->value.isEmpty());

    session->command(".uno:InsertMultiIndex");
    QVERIFY(session->error().contains("typed table-of-contents API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertTableOfContents(epoch - 1, generation));
    QVERIFY(!session->insertTableOfContents(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(epoch, generation));
    QVERIFY(session->tableOfContentsPending() && session->dirty());
    QVERIFY(!session->insertTableOfContents(epoch, generation));
    QVERIFY(!action->enabled);
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for table-of-contents insertion"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    barrier();
    QTRY_VERIFY(!session->tableOfContentsPending() && session->dirty() &&
                !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/toc-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    savePhase("inserted");
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    savePhase("undone");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    savePhase("redone");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/toc-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList oracleArguments{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_table_of_contents.py")};
    oracleArguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly table of contents.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->tableOfContentsAvailable() && !action->enabled);
    QVERIFY(!session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    session->command(".uno:InsertMultiIndex");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void tableOfContentsUpdateWorkflow() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto generated = owned;
    session->close(true);

    const auto stale = work.path() + "/stale toc baseline 中文.odt";
    QProcess staleMaker;
    staleMaker.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS
                            "/make_stale_table_of_contents.py"),
         generated, stale});
    QVERIFY(staleMaker.waitForFinished(10000));
    QVERIFY2(staleMaker.exitStatus() == QProcess::NormalExit &&
                 staleMaker.exitCode() == 0,
             staleMaker.readAllStandardError().constData());
    owned = work.path() + "/stale toc live 中文.odt";
    QVERIFY(QFile::copy(stale, owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000); // Ctrl+Home enters the current table of contents.

    auto *action = commands->get("writer.updateTableOfContents");
    QVERIFY(action && action->uno == ".uno:UpdateCurIndex" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->tableOfContentsUpdateAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked &&
            action->value.isEmpty());

    session->command(".uno:UpdateCurIndex");
    QVERIFY(session->error().contains("typed table-of-contents update API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->updateTableOfContents(epoch - 1, generation));
    QVERIFY(!session->updateTableOfContents(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsUpdateFinished);
    QVERIFY(session->updateTableOfContents(epoch, generation));
    QVERIFY(session->tableOfContentsUpdatePending() && session->dirty());
    QVERIFY(!session->updateTableOfContents(epoch, generation));
    QVERIFY(!action->enabled);
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for table-of-contents update"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    barrier();
    QTRY_VERIFY(!session->tableOfContentsUpdatePending() && session->dirty() &&
                !session->dirtyStateUnknown());

    QStringList snapshots{stale};
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/toc-update-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    savePhase("updated");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    savePhase("undone");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    savePhase("redone");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/toc-update-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList oracleArguments{QStringLiteral(
        LM_TEST_SCRIPTS "/verify_table_of_contents_update.py")};
    oracleArguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    key(1027 | 0x2000); // Ctrl+End leaves the table of contents.
    QTRY_VERIFY(!session->tableOfContentsUpdateAvailable() && !action->enabled);
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsUpdateAvailable() && action->enabled);

    const auto readonly = work.path() + "/readonly updated toc.odt";
    QProcess copy;
    copy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", snapshots.at(3), readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY2(copy.exitCode() == 0, copy.readAllStandardError().constData());
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(!session->tableOfContentsUpdateAvailable() &&
                !action->enabled);
    QVERIFY(!session->updateTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    session->command(".uno:UpdateCurIndex");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void tableOfContentsUpdateCrashRecovery() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsUpdateFinished);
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
    const auto recovered = work.path() + "/toc update recovery.odt";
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
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsUpdateFinished);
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
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void fieldUpdateWorkflow() {
    open("field update validation.odt");
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto *action = commands->get("writer.updateFields");
    QVERIFY(action && action->uno == ".uno:UpdateFields" &&
            action->shortcut == "F9" && !action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY(session->fieldsUpdateAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked &&
            action->value.isEmpty());

    session->command(".uno:UpdateFields");
    QVERIFY(session->error().contains("typed Update Fields API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->updateFields(epoch - 1));
    QVERIFY(!session->dirty());

    // Seed exactly one ordinary edit so the update can prove it does not add
    // another history entry. The fixture itself owns a stale cached reference.
    session->command(".uno:GoToEndOfDoc");
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 'Z', 0);
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/fields-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
    };
    const auto verify = [&](const QString &path, const QString &target,
                            const QString &reference) {
      QProcess oracle;
      oracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_field_update.py"), path,
           "--target", target, "--reference", reference});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    // The package is still untouched: opening plus one in-memory edit must not
    // rewrite or auto-refresh its deliberately stale cached field.
    verify(owned, QStringLiteral("NewTarget"), QStringLiteral("Old target"));

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fieldsUpdateFinished);
    QVERIFY(commands->trigger("writer.updateFields"));
    QVERIFY(session->fieldsUpdatePending() && !action->enabled);
    QVERIFY(!session->updateFields(epoch));
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    const auto rejectedSaveCount = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), rejectedSaveCount + 1, 5000);
    QVERIFY(!saved.last()[0].toBool() && session->fieldsUpdatePending());
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for field update"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[1].toBool(),
             qPrintable(finished.last()[2].toString()));
    barrier();
    QTRY_VERIFY(!session->fieldsUpdatePending() && session->dirty() &&
                !session->dirtyStateUnknown());
    savePhase("updated");
    const auto updated = work.path() + "/fields-updated.odt";
    verify(updated, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    // Update Fields itself must not consume an Undo entry. The only Undo is
    // the controlled trailing character; refreshing preserves the native stack.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                commands->get("edit.redo")->enabled);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    savePhase("undone");
    const auto undone = work.path() + "/fields-undone.odt";
    verify(undone, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("redone");
    const auto redone = work.path() + "/fields-redone.odt";
    verify(redone, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/fields-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    verify(reopened, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    const auto readonly =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly field update.odt");
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!session->fieldsUpdateAvailable() && !action->enabled);
    QVERIFY(!session->updateFields(session->documentEpoch()));
    session->command(".uno:UpdateFields");
    QVERIFY(!session->dirty());
    session->close(true);
    QCOMPARE(bytes(readonly), readonlyBytes);
  }
  void fieldUpdateCrashRecovery() {
#ifdef Q_OS_UNIX
    open("field update validation.odt");
    QTRY_VERIFY(session->fieldsUpdateAvailable());
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fieldsUpdateFinished);
    QVERIFY(session->updateFields(session->documentEpoch()));
    QVERIFY(session->fieldsUpdatePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[1].toBool() &&
            !finished.last()[2].toString().isEmpty());
    QVERIFY(!session->fieldsUpdatePending() &&
            !session->fieldsUpdateAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = work.path() + "/field update recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->fieldsUpdateAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void fieldUpdateLateResult() {
#ifdef Q_OS_UNIX
    open("field update validation.odt");
    QTRY_VERIFY(session->fieldsUpdateAvailable());
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fieldsUpdateFinished);
    QVERIFY(session->updateFields(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 18000);
    QVERIFY(!finished.last()[1].toBool() &&
            finished.last()[2].toString().contains("timed out"));
    QVERIFY(session->dirty() && session->dirtyStateUnknown() &&
            !session->fieldsUpdateAvailable());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTest::qWait(2500);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->dirty() && !session->fieldsUpdateAvailable());
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void tableOfContentsEditWorkflow() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000); // Ctrl+Home enters the current table of contents.

    auto *action = commands->get("writer.editTableOfContents");
    QVERIFY(action && action->uno == ".uno:EditCurIndex" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->tableOfContentsEditAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked &&
            action->value.isEmpty());

    session->command(".uno:EditCurIndex");
    QVERIFY(session->error().contains("typed table-of-contents edit API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->editTableOfContents("", epoch, generation));
    QVERIFY(!session->editTableOfContents(QString(257, 'A'), epoch,
                                          generation));
    QVERIFY(!session->editTableOfContents("Line\nBreak", epoch, generation));
    QVERIFY(!session->editTableOfContents("Example", epoch - 1, generation));
    QVERIFY(!session->editTableOfContents("Example", epoch, generation - 1));
    QVERIFY(!session->dirty());

    const QString title = QString::fromUtf8("Example \"Contents\" \\ 中文");
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsEditFinished);
    QVERIFY(session->editTableOfContents(title, epoch, generation));
    QVERIFY(session->tableOfContentsEditPending() && session->dirty());
    QVERIFY(!session->editTableOfContents("Duplicate", epoch, generation));
    QVERIFY(!action->enabled);
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for table-of-contents edit"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QCOMPARE(finished.last()[2].toString(), title);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_VERIFY(!session->tableOfContentsEditPending() && session->dirty() &&
                !session->dirtyStateUnknown());

    QStringList snapshots;
    const auto baseline = work.path() + "/toc-edit-baseline.odt";
    // The on-disk document is still the saved pre-edit baseline.
    QVERIFY(QFile::copy(owned, baseline));
    snapshots.append(baseline);
    const auto snapshot = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/toc-edit-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    snapshot("edited");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    snapshot("undone");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    snapshot("redone");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/toc-edit-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList oracleArguments{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_table_of_contents_edit.py")};
    oracleArguments.append(snapshots);
    oracleArguments << "--expected" << title;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    key(1027 | 0x2000); // Ctrl+End leaves the table of contents.
    QTRY_VERIFY(!session->tableOfContentsEditAvailable() && !action->enabled);
    key(1028 | 0x2000);
    QTRY_VERIFY(session->tableOfContentsEditAvailable() && action->enabled);

    const auto readonly = work.path() + "/readonly toc edit.odt";
    QProcess copy;
    copy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", snapshots.at(3), readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY2(copy.exitCode() == 0, copy.readAllStandardError().constData());
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(!session->tableOfContentsEditAvailable() && !action->enabled);
    QVERIFY(!session->editTableOfContents(
        "Readonly", session->documentEpoch(),
        session->textContextGeneration()));
    session->command(".uno:EditCurIndex");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void tableOfContentsEditCrashRecovery() {
#ifdef Q_OS_UNIX
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsEditFinished);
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
    const auto recovered = work.path() + "/toc edit recovery.odt";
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
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsEditFinished);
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
    QSignalSpy protectedClose(session.get(),
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void tableOfContentsRemovalWorkflow() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000); // Ctrl+Home enters the current table of contents.

    auto *action = commands->get("writer.removeTableOfContents");
    QVERIFY(action && action->uno == ".uno:RemoveTableOf" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->tableOfContentsRemovalAvailable() &&
                session->tableOfContentsUpdateAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked &&
            action->value.isEmpty());

    session->command(".uno:RemoveTableOf");
    QVERIFY(session->error().contains("typed table-of-contents removal API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->removeTableOfContents(epoch - 1, generation));
    QVERIFY(!session->removeTableOfContents(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsRemovalFinished);
    QVERIFY(session->removeTableOfContents(epoch, generation));
    QVERIFY(session->tableOfContentsRemovalPending() && session->dirty());
    QVERIFY(!session->removeTableOfContents(epoch, generation));
    QVERIFY(!action->enabled);
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for table-of-contents removal"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    barrier();
    QTRY_VERIFY(!session->tableOfContentsRemovalPending() && session->dirty() &&
                !session->dirtyStateUnknown());
    QTRY_VERIFY(!session->tableOfContentsRemovalAvailable() &&
                !session->tableOfContentsUpdateAvailable() && !action->enabled);

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/toc-removal-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    // The current owned file is the saved pre-removal baseline.
    const auto baseline = work.path() + "/toc-removal-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    snapshots.append(baseline);
    snapshot("removed");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    snapshot("undone");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    snapshot("redone");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/toc-removal-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList oracleArguments{QStringLiteral(
        LM_TEST_SCRIPTS "/verify_table_of_contents_removal.py")};
    oracleArguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/readonly toc removal.odt";
    QProcess copy;
    copy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", snapshots.at(2), readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY2(copy.exitCode() == 0, copy.readAllStandardError().constData());
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(!session->tableOfContentsRemovalAvailable() &&
                !action->enabled);
    QVERIFY(!session->removeTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    session->command(".uno:RemoveTableOf");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void tableOfContentsRemovalCrashRecovery() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsRemovalFinished);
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
    const auto recovered = work.path() + "/toc removal recovery.odt";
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
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY(inserted.last()[2].toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
        session.get(), &lm::DocumentSession::tableOfContentsRemovalFinished);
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
    QSignalSpy protectedClose(session.get(),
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
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/toc recovery.odt";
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
  void formulaObjectWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home: controlled collapsed insertion cursor.
    auto *action = commands->get("writer.insertFormulaObject");
    QVERIFY(action && action->uno == ".uno:InsertObjectStarMath" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->formulaObjectAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked &&
            action->value.isEmpty());

    session->command(".uno:InsertObjectStarMath");
    QVERIFY(session->error().contains("typed Formula Object API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertFormulaObject(epoch - 1, generation));
    QVERIFY(!session->insertFormulaObject(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::formulaObjectFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy exported(session.get(), &lm::DocumentSession::exportedPdf);
    QVERIFY(session->insertFormulaObject(epoch, generation));
    QVERIFY(session->formulaObjectPending() && session->dirty());
    QVERIFY(!session->insertFormulaObject(epoch, generation));
    QVERIFY(!action->enabled);
    QVERIFY(!commands->get("file.save")->enabled &&
            !commands->get("file.saveAs")->enabled &&
            !commands->get("file.exportPdf")->enabled &&
            !commands->get("file.exportEpub")->enabled &&
            !commands->get("file.exportGeneric")->enabled);
    QVERIFY(!commands->get("writer.insertHyperlink")->enabled &&
            !commands->get("writer.insertTableOfContents")->enabled);
    auto pendingResultCount = saved.size();
    session->save();
    QTRY_COMPARE(saved.size(), pendingResultCount + 1);
    QVERIFY(!saved.last()[0].toBool() &&
            session->error().contains("Formula Object insertion"));
    pendingResultCount = saved.size();
    session->saveAs(QUrl::fromLocalFile(work.path() + "/pending.odt"),
                    "odt", epoch);
    QTRY_COMPARE(saved.size(), pendingResultCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    const auto exportResultCount = exported.size();
    session->exportPdf(QUrl::fromLocalFile(work.path() + "/pending.pdf"),
                       epoch);
    QTRY_COMPARE(exported.size(), exportResultCount + 1);
    QVERIFY(!exported.last()[0].toBool());
    session->command(".uno:Undo");
    QVERIFY(session->error().contains("Wait for Formula Object insertion"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(!session->formulaObjectPending() && session->dirty() &&
            !session->dirtyStateUnknown());

    // The official action leaves the native Math editor active. Escape exits
    // that editor before Writer-level Undo removes the embedded object.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = work.path() + "/formula-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
    };
    savePhase("inserted");
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    savePhase("undone");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    savePhase("redone");

    // Exercise real Formula input through the same extended-text-input path
    // used by ModernDocumentView, then save and reopen the ODF package.
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto edited = work.path() + "/formula-edited-source.odt";
    QVERIFY(QFile::copy(fixture, edited));
    owned = edited;
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->formulaObjectAvailable());
    const auto editedFinishedCount = finished.size();
    QVERIFY(session->insertFormulaObject(session->documentEpoch(),
                                         session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), editedFinishedCount + 1, 10000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    session->composition(LOK_EXT_TEXTINPUT, "E = m c^2");
    session->composition(LOK_EXT_TEXTINPUT_END, {});
    QTest::qWait(500);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
    barrier();
    savePhase("edited");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = work.path() + "/formula-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));
    snapshots.append(reopened);

    QProcess oracle;
    QStringList arguments{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_formula_object.py")};
    arguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), arguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = work.path() + "/formula-readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->formulaObjectAvailable() && !action->enabled);
    QVERIFY(!session->insertFormulaObject(
        session->documentEpoch(), session->textContextGeneration()));
    session->command(".uno:InsertObjectStarMath");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);

    // Discarding an unsaved Formula Object while its native Math editor is
    // still active must release that embedded context and permit a normal
    // document reopen. This is the product path behind Open/New/Close after
    // the unsaved-changes prompt, not merely test cleanup.
    const auto activeCloseSource =
        work.path() + "/formula-active-close-source.odt";
    QVERIFY(QFile::copy(fixture, activeCloseSource));
    session->open(QUrl::fromLocalFile(activeCloseSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->formulaObjectAvailable());
    QFile activeSource(activeCloseSource);
    QVERIFY(activeSource.open(QIODevice::ReadOnly));
    const auto activeSourceBytes = activeSource.readAll();
    activeSource.close();
    const auto activeFinishedCount = finished.size();
    QVERIFY(session->insertFormulaObject(session->documentEpoch(),
                                         session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), activeFinishedCount + 1, 10000);
    QVERIFY(finished.last()[2].toBool() && session->dirty());
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QVERIFY(activeSource.open(QIODevice::ReadOnly));
    QCOMPARE(activeSource.readAll(), activeSourceBytes);
    activeSource.close();

    session->open(QUrl::fromLocalFile(activeCloseSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->formulaObjectAvailable());
    const auto stopFinishedCount = finished.size();
    QVERIFY(session->insertFormulaObject(session->documentEpoch(),
                                         session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), stopFinishedCount + 1, 10000);
    QVERIFY(finished.last()[2].toBool() && session->dirty());
    session->stop(true);
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Stopped, 15000);
    QCOMPARE(session->engineProcessId(), qint64(0));
    QVERIFY(activeSource.open(QIODevice::ReadOnly));
    QCOMPARE(activeSource.readAll(), activeSourceBytes);
  }
  void formulaObjectCrashRecovery() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    QTRY_VERIFY(session->formulaObjectAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::formulaObjectFinished);
    QVERIFY(session->insertFormulaObject(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->formulaObjectPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toString().isEmpty());
    QVERIFY(!session->formulaObjectPending() &&
            !session->formulaObjectAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = work.path() + "/formula recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formulaObjectAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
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

    QSignalSpy finished(session.get(),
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

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
    QSignalSpy finished(session.get(),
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
    QSignalSpy finished(session.get(),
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
    const auto recovered = work.path() + "/language recovery.odt";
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
  void documentPropertiesWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("file.documentProperties");
    QVERIFY(action && action->uno == ".uno:SetDocumentProperties" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->documentPropertiesAvailable() && action->enabled);
    QSignalSpy requested(commands.get(),
                         &lm::CommandRegistry::documentPropertiesRequested);
    QVERIFY(commands->trigger("file.documentProperties"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(
        session.get(), &lm::DocumentSession::documentPropertiesPrepared);
    QSignalSpy updated(
        session.get(), &lm::DocumentSession::documentPropertiesUpdated);
    QVariantMap preparedData;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QVERIFY(session->requestDocumentProperties(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 10000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
    };
    prepare();
    QVERIFY(preparedData.contains("title") && preparedData.contains("subject"));
    const auto epoch = session->documentEpoch();
    const auto windowTitle = session->title();
    const auto documentUrl = session->documentUrl();
    const auto generation = session->textContextGeneration();
    const auto ticket = prepared.last()[2].toULongLong();
    QVERIFY(ticket);
    const bool undoBefore = commands->get("edit.undo")->enabled;
    const bool redoBefore = commands->get("edit.redo")->enabled;

    const auto rawArguments = QJsonDocument(QJsonObject{
        {"Comments", QJsonObject{{"type", "string"},
                                  {"value", "must not dispatch"}}}})
                                  .toJson(QJsonDocument::Compact);
    session->command(".uno:Comments", rawArguments);
    QVERIFY(!session->dirty());
    QVERIFY(session->documentPropertiesError().contains("typed"));
    QVERIFY(!session->updateDocumentProperties(
        QStringLiteral("Stale title"), QStringLiteral("Stale subject"),
        QStringLiteral("stale"), QStringLiteral("stale"), epoch,
        generation, ticket + 1));
    QVERIFY(!session->dirty());

    const QString title = QStringLiteral("Example Writer Title 中文");
    const QString subject = QStringLiteral("Example Writer Subject");
    const QString keywords = QStringLiteral("alpha, beta, 文档");
    const QString comments =
        QStringLiteral("Writer metadata description\n第二行");
    QVERIFY(!session->updateDocumentProperties(
        QStringLiteral("Unsupported\nTitle"), subject, keywords, comments,
        epoch, generation, ticket));
    QVERIFY(!session->dirty());
    QVERIFY(session->updateDocumentProperties(title, subject, keywords, comments,
                                              epoch, generation, ticket));
    QVERIFY(session->documentPropertiesPending() && session->dirty());
    QVERIFY(!session->documentPropertiesAvailable());
    QSignalSpy blockedSave(session.get(), &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedSave.size(), 1);
    QVERIFY(!blockedSave.last()[0].toBool());
    QVERIFY(session->documentPropertiesPending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 10000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(session->documentUrl(), documentUrl);
    QCOMPARE(session->title(), windowTitle);
    const auto confirmed = updated.last()[3].toMap();
    QCOMPARE(confirmed.value("title").toString(), title);
    QCOMPARE(confirmed.value("subject").toString(), subject);
    QCOMPARE(confirmed.value("keywords").toString(), keywords);
    QCOMPARE(confirmed.value("comments").toString(), comments);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());
    QCOMPARE(commands->get("edit.undo")->enabled, undoBefore);
    QCOMPARE(commands->get("edit.redo")->enabled, redoBefore);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_document_properties.py"),
                  owned, comments,
                  QStringLiteral("[\"alpha\", \"beta\", \"文档\"]"),
                  "--title", title, "--subject", subject});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    const auto reopened = preparedData;
    QCOMPARE(reopened.value("title").toString(), title);
    QCOMPARE(reopened.value("subject").toString(), subject);
    QCOMPARE(reopened.value("keywords").toString(), keywords);
    QCOMPARE(reopened.value("comments").toString(), comments);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto readonly = work.path() + "/properties readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->documentPropertiesAvailable() && action->enabled);
    prepare();
    const auto readOnlyData = preparedData;
    QCOMPARE(readOnlyData.value("title").toString(), title);
    QCOMPARE(readOnlyData.value("subject").toString(), subject);
    QCOMPARE(readOnlyData.value("keywords").toString(), keywords);
    QCOMPARE(readOnlyData.value("comments").toString(), comments);
    QVERIFY(!session->updateDocumentProperties(
        QStringLiteral("Read-only title"), subject, QStringLiteral("readonly"),
        comments, session->documentEpoch(),
        session->textContextGeneration(),
        prepared.last()[2].toULongLong()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    const auto updateTicket = prepared.last()[2].toULongLong();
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
  void paragraphIndentDialogWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.paragraphDialog");
    QVERIFY(action && action->uno == ".uno:ParagraphDialog" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->paragraphIndentsAvailable() && action->enabled);
    key(1028 | 0x2000); // Ctrl+Home, then enter the first paragraph.
    key(1027);
    key(1026 | 0x1000); // Shift+Left: selected paragraph state is not inferred.
    QTRY_VERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->requestParagraphIndents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
    key(1027); // Right: restore a collapsed caret in the current paragraph.
    QTRY_VERIFY(session->paragraphIndentsAvailable() && action->enabled);
    QSignalSpy requested(commands.get(),
                         &lm::CommandRegistry::paragraphDialogRequested);
    QVERIFY(commands->trigger("writer.paragraphDialog"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session.get(),
                       &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket && preparedData.value("unit") == "in");
    };
    prepare();
    const auto initial = preparedData;
    const double initialBefore = initial.value("beforeText").toDouble();
    const double initialAbove = initial.value("aboveParagraph").toDouble();
    const double initialBelow = initial.value("belowParagraph").toDouble();
    const int initialLineSpacing = initial.value("lineSpacingIndex").toInt();
    const int initialAlignment = initial.value("alignmentIndex").toInt();
    const bool initialHyphenate =
        initial.value("hyphenateAutomatically").toBool();
    const bool initialBreakEnabled = initial.value("breakEnabled").toBool();
    const int initialBreakType = initial.value("breakTypeIndex").toInt();
    const int initialBreakPosition =
        initial.value("breakPositionIndex").toInt();
    const bool initialAllowSplit =
        initial.value("allowSplitParagraph").toBool();
    const bool initialKeepNext =
        initial.value("keepWithNextParagraph").toBool();
    const bool initialOrphan = initial.value("orphanControl").toBool();
    const bool initialWidow = initial.value("widowControl").toBool();
    const double targetBefore = initialBefore + 0.5 <=
            initial.value("beforeMax").toDouble()
        ? initialBefore + 0.5 : initialBefore - 0.5;
    const double targetAbove = initialAbove + 0.08 <=
            initial.value("aboveMax").toDouble()
        ? initialAbove + 0.08 : qMax(initial.value("aboveMin").toDouble(),
                                    initialAbove - 0.08);
    const double targetBelow = initialBelow + 0.12 <=
            initial.value("belowMax").toDouble()
        ? initialBelow + 0.12 : qMax(initial.value("belowMin").toDouble(),
                                    initialBelow - 0.12);
    const int targetLineSpacing = initialLineSpacing == 3 ? 0 : 3;
    const int targetAlignment = initialAlignment == 2 ? 0 : 2;
    const bool targetHyphenate = !initialHyphenate;
    QVERIFY(!initialBreakEnabled);
    const bool targetBreakEnabled = true;
    const int targetBreakType = initialBreakType == 0 ? 1 : 0;
    const int targetBreakPosition = initialBreakPosition == 0 ? 1 : 0;
    const bool targetAllowSplit = !initialAllowSplit;
    const bool targetKeepNext = !initialKeepNext;
    const bool targetOrphan = !initialOrphan;
    const bool targetWidow = !initialWidow;

    session->command(".uno:LeftRightParaMargin",
                     R"({"LRSpace.TextLeftMargin":{"type":"long","value":1270}})");
    QVERIFY(session->paragraphIndentsError().contains("typed"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->updateParagraphIndentsAndSpacing(
        targetBefore, initial.value("afterText").toDouble(),
        initial.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());

    key(1027); // Move the real caret so the prepared generation becomes stale.
    QVERIFY(!session->updateParagraphIndentsAndSpacing(
        targetBefore, initial.value("afterText").toDouble(),
        initial.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto ticket = preparationTicket;
    const auto updateCount = updated.size();
    QVERIFY(session->updateParagraphIndentsAndSpacing(
        targetBefore, preparedData.value("afterText").toDouble(),
        preparedData.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, epoch, generation, ticket));
    QVERIFY(session->paragraphIndentsPending() && session->dirty() &&
            !session->paragraphIndentsAvailable());
    QSignalSpy blockedParagraphSave(session.get(),
                                    &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedParagraphSave.size(), 1);
    QVERIFY(!blockedParagraphSave.last()[0].toBool());
    QVERIFY(!session->savePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[2].toULongLong(), ticket);
    const auto applied = updated.last()[3].toMap();
    QVERIFY(qAbs(applied.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(applied.value("aboveParagraph").toDouble() - targetAbove) <
            0.006);
    QVERIFY(qAbs(applied.value("belowParagraph").toDouble() - targetBelow) <
            0.006);
    QCOMPARE(applied.value("lineSpacingIndex").toInt(), targetLineSpacing);
    QCOMPARE(applied.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(applied.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(applied.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(applied.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(applied.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(applied.value("allowSplitParagraph").toBool(), targetAllowSplit);
    QCOMPARE(applied.value("keepWithNextParagraph").toBool(), targetKeepNext);
    QCOMPARE(applied.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(applied.value("widowControl").toBool(), targetWidow);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() -
                 initialBefore) < 0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 initialAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 initialBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             initialLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), initialAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             initialHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(),
             initialBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), initialBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             initialBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             initialAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             initialKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), initialOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), initialWidow);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 targetAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 targetBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             targetLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             targetAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             targetKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), targetWidow);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess odfOracle;
    odfOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
         owned, QString::number(targetBefore, 'f', 4),
         QString::number(targetAbove, 'f', 4),
         QString::number(targetBelow, 'f', 4),
         QString::number(targetLineSpacing),
         QString::number(targetAlignment), targetHyphenate ? "1" : "0",
         targetBreakEnabled ? "1" : "0", QString::number(targetBreakType),
         QString::number(targetBreakPosition),
         targetAllowSplit ? "1" : "0", targetKeepNext ? "1" : "0",
         targetOrphan ? "1" : "0", targetWidow ? "1" : "0"});
    QVERIFY2(odfOracle.waitForFinished(10000),
             qPrintable(odfOracle.errorString()));
    QVERIFY2(odfOracle.exitStatus() == QProcess::NormalExit &&
                 odfOracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(odfOracle.readAllStandardError())));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 targetAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 targetBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             targetLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             targetAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             targetKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), targetWidow);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto readonly = work.path() + "/paragraph indents readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->requestParagraphIndents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    original.close();
    const auto crashTicket = preparationTicket;
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashCount = updated.size();
    QVERIFY(session->updateParagraphIndents(
        preparedData.value("beforeText").toDouble() + 0.25,
        preparedData.value("afterText").toDouble(),
        preparedData.value("firstLine").toDouble(),
        session->documentEpoch(), session->textContextGeneration(),
        crashTicket));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashCount + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->paragraphIndentsPending());
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    // SIGKILL leaves Core's lock file. The old identity must remain
    // non-editable until that lock is resolved outside the application.
    QTRY_COMPARE(states.value(".uno:EditDoc"), QString("false"));
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), originalBytes);
    unchanged.close();

    const auto recovered = work.path() +
        "/fresh paragraph indents recovery 中文.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    QVERIFY(action->enabled && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void paragraphProportionalSpacingWorkflow() {
    open();
    QSignalSpy prepared(session.get(), &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session.get(), &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap values;
    quint64 ticket = 0;
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      values = prepared.last()[3].toMap();
      ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket && !values.value("proportionalSpacing").toMap().isEmpty());
    };
    const auto request = [&](int percent, quint64 preparation) {
      return session->updateParagraphIndentsAndSpacing(
          values.value("beforeText").toDouble(), values.value("afterText").toDouble(),
          values.value("firstLine").toDouble(), values.value("aboveParagraph").toDouble(),
          values.value("belowParagraph").toDouble(), 4, values.value("alignmentIndex").toInt(),
          values.value("hyphenateAutomatically").toBool(), values.value("breakEnabled").toBool(),
          values.value("breakTypeIndex").toInt(), values.value("breakPositionIndex").toInt(),
          values.value("allowSplitParagraph").toBool(), values.value("keepWithNextParagraph").toBool(),
          values.value("orphanControl").toBool(), values.value("widowControl").toBool(),
          session->documentEpoch(), session->textContextGeneration(), preparation, percent);
    };
    const auto apply = [&](int percent, int mode) {
      const auto count = updated.size();
      QVERIFY(request(percent, ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(),
               qPrintable(updated.last()[5].toString()));
      const auto readback = updated.last()[3].toMap();
      QCOMPARE(readback.value("lineSpacingIndex").toInt(), mode);
      if (mode == 4)
        QCOMPARE(readback.value("proportionalSpacing").toMap().value("percent").toInt(),
                 percent);
      QVERIFY(session->dirty() && !session->recoveryRequired());
    };
    const auto saveAndVerify = [&](int percent) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
                    QStringLiteral("--proportional"), owned, QString::number(percent)});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(!request(301, ticket) && !request(137, ticket + 1));
    QVERIFY(!session->dirty() && updated.isEmpty());
    apply(137, 4);
    saveAndVerify(137);
    prepare();
    QVERIFY(!request(137, ticket) && !session->dirty());
    apply(143, 4);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(values.value("proportionalSpacing").toMap().value("percent").toInt(), 137);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(values.value("proportionalSpacing").toMap().value("percent").toInt(), 143);
    apply(115, 1);
    saveAndVerify(115);
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(values.value("lineSpacingIndex").toInt(), 1);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
  }
  void paragraphAbsoluteSpacingWorkflow_data() {
    QTest::addColumn<int>("mode");
    QTest::newRow("at-least") << 5;
    QTest::newRow("fixed") << 7;
  }

  void paragraphAbsoluteSpacingWorkflow() {
    QFETCH(int, mode);
    open();
    QSignalSpy prepared(session.get(), &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy changed(session.get(), &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap data;
    quint64 ticket = 0;
    const auto prepare = [&] {
      const auto before = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(session->documentEpoch(),
                                               session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), before + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
      data = prepared.last()[3].toMap();
      ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket && !data.value("absoluteSpacing").toMap().isEmpty());
    };
    const auto apply = [&](int length, quint64 requestedTicket, int percent = 0) {
      return session->updateParagraphIndentsAndSpacing(
          data.value("beforeText").toDouble(), data.value("afterText").toDouble(),
          data.value("firstLine").toDouble(), data.value("aboveParagraph").toDouble(),
          data.value("belowParagraph").toDouble(), mode, data.value("alignmentIndex").toInt(),
          data.value("hyphenateAutomatically").toBool(), data.value("breakEnabled").toBool(),
          data.value("breakTypeIndex").toInt(), data.value("breakPositionIndex").toInt(),
          data.value("allowSplitParagraph").toBool(), data.value("keepWithNextParagraph").toBool(),
          data.value("orphanControl").toBool(), data.value("widowControl").toBool(),
          session->documentEpoch(), session->textContextGeneration(), requestedTicket,
          percent, length);
    };
    const auto readback = [&](const QVariantMap &value, int expectedLength) {
      QCOMPARE(value.value("lineSpacingIndex").toInt(), mode);
      QCOMPARE(value.value("absoluteSpacing").toMap().value("hundredths").toInt(),
               expectedLength);
    };
    const auto save = [&](int length) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
                    QStringLiteral("--absolute"), owned, QString::number(mode),
                    QString::number(length)});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(!apply(28, ticket + 1));
    QVERIFY(!apply(28, ticket, 137));
    QVERIFY(!apply(-2, ticket));
    QVERIFY(!apply(data.value("absoluteSpacing").toMap().value("maximum").toInt() + 1,
                   ticket));
    if (mode == 7)
      QVERIFY(!apply(0, ticket));
    QVERIFY(changed.isEmpty() && !session->dirty());
    QVERIFY(apply(28, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(changed.size(), 1, 15000);
    QVERIFY2(changed.last()[4].toBool(), qPrintable(changed.last()[5].toString()));
    readback(changed.last()[3].toMap(), 28);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    save(28);

    prepare();
    readback(data, 28);
    QVERIFY(!apply(28, ticket));
    QVERIFY(!session->dirty());
    QVERIFY(apply(42, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(changed.size(), 2, 15000);
    QVERIFY2(changed.last()[4].toBool(), qPrintable(changed.last()[5].toString()));
    readback(changed.last()[3].toMap(), 42);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    readback(data, 28);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    readback(data, 42);
    save(42);
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    readback(data, 42);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
  }
  void paragraphTabStopWorkflow() {
    open();
    QSignalSpy prepared(session.get(),
                       &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session.get(),
                      &lm::DocumentSession::paragraphIndentsUpdated);
    quint64 ticket = 0;
    QVariantList positions;
    int limit = 0;
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      ticket = prepared.last()[2].toULongLong();
      const auto tabStops = prepared.last()[3].toMap().value("tabStops").toMap();
      positions = tabStops.value("positions").toList();
      limit = tabStops.value("maximumHundredths").toInt();
      QVERIFY(ticket && limit >= 200);
    };
    const auto apply = [&](int position, const QVariantList &expected) {
      const auto count = updated.size();
      QVERIFY(session->addParagraphTabStop(
          position, session->documentEpoch(), session->textContextGeneration(),
          ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(),
               qPrintable(updated.last()[5].toString()));
      QCOMPARE(updated.last()[2].toULongLong(), ticket);
      QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                   .value("positions").toList(), expected);
      QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
              !session->recoveryRequired());
    };
    const auto saveAndVerify = [&](const QStringList &expected) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   QStringList{QStringLiteral(LM_TEST_SCRIPTS
                                              "/verify_paragraph_tabs.py"),
                               owned} + expected);
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(positions.isEmpty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->addParagraphTabStop(0, epoch, generation, ticket));
    QVERIFY(!session->addParagraphTabStop(limit + 1, epoch, generation, ticket));
    QVERIFY(!session->addParagraphTabStop(125, epoch, generation, ticket + 1));
    key(1027);
    QTRY_VERIFY(session->textContextGeneration() != generation);
    QVERIFY(!session->addParagraphTabStop(125, epoch, generation, ticket));
    QVERIFY(!session->dirty() && updated.isEmpty());
    prepare();
    apply(125, {125});
    saveAndVerify({"1.25"});

    prepare();
    QCOMPARE(positions, QVariantList{125});
    QVERIFY(!session->addParagraphTabStop(
        125, session->documentEpoch(), session->textContextGeneration(),
        ticket));
    QVERIFY(!session->dirty());
    apply(200, (QVariantList{125, 200}));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(positions, QVariantList{125});
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    saveAndVerify({"1.25", "2"});

    const auto previousTicket = ticket;
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->addParagraphTabStop(250, epoch, generation, previousTicket));
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    const auto remove = [&](int position, quint64 token) {
      return session->removeParagraphTabStop(
          position, session->documentEpoch(), session->textContextGeneration(),
          token);
    };
    const auto applyRemoval = [&](int position, const QVariantList &expected) {
      const auto count = updated.size();
      QVERIFY(remove(position, ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
      QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                   .value("positions").toList(), expected);
      QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    };
    QVERIFY(!remove(150, ticket) && !remove(200, ticket + 1));
    QVERIFY(!session->dirty());
    applyRemoval(200, {125});
    saveAndVerify({"1.25"});

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(positions, QVariantList{125});
    applyRemoval(125, {});
    saveAndVerify({});
    session->open(QUrl::fromLocalFile(owned),true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    barrier();
    prepare();
    QVERIFY(positions.isEmpty() && !session->dirty());
    QVERIFY(!remove(125,ticket));
  }
  void pageColumnsWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.pageColumns");
    QVERIFY(action && action->uno == ".uno:FormatColumns" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->pageColumnsAvailable() && action->enabled);

    key(1028 | 0x2000); // Ctrl+Home, then use a collapsed text caret.
    key(1027);
    key(1026 | 0x1000); // Selected text is deliberately outside page-style v1.
    QTRY_VERIFY(!session->pageColumnsAvailable() && !action->enabled);
    QVERIFY(!session->requestPageColumns(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(session->pageColumnsAvailable() && action->enabled);

    QSignalSpy requested(commands.get(),
                         &lm::CommandRegistry::pageColumnsDialogRequested);
    QVERIFY(commands->trigger("writer.pageColumns"));
    QCOMPARE(requested.size(), 1);
    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::pageColumnsPrepared);
    QSignalSpy updated(session.get(),
                       &lm::DocumentSession::pageColumnsUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->pageColumnsAvailable(), 10000);
      QVERIFY(session->requestPageColumns(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket && lm::pageColumnsDataValid(preparedData));
    };
    prepare();
    const int initialCount = preparedData.value("count").toInt();
    QVERIFY(initialCount >= 1 && initialCount <= 3);
    const int targetCount = initialCount == 2 ? 3 : 2;
    QCOMPARE(preparedData.value("automaticWidth").toBool(), true);
    QVERIFY(!preparedData.value("applyLabel").toString().isEmpty());

    session->command(".uno:FormatColumns", {});
    QVERIFY(session->pageColumnsError().contains("typed"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());
    key(1027); // Invalidate the native generation before using the ticket.
    QVERIFY(!session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto updateCount = updated.size();
    QVERIFY(session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(session->pageColumnsPending() && session->dirty() &&
            !session->pageColumnsAvailable());
    QSignalSpy blockedSave(session.get(), &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedSave.size(), 1);
    QVERIFY(!blockedSave.last()[0].toBool() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("count").toInt(), targetCount);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    const auto baseline = work.path() + "/page-columns-baseline.odt";
    const auto applied = work.path() + "/page-columns-applied.odt";
    const auto undone = work.path() + "/page-columns-undone.odt";
    const auto redone = work.path() + "/page-columns-redone.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir().filePath("mixed script formatting.odt"),
                        baseline));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto saveSnapshot = [&](const QString &path) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QFile::remove(path);
      QVERIFY(QFile::copy(owned, path));
    };
    saveSnapshot(applied);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), initialCount);
    saveSnapshot(undone);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), targetCount);
    saveSnapshot(redone);

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), targetCount);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_page_columns.py"),
         baseline, QString::number(initialCount), applied,
         QString::number(targetCount), undone, QString::number(initialCount),
         redone, QString::number(targetCount), owned,
         QString::number(targetCount)});
    QVERIFY2(oracle.waitForFinished(10000), qPrintable(oracle.errorString()));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(oracle.readAllStandardError())));

    if (const auto evidence =
            qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {baseline, applied, undone, redone}) {
        const auto target = evidence + "/" + QFileInfo(path).fileName();
        QFile::remove(target);
        QVERIFY(QFile::copy(path, target));
      }
    }

    const auto readonly = work.path() + "/page columns readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->pageColumnsAvailable() && !action->enabled);
    QVERIFY(!session->requestPageColumns(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    const auto crashTarget = targetCount == 3 ? 2 : 3;
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashResults = updated.size();
    QVERIFY(session->updatePageColumns(
        crashTarget, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashResults + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->pageColumnsPending());
    const auto recovered = work.path() + "/page columns recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QTRY_VERIFY(session->pageColumnsAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void characterFormatDialogWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.characterDialog");
    QVERIFY(action && action->uno == ".uno:FontDialog" &&
            !action->checkable && !action->requiresValue);
    key(1028 | 0x2000); // Ctrl+Home.
    key(1027);          // Enter the first paragraph with a collapsed caret.
    QTRY_VERIFY(session->characterFormatAvailable() && action->enabled);
    QSignalSpy requested(commands.get(),
                         &lm::CommandRegistry::characterDialogRequested);
    QVERIFY(commands->trigger("writer.characterDialog"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::characterFormatPrepared);
    QSignalSpy updated(session.get(),
                       &lm::DocumentSession::characterFormatUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->characterFormatAvailable(), 10000);
      QVERIFY(session->requestCharacterFormat(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket &&
              lm::characterFormatDataValid(preparedData));
    };
    prepare();
    const auto initial = preparedData;
    const auto names = initial.value("fontNames").toStringList();
    const auto styles = initial.value("fontStyles").toStringList();
    const auto sizes = initial.value("fontSizes").toStringList();
    const auto strikeouts = initial.value("strikeouts").toStringList();
    const auto startBrackets = initial.value("startBrackets").toStringList();
    const auto endBrackets = initial.value("endBrackets").toStringList();
    const int targetName = names.indexOf("Liberation Mono");
    const int targetStyle = styles.indexOf("Bold");
    const int targetSize = sizes.indexOf("14 pt");
    const int targetStrikeout = strikeouts.indexOf("Single");
    const int targetStartBracket = startBrackets.indexOf("(");
    const int targetEndBracket = endBrackets.indexOf(")");
    QVERIFY2(targetName >= 0 && targetStyle >= 0 && targetSize >= 0 &&
                 targetStrikeout >= 0 && targetStartBracket >= 0 &&
                 targetEndBracket >= 0,
             "The pinned runtime omitted validated Character entries");

    QVERIFY(!session->updateCharacterFormat(
        targetName, targetStyle, targetSize, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());
    key(1027); // Invalidate the prepared native text generation.
    QVERIFY(!session->updateCharacterFormat(
        targetName, targetStyle, targetSize, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto ticket = preparationTicket;
    const auto updateCount = updated.size();
    QVERIFY(session->updateCharacterFormatWithAsianLayout(
        targetName, targetStyle, targetSize,
        initial.value("caseEffectIndex").toInt(),
        initial.value("reliefIndex").toInt(),
        initial.value("overlineIndex").toInt(), targetStrikeout,
        initial.value("underlineIndex").toInt(), true,
        initial.value("shadow").toBool(), initial.value("hidden").toBool(),
        initial.value("individualWords").toBool(), 1, 1, true, true, true,
        targetStartBracket, targetEndBracket, epoch, generation, ticket));
    QVERIFY(session->characterFormatPending() && session->dirty() &&
            !session->characterFormatAvailable());
    QSignalSpy blockedSave(session.get(), &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedSave.size(), 1);
    QVERIFY(!blockedSave.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[2].toULongLong(), ticket);
    const auto applied = updated.last()[3].toMap();
    QCOMPARE(applied.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(applied.value("fontStyle").toString(), QStringLiteral("Bold"));
    QCOMPARE(applied.value("fontSize").toString(), QStringLiteral("14 pt"));
    QCOMPARE(applied.value("strikeout").toString(), QStringLiteral("Single"));
    QVERIFY(applied.value("outline").toBool());
    QCOMPARE(applied.value("positionModeIndex").toInt(), 1);
    QCOMPARE(applied.value("rotationIndex").toInt(), 1);
    QVERIFY(applied.value("pairKerning").toBool());
    QVERIFY(applied.value("noHyphenation").toBool());
    QVERIFY(applied.value("twoLines").toBool());
    QCOMPARE(applied.value("startBracketIndex").toInt(), targetStartBracket);
    QCOMPARE(applied.value("endBracketIndex").toInt(), targetEndBracket);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QVERIFY(lm::characterFormatValuesEqual(preparedData, initial));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(preparedData.value("fontStyle").toString(),
             QStringLiteral("Bold"));
    QCOMPARE(preparedData.value("fontSize").toString(),
             QStringLiteral("14 pt"));
    QCOMPARE(preparedData.value("strikeout").toString(),
             QStringLiteral("Single"));
    QVERIFY(preparedData.value("outline").toBool());
    QCOMPARE(preparedData.value("positionModeIndex").toInt(), 1);
    QCOMPARE(preparedData.value("rotationIndex").toInt(), 1);
    QVERIFY(preparedData.value("pairKerning").toBool());
    QVERIFY(preparedData.value("noHyphenation").toBool());
    QVERIFY(preparedData.value("twoLines").toBool());
    QCOMPARE(preparedData.value("startBracketIndex").toInt(),
             targetStartBracket);
    QCOMPARE(preparedData.value("endBracketIndex").toInt(),
             targetEndBracket);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_character_format.py"),
                  owned});
    QVERIFY2(oracle.waitForFinished(10000),
             qPrintable(oracle.errorString()));
    QVERIFY2(oracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(oracle.readAllStandardError())));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(preparedData.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(preparedData.value("fontStyle").toString(),
             QStringLiteral("Bold"));
    QCOMPARE(preparedData.value("fontSize").toString(),
             QStringLiteral("14 pt"));
    QCOMPARE(preparedData.value("strikeout").toString(),
             QStringLiteral("Single"));
    QVERIFY(preparedData.value("outline").toBool());
    QCOMPARE(preparedData.value("positionModeIndex").toInt(), 1);
    QCOMPARE(preparedData.value("rotationIndex").toInt(), 1);
    QVERIFY(preparedData.value("pairKerning").toBool());
    QVERIFY(preparedData.value("noHyphenation").toBool());
    QVERIFY(preparedData.value("twoLines").toBool());
    QCOMPARE(preparedData.value("startBracketIndex").toInt(),
             targetStartBracket);
    QCOMPARE(preparedData.value("endBracketIndex").toInt(),
             targetEndBracket);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto readonly = work.path() + "/character format readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->characterFormatAvailable() && !action->enabled);
    QVERIFY(!session->requestCharacterFormat(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    original.close();
    const auto crashNames = preparedData.value("fontNames").toStringList();
    const auto crashStyles = preparedData.value("fontStyles").toStringList();
    const auto crashSizes = preparedData.value("fontSizes").toStringList();
    const int crashName = crashNames.indexOf("Liberation Serif");
    const int crashStyle = crashStyles.indexOf("Regular");
    const int crashSize = crashSizes.indexOf("12 pt");
    QVERIFY(crashName >= 0 && crashStyle >= 0 && crashSize >= 0);
    const auto crashTicket = preparationTicket;
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashCount = updated.size();
    QVERIFY(session->updateCharacterFormat(
        crashName, crashStyle, crashSize, session->documentEpoch(),
        session->textContextGeneration(), crashTicket));
    QVERIFY(session->characterFormatPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashCount + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->characterFormatPending());
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    // SIGKILL leaves Core's lock file. The old identity must remain
    // non-editable until that lock is resolved outside the application.
    QTRY_COMPARE(states.value(".uno:EditDoc"), QString("false"));
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!session->characterFormatAvailable() && !action->enabled);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), originalBytes);
    unchanged.close();

    const auto recovered = work.path() +
        "/fresh character format recovery \u4e2d\u6587.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->characterFormatAvailable());
    QVERIFY(action->enabled && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void characterFormatPreservesUnlistedSize() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    key(1027);
    key(1027 | 0x1000 | 0x2000); // Ctrl+Shift+Right selects the current word.
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(commands->get("writer.fontSize")->enabled);
    QVERIFY(commands->setValue("writer.fontSize", "18.5"));
    barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));

    QSignalSpy prepared(session.get(), &lm::DocumentSession::characterFormatPrepared);
    QSignalSpy updated(session.get(), &lm::DocumentSession::characterFormatUpdated);
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY(session->characterFormatAvailable());
      QVERIFY(session->requestCharacterFormat(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      const auto values = prepared.last()[3].toMap();
      QCOMPARE(values.value("fontSize").toString(), QString("18.5 pt"));
      QCOMPARE(values.value("fontSizeIndex").toInt(), -1);
      QVERIFY(!values.value("fontSizes").toStringList().contains("18.5 pt"));
    };
    prepare();
    const auto initial = prepared.last()[3].toMap();
    const auto styles = initial.value("fontStyles").toStringList();
    const auto bold = styles.indexOf("Bold");
    QVERIFY(bold >= 0 && bold != initial.value("fontStyleIndex").toInt());
    QVERIFY(session->updateCharacterFormat(
        initial.value("fontNameIndex").toInt(), bold, -1,
        session->documentEpoch(), session->textContextGeneration(),
        prepared.last()[2].toULongLong()));
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 30000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("fontSize").toString(),
             QString("18.5 pt"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle"),
             initial.value("fontStyle"));
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle").toString(),
             QString("Bold"));

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    key(1028 | 0x2000);
    key(1027);
    key(1027 | 0x1000 | 0x2000);
    QTRY_VERIFY(session->textSelectionValid() && !session->dirty());
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle").toString(),
             QString("Bold"));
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
          auto cfg = lm::RuntimeConfig::discover();
          cfg.profile = work.path() + "/profile-onlineAutoFormatWorkflow";
          session = std::make_unique<lm::DocumentSession>(cfg);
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
        QSignalSpy restoreSpy(session.get(),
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
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy finished(session.get(),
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
    const auto secondCopy = work.path() + "/autocorrect-epoch2.odt";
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
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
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
    const auto png = work.path() + "/autocorrect-graphic.png";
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
    const auto readonly = work.path() + "/readonly-autocorrect.odt";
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

#ifdef Q_OS_UNIX
    // Crash recovery (SIGSTOP/SIGKILL while toggle pending).
    const auto crashCopy = work.path() + "/autocorrect-crash-recovery.odt";
    QVERIFY(QFile::copy(owned, crashCopy));
    session->open(QUrl::fromLocalFile(crashCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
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

    const auto recoveryCopy = work.path() + "/autocorrect-post-crash.odt";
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
  void listStructureWorkflow() {
    const auto createFixtures = [&](const QString &writablePath,
                                    const QString &readonlyPath) {
      const QString script = QStringLiteral(
          "import sys\n"
          "from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED\n"
          "w, r = sys.argv[1], sys.argv[2]\n"
          "b_levels = ''.join(f'<text:list-level-style-bullet text:level=\"{i}\" text:bullet-char=\"•\"/>' for i in range(1, 11))\n"
          "n_levels = ''.join(f'<text:list-level-style-number text:level=\"{i}\" style:num-format=\"1\" style:num-suffix=\".\"/>' for i in range(1, 11))\n"
          "deep_open = '<text:list><text:list-item>' * 8\n"
          "deep_close = '</text:list-item></text:list>' * 8\n"
          "content = ('<?xml version=\"1.0\" encoding=\"UTF-8\"?>'\n"
          " '<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" '\n"
          " 'xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" '\n"
          " 'xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" office:version=\"1.3\">'\n"
          " '<office:automatic-styles>'\n"
          " f'<text:list-style style:name=\"LMBulletLevels\">{b_levels}</text:list-style>'\n"
          " f'<text:list-style style:name=\"LMNumberLevels\">{n_levels}</text:list-style>'\n"
          " '</office:automatic-styles><office:body><office:text>'\n"
          " '<text:p>PLAIN_P1</text:p>'\n"
          " '<text:list text:style-name=\"LMBulletLevels\"><text:list-item><text:p>BULL_L0_A</text:p>'\n"
          " '<text:list><text:list-item><text:p>BULL_L1_A1</text:p>'\n"
          " '<text:list><text:list-item><text:p>BULL_L2_A1a</text:p></text:list-item></text:list>'\n"
          " '</text:list-item><text:list-item><text:p>BULL_L1_A2</text:p></text:list-item></text:list>'\n"
          " '</text:list-item></text:list>'\n"
          " '<text:p>PLAIN_MID</text:p>'\n"
          " '<text:list text:style-name=\"LMNumberLevels\"><text:list-item><text:p>NUM_L0_1</text:p>'\n"
          " '<text:list><text:list-item><text:p>NUM_L1_1a</text:p>'\n"
          " '<text:list><text:list-item><text:p>NUM_L2_1ai</text:p></text:list-item></text:list>'\n"
          " '</text:list-item></text:list></text:list-item>'\n"
          " f'<text:list-item>{deep_open}<text:p>DEEP_L8</text:p><text:list><text:list-item><text:p>DEEP_L9</text:p></text:list-item></text:list>{deep_close}</text:list-item>'\n"
          " '</text:list></office:text></office:body></office:document-content>')\n"
          "manifest = ('<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.3\">'\n"
          " '<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>'\n"
          " '<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>')\n"
          "settings = ('<?xml version=\"1.0\"?><office:document-settings xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" '\n"
          " 'xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\" xmlns:ooo=\"http://openoffice.org/2004/office\" office:version=\"1.3\">'\n"
          " '<office:settings><config:config-item-set config:name=\"ooo:configuration-settings\">'\n"
          " '<config:config-item config:name=\"LoadReadonly\" config:type=\"boolean\">true</config:config-item>'\n"
          " '</config:config-item-set></office:settings></office:document-settings>')\n"
          "for path, ro in ((w, False), (r, True)):\n"
          "    with ZipFile(path, 'w', ZIP_DEFLATED) as z:\n"
          "        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)\n"
          "        z.writestr('content.xml', content)\n"
          "        if ro:\n"
          "            z.writestr('settings.xml', settings)\n"
          "        m = manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path=\"settings.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>') if ro else manifest\n"
          "        z.writestr('META-INF/manifest.xml', m)\n");
      QProcess proc;
      proc.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral("-c"), script, writablePath, readonlyPath});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto openLocal = [&](const QString &sourcePath, const QString &tag,
                               bool copyFile = true) {
      auto config = lm::RuntimeConfig::discover();
      config.profile = work.path() + "/profile-list-structure-" + tag;
      session = std::make_unique<lm::DocumentSession>(config);
      commands = std::make_unique<lm::CommandRegistry>(session.get());
      states.clear();
      connect(session.get(), &lm::DocumentSession::changed, this, [this] {
        if (!session->ready())
          states.clear();
      });
      connect(session.get(), &lm::DocumentSession::commandState, this,
              [this](const QString &uno, const QString &value) {
                states[uno] = value;
              });
      if (copyFile) {
        owned = work.path() + "/list-structure-" + tag + ".odt";
        QFile::remove(owned);
        QVERIFY(QFile::copy(sourcePath, owned));
      } else {
        owned = sourcePath;
      }
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                               20000);
      QVERIFY2(session->ready(), qPrintable(session->error()));
      barrier();
    };
    const auto focusText = [&](const QString &needle) {
      QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(needle, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(needle));
      barrier();
    };
    const auto verifyOracle = [&](const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    owned, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto saveAndVerify = [&](const QString &mode) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyOracle(mode);
    };

    const QString baseWritable = work.path() + "/list-structure-base.odt";
    const QString baseReadonly = work.path() + "/list-structure-readonly.odt";
    createFixtures(baseWritable, baseReadonly);
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    baseWritable, QStringLiteral("baseline")});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    }

    const QStringList allIds{
        QStringLiteral("writer.listPromote"),
        QStringLiteral("writer.listDemote"),
        QStringLiteral("writer.listPromoteSubLevels"),
        QStringLiteral("writer.listDemoteSubLevels"),
        QStringLiteral("writer.listInsertUnnumbered"),
    };

    // 1. Plain paragraph & mixed plain+list selection disable all 5; level 0
    //    demote + Undo/Redo + Save + Reopen + ODF oracle.
    openLocal(baseWritable, QStringLiteral("demote"));
    focusText(QStringLiteral("PLAIN_P1"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("false"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("false"));
    for (const auto &id : allIds) {
      QVERIFY(!commands->get(id)->enabled);
      QVERIFY(!commands->trigger(id));
    }
    QVERIFY(!session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                          session->documentEpoch(),
                                          session->textContextGeneration()));
    QVERIFY(!session->dirty());

    focusText(QStringLiteral("PLAIN_MID"));
    key(1028);
    key(1024 | 0x1000); // Shift+Down spans plain + NUM_L0_1
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("false"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("false"));
    for (const auto &id : allIds)
      QVERIFY(!commands->get(id)->enabled);

    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("true"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DecrementIndent")),
                 QStringLiteral("disabled"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("enabled"));
    QVERIFY(!commands->get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(!commands->get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Raw UNO command rejection keeps document clean.
    session->command(QStringLiteral(".uno:DecrementLevel"));
    QVERIFY(session->listStructureError().contains(QStringLiteral("validated")));
    QVERIFY(!session->dirty());

    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemote")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool() && !finished.last()[4].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("demote_a"));
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      verifyOracle(QStringLiteral("demote_a"));
      QVERIFY(!session->dirty());
    }

    // 2. Promote Outline Level (.uno:IncrementLevel) on BULL_L1_A1.
    openLocal(baseWritable, QStringLiteral("promote"));
    focusText(QStringLiteral("BULL_L1_A1"));
    QTRY_VERIFY(commands->get(QStringLiteral("writer.listPromote"))->enabled);
    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listPromote")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("promote_a1"));
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      verifyOracle(QStringLiteral("promote_a1"));
    }

    // 3. Demote Outline Level with Subpoints (.uno:DecrementSubLevels) on BULL_L0_A.
    openLocal(baseWritable, QStringLiteral("demote-sub"));
    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      saveAndVerify(QStringLiteral("demote_sublevels"));
    }

    // 4. Promote Outline Level with Subpoints (.uno:IncrementSubLevels) on NUM_L1_1a.
    openLocal(baseWritable, QStringLiteral("promote-sub"));
    focusText(QStringLiteral("NUM_L1_1a"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listPromoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      saveAndVerify(QStringLiteral("promote_sublevels"));
    }

    // 5. Insert Unnumbered Entry (.uno:InsertNeutralParagraph) on BULL_L1_A1.
    openLocal(baseWritable, QStringLiteral("unnumbered"));
    focusText(QStringLiteral("BULL_L1_A"));
    key(1027); // Collapses selection to end of BULL_L1_A1.
    key(1026); // Places caret right after 'BULL_L1_A', before '1'.
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);
    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listInsertUnnumbered")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      saveAndVerify(QStringLiteral("insert_unnumbered"));
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("baseline"));
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty() &&
                  commands->get(QStringLiteral("edit.undo"))->enabled);
    }

    // 6. DEEP_L9 disables demote; DEEP_L8 DecrementSubLevels resolves as clean
    //    unchanged no-op without dirtying or quarantining.
    openLocal(baseWritable, QStringLiteral("deep-boundary"));
    focusText(QStringLiteral("DEEP_L9"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("true"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("disabled"));
    QVERIFY(!commands->get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(
        !commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listPromote"))->enabled);

    focusText(QStringLiteral("DEEP_L8"));
    QTRY_COMPARE(states.value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("enabled"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session.get(),
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
      QVERIFY(!finished.last()[5].toString().isEmpty());
      barrier();
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!session->recoveryRequired());
      QVERIFY(!commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(session->listStructureAvailable(
          QStringLiteral(".uno:IncrementLevel")));
    }

    // 7. LoadReadonly disables all 5 and keeps file byte-for-byte invariant.
    QFile readonlyFile(baseReadonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    openLocal(baseReadonly, QStringLiteral("readonly"), false);
    QVERIFY(session->readOnly());
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : allIds) {
      QVERIFY(!commands->get(id)->enabled);
      QVERIFY(!commands->trigger(id));
    }
    QVERIFY(!session->applyListStructure(QStringLiteral(".uno:IncrementLevel"),
                                          session->documentEpoch(),
                                          session->textContextGeneration()));
    session->command(QStringLiteral(".uno:IncrementLevel"));
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void listStructureCrashRecovery() {
    open(QStringLiteral("number list validation.odt"));
    key(1029 | 0x2000);
    QTRY_COMPARE(states.value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("true"));
    QTRY_VERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::listStructureFinished);
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        session->documentEpoch(),
                                        session->textContextGeneration()));
    QVERIFY(session->listStructurePending() && session->dirty() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(!finished.last()[5].toString().isEmpty());
    QVERIFY(!session->listStructurePending() &&
            !session->listStructureAvailable(
                QStringLiteral(".uno:DecrementLevel")));
    const auto recovered = work.path() + "/list structure recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_VERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void listStructureNativeGuard() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/list-structure-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy results(&native, &lm::LibreOfficeEngine::listStructureResult);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath(QStringLiteral("readonly number list.odt"));
    native.open(readonly, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_VERIFY(!context.isEmpty());
    const auto row = context.last();
    const auto paragraph = QJsonDocument::fromJson(row[1].toByteArray())
                               .object()
                               .value(QStringLiteral("content"))
                               .toString();
    const int cursor = row[2].toInt();
    native.command(QStringLiteral(".uno:DecrementLevel"), {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QVERIFY(!results.last()[4].toBool() && !results.last()[5].toBool());
    native.applyListStructure(QStringLiteral(".uno:DecrementLevel"), paragraph,
                              cursor, cursor, 1, 77, 992);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 2, 10000);
    QCOMPARE(unchanged.size(), 2);
    QVERIFY(!results.last()[4].toBool() && results.last()[5].toBool() &&
            !results.last()[6].toString().isEmpty());
    const auto after = work.path() + "/list structure native readonly after.odt";
    native.save(after, 700);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[2].toBool());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                  after, QStringLiteral("baseline")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void cleanup() { commands.reset(); session.reset(); }
};
QTEST_MAIN(FormattingTests)
#include "FormattingTests.moc"
