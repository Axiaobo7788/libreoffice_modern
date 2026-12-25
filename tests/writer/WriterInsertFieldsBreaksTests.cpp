#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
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

class WriterInsertFieldsBreaksTests : public QObject {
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
  QString formattingEvidenceDir() const {
    const QString base = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    return base.isEmpty() ? QString()
                          : QDir(base).filePath(QStringLiteral("writer-insert-fields"));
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
    QTRY_COMPARE(harness.commandStates().value(uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && available());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/" + prefix + " workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000); QVERIFY(saved.last()[0].toBool());
    owned = target; QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/" + prefix + "-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir(); !evidence.isEmpty()) {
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

    const auto readonly = harness.workPath() + "/" + prefix + " readonly 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"), "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly()); QTRY_COMPARE(harness.commandStates().value(uno), QString("disabled"));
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
    QSignalSpy protectedClose(session, &lm::DocumentSession::protectedAction);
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
    const auto recovered = harness.workPath() + "/fresh " + kind + " recovery.odt";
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
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void unsafeFieldUpdateRawDispatchRejected() {
    // Session-layer typed-only guards are deliberately verified without
    // opening another helper. Native worker guards are exercised by the
    // adjacent raw-dispatch case in its single already-owned helper.
    createEmptySession("field-update-raw-session-guard");
    QSignalSpy results(session, &lm::DocumentSession::commandResult);

    const QList<QPair<QString, QString>> commands{
        {QStringLiteral(".uno:UpdateSelectedField"),
         QStringLiteral("typed Update Selected Field API")},
        {QStringLiteral(".uno:UpdateAll"),
         QStringLiteral("separately verified typed APIs")},
        {QStringLiteral(".uno:UpdateAllLinks"),
         QStringLiteral("external-link refresh")},
    };
    for (const auto &[uno, reason] : commands) {
      session->command(uno);
      QVERIFY2(session->error().contains(reason),
               qPrintable(uno + ": " + session->error()));
      QVERIFY(!session->ready() && !session->dirty() &&
              !session->dirtyStateUnknown());
      QCOMPARE(results.size(), 0);
    }
  }
  void untypedContentControlRawDispatchRejected() {
    open("blank validation.odt");
    QFile baseline(owned);
    QVERIFY(baseline.open(QIODevice::ReadOnly));
    const auto baselineBytes = baseline.readAll();
    baseline.close();
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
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
    config.profile = harness.workPath() + "/content-control-raw-native-profile";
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
    const QList<QPair<QString, QString>> nativeFieldCommands{
        {QStringLiteral(".uno:UpdateSelectedField"),
         QStringLiteral("typed identity-correlated API")},
        {QStringLiteral(".uno:UpdateAll"),
         QStringLiteral("verified typed APIs")},
        {QStringLiteral(".uno:UpdateAllLinks"),
         QStringLiteral("external-link refresh")},
    };
    for (const auto &[uno, reason] : nativeFieldCommands) {
      native.command(uno, {}, intent);
      QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), int(intent - 1199), 10000);
      QCOMPARE(unchanged.last()[0].toULongLong(), quint64(83));
      QCOMPARE(unchanged.last()[1].toULongLong(), intent);
      QVERIFY2(unchanged.last()[2].toString().contains(reason),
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QVERIFY(!session->textSelectionValid() &&
            !session->plainTextContentControlAvailable() && !action->enabled);
    const auto baseline = harness.workPath() + "/plain-content-control-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    session->command(action->uno);
    QVERIFY(session->error().contains("typed Plain Text Content Control API"));
    QVERIFY(!session->dirty() && results.isEmpty());

    for (int i = 0; i < 5; ++i) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      session->key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    }
    barrier(); // Five native Shift+Right events select exactly "Alpha".
    QTRY_COMPARE_WITH_TIMEOUT(session->selectedText(),
                              QStringLiteral("Alpha"), 10000);
    QTRY_VERIFY(session->textSelectionValid() &&
                session->anchorPosition() != session->cursorPosition());
    QTRY_VERIFY(session->plainTextContentControlAvailable() && action->enabled);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertPlainTextContentControl(epoch - 1, generation));
    QVERIFY(!session->insertPlainTextContentControl(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session,
        &lm::DocumentSession::plainTextContentControlFinished);
    QVERIFY(commands->trigger(action->id));
    QVERIFY(!session->insertPlainTextContentControl(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase, QString *snapshot) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      *snapshot = harness.workPath() + "/plain-content-control-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/plain-content-control-reopened.odt";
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

    const auto readonly = harness.workPath() + "/plain-content-control-readonly.odt";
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("disabled"));
    QVERIFY(!session->plainTextContentControlAvailable() && !action->enabled);
    QVERIFY(!session->insertPlainTextContentControl(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->pageNumberFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/page number field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/page-number-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/page number field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("disabled"));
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->pageCountFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/page count field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/page-count-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/page count field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("disabled"));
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->fixedDateFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 && baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/fixed date field workflow 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/fixed-date-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/fixed date field readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("disabled"));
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
    const auto titledSource = harness.workPath() + "/title field source 中文.odt";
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->titleFieldAvailable());
    const auto baselineParagraph = session->surroundingText();
    const auto baselineCursor = session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());
    QVERIFY(baselineCursor >= 0 &&
            baselineCursor <= baselineParagraph.size());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/title field workflow 中文.odt";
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
      const auto path = harness.workPath() + "/title-field-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/title field readonly 中文.odt";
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
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("disabled"));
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
    auto config = lm::RuntimeConfig::discover(); config.profile = harness.workPath() + "/note-native-profile";
    lm::LibreOfficeEngine native(config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
        context(&native, &lm::LibreOfficeEngine::textContext),
        callbacks(&native, &lm::LibreOfficeEngine::callback),
        unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
        shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source = harness.workPath() + "/note native source.odt"; QVERIFY(QFile::copy(fixture, source));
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/line-break workflow 中文.odt";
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
      const auto path = harness.workPath() + "/line-break-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/line-break readonly 中文.odt";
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
  void nonBreakingSpaceNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/non-breaking-space-native-profile";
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
    const auto source = harness.workPath() + "/non-breaking-space source.odt";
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
      const auto path = harness.workPath() + "/non-breaking-space-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = formattingEvidenceDir();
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
    config.profile = harness.workPath() + "/non-breaking-hyphen-native-profile";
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
    const auto source = harness.workPath() + "/non-breaking-hyphen source.odt";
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
      const auto path = harness.workPath() + "/non-breaking-hyphen-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = formattingEvidenceDir();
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
    config.profile = harness.workPath() + "/soft-hyphen-native-profile";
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
    const auto source = harness.workPath() + "/soft-hyphen source.odt";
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
      const auto path = harness.workPath() + "/soft-hyphen-" + phase + ".odt";
      const auto count = saved.size();
      native.save(path, request);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      if (const auto evidence = formattingEvidenceDir();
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/non-breaking-space workflow 中文.odt";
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
          harness.workPath() + "/non-breaking-space-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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
        harness.workPath() + "/non-breaking-space readonly 中文.odt";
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/non-breaking-hyphen workflow 中文.odt";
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
          harness.workPath() + "/non-breaking-hyphen-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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
        harness.workPath() + "/non-breaking-hyphen readonly 中文.odt";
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/soft-hyphen workflow 中文.odt";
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
          harness.workPath() + "/soft-hyphen-workflow-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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
        harness.workPath() + "/soft-hyphen readonly 中文.odt";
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
  void columnBreakNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/column-break-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto fixtures = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = harness.workPath() + "/column-break native source.odt";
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/column-break workflow 中文.odt";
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
      const auto path = harness.workPath() + "/column-break-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/column-break readonly 中文.odt";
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
    QSignalSpy saved(session, &lm::DocumentSession::saved), results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath()+"/pagebreak-"+position+" 中文.odt";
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
      const auto snapshot=harness.workPath()+"/pagebreak-"+position+"-"+phase+".odt";
      QVERIFY(QFile::copy(owned,snapshot)); snapshots.append(snapshot);
      const auto evidence=formattingEvidenceDir();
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
      const auto readonly=harness.workPath()+"/readonly pagebreak.odt";
      QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0); const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier(); QVERIFY(session->readOnly());
      emit session->commandState(action->uno,"enabled"); QVERIFY(!action->enabled && !commands->trigger(action->id));
      QVERIFY(!session->insertPageBreak(session->documentEpoch())); QVERIFY(!session->dirty());
      QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly),roBytes);
      session->close(true); QCOMPARE(bytes(source),sourceBytes);
    }
  }
  void pageBreakNativeGuard() {
    auto config = lm::RuntimeConfig::discover(); config.profile = harness.workPath()+"/pagebreak-native-profile";
    lm::LibreOfficeEngine native(config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened), callbacks(&native,&lm::LibreOfficeEngine::callback),
        context(&native,&lm::LibreOfficeEngine::textContext), unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),
        saved(&native,&lm::LibreOfficeEngine::saved), shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=harness.workPath()+"/pagebreak native source.odt";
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
    const auto after=harness.workPath()+"/pagebreak native rejected.odt";
    native.save(after,700);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[2].toBool());
    QProcess oracle; oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"readonly",source,after,after,after,after,after});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=harness.workPath()+"/pagebreak native readonly.odt";
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",after,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    native.open(readonly,90);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),2,20000);context.clear();
    native.key(LOK_KEYEVENT_KEYINPUT,0,1029|0x2000); QTRY_VERIFY(!context.isEmpty());
    auto c=context.last(); const auto text=QJsonDocument::fromJson(c[1].toByteArray()).object().value("content").toString();
    native.insertPageBreak(text,c[2].toInt(),90,994); QTRY_COMPARE(unchanged.size(),4);
    QCOMPARE(unchanged.last()[1].toULongLong(),quint64(994)); QVERIFY(!receipt());
    const auto roAfter=harness.workPath()+"/pagebreak readonly after.odt";
    native.save(roAfter,701);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[2].toBool());
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"readonly",source,roAfter,roAfter,roAfter,roAfter,roAfter});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=formattingEvidenceDir();!evidence.isEmpty())
      for(const auto &path:{after,roAfter})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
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

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/fields-" + phase + ".odt";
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

    QSignalSpy finished(session,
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
    const auto updated = harness.workPath() + "/fields-updated.odt";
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
    const auto undone = harness.workPath() + "/fields-undone.odt";
    verify(undone, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("redone");
    const auto redone = harness.workPath() + "/fields-redone.odt";
    verify(redone, QStringLiteral("NewTarget"), QStringLiteral("NewTarget"));

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    const auto reopened = harness.workPath() + "/fields-reopened.odt";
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
  void currentFieldUpdateWorkflow() {
    open("field update validation.odt");
    QVERIFY(session && commands);
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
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
    const auto moveToReference = [&] {
      session->command(".uno:GoToEndOfDoc");
      barrier();
      key(1026); // Left enters the final reference field.
      barrier();
      QTRY_VERIFY_WITH_TIMEOUT(session->currentFieldUpdateAvailable(), 10000);
    };
    auto *action = commands->get("writer.updateSelectedField");
    QVERIFY(action && action->uno == ".uno:UpdateSelectedField" &&
            !action->checkable && !action->requiresValue);
    QSignalSpy finished(session,
                        &lm::DocumentSession::currentFieldUpdateFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto sourceBytes = bytes(owned);
    QVERIFY(!sourceBytes.isEmpty());

    moveToReference();
    QVERIFY(action->enabled && !action->stateObserved &&
            !session->dirty() && !session->dirtyStateUnknown());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->updateCurrentField(epoch - 1, generation));
    QVERIFY(!session->updateCurrentField(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QVERIFY(commands->trigger("writer.updateSelectedField"));
    QVERIFY(session->currentFieldUpdatePending() && !action->enabled);
    QVERIFY(!session->updateCurrentField(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool() != finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QVERIFY(!session->currentFieldUpdatePending() &&
            !session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(bytes(owned), sourceBytes);

    // A real text selection invalidates the current-field request context.
    key(1026 | 0x1000);
    barrier();
    QTRY_VERIFY(!session->currentFieldUpdateAvailable());
    QVERIFY(!session->updateCurrentField(
        session->documentEpoch(), session->textContextGeneration()));
    key(1027);
    barrier();
    QTRY_VERIFY(session->currentFieldUpdateAvailable());

    // Make exactly one ordinary edit to the bookmark source. Updating its
    // displayed reference must not create a second Undo entry or mark a clean
    // document dirty by itself.
    session->command(".uno:GoToStartOfDoc");
    barrier();
    key(1027); // Right moves inside the controlled bookmark text.
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 'Z', 0);
    session->key(LOK_KEYEVENT_KEYUP, 'Z', 0);
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    moveToReference();
    QVERIFY(commands->trigger("writer.updateSelectedField"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[2].toBool() != finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto savePhase = [&](const QString &phase, const QString &target,
                               const QString &reference) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() +
          QStringLiteral("/current-field-%1.odt").arg(phase);
      QVERIFY(QFile::copy(owned, path));
      const auto evidence = formattingEvidenceDir();
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        const auto durable = QDir(evidence).filePath(
            QStringLiteral("current-field-%1.odt").arg(phase));
        QFile::remove(durable);
        QVERIFY(QFile::copy(path, durable));
      }
      verify(path, target, reference);
    };
    savePhase("applied", "NZewTarget", "NZewTarget");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("edit.undo")->enabled &&
                                 commands->get("edit.redo")->enabled,
                             10000);
    moveToReference();
    QVERIFY(commands->trigger("writer.updateSelectedField"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[2].toBool() != finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    savePhase("undo", "NewTarget", "NewTarget");

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    moveToReference();
    QVERIFY(commands->trigger("writer.updateSelectedField"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QVERIFY(finished.last()[2].toBool() || finished.last()[3].toBool());
    savePhase("redo", "NZewTarget", "NZewTarget");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    verify(owned, "NZewTarget", "NZewTarget");

    const auto readonly =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly field update.odt");
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    session->command(".uno:GoToEndOfDoc");
    barrier();
    key(1026);
    barrier();
    QTRY_VERIFY(!session->currentFieldUpdateAvailable() && !action->enabled);
    QVERIFY(!session->updateCurrentField(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!commands->trigger("writer.updateSelectedField"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QCOMPARE(bytes(readonly), readonlyBytes);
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

    QSignalSpy finished(session,
                        &lm::DocumentSession::formulaObjectFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy exported(session, &lm::DocumentSession::exportedPdf);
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
    session->saveAs(QUrl::fromLocalFile(harness.workPath() + "/pending.odt"),
                    "odt", epoch);
    QTRY_COMPARE(saved.size(), pendingResultCount + 1);
    QVERIFY(!saved.last()[0].toBool());
    const auto exportResultCount = exported.size();
    session->exportPdf(QUrl::fromLocalFile(harness.workPath() + "/pending.pdf"),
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
      const auto path = harness.workPath() + "/formula-" + phase + ".odt";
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
    const auto edited = harness.workPath() + "/formula-edited-source.odt";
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
    const auto reopened = harness.workPath() + "/formula-reopened.odt";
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

    const auto readonly = harness.workPath() + "/formula-readonly.odt";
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
        harness.workPath() + "/formula-active-close-source.odt";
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
        session,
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
  void lineBreakCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertLinebreak");
  }
  void nonBreakingSpaceCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertNonBreakingSpace");
  }
  void nonBreakingHyphenCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertHardHyphen");
  }
  void softHyphenCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertSoftHyphen");
  }
  void columnBreakCrashRecovery() {
    verifyNoteCrashRecovery(".uno:InsertColumnBreak");
  }
  void pageBreakCrashGuard() {
    // A fault must not leave a source lock that is reused by another data row.
    open("mixed script formatting.odt"); QTRY_VERIFY(session->pageBreakAvailable());
#ifdef Q_OS_UNIX
      const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
      auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
      QVERIFY(session->insertPageBreak(session->documentEpoch()));QVERIFY(session->dirty());QVERIFY(::kill(pid,SIGKILL)==0);
      QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),10000);
      QVERIFY(!session->pageBreakAvailable() && session->dirty());QSignalSpy protectedClose(session,&lm::DocumentSession::protectedAction);session->close();QCOMPARE(protectedClose.size(),1);
#endif
    session->stop(true);
  }
  void pageBreakLateReceipt() {
    open("mixed script formatting.odt");key(1029|0x2000);QTRY_VERIFY(session->pageBreakAvailable());
#ifdef Q_OS_UNIX
    const auto height=session->documentSize().height();const auto epoch=session->documentEpoch();
    const auto pid=session->engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([pid]{::kill(pid,SIGCONT);});
    QSignalSpy results(session,&lm::DocumentSession::commandResult),protectedClose(session,&lm::DocumentSession::protectedAction),saved(session,&lm::DocumentSession::saved);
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
    QSignalSpy finished(session,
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
    const auto recovered = harness.workPath() + "/field update recovery.odt";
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
    QSignalSpy finished(session,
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
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    session->close(true);
#endif
  }
  void currentFieldUpdateFaultRecovery() {
#ifdef Q_OS_UNIX
    open("field update validation.odt");
    const auto moveToReference = [&] {
      session->command(".uno:GoToEndOfDoc");
      barrier();
      key(1026);
      barrier();
      QTRY_VERIFY_WITH_TIMEOUT(session->currentFieldUpdateAvailable(), 10000);
    };
    moveToReference();
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    QSignalSpy finished(session,
                        &lm::DocumentSession::currentFieldUpdateFinished);

    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QVERIFY(session->updateCurrentField(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(session->currentFieldUpdatePending() && !session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 !session->currentFieldUpdatePending(),
                             10000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), sourceBytes);
    source.close();

    const auto recovered = harness.workPath() +
        QStringLiteral("/current field recovery.odt");
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    moveToReference();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto secondPid = session->engineProcessId();
    QVERIFY(secondPid > 0 && ::kill(secondPid, SIGSTOP) == 0);
    auto secondResume =
        qScopeGuard([secondPid] { ::kill(secondPid, SIGCONT); });
    QVERIFY(session->updateCurrentField(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 18000);
    QVERIFY(!finished.last()[2].toBool() &&
            !finished.last()[3].toBool() &&
            finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->currentFieldUpdatePending() &&
            !session->currentFieldUpdateAvailable() && !session->dirty());
    QVERIFY(::kill(secondPid, SIGCONT) == 0);
    secondResume.dismiss();
    QTest::qWait(2500);
    QCOMPARE(finished.size(), 2); // Late result is ticket/generation stale.
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), sourceBytes);
    source.close();

    session->open(QUrl::fromLocalFile(recovered));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    moveToReference();
    QVERIFY(!session->dirty() && session->currentFieldUpdateAvailable());
#endif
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
    QSignalSpy finished(session,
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
    const auto recovered = harness.workPath() + "/formula recovery.odt";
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
};
QTEST_MAIN(WriterInsertFieldsBreaksTests)
#include "WriterInsertFieldsBreaksTests.moc"
