#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/review/RedlineDecisionSessionState.h"
#include "engine/CommentActions.h"
#include "engine/CommentCatalogue.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/RedlineActions.h"
#include "engine/RedlineCatalogue.h"
#include "engine/writer/review/RedlineDecisionWorkerState.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QClipboard>
#include <QCryptographicHash>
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

class WriterReviewTests : public QObject {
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
  void prepareTrackedRevision() {
    open("mixed script formatting.odt");
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto target = harness.workPath() + "/tracked revision " +
        QString::fromLatin1(QTest::currentTestFunction()) + " 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    key(1028 | 0x2000); // Ctrl+End: controlled insertion at document end.
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:TrackChanges"),
                              QString("true"), 10000);
    session->paste("LM_TRACKED_REVISION_7D3C"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:TrackChanges"),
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto target = harness.workPath() + "/two tracked revisions " +
        QString::fromLatin1(QTest::currentTestFunction()) + " 中文.odt";
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool()); owned = target;

    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:TrackChanges"),
                              QString("true"), 10000);
    key(1029 | 0x2000); // Ctrl+Home.
    session->paste("LM_BULK_REVISION_START_41D2"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    key(1028 | 0x2000); // Ctrl+End.
    session->paste("LM_BULK_REVISION_END_A9C7"); barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 2, 10000);
    session->command(".uno:TrackChanges");
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:TrackChanges"),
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
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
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
    const auto trackedSnapshot = harness.workPath() + "/tracked-before-" +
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
    QSignalSpy navigated(session,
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
    QSignalSpy decided(session,
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    const auto readonly = harness.workPath() + "/tracked readonly " +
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
        session, &lm::DocumentSession::redlineNavigationFinished);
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
  void redlineToNextSingleWorkflow() {
    prepareTrackedRevision();
    const auto id =
        session->redlines().first().toMap().value("id").toString();
    const auto generation = session->redlineCatalogueGeneration();
    const auto epoch = session->documentEpoch();
    QSignalSpy navigated(session,
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());

    QSignalSpy decided(session,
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
  void redlineToNextWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("targetLast");
    QTest::newRow("accept-first") << true << false;
    QTest::newRow("reject-first") << false << false;
    QTest::newRow("accept-last") << true << true;
    QTest::newRow("reject-last") << false << true;
  }
  void redlineToNextWorkflow() {
    QFETCH(bool, accept);
    QFETCH(bool, targetLast);
    prepareTwoTrackedRevisions();
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto trackedSnapshot = harness.workPath() + "/to-next-before-" +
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
    QSignalSpy navigated(session,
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

    QSignalSpy decided(session,
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    const auto readonly = harness.workPath() + "/to-next readonly " +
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
    const auto trackedSnapshot = harness.workPath() + "/bulk-before-" +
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

    QSignalSpy decided(session,
                       &lm::DocumentSession::redlineDecisionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    const auto readonly = harness.workPath() + "/bulk readonly " +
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
    QSignalSpy navigated(session,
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

    const auto baselinePath = harness.workPath() + "/reinstate-baseline-" +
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
    QSignalSpy reinstated(session,
                          &lm::DocumentSession::redlineReinstateFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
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
            << "trackChangesState=" << harness.commandStates().value(".uno:TrackChanges")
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
            << "trackChangesState=" << harness.commandStates().value(".uno:TrackChanges")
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
    const auto appliedPath = harness.workPath() + "/reinstate-applied-" +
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
    const auto undoPath = harness.workPath() + "/reinstate-undo-" +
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
    const auto redoPath = harness.workPath() + "/reinstate-redo-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(owned, redoPath));

    // Reopen and verify ODF persistence via verify_redline.py.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount,
                              10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    const auto reopenedPath = harness.workPath() + "/reinstate-reopened-" +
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
    const auto readonlyCopy = harness.workPath() + "/readonly-reinstate-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(readonlyFixture, readonlyCopy));
    const auto readonlyBytes = bytes(readonlyCopy);
    session->open(QUrl::fromLocalFile(readonlyCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto roTargetId =
        findByType(targetType).value("id").toString();
    QSignalSpy roNav(session,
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
    const auto protectedCopy = harness.workPath() + "/protected-reinstate-" +
        targetType.toLower() + ".odt";
    QVERIFY(QFile::copy(protectedFixture, protectedCopy));
    const auto protectedBytes = bytes(protectedCopy);
    session->open(QUrl::fromLocalFile(protectedCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto protTargetId =
        findByType(targetType).value("id").toString();
    QSignalSpy protNav(session,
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
            << "Reinstate=" << harness.commandStates().value(".uno:ReinstateTrackedChange")
            << "Accept=" << harness.commandStates().value(".uno:AcceptTrackedChange");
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
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertAnnotation"), QString("enabled"));
    QSignalSpy finished(session,
                        &lm::DocumentSession::commentInsertionFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto target = harness.workPath() + "/comment-" +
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
      const auto path = harness.workPath() + "/comment-" +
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
      QSignalSpy navigated(session,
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
    QSignalSpy deleted(session,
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
    const auto readonly = harness.workPath() + "/comment readonly 中文.odt";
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
    QTRY_COMPARE(harness.commandStates().value(".uno:InsertAnnotation"), QString("disabled"));
    emit session->commandState(".uno:InsertAnnotation", "enabled");
    QVERIFY(!action->enabled && !session->commentInsertionAvailable());
    QVERIFY(!session->insertComment(text, author, session->documentEpoch(),
                                    session->textContextGeneration()));
    QVERIFY(!session->dirty()); QCOMPARE(bytes(readonly), readonlyBytes);
    session->close(true); QCOMPARE(bytes(source), original);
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

    QSignalSpy navigated(session,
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
        session,
        &lm::DocumentSession::trackedChangesVisibilityFinished);
    QSignalSpy invalidated(session,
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

    QSignalSpy saved(session, &lm::DocumentSession::saved);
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

    const auto readonly = harness.workPath() + "/tracked visibility readonly 中文.odt";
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
    QSignalSpy navigated(session,
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy decided(session,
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
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = harness.workPath() + "/fresh redline recovery 中文.odt";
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
    QSignalSpy decided(session,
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
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = harness.workPath() + "/fresh redline bulk recovery 中文.odt";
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
    QSignalSpy navigated(session,
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineDecisionToNextAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy decided(session,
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
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close(); QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = harness.workPath() +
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
    QSignalSpy navigated(session,
                         &lm::DocumentSession::redlineNavigationFinished);
    QVERIFY(session->goToRedline(id, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_VERIFY(session->redlineReinstateAvailable());

    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy reinstated(session,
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
    QSignalSpy protectedClose(session,
                              &lm::DocumentSession::protectedAction);
    session->close();
    QCOMPARE(protectedClose.size(), 1);
    QCOMPARE(bytes(owned), trackedBytes);

    const auto recovered = harness.workPath() + "/fresh reinstate recovery 中文.odt";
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
  void commentCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->commentInsertionAvailable());
    QFile source(owned); QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll(); source.close();
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    QSignalSpy finished(session,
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
    const auto recovered = harness.workPath() + "/fresh comment recovery.odt";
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
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto navigationPid = session->engineProcessId();
    QVERIFY(navigationPid > 0 && ::kill(navigationPid, SIGSTOP) == 0);
    auto navigationResume = qScopeGuard(
        [navigationPid] { ::kill(navigationPid, SIGCONT); });
    QSignalSpy navigated(session,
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
    const auto deletionSource = harness.workPath() + "/deletion crash source.odt";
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
    QSignalSpy deleted(session,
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
        harness.workPath() + "/fresh deletion recovery.odt";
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
  void trackedChangesVisibilityCrashRecovery() {
#ifdef Q_OS_UNIX
    prepareTwoTrackedRevisions();
    QSignalSpy finished(
        session, &lm::DocumentSession::trackedChangesVisibilityFinished);
    QTRY_VERIFY_WITH_TIMEOUT(session->trackedChangesVisibilityAvailable(),
                             10000);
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
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failedCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->trackedChangesVisibilityPending());
    const auto recovery =
        harness.workPath() + "/tracked visibility recovery.odt";
    QFile::remove(recovery);
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->trackedChangesVisibilityAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid && !session->dirty());
#endif
  }
  void commentNavigationStaleAndAmbiguousGuards() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("comment navigation.odt");
    openInSession(fixture);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());

    const auto url = session->documentUrl();
    QFile source(url.toLocalFile());
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto diskBytes = source.readAll();
    source.close();
    const auto epoch = session->documentEpoch();
    const auto generation = session->commentCatalogueGeneration();
    const auto comments = session->comments();
    const auto targetId = comments.at(2).toMap().value("id").toString();
    QVERIFY(!targetId.isEmpty());

    // Malformed, missing, and stale generation/epoch requests fail before IPC.
    QVERIFY(!session->goToComment(QString(), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("0"), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("01"), generation, epoch));
    QVERIFY(!session->goToComment(QStringLiteral("99999"), generation, epoch));
    QVERIFY(!session->goToComment(targetId, 0, epoch));
    QVERIFY(!session->goToComment(targetId, generation - 1, epoch));
    QVERIFY(!session->goToComment(targetId, generation, epoch - 1));
    QVERIFY(!session->commentNavigationPending() && !session->dirty());
    QVERIFY(session->commentNavigationAvailable());

    // Simulate superseded catalogue generation + ambiguous/malformed completion.
    const auto oldPid = pid_t(session->engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([oldPid] { ::kill(oldPid, SIGCONT); });
    QSignalSpy finished(
        session, &lm::DocumentSession::commentNavigationFinished),
        raw(lm::test::SessionTestAccess::engine(*session),
            &lm::LibreOfficeEngine::commentNavigationResult);

    QVERIFY(session->goToComment(targetId, generation, epoch));
    const auto ticket = lm::test::SessionTestAccess::commentNavigationTicket(*session);
    QVERIFY(ticket);
    QVERIFY(!session->commentNavigationAvailable());
    emit lm::test::SessionTestAccess::engine(*session)->commentCatalogue(
        epoch, generation + 1, comments, {});
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.last()[4].toString().contains("comment list changed"));
    QVERIFY(!session->commentNavigationPending() && session->ready());
    QCOMPARE(session->commentCatalogueGeneration(), generation + 1);
    QVERIFY(session->commentNavigationAvailable());

    // Re-issue on generation + 1 and deliver a malformed/superseded receipt.
    QVERIFY(session->goToComment(targetId, generation + 1, epoch));
    const auto secondTicket = lm::test::SessionTestAccess::commentNavigationTicket(*session);
    QVERIFY(secondTicket);
    emit lm::test::SessionTestAccess::engine(*session)->commentNavigationResult(
        epoch, secondTicket, targetId, generation,
        QRectF(1418, 114286, 100, 276), {});
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(!session->commentNavigationPending());
    QVERIFY(!session->commentNavigationAvailable());
    QVERIFY(session->selectedCommentId().isEmpty());
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    // Late receipts from the suspended worker must be ignored and never unblock.
    QVERIFY(::kill(oldPid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(raw.size() >= 2, 12000);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 2);
    QVERIFY(!session->commentNavigationAvailable());
    QVERIFY(!session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();

    // Fresh reopen clears the navigation block and restores comment navigation.
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QVERIFY(session->engineProcessId() > 0);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());
    const auto reopenedId =
        session->comments().at(2).toMap().value("id").toString();
    QVERIFY(session->goToComment(reopenedId,
                                 session->commentCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 12000);
    QVERIFY2(finished.last()[4].toString().isEmpty(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(session->selectedCommentId(), reopenedId);
    QVERIFY(!session->dirty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), diskBytes);
    source.close();
#else
    QSKIP("Helper suspension fault injection is Unix-specific");
#endif
  }
  void reinstateTrackedChangeStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/reinstate-guards-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *reinstate = commands.get("writer.reinstateTrackedChange");
    QVERIFY(reinstate);
    QCOMPARE(reinstate->uno, QStringLiteral(".uno:ReinstateTrackedChange"));
    QCOMPARE(reinstate->label, QStringLiteral("Reject but Track"));
    QCOMPARE(reinstate->category, QStringLiteral("Review"));
    QVERIFY(!reinstate->checkable && !reinstate->requiresValue);
    QVERIFY(!reinstate->enabled);

    // Cold suppression before native edit state and catalogue arrive.
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 42;
    lm::test::SessionTestAccess::contextValid(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable());
    QVERIFY(!reinstate->enabled && !commands.trigger(reinstate->id));

    // Type, selection, catalogue error/generation, and readonly gating.
    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = true;
    lm::test::SessionTestAccess::redlineCatalogueGeneration(owned) = 10;
    lm::test::SessionTestAccess::redlines(owned) = {
        QVariantMap{{"id", "1"}, {"author", "A"}, {"type", "Insert"},
                    {"comment", ""}, {"description", "Insert x"},
                    {"dateTime", "2026-11-27T09:00:00"},
                    {"ranges", QVariantList{QRectF(10, 20, 30, 12)}}},
        QVariantMap{{"id", "2"}, {"author", "A"}, {"type", "Delete"},
                    {"comment", ""}, {"description", "Delete y"},
                    {"dateTime", "2026-11-27T09:01:00"},
                    {"ranges", QVariantList{QRectF(10, 40, 30, 12)}}},
        QVariantMap{{"id", "3"}, {"author", "A"}, {"type", "Format"},
                    {"comment", ""}, {"description", "Format z"},
                    {"dateTime", "2026-11-27T09:02:00"},
                    {"ranges", QVariantList{QRectF(10, 60, 30, 12)}}},
    };
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);

    lm::test::SessionTestAccess::selectedRedlineId(owned) = QStringLiteral("3");
    emit owned.changed();
    QVERIFY(owned.redlineDecisionAvailable());
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    QVERIFY(!owned.reinstateRedline("3", 10, 42));
    QVERIFY(!owned.dirty() && !owned.redlineDecisionPending());
    owned.command(".uno:ReinstateTrackedChange");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    lm::test::SessionTestAccess::error(owned).clear();

    lm::test::SessionTestAccess::selectedRedlineId(owned) = QStringLiteral("1");
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);
    lm::test::SessionTestAccess::selectedRedlineId(owned) = QStringLiteral("2");
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);

    // Malformed / disabled LOK state payloads must fail closed without crash.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         ".uno:ReinstateTrackedChange=disabled");
    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ReinstateTrackedChange","disabled":"false"})");
    QVERIFY(!owned.dirty());

    lm::test::SessionTestAccess::redlineCatalogueError(owned) = QStringLiteral("catalogue unavailable");
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    lm::test::SessionTestAccess::redlineCatalogueError(owned).clear();

    lm::test::SessionTestAccess::redlineCatalogueGeneration(owned) = 0;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    lm::test::SessionTestAccess::redlineCatalogueGeneration(owned) = 10;

    // Readonly gating.
    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    QVERIFY(!commands.trigger(reinstate->id));
    QVERIFY(!owned.reinstateRedline("2", 10, 42));
    QVERIFY(!owned.dirty());
    lm::test::SessionTestAccess::readOnly(owned) = false;
    lm::test::SessionTestAccess::viewReadOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.redlineReinstateAvailable() && !reinstate->enabled);
    lm::test::SessionTestAccess::viewReadOnly(owned) = false;
    emit owned.changed();
    QVERIFY(owned.redlineReinstateAvailable() && reinstate->enabled);

    // Raw UNO argument bypass rejection in DocumentSession::command().
    owned.command(
        ".uno:ReinstateTrackedChange",
        lm::redlineArguments(QStringLiteral("ReinstateTrackedChange"),
                             QStringLiteral("2")));
    QVERIFY(!owned.error().isEmpty() && !owned.dirty() &&
            !owned.redlineDecisionPending());
    lm::test::SessionTestAccess::error(owned).clear();
    owned.command(".uno:ReinstateTrackedChangeToNext");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    lm::test::SessionTestAccess::error(owned).clear();
    owned.command(".uno:ReinstateAllTrackedChanges");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());

    owned.close(true);

#ifdef Q_OS_UNIX
    // Live stale epoch/generation, concurrent op, timeout quarantine, malformed
    // receipt, editUnchanged restoration, and rapid reopen recovery.
    createEmptySession(QStringLiteral("reinstate-live-guards-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("tracked changes.odt");
    const auto selectFirstInsert = [&](QString *outId = nullptr) {
      QTRY_VERIFY_WITH_TIMEOUT(session->redlines().size() >= 2, 10000);
      QString insertId;
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == QStringLiteral("Insert")) {
          insertId = entry.toMap().value("id").toString();
          break;
        }
      }
      QVERIFY(!insertId.isEmpty());
      QSignalSpy nav(session,
                     &lm::DocumentSession::redlineNavigationFinished);
      QVERIFY(session->goToRedline(insertId,
                                   session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(nav.size(), 1, 12000);
      QVERIFY2(nav.last()[4].toString().isEmpty(),
               qPrintable(nav.last()[4].toString()));
      QTRY_VERIFY(session->redlineReinstateAvailable());
      if (outId)
        *outId = insertId;
    };

    openInSession(fixture);
    // Raw UNO tracked-change rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(lm::test::SessionTestAccess::engine(*session),
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [engine = lm::test::SessionTestAccess::engine(*session)] {
      engine->command(".uno:ReinstateTrackedChange", {}, 701);
      engine->command(".uno:ReinstateTrackedChangeToNext", {}, 702);
      engine->command(".uno:AcceptTrackedChange", {}, 703);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 3, 10000);
    for (int i = 0; i < 3; ++i)
      QVERIFY(workerUnchanged.at(i).at(2).toString().contains("typed"));
    QVERIFY(!session->dirty());

    QString id1;
    selectFirstInsert(&id1);
    QVERIFY(!id1.isEmpty());
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->redlineCatalogueGeneration();
    QVERIFY(!session->reinstateRedline(id1, gen1, epoch1 - 1));
    QVERIFY(!session->reinstateRedline(id1, gen1 - 1, epoch1));
    QVERIFY(!session->reinstateRedline("0", gen1, epoch1));
    QVERIFY(!session->dirty());

    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session,
                        &lm::DocumentSession::redlineReinstateFinished);
    QVERIFY(session->reinstateRedline(id1, gen1, epoch1));
    QVERIFY(session->redlineDecisionPending() && session->dirty());
    const auto intent1 = lm::test::SessionTestAccess::redlineDecisionState(*session)->intent;
    QVERIFY(intent1 > 0);
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->redlineReinstateAvailable());
    QVERIFY(!session->reinstateRedline(id1, gen1, epoch1));
    QCOMPARE(lm::test::SessionTestAccess::redlineDecisionState(*session)->intent, intent1);

    // Mismatched action/epoch/intent receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch1 - 1, intent1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch1, intent1 + 1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch1, intent1, id1, gen1, lm::RedlineDecisionAction::Reject,
        true, {}, {}, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->redlineDecisionPending());

    // Deadline timeout quarantines safely.
    lm::test::SessionTestAccess::redlineDecisionState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out") ||
            finished.last()[4].toString().contains("超时"));
    QVERIFY(!session->redlineDecisionPending() &&
            lm::test::SessionTestAccess::redlineDecisionState(*session)->blocked);
    QVERIFY(!session->redlineReinstateAvailable());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    // Late receipt after timeout is ignored.
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch1, intent1, id1, gen1, lm::RedlineDecisionAction::Reinstate,
        true, {}, {}, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);

    ::kill(pid1, SIGCONT);
    openInSession(fixture);
    QString id2;
    selectFirstInsert(&id2);
    QVERIFY(!id2.isEmpty());
    QVERIFY(!lm::test::SessionTestAccess::redlineDecisionState(*session)->blocked && !session->dirty());

    // Malformed receipt quarantines safely.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->redlineCatalogueGeneration();
    QVERIFY(session->reinstateRedline(id2, gen2, epoch2));
    const auto intent2 = lm::test::SessionTestAccess::redlineDecisionState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch2, intent2, id2, gen2, lm::RedlineDecisionAction::Reinstate,
        true, QStringLiteral("contradictory error"), {}, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(lm::test::SessionTestAccess::redlineDecisionState(*session)->blocked &&
            !session->redlineReinstateAvailable());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Verified unchanged restores clean state without quarantine.
    openInSession(fixture);
    QString id3;
    selectFirstInsert(&id3);
    QVERIFY(!id3.isEmpty());
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->redlineCatalogueGeneration();
    QVERIFY(session->reinstateRedline(id3, gen3, epoch3));
    const auto intent3 = lm::test::SessionTestAccess::redlineDecisionState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(
        epoch3, intent3,
        QStringLiteral("LibreOffice rejected the tracked-change decision without changing the document"));
    emit lm::test::SessionTestAccess::engine(*session)->redlineDecisionResult(
        epoch3, intent3, id3, gen3, lm::RedlineDecisionAction::Reinstate,
        false,
        QStringLiteral("LibreOffice rejected the tracked-change decision without changing the document"),
        {}, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(!lm::test::SessionTestAccess::redlineDecisionState(*session)->blocked);
    QVERIFY(!session->dirty() && !lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent3));
    ::kill(pid3, SIGCONT);

    // Rapid reopen while pending clears cleanly.
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->reinstateRedline(id3, gen3, epoch3));
    QVERIFY(session->redlineDecisionPending());
    ::kill(pid4, SIGCONT);
    openInSession(fixture);
    selectFirstInsert();
    QVERIFY(!session->redlineDecisionPending() &&
            !lm::test::SessionTestAccess::redlineDecisionState(*session)->blocked);
    QVERIFY(!session->dirty());
    session->close(true);
    resetSession();
#endif
  }
};
QTEST_MAIN(WriterReviewTests)
#include "WriterReviewTests.moc"
