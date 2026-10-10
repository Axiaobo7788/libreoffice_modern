#include "document/ModernDocumentView.h"
#include <QAccessible>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <csignal>
#endif

namespace {
QList<QAccessible::Event> observedEvents;
void observeAccessibility(QAccessibleEvent *event) {
  if (event->object() && event->object()->objectName() ==
                             QLatin1String("lmFocusedAccessibleParagraph"))
    observedEvents.append(event->type());
}
} // namespace

class AccessibilityTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<QQuickWindow> window;
  std::unique_ptr<QQmlEngine> qml;
  lm::ModernDocumentView *view = nullptr;
  QString document;
  QAccessible::UpdateHandler previousHandler = nullptr;

  QAccessibleInterface *canvas() const {
    return QAccessible::queryAccessibleInterface(view);
  }
  QAccessibleInterface *paragraph() const {
    return canvas() ? canvas()->child(0) : nullptr;
  }
  QAccessibleTextInterface *text() const {
    return paragraph() ? paragraph()->textInterface() : nullptr;
  }
  void nativeKey(int code) {
    session->key(0, 0, code);
    session->key(1, 0, code);
  }
  void replaceDocument(const QString &content) {
    session->command(".uno:SelectAll");
    session->paste(content);
  }

private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    document = work.path() + "/中文 accessibility.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
    auto config = lm::RuntimeConfig::discover({}, false);
    config.profile = work.path() + "/isolated-profile";
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));
    session = std::make_unique<lm::DocumentSession>(config);
    window = std::make_unique<QQuickWindow>();
    window->setTitle("LibreOffice Modern Accessibility Tests");
    window->resize(900, 650);
    qmlRegisterType<lm::ModernDocumentView>("Lm.AccessibilityTest", 1, 0,
                                            "DocumentView");
    qml = std::make_unique<QQmlEngine>();
    QQmlComponent component(qml.get());
    component.setData("import QtQuick; import Lm.AccessibilityTest 1.0; "
                      "DocumentView { objectName: 'documentView'; "
                      "property string accessibleLabel: 'Writer document'; "
                      "Accessible.role: Accessible.Pane; "
                      "Accessible.name: accessibleLabel }",
                      QUrl());
    view = qobject_cast<lm::ModernDocumentView *>(component.create());
    QVERIFY2(view, qPrintable(component.errorString()));
    view->setParent(window->contentItem());
    view->setParentItem(window->contentItem());
    view->setWidth(900);
    view->setHeight(650);
    view->setSession(session.get());
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    // A newly enabled LOK focus listener may not yet know a paragraph.
    // Establish a real native caret event instead of accepting empty defaults.
    nativeKey(1029 | 0x2000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 10000);
    QVERIFY(canvas());
    QVERIFY(paragraph());
    QVERIFY(text());
    previousHandler = QAccessible::installUpdateHandler(observeAccessibility);
    QAccessible::setActive(true);
  }
  void boundedTreeAndRealText() {
    QCOMPARE(canvas()->role(), QAccessible::Pane);
    QVERIFY(!canvas()->textInterface());
    QCOMPARE(canvas()->text(QAccessible::Name), QString("Writer document"));
    QVERIFY(canvas()->parent());
    QVERIFY(canvas()->parent()->indexOfChild(canvas()) >= 0);
    QCOMPARE(canvas()->childCount(), 1);
    QCOMPARE(paragraph()->role(), QAccessible::Paragraph);
    QCOMPARE(paragraph()->parent(), canvas());
    QCOMPARE(canvas()->indexOfChild(paragraph()), 0);
    QCOMPARE(paragraph()->childCount(), 0);
    QVERIFY(!canvas()->child(1));
    QVERIFY(paragraph()->state().readOnly);

    replaceDocument(QString::fromUtf8(
        "Alpha café 👩‍💻 你好.\nSecond paragraph Ω."));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().contains("Second paragraph"), 10000);
    nativeKey(1028 | 0x2000); // com.sun.star.awt.Key.HOME | MOD1.
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().startsWith("Alpha"),
                             10000);
    const auto first = text()->text(0, -1);
    QCOMPARE(first, QString::fromUtf8("Alpha café 👩‍💻 你好."));
    QVERIFY(!first.contains("Second paragraph"));
    QCOMPARE(text()->characterCount(), first.size());
    QCOMPARE(paragraph()->text(QAccessible::Value), first);
    QCOMPARE(text()->cursorPosition(), 0);
    QVERIFY(text()->text(-1, 5).isEmpty());
    QVERIFY(text()->text(0, first.size() + 1).isEmpty());

    nativeKey(1029 | 0x2000); // Document end moves the real focused paragraph.
    QTRY_COMPARE_WITH_TIMEOUT(text()->text(0, -1),
                              QString::fromUtf8("Second paragraph Ω."), 10000);
    QCOMPARE(text()->cursorPosition(), text()->characterCount());
    QVERIFY(observedEvents.contains(QAccessible::TextUpdated));
    QVERIFY(observedEvents.contains(QAccessible::TextCaretMoved));
  }
  void unicodeBoundariesAndSelection() {
    nativeKey(1028 | 0x2000);
    QTRY_VERIFY_WITH_TIMEOUT(text()->text(0, -1).startsWith("Alpha"), 10000);
    int start = -1, end = -1;
    QCOMPARE(text()->textAtOffset(0, QAccessible::WordBoundary, &start, &end),
             QString("Alpha"));
    QCOMPARE(start, 0);
    QCOMPARE(end, 5);
    const auto value = text()->text(0, -1);
    const auto emoji = value.indexOf(QString::fromUtf8("👩"));
    QVERIFY(emoji >= 0);
    QCOMPARE(
        text()->textAtOffset(emoji, QAccessible::CharBoundary, &start, &end),
        QString::fromUtf8("👩‍💻"));
    QCOMPARE(end - start, QString::fromUtf8("👩‍💻").size());
    QCOMPARE(
        text()->textAtOffset(0, QAccessible::ParagraphBoundary, &start, &end),
        value);
    QCOMPARE(start, 0);
    QCOMPARE(end, value.size());
    QVERIFY(text()
                ->textAtOffset(0, QAccessible::LineBoundary, &start, &end)
                .isEmpty());
    QCOMPARE(start, -1);
    QCOMPARE(end, -1);

    nativeKey(1027 | 0x1000); // RIGHT | SHIFT creates a real native selection.
    QTRY_COMPARE_WITH_TIMEOUT(text()->selectionCount(), 1, 10000);
    text()->selection(0, &start, &end);
    QCOMPARE(start, 0);
    QCOMPARE(end, 1);
    QCOMPARE(text()->text(start, end), QString("A"));
    QVERIFY(observedEvents.contains(QAccessible::TextSelectionChanged));
    const auto selectionEvents =
        observedEvents.count(QAccessible::TextSelectionChanged);
    nativeKey(1027 | 0x1000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 2, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        observedEvents.count(QAccessible::TextSelectionChanged) >
            selectionEvents,
        10000);
    text()->selection(0, &start, &end);
    QCOMPARE(start, 0);
    QCOMPARE(end, 2);
    nativeKey(1026 | 0x1000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 1, 10000);
    const auto cursor = text()->cursorPosition();
    text()->setCursorPosition(3);
    text()->setSelection(0, 2, 5);
    text()->removeSelection(0);
    QTest::qWait(150);
    QCOMPARE(text()->cursorPosition(), cursor);
    text()->selection(0, &start, &end);
    QCOMPARE(start, 0);
    QCOMPARE(end, 1);
    text()->selection(1, &start, &end);
    QCOMPARE(start, -1);
    QCOMPARE(end, -1);
    nativeKey(1028 |
              0x2000); // Observe a known caret before reversing selection.
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->selectionCount(), 0, 10000);
    nativeKey(1027);
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 1, 10000);
    nativeKey(1026 | 0x1000); // LEFT | SHIFT makes a reversed native selection.
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->selectionCount(), 1, 10000);
    text()->selection(0, &start, &end);
    QCOMPARE(start, 0);
    QCOMPARE(end, 1);
    QCOMPARE(session->anchorPosition(), 1);
  }
  void focusScrollingAndUnknownGeometry() {
    nativeKey(1028 | 0x2000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->cursorPosition(), 0, 10000);
    auto *actions = canvas()->actionInterface();
    QVERIFY(actions);
    actions->doAction(QAccessibleActionInterface::setFocusAction());
    QVERIFY(view->hasActiveFocus());
    QCOMPARE(canvas()->focusChild(), paragraph());
    QVERIFY(paragraph()->state().focused);
    QVERIFY(!canvas()->rect().isEmpty());
    QVERIFY(paragraph()->rect().isEmpty());
    QVERIFY(text()->characterRect(0).isEmpty());
    QCOMPARE(text()->offsetAtPoint(canvas()->rect().center()), -1);
    int start = 123, end = 456;
    QVERIFY(text()->attributes(0, &start, &end).isEmpty());
    QCOMPARE(start, -1);
    QCOMPARE(end, -1);
    actions->doAction(QAccessibleActionInterface::scrollDownAction());
    const auto scrolled = view->scrollY();
    QVERIFY(scrolled > 0);
    text()->scrollToSubstring(
        1, 3); // Arbitrary offsets must never move the caret.
    QCOMPARE(text()->cursorPosition(), 0);
    QCOMPARE(view->scrollY(), scrolled);
    text()->scrollToSubstring(0, 0); // Supported caret visibility request.
    QCOMPARE(text()->cursorPosition(), 0);
    QVERIFY(view->scrollY() < scrolled);
    QVERIFY(view->boundingRect().intersects(view->caretItemRectangle()));
  }
  void manyParagraphsDoNotCreateNodes() {
    QString content;
    for (int i = 0; i < 1600; ++i)
      content += QString("Paragraph %1 real engine text.\n").arg(i);
    content += "Last real paragraph.";
    replaceDocument(content);
    QTRY_COMPARE_WITH_TIMEOUT(text()->text(0, -1),
                              QString("Last real paragraph."), 15000);
    QCOMPARE(canvas()->childCount(), 1);
    QCOMPARE(paragraph()->childCount(), 0);
    QCOMPARE(text()->characterCount(), 20);
    nativeKey(1028 | 0x2000);
    QTRY_COMPARE_WITH_TIMEOUT(text()->text(0, -1),
                              QString("Paragraph 0 real engine text."), 10000);
    QCOMPARE(canvas()->childCount(), 1);
    nativeKey(1024 | 0x2000); // DOWN | MOD1 advances by paragraph in Writer.
    QTRY_VERIFY_WITH_TIMEOUT(
        text()->text(0, -1) != QString("Paragraph 0 real engine text."), 10000);
    QVERIFY(!text()->text(0, -1).contains("Last real paragraph"));
  }
  void helperCrashClearsSnapshot() {
#ifdef Q_OS_UNIX
    const auto ownHelper = session->engineProcessId();
    QVERIFY(ownHelper > 0);
    QVERIFY(text()->characterCount() > 0);
    QVERIFY(session->dirty());
    QCOMPARE(::kill(pid_t(ownHelper), SIGKILL), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(session->dirty());
    QVERIFY(session->recoveryRequired());
    QCOMPARE(text()->characterCount(), 0);
    QCOMPARE(text()->cursorPosition(), -1);
    QCOMPARE(text()->selectionCount(), 0);
    QVERIFY(paragraph()->state().disabled);
    // Explicitly discard this suite's own generated unsaved stress content.
    // A normal application open still has to go through data-loss protection.
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QVERIFY(session->engineProcessId() != ownHelper);
    nativeKey(1029 | 0x2000);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(text()->text(0, -1).contains("Page 8, line 18."),
                             10000);
    QVERIFY(!text()->text(0, -1).contains("Paragraph 0 real engine text."));
#else
    QSKIP("Helper crash injection unavailable on this platform");
#endif
  }
  void closeClearsSnapshot() {
    session->close(true);
    QTRY_VERIFY(!session->ready());
    QVERIFY(!session->textContextValid());
    QCOMPARE(text()->characterCount(), 0);
    QCOMPARE(text()->cursorPosition(), -1);
    QCOMPARE(text()->selectionCount(), 0);
    QVERIFY(text()->text(0, -1).isEmpty());
    QVERIFY(paragraph()->state().disabled);
    QCOMPARE(canvas()->childCount(), 1);
  }
  void cleanupTestCase() {
    QAccessible::installUpdateHandler(previousHandler);
    window.reset();
    qml.reset();
    view = nullptr;
    session.reset();
  }
};
QTEST_MAIN(AccessibilityTests)
#include "AccessibilityTests.moc"
