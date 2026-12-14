// Classic UI paragraph formatting, spacing, indents, columns, direction & list workflows.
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

class ClassicParagraphListsUiTests : public QObject {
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
  void classicFormattingMarksWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
        "/UI formatting marks source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy finished(session,
                        &lm::DocumentSession::formattingMarksFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("formatting-marks-failure");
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
    auto *button = findItem("tool-view.formattingMarks");
    auto *action = commands->get("view.formattingMarks");
    QVERIFY(document && bar && button && action);
    QVERIFY(action->uno == ".uno:ControlCodes" &&
            action->shortcut == "Ctrl+F10" && action->checkable);
    QTRY_VERIFY(action->stateObserved && action->enabled && button->isEnabled() &&
                session->formattingMarksAvailable());
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formatting Marks"));
    const bool initial = session->formattingMarksVisible();
    QCOMPARE(button->property("checked").toBool(), initial);
    QCOMPARE(accessible->state().checked, initial);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    const auto toolbarFinished = finished.size();
    const auto toolbarTriggered = triggered.size();
    capture("classic-formatting-marks-hidden");
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), toolbarFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_COMPARE(button->property("checked").toBool(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), toolbarTriggered + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("view.formattingMarks"));
    capture("classic-formatting-marks-shown");

    pressRenderedButton(findItem("classic-menu-2"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("View"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    int actionIndex = -1;
    const auto viewItems =
        scriptVariant(chrome->property("currentItems")).toList();
    for (int i = 0; i < viewItems.size(); ++i)
      if (viewItems[i].toMap().value("registryId").toString() ==
          "view.formattingMarks") {
        actionIndex = i;
        break;
      }
    QVERIFY(actionIndex >= 0);
    list->setProperty("currentIndex", actionIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-view.formattingMarks");
    QVERIFY(entry->isEnabled());
    QCOMPARE(entry->property("checked").toBool(), !initial);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->state().checked, !initial);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formatting Marks"));
    const auto menuFinished = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), menuFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), initial);
    QTRY_VERIFY(document->hasActiveFocus());

    const auto shortcutFinished = finished.size();
    QTest::keyClick(window, Qt::Key_F10, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());
  }
  void classicListWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list selector 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *bullet = findItem("tool-writer.bullets");
    auto *number = findItem("tool-writer.numbering");
    QVERIFY(document && bullet && number);
    QTRY_VERIFY(bullet->isEnabled() && number->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(bullet);
    QVERIFY(a && a->state().checkable && !a->state().checked && !a->state().disabled);
    QCOMPARE(a->text(QAccessible::Name), QString("Unordered List"));
    auto *n = QAccessible::queryAccessibleInterface(number);
    QVERIFY(n && n->state().checkable && !n->state().checked);
    QCOMPARE(n->text(QAccessible::Name), QString("Ordered List"));
    QVERIFY(commands->trigger("edit.selectAll"));
    document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-list-initial");
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click(bullet->objectName());
    QTRY_VERIFY(commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(a->state().checked && !n->state().checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-list-bullets");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!commands->get("writer.bullets")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 3);
    click(number->objectName());
    QTRY_VERIFY(commands->get("writer.numbering")->checked && !commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!a->state().checked && n->state().checked);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-list-numbering");
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QCOMPARE(dispatched.size(), 5);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(commands->get("writer.numbering")->checked && !commands->get("writer.bullets")->checked);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QVERIFY(!session->dirty());
    const auto count = dispatched.size();
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !bullet->isEnabled() && !number->isEnabled());
    QVERIFY(a->state().disabled && n->state().disabled);
    click(bullet->objectName());
    click(number->objectName());
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
    capture("classic-list-readonly");
    session->close(true);
    QVERIFY(!bullet->isEnabled() && !number->isEnabled());
  }
  void classicListActionWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list actions UI 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("separate number lists.odt"),
                        owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-list-actions-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(document && chrome && popup);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QTRY_VERIFY(commands->get("writer.removeList")->enabled &&
                commands->get("writer.restartNumbering")->enabled &&
                commands->get("writer.continueNumbering")->enabled);
    QSignalSpy finished(session,
                        &lm::DocumentSession::listActionFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);

    QQuickItem *entries = nullptr;
    const auto openListMenu = [&] {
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
      QTRY_VERIFY(popup->property("visible").toBool());
      QQuickItem *submenu = nullptr;
      QTRY_VERIFY((submenu = findItem(
                       "classic-menu-entry-.uno:FormatBulletsMenu")) &&
                  submenu->isVisible());
      pressRenderedButton(submenu);
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      for (const auto &id : {QString("writer.removeList"),
                             QString("writer.restartNumbering"),
                             QString("writer.continueNumbering")}) {
        bool found = false;
        for (const auto &item : items)
          found |= item.toMap().value("registryId").toString() == id;
        QVERIFY2(found, qPrintable(id));
      }
    };
    const auto entryFor = [&](const QString &id) {
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("registryId").toString() == id)
          index = i;
      if (index < 0)
        return static_cast<QQuickItem *>(nullptr);
      entries->setProperty("currentIndex", index);
      QCoreApplication::processEvents();
      return entries->property("currentItem").value<QQuickItem *>();
    };

    openListMenu();
    auto *restart = entryFor("writer.restartNumbering");
    QVERIFY(restart && restart->isEnabled() &&
            restart->objectName() ==
                "classic-menu-entry-writer.restartNumbering");
    auto *accessible = QAccessible::queryAccessibleInterface(restart);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Restart Numbering"));
    capture("classic-list-actions-menu");
    pressRenderedButton(restart);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.restartNumbering"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    capture("classic-list-actions-restarted");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());

    openListMenu();
    auto *continuation = entryFor("writer.continueNumbering");
    QVERIFY(continuation && continuation->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(continuation);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Add to List"));
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.continueNumbering"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    capture("classic-list-actions-continued");

    openListMenu();
    auto *remove = entryFor("writer.removeList");
    QVERIFY(remove && remove->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(remove);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable && !accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("No List"));
    remove->forceActiveFocus();
    QTRY_VERIFY(remove->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), QString("writer.removeList"));
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(!commands->get("writer.numbering")->checked);
    capture("classic-list-actions-removed");

    const auto triggerCount = triggered.size();
    session->close(true);
    QTRY_VERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly number list.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    for (const auto &id : {"writer.removeList", "writer.restartNumbering",
                           "writer.continueNumbering"})
      QVERIFY(!commands->get(id)->enabled);
    openListMenu();
    restart = entryFor("writer.restartNumbering");
    QVERIFY(restart && !restart->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(restart);
    QVERIFY(accessible && accessible->state().disabled);
    entries->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggerCount);
    QVERIFY(!session->dirty());
    capture("classic-list-actions-readonly");
  }
  void classicListStructureWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto prefix = temporary.path() + "/UI list structure";
    const auto baseWritable = prefix + " base 中文.odt";
    const auto baseReadonly = prefix + " readonly 中文.odt";
    const auto owned = prefix + " owned 中文.odt";
    const auto switchDoc = prefix + " switch 中文.odt";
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
    QVERIFY(QFile::copy(baseWritable, switchDoc));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto originalBase = bytes(baseWritable);
    const auto readonlyBytes = bytes(baseReadonly);
    QVERIFY(!originalBase.isEmpty() && !readonlyBytes.isEmpty());

    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-list-structure-failure");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    auto *document =
        qobject_cast<lm::ModernDocumentView *>(findItem("documentView"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(document && chrome && popup && cascade);

    const QStringList allIds{
        QStringLiteral("writer.listPromote"),
        QStringLiteral("writer.listDemote"),
        QStringLiteral("writer.listPromoteSubLevels"),
        QStringLiteral("writer.listDemoteSubLevels"),
        QStringLiteral("writer.listInsertUnnumbered")};
    const QStringList labelsEn{
        QStringLiteral("Promote Outline Level"),
        QStringLiteral("Demote Outline Level"),
        QStringLiteral("Promote Outline Level with Subpoints"),
        QStringLiteral("Demote Outline Level with Subpoints"),
        QStringLiteral("Insert Unnumbered Entry")};
    const QStringList labelsZh{
        QStringLiteral("提升大纲级别"),
        QStringLiteral("降低大纲级别"),
        QStringLiteral("连同子段落提升大纲级别"),
        QStringLiteral("连同子段落降低大纲级别"),
        QStringLiteral("插入无编号的条目")};

    QSignalSpy finished(session,
                        &lm::DocumentSession::listStructureFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy saved(session, &lm::DocumentSession::saved);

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
    const auto focusText = [&](const QString &needle) {
      QTRY_VERIFY_WITH_TIMEOUT(session->findAvailable(), 10000);
      QSignalSpy found(session, &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(needle, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(needle));
      document->forceActiveFocus();
      QTRY_VERIFY(document->hasActiveFocus());
    };
    const auto indexInCurrentItems = [&](const QString &key,
                                         const QString &value) {
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value(key).toString() == value)
          return i;
      return -1;
    };
    const auto closeMenus = [&] {
      if (cascade->property("visible").toBool()) {
        QMetaObject::invokeMethod(cascade, "close");
        QTRY_VERIFY(!cascade->property("visible").toBool());
      }
      if (popup->property("visible").toBool()) {
        QMetaObject::invokeMethod(popup, "close");
        QTRY_VERIFY(!popup->property("visible").toBool());
      }
    };
    const auto openFormatLists = [&](QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      const bool narrow = chrome->property("narrow").toBool();
      if (!narrow) {
        auto *formatTop = findItem("classic-menu-4");
        QVERIFY(formatTop && formatTop->isVisible());
        pressRenderedButton(formatTop);
        QTRY_VERIFY(popup->property("visible").toBool());
        auto *rootList = findItem("classicMenuEntries");
        QVERIFY(rootList);
        const int idx =
            indexInCurrentItems(QStringLiteral("uno"),
                                QStringLiteral(".uno:FormatBulletsMenu"));
        QVERIFY(idx >= 0);
        rootList->setProperty("currentIndex", idx);
        QVERIFY(QMetaObject::invokeMethod(rootList, "positionViewAtIndex",
                                          Q_ARG(int, idx), Q_ARG(int, 0)));
        QQuickItem *sub = nullptr;
        QTRY_VERIFY((sub = findItem("classic-menu-entry-.uno:FormatBulletsMenu")) &&
                    sub->isVisible());
        auto *subAcc = QAccessible::queryAccessibleInterface(sub);
        QVERIFY(subAcc);
        QCOMPARE(subAcc->text(QAccessible::Name),
                 uiLanguage->simplifiedChinese() ? QStringLiteral("列表")
                                                 : QStringLiteral("Lists"));
        pressRenderedButton(sub);
        QTRY_VERIFY(cascade->property("visible").toBool());
        scopeOut = cascade->property("contentItem").value<QQuickItem *>();
        QVERIFY(scopeOut);
        QTRY_VERIFY((listOut = findItem("classicMenuEntries", scopeOut)) &&
                    listOut->isVisible());
      } else {
        auto *collapsed = findItem("classicCollapsedMenu");
        QVERIFY(collapsed && collapsed->isVisible());
        pressRenderedButton(collapsed);
        QTRY_VERIFY(popup->property("visible").toBool());
        auto *topList = findItem("classicMenuEntries");
        QVERIFY(topList);
        const int fmtIdx =
            indexInCurrentItems(QStringLiteral("uno"),
                                QStringLiteral(".uno:FormatMenu"));
        QVERIFY(fmtIdx >= 0);
        topList->setProperty("currentIndex", fmtIdx);
        QVERIFY(QMetaObject::invokeMethod(topList, "positionViewAtIndex",
                                          Q_ARG(int, fmtIdx), Q_ARG(int, 0)));
        QQuickItem *fmtEntry = nullptr;
        QTRY_VERIFY((fmtEntry = findItem("classic-menu-entry-.uno:FormatMenu")) &&
                    fmtEntry->isVisible());
        pressRenderedButton(fmtEntry);
        QTRY_VERIFY(popup->property("menuHeaderVisible").toBool());
        auto *fmtList = findItem("classicMenuEntries");
        QVERIFY(fmtList);
        const int listsIdx =
            indexInCurrentItems(QStringLiteral("uno"),
                                QStringLiteral(".uno:FormatBulletsMenu"));
        QVERIFY(listsIdx >= 0);
        fmtList->setProperty("currentIndex", listsIdx);
        QVERIFY(QMetaObject::invokeMethod(fmtList, "positionViewAtIndex",
                                          Q_ARG(int, listsIdx), Q_ARG(int, 0)));
        QQuickItem *listsEntry = nullptr;
        QTRY_VERIFY((listsEntry =
                         findItem("classic-menu-entry-.uno:FormatBulletsMenu")) &&
                    listsEntry->isVisible());
        auto *subAcc = QAccessible::queryAccessibleInterface(listsEntry);
        QVERIFY(subAcc);
        QCOMPARE(subAcc->text(QAccessible::Name),
                 uiLanguage->simplifiedChinese() ? QStringLiteral("列表")
                                                 : QStringLiteral("Lists"));
        pressRenderedButton(listsEntry);
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    popup->property("menuHeaderVisible").toBool());
        scopeOut = popup->property("contentItem").value<QQuickItem *>();
        QVERIFY(scopeOut);
        QTRY_VERIFY((listOut = findItem("classicMenuEntries", scopeOut)) &&
                    listOut->isVisible());
      }
      QCOMPARE(chrome->property("menuTitle").toString(),
               uiLanguage->simplifiedChinese() ? QStringLiteral("列表")
                                               : QStringLiteral("Lists"));
    };
    const auto openContextList = [&](bool viaKeyboard, QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      document->forceActiveFocus();
      QTRY_VERIFY(document->hasActiveFocus());
      if (viaKeyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        QTRY_VERIFY(!document->inputMethodQuery(Qt::ImCursorRectangle)
                         .toRectF()
                         .isEmpty());
        const auto caret =
            document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        const auto point = document->mapToScene(caret.center()).toPoint();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point);
      }
      QTRY_VERIFY(popup->property("opened").toBool());
      auto *ctxList = findItem("classicMenuEntries");
      QVERIFY(ctxList);
      const int idx = indexInCurrentItems(QStringLiteral("uno"),
                                          QStringLiteral(".uno:NumberingMenu"));
      QVERIFY(idx >= 0);
      ctxList->setProperty("currentIndex", idx);
      QVERIFY(QMetaObject::invokeMethod(ctxList, "positionViewAtIndex",
                                        Q_ARG(int, idx), Q_ARG(int, 0)));
      QQuickItem *sub = nullptr;
      QTRY_VERIFY((sub = findItem("classic-menu-entry-.uno:NumberingMenu")) &&
                  sub->isVisible());
      auto *subAcc = QAccessible::queryAccessibleInterface(sub);
      QVERIFY(subAcc);
      QCOMPARE(subAcc->text(QAccessible::Name),
               uiLanguage->simplifiedChinese() ? QStringLiteral("列表")
                                               : QStringLiteral("List"));
      if (viaKeyboard && !chrome->property("narrow").toBool()) {
        ctxList->forceActiveFocus();
        QTRY_VERIFY(ctxList->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_VERIFY(cascade->property("visible").toBool());
      } else {
        pressRenderedButton(sub);
      }
      if (!chrome->property("narrow").toBool()) {
        QTRY_VERIFY(cascade->property("visible").toBool());
        scopeOut = cascade->property("contentItem").value<QQuickItem *>();
      } else {
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    popup->property("menuHeaderVisible").toBool());
        scopeOut = popup->property("contentItem").value<QQuickItem *>();
      }
      QVERIFY(scopeOut);
      QTRY_VERIFY((listOut = findItem("classicMenuEntries", scopeOut)) &&
                  listOut->isVisible());
      QCOMPARE(chrome->property("menuTitle").toString(),
               uiLanguage->simplifiedChinese() ? QStringLiteral("列表")
                                               : QStringLiteral("List"));
    };
    const auto menuEntryByRegistryId = [&](QQuickItem *list,
                                           QQuickItem *scope,
                                           const QString &id) {
      const int idx = indexInCurrentItems(QStringLiteral("registryId"), id);
      if (idx < 0)
        return static_cast<QQuickItem *>(nullptr);
      list->setProperty("currentIndex", idx);
      QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, idx),
                                Q_ARG(int, 0));
      QCoreApplication::processEvents();
      auto *item = findItem("classic-menu-entry-" + id, scope);
      return (item && item->isVisible()) ? item : nullptr;
    };
    const auto menuEntryByUno = [&](QQuickItem *list, QQuickItem *scope,
                                    const QString &uno) {
      const int idx = indexInCurrentItems(QStringLiteral("uno"), uno);
      if (idx < 0)
        return static_cast<QQuickItem *>(nullptr);
      list->setProperty("currentIndex", idx);
      QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, idx),
                                Q_ARG(int, 0));
      QCoreApplication::processEvents();
      auto *item = findItem("classic-menu-entry-" + uno, scope);
      return (item && item->isVisible()) ? item : nullptr;
    };
    const auto assertEntryState = [&](QQuickItem *list, QQuickItem *scope,
                                      const QString &id,
                                      const QString &expectedName,
                                      bool expectedEnabled,
                                      QQuickItem **entryOut = nullptr) {
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = menuEntryByRegistryId(list, scope, id)));
      QCOMPARE(entry->isEnabled(), expectedEnabled);
      auto *acc = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(acc);
      QCOMPARE(acc->state().disabled, !expectedEnabled);
      QCOMPARE(acc->text(QAccessible::Name), expectedName);
      const auto tl = entry->mapToScene(QPointF(0, 0));
      const auto br = entry->mapToScene(QPointF(entry->width(), entry->height()));
      QVERIFY(tl.x() >= 0 && tl.y() >= 0 && br.x() <= window->width() &&
              br.y() <= window->height());
      if (entryOut)
        *entryOut = entry;
    };

    // 1. Plain paragraph disables all 5; PARKED items remain disabled.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 &&
                                 document->visibleTileCount() > 0 &&
                                 session->pendingTileCount() == 0,
                             20000);
    focusText(QStringLiteral("PLAIN_P1"));
    for (const auto &id : allIds)
      QTRY_VERIFY(!commands->get(id)->enabled);

    QQuickItem *list = nullptr;
    QQuickItem *scope = nullptr;
    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsEn[i], false);
    for (const auto &parked : {QStringLiteral(".uno:MoveUp"),
                                QStringLiteral(".uno:MoveDown"),
                                QStringLiteral(".uno:JumpDownThisLevel")}) {
      auto *entry = menuEntryByUno(list, scope, parked);
      QVERIFY(entry && !entry->isEnabled());
    }
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool() &&
                popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool() &&
                findItem("classic-menu-4")->hasActiveFocus());

    // 2. Level 0 (BULL_L0_A): Promote disabled, Demote enabled;
    //    textContext > List keyboard Left/Right/Escape + right-click Demote + Ctrl+Z/Ctrl+Shift+Z + ODF.
    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_VERIFY(!commands->get("writer.listPromote")->enabled &&
                !commands->get("writer.listPromoteSubLevels")->enabled &&
                commands->get("writer.listDemote")->enabled &&
                commands->get("writer.listDemoteSubLevels")->enabled &&
                commands->get("writer.listInsertUnnumbered")->enabled);

    openContextList(true, list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsEn[0], false);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsEn[1], true);
    for (const auto &parked : {QStringLiteral(".uno:OutlineBullet"),
                                QStringLiteral(".uno:NumberListStyle")}) {
      auto *entry = menuEntryByUno(list, scope, parked);
      QVERIFY(entry && !entry->isEnabled());
    }
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(!cascade->property("visible").toBool() &&
                popup->property("visible").toBool());
    auto *ctxRow = findItem("classic-menu-entry-.uno:NumberingMenu");
    QVERIFY(ctxRow && ctxRow->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool() &&
                popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool() &&
                document->hasActiveFocus());

    openContextList(false, list, scope);
    QQuickItem *demoteCtx = nullptr;
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsEn[1], true, &demoteCtx);
    QVERIFY(demoteCtx);
    capture("classic-list-structure-context-en");
    auto finBefore = finished.size();
    pressRenderedButton(demoteCtx);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finBefore + 1, 10000);
    QVERIFY2(finished.last()[3].toBool() && !finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(session->dirty());
    const auto saveDemote = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveDemote + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyOracle(owned, QStringLiteral("demote_a"));

    // 3. Mid-level (BULL_L1_A1): all 5 enabled; Format > Lists keyboard Return Promote + Undo/Redo + ODF.
    QFile::remove(owned);
    QVERIFY(QFile::copy(baseWritable, owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : allIds)
      QTRY_VERIFY(commands->get(id)->enabled);

    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsEn[i], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-format-en");
    QVERIFY(menuEntryByRegistryId(list, scope, QStringLiteral("writer.listPromote")));
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    finBefore = finished.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finBefore + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    capture("classic-list-structure-promote");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(session->dirty());
    const auto savePromote = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savePromote + 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    verifyOracle(owned, QStringLiteral("promote_a1"));

    // 4. Insert Unnumbered Entry via Format > Lists + Space on BULL_L1_A|1.
    QFile::remove(owned);
    QVERIFY(QFile::copy(baseWritable, owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    focusText(QStringLiteral("BULL_L1_A"));
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(commands->get("writer.listInsertUnnumbered")->enabled);
    openFormatLists(list, scope);
    QQuickItem *insertEntry = nullptr;
    assertEntryState(list, scope, QStringLiteral("writer.listInsertUnnumbered"),
                     labelsEn[4], true, &insertEntry);
    QVERIFY(insertEntry);
    insertEntry->forceActiveFocus();
    QTRY_VERIFY(insertEntry->hasActiveFocus());
    finBefore = finished.size();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finBefore + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    const auto saveInsert = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveInsert + 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    verifyOracle(owned, QStringLiteral("insert_unnumbered"));

    // 5. Level 9 (DEEP_L9): Demote & DemoteSubLevels disabled; Promote enabled.
    focusText(QStringLiteral("DEEP_L9"));
    QTRY_VERIFY(!commands->get("writer.listDemote")->enabled &&
                !commands->get("writer.listDemoteSubLevels")->enabled &&
                commands->get("writer.listPromote")->enabled &&
                commands->get("writer.listPromoteSubLevels")->enabled &&
                commands->get("writer.listInsertUnnumbered")->enabled);
    openFormatLists(list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsEn[0], true);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsEn[1], false);
    assertEntryState(list, scope, QStringLiteral("writer.listDemoteSubLevels"),
                     labelsEn[3], false);
    closeMenus();

    // 6. Narrow 390x760 header/stack mode in en & zh_CN + 800x760 zh_CN + checkLabels.
    focusText(QStringLiteral("BULL_L1_A2"));
    QTRY_VERIFY(commands->get("writer.listPromote")->enabled &&
                commands->get("writer.listDemote")->enabled);

    configure(0, 0, false, false, "en");
    window->resize(390, 760);
    QTRY_VERIFY(chrome->property("narrow").toBool());
    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsEn[i], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-narrow-format-en");
    closeMenus();

    openContextList(true, list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsEn[0], true);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsEn[1], true);
    checkLabels(window->contentItem());
    closeMenus();

    configure(0, 0, false, false, "zh");
    window->resize(800, 760);
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsZh[i], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-format-zh-800");
    closeMenus();

    openContextList(true, list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsZh[0], true);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsZh[1], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-context-zh-800");
    closeMenus();

    configure(0, 0, false, false, "zh");
    window->resize(390, 760);
    QTRY_VERIFY(chrome->property("narrow").toBool());
    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsZh[i], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-narrow-format-zh");
    closeMenus();

    openContextList(true, list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsZh[0], true);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsZh[1], true);
    checkLabels(window->contentItem());
    capture("classic-list-structure-narrow-context-zh");
    closeMenus();

    // 7. afterMenuClose epoch guard: switching document drops pending trigger for all 5 IDs.
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    for (const auto &guardId : allIds) {
      QFile::remove(owned);
      QVERIFY(QFile::copy(baseWritable, owned));
      session->open(QUrl::fromLocalFile(owned), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      focusText(QStringLiteral("BULL_L1_A1"));
      QTRY_VERIFY(commands->get(guardId)->enabled);
      openFormatLists(list, scope);
      auto *guardEntry = menuEntryByRegistryId(list, scope, guardId);
      QVERIFY(guardEntry && guardEntry->isEnabled());
      const auto epochBefore = session->documentEpoch();
      const auto triggersBefore = triggered.size();
      const auto finishedBefore = finished.size();
      QVERIFY(QMetaObject::invokeMethod(
          chrome, "activate",
          Q_ARG(QVariant, guardEntry->property("modelData"))));
      session->open(QUrl::fromLocalFile(switchDoc), true);
      QTRY_VERIFY_WITH_TIMEOUT(
          session->ready() && session->documentEpoch() != epochBefore, 20000);
      QTest::qWait(50);
      QCOMPARE(triggered.size(), triggersBefore);
      QCOMPARE(finished.size(), finishedBefore);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(owned), originalBase);
    }

    // 8. LoadReadonly: visible & disabled, Return/Space zero trigger, exact byte invariance.
    session->open(QUrl::fromLocalFile(baseReadonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : allIds)
      QVERIFY(!commands->get(id)->enabled);

    const auto roTriggers = triggered.size();
    openFormatLists(list, scope);
    for (int i = 0; i < allIds.size(); ++i)
      assertEntryState(list, scope, allIds[i], labelsEn[i], false);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), roTriggers);
    closeMenus();

    openContextList(true, list, scope);
    assertEntryState(list, scope, QStringLiteral("writer.listPromote"),
                     labelsEn[0], false);
    assertEntryState(list, scope, QStringLiteral("writer.listDemote"),
                     labelsEn[1], false);
    capture("classic-list-structure-readonly");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), roTriggers);
    closeMenus();

    session->close(true);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(baseReadonly), readonlyBytes);
  }
  void classicListIndentWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list indent 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("formatting validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *increase = findItem("tool-writer.indentIncrease");
    auto *decrease = findItem("tool-writer.indentDecrease"); auto *bar = findItem("classicFormatToolbar");
    QVERIFY(document && increase && decrease && bar);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.indentIncrease")->stateObserved && commands->get("writer.indentDecrease")->stateObserved);
    QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    auto *a=QAccessible::queryAccessibleInterface(increase);auto *d=QAccessible::queryAccessibleInterface(decrease);
    QVERIFY(a && d && a->state().disabled && d->state().disabled && !a->state().checkable);
    QCOMPARE(a->text(QAccessible::Name),QString("Increase Indent")); QCOMPARE(d->text(QAccessible::Name),QString("Decrease Indent"));
    revealFormatEntries(increase,decrease,bar); capture("classic-list-indent-plain-disabled");
    QVERIFY(commands->trigger("edit.selectAll")); QVERIFY(commands->trigger("writer.bullets"));
    QTRY_VERIFY(commands->get("writer.bullets")->checked && increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(!a->state().disabled && d->state().disabled); capture("classic-list-indent-base");
    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    click(increase->objectName()); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(decrease->isEnabled() && !d->state().disabled);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QCOMPARE(dispatched.size(),1);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-nested");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_VERIFY(!decrease->isEnabled());
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY(decrease->isEnabled());
    QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && decrease->isEnabled()); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-reopened");
    QVERIFY(commands->trigger("edit.selectAll")); decrease->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(!decrease->isEnabled()); document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-decreased");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10);
      QVERIFY(increase->isEnabled() && !decrease->isEnabled());
      QCOMPARE(a->text(QAccessible::Name),QString("Increase Indent")); QVERIFY(!a->state().checkable && d->state().disabled);
      checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en");
    QVERIFY(commands->trigger("writer.bullets")); QTRY_VERIFY(!commands->get("writer.bullets")->checked);
    QTRY_VERIFY(!increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(!commands->trigger("writer.indentIncrease"));
    session->close(true); QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    session->open(QUrl::fromLocalFile(dir.filePath("readonly list.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !increase->isEnabled() && !decrease->isEnabled() && !session->dirty());
    QTRY_COMPARE(commands->get("writer.bullets")->value, QString("false"));
    QVERIFY(!commands->get("writer.bullets")->checked);
    QVERIFY(a->state().disabled && d->state().disabled); capture("classic-list-indent-readonly");
  }
  void classicLineSpacingWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/line spacing 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QQuickItem *entries = nullptr;
    QVERIFY(document && menu && cascade);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->enabled);
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    const auto showSpacing = [&] {
      if (findItem("classic-menu-4") && findItem("classic-menu-4")->isVisible())
        click("classic-menu-4");
      else {
        click("classicCollapsedMenu");
        QTRY_VERIFY(menu->property("visible").toBool());
        QTRY_VERIFY(findItem("classic-menu-entry-.uno:FormatMenu"));
        click("classic-menu-entry-.uno:FormatMenu");
      }
      QTRY_VERIFY(menu->property("visible").toBool());
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_VERIFY(findItem("classic-menu-entry-.uno:FormatSpacingMenu"));
      click("classic-menu-entry-.uno:FormatSpacingMenu");
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_COMPARE(entries->property("count").toInt(), 10);
      QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing1") &&
                  findItem("classic-menu-entry-writer.lineSpacing15") &&
                  findItem("classic-menu-entry-writer.lineSpacing2") &&
                  findItem("classic-menu-entry-.uno:SpacePara115"));
    };
    const auto closeSpacingMenu = [&] {
      if (cascade->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    menu->property("visible").toBool());
      }
      if (menu->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
      }
    };
    const auto showToolbarSpacing = [&] {
      auto *bar = findItem("classicFormatToolbar");
      auto *button = findItem("classic-reference-.uno:LineSpacing");
      auto *dropDown = findItem("classic-dropdown-.uno:LineSpacing");
      QVERIFY(bar && button && dropDown);
      revealFormatEntries(button, dropDown, bar);
      QVERIFY(button->isEnabled() && dropDown->isEnabled());
      auto *buttonAccessible = QAccessible::queryAccessibleInterface(button);
      auto *dropDownAccessible = QAccessible::queryAccessibleInterface(dropDown);
      QVERIFY(buttonAccessible && dropDownAccessible);
      QCOMPARE(buttonAccessible->text(QAccessible::Name),
               QString("Line Spacing"));
      QCOMPARE(dropDownAccessible->text(QAccessible::Name),
               QString("Line Spacing options"));
      click(button->objectName());
      QTRY_VERIFY(menu->property("visible").toBool());
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_COMPARE(entries->property("count").toInt(), 4);
      QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing1") &&
                  findItem("classic-menu-entry-writer.lineSpacing15") &&
                  findItem("classic-menu-entry-writer.lineSpacing2") &&
                  findItem("classic-menu-entry-.uno:SpacePara115"));
    };
    showToolbarSpacing();
    auto *one = findItem("classic-menu-entry-writer.lineSpacing1");
    auto *oneHalf = findItem("classic-menu-entry-writer.lineSpacing15");
    auto *two = findItem("classic-menu-entry-writer.lineSpacing2");
    auto *unsupported = findItem("classic-menu-entry-.uno:SpacePara115");
    QVERIFY(one && oneHalf && two && unsupported);
    QVERIFY(one->isEnabled() && oneHalf->isEnabled() && two->isEnabled() && !unsupported->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(oneHalf);
    QVERIFY(a && a->state().checkable && !a->state().checked && !a->state().disabled);
    QVERIFY(QAccessible::queryAccessibleInterface(unsupported)->state().disabled);
    click(unsupported->objectName());
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(menu->property("visible").toBool() && !session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-menu-initial");
    click(oneHalf->objectName());
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-one-half");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->checked);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    auto *toolbarDropDown = findItem("classic-dropdown-.uno:LineSpacing");
    QVERIFY(toolbarDropDown && toolbarDropDown->isEnabled());
    toolbarDropDown->forceActiveFocus();
    QTRY_VERIFY(toolbarDropDown->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("visible").toBool());
    QTRY_COMPARE(findItem("classicMenuEntries")->property("count").toInt(), 4);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(toolbarDropDown->hasActiveFocus());
    showSpacing();
    // ListView keyboard selection is the actual menu navigation path.
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    for (int i = 0; i < 3; ++i) QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(entries->property("currentIndex").toInt(), 3);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(dispatched.size(), 4);
    showSpacing();
    two = findItem("classic-menu-entry-writer.lineSpacing2");
    QVERIFY(two && two->isEnabled());
    two->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(dispatched.size(), 5);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-double");
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QVERIFY(!session->dirty());
    showSpacing();
    QVERIFY(findItem("classic-menu-entry-writer.lineSpacing2")->property("checked").toBool());
    QVERIFY(QAccessible::queryAccessibleInterface(findItem("classic-menu-entry-writer.lineSpacing2"))->state().checked);
    capture("classic-spacing-reopened-checked");
    closeSpacingMenu();
    QTRY_VERIFY(findItem("classic-menu-4")->hasActiveFocus());
    // Exercise the same real checked/disabled delegates across the existing
    // experimental skins and densities, without changing Classic identities.
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true}) {
          configure(skin, density, dark, density == 2, dark ? "zh" : "en");
          window->resize(1280, 800);
          showSpacing();
          auto *entry = findItem("classic-menu-entry-writer.lineSpacing2");
          QVERIFY(entry && entry->isEnabled() && entry->property("checked").toBool());
          QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().checked);
          QVERIFY(menu->property("x").toReal() >= 0 && menu->property("y").toReal() >= 0);
          QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <= window->width());
          QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <= window->height());
          capture(QString("classic-spacing-skin-%1-density-%2-dark-%3").arg(skin).arg(density).arg(dark));
          closeSpacingMenu();
        }
    for (int width : {800, 390}) {
      configure(0, 2, false, false, "zh");
      window->resize(width, 760);
      QTest::qWait(30);
      showSpacing();
      auto *entry = findItem("classic-menu-entry-writer.lineSpacing2");
      QVERIFY(entry && entry->isEnabled() && entry->property("checked").toBool());
      QVERIFY(menu->property("x").toReal() >= 0 && menu->property("y").toReal() >= 0);
      QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <= window->width());
      QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <= window->height());
      capture(QString("classic-spacing-narrow-%1").arg(width));
      closeSpacingMenu();
      auto *formatMenu = findItem("classic-menu-4");
      if (formatMenu && formatMenu->isVisible()) {
        QTRY_VERIFY(formatMenu->hasActiveFocus());
      } else {
        auto *collapsed = findItem("classicCollapsedMenu");
        QVERIFY(collapsed && collapsed->isVisible());
        QTRY_VERIFY(collapsed->hasActiveFocus());
      }
    }
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    auto *readonlyButton = findItem("classic-reference-.uno:LineSpacing");
    auto *readonlyDropDown = findItem("classic-dropdown-.uno:LineSpacing");
    QVERIFY(readonlyButton && readonlyDropDown);
    QTRY_VERIFY(!readonlyButton->isEnabled() && !readonlyDropDown->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(readonlyButton)->state().disabled);
    QVERIFY(QAccessible::queryAccessibleInterface(readonlyDropDown)->state().disabled);
    showSpacing();
    for (const auto &id : {"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"}) {
      auto *entry = findItem(QString("classic-menu-entry-") + id);
      QVERIFY(entry && !entry->isEnabled());
      QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().disabled);
    }
    QVERIFY(!session->dirty());
    capture("classic-spacing-readonly");
    closeSpacingMenu();
  }
  void classicSidebarLineSpacingWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/Sidebar line spacing.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *document = findItem("documentView");
    QVERIFY(menu && document);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-sidebar-line-spacing-failure");
      QMetaObject::invokeMethod(menu, "close");
      window->setProperty("inspectorOpen", false);
      session->close(true);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->checked);
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    QVERIFY(properties && properties->isEnabled());
    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *anchor = findItem("classicSidebarLineSpacing");
    QVERIFY(anchor);
    QTRY_VERIFY(anchor->isVisible() && anchor->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(anchor);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Line Spacing"));

    QTRY_VERIFY(properties->hasActiveFocus());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    pressRenderedButton(anchor);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTRY_VERIFY(findItem("classicMenuEntries"));
    QCOMPARE(findItem("classicMenuEntries")->property("count").toInt(), 4);
    QTRY_VERIFY(findItem("classic-menu-entry-.uno:SpacePara115"));
    auto *unavailable = findItem("classic-menu-entry-.uno:SpacePara115");
    QVERIFY(unavailable->isVisible() && !unavailable->isEnabled());
    auto *unavailableAccessible = QAccessible::queryAccessibleInterface(unavailable);
    QVERIFY(unavailableAccessible && unavailableAccessible->state().disabled);
    auto *caption = findItem("classic-menu-label-.uno:SpacePara115");
    QVERIFY(caption && caption->property("truncated").isValid());
    QTRY_VERIFY(!caption->property("truncated").toBool());
    const auto x = menu->property("x").toReal();
    const auto width = menu->property("width").toReal();
    const auto anchorCenter = anchor->mapToScene(QPointF(anchor->width() / 2, 0)).x();
    QVERIFY(x >= 0 && x + width <= window->width());
    QVERIFY(qAbs(x + width / 2 - anchorCenter) <= 1);
    QVERIFY(menu->property("y").toReal() >= 0 &&
            menu->property("y").toReal() + menu->property("height").toReal() <= window->height());
    capture("classic-sidebar-line-spacing");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QVERIFY(dispatched.isEmpty() && !session->dirty());

    anchor->forceActiveFocus(Qt::TabFocusReason);
    for (const auto key : {Qt::Key_Return, Qt::Key_Space}) {
      QTest::keyClick(window, key);
      QTRY_VERIFY(menu->property("opened").toBool());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!menu->property("visible").toBool() && anchor->hasActiveFocus());
    }
    pressRenderedButton(anchor);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing15"));
    pressRenderedButton(findItem("classic-menu-entry-writer.lineSpacing15"));
    QTRY_COMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.lineSpacing15"));
    QTRY_VERIFY(document->hasActiveFocus() && commands->get("writer.lineSpacing15")->checked);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->checked);
    if (session->dirty()) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
      QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
    }

    pressRenderedButton(anchor);
    QTRY_VERIFY(menu->property("opened").toBool());
    // discardChanges does not force read-only mode. Use Writer's LoadReadonly setting.
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!menu->property("visible").toBool() && !session->dirty());
    window->setProperty("inspectorOpen", true);
    QTRY_VERIFY(anchor->isVisible() && !anchor->isEnabled());
    QVERIFY(accessible->state().disabled);
  }
  void classicParagraphSpacingWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/paragraph spacing 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *increase = findItem("tool-writer.paragraphSpacingIncrease");
    auto *decrease = findItem("tool-writer.paragraphSpacingDecrease");
    QVERIFY(document && increase && decrease);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && !decrease->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(increase);
    auto *d = QAccessible::queryAccessibleInterface(decrease);
    QVERIFY(a && d && !a->state().disabled && d->state().disabled && !a->state().checkable);
    QCOMPARE(a->text(QAccessible::Name), QString("Increase Paragraph Spacing"));
    QCOMPARE(d->text(QAccessible::Name), QString("Decrease Paragraph Spacing"));
    auto *bar = findItem("classicFormatToolbar");
    QVERIFY(bar);
    QTRY_COMPARE(qRound(bar->parentItem()->width()), window->width());
    bar->setProperty("contentX", 0.0);
    const bool initiallyClipped =
        decrease->mapToItem(bar, QPointF(decrease->width(), 0)).x() > bar->width();
    revealFormatEntries(increase, decrease, bar);
    QCOMPARE(bar->property("contentX").toReal() > 0, initiallyClipped);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-initial");
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    click(increase->objectName());
    QTRY_VERIFY(decrease->isEnabled() && session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!d->state().disabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-increased");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!decrease->isEnabled());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(decrease->isEnabled());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && decrease->isEnabled());
    QVERIFY(!session->dirty());
    capture("classic-paragraph-spacing-reopened");
    QVERIFY(commands->trigger("edit.selectAll"));
    const auto count = dispatched.size();
    decrease->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!decrease->isEnabled());
    QCOMPARE(dispatched.size(), count + 1);
    document->forceActiveFocus();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-decreased");
    // The disabled native lower bound does not dispatch another no-op intent.
    click(decrease->objectName());
    QCOMPARE(dispatched.size(), count + 1);
    // Distinct margins make both native actions unavailable for SelectAll.
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    click(increase->objectName());
    QTRY_VERIFY(decrease->isEnabled());
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(a->state().disabled && d->state().disabled);
    capture("classic-paragraph-spacing-mixed");
    session->close(true);
    QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !increase->isEnabled() && !decrease->isEnabled());
    capture("classic-paragraph-spacing-readonly");
    QVERIFY(!session->dirty());
  }
  void classicParagraphAlignmentWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/alignment 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("alignment validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
    });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); auto *bar=findItem("classicFormatToolbar");
    const QStringList ids{"writer.alignLeft","writer.alignCenter","writer.alignRight","writer.alignJustify"};
    QList<QQuickItem *> buttons;
    for(const auto &id:ids) { auto *b=findItem("tool-"+id); QVERIFY(b); buttons.append(b); }
    auto *chrome=findItem("classicChrome");
    auto *popup=window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(document && bar && chrome && popup); bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    const auto check=[&](int active) {
      for(int i=0;i<ids.size();++i) {
        QTRY_VERIFY(commands->get(ids[i])->stateObserved && buttons[i]->isEnabled());
        QTRY_COMPARE(commands->get(ids[i])->checked,i==active);
        auto *a=QAccessible::queryAccessibleInterface(buttons[i]); QVERIFY(a && !a->state().disabled && a->state().checkable);
        QCOMPARE(a->state().checked,i==active); QVERIFY(!a->text(QAccessible::Name).contains("not implemented"));
      }
    };
    check(0); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-initial");
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    // Writer's official Format > Align Text entries are context-sensitive
    // pseudo-slots.  In the verified text context they must expose the same
    // native paragraph state and typed Registry actions as the toolbar; the
    // separate vertical object/table entries remain visibly disabled.
    pressRenderedButton(findItem("classic-menu-4"));
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *menuList=findItem("classicMenuEntries"); QVERIFY(menuList);
    const auto formatItems=scriptVariant(chrome->property("currentItems")).toList();
    int alignMenuIndex=-1;
    for(int i=0;i<formatItems.size();++i)
      if(formatItems[i].toMap().value("uno").toString()==".uno:TextAlign")
        alignMenuIndex=i;
    QVERIFY(alignMenuIndex>=0); menuList->setProperty("currentIndex",alignMenuIndex);
    QQuickItem *alignMenuEntry=nullptr;
    QTRY_VERIFY((alignMenuEntry=menuList->property("currentItem").value<QQuickItem *>()) &&
                alignMenuEntry->objectName()=="classic-menu-entry-.uno:TextAlign");
    pressRenderedButton(alignMenuEntry);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Align Text"));
    const auto alignItems=scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(alignItems.size(),8);
    QList<QQuickItem *> menuEntries;
    for(int i=0;i<ids.size();++i) {
      auto *entry=findItem("classic-menu-entry-"+ids[i]);
      QVERIFY(entry && entry->isVisible() && entry->isEnabled());
      auto *accessible=QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled && accessible->state().checkable);
      QCOMPARE(accessible->state().checked,i==0);
      QVERIFY(!accessible->text(QAccessible::Name).contains("not implemented"));
      menuEntries.append(entry);
    }
    for(const auto &uno:QStringList{".uno:CommonAlignTop",
                                    ".uno:CommonAlignVerticalCenter",
                                    ".uno:CommonAlignBottom"}) {
      auto *entry=findItem("classic-menu-entry-"+uno);
      QVERIFY(entry && entry->isVisible() && !entry->isEnabled());
      auto *accessible=QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
    }
    checkLabels(window->contentItem()); capture("classic-alignment-menu");
    menuList=findItem("classicMenuEntries"); QVERIFY(menuList);
    menuList->setProperty("currentIndex",1); menuList->forceActiveFocus();
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>(),menuEntries[1]);
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY(document->hasActiveFocus()); check(1);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(0);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(-1);
    capture("classic-alignment-mixed");
    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    click(buttons[3]->objectName()); check(3); QCOMPARE(dispatched.size(),1);
    QCOMPARE(dispatched.last()[0].toString(),QString("writer.alignJustify")); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-justified");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(-1);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(3);
    QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    for(const auto &id:ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); check(3);
    QVERIFY(!session->dirty()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-reopened");
    buttons[0]->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[1]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[2]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[3]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier); QTRY_VERIFY(buttons[2]->hasActiveFocus());
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_L,Qt::ControlModifier); check(0);
    auto *right=QAccessible::queryAccessibleInterface(buttons[2]);auto *actions=right->actionInterface();
    QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    actions->doAction(QAccessibleActionInterface::pressAction()); check(2);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-right");
    buttons[3]->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Return); check(3);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_J,Qt::ControlModifier); check(3);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(3); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(buttons[2],buttons[3],bar); check(3); checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); for(const auto &id:ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->checked);
    session->open(QUrl::fromLocalFile(dir.filePath("readonly formatting.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !session->dirty());
    for(int i=0;i<ids.size();++i) {
      QVERIFY(!buttons[i]->isEnabled() && !commands->trigger(ids[i]));
      QVERIFY(QAccessible::queryAccessibleInterface(buttons[i])->state().disabled);
    }
    capture("classic-alignment-readonly");
  }
  void classicPageColumnsWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI page columns source.odt";
    const auto readonly = temporary.path() + "/UI page columns readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    QSignalSpy prepared(session,
                        &lm::DocumentSession::pageColumnsPrepared),
        updated(session, &lm::DocumentSession::pageColumnsUpdated),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("page-columns-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("pageColumnsDialog"))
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
      for (int index = 0; index < list->property("count").toInt() && !entry;
           ++index) {
        list->setProperty("currentIndex", index);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, index), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-4"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.pageColumns"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageColumnsAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.pageColumns");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:FormatColumns" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Columns..."));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.pageColumns"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("pageColumnsDialog");
    auto *count = findItem("pageColumnsCount");
    auto *target = findItem("pageColumnsApplyTarget");
    auto *note = findItem("pageColumnsScopeNote");
    auto *apply = findItem("pageColumnsApply");
    auto *cancel = findItem("pageColumnsCancel");
    QVERIFY(dialog && count && target && note && apply && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(count->hasActiveFocus());
    QCOMPARE(dialog->property("title").toString(), QString("Columns"));
    QCOMPARE(count->property("from").toInt(), 1);
    QCOMPARE(count->property("to").toInt(), 3);
    QVERIFY(!target->property("text").toString().isEmpty());
    QCOMPARE(note->property("text").toString(),
             QString("This version edits equal-width columns for the current page style."));
    accessible = QAccessible::queryAccessibleInterface(count);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Number of page columns"));
    QVERIFY(accessible->text(QAccessible::Description).contains(
        "current page style"));
    capture("classic-page-columns-dialog");
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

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
    QTRY_VERIFY(count->hasActiveFocus());
    const int initial = count->property("value").toInt();
    const int targetCount = initial == 3 ? 2 : initial + 1;
    QTest::keyClick(window, targetCount > initial ? Qt::Key_Up : Qt::Key_Down);
    QTRY_COMPARE(count->property("value").toInt(), targetCount);
    QVERIFY(apply->isEnabled());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(apply->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(apply);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("OK"));

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("分栏"));
    accessible = QAccessible::queryAccessibleInterface(count);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("页面分栏数"));
    QTRY_COMPARE(note->property("text").toString(),
                 QString::fromUtf8("此版本可编辑当前页面样式的等宽分栏。"));
    capture("classic-page-columns-dialog-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Columns"));
    const auto updateCount = updated.size();
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->pageColumnsAvailable() && !action->enabled);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Columns..."));
    QCOMPARE(prepared.size(), 2);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-page-columns-readonly");
  }
  void classicPropertiesSidebarWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/Properties Sidebar UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("blank validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-properties-sidebar-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    QVERIFY(document && properties && properties->isEnabled());
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    for (char ch : QByteArray("Sidebar formatting"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontName")->stateObserved &&
                commands->get("writer.fontSize")->stateObserved);

    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *family = findItem("classicSidebarFontFamily");
    auto *size = findItem("classicSidebarFontSize");
    auto *bold = findItem("classicSidebar-writer.bold");
    auto *fontColor = findItem("classicSidebar-writer.fontColor");
    auto *superscript = findItem("classicSidebar-writer.superscript");
    auto *subscript = findItem("classicSidebar-writer.subscript");
    auto *clearDirectFormatting =
        findItem("classicSidebar-writer.clearDirectFormatting");
    auto *increaseFontSize =
        findItem("classicSidebar-writer.increaseFontSize");
    auto *decreaseFontSize =
        findItem("classicSidebar-writer.decreaseFontSize");
    auto *center = findItem("classicSidebar-writer.alignCenter");
    auto *bullets = findItem("classicSidebar-writer.bullets");
    auto *directionLtr = findItem("classicSidebar-writer.directionLtr");
    auto *directionRtl = findItem("classicSidebar-writer.directionRtl");
    auto *spacingIncrease =
        findItem("classicSidebar-writer.paragraphSpacingIncrease");
    auto *spacingDecrease =
        findItem("classicSidebar-writer.paragraphSpacingDecrease");
    auto *indentIncrease = findItem("classicSidebar-writer.indentIncrease");
    auto *indentDecrease = findItem("classicSidebar-writer.indentDecrease");
    auto *spacingLabel = findItem("classicSidebarSpacingLabel");
    auto *indentLabel = findItem("classicSidebarIndentLabel");
    QVERIFY(family && size && bold && fontColor && superscript && subscript &&
            clearDirectFormatting && increaseFontSize && decreaseFontSize &&
            center && bullets && directionLtr && directionRtl &&
            spacingIncrease && spacingDecrease && indentIncrease &&
            indentDecrease && spacingLabel && indentLabel);
    QTRY_VERIFY(family->isVisible() && family->isEnabled() &&
                size->isVisible() && size->isEnabled() &&
                bold->isVisible() && bold->isEnabled() &&
                fontColor->isVisible() && fontColor->isEnabled() &&
                superscript->isVisible() && superscript->isEnabled() &&
                subscript->isVisible() && subscript->isEnabled() &&
                clearDirectFormatting->isVisible() &&
                clearDirectFormatting->isEnabled() &&
                increaseFontSize->isVisible() &&
                increaseFontSize->isEnabled() &&
                decreaseFontSize->isVisible() &&
                decreaseFontSize->isEnabled() &&
                center->isVisible() && center->isEnabled() &&
                bullets->isVisible() && bullets->isEnabled() &&
                directionLtr->isVisible() && directionRtl->isVisible() &&
                spacingIncrease->isVisible() && spacingIncrease->isEnabled() &&
                spacingDecrease->isVisible() && indentIncrease->isVisible() &&
                indentDecrease->isVisible());
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    auto *boldAccessible = QAccessible::queryAccessibleInterface(bold);
    auto *fontColorAccessible =
        QAccessible::queryAccessibleInterface(fontColor);
    auto *superscriptAccessible =
        QAccessible::queryAccessibleInterface(superscript);
    auto *subscriptAccessible = QAccessible::queryAccessibleInterface(subscript);
    auto *clearDirectFormattingAccessible =
        QAccessible::queryAccessibleInterface(clearDirectFormatting);
    auto *increaseFontSizeAccessible =
        QAccessible::queryAccessibleInterface(increaseFontSize);
    auto *decreaseFontSizeAccessible =
        QAccessible::queryAccessibleInterface(decreaseFontSize);
    auto *familyAccessible = QAccessible::queryAccessibleInterface(family);
    auto *sizeAccessible = QAccessible::queryAccessibleInterface(size);
    QVERIFY(boldAccessible && fontColorAccessible && superscriptAccessible &&
            subscriptAccessible &&
            clearDirectFormattingAccessible && increaseFontSizeAccessible &&
            decreaseFontSizeAccessible && familyAccessible && sizeAccessible);
    QCOMPARE(boldAccessible->text(QAccessible::Name), QString("Bold"));
    QCOMPARE(fontColorAccessible->text(QAccessible::Name),
             QString("Font Color"));
    QCOMPARE(superscriptAccessible->text(QAccessible::Name),
             QString("Superscript"));
    QCOMPARE(subscriptAccessible->text(QAccessible::Name),
             QString("Subscript"));
    QCOMPARE(clearDirectFormattingAccessible->text(QAccessible::Name),
             QString("Clear Direct Formatting"));
    QCOMPARE(increaseFontSizeAccessible->text(QAccessible::Name),
             QString("Increase Font Size"));
    QCOMPARE(decreaseFontSizeAccessible->text(QAccessible::Name),
             QString("Decrease Font Size"));
    QCOMPARE(familyAccessible->text(QAccessible::Name), QString("Font family"));
    QCOMPARE(sizeAccessible->text(QAccessible::Name), QString("Font size"));
    QVERIFY(boldAccessible->state().checkable &&
            !boldAccessible->state().checked);
    capture("classic-properties-sidebar-ready");

    auto *sidebar = findItem("classicSidebar");
    auto *characterHeader = findItem("classicSidebarCharacterHeader");
    auto *paragraphHeader = findItem("classicSidebarParagraphHeader");
    QVERIFY(sidebar && characterHeader && paragraphHeader);
    auto *characterOptions = findItem("classicSidebar-moreOptions-writer.characterDialog");
    auto *paragraphOptions = findItem("classicSidebar-moreOptions-writer.paragraphDialog");
    QVERIFY(characterOptions && paragraphOptions);
    QTRY_VERIFY(characterOptions->isVisible() && characterOptions->isEnabled() &&
                paragraphOptions->isVisible() && !paragraphOptions->isEnabled());
    auto *characterOptionsAccessible = QAccessible::queryAccessibleInterface(characterOptions);
    auto *paragraphOptionsAccessible = QAccessible::queryAccessibleInterface(paragraphOptions);
    QVERIFY(characterOptionsAccessible && paragraphOptionsAccessible);
    QCOMPARE(characterOptionsAccessible->text(QAccessible::Name), QString("More Options"));
    QCOMPARE(characterOptionsAccessible->text(QAccessible::Description), QString("Character"));
    QCOMPARE(paragraphOptionsAccessible->text(QAccessible::Description), QString("Paragraph"));
    const auto assertInsideSidebar = [&](QQuickItem *item) {
      QVERIFY(item->mapToScene(QPointF()).x() >=
              sidebar->mapToScene(QPointF()).x());
      QVERIFY(item->mapToScene(QPointF(item->width(), 0)).x() <=
              sidebar->mapToScene(QPointF(sidebar->width(), 0)).x());
      QVERIFY(item->mapToScene(QPointF()).y() >=
              characterHeader->mapToScene(QPointF()).y());
    };
    const QList<QQuickItem *> responsiveItems{
        family, size, bold, fontColor, superscript, subscript,
        clearDirectFormatting,
        increaseFontSize, decreaseFontSize, center, bullets,
        findItem("classicSidebar-writer.italic"),
        findItem("classicSidebar-writer.underline"),
        findItem("classicSidebar-writer.strikeout"),
        findItem("classicSidebar-writer.alignLeft"),
        findItem("classicSidebar-writer.alignRight"),
        findItem("classicSidebar-writer.alignJustify"),
        directionLtr, directionRtl, spacingIncrease, spacingDecrease,
        indentIncrease, indentDecrease,
        findItem("classicSidebar-writer.numbering")};
    QVERIFY(std::all_of(responsiveItems.cbegin(), responsiveItems.cend(),
                        [](QQuickItem *item) { return item != nullptr; }));
    for (int skin = 0; skin < 2; ++skin) {
      for (int density = 0; density < 3; ++density) {
        for (bool dark : {false, true}) {
          configure(skin, density, dark, false, "en");
          QTest::qWait(10);
          for (auto *item : responsiveItems) {
            QVERIFY(item->isVisible());
            assertInsideSidebar(item);
          }
          QVERIFY(characterHeader->isVisible() && paragraphHeader->isVisible());
          QCOMPARE(characterOptions->isVisible(), skin == 0);
          QCOMPARE(paragraphOptions->isVisible(), skin == 0);
          if (skin == 0) {
            assertInsideSidebar(characterOptions);
            assertInsideSidebar(paragraphOptions);
            const auto *icon = characterOptions->findChild<QQuickItem *>("buttonIcon");
            QVERIFY(icon && icon->property("source").toUrl().path()
                                .endsWith(dark ? "/dark/sidebar-more-options.png"
                                               : "/light/sidebar-more-options.png"));
          }
          QVERIFY(findItem("classicSidebar-writer.bold")
                      ->property("iconSource").toString()
                      .endsWith(dark ? "/dark/bold.svg"
                                     : "/light/bold.svg"));
        }
      }
    }
    configure(0, 0, true, false, "en");
    capture("classic-properties-sidebar-dark");
    configure(0, 2, false, false, "zh");
    QTRY_COMPARE(characterHeader->property("title").toString(),
                 QString::fromUtf8("字符"));
    QTRY_COMPARE(paragraphHeader->property("title").toString(),
                 QString::fromUtf8("段落"));
    QTRY_COMPARE(characterOptionsAccessible->text(QAccessible::Name),
                 QString::fromUtf8("更多选项"));
    QTRY_COMPARE(spacingLabel->property("text").toString(),
                 QString::fromUtf8("间距"));
    QTRY_COMPARE(indentLabel->property("text").toString(),
                 QString::fromUtf8("缩进"));
    auto *styleSelector = findItem("classic-reference-.uno:StyleApply");
    auto *styleEditor =
        findItem("fontSelectorEditor-writer.paragraphStyle");
    QVERIFY(styleSelector && styleEditor);
    QVERIFY(!commands->get("writer.paragraphStyle")->value.isEmpty());
    QTRY_COMPARE(styleSelector->property("editText").toString(),
                 commands->get("writer.paragraphStyle")->value);
    QTRY_COMPARE(styleEditor->property("text").toString(),
                 commands->get("writer.paragraphStyle")->value);
    QTRY_COMPARE(styleEditor->property("cursorPosition").toInt(), 0);
    capture("classic-properties-sidebar-touch-zh");
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(characterHeader->property("title").toString(),
                 QString("Character"));

    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    pressRenderedButton(superscript);
    QTRY_COMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.superscript"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.superscript")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());

    subscript->forceActiveFocus();
    QTRY_VERIFY(subscript->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(), 2);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.subscript"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.subscript")->checked &&
                                 !commands->get("writer.superscript")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());

    pressRenderedButton(clearDirectFormatting);
    QTRY_COMPARE(dispatched.size(), 3);
    QCOMPARE(dispatched.last()[0].toString(),
             QString("writer.clearDirectFormatting"));
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.subscript")->checked &&
                                 !commands->get("writer.superscript")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());

    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    pressRenderedButton(increaseFontSize);
    QTRY_COMPARE(dispatched.size(), 4);
    QCOMPARE(dispatched.last()[0].toString(),
             QString("writer.increaseFontSize"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("14"));
    QTRY_VERIFY(document->hasActiveFocus());

    decreaseFontSize->forceActiveFocus();
    QTRY_VERIFY(decreaseFontSize->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(), 5);
    QCOMPARE(dispatched.last()[0].toString(),
             QString("writer.decreaseFontSize"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    QTRY_VERIFY(document->hasActiveFocus());

    pressRenderedButton(bold);
    QTRY_COMPARE(dispatched.size(), 6);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    center->forceActiveFocus();
    QTRY_VERIFY(center->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(), 7);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.alignCenter"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignCenter")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());

    auto *sizeEditor =
        findItem("classicSidebar-fontSelectorEditor-writer.fontSize");
    QVERIFY(sizeEditor);
    click("classicSidebar-fontSelectorEditor-writer.fontSize");
    QTRY_VERIFY(sizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("18.5"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(), 8);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.fontSize"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(document->hasActiveFocus());

    pressRenderedButton(fontColor);
    auto *fontColorPopup = fontColor->property("popup").value<QObject *>();
    QTRY_VERIFY(fontColorPopup &&
                fontColorPopup->property("visible").toBool());
    auto *green = findItem("classicSidebar-fontColorSwatch-22");
    QVERIFY(green && green->isVisible());
    pressRenderedButton(green);
    QTRY_COMPARE(dispatched.size(), 9);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.fontColor"));
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontColor")->value,
                              QString("#00a933"), 10000);
    QTRY_VERIFY(document->hasActiveFocus());

    fontColor->forceActiveFocus();
    QTRY_VERIFY(fontColor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(fontColorPopup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(), 10);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontColor")->value,
                              QString("#158466"), 10000);
    QTRY_VERIFY(document->hasActiveFocus());

    pressRenderedButton(spacingIncrease);
    QTRY_COMPARE(dispatched.size(), 11);
    QCOMPARE(dispatched.last()[0].toString(),
             QString("writer.paragraphSpacingIncrease"));
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.directionRtl")->enabled,
                             10000);
    pressRenderedButton(directionRtl);
    QTRY_COMPARE(dispatched.size(), 12);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.directionRtl"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.directionRtl")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-properties-sidebar-formatted");

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_COMPARE(commands->get("writer.fontColor")->value,
                 QString("#158466"));
    QVERIFY(!session->dirty());
    capture("classic-properties-sidebar-reopened");

    session->close(true);
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    for (auto *item : {family, size, bold, fontColor, superscript, subscript,
                       clearDirectFormatting, increaseFontSize,
                       decreaseFontSize, center, bullets, directionLtr,
                       directionRtl, spacingIncrease, spacingDecrease,
                       indentIncrease, indentDecrease, characterOptions,
                       paragraphOptions}) {
      QTRY_VERIFY(!item->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(item);
      QVERIFY(accessible && accessible->state().disabled);
    }
    const auto dispatchCount = dispatched.size();
    pressRenderedButton(bold);
    auto *boldActions = boldAccessible->actionInterface();
    QVERIFY(boldActions);
    boldActions->doAction(
        QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), dispatchCount);
    QVERIFY(!session->dirty());
    capture("classic-properties-sidebar-readonly");
  }
  void classicPropertiesDialogLaunchers() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("inspectorOpen", false);
    const auto owned = temporary.path() + "/Properties Dialog Launchers.odt";
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    QVERIFY(QFile::copy(fixtureDir.filePath("blank validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-properties-dialog-launchers-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    QVERIFY(document && properties && properties->isEnabled());
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    for (char ch : QByteArray("Sidebar formatting"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *characterOptions = findItem("classicSidebar-moreOptions-writer.characterDialog");
    auto *paragraphOptions = findItem("classicSidebar-moreOptions-writer.paragraphDialog");
    QVERIFY(characterOptions && paragraphOptions);
    QTRY_VERIFY(characterOptions->isVisible() && characterOptions->isEnabled() &&
                paragraphOptions->isVisible() && !paragraphOptions->isEnabled());
    const auto formattingEpoch = session->documentEpoch();
    const auto formattingUndo = session->undoHistory();
    const auto formattingRedo = session->redoHistory();
    const auto formattingDirty = session->dirty();
    auto *characterDialog = window->findChild<QObject *>("characterFormatDialog");
    auto *paragraphDialog = window->findChild<QObject *>("paragraphIndentDialog");
    QVERIFY(characterDialog && paragraphDialog);
    pressRenderedButton(characterOptions);
    QTRY_VERIFY_WITH_TIMEOUT(characterDialog->property("visible").toBool() &&
                             characterDialog->property("preparationTicket").toULongLong() > 0,
                             10000);
    capture("classic-properties-character-options");
    pressRenderedButton(findItem("characterFormatCancel"));
    QTRY_VERIFY(!characterDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    pressRenderedButton(characterOptions);
    QTRY_VERIFY_WITH_TIMEOUT(characterDialog->property("visible").toBool() &&
                             characterDialog->property("preparationTicket").toULongLong() > 0,
                             10000);
    auto *fontName = findItem("characterFormatFontName");
    auto *fontStyle = findItem("characterFormatFontStyle");
    QVERIFY(fontName && fontStyle);
    QTRY_VERIFY(fontName->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(fontStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!characterDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    // The Paragraph dialog's bounded native contract requires a collapsed
    // caret. A selected paragraph remains valid for the Character dialog.
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_VERIFY(paragraphOptions->isEnabled());
    paragraphOptions->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(paragraphOptions->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY_WITH_TIMEOUT(paragraphDialog->property("visible").toBool() &&
                             paragraphDialog->property("preparationTicket").toULongLong() > 0,
                             10000);
    capture("classic-properties-paragraph-options");
    pressRenderedButton(findItem("paragraphIndentCancel"));
    QTRY_VERIFY(!paragraphDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    pressRenderedButton(paragraphOptions);
    QTRY_VERIFY_WITH_TIMEOUT(paragraphDialog->property("visible").toBool() &&
                             paragraphDialog->property("preparationTicket").toULongLong() > 0,
                             10000);
    auto *before = findItem("paragraphIndentBeforeText");
    auto *after = findItem("paragraphIndentAfterText");
    QVERIFY(before && after);
    QTRY_VERIFY(before->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(after->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!paragraphDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(session->documentEpoch(), formattingEpoch);
    QCOMPARE(session->undoHistory(), formattingUndo);
    QCOMPARE(session->redoHistory(), formattingRedo);
    QCOMPARE(session->dirty(), formattingDirty);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
  }
  void classicParagraphDirectionWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/paragraph direction 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("alignment validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);});
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *bar=findItem("classicFormatToolbar");
    auto *ltr=findItem("tool-writer.directionLtr");
    auto *rtl=findItem("tool-writer.directionRtl");
    auto *ltrAction=commands->get("writer.directionLtr");
    auto *rtlAction=commands->get("writer.directionRtl");
    QVERIFY(document && bar && ltr && rtl && ltrAction && rtlAction);
    revealFormatEntries(ltr,rtl,bar);
    auto *ltrAccessible=QAccessible::queryAccessibleInterface(ltr);
    auto *rtlAccessible=QAccessible::queryAccessibleInterface(rtl);
    QVERIFY(ltrAccessible && rtlAccessible);
    const auto check=[&](int active) {
      const QList<lm::Command *> actions{ltrAction,rtlAction};
      const QList<QQuickItem *> buttons{ltr,rtl};
      const QList<QAccessibleInterface *> accessible{ltrAccessible,rtlAccessible};
      for(int i=0;i<actions.size();++i) {
        QTRY_VERIFY(actions[i]->stateObserved && actions[i]->enabled && buttons[i]->isEnabled());
        QTRY_VERIFY(!actions[i]->indeterminate);
        QTRY_COMPARE(actions[i]->checked,i==active);
        QTRY_COMPARE(buttons[i]->property("checked").toBool(),i==active);
        QVERIFY(accessible[i]->state().checkable && !accessible[i]->state().disabled);
        QCOMPARE(accessible[i]->state().checked,i==active);
      }
    };
    check(0); QVERIFY(!session->dirty());
    QCOMPARE(ltrAccessible->text(QAccessible::Name),QString("Left-To-Right"));
    QCOMPARE(rtlAccessible->text(QAccessible::Name),QString("Right-To-Left"));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-ltr");

    QSignalSpy dispatched(commands,&lm::CommandRegistry::triggered);
    document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    click(rtl->objectName()); check(1); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),rtlAction->id);
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-rtl");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(1);
    QSignalSpy saved(session,&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!ltr->isEnabled() && !rtl->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(1);
    QVERIFY(!session->dirty()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-reopened");

    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier|Qt::ShiftModifier); check(0);
    QTest::keyClick(window,Qt::Key_D,Qt::ControlModifier|Qt::ShiftModifier); check(1);
    ltr->forceActiveFocus(); auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(),count+1); check(0);
    rtl->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(),count+1); check(1);
    auto *ltrPress=ltrAccessible->actionInterface();
    QVERIFY(ltrPress && ltrPress->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); ltrPress->doAction(QAccessibleActionInterface::pressAction());
    QTRY_COMPARE(dispatched.size(),count+1); check(0);

    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QVERIFY(commands->trigger("writer.directionRtl")); check(1);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); check(0);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(!ltr->isEnabled() && !rtl->isEnabled());
    QVERIFY(ltrAction->stateObserved && rtlAction->stateObserved &&
            ltrAction->indeterminate && rtlAction->indeterminate &&
            !ltrAction->checked && !rtlAction->checked);
    QVERIFY(ltrAccessible->state().disabled && rtlAccessible->state().disabled);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_D,Qt::ControlModifier|Qt::ShiftModifier);
    QCOMPARE(dispatched.size(),count); capture("classic-paragraph-direction-mixed");

    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(1);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(1); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    QTRY_COMPARE(ltrAccessible->text(QAccessible::Name),QString::fromUtf8("从左向右"));
    QTRY_COMPARE(rtlAccessible->text(QAccessible::Name),QString::fromUtf8("从右向左"));
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(ltr,rtl,bar);
      check(1); checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); QVERIFY(!ltr->isEnabled() && !rtl->isEnabled());
    session->open(QUrl::fromLocalFile(dir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); QVERIFY(session->readOnly() && !session->dirty());
    QVERIFY(!ltr->isEnabled() && !rtl->isEnabled() &&
            ltrAccessible->state().disabled && rtlAccessible->state().disabled &&
            !commands->trigger(ltrAction->id) && !commands->trigger(rtlAction->id));
    capture("classic-paragraph-direction-readonly");
  }
  void classicParagraphIndentWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI paragraph indents source.odt";
    const auto readonly =
        temporary.path() + "/UI paragraph indents readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    QSignalSpy prepared(
        session, &lm::DocumentSession::paragraphIndentsPrepared),
        updated(session, &lm::DocumentSession::paragraphIndentsUpdated),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    QVERIFY(menu && chrome);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("paragraph-indents-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("paragraphIndentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto openEntry = [&](QQuickItem *&entry) {
      entry = nullptr;
      auto *format = findItem("classic-menu-4");
      QVERIFY(format && format->isVisible() && format->isEnabled());
      QSignalSpy clicked(format, SIGNAL(clicked()));
      pressRenderedButton(format);
      QCOMPARE(clicked.size(), 1);
      // Opening the popup also resets its list position. Select the rendered
      // paragraph delegate only after that initial reset has completed.
      QTRY_VERIFY(menu->property("opened").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list && list->isVisible());
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      const auto paragraph = std::find_if(items.cbegin(), items.cend(),
          [](const QVariant &item) {
            return item.toMap().value("uno").toString() == ".uno:ParagraphDialog";
          });
      QVERIFY(paragraph != items.cend());
      const int index = static_cast<int>(paragraph - items.cbegin());
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                       Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-writer.paragraphDialog" &&
                  entry->isVisible());
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.paragraphDialog");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:ParagraphDialog" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();

    QQuickItem *entry = nullptr;
    openEntry(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph..."));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.paragraphDialog"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("paragraphIndentDialog");
    auto *before = findItem("paragraphIndentBeforeText");
    auto *after = findItem("paragraphIndentAfterText");
    auto *first = findItem("paragraphIndentFirstLine");
    auto *above = findItem("paragraphSpacingAbove");
    auto *below = findItem("paragraphSpacingBelow");
    auto *lineSpacing = findItem("paragraphLineSpacing");
    auto *tabsViewport = findItem("paragraphFormatTabsViewport");
    auto *indentsTab = findItem("paragraphFormatTabIndentsSpacing");
    auto *alignmentTab = findItem("paragraphFormatTabAlignment");
    auto *textFlowTab = findItem("paragraphFormatTabTextFlow");
    auto *alignLeft = findItem("paragraphAlignmentLeft");
    auto *alignRight = findItem("paragraphAlignmentRight");
    auto *alignCenter = findItem("paragraphAlignmentCenter");
    auto *alignJustified = findItem("paragraphAlignmentJustified");
    auto *alignmentOptions = findItem("paragraphAlignmentOptionsLabel");
    auto *hyphenationLabel = findItem("paragraphHyphenationLabel");
    auto *hyphenateAutomatically =
        findItem("paragraphHyphenateAutomatically");
    auto *breaksLabel = findItem("paragraphBreaksLabel");
    auto *breakInsert = findItem("paragraphBreakInsert");
    auto *breakType = findItem("paragraphBreakType");
    auto *breakPosition = findItem("paragraphBreakPosition");
    auto *textFlowOptions = findItem("paragraphTextFlowOptionsLabel");
    auto *allowSplit = findItem("paragraphTextFlowAllowSplit");
    auto *keepNext = findItem("paragraphTextFlowKeepNext");
    auto *orphan = findItem("paragraphTextFlowOrphan");
    auto *widow = findItem("paragraphTextFlowWidow");
    auto *apply = findItem("paragraphIndentApply");
    auto *cancel = findItem("paragraphIndentCancel");
    QVERIFY(dialog && before && after && first && above && below &&
            lineSpacing && tabsViewport && indentsTab && alignmentTab &&
            textFlowTab && hyphenationLabel && hyphenateAutomatically &&
            breaksLabel && breakInsert && breakType && breakPosition &&
            textFlowOptions && allowSplit && keepNext &&
            orphan && widow &&
            alignLeft && alignRight && alignCenter && alignJustified &&
            alignmentOptions && apply && cancel);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QCOMPARE(indentsTab->property("text").toString(),
             QString("Indents && Spacing"));
    QVERIFY(indentsTab->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(indentsTab);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Indents & Spacing"));
    QVERIFY(textFlowTab->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(textFlowTab);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Text Flow"));
    auto *tabsTab = findItem("paragraphFormatTabTabs");
    QVERIFY(tabsTab && tabsTab->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(tabsTab);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Tabs"));
    const QStringList remainingTabs{
        "Asian Typography", "Outline & List", "Tabs", "Drop Caps",
        "Borders", "Area", "Transparency"};
    QQuickItem *lastTab = nullptr;
    for (int index = 3; index <= remainingTabs.size() + 2; ++index) {
      if (index == 5)
        continue;
      auto *tab = findItem("paragraphFormatTabUnavailable-" +
                           QString::number(index));
      QVERIFY(tab && !tab->isEnabled());
      auto *tabAccessible = QAccessible::queryAccessibleInterface(tab);
      QVERIFY(tabAccessible && tabAccessible->state().disabled);
      QCOMPARE(tabAccessible->text(QAccessible::Name),
               remainingTabs.at(index - 3));
      lastTab = tab;
    }
    QVERIFY(lastTab);
    // The native tab labels are bound during opening. Check their rendered
    // geometry after the layout has had time to apply those widths.
    const auto lastTabOverflow = [&] {
      return lastTab->mapToItem(tabsViewport, QPointF(lastTab->width(), 0)).x() -
          tabsViewport->width();
    };
    QTRY_VERIFY2(lastTabOverflow() <= 0.5,
                 qPrintable(QString("Paragraph tabs overflow by %1 px")
                                .arg(lastTabOverflow())));
    QTRY_VERIFY(before->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(before);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Before text indent"));
    QVERIFY(accessible->text(QAccessible::Description).contains(
        "left page margin"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(after->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(before->hasActiveFocus());
    capture("classic-paragraph-indents-dialog");
    QVERIFY(alignmentTab->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(alignmentTab);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Alignment"));
    pressRenderedButton(alignmentTab);
    QTRY_VERIFY(alignLeft->isVisible() && alignRight->isVisible() &&
                alignCenter->isVisible() && alignJustified->isVisible());
    QCOMPARE(alignmentOptions->property("text").toString(), QString("Options"));
    QVERIFY(alignLeft->property("checked").toBool());
    QCOMPARE(alignLeft->property("text").toString(), QString("Left/Top"));
    QCOMPARE(alignRight->property("text").toString(), QString("Right/Bottom"));
    QCOMPARE(alignCenter->property("text").toString(), QString("Center"));
    QCOMPARE(alignJustified->property("text").toString(),
             QString("Justified"));
    alignLeft->forceActiveFocus();
    QTRY_VERIFY(alignLeft->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(alignRight->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(alignRight);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Right/Bottom"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Paragraph alignment option"));
    capture("classic-paragraph-alignment-dialog");
    pressRenderedButton(textFlowTab);
    QTRY_VERIFY(hyphenationLabel->isVisible() &&
                hyphenateAutomatically->isVisible() &&
                breaksLabel->isVisible() && breakInsert->isVisible() &&
                breakType->isVisible() && breakPosition->isVisible() &&
                allowSplit->isVisible() && keepNext->isVisible() &&
                orphan->isVisible() && widow->isVisible());
    QCOMPARE(hyphenationLabel->property("text").toString(),
             QString("Hyphenation"));
    QCOMPARE(hyphenateAutomatically->property("text").toString(),
             QString("Automatically"));
    QCOMPARE(breaksLabel->property("text").toString(), QString("Breaks"));
    QCOMPARE(breakInsert->property("text").toString(), QString("Insert"));
    QCOMPARE(breakType->property("currentText").toString(), QString("Page"));
    QCOMPARE(breakPosition->property("currentText").toString(),
             QString("Before"));
    QCOMPARE(textFlowOptions->property("text").toString(),
             QString("Split Options"));
    QCOMPARE(allowSplit->property("text").toString(),
             QString("Allow to split paragraph"));
    QCOMPARE(keepNext->property("text").toString(),
             QString("Keep with next paragraph"));
    QCOMPARE(orphan->property("text").toString(),
             QString("No split at beginning of paragraph"));
    QCOMPARE(widow->property("text").toString(),
             QString("No split at end of paragraph"));
    const bool initialHyphenate =
        hyphenateAutomatically->property("checked").toBool();
    const bool initialBreakEnabled =
        breakInsert->property("checked").toBool();
    const int initialBreakType = breakType->property("currentIndex").toInt();
    const int initialBreakPosition =
        breakPosition->property("currentIndex").toInt();
    const bool initialAllowSplit = allowSplit->property("checked").toBool();
    const bool initialKeepNext = keepNext->property("checked").toBool();
    const bool initialOrphan = orphan->property("checked").toBool();
    const bool initialWidow = widow->property("checked").toBool();
    QVERIFY(!initialHyphenate && !initialBreakEnabled &&
            initialBreakType == 0 && initialBreakPosition == 0 &&
            initialAllowSplit && !initialKeepNext &&
            !initialOrphan && !initialWidow);
    QVERIFY(!breakType->isEnabled() && !breakPosition->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(breakType);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Type:"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Paragraph text flow option"));
    accessible = QAccessible::queryAccessibleInterface(breakPosition);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Position:"));
    hyphenateAutomatically->forceActiveFocus();
    QTRY_VERIFY(hyphenateAutomatically->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(hyphenateAutomatically);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Automatically"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Paragraph text flow option"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(breakInsert->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(breakInsert);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Insert"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(allowSplit->hasActiveFocus());
    capture("classic-paragraph-text-flow-dialog");
    window->resize(800, 800);
    QTRY_VERIFY(dialog->property("width").toReal() <= 768.5);
    const auto applyRight = apply->mapToItem(
        window->contentItem(), QPointF(apply->width(), 0)).x();
    const auto cancelRight = cancel->mapToItem(
        window->contentItem(), QPointF(cancel->width(), 0)).x();
    QVERIFY(applyRight <= window->width() + 0.5 &&
            cancelRight <= window->width() + 0.5);
    capture("classic-paragraph-text-flow-tablet");
    window->resize(1440, 900);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(updated.size(), 0);

    openEntry(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    alignmentTab = findItem("paragraphFormatTabAlignment");
    textFlowTab = findItem("paragraphFormatTabTextFlow");
    alignLeft = findItem("paragraphAlignmentLeft");
    alignRight = findItem("paragraphAlignmentRight");
    alignCenter = findItem("paragraphAlignmentCenter");
    alignJustified = findItem("paragraphAlignmentJustified");
    alignmentOptions = findItem("paragraphAlignmentOptionsLabel");
    hyphenationLabel = findItem("paragraphHyphenationLabel");
    hyphenateAutomatically = findItem("paragraphHyphenateAutomatically");
    breaksLabel = findItem("paragraphBreaksLabel");
    breakInsert = findItem("paragraphBreakInsert");
    breakType = findItem("paragraphBreakType");
    breakPosition = findItem("paragraphBreakPosition");
    textFlowOptions = findItem("paragraphTextFlowOptionsLabel");
    allowSplit = findItem("paragraphTextFlowAllowSplit");
    keepNext = findItem("paragraphTextFlowKeepNext");
    orphan = findItem("paragraphTextFlowOrphan");
    widow = findItem("paragraphTextFlowWidow");
    QVERIFY(alignmentTab && alignLeft && alignRight && alignCenter &&
            alignJustified && alignmentOptions && textFlowTab &&
            hyphenationLabel && hyphenateAutomatically && breaksLabel &&
            breakInsert && breakType && breakPosition && textFlowOptions &&
            allowSplit && keepNext && orphan && widow);
    QTRY_VERIFY(before->hasActiveFocus());
    const int current = before->property("value").toInt();
    const int minimum = before->property("from").toInt();
    const int maximum = before->property("to").toInt();
    const int target = current + 50 <= maximum ? current + 50
                                               : current - 50;
    QVERIFY(target >= minimum && target <= maximum && target != current);
    before->setProperty("value", target);
    const int aboveCurrent = above->property("value").toInt();
    const int aboveMaximum = above->property("to").toInt();
    const int aboveTarget = aboveCurrent + 8 <= aboveMaximum
        ? aboveCurrent + 8 : aboveCurrent - 8;
    const int belowCurrent = below->property("value").toInt();
    const int belowMaximum = below->property("to").toInt();
    const int belowTarget = belowCurrent + 12 <= belowMaximum
        ? belowCurrent + 12 : belowCurrent - 12;
    QVERIFY(aboveTarget >= above->property("from").toInt() &&
            aboveTarget != aboveCurrent);
    QVERIFY(belowTarget >= below->property("from").toInt() &&
            belowTarget != belowCurrent);
    above->setProperty("value", aboveTarget);
    below->setProperty("value", belowTarget);
    const int lineTarget = lineSpacing->property("currentIndex").toInt() == 3
        ? 0 : 3;
    lineSpacing->setProperty("currentIndex", lineTarget);
    pressRenderedButton(alignmentTab);
    QTRY_VERIFY(alignCenter->isVisible());
    pressRenderedButton(alignCenter);
    QVERIFY(alignCenter->property("checked").toBool());
    pressRenderedButton(textFlowTab);
    QTRY_VERIFY(hyphenateAutomatically->isVisible() &&
                breakInsert->isVisible() && breakType->isVisible() &&
                breakPosition->isVisible() && allowSplit->isVisible());
    pressRenderedButton(hyphenateAutomatically);
    pressRenderedButton(breakInsert);
    QTRY_VERIFY(breakInsert->property("checked").toBool() &&
                breakType->isEnabled() && breakPosition->isEnabled());
    breakType->forceActiveFocus();
    QTRY_VERIFY(breakType->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(breakType->property("currentIndex").toInt(), 1);
    breakPosition->forceActiveFocus();
    QTRY_VERIFY(breakPosition->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(breakPosition->property("currentIndex").toInt(), 1);
    pressRenderedButton(keepNext);
    pressRenderedButton(orphan);
    pressRenderedButton(widow);
    pressRenderedButton(allowSplit);
    QCOMPARE(hyphenateAutomatically->property("checked").toBool(),
             !initialHyphenate);
    QCOMPARE(breakInsert->property("checked").toBool(),
             !initialBreakEnabled);
    QCOMPARE(breakType->property("currentIndex").toInt(),
             initialBreakType == 0 ? 1 : 0);
    QCOMPARE(breakPosition->property("currentIndex").toInt(),
             initialBreakPosition == 0 ? 1 : 0);
    QCOMPARE(allowSplit->property("checked").toBool(), !initialAllowSplit);
    QCOMPARE(keepNext->property("checked").toBool(), !initialKeepNext);
    QCOMPARE(orphan->property("checked").toBool(), !initialOrphan);
    QCOMPARE(widow->property("checked").toBool(), !initialWidow);
    QVERIFY(!orphan->isEnabled() && !widow->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(orphan);
    QVERIFY(accessible && accessible->state().disabled);
    QVERIFY(apply->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(above);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Above paragraph spacing"));
    accessible = QAccessible::queryAccessibleInterface(lineSpacing);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Line spacing"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("段落"));
    accessible = QAccessible::queryAccessibleInterface(before);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("文本之前缩进"));
    accessible = QAccessible::queryAccessibleInterface(above);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("段落上方间距"));
    QTRY_COMPARE(alignmentOptions->property("text").toString(),
                 QString::fromUtf8("选项"));
    accessible = QAccessible::queryAccessibleInterface(alignCenter);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("段落对齐选项"));
    accessible = QAccessible::queryAccessibleInterface(keepNext);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("段落文本流选项"));
    accessible = QAccessible::queryAccessibleInterface(hyphenateAutomatically);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("段落文本流选项"));
    accessible = QAccessible::queryAccessibleInterface(breakType);
    QVERIFY(accessible && !accessible->state().disabled);
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("段落文本流选项"));
    capture("classic-paragraph-indents-spacing-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Paragraph"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    openEntry(entry);
    QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(before->hasActiveFocus());
    pressRenderedButton(tabsTab);
    auto *tabPosition = findItem("paragraphTabPosition");
    QTRY_VERIFY(tabPosition && tabPosition->isVisible());
    QVERIFY(tabPosition->width() <= 244.5);
    pressRenderedButton(tabPosition);
    QTRY_VERIFY(tabPosition->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(tabPosition);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Position"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("New tab stop in inches"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("以英寸为单位的新制表位"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString("New tab stop in inches"));
    QVERIFY(!apply->isEnabled());
    QTest::keyClick(window, Qt::Key_0);
    QVERIFY(!apply->isEnabled());
    QTest::keyClick(window, Qt::Key_Backspace);
    QTest::keyClick(window, Qt::Key_1);
    QTRY_VERIFY(apply->isEnabled());
    capture("classic-paragraph-tabs-position");
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(apply->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 2, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                 .value("positions").toList(), QVariantList{100});
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable() &&
                                 action->enabled, 10000);
    openEntry(entry);
    QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 4, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(before->hasActiveFocus());
    window->resize(800, 800);
    QTRY_VERIFY(dialog->property("width").toReal() <= 768.5);
    pressRenderedButton(lineSpacing);
    auto *spacingPopup = lineSpacing->property("popup").value<QObject *>();
    QVERIFY(spacingPopup);
    QTRY_VERIFY(spacingPopup->property("visible").toBool());
    QTRY_COMPARE(lineSpacing->property("highlightedIndex").toInt(), lineTarget);
    for (int index = lineTarget; index < 4; ++index)
      QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(lineSpacing->property("highlightedIndex").toInt(), 4);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!spacingPopup->property("visible").toBool());
    auto *percent = findItem("paragraphLineSpacingPercent");
    QTRY_VERIFY(percent && percent->isVisible());
    QCOMPARE(lineSpacing->property("currentIndex").toInt(), 4);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(percent->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(percent);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Proportional line spacing percentage"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_1);
    QTest::keyClick(window, Qt::Key_3);
    QTest::keyClick(window, Qt::Key_7);
    QTRY_COMPARE(percent->property("value").toInt(), 137);
    const auto percentEnd = percent->mapToItem(
        window->contentItem(), QPointF(percent->width(), percent->height()));
    QVERIFY(percentEnd.x() <= window->width() && percentEnd.y() <= window->height());
    capture("classic-paragraph-proportional-spacing");
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(apply->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 3, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("proportionalSpacing").toMap()
                 .value("percent").toInt(), 137);
    QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                 .value("positions").toList(), QVariantList{100});
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // Use the same original menu entry to edit the absolute height of the
    // current paragraph, leaving its earlier tab stop intact.
    QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable() &&
                                 action->enabled, 10000);
    openEntry(entry);
    QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 5, 15000);
    QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("opened").toBool());
    QTRY_VERIFY(before->hasActiveFocus());
    pressRenderedButton(lineSpacing);
    QTRY_VERIFY(spacingPopup->property("opened").toBool());
    for (int i = 0; i < 4 && lineSpacing->property("highlightedIndex").toInt() != 7; ++i)
      QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(lineSpacing->property("highlightedIndex").toInt(), 7);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!spacingPopup->property("visible").toBool());
    auto *length=findItem("paragraphLineSpacingLength");
    QVERIFY(length && length->isVisible() && length->isEnabled());
    auto *lengthEditor=length->property("contentItem").value<QQuickItem *>();
    QVERIFY(lengthEditor);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(lengthEditor->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(lengthEditor);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Line spacing in inches"));
    QVERIFY(!apply->isEnabled());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (const auto key : {Qt::Key_0, Qt::Key_Period, Qt::Key_2, Qt::Key_8})
      QTest::keyClick(window, key);
    QTRY_COMPARE(lengthEditor->property("text").toString(), QString("0.28"));
    QTRY_VERIFY(apply->isEnabled());
    capture("classic-paragraph-fixed-spacing");
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(apply->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 4, 15000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    const auto fixed = updated.last()[3].toMap();
    QCOMPARE(fixed.value("lineSpacingIndex").toInt(), 7);
    QCOMPARE(fixed.value("absoluteSpacing").toMap().value("hundredths").toInt(), 28);
    QCOMPARE(fixed.value("tabStops").toMap().value("positions").toList(), QVariantList{100});
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    window->resize(1440, 900);

    const auto openTabStopRemoval = [&](int prepareCount) {
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable() && action->enabled, 10000);
      openEntry(entry);
      QVERIFY(entry && entry->isEnabled());
      pressRenderedButton(entry);
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), prepareCount, 15000);
      QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
      QTRY_VERIFY(dialog->property("opened").toBool());
      auto *tab = findItem("paragraphFormatTabTabs");
      QVERIFY(tab && tab->isVisible() && tab->isEnabled());
      pressRenderedButton(tab);
      QTRY_VERIFY(tab->property("checked").toBool());
    };
    openTabStopRemoval(6);
    QQuickItem *savedTab = nullptr;
    auto *deleteTab = findItem("paragraphTabDelete");
    QTRY_VERIFY((savedTab = findItem("paragraphTabStop-100")) && savedTab->isVisible());
    // Writer selects the first existing position on opening the page.
    QVERIFY(savedTab->property("highlighted").toBool());
    QVERIFY(deleteTab && deleteTab->isEnabled());
    QCOMPARE(deleteTab->property("text").toString(), QString("Delete"));
    QVERIFY(!apply->isEnabled());
    pressRenderedButton(savedTab);
    QTRY_VERIFY(deleteTab->isEnabled());
    auto *deleteAccessible = QAccessible::queryAccessibleInterface(deleteTab);
    QVERIFY(deleteAccessible && !deleteAccessible->state().disabled);
    QCOMPARE(deleteAccessible->text(QAccessible::Name), QString("Delete"));
    capture("classic-paragraph-tab-selected-for-deletion");
    pressRenderedButton(deleteTab);
    QTRY_VERIFY(!findItem("paragraphTabStop-100") ||
                !findItem("paragraphTabStop-100")->isVisible());
    QCOMPARE(updated.size(), 4); // Delete edits the dialog until OK.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());

    openTabStopRemoval(7);
    QTRY_VERIFY(findItem("paragraphTabStop-100") && findItem("paragraphTabStop-100")->isVisible());
    pressRenderedButton(findItem("paragraphTabStop-100"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(deleteTab->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(apply->hasActiveFocus() && apply->isEnabled());
    capture("classic-paragraph-tab-removal-draft");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 5, 15000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QVERIFY(updated.last()[3].toMap().value("tabStops").toMap()
                .value("positions").toList().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    openEntry(entry);
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph..."));
    QCOMPARE(prepared.size(), 7);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-paragraph-indents-readonly");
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
  app.setApplicationName("ClassicParagraphListsUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicParagraphListsUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicParagraphListsUiTests.moc"
