// Classic UI view, sidebar, status bar, zoom, language & Wayland full-screen shell.
#include "tests/support/ClassicUiHarness.h"
#include "tests/support/SessionTestAccess.h"
#include "document/ModernDocumentView.h"
#include "engine/RuntimeManifest.h"

#include <QAbstractItemModel>
#include <QAccessible>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaEnum>
#include <QPointer>
#include <QPixmap>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlIncubator>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScreen>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicViewSidebarStatusUiTests : public QObject {
  Q_OBJECT
  lm::test::ClassicUiHarness harness;
  QTemporaryDir &temporary = harness.temporaryDir();
  lm::DocumentSession *session = nullptr;
  lm::CommandRegistry *commands = nullptr;
  lm::CommandSearchModel *search = nullptr;
  lm::RecentDocuments *recentDocuments = nullptr;
  QQmlApplicationEngine *engine = nullptr;
  lm::UiLanguageController *uiLanguage = nullptr;
  QObject *theme = nullptr;
  QQuickWindow *window = nullptr;
  QString evidence;
  const QStringList &warnings = harness.warnings();

  void capture(const QString &name, bool preservePointer = false,
               QQuickWindow *surface = nullptr) {
    QString err;
    QVERIFY2(harness.captureSnapshot(name, preservePointer, surface, &err),
             qPrintable(err));
  }
  QQuickItem *visibleFileNameField() {
    return harness.visibleFileNameField();
  }
  void waitForFilePickerModel(QQuickItem *filename) {
    QString err;
    QVERIFY2(harness.waitForFilePickerModel(filename, &err), qPrintable(err));
  }
  QQuickItem *standardRoleButton(QQuickItem *parent, int role) {
    return harness.standardRoleButton(parent, role);
  }
  void pressRenderedButton(QQuickItem *button) {
    QString err;
    QVERIFY2(harness.pressRenderedButton(button, &err), qPrintable(err));
  }
  void configure(int skin, int density, bool dark, bool contrast,
                 const QString &language, int mode = 0) {
    QString err;
    QVERIFY2(harness.configure(skin, density, dark, contrast, language, mode,
                               &err),
             qPrintable(err));
  }
  QQuickItem *findItem(const QString &name, QQuickItem *parent = nullptr) {
    return harness.findItem(name, parent);
  }
  void revealFormatEntries(QQuickItem *increase, QQuickItem *decrease,
                           QQuickItem *bar) {
    QString err;
    QVERIFY2(harness.revealToolbarRange(increase, decrease, bar, &err),
             qPrintable(err));
  }
  void revealStandardToolbarButton(QQuickItem *button, QQuickItem *bar) {
    QString err;
    QVERIFY2(harness.revealToolbarButton(button, bar, &err), qPrintable(err));
  }
  void checkLabels(QQuickItem *parent) {
    QString err;
    QVERIFY2(harness.checkLabels(parent, &err), qPrintable(err));
  }
  QList<QQuickItem *> toolbarEntries(QQuickItem *bar) {
    return harness.toolbarEntries(bar);
  }
  static QVariant scriptVariant(const QVariant &value) {
    return lm::test::ClassicUiHarness::scriptVariant(value);
  }
  static QVariantMap toolbarEntry(QQuickItem *loader) {
    return lm::test::ClassicUiHarness::toolbarEntry(loader);
  }
  QStringList toolbarSequence(const QString &name) {
    return harness.toolbarSequence(name);
  }
  void click(const QString &name) {
    QString err;
    QVERIFY2(harness.clickItem(name, &err), qPrintable(err));
  }
  static double ratio(const QColor &a, const QColor &b) {
    return lm::test::ClassicUiHarness::contrastRatio(a, b);
  }

