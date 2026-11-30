#define LOK_USE_UNSTABLE_API
#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "tests/GuiTestIsolation.h"
#include "ui/UiLanguageController.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QAccessible>
#include <QClipboard>
#include <QDBusInterface>
#include <QDBusReply>
#include <QScopeGuard>
#include <QWheelEvent>
#include <csignal>
#include <unistd.h>
#ifdef LM_HAS_QPA_TESTS
#include <private/qguiapplication_p.h>
#include <qpa/qplatforminputcontext.h>
#include <qpa/qplatformintegration.h>
#endif
#ifdef LM_HAS_FCITX_CANDIDATES
#include <fcitxqtinputcontextproxy.h>
#endif
#include <QFile>
#include <QInputMethodEvent>
#include <QItemSelectionModel>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <cmath>
class ValidationTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  std::unique_ptr<lm::CommandSearchModel> search;
  std::unique_ptr<lm::RecentDocuments> recentDocuments;
  lm::StressTableModel table;
  lm::StressListModel styles{"Style", 50000}, properties{"Property", 100000};
  lm::StressTreeModel navigator;
  std::unique_ptr<QQmlApplicationEngine> engine;
  std::unique_ptr<lm::UiLanguageController> uiLanguage;
  QQuickWindow *window = nullptr;
  lm::ModernDocumentView *view = nullptr;
  QString document, evidence;
  QJsonObject metrics;
  void activateForInput() {
    window->requestActivate();
    if (qEnvironmentVariableIntValue("LM_KWIN_FOCUS_TEST") != 1)
      return;
    // Opt-in GUI test fixture only. Wayland may reject requestActivate after
    // another desktop window takes focus. Activate exactly our PID/title via
    // a one-shot KWin script, then unload it; never change window-manager
    // config.
    QDBusInterface scripting("org.kde.KWin", "/Scripting",
                             "org.kde.kwin.Scripting");
    QVERIFY(scripting.isValid());
    const auto name =
        QString("lm-validation-%1").arg(QCoreApplication::applicationPid());
    QFile script(work.path() + "/focus-test.js");
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write(QString("workspace.windowList().forEach(function(w) { if "
                         "(w.pid === %1 && w.caption.indexOf('LibreOffice "
                         "Modern') >= 0) workspace.activeWindow = w; });")
                     .arg(QCoreApplication::applicationPid())
                     .toUtf8());
    script.close();
    QDBusReply<int> loaded =
        scripting.call("loadScript", script.fileName(), name);
    QVERIFY(loaded.isValid());
    auto unload = qScopeGuard([&] { scripting.call("unloadScript", name); });
    QDBusInterface runner("org.kde.KWin",
                          QString("/Scripting/Script%1").arg(loaded.value()),
                          "org.kde.kwin.Script");
    QVERIFY(runner.isValid());
    QVERIFY(runner.call("run").type() != QDBusMessage::ErrorMessage);
    metrics["kwinFocusHarness"] = true;
  }
  double rssMiB(qint64 pid) {
    QFile f(QString("/proc/%1/statm").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
      return -1;
    const auto fields = f.readAll().simplified().split(' ');
    return fields.size() > 1
               ? fields[1].toDouble() * sysconf(_SC_PAGESIZE) / 1048576.0
               : -1;
  }
  double cpuSeconds(qint64 pid) {
    QFile f(QString("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
      return 0;
    auto bytes = f.readAll();
    auto fields = bytes.mid(bytes.lastIndexOf(')') + 2).split(' ');
    return (fields[11].toDouble() + fields[12].toDouble()) /
           sysconf(_SC_CLK_TCK);
  }
  void clickItem(QQuickItem *item) {
    QVERIFY(item);
    item->ensurePolished();
    auto *surface = item->window();
    QVERIFY(surface);
    QVERIFY2(!surface->grabWindow().isNull(),
             "Rendered item must have a completed frame before interaction");
    QVERIFY(item->width() > 0 && item->height() > 0);
    QTest::mouseClick(
        surface, Qt::LeftButton, Qt::NoModifier,
        item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
            .toPoint());
  }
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
  QQuickItem *visualItem(const QString &name, QQuickItem *parent = nullptr) {
    if (!parent)
      parent = window->contentItem();
    if (parent->objectName() == name)
      return parent;
    for (auto *child : parent->childItems())
      if (auto *found = visualItem(name, child))
        return found;
    return nullptr;
  }
  QQuickItem *renderedItem(const QString &name) {
    QQuickItem *first = nullptr;
    QQuickItem *attached = nullptr;
    QQuickItem *rendered = nullptr;
    const auto visit = [&](auto &&self, QQuickItem *item) -> void {
      if (item->objectName() == name) {
        if (!first)
          first = item;
        if (item->window() == window && !attached)
          attached = item;
        if (item->window() == window && item->isVisible() && !rendered)
          rendered = item;
      }
      for (auto *child : item->childItems())
        self(self, child);
    };
    visit(visit, window->contentItem());
    return rendered ? rendered : attached ? attached : first;
  }
  static QVariant scriptVariant(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QJSValue>()
               ? value.value<QJSValue>().toVariant()
               : value;
  }
private slots:
  void initTestCase() {
    QElapsedTimer clock;
    clock.start();
    evidence = qEnvironmentVariable("LM_TEST_EVIDENCE", work.path());
    QDir().mkpath(evidence);
    if (!qEnvironmentVariableIsSet("LM_GUI_TEST_ISOLATION_MANIFEST"))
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
    search = std::make_unique<lm::CommandSearchModel>(commands.get());
    recentDocuments = std::make_unique<lm::RecentDocuments>(
        work.path() + "/recent-documents.json");
    connect(session.get(), &lm::DocumentSession::changed,
            recentDocuments.get(), [this] {
              if (session->ready() && session->documentUrl().isLocalFile())
                recentDocuments->recordDocument(session->documentUrl(),
                                                session->readOnly());
            });
    engine = std::make_unique<QQmlApplicationEngine>();
    uiLanguage = std::make_unique<lm::UiLanguageController>(engine.get());
    auto *c = engine->rootContext();
    c->setContextProperty("uiLanguage", uiLanguage.get());
    c->setContextProperty("documentSession", session.get());
    c->setContextProperty("commandRegistry", commands.get());
    c->setContextProperty("commandSearchModel", search.get());
    c->setContextProperty("tableModel", &table);
    c->setContextProperty("stylesModel", &styles);
    c->setContextProperty("propertiesModel", &properties);
    c->setContextProperty("navigatorModel", &navigator);
    c->setContextProperty("recentDocumentsModel", recentDocuments.get());
    engine->load(QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/Main.qml")));
    QVERIFY(!engine->rootObjects().isEmpty());
    window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    activateForInput();
    QTRY_VERIFY_WITH_TIMEOUT(QGuiApplication::focusWindow() == window, 10000);
    view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    metrics["shellStartupMs"] = clock.nsecsElapsed() / 1e6;
    metrics["platform"] = QGuiApplication::platformName();
    metrics["dpr"] = window->devicePixelRatio();
    metrics["graphicsApi"] = int(window->rendererInterface()->graphicsApi());
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 15000);
    metrics["documentOpenMs"] = session->openMs();
    metrics["documentReadyMs"] = session->readyMs();
    metrics["firstTileMs"] = session->firstTileMs();
    metrics["runtimeVersion"] = session->runtimeVersion();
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
    QTRY_VERIFY_WITH_TIMEOUT(session->horizontalRulerAvailable(), 20000);
    QVERIFY(session->horizontalRulerPageWidthMm100() > 10000);
    QVERIFY(session->horizontalRulerMargin1Mm100() <=
            session->horizontalRulerMargin2Mm100());
    QVERIFY(!session->horizontalRulerUnit().isEmpty());
    auto *ruler = window->findChild<QQuickItem *>("classicHorizontalRuler");
    QVERIFY(ruler);
    auto *verticalScrollbar = window->findChild<QQuickItem *>(
        "classicDocumentVerticalScrollbar");
    QVERIFY(verticalScrollbar && verticalScrollbar->isVisible());
    // The vertical scrollbar starts beside the ruler and shares the same
    // right-hand allocation throughout the Writer viewport.
    const auto sceneBounds = [](const QQuickItem *item) {
      return item->mapRectToScene(item->boundingRect());
    };
    QTRY_COMPARE(sceneBounds(verticalScrollbar).top(), sceneBounds(ruler).top());
    QTRY_COMPARE(sceneBounds(ruler).right(), sceneBounds(view).right());
    QTRY_COMPARE(sceneBounds(view).right(), sceneBounds(verticalScrollbar).left());
    QTRY_VERIFY_WITH_TIMEOUT(ruler->property("tickCount").toInt() > 0, 5000);
    auto *rulerTicks =
        ruler->findChild<QObject *>("classicHorizontalRulerTickRepeater");
    auto *rulerTabs =
        ruler->findChild<QObject *>("classicHorizontalRulerTabRepeater");
    QVERIFY(rulerTicks && rulerTabs);
    auto *rulerPage = visualItem("classicHorizontalRulerPage", ruler);
    QVERIFY(rulerPage && rulerPage->isVisible());
    QTRY_VERIFY(session->horizontalRulerPageOffsetMm100() > 0);
    const auto rulerMatchesNativePage = [&] {
      const auto pixelsPerMm100 = view->documentTwipScale() * 1440.0 / 2540.0;
      const auto expectedPageX = view->documentOriginX() +
          session->horizontalRulerPageOffsetMm100() * pixelsPerMm100;
      const auto expectedWidth =
          session->horizontalRulerPageWidthMm100() * pixelsPerMm100;
      const auto expectedZeroX = expectedPageX +
          session->horizontalRulerLeftOffsetMm100() * pixelsPerMm100;
      return qFuzzyCompare(rulerPage->x(), expectedPageX) &&
          qFuzzyCompare(rulerPage->width(), expectedWidth) &&
          qFuzzyCompare(ruler->property("zeroX").toDouble(), expectedZeroX);
    };
    QTRY_VERIFY(rulerMatchesNativePage());
    const int expectedTickCount = ruler->property("tickCount").toInt();
    QTRY_COMPARE_WITH_TIMEOUT(rulerTicks->property("count").toInt(),
                              expectedTickCount, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->horizontalRulerTabs().isEmpty(), 5000);
    const int expectedTabCount = session->horizontalRulerTabs().size();
    QTRY_COMPARE_WITH_TIMEOUT(ruler->property("tabCount").toInt(),
                              expectedTabCount, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(rulerTabs->property("count").toInt(),
                              expectedTabCount, 5000);
    auto *firstTabMarker =
        visualItem("classicHorizontalRulerTabMarker", ruler);
    QVERIFY(firstTabMarker && firstTabMarker->isVisible());
    QVERIFY(firstTabMarker->property("positionMm100").toDouble() > 0);
    QVERIFY(firstTabMarker->property("markerX").toDouble() >
            ruler->property("zeroX").toDouble());
    metrics["rulerUnit"] = session->horizontalRulerUnit();
    metrics["rulerPageWidthMm100"] = session->horizontalRulerPageWidthMm100();
    metrics["rulerLeftOffsetMm100"] =
        session->horizontalRulerLeftOffsetMm100();
    metrics["rulerMargin1Mm100"] = session->horizontalRulerMargin1Mm100();
    metrics["rulerMargin2Mm100"] = session->horizontalRulerMargin2Mm100();
    metrics["rulerPageX"] = ruler->property("pageX").toDouble();
    metrics["rulerPageWidth"] = ruler->property("pageWidth").toDouble();
    metrics["rulerZeroX"] = ruler->property("zeroX").toDouble();
    metrics["rulerFirstTickOrdinal"] =
        ruler->property("firstTickOrdinal").toInt();
    metrics["rulerFinalTickOrdinal"] =
        ruler->property("finalTickOrdinal").toInt();
    metrics["rulerTickCount"] = expectedTickCount;
    metrics["rulerTabCount"] = expectedTabCount;
    metrics["rulerFirstTabX"] = firstTabMarker->property("markerX").toDouble();
    metrics["rulerSceneY"] = ruler->mapToScene({}).y();
    metrics["rulerTickColor"] =
        ruler->property("tickColor").value<QColor>().name();
    metrics["rulerPageSceneX"] = rulerPage->mapToScene({}).x();
    metrics["rulerPageSceneY"] = rulerPage->mapToScene({}).y();
    const auto tickColor =
        ruler->property("tickColor").value<QColor>().rgb();
    const auto rulerBounds = ruler->mapRectToScene(ruler->boundingRect());
    const auto imageScale = window->devicePixelRatio();
    QImage renderedRuler = window->grabWindow();
    QVERIFY(!renderedRuler.isNull());
    const auto left = qBound(0, qFloor(rulerBounds.left() * imageScale),
                             renderedRuler.width() - 1);
    const auto right = qBound(0, qCeil(rulerBounds.right() * imageScale),
                              renderedRuler.width() - 1);
    const auto top = qBound(0, qFloor(rulerBounds.top() * imageScale),
                            renderedRuler.height() - 1);
    const auto bottom = qBound(0, qFloor((rulerBounds.bottom() - 1) * imageScale),
                               renderedRuler.height() - 1);
    int visibleTickPixels = 0;
    QTRY_VERIFY_WITH_TIMEOUT(([&] {
      window->update();
      renderedRuler = window->grabWindow();
      if (renderedRuler.isNull())
        return false;
      visibleTickPixels = 0;
      for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
          if (renderedRuler.pixelColor(x, y).rgb() == tickColor)
            ++visibleTickPixels;
      return visibleTickPixels >= ruler->property("tickCount").toInt();
    })(), 5000);
    const auto tabBounds =
        firstTabMarker->mapRectToScene(firstTabMarker->boundingRect());
    const auto tabLeft = qBound(0, qFloor(tabBounds.left() * imageScale),
                                renderedRuler.width() - 1);
    const auto tabRight = qBound(0, qCeil(tabBounds.right() * imageScale),
                                 renderedRuler.width() - 1);
    const auto tabTop = qBound(0, qFloor(tabBounds.top() * imageScale),
                               renderedRuler.height() - 1);
    const auto tabBottom = qBound(0, qCeil(tabBounds.bottom() * imageScale),
                                  renderedRuler.height() - 1);
    int visibleTabPixels = 0;
    for (int y = tabTop; y <= tabBottom; ++y)
      for (int x = tabLeft; x <= tabRight; ++x)
        if (renderedRuler.pixelColor(x, y).rgb() == tickColor)
          ++visibleTabPixels;
    QVERIFY(visibleTabPixels >= 5);
    QVERIFY(renderedRuler.save(evidence + "/document-desktop.png"));
    metrics["rulerVisibleTickPixels"] = visibleTickPixels;
    metrics["rulerFirstTabVisiblePixels"] = visibleTabPixels;
    QElapsedTimer clock;
    clock.start();
    const auto cpuStart = cpuSeconds(QCoreApplication::applicationPid()) +
                          cpuSeconds(session->engineProcessId());
    for (int i = 0; i < 40; ++i) {
      view->setScrollY(i * 1000);
      QTest::qWait(8);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->cacheKiB() > 0, 10000);
    metrics["rapidScrollWallMs"] = clock.nsecsElapsed() / 1e6;
    metrics["fastScrollCpuCorePercent"] =
        (cpuSeconds(QCoreApplication::applicationPid()) +
         cpuSeconds(session->engineProcessId()) - cpuStart) *
        100 / (clock.nsecsElapsed() / 1e9);
    metrics["documentGuiRssMiB"] = rssMiB(QCoreApplication::applicationPid());
    metrics["documentHelperRssMiB"] = rssMiB(session->engineProcessId());
    clock.restart();
    view->setZoom(1.5);
    QSignalSpy tiles(session.get(), &lm::DocumentSession::tilesChanged);
    QVERIFY(tiles.wait(10000));
    metrics["zoomFirstBatchMs"] = clock.nsecsElapsed() / 1e6;
    QTRY_VERIFY(rulerMatchesNativePage());
    view->setScrollX(40);
    QTRY_VERIFY(view->scrollX() > 0);
    QTRY_VERIFY(rulerMatchesNativePage());
    view->setScrollX(0);
    for (int i = 0; i < 24; ++i) {
      view->setZoom(i % 2 ? 0.75 : 1.75);
      QTest::qWait(8);
    }
    view->setZoom(1);
    view->setScrollY(0);
    QTest::qWait(300);
    QVERIFY(session->cacheKiB() <= 48 * 1024);
    metrics["tileCacheKiB"] = session->cacheKiB();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus() && session->physicalPageCount() > 1);
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(session->currentPhysicalPage(), session->physicalPageCount());
    QTRY_VERIFY(rulerMatchesNativePage());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_VERIFY(rulerMatchesNativePage());
    QVERIFY(!session->dirty());
    window->resize(800, 760);
    QTest::qWait(150);
    screenshot("document-tablet");
    window->resize(390, 700);
    QTest::qWait(150);
    view->zoomToFit();
    QTest::qWait(200);
    screenshot("document-phone");
    window->resize(1280, 820);
  }
  void classicSidebarResize() {
    auto *sidebar = visualItem("classicSidebar");
    QVERIFY(sidebar);
    const auto inspectorOpen = window->property("inspectorOpen");
    const auto savedWidth = window->property("classicSidebarDeckWidth");
    const auto oldDeck = sidebar->property("deck");
    const auto locale = uiLanguage->locale();
    auto restore = qScopeGuard([&] {
      window->setProperty("inspectorOpen", inspectorOpen);
      sidebar->setProperty("deck", oldDeck);
      if (savedWidth.isValid())
        window->setProperty("classicSidebarDeckWidth", savedWidth);
      uiLanguage->setLocale(locale);
    });
    window->setProperty("inspectorOpen", false);
    auto *rail = visualItem("classicSidebarRail");
    auto *scrollbar = visualItem("classicDocumentVerticalScrollbar");
    QVERIFY(rail && scrollbar);
    QQuickItem *styles = nullptr;
    QTRY_VERIFY((styles = visualItem("classicSidebarRail-StyleListDeck")));
    QTRY_VERIFY(styles->isVisible() && !sidebar->isVisible());
    // The sibling rail has no moving edge when the deck collapses. Wait for
    // the document and its separate scrollbar gutter to reach that edge.
    QTRY_COMPARE(view->mapToScene(QPointF(view->width(), 0)).x() +
                     (scrollbar->isVisible() ? scrollbar->width() : 0),
                 rail->mapToScene(QPointF()).x());
    const auto collapsedDocumentWidth = view->width();
    clickItem(styles);
    QTRY_VERIFY(sidebar->isVisible() && sidebar->width() > 0);
    const auto sidebarWidth = sidebar->width();
    // A visible dock can still be waiting for the parent RowLayout to resize Writer.
    QTRY_COMPARE(view->width(), collapsedDocumentWidth - sidebarWidth);
    auto *family = visualItem("classicStylesFamily-Paragraph", sidebar);
    auto *actions = visualItem("classicStylesActions", sidebar);
    QVERIFY(family && actions);
    QTRY_COMPARE(family->width(), family->height());
    QTRY_VERIFY(actions->mapToItem(sidebar, QPointF(actions->width(), 0)).x() < sidebar->width());
    const auto documentWidth = view->width();
    const auto zoom = view->zoom();
    const auto dragDivider = [&](int distance) {
      const auto seam =
          sidebar->mapToScene({2, sidebar->height() / 3}).toPoint();
      const auto target = seam + QPoint(distance, 0);
      QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, seam);
      QTest::mouseMove(window, target);
      QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target);
    };
    dragDivider(-96);
    QTRY_COMPARE(sidebar->width(), sidebarWidth + 96);
    QTRY_COMPARE(view->width(), documentWidth - 96);
    QCOMPARE(view->zoom(), zoom);
    clickItem(styles);
    QTRY_VERIFY(!sidebar->isVisible());
    clickItem(styles);
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_COMPARE(sidebar->width(), sidebarWidth + 96);
    auto *handle = visualItem("classicSidebarResizeHandle", sidebar);
    QVERIFY(handle && handle->isVisible());
    auto *splitter = QAccessible::queryAccessibleInterface(handle);
    QVERIFY(splitter);
    QCOMPARE(splitter->role(), QAccessible::Splitter);
    QCOMPARE(splitter->text(QAccessible::Name), QString("Resize Sidebar"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(splitter->text(QAccessible::Name),
                 QString::fromUtf8("调整侧边栏宽度"));
    QVERIFY(uiLanguage->setLocale(locale));
    dragDivider(200);
    // The six 30-pixel family buttons, actions, spacing and margins fit at 252.
    const qreal compactMinimum = 252;
    QTRY_COMPARE(sidebar->width(), compactMinimum);
    QTRY_COMPARE(view->width(), collapsedDocumentWidth - compactMinimum);
    for (const QString &name : {QStringLiteral("Paragraph"), QStringLiteral("Character"),
                                QStringLiteral("Frame"), QStringLiteral("Page"),
                                QStringLiteral("List"), QStringLiteral("Table")}) {
      auto *button = visualItem("classicStylesFamily-" + name, sidebar);
      QVERIFY(button && button->isVisible());
      QCOMPARE(button->size(), QSizeF(30, 30));
    }
    QCOMPARE(actions->mapToItem(sidebar, QPointF(actions->width(), 0)).x(), sidebar->width() - 12);
    auto *menu = actions->findChild<QObject *>("classicStylesActionsMenu");
    QVERIFY(menu);
    clickItem(actions);
    QTRY_VERIFY(menu->property("visible").toBool());
    screenshot("classic-styles-compact-minimum-menu");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && actions->hasActiveFocus());

    // Switching decks or hiding the Sidebar must preserve the user's width.
    auto *properties = visualItem("classicSidebarRail-PropertyDeck");
    QVERIFY(properties);
    clickItem(properties);
    QTRY_COMPARE(sidebar->width(), sidebarWidth);
    clickItem(styles);
    QTRY_COMPARE(sidebar->width(), compactMinimum);
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(!sidebar->isVisible() && view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_COMPARE(sidebar->width(), compactMinimum);
    auto *canvas = visualItem("documentCanvas");
    QVERIFY(canvas);
    const auto sidebarLeft = sidebar->mapToScene({}).x();
    dragDivider(10 - qRound(sidebarLeft));
    QTRY_COMPARE(canvas->width(), qreal(window->minimumWidth()));
    QCOMPARE(view->zoom(), zoom);
    QVERIFY(!session->dirty());
  }
  void classicStylesKeyboardShortcut() {
    auto *sidebar = visualItem("classicSidebar");
    auto *rail = visualItem("classicSidebarRail-StyleListDeck");
    auto *styles = visualItem("classicParagraphStyleList", sidebar);
    auto *about = window->findChild<QObject *>("classicAboutDialog");
    QVERIFY(sidebar && rail && styles && about);
    const auto oldVisibility = window->property("classicSidebarVisible");
    const auto oldExpansion = window->property("inspectorOpen");
    const auto oldDeck = sidebar->property("deck");
    const auto locale = uiLanguage->locale();
    auto restore = qScopeGuard([&] {
      QMetaObject::invokeMethod(about, "close");
      window->setProperty("classicSidebarVisible", oldVisibility);
      window->setProperty("inspectorOpen", oldExpansion);
      sidebar->setProperty("deck", oldDeck);
      uiLanguage->setLocale(locale);
      view->forceActiveFocus();
    });
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("inspectorOpen", false);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus() && rail->isVisible() && !sidebar->isVisible());
    const bool wasDirty = session->dirty();
    const bool couldUndo = commands->get("edit.undo")->enabled;
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);

    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTRY_VERIFY(!rail->isVisible() && view->hasActiveFocus());
    QVERIFY(!window->property("inspectorOpen").toBool());
    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTRY_VERIFY(rail->isVisible() && !sidebar->isVisible() && view->hasActiveFocus());

    const auto stylesFocused = [&] {
      auto *item = window->activeFocusItem();
      return styles->isVisible() && item &&
             (item == styles || styles->isAncestorOf(item));
    };
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(stylesFocused());
    screenshot("classic-styles-f11-open");
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(!sidebar->isVisible() && !rail->isVisible() &&
                view->hasActiveFocus());
    screenshot("classic-styles-f11-hide");
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(rail->isVisible() && stylesFocused());

    const auto expandedWidth = sidebar->width();
    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTRY_VERIFY(!rail->isVisible() && !sidebar->isVisible() && view->hasActiveFocus());
    QVERIFY(window->property("inspectorOpen").toBool());
    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTRY_VERIFY(rail->isVisible() && sidebar->isVisible() && view->hasActiveFocus());
    QCOMPARE(sidebar->property("deck").toInt(), 1);
    QTRY_COMPARE(sidebar->width(), expandedWidth);

    auto *actions = visualItem("classicStylesActions", sidebar);
    QVERIFY(actions);
    auto *actionsMenu = actions->findChild<QObject *>("classicStylesActionsMenu");
    QVERIFY(actionsMenu);
    auto *create = actionsMenu->findChild<QObject *>("classicStylesNewFromSelection");
    auto *update = actionsMenu->findChild<QObject *>("classicStylesUpdateSelected");
    auto *load = actionsMenu->findChild<QObject *>("classicStylesLoadTemplate");
    QVERIFY(create && update && load);
    auto *actionsAccessible = QAccessible::queryAccessibleInterface(actions);
    QVERIFY(actionsAccessible);
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(actionsAccessible->text(QAccessible::Name), QString("Styles actions"));
    QTRY_VERIFY(actions->isVisible() && actions->isEnabled());
    clickItem(actions);
    QTRY_VERIFY(actionsMenu->property("visible").toBool());
    QVERIFY(!load->property("enabled").toBool());
    auto *loadLabel = load->property("contentItem").value<QQuickItem *>();
    QVERIFY(loadLabel);
    QTRY_COMPARE(loadLabel->property("color").value<QColor>(), QColor("#56647a"));
    QCOMPARE(create->property("text").toString(), QString("New Style from Selection"));
    QCOMPARE(update->property("text").toString(), QString("Update Selected Style"));
    QCOMPARE(load->property("text").toString(), QString("Load Styles from Template"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(actionsAccessible->text(QAccessible::Name), QString::fromUtf8("样式操作"));
    QTRY_COMPARE(create->property("text").toString(), QString::fromUtf8("根据选中内容新建样式"));
    QCOMPARE(update->property("text").toString(), QString::fromUtf8("更新选中样式"));
    QCOMPARE(load->property("text").toString(), QString::fromUtf8("从模板加载样式"));
    QVERIFY(actionsMenu->property("visible").toBool() && !load->property("enabled").toBool());
    screenshot("classic-styles-actions-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(load->property("text").toString(), QString("Load Styles from Template"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!actionsMenu->property("visible").toBool() && actions->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F6, Qt::ControlModifier);
    QTRY_VERIFY(view->hasActiveFocus() && sidebar->isVisible());

    QVERIFY(QMetaObject::invokeMethod(about, "open"));
    QTRY_VERIFY(about->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_F11);
    QVERIFY(about->property("visible").toBool() && sidebar->isVisible());
    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QVERIFY(about->property("visible").toBool() && sidebar->isVisible());
    QTest::keyClick(window, Qt::Key_F6, Qt::ControlModifier);
    QVERIFY(about->property("visible").toBool() && !view->hasActiveFocus());
    auto *modalFocus = window->activeFocusItem();
    QTest::keyClick(window, Qt::Key_F6);
    QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_F10);
    QVERIFY(about->property("visible").toBool() && !view->hasActiveFocus());
    QCOMPARE(window->activeFocusItem(), modalFocus);
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(session->dirty(), wasDirty);
    QCOMPARE(commands->get("edit.undo")->enabled, couldUndo);
  }
  void classicFloatingNavigatorRoutes() {
    auto *floating = window->findChild<QQuickWindow *>("classicFloatingNavigator");
    auto *drawer = visualItem("classicSidebar");
    auto *rail = visualItem("classicSidebarRail");
    auto *navigatorRail = visualItem("classicSidebarRail-NavigatorDeck");
    auto *scrollbar = visualItem("classicDocumentVerticalScrollbar");
    QVERIFY(floating && drawer && rail && navigatorRail && scrollbar);
    QCOMPARE(floating->transientParent(), window);
    QCOMPARE(floating->modality(), Qt::NonModal);
    const auto expansion = window->property("inspectorOpen");
    const auto railVisible = window->property("classicSidebarVisible");
    const auto deck = drawer->property("deck");
    auto restore = qScopeGuard([&] {
      floating->close();
      window->setProperty("classicSidebarVisible", railVisible);
      window->setProperty("inspectorOpen", expansion);
      drawer->setProperty("deck", deck);
      view->forceActiveFocus();
    });
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("inspectorOpen", false);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus() && navigatorRail->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    // Record the collapsed canvas only after the previous test's deck width is released.
    QTRY_COMPARE(view->mapToScene(QPointF(view->width(), 0)).x() +
                     (scrollbar->isVisible() ? scrollbar->width() : 0),
                 rail->mapToScene(QPointF()).x());
    const auto epoch = session->documentEpoch();
    const auto dirty = session->dirty();
    const auto documentWidth = view->width();
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);

    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible() && !drawer->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    const auto contentsFocused = [&] {
      auto *focused = floating->activeFocusItem();
      return focused && focused->objectName() == "classicNavigatorContentTree";
    };
    QTRY_VERIFY(contentsFocused());
    QTest::keyClick(floating, Qt::Key_F6, Qt::ControlModifier);
    QTest::keyClick(floating, Qt::Key_F6);
    QTest::keyClick(floating, Qt::Key_F6, Qt::ShiftModifier);
    QCOMPARE(QGuiApplication::focusWindow(), floating);
    QVERIFY(contentsFocused());
    QCOMPARE(view->width(), documentWidth);
    auto *navigator = floating->findChild<QQuickItem *>("classicNavigator");
    auto *go = floating->findChild<QQuickItem *>("classicNavigatorGoToPage");
    QVERIFY(navigator && go);
    QTRY_VERIFY(go->isVisible() && go->isEnabled());
    const auto targetPage = session->currentPhysicalPage() == 1 ? 2 : 1;
    QVERIFY(navigator->setProperty("targetPage", targetPage));
    QTest::mouseClick(floating, Qt::LeftButton, Qt::NoModifier,
                      go->mapToScene({go->width() / 2, go->height() / 2}).toPoint());
    QTRY_COMPARE(session->currentPhysicalPage(), targetPage);
    QTest::keyClick(floating, Qt::Key_F5);
    QTRY_VERIFY(!floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());

    clickItem(navigatorRail);
    QTRY_VERIFY(drawer->isVisible() && navigatorRail->hasActiveFocus());
    QCOMPARE(drawer->property("deck").toInt(), 3);
    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    QTRY_VERIFY(contentsFocused());
    QVERIFY(drawer->isVisible());
    QTest::keyClick(floating, Qt::Key_F5);
    QTRY_VERIFY(!floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(drawer->isVisible() && navigatorRail->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->dirty(), dirty);

    const auto replacement = work.path() + "/Navigator replacement.odt";
    QVERIFY(QFile::copy(document, replacement));
    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    session->open(QUrl::fromLocalFile(replacement), true);
    QTRY_VERIFY(!floating->isVisible());
    QTRY_VERIFY(session->ready() && session->documentEpoch() != epoch);
    QVERIFY(!session->dirty());
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY(session->ready() && session->documentUrl() == QUrl::fromLocalFile(document));
  }
  void classicFloatingNavigatorCommentWorkflow() {
    auto *floating = window->findChild<QQuickWindow *>("classicFloatingNavigator");
    QVERIFY(floating);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("comment navigation.odt");
    const auto source = work.path() + "/Navigator wayland comment 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    QFile file(source);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto original = file.readAll();
    file.close();
    QVERIFY(!original.isEmpty());

    const auto expansion = window->property("inspectorOpen");
    const auto railVisible = window->property("classicSidebarVisible");
    auto restore = qScopeGuard([&] {
      floating->close();
      window->setProperty("classicSidebarVisible", railVisible);
      window->setProperty("inspectorOpen", expansion);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(
          session->ready() &&
              session->documentUrl() == QUrl::fromLocalFile(document),
          20000);
      view->forceActiveFocus();
    });

    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("inspectorOpen", false);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);

    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::commentNavigationFinished);

    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    auto *tree = floating->findChild<QQuickItem *>("classicNavigatorContentTree");
    QVERIFY(tree);
    QTRY_COMPARE(floating->activeFocusItem(), tree);

    // Arrow down through the live Navigator tree to classicNavigatorComment-2 and press Return.
    const int maxRows = tree->property("count").toInt();
    bool foundComment2 = false;
    for (int step = 0; step < maxRows; ++step) {
      auto *current = tree->property("currentItem").value<QQuickItem *>();
      if (current && current->objectName() == "classicNavigatorComment-2") {
        foundComment2 = true;
        break;
      }
      QTest::keyClick(floating, Qt::Key_Down);
      QCoreApplication::processEvents();
    }
    QVERIFY(foundComment2);
    QTest::keyClick(floating, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), 1, 12000);
    QVERIFY2(navigated.last()[4].toString().isEmpty(),
             qPrintable(navigated.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        view->boundingRect().contains(view->caretItemRectangle().center()),
        3000);
    QCOMPARE(session->selectedCommentId(),
             session->comments().at(2).toMap().value("id").toString());
    QVERIFY(floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());

    // Re-open/focus floating Navigator and dismiss cleanly with Escape.
    tree->forceActiveFocus();
    floating->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    QTest::keyClick(floating, Qt::Key_Escape);
    QTRY_VERIFY(!floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());

    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QFile after(source);
    QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), original);
  }
  void classicDesktopPaneFocusCycle() {
    auto *chrome = visualItem("classicChrome");
    auto *standard = visualItem("classicStandardToolbar");
    auto *format = visualItem("classicFormatToolbar");
    auto *styleEditor = visualItem("fontSelectorEditor-writer.paragraphStyle", format);
    auto *fontFamilyEditor = visualItem("fontSelectorEditor-writer.fontName", format);
    auto *fontSizeEditor = visualItem("fontSelectorEditor-writer.fontSize", format);
    auto *bold = visualItem("tool-writer.bold", format);
    auto *italic = visualItem("tool-writer.italic", format);
    auto *sidebar = visualItem("classicSidebar");
    auto *closeDeck = visualItem("classicSidebarClose", sidebar);
    QVERIFY(chrome && standard && format && styleEditor && sidebar && closeDeck);
    QVERIFY(fontFamilyEditor && fontSizeEditor && bold && italic);
    const auto open = window->property("inspectorOpen");
    const auto visible = window->property("classicSidebarVisible");
    const auto changes = chrome->property("trackChangesToolbarVisible");
    auto restore = qScopeGuard([&] {
      window->setProperty("inspectorOpen", open);
      window->setProperty("classicSidebarVisible", visible);
      chrome->setProperty("trackChangesToolbarVisible", changes);
      view->forceActiveFocus();
    });
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    chrome->setProperty("trackChangesToolbarVisible", false);
    view->forceActiveFocus();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus() && !sidebar->isVisible());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    // The initial frame can precede the native catalogue and text context.
    QTRY_VERIFY(styleEditor->isVisible() && styleEditor->isEnabled() &&
                fontFamilyEditor->isEnabled() && fontSizeEditor->isEnabled() &&
                bold->isEnabled() && italic->isEnabled());
    const auto epoch = session->documentEpoch();
    const auto dirty = session->dirty();
    const auto undoEnabled = commands->get("edit.undo")->enabled;
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    const auto focusWithin = [&](QQuickItem *item) {
      auto *focused = window->activeFocusItem();
      return focused && (focused == item || item->isAncestorOf(focused));
    };

    QTest::keyClick(window, Qt::Key_F6);
    QTRY_VERIFY(focusWithin(standard));
    QTest::keyClick(window, Qt::Key_F6);
    QTRY_VERIFY(focusWithin(format) && styleEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F6);
    QTRY_VERIFY(sidebar->isVisible() && closeDeck->hasActiveFocus());
    screenshot("classic-f6-sidebar-focus");
    QTest::keyClick(window, Qt::Key_F6);
    QTRY_VERIFY(view->hasActiveFocus() && sidebar->isVisible());
    QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
    QTRY_VERIFY(closeDeck->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
    QTRY_VERIFY(focusWithin(format));

    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTRY_VERIFY(!sidebar->isVisible() && view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
    QTRY_VERIFY(focusWithin(format) && !sidebar->isVisible());
    QTRY_VERIFY(styleEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(styleEditor->hasActiveFocus());
    for (int i = 0; i < 3; ++i)
      QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(fontFamilyEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(fontSizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(italic->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(bold->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(fontSizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_COMPARE(fontSizeEditor->property("cursorPosition").toInt(), 0);
    QTest::keyClick(window, Qt::Key_Left);
    QVERIFY(fontSizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(fontSizeEditor->property("cursorPosition").toInt(), 1);
    QVERIFY(fontSizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(bold->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(italic->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
    QTRY_VERIFY(focusWithin(format) && !sidebar->isVisible());
    QTest::keyClick(window, Qt::Key_F6, Qt::ControlModifier);
    QTRY_VERIFY(view->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->dirty(), dirty);
    QCOMPARE(commands->get("edit.undo")->enabled, undoEnabled);
  }
  void classicShortPropertiesScroll() {
    auto *rail = visualItem("classicSidebarRail-PropertyDeck");
    auto *sidebar = visualItem("classicSidebar");
    auto *viewport = visualItem("classicPropertiesViewport", sidebar);
    auto *scrollbar = visualItem("classicPropertiesScrollBar", sidebar);
    auto *bullets = visualItem("classicSidebar-writer.bullets", sidebar);
    QVERIFY(rail && sidebar && viewport && scrollbar && bullets);
    const auto size = window->size();
    const auto expanded = window->property("inspectorOpen");
    const auto visible = window->property("classicSidebarVisible");
    const auto deck = sidebar->property("deck");
    auto restore = qScopeGuard([&] {
      window->resize(size);
      window->setProperty("inspectorOpen", expanded);
      window->setProperty("classicSidebarVisible", visible);
      sidebar->setProperty("deck", deck);
      view->forceActiveFocus();
    });
    window->resize(1280, 500);
    QTRY_COMPARE(window->height(), 500);
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    QTRY_VERIFY(rail->isVisible() && !sidebar->isVisible());
    clickItem(rail);
    QTRY_VERIFY(viewport->isVisible() && scrollbar->isVisible() && viewport->height() > 0);
    const auto bulletBounds = [&] { return bullets->mapRectToItem(viewport, bullets->boundingRect()); };
    QTRY_VERIFY(bulletBounds().bottom() > viewport->height());
    const auto epoch = session->documentEpoch();
    const bool dirty = session->dirty();
    const auto docScroll = view->scrollY();
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QElapsedTimer inputClock;
    inputClock.start();
    const auto wheel = [&](int angle) {
      // Use the body gutter, outside the editable selectors and tool buttons.
      const auto position = viewport->mapToScene(QPointF(viewport->width() * .5, viewport->height() - 2));
      QWheelEvent event(position, window->mapToGlobal(position.toPoint()), {}, {0, angle},
                        Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
      // Qt Flickable ignores successive wheel events with the same timestamp.
      event.setTimestamp(static_cast<quint64>(inputClock.elapsed()) + 1);
      QCoreApplication::sendEvent(window, &event);
    };
    wheel(-720);
    QTRY_VERIFY(bulletBounds().top() >= 0 && bulletBounds().bottom() <= viewport->height() + 1);
    QTRY_VERIFY(!viewport->property("moving").toBool());
    screenshot("classic-short-properties-scroll-end");
    wheel(720);
    QTRY_VERIFY(bulletBounds().bottom() > viewport->height());
    QTRY_VERIFY(bullets->isEnabled());
    bullets->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(bullets->hasActiveFocus() && bulletBounds().bottom() <= viewport->height() + 1);
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(view->scrollY(), docScroll);
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->dirty(), dirty);
  }
  void classicStandardToolbarKeyboardNavigation() {
    auto *overflow = visualItem("classicStandardOverflow");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(overflow && menu);
    auto restore = qScopeGuard([&] {
      QMetaObject::invokeMethod(menu, "close");
      view->forceActiveFocus();
    });
    QTRY_VERIFY(overflow->isVisible());
    view->forceActiveFocus();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());
    const auto epoch = session->documentEpoch();
    const bool dirty = session->dirty();
    const bool unknown = session->dirtyStateUnknown();
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    const auto focusedName = [&] {
      auto *accessible = QAccessible::queryAccessibleInterface(window->activeFocusItem());
      return accessible ? accessible->text(QAccessible::Name) : QString();
    };

    QTest::keyClick(window, Qt::Key_F6);
    QTRY_COMPARE(focusedName(), QString("New"));
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(focusedName(), QString("Open..."));
    screenshot("classic-standard-arrow-open-focus");
    QTest::keyClick(window, Qt::Key_Down, Qt::ShiftModifier);
    QVERIFY(!menu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(menu->property("visible").toBool() && menu->property("toolbarPresentation").toBool());
    auto *entries = visualItem("classicMenuEntries");
    QVERIFY(entries);
    QTRY_COMPARE(entries->property("currentIndex").toInt(), -1);
    screenshot("classic-standard-open-recent-keyboard");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_COMPARE(focusedName(), QString("Open..."));
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(focusedName(), QString("Save"));
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(focusedName(), QString("Open..."));
    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(overflow->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && overflow->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_COMPARE(focusedName(), QString("New"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(view->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->dirty(), dirty);
    QCOMPARE(session->dirtyStateUnknown(), unknown);
  }
  void classicCloseShortcutUsesSessionProtection() {
    const auto source = work.path() + "/Keyboard close source.odt";
    QVERIFY(QFile::copy(document, source));
    const auto data = [&] {
      QFile file(source);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = data();
    QVERIFY(!original.isEmpty());
    const auto url = QUrl::fromLocalFile(source);
    auto *protection = window->findChild<QObject *>("unsavedDocumentDialog");
    QVERIFY(protection);
    auto restore = qScopeGuard([&] {
      QMetaObject::invokeMethod(protection, "close");
      if (session->documentUrl() != QUrl::fromLocalFile(document))
        session->open(QUrl::fromLocalFile(document), true);
    });
    session->open(url, true);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url);
    view->forceActiveFocus();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus() && session->engineProcessId() > 0);
    const auto helper = session->engineProcessId();

    // Bypass the window shortcut to also exercise the view's forwarding fence.
    const auto epoch = session->documentEpoch();
    for (auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
      QKeyEvent closeKey(type, Qt::Key_W, Qt::ControlModifier, QString(QChar(0x17)));
      QCoreApplication::sendEvent(view, &closeKey);
      QVERIFY(closeKey.isAccepted());
    }
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QVERIFY(!session->ready() && session->title().isEmpty() && session->error().isEmpty());
    QVERIFY(session->documentEpoch() != epoch && session->engineProcessId() == helper);
    QCOMPARE(data(), original);

    session->open(url);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (char c : QByteArray("Keyboard close safety sample"))
      QTest::keyClick(window, c);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    const auto dirtyEpoch = session->documentEpoch();
    QSignalSpy requested(session.get(), &lm::DocumentSession::protectedAction);
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(protection->property("opened").toBool());
    QTRY_COMPARE(requested.size(), 1);
    QCOMPARE(requested.constFirst().constFirst().toString(), QString("close"));
    screenshot("classic-keyboard-close-protection");
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QCOMPARE(requested.size(), 1);
    clickItem(visualItem("protectionCancel"));
    QTRY_VERIFY(!protection->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && commands->get("edit.undo")->enabled);
    QCOMPARE(data(), original);

    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(protection->property("opened").toBool());
    QCOMPARE(requested.size(), 2);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    clickItem(visualItem("protectionSave"));
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 1 && saved.constFirst()[0].toBool(), 10000);
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QVERIFY(!session->ready() && !session->dirty() && session->error().isEmpty());
    QVERIFY(!data().isEmpty() && data() != original);

    session->open(url);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url);
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText().startsWith("Keyboard close safety sample"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly validation.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY(session->ready() && session->readOnly());
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QVERIFY(!session->ready() && session->error().isEmpty() && requested.size() == 2);
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY(session->ready() && session->documentUrl() == QUrl::fromLocalFile(document));
  }
  void classicWriterStartPanelReopensRecent() {
    const QString source = work.path() + "/Writer start source.odt";
    const QString missing = work.path() + "/Writer start unavailable.odt";
    QVERIFY(QFile::copy(document, source));
    QVERIFY(QFile::copy(document, missing));
    const auto url = QUrl::fromLocalFile(source);
    const auto bytes = [&] {
      QFile file(source);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const QByteArray original = bytes();
    QVERIFY(!original.isEmpty());
    const auto locale = uiLanguage->locale();
    auto cleanup = qScopeGuard([&] {
      uiLanguage->setLocale(locale);
      if (session->documentUrl() != QUrl::fromLocalFile(document))
        session->open(QUrl::fromLocalFile(document), true);
    });
    uiLanguage->setLocale("en");
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(missing)));
    QVERIFY(QFile::remove(missing));
    session->open(url, true);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url);
    if (auto *existingStart = visualItem("startWriterOpenFile")) {
      QVERIFY(!existingStart->isVisible() && !existingStart->hasActiveFocus());
      auto *existingAccessible = QAccessible::queryAccessibleInterface(existingStart);
      QVERIFY(!existingAccessible || existingAccessible->state().invisible);
    }
    auto *menubar = visualItem("classicMenubar");
    QVERIFY(menubar && menubar->isVisible());
    QList<QPair<QQuickItem *, bool>> editorChrome;
    for (const auto *name : {"classicStandardToolbar", "classicFormatToolbar",
                             "classicHorizontalRuler", "classicSidebarRail",
                             "classicDocumentVerticalScrollbar", "statusBar"}) {
      auto *item = visualItem(name);
      QVERIFY2(item, name);
      editorChrome.append({item, item->isVisible()});
    }
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QQuickItem *openFile = nullptr;
    QTRY_VERIFY((openFile = visualItem("startWriterOpenFile")) &&
                openFile->hasActiveFocus());
    QVERIFY(menubar->isVisible() && !view->isVisible());
    for (const auto &[item, originalVisibility] : editorChrome)
      QTRY_VERIFY_WITH_TIMEOUT(!item->isVisible(), 1000);
    const auto sidebarVisible = window->property("classicSidebarVisible");
    QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(window->property("classicSidebarVisible"), sidebarVisible);
    QVERIFY(!window->property("classicFullScreen").toBool());
    QVERIFY(openFile->hasActiveFocus());
    auto *chrome = visualItem("classicChrome");
    auto *referenceMenu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && referenceMenu);
    const auto startEpoch = session->documentEpoch();
    const QStringList startMenus{"File", "Tools", "Help"};
    for (qsizetype index = 0; index < startMenus.size(); ++index) {
      auto *menuButton = renderedItem(QString("classic-menu-%1").arg(index));
      QVERIFY(menuButton && menuButton->isVisible());
      QCOMPARE(menuButton->property("text").toString(), startMenus.at(index));
    }
    for (const auto *name : {"classic-menu-3", "classic-menu-5"}) {
      auto *writerMenu = visualItem(name);
      QVERIFY(!writerMenu || !writerMenu->isVisible());
    }
    QTest::keyClick(window, Qt::Key_F11);
    QVERIFY(!window->property("inspectorOpen").toBool());
    QVERIFY(!referenceMenu->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), startEpoch);
    openFile->forceActiveFocus();
    auto *create = visualItem("startWriterNewDocument");
    auto *recent = visualItem("startWriterRecentList");
    QVERIFY(create && recent);
    QTRY_VERIFY(recent->property("count").toInt() >= 2);
    const auto entries = recentDocuments->entries();
    QCOMPARE(entries.at(0).toMap().value("url").toUrl(), url);
    QCOMPARE(entries.at(1).toMap().value("url").toUrl(), QUrl::fromLocalFile(missing));
    QVERIFY(!entries.at(1).toMap().value("available").toBool());
    auto *accessible = QAccessible::queryAccessibleInterface(openFile);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Open File"));
    screenshot("classic-start-after-close");
    uiLanguage->setLocale("zh_CN");
    QTRY_COMPARE(accessible->text(QAccessible::Name), QString::fromUtf8("打开文件"));
    uiLanguage->setLocale("en");

    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(create->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    auto *actions = visualItem("startWriterRecentActions");
    QTRY_VERIFY(actions && actions->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(recent->hasActiveFocus());
    QTRY_COMPARE(recent->property("currentIndex").toInt(), 0);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(recent->property("currentIndex").toInt(), 1);
    const auto emptyEpoch = session->documentEpoch();
    auto *missingCard = renderedItem("startWriterRecentCard-1");
    QVERIFY(missingCard && !missingCard->isEnabled());
    auto *missingAccessible = QAccessible::queryAccessibleInterface(missingCard);
    QVERIFY(missingAccessible && missingAccessible->state().disabled);
    QCOMPARE(missingAccessible->text(QAccessible::Name), QFileInfo(missing).fileName());
    clickItem(missingCard);
    QCOMPARE(session->documentEpoch(), emptyEpoch);
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY(!session->ready());
    QCOMPARE(session->documentEpoch(), emptyEpoch);
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(recent->property("currentIndex").toInt(), 0);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url);
    QTRY_VERIFY(view->hasActiveFocus());
    for (const auto &[item, originalVisibility] : editorChrome)
      QTRY_COMPARE(item->isVisible(), originalVisibility);
    QCOMPARE(visualItem("startWriterOpenFile"), openFile);
    QVERIFY(!openFile->isVisible() && !openFile->hasActiveFocus());
    QVERIFY(accessible->state().invisible);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(), original);

    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY((openFile = visualItem("startWriterOpenFile")) &&
                openFile->hasActiveFocus());
    create = visualItem("startWriterNewDocument");
    QVERIFY(create);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(create->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(session->ready() && session->documentUrl().isEmpty());
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    QCOMPARE(bytes(), original);

    auto *fileMenu = visualItem("classic-menu-0");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(fileMenu && popup);
    const auto menuPoint = fileMenu->mapToScene(
        QPointF(fileMenu->width() / 2, fileMenu->height() / 2)).toPoint();
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, menuPoint);
    QTRY_VERIFY(popup->property("opened").toBool());
    QTRY_COMPARE(session->lifecycle(), lm::DocumentSession::Ready);
    QTRY_VERIFY((openFile = visualItem("startWriterOpenFile")) && openFile->isVisible());
    QVERIFY(popup->property("opened").toBool() && !openFile->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY(session->ready() && session->documentUrl() == QUrl::fromLocalFile(document));
  }
  void classicPropertiesStylePanelWorkflow() {
    auto *rail = visualItem("classicSidebarRail-PropertyDeck");
    auto *sidebar = visualItem("classicSidebar");
    QVERIFY(rail && sidebar);
    const auto visible = window->property("classicSidebarVisible");
    const auto expanded = window->property("inspectorOpen");
    const auto deck = sidebar->property("deck");
    const auto locale = uiLanguage->locale();
    auto restore = qScopeGuard([&] {
      uiLanguage->setLocale(locale);
      window->setProperty("classicSidebarVisible", visible);
      window->setProperty("inspectorOpen", expanded);
      sidebar->setProperty("deck", deck);
      view->forceActiveFocus();
    });
    uiLanguage->setLocale("en");
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("style update validation.odt");
    const auto owned = work.path() + "/Properties style panel.odt";
    QVERIFY(QFile::copy(fixture, owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY(session->ready() && !session->dirty());
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("inspectorOpen", false);
    QTRY_VERIFY(rail->isVisible() && !sidebar->isVisible());
    clickItem(rail);
    QTRY_VERIFY(sidebar->isVisible() && sidebar->property("deck").toInt() == 0);

    auto *header = visualItem("classicSidebarStyleHeader", sidebar);
    auto *character = visualItem("classicSidebarCharacterHeader", sidebar);
    auto *selector = visualItem("classicSidebarParagraphStyle", sidebar);
    auto *editor = visualItem("classicSidebar-fontSelectorEditor-writer.paragraphStyle", sidebar);
    auto *clone = visualItem("classicSidebar-writer.formatPaintbrush", sidebar);
    auto *update = visualItem("classicSidebar-writer.updateParagraphStyle", sidebar);
    auto *create = visualItem("classicSidebar-writer.createParagraphStyle", sidebar);
    QVERIFY(header && character && selector && editor && clone && update && create);
    QVERIFY(header->isVisible() && editor->isVisible() && create->isVisible());
    QVERIFY(header->mapToScene({}).y() < character->mapToScene({}).y());
    QVERIFY(selector->mapToScene({}).x() < clone->mapToScene({}).x());
    QVERIFY(clone->mapToScene({}).x() < update->mapToScene({}).x());
    QVERIFY(update->mapToScene({}).x() < create->mapToScene({}).x());
    QVERIFY(create->mapToItem(sidebar, QPointF(create->width(), 0)).x() <= sidebar->width());
    auto *accessible = QAccessible::queryAccessibleInterface(editor);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph style"));
    QCOMPARE(header->property("title").toString(), QString("Style"));
    auto *style = commands->get("writer.paragraphStyle");
    QTRY_VERIFY(style->stateObserved && !style->value.isEmpty() && editor->isEnabled());
    auto *createDialog = window->findChild<QObject *>("paragraphStyleCreationDialog");
    QVERIFY(createDialog);
    QTRY_VERIFY(create->isEnabled());
    clickItem(create);
    QTRY_VERIFY(createDialog->property("visible").toBool());
    QQuickItem *name = nullptr;
    QTRY_VERIFY((name = visualItem("paragraphStyleCreationName")) && name->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!createDialog->property("visible").toBool() && view->hasActiveFocus());
    QVERIFY(!session->dirty());

    const auto previous = style->value;
    const QString target = previous == "Heading 1" ? "Heading 2" : "Heading 1";
    QVERIFY(session->paragraphStyles().contains(target));
    clickItem(editor);
    QTRY_VERIFY(editor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (const char c : target.toLatin1())
      QTest::keyClick(window, c);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(style->value, target);
    QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
    QCOMPARE(selector->property("editText").toString(), target);
    screenshot("classic-properties-style-panel");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(style->value, previous);
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(header->property("title").toString(), QStringLiteral("样式"));
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY(session->ready() && !session->dirty());
  }
  void classicDesktopFileMenuKeyboardEntry() {
    auto *chrome = visualItem("classicChrome");
    auto *file = visualItem("classic-menu-0");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && file && menu);
    auto restore = qScopeGuard([&] {
      QMetaObject::invokeMethod(menu, "close");
      view->forceActiveFocus();
    });
    view->forceActiveFocus();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());
    const auto epoch = session->documentEpoch();
    const auto dirty = session->dirty();
    const auto unknown = session->dirtyStateUnknown();
    const auto undo = commands->get("edit.undo")->enabled;
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);

    QTest::keyClick(window, Qt::Key_F10);
    QTRY_VERIFY(menu->property("visible").toBool());
    QQuickItem *list = nullptr;
    QTRY_VERIFY((list = visualItem("classicMenuEntries")) && window->activeFocusItem() == list);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("File"));
    QCOMPARE(list->property("currentIndex").toInt(), -1);
    screenshot("classic-f10-file-no-row-selected");
    QTest::keyClick(window, Qt::Key_F10);
    QVERIFY(menu->property("visible").toBool());
    QCOMPARE(list->property("currentIndex").toInt(), -1);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Edit"));
    const auto selectedEnabledRow = [&] {
      auto *row = list->property("currentItem").value<QQuickItem *>();
      return row && row->isEnabled();
    };
    QTRY_VERIFY(selectedEnabledRow());
    const auto first = list->property("currentIndex").toInt();
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(list->property("currentIndex").toInt() > first && selectedEnabledRow());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_F10);
    QTRY_VERIFY(menu->property("visible").toBool() && list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(list->property("currentIndex").toInt() == 0 && selectedEnabledRow());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && view->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->dirty(), dirty);
    QCOMPARE(session->dirtyStateUnknown(), unknown);
    QCOMPARE(commands->get("edit.undo")->enabled, undo);
  }
  void escapeControlTextPreservesSaveState() {
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY(session->ready() && !session->dirty());
    view->forceActiveFocus();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(view->hasActiveFocus());
    const auto epoch = session->documentEpoch();
    const auto cancel = [&] {
      // Some Qt platform backends supply a U+001B text payload with Escape.
      const QString escapeText(QChar(0x001b));
      QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier,
                      escapeText);
      QKeyEvent release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier,
                        escapeText);
      QCoreApplication::sendEvent(view, &press);
      QCoreApplication::sendEvent(view, &release);
    };
    const bool undoBefore = commands->get("edit.undo")->enabled;
    cancel();
    QVERIFY(!session->dirty());
    QVERIFY(!session->dirtyStateUnknown());
    QCOMPARE(commands->get("edit.undo")->enabled, undoBefore);

    QTest::keyClick(window, Qt::Key_X);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    cancel();
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(commands->get("edit.undo")->enabled);
    QCOMPARE(session->documentEpoch(), epoch);
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY(session->ready() && !session->dirty());
  }
  void caretFollowSafety() {
    activateForInput();view->forceActiveFocus();QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(view->boundingRect().contains(view->caretItemRectangle().center()));
    const auto top=session->caret().top();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->caret().top()>top+10000);
    QTRY_VERIFY(view->scrollY()>0 && view->boundingRect().contains(view->caretItemRectangle().center()));
    const auto bottom=session->caret().top();
    view->setScrollY(0);
    // A duplicate native rectangle notification must not undo manual scrolling.
    emit session->caretChanged();QCOMPARE(view->scrollY(),qreal(0));
    auto *other=window->findChild<QQuickItem *>("commandMenuButton");QVERIFY(other);other->forceActiveFocus();
    QTRY_VERIFY(other->hasActiveFocus());
    session->key(0,0,1028|0x2000);QTRY_VERIFY(session->caret().top()<bottom-10000);
    session->key(0,0,1029|0x2000);QTRY_VERIFY(session->caret().top()==bottom);
    QCOMPARE(view->scrollY(),qreal(0));QVERIFY(other->hasActiveFocus());
    view->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(session->caret().top()<bottom-10000);
    QTRY_VERIFY(view->boundingRect().contains(view->caretItemRectangle().center()));
    QTRY_VERIFY(!session->dirty());
    metrics["caretFollowSafety"]="Actual multi-page navigation/focus plus deterministic duplicate rectangle; manual scrolling preserved";
  }
  void keyboardAndIme() {
    activateForInput();
    QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::focusWindow(), window, 10000);
    for (int repetition = 0; repetition < 12; ++repetition) {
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
      QCOMPARE(text.trimmed(), QString("Alpha tes\n你好世界"));
      QVERIFY(!text.contains("quxiao"));
      QVERIFY(
          !view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
      QCOMPARE(view->inputMethodQuery(Qt::ImEnabled).toBool(), true);
      QVERIFY(session->revision() > 0);
    }
    metrics["rapidKeyImeRepetitions"] = 12;
    resetText("ABCDE");
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Delete);
    QTest::keyClick(window, Qt::Key_End);
    QTest::keyClick(window, Qt::Key_Backspace);
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QCOMPARE(selectedText().trimmed(), QString("BCD"));
    QTest::keyClick(window, Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTest::qWait(100);
    QCOMPARE(selectedText(), QString("C"));
    metrics["navigationDeletionModifierVerified"] = true;
  }
  void fcitxPlatformIme() {
#ifndef LM_HAS_QPA_TESTS
    QSKIP("Qt GuiPrivate unavailable for platform plugin injection");
#else
    if (qEnvironmentVariableIntValue("LM_NATIVE_FCITX_CASE") != 1)
      QSKIP("native Fcitx coverage is registered separately through the isolated harness");
    const auto isolation = lm::test::verifyGuiTestIsolation();
    if (!isolation.valid)
      QSKIP(qPrintable(QStringLiteral("native Fcitx test refused: %1")
                           .arg(isolation.error)));
    metrics["fcitxIsolationRunId"] = isolation.runId;
    metrics["fcitxIsolationVerified"] = true;
    metrics["fcitxIsolationFcitxPid"] = isolation.fcitxPid;
    QDBusInterface controller("org.fcitx.Fcitx5", "/controller",
                              "org.fcitx.Fcitx.Controller1");
    QVERIFY2(controller.isValid(), "test-owned fcitx5 service unavailable");
    QDBusReply<QString> original = controller.call("CurrentInputMethod");
    QVERIFY2(original.isValid() && !original.value().isEmpty(),
             "cannot read test-owned Fcitx original input method");
    for (const QString &inputMethod : {QStringLiteral("keyboard-us"),
                                      QStringLiteral("pinyin")}) {
      QDBusReply<QString> addon = controller.call("AddonForIM", inputMethod);
      QVERIFY2(addon.isValid() && !addon.value().isEmpty(),
               qPrintable(QStringLiteral("required test input method missing: %1")
                              .arg(inputMethod)));
    }
    auto setCurrentInputMethod = [&](const QString &inputMethod) {
      const QDBusMessage reply = controller.call("SetCurrentIM", inputMethod);
      if (reply.type() == QDBusMessage::ErrorMessage)
        return false;
      QElapsedTimer timer;
      timer.start();
      while (timer.elapsed() < 3000) {
        QDBusReply<QString> current = controller.call("CurrentInputMethod");
        if (!current.isValid())
          return false;
        if (current.value() == inputMethod)
          return true;
        QTest::qWait(25);
      }
      return false;
    };
    bool normalRestoreVerified = false;
    auto restore = qScopeGuard([&] {
      if (!normalRestoreVerified)
        setCurrentInputMethod(original.value());
    });
    activateForInput();
    view->forceActiveFocus();
    QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::focusWindow(), window, 10000);
    auto *context =
        QGuiApplicationPrivate::platformIntegration()->inputContext();
    QVERIFY(context);
    qInfo() << "Platform IME:" << context->metaObject()->className();
    QVERIFY(QByteArray(context->metaObject()->className()).contains("Fcitx"));
    resetText("Fcitx: ");
    QTest::keyClick(window, Qt::Key_End);
    context->setFocusObject(view);
    context->update(Qt::ImQueryAll);
    QVERIFY2(setCurrentInputMethod(QStringLiteral("pinyin")),
             "test-owned Fcitx did not enter pinyin");
#ifdef LM_HAS_FCITX_CANDIDATES
    // Observe this test window's actual Fcitx candidate identities. Prediction
    // ranking is user/dictionary dependent; Space does not necessarily mean
    // the phrase this test intends to commit.
    const auto candidateProxies =
        context->findChildren<fcitx::FcitxQtInputContextProxy *>();
    QCOMPARE(candidateProxies.size(), 1);
    auto *candidateProxy = candidateProxies.first();
    QVERIFY(candidateProxy->isValid());
    QStringList candidateWords;
    auto candidateConnection = connect(
        candidateProxy, &fcitx::FcitxQtInputContextProxy::updateClientSideUI,
        this, [&](const fcitx::FcitxQtFormattedPreeditList &, int,
                  const fcitx::FcitxQtFormattedPreeditList &,
                  const fcitx::FcitxQtFormattedPreeditList &,
                  const fcitx::FcitxQtStringKeyValueList &items, int, int, bool,
                  bool) {
          candidateWords.clear();
          for (const auto &item : items)
            candidateWords.append(item.value());
        });
    auto disconnectCandidates =
        qScopeGuard([&] { disconnect(candidateConnection); });
#endif
    QSignalSpy rejected(view, &lm::ModernDocumentView::inputMethodRejected);
    auto native = [&](uint keyval, int qtkey, QString text) {
      // The native case owns a private compositor. Reacquire only this test
      // window when focus moved inside that compositor; never accept keys sent
      // to an inactive window as document-input evidence.
      if (QGuiApplication::focusWindow() != window) {
        metrics["fcitxActivationReacquired"] = true;
        metrics["fcitxReacquisitions"] = metrics.value("fcitxReacquisitions").toInt()+1;
        activateForInput();
        view->forceActiveFocus();
      }
      QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::focusWindow(), window, 3000);
      QVERIFY(view->hasActiveFocus());
      for (auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        QKeyEvent key(type, qtkey, Qt::NoModifier, 0, keyval, 0, text);
        if (!context->filterEvent(&key))
          QCoreApplication::sendEvent(window, &key);
        QTest::qWait(25);
      }
    };
    auto compose = [&](const QByteArray &text) {
      QString expected;
      for (char c : text) {
        expected += QChar(c);
        native(c, QChar(c).toUpper().unicode(), QString(QChar(c)));
        // Fcitx filters asynchronously. A fixed 25ms delay is not an ack.
        QTRY_COMPARE_WITH_TIMEOUT(QString(view->preedit()).remove(' '),
                                  expected, 3000);
      }
    };
    auto commitCandidate = [&](const QString &phrase) {
#ifdef LM_HAS_FCITX_CANDIDATES
      QTRY_VERIFY_WITH_TIMEOUT(candidateWords.contains(phrase), 3000);
      const auto index = candidateWords.indexOf(phrase);
      qInfo() << "Fcitx selected actual candidate" << phrase << "index" << index;
      if (index == 0) {
        native(0x20, Qt::Key_Space, " ");
      } else {
        auto reply = candidateProxy->selectCandidate(index);
        QTRY_VERIFY_WITH_TIMEOUT(reply.isFinished(), 3000);
        QVERIFY(!reply.isError());
      }
      metrics["fcitxCandidateIdentityVerified"] = true;
#else
      // Preserve the original native Space path and all content assertions
      // when the optional candidate API SDK is absent; never fake its result.
      native(0x20, Qt::Key_Space, " ");
      metrics["fcitxCandidateIdentityVerified"] = false;
#endif
    };
    compose("nihao");
    QTRY_VERIFY2_WITH_TIMEOUT(
        !view->preedit().isEmpty(),
        qPrintable(rejected.isEmpty() ? QString("No preedit event")
                                      : rejected.first().first().toString()),
        3000);
    metrics["fcitxPreedit"] = view->preedit();
    screenshot("fcitx-composition");
    QVERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
    commitCandidate(QStringLiteral("你好"));
    QTRY_VERIFY_WITH_TIMEOUT(view->preedit().isEmpty(), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("你好"), 3000);
    compose("shijie");
    commitCandidate(QStringLiteral("世界"));
    QTRY_VERIFY_WITH_TIMEOUT(view->preedit().isEmpty(), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("世界"), 3000);
    compose("quxiao");
    native(0xff1b, Qt::Key_Escape, {});
    QTRY_VERIFY_WITH_TIMEOUT(view->preedit().isEmpty(), 3000);
    QVERIFY2(setCurrentInputMethod(QStringLiteral("keyboard-us")),
             "test-owned Fcitx did not enter keyboard-us");
    native('X', Qt::Key_X, "X");
    // The IM switch acknowledgement is not a character-commit acknowledgement.
    // Verify the actual English insertion before changing the selection.
    QTRY_VERIFY2_WITH_TIMEOUT(
        session->surroundingText().contains("X"),
        qPrintable(rejected.isEmpty()
                       ? QString("English input not committed")
                       : rejected.last().first().toString()),
        5000);
    commands->trigger("edit.selectAll");
    QTest::qWait(150);
    const auto text = selectedText();
    qInfo() << "fcitx document result:" << text;
    QVERIFY(text.contains("你好"));
    QVERIFY(text.contains("世界"));
    QVERIFY(text.contains("X"));
    QVERIFY(!text.contains("quxiao"));
    metrics["fcitxRealCommitVerified"] = true;
    // Exercise the same real Fcitx channel in native table cells after table
    // Undo/Redo. Core may stop reporting focused paragraphs across Tab; an
    // unavailable snapshot must never redirect replacement to the old cell.
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto tableSource=work.path()+"/Fcitx table source 中文.odt";
    QVERIFY(QFile::copy(fixture,tableSource));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto originalBytes=bytes(tableSource);
    auto tableCleanup=qScopeGuard([&]{if(QTest::currentTestFailed())screenshot("fcitx-table-failure");session->close(true);QCoreApplication::processEvents();});
    session->open(QUrl::fromLocalFile(tableSource),true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    view->forceActiveFocus();context->setFocusObject(view);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));
    QSignalSpy tableResults(session.get(),&lm::DocumentSession::commandResult),tableSaved(session.get(),&lm::DocumentSession::saved);
    const auto tableReceipt=[&](const QString &uno,int from){for(int i=from;i<tableResults.size();++i)if(QJsonDocument::fromJson(tableResults[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    QVERIFY(session->insertTable(2,2,session->documentEpoch()));QTRY_VERIFY(tableReceipt(".uno:InsertTable",0));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);auto from=tableResults.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(tableReceipt(".uno:Undo",from));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);from=tableResults.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(tableReceipt(".uno:Redo",from));
    session->paste("A1: ");QTRY_COMPARE(session->surroundingText(),QString("A1: "));
    QTest::keyClick(window,Qt::Key_Tab);QVERIFY(view->hasActiveFocus());session->paste("B1: ");QTRY_COMPARE(session->surroundingText(),QString("B1: "));
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(!session->textContextValid());
    QVERIFY(!view->inputMethodQuery(Qt::ImSurroundingText).isValid());
    const auto dirtyBefore=session->dirty(),unknownBefore=session->dirtyStateUnknown();const auto reasonBefore=session->dirtyStateReason();
    const auto rejectedBefore=rejected.size();QInputMethodEvent replacement;replacement.setCommitString("BAD",-1,1);QCoreApplication::sendEvent(view,&replacement);
    QVERIFY(!replacement.isAccepted());QCOMPARE(rejected.size(),rejectedBefore+1);QCOMPARE(session->dirty(),dirtyBefore);QCOMPARE(session->dirtyStateUnknown(),unknownBefore);QCOMPARE(session->dirtyStateReason(),reasonBefore);
    // Native Shift+Tab enters the previous cell at its beginning. Explicit
    // user End selects the append location. Core may either keep the snapshot
    // unavailable or publish the current cell; it must never expose the stale
    // B1 snapshot that preceded Shift+Tab.
    QTest::keyClick(window,Qt::Key_End);
    QTRY_VERIFY(!session->textContextValid() ||
                session->surroundingText()==QStringLiteral("A1: "));
    if(session->textContextValid())
      QCOMPARE(session->cursorPosition(),QStringLiteral("A1: ").size());
    QVERIFY(setCurrentInputMethod(QStringLiteral("pinyin")));context->update(Qt::ImQueryAll);
    compose("quxiao");native(0xff1b,Qt::Key_Escape,{});QTRY_VERIFY(view->preedit().isEmpty());
    compose("nihao");screenshot("fcitx-table-a1-composition");commitCandidate(QStringLiteral("你好"));QTRY_VERIFY(view->preedit().isEmpty());
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1: 你好"));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);from=tableResults.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(tableReceipt(".uno:Undo",from));QTRY_COMPARE(session->surroundingText(),QString("A1: "));
    // Command completion precedes the asynchronous native enabled callback.
    // Observe Redo availability instead of treating the receipt as its ack.
    QTRY_VERIFY(commands->get("edit.redo")->enabled);from=tableResults.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(tableReceipt(".uno:Redo",from));QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1: 你好"));
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(!session->textContextValid());QVERIFY(view->hasActiveFocus());context->update(Qt::ImQueryAll);
    // Once End is processed, a fresh B1 snapshot is also safe. Accepting that
    // authoritative native context avoids treating faster callback delivery as
    // a failure while still rejecting stale A1 replacement coordinates.
    QTest::keyClick(window,Qt::Key_End);
    QTRY_VERIFY(!session->textContextValid() ||
                session->surroundingText()==QStringLiteral("B1: "));
    if(session->textContextValid())
      QCOMPARE(session->cursorPosition(),QStringLiteral("B1: ").size());
    compose("shijie");commitCandidate(QStringLiteral("世界"));QTRY_VERIFY(view->preedit().isEmpty());QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1: 世界"));
    QVERIFY(setCurrentInputMethod(QStringLiteral("keyboard-us")));
    native('X',Qt::Key_X,"X");QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1: 世界X"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());screenshot("fcitx-table-cells-applied");
    const auto filled=work.path()+"/Fcitx table filled.odt",reopened=work.path()+"/Fcitx table reopened.odt";
    session->save(QUrl::fromLocalFile(filled));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),1,10000);QVERIFY(tableSaved.last()[0].toBool() && !session->dirty());QCOMPARE(bytes(tableSource),originalBytes);
    session->close();QTRY_VERIFY(!session->ready());session->open(QUrl::fromLocalFile(filled));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),2,10000);QVERIFY(tableSaved.last()[0].toBool() && !session->dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--cell-text",QStringLiteral("A1: 你好"),QStringLiteral("B1: 世界X"),fixture,filled,reopened});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto tableEvidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!tableEvidence.isEmpty()){QVERIFY(QDir().mkpath(tableEvidence));for(const auto &path:{tableSource,filled,reopened})QVERIFY(QFile::copy(path,tableEvidence+"/"+QFileInfo(path).fileName()));QFile result(tableEvidence+"/fcitx-cell-odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
    metrics["fcitxTableCellsSaveReopenVerified"]=true;

    // A disappearing table must leave the live document ready for immediate
    // keyboard/IME input, without a click, navigation or forced context refresh.
    for(const auto &deletion:QStringList{".uno:DeleteTable",".uno:DeleteColumns"}) {
      const bool lastColumn=deletion==".uno:DeleteColumns";
      session->open(QUrl::fromLocalFile(lastColumn?tableSource:filled),true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      view->forceActiveFocus();context->setFocusObject(view);
      if(lastColumn) {
        QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
        // Availability can still describe the preceding paragraph while the
        // queued End reaches Core. Observe the actual destination first.
        QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));
        QTRY_COMPARE(session->cursorPosition(),QStringLiteral("Beta 字体测试。").size());
        QTRY_VERIFY(session->tableInsertionAvailable());
        from=tableResults.size();QVERIFY(session->insertTable(1,1,session->documentEpoch()));QTRY_VERIFY2(tableReceipt(".uno:InsertTable",from),qPrintable(session->error()));
        session->paste("Cell one");QTRY_COMPARE(session->surroundingText(),QStringLiteral("Cell one"));
      } else {
        from=tableResults.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(tableReceipt(".uno:JumpToNextTable",from));
      }
      QTest::keyClick(window,Qt::Key_Home);QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);QTest::keyClick(window,Qt::Key_Home);
      QTRY_VERIFY(session->tableStructureAvailable(deletion));
      const auto prefix=work.path()+"/Fcitx delete "+(lastColumn?QString("last-column"):QString("table"));
      const auto baseline=prefix+" baseline.odt",continued=prefix+" continued.odt",undone=prefix+" text-undo.odt",redone=prefix+" text-redo.odt",reopenedInput=prefix+" reopened.odt";
      auto saveCount=tableSaved.size();session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),saveCount+1,10000);QVERIFY(tableSaved.last()[0].toBool() && !session->dirty());
      QTRY_VERIFY(session->tableStructureAvailable(deletion));
      const auto reacquisitionsBefore=metrics.value("fcitxReacquisitions").toInt();
      from=tableResults.size();QVERIFY(commands->trigger(lastColumn?"writer.tableDeleteColumns":"writer.tableDeleteTable"));QTRY_VERIFY(tableReceipt(deletion,from));
      QVERIFY(view->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      // No forceActiveFocus/setFocusObject/Home/click occurs after deletion.
      QCOMPARE(QGuiApplication::focusWindow(),window);
      native('Z',Qt::Key_Z,"Z");native('X',Qt::Key_X,"X");QTRY_COMPARE(session->surroundingText(),QStringLiteral("ZX"));
      QVERIFY(setCurrentInputMethod(QStringLiteral("pinyin")));
      compose("quxiao");native(0xff1b,Qt::Key_Escape,{});QTRY_VERIFY(view->preedit().isEmpty());QTRY_COMPARE(session->surroundingText(),QStringLiteral("ZX"));
      compose("nihao");screenshot(lastColumn?"fcitx-after-delete-last-column-composition":"fcitx-after-delete-table-composition");commitCandidate(QStringLiteral("你好"));QTRY_VERIFY(view->preedit().isEmpty());QTRY_COMPARE(session->surroundingText(),QStringLiteral("ZX你好"));
      QVERIFY(session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(metrics.value("fcitxReacquisitions").toInt(),reacquisitionsBefore);
      saveCount=tableSaved.size();session->save(QUrl::fromLocalFile(continued));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),saveCount+1,10000);QVERIFY(tableSaved.last()[0].toBool() && !session->dirty());
      from=tableResults.size();QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(tableReceipt(".uno:Undo",from));QTRY_COMPARE(session->surroundingText(),QStringLiteral("ZX"));
      saveCount=tableSaved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),saveCount+1,10000);QVERIFY(tableSaved.last()[0].toBool());
      from=tableResults.size();QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(tableReceipt(".uno:Redo",from));QTRY_COMPARE(session->surroundingText(),QStringLiteral("ZX你好"));
      saveCount=tableSaved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),saveCount+1,10000);QVERIFY(tableSaved.last()[0].toBool());
      session->close();QTRY_VERIFY(!session->ready());session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      saveCount=tableSaved.size();session->save(QUrl::fromLocalFile(reopenedInput));QTRY_COMPARE_WITH_TIMEOUT(tableSaved.size(),saveCount+1,10000);QVERIFY(tableSaved.last()[0].toBool() && !session->dirty());
      QProcess continuationOracle;continuationOracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--delete-input",lastColumn?"last-column":"table",fixture,baseline,continued,undone,redone,reopenedInput});QVERIFY(continuationOracle.waitForFinished(10000));QVERIFY2(continuationOracle.exitCode()==0,continuationOracle.readAllStandardError().constData());QCOMPARE(bytes(tableSource),originalBytes);
      if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,continued,undone,redone,reopenedInput})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));QFile report(evidence+"/fcitx-delete-"+(lastColumn?QString("last-column"):QString("table"))+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(continuationOracle.readAllStandardOutput());}
      QVERIFY(setCurrentInputMethod(QStringLiteral("keyboard-us")));
    }
    metrics["fcitxTableDeletionImmediateInputVerified"]=true;
    QVERIFY2(setCurrentInputMethod(original.value()),
             "test-owned Fcitx original input method was not restored");
    QDBusReply<QString> restored = controller.call("CurrentInputMethod");
    QVERIFY(restored.isValid());
    QCOMPARE(restored.value(), original.value());
    normalRestoreVerified = true;
    metrics["fcitxOriginalStateRestored"] = true;
    session->open(QUrl::fromLocalFile(document),true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    tableCleanup.dismiss(); // Preserve the original suite's following workflows.
#endif
  }
  void commandsAndClipboard() {
    auto restoreSize = qScopeGuard([&] { window->resize(1280, 820); });
    activateForInput();
    QTRY_VERIFY_WITH_TIMEOUT(QGuiApplication::focusWindow() == window, 10000);
    resetText("Command state");
    view->forceActiveFocus();
    QSignalSpy states(session.get(), &lm::DocumentSession::commandState);
    commands->trigger("edit.selectAll");
    commands->trigger("writer.bold");
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 5000);
    QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.italic")->checked, 5000);
    QVERIFY(commands->trigger("writer.underline"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.underline")->checked, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignLeft")->enabled, 5000);
    QVERIFY(commands->trigger("writer.alignLeft"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignLeft")->checked, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignCenter")->enabled, 5000);
    QVERIFY(commands->trigger("writer.alignCenter"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignCenter")->checked,
                             5000);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignRight")->enabled, 5000);
    QVERIFY(commands->trigger("writer.alignRight"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignRight")->checked, 5000);
    QVERIFY(commands->trigger("writer.heading1"));
    QTRY_VERIFY_WITH_TIMEOUT(
        commands->get("writer.heading1")->value.contains("Heading"), 5000);
    QTest::qWait(250);
    QVERIFY(states.count() > 0);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("edit.redo")->enabled, 5000);
    QVERIFY(commands->trigger("edit.redo"));
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QCOMPARE(selectedText().trimmed(), QString("Command state"));
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QSignalSpy copied(commands.get(), &lm::CommandRegistry::triggered);
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    QVERIFY(!copied.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(
        QGuiApplication::clipboard()->text().contains("Command state"), 5000);
    QVERIFY(QGuiApplication::clipboard()->mimeData()->hasHtml());
    auto *mime = new QMimeData;
    mime->setHtml("<p><b>Rich clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(mime);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTest::qWait(250);
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QVERIFY(selectedText().contains("Rich clipboard 中文"));
    QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
    QTest::qWait(200);
    session->paste("Plain clipboard");
    QTest::qWait(200);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.odt"));
    QVERIFY(saved.wait(10000));
    QVERIFY(saved.first().first().toBool());
    session->open(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.odt"),
                  true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    commands->trigger("edit.selectAll");
    QTest::qWait(150);
    QVERIFY(selectedText().contains("Plain clipboard"));
    saved.clear();
    session->save(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.docx"));
    QVERIFY(saved.wait(10000));
    QVERIFY(saved.first().first().toBool());
    session->open(QUrl::fromLocalFile(work.path() + "/保存 roundtrip.docx"),
                  true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    QVERIFY(selectedText().contains("Plain clipboard"));
    metrics["odtDocxRoundtripVerified"] = true;
    // Construct a document with an explicit, uniform bold run. The preceding
    // Heading/clipboard roundtrip may legitimately contain mixed attributes.
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    resetText("Bold bootstrap");
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    if (commands->get("writer.bold")->checked) {
      commands->trigger("writer.bold");
      QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 5000);
    }
    commands->trigger("writer.bold");
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 5000);
    saved.clear();
    const auto boldPath =
        QUrl::fromLocalFile(work.path() + "/bold bootstrap.docx");
    session->save(boldPath);
    QVERIFY(saved.wait(10000));
    QVERIFY(saved.first().first().toBool());
    session->open(boldPath, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 5000);
    QVERIFY(commands->trigger("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 5000);
    metrics["reopenedFormattingStateVerified"] = true;
    view->forceActiveFocus();
    for (int i = 0; i < 12; ++i) {
      QGuiApplication::clipboard()->setText("selection pending");
      QTest::keyClick(window, Qt::Key_Home);
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
      QTRY_VERIFY_WITH_TIMEOUT(
          QGuiApplication::clipboard()->text().contains("Bold bootstrap"),
          5000);
    }
    metrics["rapidSelectCopyVerified"] = true;
    QTest::keyClick(window, Qt::Key_Home);
    QCOMPARE(selectedText(), QString());
    QGuiApplication::clipboard()->setText("preserve without selection");
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    QTest::qWait(100);
    QCOMPARE(QGuiApplication::clipboard()->text(),
             QString("preserve without selection"));
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QSignalSpy commandSave(session.get(), &lm::DocumentSession::saved);
    QSignalSpy saveDispatch(commands.get(), &lm::CommandRegistry::triggered);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY(!saveDispatch.isEmpty());
    QCOMPARE(saveDispatch.last()[0].toString(), QString("file.save"));
    // A signal received during keyClick is already success, not a reason to
    // wait for a second save signal and report a false timeout.
    QTRY_VERIFY_WITH_TIMEOUT(!commandSave.isEmpty(), 10000);
    QVERIFY(commandSave.first().first().toBool());
    metrics["typedSaveAndStyleStateVerified"] = true;
  }
  void commandSurfaces() {
    window->resize(1280, 820);
    QTRY_COMPARE(window->width(), 1280);
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    resetText("Shared commands");
    commands->trigger("edit.selectAll");
    QTest::qWait(100);
    screenshot("command-surfaces-before");
    auto before = commands->get("writer.bold")->checked;
    QSignalSpy invoked(commands.get(), &lm::CommandRegistry::triggered);
    clickItem(visualItem("tool-writer.bold"));
    QVERIFY(!invoked.isEmpty());
    QCOMPARE(invoked.first().first().toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked != before,
                             5000);
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    before = commands->get("writer.bold")->checked;
    QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
    QTest::qWait(80);
    QCOMPARE(commands->get("writer.bold")->checked, before);
    for (char c : QByteArray("italic"))
      QTest::keyClick(window, c);
    QTRY_COMPARE(search->rowCount(), 1);
    before = commands->get("writer.italic")->checked;
    QSignalSpy paletteClosed(palette, SIGNAL(closed()));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.italic")->checked != before,
                             5000);
    QTRY_VERIFY_WITH_TIMEOUT(!paletteClosed.isEmpty(), 5000);
    QVERIFY(!palette->property("visible").toBool());
    search->setQuery("");
    auto *menu = window->findChild<QObject *>("applicationCommandMenu");
    QVERIFY(menu);
    QMetaObject::invokeMethod(menu, "open");
    QTest::qWait(80);
    before = commands->get("writer.bold")->checked;
    QQuickItem *menuItem = nullptr;
    for (int i = 0; i < menu->property("count").toInt(); ++i) {
      QQuickItem *item = nullptr;
      QVERIFY(QMetaObject::invokeMethod(
          menu, "itemAt", Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, i)));
      if (item && item->objectName() == "menu-writer.bold")
        menuItem = item;
    }
    clickItem(menuItem);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked != before,
                             5000);
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("edit.copy")->enabled, 5000);
    const auto contextDispatches = invoked.size();
    QTest::keyClick(window, Qt::Key_Menu);
    auto *context = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(context);
    QTRY_VERIFY(context->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("edit.copy")->enabled, 5000);
    QQuickItem *contextItem = nullptr;
    QTRY_VERIFY((contextItem = visualItem("classic-menu-entry-edit.copy")) &&
                contextItem->isVisible() && contextItem->isEnabled());
    clickItem(contextItem);
    QTRY_VERIFY_WITH_TIMEOUT(invoked.size() > contextDispatches, 5000);
    QCOMPARE(invoked.last().first().toString(), QString("edit.copy"));
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    before = commands->get("writer.bold")->checked;
    auto *list = palette->property("commandList").value<QObject *>();
    QVERIFY(list);
    QTRY_VERIFY_WITH_TIMEOUT(
        list->property("currentItem").value<QQuickItem *>() != nullptr, 3000);
    clickItem(list->property("currentItem").value<QQuickItem *>());
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked != before,
                             5000);
    view->forceActiveFocus();
    before = commands->get("writer.bold")->checked;
    QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked != before,
                             5000);
    metrics["fiveCommandSurfacesVerified"] = true;
  }
  void classicPageLayoutMenuWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Page layout owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown() &&
                                 session->viewLayoutAvailable(),
                             10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    const auto openPageLayoutMenu = [&] {
      clickItem(renderedItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto viewItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int pageLayoutIndex = -1;
      for (int i = 0; i < viewItems.size(); ++i)
        if (scriptVariant(viewItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:PagesLayout"))
          pageLayoutIndex = i;
      QVERIFY(pageLayoutIndex >= 0);
      list->setProperty("currentIndex", pageLayoutIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, pageLayoutIndex),
                                        Q_ARG(int, 0)));
      list->forceActiveFocus();
      QQuickItem *pageLayout = nullptr;
      QTRY_VERIFY((pageLayout = list->property("currentItem")
                                   .value<QQuickItem *>()) &&
                  pageLayout->objectName() ==
                      "classic-menu-entry-.uno:PagesLayout" &&
                  pageLayout->isVisible() && pageLayout->isEnabled());
      clickItem(pageLayout);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Page Layout"));
    };

    openPageLayoutMenu();
    auto *singlePage =
        renderedItem("classic-menu-entry-.uno:SinglePagePerRow");
    auto *multiplePages =
        renderedItem("classic-menu-entry-.uno:MultiplePagesPerRow");
    auto *bookPages = renderedItem("classic-menu-entry-.uno:BookView");
    QVERIFY(singlePage && multiplePages && bookPages);
    for (auto *entry : {singlePage, multiplePages, bookPages}) {
      QVERIFY(entry->isVisible() && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().checkable &&
              !accessible->state().disabled);
    }
    QVERIFY(!QAccessible::queryAccessibleInterface(singlePage)
                 ->state()
                 .checked);
    QVERIFY(QAccessible::queryAccessibleInterface(multiplePages)
                ->state()
                .checked);
    QVERIFY(!QAccessible::queryAccessibleInterface(bookPages)
                 ->state()
                 .checked);
    screenshot("classic-view-page-layout-menu");

    clickItem(singlePage);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("single"),
                              15000);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openPageLayoutMenu();
    bookPages = renderedItem("classic-menu-entry-.uno:BookView");
    QVERIFY(bookPages && bookPages->isEnabled());
    bookPages->forceActiveFocus();
    QTRY_VERIFY(bookPages->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"),
                              15000);
    QTRY_VERIFY(view->hasActiveFocus());

    openPageLayoutMenu();
    multiplePages =
        renderedItem("classic-menu-entry-.uno:MultiplePagesPerRow");
    bookPages = renderedItem("classic-menu-entry-.uno:BookView");
    QVERIFY(multiplePages && multiplePages->isEnabled() && bookPages);
    QVERIFY(QAccessible::queryAccessibleInterface(multiplePages)
                ->state()
                .checkable);
    QVERIFY(QAccessible::queryAccessibleInterface(bookPages)
                ->state()
                .checked);
    clickItem(multiplePages);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(),
                              QString("automatic"), 15000);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->close(true);
    const auto readonlySource = work.path() + "/Page layout readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    openPageLayoutMenu();
    bookPages = renderedItem("classic-menu-entry-.uno:BookView");
    QVERIFY(bookPages && bookPages->isEnabled());
    clickItem(bookPages);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"),
                              15000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    window->resize(800, 600);
    QTRY_COMPARE(window->width(), 800);
    view->setZoom(1.0);
    QTRY_VERIFY(session->viewLayoutAvailable());
    auto *singleStatus = renderedItem("statusViewLayout-single");
    auto *bookStatus = renderedItem("statusViewLayout-book");
    QVERIFY(singleStatus && bookStatus);
    QTRY_VERIFY(singleStatus->isVisible() && singleStatus->isEnabled());
    clickItem(singleStatus);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("single"), 15000);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->caret().height() > 0);
    clickItem(bookStatus);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"), 15000);
    QTRY_VERIFY(view->scrollX() > 0);
    QTRY_VERIFY(view->documentRectToItem(session->caret()).right() <=
                view->width() * 0.70 + 1.0);
    QCOMPARE(view->zoom(), 1.0);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
    screenshot("classic-narrow-book-view-caret-context");
    const auto manualScroll = view->scrollX() - 40;
    view->setScrollX(manualScroll);
    QVERIFY(!window->grabWindow().isNull());
    QCOMPARE(view->scrollX(), manualScroll);
    window->resize(1280, 820);
    metrics["classicPageLayoutMenuVerified"] = true;
  }
  void classicWholePageZoomWorkflow() {
    window->resize(1280, 820);
    const auto owned = work.path() + "/Whole page zoom owned.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(view->wholePageZoomAvailable(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(view->optimalZoomAvailable(), 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    const auto openZoomMenu = [&] {
      clickItem(renderedItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto viewItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int zoomIndex = -1;
      for (int i = 0; i < viewItems.size(); ++i)
        if (scriptVariant(viewItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:ZoomMenu"))
          zoomIndex = i;
      QVERIFY(zoomIndex >= 0);
      list->setProperty("currentIndex", zoomIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, zoomIndex), Q_ARG(int, 0)));
      list->forceActiveFocus();
      QQuickItem *zoomMenu = nullptr;
      QTRY_VERIFY((zoomMenu = list->property("currentItem")
                                 .value<QQuickItem *>()) &&
                  zoomMenu->objectName() ==
                      "classic-menu-entry-.uno:ZoomMenu" &&
                  zoomMenu->isVisible() && zoomMenu->isEnabled());
      clickItem(zoomMenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Zoom"));
    };

    const auto optimalExtent = [&] {
      const auto page = session->currentPhysicalPageExtent();
      const auto rulerWidth = session->horizontalRulerPageWidthMm100();
      const auto start = session->horizontalRulerLeftOffsetMm100() +
                         session->horizontalRulerMargin1Mm100();
      const auto end = session->horizontalRulerLeftOffsetMm100() +
                       session->horizontalRulerMargin2Mm100();
      const auto scale = page.width() / rulerWidth;
      return QRectF(page.x() + start * scale, page.y(),
                    (end - start) * scale, page.height());
    }();
    QVERIFY(optimalExtent.width() > 0);
    const auto expectedOptimal = std::clamp(
        (view->width() - 32) * 15.0 / optimalExtent.width(), 0.25, 3.0);

    openZoomMenu();
    auto *optimal = renderedItem("classic-menu-entry-.uno:ZoomOptimal");
    QVERIFY(optimal && optimal->isVisible() && optimal->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(optimal);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Optimal"));
    screenshot("classic-zoom-optimal-menu");
    clickItem(optimal);
    QTRY_VERIFY(std::abs(view->zoom() - expectedOptimal) < 0.001);
    auto textOnScreen = view->documentRectToItem(optimalExtent);
    QVERIFY(textOnScreen.left() >= 15 &&
            textOnScreen.right() <= view->width() - 15);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openZoomMenu();
    auto *wholePage = renderedItem("classic-menu-entry-.uno:ZoomPage");
    QVERIFY(wholePage && wholePage->isVisible() && wholePage->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(wholePage);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Entire Page"));
    screenshot("classic-zoom-entire-page-menu");
    const auto page = session->currentPhysicalPageExtent();
    const auto expected = std::clamp(
        std::min((view->width() - 32) * 15.0 / page.width(),
                 (view->height() - view->documentTopMargin() - 16) * 15.0 /
                     page.height()),
        0.25, 3.0);
    clickItem(wholePage);
    QTRY_VERIFY(std::abs(view->zoom() - expected) < 0.001);
    QTRY_VERIFY(view->hasActiveFocus());
    auto pageOnScreen = view->documentRectToItem(page);
    QVERIFY(pageOnScreen.left() >= 15 &&
            pageOnScreen.right() <= view->width() - 15);
    QVERIFY(pageOnScreen.top() >= view->documentTopMargin() - 1 &&
            pageOnScreen.bottom() <= view->height() - 15);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    auto *zoomValue = renderedItem("statusZoomValue");
    QVERIFY(zoomValue && zoomValue->isEnabled());
    clickItem(zoomValue);
    auto *zoomDialog = window->findChild<QObject *>("statusZoomDialog");
    QTRY_VERIFY(zoomDialog && zoomDialog->property("visible").toBool());
    auto *dialogWholePage = renderedItem("statusZoomDialogWholePage");
    auto *dialogOptimal = renderedItem("statusZoomDialogOptimal");
    auto *dialogApply = renderedItem("statusZoomDialogApply");
    QVERIFY(dialogOptimal && dialogOptimal->isEnabled() && dialogWholePage &&
            dialogWholePage->isEnabled() && dialogApply);
    accessible = QAccessible::queryAccessibleInterface(dialogOptimal);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Fit the width of the current text area"));
    clickItem(dialogOptimal);
    QTRY_COMPARE(zoomDialog->property("zoomMode").toString(),
                 QString("optimal"));
    QTRY_VERIFY(dialogOptimal->property("checked").toBool());
    QVERIFY(dialogApply->isEnabled());
    screenshot("classic-zoom-dialog-optimal");
    clickItem(dialogApply);
    QTRY_VERIFY(!zoomDialog->property("visible").toBool());
    QTRY_VERIFY(std::abs(view->zoom() - expectedOptimal) < 0.001);
    textOnScreen = view->documentRectToItem(optimalExtent);
    QVERIFY(textOnScreen.left() >= 15 &&
            textOnScreen.right() <= view->width() - 15);
    screenshot("classic-zoom-optimal-applied");

    clickItem(zoomValue);
    QTRY_VERIFY(zoomDialog->property("visible").toBool());
    dialogWholePage = renderedItem("statusZoomDialogWholePage");
    dialogApply = renderedItem("statusZoomDialogApply");
    QVERIFY(dialogWholePage && dialogWholePage->isEnabled() && dialogApply);
    accessible = QAccessible::queryAccessibleInterface(dialogWholePage);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Fit the current page"));
    clickItem(dialogWholePage);
    QTRY_COMPARE(zoomDialog->property("zoomMode").toString(),
                 QString("whole-page"));
    QTRY_VERIFY(dialogWholePage->property("checked").toBool());
    QVERIFY(dialogApply->isEnabled());
    screenshot("classic-zoom-dialog-entire-page");
    clickItem(dialogApply);
    QTRY_VERIFY(!zoomDialog->property("visible").toBool());
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->close(true);
    const auto readonly = work.path() + "/Whole page zoom readonly.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(view->wholePageZoomAvailable(), 10000);
    // The read-only LOK view does not currently expose authoritative ruler
    // geometry. Optimal must fail closed rather than reuse the prior
    // document's text area, while the page-geometry-only mode remains usable.
    QVERIFY(!view->optimalZoomAvailable());
    openZoomMenu();
    optimal = renderedItem("classic-menu-entry-.uno:ZoomOptimal");
    QVERIFY(optimal && !optimal->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(optimal);
    QVERIFY(accessible && accessible->state().disabled);
    wholePage = renderedItem("classic-menu-entry-.uno:ZoomPage");
    QVERIFY(wholePage && wholePage->isEnabled());
    wholePage->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(wholePage->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->readOnly() && !session->dirty() &&
            !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QTest::qWait(50);
    metrics["classicWholePageZoomVerified"] = true;
    metrics["classicOptimalZoomVerified"] = true;
  }
  void pointerMenusAndDrops() {
    resetText("Mouse selection validation");
    view->forceActiveFocus();
    view->setZoom(1);
    view->setScrollY(0);
    QTest::keyClick(window, Qt::Key_Home);
    QTest::qWait(200);
    const auto caret = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    QVERIFY(!caret.isEmpty());
    const auto pos =
        view->mapToScene(caret.topLeft() + QPointF(8, caret.height() / 2))
            .toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::qWait(100);
    QVERIFY2(selectedText().contains("Mouse"),
             "Double click must select real document text");
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseMove(window, pos + QPoint(120, 0));
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        pos + QPoint(120, 0));
    QTest::qWait(100);
    QVERIFY(!selectedText().trimmed().isEmpty());
    metrics["pointerSelectionVerified"] = true;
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
    auto *drawer = window->findChild<QObject *>("inspectorDrawer");
    auto restoreUi = qScopeGuard([&] {
      QMetaObject::invokeMethod(palette, "close");
      if (drawer)
        QMetaObject::invokeMethod(drawer, "close");
      window->resize(1280, 820);
      QCoreApplication::processEvents();
    });
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    screenshot("palette");
    QMetaObject::invokeMethod(palette, "close");
    auto *accessible = QAccessible::queryAccessibleInterface(view);
    QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    QVERIFY(accessible->parent());
    auto *button = visualItem("tool-writer.bold");
    QVERIFY(button);
    auto *buttonInterface = QAccessible::queryAccessibleInterface(button);
    QVERIFY(buttonInterface);
    QCOMPARE(buttonInterface->role(), QAccessible::Button);
    QCOMPARE(buttonInterface->text(QAccessible::Name), QString("Bold"));
    button->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY(window->activeFocusItem());
    QVERIFY(window->activeFocusItem() != button);
    // Change actual semantic theme via its QML singleton, using a small
    // component in the same engine.
    QQmlComponent theme(engine.get());
    theme.setData(
        "import QtQuick; import 'components'; QtObject { "
        "readonly property int skin: LmTheme.skin; "
        "readonly property int density: LmTheme.density; "
        "readonly property int colorMode: LmTheme.colorMode; "
        "readonly property bool dark: LmTheme.dark; "
        "readonly property bool highContrast: LmTheme.highContrast; "
        "function configure(s: int, d: int, n: bool) { "
        "LmTheme.skin=s; LmTheme.density=d; LmTheme.dark=n } "
        "function restore(s: int, d: int, m: int, n: bool, h: bool) { "
        "LmTheme.skin=s; LmTheme.density=d; LmTheme.colorMode=m; "
        "LmTheme.dark=n; LmTheme.highContrast=h } }",
        QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/ThemeHarness.qml")));
    std::unique_ptr<QObject> controller(theme.create());
    QVERIFY2(controller != nullptr, qPrintable(theme.errorString()));
    const int initialSkin = controller->property("skin").toInt();
    const int initialDensity = controller->property("density").toInt();
    const int initialColorMode = controller->property("colorMode").toInt();
    const bool initialDark = controller->property("dark").toBool();
    const bool initialHighContrast =
        controller->property("highContrast").toBool();
    auto restoreTheme = qScopeGuard([&] {
      QMetaObject::invokeMethod(
          controller.get(), "restore", Q_ARG(int, initialSkin),
          Q_ARG(int, initialDensity), Q_ARG(int, initialColorMode),
          Q_ARG(bool, initialDark), Q_ARG(bool, initialHighContrast));
      QCoreApplication::processEvents();
    });
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true}) {
          QVERIFY(QMetaObject::invokeMethod(
              controller.get(), "configure", Q_ARG(int, skin),
              Q_ARG(int, density), Q_ARG(bool, dark)));
          screenshot(QString("skin-%1-density-%2-dark-%3")
                         .arg(skin)
                         .arg(density)
                         .arg(dark));
        }
    window->resize(800, 760);
    QTest::qWait(100);
    QVERIFY(drawer);
    QMetaObject::invokeMethod(drawer, "open");
    QTRY_VERIFY(drawer->property("visible").toBool());
    screenshot("tablet-touch-inspector");
    QMetaObject::invokeMethod(drawer, "close");
    window->resize(390, 700);
    QTest::qWait(100);
    screenshot("phone-touch");
    window->resize(1280, 820);
  }
  void scaleModelsAndShortcuts() {
    window->setProperty("scaleMode", true);
    QTest::qWait(250);
    auto *stylesList = window->findChild<QObject *>("stylesList");
    QVERIFY(stylesList);
    QCOMPARE(styles.rowCount(), 50000);
    for (int i = 0; i < 25; ++i) {
      stylesList->setProperty("contentY", i * 90000.0);
      QTest::qWait(8);
    }
    screenshot("styles-model");
    metrics["stylesRows"] = styles.rowCount();
    screenshot("scale-initial");
    auto *tableView = window->findChild<QObject *>("stressTable");
    QVERIFY(tableView);
    auto *scale = window->findChild<QObject *>("scaleLab");
    QVERIFY(scale);
    const auto tableStartRss = rssMiB(QCoreApplication::applicationPid());
    for (int i = 0; i < 300; ++i) {
      QVERIFY(QMetaObject::invokeMethod(scale, "positionTable",
                                        Q_ARG(int, (i % 100) * 999),
                                        Q_ARG(int, (i % 10) * 11)));
      QTest::qWait(8);
      if (i % 10 == 0)
        QVERIFY(!window->grabWindow().isNull());
    }
    const auto created = scale->property("createdDelegates").toInt();
    const auto reused = scale->property("reusedDelegates").toInt();
    metrics["tableGuiRssStartMiB"] = tableStartRss;
    metrics["tableGuiRssEndMiB"] = rssMiB(QCoreApplication::applicationPid());
    metrics["tableDelegatesCreated"] = created;
    metrics["tableDelegatesReused"] = reused;
    metrics["tableDataReads"] = table.reads();
    QVERIFY(created < 3000);
    QVERIFY(reused > 100);
    QCOMPARE(table.rowCount(), 100000);
    QCOMPARE(table.columnCount(), 100);
    auto *item = qobject_cast<QQuickItem *>(tableView);
    QVERIFY(item);
    QVERIFY(QMetaObject::invokeMethod(scale, "positionTable", Q_ARG(int, 0),
                                      Q_ARG(int, 0)));
    QTest::qWait(100);
    QVERIFY(!window->grabWindow().isNull());
    item->forceActiveFocus();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene(QPointF(30, 20)).toPoint());
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Down);
    auto *selection =
        tableView->property("selectionModel").value<QItemSelectionModel *>();
    QVERIFY(selection);
    qInfo() << "Table current index / focus:" << selection->currentIndex()
            << window->activeFocusItem();
    QCOMPARE(selection->currentIndex().row(), 1);
    QCOMPARE(selection->currentIndex().column(), 1);
    QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
    QVERIFY(!selection->selectedIndexes().isEmpty());
    auto start = item->mapToScene(QPointF(20, 20)).toPoint();
    auto end = item->mapToScene(QPointF(240, 100)).toPoint();
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(window, end);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
    QVERIFY(selection->selectedIndexes().size() > 1);
    auto *treeView = window->findChild<QObject *>("stressTree");
    QVERIFY(treeView);
    QVERIFY(QMetaObject::invokeMethod(treeView, "expand", Q_ARG(int, 0)));
    QTest::qWait(100);
    QVERIFY(!window->grabWindow().isNull());
    QVERIFY(treeView->property("rows").toInt() > 1000);
    QVERIFY(QMetaObject::invokeMethod(treeView, "collapse", Q_ARG(int, 0)));
    auto *list = window->findChild<QObject *>("propertiesList");
    QVERIFY(list);
    for (int i = 0; i < 50; ++i) {
      treeView->setProperty("contentY", i * 600.0);
      list->setProperty("contentY", i * 50000.0);
      QTest::qWait(8);
    }
    window->resize(800, 760);
    QTest::qWait(100);
    window->resize(1280, 820);
    QTest::qWait(100);
    screenshot("scale-models");
    const auto originalCommands = commands->rowCount();
    const auto originalShortcuts = commands->shortcutCount();
    // Existing 20, plus the verified Classic Go to Page, Find and Replace,
    // Hyperlink, Formatting Marks, manual Line Break, Column Break, No-break
    // Space, Non-breaking Hyphen, Soft Hyphen, Update Fields, Auto
    // Spellcheck, Spelling and Grammar, Thesaurus, the two official
    // paragraph-direction entries, the Paste Special chooser, and Cycle Case.
    QCOMPARE(originalShortcuts, 37);
    QCOMPARE(commands->get("writer.changeCaseCycle")->shortcut,
             QString("Shift+F3"));
    QCOMPARE(commands->get("edit.pasteSpecial")->shortcut,
             QString("Ctrl+Shift+V"));
    QCOMPARE(commands->get("edit.gotoPage")->shortcut, QString("Ctrl+G"));
    QCOMPARE(commands->get("edit.findReplace")->shortcut, QString("Ctrl+H"));
    QCOMPARE(commands->get("writer.insertHyperlink")->shortcut,
             QString("Ctrl+K"));
    QCOMPARE(commands->get("view.formattingMarks")->shortcut,
             QString("Ctrl+F10"));
    QCOMPARE(commands->get("writer.lineBreak")->shortcut,
             QString("Shift+Return"));
    QCOMPARE(commands->get("writer.columnBreak")->shortcut,
             QString("Ctrl+Shift+Return"));
    QCOMPARE(commands->get("writer.nonBreakingSpace")->shortcut,
             QString("Ctrl+Shift+Space"));
    QCOMPARE(commands->get("writer.nonBreakingHyphen")->shortcut,
             QString("Ctrl+Shift+-"));
    QCOMPARE(commands->get("writer.softHyphen")->shortcut,
             QString("Ctrl+-"));
    QCOMPARE(commands->get("writer.updateFields")->shortcut, QString("F9"));
    QCOMPARE(commands->get("writer.spellOnline")->shortcut,
             QString("Shift+F7"));
    QCOMPARE(commands->get("writer.spellingGrammar")->shortcut,
             QString("F7"));
    QCOMPARE(commands->get("writer.thesaurus")->shortcut,
             QString("Ctrl+F7"));
    QCOMPARE(commands->get("writer.directionLtr")->shortcut,
             QString("Ctrl+Shift+A"));
    QCOMPARE(commands->get("writer.directionRtl")->shortcut,
             QString("Ctrl+Shift+D"));
    QSignalSpy hyperlinkRequests(commands.get(),
                                 &lm::CommandRegistry::insertHyperlinkRequested);
    QKeyEvent hyperlinkKey(QEvent::KeyPress, Qt::Key_K, Qt::ControlModifier);
    QVERIFY(commands->dispatchKey(&hyperlinkKey));
    QCOMPARE(hyperlinkRequests.size(), 1);
    commands->addSyntheticCommands(3000);
    QCOMPARE(commands->rowCount(), originalCommands + 3000);
    QCOMPARE(commands->shortcutCount(), originalShortcuts + 3000);
    QSignalSpy conflicts(commands.get(),
                         &lm::CommandRegistry::shortcutConflict);
    QVERIFY(!commands->addShortcut("stress.conflict", "Ctrl+B"));
    QCOMPARE(conflicts.count(), 1);
    QVERIFY(!commands->addShortcut("stress.application-conflict", "Ctrl+O"));
    QCOMPARE(conflicts.count(), 2);
    QVERIFY(!commands->addShortcut("stress.paste-special-conflict",
                                   "Ctrl+Shift+V"));
    QCOMPARE(conflicts.count(), 3);
    QElapsedTimer clock;
    clock.start();
    for (int i = 0; i < 3000; ++i) {
      QKeyEvent key(QEvent::KeyPress, 0xE000 + i,
                    Qt::ControlModifier | Qt::AltModifier);
      QVERIFY(commands->dispatchKey(&key));
    }
    metrics["dispatch3000ShortcutsMs"] = clock.nsecsElapsed() / 1e6;
    window->setProperty("scaleMode", false);
    QVERIFY(!window->grabWindow().isNull());
  }
  void failureAndReopen() {
    view->forceActiveFocus();
    QInputMethodEvent pending("cancel on close", {});
    QCoreApplication::sendEvent(view, &pending);
    QVERIFY(!view->preedit().isEmpty());
    session->open(QUrl::fromLocalFile(document), true);
    QVERIFY(view->preedit().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    const auto rssBefore = rssMiB(session->engineProcessId());
    QJsonArray rssSamples;
    const int reopenCount =
        qMax(80, qEnvironmentVariableIntValue("LM_REOPEN_COUNT"));
    for (int i = 0; i < reopenCount; ++i) {
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
      view->setZoom(i % 2 ? 1.5 : 1);
      QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
      QTest::qWait(80);
      if (i % 4 == 3)
        rssSamples.append(rssMiB(session->engineProcessId()));
    }
    metrics["reopenHelperRssBeforeMiB"] = rssBefore;
    metrics["reopenCount"] = reopenCount;
    metrics["reopenHelperRssAfterMiB"] = rssMiB(session->engineProcessId());
    metrics["reopenHelperRssSamplesMiB"] = rssSamples;
    QVERIFY(rssSamples.last().toDouble() - rssSamples.first().toDouble() < 24);
    session->open(QUrl::fromLocalFile(work.path() + "/missing.odt"), true);
    QTRY_VERIFY_WITH_TIMEOUT(!session->error().isEmpty(), 10000);
    QVERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(document), true);
    session->close(true);
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QVERIFY(session->error().isEmpty());
    QVERIFY(commands->get("writer.bold")->enabled);
  }
  void helperCrashRecovery() {
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0);
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 5000);
    QVERIFY(!session->error().isEmpty());
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(session->engineProcessId() != pid);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    metrics["helperCrashRecoveryVerified"] = true;
  }
  void classicTextCaseMenuAndShortcutWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui text case owned.odt";
    const auto readonly = work.path() + "/Gui text case readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("text case validation.odt"),
                        owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly text case.odt"),
                        readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(session->findLiteral(QStringLiteral("MiXeD 中文 LinkText"), false,
                                 true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY2(found.last()[2].toBool(),
             qPrintable(found.last()[5].toString()));
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    clickItem(renderedItem("classic-menu-4"));
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *list = renderedItem("classicMenuEntries");
    QVERIFY(list);
    const auto formatItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int textIndex = -1;
    for (int i = 0; i < formatItems.size(); ++i)
      if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
          QStringLiteral(".uno:FormatTextMenu"))
        textIndex = i;
    QVERIFY(textIndex >= 0);
    list->setProperty("currentIndex", textIndex);
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, textIndex), Q_ARG(int, 0)));
    QQuickItem *textEntry = nullptr;
    QTRY_VERIFY((textEntry = renderedItem("classic-menu-entry-.uno:FormatTextMenu")) &&
                textEntry->isVisible() && textEntry->isEnabled());
    clickItem(textEntry);
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));

    auto *cascadeList = renderedItem("classicCascadeMenuEntries");
    if (!cascadeList)
      cascadeList = renderedItem("classicMenuEntries");
    QVERIFY(cascadeList);
    cascadeList->setProperty("currentIndex", 20);
    QVERIFY(QMetaObject::invokeMethod(cascadeList, "positionViewAtIndex",
                                      Q_ARG(int, 20), Q_ARG(int, 0)));
    QQuickItem *sentenceEntry = nullptr;
    QTRY_VERIFY((sentenceEntry = renderedItem(
                     "classic-menu-entry-writer.changeCaseSentence")) &&
                sentenceEntry->isVisible() && sentenceEntry->isEnabled());
    clickItem(sentenceEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    // Shift+F3 Cycle Case shortcut on real window + Undo + ODF verification.
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    screenshot("classic-text-case-gui-only");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                  owned, QString("Mixed 中文 Linktext SUF")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Readonly disables all extended case items and ignores Shift+F3.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->textCaseAvailable());
    for (const char *id :
         {"writer.changeCaseCycle", "writer.changeCaseSentence",
          "writer.changeCaseTitle", "writer.changeCaseToggle"})
      QVERIFY(!commands->get(id)->enabled);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    const auto finishedBefore = finished.size();
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTest::qWait(50);
    QCOMPARE(finished.size(), finishedBefore);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicTextCaseGuiOnlyVerified"] = true;
  }
  void classicSplitTableMenuAndDockWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui split table owned.odt";
    const auto baseline = work.path() + "/Gui split table baseline.odt";
    const auto applied = work.path() + "/Gui split table applied.odt";
    const auto undone = work.path() + "/Gui split table undone.odt";
    const auto redone = work.path() + "/Gui split table redone.odt";
    const auto reopened = work.path() + "/Gui split table reopened.odt";
    const auto readonly = work.path() + "/Gui split table readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("table split validation.odt"),
                        owned));
    QVERIFY(QFile::copy(owned, baseline));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly table split.odt"),
                        readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY2_WITH_TIMEOUT(
          session->ready(),
          qPrintable(QString("lifecycle=%1 recovery=%2 error=%3")
                         .arg(int(session->lifecycle()))
                         .arg(session->recoveryRequired())
                         .arg(session->error())),
          25000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy split(session.get(), &lm::DocumentSession::splitTableFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };

    // Row 0 keeps Split Table disabled.
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), QStringLiteral("H1"));
    QVERIFY(!session->splitTableAvailable() &&
            !commands->get("writer.tableSplitTable")->enabled);

    // Move to Row 2 (R2C1 中文): Split Table enables.
    QTest::keyClick(window, Qt::Key_Down);
    barrier();
    QTest::keyClick(window, Qt::Key_Down);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("R2C1 中文"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable() &&
                                 commands->get("writer.tableSplitTable")->enabled,
                             10000);

    // Open via Table > Split Table... menu, accept Copy heading (2), Undo.
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    clickItem(renderedItem("classic-menu-6"));
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *menuEntry = nullptr;
    QTRY_VERIFY((menuEntry = renderedItem("classic-menu-entry-writer.tableSplitTable")) &&
                menuEntry->isVisible() && menuEntry->isEnabled());
    clickItem(menuEntry);
    auto *dialog = window->findChild<QObject *>("splitTableDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *copyRadio = renderedItem("splitTableCopyHeading");
    QVERIFY(copyRadio);
    QTRY_VERIFY(copyRadio->hasActiveFocus());
    auto s = split.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), s + 1, 15000);
    QCOMPARE(split.last()[2].toInt(), 2);
    QVERIFY2(split.last()[3].toBool(), qPrintable(split.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && view->hasActiveFocus());
    QVERIFY(session->dirty());

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_VERIFY(!session->dirty());
    {
      QSignalSpy foundCell(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(QStringLiteral("R2C1 中文"), false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(foundCell.size(), 1, 10000);
      QVERIFY(foundCell.last()[2].toBool());
      const QRectF r = foundCell.last()[4].toRectF();
      const QPoint pt(qRound(r.center().x()), qRound(r.center().y()));
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
      QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                                QStringLiteral("R2C1 中文"), 10000);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable() &&
                                 commands->get("writer.tableSplitTable")->enabled,
                             10000);

    // Open via contextual dock button, select No heading (1), accept, Undo/Redo/Save/Reopen.
    QQuickItem *dockBtn = nullptr;
    QTRY_VERIFY((dockBtn = renderedItem("tool-writer.tableSplitTable")) &&
                dockBtn->isVisible() && dockBtn->isEnabled());
    clickItem(dockBtn);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *noHeadingRadio = renderedItem("splitTableNoHeading");
    auto *acceptBtn = renderedItem("splitTableAccept");
    QVERIFY(noHeadingRadio && acceptBtn);
    clickItem(noHeadingRadio);
    QTRY_VERIFY(noHeadingRadio->property("checked").toBool());
    s = split.size();
    clickItem(acceptBtn);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), s + 1, 15000);
    QCOMPARE(split.last()[2].toInt(), 1);
    QVERIFY2(split.last()[3].toBool(), qPrintable(split.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && view->hasActiveFocus());
    screenshot("classic-split-table-gui-only");

    auto sv = saved.size();
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_split_table.py"),
                  QStringLiteral("--mode"), QStringLiteral("1"),
                  fixtureDir.filePath("table split validation.odt"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Readonly keeps Split Table disabled at row 2 and leaves bytes unchanged.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(QStringLiteral("R2C1 中文"), false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    const QRectF cellRect = found.last()[4].toRectF();
    const QPoint cellPt(qRound(cellRect.center().x()),
                        qRound(cellRect.center().y()));
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, cellPt, 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, cellPt, 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() > 0 &&
                                 session->surroundingText() ==
                                     QStringLiteral("R2C1 中文"),
                             10000);
    QVERIFY(!session->splitTableAvailable() &&
            !commands->get("writer.tableSplitTable")->enabled);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicSplitTableGuiOnlyVerified"] = true;
  }
  void classicShadowAndOutlineFontMenuWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui shadow outline owned.odt";
    const auto readonly = work.path() + "/Gui shadow outline readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("reset validation.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly reset.odt"), readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window && view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    barrier();
    auto *shadow = commands->get("writer.shadow");
    auto *outline = commands->get("writer.outlineFont");
    QVERIFY(shadow && outline);
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    const auto openTextSubmenu = [&] {
      clickItem(renderedItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:FormatTextMenu"))
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, textIndex), Q_ARG(int, 0)));
      QQuickItem *textEntry = nullptr;
      QTRY_VERIFY((textEntry = renderedItem("classic-menu-entry-.uno:FormatTextMenu")) &&
                  textEntry->isVisible() && textEntry->isEnabled());
      clickItem(textEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
    };
    const auto clickTextItem = [&](int index, const QString &id) {
      auto *cascadeList = renderedItem("classicCascadeMenuEntries");
      if (!cascadeList)
        cascadeList = renderedItem("classicMenuEntries");
      QVERIFY(cascadeList);
      cascadeList->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(cascadeList, "positionViewAtIndex",
                                        Q_ARG(int, index), Q_ARG(int, 0)));
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = renderedItem("classic-menu-entry-" + id)) &&
                  item->isVisible() && item->isEnabled());
      clickItem(item);
    };

    openTextSubmenu();
    clickTextItem(10, shadow->id);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    openTextSubmenu();
    clickTextItem(11, outline->id);
    QTRY_VERIFY(shadow->checked && outline->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    screenshot("classic-shadow-outline-gui-only");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_reset_odt.py"),
                  owned, QString("shadow-outline-both")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!shadow->enabled && !outline->enabled);
    openTextSubmenu();
    auto *cascadeList = renderedItem("classicCascadeMenuEntries");
    if (!cascadeList)
      cascadeList = renderedItem("classicMenuEntries");
    QVERIFY(cascadeList);
    for (const auto &spec : {QPair<int, QString>{10, shadow->id},
                            QPair<int, QString>{11, outline->id}}) {
      cascadeList->setProperty("currentIndex", spec.first);
      QQuickItem *roEntry = nullptr;
      QTRY_VERIFY((roEntry = renderedItem("classic-menu-entry-" + spec.second)) &&
                  roEntry->isVisible());
      QVERIFY(!roEntry->isEnabled());
    }
    QMetaObject::invokeMethod(popup, "close");
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicShadowAndOutlineGuiOnlyVerified"] = true;
  }
  void classicReinstateTrackedChangeGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto ownedInsert = work.path() + "/Gui reinstate insert.odt";
    const auto ownedDelete = work.path() + "/Gui reinstate delete.odt";
    const auto readonly = work.path() + "/Gui reinstate readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("tracked changes.odt"), ownedInsert));
    QVERIFY(QFile::copy(fixtureDir.filePath("tracked changes.odt"), ownedDelete));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly tracked changes.odt"), readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto findByType = [&](const QString &type) {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == type)
          return entry.toMap();
      }
      return QVariantMap();
    };
    const auto findById = [&](const QString &id) {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("id").toString() == id)
          return entry.toMap();
      }
      return QVariantMap();
    };

    auto *reinstate = commands->get("writer.reinstateTrackedChange");
    auto *nextChange = commands->get("writer.nextTrackedChange");
    QVERIFY(reinstate && nextChange);
    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);

    const auto openTrackChangesSubmenu = [&](QQuickItem *&entryOut) {
      clickItem(renderedItem("classic-menu-1"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto editItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int changesIndex = -1;
      for (int i = 0; i < editItems.size(); ++i) {
        if (scriptVariant(editItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:ChangesMenu")) {
          changesIndex = i;
          break;
        }
      }
      QVERIFY(changesIndex >= 0);
      list->setProperty("currentIndex", changesIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, changesIndex), Q_ARG(int, 0)));
      QQuickItem *changesEntry = nullptr;
      QTRY_VERIFY((changesEntry = renderedItem("classic-menu-entry-.uno:ChangesMenu")) &&
                  changesEntry->isVisible() && changesEntry->isEnabled());
      clickItem(changesEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Track Changes"));
      auto *subList = renderedItem("classicMenuEntries");
      QVERIFY(subList);
      subList->setProperty("currentIndex", 12);
      QVERIFY(QMetaObject::invokeMethod(subList, "positionViewAtIndex",
                                        Q_ARG(int, 12), Q_ARG(int, 0)));
      QTRY_VERIFY((entryOut = renderedItem("classic-menu-entry-writer.reinstateTrackedChange")) &&
                  entryOut->isVisible());
    };

    // 1. Insert reinstate via Edit > Track Changes [12].
    session->open(QUrl::fromLocalFile(ownedInsert), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window && view->hasActiveFocus());

    QVERIFY(!reinstate->enabled && !session->redlineReinstateAvailable());
    QQuickItem *menuEntry = nullptr;
    openTrackChangesSubmenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    const auto insertId = findByType(QStringLiteral("Insert")).value("id").toString();
    QVERIFY(!insertId.isEmpty());
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QSignalSpy reinstated(session.get(),
                          &lm::DocumentSession::redlineReinstateFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);

    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int step = 0; step < 3 && session->selectedRedlineId() != insertId; ++step) {
      const auto navBefore = navigated.size();
      QVERIFY(commands->trigger("writer.nextTrackedChange"));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
    }
    QCOMPARE(session->selectedRedlineId(), insertId);
    QTRY_VERIFY(reinstate->enabled && session->redlineReinstateAvailable());

    openTrackChangesSubmenu(menuEntry);
    QVERIFY(menuEntry->isEnabled());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), 1, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[2].toString(), insertId);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QCOMPARE(findById(insertId).value("type").toString(), QString("Delete"));

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!findByType(QStringLiteral("Insert")).isEmpty());
    QCOMPARE(session->redlines().size(), 3);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(findByType(QStringLiteral("Insert")).isEmpty());
    QCOMPARE(session->redlines().size(), 3);
    QVERIFY(session->dirty());

    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                    QStringLiteral("reinstate-insert"), ownedInsert});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }
    session->open(QUrl::fromLocalFile(ownedInsert), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(findByType(QStringLiteral("Insert")).isEmpty());

    // 2. Delete reinstate via textContext [29] (Qt::RightButton at caret + Qt::Key_Menu check).
    session->open(QUrl::fromLocalFile(ownedDelete), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    const auto deleteId = findByType(QStringLiteral("Delete")).value("id").toString();
    QVERIFY(!deleteId.isEmpty());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int step = 0; step < 3 && session->selectedRedlineId() != deleteId; ++step) {
      const auto navBefore = navigated.size();
      QVERIFY(commands->trigger("writer.nextTrackedChange"));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
    }
    QCOMPARE(session->selectedRedlineId(), deleteId);
    QTRY_VERIFY(reinstate->enabled && session->redlineReinstateAvailable());

    QTRY_VERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
    const auto caret = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    const auto point = view->mapToScene(caret.center() - QPointF(8, 0)).toPoint();
    QTest::mouseClick(window, Qt::RightButton, {}, point);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Text context menu"));
    const auto ctxItems = scriptVariant(popup->property("displayItems")).toList();
    int rejectCtx = -1;
    int reinstateCtx = -1;
    for (int i = 0; i < ctxItems.size(); ++i) {
      const auto id = scriptVariant(ctxItems[i]).toMap().value("registryId").toString();
      if (id == "writer.rejectTrackedChange")
        rejectCtx = i;
      else if (id == "writer.reinstateTrackedChange")
        reinstateCtx = i;
    }
    QVERIFY(rejectCtx >= 0 && reinstateCtx == rejectCtx + 1);
    QQuickItem *ctxEntry = nullptr;
    QTRY_VERIFY((ctxEntry = renderedItem("classic-menu-entry-writer.reinstateTrackedChange")) &&
                ctxEntry->isVisible() && ctxEntry->isEnabled());
    screenshot("classic-reinstate-gui-only");
    clickItem(ctxEntry);

    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), 2, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[2].toString(), deleteId);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);
    QVERIFY(session->dirty());

    const auto savesBeforeDelete = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savesBeforeDelete + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                    QStringLiteral("reinstate-delete"), ownedDelete});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }
    session->open(QUrl::fromLocalFile(ownedDelete), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);

    // 3. LoadReadonly disabled/hidden + byte invariance.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto roId = session->redlines().first().toMap().value("id").toString();
    const auto navRo = navigated.size();
    QVERIFY(session->goToRedline(roId, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navRo + 1, 12000);
    QVERIFY(!reinstate->enabled && !session->redlineReinstateAvailable());

    openTrackChangesSubmenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *roCtx = renderedItem("classic-menu-entry-writer.reinstateTrackedChange");
    QVERIFY(!roCtx || !roCtx->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicReinstateTrackedChangeGuiOnlyVerified"] = true;
  }
  void classicOnlineAutoFormatGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto ownedOff = work.path() + "/Gui online autoformat off.odt";
    const auto ownedOn = work.path() + "/Gui online autoformat on.odt";
    const auto savedAsOn = work.path() + "/Gui online autoformat saveas.odt";
    const auto readonly = work.path() + "/Gui online autoformat readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), ownedOff));
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), ownedOn));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly spelling validation.odt"),
                        readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    bool initialOnlineAutoFormat = true;
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (session) {
        if (!session->ready() || session->readOnly() ||
            !session->graphicSelectionId().isEmpty()) {
          session->open(QUrl::fromLocalFile(ownedOn), true);
          (void)QTest::qWaitFor([&] { return session->ready(); }, 15000);
        }
        if (session->ready()) {
          (void)QTest::qWaitFor(
              [&] { return session->onlineAutoFormatAvailable(); }, 8000);
          if (session->onlineAutoFormatAvailable() &&
              session->onlineAutoFormatEnabled() != initialOnlineAutoFormat) {
            QSignalSpy restoreSpy(
                session.get(), &lm::DocumentSession::onlineAutoFormatFinished);
            if (session->setOnlineAutoFormatEnabled(initialOnlineAutoFormat,
                                                    session->documentEpoch())) {
              (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); },
                                    10000);
            }
          }
        }
        session->close(true);
      }
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *action = commands->get("writer.onlineAutoFormat");
    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(action && chrome && popup);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);

    const auto openWhileTypingMenu = [&](QQuickItem *&entryOut) {
      clickItem(renderedItem("classic-menu-8"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto toolsItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int autoFormatIndex = -1;
      for (int i = 0; i < toolsItems.size(); ++i) {
        if (scriptVariant(toolsItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:AutoFormatMenu")) {
          autoFormatIndex = i;
          break;
        }
      }
      QCOMPARE(autoFormatIndex, 10);
      list->setProperty("currentIndex", autoFormatIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, autoFormatIndex),
                                        Q_ARG(int, 0)));
      QQuickItem *autoCorrectEntry = nullptr;
      QTRY_VERIFY(
          (autoCorrectEntry =
               renderedItem("classic-menu-entry-.uno:AutoFormatMenu")) &&
          autoCorrectEntry->isVisible() && autoCorrectEntry->isEnabled());
      clickItem(autoCorrectEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QStringLiteral("AutoCorrect"));
      auto *subList = renderedItem("classicMenuEntries");
      QVERIFY(subList);
      subList->setProperty("currentIndex", 0);
      QVERIFY(QMetaObject::invokeMethod(subList, "positionViewAtIndex",
                                        Q_ARG(int, 0), Q_ARG(int, 0)));
      QTRY_VERIFY(
          (entryOut = renderedItem(
               "classic-menu-entry-writer.onlineAutoFormat")) &&
          entryOut->isVisible());
    };
    const auto closeMenus = [&] {
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QTRY_VERIFY(!cascade->property("visible").toBool());
    };
    const auto runOracle = [&](const QString &path, const QString &mode,
                               const QString &expectedP1,
                               const QString &expectedP2) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_autocorrect.py"),
                    path, mode, expectedP1, expectedP2});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const QString expectedP1 = QStringLiteral(
        "qqqspellerror is intentionally misspelled. This sentence contains "
        "valid English words.");
    const QString baseP2 =
        QStringLiteral("A second controlled English paragraph.");

    // 1. Open ownedOff, verify While Typing checked, toggle OFF via GUI menu click, type " hello abotu " -> literal "abotu ".
    session->open(QUrl::fromLocalFile(ownedOff), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    initialOnlineAutoFormat = session->onlineAutoFormatEnabled();
    QVERIFY(initialOnlineAutoFormat && action->checked);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QQuickItem *menuEntry = nullptr;
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    screenshot("classic-online-autoformat-gui-off");
    closeMenus();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    const auto typeAscii = [&](const QByteArray &text) {
      for (const char ch : text) {
        const Qt::Key key =
            (ch == ' ') ? Qt::Key_Space : Qt::Key(Qt::Key_A + (ch - 'a'));
        QTest::keyClick(window, key);
      }
    };

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii(" hello abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("abotu "),
                             10000);
    QVERIFY(!session->surroundingText().contains("about "));
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(ownedOff, QStringLiteral("off"), expectedP1,
              baseP2 + QStringLiteral(" hello abotu "));

    // 2. Open ownedOn (inherits OFF from profile), toggle ON via GUI menu click, type " hello abotu " -> "Hello about ", Save-As, then toggle OFF -> "abotu ".
    session->open(QUrl::fromLocalFile(ownedOn), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    screenshot("classic-online-autoformat-gui-only");
    closeMenus();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii(" hello abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("about "),
                             10000);
    QVERIFY(!session->surroundingText().contains("abotu "));
    session->saveAs(QUrl::fromLocalFile(savedAsOn), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(savedAsOn, QStringLiteral("on"), expectedP1,
              baseP2 + QStringLiteral(" Hello about "));

    // Toggle OFF via GUI menu click, type "abotu ", save, verify "both" in ODT, reopen, restore ON.
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii("abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("abotu "),
                             10000);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(savedAsOn, QStringLiteral("both"), expectedP1,
              baseP2 + QStringLiteral(" Hello about abotu "));

    session->open(QUrl::fromLocalFile(savedAsOn), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatEnabled());
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().contains("Hello about abotu "), 10000);

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(view->hasActiveFocus());

    // 3. Graphic selection disabled + Escape / .uno:GoToStartOfDoc recovery.
    const auto png = work.path() + "/gui-online-autoformat-img.png";
    QImage image(24, 24, QImage::Format_ARGB32);
    image.fill(QColor(66, 133, 244));
    QVERIFY(image.save(png, "PNG"));
    const int beforeInsert = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > beforeInsert, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    closeMenus();

    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    session->command(".uno:GoToStartOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionId().isEmpty() &&
                                 session->textContextValid() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->enabled,
                             10000);
    QVERIFY(session->onlineAutoFormatEnabled());

    // 4. LoadReadonly disabled state + byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown(), 10000);
    QVERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isVisible() && !menuEntry->isEnabled());
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicOnlineAutoFormatGuiOnlyVerified"] = true;
  }
  void classicImageArrangeGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui image arrange source.odt";
    const auto baseline = work.path() + "/Gui image arrange baseline.odt";
    const auto savedAs = work.path() + "/Gui image arrange saveas.odt";
    const auto undone = work.path() + "/Gui image arrange undo.odt";
    const auto redone = work.path() + "/Gui image arrange redo.odt";
    const auto reopened = work.path() + "/Gui image arrange reopened.odt";
    const auto readonly = work.path() + "/Gui image arrange readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("image arrange.odt"), owned));
    QVERIFY(
        QFile::copy(fixtureDir.filePath("readonly image arrange.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy arranged(session.get(),
                        &lm::DocumentSession::imageArrangeFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          view->mapToScene(
                  view->documentRectToItem(QRectF(pt, QSizeF(1, 1))).topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectImageA = [&] {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(QPoint(2200, 3100));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageArrangeAvailable(".uno:BringToFront"),
          10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    // 1. Select ImageA -> save baseline -> Frame toolbar BringToFront -> Save As -> Undo -> Redo -> Reopen -> ODF oracle.
    selectImageA();
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = renderedItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    QQuickItem *bringBtn = nullptr;
    QTRY_VERIFY(
        (bringBtn =
             renderedItem("tool-writer.imageArrangeBringToFront")) &&
        bringBtn->isVisible() && bringBtn->isEnabled());
    screenshot("classic-image-arrange-gui-toolbar");

    auto arrFrom = arranged.size();
    clickItem(bringBtn);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && !arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(session->dirty());
    screenshot("classic-image-arrange-gui-applied");

    session->saveAs(QUrl::fromLocalFile(savedAs), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());

    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
         QStringLiteral("--two-images"), QStringLiteral("bring-to-front"),
         baseline, savedAs, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // 2. imageContext > Arrange -> Send to Back; Format > Arrange -> Bring to Front.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectImageA();
    // Bring ImageA to front via Format > Arrange first.
    clickItem(renderedItem("classic-menu-4"));
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *formatList = renderedItem("classicMenuEntries");
    QVERIFY(formatList);
    const auto formatItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int arrangeIdx = -1;
    for (int i = 0; i < formatItems.size(); ++i) {
      if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
          QStringLiteral(".uno:ArrangeMenu")) {
        arrangeIdx = i;
        break;
      }
    }
    QVERIFY(arrangeIdx >= 0);
    formatList->setProperty("currentIndex", arrangeIdx);
    QVERIFY(QMetaObject::invokeMethod(formatList, "positionViewAtIndex",
                                      Q_ARG(int, arrangeIdx), Q_ARG(int, 0)));
    QQuickItem *arrangeMenu = nullptr;
    QTRY_VERIFY((arrangeMenu =
                     renderedItem("classic-menu-entry-.uno:ArrangeMenu")) &&
                arrangeMenu->isVisible() && arrangeMenu->isEnabled());
    clickItem(arrangeMenu);
    QQuickItem *bringMenu = nullptr;
    QTRY_VERIFY(
        (bringMenu =
             renderedItem("classic-menu-entry-writer.imageArrangeBringToFront")) &&
        bringMenu->isVisible() && bringMenu->isEnabled());
    arrFrom = arranged.size();
    clickItem(bringMenu);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());

    // Right-click ImageA (now on top) -> imageContext > Arrange -> Send to Back.
    const auto center =
        view->mapToScene(
                view->documentRectToItem(session->graphicSelectionBounds())
                    .center())
            .toPoint();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
    QTRY_VERIFY(popup->property("opened").toBool());
    QQuickItem *ctxArrange = nullptr;
    QTRY_VERIFY((ctxArrange =
                     renderedItem("classic-menu-entry-.uno:ArrangeFrameMenu")) &&
                ctxArrange->isVisible() && ctxArrange->isEnabled());
    clickItem(ctxArrange);
    QQuickItem *sendBackCtx = nullptr;
    QTRY_VERIFY(
        (sendBackCtx =
             renderedItem("classic-menu-entry-writer.imageArrangeSendToBack")) &&
        sendBackCtx->isVisible() && sendBackCtx->isEnabled());
    screenshot("classic-image-arrange-gui-context");
    arrFrom = arranged.size();
    clickItem(sendBackCtx);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());

    // 3. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    for (const auto &id : {QStringLiteral("writer.imageArrangeBringToFront"),
                           QStringLiteral("writer.imageArrangeForwardOne"),
                           QStringLiteral("writer.imageArrangeBackOne"),
                           QStringLiteral("writer.imageArrangeSendToBack")}) {
      QVERIFY(!commands->get(id)->enabled);
      auto *btn = renderedItem("tool-" + id);
      QVERIFY(btn && !btn->isEnabled());
    }
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicImageArrangeGuiOnlyVerified"] = true;
  }
  void classicImageAlignGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui image align source.odt";
    const auto baseline = work.path() + "/Gui image align baseline.odt";
    const auto savedAs = work.path() + "/Gui image align saveas.odt";
    const auto undone = work.path() + "/Gui image align undo.odt";
    const auto redone = work.path() + "/Gui image align redo.odt";
    const auto reopened = work.path() + "/Gui image align reopened.odt";
    const auto asChar = work.path() + "/Gui image align aschar.odt";
    const auto readonly = work.path() + "/Gui image align readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("image align.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("image align aschar.odt"), asChar));
    QVERIFY(
        QFile::copy(fixtureDir.filePath("readonly image align.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy aligned(session.get(), &lm::DocumentSession::imageAlignFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          view->mapToScene(
                  view->documentRectToItem(QRectF(pt, QSizeF(1, 1))).topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectParaImage = [&](QPoint pt = QPoint(3400, 3680)) {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(pt);
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageAlignAvailable(".uno:ObjectAlignLeft"),
          10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    // 1. Select ImageA -> save baseline -> Frame toolbar .uno:ObjectAlign popup -> Right -> Save As -> Undo -> Redo -> Reopen -> ODF oracle.
    selectParaImage();
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = renderedItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    QQuickItem *alignBtn = nullptr;
    QTRY_VERIFY(
        (alignBtn = renderedItem("classic-reference-.uno:ObjectAlign")) &&
        alignBtn->isVisible() && alignBtn->isEnabled());
    clickItem(alignBtn);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *rightEntry = nullptr;
    QTRY_VERIFY(
        (rightEntry = renderedItem("classic-menu-entry-writer.imageAlignRight")) &&
        rightEntry->isVisible() && rightEntry->isEnabled());
    screenshot("classic-image-align-gui-toolbar");

    auto alignFrom = aligned.size();
    clickItem(rightEntry);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && !aligned.last()[5].toBool());
    QVERIFY(aligned.last()[6].toString().isEmpty());
    QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    screenshot("classic-image-align-gui-applied");

    session->saveAs(QUrl::fromLocalFile(savedAs), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY_WITH_TIMEOUT(
        !session->graphicSelectionId().isEmpty() &&
            session->imageAlignAvailable(
                QStringLiteral(".uno:ObjectAlignRight")),
        10000);
    QTRY_VERIFY(!commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());

    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY_WITH_TIMEOUT(
        !session->graphicSelectionId().isEmpty() &&
            session->imageAlignAvailable(
                QStringLiteral(".uno:ObjectAlignRight")),
        10000);
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
         QStringLiteral("--aligned"), QStringLiteral("right"), baseline,
         savedAs, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // 2. imageContext > Align Objects -> Middle.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectParaImage();
    const auto center =
        view->mapToScene(
                view->documentRectToItem(session->graphicSelectionBounds())
                    .center())
            .toPoint();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
    QTRY_VERIFY(popup->property("opened").toBool());
    QQuickItem *ctxAlign = nullptr;
    QTRY_VERIFY((ctxAlign = renderedItem("classic-menu-entry-.uno:ObjectAlign")) &&
                ctxAlign->isVisible() && ctxAlign->isEnabled());
    clickItem(ctxAlign);
    QQuickItem *midCtx = nullptr;
    QTRY_VERIFY(
        (midCtx = renderedItem("classic-menu-entry-writer.imageAlignMiddle")) &&
        midCtx->isVisible() && midCtx->isEnabled());
    screenshot("classic-image-align-gui-context");
    alignFrom = aligned.size();
    clickItem(midCtx);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool());

    // 3. As Character mixed horizontal disabled / vertical enabled.
    session->open(QUrl::fromLocalFile(asChar), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    clickTwips(QPoint(2800, 2500));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->graphicSelectionAsChar() &&
            session->imageAlignAvailable(".uno:AlignUp"),
        10000);
    QVERIFY(!commands->get(QStringLiteral("writer.imageAlignLeft"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.imageAlignMiddle"))->enabled);

    // 4. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    for (const auto &id : {QStringLiteral("writer.imageAlignLeft"),
                           QStringLiteral("writer.imageAlignCenter"),
                           QStringLiteral("writer.imageAlignRight"),
                           QStringLiteral("writer.imageAlignTop"),
                           QStringLiteral("writer.imageAlignMiddle"),
                           QStringLiteral("writer.imageAlignBottom")}) {
      QVERIFY(!commands->get(id)->enabled);
    }
    auto *roAlign = renderedItem("classic-reference-.uno:ObjectAlign");
    auto *roDrop = renderedItem("classic-dropdown-.uno:ObjectAlign");
    QVERIFY(roAlign && !roAlign->isEnabled());
    QVERIFY(roDrop && !roDrop->isEnabled());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicImageAlignGuiOnlyVerified"] = true;
  }
  void classicListStructureGuiWorkflow() {
    window->resize(1280, 820);
    const auto baseWritable =
        work.path() + "/Gui list structure base.odt";
    const auto baseReadonly =
        work.path() + "/Gui list structure readonly.odt";
    const auto owned = work.path() + "/Gui list structure owned.odt";
    {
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
                 {QStringLiteral("-c"), script, baseWritable, baseReadonly});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    }
    QVERIFY(QFile::copy(baseWritable, owned));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(baseReadonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::listStructureFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);

    const auto focusText = [&](const QString &needle) {
      QTRY_VERIFY_WITH_TIMEOUT(session->findAvailable(), 10000);
      QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(needle, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(needle));
      view->forceActiveFocus();
      QTRY_VERIFY(view->hasActiveFocus());
    };
    const auto verifyOracle = [&](const QString &path, const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    path, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto indexInCurrentItems = [&](const QString &key,
                                         const QString &value) {
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < items.size(); ++i)
        if (scriptVariant(items[i]).toMap().value(key).toString() == value)
          return i;
      return -1;
    };
    const auto openFormatLists = [&](QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      clickItem(renderedItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *fmtList = renderedItem("classicMenuEntries");
      QVERIFY(fmtList);
      const int idx =
          indexInCurrentItems(QStringLiteral("uno"),
                              QStringLiteral(".uno:FormatBulletsMenu"));
      QVERIFY(idx >= 0);
      fmtList->setProperty("currentIndex", idx);
      QVERIFY(QMetaObject::invokeMethod(fmtList, "positionViewAtIndex",
                                        Q_ARG(int, idx), Q_ARG(int, 0)));
      QQuickItem *sub = nullptr;
      QTRY_VERIFY((sub = renderedItem("classic-menu-entry-.uno:FormatBulletsMenu")) &&
                  sub->isVisible() && sub->isEnabled());
      clickItem(sub);
      QTRY_VERIFY(cascade->property("visible").toBool());
      scopeOut = cascade->property("contentItem").value<QQuickItem *>();
      QVERIFY(scopeOut);
      QTRY_VERIFY((listOut = visualItem("classicMenuEntries", scopeOut)) &&
                  listOut->isVisible());
    };
    const auto openContextList = [&](QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      view->forceActiveFocus();
      QTRY_VERIFY(view->hasActiveFocus());
      QTRY_VERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle)
                       .toRectF()
                       .isEmpty());
      const auto caret =
          view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
      const auto point = view->mapToScene(caret.center()).toPoint();
      QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point);
      QTRY_VERIFY(popup->property("opened").toBool());
      auto *ctxList = renderedItem("classicMenuEntries");
      QVERIFY(ctxList);
      const int idx = indexInCurrentItems(QStringLiteral("uno"),
                                          QStringLiteral(".uno:NumberingMenu"));
      QVERIFY(idx >= 0);
      ctxList->setProperty("currentIndex", idx);
      QVERIFY(QMetaObject::invokeMethod(ctxList, "positionViewAtIndex",
                                        Q_ARG(int, idx), Q_ARG(int, 0)));
      QQuickItem *sub = nullptr;
      QTRY_VERIFY((sub = renderedItem("classic-menu-entry-.uno:NumberingMenu")) &&
                  sub->isVisible() && sub->isEnabled());
      clickItem(sub);
      QTRY_VERIFY(cascade->property("visible").toBool());
      scopeOut = cascade->property("contentItem").value<QQuickItem *>();
      QVERIFY(scopeOut);
      QTRY_VERIFY((listOut = visualItem("classicMenuEntries", scopeOut)) &&
                  listOut->isVisible());
    };
    const auto entryById = [&](QQuickItem *list, QQuickItem *scope,
                               const QString &id) {
      const int idx = indexInCurrentItems(QStringLiteral("registryId"), id);
      if (idx < 0)
        return static_cast<QQuickItem *>(nullptr);
      list->setProperty("currentIndex", idx);
      QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, idx),
                                Q_ARG(int, 0));
      QCoreApplication::processEvents();
      auto *item = visualItem("classic-menu-entry-" + id, scope);
      return (item && item->isVisible()) ? item : nullptr;
    };

    // 1. Format > Lists -> Demote BULL_L0_A -> Undo -> Redo -> Ctrl+S -> Reopen -> ODF oracle.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_VERIFY(commands->get("writer.listDemote")->enabled &&
                !commands->get("writer.listPromote")->enabled);
    QQuickItem *list = nullptr;
    QQuickItem *scope = nullptr;
    openFormatLists(list, scope);
    QQuickItem *demoteEntry = nullptr;
    QTRY_VERIFY((demoteEntry = entryById(
                     list, scope, QStringLiteral("writer.listDemote"))) &&
                demoteEntry->isEnabled());
    screenshot("classic-list-structure-gui-format");

    auto finFrom = finished.size();
    clickItem(demoteEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finFrom + 1, 10000);
    QVERIFY2(finished.last()[3].toBool() && !finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
    screenshot("classic-list-structure-gui-demoted");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(session->dirty());
    auto saveFrom = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    verifyOracle(owned, QStringLiteral("demote_a"));

    // 2. textContext > List -> Promote BULL_L1_A1 -> Ctrl+S -> ODF oracle.
    QFile::remove(owned);
    QVERIFY(QFile::copy(baseWritable, owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    QTRY_VERIFY(commands->get("writer.listPromote")->enabled);
    openContextList(list, scope);
    QQuickItem *promoteEntry = nullptr;
    QTRY_VERIFY((promoteEntry = entryById(
                     list, scope, QStringLiteral("writer.listPromote"))) &&
                promoteEntry->isEnabled());
    screenshot("classic-list-structure-gui-context");
    finFrom = finished.size();
    clickItem(promoteEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finFrom + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
    saveFrom = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyOracle(owned, QStringLiteral("promote_a1"));

    // 3. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(baseReadonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : {QStringLiteral("writer.listPromote"),
                           QStringLiteral("writer.listDemote"),
                           QStringLiteral("writer.listPromoteSubLevels"),
                           QStringLiteral("writer.listDemoteSubLevels"),
                           QStringLiteral("writer.listInsertUnnumbered")})
      QVERIFY(!commands->get(id)->enabled);

    const auto roTriggers = triggered.size();
    openFormatLists(list, scope);
    QQuickItem *roDemote = nullptr;
    QTRY_VERIFY((roDemote = entryById(
                     list, scope, QStringLiteral("writer.listDemote"))) &&
                !roDemote->isEnabled());
    screenshot("classic-list-structure-gui-readonly");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), roTriggers);
    QMetaObject::invokeMethod(cascade, "close");
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    session->close(true);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(baseReadonly), readonlyBytes);
    metrics["classicListStructureGuiOnlyVerified"] = true;
  }
  void cleanupTestCase() {
    QFile f(evidence + "/metrics.json");
    if (f.open(QIODevice::WriteOnly))
      f.write(QJsonDocument(metrics).toJson());
    engine.reset();
    uiLanguage.reset();
    recentDocuments.reset();
    search.reset();
    commands.reset();
    session.reset();
  }
};
QTEST_MAIN(ValidationTests)
#include "ValidationTests.moc"
