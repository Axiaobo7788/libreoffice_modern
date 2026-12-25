// Classic UI character formatting, fonts, styles & Character dialog workflows.
#include "tests/support/ClassicUiHarness.h"
#include "document/ModernDocumentView.h"
#include "engine/KitCharacterTransaction.h"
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
#include <QQmlIncubator>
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
#include "tests/ui/ClassicToolbarInspection.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QSignalMapper>

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicCharacterStylesUiTests : public QObject {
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
  void classicStylesMenuEntry_data() {
    QTest::addColumn<bool>("keyboard");
    QTest::addColumn<int>("rootIndex");
    QTest::addColumn<QString>("entryUno");
    QTest::addColumn<bool>("useDrawer");
    QTest::newRow("view-mouse") << false << 2 << ".uno:ViewSidebarStyles" << false;
    QTest::newRow("view-keyboard") << true << 2 << ".uno:ViewSidebarStyles" << false;
    QTest::newRow("styles-mouse") << false << 5 << ".uno:DesignerDialog" << false;
    QTest::newRow("styles-keyboard") << true << 5 << ".uno:DesignerDialog" << false;
    QTest::newRow("narrow-view-mouse") << false << 2 << ".uno:ViewSidebarStyles" << true;
    QTest::newRow("narrow-styles-keyboard") << true << 5 << ".uno:DesignerDialog" << true;
  }
  void classicStylesMenuEntry() {
    QFETCH(bool, keyboard);
    QFETCH(int, rootIndex);
    QFETCH(QString, entryUno);
    QFETCH(bool, useDrawer);
    const auto fixture =
        QUrl::fromLocalFile(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    if (!session->ready())
      session->open(fixture);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    configure(0, 0, false, false, "en");
    window->resize(useDrawer ? QSize(800, 770) : QSize(1280, 800));
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto epochBefore = session->documentEpoch();
    const bool dirtyBefore = session->dirty();
    auto *drawer = window->findChild<QObject *>("inspectorDrawer");
    QVERIFY(drawer);
    auto cleanup = qScopeGuard([&] {
      if (useDrawer && drawer->property("visible").toBool()) {
        if (auto *sidebar = findItem("classicSidebar"))
          sidebar->setProperty("deck", 0);
        QMetaObject::invokeMethod(drawer, "close");
        QTRY_VERIFY(!drawer->property("visible").toBool());
      }
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    QTRY_VERIFY(chrome->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QQuickItem *rootMenu = nullptr;
    QTRY_VERIFY((rootMenu = findItem(QString("classic-menu-%1").arg(rootIndex))) &&
                rootMenu->isVisible() && rootMenu->isEnabled());
    QSignalSpy requested(chrome, SIGNAL(stylesRequested()));
    // Focus and activate the real menubar entry before inspecting the popup.
    // A queued RowLayout pass can otherwise make a stale scene coordinate hit
    // an adjacent root menu while the production chrome settles.
    rootMenu->forceActiveFocus();
    QTRY_VERIFY(rootMenu->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 rootIndex == 2 ? QString("View") : QString("Styles"));
    auto *menuList = findItem("classicMenuEntries");
    QTRY_VERIFY(menuList && menuList->isVisible());
    QQuickItem *stylesEntry = nullptr;
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    int stylesIndex = -1;
    for (int index = 0; index < items.size(); ++index)
      if (scriptVariant(items[index]).toMap().value("uno").toString() ==
          entryUno) {
        stylesIndex = index;
        break;
      }
    QVERIFY2(stylesIndex >= 0,
             qPrintable(QString("missing official %1 model entry")
                            .arg(entryUno)));
    menuList->setProperty("currentIndex", stylesIndex);
    QVERIFY(QMetaObject::invokeMethod(
        menuList, "positionViewAtIndex", Q_ARG(int, stylesIndex),
        Q_ARG(int, 0)));
    QTRY_VERIFY((stylesEntry = menuList->property("currentItem")
                                   .value<QQuickItem *>()) &&
                stylesEntry->objectName() == "classic-menu-entry-" + entryUno &&
                stylesEntry->isVisible());
    QVERIFY(stylesEntry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(stylesEntry);
    QVERIFY(entryAccessible);
    QCOMPARE(entryAccessible->text(QAccessible::Name), QString("Styles"));
    QVERIFY(!entryAccessible->state().disabled);

    if (keyboard) {
      menuList->forceActiveFocus();
      QTRY_VERIFY(menuList->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(stylesEntry);
    }

    QTRY_COMPARE(requested.size(), 1);
    if (useDrawer)
      QTRY_VERIFY(drawer->property("opened").toBool());
    else
      QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    auto *styleList = findItem("classicParagraphStyleList");
    auto *railEntry = findItem("classicSidebarRail-StyleListDeck");
    QVERIFY(sidebar && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 1);
    QVERIFY(styleList && styleList->isVisible());
    if (!useDrawer)
      QVERIFY(railEntry && railEntry->property("checked").toBool());
    auto *listAccessible = QAccessible::queryAccessibleInterface(styleList);
    QVERIFY(listAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name), QString("Style List"));
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);
    capture(QString("classic-%1-styles-%2%3")
                .arg(rootIndex == 2 ? "view" : "manage")
                .arg(keyboard ? "keyboard" : "mouse")
                .arg(useDrawer ? "-narrow" : ""));
    if (useDrawer) {
      QTRY_VERIFY(styleList->hasActiveFocus());
#if (defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)) || defined(Q_OS_WIN)
      QTest::keyClick(window, Qt::Key_F11);
      QTRY_VERIFY(!drawer->property("visible").toBool());
      auto *document = findItem("documentView");
      QTRY_VERIFY(document && document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_F11);
      QTRY_VERIFY(drawer->property("opened").toBool() && styleList->hasActiveFocus());
#endif
    }
  }
  void classicQuickStylesMenuWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/Quick Styles menu owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("styles validation.odt"), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *chrome = findItem("classicChrome");
    auto *document = findItem("documentView");
    auto *paragraphCommand = commands->get("writer.paragraphStyle");
    auto *characterCommand = commands->get("writer.characterStyle");
    QVERIFY(chrome && document && paragraphCommand && characterCommand);
    QTRY_VERIFY(paragraphCommand->enabled && session->textContextValid());
    const auto initialParagraphStyle = paragraphCommand->value;
    QVERIFY(!initialParagraphStyle.isEmpty());
    const auto epoch = session->documentEpoch();
    QSignalSpy paragraphRequested(
        chrome, SIGNAL(paragraphStyleRequested(QString)));
    QSignalSpy characterRequested(
        chrome, SIGNAL(characterStyleRequested(QString)));

    auto openStyleEntry = [&](const QString &uno, QQuickItem *&entry,
                              QQuickItem *&menuList) {
      QQuickItem *stylesMenu = nullptr;
      QTRY_VERIFY((stylesMenu = findItem("classic-menu-5")) &&
                  stylesMenu->isVisible() && stylesMenu->isEnabled());
      stylesMenu->forceActiveFocus();
      QTRY_VERIFY(stylesMenu->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(popup);
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Styles"));
      // The Popup's opened handler resets the ListView to the first row.
      // Select the target only after that handler has completed.
      QTRY_VERIFY(popup->property("opened").toBool());
      menuList = findItem("classicMenuEntries");
      QVERIFY(menuList && menuList->isVisible());
      const auto items = scriptVariant(
          chrome->property("currentItems")).toList();
      int index = -1;
      for (int candidate = 0; candidate < items.size(); ++candidate)
        if (scriptVariant(items[candidate]).toMap().value("uno").toString()
            == uno) {
          index = candidate;
          break;
        }
      QVERIFY2(index >= 0, qPrintable("missing official Quick Style " + uno));
      menuList->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          menuList, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = menuList->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + uno &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    QQuickItem *menuList = nullptr;
    openStyleEntry(".uno:TitleParaStyle", entry, menuList);
    QVERIFY(entry->isEnabled());
    auto target = scriptVariant(entry->property("modelData")).toMap();
    QCOMPARE(target.value("styleName").toString(), QString("Title"));
    QCOMPARE(target.value("styleFamily").toString(),
             QString("ParagraphStyles"));
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && entryAccessible->state().checkable &&
            !entryAccessible->state().disabled);
    capture("classic-quick-styles-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE(paragraphRequested.size(), 1);
    QCOMPARE(paragraphRequested.last()[0].toString(), QString("Title"));
    QTRY_COMPARE(paragraphCommand->value, QString("Title"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->documentEpoch(), epoch);
    QTRY_VERIFY(document->hasActiveFocus());

    openStyleEntry(".uno:TitleParaStyle", entry, menuList);
    QTRY_VERIFY(entry->property("checked").toBool());
    capture("classic-quick-style-title-checked");
    QVERIFY(menuList);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->findChild<QObject *>("classicReferenceMenu")
                     ->property("visible").toBool());

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(paragraphCommand->value, initialParagraphStyle);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(paragraphCommand->value, QString("Title"));

    document->forceActiveFocus();
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(characterCommand->enabled);
    openStyleEntry(".uno:StrongEmphasisCharStyle", entry, menuList);
    QVERIFY(entry->isEnabled());
    target = scriptVariant(entry->property("modelData")).toMap();
    QCOMPARE(target.value("styleName").toString(),
             QString("Strong Emphasis"));
    QCOMPARE(target.value("styleFamily").toString(),
             QString("CharacterStyles"));
    entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && entryAccessible->state().checkable &&
            !entryAccessible->state().disabled);
    // Public LOK exposes no current CharacterStyles identity. Keep the
    // official radio semantics without fabricating a selected row.
    QVERIFY(!entry->property("checked").toBool());
    QVERIFY(menuList && menuList->isVisible());
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus() && entry->isEnabled());
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>(),
                 entry);
    auto *menuWindow = menuList->window();
    QVERIFY(menuWindow);
    QTest::keyClick(menuWindow, Qt::Key_Return);
    QTRY_COMPARE(characterRequested.size(), 1);
    QCOMPARE(characterRequested.last()[0].toString(),
             QString("Strong Emphasis"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-quick-style-character-applied");

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!commands->get("writer.bold")->checked);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(paragraphCommand->value, QString("Title"));
    document->forceActiveFocus();
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QVERIFY(!session->dirty());

    // A menu action is deferred until the popup has restored focus. A new
    // document opened in that interval must invalidate the captured epoch and
    // context rather than receiving the old Quick Style.
    openStyleEntry(".uno:TitleParaStyle", entry, menuList);
    const auto staleTarget = entry->property("modelData");
    const auto requestsBeforeStale = paragraphRequested.size();
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, staleTarget)));
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QCOMPARE(paragraphRequested.size(), requestsBeforeStale);
    openStyleEntry(".uno:TitleParaStyle", entry, menuList);
    QVERIFY(!entry->isEnabled());
    entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && entryAccessible->state().disabled);
    capture("classic-quick-styles-readonly");
    QVERIFY(menuList);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Escape);
    QCOMPARE(paragraphRequested.size(), 1);
    QCOMPARE(characterRequested.size(), 1);
    QVERIFY(!session->dirty());
  }
  void classicTextContextQuickStylesWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/Context Quick Styles owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("styles validation.odt"), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *chrome = findItem("classicChrome");
    auto *document = findItem("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    auto *menuList = findItem("classicMenuEntries");
    auto *paragraphCommand = commands->get("writer.paragraphStyle");
    auto *characterCommand = commands->get("writer.characterStyle");
    QVERIFY(chrome && document && popup && cascade && paragraphCommand &&
            characterCommand);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(paragraphCommand->enabled && session->textContextValid());
    const auto initialParagraphStyle = paragraphCommand->value;
    QVERIFY(!initialParagraphStyle.isEmpty());
    QSignalSpy paragraphRequested(
        chrome, SIGNAL(paragraphStyleRequested(QString)));
    QSignalSpy characterRequested(
        chrome, SIGNAL(characterStyleRequested(QString)));

    auto openContextStyle = [&](const QString &parentUno,
                                const QString &childUno,
                                QQuickItem *&entry) {
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Menu);
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_VERIFY(chrome->property("documentContextMenu").toBool());
      QTRY_VERIFY((menuList = findItem("classicMenuEntries")) &&
                  menuList->isVisible());
      const auto selectEntry = [&](const QString &uno, QQuickItem *&target) {
        const auto items =
            scriptVariant(chrome->property("currentItems")).toList();
        int index = -1;
        for (int candidate = 0; candidate < items.size(); ++candidate)
          if (scriptVariant(items[candidate]).toMap().value("uno").toString()
              == uno) {
            index = candidate;
            break;
          }
        QVERIFY2(index >= 0, qPrintable("missing context style " + uno));
        menuList->setProperty("currentIndex", index);
        QVERIFY(QMetaObject::invokeMethod(
            menuList, "positionViewAtIndex", Q_ARG(int, index),
            Q_ARG(int, 0)));
        QTRY_VERIFY((target = menuList->property("currentItem")
                                 .value<QQuickItem *>()) &&
                    target->objectName() == "classic-menu-entry-" + uno &&
                    target->isVisible());
      };
      QQuickItem *parent = nullptr;
      selectEntry(parentUno, parent);
      QVERIFY(parent->isEnabled());
      pressRenderedButton(parent);
      QTRY_VERIFY(popup->property("visible").toBool() &&
                  cascade->property("visible").toBool());
      menuList = cascade->findChild<QQuickItem *>(
          "classicMenuEntries", Qt::FindChildrenRecursively);
      QVERIFY(menuList && menuList->isVisible());
      selectEntry(childUno, entry);
    };

    QQuickItem *entry = nullptr;
    openContextStyle(".uno:ParagraphMenu", ".uno:Heading2ParaStyle", entry);
    QVERIFY(entry->isEnabled());
    auto target = scriptVariant(entry->property("modelData")).toMap();
    QCOMPARE(target.value("styleName").toString(), QString("Heading 2"));
    QCOMPARE(target.value("styleFamily").toString(),
             QString("ParagraphStyles"));
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().disabled);
    capture("classic-context-quick-style-paragraph");
    pressRenderedButton(entry);
    QTRY_COMPARE(paragraphRequested.size(), 1);
    QCOMPARE(paragraphRequested.last()[0].toString(), QString("Heading 2"));
    QTRY_COMPARE(paragraphCommand->value, QString("Heading 2"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(paragraphCommand->value, initialParagraphStyle);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(paragraphCommand->value, QString("Heading 2"));

    document->forceActiveFocus();
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(session->textSelectionValid() && characterCommand->enabled);
    openContextStyle(".uno:CharacterMenu",
                     ".uno:StrongEmphasisCharStyle", entry);
    QVERIFY(entry->isEnabled());
    target = scriptVariant(entry->property("modelData")).toMap();
    QCOMPARE(target.value("styleName").toString(),
             QString("Strong Emphasis"));
    QCOMPARE(target.value("styleFamily").toString(),
             QString("CharacterStyles"));
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().disabled);
    QVERIFY(!entry->property("checked").toBool());
    entry->forceActiveFocus();
    QTRY_VERIFY(entry->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(characterRequested.size(), 1);
    QCOMPARE(characterRequested.last()[0].toString(),
             QString("Strong Emphasis"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-context-quick-style-character");

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(paragraphCommand->value, QString("Heading 2"));
    document->forceActiveFocus();
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    openContextStyle(".uno:ParagraphMenu", ".uno:Heading2ParaStyle", entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    capture("classic-context-quick-styles-readonly");
    QTest::keyClick(window, Qt::Key_Escape);
    QVERIFY(!session->dirty());
  }
  void classicParagraphStyleSelector() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/style selector 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("styles validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *field = findItem("classic-reference-.uno:StyleApply");
    auto *editor = findItem("fontSelectorEditor-writer.paragraphStyle");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(field && editor && document);
    QTRY_VERIFY(field->isEnabled());
    QTRY_COMPARE(field->property("editText").toString(), QString("LMBodyA"));
    QCOMPARE(field->property("model").toStringList(), session->paragraphStyles());
    // This native document does not initially send font callbacks. An empty
    // native value must stay empty when the nonempty font model is installed.
    for (const auto &id : {"writer.fontName", "writer.fontSize"}) {
      if (!commands->get(id)->stateObserved) {
        auto *unknown = findItem(QString("classic-reference-") + (QString(id)=="writer.fontName" ? ".uno:CharFontName" : ".uno:FontHeight"));
        QVERIFY(!unknown->isEnabled());
        QTRY_VERIFY(unknown->property("editText").toString().isEmpty());
      }
    }
    auto *accessible = QAccessible::queryAccessibleInterface(editor);
    QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph style"));
    auto *fieldAccessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(fieldAccessible && fieldAccessible->text(QAccessible::Description).contains("selected paragraphs"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-style-initial");
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Unknown style must not be created")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(field->property("inputError").toBool());
    QVERIFY(editor->hasActiveFocus() && !session->dirty());
    QCOMPARE(dispatched.size(), 0);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(field->property("editText").toString(), QString("LMBodyA"));
    // Native cursor changes establish font state; disabled fields are correctly
    // skipped by Qt traversal until that state is known.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    QTRY_VERIFY(commands->get("writer.fontName")->enabled && commands->get("writer.fontSize")->enabled);
    auto *updateStyle = findItem("tool-writer.updateParagraphStyle");
    auto *createStyle = findItem("tool-writer.createParagraphStyle");
    QVERIFY(updateStyle && updateStyle->isEnabled() &&
            createStyle && createStyle->isEnabled());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(updateStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(createStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(findItem("fontSelectorEditor-writer.fontName")->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(createStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(updateStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(editor->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    capture("classic-style-mixed-cursor");
    dispatched.clear();
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Heading 1")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.paragraphStyle")->value, QString("Heading 1"), 10000);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-style-heading");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("Heading 1"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(field->property("editText").toString(), QString("Heading 1"));
    const auto count = dispatched.size();
    QTest::mouseClick(window, Qt::LeftButton, {},
        field->mapToScene(QPointF(field->width() - 10, field->height() / 2)).toPoint());
    auto *popup = field->property("popup").value<QObject *>();
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    capture("classic-style-popup");
    QTest::keyClick(window, Qt::Key_Down);
    const int choice = field->property("highlightedIndex").toInt();
    QVERIFY(choice >= 0 && choice < session->paragraphStyles().size());
    const auto chosen = session->paragraphStyles().at(choice);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.paragraphStyle")->value, chosen, 10000);
    QCOMPARE(dispatched.size(), count + 1);
    QTRY_VERIFY(document->hasActiveFocus());
    session->close(true);
    QTRY_COMPARE(field->property("count").toInt(), 0);
    QVERIFY(!field->isEnabled() && field->property("editText").toString().isEmpty());
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !field->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(field)->state().disabled);
    capture("classic-style-readonly");
    QVERIFY(!session->dirty());
  }
  void classicParagraphStyleUpdateWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned =
        temporary.path() + "/style update UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-update-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *button = findItem("tool-writer.updateParagraphStyle");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *action = commands->get("writer.updateParagraphStyle");
    QVERIFY(button && document && action);
    QTRY_VERIFY(button->isVisible() && button->isEnabled() &&
                action->enabled && action->stateObserved &&
                action->value == "LMBodyA");
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && accessible->role() == QAccessible::Button);
    // The official Formatting toolbar label from WriterCommands.xcu is
    // "Update"; the registry's longer palette label stays internal.
    QCOMPARE(accessible->text(QAccessible::Name), QString("Update"));
    QVERIFY(!accessible->state().disabled);
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleUpdateFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    capture("classic-style-update-ready");
    document->forceActiveFocus();
    QVERIFY(document->hasActiveFocus());
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.updateParagraphStyle"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    capture("classic-style-update-applied");

    QVERIFY(commands->trigger("edit.undo"));
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(button->isEnabled());
    button->forceActiveFocus();
    QVERIFY(button->hasActiveFocus());
    const auto beforeKeyboard = finished.size();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), beforeKeyboard + 1, 10000);
    QVERIFY(finished.last()[3].toBool());
    QTRY_VERIFY(button->hasActiveFocus());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!button->isEnabled() && !action->enabled);
    accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && accessible->state().disabled);
    const auto dispatchCount = triggered.size();
    pressRenderedButton(button);
    QCOMPARE(triggered.size(), dispatchCount);
    QVERIFY(!session->dirty());
    capture("classic-style-update-readonly");
  }
  void classicParagraphStyleCreationWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned =
        temporary.path() + "/style creation UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-creation-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button = findItem("tool-writer.createParagraphStyle");
    auto *action = commands->get("writer.createParagraphStyle");
    QVERIFY(document && button && action);
    QTRY_VERIFY(button->isVisible() && button->isEnabled() &&
                action->enabled &&
                session->paragraphStyleCreationAvailable());
    auto *buttonAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(buttonAccessible &&
            buttonAccessible->role() == QAccessible::Button);
    // WriterCommands.xcu supplies the official compact toolbar label.
    QCOMPARE(buttonAccessible->text(QAccessible::Name), QString("New"));
    QVERIFY(!buttonAccessible->state().disabled);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleCreationFinished);

    // The original top-level Styles menu reaches the same typed action.
    auto *stylesMenu = findItem("classic-menu-5");
    QVERIFY(stylesMenu);
    pressRenderedButton(stylesMenu);
    QQuickItem *menuEntry = nullptr;
    QTRY_VERIFY((menuEntry = findItem(
                     "classic-menu-entry-writer.createParagraphStyle")) &&
                menuEntry->isVisible() && menuEntry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(menuEntry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!menuEntry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             menuEntry->property("displayLabel").toString());
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    int createIndex = -1;
    for (int i = 0; i < menuList->property("count").toInt(); ++i) {
      menuList->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *candidate =
          menuList->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() ==
                           "classic-menu-entry-writer.createParagraphStyle") {
        createIndex = i;
        break;
      }
    }
    QVERIFY(createIndex >= 0);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    auto *dialog =
        window->findChild<QObject *>("paragraphStyleCreationDialog");
    QVERIFY(dialog);
    QTRY_COMPARE(triggered.size(), 1);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *field = findItem("paragraphStyleCreationName");
    auto *accept = findItem("paragraphStyleCreationAccept");
    auto *cancel = findItem("paragraphStyleCreationCancel");
    QVERIFY(field && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                field->hasActiveFocus());
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.createParagraphStyle"));
    QVERIFY(!accept->isEnabled() && !session->dirty());
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // Toolbar mouse activation, keyboard editing and Return submission
    // exercise the user-facing dialog while the typed API remains the
    // mutation owner.
    pressRenderedButton(button);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                field->hasActiveFocus());
    QCOMPARE(triggered.size(), 2);
    auto *fieldAccessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(fieldAccessible &&
            fieldAccessible->role() == QAccessible::EditableText);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),
             QString("New paragraph style name"));
    const auto guardedEpoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_S,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(session->documentEpoch(), guardedEpoch);
    QVERIFY(dialog->property("visible").toBool() &&
            field->hasActiveFocus());
    for (char ch : QByteArray("LMBodyA"))
      QTest::keyClick(window, ch);
    QTRY_VERIFY(!accept->isEnabled());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("LM UI Style"))
      QTest::keyClick(window, ch);
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-style-creation-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value,
                 QString("LM UI Style"));
    QTRY_VERIFY(session->paragraphStyles().contains("LM UI Style"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-style-creation-applied");

    // A document switch invalidates the old request context and readonly
    // state disables both the original action and its rendered toolbar entry.
    button->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!button->isEnabled() && !action->enabled);
    buttonAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(buttonAccessible && buttonAccessible->state().disabled);
    QVERIFY(!session->dirty());
    capture("classic-style-creation-readonly");
  }
  void classicSidebarRevealsCurrentParagraphStyle() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("inspectorOpen", false);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-sidebar-style-reveal-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->resize(1440, 900);
    });
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/sidebar style reveal.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("sidebar styles validation.odt"), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *style = commands->get("writer.paragraphStyle");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *rail = findItem("classicSidebarRail-StyleListDeck");
    auto *list = findItem("classicParagraphStyleList");
    QVERIFY(style && document && rail && list);

    const QString firstStyle = "SampleStyle40";
    const QString secondStyle = "SampleStyle01";
    const int firstIndex = session->paragraphStyles().indexOf(firstStyle);
    const int secondIndex = session->paragraphStyles().indexOf(secondStyle);
    QVERIFY(firstIndex >= 30 && secondIndex >= 0 && firstIndex - secondIndex >= 30);
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    const auto visibleCurrentStyle = [&](int index) {
      auto *row = findItem("classicParagraphStyle-" + QString::number(index), list);
      if (!row || !row->isVisible())
        return false;
      const auto top = row->mapToItem(list, QPointF()).y();
      auto *accessible = QAccessible::queryAccessibleInterface(row);
      return top >= -1 && top + row->height() <= list->height() + 1 &&
             accessible && accessible->state().selected && !row->hasActiveFocus();
    };

    QTRY_VERIFY(style->stateObserved && style->value == firstStyle);
    pressRenderedButton(rail);
    QTRY_VERIFY(list->isVisible() && visibleCurrentStyle(firstIndex));
    capture("classic-sidebar-style-reveal-open");
    pressRenderedButton(rail);
    QTRY_VERIFY(!list->isVisible());

    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(style->stateObserved && style->value == secondStyle);
    pressRenderedButton(rail);
    QTRY_VERIFY(list->isVisible() && visibleCurrentStyle(secondIndex));
    capture("classic-sidebar-style-reveal-reopen");
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
  }
  void classicParagraphStyleSidebarWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("inspectorOpen", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/style sidebar UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-sidebar-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *stylesDeck = findItem("classicSidebarRail-StyleListDeck");
    QVERIFY(document && stylesDeck && stylesDeck->isVisible());
    pressRenderedButton(stylesDeck);
    auto *list = findItem("classicParagraphStyleList");
    QVERIFY(list && list->isVisible());
    QTRY_COMPARE(list->property("count").toInt(),
                 session->paragraphStyles().size());
    auto *listAccessible = QAccessible::queryAccessibleInterface(list);
    QVERIFY(listAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name), QString("Style List"));
    const int bodyB = session->paragraphStyles().indexOf("LMBodyB");
    QVERIFY(bodyB >= 0);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, bodyB), Q_ARG(int, 0)));
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(bodyB))) &&
        row->isVisible());
    auto *rowAccessible = QAccessible::queryAccessibleInterface(row);
    QVERIFY(rowAccessible);
    QCOMPARE(rowAccessible->text(QAccessible::Name), QString("LMBodyB"));
    QVERIFY(!rowAccessible->state().selected);
    capture("classic-style-sidebar-ready");

    // Official StyleList activates a style from the list. Select through the
    // real pointer surface and activate with its keyboard contract, then reset
    // the owned document before destructive work. Qt's offscreen synthetic
    // double-click does not drive this delegate reliably; the production
    // double-tap handler remains available for real pointer input.
    auto *styleCommand = commands->get("writer.paragraphStyle");
    QVERIFY(styleCommand);
    QTRY_VERIFY(styleCommand->enabled && session->textContextValid());
    const auto rowCenter =
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint();
    QTest::mouseClick(window, Qt::LeftButton, {}, rowCenter);
    QTRY_COMPARE(list->property("currentIndex").toInt(), bodyB);
    auto *sidebar = findItem("classicSidebar");
    QVERIFY(sidebar);
    QSignalSpy applicationRequested(
        sidebar, SIGNAL(paragraphStyleApplicationRequested(QString)));
    QSignalSpy registryTriggered(commands,
                                 &lm::CommandRegistry::triggered);
    row->forceActiveFocus();
    QTRY_VERIFY(row->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(applicationRequested.size(), 1);
    QTRY_COMPARE(registryTriggered.size(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(
        commands->get("writer.paragraphStyle")->value,
        QString("LMBodyB"), 10000);
    QTRY_VERIFY(row->property("highlighted").toBool());
    QTRY_VERIFY(rowAccessible->state().selected);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    // The official second family is now backed by the native
    // CharacterStyles catalogue. StyleApply's callback remains paragraph-only,
    // so this surface deliberately exposes no guessed current-style highlight.
    auto *characterFamily = findItem("classicStylesFamily-Character");
    auto *paragraphFamily = findItem("classicStylesFamily-Paragraph");
    QVERIFY(characterFamily && paragraphFamily && characterFamily->isEnabled());
    auto *characterFamilyAccessible =
        QAccessible::queryAccessibleInterface(characterFamily);
    QVERIFY(characterFamilyAccessible &&
            characterFamilyAccessible->text(QAccessible::Name) ==
                QString("Character Styles"));
    pressRenderedButton(characterFamily);
    QTRY_VERIFY(characterFamily->property("checked").toBool() &&
                !paragraphFamily->property("checked").toBool());
    QTRY_COMPARE(list->property("count").toInt(),
                 session->characterStyles().size());
    const int strong = session->characterStyles().indexOf("Strong Emphasis");
    QVERIFY(strong >= 0);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, strong), Q_ARG(int, 0)));
    QTRY_VERIFY((row = findItem(
        "classicCharacterStyle-" + QString::number(strong))) &&
        row->isVisible());
    auto *characterCommand = commands->get("writer.characterStyle");
    QVERIFY(characterCommand && !characterCommand->stateObserved &&
            characterCommand->value.isEmpty());
    QSignalSpy characterRequested(
        sidebar, SIGNAL(characterStyleApplicationRequested(QString)));
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(characterCommand->enabled &&
                session->characterStyleApplicationAvailable());
    QTest::mouseClick(
        window, Qt::LeftButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2)).toPoint());
    row->forceActiveFocus();
    const auto characterDispatches = registryTriggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(characterRequested.size(), 1);
    QTRY_COMPARE(registryTriggered.size(), characterDispatches + 1);
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QVERIFY(!characterCommand->stateObserved && characterCommand->value.isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-character-style-applied");
    auto *familyHeading = findItem("classicStylesFamilyHeading");
    auto *characterRowAccessible = QAccessible::queryAccessibleInterface(row);
    QVERIFY(familyHeading && characterRowAccessible);
    QVERIFY(!characterRowAccessible->state().selected);
    QCOMPARE(familyHeading->property("text").toString(),
             QString("Character Styles · All Styles"));
    QCOMPARE(characterRowAccessible->text(QAccessible::Description),
             QString("Double-click to apply character style"));
    configure(0, 0, false, false, "zh");
    QTRY_COMPARE(characterFamilyAccessible->text(QAccessible::Name),
                 QString("字符样式"));
    QTRY_COMPARE(familyHeading->property("text").toString(),
                 QString("字符样式 · 所有样式"));
    QTRY_COMPARE(characterRowAccessible->text(QAccessible::Description),
                 QString("双击应用字符样式"));
    configure(0, 0, false, false, "en");
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!commands->get("writer.bold")->checked);
    QTest::mouseDClick(
        window, Qt::LeftButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2)).toPoint());
    QTRY_COMPARE(characterRequested.size(), 2);
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!commands->get("writer.bold")->checked);
    pressRenderedButton(paragraphFamily);
    QTRY_VERIFY(paragraphFamily->property("checked").toBool());
    QTRY_COMPARE(list->property("count").toInt(),
                 session->paragraphStyles().size());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value,
                 QString("LMBodyA"));
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const int freshBodyB = session->paragraphStyles().indexOf("LMBodyB");
    QVERIFY(freshBodyB >= 0);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, freshBodyB), Q_ARG(int, 0)));
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(freshBodyB))) &&
        row->isVisible());

    // The official sidebar owns Delete in its row context menu. The bounded
    // Qt surface conservatively confirms every target because public LOK does
    // not expose IsUserDefined/IsUsed metadata.
    auto *menuLoader = row->findChild<QObject *>("classicParagraphStyleMenuLoader");
    QVERIFY(menuLoader && !menuLoader->property("active").toBool());
    QVERIFY(!menuLoader->property("item").value<QObject *>());
    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QObject *styleMenu = nullptr;
    QTRY_VERIFY((styleMenu = menuLoader->property("item").value<QObject *>()) &&
                styleMenu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!styleMenu->property("visible").toBool());
    row->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
    QTRY_VERIFY(styleMenu->property("opened").toBool());
    QQuickItem *deleteEntry = nullptr;
    QTRY_VERIFY((deleteEntry = findItem(
        "classicParagraphStyleDelete-" + QString::number(freshBodyB))) &&
        deleteEntry->isVisible() && deleteEntry->isEnabled());
    pressRenderedButton(deleteEntry);
    auto *dialog =
        window->findChild<QObject *>("paragraphStyleDeletionDialog");
    auto *accept = findItem("paragraphStyleDeletionAccept");
    auto *cancel = findItem("paragraphStyleDeletionCancel");
    QVERIFY(dialog && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                cancel->hasActiveFocus());
    QCOMPARE(dialog->property("styleName").toString(), QString("LMBodyB"));
    auto *acceptAccessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(acceptAccessible && !acceptAccessible->state().disabled);
    QCOMPARE(acceptAccessible->text(QAccessible::Name), QString("Delete"));
    const auto guardedEpoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(session->documentEpoch(), guardedEpoch);
    QVERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QTRY_VERIFY(deleteEntry->isVisible() && deleteEntry->isEnabled());
    pressRenderedButton(deleteEntry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleDeletionFinished);
    pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(!session->paragraphStyles().contains("LMBodyB"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-style-sidebar-deleted");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(session->paragraphStyles().contains("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(!session->paragraphStyles().contains("LMBodyB"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->paragraphStyles().contains("LMBodyB") &&
            !session->dirty());

    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!session->paragraphStyleDeletionAvailable());
    const int title = session->paragraphStyles().indexOf("Title");
    QVERIFY(title >= 0);
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(title))) &&
        row->isVisible());
    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QTRY_VERIFY((deleteEntry = findItem(
        "classicParagraphStyleDelete-" + QString::number(title))) &&
        deleteEntry->isVisible());
    QVERIFY(!deleteEntry->isEnabled());
    auto *readonlyAccessible = QAccessible::queryAccessibleInterface(deleteEntry);
    QVERIFY(readonlyAccessible);
    QCOMPARE(readonlyAccessible->text(QAccessible::Name), QString("Delete…"));
    QTRY_VERIFY(QAccessible::queryAccessibleInterface(deleteEntry)
                    ->state().disabled);
    QTest::keyClick(window, Qt::Key_Escape);
    QVERIFY(!session->dirty());
    capture("classic-style-sidebar-readonly");
    // A cleared model can still have delegate work queued in the scene.
    session->close(true);
    QTRY_COMPARE(list->property("count").toInt(), 0);
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    auto *incubation = engine->incubationController();
    QVERIFY(incubation);
    QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
  }
  void classicMixedScriptFontSelectors() {
    configure(0, 0, false, false, "en"); window->resize(1440, 900); window->setProperty("designMode", false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/mixed-script 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); }); session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *family = findItem("classic-reference-.uno:CharFontName"), *size = findItem("classic-reference-.uno:FontHeight");
    QVERIFY(document && family && size); document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(family->isEnabled() && size->isEnabled() && commands->get("writer.fontName")->indeterminate && commands->get("writer.fontSize")->indeterminate);
    QTRY_COMPARE(family->property("editText").toString(), QString()); QTRY_COMPARE(size->property("editText").toString(), QString());
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady); session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString().trimmed(), QString("Alpha 中文样例。 Alpha formatting sample.\nBeta 字体测试。"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && document->visibleTileCount() > 0 && session->pendingTileCount() == 0, 20000);
    const auto paper = (document->mapToScene(document->documentToItem(QPointF(0,0)) + QPointF(40,40)) * window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper), QColor(Qt::white), 20000); capture("classic-cjk-font-before");
    const auto cursorState = [&](const QString &font, const QString &height) {
      QTRY_COMPARE(family->property("editText").toString(), font);
      QTRY_COMPARE(size->property("editText").toString(),
                   height.isEmpty() ? height : height + " pt");
      QVERIFY(family->isEnabled() && size->isEnabled() && document->hasActiveFocus());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    };
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Right);
    cursorState("Liberation Serif", "12");
    for (int i = 0; i < 6; ++i) QTest::keyClick(window, Qt::Key_Right);
    cursorState("DejaVu Sans", "20"); QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
    selected.clear(); session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), QString("中")); cursorState("DejaVu Sans", "20");
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier); cursorState("DejaVu Sans", "24");
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 13; ++i) QTest::keyClick(window, Qt::Key_Right);
    cursorState("Liberation Serif", "12"); QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString());
    QTRY_COMPARE(size->property("editText").toString(), QString());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    const auto enter = [&](const QString &id, const QByteArray &value) {
      const auto object = "fontSelectorEditor-" + id; auto *editor = findItem(object); QVERIFY(editor);
      auto *accessible = QAccessible::queryAccessibleInterface(editor); QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
      QCOMPARE(accessible->text(QAccessible::Name), id == "writer.fontName" ? QString("Font family") : QString("Font size"));
      const auto count = dispatched.size(); click(object); QTRY_VERIFY(editor->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      for (char ch : value) QTest::keyClick(window, ch);
      QTest::keyClick(window, Qt::Key_Return); QTRY_COMPARE(dispatched.size(), count + 1); QCOMPARE(dispatched.last()[0].toString(), id);
      QTRY_COMPARE(commands->get(id)->value, QString::fromLatin1(value)); QTRY_VERIFY(document->hasActiveFocus());
    };
    enter("writer.fontName", "Liberation Mono");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString());
    QTRY_COMPARE(size->property("editText").toString(), QString()); QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
    QTRY_COMPARE(size->property("editText").toString(), QString()); QTRY_VERIFY(document->hasActiveFocus());
    enter("writer.fontSize", "18.5");
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000); capture("classic-cjk-font-edited");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate); QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QSignalSpy saved(session, &lm::DocumentSession::saved); QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!family->isEnabled() && !size->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono")); QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier); selected.clear(); session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString().trimmed(), QString("Alpha 中文样例。 Alpha formatting sample.\nBeta 字体测试。"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && document->visibleTileCount() > 0 && session->pendingTileCount() == 0, 20000); capture("classic-cjk-font-reopened");
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly mixed script.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !family->isEnabled() && !size->isEnabled());
    for (auto *field : {family, size}) QVERIFY(QAccessible::queryAccessibleInterface(field)->state().disabled);
    const auto count = dispatched.size(); QVERIFY(!commands->setValue("writer.fontName", "Liberation Mono") && !commands->setValue("writer.fontSize", "18.5"));
    QCOMPARE(dispatched.size(), count); QVERIFY(!session->dirty()); capture("classic-cjk-font-readonly");
  }
  void classicFontSelectors() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/font-selectors 中文.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("formatting validation.odt");
    QVERIFY(QFile::copy(fixture, owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *size = findItem("classic-reference-.uno:FontHeight");
    auto *family = findItem("classic-reference-.uno:CharFontName");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(size && family && document);
    QTRY_VERIFY(size->isEnabled() && family->isEnabled());
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Serif"));
    QVERIFY2(session->fontCatalogueError().isEmpty(), qPrintable(session->fontCatalogueError()));
    QTRY_COMPARE(family->property("model").toStringList(), session->fontFamilies());
    QCOMPARE(family->property("count").toInt(), session->fontFamilies().size());
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-fonts-uniform");
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate && commands->get("writer.fontName")->indeterminate);
    QTRY_COMPARE(size->property("editText").toString(), QString());
    QTRY_COMPARE(family->property("editText").toString(), QString());
    capture("classic-fonts-mixed");
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    auto *editor = findItem("fontSelectorEditor-writer.fontSize");
    QVERIFY(editor);
    click(editor->objectName());
    QTRY_VERIFY(editor->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(editor);
    QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font size"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("18.5")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("18.5"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    click("fontSelectorEditor-writer.fontName");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Liberation Mono")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontName")->value, QString("Liberation Mono"), 10000);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-fonts-edited");
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("12 pt")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("1000")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(size->property("inputError").toBool());
    QVERIFY(editor->hasActiveFocus());
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    capture("classic-fonts-invalid");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    // A known preset must also dispatch exactly once (editable ComboBox emits
    // both accepted/activated on some entry paths).
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("12 pt")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("12"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QCOMPARE(dispatched.size(), 3);
    QTRY_VERIFY(document->hasActiveFocus());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    auto *familyEditor = findItem("fontSelectorEditor-writer.fontName");
    QVERIFY(familyEditor);
    QTRY_VERIFY(familyEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(editor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    // Exercise the actual popup/activation route separately from free typing.
    QTest::mouseClick(window, Qt::LeftButton, {},
        size->mapToScene(QPointF(size->width() - 10, size->height() / 2)).toPoint());
    auto *popup = size->property("popup").value<QObject *>();
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    capture("classic-fonts-popup");
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("13"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("13 pt"));
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY(document->hasActiveFocus());
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (int dark = 0; dark < 2; ++dark) {
          configure(skin, density, dark, density == 2, density % 2 ? "zh" : "en");
          window->resize(density == 2 ? QSize(800, 800) : QSize(1280, 800));
          QTRY_COMPARE(size->property("editText").toString(),
                       density % 2 ? QString::fromUtf8("13 磅")
                                   : QString("13 pt"));
          QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
          checkOfficialToolbarGroups();
          capture(QString("classic-fonts-skin-%1-density-%2-dark-%3").arg(skin).arg(density).arg(dark));
        }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    QTest::mouseClick(window, Qt::LeftButton, {},
        family->mapToScene(QPointF(family->width() - 10, family->height() / 2)).toPoint());
    auto *fontPopup = family->property("popup").value<QObject *>();
    QTRY_VERIFY(fontPopup && fontPopup->property("visible").toBool());
    capture("classic-native-font-catalogue");
    QTest::keyClick(window, Qt::Key_Down);
    const int choice = family->property("highlightedIndex").toInt();
    QVERIFY(choice >= 0 && choice < session->fontFamilies().size());
    const auto chosen = session->fontFamilies().at(choice);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontName")->value, chosen, 10000);
    QCOMPARE(dispatched.size(), 5);
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::mouseClick(window, Qt::LeftButton, {},
        family->mapToScene(QPointF(family->width() - 10, family->height() / 2)).toPoint());
    QTRY_VERIFY(fontPopup->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!fontPopup->property("visible").toBool());
    QTRY_COMPARE(family->property("count").toInt(), 0);
    QVERIFY(!size->isEnabled() && !family->isEnabled());
    QVERIFY(size->property("editText").toString().isEmpty());
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    QVERIFY(!size->isEnabled() && !family->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(size)->state().disabled);
    capture("classic-fonts-readonly");
    QCOMPARE(dispatched.size(), 5);
    QVERIFY(!session->dirty());
  }
  void classicFontSizeStepMenuWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/UI font step owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-font-size-step-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *size = commands->get("writer.fontSize");
    auto *increase = commands->get("writer.increaseFontSize");
    auto *decrease = commands->get("writer.decreaseFontSize");
    QVERIFY(document && chrome && popup && size && increase && decrease);
    document->forceActiveFocus();
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(increase->enabled && decrease->enabled);

    const auto openTextMenu = [&] {
      pressRenderedButton(findItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap().value("uno").toString() ==
            ".uno:FormatTextMenu")
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-.uno:FormatTextMenu");
      pressRenderedButton(entry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
      const auto textItems =
          scriptVariant(chrome->property("currentItems")).toList();
      QCOMPARE(textItems[13].toMap().value("registryId").toString(),
               increase->id);
      QCOMPARE(textItems[14].toMap().value("registryId").toString(),
               decrease->id);
    };
    const auto selectMenuEntry = [&](int index, const QString &id,
                                     QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->setProperty("currentIndex", index);
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + id);
    };

    QSignalSpy finished(session,
                        &lm::DocumentSession::fontSizeStepFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    openTextMenu();
    QQuickItem *entry = nullptr;
    selectMenuEntry(13, increase->id, entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QVERIFY(accessible && accessible->text(QAccessible::Name) ==
                              entry->property("displayLabel").toString() &&
            !accessible->state().disabled);
    capture("classic-font-size-increase-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(triggered.last()[0].toString(), increase->id);
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(!session->dirty() && increase->enabled && decrease->enabled);
    openTextMenu();
    selectMenuEntry(14, decrease->id, entry);
    auto *list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    list->setProperty("currentIndex", 14);
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-" + decrease->id);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(triggered.last()[0].toString(), decrease->id);
    QTRY_COMPARE(size->value, QString("10"));
    QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(size->indeterminate && !increase->enabled &&
                !decrease->enabled);
    openTextMenu();
    selectMenuEntry(13, increase->id, entry);
    QVERIFY(!entry->isEnabled());
    selectMenuEntry(14, decrease->id, entry);
    QVERIFY(!entry->isEnabled());
  }
  void classicFontColorWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/font color UI 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("font color validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *picker = findItem("classic-reference-.uno:Color");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *color = commands->get("writer.fontColor");
    QVERIFY(picker && document && color);
    QTRY_VERIFY(picker->isEnabled() && color->stateObserved);
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QCOMPARE(picker->property("selectedColor").toString(), QString("#ff0000"));
    QCOMPARE(picker->property("paletteCount").toInt(), 120);
    auto *accessible = QAccessible::queryAccessibleInterface(picker);
    QVERIFY(accessible && accessible->role() == QAccessible::Button);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font Color"));
    QVERIFY(accessible->text(QAccessible::Description).contains("#ff0000"));

    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QTRY_VERIFY(accessible->text(QAccessible::Description).contains("mixed"));
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click(picker->objectName());
    auto *popup = picker->property("popup").value<QObject *>();
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    auto *green = findItem("fontColorSwatch-22");
    QVERIFY(green && green->isVisible());
    auto *greenAccessible = QAccessible::queryAccessibleInterface(green);
    QVERIFY(greenAccessible && greenAccessible->text(QAccessible::Name) ==
                                  QString("Green #00a933"));
    capture("classic-font-color-palette");
    click(green->objectName());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(color->value, QString("#00a933"), 10000);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    capture("classic-font-color-applied");

    // Keyboard open/navigation applies one neighboring official swatch.
    picker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(color->value, QString("#158466"), 10000);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY(document->hasActiveFocus());
    picker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(picker->hasActiveFocus());
    QCOMPARE(dispatched.size(), 2);

    // A document switch invalidates the old native state and closes the popup.
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(!picker->isEnabled() && !color->stateObserved &&
            color->value.isEmpty());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly font color.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly() && color->stateObserved && !picker->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(picker)->state().disabled);
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    capture("classic-font-color-readonly");
  }
  void classicEscapementWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/escapement 中文.odt"; QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);}); session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); auto *bar=findItem("classicFormatToolbar");
    auto *sup=findItem("tool-writer.superscript"), *sub=findItem("tool-writer.subscript");
    auto *raised=commands->get("writer.superscript"), *lowered=commands->get("writer.subscript");
    QVERIFY(document && bar && sup && sub && raised && lowered);
    auto *a=QAccessible::queryAccessibleInterface(sup), *b=QAccessible::queryAccessibleInterface(sub); QVERIFY(a && b);
    const auto check=[&](bool up,bool down) {
      QTRY_VERIFY(raised->enabled && lowered->enabled && sup->isEnabled() && sub->isEnabled());
      QTRY_COMPARE(raised->checked,up); QTRY_COMPARE(lowered->checked,down);
      QTRY_COMPARE(sup->property("checked").toBool(),up); QTRY_COMPARE(sub->property("checked").toBool(),down);
      QVERIFY(a->state().checkable && b->state().checkable && !a->state().disabled && !b->state().disabled);
      QCOMPARE(a->state().checked,up); QCOMPARE(b->state().checked,down);
    };
    check(false,false); QCOMPARE(a->text(QAccessible::Name),QString("Superscript")); QCOMPARE(b->text(QAccessible::Name),QString("Subscript"));
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontSize")->stateObserved && commands->get("writer.fontSize")->indeterminate);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && document->visibleTileCount()>0 && session->pendingTileCount()==0,20000);
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady); session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(),10000);
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("Alpha formatting sample.\nBeta formatting sample."));
    const auto paper=(document->mapToScene(document->documentToItem(QPointF(0,0))+QPointF(40,40))*window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper),QColor(Qt::white),20000);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool()); capture("classic-escapement-before");
    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    click(sup->objectName()); check(true,false); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),raised->id);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-super");
    click(sub->objectName()); check(false,true); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.last()[0].toString(),lowered->id); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-sub");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true,false);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(false,true);
    sup->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier); QVERIFY(!sup->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(sup->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); check(true,false);
    sub->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1); check(false,true);
    auto *actions=a->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1); check(true,false);
    document->forceActiveFocus(); QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!sup->isEnabled() && !sub->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(true,false);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-reopened");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(true,false); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    // The pinned Classic command reference is English. Shell localization does
    // not establish localized official command names; preserve reference labels.
    QCOMPARE(a->text(QAccessible::Name),QString("Superscript")); QCOMPARE(b->text(QAccessible::Name),QString("Subscript"));
    for(const int width:{800,390}) { window->resize(width,760); QTest::qWait(20); revealFormatEntries(sup,sub,bar); check(true,false); checkLabels(window->contentItem()); }
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier); check(false,false);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !sup->isEnabled() && !sub->isEnabled() && a->state().disabled && b->state().disabled);
    QVERIFY(findItem("classicChrome")->setProperty("readOnlyFormattingEpoch", session->documentEpoch()));
    QTRY_VERIFY(sup->isVisible() && sub->isVisible());
    count=dispatched.size(); click(sup->objectName()); click(sub->objectName()); actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-escapement-readonly");
  }
  void classicStrikeoutWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/strikethrough 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);});
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button=findItem("tool-writer.strikeout"); auto *bar=findItem("classicFormatToolbar"); auto *strike=commands->get("writer.strikeout");
    QVERIFY(document && button && bar && strike);
    auto *accessible=QAccessible::queryAccessibleInterface(button); QVERIFY(accessible);
    const auto check=[&](bool active) {
      QTRY_VERIFY(strike->stateObserved && button->isEnabled());
      QTRY_COMPARE(strike->checked,active); QTRY_COMPARE(button->property("checked").toBool(),active);
      QVERIFY(accessible->state().checkable && !accessible->state().disabled);
      QCOMPARE(accessible->state().checked,active);
      QCOMPARE(accessible->text(QAccessible::Name),QString("Strikethrough"));
    };
    check(false); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(),10000);
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("Alpha formatting sample.\nBeta formatting sample."));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && document->visibleTileCount()>0 && session->pendingTileCount()==0,20000);
    const auto paper = (document->mapToScene(document->documentToItem(QPointF(0,0))+QPointF(40,40))*window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper),QColor(Qt::white),20000);
    // A selection text reply and the first tile do not flush deferred native
    // formatting callbacks. Wait for Core's actual mixed state before evidence.
    QTRY_VERIFY(commands->get("writer.fontSize")->stateObserved && commands->get("writer.fontSize")->indeterminate);
    QTRY_VERIFY(commands->get("writer.fontSize")->value.isEmpty());
    capture("classic-strikeout-before");
    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    click(button->objectName()); check(true); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),strike->id);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-on");
    button->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);
    QVERIFY(!button->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(button->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); check(false);
    document->forceActiveFocus(); QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(false);
    button->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1); check(true);
    auto *actions=accessible->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1); check(false);
    document->forceActiveFocus(); QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true);
    QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!button->isEnabled() && !strike->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-reopened");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(true); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) { window->resize(width,760); QTest::qWait(20); revealFormatEntries(button,button,bar); check(true); checkLabels(window->contentItem()); }
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier); check(false);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !button->isEnabled() && accessible->state().disabled);
    QVERIFY(findItem("classicChrome")->setProperty("readOnlyFormattingEpoch", session->documentEpoch()));
    QTRY_VERIFY(button->isVisible());
    count=dispatched.size(); click(button->objectName()); actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-strikeout-readonly");
  }
  void classicShadowAndOutlineFontWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/shadow outline 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("reset validation.odt"), owned));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-text-shadow-outline-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *shadow = commands->get("writer.shadow");
    auto *outline = commands->get("writer.outlineFont");
    QVERIFY(document && chrome && popup && shadow && outline);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QCOMPARE(selection.last()[0].toString().trimmed(),
             QString("Alpha formatting sample.\nBeta formatting sample."));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 &&
                                 document->visibleTileCount() > 0 &&
                                 session->pendingTileCount() == 0,
                             20000);
    const auto paper = (document->mapToScene(
                            document->documentToItem(QPointF(0, 0)) + QPointF(40, 40)) *
                        window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper),
                              QColor(Qt::white), 20000);
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    const auto openTextMenu = [&] {
      pressRenderedButton(findItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->locale() == QStringLiteral("zh_CN")
                       ? QStringLiteral("格式")
                       : QStringLiteral("Format"));
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap().value("uno").toString() == ".uno:FormatTextMenu")
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QQuickItem *textEntry = nullptr;
      QTRY_VERIFY((textEntry = list->property("currentItem").value<QQuickItem *>()) &&
                  textEntry->objectName() == "classic-menu-entry-.uno:FormatTextMenu");
      pressRenderedButton(textEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
    };
    const auto menuEntry = [&](int index, const QString &id, QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->setProperty("currentIndex", index);
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + id);
    };
    const auto checkEntry = [&](int index, lm::Command *cmd,
                                const QString &expectedName, bool expectedChecked,
                                QQuickItem *&entry) {
      menuEntry(index, cmd->id, entry);
      QCOMPARE(entry->property("menuCheckable").toBool(), true);
      QCOMPARE(entry->property("checked").toBool(), expectedChecked);
      auto *indicator = findItem("classic-menu-indicator-" + cmd->id, entry);
      QVERIFY(indicator && indicator->isVisible());
      bool foundMark = false;
      for (auto *child : indicator->childItems()) {
        if (child->property("text").toString() == QStringLiteral("✓")) {
          foundMark = true;
          QCOMPARE(child->isVisible(), expectedChecked);
        }
      }
      QVERIFY(foundMark);
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), expectedName);
      QVERIFY(accessible->state().checkable && !accessible->state().disabled);
      QCOMPARE(accessible->state().checked, expectedChecked);
    };

    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QSignalSpy saved(session, &lm::DocumentSession::saved);

    openTextMenu();
    const auto textItems = scriptVariant(chrome->property("currentItems")).toList();
    QVERIFY(textItems.size() > 11);
    QCOMPARE(textItems[10].toMap().value("uno").toString(), QString(".uno:Shadowed"));
    QCOMPARE(textItems[10].toMap().value("registryId").toString(), QString("writer.shadow"));
    QCOMPARE(textItems[11].toMap().value("uno").toString(), QString(".uno:OutlineFont"));
    QCOMPARE(textItems[11].toMap().value("registryId").toString(), QString("writer.outlineFont"));
    QQuickItem *shadowEntry = nullptr;
    QQuickItem *outlineEntry = nullptr;
    checkEntry(10, shadow, "Shadow", false, shadowEntry);
    checkEntry(11, outline, "Outline Font Effect", false, outlineEntry);

    const auto dispatchBefore = dispatched.size();
    pressRenderedButton(shadowEntry);
    QTRY_COMPARE(dispatched.size(), dispatchBefore + 1);
    QCOMPARE(dispatched.last()[0].toString(), shadow->id);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);

    openTextMenu();
    checkEntry(10, shadow, "Shadow", true, shadowEntry);
    checkEntry(11, outline, "Outline Font Effect", false, outlineEntry);
    capture("classic-text-shadow-checked");

    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(), dispatchBefore + 2);
    QCOMPARE(dispatched.last()[0].toString(), outline->id);
    QTRY_VERIFY(shadow->checked && outline->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);

    openTextMenu();
    checkEntry(10, shadow, "Shadow", true, shadowEntry);
    checkEntry(11, outline, "Outline Font Effect", true, outlineEntry);
    capture("classic-text-shadow-outline-both");
    QMetaObject::invokeMethod(popup, "close");
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_reset_odt.py"),
                  owned, QString("shadow-outline-both")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!shadow->enabled && !shadow->stateObserved);
    QVERIFY(!outline->enabled && !outline->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);
    openTextMenu();
    checkEntry(10, shadow, "Shadow", true, shadowEntry);
    checkEntry(11, outline, "Outline Font Effect", true, outlineEntry);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 10);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!shadow->checked && outline->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    QTest::keyClick(window, Qt::Key_M, Qt::ControlModifier);
    QTRY_VERIFY(!shadow->checked && !outline->checked);

    // zh_CN translation check & narrow layout check
    configure(0, 0, false, false, "zh");
    openTextMenu();
    checkEntry(10, shadow, QStringLiteral("阴影"), false, shadowEntry);
    checkEntry(11, outline, QStringLiteral("轮廓字"), false, outlineEntry);
    checkLabels(window->contentItem());
    capture("classic-text-shadow-outline-zh");
    QMetaObject::invokeMethod(popup, "close");

    window->resize(800, 760);
    QTest::qWait(20);
    openTextMenu();
    checkEntry(10, shadow, QStringLiteral("阴影"), false, shadowEntry);
    checkEntry(11, outline, QStringLiteral("轮廓字"), false, outlineEntry);
    checkLabels(window->contentItem());
    QMetaObject::invokeMethod(popup, "close");
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);

    // LoadReadonly disabled & no-op & byte invariance
    const auto readonly = temporary.path() + "/UI shadow outline readonly 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("readonly reset.odt"), readonly));
    const auto readonlyBytes = bytes(readonly);
    session->close(true);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!shadow->enabled && !outline->enabled);
    openTextMenu();
    const auto roDispatched = dispatched.size();
    menuEntry(10, shadow->id, shadowEntry);
    QVERIFY(!shadowEntry->isEnabled());
    auto *shadowAcc = QAccessible::queryAccessibleInterface(shadowEntry);
    QVERIFY(shadowAcc && shadowAcc->state().disabled);
    menuEntry(11, outline->id, outlineEntry);
    QVERIFY(!outlineEntry->isEnabled());
    auto *outlineAcc = QAccessible::queryAccessibleInterface(outlineEntry);
    QVERIFY(outlineAcc && outlineAcc->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    list->setProperty("currentIndex", 10);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(dispatched.size(), roDispatched);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-text-shadow-outline-readonly");
    QVERIFY(warnings.isEmpty());
  }
  void classicTextCaseWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/UI text case owned 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("text case validation.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy finished(session,
                        &lm::DocumentSession::textCaseFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-text-case-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(document && chrome && popup);
    document->forceActiveFocus();

    const auto barrier = [&] {
      QSignalSpy selected(session,
                          &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };
    const auto select = [&](const QString &text) {
      // Opening the document completes before the native text context arrives.
      QTRY_VERIFY_WITH_TIMEOUT(session->findAvailable(), 10000);
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(),
               qPrintable(found.last()[5].toString()));
      barrier();
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    const auto openTextMenu = [&] {
      pressRenderedButton(findItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->locale() == QStringLiteral("zh_CN")
                       ? QStringLiteral("格式")
                       : QStringLiteral("Format"));
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap().value("uno").toString() ==
            ".uno:FormatTextMenu")
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QQuickItem *textEntry = nullptr;
      QTRY_VERIFY((textEntry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  textEntry->objectName() ==
                      "classic-menu-entry-.uno:FormatTextMenu");
      pressRenderedButton(textEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
      const auto textItems =
          scriptVariant(chrome->property("currentItems")).toList();
      QVERIFY(textItems.size() > 22);
      QCOMPARE(textItems[16].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToUpper"));
      QCOMPARE(textItems[16].toMap().value("registryId").toString(),
               QString("writer.changeCaseUpper"));
      QCOMPARE(textItems[17].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToLower"));
      QCOMPARE(textItems[17].toMap().value("registryId").toString(),
               QString("writer.changeCaseLower"));
      QCOMPARE(textItems[18].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseRotateCase"));
      QCOMPARE(textItems[18].toMap().value("registryId").toString(),
               QString("writer.changeCaseCycle"));
      QVERIFY(textItems[19].toMap().value("separator").toBool());
      QCOMPARE(textItems[20].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToSentenceCase"));
      QCOMPARE(textItems[20].toMap().value("registryId").toString(),
               QString("writer.changeCaseSentence"));
      QCOMPARE(textItems[21].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToTitleCase"));
      QCOMPARE(textItems[21].toMap().value("registryId").toString(),
               QString("writer.changeCaseTitle"));
      QCOMPARE(textItems[22].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToToggleCase"));
      QCOMPARE(textItems[22].toMap().value("registryId").toString(),
               QString("writer.changeCaseToggle"));
    };
    const auto menuEntry = [&](int index, const QString &id,
                               QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->setProperty("currentIndex", index);
      QTRY_VERIFY((entry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + id);
    };

    auto *upper = commands->get("writer.changeCaseUpper");
    auto *lower = commands->get("writer.changeCaseLower");
    auto *cycle = commands->get("writer.changeCaseCycle");
    auto *sentence = commands->get("writer.changeCaseSentence");
    auto *title = commands->get("writer.changeCaseTitle");
    auto *toggle = commands->get("writer.changeCaseToggle");
    QVERIFY(upper && lower && cycle && sentence && title && toggle);
    QCOMPARE(cycle->shortcut, QString("Shift+F3"));
    for (auto *cmd : {upper, lower, cycle, sentence, title, toggle})
      QVERIFY(!cmd->stateObserved && !cmd->checkable && !cmd->requiresValue);

    select("MiXeD 中文 LinkText");
    openTextMenu();
    QQuickItem *entry = nullptr;
    menuEntry(18, cycle->id, entry);
    auto *cycleShortcut =
        findItem("classic-menu-shortcut-writer.changeCaseCycle");
    QVERIFY(cycleShortcut);
    QCOMPARE(cycleShortcut->property("text").toString(), QString("Shift+F3"));
    menuEntry(16, upper->id, entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("UPPERCASE"));
    capture("classic-text-case-menu");
    const auto upperTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), upperTriggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), upper->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("MIXED 中文 LINKTEXT SUF"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-text-case-upper");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("MiXeD 中文 LinkText SUF"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(triggered.last()[0].toString(), QString("edit.undo"));
    select("MiXeD 中文 LinkText");
    openTextMenu();
    menuEntry(17, lower->id, entry);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("lowercase"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    const auto lowerTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), lowerTriggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), lower->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("mixed 中文 linktext SUF"));
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-text-case-lower");

    // Mouse click Sentence case, keyboard Return on Capitalize Every Word and tOGGLE cASE.
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    QTRY_COMPARE(session->surroundingText(), QString("MiXeD 中文 LinkText SUF"));
    select("MiXeD 中文 LinkText");
    openTextMenu();
    menuEntry(20, sentence->id, entry);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sentence case"));
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), sentence->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    select("MiXeD 中文 LinkText");
    openTextMenu();
    menuEntry(21, title->id, entry);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Capitalize Every Word"));
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), title->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    select("MiXeD 中文 LinkText");
    openTextMenu();
    menuEntry(22, toggle->id, entry);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("tOGGLE cASE"));
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 5, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), toggle->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("mIxEd 中文 lINKtEXT SUF"));
    QTRY_VERIFY(document->hasActiveFocus());

    // Shift+F3 Cycle Case rotation on documentView + Undo + ODF save verification.
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    select("MiXeD 中文 LinkText");
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 6, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), cycle->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 7, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), cycle->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    QTRY_VERIFY(document->hasActiveFocus());

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                  source, QString("Mixed 中文 linktext SUF")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // zh_CN translation round-trip across all six Format > Text case items.
    configure(0, 0, false, false, "zh");
    openTextMenu();
    const QList<QPair<int, QPair<QString, QString>>> zhLabels = {
        {16, {upper->id, QStringLiteral("大写字母")}},
        {17, {lower->id, QStringLiteral("小写字母")}},
        {18, {cycle->id, QStringLiteral("循环切换大小写")}},
        {20, {sentence->id, QStringLiteral("首字母大写")}},
        {21, {title->id, QStringLiteral("词首字母大写")}},
        {22, {toggle->id, QStringLiteral("切换大小写")}},
    };
    for (const auto &spec : zhLabels) {
      menuEntry(spec.first, spec.second.first, entry);
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), spec.second.second);
    }
    capture("classic-text-case-zh");
    QMetaObject::invokeMethod(popup, "close");
    configure(0, 0, false, false, "en");

    const auto readonly = temporary.path() + "/UI text case readonly 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly text case.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->textCaseAvailable());
    for (auto *cmd : {upper, lower, cycle, sentence, title, toggle})
      QVERIFY(!cmd->enabled);
    openTextMenu();
    const auto triggerCount = triggered.size();
    const auto finishedCount = finished.size();
    for (const auto &spec : zhLabels) {
      menuEntry(spec.first, spec.second.first, entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
    }
    menuEntry(18, cycle->id, entry);
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggerCount);
    QCOMPARE(finished.size(), finishedCount);
    capture("classic-text-case-readonly");
    QMetaObject::invokeMethod(popup, "close");
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggerCount);
    QCOMPARE(finished.size(), finishedCount);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
  }
  void classicClearDirectFormattingWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/clear direct formatting 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button=findItem("tool-writer.clearDirectFormatting"); auto *bar=findItem("classicFormatToolbar");
    auto *reset=commands->get("writer.clearDirectFormatting");
    QVERIFY(document && button && bar && reset);
    QTRY_VERIFY(reset->stateObserved && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled && !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Clear Direct Formatting"));
    QVERIFY(!button->property("checked").toBool());
    document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    // Native fixture arrangement; no claim that inherited-style initial
    // font-family availability is solved by this ResetAttributes workflow.
    session->command(".uno:CharFontName",R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    QTRY_COMPARE(commands->get("writer.fontName")->value,QString("Liberation Mono"));
    QTRY_VERIFY(commands->get("writer.fontSize")->enabled);
    QVERIFY(commands->setValue("writer.fontSize","18.5"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value,QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold" )->enabled);
    QVERIFY(commands->trigger("writer.bold")); QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.italic")->checked);
    QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.underline")->checked);
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled);
    QVERIFY(commands->trigger("writer.strikeout")); QTRY_VERIFY(commands->get("writer.strikeout")->checked);
    QTRY_VERIFY(commands->get("writer.alignCenter" )->enabled);
    QVERIFY(commands->trigger("writer.alignCenter")); QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("writer.bullets" )->enabled);
    QVERIFY(commands->trigger("writer.bullets")); QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentIncrease")->enabled);
    QVERIFY(commands->trigger("writer.indentIncrease")); QTRY_VERIFY(commands->get("writer.indentDecrease")->enabled);
    QTRY_VERIFY(commands->get("writer.lineSpacing15" )->enabled);
    QVERIFY(commands->trigger("writer.lineSpacing15")); QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-before");
    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    click(button->objectName()); QTRY_VERIFY(document->hasActiveFocus());
    const auto checkReset=[&] {
      QTRY_VERIFY(button->isEnabled() && reset->stateObserved);
      QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate && commands->get("writer.fontSize")->value.isEmpty());
      QTRY_COMPARE(commands->get("writer.fontName")->value,QString("Liberation Serif"));
      QTRY_VERIFY(!commands->get("writer.bold")->checked && !commands->get("writer.italic")->checked && !commands->get("writer.underline")->checked && !commands->get("writer.strikeout")->checked && commands->get("writer.alignLeft")->checked && commands->get("writer.lineSpacing1")->checked);
      QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
    };
    checkReset(); QCOMPARE(dispatched.size(),1);
    QCOMPARE(dispatched.last()[0].toString(),QString("writer.clearDirectFormatting"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-after");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value,QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold")->checked && commands->get("writer.italic")->checked && commands->get("writer.underline")->checked && commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); checkReset();
    QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!button->isEnabled() && !reset->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    checkReset(); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-reopened");
    // Keyboard traversal/activation and accessibility use the real same command.
    button->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);
    QVERIFY(!button->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(button->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); checkReset();
    button->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1);
    auto *actions=accessible->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1);
    document->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier);
    QTRY_COMPARE(dispatched.size(),count+1); QCOMPARE(dispatched.last()[0].toString(),reset->id); checkReset();
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10);
      QVERIFY(button->isEnabled() && !accessible->state().disabled && !accessible->state().checkable);
      QCOMPARE(accessible->text(QAccessible::Name),QString("Clear Direct Formatting")); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(button,button,bar);
      QVERIFY(button->isEnabled()); checkLabels(window->contentItem());
    }
    capture("classic-clear-direct-phone");
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); QVERIFY(!button->isEnabled() && !reset->stateObserved);
    session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_COMPARE(reset->value,QString("disabled")); QVERIFY(session->readOnly() && !button->isEnabled());
    QVERIFY(accessible->state().disabled && !commands->trigger(reset->id));
    document->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier);
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-clear-direct-readonly");
  }
  void classicFormatPaintbrushEntryWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
        "/UI clone formatting source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy finished(
        session, &lm::DocumentSession::formatPaintbrushStateFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("clone-formatting-entry-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *bar = findItem("classicStandardToolbar");
    auto *button = findItem("tool-writer.formatPaintbrush");
    auto *action = commands->get("writer.formatPaintbrush");
    QVERIFY(document && bar && button && action);
    QVERIFY(action->uno == ".uno:FormatPaintbrush" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(action->stateObserved && action->enabled &&
                                 button->isEnabled() &&
                                 session->formatPaintbrushAvailable(),
                             10000);
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable &&
            !accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Clone Formatting"));

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto count = finished.size();
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_VERIFY(session->formatPaintbrushActive() &&
                button->property("checked").toBool());
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.formatPaintbrush"));
    QVERIFY(document->hasActiveFocus() && !session->dirty());
    capture("classic-clone-formatting-active");

    button->forceActiveFocus();
    QTRY_VERIFY(button->hasActiveFocus());
    count = finished.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QTRY_VERIFY(!session->formatPaintbrushActive() &&
                !button->property("checked").toBool());

    pressRenderedButton(findItem("classic-menu-4"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Format"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    int actionIndex = -1;
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("registryId").toString() ==
          "writer.formatPaintbrush") {
        actionIndex = i;
        break;
      }
    QVERIFY(actionIndex >= 0);
    list->setProperty("currentIndex", actionIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-writer.formatPaintbrush");
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Clone Formatting"));
    count = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QTRY_VERIFY(session->formatPaintbrushActive());
    QTRY_VERIFY(!popup->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(!session->dirty());
    QVERIFY(session->setFormatPaintbrushActive(
        false, false, session->documentEpoch()));
    QTRY_VERIFY(!session->formatPaintbrushActive());
  }
  void classicMouseFormattingKeepsDocumentFocus() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/mouse-formatting.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    QVERIFY(QFile::copy(fixture, owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    const auto pagePoint = document->mapToScene(
        document->documentToItem(QPointF(1200, 1200))).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, {}, pagePoint);
    QTRY_VERIFY(document->hasActiveFocus());
    for (char c : QByteArray("Typed after formatting"))
      QTest::keyClick(window, c);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 10000);
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY_WITH_TIMEOUT(session->textSelectionValid(), 10000);
    auto *bold = findItem("tool-writer.bold");
    QTRY_VERIFY_WITH_TIMEOUT(bold && bold->isEnabled(), 10000);
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click("tool-writer.bold");
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    capture("classic-mouse-formatting-focus");
    QVERIFY2(document->hasActiveFocus(), "Mouse formatting must retain the document typing target");
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    QCOMPARE(selected.last().first().toString().trimmed(), QString("Typed after formatting"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void classicCharacterFormatDialogWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI character format source.odt";
    const auto readonly =
        temporary.path() + "/UI character format readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    QSignalSpy prepared(
        session, &lm::DocumentSession::characterFormatPrepared),
        updated(session, &lm::DocumentSession::characterFormatUpdated),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("character-format-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("characterFormatDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-4"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.characterDialog"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->characterFormatAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.characterDialog");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:FontDialog" && action->arguments.isEmpty() &&
            !action->checkable && !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Character..."));
    auto *textEntry = findItem("classic-menu-entry-.uno:FormatTextMenu");
    auto *textCascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(textEntry && textCascade);
    pressRenderedButton(textEntry);
    QTRY_VERIFY(textCascade->property("visible").toBool());
    QVERIFY(entry->isVisible() && entry->isEnabled());
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.characterDialog"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

#ifdef LM_STOCK_LOK26
    {
    auto *dialog = window->findChild<QObject *>("characterFormatDialog");
    auto *fontName = findItem("characterFormatFontName");
    auto *fontStyle = findItem("characterFormatFontStyle");
    auto *fontSize = findItem("characterFormatFontSize");
    auto *fontTab = findItem("characterFormatTabFont");
    auto *effectsTab = findItem("characterFormatTabEffects");
    auto *positionTab = findItem("characterFormatTabPosition");
    auto *asianTab = findItem("characterFormatTabAsianLayout");
    auto *apply = findItem("characterFormatApply");
    auto *cancel = findItem("characterFormatCancel");
    QVERIFY(dialog && fontName && fontStyle && fontSize && fontTab &&
            effectsTab && positionTab && asianTab && apply && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(dialog->property("basicMode").toBool());
    QTRY_VERIFY(fontName->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(fontName);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font family"));
    for (auto *advancedTab : {effectsTab, positionTab, asianTab}) {
      QVERIFY(advancedTab->isVisible() && !advancedTab->isEnabled());
      auto *tabAccessible = QAccessible::queryAccessibleInterface(advancedTab);
      QVERIFY(tabAccessible && tabAccessible->state().disabled);
    }
    QVERIFY(fontTab->isVisible() && fontTab->isEnabled());
    capture("classic-character-basic-dialog");

    // Escape is a no-op and restores the document focus before the keyboard
    // entry is exercised independently.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(updated.size(), 0);
    const auto shortcutTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_C, Qt::AltModifier);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                fontName->hasActiveFocus());
    QCOMPARE(triggered.size(), shortcutTriggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.characterDialog"));

    const auto values = prepared.last()[3].toMap();
    QVERIFY(lm::characterFormatBasicDataValid(values));
    const auto names = values.value("fontNames").toStringList();
    const auto styles = values.value("fontStyles").toStringList();
    const auto sizes = values.value("fontSizes").toStringList();
    QVERIFY(names.size() > 1 && styles.size() == 4 && sizes.size() > 1);
    const int targetName = (values.value("fontNameIndex").toInt() + 1) %
                           names.size();
    const int targetStyle = (values.value("fontStyleIndex").toInt() + 1) %
                            styles.size();
    const int targetSize = (values.value("fontSizeIndex").toInt() + 1) %
                           sizes.size();
    fontName->setProperty("currentIndex", targetName);
    fontStyle->setProperty("currentIndex", targetStyle);
    fontSize->setProperty("currentIndex", targetSize);
    QTRY_VERIFY(apply->isEnabled());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("字符"));
    accessible = QAccessible::queryAccessibleInterface(fontName);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("字体系列"));
    capture("classic-character-basic-dialog-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Character"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    const auto readback = updated.last()[3].toMap();
    QVERIFY(lm::characterFormatBasicDataValid(readback));
    QCOMPARE(readback.value("fontName").toString(), names.at(targetName));
    QCOMPARE(readback.value("fontStyle").toString(), styles.at(targetStyle));
    QCOMPARE(readback.value("fontSize").toString(), sizes.at(targetSize));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->characterFormatAvailable() && !action->enabled);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Character..."));
    QCOMPARE(prepared.size(), 2);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-character-basic-readonly");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    return;
    }
#endif

    auto *dialog = window->findChild<QObject *>("characterFormatDialog");
    auto *fontName = findItem("characterFormatFontName");
    auto *fontStyle = findItem("characterFormatFontStyle");
    auto *fontSize = findItem("characterFormatFontSize");
    auto *fontTab = findItem("characterFormatTabFont");
    auto *effectsTab = findItem("characterFormatTabEffects");
    auto *positionTab = findItem("characterFormatTabPosition");
    auto *asianTab = findItem("characterFormatTabAsianLayout");
    auto *caseEffect = findItem("characterFormatCase");
    auto *strikeout = findItem("characterFormatStrikeout");
    auto *outline = findItem("characterFormatOutline");
    auto *positionNormal = findItem("characterFormatPositionNormal");
    auto *positionSuperscript = findItem("characterFormatPositionSuperscript");
    auto *rotation90 = findItem("characterFormatRotation90");
    auto *pairKerning = findItem("characterFormatPairKerning");
    auto *noHyphenation = findItem("characterFormatNoHyphenation");
    auto *scaleWidth = findItem("characterFormatScaleWidth");
    auto *characterSpacing = findItem("characterFormatCharacterSpacing");
    auto *twoLines = findItem("characterFormatTwoLines");
    auto *startBracket = findItem("characterFormatStartBracket");
    auto *endBracket = findItem("characterFormatEndBracket");
    auto *otherCharacters = findItem("characterFormatOtherCharacters");
    auto *apply = findItem("characterFormatApply");
    auto *cancel = findItem("characterFormatCancel");
    QVERIFY(dialog && fontName && fontStyle && fontSize && fontTab &&
            effectsTab && positionTab && asianTab && caseEffect && strikeout && outline &&
            positionNormal && positionSuperscript && rotation90 &&
            pairKerning && noHyphenation && scaleWidth && characterSpacing &&
            twoLines && startBracket && endBracket && otherCharacters && apply &&
            cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(fontName->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(fontName);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font family"));
    QVERIFY(accessible->text(QAccessible::Description).contains("Writer"));
    auto *sizeAccessible = QAccessible::queryAccessibleInterface(fontSize);
    QVERIFY(sizeAccessible);
    const auto displayedSize = fontSize->property("displayText").toString();
    QVERIFY(!displayedSize.isEmpty());
    QCOMPARE(sizeAccessible->text(QAccessible::Description),
             QString("Font size reported by Writer (%1)").arg(displayedSize));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(fontStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(fontName->hasActiveFocus());
    capture("classic-character-format-dialog");
    pressRenderedButton(effectsTab);
    QTRY_VERIFY(caseEffect->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(strikeout);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->text(QAccessible::Name).contains("Strikethrough"));
    capture("classic-character-font-effects-dialog");
    pressRenderedButton(positionTab);
    QTRY_VERIFY(positionNormal->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(positionNormal);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Normal"));
    accessible = QAccessible::queryAccessibleInterface(scaleWidth);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Scale width:"));
    accessible = QAccessible::queryAccessibleInterface(characterSpacing);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Character spacing:"));
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(positionSuperscript->hasActiveFocus());
    QTRY_VERIFY(positionSuperscript->property("checked").toBool());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(positionNormal->hasActiveFocus());
    QTRY_VERIFY(positionNormal->property("checked").toBool());
    capture("classic-character-position-dialog");
    pressRenderedButton(asianTab);
    QTRY_VERIFY(twoLines->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(twoLines);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Write in double lines"));
    QVERIFY(!startBracket->isEnabled() && !endBracket->isEnabled() &&
            !otherCharacters->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(otherCharacters);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Other Characters..."));
    capture("classic-character-asian-layout-dialog");
    pressRenderedButton(fontTab);
    QTRY_VERIFY(fontName->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(updated.size(), 0);

#if defined(Q_OS_LINUX) || defined(Q_OS_WIN)
    QVERIFY(openEntry());
    auto *shortcut = findItem("classic-menu-shortcut-writer.characterDialog");
    QVERIFY(shortcut && shortcut->isVisible());
    QCOMPARE(shortcut->property("text").toString(), QString("Alt+C"));
    QTest::keyClick(window, Qt::Key_Escape);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(menu);
    QTRY_VERIFY(!menu->property("visible").toBool());
    document->forceActiveFocus();
    auto *undo = commands->get("edit.undo");
    auto *redo = commands->get("edit.redo");
    QVERIFY(undo && redo);
    const auto canUndo = undo->enabled;
    const auto canRedo = redo->enabled;
    for (const auto &locale : {QStringLiteral("en"), QStringLiteral("zh_CN")}) {
      QVERIFY(uiLanguage->setLocale(locale));
      const auto shortcutTriggerCount = triggered.size();
      const auto shortcutPrepareCount = prepared.size();
      QTest::keyClick(window, Qt::Key_C, Qt::AltModifier);
      QTRY_COMPARE(prepared.size(), shortcutPrepareCount + 1);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      QTRY_VERIFY(fontName->hasActiveFocus());
      QCOMPARE(triggered.size(), shortcutTriggerCount + 1);
      QCOMPARE(triggered.last()[0].toString(), QString("writer.characterDialog"));
      QTest::keyClick(window, Qt::Key_C, Qt::AltModifier);
      QVERIFY(fontName->hasActiveFocus());
      QCOMPARE(triggered.size(), shortcutTriggerCount + 1);
      QCOMPARE(prepared.size(), shortcutPrepareCount + 1);
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!dialog->property("visible").toBool());
      QTRY_VERIFY(document->hasActiveFocus());
      QCOMPARE(updated.size(), 0);
      QCOMPARE(undo->enabled, canUndo);
      QCOMPARE(redo->enabled, canRedo);
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown() &&
              !session->recoveryRequired());
    }
    QVERIFY(uiLanguage->setLocale("en"));
#endif

    // Activate the real tab while the popup's deferred open-time focus
    // callback is pending. That callback must not overwrite the activation.
    QQmlComponent openInteraction(engine);
    openInteraction.setData(R"qml(
      import QtQml
      Connections {
          required property QtObject characterDialog
          required property QtObject fontEffectsTab
          target: characterDialog
          function onOpened() { fontEffectsTab.click() }
      }
    )qml", QUrl());
    QVERIFY2(openInteraction.isReady(), qPrintable(openInteraction.errorString()));
    std::unique_ptr<QObject> earlyTabClick(openInteraction.createWithInitialProperties(
        {{"characterDialog", QVariant::fromValue(dialog)},
         {"fontEffectsTab", QVariant::fromValue(effectsTab)}}));
    QVERIFY2(earlyTabClick, qPrintable(openInteraction.errorString()));
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    const auto keyboardPrepareCount = prepared.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), keyboardPrepareCount + 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("opened").toBool());
    QTRY_VERIFY(caseEffect->hasActiveFocus());
    QVERIFY(effectsTab->property("checked").toBool());
    earlyTabClick.reset();
    // Resolve the currently rendered tabs after the native prepare step.
    fontTab = findItem("characterFormatTabFont");
    effectsTab = findItem("characterFormatTabEffects");
    positionTab = findItem("characterFormatTabPosition");
    asianTab = findItem("characterFormatTabAsianLayout");
    positionSuperscript = findItem("characterFormatPositionSuperscript");
    rotation90 = findItem("characterFormatRotation90");
    pairKerning = findItem("characterFormatPairKerning");
    noHyphenation = findItem("characterFormatNoHyphenation");
    twoLines = findItem("characterFormatTwoLines");
    startBracket = findItem("characterFormatStartBracket");
    endBracket = findItem("characterFormatEndBracket");
    otherCharacters = findItem("characterFormatOtherCharacters");
    QVERIFY(fontTab && effectsTab && positionTab && asianTab &&
            positionSuperscript && rotation90 && pairKerning &&
            noHyphenation && twoLines && startBracket && endBracket &&
            otherCharacters && fontTab->isVisible() && effectsTab->isVisible() &&
            positionTab->isVisible() && asianTab->isVisible());
    pressRenderedButton(fontTab);
    QTRY_VERIFY(fontName->hasActiveFocus());
    const auto values = prepared.last()[3].toMap();
    const int targetSize = values.value("fontSizes").toStringList()
                               .indexOf("14 pt");
    const int targetStrikeout =
        values.value("strikeouts").toStringList().indexOf("Single");
    const int targetStartBracket =
        values.value("startBrackets").toStringList().indexOf("(");
    const int targetEndBracket =
        values.value("endBrackets").toStringList().indexOf(")");
    QVERIFY(targetSize >= 0 &&
            targetSize != values.value("fontSizeIndex").toInt() &&
            targetStrikeout >= 0 &&
            targetStrikeout != values.value("strikeoutIndex").toInt() &&
            targetStartBracket >= 0 && targetEndBracket >= 0);
    fontSize->setProperty("currentIndex", targetSize);
    pressRenderedButton(effectsTab);
    QTRY_VERIFY(caseEffect->hasActiveFocus());
    strikeout->setProperty("currentIndex", targetStrikeout);
    if (!outline->property("checked").toBool())
      pressRenderedButton(outline);
    pressRenderedButton(positionTab);
    QTRY_VERIFY(findItem("characterFormatPositionNormal")->hasActiveFocus());
    pressRenderedButton(positionSuperscript);
    pressRenderedButton(rotation90);
    if (!pairKerning->property("checked").toBool())
      pressRenderedButton(pairKerning);
    if (!noHyphenation->property("checked").toBool())
      pressRenderedButton(noHyphenation);
    pressRenderedButton(asianTab);
    QTRY_VERIFY(twoLines->hasActiveFocus());
    if (!twoLines->property("checked").toBool())
      pressRenderedButton(twoLines);
    QTRY_VERIFY(startBracket->isEnabled() && endBracket->isEnabled());
    startBracket->setProperty("currentIndex", targetStartBracket);
    endBracket->setProperty("currentIndex", targetEndBracket);
    startBracket->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(endBracket->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(startBracket->hasActiveFocus());
    capture("classic-character-asian-layout-selected");
    pressRenderedButton(fontTab);
    QTRY_VERIFY(fontName->hasActiveFocus());
    QVERIFY(apply->isEnabled());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("字符"));
    accessible = QAccessible::queryAccessibleInterface(fontName);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("字体系列"));
    capture("classic-character-format-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Character"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("strikeout").toString(),
             QStringLiteral("Single"));
    QVERIFY(updated.last()[3].toMap().value("outline").toBool());
    QCOMPARE(updated.last()[3].toMap().value("positionModeIndex").toInt(), 1);
    QCOMPARE(updated.last()[3].toMap().value("rotationIndex").toInt(), 1);
    QVERIFY(updated.last()[3].toMap().value("pairKerning").toBool());
    QVERIFY(updated.last()[3].toMap().value("noHyphenation").toBool());
    QVERIFY(updated.last()[3].toMap().value("twoLines").toBool());
    QCOMPARE(updated.last()[3].toMap().value("startBracketIndex").toInt(),
             targetStartBracket);
    QCOMPARE(updated.last()[3].toMap().value("endBracketIndex").toInt(),
             targetEndBracket);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->characterFormatAvailable() && !action->enabled);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Character..."));
    QCOMPARE(prepared.size(), keyboardPrepareCount + 1);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-character-format-readonly");
    QTest::keyClick(window, Qt::Key_Escape);
    auto *readonlyMenu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(readonlyMenu);
    QTRY_VERIFY(!readonlyMenu->property("visible").toBool());
    document->forceActiveFocus();
    const auto readonlyTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_C, Qt::AltModifier);
    QCOMPARE(triggered.size(), readonlyTriggerCount);
    QCOMPARE(prepared.size(), keyboardPrepareCount + 1);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
  }
  void classicCharacterCustomSizeWorkflow() {
    configure(0, 0, false, false, "en");
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI custom character size.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto *dialog = window->findChild<QObject *>("characterFormatDialog");
    auto *document = findItem("documentView");
    QVERIFY(dialog && document);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("character-custom-size-failure");
      QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int column = 0; column < 5; ++column)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTRY_VERIFY(session->textSelectionValid() && session->characterFormatAvailable());
    const auto *sizeCommand = commands->get("writer.fontSize");
    QVERIFY(sizeCommand);
    QTRY_COMPARE(sizeCommand->value, QString("12"));
    QSignalSpy updated(session, &lm::DocumentSession::characterFormatUpdated);
    // Deliver the user's first Tab on the opened notification. A delayed
    // initial-focus reset must not undo the keyboard move to Style.
    QSignalMapper opened;
    opened.setMapping(dialog, 0);
    QVERIFY(connect(dialog, SIGNAL(opened()), &opened, SLOT(map())));
    bool sentFirstTab = false;
    connect(&opened, &QSignalMapper::mappedInt, this, [&](int) {
      auto *fontName = findItem("characterFormatFontName");
      QVERIFY(fontName && fontName->hasActiveFocus());
      QVERIFY(!sentFirstTab);
      sentFirstTab = true;
      QTest::keyClick(window, Qt::Key_Tab);
    });
    QVERIFY(commands->trigger("writer.characterDialog"));
    QTRY_VERIFY(dialog->property("opened").toBool() && sentFirstTab);
    auto *fontStyle = findItem("characterFormatFontStyle");
    auto *size = findItem("characterFormatFontSize");
    auto *apply = findItem("characterFormatApply");
    auto *sizeEditor = findItem("characterFormatFontSizeEditor");
    QVERIFY(fontStyle && size && apply && sizeEditor);
    QTRY_COMPARE(sizeEditor->property("text").toString(), QString("12 pt"));
    QTRY_VERIFY(fontStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(sizeEditor->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(sizeEditor);
    QVERIFY(accessible && accessible->state().editable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font size"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_1);
    QTRY_COMPARE(sizeEditor->property("text").toString(), QString("1"));
    QVERIFY(!apply->isEnabled() && !session->dirty());
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY(updated.isEmpty() && dialog->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_3);
    QTest::keyClick(window, Qt::Key_Period);
    QTest::keyClick(window, Qt::Key_7);
    QTRY_COMPARE(sizeEditor->property("text").toString(), QString("13.7"));
    QTRY_VERIFY(apply->isEnabled());
    QVERIFY(!session->dirty());
    capture("classic-character-typed-size");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!updated.isEmpty() ||
                                 !session->characterFormatError().isEmpty(),
                             30000);
    QVERIFY2(session->characterFormatError().isEmpty(),
             qPrintable(session->characterFormatError()));
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 30000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("fontSize").toString(), QString("13.7 pt"));
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE(sizeCommand->value, QString("13.7"));
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(sizeCommand->value, QString("12"));
    QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
    QTRY_COMPARE(sizeCommand->value, QString("13.7"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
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
  app.setApplicationName("ClassicCharacterStylesUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicCharacterStylesUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicCharacterStylesUiTests.moc"
