#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class SessionLifecycleTests : public QObject {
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
                          : QDir(base).filePath(QStringLiteral("core-session-lifecycle"));
  }
  QVariantMap validWordCountData() const {
    return {{"title", QStringLiteral("Word Count")},
            {"selectionLabel", QStringLiteral("Selection")},
            {"documentLabel", QStringLiteral("Document")},
            {"wordsLabel", QStringLiteral("Words")},
            {"charactersIncludingSpacesLabel",
             QStringLiteral("Characters including spaces")},
            {"charactersExcludingSpacesLabel",
             QStringLiteral("Characters excluding spaces")},
            {"cjkLabel", QStringLiteral("Asian characters and Korean words")},
            {"standardizedPagesLabel", QStringLiteral("Standardized pages")},
            {"commentsLabel", QStringLiteral("Comments")},
            {"closeLabel", QStringLiteral("Close")},
            {"selectionWords", QStringLiteral("0")},
            {"documentWords", QStringLiteral("3")},
            {"selectionCharacters", QStringLiteral("0")},
            {"documentCharacters", QStringLiteral("13")},
            {"selectionCharactersNoSpaces", QStringLiteral("0")},
            {"documentCharactersNoSpaces", QStringLiteral("13")},
            {"selectionCjk", QStringLiteral("0")},
            {"documentCjk", QStringLiteral("0")},
            {"comments", QStringLiteral("0")},
            {"selectionStandardizedPages", QStringLiteral("0")},
            {"documentStandardizedPages", QStringLiteral("0")},
            {"cjkVisible", true},
            {"standardizedPagesVisible", false}};
  }
  QVariantMap validDocumentPropertiesData() const {
    return {{"title", QStringLiteral("Example title")},
            {"subject", QStringLiteral("Example subject")},
            {"keywords", QStringLiteral("alpha, beta")},
            {"comments", QStringLiteral("Example description\n中文")}};
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void saveCannotOvertakePublishingEdit_data() {
    QTest::addColumn<QString>("operation");
    for (auto name : {"save", "saveAs", "copy"})
      QTest::newRow(name) << QString::fromLatin1(name);
  }
  void saveCannotOvertakePublishingEdit() {
    QFETCH(QString, operation);
    open("mixed script formatting.odt");
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    original.close();
    const auto source = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto target = QUrl::fromLocalFile(harness.workPath() + "/early-" + operation + ".odt");
    const auto text = QStringLiteral("An edit must precede its save.");
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QVERIFY(!session->dirty());
    QVERIFY(!QFileInfo::exists(target.toLocalFile()));

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy copies(session, &lm::DocumentSession::savedCopy);
    QSignalSpy guarded(session, &lm::DocumentSession::protectedAction);
    bool attempted = false, pending = false, retried = false;
    {
      QObject observer;
      const auto retry = [&](bool success) {
        if (!success && !retried) {
          retried = true;
          session->save(); // Must not recursively signal another failure.
        }
      };
      connect(session, &lm::DocumentSession::saved, &observer, retry);
      connect(session, &lm::DocumentSession::savedCopy, &observer, retry);
      connect(session, &lm::DocumentSession::changed, &observer, [&] {
        if (attempted || !session->dirty())
          return;
        attempted = true;
        if (operation == "copy")
          session->saveCopy(target, epoch);
        else if (operation == "saveAs")
          session->saveAs(target, "odt", epoch);
        else
          session->save();
        pending = session->savePending() || session->copyPending();
        session->close();
      });
      session->paste(text);
    }
    barrier();
    QVERIFY(attempted);
    QVERIFY(!pending);
    QVERIFY(retried);
    QCOMPARE(guarded.size(), 1);
    QCOMPARE(guarded.first()[0].toString(), QStringLiteral("close"));
    QCOMPARE(saved.size(), operation == "copy" ? 0 : 1);
    QCOMPARE(copies.size(), operation == "copy" ? 1 : 0);
    if (operation == "copy") {
      QVERIFY(!copies.first()[0].toBool());
      QCOMPARE(copies.first()[1].toUrl(), target);
    } else {
      QVERIFY(!saved.first()[0].toBool());
    }
    QVERIFY(session->dirty() && session->ready());
    QVERIFY(!session->savePending() && !session->copyPending());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->documentUrl(), source);
    QVERIFY(!QFileInfo::exists(target.toLocalFile()));
    QVERIFY(original.open(QIODevice::ReadOnly));
    QCOMPARE(original.readAll(), originalBytes);
    original.close();

    // The same edit must be saveable after publication, with no lost text.
    saved.clear();
    session->saveAs(target, "odt", epoch);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.first()[0].toBool() && !session->dirty());
    const auto evidence = formattingEvidenceDir();
    if (!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(target.toLocalFile(), evidence + "/after-" + operation + ".odt"));
    }
    session->open(target);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != epoch);
    QCOMPARE(session->documentUrl(), target);
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), text);
    QVERIFY(!session->dirty());
  }
  void replacingDocumentDuringEditPublicationCannotRedirectInput_data() {
    QTest::addColumn<QString>("route");
    for (const char *name : {"paste", "clipboard", "plain", "key", "composition",
                             "cut", "bold", "replacement"})
      QTest::newRow(name) << QString::fromLatin1(name);
  }
  void replacingDocumentDuringEditPublicationCannotRedirectInput() {
    QFETCH(QString, route);
    const bool replacingText = route == "replacement";
    open(replacingText ? "formatting validation.odt" : "mixed script formatting.odt", route);
    const auto epoch = session->documentEpoch();
    const auto next = harness.workPath() + "/replacement-" + route + ".odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    QVERIFY(QFile::copy(fixture.filePath("formatting validation.odt"), next));
    const auto destination = QUrl::fromLocalFile(next);
    const auto marker = QStringLiteral("OLD-DOCUMENT-ONLY");
    if (route == "clipboard" || route == "plain")
      QGuiApplication::clipboard()->setText(marker);
    if (route == "plain")
      QTRY_VERIFY(session->plainTextPasteAvailable());
    if (replacingText) {
      // Identical paragraphs and cursor offsets in different documents.
      QTRY_VERIFY(session->textContextValid());
      QCOMPARE(session->surroundingText(), QStringLiteral("Alpha formatting sample."));
      QCOMPARE(session->cursorPosition(), 0);
    }
    QSignalSpy rejected(session, &lm::DocumentSession::replacementRejected);
    bool accepted = false;
    bool attempted = false, replaced = false;
    {
      QObject observer;
      connect(session, &lm::DocumentSession::changed, &observer, [&] {
        if (!attempted && session->dirty()) {
          attempted = true;
          session->save();
        }
      });
      connect(session, &lm::DocumentSession::saved, &observer, [&](bool success) {
        if (!success && !replaced) {
          replaced = true;
          session->open(destination, true);
        }
      });
      if (route == "paste")
        session->paste(marker);
      else if (route == "clipboard")
        session->pasteClipboard();
      else if (route == "plain")
        QVERIFY(!session->pastePlainClipboard(epoch));
      else if (route == "key")
        session->key(LOK_KEYEVENT_KEYINPUT, 'X', 0);
      else if (route == "composition")
        session->composition(LOK_EXT_TEXTINPUT, marker);
      else if (route == "cut")
        session->copy(true);
      else if (route == "bold")
        session->command(".uno:Bold");
      else if (replacingText)
        accepted = session->replaceTextContext("Alpha formatting sample.", 0, 0, 1, marker);
      else
        QFAIL("Unknown edit route");
    }
    QVERIFY(attempted && replaced);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != epoch);
    QCOMPARE(session->documentUrl(), destination);
    barrier();
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(),
             QStringLiteral("Alpha formatting sample.\nBeta formatting sample."));
    QVERIFY(!accepted);
    if (replacingText)
      QCOMPARE(rejected.size(), 1);
    QVERIFY(!session->dirty());
  }
  void saveCopyReceiptFencesIdentityAndReentrantTargets() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto epoch = session->documentEpoch();
    const auto source = session->documentUrl();
    const auto title = session->title();
    const auto target = harness.workPath() + "/receipt-copy.odt";

    lm::test::SessionTestAccess::dirty(*session) = lm::test::SessionTestAccess::confirmedDirty(*session) = true;
    lm::test::SessionTestAccess::editGeneration(*session) += 7;
    lm::test::SessionTestAccess::saveGeneration(*session) = lm::test::SessionTestAccess::editGeneration(*session) - 1;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    const auto editGeneration = lm::test::SessionTestAccess::editGeneration(*session);
    const auto saveGeneration = lm::test::SessionTestAccess::saveGeneration(*session);
    const auto request = ++lm::test::SessionTestAccess::nextCopyRequest(*session);
    lm::test::SessionTestAccess::copyRequest(*session) = request;
    lm::test::SessionTestAccess::copyPath(*session) = target;
    QSignalSpy copies(session, &lm::DocumentSession::savedCopy);

    // A receipt must carry both identities. Zero, stale and future values do
    // not release the in-flight request or alter editable document state.
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(0, request, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(epoch, 0, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(epoch - 1, request, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(epoch + 1, request, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(epoch, request + 1, true);
    QTest::qWait(30);
    QVERIFY(copies.isEmpty());
    QCOMPARE(lm::test::SessionTestAccess::copyRequest(*session), request);
    QCOMPARE(lm::test::SessionTestAccess::copyPath(*session), target);
    QCOMPARE(session->documentUrl(), source);
    QCOMPARE(session->title(), title);
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::confirmedDirty(*session));
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGeneration);
    QCOMPARE(lm::test::SessionTestAccess::saveGeneration(*session), saveGeneration);
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));

    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(epoch, request, true);
    QTRY_COMPARE(copies.size(), 1);
    QVERIFY(copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(!session->copyPending());
    QCOMPARE(lm::test::SessionTestAccess::copyPath(*session), target);
    QCOMPARE(session->documentUrl(), source);
    QCOMPARE(session->title(), title);
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::confirmedDirty(*session));
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGeneration);
    QCOMPARE(lm::test::SessionTestAccess::saveGeneration(*session), saveGeneration);
    QVERIFY(lm::test::SessionTestAccess::validatedHistoryBoundary(*session));

    const auto interruptedEpoch = session->documentEpoch();
    const auto interruptedRequest = ++lm::test::SessionTestAccess::nextCopyRequest(*session);
    const auto interruptedPath = harness.workPath() + "/interrupted-copy.odt";
    const auto reentrantPath = harness.workPath() + "/reentrant-copy.odt";
    lm::test::SessionTestAccess::copyRequest(*session) = interruptedRequest;
    lm::test::SessionTestAccess::copyPath(*session) = interruptedPath;
    quint64 reentrantRequest = 0;
    QMetaObject::Connection reentrant;
    reentrant = connect(
        session, &lm::DocumentSession::savedCopy, session,
        [&](bool ok, const QUrl &reportedTarget) {
          if (ok || reportedTarget != QUrl::fromLocalFile(interruptedPath))
            return;
          disconnect(reentrant);
          // Model an observer reopening and starting a newer request while the
          // cancelled receipt is being delivered. The old target is already a
          // value snapshot and must not be read again from mutable state.
          lm::test::SessionTestAccess::ready(*session) = true;
          reentrantRequest = ++lm::test::SessionTestAccess::nextCopyRequest(*session);
          lm::test::SessionTestAccess::copyRequest(*session) = reentrantRequest;
          lm::test::SessionTestAccess::copyPath(*session) = reentrantPath;
        });

    lm::test::SessionTestAccess::resetDocument(*session);
    disconnect(reentrant);
    QCOMPARE(copies.size(), 2);
    QVERIFY(!copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(interruptedPath));
    QVERIFY(reentrantRequest && session->copyPending());
    QCOMPARE(lm::test::SessionTestAccess::copyRequest(*session), reentrantRequest);
    QCOMPARE(lm::test::SessionTestAccess::copyPath(*session), reentrantPath);

    // A late old result cannot clear the new reservation, overwrite its
    // target, or manufacture a second terminal receipt for the old request.
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(interruptedEpoch, interruptedRequest, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(session->documentEpoch(),
                                      interruptedRequest, true);
    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(interruptedEpoch, reentrantRequest, true);
    QTest::qWait(30);
    QCOMPARE(copies.size(), 2);
    QCOMPARE(lm::test::SessionTestAccess::copyRequest(*session), reentrantRequest);
    QCOMPARE(lm::test::SessionTestAccess::copyPath(*session), reentrantPath);

    emit lm::test::SessionTestAccess::engine(*session)->savedCopy(session->documentEpoch(),
                                      reentrantRequest, true);
    QTRY_COMPARE(copies.size(), 3);
    QVERIFY(copies.last()[0].toBool());
    QCOMPARE(copies.last()[1].toUrl(), QUrl::fromLocalFile(reentrantPath));
    QVERIFY(!session->copyPending());

    // QProcess may report errorOccurred and finished for one crash. Exercise
    // those engine-thread notifications on a cold isolated session: faking a
    // crash on the suite-wide live helper would leave Session and QProcess in
    // contradictory states and make teardown itself an invalid experiment.
    auto failureConfig = lm::RuntimeConfig::discover();
    failureConfig.profile = harness.workPath() + "/duplicate-failure-profile";
    lm::DocumentSession failedSession(failureConfig);
    QSignalSpy failureCopies(&failedSession, &lm::DocumentSession::savedCopy);
    lm::test::SessionTestAccess::copyRequest(failedSession) = ++lm::test::SessionTestAccess::nextCopyRequest(failedSession);
    lm::test::SessionTestAccess::copyPath(failedSession) =
        harness.workPath() + "/duplicate-failure-copy.odt";
    lm::test::SessionTestAccess::copyOutputStateUnknown(failedSession) = false;
    const auto failureEpoch = failedSession.documentEpoch();
    const auto fail = [&](const QString &problem) {
      auto *engine = lm::test::SessionTestAccess::engine(failedSession);
      return QMetaObject::invokeMethod(engine, [engine, failureEpoch, problem] {
        emit engine->failed(failureEpoch, problem);
      });
    };
    QVERIFY(fail(QStringLiteral("LOK helper first failure")));
    QTRY_COMPARE(failureCopies.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::copyOutputStateUnknown(failedSession));
    QVERIFY(failedSession.error().contains(
        "Save a Copy output file state is unknown"));
    lm::test::SessionTestAccess::error(failedSession) = QString::fromUtf8("副本输出状态未知");
    QVERIFY(fail(QStringLiteral("LOK helper second failure")));
    QTest::qWait(30);
    QCOMPARE(failureCopies.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::copyOutputStateUnknown(failedSession));
    QVERIFY(failedSession.error().contains(
        "Save a Copy output file state is unknown"));
  }
  void documentStatusStateIsBoundedAndDocumentLocal() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    QTRY_VERIFY_WITH_TIMEOUT(!session->wordCountStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QCOMPARE(session->pageStyleName(), QString("Default Page Style"));
    const auto initial = session->wordCountStatus();
    QVERIFY(initial.contains("word", Qt::CaseInsensitive));
    QVERIFY(initial.contains("character", Qt::CaseInsensitive));

    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=Selected: 1 word, 1 character");
    QCOMPARE(session->wordCountStatus(),
             QString("Selected: 1 word, 1 character"));
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            QByteArray(".uno:StateWordCount=") +
                                QByteArray(513, 'x'));
    QVERIFY(session->wordCountStatus().isEmpty());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=1 word\n2 characters");
    QVERIFY(session->wordCountStatus().isEmpty());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StateWordCount=2 words, 3 characters");
    QCOMPARE(session->wordCountStatus(), QString("2 words, 3 characters"));
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2 of 8");
    QCOMPARE(session->pageStatus(), QString("Page 2 of 8"));
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2\tof 8");
    QVERIFY(session->pageStatus().isEmpty());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:StatePageNumber=Page 2\x7f of 8");
    QVERIFY(session->pageStatus().isEmpty());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=First Page");
    QVERIFY(session->pageStyleNameObserved());
    QCOMPARE(session->pageStyleName(), QString("First Page"));
    lm::test::SessionTestAccess::readOnly(*session) = true;
    QCOMPARE(session->pageStyleName(), QString("First Page"));
    lm::test::SessionTestAccess::readOnly(*session) = false;
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=First\nPage");
    QVERIFY(!session->pageStyleNameObserved());
    QVERIFY(session->pageStyleName().isEmpty());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            QByteArray(".uno:PageStyleName=") +
                                QByteArray(257, 'x'));
    QVERIFY(!session->pageStyleNameObserved());
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            ".uno:PageStyleName=Default Page Style");
    QVERIFY(session->pageStyleNameObserved());

    session->close(true);
    QVERIFY(session->wordCountStatus().isEmpty());
    QVERIFY(session->pageStatus().isEmpty());
    QVERIFY(!session->pageStyleNameObserved());
    QVERIFY(session->pageStyleName().isEmpty());
    Q_UNUSED(initial);
  }
  void documentPropertiesRequestIsContextBoundAndSingleFlight() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy prepared(
        session, &lm::DocumentSession::documentPropertiesPrepared);
    QVERIFY(!session->requestDocumentProperties(epoch - 1, generation));
    QVERIFY(!session->requestDocumentProperties(epoch, generation + 1));
    QVERIFY(!session->dirty());
    QVERIFY(session->requestDocumentProperties(epoch, generation));
    QVERIFY(session->documentPropertiesPending());
    QVERIFY(!session->documentPropertiesAvailable());
    QVERIFY(!session->requestDocumentProperties(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto data = prepared.last()[3].toMap();
    QCOMPARE(data.size(), 4);
    QVERIFY(data.contains("title") && data.contains("subject") &&
            data.contains("keywords") && data.contains("comments"));
    QVERIFY(!session->documentPropertiesPending());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    constexpr quint64 staleTicket = 1204;
    lm::test::SessionTestAccess::documentPropertiesTicket(*session) = staleTicket;
    lm::test::SessionTestAccess::documentPropertiesContextGeneration(*session) = generation;
    lm::test::SessionTestAccess::documentPropertiesDeadline(*session)->start(60000);
    ++lm::test::SessionTestAccess::textContextGeneration(*session);
    emit lm::test::SessionTestAccess::engine(*session)->documentPropertiesResult(
        epoch, staleTicket, generation, validDocumentPropertiesData(), true,
        false, {});
    QTRY_COMPARE(prepared.size(), 2);
    QVERIFY(!prepared.last()[4].toBool());
    QVERIFY(prepared.last()[5].toString().contains("context changed"));
    QVERIFY(!session->documentPropertiesPending() && !session->dirty());
  }
  void liveWordCountSchemaAndSessionRejectStaleUpdates() {
    ensureSession();
    const quint64 epoch = session->documentEpoch();
    constexpr quint64 ticket = 62;
    const auto data = validWordCountData();
    QVariantMap update{{"ticket", QVariant::fromValue(ticket)}, {"data", data},
                       {"error", QString()}};
    QVERIFY(lm::wordCountLiveResultPayloadValid(update));
    update["error"] = QStringLiteral("wrong");
    QVERIFY(!lm::wordCountLiveResultPayloadValid(update));
    update["data"] = QVariantMap();
    QVERIFY(lm::wordCountLiveResultPayloadValid(update));
    update["ticket"] = QStringLiteral("62");
    QVERIFY(!lm::wordCountLiveResultPayloadValid(update));

    auto live = data;
    live.insert("live", true);
    QVariantMap receipt{{"ticket", QVariant::fromValue(ticket)},
                        {"generation", QVariant::fromValue<quint64>(7)},
                        {"data", live}, {"success", true},
                        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = QVariant::fromValue<quint64>(0);
    QVERIFY(lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = 0;
    QVERIFY(!lm::wordCountResultPayloadValid(receipt));
    receipt["generation"] = QVariant::fromValue<quint64>(7);
    live.insert("live", QStringLiteral("true"));
    receipt["data"] = live;
    QVERIFY(!lm::wordCountResultPayloadValid(receipt));

    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    const auto currentEpoch = session->documentEpoch();
    QVERIFY(epoch != currentEpoch);
    lm::test::SessionTestAccess::wordCount(*session).liveTicket = ticket;
    QSignalSpy changed(session, &lm::DocumentSession::wordCountLiveChanged);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(epoch, ticket, data, {});
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(currentEpoch, ticket + 1, {}, {});
    QTest::qWait(20);
    QVERIFY(changed.isEmpty());
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(currentEpoch, ticket, data, {});
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(changed.last()[2].toMap(), data);
    session->closeLiveWordCount(epoch, ticket);
    QVERIFY(!lm::test::SessionTestAccess::wordCount(*session).closing);
    session->closeLiveWordCount(currentEpoch, ticket);
    QVERIFY(lm::test::SessionTestAccess::wordCount(*session).closing);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(currentEpoch, ticket, data, {});
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(currentEpoch, ticket, {}, {});
    QTRY_COMPARE(changed.size(), 2);
    QVERIFY(changed.last()[2].toMap().isEmpty());
    QVERIFY(!session->dirty() && !session->wordCountPending() &&
            !lm::test::SessionTestAccess::wordCount(*session).liveTicket);
  }
  void kitCountIncludesResolvedAnnotations() {
    const auto fixtures = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    for (bool locked : {false, true}) {
      openInSession(fixtures.filePath(locked ? "readonly comment navigation.odt"
                                             : "comment navigation.odt"));
      barrier();
      QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
      QCOMPARE(session->readOnly(), locked);
      const auto epoch = session->documentEpoch();
      const auto context = session->textContextGeneration();
      QSignalSpy result(session, &lm::DocumentSession::wordCountFinished);
      QVERIFY(session->requestWordCount(epoch, context));
      QTRY_COMPARE_WITH_TIMEOUT(result.size(), 1, 10000);
      QVERIFY2(result.first()[4].toBool(), qPrintable(result.first()[5].toString()));
      // Three office:annotation elements, including one resolved range.
      QCOMPARE(result.first()[3].toMap().value("comments").toString(), QString("3"));
      QCOMPARE(session->documentEpoch(), epoch);
      QCOMPARE(session->textContextGeneration(), context);
      QVERIFY(!session->dirty() && !session->recoveryRequired());
      QVERIFY(!commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
    }
  }
  void wordCountRequestIsReadOnlyContextBoundAndSingleFlight() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QSignalSpy finished(session, &lm::DocumentSession::wordCountFinished);
    QVERIFY(!session->requestWordCount(epoch - 1, generation));
    QVERIFY(!session->requestWordCount(epoch, generation + 1));
    QVERIFY(!session->dirty());
    QVERIFY(session->requestWordCount(epoch, generation));
    QVERIFY(session->wordCountPending());
    QVERIFY(!session->wordCountAvailable());
    QVERIFY(!session->requestWordCount(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    const auto data = finished.last()[3].toMap();
    QCOMPARE(data.value("title").toString(), QStringLiteral("Word Count"));
    QVERIFY(!data.value("documentWords").toString().isEmpty());
    QVERIFY(!data.value("documentCharacters").toString().isEmpty());
    QVERIFY(!session->wordCountPending());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    constexpr quint64 staleTicket = 999;
    lm::test::SessionTestAccess::wordCount(*session).ticket = staleTicket;
    lm::test::SessionTestAccess::wordCount(*session).contextGeneration = generation;
    lm::test::SessionTestAccess::wordCount(*session).deadline->start(60000);
    ++lm::test::SessionTestAccess::textContextGeneration(*session);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountResult(
        epoch, staleTicket, generation, validWordCountData(), true, false, {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains("context changed"));
    QVERIFY(!session->wordCountPending() && !session->dirty());
    --lm::test::SessionTestAccess::textContextGeneration(*session);

    lm::test::SessionTestAccess::wordCount(*session).ticket = staleTicket + 1;
    lm::test::SessionTestAccess::wordCount(*session).contextGeneration = generation;
    lm::test::SessionTestAccess::wordCount(*session).deadline->start(1);
    QTRY_COMPARE(finished.size(), 3);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(lm::test::SessionTestAccess::wordCount(*session).blocked && !session->dirty() &&
            session->ready() && !session->recoveryRequired());
    emit lm::test::SessionTestAccess::engine(*session)->wordCountResult(
        epoch, staleTicket + 1, generation, validWordCountData(), true, false,
        {});
    QTest::qWait(20);
    QCOMPARE(finished.size(), 3);
  }
  void personalProfileAfterConfigRelocation() {
#ifdef Q_OS_LINUX
    const bool wasSet = qEnvironmentVariableIsSet("XDG_CONFIG_HOME");
    const auto previous = qgetenv("XDG_CONFIG_HOME");
    auto restore = qScopeGuard([&] {
      if (wasSet)
        qputenv("XDG_CONFIG_HOME", previous);
      else
        qunsetenv("XDG_CONFIG_HOME");
    });
    const auto relocated = harness.workPath() + "/relocated-config";
    QVERIFY(QDir().mkpath(relocated + "/libreoffice"));
    qputenv("XDG_CONFIG_HOME", relocated.toUtf8());
    QCOMPARE(QStandardPaths::writableLocation(
                 QStandardPaths::GenericConfigLocation), relocated);
    auto config = lm::RuntimeConfig::discover();
    for (const auto &personal : {QDir::homePath() + "/.config/libreoffice",
                                relocated + "/libreoffice"}) {
      config.profile = personal + "/4/user";
      QCOMPARE(config.validate(),
               QString("Personal LibreOffice profile is forbidden"));
    }
    // The symlink is inside our fixture and targets a controlled profile root.
    const auto alias = harness.workPath() + "/xdg-profile-alias";
    QVERIFY(QFile::link(relocated + "/libreoffice", alias));
    config.profile = alias + "/4/user/new-helper";
    QCOMPARE(config.validate(),
             QString("Personal LibreOffice profile is forbidden"));
    config.profile = harness.workPath() + "/dedicated-helper";
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));
#else
    QSKIP("XDG config relocation fixture is Linux-specific");
#endif
  }
  void nativeReadOnlyFileIsVisible() {
    ensureSession();
    const auto owned = harness.workPath() + "/lock-regression.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("readonly validation.odt"),
                        owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->readOnly());
    session->paste("must not write");
    session->command(".uno:Bold");
    session->copy(true);
    session->composition(LOK_EXT_TEXTINPUT, "must not write");
    session->key(LOK_KEYEVENT_KEYINPUT, 'x', 0);
    barrier();
    QVERIFY(!session->dirty());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void reloadRawDispatchRejected() {
    open();
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    key(1028 | 0x2000); // Ctrl+Home (css::awt::Key::HOME).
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
    config.profile = harness.workPath() + "/reload-native-profile";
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
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    key(1028 | 0x2000); // Ctrl+Home (css::awt::Key::HOME).
    // Snapshot on the signal itself. Returning from the event pump can
    // deliver a later context change and hide an out-of-order projection.
    QString observed;
    QObject observer;
    connect(session, &lm::DocumentSession::selectionReady, &observer,
            [&](const QString &) { observed = session->surroundingText(); });
    const auto original = session->surroundingText();
    session->paste("R");
    barrier();
    const auto afterEdit = session->surroundingText();
    QVERIFY(afterEdit.contains("R"));
    QCOMPARE(afterEdit, QStringLiteral("R") + original);
    QCOMPARE(observed, afterEdit);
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
    QCOMPARE(observed, original);
    QVERIFY(session->surroundingText() != afterEdit);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QCOMPARE(observed, afterEdit);
    QCOMPARE(session->surroundingText(), afterEdit);

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(session->ready() && !session->dirty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/repeat-native-profile";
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
    QSignalSpy chooser(commands,
                       &lm::CommandRegistry::pasteSpecialRequested);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto target = harness.workPath() + "/paste unformatted 中文.odt";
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
      const auto path = harness.workPath() + "/paste-unformatted-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, path));
      snapshots.append(path);
      if (const auto evidence = formattingEvidenceDir();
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
    QString paragraphAtReply;
    bool validAtReply = false;
    QObject observer;
    connect(session, &lm::DocumentSession::selectionReady, &observer,
            [&](const QString &text) {
              paragraphAtReply = session->surroundingText();
              validAtReply = session->textSelectionValid() &&
                  text.contains("Alpha") && text.contains("Beta");
            });
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QVERIFY(validAtReply);
    QVERIFY(session->textSelectionValid());
    QVERIFY(commands->trigger("edit.pasteUnformatted"));
    barrier();
    QCOMPARE(paragraphAtReply, plain);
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
      QTRY_COMPARE(harness.commandStates().value(commands->get(id)->uno), QString("false"));
      QTRY_VERIFY2(commands->get(id)->enabled, id);
      QVERIFY(!commands->get(id)->checked);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(harness.commandStates().value(commands->get(id)->uno), QString("true"));
      QTRY_VERIFY(commands->get(id)->checked);
    }
    key(1029 | 0x2000); // Collapse to end before queuing the later insertion.
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto title = session->title();
    session->save(QUrl::fromLocalFile(harness.workPath() + "/unsupported.pdf"));
    QCOMPARE(saved.size(), 1); QVERIFY(!saved.last()[0].toBool());
    QVERIFY(session->dirty() && !session->savePending()); QCOMPARE(session->title(), title);
    QFile blocker(harness.workPath() + "/save-as-blocker");
    QVERIFY(blocker.open(QIODevice::WriteOnly)); blocker.write("owned blocker"); blocker.close();
    session->save(QUrl::fromLocalFile(blocker.fileName() + "/fail.docx"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(!saved.last()[0].toBool() && session->dirty()); QCOMPARE(session->title(), title);
    const auto target = harness.workPath() + "/另存 formatted.DOCX";
    session->save(QUrl::fromLocalFile(target)); QVERIFY(session->savePending());
    session->paste(" 后续 Later edit");
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && session->dirty());
    QCOMPARE(session->title(), QFileInfo(target).fileName());
    const auto verify = [&](const QString &path, const QString &phase) {
      // Preserve the actual file even if the independent oracle fails.
      const auto evidence = formattingEvidenceDir();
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
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), text + " 后续 Later edit");
    QVERIFY(!session->dirty() && !session->readOnly());
    const auto back = harness.workPath() + "/roundtrip 中文.odt";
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
  void wordCountMutationReceiptQuarantinesAndLateSuccessIsIgnored() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    constexpr quint64 ticket = 504;
    QSignalSpy finished(session, &lm::DocumentSession::wordCountFinished);
    lm::test::SessionTestAccess::wordCount(*session).ticket = ticket;
    lm::test::SessionTestAccess::wordCount(*session).contextGeneration = generation;
    lm::test::SessionTestAccess::wordCount(*session).deadline->start(60000);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountResult(
        epoch, ticket, generation, {}, false, true,
        QStringLiteral("native history changed"));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && lm::test::SessionTestAccess::wordCount(*session).blocked);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountResult(
        epoch, ticket, generation, validWordCountData(), true, false, {});
    QTest::qWait(20);
    QCOMPARE(finished.size(), 1);
    QVERIFY(session->dirty() && session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QTRY_VERIFY(session->wordCountAvailable());
  }
  void wordCountHelperExitClearsPendingAndReopenRestoresFeature() {
#ifndef Q_OS_UNIX
    QSKIP("Process termination coverage requires POSIX signals");
#else
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(
        "mixed script formatting.odt"));
    barrier();
    const auto url = session->documentUrl();
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto oldPid = session->engineProcessId();
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto cleanup = qScopeGuard([oldPid] {
      ::kill(oldPid, SIGCONT);
      ::kill(oldPid, SIGKILL);
    });
    QSignalSpy finished(session, &lm::DocumentSession::wordCountFinished);
    QVERIFY(session->requestWordCount(epoch, generation));
    QVERIFY(session->wordCountPending());
    QVERIFY(::kill(oldPid, SIGKILL) == 0);
    cleanup.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains("disconnected"));
    QVERIFY(!session->wordCountPending() && lm::test::SessionTestAccess::wordCount(*session).blocked);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != oldPid);
    QTRY_VERIFY(session->wordCountAvailable());

    const auto reopenedEpoch = session->documentEpoch();
    QVERIFY(session->requestWordCount(reopenedEpoch,
                                      session->textContextGeneration(), true));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QVERIFY(finished.last()[3].toMap().value("live").toBool());
    QVERIFY(!session->wordCountPending() && !session->wordCountAvailable());
    const auto liveTicket = lm::test::SessionTestAccess::wordCount(*session).liveTicket;
    QVERIFY(liveTicket);
    QVERIFY(::kill(session->engineProcessId(), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!lm::test::SessionTestAccess::wordCount(*session).liveTicket && !session->dirty());
    QSignalSpy updates(session, &lm::DocumentSession::wordCountLiveChanged);
    emit lm::test::SessionTestAccess::engine(*session)->wordCountLiveResult(reopenedEpoch, liveTicket,
                                               validWordCountData(), {});
    QTest::qWait(20);
    QVERIFY(updates.isEmpty() && !session->recoveryRequired());
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QTRY_VERIFY(session->wordCountAvailable());
#endif
  }
  void pasteUnformattedCrashRecovery() {
#ifdef Q_OS_UNIX
    const QString plain = QStringLiteral("Plain clipboard 中文");
    auto *rich = new QMimeData;
    rich->setText(plain);
    rich->setHtml("<p><b>Plain clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(rich);
    open("mixed script formatting.odt");
    auto *action = commands->get("edit.pasteUnformatted");
    auto *special = commands->get("edit.pasteSpecial");
    QVERIFY(action && special);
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
};
QTEST_MAIN(SessionLifecycleTests)
#include "SessionLifecycleTests.moc"