private slots:
  void initTestCase() {
    QString err;
    QVERIFY2(harness.init({}, QStringLiteral("LM_DESIGN_EVIDENCE"), {}, &err),
             qPrintable(err));
    session = harness.session();
    commands = harness.commands();
    search = harness.searchModel();
    recentDocuments = harness.recentDocuments();
    uiLanguage = harness.uiLanguage();
    engine = harness.qmlEngine();
    theme = harness.theme();
    window = harness.window();
    evidence = harness.evidenceDir();
  }
  void cleanup() {
    QString err;
    QVERIFY2(harness.resetBetweenSlots(&err), qPrintable(err));
  }
  void classicCollapsedSidebarRail() {
    if (session->lifecycle() == lm::DocumentSession::Ready && !session->ready()) {
      session->stop(true);
      QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                                lm::DocumentSession::Stopped, 10000);
    }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("developmentToolsVisible", false);
    const auto scrollbarVisible =
        window->property("classicVerticalScrollbarVisible");
    window->setProperty("classicVerticalScrollbarVisible", true);
    auto cleanup = qScopeGuard([&] {
      window->setProperty("inspectorOpen", false);
      window->setProperty("classicSidebarVisible", true);
      window->setProperty("developmentToolsVisible", true);
      window->setProperty("classicVerticalScrollbarVisible", scrollbarVisible);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *rail = findItem("classicSidebarRail");
    auto *canvas = findItem("documentCanvas");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *scrollBar = findItem("classicDocumentVerticalScrollbar");
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    auto *styles = findItem("classicSidebarRail-StyleListDeck");
    auto *gallery = findItem("classicSidebarRail-GalleryDeck");
    auto *navigator = findItem("classicSidebarRail-NavigatorDeck");
    auto *page = findItem("classicSidebarRail-WriterPageDeck");
    auto *inspector = findItem("classicSidebarRail-InspectorDeck");
    auto *changes = findItem("classicSidebarRail-SwManageChangesDeck");
    auto *comments = findItem("classicSidebarRail-CommentsDeck");
    auto *accessibility = findItem("classicSidebarRail-A11yCheckDeck");
    auto *find = findItem("classicSidebarRail-FindDeck");
    auto *settings = findItem("classicSidebarRail-Menu");
    QVERIFY(rail && canvas && ruler && scrollBar && properties && styles &&
            gallery && navigator && page && inspector && changes && comments &&
            accessibility && find && settings);
    QTRY_VERIFY(rail->isVisible());
    QTRY_VERIFY(ruler->isVisible());
    // Density updates the preferred width before RowLayout is polished.
    QTRY_COMPARE(rail->width(), 38.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 1242.);
    QTRY_COMPARE(canvas->width(), 1242.);
    QTRY_VERIFY(scrollBar->isVisible());
    QTRY_COMPARE(scrollBar->width(), 14.);
    QTRY_COMPARE(ruler->width(), 1228.);
    QTRY_COMPARE(ruler->height(), 26.);
    QVERIFY(!ruler->property("stateAvailable").toBool());
    auto *rulerAccessible = QAccessible::queryAccessibleInterface(ruler);
    QVERIFY(rulerAccessible);
    QCOMPARE(rulerAccessible->text(QAccessible::Name),
             QString("Horizontal ruler"));
    QVERIFY(properties->isEnabled() && styles->isEnabled() &&
            navigator->isEnabled() && changes->isEnabled() &&
            comments->isEnabled());
    QVERIFY(!gallery->isEnabled() &&
            !page->isEnabled() && !inspector->isEnabled() &&
            !accessibility->isEnabled() && !find->isEnabled());
    QVERIFY(settings->isEnabled());
    auto *stylesAccessible = QAccessible::queryAccessibleInterface(styles);
    auto *galleryAccessible = QAccessible::queryAccessibleInterface(gallery);
    auto *navigatorAccessible =
        QAccessible::queryAccessibleInterface(navigator);
    QVERIFY(stylesAccessible && galleryAccessible && navigatorAccessible);
    QCOMPARE(stylesAccessible->text(QAccessible::Name), QString("Styles"));
    QCOMPARE(navigatorAccessible->text(QAccessible::Name),
             QString("Navigator"));
    QVERIFY(!navigatorAccessible->state().disabled);
    QVERIFY(navigatorAccessible->text(QAccessible::Description)
                .contains("Open Navigator"));
    QVERIFY(galleryAccessible->state().disabled);
    QVERIFY(galleryAccessible->text(QAccessible::Description)
                .contains("not implemented"));
    capture("classic-sidebar-collapsed");

    pressRenderedButton(styles);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    QVERIFY(sidebar && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 1);
    QTRY_COMPARE(canvas->width(), 982.);
    QTRY_COMPARE(ruler->width(), 968.);
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).x(), 982.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 1242.);
    auto *titleBar = findItem("classicSidebarTitleBar");
    auto *title = findItem("classicSidebarDeckTitle");
    auto *close = findItem("classicSidebarClose");
    QVERIFY(titleBar && title && close && titleBar->isVisible() &&
            title->isVisible() && close->isVisible());
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).y(),
                 canvas->mapToScene(QPointF()).y());
    QTRY_COMPARE(sidebar->height(), canvas->height());
    QTRY_COMPARE(titleBar->mapToScene(QPointF()).y(),
                 sidebar->mapToScene(QPointF()).y());
    QCOMPARE(title->property("text").toString(), QString("Styles"));
    QCOMPARE(findItem("classicSidebarDeck-1"), nullptr);
    auto *titleAccessible = QAccessible::queryAccessibleInterface(title);
    auto *closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(titleAccessible && closeAccessible &&
            !closeAccessible->state().disabled);
    QCOMPARE(titleAccessible->text(QAccessible::Name), QString("Styles"));
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString("Close Sidebar Deck"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(title->property("text").toString(),
                 QString::fromUtf8("样式"));
    titleAccessible = QAccessible::queryAccessibleInterface(title);
    closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(titleAccessible && closeAccessible);
    QCOMPARE(titleAccessible->text(QAccessible::Name),
             QString::fromUtf8("样式"));
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString::fromUtf8("关闭侧边栏面板"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(title->property("text").toString(), QString("Styles"));
    const QStringList familyIds{"Paragraph", "Character", "Frame",
                                "Page", "List", "Table"};
    const QStringList familyNames{"Paragraph Styles", "Character Styles",
                                  "Frame Styles", "Page Styles",
                                  "List Styles", "Table Styles"};
    QList<QQuickItem *> familyButtons;
    qreal previousFamilyX = -1;
    for (int index = 0; index < familyIds.size(); ++index) {
      auto *button = findItem("classicStylesFamily-" + familyIds[index]);
      QVERIFY(button && button->isVisible());
      familyButtons.append(button);
      const auto x = button->mapToScene(QPointF()).x();
      QVERIFY(x > previousFamilyX);
      previousFamilyX = x;
      const bool implemented = index < 2;
      QCOMPARE(button->isEnabled(), implemented);
      QCOMPARE(button->property("checked").toBool(), index == 0);
      QVERIFY(button->property("iconSource").toString()
                  .endsWith("/light/style-family-" +
                            familyIds[index].toLower() + ".svg"));
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QCOMPARE(accessible->state().disabled, !implemented);
      QCOMPARE(accessible->state().checked, index == 0);
      QCOMPARE(accessible->text(QAccessible::Name),
               implemented ? familyNames[index]
                           : familyNames[index] + " — not implemented");
    }
    QCOMPARE(findItem("classicStylesParagraphFamily"), nullptr);
    capture("classic-sidebar-styles-open");

    configure(0, 0, true, false, "en");
    QTRY_VERIFY(familyButtons[0]->property("iconSource").toString()
                    .endsWith("/dark/style-family-paragraph.svg"));
    capture("classic-sidebar-styles-open-dark");
    configure(0, 0, false, false, "en");

    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1242.);
    QTRY_VERIFY(styles->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 982.);
    QTRY_COMPARE(title->property("text").toString(), QString("Styles"));
    QTRY_VERIFY(styles->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1242.);

    pressRenderedButton(comments);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 982.);
    QCOMPARE(sidebar->property("deck").toInt(), 4);
    QTRY_COMPARE(title->property("text").toString(), QString("Comments"));
    auto *commentList = findItem("classicCommentsList");
    QVERIFY(commentList && commentList->isVisible());
    capture("classic-sidebar-comments-open");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1242.);

    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 982.);
    QCOMPARE(sidebar->property("deck").toInt(), 0);
    QTRY_COMPARE(title->property("text").toString(), QString("Properties"));
    QTRY_COMPARE(titleBar->mapToScene(QPointF()).y(),
                 sidebar->mapToScene(QPointF()).y());
    const QStringList propertyItems{
        "classicSidebarFontFamily", "classicSidebarFontSize",
        "classicSidebar-writer.bold",
        "classicSidebar-writer.italic", "classicSidebar-writer.underline",
        "classicSidebar-writer.strikeout",
        "classicSidebar-writer.increaseFontSize",
        "classicSidebar-writer.decreaseFontSize",
        "classicSidebar-writer.alignLeft", "classicSidebar-writer.alignCenter",
        "classicSidebar-writer.alignRight", "classicSidebar-writer.alignJustify",
        "classicSidebar-writer.bullets", "classicSidebar-writer.numbering"};
    for (const auto &name : propertyItems) {
      auto *item = findItem(name);
      QVERIFY2(item && item->isVisible(), qPrintable(name));
      QVERIFY2(!item->isEnabled(), qPrintable(name));
      auto *accessible = QAccessible::queryAccessibleInterface(item);
      QVERIFY2(accessible && !accessible->text(QAccessible::Name).isEmpty(),
               qPrintable(name));
      QVERIFY2(accessible->state().disabled, qPrintable(name));
    }
    for (const auto &headerName : {"classicSidebarCharacterHeader",
                                   "classicSidebarParagraphHeader"}) {
      auto *header = findItem(headerName);
      QVERIFY(header && header->isVisible());
      auto *accessible = QAccessible::queryAccessibleInterface(header);
      QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    }
    QCOMPARE(findItem("classicSidebarCharacterHeader")
                 ->property("title").toString(), QString("Character"));
    QCOMPARE(findItem("classicSidebarParagraphHeader")
                 ->property("title").toString(), QString("Paragraph"));
    QCOMPARE(findItem("classicSidebar-writer.bold")
                 ->property("text").toString(), QString());
    capture("classic-sidebar-properties-open");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1242.);

    // Density changes the button target and the rail follows the content;
    // the Classic strip is no longer a density-independent 60 px column.
    configure(0, 1, false, false, "en");
    QTRY_COMPARE(rail->width(), 44.);
    QTRY_COMPARE(canvas->width(), 1236.);
    configure(0, 2, false, false, "en");
    QTRY_COMPARE(rail->width(), 56.);
    QTRY_COMPARE(canvas->width(), 1224.);
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(rail->width(), 38.);
    QTRY_COMPARE(canvas->width(), 1242.);

    // The official 25.8.3.2 reference was captured at 1024 logical px and
    // still retains the desktop ruler and collapsed Sidebar icon strip.
    // This boundary is Classic-specific; narrower tablet layouts stay hidden.
    window->resize(1024, 800);
    QTRY_VERIFY(rail->isVisible());
    QTRY_VERIFY(ruler->isVisible());
    QCOMPARE(window->property("classicDesktopSurface").toBool(), true);
    QCOMPARE(window->property("desktopSidebarAvailable").toBool(), true);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 986.);
    QTRY_COMPARE(canvas->width(), 986.);
    QTRY_COMPARE(ruler->width(), 972.);
    capture("classic-sidebar-collapsed-1024");

    pressRenderedButton(styles);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 726.);
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).x(), 726.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 986.);
    capture("classic-sidebar-styles-open-1024");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 986.);

    window->resize(800, 800);
    QTRY_VERIFY(!rail->isVisible());
    QTRY_VERIFY(!ruler->isVisible());
    QCOMPARE(window->property("classicDesktopSurface").toBool(), false);
    QCOMPARE(window->property("desktopSidebarAvailable").toBool(), false);
  }
  void classicSidebarSettingsMenuWorkflow_data() {
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse") << false;
    QTest::newRow("keyboard") << true;
  }
  void classicSidebarSettingsMenuWorkflow() {
    QFETCH(bool, keyboard);
    if (session->lifecycle() == lm::DocumentSession::Ready && !session->ready()) {
      session->stop(true);
      QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                                lm::DocumentSession::Stopped, 10000);
    }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("developmentToolsVisible", false);
    const auto epochBefore = session->documentEpoch();
    const bool dirtyBefore = session->dirty();
    auto cleanup = qScopeGuard([&] {
      if (auto *menu =
              window->findChild<QObject *>("classicSidebarSettingsMenu"))
        QMetaObject::invokeMethod(menu, "close");
      window->setProperty("inspectorOpen", false);
      window->setProperty("classicSidebarVisible", true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *settings = findItem("classicSidebarRail-Menu");
    auto *sidebar = findItem("classicSidebar");
    auto *rail = findItem("classicSidebarRail");
    auto *canvas = findItem("documentCanvas");
    auto *document = findItem("documentView");
    QVERIFY(settings && sidebar && rail && canvas && document);
    QVERIFY(settings->isEnabled() && rail->isVisible());
    auto *settingsAccessible = QAccessible::queryAccessibleInterface(settings);
    QVERIFY(settingsAccessible && !settingsAccessible->state().disabled);
    QCOMPARE(settingsAccessible->text(QAccessible::Name),
             QString("Sidebar Settings"));
    QVERIFY(settingsAccessible->text(QAccessible::Description)
                .contains("Open Sidebar settings"));

    auto openMenu = [&] {
      settings->forceActiveFocus();
      QTRY_VERIFY(settings->hasActiveFocus());
      if (keyboard)
        QTest::keyClick(window, Qt::Key_Space);
      else
        pressRenderedButton(settings);
    };
    auto activate = [&](QQuickItem *item) {
      QVERIFY(item && item->isVisible() && item->isEnabled());
      if (keyboard) {
        item->forceActiveFocus();
        QTRY_VERIFY(item->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(item);
      }
    };

    openMenu();
    auto *menu =
        window->findChild<QObject *>("classicSidebarSettingsMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    QTRY_VERIFY(menu->property("x").toDouble() > window->width() / 2.);
    QVERIFY(menu->property("x").toDouble() +
                menu->property("width").toDouble() <=
            settings->mapToScene(QPointF()).x() + 1.);
    QVERIFY(menu->property("y").toDouble() >=
            settings->mapToScene(QPointF()).y() - 1.);
    auto *properties =
        findItem("classicSidebarSettingsDeck-PropertyDeck");
    auto *styles = findItem("classicSidebarSettingsDeck-StyleListDeck");
    auto *gallery = findItem("classicSidebarSettingsDeck-GalleryDeck");
    auto *navigator =
        findItem("classicSidebarSettingsDeck-NavigatorDeck");
    auto *page = findItem("classicSidebarSettingsDeck-WriterPageDeck");
    auto *changes =
        findItem("classicSidebarSettingsDeck-SwManageChangesDeck");
    auto *comments =
        findItem("classicSidebarSettingsDeck-CommentsDeck");
    auto *close = findItem("classicSidebarSettingsClose");
    QVERIFY(properties && styles && gallery && navigator && page && changes &&
            comments && close);
    QVERIFY(properties->isEnabled() && styles->isEnabled() &&
            navigator->isEnabled() && changes->isEnabled() &&
            comments->isEnabled() && close->isEnabled());
    QVERIFY(!gallery->isEnabled() && !page->isEnabled());
    QVERIFY(!properties->property("checked").toBool());
    auto *navigatorAccessible =
        QAccessible::queryAccessibleInterface(navigator);
    auto *galleryAccessible = QAccessible::queryAccessibleInterface(gallery);
    auto *closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(navigatorAccessible && galleryAccessible && closeAccessible);
    QCOMPARE(navigatorAccessible->text(QAccessible::Name),
             QString("Navigator"));
    QVERIFY(!navigatorAccessible->state().disabled);
    QVERIFY(galleryAccessible->state().disabled);
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString("Close Sidebar"));
    QVERIFY(!window->findChild<QObject *>("classicSidebarSettingsDock"));
    QVERIFY(!window->findChild<QObject *>("classicSidebarSettingsUndock"));
    QVERIFY(!window->findChild<QObject *>("classicSidebarSettingsCustomize"));
    capture(QString("classic-sidebar-settings-%1")
                .arg(keyboard ? "keyboard" : "mouse"));

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(settings->property("text").toString(),
                 QString::fromUtf8("侧边栏设置"));
    QTRY_COMPARE(close->property("text").toString(),
                 QString::fromUtf8("关闭侧边栏"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(close->property("text").toString(),
                 QString("Close Sidebar"));

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(settings->hasActiveFocus());
    openMenu();
    menu = window->findChild<QObject *>("classicSidebarSettingsMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    navigator = findItem("classicSidebarSettingsDeck-NavigatorDeck");
    QVERIFY(navigator);
    activate(navigator);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QVERIFY(window->property("classicSidebarVisible").toBool());
    QTRY_VERIFY(sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 982.);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);

    openMenu();
    menu = window->findChild<QObject *>("classicSidebarSettingsMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    navigator = findItem("classicSidebarSettingsDeck-NavigatorDeck");
    close = findItem("classicSidebarSettingsClose");
    QVERIFY(navigator && close && navigator->property("checked").toBool());
    activate(close);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(!window->property("classicSidebarVisible").toBool());
    QTRY_VERIFY(!rail->isVisible());
    QTRY_VERIFY(!sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 1280.);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);
    capture(QString("classic-sidebar-settings-close-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
  }
  void classicStatusBarSegmentLayout() {
    configure(0, 1, false, false, "en");
    const auto restoreWindow = qScopeGuard([&] {
      // The standalone status window owns activation while it is visible.
      // Its destruction does not reactivate the Writer window offscreen.
      window->requestActivate();
      QTRY_COMPARE(QGuiApplication::focusWindow(), static_cast<QWindow *>(window));
    });
    QQmlComponent component(engine);
    component.setData(
        "import QtQuick\n"
        "import QtQuick.Controls\n"
        "import \"components\"\n"
        "ApplicationWindow {\n"
        "    width: 1280\n"
        "    height: 80\n"
        "    visible: true\n"
        "    color: \"#eef0f5\"\n"
        "    LmStatusBar {\n"
        "        objectName: \"segmentedStatusBar\"\n"
        "        anchors.left: parent.left\n"
        "        anchors.right: parent.right\n"
        "        anchors.bottom: parent.bottom\n"
        "        documentAvailable: true\n"
        "        saveEnabled: true\n"
        "        pageDetail: \"Page 1 of 8\"\n"
        "        detail: \"2,480 words, 10,696 characters\"\n"
        "        pageStyleName: \"Default Page Style\"\n"
        "        languageStatus: \"English (USA);en-US\"\n"
        "        languageEnabled: true\n"
        "        selectionModeKnown: true\n"
        "        selectionMode: 0\n"
        "        selectionModeEnabled: true\n"
        "        objectSizeAvailable: true\n"
        "        objectBoundsTwips: Qt.rect(0, 0, 1440, 720)\n"
        "        measurementUnit: \"cm\"\n"
        "        viewLayoutKnown: true\n"
        "        viewLayoutMode: \"automatic\"\n"
        "        viewLayoutEnabled: true\n"
        "        zoom: 1.0\n"
        "    }\n"
        "}\n",
        QUrl::fromLocalFile(
                  QStringLiteral(LM_QML_DIR "/StatusBarSegmentHarness.qml")));
    std::unique_ptr<QObject> rootObject(component.create());
    QVERIFY2(rootObject, qPrintable(component.errorString()));
    auto *surface = qobject_cast<QQuickWindow *>(rootObject.get());
    QVERIFY(surface);
    QTRY_VERIFY(surface->isVisible());
    QTRY_VERIFY(!surface->grabWindow().isNull());

    const auto item = [&](const char *objectName) {
      return surface->findChild<QQuickItem *>(
          QString::fromLatin1(objectName));
    };
    auto *statusBar = item("segmentedStatusBar");
    auto *modified = item("statusBarModifiedStatus");
    auto *page = item("statusBarPageDetail");
    auto *detail = item("statusBarDetail");
    auto *pageStyle = item("statusBarPageStyle");
    auto *language = item("statusBarLanguage");
    auto *selection = item("statusSelectionMode");
    auto *objectSize = item("statusObjectSize");
    auto *viewLayout = item("statusViewLayout");
    QVERIFY(statusBar && modified && page && detail && pageStyle && language &&
            selection && objectSize && viewLayout);
    QVERIFY(statusBar->height() >= 28.0 && statusBar->height() <= 30.0);

    const QList<QPair<QQuickItem *, QQuickItem *>> segmentedItems{
        {modified, item("statusDividerModified")},
        {page, item("statusDividerPageDetail")},
        {detail, item("statusDividerDetail")},
        {pageStyle, item("statusDividerPageStyle")},
        {language, item("statusDividerLanguage")},
        {selection, item("statusDividerSelectionMode")},
        {objectSize, item("statusDividerObjectSize")},
        {viewLayout, item("statusDividerViewLayout")}};
    const auto sceneBounds = [&](QQuickItem *target) {
      return target->mapRectToItem(surface->contentItem(),
                                   target->boundingRect());
    };
    for (const auto &[content, divider] : segmentedItems) {
      QVERIFY(content && divider);
      QTRY_VERIFY(content->isVisible());
      QTRY_VERIFY(divider->isVisible());
      QCOMPARE(qRound(divider->width()), 1);
      QVERIFY(divider->height() >= 20.0);
      const auto contentBounds = sceneBounds(content);
      const auto dividerBounds = sceneBounds(divider);
      QVERIFY(contentBounds.right() <= dividerBounds.left() + 0.5);
    }
    QVERIFY(page->property("clip").toBool());
    QVERIFY(detail->property("clip").toBool());
    QVERIFY(pageStyle->property("clip").toBool());
    QCOMPARE(page->property("text").toString(), QString("Page 1 of 8"));
    QCOMPARE(detail->property("text").toString(),
             QString("2,480 words, 10,696 characters"));
    QCOMPARE(pageStyle->property("text").toString(),
             QString("Default Page Style"));
    auto *pageAccessible = QAccessible::queryAccessibleInterface(page);
    auto *detailAccessible = QAccessible::queryAccessibleInterface(detail);
    auto *languageAccessible =
        QAccessible::queryAccessibleInterface(language);
    QVERIFY(pageAccessible && detailAccessible && languageAccessible);
    QCOMPARE(pageAccessible->text(QAccessible::Name), QString("Page 1 of 8"));
    QCOMPARE(detailAccessible->text(QAccessible::Name),
             QString("2,480 words, 10,696 characters"));
    QCOMPARE(languageAccessible->text(QAccessible::Name),
             QString("Language: English (USA)"));
    capture("classic-status-bar-segmented-1280", false, surface);
  }
  void classicSidebarMenuToggle_data() {
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse") << false;
    QTest::newRow("keyboard") << true;
  }
  void classicSidebarMenuToggle() {
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    window->setProperty("developmentToolsVisible", false);
    if (!session->ready()) {
      const auto fixture =
          QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT"));
      session->open(fixture);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                  session->documentUrl() == fixture,
                              20000);
    }
    const auto epochBefore = session->documentEpoch();
    const bool dirtyBefore = session->dirty();
    auto cleanup = qScopeGuard([&] {
      window->setProperty("inspectorOpen", false);
      window->setProperty("classicSidebarVisible", true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *chrome = findItem("classicChrome");
    auto *sidebar = findItem("classicSidebar");
    auto *rail = findItem("classicSidebarRail");
    auto *canvas = findItem("documentCanvas");
    QVERIFY(chrome && sidebar && rail && canvas);
    sidebar->setProperty("deck", 3);
    QTRY_VERIFY(chrome->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QTRY_VERIFY(chrome->property("sidebarAvailable").toBool());

    auto openSidebarEntry = [&](QQuickItem *&entry, int &entryIndex) {
      QQuickItem *viewMenu = nullptr;
      QTRY_VERIFY((viewMenu = findItem("classic-menu-2")) &&
                  viewMenu->isVisible() && viewMenu->isEnabled());
      // This workflow changes from the development shell to the production
      // surface immediately before opening View.  Focus and activate the real
      // menubar button by keyboard so a queued RowLayout pass cannot make a
      // stale scene coordinate hit File instead.  The independent View
      // visibility workflow covers the menubar mouse path; this test keeps its
      // mouse/keyboard split on the Sidebar command row itself.
      viewMenu->forceActiveFocus();
      QTRY_VERIFY(viewMenu->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(popup);
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("View"));
      auto *menuList = findItem("classicMenuEntries");
      QTRY_VERIFY(menuList && menuList->isVisible());
      entry = nullptr;
      entryIndex = -1;
      const auto sidebarIndex = [&] {
        const auto items =
            scriptVariant(chrome->property("currentItems")).toList();
        for (int index = 0; index < items.size(); ++index)
          if (scriptVariant(items[index]).toMap().value("uno").toString() ==
              QStringLiteral(".uno:Sidebar"))
            return index;
        return -1;
      };
      QTRY_VERIFY_WITH_TIMEOUT((entryIndex = sidebarIndex()) >= 0, 2000);
      menuList->setProperty("currentIndex", entryIndex);
      QVERIFY(QMetaObject::invokeMethod(
          menuList, "positionViewAtIndex", Q_ARG(int, entryIndex),
          Q_ARG(int, 0)));
      QTRY_VERIFY((entry = menuList->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-.uno:Sidebar" &&
                  entry->isVisible());
    };
    auto activate = [&](QQuickItem *entry) {
      QVERIFY(entry);
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      if (keyboard) {
        menuList->forceActiveFocus();
        QTRY_VERIFY(menuList->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        QTRY_VERIFY(entry->isVisible());
        pressRenderedButton(entry);
      }
    };

    QQuickItem *entry = nullptr;
    int entryIndex = -1;
    openSidebarEntry(entry, entryIndex);
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sidebar"));
    QVERIFY(accessible->state().checkable && accessible->state().checked &&
            !accessible->state().disabled);
    QVERIFY(window->property("classicSidebarVisible").toBool());
    QVERIFY(rail->isVisible());
    QVERIFY(!sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 1242.);
    capture(QString("classic-view-sidebar-checked-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
    activate(entry);
    QTRY_VERIFY(!window->property("classicSidebarVisible").toBool());
    QVERIFY(!window->property("inspectorOpen").toBool());
    QTRY_VERIFY(!rail->isVisible());
    QVERIFY(!sidebar->isVisible());
    QQuickItem *viewMenu = nullptr;
    QTRY_VERIFY((viewMenu = findItem("classic-menu-2")) &&
                viewMenu->hasActiveFocus());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 1280.);
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);

    openSidebarEntry(entry, entryIndex);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().checked);
    capture(QString("classic-view-sidebar-closed-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
    activate(entry);
    QTRY_VERIFY(window->property("classicSidebarVisible").toBool());
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_VERIFY(rail->isVisible());
    QVERIFY(!sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 1242.);
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);

    openSidebarEntry(entry, entryIndex);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            accessible->state().checked);
    capture(QString("classic-view-sidebar-open-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
    QTest::keyClick(window, Qt::Key_Escape);

    // Hiding the complete child window preserves the active deck/expanded
    // state, matching SfxViewFrame child-window ownership instead of treating
    // the View command as a deck collapse action.
    window->setProperty("inspectorOpen", true);
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 982.);
    openSidebarEntry(entry, entryIndex);
    activate(entry);
    QTRY_VERIFY(!window->property("classicSidebarVisible").toBool());
    QVERIFY(window->property("inspectorOpen").toBool());
    QTRY_VERIFY(!sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 1280.);
    openSidebarEntry(entry, entryIndex);
    activate(entry);
    QTRY_VERIFY(window->property("classicSidebarVisible").toBool());
    QVERIFY(window->property("inspectorOpen").toBool());
    QTRY_VERIFY(sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 982.);
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);
  }
  // Run this live-document case after the uninitialized shell geometry cases.
  void classicSidebarDrawerIsResponsive() {
    const auto originalSize = window->size();
    const auto priorInspector = window->property("inspectorOpen");
    const auto priorSidebar = window->property("classicSidebarVisible");
    const auto priorTools = window->property("developmentToolsVisible");
    const auto priorLayout = window->property("layoutMode");
    auto *drawer = window->findChild<QObject *>("inspectorDrawer");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *canvas = findItem("documentCanvas");
    QVERIFY(drawer && document && canvas);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(drawer, "close");
      session->close(true);
      window->setProperty("inspectorOpen", priorInspector);
      window->setProperty("classicSidebarVisible", priorSidebar);
      window->setProperty("developmentToolsVisible", priorTools);
      window->setProperty("layoutMode", priorLayout);
      window->resize(originalSize);
    });
    configure(0, 0, false, false, "en");
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    window->resize(1280, 820);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("search validation.odt");
    const auto copy = temporary.path() + "/Sidebar drawer geometry.odt";
    QVERIFY(QFile::copy(fixture, copy));
    session->open(QUrl::fromLocalFile(copy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTRY_VERIFY(!drawer->property("visible").toBool());
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    QTRY_VERIFY(properties && properties->isVisible() && properties->isEnabled());
    const auto dragFromRight = [&] {
      const auto y = window->height() - 110;
      const auto x = window->width() - 3;
      QTest::mousePress(window, Qt::LeftButton, {}, QPoint(x, y));
      for (const auto distance : {30, 90, 160, 240, 340})
        QTest::mouseMove(window, QPoint(x - distance, y), 15);
      QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(x - 340, y));
    };
    QSignalSpy drawerShown(drawer, SIGNAL(visibleChanged()));
    QVERIFY(drawerShown.isValid());
    dragFromRight();
    QVERIFY(!drawer->property("visible").toBool() && drawerShown.isEmpty());
    QVERIFY(!window->property("inspectorOpen").toBool());
    QVERIFY(!session->dirty());
    capture("classic-desktop-edge-without-drawer");

    window->resize(800, 770);
    QTRY_VERIFY(properties->isVisible());
    QTRY_VERIFY(drawer->property("interactive").toBool());
    QVERIFY(!window->grabWindow().isNull());
    dragFromRight();
    QTRY_VERIFY(drawer->property("opened").toBool());
    capture("classic-narrow-sidebar-edge");

    window->resize(1280, 820);
    QTRY_VERIFY(!drawer->property("visible").toBool() && properties->isVisible());
    QTRY_VERIFY(canvas->width() > 900);
    const auto collapsedWidth = canvas->width();
    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool() && canvas->width() < collapsedWidth);
    QVERIFY(!drawer->property("visible").toBool() && !session->dirty());
    QFile result(copy), original(fixture);
    QVERIFY(result.open(QIODevice::ReadOnly) && original.open(QIODevice::ReadOnly));
    QCOMPARE(result.readAll(), original.readAll());
    capture("classic-desktop-sidebar-after-resize");
  }
  void classicNarrowSidebarMenuWorkflow_data() {
    QTest::addColumn<int>("width");
    QTest::newRow("rail") << 800;
    QTest::newRow("drawer-only") << 760;
  }
  void classicNarrowSidebarMenuWorkflow() {
    QFETCH(int, width);
    const bool useRail = width == 800;
    const auto originalSize = window->size();
    const auto priorTools = window->property("developmentToolsVisible");
    const auto priorLayout = window->property("layoutMode");
    const auto priorSidebar = window->property("classicSidebarVisible");
    auto *drawer = window->findChild<QObject *>("inspectorDrawer");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *chrome = findItem("classicChrome");
    QVERIFY(drawer && document && chrome);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-narrow-sidebar-menu-failure");
      QMetaObject::invokeMethod(drawer, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", priorTools);
      window->setProperty("layoutMode", priorLayout);
      window->setProperty("classicSidebarVisible", priorSidebar);
      window->resize(originalSize);
      // Acknowledging Close can show the lazily loaded start panel after
      // restoring the desktop width. Settle that frame before engine teardown.
      QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(), lm::DocumentSession::Ready, 5000);
      QVERIFY(!window->grabWindow().isNull());
      QCoreApplication::sendPostedEvents();
      QCoreApplication::processEvents();
      auto *incubation = engine->incubationController();
      QVERIFY(incubation);
      QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
    });
    configure(0, 1, false, false, "en");
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicSidebarVisible", true);
    window->resize(width, 770);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("search validation.odt");
    const auto copy = temporary.path() + QString("/Narrow Sidebar %1.odt").arg(width);
    QVERIFY(QFile::copy(fixture, copy));
    session->open(QUrl::fromLocalFile(copy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && chrome->property("sidebarAvailable").toBool(), 20000);
    // Earlier tests may leave a transient window as the offscreen shortcut
    // context. Start this Writer keyboard workflow with the main window active.
    window->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), static_cast<QWindow *>(window));
    document->forceActiveFocus();
    QCOMPARE(chrome->property("sidebarVisible").toBool(), useRail);

    auto *view = findItem("classic-menu-2");
    QTRY_VERIFY(view && view->isVisible() && view->isEnabled());
    pressRenderedButton(view);
    auto *list = findItem("classicMenuEntries");
    QTRY_VERIFY(list && list->isVisible());
    const auto data = scriptVariant(chrome->property("currentItems")).toList();
    int index = 0;
    for (; index < data.size(); ++index)
      if (scriptVariant(data[index]).toMap().value("uno").toString() ==
          QStringLiteral(".uno:Sidebar"))
        break;
    QVERIFY(index < data.size());
    list->setProperty("currentIndex", index);
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, index),
                                      Q_ARG(int, 0)));
    auto *entry = list->property("currentItem").value<QQuickItem *>();
    QVERIFY(entry && entry->objectName() == "classic-menu-entry-.uno:Sidebar"
            && entry->isEnabled());
    QCOMPARE(entry->property("checked").toBool(), useRail);
    capture("classic-narrow-view-sidebar-menu");
    pressRenderedButton(entry);
    if (useRail) {
      auto *rail = findItem("classicSidebarRail");
      auto *properties = findItem("classicSidebarRail-PropertyDeck");
      QVERIFY(rail && properties);
      QTRY_VERIFY(!rail->isVisible() && !drawer->property("visible").toBool());
      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(rail->isVisible() && !drawer->property("visible").toBool());
      auto *accessible = QAccessible::queryAccessibleInterface(properties);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Properties"));
      QVERIFY(!accessible->state().disabled);
      capture("classic-narrow-sidebar-rail-collapsed");
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
      QTRY_VERIFY(drawer->property("opened").toBool());
      QTest::keyClick(window, Qt::Key_F6, Qt::ControlModifier);
      QTRY_VERIFY(!drawer->property("visible").toBool() && document->hasActiveFocus());

      pressRenderedButton(properties);
      QTRY_VERIFY(drawer->property("opened").toBool());
      auto *close = findItem("classicSidebarClose");
      QTRY_VERIFY(close && close->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(!rail->isVisible() && !drawer->property("visible").toBool());
      QTRY_VERIFY(document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(rail->isVisible() && drawer->property("opened").toBool());
      capture("classic-narrow-sidebar-rail-restored");
      pressRenderedButton(close);
      QTRY_VERIFY(rail->isVisible() && !drawer->property("visible").toBool());
      QTRY_VERIFY(document->hasActiveFocus());
    } else {
      QTRY_VERIFY(drawer->property("opened").toBool() && chrome->property("sidebarVisible").toBool());
      auto *close = findItem("classicSidebarClose");
      QTRY_VERIFY(close && close->isVisible() && close->hasActiveFocus());
      auto *accessible = QAccessible::queryAccessibleInterface(close);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Close Sidebar Deck"));
      QTRY_COMPARE(QGuiApplication::focusWindow(),
                   static_cast<QWindow *>(close->window()));
      capture("classic-narrow-view-sidebar-open");
      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(!drawer->property("visible").toBool());
      QTRY_VERIFY(document->hasActiveFocus());
      QVERIFY(!chrome->property("sidebarVisible").toBool());

      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(drawer->property("opened").toBool() && close->hasActiveFocus());
      pressRenderedButton(close);
      QTRY_VERIFY(!drawer->property("visible").toBool() && document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_F5, Qt::ControlModifier);
      QTRY_VERIFY(drawer->property("opened").toBool());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!drawer->property("visible").toBool() && document->hasActiveFocus());
    }
    QVERIFY(!session->dirty());
    QFile result(copy), original(fixture);
    QVERIFY(result.open(QIODevice::ReadOnly) && original.open(QIODevice::ReadOnly));
    QCOMPARE(result.readAll(), original.readAll());
  }
  void classicViewportZoomWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Viewport zoom owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascadePopup = window->findChild<QObject *>("classicCascadeMenu");
    auto *chrome = findItem("classicChrome");
    QVERIFY(document && popup && cascadePopup && chrome);
    document->setZoom(1.0);
    document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown() &&
                                 session->viewLayoutAvailable(),
                             10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    const auto openZoomMenu = [&] {
      pressRenderedButton(findItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto viewItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int zoomIndex = -1;
      for (int i = 0; i < viewItems.size(); ++i)
        if (viewItems[i].toMap().value("uno").toString() ==
            QStringLiteral(".uno:ZoomMenu"))
          zoomIndex = i;
      QVERIFY(zoomIndex >= 0);
      list->setProperty("currentIndex", zoomIndex);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, zoomIndex), Q_ARG(int, 0)));
      list->forceActiveFocus();
      QQuickItem *zoomMenu = nullptr;
      QTRY_VERIFY((zoomMenu = list->property("currentItem")
                                 .value<QQuickItem *>()) &&
                  zoomMenu->objectName() ==
                      "classic-menu-entry-.uno:ZoomMenu" &&
                  zoomMenu->isVisible() && zoomMenu->isEnabled());
      pressRenderedButton(zoomMenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Zoom"));
    };
    openZoomMenu();
    auto *menuFooter = findItem("classicMenuFooter");
    QVERIFY(menuFooter && !menuFooter->isVisible());
    QVERIFY2(cascadePopup->property("height").toReal() < 430.0,
             "The Zoom submenu must size to its official command rows");
    QQuickItem *page = nullptr, *pageWidth = nullptr, *optimal = nullptr,
               *percent50 = nullptr, *percent75 = nullptr,
               *percent100 = nullptr, *percent150 = nullptr,
               *percent200 = nullptr, *zoomDialog = nullptr;
    QTRY_VERIFY((page = findItem("classic-menu-entry-.uno:ZoomPage")) &&
                (pageWidth = findItem("classic-menu-entry-.uno:ZoomPageWidth")) &&
                (optimal = findItem("classic-menu-entry-.uno:ZoomOptimal")) &&
                (percent50 = findItem("classic-menu-entry-.uno:Zoom50Percent")) &&
                (percent75 = findItem("classic-menu-entry-.uno:Zoom75Percent")) &&
                (percent100 = findItem("classic-menu-entry-.uno:Zoom100Percent")) &&
                (percent150 = findItem("classic-menu-entry-.uno:Zoom150Percent")) &&
                (percent200 = findItem("classic-menu-entry-.uno:Zoom200Percent")) &&
                (zoomDialog = findItem("classic-menu-entry-.uno:Zoom")));
    QVERIFY(page->isEnabled() && pageWidth->isEnabled() &&
            !optimal->isEnabled() && zoomDialog->isEnabled());
    auto *pageAccessible = QAccessible::queryAccessibleInterface(page);
    QVERIFY(pageAccessible && !pageAccessible->state().disabled);
    for (auto *entry : {percent50, percent75, percent100, percent150,
                        percent200}) {
      QVERIFY(entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().checkable &&
              !accessible->state().disabled);
    }
    QVERIFY(QAccessible::queryAccessibleInterface(percent100)->state().checked);
    QVERIFY(!QAccessible::queryAccessibleInterface(percent150)->state().checked);
    capture("classic-viewport-zoom-menu");

    // Writer's original Zoom... menu entry and mandatory percentage status
    // slot must both open the same bounded production dialog. The dialog is
    // application-local view state: Cancel cannot mutate zoom/layout/history.
    pressRenderedButton(zoomDialog);
    auto *zoomDialogPopup =
        window->findChild<QObject *>("statusZoomDialog");
    QVERIFY(zoomDialogPopup);
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    auto *dialogOptimal = findItem("statusZoomDialogOptimal");
    auto *dialogWholePage = findItem("statusZoomDialogWholePage");
    auto *dialogPageWidth = findItem("statusZoomDialogPageWidth");
    auto *dialogZoom100 = findItem("statusZoomDialog100");
    auto *dialogCustom = findItem("statusZoomDialogCustom");
    auto *dialogCustomPercent = findItem("statusZoomDialogCustomPercent");
    auto *dialogAutomatic = findItem("statusZoomDialogLayoutAutomatic");
    auto *dialogSingle = findItem("statusZoomDialogLayoutSingle");
    auto *dialogColumns = findItem("statusZoomDialogLayoutColumns");
    auto *dialogColumnsCount = findItem("statusZoomDialogColumnsCount");
    auto *dialogBookMode = findItem("statusZoomDialogBookMode");
    auto *dialogApply = findItem("statusZoomDialogApply");
    auto *dialogCancel = findItem("statusZoomDialogCancel");
    QVERIFY(dialogOptimal && dialogWholePage && dialogPageWidth &&
            dialogZoom100 && dialogCustom && dialogCustomPercent &&
            dialogAutomatic && dialogSingle && dialogColumns &&
            dialogColumnsCount && dialogBookMode && dialogApply &&
            dialogCancel);
    QVERIFY(!dialogOptimal->isEnabled() && dialogWholePage->isEnabled());
    QVERIFY(!dialogColumnsCount->isEnabled() &&
            !dialogBookMode->isEnabled());
    const auto zoomBeforeCancel = document->zoom();
    const auto layoutBeforeCancel = session->viewLayoutMode();
    pressRenderedButton(dialogPageWidth);
    pressRenderedButton(dialogSingle);
    capture("classic-zoom-dialog-cancel");
    pressRenderedButton(dialogCancel);
    QTRY_VERIFY(!zoomDialogPopup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(document->zoom(), zoomBeforeCancel);
    QCOMPARE(session->viewLayoutMode(), layoutBeforeCancel);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    openZoomMenu();
    percent150 = findItem("classic-menu-entry-.uno:Zoom150Percent");
    QVERIFY(percent150 && percent150->isEnabled());
    pressRenderedButton(percent150);
    QTRY_COMPARE(document->zoom(), 1.5);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openZoomMenu();
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    int index75 = -1;
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("uno").toString() ==
          QStringLiteral(".uno:Zoom75Percent"))
        index75 = i;
    QVERIFY(index75 >= 0);
    list->setProperty("currentIndex", index75);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(document->zoom(), 0.75);
    QTRY_VERIFY(document->hasActiveFocus());

    openZoomMenu();
    pageWidth = findItem("classic-menu-entry-.uno:ZoomPageWidth");
    QVERIFY(pageWidth && pageWidth->isEnabled());
    pressRenderedButton(pageWidth);
    const auto expectedPageWidth = std::clamp(
        (document->width() - 32.0) * 15.0 /
            session->documentSize().width(),
        0.25, 3.0);
    QTRY_VERIFY(std::abs(document->zoom() - expectedPageWidth) < 0.001);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    auto *slider = findItem("statusZoomSlider");
    auto *zoomOut = findItem("statusZoomOut");
    auto *zoomIn = findItem("statusZoomIn");
    auto *zoomValue = findItem("statusZoomValue");
    QVERIFY(slider && slider->isVisible() && zoomOut && zoomIn && zoomValue);
    QVERIFY(zoomOut->property("flatWhenIdle").toBool());
    QVERIFY(zoomIn->property("flatWhenIdle").toBool());
    QTRY_VERIFY(std::abs(slider->property("value").toDouble() -
                         document->zoom()) < 0.001);
    auto *sliderAccessible = QAccessible::queryAccessibleInterface(slider);
    auto *zoomValueAccessible = QAccessible::queryAccessibleInterface(zoomValue);
    QVERIFY(sliderAccessible);
    QVERIFY(zoomValueAccessible);
    QVERIFY(!zoomValue->property("labelClipped").toBool());
    QCOMPARE(sliderAccessible->text(QAccessible::Name), QString("Zoom"));
    QVERIFY(!zoomValueAccessible->state().disabled);
    QCOMPARE(zoomValueAccessible->text(QAccessible::Description),
             QString("Open Zoom & View Layout"));
    const auto beforeOut = document->zoom();
    pressRenderedButton(zoomOut);
    QTRY_VERIFY(document->zoom() < beforeOut);
    pressRenderedButton(zoomIn);
    QTRY_VERIFY(std::abs(document->zoom() - beforeOut) < 0.001);
    slider->forceActiveFocus();
    QTRY_VERIFY(slider->hasActiveFocus());
    const auto beforeKey = document->zoom();
    const auto beforeKeyPaintedTiles = session->paintedTiles();
    QSignalSpy zoomFrames(document, &lm::ModernDocumentView::frameChanged);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(document->zoom() > beforeKey);
    QTRY_COMPARE(zoomValue->property("text").toString(),
                 QString::number(qRound(document->zoom() * 100)) + "%");
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles() > beforeKeyPaintedTiles,
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0 &&
                                 zoomFrames.size() >= 2 &&
                                 document->visibleTileCount() > 0,
                             10000);

    // The percentage slot supports mouse/keyboard focus and a custom zoom.
    pressRenderedButton(zoomValue);
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    dialogCustom = findItem("statusZoomDialogCustom");
    dialogCustomPercent = findItem("statusZoomDialogCustomPercent");
    dialogApply = findItem("statusZoomDialogApply");
    QVERIFY(dialogCustom && dialogCustomPercent && dialogApply);
    pressRenderedButton(dialogCustom);
    dialogCustomPercent->setProperty("value", 135);
    QTRY_COMPARE(dialogCustomPercent->property("value").toInt(), 135);
    capture("classic-zoom-dialog-custom");
    pressRenderedButton(dialogApply);
    QTRY_COMPARE(document->zoom(), 1.35);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // Apply a supported layout and page-width zoom together. The layout
    // request remains guarded by its existing epoch/ticket/native receipt.
    pressRenderedButton(zoomValue);
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    dialogPageWidth = findItem("statusZoomDialogPageWidth");
    dialogSingle = findItem("statusZoomDialogLayoutSingle");
    dialogApply = findItem("statusZoomDialogApply");
    QVERIFY(dialogPageWidth && dialogSingle && dialogApply);
    pressRenderedButton(dialogPageWidth);
    pressRenderedButton(dialogSingle);
    capture("classic-zoom-dialog-page-width-single");
    pressRenderedButton(dialogApply);
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown() &&
                                 !session->viewLayoutPending() &&
                                 session->viewLayoutMode() == "single",
                             15000);
    const auto expectedSinglePageWidth = std::clamp(
        (document->width() - 32.0) * 15.0 /
            session->documentSize().width(),
        0.25, 3.0);
    QTRY_VERIFY(std::abs(document->zoom() - expectedSinglePageWidth) < 0.001);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    // The official Columns + Book mode shape maps to the already-verified
    // bounded two-page Book typed API; arbitrary column counts stay disabled.
    pressRenderedButton(zoomValue);
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    dialogColumns = findItem("statusZoomDialogLayoutColumns");
    dialogBookMode = findItem("statusZoomDialogBookMode");
    dialogApply = findItem("statusZoomDialogApply");
    QVERIFY(dialogColumns && dialogBookMode && dialogApply);
    QVERIFY(!dialogBookMode->property("checked").toBool());
    pressRenderedButton(dialogColumns);
    QTRY_VERIFY(dialogBookMode->property("checked").toBool());
    capture("classic-zoom-dialog-book");
    pressRenderedButton(dialogApply);
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown() &&
                                 !session->viewLayoutPending() &&
                                 session->viewLayoutMode() == "book",
                             15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openZoomMenu();
    percent100 = findItem("classic-menu-entry-.uno:Zoom100Percent");
    QVERIFY(percent100 && percent100->isEnabled());
    pressRenderedButton(percent100);
    QTRY_COMPARE(document->zoom(), 1.0);
    QTRY_VERIFY(std::abs(slider->property("value").toDouble() - 1.0) < 0.001);
    zoomFrames.clear();
    const auto beforeCapturePaintedTiles = session->paintedTiles();
    slider->forceActiveFocus();
    QTRY_VERIFY(slider->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(document->zoom() > 1.0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->paintedTiles() > beforeCapturePaintedTiles, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0 &&
                                 zoomFrames.size() >= 2 &&
                                 document->visibleTileCount() > 0,
                             10000);
    capture("classic-statusbar-viewport-zoom");

    session->close(true);
    const auto readonlySource =
        temporary.path() + "/Viewport zoom readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->setZoom(1.0);
    openZoomMenu();
    percent200 = findItem("classic-menu-entry-.uno:Zoom200Percent");
    QVERIFY(percent200 && percent200->isEnabled());
    pressRenderedButton(percent200);
    QTRY_COMPARE(document->zoom(), 2.0);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    zoomValue = findItem("statusZoomValue");
    QVERIFY(zoomValue && zoomValue->isEnabled());
    pressRenderedButton(zoomValue);
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    dialogZoom100 = findItem("statusZoomDialog100");
    dialogApply = findItem("statusZoomDialogApply");
    QVERIFY(dialogZoom100 && dialogApply);
    pressRenderedButton(dialogZoom100);
    pressRenderedButton(dialogApply);
    QTRY_COMPARE(document->zoom(), 1.0);
    QVERIFY(session->readOnly());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // The same production entry must remain bounded on the minimum supported
    // window, where the two official groups stack vertically.
    window->resize(390, 760);
    QTRY_COMPARE(window->width(), 390);
    QTRY_COMPARE(window->height(), 760);
    QTRY_COMPARE(qRound(window->contentItem()->width()), 390);
    QTRY_COMPARE(qRound(window->contentItem()->height()), 760);
    zoomValue = findItem("statusZoomValue");
    QVERIFY(zoomValue && zoomValue->isVisible() && zoomValue->isEnabled());
    // Desktop mouse activation is covered above. Invoke the public control
    // action here so an asynchronous offscreen native-window resize cannot
    // turn the phone geometry assertion into an out-of-window mouse event.
    QVERIFY(QMetaObject::invokeMethod(zoomValue, "click"));
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    QTRY_VERIFY(zoomDialogPopup->property("width").toReal() <=
                window->width() - 31.0);
    QTRY_VERIFY(zoomDialogPopup->property("height").toReal() <=
                window->height() - 31.0);
    capture("classic-zoom-dialog-phone", true);
    dialogCancel = findItem("statusZoomDialogCancel");
    QVERIFY(dialogCancel);
    pressRenderedButton(dialogCancel);
    QTRY_VERIFY(!zoomDialogPopup->property("visible").toBool());
    window->resize(1440, 900);
    QTRY_COMPARE(window->width(), 1440);
    QTRY_COMPARE(window->height(), 900);

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(slider)
                     ->text(QAccessible::Name),
                 QString::fromUtf8("缩放"));
    QCOMPARE(QAccessible::queryAccessibleInterface(slider)
                 ->text(QAccessible::Description),
             QString::fromUtf8("调整文档缩放"));
    auto *fitPageWidth = findItem("statusZoomPageWidth");
    QVERIFY(fitPageWidth);
    QVERIFY(fitPageWidth->property("flatWhenIdle").toBool());
    QCOMPARE(QAccessible::queryAccessibleInterface(fitPageWidth)
                 ->text(QAccessible::Name),
             QString::fromUtf8("适合页宽"));
    zoomValue = findItem("statusZoomValue");
    QVERIFY(zoomValue);
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(zoomValue)
                     ->text(QAccessible::Description),
                 QString::fromUtf8("打开“缩放与视图布局”"));
    QVERIFY(QMetaObject::invokeMethod(zoomValue, "click"));
    QTRY_VERIFY(zoomDialogPopup->property("visible").toBool());
    QTRY_COMPARE(zoomDialogPopup->property("title").toString(),
                 QString::fromUtf8("缩放与视图布局"));
    dialogPageWidth = findItem("statusZoomDialogPageWidth");
    dialogCancel = findItem("statusZoomDialogCancel");
    QVERIFY(dialogPageWidth && dialogCancel);
    QCOMPARE(dialogPageWidth->property("text").toString(),
             QString::fromUtf8("适合宽度"));
    pressRenderedButton(dialogCancel);
    QTRY_VERIFY(!zoomDialogPopup->property("visible").toBool());
  }
  void classicSameGridScrollShowsEditedPixels() {
    using Access = lm::test::SessionTestAccess;
    QVERIFY(QGuiApplication::platformName() == "offscreen");
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    session->open(QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    window->contentItem()->forceActiveFocus();
    document->setZoom(1.0);
    document->setScrollY(0);
    QTRY_VERIFY(!document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(document->visibleTilesReady(), 15000);

    const auto requests = Access::visibleTiles(*session);
    const auto first = std::find_if(requests.begin(), requests.end(), [](const auto &tile) {
      return tile.twips.topLeft() == QPoint(0, 0);
    });
    QVERIFY(first != requests.end());
    const auto workingTile = *first;
    const auto dpr = window->devicePixelRatio();
    // Inside page one, excluding the caret and the tile edges.
    const QRect logicalRegion(92, 70, 132, 75);
    const QRect tileRegion(QPoint(qRound(logicalRegion.x() * dpr),
                                  qRound(logicalRegion.y() * dpr)),
                           QSize(qRound(logicalRegion.width() * dpr),
                                 qRound(logicalRegion.height() * dpr)));
    const auto tileCrop = [&](const QImage &tile) {
      auto crop = tile.copy(tileRegion).convertToFormat(QImage::Format_RGB32);
      // Core provides device pixels without Qt's DPR metadata.
      crop.setDevicePixelRatio(dpr);
      return crop;
    };
    const auto frameCrop = [&] {
      const auto frame = window->screen()->grabWindow(window->winId()).toImage();
      const auto scene = document->mapToScene(
          document->documentToItem(workingTile.twips.topLeft()) + logicalRegion.topLeft());
      const QRect region(QPoint(qRound(scene.x() * dpr), qRound(scene.y() * dpr)),
                         tileRegion.size());
      return frame.rect().contains(region)
                 ? frame.copy(region).convertToFormat(QImage::Format_RGB32)
                 : QImage();
    };
    const auto keys = [&] {
      QStringList result;
      for (const auto &tile : Access::visibleTiles(*session))
        result.append(tile.key);
      return result;
    };
    const auto grid = keys();
    const auto originalTile = session->tile(workingTile.key);
    QVERIFY(!originalTile.isNull());
    QImage displayed;
    int frames = 0;
    QObject observer;
    connect(window, &QQuickWindow::frameSwapped, &observer, [&] {
      // The software offscreen screen reads the window's painted backing
      // store. QQuickWindow::grabWindow() could render a newer scene.
      displayed = frameCrop();
      ++frames;
    });
    window->update();
    QTRY_VERIFY(!displayed.isNull());
    QCOMPARE(displayed.devicePixelRatio(), dpr);
    const auto initial = displayed;
    QCOMPARE(initial, tileCrop(originalTile));

    // First prove normalization and verify that this scroll reuses the grid.
    const auto paintCount = session->paintRequests();
    const auto firstViewport = Access::viewportGeneration(*session);
    const auto beforeScroll = frames;
    document->setScrollY(16);
    QTRY_VERIFY(Access::viewportGeneration(*session) > firstViewport);
    QTRY_VERIFY(frames > beforeScroll && displayed == initial);
    QCOMPARE(keys(), grid);
    QCOMPARE(session->paintRequests(), paintCount);
    document->setScrollY(0);
    QTRY_VERIFY(document->visibleTilesReady());
    QCOMPARE(keys(), grid);

    QElapsedTimer timer;
    timer.start();
    QJsonArray events;
    const QString marker = "Rendered marker for scrolling and edits ";
    bool observedEdit = false;
    bool traceFrames = false;
    const auto record = [&](const QString &name) {
      const auto cached = session->tile(workingTile.key);
      const auto cache = cached.isNull() ? "missing" :
                         cached == originalTile ? "original" : "changed";
      events.append(QJsonObject{{"event", name}, {"ns", timer.nsecsElapsed()},
                                {"cache", cache},
                                {"dpr", dpr},
                                {"revision", qint64(session->revision())},
                                {"viewport", qint64(Access::viewportGeneration(*session))},
                                {"scrollY", document->scrollY()},
                                {"nativeEditObserved", observedEdit}});
    };
    const auto printTrace = qScopeGuard([&] {
      qInfo().noquote() << QJsonDocument(events).toJson(QJsonDocument::Compact);
    });
    connect(window, &QQuickWindow::frameSwapped, &observer, [&] {
      if (!traceFrames)
        return;
      if (displayed.isNull())
        record("missing-frame");
      else
        record(displayed == initial ? "old-content-frame" : "changed-frame");
    });
    connect(session, &lm::DocumentSession::tilesChanged, &observer, [&] {
      if (traceFrames)
        record("cache-updated");
    });
    connect(session, &lm::DocumentSession::textContextChanged, &observer, [&] {
      if (!observedEdit && session->surroundingText().startsWith(marker)) {
        observedEdit = true;
        record("native-edited-paragraph");
      }
    });

    traceFrames = true;
    record("paste-issued");
    session->paste(marker);
    document->setScrollY(16);
    record("scroll-issued");
    QTRY_VERIFY_WITH_TIMEOUT(observedEdit && document->visibleTilesReady(), 15000);
    QTRY_VERIFY_WITH_TIMEOUT(!displayed.isNull() && displayed != initial, 10000);
    QCOMPARE(keys(), grid);
    QCOMPARE(document->scrollY(), 16.0);
    QTRY_COMPARE(Access::visiblePageGeometryGeneration(*session),
                 Access::viewportGeneration(*session));
    const auto settledTile = session->tile(workingTile.key);
    QVERIFY(settledTile != originalTile);
    const auto expectedFrame = tileCrop(settledTile);
    QTRY_COMPARE_WITH_TIMEOUT(displayed, expectedFrame, 10000);
    traceFrames = false;
    const auto settledFrame = displayed;

    // Suspend the viewport consumer so the fresh key cannot reuse its cache.
    document->setSession(nullptr);
    auto restoreSession = qScopeGuard([&] { document->setSession(session); });
    auto fresh = workingTile;
    fresh.key.prepend("writer-canvas-oracle/");
    session->setVisibleTiles({fresh});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(fresh.key).isNull(), 10000);
    const auto oracle = session->tile(fresh.key);
    QCOMPARE(settledTile, oracle);
    QVERIFY(initial.save(evidence + "/m8-same-grid-before.png"));
    QVERIFY(settledFrame.save(evidence + "/m8-same-grid-after.png"));
    QCOMPARE(settledFrame, tileCrop(oracle));

    document->setSession(session);
    const auto pageCountBeforeReflow = session->physicalPageCount();
    const auto revisionBeforeReflow = session->revision();
    const auto viewportBeforeReflow = Access::viewportGeneration(*session);
    const auto frameBeforeReflow = displayed;
    QStringList lines;
    for (int line = 0; line < 60; ++line)
      lines.append(QString("Controlled Writer reflow line %1. 中文验证。 ").arg(line).repeated(4));
    session->paste(lines.join('\n'));
    QTRY_VERIFY_WITH_TIMEOUT(session->revision() > revisionBeforeReflow &&
                                 session->physicalPageCount() > pageCountBeforeReflow &&
                                 Access::viewportGeneration(*session) >= viewportBeforeReflow &&
                                 Access::visiblePageGeometryGeneration(*session) ==
                                     Access::viewportGeneration(*session) &&
                                 document->visibleTilesReady() &&
                                 session->pendingTileCount() == 0,
                             20000);
    QCOMPARE(keys(), grid);
    const auto reflowedTile = session->tile(workingTile.key);
    QVERIFY(!reflowedTile.isNull());
    QVERIFY(reflowedTile != settledTile);
    window->update();
    QTRY_VERIFY_WITH_TIMEOUT(!displayed.isNull() && displayed != frameBeforeReflow,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(displayed, tileCrop(reflowedTile), 10000);
    const auto reflowedFrame = displayed;
    document->setSession(nullptr);
    auto reflowOracle = workingTile;
    reflowOracle.key.prepend("writer-reflow-oracle/");
    session->setVisibleTiles({reflowOracle});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(reflowOracle.key).isNull(), 10000);
    QCOMPARE(session->tile(reflowOracle.key), reflowedTile);
    QVERIFY(reflowedFrame.save(evidence + "/m8-reflow-after.png"));

    document->setSession(session);
    session->close(true);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto readonlyPath = temporary.path() + "/render readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly multi-page.odt"), readonlyPath));
    session->open(QUrl::fromLocalFile(readonlyPath));
    document->setZoom(1.0);
    document->setScrollY(0);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly() &&
                                 document->visibleTilesReady(), 20000);
    const auto readonlyRequests = Access::visibleTiles(*session);
    const auto readonlyFirst = std::find_if(readonlyRequests.begin(),
        readonlyRequests.end(), [](const auto &tile) {
          return tile.twips.topLeft() == QPoint(0, 0);
        });
    QVERIFY(readonlyFirst != readonlyRequests.end());
    const auto readonlyTile = *readonlyFirst;
    const auto readonlyPixels = session->tile(readonlyTile.key);
    QVERIFY(!readonlyPixels.isNull());
    const auto readonlyExpected = tileCrop(readonlyPixels);
    window->update();
    QTRY_COMPARE_WITH_TIMEOUT(displayed, readonlyExpected, 10000);
    const auto readonlyRevision = session->revision();
    const auto readonlyPageCount = session->physicalPageCount();
    const auto beforeRejectedFrame = frames;
    session->paste("Rejected Writer readonly mutation");
    window->update();
    QTRY_VERIFY_WITH_TIMEOUT(frames > beforeRejectedFrame, 10000);
    QCOMPARE(session->revision(), readonlyRevision);
    QCOMPARE(session->physicalPageCount(), readonlyPageCount);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(displayed, readonlyExpected);
    const auto readonlyFrame = displayed;
    document->setSession(nullptr);
    auto readonlyOracle = readonlyTile;
    readonlyOracle.key.prepend("writer-readonly-oracle/");
    session->setVisibleTiles({readonlyOracle});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(readonlyOracle.key).isNull(), 10000);
    QCOMPARE(session->tile(readonlyOracle.key), readonlyPixels);
    QVERIFY(readonlyFrame.save(evidence + "/m8-readonly-after-rejected-edit.png"));
  }
  void classicNonFirstPageZoomFrameMatchesFreshTile() {
    using Access = lm::test::SessionTestAccess;
    QVERIFY(QGuiApplication::platformName() == "offscreen");
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    session->open(QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->physicalPageCount() >= 3,
                             20000);
    window->contentItem()->forceActiveFocus();
    QVERIFY(!document->hasActiveFocus());
    const int middlePage = (session->physicalPageCount() + 1) / 2;
    const int lastPage = session->physicalPageCount();
    const qreal dpr = window->devicePixelRatio();
    QImage previousFrame;
    QImage middlePageFrame;
    for (const auto [page, zoom, boundary] : {
             std::tuple{middlePage, 1.0, false},
             std::tuple{middlePage, 1.25, false},
             std::tuple{lastPage, 1.0, false},
             std::tuple{lastPage, 1.25, false},
             std::tuple{middlePage, 1.0, true},
             std::tuple{middlePage, 1.25, true}}) {
      document->setZoom(zoom);
      const auto pageHeight = session->documentSize().height() /
                              session->physicalPageCount();
      document->setScrollY((page - 1) * pageHeight * zoom / 15.0 +
                           (boundary ? -document->height() / 12 : 80));
      QTRY_VERIFY_WITH_TIMEOUT(document->visibleTilesReady() &&
                                   session->pendingTileCount() == 0 &&
                                   Access::visiblePageGeometryGeneration(*session) ==
                                       Access::viewportGeneration(*session) &&
                                   session->currentPhysicalPage() ==
                                       (boundary ? page - 1 : page),
                               15000);
      const auto visiblePages = Access::visiblePhysicalPages(*session);
      QVERIFY(!visiblePages.isEmpty());
      if (boundary) {
        QVERIFY(visiblePages.size() >= 2);
        QCOMPARE(visiblePages.first().toMap().value("number").toInt(), page - 1);
        QCOMPARE(visiblePages.last().toMap().value("number").toInt(), page);
      }
      const auto extent = boundary
          ? visiblePages.last().toMap().value("bounds").toRectF()
          : session->currentPhysicalPageExtent();
      QVERIFY(extent.isValid());
      const QSize cropSize(qRound(48 * dpr), qRound(48 * dpr));
      const QRect tileCropRect(QPoint(qRound(64 * dpr), qRound(64 * dpr)), cropSize);
      const auto tiles = Access::visibleTiles(*session);
      const auto selected = std::find_if(tiles.begin(), tiles.end(), [&](const auto &tile) {
        const auto local = document->documentToItem(tile.twips.topLeft()) +
                           QPointF(64, 64);
        const auto image = session->tile(tile.key);
        if (!extent.contains(tile.twips.center()) || local.x() < 16 ||
            local.x() + 48 >= document->width() || local.y() < 16 ||
            local.y() + 48 >= document->height() ||
            !image.rect().contains(tileCropRect))
          return false;
        const auto crop = image.copy(tileCropRect).convertToFormat(QImage::Format_RGB32);
        for (int y = 0; y < crop.height(); ++y)
          for (int x = 0; x < crop.width(); ++x)
            if (qGray(crop.pixel(x, y)) < 230)
              return true;
        return false;
      });
      QVERIFY(selected != tiles.end());
      const auto tile = *selected;
      const auto cached = session->tile(tile.key);
      QVERIFY(!cached.isNull());
      const auto local = document->documentToItem(tile.twips.topLeft()) +
                         QPointF(64, 64);
      const auto scene = document->mapToScene(local);
      const QRect frameCropRect(QPoint(qRound(scene.x() * dpr),
                                      qRound(scene.y() * dpr)), cropSize);
      QImage displayed;
      QMetaObject::Connection frameConnection = connect(window, &QQuickWindow::frameSwapped,
          document, [&] {
            const auto frame = window->screen()->grabWindow(window->winId()).toImage();
            displayed = frame.rect().contains(frameCropRect)
                ? frame.copy(frameCropRect).convertToFormat(QImage::Format_RGB32)
                : QImage();
          });
      window->update();
      QTRY_VERIFY_WITH_TIMEOUT(!displayed.isNull(), 10000);
      auto expected = cached.copy(tileCropRect).convertToFormat(QImage::Format_RGB32);
      expected.setDevicePixelRatio(dpr);
      if (!previousFrame.isNull())
        QVERIFY(expected != previousFrame);
      QCOMPARE(displayed, expected);
      previousFrame = displayed;
      if (page == middlePage && zoom == 1.0 && !boundary)
        middlePageFrame = displayed;
      disconnect(frameConnection);

      document->setSession(nullptr);
      auto fresh = tile;
      fresh.key.prepend("m8-page-zoom-oracle/");
      session->setVisibleTiles({fresh});
      QTRY_VERIFY_WITH_TIMEOUT(!session->tile(fresh.key).isNull(), 10000);
      QCOMPARE(session->tile(fresh.key), cached);
      document->setSession(session);
      QVERIFY(displayed.save(evidence + QString("/m8-page-%1-zoom-%2%3.png")
                                      .arg(page).arg(qRound(zoom * 100))
                                      .arg(boundary ? "-boundary" : "")));
    }

    QTRY_VERIFY_WITH_TIMEOUT(session->pageNavigationAvailable(), 10000);
    QVERIFY(session->goToPage(middlePage, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageNavigationPending(), 15000);
    QVERIFY2(session->pageNavigationError().isEmpty(),
             qPrintable(session->pageNavigationError()));
    const auto originalPageCount = session->physicalPageCount();
    const auto originalRevision = session->revision();
    QStringList lines;
    for (int line = 0; line < 60; ++line)
      lines.append(QString("Controlled Writer page shift %1. 中文验证。 ").arg(line).repeated(4));
    session->paste(lines.join('\n'));
    QTRY_VERIFY_WITH_TIMEOUT(session->revision() > originalRevision &&
                                 session->physicalPageCount() > originalPageCount,
                             20000);
    document->setZoom(1.0);
    const auto pageHeight = session->documentSize().height() /
                            session->physicalPageCount();
    document->setScrollY((middlePage - 1) * pageHeight / 15.0 + 80);
    QTRY_VERIFY_WITH_TIMEOUT(document->visibleTilesReady() &&
                                 session->pendingTileCount() == 0 &&
                                 session->currentPhysicalPage() == middlePage &&
                                 Access::visiblePageGeometryGeneration(*session) ==
                                     Access::viewportGeneration(*session),
                             15000);
    const auto extent = session->currentPhysicalPageExtent();
    QVERIFY(extent.isValid());
    const QSize cropSize(qRound(48 * dpr), qRound(48 * dpr));
    const QRect tileCropRect(QPoint(qRound(64 * dpr), qRound(64 * dpr)), cropSize);
    const auto tiles = Access::visibleTiles(*session);
    const auto selected = std::find_if(tiles.begin(), tiles.end(), [&](const auto &tile) {
      const auto local = document->documentToItem(tile.twips.topLeft()) + QPointF(64, 64);
      const auto scene = document->mapToScene(local);
      const auto image = session->tile(tile.key);
      if (!extent.contains(tile.twips.center()) || local.x() < 16 ||
          local.x() + 48 >= document->width() || local.y() < 16 ||
          local.y() + 48 >= document->height() || scene.x() < 0 || scene.y() < 0 ||
          scene.x() + 48 >= window->width() || scene.y() + 48 >= window->height() ||
          !image.rect().contains(tileCropRect))
        return false;
      const auto crop = image.copy(tileCropRect).convertToFormat(QImage::Format_RGB32);
      for (int y = 0; y < crop.height(); ++y)
        for (int x = 0; x < crop.width(); ++x)
          if (qGray(crop.pixel(x, y)) < 230)
            return true;
      return false;
    });
    QVERIFY(selected != tiles.end());
    const auto tile = *selected;
    const auto cached = session->tile(tile.key);
    const auto scene = document->mapToScene(
        document->documentToItem(tile.twips.topLeft()) + QPointF(64, 64));
    const QRect frameCropRect(QPoint(qRound(scene.x() * dpr), qRound(scene.y() * dpr)),
                              cropSize);
    QImage displayed;
    const auto frameConnection = connect(window, &QQuickWindow::frameSwapped,
        document, [&] {
          const auto frame = window->screen()->grabWindow(window->winId()).toImage();
          displayed = frame.rect().contains(frameCropRect)
              ? frame.copy(frameCropRect).convertToFormat(QImage::Format_RGB32)
              : QImage();
        });
    window->update();
    QTRY_VERIFY_WITH_TIMEOUT(!displayed.isNull(), 10000);
    auto expected = cached.copy(tileCropRect).convertToFormat(QImage::Format_RGB32);
    expected.setDevicePixelRatio(dpr);
    QVERIFY(expected != middlePageFrame);
    QCOMPARE(displayed, expected);
    disconnect(frameConnection);
    document->setSession(nullptr);
    auto fresh = tile;
    fresh.key.prepend("m8-page-reflow-oracle/");
    session->setVisibleTiles({fresh});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(fresh.key).isNull(), 10000);
    QCOMPARE(session->tile(fresh.key), cached);
    QVERIFY(displayed.save(evidence + "/m8-page-4-after-reflow.png"));
  }
  void classicHelperRecoveryFrameMatchesFreshTile() {
#ifndef Q_OS_UNIX
    QSKIP("Helper process fault injection requires Unix signals");
#else
    using Access = lm::test::SessionTestAccess;
    QVERIFY(QGuiApplication::platformName() == "offscreen");
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto firstPath = temporary.path() + "/m8-before-restart.odt";
    const auto secondPath = temporary.path() + "/m8-after-restart.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("多页 validation.odt"), firstPath));
    QVERIFY(QFile::copy(fixtureDir.filePath("helper recovery rendering.odt"),
                        secondPath));
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    session->open(QUrl::fromLocalFile(firstPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->setZoom(1.0);
    document->setScrollY(0);
    window->contentItem()->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(document->visibleTilesReady(), 15000);

    const auto initialTiles = Access::visibleTiles(*session);
    const auto first = std::find_if(initialTiles.begin(), initialTiles.end(),
                                    [](const auto &tile) {
                                      return tile.twips.topLeft() == QPoint(0, 0);
                                    });
    QVERIFY(first != initialTiles.end());
    const auto initialRequest = *first;
    const auto dpr = window->devicePixelRatio();
    const QRect logicalRegion(92, 70, 132, 75);
    const QRect tileRegion(QPoint(qRound(logicalRegion.x() * dpr),
                                  qRound(logicalRegion.y() * dpr)),
                           QSize(qRound(logicalRegion.width() * dpr),
                                 qRound(logicalRegion.height() * dpr)));
    const auto tileCrop = [&](const QImage &tile) {
      auto crop = tile.copy(tileRegion).convertToFormat(QImage::Format_RGB32);
      crop.setDevicePixelRatio(dpr);
      return crop;
    };
    const auto frameCrop = [&] {
      const auto frame = window->screen()->grabWindow(window->winId()).toImage();
      const auto scene = document->mapToScene(
          document->documentToItem(initialRequest.twips.topLeft()) +
          logicalRegion.topLeft());
      const QRect region(QPoint(qRound(scene.x() * dpr), qRound(scene.y() * dpr)),
                         tileRegion.size());
      return frame.rect().contains(region)
                 ? frame.copy(region).convertToFormat(QImage::Format_RGB32)
                 : QImage();
    };
    const auto firstTile = session->tile(initialRequest.key);
    QVERIFY(!firstTile.isNull());
    QImage displayed;
    quint64 recoveredEpoch = 0;
    QList<QImage> recoveredFrames;
    QObject observer;
    connect(window, &QQuickWindow::frameSwapped, &observer, [&] {
      displayed = frameCrop();
      if (recoveredEpoch && session->ready() &&
          session->documentEpoch() == recoveredEpoch)
        recoveredFrames.append(displayed);
    });
    window->update();
    QTRY_VERIFY_WITH_TIMEOUT(!displayed.isNull(), 10000);
    QCOMPARE(displayed, tileCrop(firstTile));
    const auto oldFrame = displayed;
    const auto oldEpoch = session->documentEpoch();

    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0);
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    bool stopped = true;
    auto releaseHelper = qScopeGuard([&] {
      if (stopped)
        ::kill(pid_t(pid), SIGKILL);
    });
    Access::invalidate(*session, "EMPTY");
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() > 0, 10000);
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    stopped = false;
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->pendingTileCount() == 0, 10000);
    session->open(QUrl::fromLocalFile(secondPath));
    recoveredEpoch = session->documentEpoch();
    QVERIFY(recoveredEpoch != oldEpoch);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() >= recoveredEpoch);
    recoveredEpoch = session->documentEpoch();
    QTRY_VERIFY_WITH_TIMEOUT(document->visibleTilesReady(), 15000);

    const auto newTiles = Access::visibleTiles(*session);
    const auto second = std::find_if(newTiles.begin(), newTiles.end(),
                                     [](const auto &tile) {
                                       return tile.twips.topLeft() == QPoint(0, 0);
                                     });
    QVERIFY(second != newTiles.end());
    QCOMPARE(second->twips, initialRequest.twips);
    QCOMPARE(second->pixels, initialRequest.pixels);
    const auto recoveredTile = session->tile(second->key);
    QVERIFY(!recoveredTile.isNull());
    const auto expectedFrame = tileCrop(recoveredTile);
    QVERIFY(expectedFrame != oldFrame);
    window->update();
    QTRY_VERIFY_WITH_TIMEOUT(!recoveredFrames.isEmpty(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(displayed, expectedFrame, 10000);
    for (const auto &frame : recoveredFrames) {
      QVERIFY2(!frame.isNull(), "Ready new epoch published an empty frame");
      QVERIFY2(frame != oldFrame, "Old document pixels reached a ready new epoch");
    }
    const auto settledFrame = displayed;

    document->setSession(nullptr);
    auto restoreSession = qScopeGuard([&] { document->setSession(session); });
    auto fresh = *second;
    fresh.key.prepend("m8-recovered-frame-oracle/");
    session->setVisibleTiles({fresh});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(fresh.key).isNull(), 10000);
    QCOMPARE(recoveredTile, session->tile(fresh.key));
    QCOMPARE(settledFrame, tileCrop(session->tile(fresh.key)));
    QVERIFY(oldFrame.save(evidence + "/m8-helper-before.png"));
    QVERIFY(settledFrame.save(evidence + "/m8-helper-after.png"));
#endif
  }
  void classicVisiblePageStatusFollowsViewport() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicStatusBarVisible", true);
    window->setProperty("classicHorizontalRulerVisible", true);
    window->setProperty("classicVerticalRulerVisible", true);
    window->setProperty("classicHorizontalScrollbarVisible", true);
    window->setProperty("classicVerticalScrollbarVisible", true);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      window->setProperty("classicVerticalRulerVisible", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(
        QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->physicalPageCount() > 1 &&
                                 !session->verticalRulerGeometry().isEmpty(),
                             20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *scrollbar = findItem("classicDocumentVerticalScrollbar");
    auto *pageStatus = findItem("statusBarPageDetail");
    QVERIFY(document && scrollbar && pageStatus && pageStatus->isVisible());
    document->setZoom(1.0);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus() && scrollbar->isVisible());
    document->setScrollY(0);
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_VERIFY(scrollbar->property("size").toDouble() < 1.0);

    const auto documentCenter = document->mapToScene(
        QPointF(document->width() / 2, document->height() / 2));
    QWheelEvent wheel(documentCenter,
                      window->mapToGlobal(documentCenter.toPoint()), {},
                      QPoint(0, -7200), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QGuiApplication::sendEvent(window, &wheel);
    QTRY_VERIFY(document->scrollY() > 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        lm::test::SessionTestAccess::viewportGeneration(*session) > 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(
        lm::test::SessionTestAccess::visiblePageGeometryGeneration(*session),
        lm::test::SessionTestAccess::viewportGeneration(*session), 10000);
    QTRY_VERIFY(session->currentPhysicalPage() > 1);
    const auto scrolledRuler = session->verticalRulerGeometry();
    QVERIFY(scrolledRuler.value("authoritative").toBool());
    const auto scrolledPage = session->currentPhysicalPageExtent();
    const auto visiblePages =
        lm::test::SessionTestAccess::visiblePhysicalPages(*session);
    QVERIFY(!visiblePages.isEmpty());
    const auto printBounds =
        visiblePages.first().toMap().value("printBounds").toRectF();
    QVERIFY(scrolledPage.contains(printBounds));
    constexpr double twipsPerMm100 = 1440.0 / 2540.0;
    const auto twips = [&](const char *key) {
      return scrolledRuler.value(key).toLongLong() * twipsPerMm100;
    };
    QVERIFY(qAbs(twips("pageOffsetMm100") - scrolledPage.top()) <= 1.0);
    QVERIFY(qAbs(twips("pageHeightMm100") - scrolledPage.height()) <= 1.0);
    QVERIFY(qAbs(twips("topOffsetMm100") -
                 (printBounds.top() - scrolledPage.top())) <= 1.0);
    QVERIFY(qAbs(twips("margin2Mm100") - printBounds.height()) <= 1.0);
    QCOMPARE(scrolledRuler.value("margin1Mm100").toLongLong(), 0);
    const auto expectedPageStatus =
        QStringLiteral("Page %1 of %2")
            .arg(session->currentPhysicalPage())
            .arg(session->physicalPageCount());
    QTRY_COMPARE(pageStatus->property("text").toString(),
                 expectedPageStatus);
    QTRY_COMPARE(pageStatus->property("text").toString(),
                 session->pageStatus());
    auto *pageStatusAccessible =
        QAccessible::queryAccessibleInterface(pageStatus);
    QVERIFY(pageStatusAccessible);
    QTRY_COMPARE(pageStatusAccessible->text(QAccessible::Name),
                 session->pageStatus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-visible-page-status-scrolled");

    document->setScrollY(0);
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_COMPARE(pageStatus->property("text").toString(),
                 session->pageStatus());
  }
  void classicViewVisibilityWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicStatusBarVisible", true);
    window->setProperty("classicHorizontalRulerVisible", true);
    window->setProperty("classicVerticalRulerVisible", false);
    window->setProperty("classicHorizontalScrollbarVisible", true);
    window->setProperty("classicVerticalScrollbarVisible", true);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/View controls owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto priorSidebar = window->property("classicSidebarVisible");
    window->setProperty("classicSidebarVisible", true);
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      window->setProperty("classicStatusBarVisible", true);
      window->setProperty("classicHorizontalRulerVisible", true);
      window->setProperty("classicVerticalRulerVisible", false);
      window->setProperty("classicHorizontalScrollbarVisible", true);
      window->setProperty("classicVerticalScrollbarVisible", true);
      window->setProperty("classicSidebarVisible", priorSidebar);
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    auto *statusBar = findItem("statusBar");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *verticalRuler = findItem("classicVerticalRuler");
    auto *horizontalScrollbar =
        findItem("classicDocumentHorizontalScrollbar");
    auto *verticalScrollbar = findItem("classicDocumentVerticalScrollbar");
    auto *canvas = findItem("documentCanvas");
    QVERIFY(document && popup && chrome && statusBar && cascade && ruler &&
            verticalRuler && canvas && horizontalScrollbar && verticalScrollbar);
    document->setZoom(1.0);
    document->forceActiveFocus();
    QTRY_VERIFY(statusBar->isVisible() && ruler->isVisible() &&
                !horizontalScrollbar->isVisible() &&
                verticalScrollbar->isVisible());
    QVERIFY(!verticalRuler->isVisible());
    auto *horizontalAccessible =
        QAccessible::queryAccessibleInterface(horizontalScrollbar);
    auto *verticalAccessible =
        QAccessible::queryAccessibleInterface(verticalScrollbar);
    QVERIFY(horizontalAccessible && verticalAccessible);
    QCOMPARE(horizontalAccessible->text(QAccessible::Name),
             QString("Horizontal Scroll Bar"));
    QCOMPARE(verticalAccessible->text(QAccessible::Name),
             QString("Vertical Scroll Bar"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    const auto initialCanvasHeight = canvas->height();
    const auto initialDocumentHeight = document->height();
    const auto initialDocumentX = document->x();
    capture("classic-view-controls-default");

    auto selectCurrentEntry = [&](const QString &uno, QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == uno)
          index = i;
      QVERIFY2(index >= 0, qPrintable("missing Classic menu entry " + uno));
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + uno &&
                  entry->isVisible());
    };
    auto openViewEntry = [&](const QString &uno, QQuickItem *&entry) {
      pressRenderedButton(findItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("opened").toBool());
      selectCurrentEntry(uno, entry);
    };
    auto openRulerEntry = [&](const QString &uno, QQuickItem *&entry) {
      QQuickItem *submenu = nullptr;
      openViewEntry(QStringLiteral(".uno:RulerMenu"), submenu);
      QVERIFY(submenu && submenu->isEnabled());
      pressRenderedButton(submenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Rulers"));
      QTRY_VERIFY(cascade->property("opened").toBool());
      selectCurrentEntry(uno, entry);
    };
    auto openScrollbarEntry = [&](const QString &uno, QQuickItem *&entry) {
      QQuickItem *submenu = nullptr;
      openViewEntry(QStringLiteral(".uno:ScrollBarMenu"), submenu);
      QVERIFY(submenu && submenu->isEnabled());
      pressRenderedButton(submenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Scrollbars"));
      QTRY_VERIFY(cascade->property("opened").toBool());
      selectCurrentEntry(uno, entry);
    };
    auto verifyViewEntry = [&](QQuickItem *entry, const QString &name,
                               bool checked) {
      QVERIFY(entry && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), name);
      QVERIFY(accessible->state().checkable);
      QCOMPARE(accessible->state().checked, checked);
      QVERIFY(!accessible->state().disabled);
    };

    QQuickItem *statusEntry = nullptr;
    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), true);
    capture("classic-view-statusbar-menu");
    pressRenderedButton(statusEntry);
    QTRY_VERIFY(!statusBar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(canvas->height() > initialCanvasHeight);
    const auto statusHiddenDocumentHeight = document->height();

    QQuickItem *rulerEntry = nullptr;
    QQuickItem *verticalRulerEntry = nullptr;
    QTRY_VERIFY(!session->verticalRulerGeometry().isEmpty());
    const auto initialZoom = document->zoom();
    openRulerEntry(QStringLiteral(".uno:VRuler"), verticalRulerEntry);
    verifyViewEntry(verticalRulerEntry, QString("Vertical Ruler"), false);
    pressRenderedButton(verticalRulerEntry);
    QTRY_VERIFY(verticalRuler->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->x(), initialDocumentX + verticalRuler->width());
    QVERIFY(verticalRuler->property("available").toBool());
    auto *accessibleRuler = QAccessible::queryAccessibleInterface(verticalRuler);
    QVERIFY(accessibleRuler);
    QCOMPARE(accessibleRuler->text(QAccessible::Name), QString("Vertical ruler"));
    QCOMPARE(document->zoom(), initialZoom);
    capture("classic-view-vertical-ruler-on");

    openRulerEntry(QStringLiteral(".uno:Ruler"), rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), true);
    capture("classic-view-rulers-menu");
    pressRenderedButton(rulerEntry);
    QTRY_VERIFY(!ruler->isVisible() && !verticalRuler->isVisible());
    QTRY_COMPARE(document->x(), initialDocumentX);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(document->height() > statusHiddenDocumentHeight);
    capture("classic-view-controls-hidden");
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), false);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(statusBar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());

    openRulerEntry(QStringLiteral(".uno:Ruler"), rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), false);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(ruler->isVisible() && verticalRuler->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(std::abs(canvas->height() - initialCanvasHeight) < 0.5);
    QTRY_VERIFY(std::abs(document->height() - initialDocumentHeight) < 0.5);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    document->setZoom(2.0);
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    QTRY_VERIFY(horizontalScrollbar->property("size").toDouble() < 1.0);
    QTRY_VERIFY(verticalScrollbar->property("size").toDouble() < 1.0);
    document->setScrollX(0);
    document->setScrollY(0);
    const auto horizontalThumb = horizontalScrollbar->mapToScene(
        QPointF(horizontalScrollbar->width() *
                    horizontalScrollbar->property("size").toDouble() / 2,
                horizontalScrollbar->height() / 2));
    QTest::mousePress(window, Qt::LeftButton, {},
                      horizontalThumb.toPoint());
    QTest::mouseMove(window,
                     (horizontalThumb + QPointF(80, 0)).toPoint());
    QTest::mouseRelease(window, Qt::LeftButton, {},
                        (horizontalThumb + QPointF(80, 0)).toPoint());
    QTRY_VERIFY(document->scrollX() > 0);
    const auto verticalThumb = verticalScrollbar->mapToScene(
        QPointF(verticalScrollbar->width() / 2,
                verticalScrollbar->height() *
                    verticalScrollbar->property("size").toDouble() / 2));
    QTest::mousePress(window, Qt::LeftButton, {}, verticalThumb.toPoint());
    QTest::mouseMove(window,
                     (verticalThumb + QPointF(0, 80)).toPoint());
    QTest::mouseRelease(window, Qt::LeftButton, {},
                        (verticalThumb + QPointF(0, 80)).toPoint());
    QTRY_VERIFY(document->scrollY() > 0);
    QTRY_VERIFY(horizontalScrollbar->property("position").toDouble() > 0.0);
    QTRY_VERIFY(verticalScrollbar->property("position").toDouble() > 0.0);
    capture("classic-view-scrollbars-scrolled");

    const auto bothScrollbarDocumentHeight = document->height();
    const auto bothScrollbarDocumentWidth = document->width();
    QQuickItem *horizontalEntry = nullptr;
    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), true);
    capture("classic-view-horizontal-scrollbar-menu");
    pressRenderedButton(horizontalEntry);
    QTRY_VERIFY(!horizontalScrollbar->isVisible());
    QTRY_VERIFY(verticalScrollbar->isVisible());
    QTRY_VERIFY(document->height() > bothScrollbarDocumentHeight);
    QTRY_VERIFY(document->hasActiveFocus());

    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), false);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(std::abs(document->height() - bothScrollbarDocumentHeight) <
                0.5);

    QQuickItem *verticalEntry = nullptr;
    openScrollbarEntry(QStringLiteral(".uno:VScroll"), verticalEntry);
    verifyViewEntry(verticalEntry, QString("Vertical Scroll Bar"), true);
    pressRenderedButton(verticalEntry);
    QTRY_VERIFY(!verticalScrollbar->isVisible());
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    QTRY_VERIFY(document->width() > bothScrollbarDocumentWidth);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openScrollbarEntry(QStringLiteral(".uno:VScroll"), verticalEntry);
    verifyViewEntry(verticalEntry, QString("Vertical Scroll Bar"), false);
    pressRenderedButton(verticalEntry);
    QTRY_VERIFY(verticalScrollbar->isVisible());
    QTRY_VERIFY(std::abs(document->width() - bothScrollbarDocumentWidth) <
                0.5);
    document->setZoom(1.0);

    // At 800 px the fixed Writer reference retains its horizontal ruler
    // and both scrollbars. The optional vertical ruler has its own boundary.
    window->resize(800, 770);
    QTRY_VERIFY(!window->property("classicDesktopSurface").toBool());
    QTRY_VERIFY(!verticalRuler->isVisible());
    QTRY_VERIFY(ruler->isVisible() && ruler->property("stateAvailable").toBool());
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    QTRY_VERIFY(verticalScrollbar->isVisible());
    QTRY_COMPARE(document->width(), verticalScrollbar->x());
    auto *inspector = window->findChild<QObject *>("inspectorDrawer");
    auto *narrowRail = findItem("classicSidebarRail");
    QVERIFY(inspector && narrowRail);
    QTRY_VERIFY(narrowRail->isVisible());
    QTRY_COMPARE(canvas->width() - verticalScrollbar->x() - verticalScrollbar->width(),
                 0.0);
    QTRY_COMPARE(window->width() - narrowRail->mapToScene(QPointF()).x() -
                     narrowRail->width(),
                 inspector->property("dragMargin").toReal());
    QTRY_COMPARE(ruler->width(), document->width());
    QTRY_COMPARE(ruler->mapToScene(QPointF()).x(),
                 document->mapToScene(QPointF()).x());
    const auto narrowDocumentTop = document->mapToScene(QPointF()).y();
    const auto narrowRulerHeight = ruler->height();
    capture("classic-view-narrow-horizontal-ruler");
    openRulerEntry(QStringLiteral(".uno:Ruler"), rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), true);
    pressRenderedButton(rulerEntry);
    QTRY_VERIFY(!ruler->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->mapToScene(QPointF()).y(),
                 narrowDocumentTop - narrowRulerHeight);
    capture("classic-view-narrow-horizontal-ruler-hidden");
    openRulerEntry(QStringLiteral(".uno:Ruler"), rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), false);
    list = findItem("classicMenuEntries");
    QVERIFY(list && list->window());
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(list->window(), Qt::Key_Return);
    QTRY_VERIFY(ruler->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->mapToScene(QPointF()).y(), narrowDocumentTop);
    QCOMPARE(document->zoom(), 1.0);

    document->setScrollX(0);
    QTRY_COMPARE(horizontalScrollbar->property("position").toDouble(), 0.0);
    const auto narrowPageX = ruler->property("pageX").toDouble();
    const auto narrowScrollThumb = horizontalScrollbar->mapToScene(
        QPointF(horizontalScrollbar->width() *
                    horizontalScrollbar->property("size").toDouble() / 2,
                horizontalScrollbar->height() / 2));
    QTest::mousePress(window, Qt::LeftButton, {}, narrowScrollThumb.toPoint());
    QTest::mouseMove(window, (narrowScrollThumb + QPointF(70, 0)).toPoint());
    QTest::mouseRelease(window, Qt::LeftButton, {},
                        (narrowScrollThumb + QPointF(70, 0)).toPoint());
    QTRY_VERIFY(document->scrollX() > 0);
    QTRY_VERIFY(ruler->property("pageX").toDouble() < narrowPageX);
    capture("classic-view-narrow-horizontal-scroll");

    const auto narrowViewportHeight = document->height();
    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), true);
    pressRenderedButton(horizontalEntry);
    QTRY_VERIFY(!horizontalScrollbar->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->height(), narrowViewportHeight + horizontalScrollbar->height());
    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), false);
    list = findItem("classicMenuEntries");
    QVERIFY(list && list->window());
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(list->window(), Qt::Key_Return);
    QTRY_VERIFY(horizontalScrollbar->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->height(), narrowViewportHeight);
    QTRY_VERIFY(verticalScrollbar->isVisible());

    document->setScrollY(0);
    QTRY_COMPARE(verticalScrollbar->property("position").toDouble(), 0.0);
    QTRY_VERIFY(verticalScrollbar->property("size").toDouble() < 1.0);
    const auto narrowVerticalThumb = verticalScrollbar->mapToScene(
        QPointF(verticalScrollbar->width() / 2,
                verticalScrollbar->height() *
                    verticalScrollbar->property("size").toDouble() / 2));
    QTest::mousePress(window, Qt::LeftButton, {}, narrowVerticalThumb.toPoint());
    QTest::mouseMove(window, (narrowVerticalThumb + QPointF(0, 100)).toPoint());
    QTest::mouseRelease(window, Qt::LeftButton, {},
                        (narrowVerticalThumb + QPointF(0, 100)).toPoint());
    QTRY_VERIFY(document->scrollY() > 0);
    capture("classic-view-narrow-vertical-scroll");

    const auto narrowViewportWidth = document->width();
    openScrollbarEntry(QStringLiteral(".uno:VScroll"), verticalEntry);
    verifyViewEntry(verticalEntry, QString("Vertical Scroll Bar"), true);
    pressRenderedButton(verticalEntry);
    QTRY_VERIFY(!verticalScrollbar->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->width(), canvas->width());
    QTRY_COMPARE(ruler->width(), document->width());
    openScrollbarEntry(QStringLiteral(".uno:VScroll"), verticalEntry);
    verifyViewEntry(verticalEntry, QString("Vertical Scroll Bar"), false);
    pressRenderedButton(verticalEntry);
    QTRY_VERIFY(verticalScrollbar->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->width(), narrowViewportWidth);
    QTRY_COMPARE(ruler->width(), document->width());
    QCOMPARE(document->zoom(), 1.0);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QQuickItem *scrollbarSubmenu = nullptr;
    openViewEntry(QStringLiteral(".uno:ScrollBarMenu"), scrollbarSubmenu);
    QVERIFY(scrollbarSubmenu && scrollbarSubmenu->isEnabled());
    const auto scrollbarsPoint = scrollbarSubmenu->mapToScene(
        QPointF(scrollbarSubmenu->width() / 2, scrollbarSubmenu->height() / 2));
    QTest::mouseMove(window, scrollbarsPoint.toPoint());
    pressRenderedButton(scrollbarSubmenu);
    QTRY_VERIFY(cascade->property("opened").toBool());
    QSignalSpy cascadeVisibility(cascade, SIGNAL(visibleChanged()));
    QVERIFY(cascadeVisibility.isValid());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    auto *hoverTimer = window->findChild<QObject *>("classicDesktopSubmenuHoverTimer");
    QVERIFY(hoverTimer);
    // The old popup could re-open on the next hover timer after closing.
    QTest::qWait(2 * hoverTimer->property("interval").toInt());
    QCOMPARE(cascadeVisibility.size(), 1);
    QVERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(scrollbarSubmenu->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    window->resize(799, 770);
    QTRY_VERIFY(!ruler->isVisible() && !horizontalScrollbar->isVisible() &&
                !verticalScrollbar->isVisible());
    window->resize(1440, 900);
    QTRY_VERIFY(ruler->isVisible() && verticalRuler->isVisible());

    session->open(QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->physicalPageCount() > 1 &&
                                 !session->verticalRulerGeometry().isEmpty(),
                             20000);
    document->setScrollY(0);
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    const auto initialPageOffset =
        session->verticalRulerGeometry().value("pageOffsetMm100").toInt();
    const auto lastPage = session->physicalPageCount();
    const auto rulerMatchesPageExtent = [&] {
      const auto geometry = session->verticalRulerGeometry();
      const auto page = session->currentPhysicalPageExtent();
      constexpr double twipsPerMm100 = 1440.0 / 2540.0;
      return !page.isEmpty() &&
          std::abs(geometry.value("pageOffsetMm100").toInt() * twipsPerMm100 -
                   page.top()) < 1.0 &&
          std::abs(geometry.value("pageHeightMm100").toInt() * twipsPerMm100 -
                   page.height()) < 1.0;
    };
    QTRY_VERIFY(session->pageNavigationAvailable());
    QTRY_VERIFY(rulerMatchesPageExtent());
    QVERIFY(session->goToPage(lastPage, session->documentEpoch()));
    QTRY_COMPARE(session->currentPhysicalPage(), lastPage);
    QTRY_VERIFY(rulerMatchesPageExtent());
    QVERIFY(session->verticalRulerGeometry().value("pageOffsetMm100").toInt() >
            initialPageOffset);
    capture("classic-view-vertical-ruler-last-page");
    openRulerEntry(QStringLiteral(".uno:VRuler"), verticalRulerEntry);
    verifyViewEntry(verticalRulerEntry, QString("Vertical Ruler"), true);
    list = findItem("classicMenuEntries");
    QVERIFY(list && list->window());
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(list->window(), Qt::Key_Return);
    QTRY_VERIFY(!verticalRuler->isVisible() && document->hasActiveFocus());
    QTRY_COMPARE(document->x(), initialDocumentX);

    session->close(true);
    QVERIFY(session->verticalRulerGeometry().isEmpty());
    const auto readonlySource =
        temporary.path() + "/View controls readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->setZoom(2.0);
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    openRulerEntry(QStringLiteral(".uno:VRuler"), verticalRulerEntry);
    QVERIFY(verticalRulerEntry && !verticalRulerEntry->isEnabled());
    const QPointer<QQuickItem> readonlyVerticalEntry = verticalRulerEntry;
    list = findItem("classicMenuEntries");
    QVERIFY(list && list->window());
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(list->window(), Qt::Key_End);
    QQuickItem *lastEnabled = nullptr;
    QTRY_VERIFY((lastEnabled = list->property("currentItem").value<QQuickItem *>()) &&
                lastEnabled->objectName() == "classic-menu-entry-.uno:Ruler" &&
                lastEnabled->isEnabled());
    QTest::keyClick(list->window(), Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(!readonlyVerticalEntry || !readonlyVerticalEntry->isVisible());
    if (popup->property("visible").toBool())
      QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), true);
    pressRenderedButton(horizontalEntry);
    QTRY_VERIFY(!horizontalScrollbar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    openScrollbarEntry(QStringLiteral(".uno:HScroll"), horizontalEntry);
    verifyViewEntry(horizontalEntry, QString("Horizontal Scroll Bar"), false);
    pressRenderedButton(horizontalEntry);
    QTRY_VERIFY(horizontalScrollbar->isVisible());
    configure(0, 1, false, false, "zh");
    QTRY_COMPARE(horizontalAccessible->text(QAccessible::Name),
                 QString::fromUtf8("水平滚动条"));
    QTRY_COMPARE(verticalAccessible->text(QAccessible::Name),
                 QString::fromUtf8("垂直滚动条"));
    configure(0, 1, false, false, "en");
    QTRY_COMPARE(horizontalAccessible->text(QAccessible::Name),
                 QString("Horizontal Scroll Bar"));
    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), true);
    pressRenderedButton(statusEntry);
    QTRY_VERIFY(!statusBar->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
  }
  void classicToolbarVisibilityWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    auto *chrome = findItem("classicChrome");
    auto *standard = findItem("classicStandardToolbar");
    auto *formatting = findItem("classicFormatToolbar");
    auto *changes = findItem("classicTrackChangesToolbar");
    auto *tableDock = findItem("classicBottomDock");
    auto *findBar = findItem("classicFindBar");
    auto *canvas = findItem("documentCanvas");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && standard && formatting && changes && tableDock &&
            canvas && popup && findBar);
    const auto initialTableVisibility = chrome->property("tableToolbarVisibility");
    chrome->setProperty("standardToolbarVisible", true);
    chrome->setProperty("formattingToolbarVisible", true);
    chrome->setProperty("trackChangesToolbarVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Toolbar visibility owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      chrome->setProperty("standardToolbarVisible", true);
      chrome->setProperty("formattingToolbarVisible", true);
      chrome->setProperty("trackChangesToolbarVisible", false);
      chrome->setProperty("tableToolbarVisibility", initialTableVisibility);
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus() && standard->isVisible() &&
                formatting->isVisible() && !changes->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    const auto initialChromeHeight = chrome->height();
    const auto initialCanvasHeight = canvas->height();

    auto selectToolbarEntry = [&](const QString &identity,
                                  QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      const QStringList identities{"find", "formatting", "standard",
                                   "table", "track-changes"};
      const QStringList resources{"findbar", "textobjectbar", "standardbar",
                                  "tableobjectbar", "changes"};
      QCOMPARE(items.size(), identities.size());
      for (int i = 0; i < identities.size(); ++i) {
        QCOMPARE(items[i].toMap().value("toolbarIdentity").toString(),
                 identities.at(i));
        QCOMPARE(items[i].toMap().value("toolbarResource").toString(),
                 QStringLiteral("private:resource/toolbar/") + resources.at(i));
      }
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("toolbarIdentity").toString() == identity)
          index = i;
      QVERIFY(index >= 0);
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-toolbar-" + identity &&
                  entry->isVisible());
    };
    auto openToolbarEntry = [&](const QString &identity,
                                QQuickItem *&entry) {
      pressRenderedButton(findItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *viewList = findItem("classicMenuEntries");
      QVERIFY(viewList);
      const auto viewItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int toolbarsIndex = -1;
      for (int i = 0; i < viewItems.size(); ++i)
        if (viewItems[i].toMap().value("uno").toString() ==
            ".uno:AvailableToolbars")
          toolbarsIndex = i;
      QVERIFY(toolbarsIndex >= 0);
      viewList->setProperty("currentIndex", toolbarsIndex);
      QVERIFY(QMetaObject::invokeMethod(viewList, "positionViewAtIndex",
                                        Q_ARG(int, toolbarsIndex),
                                        Q_ARG(int, 0)));
      QQuickItem *parent = nullptr;
      QTRY_VERIFY((parent = viewList->property("currentItem")
                              .value<QQuickItem *>()) &&
                  parent->objectName() ==
                      "classic-menu-entry-.uno:AvailableToolbars" &&
                  parent->isEnabled());
      auto *parentAccessible = QAccessible::queryAccessibleInterface(parent);
      QVERIFY(parentAccessible && !parentAccessible->state().disabled);
      QCOMPARE(parentAccessible->text(QAccessible::Name),
               QString("Toolbars"));
      pressRenderedButton(parent);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Toolbars"));
      selectToolbarEntry(identity, entry);
    };
    auto verifyToolbarEntry = [&](QQuickItem *entry, const QString &name,
                                  bool checked) {
      QVERIFY(entry && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled &&
              accessible->state().checkable);
      QCOMPARE(accessible->state().checked, checked);
      QCOMPARE(accessible->text(QAccessible::Name), name);
    };

    QQuickItem *entry = nullptr;
    QVERIFY(!findBar->isVisible());
    openToolbarEntry("find", entry);
    verifyToolbarEntry(entry, "Find", false);
    pressRenderedButton(entry);
    QTRY_VERIFY(findBar->isVisible());
    auto *findQuery = findItem("find-query");
    QVERIFY(findQuery);
    QTRY_VERIFY(document->hasActiveFocus() && !findQuery->hasActiveFocus());
    QTRY_VERIFY(canvas->height() < initialCanvasHeight);
    capture("classic-view-toolbars-find-shown");
    openToolbarEntry("find", entry);
    verifyToolbarEntry(entry, "Find", true);
    auto *findMenuList = findItem("classicMenuEntries");
    QVERIFY(findMenuList);
    findMenuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!findBar->isVisible() && document->hasActiveFocus());
    QTRY_VERIFY(qFuzzyCompare(canvas->height(), initialCanvasHeight));
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(findBar->isVisible() && findQuery->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!findBar->isVisible() && document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    openToolbarEntry("find", entry);
    verifyToolbarEntry(entry, QStringLiteral("查找"), false);
    capture("classic-view-toolbars-find-zh-cn");
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(uiLanguage->setLocale("en"));

    openToolbarEntry("standard", entry);
    verifyToolbarEntry(entry, "Standard", true);
    capture("classic-view-toolbars-default");
    pressRenderedButton(entry);
    QTRY_VERIFY(!standard->isVisible() && formatting->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(chrome->height() < initialChromeHeight &&
                canvas->height() > initialCanvasHeight);

    openToolbarEntry("standard", entry);
    verifyToolbarEntry(entry, "Standard", false);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(standard->isVisible() && document->hasActiveFocus());
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), initialChromeHeight));

    openToolbarEntry("formatting", entry);
    verifyToolbarEntry(entry, "Formatting", true);
    pressRenderedButton(entry);
    QTRY_VERIFY(!formatting->isVisible() && standard->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());

    openToolbarEntry("track-changes", entry);
    verifyToolbarEntry(entry, "Track Changes", false);
    pressRenderedButton(entry);
    QTRY_VERIFY(changes->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-view-toolbars-customized");
    openToolbarEntry("track-changes", entry);
    verifyToolbarEntry(entry, "Track Changes", true);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!changes->isVisible() && document->hasActiveFocus());

    openToolbarEntry("formatting", entry);
    verifyToolbarEntry(entry, "Formatting", false);
    pressRenderedButton(entry);
    QTRY_VERIFY(formatting->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    session->close(true);
    const auto readonlySource =
        temporary.path() + "/Toolbar visibility readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!formatting->isVisible() && standard->isVisible());
    QTRY_COMPARE(initialChromeHeight - chrome->height(),
                 static_cast<qreal>(chrome->property("toolbarBandHeight").toInt()));
    capture("classic-view-toolbars-readonly-default");
    openToolbarEntry("formatting", entry);
    verifyToolbarEntry(entry, "Formatting", false);
    pressRenderedButton(entry);
    QTRY_VERIFY(formatting->isVisible() && document->hasActiveFocus());
    auto *size = findItem("classic-reference-.uno:FontHeight", formatting);
    QVERIFY(size && size->isVisible() && !size->isEnabled());
    auto *sizeAccessible = QAccessible::queryAccessibleInterface(size);
    QVERIFY(sizeAccessible && sizeAccessible->state().disabled);
    QSignalSpy readOnlyDispatch(commands, &lm::CommandRegistry::triggered);
    click(size->objectName());
    QVERIFY(!size->hasActiveFocus() && readOnlyDispatch.isEmpty());
    QCOMPARE(chrome->height(), initialChromeHeight);
    capture("classic-view-toolbars-readonly-formatting-shown");

    openToolbarEntry("formatting", entry);
    verifyToolbarEntry(entry, "Formatting", true);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!formatting->isVisible() && document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openToolbarEntry("formatting", entry);
    pressRenderedButton(entry);
    QTRY_VERIFY(formatting->isVisible() && document->hasActiveFocus());
    openToolbarEntry("table", entry);
    verifyToolbarEntry(entry, "Table", false);
    auto *insertRows = findItem("tool-writer.tableRowsBefore");
    QVERIFY(!tableDock->isVisible() && insertRows);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(tableDock->isVisible() && document->hasActiveFocus());
    QVERIFY(!insertRows->isEnabled());
    capture("classic-view-toolbars-table-readonly-body");
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->close(true);
    QTRY_VERIFY(!tableDock->isVisible());
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!formatting->isVisible());
    session->close(true);
    const auto tableSource = temporary.path() + "/Toolbar visibility in table.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("layout validation.odt"), tableSource));
    QFile tableDocument(tableSource);
    QVERIFY(tableDocument.open(QIODevice::ReadOnly));
    const auto original = tableDocument.readAll();
    tableDocument.close();
    session->open(QUrl::fromLocalFile(tableSource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->readOnly(), 20000);
    QTRY_VERIFY(formatting->isVisible());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText().startsWith("Owned image and table"));
    QVERIFY(!tableDock->isVisible());

    const auto enterTable = [&] {
      for (int i = 0; i < 10 && !session->tableContextGeneration(); ++i) {
        QTest::keyClick(window, Qt::Key_Down);
        QTest::qWait(100);
      }
      QTRY_VERIFY(session->tableContextGeneration() > 0);
      QTRY_VERIFY(session->surroundingText().startsWith("Cell "));
    };
    enterTable();
    QTRY_VERIFY(tableDock->isVisible() && insertRows->isEnabled());
    const auto tableCanvasHeight = canvas->height();
    openToolbarEntry("table", entry);
    verifyToolbarEntry(entry, "Table", true);
    capture("classic-view-toolbars-table-active");
    pressRenderedButton(entry);
    QTRY_VERIFY(!tableDock->isVisible() && document->hasActiveFocus());
    QTRY_VERIFY(canvas->height() > tableCanvasHeight);

    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->tableContextGeneration());
    enterTable();
    QVERIFY(!tableDock->isVisible());
    configure(0, 1, false, false, "zh");
    openToolbarEntry("table", entry);
    verifyToolbarEntry(entry, QString::fromUtf8("表格"), false);
    pressRenderedButton(entry);
    QTRY_VERIFY(tableDock->isVisible() && document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->tableContextGeneration() && !tableDock->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QVERIFY(tableDocument.open(QIODevice::ReadOnly));
    QCOMPARE(tableDocument.readAll(), original);
  }
  void classicStatusBarUsesNativeDocumentState() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Status count owned.odt";
    const auto readonly = temporary.path() + "/Status count readonly.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"), source));
    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->wordCountStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QCOMPARE(session->pageStyleName(), QString("Default Page Style"));
    auto *page = window->findChild<QQuickItem *>("statusBarPageDetail");
    auto *detail = window->findChild<QQuickItem *>("statusBarDetail");
    auto *pageStyle = window->findChild<QQuickItem *>("statusBarPageStyle");
    auto *statusBar = window->findChild<QQuickItem *>("statusBar");
    auto *modified = window->findChild<QQuickItem *>("statusBarModifiedStatus");
    auto *modifiedIcon = window->findChild<QQuickItem *>("statusBarModifiedIcon");
    auto *viewLayout = findItem("statusViewLayout");
    auto *singleView = findItem("statusViewLayout-single");
    auto *automaticView = findItem("statusViewLayout-automatic");
    auto *bookView = findItem("statusViewLayout-book");
    auto *document = window->findChild<QQuickItem *>("documentView");
    auto *modifiedDivider = findItem("statusDividerModified");
    auto *pageDivider = findItem("statusDividerPageDetail");
    auto *detailDivider = findItem("statusDividerDetail");
    auto *pageStyleDivider = findItem("statusDividerPageStyle");
    auto *languageDivider = findItem("statusDividerLanguage");
    auto *selectionDivider = findItem("statusDividerSelectionMode");
    auto *viewLayoutDivider = findItem("statusDividerViewLayout");
    QVERIFY(page && page->isVisible() && detail && detail->isVisible() &&
            pageStyle && pageStyle->isVisible() && statusBar && modified &&
            modifiedIcon && document);
    QVERIFY(modifiedDivider && pageDivider && detailDivider &&
            pageStyleDivider && languageDivider && selectionDivider &&
            viewLayoutDivider);
    QVERIFY2(viewLayout, "status view-layout slot is missing");
    QVERIFY2(singleView, "single-page status control is missing");
    QVERIFY2(automaticView, "automatic status control is missing");
    QVERIFY2(bookView, "book status control is missing");
    QVERIFY(modified->isVisible() && modified->isEnabled());
    QVERIFY(statusBar->height() >= 28.0 && statusBar->height() <= 30.0);
    QVERIFY(viewLayout->isVisible());
    for (auto *divider : {modifiedDivider, pageDivider, detailDivider,
                          pageStyleDivider, viewLayoutDivider}) {
      QTRY_VERIFY(divider->isVisible());
      // Native status changes can make a segment visible before the RowLayout
      // applies its geometry. Wait for both dimensions of the rendered divider.
      QTRY_COMPARE(qRound(divider->width()), 1);
      QTRY_VERIFY(divider->height() >= 20.0);
    }
    QCOMPARE(qRound(viewLayout->width()), 74);
    QCOMPARE(qRound(singleView->width()), 18);
    QCOMPARE(qRound(automaticView->width()), 31);
    QCOMPARE(qRound(bookView->width()), 25);
    QTRY_VERIFY(session->viewLayoutKnown() &&
                session->viewLayoutAvailable());
    QCOMPARE(session->viewLayoutMode(), QString("automatic"));
    auto *singleAccessible = QAccessible::queryAccessibleInterface(singleView);
    auto *automaticAccessible =
        QAccessible::queryAccessibleInterface(automaticView);
    auto *bookAccessible = QAccessible::queryAccessibleInterface(bookView);
    QVERIFY(singleAccessible && automaticAccessible && bookAccessible);
    QCOMPARE(singleAccessible->text(QAccessible::Name),
             QString("Single-page view"));
    QCOMPARE(automaticAccessible->text(QAccessible::Name),
             QString("Multiple-page view"));
    QCOMPARE(bookAccessible->text(QAccessible::Name), QString("Book view"));
    QVERIFY(!singleAccessible->state().checked);
    QVERIFY(automaticAccessible->state().checked);
    QVERIFY(!bookAccessible->state().checked);

    pressRenderedButton(bookView);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"),
                              15000);
    QTRY_VERIFY(bookAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    capture("classic-status-view-layout-book");
    singleView->forceActiveFocus();
    QTRY_VERIFY(singleView->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("single"),
                              15000);
    QTRY_VERIFY(singleAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    pressRenderedButton(automaticView);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("automatic"),
                              15000);
    QTRY_VERIFY(automaticAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(statusBar->property("modifiedIconState").toString(),
             QString("no"));
    QVERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_no.svg"));
    configure(0, 1, true, false, "en");
    QTRY_VERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/dark/doc_modified_no.svg"));
    configure(0, 1, false, false, "en");
    QTRY_VERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_no.svg"));
    QTRY_COMPARE(page->property("text").toString(), session->pageStatus());
    QTRY_COMPARE(detail->property("text").toString(),
                 session->wordCountStatus());
    QTRY_COMPARE(pageStyle->property("text").toString(),
                 session->pageStyleName());
    QVERIFY(!detail->property("text").toString().contains("KiB"));
    QTRY_VERIFY(detail->isEnabled());
    auto *countAccessible = QAccessible::queryAccessibleInterface(detail);
    QVERIFY(countAccessible);
    QCOMPARE(countAccessible->text(QAccessible::Name),
             session->wordCountStatus());
    QCOMPARE(countAccessible->text(QAccessible::Description),
             QString("Open word count statistics"));
    auto *accessible = QAccessible::queryAccessibleInterface(page);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), session->pageStatus());
    accessible = QAccessible::queryAccessibleInterface(pageStyle);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Page Style: Default Page Style"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Current Writer page style"));
    auto *modifiedAccessible = QAccessible::queryAccessibleInterface(modified);
    QVERIFY(modifiedAccessible);
    QCOMPARE(modifiedAccessible->text(QAccessible::Name),
             QString("Document not modified"));
    QCOMPARE(modifiedAccessible->text(QAccessible::Description),
             QString("No changes need saving"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    pressRenderedButton(modified);
    QTest::qWait(50);
    QCOMPARE(saved.size(), 0);
    QVERIFY(!session->savePending());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(countAccessible->text(QAccessible::Description),
                 QString::fromUtf8("打开字数统计"));
    QCOMPARE(countAccessible->text(QAccessible::Name), session->wordCountStatus());
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("页面样式：Default Page Style"));
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("当前 Writer 页面样式"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString::fromUtf8("文档未修改"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Description),
                 QString::fromUtf8("没有需要保存的更改"));
    QCOMPARE(pageStyle->property("text").toString(),
             QString("Default Page Style"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString("Page Style: Default Page Style"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString("Document not modified"));

    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->wordCountStatus().startsWith("Selected:"), 10000);
    QTRY_COMPARE(detail->property("text").toString(),
                 session->wordCountStatus());
    QVERIFY(!session->dirty());
    window->resize(1280, 800);
    QTRY_COMPARE(window->width(), 1280);
    const auto sceneBounds = [&](QQuickItem *item) {
      return item->mapRectToItem(window->contentItem(), item->boundingRect());
    };
    const auto pageBounds = sceneBounds(page);
    const auto pageDividerBounds = sceneBounds(pageDivider);
    const auto detailBounds = sceneBounds(detail);
    const auto detailDividerBounds = sceneBounds(detailDivider);
    const auto pageStyleBounds = sceneBounds(pageStyle);
    const auto pageStyleDividerBounds = sceneBounds(pageStyleDivider);
    QVERIFY(pageBounds.right() <= pageDividerBounds.left() + 0.5);
    QVERIFY(pageDividerBounds.right() <= detailBounds.left() + 7.0);
    QVERIFY(detailBounds.right() <= detailDividerBounds.left() + 0.5);
    QVERIFY(detailDividerBounds.right() <= pageStyleBounds.left() + 7.0);
    QVERIFY(pageStyleBounds.right() <= pageStyleDividerBounds.left() + 0.5);
    QVERIFY(page->property("clip").toBool());
    QVERIFY(detail->property("clip").toBool());
    QVERIFY(pageStyle->property("clip").toBool());
    capture("classic-status-bar-segmented-1280");
    window->resize(1440, 900);
    capture("classic-status-bar-native-state");

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Q);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() &&
                                 !session->dirtyStateUnknown(),
                             10000);
    QTRY_COMPARE(statusBar->property("modifiedIconState").toString(),
                 QString("yes"));
    QVERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_yes.svg"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString("Document modified"));
    QCOMPARE(modifiedAccessible->text(QAccessible::Description),
             QString("Activate to save the document"));
    capture("classic-status-bar-modified");
    modified->forceActiveFocus();
    QTRY_VERIFY(modified->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE(statusBar->property("modifiedIconState").toString(),
                 QString("no"));
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-status-bar-saved");

    session->close(false);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().endsWith("q"), 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QTRY_COMPARE(pageStyle->property("text").toString(),
                 QString("Default Page Style"));
    QVERIFY(pageStyle->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(statusBar->property("modifiedIconState").toString(),
             QString("no"));
    QVERIFY(!commands->get("file.save")->enabled);
    QTRY_VERIFY(session->viewLayoutAvailable());
    // The translated Repeater model legitimately recreates its delegates.
    // Reacquire the visual item after the en/zh_CN/en round trip rather than
    // retaining a stale QQuickItem pointer across that QML lifecycle.
    bookView = findItem("statusViewLayout-book");
    QVERIFY(bookView);
    QVERIFY(bookView->isEnabled());
    capture("classic-status-bar-page-style-readonly");

    window->resize(800, 800);
    QTRY_VERIFY(!pageStyle->isVisible());
    auto *zoomValue = findItem("statusZoomValue");
    singleView = findItem("statusViewLayout-single");
    QVERIFY(zoomValue && singleView);
    QTRY_VERIFY(zoomValue->isVisible() && viewLayout->isVisible());
    QTRY_VERIFY(sceneBounds(viewLayout).left() >= 0.0 &&
                sceneBounds(viewLayout).right() < sceneBounds(zoomValue).left() &&
                sceneBounds(zoomValue).right() <= window->width());
    const auto zoomBefore = document->property("zoom");
    pressRenderedButton(bookView);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"), 15000);
    auto *tabletBook = QAccessible::queryAccessibleInterface(bookView);
    QVERIFY(tabletBook);
    QTRY_VERIFY(tabletBook->state().checked && document->hasActiveFocus());
    capture("classic-status-bar-page-view-tablet");
    singleView->forceActiveFocus();
    QTRY_VERIFY(singleView->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("single"), 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(document->property("zoom"), zoomBefore);
    QVERIFY(session->readOnly() && !session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
    window->resize(799, 800);
    QTRY_VERIFY(!viewLayout->isVisible() && zoomValue->isVisible());
    window->resize(390, 760);
    QTRY_VERIFY(!pageStyle->isVisible() && !viewLayout->isVisible());
    QVERIFY(statusBar->height() >= 28.0 && statusBar->height() <= 30.0);
    capture("classic-status-bar-page-style-phone");
  }
  void classicSelectionModeWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicStatusBarVisible", true);
    const auto source = temporary.path() + "/Selection mode owned.odt";
    const auto readonly = temporary.path() + "/Selection mode readonly.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>(
              "statusSelectionModePopup"))
        QMetaObject::invokeMethod(popup, "close");
      if (auto *popup = window->findChild<QObject *>(
              "classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown() &&
                                 session->selectionModeAvailable(),
                             10000);
    QCOMPARE(session->selectionMode(), 0);
    auto *document = findItem("documentView");
    auto *control = findItem("statusSelectionMode");
    auto *icon = findItem("statusSelectionModeIcon");
    auto *popup = window->findChild<QObject *>("statusSelectionModePopup");
    auto *classicPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    auto *goToPage = window->findChild<QObject *>("goToPageDialog");
    auto *chrome = findItem("classicChrome");
    QVERIFY(document && control && icon && popup && classicPopup && chrome &&
            goToPage);
    QVERIFY(control->isVisible() && control->isEnabled());
    QTRY_COMPARE(qRound(control->width()), 32);
    QVERIFY(icon->property("source").toUrl().path().endsWith(
        "/light/selection-mode-standard-selection.png"));
    auto *controlAccessible = QAccessible::queryAccessibleInterface(control);
    QVERIFY(controlAccessible);
    QCOMPARE(controlAccessible->role(), QAccessible::Button);
    QCOMPARE(controlAccessible->text(QAccessible::Name),
             QString("Standard selection"));

    // Exercise the tooltip with the pointer left over its trigger. It may
    // explain the idle control, but must never cover the open choices.
    const QQmlProperty tooltip(control, "ToolTip.visible", qmlContext(control));
    QVERIFY(tooltip.isValid());
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::mouseMove(window, window->contentItem()->boundingRect().center().toPoint());
    QTRY_VERIFY(!tooltip.read().toBool());
    const auto pointer =
        control->mapToScene(control->boundingRect().center()).toPoint();
    QTest::mouseMove(window, pointer);
    QTRY_VERIFY(tooltip.read().toBool());
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(!tooltip.read().toBool());
    QTest::qWait(650);  // The trigger's existing delayed tooltip is 500 ms.
    QVERIFY(!tooltip.read().toBool());
    auto *standard = findItem("statusSelectionModeStandard");
    auto *extending = findItem("statusSelectionModeExtending");
    auto *adding = findItem("statusSelectionModeAdding");
    auto *block = findItem("statusSelectionModeBlock");
    QVERIFY(standard && extending && adding && block);
    const auto radioMark = [](QQuickItem *item) {
      return item->findChild<QQuickItem *>("selectionModeRadioMark");
    };
    for (auto *choice : {standard, extending, adding, block}) {
      QVERIFY(choice->isVisible() && choice->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(choice);
      QVERIFY(accessible);
      QCOMPARE(accessible->role(), QAccessible::RadioButton);
      QVERIFY(accessible->state().checkable);
      QVERIFY(radioMark(choice));
      QCOMPARE(radioMark(choice)->isVisible(), accessible->state().checked);
    }
    QVERIFY(QAccessible::queryAccessibleInterface(standard)->state().checked);
    QVERIFY(!QAccessible::queryAccessibleInterface(block)->state().checked);
    const auto menuAnchored = [&] {
      const auto bounds = [&](QQuickItem *item) {
        return item->mapRectToItem(window->contentItem(), item->boundingRect());
      };
      const auto trigger = bounds(control);
      const auto options = bounds(standard).united(bounds(block));
      return options.left() <= trigger.right() &&
          options.right() >= trigger.left() &&
          qAbs(options.bottom() - (trigger.top() - 8)) <= 1.0 &&
          QRectF(QPointF(), QSizeF(window->size())).contains(options);
    };
    QTRY_VERIFY(menuAnchored());
    capture("classic-selection-mode-status-popup");

    pressRenderedButton(block);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 3, 15000);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(icon->property("source").toUrl().path().endsWith(
        "/light/selection-mode-block-selection.png"));
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString("Block selection"));

    control->forceActiveFocus();
    QTRY_VERIFY(control->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    standard = findItem("statusSelectionModeStandard");
    QVERIFY(standard && standard->hasActiveFocus());
    QVERIFY(radioMark(block)->isVisible() && !radioMark(standard)->isVisible());
    capture("classic-selection-mode-radio-focus");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 0, 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    control->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(standard->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(extending->hasActiveFocus());
    QVERIFY(radioMark(standard)->isVisible() && !radioMark(extending)->isVisible());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(standard->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Enter);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 1, 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto altBlock = Qt::ShiftModifier | Qt::AltModifier;
    const auto controlBlock = Qt::ShiftModifier | Qt::ControlModifier;
    const auto selectWithShortcut = [&](Qt::KeyboardModifiers modifiers, int mode) {
      QTRY_VERIFY(session->selectionModeAvailable());
      QTest::keyClick(window, Qt::Key_F8, modifiers);
      QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeAvailable() &&
                                   session->selectionMode() == mode,
                               15000);
      QVERIFY(document->hasActiveFocus());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled &&
              !commands->get("edit.redo")->enabled);
    };
    selectWithShortcut(altBlock, 3);
    selectWithShortcut(altBlock, 0);
    selectWithShortcut(controlBlock, 3);
    capture("classic-selection-mode-block-shortcut");
    selectWithShortcut(controlBlock, 0);

    QSignalSpy selectionResult(session,
                               &lm::DocumentSession::selectionModeFinished);
    QKeyEvent repeat(QEvent::KeyPress, Qt::Key_F8, controlBlock, {}, true);
    QCoreApplication::sendEvent(window, &repeat);
    QVERIFY(!session->selectionModePending());
    QTRY_VERIFY(commands->get("edit.gotoPage")->enabled);
    QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
    QTRY_VERIFY(goToPage->property("visible").toBool());
    QVERIFY(!document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F8, controlBlock);
    QVERIFY(goToPage->property("visible").toBool());
    QVERIFY(!session->selectionModePending());
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(selectionResult.isEmpty());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!goToPage->property("visible").toBool());

    const auto selectCurrentEntry = [&](const QString &uno,
                                        QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == uno)
          index = i;
      QVERIFY2(index >= 0, qPrintable("missing Classic menu entry " + uno));
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + uno &&
                  entry->isVisible());
    };
    pressRenderedButton(findItem("classic-menu-1"));
    QTRY_VERIFY(classicPopup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Edit"));
    QQuickItem *selectionMenu = nullptr;
    selectCurrentEntry(QStringLiteral(".uno:SelectionModeMenu"),
                       selectionMenu);
    QVERIFY(selectionMenu->isEnabled());
    pressRenderedButton(selectionMenu);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Selection Mode"));
    QQuickItem *blockEntry = nullptr;
    selectCurrentEntry(QStringLiteral(".uno:SelectionModeBlock"),
                       blockEntry);
    auto *blockAccessible = QAccessible::queryAccessibleInterface(blockEntry);
    QVERIFY(blockAccessible);
    QCOMPARE(blockAccessible->text(QAccessible::Name), QString("Block Area"));
    QVERIFY(blockAccessible->state().checkable);
    QVERIFY(!blockAccessible->state().checked);
    capture("classic-selection-mode-edit-menu");
    pressRenderedButton(blockEntry);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 3, 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown() &&
                                 session->selectionModeAvailable(),
                             10000);
    QCOMPARE(session->selectionMode(), 0);
    control = findItem("statusSelectionMode");
    QVERIFY(control && control->isVisible() && control->isEnabled());
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    adding = findItem("statusSelectionModeAdding");
    QVERIFY(adding && adding->isEnabled());
    pressRenderedButton(adding);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 2, 15000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-selection-mode-readonly");

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    control = findItem("statusSelectionMode");
    QVERIFY(control);
    controlAccessible = QAccessible::queryAccessibleInterface(control);
    QVERIFY(controlAccessible);
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString::fromUtf8("追加选择"));
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    standard = findItem("statusSelectionModeStandard");
    adding = findItem("statusSelectionModeAdding");
    QVERIFY(standard && adding);
    QTRY_COMPARE(standard->property("text").toString(),
                 QString::fromUtf8("标准选择"));
    QTRY_COMPARE(adding->property("text").toString(),
                 QString::fromUtf8("追加选择"));
    QVERIFY(QAccessible::queryAccessibleInterface(adding)->state().checked);
    capture("classic-selection-mode-zh-cn");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString("Adding selection"));

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    selectWithShortcut(altBlock, 3);
    selectWithShortcut(controlBlock, 0);

    configure(0, 1, true, false, "en");
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(radioMark(standard)->isVisible() && !radioMark(block)->isVisible());
    capture("classic-selection-mode-radio-dark");
    window->resize(800, 800);
    QTRY_VERIFY(!control->isVisible() && !popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    selectWithShortcut(controlBlock, 3);
    capture("classic-selection-mode-tablet");
  }
  void classicLanguageStatusWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Language status owned.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("language selection.odt"), source));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("statusLanguagePopup"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *language = findItem("statusBarLanguage");
    QVERIFY(document && language);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(language->isVisible() && language->isEnabled());
    QCOMPARE(language->property("text").toString(), QString("English (USA)"));
    QVERIFY(language->property("flatWhenIdle").toBool());
    // The native label can arrive before the deferred status-row layout.
    QTRY_VERIFY(!language->property("labelClipped").toBool());
    auto *accessible = QAccessible::queryAccessibleInterface(language);
    QVERIFY(accessible);
    QVERIFY(accessible->text(QAccessible::Name).contains("English (USA)"));
    QSignalSpy finished(session,
                        &lm::DocumentSession::languageSelectionFinished);
    auto *popup = window->findChild<QObject *>("statusLanguagePopup");
    QVERIFY(popup && !popup->property("visible").toBool());
    const auto verifyPopupPosition = [&] {
      const auto positionsMatch = [&] {
        const auto anchor = language->mapRectToItem(window->contentItem(),
                                                   language->boundingRect());
        const auto options = language->mapRectToItem(
            window->contentItem(),
            QRectF(popup->property("x").toReal(), popup->property("y").toReal(),
                   popup->property("width").toReal(), popup->property("height").toReal()));
        return !options.isEmpty() &&
               options.left() <= anchor.right() && options.right() >= anchor.left() &&
               qAbs(options.bottom() - anchor.top()) <= 1.0 &&
               QRectF(QPointF(), QSizeF(window->size())).contains(options);
      };
      QTRY_VERIFY(positionsMatch());
    };
    language->forceActiveFocus();
    QTRY_VERIFY(language->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    verifyPopupPosition();
    auto *english = findItem("statusLanguage-English-USA");
    auto *french = findItem("statusLanguage-French-France");
    QVERIFY(english && french && french->isVisible() && french->isEnabled());
    QTRY_VERIFY(english->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(french->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(english->hasActiveFocus());
    window->resize(800, 800);
    QTRY_COMPARE(window->width(), 800);
    verifyPopupPosition();
    capture("classic-language-status-menu-anchored");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(language->hasActiveFocus());
    QVERIFY(finished.isEmpty() && !session->dirty());
    window->resize(1440, 900);
    pressRenderedButton(language);
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    auto *noSpelling = findItem("statusLanguageNoSpelling");
    QVERIFY(noSpelling && noSpelling->isVisible() && noSpelling->isEnabled());
    auto *noSpellingAccessible = QAccessible::queryAccessibleInterface(noSpelling);
    QVERIFY(noSpellingAccessible);
    QCOMPARE(noSpellingAccessible->text(QAccessible::Name),
             QString("None (Do not check spelling)"));
    pressRenderedButton(noSpelling);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[4].toBool());
    QTRY_VERIFY(session->languageStatus().endsWith(";-") && document->hasActiveFocus());
    QVERIFY(session->dirty());
    QTRY_VERIFY(language->isEnabled());
    pressRenderedButton(language);
    QTRY_VERIFY(popup->property("visible").toBool() && noSpelling->isVisible());
    QVERIFY(noSpellingAccessible->state().checked);
    capture("classic-language-status-no-spelling");
    pressRenderedButton(noSpelling);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QCOMPARE(finished.size(), 1);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty() && language->isEnabled());
    finished.clear();
    pressRenderedButton(language);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(noSpelling->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[4].toBool());
    QTRY_VERIFY(session->languageStatus().endsWith(";-") && document->hasActiveFocus());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty() && language->isEnabled());
    finished.clear();

    pressRenderedButton(language);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(french->isVisible() && french->isEnabled());
    pressRenderedButton(french);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QTRY_COMPARE(language->property("text").toString(),
                 QString("French (France)"));
    QVERIFY(session->dirty() && document->hasActiveFocus());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty());
    // Undo publishes the restored language before the selection-action
    // availability callback necessarily settles.  The menu is user-visible
    // only after that native state is ready; keep the same enabled assertion
    // below, but do not sample the transient disabled frame.
    QTRY_VERIFY_WITH_TIMEOUT(session->languageSelectionAvailable(), 10000);
    capture("classic-language-status");

    // Exercise the original Tools > Language > For Selection hierarchy.  The
    // parent menus are activated by mouse, then the bounded native language is
    // chosen through the ListView keyboard path.
    pressRenderedButton(findItem("classic-menu-8"));
    auto *classicPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(classicPopup && classicPopup->property("visible").toBool());
    QQuickItem *languageMenu = nullptr;
    QTRY_VERIFY((languageMenu = findItem(
                     "classic-menu-entry-.uno:LanguageMenu")) &&
                languageMenu->isVisible());
    pressRenderedButton(languageMenu);
    QQuickItem *selectionMenu = nullptr;
    QTRY_VERIFY((selectionMenu = findItem(
                     "classic-menu-entry-.uno:SetLanguageSelectionMenu")) &&
                selectionMenu->isVisible());
    pressRenderedButton(selectionMenu);
    auto *nestedPopup =
        window->findChild<QObject *>("classicNestedCascadeMenu");
    QTRY_VERIFY(nestedPopup && nestedPopup->property("visible").toBool());
    QQuickItem *entries = nullptr;
    QQuickItem *englishEntry = nullptr;
    QQuickItem *frenchEntry = nullptr;
    QTRY_VERIFY((entries = findItem("classicNestedMenuEntries")) &&
                (englishEntry = findItem(
                     "classic-nested-menu-entry-language-Current-English-USA")) &&
                (frenchEntry = findItem(
                     "classic-nested-menu-entry-language-Current-French-France")) &&
                frenchEntry->isVisible() && frenchEntry->isEnabled());
    auto *englishAccessible =
        QAccessible::queryAccessibleInterface(englishEntry);
    auto *frenchAccessible = QAccessible::queryAccessibleInterface(frenchEntry);
    QVERIFY(englishAccessible && frenchAccessible);
    QVERIFY(englishAccessible->state().checkable &&
            englishAccessible->state().checked &&
            frenchAccessible->state().checkable &&
            !frenchAccessible->state().checked);
    QCOMPARE(frenchAccessible->text(QAccessible::Name),
             QString("French (France)"));
    capture("classic-language-selection-menu");
    const auto items =
        scriptVariant(findItem("classicChrome")->property("nestedCascadeItems"))
            .toList();
    int frenchIndex = -1;
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("languageName").toString() ==
          "French (France)")
        frenchIndex = i;
    QVERIFY(frenchIndex >= 0);
    entries->setProperty("currentIndex", frenchIndex);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly language selection.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->languageSelectionAvailable());
    QTRY_VERIFY(!language->isEnabled());
    capture("classic-language-status-readonly");
  }
  void runtimeQtTranslationWorkflow() {
    QVERIFY(uiLanguage->setLocale("en"));
    configure(0, 0, false, false, "en");
    window->resize(1280, 820);
    const bool developmentToolsWereVisible =
        window->property("developmentToolsVisible").toBool();
    window->setProperty("developmentToolsVisible", true);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    auto cleanup = qScopeGuard([&] {
      if (auto *dialog = window->findChild<QObject *>("appearanceDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", developmentToolsWereVisible);
      QVERIFY(uiLanguage->setLocale("en"));
      configure(0, 0, false, false, "en");
    });

    session->close(true);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QQuickItem *openFile = nullptr;
    QTRY_VERIFY((openFile = findItem("startWriterOpenFile")) && openFile->isVisible());
    QCOMPARE(openFile->property("text").toString(), QString("Open File"));

    auto *about = findItem("aboutButton");
    auto *appearanceButton = findItem("appearanceButton");
    auto *status = findItem("statusBarState");
    auto *emptyDocumentMessage = findItem("emptyDocumentMessage");
    QQuickItem *classicFile = nullptr;
    auto *boldCommand = commands->get("writer.bold");
    const auto translatedBold = [&] {
      const auto source = boldCommand->label.toUtf8();
      return QCoreApplication::translate("CommandLabels", source.constData());
    };
    auto *appearance = window->findChild<QObject *>("appearanceDialog");
    QVERIFY2(about, "aboutButton must remain instantiated between UI tests");
    QVERIFY2(appearanceButton,
             "appearanceButton must remain instantiated between UI tests");
    QVERIFY2(status, "statusBarState must remain instantiated between UI tests");
    QVERIFY2(emptyDocumentMessage,
             "emptyDocumentMessage must remain instantiated between UI tests");
    QTRY_VERIFY2((classicFile = findItem("classic-menu-0")),
                 "Classic File menu item must settle after a responsive resize");
    QVERIFY2(boldCommand, "writer.bold must remain registered");
    QVERIFY2(appearance,
             "appearanceDialog must remain instantiated between UI tests");
    QCOMPARE(window->title(), QString("LibreOffice Modern"));
    QCOMPARE(about->property("text").toString(), QString("About"));
    QCOMPARE(status->property("text").toString(), QString("No document open"));
    QCOMPARE(emptyDocumentMessage->property("text").toString(),
             QString("Create a new Writer document, or open an ODT or DOCX file."));
    auto *emptyDocumentAccessible =
        QAccessible::queryAccessibleInterface(emptyDocumentMessage);
    QVERIFY(emptyDocumentAccessible);
    QCOMPARE(emptyDocumentAccessible->text(QAccessible::Name),
             emptyDocumentMessage->property("text").toString());
    auto *accessible = QAccessible::queryAccessibleInterface(appearanceButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Appearance"));
    QCOMPARE(classicFile->property("text").toString(), QString("File"));
    QCOMPARE(translatedBold(), QString("Bold"));
    pressRenderedButton(appearanceButton);
    QTRY_VERIFY(appearance->property("visible").toBool());
    auto *languageButton = findItem("uiLanguageButton");
    auto *accept = findItem("appearanceAccept");
    QVERIFY(languageButton && accept);
    QCOMPARE(appearance->property("title").toString(), QString("Appearance"));
    QCOMPARE(languageButton->property("text").toString(),
             QString("Language: English"));
    QCOMPARE(accept->property("text").toString(), QString("OK"));
    capture("i18n-en-dialog");

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(theme->property("languageCode").toString(), QString("zh_CN"));
    QTRY_COMPARE(openFile->property("text").toString(), QString::fromUtf8("打开文件"));
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern"));
    QTRY_COMPARE(about->property("text").toString(), QString::fromUtf8("关于"));
    QTRY_COMPARE(status->property("text").toString(),
                 QString::fromUtf8("未打开文档"));
    QTRY_COMPARE(emptyDocumentMessage->property("text").toString(),
                 QString::fromUtf8("新建 Writer 文档，或打开 ODT / DOCX 文件。"));
    QTRY_COMPARE(emptyDocumentAccessible->text(QAccessible::Name),
                 emptyDocumentMessage->property("text").toString());
    QTRY_COMPARE(appearance->property("title").toString(),
                 QString::fromUtf8("外观"));
    QTRY_COMPARE(languageButton->property("text").toString(),
                 QString::fromUtf8("语言：中文"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("确定"));
    QCOMPARE(accessible->text(QAccessible::Name), QString::fromUtf8("外观"));
    QCOMPARE(classicFile->property("text").toString(), QString::fromUtf8("文件"));
    QCOMPARE(translatedBold(), QString::fromUtf8("加粗"));
    QVERIFY(appearance->property("visible").toBool());
    capture("i18n-zh-dialog");

    QVERIFY(!uiLanguage->setLocale("unsupported_TEST"));
    QTRY_COMPARE(uiLanguage->locale(), QString("en"));
    QTRY_COMPARE(openFile->property("text").toString(), QString("Open File"));
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern"));
    QTRY_COMPARE(about->property("text").toString(), QString("About"));
    QTRY_COMPARE(appearance->property("title").toString(),
                 QString("Appearance"));
    QTRY_COMPARE(accept->property("text").toString(), QString("OK"));
    QCOMPARE(classicFile->property("text").toString(), QString("File"));
    QCOMPARE(translatedBold(), QString("Bold"));
    QMetaObject::invokeMethod(appearance, "close");

    auto *replaceDialog = window->findChild<QObject *>("literalReplaceDialog");
    QVERIFY(replaceDialog);
    QVERIFY(QMetaObject::invokeMethod(replaceDialog, "open"));
    QTRY_VERIFY(replaceDialog->property("visible").toBool());
    auto *replaceFindText = findItem("replaceFindText");
    auto *replaceClose = findItem("replaceClose");
    QTRY_VERIFY(replaceFindText && replaceClose);
    QCOMPARE(replaceDialog->property("title").toString(),
             QString("Find and Replace"));
    QCOMPARE(replaceClose->property("text").toString(), QString("Close"));
    auto *replaceAccessible =
        QAccessible::queryAccessibleInterface(replaceFindText);
    QVERIFY(replaceAccessible);
    QCOMPARE(replaceAccessible->text(QAccessible::Name), QString("Find"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(replaceDialog->property("title").toString(),
                 QString::fromUtf8("查找与替换"));
    QTRY_COMPARE(replaceClose->property("text").toString(),
                 QString::fromUtf8("关闭"));
    QCOMPARE(replaceAccessible->text(QAccessible::Name),
             QString::fromUtf8("查找"));
    capture("i18n-zh-replace-dialog");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(replaceDialog->property("title").toString(),
                 QString("Find and Replace"));
    QMetaObject::invokeMethod(replaceDialog, "close");

    const auto source = temporary.path() + "/i18n content owned.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             30000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    const auto documentWindowTitle =
        QFileInfo(source).fileName() +
        QString::fromUtf8(" — LibreOffice Modern Writer");
    QTRY_COMPARE(window->title(), documentWindowTitle);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->surroundingText().isEmpty());
    const auto documentText = session->surroundingText();
    const auto documentEpoch = session->documentEpoch();
    const auto textContextGeneration = session->textContextGeneration();
    const auto undoEnabled = commands->get("edit.undo")->enabled;
    const auto redoEnabled = commands->get("edit.redo")->enabled;
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(about->property("text").toString(), QString::fromUtf8("关于"));
    QTRY_COMPARE(window->title(), documentWindowTitle);
    QCOMPARE(session->surroundingText(), documentText);
    QCOMPARE(session->documentEpoch(), documentEpoch);
    QCOMPARE(session->textContextGeneration(), textContextGeneration);
    QCOMPARE(commands->get("edit.undo")->enabled, undoEnabled);
    QCOMPARE(commands->get("edit.redo")->enabled, redoEnabled);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->formatPaintbrushKnown(), 10000);
    QVERIFY(session->documentEpoch() > 0);
    QVERIFY(!session->setFormatPaintbrushActive(
        true, false, session->documentEpoch() - 1));
    QCOMPARE(session->error(),
             QString::fromUtf8("格式刷需要当前可写的原生状态"));
    QVERIFY(!session->insertDocument(QUrl::fromLocalFile(source),
                                     session->documentEpoch() - 1));
    QCOMPARE(session->documentInsertionError(),
             QString::fromUtf8("“文件中的文本”需要当前可写的文本光标。"));
    QVERIFY(!session->updateTableOfContents(
        session->documentEpoch() - 1, session->textContextGeneration()));
    QCOMPARE(session->tableOfContentsUpdateError(),
             QString::fromUtf8(
                 "目录更新需要当前可写的目录光标；请重新选择此操作"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern"));
  }
  void documentSwitchReclampsViewport() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    const auto large = temporary.path() + "/viewport-large.odt";
    const auto small = temporary.path() + "/viewport-small.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), large));
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                           .dir().filePath("formatting validation.odt"), small));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(large));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->setZoom(3);
    document->setScrollY(1e8);
    document->setScrollX(1e8);
    QVERIFY(document->scrollY() > 10000 && document->scrollX() > 0);
    findItem("classic-menu-0")->forceActiveFocus();
    QTRY_VERIFY(!document->hasActiveFocus());
    session->open(QUrl::fromLocalFile(small));
    QCOMPARE(document->scrollY(), 0.);
    QCOMPARE(document->scrollX(), 0.);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    QVERIFY(document->scrollY() <= qMax(0., document->contentHeight() - document->height()));
    QVERIFY(!document->hasActiveFocus());
    capture("writer-document-switch-viewport");
    document->setZoom(1);
  }
  void classicFullScreenShellWorkflow() {
    if (QGuiApplication::platformName() == QStringLiteral("offscreen"))
      QSKIP("Covered by the registered private-Wayland design-lab-fullscreen gate");
    configure(0, 0, false, false, "en");
    window->showNormal();
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("inspectorOpen", true);
    QTRY_COMPARE(window->visibility(), QWindow::Windowed);

    auto *chrome = findItem("classicChrome");
    auto *status = findItem("statusBar");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *sidebar = findItem("classicSidebar");
    auto *rail = findItem("classicSidebarRail");
    auto *fullScreenBar = findItem("classicFullScreenToolbar");
    QVERIFY(chrome && status && ruler && sidebar && rail && fullScreenBar);
    auto cleanup = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        if (menu->property("visible").toBool())
          QMetaObject::invokeMethod(menu, "close");
      window->showNormal();
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    QVERIFY(chrome->isVisible() && status->isVisible()
            && ruler->isVisible() && sidebar->isVisible()
            && rail->isVisible());
    QVERIFY(!fullScreenBar->isVisible());

    auto *viewMenu = findItem("classic-menu-2");
    QVERIFY(viewMenu && viewMenu->isVisible() && viewMenu->isEnabled());
    auto *viewAccessible = QAccessible::queryAccessibleInterface(viewMenu);
    QVERIFY(viewAccessible && viewAccessible->actionInterface());
    viewAccessible->actionInterface()->doAction(
        QAccessibleActionInterface::pressAction());
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("View"));
    // Writer 25.8.3.2 menubar.xml places Full Screen at View order 31.
    // Positioning the virtualized ListView at the authoritative source order
    // avoids relying on which delegates happened to be instantiated above it.
    constexpr int fullScreenIndex = 31;
    QVERIFY(list->property("count").toInt() > fullScreenIndex);
    list->setProperty("currentIndex", fullScreenIndex);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, fullScreenIndex),
        Q_ARG(int, 0)));
    list->forceActiveFocus();
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>())
                && entry->objectName() ==
                       "classic-menu-entry-.uno:FullScreen"
                && entry->isVisible() && entry->isEnabled());
    auto *shortcut = findItem("classic-menu-shortcut-.uno:FullScreen");
    QVERIFY(shortcut);
    QCOMPARE(shortcut->property("text").toString(),
             QString("Ctrl+Shift+J"));
    QVERIFY(shortcut->isVisible());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             QString("Full Screen"));

    // The long View menu virtualizes this low row.  Preserve its rendered
    // window and scene point before the click; pressRenderedButton() grabs an
    // extra frame, which can recycle the delegate before mouse delivery.
    auto *entryWindow = entry->window();
    QVERIFY(entryWindow);
    const auto entryCenter = entry->mapToScene(
        QPointF(entry->width() / 2, entry->height() / 2)).toPoint();
    QTest::mouseClick(entryWindow, Qt::LeftButton, {}, entryCenter);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
    // Wayland reports visibility before delivering the fullscreen surface
    // configure. The exit button is right-aligned in the new geometry.
    QVERIFY(window->screen());
    QTRY_COMPARE(window->size(), window->screen()->size());
    QTRY_COMPARE(QGuiApplication::focusWindow(),
                 static_cast<QWindow *>(window));
    QVERIFY(window->property("classicFullScreen").toBool());
    QTRY_VERIFY(fullScreenBar->isVisible());
    QVERIFY(!chrome->isVisible() && !status->isVisible()
            && !ruler->isVisible() && !sidebar->isVisible()
            && !rail->isVisible());
    auto *exit = findItem("classicFullScreenExit");
    QVERIFY(exit && exit->isVisible() && exit->isEnabled());
    auto *exitAccessible = QAccessible::queryAccessibleInterface(exit);
    QVERIFY(exitAccessible && !exitAccessible->state().disabled);
    QCOMPARE(exitAccessible->text(QAccessible::Name),
             QString("Exit Full Screen"));
    capture("classic-full-screen-shell");

    QSignalSpy exitClicked(exit, SIGNAL(clicked()));
    QVERIFY(exitClicked.isValid());
    pressRenderedButton(exit);
    QCOMPARE(exitClicked.size(), 1);
    QTRY_COMPARE(window->visibility(), QWindow::Windowed);
    QVERIFY(!window->property("classicFullScreen").toBool());
    QTRY_VERIFY(chrome->isVisible() && status->isVisible());
    QVERIFY(window->property("inspectorOpen").toBool());
    QVERIFY(window->property("classicStatusBarVisible").toBool());
    QVERIFY(window->property("classicHorizontalRulerVisible").toBool());
    if (window->property("classicDesktopSurface").toBool())
      QTRY_VERIFY(ruler->isVisible() && sidebar->isVisible()
                  && rail->isVisible());
    else
      QTRY_VERIFY(!ruler->isVisible() && !sidebar->isVisible()
                  && !rail->isVisible());
    QVERIFY(!fullScreenBar->isVisible());

    // The official accelerator must be a complete round trip too, not just
    // decorative menu text.
    // Visibility alone does not establish keyboard focus on Wayland. Wait
    // for the shortcut's window to actually receive keyboard input.
    QTRY_COMPARE(QGuiApplication::focusWindow(),
                 static_cast<QWindow *>(window));
    QVERIFY(!window->grabWindow().isNull());
    QTest::keyClick(window, Qt::Key_J,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
    // QWindow visibility changes before Wayland applies the new surface size.
    // Leave fullscreen only after that configure has reached the Qt window.
    QVERIFY(window->screen());
    QTRY_COMPARE(window->size(), window->screen()->size());
    QTRY_COMPARE(QGuiApplication::focusWindow(),
                 static_cast<QWindow *>(window));
    QVERIFY(!window->grabWindow().isNull());
    QTest::keyClick(window, Qt::Key_J,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(window->visibility(), QWindow::Windowed);
  }
  void cleanupTestCase() {
    QString err;
    const bool ok = harness.cleanup(true, designLabSourceCommit(), {}, &err);
    session = nullptr;
    commands = nullptr;
    search = nullptr;
    recentDocuments = nullptr;
    uiLanguage = nullptr;
    engine = nullptr;
    theme = nullptr;
    window = nullptr;
    QVERIFY2(ok, qPrintable(err));
  }
};

int main(int argc, char **argv) {
  QQuickStyle::setStyle("Basic");
  QGuiApplication app(argc, argv);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("ClassicViewSidebarStatusUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicViewSidebarStatusUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicViewSidebarStatusUiTests.moc"
