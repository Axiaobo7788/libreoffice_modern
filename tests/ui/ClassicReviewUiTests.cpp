// Classic UI comments, Track Changes toolbar, visibility & redline workflows.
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
#include "tests/ui/ClassicToolbarInspection.h"

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicReviewUiTests : public QObject {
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
  void classicTrackChangesToolbarStructure() {
    configure(0, 0, false, false, "en");
    window->resize(3000, 900);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = findItem("classicChrome");
    auto *standard = findItem("classicStandardToolbar");
    auto *toggle = findItem("classic-reference-.uno:TrackChangesBar");
    QVERIFY(chrome && standard && toggle);
    auto restoreToolbarState = qScopeGuard([&] {
      chrome->setProperty("trackChangesToolbarVisible", false);
      window->resize(1440, 900);
    });
    const auto bandHeight = chrome->property("bandHeight").toReal();
    QVERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    auto *changes = findItem("classicTrackChangesToolbar");
    QVERIFY(changes && !changes->isVisible() && changes->height() == 0);
    // configure() changes density synchronously, while ColumnLayout applies
    // the new three-band implicit height on its next polish pass.
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), 3 * bandHeight));
    const auto closedHeight = chrome->height();
    revealStandardToolbarButton(toggle, standard);
    QTRY_VERIFY(toggle->isVisible() && toggle->isEnabled());
    QVERIFY(!toggle->property("checked").toBool());
    auto *accessible = QAccessible::queryAccessibleInterface(toggle);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().checked &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Track Changes Functions"));

    // The production ToolBox button toggles the official fourth toolbar row.
    pressRenderedButton(toggle);
    QTRY_VERIFY(chrome->property("trackChangesToolbarVisible").toBool());
    QTRY_VERIFY(changes->isVisible() && changes->height() == bandHeight);
    // In the complete matrix an earlier popup may leave a pending polish;
    // the row state changes synchronously, while the parent implicit-height
    // propagation is queued for the next layout pass.
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), closedHeight + bandHeight));
    QVERIFY(toggle->property("checked").toBool());
    accessible = QAccessible::queryAccessibleInterface(toggle);
    QVERIFY(accessible && accessible->state().checked);
    QCOMPARE(toolbarSequence("classicTrackChangesToolbar"),
             QStringList({".uno:ShowTrackedChanges", ".uno:TrackChanges", "|",
                          ".uno:PreviousTrackedChange", ".uno:NextTrackedChange",
                          ".uno:AcceptTrackedChange", ".uno:RejectTrackedChange",
                          ".uno:AcceptAllTrackedChanges", ".uno:RejectAllTrackedChanges",
                          ".uno:AcceptTrackedChangeToNext",
                          ".uno:RejectTrackedChangeToNext",
                          ".uno:AcceptTrackedChanges", "|",
                          ".uno:InsertAnnotation", ".uno:CommentChangeTracking", "|",
                          ".uno:ProtectTraceChangeMode", ".uno:CompareDocuments",
                          ".uno:MergeDocuments"}));
    checkToolbarGroups("classicTrackChangesToolbar",
                       {".uno:TrackChanges", ".uno:AcceptTrackedChanges",
                        ".uno:CommentChangeTracking"});
    checkChangesIcons();
    for (const auto &uno : {".uno:TrackChanges", ".uno:AcceptTrackedChanges",
                            ".uno:CommentChangeTracking",
                            ".uno:ProtectTraceChangeMode", ".uno:CompareDocuments",
                            ".uno:MergeDocuments"}) {
      auto *button = findItem(QString("classic-reference-") + uno);
      QVERIFY(button && !button->isEnabled());
      auto *iface = QAccessible::queryAccessibleInterface(button);
      QVERIFY(iface && iface->state().disabled);
      QVERIFY(iface->text(QAccessible::Name).contains("not implemented"));
    }
    window->resize(1440, 900);
    capture("classic-track-changes-toolbar-open");
    configure(0, 1, true, false, "en");
    checkChangesIcons();
    capture("classic-track-changes-toolbar-dark-standard");

    // Return mirrors VCL ToolBox keyboard activation and closes the row.
    configure(0, 0, false, false, "en");
    window->resize(3000, 900);
    revealStandardToolbarButton(toggle, standard);
    toggle->forceActiveFocus();
    QTRY_VERIFY(toggle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    QTRY_VERIFY(!changes->isVisible() && changes->height() == 0);
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), closedHeight));

    // At phone width the same official toggle remains reachable from the
    // Standard ToolBox overflow; opening the fourth row must not depend on a
    // hidden delegate or a test-only property.
    chrome->forceActiveFocus();
    QTRY_VERIFY(chrome->hasActiveFocus());
    window->resize(390, 760);
    QQuickItem *standardOverflow = nullptr;
    QTRY_VERIFY((standardOverflow = findItem("classicStandardOverflow")) &&
                standardOverflow->isVisible());
    pressRenderedButton(standardOverflow);
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto overflowItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int toggleIndex = -1;
    for (int i = 0; i < overflowItems.size(); ++i)
      if (overflowItems[i].toMap().value("uno").toString() ==
          ".uno:TrackChangesBar") {
        toggleIndex = i;
        break;
      }
    QVERIFY(toggleIndex >= 0);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", toggleIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-.uno:TrackChangesBar");
    QVERIFY(entry->isEnabled() && !entry->property("checked").toBool());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && entryAccessible->state().checkable &&
            !entryAccessible->state().checked);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(chrome->property("trackChangesToolbarVisible").toBool());
    changes = findItem("classicTrackChangesToolbar");
    QQuickItem *changesOverflow = nullptr;
    QTRY_VERIFY(changes &&
                (changesOverflow = findItem("classicTrackChangesOverflow")) &&
                changesOverflow->isVisible());
    pressRenderedButton(changesOverflow);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    capture("classic-track-changes-toolbar-phone-overflow");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    // Keep subsequent production workflows independent of this shell state.
    chrome->forceActiveFocus();
    QTRY_VERIFY(chrome->hasActiveFocus());
    window->resize(3000, 900);
    toggle = findItem("classic-reference-.uno:TrackChangesBar");
    standard = findItem("classicStandardToolbar");
    QVERIFY(toggle && standard);
    revealStandardToolbarButton(toggle, standard);
    QTRY_VERIFY(toggle->isVisible() && toggle->isEnabled());
    pressRenderedButton(toggle);
    QTRY_VERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
  }
  void classicNavigatorCommentWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);

    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto emptySource =
        temporary.path() + "/Navigator empty comments 中文.odt";
    const auto multiSource =
        temporary.path() + "/Navigator multi comments 中文.odt";
    const auto readonlySource =
        temporary.path() + "/Navigator readonly comments 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("多页 validation.odt"), emptySource));
    QVERIFY(QFile::copy(fixtureDir.filePath("comment navigation.odt"),
                        multiSource));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly comment navigation.odt"),
                        readonlySource));
    const auto emptyOriginal = bytes(emptySource);
    const auto multiOriginal = bytes(multiSource);
    const auto readonlyOriginal = bytes(readonlySource);
    QVERIFY(!emptyOriginal.isEmpty() && !multiOriginal.isEmpty() &&
            !readonlyOriginal.isEmpty());

    QSignalSpy commentNavigated(
        session, &lm::DocumentSession::commentNavigationFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-navigator-comments-failure");
      if (auto *floating =
              window->findChild<QQuickWindow *>("classicFloatingNavigator"))
        floating->close();
      if (auto *drawer = window->findChild<QObject *>("inspectorDrawer"))
        QMetaObject::invokeMethod(drawer, "close");
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      session->close(true);
      QVERIFY(uiLanguage->setLocale("en"));
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    // 1. Empty document (0 comments): Comments category is disabled with 0 child rows.
    session->open(QUrl::fromLocalFile(emptySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->commentCatalogueGeneration() > 0);
    QCOMPARE(session->comments().size(), 0);
    QVERIFY(!session->commentNavigationAvailable());
    auto *railButton = findItem("classicSidebarRail-NavigatorDeck");
    QVERIFY(railButton && railButton->isEnabled());
    pressRenderedButton(railButton);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    QVERIFY(sidebar && sidebar->property("deck").toInt() == 3);
    QQuickItem *commentsCategory = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (commentsCategory = findItem("classicNavigatorCategory-comments")),
        3000);
    QVERIFY(!commentsCategory->isEnabled());
    auto *emptyAccessible =
        QAccessible::queryAccessibleInterface(commentsCategory);
    QVERIFY(emptyAccessible && emptyAccessible->state().disabled);
    QVERIFY(!findItem("classicNavigatorComment-0"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(bytes(emptySource), emptyOriginal);

    // 2. Multi-comment writable: F5 floating Navigator + docked Sidebar + Escape + LoadReadonly.
    session->close(true);
    window->setProperty("inspectorOpen", false);
    session->open(QUrl::fromLocalFile(multiSource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    auto *floating =
        window->findChild<QQuickWindow *>("classicFloatingNavigator");
    QVERIFY(floating);
    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    QTRY_VERIFY(!floating->grabWindow().isNull());
    auto *floatingTree = findItem("classicNavigatorContentTree", floating->contentItem());
    QQuickItem *floatingHeadings = nullptr;
    QQuickItem *floatingComments = nullptr;
    QVERIFY(floatingTree);
    QTRY_VERIFY_WITH_TIMEOUT(
        (floatingHeadings = findItem("classicNavigatorCategory-headings",
                                     floating->contentItem())),
        3000);
    QVERIFY(QMetaObject::invokeMethod(floatingTree, "positionViewAtIndex",
                                      Q_ARG(int, 13), Q_ARG(int, 2)));
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QTRY_VERIFY_WITH_TIMEOUT(
        (floatingComments = findItem("classicNavigatorCategory-comments",
                                     floating->contentItem())),
        3000);
    QVERIFY(!floatingHeadings->isEnabled() && floatingComments->isEnabled());
    QVERIFY(floatingComments->property("text").toString().contains("Comments (3)"));

    // Toggle collapse/expand on Comments category and inspect single-line entries.
    pressRenderedButton(floatingComments);
    QTRY_VERIFY(!findItem("classicNavigatorComment-0", floating->contentItem()));
    QVERIFY(QMetaObject::invokeMethod(floatingTree, "positionViewAtIndex",
                                      Q_ARG(int, 10), Q_ARG(int, 2)));
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QTRY_VERIFY_WITH_TIMEOUT(
        (floatingComments = findItem("classicNavigatorCategory-comments",
                                     floating->contentItem())),
        3000);
    pressRenderedButton(floatingComments);
    QVERIFY(QMetaObject::invokeMethod(floatingTree, "positionViewAtIndex",
                                      Q_ARG(int, 13), Q_ARG(int, 2)));
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QQuickItem *fComment0 = nullptr, *fComment1 = nullptr, *fComment2 = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (fComment0 = findItem("classicNavigatorComment-0",
                              floating->contentItem())) &&
            (fComment1 = findItem("classicNavigatorComment-1",
                                  floating->contentItem())) &&
            (fComment2 = findItem("classicNavigatorComment-2",
                                  floating->contentItem())),
        3000);
    QVERIFY(fComment0->isVisible() && fComment1->isVisible() &&
            fComment2->isVisible());
    const auto row1Text = fComment1->property("text").toString();
    QVERIFY(row1Text.startsWith(QString::fromUtf8("✓ LM 中文审阅者: ")));
    QVERIFY(!row1Text.contains('\n') && !row1Text.contains('\r'));
    QVERIFY(fComment1->height() <= 40.0);
    QVERIFY(fComment1->width() <= floating->width());
    auto *row1Accessible = QAccessible::queryAccessibleInterface(fComment1);
    QVERIFY(row1Accessible);
    QVERIFY(row1Accessible->text(QAccessible::Name)
                .startsWith(QString::fromUtf8("Go to comment by LM 中文审阅者: ")));

    // Double-click navigates to page 8, keeps floating Navigator open, moves focus to document.
    const auto c2Point = fComment2->mapToScene(
        QPointF(fComment2->width() / 2., fComment2->height() / 2.)).toPoint();
    QTest::mouseDClick(floating, Qt::LeftButton, {}, c2Point);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 1, 12000);
    QVERIFY2(commentNavigated.last()[4].toString().isEmpty(),
             qPrintable(commentNavigated.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()),
        3000);
    QCOMPARE(session->selectedCommentId(),
             session->comments().at(2).toMap().value("id").toString());
    QVERIFY(floating->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-navigator-comments-floating");
    capture("classic-navigator-comments-floating-window", true, floating);

    // Re-focus floating Navigator and test Escape dismissal restoring focus to document.
    floating->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    floatingTree->forceActiveFocus();
    QTRY_VERIFY(floatingTree->hasActiveFocus());
    QTest::keyClick(floating, Qt::Key_Escape);
    QTRY_VERIFY(!floating->isVisible());
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    QTRY_VERIFY(document->hasActiveFocus());

    // Docked Sidebar NavigatorDeck: Return and Space navigation + highlight + notice.
    pressRenderedButton(railButton);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QQuickItem *sComment0 = nullptr, *sComment1 = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (sComment0 = findItem("classicNavigatorComment-0")) &&
            (sComment1 = findItem("classicNavigatorComment-1")),
        3000);
    sComment0->forceActiveFocus();
    QTRY_VERIFY(sComment0->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 2, 12000);
    QVERIFY2(commentNavigated.last()[4].toString().isEmpty(),
             qPrintable(commentNavigated.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_VERIFY(sComment0->property("highlighted").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    auto *notice = findItem("classicNavigatorNotice");
    QVERIFY(notice && notice->isVisible());
    QVERIFY(notice->property("text").toString().contains("Reached comment"));

    sComment1->forceActiveFocus();
    QTRY_VERIFY(sComment1->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 3, 12000);
    QVERIFY2(commentNavigated.last()[4].toString().isEmpty(),
             qPrintable(commentNavigated.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 4);
    QTRY_VERIFY(sComment1->property("highlighted").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QCOMPARE(bytes(multiSource), multiOriginal);

    // 3. Live catalogue sync: insert -> delete -> Ctrl+Z Undo -> Redo.
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->commentInsertionAvailable(), 10000);
    QSignalSpy inserted(session,
                        &lm::DocumentSession::commentInsertionFinished);
    QVERIFY(session->insertComment(
        QStringLiteral("Live navigator sync comment"),
        QStringLiteral("LM Live"), session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 12000);
    QVERIFY2(inserted.last()[4].toBool(),
             qPrintable(inserted.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 4, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        findItem("classicNavigatorCategory-comments")
            ->property("text").toString().contains("(4)"),
        3000);
    QString liveId;
    int liveIndex = -1;
    const auto updatedComments = session->comments();
    for (int i = 0; i < updatedComments.size(); ++i) {
      const auto row = updatedComments.at(i).toMap();
      if (row.value("text").toString() ==
          QStringLiteral("Live navigator sync comment")) {
        liveId = row.value("id").toString();
        liveIndex = i;
        break;
      }
    }
    QVERIFY(!liveId.isEmpty() && liveIndex >= 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        findItem(QStringLiteral("classicNavigatorComment-%1").arg(liveIndex)),
        3000);

    QTRY_VERIFY_WITH_TIMEOUT(session->commentDeletionContextAvailable(), 10000);
    QSignalSpy deleted(session,
                       &lm::DocumentSession::commentDeletionFinished);
    QVERIFY(session->deleteComment(liveId, session->commentCatalogueGeneration(),
                                   session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(), 1, 12000);
    QVERIFY2(deleted.last()[3].toBool(),
             qPrintable(deleted.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(!findItem("classicNavigatorComment-3"));

    document->forceActiveFocus();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 4, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(findItem("classicNavigatorComment-3"), 3000);

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(!findItem("classicNavigatorComment-3"));

    // LoadReadonly multi-comment fixture via F5 keyboard navigation.
    session->close(true);
    QCOMPARE(bytes(multiSource), multiOriginal);
    window->setProperty("inspectorOpen", false);
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly());
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(), 3, 10000);
    QTRY_VERIFY(session->commentNavigationAvailable());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    QTRY_VERIFY(!floating->grabWindow().isNull());
    if (auto *roTree =
            findItem("classicNavigatorContentTree", floating->contentItem()))
      QMetaObject::invokeMethod(roTree, "positionViewAtIndex", Q_ARG(int, 13),
                                Q_ARG(int, 2));
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QQuickItem *roComment2 = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (roComment2 = findItem("classicNavigatorComment-2",
                               floating->contentItem())),
        3000);
    floating->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    roComment2->forceActiveFocus();
    QTRY_VERIFY(roComment2->hasActiveFocus());
    QTest::keyClick(floating, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 4, 12000);
    QVERIFY2(commentNavigated.last()[4].toString().isEmpty(),
             qPrintable(commentNavigated.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-navigator-comments-readonly");
    floating->close();
    QTRY_VERIFY(!floating->isVisible());
    QCOMPARE(bytes(readonlySource), readonlyOriginal);

    // 4. zh_CN locale + narrow 390x760 inspectorDrawer.
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(theme->property("languageCode").toString(), QString("zh_CN"));
    QTest::keyClick(window, Qt::Key_F5);
    QTRY_VERIFY(floating->isVisible());
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QCOMPARE(floating->title(), QString::fromUtf8("导航器"));
    if (auto *zhTree =
            findItem("classicNavigatorContentTree", floating->contentItem()))
      QMetaObject::invokeMethod(zhTree, "positionViewAtIndex", Q_ARG(int, 13),
                                Q_ARG(int, 2));
    QTRY_VERIFY(!floating->grabWindow().isNull());
    QQuickItem *zhCategory = nullptr;
    QQuickItem *zhComment1 = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (zhCategory = findItem("classicNavigatorCategory-comments",
                               floating->contentItem())) &&
            (zhComment1 = findItem("classicNavigatorComment-1",
                                   floating->contentItem())),
        3000);
    QTRY_VERIFY(zhCategory->property("text").toString().contains(
        QString::fromUtf8("批注 (3)")));
    auto *zhAccessible = QAccessible::queryAccessibleInterface(zhComment1);
    QVERIFY(zhAccessible);
    QTRY_VERIFY(zhAccessible->text(QAccessible::Name)
                    .contains(QString::fromUtf8("转到批注，作者：")));
    floating->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), floating);
    zhComment1->forceActiveFocus();
    QTest::keyClick(floating, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 5, 12000);
    auto *zhNotice =
        findItem("classicNavigatorNotice", floating->contentItem());
    QVERIFY(zhNotice && zhNotice->isVisible());
    QVERIFY(zhNotice->property("text").toString().contains(
        QString::fromUtf8("已到达批注")));
    capture("classic-navigator-comments-zh-cn");
    capture("classic-navigator-comments-zh-cn-window", true, floating);

    // Phone width 390x760: floatingNavigator unavailable; open NavigatorDeck in inspectorDrawer.
    window->resize(390, 760);
    QTRY_COMPARE(window->width(), 390);
    QTRY_COMPARE(window->height(), 760);
    QTRY_VERIFY(!floating->property("available").toBool());
    QTRY_VERIFY(!floating->isVisible());
    auto *drawer = window->findChild<QObject *>("inspectorDrawer");
    QVERIFY(drawer);
    QVERIFY(QMetaObject::invokeMethod(window, "openNarrowSidebarDeck",
                                      Q_ARG(QVariant, 3)));
    QTRY_VERIFY(drawer->property("opened").toBool());
    if (auto *narrowTree = findItem("classicNavigatorContentTree"))
      QMetaObject::invokeMethod(narrowTree, "positionViewAtIndex",
                                Q_ARG(int, 13), Q_ARG(int, 2));
    QQuickItem *narrowComment2 = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (narrowComment2 = findItem("classicNavigatorComment-2")) &&
            narrowComment2->isVisible(),
        3000);
    QVERIFY(narrowComment2->height() <= 40.0);
    const auto narrowScenePos = narrowComment2->mapToScene(QPointF(0, 0));
    QVERIFY(narrowScenePos.x() >= 0 &&
            narrowScenePos.x() + narrowComment2->width() <= 390.0);
    capture("classic-navigator-comments-narrow-390", true);
    window->requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), window);
    narrowComment2->forceActiveFocus();
    QTRY_VERIFY(narrowComment2->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(commentNavigated.size(), 6, 12000);
    QVERIFY2(commentNavigated.last()[4].toString().isEmpty(),
             qPrintable(commentNavigated.last()[4].toString()));
    QTRY_VERIFY(!drawer->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonlySource), readonlyOriginal);
  }
  void classicCommentWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicCommentWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI comment "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered),
        finished(session,&lm::DocumentSession::commentInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("comment-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("commentInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertComment");QVERIFY(action && action->uno==".uno:InsertAnnotation" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->commentInsertionAvailable());
    auto *button=findItem("tool-writer.insertComment");QVERIFY(button && button->isEnabled());
    QAccessibleInterface *accessible=nullptr;
    if(activation==0){
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Comment"));
      QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    }
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    capture("classic-comment-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else{
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);QQuickItem *entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){list->setProperty("currentIndex",i);QCoreApplication::processEvents();auto *candidate=list->property("currentItem").value<QQuickItem *>();if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertComment")entry=candidate;}
      QVERIFY(entry && entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("commentInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertComment"));
    auto *text=findItem("commentInsertionText"),*author=findItem("commentInsertionAuthor");QVERIFY(text && author);QTRY_VERIFY(text->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(text);QVERIFY(accessible && accessible->state().focused);QCOMPARE(accessible->text(QAccessible::Name),QString("Comment text"));
    auto *authorAccessible=QAccessible::queryAccessibleInterface(author);QVERIFY(authorAccessible);QCOMPARE(authorAccessible->text(QAccessible::Name),QString("Comment author"));
    const auto body=QStringLiteral("UI comment 中文 ")+mode;
    QGuiApplication::clipboard()->setText(body);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(text->property("text").toString(),body);
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(author->hasActiveFocus());
    const auto name=QStringLiteral("UI Author 中文");QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(author->property("text").toString(),name);
    capture("classic-comment-dialog-"+mode);const auto count=finished.size();const auto paintedBefore=session->paintedTiles();pressRenderedButton(findItem("commentInsertionAccept"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,12000);QVERIFY2(finished.last()[4].toBool(),qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles()>paintedBefore && session->pendingTileCount()==0,10000);
    capture("classic-comment-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);
    window->setProperty("inspectorOpen",false);QQuickItem *sidebar=nullptr;
    auto *commentsDeck=findItem("classicSidebarRail-CommentsDeck");
    QVERIFY(commentsDeck && commentsDeck->isVisible() && commentsDeck->isEnabled());
    pressRenderedButton(commentsDeck);
    QTRY_VERIFY((sidebar=findItem("classicSidebar")) && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(),4);
    const auto commentId=session->comments().first().toMap().value("id").toString();QVERIFY(!commentId.isEmpty());
    QQuickItem *commentButton=nullptr;QTRY_VERIFY((commentButton=findItem("classicComment-"+commentId)) && commentButton->isVisible() && commentButton->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(commentButton);QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).contains(name) && accessible->text(QAccessible::Name).contains(body));
    capture("classic-comment-list-"+mode);QSignalSpy navigated(session,&lm::DocumentSession::commentNavigationFinished);
    // Saving preserves the insertion in Writer's Undo history. Wait for the
    // native state callback before taking the navigation invariant baseline;
    // otherwise a late enabled callback can be mistaken for navigation work.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTRY_VERIFY(!commands->get("edit.redo")->enabled);
    const bool undoBefore=commands->get("edit.undo")->enabled,redoBefore=commands->get("edit.redo")->enabled;
    if(activation==0)pressRenderedButton(commentButton);
    else{commentButton->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());QCOMPARE(commands->get("edit.undo")->enabled,undoBefore);QCOMPARE(commands->get("edit.redo")->enabled,redoBefore);
    capture("classic-comment-navigated-"+mode);
    auto *deleteAction=commands->get("writer.deleteComment");QVERIFY(deleteAction && deleteAction->uno==".uno:DeleteComment" && !deleteAction->checkable && !deleteAction->requiresValue);
    QTRY_VERIFY(deleteAction->enabled && session->commentDeletionAvailable() && session->selectedCommentId()==commentId);
    QQuickItem *deleteButton=nullptr;QTRY_VERIFY((deleteButton=findItem("classicCommentDelete-"+commentId)) && deleteButton->isVisible() && deleteButton->isEnabled());
    auto *deleteAccessible=QAccessible::queryAccessibleInterface(deleteButton);QVERIFY(deleteAccessible && !deleteAccessible->state().disabled);
    QVERIFY(deleteAccessible->text(QAccessible::Name).contains(name) && deleteAccessible->text(QAccessible::Name).contains(body));
    QSignalSpy deleted(session,&lm::DocumentSession::commentDeletionFinished);const auto deleteTriggerCount=triggered.size();
    if(activation==0)pressRenderedButton(deleteButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));
      auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome && popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int commentsIndex=-1;
      const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:EditCommentsMenu"){commentsIndex=i;break;}
      QVERIFY(commentsIndex>=0);list->setProperty("currentIndex",commentsIndex);QQuickItem *commentsMenu=nullptr;
      QTRY_VERIFY((commentsMenu=list->property("currentItem").value<QQuickItem *>()) && commentsMenu->objectName()=="classic-menu-entry-.uno:EditCommentsMenu");
      QVERIFY(commentsMenu->isEnabled());list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Comment"));
      list=findItem("classicMenuEntries");QVERIFY(list);int deleteIndex=-1;
      const auto commentItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<commentItems.size();++i)if(commentItems[i].toMap().value("registryId").toString()=="writer.deleteComment"){deleteIndex=i;break;}
      QVERIFY(deleteIndex>=0);list->setProperty("currentIndex",deleteIndex);QQuickItem *deleteEntry=nullptr;
      QTRY_VERIFY((deleteEntry=list->property("currentItem").value<QQuickItem *>()) && deleteEntry->objectName()=="classic-menu-entry-writer.deleteComment");
      QVERIFY(deleteEntry && deleteEntry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(deleteEntry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Delete Comment"));
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(),1,12000);QVERIFY2(deleted.last()[3].toBool(),qPrintable(deleted.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),0,10000);QVERIFY(session->dirty() && !session->dirtyStateUnknown());QVERIFY(!deleteAction->enabled);
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(triggered.size(),deleteTriggerCount+(activation==1?1:0));
    if(activation==1)QCOMPARE(triggered.last()[0].toString(),QString("writer.deleteComment"));
    capture("classic-comment-deleted-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);QTRY_VERIFY(!session->dirty());
    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);const auto readonlyId=session->comments().first().toMap().value("id").toString();
      QTRY_VERIFY((commentButton=findItem("classicComment-"+readonlyId)) && commentButton->isVisible() && commentButton->isEnabled());
      navigated.clear();pressRenderedButton(commentButton);QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));QVERIFY(!session->dirty());
      QTRY_VERIFY((deleteButton=findItem("classicCommentDelete-"+readonlyId)) && deleteButton->isVisible() && !deleteButton->isEnabled());
      deleteAccessible=QAccessible::queryAccessibleInterface(deleteButton);QVERIFY(deleteAccessible && deleteAccessible->state().disabled);
      QVERIFY(!commands->get("writer.deleteComment")->enabled && !session->commentDeletionAvailable());
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QVERIFY(!commands->trigger("writer.insertComment"));QVERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-comment-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicTrackedChangesVisibilityWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI tracked visibility";
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy states(session, &lm::DocumentSession::commandState);
    QSignalSpy finished(
        session,
        &lm::DocumentSession::trackedChangesVisibilityFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("tracked-visibility-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto stateObserved = [&](const QString &uno, const QString &value) {
      for (const auto &row : states)
        if (row[0].toString() == uno && row[1].toString() == value)
          return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    session->command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges", "true"),
                             10000);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    session->paste("LM_UI_VISIBILITY_45A1");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    session->command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges", "false"),
                             10000);
    auto saves = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saves + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    const auto trackedBytes = bytes(target);
    QVERIFY(!trackedBytes.isEmpty());
    auto *action = commands->get("writer.showTrackedChanges");
    QVERIFY(action && action->checkable &&
            action->uno == ".uno:ShowTrackedChanges");
    QTRY_VERIFY(action->stateObserved && action->enabled &&
                session->trackedChangesVisibilityAvailable());

    // Expose the official changes.xml ToolBox through the real Standard
    // toolbar toggle, then dispatch the already-verified typed action from
    // that product surface rather than from a test helper.
    auto *chromeShell = findItem("classicChrome");
    auto *standardToolbar = findItem("classicStandardToolbar");
    auto *trackToolbarToggle =
        findItem("classic-reference-.uno:TrackChangesBar");
    QVERIFY(chromeShell && standardToolbar && trackToolbarToggle);
    QQuickItem *standardOverflow = nullptr;
    QTRY_VERIFY((standardOverflow = findItem("classicStandardOverflow")) &&
                standardOverflow->isVisible());
    pressRenderedButton(standardOverflow);
    auto *toolbarPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(toolbarPopup && toolbarPopup->property("visible").toBool());
    auto *toolbarList = findItem("classicMenuEntries");
    QVERIFY(toolbarList);
    const auto toolbarItems =
        scriptVariant(chromeShell->property("currentItems")).toList();
    int toolbarToggleIndex = -1;
    for (int i = 0; i < toolbarItems.size(); ++i)
      if (toolbarItems[i].toMap().value("uno").toString() ==
          ".uno:TrackChangesBar") {
        toolbarToggleIndex = i;
        break;
      }
    QVERIFY(toolbarToggleIndex >= 0);
    toolbarList->setProperty("currentIndex", toolbarToggleIndex);
    toolbarList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!toolbarPopup->property("visible").toBool());
    QTRY_VERIFY(chromeShell->property("trackChangesToolbarVisible").toBool());
    auto *visibilityButton = findItem("tool-writer.showTrackedChanges");
    QVERIFY(visibilityButton && visibilityButton->isVisible() &&
            visibilityButton->isEnabled());

    QQuickItem *entry = nullptr;
    QQuickItem *visibilityList = nullptr;
    auto openVisibilityEntry = [&](bool viewMenu) {
      pressRenderedButton(findItem(viewMenu ? "classic-menu-2"
                                            : "classic-menu-1"));
      auto *chrome = findItem("classicChrome");
      auto *popup =
          window->findChild<QObject *>("classicReferenceMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   viewMenu ? QString("View") : QString("Edit"));
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      int actionIndex = -1;
      const auto menuItems =
          scriptVariant(chrome->property("currentItems")).toList();
      if (viewMenu) {
        for (int i = 0; i < menuItems.size(); ++i)
          if (menuItems[i].toMap().value("uno").toString() ==
              ".uno:ViewTrackChanges") {
            actionIndex = i;
            const auto item = menuItems[i].toMap();
            QCOMPARE(item.value("registryId").toString(),
                     QString("writer.showTrackedChanges"));
            QCOMPARE(item.value("label").toString(),
                     QString("Show Tracked Changes"));
            QVERIFY(item.value("referenceLabel").toBool());
            break;
          }
      } else {
        int changesIndex = -1;
        for (int i = 0; i < menuItems.size(); ++i)
          if (menuItems[i].toMap().value("uno").toString() ==
              ".uno:ChangesMenu") {
            changesIndex = i;
            break;
          }
        QVERIFY(changesIndex >= 0);
        list->setProperty("currentIndex", changesIndex);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(chrome->property("menuTitle").toString(),
                     QString("Track Changes"));
        list = findItem("classicMenuEntries");
        const auto changeItems =
            scriptVariant(chrome->property("currentItems")).toList();
        for (int i = 0; i < changeItems.size(); ++i)
          if (changeItems[i].toMap().value("registryId").toString() ==
              "writer.showTrackedChanges") {
            actionIndex = i;
            break;
          }
      }
      QVERIFY(actionIndex >= 0);
      list->setProperty("currentIndex", actionIndex);
      visibilityList = list;
      entry = nullptr;
      QTRY_VERIFY((entry = list->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-writer.showTrackedChanges");
      if (viewMenu) {
        QCOMPARE(entry->property("displayLabel").toString(),
                 QString("Show Tracked Changes"));
        auto *viewAccessible = QAccessible::queryAccessibleInterface(entry);
        QVERIFY(viewAccessible);
        QCOMPARE(viewAccessible->text(QAccessible::Name),
                 QString("Show Tracked Changes"));
      }
    };

    const bool initial = session->trackedChangesVisible();
    QCOMPARE(visibilityButton->property("checked").toBool(), initial);
    auto *accessible = QAccessible::queryAccessibleInterface(visibilityButton);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->state().checked, initial);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Show Track Changes"));
    const auto triggerCount = triggered.size();
    const auto finishCount = finished.size();
    visibilityButton->forceActiveFocus();
    QTRY_VERIFY(visibilityButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finishCount + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->trackedChangesVisible(), !initial);
    QTRY_VERIFY(visibilityButton->hasActiveFocus());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.showTrackedChanges"));
    capture("classic-tracked-changes-visibility-toggled");

    openVisibilityEntry(true);
    QCOMPARE(entry->property("checked").toBool(), !initial);
    capture("classic-view-tracked-changes-menu");
    const auto mouseFinish = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinish + 1, 12000);
    QTRY_COMPARE(session->trackedChangesVisible(), initial);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-tracked-changes-visibility-restored");
    QVERIFY(!session->dirty());

    // The original Edit > Track Changes entry remains connected to the same
    // typed action.  Toggle it once, then use the official View alias by
    // keyboard to restore the initial visual state.
    openVisibilityEntry(false);
    QCOMPARE(entry->property("checked").toBool(), initial);
    const auto editFinish = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), editFinish + 1, 12000);
    QTRY_COMPARE(session->trackedChangesVisible(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-edit-tracked-changes-visibility-toggled");

    openVisibilityEntry(true);
    QCOMPARE(entry->property("checked").toBool(), !initial);
    const auto keyboardFinish = finished.size();
    visibilityList->forceActiveFocus();
    QTRY_VERIFY(visibilityList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), keyboardFinish + 1, 12000);
    QTRY_COMPARE(session->trackedChangesVisible(), initial);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-view-tracked-changes-visibility-keyboard");
    QVERIFY(!session->dirty());

    const auto readonly = prefix + " readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", target, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(action->enabled &&
                session->trackedChangesVisibilityAvailable());
    openVisibilityEntry(true);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    const auto readonlyFinish = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), readonlyFinish + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-tracked-changes-visibility-readonly");
    chromeShell->forceActiveFocus();
    window->resize(3000, 900);
    trackToolbarToggle =
        findItem("classic-reference-.uno:TrackChangesBar");
    standardToolbar = findItem("classicStandardToolbar");
    QVERIFY(trackToolbarToggle && standardToolbar);
    revealStandardToolbarButton(trackToolbarToggle, standardToolbar);
    QTRY_VERIFY(trackToolbarToggle->isVisible() &&
                trackToolbarToggle->isEnabled());
    pressRenderedButton(trackToolbarToggle);
    QTRY_VERIFY(!chromeShell->property("trackChangesToolbarVisible").toBool());
    QCOMPARE(bytes(source), sourceBytes);
    QCOMPARE(bytes(target), trackedBytes);
  }
  void classicRedlineWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("menuDecision");
    QTest::newRow("sidebar-accept-mouse") << true << false;
    QTest::newRow("classic-reject-keyboard") << false << true;
  }
  void classicRedlineWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,menuDecision);
    const auto mode=accept?QStringLiteral("accept"):QStringLiteral("reject");
    configure(0,menuDecision?1:0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),states(session,&lm::DocumentSession::commandState),
        navigated(session,&lm::DocumentSession::redlineNavigationFinished),
        decided(session,&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands,&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){
      for(const auto &row:states)if(row[0].toString()==uno && row[1].toString()==value)return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    session->paste("LM_UI_TRACKED_REVISION_91E2");QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QVERIFY(!session->dirty());const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());

    auto *previous=commands->get("writer.previousTrackedChange"),*next=commands->get("writer.nextTrackedChange"),
         *acceptAction=commands->get("writer.acceptTrackedChange"),*rejectAction=commands->get("writer.rejectTrackedChange");
    QVERIFY(previous && next && acceptAction && rejectAction);QTRY_VERIFY(previous->enabled && next->enabled);
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar")) && sidebar->isVisible());sidebar->setProperty("deck",5);
    const auto id=session->redlines().first().toMap().value("id").toString();QVERIFY(!id.isEmpty());
    QQuickItem *redline=nullptr;QTRY_VERIFY((redline=findItem("classicRedline-"+id)) && redline->isVisible() && redline->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(redline);QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).contains("tracked change",Qt::CaseInsensitive));
    capture("classic-redline-list-"+mode);
    if(menuDecision){redline->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(redline);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(session->selectedRedlineId(),id);QVERIFY(!session->dirty());
    QTRY_VERIFY(acceptAction->enabled && rejectAction->enabled && session->redlineDecisionAvailable());
    auto *acceptButton=findItem("classicRedlineAccept-"+id),*rejectButton=findItem("classicRedlineReject-"+id);
    QVERIFY(acceptButton && rejectButton && acceptButton->isEnabled() && rejectButton->isEnabled());
    for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface && !iface->state().disabled);QVERIFY(iface->text(QAccessible::Name).contains("tracked change",Qt::CaseInsensitive));}
    const auto triggerCount=triggered.size();
    if(!menuDecision)pressRenderedButton(accept?acceptButton:rejectButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome && popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;
      const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
      QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);QQuickItem *changesMenu=nullptr;
      QTRY_VERIFY((changesMenu=list->property("currentItem").value<QQuickItem *>()) && changesMenu->objectName()=="classic-menu-entry-.uno:ChangesMenu");
      QVERIFY(changesMenu->isEnabled());list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));
      list=findItem("classicMenuEntries");QVERIFY(list);const auto wanted=accept?QStringLiteral("writer.acceptTrackedChange"):QStringLiteral("writer.rejectTrackedChange");int actionIndex=-1;
      const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
      QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-"+wanted);
      QVERIFY(entry->isEnabled());auto *iface=QAccessible::queryAccessibleInterface(entry);QVERIFY(iface && !iface->state().disabled);
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),0,10000);QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(triggered.size(),triggerCount+(menuDecision?1:0));
    if(menuDecision)QCOMPARE(triggered.last()[0].toString(),accept?QString("writer.acceptTrackedChange"):QString("writer.rejectTrackedChange"));
    capture("classic-redline-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);QTRY_VERIFY(!session->dirty());
    QCOMPARE(session->selectedRedlineId(),QString());
    if(!menuDecision){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
      const auto readonlyId=session->redlines().first().toMap().value("id").toString();sidebar->setProperty("deck",5);
      QTRY_VERIFY((redline=findItem("classicRedline-"+readonlyId)) && redline->isVisible() && redline->isEnabled());pressRenderedButton(redline);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),2,12000);QVERIFY(navigated.last()[4].toString().isEmpty() && !session->dirty());
      QTRY_VERIFY((acceptButton=findItem("classicRedlineAccept-"+readonlyId)) && (rejectButton=findItem("classicRedlineReject-"+readonlyId)));
      QVERIFY(!acceptButton->isEnabled() && !rejectButton->isEnabled() && !acceptAction->enabled && !rejectAction->enabled);
      for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface && iface->state().disabled);}
      QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicRedlineToNextWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("mouseActivation");
    QTest::newRow("classic-accept-next-mouse") << true << true;
    QTest::newRow("classic-reject-next-keyboard") << false << false;
  }
  void classicRedlineToNextWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,mouseActivation);
    const auto mode=accept?QStringLiteral("accept-next"):QStringLiteral("reject-next");
    configure(0,mouseActivation?0:1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),states(session,&lm::DocumentSession::commandState),
        navigated(session,&lm::DocumentSession::redlineNavigationFinished),
        decided(session,&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands,&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-to-next-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){for(const auto &row:states)if(row[0].toString()==uno&&row[1].toString()==value)return true;return false;};
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);session->paste("LM_UI_NEXT_START_6C2A");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);session->paste("LM_UI_NEXT_END_D7B4");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());
    const auto firstId=session->redlines().first().toMap().value("id").toString();
    const auto nextId=session->redlines().last().toMap().value("id").toString();
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr,*row=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar"))&&sidebar->isVisible());sidebar->setProperty("deck",5);
    QTRY_VERIFY((row=findItem("classicRedline-"+firstId))&&row->isVisible()&&row->isEnabled());
    if(mouseActivation)pressRenderedButton(row);else{row->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_COMPARE(session->selectedRedlineId(),firstId);QTRY_VERIFY(session->redlineDecisionToNextAvailable());

    pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome&&popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
    auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
    for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
    QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");QVERIFY(list);
    const auto wanted=accept?QStringLiteral("writer.acceptTrackedChangeToNext"):QStringLiteral("writer.rejectTrackedChangeToNext");int actionIndex=-1;
    const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
    QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&!accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),accept?QString("Accept and Move to Next"):QString("Reject and Move to Next"));
    const auto triggerCount=triggered.size();if(mouseActivation)pressRenderedButton(entry);else{list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QCOMPARE(decided.last()[6].toString(),nextId);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QCOMPARE(session->selectedRedlineId(),nextId);QVERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),wanted);capture("classic-redline-to-next-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);QTRY_VERIFY(!session->dirty());
    if(mouseActivation){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);sidebar->setProperty("deck",5);
      const auto readonlyId=session->redlines().first().toMap().value("id").toString();QTRY_VERIFY((row=findItem("classicRedline-"+readonlyId))&&row->isEnabled());pressRenderedButton(row);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),2,12000);QTRY_VERIFY(!session->redlineDecisionToNextAvailable());
      pressRenderedButton(findItem("classic-menu-1"));QTRY_VERIFY(popup->property("visible").toBool());list=findItem("classicMenuEntries");list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");list->setProperty("currentIndex",actionIndex);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&!entry->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-to-next-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicRedlineBulkWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("menuDecision");
    QTest::newRow("sidebar-accept-all-mouse") << true << false;
    QTest::newRow("classic-reject-all-keyboard") << false << true;
  }
  void classicRedlineBulkWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,menuDecision);
    const auto mode=accept?QStringLiteral("accept-all"):QStringLiteral("reject-all");
    configure(0,menuDecision?1:0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline bulk "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session,&lm::DocumentSession::saved),states(session,&lm::DocumentSession::commandState),
        decided(session,&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands,&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-bulk-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){
      for(const auto &row:states)if(row[0].toString()==uno && row[1].toString()==value)return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);session->paste("LM_UI_BULK_START_E21A");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);session->paste("LM_UI_BULK_END_7FC4");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    QVERIFY(!session->dirty());const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());

    auto *acceptAction=commands->get("writer.acceptAllTrackedChanges"),*rejectAction=commands->get("writer.rejectAllTrackedChanges");
    QVERIFY(acceptAction&&rejectAction);QTRY_VERIFY(acceptAction->enabled&&rejectAction->enabled&&session->redlineBulkDecisionAvailable());
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar"))&&sidebar->isVisible());sidebar->setProperty("deck",5);
    QQuickItem *acceptButton=nullptr,*rejectButton=nullptr;
    QTRY_VERIFY((acceptButton=findItem("classicRedlineAcceptAll"))&&acceptButton->isVisible()&&acceptButton->isEnabled());
    QTRY_VERIFY((rejectButton=findItem("classicRedlineRejectAll"))&&rejectButton->isVisible()&&rejectButton->isEnabled());
    for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface&&!iface->state().disabled);QVERIFY(iface->text(QAccessible::Name).contains("all tracked changes",Qt::CaseInsensitive));}
    capture("classic-redline-bulk-list-"+mode);const auto triggerCount=triggered.size();
    if(!menuDecision)pressRenderedButton(accept?acceptButton:rejectButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome&&popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
      QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");QVERIFY(list);
      const auto wanted=accept?QStringLiteral("writer.acceptAllTrackedChanges"):QStringLiteral("writer.rejectAllTrackedChanges");int actionIndex=-1;
      const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
      QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&entry->isEnabled());
      auto *iface=QAccessible::queryAccessibleInterface(entry);QVERIFY(iface&&!iface->state().disabled);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QVERIFY(decided.last()[2].toString().isEmpty());QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),0,10000);
    QVERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(),triggerCount+(menuDecision?1:0));if(menuDecision)QCOMPARE(triggered.last()[0].toString(),accept?QString("writer.acceptAllTrackedChanges"):QString("writer.rejectAllTrackedChanges"));
    QVERIFY(!acceptButton->isEnabled()&&!rejectButton->isEnabled());capture("classic-redline-bulk-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);QTRY_VERIFY(!session->dirty());
    if(!menuDecision){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);sidebar->setProperty("deck",5);
      QTRY_VERIFY((acceptButton=findItem("classicRedlineAcceptAll"))&&(rejectButton=findItem("classicRedlineRejectAll")));
      QVERIFY(!acceptButton->isEnabled()&&!rejectButton->isEnabled()&&!acceptAction->enabled&&!rejectAction->enabled&&!session->redlineBulkDecisionAvailable());
      for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface&&iface->state().disabled);}
      QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-bulk-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicReinstateTrackedChangeWorkflow_data() {
    QTest::addColumn<bool>("useContextMenu");
    QTest::addColumn<bool>("keyboard");
    QTest::addColumn<QString>("targetType");
    QTest::newRow("menu-mouse-insert") << false << false << QStringLiteral("Insert");
    QTest::newRow("menu-keyboard-delete") << false << true << QStringLiteral("Delete");
    QTest::newRow("context-mouse-delete") << true << false << QStringLiteral("Delete");
    QTest::newRow("context-keyboard-insert") << true << true << QStringLiteral("Insert");
  }
  void classicReinstateTrackedChangeWorkflow() {
    QFETCH(bool, useContextMenu);
    QFETCH(bool, keyboard);
    QFETCH(QString, targetType);
    const auto tag = QString::fromLatin1(QTest::currentDataTag());
    configure(0, keyboard ? 1 : 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = fixtureDir.filePath("tracked changes.odt");
    const auto readonlyFixture = fixtureDir.filePath("readonly tracked changes.odt");
    const auto prefix = temporary.path() + "/UI reinstate " + tag;
    const auto owned = prefix + " owned 中文.odt";
    const auto switchDoc = prefix + " switch 中文.odt";
    const auto readonly = prefix + " readonly 中文.odt";
    QVERIFY(QFile::copy(source, owned));
    QVERIFY(QFile::copy(source, switchDoc));
    QVERIFY(QFile::copy(readonlyFixture, readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto baselineBytes = bytes(owned);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!baselineBytes.isEmpty() && !readonlyBytes.isEmpty());

    QSignalSpy saved(session, &lm::DocumentSession::saved),
        navigated(session, &lm::DocumentSession::redlineNavigationFinished),
        reinstated(session, &lm::DocumentSession::redlineReinstateFinished),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("reinstate-failure-" + tag);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *reinstateAction = commands->get("writer.reinstateTrackedChange");
    QVERIFY(document && chrome && popup && reinstateAction);
    QCOMPARE(reinstateAction->uno, QString(".uno:ReinstateTrackedChange"));
    QCOMPARE(reinstateAction->label, QString("Reject but Track"));
    QVERIFY(!reinstateAction->checkable && !reinstateAction->requiresValue);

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
    const auto openTrackChangesSubmenu = [&](QQuickItem *&listOut, QQuickItem *&entryOut) {
      pressRenderedButton(findItem("classic-menu-1"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *editList = findItem("classicMenuEntries");
      QVERIFY(editList);
      int changesIndex = -1;
      const auto editItems = scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < editItems.size(); ++i) {
        if (editItems[i].toMap().value("uno").toString() == ".uno:ChangesMenu") {
          changesIndex = i;
          break;
        }
      }
      QVERIFY(changesIndex >= 0);
      editList->setProperty("currentIndex", changesIndex);
      QQuickItem *changesMenu = nullptr;
      QTRY_VERIFY((changesMenu = editList->property("currentItem").value<QQuickItem *>()) &&
                  changesMenu->objectName() == "classic-menu-entry-.uno:ChangesMenu");
      QVERIFY(changesMenu->isEnabled());
      editList->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Track Changes"));
      const auto changeItems = scriptVariant(chrome->property("currentItems")).toList();
      QVERIFY(changeItems.size() > 12);
      QCOMPARE(changeItems[12].toMap().value("uno").toString(),
               QString(".uno:ReinstateTrackedChange"));
      QCOMPARE(changeItems[12].toMap().value("registryId").toString(),
               QString("writer.reinstateTrackedChange"));
      listOut = findItem("classicMenuEntries");
      QVERIFY(listOut);
      listOut->setProperty("currentIndex", 12);
      QTRY_VERIFY((entryOut = listOut->property("currentItem").value<QQuickItem *>()) &&
                  entryOut->objectName() == "classic-menu-entry-writer.reinstateTrackedChange");
    };
    const auto openTextContextMenu = [&](bool viaKeyboard, QQuickItem *&listOut,
                                         int &reinstateIndexOut, QQuickItem *&entryOut) {
      document->forceActiveFocus();
      if (viaKeyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        QTRY_VERIFY(!document->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
        const auto caret = document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        const auto point = document->mapToScene(caret.center() - QPointF(8, 0)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, {}, point);
      }
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->simplifiedChinese()
                       ? QStringLiteral("文本上下文菜单")
                       : QStringLiteral("Text context menu"));
      const auto displayItems = scriptVariant(popup->property("displayItems")).toList();
      int rejectIndex = -1;
      reinstateIndexOut = -1;
      for (int i = 0; i < displayItems.size(); ++i) {
        const auto id = displayItems[i].toMap().value("registryId").toString();
        if (id == "writer.rejectTrackedChange")
          rejectIndex = i;
        else if (id == "writer.reinstateTrackedChange")
          reinstateIndexOut = i;
      }
      listOut = findItem("classicMenuEntries");
      QVERIFY(listOut);
      if (reinstateIndexOut >= 0) {
        QVERIFY(rejectIndex >= 0);
        QCOMPARE(reinstateIndexOut, rejectIndex + 1);
        listOut->setProperty("currentIndex", reinstateIndexOut);
        QTRY_VERIFY((entryOut = findItem("classic-menu-entry-writer.reinstateTrackedChange")) &&
                    entryOut->isVisible());
      } else {
        entryOut = findItem("classic-menu-entry-writer.reinstateTrackedChange");
      }
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown() &&
            session->selectedRedlineId().isEmpty());
    QVERIFY(!reinstateAction->enabled && !session->redlineReinstateAvailable());

    const auto formatEntry = findByType(QStringLiteral("Format"));
    const auto targetEntry = findByType(targetType);
    QVERIFY(!formatEntry.isEmpty() && !targetEntry.isEmpty());
    const auto formatId = formatEntry.value("id").toString();
    auto targetId = targetEntry.value("id").toString();

    if (!useContextMenu && !keyboard) {
      // 1. Unselected redline: Edit > Track Changes [12] is visible-disabled; textContext hides it.
      QQuickItem *list = nullptr;
      QQuickItem *entry = nullptr;
      openTrackChangesSubmenu(list, entry);
      QVERIFY(entry->isVisible() && !entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().checkable && accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Reject but Track"));
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());

      int ctxIdx = -1;
      openTextContextMenu(true, list, ctxIdx, entry);
      QCOMPARE(ctxIdx, -1);
      QVERIFY(!entry || !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!popup->property("visible").toBool() && document->hasActiveFocus());

      // 2. Format redline: Edit > Track Changes [12] stays disabled and textContext hides it.
      window->setProperty("inspectorOpen", true);
      QQuickItem *sidebar = nullptr;
      QTRY_VERIFY((sidebar = findItem("classicSidebar")) && sidebar->isVisible());
      sidebar->setProperty("deck", 5);
      QQuickItem *formatRow = nullptr;
      QTRY_VERIFY((formatRow = findItem("classicRedline-" + formatId)) &&
                  formatRow->isVisible() && formatRow->isEnabled());
      const auto navBefore = navigated.size();
      pressRenderedButton(formatRow);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
      QCOMPARE(session->selectedRedlineId(), formatId);
      QVERIFY(!reinstateAction->enabled && !session->redlineReinstateAvailable());

      openTrackChangesSubmenu(list, entry);
      QVERIFY(entry->isVisible() && !entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());

      openTextContextMenu(true, list, ctxIdx, entry);
      QCOMPARE(ctxIdx, -1);
      QVERIFY(!entry || !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!popup->property("visible").toBool());
      window->setProperty("inspectorOpen", false);

      // 3. afterMenuClose epoch guard: switching document before deferred close drops trigger.
      const auto navEpochCheck = navigated.size();
      QVERIFY(session->goToRedline(targetId, session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navEpochCheck + 1, 12000);
      QTRY_VERIFY(reinstateAction->enabled && session->redlineReinstateAvailable());
      openTrackChangesSubmenu(list, entry);
      QVERIFY(entry->isVisible() && entry->isEnabled());
      const auto epochBefore = session->documentEpoch();
      const auto triggersBefore = triggered.size();
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, entry->property("modelData"))));
      session->open(QUrl::fromLocalFile(switchDoc), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() != epochBefore, 20000);
      QCoreApplication::processEvents();
      QTest::qWait(50);
      QCOMPARE(triggered.size(), triggersBefore);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(owned), baselineBytes);

      session->open(QUrl::fromLocalFile(owned), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
      targetId = findByType(targetType).value("id").toString();
      QVERIFY(!targetId.isEmpty());
    }

    // Navigate to target redline (via Next Tracked Change on context rows or Manage Changes on menu rows).
    if (useContextMenu) {
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      for (int step = 0; step < 3 && session->selectedRedlineId() != targetId; ++step) {
        const auto navBefore = navigated.size();
        QVERIFY(commands->trigger("writer.nextTrackedChange"));
        QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
      }
      QCOMPARE(session->selectedRedlineId(), targetId);
    } else {
      window->setProperty("inspectorOpen", true);
      QQuickItem *sidebar = nullptr;
      QTRY_VERIFY((sidebar = findItem("classicSidebar")) && sidebar->isVisible());
      sidebar->setProperty("deck", 5);
      QQuickItem *row = nullptr;
      QTRY_VERIFY((row = findItem("classicRedline-" + targetId)) &&
                  row->isVisible() && row->isEnabled());
      const auto navBefore = navigated.size();
      if (keyboard) {
        row->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
      } else {
        pressRenderedButton(row);
      }
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
      QCOMPARE(session->selectedRedlineId(), targetId);
      window->setProperty("inspectorOpen", false);
    }
    QTRY_VERIFY(reinstateAction->enabled && session->redlineReinstateAvailable());

    QQuickItem *list = nullptr;
    QQuickItem *entry = nullptr;
    int entryIndex = 12;
    if (!useContextMenu) {
      openTrackChangesSubmenu(list, entry);
    } else {
      openTextContextMenu(keyboard, list, entryIndex, entry);
    }
    QVERIFY(entry && entry->isVisible() && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().checkable && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Reject but Track"));
    if (!useContextMenu && !keyboard)
      capture("classic-reinstate-menu-en");
    else if (useContextMenu && !keyboard)
      capture("classic-reinstate-context-menu");

    const auto reinstatedBefore = reinstated.size();
    const auto triggerBefore = triggered.size();
    if (keyboard) {
      list->setProperty("currentIndex", entryIndex);
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), reinstatedBefore + 1, 12000);
    QVERIFY2(reinstated.last()[3].toBool(), qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[2].toString(), targetId);
    QCOMPARE(triggered.size(), triggerBefore + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.reinstateTrackedChange"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(session->selectedRedlineId().isEmpty());

    const int expectedAfterCount = targetType == QStringLiteral("Insert") ? 3 : 4;
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount, 10000);
    if (targetType == QStringLiteral("Insert")) {
      QCOMPARE(findById(targetId).value("type").toString(), QString("Delete"));
    } else {
      QCOMPARE(findById(targetId).value("type").toString(), QString("Delete"));
      int insertCount = 0;
      for (const auto &r : session->redlines()) {
        if (r.toMap().value("type").toString() == "Insert")
          ++insertCount;
      }
      QCOMPARE(insertCount, 2);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0 &&
                                 document->property("visibleTileCount").toInt() > 0,
                             20000);
    if (!useContextMenu && !keyboard)
      capture("classic-reinstate-insert-applied");
    else if (!useContextMenu && keyboard)
      capture("classic-reinstate-menu-kb-delete");
    else if (useContextMenu && !keyboard)
      capture("classic-reinstate-delete-applied");
    else
      capture("classic-reinstate-context-kb-insert");

    // Ctrl+Z single-step undo & !dirty, Ctrl+Shift+Z redo, save + reopen + ODF oracle.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount, 10000);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    const auto savesBefore = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savesBefore + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                  targetType == QStringLiteral("Insert")
                      ? QStringLiteral("reinstate-insert")
                      : QStringLiteral("reinstate-delete"),
                  owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), expectedAfterCount, 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    if (!keyboard) {
      // zh_CN translation + narrow layout (800x760) + checkLabels().
      const auto navZh = navigated.size();
      const auto zhId = session->redlines().first().toMap().value("id").toString();
      QVERIFY(session->goToRedline(zhId, session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navZh + 1, 12000);
      QTRY_VERIFY(reinstateAction->enabled);

      configure(0, 0, false, false, "zh");
      window->resize(800, 760);
      QTest::qWait(20);
      if (!useContextMenu) {
        openTrackChangesSubmenu(list, entry);
        QVERIFY(entry->isVisible() && entry->isEnabled());
        accessible = QAccessible::queryAccessibleInterface(entry);
        QVERIFY(accessible);
        QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("拒绝但保留记录"));
        checkLabels(window->contentItem());
        capture("classic-reinstate-zh");
        QMetaObject::invokeMethod(popup, "close");
        QTRY_VERIFY(!popup->property("visible").toBool());
      } else {
        openTextContextMenu(true, list, entryIndex, entry);
        QVERIFY(entry && entry->isVisible() && entry->isEnabled());
        accessible = QAccessible::queryAccessibleInterface(entry);
        QVERIFY(accessible);
        QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("拒绝但保留记录"));
        checkLabels(window->contentItem());
        capture("classic-reinstate-context-zh");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
      }
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    }

    if (!useContextMenu && !keyboard) {
      // LoadReadonly disabled/hidden + byte invariance.
      session->open(QUrl::fromLocalFile(readonly), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
      const auto navRo = navigated.size();
      const auto roId = session->redlines().first().toMap().value("id").toString();
      QVERIFY(session->goToRedline(roId, session->redlineCatalogueGeneration(),
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navRo + 1, 12000);
      QVERIFY(!reinstateAction->enabled && !session->redlineReinstateAvailable());

      openTrackChangesSubmenu(list, entry);
      QVERIFY(entry->isVisible() && !entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      capture("classic-reinstate-readonly");
      const auto roTriggers = triggered.size();
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::qWait(40);
      QCOMPARE(triggered.size(), roTriggers);
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());

      int roCtxIdx = -1;
      openTextContextMenu(true, list, roCtxIdx, entry);
      QCOMPARE(roCtxIdx, -1);
      QVERIFY(!entry || !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!popup->property("visible").toBool());

      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
    }
    QVERIFY(warnings.isEmpty());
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
  app.setApplicationName("ClassicReviewUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicReviewUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicReviewUiTests.moc"
