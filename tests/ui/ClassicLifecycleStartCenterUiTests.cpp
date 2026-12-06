// Classic UI document lifecycle, Start Center, recent documents & paste workflows.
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
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QSettings>

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicLifecycleStartCenterUiTests : public QObject {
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
  void classicFileStartupFocusWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = qEnvironmentVariable("LM_TEST_DOCUMENT");
    const auto first = temporary.path() + "/Explicit startup first.odt";
    const auto second = temporary.path() + "/Explicit startup second.odt";
    QVERIFY(QFile::copy(source, first));
    QVERIFY(QFile::copy(source, second));
    auto *document = findItem("documentView");
    QQuickItem *fileMenu = nullptr;
    QVERIFY(document);
    QTRY_VERIFY((fileMenu = findItem("classic-menu-0")) && fileMenu->isVisible());
    const auto cleanup = qScopeGuard([&] {
      window->setProperty("pendingDocumentFocusEpoch", -1.0);
      session->close(true);
    });

    // Match the explicit-file application entry: open first, then associate
    // the accepted epoch with the shell's one-shot document focus request.
    fileMenu->forceActiveFocus();
    QTRY_VERIFY(fileMenu->hasActiveFocus());
    session->open(QUrl::fromLocalFile(first));
    QVERIFY(window->setProperty("pendingDocumentFocusEpoch",
                                static_cast<double>(session->documentEpoch())));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(first));
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(window->property("pendingDocumentFocusEpoch").toDouble(), -1.0);
    QTest::keyClick(window, Qt::Key_X);
    QTRY_VERIFY(session->dirty());
    capture("classic-explicit-file-startup-focus");

    fileMenu = findItem("classic-menu-0");
    QVERIFY(fileMenu && fileMenu->isVisible());
    fileMenu->forceActiveFocus();
    QTRY_VERIFY(fileMenu->hasActiveFocus());
    QVERIFY(window->setProperty("pendingDocumentFocusEpoch",
                                static_cast<double>(session->documentEpoch())));
    session->open(QUrl::fromLocalFile(second), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QCOMPARE(window->property("pendingDocumentFocusEpoch").toDouble(), -1.0);
    QVERIFY(fileMenu->hasActiveFocus());
    QVERIFY(!document->hasActiveFocus() && !session->dirty());
  }
  void classicSaveFromChromeFocus_data() {
    QTest::addColumn<int>("toolbarSteps");
    QTest::newRow("status") << 0;
    QTest::newRow("standard") << 1;
    QTest::newRow("formatting") << 2;
    QTest::newRow("sidebar") << 3;
  }
  void classicSaveFromChromeFocus() {
    QFETCH(int, toolbarSteps);
    configure(0, 0, false, false, "en");
    window->resize(toolbarSteps ? 1280 : 800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto stem = temporary.path() + "/keyboard save " + QTest::currentDataTag();
    const auto source = stem + ".odt";
    const auto readOnly = stem + " readonly.odt";
    const auto fixture = qEnvironmentVariable("LM_TEST_DOCUMENT");
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, readOnly));
    QVERIFY(QFile::setPermissions(
        readOnly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    auto *popup = window->findChild<QObject *>("statusLanguagePopup");
    auto *document = findItem("documentView");
    auto *language = findItem("statusBarLanguage");
    QVERIFY(popup && document && language);
    const auto previousSidebar = window->property("inspectorOpen");
    const auto previousRail = window->property("classicSidebarVisible");
    window->setProperty("inspectorOpen", false);
    window->setProperty("classicSidebarVisible", true);
    auto closeOwned = qScopeGuard([&] {
      QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("inspectorOpen", previousSidebar);
      window->setProperty("classicSidebarVisible", previousRail);
      window->resize(1280, 800);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    const auto readonlyOriginal = bytes(readOnly);
    QVERIFY(!original.isEmpty() && original == readonlyOriginal);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->surroundingText().isEmpty());
    const auto originalParagraph = session->surroundingText();
    QTest::keyClick(window, Qt::Key_X);
    QTRY_COMPARE(session->surroundingText(), "x" + originalParagraph);
    QTRY_VERIFY(session->dirty() && commands->get("file.save")->enabled);
    if (toolbarSteps) {
      const auto *standard = findItem("classicStandardToolbar");
      const auto inStandard = [&] {
        const auto *focused = window->activeFocusItem();
        return standard && focused && standard->isAncestorOf(focused);
      };
      QTest::keyClick(window, Qt::Key_F6);
      QTRY_VERIFY(inStandard());
      if (toolbarSteps >= 2) {
        auto *style = findItem("fontSelectorEditor-writer.paragraphStyle");
        QTRY_VERIFY(style && style->isVisible() && style->isEnabled());
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(style->hasActiveFocus());
      }
      if (toolbarSteps == 3) {
        QTest::keyClick(window, Qt::Key_F6);
        auto *sidebarClose = findItem("classicSidebarClose");
        QTRY_VERIFY(sidebarClose && sidebarClose->hasActiveFocus());
      }
    } else {
      QTRY_VERIFY(language->isVisible() && language->isEnabled());
      pressRenderedButton(language);
      QTRY_VERIFY(popup->property("visible").toBool());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!popup->property("visible").toBool());
      QTRY_VERIFY(language->hasActiveFocus());
    }
    QVERIFY(!document->hasActiveFocus());
    auto *focusBeforeSave = window->activeFocusItem();
    QVERIFY(focusBeforeSave);

    QSignalSpy dispatch(commands, &lm::CommandRegistry::triggered);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QCOMPARE(bytes(source), original);
    if (toolbarSteps == 3) {
      auto *goTo = window->findChild<QObject *>("goToPageDialog");
      QVERIFY(goTo);
      QTRY_VERIFY(commands->get("edit.gotoPage")->enabled);
      QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
      QTRY_VERIFY(goTo->property("visible").toBool());
      const auto modalDispatchCount = dispatch.size();
      QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
      QCOMPARE(dispatch.size(), modalDispatchCount);
      QVERIFY(saved.isEmpty() && !session->savePending() && session->dirty());
      QCOMPARE(bytes(source), original);
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!goTo->property("visible").toBool());
      focusBeforeSave->forceActiveFocus();
      QTRY_VERIFY(focusBeforeSave->hasActiveFocus());
      dispatch.clear();  // The modal opening is an independent navigation command.
    }
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QCOMPARE(dispatch.size(), 1);
    QCOMPARE(dispatch.last()[0].toString(), QString("file.save"));
    if (toolbarSteps)
      QCOMPARE(window->activeFocusItem(), focusBeforeSave);
    else
      QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(bytes(source) != original);
    capture(QString("classic-%1-focus-keyboard-save").arg(QTest::currentDataTag()));

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(), "x" + originalParagraph);
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    if (toolbarSteps) {
      const auto *standard = findItem("classicStandardToolbar");
      QVERIFY(standard);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_F6);
      QTRY_VERIFY(window->activeFocusItem() &&
                  standard->isAncestorOf(window->activeFocusItem()));
    } else {
      auto *zoom = findItem("statusZoomValue");
      QVERIFY(zoom && zoom->isEnabled());
      zoom->forceActiveFocus();
      QTRY_VERIFY(zoom->hasActiveFocus());
    }
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QVERIFY(!session->savePending());
    QCOMPARE(saved.size(), 1);
    QCOMPARE(dispatch.size(), 1);
    QCOMPARE(bytes(readOnly), readonlyOriginal);
  }
  void classicNewWriterWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/New document source 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *toolbar = findItem("classicStandardToolbar");
    auto *newButton = findItem("classic-reference-.uno:AddDirect");
    QVERIFY(document && toolbar && newButton && newButton->isEnabled());
    revealStandardToolbarButton(newButton, toolbar);
    auto *accessible = QAccessible::queryAccessibleInterface(newButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("New"));
    newButton->forceActiveFocus();
    QTRY_VERIFY(newButton->hasActiveFocus());

    const auto cleanup = qScopeGuard([&] {
      if (auto *picker = window->property("saveAsDialog").value<QObject *>())
        QMetaObject::invokeMethod(picker, "close");
      if (auto *dialog =
              window->findChild<QObject *>("unsavedDocumentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed())
        capture("classic-new-writer-failure");
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      if (session->ready()) {
        session->close(true);
        QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
      }
    });

    auto epoch = session->documentEpoch();
    pressRenderedButton(newButton); // Official Standard toolbar mouse path.
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->documentUrl(), QUrl());
    QCOMPARE(session->title(), QString("Untitled 1"));
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-new-writer-untitled");

    // The official Standard toolbar split menu must route its supported
    // Writer row through the same typed application-owned New workflow. Other
    // LibreOffice module rows remain visible reference entries, not fake
    // capabilities.
    epoch = session->documentEpoch();
    auto *newDropDown = findItem("classic-dropdown-.uno:AddDirect");
    QVERIFY(newDropDown && newDropDown->isVisible() &&
            newDropDown->isEnabled());
    newDropDown->forceActiveFocus();
    QTRY_VERIFY(newDropDown->hasActiveFocus());
    pressRenderedButton(newDropDown);
    auto *newMenu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(newMenu);
    QTRY_VERIFY(newMenu->property("visible").toBool());
    auto *writerEntry = findItem("classic-menu-entry-private:factory/swriter");
    QVERIFY(writerEntry && writerEntry->isVisible() &&
            writerEntry->isEnabled());
    pressRenderedButton(writerEntry);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->documentUrl(), QUrl());
    QCOMPARE(session->title(), QString("Untitled 1"));
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-new-split-writer-untitled");

    QGuiApplication::clipboard()->setText(QStringLiteral("Unsaved new 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(),
                 QStringLiteral("Unsaved new 中文"));
    QTRY_VERIFY(session->dirty());
    QSignalSpy protectedAction(session,
                               &lm::DocumentSession::protectedAction);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    epoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTRY_COMPARE(protectedAction.size(), 1);
    QCOMPARE(protectedAction.last()[0].toString(), QString("new"));
    QCOMPARE(session->documentEpoch(), epoch);
    auto *unsaved =
        window->findChild<QObject *>("unsavedDocumentDialog");
    QVERIFY(unsaved);
    QTRY_VERIFY(unsaved->property("visible").toBool());

    pressRenderedButton(findItem("protectionSave"));
    QTRY_VERIFY(window->property("waitingForSave").toBool());
    QPointer<QObject> picker;
    QTRY_VERIFY((picker =
                     window->property("saveAsDialog").value<QObject *>()) &&
                picker->property("visible").toBool());
    QQuickItem *filename = nullptr;
    QTRY_VERIFY((filename = visibleFileNameField()));
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QVERIFY(!window->property("waitingForSave").toBool());
    QVERIFY(window->property("protectionError")
                .toString()
                .contains("Save canceled"));
    QVERIFY(unsaved->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(session->dirty() && saved.isEmpty());
    capture("classic-new-save-canceled");

    pressRenderedButton(findItem("protectionDiscard"));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QVERIFY(!session->dirty());
    QCOMPARE(session->documentUrl(), QUrl());
    QTRY_VERIFY(document->hasActiveFocus());

    // The unchanged official File > New row must also work with keyboard
    // activation and restore focus to the new document.
    epoch = session->documentEpoch();
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(menu && entries);
    QTRY_VERIFY(menu->property("visible").toBool());
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->title(), QString("Untitled 1"));
    QCOMPARE(session->documentUrl(), QUrl());
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicCloseWriterWorkflow_data() {
    QTest::addColumn<bool>("windowMenu");
    QTest::newRow("file") << false;
    QTest::newRow("window") << true;
  }
  void classicCloseWriterWorkflow() {
    QFETCH(bool, windowMenu);
    configure(0, 0, false, false, "en");
    window->resize(760, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    session->close(true);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QVERIFY(!session->ready());

    auto *document = findItem("documentView");
    const QString closeUno = windowMenu ? ".uno:CloseWin" : ".uno:CloseDoc";
    const QString closeLabel = windowMenu ? "Close Window" : "Close";
    const QString capturePrefix = windowMenu ? "classic-window-close" : "classic-close";
    QObject *popup = nullptr;
    QQuickItem *entries = nullptr;
    QVERIFY(document);
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto closeEntry = [&](QQuickItem *&entry) {
      entry = nullptr;
      QQuickItem *closeMenu = nullptr;
      QTRY_VERIFY((closeMenu = findItem(windowMenu ? "classic-menu-9" : "classic-menu-0")) &&
                  closeMenu->isVisible() && closeMenu->isEnabled());
      pressRenderedButton(closeMenu);
      QTRY_VERIFY((popup =
                       window->findChild<QObject *>("classicReferenceMenu")) &&
                  (entries = findItem("classicMenuEntries")));
      QTRY_VERIFY(popup->property("opened").toBool());
      const auto items = scriptVariant(
          findItem("classicChrome")->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == closeUno)
          index = i;
      QVERIFY(index >= 0);
      entries->setProperty("currentIndex", index);
      QQuickItem *selectedRow = nullptr;
      QTRY_VERIFY((selectedRow = entries->property("currentItem").value<QQuickItem *>()) &&
                  selectedRow->objectName() == "classic-menu-entry-" + closeUno);
      entry = selectedRow;
    };
    const auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (auto *dialog = window->findChild<QObject *>("unsavedDocumentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed()) capture(capturePrefix + "-writer-failure");
      window->setProperty("designMode", false);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      if (session->ready()) {
        session->close(true);
        QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
      }
    });

    // Exercise the disabled Writer row in the explicit Classic fixture.
    // In production an empty session shows the separate Start Center menubar.
    window->setProperty("designScenario", 8);
    window->setProperty("designMode", true);
    QQuickItem *entry = nullptr;
    closeEntry(entry);
    QVERIFY(entry);
    QVERIFY(!entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), closeLabel);
    capture(capturePrefix + "-disabled");

    // Exit is application-owned: it remains enabled with no live document,
    // while preserving the official Writer row, label and order.
    if (windowMenu) {
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!popup->property("visible").toBool());
      pressRenderedButton(findItem("classic-menu-0"));
      QTRY_VERIFY(popup->property("opened").toBool());
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
    }
    const auto fileItems = scriptVariant(
        findItem("classicChrome")->property("currentItems")).toList();
    int exitIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i)
      if (fileItems[i].toMap().value("uno").toString() == ".uno:Quit")
        exitIndex = i;
    QVERIFY(exitIndex >= 0);
    QVERIFY(entries->window());
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(entries->window(), Qt::Key_End);
    QTRY_COMPARE(entries->property("currentIndex").toInt(), exitIndex);
    QQuickItem *exitEntry = nullptr;
    QTRY_VERIFY((exitEntry =
                     entries->property("currentItem").value<QQuickItem *>()) &&
                exitEntry->objectName() == "classic-menu-entry-.uno:Quit" &&
                exitEntry->isEnabled());
    auto *exitAccessible = QAccessible::queryAccessibleInterface(exitEntry);
    QVERIFY(exitAccessible && !exitAccessible->state().disabled);
    QCOMPARE(exitAccessible->text(QAccessible::Name), QString("Exit"));
    const auto exitY = exitEntry->mapToItem(entries, QPointF()).y();
    QVERIFY(exitY >= -0.5 && exitY + exitEntry->height() <= entries->height() + 0.5);
    if (!windowMenu)
      capture("classic-exit-enabled");
    QTest::keyClick(entries->window(), Qt::Key_Home);
    QTRY_COMPARE(entries->property("currentIndex").toInt(), 0);
    QTest::keyClick(entries->window(), Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    window->setProperty("designMode", false);
    const auto source = temporary.path() + "/" + capturePrefix + " source 中文.odt";
    window->resize(1440, 900);
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->readOnly() && !session->dirty());
    auto *undo = commands->get("edit.undo");
    auto *redo = commands->get("edit.redo");
    QVERIFY(undo && redo);
    QTRY_VERIFY(!undo->enabled && !redo->enabled);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QStringLiteral("Close flow 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText().startsWith(
        QStringLiteral("Close flow 中文")));
    QTRY_VERIFY(session->dirty() && undo->enabled);

    QSignalSpy protectedAction(session,
                               &lm::DocumentSession::protectedAction);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto dirtyEpoch = session->documentEpoch();
    closeEntry(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), closeLabel);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(protectedAction.size(), 1);
    QCOMPARE(protectedAction.last()[0].toString(), QString("close"));
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && undo->enabled);
    auto *unsaved = window->findChild<QObject *>("unsavedDocumentDialog");
    QVERIFY(unsaved);
    QTRY_VERIFY(unsaved->property("visible").toBool());
    capture(capturePrefix + "-protection");

    pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!unsaved->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && undo->enabled);
    QCOMPARE(bytes(source), original);

    pressRenderedButton(findItem("classic-menu-0"));
    QTRY_VERIFY(popup->property("opened").toBool());
    entries = findItem("classicMenuEntries");
    QVERIFY(entries && entries->window());
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(entries->window(), Qt::Key_End);
    QTRY_COMPARE(entries->property("currentIndex").toInt(), exitIndex);
    QTest::keyClick(entries->window(), Qt::Key_Return);
    QTRY_VERIFY(unsaved->property("opened").toBool());
    QCOMPARE(window->property("pendingAction").toString(), QString("quit"));
    pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!unsaved->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->dirty() && undo->enabled);
    QCOMPARE(bytes(source), original);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    closeEntry(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE(protectedAction.size(), 2);
    QTRY_VERIFY(unsaved->property("visible").toBool());
    pressRenderedButton(findItem("protectionSave"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QVERIFY(window->isVisible());
    QVERIFY(!session->dirty());
    QVERIFY(session->documentEpoch() != dirtyEpoch);
    QVERIFY(bytes(source) != original);

    // Reopen proves Save-before-Close persisted the edit and that closing did
    // not inject an Undo/Redo operation into the replacement document.
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->dirty());
    QTRY_VERIFY(!undo->enabled && !redo->enabled);
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    QVERIFY(selection.last()[0].toString().contains("Close flow 中文"));
    session->close(true);
    QTRY_VERIFY(!session->ready());

    // Read-only Writer documents remain closable without mutation or dirty
    // history, then return to the distinct Start Center File menu.
    const auto readOnly = temporary.path() + "/" + capturePrefix + " readonly 中文.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly mixed script.odt");
    QVERIFY(QFile::copy(fixture, readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    QVERIFY(!readOnlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!session->dirty());
    closeEntry(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QTRY_VERIFY(findItem("classic-menu-9") && !findItem("classic-menu-9")->isVisible());
    pressRenderedButton(findItem("classic-menu-0"));
    QTRY_VERIFY(popup->property("opened").toBool());
    for (const auto &item : scriptVariant(findItem("classicChrome")->property("currentItems")).toList())
      QVERIFY(item.toMap().value("uno").toString() != closeUno);
    capture(capturePrefix + "-returned-start-center");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
  }
  void classicNarrowStartCenterWorkflow_data() {
    QTest::addColumn<QSize>("viewport");
    QTest::newRow("desktop-800") << QSize(800, 770);
    QTest::newRow("desktop-731") << QSize(731, 510);
    QTest::newRow("compact-390") << QSize(390, 600);
  }
  void classicNarrowStartCenterWorkflow() {
    QFETCH(QSize, viewport);
    const QString capturePrefix =
        QStringLiteral("classic-start-center-%1").arg(viewport.width());
    configure(0, 0, false, false, "en");
    window->resize(viewport);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    QVERIFY(recentDocuments->clear());
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        QStringLiteral("/Narrow start %1 readonly.odt").arg(viewport.width());
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly style update.odt"), source));
    QFile file(source);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto original = file.readAll();
    file.close();
    auto *picker = window->findChild<QObject *>("openDocumentDialog");
    auto *document = findItem("documentView");
    auto *standard = findItem("classicStandardToolbar");
    QVERIFY(picker && document && standard);
    const auto cleanup = qScopeGuard([&] {
      if (picker->property("visible").toBool())
        QMetaObject::invokeMethod(picker, "close");
      recentDocuments->clear();
      window->setProperty("developmentToolsVisible", true);
      window->resize(1280, 800);
      window->requestActivate();
      if (session->ready()) {
        session->close(true);
        QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
      }
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTRY_VERIFY(standard->isVisible() && document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QQuickItem *open = nullptr;
    QQuickItem *create = nullptr;
    QQuickItem *recent = nullptr;
    QTRY_VERIFY((open = findItem("startWriterOpenFile")) &&
                (create = findItem("startWriterNewDocument")) &&
                (recent = findItem("startWriterRecentList")));
    QTRY_VERIFY(open->isVisible() && open->hasActiveFocus());
    QVERIFY(create->isVisible() && recent->isVisible() && !standard->isVisible());
    QVERIFY(!findItem("emptyDocumentMessage")->isVisible());
    auto *openAccessible = QAccessible::queryAccessibleInterface(open);
    auto *createAccessible = QAccessible::queryAccessibleInterface(create);
    auto *recentAccessible = QAccessible::queryAccessibleInterface(recent);
    QVERIFY(openAccessible && createAccessible && recentAccessible);
    QCOMPARE(openAccessible->text(QAccessible::Name), QString("Open File"));
    QCOMPARE(createAccessible->text(QAccessible::Name), QString("Writer Document"));
    QCOMPARE(recentAccessible->text(QAccessible::Name), QString("Recent Documents"));
    QTRY_COMPARE(recent->property("count").toInt(), 1);
    const auto verifyLaunchers = [&](const QString &mode) {
      for (auto *button : {open, create}) {
        auto *icon = button->findChild<QQuickItem *>("startWriterLauncherIcon");
        QVERIFY(icon && icon->isVisible());
        const auto filename = button == open ? "start-open-file.png" : "start-new-writer.png";
        QTRY_VERIFY(icon->property("source").toUrl().path().endsWith("/" + mode + "/" + filename));
        QTRY_COMPARE(icon->property("sourceSize").toSize(), QSize(32, 32));
        QCOMPARE(icon->size(), QSizeF(32, 32));
        QVERIFY(icon->mapToItem(button, QPointF()).x() < button->width() / 2.0);
        QVERIFY(!button->property("labelClipped").toBool());
      }
      const auto recentBounds = recent->mapRectToScene(recent->boundingRect());
      const auto createBounds = create->mapRectToScene(create->boundingRect());
      QVERIFY(!recentBounds.isEmpty());
      QVERIFY(QRectF(QPointF(), QSizeF(window->size())).contains(recentBounds));
      if (viewport.width() < 560)
        QVERIFY(createBounds.bottom() < recentBounds.top());
      else
        QVERIFY(createBounds.right() < recentBounds.left());
    };
    verifyLaunchers("light");
    configure(0, 2, true, false, "zh");
    QVERIFY(!window->grabWindow().isNull());
    verifyLaunchers("dark");
    QVERIFY(open->hasActiveFocus());
    capture(capturePrefix + "-launchers-dark-touch");
    configure(0, 0, false, false, "en");
    capture(capturePrefix + "-readonly-closed");

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(picker->property("visible").toBool());
    QWindow *pickerWindow = nullptr;
    QTRY_VERIFY((pickerWindow = QGuiApplication::focusWindow()));
    QTest::keyClick(pickerWindow, Qt::Key_Escape);
    QTRY_VERIFY(!picker->property("visible").toBool() && recent->isVisible());
    // The offscreen QPA does not pick a replacement active window when a
    // separate file chooser surface closes.
    window->requestActivate();
    QTRY_VERIFY(window->isActive());
    recent->forceActiveFocus();
    QTRY_VERIFY(recent->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(document->hasActiveFocus() && standard->isVisible() &&
                !recent->isVisible());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(source));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(create->isVisible() && open->hasActiveFocus());
    pressRenderedButton(create);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->readOnly(), 20000);
    QTRY_VERIFY(document->hasActiveFocus() && standard->isVisible() &&
                !open->isVisible());
    QCOMPARE(session->title(), QString("Untitled 1"));
    QVERIFY(!session->dirty() && session->documentUrl().isEmpty());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
    capture(capturePrefix + "-new-writer");

    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(), lm::DocumentSession::Ready,
                              5000);
    QTRY_VERIFY(!session->ready() && open->isVisible() && open->hasActiveFocus());
    QVERIFY(recentDocuments->clear());
    QTRY_COMPARE(recent->property("count").toInt(), 0);
    QVERIFY(!window->grabWindow().isNull());
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    auto *incubation = engine->incubationController();
    QVERIFY(incubation);
    QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
  }
  void classicStartCenterDropWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(731, 510);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    QVERIFY(recentDocuments->clear());
    const QTemporaryDir dropFiles(temporary.filePath("start-center-drop-XXXXXX"));
    QVERIFY(dropFiles.isValid());
    auto *picker = window->findChild<QObject *>("openDocumentDialog");
    QVERIFY(picker);
    const auto cleanup = qScopeGuard([&] {
      if (picker->property("visible").toBool())
        QMetaObject::invokeMethod(picker, "close");
      window->requestActivate();
      session->close(true);
      recentDocuments->clear();
      window->resize(1280, 800);
    });

    session->createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QQuickItem *history = nullptr;
    QQuickItem *hint = nullptr;
    QTRY_VERIFY((history = findItem("startWriterRecentList")) && history->isVisible() &&
                (hint = findItem("startWriterEmptyHistoryHint")) && hint->isVisible());
    QVERIFY(hint->property("text").toString().contains("Drop an ODT or DOCX"));
    QVERIFY(!window->grabWindow().isNull());

    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly style update.odt");
    const QString documentPath = dropFiles.filePath(QStringLiteral("Dragged 文档.ODT"));
    QVERIFY(QFile::copy(fixture, documentPath));
    const auto url = QUrl::fromLocalFile(documentPath);
    const QString directoryPath = dropFiles.filePath("folder.odt");
    QVERIFY(QDir().mkdir(directoryPath));
    auto dropPoint = [&] {
      return history->mapToScene(history->boundingRect().center()).toPoint();
    };
    auto deliver = [&](const QList<QUrl> &urls, Qt::DropActions actions) {
      const auto point = dropPoint();
      QMimeData mime;
      mime.setUrls(urls);
      QDragEnterEvent enter(point, actions, &mime, Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(window, &enter);
      if (!enter.isAccepted()) {
        QDragLeaveEvent leave;
        QCoreApplication::sendEvent(window, &leave);
        return Qt::IgnoreAction;
      }
      QDropEvent event(point, actions, &mime, Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(window, &event);
      return event.isAccepted() ? event.dropAction() : Qt::IgnoreAction;
    };

    const auto epoch = session->documentEpoch();
    QVERIFY(QMetaObject::invokeMethod(picker, "open"));
    QTRY_VERIFY(picker->property("visible").toBool());
    QCOMPARE(deliver({url}, Qt::CopyAction), Qt::IgnoreAction);
    QVERIFY(QMetaObject::invokeMethod(picker, "close"));
    QTRY_VERIFY(!picker->property("visible").toBool());
    // Offscreen QPA does not reactivate the main window after the picker closes.
    window->requestActivate();
    QTRY_VERIFY(window->isActive());
    QCOMPARE(deliver({}, Qt::CopyAction), Qt::IgnoreAction);
    QCOMPARE(deliver({url, url}, Qt::CopyAction), Qt::IgnoreAction);
    QCOMPARE(deliver({QUrl("file://example.invalid/bogus.odt")}, Qt::CopyAction),
             Qt::IgnoreAction);
    QCOMPARE(deliver({QUrl::fromLocalFile(directoryPath)}, Qt::CopyAction),
             Qt::IgnoreAction);
    QCOMPARE(deliver({QUrl::fromLocalFile(dropFiles.filePath("missing.docx"))},
                    Qt::CopyAction), Qt::IgnoreAction);
    QCOMPARE(deliver({url}, Qt::MoveAction), Qt::IgnoreAction);
    const auto disappearingPath = dropFiles.filePath("Removed during drag.odt");
    QVERIFY(QFile::copy(fixture, disappearingPath));
    QMimeData disappearingMime;
    disappearingMime.setUrls({QUrl::fromLocalFile(disappearingPath)});
    const auto point = dropPoint();
    QDragEnterEvent disappearingEnter(point, Qt::CopyAction, &disappearingMime,
                                    Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window, &disappearingEnter);
    QVERIFY(disappearingEnter.isAccepted());
    QVERIFY(QFile::remove(disappearingPath));
    QDropEvent disappeared(point, Qt::CopyAction, &disappearingMime,
                           Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window, &disappeared);
    QVERIFY(!disappeared.isAccepted());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(recentDocuments->count(), 0);

    capture("classic-start-center-drop-empty");
    const QString damagedName = "Truncated sample.odt";
    QFile original(fixture), damaged(dropFiles.filePath(damagedName));
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    QVERIFY(originalBytes.startsWith("PK") && originalBytes.size() > 109);
    QVERIFY(damaged.open(QIODevice::WriteOnly));
    QCOMPARE(damaged.write(originalBytes.left(109)), 109);
    damaged.close();
    QCOMPARE(deliver({QUrl::fromLocalFile(damaged.fileName())}, Qt::CopyAction),
             Qt::CopyAction);
    QTRY_VERIFY_WITH_TIMEOUT(!session->error().isEmpty(), 45000);
    QVERIFY(!session->ready() && !session->dirty() && !session->recoveryRequired());
    auto *openFile = findItem("startWriterOpenFile");
    auto *notice = findItem("documentErrorNotice");
    QVERIFY(openFile && notice);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool() &&
                openFile->isVisible() && openFile->hasActiveFocus());
    QCOMPARE(notice->property("text").toString(),
             QStringLiteral("Could not open “Truncated sample.odt”. Choose another file."));
    QCOMPARE(recentDocuments->count(), 0);
    capture("classic-start-center-drop-failure");

    QCOMPARE(deliver({url}, Qt::CopyAction | Qt::MoveAction), Qt::CopyAction);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QCOMPARE(session->documentUrl(), url);
    auto *view = findItem("documentView");
    QVERIFY(view);
    QTRY_VERIFY(view->hasActiveFocus());
    QCOMPARE(recentDocuments->count(), 1);
    QVERIFY(!session->dirty());
    QVERIFY(!window->property("writerStartPanelVisible").toBool());
    QVERIFY(session->error().isEmpty());
    QFile dropped(documentPath);
    QVERIFY(dropped.open(QIODevice::ReadOnly));
    QCOMPARE(dropped.readAll(), originalBytes);
    QVERIFY(damaged.open(QIODevice::ReadOnly));
    QCOMPARE(damaged.readAll(), originalBytes.left(109));
    capture("classic-start-center-drop-writer");
  }
  void classicInterfaceLanguageOptionsWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    auto *dialog = window->findChild<QObject *>("classicOptionsDialog");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(dialog && menu);
    const auto originalOrganization = QCoreApplication::organizationName();
    QCoreApplication::setOrganizationName("LibreOfficeModern");
    const QString preferenceKey = "interface/locale";
    QSettings settings;
    const auto originalPreference = settings.value(preferenceKey);
    const auto cleanup = qScopeGuard([&] {
      if (dialog->property("visible").toBool())
        QMetaObject::invokeMethod(dialog, "reject");
      if (menu->property("visible").toBool())
        QMetaObject::invokeMethod(menu, "close");
      if (originalPreference.isValid())
        settings.setValue(preferenceKey, originalPreference);
      else
        settings.remove(preferenceKey);
      settings.sync();
      QCoreApplication::setOrganizationName(originalOrganization);
      uiLanguage->setLocale("en");
      session->close(true);
      window->resize(1280, 800);
    });

    session->createWriter(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    auto openOptions = [&](const char *toolsName) {
      auto *tools = findItem(toolsName);
      QVERIFY(tools && tools->isVisible());
      pressRenderedButton(tools);
      QTRY_VERIFY(menu->property("opened").toBool());
      QTest::keyClick(window, Qt::Key_End);
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = findItem("classic-menu-entry-.uno:OptionsTreeDialog")) &&
                  entry->isVisible() && entry->isEnabled());
      pressRenderedButton(entry);
    };
    openOptions("classic-menu-1");
    QTRY_VERIFY(dialog->property("opened").toBool());
    auto *picker = findItem("classicInterfaceLanguage");
    QVERIFY(picker);
    QTRY_VERIFY(picker->hasActiveFocus());
    const auto *accessible = QAccessible::queryAccessibleInterface(picker);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("User interface:"));
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(dialog->property("draftLocale").toString(), QString("zh_CN"));
    auto *cancel = findItem("classicInterfaceLanguageCancel");
    QVERIFY(cancel);
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(uiLanguage->locale(), QString("en"));
    QCOMPARE(settings.value(preferenceKey), originalPreference);

    QTest::keyClick(window, Qt::Key_F12, Qt::AltModifier);
    QTRY_VERIFY(dialog->property("opened").toBool() && picker->hasActiveFocus());
    auto *filePicker = window->findChild<QObject *>("openDocumentDialog");
    QVERIFY(filePicker);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QVERIFY(!filePicker->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(dialog->property("draftLocale").toString(), QString("zh_CN"));
    auto *apply = findItem("classicInterfaceLanguageApply");
    QVERIFY(apply);
    pressRenderedButton(apply);
    QTRY_VERIFY(uiLanguage->simplifiedChinese() && dialog->property("opened").toBool());
    QTRY_COMPARE(accessible->text(QAccessible::Name), QString("用户界面:"));
    QCOMPARE(settings.value(preferenceKey).toString(), QString("zh_CN"));
    QVERIFY(!session->ready() && !session->dirty());
    capture("classic-options-language-zh");
    window->resize(390, 600);
    QTRY_VERIFY(picker->isVisible() && dialog->property("width").toInt() <= window->width());
    const auto pickerBounds = picker->mapRectToScene(picker->boundingRect());
    QVERIFY(QRectF(QPointF(), QSizeF(window->size())).contains(pickerBounds));
    capture("classic-options-language-zh-compact");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());

    window->resize(800, 770);
    session->createWriter();
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *view = findItem("documentView");
    QVERIFY(view);
    view->forceActiveFocus();
    const auto epoch = session->documentEpoch();
    const auto writerLanguage = session->languageStatus();
    openOptions("classic-menu-8");
    QTRY_VERIFY(dialog->property("opened").toBool() && picker->hasActiveFocus());
    QTRY_COMPARE(picker->property("currentText").toString(), QString("zh_CN"));
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_COMPARE(dialog->property("draftLocale").toString(), QString("en"));
    auto *accept = findItem("classicInterfaceLanguageAccept");
    QVERIFY(accept);
    pressRenderedButton(accept);
    QTRY_VERIFY(!dialog->property("visible").toBool() && view->hasActiveFocus());
    QCOMPARE(settings.value(preferenceKey).toString(), QString("en"));
    QCOMPARE(uiLanguage->locale(), QString("en"));
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->languageStatus(), writerLanguage);
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
  }
  void classicStartModuleMenuWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto cleanup = qScopeGuard([&] {
      window->resize(1280, 800);
      if (session->ready()) {
        session->close(true);
        QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
      }
    });
    auto *chrome = findItem("classicChrome");
    auto *document = findItem("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && document && popup);
    session->createWriter();
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(findItem("classic-menu-10"));
    QTRY_COMPARE(window->title(), QString("Untitled 1 — LibreOffice Modern Writer"));
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QQuickItem *startOpen = nullptr;
    QTRY_VERIFY((startOpen = findItem("startWriterOpenFile")) &&
                startOpen->isVisible() && startOpen->hasActiveFocus());
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern"));
    const QStringList names {"File", "Tools", "Help"};
    for (int index = 0; index < names.size(); ++index) {
      auto *item = findItem(QString("classic-menu-%1").arg(index));
      QVERIFY(item && item->isVisible());
      auto *accessible = QAccessible::queryAccessibleInterface(item);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), names[index]);
    }
    QVERIFY(findItem("classic-menu-3") && !findItem("classic-menu-3")->isVisible());
    capture("classic-start-module-menubar");

    auto *file = findItem("classic-menu-0");
    pressRenderedButton(file);
    QTRY_VERIFY(popup->property("opened").toBool());
    auto *newDocument = findItem("classic-menu-entry-.uno:AddDirect");
    QVERIFY(newDocument && newDocument->isEnabled());
    QVERIFY(!findItem("classic-menu-entry-.uno:CloseDoc"));
    pressRenderedButton(newDocument);
    QQuickItem *textDocument = nullptr;
    QTRY_VERIFY((textDocument = findItem("classic-menu-entry-private:factory/swriter")) &&
                textDocument->isVisible() && textDocument->isEnabled());
    auto *spreadsheet = findItem("classic-menu-entry-private:factory/scalc");
    QVERIFY(spreadsheet && spreadsheet->isVisible() && !spreadsheet->isEnabled());
    auto *textAccessible = QAccessible::queryAccessibleInterface(textDocument);
    QVERIFY(textAccessible && !textAccessible->state().disabled);
    QCOMPARE(textAccessible->text(QAccessible::Name), QString("Text Document"));
    capture("classic-start-module-new-menu");
    pressRenderedButton(textDocument);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentUrl().isEmpty(), 20000);
    QTRY_VERIFY(!startOpen->isVisible() && document->hasActiveFocus());
    QTRY_VERIFY(findItem("classic-menu-10"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);

    pressRenderedButton(findItem("classic-menu-0"));
    QTRY_VERIFY(popup->property("opened").toBool());
    session->close();
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(startOpen->isVisible() && startOpen->hasActiveFocus());
    QVERIFY(findItem("classic-menu-3") && !findItem("classic-menu-3")->isVisible());
    // The production shell has completed Close. Render the returned Start
    // Center before destroying the QML engine, with no second Close in flight.
    QVERIFY(!window->grabWindow().isNull());
    QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0);
  }
  void classicReadOnlyWindowTitleWorkflow_data() {
    QTest::addColumn<bool>("chinese");
    QTest::newRow("english") << false;
    QTest::newRow("chinese") << true;
  }
  void classicReadOnlyWindowTitleWorkflow() {
    QFETCH(bool, chinese);
    configure(0, 0, false, false, chinese ? "zh" : "en");
    window->resize(800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto priorStatusBar = window->property("classicStatusBarVisible");
    const auto cleanup = qScopeGuard([&] {
      session->close(true);
      QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(), lm::DocumentSession::Ready,
                                5000);
      window->setProperty("classicStatusBarVisible", priorStatusBar);
      QVERIFY(uiLanguage->setLocale("en"));
      window->resize(1280, 800);
      QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
      QVERIFY(!window->grabWindow().isNull());
      QCoreApplication::sendPostedEvents();
      QCoreApplication::processEvents();
      auto *incubation = engine->incubationController();
      QVERIFY(incubation);
      QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
    });
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        QStringLiteral("/Read-only title %1.odt")
            .arg(QString::fromLatin1(QTest::currentDataTag()));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly style update.odt"), source));
    QFile file(source);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto original = file.readAll();
    file.close();
    QVERIFY(!original.isEmpty());

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    const auto title = (chinese ? QStringLiteral("%1（只读）— LibreOffice Modern Writer")
                                : QStringLiteral("%1 (read-only) — LibreOffice Modern Writer"))
                           .arg(QFileInfo(source).fileName());
    QTRY_COMPARE(window->title(), title);
    QVERIFY(window->setProperty("classicStatusBarVisible", false));
    QCOMPARE(window->title(), title);
    capture("classic-readonly-window-title");

    session->createWriter();
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->readOnly() &&
                                 session->documentUrl().isEmpty(), 20000);
    QTRY_COMPARE(window->title(), QStringLiteral("Untitled 1 — LibreOffice Modern Writer"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
    capture("classic-editable-window-title");
    session->close();
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(), lm::DocumentSession::Ready,
                              5000);
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern"));
  }
  void classicStartCenterRemoveRecentWorkflow() {
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Cannot set activeFocusOnTab to false")));
    configure(0, 0, false, false, "en");
    window->resize(800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto cleanup = qScopeGuard([&] {
      recentDocuments->clear();
      QVERIFY(uiLanguage->setLocale("en"));
      window->resize(1280, 800);
    });
    QVERIFY(recentDocuments->clear());
    const auto fixture = qEnvironmentVariable("LM_TEST_DOCUMENT");
    const auto retained = temporary.path() + "/Keep.odt";
    const auto dismissed = temporary.path() + "/Dismissed recent.odt";
    QVERIFY(QFile::copy(fixture, retained));
    QVERIFY(QFile::copy(fixture, dismissed));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(fixture);
    QVERIFY(!original.isEmpty());
    session->close(true);
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(), lm::DocumentSession::Ready,
                              5000);
    const auto epoch = session->documentEpoch();
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(retained)));
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(dismissed)));
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QQuickItem *open = nullptr;
    QQuickItem *list = nullptr;
    QTRY_VERIFY((open = findItem("startWriterOpenFile")) &&
                (list = findItem("startWriterRecentList")));
    open->forceActiveFocus();
    QTRY_COMPARE(list->property("count").toInt(), 2);
    auto *firstCard = findItem("startWriterRecentCard-0");
    auto *secondCard = findItem("startWriterRecentCard-1");
    auto *icon = findItem("startWriterRecentIcon-0");
    auto *name = findItem("startWriterRecentName-0");
    auto *shortNameIcon = findItem("startWriterRecentIcon-1");
    QVERIFY(firstCard && secondCard && icon && name && shortNameIcon);
    QTRY_COMPARE(icon->property("status").toInt(), 1); // Image.Ready
    QCOMPARE(icon->property("source").toUrl().fileName(), QString("start-writer128.png"));
    QCOMPARE(name->property("text").toString(), QFileInfo(dismissed).fileName());
    QTRY_VERIFY(!name->property("truncated").toBool());
    QCOMPARE(icon->height(), shortNameIcon->height());
    QCOMPARE(firstCard->mapToScene(QPointF()).y(), secondCard->mapToScene(QPointF()).y());
    QVERIFY(firstCard->mapToScene(QPointF(firstCard->width(), 0)).x() <=
            secondCard->mapToScene(QPointF()).x());
    QQuickItem *remove = nullptr;
    QTRY_VERIFY((remove = findItem("startWriterRecentRemove-0")));
    auto *row = remove->parentItem();
    QVERIFY(row && row->isVisible());
    QTest::mouseMove(window, row->mapToScene(QPointF(10, row->height() / 2)).toPoint());
    QTRY_VERIFY(remove->isVisible());
    auto *accessible = QAccessible::queryAccessibleInterface(remove);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Remove Dismissed recent.odt from Recent Documents"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QStringLiteral("从最近的文档中移除 Dismissed recent.odt"));
    QVERIFY(uiLanguage->setLocale("en"));
    capture("classic-start-recent-remove-hover");
    pressRenderedButton(remove);
    QTRY_COMPARE(list->property("count").toInt(), 1);
    QTRY_VERIFY(list->hasActiveFocus());
    QCOMPARE(recentDocuments->entries().front().toMap().value("url").toUrl(),
             QUrl::fromLocalFile(retained));
    QVERIFY(!session->ready() && !session->dirty());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(bytes(dismissed), original);
    capture("classic-start-recent-remove-one");

    QTest::keyClick(window, Qt::Key_Delete);
    QTRY_COMPARE(list->property("count").toInt(), 0);
    QTRY_VERIFY(open->hasActiveFocus());
    QVERIFY(!list->activeFocusOnTab());
    QCOMPARE(bytes(retained), original);
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(!window->grabWindow().isNull());
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    auto *incubation = engine->incubationController();
    QVERIFY(incubation);
    QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
  }
  void classicStartCenterRecentActionsWorkflow() {
    configure(0, 0, false, false, "zh");
    window->resize(800, 770);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto cleanup = qScopeGuard([&] {
      recentDocuments->clear();
      QVERIFY(uiLanguage->setLocale("en"));
      window->resize(1280, 800);
    });
    QVERIFY(recentDocuments->clear());
    const auto fixture = qEnvironmentVariable("LM_TEST_DOCUMENT");
    const auto kept = temporary.filePath("Kept recent.odt");
    const auto missing = temporary.filePath("Unavailable recent.odt");
    QVERIFY(QFile::copy(fixture, kept));
    QVERIFY(QFile::copy(fixture, missing));
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(kept)));
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(missing)));
    QVERIFY(QFile::remove(missing));
    session->createWriter();
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->close();
    QTRY_VERIFY(window->property("writerStartPanelVisible").toBool());
    QQuickItem *button = nullptr;
    QObject *menu = nullptr;
    QTRY_VERIFY((button = findItem("startWriterRecentActions")) && button->isVisible());
    QTRY_VERIFY((menu = window->findChild<QObject *>("startWriterRecentActionsMenu")));
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("操作"));
    const auto epoch = session->documentEpoch();
    auto *fileMenu = window->findChild<QObject *>("classicReferenceMenu");
    auto *recentList = findItem("startWriterRecentList");
    QVERIFY(fileMenu && recentList);
    QTest::keyClick(window, Qt::Key_F10);
    QVERIFY(!fileMenu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_F, Qt::AltModifier);
    QTRY_VERIFY(fileMenu->property("opened").toBool());
    QTRY_COMPARE(findItem("classicChrome")->property("menuTitle").toString(),
                 QStringLiteral("文件"));
    QVERIFY(findItem("classic-menu-entry-.uno:AddDirect"));
    capture("classic-start-center-alt-file");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!fileMenu->property("visible").toBool() && recentList->hasActiveFocus());

    pressRenderedButton(button);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_F, Qt::AltModifier);
    QVERIFY(menu->property("opened").toBool() && !fileMenu->property("visible").toBool());
    QQuickItem *clearMissing = nullptr;
    QTRY_VERIFY((clearMissing = findItem("startWriterClearUnavailable")) &&
                clearMissing->isVisible() && clearMissing->isEnabled());
    QCOMPARE(clearMissing->property("text").toString(), QStringLiteral("清除无法访问的文件"));
    capture("classic-start-center-recent-actions");
    pressRenderedButton(clearMissing);
    QTRY_COMPARE(recentDocuments->count(), 1);
    QTRY_VERIFY(!menu->property("visible").toBool() && button->hasActiveFocus());
    QCOMPARE(recentDocuments->entries().front().toMap().value("url").toUrl(),
             QUrl::fromLocalFile(kept));

    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(menu->property("opened").toBool());
    auto *clearAll = findItem("startWriterClearRecentDocuments");
    QVERIFY(clearAll && clearAll->isVisible() && clearAll->isEnabled());
    clearAll->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(recentDocuments->count(), 0);
    QTRY_VERIFY(!menu->property("visible").toBool() && button->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_F, Qt::AltModifier);
    QTRY_VERIFY(fileMenu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!fileMenu->property("visible").toBool() &&
                findItem("startWriterOpenFile")->hasActiveFocus());
    QVERIFY(!session->ready() && !session->dirty());
    QCOMPARE(session->documentEpoch(), epoch);
    QFile document(kept), original(fixture);
    QVERIFY(document.open(QIODevice::ReadOnly) && original.open(QIODevice::ReadOnly));
    QCOMPARE(document.readAll(), original.readAll());
  }
  void classicPasteUnformattedWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source =
        temporary.path() + "/Paste unformatted UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (QTest::currentTestFailed())
        capture("classic-paste-unformatted-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("edit.pasteUnformatted");
    QVERIFY(document && chrome && popup && action);

    const QString plain = QStringLiteral("Plain UI clipboard 中文");
    auto *rich = new QMimeData;
    rich->setText(plain);
    rich->setHtml("<p><b>Plain UI clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(rich);
    QTRY_VERIFY(action->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());

    const auto openPasteSpecial = [&](QQuickItem *&entry, bool toolbarPath) {
      if (toolbarPath) {
        auto *bar = findItem("classicStandardToolbar");
        auto *dropDown = findItem("classic-dropdown-.uno:Paste");
        QVERIFY(bar && dropDown && dropDown->isEnabled());
        revealStandardToolbarButton(dropDown, bar);
        pressRenderedButton(dropDown);
      } else if (auto *editMenu = findItem("classic-menu-1");
                 editMenu && editMenu->isVisible()) {
        pressRenderedButton(editMenu);
      } else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *editEntry = nullptr;
        QTRY_VERIFY((editEntry =
                         findItem("classic-menu-entry-.uno:EditMenu")) &&
                    editEntry->isVisible());
        pressRenderedButton(editEntry);
      }
      QTRY_VERIFY(popup->property("visible").toBool());
      if (!toolbarPath) {
        QQuickItem *submenu = nullptr;
        QTRY_VERIFY((submenu = findItem(
                         "classic-menu-entry-.uno:PasteSpecialMenu")) &&
                    submenu->isVisible());
        pressRenderedButton(submenu);
      }
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-edit.pasteUnformatted")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openPasteSpecial(entry, true);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Paste Unformatted Text"));
    capture("classic-paste-unformatted-menu");
    pressRenderedButton(entry); // Original Edit menu mouse path.
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty() &&
                !session->dirtyStateUnknown());
    capture("classic-paste-unformatted-applied");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    openPasteSpecial(entry, false);
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(entries);
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTRY_COMPARE(entries->property("currentItem").value<QQuickItem *>(), entry);
    QTest::keyClick(window, Qt::Key_Return); // Same row keyboard path.
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());

    const auto readonly =
        temporary.path() + "/Paste unformatted UI readonly 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!action->enabled);
    configure(1, 2, true, true, "zh");
    window->resize(390, 760);
    openPasteSpecial(entry, false);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString::fromUtf8("粘贴为无格式文本"));
    checkLabels(window->contentItem());
    capture("classic-paste-unformatted-readonly-zh");
  }
  void classicPasteSpecialWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const bool developmentToolsVisible =
        window->property("developmentToolsVisible").toBool();
    window->setProperty("developmentToolsVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Paste Special UI source.odt";
    const auto replacement =
        temporary.path() + "/Paste Special replacement document.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        replacement));
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (auto *dialog =
              window->property("pasteSpecialDialog").value<QObject *>();
          dialog && dialog->property("visible").toBool())
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed())
        capture("classic-paste-special-failure");
      session->close(true);
      window->setProperty("developmentToolsVisible", developmentToolsVisible);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *special = commands->get("edit.pasteSpecial");
    QVERIFY(document && popup && special);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);

    const QString text = QStringLiteral("Paste Special choice 中文");
    auto setRichClipboard = [&] {
      auto *rich = new QMimeData;
      rich->setText(text);
      rich->setHtml("<p><b>Paste Special choice 中文</b></p>");
      QGuiApplication::clipboard()->setMimeData(rich);
      QTRY_VERIFY(special->enabled);
      QCOMPARE(commands->pasteSpecialFormats(),
               (QStringList{"html", "plain"}));
    };
    setRichClipboard();
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());

    // The official accelerator opens the real modal; opening it must not
    // modify the document or history.
    const auto initialEpoch = session->documentEpoch();
    const bool initialDirty = session->dirty();
    QTRY_VERIFY(session->undoRedoHistoryKnown());
    const auto initialUndo = session->undoHistory();
    const auto initialRedo = session->redoHistory();
    QTest::keyClick(window, Qt::Key_V,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    auto *dialog = window->property("pasteSpecialDialog").value<QObject *>();
    auto *list = findItem("pasteSpecialFormatList");
    auto *html = findItem("pasteSpecialFormat-html");
    auto *plain = findItem("pasteSpecialFormat-plain");
    auto *accept = findItem("pasteSpecialAccept");
    auto *cancel = findItem("pasteSpecialCancel");
    QVERIFY(dialog && list && html && plain && accept && cancel);
    QCOMPARE(list->property("count").toInt(), 2);
    QCOMPARE(list->property("currentIndex").toInt(), 0);
    QVERIFY(list->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), initialEpoch);
    QCOMPARE(session->dirty(), initialDirty);
    auto *accessible = QAccessible::queryAccessibleInterface(html);
    QVERIFY(accessible && accessible->state().selected);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("HyperText Markup Language (HTML)"));
    accessible = QAccessible::queryAccessibleInterface(plain);
    QVERIFY(accessible && !accessible->state().selected);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Unformatted text"));
    capture("classic-paste-special-html-choice");

    // Return belongs to the focused control. From the format list, two Tabs
    // reach Cancel, where Return must never run either paste command.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(cancel->hasActiveFocus());
    const auto dispatchesBeforeCancel = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), dispatchesBeforeCancel);
    QCOMPARE(session->documentEpoch(), initialEpoch);
    QCOMPARE(session->dirty(), initialDirty);
    QCOMPARE(session->undoHistory(), initialUndo);
    QCOMPARE(session->redoHistory(), initialRedo);
    QVERIFY(session->textSelectionValid());

    QTest::keyClick(window, Qt::Key_V,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(!triggered.isEmpty() &&
                triggered.last().at(0).toString() == "edit.paste");
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_End, Qt::ShiftModifier);
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_COMPARE(session->selectedText(), text);
    capture("classic-paste-special-html-applied");

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    setRichClipboard();
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());

    // The mouse path starts at the official Edit submenu and chooses the
    // bounded plain-text row through the real dialog buttons.
    auto *editMenu = findItem("classic-menu-1");
    QVERIFY(editMenu && editMenu->isVisible());
    pressRenderedButton(editMenu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *submenu = nullptr;
    QTRY_VERIFY((submenu = findItem(
                     "classic-menu-entry-.uno:PasteSpecialMenu")) &&
                submenu->isVisible());
    pressRenderedButton(submenu);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-edit.pasteSpecial")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    list = findItem("pasteSpecialFormatList");
    plain = findItem("pasteSpecialFormat-plain");
    accept = findItem("pasteSpecialAccept");
    QVERIFY(list && plain && accept);
    pressRenderedButton(plain);
    QTRY_COMPARE(list->property("currentIndex").toInt(), 1);
    pressRenderedButton(accept);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(!triggered.isEmpty() &&
                triggered.last().at(0).toString() ==
                    "edit.pasteUnformatted");
    QTRY_VERIFY(session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_End, Qt::ShiftModifier);
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_COMPARE(session->selectedText(), text);
    capture("classic-paste-special-plain-applied");

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    setRichClipboard();
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_V,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    session->open(QUrl::fromLocalFile(replacement), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QVERIFY(session->documentEpoch() != initialEpoch && !session->dirty());

    // One representative alternate combination proves the new shared dialog
    // is not tied to the Classic-light/English dimensions or catalogue.
    configure(1, 2, true, true, "zh");
    window->resize(800, 800);
    setRichClipboard();
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_V,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    dialog = window->property("pasteSpecialDialog").value<QObject *>();
    list = findItem("pasteSpecialFormatList");
    html = findItem("pasteSpecialFormat-html");
    plain = findItem("pasteSpecialFormat-plain");
    QVERIFY(dialog && list && html && plain);
    QCOMPARE(dialog->property("title").toString(),
             QString::fromUtf8("选择性粘贴"));
    QCOMPARE(list->property("count").toInt(), 2);
    QCOMPARE(QAccessible::queryAccessibleInterface(html)->text(
                 QAccessible::Name),
             QString::fromUtf8("超文本标记语言 (HTML)"));
    QCOMPARE(QAccessible::queryAccessibleInterface(plain)->text(
                 QAccessible::Name),
             QString::fromUtf8("无格式文本"));
    checkLabels(dialog->property("contentItem").value<QQuickItem *>());
    capture("classic-paste-special-zh-dark-touch");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);

    const auto readonly =
        temporary.path() + "/Paste Special UI readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!special->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_V,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTest::qWait(100);
    QVERIFY(!window->property("pasteSpecialOpen").toBool() &&
            !session->dirty());
  }
  void classicDocumentInsertionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto target = temporary.path() + "/Text from File target 中文.odt";
    const auto importedName = QStringLiteral("Imported document 中文.odt");
    const auto imported = temporary.path() + "/" + importedName;
    const auto rememberedFolder = temporary.path() + "/profile";
    const auto rememberedImported = rememberedFolder + "/" + importedName;
    QVERIFY(QDir().mkpath(rememberedFolder));
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        target));
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        imported));
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        rememberedImported));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(target);
    QVERIFY(!original.isEmpty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentInsertionAvailable(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto *action = commands->get("writer.insertDocument");
    QVERIFY(action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:InsertDoc"));
    QCOMPARE(action->label, QString("Text from File..."));
    QSignalSpy inserted(session,
                        &lm::DocumentSession::documentInsertionFinished);
    QPointer<QObject> picker;
    const auto currentPicker = [&] {
      return window->property("documentInsertionDialog").value<QObject *>();
    };
    const auto renderedList = [&]() -> QQuickItem * {
      for (auto *item : window->findChildren<QQuickItem *>(
               "fileDialogListView")) {
        if (item->isVisible() && item->window() == window) {
          waitForFilePickerModel(item);
          return item;
        }
      }
      return nullptr;
    };
    const auto rowNamed = [&](QQuickItem *list,
                              const QString &name) -> QQuickItem * {
      const auto visit = [&](auto &&self, QQuickItem *item) -> QQuickItem * {
        if (item->isVisible() &&
            item->objectName().startsWith("fileDialogDelegate") &&
            item->property("fileName").toString() == name)
          return item;
        for (auto *child : item->childItems())
          if (auto *found = self(self, child))
            return found;
        return nullptr;
      };
      return visit(visit, list);
    };
    const auto positionRowNamed = [&](QQuickItem *list,
                                      const QString &name) {
      auto *model = qobject_cast<QAbstractItemModel *>(
          list->property("model").value<QObject *>());
      QVERIFY(model);
      int fileNameRole = -1;
      const auto roles = model->roleNames();
      for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
        if (it.value() == QByteArrayLiteral("fileName")) {
          fileNameRole = it.key();
          break;
        }
      }
      QVERIFY(fileNameRole >= 0);
      int targetIndex = -1;
      for (int row = 0; row < model->rowCount(); ++row) {
        if (model->data(model->index(row, 0), fileNameRole).toString() ==
            name) {
          targetIndex = row;
          break;
        }
      }
      QVERIFY(targetIndex >= 0);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, targetIndex),
                                        Q_ARG(int, 0)));
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-document-insertion-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int insertIndex = -1;
    for (int i = 0; i < menus.size(); ++i)
      if (menus[i].toMap()["uno"] == QString(".uno:InsertMenu"))
        insertIndex = i;
    QVERIFY(insertIndex >= 0);
    auto *insertMenu = findItem(QString("classic-menu-%1").arg(insertIndex));
    QVERIFY(insertMenu);
    pressRenderedButton(insertMenu);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertDocument")) &&
                entry->isVisible());
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Text from File..."));
    QVERIFY(!accessible->state().disabled);
    capture("classic-document-insertion-menu");
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    const auto currentItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int documentIndex = -1;
    for (int i = 0; i < currentItems.size(); ++i)
      if (currentItems[i].toMap()["registryId"] ==
          QString("writer.insertDocument"))
        documentIndex = i;
    QVERIFY(documentIndex >= 0);
    menuList->setProperty("currentIndex", documentIndex);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, documentIndex),
                                      Q_ARG(int, 0)));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>(),
                 entry);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QCOMPARE(picker->property("fileMode").toInt(), 0);
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{"OpenDocument Text (*.odt)"});
    QCOMPARE(picker->property("title").toString(),
             QString("Text from File..."));
    // Qt's FileDialog remembers the last folder used by a previous chooser.
    // Keep an identical controlled ODT in both valid starting folders so this
    // workflow can test the rendered row without writing currentFolder on an
    // already-open dialog (unsupported and crash-prone in Qt 6.11.2).
    const auto currentFolder = QDir::cleanPath(
        picker->property("currentFolder").toUrl().toLocalFile());
    QVERIFY(currentFolder == QDir::cleanPath(temporary.path()) ||
            currentFolder == QDir::cleanPath(rememberedFolder));
    const auto selectedImport = QDir(currentFolder).filePath(importedName);
    QQuickItem *fileList = nullptr;
    QTRY_VERIFY((fileList = renderedList()));
    positionRowNamed(fileList, importedName);
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = rowNamed(fileList, importedName)));
    pressRenderedButton(row);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(selectedImport));
    capture("classic-document-insertion-picker", true);
    auto *accept = standardRoleButton(window->contentItem(), 0);
    QVERIFY(accept);
    for (int i = 0; i < 8 && !accept->hasActiveFocus(); ++i)
      QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 20000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(bytes(target), original);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-document-insertion-applied");

    const auto epoch = session->documentEpoch();
    QVERIFY(commands->trigger("writer.insertDocument"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    session->open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != epoch);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(inserted.size(), 1);

    const auto readonly = temporary.path() + "/readonly Text from File.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!action->enabled &&
            !commands->trigger("writer.insertDocument"));
    pressRenderedButton(insertMenu);
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertDocument")) &&
                entry->isVisible());
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    pressRenderedButton(entry);
    menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->setProperty("currentIndex", documentIndex);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!currentPicker());
    // A disabled menu entry deliberately keeps the Classic popup open. Close
    // it through the real keyboard path so the next workflow does not spend
    // its first toolbar click merely dismissing this test's popup.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!entry || !entry->isVisible());
    QTRY_VERIFY(insertMenu->hasActiveFocus());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-document-insertion-readonly");
  }
  void classicRecentDocumentsWorkflow() {
    QVERIFY(recentDocuments->clear());
    const QFileInfo fixture(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QVERIFY(fixture.isFile());
    const auto first = temporary.path() + "/Recent First 中文.odt";
    const auto second = temporary.path() + "/Recent Second.odt";
    QVERIFY(QFile::copy(fixture.absoluteFilePath(), first));
    QVERIFY(QFile::copy(fixture.absoluteFilePath(), second));

    session->open(QUrl::fromLocalFile(first), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(recentDocuments->count(), 1);
    session->open(QUrl::fromLocalFile(second), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(recentDocuments->count(), 2);
    QCOMPARE(recentDocuments->entries().first().toMap().value("displayName").toString(),
             QString("Recent Second.odt"));

    QQuickItem *list = nullptr;
    const auto openRecentMenu = [&] {
      list = nullptr;
      pressRenderedButton(findItem("classic-menu-0"));
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QVERIFY(cascade);
      QVERIFY2(popup->property("height").toReal() > 400.0,
               "The parent File menu must retain the generic scrollable height");
      QQuickItem *parent = nullptr;
      QTRY_VERIFY((parent = findItem(
                       "classic-menu-entry-.uno:RecentFileList")) &&
                  parent->isVisible() && parent->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(parent);
      QVERIFY(accessible && !accessible->state().disabled);
      pressRenderedButton(parent);
      QTRY_VERIFY(cascade->property("visible").toBool());
      auto *content = cascade->property("contentItem").value<QQuickItem *>();
      QVERIFY(content);
      QTRY_VERIFY((list = findItem("classicMenuEntries", content)) &&
                  list->isVisible());
    };
    const auto closeRecentMenu = [&] {
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(popup && cascade);
      if (cascade->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    popup->property("visible").toBool());
      }
      if (popup->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
      }
    };
    const auto menuIndex = [&] (const QString &menuId) {
      const auto items = scriptVariant(
          findItem("classicChrome")->property("currentItems")).toList();
      for (int index = 0; index < items.size(); ++index)
        if (items[index].toMap().value("menuId").toString() == menuId)
          return index;
      return -1;
    };

    openRecentMenu();
    auto *recentPopup =
        window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(recentPopup);
    QVERIFY2(recentPopup->property("height").toReal() < 240.0,
             "Recent Documents must size to its entries, not the generic menu height");
    QQuickItem *secondEntry = nullptr;
    QQuickItem *firstEntry = nullptr;
    QTRY_VERIFY((secondEntry = findItem("classic-menu-entry-recent-document-0", list)) &&
                secondEntry->isVisible() &&
                (firstEntry = findItem("classic-menu-entry-recent-document-1", list)) &&
                firstEntry->isVisible());
    QCOMPARE(QAccessible::queryAccessibleInterface(secondEntry)
                 ->text(QAccessible::Name),
             QString("1. Recent Second.odt"));
    capture("classic-recent-documents-menu");
    closeRecentMenu();

    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_X);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    openRecentMenu();
    firstEntry = findItem("classic-menu-entry-recent-document-1");
    QVERIFY(firstEntry && firstEntry->isEnabled());
    pressRenderedButton(firstEntry);
    auto *protection = window->findChild<QObject *>("unsavedDocumentDialog");
    QTRY_VERIFY(protection && protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    capture("classic-recent-documents-dirty-protection");
    pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    openRecentMenu();
    const int firstIndex = menuIndex("recent-document-1");
    QVERIFY(firstIndex >= 0);
    list->setProperty("currentIndex", firstIndex);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    pressRenderedButton(findItem("protectionDiscard"));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentUrl() == QUrl::fromLocalFile(first),
                             20000);
    QTRY_COMPARE(recentDocuments->entries().first().toMap()
                     .value("displayName").toString(),
                 QString("Recent First 中文.odt"));
    QVERIFY(!session->dirty());

    QVERIFY(QFile::remove(second));
    recentDocuments->refreshAvailability();
    openRecentMenu();
    auto *missing = findItem("classic-menu-entry-recent-document-1");
    QVERIFY(missing && !missing->isEnabled());
    auto *missingAccessible = QAccessible::queryAccessibleInterface(missing);
    QVERIFY(missingAccessible && missingAccessible->state().disabled);
    QCOMPARE(missingAccessible->text(QAccessible::Name),
             QString("2. Recent Second.odt"));
    closeRecentMenu();

    const auto readonly = fixture.dir().filePath(
        QStringLiteral("readonly language selection.odt"));
    QVERIFY(QFileInfo::exists(readonly));
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(readonly), true));
    openRecentMenu();
    auto *readonlyEntry = findItem("classic-menu-entry-recent-document-0");
    QVERIFY(readonlyEntry && readonlyEntry->isEnabled());
    pressRenderedButton(readonlyEntry);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly() &&
                                 session->documentUrl() == QUrl::fromLocalFile(readonly),
                             20000);
    QVERIFY(!session->dirty());

    openRecentMenu();
    const int clearIndex = menuIndex("recent-document-clear");
    QVERIFY(clearIndex >= 0);
    list->setProperty("currentIndex", clearIndex);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(recentDocuments->count(), 0);
    openRecentMenu();
    auto *empty = findItem("classic-menu-entry-recent-document-empty");
    QVERIFY(empty && !empty->isEnabled());
    auto *emptyAccessible = QAccessible::queryAccessibleInterface(empty);
    QVERIFY(emptyAccessible && emptyAccessible->state().disabled);
    QCOMPARE(emptyAccessible->text(QAccessible::Name), QString("No Documents"));
    QVERIFY2(window->findChild<QObject *>("classicCascadeMenu")
                     ->property("height").toReal() < 150.0,
             "The empty Recent Documents submenu must remain content-sized");
    closeRecentMenu();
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
  app.setApplicationName("ClassicLifecycleStartCenterUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicLifecycleStartCenterUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicLifecycleStartCenterUiTests.moc"
