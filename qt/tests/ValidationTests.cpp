#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include <QAccessible>
#include <QClipboard>
#include <QFile>
#include <QInputMethodEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
class ValidationTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  lm::StressTableModel table;
  lm::StressListModel styles{"Style", 50000}, properties{"Property", 100000};
  lm::StressTreeModel navigator;
  std::unique_ptr<QQmlApplicationEngine> engine;
  QQuickWindow *window = nullptr;
  lm::ModernDocumentView *view = nullptr;
  QString document, evidence;
  QJsonObject metrics;
  QString selectedText() {
    QSignalSpy spy(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    if (!spy.wait(5000))
      return "<selection timeout>";
    return spy.first().first().toString();
  }
  void resetText(const QString &text) {
    commands->trigger("edit.selectAll");
    session->paste(text);
    QTest::qWait(250);
  }
  void screenshot(const QString &name) {
    QTest::qWait(100);
    auto image = window->grabWindow();
    QVERIFY2(!image.isNull(),
             "Wayland window capture must contain rendered pixels");
    QVERIFY(image.save(evidence + '/' + name + ".png"));
  }
private slots:
  void initTestCase() {
    QElapsedTimer clock;
    clock.start();
    evidence = qEnvironmentVariable("LM_TEST_EVIDENCE", work.path());
    QDir().mkpath(evidence);
    qputenv("LM_LO_PROFILE", (work.path() + "/isolated-profile").toUtf8());
        document = work.path() + "/中文 session.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
    qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                            "ModernDocumentView");
    qmlRegisterUncreatableType<lm::DocumentSession>(
        "Lm.Native", 1, 0, "DocumentSession", "C++ owned");
    qmlRegisterUncreatableType<lm::CommandRegistry>(
        "Lm.Native", 1, 0, "CommandRegistry", "C++ owned");
    qmlRegisterUncreatableType<lm::Command>("Lm.Native", 1, 0, "Command",
                                            "C++ owned");
    session = std::make_unique<lm::DocumentSession>(
        lm::RuntimeConfig::discover({}, true));
    commands = std::make_unique<lm::CommandRegistry>(session.get());
    engine = std::make_unique<QQmlApplicationEngine>();
    auto *c = engine->rootContext();
    c->setContextProperty("documentSession", session.get());
    c->setContextProperty("commandRegistry", commands.get());
    c->setContextProperty("tableModel", &table);
    c->setContextProperty("stylesModel", &styles);
    c->setContextProperty("propertiesModel", &properties);
    c->setContextProperty("navigatorModel", &navigator);
    engine->load(QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/Main.qml")));
    QVERIFY(!engine->rootObjects().isEmpty());
    window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    metrics["shellStartupMs"] = clock.nsecsElapsed() / 1e6;
    metrics["platform"] = QGuiApplication::platformName();
    metrics["dpr"] = window->devicePixelRatio();
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 15000);
    metrics["documentOpenMs"] = session->openMs();
    metrics["firstTileMs"] = session->firstTileMs();
  }
  void runtimeIsolation() {
    auto c = lm::RuntimeConfig::discover("/missing-validation-runtime", false);
    QVERIFY(!c.validate().isEmpty());
    c = lm::RuntimeConfig::discover({}, true);
    c.profile = QDir::homePath() + "/.config/libreoffice/4/user";
    QVERIFY(!c.validate().isEmpty());
  }
  void renderingAndViewport() {
    QVERIFY(session->documentSize().height() > 50000);
    QVERIFY(view->visibleTileCount() > 0);
    screenshot("document-desktop");
    QElapsedTimer clock;
    clock.start();
    for (int i = 0; i < 40; ++i) {
      view->setScrollY(i * 1000);
      QTest::qWait(8);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->cacheKiB() > 0, 10000);
    metrics["rapidScrollWallMs"] = clock.nsecsElapsed() / 1e6;
    clock.restart();
    view->setZoom(1.5);
    QSignalSpy tiles(session.get(), &lm::DocumentSession::tilesChanged);
    QVERIFY(tiles.wait(10000));
    metrics["zoomFirstBatchMs"] = clock.nsecsElapsed() / 1e6;
    for (int i = 0; i < 24; ++i) {
      view->setZoom(i % 2 ? 0.75 : 1.75);
      QTest::qWait(8);
    }
    view->setZoom(1);
    view->setScrollY(0);
    QTest::qWait(300);
    QVERIFY(session->cacheKiB() <= 48 * 1024);
    metrics["tileCacheKiB"] = session->cacheKiB();
    window->resize(800, 760);
    QTest::qWait(150);
    screenshot("document-tablet");
    window->resize(390, 700);
    QTest::qWait(150);
    screenshot("document-phone");
    window->resize(1280, 820);
  }
  void keyboardAndIme() {
    resetText("Alpha");
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End);
    for (char c : QByteArray(" test"))
      QTest::keyClick(window, c);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTest::keyClick(window, Qt::Key_Delete);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Up);
    QTest::keyClick(window, Qt::Key_Down);
    QInputMethodEvent preedit("ni", {});
    QCoreApplication::sendEvent(view, &preedit);
    QCOMPARE(view->preedit(), QString("ni"));
    QInputMethodEvent update("nihao", {});
    QCoreApplication::sendEvent(view, &update);
    QInputMethodEvent commit;
    commit.setCommitString("你好");
    QCoreApplication::sendEvent(view, &commit);
    QInputMethodEvent second;
    second.setCommitString("世界");
    QCoreApplication::sendEvent(view, &second);
    QInputMethodEvent cancelStart("quxiao", {});
    QCoreApplication::sendEvent(view, &cancelStart);
    QInputMethodEvent cancel;
    QCoreApplication::sendEvent(view, &cancel);
    QTest::qWait(300);
    commands->trigger("edit.selectAll");
    QTest::qWait(120);
    auto text = selectedText();
    qInfo() << "IME selected document:" << text;
    QVERIFY(text.contains("你好世界"));
    QVERIFY(!text.contains("quxiao"));
    QVERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
    QCOMPARE(view->inputMethodQuery(Qt::ImEnabled).toBool(), true);
    QVERIFY(session->revision() > 0);
  }
  void commandsAndClipboard() {
    resetText("Command state");
    view->forceActiveFocus();
    QSignalSpy states(session.get(), &lm::DocumentSession::commandState);
    commands->trigger("edit.selectAll");
    commands->trigger("writer.bold");
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 5000);
    QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.italic")->checked, 5000);
    QVERIFY(commands->trigger("writer.underline"));
    QVERIFY(commands->trigger("writer.alignLeft"));
    QVERIFY(commands->trigger("writer.alignCenter"));
    QVERIFY(commands->trigger("writer.alignRight"));
    QVERIFY(commands->trigger("writer.heading1"));
    QTest::qWait(250);
    QVERIFY(states.count() > 0);
    QVERIFY(commands->trigger("edit.undo"));
    QTest::qWait(100);
    QVERIFY(commands->trigger("edit.redo"));
    commands->trigger("edit.selectAll");
    commands->trigger("edit.copy");
    QTRY_VERIFY_WITH_TIMEOUT(
        QGuiApplication::clipboard()->text().contains("Command state"), 5000);
    QVERIFY(QGuiApplication::clipboard()->mimeData()->hasHtml());
    auto *mime = new QMimeData;
    mime->setHtml("<p><b>Rich clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(mime);
    commands->trigger("edit.paste");
    QTest::qWait(250);
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QVERIFY(selectedText().contains("Rich clipboard 中文"));
    commands->trigger("edit.cut");
    QTest::qWait(200);
    session->paste("Plain clipboard");
    QTest::qWait(200);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.odt"));
    QVERIFY(saved.wait(10000));
    QVERIFY(saved.first().first().toBool());
    session->open(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.odt"));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    commands->trigger("edit.selectAll");
    QTest::qWait(150);
    QVERIFY(selectedText().contains("Plain clipboard"));
  }
  void pointerMenusAndDrops() {
    resetText("Mouse selection validation");
    view->forceActiveFocus();
    QTest::qWait(200);
    const auto pos = view->mapToScene(QPointF(250, 80)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseMove(window, pos + QPoint(120, 0));
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        pos + QPoint(120, 0));
    QSignalSpy context(view, &lm::ModernDocumentView::contextMenuRequested);
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, pos);
    QTRY_VERIFY(context.count() > 0);
    QTest::keyClick(window, Qt::Key_Escape);
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(context.count() > 1);
    QTest::keyClick(window, Qt::Key_Escape);
    QMimeData mime;
    mime.setText(" DROPPED_TEXT");
    QDragEnterEvent enter(QPoint(20, 20), Qt::CopyAction, &mime, Qt::LeftButton,
                          Qt::NoModifier);
    QCoreApplication::sendEvent(view, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(QPointF(20, 20), Qt::CopyAction, &mime, Qt::LeftButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(view, &drop);
    QVERIFY(drop.isAccepted());
    QTest::qWait(200);
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QVERIFY(selectedText().contains("DROPPED_TEXT"));
  }
  void skinDensityAndAccessibility() {
    auto *dialog = window->findChild<QObject *>("appearanceDialog");
    QVERIFY(dialog);
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    screenshot("palette");
    QMetaObject::invokeMethod(palette, "close");
    auto *accessible = QAccessible::queryAccessibleInterface(view);
    QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    QVERIFY(accessible->parent());
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY(window->activeFocusItem());
    // Change actual semantic theme via its QML singleton, using a small
    // component in the same engine.
    QQmlComponent theme(engine.get());
    theme.setData(
        "import QtQuick; import 'components'; QtObject { function configure(s: "
        "int, d: int, n: bool) { LmTheme.skin=s; LmTheme.density=d; "
        "LmTheme.dark=n } }",
        QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/ThemeHarness.qml")));
    std::unique_ptr<QObject> controller(theme.create());
    QVERIFY2(controller != nullptr, qPrintable(theme.errorString()));
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true}) {
          QVERIFY(QMetaObject::invokeMethod(
              controller.get(), "configure", Q_ARG(QVariant, skin),
              Q_ARG(QVariant, density), Q_ARG(QVariant, dark)));
          screenshot(QString("skin-%1-density-%2-dark-%3")
                         .arg(skin)
                         .arg(density)
                         .arg(dark));
        }
  }
  void scaleModelsAndShortcuts() {
    window->setProperty("scaleMode", true);
    QTest::qWait(250);
    auto *tableView = window->findChild<QObject *>("stressTable");
    QVERIFY(tableView);
    auto *scale = window->findChild<QObject *>("scaleLab");
    QVERIFY(scale);
    for (int i = 0; i < 100; ++i) {
      tableView->setProperty("contentY", i * 21000.0);
      tableView->setProperty("contentX", i % 10 * 1100.0);
      QTest::qWait(8);
    }
    const auto created = scale->property("createdDelegates").toInt();
    const auto reused = scale->property("reusedDelegates").toInt();
    metrics["tableDelegatesCreated"] = created;
    metrics["tableDelegatesReused"] = reused;
    metrics["tableDataReads"] = table.reads();
    QVERIFY(created < 3000);
    QVERIFY(reused > 100);
    QCOMPARE(table.rowCount(), 100000);
    QCOMPARE(table.columnCount(), 100);
    auto *item = qobject_cast<QQuickItem *>(tableView);
    QVERIFY(item);
    item->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Down);
    screenshot("scale-models");
    commands->addSyntheticCommands(3000);
    QVERIFY(commands->rowCount() == 3014);
    QVERIFY(commands->shortcutCount() == 3014);
    QSignalSpy conflicts(commands.get(),
                         &lm::CommandRegistry::shortcutConflict);
    QVERIFY(!commands->addShortcut("stress.conflict", "Ctrl+B"));
    QCOMPARE(conflicts.count(), 1);
    QElapsedTimer clock;
    clock.start();
    for (int i = 0; i < 3000; ++i) {
      QKeyEvent key(QEvent::KeyPress, 0x1100 + i,
                    Qt::ControlModifier | Qt::AltModifier);
      QVERIFY(commands->dispatchKey(&key));
    }
    metrics["dispatch3000ShortcutsMs"] = clock.nsecsElapsed() / 1e6;
    window->setProperty("scaleMode", false);
  }
  void failureAndReopen() {
    for (int i = 0; i < 8; ++i) {
      session->open(QUrl::fromLocalFile(document));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
      view->setZoom(i % 2 ? 1.5 : 1);
      QTest::qWait(80);
    }
    session->open(QUrl::fromLocalFile(work.path() + "/missing.odt"));
    QTRY_VERIFY_WITH_TIMEOUT(!session->error().isEmpty(), 10000);
    QVERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(document));
    session->close();
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QVERIFY(session->error().isEmpty());
    QVERIFY(commands->get("writer.bold")->enabled);
  }
  void cleanupTestCase() {
    QFile f(evidence + "/metrics.json");
    if (f.open(QIODevice::WriteOnly))
      f.write(QJsonDocument(metrics).toJson());
    engine.reset();
    commands.reset();
    session.reset();
  }
};
QTEST_MAIN(ValidationTests)
#include "ValidationTests.moc"
