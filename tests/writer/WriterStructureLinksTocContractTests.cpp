#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/BookmarkActions.h"
#include "engine/HyperlinkActions.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/ReferenceActions.h"
#include "engine/SectionActions.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QSignalSpy>
#include <QtTest>

class WriterStructureLinksTocContractTests : public QObject {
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
                          : QDir(base).filePath(QStringLiteral("writer-structure-links-contract"));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void indexEntryWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    auto *action = commands->get("writer.insertIndexEntry");
    QVERIFY(action && action->uno == ".uno:InsertIndexesEntry" &&
            !action->checkable && !action->requiresValue);
    QTRY_COMPARE(harness.commandStates().value(action->uno), QString("enabled"));
    QVERIFY(!session->indexEntryAvailable() && !action->enabled);
    const auto baseline = harness.workPath() + "/index-entry-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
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

    QSignalSpy finished(session,
                        &lm::DocumentSession::indexEntryFinished);
    QSignalSpy requested(commands,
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

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase, QString *snapshot) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      *snapshot = harness.workPath() + "/index-entry-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/index-entry-reopened.odt";
    QVERIFY(QFile::copy(owned, reopened));

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_index_entry.py"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = harness.workPath() + "/index-entry-readonly.odt";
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
    QVERIFY(!session->indexEntryAvailable() && !action->enabled);
    QVERIFY(!session->insertIndexEntry(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty());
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
    QTRY_COMPARE(harness.commandStates().value(".uno:HyperlinkDialog"), QString("enabled"));
    QSignalSpy finished(session,
                        &lm::DocumentSession::hyperlinkInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/hyperlink-" +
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
      const auto path = harness.workPath() + "/hyperlink-" +
          (selected ? "selected-" : "collapsed-") + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/hyperlink readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(".uno:HyperlinkDialog"), QString("disabled"));
    emit session->commandState(".uno:HyperlinkDialog", "enabled");
    QVERIFY(!action->enabled && !session->hyperlinkInsertionAvailable());
    QVERIFY(!session->insertHyperlink("readonly", "https://example.com",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void hyperlinkOpenNativePreflight() {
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
    session->close(true);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);

    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/hyperlink-open-native-profile";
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
    QSignalSpy foundInSession(session,
                              &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(display, false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 1, 10000);
    QVERIFY(foundInSession.last()[2].toBool());
    QSignalSpy requested(session,
                         &lm::DocumentSession::hyperlinkOpenRequested);
    QSignalSpy finished(session,
                        &lm::DocumentSession::hyperlinkOpenFinished);
    lm::test::ExternalUrlCapture captured;
    lm::test::ScopedExternalUrlHandler resetHandler("https", &captured);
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


    const auto readonly = harness.workPath() + "/hyperlink-open-readonly.odt";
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
    QTRY_COMPARE_WITH_TIMEOUT(foundInSession.size(), 2, 10000);
    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 4, 10000);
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
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertBookmark"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->bookmarkInsertionAvailable());
    QSignalSpy finished(session, &lm::DocumentSession::bookmarkInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/bookmark workflow owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000); QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/bookmark-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir(); !evidence.isEmpty()) {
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

    const auto readonly = harness.workPath() + "/bookmark readonly 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"), "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly()); QTRY_COMPARE(harness.commandStates().value(".uno:InsertBookmark"), QString("disabled"));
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
      const auto target = harness.workPath() + "/" + ownedName;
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
    QSignalSpy finished(session,
                        &lm::DocumentSession::bookmarkNavigationFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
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
        session, &lm::DocumentSession::bookmarkNavigationFinished);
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
        session, &lm::DocumentSession::bookmarkNavigationFinished);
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
      const auto destination = harness.workPath() + "/" + ownedName;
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
    QSignalSpy finished(session,
                        &lm::DocumentSession::bookmarkDeletionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/bookmark-delete-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence =
              formattingEvidenceDir();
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
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:EditDoc"), QString("true"),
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
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertSection"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionInsertionAvailable());
    QSignalSpy finished(session,
                        &lm::DocumentSession::sectionInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/section workflow owned 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/section-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/section readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertSection"), QString("disabled"));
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
    QSignalSpy inserted(session,
                        &lm::DocumentSession::sectionInsertionFinished),
        renamed(session, &lm::DocumentSession::sectionRenameFinished),
        saved(session, &lm::DocumentSession::saved);
    const auto target = harness.workPath() + "/section rename owned 中文.odt";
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
      const auto path = harness.workPath() + "/section-rename-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path, evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    savePhase("baseline");
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("enabled"));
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
    const auto multiPath = harness.workPath() + "/section rename multi 中文.odt";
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
          harness.workPath() + "/section rename " + mode + " 中文.odt";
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
      QTRY_VERIFY(harness.commandStates().contains(".uno:EditRegion"));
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
        QVERIFY(harness.commandStates().value(".uno:EditRegion") == "disabled" ||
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

    const auto readonly = harness.workPath() + "/section rename readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("disabled"));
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
        harness.workPath() + "/section removal controlled baseline 中文.odt";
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
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionRemovalAvailable());
    QSignalSpy removed(session,
                       &lm::DocumentSession::sectionRemovalFinished),
        saved(session, &lm::DocumentSession::saved);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/section-remove-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("disabled"));
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    savePhase("removed");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("enabled"));
    barrier();
    QCOMPARE(harness.commandStates().value(".uno:EditRegion"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->sectionRemovalAvailable());
    savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("disabled"));
    QVERIFY(!action->enabled && !session->sectionRemovalAvailable());
    savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty());
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("disabled"));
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
    const auto multiPath = harness.workPath() + "/section removal multi 中文.odt";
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

    const auto readonly = harness.workPath() + "/section removal readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(".uno:EditRegion"), QString("disabled"));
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
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertReferenceField"), QString("enabled"));
    QTRY_VERIFY(action->enabled && session->referenceInsertionAvailable());
    QSignalSpy bookmarks(session,
                         &lm::DocumentSession::bookmarkInsertionFinished);
    QSignalSpy references(session,
                          &lm::DocumentSession::referenceInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto ownedTarget = harness.workPath() + "/reference workflow owned 中文.odt";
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
      const auto path = harness.workPath() + "/reference-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path)); snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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

    const auto readonly = harness.workPath() + "/reference readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", snapshots.first(), readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly); QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly());
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertReferenceField"), QString("disabled"));
    emit session->commandState(".uno:InsertReferenceField", "enabled");
    QVERIFY(!action->enabled && !session->referenceInsertionAvailable());
    QVERIFY(!session->insertReference(target, session->documentEpoch(),
                                      session->textContextGeneration()));
    session->command(".uno:InsertField", lm::pageReferenceArguments(target));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
  }
  void sectionNativeGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/section-native-profile";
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
    const auto source = harness.workPath() + "/section native source.odt";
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
  void bookmarkNativeGuards() {
    auto config = lm::RuntimeConfig::discover(); config.profile = harness.workPath() + "/bookmark-native-profile";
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
    const auto source = harness.workPath() + "/bookmark native source.odt"; QVERIFY(QFile::copy(fixture, source));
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
  void tableCaptionWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+End: controlled collapsed insertion cursor.
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy finished(session,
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
      const auto path = harness.workPath() + "/table-caption-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/table-caption-reopened.odt";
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

    const auto readonly = harness.workPath() + "/table-caption-readonly.odt";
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
  void imageCaptionWorkflow() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+End.
    const auto png = harness.workPath() + "/caption selected image 中文.png";
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(26, 115, 232));
    for (int y = 0; y < image.height(); ++y)
      for (int x = image.width() / 2; x < image.width(); ++x)
        image.setPixelColor(x, y, QColor(244, 180, 0));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy finished(session,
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
      const auto path = harness.workPath() + "/image-caption-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/image-caption-reopened.odt";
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

    const auto readonly = harness.workPath() + "/image-caption-readonly.odt";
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

    QSignalSpy finished(session,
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

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/toc-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/toc-reopened.odt";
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
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto generated = owned;
    session->close(true);

    const auto stale = harness.workPath() + "/stale toc baseline 中文.odt";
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
    owned = harness.workPath() + "/stale toc live 中文.odt";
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
        session, &lm::DocumentSession::tableOfContentsUpdateFinished);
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
      const auto path = harness.workPath() + "/toc-update-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/toc-update-reopened.odt";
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

    const auto readonly = harness.workPath() + "/readonly updated toc.odt";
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
  void tableOfContentsEditWorkflow() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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
        session, &lm::DocumentSession::tableOfContentsEditFinished);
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
    const auto baseline = harness.workPath() + "/toc-edit-baseline.odt";
    // The on-disk document is still the saved pre-edit baseline.
    QVERIFY(QFile::copy(owned, baseline));
    snapshots.append(baseline);
    const auto snapshot = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path = harness.workPath() + "/toc-edit-" + phase + ".odt";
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
    const auto reopened = harness.workPath() + "/toc-edit-reopened.odt";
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

    const auto readonly = harness.workPath() + "/readonly toc edit.odt";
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
  void tableOfContentsRemovalWorkflow() {
    open("table of contents validation.odt");
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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
        session, &lm::DocumentSession::tableOfContentsRemovalFinished);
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
      const auto path = harness.workPath() + "/toc-removal-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      }
    };
    // The current owned file is the saved pre-removal baseline.
    const auto baseline = harness.workPath() + "/toc-removal-baseline.odt";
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
    const auto reopened = harness.workPath() + "/toc-removal-reopened.odt";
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

    const auto readonly = harness.workPath() + "/readonly toc removal.odt";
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
  void documentPropertiesWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("file.documentProperties");
    QVERIFY(action && action->uno == ".uno:SetDocumentProperties" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->documentPropertiesAvailable() && action->enabled);
    QSignalSpy requested(commands,
                         &lm::CommandRegistry::documentPropertiesRequested);
    QVERIFY(commands->trigger("file.documentProperties"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(
        session, &lm::DocumentSession::documentPropertiesPrepared);
    QSignalSpy updated(
        session, &lm::DocumentSession::documentPropertiesUpdated);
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
    QSignalSpy blockedSave(session, &lm::DocumentSession::saved);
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

    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    const auto readonly = harness.workPath() + "/properties readonly 中文.odt";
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

  }
};
QTEST_MAIN(WriterStructureLinksTocContractTests)
#include "WriterStructureLinksTocContractTests.moc"
