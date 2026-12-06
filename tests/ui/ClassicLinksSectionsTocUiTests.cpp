// Classic UI Navigator bookmarks, sections, links, references, TOC & bookmark fault workflows.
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
#ifdef Q_OS_UNIX
#include <csignal>
#endif

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicLinksSectionsTocUiTests : public QObject {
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
  void classicNavigatorPageAndBookmarkWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    const auto source = temporary.path() +
                        "/Navigator page and bookmark 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    QFile originalFile(source);
    QVERIFY(originalFile.open(QIODevice::ReadOnly));
    const auto original = originalFile.readAll();
    originalFile.close();
    QVERIFY(!original.isEmpty());
    QSignalSpy pageFinished(session,
                            &lm::DocumentSession::pageNavigationFinished);
    QSignalSpy bookmarkFinished(
        session, &lm::DocumentSession::bookmarkNavigationFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-navigator-workflow-failure");
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->physicalPageCount(), 8, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->pageNavigationAvailable());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // The menu opens the modeless tool. The rail owns the docked workflow.
    auto *railButton = findItem("classicSidebarRail-NavigatorDeck");
    QVERIFY(railButton && railButton->isEnabled());
    auto *viewMenu = findItem("classic-menu-2");
    QVERIFY(viewMenu && viewMenu->isEnabled());
    pressRenderedButton(viewMenu);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QQuickItem *navigatorEntry = nullptr;
    for (int index = 0; index < menuList->property("count").toInt(); ++index) {
      menuList->setProperty("currentIndex", index);
      QCoreApplication::processEvents();
      auto *candidate =
          menuList->property("currentItem").value<QQuickItem *>();
      if (candidate &&
          candidate->objectName() == "classic-menu-entry-.uno:Navigator") {
        navigatorEntry = candidate;
        break;
      }
    }
    QVERIFY2(navigatorEntry, "missing official View > Navigator entry");
    QVERIFY(navigatorEntry->isEnabled());
    auto *navigatorEntryAccessible =
        QAccessible::queryAccessibleInterface(navigatorEntry);
    QVERIFY(navigatorEntryAccessible);
    QCOMPARE(navigatorEntryAccessible->text(QAccessible::Name),
             QString("Navigator"));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    auto *floating = window->findChild<QQuickWindow *>("classicFloatingNavigator");
    QVERIFY(floating);
    QTRY_VERIFY(floating->isVisible());
    QVERIFY(!window->property("inspectorOpen").toBool());
    QCOMPARE(floating->title(), QString("Navigator"));
    floating->close();
    QTRY_VERIFY(!floating->isVisible());
    pressRenderedButton(railButton);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    auto *navigator = findItem("classicNavigator");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *pageNumber = findItem("classicNavigatorPageNumber");
    auto *goToPage = findItem("classicNavigatorGoToPage");
    auto *tree = findItem("classicNavigatorContentTree");
    QQuickItem *headings = nullptr;
    QQuickItem *bookmarks = nullptr;
    QVERIFY2(sidebar, "missing Classic Sidebar");
    QVERIFY2(navigator, "missing Navigator panel");
    QVERIFY2(document, "missing production Writer document view");
    QVERIFY2(pageNumber, "missing Navigator page control");
    QVERIFY2(goToPage, "missing Navigator Go button");
    QVERIFY2(tree, "missing Navigator content tree");
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QVERIFY(navigator->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(
        (headings = findItem("classicNavigatorCategory-headings")), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(
        (bookmarks = findItem("classicNavigatorCategory-bookmarks")), 3000);
    QCOMPARE(pageNumber->property("value").toInt(), 1);
    QCOMPARE(pageNumber->property("to").toInt(), 8);
    QVERIFY(goToPage->isEnabled());
    QVERIFY(!headings->isEnabled() && bookmarks->isEnabled());
    auto *treeAccessible = QAccessible::queryAccessibleInterface(tree);
    auto *headingsAccessible =
        QAccessible::queryAccessibleInterface(headings);
    auto *bookmarksAccessible =
        QAccessible::queryAccessibleInterface(bookmarks);
    QVERIFY(treeAccessible && headingsAccessible && bookmarksAccessible);
    QCOMPARE(treeAccessible->text(QAccessible::Name),
             QString("Document contents"));
    QVERIFY(headingsAccessible->state().disabled);
    QVERIFY(headingsAccessible->text(QAccessible::Description)
                .contains("not available"));
    QVERIFY(!bookmarksAccessible->state().disabled);
    QTRY_COMPARE(tree->property("count").toInt(), 18);

    // Exercise the visible page control while preserving navigation-only
    // dirty/history behavior.
    QVERIFY(navigator->setProperty("targetPage", 8));
    pressRenderedButton(goToPage);
    QTRY_COMPARE_WITH_TIMEOUT(pageFinished.size(), 1, 12000);
    QVERIFY2(pageFinished.last()[4].toString().isEmpty(),
             qPrintable(pageFinished.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    auto *notice = findItem("classicNavigatorNotice");
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    QVERIFY(notice->property("text").toString().contains("page 8"));

    auto *first = findItem("classicNavigatorBookmark-0");
    auto *last = findItem("classicNavigatorBookmark-2");
    QVERIFY(first && last && first->isVisible() && last->isVisible());
    const auto firstName = session->bookmarks().at(0);
    QCOMPARE(firstName, QStringLiteral("LM First α"));
    QCOMPARE(first->property("text").toString(),
             firstName);
    auto *firstAccessible = QAccessible::queryAccessibleInterface(first);
    QVERIFY(firstAccessible);
    QCOMPARE(firstAccessible->text(QAccessible::Name),
             firstName);
    QVERIFY(firstAccessible->text(QAccessible::Description)
                .contains("Double-click"));
    const auto firstPoint = first->mapToScene(
        QPointF(first->width() / 2., first->height() / 2.)).toPoint();
    QTest::mouseDClick(window, Qt::LeftButton, {}, firstPoint);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 1, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             firstName);
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 1);
    QVERIFY2(bookmarkFinished.last()[7].toString().isEmpty(),
             qPrintable(bookmarkFinished.last()[7].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    capture("classic-navigator-bookmark-page");

    // The same live row is keyboard navigable. Navigation must not add an
    // Undo/Redo entry or alter the document bytes.
    last->forceActiveFocus();
    QTRY_VERIFY(last->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 2, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             QStringLiteral("LM Last % mark"));
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 8);
    QVERIFY2(bookmarkFinished.last()[7].toString().isEmpty(),
             qPrintable(bookmarkFinished.last()[7].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);
    QFile unchanged(source);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), original);

    // Escape from the rail retains the existing Classic collapse behavior.
    railButton->forceActiveFocus();
    QTRY_VERIFY(railButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());

    // Navigation remains a read-only operation. Exercise the same production
    // panel against an owned read-only fixture and retain the file oracle.
    session->close(true);
    const auto readonlyFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("readonly bookmark point navigation.odt");
    const auto readonlySource = temporary.path() +
        "/Navigator readonly bookmark 中文.odt";
    QVERIFY2(QFile::copy(readonlyFixture, readonlySource),
             qPrintable(readonlyFixture));
    QFile readonlyFile(readonlySource);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyOriginal = readonlyFile.readAll();
    readonlyFile.close();
    QVERIFY(!readonlyOriginal.isEmpty());
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly());
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->pageNavigationAvailable());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    pressRenderedButton(railButton);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *readonlyLast = findItem("classicNavigatorBookmark-2");
    QVERIFY(readonlyLast);
    QTRY_VERIFY(readonlyLast->isEnabled());
    readonlyLast->forceActiveFocus();
    QTRY_VERIFY(readonlyLast->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 3, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             QStringLiteral("LM Last % mark"));
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 8);
    QVERIFY(bookmarkFinished.last()[7].toString().isEmpty());
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);
    QFile readonlyUnchanged(readonlySource);
    QVERIFY(readonlyUnchanged.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyUnchanged.readAll(), readonlyOriginal);
    capture("classic-navigator-readonly");
  }
  void classicIndexEntryWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI index entry source.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-index-entry-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("indexEntryDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    auto *action = commands->get("writer.insertIndexEntry");
    QTRY_VERIFY(action && action->enabled && session->indexEntryAvailable());
    QTRY_COMPARE(session->selectedText(), QString("Alpha"));

    const auto openEntry = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        auto *insert = findItem("classic-menu-entry-.uno:InsertMenu");
        QVERIFY(insert && insert->isVisible());
        pressRenderedButton(insert);
      }
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      QQuickItem *indexes = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !indexes; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-.uno:IndexesMenu")
          indexes = candidate;
      }
      QVERIFY(indexes && indexes->isEnabled());
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_VERIFY(((entry = findItem(
                        "classic-menu-entry-writer.insertIndexEntry")) ||
                   (entry = findItem(
                        "classic-menu-entry-.uno:InsertIndexesEntry"))) &&
                  entry->isVisible());
      QCOMPARE(entry->objectName(),
               QString("classic-menu-entry-writer.insertIndexEntry"));
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      for (int i = 0; i < list->property("count").toInt(); ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        if (list->property("currentItem").value<QQuickItem *>() == entry)
          break;
      }
      QCOMPARE(list->property("currentItem").value<QQuickItem *>(), entry);
    };

    QQuickItem *entry = nullptr;
    openEntry(entry);
    QVERIFY(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             entry->property("displayLabel").toString());
    pressRenderedButton(entry);
    auto *dialog = window->findChild<QObject *>("indexEntryDialog");
    auto *accept = findItem("indexEntryAccept");
    auto *cancel = findItem("indexEntryCancel");
    QVERIFY(dialog && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                accept->hasActiveFocus());
    QCOMPARE(dialog->property("requestText").toString(), QString("Alpha"));
    auto *acceptAccessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(acceptAccessible && acceptAccessible->state().focused &&
            !acceptAccessible->state().disabled);
    QCOMPARE(acceptAccessible->text(QAccessible::Name),
             QString("Insert Alphabetical Index entry"));
    capture("classic-index-entry-cancel");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    openEntry(entry);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                accept->hasActiveFocus());
    QSignalSpy finished(session,
                        &lm::DocumentSession::indexEntryFinished);
    capture("classic-index-entry-ready");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-index-entry-applied");
  }
  void classicBookmarkWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("toolbar-space") << QString("toolbar-space") << 1;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 2;
  }
  void classicBookmarkWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI bookmark "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered),
        finished(session,&lm::DocumentSession::bookmarkInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("bookmark-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("bookmarkInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertBookmark");QVERIFY(action && action->uno==".uno:InsertBookmark" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->bookmarkInsertionAvailable());
    auto *button=findItem("tool-writer.insertBookmark");QVERIFY(button && button->isEnabled());
    auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
    revealStandardToolbarButton(button, bar);
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Bookmark..."));
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openBookmarkMenu=[&](QQuickItem *&entry) {
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);
      entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){
        list->setProperty("currentIndex",i);QCoreApplication::processEvents();
        auto *candidate=list->property("currentItem").value<QQuickItem *>();
        if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertBookmark")entry=candidate;
      }
      QVERIFY(entry);
    };
    capture("classic-bookmark-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else if(activation==1){button->forceActiveFocus();QTRY_VERIFY(button->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      QQuickItem *entry=nullptr;openBookmarkMenu(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("bookmarkInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertBookmark"));
    auto *nameField=findItem("bookmarkInsertionName");QVERIFY(nameField);QTRY_VERIFY(nameField->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(nameField);QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Bookmark name"));
    const auto name=QStringLiteral("UI_Bookmark_中文_")+mode;
    QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(nameField->property("text").toString(),name);capture("classic-bookmark-dialog-"+mode);
    auto count=finished.size();
    if(activation==0)pressRenderedButton(findItem("bookmarkInsertionAccept"));else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-bookmark-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if(activation==2){
      // The menu action is deferred until popup focus is restored. It must
      // retain the originating document identity instead of opening a
      // bookmark dialog against a document opened in between.
      document->forceActiveFocus();QQuickItem *entry=nullptr;openBookmarkMenu(entry);
      auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));
      session->open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      QTest::qWait(50);QCOMPARE(triggered.size(),old);QVERIFY(!dialog->property("visible").toBool());
      session->open(QUrl::fromLocalFile(target),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      document->forceActiveFocus();QTRY_VERIFY(action->enabled);
    }

    // A duplicate stays in the dialog with an actionable error and cannot
    // dirty the clean saved document even though Core would auto-rename it.
    QVERIFY(commands->trigger("writer.insertBookmark"));QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(nameField->hasActiveFocus());QGuiApplication::clipboard()->setText(name);
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(nameField->property("text").toString(),name);
    count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY(!finished.last()[2].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool() && dialog->property("problem").toString().contains("already exists"));
    QVERIFY(!session->dirty() && !session->bookmarkInsertionPending());capture("classic-bookmark-duplicate-"+mode);
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());

    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry=nullptr;openBookmarkMenu(entry);QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-bookmark-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicSectionWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::addColumn<QString>("language");
    QTest::newRow("menu-mouse-en") << QString("menu-mouse-en") << 0
                                    << QString("en");
    QTest::newRow("menu-return-zh") << QString("menu-return-zh") << 1
                                     << QString("zh");
  }
  void classicSectionWorkflow() {
    QFETCH(QString, mode); QFETCH(int, activation); QFETCH(QString, language);
    configure(0, activation, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI section " + mode;
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    QSignalSpy saved(session, &lm::DocumentSession::saved),
        triggered(commands, &lm::CommandRegistry::triggered),
        finished(session,
                 &lm::DocumentSession::sectionInsertionFinished),
        renamed(session, &lm::DocumentSession::sectionRenameFinished),
        removed(session, &lm::DocumentSession::sectionRemovalFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("section-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("sectionInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (auto *dialog = window->findChild<QObject *>("sectionRenameDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    auto *document = findItem("documentView"); QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.insertSection");
    QVERIFY(action && action->uno == ".uno:InsertSection" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->sectionInsertionAvailable());
    const auto openEntry = [&](QQuickItem *&entry) {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      entry = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.insertSection")
          entry = candidate;
      }
      QVERIFY(entry);
      const auto item = scriptVariant(entry->property("modelData")).toMap();
      QCOMPARE(item.value("uno").toString(), QString(".uno:InsertSection"));
      QCOMPARE(item.value("order").toInt(), 9);
    };
    QQuickItem *entry = nullptr;
    openEntry(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    capture("classic-section-entry-" + mode);
    const auto triggerCount = triggered.size();
    if (activation == 0)
      pressRenderedButton(entry);
    else {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
    }
    auto *dialog = window->findChild<QObject *>("sectionInsertionDialog");
    QVERIFY(dialog); QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.insertSection"));
    QCOMPARE(dialog->property("title").toString(),
             language == "zh" ? QStringLiteral("插入区域")
                                : QStringLiteral("Insert Section"));
    auto *nameField = findItem("sectionInsertionName"); QVERIFY(nameField);
    QTRY_VERIFY(nameField->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(nameField);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("区域名称")
                                : QStringLiteral("Section name"));
    const auto name = QStringLiteral("UI Section 中文 ") + mode;
    QGuiApplication::clipboard()->setText(name);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(nameField->property("text").toString(), name);
    auto *accept = findItem("sectionInsertionAccept"); QVERIFY(accept);
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("插入文档区域")
                                : QStringLiteral("Insert document section"));
    capture("classic-section-dialog-" + mode);
    const auto count = finished.size();
    if (activation == 0)
      pressRenderedButton(accept);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(finished.last()[1].toString(), name);
    QCOMPARE(finished.last()[2].toString(), name);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-section-applied-" + mode);
    const auto saveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // Writer's original Format > Sections entry remains the only production
    // surface for this bounded v1. Mouse and keyboard activation must expose
    // the typed dialog, not the raw native command.
    auto *renameAction = commands->get("writer.editSections");
    QVERIFY(renameAction && renameAction->uno == ".uno:EditRegion" &&
            !renameAction->checkable && !renameAction->requiresValue);
    QTRY_VERIFY(renameAction->enabled && session->sectionRenameAvailable());
    const auto openRenameEntry = [&](QQuickItem *&renameEntry) {
      if (auto *top = findItem("classic-menu-4"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *format = nullptr;
        QTRY_VERIFY((format = findItem(
                         "classic-menu-entry-.uno:FormatMenu")) &&
                    format->isVisible());
        pressRenderedButton(format);
      }
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      renameEntry = nullptr;
      int renameIndex = -1;
      for (int i = 0; i < list->property("count").toInt() && renameIndex < 0;
           ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.editSections")
          renameIndex = i;
      }
      QVERIFY(renameIndex >= 0);
      // currentIndex keeps the delegate alive, but Qt 6.11's offscreen
      // ListView does not always scroll the final delegate fully above the
      // popup footer.  Put the last command at the bottom of the actual
      // viewport before reacquiring and exercising the delegate: changing
      // contentY may recycle the previous currentItem synchronously.
      const auto bottomContentY = qMax(
          0.0, list->property("contentHeight").toDouble() - list->height());
      renameEntry = nullptr;
      list->setProperty("contentY", bottomContentY);
      list->setProperty("currentIndex", renameIndex);
      QCoreApplication::processEvents();
      QVERIFY(!window->grabWindow().isNull());
      QTRY_VERIFY((renameEntry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  renameEntry->objectName() ==
                      "classic-menu-entry-writer.editSections");
      QTRY_VERIFY(!list->property("moving").toBool());
      QTest::qWait(50);
      const auto item = scriptVariant(renameEntry->property("modelData")).toMap();
      QCOMPARE(item.value("uno").toString(), QString(".uno:EditRegion"));
      QCOMPARE(item.value("order").toInt(), 20);
    };
    QQuickItem *renameEntry = nullptr;
    openRenameEntry(renameEntry);
    auto *renameEntryAccessible =
        QAccessible::queryAccessibleInterface(renameEntry);
    QVERIFY(renameEntryAccessible && !renameEntryAccessible->state().disabled);
    capture("classic-section-rename-entry-" + mode);
    const auto renameTriggerCount = triggered.size();
    if (activation == 0) {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      // ListView delegates use content coordinates. Qt 6.11's offscreen
      // mapToScene/accessibility rect does not subtract contentY for this
      // scrolled popup, so address the visible rendered center explicitly.
      const auto point = list->mapToScene(QPointF(
          renameEntry->x() + renameEntry->width() / 2,
          renameEntry->y() - list->property("contentY").toDouble() +
              renameEntry->height() / 2)).toPoint();
      QTest::mousePress(window, Qt::LeftButton, {}, point);
      QTest::qWait(30);
      QTest::mouseRelease(window, Qt::LeftButton, {}, point);
    } else {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_COMPARE(triggered.size(), renameTriggerCount + 1);
    auto *renameDialog =
        window->findChild<QObject *>("sectionRenameDialog");
    QVERIFY(renameDialog);
    QTRY_VERIFY(renameDialog->property("visible").toBool());
    QCOMPARE(triggered.last()[0].toString(), QString("writer.editSections"));
    QCOMPARE(renameDialog->property("title").toString(),
             language == "zh" ? QStringLiteral("区域")
                                : QStringLiteral("Sections"));
    auto *renameField = findItem("sectionRenameName"); QVERIFY(renameField);
    QTRY_VERIFY(renameField->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(renameField);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("新区域名称")
                                : QStringLiteral("New section name"));
    auto *renameExplanation = findItem("sectionRenameExplanation");
    QVERIFY(renameExplanation);
    QCOMPARE(
        renameExplanation->property("text").toString(),
        language == "zh"
            ? QStringLiteral(
                  "此受限工作流仅在 LibreOffice 报告文档恰好包含一个普通区域时，才会重命名或移除该区域。"
                  "移除区域后，其内容仍保留在文档中。"
                  "包含多个区域或不受支持区域配置的文档将保持不变。")
            : QStringLiteral(
                  "This bounded workflow renames or removes a section only "
                  "when LibreOffice reports exactly one ordinary section. "
                  "Removing the section keeps its content in the document. "
                  "Documents with multiple or unsupported section "
                  "configurations remain unchanged."));
    const auto renamedName = QStringLiteral("UI Renamed Section 中文 ") + mode;
    QGuiApplication::clipboard()->setText(renamedName);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(renameField->property("text").toString(), renamedName);
    auto *renameAccept = findItem("sectionRenameAccept"); QVERIFY(renameAccept);
    accessible = QAccessible::queryAccessibleInterface(renameAccept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("重命名文档区域")
                                : QStringLiteral("Rename document section"));
    capture("classic-section-rename-dialog-" + mode);
    const auto renameCount = renamed.size();
    if (activation == 0)
      pressRenderedButton(renameAccept);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), renameCount + 1, 20000);
    QVERIFY2(renamed.last()[3].toBool(),
             qPrintable(renamed.last()[4].toString()));
    QCOMPARE(renamed.last()[1].toString(), name);
    QCOMPARE(renamed.last()[2].toString(), renamedName);
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-section-renamed-" + mode);
    const auto renameSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), renameSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // Removal shares Writer's original Format > Sections entry.  The first
    // activation is a UI-only warning and Escape must leave native state and
    // history unchanged.  Only the second explicit activation may dispatch
    // the typed removal request.
    auto openRemovalDialog = [&] {
      QQuickItem *removeEntry = nullptr;
      openRenameEntry(removeEntry);
      const auto before = triggered.size();
      if (activation == 0) {
        auto *list = findItem("classicMenuEntries"); QVERIFY(list);
        const auto point = list->mapToScene(QPointF(
            removeEntry->x() + removeEntry->width() / 2,
            removeEntry->y() - list->property("contentY").toDouble() +
                removeEntry->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, point);
        QTest::qWait(30);
        QTest::mouseRelease(window, Qt::LeftButton, {}, point);
      } else {
        auto *list = findItem("classicMenuEntries"); QVERIFY(list);
        list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      }
      QTRY_COMPARE(triggered.size(), before + 1);
      QCOMPARE(triggered.last()[0].toString(),
               QString("writer.editSections"));
      QTRY_VERIFY(renameDialog->property("visible").toBool());
    };
    openRemovalDialog();
    auto *removeButton = findItem("sectionRemoveButton"); QVERIFY(removeButton);
    auto *removeConfirmation = findItem("sectionRemoveConfirmation");
    QVERIFY(removeConfirmation);
    QVERIFY(!removeConfirmation->isVisible());
    QCOMPARE(removeButton->property("text").toString(),
             language == "zh" ? QStringLiteral("移除")
                                : QStringLiteral("Remove"));
    accessible = QAccessible::queryAccessibleInterface(removeButton);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("移除文档区域")
                                : QStringLiteral("Remove document section"));
    QCOMPARE(accessible->text(QAccessible::Description),
             language == "zh"
                 ? QStringLiteral("准备移除文档中唯一的区域，同时保留其中的内容")
                 : QStringLiteral(
                       "Prepare to remove the document's only section while "
                       "retaining its content"));
    if (activation == 1) {
      QVERIFY(renameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(removeButton->hasActiveFocus());
    }
    const auto removalCount = removed.size();
    if (activation == 0)
      pressRenderedButton(removeButton);
    else {
      removeButton->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_VERIFY(removeConfirmation->isVisible());
    QCOMPARE(removed.size(), removalCount);
    QVERIFY(!session->dirty() && !session->sectionRemovalPending());
    QCOMPARE(removeConfirmation->property("text").toString(),
             language == "zh"
                 ? QStringLiteral(
                       "移除区域后，其内容仍保留在文档中。选择“应用移除”以继续。")
                 : QStringLiteral(
                       "Removing the section keeps its content in the "
                       "document. Choose Apply removal to continue."));
    QCOMPARE(removeButton->property("text").toString(),
             language == "zh" ? QStringLiteral("应用移除")
                                : QStringLiteral("Apply removal"));
    accessible = QAccessible::queryAccessibleInterface(removeButton);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("应用区域移除")
                                : QStringLiteral("Apply section removal"));
    QCOMPARE(accessible->text(QAccessible::Description),
             language == "zh" ? QStringLiteral("移除区域结构并保留其中的内容")
                                : QStringLiteral(
                                      "Remove the section wrapper and retain "
                                      "its content"));
    capture("classic-section-remove-confirmation-" + mode);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(removed.size(), removalCount);
    QVERIFY(!session->dirty() && !session->sectionRemovalPending());

    openRemovalDialog();
    removeButton = findItem("sectionRemoveButton"); QVERIFY(removeButton);
    if (activation == 1) {
      QVERIFY(renameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(removeButton->hasActiveFocus());
    }
    if (activation == 0)
      pressRenderedButton(removeButton);
    else {
      removeButton->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_VERIFY(removeConfirmation->isVisible());
    if (activation == 0)
      pressRenderedButton(removeButton);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), removalCount + 1, 20000);
    QVERIFY2(removed.last()[1].toBool(),
             qPrintable(removed.last()[2].toString()));
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!renameAction->enabled &&
                !session->sectionRemovalAvailable());
    capture("classic-section-removed-" + mode);
    const auto removeSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), removeSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if (activation == 1) {
      // Deferred menu dispatch remains bound to the document epoch that
      // opened the popup; a later document cannot inherit the action.
      document->forceActiveFocus(); openEntry(entry);
      auto *chrome = findItem("classicChrome"); QVERIFY(chrome);
      const auto before = triggered.size();
      const auto item = scriptVariant(entry->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, item)));
      session->open(QUrl::fromLocalFile(source), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      QTest::qWait(50); QCOMPARE(triggered.size(), before);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      document->forceActiveFocus();
    } else {
      const auto readonly = prefix + " readonly.odt";
      QProcess copy;
      copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--readonly-copy", target, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled);
      QTRY_VERIFY(!renameAction->enabled);
      openEntry(entry); QVERIFY(entry); QVERIFY(!entry->isEnabled());
      entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      // A disabled entry intentionally leaves the Insert popup open. Close it
      // before exercising Format > Sections; otherwise the first Format click
      // only dismisses the existing popup and a recycled ListView delegate can
      // leave the test holding a stale QQuickItem pointer.
      auto *menu = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(menu);
      QVERIFY(QMetaObject::invokeMethod(menu, "close"));
      QTRY_VERIFY(!menu->property("visible").toBool());
      entry = nullptr;
      renameEntry = nullptr;
      openRenameEntry(renameEntry); QVERIFY(renameEntry);
      QVERIFY(!renameEntry->isEnabled());
      renameEntryAccessible = QAccessible::queryAccessibleInterface(renameEntry);
      QVERIFY(renameEntryAccessible && renameEntryAccessible->state().disabled);
      auto *renameList = findItem("classicMenuEntries"); QVERIFY(renameList);
      renameList->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      QVERIFY(!renameDialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-section-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicHyperlinkWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::addColumn<bool>("selected");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0 << false;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1 << false;
    QTest::newRow("ctrl-k-selected") << QString("ctrl-k-selected") << 2 << true;
  }
  void classicHyperlinkWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);QFETCH(bool,selected);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI hyperlink "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered),
        finished(session,&lm::DocumentSession::hyperlinkInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("hyperlink-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("hyperlinkInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      if(auto *dialog=window->findChild<QObject *>("hyperlinkOpenDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    if(selected){QTest::keyClick(window,Qt::Key_End);QTest::keyClick(window,Qt::Key_Home,Qt::ShiftModifier);QTRY_VERIFY(session->textSelectionValid());}
    auto *action=commands->get("writer.insertHyperlink");QVERIFY(action && action->uno==".uno:HyperlinkDialog" && action->shortcut=="Ctrl+K");
    QTRY_VERIFY(action->enabled && session->hyperlinkInsertionAvailable());
    auto *button=findItem("tool-writer.insertHyperlink");QVERIFY(button && button->isEnabled());
    auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
    revealStandardToolbarButton(button, bar);
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Hyperlink..."));
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openHyperlinkMenu=[&](QQuickItem *&entry){
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){list->setProperty("currentIndex",i);QCoreApplication::processEvents();auto *candidate=list->property("currentItem").value<QQuickItem *>();if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertHyperlink")entry=candidate;}
      QVERIFY(entry);
    };
    capture("classic-hyperlink-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else if(activation==1){QQuickItem *entry=nullptr;openHyperlinkMenu(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}
    else{document->forceActiveFocus();QTest::keyClick(window,Qt::Key_K,Qt::ControlModifier);}
    auto *dialog=window->findChild<QObject *>("hyperlinkInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertHyperlink"));
    auto *textField=findItem("hyperlinkInsertionText"),*urlField=findItem("hyperlinkInsertionUrl");QVERIFY(textField && urlField);
    accessible=QAccessible::queryAccessibleInterface(textField);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Hyperlink text"));
    auto *urlAccessible=QAccessible::queryAccessibleInterface(urlField);QVERIFY(urlAccessible);QCOMPARE(urlAccessible->text(QAccessible::Name),QString("Hyperlink URL"));
    QString display;
    if(selected){
      display=session->hyperlinkSelectionText();QVERIFY(!display.isEmpty());QCOMPARE(textField->property("text").toString(),display);QVERIFY(textField->property("readOnly").toBool());QTRY_VERIFY(urlField->hasActiveFocus());
    }else{
      display=QStringLiteral("UI Link 中文 ")+mode;QTRY_VERIFY(textField->hasActiveFocus());QGuiApplication::clipboard()->setText(display);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(textField->property("text").toString(),display);
      QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(urlField->hasActiveFocus());
    }
    const auto url=QString("https://example.com/ui/")+mode;
    QGuiApplication::clipboard()->setText(url);QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(urlField->property("text").toString(),url);capture("classic-hyperlink-dialog-"+mode);
    const auto count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY2(finished.last()[4].toBool(),qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-hyperlink-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QSignalSpy found(session,&lm::DocumentSession::findFinished),
        openRequested(session,&lm::DocumentSession::hyperlinkOpenRequested),
        openFinished(session,&lm::DocumentSession::hyperlinkOpenFinished);
    if(!selected){
      QVERIFY(session->findLiteral(display,false,true,session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QVERIFY(found.last()[2].toBool());
    }
    lm::test::ExternalUrlCapture openedUrls;
    QDesktopServices::setUrlHandler("https",&openedUrls,"capture");
    auto resetUrlHandler=qScopeGuard([]{QDesktopServices::unsetUrlHandler("https");});
    if(activation==0){
      auto *view=qobject_cast<lm::ModernDocumentView *>(document);QVERIFY(view);
      const auto linkRect=found.last()[4].toRectF();
      const auto itemRect=view->documentRectToItem(linkRect);
      QTRY_VERIFY(itemRect.intersects(QRectF(0,0,view->width(),view->height())));
      const auto point=view->mapToScene(itemRect.center()).toPoint();
      QTest::mouseClick(window,Qt::LeftButton,Qt::ControlModifier,point);
    }else{
      QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    }
    QTRY_COMPARE_WITH_TIMEOUT(openRequested.size(),1,10000);
    auto *openDialog=window->findChild<QObject *>("hyperlinkOpenDialog");QVERIFY(openDialog);
    QTRY_VERIFY(openDialog->property("visible").toBool());
    auto *openUrl=findItem("hyperlinkOpenUrl"),*openAccept=findItem("hyperlinkOpenAccept"),
        *openCancel=findItem("hyperlinkOpenCancel");
    QVERIFY(openUrl && openAccept && openCancel);
    QCOMPARE(openUrl->property("text").toString(),url);QTRY_VERIFY(openCancel->hasActiveFocus());
    auto *openUrlAccessible=QAccessible::queryAccessibleInterface(openUrl);QVERIFY(openUrlAccessible);
    QCOMPARE(openUrlAccessible->text(QAccessible::Name),QString("Link address"));
    auto *openAcceptAccessible=QAccessible::queryAccessibleInterface(openAccept);QVERIFY(openAcceptAccessible);
    QCOMPARE(openAcceptAccessible->text(QAccessible::Name),QString("Open link in default browser"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(openDialog->property("title").toString(),
                 QString::fromUtf8("打开链接"));
    QTRY_COMPARE(openAccept->property("text").toString(),
                 QString::fromUtf8("打开"));
    QCOMPARE(QAccessible::queryAccessibleInterface(openUrl)
                 ->text(QAccessible::Name),
             QString::fromUtf8("链接地址"));
    QCOMPARE(QAccessible::queryAccessibleInterface(openAccept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("在默认浏览器中打开链接"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(openDialog->property("title").toString(),
                 QString("Open Link"));
    QTRY_COMPARE(openAccept->property("text").toString(), QString("Open"));
    capture("classic-hyperlink-open-confirmation-"+mode);
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!openDialog->property("visible").toBool());
    QTRY_COMPARE(openFinished.size(),1);QVERIFY(!openFinished.last()[3].toBool());
    QVERIFY(openedUrls.urls.isEmpty() && !session->dirty());QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(openRequested.size(),2,10000);
    QTRY_VERIFY(openDialog->property("visible").toBool());
    pressRenderedButton(openAccept);
    QTRY_COMPARE(openedUrls.urls.size(),1);QCOMPARE(openedUrls.urls.first(),QUrl(url));
    QTRY_COMPARE(openFinished.size(),2);QVERIFY(openFinished.last()[3].toBool());
    QTRY_VERIFY(!openDialog->property("visible").toBool());
    QVERIFY(!session->dirty());QTRY_VERIFY(document->hasActiveFocus());
    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry=nullptr;openHyperlinkMenu(entry);QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-hyperlink-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicReferenceWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicReferenceWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI reference "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered),
        bookmark(session,&lm::DocumentSession::bookmarkInsertionFinished),
        finished(session,&lm::DocumentSession::referenceInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("reference-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("referenceInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    const auto name=QStringLiteral("UI_Reference_Target_中文_")+mode;
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QVERIFY(session->insertBookmark(name,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(bookmark.size(),1,10000);QVERIFY(bookmark.last()[2].toBool());
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    auto *action=commands->get("writer.insertReference");QVERIFY(action && action->uno==".uno:InsertReferenceField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->referenceInsertionAvailable());
    auto *standard = findItem("classicStandardToolbar");
    QVERIFY(standard);
    // Other isolated workflows can move the test fixture's toolbar viewport.
    QVERIFY(standard->setProperty("contentX", 0.0));
    QTRY_COMPARE(standard->property("contentX").toReal(), 0.0);
    auto *button=findItem("tool-writer.insertReference");QVERIFY(button && button->isEnabled());
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto referenceRow = [&](QQuickItem *list, QQuickItem *&entry) {
      QVERIFY(list);
      for (int index = 0; index < list->property("count").toInt() && !entry;
           ++index) {
        list->setProperty("currentIndex", index);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate &&
            candidate->objectName() == "classic-menu-entry-writer.insertReference")
          entry = candidate;
      }
      QTRY_VERIFY(entry && entry->isVisible() && entry->isEnabled());
      auto *rowAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(rowAccessible && !rowAccessible->state().disabled);
    };
    const auto triggerCount = triggered.size();
    if (activation == 0) {
      // Compact Standard has a direct click target at this width.
      QTRY_VERIFY(button->isVisible());
      auto *buttonAccessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(buttonAccessible && !buttonAccessible->state().invisible &&
              !buttonAccessible->state().disabled &&
              !buttonAccessible->state().checkable);
      QCOMPARE(buttonAccessible->text(QAccessible::Name),
               QString("Cross-reference..."));
      capture("classic-reference-control-"+mode);
      pressRenderedButton(button);
    } else {
      // The same action is clipped at Standard density. Check its actual
      // overflow representation before independently exercising Insert.
      auto *overflow = findItem("classicStandardOverflow");
      QTRY_VERIFY(overflow && overflow->isVisible() && !button->isVisible());
      pressRenderedButton(overflow);
      QTRY_VERIFY(overflow->property("overflowMenuOpen").toBool());
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      referenceRow(list, entry);
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!overflow->property("overflowMenuOpen").toBool());

      openInsert();
      QTRY_VERIFY((list = findItem("classicMenuEntries")) && list->isVisible());
      entry = nullptr;
      referenceRow(list, entry);
      capture("classic-reference-control-"+mode);
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("referenceInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertReference"));
    auto *field=findItem("referenceInsertionTarget");QVERIFY(field);QTRY_VERIFY(field->hasActiveFocus());
    auto *accessible=QAccessible::queryAccessibleInterface(field);QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Cross-reference bookmark"));
    QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(field->property("text").toString(),name);
    capture("classic-reference-dialog-"+mode);const auto count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY2(finished.last()[3].toBool(),qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-reference-applied-"+mode);
    if(activation==0){
      n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QVERIFY(!commands->trigger("writer.insertReference"));QVERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
      capture("classic-reference-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicTableOfContentsWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("insert-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("insert-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicTableOfContentsWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc " + mode + " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("tableOfContentsDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    auto *action = commands->get("writer.insertTableOfContents");
    QVERIFY(action && action->uno == ".uno:InsertMultiIndex" &&
            !action->checkable && !action->requiresValue && action->enabled);

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openTocMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *submenu = findCurrentEntry("classic-menu-entry-.uno:IndexesMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
      entry = nullptr;
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-writer.insertTableOfContents")) &&
                  entry->isVisible());
    };
    const auto activateEntry = [&](QQuickItem *entry) {
      if (!keyboard) {
        pressRenderedButton(entry);
        return;
      }
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    };

    QQuickItem *entry = nullptr;
    openTocMenu(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             entry->property("displayLabel").toString());
    const auto triggerCount = triggered.size();
    activateEntry(entry);
    auto *dialog = window->findChild<QObject *>("tableOfContentsDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertTableOfContents"));
    auto *accept = findItem("tableOfContentsAccept");
    QVERIFY(accept && accept->isEnabled());
    QTRY_VERIFY(accept->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Insert default table of contents"));
    capture("classic-table-of-contents-dialog-cancel-" + mode);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && finished.isEmpty());

    openTocMenu(entry);
    activateEntry(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-table-of-contents-dialog-" + mode);
    if (keyboard)
      QTest::keyClick(window, Qt::Key_Space);
    else
      pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-table-of-contents-applied-" + mode);

    if (!keyboard) {
      const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                                .dir().filePath(
                                    "readonly table of contents.odt");
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled && !session->tableOfContentsAvailable());
      openTocMenu(entry);
      QVERIFY(!entry->isEnabled());
      entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicTableOfContentsUpdateWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("update-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("update-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicTableOfContentsUpdateWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc update " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-update-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);

    auto *action = commands->get("writer.updateTableOfContents");
    QTRY_VERIFY(action && action->uno == ".uno:UpdateCurIndex" &&
                action->enabled &&
                session->tableOfContentsUpdateAvailable());
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsUpdateFinished);
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openUpdateMenu = [&](QQuickItem *&entry) {
      if (auto *top = findItem("classic-menu-8"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *tools = nullptr;
        QTRY_VERIFY((tools = findItem(
                         "classic-menu-entry-.uno:ToolsMenu")) &&
                    tools->isVisible());
        pressRenderedButton(tools);
      }
      auto *submenu = findCurrentEntry("classic-menu-entry-.uno:UpdateMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      entry = nullptr;
      QTRY_VERIFY((entry = findCurrentEntry(
                       "classic-menu-entry-writer.updateTableOfContents")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openUpdateMenu(entry);
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Update Index"));
    capture("classic-table-of-contents-update-" + mode);
    const auto triggerCount = triggered.size();
    if (keyboard) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.updateTableOfContents"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    if (!keyboard) {
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = temporary.path() + "/UI readonly toc update.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsUpdateAvailable());
      openUpdateMenu(entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-update-readonly");
    }
  }
  void classicTableOfContentsEditWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("toc-edit-context-mouse") << QString("mouse") << false;
    QTest::newRow("toc-edit-context-keyboard") << QString("keyboard") << true;
  }
  void classicTableOfContentsEditWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc edit " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-edit-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>(
              "tableOfContentsEditDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.editTableOfContents");
    QTRY_VERIFY(action && action->enabled &&
                session->tableOfContentsEditAvailable());
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsEditFinished);

    const auto openContextMenu = [&] {
      document->forceActiveFocus();
      if (keyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        const auto caret =
            document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        QVERIFY(!caret.isEmpty());
        const auto point = document->mapToScene(
            caret.center() + QPointF(8, 0)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, {}, point);
      }
    };
    openContextMenu();
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.editTableOfContents")) &&
                entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             QString("Edit Table of Contents..."));
    if (keyboard) {
      entry->forceActiveFocus();
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }

    auto *dialog = window->findChild<QObject *>(
        "tableOfContentsEditDialog");
    auto *title = window->findChild<QQuickItem *>(
        "tableOfContentsEditTitle");
    auto *accept = window->findChild<QQuickItem *>(
        "tableOfContentsEditAccept");
    QVERIFY(dialog && title && accept);
    QTRY_VERIFY(dialog->property("visible").toBool() && title->hasActiveFocus());
    auto *titleAccessible = QAccessible::queryAccessibleInterface(title);
    QVERIFY(titleAccessible);
    QCOMPARE(titleAccessible->text(QAccessible::Name),
             QString("Table of contents title"));
    QCOMPARE(titleAccessible->text(QAccessible::Description),
             QString("Enter a new title for the current table of contents"));
    if (!keyboard) {
      configure(0, 0, false, false, "zh");
      QTRY_COMPARE(dialog->property("title").toString(), QString("编辑目录"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Name),
                   QString("目录标题"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Description),
                   QString("为当前目录输入新标题"));
      configure(0, 0, false, false, "en");
      QTRY_COMPARE(dialog->property("title").toString(),
                   QString("Edit Table of Contents"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Name),
                   QString("Table of contents title"));
    }
    title->setProperty("text", QString("UI Example Contents 中文"));
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-table-of-contents-edit-dialog-" + mode);
    if (keyboard)
      QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    else
      pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.editTableOfContents"));
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-table-of-contents-edit-applied-" + mode);

    if (!keyboard) {
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = temporary.path() + "/UI readonly toc edit.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsEditAvailable());
      QTest::keyClick(window, Qt::Key_Menu);
      QTRY_VERIFY(window->findChild<QObject *>("classicReferenceMenu")
                      ->property("visible").toBool());
      QTRY_VERIFY(!(entry = findItem(
                        "classic-menu-entry-writer.editTableOfContents")) ||
                  !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-edit-readonly");
    }
  }
  void classicTableOfContentsRemovalWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("toc-context-mouse") << QString("mouse") << false;
    QTest::newRow("toc-context-keyboard") << QString("keyboard") << true;
  }
  void classicTableOfContentsRemovalWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc removal " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-removal-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session,
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.removeTableOfContents");
    QTRY_VERIFY(action && action->enabled &&
                session->tableOfContentsRemovalAvailable());
    if (!keyboard) {
      configure(0, 0, false, false, "zh");
      QVERIFY(!session->removeTableOfContents(
          session->documentEpoch(), session->textContextGeneration() - 1));
      QVERIFY(session->error().contains(QStringLiteral("删除目录需要当前可写目录")));
      QVERIFY(!session->dirty());
      configure(0, 0, false, false, "en");
    }
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session, &lm::DocumentSession::tableOfContentsRemovalFinished);

    const auto openContextMenu = [&] {
      document->forceActiveFocus();
      if (keyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        const auto caret =
            document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        QVERIFY(!caret.isEmpty());
        const auto point = document->mapToScene(
            caret.center() + QPointF(8, 0)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, {}, point);
      }
    };
    openContextMenu();
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.removeTableOfContents")) &&
                entry->isVisible() && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Delete Table of Contents"));
    capture("classic-table-of-contents-removal-" + mode);
    if (keyboard) {
      entry->forceActiveFocus();
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.removeTableOfContents"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!action->enabled &&
                !session->tableOfContentsRemovalAvailable());

    if (!keyboard) {
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      QTRY_VERIFY(session->dirty());
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly =
          temporary.path() + "/UI readonly toc removal.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsRemovalAvailable());
      QTest::keyClick(window, Qt::Key_Menu);
      QTRY_VERIFY(window->findChild<QObject *>("classicReferenceMenu")
                      ->property("visible").toBool());
      QTRY_VERIFY(!(entry = findItem(
                        "classic-menu-entry-writer.removeTableOfContents")) ||
                  !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-removal-readonly");
    }
  }
  void classicBookmarkNavigationWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("fixtureName");
    QTest::addColumn<QString>("language");
    QTest::addColumn<bool>("keyboard");
    QTest::addColumn<QString>("firstConfirmation");
    QTest::newRow("range-mouse-en")
        << QString("range-mouse-en")
        << QString("bookmark range navigation.odt") << QString("en")
        << false << QString("exact");
    QTest::newRow("point-keyboard-zh")
        << QString("point-keyboard-zh")
        << QString("bookmark point navigation.odt") << QString("zh")
        << true << QString("observed-movement");
  }
  void classicBookmarkNavigationWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, fixtureName);
    QFETCH(QString, language);
    QFETCH(bool, keyboard);
    QFETCH(QString, firstConfirmation);
    configure(0, 1, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath(fixtureName);
    const auto source = temporary.path() + "/UI bookmark navigation " +
                        mode + " 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy navigated(session,
                         &lm::DocumentSession::bookmarkNavigationFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("bookmark-navigation-failure-" + mode);
      if (auto *dialog = window->findChild<QObject *>(
              "bookmarkInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QVERIFY(session->bookmarkCatalogueError().isEmpty());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.insertBookmark");
    auto *button = findItem("tool-writer.insertBookmark");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(document && action && button && bar);
    QTRY_VERIFY(action->enabled && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    if (keyboard) {
      button->forceActiveFocus();
      QTRY_VERIFY(button->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(button);
    }

    auto *dialog = window->findChild<QObject *>("bookmarkInsertionDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *nameField = findItem("bookmarkInsertionName");
    auto *list = findItem("bookmarkCatalogueList");
    auto *goTo = findItem("bookmarkGoTo");
    QVERIFY(nameField && list && goTo);
    QTRY_VERIFY(nameField->hasActiveFocus());
    QTRY_COMPARE(list->property("count").toInt(), 3);
    QCOMPARE(list->property("currentIndex").toInt(), -1);
    QVERIFY(!goTo->isEnabled());
    QCOMPARE(dialog->property("requestCatalogueGeneration").toULongLong(),
             session->bookmarkCatalogueGeneration());
    auto *listAccessible = QAccessible::queryAccessibleInterface(list);
    auto *goToAccessible = QAccessible::queryAccessibleInterface(goTo);
    QVERIFY(listAccessible && goToAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("书签")
                              : QString("Bookmarks"));
    QCOMPARE(goToAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("转到所选书签")
                              : QString("Go to selected bookmark"));

    // The official dialog starts with no implicit first-row selection. Tab
    // reaches the catalogue; only an explicit row choice enables Go to.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(list->hasActiveFocus());

    const auto middle = QStringLiteral("LM Middle 中文");
    auto *selectedEntry = findItem("bookmarkCatalogue-1");
    QVERIFY(selectedEntry);
    if (keyboard) {
      QTest::keyClick(window, Qt::Key_Home);
      QTest::keyClick(window, Qt::Key_Down);
    } else {
      QVERIFY(selectedEntry->isVisible() && selectedEntry->isEnabled());
      auto *entryAccessible =
          QAccessible::queryAccessibleInterface(selectedEntry);
      QVERIFY(entryAccessible);
      QCOMPARE(entryAccessible->text(QAccessible::Name), middle);
      pressRenderedButton(selectedEntry);
    }
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(), middle);
    QTRY_VERIFY(selectedEntry->hasActiveFocus());
    QTRY_VERIFY(goTo->isEnabled());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(goTo->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(selectedEntry->hasActiveFocus());
    QTRY_VERIFY(list->hasActiveFocus());
    const auto navigate = [&](int page, const QString &expected,
                              bool exerciseBusyGuard = false) {
      const auto count = navigated.size();
#ifdef Q_OS_UNIX
      const auto helperPid = pid_t(session->engineProcessId());
      bool helperPaused = false;
      const auto resumeHelper = qScopeGuard([&] {
        if (helperPaused && session->engineProcessId() == helperPid)
          ::kill(helperPid, SIGCONT);
      });
      if (exerciseBusyGuard) {
        QVERIFY(helperPid > 0);
        QVERIFY(::kill(helperPid, SIGSTOP) == 0);
        helperPaused = true;
      }
#else
      exerciseBusyGuard = false;
#endif
      if (keyboard) {
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(goTo);
      }
      if (exerciseBusyGuard) {
        QTRY_VERIFY(dialog->property("navigationWaiting").toBool());
        QCOMPARE(dialog->property("pendingNavigationName").toString(),
                 middle);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(dialog->property("selectedBookmarkName").toString(),
                 middle);
#ifdef Q_OS_UNIX
        QVERIFY(::kill(helperPid, SIGCONT) == 0);
        helperPaused = false;
#endif
      }
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), count + 1, 12000);
      QCOMPARE(navigated.last()[4].toString(), expected);
      QCOMPARE(navigated.last()[5].toInt(), page);
      QVERIFY2(navigated.last()[7].toString().isEmpty(),
               qPrintable(navigated.last()[7].toString()));
      QVERIFY(navigated.last()[6].toRectF().height() > 0);
      QTRY_VERIFY(dialog->property("visible").toBool());
      QVERIFY(!dialog->property("navigationWaiting").toBool());
      QVERIFY(dialog->property("pendingNavigationName").toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->currentPhysicalPage(), page);
      auto *status = findItem("bookmarkNavigationStatus");
      QVERIFY(status && status->isVisible());
      const auto message = status->property("text").toString();
      QVERIFY(message.contains(QString::number(page)));
      if (language == "zh")
        QVERIFY(message.contains(QString::fromUtf8("第")));
      if (expected == "observed-movement")
        QVERIFY(language == "zh"
                    ? message.contains(QString::fromUtf8("无法确认当前位置的书签标识"))
                    : message.contains("exact bookmark identity is unavailable"));
      auto *statusAccessible = QAccessible::queryAccessibleInterface(status);
      QVERIFY(statusAccessible);
      QCOMPARE(statusAccessible->text(QAccessible::Name), message);
    };
    navigate(4, firstConfirmation, true);
    capture("classic-bookmark-navigation-middle-" + mode);

    // Home/End and Return exercise the actual list keyboard path independent
    // of how the dialog was opened. The official dialog stays open after Go to.
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End);
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(),
                 QStringLiteral("LM Last % mark"));
    auto *lastEntry = findItem("bookmarkCatalogue-2");
    QVERIFY(lastEntry);
    QTRY_VERIFY(lastEntry->hasActiveFocus());
    const auto lastCount = navigated.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), lastCount + 1, 12000);
    QCOMPARE(navigated.last()[4].toString(), firstConfirmation);
    QCOMPARE(navigated.last()[5].toInt(), 8);
    QVERIFY(navigated.last()[7].toString().isEmpty());

    const auto repeatCount = navigated.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), repeatCount + 1, 12000);
    QCOMPARE(navigated.last()[4].toString(),
             firstConfirmation == "exact"
                 ? QString("exact") : QString("idempotent-unconfirmed"));
    QCOMPARE(navigated.last()[5].toInt(), 8);
    QVERIFY(!session->dirty());
    capture("classic-bookmark-navigation-repeat-" + mode);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    if (firstConfirmation == "exact") {
      QCOMPARE(session->selectedBookmarkName(), QStringLiteral("LM Last % mark"));
      QTest::keyClick(window, Qt::Key_Right);
      QTRY_VERIFY(session->selectedBookmarkName().isEmpty());
    } else {
      QVERIFY(session->selectedBookmarkName().isEmpty());
    }
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source), original);
  }
  void classicBookmarkDeletionWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("language");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse-en") << QString("mouse-en") << QString("en")
                               << false;
    QTest::newRow("keyboard-zh") << QString("keyboard-zh") << QString("zh")
                                  << true;
  }
  void classicBookmarkDeletionWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, language);
    QFETCH(bool, keyboard);
    configure(0, 1, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("bookmark deletion.odt");
    const auto source = temporary.path() + "/UI bookmark delete " + mode +
                        " 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    QFile sourceFile(source);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const auto original = sourceFile.readAll();
    sourceFile.close();
    QSignalSpy deleted(session,
                       &lm::DocumentSession::bookmarkDeletionFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("bookmark-delete-failure-" + mode);
      if (auto *dialog = window->findChild<QObject *>(
              "bookmarkInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.insertBookmark");
    auto *button = findItem("tool-writer.insertBookmark");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(document && action && button && bar);
    QTRY_VERIFY(action->enabled && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    pressRenderedButton(button);

    auto *dialog = window->findChild<QObject *>("bookmarkInsertionDialog");
    auto *nameField = findItem("bookmarkInsertionName");
    auto *list = findItem("bookmarkCatalogueList");
    auto *goTo = findItem("bookmarkGoTo");
    auto *deleteButton = findItem("bookmarkDelete");
    auto *insert = findItem("bookmarkInsertionAccept");
    QVERIFY(dialog && nameField && list && goTo && deleteButton && insert);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(list->property("count").toInt(), 3);
    QVERIFY(!deleteButton->isEnabled());
    const auto target = QStringLiteral("LM Exact 中文 %");
    auto *first = findItem("bookmarkCatalogue-0");
    QVERIFY(first);
    if (keyboard) {
      QTRY_VERIFY(nameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Home);
    } else {
      pressRenderedButton(first);
    }
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(), target);
    QTRY_VERIFY(deleteButton->isEnabled() && goTo->isEnabled());
    auto *deleteAccessible = QAccessible::queryAccessibleInterface(deleteButton);
    QVERIFY(deleteAccessible);
    QCOMPARE(deleteAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("删除所选书签")
                              : QString("Delete selected bookmark"));
    const auto description = deleteAccessible->text(QAccessible::Description);
    QVERIFY(language == "zh"
                ? description.contains(QString::fromUtf8("不经确认"))
                : description.contains("without confirmation"));
    capture("classic-bookmark-delete-before-" + mode);

#ifdef Q_OS_UNIX
    const auto helperPid = pid_t(session->engineProcessId());
    QVERIFY(helperPid > 0 && ::kill(helperPid, SIGSTOP) == 0);
    bool helperPaused = true;
    const auto resumeHelper = qScopeGuard([&] {
      if (helperPaused && session->engineProcessId() == helperPid)
        ::kill(helperPid, SIGCONT);
    });
#endif
    if (keyboard) {
      first->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(goTo->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(deleteButton->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(deleteButton);
    }
#ifdef Q_OS_UNIX
    QTRY_VERIFY(dialog->property("deletionWaiting").toBool());
    QCOMPARE(dialog->property("pendingDeletionName").toString(), target);
    QVERIFY(!goTo->isEnabled() && !deleteButton->isEnabled() &&
            !insert->isEnabled());
    QVERIFY(::kill(helperPid, SIGCONT) == 0);
    helperPaused = false;
#endif
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(), 1, 12000);
    QVERIFY(deleted.last()[3].toBool());
    QVERIFY2(deleted.last()[4].toString().isEmpty(),
             qPrintable(deleted.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(!dialog->property("deletionWaiting").toBool());
    QTRY_COMPARE(list->property("count").toInt(), 2);
    QVERIFY(!session->bookmarks().contains(target));
    QVERIFY(session->bookmarks().contains(
        QStringLiteral("LM Exact 中文 % extended")));
    QCOMPARE(dialog->property("requestCatalogueGeneration").toULongLong(),
             session->bookmarkCatalogueGeneration());
    QTRY_VERIFY(list->hasActiveFocus());
    auto *status = findItem("bookmarkNavigationStatus");
    QVERIFY(status && status->isVisible());
    const auto statusText = status->property("text").toString();
    QVERIFY(statusText.contains(target));
    QVERIFY(language == "zh" ? statusText.contains(QString::fromUtf8("已删除"))
                              : statusText.contains("Deleted"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-bookmark-delete-after-" + mode);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());
    QFile after(source);
    QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), original);

    // Native read-only state disables the original Classic Bookmark entry,
    // so the mutation dialog and its Delete action cannot be reached.  Keep
    // navigation coverage in the typed bookmark-navigation workflow and prove
    // this visible entry exposes the disabled state to accessibility clients.
    const auto readonlyFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly bookmark deletion.odt");
    const auto readonlySource = temporary.path() +
        "/UI bookmark delete readonly " + mode + " 中文.odt";
    QVERIFY2(QFile::copy(readonlyFixture, readonlySource),
             qPrintable(readonlyFixture));
    QFile readonlyFile(readonlySource);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyOriginal = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(!action->enabled && !button->isEnabled());
    QVERIFY(!session->bookmarkDeletionAvailable());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QVERIFY(!dialog->property("visible").toBool());
    QVERIFY(!session->deleteBookmark(
        target, session->bookmarkCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!session->dirty() && !session->bookmarkDeletionPending());
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyOriginal);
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
  app.setApplicationName("ClassicLinksSectionsTocUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicLinksSectionsTocUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicLinksSectionsTocUiTests.moc"
