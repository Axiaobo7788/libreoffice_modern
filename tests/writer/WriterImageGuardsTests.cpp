#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/images/ImageAlignSessionState.h"
#include "document/writer/images/ImageArrangeSessionState.h"
#include "engine/ImageActions.h"
#include "engine/LibreOfficeEngine.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterImageGuardsTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  QString document;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    document = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); }
  void graphicSelectionIdentityContract() {
    const QByteArray valid=R"(4604, 1884, 3599, 1799, 0, {"id":"94057773926352","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"id":"0","kind":"1","point":{"x":"4604","y":"1884"}}],"2":[{"id":"1","kind":"2","point":{"x":"6403","y":"1884"}}],"3":[{"id":"2","kind":"3","point":{"x":"8203","y":"1884"}}],"4":[{"id":"3","kind":"4","point":{"x":"4604","y":"2783"}}],"5":[{"id":"4","kind":"5","point":{"x":"8203","y":"2783"}}],"6":[{"id":"5","kind":"6","point":{"x":"4604","y":"3683"}}],"7":[{"id":"6","kind":"7","point":{"x":"6403","y":"3683"}}],"8":[{"id":"7","kind":"8","point":{"x":"8203","y":"3683"}}]}}}})";
    QCOMPARE(lm::writerGraphicId(valid),QString("94057773926352"));
    const auto selection=lm::writerGraphicSelection(valid);
    QVERIFY(selection.valid);QCOMPARE(selection.bounds,QRect(4604,1884,3599,1799));
    QCOMPARE(selection.rotation,0);QCOMPARE(selection.handles[0],QPoint(4604,1884));
    QCOMPARE(selection.handles[7],QPoint(8203,3683));
    for(const auto &bad:QList<QByteArray>{"EMPTY","",QByteArray(valid).replace("true","false"),
        "0,0,1,1,0,{\"id\":123,\"isWriterGraphic\":true}",
        "0,0,1,1,0,{\"id\":\"../private\",\"isWriterGraphic\":true}",
        "0,0,-1,1,0,{\"id\":\"123\",\"isWriterGraphic\":true}",
        "999999999999,0,1,1,0,{\"id\":\"123\",\"isWriterGraphic\":true}",
        "0,0,1,1,0,{invalid}", QByteArray(65537,'x')})QVERIFY(lm::writerGraphicId(bad).isEmpty());
    QVERIFY(lm::writerGraphicId(QByteArray(valid).replace("\"8\":[", "\"9\":[")).isEmpty());
    QVERIFY(!lm::isImageWrapCommand(".uno:WrapThroughTransparency"));

    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/graphic-size-status-profile";
    lm::DocumentSession owned(config);
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::graphicSelectionKnown(owned) = true;
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = true;
    lm::test::SessionTestAccess::writerGraphicId(owned) = selection.id;
    lm::test::SessionTestAccess::graphicGeneration(owned) = 7;
    lm::test::SessionTestAccess::graphicBounds(owned) = selection.bounds;
    lm::test::SessionTestAccess::graphicRotation(owned) = 0;
    QVERIFY(owned.graphicSelectionSizeAvailable());
    lm::test::SessionTestAccess::readOnly(owned) = true;
    QVERIFY(owned.graphicSelectionSizeAvailable());
    lm::test::SessionTestAccess::graphicRotation(owned) = 9000;
    QVERIFY(!owned.graphicSelectionSizeAvailable());
    lm::test::SessionTestAccess::graphicRotation(owned) = 0;
    lm::test::SessionTestAccess::invalidateGraphicContext(owned);
    QVERIFY(!owned.graphicSelectionSizeAvailable());
  }
  void imageArrangeStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/image-arrange-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList ids{
        QStringLiteral("writer.imageArrangeBringToFront"),
        QStringLiteral("writer.imageArrangeForwardOne"),
        QStringLiteral("writer.imageArrangeBackOne"),
        QStringLiteral("writer.imageArrangeSendToBack"),
    };
    const QStringList unos{
        QStringLiteral(".uno:BringToFront"),
        QStringLiteral(".uno:ObjectForwardOne"),
        QStringLiteral(".uno:ObjectBackOne"),
        QStringLiteral(".uno:SendToBack"),
    };
    for (int i = 0; i < ids.size(); ++i) {
      auto *action = commands.get(ids.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Image"));
      QCOMPARE(action->uno, unos.at(i));
      QVERIFY(!action->enabled && !action->checkable && !action->stateObserved);
    }

    // Never optimistically enable without STATE_CHANGED + writable graphic selection.
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 17;
    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = true;
    lm::test::SessionTestAccess::graphicSelectionKnown(owned) = true;
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = true;
    lm::test::SessionTestAccess::writerGraphicId(owned) = QStringLiteral("12");
    lm::test::SessionTestAccess::graphicGeneration(owned) = 3;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);

    for (const auto &uno : unos) {
      lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                           uno.toUtf8() + "=enabled");
      QVERIFY(owned.imageArrangeAvailable(uno));
    }
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);

    // Non-EnabledPayload values must disable, never leak enabled.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:BringToFront=disabled"));
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:BringToFront=enabled"));
    QVERIFY(owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));

    // Read-only, view-read-only, recoveryRequired, and graphic-deselect gates.
    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled);
    lm::test::SessionTestAccess::readOnly(owned) = false;
    lm::test::SessionTestAccess::viewReadOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    lm::test::SessionTestAccess::viewReadOnly(owned) = false;
    lm::test::SessionTestAccess::recoveryRequired(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    lm::test::SessionTestAccess::recoveryRequired(owned) = false;
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = false;
    emit owned.changed();
    QVERIFY(!owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = true;
    emit owned.changed();
    QVERIFY(owned.imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));

    // Stale epoch / generation and raw UNO rejection on clean session.
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:BringToFront"), 16, 3));
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:BringToFront"), 17, 2));
    QVERIFY(!owned.imageArrange(QStringLiteral(".uno:SetObjectToForeground"), 17, 3));
    for (const auto &uno : unos) {
      owned.command(uno);
      QVERIFY(owned.imageArrangeError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.imageArrangePending());

    // Live worker + session guards, timeout/malformed quarantine, and
    // spurious ModifiedStatus=true clean no-op restoration.
    createEmptySession(QStringLiteral("image-arrange-live-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("image arrange.odt"));
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(lm::test::SessionTestAccess::engine(*session),
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [engine = lm::test::SessionTestAccess::engine(*session)] {
      engine->command(QStringLiteral(".uno:BringToFront"), {}, 802);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QVERIFY(workerUnchanged.at(0).at(2).toString().contains(QStringLiteral("arrange")));
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->graphicSelectionGeneration();
    const auto id1 = session->graphicSelectionId();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session,
                        &lm::DocumentSession::imageArrangeFinished);
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  epoch1, gen1));
    QVERIFY(session->imageArrangePending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->imageArrangeAvailable(QStringLiteral(".uno:SendToBack")));
    const auto intent1 = lm::test::SessionTestAccess::imageArrangeState(*session)->intent;
    QVERIFY(intent1 > 0);
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->imageArrange(QStringLiteral(".uno:SendToBack"),
                                   epoch1, gen1));
    QCOMPARE(lm::test::SessionTestAccess::imageArrangeState(*session)->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    finished.clear();

    // Stale/mismatched receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch1 - 1, intent1, gen1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch1, intent1 + 1, gen1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch1, intent1, gen1 + 1, id1, QStringLiteral(".uno:BringToFront"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch1, intent1, gen1, QStringLiteral("wrong-id"),
        QStringLiteral(".uno:BringToFront"), true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch1, intent1, gen1, id1, QStringLiteral(".uno:SendToBack"),
        true, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->imageArrangePending());

    // Deadline expiry quarantines safely and protects dirty state.
    lm::test::SessionTestAccess::imageArrangeState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->imageArrangePending() &&
            lm::test::SessionTestAccess::imageArrangeState(*session)->blocked);
    QVERIFY(!session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(session->dirty() &&
            lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));
    ::kill(pid1, SIGCONT);

    // Reopen clears quarantine; test malformed receipt (applied && unchanged).
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->graphicSelectionGeneration();
    const auto id2 = session->graphicSelectionId();
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  epoch2, gen2));
    const auto intent2 = lm::test::SessionTestAccess::imageArrangeState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch2, intent2, gen2, id2, QStringLiteral(".uno:BringToFront"),
        true, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(lm::test::SessionTestAccess::imageArrangeState(*session)->blocked &&
            !session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Clean no-op restores pre-dispatch dirty/history state even when Core
    // emits spurious .uno:ModifiedStatus=true before unchanged completion.
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:SendToBack")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->graphicSelectionGeneration();
    const auto id3 = session->graphicSelectionId();
    QVERIFY(!session->dirty());
    QVERIFY(session->imageArrange(QStringLiteral(".uno:SendToBack"),
                                  epoch3, gen3));
    const auto intent3 = lm::test::SessionTestAccess::imageArrangeState(*session)->intent;
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(lm::test::SessionTestAccess::confirmedDirty(*session) && session->dirty());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit lm::test::SessionTestAccess::engine(*session)->imageArrangeResult(
        epoch3, intent3, gen3, id3, QStringLiteral(".uno:SendToBack"),
        false, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[4].toBool() && finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().isEmpty());
    QVERIFY(!lm::test::SessionTestAccess::imageArrangeState(*session)->blocked);
    QVERIFY(!session->dirty() && !lm::test::SessionTestAccess::confirmedDirty(*session) &&
            !lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent3));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending retains dirty/recovery protection and clears
    // pending state cleanly.
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(2200, 3100), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(2200, 3100), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->imageArrange(QStringLiteral(".uno:BringToFront"),
                                  session->documentEpoch(),
                                  session->graphicSelectionGeneration()));
    QVERIFY(session->imageArrangePending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->imageArrangePending() &&
            !session->imageArrangeAvailable(QStringLiteral(".uno:BringToFront")));
    session->close(true);
    resetSession();
