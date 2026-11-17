#include "document/DocumentInputAdapter.h"
#include "document/ModernDocumentView.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QFile>
#include <QInputMethodEvent>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <cmath>

class InputTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<QQuickWindow> window;
  lm::ModernDocumentView *view = nullptr;
  QString document;
  void key(int code, int character = 0) {
    session->key(LOK_KEYEVENT_KEYINPUT, character, code);
    session->key(LOK_KEYEVENT_KEYUP, character, code);
  }
  void text(const QString &value) {
    session->command(".uno:SelectAll");
    session->paste(value);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), value, 5000);
    key(1029); // com.sun.star.awt.Key.END
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(), value.size(), 5000);
  }
  QString selected() {
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    if (!selection.wait(5000))
      return QStringLiteral("<timeout>");
    return selection.first().first().toString();
  }
private slots:
  void initTestCase() { QVERIFY(work.isValid()); }
  void init() {
    if (!QString::fromLatin1(QTest::currentTestFunction()).startsWith("native"))
      return;
    if (!session) {
      const auto source = qEnvironmentVariable("LM_TEST_DOCUMENT");
      QVERIFY2(!source.isEmpty(),
               "LM_TEST_DOCUMENT must be a generated fixture");
      document = work.path() + "/输入 fixture.odt";
      QVERIFY(QFile::copy(source, document));
      auto config = lm::RuntimeConfig::discover();
      config.profile = work.path() + "/input-profile";
      QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));
      session = std::make_unique<lm::DocumentSession>(config);
      window = std::make_unique<QQuickWindow>();
      window->setTitle("LibreOffice Modern Input Tests");
      window->resize(800, 600);
      view = new lm::ModernDocumentView(window->contentItem());
      view->setSize(QSizeF(800, 600));
      view->setSession(session.get());
      window->show();
      QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    }
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             15000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    view->forceActiveFocus();
  }
  void adapterTapPanCancel() {
    lm::DocumentInputAdapter adapter;
    adapter.setThreshold(10);
    QSignalSpy taps(&adapter, &lm::DocumentInputAdapter::tap);
    QSignalSpy pans(&adapter, &lm::DocumentInputAdapter::pan);
    adapter.begin({QPointF(20, 30)});
    adapter.move({QPointF(24, 32)});
    adapter.end();
    QCOMPARE(taps.size(), 1);
    QCOMPARE(taps.first().first().toPointF(), QPointF(24, 32));
    adapter.begin({QPointF(20, 30)});
    adapter.move({QPointF(20, 50)});
    adapter.move({QPointF(23, 70)});
    adapter.end();
    QCOMPARE(taps.size(), 1);
    QCOMPARE(pans.size(), 2);
    QCOMPARE(pans.last().first().toPointF(), QPointF(3, 20));
    adapter.begin({QPointF(1, 2)});
    adapter.cancel();
    adapter.end();
    QCOMPARE(taps.size(), 1);
    QVERIFY(adapter.acceptsMouse(Qt::MouseEventNotSynthesized));
    QVERIFY(!adapter.acceptsMouse(Qt::MouseEventSynthesizedByQt));
  }
  void adapterPinchAndRemainingFinger() {
    lm::DocumentInputAdapter adapter;
    QSignalSpy pinch(&adapter, &lm::DocumentInputAdapter::pinch);
    QSignalSpy taps(&adapter, &lm::DocumentInputAdapter::tap);
    QSignalSpy pans(&adapter, &lm::DocumentInputAdapter::pan);
    adapter.begin({QPointF(0, 0), QPointF(20, 0)});
    adapter.move({QPointF(0, 10), QPointF(40, 10)});
    QCOMPARE(pinch.size(), 1);
    QCOMPARE(pinch.first()[0].toReal(), 2.0);
    QCOMPARE(pinch.first()[1].toPointF(), QPointF(20, 10));
    QCOMPARE(pinch.first()[2].toPointF(), QPointF(10, 10));
    adapter.move({QPointF(50, 100)});
    adapter.end();
    QCOMPARE(taps.size(), 0);
    QCOMPARE(pans.size(), 0);
    QCOMPARE(adapter.mode(), lm::DocumentInputAdapter::Idle);
  }
  void adapterHoldAndSelectionHandles() {
    lm::DocumentInputAdapter adapter;
    adapter.setHoldInterval(20);
    QSignalSpy holds(&adapter, &lm::DocumentInputAdapter::longPress);
    QSignalSpy taps(&adapter, &lm::DocumentInputAdapter::tap);
    QSignalSpy handles(&adapter,
                       &lm::DocumentInputAdapter::selectionHandleMoved);
    adapter.begin({QPointF(80, 100)});
    QTRY_COMPARE_WITH_TIMEOUT(holds.size(), 1, 500);
    adapter.end();
    QCOMPARE(taps.size(), 0);
    adapter.setSelectionHandles(QRectF(0, 0, 44, 44), QRectF(100, 0, 44, 44));
    adapter.begin({QPointF(10, 10)});
    adapter.move({QPointF(25, 30)});
    adapter.end();
    QCOMPARE(handles.size(), 1);
    QVERIFY(handles.first()[0].toBool());
    QCOMPARE(handles.first()[1].toPointF(), QPointF(37, 20));
    adapter.begin({QPointF(120, 10)});
    adapter.move({QPointF(140, 40)});
    adapter.end();
    QCOMPARE(handles.size(), 2);
    QVERIFY(!handles.last()[0].toBool());
    QCOMPARE(holds.size(), 1);
  }
  void adapterStylusRecognition() {
    lm::DocumentInputAdapter adapter;
    QSignalSpy pen(&adapter, &lm::DocumentInputAdapter::stylusInput);
    adapter.begin({QPointF(1, 1)});
    adapter.stylus(QEvent::TabletPress, QPointF(30, 40), 0.7,
                   QPointingDevice::PointerType::Pen);
    QCOMPARE(adapter.mode(), lm::DocumentInputAdapter::Stylus);
    adapter.stylus(QEvent::TabletMove, QPointF(35, 45), 1.5,
                   QPointingDevice::PointerType::Pen);
    adapter.stylus(QEvent::TabletRelease, QPointF(35, 45), 0,
                   QPointingDevice::PointerType::Pen);
    QCOMPARE(pen.size(), 3);
    QCOMPARE(pen[0][0].toInt(), 0);
    QCOMPARE(pen[1][2].toReal(), 1.0);
    QCOMPARE(pen[2][0].toInt(), 2);
    QCOMPARE(pen[0][3].toInt(), int(QPointingDevice::PointerType::Pen));
    QCOMPARE(adapter.mode(), lm::DocumentInputAdapter::Idle);
    adapter.stylus(QEvent::TabletMove, QPointF(40, 50), 0,
                   QPointingDevice::PointerType::Pen);
    QCOMPARE(pen.last()[0].toInt(), 3); // Hover never means a pressed button.
    adapter.stylus(QEvent::TabletPress, QPointF(40, 50), 0.4,
                   QPointingDevice::PointerType::Pen);
    adapter.cancel();
    QCOMPARE(pen.last()[0].toInt(),
             2); // Losing focus releases the native drag.
  }
  void nativeContextSelection() {
    QVERIFY(session && session->ready());
    text(QStringLiteral("Alpha 中文"));
    QCOMPARE(view->inputMethodQuery(Qt::ImSurroundingText).toString(),
             QStringLiteral("Alpha 中文"));
    QCOMPARE(view->inputMethodQuery(Qt::ImCursorPosition).toInt(), 8);
    QCOMPARE(view->inputMethodQuery(Qt::ImAnchorPosition).toInt(), 8);
    QVERIFY(!view->inputMethodQuery(Qt::ImAbsolutePosition).isValid());
    key(1026 |
        0x1000); // Shift+LEFT: actual Core selection, not a local mirror.
    QTRY_COMPARE_WITH_TIMEOUT(
        view->inputMethodQuery(Qt::ImCurrentSelection).toString(),
        QStringLiteral("文"), 5000);
    QCOMPARE(view->inputMethodQuery(Qt::ImTextBeforeCursor).toString(),
             QStringLiteral("Alpha 中"));
    QCOMPARE(view->inputMethodQuery(Qt::ImTextAfterCursor).toString(),
             QStringLiteral("文"));
    QCOMPARE(view->inputMethodQuery(Qt::ImCursorPosition).toInt(), 7);
    QCOMPARE(view->inputMethodQuery(Qt::ImAnchorPosition).toInt(), 8);
    QCOMPARE(selected(), QStringLiteral("文"));
    const auto emojiParagraph = QStringLiteral("Alpha 中文🙂");
    text(emojiParagraph);
    QCOMPARE(view->inputMethodQuery(Qt::ImCursorPosition).toInt(), 10);
    key(1026 | 0x1000);
    QTRY_COMPARE_WITH_TIMEOUT(
        view->inputMethodQuery(Qt::ImCurrentSelection).toString(),
        QStringLiteral("🙂"), 5000);
    QCOMPARE(view->inputMethodQuery(Qt::ImCursorPosition).toInt(), 8);
    QCOMPARE(view->inputMethodQuery(Qt::ImAnchorPosition).toInt(), 10);
    QCOMPARE(selected(), QStringLiteral("🙂"));
  }
  void nativeReplacementAndRejectedRanges() {
    QVERIFY(session && session->ready());
    text(QStringLiteral("abcdef"));
    key(1026);
    key(1026);
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(), 4, 5000);
    QInputMethodEvent replacement;
    replacement.setCommitString(QStringLiteral("中文"), -2, 3);
    QCoreApplication::sendEvent(view, &replacement);
    QVERIFY(replacement.isAccepted());
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("ab中文f"), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(), 4, 5000);
    QSignalSpy rejected(view, &lm::ModernDocumentView::inputMethodRejected);
    QInputMethodEvent unsafe;
    unsafe.setCommitString(QStringLiteral("BAD"), -1, 1);
    QCoreApplication::sendEvent(view, &unsafe);
    QVERIFY(!unsafe.isAccepted());
    QCOMPARE(rejected.size(), 1);
    QCOMPARE(session->surroundingText(), QStringLiteral("ab中文f"));
    QInputMethodEvent offCursor;
    offCursor.setCommitString(QStringLiteral("BAD"), 1, 1);
    QCoreApplication::sendEvent(view, &offCursor);
    QVERIFY(!offCursor.isAccepted());
    QCOMPARE(rejected.size(), 2);
    QInputMethodEvent selection(
        {},
        {QInputMethodEvent::Attribute(QInputMethodEvent::Selection, 0, 1, {})});
    QCoreApplication::sendEvent(view, &selection);
    QVERIFY(!selection.isAccepted());
    QCOMPARE(rejected.size(), 3);
    text(QStringLiteral("abc"));
    QSignalSpy stale(session.get(), &lm::DocumentSession::replacementRejected);
    key(512 + Qt::Key_X - Qt::Key_A, 'x');
    // GUI still has the previous native snapshot. The helper must revalidate
    // after the preceding key executes instead of trusting the stale request.
    QVERIFY(session->replaceTextContext(QStringLiteral("abc"), 3, -1, 1,
                                        QStringLiteral("BAD")));
    QTRY_COMPARE_WITH_TIMEOUT(stale.size(), 1, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("abcx"), 5000);
  }
  void nativePreeditCommitCancelAndGeometry() {
    QVERIFY(session && session->ready());
    text(QStringLiteral("Start "));
    QSignalSpy rejected(view, &lm::ModernDocumentView::inputMethodRejected);
    QInputMethodEvent preedit(
        QStringLiteral("nihao"),
        {QInputMethodEvent::Attribute(QInputMethodEvent::Cursor, 0, 1, {})});
    QCoreApplication::sendEvent(view, &preedit);
    QVERIFY(preedit.isAccepted());
    QCOMPARE(view->preedit(), QStringLiteral("nihao"));
    QCOMPARE(view->preeditCursorPosition(), 0);
    QVERIFY(view->preeditCursorVisible());
    QInputMethodEvent interiorCursor(
        QStringLiteral("nihao"),
        {QInputMethodEvent::Attribute(QInputMethodEvent::Cursor, 2, 0, {})});
    QCoreApplication::sendEvent(view, &interiorCursor);
    QVERIFY(interiorCursor.isAccepted());
    QCOMPARE(view->preedit(), QStringLiteral("nihao"));
    QCOMPARE(view->preeditCursorPosition(), 2);
    QVERIFY(!view->preeditCursorVisible());
    for (const auto query :
         {Qt::ImSurroundingText, Qt::ImCurrentSelection, Qt::ImCursorPosition,
          Qt::ImAnchorPosition, Qt::ImTextBeforeCursor, Qt::ImTextAfterCursor})
      QVERIFY(!view->inputMethodQuery(query).isValid());
    QVERIFY(view->inputMethodQuery(Qt::ImEnabled).toBool());
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("你好"));
    QCoreApplication::sendEvent(view, &commit);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("Start 你好"), 5000);
    QCOMPARE(rejected.size(), 0);
    QInputMethodEvent cancelledPreedit(QStringLiteral("quxiao"), {});
    QCoreApplication::sendEvent(view, &cancelledPreedit);
    QInputMethodEvent cancel;
    QCoreApplication::sendEvent(view, &cancel);
    QVERIFY(view->preedit().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("Start 你好"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(session->caret().height() > 0, 5000);
    view->setZoom(1.5);
    const auto expected = view->documentRectToItem(session->caret());
    auto query = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    QCOMPARE(query.topLeft(), expected.topLeft());
    QCOMPARE(query.height(), expected.height());
    // Scroll must update the candidate rectangle synchronously, before a frame.
    view->setSize(QSizeF(300, 80));
    view->setScrollY(0);
    const auto before = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    view->setScrollY(40);
    query = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    QCOMPARE(query.topLeft(), view->documentToItem(session->caret().topLeft()));
    QVERIFY(view->scrollY() > 0);
    QCOMPARE(query.top(), before.top() - view->scrollY());
    QVERIFY(query.width() >= 1.5);
    // Qt converts these logical item coordinates to window/screen/DPR itself.
    QVERIFY(window->devicePixelRatio() > 0);
    qInfo() << "Input runtime DPR" << window->devicePixelRatio()
            << "graphics API"
            << int(window->rendererInterface()->graphicsApi());
    if (qEnvironmentVariableIsSet("LM_EXPECTED_DPR"))
      QCOMPARE(window->devicePixelRatio(),
               qEnvironmentVariable("LM_EXPECTED_DPR").toDouble());
  }
  void nativeTouchQtRouting() {
    QVERIFY(session && session->ready());
    view->setSize(QSizeF(800, 600));
    view->setZoom(1);
    view->setScrollY(0);
    QTRY_VERIFY_WITH_TIMEOUT(view->visibleTileCount() > 0, 5000);
    std::unique_ptr<QPointingDevice> touch(QTest::createTouchDevice());
    QTest::touchEvent(window.get(), touch.get())
        .press(0, QPoint(300, 300), window.get());
    QTest::touchEvent(window.get(), touch.get())
        .move(0, QPoint(300, 240), window.get());
    QTRY_VERIFY_WITH_TIMEOUT(view->scrollY() >= 50, 1000);
    QTest::touchEvent(window.get(), touch.get())
        .release(0, QPoint(300, 240), window.get());
    const auto before = view->zoom();
    QTest::touchEvent(window.get(), touch.get())
        .press(0, QPoint(200, 250), window.get())
        .press(1, QPoint(400, 250), window.get());
    QTest::touchEvent(window.get(), touch.get())
        .move(0, QPoint(150, 250), window.get())
        .move(1, QPoint(450, 250), window.get());
    QTRY_VERIFY_WITH_TIMEOUT(view->zoom() > before * 1.4, 1000);
    QTest::touchEvent(window.get(), touch.get())
        .release(0, QPoint(150, 250), window.get())
        .release(1, QPoint(450, 250), window.get());
    QSignalSpy pen(view, &lm::ModernDocumentView::stylusRecognized);
    QPointingDevice stylus(
        "input-test pen", 999, QInputDevice::DeviceType::Stylus,
        QPointingDevice::PointerType::Pen,
        QInputDevice::Capability::Position | QInputDevice::Capability::Pressure,
        1, 1);
    QTabletEvent press(QEvent::TabletPress, &stylus, QPointF(300, 300),
                       QPointF(window->mapToGlobal(QPoint(300, 300))), 0.6, 0,
                       0, 0, 0, 0, Qt::NoModifier, Qt::LeftButton,
                       Qt::LeftButton);
    QCoreApplication::sendEvent(view, &press);
    QVERIFY(press.isAccepted());
    QCOMPARE(pen.size(), 1);
    QCOMPARE(pen.first()[0].toReal(), 0.6);
    QTabletEvent release(QEvent::TabletRelease, &stylus, QPointF(300, 300),
                         QPointF(window->mapToGlobal(QPoint(300, 300))), 0, 0,
                         0, 0, 0, 0, Qt::NoModifier, Qt::LeftButton,
                         Qt::NoButton);
    QCoreApplication::sendEvent(view, &release);
    QCOMPARE(pen.size(), 2);
    view->setZoom(1);
    view->setScrollY(0);
    text(QStringLiteral("Hello touch"));
    QTRY_VERIFY_WITH_TIMEOUT(session->caret().height() > 0, 5000);
    const auto endX = session->caret().x();
    key(1028); // HOME to the start of the current short paragraph.
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(), 0, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(session->caret().x() < endX, 5000);
    const auto wordPoint =
        (view->documentToItem(session->caret().center()) + QPointF(8, 0))
            .toPoint();
    QTest::touchEvent(window.get(), touch.get())
        .press(0, wordPoint, window.get());
    QTRY_VERIFY_WITH_TIMEOUT(view->selectionHandlesVisible(), 1500);
    QTest::touchEvent(window.get(), touch.get())
        .release(0, wordPoint, window.get());
    QCOMPARE(selected(), QStringLiteral("Hello"));
    const auto startHandle = view->selectionStartHandle();
    QVERIFY(startHandle.width() >= 48 && startHandle.height() >= 48);
    const auto grip = startHandle.center().toPoint();
    QTest::touchEvent(window.get(), touch.get()).press(0, grip, window.get());
    QTest::touchEvent(window.get(), touch.get())
        .move(0, grip + QPoint(16, 0), window.get());
    QTest::touchEvent(window.get(), touch.get())
        .release(0, grip + QPoint(16, 0), window.get());
    QTRY_VERIFY_WITH_TIMEOUT(
        view->inputMethodQuery(Qt::ImCurrentSelection).toString().size() > 0 &&
            view->inputMethodQuery(Qt::ImCurrentSelection).toString().size() <
                5,
        5000);
    const auto resizedSelection = selected();
    QVERIFY(resizedSelection.size() > 0 && resizedSelection.size() < 5);
  }
  void nativeWholePageZoom() {
    QVERIFY(session && session->ready());
    view->setSize(QSizeF(800, 600));
    QTRY_VERIFY_WITH_TIMEOUT(view->wholePageZoomAvailable(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(view->optimalZoomAvailable(), 10000);
    const auto firstPage = session->currentPhysicalPageExtent();
    QVERIFY(firstPage.width() > 0 && firstPage.height() > 0);
    const auto optimalExtent = [&] {
      const auto rulerWidth = session->horizontalRulerPageWidthMm100();
      const auto start = session->horizontalRulerLeftOffsetMm100() +
                         session->horizontalRulerMargin1Mm100();
      const auto end = session->horizontalRulerLeftOffsetMm100() +
                       session->horizontalRulerMargin2Mm100();
      const auto scale = firstPage.width() / rulerWidth;
      return QRectF(firstPage.x() + start * scale, firstPage.y(),
                    (end - start) * scale, firstPage.height());
    }();
    QVERIFY(optimalExtent.width() > 0);
    const auto expectedOptimal = std::clamp(
        (view->width() - 32) * 15.0 / optimalExtent.width(), 0.25, 3.0);
    view->setZoom(1.25);
    view->setScrollX(0);
    view->zoomToOptimal();
    QVERIFY(std::abs(view->zoom() - expectedOptimal) < 0.001);
    const auto optimalVisible = view->documentRectToItem(optimalExtent);
    QVERIFY(optimalVisible.left() >= 15 &&
            optimalVisible.right() <= view->width() - 15);
    QVERIFY(!session->dirty());
    const auto expected = std::clamp(
        std::min((view->width() - 32) * 15.0 / firstPage.width(),
                 (view->height() - view->documentTopMargin() - 16) * 15.0 /
                     firstPage.height()),
        0.25, 3.0);
    view->setZoom(1.75);
    view->setScrollX(200);
    view->setScrollY(400);
    view->zoomToFit();
    QVERIFY(std::abs(view->zoom() - expected) < 0.001);
    const auto visible = view->documentRectToItem(firstPage);
    QVERIFY(visible.left() >= 15 && visible.right() <= view->width() - 15);
    QVERIFY(visible.top() >= view->documentTopMargin() - 1);
    QVERIFY(visible.bottom() <= view->height() - 15);
    QVERIFY(!session->dirty());

    QTRY_VERIFY_WITH_TIMEOUT(session->pageNavigationAvailable(), 10000);
    QSignalSpy navigated(session.get(), &lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(2, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_COMPARE(session->currentPhysicalPage(), 2);
    QTRY_VERIFY(session->currentPhysicalPageExtent().y() > firstPage.y());
    QTRY_VERIFY(view->optimalZoomAvailable());
    view->zoomToFit();
    const auto secondVisible =
        view->documentRectToItem(session->currentPhysicalPageExtent());
    QVERIFY(secondVisible.left() >= 15 &&
            secondVisible.right() <= view->width() - 15);
    QVERIFY(secondVisible.top() >= view->documentTopMargin() - 1);
    QVERIFY(secondVisible.bottom() <= view->height() - 15);
    QVERIFY(!session->dirty());
  }
  void nativeCloseCancelsInput() {
    QVERIFY(session && session->ready());
    text(QStringLiteral("Lifecycle"));
    QInputMethodEvent preedit(QStringLiteral("nihao"), {});
    QCoreApplication::sendEvent(view, &preedit);
    QVERIFY(!view->preedit().isEmpty());
    session->close(true);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 5000);
    QVERIFY(view->preedit().isEmpty());
    QVERIFY(!view->inputMethodQuery(Qt::ImEnabled).toBool());
    QVERIFY(view->inputMethodQuery(Qt::ImSurroundingText).toString().isEmpty());
    QVERIFY(view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
    QInputMethodEvent unavailable(QStringLiteral("wrong"), {});
    QCoreApplication::sendEvent(view, &unavailable);
    QVERIFY(!unavailable.isAccepted());
    QVERIFY(view->preedit().isEmpty());
  }
  void cleanupTestCase() {
    window.reset();
    view = nullptr;
    session.reset();
  }
};
QTEST_MAIN(InputTests)
#include "InputTests.moc"
