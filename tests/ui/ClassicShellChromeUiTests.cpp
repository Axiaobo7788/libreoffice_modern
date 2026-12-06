// Classic UI shell chrome, design fixtures, contrast, menus, toolbars & publish-evidence owner.
#include "tests/support/ClassicUiHarness.h"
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
#include <QProcess>
#include <QQmlComponent>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScreen>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include "tests/support/WorkerSessionHarness.h"
#include "tests/ui/ClassicToolbarInspection.h"

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicShellChromeUiTests : public QObject {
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
  void checkToolbarGroups(const QString &name, const QStringList &after) {
    lm::test::ui::checkToolbarGroups(harness, name, after);
  }
  void checkOfficialToolbarGroups() {
    lm::test::ui::checkOfficialToolbarGroups(harness);
  }
  void checkToolbarIcons(const QString &toolbar, const QString &inventory,
                         int expectedRendered,
                         int expectedInventory = -1) {
    lm::test::ui::checkToolbarIcons(harness, toolbar, inventory,
                                    expectedRendered, expectedInventory);
  }
  void checkStandardIcons() { lm::test::ui::checkStandardIcons(harness); }
  void checkFormattingIcons() { lm::test::ui::checkFormattingIcons(harness); }
  void checkChangesIcons() { lm::test::ui::checkChangesIcons(harness); }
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
  void fixtureBoundaryAndStates() {
    QVERIFY(!window->property("inspectorOpen").toBool());
    QVERIFY(!window->property("designMode").toBool());
    QVERIFY(!session->ready());
    auto *header = findItem("developmentHeader");
    auto *tabs = findItem("developmentDocumentTabs");
    auto *navigation = findItem("developmentNavigation");
    auto *chrome = findItem("classicChrome");
    QVERIFY(header && tabs && navigation && chrome);
    window->setProperty("developmentToolsVisible", false);
    QTRY_VERIFY(!header->isVisible());
    QTRY_VERIFY(!tabs->isVisible());
    QTRY_VERIFY(!navigation->isVisible());
    QTRY_COMPARE(chrome->mapToScene(QPointF()).y(), 0.0);
    capture("classic-production-shell");
    window->setProperty("developmentToolsVisible", true);
    QTRY_VERIFY(header->isVisible());
    QTRY_VERIFY(tabs->isVisible());
    QTRY_VERIFY(navigation->isVisible());
    auto *bold = findItem("tool-writer.bold");
    QVERIFY(bold);
    QVERIFY(!bold->isEnabled());
    click("designLabEntry");
    QTRY_VERIFY(window->property("designMode").toBool());
    auto *fixture = window->findChild<QQuickItem *>("fixtureText");
    QVERIFY(fixture);
    auto *iface = QAccessible::queryAccessibleInterface(fixture);
    QVERIFY(iface);
    QVERIFY(iface->text(QAccessible::Name).contains("fixture"));
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    for (int scenario = 0; scenario < 8; ++scenario) {
      click(QString("scenario-%1").arg(scenario));
      QCOMPARE(window->property("designScenario").toInt(), scenario);
      QVERIFY(!window->property("inspectorOpen").toBool());
      capture(QString("scenario-%1").arg(scenario));
    }
    QCOMPARE(
        triggered.size(),
        0); // fixture changes cannot invoke unimplemented Writer operations
    QCOMPARE(session->engineProcessId(), qint64(0));
    window->setProperty("designScenario", 1);
    QTest::qWait(25);
    click("fixtureSelectionButton");
    QTRY_VERIFY(!fixture->property("selectedText").toString().isEmpty());
    QVERIFY(fixture->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY(window->activeFocusItem());
    QVERIFY(window->activeFocusItem() != fixture);
    auto *font = findItem("fixtureFontPicker");
    QVERIFY(font);
    font->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    auto *design = window->findChild<QQuickItem *>("designLab");
    QVERIFY(design);
    QTRY_COMPARE(design->property("fixtureFont").toString(),
                 QString("Liberation Sans"));
    click("fixtureColorPicker");
    QTest::qWait(25);
    click("fixtureColorPicker-color-2");
    QTRY_COMPARE(design->property("fixtureColor").value<QColor>(),
                 QColor("#a32c28"));
    auto *selectionButton = findItem("fixtureSelectionButton");
    QVERIFY(selectionButton);
    const auto point = selectionButton
                           ->mapToScene(QPointF(selectionButton->width() / 2,
                                                selectionButton->height() / 2))
                           .toPoint();
    QTest::mouseMove(window, point);
    QTRY_VERIFY(selectionButton->property("hovered").toBool());
    capture("fixture-hover", true);
    QTest::mousePress(window, Qt::LeftButton, {}, point);
    QVERIFY(selectionButton->property("down").toBool());
    capture("fixture-pressed", true);
    QTest::mouseRelease(window, Qt::LeftButton, {}, point);
    QVERIFY(!selectionButton->property("down").toBool());
    selectionButton->forceActiveFocus();
    capture("fixture-focus");
    capture("fixture-selection-font-color");
    window->setProperty("designScenario", 4);
    QTest::qWait(25);
    click("fixtureNavigatorToggle");
    click("fixtureInspectorToggle");
    QVERIFY(design->property("navigatorOpen").toBool());
    QVERIFY(design->property("inspectorOpen").toBool());
    capture("fixture-panels-open");
    auto *inspectorFont = findItem("fixtureInspectorFontPicker");
    QVERIFY(inspectorFont);
    QCOMPARE(inspectorFont->property("currentText").toString(),
             QString("Liberation Sans"));
    QCOMPARE(findItem("fixtureColorPicker")
                 ->property("selectedColor")
                 .value<QColor>(),
             QColor("#a32c28"));
    QCOMPARE(triggered.size(), 0);
    window->setProperty("designScenario", 2);
    QTest::qWait(25);
    QVERIFY(!window->property("inspectorOpen").toBool());
  }
  void themesSizesAndContrast() {
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 7);
    const QList<QSize> sizes{{1440, 900}, {1280, 800}, {800, 800}, {390, 760}};
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true})
          for (const auto &size : sizes)
            for (const auto &language : {QString("en"), QString("zh")}) {
              configure(skin, density, dark, false, language);
              window->resize(size);
              QTest::qWait(10);
              const auto fg = theme->property("foreground").value<QColor>(),
                         bg = theme->property("surface").value<QColor>();
              QVERIFY(ratio(fg, bg) >= 4.5);
              QVERIFY(ratio(theme->property("muted").value<QColor>(), bg) >=
                      4.5);
              QVERIFY(ratio(theme->property("accent").value<QColor>(), bg) >=
                      3);
              QVERIFY(ratio(theme->property("outline").value<QColor>(), bg) >=
                      3);
              QVERIFY(ratio(fg, theme->property("selected").value<QColor>()) >=
                      4.5);
              QVERIFY(ratio(theme->property("errorColor").value<QColor>(),
                            bg) >= 4.5);
              QVERIFY(ratio(theme->property("warningColor").value<QColor>(),
                            bg) >= 4.5);
              if (density == 2)
                QCOMPARE(theme->property("targetHeight").toInt(), 48);
              auto *canvas = window->findChild<QQuickItem *>("fixtureCanvas");
              QVERIFY(canvas);
              QVERIFY(canvas->width() >= 100);
              QVERIFY(canvas->height() >= 150);
              auto *entry = window->findChild<QQuickItem *>("designLabEntry");
              QVERIFY(entry);
              const auto rect = entry->mapRectToScene(
                  QRectF(0, 0, entry->width(), entry->height()));
              QVERIFY(rect.left() >= 0 && rect.right() <= window->width() + 1);
              checkLabels(window->contentItem());
              capture(QString("skin-%1-density-%2-dark-%3-%4x%5-%6")
                          .arg(skin)
                          .arg(density)
                          .arg(dark)
                          .arg(size.width())
                          .arg(size.height())
                          .arg(language));
            }
    for (bool dark : {false, true}) {
      configure(0, 2, dark, true, "zh");
      QVERIFY(ratio(theme->property("foreground").value<QColor>(),
                    theme->property("surface").value<QColor>()) >= 4.5);
      QVERIFY(ratio(theme->property("accent").value<QColor>(),
                    theme->property("surface").value<QColor>()) >= 3);
      capture(QString("high-contrast-%1").arg(dark));
    }
    configure(0, 0, false, false, "en", 2);
    capture("follow-system");
  }
  void popupKeyboardAndFocus() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    const auto designMode = window->property("designMode");
    const auto scaleMode = window->property("scaleMode");
    const auto scenario = window->property("designScenario");
    const auto restoreFixture = qScopeGuard([&] {
      window->setProperty("designScenario", scenario);
      window->setProperty("scaleMode", scaleMode);
      window->setProperty("designMode", designMode);
    });
    window->setProperty("designMode", true);
    window->setProperty("scaleMode", false);
    window->setProperty("designScenario", 1);
    QQuickItem *colorPicker = nullptr;
    QTRY_VERIFY((colorPicker = findItem("fixtureColorPicker")) &&
                colorPicker->isVisible());
    colorPicker->forceActiveFocus();
    QTRY_VERIFY(colorPicker->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(window->activeFocusItem() &&
                window->activeFocusItem()->objectName().startsWith(
                    "fixtureColorPicker-color-"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(colorPicker->hasActiveFocus());
    auto *dialog = window->findChild<QObject *>("designSpecimenDialog");
    QVERIFY(dialog);
    QMetaObject::invokeMethod(dialog, "open");
    QTRY_VERIFY(dialog->property("visible").toBool());
    capture("dialog-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    QMetaObject::invokeMethod(palette, "open");
    QTRY_VERIFY(palette->property("visible").toBool());
    auto *field = window->findChild<QQuickItem *>("paletteSearch");
    QVERIFY(field);
    QTRY_VERIFY(field->hasActiveFocus());
    capture("palette-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!palette->property("visible").toBool());
    QVERIFY(!session->ready());
    QVERIFY(!commands->get("writer.bold")->enabled);
  }
  void classicReferenceStructureAndSizes() {
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = window->findChild<QQuickItem *>("classicChrome");
    QVERIFY(chrome);
    const auto menus =
        chrome->property("menus").value<QJSValue>().toVariant().toList();
    QCOMPARE(menus.size(), 11);
    const QStringList officialMenus{
        ".uno:PickList",   ".uno:EditMenu",       ".uno:ViewMenu",
        ".uno:InsertMenu", ".uno:FormatMenu",     ".uno:FormatStylesMenu",
        ".uno:TableMenu",  ".uno:FormatFormMenu", ".uno:ToolsMenu",
        ".uno:WindowList", ".uno:HelpMenu"};
    for (int i = 0; i < menus.size(); ++i)
      QCOMPARE(menus[i].toMap().value("uno").toString(), officialMenus[i]);
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true})
          for (const auto size : {QSize(1440, 900), QSize(1280, 800),
                                  QSize(800, 800), QSize(390, 760)})
            for (const auto language : {QString("en"), QString("zh")}) {
              configure(skin, density, dark, false, language);
              window->resize(size);
              QTest::qWait(15);
              auto *menubar = findItem("classicMenubar");
              auto *standard = findItem("classicStandardToolbar");
              auto *format = findItem("classicFormatToolbar");
              auto *canvas = window->findChild<QQuickItem *>("fixtureCanvas");
              QVERIFY(menubar && standard && format && canvas);
              QVERIFY(standard->isVisible() && format->isVisible());
              QVERIFY(format->mapToScene(QPointF()).y() >=
                      standard->mapToScene(QPointF()).y() + standard->height());
              QVERIFY(canvas->mapToScene(QPointF()).y() >=
                      format->mapToScene(QPointF()).y() + format->height());
              QVERIFY(canvas->width() >= 100 && canvas->height() >= 150);
              QQuickItem *scroll = nullptr, *footer = nullptr;
              for (auto *item : canvas->childItems())
                if (item->property("availableHeight").isValid())
                  scroll = item;
              for (auto *item : canvas->findChildren<QQuickItem *>()) {
                const auto text = item->property("text").toString();
                if (text.startsWith("LIVE COMMANDS:") ||
                    text.startsWith(QString::fromUtf8("真实命令：")))
                  footer = item;
              }
              QVERIFY(scroll && footer);
              auto *flick = scroll->property("contentItem").value<QQuickItem *>();
              QVERIFY(flick);
              const auto bottom = qMax(
                  0., scroll->property("contentHeight").toDouble() -
                          scroll->property("availableHeight").toDouble());
              // Long explanatory text may scroll, but every line must be
              // reachable on tablet/phone at every density and language.
              flick->setProperty("contentY", bottom);
              QTest::qWait(1);
              QVERIFY(footer->mapToItem(canvas, QPointF()).y() >= 0);
              QVERIFY(footer->mapToItem(canvas, QPointF(0, footer->height()))
                          .y() <= canvas->height());
              flick->setProperty("contentY", 0.);
              const bool narrow = chrome->property("narrow").toBool();
              const int required =
                  chrome->property("fullMenuRequiredWidth").toInt();
              QCOMPARE(narrow, size.width() < required);
              auto *collapsedMenu = findItem("classicCollapsedMenu");
              QVERIFY(collapsedMenu && collapsedMenu->isVisible() == narrow);
              if (!narrow) {
                auto *lastMenu = findItem("classic-menu-10");
                QVERIFY(lastMenu && lastMenu->isVisible());
                QVERIFY(!lastMenu->property("labelClipped").toBool());
                QVERIFY(lastMenu->mapToItem(
                                     menubar,
                                     QPointF(lastMenu->width(), 0)).x()
                        <= menubar->width());
              }
              checkLabels(window->contentItem());
              checkStandardIcons();
              checkFormattingIcons();
              checkOfficialToolbarGroups();
              capture(QString("classic-skin-%1-density-%2-dark-%3-%4x%5-%6")
                          .arg(skin)
                          .arg(density)
                          .arg(dark)
                          .arg(size.width())
                          .arg(size.height())
                          .arg(language));
            }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    QQuickItem *editMenu = nullptr;
    // The phone-to-desktop transition replaces ListView delegates. Resolve
    // the currently rendered instance on every settle attempt instead of
    // retaining the detached phone delegate.
    QTRY_VERIFY((editMenu = findItem("classic-menu-1")) &&
                editMenu->isVisible() && editMenu->isEnabled());
    pressRenderedButton(editMenu);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("visible").toBool());
    QVERIFY(menu->property("x").toReal() >= 0 &&
            menu->property("y").toReal() >= 0);
    QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <=
            window->width());
    QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <=
            window->height());
    capture("classic-menu-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    window->setProperty("inspectorOpen", true);
    capture("classic-inspector");
    auto *sidebar = window->findChild<QQuickItem *>(
        "classicSidebar", Qt::FindChildrenRecursively);
    // The live and fixture panels are distinct objects; select the visible one.
    for (auto *candidate : window->findChildren<QQuickItem *>("classicSidebar"))
      if (candidate->isVisible())
        sidebar = candidate;
    QVERIFY(sidebar && sidebar->isVisible());
    auto *canvas = findItem("fixtureCanvas");
    QVERIFY(sidebar->mapToScene(QPointF()).x() >=
            canvas->mapToScene(QPointF(canvas->width(), 0)).x());
    QVERIFY(sidebar->mapToScene(QPointF(sidebar->width(), 0)).x() <=
            window->width());
    sidebar->setProperty("deck", 3);
    capture("classic-navigator");
    window->setProperty("inspectorOpen", false);
  }
  void classicStandardIconStates() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *open = findItem("classic-reference-.uno:OpenFromWriter");
    auto *save = findItem("tool-file.save");
    auto *print = findItem("classic-reference-.uno:Print");
    auto *fontColor = findItem("classic-reference-.uno:Color");
    QVERIFY(open && save && print && fontColor);
    QVERIFY(open->isEnabled());
    QVERIFY(!save->isEnabled() && !print->isEnabled());
    QQuickItem *fileMenu = nullptr;
    // The preceding status-bar workflow performs a real en/zh_CN/en
    // retranslation. Menu delegates are therefore recreated on the next
    // polish cycle; require the current rendered delegate rather than
    // assuming that the old Repeater instance survived translation.
    QTRY_VERIFY((fileMenu = findItem("classic-menu-0")) &&
                fileMenu->isVisible());
    for (auto *button : {open, save, print, fontColor, fileMenu}) {
      QVERIFY(button->property("flatWhenIdle").toBool());
      QVERIFY(!button->property("chromeEmphasized").toBool());
      QCOMPARE(QQmlProperty(button, "background.color").read().value<QColor>(),
               QColor(Qt::transparent));
      QCOMPARE(QQmlProperty(button, "background.border.width").read().toInt(),
               0);
    }
    checkStandardIcons();
    checkFormattingIcons();
    open->forceActiveFocus();
    QTRY_VERIFY(open->hasActiveFocus());
    QVERIFY(open->property("chromeEmphasized").toBool());
    QVERIFY(QQmlProperty(open, "background.border.color")
                .read().value<QColor>().alpha() > 0);
    QVERIFY(QQmlProperty(open, "background.border.width").read().toInt() > 0);
    capture("classic-icon-focus");
    const auto center = open->mapToScene(QPointF(open->width()/2, open->height()/2)).toPoint();
    QTest::mouseMove(window, center);
    QTRY_VERIFY(open->property("hovered").toBool());
    const auto hoverColor = QQmlProperty(open, "background.color")
                                .read().value<QColor>();
    QVERIFY(hoverColor.alpha() > 0);
    capture("classic-icon-hover", true);
    QTest::mousePress(window, Qt::LeftButton, {}, center);
    QTRY_VERIFY(open->property("down").toBool());
    const auto pressedColor = QQmlProperty(open, "background.color")
                                  .read().value<QColor>();
    QVERIFY(pressedColor.alpha() > 0);
    QVERIFY(pressedColor != hoverColor);
    capture("classic-icon-pressed", true);
    // Release outside the trigger to avoid opening the file chooser.
    QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(15, 740));
    QTRY_VERIFY(!open->property("down").toBool());
    for (bool dark : {false, true}) {
      configure(0, 0, dark, true, "en");
      checkStandardIcons();
      checkFormattingIcons();
      capture(QString("classic-icon-high-contrast-%1").arg(dark));
    }
    configure(0, 0, false, false, "en");
  }
  void classicToolbarSeparators() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    QTest::qWait(20);
    checkOfficialToolbarGroups();
    capture("classic-separators");
  }
  void classicToolbarOverflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto restore = qScopeGuard([&] {
      QTest::keyClick(window, Qt::Key_Escape);
      window->resize(1280, 800);
    });
    const auto checkOverflow = [&](const QString &toolbarName,
                                   const QString &buttonName) {
      auto *bar = findItem(toolbarName);
      auto *button = bar ? findItem(buttonName, bar->parentItem()) : nullptr;
      QVERIFY(bar && button);
      const auto menuVisible = [&]() {
        return button->property("overflowMenuOpen").toBool();
      };
      QTRY_VERIFY(button->isVisible());
      QTRY_VERIFY(button->mapToScene(
                               QPointF(button->width() / 2,
                                       button->height() / 2))
                           .x() < window->width());
      // The preceding responsive test finishes at phone width and queues its
      // cleanup resize. Wait for this delegate to reach the requested desktop
      // geometry before snapshotting which commands are clipped.
      QTRY_COMPARE(qRound(bar->parentItem()->width()), window->width());
      QTRY_COMPARE(qRound(bar->width()),
                   window->width() - qRound(button->width()));
      // The band can have the new width before its Loader children are
      // positioned. Measure clipping from the rendered toolbar.
      QVERIFY(!window->grabWindow().isNull());
      QVERIFY(bar->property("contentWidth").toReal() > bar->width());
      QVERIFY(!findItem(toolbarName == "classicStandardToolbar"
                            ? "classicStandardScrollbar"
                            : "classicFormatScrollbar"));

      QStringList expected;
      for (auto *loader : toolbarEntries(bar)) {
        const auto entry = toolbarEntry(loader);
        if (loader->property("clipped").toBool()) {
          auto *item = loader->property("item").value<QQuickItem *>();
          QVERIFY(item && !item->isVisible());
          if (!entry.value("separator").toBool())
            expected.append(entry.value("uno").toString());
        }
      }
      QVERIFY(!expected.isEmpty());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("More commands"));

      QSignalSpy clicked(button, SIGNAL(clicked()));
      pressRenderedButton(button);
      QTRY_COMPARE(clicked.size(), 1);
      QTRY_VERIFY(menuVisible());
      QCOMPARE(button->property("overflowMenuTitle").toString(),
               QString("More commands"));
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(popup);
      QVERIFY(popup->property("toolbarOverflowPresentation").toBool());
      QVERIFY2(popup->property("width").toReal() <= 280.0,
               "Toolbar overflow must use compact menu chrome");
      QVERIFY2(popup->property("height").toReal() < 300.0,
               "Toolbar overflow must size to its command rows");
      QVERIFY(popup->property("height").toReal() <= 288.0);
      auto *header = findItem("classicMenuHeader");
      auto *footer = findItem("classicMenuFooter");
      QVERIFY(header && footer);
      QVERIFY(!header->isVisible());
      QVERIFY(!footer->isVisible());
      QVERIFY2(popup->property("y").toReal()
                   >= button->mapToItem(window->contentItem(),
                                        QPointF(0, button->height()))
                          .y()
                       - 1.0,
               "Toolbar overflow must open below its toolbar anchor");
      QTRY_COMPARE(scriptVariant(button->property("overflowMenuItems"))
                       .toList()
                       .size(),
                   expected.size());
      QStringList actual;
      for (const auto &value :
           scriptVariant(button->property("overflowMenuItems")).toList()) {
        const auto entry = value.toMap();
        QVERIFY(!entry.value("separator").toBool());
        actual.append(entry.value("uno").toString());
      }
      QVERIFY2(actual == expected,
               qPrintable(QStringLiteral("Overflow entries differ for %1: "
                                         "actual=[%2], expected=[%3]")
                              .arg(buttonName, actual.join(", "),
                                   expected.join(", "))));
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      const auto contentHeight = menuList->property("contentHeight").toReal();
      if (contentHeight > menuList->height()) {
        // A wider official selector allocation moves more tail commands into
        // overflow. The compact popup must scroll without dropping them.
        QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtEnd"));
        const auto overflowItems =
            scriptVariant(button->property("overflowMenuItems")).toList();
        const auto lastEntry = overflowItems.constLast().toMap();
        const auto lastIdentity = !lastEntry.value("menuId").toString().isEmpty()
            ? lastEntry.value("menuId").toString()
            : !lastEntry.value("registryId").toString().isEmpty()
            ? lastEntry.value("registryId").toString()
            : lastEntry.value("uno").toString();
        const auto lastName = "classic-menu-entry-" + lastIdentity;
        QQuickItem *last = nullptr;
        QTRY_VERIFY((last = findItem(lastName, menuList)) &&
                    last->isVisible());
        const auto top = last->mapToItem(menuList, QPointF()).y();
        const auto bottom =
            last->mapToItem(menuList, QPointF(0, last->height())).y();
        QVERIFY(top >= -1.0 && bottom <= menuList->height() + 1.0);
        menuList->setProperty("contentY", 0.0);
      }
      if (buttonName == "classicFormatOverflow") {
        const QHash<QString, QString> contextualNames = {
            {"classic-menu-entry-writer.indentIncrease", "Increase Indent"},
            {"classic-menu-entry-writer.indentDecrease", "Decrease Indent"},
            {"classic-menu-entry-writer.paragraphSpacingIncrease",
             "Increase Paragraph Spacing"},
            {"classic-menu-entry-writer.paragraphSpacingDecrease",
             "Decrease Paragraph Spacing"},
        };
        for (auto it = contextualNames.cbegin();
             it != contextualNames.cend(); ++it) {
          auto *entry = findItem(it.key());
          QVERIFY(entry && entry->isVisible());
          auto *entryAccessible =
              QAccessible::queryAccessibleInterface(entry);
          QVERIFY(entryAccessible);
          QCOMPARE(entryAccessible->text(QAccessible::Name), it.value());
        }
      }
      capture(buttonName + "-menu");
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!menuVisible());
      QTRY_VERIFY(button->hasActiveFocus());

      QTest::keyClick(window, Qt::Key_Return);
      QTRY_VERIFY(menuVisible());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!menuVisible());
    };
    checkOverflow("classicStandardToolbar", "classicStandardOverflow");
    checkOverflow("classicFormatToolbar", "classicFormatOverflow");
  }
  void classicToolbarSeparatorEdges_data() {
    QTest::addColumn<QStringList>("input");
    QTest::addColumn<QStringList>("expected");
    QTest::newRow("empty") << QStringList{} << QStringList{};
    QTest::newRow("only-separators") << QStringList{"|", "|"}
                                     << QStringList{};
    QTest::newRow("hidden-only") << QStringList{"|", "!bold", "|"}
                                 << QStringList{};
    QTest::newRow("single-command") << QStringList{"bold"}
                                    << QStringList{"bold"};
    QTest::newRow("leading-trailing") << QStringList{"|", "bold", "|", "|"}
                                      << QStringList{"bold"};
    QTest::newRow("consecutive") << QStringList{"bold", "|", "|", "italic"}
                                 << QStringList{"bold", "|", "italic"};
    QTest::newRow("hidden-command-group")
        << QStringList{"|", "bold", "|", "!open", "|", "italic", "|"}
        << QStringList{"bold", "|", "italic"};
    QTest::newRow("hidden-separator") << QStringList{"bold", "!|", "italic"}
                                      << QStringList{"bold", "italic"};
    QTest::newRow("no-invented-boundary")
        << QStringList{"bold", "fixture", "italic"}
        << QStringList{"bold", "fixture", "italic"};
    QTest::newRow("disabled-command-preserved")
        << QStringList{"open", "|", "bold", "|", "fixture"}
        << QStringList{"open", "|", "bold", "|", "fixture"};
  }
  void classicToolbarSeparatorEdges() {
    QFETCH(QStringList, input);
    QFETCH(QStringList, expected);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *bar = findItem("classicFormatToolbar");
    auto *standard = findItem("classicStandardToolbar");
    QVERIFY(bar && standard);
    const auto original = bar->property("modelData");
    const auto reference = scriptVariant(original).toList();
    const auto restore = qScopeGuard([&] {
      bar->setProperty("modelData", original);
    });
    QMap<QString, QVariantMap> definitions;
    for (const auto &value : reference) {
      const auto entry = value.toMap();
      if (entry.value("uno") == ".uno:Bold") definitions["bold"] = entry;
      if (entry.value("uno") == ".uno:Italic") definitions["italic"] = entry;
      if (entry.value("uno") == ".uno:StyleApply") definitions["fixture"] = entry;
      if (entry.value("separator").toBool()) definitions["|"] = entry;
    }
    for (const auto &value : scriptVariant(standard->property("modelData")).toList())
      if (value.toMap().value("uno") == ".uno:OpenFromWriter")
        definitions["open"] = value.toMap();
    QCOMPARE(definitions.size(), 5);
    QVariantList fixture;
    for (auto token : input) {
      const bool hidden = token.startsWith('!');
      if (hidden) token.remove(0, 1);
      auto entry = definitions.value(token);
      entry["visible"] = !hidden;
      fixture.append(entry);
    }
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QVERIFY(bar->setProperty("modelData", QVariant::fromValue(
        engine->toScriptValue(fixture))));
    QTRY_COMPARE(toolbarEntries(bar).size(), expected.size());
    QStringList actual;
    for (auto *loader : toolbarEntries(bar)) {
      QCOMPARE(loader->property("status").toInt(), 1);
      QVERIFY(loader->property("item").value<QQuickItem *>());
      const auto entry = toolbarEntry(loader);
      if (entry.value("separator").toBool()) actual.append("|");
      else {
        QString token;
        for (const auto &key : {QString("bold"), QString("italic"),
                               QString("fixture"), QString("open")})
          if (definitions[key].value("uno") == entry.value("uno")) token = key;
        QVERIFY(!token.isEmpty());
        actual.append(token);
      }
    }
    QCOMPARE(actual, expected);
    QCOMPARE(scriptVariant(bar->property("modelData")).toList(),
             fixture); // Normalization cannot rewrite its input.
    QCOMPARE(triggered.size(), 0);
    capture(QString("classic-separator-edge-%1").arg(QTest::currentDataTag()));
  }
  void classicCompactToolbarGeometry() {
    const auto previousStyle = window->property("classicStyleSelection");
    const bool previousDevelopmentTools =
        window->property("developmentToolsVisible").toBool();
    const bool previousDesignMode = window->property("designMode").toBool();
    const bool previousScaleMode = window->property("scaleMode").toBool();
    auto restore = qScopeGuard([&] {
      if (session->ready())
        session->close(true);
      window->setProperty("classicStyleSelection", previousStyle);
      window->setProperty("developmentToolsVisible", previousDevelopmentTools);
      window->setProperty("designMode", previousDesignMode);
      window->setProperty("scaleMode", previousScaleMode);
    });
    configure(0, 0, false, false, "en");
    QVERIFY(window->setProperty("classicStyleSelection", QStringLiteral("breeze")));
    window->resize(1280, 800);
    window->setProperty("scaleMode", false);
    window->setProperty("designMode", false);
    window->setProperty("developmentToolsVisible", false);
    const auto owned = temporary.path() + "/compact toolbar geometry.odt";
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("formatting validation.odt");
    QVERIFY(QFile::copy(source, owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    auto *menubar = findItem("classicMenubar", chrome);
    auto *standard = findItem("classicStandardToolbar", chrome);
    auto *format = findItem("classicFormatToolbar", chrome);
    auto *canvas = findItem("documentCanvas");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(menubar && standard && format && canvas && ruler && document);
    QTRY_VERIFY(chrome->isVisible() && menubar->isVisible() &&
                standard->isVisible() && format->isVisible() &&
                canvas->isVisible() && ruler->isVisible());
    QCOMPARE(document->documentTopMargin(), 0.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 0.0);
    window->setProperty("layoutMode", 1);
    QTRY_COMPARE(document->documentTopMargin(), 16.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 16.0);
    window->setProperty("layoutMode", 0);
    QTRY_COMPARE(document->documentTopMargin(), 0.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 0.0);
    QTRY_COMPARE(chrome->height(), 104.0);
    QCOMPARE(chrome->property("bandPadding").toInt(), 2);
    QCOMPARE(chrome->property("bandHeight").toInt(), 32);
    QCOMPARE(menubar->height(), 32.0);
    QCOMPARE(standard->height(), 36.0);
    QCOMPARE(format->height(), 36.0);
    QTRY_COMPARE(menubar->mapToScene(QPointF()).y(), 0.0);
    QCOMPARE(canvas->mapToScene(QPointF()).y(), 104.0);
    QTRY_COMPARE(ruler->height(), 26.0); // The ruler follows its own font and insets.
    QCOMPARE(document->mapToScene(QPointF()).y(), 130.0);

    for (auto *bar : {standard, format}) {
      for (auto *loader : toolbarEntries(bar)) {
        auto *item = loader->property("item").value<QQuickItem *>();
        QVERIFY(item);
        QCOMPARE(item->height(), 32.0);
        const auto top = item->mapToItem(bar, QPointF()).y();
        QVERIFY(top >= 0.0 && top + item->height() <= bar->height());
      }
    }
    auto *style = findItem("classic-reference-.uno:StyleApply", format);
    auto *font = findItem("classic-reference-.uno:CharFontName", format);
    auto *size = findItem("classic-reference-.uno:FontHeight", format);
    QVERIFY(style && font && size);
    const QFont platformFont = QGuiApplication::font();
    const QFontMetricsF selectorMetrics(platformFont);
    const auto verifySelector = [&](QQuickItem *selector, int minimum, int characters) {
      const auto width = qMax(qreal(minimum),
                              std::ceil(selectorMetrics.averageCharWidth() * characters) + 32.0);
      QCOMPARE(selector->width(), width);
      QCOMPARE(selector->height(), 32.0);
      auto *editor = selector->property("contentItem").value<QQuickItem *>();
      QVERIFY(editor);
      const QFont editorFont = editor->property("font").value<QFont>();
      QCOMPARE(editorFont.pixelSize(), platformFont.pixelSize());
      QCOMPARE(editorFont.pointSizeF(), platformFont.pointSizeF());
    };
    verifySelector(style, 194, 21);
    verifySelector(font, 214, 23);
    verifySelector(size, 89, 8);
    QCOMPARE(style->width(), 194.0);
    QCOMPARE(font->width(), 214.0);
    QCOMPARE(size->width(), 89.0);

    QTRY_VERIFY(style->isEnabled() && font->isEnabled() && size->isEnabled());
    QTRY_VERIFY(!style->property("editText").toString().isEmpty());
    QTRY_COMPARE(font->property("editText").toString(),
                 QString("Liberation Serif"));
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-compact-toolbar-geometry");
    // The official reference was captured at 1280 physical px on a 1.25
    // output (1024 logical px). At that comparable allocation all three
    // selectors remain directly usable while later commands use overflow.
    window->resize(1024, 800);
    QTRY_VERIFY(style->isVisible() && font->isVisible() && size->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QVERIFY(chrome->property("fullMenuRequiredWidth").toInt() <= 1024);
    for (int index = 0; index < 11; ++index) {
      auto *menu = findItem(QString("classic-menu-%1").arg(index));
      QVERIFY(menu && menu->isVisible());
      QVERIFY(!menu->property("labelClipped").toBool());
    }
    auto *collapsedMenu = findItem("classicCollapsedMenu");
    QVERIFY(collapsedMenu && !collapsedMenu->isVisible());
    for (auto *selector : {style, font, size}) {
      const auto left = selector->mapToItem(format, QPointF()).x();
      const auto right = selector->mapToItem(
          format, QPointF(selector->width(), 0)).x();
      QVERIFY(left >= 0.0);
      QVERIFY(right <= format->width());
    }
    auto *overflow = findItem("classicFormatOverflow");
    QVERIFY(overflow && overflow->isVisible());
    capture("classic-selector-allocation-1024");
    checkLabels(window->contentItem());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void classicOfficialTextContextMenu() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("mixed script formatting.odt");
    const auto owned = temporary.path() + "/official text context.odt";
    QVERIFY(QFile::copy(source, owned));
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    auto *list = window->findChild<QQuickItem *>("classicMenuEntries");
    auto *header = window->findChild<QQuickItem *>("classicMenuHeader");
    QVERIFY(document && chrome && popup && cascade && list && header);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->textContextValid());
    QTRY_VERIFY(!session->textSelectionValid());
    QGuiApplication::clipboard()->setText(
        QStringLiteral("Official context clipboard text"));
    QTRY_VERIFY(commands->get("edit.paste")->enabled);
    QTRY_VERIFY(commands->get("edit.pasteUnformatted")->enabled);
    QTRY_VERIFY(commands->get("edit.pasteSpecial")->enabled);
    QTRY_VERIFY(commands->get("writer.insertComment")->enabled &&
                session->commentInsertionAvailable());
    QTRY_VERIFY(!commands->get("edit.cut")->enabled &&
                !commands->get("edit.copy")->enabled);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(!header->isVisible());
    QVERIFY(popup->property("x").toReal() >= 12 &&
            popup->property("y").toReal() >= 12);
    QVERIFY(popup->property("x").toReal() +
                popup->property("width").toReal() <=
            window->width() - 12);
    QVERIFY(popup->property("y").toReal() +
                popup->property("height").toReal() <=
            window->height() - 12);

    const auto sequence = [&] {
      QStringList result;
      for (const auto &value :
           scriptVariant(chrome->property("currentItems")).toList()) {
        const auto entry = value.toMap();
        result.append(entry.value("separator").toBool()
                          ? "|" : entry.value("uno").toString());
      }
      return result;
    };
    QCOMPARE(sequence(),
             QStringList({".uno:Paste", ".uno:PasteSpecialMenu", "|",
                          ".uno:FormatPaintbrush", ".uno:ResetAttributes",
                          ".uno:CharacterMenu", ".uno:ParagraphMenu",
                          ".uno:NumberingMenu", "|", ".uno:InsertAnnotation",
                          "|", ".uno:PageDialog"}));
    QCOMPARE(list->property("count").toInt(), 12);
    QVERIFY(!findItem("classic-menu-entry-edit.cut") ||
            !findItem("classic-menu-entry-edit.cut")->isVisible());
    QVERIFY(!findItem("classic-menu-entry-edit.copy") ||
            !findItem("classic-menu-entry-edit.copy")->isVisible());
    QVERIFY(!findItem("classic-menu-entry-writer.updateTableOfContents") ||
            !findItem("classic-menu-entry-writer.updateTableOfContents")
                 ->isVisible());
    // Once count reflects the new model, the virtual ListView can still need
    // a layout pass to materialize later rows. Resolve each rendered row on
    // every check and keep the exact enabled/disabled assertions.
    QQuickItem *paste = nullptr;
    QQuickItem *pasteSpecial = nullptr;
    QQuickItem *comment = nullptr;
    QQuickItem *pageStyle = nullptr;
    QTRY_VERIFY((paste = findItem("classic-menu-entry-edit.paste", list)) &&
                paste->isVisible() && paste->isEnabled());
    QTRY_VERIFY((pasteSpecial = findItem(
                     "classic-menu-entry-.uno:PasteSpecialMenu", list)) &&
                pasteSpecial->isVisible() && pasteSpecial->isEnabled());
    QTRY_VERIFY((comment = findItem(
                     "classic-menu-entry-writer.insertComment", list)) &&
                comment->isVisible() && comment->isEnabled());
    auto *commentAccessible = QAccessible::queryAccessibleInterface(comment);
    QVERIFY(commentAccessible && !commentAccessible->state().disabled);
    QCOMPARE(commentAccessible->text(QAccessible::Name),
             QString("Insert Comment"));
    QTRY_VERIFY((pageStyle = findItem(
                     "classic-menu-entry-.uno:PageDialog", list)) &&
                pageStyle->isVisible() && !pageStyle->isEnabled());
    auto *pageAccessible = QAccessible::queryAccessibleInterface(pageStyle);
    QVERIFY(pageAccessible && pageAccessible->state().disabled);
    QCOMPARE(pageAccessible->text(QAccessible::Name),
             QString("Page Style... — not implemented"));
    capture("classic-text-context-empty-light");

    QTest::mouseMove(window, pasteSpecial->mapToScene(
                                 QPointF(pasteSpecial->width() / 2,
                                         pasteSpecial->height() / 2))
                                 .toPoint());
    QTest::qWait(75);
    QVERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(popup->property("visible").toBool() &&
                                 cascade->property("visible").toBool(),
                             500);
    QVERIFY(!header->isVisible());
    QCOMPARE(sequence(),
             QStringList({".uno:PasteUnformatted", ".uno:PasteSpecial"}));
    auto *cascadeList = cascade->findChild<QQuickItem *>(
        "classicMenuEntries", Qt::FindChildrenRecursively);
    QVERIFY(cascadeList && cascadeList->isVisible());
    QCOMPARE(cascadeList->property("count").toInt(), 2);
    // Toolbar and context-menu delegates intentionally share the semantic
    // objectName.  Resolve them through this Popup's visual content root;
    // ListView delegate QObject ownership is not the same as its visual tree.
    auto *cascadeContent =
        cascade->property("contentItem").value<QQuickItem *>();
    QVERIFY(cascadeContent);
    QQuickItem *plain = nullptr;
    QQuickItem *generic = nullptr;
    QTRY_VERIFY((plain = findItem("classic-menu-entry-edit.pasteUnformatted",
                                 cascadeContent)) &&
                plain->isVisible() && plain->isEnabled());
    QTRY_VERIFY((generic = findItem("classic-menu-entry-edit.pasteSpecial",
                                   cascadeContent)) &&
                generic->isVisible() && generic->isEnabled());
    capture("classic-text-context-paste-special");
    // Hover follows the official non-focus-stealing path. Moving to an
    // ordinary parent row closes the child after the same menu delay.
    QTest::mouseMove(window, paste->mapToScene(
                                 QPointF(paste->width() / 2,
                                         paste->height() / 2))
                                 .toPoint());
    QTest::qWait(75);
    QVERIFY(cascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!cascade->property("visible").toBool() &&
                                 popup->property("visible").toBool(),
                             500);
    // Left/Escape close only the child side cascade and restore the parent
    // row; a second Escape dismisses the complete context menu.  This is the
    // desktop Classic hierarchy, not an application-specific Back page.
    list = window->findChild<QQuickItem *>("classicMenuEntries");
    QVERIFY(list && list->isVisible());
    list->setProperty("currentIndex", 1);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    cascadeList = cascade->findChild<QQuickItem *>(
        "classicMenuEntries", Qt::FindChildrenRecursively);
    QVERIFY(cascadeList && cascadeList->isVisible());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(!cascade->property("visible").toBool() &&
                popup->property("visible").toBool());
    QTRY_VERIFY(pasteSpecial->hasActiveFocus());
    list->setProperty("currentIndex", 1);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool() &&
                popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    for (char ch : QByteArray("Selected context text"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("edit.cut")->enabled &&
                commands->get("edit.copy")->enabled);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto selectedSequence = sequence();
    QCOMPARE(selectedSequence.value(0), QString(".uno:Cut"));
    QCOMPARE(selectedSequence.value(1), QString(".uno:Copy"));
    QCOMPARE(selectedSequence.value(2), QString(".uno:Paste"));
    capture("classic-text-context-selection");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());

    configure(1, 2, true, false, "en");
    window->resize(390, 760);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("x").toReal() >= 12 &&
            popup->property("x").toReal() +
                popup->property("width").toReal() <=
                window->width() - 12);
    QVERIFY(popup->property("y").toReal() >= 12 &&
            popup->property("y").toReal() +
                popup->property("height").toReal() <=
                window->height() - 12);
    capture("classic-text-context-phone-dark");
    QTRY_VERIFY((pasteSpecial = findItem(
                     "classic-menu-entry-.uno:PasteSpecialMenu")) &&
                pasteSpecial->isVisible());
    pressRenderedButton(pasteSpecial);
    QTRY_VERIFY(popup->property("visible").toBool() && header->isVisible());
    QVERIFY(!cascade->property("visible").toBool());
    capture("classic-text-context-phone-submenu-dark");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicDesktopMenubarRootChrome() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("mixed script formatting.odt");
    const auto owned = temporary.path() + "/classic cascade.odt";
    QVERIFY(QFile::copy(source, owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QQuickItem *format = nullptr;
    QVERIFY(popup && chrome && document);
    QTRY_VERIFY((format = findItem("classic-menu-4")) && format->isVisible());
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *header = findItem("classicMenuHeader");
    auto *list = findItem("classicMenuEntries");
    QVERIFY(header && list);
    QVERIFY(!header->isVisible());
    QVERIFY(popup->property("menuHeaderVisible").isValid());
    QVERIFY(!popup->property("menuHeaderVisible").toBool());
    // Reused delegates can still report the preceding toolbar density at
    // Popup::opened. Keep the fit requirement and wait for the compact list.
    QTRY_VERIFY2(list->height() > 0 && list->property("contentHeight").toReal() > 0 &&
                     list->property("contentHeight").toReal() <= list->height() + 1.0,
                 "The official Format root must fit without title-chrome scrolling");
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(items.size(), 33);
    QCOMPARE(items.constLast().toMap().value("uno").toString(),
             QString(".uno:GroupMenu"));

    // Writer 25.8.3.2 reserves a leading state column and lays out the
    // command label, shortcut and submenu arrow independently.  Do not
    // regress to one concatenated, elided text string: that makes shortcuts
    // ragged and moves labels whenever a checked state changes.
    auto *clearFormatting =
        findItem("classic-menu-entry-writer.clearDirectFormatting");
    auto *clearLabel =
        findItem("classic-menu-label-writer.clearDirectFormatting");
    auto *clearShortcut =
        findItem("classic-menu-shortcut-writer.clearDirectFormatting");
    auto *clearIndicatorColumn = findItem(
        "classic-menu-indicator-column-writer.clearDirectFormatting");
    auto *clearArrowColumn = findItem(
        "classic-menu-arrow-column-writer.clearDirectFormatting");
    auto *textArrow = findItem("classic-menu-arrow-.uno:FormatTextMenu");
    QVERIFY(clearFormatting && clearLabel && clearShortcut
            && clearIndicatorColumn && clearArrowColumn && textArrow);
    QCOMPARE(clearLabel->property("text").toString(),
             QString("Clear Direct Formatting"));
    QCOMPARE(clearShortcut->property("text").toString(), QString("Ctrl+M"));
    QVERIFY(clearShortcut->isVisible());
    QVERIFY(textArrow->isVisible());
    QCOMPARE(clearIndicatorColumn->width(), 30.0);
    QCOMPARE(clearArrowColumn->width(), 18.0);
    QVERIFY(clearLabel->mapToScene(QPointF()).x()
            >= clearIndicatorColumn->mapToScene(
                   QPointF(clearIndicatorColumn->width(), 0)).x() - 1.0);
    QVERIFY(clearShortcut->mapToScene(QPointF()).x()
            >= clearLabel->mapToScene(QPointF(clearLabel->width(), 0)).x()
               - 1.0);
    QVERIFY(clearArrowColumn->mapToScene(QPointF()).x()
            >= clearShortcut->mapToScene(
                   QPointF(clearShortcut->width(), 0)).x() - 1.0);
    auto *paintbrushIndicator =
        findItem("classic-menu-indicator-writer.formatPaintbrush");
    QVERIFY(paintbrushIndicator && paintbrushIndicator->isVisible());
    capture("classic-format-menubar-root");

    // Writer's MenuBar::SelectItem enables auto-popup: once one desktop root
    // is open, pointer rollover and root-level Left/Right replace that root
    // without closing the menu stack.
    auto *insertMenu = findItem("classic-menu-3");
    auto *viewMenu = findItem("classic-menu-2");
    QVERIFY(insertMenu && viewMenu);
    QTest::mouseMove(window, insertMenu->mapToScene(
                                 QPointF(insertMenu->width() / 2,
                                         insertMenu->height() / 2))
                                 .toPoint());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Insert"));
    QCOMPARE(chrome->property("menuAnchor").value<QQuickItem *>(),
             insertMenu);
    QVERIFY(popup->property("visible").toBool());
    capture("classic-insert-menubar-rollover");

    // Official Writer menus cascade recursively.  Insert > Media > Scan is
    // an actual three-level path in the 25.8.3.2 menubar source, so the
    // second child must remain a side popup rather than replacing Media with
    // an application-specific Back/title page.
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    auto *nestedCascade =
        window->findChild<QObject *>("classicNestedCascadeMenu");
    auto *media = findItem("classic-menu-entry-.uno:GraphicMenu");
    QVERIFY(cascade && nestedCascade && media && media->isEnabled());
    QTest::mouseMove(window, media->mapToScene(
                                 QPointF(media->width() / 2,
                                         media->height() / 2))
                                 .toPoint());
    QTest::qWait(75);
    QVERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(cascade->property("visible").toBool(), 500);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Media"));
    auto *scan = findItem("classic-menu-entry-.uno:Scan");
    QVERIFY(scan && scan->isVisible() && scan->isEnabled());
    QTest::mouseMove(window, scan->mapToScene(
                                QPointF(scan->width() / 2,
                                        scan->height() / 2))
                                .toPoint());
    QTest::qWait(75);
    QVERIFY(!nestedCascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(nestedCascade->property("visible").toBool(),
                             500);
    QCOMPARE(chrome->property("nestedCascadeTitle").toString(),
             QString("Scan"));
    QVERIFY(popup->property("visible").toBool());
    QVERIFY(cascade->property("visible").toBool());
    // Popup visibility can update before ListView instantiates its rows.
    QQuickItem *nestedList = nullptr;
    QQuickItem *selectSource = nullptr;
    QQuickItem *requestScan = nullptr;
    QTRY_VERIFY((nestedList = findItem("classicNestedMenuEntries")) &&
                (selectSource = findItem("classic-nested-menu-entry-.uno:TwainSelect")) &&
                (requestScan = findItem("classic-nested-menu-entry-.uno:TwainTransfer")) &&
                selectSource->isVisible() && requestScan->isVisible());
    QVERIFY(!selectSource->isEnabled() && !requestScan->isEnabled());
    QVERIFY(nestedCascade->property("x").toReal()
            >= cascade->property("x").toReal()
               + cascade->property("width").toReal() - 4.0);
    QVERIFY(nestedCascade->property("x").toReal()
                + nestedCascade->property("width").toReal()
            <= window->width() - 12.0);
    QVERIFY(nestedCascade->property("y").toReal() >= 12.0);
    QVERIFY(nestedCascade->property("y").toReal()
                + nestedCascade->property("height").toReal()
            <= window->height() - 12.0);
    capture("classic-insert-menubar-deep-cascade");

    // Hovering an ordinary root row closes both child levels after the same
    // menu delay, while leaving the Insert root open.
    auto *insertImage = findItem("classic-menu-entry-writer.insertImage");
    QVERIFY(insertImage && insertImage->isEnabled());
    QTest::mouseMove(window, insertImage->mapToScene(
                                       QPointF(insertImage->width() / 2,
                                               insertImage->height() / 2))
                                       .toPoint());
    QTest::qWait(75);
    QVERIFY(cascade->property("visible").toBool());
    QVERIFY(nestedCascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!nestedCascade->property("visible").toBool(),
                             500);
    QTRY_VERIFY_WITH_TIMEOUT(!cascade->property("visible").toBool(), 500);
    QVERIFY(popup->property("visible").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Insert"));

    // Immediate click activation must cancel both hover timers.  Left closes
    // only the deepest child and returns focus to the exact Scan anchor.
    media = findItem("classic-menu-entry-.uno:GraphicMenu");
    QVERIFY(media);
    pressRenderedButton(media);
    QTRY_VERIFY(cascade->property("visible").toBool());
    scan = findItem("classic-menu-entry-.uno:Scan");
    QVERIFY(scan);
    pressRenderedButton(scan);
    QTRY_VERIFY(nestedCascade->property("visible").toBool());
    nestedList = findItem("classicNestedMenuEntries");
    QVERIFY(nestedList);
    QTRY_VERIFY(nestedList->hasActiveFocus());
    QTest::qWait(200);
    QVERIFY(nestedList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(!nestedCascade->property("visible").toBool());
    QVERIFY(cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QQuickItem *restoredScan = nullptr;
    QTRY_VERIFY((restoredScan = findItem("classic-menu-entry-.uno:Scan"))
                && restoredScan->hasActiveFocus());
    pressRenderedButton(restoredScan);
    QTRY_VERIFY(nestedCascade->property("visible").toBool());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      QPoint(window->width() - 24, window->height() - 48));
    QTRY_VERIFY(!nestedCascade->property("visible").toBool());
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(insertMenu->hasActiveFocus());

    pressRenderedButton(insertMenu);
    QTRY_VERIFY(popup->property("visible").toBool());

    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("View"));
    QCOMPARE(chrome->property("menuAnchor").value<QQuickItem *>(), viewMenu);
    auto *statusBarEntry =
        findItem("classic-menu-entry-.uno:StatusBarVisible");
    auto *statusBarIndicator =
        findItem("classic-menu-indicator-.uno:StatusBarVisible");
    auto *statusBarBackground =
        findItem("classic-menu-background-.uno:StatusBarVisible");
    QVERIFY(statusBarEntry && statusBarIndicator && statusBarBackground);
    QVERIFY(statusBarEntry->property("checked").toBool());
    QVERIFY(statusBarIndicator->isVisible());
    QCOMPARE(statusBarBackground->property("color").value<QColor>().alpha(),
             0);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Insert"));
    QCOMPARE(chrome->property("menuAnchor").value<QQuickItem *>(),
             insertMenu);
    QTest::mouseMove(window, format->mapToScene(
                                 QPointF(format->width() / 2,
                                         format->height() / 2))
                                 .toPoint());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Format"));
    QCOMPARE(chrome->property("menuAnchor").value<QQuickItem *>(), format);

    auto *text = findItem("classic-menu-entry-.uno:FormatTextMenu");
    QVERIFY(text && cascade);
    auto *textAccessible = QAccessible::queryAccessibleInterface(text);
    QVERIFY(textAccessible && !textAccessible->state().disabled);
    QCOMPARE(textAccessible->text(QAccessible::Name), QString("Text"));

    // Writer's MenuFloatingWindow starts its 150 ms menu-delay timer on
    // pointer highlight. The child must not open synchronously, then must
    // replace an existing child or close over an ordinary selectable row.
    QTest::mouseMove(window, text->mapToScene(
                                 QPointF(text->width() / 2,
                                         text->height() / 2))
                                 .toPoint());
    QTest::qWait(75);
    QVERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(cascade->property("visible").toBool(), 500);
    QCOMPARE(chrome->property("cascadeAnchor").value<QQuickItem *>(), text);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Text"));
    auto *textBackground =
        findItem("classic-menu-background-.uno:FormatTextMenu");
    auto *textLabel = findItem("classic-menu-label-.uno:FormatTextMenu");
    auto *spacingLabel =
        findItem("classic-menu-label-.uno:FormatSpacingMenu");
    auto *boldEntry = findItem("classic-menu-entry-writer.bold");
    auto *boldBackground =
        findItem("classic-menu-background-writer.bold");
    QVERIFY(textBackground && textLabel && spacingLabel && boldEntry
            && boldBackground);
    QVERIFY(text->property("menuVisualActive").toBool());
    const auto activeBackground =
        textBackground->property("color").value<QColor>();
    const auto activeText = textLabel->property("color").value<QColor>();
    QCOMPARE(activeBackground.alpha(), 255);
    QVERIFY(ratio(activeText, activeBackground) >= 4.5);
    QVERIFY(!boldEntry->property("menuVisualActive").toBool());
    QCOMPARE(boldBackground->property("color").value<QColor>().alpha(), 0);
    QVERIFY(activeText != spacingLabel->property("color").value<QColor>());
    capture("classic-format-menubar-hover-cascade");

    auto *spacing = findItem("classic-menu-entry-.uno:FormatSpacingMenu");
    QVERIFY(spacing && spacing->isEnabled());
    QTest::mouseMove(window, spacing->mapToScene(
                                 QPointF(spacing->width() / 2,
                                         spacing->height() / 2))
                                 .toPoint());
    QTest::qWait(75);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Text"));
    QTRY_COMPARE_WITH_TIMEOUT(chrome->property("menuTitle").toString(),
                              QString("Spacing"), 500);
    QVERIFY(cascade->property("visible").toBool());
    QCOMPARE(chrome->property("cascadeAnchor").value<QQuickItem *>(), spacing);

    QQuickItem *paragraph = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (paragraph = findItem("classic-menu-entry-writer.paragraphDialog"))
            && paragraph->isEnabled(),
        5000);
    QTest::mouseMove(window, paragraph->mapToScene(
                                   QPointF(paragraph->width() / 2,
                                           paragraph->height() / 2))
                                   .toPoint());
    QTest::qWait(75);
    QVERIFY(cascade->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!cascade->property("visible").toBool(), 500);
    QVERIFY(popup->property("visible").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Format"));

    text = findItem("classic-menu-entry-.uno:FormatTextMenu");
    QVERIFY(text);
    pressRenderedButton(text);
    QTRY_VERIFY(cascade->property("visible").toBool());
    auto *cascadeHeader = findItem("classicCascadeMenuHeader");
    QVERIFY(cascadeHeader);
    QVERIFY(!header->isVisible());
    QVERIFY(!cascadeHeader->isVisible());
    QVERIFY(!popup->property("menuHeaderVisible").toBool());
    QVERIFY(cascade->property("x").toReal()
            >= popup->property("x").toReal()
               + popup->property("width").toReal() - 4.0);
    QVERIFY(cascade->property("x").toReal()
                + cascade->property("width").toReal()
            <= window->width() - 12.0);
    auto *cascadeList = findItem("classicMenuEntries");
    QVERIFY(cascadeList && cascadeList != list);
    QTRY_VERIFY(cascadeList->hasActiveFocus());
    QTest::qWait(200);
    QVERIFY(cascadeList->hasActiveFocus());
    const auto textItems = scriptVariant(chrome->property("currentItems")).toList();
    QVERIFY(!textItems.isEmpty());
    QCOMPARE(textItems.constFirst().toMap().value("uno").toString(),
             QString(".uno:Bold"));
    auto *boldLabel = findItem("classic-menu-label-writer.bold");
    auto *boldShortcut = findItem("classic-menu-shortcut-writer.bold");
    auto *boldIndicator = findItem("classic-menu-indicator-writer.bold");
    QVERIFY(boldLabel && boldShortcut && boldIndicator);
    QCOMPARE(boldLabel->property("text").toString(), QString("Bold"));
    QCOMPARE(boldShortcut->property("text").toString(), QString("Ctrl+B"));
    QVERIFY(boldShortcut->isVisible());
    QVERIFY(boldIndicator->isVisible());
    QVERIFY(boldShortcut->mapToScene(QPointF()).x()
            >= boldLabel->mapToScene(QPointF(boldLabel->width(), 0)).x()
               - 1.0);
    capture("classic-format-menubar-nested");

    QTest::mouseMove(window, insertMenu->mapToScene(
                                 QPointF(insertMenu->width() / 2,
                                         insertMenu->height() / 2))
                                 .toPoint());
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Insert"));
    QCOMPARE(chrome->property("menuAnchor").value<QQuickItem *>(),
             insertMenu);
    QTest::mouseMove(window, format->mapToScene(
                                 QPointF(format->width() / 2,
                                         format->height() / 2))
                                 .toPoint());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Format"));
    text = findItem("classic-menu-entry-.uno:FormatTextMenu");
    QVERIFY(text);
    pressRenderedButton(text);
    QTRY_VERIFY(cascade->property("visible").toBool());

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QQuickItem *restoredText = nullptr;
    QTRY_VERIFY((restoredText = findItem("classic-menu-entry-.uno:FormatTextMenu"))
                && restoredText->hasActiveFocus());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    cascadeList = findItem("classicMenuEntries");
    QVERIFY(cascadeList && cascadeList != list);
    QTRY_VERIFY(cascadeList->hasActiveFocus());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      QPoint(window->width() - 24, window->height() - 48));
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(format->hasActiveFocus());

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QQuickItem *bold = nullptr;
    QTRY_VERIFY((bold = findItem("classic-menu-entry-writer.bold"))
                && bold->isEnabled());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    pressRenderedButton(bold);
    QTRY_COMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.constFirst().constFirst().toString(),
             QString("writer.bold"));
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty());

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(format->hasActiveFocus());

    window->resize(390, 760);
    auto *collapsed = findItem("classicCollapsedMenu");
    QTRY_VERIFY(collapsed && collapsed->isVisible());
    pressRenderedButton(collapsed);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(header->isVisible());
    QVERIFY(popup->property("menuHeaderVisible").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Writer menus"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(collapsed->hasActiveFocus());
  }
  void classicToolbarSplitControllers() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = findItem("classicChrome");
    auto *toolbar = findItem("classicStandardToolbar");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && toolbar && popup);
    // The Open split-button empty state is part of this fixture.  Other
    // Design Lab tests may legitimately record documents in the same private
    // model, so establish the state explicitly instead of depending on order.
    QVERIFY(recentDocuments->clear());
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (auto *dialog = window->property("saveCopyDialog").value<QObject *>())
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed())
        capture("classic-toolbar-split-failure");
      session->close(true);
      recentDocuments->clear();
      window->setProperty("designMode", true);
      window->setProperty("designScenario", 8);
      configure(0, 0, false, false, "en");
    });

    QQuickItem *open = nullptr;
    QQuickItem *create = nullptr;
    QQuickItem *save = nullptr;
    QQuickItem *paste = nullptr;
    QTRY_VERIFY((create = findItem("classic-dropdown-.uno:AddDirect")) &&
                (open = findItem("classic-dropdown-.uno:OpenFromWriter")) &&
                (save = findItem("classic-dropdown-.uno:Save")) &&
                (paste = findItem("classic-dropdown-.uno:Paste")) &&
                create->isVisible() && create->isEnabled() &&
                open->isVisible() && open->isEnabled() &&
                save->isVisible() && !save->isEnabled() &&
                paste->isVisible() && !paste->isEnabled());
    for (auto *button : {create, open, save, paste}) {
      QVERIFY(button->width() >= 10);
      QVERIFY(button->height() > 0);
      QCOMPARE(button->height(), open->height());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QVERIFY(accessible->text(QAccessible::Name).endsWith(" options"));
    }
    create->forceActiveFocus();
    QTRY_VERIFY(create->hasActiveFocus());
    pressRenderedButton(create);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto newItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(newItems.size(), 15);
    QCOMPARE(newItems[0].toMap().value("uno").toString(),
             QString("private:factory/swriter"));
    QVERIFY(newItems[0].toMap().value("newWriterDocument").toBool());
    QCOMPARE(newItems[1].toMap().value("uno").toString(),
             QString("private:factory/scalc"));
    QVERIFY(newItems[6].toMap().value("separator").toBool());
    QCOMPARE(newItems[14].toMap().value("uno").toString(),
             QString(".uno:NewDoc"));
    auto *writer = findItem("classic-menu-entry-private:factory/swriter");
    auto *spreadsheet = findItem("classic-menu-entry-private:factory/scalc");
    QVERIFY(writer && writer->isVisible() && writer->isEnabled());
    QVERIFY(spreadsheet && spreadsheet->isVisible() &&
            !spreadsheet->isEnabled());
    QCOMPARE(QAccessible::queryAccessibleInterface(writer)->text(
                 QAccessible::Name), QString("Text Document"));
    QVERIFY(QAccessible::queryAccessibleInterface(spreadsheet)->text(
                QAccessible::Name).contains("not implemented"));
    auto *templates = findItem("classic-menu-entry-.uno:NewDoc");
    QVERIFY(templates && templates->isVisible() && !templates->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(templates)->text(
                QAccessible::Name).contains("not implemented"));
    capture("classic-new-split-menu");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(create->hasActiveFocus());

    open->forceActiveFocus();
    QTRY_VERIFY(open->hasActiveFocus());
    pressRenderedButton(open);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto recent = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(recent.size(), 1);
    QVERIFY(recent.first().toMap().value("recentPlaceholder").toBool());
    auto *emptyRecent = findItem("classic-menu-entry-recent-document-empty");
    QVERIFY(emptyRecent && emptyRecent->isVisible() && !emptyRecent->isEnabled());
    capture("classic-open-split-empty");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(open->hasActiveFocus());

    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/toolbar split source.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QGuiApplication::clipboard()->setText(QStringLiteral("toolbar split text"));
    QTRY_VERIFY(commands->get("edit.pasteUnformatted")->enabled);
    // Leaving the fixture can replace the toolbar delegates while the
    // application switches from Start Center to Writer.
    QTRY_VERIFY((toolbar = findItem("classicStandardToolbar")) && toolbar->isVisible() &&
                (save = findItem("classic-dropdown-.uno:Save")) &&
                (paste = findItem("classic-dropdown-.uno:Paste")) &&
                save->isVisible() && save->isEnabled() &&
                paste->isVisible() && paste->isEnabled());

    revealStandardToolbarButton(save, toolbar);
    pressRenderedButton(save);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto saveItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(saveItems.size(), 6);
    QCOMPARE(saveItems[0].toMap().value("uno").toString(), QString(".uno:SaveAs"));
    QCOMPARE(saveItems[1].toMap().value("uno").toString(), QString(".uno:ExportTo"));
    QCOMPARE(saveItems[2].toMap().value("uno").toString(), QString(".uno:SaveACopy"));
    QCOMPARE(saveItems[3].toMap().value("uno").toString(), QString(".uno:SaveAsTemplate"));
    QVERIFY(saveItems[4].toMap().value("separator").toBool());
    QCOMPARE(saveItems[5].toMap().value("uno").toString(), QString(".uno:SaveAsRemote"));
    auto *saveAs = findItem("classic-menu-entry-file.saveAs");
    auto *exportTo = findItem("classic-menu-entry-file.exportGeneric");
    QQuickItem *saveCopy = nullptr;
    auto *saveTemplate = findItem("classic-menu-entry-.uno:SaveAsTemplate");
    auto *saveRemote = findItem("classic-menu-entry-.uno:SaveAsRemote");
    QVERIFY(saveAs && saveAs->isEnabled());
    QVERIFY(exportTo && exportTo->isEnabled());
    // The popup ListView creates and binds its command delegates
    // asynchronously. Resolve the rendered delegate after its Registry
    // availability binding settles instead of inspecting the first recycled
    // instance returned in the opening frame.
    QTRY_VERIFY((saveCopy = findItem("classic-menu-entry-file.saveCopy")) &&
                saveCopy->isVisible() && saveCopy->isEnabled());
    QVERIFY(saveTemplate && !saveTemplate->isEnabled());
    QVERIFY(saveRemote && !saveRemote->isEnabled());
    capture("classic-save-split-menu");
    QSignalSpy saveTriggered(commands, &lm::CommandRegistry::triggered);
    pressRenderedButton(saveCopy);
    QTRY_COMPARE(saveTriggered.size(), 1);
    QCOMPARE(saveTriggered.constFirst().constFirst().toString(),
             QString("file.saveCopy"));
    QTRY_VERIFY(!popup->property("visible").toBool());
    QPointer<QObject> saveCopyDialog;
    QTRY_VERIFY((saveCopyDialog =
                     window->property("saveCopyDialog").value<QObject *>()) &&
                saveCopyDialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!saveCopyDialog ||
                !saveCopyDialog->property("visible").toBool());

    revealStandardToolbarButton(paste, toolbar);
    paste->forceActiveFocus();
    QTRY_VERIFY(paste->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto pasteItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(pasteItems.size(), 2);
    QCOMPARE(pasteItems[0].toMap().value("registryId").toString(),
             QString("edit.pasteUnformatted"));
    QCOMPARE(pasteItems[1].toMap().value("registryId").toString(),
             QString("edit.pasteSpecial"));
    auto *plain = findItem("classic-menu-entry-edit.pasteUnformatted");
    auto *special = findItem("classic-menu-entry-edit.pasteSpecial");
    QVERIFY(plain && plain->isVisible() && plain->isEnabled());
    QVERIFY(special && special->isVisible() && special->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(plain);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Paste Unformatted Text"));
    accessible = QAccessible::queryAccessibleInterface(special);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paste Special..."));
    capture("classic-paste-split-menu");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
  }
  void classicHelpSearchCommandsWorkflow() {
    const bool previousDevelopmentTools =
        window->property("developmentToolsVisible").toBool();
    const bool previousDesignMode = window->property("designMode").toBool();
    const bool previousScaleMode = window->property("scaleMode").toBool();
    auto *palette = window->findChild<QObject *>("commandPalette");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(palette && popup);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(palette, "close");
      QMetaObject::invokeMethod(popup, "close");
      search->setQuery("");
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", previousDevelopmentTools);
      window->setProperty("designMode", previousDesignMode);
      window->setProperty("scaleMode", previousScaleMode);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    if (session->ready())
      session->close(true);
    configure(0, 0, false, false, "en");
    window->resize(1024, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);

    // Search Commands belongs to Writer's Help menu. Start Center
    // supplies its own, independent Help menu when no document is open.
    session->createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    QTRY_VERIFY(!window->property("writerStartPanelVisible").toBool());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    auto *help = findItem("classic-menu-10");
    QVERIFY(chrome && help && help->isVisible() && help->isEnabled());
    help->forceActiveFocus();
    QTRY_VERIFY(help->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Help"));
    const auto helpItems = scriptVariant(chrome->property("currentItems")).toList();
    int helpIndex = -1;
    int searchIndex = -1;
    int aboutIndex = -1;
    for (int i = 0; i < helpItems.size(); ++i) {
      const auto item = helpItems[i].toMap();
      if (item.value("uno").toString() == ".uno:HelpIndex") {
        helpIndex = i;
        QCOMPARE(item.value("label").toString(), QString("%PRODUCTNAME Help"));
      }
      if (item.value("uno").toString() == ".uno:CommandPopup") {
        searchIndex = i;
        QCOMPARE(item.value("label").toString(), QString("Search Commands"));
        QVERIFY(item.value("registryId").toString().isEmpty());
      }
      if (item.value("uno").toString() == ".uno:About") {
        aboutIndex = i;
        QCOMPARE(item.value("label").toString(), QString("About %PRODUCTNAME"));
      }
    }
    QVERIFY(helpIndex >= 0 && searchIndex >= 0 && aboutIndex >= 0);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->setProperty("currentIndex", helpIndex);
    QVERIFY(QMetaObject::invokeMethod(
        menuList, "positionViewAtIndex", Q_ARG(int, helpIndex), Q_ARG(int, 0)));
    QQuickItem *helpEntry = nullptr;
    QTRY_VERIFY((helpEntry = menuList->property("currentItem")
                                .value<QQuickItem *>()) &&
                helpEntry->objectName() ==
                    "classic-menu-entry-.uno:HelpIndex");
    QCOMPARE(helpEntry->property("displayLabel").toString(),
             QString("LibreOffice Modern Help"));
    auto *helpAccessible = QAccessible::queryAccessibleInterface(helpEntry);
    QVERIFY(helpAccessible);
    QCOMPARE(helpAccessible->text(QAccessible::Name),
             QString("LibreOffice Modern Help"));
    capture("classic-help-product-name-labels");

    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    for (int index = 0; index < aboutIndex; ++index)
      QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(menuList->property("currentIndex").toInt(), aboutIndex);
    QQuickItem *aboutEntry = nullptr;
    QTRY_VERIFY((aboutEntry = menuList->property("currentItem")
                                 .value<QQuickItem *>()) &&
                aboutEntry->objectName() == "classic-menu-entry-.uno:About");
    QCOMPARE(aboutEntry->property("displayLabel").toString(),
             QString("About LibreOffice Modern"));
    auto *aboutAccessible = QAccessible::queryAccessibleInterface(aboutEntry);
    QVERIFY(aboutAccessible);
    QCOMPARE(aboutAccessible->text(QAccessible::Name),
             QString("About LibreOffice Modern"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    help = findItem("classic-menu-10");
    QVERIFY(help && help->isVisible() && help->isEnabled());
    help->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    for (int index = 0; index < searchIndex; ++index)
      QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(menuList->property("currentIndex").toInt(), searchIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = menuList->property("currentItem")
                              .value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-.uno:CommandPopup" &&
                entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible);
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             QString("Search Commands"));
    capture("classic-help-search-commands-menu");
    pressRenderedButton(entry);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(palette->property("visible").toBool());
    auto *field = findItem("paletteSearch");
    auto *document = findItem("documentView");
    QVERIFY(field && document);
    QTRY_VERIFY(field->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!palette->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    session->open(QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT")),
                  true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    const bool dirtyBefore = session->dirty();
    const auto undoBefore = session->undoHistory();
    const auto redoBefore = session->redoHistory();

    help = findItem("classic-menu-10");
    QVERIFY(help && help->isVisible() && help->isEnabled());
    help->forceActiveFocus();
    QTRY_VERIFY(help->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->setProperty("currentIndex", searchIndex);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(palette->property("visible").toBool());
    QTRY_VERIFY(field->hasActiveFocus());
    for (char character : QByteArray("select all"))
      QTest::keyClick(window, character);
    QTRY_COMPARE(search->rowCount(), 1);
    const auto *first =
        search->data(search->index(0, 0), lm::CommandRegistry::CommandRole)
            .value<lm::Command *>();
    QVERIFY(first);
    QCOMPARE(first->id, QString("edit.selectAll"));
    capture("classic-help-search-commands-palette");
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!palette->property("visible").toBool());
    QTRY_VERIFY(!triggered.isEmpty());
    QCOMPARE(triggered.last().first().toString(), QString("edit.selectAll"));
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.copy")->enabled);
    QCOMPARE(session->dirty(), dirtyBefore);
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);
  }
  void classicHelpIndexWorkflow() {
    const bool previousDevelopmentTools =
        window->property("developmentToolsVisible").toBool();
    const bool previousDesignMode = window->property("designMode").toBool();
    const bool previousScaleMode = window->property("scaleMode").toBool();
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    lm::test::ExternalUrlCapture openedUrls;
    QDesktopServices::setUrlHandler("https", &openedUrls, "capture");
    auto cleanup = qScopeGuard([&] {
      QDesktopServices::unsetUrlHandler("https");
      QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", previousDevelopmentTools);
      window->setProperty("designMode", previousDesignMode);
      window->setProperty("scaleMode", previousScaleMode);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    if (session->ready())
      session->close(true);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    session->createWriter();
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->close();
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    // Wait for the Start Center loader to finish its initial focus before
    // moving focus to Help, as keyboard interaction does after close.
    auto *openFile = findItem("startWriterOpenFile");
    QTRY_VERIFY((openFile = findItem("startWriterOpenFile")) &&
                openFile->isVisible() && openFile->hasActiveFocus());

    const auto activateHelp = [&](const QString &locale,
                                  const QUrl &expected,
                                  bool keyboardActivation,
                                  const QString &captureName) {
      QVERIFY(uiLanguage->setLocale(locale));
      auto *help = findItem(session->ready() ? "classic-menu-10" : "classic-menu-2");
      QVERIFY(help && help->isVisible() && help->isEnabled());
      help->forceActiveFocus();
      QTRY_VERIFY(help->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *chrome = findItem("classicChrome");
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(chrome && menuList);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   locale == "zh_CN" ? QString::fromUtf8("帮助")
                                      : QString("Help"));
      const auto helpItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int helpIndex = -1;
      for (int index = 0; index < helpItems.size(); ++index)
        if (helpItems[index].toMap().value("uno").toString() ==
            ".uno:HelpIndex") {
          helpIndex = index;
          break;
        }
      QVERIFY(helpIndex >= 0);
      menuList->setProperty("currentIndex", helpIndex);
      QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                        Q_ARG(int, helpIndex), Q_ARG(int, 0)));
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = menuList->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-.uno:HelpIndex" &&
                  entry->isVisible() && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QVERIFY(!accessible->text(QAccessible::Name)
                   .contains("not implemented", Qt::CaseInsensitive));
      capture(captureName);
      const auto before = openedUrls.urls.size();
      if (keyboardActivation) {
        menuList->forceActiveFocus();
        QTRY_VERIFY(menuList->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(entry);
      }
      QTRY_VERIFY(!popup->property("visible").toBool());
      QTRY_COMPARE(openedUrls.urls.size(), before + 1);
      QCOMPARE(openedUrls.urls.last(), expected);
      QCOMPARE(window->property("applicationError").toString(), QString());
    };

    activateHelp("en",
                 QUrl("https://help.libreoffice.org/25.8/en-US/text/shared/guide/"
                      "startcenter.html"),
                 false, "classic-help-index-en");
    if (QTest::currentTestFailed())
      return;
    activateHelp("zh_CN",
                 QUrl("https://help.libreoffice.org/25.8/zh-CN/text/shared/guide/"
                      "startcenter.html"),
                 true, "classic-help-index-zh");
    if (QTest::currentTestFailed())
      return;

    QVERIFY(uiLanguage->setLocale("en"));
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("readonly multi-page.odt");
    QFile sourceFile(source);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const auto originalBytes = sourceFile.readAll();
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    const auto epoch = session->documentEpoch();
    const auto undoBefore = session->undoHistory();
    const auto redoBefore = session->redoHistory();
    activateHelp("en",
                 QUrl("https://help.libreoffice.org/25.8/en-US/text/swriter/"
                      "main0000.html"),
                 true, "classic-help-index-readonly");
    if (QTest::currentTestFailed())
      return;
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(session->ready() && session->readOnly() && !session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);
    sourceFile.close();
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    QCOMPARE(sourceFile.readAll(), originalBytes);
  }
  void classicAboutDialogWorkflow() {
    const bool previousDevelopmentTools =
        window->property("developmentToolsVisible").toBool();
    const bool previousDesignMode = window->property("designMode").toBool();
    const bool previousScaleMode = window->property("scaleMode").toBool();
    auto *dialog = window->findChild<QObject *>("classicAboutDialog");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(dialog && popup);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(dialog, "close");
      QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", previousDevelopmentTools);
      window->setProperty("designMode", previousDesignMode);
      window->setProperty("scaleMode", previousScaleMode);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    if (session->ready())
      session->close(true);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);

    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("readonly multi-page.odt");
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    // Seed the manifest-bound runtime identity, then close the document.  The
    // session keeps that identity for diagnostics; the no-document About
    // surface must not mistake the cached value for an active Writer engine.
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->runtimeVersion().isEmpty());
    session->close(true);
    QTRY_VERIFY(!session->ready());
    QVERIFY(!session->runtimeVersion().isEmpty());
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    // Wait for the Start Center loader to finish its initial focus before
    // moving focus to Help, as keyboard interaction does after close.
    auto *openFile = findItem("startWriterOpenFile");
    QTRY_VERIFY((openFile = findItem("startWriterOpenFile")) &&
                openFile->isVisible() && openFile->hasActiveFocus());

    const auto openAbout = [&](bool keyboardActivation) {
      auto *help = findItem(session->ready() ? "classic-menu-10" : "classic-menu-2");
      QVERIFY(help && help->isVisible() && help->isEnabled());
      help->forceActiveFocus();
      QTRY_VERIFY(help->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *chrome = findItem("classicChrome");
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(chrome && menuList);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Help"));
      const auto helpItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int aboutIndex = -1;
      for (int index = 0; index < helpItems.size(); ++index)
        if (helpItems[index].toMap().value("uno").toString() ==
            ".uno:About") {
          aboutIndex = index;
          break;
        }
      QVERIFY(aboutIndex >= 0);
      menuList->setProperty("currentIndex", aboutIndex);
      QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                        Q_ARG(int, aboutIndex), Q_ARG(int, 0)));
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = menuList->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-.uno:About" &&
                  entry->isVisible() && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name),
               QString("About LibreOffice Modern"));
      if (keyboardActivation) {
        menuList->forceActiveFocus();
        QTRY_VERIFY(menuList->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(entry);
      }
      QTRY_VERIFY(!popup->property("visible").toBool());
      QTRY_VERIFY(dialog->property("visible").toBool());
    };

    openAbout(false);
    if (QTest::currentTestFailed())
      return;
    QCOMPARE(dialog->property("title").toString(),
             QString("About LibreOffice Modern"));
    auto *product = findItem("classicAboutProductName");
    auto *description = findItem("classicAboutDescription");
    auto *heading = findItem("classicAboutVersionHeading");
    auto *version = findItem("classicAboutApplicationVersion");
    auto *engineText = findItem("classicAboutWriterEngine");
    auto *engineBuild = findItem("classicAboutWriterBuild");
    auto *interfaceText = findItem("classicAboutUserInterface");
    auto *language = findItem("classicAboutLanguage");
    auto *close = findItem("classicAboutClose");
    QVERIFY(product && description && heading && version && engineText &&
            engineBuild && interfaceText && language && close);
    QCOMPARE(product->property("text").toString(),
             QString("LibreOffice Modern"));
    QCOMPARE(description->property("text").toString(),
             QString("LibreOffice Modern provides a Qt Quick interface for "
                     "LibreOffice Writer."));
    QCOMPARE(heading->property("text").toString(),
             QString("Version Information"));
    QCOMPARE(version->property("text").toString(), QString("0.1"));
    QVERIFY(!engineText->isVisible());
    QVERIFY(!engineBuild->isVisible());
    QCOMPARE(interfaceText->property("text").toString(), QString("Qt Quick"));
    QCOMPARE(language->property("text").toString(), QString("English"));
    QTRY_VERIFY(close->hasActiveFocus());
    auto *closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(closeAccessible && !closeAccessible->state().disabled);
    QCOMPARE(closeAccessible->text(QAccessible::Name), QString("Close"));
    QCOMPARE(closeAccessible->text(QAccessible::Description),
             QString("Close About dialog"));
    capture("classic-about-en-no-document");

    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTest::qWait(50);
    QVERIFY(dialog->property("visible").toBool());
    QVERIFY(!session->ready());

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("关于 LibreOffice Modern"));
    QTRY_COMPARE(description->property("text").toString(),
                 QString::fromUtf8("LibreOffice Modern 通过 Qt Quick 提供 "
                                   "LibreOffice Writer 界面。"));
    QTRY_COMPARE(heading->property("text").toString(),
                 QString::fromUtf8("版本信息"));
    QTRY_COMPARE(language->property("text").toString(),
                 QString::fromUtf8("简体中文"));
    QTRY_COMPARE(close->property("text").toString(),
                 QString::fromUtf8("关闭"));
    closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(closeAccessible);
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString::fromUtf8("关闭"));
    capture("classic-about-zh-no-document");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(uiLanguage->setLocale("en"));

    const auto originalBytes = bytes(source);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    const auto epoch = session->documentEpoch();
    const bool undoEnabled = commands->get("edit.undo")->enabled;
    const bool redoEnabled = commands->get("edit.redo")->enabled;
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    openAbout(true);
    if (QTest::currentTestFailed())
      return;
    QTRY_VERIFY(engineText->isVisible());
    QTRY_VERIFY(engineBuild->isVisible());
    QVERIFY(engineText->property("text").toString().contains("25.8.3.2"));
    QVERIFY(!engineText->property("text").toString().contains('{'));
    const auto runtimeBuildId =
        QJsonDocument::fromJson(session->runtimeVersion().toUtf8())
            .object()
            .value(QStringLiteral("BuildId"))
            .toString();
    QVERIFY2(lm::RuntimeManifest::isValidatedBuild(runtimeBuildId),
             qPrintable(runtimeBuildId));
    QVERIFY(engineBuild->property("text").toString().startsWith(
        runtimeBuildId.left(7)));
    QVERIFY(engineBuild->property("text").toString().endsWith("..."));
    auto *buildAccessible = QAccessible::queryAccessibleInterface(engineBuild);
    QVERIFY(buildAccessible);
    QVERIFY(buildAccessible->text(QAccessible::Name).contains(runtimeBuildId));
    QCOMPARE(dialog->property("writerRuntimeVersion").toString(),
             session->runtimeVersion());
    capture("classic-about-readonly-runtime");
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_S,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTest::qWait(50);
    QVERIFY(dialog->property("visible").toBool());
    QVERIFY(!window->property("literalReplaceOpen").toBool());
    QVERIFY(!window->property("saveAsOpen").toBool());
    pressRenderedButton(close);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(!session->dirty());
    QCOMPARE(commands->get("edit.undo")->enabled, undoEnabled);
    QCOMPARE(commands->get("edit.redo")->enabled, redoEnabled);
    QCOMPARE(bytes(source), originalBytes);
  }
  void classicKeyboardAndAccessibility() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/keyboard-writer.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    auto *bold = findItem("tool-writer.bold");
    auto *italic = findItem("tool-writer.italic");
    QVERIFY(bold && italic && bold->isEnabled() && italic->isEnabled());
    bold->forceActiveFocus();
    QTRY_VERIFY(bold->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(italic->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(bold->hasActiveFocus());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    auto *accessible = QAccessible::queryAccessibleInterface(bold);
    QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    QVERIFY(accessible->state().focused && !accessible->state().disabled);
    QVERIFY(accessible->state().checkable && accessible->state().checked);
    capture("classic-keyboard-checked");
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    QVERIFY(accessible->state().checkable && !accessible->state().checked);
    auto *actions = accessible->actionInterface();
    QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), 3);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTest::keyClick(window, Qt::Key_Enter);
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    for (const auto &uno : {".uno:CharFontName", ".uno:FontHeight", ".uno:StyleApply"}) {
      auto *field = findItem(QString("classic-reference-") + uno);
      auto *a = QAccessible::queryAccessibleInterface(field);
      QTRY_VERIFY(field && field->isEnabled());
      QVERIFY(a && !a->state().disabled);
      QVERIFY(!a->text(QAccessible::Name).contains("not implemented"));
    }
    click("classic-menu-1");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(findItem("classic-menu-1")->hasActiveFocus());
    session->close(true);
    QTRY_VERIFY(!session->ready());
    const auto readonly = temporary.path() + "/readonly-keyboard.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly validation.odt");
    QVERIFY(QFile::copy(fixture, readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    QTRY_VERIFY(!bold->isEnabled() && !italic->isEnabled());
    QVERIFY(accessible->state().disabled);
    const auto count = dispatched.size();
    click("tool-writer.bold");
    actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void ownedWriterEvidence() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    session->createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentUrl().isEmpty(),
                             20000);
    QVERIFY(!window->property("writerStartPanelVisible").toBool());
    auto *formatMenu = findItem("classic-menu-4");
    QVERIFY(formatMenu && formatMenu->isVisible());
    QCOMPARE(formatMenu->property("text").toString(), QString("Format"));
    const auto menuRect =
        formatMenu
            ->mapRectToScene(
                QRectF(2, 2, formatMenu->width() - 4, formatMenu->height() - 4))
            .toAlignedRect();
    const auto menuBefore = window->grabWindow().copy(
        QRect(menuRect.topLeft() * window->devicePixelRatio(),
              menuRect.size() * window->devicePixelRatio()));
    const auto owned = temporary.path() + "/owned-writer.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), owned));
    QSignalSpy nativeStates(session, &lm::DocumentSession::commandState);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    QVERIFY(document->clip());
    qInfo() << "canvas scene" << document->mapToScene(QPointF()) << "size"
            << document->size() << "parent"
            << document->parentItem()->position() << "grandparent"
            << document->parentItem()->parentItem()->position();
    QVERIFY(document->mapToScene(QPointF()).y() >=
            findItem("classicFormatToolbar")->mapToScene(QPointF()).y() +
                findItem("classicFormatToolbar")->height());
    QTRY_VERIFY_WITH_TIMEOUT(
        session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("writer-live");
    checkOfficialToolbarGroups();
    QVERIFY(formatMenu->isVisible());
    QCOMPARE(formatMenu->property("text").toString(), QString("Format"));
    const auto menuAfter = window->grabWindow().copy(
        QRect(menuRect.topLeft() * window->devicePixelRatio(),
              menuRect.size() * window->devicePixelRatio()));
    QCOMPARE(menuAfter, menuBefore); // Native tiles cannot overdraw chrome.
    for (const auto size :
         {QSize(1280, 800), QSize(2560, 1440), QSize(3840, 2160)}) {
      window->resize(size);
      for (double zoom : {.5, 1., 3.}) {
        document->setProperty("zoom", zoom);
        QTest::qWait(30);
        QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
        QVERIFY2(session->error().isEmpty(), qPrintable(session->error()));
        QVERIFY(session->ready());
        qInfo() << "actual Qt viewport" << size << "DPR"
                << window->devicePixelRatio() << "zoom" << zoom << "cacheKiB"
                << session->cacheKiB() << "paint requests"
                << session->paintRequests();
      }
    }
    window->resize(1280, 800);
    // Check the actual click route after separator removal, on an owned document.
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    // Observe candidate value contracts without dispatching an unregistered command.
    QJsonObject observations;
    for (const auto &uno : {".uno:FontHeight", ".uno:CharFontName", ".uno:StyleApply"}) {
      QJsonArray values;
      for (const auto &event : nativeStates)
        if (event[0].toString() == uno) values.append(event[1].toString());
      observations[uno] = QJsonObject{{"values", values},
                                     {"state", values.isEmpty() ? "NOT OBSERVED" : "OBSERVED"},
                                     {"commandDispatched", false}};
    }
    QFile contracts(evidence + "/formatting-command-observations.json");
    QVERIFY(contracts.open(QIODevice::WriteOnly));
    contracts.write(QJsonDocument(QJsonObject{
        {"sourceCommit", designLabSourceCommit()},
        {"observations", observations},
        {"boundary", "Read-only native callback observation; not parameter/mixed-selection/feature acceptance"}}).toJson());
    QVERIFY(!commands->get("writer.bold")->checked);
    auto *bold = findItem("tool-writer.bold");
    QVERIFY(bold && bold->isEnabled());
    QVERIFY(findItem("classicFormatToolbar")->isAncestorOf(bold));
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click("tool-writer.bold");
    QCOMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched[0][0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(),
                             10000);
    auto *undo = findItem("tool-edit.undo");
    QVERIFY(undo);
    QVERIFY(findItem("classicStandardToolbar")->isAncestorOf(undo));
    QTRY_VERIFY_WITH_TIMEOUT(undo->isEnabled(), 10000);
    click("tool-edit.undo");
    QCOMPARE(dispatched.size(), 2);
    QCOMPARE(dispatched[1][0].toString(), QString("edit.undo"));
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    QVERIFY2(session->error().isEmpty(), qPrintable(session->error()));
    qInfo() << "Classic click dispatch: writer.bold -> native checked true;"
               " edit.undo -> native checked false";
    session->close(true);
    QTRY_VERIFY(!session->ready());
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
  app.setApplicationName("ClassicShellChromeUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicShellChromeUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicShellChromeUiTests.moc"