#endif
  }
  void imageAlignStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/image-align-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList horizontalIds{
        QStringLiteral("writer.imageAlignLeft"),
        QStringLiteral("writer.imageAlignCenter"),
        QStringLiteral("writer.imageAlignRight"),
    };
    const QStringList verticalIds{
        QStringLiteral("writer.imageAlignTop"),
        QStringLiteral("writer.imageAlignMiddle"),
        QStringLiteral("writer.imageAlignBottom"),
    };
    const QStringList horizontalUnos{
        QStringLiteral(".uno:ObjectAlignLeft"),
        QStringLiteral(".uno:AlignCenter"),
        QStringLiteral(".uno:ObjectAlignRight"),
    };
    const QStringList verticalUnos{
        QStringLiteral(".uno:AlignUp"),
        QStringLiteral(".uno:AlignMiddle"),
        QStringLiteral(".uno:AlignDown"),
    };
    const QStringList allIds = horizontalIds + verticalIds;
    const QStringList allUnos = horizontalUnos + verticalUnos;

    for (int i = 0; i < allIds.size(); ++i) {
      auto *action = commands.get(allIds.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Image"));
      QCOMPARE(action->uno, allUnos.at(i));
      QCOMPARE(action->checkable, i < horizontalIds.size());
      QVERIFY(!action->enabled && !action->checked && !action->stateObserved);
    }

    // Without active writable graphic selection, even STATE_CHANGED=false/true
    // must keep all 6 commands disabled and unchecked.
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 17;
    lm::test::SessionTestAccess::nativeEditStateKnown(owned) = true;
    emit owned.changed();
    for (const auto &uno : allUnos) {
      lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                           uno.toUtf8() + "=false");
      QVERIFY(!owned.imageAlignAvailable(uno));
    }
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignLeft=true"));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignLeft"))->checked);
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignLeft=false"));

    // Floating graphic selection enables all 6 (even though IsActivePayload
    // only emits =false/=true and never =enabled!).
    const QByteArray floatingPayload =
        R"(1418, 2828, 1700, 1700, 0, {"id":"12","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"1418","y":"2828"}}],"2":[{"kind":"2","point":{"x":"2268","y":"2828"}}],"3":[{"kind":"3","point":{"x":"3118","y":"2828"}}],"4":[{"kind":"4","point":{"x":"1418","y":"3678"}}],"5":[{"kind":"5","point":{"x":"3118","y":"3678"}}],"6":[{"kind":"6","point":{"x":"1418","y":"4528"}}],"7":[{"kind":"7","point":{"x":"2268","y":"4528"}}],"8":[{"kind":"8","point":{"x":"3118","y":"4528"}}]},"anchor":{"16":[{"id":"12","kind":"16","point":{"x":"1418","y":"1694"}}]}}}})";
    lm::test::SessionTestAccess::writerGraphicId(owned) = QStringLiteral("12");
    lm::test::SessionTestAccess::graphicGeneration(owned) = 3;
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(!owned.graphicSelectionAsChar());
    for (const auto &id : allIds)
      QVERIFY(commands.get(id)->enabled);

    // Horizontal checked tracking + vertical strictly non-checkable.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignCenter=true"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignMiddle=true"));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignCenter"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignLeft"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignMiddle"))->checked);
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignMiddle"))->checkable);

    // As Character graphic selection disables horizontal 3 and clears checked,
    // while keeping vertical 3 enabled.
    const QByteArray asCharPayload =
        R"(2130, 1712, 1700, 1700, 0, {"id":"12","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"2130","y":"1712"}}],"2":[{"kind":"2","point":{"x":"2980","y":"1712"}}],"3":[{"kind":"3","point":{"x":"3830","y":"1712"}}],"4":[{"kind":"4","point":{"x":"2130","y":"2562"}}],"5":[{"kind":"5","point":{"x":"3830","y":"2562"}}],"6":[{"kind":"6","point":{"x":"2130","y":"3412"}}],"7":[{"kind":"7","point":{"x":"2980","y":"3412"}}],"8":[{"kind":"8","point":{"x":"3830","y":"3412"}}]},"anchor":""}}})";
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, asCharPayload);
    QVERIFY(owned.graphicSelectionAsChar());
    for (const auto &id : horizontalIds) {
      QVERIFY(!commands.get(id)->enabled);
      QVERIFY(!commands.get(id)->checked);
    }
    for (const auto &id : verticalIds)
      QVERIFY(commands.get(id)->enabled);

    // Restore floating selection; test readOnly, viewReadOnly, recoveryRequired,
    // and deselection gates.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(!owned.graphicSelectionAsChar());
    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    for (const auto &uno : allUnos)
      QVERIFY(!owned.imageAlignAvailable(uno));
    lm::test::SessionTestAccess::readOnly(owned) = false;
    lm::test::SessionTestAccess::viewReadOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    lm::test::SessionTestAccess::viewReadOnly(owned) = false;
    lm::test::SessionTestAccess::recoveryRequired(owned) = true;
    emit owned.changed();
    QVERIFY(!owned.imageAlignAvailable(QStringLiteral(".uno:AlignUp")));
    lm::test::SessionTestAccess::recoveryRequired(owned) = false;
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled && !commands.get(id)->checked);

    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(owned.imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));

    // Stale epoch / generation, invalid UNO, and raw UNO rejection on clean session.
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), 16, 3));
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), 17, 2));
    QVERIFY(!owned.imageAlign(QStringLiteral(".uno:ObjectAlign"), 17, 3));
    for (const auto &uno : allUnos) {
      owned.command(uno);
      QVERIFY(owned.imageAlignError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.imageAlignPending());

    // Core deduplicates SfxBindings STATE_CHANGED across rapid Undo/Redo and
    // transient GRAPHIC_SELECTION EMPTY/asChar/idChanged callbacks; checked
    // state must survive transient resets while gating on live selection.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:AlignCenter=false"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=true"));
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:AlignCenter")));
    owned.command(QStringLiteral(".uno:Undo"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    emit lm::test::SessionTestAccess::engine(owned)->graphicContext(
        17, 4, QStringLiteral("12"), QRectF(1418, 2828, 1700, 1700), {}, 0,
        false);
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, asCharPayload);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION, floatingPayload);
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=false"));
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    QVERIFY(!commands.get(QStringLiteral("writer.imageAlignRight"))->checked);
    // Genuine deselection without re-selection clears checked and disables all 6.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:ObjectAlignRight=true"));
    QVERIFY(owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_GRAPHIC_SELECTION,
                         QByteArrayLiteral("EMPTY"));
    emit lm::test::SessionTestAccess::engine(owned)->graphicContext(17, 5, {}, {}, {}, 0, false);
    QVERIFY(!owned.imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
    for (const auto &id : allIds)
      QVERIFY(!commands.get(id)->enabled && !commands.get(id)->checked);

    // Live worker + session guards, timeout/malformed quarantine, and
    // spurious ModifiedStatus=true clean no-op restoration.
    createEmptySession(QStringLiteral("image-align-live-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("image align.odt"));
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(lm::test::SessionTestAccess::engine(*session),
                               &lm::LibreOfficeEngine::editUnchanged);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [engine = lm::test::SessionTestAccess::engine(*session)] {
      engine->command(QStringLiteral(".uno:ObjectAlignLeft"), {}, 803);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QVERIFY(workerUnchanged.at(0).at(2).toString().contains(QStringLiteral("align")));
    QVERIFY(!session->dirty());

    // Live worker .uno:Undo -> save -> .uno:Redo checked-state sync on Right.
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    {
      lm::CommandRegistry liveCommands(session);
      QTRY_VERIFY_WITH_TIMEOUT(
          liveCommands.get(QStringLiteral("writer.imageAlignRight"))->enabled,
          10000);
      QSignalSpy liveResults(session, &lm::DocumentSession::commandResult);
      QSignalSpy liveAligned(session,
                             &lm::DocumentSession::imageAlignFinished);
      QSignalSpy liveSaved(session, &lm::DocumentSession::saved);
      const auto liveReceipt = [&](const QString &name, int from) {
        for (int i = from; i < liveResults.size(); ++i)
          if (QJsonDocument::fromJson(liveResults[i][0].toByteArray())
                  .object()
                  .value(QStringLiteral("commandName")) == name)
            return true;
        return false;
      };
      int liveSaveCount = 0;
      const auto liveSave = [&](const QString &path) {
        session->save(QUrl::fromLocalFile(path));
        const int expected = ++liveSaveCount;
        QTRY_COMPARE_WITH_TIMEOUT(liveSaved.size(), expected, 10000);
        QVERIFY(liveSaved.last()[0].toBool());
        QTRY_VERIFY(!session->dirty());
      };
      QVERIFY(liveCommands.trigger(QStringLiteral("writer.imageAlignRight")));
      QTRY_COMPARE_WITH_TIMEOUT(liveAligned.size(), 1, 10000);
      QVERIFY(liveAligned.last()[4].toBool() && !liveAligned.last()[5].toBool());
      QTRY_VERIFY(liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      liveSave(harness.workPath() + "/image-align-live-applied.odt");

      int n = liveResults.size();
      QTRY_VERIFY(liveCommands.get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(liveCommands.trigger(QStringLiteral("edit.undo")));
      QTRY_VERIFY(liveReceipt(QStringLiteral(".uno:Undo"), n));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->imageAlignAvailable(
                  QStringLiteral(".uno:ObjectAlignRight")),
          10000);
      QTRY_VERIFY(!liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      liveSave(harness.workPath() + "/image-align-live-undone.odt");

      n = liveResults.size();
      QTRY_VERIFY(liveCommands.get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(liveCommands.trigger(QStringLiteral("edit.redo")));
      QTRY_VERIFY(liveReceipt(QStringLiteral(".uno:Redo"), n));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->imageAlignAvailable(
                  QStringLiteral(".uno:ObjectAlignRight")),
          10000);
      QTRY_VERIFY(liveCommands.get(QStringLiteral("writer.imageAlignRight"))->checked);
      QVERIFY(session->imageAlignChecked(QStringLiteral(".uno:ObjectAlignRight")));
      liveSave(harness.workPath() + "/image-align-live-redone.odt");
    }
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);

#ifdef Q_OS_UNIX
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->graphicSelectionGeneration();
    const auto id1 = session->graphicSelectionId();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session,
                        &lm::DocumentSession::imageAlignFinished);
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                epoch1, gen1));
    QVERIFY(session->imageAlignPending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->imageAlignAvailable(QStringLiteral(".uno:AlignCenter")));
    const auto intent1 = lm::test::SessionTestAccess::imageAlignState(*session)->intent;
    QVERIFY(intent1 > 0);
    // Duplicate dispatch fails without overwriting active intent.
    QVERIFY(!session->imageAlign(QStringLiteral(".uno:AlignCenter"),
                                 epoch1, gen1));
    QCOMPARE(lm::test::SessionTestAccess::imageAlignState(*session)->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    finished.clear();

    // Stale/mismatched receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch1 - 1, intent1, gen1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch1, intent1 + 1, gen1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch1, intent1, gen1 + 1, id1, QStringLiteral(".uno:ObjectAlignLeft"),
        true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch1, intent1, gen1, QStringLiteral("wrong-id"),
        QStringLiteral(".uno:ObjectAlignLeft"), true, false, {});
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch1, intent1, gen1, id1, QStringLiteral(".uno:AlignCenter"),
        true, false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->imageAlignPending());

    // Deadline expiry quarantines safely and protects dirty state.
    lm::test::SessionTestAccess::imageAlignState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->imageAlignPending() &&
            lm::test::SessionTestAccess::imageAlignState(*session)->blocked);
    QVERIFY(!session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    QVERIFY(session->dirty() &&
            lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));
    ::kill(pid1, SIGCONT);

    // Reopen clears quarantine; test malformed receipt (applied && unchanged).
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->graphicSelectionGeneration();
    const auto id2 = session->graphicSelectionId();
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                epoch2, gen2));
    const auto intent2 = lm::test::SessionTestAccess::imageAlignState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch2, intent2, gen2, id2, QStringLiteral(".uno:ObjectAlignLeft"),
        true, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[4].toBool() && !finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(lm::test::SessionTestAccess::imageAlignState(*session)->blocked &&
            !session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Clean no-op restores pre-dispatch dirty/history state even when Core
    // emits spurious .uno:ModifiedStatus=true before unchanged completion.
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:AlignUp")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->graphicSelectionGeneration();
    const auto id3 = session->graphicSelectionId();
    QVERIFY(!session->dirty());
    QVERIFY(session->imageAlign(QStringLiteral(".uno:AlignUp"),
                                epoch3, gen3));
    const auto intent3 = lm::test::SessionTestAccess::imageAlignState(*session)->intent;
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(lm::test::SessionTestAccess::confirmedDirty(*session) && session->dirty());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit lm::test::SessionTestAccess::engine(*session)->imageAlignResult(
        epoch3, intent3, gen3, id3, QStringLiteral(".uno:AlignUp"),
        false, true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[4].toBool() && finished.last()[5].toBool());
    QVERIFY(finished.last()[6].toString().isEmpty());
    QVERIFY(!lm::test::SessionTestAccess::imageAlignState(*session)->blocked);
    QVERIFY(!session->dirty() && !lm::test::SessionTestAccess::confirmedDirty(*session) &&
            !lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent3));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending retains dirty/recovery protection and clears
    // pending state cleanly.
    openInSession(fixture);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(3400, 3680), 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(3400, 3680), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                                session->documentEpoch(),
                                session->graphicSelectionGeneration()));
    QVERIFY(session->imageAlignPending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->imageAlignPending() &&
            !session->imageAlignAvailable(QStringLiteral(".uno:ObjectAlignLeft")));
    session->close(true);
    resetSession();
#endif
  }
};
QTEST_MAIN(WriterImageGuardsTests)
#include "WriterImageGuardsTests.moc"
