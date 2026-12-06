// Classic UI AutoFormat, fail-closed online spelling & native dictionary proofreading workflows.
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

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicProofreadingUiTests : public QObject {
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
  void classicOnlineAutoFormatWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() +
        "/UI online autoformat source 中文.odt";
    const auto switchDoc = temporary.path() +
        "/UI online autoformat switch 中文.odt";
    const auto readonly = temporary.path() +
        "/UI online autoformat readonly 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), switchDoc));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly spelling validation.odt"),
                        readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto baselineBytes = bytes(owned);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!baselineBytes.isEmpty() && !readonlyBytes.isEmpty());

    QSignalSpy finished(session,
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    bool initialOnlineAutoFormat = true;
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-online-autoformat-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (session) {
        if (!session->ready() || session->readOnly() ||
            !session->graphicSelectionId().isEmpty()) {
          session->open(QUrl::fromLocalFile(owned), true);
          (void)QTest::qWaitFor([&] { return session->ready(); }, 15000);
        }
        if (session->ready()) {
          (void)QTest::qWaitFor(
              [&] { return session->onlineAutoFormatAvailable(); }, 8000);
          if (session->onlineAutoFormatAvailable() &&
              session->onlineAutoFormatEnabled() != initialOnlineAutoFormat) {
            QSignalSpy restoreSpy(
                session, &lm::DocumentSession::onlineAutoFormatFinished);
            if (session->setOnlineAutoFormatEnabled(initialOnlineAutoFormat,
                                                    session->documentEpoch())) {
              (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); },
                                    10000);
            }
          }
        }
        session->close(true);
      }
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *action = commands->get("writer.onlineAutoFormat");
    QVERIFY(document && chrome && popup && action);
    QCOMPARE(action->uno, QString(".uno:OnlineAutoFormat"));
    QCOMPARE(action->label, QString("While Typing"));
    QCOMPARE(action->category, QString("Tools"));
    QVERIFY(action->checkable && !action->requiresValue &&
            action->shortcut.isEmpty());

    const auto openWhileTypingMenu = [&](QQuickItem *&listOut,
                                         QQuickItem *&entryOut) {
      pressRenderedButton(findItem("classic-menu-8"));
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->simplifiedChinese() ? QStringLiteral("工具")
                                                   : QStringLiteral("Tools"));
      auto *toolsList = findItem("classicMenuEntries");
      QVERIFY(toolsList);
      const auto toolsItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int autoFormatIndex = -1;
      for (int i = 0; i < toolsItems.size(); ++i) {
        if (toolsItems[i].toMap().value("uno").toString() ==
            QStringLiteral(".uno:AutoFormatMenu")) {
          autoFormatIndex = i;
          break;
        }
      }
      QCOMPARE(autoFormatIndex, 10);
      toolsList->setProperty("currentIndex", autoFormatIndex);
      QCoreApplication::processEvents();
      QMetaObject::invokeMethod(toolsList, "positionViewAtIndex",
                                Q_ARG(int, autoFormatIndex), Q_ARG(int, 0));
      QCoreApplication::processEvents();
      QQuickItem *autoCorrectEntry = nullptr;
      QTRY_VERIFY(
          (autoCorrectEntry =
               toolsList->property("currentItem").value<QQuickItem *>()) &&
          autoCorrectEntry->objectName() ==
              QStringLiteral("classic-menu-entry-.uno:AutoFormatMenu") &&
          autoCorrectEntry->isVisible() && autoCorrectEntry->isEnabled());
      pressRenderedButton(autoCorrectEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QStringLiteral("AutoCorrect"));
      const auto subItems =
          scriptVariant(chrome->property("currentItems")).toList();
      QVERIFY(!subItems.isEmpty());
      QCOMPARE(subItems[0].toMap().value("uno").toString(),
               QStringLiteral(".uno:OnlineAutoFormat"));
      QCOMPARE(subItems[0].toMap().value("registryId").toString(),
               QStringLiteral("writer.onlineAutoFormat"));
      listOut = findItem("classicMenuEntries");
      QVERIFY(listOut);
      listOut->setProperty("currentIndex", 0);
      QCoreApplication::processEvents();
      QTRY_VERIFY(
          (entryOut = listOut->property("currentItem").value<QQuickItem *>()) &&
          entryOut->objectName() ==
              QStringLiteral("classic-menu-entry-writer.onlineAutoFormat") &&
          entryOut->isVisible());
    };
    const auto checkEntry = [&](QQuickItem *entry, const QString &expectedName,
                                bool expectedChecked, bool expectedEnabled) {
      QVERIFY(entry && entry->isVisible());
      QCOMPARE(entry->isEnabled(), expectedEnabled);
      QCOMPARE(entry->property("menuCheckable").toBool(), true);
      QCOMPARE(entry->property("checked").toBool(), expectedChecked);
      auto *indicator =
          findItem(QStringLiteral("classic-menu-indicator-writer.onlineAutoFormat"),
                   entry);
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
      QVERIFY(accessible->state().checkable);
      QCOMPARE(accessible->state().checked, expectedChecked);
      QCOMPARE(accessible->state().disabled, !expectedEnabled);
    };
    const auto closeMenus = [&] {
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QTRY_VERIFY(!cascade->property("visible").toBool());
    };

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    initialOnlineAutoFormat = session->onlineAutoFormatEnabled();
    QVERIFY(initialOnlineAutoFormat);
    QCOMPARE(action->checked, true);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    // 1. Desktop en 1440x900: open Tools > AutoCorrect > While Typing, click -> OFF.
    QQuickItem *list = nullptr;
    QQuickItem *entry = nullptr;
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), true, true);
    capture("classic-online-autoformat-menu-en");

    const auto mouseFinished = finished.size();
    const auto mouseTriggered = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(finished.last()[2].toBool(), false);
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), mouseTriggered + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QStringLiteral("writer.onlineAutoFormat"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    // 2. Reopen, verify unchecked indicator, toggle ON via Qt::Key_Return, then Space -> OFF, Return -> ON.
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), false, true);
    capture("classic-online-autoformat-unchecked");
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 2, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(document->hasActiveFocus());

    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), true, true);
    entry->forceActiveFocus();
    QTRY_VERIFY(entry->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 3, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(document->hasActiveFocus());

    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), false, true);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 4, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(document->hasActiveFocus());

    // 3. afterMenuClose epoch guard: switching document before deferred close drops trigger.
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), true, true);
    const auto epochBefore = session->documentEpoch();
    const auto triggersBefore = triggered.size();
    const auto finishedBefore = finished.size();
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, entry->property("modelData"))));
    session->open(QUrl::fromLocalFile(switchDoc));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentEpoch() != epochBefore, 20000);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggersBefore);
    QCOMPARE(finished.size(), finishedBefore);
    QTRY_VERIFY(session->onlineAutoFormatAvailable() &&
                session->onlineAutoFormatEnabled() && action->checked);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(owned), baselineBytes);

    // 4. zh_CN translation ("在输入时") at 1440x900 and narrow 800x760 layout geometry.
    configure(0, 0, false, false, "zh");
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("在输入时"), true, true);
    checkLabels(window->contentItem());
    capture("classic-online-autoformat-zh");
    closeMenus();

    window->resize(800, 760);
    QTest::qWait(20);
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("在输入时"), true, true);
    checkLabels(window->contentItem());
    const auto topLeft = entry->mapToScene(QPointF(0, 0));
    const auto bottomRight =
        entry->mapToScene(QPointF(entry->width(), entry->height()));
    QVERIFY(topLeft.x() >= 0 && topLeft.y() >= 0 &&
            bottomRight.x() <= window->width() &&
            bottomRight.y() <= window->height());
    capture("classic-online-autoformat-narrow-zh");
    closeMenus();
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);

    // 5. Graphic selection gating + Escape/.uno:GoToStartOfDoc recovery.
    const auto png = temporary.path() + "/classic-online-autoformat-img.png";
    QImage image(24, 24, QImage::Format_ARGB32);
    image.fill(QColor(66, 133, 244));
    QVERIFY(image.save(png, "PNG"));
    const int beforeInsert = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > beforeInsert, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), true, false);
    const auto graphicTriggers = triggered.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    entry->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(40);
    QCOMPARE(triggered.size(), graphicTriggers);
    closeMenus();

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    session->command(".uno:GoToStartOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionId().isEmpty() &&
                                 session->textContextValid() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->enabled,
                             10000);
    openWhileTypingMenu(list, entry);
    checkEntry(entry, QStringLiteral("While Typing"), true, true);
    closeMenus();

    // 6. LoadReadonly disabled state & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown(), 10000);
    QVERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(list, entry);
    QVERIFY(entry->isVisible() && !entry->isEnabled() &&
            !entry->property("checked").toBool());
    auto *roAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(roAccessible && roAccessible->state().checkable &&
            !roAccessible->state().checked && roAccessible->state().disabled);
    QCOMPARE(roAccessible->text(QAccessible::Name),
             QStringLiteral("While Typing"));
    capture("classic-online-autoformat-readonly");
    const auto roTriggers = triggered.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    entry->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(40);
    QCOMPARE(triggered.size(), roTriggers);
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(warnings.isEmpty());
  }
  void classicSpellOnlineWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI automatic spellcheck source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"),
                        source));
    QSignalSpy finished(session,
                        &lm::DocumentSession::spellcheckFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("automatic-spellcheck-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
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
    const auto openTools = [&] {
      pressRenderedButton(findItem("classic-menu-8"));
      auto *chrome = findItem("classicChrome");
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Tools"));
    };
    const auto spellEntry = [&] {
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.spellOnline"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.spellOnline");
    QVERIFY(document && action);
    QVERIFY(action->uno == ".uno:SpellOnline" &&
            action->shortcut == "Shift+F7" && action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openTools();
    auto *entry = spellEntry();
    QVERIFY(entry);
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Auto Spellcheck"));

    if (!session->spellcheckDictionaryAvailable()) {
      // The general Design Lab suite intentionally has no private dictionary.
      // Keep the official slot visible, but fail closed before dispatch.
      QVERIFY(!action->enabled && !session->spellcheckAvailable());
      QVERIFY(!entry->isEnabled() && accessible->state().disabled);
      const auto triggerCount = triggered.size();
      entry->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QCOMPARE(triggered.size(), triggerCount);
      QVERIFY(!session->dirty());
      return;
    }

    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckKnown() &&
                                 session->spellcheckAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    const bool initial = session->spellcheckEnabled();
    QCOMPARE(entry->property("checked").toBool(), initial);
    QCOMPARE(accessible->state().checked, initial);
    const auto mouseFinished = finished.size();
    const auto mouseTriggered = triggered.size();
    capture("classic-automatic-spellcheck-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_COMPARE(session->spellcheckEnabled(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), mouseTriggered + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.spellOnline"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openTools();
    entry = spellEntry();
    QVERIFY(entry && entry->isEnabled());
    QCOMPARE(entry->property("checked").toBool(), !initial);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    const auto keyboardFinished = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), keyboardFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->spellcheckEnabled(), initial);
    QTRY_VERIFY(document->hasActiveFocus());

    const auto shortcutFinished = finished.size();
    QTest::keyClick(window, Qt::Key_F7, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->spellcheckEnabled(), !initial);
    QVERIFY(!session->dirty());
    capture("classic-automatic-spellcheck-toggled");

    const auto readonly = temporary.path() +
        "/UI automatic spellcheck readonly 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckAvailable() && action->enabled,
                             10000);
    openTools();
    entry = spellEntry();
    QVERIFY(entry && entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    const auto readonlyFinished = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), readonlyFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty() && !session->dirty());
    capture("classic-automatic-spellcheck-readonly");
  }
  void classicSpellingDialogWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI spelling correction source 中文.odt";
    const auto pristine = temporary.path() +
        "/UI spelling correction keyboard.odt";
    const auto readonly = temporary.path() +
        "/UI spelling correction readonly.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
                        source));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
                        pristine));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    QSignalSpy prepared(
        session, &lm::DocumentSession::spellingDialogPrepared),
        applied(session,
                &lm::DocumentSession::spellingSuggestionApplied),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("spelling-dialog-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("spellingDialog"))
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
      pressRenderedButton(findItem("classic-menu-8"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.spellingGrammar"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckDictionaryAvailable() &&
                                 session->spellingDialogAvailable(),
                             10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.spellingGrammar");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:SpellingAndGrammarDialog" &&
            action->shortcut == "F7" && action->arguments.isEmpty() &&
            !action->checkable && !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).startsWith("Spelling"));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.spellingGrammar"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("spellingDialog");
    auto *change = findItem("spellingChange");
    auto *close = findItem("spellingClose");
    auto *suggestions = findItem("spellingSuggestions");
    auto *sentence = findItem("spellingErrorSentence");
    QVERIFY(dialog && change && close && suggestions && sentence);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(suggestions->hasActiveFocus());
    QVERIFY(suggestions->property("count").toInt() > 1);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 0);
    QCOMPARE(dialog->property("suggestion").toString(), QString("the"));
    QVERIFY(sentence->property("source").toString().startsWith(
        QStringLiteral("data:image/png;base64,")));
    accessible = QAccessible::queryAccessibleInterface(suggestions);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->text(QAccessible::Name) ==
                QString("Suggested corrections"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(suggestions)
                     ->text(QAccessible::Name),
                 QString("建议的更正"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(suggestions)
                     ->text(QAccessible::Name),
                 QString("Suggested corrections"));
    accessible = QAccessible::queryAccessibleInterface(sentence);
    QVERIFY(accessible &&
            accessible->text(QAccessible::Name) ==
                QString("Sentence containing the spelling error"));
    capture("classic-spelling-dialog");
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 1);
    QCOMPARE(dialog->property("suggestion").toString(), QString("eh"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(change->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(change);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled &&
            accessible->text(QAccessible::Name).contains("eh"));
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(pristine), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->spellingDialogAvailable(),
                             30000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(suggestions->hasActiveFocus());
    auto *secondSuggestion = findItem("spellingSuggestion-1");
    QVERIFY(secondSuggestion && secondSuggestion->isVisible());
    pressRenderedButton(secondSuggestion);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 1);
    QCOMPARE(dialog->property("suggestion").toString(), QString("eh"));
    close->forceActiveFocus();
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    document->forceActiveFocus();
    const auto shortcutTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_F7);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), shortcutTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(document->hasActiveFocus());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->spellingDialogAvailable() &&
                                 !action->enabled,
                             10000);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto readonlyTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::keyClick(window, Qt::Key_F7);
    QCOMPARE(triggered.size(), readonlyTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    capture("classic-spelling-dialog-readonly");
  }
  void classicThesaurusWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI thesaurus source 中文.odt";
    const auto shortcutSource = temporary.path() +
        "/UI thesaurus shortcut 中文.odt";
    const auto readonly = temporary.path() +
        "/UI thesaurus readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        source));
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        shortcutSource));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly thesaurus validation.odt"), readonly));
    QSignalSpy prepared(session,
                        &lm::DocumentSession::thesaurusPrepared),
        applied(session,
                &lm::DocumentSession::thesaurusAlternativeApplied),
        triggered(commands, &lm::CommandRegistry::triggered),
        saved(session, &lm::DocumentSession::saved);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("thesaurus-dialog-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("thesaurusDialog"))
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
      pressRenderedButton(findItem("classic-menu-8"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.thesaurus"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckDictionaryAvailable() &&
                                 session->thesaurusAvailable(),
                             10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.thesaurus");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:ThesaurusDialog" &&
            action->shortcut == "Ctrl+F7" && action->arguments.isEmpty() &&
            !action->checkable && !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->text(QAccessible::Name).startsWith("Thesaurus"));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.thesaurus"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("thesaurusDialog");
    auto *alternatives = findItem("thesaurusAlternatives");
    auto *currentWord = findItem("thesaurusCurrentWord");
    auto *language = findItem("thesaurusLanguage");
    auto *replace = findItem("thesaurusReplace");
    QVERIFY(dialog && alternatives && currentWord && language && replace);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(alternatives->hasActiveFocus());
    QVERIFY(alternatives->property("count").toInt() > 3);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    QCOMPARE(currentWord->property("text").toString(), QString("fast"));
    QCOMPARE(language->property("text").toString(), QString("English (USA)"));
    accessible = QAccessible::queryAccessibleInterface(alternatives);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->text(QAccessible::Name) ==
                QString("Thesaurus alternatives"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(alternatives)
                     ->text(QAccessible::Name),
                 QString("同义词替代项"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(alternatives)
                     ->text(QAccessible::Name),
                 QString("Thesaurus alternatives"));
    capture("classic-thesaurus-dialog");

    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 1);
    QTest::keyClick(window, Qt::Key_Home);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    auto *firstAlternative = findItem("thesaurusAlternative-0");
    QVERIFY(firstAlternative && firstAlternative->isVisible());
    pressRenderedButton(firstAlternative);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    replace->forceActiveFocus();
    accessible = QAccessible::queryAccessibleInterface(replace);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled &&
            accessible->text(QAccessible::Name) ==
                QString("Replace with selected alternative"));
    pressRenderedButton(replace);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_spelling_correction.py"),
                  source, QStringLiteral("fast"),
                  QStringLiteral("accelerated")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(shortcutSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->thesaurusAvailable(),
                             30000);
    document->forceActiveFocus();
    const auto shortcutTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_F7, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), shortcutTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->thesaurusAvailable() &&
                                 !action->enabled,
                             10000);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto readonlyTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::keyClick(window, Qt::Key_F7, Qt::ControlModifier);
    QCOMPARE(triggered.size(), readonlyTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    capture("classic-thesaurus-readonly");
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
  app.setApplicationName("ClassicProofreadingUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicProofreadingUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicProofreadingUiTests.moc"
